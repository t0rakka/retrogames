const pictures = Array.from({length:72}, (_,i) => ptr(story,ptr(story,25)+6*i+3));

// Disk one's $51ba routine writes one byte (four 2-bit pixels) per
// scanline, down the even rows first, then repeats for the odd rows.
function unpack(offset,bytes) {
    const run = story[offset++], move = story[offset++];
    let x = 0, y = 0;
    while (offset < story.length) {
        let v = story[offset++], count = 1;
        if (v === move) {
            y = story[offset++];
            x = story[offset++];
            if (x === 255) return offset;
            continue;
        }
        if (v === run) {
            count = story[offset++] + 3;
            v = story[offset++];
        }
        while (count--) {
            bytes[y*23 + (x>>2)] = v;
            y += 2;
            if (y >= 112) {
                y -= 112;
                x += 4;
                if (x >= 92) {
                    x = 0;
                    if (++y === 2) return offset;
                }
            }
        }
    }
    throw Error('Incomplete picture');
}

function pictureBytes(offset) {
    const bytes = new Uint8Array(23*112);
    unpack(offset,bytes);
    return bytes;
}

// Each animation consists of delay bytes and partial bitmap updates.
// The high bit of the selector marks a one-shot sequence.
function framesFor(selector) {
    const index = (selector & 127)-1;
    const table = ptr(story,31);
    const start = ptr(story,table+index*3);
    const end = ptr(story,table+index*3+3);
    const frames = [];
    let p = start;
    while (p<end && story[p]) {
        frames.push({delay:story[p++], offset:p});
        p = unpack(p,new Uint8Array(23*112));
    }
    if (p>=end || story[p]) throw Error('Bad animation '+selector);
    return frames;
}

// Masked foreground items, in the same 4 x 4 arrangement as $55bc.
function forEachObject(game,draw) {
    let count = 0;
    for (let i=0; i<items.length; ++i) {
        if (game.locationOf(i) !== game.m[256]) continue;
        const id = story[0x1d87+i]-1;
        if (count >= 16) break;
        const slot = count < 2 ? 14 + count : 15 - count;
        count++;
        draw(id,slot);
    }
}

function addObjects(bytes,game) {
    forEachObject(game,(id,slot)=>{
        let p = ptr(story,ptr(story,28)+6*id+3);
        const x = 6*(slot%4) + (story[p++] << 24 >> 24);
        const y = 28*(slot>>2) + (story[p++] << 24 >> 24);
        const w = story[p++], h = story[p++];
        for (let j=0; j<h; j++) for (let k=0; k<w; k++) {
            const ink = story[p++], mask = story[p++];
            if (x+k<0 || x+k>=23 || y+j<0 || y+j>=112) continue;
            const dest = (y+j)*23 + x+k;
            bytes[dest] = (bytes[dest] & mask) | (ink & ~mask);
        }
    });
}

// Four-value ramps preserve the original stippling. Coordinates are
// logical multicolor pixels (twice as wide as they are high).
const mono = [0x000000,0x555555,0x888888,0xffffff];
const night = [0x090f1b,0x294058,0x729299,0xf5dfab];
const wood = [0x160f1a,0x653637,0xc17b4c,0xffdf98];
const brass = [0x15121b,0x654837,0xe29d4e,0xffefb4];
const jade = [0x0b121d,0x234347,0x559283,0xd3eecb];
const blue = [0x090c19,0x35384f,0x799bbb,0xdaefff];
const wine = [0x110e1c,0x54283d,0xb74f46,0xffcf90];
const paper = [0x211c23,0x63544a,0xbd9f76,0xffedc4];

// Group the remaining scenes by setting, including the repeated rooms
// with alternate poses. The documents keep an ivory paper background.
const grades = [
    night, jade, night, jade, night, night, jade, night,
    wine, blue, night, night, night, wood, jade, jade,
    wine, wood, jade, jade, night, wood, wood, wood,
    wood, night, blue, blue, night, paper, wood, wood,
    wood, jade, jade, wood, wine, night, night, jade,
    night, night, night, night, blue, blue, blue, night,
    blue, night, night, night, night, wine, wine, blue,
    blue, jade, night, blue, night, night, night, paper,
    paper, paper, paper, paper, paper, paper, night, wine
];
function palette(id,x,y) {
    if (id === 0) {
        if (y >= 102 || (x<18 && y>100)) return wood;
        if (y<14 && x>=2+y && x<=89-y) return wood;
        if (x<15 || x>=75) return blue;
        if (x>=57 && y>=47) return jade;
        if (x>=61 && x<=72 && y>=39) return paper;
        if (x>=36 && y>=56 && x<55 && x*3+y>=195) return wood;
        if (x>=17 && x<=34 && y>=80) return night;
        if (x>=20 && x<31 && y>=46) return wood;
        if (x>=40 && x<53 && y>=27 && y<63) return blue;
        if (x>=16 && x<56 && y>=22 && y<28) return brass;
        if (x>=32 && x<37 && y>=27 && y<41) return brass;
        return night;
    }
    if (id === 1) {
        if (y>98) return wood;
        if (x<28) return blue;
        if (x>76) return wood;
        if (x>48 && y<56) return brass;
        return jade;
    }
    if (id === 2) return x>46 && x<82 && y>24 && y<96 ? wine : night;
    if (id === 3) return x>13 && x<39 && y>52 ? wine : y>90 ? wood : jade;
    return grades[id];
}

function render(canvas, game, color, bytes) {
    const id = pictures.indexOf(game.picture);
    if (id < 0) throw Error('Unknown picture '+game.picture.toString(16));

    const ctx = canvas.getContext('2d');
    const frame = ctx.createImageData(184,112);
    let p=0;
    for (let y=0;y<112;y++) for (let x=0;x<92;x++) {
        const shade = bytes[y*23+(x>>2)] >> (6-2*(x%4)) & 3;
        const rgb = (color ? palette(id,x,y) : mono)[shade];
        for (let n=0;n<2;n++) {
            frame.data[p++] = rgb>>16;
            frame.data[p++] = (rgb>>8)&255;
            frame.data[p++] = rgb&255;
            frame.data[p++] = 255;
        }
    }
    ctx.putImageData(frame,0,0);
}

// Scene tiles 0–71, then transparent overlays in story sequence order.
// Each overlay is drawn on the clean scene, including blank reset frames.
const overlayTiles = new Map();
for (let sequence=1; sequence<=16; sequence++) {
    for (const frame of framesFor(sequence))
        overlayTiles.set(frame.offset,pictures.length+overlayTiles.size);
}

function renderRemaster(canvas,game,atlas,frameOffset) {
    const ctx = canvas.getContext('2d');
    function tile(id) {
        ctx.drawImage(atlas,id%9*184,Math.floor(id/9)*112,184,112,0,0,184,112);
    }
    tile(pictures.indexOf(game.picture));
    if (frameOffset) tile(overlayTiles.get(frameOffset));
    if (game.objects) forEachObject(game,(id,slot)=>{
        // Icons start immediately to the right of the final overlay.
        ctx.drawImage(atlas,184+40*id,16*112,40,28,48*(slot%4),28*(slot>>2),40,28);
    });
}

// Copy complete RGBA words without interpolation, then duplicate each row.
function repeatPixels(input,output) {
    const src = new Uint32Array(input.data.buffer);
    const dst = new Uint32Array(output.data.buffer);
    const scale = output.width/input.width;
    if (scale===1) return dst.set(src);
    let pos = 0;
    for (let y=0; y<input.height; y++) {
        const row = pos;
        for (let x=0; x<input.width; x++) {
            const pixel = src[y*input.width+x];
            for (let i=0; i<scale; i++) dst[pos++] = pixel;
        }
        for (let i=1; i<scale; i++) {
            dst.copyWithin(pos,row,row+output.width);
            pos += output.width;
        }
    }
}
