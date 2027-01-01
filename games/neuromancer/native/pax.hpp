#pragma once
#include "type.hpp"
#include "game.hpp"

namespace neuro
{
struct Pax
{
    using Surface = mango::image::Surface;
    static constexpr uint32_t ink = 0xff0a1719, paper = 0xffe6eedc, mint = 0xff9dd8c6, brass = 0xffffcf7d;
    static constexpr int advance = 25, top = 101;
    std::array<int, 9> keys{};
    bool more = false, leave = false;
    int hover = -1;

    // PAX owns the screen from the moment its overlay saves the pointer
    // limits until it restores them. The menu stack is empty on the splash.
    static bool active(const Game &g)
    {
        return g.room >= 0 && !g.m[0xc347] && g.indirect(0xab) == 0x0100 && g.m[0x7400] == 0x4c &&
               g.m[0x7401] == 0x0a && g.m[0x7402] == 0x74 && g.m[0x7454] == 0x4d && g.m[0x7455] == 0x77;
    }
    static bool typing(const Game &g)
    {
        return g.editingLine() || g.editingMessage() || g.editingBoardMessage() || g.editingMindprobe();
    }
    static bool confirming(const Game &g)
    {
        return g.pc >= 0x1260 && g.pc <= 0x1268 && active(g) && g.indirect(0x6f) == 0x1a72;
    }
    struct Action
    {
        int x, width, key;
        std::string_view label;
        bool contains(int u, int v) const
        {
            return u >= x && u < x + width && v >= 340 && v < 370;
        }
    };
    static constexpr Action yes{144, 104, 'Y', "Yes"}, no{264, 104, 'N', "No"}, finish{176, 160, 0, "F4   Finish"};
    static constexpr Action exitButton{26, 102, 'X', "Exit"}, moreButton{384, 102, 'M', "More"};
    int hit(const Game &g, int x, int y) const
    {
        if (g.page())
            return 32;
        if (confirming(g))
            return yes.contains(x, y) ? yes.key : no.contains(x, y) ? no.key : -1;
        if (typing(g) && g.pc < 0x2000 && finish.contains(x, y))
            return finish.key;
        if (!g.m[0x9c] || x < 26 || x >= 486)
            return -1;
        if (y >= top && y < top + 9 * advance)
        {
            int key = keys[(y - top) / advance];
            if (key)
                return key;
        }
        if (leave && exitButton.contains(x, y))
            return exitButton.key;
        if (leave && more && moreButton.contains(x, y))
            return moreButton.key;
        return -1;
    }
    static void rect(const Surface &dst, int x, int y, int w, int h, uint32_t color)
    {
        for (int j = 0; j < h; ++j)
            std::fill_n(dst.address<uint32_t>(x, y + j), w, color);
    }
    static void logo(const Surface &dst, Typeface &font, int y, int size)
    {
        int left = (vgaWidth - font.measure(size, "PAX")) / 2;
        for (int i = -2; i <= 2; ++i)
        {
            int inset = std::abs(i) * size / 7;
            int length = size - inset;
            int pos = y - size / 3 + i * size / 10;
            rect(dst, left - 12 - length, pos, length, std::max(1, size / 24), 0xff66998e);
            rect(dst, vgaWidth - left + 12, pos, length, std::max(1, size / 24), 0xff66998e);
        }
        font.draw(dst, left + 2, y + 2, size, "PAX", 0xff030909);
        font.draw(dst, left, y, size, "PAX", brass);
    }
    template <class Read>
    void draw(const Game &g, const Surface &dst, Typeface &font, Typeface &serif, Read read)
    {
        keys.fill(0);
        leave = more = false;
        auto center = [&](int y, int size, std::string_view s, uint32_t color)
        { font.draw(dst, (vgaWidth - font.measure(size, s)) / 2, y, size, s, color); };
        auto trim = [](std::string s)
        {
            s.erase(s.find_last_not_of(' ') + 1);
            s.erase(0, std::min(s.size(), s.find_first_not_of(' ')));
            return s;
        };
        for (int y = 0; y < vgaHeight; ++y)
        {
            int strength = std::max(0, 200 - std::abs(y - 125));
            rect(dst, 0, y, vgaWidth, 1, Typeface::mix(ink, 0xff1a3636, strength));
        }
        rect(dst, 8, 8, 496, 368, 0xff58877b);
        rect(dst, 9, 9, 494, 366, ink);
        rect(dst, 13, 13, 486, 318, 0xff102628);
        rect(dst, 13, 333, 486, 1, 0xff608b7f);
        if (!g.m[0x6a])
        {
            for (int y = 14; y < 331; ++y)
                rect(dst, 14, y, 484, 1, Typeface::mix(ink, 0xff234849, 220 - std::abs(y - 160)));
            logo(dst, serif, 181, 86);
            center(222, 20, "PUBLIC ACCESS SYSTEM", paper);
            center(363, 16, "Space or click to connect", brass);
            return;
        }
        auto heading = trim(read(6));
        bool home = heading.starts_with("PAX");
        rect(dst, 13, 13, 486, 50, 0xff193639);
        logo(dst, serif, 50, 36);
        center(89, 18, home ? "Public Access System" : heading, paper);
        if (g.incoming)
        {
            center(153, 16, "Incoming message", mint);
            center(185, 23, g.incoming->sender, brass);
            center(235, 19, g.incoming->text, paper);
            center(362, 16, "Space or click to continue", brass);
            return;
        }
        auto header = trim(read(8));
        bool listing = header.starts_with("date ");
        bool ledger = header.starts_with("day ");
        bool bank = header.starts_with("name:");
        for (int i = 0; i < 9; ++i)
        {
            int y = top + advance * i;
            auto raw = read(i + 8);
            auto line = trim(raw);
            if (auto pos = raw.find(Typeface::caret); pos != raw.npos)
                line = raw.substr(0, pos + 1); // Preserve spaces typed before the caret.
            if (line.empty() || line == "choose a function" || line.starts_with("Button or [space]"))
                continue;
            if (i == 8 && (line == "exit" || line == "exit more"))
            {
                leave = true;
                more = line == "exit more";
                continue;
            }
            if (i == 8 && confirming(g))
            {
                center(y + 18, 17, "Send this message?", paper);
                continue;
            }
            if (line == "Press runstop to end.")
                continue;
            if (line.ends_with(" `"))
                line.resize(line.size() - 2);
            bool option = line.size() > 3 && line[1] == '.' && line[2] == ' ' &&
                          (std::isdigit((unsigned char)line[0]) || std::isupper((unsigned char)line[0])) &&
                          !g.page();
            bool board = listing && heading == "Bulletin Board";
            bool news = listing && heading == "Night City News";
            Bulletin item;
            if ((board || news) && option && line[0] >= '1' && line[0] <= '5')
                item = g.bulletin(g.m[news ? 0x1330 : 0x1630] + line[0] - '1', news);
            bool dim = item.is_read && hover != line[0];
            constexpr uint32_t muted = 0xff99b4ac;
            if (option)
            {
                keys[i] = line[0];
                bool hot = hover == keys[i];
                rect(dst, 26, y, 460, 24, hot ? 0xff405d53 : 0xff1a3839);
                rect(dst, 26, y, 32, 24, hot ? brass : 0xff254749);
                font.draw(dst, 36, y + 18, 16, line.substr(0, 1), hot ? ink : dim ? muted : brass);
                line = trim(line.substr(2));
            }
            // Keep columns aligned while letting each field use proportional glyphs.
            auto field = [&](int x, int start, int length)
            {
                font.draw(dst, x, y + 18, 16, trim(raw.substr(start, length)),
                          i ? (dim ? muted : paper) : mint);
            };
            if (listing)
            {
                field(69, 3, 9);
                if (board)
                {
                    field(155, 12, 13);
                    field(288, 25, 13);
                }
                else
                    field(155, 12, 26);
                if (!item.payload.empty())
                    font.draw(dst, 435, y + 17, 13, item.is_read ? "READ" : "NEW",
                              item.is_read ? mint : brass);
            }
            else if (ledger)
            {
                field(45, 0, 12);
                field(183, 12, 14);
                field(373, 26, 12);
            }
            else if (bank && i < 2)
            {
                field(30, 0, 18);
                field(231, 18, 20);
            }
            else
            {
                int x = option ? 69 : 30;
                int size = 17;
                while (size > 12 && font.measure(size, line) > 482 - x)
                    --size;
                font.draw(dst, x, y + 18, size, line, option ? paper : mint);
            }
        }
        auto button = [&](const Action &action)
        {
            auto [x, w, key, label] = action;
            bool hot = hover == key;
            rect(dst, x, 340, w, 30, hot ? 0xff405d53 : 0xff254749);
            int left = x + (w - font.measure(16, label)) / 2;
            font.draw(dst, left, 361, 16, label, hot ? paper : mint);
            if (label == "BACK")
                return;
            size_t offset = key == 'X' ? 1 : 0;
            left += font.measure(16, label.substr(0, offset));
            font.draw(dst, left, 361, 16, label.substr(offset, key ? 1 : 2), brass);
        };
        if (confirming(g))
        {
            button(yes);
            button(no);
        }
        else if (g.page())
            center(362, 16, "Space or click to continue", brass);
        else if (leave)
        {
            auto back = exitButton;
            if (heading == "Bulletin Board")
                back.label = "BACK";
            button(back);
            if (more)
                button(moreButton);
        }
        else if (typing(g) && g.pc < 0x2000)
            button(finish);
        else if (typing(g))
            center(362, 16, "Enter to confirm", brass);
        else if (g.m[0x9c])
            center(362, 15, "Click a row or press its key", mint);
    }
};
} // namespace neuro
