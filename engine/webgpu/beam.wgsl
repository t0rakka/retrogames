// Each beam follows the sprite array in two Quad-sized slots.
struct Quad { rect: vec4i, tile: vec4i, style: vec4i }
struct Scene {
    terrain: array<u32, spriteWidth * spriteField>,
    cover: array<u32, spriteWidth * spriteField>,
    quads: array<Quad>,
}
@group(0) @binding(0) var<storage, read> scene: Scene;
@group(0) @binding(1) var linearFilter: sampler;
@group(0) @binding(2) var emission: texture_2d<f32>;
@group(0) @binding(3) var horizontal: texture_2d<f32>;

struct Vertex {
    @builtin(position) pos: vec4f,
    @location(0) local: vec2f,
    @location(1) @interpolate(flat) strip: vec4f,
    @location(2) @interpolate(flat) core: vec4f,
    @location(3) @interpolate(flat) rim: vec4f,
    @location(4) @interpolate(flat) spot: vec4f,
    @location(5) @interpolate(flat) halo: vec4f,
}

fn vertex(v: u32, i: u32, resolve: bool) -> Vertex {
    let a=scene.quads[i];
    let b=scene.quads[i+1];
    let corner=vec2f(f32(v&1u),f32(v>>1u));
    let delta=vec2f(a.rect.zw);
    let len=length(delta);
    let strip=vec4f(len,vec3f(a.tile.xyz));
    let local=corner*strip.yz;
    var pos=corner*2-1;
    if resolve {
        let axis=select(vec2f(1,0),delta/max(len,1.0),len>0);
        let p=vec2f(a.rect.xy)+.5+mat2x2f(axis,vec2f(-axis.y,axis.x))*(local-strip.z*.5);
        pos=p*2/vec2f(f32(spriteWidth),f32(spriteHeight))-1;
    }
    return Vertex(vec4f(pos.x,-pos.y,0,1),local,strip,bitcast<vec4f>(a.style),
                  bitcast<vec4f>(b.rect),bitcast<vec4f>(b.tile),bitcast<vec4f>(b.style));
}
@vertex fn aligned(@builtin(vertex_index) v:u32,@builtin(instance_index) i:u32) -> Vertex {
    return vertex(v,i,false);
}
@vertex fn rotated(@builtin(vertex_index) v:u32,@builtin(instance_index) i:u32) -> Vertex {
    return vertex(v,i,true);
}

@fragment fn emit(v:Vertex) -> @location(0) vec4f {
    let p=v.local-v.strip.z*.5;
    let dx=p.x-clamp(p.x,0,v.strip.x);
    let r2=dx*dx+p.y*p.y;
    let end=p-vec2f(v.strip.x,0);
    let cap=min(dot(p,p),dot(end,end));
    let k=1/(v.core.w*v.core.w);
    let light=v.core.rgb*exp(-r2*1.65*k)+v.rim.rgb*exp(-r2*.19*k)+v.spot.rgb*exp(-cap*.16*k);
    return vec4f(light*v.spot.w,1);
}

fn sampleStrip(src:texture_2d<f32>,v:Vertex,p:vec2f) -> vec3f {
    let pos=clamp(p,vec2f(.5),v.strip.yz-.5)+vec2f(0,v.strip.w);
    return textureSampleLevel(src,linearFilter,pos/vec2f(textureDimensions(src)),0).rgb;
}

fn blur(src:texture_2d<f32>,v:Vertex,axis:vec2f) -> vec3f {
    if v.rim.w<=0 { return vec3f(0); }
    var sum=sampleStrip(src,v,v.local);
    var norm=1.0;
    for(var i=1;i<=i32(ceil(v.rim.w));i+=2) {
        let d=vec2f(f32(i),f32(i+1));
        let w=exp(-4.5*d*d/(v.rim.w*v.rim.w));
        let weight=w.x+w.y;
        if weight<1e-10 { break; }
        let offset=axis*(f32(i)+w.y/weight);
        sum+=weight*(sampleStrip(src,v,v.local-offset)+sampleStrip(src,v,v.local+offset));
        norm+=2*weight;
    }
    return sum/norm;
}
@fragment fn filterX(v:Vertex) -> @location(0) vec4f {
    return vec4f(blur(emission,v,vec2f(1,0)),1);
}
@fragment fn compose(v:Vertex) -> @location(0) vec4f {
    if v.pos.y>=v.halo.w { discard; }
    let light=sampleStrip(emission,v,v.local);
    let bloom=blur(horizontal,v,vec2f(0,1));
    return vec4f(light+1-exp(-bloom*v.halo.rgb),0);
}
