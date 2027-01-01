#pragma once
#include "render.hpp"
#include "textures.hpp"
#include "../../../engine/canvas.hpp"

struct Raster : engine::SpriteCanvas<2*Canvas::width,2*Canvas::height,2*Canvas::field>
{
    static constexpr int W=::Canvas::width, H=::Canvas::height, F=::Canvas::field;
    static constexpr Color ink=0x100f21, white=0xfff1cc, gold=0xffb53b, aqua=0x55ffe0;
    explicit Raster(const Textures& textures=Textures::get()) : art(textures) {}
    const Textures& art;

    void stamp(Textures::Tile tile,int x,int y,int w,int h,bool flip=false,int alpha=256,Color tint=0xffffff)
    {
        SpriteCanvas::stamp(art.pixels,tile,x,y,w,h,flip,alpha,tint);
    }

    static unsigned hash(int x, int y)
    {
        unsigned n = unsigned(x)*2654435761u + unsigned(y)*2246822519u;
        n = (n ^ (n>>16))*0x7feb352du;
        return n ^ (n>>15);
    }

    static engine::BeamStyle laserStyle(float gain)
    {
        return {
            .color={9,1.45f,1.65f}, .radius=1,
            .rim={1.35f,.025f,.06f}, .glow=18,
            .spot={16,1.4f,1.6f}, .intensity=gain,
            .halo={.95f,.35f,.48f}
        };
    }

    // Menu layout units are shared with the original screen and HUD.
    void dot(int x,int y,Color c) { box(x*2,y*2,2,2,c); }
    void rect(int x,int y,int w,int h,Color c) { box(x*2,y*2,2*w,2*h,c); }
    void ellipse(int x,int y,int rx,int ry,Color c) { oval(x*2,y*2,rx*2,ry*2,c); }
    void line(int x,int y,int dx,int dy,Color c) { stroke(2*x,2*y,2*dx,2*dy,c,2); }
};
