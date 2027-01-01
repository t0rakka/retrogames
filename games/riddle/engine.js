const directions = ["north", "east", "south", "west", "up", "down"];
const dark = new Set(["shell", "stair", "whale", "vault"]);
const synonyms = {
  x: "inspect",
  examine: "inspect",
  search: "inspect",
  get: "take",
  grab: "take",
  light: "use",
  strike: "use",
  ignite: "use",
  pry: "use",
  pull: "use",
  unlock: "use",
  push: "press",
  read: "inspect",
  i: "inventory",
  inv: "inventory",
  l: "look",
  walk: "go",
  move: "go",
  climb: "go",
  rotate: "turn",
  set: "turn",
  speak: "talk",
};
function direction(word) {
  return directions.find((d) => word === d || word === d[0]);
}
function parse(text) {
  const clean = text.toLowerCase().replace(/[^a-z0-9 ]/g, " ")
    .replace(/\b(the|a|an|please)\b/g, " ").trim().replace(/\s+/g, " ")
    .replace(/^(?:pull|remove|take off) cork$|^take cork off$/, "open bottle")
    .replace(/^uncork (?:green |glass )?bottle$/, "open bottle")
    .replace(/^pick up /, "take ").replace(/^look (at|in|inside) /, "inspect ")
    .replace(/^put down /, "drop ").replace(/^(talk|speak) to /, "talk ");
  const [first, ...rest] = clean.split(" ");
  if (direction(first) && !rest.length) return { verb: "go", noun: first };
  const verb = Object.hasOwn(synonyms, first) ? synonyms[first] : first;
  const [noun, target] = rest.join(" ").split(/ (?:with|on|to|at|from|using) /);
  return { verb: verb === "look" && noun ? "inspect" : verb, noun, target };
}
function initialState() {
  return {
    room: "attic",
    places: Object.fromEntries(Object.entries(objects).map(([id, o]) => [id, o.place])),
    open: [],
    seen: ["attic"],
    lit: false,
    pressed: false,
    aligned: false,
    unlocked: false,
    reported: false,
    ending: "",
    last: "",
  };
}
globalThis.Game = class Game {
  constructor(state = initialState()) {
    this.state = state;
  }
  has(id) {
    return this.state.places[id] === "bag";
  }
  bag() {
    return Object.keys(objects).filter((id) => this.has(id));
  }
  visible(id) {
    const { places, room, open } = this.state;
    const place = places[id];
    return this.has(id) || place === room || (open.includes(place) && this.visible(place));
  }
  nearby() {
    return Object.keys(objects).filter((id) => !this.has(id) && this.visible(id));
  }
  resolve(word) {
    if (word === "it") return this.visible(this.state.last) ? this.state.last : undefined;
    return Object.keys(objects).find((id) =>
      this.visible(id) &&
      [id, objects[id].name, ...objects[id].aliases].includes(word)
    );
  }
  barrier(to) {
    const s = this.state;
    if (s.room === "falls" && to === "veil" && !s.seen.includes("veil") && !this.has("map")) {
      return "The stones fork under the spray. You need a chart of the crossing. Try Bottle Beach.";
    }
    if (dark.has(to) && (!this.has("lantern") || !s.lit)) {
      return "Pitch black. Bring a lit lantern. Try the boathouse north of the jetty.";
    }
    if (s.room === "shell" && to === "stair" && !s.pressed) {
      return "The grille blocks the steps. Something here must open it.";
    }
    if (s.room === "whale" && to === "vault" && !s.aligned) {
      return "The whale’s door is shut. Solve the riddle on the dial.";
    }
    return "";
  }
  go(dir) {
    const s = this.state;
    const to = exits[s.room][direction(dir)];
    if (!to) return "No path that way. The compass marks your exits.";
    if (this.barrier(to)) return this.barrier(to);
    s.room = to === "kitchen" && this.has("gold") ? "home" : to;
    if (!s.seen.includes(s.room)) s.seen.push(s.room);
    return this.look();
  }
  look() {
    const s = this.state;
    if (s.room === "attic") {
      return "The gull has left you half a snail shell on the sill. The stairs lead down to the kitchen.";
    }
    if (s.room === "beach" && s.places.bottle !== "beach") {
      return "The tide has smoothed away your footprints. The jetty points out to sea in the west. East, pools glimmer between the rocks.";
    }
    if (s.room === "shell" && s.pressed) {
      return "The grille is up. Light from the blue stair glitters in the pool. Daylight lies east, beyond the falls.";
    }
    if (s.room === "whale" && s.aligned) {
      return "The whale guards an open door to the east. From the south comes the hum of the blue stair.";
    }
    if (s.room === "veil" && s.lit) {
      return "The flame holds steady behind glass. West, a passage leads into the cliff. South, the stones lead you back through the falls.";
    }
    return rooms[s.room][1];
  }
  describe(id) {
    const s = this.state;
    if (id === "map") this.illustration = "map";
    if (id === "window" && s.places.bottle !== "beach") {
      return "The gull has gone. A line of white foam curls along the beach.";
    }
    if (id === "plank" && s.places.key !== "hidden") return "The plank hangs by a thread of rust.";
    if (id === "lantern" && s.lit) return "The flame burns steady and bright.";
    if (id === "bottle" && s.places.map !== "bottle") return "An empty green bottle. It smells of kelp.";
    if (id === "shell" && s.pressed) return "The stone fan sits flush with the wall. The grille is raised.";
    if (id === "dial" && s.aligned) return "The needle points west. The eastern door stands open.";
    const text = id === "desk" && s.places.matches !== "drawer"
      ? "The drawer is quiet now."
      : objects[id].description;
    if (objects[id].container) {
      if (!s.open.includes(id)) return text + " It’s closed.";
      const contents = Object.keys(objects).filter((k) => s.places[k] === id);
      return text + (contents.length ? " Inside you find " + this.names(contents) + "." : " It’s empty.");
    }
    return text;
  }
  names(ids) {
    return ids.map((k) => objects[k].name).join(" and ");
  }
  actions(id) {
    const o = objects[id], s = this.state;
    const verbs = [o.readable ? "read" : "inspect"];
    if (s.room === "home") return id === "family" ? [...verbs, "talk", "report"] : verbs;
    if (!o.fixed) verbs.push(this.has(id) ? "drop" : "take");
    if (id === "desk" && !s.open.includes("drawer")) verbs.push("open");
    if (o.container && !s.open.includes(id)) verbs.push("open");
    else if (o.container && !o.cannotClose) verbs.push("close");
    if (o.edible) verbs.push("eat");
    if (id === "dial" && !s.aligned) {
      return [
        ...verbs,
        ...directions.slice(0, 4).map((d) => "turn dial " + d),
      ];
    }
    if (id === "shell" && !s.pressed) verbs.push("press");
    if (["matches", "lantern", "hammer", "key", "plank", "scope", "map"].includes(id)) verbs.push("use");
    return verbs;
  }
  open(id) {
    const s = this.state;
    if (id === "desk") id = "drawer";
    if (!objects[id].container) return "That doesn’t open.";
    if (s.open.includes(id)) return "Already open. " + this.describe(id);
    if (id === "chest" && !s.unlocked) {
      if (!this.has("key")) return "Locked. The map mentions a key on a broken bow.";
      s.unlocked = true;
    }
    s.open.push(id);
    if (id === "bottle") return "Pop! You pull out the cork. It crumbles in your hand. " + this.describe(id);
    return (id === "chest" && s.places.gold === "chest"
      ? "The key turns. A hundred suns flash back at you! "
      : "You open the " + objects[id].name + ". ") + this.describe(id);
  }
  use(id, target) {
    const s = this.state;
    const pair = [id, target].filter(Boolean).sort().join(" ");
    if (["map", "scope"].includes(pair)) return this.describe(id);
    if (objects[pair]?.container) return this.open(id);
    if (["matches", "lantern", "lantern matches"].includes(pair)) {
      if (!this.has("lantern")) return "You need to take the lantern first.";
      if (s.lit) return "The lantern is already lit.";
      if (!this.has("matches")) {
        return s.places.matches === "drawer"
          ? "You keep storm matches in the desk drawer at home."
          : "You need matches. You last left them at " + rooms[s.places.matches][0] + ".";
      }
      s.lit = true;
      return "One match rasps. The wick catches and a warm circle of light opens around you.";
    }
    if (["hammer", "plank", "hammer plank"].includes(pair)) {
      if (!this.visible("plank")) return "The hammer’s claw would lift a loose plank.";
      if (s.places.key !== "hidden") return "The plank is already loose.";
      if (!this.has("hammer")) return "You need a claw hammer. Try Dad’s tool closet.";
      s.places.key = "wreck";
      return "Squeeeak! The nail gives. A brass key drops onto the sand.";
    }
    if (["key", "chest key"].includes(pair)) {
      return this.visible("chest") ? this.open("chest") : "Find a lock with a post horn.";
    }
    if (pair === "shell") {
      if (s.pressed) return "The grille is up.";
      s.pressed = true;
      return "The shell sinks into the wall. The grille rises with a sigh. You can climb up.";
    }
    if (pair === "dial") return this.describe(id) + " Try “turn dial north”, or pick another direction.";
    if (pair === "family") {
      return "“That tag says Bell Fund,” says Mum. “Should we report the find to the harbour master?”";
    }
    if (objects[pair]?.edible) return this.act("eat", id);
    return "That won’t do anything useful here.";
  }
  act(verb, id, target) {
    const s = this.state, o = objects[id];
    if (verb === "inspect") return this.describe(id);
    if (s.room === "home" && !["talk", "report", "use"].includes(verb)) {
      return "The family is waiting. Talk to them or report the gold.";
    }
    switch (verb) {
      case "take":
        if (id === "chest") return "Far too heavy, and bolted to the rock. Try opening it.";
        if (o.fixed) return "The " + o.name + " stays where it is.";
        if (this.has(id)) return "You already have it.";
        s.places[id] = "bag";
        return "You take the " + o.name + "." +
          (id === "gold" ? " Bring it home to the kitchen for tea." : "");
      case "drop":
        if (!this.has(id)) return "You aren’t carrying that.";
        if (id === "lantern" && dark.has(s.room)) return "Best keep your light with you down here.";
        s.places[id] = s.room;
        return "You put down the " + o.name + ".";
      case "eat":
        if (!o.edible) return "Your teeth vote against it.";
        s.places[id] = "eaten";
        return "Crunch. Tart enough to make your ears tingle. You tuck the pips into the soil.";
      case "open":
        return target ? this.use(id, target) : this.open(id);
      case "close":
        if (!s.open.includes(id)) return "It isn’t open.";
        if (o.cannotClose) return o.cannotClose;
        s.open = s.open.filter((k) => k !== id);
        return "You close the " + o.name + ".";
      case "talk":
        if (id !== "family") return "No reply.";
        return this.use(id);
      case "press":
        if (id !== "shell") return "Nothing moves.";
        return this.use(id);
      case "use":
        return this.use(id, target);
      default:
        return "Try inspecting it, or select its name for actions.";
    }
  }
  report() {
    const s = this.state;
    s.reported = true;
    s.places.gold = "returned";
    return "You phone the harbour master together. “Ada’s last delivery!” she cries. The museum records the find, the village gets its bell and you earn a finder’s share. What will you do with it? Buy BOOKS for the library or take BOAT lessons with Nell?";
  }
  command(input) {
    const s = this.state;
    this.illustration = null;
    const { verb, noun, target } = parse(input);
    if (verb === "help") {
      return "Select a gold word for actions. Try “open drawer”, “take matches”, “use hammer on plank” or “eat apple”. Move with N E S W U D. Type LOOK to look around or I for inventory.";
    }
    if (verb === "inventory") {
      return this.bag().length ? "You carry " + this.names(this.bag()) + "." : "Your bag is empty.";
    }
    if (s.ending) return s.ending;
    if (s.reported) {
      if (!["books", "boat"].includes(verb)) {
        return "Choose BOOKS for the village library or BOAT for sailing lessons with Nell.";
      }
      s.ending = verb === "books"
        ? "You buy a shelf of sea stories for the library. Nell slips a map into every book. On foggy mornings you read there together, counting the strokes of Ada’s bell."
        : "You and Nell learn to sail. The first time you bring the little boat home through mist, Ada’s bell guides you in. Nell rings your bicycle bell in reply.";
      return s.ending;
    }
    if (verb === "map" && !noun && this.visible("map")) return this.describe("map");
    if (verb === "look") return this.look();
    if (verb === "go") return this.go(noun);
    if (
      s.room === "home" && verb === "report" &&
      ["", "gold", "treasure", "coins", "family", "find"].includes(noun)
    ) return this.report();
    if (verb === "turn" && this.visible("dial")) {
      const parts = noun.split(" ");
      const bearing = target || parts.pop();
      if (parts.length && this.resolve(parts.join(" ")) !== "dial") return "Only the brass dial turns.";
      const d = direction(bearing);
      if (!d || !directions.slice(0, 4).includes(d)) return this.use("dial");
      if (s.aligned) return "The needle is locked to the west.";
      if (d !== "west") return "Click. The needle springs back. Think of sunset.";
      s.aligned = true;
      return "The needle catches at west. The whale whistles and the eastern door slides open.";
    }
    const id = this.resolve(noun);
    if (!id) {
      return noun
        ? "You can’t see “" + noun + "” here."
        : "Try a direction or a verb and an object. Type HELP for ideas.";
    }
    const other = target && this.resolve(target);
    if (target && !other) return "You can’t see “" + target + "” here.";
    s.last = id;
    return this.act(verb, id, other);
  }
};
