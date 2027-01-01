#pragma once
#include "beam.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace engine
{
struct Tile
{
    int start=0, width=0, height=0, pitch=0;

    Tile crop(int x,int y,int w,int h) const
    {
        return {start+y*pitch+x,w,h,pitch};
    }
};

// A frame can be rasterized into image or recorded for an instanced GPU pass.
// Field is the number of rows with depth coverage, excluding any HUD.
template<int Width,int Height,int Field=Height>
struct SpriteCanvas
{
    using Color = uint32_t;
    static_assert(Width>0 && Height>=Field && Field>0);
    static constexpr int width=Width, height=Height, field=Field;
    static constexpr size_t planeBytes=size_t(width)*field*sizeof(Color);
    std::vector<Color> image = std::vector<Color>(width*height);
    int limit=height;

    // Scenery records the foot line of each opaque pixel. The overpass
    // uses sprite priority instead, since units can cross on either level.
    static constexpr int deck=32767;
    struct Cover { int16_t feet=0; uint8_t alpha=0, padding=0; };
    std::vector<Cover> cover = std::vector<Cover>(width*field);
    int scenery=0, feet=0;
    bool below=false;

    struct Quad
    {
        int x,y,w,h;
        int start,sw,sh,pitch;
        Color tint;
        int clip,depth,under;
    };
    static_assert(sizeof(Quad)==48 && sizeof(Cover)==4);
    bool gpu=false;
    std::vector<Quad> batch;
    BeamBatch beams;

    void clearBatch()
    {
        batch.clear();
        beams.clear();
    }

    void beam(Point from,Point to,BeamStyle style={})
    {
        if(!(style.intensity>0) || !(style.radius>0))return;
        if(!std::isfinite(style.intensity) || !(style.radius<=64) || !(style.glow>=0 && style.glow<=96))
            throw std::invalid_argument("Invalid beam parameters");
        int pad=int(std::ceil(style.glow+6*style.radius));
        if(std::max(from.x,to.x)<-pad || std::min(from.x,to.x)>=width+pad ||
           std::max(from.y,to.y)<-pad || std::min(from.y,to.y)>=limit+pad)return;
        double length=std::hypot(double(to.x)-from.x,double(to.y)-from.y);
        if(length+2*pad+1>8192)throw std::length_error("Beam too long");
        BeamStrip strip{from.x,from.y,to.x-from.x,to.y-from.y,
                        int(std::ceil(length))+2*pad+1,2*pad+1,0,uint32_t(batch.size()),
                        style,float(std::min(limit,height))};
        if(gpu)beams.add(strip);
        else previewBeam(image.data(),width,strip);
    }

    void queue(int x,int y,int w,int h,Tile t,Color tint,int alpha)
    {
        if(x>=width || y>=limit || x+w<=0 || y+h<=0 || w<=0 || h<=0 || alpha<=0)return;
        batch.push_back({x,y,w,h,t.start,t.width,t.height,t.pitch,
                         tint|(Color(std::min(alpha,255))<<24),limit,feet,below});
    }
    void stamp(std::span<const Color> pixels,Tile tile,int x,int y,int w,int h,bool flip=false,int alpha=256,Color tint=0xffffff)
    {
        if(gpu)
        {
            auto t=tile;
            if(flip)t.width=-t.width;
            queue(x,y,w,h,t,tint,alpha);
            if(!scenery)return;
        }
        for(int j=std::max(0,-y);j<std::min(h,limit-y);++j)
        for(int i=std::max(0,-x);i<std::min(w,width-x);++i)
        {
            int u=i*tile.width/w;
            if(flip)u=tile.width-1-u;
            auto c=pixels[tile.start+j*tile.height/h*tile.pitch+u];
            if(!c)continue;
            int opacity=alpha*int(c>>24)/255;
            if(gpu && j+y<field)cover[(j+y)*width+i+x]={int16_t(scenery),uint8_t(std::min(opacity,255))};
            else if(!gpu)pixel(i+x,j+y,tint==0xffffff ? c&0xffffff : tint,opacity);
        }
    }

    // Text layers are rasterized at 2x. The source row is in logical pixels.
    void textStrip(int x,int y,int w,int h,int row,int alpha=256)
    {
        queue(x,y,w,h,{-4,w,h,row},0xffffff,alpha);
    }

    int visibility(int i) const
    {
        auto c=cover[i];
        return (c.feet==deck ? below : feet<c.feet) ? 255-c.alpha : 255;
    }

    static Color mix(Color a,Color b,int amount)
    {
        unsigned t = std::clamp(amount,0,256);
        unsigned rb = ((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8;
        unsigned g = ((a&0xff00)*(256-t)+(b&0xff00)*t)>>8;
        return (rb&0xff00ff) | (g&0xff00);
    }
    void pixel(int x,int y,Color c,int alpha=256)
    {
        if (unsigned(x)>=width || unsigned(y)>=unsigned(limit)) return;
        int i=y*width+x;
        if(y<field)
        {
            if(scenery)cover[i]={int16_t(scenery),uint8_t(std::clamp(alpha,0,255))};
            if(!gpu && feet)alpha=alpha*visibility(i)/255;
        }
        if(gpu)
        {
            queue(x,y,1,1,{-1},c,alpha);
            return;
        }
        auto& dst=image[i];
        dst=alpha==256?c:mix(dst,c,alpha);
    }
    void box(int x,int y,int w,int h,Color c,int alpha=256)
    {
        if(gpu)
        {
            queue(x,y,w,h,{-1},c,alpha);
            if(!scenery)return;
            for(int j=std::max(0,y);j<std::min(field,y+h);++j)
                for(int i=std::max(0,x);i<std::min(width,x+w);++i)
                    cover[j*width+i]={int16_t(scenery),uint8_t(std::clamp(alpha,0,255))};
            return;
        }
        int l=std::max(0,x), r=std::min(width,x+w);
        if (r<=l) return;
        for (int j=std::max(0,y);j<std::min(limit,y+h);++j)
        {
            if(scenery || feet)
            {
                for(int i=l;i<r;++i)pixel(i,j,c,alpha);
                continue;
            }
            auto row=image.begin()+j*width;
            if(alpha==256)std::fill(row+l,row+r,c);
            else for(int i=l;i<r;++i)row[i]=mix(row[i],c,alpha);
        }
    }
    void oval(int x,int y,int rx,int ry,Color c,int alpha=256)
    {
        if(!ry){box(x-rx,y,2*rx+1,1,c,alpha);return;}
        for(int i=-ry;i<=ry;++i)
        {
            int w=int(rx*std::sqrt(1.f-float(i*i)/(ry*ry))+.4f);
            box(x-w,y+i,2*w+1,1,c,alpha);
        }
    }
    void stroke(int x,int y,int dx,int dy,Color c,int weight=1,int alpha=256)
    {
        int n=std::max({1,std::abs(dx),std::abs(dy)});
        for(int i=0;i<=n;++i)
        {
            int px=x+dx*i/n,py=y+dy*i/n;
            if(weight==1)pixel(px,py,c,alpha);
            else box(px-weight/2,py-weight/2,weight,weight,c,alpha);
        }
    }
    // Other short glows use a single analytic falloff.
    static constexpr int glowTile=-5;
    void glow(int x,int y,int dx,int dy,int radius,Color color,int strength)
    {
        if(strength<=0 || radius<=0)return;
        int left=std::max(0,x+std::min(dx,0)-radius);
        int right=std::min(width-1,x+std::max(dx,0)+radius);
        int top=std::max(0,y+std::min(dy,0)-radius);
        int bottom=std::min(limit-1,y+std::max(dy,0)+radius);
        if(left>right || top>bottom)return;
        int len2=dx*dx+dy*dy;
        if(gpu)
        {
            int side=2*radius+1;
            batch.push_back({x,y,side+int(std::ceil(std::sqrt(float(len2)))),side,
                             glowTile,dx,dy,radius,color|(Color(std::min(255,strength))<<24),
                             limit,feet,below});
            return;
        }
        for(int j=top;j<=bottom;++j)
        for(int i=left;i<=right;++i)
        {
            float t=std::clamp(float((i-x)*dx+(j-y)*dy)/std::max(1,len2),0.f,1.f);
            float u=i-x-t*dx,v=j-y-t*dy;
            int a=int(strength*std::exp2(-7.f*(u*u+v*v)/(radius*radius)));
            if(a)pixel(i,j,color,a);
        }
    }
    void halo(int x,int y,int r,Color color,int strength)
    {
        for(int j=std::max(0,y-r);j<std::min(limit,y+r+1);++j)
            for(int i=std::max(0,x-r);i<std::min(width,x+r+1);++i)
            {
                int f=r*r-(i-x)*(i-x)-(j-y)*(j-y);
                if(f>0) pixel(i,j,color,strength*f/(r*r));
            }
    }

    // A beam occupies two quad-sized slots at the end of the storage buffer.
    static_assert(sizeof(BeamStrip)==2*sizeof(Quad) && offsetof(BeamStrip,style)==32 &&
                  offsetof(BeamStrip,clip)==92);
    size_t storageBytes() const
    {
        return 2*planeBytes+batch.size()*sizeof(Quad)+beams.strips.size()*sizeof(BeamStrip);
    }
    uint32_t beamInstance(size_t i) const { return uint32_t(batch.size()+2*i); }

    void drawBatch(auto draw) const
    {
        uint32_t first=0;
        for(size_t i=0;i<beams.strips.size();++i)
        {
            auto next=beams.strips[i].first;
            if(next>first)draw(false,first,next-first);
            draw(true,beamInstance(i),1);
            first=next;
        }
        if(first<batch.size())draw(false,first,uint32_t(batch.size())-first);
    }

    // Identical storage layout for mapped Vulkan buffers and WebGPU queue writes.
    void upload(auto write,bool planes=true) const
    {
        if(planes)
        {
            write(0,image.data(),planeBytes);
            write(planeBytes,cover.data(),planeBytes);
        }
        size_t bytes=batch.size()*sizeof(Quad);
        if(bytes)write(2*planeBytes,batch.data(),bytes);
        if(!beams.strips.empty())write(2*planeBytes+bytes,beams.strips.data(),beams.strips.size()*sizeof(BeamStrip));
    }
};
}
