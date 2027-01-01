const decode = s => Uint8Array.from(atob(s), ch => ch.charCodeAt(0));
const ptr = (bytes,i) => bytes[i] | bytes[i+1]<<8 | bytes[i+2]<<16;
const SAVE = 0x2891c, SLOT = 137, SAVE_KEY = 'borrowed-time.slots.v1';
const story = new Uint8Array(SAVE + 1 + 11*SLOT);
story.set(decode(STORY));
const items = [];
for (let i=0x1c56; i<0x1d5b;) {
    let name = '';
    do { name += String.fromCharCode(story[i] & 127); } while (!(story[i++] & 128));
    items.push(name.replace(/^(a |an )/, ''));
}

const directions = ['North','East','South','West','Up','Down'];

class Game extends CPU {
    picture = 0;
    objects = false;
    animation = 0;
    animationRoom = 0;
    redraw = 0;
    ended = false;
    register = 0;
    prompt = 'command';
    constructor() {
        super();
        this.m.set(decode(CODE),0x800);
    }
    locationOf(i) { return this.m[0x169+i]; }
    exits() {
        if (this.ended || this.prompt !== 'command') return [];
        // Scripts can override the four room links and implement UP/DOWN.
        // Probe the same input on scratch RAM, without consuming randomness
        // or writing to the shared save area. Keep dangerous routes visible.
        const probe = new Game();
        const ram = probe.m;
        return directions.filter(direction => {
            ram.set(this.m);
            Object.assign(probe, this, {m:ram, probing:true, blocked:false});
            probe.run(direction);
            return !probe.blocked && (ram[256] !== this.m[256] || probe.prompt === 'yes/no');
        });
    }
    // Host jump table from the first disk. Block only at GETIN, leaving
    // the interpreter's stack and any pending question intact.
    run(line = '') {
        const m = this.m;
        let output = '', pos = 0;
        const keys = line.toUpperCase() + (line && this.prompt === 'command' ? '\r' : '');
        for (let steps=0; steps<2000000; steps++) {
            if (this.pc >= 0x800 && this.pc < 0x1c00) {
                // Native "You can't go in that direction" handler.
                if (this.probing && this.pc === 0x136d) {
                    this.blocked = true;
                    return;
                }
                // Native LOAD GAME #n skips the slot prompt. A zero room
                // means an unused slot. Follow the slot-cancel RTS instead.
                if (this.pc === 0x1a97 && (m[0x57] & 64) &&
                    !story[SAVE + 1 + m[0x58]*SLOT]) {
                    output += '\nEmpty save slot.\n';
                    this.pc = 0x1a79;
                }
                this.step(); continue;
            }
            switch (this.pc) {
                case 0x4ece:
                    m.fill(0,2,256);
                    m.set(story.subarray(0,34),32);
                    this.picture = this.animation = this.animationRoom = 0;
                    break;
                case 0x4ed1: this.ended = true; return output;
                case 0x4ed7: {
                    const ch = this.a & 127;
                    if (ch === 13) output += '\n';
                    else if (ch >= 32) output += String.fromCharCode(ch);
                    break;
                }
                case 0x4eda: case 0x4edd: {
                    const r = this.register, addr = ptr(m,r);
                    if (addr >= story.length) throw Error('Read beyond story data');
                    if (this.pc === 0x4eda) {
                        this.a = story[addr];
                    } else {
                        if (this.probing) return;
                        if (addr < SAVE) throw Error('Write outside save slots');
                        story[addr] = this.a;
                    }
                    if (!this.nz(++m[r]) && !this.nz(++m[r+1])) this.nz(++m[r+2]);
                    break;
                }
                case 0x4ee0: this.dirty = true; break;
                case 0x4ee3: this.register = this.x; break;
                case 0x4eef: {
                    const caller = m[257+this.s] | m[258+this.s]<<8;
                    this.prompt = caller === 0xbde ? 'command' : caller === 0x1a68 ? 'slot' : 'yes/no';
                    if (pos >= keys.length) {
                        return output.replace(/\n:$/, '').trim().replace(/^:/, '');
                    }
                    this.a = this.nz(keys.charCodeAt(pos++) | 128);
                    break;
                }
                case 0x4ee6:
                    this.animationRoom = this.x;
                    this.animation = this.y;
                    break;
                case 0x4ef5:
                    if (this.p & 1) this.redraw++;
                    this.picture = this.x | this.y<<8 | this.a<<16;
                    this.objects = !!(this.p & 128);
                    break;
                case 0x4efe: this.a = this.nz(this.probing ? 42 : Math.floor(Math.random()*256)); break;
                case 0x4ee9: this.x = 0; break;
                case 0x4ef8: m[0xd9] = this.a; break;
                case 0x4ed4: case 0x4eec: case 0x4efb: break;
                default: throw Error('Unknown host call $'+this.pc.toString(16));
            }
            this.ret();
        }
        throw Error('Interpreter did not return to input');
    }
}
