#pragma once
#include <mango/math/vector.hpp>
#include <mango/filesystem/file.hpp>
#include <stdexcept>
#include <string_view>

namespace engine
{
struct TextSource
{
    unsigned width,height;
    const mango::filesystem::Path& assets;
    const char* filename;
};

// The native installed SDK and the browser SDK may use different font handles.
template<class Renderer,class Font,class Style>
struct Text
{
    Renderer& renderer;
    Font font;
    Style style;

    void size(float pixels) { style.pixelHeight=pixels; }
    float width(std::string_view s) const { return renderer.textWidth(font,s,style); }
    float draw(float x,float y,std::string_view s,mango::math::float32x4 color)
    {
        style.color=color;
        renderer.draw(font,x,y,s,style);
        return x+width(s);
    }
};

inline void layoutText(const TextSource& source,auto& renderer,auto style,auto layout)
{
    auto font=renderer.load(source.assets,source.filename);
    if(!font)throw std::runtime_error(std::string("Cannot load font: ")+source.filename);
    renderer.beginFrame();
    Text text{renderer,font,style};
    layout(text);
}
}
