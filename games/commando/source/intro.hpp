#pragma once
#include "remix.hpp"
#include <cmath>

namespace intro
{
    using Color=Remix::Color;

    inline void copper(Remix& r,unsigned tick)
    {
        r.box(0,0,640,384,0x06051a);
        for(int i=0;i<165;++i)
        {
            unsigned seed=r.hash(i,53);
            int x=(seed%640+640-(tick*(1+i%3)/2)%640)%640;
            int y=(seed>>12)%384;
            r.box(x,y,1+i%3,1,0xcbdeff,112+int(96*std::sin(.055*tick+i)));
        }
        constexpr Color hues[]={0x5027db,0xd0229c,0x1265eb,0x0396b7};
        for(int i=0;i<4;++i)
        {
            for(int j=3;j>=0;--j)
            {
                double phase=.024*tick+1.57*i-.09*j;
                int y=176+int(147*std::sin(phase))+j*6;
                int h=j?5:19;
                Color base=r.mix(hues[i],0x090625,j*54);
                r.box(0,y-1,640,h+3,0x030314);
                for(int k=0;k<h;++k)
                {
                    int d=std::abs(k-h/3);
                    Color c=r.mix(base,0x08031e,d*260/h);
                    if(d<3)c=r.mix(c,0xeaffff,(3-d)*(j?24:72));
                    r.box(0,y+k,640,1,c);
                }
            }
        }
    }

    inline void logo(Remix& r,unsigned tick)
    {
        r.stamp(r.art.chrome,0,63,640,100);
        // Little four-point glints travel around the polished top edges.
        constexpr int edges[][2]={{96,68},{220,68},{364,68},{501,68},{582,68}};
        for(int i=0;i<5;++i)
        {
            int t=int((tick+43*i)%215);
            if(t>=32)continue;
            auto [x,y]=edges[i];
            int radius=16-std::abs(16-t);
            for(int j=1;j<=radius;++j)
            {
                int a=(radius-j)*15;
                r.box(x-j,y,2*j+1,1,0xffffff,a);
                r.box(x,y-j,1,2*j+1,0xffffff,a);
            }
            r.box(x-1,y-1,3,3,0xffffff,radius*16);
        }
        r.box(167,169,306,25,0x06051a,230);
        r.center(87,"2 0 2 6   R E M I X",0x91faff);
    }

    constexpr std::string_view message=
        "WELCOME TO COMMANDO 2026 REMIX!   ...   GREETINGS TO THE 8 BIT CREW!   ...   "
        "ONE SOLDIER ... FIVE GRENADES ... AND A VERY LONG WALK HOME!   ...   "
        "PRESS TAB IN GAME TO TRAVEL BACK TO 1985   ...   ";
    constexpr unsigned scrollTicks=unsigned(message.size())*12; // 24 pixels per letter at 2 pixels per tick

    inline void scroll(Remix& r,unsigned tick)
    {
        tick%=scrollTicks;
        constexpr std::string_view symbols="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.!";
        r.box(0,211,640,97,0x050319,193);
        int offset=int((tick*2+message.size()*24-36)%(message.size()*24));
        for(int x=0;x<640;++x)
        {
            int column=(offset+x)%24;
            if(column>=20)continue;
            auto ch=symbols.find(message[((offset+x)/24)%message.size()]);
            if(ch==symbols.npos)continue;
            int y=243+int(21*std::sin(x*.016+tick*(23*6.283185307179586/scrollTicks)));
            auto slice=Textures::crop(r.art.scrollFont,int(ch)*20+column,0,1,28);
            r.stamp(slice,x,y+3,1,28,false,256,0x571039);
            r.stamp(slice,x,y+1,1,28,false,256,0xb04625);
            r.stamp(slice,x,y,1,28);
        }
    }

    inline void draw(Remix& r,unsigned tick,bool waiting=false)
    {
        r.clearBatch();
        r.limit=Remix::height;
        r.feet=r.scenery=0;
        r.below=false;
        copper(r,tick);
        logo(r,tick);
        scroll(r,tick);
        r.box(210,333,220,26,0x06051a,229);
        r.center(169,waiting?"LOADING...":"PRESS SPACE",r.mix(0x76adff,0xffffff,128+int(127*std::cos(.075*tick))));
    }
}
