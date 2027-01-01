#pragma once
#include "game.hpp"
#include <mango/window/window.hpp>

struct Controls
{
    static constexpr unsigned fire=1, reload=2;
    unsigned held=0, tapped=0;
    bool waitSpace=false;

    void mouse(unsigned buttons)
    {
        // Keep short clicks that begin and end between two 50 Hz ticks.
        tapped|=buttons & ~held;
        held=buttons;
    }

    struct Input { Byte stick; bool throwing, reloading; };
    Input sample(auto down,Game::Screen screen=Game::Screen::Play)
    {
        using namespace mango;
        unsigned buttons=held|tapped;
        bool reloading=(tapped&reload)!=0;
        tapped=0;
        Byte stick=0x7f;
        if(down(KEYCODE_UP)    || down(KEYCODE_W)) stick&=~1;
        if(down(KEYCODE_DOWN)  || down(KEYCODE_S)) stick&=~2;
        if(down(KEYCODE_LEFT)  || down(KEYCODE_A)) stick&=~4;
        if(down(KEYCODE_RIGHT) || down(KEYCODE_D)) stick&=~8;
        // One Space press per menu action, even across END, scores and title.
        using Screen=Game::Screen;
        bool menu=screen==Screen::Title || screen==Screen::Name || screen==Screen::Scores;
        bool space=down(KEYCODE_SPACE);
        if(!space)waitSpace=false;
        bool select=menu && space && !waitSpace;
        if(select)waitSpace=true;
        if(select || down(KEYCODE_Z) || (buttons&fire)) stick&=~16;
        return {stick,space && !waitSpace,reloading};
    }
};
