#pragma once
#include "assets.hpp"
#include <engine/atlas.hpp>
#include "boombox.hpp"
#include "intro_art.hpp"
#include <mango/image/surface.hpp>
#include <vector>

// The same packed BGRA texels feed the Vulkan texel buffer and headless tests.
struct Textures : engine::Atlas
{
    Tile huey, lettering, sand, jungle, undergrowth, troops, vehicles, general;
    Tile masonry, asphalt, steel, wood, water, soil, door, concrete;
    Tile cliff, pillbox, tower, hangar, bags, barricade, crate, barrel, rubble;

    Tile keyboard, mouse, station;
    Tile boombox, wreck, flame, soot;
    Tile chrome, scrollFont, heroShadows, titleFont;
    Tile driftTop, driftBottom;
    Tile plane, boulders, crag, ruins, mound;

    Tile load(const char* name,int w,int h,bool exact=false,bool coverage=false)
    {
        return Atlas::load(assets(),std::string("art/")+name,w,h,exact,coverage);
    }
    // Periodic value noise keeps the tint continuous across the sand tile.
    static constexpr int sandSize=768;
    static float noise(int x,int y,int period,bool wrap=true)
    {
        int count=sandSize/period;
        auto sample=[&](int i,int j) {
            if(wrap) { i%=count; j%=count; }
            unsigned n=i*2654435761u+j*2246822519u+period;
            n=(n^(n>>16))*0x7feb352du;
            return float((n^(n>>15))&255)/255;
        };
        int i=x/period,j=y/period;
        auto smooth=[](float f){ return f*f*(3-2*f); };
        float a=smooth(float(x%period)/period), b=smooth(float(y%period)/period);
        return (sample(i,j)*(1-a)+sample(i+1,j)*a)*(1-b)
              +(sample(i,j+1)*(1-a)+sample(i+1,j+1)*a)*b;
    }

    // A broad turf shelf behind the exposed crags. Bake the irregular sod
    // edge, sunlit blades and hanging roots into one native-resolution tile.
    Tile grassyBank()
    {
        Tile tile{int(pixels.size()),240,100,240};
        pixels.resize(pixels.size()+tile.width*tile.height);
        constexpr uint32_t greens[]={0x28251a,0x3e421f,0x596125,0x75802b,
                                     0x929637,0xb6ac49,0xdac661,0xffdf83};
        for(int x=0;x<tile.width;++x)
        {
            int side=std::min(x,239-x);
            int slope=std::max(0,24-side+int(7*noise(x,12,6))-3);
            int ridge=2+slope*slope/12+int(noise(x,3,16)*9+noise(x,1,1)*4);
            int lip=27+slope/2+int(noise(x,17,24)*17+noise(x,3,4)*7+noise(x,2,1)*6);
            for(int y=ridge;y<94-std::max(0,15-side);++y)
            {
                uint32_t c=texel(soil,36+x%112,90+y-lip);
                if(y<=lip)
                {
                    float tufts=noise(x+y/3,y*2,6)*2.5f+noise(x,y,1)*1.3f;
                    int shade=int(noise(x,y,24)*3+tufts);
                    if(y<ridge+3)shade+=1;
                    if(y>lip-7)shade-=2;
                    if(y==ridge || y==lip)shade=0;
                    c=greens[std::clamp(shade,0,7)];
                }
                else if(y<lip+4)c=0x342119;
                pixels[tile.start+y*tile.pitch+x]=0xff000000|c;
            }
        }
        // Small fans of grass break the skyline and cast short shadows.
        for(int i=0;i<112;++i)
        {
            int x=13+int(212*noise(i,65,1));
            int y=9+int(28*noise(i,41,1));
            if(!pixels[tile.start+y*tile.pitch+x])continue;
            for(int blade=-2;blade<=2;++blade)
            {
                int h=3+int(5*noise(i,blade+9,1));
                for(int j=0;j<h;++j)
                {
                    int at=tile.start+(y-j)*tile.pitch+x+blade*j/3;
                    pixels[at]=0xff000000|greens[1+j*5/h];
                    pixels[at+1]=0xff000000|greens[2+j*5/h];
                }
            }
        }
        return tile;
    }

    // Sand blown across the approaches, with longer tongues between boards.
    static int deckOpacity(int x,int wy,int distance)
    {
        if(distance>=26)return 255;
        float drift=Textures::noise(x,wy,12)*9+Textures::noise(x,wy,3)*5;
        int a=std::clamp(int(19*(distance+3-drift))+int(Textures::noise(x,wy,1)*48),0,255);
        return a*a*(765-2*a)/65025;
    }

    // Each overlay straddles the deck end, with a transparent fringe
    // over the approach and an irregular edge over the metal.
    Tile drift(bool bottom)
    {
        Tile tile{int(pixels.size()),208,32,208};
        int offset=bottom?380:106;
        for(int y=0;y<32;++y)
        for(int x=0;x<208;++x)
        {
            int d=(bottom?31-y:y)-8;
            int edge=std::min(x,207-x);
            int alpha=d<0?(8+d)*32:255-deckOpacity(x,offset+y,d);
            alpha=alpha*std::min(8,edge+1)/8;
            pixels.push_back(texel(sand,x+offset,y+offset)|(uint32_t(alpha)<<24));
        }
        return tile;
    }

    void stainSand(Tile source)
    {
        // The playable terrain is 40 x 196 cells. Keep one continuous
        // world-space tint across its full height, including the last row.
        sand={int(pixels.size()),640,196*16,640};
        pixels.reserve(pixels.size()+sand.width*sand.height);
        for(int y=0;y<sand.height;y++)
        for(int x=0;x<sand.width;x++)
        {
            float broad=noise(x,y,96,false), patch=noise(x,y,32,false), grain=noise(x,y,3,false);
            float n=broad*.46f+patch*.26f+noise(x,y,12,false)*.16f+grain*.12f;
            float grass=std::clamp((n-.49f)*3.9f,0.f,1.f);
            // Shallow, broken washes of darker soil cut diagonally across
            // both the sand and grass, with a narrow sunlit upper rim.
            float wash=noise(x+y/3,y*2,64,false)*.65f+patch*.25f+grain*.1f;
            float light=(patch-.5f)*18+(grain-.5f)*(7+grass*24);
            if(wash>.63f)light-=10+std::min(16.f,(wash-.63f)*100);
            else if(wash>.60f)light+=8;
            float fleck=noise(x,y,1,false);
            if(grass>.18f && fleck>.98f)light-=grass*29;
            if(grass>.18f && noise(x+1,y+1,1,false)>.98f)light+=grass*34;
            auto c=texel(source,x,y);
            auto channel=[&](int v,int mid,int tint) {
                return std::clamp(int(mid+(v-mid)*1.24f+light+grass*tint),0,255);
            };
            pixels.push_back(0xff000000u | (channel((c>>16)&255,193,-92)<<16) |
              (channel((c>>8)&255,148,-21)<<8) | channel(c&255,95,-40));
        }
        // Scatter little groups of chips and windblown leaves. Shade
        // relative to the local soil so they stay below the actors in contrast.
        auto mark=[&](int x,int y,int light) {
            auto& c=pixels[sand.start+y*sand.pitch+x];
            auto channel=[&](int shift){return std::clamp(int(c>>shift&255)+light,0,255);};
            c=0xff000000u|(channel(16)<<16)|(channel(8)<<8)|channel(0);
        };
        for(int i=0;i<580;++i)
        {
            int cx=24+int(noise(i,23,1,false)*(sand.width-48));
            int cy=12+int(noise(i,37,1,false)*(sand.height-24));
            for(int j=0;j<3+i%5;++j)
            {
                int x=cx+int(noise(i,j,1,false)*36)-18;
                int y=cy+int(noise(i,j+9,1,false)*16)-8;
                if(j==0 && i%3==0)
                {
                    // A curled ochre leaf with a dark underside and midrib.
                    int dir=i%2?1:-1;
                    for(int k=-4;k<=4;++k)
                    {
                        int v=y+dir*k/2;
                        int h=(4-std::abs(k))/2;
                        mark(x+k,v+h+1,-38);
                        for(int t=-h;t<=h;++t)
                        {
                            auto& c=pixels[sand.start+(v+t)*sand.pitch+x+k];
                            uint32_t tint=t<0?0xe4b259:t==0?0xad702e:0x714621;
                            c=0xff000000u|(((c&0xfefefe)+(tint&0xfefefe))>>1);
                        }
                    }
                    continue;
                }
                int w=j?1+j%3:4;
                for(int k=0;k<w;++k)
                {
                    int v=y+(i%3==0?k/2:0);
                    mark(x+k,v,32);
                    mark(x+k,v+1,-28);
                }
                mark(x+w,y+1,-17);
            }
        }
    }

    // Average the painted splash at native resolution. Sprite sheets keep
    // their hard pixel edges and transparent gutters in load().
    static Tile painted(std::vector<uint32_t>& pixels,const char* name,int w,int h,bool cropBottom=false)
    {
        return Atlas::painted(pixels,assets(),std::string("art/")+name,w,h,cropBottom);
    }

    // Collapse the outlined pose onto the ground once, keeping the sun at
    // upper left for both facings. Union texels so overlaps darken only once.
    void projectHero()
    {
        heroShadows={int(pixels.size()),30*96,2*24,30*96};
        pixels.resize(pixels.size()+heroShadows.pitch*heroShadows.height);
        for(int cell=0;cell<30;++cell)
        for(int y=0;y<64;++y)
        for(int x=0;x<64;++x)
        {
            if(!(pixels[troops.start+y*troops.pitch+cell*64+x]>>24))continue;
            int height=54-y;
            for(int flip=0;flip<2;++flip)
            {
                int u=cell*96+6+(flip?63-x:x)+height*9/20;
                int v=flip*24+4+height/3;
                pixels[heroShadows.start+v*heroShadows.pitch+u]=0xffffffff;
            }
        }
    }

    struct IntroOnly {};
    explicit Textures(IntroOnly)
    {
        lettering=load("lettering.png",780,42,true,true);
        chrome={int(pixels.size()),640,100,640};
        for(int y=0;y<chrome.height;++y)
        for(int x=0;x<chrome.width;++x)
            pixels.push_back(introArt::logo(x,y));

        // Thicken the menu type by a pixel and give it a metallic face.
        scrollFont={int(pixels.size()),760,28,760};
        for(int y=0;y<28;++y)
        for(int x=0;x<scrollFont.width;++x)
        {
            auto alpha=pixels[lettering.start+(y+14)*lettering.pitch+x]>>24;
            if(x%20)alpha=std::max(alpha,pixels[lettering.start+(y+14)*lettering.pitch+x-1]>>24);
            if(x/20==37)alpha=(x%20>=8 && x%20<=12 && ((y>=3 && y<18) || (y>=21 && y<26)))?255:0;
            pixels.push_back(alpha ? (alpha<<24)|introArt::gold(y) : 0);
        }
    }

    Textures() : Textures(IntroOnly{}) { loadGame(); }

    // Damage just the fourth vehicle cell, retaining its rivets and panel shading.
    void wreckage()
    {
        wreck=crop(vehicles,133,152,119,73);
        auto at=[&](int x,int y)->uint32_t& {return pixels[wreck.start+y*wreck.pitch+x];};
        constexpr uint32_t rust[]={0x160f17,0x331d1d,0x572a20,0x823820,0xa54a22,0xc96a32,0xdd9550,0xffcb81};
        for(int y=0;y<wreck.height;++y)
        for(int x=0;x<wreck.width;++x)
        {
            auto& c=at(x,y);
            if(!c)continue;
            int r=(c>>16)&255,g=(c>>8)&255,b=c&255;
            float patina=noise(x,y,8)*.55f+noise(x,y,3)*.3f+noise(x,y,1)*.15f;
            if(g>r+6 && b>r+6)
            {
                // A few jagged shards still catch light around the windshield.
                c=0xff000000|(g>135 && patina>.47f?0x749585:patina>.6f?0x293533:0x140f16);
            }
            else if(patina>.38f || y<21)
            {
                int shade=std::clamp(int((r+g)/57+patina*4-2),0,7);
                if(y<21 && x<82)shade=shade*2/3;
                c=(c&0xff000000)|rust[shade];
            }
        }
        // Torn metal lips are dark on top, bright along the lower edge.
        constexpr int holes[][2]={{24,47},{29,45},{32,49},{60,44},{66,42},{70,38},
                                  {75,40},{82,37},{103,35},{109,22},{36,23},{16,54}};
        for(auto& h:holes)
        {
            int x=h[0],y=h[1];
            at(x-1,y)=at(x,y-1)=0xff47211a;
            at(x,y)=at(x+1,y)=at(x,y+1)=0xff0c0910;
            at(x+1,y+1)=at(x,y+2)=0xffda904d;
            if(x%3==0)
            {
                at(x-1,y)=at(x,y-1)=at(x+1,y+1)=0xff0c0910;
                at(x+1,y+2)=0xffefb26b;
            }
        }
    }

    // Bake a looping sheet of rising fuel fire. Advect both scales of noise
    // by one complete period so the last frame flows into the first.
    static constexpr int flameFrames=48;
    void fireTextures()
    {
        flame={int(pixels.size()),40,56,40};
        constexpr uint32_t heat[]={0,0xc0ad2413,0xffe5360d,0xffff6d0c,0xffffba1b,0xffffea63,0xfffff8bf};
        for(int t=0;t<flameFrames;++t)
        for(int y=0;y<56;++y)
        for(int x=0;x<40;++x)
        {
            int v=y+2*t;
            auto flow=[&](int u,int v,int size) {
                // Sample two adjacent copies across the wrap.
                float f=float(v%96)/96;
                return noise(u,v%96+96,size)*(1-f)+noise(u,v%96,size)*f;
            };
            float bend=(flow(91,v,12)-.5f)*(56-y)*.38f;
            float edge=std::abs(x-19.5f-bend)/(5+y*.235f);
            float fuel=flow(x,v,8)*.65f+flow(x,v,4)*.35f;
            float hot=y/56.f-.51f+fuel*1.04f-edge*.85f;
            pixels.push_back(heat[std::clamp(int(hot*9)-1,0,6)]);
        }

        // A billow is a cluster of overlapping, top-lit lobes. Stamp it at
        // different scales and opacities instead of drawing each pixel per tick.
        soot={int(pixels.size()),48,48,48};
        constexpr uint32_t ash[]={0x1e1820,0x2d252b,0x3a3034,0x473c40,0x584b4a,0x71605a};
        constexpr int lobes[][3]={{23,23,17},{14,29,11},{32,29,12},{34,18,9},
                                  {14,17,11},{25,13,10},{22,25,12}};
        for(int y=0;y<48;++y)
        for(int x=0;x<48;++x)
        {
            float grain=noise(x,y,4)-.5f;
            uint32_t c=0;
            for(auto& p:lobes)
            {
                int dx=x-p[0],dy=y-p[1],r=p[2];
                if(dx*dx+dy*dy>r*r+grain*5*r)continue;
                int light=int(2-(dx+dy*2)*1.25f/r+grain*2);
                c=0xff000000|ash[std::clamp(light,0,5)];
            }
            pixels.push_back(c);
        }
    }

    void loadGame()
    {
        // Filter the large Lato glyphs once, keeping the small title labels
        // antialiased even with the direct nearest-neighbour presentation.
        titleFont={int(pixels.size()),39*7,10,39*7};
        for(int y=0;y<10;++y)
        for(int ch=0;ch<39;++ch)
        for(int x=0;x<7;++x)
        {
            unsigned sum=0,count=0;
            for(int j=y*28/10;j<(y+1)*28/10;++j)
            for(int i=x*20/7;i<(x+1)*20/7;++i)
            {
                sum+=pixels[lettering.start+(14+j)*lettering.pitch+20*ch+i]>>24;
                ++count;
            }
            pixels.push_back(((sum+count/2)/count)<<24 | 0xffffff);
        }
        huey=painted(pixels,"huey.png",294,98);
        stainSand(load("sand.png",384,384));
        driftTop=drift(false);
        driftBottom=drift(true);
        auto materials=load("materials.png",384,384);
        masonry=crop(materials,1,1,190,190);
        asphalt=crop(materials,193,1,190,190);
        steel=crop(materials,1,193,190,190);
        wood=crop(materials,193,193,190,190);
        auto river=load("river.png",384,384);
        water=crop(river,1,1,190,190);
        soil=crop(river,193,1,190,190);
        mound=grassyBank();
        door=crop(river,1,193,190,190);
        concrete=crop(river,193,193,190,190);

        // Trim each sprite to its own footprint, keeping the transparent edge.
        auto outpost=load("outpost.png",768,768,false,true);
        auto structure=[&](int x,int y,int w,int h){return crop(outpost,x*2,y*2,w*2,h*2);};
        cliff=structure(1,6,126,119);
        pillbox=structure(131,27,128,95);
        tower=structure(283,6,80,120);
        hangar=structure(0,152,127,88);
        bags=structure(131,158,123,68);
        barricade=structure(268,152,106,85);
        auto airfield=load("airfield.png",320,320,false,true);
        plane=crop(airfield,4,5,148,150);
        boulders=crop(airfield,161,13,157,139);
        crag=crop(airfield,7,161,143,158);
        ruins=crop(airfield,161,199,157,102);
        crate=structure(22,282,85,84);
        barrel=structure(161,277,62,94);
        rubble=structure(255,290,129,64);
        vehicles=load("vehicles.png",256,256,false,true);
        wreckage();
        fireTextures();
        keyboard=load("keyboard.png",376,132,true,true);
        mouse=load("mouse.png",98,156,true,true);
        station=load("station.png",128,88,true,true);
        general=load("general.png",128,64,true);
        jungle=load("jungle.png",256,256,false,true);
        undergrowth=load("undergrowth.png",256,256,false,true);
        troops=load("troops.png",30*64,5*64,true);
        projectHero();
        boombox={int(pixels.size()),boomboxArt::width,boomboxArt::height,boomboxArt::width};
        for(int level=0;level<boomboxArt::levels;++level)boomboxArt::append(pixels,level);
    }
    static Tile crop(Tile t,int x,int y,int w,int h)
    {
        return t.crop(x,y,w,h);
    }
    uint32_t texel(Tile t,int x,int y) const
    {
        return pixels[t.start+(y%t.height)*t.pitch+x%t.width]&0xffffff;
    }
    Tile plant(int index) const
    {
        return crop(index<4?jungle:undergrowth,index%2*128,index/2%2*128,128,128);
    }
    static const Textures& get()
    {
        static Textures textures;
        return textures;
    }
};
