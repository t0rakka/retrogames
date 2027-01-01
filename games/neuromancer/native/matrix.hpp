#pragma once
#include "type.hpp"
#include <cmath>

namespace neuro
{
// The battle floor and AI portrait are one static bitmap. Rebuild that
// layer only, leaving the changing character cells and projectiles live.
struct Matrix
{
    using Bitmap = mango::image::Bitmap;
    Bitmap masks, arena;
    int loaded = -1;
    Matrix(const mango::image::Format &fmt)
        : masks((std::filesystem::path(GAME_ROOT) / "data/masks.jpg").string(), fmt),
          arena(vgaWidth, sceneHeight, fmt)
    {
        if (masks.width != 768 || masks.height != 1024)
            throw std::runtime_error("Invalid AI portraits");
    }
    void prepare(int id)
    {
        if (id == loaded)
            return;
        loaded = id;
        for (int y = 0; y < sceneHeight; y++)
        {
            auto row = arena.address<uint32_t>(0, y);
            for (int x = 0; x < vgaWidth; x++)
            {
                // Evaluate the original floor perspective at native pixel centers.
                int dx = (2 * x + 1) * 480 / vgaWidth - 480;
                int depthY = (2 * y + 1) * 192 / sceneHeight, dy = depthY - 118;
                int gap = depthY - 69;
                auto sky = Typeface::mix(0xff08121b, 0xff779780, std::clamp(depthY * 3, 0, 240));
                if (gap > 0)
                {
                    float across = dx * 1.65f / gap, depth = 1280.f / gap;
                    float a = std::abs(across - std::round(across)), b = std::abs(depth - std::round(depth));
                    int seam = std::clamp(int(270 - std::min(a, b) * 6200), 0, 256);
                    int shade = std::clamp(115 - gap / 4 + int(std::sin(across * 2 + depth) * 12), 0, 256);
                    sky = Typeface::mix(0xff0a151d, 0xff708984, shade);
                    sky = Typeface::mix(sky, 0xff060b13, seam);
                    sky = Typeface::mix(sky, 0xffa3be9c, std::max(0, 225 - gap * 4));
                }
                int radius = dx * dx + dy * dy;
                sky = Typeface::mix(sky, 0xff000000, std::clamp((52000 - radius) / 110, 0, 256));
                if (std::abs(dx) < 127 && std::abs(dy) < 127)
                {
                    auto c = *masks.address<uint32_t>(128 + dx + 256 * (id % 3), 128 + dy + 256 * (id / 3));
                    sky = Typeface::mix(sky, c, std::clamp((int((c >> 16) & 255) - 4) * 6, 0, 256));
                }
                row[x] = sky;
            }
        }
    }
};
} // namespace neuro
