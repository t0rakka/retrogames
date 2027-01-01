# Commando

[Restore the game data](../../README.md#workstation-setup) first. Run the commands below from `games/commando/`.

C++20 port of the supplied COMMANDO V5.0 tape. The desktop build requires Mango with Vulkan, window and audio support. Remix opens by default. Use `--classic` to launch with the original C64 graphics and tape audio.

See [WebGPU build and controls](web/README.md) for the browser version.

```sh
cmake --preset default
cmake --build --preset default
ctest --test-dir build --output-on-failure
./build/commando
```

Both development presets use Ninja, Release and `build/`. The `default` preset uses your local Mango installation. To use the vcpkg toolchain, set `VCPKG_ROOT` to your vcpkg checkout and run these commands from the project directory.

```sh
cmake --preset vcpkg
cmake --build --preset vcpkg
```

When switching between these two presets, start with a clean build directory to clear the previous toolchain cache.

## Minimal release

### Build dependencies

* CMake 3.21+, Ninja, a C compiler and a C++20 compiler.
* Vulkan SDK, glslang for shader compilation, fmt for formatting and Zstd for archive compression.
* The repository's shared `../../cmake/` directory and a Mango source checkout at
  `../../../mango`. For another location, pass `-DGAME_MANGO_ROOT=/path/to/mango` when configuring.
* A working `mango-compress` on PATH to pack the game data. You can also pass
  `-DMANGO_COMPRESS=/path/to/mango-compress` when configuring.

### Windows x64 setup

Use an x64 Visual Studio Developer PowerShell with MSVC and the Windows SDK.
Set `VCPKG_ROOT` to your vcpkg checkout. The release preset uses the static
MSVC runtime, so install the matching libraries even if you already have
the `x64-windows` packages.

```powershell
& "$env:VCPKG_ROOT\vcpkg.exe" install fmt:x64-windows-static glslang:x64-windows-static zstd:x64-windows-static
```

The default glslang package works without the optional SPIR-V optimizer.
If you enable `glslang[opt]`, vcpkg also installs `spirv-tools` and `spirv-headers`.

### Build and package

Run these commands from `commando/`.

```sh
cmake --preset release
cmake --build --preset release
```

This builds static Mango in `build/release/mango/`, packs the data and tests
the staged game. Only JPEG and PNG are registered. Import3D, OpenGL, WebGPU,
FreeType and HarfBuzz are disabled. The release uses stb_truetype for fonts.
If Mango changes its built-in image registrations, review `../../cmake/GameImageRegistry.cpp`.

If you configured before installing the static packages, CMake may have
cached paths under `x64-windows`. Refresh just those paths and rebuild.

```powershell
cmake --preset release -Ufmt_DIR -Uzstd_DIR -Uglslang_DIR
cmake --build --preset release
```

On Windows the ZIP and checksum appear in `build/release/dist/`. Packaging rejects
unexpected DLL dependencies. The ZIP contains `commando.exe`, `commando.hbs`
and `README.txt`. Review the combined notices before distribution.

Packaging runs headless gameplay tests. To verify window creation and Vulkan
rendering too, extract the ZIP and run this from its `Commando` folder on a
Windows PC with a Vulkan 1.3 driver. A successful run exits with code 0.

```powershell
(Start-Process .\commando.exe -ArgumentList '--smoke' -Wait -PassThru).ExitCode
```

For signing, use the configuration below and run
`cmake --build --preset release --target portable-signed`.

Other platforms stage the three files in `build/release/dist/Commando/`.
The executable still uses system libraries, including Vulkan and glslang.

## Project layout and packaging

Keep the shared [2D engine](../../engine/) in the repository root. Pull game data before configuring.

* `source/` contains the C++20 code and generated `logic.inc`.
* `data/` is the gold master. Edit the game’s JPEG, PNGs, fonts, MP3s, WAVs, unpacked `commando.bin` and `demo.input` here. The archive excludes editing inputs in `data/inputs/`.
* `tools/` contains optional Python scripts. The original tape and editing inputs live in `data/inputs/`.
* `archive/` and `temp/` hold local snapshots and experiments. Git ignores both directories.
* `build/` contains only generated output.

### Pack on demand

Install `mango-compress` on PATH before configuring CMake. Run the following command from `build/`.

```sh
ninja pack
```

From the project directory the equivalent is `ninja -C build pack`. Each invocation deletes the previous `build/commando.hbs` and packs the runtime files in `data/` from scratch, excluding `inputs/`. Ordinary builds leave an existing archive untouched and never create a missing one.

Packing defaults to Zstd level 22. To try a faster setting, run `cmake -S . -B build -DCOMMANDO_ZSTD_LEVEL=15` and then `ninja -C build pack`. CMake remembers the level until you change it or recreate the build directory.

The executable uses `commando.hbs` beside itself when present. To preview loose edits, move or delete the archive and restart. Without the archive, the executable reads the project’s `data/` directly, regardless of the working directory. To distribute a packed build, copy the executable and archive together. The destination still needs the Mango shared libraries and Vulkan runtime.

The Help screen shows the CMake project version.

### Windows portable ZIP with installed Mango

Use an x64 Visual Studio Developer PowerShell with CMake 3.21+, Ninja, MSVC,
the Windows SDK, Mango and `mango-compress` on PATH. Use a clean build
directory when changing platforms. From `commando/`, run

```powershell
cmake --preset default
cmake --build --preset default --target portable
```

Substitute `vcpkg` for `default` in both commands if needed. The test ZIP
ends in `-unsigned.zip`. For a public build, configure one signing method
below, then run

```powershell
cmake --build --preset default --target portable-signed
```

Both targets rebuild the game and its HBS archive, stage the Release files
in a clean folder and run the staged executable with `--test` and a reduced
PATH. CMake follows DLL imports with dumpbin or objdump and includes the
MSVC redistributable runtime from the toolchain. If dependency resolution
fails, configure with e.g. `cmake --preset default "-DPORTABLE_DLL_DIRS=C:/mango/bin;C:/deps/bin"`.
Use trusted release directories only. Dynamically loaded plugins may require
additional packaging. Windows and GPU drivers supply the Vulkan runtime.

The signed target uses SignTool on the staged EXE, timestamps it with RFC 3161,
and checks Authenticode trust and timestamp presence. Signing and verification
warnings fail the target. DLLs retain their original signatures. The EXE
signature does not cover the HBS, DLLs or ZIP. After a successful build, use
the versioned ZIP and its SHA-256 file under `build/dist/`. A failed run can
leave a previous release there. Never publish from a failed build.

#### Signing setup

Install a recent Windows SDK with SignTool. If the developer shell cannot
find it, pass `-DPORTABLE_SIGNTOOL=C:/path/to/x64/signtool.exe` when configuring.
Keep private keys and credentials outside the repository. Use one of these
options in the PowerShell session that runs the signed target.

* **Windows certificate store.** Obtain a publicly trusted Authenticode
  code-signing certificate. Install the provider's token or cloud key driver
  so SignTool can access the private key via Current User → Personal.
  Select your certificate by its 40-character thumbprint. This identifies
  the certificate. Both the file and timestamp use SHA-256.

  ```powershell
  Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Format-List Subject,Thumbprint,NotAfter
  $env:COMMANDO_SIGN_THUMBPRINT = 'paste your certificate thumbprint here'
  ```

  The provider may ask for a PIN. This route uses DigiCert's timestamp service.

* **Microsoft Artifact Signing.** Complete [Public Trust identity validation](https://learn.microsoft.com/en-us/azure/artifact-signing/quickstart),
  create a Public Trust certificate profile, and assign the Artifact Signing
  Certificate Profile Signer role. Follow the [SignTool integration guide](https://learn.microsoft.com/en-us/azure/artifact-signing/how-to-signing-integrations)
  to install the matching .NET runtime and client, create metadata.json with
  the endpoint, account name and profile name, and sign in with an authorized
  identity. Use the same architecture for SignTool and the client DLL.

  ```powershell
  $env:COMMANDO_SIGN_DLIB = 'C:\Signing\x64\Azure.CodeSigning.Dlib.dll'
  $env:COMMANDO_SIGN_METADATA = 'C:\Signing\metadata.json'
  ```

  This route uses Microsoft's timestamp service.

Before publishing, review redistribution permissions and notices for the
bundled files. Download the ZIP over HTTPS on a clean Windows PC with a
Vulkan 1.3 driver, use Extract All, and launch `Commando\commando.exe`.
Check the publisher under Properties → Digital Signatures, then test both
graphics modes and sound. [SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)
can still warn on new downloads, including EV-signed releases.

The Remix title uses `data/fonts/Roboto-BlackItalic.ttf` and includes its license in `data/fonts/LICENSE.txt`. Vulkan and WebGPU draw the start prompt and Help shortcut once at double resolution. The centered prompt flashes every 1.2 seconds. Classic retains its original level previews.

## Graphics

The game starts fullscreen. Press F or F11 to switch to a 1280×768 window. Remix draws at **640×384**. The playfield is 640×336 with a 48-pixel instrument panel. Character movement, hit detection, scrolling and replay data stay in the original coordinates. Classic draws its existing 320×192 indexed pixels into exact 2×2 blocks before presentation.

The game loads the images in `data/art/` on startup. Edit them and restart to preview. The decompressed C64 graphics remain in `data/commando.bin`.

| File | Layout |
|---|---|
| keyboard.png, mouse.png | Illustrated controls for F1 Help |
| station.png | Stage 1 field radio rack. Run `python3 tools/equipment.py` with librsvg and DejaVu Sans to regenerate all three sprites |
| title.jpg | Remix title painting centered and cropped to fill the 640×384 canvas |
| sand.png | 384×384 sand detail with grass, soil washes, chips and fallen leaves baked over 640×3136 world pixels at load time |
| materials.png | Masonry and asphalt above steel bridge plates and timber decking |
| river.png | River and trench soil above steel doors and concrete |
| outpost.png | Three rows of scenery including cliffs, pillbox, tower, hangar, sandbags, steel barricade, crate, barrel and rubble |
| airfield.png | Parked plane and mossy boulders above a crag and ruins |
| vehicles.png | Motorcycle, jeep, truck and the wreck by the Area 2 hangar in 128×128 cells. The renderer adds rust, bullet holes, fire and smoke |
| huey.png | Insertion and patrol helicopter, with both rotors drawn separately |
| lettering.png | Two sizes of menu and HUD lettering. The larger glyphs supply fallback labels on devices without the storage image features needed by the Vulkan font renderer. Rebuild with `python3 tools/lettering.py` using Pillow and Lato Heavy |
| general.png | Two 64×64 strides for the officer at the gate |
| jungle.png | Two rows of two transparent cells, palm and shrub above rock and flower clump |
| undergrowth.png | Four edge plants in a 2×2 sheet, fern, fan palm, monstera and bromeliad |
| troops.png | 1920×320 sheet of 64×64 cells, with player, three enemy palettes and prisoner in successive rows |

The first 15 columns hold three strides each for north, northeast, east, southeast and south. West-facing poses mirror the corresponding east-facing cells. Columns 15–25 (zero-based) follow the remaining pose enum in `cast.hpp`. The last four cells are back-facing throw frames. `python3 tools/troops.py` regenerates the infantry and general sheets from the pixel drawings using Pillow and overwrites manual edits. The player plates are drawn in `tools/hero.py` with a one-pixel dark outline and binary alpha. The renderer projects each pose onto the ground for both facings at load time. The scenery textures were generated for this project. Remix reads the map directly for gameplay terrain. The road boundary tiles define the two slopes at the airfield junction. The sand texture continues under transparent scenery. Remix reads the original screen codes for names, ranks and reports and draws the letters at native resolution.

The Vulkan renderer decodes `art/title.jpg` with Mango’s `vulkan::TextureDecoder` at startup and samples the returned image directly. Startup diagnostics show the selected decoder, staged byte count and any fallback reason. The headless tests use a CPU copy of the painting so they can run without Vulkan.

[renderer.hpp](source/renderer.hpp) configures the shared [engine](../../engine/).
The engine manages Vulkan and WebGPU pipelines, atlas uploads, frame slots,
sprite compositing and presentation. Commando decodes the map, prepares the
terrain and cover mask, and supplies the title layout and effect shaders.
Headless checks use software drawing. Classic retains its indexed CPU renderer.

`raster.hpp` keeps a separate per-pixel cover buffer with alpha and depth. A unit's feet determine whether its pixels and shadow are behind a trunk, rock or sandbag. The overpass uses each slot's original priority flag at $043d so vehicles on the deck and troops in the tunnel can occupy the same screen pixels. Palm crowns fade as units approach. Shots and the player marker draw above the leaves. The marker stays visible while crossing under the road.

Running kicks up sand based on distance travelled in world coordinates. Smoke, dust and sparks advance on simulation ticks, so pausing freezes them. Throws, rescues, falls and pit deaths use the same character drawings as running. Remix follows the death timer across blank Classic frames to keep the fall visible.

## Playing

Mango 3.20.0 or newer handles mouse input. During play, Esc or P opens the pause menu and releases the pointer. Losing focus also pauses play. Press Esc or P again to resume. Choose Resume or Main Menu with W/S or the arrow keys and press Enter or Space, or click a button. Use `--free-cursor` for desktop play without pointer lock. Menu buttons and volume drags use the visible cursor.

Use `./build/commando --trainer --skip-intro` for quick testing. Trainer prevents player damage in both graphics modes and stays active across restarts. The window title shows when it is on.

Remix opens with rolling copper bars and a looping sine scroller. The game atlas, title JPEG and sound effects load in the background. The intro plays the original C64 menu music. Press **Space** to start the main MP3 and continue. If loading is still underway, the intro keeps animating with a loading prompt and opens the title automatically when ready. Use `--skip-intro` to go straight to the title. Classic and demo launches bypass the intro automatically.

In Remix, walk over the hopping LASER case before the field radio along the left edge of the first stage. The red sight follows the rifle’s aim and stays equipped across lives and stages until a new game. The bunny’s laser is bright blue.

On Vulkan and WebGPU, each laser uses the engine’s beam renderer with two 49-pixel-high RGBA16F strips aligned to the beam. A separable Gaussian spreads the bright core before the renderer adds it to the SDR scene. These passes run only when the beam is visible, with or without the CRT effect.

The Commodore 1084-inspired CRT effect starts enabled in both styles. A final presentation pass adds bright phosphor glow, pronounced scanlines, a staggered RGB slot mask and darker corners. The color channels separate slightly near the edges. A short phosphor afterglow uses the preceding frame with exponential attenuation based on frame time. Changing graphics modes clears the afterglow. Launch with `--no-crt` for direct presentation or `--debug` for god mode and the F2 toggle. Debug mode includes all trainer protection.

| Control | Action |
|---|---|
| Z or left mouse button | Start, fire, select a letter or leave the leaderboard. In Remix, tap for three rounds or hold for automatic fire |
| R, X or right mouse button | Reload early in Remix. Empty magazines reload automatically |
| WASD or arrows | Move and aim. In Remix, hold direction to slide along walls and around nearby corners |
| Space | Skip the intro, start from the title, select a letter, leave the leaderboard or throw a grenade during play |
| F2 | Toggle CRT in debug mode only (`--debug` or `?debug` in the browser) |
| G | Toggle pixel gore in Remix. Turning it off clears the pools, bloody boot prints and fragments |
| H | Show high scores or click Highscore on the Remix title screen |
| Enter | Skip the helicopter arrival or submit a name without shooting END |
| P / M | Pause gameplay / mute sound |
| Tab | Switch between Remix and Classic with a music crossfade |
| T | Compare the reviewed Remix WAVs with the alternate recordings in `data/sfx/trial/` |
| F1 | Open or close Help. Click Help on the Remix title screen to open it. |
| Shift+R | Restart with a fresh game in Area 1 |
| R during demo | Take over from demo mode with a fresh game |
| F or F11 | Toggle fullscreen, including during the intro |
| Esc | Pause or resume gameplay. At the main menu, open the quit dialog. Confirm with Y or cancel with N / Esc. |

A fresh Remix mission starts with a 2.52-second helicopter drop. The demo input and game clock wait until touchdown and departure. Enter skips it, P pauses, and switching to Classic immediately hands control back. Respawns start directly in play.

Tap Z repeatedly for successive shots. A qualifying score opens the original shooting gallery. Aim at a letter and press Fire or Space, up to eight characters. The last two targets in the bottom row erase and finish. The eight scores persist in `~/.commando-scores` when a home directory is available. You can also visit the board from the title. Unranked games go straight to the board. In Remix, the high-score music loops until you press Fire or Space to return to the menu. Classic also returns automatically after a timeout.

Clear each area and defeat the wave at the gate. The character walks through the exit automatically. After the third area the game shows the finale and mission message, then cycles back with your score and lives intact.

## Playback and export

Remix streams the three stereo MP3 remasters and keeps the original effect sequencer running. A spoken “Commando” plays once when the Remix title appears. The main theme loops continuously from the title into gameplay. Each Remix magazine holds 30 rounds. A tap fires up to three rounds and holding Z or the left mouse button continues automatically. Reloading takes one second of game time. Spare magazines are unlimited. The recorded demo uses the original controls to preserve its timing. Press T to switch between the two effect banks. Stage reports and visits to the leaderboard with H pause the theme and then resume it at the same sample. Closing the game-over leaderboard starts the theme over. Both music paths advance together so switching with Tab preserves the playback position. The three MP3s live in [data/music](data/music/) and the scene MP3s and WAV effects live in [data/sfx](data/sfx/). See the [sample shopping list and music slots](tools/AUDIO.md) for WAV filenames and suggested recording lengths. Classic keeps its original synthesized soundtrack. Remix waits for the stage-complete track to finish before advancing. Press Z once the message is complete to skip ahead.

* `./build/commando --demo --sfx` starts with the trial WAVs. Press T to compare subsequent sounds without restarting the music or replay. The title bar identifies the active set.
* `./build/commando --demo` plays through the three areas from ordinary controller input. The demo ends at the title without writing scores.
* `./build/commando --tracks` writes menu.wav, name.wav and report.wav to the working directory. Existing files are skipped. The [ready-to-edit WAVs](data/inputs/audio/source/) use 48 kHz mono PCM.
* `./build/commando --wav` converts the main music in the local dump to `commando.wav` in the working directory. It stops at the first sequence wrap, about 3 minutes 56 seconds. It leaves an existing WAV untouched. The file is 48 kHz mono 16-bit PCM with no gameplay effects.
* `./build/commando --smoke` presents twelve silent Vulkan frames plus any extra loading frames, exercising the Space transition. Add `--debug` to exercise the F2 CRT toggle. Add `--demo` to sample all three areas and exercise Tab twice.
* `./build/commando --test` runs the headless CTest suite.

## Implementation

Normal builds use the restored dump and generated logic.inc. To regenerate from the original tape, install py65 1.2.0 in a Python environment, then run these commands from this directory.

```sh
python3 tools/extract.py data/inputs/commando.t64 data/commando.bin
python3 tools/translate.py data/commando.bin source/logic.inc
python3 tools/reference.py
```

* extract.py runs the two loader stages offline from $0812, bypassing BASIC relinking and ROM display setup. The dump captures flat memory on entry to $0850. It has no ROM images or device state.
* translate.py follows branches and the three dispatch tables in the dump. It writes native C++ functions with address suffixes, direct calls and local branches. The code uses byte registers, flags and original RAM offsets. The runtime has no instruction decoder or CPU execution loop.
* game.hpp implements the $08cb loop at 50 Hz and the surrounding screen transitions. The map bases are $6000, $8000 and $a000. The original progression skips index 2. Text pages, the title sprites, player animations and the default score table all come from the dump.
* render.hpp composites multicolor characters and sprites from $c000–$ffff and the split HUD charset at $d000. remix.hpp uses the original tile, sprite and priority information to draw the new terrain, soldiers, HUD and effects. effects.hpp loads optional WAV replacements for Remix. Palette, sprite priority and raster timing are approximations. The random seed is fixed.
* wavetable.hpp runs the translated playback driver on its own copy of the dump. The three voices use oversampled pulse, triangle, saw and noise tables, variable pulse width, oscillator sync, ring modulation and volume envelopes. Mango audio receives 48 kHz frames. The synth approximates the SID sound and does not model analog filters or cycle-level register writes.

## Verification

reference.py fingerprints the original routines with display waits stubbed. tests.hpp checks the same state on an 800-frame respawn run and all 5,467 gameplay frames of the three-area demo. demo.input contains one byte per PAL tick, with active-low joystick bits and bit 7 set for a grenade. The remaining 1,320 ticks cover intermissions and the finale. Separate tests check the title cycle, shooting a name, saving and reloading the table, and returning to play. The audio test checks all 25 output registers for 18,000 ticks across the three music selections and effect triggers, plus PCM output levels and mute.

The Classic pixel regression covers the title and 136 frames from the demo. Additional tests check scrolling alignment, fortress masonry and scenery placement and exercise bridge priority, foreground cover, footstep dust, throws, death animation continuity, keyboard and mouse controls, first-stage boss music on retry and the Remix sound samples.
