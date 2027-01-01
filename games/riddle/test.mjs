import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const load = (name) => readFileSync(new URL(name, import.meta.url), "utf8");
const { Game, rooms, objects, exits } = runInNewContext(
  load("world.js") + "\n" + load("engine.js") + "\n({Game,rooms,objects,exits})",
);
let game = new Game();
function play(commands) {
  for (const cmd of commands.split(";")) {
    const reply = game.command(cmd.trim());
    assert.ok(reply, cmd);
    for (const id of [...game.nearby(), ...game.bag()]) {
      assert.equal(game.resolve(objects[id].name), id);
      for (const verb of game.actions(id)) {
        const copy = new Game(structuredClone(game.state));
        const text = copy.command(verb.includes(" ") ? verb : verb + " " + objects[id].name);
        assert.doesNotMatch(text, /can’t see|Try inspecting|Try a direction/, verb + " " + id);
      }
    }
  }
}
function reload() {
  game = new Game(JSON.parse(JSON.stringify(game.state)));
}
function at(room) {
  assert.equal(game.state.room, room);
}

assert.equal(Object.keys(rooms).length, 20);
for (let i = 0; i < Object.keys(rooms).length / 4; i++) {
  const jpg = readFileSync(new URL("data/art/" + i + ".jpg", import.meta.url));
  assert.equal(jpg.readUInt16BE(0), 0xffd8, "Missing JPEG start marker on sheet " + i);
  assert.equal(jpg.readUInt16BE(jpg.length - 2), 0xffd9, "Truncated JPEG sheet " + i);
}
const sprite = readFileSync(new URL("data/art/bottle.png", import.meta.url));
assert.equal(sprite.subarray(0, 8).toString("hex"), "89504e470d0a1a0a");
assert.equal(sprite.readUInt32BE(16), 154);
assert.equal(sprite.readUInt32BE(20), 81);
assert.equal(sprite[25], 6, "Bottle must be an RGBA PNG");
const unprepared = new Game();
for (const cmd of ["d", "e", "s", "s", "w", "n", "take lantern", "light lantern"]) unprepared.command(cmd);
assert.equal(unprepared.state.lit, false);
for (const [room, paths] of Object.entries(exits)) {
  for (const to of Object.values(paths)) assert.ok(Object.values(exits[to]).includes(room));
}

play("take matches; take desk; open the drawer; close drawer; take matches");
assert.equal(game.bag().length, 0);
play("open desk; inspect matches; take it; drop matches; close drawer; pick up matches; down; eat the apple");
reload();
assert.ok(game.has("matches"));
assert.equal(game.visible("apple"), false);
play("east; e; take closet; open closet; take hammer; w; south; west; climb up; use telescope; d; e; s");
at("beach");
assert.match(game.look(), /Something green/);
play("take bottle");
assert.doesNotMatch(game.look(), /Something green/);
play("n; s");
reload();
assert.ok(game.has("bottle"));
assert.doesNotMatch(game.look(), /Something green/);
play("drop bottle");
assert.equal(game.state.places.bottle, "beach");
assert.match(game.look(), /Something green/);
play("east; n; e; n");
at("falls");
play("w; s; w; take bottle; take map");
assert.ok(!game.has("map"));
for (const command of ["uncork bottle", "pull cork", "take the cork off"]) {
  assert.match(new Game(structuredClone(game.state)).command(command), /Pop!/);
}
assert.match(game.command("open green bottle"), /cork/);
reload();
assert.ok(!game.actions("bottle").includes("close"));
assert.ok(!game.actions("bottle").includes("open"));
assert.match(game.command("close bottle"), /crumbled/);
assert.match(game.command("open bottle"), /Already open/);
assert.ok(game.visible("map"));
play("take map; read it; drop bottle; e; e; use hammer; take key");
assert.ok(game.has("key"));
play("west; north; east; north; west");
at("veil");
play("drop map; south; north; take map; s; w; s; w; w; n; get lamp; light lantern with matches");
assert.ok(game.state.lit);
reload();
play("s; e; e; n; e; n; w; drop lantern; up");
at("shell");
assert.ok(game.has("lantern"));
play("press shell; u; n; turn dial east; e");
at("whale");
play("turn dial to west; e; take chest; drop key; open chest");
assert.ok(!game.visible("gold"));
assert.ok(!game.has("chest"));
play("take key; unlock chest with key; read letter; close chest; open chest; take gold");
assert.ok(game.has("gold"));
reload();
play("w; s; d; e; s; w; s; w; n; n; w; talk to family; report gold");
at("home");
assert.equal(game.state.seen.length, 20);
assert.ok(game.state.reported);
assert.ok(!game.has("gold"));
for (const choice of ["books", "boat"]) {
  const branch = new Game(structuredClone(game.state));
  assert.match(branch.command(choice), /Ada’s bell/);
  assert.ok(branch.state.ending);
}
console.log("Passed all 20 rooms, action menus, blocked paths, inventory, saves and both endings.");
