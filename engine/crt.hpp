#pragma once
#include <algorithm>
#include <cmath>

namespace display
{
    inline float phosphorTail(float seconds)
    {
        return .39f * std::exp(-std::max(seconds, 0.f) / .016f);
    }

    // Each game supplies CRT_RESOLUTION in logical pixels at shader compilation.
    constexpr auto screenVertex=R"(#version 450
        layout(location=0) out vec2 uv;
        layout(location=1) flat out vec2 resolution;
        void main() {
            uv=vec2(gl_VertexIndex&1,gl_VertexIndex>>1);
            resolution=CRT_RESOLUTION;
            gl_Position=vec4(uv*2.-1.,0.,1.);
        }
    )";

    constexpr auto screenFragment=R"(#version 450
        layout(binding=2) uniform sampler2D screen;
        layout(binding=3) uniform sampler2D previous;
        layout(push_constant) uniform Phosphor { float tail; };
        layout(location=0) in vec2 uv;
        layout(location=1) flat in vec2 resolution;
        layout(location=0) out vec4 color;

        void main() {
            vec2 pixel=1./resolution;
            vec2 scale=1./fwidth(uv*resolution);
            vec2 p=uv*resolution;
            // Keep the centers sharp. The horizontal beam is a little wider.
            vec2 beam=floor(p)+smoothstep(vec2(.12,.19),vec2(.88,.81),fract(p));
            vec2 st=beam*pixel;
            vec2 edge=uv*2.-1.;
            vec3 c=texture(screen,st).rgb;
            // Small convergence error at the edges of the tube.
            vec2 offset=edge*edge*edge*pixel*vec2(.23,.12);
            c.r=texture(screen,st+offset).r;
            c.b=texture(screen,st-offset).b;
            vec2 dx=vec2(pixel.x,0.),dy=vec2(0.,pixel.y);
            vec3 nearX=(texture(screen,st-dx).rgb+texture(screen,st+dx).rgb)*.5;
            vec3 halo=(texture(screen,st-dy).rgb+texture(screen,st+dy).rgb+
                       texture(screen,st+dx*1.7).rgb+texture(screen,st-dx*1.7).rgb)*.25;
            // A dimmer, wider skirt catches isolated highlights. Weight each
            // tap before averaging so the dark side of an edge still glows.
            vec3 skirt=vec3(0.);
            for(int i=-1;i<=1;i+=2)
            for(int j=-1;j<=1;j+=2) {
                vec3 tap=texture(screen,st+1.35*(float(i)*dx+float(j)*dy)).rgb;
                skirt+=tap*tap*.25;
            }
            vec3 residual=max(texture(previous,st).rgb-c,vec3(0.));
            c=mix(c,nearX,.11);
            // Preserve deep shadows while giving bright edges a wider glow.
            c=clamp((c-.027)*1.055,0.,1.);
            c+=(.25*halo*halo+.15*skirt)*(1.-c);
            c+=residual*tail*vec3(.94,1.,.82);
            // Broader bright scanlines, with the modulation attenuated when
            // there are too few output pixels to resolve the beam spacing.
            float light=dot(c,vec3(.27,.62,.11));
            float scan=sin(6.2831853*p.y)*smoothstep(1.25,1.95,scale.y);
            c*=1.01+scan*(.234-.116*light);
            // Stagger the dark gaps between phosphor slots on adjacent triads.
            vec3 mask=cos(2.0943951*(floor(gl_FragCoord.x)-vec3(0.,1.,2.)));
            float gap=mod(floor(gl_FragCoord.y)+2.*floor(gl_FragCoord.x/3.),4.);
            float slots=gap<1. ? -.065 : .0217;
            c*=1.+(.085*mask+slots)*smoothstep(1.,2.,scale.x);
            c*=1.-.085*dot(edge*edge,edge*edge);
            color=vec4(c,1.);
        }
    )";
}
