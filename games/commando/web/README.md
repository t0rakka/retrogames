# Commando on WebGPU

Run these commands from `retrogames/games/commando`. The presets expect sibling
`mango`, `emsdk` and `retrogames` checkouts. Build the native `mango-compress`
tool in Mango's `build/tools` directory or put it on PATH. Use
`-DMANGO_ROOT=/path/to/mango` to select another Mango checkout.

```sh
source ../../../emsdk/emsdk_env.sh
cmake --preset webgpu
ninja -C build-webgpu server
```

Open [the game](http://127.0.0.1:8000/) and click **Play** to enable audio.
For pthreads use `webgpu-threads` in both commands. Stop the first server
before switching. The server target packs the local `data/` tree into
`build-<preset>/site/commando.hbs` and serves that directory. The threaded
build requires cross-origin isolation. Use HTTPS outside localhost.

## Controls

Press **F1** at the title screen to open or close the controls diagram.
On the Remix title screen, click **Help** or **Highscore**. **H** also opens the high scores.

**Space** skips the intro. Start with **Space**, **Z** or **left click**.
Fire with **Z** or **left click**. Use **Fire** or **Space** to select a letter
or leave the leaderboard. **Enter** saves the name.
Use **WASD** or the **arrow keys** to move, **R**, **X** or **right click** to reload
in Remix, and **Space** to throw a grenade. **T** switches Remix sound effects.
**Shift+R** restarts the game. During a demo, **R** starts a fresh game.
**Tab** swaps Classic and Remix during play. **M** mutes,
**F** switches fullscreen and **P** pauses. Open with `?debug` to enable
god mode and the **F2** CRT toggle. The separate `?stats` overlay does not enable debug controls.

Mouse capture is enabled by default for gameplay. Clear **Capture mouse**
before Play or Resume to keep the cursor free. **Fullscreen** is optional.
During gameplay **Esc**, **P** or losing focus opens the in-game pause menu
and releases the pointer. Press **Esc** or **P** to resume. Click **Resume** or
**Main Menu**, or select with **W/S** or **Up/Down** and confirm with **Enter**
or **Space**. These controls also work with a free cursor.
At the main menu **Esc** asks to quit. Click **Yes** or press **Y** to return
to the browser Play screen. Click **No** or press **N** or **Esc** to cancel.
If the browser denies capture, play continues with a free cursor.

## Checks

- [Bridge and counters](http://127.0.0.1:8000/?check&stats) reads back three
  640 × 336 frames before CRT and scaling. The console reports the number
  of pixels changed under the bridge and on the deck. The player should
  change zero pixels underneath and more than 400 on top.
  Four additional frames check beam glow, endpoints and layering across
  an opaque sprite. The console reports the result separately.
- [Mission replay](http://127.0.0.1:8000/?demo&skip&stats) exercises the game
  without manual input. Add `classic` to start in Classic mode.
- `stats` shows audio queue and base latency, underruns, Wasm heap capacity
  and time from keydown handling to submission of the next simulation tick.
  These exclude display and speaker latency. Download and startup times in
  the console are relative to page startup.
- Throttle the archive download, cancel it and retry. Switch tabs during
  play with a direction held. Verify that resuming clears held inputs and
  does not fast-forward the simulation.

The browser uses the desktop simulation and mixer. Scores last for the
session. The title uses CPU JPEG decoding and the shared Vulkan/WebGPU vector text layout.
Both backends use the engine’s FP16 beam renderer for laser glow.
