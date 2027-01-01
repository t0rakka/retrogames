const palette = [
    0x000000,0xffffff,0x88343d,0x76c7c7,0x913e99,0x56ac4d,0x37359c,0xede470,
    0x975429,0x573900,0xc96b71,0x494949,0x7d7d7d,0xa9ff9f,0x7774e5,0xb3b3b3
];

function render(game, pixels) {
    const m = game.m;
    for (let band=0; band<2; band++) {
        const vic = game.bands[band];
        const bank = (3 - (m[0x9a+band] & 3)) * 0x4000;
        const screen = bank + (vic[0x18] >> 4) * 1024;
        const bitmap = bank + (vic[0x18] & 8) * 1024;
        const top = band ? 128 : 0, bottom = band ? 200 : 128;
        const colors = [vic[0x21]&15,0,0,0];
        for (let cell=top*5; cell<bottom*5; cell++) {
            const c = m[screen+cell];
            colors[1] = c >> 4;
            colors[2] = c & 15;
            colors[3] = m[0x10800+cell] & 15;
            for (let y=0; y<8; y++) {
                const bits = m[bitmap+cell*8+y];
                let j = (cell/40|0)*2560 + cell%40*8 + y*320;
                for (let shift=6; shift>=0; shift-=2) {
                    const ink = colors[bits>>shift & 3];
                    pixels[j++] = ink;
                    pixels[j++] = ink;
                }
            }
        }
        // The game reuses sprites 0 and 1 for the pointer below the scene.
        for (let n=7; n>=0; n--) {
            const mask = 1<<n;
            if (!(vic[0x15] & mask)) continue;
            const x0 = vic[n*2] + ((vic[0x10]&mask) ? 256 : 0) - 24;
            const y0 = vic[n*2+1] - 54;
            const data = bank + (band ? 14+n : m[0x4e74+n+(bank ? 8 : 0)])*64;
            const multi = !!(vic[0x1c]&mask);
            const dx = (vic[0x1d]&mask) ? 2 : 1, dy = (vic[0x17]&mask) ? 2 : 1;
            const inks = [0, vic[0x25], vic[0x27+n], vic[0x26]];
            for (let y=0; y<21*dy; y++) {
                if (y0+y<top || y0+y>=bottom) continue;
                for (let x=0; x<24*dx; x++) {
                    if (x0+x<0 || x0+x>=320) continue;
                    const bit = x/dx|0;
                    const byte = m[data+(y/dy|0)*3+(bit>>3)];
                    const code = multi ? byte>>(6-(bit&6))&3 : (byte>>(7-(bit&7))&1)*2;
                    if (code) pixels[(y0+y)*320+x0+x] = inks[code]&15;
                }
            }
        }
    }
}
