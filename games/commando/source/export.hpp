#pragma once
#include "wavetable.hpp"

// Convert one supplied track through its first wrap or end marker.
// Use the same audio path as live playback, without gameplay effects.
inline void exportWave(const std::filesystem::path& path,int track=0)
{
    if (std::filesystem::exists(path))
        throw std::runtime_error(path.string()+" already exists");
    Game source;
    source.load();
    Wavetable player(source);
    player.song=track;
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    auto put16 = [&](uint16_t value) {
        out.put(char(value & 255));
        out.put(char(value >> 8));
    };
    auto put32 = [&](uint32_t value) {
        put16(uint16_t(value));
        put16(uint16_t(value >> 16));
    };
    out.write("RIFF",4);
    put32(0);
    out.write("WAVEfmt ",8);
    put32(16);
    put16(1);
    put16(1);
    put32(player.rate);
    put32(2*player.rate);
    put16(2);
    put16(16);
    out.write("data",4);
    put32(0);
    uint32_t bytes = 0;
    int position = 0;
    std::array<mango::audio::Frame, Wavetable::rate/50> frame;
    for (int tick = 0; tick < 50*600; ++tick)
    {
        Wavetable::render(&player, frame);
        int next = player.driver.m[0x54ec];
        if (next < position || (player.driver.m[0x5519]&0x80)) break;
        position = next;
        for (auto sample : frame)
        {
            float v = std::clamp(sample.left, -1.f, 1.f);
            put16(uint16_t(std::lround(v * 32767)));
            bytes += 2;
        }
    }
    out.seekp(4);
    put32(bytes+36);
    out.seekp(40);
    put32(bytes);
    out.close();
}
