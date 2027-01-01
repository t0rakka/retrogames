#pragma once
#include <algorithm>
namespace neuro
{
constexpr int vgaWidth = 512, vgaHeight = 384;
// Round shared edges to keep neighboring cells flush. UI layout is 320x240, game cells are 320x200.
constexpr int px(int logical)
{
    return (logical * vgaWidth + 160) / 320;
}
constexpr int gameY(int row)
{
    return (row * vgaHeight + 100) / 200;
}
constexpr int sceneHeight = gameY(128);
static_assert(sceneHeight == px(154) && sceneHeight == 246);

// The Chatsubo floor begins below the wall trim. Keep the full movement
// range and south doorway while fitting the original rows 36..56 to the floor.
constexpr int floorY(int room, int row)
{
    if (room == 0)
        return 234 - (std::clamp(56 - row, 0, 20) * 26 + 10) / 20;
    // The Cheap Hotel wall ends at y=222. Fit rows 36..56 to the narrow floor.
    if (room == 6)
        return 226 + (std::clamp(row - 36, 0, 20) * 14 + 10) / 20;
    return std::clamp(gameY(row + 66), 189, 240);
}

// Inverse of px() for an individual framebuffer pixel.
constexpr int logicalAt(int pixel)
{
    return ((2 * pixel + 1) * 320 - 1) / (2 * vgaWidth);
}
constexpr int gameRowAt(int pixel)
{
    return ((2 * pixel + 1) * 200 - 1) / (2 * vgaHeight);
}
} // namespace neuro
