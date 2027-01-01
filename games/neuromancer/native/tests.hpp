#pragma once
#include "input.hpp"
#include "video.hpp"
#include "menu.hpp"
#include "notes.hpp"
#include <chrono>

namespace neuro
{
inline void check(bool result, const char *why)
{
    if (!result)
        throw std::runtime_error(why);
}
// Baseline from the interpreter before converting movement and room scripts.
// Force each defined entry, including the two that redirect to another room.
inline void testRooms(Drive &drive)
{
    constexpr std::uint32_t expected[] = {
        0xdbfc71a2, 0x8a2eb3a5, 0xa82e30b9, 0xf0322cf7, 0xe4257bfd, 0x55f90e4,  0xc0ab5571, 0xb16dd347,
        0xf0322cf7, 0x7ad28e3,  0x105d8ef1, 0x94127ac7, 0xb4be2917, 0xd6195a99, 0xcdb07d66, 0x1284f44a,
        0x38a4060d, 0xe9d3bf8d, 0xc9e6d84e, 0xe7b0e68,  0x49edfdad, 0xbb206ee9, 0x24f09b47, 0x5ecf9bec,
        0x615b4402, 0xd6b3af3,  0x26df36cf, 0x7ad28e3,  0x8eae2e76, 0xb5b2ab97, 0x17207750, 0x3969f24b,
        0xe6eef255, 0xe31cda4d, 0xfea4f098, 0x317be31a, 0x87ea34ed, 0x45a77d2f, 0x462b86d,  0xb4c4252,
        0x8abc2190, 0xd63a6b53, 0,          0xfba16489, 0xfb873647, 0xfb873647, 0x73fd937d, 0,
        0x1a19f022, 0x3a9b8de4, 0x106d770f, 0x4f38a5a3, 0xba5970e3, 0x1a50e34b, 0x3d1009b0, 0x213db148,
        0x7887ab40, 0x4e4abdf7};
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    for (size_t id = 0; id < std::size(expected); ++id)
    {
        if (!expected[id])
            continue;
        video.reload(int(id));
        check(bool(video.art), "Missing remastered room");
        Game room(drive);
        room.m[0xc330] = Byte(id);
        for (int tick = 0; tick < 120 && !room.menu(); ++tick)
        {
            room.joy = tick % 12 < 3 ? 239 : 255;
            room.frame();
        }
        video.render(room, target);
        if (id == 0 || id == 7) // Chatsubo has PAX only, Gentleman Loser also has a jack.
        {
            check(room.hasJack() == (id == 7), "Room jack availability");
            check((*target.address<Pixel>(128, 374) == Pax::mint) == room.hasJack(), "Jack indicator");
        }
        if (id == 14) // Outside the Cheap Hotel, the north exit crosses the player's torso.
        {
            video.panels.exitHover = 0;
            room.m[10] = 72;
            room.m[14] = 45;
            auto visibleBorder = [&]
            {
                video.render(room, target);
                auto box = Panels::door(room, 0);
                auto row = target.address<Pixel>(0, box.top + 1);
                return std::count(row + box.left, row + box.right, 0xffffebac);
            };
            auto covered = visibleBorder();
            room.m[0x33] = 0; // Hide the player.
            check(covered > 0 && covered < visibleBorder(), "Exit marker drawn over player");
            video.panels.exitHover = -1;
        }
        std::uint32_t hash = 0;
        for (auto byte : room.scenery)
            hash = hash * 31 + byte;
        if (hash != expected[id])
            throw std::runtime_error(fmt::format("Unexpected background for room {}", id));
    }
}

// Some rooms redirect immediately. For each stable room try all exits from
// independent copies of its entry state, acknowledge dialogue and leave shops.
inline void testExits(Drive &drive)
{
    int count = 0;
    for (int id = 0; id < 58; id++)
    {
        if (id == 42 || id == 47)
            continue;
        Game start(drive);
        start.m[0xc330] = id;
        Controls input;
        for (int tick = 0; tick < 600; tick++)
        {
            if (start.page() && tick % 12 == 0)
                input.fire = 3;
            input.sample(start);
            start.frame();
            if (start.menu() && start.m[0x6a] == 0)
                break;
        }
        if (start.room != id)
            continue;
        check(start.menu() && start.m[0x6a] == 0, "Room input timeout");
        check(Controls::roomInput(start), "Room movement disabled");
        for (int dir = 0; dir < 4; dir++)
        {
            if (!start.hasExit(dir))
                continue;
            auto box = Panels::door(start, dir);
            check(box.left >= 0 && box.top >= 0 && box.right <= vgaWidth && box.bottom <= sceneHeight,
                  "Exit outside room");
            check(Panels::doorHit(start, (box.left + box.right) / 2, (box.top + box.bottom) / 2) == dir,
                  "Exit marker routes to wrong wall");
            Game g = start;
            Controls controls;
            controls.leave(g, dir);
            for (int j = 0; j < 900 && g.room == id; j++)
            {
                if (g.choice())
                    g.confirmReply();
                else if (g.page() && j % 16 == 0)
                    controls.fire = 3;
                if (g.menu() && g.m[0x6a] > 0 && j % 40 == 0)
                    controls.queue.push_back('X');
                if (controls.exit < 0 && g.menu() && g.m[0x6a] == 0 && !controls.fire)
                    controls.leave(g, dir);
                controls.sample(g);
                g.frame();
            }
            // The unpaid tab triggers an arrest on the way east.
            int expected = id == 1 && dir == 1 ? 2 : start.m[start.indirect(0x51) + 4 + dir];
            if (g.room != expected)
                throw std::runtime_error(fmt::format("Exit {} from room {} reached {}", dir, id, g.room));
            ++count;
        }
    }
    check(count == 83, "Exit coverage changed");
}
// Exercise the real disk loads, battle loop and epilogue without requiring
// a late-game save. Only the encounter setup and lethal hit are supplied.
inline void testEnding(Drive &drive)
{
    Game g(drive);
    Controls input;
    auto tick = [&]
    {
        input.sample(g);
        g.frame();
    };
    for (int j = 0; j < 250; j++)
    {
        if (j % 18 == 0)
            input.fire = 3;
        tick();
        if (g.menu() && j > 80)
            break;
    }
    g.m[0xc330] = 6;
    g.pc = 0xbf45;
    g.p = 32;
    for (int j = 0; j < 300; j++)
        tick();
    check(g.m[0xc347] && g.m[0x9a] == 0, "Cyberspace bank");
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    g.pc = 0x16eb;
    g.p = 32;
    g.m[0xb8] = 37;
    g.m[0xc14d] = 1;
    g.m[0xfa15] = 11;
    g.m[0xfa13] = 0;
    for (int j = 1; j <= 1400; j++)
    {
        if (j == 360)
        {
            check(g.side == 4 && g.m[0xfa15] == 11 && g.m[0xfa0b] == 1 && g.m[0x9a] == 3, "Final battle");
            video.render(g, target);
            check(video.matrix.loaded == 11, "Neuromancer portrait");
            check(*target.address<Pixel>(0, 383) == Pax::ink && video.panels.listHit(g, 200, 300) == 'I',
                  "Native deck controls in final battle");
            // Follow the losing branch on a copy, including the AI's last
            // message and the interval when the clinic replaces the bitmap.
            Game loss = g;
            loss.m[0xc32e] = loss.m[0xc32f] = 0;
            loss.m[0xfb00] = 0xfd;
            Controls recovery;
            bool dialogue = false, disconnect = false;
            for (int i = 0; i < 1000; ++i)
            {
                recovery.sample(loss);
                loss.frame();
                if (loss.room == 3)
                    break;
                video.render(loss, target);
                check(loss.flatlineStart && *target.address<Pixel>(0, 0) == Pax::ink &&
                          *target.address<Pixel>(0, 383) == Pax::ink && video.panels.buttons.empty(),
                      "Native flatline through disconnect");
                disconnect |= !loss.m[0xc347];
                if (loss.page())
                {
                    dialogue |= Panels::speech(loss).rows > 0;
                    recovery.pressSpace(loss);
                }
            }
            check(dialogue && disconnect && loss.room == 3 && !loss.flatlineStart, "Flatline to clinic");
            g.m[0xfb00] = 0xfe;
        }
        if (j % 24 == 0)
            input.fire = 4;
        tick();
        if (g.ended())
            break;
    }
    check(g.epilogue && g.ended() && g.m[0x1897] == 8, "Final dialogue");
    video.render(g, target);
    // Inspect the actual last line in the original bitmap.
    std::string line;
    for (int i = 0; i < 40; i++)
    {
        auto cell = Panels::bits(&g.m[0x2000 + 8 * (22 * 40 + i)]);
        for (int ch = 32; ch < 127; ch++)
            if (~cell == Panels::bits(&g.m[0x5e80 + 8 * (ch - 32)]))
            {
                line += char(ch);
                break;
            }
    }
    check(line.find("The End") != line.npos, "Missing final text");
    check(bool(video.finale), "Epilogue artwork");
}
// Follow the unpaid-tab path through the live conversation and reply selector.
inline void testFine(Drive &drive, int cash, int bank)
{
    Game g(drive);
    g.m[0xc33a] = Byte(cash);
    g.m[0xc33b] = Byte(cash >> 8);
    g.m[0xc33d] = Byte(bank);
    g.m[0xc33e] = Byte(bank >> 8);
    Controls controls;
    bool entered = false;
    for (int tick = 0; tick < 650; ++tick)
    {
        if (!entered && g.menu() && !g.m[0x6a] && controls.exit < 0 && !controls.fire && g.room <= 1)
            controls.leave(g, g.room == 0 ? 2 : 1);
        controls.sample(g);
        g.frame();
        entered |= g.room == 2;
        if (entered && g.room == 1 && g.menu())
            break;
        if (tick % 16)
            continue;
        if (g.choice())
        {
            g.reply = 1;
            g.confirmReply();
            controls = {};
        }
        else if (g.page())
            controls.fire = 3;
    }
    check(entered && g.room == 1 && g.cash() == cash, "Court leaves chip credits alone");
    check(g.bank() == bank && g.outstandingFine() == 500, "Fine pending until PAX banking");
}

inline void testEviction(Drive &drive, int room, int street, std::string_view lastLine)
{
    Game g(drive);
    g.m[0xc330] = Byte(room);
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto tick = [&]
    {
        controls.sample(g);
        g.frame();
    };
    for (int i = 0; i < 400; ++i)
    {
        tick();
        if (!g.page())
            continue;
        video.render(g, target);
        if (video.panels.previous.back().starts_with(lastLine))
            break;
        controls.fire = 3;
    }
    check(g.room == room && g.page() && video.panels.previous.back().starts_with(lastLine),
          "Eviction message");
    for (int i = 0; i < 200; ++i)
        tick();
    check(g.room == room && g.page(), "Eviction waits for acknowledgement");
    controls.fire = 3;
    for (int i = 0; i < 120 && g.room == room; ++i)
        tick();
    check(g.room == street, "Eviction returns to street");
}

inline void testShop(Drive &drive)
{
    Game g(drive);
    g.m[0xc330] = 31; // Holografix
    // Carry a Blue Light Special in the third inventory slot.
    g.m[0xc143] = 0x80;
    g.m[0xc2fc] = 51;
    g.m[0xc2fd] = 10;
    g.m[0xc33a] = Byte(2006);
    g.m[0xc33b] = Byte(2006 >> 8);
    ShopReceipt receipt;
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto press = [&](int key)
    {
        if (g.choice())
        {
            g.reply = key - '1';
            g.confirmReply();
        }
        else if (key == 32)
            controls.fire = 3;
        else
            controls.queue.push_back(Byte(key));
        for (int tick = 0; tick < 120; ++tick)
        {
            controls.sample(g);
            receipt.advance(g, video.panels);
        }
        video.render(g, target);
    };
    for (int tick = 0; tick < 650; ++tick)
    {
        controls.sample(g);
        g.frame();
        if (g.menu() || g.choice())
            break;
        if (tick % 18 == 0 && g.page())
            controls.fire = 3;
    }
    press('T');
    press('1');
    press(32);
    press(32);
    auto &panel = video.panels;
    check(Panels::shopOpen(g) && panel.buttons.size() == 6, "Software shop price list");
    check(panel.listHit(g, 200, 267) == '1', "Software selection");
    // Put the original pointer on the third price-list row, independently
    // of the remastered UI's hover. Its inverted text must still decode.
    auto third = panel.read(g, 1, 20, 28);
    g.px = 40;
    g.py = 162;
    for (int tick = 0; tick < 30; ++tick)
    {
        controls.sample(g);
        g.frame();
        video.render(g, target);
        check(panel.read(g, 1, 20, 28) == third && panel.listHit(g, 200, 317) == '3',
              "Highlighted shop row stays visible and selectable");
    }
    check(g.m[0x50] == 4, "Original shop pointer highlights the third item");
    {
        Game saved = g;
        g.m[0xc33a] = g.m[0xc33b] = 0;
        press('1');
        check(!receipt.open() && !g.cash(), "Rejected order has no receipt");
        g = saved;
        controls = {};
        video.render(g, target);
    }
    press(panel.listHit(g, 200, 267));
    check(g.cash() == 1256 && panel.listHit(g, 200, 366) == 'M', "Purchase and more");
    check(receipt.paid == 750 && receipt.item == "Decoder 1.0", "Software receipt");
    receipt.draw(target, panel);
    auto ticks = g.ticks;
    receipt.advance(g, panel);
    check(g.ticks == ticks, "Receipt waits for acknowledgement");
    receipt = {};
    press(panel.listHit(g, 200, 366));
    check(panel.buttons.size() == 3 && panel.listHit(g, 200, 292) == -1, "Short software page");
    press(panel.listHit(g, 200, 267));
    check(g.cash() == 1156 && panel.listHit(g, 64, 352) == 'X', "Second page purchase");
    check(receipt.paid == 100 && !receipt.item.empty(), "Second page receipt");
    receipt = {};
    press(panel.listHit(g, 64, 352));
    check(!Panels::shopOpen(g), "Leave software shop");

    auto click = [&](int x, int y, int key)
    {
        check(Panels::listOpen(g) && panel.listHit(g, x, y) == key, "Deck button");
        press(key);
    };
    press('I');
    click(200, 317, '3');
    click(200, 292, 'O');
    check(panel.buttons.size() == 3, "Both purchased programs installed");
    click(200, 292, '2');
    check(g.page() && Panels::listOpen(g), "Program result");
    click(200, 292, 32);
    press('I');
    click(200, 317, '3');
    click(200, 367, 'E');
    click(200, 292, '2');
    click(345, 345, 'N');
    check(panel.buttons.size() == 3, "Cancel software erase");
    click(200, 292, '2');
    click(220, 345, 'Y');
    check(panel.buttons.size() == 2, "Remove one program");
    click(200, 267, '1');
    click(220, 345, 'Y');
    check(panel.buttons.size() == 1, "Empty deck has only Exit");
    click(64, 352, 'X');
    check(!Panels::listOpen(g), "Leave deck software");

    // Give Nolan the joystick, then collect each free chip at the House of Pong.
    g = Game(drive);
    controls = {};
    g.m[0xc330] = 35;
    g.m[0xc143] = 0x80;
    g.m[0xc2fc] = 0x59;
    g.m[0xc2fd] = 1;
    auto enterShop = [&]
    {
        for (int tick = 0; tick < 800 && !(g.menu() && Controls::roomInput(g)); ++tick)
        {
            if (g.page() && tick % 18 == 0)
                controls.fire = 3;
            controls.sample(g);
            g.frame();
        }
    };
    enterShop();
    for (char key : std::string_view("I3GY "))
        press(key);
    check(Panels::shopOpen(g) && !receipt.open(), "Joystick opens gift list");
    int cash = g.cash();
    press(panel.listHit(g, 200, 267));
    check(receipt.open() && receipt.gift && receipt.item == "Zen" && g.m[0xc2fc] == 0x51 &&
          g.cash() == cash, "Zen chip receipt without payment");
    receipt = {};
    press('2');
    check(receipt.open() && receipt.gift && receipt.item == "Sophistry" && g.m[0xc2f8] == 0x50 &&
          g.cash() == cash, "Sophistry chip receipt without payment");

    // Matrix Restaurant has four skills on page one and Debug on page two.
    g = Game(drive);
    controls = {};
    receipt = {};
    g.m[0xc330] = 45;
    g.m[0xc2fc] = 0x56; // Guest pass
    g.m[0xc2fd] = 1;
    g.m[0xc30e] = g.m[0xc303] = 0; // Zen and Debug at level 1
    g.m[0xc33b] = 3;
    enterShop();
    for (char key : std::string_view("T2UPGRADE\r  "))
        press(key);
    check(Panels::shopOpen(g), "Matrix training list");
    for (int i = 0; i < 200 && g.menu(); ++i)
    {
        controls.sample(g);
        g.frame();
    }
    check(!g.menu(), "Selection between menu scans");
    press('1');
    check(receipt.open() && receipt.paid == 100 && receipt.item == "Zen" && receipt.level == 2,
          "Zen upgrade receipt between scans");
    receipt = {};
    cash = g.cash();
    press('1');
    check(!receipt.declined.empty() && g.cash() == cash, "Training limit explained");
    receipt = {};
    press('2');
    check(receipt.declined.starts_with("Install") && g.cash() == cash, "Missing Evasion chip explained");
    receipt = {};
    press('M');
    for (int level = 2; level <= 4; ++level)
    {
        press('1');
        check(receipt.paid == 100 && receipt.item == "Debug" && receipt.level == level,
              "Debug receipt at every level");
        receipt = {};
    }
}

inline void testModernBob(Game g)
{
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto run = [&](int frames)
    {
        while (frames--)
        {
            controls.sample(g);
            g.frame();
            video.render(g, target);
        }
    };
    auto enter = [&](std::string_view keys)
    {
        for (char key : keys)
            controls.press(g, key);
        run(50 + 5 * int(keys.size()));
    };
    g.m[0xc33a] = 100;
    enter("CHAOS\r");
    controls.pressSpace(g);
    run(40);
    check(g.editingLine(), "Panther Moderns login");
    enter("MAINLINE\r");
    controls.pressSpace(g);
    run(40);
    for (char answer : {'N', 'Y'})
    {
        enter("3");
        enter("modern bob");
        auto visible = [&](std::string_view word)
        {
            return std::any_of(panel.words.begin(), panel.words.end(),
                               [&](const auto &box) { return box.value == word; });
        };
        check(visible("Next") && !visible("runstop"), "Recipient prompt");
        controls.press(g, 13);
        for (int tick = 0; tick < 12; ++tick)
        {
            run(1);
            check(!visible("runstop"), "No legacy instruction during message transition");
        }
        check(visible("F4") && visible("Finish"), "Message finish hint");
        check(g.editingBoardMessage() && panel.caretAddress >= 0, "Modern Bob message editor");
        enter("hello bob\r");
        check(panel.read(g, 1, 7, 9) == "HELLO BOB" && panel.listHit(g, 355, 355) == 0,
              "Message body and Finish button");
        controls.press(g, panel.listHit(g, 355, 355));
        run(40);
        check(g.confirmingBoardMessage() && panel.listHit(g, 300, 355) == 'Y' &&
              panel.listHit(g, 420, 355) == 'N', "Modern Bob send confirmation");
        controls.press(g, panel.listHit(g, answer == 'Y' ? 300 : 420, 355));
        run(60);
        check(panel.listHit(g, 100, 175) == '3', "Return to Panther Moderns menu");
    }
}

inline void testHotelBill(Game g)
{
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto run = [&](int frames)
    {
        while (frames--)
        {
            controls.sample(g);
            g.frame();
            video.render(g, target);
        }
    };
    auto enter = [&](std::string_view keys)
    {
        for (char key : keys)
            controls.press(g, key);
        run(50 + 5 * int(keys.size()));
    };
    g.m[0xc33b] = 8; // Cover the $1,000 bill and connection fees.
    enter("CHEAPO\r");
    check(panel.listHit(g, 355, 355) == 32, "Hotel welcome");
    check(panel.listHit(g, 240, 355) == 'I', "Software available before entering password");
    g.m[0xc3f8] = 7; // Sequencer 1.0
    g.m[0xc3f9] = 1;
    controls.press(g, panel.listHit(g, 240, 355));
    run(40);
    check(Panels::loginSoftware(g) && panel.listHit(g, 200, 268) == '1', "Login software picker");
    check(std::any_of(panel.words.begin(), panel.words.end(), [](const auto &w) { return w.value == "Sequencer"; }),
          "Sequencer visible");
    auto picker = g;
    controls.press(g, panel.listHit(g, 200, 268));
    run(50);
    check(Panels::sequencing(g) && panel.buttons.empty(), "Sequencer progress replaces picker");
    run(100); // Finish within three seconds at 50 Hz.
    check(g.page() && panel.read(g, 1, 7, 38).find("Cleared for level 1") != std::string::npos,
          "Sequencer result");
    g = picker;
    run(1);
    controls.press(g, panel.listHit(g, 70, 354));
    run(40);
    check(panel.listHit(g, 355, 355) == 32, "Exit software to welcome");
    controls.pressSpace(g);
    run(12);
    check(g.editingLine(), "One Space opens hotel password");
    enter("guest");
    check(panel.read(g, 1, 5, 38).find("GUEST") != std::string::npos, "Hotel password visible");
    controls.press(g, panel.listHit(g, 385, 355));
    run(40);
    check(g.page() && panel.read(g, 1, 7, 38).find("Cleared for level 1") != std::string::npos,
          "Hotel password accepted");
    controls.press(g, panel.listHit(g, 355, 355));
    run(40);
    enter("3");
    check(panel.listHit(g, 300, 354) == 'X' && panel.listHit(g, 425, 354) == 'P', "Hotel bill buttons");
    int cash = g.cash();
    controls.press(g, panel.listHit(g, 425, 354));
    run(50);
    check(cash - g.cash() >= 1000 && cash - g.cash() <= 1001 && g.m[0xc17b], "Hotel bill paid");
    controls.press(g, panel.listHit(g, 300, 354));
    run(50);
    check(panel.listHit(g, 100, 175) == '3', "Return to hotel database menu");
}

inline void testTournament(Game g)
{
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto run = [&](int frames)
    {
        while (frames--)
        {
            controls.sample(g);
            g.frame();
            video.render(g, target);
        }
    };
    auto enter = [&](std::string_view keys)
    {
        for (char key : keys)
            controls.press(g, key);
        run(50 + 5 * int(keys.size()));
    };
    auto advance = [&]
    {
        controls.fire = 3;
        run(40);
    };
    g.m[0xc33a] = 100;
    enter("WORLDCHESS\r");
    if (!g.page())
        advance();
    advance();
    check(g.editingLine(), "Chess password");
    enter("MEMBER\r");
    advance();
    check(panel.listHit(g, 100, 195) == '4', "Tournament menu");
    enter("4");
    check(Panels::uploadOpen(g) && panel.listHit(g, 200, 268) == '1' &&
          panel.listHit(g, 60, 350) == 'X', "Upload picker without chess");
    enter("1");
    check(g.page() && panel.read(g, 1, 5, 38).find("Incompatible") != std::string::npos,
          "Reject non-chess software");
    advance();
    enter("4");
    enter("X");
    check(!g.page() && panel.listHit(g, 100, 195) == '4', "Cancel upload");
    const Game menu = g;
    for (int id : {24, 25})
    {
        g = menu;
        controls = {};
        int version = id == 24 ? 2 : 4;
        g.m[0xc3f8] = id;
        g.m[0xc3f9] = version;
        enter("4");
        check(std::any_of(panel.words.begin(), panel.words.end(),
                          [](const auto &w) { return w.value == "BattleChess"; }), "Chess visible in upload picker");
        controls.press(g, panel.listHit(g, 200, 268));
        run(40);
        check(std::any_of(panel.words.begin(), panel.words.end(), [](const auto &w) { return w.value == "playing"; }),
              "Tournament progress");
        run(120);
        check(g.page() && !Panels::uploadOpen(g) && g.m[0xc18c], "Tournament result");
        check(g.chessVersion == version && g.chessWinningRolls(7) == (version == 4 ? 99 : 35) &&
                  g.chessWinningRolls(8) == (version == 4 ? 64 : 32), "Tournament odds follow the upload");
        check(g.m[0xc3f8] == id && g.m[0xc3f9] == version, "Tournament preserves BattleChess variant");
    }

    // Play full membership tournaments through the last opponent.
    g = menu;
    controls = {};
    g.m[0xc18b] = 1;
    g.m[0xc3f8] = 25;
    g.m[0xc3f9] = 4;
    enter("5");
    check(g.page() && !Panels::uploadOpen(g), "Morphy challenge locked before rank eight");
    advance();
    for (int attempt = 0; attempt < 120 && g.m[0xc18d] < 8; ++attempt)
    {
        int rank = g.m[0xc18d];
        enter("4");
        enter("1");
        run(120);
        check(g.page() && (g.m[0xc18d] == rank || g.m[0xc18d] == rank + 1), "Tournament rank step");
        advance();
    }
    check(g.m[0xc18d] == 8, "Win all eight tournament ranks");
    enter("5");
    check(Panels::uploadOpen(g), "Unlock Morphy challenge");
    enter("1");
    check(std::any_of(panel.words.begin(), panel.words.end(), [](const auto &w) { return w.value == "Morphy"; }),
          "Play Morphy at rank eight");
    int cash = g.cash();
    run(120);
    for (int attempt = 1; attempt < 32 && g.cash() <= cash; ++attempt)
    {
        advance();
        enter("5");
        enter("1");
        run(120);
    }
    check(g.page() && g.m[0xc18d] == 8 && g.cash() > cash, "Win a Morphy challenge with rank capped");
}

// A title-screen load into flight has no prior room or initialized text panel.
inline void testFlightSave(const Game &flight)
{
    Drive drive;
    drive.saves[0].assign(flight.m.begin() + 0xc100, flight.m.begin() + 0xc100 + slotSize);
    Game g(drive, "Case", 0);
    g.m[0xc330] = 6;
    g.m[0xc33a] = 100; // Keep the connection funded during the fight.
    g.m[0xc3f8] = 14; // Hammer 1.0, before Comlink
    g.m[0xc3f9] = 1;
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto run = [&](int ticks) {
        while (ticks--)
        {
            controls.sample(g);
            g.frame();
        }
        video.render(g, target);
    };
    auto click = [&](int x, int y, int ticks) {
        int key = panel.listHit(g, x, y);
        check(key >= 0, "Cyberspace button");
        controls.queue.push_back(Byte(key));
        run(ticks);
    };
    run(160);
    check(g.cyberspace() && g.room < 0, "Direct flight load");
    click(180, 358, 30);
    check(panel.listHit(g, 200, 270) == '1' && panel.read(g, 10, 18, 6) == "Hammer",
          "Erase software shows named entries on direct load");
    click(60, 350, 30);
    Game saved = g;
    // Ten programs with gaps between records. Erase should compact the
    // displayed rows without changing the slots that the remaining rows select.
    for (int slot : {1, 4, 7, 11, 15, 18, 23, 25})
    {
        g.m[0xc380 + 4 * slot] = 11;
        g.m[0xc381 + 4 * slot] = 1;
    }
    click(180, 358, 30);
    click(200, 367, 30);
    click(200, 292, 30);
    click(345, 345, 30);
    check(g.m[0x6ad6] == 15 && g.m[0x6ad7] == 18, "Cancel erase stays on page two");
    click(200, 292, 30);
    click(220, 345, 30);
    check(g.m[0xc380 + 4 * 18] == 0xff && g.m[0x6ad6] == 15 && g.m[0x6ad7] == 23 &&
              g.m[0x6ad8] == 25 && g.m[0x6ad9] == 30 && panel.read(g, 10, 21, 6) == "Hammer",
          "Erase shifts following rows up across the page boundary");
    click(200, 367, 30);
    check(g.m[0x6ad6] == 31, "One remaining program on third page");
    click(200, 267, 30);
    click(220, 345, 30);
    check(g.m[0x6ad6] == 15 && g.m[0x6ad9] == 30, "Empty last erase page steps back one page");
    click(200, 367, 30);
    check(g.m[0x6ad6] == 1, "Erase More still wraps");
    g = saved;
    controls = {};
    run(0);
    g.m[0xc307] = 3; // Cryptology level 4
    click(300, 300, 30);
    click(200, 270, 30);
    check(g.cyberspace() && g.editingLine() && *target.address<Pixel>(0, 383) == Pax::ink,
          "Native Cryptology input in flight");
    for (char key : std::string_view("ABURAKKOI\r"))
        controls.press(g, key);
    run(90);
    check(g.cyberspace() && g.page() &&
              std::any_of(panel.words.begin(), panel.words.end(), [](const auto &w) { return w.value == "UCHIKATSU"; }),
          "Native Cryptology result in flight");
    g = saved;
    controls = {};
    run(1);
    auto checkHealth = [](const Game &fight)
    {
        for (bool protect : {false, true})
        {
            Game hit = fight;
            hit.noHealthLoss = protect;
            hit.m[0xc1a5] = hit.m[0xc1a6] = 0; // No shield
            hit.m[0xc32e] = 1;
            hit.m[0xc32f] = 0;
            Controls keys;
            for (int i = 0; i < 250 && !hit.flatlineStart; ++i)
            {
                keys.sample(hit);
                hit.frame();
            }
            check(Cyberspace::word(hit, 0xc32e) == int(protect) && bool(hit.flatlineStart) != protect,
                  "Only debug mode protects against lethal cyberspace damage");
        }
    };
    click(320, 358, 12);
    check(Controls::roomInput(g) && g.room == 6 && Panels::active(g), "Single room menu after flight load");
    for (bool protect : {false, true})
    {
        Game room = g;
        room.noHealthLoss = protect;
        room.m[0xc32e] = 100;
        room.m[0xc32f] = 0;
        room.m[0xc1b9] = 1;
        room.m[0xc116] = 1;
        room.frame();
        check(Cyberspace::word(room, 0xc32e) == (protect ? 100 : 80), "Periodic Constitution loss");
        room.m[0xc1b9] = 0;
        room.m[0xc116] = 1;
        room.frame();
        check(Cyberspace::word(room, 0xc32e) == (protect ? 140 : 120), "Healing still works");
    }

    g = saved;
    controls = {};
    run(1);
    click(69, 301, 80);
    click(200, 345, 80);
    check(g.iceActive(), "Reach ICE");
    g.noHealthLoss = true;
    int strength = Cyberspace::word(g, 0xfa04);
    check(panel.listHit(g, 250, 225) == Game::programKey + 30 && panel.listHit(g, 355, 225) == -1 &&
              panel.listHit(g, 180, 358) == 'E' && panel.listHit(g, 320, 358) == 'X',
          "ICE quick buttons above original deck controls");
    Game beforeShot = g;
    for (int level : {3, 15})
    {
        g = beforeShot;
        controls = {};
        g.m[0xc3f8] = 12; // Probe
        g.m[0xc3f9] = level;
        run(1);
        click(250, 225, 1);
        for (int i = 0; i < 120; ++i)
        {
            run(1);
            check(!g.page(), "Probe needs no Space acknowledgement");
        }
        check(g.probeReport[0] == "Cheap Hotel   Lv 1" && g.probeReport[1].empty() == (level == 3) &&
                  g.probeReport[2].empty() == (level == 3) && panel.listHit(g, 250, 225) == Game::programKey + 30,
              "Probe report matches program level, deck remains available");
    }
    g = beforeShot;
    controls = {};
    run(1);
    click(250, 225, 1);
    for (int tick = 1; tick < 25; ++tick)
    {
        run(1);
        check(panel.listHit(g, 250, 225) == Game::programKey + 30, "Quick launch keeps deck visible");
    }
    check(g.combatProgram(), "Quick Hammer in flight");
    click(250, 225, 2);
    check(g.combatCommand == Game::programKey + 30, "Queue quick shot by deck slot");
    run(110);
    check(Cyberspace::word(g, 0xfa04) < strength && !g.combatCommand, "Quick Hammer damages ICE");
    g = beforeShot;
    controls = {};
    constexpr int programs[] = {2, 5, 6, 8, 11, 12, 16, 18, 19, 20, 21, 23};
    for (int i = 0; i < int(std::size(programs)); ++i)
    {
        g.m[0xc380 + i * 4] = programs[i];
        g.m[0xc381 + i * 4] = i + 1;
        g.m[0xc382 + i * 4] = i == 7;
    }
    run(1);
    check(*target.address<Pixel>(193, 229) == 0xff174b78 &&
              *target.address<Pixel>(232, 229) == 0xff713520, "Compact ICE and BUG badges together");
    click(472, 225, 1);
    check(panel.listHit(g, 472, 225) == Game::pageKey, "More stays in place on a short page");
    check(g.quickPage == 1 && g.combatCommand == 0, "Combat deck paging is local");
    auto hammer = std::find_if(panel.buttons.begin(), panel.buttons.end(),
                               [](auto b) { return b.key == Game::programKey + 30; });
    check(hammer != panel.buttons.end(), "Hammer on second quick page");
    click(hammer->x + 4, hammer->y + 4, 25);
    check(g.combatProgram() && g.m[0xfa2b] == 14 && g.quickPage == 1, "Launch from second quick page");
    g = beforeShot;
    controls = {};
    run(1);
    // EasyRider status used to stop combat for a Space acknowledgement.
    Game beforeToggle = g;
    g.m[0xc3f8] = 20;
    click(180, 300, 20);
    click(200, 270, 30);
    check(g.iceActive() && !g.page() && !g.programNotice.empty() && panel.listHit(g, 180, 300) == 'I',
          "ICE status leaves the action bar available");
    g = beforeToggle;
    controls = {};
    run(1);
    click(180, 300, 10);
    check(panel.listHit(g, 200, 270) == '1', "Responsive ICE software menu");
    g.m[0xc3fa] = 1;
    video.render(g, target);
    check(*target.address<Pixel>(329, 261) == 0xff174b78 &&
          *target.address<Pixel>(387, 261) == 0xff713520 &&
          *target.address<Pixel>(329, 286) != 0xff174b78, "Buggy Hammer and non-ICE Comlink");
    g.m[0xc3fa] = 0;
    video.render(g, target);
    check(*target.address<Pixel>(387, 261) != 0xff713520, "Repair clears bug marker");
    click(60, 350, 20);
    for (int slot : {2, 6, 12, 21})
    {
        g.m[0xc380 + 4 * slot] = 11;
        g.m[0xc381 + 4 * slot] = 1;
    }
    click(180, 300, 20);
    click(200, 367, 20);
    check(g.m[0x6ad6] == 30, "Hammer on second ICE page");
    click(200, 270, 25);
    check(g.combatProgram(), "Hammer in flight");
    click(180, 300, 2);
    check(g.combatCommand == 'I', "Buffer click during ICE shot");
    run(75);
    check(!g.combatCommand && panel.listHit(g, 200, 270) == '1', "Open software on next ICE poll");
    check(g.m[0x6ad6] == 30 && panel.read(g, 10, 18, 6) == "Hammer", "Stay on ICE page after firing");
    click(200, 367, 20);
    check(g.m[0x6ad6] == 2, "More wraps to first ICE page");
    check(Cyberspace::word(g, 0xfa04) < strength, "Debug mode still damages ICE");
    click(60, 350, 20);
    checkHealth(g);
    click(320, 358, 160);
    check(g.cyberspace() && !g.iceActive(), "Return to flight after ICE");
    click(320, 358, 12);
    check(Controls::roomInput(g) && Panels::active(g), "Native room menu after ICE");

    g = saved;
    controls = {};
    g.m[0xc343] = 96;
    g.m[0xc345] = 16;
    g.noHealthLoss = true;
    for (int skill : {6, 9, 10, 11, 12, 13, 14})
        g.m[0xc300 + skill] = 0;
    run(1);
    click(69, 301, 80);
    click(200, 345, 80);
    g.m[0xfb00] = 0xfe;
    run(60);
    auto showsWord = [&](std::string_view word) {
        return std::any_of(panel.words.begin(), panel.words.end(), [&](auto &w) { return w.value == word; });
    };
    check(g.fighting && g.page() && showsWord("Philosophy") && showsWord("Logic") &&
              panel.listHit(g, 240, 190) == 32, "Chrome lists skills during opening dialogue");
    click(350, 355, 30);
    check(showsWord("Logic") && panel.listHit(g, 140, 190) < 0 &&
              panel.listHit(g, 340, 190) == Game::skillKey + 12, "Only effective attacks accept clicks");
    g.m[0xfb00] = 0xfe;
    for (int i = 0; i < 130 && !g.databaseOpen(); ++i)
    {
        if (g.page())
            controls.pressSpace(g);
        run(1);
    }
    run(60);
    for (int i = 0; i < 6 && g.page(); ++i)
        click(350, 355, 60);
    for (int i = 0; i < 90 && !g.menu(); ++i)
        run(1);
    check(panel.listHit(g, 100, 195) == '4', "Psychologist menu");
    click(100, 195, 60);
    check(g.editingMindprobe() && showsWord("thoughts") && panel.listHit(g, 350, 355) == 0,
          "Mindprobe shows editor and Finish");
    for (char c : std::string_view("TEST\rFEAR"))
        controls.press(g, c);
    run(65);
    check(showsWord("TEST") && showsWord("FEAR"), "Mindprobe multiline input");
    click(350, 355, 30);
    check(g.confirmingMindprobe() && panel.listHit(g, 300, 355) == 'Y' && panel.listHit(g, 410, 355) == 'N',
          "Mindprobe confirmation");
    click(300, 355, 60);
    check(g.menu() && panel.listHit(g, 100, 195) == '4', "Mindprobe returns to menu");
    click(100, 195, 60);
    for (char c : std::string_view("neuromancer"))
        controls.press(g, c);
    run(80);
    check(g.editingMindprobe() && showsWord("NEUROMANCER"), "Lowercase Mindprobe keyword");
    controls.press(g, 0); // F4
    run(30);
    check(g.confirmingMindprobe(), "Finish Mindprobe with F4");
    controls.press(g, 'y');
    run(60);
    check(g.menu() && g.m[0xc194] == 3 && panel.listHit(g, 100, 212) == '5', "AI session recorded");
    click(100, 212, 90);
    check(g.page() && showsWord("intelligence"), "Review last session shows AI response");

    // World Chess Confederation has an AI between ICE and the terminal.
    g = saved;
    controls = {};
    g.m[0xc343] = 160;
    g.m[0xc345] = 64;
    run(1);
    click(69, 301, 80);
    click(200, 345, 80);
    g.m[0xfb00] = 0xfe;
    run(60);
    check(g.fighting && video.matrix.loaded == 0 && !Controls::movementInput(g), "Chess AI encounter");
    if (g.page())
        click(350, 355, 30);
    Game beforePaging = g;
    g.noHealthLoss = true;
    for (int skill : {6, 9, 10, 11, 12, 13, 14})
        g.m[0xc300 + skill] = 2;
    run(1);
    auto quick = [&](int key) {
        return std::find_if(panel.buttons.begin(), panel.buttons.end(), [key](auto b) { return b.key == key; });
    };
    auto useSkill = [&](int skill) {
        auto button = quick(Game::skillKey + skill);
        check(button != panel.buttons.end(), "AI skill button");
        click(button->x + 5, button->y + 5, 20);
        for (int i = 0; i < 180; ++i)
        {
            if (g.page())
                controls.pressSpace(g);
            run(1);
        }
    };
    check(quick(Game::programKey + 30) == panel.buttons.end() && quick(Game::skillKey + 12) == panel.buttons.end() &&
              quick(Game::skillKey + 10) != panel.buttons.end() && quick(Game::skillKey + 14) == panel.buttons.end(),
          "Morphy quick actions exclude Hammer, ineffective attacks and full-health Zen");
    g.m[0xc32e] = 1;
    g.m[0xc32f] = 0;
    run(1);
    useSkill(14);
    check(Cyberspace::word(g, 0xc32e) == Cyberspace::word(g, 0xc32b) &&
              quick(Game::skillKey + 14) == panel.buttons.end(), "Zen heals and hides at full health");
    useSkill(9);
    check(g.m[0xfa11] && Cyberspace::word(g, 0xfa04) == 64, "Quick Logic breaches Morphy");
    check(quick(Game::skillKey + 10) == panel.buttons.end(), "Hide analysis after breach");
    useSkill(12);
    check(Cyberspace::word(g, 0xfa04) == 32, "Quick Philosophy after breach");
    g.m[0xfa15] = 11;
    g.m[0xc3f8] = 28;
    check(!g.combatSkill(6) && g.combatSoftware(30, true), "Final AI allows Kuang Eleven and blocks Evasion");
    g = beforePaging;
    controls = {};
    run(0);
    for (int slot = 0; slot < 8; ++slot)
    {
        g.m[0xc380 + 4 * slot] = 11;
        g.m[0xc381 + 4 * slot] = 1;
    }
    click(180, 300, 20);
    check(panel.listHit(g, 200, 270) == '1' && *target.address<Pixel>(0, 383) == Pax::ink,
          "AI combat software picker");
    click(200, 367, 20);
    click(200, 367, 20);
    click(60, 350, 20);
    click(180, 300, 20);
    check(g.m[0x6ad6] == 30, "Reopen third AI software page");
    click(60, 350, 20);
    g.m[0xc380] = g.m[0xc384] = 0xff;
    click(180, 300, 20);
    check(g.m[0x6ad6] == 2 && panel.listHit(g, 200, 270) == '1',
          "Return to first page when remembered page no longer exists");
    g = beforePaging;
    controls = {};
    run(0);
    click(180, 300, 20);
    click(60, 350, 20);
    checkHealth(g);
    // Call each live damage routine with one HP left, an exact hit and overkill.
    for (bool skill : {false, true})
        for (int damage : {95, 96, 97})
        {
            Game hit = g;
            hit.m[0xfa04] = 96;
            hit.m[0xfa05] = 0;
            int amount = skill ? 0x5f : 0xfa00;
            hit.m[amount] = damage;
            hit.m[amount + 1] = 0;
            hit.p |= 4; // Run without the raster interrupt.
            hit.push(0x19);
            hit.push(0x19); // Return to the idle loop at $191a.
            hit.pc = skill ? 0xe25e : 0x1925;
            hit.raster(22, 1);
            check(Cyberspace::word(hit, 0xfa04) == (damage < 96 ? 1 : 0) &&
                      (hit.m[0xfb00] == 0xfe) == (damage >= 96),
                  "AI defeat at zero HP");
        }
    g.m[0xfb00] = 0xfe;
    for (int i = 0; i < 60 && !g.page(); ++i)
        run(1);
    check(g.fighting && g.page() && Panels::speech(g).rows, "AI victory dialogue");
    controls.pressSpace(g);
    for (int i = 0; i < 60 && !g.databaseOpen(); ++i)
        run(1);
    check(g.databaseOpen(), "Prompt terminal entry after AI victory");
    run(60);
    check(g.databaseOpen() && g.page() && *target.address<Pixel>(8, 8) == 0xff58877b,
          "Native terminal after AI combat");

    // Enter Panther Moderns through ICE, without logging in via Comlink.
    g = saved;
    controls = {};
    g.m[0xc343] = 224;
    run(1);
    click(69, 301, 80);
    click(200, 345, 80);
    check(g.iceActive() && !g.visitedSites.contains(g.siteBlock(6)), "ICE alone is not a site visit");
    g.m[0xfb00] = 0xfe; // Supply the winning hit.
    run(400);
    check(g.databaseOpen() && g.page() && *target.address<Pixel>(8, 8) == 0xff58877b,
          "Native terminal after defeating ICE");
    click(350, 355, 60);
    click(350, 355, 60);
    check(g.boardEditor() && panel.listHit(g, 100, 175) == '3', "Panther Moderns level two menu");
    click(100, 157, 60);
    check(g.indirect(0x6f) == 0x7d21 && panel.listHit(g, 100, 120) == '1', "Modern BBS via cyberspace");
    click(300, 355, 60);
    click(100, 120, 160);
    check(g.cyberspace() && !g.databaseOpen(), "Leave database for flight");
    check(g.visitedSites.contains(g.siteBlock(6)), "Visiting Panther Moderns marks its radar site");
    g.m[0xc343] = 192;
    g.m[0xc345] = 112;
    run(0);
    check(*target.address<Pixel>(460, 328) == 0xff63cced && *target.address<Pixel>(462, 330) == Pax::ink &&
              *target.address<Pixel>(436, 343) == Pax::brass, "Visited site is hollow and nearby unvisited site is solid");
}

inline void testComlink(Drive &drive)
{
    Game g(drive);
    g.m[0xc330] = 7; // Gentleman Loser
    g.m[0xc143] = 0x80;
    g.m[0xc2fc] = 40; // UXB
    g.m[0xc2fd] = 1;
    g.m[0xc2fe] = 50;
    g.m[0xc3fc] = 10; // Comlink 1.0
    g.m[0xc3fd] = 1;
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto run = [&](int frames)
    {
        while (frames--)
        {
            controls.sample(g);
            g.frame();
            if (g.m[0x7403] == 2 && g.m[0x51d5] == 1 && g.m[0x51da] == 15 && !g.m[0xc347])
            {
                video.render(g, target);
                check(*target.address<Pixel>(10, 238) != palette[1], "No exposed Comlink border");
            }
        }
        video.render(g, target);
    };
    for (int i = 0; i < 16 && !g.menu(); ++i)
    {
        if (g.page())
            controls.fire = 3;
        run(20);
    }
    auto send = [&](int key)
    {
        controls.press(g, Byte(key));
        run(16);
    };
    auto operate = [&]
    {
        for (char key : std::string_view("I3O1"))
        {
            send(key);
            run(60);
        }
    };
    operate();
    check(g.editingLine() && Panels::listOpen(g) && panel.listHit(g, 220, 350) == 13, "Comlink input");
    for (char key : std::string_view("wasx\004d"))
    {
        controls.press(g, Byte(key));
        for (int tick = 0; tick < 8; ++tick)
        {
            run(1);
            check(panel.caretAddress >= 0 && panel.listHit(g, 220, 350) == 13 &&
                      *target.address<Pixel>(175, 294) == 0xff1a3030,
                  "Comlink field disappeared during a keystroke");
        }
    }
    check(!std::memcmp(g.m.data() + 0x200, "WASD", 4), "Link code takes movement letters");
    send(panel.listHit(g, 220, 350));
    run(60);
    check(g.page() && Panels::comlinkOpen(g), "Unknown link feedback");
    controls.fire = 3;
    run(60);
    check(g.editingLine() && panel.listHit(g, 395, 350) == 0, "Retry link or cancel");
    send(panel.listHit(g, 395, 350));
    run(60);
    check(Controls::roomInput(g) && !Panels::listOpen(g), "Cancel returns to room");

    // A cyberspace-capable deck offers two options before the code editor.
    g.m[0xc2fc] = 0x53;
    g.m[0xc3fd] = 6;
    operate();
    check(panel.listHit(g, 210, 290) == '1' && panel.listHit(g, 210, 320) == '2', "Comlink options");
    {
        auto deck = g;
        auto roomPixel = *target.address<Pixel>(10, 10);
        send(panel.listHit(g, 210, 320));
        check(!g.m[0xc347] && g.m[0x7403] == 1 && *target.address<Pixel>(10, 10) == roomPixel,
              "Keep the completed room while loading cyberspace");
        run(150);
        check(g.cyberspace() && panel.listHit(g, 200, 300) == 'I' &&
                  *target.address<Pixel>(10, 10) == *video.net.sky.address<Pixel>(10, 10),
              "Native cyberspace and software control");
        auto checkFlight = [&]
        {
            for (int i = 0; i < 4; ++i)
            {
                Game flight = g;
                Controls keys;
                int axis = i < 2 ? 0xc345 : 0xc343;
                int before = Cyberspace::word(flight, axis);
                keys.press(flight, "wSaD"[i]);
                for (int tick = 0; tick < 24; ++tick)
                {
                    keys.sample(flight);
                    flight.frame();
                }
                int delta = Cyberspace::word(flight, axis) - before;
                check((i == 0 || i == 3) ? delta > 0 : delta < 0, "Fly with WASD");
                check(!flight.diskOpen() && !flight.m[0x6a], "Flight does not open Files or Skills");
            }
        };
        checkFlight();
        // One step inside the northeast corner of zone zero.
        for (bool unlocked : {false, true})
        {
            Game edge = g;
            edge.m[0xc32d] = 0;
            edge.m[0xc343] = 240;
            edge.m[0xc345] = 112;
            edge.m[0xc344] = edge.m[0xc346] = 0;
            edge.m[0xfa2c] = unlocked;
            Cyberspace::FlightBounds bounds(edge);
            check(!bounds.blocked(240, 112) && bounds.blocked(256, 112) != unlocked &&
                      bounds.blocked(240, 128) != unlocked && bounds.blocked(0, 48) != unlocked &&
                      bounds.blocked(80, 0) != unlocked, "Zone boundary shading follows EasyRider");
            video.render(edge, target);
            auto floor = *target.address<Pixel>(255, 170);
            check(((*target.address<Pixel>(480, 301) == 0xff491820) != unlocked) &&
                      (((floor >> 16) & 255) > (floor & 255)) != unlocked, "Restricted grid and radar agree");
            for (char direction : std::string_view("wd"))
            {
                Game flight = edge;
                Controls keys;
                keys.press(flight, direction);
                for (int tick = 0; tick < 24; ++tick)
                {
                    keys.sample(flight);
                    flight.frame();
                }
                check((flight.m[0xc32d] != 0) == unlocked, "Flight agrees with the shaded boundary");
            }
        }
        // Approach the Cheap Hotel from one step south, then back out.
        g.m[0xc343] = 112;
        g.m[0xc345] = 96;
        g.m[0xc344] = g.m[0xc346] = 0;
        run(1);
        testFlightSave(g);
        check(*target.address<Pixel>(468, 336) == Pax::brass, "Radar includes database at 160,80");
        send('w');
        run(64);
        check(panel.listHit(g, 300, 345) == 'N', "Held W leaves database entry prompt open");
        send('N');
        run(64);
        check(Controls::movementInput(g) && Cyberspace::word(g, 0xc345) == 96, "Resume flight after No");
        checkFlight();
        send('f');
        run(40);
        check(g.diskOpen(), "Files shortcut in cyberspace");
        send('X');
        run(40);
        send('z');
        run(40);
        check(g.page() && g.m[0x51d6] == 6 && g.m[0x51d7] == 32, "Empty Skills in cyberspace");
        controls.pressSpace(g);
        run(40);
        send(panel.listHit(g, 200, 300));
        run(40);
        check(panel.listHit(g, 200, 270) == '1', "Cyberspace software list");
        controls.wasd = 8;
        run(1);
        check(!controls.wasd, "Cyberspace menu clears held movement");
        send('X');
        run(40);
        controls.press(g, Byte(panel.listHit(g, 320, 360)));
        for (int i = 0; i < 12 && g.returningFromNet; ++i)
        {
            run(1);
            if (g.returningFromNet)
                check(*target.address<Pixel>(10, 10) == *video.net.sky.address<Pixel>(10, 10),
                      "Hold flight view until the room is unpacked");
        }
        check(!g.returningFromNet && Controls::roomInput(g), "Prompt disconnect to room");
        g = deck;
        controls = {};
        video.render(g, target);
    }
    send(panel.listHit(g, 210, 290));
    run(60);
    check(g.editingLine() && Panels::comlinkOpen(g), "Enter link code option");
    // SEA upgrade, using the same Comlink prompt as the other database tests.
    {
        Game start = g;
        g.m[0xc33a] = 100;
        g.m[0xc301] = 0; // CopTalk level 1
        for (char key : std::string_view("SOFTEN\r"))
            send(key);
        run(50);
        controls.pressSpace(g);
        run(40);
        for (char key : std::string_view("PERMAFROST\r"))
            send(key);
        run(50);
        controls.pressSpace(g);
        run(40);
        send('4');
        for (std::string_view result : {"complete", "Unable"})
        {
            check(panel.listHit(g, 100, 140) == '1', "SEA CopTalk option");
            send('1');
            check(g.page() && g.m[0xc301] == 1, "CopTalk reaches level 2 without a delay");
            run(200);
            check(g.page() && std::any_of(panel.words.begin(), panel.words.end(),
                  [&](const auto &word) { return word.value == result; }), "SEA result stays visible");
            send(panel.listHit(g, 355, 355));
        }
        send('X');
        send('X');
        run(50);
        check(Controls::roomInput(g) && g.m[0xc301] == 1, "Leave SEA with CopTalk level 2");
        g = start;
    }
    // Transfer between the two in-game accounts, independent of the Comlink chip.
    {
        Game start = g;
        g.m[0xc33a] = 100;
        auto submit = [&](std::string_view line)
        {
            for (char key : line)
                controls.press(g, key);
            controls.press(g, 13);
            run(int(line.size()) * 5 + 32);
        };
        for (auto line : {"BANKGEMEIN", "VERBOTEN"})
        {
            submit(line);
            run(60);
            controls.pressSpace(g);
            run(40);
        }
        send('6');
        run(40);
        g.m[0xc19a] = 100;
        int source = g.credits(0xc19a), destination = g.credits(0xc340);
        submit("646328356481");
        submit("BOZOBANK");
        submit("17");
        Game pending = g;
        g.m[0xc196] = 0; // The original script rejects the transfer in this state.
        submit("712345450134");
        check(g.page() && g.credits(0xc19a) == source && g.credits(0xc340) == destination &&
              panel.read(g, 1, 15, 38).find("Unable to transfer") != std::string::npos,
              "Rejected transfer leaves both balances intact");
        g = pending;
        g.m[0xc196] = 2;
        submit("712345450134");
        check(g.page() && panel.read(g, 1, 15, 38).find("Transfer complete") != std::string::npos,
              "Bozobank transfer completes without the simulated delay");
        run(200);
        check(g.page() && g.credits(0xc19a) == source - 17 && g.credits(0xc340) == destination + 17,
              "Transfer applies exactly once and waits for acknowledgement");
        controls.pressSpace(g);
        run(40);
        check(!g.page(), "Dismiss transfer result");
        g = start;
    }
    // Both police logins share a list and details. Only level 2 can edit.
    for (bool editable : {false, true})
    {
        Game start = g;
        g.m[0xc33a] = 100;
        for (auto line : {"KEISATSU", editable ? "SUPERTAC" : "WARRANTS"})
        {
            for (char key : std::string_view(line))
                controls.press(g, key);
            send(13);
            run(120);
            controls.pressSpace(g);
            run(40);
        }
        check(panel.listHit(g, 100, 140) == '1' && panel.listHit(g, 100, 157) == -1, "Single Warrants menu");
        send(panel.listHit(g, 100, 140));
        run(40);
        for (int row = 0; row < 5; ++row)
        {
            int key = panel.listHit(g, 100, 122 + row * 18);
            check(key == '1' + row, "Warrant list");
            send(key);
            run(40);
            check(panel.read(g, 1, 7, 5) == "Name:" && panel.listHit(g, 300, 355) == 'X' &&
                  panel.listHit(g, 415, 355) == (editable ? 'E' : -1), "Warrant detail actions");
            if (!editable)
            {
                send('E');
                check(!g.editingLine() && g.indirect(0x6f) == 0x81f5, "Read-only warrant rejects E");
            }
            if (editable && row == 0)
            {
                send(panel.listHit(g, 415, 355));
                run(40);
                check(g.editingLine() && panel.listHit(g, 265, 355) == 0, "Edit warrant name");
                send(panel.listHit(g, 265, 355));
            }
            else
                send(panel.listHit(g, 300, 355));
            run(40);
            check(panel.listHit(g, 100, 122) == '1', "Return to warrant list");
        }
        g = start;
    }
    testModernBob(g);
    testHotelBill(g);
    testTournament(g);
    Notepad pad;
    Typeface font("LiberationSans-Regular.ttf");
    Typeface serif("LiberationSerif-Regular.ttf");
    auto clickNote = [&](int x, int y)
    {
        video.render(g, target);
        pad.draw(g, panel, target, font, serif);
        pad.mx = x;
        pad.my = y;
        pad.click(g, controls, panel);
    };
    pad.show();
    for (char c : std::string_view("regfellow"))
        pad.input(c);
    pad.save(g);
    clickNote(80, 175);
    check(!pad.open, "Insert saved link");
    run(60);
    check(g.editingLine() && !std::memcmp(g.m.data() + 0x200, "REGFELLOW", 9), "Link awaits Enter");
    check(drive.save(3, g.m.data() + 0xc100), "Create temporary board save");
    g.activeSlot = 3;
    send(13);
    run(120);
    check(g.m[0xc347] == 2 && !Panels::listOpen(g), "Comlink hands off to database");
    auto waitFor = [&](auto ready)
    {
        for (int i = 0; i < 160; ++i)
        {
            run(1);
            if (ready())
                return;
        }
        throw std::runtime_error("Database input timeout");
    };
    waitFor([&] { return panel.listHit(g, 355, 355) == 32; });
    check(*target.address<Pixel>(8, 8) == 0xff58877b, "Database welcome panel");
    pad.show();
    clickNote(450, 175); // Edit the single word saved earlier.
    clickNote(370, 106);
    auto password = std::find_if(panel.words.begin(), panel.words.end(),
                                 [](auto &w) { return w.value == "VISITOR"; });
    check(password != panel.words.end() && pad.picking, "Welcome password is selectable");
    clickNote(password->left + 1, password->top + 2);
    clickNote(450, 357);
    check(g.notes.size() == 1 && g.notes[0] == Note{"regfellow", "VISITOR"}, "Pair the password");
    pad.open = false;
    controls.press(g, 32);
    waitFor([&] { return g.editingLine(); });
    check(panel.listHit(g, 385, 355) == 13 && panel.caretAddress >= 0, "Database password field");
    pad.show();
    clickNote(253, 176);
    run(45);
    check(!pad.open && g.editingLine() && !std::memcmp(g.m.data() + 0x200, "VISITOR", 7),
          "Password inserted without submitting");
    controls.press(g, 13);
    waitFor([&] { return g.page(); });
    check(panel.read(g, 1, 7, 38).find("Cleared for level 1") != std::string::npos, "Visitor login");
    controls.fire = 3;
    waitFor([&] { return !g.page() && panel.listHit(g, 100, 140) == '1'; });
    int cash = g.cash();
    run(120);
    check(cash > 1 && g.cash() == cash - 1, "Original database charge");
    controls.press(g, '1');
    waitFor([&] { return panel.listHit(g, 100, 122) == '1'; });
    check(panel.listHit(g, 300, 354) == 'X', "Database gallery exit");
    controls.press(g, 'X');
    waitFor([&] { return panel.listHit(g, 100, 140) == '1'; });
    // Reading a long message or review must not stall on the bitmap scroll.
    auto select = [&](int key)
    {
        if (key == 32)
            controls.fire = 3;
        else
            controls.press(g, Byte(key));
        for (int tick = 0; tick < 16; ++tick)
            run(1);
    };
    g.m[0xc33a] = 100;
    check(g.visitedSites.contains(g.databaseBlock) && Drive(drive.directory).sites[3] == g.visitedSites,
          "Comlink persists a visit before reading any posts");
    auto labels = [&](std::string_view value)
    {
        return std::count_if(panel.words.begin(), panel.words.end(),
                             [&](const auto &word) { return word.value == value; });
    };
    select('1');
    check(labels("BACK") == 1 && panel.listHit(g, 300, 355) == 'X', "BBS back button");
    check(g.readBoards.empty() && labels("NEW") == 9, "Browsing leaves board entries unread");
    select('1');
    check(g.page() && panel.read(g, 1, 10, 38).find("Raphael") != std::string::npos, "Gallery message");
    select(32);
    check(!g.page() && panel.listHit(g, 100, 122) == '1', "Space returns to gallery");
    check(g.readBoards == BoardHistory{g.boardRecord(0)} && labels("READ") == 1 && labels("NEW") == 8,
          "Only the opened post is read");
    select('1');
    select(32);
    check(g.readBoards.size() == 1, "Reopening a post keeps one read flag");
    Drive restored(drive.directory);
    check(Game(restored, "", 3).readBoards == g.readBoards && restored.boards[0].empty() &&
          Game(restored).readBoards.empty(), "Board flags persist only in the active slot");
    check(Game(restored, "", 3).visitedSites == g.visitedSites && Game(restored).visitedSites.empty(),
          "Site visits persist only in the active slot");
    g.activeSlot = -1;
    std::ofstream(drive.historyFile(3)) << g.readMessages.to_string() << '\n' << g.boardRecord(0);
    check(Drive(drive.directory).sites[3].contains(g.databaseBlock), "Recover visits from older board history");
    fs::remove(drive.file(3));
    fs::remove(drive.historyFile(3));
    fs::remove(drive.notesFile(3));
    drive.sites[3].clear();
    drive.notebooks[3].clear();
    drive.saves[3].clear();
    drive.boards[3].clear();
    select('X');
    select('3');
    select('1');
    check(g.page() && panel.read(g, 1, 3, 38).find("Scout") != std::string::npos, "Fast software review");
    select(32);
    check(g.page() && panel.read(g, 1, 16, 38).find("levels the base") != std::string::npos,
          "Space advances review");
    select(32);
    select('X');
    select('2');
    select('1');
    check(g.page() && g.m[0xc3f8] == 24 && g.m[0xc3f9] == 2, "BattleChess 2.0 installed");
    run(60);
    check(g.page() && std::any_of(panel.words.begin(), panel.words.end(),
                                  [](const auto &w) { return w.value == "complete"; }),
          "Download confirmation stays visible");
    select(32);
    check(!g.page() && panel.listHit(g, 100, 158) == '1', "Return to checkout");
    select('X');
    g.m[0xc33a] = 1;
    waitFor([&] { return g.page() && !g.cash(); });
    check(panel.read(g, 1, 5, 38).find("Out of credits") != std::string::npos, "Database session expired");
}

inline void testCourt(Drive &drive)
{
    Game g(drive);
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    int choices = 0, sentences = 0;
    for (int tick = 0; tick < 650 && sentences < 2; tick++)
    {
        if (g.menu() && !g.m[0x6a] && controls.exit < 0 && !controls.fire && g.room <= 1)
            controls.leave(g, g.room == 0 ? 2 : 1);
        controls.sample(g);
        g.frame();
        video.render(g, target);
        if (tick % 16 || (!g.page() && !g.choice()))
            continue;
        if (g.room == 2 && (g.choice() || choices))
        {
            auto bubble = Panels::speech(g);
            check(bubble.rows >= 3, "Missing court dialogue");
            if (g.choice())
            {
                auto &rows = video.panels.replies;
                check(rows.size() == 4 && rows[1].lines.front() == "I'm innocent!", "Court reply list");
                for (int i = 0; i < 4; i++)
                    check(video.panels.replyHit(100, rows[i].top + 5) == i, "Reply click");
                for (int i = 0; i < 30; i++)
                {
                    controls.sample(g, 1, false, true);
                    g.frame();
                }
                check(g.choice() && g.reply == 0, "Held input skipped reply");
                g.reply = 1;
                g.confirmReply();
                check(g.m[0xbcd7] == 1, "Selected reply");
                controls = {};
                ++choices;
                continue;
            }
            check(*target.address<Pixel>(px(160), px(5)) == 0xff162323, "Original speech border visible");
            ++sentences;
        }
        controls.fire = 3;
    }
    check(choices && sentences == 2, "Court response and sentence");
}
inline void testRoomKeys(const Game &start)
{
    check(Controls::roomInput(start), "Room shortcuts available");
    constexpr std::string_view keys = "wsad";
    for (int i = 0; i < 4; ++i)
    {
        Game g = start;
        Controls controls;
        g.m[0xc331] = 90; // Start clear of the west wall.
        const int axis = 0xc331 + (i < 2);
        const int before = g.m[axis];
        controls.press(g, keys[i]);
        check(controls.queue.empty(), "Movement letter queued as command");
        for (int tick = 0; tick < 25; ++tick)
        {
            controls.sample(g);
            g.frame();
        }
        check(i % 2 ? g.m[axis] > before : g.m[axis] < before, "Walk with WASD");
        check(!g.diskOpen() && !Panels::listOpen(g), "Walking does not open Files or Skills");
    }
    Game g = start;
    Controls controls;
    controls.press(g, 'z');
    for (int tick = 0; tick < 60; ++tick)
    {
        controls.sample(g);
        g.frame();
    }
    check(Panels::listOpen(g) && g.m[0x4868] == 4, "Z opens Skills");
}

inline void testInventory(Game g)
{
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &hud = video.panels;
    auto run = [&]
    {
        for (int tick = 0; tick < 60; ++tick)
        {
            controls.sample(g);
            g.frame();
        }
        video.render(g, target);
    };
    auto click = [&](int icon)
    {
        auto [x, y] = Panels::pointer(icon);
        g.px = x;
        g.py = y;
        hud.hover = icon;
        controls.click();
        run();
    };
    auto select = [&](int x, int y, int expected)
    {
        int key = hud.listHit(g, x, y);
        check(key == expected, "Inventory hit test");
        if (key == 32)
            controls.fire = 3;
        else
            controls.queue.push_back(Byte(key));
        run();
    };
    for (int mode : {3, 2, 1, 0})
    {
        click(0);
        check(g.m[0xc1a4] == mode && !hud.read(g, 1, 18, 10).empty(), "Status cycle");
        check(hud.read(g, 1, 18, 10).find(hud.statusValue(g)) != std::string::npos, "Live status value");
    }
    for (int icon : {6, 4})
    {
        click(icon);
        check(g.page() && Panels::listOpen(g) && hud.buttons.empty(), "Empty ROM or Skills");
        select(76, 356, 32);
        check(!Panels::listOpen(g) && !g.page(), "Empty list dismissal");
    }
    click(1);
    check(Panels::listOpen(g) && hud.buttons.size() == 3, "Inventory entries");
    select(200, 290, '2');
    select(200, 316, 'D');
    select(339, 344, 'N');
    select(200, 290, '2');
    select(200, 290, 'O');
    check(g.page(), "Operate item feedback");
    select(76, 356, 32);
    select(200, 265, '1');
    select(200, 340, 'G');
    check(Pax::typing(g) && Panels::listOpen(g), "Credit amount entry");
    check(hud.read(g, 7, 19, 1) == std::string(1, Typeface::caret), "Credit prompt caret");
    controls.queue.push_back('0');
    controls.queue.push_back(13);
    run();
    check(!Panels::listOpen(g), "Return from credit prompt");
    if (g.page())
    {
        controls.fire = 3;
        run();
    }
    g.m[0xc2fc] = 0x44; // CopTalk chip
    g.m[0xc2fd] = 1;
    click(1);
    select(200, 317, '3');
    select(200, 290, 'O');
    check(g.page() && g.m[0xc301] == 0 && g.m[0xc2fc] == 0xff, "First implant consumes chip");
    select(76, 356, 32);
    select(70, 354, 'X');

    g.m[0xc301] = 1;
    g.m[0xc2fc] = 0x44;
    click(1);
    check(std::any_of(hud.words.begin(), hud.words.end(), [](const auto &w) { return w.value == "installed"; }),
          "Spare chip shows installed level");
    select(200, 317, '3');
    select(200, 290, 'O');
    check(g.page() && g.m[0xc301] == 1 && g.m[0xc2fc] == 0x44, "Spare preserves upgraded skill and chip");
    select(76, 356, 32);
    select(70, 354, 'X');

    g.m[0xc300] = 1;
    g.m[0xc301] = 2;
    click(4);
    check(!g.page() && hud.buttons.size() == 3, "Populated Skills");
    select(70, 354, 'X');
    check(!Panels::listOpen(g), "Exit Skills");

    g.m[0xc300] = g.m[0xc301] = 0xff;
    Game beforeDebug = g;
    g.m[0xc303] = 3;
    for (int slot : {1, 5, 9, 15, 23, 30})
    {
        g.m[0xc380 + 4 * slot] = 14;
        g.m[0xc381 + 4 * slot] = 1;
        g.m[0xc382 + 4 * slot] = 1;
    }
    click(4);
    select(200, 265, '1');
    select(200, 367, 'M');
    check(g.m[0x6ad6] == 23, "Second Debug page");
    select(200, 265, '1');
    check(g.page() && !g.m[0xc382 + 4 * 23], "Debug repairs selected program");
    select(76, 356, 32);
    check(g.m[0x6ad6] == 23 && hud.listHit(g, 200, 265) == '1', "Stay on Debug page after repair");
    select(200, 367, 'M');
    check(g.m[0x6ad6] == 1, "More wraps to first Debug page");
    g = beforeDebug;
    controls = {};
    run();
    g.m[0xc307] = 3; // Cryptology level 4
    click(4);
    select(200, 265, '1');
    for (char key : std::string_view("ABURAKKOI\r"))
        controls.press(g, key);
    run();
    auto result = std::find_if(hud.words.begin(), hud.words.end(),
                               [](const auto &w) { return w.value == "UCHIKATSU"; });
    check(g.page() && result != hud.words.end() && result->top >= 334, "Cryptology result on bottom row");
    Notepad pad;
    pad.show();
    pad.picking = true;
    pad.mx = result->left + 1;
    pad.my = result->top + 2;
    Typeface font("LiberationSans-Regular.ttf");
    Typeface serif("LiberationSerif-Regular.ttf");
    pad.draw(g, hud, target, font, serif);
    pad.click(g, controls, hud);
    check(pad.draft == "UCHIKATSU" && pad.buttons.back().y < 50, "Pick decoded word below toolbar");
}

inline void testAlleySave()
{
    Drive drive;
    Game g(drive);
    g.m[0xc330] = 25;
    Controls controls;
    auto press = [&](int key)
    {
        if (key == 32)
            controls.pressSpace(g);
        else if (key)
            controls.press(g, Byte(key));
        for (int i = 0; i < 50; ++i)
        {
            controls.sample(g);
            g.frame();
        }
    };
    press(0);
    press(32);
    press(32);
    check(g.m[3] != 255 && g.m[0xc188] == 1, "First alley visit");
    for (char key : std::string_view("fS1fL1"))
        press(key);
    check(!drive.saves[0].empty() && g.m[3] != 255 && g.m[0xc188] == 1, "Files restores alley actor");
    press(32);
    press(32);
    press('T');
    check(g.choice(), "Restored alley conversation");
    g.reply = 2;
    g.confirmReply();
    press(0);
    press(32);
    press(32);
    check(g.m[3] == 255, "Dismiss alley actor");
    for (char key : std::string_view("fS2"))
        press(key);
    for (int slot : {0, 1, 2})
    {
        if (slot == 2)
        {
            drive.saves[2] = drive.saves[0];
            drive.saves[2][0x88] = 1; // Original save format.
        }
        g = Game(drive, "", slot);
        press(0);
        check(g.room == 25 && (g.m[3] == 255) == (slot == 1) && g.m[0xc188] == 1,
              "Title load preserves alley presence and visit flag");
    }
}

inline void testDisk(const Game &start)
{
    Game g = start;
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &panel = video.panels;
    auto press = [&](int key)
    {
        if (key == 32)
            controls.fire = 3;
        else
            controls.press(g, Byte(key));
        for (int i = 0; i < 60; ++i)
        {
            controls.sample(g);
            g.frame();
        }
        video.render(g, target);
    };
    auto click = [&](int x, int y, int expected)
    {
        int key = panel.listHit(g, x, y);
        check(g.diskOpen() && key == expected, "Disk button");
        press(key);
    };

    press('f');
    click(230, 268, 'S');
    check(g.drive->slotName(0) == "Molly" && g.drive->slotName(1) == "Empty slot", "Disk slot names");
    check(panel.listHit(g, 240, 296) == '2', "Save to empty slot");
    click(64, 352, 'X');
    press('f');
    click(230, 298, 'L');
    check(panel.listHit(g, 240, 296) == -1, "Empty load slot disabled");
    press('2');
    check(g.loadingSlot(), "Empty load shortcut ignored");
    click(230, 268, '1');
    check(g.notes == Notebook{Note{"REGFELLOW", ""}}, "Load notes with game");
    check(g.activeSlot == 0 && !g.diskOpen() && g.readMessages.count() == 6, "Disk load");
    g.notes[0][1] = "VISITOR";
    press('f');
    press('S');
    press('3');
    Drive copy(g.drive->directory);
    check(g.activeSlot == 2 && copy.notebooks[2] == g.notes &&
          copy.notebooks[0] == Notebook{Note{"REGFELLOW", ""}}, "Save As copies notes independently");
    press('f');
    press('L');
    press('1');
    check(g.notes == copy.notebooks[0], "Reload original notes");
    press('f');
    click(230, 328, 'N');
    click(370, 340, 'N');
    check(!g.diskOpen() && g.activeSlot == 0, "Cancel new game");
    press('f');
    click(230, 358, 'P');
    click(270, 310, 32);
    check(!g.diskOpen(), "Resume from disk menu");
    // Load a character with $2006 and refresh the original status cells.
    auto rich = g.drive->saves[0];
    Drive external(g.drive->directory);
    check(external.save(1, rich.data()), "Create slot while game is running");
    press('f');
    press('L');
    check(panel.listHit(g, 240, 296) == '2', "Load menu discovers new slot");
    // Simulate an edit made after the slot list was opened.
    rich[0x23a] = 2006 & 255;
    rich[0x23b] = 2006 >> 8;
    rich[0x88] = 1;
    check(external.save(1, rich.data()), "Edit open slot externally");
    press('2');
    check(g.m[0xc188] == 1, "Load uses the edited encounter flag");
    check(g.notes.empty(), "Notes from another slot must not follow the player");
    press('f');
    press('L');
    rich[0x88] = 0;
    check(external.save(1, rich.data()) && external.saveNotes(1, {Note{"SENSE/NET", ""}}),
          "Update active slot externally");
    press('2');
    check(!g.m[0xc188] && g.notes == Notebook{Note{"SENSE/NET", ""}},
          "Reload active slot and slash-containing note without restarting");
    check(g.activeSlot == 1 && panel.statusValue(g) == "$2006", "Loaded balance");
    for (int i = 0; i < 4; ++i)
        press('M');
    check(panel.read(g, 1, 18, 10).find("$2006") != std::string::npos, "Previous balance visible");
    press('f');
    click(230, 328, 'N');
    click(230, 340, 'Y');
    check(g.newGameDialog() && Pax::typing(g), "New character prompt");
    Game blank = g;
    const auto block = Typeface::mix(0xff1a3030, Pax::paper, 255);
    check(*target.address<Pixel>(186, 306) == block, "Empty name caret");
    press('J');
    press('O');
    int cursorX = 186 + panel.text.measure(19, "JO");
    check(*target.address<Pixel>(cursorX, 306) == block, "Caret follows name");
    for (int i = 0; i < 25; ++i)
        g.frame();
    video.render(g, target);
    check(*target.address<Pixel>(cursorX, 306) == 0xff1a3030, "Caret blinks off");
    press(4);
    check(*target.address<Pixel>(186 + panel.text.measure(19, "J"), 306) == block,
          "Backspace resets caret blink");
    press('o');
    click(260, 343, 13);
    check(g.page() && !g.diskOpen() && g.m[0xc320] == 'J' && g.m[0xc321] == 'o' && !g.m[0xc322],
          "Start named game");
    check(panel.statusValue(g) == "$6", "Fresh credits before the first Space");
    check(g.notes.empty(), "New game clears notes");
    check(g.activeSlot == -1 && g.readMessages.none() && g.drive->history[0].count() == 6,
          "New game detaches from saved history");
    g = blank;
    press(13);
    check(g.page() && !g.diskOpen() && !std::memcmp(g.m.data() + 0xc320, "Case", 5), "Start default game");
    check(panel.statusValue(g) == "$6", "Default character credits");
    fs::remove(external.file(1));
    fs::remove(external.notesFile(1));
    g.drive->refreshSlots();
    check(g.drive->saves[1].empty(), "Deleted slot cleared on refresh");
}

inline void testFineCollection(const Game &start)
{
    Game g = start;
    Controls controls;
    auto send = [&](int key)
    {
        if (key == 32)
            controls.fire = 3;
        else
            controls.queue.push_back(Byte(key));
        for (int i = 0; i < 80; ++i)
        {
            controls.sample(g);
            g.frame();
        }
    };
    g.m[0xc190] = Byte(500);
    g.m[0xc191] = Byte(500 >> 8);
    send('p');
    send(32);
    send('2');
    check(g.cash() == 6 && g.bank() == 1500 && !g.outstandingFine(), "PAX collects from bank only");
    g = start;
    g.m[0xc190] = Byte(500);
    g.m[0xc191] = Byte(500 >> 8);
    g.m[0xc33a] = Byte(2006);
    g.m[0xc33b] = Byte(2006 >> 8);
    g.m[0xc33d] = g.m[0xc33e] = 0;
    send('P');
    send(32);
    send('2');
    check(g.cash() == 2006 && !g.bank() && g.outstandingFine() == 500, "No overdraft");
    for (char key : std::string_view("U300\r"))
        send(key);
    check(g.cash() == 1706 && !g.bank() && g.outstandingFine() == 200, "Partial collection");
    for (char key : std::string_view("U300\r"))
        send(key);
    check(g.cash() == 1406 && g.bank() == 100 && !g.outstandingFine(), "Clear fine on next deposit");
}

inline void testPax(const Game &start)
{
    Game g = start;
    Controls controls;
    Video video;
    Bitmap target(vgaWidth, vgaHeight, format());
    auto &terminal = video.panels.pax;
    int frames = 80;
    auto send = [&](int key)
    {
        if (key == 32)
            controls.fire = 3;
        else
            controls.press(g, Byte(key));
        for (int i = 0; i < frames; i++)
        {
            controls.sample(g);
            g.frame();
        }
        video.render(g, target);
    };
    auto click = [&](int row, int expected)
    {
        int key = terminal.hit(g, 100, Pax::top + row * Pax::advance + 10);
        check(key == expected, "PAX menu hit test");
        send(key);
    };
    send('P');
    check(Pax::active(g) && g.page() && *target.address<Pixel>(8, 8) == 0xff58877b, "PAX welcome");
    click(0, 32);
    click(2, '2');
    click(6, 'T');
    check(g.page() && video.panels.read(g, 1, 8, 38).find("day type") != std::string::npos,
          "Transaction record");
    send(32);
    click(3, 'X');
    frames = 12; // PAX should accept the next action without a one-second wait.
    click(3, '3');
    check(g.readMessages.none(), "Browsing news must leave articles unread");
    click(2, '1');
    check(g.page() && Pax::active(g), "PAX news article");
    check(g.readMessages[Bulletin::messages], "Opened news article");
    for (int i = 0; i < 8 && g.page(); i++)
        send(32);
    check(terminal.leave && g.bulletin(0, true).is_read && !g.bulletin(1, true).is_read, "News read status");
    send('X');
    click(4, '4');
    auto post = [&](std::string_view recipient, int answer, int expected)
    {
        click(2, 'S');
        for (char c : recipient)
            send(c);
        auto &hud = video.panels;
        check(hud.read(g, 7 + int(recipient.size()), 9, 1) == std::string(1, Typeface::caret),
              "Recipient caret");
        for (char c : std::string_view("\rWasdfz"))
            send(c);
        check(Pax::typing(g) && terminal.hit(g, 246, 354) == 0, "Finish PAX message");
        check(hud.read(g, 1, 12, 7) == "Wasdfz" + std::string(1, Typeface::caret), "Message caret");
        if (recipient == "ARMITAGE" && answer == 'N')
        {
            send(13);
            check(hud.read(g, 1, 13, 1) == std::string(1, Typeface::caret), "New line caret");
        }
        send(0);
        check(hud.caretAddress == -1, "Caret hidden after editing");
        check(Pax::confirming(g) && *target.address<Pixel>(146, 342) == 0xff254749,
              "Visible send confirmation");
        int key = terminal.hit(g, answer == 'Y' ? 196 : 316, 354);
        check(key == answer, "Send confirmation hit test");
        send(key);
        if (expected >= 0)
        {
            check(g.page() && g.incoming == &Bulletin::replies[expected], "Personal PAX reply");
            click(0, 32);
        }
        check(!g.incoming && terminal.hit(g, 100, Pax::top + Pax::advance + 10) == 'V',
              "Return from sending a message");
    };
    post("ARMITAGE", 'N', -1);
    post("ARMITAGE", 'Y', -1);
    click(1, 'V');
    check(terminal.hit(g, 410, 361) == 'M' && terminal.hit(g, 55, 361) == 'X', "PAX paging");
    check(std::any_of(video.panels.words.begin(), video.panels.words.end(),
                      [](const auto &w) { return w.value == "BACK"; }), "PAX bulletin board back button");
    check(g.readMessages.count() == 1, "Browsing must leave messages unread");
    click(2, '1');
    check(g.bulletin(0).is_read && !g.bulletin(5).is_read, "First page read status");
    send(32);
    send('M');
    check(g.m[0x1630] == 5 && !g.bulletin(5).is_read, "Different message in same row");
    click(2, '1');
    check(Pax::active(g) && g.page(), "Bulletin board message");
    check(g.bulletin(5).is_read && g.readMessages.count() == 3, "Second page read status");
    send(32);
    auto &words = video.panels.words;
    auto code = std::find_if(words.begin(), words.end(), [](auto &w) { return w.value == "REGFELLOW"; });
    check(code != words.end(), "PAX message contains selectable link code");
    Notepad pad;
    pad.show();
    pad.pick(Notepad::wordAt(video.panels, code->left + 1, code->top + 1));
    pad.save(g);
    check(Drive(g.drive->directory).notebooks[0] == Notebook{Note{"REGFELLOW", ""}},
          "Persist picked word without punctuation");
    for (int i = 0; i < 8 && g.page(); i++)
        send(32);
    send('X');
    post("SEPPO", 'N', -1);
    post("Seppo", 'Y', 0);
    post("T0RAKKA", 'Y', 2);
    post("SEPPO", 'Y', 1);
    post("SEPPO", 'Y', -1);
    post("T0RAKKA", 'Y', -1);
    for (int i = 0; i < 4 && Pax::active(g); i++)
        send('X');
    check(!Pax::active(g) && Panels::active(g), "Return to room from PAX");
}

inline int test()
{
    // No access to the user's saves or art during the tests.
    const auto temp =
        fs::temp_directory_path() /
        ("neuromancer-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(temp), "Cannot create test directory");
    Drive drive(temp);
    testRooms(drive);
    testExits(drive);
    testCourt(drive);
    testFine(drive, 2006, 0);
    testFine(drive, 1706, 300);
    testFine(drive, 6, 2000);
    testEviction(drive, 6, 14, "your bill."); // Cheap Hotel
    testEviction(drive, 45, 44, "pass."); // Matrix Restaurant
    testAlleySave();
    testShop(drive);
    testComlink(drive);
    testEnding(drive);
    Game g(drive, "Molly");
    Controls controls;
    auto frames = [&](int count, int arrows = 0)
    {
        while (count--)
        {
            controls.sample(g, arrows);
            g.frame();
        }
    };
    auto until = [&](auto condition)
    {
        for (int i = 0; i < 300; i++)
        {
            if (condition())
                return i;
            frames(1);
        }
        throw std::runtime_error(fmt::format("Timeout at ${:04x}", g.pc));
    };
    auto key = [&](Byte code)
    {
        controls.queue.push_back(code);
        frames(7);
    };
    auto mainMenu = [&] { return g.menu() && g.m[0x6a] == 0; };
    int quick = until([&] { return g.page(); });
    check(g.room == 0 && g.side == 2 && g.m[0xc320] == 'M', "Opening state");
    check(Panels::statusValue(g) == "$6", "Opening credits");
    Game slow(drive, "Molly", -1, false);
    int baseline = 0;
    while (!slow.page() && baseline < 300)
    {
        slow.frame();
        ++baseline;
    }
    check(slow.page() && quick * 4 < baseline, "Opening speed");
    Video video;
    video.directory = temp;
    Bitmap target(vgaWidth, vgaHeight, format());
    for (int i = 0; i < vgaWidth; ++i)
        check(px(logicalAt(i)) <= i && i < px(logicalAt(i) + 1), "UI pixel mapping");
    for (int i = 0; i < vgaHeight; ++i)
        check(gameY(gameRowAt(i)) <= i && i < gameY(gameRowAt(i) + 1), "Game row mapping");
    Title title;
    title.render(target, drive);
    const auto &mask = title.footer.glyph(px(9), 'M').mask;
    check(!mask.empty() && std::all_of(mask.begin(), mask.end(), [](Byte v) { return v == 0 || v == 255; }),
          "Grid-fitted menu footer");
    QuitDialog dialog;
    dialog.show();
    check(dialog.open && dialog.hover == -1 && dialog.hit(120, 134) == 0 && dialog.hit(192, 134) == 1 &&
              dialog.hit(159, 132) == -1,
          "Quit controls");
    dialog.hover = 1;
    dialog.draw(target, title);
    check(*target.address<Pixel>(px(166), px(122)) == Title::gold, "Quit hover");
    dialog.cancel();
    check(!dialog.open, "Quit cancelled");
    check(Panels::hit(16, 190) == 0 && Panels::hit(29, 190) == -1, "Icon hit areas");

    check(title.hit(28, 90) == 0 && title.hit(28, 136) == 2 && title.hit(28, 159) == -1, "Title hit tests");
    NameDialog naming;
    naming.show();
    for (char c : std::string_view("123456789"))
        naming.edit(c);
    check(naming.value == "12345678" && naming.hit(182, 250) == 0 && naming.hit(350, 250) == 1,
          "Name length and button positions");
    naming.show();
    check(naming.value.empty(), "Fresh name prompt");
    naming.draw(target, title, "Case");
    title.slots = true;
    check(title.hit(28, 182) == 4, "Slot back button");
    {
        auto &music = title.music;
        check(music.mode == Music::Remix, "Default menu music");
        music.cycle();
        check(music.mode == Music::Classic, "Classic selection");
        ClassicMusic sid(drive);
        check(sid.sequence.size() == 9164, "Complete disk music sequence");
        audio::Mixer player(1);
        auto classic = player.play(ClassicMusic::render, &sid);
        std::vector<audio::Frame> samples(audio::sampleRate);
        sid.playing = true;
        player.render(samples);
        check(classic.active() && std::any_of(samples.begin(), samples.end(),
                                              [](audio::Frame f) { return std::abs(f.left) > .01f; }),
              "Classic playback");
        sid.tick = sid.sequence.size() - 1;
        player.render(samples);
        check(sid.tick == 49, "Classic loop");
        music.cycle();
        check(music.mode == Music::Off, "Music off selection");
        sid.playing = false;
        player.render(samples);
        check(sid.tick == 0 && samples.back().left == 0 && samples.back().right == 0, "Classic fade");
        music.cycle();
        check(music.mode == Music::Remix, "Music cycle");
        auto track = soundtrack();
        audio::Mixer mixer(2);
        auto voice = mixer.play(track, {.loop = true});
        std::vector<audio::Frame> buffer(track.frames().size() + audio::sampleRate);
        mixer.render(buffer);
        auto audible = [](audio::Frame f) { return std::abs(f.left) + std::abs(f.right) > .001f; };
        check(voice.active() && std::any_of(buffer.end() - audio::sampleRate, buffer.end(), audible),
              "Menu loop");
        voice.stop(.25f);
        mixer.render(std::span(buffer).first(audio::sampleRate));
        check(!voice.active() && !audible(buffer[audio::sampleRate - 1]), "Menu fade");
    }
    video.render(g, target);
    auto pixel = [&](int x, int y) { return *target.address<Pixel>(px(x), px(y)); };
    check(pixel(273, 223) == 0xffffce7b, "Highlighted Space prompt");
    auto hud = pixel(14, 190);
    auto path = temp / roomName(0);
    Video::exportRoom(g, path);
    Bitmap bg(path.string(), format());
    check(bg.width == vgaWidth && bg.height == sceneHeight, "Background export size");

    bg.clear(1, 0, 1, 1);
    check(bg.save(path.string()), "Test texture write");
    video.reload(0);
    video.render(g, target);
    check(pixel(0, 0) == 0xffff00ff && pixel(14, 190) == hud && pixel(132, 105) != 0xffff00ff,
          "Replacement layers");
    video.art.reset();
    video.render(g, target);
    check(pixel(0, 0) != 0xffff00ff, "Missing artwork fallback");
    for (int i = 0; i < 5; i++)
    {
        until([&] { return g.page(); });
        controls.fire = 3;
        frames(7);
    }
    until(mainMenu);
    testRoomKeys(g);
    testInventory(g);
    {
        Game bar = g;
        Controls talk;
        talk.queue.push_back('T');
        for (int tick = 0; tick < 200 && !bar.choice(); ++tick)
        {
            if (bar.page() && tick % 16 == 0)
                talk.fire = 3;
            talk.sample(bar);
            bar.frame();
        }
        check(bar.choice() && bar.replyCount() == 4, "Bartender selector");
        video.render(bar, target);
        auto &rows = video.panels.replies;
        for (int i = 0; i < bar.replyCount(); ++i)
        {
            Game branch = bar;
            branch.reply = video.panels.replyHit(100, rows[i].top + 5);
            check(branch.reply == i && !rows[i].lines[0].starts_with("Reply "), "Bartender reply");
            branch.confirmReply();
            for (int j = 0; j < 64 && !branch.page(); ++j)
                branch.frame();
            check(branch.page() && branch.m[0xc110] == bar.m[0xbcd9] + i, "Bartender response");
        }
    }
    check(Panels::hit(96, 214) == 7, "Disk button");
    auto [diskX, diskY] = Panels::pointer(7);
    g.px = diskX;
    g.py = diskY;
    controls.click();
    until([&] { return g.menu() && g.m[0x6a] == 1 && g.m[0x6d] == 0xd3; });
    key('S');
    until([&] { return g.menu() && g.m[0x6d] == 0xed; });
    key('1');
    until([&] { return !drive.saves[0].empty(); });
    until(mainMenu);
    check(g.side == 1, "Save side");
    testFineCollection(g);
    testPax(g);
    testDisk(g);
    frames(65, 8);
    check(g.m[0xc331] >= 112, "Walk right");
    check(floorY(0, g.m[0xf013]) >= 208 && floorY(0, g.m[0xf015]) == 234, "Chatsubo floor bounds");
    check(floorY(6, 36) == 226 && floorY(6, 56) == 240, "Cheap Hotel floor bounds");
    for (int frame = 0; frame < 16; frame++)
    {
        auto stance = video.people.stances[frame];
        target.clear(0, 0, 0, 1);
        People::paint(target, video.people.hero, frame, 256, 208 + stance.padding, false, sceneHeight,
                      stance.height);
        auto soles = target.address<Pixel>(0, 208);
        check(std::any_of(soles, soles + vgaWidth, [](Pixel c) { return c != 0xff000000; }),
              "Floating player pose");
    }
    check(g.m[0xc331] == g.m[0xf014] && !g.walking(), "Idle against east wall");
    for (int i = 0; i < 120 && g.room == 0; i++)
        frames(1, 2);
    check(g.room == 1 && g.side == 2, "Walk out of bar");
    Drive restored(temp);
    Game loaded(restored, "", 0);
    check(loaded.readMessages.count() == 6 && loaded.readMessages[0] && loaded.readMessages[5] &&
              loaded.readMessages[Bulletin::messages],
          "PAX history restored");
    check(Game(restored).readMessages.none(), "New game must start with fresh read status");
    check(fs::file_size(restored.file(0)) == slotSize, "Original slot format");
    for (int i = 0; i < 200 && !loaded.menu(); i++)
        loaded.frame();
    check(loaded.room == 0 && loaded.m[0xc331] == 60 && loaded.m[0xc320] == 'M', "Restore slot");
    Controls mouse;
    mouse.leave(loaded, Panels::exitHit(247, 232));
    for (int tick = 0; tick < 150 && loaded.room == 0; tick++)
    {
        mouse.sample(loaded);
        loaded.frame();
    }
    check(loaded.room == 1, "South exit route");
    Game later(drive);
    later.m[0xc330] = 40;
    for (int i = 0; i < 200 && !later.page(); i++)
        later.frame();
    check(later.page() && later.side == 3, "Disk 3 room");
    drive.load(4, 1, 0, later.m.data() + 0x7400, 0x8c00);
    check(later.m[0x7400] == 0x4c && later.m[0x7403] == 2, "Disk 4 overlay");
    fs::remove(path);
    std::ofstream(drive.historyFile(0), std::ios::binary) << std::string(41, '1');
    check(Drive(temp).history[0].count() == 41, "Legacy news history");
    std::ofstream(drive.historyFile(0), std::ios::binary) << "000000000000000100001";
    check(Drive(temp).history[0].to_ulong() == 33, "Legacy message-only history");
    fs::remove(drive.file(0));
    fs::remove(drive.historyFile(0));
    fs::remove(drive.notesFile(0));
    fs::remove(drive.file(2));
    fs::remove(drive.historyFile(2));
    fs::remove(drive.notesFile(2));
    fs::remove(temp);
    auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 200; i++)
    {
        loaded.frame();
        video.render(loaded, target);
    }
    double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 200;
    fmt::print(
        "Passed menu, audio, gameplay, storage, four disks, 56 room starts, 83 exits, final battle and "
        "epilogue. Opening {} vs {} "
        "ticks. CPU + render "
        "{:.2f} ms/frame.\n",
        quick, baseline, ms);
    return 0;
}
} // namespace neuro
