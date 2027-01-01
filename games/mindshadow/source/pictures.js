// VIC-II multicolor bitmap, 40 by 20 cells. Each pixel spans two dots.
const palette = [
    '#000000','#ffffff','#813338','#75cec8','#8e3c97','#56ac4d','#2e2c9b','#edf171',
    '#8e5029','#553800','#c46c71','#4a4a4a','#7b7b7b','#a9ff9f','#706deb','#b2b2b2'
];

function draw(ctx, m) {
    for (let cell = 0; cell < 800; cell++) {
        const screen = m[0x3c00 + cell];
        const colors = [m[0x10021], screen >> 4, screen & 15, m[0x10800 + cell]];
        for (let row = 0; row < 8; row++) {
            const bits = m[0x2000 + cell * 8 + row];
            for (let x = 0; x < 4; x++) {
                ctx.fillStyle = palette[colors[(bits >> (6 - 2*x)) & 3] & 15];
                ctx.fillRect(cell % 40 * 4 + x, (cell / 40 | 0) * 8 + row, 1, 1);
            }
        }
    }
}

// Run the original idle routine on a private copy. Animation must never
// consume commands or modify the interpreter's suspended keyboard stack.
function animation(game) {
    if (game.m[0x8002] >= 3 || game.prompt !== 'command') return null;
    const frame = Object.assign(new CPU(), game, {m: game.m.slice()});
    return () => {
        frame.pc = 0x8006;
        frame.push(0xfe);
        frame.push(0xff);
        for (let steps = 0; steps < 250000; steps++) {
            if (frame.pc === 0xff00) return frame.m;
            if (frame.pc === 0x804f) frame.ret(); // Browser timer replaces delay loop.
            else frame.step();
        }
        throw Error('Animation did not return');
    };
}
