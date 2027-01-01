#pragma once
#include "type.hpp"
#include "game.hpp"
namespace neuro
{
struct People
{
    using Surface = mango::image::Surface;
    mango::image::Bitmap hero, cast, talk, lupus, alley;
    struct Stance
    {
        int height, padding, shadowRadius;
    };
    std::array<Stance, 16> stances;
    // Use the same row sampling as paint(). Ignore faint edge pixels and
    // measure the stance across the bottom four rows of each pose.
    static Stance stance(const Surface &sheet, int frame)
    {
        // Walking cells have more transparent margin than the idle row.
        int heroHeight = frame < 12 ? 144 : 134;
        int bottom = -1, span = 0;
        for (int j = heroHeight - 1; j >= 0 && (bottom < 0 || bottom - j < 4); --j)
        {
            auto row = sheet.address<uint32_t>(frame % 4 * 96, frame / 4 * 126 + j * 126 / heroHeight);
            for (int i = 0; i < 96; ++i)
                if ((row[i] >> 24) >= 100)
                {
                    if (bottom < 0)
                        bottom = j;
                    span = std::max(span, std::abs(i - 48));
                }
        }
        if (bottom < 0)
            throw std::runtime_error("Empty walk frame");
        return {heroHeight, heroHeight - bottom, std::max(20, span * heroHeight / 126 + 6)};
    }
    People(const mango::image::Format &fmt)
        : hero((fs::path(GAME_ROOT) / "data/walk.png").string(), fmt),
          cast((fs::path(GAME_ROOT) / "data/cast.png").string(), fmt),
          talk((fs::path(GAME_ROOT) / "data/talk.png").string(), fmt),
          lupus((fs::path(GAME_ROOT) / "data/lupus.png").string(), fmt),
          alley((fs::path(GAME_ROOT) / "data/alley.png").string(), fmt)
    {
        for (auto sheet : {&lupus, &alley})
            if (sheet->width != 192 || sheet->height != 126)
                throw std::runtime_error("Invalid actor poses");
        for (auto sheet : {&hero, &cast, &talk})
            if (sheet->width != 384 || sheet->height != 504)
                throw std::runtime_error("Invalid actor sheet");
        for (int i = 0; i < 16; ++i)
            stances[i] = stance(hero, i);
    }
    static void paint(const Surface &dst, const Surface &sheet, int frame, int center, int feet, bool flip,
                      int clip, int height)
    {
        int width = (height * 96 + 63) / 126;
        int x = center - width / 2, y = feet - height;
        for (int j = 0; j < height && y + j < clip; j++)
        {
            if (y + j < 0)
                continue;
            auto src = sheet.address<uint32_t>(frame % 4 * 96, frame / 4 * 126 + j * 126 / height);
            auto out = dst.address<uint32_t>(0, y + j);
            for (int i = 0; i < width; i++)
            {
                if (x + i < 0 || x + i >= dst.width)
                    continue;
                int u = i * 96 / width;
                auto c = src[flip ? 95 - u : u];
                if (c >> 24)
                    out[x + i] = Typeface::mix(out[x + i], c, c >> 24);
            }
        }
    }
    static void shadow(const Surface &dst, int x, int y, int radius = 20)
    {
        for (int j = -3; j <= 3; j++)
            for (int i = -radius; i <= radius; i++)
            {
                int shade = 128 - 128 * i * i / (radius * radius) - j * j * 12;
                if (shade <= 0 || x + i < 0 || x + i >= dst.width || y + j < 0 || y + j >= sceneHeight)
                    continue;
                auto &pixel = *dst.address<uint32_t>(x + i, y + j);
                pixel = Typeface::mix(pixel, 0, shade);
            }
    }
    // Slots in the room actor table are stable. The VIC display list is
    // sorted every frame and also contains props like the bar's flyby.
    void render(const Game &g, const Surface &dst)
    {
        auto &m = g.m;
        bool gesture = (g.ticks / 65 + g.room) % 3 == 1;
        auto &pose = gesture ? talk : cast;
        struct Role
        {
            int room, frame, bar; // Counter edge in framebuffer pixels.
        };
        constexpr Role roles[] = {
            {0, 0, 143},  {1, 1, 0},    {3, 2, 133}, {5, 2, 140},  {7, 14, 0},    {9, 3, 0},     {10, 4, 0},
            {11, 11, 141}, {18, 5, 161}, {19, 6, 0},  {21, 6, 160}, {23, 9, 0},    {24, 2, 142},
            {26, 6, 145}, {27, 3, 0},  {28, 5, 154}, {31, 7, 128}, {33, 10, 163}, {35, 12, 0},
            {39, 11, 0},  {43, 13, 0},  {44, 1, 0},  {45, 8, 0},   {49, 11, 0},  {52, 15, 0}};
        // Two-pose sheets use fixed floor marks in the painted rooms.
        if ((g.room == 22 || g.room == 25) && m[3] != 255)
        {
            constexpr int center = 286, feet = 207;
            bool street = g.room == 25;
            shadow(dst, center, feet, street ? 13 : 21);
            paint(dst, street ? alley : lupus, gesture ? 1 : 0, center, feet + 2, false, sceneHeight, 124);
        }
        for (auto role : roles)
        {
            if (role.room != g.room || m[3] == 255)
                continue;
            int center = std::clamp(px(m[11] * 2 + 12), 29, vgaWidth - 29);
            int feet = role.bar ? role.bar + 56 : std::clamp(gameY(m[15] + 65), 196, 235);
            if (!role.bar)
                shadow(dst, center, feet);
            paint(dst, pose, role.frame, center, feet, false, role.bar ? role.bar : sceneHeight, 124);
        }
        if (!m[0x33] || m[2] == 255 || m[14] >= 128)
            return;
        int dir = m[2] >= 28 ? 0 : m[2] >= 22 ? 2 : m[2] >= 12 ? 3 : 1;
        constexpr int idle[] = {15, 12, 14, 13}, walk[] = {8, 0, 4, 0};
        bool moving = g.walking();
        if (moving)
            dir = m[0x5adb];
        // The visual stride is independent of movement and room script timing.
        constexpr unsigned ticksPerPose = 8; // 160 ms at 50 Hz
        int frame = moving ? walk[dir] + int((g.ticks / ticksPerPose) % 4) : idle[dir];
        int center = std::clamp(px(m[10] * 2 + 12), 26, vgaWidth - 26);
        int feet = floorY(g.room, m[14]);
        const auto &poseFeet = stances[frame];
        shadow(dst, center, feet, poseFeet.shadowRadius);
        paint(dst, hero, frame, center, feet + poseFeet.padding, moving && dir == 3, sceneHeight,
              poseFeet.height);
    }
};
} // namespace neuro
