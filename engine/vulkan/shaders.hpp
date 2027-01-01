#pragma once
#include <string>

namespace engine::vulkan
{
    template<class Canvas>
    std::string spriteDefines()
    {
        return "#define SPRITE_WIDTH "+std::to_string(Canvas::width)+"\n"
               "#define SPRITE_HEIGHT "+std::to_string(Canvas::height)+"\n"
               "#define SPRITE_FIELD "+std::to_string(Canvas::field)+"\n";
    }

    // One instanced triangle strip per drawing command. Coordinates are always
    // logical pixels, even when the window is resized to a fractional scale.
    constexpr auto spriteVertex=R"(#version 450
        struct Quad { ivec4 rect; ivec4 tile; ivec4 style; };
        layout(std430,binding=1) readonly buffer Scene {
            uint terrain[SPRITE_WIDTH*SPRITE_FIELD];
            uint cover[SPRITE_WIDTH*SPRITE_FIELD];
            Quad quads[];
        };
        layout(location=0) out vec2 pos;
        layout(location=1) flat out ivec4 rect;
        layout(location=2) flat out ivec4 tile;
        layout(location=3) flat out ivec4 style;
        void main() {
            Quad q=quads[gl_InstanceIndex];
            rect=q.rect;
            tile=q.tile;
            style=q.style;
            pos=vec2(rect.xy)+vec2(gl_VertexIndex&1,gl_VertexIndex>>1)*vec2(rect.zw);
            if(tile.x==-5) {
                vec2 axis=vec2(tile.yz);
                axis=dot(axis,axis)>0. ? normalize(axis) : vec2(1.,0.);
                vec2 local=pos-vec2(rect.xy)-vec2(tile.w)-vec2(.5);
                pos=vec2(rect.xy)+.5+mat2(axis,vec2(-axis.y,axis.x))*local;
            }
            gl_Position=vec4(pos*2./vec2(SPRITE_WIDTH,SPRITE_HEIGHT)-1.,0.,1.);
        }
    )";
    constexpr auto spriteFragment=R"(#version 450
        layout(binding=0) uniform samplerBuffer atlas;
        #if !defined(INTRO_ONLY) && !defined(NO_TEXT)
        layout(binding=5) uniform sampler2D textLayer;
        #endif
        #if !defined(INTRO_ONLY) && !defined(NO_BACKGROUND)
        layout(binding=4) uniform sampler2D backgroundImage;
        // Match the headless box filter, including the top-aligned crop.
        vec3 backgroundPixel(ivec2 p,ivec2 extent) {
            ivec2 size=textureSize(backgroundImage,0);
            size.y=min(size.y,size.x*extent.y/extent.x);
            ivec2 lo=p*size/extent;
            ivec2 hi=(p+1)*size/extent;
            vec3 sum=vec3(0.);
            for(int y=lo.y;y<hi.y;++y)
            for(int x=lo.x;x<hi.x;++x)
                sum+=texelFetch(backgroundImage,ivec2(x,y),0).rgb;
            return sum/float((hi.x-lo.x)*(hi.y-lo.y));
        }
        #endif
        layout(std430,binding=1) readonly buffer Scene {
            uint terrain[SPRITE_WIDTH*SPRITE_FIELD];
            uint cover[SPRITE_WIDTH*SPRITE_FIELD];
        };
        layout(location=0) in vec2 pos;
        layout(location=1) flat in ivec4 rect;
        layout(location=2) flat in ivec4 tile;
        layout(location=3) flat in ivec4 style;
        layout(location=0) out vec4 color;
        void main() {
            ivec2 p=ivec2(floor(pos));
            if(p.y>=style.y || p.y<0 || p.x<0 || p.x>=SPRITE_WIDTH) discard;
            color=unpackUnorm4x8(uint(style.x)).bgra;
            if(tile.x==-5) {
                vec2 delta=vec2(tile.yz);
                vec2 d=pos-vec2(rect.xy)-.5;
                d-=delta*clamp(dot(d,delta)/max(1.,dot(delta,delta)),0.,1.);
                color.a*=exp2(-7.*dot(d,d)/float(tile.w*tile.w));
            } else if(tile.x!=-1) {
                // Interpolated positions can round up at fractional viewport scales.
                ivec2 local=clamp(p-rect.xy,ivec2(0),rect.zw-1);
                ivec2 uv=local*abs(tile.yz)/rect.zw;
                if(tile.y<0) uv.x=-1-tile.y-uv.x;
                int i=uv.y*tile.w+uv.x;
                #if !defined(INTRO_ONLY) && !defined(NO_TEXT)
                if(tile.x==-4) {
                    vec2 coord=pos-vec2(rect.xy);
                    coord.y+=float(tile.w);
                    vec4 text=textureLod(textLayer,coord*2./vec2(textureSize(textLayer,0)),0.);
                    color=vec4(text.rgb,text.a*color.a);
                }
                else
                #endif
                #if !defined(INTRO_ONLY) && !defined(NO_BACKGROUND)
                if(tile.x==-3) color=vec4(backgroundPixel(uv,abs(tile.yz)),1.);
                else
                #endif
                if(tile.x==-2) color=unpackUnorm4x8(terrain[i]).bgra;
                else {
                    vec4 src=texelFetch(atlas,tile.x+i).bgra;
                    if((style.x & 0xffffff)==0xffffff) color.rgb=src.rgb;
                    color.a*=src.a;
                }
            }
            if(style.z!=0 && p.y<SPRITE_FIELD) {
                uint c=cover[p.y*SPRITE_WIDTH+p.x];
                int depth=bitfieldExtract(int(c),0,16);
                if(depth==32767 ? style.w!=0 : style.z<depth)
                    color.a*=1.-float((c>>16)&255u)/255.;
            }
        }
    )";
}
