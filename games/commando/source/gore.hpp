#pragma once
#include "particles.hpp"

// One record per kill. Reconstruct the same droplets for the flight and
// ground passes, keeping the landing positions fixed as the map scrolls.
struct Gore : Particles
{
    using Particles::Particles;
    struct Splatter
    {
        int x,y,dx,dy,age;
        unsigned seed;
        bool blast,under;
    };
    static constexpr int lifetime=90*50;
    struct Boot { int wet=0,side=1; };
    struct Print { int x,y,dx,dy,life,strength; bool under; };
    std::array<Boot,16> boots{};
    std::array<Print,256> prints{};
    unsigned nextPrint=0;
    std::array<Splatter,96> stains{};
    unsigned kills=0;
    bool gore=true;

    void clearBlood()
    {
        stains.fill({});
        kills=nextPrint=0;
        boots.fill({});
        prints.fill({});
    }

    static int poolRadius(const Splatter& p)
    {
        int remaining=std::clamp(60-p.age,0,55);
        return 2+(p.blast?29:19)*(55*55-remaining*remaining)/(55*55);
    }

    void trackBlood(int slot,int x,int y,int dx,int dy,bool under,bool planted)
    {
        if(!gore)return;
        auto& boot=boots[slot];
        // Test even between strides so a runner cannot skip a narrow pool.
        for(const auto& p:stains)
        {
            if(p.age<=5 || p.age>lifetime-150 || p.under!=under)continue;
            int u=x-p.x,v=y-p.y-16;
            if(std::abs(u)>36 || std::abs(v)>16)continue;
            int r=poolRadius(p)+3;
            if(u*u+6*v*v<=r*r) { boot.wet=9; break; }
        }
        if(!planted || !boot.wet)return;
        int u=(dx>0)-(dx<0),v=(dy>0)-(dy<0);
        int offset=boot.side*(u && v?3:5);
        prints[nextPrint++%prints.size()]={x-v*offset,y+u*offset,u,v,900,boot.wet,under};
        boot.side=-boot.side;
        --boot.wet;
    }

    void bootMarks()
    {
        if(!gore)return;
        for(auto p:prints)
        {
            int y=p.y-2*scroll;
            if(!p.life || y<-8 || y>=field+8)continue;
            feet=std::max(1,y);
            below=p.under;
            int alpha=std::min(48+p.strength*22,p.life*2);
            // Separate heel and toe blocks, with a gap at the instep.
            for(int j:{-3,-2,0,1,2,3})
            {
                int w=j==3?1:2;
                int x=p.x+p.dx*j,v=y+p.dy*j;
                if(!p.dx)box(x-w,v,2*w+1,1,0x47090e,alpha);
                else if(!p.dy)box(x,v-w,1,2*w+1,0x47090e,alpha);
                else for(int k=-w;k<=w;++k)
                    box(x-p.dy*k,v+p.dx*k,2,1,0x47090e,alpha);
            }
        }
        feet=0;
    }

    void advanceBlood(const Game& g,int world)
    {
        if(!gore)return;
        for(auto& p:prints)if(p.life)--p.life;
        for(auto& p:stains)if(p.age && ++p.age>lifetime)p.age=0;
        for(int i=0;i<11;++i)
        {
            auto hit=g.hits[i];
            if(!hit.lethal)continue;
            int x=(g.m[0x422+i]+(g.m[0x412+i]?256:0)-12)*2;
            int y=(g.m[0x432+i]-44+world)*2;
            stains[kills++%stains.size()]={x,y,hit.dx,hit.dy,1,hash(frame,i),
                                          hit.blast,g.m[0x442+i]!=0};
        }
    }

    void blood(bool ground)
    {
        if(!gore)return;
        for(auto p:stains)
        {
            int y=p.y-2*scroll;
            if(!p.age || y<-120 || y>field+120 || (!ground && p.age>32))continue;
            below=p.under;
            feet=std::max(1,y+17);
            int alpha=std::min(248,(lifetime-p.age)*2);
            if(ground && p.age>5)
            {
                int r=poolRadius(p);
                oval(p.x,y+16,r,r/3+1,0x33080e,alpha);
                for(int j=0;j<16;++j)
                {
                    unsigned k=hash(j,p.seed);
                    int x=p.x+(int(k%33)-16)*r/14,v=y+16+(int(k>>8&15)-8)*r/19;
                    int size=1+int(k>>16&7)*r/20;
                    oval(x,v,size,1+size/2,j%3?0x46070c:0x590b10,alpha);
                }
                oval(p.x-2,y+15,r*3/4,r/4,0x40060a,alpha);
                box(p.x-r/2,y+14,r/3,1,0x922025,alpha/3);
            }
            for(int i=0;i<(p.blast?54:31);++i)
            {
                unsigned k=hash(p.seed,i+13);
                int duration=(p.blast?14:9)+int(k%12);
                bool landed=p.age>=duration;
                if(ground!=landed)continue;
                int t=std::min(p.age,duration);
                int speed=3+int(k>>8&7);
                int spread=p.blast?39:19;
                int dx=(p.blast?0:p.dx*speed/3)+int((k>>12)%spread)-spread/2;
                int dy=(p.blast?0:p.dy*speed/5)+int((k>>20)%spread)-spread/2;
                int u=p.x+dx*t/5,v=y+dy*t/6;
                int size=i%5?1:2;
                if(landed)
                {
                    oval(u,v+16,size+int(k%3),size,0x34070d,alpha);
                    box(u-1,v+15,size+1,size,0x570b0e,alpha);
                    continue;
                }
                int lift=(duration-t)*(24+t*duration/3)/duration;
                v+=16-lift;
                if(p.blast && i%7==0)
                {
                    int a=int(6*std::cos(.48f*t+i)),b=int(6*std::sin(.48f*t+i));
                    stroke(u,v,a,b,ink,7);
                    stroke(u,v,a,b,0x901126,5);
                    box(u-2,v-2,4,3,0xf43425);
                    stroke(u+a,v+b,a/2,b/2,i%2?0xffdda1:0x819142,3);
                }
                else
                {
                    int vx=dx/3,vy=dy/4+(2*t-duration)/3;
                    stroke(u,v,-vx,-vy,0x610d26,size+2);
                    stroke(u,v,-vx,-vy,i%3?0xe81c24:0xa30c24,size+1);
                    box(u-1,v-1,size,size,0xff7960);
                }
            }
        }
        feet=0;
    }
};
