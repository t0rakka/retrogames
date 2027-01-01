const game = new Game();
const canvas = document.querySelector('canvas');
const mode = document.querySelector('#mode'), size = document.querySelector('#scale');
const atlas = new Image();
const buffer = canvas.cloneNode();
const ctx = buffer.getContext('2d',{willReadFrequently:true});
const display = canvas.getContext('2d');
const original = document.createElement('canvas');
original.width = original.height = 160;
const vic = original.getContext('2d');
ctx.imageSmoothingEnabled = false;
let output, currentMemory, tick = 0;

function present() {
    const input = ctx.getImageData(0,0,320,160);
    const scale = canvas.width/320;
    if (scale === 1) return display.putImageData(input,0,0);
    const src = new Uint32Array(input.data.buffer);
    const dst = new Uint32Array(output.data.buffer);
    let pos = 0;
    for (let y=0; y<160; y++) {
        const row = pos;
        for (let x=0; x<320; x++) {
            const pixel = src[y*320+x];
            for (let n=0; n<scale; n++) dst[pos++] = pixel;
        }
        for (let n=1; n<scale; n++) {
            dst.copyWithin(pos,row,row+canvas.width);
            pos += canvas.width;
        }
    }
    display.putImageData(output,0,0);
}

function fitScene() {
    const ratio = window.devicePixelRatio || 1;
    const available = canvas.parentElement.getBoundingClientRect().width;
    const scale = size.value==='1' ? 1 : Math.max(1,Math.floor(available*ratio/320));
    canvas.style.width = 320*scale/ratio+'px';
    canvas.style.height = 160*scale/ratio+'px';
    if (!output || canvas.width!==320*scale) {
        canvas.width = 320*scale;
        canvas.height = 160*scale;
        output = display.createImageData(canvas.width,canvas.height);
        present();
    }
}
function watchDensity() {
    matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`).addEventListener('change',watchDensity,{once:true});
    fitScene();
}
watchDensity();
new ResizeObserver(fitScene).observe(canvas.parentElement);
window.addEventListener('resize',fitScene);
size.onchange = fitScene;

function paint() {
    const m = currentMemory;
    if (!m) return;
    const id = m[0x29];
    if (mode.value==='remaster' && atlas.naturalWidth && id>=1 && id<=93) {
        const tile = id-1;
        ctx.drawImage(atlas,tile%10*320,Math.floor(tile/10)*160,320,160,0,0,320,160);
        // Keep the original three idle sequences moving over the new backgrounds.
        if (id===11 && m[0x8002]===2) {
            for (let i=0; i<3; i++) {
                const x = 2*m[0x82e2+i], y = m[0x82e5+i];
                const wings = [2,1,0,-1,0,1][m[0x7d]%6];
                for (let j=-7; j<=7; j++) {
                    const dy = Math.round(Math.abs(j)*wings/7+Math.sin(Math.abs(j)*Math.PI/7));
                    ctx.fillStyle = '#204875';
                    ctx.fillRect(x+j,y-dy+1,1,1);
                    ctx.fillStyle = '#fff9e2';
                    ctx.fillRect(x+j,y-dy,1,1);
                }
            }
        } else if ((id===2 || id===3) && m[0x8002]<2) {
            ctx.fillStyle = '#c9f8ff';
            for (let i=0; i<25; i++) {
                const x = 259+(17*i+Math.floor(tick/3))%57;
                const y = 85+(13*i)%31;
                const width = Math.round(3*Math.sin(i+tick*0.65));
                if (width>0) ctx.fillRect(x,y,width,1);
            }
        }
    } else {
        draw(vic,m);
        ctx.drawImage(original,0,0,320,160);
    }
    present();
}
function showItems() {
    const bag = document.querySelector('#items');
    bag.replaceChildren();
    if (mode.value!=='remaster') return;
    const m = game.m;
    let p = m[0xc4] | m[0xc5]<<8;
    for (let i=0; i<m[0x4c12]; i++) {
        p++; // item number
        let name = '';
        do { name += String.fromCharCode(m[p]&127); } while (!(m[p++]&128));
        if (m[0x3b44+2*i]!==0) continue;
        const id = m[0x58d6+i]-1;
        const icon = document.createElement('span');
        icon.setAttribute('role','img');
        icon.setAttribute('aria-label',name);
        icon.title = name;
        icon.style.backgroundImage = 'url('+ICONS+')';
        icon.style.backgroundPosition = (-48*(id%5))+'px '+(-48*Math.floor(id/5))+'px';
        bag.append(icon);
    }
}
mode.onchange = () => { showItems(); paint(); };
atlas.onload = paint;
atlas.onerror = () => {
    mode.value = 'original';
    mode.options[0].disabled = true;
    paint();
};
atlas.src = REMASTER;

const log = document.querySelector('#log');
const form = document.querySelector('form');
const input = document.querySelector('input');
const saveKey = 'mindshadow.quicksave.v1';
const commands = [];
let cursor = 0;
let timer;

let nouns;
const choices = document.querySelector('#choices');
function button(selector, label, action) {
    const b = document.createElement('button');
    b.textContent = label;
    b.onclick = action;
    document.querySelector(selector).append(b);
    return b;
}
const menu = document.querySelector('#verbs');
let selected;
function dismiss() {
    menu.hidden = true;
    if (selected) selected.setAttribute('aria-expanded','false');
    selected = null;
}
function choose(target,noun) {
    if (selected===target) { dismiss(); return; }
    dismiss();
    selected = target;
    target.setAttribute('aria-expanded','true');
    document.querySelector('#target').textContent = target.textContent;
    document.querySelector('#verbs div').replaceChildren();
    for (const label of nounActions(noun,nouns.get(noun),game.m)) {
        const command = label+' '+noun;
        const action = button('#verbs div',label,()=>{ play(command); input.focus({preventScroll:true}); });
        action.title = command.toUpperCase();
    }
    button('#verbs div','+ Command',()=>{ dismiss(); input.value=(input.value.trim()+' '+noun).trim()+' '; input.focus(); });
    menu.hidden = false;
    placeMenu();
    menu.querySelector('button').focus({preventScroll:true});
}
function placeMenu() {
    if (!selected) return;
    const rect = selected.getBoundingClientRect();
    const width = menu.offsetWidth, height = menu.offsetHeight;
    const left = rect.left+(rect.width-width)/2;
    const top = rect.bottom+height+14 < innerHeight ? rect.bottom+6 : rect.top-height-6;
    menu.style.left = Math.max(8,Math.min(innerWidth-width-8,left))+'px';
    menu.style.top = Math.max(8,top)+'px';
}
document.addEventListener('pointerdown',e=>{
    if (!menu.contains(e.target) && e.target!==selected) dismiss();
});
document.addEventListener('focusin',e=>{
    if (!menu.contains(e.target) && e.target!==selected) dismiss();
});
document.addEventListener('keydown',e=>{
    if (selected && e.key==='Escape') {
        selected.focus({preventScroll:true});
        dismiss();
    }
});
log.addEventListener('scroll',dismiss);
window.addEventListener('resize',placeMenu);
window.addEventListener('scroll',dismiss);

function print(text, style = '') {
    if (!text) return;
    const p = document.createElement('p');
    p.className = style;
    if (!nouns && game.prompt) nouns = readNouns(game.m);
    for (const part of text.split(/(\b[a-z]+(?:-[a-z]+)*\b)/gi)) {
        const noun = part.toLowerCase();
        if (style || !nouns?.has(noun)) {
            p.append(part);
            continue;
        }
        const clue = document.createElement('button');
        clue.className = 'clue';
        clue.textContent = part;
        clue.setAttribute('aria-expanded','false');
        clue.setAttribute('aria-controls','verbs');
        clue.onclick = () => choose(clue, noun);
        p.append(clue);
    }
    log.append(p);
    log.scrollTop = log.scrollHeight;
}

function play(line) {
    dismiss();
    if (game.prompt === 'ended') return location.reload();
    line = line.trim();
    if (game.yesNo && !/^(y(es)?|no?)$/i.test(line)) {
        input.value = '';
        input.focus();
        return;
    }
    if (game.prompt === 'key') line = line[0] || ' ';
    if (line) {
        print('› ' + line, 'command');
        commands.push(line);
        cursor = commands.length;
    }
    const before = game.m.slice();
    const state = {...game, m: before};
    try {
        print(game.run(line));
    } catch (error) {
        Object.assign(game, state);
        print(error.message);
        return;
    }
    // The native quicksave routine copies one page of state to $0300.
    if (!line) {
        try {
            const saved = atob(localStorage.getItem(saveKey) || '');
            if (saved.length === 256 && saved.charCodeAt(0) === 2)
                game.m.set(Uint8Array.from(saved, c => c.charCodeAt(0)), 0x300);
        } catch { print('Browser save unavailable. Saves last for this session.'); }
    } else if (game.m.subarray(0x300,0x400).some((b,i) => b !== before[0x300+i])) {
        try {
            localStorage.setItem(saveKey, btoa(String.fromCharCode(...game.m.subarray(0x300,0x400))));
        } catch { print('Saved for this session only.'); }
    }
    showItems();
    currentMemory = game.m;
    tick = 0;
    paint();
    clearInterval(timer);
    const next = animation(game);
    if (next && !matchMedia("(prefers-reduced-motion: reduce)").matches) {
        timer = setInterval(() => {
            if (document.hidden) return;
            try { currentMemory = next(); tick++; paint(); }
            catch (error) { clearInterval(timer); console.warn(error); }
        }, 150);
    }
    input.value = '';
    choices.hidden = !game.yesNo;
    log.querySelectorAll('.clue').forEach(b => b.disabled = game.prompt !== 'command');
    input.placeholder = game.yesNo ? 'Choose Y or N…' : game.prompt === 'key' ? 'Type a key…' : 'Type a command…';
    input.hidden = game.prompt === 'ended';
    form.querySelector('button').textContent = input.hidden ? 'Restart' : 'Enter ↵';
    const exits = game.exits();
    document.querySelectorAll('[data-cmd]').forEach(b => {
        b.disabled = b.closest('#compass') ? !exits.includes(b.dataset.cmd) : game.prompt !== 'command';
    });
}

form.onsubmit = event => {
    event.preventDefault();
    if (input.value.trim() || game.prompt !== 'command') play(input.value);
};
input.onkeydown = event => {
    if (!['ArrowUp','ArrowDown'].includes(event.key)) return;
    event.preventDefault();
    cursor = Math.max(0, Math.min(commands.length, cursor + (event.key === 'ArrowUp' ? -1 : 1)));
    input.value = commands[cursor] || '';
};
document.querySelectorAll('[data-cmd]').forEach(b => b.onclick = () => {
    play(b.dataset.cmd);
    input.focus({preventScroll:true});
});
choices.querySelectorAll('button').forEach(b => b.onclick = () => {
    play(b.dataset.answer);
    if (input.hidden) form.querySelector('button').focus();
    else input.focus({preventScroll:true});
});
play('');
