# Mindshadow

[Restore the game data](../../README.md#workstation-setup) first. Run the commands below from `games/mindshadow/`.

A playable browser preview built from the supplied C64 program and disk A. Run these
commands in this directory with Python 3.9+ and Node 18+.

```sh
python3 tools/build.py
node tools/test.js
```

Open `build/mindshadow.html` offline. The identical static site is in
`build/site/index.html`. Neither Python nor Node is needed to play.

Try TAKE SHELL, LOOK AT SHELL, INVENTORY, NORTH and GO HUT.
Click a gold compass direction to move. The compass checks routes on a
copy of game memory without spending a turn. Some routes can be dangerous.
Click a gold underlined word for suggested actions. + Command inserts the
word into your draft. Escape closes the menu without taking a turn.
Use ↑ and ↓ for command history. Click or type Y or N at the
retry and quicksave restore prompts.
Save and Load use one native quicksave slot. The browser stores this
slot locally when storage is available. Offline and hosted saves are
separate. Tape access is unsupported.

## Artwork

Use **Visuals** to switch between **Remastered** (default) and **Classic** without taking a turn.
Remastered uses a 320 × 160 RGBA image per scene. Classic uses the VIC-II
renderer. Fit repeats pixels at the largest whole scale that fits the column.
1:1 draws one physical display pixel per artwork pixel.

The atlas in `data/remaster.png` is ten tiles across and ten down, in
disk order. Tiles 1–93 are game pictures and 94–100 are disk B tutorial
illustrations. The playable preview starts on the beach. The title image
and tutorial are included as artwork only. The 20 inventory icons in
`data/items.png` are arranged in five columns of 96 × 96 pixels.

The build reads the illustration records and room descriptions from
`Mindshadow_A.d64`. A13, A32 and A70 have damaged drawing data. Classic
skips the damaged runs and Remastered reconstructs the missing details.
The disk images stay unchanged. The browser uses these records in place
of waiting for a tape volume.

## Implementation

The directory entry at track 18 sector 1 points to a single 188-block
program. The build follows the sector chain from track 17 sector 0.
The CPU loads the PRG at $0801 and runs both unpackers, substituting
SYS 2061 for BASIC RUN and starting the game at $0800 after unpacking.
The original parser and room scripts run on the 6502. The browser
captures output at $1AAF and supplies keys at $1D59.

The VIC-II bitmap starts at $2000 with screen colors at $3C00. The CPU
keeps banked I/O separate from RAM. The original display doubles the width of each of the 160 × 160 multicolor pixels. Idle animation runs on a private
memory copy at an approximate rate and respects reduced motion.

Tests decode all 93 game records and check the opening island and selected later rooms. A complete playthrough remains unverified. Sound and exact
C64 timing are not emulated.
