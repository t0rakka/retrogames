import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const read = (file) => readFileSync(new URL(file, import.meta.url));
const { Adventure, parse, rooms, items, verbs, endings } = runInNewContext(
  read("game.js").toString() + "\n;Belcher",
);
function play(route, lang = 0, g = new Adventure()) {
  for (const command of route.split(";")) {
    const [verb, id] = parse(command, lang);
    assert.notEqual(verb, "unknown", command);
    g.run(verb, id);
    for (const text of [g.description(), g.reply, ...g.here().map((id) => items[id][0])].filter(Boolean)) {
      assert.ok(text[0] && text[1], command);
    }
    for (const id of [...g.here(), ...g.bag]) {
      for (const action of g.actions(id)) {
        assert.ok(verbs[action], action);
        const copy = Object.assign(new Adventure(), structuredClone(g));
        copy.run(action, id);
        assert.ok(copy.reply?.[lang] || copy.end, action + " " + id);
      }
    }
  }
  return g;
}
for (
  const scene of [
    ...Object.keys(rooms),
    "mirror",
    "won",
    "pit",
    "trap",
    "living-empty",
    "shed-empty",
    "kitchen-empty",
  ]
) {
  assert.ok(read("data/" + scene + ".jpg").length > 50000);
}
for (const name of ["royh", "tv", "police", "rustle"]) {
  assert.equal(read("data/" + name + ".wav").toString("ascii", 0, 4), "RIFF");
}
assert.equal(play("mene eteiseen;mene keittiöön").room, "kitchen");
const pit = play("mene vajaan;ota lapio;mene pihalle;kaiva kuoppa");
assert.equal(pit.trap, "pit");
assert.ok(!pit.here().includes("beast"));
play("i;l;kaiva;juota röhkijää;sido röhkijä", 0, pit);
assert.equal(pit.trap, "pit");
assert.equal(pit.sound, "");
play("mene eteiseen", 0, pit);
assert.equal(pit.sound, "rustle");
assert.equal(pit.reply[0], "Pihalta kuuluu omituista rapinaa ja rytkettä.");
play("e", 0, pit);
assert.ok(pit.here().includes("beast"));
play("p", 0, pit);
assert.equal(pit.sound, "");
assert.equal(play("go to the kitchen", 1).room, "yard");
assert.equal(play("enter house;go to the living room", 1).room, "living");
const bareHands = play("kaiva");
assert.equal(bareHands.trap, "none");
assert.match(bareHands.reply[0], /perunan/);
assert.match(bareHands.reply[1], /potato/);
assert.match(endings.won[1][0], /KIITTI VAAN!/);
const menus = new Adventure();
for (const step of "n w glass tap e e rope w s e spade w spade n s glass rope n call".split(" ")) {
  if (step === "call") menus.run("call", "phone");
  else if (items[step]) menus.run(menus.actions(step)[0], step);
  else menus.run("go", step);
}
assert.equal(menus.end, "won");
const gear =
  "mene pohjoiseen;l;ota vesilasi;täytä lasi vedellä;i;i;avaa tv;nouse jakkaralle;irrota köysi;l;mene etelään;i;ota lapio;l;kaiva kuoppa;p;e";
const trapped = play(gear);
assert.equal(trapped.trap, "trapped");
const handsome = play(gear + ";juota röhkijää;sido röhkijä;p;katso peiliin");
assert.equal(handsome.reply[0], "btw. olen aika komea kolli");
assert.equal(handsome.sound, "");
assert.equal(handsome.end, "");
assert.equal(play("look in mirror;call police", 1, handsome).end, "won");
assert.ok(trapped.full && trapped.tv && trapped.has("rope"));
assert.equal(play("täytä lasi").full, false);
assert.equal(play("p;l;ota lasi;i;e;juota röyhtäisijää").trap, "none");
assert.equal(play("p;p;vedä vessa;e;e").room, "yard");
assert.equal(play("p;i;katso jalkapalloa").sound, "tv");
assert.equal(play("p;i;avaa televisio;sulje tv").tv, false);
for (
  const [route, result, sound] of [
    ["p;katso peiliin", "mirror", "royh"],
    [gear + ";juota röhkijää;p;katso peiliin", "mirror", "royh"],
    ["p;soita kytät paikalle", "early", "dialBurp"],
    [gear + ";p;soita poliisille", "early", "dialBurp"],
    [gear + ";juota röhkijää;p;soita poliisille", "early", "dialBurp"],
    [gear + ";sido röyhtäisijä", "burp", "royh"],
    [gear + ";juota röyhtäisijää;köytä röhkijä;p;soita kytät paikalle", "won", "police"],
  ]
) {
  const game = play(route);
  assert.equal(game.end, result, route);
  assert.equal(game.sound, sound);
  assert.ok(endings[result][1][1]);
}
const english = play(
  "east;take shovel;w;dig pit;n;west;take glass;fill glass;e;e;take rope;w;s;give water to belcher;tie him up;n;call police",
  1,
);
assert.equal(english.end, "won");
assert.equal(english.full, false);
assert.ok(!english.has("rope"));
const mixed = play("give water;tie belcher;n;call police", 1, trapped);
assert.equal(mixed.end, "won");
console.log(
  "Passed Finnish, English, mid-game language switch, item menus, TV, sound cues, all three losses and victory.",
);
