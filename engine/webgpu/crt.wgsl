// Browser equivalent of the shared engine CRT pass.
struct Settings { size: vec2f, tail: f32, crt: u32 }
@group(0) @binding(0) var screen: texture_2d<f32>;
@group(0) @binding(1) var previous: texture_2d<f32>;
@group(0) @binding(2) var linearFilter: sampler;
@group(0) @binding(3) var<uniform> opt: Settings;

struct Vertex { @builtin(position) pos: vec4f, @location(0) uv: vec2f }
@vertex fn vs(@builtin(vertex_index) v: u32) -> Vertex {
    let uv = vec2f(f32(v&1u), f32(v>>1u));
    return Vertex(vec4f(uv*vec2f(2,-2)+vec2f(-1,1),0,1), uv);
}
fn sampleAt(uv: vec2f) -> vec3f {
    return textureSampleLevel(screen,linearFilter,uv,0).rgb;
}
@fragment fn fs(v: Vertex) -> @location(0) vec4f {
    let p = v.uv*opt.size;
    let scale = 1/fwidth(p);
    if opt.crt == 0u {
        return vec4f(textureLoad(screen,vec2i(v.uv*vec2f(textureDimensions(screen))),0).rgb,1);
    }
    let pixel = 1/opt.size;
    let st = (floor(p)+smoothstep(vec2f(.12,.19),vec2f(.88,.81),fract(p)))*pixel;
    let edge = v.uv*2-1;
    let shift = edge*edge*edge*pixel*vec2f(.23,.12);
    var c = vec3f(sampleAt(st+shift).r,sampleAt(st).g,sampleAt(st-shift).b);
    let dx = vec2f(pixel.x,0);
    let dy = vec2f(0,pixel.y);
    let nearX = (sampleAt(st-dx)+sampleAt(st+dx))*.5;
    let halo = (sampleAt(st-dy)+sampleAt(st+dy)+sampleAt(st+dx*1.7)+sampleAt(st-dx*1.7))*.25;
    var skirt = vec3f(0);
    for(var i=-1; i<=1; i+=2) {
        for(var j=-1; j<=1; j+=2) {
            let tap = sampleAt(st+1.35*(f32(i)*dx+f32(j)*dy));
            skirt += tap*tap*.25;
        }
    }
    let residual = max(textureSampleLevel(previous,linearFilter,st,0).rgb-c,vec3f(0));
    c = saturate((mix(c,nearX,.11)-.027)*1.055);
    c += (.25*halo*halo+.15*skirt)*(1-c);
    c += residual*opt.tail*vec3f(.94,1,.82);
    let light = dot(c,vec3f(.27,.62,.11));
    let scan = sin(6.2831853*p.y)*smoothstep(1.25,1.95,scale.y);
    c *= 1.01+scan*(.234-.116*light);
    let mask = cos(2.0943951*(floor(v.pos.x)-vec3f(0,1,2)));
    let gap = (floor(v.pos.y)+2*floor(v.pos.x/3))%4;
    let slots = select(.0217,-.065,gap<1);
    c *= 1+(.085*mask+slots)*smoothstep(1,2,scale.x);
    c *= 1-.085*dot(edge*edge,edge*edge);
    return vec4f(c,1);
}
