#pragma once
#include "type.hpp"
#include "game.hpp"
#include "pax.hpp"
#include "vga.hpp"
#include <chrono>
#include <cstring>
#include <unordered_map>

namespace neuro
{
struct Panels
{
    Pax pax;
    std::vector<Typeface::WordBox> words;
    Typeface text{"LiberationSans-Regular.ttf"};
    Typeface book{"LiberationSerif-Regular.ttf"};
    using Surface = mango::image::Surface;
    std::unordered_map<uint64_t, char> letters;
    static uint64_t bits(const Byte *data)
    {
        uint64_t result;
        std::memcpy(&result, data, 8);
        return result;
    }
    static void block(const Surface &dst, int x, int y, int w, int h, uint32_t color)
    {
        for (int i = 0; i < px(y + h) - px(y); i++)
            std::fill_n(dst.address<uint32_t>(px(x), px(y) + i), px(x + w) - px(x), color);
    }
    int caretAddress = -1;
    unsigned caretStart = 0;
    void updateCaret(const Game &g)
    {
        // Both editors leave the address of their last plotted '*' in the
        // bitmap writer. Only replace that cell, never a literal asterisk.
        int address = Pax::typing(g) && g.m[0x555f] == '*' ? (g.m[0x557a] | (g.m[0x557b] << 8)) : -1;
        if (address != caretAddress)
        {
            caretAddress = address;
            caretStart = g.ticks;
        }
        text.caretVisible = (g.ticks - caretStart) % 50 < 25;
    }
    // Read the actual character cells so name substitutions, scrolling and
    // partially printed lines follow the original game's timing.
    std::string read(const Game &g, int x, int y, int count)
    {
        std::string s;
        for (int i = 0; i < count; i++)
        {
            int address = 0x2000 + 8 * (40 * y + x + i);
            auto glyph = bits(&g.m[address]);
            auto it = letters.find(~glyph);
            // The original menu inverts each highlighted cell, including spaces.
            if (it == letters.end())
                it = letters.find(glyph);
            if (it == letters.end())
                return {};
            s += address == caretAddress && it->second == '*' ? Typeface::caret : it->second;
        }
        return s;
    }
    std::array<std::string, 5> previous{};
    int previousRoom = -1;
    static bool active(const Game &g)
    {
        return g.room >= 0 && !g.m[0xc347] &&
               (g.m[0x6a] == 255 || (g.m[0x6a] == 0 && g.indirect(0x6b) == 0xfecc)) &&
               g.m[0x400 + 735] == 0xcc;
    }
    int hover = -1, exitHover = -1;
    struct Door
    {
        int left, top, right, bottom;
        bool contains(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
    };
    static bool showExits(const Game &g) { return active(g) && !g.page() && !g.choice() && g.m[0x6a] == 0; }
    // Project the walk trigger onto the same foot position used by People.
    // Give thin triggers a clickable depth, leaving the script's bounds intact.
    static Door door(const Game &g, int dir)
    {
        // Some painted thresholds sit away from the original walk triggers.
        // Only the marker and hit area move. Controls::route still uses the script.
        struct Threshold
        {
            int room, direction, x, y, width, height;
        };
        static constexpr Threshold painted[] = {
            {1, 1, 490, 193, 15, 42},     {4, 0, 92, 193, 78, 15},      {4, 1, 460, 194, 15, 31},
            {5, 0, 444, 188, 61, 15},     {6, 1, 479, 200, 15, 46},     {7, 1, 479, 192, 15, 46},
            {8, 1, 481, 203, 15, 40},     {12, 0, 142, 190, 130, 15},   {12, 1, 470, 72, 15, 139},
            {12, 3, 7, 192, 15, 41},      {13, 1, 445, 59, 15, 151},
            {14, 1, 493, 184, 15, 49},    {14, 3, 46, 100, 15, 123},
            {15, 0, 143, 166, 206, 15},   {15, 3, 56, 87, 15, 128},     {16, 0, 166, 171, 218, 15},
            {16, 1, 463, 155, 15, 47},    {17, 0, 150, 192, 234, 15},   {17, 3, 40, 164, 15, 45},
            {18, 1, 495, 189, 15, 47},    {20, 0, 223, 187, 78, 15},    {23, 3, 15, 192, 15, 49},
            {24, 1, 490, 185, 15, 55},    {25, 1, 485, 190, 15, 56},    {25, 3, 12, 189, 15, 57},
            {26, 3, 14, 201, 15, 40},     {29, 0, 205, 186, 101, 15},   {29, 1, 481, 194, 15, 46},
            {29, 3, 12, 194, 15, 46},     {30, 0, 145, 190, 67, 15},    {30, 1, 487, 191, 15, 46},
            {30, 3, 16, 191, 15, 46},     {32, 0, 218, 180, 79, 15},    {32, 1, 488, 194, 15, 46},
            {32, 3, 17, 194, 15, 46},     {36, 0, 218, 176, 101, 15},   {37, 0, 227, 162, 88, 15},
            {37, 1, 470, 152, 15, 48},    {38, 0, 144, 171, 211, 15},   {38, 1, 484, 183, 15, 45},
            {38, 3, 8, 181, 15, 42},      {39, 0, 7, 192, 87, 15},      {41, 0, 217, 180, 81, 15},
            {41, 3, 8, 197, 15, 46},      {43, 3, 13, 192, 15, 46},     {44, 1, 492, 163, 15, 61},
            {44, 3, 9, 176, 15, 66},      {45, 0, 407, 192, 99, 15},    {46, 3, 24, 65, 15, 147},
            {48, 1, 492, 202, 15, 40},    {48, 3, 12, 203, 15, 40},     {50, 1, 488, 205, 15, 37},
            {51, 3, 11, 203, 15, 40},     {54, 0, 185, 153, 89, 15},    {54, 3, 113, 92, 15, 94},
            {55, 0, 79, 193, 96, 15},     {56, 3, 14, 204, 15, 37},     {57, 3, 12, 201, 15, 37}};
        for (auto t : painted)
            if (t.room == g.room && t.direction == dir)
                return {t.x, t.y, t.x + t.width, t.y + t.height};
        auto rect = g.m.data() + 0xf017 + dir * 4;
        int x = px(2 * rect[0] + 12), y = floorY(g.room, rect[1]);
        int right = px(2 * (rect[0] + rect[2]) + 12), bottom = gameY(rect[1] + rect[3] + 66);
        if (dir & 1)
        {
            x -= 7;
            right = x + 15;
            if (g.hasExit(2))
                bottom = std::min(bottom, gameY(g.m[0xf020] + 66) - 9);
        }
        else
        {
            y -= dir == 0 ? 12 : 7;
            bottom = y + 15;
        }
        x = std::clamp(x, 2, vgaWidth - 17);
        y = std::clamp(y, 2, sceneHeight - 17);
        return {x, y, std::clamp(right, x + 15, vgaWidth - 2), std::clamp(bottom, y + 15, sceneHeight - 2)};
    }
    static int doorHit(const Game &g, int x, int y)
    {
        if (showExits(g))
            for (int i = 0; i < 4; ++i)
                if (g.hasExit(i) && door(g, i).contains(x, y))
                    return i;
        return -1;
    }
    void drawExits(const Game &g, const Surface &dst) const
    {
        if (!showExits(g) || listOpen(g))
            return;
        for (int dir = 0; dir < 4; ++dir)
            if (g.hasExit(dir))
                drawDoor(dst, door(g, dir), dir);
    }
    void drawDoor(const Surface &dst, Door d, int dir) const
    {
        bool hot = exitHover == dir;
        uint32_t ink = hot ? 0xffffebac : 0xffebbd76;
        for (int y = d.top; y < d.bottom; ++y)
        {
            auto line = dst.address<uint32_t>(0, y);
            for (int x = d.left; x < d.right; ++x)
            {
                int edge = std::min({x - d.left, d.right - 1 - x, y - d.top, d.bottom - 1 - y});
                if (edge == 1)
                    line[x] = ink;
                else
                    line[x] = Typeface::mix(line[x], hot && edge > 1 ? 0xffb87830 : 0xff061312,
                                            edge == 0 ? 210 : 120);
            }
        }
        int cx = (d.left + d.right) / 2, cy = (d.top + d.bottom) / 2;
        for (int i = -4; i <= 4; ++i)
        {
            int offset = (std::abs(i) - 2) * (dir == 0 || dir == 3 ? 1 : -1);
            for (int j = 0; j < 2; ++j)
                *dst.address<uint32_t>(cx + (dir & 1 ? offset + j : i), cy + (dir & 1 ? i : offset + j)) =
                    ink;
        }
    }
    mango::image::Bitmap icons;
    explicit Panels(const mango::image::Format &fmt)
        : icons((fs::path(GAME_ROOT) / "data/actions.png").string(), fmt)
    {
        text.words = book.words = &words;
        if (icons.width != 4 * px(22) || icons.height != 2 * px(22))
            throw std::runtime_error("Invalid action icons");
    }
    static int exitHit(int x, int y)
    {
        return x >= 151 && x < 319 && y >= 224 && y < 240 ? (x - 151) / 42 : -1;
    }
    static int hit(int x, int y)
    {
        if (x < 5 || x >= 113 || y < 178 || y >= 232 || (x - 5) % 27 >= 24 || (y - 178) % 27 >= 24)
            return -1;
        return (y - 178) / 27 * 4 + (x - 5) / 27;
    }
    static std::pair<int, int> pointer(int i) { return {12 + (i % 4) * 8, 160 + (i / 4) * 16}; }

    // The speech window and its pointed tail are separate C64 layers.
    // Identify its attribute rectangle before drawing any changed room tiles.
    struct Speech
    {
        int first = 0, last = 0, rows = 0;
        bool covers(int cell) const { return cell / 40 < rows && cell % 40 >= first && cell % 40 < last; }
    };
    static Speech speech(const Game &g)
    {
        auto inside = [&](int i) { return g.m[0x400 + i] == 0xca && (g.m[0x10800 + i] & 15) == 1; };
        for (int x = 0; x < 40;)
        {
            if (!inside(x))
            {
                ++x;
                continue;
            }
            int start = x;
            while (x < 40 && inside(x))
                ++x;
            if (x - start < 4)
                continue;
            int y = 1;
            while (y < 16 && inside(40 * y + start) && inside(40 * y + x - 1))
                ++y;
            if (y >= 3)
                return {start, x, y};
        }
        return {};
    }
    void dialogue(const Game &g, const Surface &dst, Speech s)
    {
        int w = std::min(310, (s.last - s.first) * 7 + 15);
        int x = std::clamp((s.first + s.last) * 4 - w / 2, 5, 315 - w);
        int h = (s.rows - 2) * 12 + 10;
        block(dst, x, 6, w, h, 0xff121716);
        block(dst, x, 4, w, h, 0xffbd9458);
        block(dst, x + 1, 5, w - 2, h - 2, 0xff162323);
        for (int j = 1; j < s.rows - 1; j++)
        {
            std::string line;
            for (int i = s.first + 1; i < s.last - 1; i++)
            {
                auto ch = read(g, i, j, 1);
                line += ch.empty() ? ' ' : ch[0];
            }
            text.drawUI(dst, x + 7, 5 + 12 * j, 10, line, 0xfff6e8ca);
        }
    }

    struct Reply
    {
        std::vector<std::string> lines;
        int top = 0, bottom = 0;
    };
    std::vector<Reply> replies;
    int replyHit(int x, int y) const
    {
        if (x >= 18 && x < vgaWidth - 18)
            for (int i = 0; i < int(replies.size()); ++i)
                if (y >= replies[i].top && y < replies[i].bottom)
                    return i;
        return -1;
    }
    void prepareReplies(const Game &g)
    {
        replies.clear();
        // Ask the game's string decoder for each alternative on a disposable
        // snapshot. No navigation or selection is sent to the live conversation.
        for (int i = 0; i < g.replyCount(); ++i)
        {
            Game preview = g;
            preview.decodeReply(i);
            auto s = speech(preview);
            auto &item = replies.emplace_back();
            for (int y = 1; y < s.rows - 1; ++y)
            {
                std::string line;
                for (int x = s.first + 1; x < s.last - 1; ++x)
                {
                    auto ch = read(preview, x, y, 1);
                    line += ch.empty() ? ' ' : ch[0];
                }
                line.erase(line.find_last_not_of(' ') + 1);
                if (!line.empty())
                    item.lines.push_back(line);
            }
            if (item.lines.empty())
                item.lines.push_back("Reply " + std::to_string(i + 1));
        }
    }
    void drawReplies(const Game &g, const Surface &dst)
    {
        if (int(replies.size()) != g.replyCount())
            prepareReplies(g);
        int height = 0;
        for (auto &item : replies)
        {
            item.top = height;
            height += int(item.lines.size()) * 19 + 12;
            item.bottom = height;
        }
        constexpr int limit = vgaHeight - 76;
        int start = (vgaHeight - std::min(height, limit)) / 2;
        int scroll = std::max(0, replies[g.reply].bottom - limit);
        int lo = start, hi = start;
        for (auto &item : replies)
        {
            int h = item.bottom - item.top;
            if (item.top < scroll || hi + h > start + limit)
                item.top = item.bottom = -1;
            else
            {
                item.top = hi;
                hi += h;
                item.bottom = hi;
            }
        }
        auto fill = [&](int x, int y, int w, int h, uint32_t color)
        {
            for (int j = 0; j < h; ++j)
                std::fill_n(dst.address<uint32_t>(x, y + j), w, color);
        };
        fill(13, lo - 29, vgaWidth - 26, hi - lo + 58, 0xffd5aa68);
        fill(14, lo - 28, vgaWidth - 28, hi - lo + 56, 0xff101c1d);
        text.draw(dst, 24, lo - 9, 15, "Choose a reply", 0xffedc083);
        for (int i = 0; i < int(replies.size()); ++i)
        {
            auto &item = replies[i];
            if (item.top < 0)
                continue;
            bool selected = i == g.reply;
            fill(18, item.top, vgaWidth - 36, item.bottom - item.top - 1, selected ? 0xff59472e : 0xff1a2c2c);
            text.draw(dst, 27, item.top + 20, 16, std::to_string(i + 1), 0xffffce7b);
            int y = item.top + 20;
            for (auto &line : item.lines)
            {
                text.draw(dst, 54, y, 16, line, selected ? 0xffffe2a8 : 0xffefe4ce);
                y += 19;
            }
        }
        text.draw(dst, 24, hi + 19, 14, "Arrows + Enter     Click a reply or press its number", 0xffb6ccc6);
    }
    void spacePrompt(const Surface &dst, int x, int y)
    {
        block(dst, x, y + 1, 39, 12, 0xff936434);
        block(dst, x, y, 39, 12, 0xffffce7b);
        text.drawUI(dst, x + 5, y + 9, 9, "Space", 0xff131c1c);
    }
    // The shops share a 30-column window and a menu table in the trading overlay.
    static bool shopOpen(const Game &g)
    {
        return !g.m[0xc347] && g.indirect(0x6b) == 0xfecc && g.m[0x51d5] == 2 &&
               g.m[0x51d6] == 0 && g.m[0x51d7] == 30 && g.m[0x51da] == 16 &&
               g.m[0x7c9e] == 'X' && g.m[0x7ca8] == '1';
    }
    static std::string shopName(const std::string &row)
    {
        auto split = row.find_last_of(' ');
        if (split == row.npos || split < 3)
            return {};
        auto name = row.substr(3, split - 3);
        name.erase(name.find_last_not_of(' ') + 1);
        return name;
    }
    // Comlink opens a 20-column window one row above the room action bar.
    // Once connected, the database owns the screen instead.
    static bool comlinkOpen(const Game &g)
    {
        return !g.m[0xc347] && g.m[0x7403] == 2 && g.m[0x51d5] == 2 &&
               g.m[0x51d6] == 0 && g.m[0x51d7] == 22 && g.m[0x51da] == 15;
    }
    // Items, skill chips and deck programs share the same 24-column window.
    // Its border changes color for running and erasing programs.
    // The inventory remains open during confirmation, text entry and result pages.
    static bool listOpen(const Game &g)
    {
        if (g.cyberspace() || g.emptyRom || g.diskOpen() || shopOpen(g) || comlinkOpen(g))
            return true;
        int action = g.m[0x4868];
        return !g.m[0xc347] && g.indirect(0x6b) == 0xfecc && (action == 1 || action == 4) &&
               g.m[0x51d5] == 2 && g.m[0x51d6] == 6 && g.m[0x51d7] == 32 && g.m[0x51da] == 16;
    }
    struct ListButton
    {
        int x, y, w, h, key;
    };
    std::vector<ListButton> buttons;
    int listHover = -1;
    int listHit(const Game &g, int x, int y) const
    {
        if (g.page())
            return 32;
        for (auto b : buttons)
            if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h)
                return b.key;
        return -1;
    }

    static void nameField(const Surface &dst, Typeface &font, int x, int y, const std::string &name,
                          std::string_view fallback)
    {
        font.draw(dst, x, y - 11, 16, "Your name (up to 8 characters)", Pax::mint);
        Pax::rect(dst, x, y, 300, 30, 0xff1a3030);
        int next = font.draw(dst, x + 10, y + 22, 19, name + Typeface::caret, Pax::paper);
        if (name.empty())
            font.draw(dst, next + 4, y + 22, 19, fallback, Pax::mint);
    }

    static bool uploadOpen(const Game &g)
    {
        // Comlink pushes the deck picker on top of the database menu.
        return g.databaseOpen() && g.m[0x6a] == 2 && g.indirect(0x6f) == 0x4817 &&
               g.m[0x51d5] == 3 && g.m[0x51da] == 16;
    }

    static bool loginSoftware(const Game &g)
    {
        return g.databaseOpen() && g.m[0x51d5] == 3 && g.m[0x51da] == 16 &&
               g.indirect(0x6d) == 0x4817 && g.m[0x6a] <= 1;
    }

    static bool sequencing(const Game &g)
    {
        // Comlink's animated password field waits inside the original character loop.
        return g.databaseOpen() && (g.pc == 0x4be1 || g.pc == 0x4be3) &&
               g.m[0x103 + g.s] == 0x83 && g.m[0x104 + g.s] == 0x77;
    }

    void softwareBadges(const Game &g, const Surface &dst, int slot, int y, int x = 328, bool small = false)
    {
        const int record = 0xc380 + 4 * slot;
        if (g.m[record] > 28)
            return;
        int h = small ? 13 : 17, size = small ? 11 : 14;
        int cy = y + h / 2;
        if (g.combatSoftware(slot, false))
        {
            Pax::rect(dst, x, y, small ? 37 : 50, h, 0xff174b78);
            constexpr auto ice = 0xff9ce5ff;
            int cx = x + (small ? 7 : 9);
            for (int i = -4; i <= 4; ++i)
            {
                Pax::rect(dst, cx, cy + i, 1, 1, ice);
                Pax::rect(dst, cx + i, cy + i / 2, 1, 1, ice);
                Pax::rect(dst, cx + i, cy - i / 2, 1, 1, ice);
            }
            text.draw(dst, cx + (small ? 7 : 9), cy + (small ? 4 : 5), size, "ICE", ice);
        }
        if (g.m[record + 2])
        {
            x += small ? 39 : 58;
            Pax::rect(dst, x, y, small ? 42 : 56, h, 0xff713520);
            constexpr auto bug = 0xffffbc83;
            int cx = x + (small ? 7 : 9);
            Pax::rect(dst, cx - 1, cy - 5, 3, 2, bug);
            Pax::rect(dst, cx - 2, cy - 2, 5, 7, bug);
            for (int dy : {-2, 1, 4})
                Pax::rect(dst, cx - 4, cy + dy, 9, 1, bug);
            Pax::rect(dst, cx, cy - 1, 1, 6, 0xff713520);
            text.draw(dst, cx + (small ? 7 : 9), cy + (small ? 4 : 5), size, "BUG", bug);
        }
    }

    void drawList(const Game &g, const Surface &dst)
    {
        std::array<std::string, 6> lines;
        bool disk = g.diskOpen();
        bool shop = shopOpen(g);
        bool link = comlinkOpen(g);
        if (!g.emptyRom && !disk && !shop && !link)
            for (int i = 0; i < 6; ++i)
            {
                auto &line = lines[i];
                for (int j = 7; j < 31; ++j)
                {
                    auto ch = read(g, j, 17 + i, 1);
                    line += ch.empty() ? ' ' : ch[0];
                }
                line.erase(line.find_last_not_of(' ') + 1);
                if (line.find(Typeface::caret) == line.npos)
                    line.erase(0, line.find_first_not_of(' '));
            }
        // Debug opens the software picker while the active command is still Skills.
        bool programs = lines[0].starts_with("SOFTWAREZ");
        bool skills = g.cyberspace() ? lines[0].starts_with("SKILLS") : !shop && !programs && g.m[0x4868] == 4;
        const int border = g.m[0x400 + 16 * 40 + 6];
        bool erase = border == 0x22;
        bool software = uploadOpen(g) || loginSoftware(g) ||
                        (!link && !disk && !shop && !skills && !g.emptyRom && (programs || erase || border == 0x55));
        bool empty = g.emptyRom || (skills && lines[2] == "No skills.");
        Pax::rect(dst, 0, sceneHeight, vgaWidth, vgaHeight - sceneHeight, Pax::ink);
        Pax::rect(dst, 0, sceneHeight, vgaWidth, 2, 0xff987849);
        Pax::rect(dst, 151, 257, 1, 117, 0xff39514e);
        auto button = [&](int x, int y, int w, int key, std::string_view label)
        {
            bool hot = listHover == key;
            buttons.push_back({x, y, w, 23, key});
            Pax::rect(dst, x, y, w, 23, hot ? 0xff59472e : 0xff1a3030);
            auto color = hot ? 0xffffe2a8 : Pax::paper;
            if (key == 13 || key == 0)
            {
                text.draw(dst, x + (w - text.measure(16, label)) / 2, y + 17, 16, label, Pax::brass);
                return;
            }
            if (label == "Exit" || label == "Yes" || label == "No")
            {
                int left = x + (w - text.measure(16, label)) / 2;
                size_t offset = key == 'X' ? 1 : 0;
                int next = text.draw(dst, left, y + 17, 16, label.substr(0, offset), color);
                next = text.draw(dst, next, y + 17, 16, label.substr(offset, 1), 0xffffd859);
                text.draw(dst, next, y + 17, 16, label.substr(offset + 1), color);
                return;
            }
            text.draw(dst, x + 10, y + 17, 16, std::string(1, char(key)), Pax::brass);
            if ((skills || software) && key >= '1' && key <= '4')
            {
                auto split = label.find_last_of(' ');
                if (split != label.npos && (skills || label.find('.', split) != label.npos))
                {
                    auto level = label.substr(split + 1);
                    text.draw(dst, x + w - 12 - text.measure(16, level), y + 17, 16, level, Pax::mint);
                    label = label.substr(0, label.find_last_not_of(' ', split) + 1);
                }
            }
            text.draw(dst, x + 33, y + 17, 16, label, color);
        };
        if (shop)
        {
            auto heading = read(g, 1, 17, 10);
            std::string_view title = heading.starts_with("SELL") ? "Sell Parts" :
                                     heading.starts_with("BUY") ? "Buy Parts" : "Price List";
            book.draw(dst, (151 - book.measure(22, title)) / 2, 280, 22, title, Pax::brass);
            auto balance = fmt::format("${}", g.cash());
            text.draw(dst, (151 - text.measure(18, balance)) / 2, 315, 18, balance, Pax::paper);
            if (g.m[0x6a] != 1 || g.indirect(0x6d) != 0x7c99)
                return;
            button(13, 342, 125, 'X', "Exit");
            for (int i = 0; i < 4; ++i)
            {
                auto row = read(g, 1, 18 + i, 28);
                if (row.size() < 4 || row[0] != '1' + i || row[1] != '.')
                    continue;
                auto name = shopName(row);
                if (name.empty())
                    continue;
                auto price = row.substr(row.find_last_of(' ') + 1);
                int y = 257 + i * 25;
                if (row[2] == '-')
                {
                    text.draw(dst, 197, y + 17, 16, name, 0xff93a49c);
                    price = "Sold";
                }
                else
                    button(164, y, 336, row[0], name);
                text.draw(dst, 488 - text.measure(16, price), y + 17, 16, price, Pax::mint);
            }
            if (g.m[0x7ca3] == 'M')
                button(164, 357, 336, 'M', "More");
            return;
        }
        int icon = (link || software) ? 2 : disk ? 7 : g.emptyRom ? 6 : skills ? 4 : 1;
        int side = px(22);
        dst.blit(58, 261, Surface(icons, icon % 4 * side, icon / 4 * side, side, side));
        std::string title = g.emptyRom ? "ROM" : skills ? "Skills" : "Inventory";
        if (link)
        {
            title = read(g, 1, 16, 20);
            title.erase(title.find_last_not_of(' ') + 1);
            title.erase(0, title.find_first_not_of(' '));
        }
        if (software)
            title = erase ? "Erase Software" : "Software";
        bool slots = g.diskSlots();
        bool loading = g.loadingSlot();
        if (disk)
            title = slots ? (loading ? "Load Game" : "Save Game") : g.newGameDialog() ? "New Game" : "Files";
        int size = software && erase ? 18 : 23;
        book.draw(dst, (151 - book.measure(size, title)) / 2, 322, size, title, Pax::brass);

        if (link)
        {
            auto prompt = read(g, 1, 17, 20);
            if (g.editingLine())
            {
                auto chip = fmt::format("Chip  ${}", g.cash());
                text.draw(dst, (151 - text.measure(16, chip)) / 2, 349, 16, chip,
                          g.cash() <= 10 ? 0xffffa179 : Pax::mint);
                text.draw(dst, 44, 370, 14, "$1 / 2.4 s", Pax::mint);
                text.draw(dst, 174, 280, 17, prompt, Pax::mint);
                Pax::rect(dst, 174, 293, 314, 32, 0xff1a3030);
                int length = std::min<int>(16, g.m[0x53]);
                std::string code(reinterpret_cast<const char *>(g.m.data() + 0x200), length);
                text.draw(dst, 184, 316, 19, code + Typeface::caret, Pax::paper);
                button(174, 342, 153, 13, "Enter   Connect");
                button(335, 342, 153, 0, "F4   Cancel");
            }
            else if (g.page())
            {
                text.draw(dst, 174, 306, 18, prompt, Pax::paper);
                spacePrompt(dst, 28, 216);
            }
            else if (g.m[0x6a] == 1 && g.indirect(0x6d) == 0x7621)
            {
                button(164, 282, 336, '1', "Enter link code");
                button(164, 312, 336, '2', "Enter cyberspace");
            }
            return;
        }
        if (disk)
        {
            if (g.page())
            {
                text.draw(dst, 174, 305, 19, "Paused", Pax::paper);
                text.draw(dst, 174, 337, 16, "Space or click to resume", Pax::brass);
            }
            else if (slots)
            {
                button(13, 342, 125, 'X', "Exit");
                for (int i = 0; i < 4; ++i)
                {
                    int y = 259 + 30 * i;
                    auto name = g.drive->slotName(i);
                    if (loading && g.drive->saves[i].empty())
                    {
                        text.draw(dst, 174, y + 17, 16, std::to_string(i + 1), 0xff93a49c);
                        text.draw(dst, 197, y + 17, 16, name, 0xff93a49c);
                    }
                    else
                        button(164, y, 336, '1' + i, name);
                }
            }
            else if (g.m[0x6a] == 1 && g.indirect(0x6d) == 0x72d3)
            {
                button(13, 342, 125, 'X', "Exit");
                button(164, 259, 336, 'S', "Save Game");
                button(164, 289, 336, 'L', "Load Game");
                button(164, 319, 336, 'N', "New Game");
                button(164, 349, 336, 'P', "Pause Game");
            }
            else if (g.newGameDialog())
            {
                if (g.confirmingNewGame())
                {
                    text.draw(dst, 174, 281, 18, "Start a new game?", Pax::paper);
                    text.draw(dst, 174, 306, 16, "Unsaved progress will be lost.", Pax::mint);
                    button(174, 330, 141, 'Y', "Yes");
                    button(327, 330, 141, 'N', "No");
                }
                else if (Pax::typing(g))
                {
                    int length = std::min<int>(8, g.m[0x53]);
                    std::string name(reinterpret_cast<const char *>(g.m.data() + 0x200), length);
                    nameField(dst, text, 174, 290, name, "Case");
                    button(174, 334, 300, 13, "Enter   Start Game");
                }
            }
            return;
        }
        if (g.page() && g.indirect(0x6d) == 0x67d4 && g.installedLevel(g.m[0xb9]) &&
            lines[2] == "Nothing happens.")
        {
            text.draw(dst, 174, 299, 16, "Skill already installed. Chip kept.", Pax::paper);
            spacePrompt(dst, 28, 216);
            return;
        }
        if (empty)
            text.draw(dst, 180, 314, 18, "<nothing>", Pax::mint);
        else if (uploadOpen(g) || (g.m[0x6a] == 1 && g.indirect(0x6d) == 0x4817))
        {
            button(13, 342, 125, 'X', "Exit");
            if (software && lines[1] == "No items.")
                text.draw(dst, 180, 314, 18, "<nothing>", Pax::mint);
            for (int i = 1; i <= 4; ++i)
            {
                auto &row = lines[i];
                if (row.size() > 2 && row[0] >= '1' && row[0] <= '4' && row[1] == '.')
                {
                    int y = 257 + 25 * (i - 1);
                    auto name = row.substr(3);
                    // The inventory's page table maps each row to a four-byte item record.
                    int slot = g.m[0x6ad6 + i - 1];
                    if (!skills && !software && slot < 32)
                    {
                        int item = g.m[0xc280 + 4 * slot];
                        if (Game::skillChip(item))
                        {
                            name += " chip";
                            if (int level = g.installedLevel(item))
                                name += fmt::format("  (installed Lv {})", level);
                        }
                    }
                    button(164, y, 336, row[0], name);
                    if (software && slot < 32)
                        softwareBadges(g, dst, slot, y + 3);
                }
            }
            if (g.m[0x4821] == 'M')
                button(164, 357, 336, 'M', "More");
        }
        else
        {
            int y = 257;
            // Keep space for every line, including five-line messages.
            int step = lines[0].empty() || lines[5].empty() || lines[1] == "X. Exit" ? 25 : 21;
            if (!lines[0].empty())
            {
                text.draw(dst, 174, y + 17, 17, lines[0], Pax::mint);
                y += step;
            }
            for (int i = 1; i <= 5; ++i)
            {
                auto &row = lines[i];
                if (row.empty())
                    continue;
                if (row == "Are you sure? (Y/N)" && y <= 335)
                {
                    text.draw(dst, 174, y + 17, 16, "Are you sure?", Pax::paper);
                    button(174, y + 26, 109, 'Y', "Yes");
                    button(293, y + 26, 109, 'N', "No");
                    break;
                }
                if (g.m[0x6a] && row.size() > 2 && row[1] == '.')
                {
                    if (row[0] == 'X')
                    {
                        button(13, 342, 125, 'X', "Exit");
                        continue;
                    }
                    button(164, y, 336, row[0], row.substr(3));
                }
                else
                    text.draw(dst, 174, y + 17, 16, row, Pax::paper);
                y += step;
            }
        }
        if (g.page())
            spacePrompt(dst, 28, 216);
        else if (Pax::typing(g))
            text.draw(dst, 17, 359, 15, "Enter to confirm", Pax::brass);
    }

    // The disk menu restores the old status bitmap over the new character
    // until the opening dialogue ends. Read the live character record instead.
    static std::string statusValue(const Game &g)
    {
        const auto &m = g.m;
        switch (m[0xc1a4] & 3)
        {
        case 0:
            return fmt::format("${}", g.cash());
        case 1:
        {
            using namespace std::chrono;
            constexpr sys_days start = year{2058} / November / 16;
            year_month_day date{start + days{m[0xc119]}};
            return fmt::format("{:02}/{:02}/{:02}", unsigned(date.month()), unsigned(date.day()),
                               int(date.year()) % 100);
        }
        case 2:
        {
            int hour = m[0xc118];
            return fmt::format("{:02}:{:02} {}", (hour + 11) % 12 + 1, m[0xc117], hour < 12 ? "am" : "pm");
        }
        default:
            return std::to_string(m[0xc32e] | (m[0xc32f] << 8));
        }
    }

    void actions(const Game &g, const Surface &dst)
    {
        constexpr uint32_t brass = 0xffebbd76, light = 0xffefe4c8;
        block(dst, 0, 154, 320, 86, 0xff121b1b);
        block(dst, 0, 154, 320, 1, 0xff987849);
        block(dst, 117, 159, 199, 77, 0xff344b46);
        block(dst, 118, 160, 197, 75, 0xff0e1719);
        constexpr const char *labels[] = {"",           "Inventory   [I]", "PAX   [P]",
                                          "Talk   [T]", "Skills   [Z]",    "Walk   [WASD]",
                                          "ROM   [R]",  "Files   [F]"};
        if (hover > 0 && hover < 8)
            text.drawUI(dst, 8, 171, 10, labels[hover], brass);
        else
        {
            constexpr const char *modes[] = {"Credits", "Date", "Time", "Constitution"};
            auto value = statusValue(g);
            text.draw(dst, 12, 273, 15, modes[g.m[0xc1a4] & 3], brass);
            text.draw(dst, 169 - text.measure(16, value), 273, 16, value, light);
            if (hover == 0)
                text.draw(dst, 11, 380, 14, "[M]  Cycle meter", brass);
        }
        if (g.hasJack())
        {
            // Plug and label share the strip below the icons with the meter hint.
            Pax::rect(dst, 122, 374, 5, 2, Pax::mint);
            Pax::rect(dst, 127, 371, 7, 8, Pax::mint);
            Pax::rect(dst, 134, 372, 4, 2, Pax::mint);
            Pax::rect(dst, 134, 376, 4, 2, Pax::mint);
            text.draw(dst, 142, 380, 14, "Jack", Pax::mint);
        }
        for (int i = 0; i < 8; i++)
        {
            int x = 5 + i % 4 * 27, y = 178 + i / 4 * 27;
            block(dst, x, y, 24, 24, i == hover ? brass : 0xff40534d);
            constexpr int side = px(22);
            dst.blit(px(x + 1), px(y + 1), Surface(icons, i % 4 * side, i / 4 * side, side, side));
        }
        for (int i = 0; i < 5; i++)
            text.drawUI(dst, 125, 171 + 12 * i, 10, previous[i], light);
        if (g.page())
            spacePrompt(dst, 272, 222);
        else if (!g.choice() && g.m[0x6a] == 0)
        {
            text.drawUI(dst, 125, 232, 9, "Exits", 0xff9fae9e);
            constexpr const char *names[] = {"North", "East", "South", "West"};
            for (int i = 0; i < 4; i++)
                if (g.hasExit(i))
                    text.drawUI(dst, 154 + 42 * i, 232, 9, names[i], exitHover == i ? light : brass);
        }
    }
    // Repaint other game-created text windows on the original cell grid so
    // the engine's menu hotspots, highlights and text cursor stay aligned.
    void windows(const Game &g, const Surface &dst, int rows, int firstRow)
    {
        for (int y = firstRow; y < rows; y++)
        {
            int x = 0;
            while (x < 40)
            {
                int first = x;
                std::string line;
                while (x < 40)
                {
                    auto c = read(g, x, y, 1);
                    if (c.empty() || g.m[0x400 + y * 40 + x] == 0xca || (g.m[0x10800 + y * 40 + x] & 15) != 1)
                        break;
                    line += c;
                    ++x;
                }
                if (line.size() >= 3 && line.find_first_not_of(' ') != line.npos)
                {
                    block(dst, first * 8, y * 48 / 5, int(line.size()) * 8, 10, 0xffeee6ce);
                    // Preserve column positions for separate fields.
                    for (size_t i = line.find_first_not_of(' '); i != line.npos;)
                    {
                        auto end = line.find("  ", i);
                        text.drawUI(dst, first * 8 + i * 8 + 1, y * 48 / 5 + 8, 9,
                                    std::string_view(line).substr(i, end - i), 0xff19211f);
                        i = end == line.npos ? end : line.find_first_not_of(' ', end);
                    }
                }
                ++x;
            }
        }
    }
    static bool databaseOpen(const Game &g)
    {
        return g.databaseOpen();
    }

    void database(const Game &g, const Surface &dst)
    {
        // The database overlay writes a 38-column terminal above the old room controls.
        bool writing = g.editingBoardMessage() || g.editingMindprobe();
        bool confirmSend = g.confirmingBoardMessage() || g.confirmingMindprobe();
        std::array<std::string, 17> rows;
        for (int y = 1; y <= 16; ++y)
        {
            auto &line = rows[y];
            for (int x = 1; x <= 38; ++x)
            {
                auto cell = read(g, x, y, 1);
                line += cell.empty() ? ' ' : cell[0];
            }
            line.erase(line.find_last_not_of(" `") + 1);
            if (!(writing || confirmSend) || y < 7 || y > 12)
                line.erase(0, line.find_first_not_of(' '));
        }
        buttons.clear();
        Pax::rect(dst, 0, 0, vgaWidth, vgaHeight, Pax::ink);
        Pax::rect(dst, 8, 8, 496, 368, 0xff58877b);
        Pax::rect(dst, 9, 9, 494, 366, Pax::ink);
        Pax::rect(dst, 13, 13, 486, 44, 0xff193639);
        Pax::rect(dst, 13, 60, 486, 270, 0xff102628);
        Pax::rect(dst, 13, 333, 486, 1, 0xff608b7f);
        auto title = rows[1];
        if (title.size() > 4 && title.starts_with("* ") && title.ends_with(" *"))
            title = title.substr(2, title.size() - 4);
        if (title.empty())
            title = g.m[0xc347] == 1 ? "Cyberspace" : "Comlink";
        int titleSize = 23;
        while (titleSize > 11 && book.measure(titleSize, title) > 232)
            --titleSize;
        book.draw(dst, 25, 43, titleSize, title, Pax::brass);
        auto balance = fmt::format("Chip  ${}", g.cash());
        text.draw(dst, 486 - text.measure(16, balance), 41, 16, balance,
                  g.cash() <= 10 ? 0xffffa179 : Pax::mint);

        auto button = [&](int x, int y, int width, int height, int key, std::string_view label)
        {
            bool hot = listHover == key;
            buttons.push_back({x, y, width, height, key});
            Pax::rect(dst, x, y, width, height, hot ? 0xff59472e : 0xff1a3839);
            int left = x + (width - text.measure(15, label)) / 2;
            int baseline = y + height / 2 + 5;
            if (label != "BACK" && (key == 'X' || key == 'Y' || key == 'N' || key == 'E'))
            {
                size_t offset = key == 'X' ? 1 : 0;
                int next = text.draw(dst, left, baseline, 15, label.substr(0, offset), Pax::paper);
                next = text.draw(dst, next, baseline, 15, label.substr(offset, 1), 0xffffd859);
                text.draw(dst, next, baseline, 15, label.substr(offset + 1), Pax::paper);
            }
            else
                text.draw(dst, left, baseline, 15, label, hot ? Pax::paper : Pax::brass);
        };
        if (uploadOpen(g) || loginSoftware(g))
        {
            text.draw(dst, 28, 92, 16, loginSoftware(g) ? "Select a program to run." : rows[3], Pax::mint);
            drawList(g, dst);
            return;
        }
        // The original footer is already present while entering the recipient.
        bool recipient = g.editingLine() && rows[4].starts_with("to:") && rows[5].starts_with("from:");
        if (recipient || writing || confirmSend || rows[16].starts_with("Press runstop"))
            rows[16].clear();
        if (g.tacticalPolice())
        {
            if (rows[6] == "1. View Warrants")
            {
                rows[6] = "1. Warrants";
                rows[7].clear();
            }
            if (rows[16] == "exit edit" && !g.canEditWarrant())
                rows[16] = "exit";
        }
        constexpr std::string_view progress = "Transferring...";
        if (g.page() && rows[3] == "Funds Transfer" && rows[15].starts_with(progress))
            rows[15].erase(0, progress.size());
        bool password = rows[3].starts_with("Enter password");
        bool welcome = rows[16].starts_with("Button or [space]");
        // Review Bill and Edit Bill put their commands directly below the balance.
        bool bill = rows[10] == "exit  pay bill";
        bool more = rows[16] == "exit more";
        bool edit = rows[16] == "exit edit";
        bool leave = more || edit || rows[16] == "exit";
        bool nameAndId = (g.tacticalPolice() && rows[3] == "Tactical Strike Warrants") ||
                         rows[3] == "New Employees List";
        bool listing = !g.page() && g.indirect(0x6f) == 0x7d21 && rows[3].starts_with("date ");
        if (g.m[0xc347] == 1 && g.page() && welcome &&
            std::all_of(rows.begin() + 2, rows.begin() + 16, [](const auto &row) { return row.empty(); }))
        {
            constexpr std::string_view status = "Connected through cyberspace";
            text.draw(dst, (vgaWidth - text.measure(18, status)) / 2, 198, 18, status, Pax::mint);
        }
        else if (g.page() && rows[5] == "Out of credits.")
        {
            book.draw(dst, 60, 157, 26, rows[5], Pax::brass);
            text.draw(dst, 60, 192, 17, "Comlink charges your chip while connected.", Pax::paper);
            text.draw(dst, 60, 218, 17, "Download credits from your bank at PAX.", Pax::mint);
        }
        else if (g.page() && rows[15].starts_with("Upgrading..."))
        {
            book.draw(dst, 40, 145, 24, rows[3], Pax::brass);
            text.draw(dst, 40, 185, 19, rows[15].substr(12), Pax::paper);
        }
        else if (g.page() && rows[15].starts_with("Transmitting..."))
        {
            book.draw(dst, 40, 145, 24, "Software transfer", Pax::brass);
            text.draw(dst, 40, 185, 19, rows[15].substr(15), Pax::paper);
        }
        else if (password)
        {
            book.draw(dst, 100, 146, 23, sequencing(g) ? "Sequencer running..." : "Enter password", Pax::brass);
            Pax::rect(dst, 100, 164, 312, 36, 0xff1a3839);
            text.draw(dst, 112, 189, 19, rows[5], Pax::paper);
            text.draw(dst, 100, 234, 17, rows[7], Pax::mint);
        }
        else
        {
            for (int i = 2; i <= 16; ++i)
            {
                auto &line = rows[i];
                if (line.empty() || (i == 10 && bill) || (i == 16 && (welcome || leave)))
                    continue;
                int y = 60 + (i - 2) * 18;
                bool option = !g.page() && !confirmSend && !Pax::typing(g) && g.m[0x6a] && line.size() > 3 &&
                              line[1] == '.' && line[2] == ' ';
                int x = 28;
                bool hot = option && listHover == line[0];
                if (option)
                {
                    buttons.push_back({24, y, 464, 18, line[0]});
                    Pax::rect(dst, 24, y, 464, 17, hot ? 0xff59472e : 0xff1a3839);
                    text.draw(dst, 33, y + 14, 15, line.substr(0, 1), Pax::brass);
                    line.erase(0, 3);
                    x = 62;
                }
                if (nameAndId && (i == 4 || option) && line.size() > 17)
                {
                    text.draw(dst, 62, y + 14, 15, line.substr(0, 17), option ? Pax::paper : Pax::mint);
                    text.draw(dst, 308, y + 14, 15, line.substr(17), option ? Pax::paper : Pax::mint);
                    continue;
                }
                if (listing && (i == 3 || option))
                {
                    // The tenth entry uses A. The first visible record is at $7f3c.
                    int index = g.m[0x7f3c] + i - 5;
                    bool read = option && g.readBoards.contains(g.boardRecord(index));
                    auto color = !option ? Pax::mint : read && !hot ? 0xff96afaa : Pax::paper;
                    auto column = [&](int left, int width, std::string value)
                    {
                        value.erase(value.find_last_not_of(' ') + 1);
                        int size = 15;
                        while (size > 10 && text.measure(size, value) > width)
                            --size;
                        text.draw(dst, left, y + 14, size, value, color);
                    };
                    column(56, 83, line.substr(0, 9));
                    if (line.size() > 9)
                    {
                        if (rows[3].ends_with("from") && line.size() > 21)
                        {
                            column(145, 133, line.substr(9, 12));
                            column(284, 142, line.substr(21));
                        }
                        else
                            column(145, 281, line.substr(9));
                    }
                    if (option)
                        text.draw(dst, 435, y + 14, 13, read ? "READ" : "NEW", read ? Pax::mint : Pax::brass);
                    continue;
                }
                int size = 16;
                while (size > 11 && text.measure(size, line) > 486 - x)
                    --size;
                text.draw(dst, x, y + 14, size, line, i == 3 && !option ? Pax::mint : Pax::paper);
            }
        }
        if (!g.cash())
            text.draw(dst, 24, 360, 15, "Chip empty", 0xffffa179);
        else
            text.draw(dst, 24, 360, 15, "$1 / 2.4 s    F1 Pause", Pax::mint);
        if (confirmSend)
        {
            text.draw(dst, 28, 311, 17, g.confirmingMindprobe() ? "Submit your thoughts?" : "Send this message?", Pax::mint);
            button(260, 340, 110, 28, 'Y', "Yes");
            button(378, 340, 110, 28, 'N', "No");
        }
        else if (writing)
        {
            text.draw(dst, 28, 311, 15, "Enter starts a new line. Press F4 to finish.", Pax::mint);
            button(260, 340, 228, 28, 0, "F4   Finish");
        }
        else if (welcome && g.menu() && !g.m[0x6a])
        {
            button(198, 340, 114, 28, 'I', "I   Software");
            button(320, 340, 168, 28, 32, "Space   Password");
        }
        else if (g.page() || welcome)
            button(260, 340, 228, 28, 32, "Space or click to continue");
        else if (g.editingLine())
        {
            button(211, 340, 128, 28, 0, "F4   Cancel");
            button(347, 340, 141, 28, 13, recipient ? "Enter   Next" : "Enter   Submit");
        }
        else if (leave || bill)
        {
            button(260, 340, 110, 28, 'X', listing ? "BACK" : "Exit");
            if (bill)
                button(378, 340, 110, 28, 'P', "P   Pay bill");
            else if (edit)
                button(378, 340, 110, 28, 'E', "Edit");
            else if (more)
                button(378, 340, 110, 28, 'M', "M   More");
        }
    }

    void prepareText(const Game &g)
    {
        words.clear();
        // A save can start in cyberspace before any room has been unpacked.
        if (g.room < 0 && !g.m[0xc347])
            return;
        if (letters.empty())
        {
            for (int i = 0; i < 95; i++)
                letters.emplace(bits(&g.m[0x5e80 + i * 8]), char(32 + i));
        }
    }

    void render(const Game &g, const Surface &dst, Speech bubble)
    {
        prepareText(g);
        if (g.room < 0 && !g.m[0xc347])
            return;
        if (databaseOpen(g))
        {
            database(g, dst);
            return;
        }
        if (Pax::active(g))
        {
            pax.draw(g, dst, text, book,
                     [&](int y)
                     {
                         std::string row;
                         for (int x = 1; x < 39; x++)
                         {
                             auto c = read(g, x, y, 1);
                             row += c.empty() ? ' ' : c[0];
                         }
                         return row;
                     });
            return;
        }
        pax.hover = -1;
        if (g.choice())
        {
            actions(g, dst);
            for (int y = 0; y < dst.height; y++)
            {
                auto row = dst.address<uint32_t>(0, y);
                for (int x = 0; x < dst.width; x++)
                    row[x] = Typeface::mix(row[x], 0xff030809, 132);
            }
            drawReplies(g, dst);
            return;
        }
        replies.clear();
        if (g.epilogue)
        {
            block(dst, 0, 173, 320, 67, 0xff10191a);
            for (int j = 0; j < 4; j++)
            {
                auto line = read(g, 1, 19 + j, 38);
                if (line.empty() && !g.ended())
                {
                    for (int i = 1; i <= 38; i++)
                    {
                        auto it = letters.find(~bits(&g.endingLines[j * 320 + i * 8]));
                        line += it == letters.end() ? ' ' : it->second;
                    }
                }
                if (line.empty())
                    continue;
                auto offset = line.find_first_not_of(" ");
                if (offset == line.npos)
                    continue;
                line.erase(0, offset);
                line.erase(line.find_last_not_of(" `") + 1);
                bool end = g.ended() && j == 3;
                book.drawUI(dst, end ? 131 : 15, 187 + j * 14, end ? 15 : 10, line,
                            end ? 0xffefbf75 : 0xffe6dfc7);
            }
            if (g.page())
                spacePrompt(dst, 272, 226);
            return;
        }
        buttons.clear();
        bool list = listOpen(g);
        bool main = active(g);
        if (!g.m[0xc347] || g.fighting)
            windows(g, dst, comlinkOpen(g) ? 15 : main || list ? 16 : 25, bubble.rows);
        if (bubble.rows)
            dialogue(g, dst, bubble);
        if (list)
        {
            drawList(g, dst);
            return;
        }
        listHover = -1;
        if (!main)
            return;
        if (g.room != previousRoom)
        {
            previous = {};
            previousRoom = g.room;
        }
        std::array<std::string, 5> lines;
        for (int i = 0; i < 5; i++)
        {
            lines[i] = read(g, 15, 18 + i, 23);
        }
        if (std::none_of(lines.begin(), lines.end(), [](auto &line) { return line.empty(); }))
            previous = lines;
        actions(g, dst);
    }
};

struct ShopReceipt
{
    std::string item;
    int before = 0, paid = 0;
    int chipsBefore = 0;
    bool gift = false;
    int skill = 0, limit = 0, level = 0;
    std::string declined;
    bool open() const { return paid > 0 || gift || !declined.empty(); }

    static int chipCount(const Game &g)
    {
        int count = 0;
        for (int slot = 0; slot < 32; ++slot)
            count += Game::skillChip(g.m[0xc280 + 4 * slot]);
        return count;
    }

    void advance(Game &g, Panels &panel)
    {
        if (open())
            return;
        // Save the selected label before the trading overlay redraws the list.
        // Both mouse clicks and number keys arrive as the same row number.
        // A selection can arrive between menu scans, outside g.menu().
        if (item.empty() && g.key >= '1' && g.key <= '4' && Panels::shopOpen(g) &&
            g.indirect(0x6d) == 0x7c99 && g.m[0x6a] == 1)
        {
            auto row = panel.read(g, 1, 18 + g.key - '1', 28);
            if (row.size() > 3 && row[0] == g.key && row[2] == ' ')
            {
                item = Panels::shopName(row);
                before = g.cash();
                chipsBefore = chipCount(g);
                // The trainer fills these per-row tables on every page.
                int index = g.key - '1';
                if (panel.read(g, 1, 17, 11) == "SKILLS LIST" && Game::skillChip(g.m[0x782e + index]))
                {
                    skill = g.m[0x782e + index];
                    limit = g.m[0x7836 + index] + 1;
                    level = g.installedLevel(skill);
                }
            }
        }
        g.frame();
        // Wait for the finished redraw. Nolan's free chips change inventory
        // without debiting cash, and a full inventory can reject a gift.
        if (item.empty())
            return;
        if (!Panels::shopOpen(g))
        {
            *this = {};
            return;
        }
        if (!g.menu() || g.key != 255 || g.m[0x6a] != 1)
            return;
        if (skill)
        {
            if (g.installedLevel(skill) > level)
            {
                level = g.installedLevel(skill);
                paid = before - g.cash();
            }
            else if (!level)
                declined = "Install the skill chip first.";
            else if (level >= limit)
                declined = fmt::format("Training here ends at level {}.", limit);
            else
                declined = "Not enough credits.";
        }
        else if (g.cash() < before)
            paid = before - g.cash();
        else if (g.cash() == before && chipCount(g) > chipsBefore)
            gift = true;
        else
            *this = {};
    }

    void draw(const Panels::Surface &dst, Panels &panel)
    {
        Pax::rect(dst, 84, 119, 344, 154, 0xff030808);
        Pax::rect(dst, 84, 116, 344, 154, Pax::brass);
        Pax::rect(dst, 85, 117, 342, 152, Pax::ink);
        auto center = [&](Typeface &font, int y, int size, std::string_view label, uint32_t color)
        {
            font.draw(dst, (vgaWidth - font.measure(size, label)) / 2, y, size, label, color);
        };
        auto heading = !declined.empty() ? "Upgrade unavailable" : skill ? "Skill upgraded" :
                       gift ? "Skill chip received" : "Purchase complete";
        center(panel.book, 148, 24, heading, Pax::brass);
        center(panel.text, 179, 20, skill && level ? fmt::format("{}   Level {}", item, level) : item, Pax::paper);
        if (!declined.empty())
            center(panel.text, 207, 16, declined, Pax::mint);
        else if (gift)
            center(panel.text, 207, 16, "Select Operate Item in Inventory to install.", Pax::mint);
        else
            center(panel.text, 207, 16, fmt::format("Paid ${}     Balance ${}", paid, before - paid), Pax::mint);
        Pax::rect(dst, 100, 226, 312, 30, 0xff1a3839);
        center(panel.text, 246, 15, "Space or click to continue", Pax::paper);
    }
};
} // namespace neuro
