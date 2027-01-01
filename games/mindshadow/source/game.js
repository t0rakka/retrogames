const directions = ['north','east','south','west','up','down'];

class Game extends CPU {
    constructor() {
        super();
        const bytes = Uint8Array.from(atob(PRG), c => c.charCodeAt(0));
        this.m.set(bytes.subarray(2), bytes[0] | bytes[1] << 8);
        this.pc = 0x0810;
    }

    exits() {
        if (this.prompt !== 'command') return [];
        // Ask the parser on a private copy so scripts can override room links
        // without spending a turn or changing the player's quicksave.
        const probe = Object.create(Game.prototype);
        const ram = this.m.slice();
        return directions.filter(direction => {
            ram.set(this.m);
            Object.assign(probe, this, {m: ram});
            try {
                probe.run(direction);
                return ram[0x3b01] !== this.m[0x3b01] || probe.prompt === 'key';
            } catch {
                // A failed probe must not interrupt the player's command.
                return false;
            }
        });
    }

    run(line = '') {
        const m = this.m;
        let keys = line.trim().toUpperCase();
        if (this.prompt === 'key') keys = keys[0] || ' ';
        if (this.prompt === 'command') {
            if (directions.includes(keys.toLowerCase())) keys = 'GO ' + keys;
            keys = keys.replace(/^(SAVE|LOAD)(?: GAME)?$/, 'QUICK$1');
            keys += '\r';
        }
        let output = '', pos = 0;
        for (let steps = 0; steps < 5000000; steps++) {
            switch (this.pc) {
                // Both unpackers run unmodified. Replace BASIC RUN with the
                // inner SYS 2061, then start the game at its reset vector
                // instead of waiting for a raster interrupt in the snapshot.
                case 0xa659:
                    if (this.prompt) break;
                    this.pc = 0x080d;
                    continue;
                case 0x00b9:
                    this.pc = 0x0800;
                    continue;
                case 0xf806:
                    // The disk records are resident. Acknowledge the story's
                    // requested tape volume without entering the tape wait loop.
                    m[0xf809] = m[0x3b00];
                    this.ret();
                    continue;
                case 0x3900:
                    // Replace only picture lookup. Keep the 6502 vector decoder,
                    // description reader and animation selectors intact.
                    if (this.a !== 0 || !PICTURES[this.x-1]) break;
                    m.set(PICTURES[this.x-1], 0x8400);
                    m[0x50] = 0;
                    m[0x51] = 0x84;
                    this.ret();
                    continue;
                case 0x1aaf: {
                    const ch = this.a & 127;
                    if (ch === 13) output += '\n';
                    else if (ch >= 32) output += String.fromCharCode(ch);
                    break;
                }
                case 0x1aa7:
                    // The five-line C64 text window waits for a page turn.
                    this.a = this.nz(0xa0);
                    this.ret();
                    continue;
                case 0x1d59: {
                    const caller = m[257 + this.s] | m[258 + this.s] << 8;
                    // Retry and restore-quicksave call sites in the end-game routine.
                    this.yesNo = caller === 0x1721 || caller === 0x175e;
                    this.prompt = caller === 0x1d15 ? 'command' : 'key';
                    if (pos >= keys.length) {
                        // Strip the editor's echo and trailing prompt.
                        if (output.startsWith(keys.replace('\r', '\n'))) output = output.slice(keys.length);
                        return output.replace(/\n:$/, '').trim().replace(/^:$/, '');
                    }
                    this.a = this.nz(keys.charCodeAt(pos++) | 128);
                    this.ret();
                    continue;
                }
                case 0x1c45:
                    this.yesNo = false;
                    this.prompt = 'ended';
                    return output.trim();
                case 0xf800: case 0xf803:
                    throw Error('Tape access is unavailable. Use QUICKSAVE or QUICKLOAD.');
            }
            this.step();
        }
        throw Error('Interpreter stalled at $' + this.pc.toString(16));
    }
}
