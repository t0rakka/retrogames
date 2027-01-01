#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Draw at native pixel scale. Bake the small range of tilts into the atlas
// so each pose uses a single nearest-neighbour sprite on both renderers.
namespace boomboxArt
{
    constexpr int width=84,height=64,center=36,maxTilt=5,levels=3;

    inline void append(std::vector<uint32_t>& pixels,int level)
    {
        std::array<uint32_t,width*height> face{};
        auto rect=[&](int x,int y,int w,int h,uint32_t color){
            for(int j=y;j<y+h;++j)
                for(int i=x;i<x+w;++i)face[j*width+i]=0xff000000|color;
        };
        constexpr uint32_t edge=0x2d292b, dark=0x393638, steel=0x89857a, light=0xbeb39a;
        // Aerial, folding handle, switches and transport keys.
        for(int i=0;i<36;++i)
        {
            rect(30+i,2+i/2,1,2,dark);
            rect(30+i,2+i/2,1,1,light);
        }
        rect(19,10,46,5,edge);
        rect(20,11,44,2,steel);
        for(int x:{19,61})
        {
            rect(x,14,4,8,edge);
            rect(x+1,14,1,6,light);
        }
        for(int i=0;i<6;++i)
        {
            rect(30+4*i,18,4,4,dark);
            rect(30+4*i,18,3,2,i==0?0xc56540:light);
        }
        for(int x:{12,68})rect(x,18,5,3,dark);
        // Brushed metal fascia over a recessed charcoal cabinet.
        rect(6,21,72,31,edge);
        rect(7,20,70,33,edge);
        rect(8,21,68,29,0x686459);
        rect(8,21,68,1,0xcac1ab);
        rect(8,22,68,2,steel);
        rect(9,24,66,2,0x514b44);
        rect(28,24,28,2,dark);
        for(int i=0;i<13;++i)rect(29+i*2,24,1,1,steel);
        rect(46,24,1,2,0xe58749);
        rect(8,27,68,22,0x484441);
        rect(9,50,66,1,0x514c46);
        for(int x:{20,63})
        {
            rect(x-6,52,12,2,edge);
            // Recessed woofers behind perforated grilles.
            for(int j=-11;j<=11;++j)
            for(int i=-11;i<=11;++i)
            {
                int d=i*i+j*j;
                if(d>121)continue;
                bool lit=i+j<0;
                uint32_t c=d>98?(lit?steel:dark):d>79?edge:
                           d>56?(lit?0x615d54:0x454345):d>12?(lit?0x434146:0x545157):
                           lit?0x8d8370:0x696159;
                if(d<95 && (i+j)%2==0)c=dark;
                rect(x+i,38+j,1,1,c);
            }
            rect(x-2,36,3,1,steel);
            for(int u:{-10,9})rect(x+u,28,2,1,steel);
        }
        // Twin VU meters and cassette window with tape spools.
        rect(32,27,20,22,dark);
        for(int i=0;i<2;++i)
            for(int j=0;j<3+level*2+i;++j)
                rect(34+2*j,28+3*i,1,2,j<5?0xcfc65d:0xef703d);
        rect(33,34,18,14,steel);
        rect(34,35,16,12,0x716b60);
        rect(35,36,14,7,edge);
        rect(36,37,12,5,0x514743);
        for(int x:{38,45})
        {
            rect(x-1,38,3,3,light);
            rect(x,39,1,1,dark);
        }
        rect(36,44,12,1,light);
        rect(36,45,12,1,0xa36141);

        for(int tilt=-maxTilt;tilt<=maxTilt;++tilt)
        {
            float angle=tilt*.023f,c=std::cos(angle),s=std::sin(angle);
            for(int y=0;y<height;++y)
            for(int x=0;x<width;++x)
            {
                int u=width/2+int(std::round(c*(x-width/2)+s*(y-center)));
                int v=center+int(std::round(c*(y-center)-s*(x-width/2)));
                pixels.push_back(unsigned(u)<width && unsigned(v)<height?face[v*width+u]:0);
            }
        }
    }
}
