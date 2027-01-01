const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const build = __dirname + '/../build/';
const html = fs.readFileSync(build + 'mindshadow.html', 'utf8');
assert.equal(html, fs.readFileSync(build + 'site/index.html', 'utf8'));
const context = { atob };
const script = html.match(/<script>([\s\S]*?)<\/script>/)[1];
const ui = fs.readFileSync(__dirname + '/../source/ui.js', 'utf8');
assert.ok(script.endsWith(ui + '\n'));
vm.runInNewContext(script.slice(0, -ui.length - 1), context);
const game = vm.runInNewContext('new Game()', context);
assert.equal(vm.runInNewContext('atob(PRG).length', context), 47566);
assert.equal(game.pc, 2064);
assert.match(game.run(), /beach.*\nYou see a shell/);
assert.equal(game.prompt, 'command');

function picture(memory) {
    const pixels = [];
    context.draw({
        fillRect(x,y) { pixels[y * 160 + x] = this.fillStyle; }
    }, memory);
    assert.equal(pixels.length, 160 * 160);
    assert.ok(new Set(pixels).size >= 3);
    return pixels.join('');
}

// Exercise the actual picture lookup and VIC renderer for every disk record.
// Return directly to the keyboard hook after the picture subroutine.
const records = vm.runInNewContext('PICTURES', context);
const atlas = fs.readFileSync(__dirname+'/../data/remaster.png');
assert.equal(atlas.readUInt32BE(16),3200);
assert.equal(atlas.readUInt32BE(20),1600);
assert.equal(atlas[25],6);
assert.equal(records.length,93);
const probe = Object.create(Object.getPrototypeOf(game));
const roomTable = game.m[0xc2] | game.m[0xc3]<<8;
assert.equal(new Set(game.m.slice(roomTable,roomTable+96)).size,74);
for (let id=1; id<=records.length; id++) {
    Object.assign(probe,game,{m:game.m.slice(),pc:0x3900,a:0,x:id,prompt:undefined});
    // 3900 returns to 4000, which draws the record and returns to 1d59.
    for (const address of [0x1d58,0x3fff]) {
        probe.push(address>>8);
        probe.push(address&255);
    }
    probe.run();
    const end = (probe.a | probe.y<<8) - 0x8400;
    assert.equal(records[id-1][end],255,'end marker '+id);
    assert.ok(records[id-1].length-end<180,'early end '+id);
}
for (const room of [26,41,81]) {
    Object.assign(probe,game,{m:game.m.slice(),pc:0x837,prompt:undefined});
    probe.m[0x3b01] = room;
    probe.m[0x29] = 0;
    const desc = probe.run();
    assert.doesNotMatch(desc,/Missing frame/);
    assert.match(desc, {26:/pirate schooner/,41:/derelict/,81:/room 207/}[room]);
}
const nouns = context.readNouns(game.m);
assert.equal(nouns.get('shell'), 83);
assert.equal(nouns.get('seashell'), nouns.get('shell'));
assert.equal(nouns.get('hut'), 26);
assert.equal(nouns.has('everything'), false);
const shellActions = () => [...context.nounActions('shell', nouns.get('shell'), game.m)];
assert.deepEqual(shellActions(), ['Examine', 'Take']);
const beach = picture(game.m);
const original = game.m.slice();
assert.deepEqual([...game.exits()], ['north', 'east']);
assert.deepEqual(game.m, original);
assert.match(game.run('load'), /Nothing to quickload/);
assert.match(game.run('take shell'), /^a shell taken/);
assert.deepEqual(shellActions(), ['Examine', 'Use', 'Drop']);
assert.match(game.run('save game'), /game is saved/);
assert.match(game.run('north'), /deteriorated hut/);
assert.deepEqual([...game.exits()], ['north', 'east', 'south']);
assert.notEqual(picture(game.m), beach);
assert.match(game.run('go hut'), /old straw/);
assert.deepEqual([...game.exits()], ['south']);
assert.match(game.run('take straw'), /straw taken/);
assert.match(game.run('load'), /beach/);
assert.deepEqual([...game.exits()], ['north', 'east']);
assert.equal(game.run('inventory'), 'You have a shell.');
assert.match(game.run('east'), /cliff/);
const before = game.m.slice();
const next = context.animation(game);
const first = picture(next());
assert.notEqual(first, picture(next()));
assert.deepEqual(game.m, before);
assert.match(game.run('jump'), /try again/);
assert.equal(game.prompt, 'key');
assert.equal(game.yesNo, true);
assert.equal(game.exits().length, 0);
assert.match(game.run('yes'), /Quicksaved/);
assert.equal(game.yesNo, true);
assert.match(game.run('yes'), /beach/);
assert.equal(game.yesNo, false);
assert.match(game.run('quit'), /try again/);
game.run('no');
assert.equal(game.prompt, 'ended');
assert.equal(game.yesNo, false);
console.log('Passed startup, graphics, inventory, navigation, saves, animation, death and restart.');
