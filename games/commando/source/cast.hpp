#pragma once
#include "jungle.hpp"

struct Cast : Jungle
{
    using Jungle::Jungle;
    enum Role { Scout, Guard, Bruiser, Punk, Prisoner };
    enum Pose { Run, Ready, Windup, Pitch, Release, Follow, Flinch, Stagger, Tumble, Down, Surrender, Bound };

    void heroShadow(int x,int ground,int cell,bool flip,int altitude=0)
    {
        auto mask=Textures::crop(art.heroShadows,cell*96,flip?24:0,96,24);
        stamp(mask,x-38+altitude/5,ground-4,96,24,false,101-std::min(55,altitude/2),0x241527);
    }

    void fighter(int x,int y,int dir,int step,Role role,Pose pose=Run)
    {
        int facing=dir>4?8-dir:dir;
        int cell=pose==Run ? facing*3+step+1 : 14+int(pose);
        if(facing<=1 && pose>=Windup && pose<=Follow)cell+=10;
        int ground=y+18;
        if(role==Scout)
        {
            if(pose==Down)
            {
                auto prone=Textures::crop(art.troops,cell*64,0,64,64);
                stamp(prone,x-29,ground-51,64,64,dir>4,101,0x241527);
            }
            else heroShadow(x,ground,cell,dir>4);
        }
        else
        {
            oval(x+2,ground,17,4,0x231e21,88);
            oval(x,ground,12,2,0x201c1a,92);
        }
        auto tile=Textures::crop(art.troops,64*cell,64*role,64,64);
        stamp(tile,x-32,ground-54,64,64,dir>4);
    }
};
