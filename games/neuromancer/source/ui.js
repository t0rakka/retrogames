const el = selector => document.querySelector(selector);
const canvas = el('canvas');
const ctx = canvas.getContext('2d', {alpha:false});
const image = ctx.createImageData(320,200);
const pixels = new Uint8Array(320*200);
const lamps = document.querySelectorAll('.drive span');
const controls = new Controls();
const saves = [];
const storageKey = n => 'neuromancer.slot.v1.' + n;
let game, running = false, paused = false, lastSide = 0;
let messageUntil = 0, lastTime = 0, elapsed = 0;

function message(text) {
    el('#status').textContent = text;
    messageUntil = performance.now() + 2600;
}

function readSaves() {
    const select = el('select');
    select.add(new Option('Load game…',''));
    for (let i=0; i<slots.length; i++) {
        try {
            const raw = atob(localStorage.getItem(storageKey(i)) || '');
            if (raw.length !== slotSize) continue;
            saves[i] = Uint8Array.from(raw, c => c.charCodeAt(0));
            select.add(new Option('Load slot ' + (i+1), String(i)));
            select.hidden = false;
        } catch { /* Leave unavailable slots empty. */ }
    }
}

function persist(slot) {
    try {
        localStorage.setItem(storageKey(slot), btoa(String.fromCharCode(...saves[slot])));
        message('Saved to slot ' + (slot+1));
    } catch { message('Session only — storage unavailable'); }
}

function paint() {
    render(game,pixels);
    for (let i=0,j=0; i<pixels.length; i++) {
        const color = palette[pixels[i]];
        image.data[j++] = color>>16;
        image.data[j++] = color>>8 & 255;
        image.data[j++] = color & 255;
        image.data[j++] = 255;
    }
    ctx.putImageData(image,0,0);
    if (game.side !== lastSide) {
        lamps.forEach((lamp,i) => lamp.classList.toggle('active', i+1 === game.side));
        lastSide = game.side;
    }
}

function start(slot = -1) {
    game = new Game(el('#name').value.trim() || 'CASE', saves, slot);
    game.onSave = persist;
    game.onMessage = message;
    // Run the real startup and stop at the first page, without advancing it.
    for (let i=0; i<200; i++) {
        game.frame();
        if ((game.pc >= 0x5933 && game.pc < 0x593d) || (game.pc >= 0x57e7 && game.pc <= 0x589d)) break;
    }
    paint();
}

function enter(slot) {
    start(slot);
    el('form').hidden = true;
    el('.tools').hidden = false;
    canvas.focus({preventScroll:true});
    running = true;
    requestAnimationFrame(loop);
}

function loop(now) {
    if (!running) return;
    if (!paused && !document.hidden) {
        elapsed += Math.min(100, now-lastTime);
        try {
            let pad;
            try { pad = navigator.getGamepads?.()[0]; }
            catch { // Controller access may be disabled in an embedded preview.
            }
            while (elapsed >= 20) {
                controls.sample(game,pad);
                game.frame();
                elapsed -= 20;
            }
            paint();
            if (now > messageUntil)
                el('#status').textContent = game.pc >= 0x5933 && game.pc < 0x593d ? 'Click or press Space to continue' : '';
        } catch (error) {
            running = false;
            el('#status').textContent = error.message + ' at $' + game.pc.toString(16);
            return;
        }
    }
    lastTime = now;
    requestAnimationFrame(loop);
}

el('form').onsubmit = e => { e.preventDefault(); enter(-1); };
el('select').onchange = e => { if (e.target.value) enter(Number(e.target.value)); };
el('#pause').onclick = () => {
    paused = !paused;
    controls.reset();
    el('#pause').textContent = paused ? 'Resume' : 'Pause';
    canvas.focus({preventScroll:true});
};
function tap(key) {
    if (paused) return;
    controls.down(key);
    controls.held.delete(key);
    canvas.focus({preventScroll:true});
}
el('#fire').onclick = () => tap(' ');
el('#disk').onclick = () => tap('d');
window.addEventListener('keydown', e => {
    if (!running || paused || e.altKey || e.ctrlKey || e.metaKey || e.key === 'Tab') return;
    if (e.target.tagName === 'BUTTON' && ['Enter',' '].includes(e.key)) return;
    if (e.key === 'F2') {
        e.preventDefault();
        if (!e.repeat) {
            const fast = game.budget === 18;
            game.speed(fast);
            message(fast ? 'Fast' : 'Original speed');
        }
        return;
    }
    if (e.key.length > 1 && !arrows.includes(e.key) && e.key !== 'Shift' && !(e.key in specialKeys)) return;
    e.preventDefault();
    if (!e.repeat) controls.down(e.key);
});
window.addEventListener('keyup', e => controls.held.delete(e.key));
window.addEventListener('blur', () => controls.reset());

function point(e) {
    const r = canvas.getBoundingClientRect();
    const y = Math.floor((e.clientY-r.top)*200/r.height);
    if (y >= game.m[0xab]) game.pointer = {x:Math.floor((e.clientX-r.left)*160/r.width),y};
}
canvas.onpointermove = e => { if (running && !paused && !controls.clickDelay) point(e); };
canvas.onpointerdown = e => {
    if (!running) { el('form').requestSubmit(); return; }
    if (paused || e.button !== 0) return;
    point(e);
    controls.click();
    canvas.focus({preventScroll:true});
};
readSaves();
start();
