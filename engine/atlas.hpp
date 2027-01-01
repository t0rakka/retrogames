#pragma once
#include "canvas.hpp"
#include <mango/filesystem/file.hpp>
#include <mango/image/surface.hpp>
#include <stdexcept>

namespace engine
{
struct Atlas
{
    std::vector<uint32_t> pixels;
    using Tile=engine::Tile;

    Tile load(const mango::filesystem::Path& path,const std::string& name,int w,int h,bool exact=false,bool coverage=false)
    {
        using namespace mango::image;
        Format format(32,Format::UNORM,Format::BGRA,8,8,8,8);
        Bitmap src(mango::filesystem::File(path,name),format);
        if(src.width<=0 || src.height<=0 || (exact && (w!=src.width || h!=src.height)))
            throw std::runtime_error(std::string("Invalid texture: ")+name);
        Tile tile{int(pixels.size()),w,h,w};
        for(int y=0;y<h;++y)
        for(int x=0;x<w;++x)
        {
            auto c=*src.address<uint32_t>((2*x+1)*src.width/(2*w),(2*y+1)*src.height/(2*h));
            pixels.push_back(coverage ? (c>>24 ? c : 0) : c>>24>=128 ? c|0xff000000 : 0);
        }
        return tile;
    }
    static Tile painted(std::vector<uint32_t>& pixels,const mango::filesystem::Path& path,const std::string& name,int w,int h,bool cropBottom=false)
    {
        using namespace mango::image;
        Bitmap src(mango::filesystem::File(path,name),Format(32,Format::UNORM,Format::BGRA,8,8,8,8));
        Tile t{int(pixels.size()),w,h,w};
        if(src.width<t.width || src.height<t.height) throw std::runtime_error(std::string("Invalid painting: ")+name);
        int rows=cropBottom ? std::min(src.height,src.width*h/w) : src.height;
        for(int y=0;y<t.height;++y)
        for(int x=0;x<t.width;++x)
        {
            int r=0,g=0,b=0,count=0,opaque=0;
            for(int j=y*rows/t.height;j<(y+1)*rows/t.height;++j)
            for(int i=x*src.width/t.width;i<(x+1)*src.width/t.width;++i)
            {
                auto c=*src.address<uint32_t>(i,j);
                ++count;
                if(c>>24<128)continue;
                r+=(c>>16)&255; g+=(c>>8)&255; b+=c&255; ++opaque;
            }
            pixels.push_back(opaque*2<count ? 0 : 0xff000000u | (r/opaque<<16) | (g/opaque<<8) | b/opaque);
        }
        return t;
    }
};
}
