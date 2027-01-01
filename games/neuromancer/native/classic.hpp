#pragma once
#include "game.hpp"
#include <mango/audio/audio.hpp>
#include <atomic>
#include <cmath>

namespace neuro
{
// Adapted from Commando's wavetable renderer. Run the disk sequencer once
// outside the audio thread, then synthesize its register writes on demand.
struct ClassicMusic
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

    using Registers = std::array<Byte, 25>;
    std::vector<Registers> sequence;
    std::atomic<bool> playing{false};
    size_t tick = 0;
    float gain = 0;
    std::array<Voice, 3> voices{};
    std::array<float, size> triangle, saw, pulse, noise;
    int left = 0;
    float dc = 0, filtered = 0, volume = 0;

    explicit ClassicMusic(const Drive &drive)
    {
        Cpu driver;
        auto &m = driver.m;
        drive.load(1, 32, 10, m.data() + 0x8400, 4096);
        auto call = [&](Word entry)
        {
            driver.pc = entry;
            driver.push(255);
            driver.push(255); // RTS to zero
            for (int budget = 10000; driver.pc; --budget)
            {
                if (!budget)
                    throw std::runtime_error("SID driver timed out");
                driver.step();
            }
        };
        m[0xe0] = 255; // full master gain
        driver.a = 1;
        call(0x85c2);
        do
        {
            if (sequence.size() >= 50 * 600)
                throw std::runtime_error("Missing SID end marker");
            call(0x8400);
            auto &regs = sequence.emplace_back();
            std::copy_n(m.begin() + 0xd400, regs.size(), regs.begin());
        } while (m[0x86ae] || m[0x86c7] || m[0x86e0]); // active channels
        unsigned seed = 59;
        for (int i = 0; i < size; ++i)
        {
            float t = float(i) / size;
            triangle[i] = 1 - 4 * std::abs(t - 0.5f);
            saw[i] = 2 * t - 1;
            pulse[i] = t < 0.5f ? 1 : -1;
            seed = seed * 1664525u + 1013904223u;
            noise[i] = (seed >> 16) / 32768.f - 1;
        }
    }
    void update()
    {
        const auto &m = sequence[tick];
        tick = (tick + 1) % sequence.size();
        auto word = [&](int p) { return m[p] | (m[p + 1] << 8); };
        volume = (m[24] & 15) / 15.f;
        constexpr int ms[] = {2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000};
        for (int i = 0; i < 3; ++i)
        {
            int p = 7 * i;
            auto &v = voices[i];
            v.step = float(word(p)) * (985248.f / (16777216.f * rate * oversample));
            v.width = word(p + 2) & 4095;
            if (!(v.control & 1) && (m[p + 4] & 1))
                v.rising = true;
            v.control = m[p + 4];
            v.sustain = (m[p + 6] >> 4) / 15.f;
            v.attack = 1000.f / (rate * ms[m[p + 5] >> 4]);
            v.decay = 1600.f / (rate * ms[m[p + 5] & 15]);
            v.release = 1600.f / (rate * ms[m[p + 6] & 15]);
        }
    }

    float sample()
    {
        if (!left)
        {
            update();
            left = rate / 50;
        }
        --left;
        for (auto &v : voices)
        {
            if (!(v.control & 1))
                v.level *= 1 - v.release;
            else if (v.rising)
            {
                v.level = std::min(1.f, v.level + v.attack);
                v.rising = v.level < 1;
            }
            else if (v.level > v.sustain)
                v.level -= (v.level - v.sustain) * v.decay;
        }
        float sum = 0;
        for (int j = 0; j < oversample; ++j)
        {
            bool wrapped[3]{};
            for (int i = 0; i < 3; ++i)
            {
                auto &v = voices[i];
                v.phase += v.step;
                if (v.phase >= 1)
                {
                    v.phase -= 1;
                    wrapped[i] = true;
                }
            }
            float mixed = 0;
            for (int i = 0; i < 3; ++i)
            {
                auto &v = voices[i];
                int mod = (i + 2) % 3;
                if ((v.control & 8) || ((v.control & 2) && wrapped[mod]))
                    v.phase = 0;
                int index = int(v.phase * size);
                float wave = 0;
                if (v.control & 128)
                    wave = noise[index];
                else if (v.control & 64)
                {
                    int pos = index < v.width ? index * 2048 / v.width
                                              : 2048 + (index - v.width) * 2048 / (size - v.width);
                    wave = pulse[pos];
                    if (v.control & 16)
                        wave *= triangle[index];
                }
                else if (v.control & 32)
                    wave = saw[index];
                else if (v.control & 16)
                    wave = triangle[index];
                if ((v.control & 4) && voices[mod].phase >= 0.5)
                    wave = -wave;
                mixed += wave * v.level;
            }
            filtered += 0.32f * (mixed - filtered);
            sum += filtered;
        }
        sum *= 0.18f * volume / oversample;
        dc += 0.003f * (sum - dc);
        return sum - dc;
    }

    static void render(void *context, std::span<mango::audio::Frame> frames) noexcept
    {
        auto &self = *static_cast<ClassicMusic *>(context);

        bool play = self.playing.load();
        for (auto &frame : frames)
        {
            if (!play && self.gain == 0)
            {
                frame = {};
                continue;
            }
            constexpr float step = 1.f / (rate * .25f);
            self.gain = std::clamp(self.gain + (play ? step : -step), 0.f, 1.f);
            float value = self.sample() * self.gain;
            frame = {value, value};
            if (self.gain == 0)
            {
                self.tick = 0;
                self.left = 0;
                self.voices = {};
                self.dc = self.filtered = 0;
            }
        }
    }
};
} // namespace neuro
