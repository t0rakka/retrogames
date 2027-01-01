const $ = (selector) => document.querySelector(selector);
const saveKey = "riddle.brinebay.v1";
let game = new Game();
let transcript = [];
try {
  const saved = JSON.parse(localStorage.getItem(saveKey));
  if (saved && Object.hasOwn(rooms, saved.state.room)) {
    game = new Game(saved.state);
    transcript = saved.transcript;
  }
} catch { /* Storage may be disabled for local files. */ }

function button(label, action, style = "") {
  const b = document.createElement("button");
  b.textContent = label;
  b.className = style;
  b.onclick = action;
  return b;
}

const menu = $("#menu");
function offer(anchor, id) {
  const actions = game.actions(id);
  menu.replaceChildren(...actions.map((action) => {
    const command = action.includes(" ") ? action : action + " " + objects[id].name;
    return button(action, () => {
      menu.hidePopover();
      run(command);
    });
  }));
  menu.showPopover();
  const rect = anchor.getBoundingClientRect();
  menu.style.left = Math.max(6, Math.min(rect.left, innerWidth - menu.offsetWidth - 8)) + "px";
  menu.style.top =
    (rect.bottom + menu.offsetHeight < innerHeight - 8
      ? rect.bottom + 5
      : Math.max(6, rect.top - menu.offsetHeight - 5)) + "px";
  menu.firstChild.focus({ preventScroll: true });
}
function item(id, label, style) {
  const node = button(label, () => offer(node, id), style);
  node.setAttribute("aria-haspopup", "true");
  return node;
}
function list(node, ids) {
  node.replaceChildren(...ids.map((id) => {
    const tag = game.state.open.includes(id) ? " · open" : id === "lantern" && game.state.lit ? " · lit" : "";
    return item(id, objects[id].name + tag, "chip");
  }));
}
// Only names currently in reach become actionable, including in past replies.
function paragraph(text) {
  const p = document.createElement("p");
  const names = [...game.nearby(), ...game.bag()].flatMap((id) => [objects[id].name, ...objects[id].aliases]);
  if (!names.length || game.state.reported) {
    p.textContent = text;
    return p;
  }
  const pattern = new RegExp("\\b(" + names.sort((a, b) => b.length - a.length).join("|") + ")\\b", "ig");
  for (const word of text.split(pattern)) {
    const id = game.resolve(word.toLowerCase());
    p.append(id ? item(id, word, "word") : word);
  }
  return p;
}
const grid = ["1/2", "2/3", "3/2", "2/1", "1/4", "3/4"];
const compass = directions.map((dir, i) => {
  const b = button(i < 4 ? dir[0].toUpperCase() : i === 4 ? "Up" : "Down", () => run(dir));
  b.style.gridArea = grid[i];
  $("#compass").append(b);
  return b;
});
const bottle = item("bottle", "", "bottle");
bottle.setAttribute("aria-label", objects.bottle.name);
const chestItems = ["gold", "letter"].map((id) => {
  const sprite = item(id, "", "chest-item " + id);
  sprite.setAttribute("aria-label", objects[id].name);
  $(".picture").append(sprite);
  return { id, sprite };
});
$(".picture").append(bottle);

function render() {
  const s = game.state;
  bottle.hidden = s.room !== "beach" || s.places.bottle !== "beach";
  bottle.classList.toggle("uncorked", s.open.includes("bottle"));
  const index = Object.keys(rooms).indexOf(s.room);
  const title = rooms[s.room][0];
  const art = $("#art");
  const vault = s.room === "vault";
  const open = vault && s.open.includes("chest");
  for (const { id, sprite } of chestItems) {
    sprite.hidden = !open || s.places[id] !== "chest";
  }
  art.classList.toggle("vault", vault);
  art.classList.toggle("chest-open", open);
  art.style.backgroundImage = open ? "" : "url(data/" + Math.floor(index / 4) + ".png)";
  art.style.backgroundPosition = vault ? "" :
    (index % 2 ? 99 : 1) + "% " + (index % 4 >= 2 ? 99 : 1) + "%";
  art.setAttribute("aria-label", vault ? title + ". " + game.describe("chest") : title);
  $("#number").textContent = s.ending ? "The end" : "Location " + String(index + 1).padStart(2, "0");
  $("#title").textContent = title;
  $("#visited").textContent = s.seen.length + " of " + Object.keys(rooms).length + " places explored";
  compass.forEach((b, i) => {
    const dir = directions[i], to = exits[s.room][dir];
    b.disabled = !to;
    b.classList.toggle("blocked", !!to && !!game.barrier(to));
    b.title = dir + (to ? " · " + (game.barrier(to) || rooms[to][0]) : " · no exit");
    b.setAttribute("aria-label", b.title);
  });
  const log = $("#log");
  log.replaceChildren();
  for (const [command, message] of transcript) {
    if (command) {
      const p = document.createElement("p");
      p.className = "command";
      p.textContent = "› " + command;
      log.append(p);
    }
    // Refresh room descriptions even when replaying a saved beach transcript.
    const beachView = s.room === "beach" && (!command || parse(command).verb === "look");
    log.append(paragraph(beachView ? game.look() : message));
  }
  log.scrollTop = Math.min(log.scrollHeight, log.lastChild.offsetTop - log.firstChild.offsetTop);
  list($("#bag"), game.bag());
  if (!game.bag().length) $("#bag").textContent = "Nothing yet";
  const items = $("#items");
  list(items, game.nearby());
  if (s.reported) {
    items.replaceChildren(
      ...(s.ending
        ? []
        : ["Books", "Boat"].map((choice) => button(choice, () => run(choice), "chip choice"))),
    );
  }
  $("#here h3").textContent = s.reported ? "Your finder’s share" : "In sight";
  $("#here").hidden = !items.childElementCount;
  try {
    localStorage.setItem(saveKey, JSON.stringify({ state: s, transcript }));
    $("#save").textContent = "✓  Saved on this device";
  } catch {
    $("#save").textContent = "Saving unavailable in this browser";
  }
}

const input = $("input");
function run(command) {
  if (!command.trim()) return;
  const before = game.state.room;
  const response = game.command(command);
  if (game.illustration === "map") {
    $("#chart p").textContent = response;
    $("#chart").showModal();
  }
  if (before !== game.state.room) transcript = [["", response]];
  else transcript = [...transcript.slice(-19), [command, response]];
  input.value = "";
  render();
}
$("article form").onsubmit = (event) => {
  event.preventDefault();
  run(input.value);
  input.focus();
};
$("#help").onclick = () => run("help");
const dialog = $("#reset");
$("#restart").onclick = () => dialog.showModal();
dialog.onclose = () => {
  if (dialog.returnValue !== "yes") return;
  game = new Game();
  transcript = [["", rooms.attic[1]]];
  input.value = "";
  render();
};
if (!transcript.length) transcript.push(["", rooms[game.state.room][1]]);
render();
