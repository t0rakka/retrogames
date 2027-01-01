#pragma once
#include "game.hpp"
#include <mango/audio/audio.hpp>
#include <atomic>
#include <cmath>

// The audio thread owns a private copy of the supplied tape's driver state.
// It runs one translated update per PAL frame, independently of display refresh.
struct Wavetable
{
    static constexpr int rate = mango::audio::sampleRate;
    static constexpr int size = 4096;
    static constexpr int oversample = 4;
    struct Voice
    {
        double phase = 0;
        float level = 0, step = 0, sustain = 0, attack = 0, decay = 0, release = 0;
        int control = 0, width = 0;
        bool rising = false;
    };
    Game driver;
    std::array<Voice,3> voices {};
    std::array<float,size> triangle, saw, pulse, noise;
    std::atomic<int> song {-1}, effect {-1};
    std::atomic<bool> paused {false}, muted {false};
    // $5519 bit 7 branches directly to the tape effect sequencer at $53a5.
    static constexpr int effectsOnly=3;
    int left = 0;
    float dc = 0, filtered = 0, volume = 0;

    explicit Wavetable(const Game& game) : driver(game)
    {
        unsigned seed = 59;
        for (int i = 0; i < size; ++i)
        {
            float t = float(i)/size;
            triangle[i] = 1 - 4*std::abs(t-0.5f);
            saw[i] = 2*t-1;
            pulse[i] = t < 0.5f ? 1 : -1;
            seed = seed*1664525u + 1013904223u;
            noise[i] = (seed >> 16)/32768.f - 1;
        }
        song = game.track;
    }

    void update()
    {
        int id = song.exchange(-1);
        if (id >= 0)
        {
            driver.a = Byte(id==effectsOnly ? 0 : id);
            driver.f5000();
            driver.f5006();
            if(id==effectsOnly)driver.m[0x5519]=0xc0;
            voices = {};
        }
        int cue = effect.exchange(-1);
        if (cue >= 0)
        {
            driver.a = Byte(cue);
            driver.f500f();
        }
        driver.f5012();
        const auto& m = driver.m;
        volume = (m[0xd418] & 15) / 15.f;
        constexpr int ms[] = {2,8,16,24,38,56,68,80,100,250,500,800,1000,3000,5000,8000};
        for (int i = 0; i < 3; ++i)
        {
            int p = 0xd400 + 7*i;
            auto& v = voices[i];
            v.step = float(driver.word(p)) * (985248.f/(16777216.f*rate*oversample));
            v.width = driver.word(p+2) & 4095;
            if (!(v.control & 1) && (m[p+4] & 1)) v.rising = true;
            v.control = m[p+4];
            v.sustain = (m[p+6] >> 4) / 15.f;
            v.attack = 1000.f / (rate * ms[m[p+5] >> 4]);
            v.decay = 1600.f / (rate * ms[m[p+5] & 15]);
            v.release = 1600.f / (rate * ms[m[p+6] & 15]);
        }
    }

    float sample()
    {
        if (!left) { update(); left = rate/50; }
        --left;
        for (auto& v : voices)
        {
            if (!(v.control & 1)) v.level *= 1-v.release;
            else if (v.rising)
            {
                v.level = std::min(1.f, v.level + v.attack);
                v.rising = v.level < 1;
            }
            else if (v.level > v.sustain) v.level -= (v.level-v.sustain)*v.decay;
        }
        float sum = 0;
        for (int j = 0; j < oversample; ++j)
        {
            bool wrapped[3] {};
            for (int i = 0; i < 3; ++i)
            {
                auto& v = voices[i];
                v.phase += v.step;
                if (v.phase >= 1) { v.phase -= 1; wrapped[i] = true; }
            }
            float mixed = 0;
            for (int i = 0; i < 3; ++i)
            {
                auto& v = voices[i];
                int mod = (i+2)%3;
                if ((v.control & 8) || ((v.control & 2) && wrapped[mod])) v.phase = 0;
                int index = int(v.phase * size);
                float wave = 0;
                if (v.control & 128) wave = noise[index];
                else if (v.control & 64)
                {
                    int pos = index < v.width ? index*2048/v.width :
                        2048 + (index-v.width)*2048/(size-v.width);
                    wave = pulse[pos];
                    if (v.control & 16) wave *= triangle[index];
                }
                else if (v.control & 32) wave = saw[index];
                else if (v.control & 16) wave = triangle[index];
                if ((v.control & 4) && voices[mod].phase >= 0.5) wave = -wave;
                mixed += wave*v.level;
            }
            filtered += 0.32f*(mixed-filtered);
            sum += filtered;
        }
        sum *= 0.18f * volume / oversample;
        dc += 0.003f*(sum-dc);
        return sum-dc;
    }

    static void render(void* context, std::span<mango::audio::Frame> frames) noexcept
    {
        auto& self = *static_cast<Wavetable*>(context);
        bool silent = self.muted.load();
        bool hold = self.paused.load();
        for (auto& frame : frames)
        {
            float s = hold ? 0 : self.sample();
            frame = silent ? mango::audio::Frame{} : mango::audio::Frame{s,s};
        }
    }
};

// Both transports keep time at zero gain. A finished one-shot still owns
// its slot in the arrangement until the next screen selects another song.
struct MusicMix
{
    mango::audio::Voice music, classicVoice, effectsVoice;
    bool streamed=false;
    static constexpr const char* tracks[]={"music/main.mp3","music/name.mp3","music/report.mp3"};

    mango::audio::Voice savedTheme;
    Game::Screen previous=Game::Screen::Title;
    bool resetAfterScores=false;

    // Keep the actual streaming voice so the decoder and its buffered PCM
    // resume at the same sample, even after a skipped mission report.
    void select(Game::Screen next,bool separateScores,auto start)
    {
        using Screen=Game::Screen;
        bool theme=next==Screen::Title || next==Screen::Play;
        bool wasTheme=previous==Screen::Title || previous==Screen::Play;
        if(next==Screen::Scores)resetAfterScores=previous!=Screen::Title;
        if(theme)
        {
            if(!wasTheme)
            {
                music.stop();
                if(resetAfterScores && next==Screen::Title)
                {
                    savedTheme.stop();
                    savedTheme={};
                }
                music=savedTheme;
                savedTheme={};
                resetAfterScores=false;
            }
            if(!music.active())music=start(tracks[0],true);
            music.pause(false);
        }
        else if(!(previous==Screen::Name && next==Screen::Scores && !separateScores))
        {
            if(wasTheme)
            {
                music.pause(true);
                savedTheme=music;
            }
            else music.stop();
            bool report=next==Screen::Report;
            music=start(report?tracks[2]:separateScores?"music/scores.mp3":tracks[1],!report);
        }
        streamed=music.active();
        previous=next;
    }

    // Park on the final report tick until the one-shot drains. The caller
    // also parks the replay cursor, keeping the next area's input aligned.
    bool holdReport(const Game& game,bool enhanced,bool fire) const
    {
        return enhanced && streamed && game.screen==Game::Screen::Report &&
               game.age==Game::reportTicks-1 && !(fire && game.released) && music.active();
    }

    void mode(bool enhanced,float fade)
    {
        bool useStream=enhanced && streamed;
        music.setVolume(useStream?.78f:0.f,fade);
        classicVoice.setVolume(useStream?0.f:1.f,fade);
        effectsVoice.setVolume(useStream?1.f:0.f,fade);
    }
};
