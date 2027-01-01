// Port 2 controls the pointer. The game also reads O, L, K and : to walk.
const arrows = ['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight'];
const walkKeys = [79, 76, 75, 58];
const specialKeys = {Backspace: 4, Enter: 13, Escape: 0};
class Controls {
    constructor() { this.reset(); }
    reset() {
        this.held = new Set();
        this.queue = [];
        this.clickDelay = this.fire = this.release = this.keyTime = 0;
    }
    click() {
        // Let the game finish scanning the old position and highlight the
        // new target before it sees the joystick fire edge.
        this.clickDelay = 4;
    }
    down(key) {
        this.held.add(key);
        if (key === ' ' && !this.typing) { this.fire = 3; return; }
        const code = specialKeys[key] ?? (/^[ -~]$/.test(key) ? key.toUpperCase().charCodeAt(0) : -1);
        if (code >= 0) this.queue.push(code);
    }
    sample(game, pad) {
        if (this.clickDelay && !--this.clickDelay) this.fire = 3;
        this.typing = game.pc >= 0x5720 && game.pc <= 0x5725;
        const axis = pad?.axes || [];
        const button = i => !!pad?.buttons[i]?.pressed;
        const stick = [axis[1]<-.45, axis[1]>.45, axis[0]<-.45, axis[0]>.45];
        const movePointer = this.held.has('Shift') || game.m[0x6a] !== 0 || !game.m[0x9c];
        let joy = 255, walk = 255;
        for (let i=0; i<4; i++) {
            if (stick[i]) joy &= ~(1<<i);
            if (this.held.has(arrows[i]) || button(12+i)) {
                if (movePointer) joy &= ~(1<<i);
                else walk = walkKeys[i];
            }
        }
        if ((this.held.has(' ') && !this.typing) || this.fire || button(0)) joy &= ~16;
        if (this.fire) this.fire--;
        game.joy = joy;
        if (this.release) {
            this.release--;
            game.key = 255;
        } else {
            if (!this.keyTime && this.queue.length) {
                this.code = this.queue.shift();
                this.keyTime = 3;
            }
            if (this.keyTime) {
                game.key = this.code;
                if (!--this.keyTime) this.release = 2;
            } else game.key = walk;
        }
    }
}
