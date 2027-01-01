'use strict';
const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root = __dirname + '/..';
const html = fs.readFileSync(root+'/build/neuromancer.html','utf8');
assert.equal(html, fs.readFileSync(root+'/build/site/index.html','utf8'));
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const ui = fs.readFileSync(root+'/source/ui.js','utf8');
assert.ok(script.endsWith(ui+'\n'));
const {Game,Controls,render,disks,block,offset} = vm.runInNewContext(
    script.slice(0,-ui.length-1)+';({Game,Controls,render,disks,block,offset})', {atob});
assert.equal(disks.length,4);
assert.ok(disks[0].subarray(0x4600,0x6a00).every(b=>!b));
assert.equal(offset(18,0),0x16500);
assert.throws(()=>block(1,1,21));
const saves = [];
const controls = new Controls();
let game = new Game('Molly',saves);
const m = game.m;
const page = () => game.pc >= 0x5933 && game.pc < 0x593d;
const menu = () => game.pc >= 0x57e7 && game.pc < 0x5860;
const main = () => menu() && game.m[0x6a] === 0;
function run(frames) {
    for (let i=0; i<frames; i++) {
        controls.sample(game);
        game.frame();
    }
}
function until(test) {
    for (let i=0; i<350; i++) {
        if (test()) return;
        run(1);
    }
    assert.fail('Timed out waiting for '+test+' at $'+game.pc.toString(16));
}
function press(key,frames=1) {
    controls.down(key);
    run(frames);
    controls.held.delete(key);
    run(6);
}
function openingTicks(fast) {
    const probe = new Game('Test');
    probe.speed(fast);
    for (let i=1; i<=200; i++) {
        probe.frame();
        if (probe.pc >= 0x5933 && probe.pc < 0x593d) return i;
    }
    assert.fail('Opening page never appeared');
}
assert.ok(openingTicks(true)*4 < openingTicks(false));
until(page);
assert.equal(game.side,2);
assert.equal(Buffer.from(m.slice(0xc320,0xc325)).toString(),'MOLLY');
const pixels = new Uint8Array(64000);
render(game,pixels);
assert.ok(new Set(pixels).size >= 12);
for (let i=0; i<5; i++) {
    until(page);
    press(' ');
}
until(main);
// Move and click in a single event during different phases of menu scanning.
const original = game;
for (let delay=0; delay<12; delay++) {
    game = Object.assign(new Game('Test'), original, {m:original.m.slice()});
    run(delay);
    game.pointer = {x:36,y:173};
    controls.click();
    until(()=>menu() && game.m[0x6a]===1 && game.m[0x6d]===0xd3);
}
game = original;
const x = m[0x37];
controls.down('Shift');
press('ArrowRight',8);
controls.held.delete('Shift');
assert.ok(m[0x37]>x);
game.pointer = {x:36,y:173};
controls.click();
until(()=>menu() && m[0x6a]===1 && m[0x6d]===0xd3);
press('s');
until(()=>menu() && m[0x6d]===0xed);
press('1');
until(()=>saves[0]);
assert.equal(saves[0].length,0x8fd);
until(main);
assert.equal(game.side,1);
press('ArrowRight',315);
assert.ok(m[0xc331]>=112);
controls.down('ArrowDown');
until(()=>m[0xc330]===1);
controls.reset();
until(()=>game.side===2);
game = new Game('',saves,0);
until(main);
assert.equal(game.m[0xc330],0);
assert.equal(game.m[0xc331],60);
assert.equal(game.side,2);

// Exercise a later room via its table index, independently of story progression.
game = new Game('Test');
game.m[0xc330] = 40;
until(page);
assert.equal(game.side,3);
// Directly invoke the disk entry point for the side-four overlay, including
// the JMP vector and the game's own overlay ID. No cyberspace gameplay implied.
game = new Game('Test');
game.m[0xfe]=0;
game.m[0xff]=0x74;
game.a=4;
game.x=1;
game.y=0;
game.transfer(false);
assert.deepEqual([...game.m.slice(0x7400,0x7404)],[0x4c,0x2f,0x74,2]);
assert.equal(game.m[0xbc],0x34);
console.log('Passed boot, five pages, pointer, save, movement, room change, restore and four-side reads.');
