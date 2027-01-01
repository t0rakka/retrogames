#pragma once

namespace engine::vulkan
{
constexpr auto beamVertex=R"(#version 450
    struct Quad { ivec4 rect; ivec4 tile; ivec4 style; };
    layout(std430,binding=1) readonly buffer Scene {
        uint terrain[SPRITE_WIDTH*SPRITE_FIELD];
        uint cover[SPRITE_WIDTH*SPRITE_FIELD];
        Quad quads[];
    };
    layout(location=0) out vec2 local;
    layout(location=1) flat out vec4 strip;
    layout(location=2) flat out vec4 core;
    layout(location=3) flat out vec4 rim;
    layout(location=4) flat out vec4 spot;
    layout(location=5) flat out vec4 halo;
    layout(location=6) out float screenY;

    void main() {
        Quad a=quads[gl_InstanceIndex],b=quads[gl_InstanceIndex+1];
        vec2 corner=vec2(gl_VertexIndex&1,gl_VertexIndex>>1);
        vec2 delta=vec2(a.rect.zw);
        float len=length(delta);
        strip=vec4(len,a.tile.xyz);
        core=intBitsToFloat(a.style);
        rim=intBitsToFloat(b.rect);
        spot=intBitsToFloat(b.tile);
        halo=intBitsToFloat(b.style);
        local=corner*strip.yz;
        screenY=0.;
        #ifdef RESOLVE
            vec2 axis=len>0. ? delta/len : vec2(1.,0.);
            vec2 p=vec2(a.rect.xy)+.5+mat2(axis,vec2(-axis.y,axis.x))*(local-strip.z*.5);
            screenY=p.y;
            gl_Position=vec4(p*2./vec2(SPRITE_WIDTH,SPRITE_HEIGHT)-1.,0.,1.);
        #else
            gl_Position=vec4(corner*2.-1.,0.,1.);
        #endif
    }
)";

constexpr auto beamFragment=R"(#version 450
    layout(location=0) in vec2 local;
    layout(location=1) flat in vec4 strip;
    layout(location=2) flat in vec4 core;
    layout(location=3) flat in vec4 rim;
    layout(location=4) flat in vec4 spot;
    layout(location=5) flat in vec4 halo;
    layout(location=6) in float screenY;
    layout(location=0) out vec4 color;

    #ifndef EMIT
        layout(binding=6) uniform sampler2D emission;
        #ifdef RESOLVE
            layout(binding=7) uniform sampler2D horizontal;
        #endif

        vec3 sampleStrip(sampler2D source,vec2 p) {
            vec2 pos=clamp(p,vec2(.5),strip.yz-.5)+vec2(0.,strip.w);
            return textureLod(source,pos/vec2(textureSize(source,0)),0.).rgb;
        }

        // Two Gaussian taps per linear-filtered fetch, truncated at three sigma.
        vec3 blur(sampler2D source,vec2 axis) {
            if(rim.w<=0.)return vec3(0.);
            vec3 sum=sampleStrip(source,local);
            float norm=1.;
            for(int i=1;i<=int(ceil(rim.w));i+=2) {
                vec2 d=vec2(i,i+1);
                vec2 w=exp(-4.5*d*d/(rim.w*rim.w));
                float weight=w.x+w.y;
                if(weight<1e-10)break;
                vec2 offset=axis*(float(i)+w.y/weight);
                sum+=weight*(sampleStrip(source,local-offset)+sampleStrip(source,local+offset));
                norm+=2.*weight;
            }
            return sum/norm;
        }
    #endif

    void main() {
        #ifdef EMIT
            vec2 p=local-strip.z*.5;
            float dx=p.x-clamp(p.x,0.,strip.x);
            float r2=dx*dx+p.y*p.y;
            vec2 end=p-vec2(strip.x,0.);
            float cap=min(dot(p,p),dot(end,end));
            float k=1./(core.w*core.w);
            vec3 light=core.rgb*exp(-r2*1.65*k)+rim.rgb*exp(-r2*.19*k)+spot.rgb*exp(-cap*.16*k);
            color=vec4(light*spot.w,1.);
        #elif defined(RESOLVE)
            if(screenY>=halo.w)discard;
            vec3 light=sampleStrip(emission,local);
            vec3 bloom=blur(horizontal,vec2(0.,1.));
            color=vec4(light+1.-exp(-bloom*halo.rgb),0.);
        #else
            color=vec4(blur(emission,vec2(1.,0.)),1.);
        #endif
    }
)";
}
