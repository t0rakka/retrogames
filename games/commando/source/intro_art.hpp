#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace introArt
{
    // Negative distances are inside the letter. Round the corners of each
    // stroke before shearing the whole word into a forward lean.
    inline float outline(char ch,float x,float y)
    {
        auto box=[&](float cx,float cy,float w,float h,float radius) {
            float u=std::abs(x-cx)-w+radius,v=std::abs(y-cy)-h+radius;
            return std::min(0.f,std::max(u,v))+std::hypot(std::max(u,0.f),std::max(v,0.f))-radius;
        };
        float bounds=box(0,0,33,40,3);
        if(ch=='M' || ch=='N')
        {
            float stems=14-std::abs(x);
            float diagonal=ch=='M' ? std::max(std::abs(std::abs(x)+.45f*y-9)-10,y-19)
                                   : std::abs(x-.64f*y)-11;
            return std::max(bounds,std::min(stems,diagonal));
        }
        if(ch=='A')
        {
            float cut=std::min(box(0,-12,12,10,5),box(0,30,12,15,3));
            return std::max(box(0,0,33,40,std::clamp(21-y,2.f,24.f)),-cut);
        }
        float outside=box(0,0,33,40,ch=='D'?std::clamp(x+28,3.f,23.f):23.f);
        float inside=box(0,0,12,21,ch=='D'?std::clamp(x+9,1.f,9.f):10.f);
        if(ch=='C')inside=std::min(inside,box(20,0,20,11,2));
        return std::max(outside,-inside);
    }

    inline uint32_t blend(uint32_t a,uint32_t b,float f)
    {
        int t=int(std::clamp(f,0.f,1.f)*256);
        auto channel=[&](uint32_t m){return (((a&m)*(256-t)+(b&m)*t)>>8)&m;};
        return channel(0xff00ff)|channel(0xff00);
    }

    inline uint32_t metal(int x,int y)
    {
        // A curved horizon separates the sky reflection from the hot lower rim.
        float h=y-4*std::cos(.019f*x);
        if(h<-27)return blend(0xffffff,0x68ecff,(h+40)/13);
        if(h<-4)return blend(0x68ecff,0x4535c4,(h+27)/23);
        if(h<2)return blend(0x4535c4,0x150947,(h+4)/6);
        if(h<9)return blend(0xfffceb,0xffbd42,(h-2)/7);
        if(h<30)return blend(0xffbd42,0xd71657,(h-9)/21);
        return blend(0xd71657,0xffa4ef,(h-30)/10);
    }

    inline uint32_t logo(int x,int y)
    {
        constexpr char word[]="COMMANDO";
        y-=45;
        float u=x-320+.27f*y;
        int i=std::clamp(int((u+284)/71),0,7);
        u-=71*(i-3.5f);
        auto distance=[&](float dx,float dy){return outline(word[i],u+dx+.27f*dy,y+dy);};
        float d=distance(0,0);
        if(d>3)
        {
            float side=std::min(distance(0,-5),distance(0,-9));
            if(side>3)return 0;
            if(side>1)return 0xff090621;
            return 0xff000000|blend(0x352076,0xa345bc,.5f+.5f*std::sin(.23f*x));
        }
        uint32_t c=metal(x,y);
        float slope=distance(1,1)-distance(-1,-1);
        c=blend(c,slope<0?0xffffff:0x100952,(d+4)*.24f*std::abs(slope)*.47f);
        c=blend(c,0xd8fdff,1-std::abs(d+.6f));
        return 0xff000000|blend(c,0x100a33,d+.5f);
    }

    inline uint32_t gold(int y)
    {
        if(y<12)return blend(0xfffce4,0xffa31b,(y-4)/8.f);
        if(y<16)return blend(0xffa31b,0xf96821,(y-12)/4.f);
        return blend(0xffffb9,0xffa12e,(y-16)/10.f);
    }
}
