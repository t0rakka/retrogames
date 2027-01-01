#pragma once
#include <ft2build.h>
#include FT_FREETYPE_H
#include "vga.hpp"
#include <cctype>
#include <map>
#include <vector>
#include <filesystem>
#include <mango/mango.hpp>

namespace neuro
{
struct Typeface
{
    enum class Hinting
    {
        Normal,
        GridFit
    };
    // A layout glyph, so the insertion point follows proportional text and
    // reserves the same space during both halves of the blink.
    static constexpr char caret = '\x01';
    bool caretVisible = true;
    const Hinting hinting;
    FT_Library library{};
    FT_Face face{};
    struct Glyph
    {
        int left, top, w, h, advance;
        std::vector<unsigned char> mask;
    };
    std::map<std::pair<int, char>, Glyph> glyphs;
    explicit Typeface(const char *name, Hinting hinting = Hinting::Normal) : hinting(hinting)
    {
        auto path = std::filesystem::path(GAME_ROOT) / "data/fonts" / name;
        if (FT_Init_FreeType(&library))
            throw std::runtime_error("Cannot initialize FreeType");
        if (FT_New_Face(library, path.string().c_str(), 0, &face))
        {
            FT_Done_FreeType(library);
            throw std::runtime_error("Missing font " + path.string());
        }
    }
    Typeface(const Typeface &) = delete;
    Typeface &operator=(const Typeface &) = delete;
    ~Typeface()
    {
        FT_Done_Face(face);
        FT_Done_FreeType(library);
    }
    const Glyph &glyph(int size, char c)
    {
        auto [it, fresh] = glyphs.try_emplace({size, c});
        if (fresh)
        {
            if (c == caret)
            {
                int w = size / 2, h = size * 4 / 5;
                it->second = {1, h - 1, w, h, w + 2, std::vector<unsigned char>(w * h, 255)};
                return it->second;
            }
            FT_Set_Pixel_Sizes(face, 0, size);
            FT_Int32 flags = FT_LOAD_RENDER;
            if (hinting == Hinting::GridFit)
                flags |= FT_LOAD_FORCE_AUTOHINT | FT_LOAD_TARGET_MONO | FT_LOAD_MONOCHROME;
            if (FT_Load_Char(face, static_cast<unsigned char>(c), flags))
                throw std::runtime_error("Cannot render text");
            auto &g = *face->glyph;
            auto &b = g.bitmap;
            auto &out = it->second;
            out = {g.bitmap_left, g.bitmap_top, int(b.width), int(b.rows), int(g.advance.x >> 6), {}};
            for (int j = 0; j < out.h; ++j)
            {
                auto p = b.buffer + j * b.pitch;
                if (b.pixel_mode == FT_PIXEL_MODE_MONO)
                {
                    // Monochrome rows store eight pixels per byte, MSB first.
                    for (int i = 0; i < out.w; ++i)
                        out.mask.push_back((p[i / 8] & (0x80 >> (i % 8))) ? 255 : 0);
                }
                else
                    out.mask.insert(out.mask.end(), p, p + out.w);
            }
        }
        return it->second;
    }
    static uint32_t mix(uint32_t a, uint32_t b, int t)
    {
        constexpr uint32_t rb = 0xff00ff, green = 0xff00;
        auto pair = [&](uint32_t mask) { return ((((a & mask) * (256 - t) + (b & mask) * t) >> 8) & mask); };
        return 0xff000000 | pair(rb) | pair(green);
    }
    int measure(int size, std::string_view text)
    {
        int width = 0;
        for (char c : text)
            width += glyph(size, c).advance;
        return width;
    }
    void drawUI(const mango::image::Surface &surface, int x, int y, int size, std::string_view text,
                uint32_t color, int spacing = 0)
    {
        draw(surface, px(x), px(y), px(size), text, color, px(spacing));
    }
    struct WordBox
    {
        int left, top, right, bottom;
        std::string value;
        bool contains(int x, int y) const
        {
            return x >= left && x < right && y >= top && y < bottom;
        }
    };
    std::vector<WordBox> *words = nullptr;

    int draw(const mango::image::Surface &surface, int x, int y, int size, std::string_view text,
             uint32_t color, int spacing = 0)
    {
        // Use the glyph advances from the actual layout for word picking.
        bool inWord = false;
        for (char c : text)
        {
            auto &g = glyph(size, c);
            if (words)
            {
                if (std::isalnum(static_cast<unsigned char>(c)))
                {
                    if (!inWord)
                        words->push_back({x, y - size + 2, x, y + 3, {}});
                    words->back().value += c;
                    words->back().right = x + g.advance;
                    inWord = true;
                }
                else
                    inWord = false;
            }
            if (c == caret && !caretVisible)
            {
                x += g.advance + spacing;
                continue;
            }
            for (int j = 0; j < g.h; j++)
            {
                int v = y - g.top + j;
                if (v < 0 || v >= surface.height)
                    continue;
                auto row = surface.address<uint32_t>(0, v);
                for (int i = 0; i < g.w; i++)
                {
                    int u = x + g.left + i;
                    if (u >= 0 && u < surface.width)
                        row[u] = mix(row[u], color, g.mask[j * g.w + i]);
                }
            }
            x += g.advance + spacing;
        }
        return x;
    }
};
} // namespace neuro
