// Run the bundled interpreter and bitmap renderer, without a DOM.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const root=__dirname+'/../';
const html=fs.readFileSync(root+'build/dallas-quest.html','utf8');
assert.equal(html,fs.readFileSync(root+'build/site/index.html','utf8'));
const script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const ui=fs.readFileSync(root+'source/ui.js','utf8');
assert.ok(script.endsWith(ui+'\n'));
const {Game,frame,synth,instruments,SAVES,enhanced,pictureTile,PICTURES}=vm.runInThisContext(script.slice(0,-ui.length-1)+'\n({Game,frame,synth,instruments,SAVES,enhanced,pictureTile,PICTURES})');
const disk=fs.readFileSync(root+'data/dallasquest.d64');
function turn(g,cmd) {
    if(cmd!==undefined) assert.equal(g.command(cmd),undefined);
    assert.equal(g.run(100000000),'input');
    return g.text;
}
function start() {
    const g=new Game();
    g.skipMusic=true;
    assert.match(turn(g),/LIVING ROOM/);
    g.skipMusic=false;
    return g;
}
assert.equal(frame(null).pixels.length,320*200);
const g=start();
// Exercise the real disk records and use numbered test tiles to verify sampling.
const atlas={width:1280,data:new Uint8ClampedArray(1280*864*4)};
for(let i=0;i<45;i++) {
    const row=Math.floor(i/5)*96;
    for(let y=row;y<row+96;y++) {
        const pos=(y*1280+i%5*256)*4;
        atlas.data.fill(i+1,pos,pos+256*4);
    }
}
for(let i=0;i<44;i++) {
    const m=g.m.slice();
    m[0x890]=i+1;
    assert.equal(pictureTile({m,picture:PICTURES[i]}),i);
    const rgba=enhanced({...frame(g),tile:i},atlas).rgba;
    assert.equal(rgba[0],i+1);
    assert.equal(rgba.at(-1),i+1);
}
assert.equal(frame(g).tile,0);
const before=frame(g).pixels;
const sheet={width:400,data:new Uint8Array(400*400*4)};
for(let i=0;i<25;i++) {
    sheet.data.set([80+i,0,0,255],4*((Math.floor(i/5)*80+40)*400+i%5*80+40));
}
const objects=g=>frame(g).objects.map(([id])=>id);
assert.deepEqual(objects(g),[0,1]);
const live=enhanced(frame(g),atlas,sheet).rgba;
assert.equal(before.length,256*96);
assert.ok(new Set(before).size>=4);
assert.match(turn(g,'TAKE RIFLE'),/YOU SEE\nBUGLE/);
assert.notDeepEqual(frame(g).pixels,before);
assert.deepEqual(objects(g),[1]);
assert.notDeepEqual(enhanced(frame(g),atlas,sheet).rgba,live);
// Endpoints of the horizontal bugle become its base and mouthpiece.
const brass={width:400,data:new Uint8Array(400*80*4)};
for(const x of [22,56]) brass.data.set([200,100,0,255],4*(39*400+80+x));
const room=start();
const scene=enhanced(frame(room),atlas,brass).rgba;
for(const y of [47,71]) {
    const pos=4*(y*256+10);
    assert.deepEqual([...scene.slice(pos,pos+3)],[161,106,51]);
}
turn(room,'TAKE BUGLE');
assert.deepEqual(objects(room),[0]);
assert.equal(enhanced(frame(room),atlas,brass).rgba[4*(71*256+10)],1);
// The last painted row of each portrait must meet the bottom of the scene.
for(const [location,id,mask,x,lastRow] of [[8,13,62,175,66],[11,14,254,28,65]]) {
    const scene=start();
    scene.picture=PICTURES[location-1];
    scene.m[0x890]=location;
    scene.m[0xd015]=mask;
    assert.deepEqual(objects(scene),[id]);
    const src=(Math.floor(id/5)*80+lastRow)*400+(id%5)*80+40;
    sheet.data.set([200,200,200,255],4*src);
    assert.equal(enhanced(frame(scene),atlas,sheet).rgba[4*(95*256+x)],200);
    scene.m[0xd015]=0;
    assert.deepEqual(objects(scene),[]);
}
const desk=start();
turn(desk,'N');
assert.deepEqual(objects(desk),[]);
turn(desk,'OPEN DESK');
assert.deepEqual(objects(desk),[20,5]);
turn(desk,'TAKE POUCH');
assert.deepEqual(objects(desk),[20]);
const storm=start();
for(const cmd of ['W','LOOK','LOOK']) turn(storm,cmd);
assert.deepEqual(objects(storm),Array(5).fill(22));
turn(storm,'LOOK');
assert.deepEqual(objects(storm),Array(5).fill(24));
assert.equal(storm.canRetry,false);
assert.match(turn(storm,'LOOK'),/TRAMPLED/);
assert.equal(storm.canRetry,true);
assert.match(turn(storm,'Y'),/LIVING ROOM/);
assert.equal(storm.canRetry,false);
turn(storm,'QUIT');
assert.equal(storm.canRetry,false);
assert.match(turn(g,'N'),/DEN\./);
assert.match(turn(g,'LOAD'),/WHICH GAME/);
assert.match(g.command('1'),/empty/);
turn(g,'0');
turn(g,'SAVE');
turn(g,'1');
turn(g,'DESK');
assert.ok(g.dirty);
const restored=start();
restored.disk.set(g.disk.subarray(SAVES,SAVES+2560),SAVES);
assert.match(turn(restored,'LOAD'),/DESK/);
assert.match(turn(restored,'1'),/DEN\./);
assert.match(turn(restored,'INVENTORY'),/RIFLE/);
assert.match(turn(restored,'S'),/LIVING ROOM/);

assert.equal(frame(restored).tile,40); // Sue Ellen has left.
const photo=start();
turn(photo,'LOOK PHOTO');
assert.equal(frame(photo).tile,39);
turn(photo,'SAVE');
assert.equal(frame(photo).tile,-1);
turn(photo,'0');
assert.equal(frame(photo).tile,39);

const intro=new Game();
turn(intro);
assert.ok(intro.sound.length>3000);
const samples=synth(intro.sound,22050);
assert.ok(samples.length>45*22050 && samples.length<60*22050);
assert.equal(intro.music.length,1);
const scored=instruments(intro.sound,22050,intro.music);
assert.equal(samples.length,scored.length);
assert.ok(scored.some(v=>Math.abs(v)>.05));
assert.ok(scored.every(v=>Number.isFinite(v) && Math.abs(v)<=1));
assert.notDeepEqual(scored,samples);
const effect=[0,24,15,2000,4,0];
assert.deepEqual(instruments(effect,22050,[]),synth(effect,22050));
assert.ok(samples.some(v=>Math.abs(v)>.05));
assert.ok(samples.every(v=>Number.isFinite(v) && Math.abs(v)<=1));

// Only the local test reads the supplied disk's late-game save.
function offer() {
    const game=start();
    game.disk.set(disk.subarray(SAVES,SAVES+2560),SAVES);
    turn(game,'LOAD');
    assert.match(turn(game,'8'),/TORCH-LIT CAVE/);
    turn(game,'HEAT EGGS');
    turn(game,'');
    assert.equal(frame(game).tile,-1); // No spoiler while in darkness.
    turn(game,'LIGHT FLASHLIGHT');
    assert.equal(frame(game).tile,33);
    turn(game,'PUT RING');
    assert.equal(frame(game).tile,44);
    assert.deepEqual(objects(game),[19,21]);
    turn(game,'TAKE MAP');
    assert.deepEqual(objects(game),[19]);
    turn(game,'');
    assert.match(game.text,/ACCEPT J.R.'S OFFER/);
    return game;
}
const pit=offer();
turn(pit,'YES');
assert.match(turn(pit,''),/PIT OF WRITHING VIPERS/);
assert.equal(pit.m[0x890],36);
assert.equal(frame(pit).tile,35);
assert.equal(pit.picture,326*256);
assert.deepEqual(pit.disk.slice(328*256,329*256),new Uint8Array(fs.readFileSync(root+'data/track16-sector13.bin')));
assert.equal(new Set(frame(pit).pixels).size,4);
assert.ok(pit.m.slice(0xe160,0xe260).some(Boolean));
assert.ok(pit.m.slice(0xef20,0xf020).some(Boolean));
assert.match(turn(pit,'NO'),/QUEST HAS ENDED/);

const win=offer();
for(const cmd of ['NO','','GIVE MAP','','','','']) turn(win,cmd);
assert.match(win.text,/CONGRATULATIONS/);
assert.equal(win.picture,395*256);
console.log('Passed atlas, darkness, statue, intro, sprites, parser, save/load, picture 36 and winning branch.');
