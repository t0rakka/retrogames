// Layout shared with SpriteCanvas::Quad and the Vulkan renderer.
struct Quad { rect: vec4i, tile: vec4i, style: vec4i }
struct Scene {
    terrain: array<u32, spriteWidth * spriteField>,
    cover: array<u32, spriteWidth * spriteField>,
    quads: array<Quad>,
}
@group(0) @binding(0) var<storage, read> atlas: array<u32>;
@group(0) @binding(1) var<storage, read> scene: Scene;

@group(0) @binding(2) var labels: texture_2d<f32>;

struct Vertex {
    @builtin(position) pos: vec4f,
    @location(0) @interpolate(flat) index: u32,
}

@vertex fn sprite(@builtin(vertex_index) v: u32, @builtin(instance_index) i: u32) -> Vertex {
    let q = scene.quads[i];
    let corner = vec2f(f32(v&1u), f32(v>>1u));
    let origin = vec2f(q.rect.xy);
    var local = corner * vec2f(q.rect.zw);
    if q.tile.x == -5 {
        let delta = vec2f(q.tile.yz);
        let axis = select(vec2f(1,0), normalize(delta), dot(delta,delta) > 0);
        local = 0.5 + mat2x2f(axis,vec2f(-axis.y,axis.x)) * (local - f32(q.tile.w) - 0.5);
    }
    let pos = (origin + local) * 2 / vec2f(f32(spriteWidth),f32(spriteHeight)) - 1;
    return Vertex(vec4f(pos.x,-pos.y,0,1), i);
}

@fragment fn paint(v: Vertex) -> @location(0) vec4f {
    let q = scene.quads[v.index];
    let p = vec2i(v.pos.xy);
    if p.y >= q.style.y { discard; }
    var color = unpack4x8unorm(u32(q.style.x)).bgra;
    if q.tile.x == -5 {
        let delta = vec2f(q.tile.yz);
        let d = vec2f(p - q.rect.xy);
        let along = clamp(dot(d, delta) / max(1.0,dot(delta,delta)), 0.0, 1.0);
        let off = d - along * delta;
        let r2 = dot(off, off);
        color.a *= exp2(-7*r2/f32(q.tile.w*q.tile.w));
    } else if q.tile.x == -4 {
        // Resolve 2x premultiplied glyphs and shadow for the straight-alpha sprite pass.
        let t = (p - q.rect.xy + vec2i(0,q.tile.w)) * 2;
        let label = (textureLoad(labels,t,0) + textureLoad(labels,t+vec2i(1,0),0)
                   + textureLoad(labels,t+vec2i(0,1),0) + textureLoad(labels,t+vec2i(1,1),0)) * .25;
        color = vec4f(label.rgb / max(label.a,0.0001),label.a * color.a);
    } else if q.tile.x != -1 {
        let local = clamp(p-q.rect.xy,vec2i(0),q.rect.zw-1);
        var uv = local * abs(q.tile.yz) / q.rect.zw;
        if q.tile.y < 0 { uv.x = -1-q.tile.y-uv.x; }
        let offset = uv.y*q.tile.w + uv.x;
        if q.tile.x == -2 {
            color = unpack4x8unorm(scene.terrain[offset]).bgra;
        } else {
            // The optional background occupies the last pitch x height atlas texels.
            let base = select(q.tile.x, i32(arrayLength(&atlas))-q.tile.w*q.tile.z, q.tile.x == -3);
            let texel = unpack4x8unorm(atlas[base+offset]).bgra;
            if (q.style.x & 0xffffff) == 0xffffff {
                color = vec4f(texel.rgb,color.a);
            }
            color.a *= texel.a;
        }
    }
    if q.style.z != 0 && p.y < spriteField {
        let c = scene.cover[p.y*spriteWidth+p.x];
        let feet = extractBits(i32(c),0u,16u);
        if select(q.style.z < feet, q.style.w != 0, feet == 32767) {
            color.a *= 1 - f32((c>>16u)&255u)/255;
        }
    }
    return color;
}
