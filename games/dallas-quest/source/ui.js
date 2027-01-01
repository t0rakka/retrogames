const $=s=>document.querySelector(s);
const canvas=$('canvas'), input=$('input'), log=$('#log');
const player=new AudioPlayer();
const storageKey='dallas-quest.saves.v1';
let game, enabled=true, image=frame(null), playing=false;
const mode=$('#mode'), modeKey='dallas-quest.visuals';
let scenes, cover, objects;
try { if(localStorage.getItem(modeKey)==='classic') mode.value='classic'; } catch {}
function refresh() {
    const display=mode.value==='remaster' ? enhanced(image,game ? scenes : cover,objects) : image;
    present(canvas,display,$('#scale').value==='native');
}
mode.onchange=()=>{
    player.select(mode.value==='remaster');
    try { localStorage.setItem(modeKey,mode.value); } catch {}
    refresh();
};
async function readAtlas(url) {
    const img=new Image();
    img.src=url;
    await img.decode();
    const surface=document.createElement('canvas');
    surface.width=img.naturalWidth;
    surface.height=img.naturalHeight;
    const ctx=surface.getContext('2d');
    ctx.drawImage(img,0,0);
    return ctx.getImageData(0,0,surface.width,surface.height);
}
Promise.all([readAtlas(REMASTER),readAtlas(COVER),readAtlas(OBJECTS)]).then(images=>{
    [scenes,cover,objects]=images;
    refresh();
}).catch(()=>{
    mode.value='classic';
    mode.options[0].disabled=true;
    error('Remastered art could not load. Classic graphics are available.');
    refresh();
});
new ResizeObserver(refresh).observe($('#scene'));
window.addEventListener('resize',refresh);
$('#scale').onchange=refresh;
refresh();

function error(message) { $('#status').textContent=message; }
function audio() {
    if (!enabled) return;
    try { player.enable().catch(()=>error('Audio unavailable.')); }
    catch { error('Audio unavailable.'); }
}
function stopTheme() {
    playing=false;
    player.stop();
    $('#theme').textContent='Play intro music';
}
$('#theme').onclick=()=>{
    if(playing) return stopTheme();
    audio();
    const intro=new Game();
    if(!intro.run(80000000)) return error('Intro timed out.');
    playing=true;
    $('#theme').textContent='Stop music';
    player.play(intro.sound,intro.music,mode.value==='remaster',stopTheme);
};
$('#sound').onclick=()=>{
    enabled=!enabled;
    $('#sound').textContent=enabled ? 'Sound on' : 'Sound off';
    $('#sound').setAttribute('aria-pressed',String(enabled));
    $('#theme').disabled=!enabled;
    if(!enabled) stopTheme();
    else audio();
};
function append(text,cls='') {
    const p=document.createElement('p');
    p.className=cls;
    p.textContent=text;
    log.append(p);
}
// Reflow fixed-width prose while keeping the short inventory rows separate.
function prose(text) {
    return text.split('\n\n').map(paragraph=>{
        const lines=paragraph.split('\n');
        if (/^(YOU SEE|YOU ARE CARRYING)/.test(paragraph)) return paragraph;
        if (lines[0].startsWith('>####')) return 'THE DALLAS QUEST';
        return lines.map((line,i)=>{
            if (!i) return line;
            const prev=lines[i-1];
            if (prev.endsWith('-')) return line;
            return (prev.length>=27 && !/[.!?]$/.test(prev) ? ' ' : '\n')+line;
        }).join('');
    }).join('\n\n');
}
function advance(line) {
    error('');
    const was=game.prompt, retrying=game.canRetry;
    if(was) {
        const warning=game.command(line);
        if(warning) return error(warning);
        if(was!=='return' && !retrying) append('› '+line.toUpperCase(),'cmd');
    }
    input.value='';
    if(!game.run(100000000)) throw Error('Game did not reach a prompt');
    if(game.dirty) {
        try {
            localStorage.setItem(storageKey,btoa(String.fromCharCode(...game.disk.slice(SAVES,SAVES+2560))));
        } catch { error('Storage unavailable. Saves will last only in this tab.'); }
        game.dirty=false;
    }
    const events=game.sound.splice(0), spans=game.music.splice(0);
    if(was && enabled && events.length>9) player.play(events,spans,mode.value==='remaster');
    image=frame(game);
    refresh();
    let text=game.text;
    if(was && was!=='return') text=text.replace(/^[^\n]*\n/,'');
    text=text.trim().replace(/\n{3,}/g,'\n\n').replace(/\n +\(PRESS RETURN\)$/,'').trim();
    if(game.prompt==='return' && game.caller(4)===0x428c) text='THE END';
    if(game.prompt!=='slot') {
        text=prose(text.replace(/^ +/gm,'').replace(/\n?WELL\?$/,'').trim());
    }
    if(game.canRetry) text=text.replace(/\s*CARE TO (?:TO )?TRY AGAIN\?$/,'');
    if(text) append(text,game.prompt==='slot' ? 'slots' : '');
    log.scrollTop=log.scrollHeight;
    const more=game.prompt==='return';
    input.hidden=more;
    input.maxLength=game.prompt==='slot' ? 1 : game.m[0x1d06];
    input.placeholder=game.prompt==='slot' ? 'Slot number' : game.caller(4)===0x86d7 ? 'Save name' : 'Enter a command';
    $('#send').textContent=more ? 'Continue ↵' : 'Enter';
    for(const button of document.querySelectorAll('[data-go]')) {
        const dir={N:0,S:1,E:2,W:3}[button.dataset.go];
        button.disabled=game.prompt!=='line' || game.caller(4)!==0x1d90 || game.caller(6)===0x44a9 ||
            (dir!==undefined && !game.m[0x6241+4*game.m[0x890]+dir]);
    }
    if(game.canRetry) return showChoices();
    if(matchMedia('(pointer:fine)').matches) (more ? $('#send') : input).focus({preventScroll:true});
}
function submit(line) {
    audio();
    try { advance(line); }
    catch(e) { error('Game stopped. '+e.message); console.error(e); }
}
$('#start').onclick=()=>{
    stopTheme();
    const saves=game?.disk.subarray(SAVES,SAVES+2560);
    game=new Game();
    game.skipMusic=true;
    if(saves) game.disk.set(saves,SAVES);
    else try {
        const data=atob(localStorage.getItem(storageKey)||'');
        if(data.length===2560) game.disk.set(Uint8Array.from(data,c=>c.charCodeAt(0)),SAVES);
    } catch { /* The in-memory drive also works without storage. */ }
    $('#intro').hidden=true;
    $('#play').hidden=$('.actions').hidden=$('#restart').hidden=false;
    canvas.setAttribute('aria-label','Current Dallas Quest scene');
    log.replaceChildren();
    submit();
    game.skipMusic=false;
};
function showChoices(open=true) {
    const retry=game.canRetry;
    $('#choices').hidden=!open;
    $('form').hidden=$('.actions').hidden=$('#restart').hidden=open;
    $('#warning').hidden=retry;
    $('#again').textContent=retry ? 'Try again ↵' : 'Restart';
    $('#cancel').textContent=retry ? 'End game' : 'Keep playing';
    $('#restore').hidden=!retry || !game.disk.subarray(SAVES,SAVES+9*256).some(Boolean);
    if(open) $(retry ? '#again' : '#cancel').focus();
    else (input.hidden ? $('#send') : input).focus();
}
function retryGame() {
    showChoices(false);
    log.replaceChildren();
    submit('Y');
}
$('#restart').onclick=()=>showChoices();
$('#again').onclick=()=>{
    if(game.canRetry) return retryGame();
    showChoices(false);
    $('#start').click();
};
$('#restore').onclick=()=>{
    retryGame();
    submit('LOAD');
};
$('#cancel').onclick=()=>{
    showChoices(false);
    if(game.canRetry) submit('N');
};
$('form').onsubmit=e=>{ e.preventDefault(); submit(input.value.trim()); };
for(const button of document.querySelectorAll('[data-go]')) button.onclick=()=>submit(button.dataset.go);
window.addEventListener('keydown',e=>{
    if(e.altKey || e.ctrlKey || e.metaKey) return;
    if(!$('#choices').hidden) {
        if(e.target.matches('select')) return;
        const key=e.key.toLowerCase();
        if(!game.canRetry && key==='escape') $('#cancel').click();
        else if(game.canRetry && key==='y') $('#again').click();
        else if(game.canRetry && key==='n') $('#cancel').click();
        else if(game.canRetry && key==='enter' && !e.target.matches('button')) $('#again').click();
        else return;
        e.preventDefault();
        return;
    }
    if(e.target.matches('button,select')) return;
    if(!game && e.key==='Enter') { e.preventDefault(); $('#start').click(); }
    else if(game && game.prompt==='return' && e.key==='Enter') { e.preventDefault(); submit(''); }
});
