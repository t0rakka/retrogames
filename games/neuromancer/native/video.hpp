#pragma once
#include "game.hpp"
#include "people.hpp"
#include "matrix.hpp"
#include "cyberspace.hpp"
#include "panels.hpp"
#include <mango/mango.hpp>
#include <memory>

namespace neuro
{
using namespace mango::image;
using Pixel = std::uint32_t;
constexpr Pixel palette[] = {0xff000000, 0xffffffff, 0xff88343d, 0xff76c7c7, 0xff913e99, 0xff56ac4d,
                             0xff37359c, 0xffede470, 0xff975429, 0xff573900, 0xffc96b71, 0xff494949,
                             0xff7d7d7d, 0xffa9ff9f, 0xff7774e5, 0xffb3b3b3};

inline auto format()
{
    return Format(32, Format::UNORM, Format::BGRA, 8, 8, 8, 8);
}
inline std::string roomName(int room)
{
    return fmt::format("room-{:03}.png", room);
}

struct Video
{
    std::unique_ptr<Bitmap> finale;
    Matrix matrix{format()};
    Cyberspace net{format()};
    Bitmap last{vgaWidth, vgaHeight, format()};
    Panels panels{format()};
    People people{format()};
    int loaded = -2;
    fs::path directory = fs::path(GAME_ROOT) / "data" / "rooms";
    std::unique_ptr<Bitmap> art;
    std::string reload(int room)
    {
        loaded = room;
        art.reset();
        auto path = directory / roomName(room);
        try
        {
            if (!fs::exists(path))
                path.replace_extension(".jpg");
            if (!fs::exists(path))
                return "Original artwork";
            // Mango resolves indexed PNG palettes into RGBA before BGRA conversion.
            std::unique_ptr<Bitmap> bitmap;
            if (path.extension() == ".png")
            {
                Bitmap png(path.string(), Format(32, Format::UNORM, Format::RGBA, 8, 8, 8, 8));
                bitmap = std::make_unique<Bitmap>(png, format());
            }
            else
                bitmap = std::make_unique<Bitmap>(path.string(), format());
            if (bitmap->width != vgaWidth || bitmap->height != sceneHeight)
                return "Expected a 512 x 246 PNG or JPEG";
            // The same PAX terminal appears in several paintings.
            if (path.extension() == ".jpg")
            {
                struct Label
                {
                    int room, x, y;
                };
                for (auto label :
                     {Label{0, 218, 77}, Label{6, 225, 52}, Label{7, 365, 60}, Label{40, 256, 77}})
                {
                    if (label.room != room)
                        continue;
                    for (int j = -8; j <= 8; ++j)
                        for (int i = -20; i <= 20; ++i)
                            if (i * i + 6 * j * j < 410)
                                *bitmap->address<Pixel>(label.x + i, label.y + j) = 0xffc7aa77;
                    panels.text.draw(*bitmap, label.x - 14, label.y + 5, 14, "PAX", 0xff162534, 1);
                }
            }
            art = std::move(bitmap);
            return "Loaded " + path.filename().string();
        }
        catch (const std::exception &e)
        {
            return e.what();
        }
    }
    static void tile(const Surface &target, int cell, const Byte *bits, Byte pair, Byte color, Byte bg)
    {
        const Pixel colors[] = {palette[bg & 15], palette[pair >> 4], palette[pair & 15],
                                palette[color & 15]};
        int x = cell % 40 * 8, y = cell / 40 * 8;
        for (int row = 0; row < 8; row++)
        {
            auto out = target.address<Pixel>(0, gameY(y + row));
            for (int i = 0; i < 4; i++)
                std::fill(out + px(x + 2 * i), out + px(x + 2 * i + 2),
                          colors[(bits[row] >> (6 - 2 * i)) & 3]);
            for (int j = gameY(y + row) + 1; j < gameY(y + row + 1); j++)
                std::copy(out + px(x), out + px(x + 8), target.address<Pixel>(px(x), j));
        }
    }
    static void exportRoom(const Game &g, const fs::path &path)
    {
        if (g.room < 0)
            throw std::runtime_error("Room not loaded");
        Bitmap base(vgaWidth, sceneHeight, format());
        for (int cell = 0; cell < 640; cell++)
            tile(base, cell, g.scenery.data() + cell * 8, g.scenery[5120 + cell], g.scenery[5760 + cell], 0);
        auto status = base.save(path.string());
        if (!status)
            throw std::runtime_error(status.info);
    }
    static void actors(const Game &g, const Surface &target, int band, int bank, int replaced)
    {
        auto &vic = g.bands[band];
        int top = band ? 128 : 0, bottom = band ? 200 : 128;
        for (int n = 7; n >= 0; n--)
        {
            const int mask = 1 << n;
            if (!(vic[0x15] & mask) || (mask & replaced))
                continue;
            int x0 = vic[n * 2] + ((vic[0x10] & mask) ? 256 : 0) - 24;
            int y0 = vic[n * 2 + 1] - 54;
            int data = bank + (band ? 14 + n : g.m[0x4e74 + n + (bank ? 8 : 0)]) * 64;
            bool multi = vic[0x1c] & mask;
            int dx = (vic[0x1d] & mask) ? 2 : 1, dy = (vic[0x17] & mask) ? 2 : 1;
            Byte inks[] = {0, vic[0x25], vic[0x27 + n], vic[0x26]};
            for (int y = 0; y < 21 * dy; y++)
            {
                if (y0 + y < top || y0 + y >= bottom)
                    continue;
                for (int x = 0; x < 24 * dx; x++)
                {
                    if (x0 + x < 0 || x0 + x >= 320)
                        continue;
                    int bit = x / dx;
                    Byte b = g.m[data + y / dy * 3 + bit / 8];
                    int code = multi ? (b >> (6 - (bit & 6))) & 3 : ((b >> (7 - (bit & 7))) & 1) * 2;
                    if (!code)
                        continue;
                    int left = px(x + x0), right = px(x + x0 + 1);
                    for (int j = gameY(y + y0); j < gameY(y + y0 + 1); j++)
                        std::fill_n(target.address<Pixel>(left, j), right - left, palette[inks[code] & 15]);
                }
            }
        }
    }
    void render(const Game &g, const Surface &target)
    {
        panels.updateCaret(g);
        if (g.flatlineStart)
        {
            net.flatline(g, target, panels);
            last.blit(0, 0, target);
            return;
        }
        // The overlay header changes before the room has been cleared. On
        // disconnect wait for the room unpack hook even when the room ID is unchanged.
        if (!g.epilogue && !g.m[0xc347] &&
            ((g.m[0x7403] == 1 && g.m[0x7400] == 0x4c && g.m[0x7401] == 4 && g.m[0x7402] == 0x74) ||
             g.returningFromNet))
        {
            target.blit(0, 0, last);
            return;
        }
        if (g.cyberspace() && !g.fighting)
        {
            net.scene(g, target);
            net.hud(g, target, panels);
            last.blit(0, 0, target);
            return;
        }
        // The deck draws its window border before the window stack changes.
        // Keep the completed native frame during the handoff to/from Comlink.
        if (!g.m[0xc347] && g.m[0x7403] == 2 && g.m[0x4868] == 1 &&
            g.m[0x51d5] == 1 && g.indirect(0x6b) == 0xfecc &&
            ((g.m[0x51da] == 15 && g.m[0x400 + 600] == 0xcc) ||
             (g.m[0x51da] == 16 && g.m[0x51d6] == 6 && !Panels::active(g))))
        {
            target.blit(0, 0, last);
            return;
        }
        // Keep the terminal stable while the database clears and rewrites rows.
        if (Panels::databaseOpen(g))
        {
            // The tournament writes its progress before waiting for the result.
            bool playing = (g.pc == 0x4be1 || g.pc == 0x4be3) && g.y == 120 &&
                           g.m[0x102 + g.s] == 0x1e && g.m[0x103 + g.s] == 0x12;
            if (g.menu() || g.page() || Pax::typing(g) || g.confirmingBoardMessage() || g.confirmingMindprobe() || playing ||
                Panels::sequencing(g))
            {
                panels.render(g, target, {});
                last.blit(0, 0, target);
            }
            else
                target.blit(0, 0, last);
            return;
        }
        // Preserve the last complete page while PAX clears and types into
        // the underlying bitmap. No room actors belong on the terminal.
        if (Pax::active(g))
        {
            if (g.page() || Pax::typing(g) || Pax::confirming(g) || (g.m[0x6a] && g.m[0x9c]))
            {
                panels.render(g, target, {});
                last.blit(0, 0, target);
            }
            else
                target.blit(0, 0, last);
            return;
        }
        // Keep the disk panel stable while the original switches prompts or waits for key release.
        if (g.diskOpen() && !g.m[0x6a] && !g.page() && !Pax::typing(g) &&
            !g.confirmingNewGame())
        {
            target.blit(0, 0, last);
            return;
        }
        auto bubble = Panels::speech(g);
        // Keep the last completed frame while the disk loader replaces the
        // bitmap a row at a time. $62c4 is the incoming room ID.
        if (loaded >= 0 && loaded == g.room && g.m[0x62c4] != g.room && !g.m[0xc347] && !g.epilogue)
        {
            target.blit(0, 0, last);
            return;
        }
        if (g.epilogue)
        {
            if (!finale)
                finale =
                    std::make_unique<Bitmap>((fs::path(GAME_ROOT) / "data/finale.jpg").string(), format());
            if (finale->width != vgaWidth || finale->height != px(173))
                throw std::runtime_error("Invalid epilogue artwork");
            target.blit(0, 0, *finale);
            panels.render(g, target, {});
            return;
        }
        if (loaded != g.room)
            reload(g.room);
        auto &m = g.m;
        const bool link = Panels::comlinkOpen(g);
        for (int band = 0; band < 2; band++)
        {
            auto &vic = g.bands[band];
            int bank = (3 - (m[0x9a + band] & 3)) * 0x4000;
            int screen = bank + (vic[0x18] >> 4) * 1024, bitmap = bank + (vic[0x18] & 8) * 1024;
            bool replace = !band && art && !m[0xc347] && bitmap == 0x2000 && screen == 0x400;
            bool battle = !band && g.fighting && m[0xc347] && !bank && m[0xfa15] < 12 && m[0xfa0b] == 1 &&
                          bitmap == 0x2000;
            if (battle)
            {
                matrix.prepare(m[0xfa15]);
                target.blit(0, 0, matrix.arena);
            }
            if (replace)
                target.blit(0, 0, *art);
            for (int cell = band ? 640 : 0; cell < (band ? 1000 : 640); cell++)
            {
                // Comlink's top border overlaps the bottom row of room artwork.
                if (link && cell >= 15 * 40 && cell < 15 * 40 + 22)
                    continue;
                // Attributes are installed before text and removed after it.
                // Exclude incomplete dialogue boxes as well as finished ones.
                if ((battle || replace) &&
                    (bubble.covers(cell) || (m[screen + cell] == 0xca && m[0x10800 + cell] == 1)))
                    continue;
                auto bits = m.data() + bitmap + cell * 8;
                if (battle && std::equal(bits, bits + 8, g.arena.begin() + cell * 8))
                    continue;
                // Keep any cells the original game has changed since loading
                // the room, including popups that overlap the upper panel.
                if (replace && m[screen + cell] == g.scenery[5120 + cell] &&
                    m[0x10800 + cell] == g.scenery[5760 + cell] &&
                    std::equal(bits, bits + 8, g.scenery.begin() + cell * 8))
                    continue;
                // Some terminals still display bitmap cells directly. Use the same
                // blink phase as the native panels, preserving the cell palette.
                if (bitmap + cell * 8 == panels.caretAddress)
                {
                    static constexpr Byte block[] = {0xff, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xc3, 0xff};
                    static constexpr Byte blank[] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
                    bits = panels.text.caretVisible ? block : blank;
                }
                tile(target, cell, bits, m[screen + cell], m[0x10800 + cell], vic[0x21]);
            }
            // The lower split only carries the simulated pointer.
            if (!band)
            {
                // Exit markers belong to the scenery, beneath actors and their shadows.
                panels.drawExits(g, target);
                if (replace)
                    people.render(g, target);
                else if (g.cyberspace())
                {
                    // Preserve live portrait effects. Replace the shots and lower
                    // bitmap bank with the same controls used in ICE combat.
                    actors(g, target, band, bank, 0x03 | (bubble.rows ? 0x80 : 0));
                    net.hud(g, target, panels);
                    if (bubble.rows)
                        panels.dialogue(g, target, bubble);
                    last.blit(0, 0, target);
                    return;
                }
                else
                    actors(g, target, band, bank, bubble.rows ? 0x80 : 0);
            }
        }
        panels.render(g, target, bubble);
        last.blit(0, 0, target);
    }
};
} // namespace neuro
