const { rooms, items, endings, verbs, directions, spots, parse, Adventure } = globalThis.Belcher;
const $ = (selector) => document.querySelector(selector);
const menu = $("#menu");
const input = $("#command");
let game = new Adventure();
let language = 0;
const t = (pair) => pair[language];
const label = (id) => id === "glass" && game.full ? t(["Vesilasi · täysi", "Glass · full"]) : t(items[id][0]);

const samples = Object.fromEntries(
  ["tv", "police", "royh", "rustle"].map((name) => [name, new Audio("data/" + name + ".wav")]),
);
let muted = false, context, tone, pending;
function silence() {
  clearTimeout(pending);
  tone?.stop();
  tone = null;
  for (const sample of Object.values(samples)) sample.pause();
}
function play(name) {
  silence();
  if (muted || !name) return;
  if (name === "dialBurp" || name === "police") {
    context ??= new AudioContext();
    context.resume();
    const gain = context.createGain();
    gain.gain.value = .065;
    gain.connect(context.destination);
    tone = context.createOscillator();
    tone.frequency.value = 425;
    tone.connect(gain);
    tone.start();
    tone.stop(context.currentTime + (name === "police" ? .65 : 2.2));
    tone.onended = (event) => {
      if (tone === event.target) tone = null;
    };
    pending = name === "police" ? setTimeout(() => play("siren"), 750) : setTimeout(() => play("royh"), 2200);
    return;
  }
  const sample = samples[name === "siren" ? "police" : name];
  sample.volume = name === "siren" ? .45 : game.room === "wc" ? .35 : .85;
  sample.currentTime = 0;
  sample.play().catch(() => {});
}
function execute(verb, id) {
  clearTimeout(pending);
  game.run(verb, id);
  if (game.sound) play(game.sound);
  else if (verb === "off" || verb === "go" || !game.tv) silence();
  input.value = "";
  render();
}
function button(text, action) {
  const b = document.createElement("button");
  b.textContent = text;
  b.onclick = action;
  return b;
}
function offer(anchor, id) {
  menu.replaceChildren(
    ...game.actions(id).map((verb) =>
      button(t(verbs[verb]), () => {
        menu.hidePopover();
        execute(verb, id);
      })
    ),
  );
  menu.showPopover();
  const box = anchor.getBoundingClientRect();
  menu.style.left = Math.max(6, Math.min(box.left, innerWidth - menu.offsetWidth - 6)) + "px";
  menu.style.top = Math.max(6, Math.min(box.bottom + 4, innerHeight - menu.offsetHeight - 6)) + "px";
  menu.firstChild.focus({ preventScroll: true });
}
function objectButton(id, box) {
  const b = button(box ? "" : label(id), () => offer(b, id));
  b.className = box ? "hot" : "item";
  b.setAttribute("aria-haspopup", "true");
  if (box) {
    b.title = label(id);
    b.setAttribute("aria-label", label(id));
    const [x, y, w, h] = box;
    Object.assign(b.style, { left: x + "%", top: y + "%", width: w + "%", height: h + "%" });
  }
  return b;
}
const grid = ["1/2", "2/3", "3/2", "2/1"];
function render() {
  const { room, end, trap, bag } = game;
  document.documentElement.lang = language ? "en" : "fi";
  $("h1 span").textContent = t(["Kammottava", "The Dreadful"]);
  $("h1 strong").textContent = t(["RÖYHTÄISIJÄ!", "BELCHER!"]);
  document.title = $("h1 span").textContent + " " + $("h1 strong").textContent;
  $("#fi").setAttribute("aria-pressed", language === 0);
  $("#en").setAttribute("aria-pressed", language === 1);
  $("#sound").classList.toggle("muted", muted);
  for (
    const [selector, title] of [
      ["#sound", muted ? ["Äänet päälle", "Enable sound"] : ["Äänet pois", "Mute"]],
      ["#help", ["Ohjeet", "Help"]],
      ["#restart", ["Aloita alusta", "Restart"]],
      ["#commands button", ["Suorita", "Enter"]],
    ]
  ) {
    $(selector).title = t(title);
    $(selector).setAttribute("aria-label", t(title));
  }
  document.body.classList.toggle("finished", !!end);
  document.body.classList.toggle("won", end === "won");
  $("#status").textContent = end
    ? end === "won" ? t(["Voitto", "Victory"]) : t(["Peli päättyi", "Game over"])
    : t(["Elokuu 1986", "August 1986"]);
  const title = t(end ? endings[end][0] : rooms[room].title);
  $("article h2").textContent = title;
  const empty = (room === "kitchen" && game.has("glass")) || (room === "shed" && game.has("spade")) ||
    (room === "living" && (game.has("rope") || trap === "tied"));
  const scene = end === "won"
    ? "won"
    : end === "mirror"
    ? "mirror"
    : room === "yard" && trap === "pit"
    ? "pit"
    : room === "yard" && trap !== "none"
    ? "trap"
    : room + (empty ? "-empty" : "");
  $("#picture").src = scene === "won" ? "data/won.jpg?v=saab-900" : "data/" + scene + ".jpg";
  $("#picture").alt = title;
  $("#pit").toggleAttribute("hidden", room !== "yard" || trap !== "tied");
  $("#scene").classList.toggle("shed", scene === "shed");
  $("#screen").hidden = room !== "living" || !game.tv;
  const nearby = end ? [] : game.here();
  $("#hotspots").replaceChildren(...nearby.map((id) => objectButton(id, spots[room][id])));
  if (room === "yard" && !end) {
    for (const [dir, area] of [["n", [47, 31, 16, 24]], ["e", [83, 30, 17, 34]]]) {
      const door = button("", () => execute("go", dir));
      door.className = "hot";
      door.title = t(rooms[rooms.yard.exits[dir]].title);
      door.setAttribute("aria-label", door.title);
      const [x, y, w, h] = area;
      Object.assign(door.style, { left: x + "%", top: y + "%", width: w + "%", height: h + "%" });
      $("#hotspots").append(door);
    }
  }
  const description = end ? endings[end][1] : game.description();
  $("#description").textContent = t(description);
  $("#reply").textContent = !end && game.reply && game.reply !== description ? t(game.reply) : "";
  $("#story").scrollTop = game.reply ? $("#story").scrollHeight : 0;
  $("#objects").replaceChildren(...nearby.map((id) => objectButton(id)));
  $("#near").hidden = !nearby.length;
  $("#near h3").textContent = t(["Täällä", "Here"]);
  $("aside h3").textContent = t(["Mukana", "Carrying"]);
  $("#bag").replaceChildren(...bag.map((id) => objectButton(id)));
  if (!bag.length) $("#bag").textContent = t(["Ei mitään", "Nothing yet"]);
  const compass = $("#compass");
  compass.querySelectorAll("button").forEach((b) => b.remove());
  Object.entries(directions).forEach(([dir, pair], i) => {
    const target = rooms[room].exits[dir];
    const b = button(t(pair)[0], () => execute("go", dir));
    b.style.gridArea = grid[i];
    b.disabled = !target;
    b.title = t(pair) + (target ? " · " + t(rooms[target].title) : "");
    b.setAttribute("aria-label", b.title);
    compass.append(b);
  });
  input.placeholder = t(["Mitä teet?", "What do you do?"]);
  input.setAttribute("aria-label", input.placeholder);
  $("#commands").hidden = $("aside").hidden = $("#help").hidden = !!end;
  $("#again").hidden = !end;
  $("#again").textContent = t(["Pelaa uudestaan", "Play again"]);
}
function restart() {
  silence();
  game = new Adventure();
  input.value = "";
  render();
}
$("#commands").onsubmit = (e) => {
  e.preventDefault();
  if (!input.value.trim()) return;
  execute(...parse(input.value, language));
  if (!game.end) input.focus();
};
$("#fi").onclick = () => {
  language = 0;
  render();
};
$("#en").onclick = () => {
  language = 1;
  render();
};
$("#help").onclick = () => execute("help");
$("#sound").onclick = () => {
  muted = !muted;
  if (muted) silence();
  render();
};
$("#again").onclick = restart;
const dialog = $("dialog");
$("#restart").onclick = () => {
  if (game.end) return restart();
  $("dialog h2").textContent = t(["Aloitetaanko alusta?", "Start over?"]);
  $("button[value=cancel]").textContent = t(["Jatka peliä", "Keep playing"]);
  $("button[value=restart]").textContent = t(["Aloita alusta", "Restart"]);
  dialog.showModal();
};
dialog.onclose = () => {
  if (dialog.returnValue === "restart") restart();
};
render();
