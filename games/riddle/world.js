// The order of the rooms matches the four panels in each illustration.
const rooms = {
  attic: [
    "The Crow’s Nest",
    "A gull taps your window with a snail. Tap. Tap. CRACK. So much for sleeping in. You’re Kit, eleven as of this morning, and the whole summer stretches out below your window. Something rattles in your desk.",
  ],
  kitchen: [
    "The Kitchen",
    "Eleven candles stuck in a loaf of bread. Dad’s idea of a cake. A note in Mum’s round hand says, “Off to mend the harbour bell. Back for tea!”",
  ],
  garden: [
    "Sweet Pea Cottage",
    "You can smell the tide going out. A path runs south through the garden gate. Dad’s shed leans against the hedge to the east.",
  ],
  shed: [
    "The Leaning Shed",
    "Every year Dad says he’ll straighten this place. Every year he just shortens the legs on one side of the workbench.",
  ],
  dunes: [
    "The Singing Dunes",
    "Marram grass whistles against your knees. The beach lies south, the lighthouse west. North, a curl of smoke rises from home.",
  ],
  beach: [
    "Bottle Beach",
    "Last night’s storm has written a long, crooked line of seaweed across the sand. Something green winks in the foam.",
  ],
  pools: [
    "Crab Alley",
    "A crab raises both fists at you. Fair enough. You hop over his pool. There’s a wreck to the east and a woodland path north.",
  ],
  wreck: [
    "The Little Tern",
    "Only the bow of an old mail boat survives. The name is still legible under the salt. You once saw a picture of her in the post office.",
  ],
  pier: [
    "The Quiet Jetty",
    "An empty frame stands where the fog bell used to hang. Without it, the fishing boats have to wait out the mist. The boathouse is north.",
  ],
  boathouse: [
    "The Boathouse",
    "Tar, old rope and the peppery smell of lamp oil. Grandpa kept his night watch here. His big boots are still under the bench.",
  ],
  beacon: [
    "Gull Point",
    "The lighthouse casts a long shadow over the dunes to the east. A spiral stair waves you up like a curled finger.",
  ],
  lens: [
    "The Lantern Room",
    "Through the great lens a single gull becomes a hundred. The keeper’s telescope points across the bay at a green fold in the cliffs.",
  ],
  wood: [
    "The Pine Walk",
    "The ground is springy with needles. Somewhere east of you it’s raining very hard indeed. The sky is perfectly blue.",
  ],
  falls: [
    "Silver Falls",
    "The sound fills your ribs. A row of flat stones leads north, right through the falling water. A small boat is carved into the first stone.",
  ],
  veil: [
    "Behind the Curtain",
    "Sunlight breaks into a thousand silver threads. To the west the rock swallows every last one. You’ll need a steady light.",
  ],
  shell: [
    "The Whispering Arch",
    "Your flame doubles in a still black pool. Steps lead up behind a stone grille. A great fan of ridged stone juts out of the wall.",
  ],
  stair: [
    "The Blue Stair",
    "The crystals sing under your shoes. Halfway up, someone has scratched a message into the rock. “A letter is a promise.” A warm draught comes from the north.",
  ],
  whale: [
    "The Postmaster",
    "A whale carved in stone guards an eastern door. Its mouth is a letter slot. On the pedestal a brass needle turns freely.",
  ],
  vault: [
    "The Dead Letter Office",
    "Rows of little pigeonholes, all empty. The Little Tern’s crew came back for every last letter. In a shaft of daylight sits one very heavy delivery.",
  ],
  home: [
    "Home for Tea",
    "You burst in, soaked to the socks. The gold spins on the kitchen table. Dad misses his chair. Your little sister Nell whispers, “Can we buy a whale?”",
  ],
};

const opposite = { north: "south", east: "west", up: "down" };
const exits = Object.fromEntries(Object.keys(rooms).map((id) => [id, {}]));
function connect(from, direction, to) {
  exits[from][direction] = to;
  exits[to][opposite[direction]] = from;
}
connect("kitchen", "up", "attic");
connect("kitchen", "east", "garden");
connect("garden", "east", "shed");
connect("dunes", "north", "garden");
connect("beach", "north", "dunes");
connect("beacon", "east", "dunes");
connect("beacon", "up", "lens");
connect("pier", "east", "beach");
connect("pier", "north", "boathouse");
connect("beach", "east", "pools");
connect("pools", "east", "wreck");
connect("pools", "north", "wood");
connect("wood", "east", "falls");
connect("falls", "north", "veil");
connect("shell", "east", "veil");
connect("shell", "up", "stair");
connect("stair", "north", "whale");
connect("whale", "east", "vault");

const objects = {};
function object(id, place, names, description, properties = {}) {
  const [name, ...aliases] = names.split("|");
  objects[id] = { place, name, aliases, description, ...properties };
}
const fixed = { fixed: true };
const container = { fixed: true, container: true };
object(
  "desk",
  "attic",
  "oak desk|desk|table",
  "The left leg bears a pencil mark for every inch you’ve grown. The top drawer rattles.",
  fixed,
);
object("drawer", "attic", "desk drawer|drawer", "The handle is a little brass fish.", container);
object(
  "matches",
  "drawer",
  "matches|match|matchbox|box of matches",
  "Waterproof storm matches. Grandpa taught you to light a lantern with these.",
);
object(
  "window",
  "attic",
  "round window|window|gull",
  "The gull has gone. Down on Bottle Beach something glints in the wrack.",
  fixed,
);
object("apple", "kitchen", "red apple|apple", "A Discovery. Pink flesh right through to the pips.", {
  edible: true,
});
object(
  "closet",
  "shed",
  "tool closet|closet|cupboard|cabinet",
  "The doors are held together by a loop of twine. It slips off easily.",
  container,
);
object(
  "hammer",
  "closet",
  "claw hammer|hammer",
  "A stout little hammer with a forked claw for pulling nails.",
);
object(
  "bottle",
  "beach",
  "green bottle|bottle|glass bottle",
  "A roll of oilskin is wedged in the neck of the bottle.",
  { container: true, cannotClose: "The old cork crumbled in your hand. The bottle stays open." },
);
object(
  "map",
  "bottle",
  "treasure map|map|chart|paper",
  "A post horn stamped in blue. “From Bottle Beach go east to the pools. My key sails east on a broken bow. North from the pools, then east to the falls. Walk north through silver rain. Press the shell. Turn the needle where the sun goes to bed.” Signed, Ada Reed, postmaster.",
  { readable: true },
);
object("crab", "pools", "crab", "He looks like a very small, very angry music conductor.", fixed);
object(
  "plank",
  "wreck",
  "loose plank|plank|board|nail|bow",
  "A brass key glints through the gap. A bent nail holds the plank fast. If only you had something with a claw.",
  fixed,
);
object("key", "hidden", "brass key|key", "A little post horn is cut into the bow of the key.");
object(
  "bell",
  "pier",
  "bell frame|frame|bell",
  "The bronze bell cracked last winter. A new one will cost more than the village has.",
  fixed,
);
object(
  "lantern",
  "boathouse",
  "oil lantern|lantern|lamp",
  "Full of oil. A dry wick and a glass chimney to keep out the spray.",
);
object(
  "scope",
  "lens",
  "telescope|scope",
  "Beyond the pools a trail winds through pines to a waterfall. There’s a ledge behind it! Below you, a brass lantern gleams in the boathouse west of the beach.",
  fixed,
);
object(
  "stones",
  "falls",
  "stepping stones|stones|stone",
  "Each bears the same little mail boat. The stones are rough, wide and steady.",
  fixed,
);
object(
  "shell",
  "shell",
  "stone shell|shell|scallop",
  "Worn smooth in the middle, just the size of your palm.",
  fixed,
);
object(
  "dial",
  "whale",
  "brass dial|dial|needle|compass",
  "Four points, like a compass. Under the needle, an inscription. “Where does the sun go to bed?”",
  fixed,
);
object(
  "chest",
  "vault",
  "treasure chest|chest|box",
  "An iron lock shaped like a post horn. The chest is bolted into the rock.",
  container,
);
object(
  "letter",
  "chest",
  "last letter|letter|note",
  "“To the harbour master. Salvaged from the Little Tern, one purse of gold for the Brine Bay fog bell. Please sign on delivery. Ada Reed.”",
  { readable: true },
);
object(
  "gold",
  "chest",
  "gold coins|gold|coins|treasure|purse|coin",
  "A leather purse full of gold. The tag reads “Brine Bay Bell Fund”.",
);
object(
  "family",
  "home",
  "family|mum|dad|nell|parents",
  "Mum is looking at the tag. Dad is still looking for his chair.",
  fixed,
);
