#pragma once
#include "game.hpp"
#include <string_view>

// Both renderers and mouse hit testing use the original 320 x 192 grid.
struct PauseMenu
{
    enum Item { None, Resume, MainMenu };
    struct Row { Item item; int y; std::string_view label; };
    static constexpr int x=104,w=112,h=16;
    static constexpr Row rows[]={{Resume,88,"RESUME"},{MainMenu,108,"MAIN MENU"}};
    Item selected=Resume, pressed=None;

    static Item hit(double px,double py)
    {
        if(px>=x && px<x+w)
            for(auto row:rows)
                if(py>=row.y && py<row.y+h)return row.item;
        return None;
    }
};

struct Canvas
{
    static constexpr int width = 320, height = 192, field = 168;
    using Plane = std::array<Byte, width * height>;
    Plane pixels {}, priority {}, sprites {}, terrain {}, owner {};
    static constexpr unsigned classic[] = {
        0x000000,0xffffff,0x883932,0x67b6bd,0x8b3f96,0x55a049,0x40318d,0xbfce72,
        0x8b5429,0x574200,0xb86962,0x505050,0x787878,0x94e089,0x7869c4,0x9f9f9f
    };
    void draw(const Game& game, bool paused = false, PauseMenu menu = {})
    {
        const auto& m = game.m;
        bool text = game.textMode();
        bool logo = game.title();
        bool hud = game.screen == Game::Screen::Play || game.screen == Game::Screen::Finale;
        int area = m[0x4f3] & 3;
        int map = m[0x405] * 256 + m[0x403] * 40;
        Byte colors[] = {9, 0, 12, Byte(m[0x40da + area] & 7)};
        for (int dy = 0; dy < field; ++dy)
        {
            int row = dy + (text ? 0 : m[0x402]);
            for (int col = 0; col < 40; ++col)
            {
                if (text)
                {
                    int tile = m[0xe000 + (row/8)*40 + col];
                    Byte bits = m[0xd000 + tile*8 + row%8];
                    for (int j = 0; j < 8; ++j)
                    {
                        int i = dy*width + col*8 + j;
                        pixels[i] = priority[i] = (bits >> (7-j)) & 1;
                    }
                    continue;
                }
                int tile = m[uint16_t(map + (row/8)*40 + col)];
                Byte bits = m[0xc000 + area*2048 + tile*8 + row%8];
                for (int j = 0; j < 8; ++j)
                {
                    int i = dy*width + col*8 + j;
                    int pair = (bits >> (6 - (j & 6))) & 3;
                    pixels[i] = colors[pair];
                    priority[i] = pair >= 2;
                }
            }
        }

        terrain = pixels;
        sprites.fill(0);
        for (int slot = 15; slot >= 0; --slot)
        {
            int id = m[0x45d+slot];
            if (id == 255) continue;
            int left = m[0x41d+slot] + (m[0x40d+slot] ? 256 : 0) - 24;
            int top = int(m[0x42d+slot]) - 54;
            Byte ink[] = {0, Byte(logo ? 0 : 15), Byte(m[0x44d+slot] & 15), Byte(logo ? 7 : 0)};
            int scale = logo ? 2 : 1;
            for (int sy = 0; sy < 21*scale; ++sy)
            {
                if (top+sy < 0 || top+sy >= field) continue;
                for (int sx = 0; sx < 24*scale; ++sx)
                {
                    if (left+sx < 0 || left+sx >= width) continue;
                    int i = (top+sy)*width + left+sx;
                    if (m[0x43d+slot] && priority[i]) continue;
                    Byte bits = m[0xc000 + id*64 + (sy/scale)*3 + (sx/scale)/8];
                    int pair = (bits >> (6 - ((sx/scale) & 6))) & 3;
                    if (pair)
                    {
                        sprites[i] = ink[pair] + 16;
                        owner[i] = slot;
                    }
                }
            }
        }
        for (int i = 0; i < width*field; ++i)
            if (sprites[i]) pixels[i] = sprites[i] & 15;
        for (int i = 0; i < width*24; ++i)
        {
            if (logo && text)
            {
                Byte tile = m[0xe348 + (i/width/8)*40 + i%width/8];
                Byte bits = m[0xd000 + tile*8 + i/width%8];
                pixels[width*field+i] = ((bits >> (7-i%8)) & 1);
                continue;
            }
            Byte tile = m[0xe348 + i%width/8];
            Byte bits = !hud || i >= width*8 ? 0 : m[0xd000 + tile*8 + i/width];
            pixels[width*field+i] = ((bits >> (7-i%8)) & 1);
        }
        if (paused)
        {
            auto box=[&](int x,int y,int w,int h,Byte color) {
                for(int dy=0;dy<h;++dy)
                    std::fill_n(pixels.begin()+(y+dy)*width+x,w,color);
            };
            auto label=[&](int y,std::string_view word,Byte color) {
                int x=(width-int(word.size())*8)/2;
                for(char ch:word)
                {
                    if(ch!=' ')for(int dy=0;dy<8;++dy)
                    {
                        Byte bits=m[0xd000+(ch-'A'+0x5b)*8+dy];
                        for(int dx=0;dx<8;++dx)
                            if(bits&(128>>dx))pixels[(y+dy)*width+x+dx]=color;
                    }
                    x+=8;
                }
            };
            box(96,62,128,70,7);
            box(97,63,126,68,0);
            label(71,"PAUSED",1);
            for(auto row:menu.rows)
            {
                bool active=row.item==menu.selected;
                box(menu.x,row.y,menu.w,menu.h,active?7:11);
                box(menu.x+1,row.y+1,menu.w-2,menu.h-2,active?6:0);
                label(row.y+4,row.label,active?7:1);
            }
        }
    }
};
