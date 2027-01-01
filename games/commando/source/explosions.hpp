#pragma once
#include "gore.hpp"

struct Explosions : Gore
{
    using Gore::Gore;
    struct Blast { int x,y,life; unsigned seed; bool under; };
    std::array<Blast,16> blasts{};
    unsigned detonations=0;
    static constexpr int burn=56;

    void detonate(int x,int y,bool under)
    {
        blasts[detonations++%blasts.size()]={x,y,burn,hash(x,y+frame),under};
    }

    // Stepped edges share a noise profile across the shading bands.
    void plume(int x,int y,int r,unsigned seed,Color color,int alpha=256)
    {
        if(alpha<=0 || r<=0)return;
        for(int j=-r;j<=r;++j)
        {
            unsigned k=hash(seed,(y+j)/3);
            int w=int(std::sqrt(float(r*r-j*j)));
            int l=w+int(k%5)-2,h=w+int((k>>8)%5)-2;
            if(l+h>=0)box(x-l,y+j,l+h+1,1,color,alpha);
        }
    }

    void explosion(const Blast& b)
    {
        int x=b.x,y=b.y-2*scroll,t=burn-b.life;
        if(y<-110 || y>field+180)return;
        feet=std::max(1,y+12);
        below=b.under;
        oval(x,y+9,36,13,0x261726,std::min(137,b.life*5));

        // A fast pressure wave skims the ground and kicks up a broken dust rim.
        if(t<18)
        {
            int r=16+t*(32-t)/3;
            for(int j=0;j<36;++j)
            {
                unsigned n=hash(j,b.seed);
                float a=j*.174533f;
                int u=x+int(r*std::cos(a)),v=y+9+int(r*.34f*std::sin(a));
                int w=3+int(n%7)+t/3;
                oval(u,v-t/3,w,w/2,0xffcf88,(18-t)*8);
                if(t<10)stroke(u,v,int(-r*.16f*std::sin(a)),int(r*.056f*std::cos(a)),
                                0xfff0a2,2,(10-t)*21);
            }
        }

        // Rolling smoke. The lower edges stay lit while the core burns.
        for(int j=0;j<12;++j)
        {
            int age=t-3-j%6;
            if(age<0)continue;
            unsigned n=hash(b.seed,j);
            int spread=int(n%71)-35;
            int u=x+spread*(10+std::min(age,18))/26+age*age/160;
            int v=y+6-age*(4+int(n>>8&7))/6-int(n>>12&15);
            int r=5+int(n%10)+std::min(age,20)/2;
            int alpha=std::min({217,age*38,b.life*6});
            int heat=std::max(0,20-t)*10;
            plume(u,v,r+1,n,0x21182a,alpha);
            plume(u,v-2,r-1,n,mix(0x483a46,0xb42d1a,heat),alpha);
            plume(u-r/4,v-r/2,r*2/3,n,mix(0x766267,0xff8837,heat),alpha*3/4);
            plume(u-r/3,v-r*3/4,r/3,n,0xffce95,alpha/3);
        }

        if(t<23)
        {
            int energy=std::min(12,23-t);
            glow(x,y-8,0,0,76+energy*5,0xff8420,energy*13);
            // Stagger the tongues of fire. Each rolls outward and curls up
            // independently, exposing dark seams as the fireball breaks up.
            for(int j=0;j<17;++j)
            {
                unsigned n=hash(j+31,b.seed);
                int a=t-int(n%5);
                if(a<0 || a>=18)continue;
                float angle=j*2.39996f;
                int distance=(5+std::min(10,a)*3)*int(6+(n>>8)%6)/10;
                int u=x+int(distance*std::cos(angle)),v=y+int(distance*.8f*std::sin(angle))-a*2;
                int r=std::min({7+a*3,14+int(n%9),(18-a)*2});
                int hot=std::max(0,16-a);
                plume(u,v,r+2,n,0x75192b,216);
                plume(u,v,r,n,mix(0x9b221b,0xff5a0e,hot*15));
                plume(u-(u-x)/8,v+2,r*4/5,n,mix(0xed3913,0xffec41,hot*16));
                if(hot)plume(u-(u-x)/5,v+3,r*hot/21,n,0xfff596);
            }
            for(int j=0;j<20;++j)
            {
                unsigned n=hash(j+93,b.seed);
                int a=t-int(n%7);
                if(a<1 || a>15)continue;
                int dx=int(n>>8&31)-16;
                int u=x+dx*a/5,v=y-a*(3+int(n>>16&3));
                int w=std::min(a,16-a);
                for(int k=0;k<w;++k)
                {
                    int h=(w-k)*3;
                    box(u+k-w/2,v+h,2,h+2,k%3?0xff7110:0xffbc21);
                }
                box(u,v-3,2,4,0xffb829);
            }
            glow(x,y-8-t,0,0,62,0xff9f28,energy*6);
            if(t<12)
            {
                int r=std::min(28,4*(12-t));
                oval(x,y-t,r,r,0xffdb34);
                oval(x,y-t,r*3/4,r*3/4,0xffffcf);
                if(t<5)
                {
                    for(int j=0;j<11;++j)
                    {
                        float a=j*2.39996f;
                        int d=(5-t)*(9+int(hash(j,b.seed)%8));
                        stroke(x,y,int(d*std::cos(a)),int(d*std::sin(a)),0xffffdf,5-t);
                    }
                    oval(x,y,105-19*t,5-t,0xfff9cd,195);
                }
            }
        }

        // Hot fragments leave tapering trails, cool to cinders and fall.
        for(int j=0;t>=3 && j<31;++j)
        {
            unsigned n=hash(b.seed,j+57);
            int life=16+int(n%24);
            if(t>=life)continue;
            int dx=int(n>>8&63)-31,dy=-9-int(n>>16&31);
            int u=x+dx*t/4,v=y+t*(t+dy)/5;
            int a=std::min(245,(life-t)*24);
            if(t<16)
            {
                stroke(u,v,-dx/2,-(dy+2*t)/2,0xe83e14,3,a);
                stroke(u,v,-dx/3,-(dy+2*t)/3,0xffda49,1,a);
            }
            box(u-2,v-2,4,4,t<10?0xff8124:ink,a);
            box(u-1,v-2,3,2,t<15?0xfffee1:0xef5724,a);
        }
        feet=0;
    }
};
