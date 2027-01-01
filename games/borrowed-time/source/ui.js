const el = selector => document.querySelector(selector);
const input = el('input'), log = el('#log'), statusLine = el('#status');
const historyLines = [];
const mode = el('#mode'), atlas = new Image();
let cursor = 0, game, timer, bitmap, currentScene, frameOffset;
try {
    const slots = localStorage.getItem(SAVE_KEY);
    if (slots) {
        const saved = decode(slots);
        if (saved.length === story.length-SAVE) story.set(saved,SAVE);
    }
} catch { statusLine.textContent = 'Browser storage unavailable. Saves last until this page closes.'; }

// Compose at the native resolution, then write one backing pixel per display pixel.
const canvas = el('canvas'), size = el('#scale');
const sceneBuffer = canvas.cloneNode();
const source = sceneBuffer.getContext('2d',{willReadFrequently:true});
source.imageSmoothingEnabled = false;
const display = canvas.getContext('2d');
let output;
function fitScene() {
    const ratio = window.devicePixelRatio || 1;
    const available = canvas.parentElement.getBoundingClientRect().width;
    const scale = size.value==='1' ? 1 : Math.max(1,Math.floor(available*ratio/sceneBuffer.width));
    const width = sceneBuffer.width*scale, height = sceneBuffer.height*scale;
    canvas.style.width = width/ratio+'px';
    canvas.style.height = height/ratio+'px';
    if (!output || canvas.width!==width) {
        canvas.width = width;
        canvas.height = height;
        output = display.createImageData(width,height);
        if (bitmap) present();
    }
}
size.onchange = fitScene;
new ResizeObserver(fitScene).observe(canvas.parentElement);
function watchDensity() {
    matchMedia(`(resolution: ${window.devicePixelRatio}dppx)`).addEventListener('change',watchDensity,{once:true});
    fitScene();
}
window.addEventListener('resize',fitScene);
watchDensity();

function present() {
    const pixels = source.getImageData(0,0,sceneBuffer.width,sceneBuffer.height);
    repeatPixels(pixels,output);
    display.putImageData(output,0,0);
}

function paint() {
    if (mode.value==='REMASTER' && atlas.naturalWidth)
        renderRemaster(sceneBuffer,game,atlas,frameOffset);
    else
        render(sceneBuffer,game,mode.value!=='BW',bitmap);
    present();
}
atlas.onload = paint;
atlas.onerror = ()=>{
    mode.lastElementChild.disabled = true;
    if (mode.value==='REMASTER') mode.value = 'COLOR';
    statusLine.textContent = 'Remaster artwork unavailable.';
    paint();
};
atlas.src = ATLAS;

function scene() {
    const anim = game.animationRoom === game.m[256] && !(game.m[0x6e]&128) ? game.animation : 0;
    const key = [game.picture,game.redraw,anim,game.objects,...items.map((_,i)=>game.locationOf(i))].join();
    if (key === currentScene) return;
    currentScene = key;
    clearTimeout(timer);
    frameOffset = 0;
    bitmap = pictureBytes(game.picture);
    if (game.objects) addObjects(bitmap,game);
    paint();
    if (!anim) return;
    const frames = framesFor(anim);
    function schedule(i) {
        if (i===frames.length) {
            if (anim & 128) return;
            i=0;
        }
        timer = setTimeout(()=>{
            frameOffset = frames[i].offset;
            unpack(frameOffset,bitmap);
            paint();
            schedule(i+1);
        },frames[i].delay*80);
    }
    schedule(0);
}

function button(parent,label,fn) {
    const b = document.createElement('button');
    b.textContent = label;
    b.onclick = fn;
    el(parent).append(b);
    return b;
}
function append(word) {
    input.value = (input.value.trim()+' '+word).trim()+' ';
    input.focus();
}
function controls() {
    for (const id of ['#bag','#actions','#choices']) el(id).replaceChildren();
    input.disabled = game.ended;
    log.inert = game.ended || game.prompt!=='command';
    const exits = game.exits();
    for (const direction of directions) {
        const b = el('#'+direction);
        b.disabled = !exits.includes(direction);
        b.title = b.disabled ? direction+' unavailable' : 'Go '+direction.toLowerCase();
    }
    items.forEach((name,i)=>{
        if (!game.locationOf(i)) button('#bag',name,()=>append(name));
    });
    if (game.ended) {
        button('#choices','New game',start);
    } else if (game.prompt==='command') {
        for (const word of ['Look','Wait'])
            button('#actions',word,()=>submit(word));
        for (const word of ['Examine','Take','Open','Use'])
            button('#actions',word+'…',()=>append(word));
    } else {
        const options = game.prompt==='slot' ? '0123456789' : 'YN';
        for (const key of options) {
            const b = button('#choices',key,()=>submit(key));
            if (game.prompt==='slot' && game.m[0x57]&64) b.disabled = !story[SAVE+1+Number(key)*SLOT];
        }
        if (game.prompt==='slot') button('#choices','Cancel',()=>submit('cancel'));
    }
}
const menu = el('#verbs');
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
    el('#target').textContent = target.textContent;
    el('#verbs div').replaceChildren();
    for (const {label,command} of nounActions(noun,game)) {
        const action = button('#verbs div',label,()=>submit(command));
        action.title = command.toUpperCase();
    }
    button('#verbs div','+ Command',()=>{ dismiss(); append(noun); });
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

function write(tag,text) {
    if (!text) return;
    const node = document.createElement(tag);
    if (tag==='p') {
        for (const part of nounParts(text)) {
            if (!part.noun) { node.append(part.text); continue; }
            const clue = document.createElement('button');
            clue.className = 'clue';
            clue.textContent = part.text;
            clue.setAttribute('aria-expanded','false');
            clue.setAttribute('aria-controls','verbs');
            clue.onclick = ()=>choose(clue,part.noun);
            node.append(clue);
        }
        node.normalize();
    } else node.textContent = text;
    log.append(node);
}
function submit(value) {
    dismiss();
    if (game.ended) return;
    const line = value.trim().replace(/ +/g,' ');
    if (!line || /[^ -~]/.test(line) || line.length>110) return;
    statusLine.textContent = '';
    if (game.prompt==='yes/no' && !/^[yn]$/i.test(line)) {
        statusLine.textContent = 'Choose Y or N.'; return;
    }
    if (game.prompt==='slot' && !/^cancel$/i.test(line)) {
        if (!/^\d$/.test(line)) { statusLine.textContent = 'Select a slot from 0 to 9.'; return; }
        const used = story[SAVE+1+Number(line)*SLOT];
        if ((game.m[0x57]&64) && !used) {
            statusLine.textContent = 'Empty slot. Choose a saved game or cancel.'; return;
        }
        if (!(game.m[0x57]&64) && used && !confirm('Overwrite save '+line+'?')) return;
    }
    const direct = /^save game #([0-9])$/i.exec(line);
    if (direct && story[SAVE+1+Number(direct[1])*SLOT] &&
        !confirm('Overwrite save '+direct[1]+'?')) return;
    if (game.prompt==='command') historyLines.push(line);
    cursor = historyLines.length;
    input.value = '';
    const response = game.run(game.prompt==='slot' && /^cancel$/i.test(line) ? 'X' : line);
    write('b','› '+line.toUpperCase());
    write('p',response.startsWith(line.toUpperCase()+'\n') ? response.slice(line.length+1) : response);
    if (game.dirty) {
        try {
            localStorage.setItem(SAVE_KEY,btoa(String.fromCharCode(...story.subarray(SAVE))));
        } catch { statusLine.textContent = 'Save kept in memory only. Browser storage unavailable.'; }
        game.dirty = false;
    }
    controls();
    scene();
    log.scrollTop = log.scrollHeight;
    input.focus();
}
function start() {
    dismiss();
    currentScene = null;
    game = new Game();
    log.replaceChildren();
    input.value = '';
    write('p',game.run());
    controls();
    scene();
    input.focus();
}
for (const direction of directions) {
    el('#'+direction).onclick = ()=>submit(direction);
}
el('form').onsubmit = e=>{ e.preventDefault(); submit(input.value); };
el('#save').onclick = ()=>submit('save game');
el('#load').onclick = ()=>{
    if (game.prompt==='command' && !Array.from({length:10},(_,i)=>story[SAVE+1+i*SLOT]).some(Boolean)) {
        statusLine.textContent = 'No saved games yet.';
        return;
    }
    submit('load game');
};
el('#restart').onclick = ()=>{ if (confirm('Restart the investigation?')) start(); };
mode.onchange = paint;
input.onkeydown = e=>{
    if (e.key==='Tab' && !e.shiftKey) {
        e.preventDefault();
        mode.selectedIndex = (mode.selectedIndex+1)%mode.options.length;
        if (mode.selectedOptions[0].disabled) mode.selectedIndex = 0;
        paint();
    }
    if (e.key==='ArrowUp' || e.key==='ArrowDown') {
        e.preventDefault();
        cursor = Math.max(0, Math.min(historyLines.length,cursor+(e.key==='ArrowUp' ? -1 : 1)));
        input.value = historyLines[cursor] || '';
    }
};
start();
