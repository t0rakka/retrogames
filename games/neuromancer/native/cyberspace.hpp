#pragma once
#include "panels.hpp"
#include <cmath>

namespace neuro
{
// The overlay owns movement, collision, prices and ICE. Render from its world
// coordinates so neither of its alternating bitmap banks needs to be sampled.
struct Cyberspace
{
    using Surface = Panels::Surface;
    using Color = uint32_t;
    static constexpr int horizon = 114;
    mango::image::Bitmap sky;
    explicit Cyberspace(const mango::image::Format &format) : sky(vgaWidth, horizon, format)
    {
        // Layered sunset and a distant, backlit skyline.
        unsigned seed = 1988;
        auto random = [&] { return (seed = seed * 1664525u + 1013904223u) >> 16; };
        for (int y = 0; y < horizon; ++y)
        {
            auto row = sky.address<Color>(0, y);
            for (int x = 0; x < vgaWidth; ++x)
            {
                double cloud = std::sin(x * .036 + y * .14) + .5 * std::sin(x * .089 - y * .32);
                int depth = std::clamp(int(256.0 * y / horizon + cloud * 5 + random() % 5), 0, 256);
                auto c = Typeface::mix(0xff061023, 0xff69455c, depth);
                c = Typeface::mix(c, 0xffffb766, depth * depth * depth / 65536);
                if (y < 62 && random() % 330 == 0)
                    c = Typeface::mix(c, 0xffffedc5, random() % 170);
                row[x] = c;
            }
        }
        for (int layer = 0; layer < 3; ++layer)
            for (int x = 0; x < vgaWidth;)
            {
                int w = std::min(vgaWidth - x, 3 + int(random() % 12));
                int h = 2 + int(random() % 14) + (random() % 5 == 0 ? 13 : 0);
                h = std::max(2, h - layer * 4 + int(std::abs(x - 256) * .04));
                Color wall = Typeface::mix(0xff824c50, 0xff141929, 70 + layer * 87);
                Pax::rect(sky, x, horizon - h, w, h, wall);
                if (h > 17)
                {
                    Pax::rect(sky, x + w / 2, horizon - h - 7, 1, 7, wall);
                    Pax::rect(sky, x + w / 2, horizon - h - 7, 1, 1, 0xffff9d74);
                }
                for (int j = 2; j < h; j += 3)
                    for (int i = 1; i < w - 1; i += 3)
                        if (random() % 5 == 0)
                            Pax::rect(sky, x + i, horizon - j, 1, 1, 0xffe99464);
                x += w;
            }
    }

    static void dot(const Surface &dst, int x, int y, Color color, int strength)
    {
        if (x >= 0 && x < vgaWidth && y >= 0 && y < sceneHeight)
        {
            auto &p = *dst.address<Color>(x, y);
            p = Typeface::mix(p, color, std::clamp(strength, 0, 256));
        }
    }

    // Flight checks the destination against the masks at $7892 before
    // each 16-unit step. Shade from halfway to the first blocked position.
    struct FlightBounds
    {
        int west, east, south, north;

        explicit FlightBounds(const Game &g)
        {
            if (g.m[0xfa2c] || g.m[0xc1c3]) // EasyRider or automatic return
            {
                west = south = -4096;
                east = north = 4096;
                return;
            }
            int x = word(g, 0xc343), z = word(g, 0xc345);
            int mx = g.m[0x7894], mz = g.m[0x7892];
            // On a boundary (EasyRider just switched off), either side is open.
            west = ((x - 1) & ~mx) + 8;
            east = (x | mx) + 1 - 8;
            south = ((z - 1) & ~mz) + 8;
            north = (z | mz) + 1 - 8;
        }
        bool blocked(int x, int z) const
        {
            return x < west || x > east || z < south || z > north;
        }
    };

    static void grid(const Surface &dst, int east, int north, const FlightBounds &bounds)
    {
        for (int y = horizon; y < sceneHeight; ++y)
        {
            auto row = dst.address<Color>(0, y);
            float d = y - horizon + 1;
            float z = 108.f / d + north / 16.f;
            float stripe = std::abs(z - std::round(z)) * d * d / 108.f;
            // Nodes project at 1728 / (distance + 16), including the current position.
            float worldZ = (z - 1.f) * 16;
            float depth = std::min(worldZ - bounds.south, bounds.north - worldZ) * d * d / 1728.f;
            auto floor = Typeface::mix(0xff07101c, 0xff285063, int(2300 / (d + 8)));
            for (int x = 0; x < vgaWidth; ++x)
            {
                float u = (x - 256) / (d * 3.f) + east / 16.f;
                float seam = std::abs(u - std::round(u)) * d * 3.f;
                int light = std::max(0, int(185 - 126 * std::min(stripe, seam)));
                light += std::max(0, int(112 - 32 * (stripe + seam)));
                float worldX = u * 16;
                float side = std::min(worldX - bounds.west, bounds.east - worldX) * d * (3.f / 16);
                float edge = std::min(depth, side);
                auto c = edge < 0 ? Typeface::mix(0xff420f1d, 0xffff5656, std::min(light, 256))
                                  : Typeface::mix(floor, 0xff62cbc9, std::min(light, 256));
                if (std::abs(edge) < 2)
                    c = Typeface::mix(c, 0xffff8571, int(230 - 110 * std::abs(edge)));
                row[x] = Typeface::mix(c, 0xffffb76a, int(243 / (1 + d * .17f)));
            }
        }
    }

    // A rotating faceted spindle, shaded per face with luminous seams.
    static void node(const Surface &dst, int cx, int base, int r, int kind, unsigned ticks)
    {
        constexpr Color glass[] = {0xff94b9ff, 0xffe88cdc, 0xff6ce8bc, 0xffffac45};
        Color hue = glass[std::clamp(kind, 0, 3)];
        int cy = base - r - 7;
        float phase = ticks * .014f;
        for (int j = -r; j <= r; ++j)
        {
            float y = float(j) / r;
            float width = r * (1.f - std::abs(y) * .61f - std::pow(std::abs(y), 6.f) * .38f);
            for (int i = -int(width); i <= int(width); ++i)
            {
                float u = i / width;
                float a = u * 1.65f + phase + y * (j < 0 ? -.7f : .7f);
                float edge = std::abs(a - std::round(a));
                float shine = .5f + .5f * std::cos(std::floor(a) * 1.6f - phase * 1.6f + .6f);
                int light = int(38 + shine * 142 - 40 * y + 20 * std::sin(y * 14 + u * 5));
                auto c = Typeface::mix(0xff281430, hue, std::clamp(light, 0, 256));
                int rim = std::max({int(215 - edge * r * 32), int(245 - (width - std::abs(i)) * 160),
                                    int(195 - std::abs(j) * 95), int(shine * shine * 124 - 130 * y)});
                dot(dst, cx + i, cy + j, Typeface::mix(c, 0xfffff1b1, std::clamp(rim, 0, 256)), 256);
            }
        }
        for (int i = -r; i <= r; ++i)
        {
            int dy = int(.15f * std::sqrt(float(r * r - i * i)));
            dot(dst, cx + i, base + dy, hue, 180);
            dot(dst, cx + i, base - dy, hue, 180);
        }
    }

    static int word(const Game &g, int p)
    {
        return g.m[p] | (g.m[p + 1] << 8);
    }
    static void shots(const Game &g, const Surface &dst)
    {
        // Sprites 0 and 1 carry the outgoing and incoming shots. Follow their
        // actual trajectories, including the pause on impact.
        const auto &vic = g.bands[0];
        for (int i = 0; i < 2; ++i)
        {
            if (!(vic[0x15] & (1 << i)))
                continue;
            int y = gameY(vic[2 * i + 1] + 10 - 54);
            int x = 256 + (i ? 12 : -12);
            Color color = i ? 0xffff623d : 0xff5efaff;
            for (int j = -10; j <= 10; ++j)
                for (int k = -10; k <= 10; ++k)
                {
                    int d = j * j + k * k;
                    dot(dst, x + k, y + j, color, 240 - 2 * d);
                    dot(dst, x + k, y + j, 0xffffefcf, 256 - 7 * d - 60 * std::abs(j * k));
                }
        }
    }

    void scene(const Game &g, const Surface &dst)
    {
        int east = word(g, 0xc343), north = word(g, 0xc345);
        dst.blit(0, 0, sky);
        grid(dst, east, north, FlightBounds(g));
        if (g.iceActive())
        {
            node(dst, 256, 169, 72, 3, g.ticks);
            // The ring pulses while the database's ICE is active.
            for (int i = 0; i < 80; ++i)
            {
                float a = i * .07854f + .012f * g.ticks;
                int x = 256 + int(95 * std::cos(a)), y = 159 + int(20 * std::sin(a));
                int height = 8 + int(5 * std::sin(5 * a + .1f * g.ticks));
                Pax::rect(dst, x, y - height, 3, height, 0xff4987be);
                Pax::rect(dst, x, y - height, 3, 2, 0xffb3f4ff);
            }
            return;
        }
        // The flight routine at $7958 visits 38 databases in a 64-unit
        // forward range. Draw distant nodes first on the same 16-unit grid.
        struct Point
        {
            int x, z, kind;
        };
        std::array<Point, Game::siteCount> visible;
        int n = 0;
        for (int i = 0; i < Game::siteCount; ++i)
        {
            int z = word(g, 0x836b + i * 2) - north;
            int x = word(g, 0x831f + i * 2) - east;
            if (z >= 0 && z < 64)
                visible[n++] = {x, z, g.m[0x83b7 + i] / 26};
        }
        std::sort(visible.begin(), visible.begin() + n, [](auto a, auto b) { return a.z > b.z; });
        for (int i = 0; i < n; ++i)
        {
            auto [x, z, kind] = visible[i];
            int d = 1728 / (z + 16), cx = 256 + x * 3 * d / 16;
            if (cx >= -d && cx < vgaWidth + d)
                node(dst, cx, horizon + d, d * 9 / 10, kind, g.ticks);
        }
    }

    static void flatline(const Game &g, const Surface &dst, Panels &panel)
    {
        panel.prepareText(g);
        panel.buttons.clear();
        Pax::rect(dst, 0, 0, vgaWidth, vgaHeight, Pax::ink);
        constexpr int left = 46, width = vgaWidth - 2 * left, baseline = 200;
        for (int x = left; x <= left + width; x += 14)
            Pax::rect(dst, x, baseline - 56, 1, 113, 0xff172c2c);
        for (int y = baseline - 56; y <= baseline + 56; y += 14)
            Pax::rect(dst, left, y, width, 1, 0xff172c2c);

        // Scroll the last two beats off the monitor, then sweep a flat trace.
        unsigned age = g.ticks - g.flatlineStart;
        int shift = int(std::min(age, 140u)) * 3;
        int sweep = int(age * 3 % width);
        int previous = baseline;
        for (int x = 0; x < width; ++x)
        {
            int u = x + shift;
            int y = baseline;
            if (u < 336)
            {
                auto peak = [u](int center, int slope, int height) {
                    return std::max(0, height - slope * std::abs(u % 168 - center));
                };
                y += peak(67, 3, 10) - peak(75, 7, 46) + peak(83, 4, 21) - peak(111, 1, 10);
            }
            int top = std::min(y, previous), h = 1 + std::abs(y - previous);
            int glow = std::max(0, 240 - 4 * ((sweep + width - x) % width));
            Pax::rect(dst, left + x, top - 1, 1, h + 3, 0xff512a26);
            Pax::rect(dst, left + x, top, 1, h + 1, Typeface::mix(0xffdb5942, 0xffffcf91, glow));
            previous = y;
        }
        auto center = [&](int y, int size, std::string_view label, Color color) {
            panel.text.draw(dst, (vgaWidth - panel.text.measure(size, label)) / 2, y, size, label, color);
        };
        center(121, 24, "FLATLINE", 0xffff8967);
        center(291, 16, "Neural link lost", Pax::paper);
        if (g.fighting)
        {
            auto bubble = Panels::speech(g);
            if (bubble.rows)
                panel.dialogue(g, dst, bubble);
        }
        if (g.page())
            panel.spacePrompt(dst, 272, 222);
    }

    static void combatDeck(const Game &g, const Surface &dst, Panels &panel, bool interactive = true)
    {
        std::array<int, 48> keys;
        int count = 0;
        if (g.fighting)
            for (int skill : {10, 9, 11, 12, 13, 14, 6})
                if (g.m[0xc300 + skill] != 0xff)
                    keys[count++] = Game::skillKey + skill;
        for (int slot = 0; slot < 32; ++slot)
            if (g.combatSoftware(slot, g.fighting))
                keys[count++] = Game::programKey + slot;

        if (!count)
            return;
        auto &font = panel.text;
        constexpr int columns = Game::pageSize / 2;
        int pages = (count + Game::pageSize - 1) / Game::pageSize;
        int page = g.quickPage % pages;
        int visible = std::min(count - page * Game::pageSize, Game::pageSize);
        int stride = pages > 1 ? 91 : 100;
        int top = sceneHeight - (visible > columns ? 67 : 34);
        int left = pages > 1 ? 6 : (vgaWidth - std::min(visible, columns) * stride) / 2 + 1;
        for (int i = 0; i < visible; ++i)
        {
            int key = keys[page * Game::pageSize + i];
            int x = left + i % columns * stride, y = top + i / columns * 33, w = stride - 3;
            bool available = key < Game::skillKey || g.combatSkill(key - Game::skillKey);
            bool queued = g.combatCommand == key || g.quickKey == key;
            bool hot = interactive && available && panel.listHover == key;
            if (interactive && available)
                panel.buttons.push_back({x, y, w, 31, key});
            Pax::rect(dst, x, y, w, 31, queued || hot ? Pax::brass : available ? 0xff467277 : 0xff334143);
            Pax::rect(dst, x + 1, y + 1, w - 2, 29, queued || hot ? 0xff59472e : 0xff102323);
            if (key >= Game::skillKey)
            {
                int skill = key - Game::skillKey;
                auto name = g.itemName(0x43 + skill);
                int size = 13;
                while (size > 10 && font.measure(size, name) > w - 4)
                    --size;
                constexpr auto dim = 0xff8a9c9b;
                font.draw(dst, x + (w - font.measure(size, name)) / 2, y + 13, size, name, available ? Pax::paper : dim);
                auto level = fmt::format("Lv {}", g.m[0xc300 + skill] + 1);
                font.draw(dst, x + (w - font.measure(12, level)) / 2, y + 27, 12, level, available ? Pax::mint : dim);
                continue;
            }
            int slot = key - Game::programKey;
            int record = 0xc380 + slot * 4;
            auto label = fmt::format("{} {}.0", g.itemName(g.m[record]), g.m[record + 1]);
            int size = 13;
            while (size > 10 && font.measure(size, label) > w - 5)
                --size;
            font.draw(dst, x + (w - font.measure(size, label)) / 2, y + 13, size, label, Pax::paper);
            bool ice = g.combatSoftware(slot, false);
            bool bug = g.m[record + 2];
            int badges = ice && bug ? 81 : ice ? 37 : 42;
            if (ice || bug)
                panel.softwareBadges(g, dst, slot, y + 16, x + (w - badges) / 2 - (ice ? 0 : 39), true);
            else
                font.draw(dst, x + (w - font.measure(11, "AI")) / 2, y + 26, 11, "AI", Pax::brass);
        }
        if (pages > 1)
        {
            int key = Game::pageKey + (page + 1) % pages;
            int y = sceneHeight - 34;
            if (interactive)
                panel.buttons.push_back({461, y, 45, 31, key});
            Pax::rect(dst, 461, y, 45, 31, panel.listHover == key ? 0xff59472e : 0xff1a3030);
            font.draw(dst, 468, y + 13, 13, "More", Pax::paper);
            font.draw(dst, 475, y + 26, 12, fmt::format("{}/{}", page + 1, pages), Pax::brass);
        }
    }

    static void hud(const Game &g, const Surface &dst, Panels &panel)
    {
        if (g.inCombat())
            shots(g, dst);
        panel.prepareText(g);
        panel.buttons.clear();
        bool window = g.m[0x51d5] == 2;
        // The AI speaks before the first input poll. Keep the skill layout
        // visible without taking clicks away from dialogue or an open menu.
        if (g.fighting && g.m[0xfb00] < 0x80 && (g.page() || (window && !g.combatProgram())))
            combatDeck(g, dst, panel, false);
        if (g.diskOpen() || (window && g.m[0x51d6] == 6 && g.m[0x51d7] == 32 && g.m[0x51da] == 16))
        {
            panel.drawList(g, dst);
            return;
        }

        auto &font = panel.text;
        int east = word(g, 0xc343), north = word(g, 0xc345);
        Pax::rect(dst, 0, sceneHeight, vgaWidth, vgaHeight - sceneHeight, Pax::ink);
        Pax::rect(dst, 0, sceneHeight, vgaWidth, 2, 0xff987849);
        font.draw(dst, 14, 270, 16, fmt::format("Zone {}      X {:03}    Y {:03}", g.m[0xc32d], east, north),
                  Pax::mint);
        font.draw(dst, 208, 270, 16, fmt::format("Constitution {}", word(g, 0xc32e)), Pax::paper);
        auto balance = fmt::format("${}", g.cash());
        font.draw(dst, 498 - font.measure(16, balance), 270, 16, balance, Pax::brass);
        Pax::rect(dst, 14, 280, 484, 1, 0xff39514e);
        auto button = [&](int x, int y, int w, int key, std::string_view label, int pos = 0) {
            panel.buttons.push_back({x, y, w, 26, key});
            bool hot = panel.listHover == key || g.combatCommand == key;
            Pax::rect(dst, x, y, w, 26, hot ? 0xff59472e : 0xff1a3030);
            int next = x + (w - font.measure(16, label)) / 2;
            next = font.draw(dst, next, y + 19, 16, label.substr(0, pos), Pax::paper);
            next = font.draw(dst, next, y + 19, 16, label.substr(pos, 1), 0xffffd859);
            font.draw(dst, next, y + 19, 16, label.substr(pos + 1), Pax::paper);
        };
        if (window && g.m[0x51d6] == 8 && g.m[0x51d7] == 32 && g.m[0x51da] == 15)
        {
            std::string_view prompt = "Enter database?";
            font.draw(dst, (512 - font.measure(20, prompt)) / 2, 314, 20, prompt, Pax::paper);
            button(150, 333, 100, 'Y', "Yes");
            button(262, 333, 100, 'N', "No");
            return;
        }
        if (g.inCombat())
            font.draw(dst, 14, 25, 16, fmt::format("{}  {}", g.fighting ? "AI" : "ICE", word(g, 0xfa04)),
                      Pax::paper);
        auto programLine = [&](int row) {
            std::string s;
            for (int x = 9; x < 27; ++x)
                s += panel.read(g, x, row, 1);
            s.erase(s.find_last_not_of(' ') + 1);
            s.erase(0, s.find_first_not_of(' '));
            return s;
        };
        // Keep the action bar available while the shot is in flight.
        if (g.combatProgram())
        {
            font.draw(dst, 100, 25, 16, programLine(17), Pax::mint);
        }
        else if (window || g.page())
        {
            int line = 0;
            for (int row = 17; row <= 22; ++row)
            {
                auto s = programLine(row);
                if (!s.empty())
                {
                    font.draw(dst, 28, 296 + line * 16, 16, s, line ? Pax::paper : Pax::mint);
                    ++line;
                }
            }
            if (g.page())
                panel.spacePrompt(dst, 272, 222);
            return;
        }
        if (!g.programNotice.empty())
            font.draw(dst, 498 - font.measure(16, g.programNotice), 25, 16, g.programNotice, Pax::brass);
        if (g.inCombat())
        {
            combatDeck(g, dst, panel);
            auto status = g.fighting ? "AI active" : "ICE active";
            font.draw(dst, 21, 336, 17, g.combatCommand ? "Queued" : status, Pax::brass);
            int y = 33;
            for (const auto &line : g.probeReport)
                if (!line.empty())
                {
                    Pax::rect(dst, 10, y, font.measure(15, line) + 10, 19, Pax::ink);
                    font.draw(dst, 15, y + 15, 15, line, y == 33 ? Pax::brass : Pax::mint);
                    y += 19;
                }
        }
        else
        {
            auto arrow = [&](int x, int y, int dx, int dy, int key) {
                panel.buttons.push_back({x - 17, y - 13, 34, 26, key});
                Pax::rect(dst, x - 17, y - 13, 34, 26, panel.listHover == key ? 0xff59472e : 0xff1a3030);
                for (int a = -6; a <= 6; ++a)
                    for (int b = -6; b <= 6; ++b)
                        if (std::abs(b) <= 1 || std::abs(a + std::abs(b) - 5) <= 1)
                            Pax::rect(dst, x + a * dx - b * dy, y + a * dy + b * dx, 1, 1, Pax::mint);
            };
            arrow(69, 301, 0, -1, 'O');
            arrow(69, 359, 0, 1, 'L');
            arrow(31, 330, -1, 0, 'K');
            arrow(107, 330, 1, 0, ':');
        }
        button(142, 288, 117, 'I', "Software [I]", 10);
        button(265, 288, 117, 'S', "Skills [Z]", 8);
        button(142, 317, 117, 'R', "ROM");
        button(265, 317, 117, 'D', "Files");
        button(142, 346, 117, 'E', "Erase");
        if (!g.fighting)
            button(265, 346, 117, 'X', "Jack Out [X]", 10);

        // North up. Each grid interval spans two flight steps (32 units).
        constexpr int range = 96;
        auto offset = [](int units) { return int(std::round(units * 38.0 / range)); };
        FlightBounds bounds(g);
        Pax::rect(dst, 400, 288, 98, 84, 0xff102323);
        int left = 449 + offset(bounds.west - east), right = 449 + offset(bounds.east - east);
        int top = 330 - offset(bounds.north - north), bottom = 330 - offset(bounds.south - north);
        for (int y = 288; y < 372; ++y)
        {
            auto row = dst.address<Color>(0, y);
            for (int x = 400; x < 498; ++x)
            {
                int edge = std::min({x - left, right - x, y - top, bottom - y});
                if (edge <= 0)
                    row[x] = edge ? 0xff491820 : 0xffe96959;
            }
        }
        for (int x = -range; x <= range; x += 32)
            for (int z = -range; z <= range; z += 32)
            {
                int u = 449 + offset(x), v = 330 - offset(z);
                Color color = bounds.blocked(east + x, north + z) ? 0xff944044 : 0xff395c59;
                Pax::rect(dst, u - 1, v, 3, 1, color);
                Pax::rect(dst, u, v - 1, 1, 3, color);
            }
        for (int i = 0; i < Game::siteCount; ++i)
        {
            int x = word(g, 0x831f + i * 2) - east, z = word(g, 0x836b + i * 2) - north;
            if (std::abs(x) > range || std::abs(z) > range)
                continue;
            int u = 447 + offset(x), v = 328 - offset(z);
            if (g.visitedSites.contains(g.siteBlock(i)))
            {
                Pax::rect(dst, u, v, 5, 5, 0xff63cced);
                Pax::rect(dst, u + 1, v + 1, 3, 3, Pax::ink);
            }
            else
                Pax::rect(dst, u, v, 5, 5, Pax::brass);
        }
        Pax::rect(dst, 448, 327, 3, 7, Pax::mint);
        Pax::rect(dst, 446, 329, 7, 3, Pax::mint);
    }
};
} // namespace neuro
