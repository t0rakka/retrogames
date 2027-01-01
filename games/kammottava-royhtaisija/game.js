// Display strings are paired so changing language never changes a puzzle or replay.
(() => {
  const rooms = {
    yard: {
      title: ["Piha", "The yard"],
      text: [
        "On elokuun viimeinen ilta. Metsän reunasta kuuluu matalaa röhinää. Kammottava Röyhtäisijä on taas liikkeellä! Se on saatava kiinni.",
        "It’s the last evening of August. A low rumble rolls out of the woods. The Dreadful Belcher is on the loose again! You have to catch him.",
      ],
      exits: { n: "hall", e: "shed" },
    },
    hall: {
      title: ["Eteinen", "The hall"],
      text: [
        "Puhelin on aivan hiljaa. Peilin suunnalta kuuluu hengitystä.",
        "The phone is perfectly quiet. From the direction of the mirror comes the sound of breathing.",
      ],
      exits: { n: "wc", e: "living", s: "yard", w: "kitchen" },
    },
    kitchen: {
      title: ["Keittiö", "The kitchen"],
      text: [
        "Hana tiputtaa. Tip. Tip. Tip. Joku on jättänyt ikkunan raolleen.",
        "The tap drips. Drip. Drip. Drip. Someone has left the window open a crack.",
      ],
      exits: { e: "hall" },
    },
    wc: {
      title: ["Vessa", "The loo"],
      text: [
        "Talon ainoa huone, jonka oven saa lukkoon. Lukko on tosin rikki.",
        "The only room in the house with a lock on the door. Mind you, the lock is broken.",
      ],
      exits: { s: "hall" },
    },
    living: {
      title: ["Olohuone", "Living room"],
      text: [
        "Sohvalla on lämmin painauma. Illan ottelu on jo alkanut.",
        "There’s a warm dent in the sofa. Tonight’s match has already kicked off.",
      ],
      exits: { w: "hall" },
    },
    shed: {
      title: ["Vaja", "The shed"],
      text: [
        "Ovi narahtaa niin, että sydän hyppää kurkkuun. Täällä haisee märkä multa.",
        "The door creaks so loudly your heart jumps into your throat. It smells of wet earth.",
      ],
      exits: { w: "yard" },
    },
  };

  const endings = {
    mirror: [["Älä katso taaksesi", "Don’t look back"], [
      "Katsot peiliin. Takanasi on… KAMMOTTAVA RÖYHTÄISIJÄ! RÖÖÖYH!",
      "You look in the mirror. Right behind you… THE DREADFUL BELCHER! BUUURP!",
    ]],
    burp: [["RÖÖÖYH!", "BUUURP!"], [
      "Kumarrut kuopan reunalle köysi kädessä. Röyhtäisijä vetää henkeä. Koivut taipuvat. Sinä et ehdi.",
      "You lean over the pit, rope in hand. The Belcher draws breath. The birches bend. You don’t get the chance.",
    ]],
    early: [["Linja poikki", "Disconnected"], [
      "Kuulet vain valintaäänen. Selkäsi takaa ojentuu musta käsi ja painaa luurin alas. RÖÖÖYH!",
      "Just a dial tone. A black hand reaches past you and presses down the cradle. BUUURP!",
    ]],
    won: [["Sait sen kiinni!", "You caught him!"], [
      "Onneksi olkoon! Sait kiinni todella pelottavan rikollisen. Poliisit taluttavat Kammottavan Röyhtäisijän takapenkille. Poliisit huikkaavat yhteen ääneen: ”KIITTI VAAN!”",
      "Congratulations! You caught a truly terrifying criminal. The police bundle the Dreadful Belcher into the back seat. Both officers call out in unison, “THANKS A LOT!”",
    ]],
  };

  const items = {
    ground: [["Pehmeä maa", "Soft earth"], [
      "Multaa. Seassa yksi hyvin kiireinen kastemato.",
      "Soil. And one very busy earthworm.",
    ]],
    beast: [["Röyhtäisijä", "Belcher"], [
      "Kuopasta näkyy vain sysimusta hahmo. Sen kurkussa kuplii.",
      "All you see in the pit is a pitch-black shape. Its throat is bubbling.",
    ]],
    phone: [["Puhelin", "Phone"], [
      "Vanha lankapuhelin. Luuri haisee isän partavedeltä.",
      "An old rotary phone. The receiver smells of Dad’s aftershave.",
    ]],
    mirror: [["Peili", "Mirror"]],
    glass: [["Vesilasi", "Glass"], [
      "Tyhjä vesilasi. Pohjassa lukee ”Made in Finland”.",
      "An empty drinking glass. On the bottom it says “Made in Finland”.",
    ]],
    tap: [["Vesihana", "Tap"], [
      "Hanasta tulee kylmää, puhdasta vettä.",
      "Cold, clean water runs from the tap.",
    ]],
    rope: [["Köysi", "Rope"], [
      "Köysi on solmittu kattopalkkiin. Sen alla on jakkara. Erikoisia sisustusratkaisuja.",
      "A rope is tied to a ceiling beam. There’s a stool beneath it. Interesting taste in décor.",
    ]],
    stool: [["Jakkara", "Stool"], [
      "Kolme jalkaa. Kaikki eri pituisia.",
      "Three legs. All different lengths.",
    ]],
    tv: [["Televisio", "Television"], [
      "Puukuorinen väritelevisio. Kauko-ohjain on ollut hukassa vuodesta 1983.",
      "A wood-panelled colour TV. The remote has been missing since 1983.",
    ]],
    spade: [["Lapio", "Spade"], [
      "Varteen on poltettu naapurin nimikirjaimet.",
      "The neighbour’s initials are burnt into the handle.",
    ]],
    toilet: [["Vessanpönttö", "Toilet"], ["Posliinia. Ei johtolankoja.", "Porcelain. No clues."]],
  };

  // Hotspots are percentages of each 3:2 illustration.
  const spots = {
    yard: { ground: [27, 61, 46, 34], beast: [41, 62, 29, 25] },
    hall: { phone: [1, 55, 24, 27], mirror: [82, 1, 17, 74] },
    kitchen: { glass: [27, 56, 16, 36], tap: [0, 17, 21, 41] },
    wc: { toilet: [42, 34, 23, 65] },
    living: { tv: [0, 33, 31, 45], rope: [75, 0, 10, 64], stool: [73, 68, 14, 22] },
    shed: { spade: [72, 1, 26, 97] },
  };
  const verbs = {
    inspect: ["Tutki", "Examine"],
    take: ["Ota", "Take"],
    use: ["Käytä", "Use"],
    dig: ["Kaiva", "Dig"],
    call: ["Soita kytät paikalle", "Call the cops"],
    reflect: ["Katso peiliin", "Look in mirror"],
    watch: ["Katso ottelua", "Watch match"],
    off: ["Sulje TV", "Turn off TV"],
    climb: ["Nouse jakkaralle", "Stand on stool"],
    flush: ["Vedä vessa", "Flush"],
    unfasten: ["Irrota köysi", "Untie rope"],
  };
  const responses = {
    reflection: ["btw. olen aika komea kolli", "btw. I’m quite a handsome devil"],
    unknown: [
      "Anteeksi mitä?",
      "Come again?",
    ],
    absent: ["Sitä ei näy täällä.", "You can’t see that here."],
    blocked: ["Ei pääse siihen suuntaan.", "There’s no way through there."],
    glass: ["Otat tyhjän vesilasin.", "You pick up the empty glass."],
    spade: ["Otat lapion.", "You take the spade."],
    climb: ["Nouset jakkaralle. Jakkara valittaa.", "You stand on the stool. It protests."],
    rope: [
      "Nouset jakkaralle, avaat solmun ja laskeudut köysi mukanasi.",
      "You step onto the stool, undo the knot and climb down with the rope.",
    ],
    unfasten: ["Avaat solmun ja laskeudut köysi mukanasi.", "You undo the knot and climb down with the rope."],
    needGlass: ["Täytät kourasi. Nyt on märät sukat.", "You cup your hands. Now your socks are wet."],
    needTap: ["Millä? Iltailmalla?", "With what? Evening air?"],
    fill: ["Täytät lasin vedellä piripintaan.", "You fill the glass to the brim with water."],
    full: ["Lasi on täynnä vettä.", "The glass is full of water."],
    yard: ["Lattia esittää vastalauseen.", "The floor objects."],
    needSpade: [
      "Kaivat viisi minuuttia kynsilläsi. Onneksi olkoon! Sait perunan näkyviin.",
      "Five minutes of clawing at the dirt. Congratulations! You’ve uncovered a potato.",
    ],
    dug: ["Kaivat kuopan. Hiki tuli.", "You dig a pit. That was sweaty work."],
    pit: ["Keskellä pihaa ammottaa tyhjä kuoppa.", "An empty pit yawns in the middle of the yard."],
    rustle: [
      "Pihalta kuuluu omituista rapinaa ja rytkettä.",
      "There’s a strange rustling and crashing sound out in the yard.",
    ],
    trapped: [
      "Röyhtäisijä on kuopassa. Kuuluu pahaenteistä pulputusta.",
      "The Belcher is in the pit. An ominous gurgling rises from below.",
    ],
    noWater: ["Röyhtäisijä lipoo huuliaan turhaan.", "The Belcher licks his lips in vain."],
    water: [
      "Juotat Röyhtäisijälle lasillisen vettä. KULPS. Pulputus lakkaa kuin taikaiskusta.",
      "You give the Belcher a glass of water. GULP. The gurgling stops as if by magic.",
    ],
    quiet: [
      "Kuopassa on hiirenhiljaista.",
      "Not a peep from the pit.",
    ],
    needRope: [
      "Saat sormesi solmuun. Melkein.",
      "You manage to tie your fingers in a knot. Almost.",
    ],
    tied: [
      "Röyhtäisijä on sidottu. Solmusta tuli yllättävän nätti.",
      "The Belcher is tied up. That’s a surprisingly pretty knot.",
    ],
    watch: [
      "Suomi – Saksa 0–3. Ja siinä tuli loppuvihellys. Suomi hävisi taas.",
      "Finland 0–3 Germany. There goes the final whistle. Finland lose again.",
    ],
    off: [
      "Suljet television. Hiljaisuus on melkein pahempi.",
      "You turn off the television. The silence is almost worse.",
    ],
    flush: [
      "Vedät vessan. Putkistosta kuuluu epäilyttävä röyhtäisy.",
      "You flush. The pipes let out a suspicious burp.",
    ],
    taken: ["Se on jo mukanasi.", "You already have it."],
    loose: ["Kunnon pätkä vahvaa köyttä.", "A good length of strong rope."],
    fixed: ["Se saa jäädä paikoilleen.", "Best leave that where it is."],
    help: [
      "Valitse esine tai kirjoita käsky. Liiku kompassilla tai kirjoita p, i, e tai l.",
      "Choose an object or type a command. Use the compass or type n, e, s or w.",
    ],
  };

  const directions = {
    n: ["Pohjoinen", "North"],
    e: ["Itä", "East"],
    s: ["Etelä", "South"],
    w: ["Länsi", "West"],
  };
  const normalize = (text) =>
    text.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "")
      .replace(/[^a-z0-9 ]/g, " ").trim().replace(/\s+/g, " ");
  const aliases = {
    glass: /^(vesilasi|las|water|glas|vetta|vesi)/,
    tap: /^(vesihana|hana|tap|faucet)/,
    rope: /^(koy|nar|rope)/,
    spade: /^(lapio|spade|shovel)/,
    stool: /^(jakkar|stool)/,
    beast: /^(royh|rohk|hirvio|belch|monster|him)/,
    mirror: /^(peil|mirror)/,
    phone: /^(puh|phone|teleph)/,
    tv: /^(tv|telev|telsu|futi|jalkapallo|ottelu|football|match)/,
    toilet: /^(vess|pont|toilet)/,
    ground: /^(maa|pih|kuop|ansa|pit|ground)/,
  };
  const destinations = {
    yard: /^(pihalle|ulos|yard|outside)$/,
    hall: /^(eteiseen|sisaan|taloon|hall|house|inside)$/,
    kitchen: /^(keittioon|kitchen)$/,
    living: /^(olohuoneeseen|olkkariin|living room)$/,
    wc: /^(vessaan|wc|loo|toilet|bathroom)$/,
    shed: /^(vajaan|shed)$/,
  };
  function parse(input, lang) {
    const cmd = normalize(input);
    const words = cmd.split(" ");
    const first = words[0], last = words.at(-1);
    for (const [dir, names] of Object.entries(directions)) {
      if (
        last === names[lang][0].toLowerCase() || names.some((name) => last.startsWith(normalize(name))) ||
        (dir === "n" && last === "pohjoiseen") || (dir === "w" && last === "lanteen")
      ) return ["go", dir];
    }
    const place = cmd.replace(/^(mene |astu |go |enter |walk )(to )?(the )?/, "");
    const destination = Object.keys(destinations).find((id) => destinations[id].test(place));
    if (destination) return ["go", destination];
    const noun = words.slice(1).map((word) => Object.keys(aliases).find((id) => aliases[id].test(word))).find(
      Boolean,
    );
    if (/^(apua|ohje|help)/.test(cmd)) return ["help"];
    if (/^(katso|tutki|look|x)$/.test(cmd)) return ["look"];
    if (/^(soita|call|dial|phone)/.test(cmd)) return ["call", "phone"];
    if (/^(kaiva|dig|tee ansa|make trap)/.test(cmd)) return ["dig", "ground"];
    if (/^(juota|anna|give|water|feed|tarjoa)/.test(cmd)) return ["water", "beast"];
    if (/^(sido|koyta|tie|bind)/.test(cmd)) return ["tie", "beast"];
    if (/^(tayta|fill|laske vetta|avaa (vesi)?hana)/.test(cmd)) return ["fill", "tap"];
    if (/^(nouse|kiipea|stand|climb)/.test(cmd)) return ["climb", "stool"];
    if (/^(veda|flush)/.test(cmd)) return ["flush", "toilet"];
    if (/^(ota|poimi|irrota|avaa solmu|take|get|pick|untie|grab)/.test(cmd)) {
      return ["take", noun || (/^(irrota|avaa solmu|untie)/.test(cmd) ? "rope" : null)];
    }
    if (/^(sulje|turn off|switch off)/.test(cmd) && noun === "tv") return ["off", "tv"];
    if (/^(katso|tutki|kurkista|avaa|kaynnista|look|examine|inspect|watch|turn|switch|x)/.test(first)) {
      return [noun === "mirror" ? "reflect" : noun === "tv" ? "watch" : "inspect", noun];
    }
    if (/^(kayta|use)/.test(first)) return ["use", noun];
    return ["unknown"];
  }

  class Adventure {
    constructor() {
      this.room = "yard";
      this.bag = [];
      this.full = false;
      this.tv = false;
      this.standing = false;
      this.trap = "none";
      this.end = "";
      this.reply = null;
      this.sound = "";
    }
    has(id) {
      return this.bag.includes(id);
    }
    here() {
      return Object.keys(spots[this.room]).filter((id) => {
        if (id === "ground") return this.trap === "none";
        if (id === "beast") return this.trap !== "none" && this.trap !== "pit";
        if (id === "rope" && this.trap === "tied") return false;
        return !this.has(id);
      });
    }
    description() {
      if (this.room === "hall" && this.trap === "tied") {
        return ["Eteisessä on hiirenhiljaista.", "The hall is perfectly still."];
      }
      if (this.room === "yard" && this.trap !== "none") return responses[this.trap];
      if (this.room === "living" && this.tv) return responses.watch;
      return rooms[this.room].text;
    }
    actions(id) {
      switch (id) {
        case "phone":
          return ["inspect", "call"];
        case "mirror":
          return ["reflect"];
        case "tv":
          return this.tv ? ["watch", "off"] : ["watch", "inspect"];
        case "spade":
        case "glass":
          return [this.has(id) ? "use" : "take", "inspect"];
        case "tap":
          return ["use", "inspect"];
        case "ground":
          return ["dig", "inspect"];
        case "beast":
          return ["inspect"];
        case "rope":
          return [this.has(id) ? "use" : "unfasten", "inspect"];
        case "stool":
          return ["climb", "inspect"];
        case "toilet":
          return ["flush", "inspect"];
      }
    }
    finish(end) {
      this.end = end;
      this.sound = end === "won" ? "police" : end === "early" ? "dialBurp" : "royh";
    }
    run(verb, id) {
      this.sound = "";
      if (this.end) return;
      this.reply = this.act(verb, id);
    }
    act(verb, id) {
      const say = (key) => responses[key];
      if (verb === "help" || verb === "unknown") return say(verb);
      if (verb === "look") return null;
      if (verb === "go") {
        const exits = rooms[this.room].exits;
        const room = Object.values(exits).includes(id) ? id : exits[id];
        if (!room) return say("blocked");
        this.standing = false;
        this.room = room;
        if (room === "hall" && this.trap === "pit") {
          this.trap = "trapped";
          this.sound = "rustle";
          return say("rustle");
        }
        return null;
      }
      if (verb === "dig") {
        if (this.room !== "yard") return say("yard");
        if (this.trap !== "none") return say(this.trap);
        if (!this.has("spade")) return say("needSpade");
        this.trap = "pit";
        return say("dug");
      }
      if (verb === "fill") {
        if (this.full) return say("full");
        if (this.room !== "kitchen") return say("needTap");
        if (!this.has("glass")) return say("needGlass");
        this.full = true;
        return say("fill");
      }
      if (verb === "tie" || verb === "water") {
        if (!this.here().includes("beast")) return say("absent");
        if (this.trap === "tied") return say("tied");
        if (verb === "water") {
          if (this.trap === "quiet") return say("quiet");
          if (!this.full) return say("noWater");
          this.full = false;
          this.trap = "quiet";
          return say("water");
        }
        if (!this.has("rope")) return say("needRope");
        if (this.trap !== "quiet") return this.finish("burp");
        this.bag = this.bag.filter((item) => item !== "rope");
        this.trap = "tied";
        return say("tied");
      }
      if (!id) return say("unknown");
      if (!this.here().includes(id) && !this.has(id)) return say("absent");
      if (verb === "use") {
        const [action] = this.actions(id);
        if (action !== "use") return this.act(action, id);
        if (id === "spade") return this.act("dig", id);
        if (id === "rope") return this.act("tie", id);
        if (id === "glass" && this.full) return this.act("water", id);
        return this.act("fill", id);
      }
      if (verb === "call") return this.finish(this.trap === "tied" ? "won" : "early");
      if (verb === "reflect" || (verb === "inspect" && id === "mirror")) {
        return this.trap === "tied" ? say("reflection") : this.finish("mirror");
      }
      if (verb === "inspect") {
        if (id === "glass" && this.full) return say("full");
        if (id === "rope" && this.has(id)) return say("loose");
        if (id === "beast" && this.trap !== "trapped") return say(this.trap);
        return items[id][1];
      }
      if (verb === "take" || verb === "unfasten") {
        if (this.has(id)) return say("taken");
        if (!["rope", "glass", "spade"].includes(id)) return say("fixed");
        this.bag.push(id);
        const stepped = this.standing;
        this.standing = false;
        return say(stepped && id === "rope" ? "unfasten" : id);
      }
      if (verb === "climb") {
        if (this.has("rope") || this.trap === "tied") return say("fixed");
        this.standing = true;
      }
      if (verb === "watch") {
        this.tv = true;
        this.sound = "tv";
      }
      if (verb === "off") this.tv = false;
      if (verb === "flush") this.sound = "royh";
      return say(verb);
    }
  }

  globalThis.Belcher = { Adventure, parse, rooms, items, verbs, endings, directions, spots };
})();
