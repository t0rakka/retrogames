#pragma once
#include "input.hpp"
#include "panels.hpp"

namespace neuro
{
struct Notepad
{
    enum Action { Pick, Back, Store, Prev, Next, Close, Remove, Edit, Paste };
    struct Button
    {
        int x, y, w, h;
        Action action;
        int index;
    };
    static constexpr int pageSize = 6;
    bool open = false, picking = false, confirm = false;
    int page = 0, editing = -1, mx = -1, my = -1;
    std::string draft, warning;
    std::vector<Button> buttons;

    // Reserve a small shortcut beside the terminal title or link prompt.
    static std::pair<int, int> shortcut(const Game &g)
    {
        if (Pax::active(g))
            return {392, 24};
        if (Panels::databaseOpen(g))
            return {263, 23};
        if (Panels::comlinkOpen(g) && g.editingLine())
            return {404, 260};
        return {-100, -100};
    }
    bool onShortcut(const Game &g) const
    {
        auto [x, y] = shortcut(g);
        return x >= 0 && over(x, y, 85, 24);
    }
    void hint(const Game &g, const Panels::Surface &dst, Typeface &font) const
    {
        auto [x, y] = shortcut(g);
        if (x >= 0)
        {
            Pax::rect(dst, x, y, 85, 24, onShortcut(g) ? 0xff59472e : 0xff254749);
            font.draw(dst, x + 8, y + 17, 14, "Tab  Notes", Pax::brass);
        }
    }
    void show()
    {
        *this = {};
        open = true;
    }
    void input(char ch)
    {
        warning.clear();
        confirm = false;
        if (ch == '\b')
        {
            if (!draft.empty())
                draft.pop_back();
            return;
        }
        auto space = draft.find(' ');
        if (ch == ' ')
        {
            if (!draft.empty() && space == draft.npos)
                draft += ' ';
        }
        else if (draft.size() - (space == draft.npos ? 0 : space + 1) < 24)
            draft += ch;
    }
    void pick(std::string_view word)
    {
        if (word.empty())
            return;
        warning.clear();
        auto space = draft.find(' ');
        if (word.size() > 24 || (space != draft.npos && space + 1 < draft.size()))
        {
            warning = "Use one or two words";
            return;
        }
        input(' ');
        draft += word;
    }
    void save(Game &g, bool remove = false)
    {
        if (!remove && draft.empty())
        {
            warning = "Type or pick a word first";
            return;
        }
        auto &notes = g.notes;
        if (remove)
            notes.erase(notes.begin() + editing);
        else
        {
            auto space = draft.find(' ');
            Note note{draft.substr(0, space), space == draft.npos ? "" : draft.substr(space + 1)};
            if (editing >= 0)
                notes[editing] = note;
            else
                notes.insert(notes.begin(), note);
        }
        if (g.activeSlot >= 0 && !g.drive->saveNotes(g.activeSlot, notes))
            warning = "Notes saved in memory only";
        else
            warning.clear();
        if (editing < 0)
            page = 0;
        page = std::min(page, std::max(0, int(notes.size()) - 1) / pageSize);
        draft.clear();
        editing = -1;
        picking = confirm = false;
        buttons.clear();
    }
    bool over(int x, int y, int w, int h) const
    {
        return mx >= x && mx < x + w && my >= y && my < y + h;
    }
    static std::string wordAt(const Panels &panel, int x, int y)
    {
        for (auto it = panel.words.rbegin(); it != panel.words.rend(); ++it)
            if (it->contains(x, y))
                return it->value;
        return {};
    }
    // Keep the bottom rows of skill results and other list panels selectable.
    static constexpr int barHeight = 50;
    static int pickerTop(const Game &g) { return Panels::listOpen(g) ? 0 : vgaHeight - barHeight; }
    bool overPicker(const Game &g) const
    {
        int y = pickerTop(g);
        return my >= y && my < y + barHeight;
    }
    void click(Game &g, Controls &controls, const Panels &panel)
    {
        for (auto b : buttons)
        {
            if (!over(b.x, b.y, b.w, b.h))
                continue;
            bool deleting = confirm;
            confirm = false;
            warning.clear();
            switch (b.action)
            {
            case Close: open = false; break;
            case Pick: picking = true; break;
            case Back: picking = false; break;
            case Store: save(g); break;
            case Remove:
                if (deleting)
                    save(g, true);
                else
                    confirm = true;
                break;
            case Prev: --page; break;
            case Next: ++page; break;
            case Edit:
            {
                editing = b.index;
                const auto &note = g.notes.at(editing);
                draft = note[0] + (note[1].empty() ? "" : " " + note[1]);
                break;
            }
            case Paste:
            {
                const auto &value = g.notes.at(b.index / 2)[b.index % 2];
                if (!Pax::typing(g))
                    break;
                if (g.editingLine() && g.m[0x53] + controls.queue.size() + value.size() > g.m[0x57a0])
                {
                    warning = "Too long for this field";
                    return;
                }
                for (char c : value)
                    controls.press(g, Byte(c));
                open = false;
                break;
            }

            }
            buttons.clear();
            return;
        }
        if (picking && !overPicker(g))
            pick(wordAt(panel, mx, my));
    }

    void draw(const Game &g, const Panels &panel, const Panels::Surface &dst, Typeface &font, Typeface &serif)
    {
        buttons.clear();
        auto label = [&](int x, int y, int width, std::string_view s, uint32_t color)
        {
            int size = 16;
            while (size > 10 && font.measure(size, s) > width)
                --size;
            font.draw(dst, x, y, size, s, color);
        };
        auto button = [&](int x, int y, int w, std::string_view s, Action action, int index = 0)
        {
            bool hot = over(x, y, w, 26);
            buttons.push_back({x, y, w, 26, action, index});
            Pax::rect(dst, x, y, w, 26, hot ? 0xff59472e : 0xff20403f);
            label(x + 8, y + 19, w - 16, s, hot ? Pax::paper : Pax::brass);
        };
        if (picking)
        {
            int y = pickerTop(g);
            if (!overPicker(g))
                for (const auto &w : panel.words)
                    if (w.left >= 0 && w.right <= dst.width && w.top >= 0 && w.contains(mx, my))
                        Pax::rect(dst, w.left, std::min(dst.height - 2, w.bottom), w.right - w.left, 2, Pax::brass);
            Pax::rect(dst, 0, y, dst.width, barHeight, Pax::ink);
            Pax::rect(dst, 0, y ? y : barHeight - 1, dst.width, 1, Pax::brass);
            label(15, y + 21, 310, warning.empty() ? "Click one or two words" : warning, Pax::mint);
            label(15, y + 42, 310, draft, Pax::paper);
            button(335, y + 12, 74, "Back", Back);
            button(418, y + 12, 78, "Save", Store);
            return;
        }
        Pax::rect(dst, 8, 8, 496, 368, 0xff58877b);
        Pax::rect(dst, 9, 9, 494, 366, Pax::ink);
        Pax::rect(dst, 13, 13, 486, 43, 0xff193639);
        serif.draw(dst, 25, 43, 26, "Notepad", Pax::brass);
        auto slot = g.activeSlot < 0 ? "New game" : "Slot " + std::to_string(g.activeSlot + 1);
        font.draw(dst, 159, 41, 15, slot + "   /   Paused", Pax::mint);
        button(386, 21, 100, "Tab  Close", Close);
        bool paste = Pax::typing(g);
        label(25, 80, 454, paste ? "Click a word to insert it into the current prompt." :
                                   "Type a word or pair, or pick words from the screen.", Pax::mint);
        Pax::rect(dst, 24, 92, 306, 30, 0xff142e2e);
        auto field = draft;
        while (font.measure(16, field) > 273)
            field.erase(0, 1);
        int pen = font.draw(dst, 33, 113, 16, field, Pax::paper);
        Pax::rect(dst, pen + 1, 99, 2, 17, Pax::brass);
        button(337, 94, 89, "Pick words", Pick);
        button(432, 94, 55, "Save", Store);
        if (editing >= 0)
            button(350, 128, 137, confirm ? "Confirm delete" : "Delete note", Remove);
        label(25, 147, 315, !warning.empty() ? warning : editing >= 0 ? "Editing note" :
              g.activeSlot < 0 ? "Saved with your next game save" : "Notes saved with this slot", Pax::mint);
        int count = int(g.notes.size());
        for (int i = page * pageSize; i < std::min(count, (page + 1) * pageSize); ++i)
        {
            int y = 162 + (i % pageSize) * 29;
            for (int j = 0; j < 2; ++j)
            {
                auto &word = g.notes[i][j];
                if (!word.empty())
                    button(24 + j * 197, y, 193, word, paste ? Paste : Edit, paste ? 2 * i + j : i);
            }
            button(421, y, 66, "Edit", Edit, i);
        }
        if (!count)
            label(25, 207, 450, "Right-click a word in a message to start a note.", Pax::paper);
        if (page)
            button(24, 341, 98, "Previous", Prev);
        if ((page + 1) * pageSize < count)
            button(390, 341, 97, "Next", Next);
        auto pageText = fmt::format("Page {} / {}", page + 1, std::max(1, (count + pageSize - 1) / pageSize));
        font.draw(dst, 256 - font.measure(15, pageText) / 2, 360, 15, pageText, Pax::mint);
    }
};
} // namespace neuro
