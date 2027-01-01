// NMOS 6502 instruction subset adapted from Mindshadow. Self-modifying code
// and RAM under the C64 I/O window are both used by the game.
class CPU {
    m = new Uint8Array(0x11000);
    a = 0; x = 0; y = 0; s = 255; p = 0x24; pc = 0x800;

    byte() { return this.m[this.pc++]; }
    word() { return this.byte() | this.byte() << 8; }
    push(v) { this.m[256 + this.s] = v; this.s = (this.s - 1) & 255; }
    pop() { this.s = (this.s + 1) & 255; return this.m[256 + this.s]; }
    ret() { this.pc = (this.pop() | this.pop() << 8) + 1; }
    nz(v) {
        v &= 255;
        this.p = (this.p & 0x7d) | (v & 128) | (v ? 0 : 2);
        return v;
    }
    carry(v) { this.p = (this.p & 254) | Number(v); }
    cmp(a,b) { this.carry(a >= b); this.nz(a - b); }
    add(v) {
        if (this.p & 8) throw Error('Unexpected decimal arithmetic');
        const sum = this.a + v + (this.p & 1);
        this.p = (this.p & 0xbf) | ((~(this.a ^ v) & (this.a ^ sum) & 128) >> 1);
        this.carry(sum > 255);
        this.a = this.nz(sum);
    }
    indirect(z) { return this.m[z & 255] | this.m[(z+1) & 255] << 8; }
    address(op) {
        const index = [0x96,0xb6,0xbe].includes(op) ? this.y : this.x;
        switch ((op >> 2) & 7) {
            case 0: return op & 1 ? this.indirect(this.byte()+this.x) : this.pc++;
            case 1: return this.byte();
            case 2: return this.pc++;
            case 3: return this.word();
            case 4: return (this.indirect(this.byte()) + this.y) & 65535;
            case 5: return (this.byte() + index) & 255;
            case 6: return (this.word() + this.y) & 65535;
            case 7: return (this.word() + index) & 65535;
        }
    }
    step() {
        const op = this.byte(), group = op >> 5, m = this.m;
        if ((op & 31) === 16) {
            const offset = (this.byte() << 24) >> 24;
            const set = this.p & [128,64,1,2][op >> 6];
            if (!!set === !!(op & 32)) this.pc += offset;
            return;
        }
        switch (op) {
            case 0x08: return this.push(this.p | 48);
            case 0x28: this.p = this.pop() | 32; return;
            case 0x48: return this.push(this.a);
            case 0x68: this.a = this.nz(this.pop()); return;
            case 0x18: this.p &= ~1; return;
            case 0x38: this.p |= 1; return;
            case 0x58: this.p &= ~4; return;
            case 0x78: this.p |= 4; return;
            case 0xb8: this.p &= ~64; return;
            case 0xd8: this.p &= ~8; return;
            case 0xea: return;
            case 0x20: {
                const addr = this.word();
                this.push((this.pc-1)>>8); this.push(this.pc-1);
                this.pc = addr; return;
            }
            case 0x40: this.p = this.pop(); this.pc = this.pop() | this.pop() << 8; return;
            case 0x60: return this.ret();
            case 0x4c: this.pc = this.word(); return;
            case 0x6c: {
                const z = this.word();
                this.pc = m[z] | m[(z & 0xff00) | ((z+1) & 255)] << 8; return;
            }
            case 0x88: this.y = this.nz(this.y-1); return;
            case 0xc8: this.y = this.nz(this.y+1); return;
            case 0xca: this.x = this.nz(this.x-1); return;
            case 0xe8: this.x = this.nz(this.x+1); return;
            case 0x8a: this.a = this.nz(this.x); return;
            case 0x98: this.a = this.nz(this.y); return;
            case 0x9a: this.s = this.x; return;
            case 0xba: this.x = this.nz(this.s); return;
            case 0xaa: this.x = this.nz(this.a); return;
            case 0xa8: this.y = this.nz(this.a); return;
        }
        const acc = (op & 31) === 10;
        let addr = acc ? 0 : this.address(op);
        // Keep VIC registers and color RAM separate from story RAM under I/O.
        if (addr >= 0xd000 && addr < 0xe000 && (m[1] & 4) && (m[1] & 3)) addr += 0x3000;
        const v = acc ? this.a : m[addr], carry = this.p & 1;
        if ((op & 3) === 1) {
            switch (group) {
                case 0: this.a = this.nz(this.a | v); return;
                case 1: this.a = this.nz(this.a & v); return;
                case 2: this.a = this.nz(this.a ^ v); return;
                case 3: return this.add(v);
                case 4: m[addr] = this.a; return;
                case 5: this.a = this.nz(v); return;
                case 6: return this.cmp(this.a,v);
                case 7: return this.add(v ^ 255);
            }
        }
        if ((op & 3) === 2) {
            let result;
            switch (group) {
                case 0: case 1:
                    this.carry(v >= 128); result = v*2 + (group ? carry : 0); break;
                case 2: case 3:
                    this.carry(!!(v & 1)); result = (v >> 1) | (group === 3 ? carry << 7 : 0); break;
                case 4: m[addr] = this.x; return;
                case 5: this.x = this.nz(v); return;
                case 6: result = v-1; break;
                case 7: result = v+1; break;
            }
            if (acc) this.a = this.nz(result);
            else m[addr] = this.nz(result);
            return;
        }
        switch (op) {
            case 0x24: case 0x2c:
                this.p = (this.p & 0x3d) | (v & 192) | ((this.a & v) ? 0 : 2); return;
            case 0x84: case 0x94: case 0x8c: m[addr] = this.y; return;
            case 0xa0: case 0xa4: case 0xac: case 0xb4: case 0xbc:
                this.y = this.nz(v); return;
            case 0xc0: case 0xc4: case 0xcc: return this.cmp(this.y,v);
            case 0xe0: case 0xe4: case 0xec: return this.cmp(this.x,v);
            default: throw Error('Unsupported opcode $'+op.toString(16));
        }
    }
}
