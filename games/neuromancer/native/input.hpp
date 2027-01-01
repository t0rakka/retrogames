#pragma once
#include "game.hpp"
#include <cctype>
#include <deque>
namespace neuro
{
struct Controls
{
    std::deque<Byte> queue;
    int delay = 0, fire = 0, hold = 0, release = 0;
    Byte code = 255;
    int exit = -1, from = -1, remaining = 0;
    int wasd = 0;
    static bool roomInput(const Game &g)
    {
        // Only the room action bar is open. Menus and text fields own their letters.
        return g.room >= 0 && !g.m[0xc347] && !g.m[0x6a] && g.indirect(0x6b) == 0xfecc &&
               g.m[0x51d5] == 1 && !g.page() && !g.choice() && !g.editingLine() && !g.editingMessage();
    }
    static bool netInput(const Game &g)
    {
        return g.cyberspace() && !g.m[0x6a] && (g.m[0x51d5] == 1 || g.combatProgram()) &&
               !g.flatlineStart && !g.page() && !g.choice() &&
               !g.editingLine() && !g.editingMessage();
    }
    static bool movementInput(const Game &g)
    {
        // The deck accepts flight directions only outside combat.
        return roomInput(g) || (netInput(g) && !g.inCombat());
    }
    void press(const Game &g, Byte key)
    {
        bool move = movementInput(g);
        if (move || netInput(g))
        {
            const char letter = char(std::toupper(key));
            // Same bit order as the arrows: up, down, left, right.
            auto direction = std::string_view("WSAD").find(letter);
            if (move && direction != std::string_view::npos)
            {
                wasd |= 1 << direction;
                return;
            }
            if (letter == 'F')
                key = 'D'; // Files
            else if (letter == 'Z')
                key = 'S'; // Skills
        }
        queue.push_back(key);
    }
    void pressSpace(const Game &g)
    {
        // Comlink checks the keyboard before entering its separate fire-button wait.
        if (g.databaseOpen() || g.editingLine() || g.editingMessage())
            press(g, 32);
        else
            fire = 3;
    }
    void click()
    {
        exit = -1;
        delay = 4;
    }
    void leave(const Game &g, int dir)
    {
        if (!g.hasExit(dir))
            return;
        exit = dir;
        from = g.room;
        remaining = 200;
    }
    // Walk into the rectangle using normal input. Room scripts retain
    // control of locks, dialogue, encounters and the actual transition.
    int route(const Game &g)
    {
        if (exit < 0)
            return 0;
        if (!remaining-- || g.room != from || g.m[0x6a] || g.page() || g.choice() || !g.hasExit(exit) ||
            !g.m[0x9c])
        {
            exit = -1;
            return 0;
        }
        int axis = exit & 1;
        int pos = g.m[0xc331 + axis], index = 0xf017 + 4 * exit + axis;
        int first = g.m[index], last = first + g.m[index + 2] - 1;
        if (pos < first)
            return axis ? 2 : 8;
        if (pos > last)
            return axis ? 1 : 4;
        constexpr int arrow[] = {1, 8, 2, 4};
        return arrow[exit];
    }
    void sample(Game &g, int arrows = 0, bool shift = false, bool space = false)
    {
        constexpr int walk[] = {79, 76, 75, 58};
        if (wasd && !movementInput(g))
            wasd = 0;
        arrows |= wasd;
        if (arrows || shift || space || !queue.empty() || fire)
            exit = -1;
        else
            arrows = route(g);
        Byte movement = 255;
        g.joy = 255;
        for (int i = 0; i < 4; i++)
            if (arrows & (1 << i))
            {
                if ((shift && !(wasd & (1 << i))) || g.choice() || g.m[0x6a] || !g.m[0x9c])
                    g.joy &= ~(1 << i);
                else
                    movement = walk[i];
            }
        // The original menu scans one target at a time. Let it see the
        // new pointer position before asserting the joystick button.
        if (delay && !--delay)
            fire = 3;
        if (fire || space)
            g.joy &= ~16;
        if (fire)
            --fire;
        if (release)
        {
            --release;
            g.key = 255;
            return;
        }
        if (!hold && !queue.empty())
        {
            hold = 3;
            code = queue.front();
            queue.pop_front();
            if (code >= Game::programKey && code < Game::pageKey + 4)
            {
                if (netInput(g) && g.inCombat())
                {
                    if (code >= Game::pageKey)
                        g.quickPage = code - Game::pageKey;
                    else if (code >= Game::skillKey ? g.combatSkill(code - Game::skillKey)
                                                    : g.combatSoftware(code - Game::programKey, g.fighting))
                        g.combatCommand = code;
                }
                hold = 0;
                g.key = 255;
                return;
            }
            // The original keyboard supplies uppercase commands, addresses and passwords.
            // Keep the typed case only for display names and free-form message text.
            if (code >= 'a' && code <= 'z' && !g.editingMessage() && !(g.editingLine() && g.newGameDialog()))
                code -= 'a' - 'A';
            // Keep the latest command until combat polls the action bar. Both
            // mouse clicks and shortcuts come through this queue.
            if (netInput(g) && g.inCombat() &&
                std::string_view("XISRDE").find(code) != std::string_view::npos)
            {
                g.combatCommand = code;
                hold = 0;
                g.key = 255;
                return;
            }
            if (code >= '1' && code <= '4' && g.loadingSlot() && g.drive->saves[code - '1'].empty())
            {
                hold = 0;
                g.key = 255;
                return;
            }
        }
        if (hold)
        {
            g.key = code;
            if (!--hold)
                release = 2;
        }
        else
            g.key = movement;
    }
};
} // namespace neuro
