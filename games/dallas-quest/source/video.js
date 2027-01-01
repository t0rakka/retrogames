// Map VIC-II bitmap cells and hardware sprites into physical display pixels.
const palette = RGB.map(hex => [0,2,4].map(i=>parseInt(hex.slice(i,i+2),16)));
function frame(game) {
    const m=game?.m, width=m ? 256 : 320, height=m ? 96 : 200;
    const pixels=new Uint8Array(width*height);
    for(let y=0;y<height;y++) {
        for(let x=0;x<width;x+=8) {
            const cell=(y>>3)*40+(x>>3)+(m ? 44 : 0);
            const bits=m ? m[0xe000+cell*8+(y&7)] : TITLE[cell*8+(y&7)];
            const screen=m ? m[0xc400+cell] : 0x2b;
            const colors=[m ? m[0xd021]&15 : 7, screen>>4,screen&15,m ? m[0xd800+cell]&15 : 1];
            for(let i=0;i<8;i+=2) {
                const pos=y*width+x+i;
                pixels[pos]=pixels[pos+1]=colors[(bits>>(6-i))&3];
            }
        }
    }
    // A picture can be loaded behind a dark room or a blank save screen.
    const visible=pixels.some(value=>value!==pixels[0]);
    if(m) {
        for(let id=7;id>=0;id--) {
            const mask=1<<id;
            if (!(m[0xd015]&mask)) continue;
            const x0=m[0xd000+2*id]+(m[0xd010]&mask ? 256 : 0)-56;
            const y0=m[0xd001+2*id]-58;
            const ptr=0xc000+64*m[0xc7f8+id];
            const sx=m[0xd01d]&mask ? 2 : 1, sy=m[0xd017]&mask ? 2 : 1;
            const multi=m[0xd01c]&mask;
            const colors=[0,m[0xd025],m[0xd027+id],m[0xd026]];
            for(let j=0;j<21*sy;j++) for(let i=0;i<24*sx;i++) {
                const x=x0+i, y=y0+j, u=Math.floor(i/sx);
                if(x<0 || x>=width || y<0 || y>=height) continue;
                const bits=m[ptr+Math.floor(j/sy)*3+(u>>3)];
                const code=multi ? bits>>(6-(u&6))&3 : (bits>>(7-(u&7))&1)*2;
                if(code) {
                    const pos=y*width+x;
                    pixels[pos]=colors[code]&15;
                }
            }
        }
    }
    const tile=visible && m ? pictureTile(game) : -1;
    return {width,height,pixels,tile,objects:tile>=0 ? roomObjects(m,tile) : [],
        light:tile===18 ? jungleLight[m[0xc42c]] : null,
        upsideDown:tile===7 && game.horseTurned};
}

// The lost-in-the-jungle sequence cycles the VIC screen color at $C42C.
const jungleLight={
    0x89:[1.15,.88,.67], 0x75:[1.1,1.08,.72], 0x97:[.94,.76,.58],
    0x3e:[.6,.91,1.24], 0xe4:[.87,.59,1.15]
};

// The program can request an alternate image without changing rooms, and
// several rooms share one disk record. Prefer the room only if it matches.
function pictureTile(game) {
    const room=game.m[0x890]-1;
    if(game.picture===undefined) return -1;
    const tile=PICTURES[room]===game.picture ? room : PICTURES.indexOf(game.picture);
    // The ring opens the statue's mouth. The last atlas tile is its second state.
    return tile===33 && game.m[0x803]===0 ? 44 : tile;
}

// The VIC reuses slots between rooms. Group the hardware pieces into single
// objects and anchor them on the new art. Coordinates are native pixel centers.
function roomObjects(m,tile) {
    const list=[], enabled=m[0xd015];
    function add(id,x,y,mask) {
        if(!mask || (enabled&mask)===mask) list.push([id,x,y]);
    }
    switch(tile+1) {
        case 1: case 41:
            add(0,47,39,12); // rifle
            add(1,10,59,2); // bugle, bell resting on the table at y=71
            break;
        case 2: add(3,144,50,2); break; // envelope
        case 3: add(4,146,56,2); break; // apples
        case 4:
            add(20,213,74,4); // drawer
            add(5,213,69,2); // pouch
            break;
        case 5:
            add(7,199,76,2); // tombstone
            for(let i=0;i<5;i++) {
                const charging=m[0xd01d]&(8<<i);
                add(charging ? 24 : 22,27+i*50,(charging ? 69 : 54)+(i%2)*3,8<<i);
            }
            break;
        case 7:
            add(2,42,79,2); // sunglasses
            add(8,215,73,12); // cat
            break;
        // Lucy and Ray are waist-up portraits ending at tile rows 66 and 65.
        // Align that edge with the last scanline of the scene.
        case 8: add(13,175,69,62); break; // Lucy
        case 9: add(9,201,30,2); break; // owl
        case 10: case 42: add(6,206,31,2); break; // shovel
        case 11: add(14,28,70,254); break; // Ray
        case 16:
            // These two are written directly into bitmap RAM by $2B32/$2B1D.
            if((m[0x81c]&127)===16 || (m[0x81d]&127)===16) add(11,99,15);
            if((m[0x81d]&127)===16) add(12,134,30);
            add(10,219,26,30); // parrot
            break;
        case 24:
            add(15,35,35,6); // mirror
            add(16,96,79,8); // trapdoor and ladder
            if(m[0x828]) add(enabled&96 ? 17 : 23,86,33);
            add(18,86,55,16); // flashlight
            break;
        case 45:
            add(19,114,21,2); // ring in the statue’s left-hand eye socket
            if((m[0x838]&127)===34) add(21,131,84);
            break;
    }
    return list;
}

function overlayObjects(rgba,objects,sheet) {
    for(const [id,x,y] of objects) {
        // The atlas bugle faces left. Stand it bell-down beside the vase,
        // fitting its 35 x 21 painted pixels into a 15 x 25 footprint.
        const bugle=id===1;
        const w=bugle ? 15 : 80, h=bugle ? 25 : 80;
        const left=x-(w>>1), top=y-(h>>1), sx=id%5*80, sy=Math.floor(id/5)*80;
        for(let dy=Math.max(top,0);dy<Math.min(top+h,96);dy++) {
            for(let dx=Math.max(left,0);dx<Math.min(left+w,256);dx++) {
                const u=bugle ? 56-Math.floor((dy-top+.5)*35/h) : dx-left;
                const v=bugle ? 29+Math.floor((dx-left+.5)*21/w) : dy-top;
                const src=4*((sy+v)*sheet.width+sx+u);
                const alpha=sheet.data[src+3]/255;
                if(!alpha) continue;
                const dst=4*(dy*256+dx);
                for(let c=0;c<3;c++)
                    rgba[dst+c]=rgba[dst+c]*(1-alpha)+sheet.data[src+c]*alpha;
            }
        }
    }
}

function enhanced(image,atlas,sheet) {
    const {width,height,tile,objects}=image;
    if(!atlas || (width===256 && tile<0)) return image;
    const x0=width===320 ? 0 : tile%5*width;
    const y0=width===320 ? 0 : Math.floor(tile/5)*height;
    const rgba=new Uint8ClampedArray(width*height*4);
    for(let y=0;y<height;y++) {
        const start=((y+y0)*atlas.width+x0)*4;
        rgba.set(atlas.data.subarray(start,start+width*4),y*width*4);
    }
    if(image.upsideDown) new Uint32Array(rgba.buffer).reverse();
    if(image.light) {
        for(let i=0;i<rgba.length;i+=4)
            for(let c=0;c<3;c++) rgba[i+c]*=image.light[c];
    }
    if(sheet) overlayObjects(rgba,objects,sheet);
    // Keep the remastered backgrounds and sprites on the same palette.
    for(let i=0;i<rgba.length;i+=4) {
        const luma=.2126*rgba[i]+.7152*rgba[i+1]+.0722*rgba[i+2];
        for(let c=0;c<3;c++) rgba[i+c]+=.45*(luma-rgba[i+c]);
    }
    return {...image,rgba};
}

// Expand pixels ourselves. Canvas backing store and device pixels match 1:1.
function present(canvas, image, native) {
    const {width,height,pixels,rgba}=image;
    const ratio=window.devicePixelRatio || 1;
    const available=canvas.parentElement.clientWidth;
    const scale=native ? 1 : Math.max(1,Math.floor(available*ratio/width));
    canvas.width=width*scale;
    canvas.height=height*scale;
    canvas.style.width=canvas.width/ratio+'px';
    canvas.style.height=canvas.height/ratio+'px';
    const ctx=canvas.getContext('2d');
    const output=ctx.createImageData(canvas.width,canvas.height);
    const data=output.data;
    let pos=0;
    for(let y=0;y<height;y++) {
        const start=pos;
        for(let x=0;x<width;x++) {
            const i=y*width+x;
            const rgb=rgba || palette[pixels[i]];
            const offset=rgba ? i*4 : 0;
            for(let n=0;n<scale;n++) {
                data[pos++]=rgb[offset]; data[pos++]=rgb[offset+1]; data[pos++]=rgb[offset+2]; data[pos++]=255;
            }
        }
        for(let n=1;n<scale;n++) {
            data.copyWithin(pos,start,start+4*canvas.width);
            pos+=4*canvas.width;
        }
    }
    ctx.putImageData(output,0,0);
}
