// The release's game code, parser, room transitions and bitmap routines run
// from $0901. Intercept the drive, keyboard, scrolling credits and text output.
const SAVES = 376 * 256; // T19, sectors 0..8 contain states, 9 holds names.
class Game extends CPU {
    keys = [];
    text = '';
    sound = [];
    music = [];
    dirty = false;
    constructor() {
        super();
        this.m.set(GAME.subarray(2),0x900);
        this.pc = 0x901;
        this.m[1] = 0x37;
        this.m[0xd012] = 251;
        this.disk = DISK.slice();
        this.disk.fill(32, SAVES + 9*256, SAVES + 10*256);
    }
    write(addr,v) {
        this.m[addr] = v;
        if (addr >= 0xd400 && addr <= 0xd418)
            this.sound.push(this.cycles, addr-0xd400, v);
    }
    offset() {
        const t=this.m[251], s=this.m[252];
        if (t<1 || t>20 || s>=(t<=17 ? 21 : 19)) throw Error('Invalid sector '+t+'/'+s);
        return 256*(Math.min(t-1,17)*21+Math.max(0,t-18)*19+s);
    }
    sector(read) {
        const m=this.m, ptr=m[253]+256*m[254], start=this.offset();
        if (read) {
            m.set(this.disk.subarray(start,start+256),ptr);
        } else {
            if(start<SAVES || start>=SAVES+2560) throw Error('Unexpected disk write');
            this.disk.set(m.subarray(ptr,ptr+256),start);
            this.dirty=true;
        }
        m[255]=0;
        this.carry(false);
        this.ret();
    }
    // Read the return address from the stack without consuming it.
    caller(depth=0) {
        return this.m[257+this.s+depth] | this.m[258+this.s+depth]<<8;
    }
    // Only the end-of-quest call to the shared yes/no routine offers a retry.
    get canRetry() {
        return this.prompt==='line' && this.caller(6)===0x44a9 && this.caller(8)===0x4155;
    }
    command(line) {
        this.text='';
        if (this.prompt==='return') this.keys.push(13);
        else if (this.prompt==='slot') {
            if (!/^[0-9]$/.test(line)) return 'Choose a slot from 1 to 9, or 0 to cancel.';
            if (line!=='0' && this.caller(4)===0x8734 && !this.disk.subarray(SAVES+(Number(line)-1)*256,SAVES+Number(line)*256).some(Boolean))
                return 'That slot is empty.';
            this.keys.push(line.charCodeAt(0));
        } else {
            const input=line.toUpperCase().replace(/[^ -Z]/g,'').slice(0,this.m[0x1d06]);
            this.keys.push(...Array.from(input,c=>c.charCodeAt(0)),13);
        }
        this.prompt=null;
    }
    run(limit=100000) {
        const end=this.cycles+limit, m=this.m;
        while(this.cycles<end) {
            switch(this.pc) {
                // Bound the score playback routine, including its initial SID reset.
                case 0x2095: this.musicStart=this.sound.length; break;
                case 0x20c6: this.music.push([this.musicStart,this.sound.length]); break;
                case 0x9507: case 0x3c09: case 0x4614:
                    this.ret(); continue; // drive init, scrolling logo, flush keyboard
                case 0x952b: this.sector(true); continue;
                case 0x9573: this.sector(false); continue;
                case 0x1e83:
                    // Keep the original display writes for scrolling and animation.
                    if (this.a===95 || this.a===13) this.text+='\n';
                    else if (this.a>=32 && this.a<91) {
                        // The object list repositions the cursor to column 20.
                        const pos=m[0x8c]+256*m[0x8d];
                        if (this.text && !this.text.endsWith('\n') && pos!==this.nextPos)
                            this.text+='\n';
                        this.text+=String.fromCharCode(this.a);
                        this.nextPos=pos+8;
                    }
                    break;
                case 0xffe4:
                    if(this.caller()===0x2d5e) {
                        if (!this.keys.length) {
                            const from=this.caller(2);
                            this.prompt=from===0x3851 ? 'return' : from===0x8848 ? 'slot' : 'line';
                            return 'input';
                        }
                        this.a=this.keys.shift();
                    } else this.a=this.skipMusic ? 32 : 0;
                    this.ret(); continue;
                case 0xffd2: this.ret(); continue;
                case 0x36bd: // The wild ride rotates the entire horse bitmap.
                    if(!m[0x78]) this.horseTurned=!this.horseTurned;
                    break;
                case 0x3775:
                    this.horseTurned=false;
                    this.picture=this.offset();
                    break;
                default:
                    if (this.pc>=0xff00) throw Error('ROM '+this.pc.toString(16));
            }
            this.step();
        }
    }
}
