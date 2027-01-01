#pragma once
#include "video.hpp"
#include "classic.hpp"
#include <mango/audio/audio.hpp>
#include "type.hpp"
#include <optional>

namespace neuro
{
namespace audio = mango::audio;
inline audio::Sample soundtrack()
{
    audio::Sample track((fs::path(GAME_ROOT) / "data/menu.mp3").string());
    auto frames = track.frames();
    std::vector<audio::Frame> pcm(frames.begin(), frames.end());
    // Ease both sides of the loop to silence to prevent clicks.
    for (size_t i = 0; i < pcm.size(); ++i)
    {
        float gain = std::min({1.f, float(i) / 720, float(pcm.size() - 1 - i) / 7200});
        pcm[i].left *= gain;
        pcm[i].right *= gain;
    }
    return audio::Sample(std::move(pcm));
}

struct Music
{
    enum Mode
    {
        Remix,
        Classic,
        Off,
        Unavailable
    };
    Mode mode = Remix;
    std::optional<ClassicMusic> classic;
    std::optional<audio::Sample> track;
    audio::Device device{4}; // close callbacks before releasing classic
    audio::Voice voice;
    bool opened = false;

    void cycle()
    {
        if (mode != Unavailable)
            mode = Mode((mode + 1) % 3);
    }
    void play(bool visible, const Drive &drive)
    {
        voice.stop(.25f);
        if (classic)
            classic->playing = visible && mode == Classic;
        if (!visible || mode == Off || mode == Unavailable)
            return;
        try
        {
            if (!opened && !(opened = device.open()))
            {
                mode = Unavailable;
                return;
            }
            if (mode == Classic)
            {
                if (!classic)
                {
                    classic.emplace(drive);
                    classic->playing = true;
                    if (!device.play(ClassicMusic::render, &*classic).active())
                    {
                        classic.reset();
                        throw std::runtime_error("No SID mixer channel");
                    }
                }
                return;
            }
            if (!track)
                track.emplace(soundtrack());
            voice = device.play(*track, {.volume = .65f, .loop = true, .fadeIn = .25f});
        }
        catch (const std::exception &e)
        {
            fmt::print("Music unavailable: {}\n", e.what());
            mode = Off;
        }
    }
};

struct Title
{
    bool visible = true, started = false, slots = false;
    int row = 0;
    Music music;
    Bitmap art{(fs::path(GAME_ROOT) / "data/title.jpg").string(), format()};
    Typeface serif{"LiberationSerif-Regular.ttf"}, sans{"LiberationSans-Regular.ttf"};
    Typeface footer{"LiberationSans-Regular.ttf", Typeface::Hinting::GridFit};
    static constexpr Pixel gold = 0xfff1c280, paper = 0xfff3eed9, mist = 0xffa4bbb5;
    static constexpr Pixel shortcut = 0xffffd859;
    static constexpr int footerTop = 211, footerHeight = vgaHeight - px(footerTop);
    std::optional<Bitmap> footerCache;
    static void footerLabels(int state, auto draw)
    {
        draw(px(14), "Arrows / Enter", mist);
        if (state == Music::Unavailable)
            draw(px(113), "Audio off", mist);
        else
        {
            int next = draw(px(113), "M", shortcut);
            draw(next, std::array{"usic Remix", "usic Classic", "usic Off"}[state], mist);
        }
        int next = draw(px(242), "Esc", shortcut);
        draw(next, " to quit", mist);
    }
    Title()
    {
        if (art.width != vgaWidth || art.height != vgaHeight)
            throw std::runtime_error("Unexpected title artwork size");
        for (int y = 0; y < vgaHeight; y++)
            for (int x = 0; x < px(200); x++)
            {
                auto &pixel = *art.address<Pixel>(x, y);
                pixel = Typeface::mix(pixel, 0xff040f10,
                                      (px(200) - x) * std::clamp(y - 48, 0, 64) * 100 / (px(200) * 64));
            }
    }
    static void rule(const Surface &dst, int x, int y, int w)
    {
        w = px(x + w) - px(x);
        auto *line = dst.address<Pixel>(px(x), px(y));
        for (int i = 0; i < w; i++)
            line[i] = Typeface::mix(line[i], gold, 165 * (w - i) / w);
    }
    int rows() const { return slots ? 5 : 3 + started; }
    int hit(int x, int y) const
    {
        int i = (y - 80) / 23;
        return x >= 12 && x < 127 && y >= 80 && i < rows() ? i : -1;
    }
    void render(const Surface &dst, const Drive &drive)
    {
        dst.blit(0, 0, art);
        for (int i = 0; i < rows(); ++i)
        {
            std::string label;
            bool empty = false;
            if (slots && i < 4)
            {
                empty = drive.saves[i].empty();
                label = std::to_string(i + 1) + "   " + drive.slotName(i);
            }
            else if (slots)
                label = "Back";
            else
                label = std::array{"Resume", "New Game", "Load Game", "Quit"}[i + !started];
            int y = 80 + i * 23;
            if (row == i)
            {
                for (int j = -3; j <= 3; j++)
                {
                    int r = 3 - std::abs(j);
                    Panels::block(dst, 19 - r, y + 11 + j, 2 * r + 1, 1, gold);
                }
                rule(dst, 30, y + 20, 82);
            }
            serif.drawUI(dst, 30, y + 15, 14, label, empty ? 0xff9a9e97 : row == i ? gold : paper);
        }
        int state = music.mode;
        if (footerCache)
            dst.blit(0, px(footerTop),
                     Surface(*footerCache, 0, state * footerHeight, vgaWidth, footerHeight));
        else
        {
            Panels::block(dst, 0, footerTop, 320, 240 - footerTop, 0xff0a1314);
            footerLabels(state, [&](int x, const char *label, Pixel color)
                         { return footer.draw(dst, x, px(footerTop + 18), px(9), label, color); });
        }
    }
};
struct NameDialog
{
    bool open = false;
    int hover = -1;
    double blink = 0;
    std::string value;

    void show()
    {
        open = true;
        hover = -1;
        blink = 0;
        value.clear();
    }
    void edit(char key)
    {
        if (key == '\b')
        {
            if (!value.empty())
                value.pop_back();
        }
        else if (value.size() < 8 && (key != ' ' || !value.empty()))
            value += key;
        blink = 0;
    }
    static int hit(int x, int y)
    {
        if (y < 238 || y >= 270)
            return -1;
        if (x >= 106 && x < 272)
            return 0;
        if (x >= 284 && x < 406)
            return 1;
        return -1;
    }
    void draw(const Surface &dst, Title &title, std::string_view fallback)
    {
        dst.blit(0, 0, title.art);
        Pax::rect(dst, 84, 98, 344, 194, 0xffb39662);
        Pax::rect(dst, 85, 99, 342, 192, 0xff111e1e);
        title.serif.draw(dst, 106, 137, 26, "New Game", Title::gold);
        title.sans.caretVisible = blink < .5;
        Panels::nameField(dst, title.sans, 106, 188, value, fallback);
        auto button = [&](int x, int width, int index, std::string_view shortcut, std::string_view label)
        {
            Pax::rect(dst, x, 238, width, 32, hover == index ? 0xff59472e : 0xff254749);
            int left = x + (width - title.sans.measure(16, shortcut) - title.sans.measure(16, label)) / 2;
            int next = title.sans.draw(dst, left, 260, 16, shortcut, Title::shortcut);
            title.sans.draw(dst, next, 260, 16, label, Title::paper);
        };
        button(106, 166, 0, "Enter  ", "Start Game");
        button(284, 122, 1, "Esc  ", "Back");
    }
};

struct QuitDialog
{
    bool open = false;
    int hover = -1;
    void show()
    {
        hover = -1;
        open = true;
    }
    void cancel()
    {
        open = false;
        hover = -1;
    }
    static int hit(int x, int y)
    {
        if (y < 122 || y >= 147)
            return -1;
        if (x >= 92 && x < 154)
            return 0;
        if (x >= 166 && x < 228)
            return 1;
        return -1;
    }
    void draw(const Surface &dst, Title &title)
    {
        for (int y = 0; y < vgaHeight; y++)
        {
            auto row = dst.address<Pixel>(0, y);
            for (int x = 0; x < vgaWidth; x++)
                row[x] = Typeface::mix(row[x], 0xff030809, 153);
        }
        Panels::block(dst, 65, 84, 190, 75, 0xff030808);
        Panels::block(dst, 65, 82, 190, 75, 0xffb39662);
        Panels::block(dst, 66, 83, 188, 73, 0xff111e1e);
        title.serif.drawUI(dst, 110, 109, 16, "Want to quit?", Title::paper);
        for (int i = 0; i < 2; ++i)
        {
            int x = 92 + 74 * i;
            Panels::block(dst, x, 122, 62, 25, hover == i ? Title::gold : 0xff536765);
            Panels::block(dst, x + 1, 123, 60, 23, hover == i ? 0xff49432e : 0xff223131);
            std::string_view label = i ? "No" : "Yes";
            int left = px(x + 31) - title.sans.measure(18, label) / 2;
            int next = title.sans.draw(dst, left, px(138), 18, label.substr(0, 1), Title::shortcut);
            title.sans.draw(dst, next, px(138), 18, label.substr(1), Title::paper);
        }
    }
};
} // namespace neuro
