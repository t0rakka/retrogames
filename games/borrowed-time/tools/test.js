// Run after tools/build.py with Node 18 or newer.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const html = fs.readFileSync(__dirname+'/../build/borrowed-time.html','utf8');
assert.equal(fs.readFileSync(__dirname+'/../build/site/index.html','utf8'), html,
    'The hosted and offline games must match');
// Use a fixed host random byte to make the phone ring on turn one.
Math.random = () => 42/256;
const core = html.split('<script>')[1].split('const el = selector')[0];
const { ATLAS, repeatPixels, renderRemaster, overlayTiles, Game, pictures, pictureBytes, framesFor, story, SAVE, SLOT, addObjects, render, nounParts, nounActions } =
    new Function(core+';return {ATLAS,repeatPixels,renderRemaster,overlayTiles,Game,pictures,pictureBytes,framesFor,story,SAVE,SLOT,addObjects,render,nounParts,nounActions}')();

const sample = {width:2,height:2,data:Uint8ClampedArray.from({length:16},(_,i)=>i*17)};
for (const scale of [1,2,3,5]) {
    const out = {width:2*scale,height:2*scale,data:new Uint8ClampedArray(16*scale*scale)};
    repeatPixels(sample,out);
    for (let y=0; y<out.height; y++) for (let x=0; x<out.width; x++) {
        const from = 4*(Math.floor(y/scale)*2+Math.floor(x/scale));
        const to = 4*(y*out.width+x);
        assert.deepEqual(out.data.slice(to,to+4),sample.data.slice(from,from+4));
    }
}

const png = fs.readFileSync(__dirname+'/../data/remaster.png');
assert.equal(ATLAS,'data:image/png;base64,'+png.toString('base64'));
assert.equal(png.readUInt32BE(16),9*184);
assert.equal(png.readUInt32BE(20),17*112);
assert.equal(png[25],6,'atlas must be RGBA');
assert.equal(overlayTiles.size,73);
const draws = [];
const canvas = {getContext:()=>({drawImage:(_, ...rect)=>draws.push(rect)})};
renderRemaster(canvas,{
    picture:pictures[71],objects:true,m:{256:1},locationOf:i=>i===21?1:0
},null,framesFor(16).at(-1).offset);
assert.deepEqual(draws,[
    [8*184,7*112,184,112,0,0,184,112],
    [0,16*112,184,112,0,0,184,112],
    [184+21*40,16*112,40,28,96,84,40,28]
]);

assert.equal(new Set(pictures).size,72);
for (let i=0; i<72; i++) {
    const bytes = pictureBytes(pictures[i]);
    assert.ok(bytes.some(Boolean));
    const ctx = {
        createImageData: (w,h)=>({data:new Uint8ClampedArray(w*h*4)}),
        putImageData: im => assert.ok(im.data.some((v,i)=>i%4!==3 && v))
    };
    for (const mode of [true,false]) render({getContext:()=>ctx},{picture:pictures[i]},mode,bytes);
}
for (let i=1;i<=16;i++) assert.ok(framesFor(i).length);
for (let i=0;i<22;i++) {
    const bytes = new Uint8Array(23*112);
    addObjects(bytes,{m:{256:1},locationOf:j=>i===j?1:0});
    assert.ok(bytes.some(Boolean),'missing object '+i);
}
const detective = new Game();
const opening = detective.run();
const links = text=>nounParts(text).filter(part=>part.noun).map(part=>part.noun);
assert.deepEqual(links(opening),['office','desk']);
assert.deepEqual(links("A man's shadow. Iris Spencer can see the window washer."),['man','shadow','iris','washer']);
assert.deepEqual(links('The personal check is in the lower drawer.'),['check','drawer']);
assert.deepEqual(links('Phone, telephone, receiver.'),['phone','telephone','receiver']);
assert.equal(nounParts(opening).map(part=>part.text).join(''),opening);
function act(noun,label) {
    const action = nounActions(noun,detective).find(a=>a.label===label);
    assert.ok(action,label+' '+noun);
    return detective.run(action.command);
}
assert.match(act('desk','Examine'),/lower drawer/);
assert.match(act('phone','Answer'),/shadow/);
assert.match(act('drawer','Open'),/personal check/);
assert.match(act('check','Read'),/overdue/);
assert.match(act('check','Take'),/taken/);
assert.ok(!nounActions('check',detective).some(a=>a.label==='Take'));
assert.match(act('window','Examine'),/window washer/);
assert.match(act('washer','Talk to'),/nods back/);

const walk = new Game();
walk.run();
const before = walk.m.slice();
const saves = story.slice(SAVE);
const random = Math.random;
Math.random = () => { throw Error('Compass consumed a random draw'); };
assert.deepEqual(walk.exits(),['East']);
assert.deepEqual(walk.m,before);
assert.deepEqual(story.slice(SAVE),saves);
Math.random = random;
walk.run('east');
assert.deepEqual(walk.exits(),['East','West','Down']);
walk.run('east');
assert.deepEqual(walk.exits(),['East','South','West','Up']);
walk.run('east');
assert.deepEqual(walk.exits(),['North','Down']);
walk.run('down');
assert.deepEqual(walk.exits(),['North']);
walk.run('save game');
assert.deepEqual(walk.exits(),[]);

const fresh = new Game();
fresh.run();
assert.match(fresh.run('load game #3'),/Empty save slot/);
assert.equal(fresh.m[256],1);
for (let slot=0;slot<10;slot++) {
    const g = new Game();
    assert.match(g.run(),/shoeheels/);
    assert.match(g.run('look'),/phone is ringing/);
    assert.equal(g.animation,129);
    assert.match(g.run('answer phone'),/Sam, they want you dead/);
    assert.match(g.run('inventory'),/wallet, a gun/);
    assert.match(g.run('save game'),/Which game/);
    assert.match(g.run(String(slot)),/game is saved/);
    assert.equal(story[SAVE+1+slot*SLOT],1);
    assert.match(g.run('east'),/Iris/);
    assert.equal(g.animation,2);
    assert.match(g.run('east'),/alley/);
    assert.match(g.run('east'),/Dixie Arms/);
    assert.equal(g.picture,pictures[3]);
    g.run('load game');
    assert.match(g.run(String(slot)),/shoeheels/);
    assert.equal(g.picture,pictures[0]);
}
const g = new Game();
g.run();
g.run('east'); g.run('east'); g.run('north');
assert.equal(g.picture,pictures[71]);
assert.match(g.run('wait'),/try again/);
assert.deepEqual(g.exits(),[]);
assert.match(g.run('Y'),/shoeheels/);
assert.deepEqual(g.exits(),['East']);
g.run('load game');
g.run('X');
assert.equal(g.prompt,'command');
console.log('Passed picture, animation, item, compass, noun actions, command, save/load, death and restart checks.');
