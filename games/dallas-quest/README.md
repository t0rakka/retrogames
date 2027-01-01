# The Dallas Quest (C64)

[Restore the game data](../../README.md#workstation-setup) first. Run the commands below from `games/dallas-quest/`.

Open [the standalone game](build/dallas-quest.html) in a browser.
Use Start game for immediate play or Play intro music to hear the theme.
Enter a command, use the compass, or choose Look, Inventory or Clue.
Save and Load use nine slots in this browser's local storage. Keep the
same page location to reuse them. The original disk saves are excluded.

## Build and test

From this directory run `python3 tools/build.py` with Pillow installed,
then `node tools/test.js`. The builder writes the same offline HTML to
`build/dallas-quest.html` and `build/site/index.html`.

The JavaScript 6502 interpreter is adapted from Borrowed Time. It runs the
game PRG to the next input request. Disk I/O, keyboard input and the
transcript are handled by the browser. The canvas renders the original
bitmap and item sprites at prompts with integer pixel replication. The
scrolling credits and intermediate animation frames are skipped. The
three-voice Web Audio synthesizer uses the game's timed SID writes with
approximate envelopes and waveforms. It omits analog filtering.

## Art and music

Use **Art & music** to switch between **Remastered** (default) and **Classic**
at any prompt or on the title screen. The browser remembers the choice.
Classic uses C64 hardware sprites and SID synthesis. Remastered uses
transparent sprites tied to the same object states. The music driver
supplies the pitch and gate timing for synthesized electric piano and
picked strings. Sound effects retain the SID sound in both modes.
Switching during the theme preserves the playback position.

Both modes use integer scaling. See the
[atlas layout and art prompts](ART.md) for the remastered assets.

Run `python3 tools/extract.py` with Pillow installed. Open `build/title.png`
and `build/pictures.png` for the loading screen and contact sheet.
The individual PNGs are RGBA. View them at 100% or with nearest-neighbor scaling.

The 174,848-byte D64 has 35 tracks. Both PRG directory sizes read zero.
Following sector links yields an 8,257-byte loader at $0801 (SYS 2072)
and a 44,802-byte game at $0900 (entry $0901, embedded date 03/19/84).
The tool writes both PRGs to build/.

The loader has a 320×200 multicolor bitmap at $0900. The game uses a
track/sector table starting at $5950 and a run-length decoder at $3775.
Each complete background contains 32×12 character cells, or 128×96
double-width pixels displayed at 256×96. The preview uses approximate
VIC-II colors and omits runtime changes such as sprites and overlays.
The sheet keeps repeated scenes to show palette variations.
See build/pictures.csv for the table in entry ID order.

All 44 entries decode to 3,072 bytes, giving 40 distinct bitmaps.

## Picture 36

The original D64 has one damaged sector in the viper pit. Its picture
starts at T16/S11. The uncorrected stream expands to 6,257 bytes.
The second disk from `dallas_quest.zip` has the same 44,802-byte game
program. T16/S13 is the only sector that differs on tracks 1 through 17.
The extractor and HTML builder substitute the donor's 256 bytes from
`track16-sector13.bin` in memory. Neither disk file is modified.

The YES branch of the offer at $0DA6 reaches $0E78, which loads $24
and jumps to $68D2. Room 36 uses the table entry at $5996 and calls
the decoder at $3775 when lit. The test uses the supplied save in
slot 8 to reach the choice and exercises both outcomes. This save is
only used for local testing.
