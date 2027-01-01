#pragma once
#include "game.hpp"

inline void bridgeFixture(Game& g)
{
    g.start();
    g.f3dd3();
    auto& m=g.m;
    std::fill_n(&m[0x45d],16,255);
    std::fill_n(&m[0x492],11,0);
    m[0x403]=80;
    m[0x402]=0;
    m[0x40d]=0;
    m[0x41d]=172;
    m[0x42d]=136;
    m[0x45d]=0x98;
}
