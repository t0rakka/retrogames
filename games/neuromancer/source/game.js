// The disk loader uses track/sector pairs, not directory entries. It skips
// the block allocation map at 18/0 even when a file spans the boundary.
const tracks = [0, ...Array(17).fill(21), ...Array(7).fill(19), ...Array(6).fill(18), ...Array(5).fill(17)];
const slots = [[4,7], [4,16], [5,4], [5,13]];
const slotSize = 0x8fd;

function offset(track, sector) {
    if (!(track >= 1 && track <= 35 && sector >= 0 && sector < tracks[track]))
        throw Error('Invalid disk address');
    return 256 * (tracks.slice(0, track).reduce((a,b) => a+b, 0) + sector);
}

function block(side, track, sector) {
    const disk = disks[side-1];
    if (!disk) throw Error('Invalid disk side ' + side);
    const start = offset(track, sector);
    const size = disk[start] | disk[start+1] << 8;
    const bam = offset(18, 0);
    const data = start + 2;
    if (start < bam && data + size > bam) {
        const bytes = new Uint8Array(size);
        bytes.set(disk.subarray(data, bam));
        bytes.set(disk.subarray(bam+256, data+size+256), bam-data);
        return bytes;
    }
    if (!size || data + size > disk.length) throw Error('Invalid disk block');
    return disk.subarray(data, data + size);
}

class Game extends CPU {
    key = 255;
    joy = 255;
    side = 1;
    // The VIC uses different sprite pointers and banks above and below the divider.
    bands = [new Uint8Array(48), new Uint8Array(48)];

    constructor(name, saves = [], slot = -1) {
        super();
        this.saves = saves;
        const m = this.m;
        m[1] = 0x35;
        m[0x10016] = 0x18;
        m[0x10011] = 0x27;
        m[0x10d00] = 3;
        // Reproduce the bootstrap's initial RAM layout, starting at its JMP $4300.
        for (const [t,s,dest] of [[1,2,0x4300],[6,19,0xfe00],[3,10,0xb800],
            [3,19,0xc700],[4,1,0xc100],[3,9,0x380],[13,0,0xa400],[32,10,0x8400]]) {
            m.set(block(1,t,s),dest);
        }
        if (slot >= 0) {
            if (saves[slot]?.length !== slotSize) throw Error('Empty save slot');
            m.set(saves[slot], 0xc100);
        } else {
            const text = name.trim().toUpperCase().slice(0,8);
            m.set(Array.from(text, c => c.charCodeAt(0)), 0xc320);
            m[0xc320+text.length] = 0;
        }
        m.set([14,15],0x7f8);
        this.pc = 0x4300;
        this.speed(true);
    }

    speed(fast) {
        // Keep raster interrupts and game time at 50 Hz. Shorten movement
        // and menu delays separately from the work done on each scanline.
        this.budget = fast ? 90 : 18;
        this.m[0x48db] = fast ? 3 : 7;
        for (const address of [0x5880, 0x5888, 0x5890]) this.m[address] = fast ? 1 : 6;
    }

    transfer(write) {
        // Side can be a number or an ASCII digit. Remember the active side
        // because the game's overlay selector consults $BC on the next load.
        const side = this.a & 15, dest = this.indirect(0xfe);
        const slot = side === 1 ? slots.findIndex(([t,s]) => t === this.x && s === this.y) : -1;
        if (write) {
            if (slot < 0 || dest !== 0xc100 || this.indirect(0xfc) !== dest + slotSize)
                throw Error('Unexpected save destination');
            this.saves[slot] = this.m.slice(dest, dest + slotSize);
            this.onSave?.(slot);
        } else {
            const bytes = slot < 0 ? block(side, this.x, this.y) : this.saves[slot];
            if (!bytes) {
                this.onMessage?.('Slot ' + (slot+1) + ' is empty.');
                this.ret();
                this.pc = 0x51e0; // Close the disk menu without reloading the room.
                return;
            }
            if (dest + bytes.length > 65536) throw Error('Load exceeds RAM');
            this.m.set(bytes,dest);
        }
        this.side = side;
        this.m[0xbc] = 48 + side;
        this.carry(false);
        this.ret();
    }

    // One video frame has two raster interrupts. Model scanline waits in
    // instruction budgets rather than attempting cycle-accurate VIC timing.
    frame() {
        this.raster(22,160);
        this.raster(182,152);
    }

    raster(first, lines) {
        const m = this.m;
        if (!(this.p & 4)) {
            this.push(this.pc >> 8);
            this.push(this.pc);
            this.push(this.p);
            this.p |= 4;
            m[0x10019] = 1;
            this.pc = m[65534] | m[65535] << 8;
        }
        for (let i=0; i<lines*this.budget; i++) {
            m[0x10012] = (first + (i/this.budget|0)) % 312;
            switch (this.pc) {
                case 0x4bec: case 0x4bee:
                    this.transfer(this.pc === 0x4bee);
                    continue;
                case 0x4e84: // Return the same character codes as the keyboard scan.
                    m[0x40] = this.key;
                    this.ret();
                    continue;
                case 0x4ee6: // Active-low joystick on CIA port A.
                    m[0x10c00] = this.joy;
                    if (this.pointer && m[0x9c]) {
                        this.x = Math.max(0, Math.min(159, this.pointer.x));
                        this.y = Math.max(m[0xab], Math.min(191, this.pointer.y));
                        this.pointer = null;
                    }
                    break;
                case 0x4e65: {
                    const band = m[0x4cf3] ^ 1;
                    this.bands[band].set(m.subarray(0x10000,0x10030));
                    break;
                }
                case 0x8400: // Silent preview. Skip the SID player.
                    this.ret();
                    continue;
            }
            this.step();
        }
    }
}
