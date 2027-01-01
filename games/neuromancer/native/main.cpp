#define MANGO_IMPLEMENT_MAIN
#include <mango/mango.hpp>
#include "crt.hpp"
#include "../../../engine/pointer.hpp"
#include "tests.hpp"
#include "footer.hpp"
#include <cstdlib>

using namespace mango;
using namespace mango::vulkan;
using namespace neuro;

namespace
{
fs::path saveDir()
{
    const char *home = std::getenv("HOME");
#ifdef _WIN32
    if (!home)
        home = std::getenv("USERPROFILE");
#endif
    return (home ? fs::path(home) : fs::current_path()) / ".neuromancer";
}

fs::path exportRoom(const Game &game)
{
    auto dir = fs::path(GAME_ROOT) / "build" / "exports";
    fs::create_directories(dir);
    auto path = dir / roomName(game.room);
    Video::exportRoom(game, path);
    return path;
}

void prepare(Game &game)
{
    for (int i = 0; i < 200 && !game.page() && !game.menu(); ++i)
        game.frame();
}

class Neuromancer : public engine::PointerWindow<neuro::Screen>
{
    Game &game;
    Title menu;
    QuitDialog quit;
    ShopReceipt receipt;
    NameDialog naming;
    Notepad notes;
    std::string name;
    Controls controls;
    Video video;
    bool paused = false;
    const bool debug;
    int remaining;
    double elapsed = 0;
    std::string caption;

  public:
    Neuromancer(VulkanContext &context, Game &game, bool smoke, std::string name, bool loaded, bool debug)
        : PointerWindow(context), game(game), name(name), debug(debug),
          remaining(smoke ? 12 : 0)
    {

        setTitle("Neuromancer");
        menu.started = loaded;
        menu.visible = !loaded;
        menu.music.play(menu.visible, *game.drive);
    }
    void onDeviceReady() override
    {
        neuro::Screen::onDeviceReady();
        bakeFooter(menu, *this);
    }
    void showMenu(bool visible)
    {
        video.panels.hover = video.panels.exitHover = -1;
        menu.visible = visible;
        naming.open = false;
        if (game.ended() && visible)
            menu.started = false;
        menu.slots = false;
        menu.row = 0;
        controls = {};
        paused = false;
        elapsed = 0;
        menu.music.play(visible, *game.drive);
    }
    void selectRow()
    {
        int action = menu.row + !menu.started;
        if (menu.slots)
        {
            if (menu.row == 4)
            {
                menu.slots = false;
                menu.row = 1 + menu.started;
                return;
            }
            if (!game.drive->refreshSlot(menu.row))
                return;
        }
        else if (action == 3)
        {
            quit.show();
            return;
        }
        else if (action == 2)
        {
            game.drive->refreshSlots();
            menu.slots = true;
            menu.row = 0;
            return;
        }
        else if (action == 1 && !naming.open)
        {
            naming.show();
            return;
        }
        if (menu.slots || action == 1)
        {
            video.panels.previousRoom = -1;
            video.panels.replies.clear();
            const auto &player = naming.open && !naming.value.empty() ? naming.value : name;
            game = Game(*game.drive, player, menu.slots ? menu.row : -1, game.fast);
            game.noHealthLoss = debug;
            prepare(game);
        }
        menu.started = true;
        showMenu(false);
    }
    void chooseReply()
    {
        controls = {};
        game.confirmReply();
        video.panels.replies.clear();
        elapsed = 0;
    }
    template <typename Key>
    static constexpr char character(Key key, u32 modifiers)
    {
        // Older MANGO installations only expose the keypad divide key.
        if constexpr (requires { Key::KEYCODE_SLASH; })
            if (key == Key::KEYCODE_SLASH)
                return '/';
        // Nordic keyboards put slash on Shift+7.
        if (key == KEYCODE_DIVIDE || (key == KEYCODE_7 && (modifiers & KEYMASK_SHIFT)))
            return '/';
        if (key >= KEYCODE_A && key <= KEYCODE_Z)
            return char(((modifiers & KEYMASK_SHIFT) ? 'A' : 'a') + key - KEYCODE_A);
        if (key >= KEYCODE_0 && key <= KEYCODE_9)
            return char('0' + key - KEYCODE_0);
        if (key >= KEYCODE_NUMPAD0 && key <= KEYCODE_NUMPAD9)
            return char('0' + key - KEYCODE_NUMPAD0);
        if (key == KEYCODE_ADDITION)
            return '+';
        if (key == KEYCODE_SUBTRACT)
            return '-';
        return 0;
    }
    void onKeyPress(Keycode key, u32 modifiers) override
    {
        if (quit.open)
        {
            if (key == KEYCODE_Y)
                requestQuit();
            else if (key == KEYCODE_N || key == KEYCODE_ESC)
                quit.cancel();
            return;
        }
        if (receipt.open() && key != KEYCODE_ESC && key != KEYCODE_F11 && key != KEYCODE_F10)
        {
            if (key == KEYCODE_SPACE)
                receipt = {};
            return;
        }
        if (!menu.visible && key == KEYCODE_TAB)
        {
            if (notes.open)
                notes.open = false;
            else
                notes.show();
            return;
        }
        if (notes.open)
        {
            if (key == KEYCODE_ESC)
            {
                if (notes.picking)
                    notes.picking = false;
                else
                    notes.open = false;
            }
            else if (key == KEYCODE_RETURN || key == KEYCODE_ENTER)
                notes.save(game);
            else if (key == KEYCODE_BACKSPACE)
                notes.input('\b');
            else if (key == KEYCODE_SPACE)
                notes.input(' ');
            else if (char c = character(key, modifiers))
                notes.input(c);
            return;
        }
        if (naming.open && key != KEYCODE_F2 && key != KEYCODE_F11 && key != KEYCODE_F10)
        {
            if (key == KEYCODE_ESC)
                naming.open = false;
            else if (key == KEYCODE_RETURN || key == KEYCODE_ENTER)
                selectRow();
            else if (key == KEYCODE_BACKSPACE)
                naming.edit('\b');
            else if (key == KEYCODE_SPACE)
                naming.edit(' ');
            else if (char c = character(key, modifiers))
                naming.edit(c);
            return;
        }
        if (key == KEYCODE_ESC)
        {
            quit.show();
            return;
        }
        if (game.ended() && !menu.visible &&
            (key == KEYCODE_RETURN || key == KEYCODE_ENTER || key == KEYCODE_SPACE))
        {
            showMenu(true);
            return;
        }
        if (key == KEYCODE_F2)
        {
            crt = !crt;
            return;
        }
        if (key == KEYCODE_F11)
        {
            toggleFullscreen();
            return;
        }
        if (key == KEYCODE_F10)
        {
            quit.show();
            return;
        }
        if (key == KEYCODE_F3 && menu.started)
        {
            showMenu(!menu.visible);
            return;
        }
        if (menu.visible)
        {
            if (key == KEYCODE_UP)
                menu.row = (menu.row + menu.rows() - 1) % menu.rows();
            if (key == KEYCODE_DOWN)
                menu.row = (menu.row + 1) % menu.rows();
            if (key == KEYCODE_M)
            {
                menu.music.cycle();
                menu.music.play(true, *game.drive);
            }
            if (key == KEYCODE_BACKSPACE)
            {
                if (menu.slots)
                {
                    menu.slots = false;
                    menu.row = 1 + menu.started;
                }
                else if (menu.started)
                    showMenu(false);
            }
            if (key == KEYCODE_RETURN || key == KEYCODE_ENTER || key == KEYCODE_SPACE)
                selectRow();
            return;
        }
        if (key == KEYCODE_F1)
        {
            paused = !paused;
            controls = {};
            return;
        }
        if (key == KEYCODE_F5)
        {
            game.message = video.reload(game.room);
            return;
        }
        if (key == KEYCODE_F6)
        {
            try
            {
                game.message = "Exported " + exportRoom(game).filename().string();
            }
            catch (const std::exception &e)
            {
                game.message = e.what();
            }
            return;
        }
        if (paused)
            return;
        if (game.choice())
        {
            int n = game.replyCount();
            if (key == KEYCODE_UP || key == KEYCODE_LEFT)
                game.reply = (game.reply + n - 1) % n;
            if (key == KEYCODE_DOWN || key == KEYCODE_RIGHT)
                game.reply = (game.reply + 1) % n;
            if (key >= KEYCODE_1 && key <= KEYCODE_9 && int(key - KEYCODE_1) < n)
            {
                game.reply = key - KEYCODE_1;
                chooseReply();
            }
            else if (key == KEYCODE_RETURN || key == KEYCODE_ENTER)
                chooseReply();
            return;
        }
        game.message.clear();
        if (char c = character(key, modifiers))
            controls.press(game, c);
        if (key == KEYCODE_RETURN || key == KEYCODE_ENTER)
            controls.queue.push_back(13);
        if (key == KEYCODE_BACKSPACE)
            controls.queue.push_back(4);
        if (key == KEYCODE_F4)
            controls.queue.push_back(0);
        if (key == KEYCODE_SPACE)
            controls.pressSpace(game);
    }
    bool point(int x, int y)
    {
        video.panels.listHover = -1;
        video.panels.pax.hover = -1;
        video.panels.exitHover = -1;
        video.panels.hover = -1;
        quit.hover = -1;
        notes.mx = notes.my = -1;
        const auto size = pointerExtent();
        double zoom = std::min(size.x / double(vgaWidth), size.y / double(vgaHeight));
        if (zoom <= 0)
            return false;
        double fx = (x + .5 - size.x * .5) / zoom + vgaWidth * .5;
        double fy = (y + .5 - size.y * .5) / zoom + vgaHeight * .5;
        if (fx < 0 || fx >= vgaWidth || fy < 0 || fy >= vgaHeight)
            return false;
        notes.mx = int(fx);
        notes.my = int(fy);
        if (notes.open || (!menu.visible && !quit.open && notes.onShortcut(game)))
            return true;
        int u = logicalAt(int(fx)), v = logicalAt(int(fy));
        if (quit.open)
        {
            quit.hover = QuitDialog::hit(u, v);
            return quit.hover >= 0;
        }
        if (naming.open)
        {
            naming.hover = NameDialog::hit(int(fx), int(fy));
            return naming.hover >= 0;
        }
        if (menu.visible)
        {
            int row = menu.hit(u, v);
            if (row >= 0)
                menu.row = row;
            return row >= 0;
        }
        if (Pax::active(game))
        {
            auto &pax = video.panels.pax;
            pax.hover = pax.hit(game, int(fx), int(fy));
            return pax.hover >= 0;
        }
        if (game.choice())
        {
            int hit = video.panels.replyHit(int(fx), int(fy));
            if (hit >= 0)
                game.reply = hit;
            return hit >= 0;
        }
        if (Panels::listOpen(game) || Panels::databaseOpen(game))
        {
            video.panels.listHover = video.panels.listHit(game, int(fx), int(fy));
            return video.panels.listHover >= 0;
        }
        if (Panels::active(game) && v >= 154)
        {
            video.panels.hover = Panels::hit(u, v);
            if (game.page() || game.choice() || game.m[0x6a] == 255)
                return true;
            video.panels.exitHover = Panels::exitHit(u, v);
            if (game.hasExit(video.panels.exitHover))
                return true;
            int i = video.panels.hover;
            if (i >= 0)
            {
                auto [cx, cy] = Panels::pointer(i);
                game.px = cx;
                game.py = cy;
                return true;
            }
            return game.page();
        }
        if (Panels::active(game) && v < 154)
        {
            video.panels.exitHover = Panels::doorHit(game, int(fx), int(fy));
            return video.panels.exitHover >= 0 || game.page() || game.choice() || game.m[0x6a] == 255;
        }
        v = gameRowAt(int(fy));
        if (v >= game.m[0xab])
        {
            game.px = u / 2;
            game.py = v;
        }
        return true;
    }
    void onPointerBlur() override
    {
        controls = {};
        video.panels.hover = video.panels.exitHover = video.panels.listHover = -1;
        video.panels.pax.hover = quit.hover = -1;
        notes.mx = notes.my = -1;
    }

    void onPointer(double px, double py, unsigned buttons, unsigned changed) override
    {
        int x = int(px), y = int(py);
        if (!changed)
        {
            if (notes.open || quit.open || (!paused && !controls.delay))
                point(x, y);
            return;
        }
        unsigned down = changed & buttons;
        if (!down) return;
        bool left = down & 1;
        if (!quit.open && !menu.visible)
        {
            if (receipt.open())
            {
                if (left)
                    receipt = {};
                return;
            }
            if (notes.open)
            {
                if (left && point(x, y))
                    notes.click(game, controls, video.panels);
                return;
            }
            if (!left)
            {
                point(x, y);
                auto word = Notepad::wordAt(video.panels, notes.mx, notes.my);
                if (!word.empty())
                {
                    notes.show();
                    notes.picking = true;
                    notes.pick(word);
                }
                return;
            }
        }
        if ((quit.open || !paused) && left && point(x, y))
        {
            if (quit.open)
            {
                if (quit.hover == 0)
                    requestQuit();
                else if (quit.hover == 1)
                    quit.cancel();
                return;
            }
            if (!menu.visible && notes.onShortcut(game))
            {
                notes.show();
                return;
            }
            if (game.ended() && !menu.visible)
            {
                showMenu(true);
                return;
            }
            if (naming.open && naming.hover == 1)
                naming.open = false;
            else if (menu.visible)
                selectRow();
            else if (Pax::active(game))
            {
                if (game.page())
                    controls.fire = 3;
                else
                    controls.queue.push_back(Byte(video.panels.pax.hover));
            }
            else if (game.choice())
                chooseReply();
            else if (Panels::listOpen(game) || Panels::databaseOpen(game))
            {
                if (game.page() && !game.databaseOpen())
                    controls.fire = 3;
                else
                    controls.queue.push_back(Byte(video.panels.listHover));
            }
            else if (game.hasExit(video.panels.exitHover))
                controls.leave(game, video.panels.exitHover);
            else
                controls.click();
        }
    }
    // Exercise the same modal input paths as the interactive window.
    void smokeFrame()
    {
        auto size = pointerExtent();
        double z = std::min(size.x / 320., size.y / 240.);
        int noX = int(size.x * .5 + 37 * z), yesX = int(size.x * .5 - 37 * z), y = int(size.y * .5 + 14 * z);
        auto click = [&](int x, int y) {
            onMouseClick(x, y, MOUSEBUTTON_LEFT, 1);
            onMouseClick(x, y, MOUSEBUTTON_LEFT, 0);
        };
        switch (remaining)
        {
        case 12:
            if (menu.footerCache)
            {
                auto &cache = *menu.footerCache;
                auto row = [&](int i) { return cache.address<Pixel>(0, i * Title::footerHeight); };
                for (int i = 0; i < 4; ++i)
                    check(std::memcmp(row(i), row((i + 1) % 4), cache.stride * Title::footerHeight) != 0,
                          "Distinct Vulkan music labels");
            }
            break;
        case 11:
            onKeyPress(KEYCODE_F2, 0);
            check(!crt, "CRT off");
            onKeyPress(KEYCODE_ESC, 0);
            check(quit.open, "Title quit");
            break;
        case 10:
            onKeyPress(KEYCODE_N, 0);
            check(!quit.open, "Keyboard cancel");
            break;
        case 9:
            onKeyPress(KEYCODE_F2, 0);
            check(crt, "CRT on");
            if (menu.visible)
            {
                menu.row = 0;
                onKeyPress(KEYCODE_RETURN, 0);
                check(naming.open && menu.visible, "Title name dialog");
                onKeyPress(KEYCODE_ESC, 0);
                check(!naming.open && menu.visible && !quit.open, "Back from name dialog");
                onKeyPress(KEYCODE_RETURN, 0);
                onKeyPress(KEYCODE_M, KEYMASK_SHIFT);
                onKeyPress(KEYCODE_O, 0);
                onKeyPress(KEYCODE_1, 0);
                onKeyPress(KEYCODE_BACKSPACE, 0);
                check(naming.value == "Mo", "Name editing");
            }
            break;
        case 8:
            if (naming.open)
            {
                click(int(size.x * .5 - 40 * z), int(size.y * .5 + 39 * z));
                check(!menu.visible && !std::memcmp(game.m.data() + 0xc320, "Mo", 3), "Start named game");
            }
            onKeyPress(KEYCODE_F1, 0);
            onKeyPress(KEYCODE_ESC, 0);
            break;
        case 7:
            onMouseMove(noX, y);
            check(quit.hover == 1, "Hover No");
            break;
        case 6:
            click(noX, y);
            check(!quit.open && paused, "Mouse cancel while paused");
            onKeyPress(KEYCODE_F1, 0);
            break;
        case 5:
            onKeyPress(KEYCODE_TAB, 0);
            onKeyPress(KEYCODE_W, 0);
            check(notes.open && notes.draft == "w" && !controls.wasd, "Notepad captures input");
            break;
        case 4:
            onKeyPress(KEYCODE_TAB, 0);
            check(!notes.open, "Close notepad");
            onKeyPress(KEYCODE_ESC, 0);
            break;
        case 3:
            onMouseMove(yesX, y);
            check(quit.hover == 0, "Hover Yes");
            break;
        case 2:
            onKeyPress(KEYCODE_N, 0);
            break;
        }
    }
    void onFrame(const FrameInfo &info) override
    {
        if (remaining)
            smokeFrame();
        if (!quit.open && !menu.visible && !paused && !notes.open)
        {
            elapsed += std::clamp<double>(info.dt, 0, 0.1);
            if (game.choice() || receipt.open())
                elapsed = 0;
            while (elapsed >= 0.02)
            {
                // Only retain keys first pressed in the room, never letters held across a dialog.
                controls.wasd &= int(isKeyPressed(KEYCODE_W)) | isKeyPressed(KEYCODE_S) << 1 |
                                 isKeyPressed(KEYCODE_A) << 2 | isKeyPressed(KEYCODE_D) << 3;
                int arrows = int(isKeyPressed(KEYCODE_UP)) | isKeyPressed(KEYCODE_DOWN) << 1 |
                             isKeyPressed(KEYCODE_LEFT) << 2 | isKeyPressed(KEYCODE_RIGHT) << 3;
                bool shift = isKeyPressed(KEYCODE_LEFT_SHIFT) || isKeyPressed(KEYCODE_RIGHT_SHIFT) ||
                             isKeyPressed(KEYCODE_SHIFT);
                controls.sample(game, arrows, shift,
                                isKeyPressed(KEYCODE_SPACE) && !game.databaseOpen() &&
                                    !game.page() && !Pax::typing(game) && !Panels::shopOpen(game));
                receipt.advance(game, video.panels);
                elapsed -= 0.02;
                if (game.choice() || receipt.open())
                {
                    controls = {};
                    elapsed = 0;
                }
            }
        }
        if (naming.open)
        {
            naming.blink = std::fmod(naming.blink + info.dt, 1.0);
            naming.draw(target, menu, name);
        }
        else if (menu.visible)
            menu.render(target, *game.drive);
        else
            video.render(game, target);
        if (paused && !menu.visible && Panels::databaseOpen(game))
        {
            Pax::rect(target, 13, 336, 486, 36, Pax::ink);
            video.panels.text.draw(target, 24, 360, 16, "Paused     F1 to resume", Pax::brass);
        }
        if (receipt.open())
            receipt.draw(target, video.panels);
        else if (notes.open)
            notes.draw(game, video.panels, target, menu.sans, menu.serif);
        else if (!menu.visible && !paused)
            notes.hint(game, target, menu.sans);
        if (quit.open)
            quit.draw(target, menu);
        present(float(info.dt));
        std::string title = "Neuromancer";
        if (!menu.visible)
        {
            if (debug && game.room >= 0)
                title += fmt::format("   |   Room {:03}", game.room);
            title += "   |   F3 Menu   |   Tab Notes   |   ";
            title += game.ended() ? "The End   |   Enter for menu"
                     : paused     ? "Paused"
                     : game.message.empty() && game.page() ? "Space to continue"
                                                           : game.message;
        }
        title += crt ? "  |  F2 CRT on" : "  |  F2 CRT off";
        if (title != caption)
            setTitle(caption = title);
        if (remaining && !--remaining)
        {
            onKeyPress(KEYCODE_ESC, 0);
            onKeyPress(KEYCODE_Y, 0);
        }
    }
};
} // namespace

int mangoMain(const mango::CommandLine &commands)
{
    bool check = false, smoke = false, exportOnly = false, debug = false, windowed = false;
    std::string name = "Case";
    int slot = 0;
    commands.flag("--test", "Run headless regression tests", [&] { check = true; });
    commands.flag("--debug", "Show the room ID in the window title and prevent health loss", [&] { debug = true; });
    commands.flag("--window", "Start in windowed mode", [&] { windowed = true; });
    commands.flag("--smoke", "Present twelve frames and quit", [&] { smoke = true; });
    commands.flag("--export-room", "Export the starting background without opening a window",
                  [&] { exportOnly = true; });

    commands.option("--name", "Player name (up to 8 characters)", [&](std::string_view s) { name = s; });
    commands.optionInt("--load", "Start from slot 1 to 4", [&](int n) { slot = n; });
    if (!commands.parse())
        return 1;
    if (check)
        return neuro::test();
    if (slot < 0 || slot > 4 || name.empty() || name.size() > 8)
        return 1;
    Drive drive(smoke ? fs::path() : saveDir());
    Game game(drive, name, slot - 1);
    game.noHealthLoss = debug;
    if (exportOnly || slot)
        prepare(game);
    if (exportOnly)
    {
        fmt::print("Exported {}\n", exportRoom(game).string());
        return 0;
    }
    VkApplicationInfo app{.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                          .pApplicationName = "Neuromancer",
                          .apiVersion = VK_MAKE_VERSION(1, 3, 0)};
    Instance instance(app, {}, requiredSurfaceExtensions());
    VulkanContext context(instance);
    Neuromancer window(context, game, smoke, name, slot != 0, debug);
    if (!windowed && !window.isFullscreen())
        window.toggleFullscreen();
    EventLoopConfig config;
    config.mode = FrameMode::Continuous;
    config.trackDisplayRefreshRate = true;
    config.waitForFrame = true;
    EventLoop loop;
    loop.attach(window, config);
    loop.run();
    return 0;
}
