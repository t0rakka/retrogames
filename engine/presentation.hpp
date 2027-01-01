#pragma once
#include "crt.hpp"

namespace engine
{
struct Viewport { float x,y,width,height; };

inline Viewport fit(float width,float height,float logicalWidth,float logicalHeight)
{
    float scale=std::min(width/logicalWidth,height/logicalHeight);
    float w=std::min(width,logicalWidth*scale), h=std::min(height,logicalHeight*scale);
    return {(width-w)/2,(height-h)/2,w,h};
}

// Never sample a recycled attachment or reuse history across mode changes.
template<class Image>
struct History
{
    Image previous{};
    unsigned mode=0;
    void reset() { previous={}; }
    struct Sample { Image image; float tail; };
    Sample advance(Image current,unsigned nextMode,float dt)
    {
        bool valid=previous!=Image{} && previous!=current && mode==nextMode;
        Sample result{valid?previous:current,valid?display::phosphorTail(dt):0.f};
        previous=current;
        mode=nextMode;
        return result;
    }
};
}
