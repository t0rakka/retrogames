# Neuromancer

[Restore the game data](../../README.md#workstation-setup) first. Run the commands below from `games/neuromancer/`.

## Native desktop build

The desktop port uses C++20 and Mango’s Vulkan window and audio mixer.
The CRT shader uses the shared `../../engine/crt.hpp` header.
Movement, sprite animation, pointer input and door checks run in native C++.
At build time, `tools/translate.py` follows jumps through the core program,
room scripts and overlays on the four D64s. It emits C++20 template calls
in `build/native/logic.inc`. The compiled blocks read live operands and check
each instruction because the game modifies code as it runs. A single-step
6502 fallback handles modified code, indirect entries and mid-block resumes.
The standalone browser preview remains separate.

Install Mango with Vulkan, window and audio support, FreeType, Python 3, CMake and Ninja.
From this directory run

```sh
cmake --preset default
cmake --build --preset default
ctest --test-dir build/native --output-on-failure
./build/native/neuromancer
```

For a static Mango build, run `cmake --preset release` followed by
`cmake --build --preset release` here. This builds and tests the game under
`build/release/` using the shared `../../cmake/` files and Mango sources from
`../../../mango` (override with `-DGAME_MANGO_ROOT=/path/to/mango`). It keeps
FreeType, JPEG and PNG and disables OpenGL, Import3D and Zstd. On Windows
set `VCPKG_ROOT` and install fmt, glslang and freetype for x64-windows-static.
The release executable still reads the source assets.

The desktop renders at 512 × 384 and starts fullscreen with the CRT filter on.
Pass `--window` to start in a 1024 × 768 window. You can combine it with `--debug`.
Press **F2** to switch between CRT and nearest-neighbor
scaling. The room occupies 512 × 246 pixels. The controls and dialogue use
the remaining 138 rows. Text is rasterized directly at the target resolution.
The game uses Mango's default visible system cursor, including on native Wayland.

The executable reads the source tree's four D64s and artwork at runtime.
On the title screen, use the arrows and Enter or click a row. **M** cycles
through Remix (*Chiba Nights*), Classic and Off. Classic uses disk 1's
SID driver and song data, synthesized at playback time. Both tracks loop
on the title screen and fade out during play. **F3** opens the title menu during play, where Resume
returns to the current session. Backspace backs out of the slot list or resumes.
**Esc** or **F10** opens the quit dialog. Press Y to quit or N to return.
Clicking Yes or No works too. F4 sends the original in-game escape key.
New Game prompts for a name of up to eight characters. Press Enter to start
or Esc to go back. A blank name uses Case or the default supplied with
`--name Molly`. Pass `--load 1` to resume a save. Press **F**, then **S** or **L**, then
**1–4** in the game. The Files panel shows each saved character’s name.
Choose **New Game** there to start over. Confirm with **Y**, then type a name
(up to eight characters) or leave it blank for Case. Press Enter or click Start Game.
Names and PAX message text preserve letter case. Hold Shift for capitals.
Commands, passwords and recipient names are converted to uppercase.

Native saves live in `~/.neuromancer/slot1.sav`
through `slot4.sav`, separate from the browser. The in-game SID routine runs silently because the combat engine waits for its timers.

Walk or fly in cyberspace with **WASD** or the arrow keys.
Use **Z** for Skills and **F** for Files. Menus and text fields keep their usual keys.
Hover over an icon to see its action and shortcut. Use Space to fire
or advance text, click on the lower panel, or type the menu shortcuts.
F1 pauses and F11 toggles between fullscreen and windowed mode. F11 restores
the last window size in this session, initially 1024 × 768. Use `--smoke` to test
twelve presented frames without accessing your save files.
Run `./build/native/neuromancer --debug` to prevent Constitution loss and show
the three-digit room ID in the window title. Use `--window --debug` to see the
ID while playing. The numbers match the artwork filenames and the exit editor.
Protection lasts for the session, including new games and loaded saves. It
does not refill missing health or change the save format.

The desktop game now has one presentation. A walk update takes up to three
steps, stopping at walls. Clicking a compass direction under the room text
walks toward that door. Manual movement cancels the route. Dialogue and shops
can interrupt walking. Click a reply, press its number, or use the arrow
keys and Enter. Space advances speech and leaves reply selection to you.
Use X to leave a shop. Enter, Space or a click returns from the final screen
to the title menu.

On the radar, solid yellow squares mark unvisited sites. A square turns
hollow blue when you reach the database welcome screen through cyberspace
or Comlink. Visits are stored per slot in the same `.pax` file as read
history. Older saves can recover visits to sites with read board posts.

Red shading on the cyberspace grid and radar marks areas beyond your
current flight limits. EasyRider removes the shading while it lets you
cross zone boundaries. Click **Jack Out** or press **X** to disconnect during
flight or ICE combat.

World Chess accepts both BattleChess variants. Full members can advance
through eight tournament ranks and choose **5. Challenge Morphy**.
BattleChess 4.0 adds 25 percentage points to tournament win chances, capped
at 100%. Against Morphy the chances are 25% with 4.0 and 12.5% with 2.0.

In combat, click a button just above the lower panel to run a program or use
a skill. ICE fights show ICE software. AI fights list learned combat skills
from the opening dialogue onward. Press Space to advance the dialogue.
Dimmed skills are unavailable. More attacks become available after you
breach the AI's weakness. Special programs appear for matching opponents.
Up to ten actions fit in two rows. **More** cycles through additional pages.
The **ICE** and **BUG** badges match the software list. Click during a shot
to queue the next program. The latest click wins. Probe displays its report
in the upper left without pausing for Space. **I** opens the full deck.
Combat and Debug remember their list positions separately.

Click the meter or press **M** in a room to cycle between credits,
constitution, time and date. **I** opens Inventory. Click a numbered row
and then an action, or use the highlighted keys. Use **X** to go back.
**Z** opens Skills and **R** accesses ROM. Space or a click dismisses
an empty list.

Press **P** to access PAX where available. Click a menu row or press its key.
Use Space or a click to continue reading. Enter confirms the recipient.
Press F4 or click Finish, then choose Yes to send or No to discard.
The Y and N keys also work.
X leaves a menu and M shows more entries where available.

At the Psychologist, select **Activate mindprobe** and type your thoughts.
Enter starts a new line. Press F4 or click Finish, then choose Yes or No.

Press **Tab** to open the notepad during play. The game and Comlink billing
pause while it is open. Right-click a word in a message, or select **Pick words**
in the notepad and click one or two words on screen. You can also type a note
using a space between the words. Press Enter or click **Save** to keep it.
Use **Edit** to add a password to an earlier note or delete the entry.

At a prompt, open the pad and click either word to insert it. Press Enter in
the game when ready. Each slot has a separate collection in `slotN.notes`.
Notes made before your first save stay in memory until you save the game.
After that, note edits are saved immediately to the active slot. Saving to
a different slot copies the current collection. A new game starts empty.

Comlink message boards show **NEW** until you open a post. **READ** posts
appear dimmed. Each save keeps its own read history alongside PAX history.

Comlink database sessions cost one chip credit every 2.4 seconds, including
time spent reading the welcome screen or entering a password. Press **F1**
to pause and resume. To refill the chip, select **2** at PAX and press **D**
to download credits from your bank account.

Compu-Judge fines stay outstanding until you access the bank in PAX.
The bank collects up to the available balance, including new deposits.
Credits carried on your chip are safe from fines.

Night City News articles and bulletin board entries change from **NEW** to
**READ** when opened. Once
you save or load a slot, PAX updates its companion file (e.g. `slot1.pax`)
automatically. Keep it alongside the matching `.sav` when copying a save.
New games and older saves without a companion start with all messages unread.

The headless test checks 56 starting backgrounds, 83 exits, PAX, court dialogue, menu and
disk controls, save restoration and the final encounter. The ending test
enters cyberspace, sets up the last encounter and supplies the combat win
flag. It runs the game's own eight dialogue entries, epilogue and final text.
These tests do not establish that the full quest is solvable from a new game.

## Remastering a room

1. Visit a room and press **F6**. The clean 512 × 246 PNG appears in
   `build/exports/`. Run `./build/native/neuromancer --export-room` to
   export the opening bar directly. Add `--load 1` to export a saved room.
2. Use the export as a guide. Save your edited PNG under the same name in
   `data/rooms/`. The Chatsubo is `data/rooms/room-000.png`. Keep the size
   and walkable area aligned. Leave the actors and interface out of the art.
3. Press **F5** to reload. A PNG takes priority over the bundled JPG for
   that room. The original bitmap remains available internally for missing
   artwork or changes made by the room script.

The renderer captures the room at $621B. It composites script changes and
sprites over the painting. The main panel reads the character cells written
by the original engine. Cyberspace flight projects the live database positions
onto a moving grid. You can also click the direction pad to navigate.
Some specialized screens, effects and sprites still use original artwork.
The browser build remains separate and uses original graphics. The included Liberation fonts are
licensed under the SIL Open Font License in `data/fonts/LICENSE`.

## Browser controls

Open `build/neuromancer.html` in a browser. Enter a name of up to eight
characters and choose **New game**. The first screen previews the opening
at the Chatsubo. Click or press Space when the text pauses.

| Control | Action |
| --- | --- |
| Arrow keys | Walk. In a menu, move the pointer. |
| Shift + arrows | Move the pointer over the action icons. |
| Mouse or touch | Point and select in the lower panel. Click to advance text. |
| Space | Joystick fire, or a space during text entry. |
| I / D | Items / disk menu. |
| Keyboard | Type answers and use the game's menu shortcuts. |
| Standard gamepad | D-pad for arrows, left stick for pointer, first button for fire. |

When the opening is over, walk right and then down through the gap in
the floor to leave the bar. The disk indicator changes automatically.

## Browser saves

Press D from the main controls, then S or L and a slot number from 1 to 4.
A saved slot is also available on the opening screen after a refresh.
The four slots are stored locally in the browser. If storage is unavailable,
saves last until the page closes. Keep the offline file at the same path.
A hosted copy and the offline file use separate storage.

## Browser build and tests

Run `python3 tools/build.py` and `node tools/test.js` here with Python 3.9+
and Node 18+. The standalone HTML and `build/site/index.html` are identical.
All four original D64 images are read-only inputs. The build clears the old
save sectors from the embedded copy of disk 1.

The browser replaces the initial name and load prompts, loads the bootstrap
blocks and starts the C64 engine at $4300. The game calls $4BEC and $4BEE
with a disk number, track and sector. The host resolves these against the
embedded images or the four browser save slots. The CPU runs the original
room logic and raster interrupts. A canvas renders the bitmap and sprites.

This is a silent preview with approximate timing. Tests cover the opening,
movement, menu selection, saving and restoring, a later room on disk 3
and a direct overlay read on disk 4. A complete playthrough, cyberspace
rendering and physical controllers remain unverified.
