# Riddle · The Lost Post of Brine Bay

On your eleventh birthday, a gull wakes you up. Down on Bottle Beach, the tide
has left a message that took a very long time to arrive.

Open [index.html](index.html) directly in a modern browser. No build or server
is needed. The room sheets (`0.png` through `4.png`), open chest and sprites (`vault.png`) and the transparent
`bottle.png` sprite live in `data/`. On another
checkout, fetch them with `zippy pull --game riddle` after the assets have
been published to your [configured store](../../README.md#get-game-data).

The closed chest occupies the lower-left room in `4.png`. The top 384 × 256
pixels of `vault.png` show the empty open chest. The bottom strip contains
the gold on the left and letter on the right. Click either item inside the
open chest to see its actions.

## Playing

Click gold words or items to see actions. Solid compass points mark open paths.
A dashed point gives a clue about a blocked path. The satchel holds your things.
You can also type commands.

- Try `inspect desk`, `open drawer`, `take matches` or `drop it`.
- Use `n`, `e`, `s`, `w`, `u`, `d` or full directions. Type `look` to look around.
- Try `i` for inventory, `map` after finding the chart, or `help` for more examples.

The browser saves your current adventure locally after each action when storage
is available. Keep using the same browser and file path to resume. Restart
asks before clearing your progress. Click the bottle in the surf to interact
with it. It disappears when taken and reappears if dropped on Bottle Beach.

## Development

- `world.js` defines rooms in illustration order, two-way connections, objects and aliases.
- `engine.js` parses commands and owns the game rules. A game's state can round-trip through JSON.
- `ui.js` handles input, rendering and saves. The menus submit ordinary commands.
- Run `node test.mjs` with Node 18+ or `deno run --allow-read=. test.mjs` here to check the artwork and play both endings. The test contains spoilers.
