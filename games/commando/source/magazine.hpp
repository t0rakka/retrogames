#pragma once
#include "game.hpp"

// Remix schedules shots in simulation ticks. The tape still owns projectile
// movement, collisions, and the three available player projectile slots.
struct Magazine
{
    static constexpr int capacity=30, reloadTicks=50, interval=5;
    int rounds=capacity, reload=0, cooldown=0, pending=0, held=0;
    bool pressed=false, queued=false, automatic=false;
    bool burstStart=false, reloadStart=false, fired=false;

    void release()
    {
        pressed=queued=automatic=false;
        pending=held=0;
    }

    void tick(Game& g,Byte input,bool grenade,bool manual)
    {
        burstStart=reloadStart=fired=false;
        if(g.screen!=Game::Screen::Play || g.m[0x503])
        {
            *this={};
            g.tick(input,grenade,true);
            return;
        }

        bool down=!(input&16);
        // Trigger time continues while changing magazines. Only start the
        // automatic loop when the first projectile actually leaves the barrel.
        held=down?held+1:0;
        bool sustain=held>3*interval;
        if(cooldown)--cooldown;
        if(reload && !--reload)
        {
            rounds=capacity;
            pressed=sustain;
        }
        if(!reload && ((!rounds && !cooldown) || (manual && rounds<capacity)))
        {
            queued=automatic=false;
            pending=0;
            reload=reloadTicks;
            reloadStart=true;
        }
        if(reload)
        {
            g.tick(input|16,grenade,true);
            return;
        }

        if(down && !pressed)queued=true;
        pressed=down;
        if(!down)automatic=false;
        bool first=!pending && queued;
        bool request=rounds && !cooldown && (first || pending || sustain);
        if(request)
        {
            // Retire finished impact animations if all slots are occupied.
            // Remix already draws their debris independently.
            if(g.m[0x48e] && g.m[0x48f] && g.m[0x490])
                for(int i=0;i<3;++i)if(g.m[0x48e + i]==3)
                {
                    g.x=Byte(i);
                    g.f371d();
                    break;
                }
            // The fourth slot doubles as a grenade. Leave it available for
            // Space even with Z held, waiting a tick if all rounds are live.
            request=!g.m[0x48e] || !g.m[0x48f] || !g.m[0x490];
            if(request)g.m[0x4df]=0xff; // rearm f39e1 for a single projectile
        }
        g.tick(request?input&~16:input|16,grenade,true);
        // A scroll boundary may skip projectiles. Only f39e1 advances the
        // rearmed counter, once per free slot, so a launch leaves it in 0..3.
        if(!request || g.m[0x4df]>=4 || g.screen!=Game::Screen::Play || g.m[0x503])return;
        fired=true;
        if(first)
        {
            queued=false;
            pending=3;
            burstStart=true;
        }
        if(pending)--pending;
        else automatic=true;
        --rounds;
        cooldown=interval;
    }
};
