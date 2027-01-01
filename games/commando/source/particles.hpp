#pragma once
#include "units.hpp"

struct Particles : Units
{
    using Units::Units;
    enum Kind { Flame, Vapor, Brass, Leaf, Chip, Spoon };
    static constexpr int brassLanding=19;
    // Positions are world pixels. Velocity is in quarter pixels per PAL tick.
    struct Particle { Kind kind; int x,y,dx,dy,age,life; unsigned seed; bool under; };
    std::array<Particle,128> particles{};
    unsigned cursor=0;
    void emit(Kind kind,int x,int y,int dx,int dy,int life,bool under)
    {
        unsigned n=cursor++;
        particles[n%particles.size()]={kind,x,y,dx,dy,0,life,hash(frame,n),under};
    }

    struct Offset { int x,y; };
    std::array<Offset,3> tracer{};
    static Offset barrelTip(int x,int y,int dir)
    {
        if(dir<0)return {x,y};
        // Barrel tips relative to the centre of the eight Scout poses.
        constexpr int tipX[]={12,26,27,14,1,-15,-28,-27};
        constexpr int tipY[]={-29,-29,-10,5,5,5,-10,-29};
        return {x+tipX[dir],y+tipY[dir]};
    }

    Offset muzzle(int x,int y,int dir,bool under)
    {
        if(dir<0)return {x,y};
        auto [u,v]=barrelTip(x,y,dir);
        constexpr int axis[]={0,1,1,1,0,-1,-1,-1};
        int dx=axis[dir],dy=axis[(dir+6)%8];
        emit(Flame,u,v,dx,dy,3,under);
        for(int i=0;i<3;++i)
            emit(Vapor,u,v,dx*(3+i),dy*(3+i),17+i*5,under);
        int side=dy ? -dy : -dx;
        emit(Brass,u-dx*13,v-dy*13,side*(7+int(hash(frame,x)%5)),-15,28,under);
        return {u,v};
    }

    std::array<bool,3> inLeaves{};
    void strike(int slot,int x,int y,bool hit,bool fresh,bool under)
    {
        // Test the last visible scenery in its own scroll coordinates.
        bool green=false;
        for(auto p:shrubs)
        {
            int dx=x-p.x,dy=y-2*scroll-p.y;
            if(dx*dx+dy*dy<p.r*p.r){green=true;break;}
        }
        if(green && (fresh || !inLeaves[slot]))
            for(int i=0;i<7;++i)
            {
                auto n=hash(frame+i,slot);
                emit(Leaf,x,y,int(n%31)-15,-6-int(n>>8&15),15+n%9,under);
            }
        if(hit && !green)
            for(int i=0;i<6;++i)
            {
                auto n=hash(frame+i,slot);
                emit(Chip,x,y,int(n%29)-14,-8-int(n>>8&15),12+n%6,under);
            }
        inLeaves[slot]=green;
    }

    void leaf(int x,int y,int spin,int alpha)
    {
        int dx=int(4*std::cos(spin*.42f)),dy=int(3*std::sin(spin*.42f));
        stroke(x,y,dx,dy,0x243521,3,alpha);
        stroke(x,y-1,dx,dy,spin&8?0x75ad36:0xb7ce49,2,alpha);
        pixel(x,y-1,0xffea87,alpha);
    }

    void drawParticles()
    {
        for(auto p:particles)if(p.age<p.life)
        {
            int t=p.age,left=p.life-t,x=p.x,y=p.y-scroll*2;
            int alpha=std::min(256,left*36);
            int k=int(p.seed%32);
            below=p.under;
            feet=p.under?std::max(1,y+18):0;
            switch(p.kind)
            {
                case Flame:
                {
                    int d=left*(p.dx && p.dy?3:4)+k%3;
                    halo(x,y,8+left*4,0xff9421,left*46);
                    stroke(x,y,d*p.dx,d*p.dy,0xff6a16,left+1);
                    for(int s:{-1,1})
                        stroke(x,y,(p.dx+s*p.dy)*d/2,(p.dy-s*p.dx)*d/2,0xffc336,2);
                    oval(x,y,left+1,left+1,0xffcb38);
                    stroke(x,y,d*p.dx*3/4,d*p.dy*3/4,0xffffdb,left);
                    break;
                }
                case Vapor:
                {
                    int move=std::min(9,t),r=2+t/5;
                    x+=p.dx*move/4+t/3+int(std::sin(k+t*.29f)*r);
                    y+=p.dy*move/4-t;
                    oval(x,y,r+1,r,0x63616a,left*3);
                    oval(x-1,y-2,r,r,0xf5f2dd,left*5);
                    break;
                }
                case Brass:
                {
                    // Short bounce, then settle on the ground.
                    int a=std::min(t,brassLanding);
                    x+=a*p.dx/4+(t-a)*p.dx/9;
                    y+=a*(a+p.dy)/4;
                    if(t>brassLanding)y+=(t-brassLanding)*(t-27)/4;
                    int dx=int(3*std::cos(k+a)),dy=int(3*std::sin(k+a));
                    stroke(x,y,dx,dy,0x572a19,3,alpha);
                    stroke(x,y-1,dx,dy,0xffaf26,2,alpha);
                    pixel(x,y-1,0xffffbc,alpha);
                    break;
                }
                case Spoon:
                {
                    // The sprung steel lever flips clear, bounces once and
                    // comes to rest with its short hooked end on the ground.
                    int flight=std::min(t,26),bounce=std::clamp(t-26,0,9);
                    x+=flight*p.dx/4+bounce*p.dx/10;
                    y+=flight*(flight+p.dy)/4+bounce*(bounce-9)/4;
                    float angle=flight*.55f+bounce*.17f;
                    int u=int(std::round(5*std::cos(angle)));
                    int v=int(std::round(5*std::sin(angle)));
                    int hx=x+u-v/2,hy=y+v+u/2;
                    auto lever=[&](int offset,Color color,int width) {
                        stroke(x-u,y-v+offset,2*u,2*v,color,width,alpha);
                        stroke(x+u,y+v+offset,hx-x-u,hy-y-v,color,width,alpha);
                    };
                    lever(0,ink,4);
                    lever(0,0x89958b,2);
                    lever(-1,t%6<2?white:0xc2cec1,1);
                    break;
                }
                case Leaf:
                    leaf(x+p.dx*t/5+int(4*std::sin(t*.6f+k)),y+t*(p.dy+t)/5,k+t,alpha);
                    break;
                case Chip:
                    x+=p.dx*t/4;
                    y+=t*(p.dy+t)/4;
                    box(x,y,3,3,0x483539,alpha);
                    box(x,y,2+k%3,2,k&1?0xb58a67:0xffddaa,alpha);
                    break;
            }
        }
        feet=0;
    }

    void rotorLeaves(int t)
    {
        if(t<26 || t>103)return;
        for(int i=0;i<50;++i)
        {
            int age=(t+i*11)%25;
            float a=i*2.4f+age*.016f;
            int x=washX+int((62+age*(6+i%5))*std::cos(a));
            int y=washY+int((26+age*4)*std::sin(a))-age*(24-age)/6;
            int fade=std::min({age,25-age,t-26,103-t,6});
            leaf(x,y,t+i,fade*42);
        }
    }
};
