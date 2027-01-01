#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace engine
{
struct Point { int x,y; };

// Linear HDR radiance. Radius scales the core and glow is the three-sigma
// support of the separable Gaussian, both measured in logical pixels.
struct BeamStyle
{
    using RGB=std::array<float,3>;
    RGB color{1,1,1};
    float radius=1;
    RGB rim{};
    float glow=18;
    RGB spot{};
    float intensity=1;
    RGB halo{1,1,1};
};

struct BeamStrip
{
    int x,y,dx,dy;
    int width,height,row;
    uint32_t first;
    BeamStyle style;
    float clip;
};

struct BeamBatch
{
    std::vector<BeamStrip> strips;
    int width=0,height=0;

    // Pack the rotated strips vertically. Both passes share the same layout.
    void add(BeamStrip strip)
    {
        if(strip.width>8192 || strip.height>8192-height)
            throw std::length_error("Beam atlas exceeds 8192 pixels");
        strip.row=height;
        strips.push_back(strip);
        height+=strip.height;
        width=std::max(width,strip.width);
    }

    void clear()
    {
        strips.clear();
        width=height=0;
    }
};

// CPU preview for headless games. The two GPU paths filter actual emission.
inline void previewBeam(uint32_t* image,int width,const BeamStrip& b)
{
    auto& s=b.style;
    int pad=b.height/2;
    float len=std::hypot(float(b.dx),float(b.dy));
    for(int j=std::max(0,b.y+std::min(0,b.dy)-pad);j<=std::min(int(b.clip)-1,b.y+std::max(0,b.dy)+pad);++j)
    for(int i=std::max(0,b.x+std::min(0,b.dx)-pad);i<=std::min(width-1,b.x+std::max(0,b.dx)+pad);++i)
    {
        float t=std::clamp(((i-b.x)*b.dx+(j-b.y)*b.dy)/std::max(1.f,len*len),0.f,1.f);
        float u=i-b.x-t*b.dx,v=j-b.y-t*b.dy,d=u*u+v*v;
        float spot=d+std::pow(std::min(t,1-t)*len,2.f);
        float scale=1/(s.radius*s.radius);
        float hot=std::exp(-d*1.65f*scale),rim=std::exp(-d*.19f*scale),dot=std::exp(-spot*.16f*scale);
        float halo=s.glow>0 ? std::exp(-4*d/(s.glow*s.glow))+1.2f*std::exp(-4*spot/(s.glow*s.glow)) : 0;
        auto& dst=image[j*width+i];
        auto channel=[&](int k) {
            float light=s.intensity*(s.color[k]*hot+s.rim[k]*rim+s.spot[k]*dot);
            float tint=s.color[k]+s.rim[k]+s.spot[k]*dot;
            light+=1-std::exp(-s.halo[k]*tint*halo*s.intensity);
            int shift=16-8*k;
            return std::min(255u,((dst>>shift)&255)+unsigned(255*std::clamp(light,0.f,1.f)))<<shift;
        };
        dst=channel(0)|channel(1)|channel(2);
    }
}
}
