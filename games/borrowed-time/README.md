# Borrowed Time • playable preview

[Restore the game data](../../README.md#workstation-setup) first. Run the commands below from `games/borrowed-time/`.

## Build and play

Both D64 images belong in `data/`. Use Python 3.9 or newer. The build uses only the Python standard library.

```sh
python3 tools/build.py
```

On Windows with the Python launcher, use `py -3 tools/build.py`.
Open **build/borrowed-time.html** in a browser. This generated file works
offline and can be copied to another machine.

Run `node tools/test.js` with Node 18 or newer for regression checks.
Neither Python nor Node is needed to play the built file.

## Web preview and publishing

The same build produces **build/site/index.html** for static hosting.
To preview it locally, run the following command and open
[the local game](http://127.0.0.1:8000/). Press Ctrl+C to stop the server.

```sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/site
```

Publish the contents of `build/site/` from a working copy with data installed.
A fresh source-only checkout needs the separate data store or ZIP first.

Saves remain in the player's browser. The hosted game, local server and
offline file use separate storage and do not sync saves.

## Playing

Type commands and press Enter. Try LOOK, EXAMINE GUN, INVENTORY, and
ANSWER PHONE when it rings. The timing varies. The arrow keys recall commands.
The compass highlights available directions in gold, including Up and Down.
Clicking one enters the same command as typing it. A route may be dangerous.
Checking exits runs the interpreter on scratch memory without using a turn.
Click an underlined word in the transcript to see action suggestions.
Opening or dismissing the menu costs no turn. A verb sends a command to
the parser, which can still refuse it. **+ Command** inserts the noun into
your draft instead. Escape closes the menu. Suggestions use the original
vocabulary and a hand-written set of verbs for each kind of object.
Click a verb ending in … or an inventory item to build a command.
Choose **BW**, **COLOR** or **REMASTER** from the Art menu. Tab in the
command field cycles through them without consuming a turn. REMASTER is
the default. Choose **1:1** for one display pixel per source pixel or **Fit**
to fill the available width with whole copies of each pixel. BW and COLOR use the original disk graphics.

## Remastered art

The build embeds `data/remaster.png` in both HTML files. Edit the atlas
and rebuild to change the artwork. The 1656 × 1904 RGBA image contains
nine 184 × 112 tiles per row. All indices start at zero and run left to right.

* Tiles 0–71 follow picture order. Case files 63–69 retain the original
  lettering on new folder artwork.
* Tiles 72–144 are transparent overlays in sequence and frame order.
  Each displays over its base scene. Blank tiles restore the base scene.
  Motion is reinterpreted for the redraws using the original frame delays.
* The 22 item icons occupy a strip starting at (184, 1792), each 40 × 28
  pixels, in the order of the disk's object picture table.

Save and Load use the original ten slots. Saves live in the current
browser profile. Local file storage can vary with browser and path, so keep
the HTML at the same location. If storage is blocked, saves last only for
the current session. Existing disk saves are excluded. Both D64s stay unchanged.

## Implementation notes

* Disk one contains the 6502 adventure interpreter. The build takes file
  offsets 0x4a00 through 0x5dff and the preview loads them at $0800.
  The interpreter runs its own parser, scripts, puzzles and room transitions.
  The host handles calls through the $4ece jump table. This skips the boot
  sequence, drive operations and disk prompts.
* Disk two becomes a continuous byte array by omitting track 18. Its header
  contains 24-bit offsets to the picture, object and animation indexes at
  0x267b8, 0x26968 and 0x269ec. The first 34 bytes populate $20–$41.
  The save area starts at 0x2891c with a slot number and 137-byte records.
* The decoder preserves 92 × 112 double-width pixels, the even and odd
  scanline passes, run-length encoding, masked items and animated patches.
  The first four pictures use region-specific color. Others have whole-scene
  palettes. Animation speed and the four grayscale levels are approximate.

This is an offline browser prototype. It doesn't emulate the original C64
interface, sound hardware or exact timing. The 6502 implementation covers
the adventure interpreter's instruction subset. Checks exercise the opening
through the hotel, death and restart, saving and restoring, and decoding
the artwork. A full story playthrough remains to be tested.
