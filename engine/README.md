# Retro 2D engine

A C++20 application and drawing layer for Mango games. [Commando](../games/commando/) uses one
scene for Vulkan, browser WebGPU and headless gameplay checks.

## Use from a sibling game

After creating the game target, add the following to its CMake project.

```cmake
add_subdirectory(../../engine engine)
target_link_libraries(game PRIVATE retro::engine)
```

Link the game's Mango libraries as usual. The engine target supplies the
headers and embeds the WGSL sources when configuring with Emscripten.
`engine::Application<Config>` selects Vulkan on desktop and WebGPU with
Emscripten. Each client compiles its own instance. The engine owns the
window, event loop, pipelines, atlas upload, frame resources, presentation,
and browser device recovery.

## Start a game

This minimal application needs no files, custom shaders or font.

```cpp
#include <engine/application.hpp>

struct Pixels {
    static constexpr int width=32, height=24;
    static constexpr unsigned classic[]={0x123456, 0xff5566};
    std::array<unsigned char,width*height> pixels{};
};
using Board=engine::SpriteCanvas<64,48>;
using Base=engine::Application<engine::Display<Board,Pixels>>;

class Example : public Base {
public:
    using Base::Base;
    Board scene;
    Pixels indexed;

    void onFrame(const mango::FrameInfo& frame) override {
        if(!processAssets(true))return;
        scene.clearBatch();
        scene.gpu=true;
        scene.box(0,0,64,48,0x55cc77);
        present(scene,indexed,true,float(frame.dt));
    }
};
```

On desktop, call `engine::run<Example>("Example",false)` from the program
entry point. The second argument controls fullscreen. In a browser,
store the weak pointer returned by `engine::run<Example>()` and call
`resume()` on the live window from a user gesture. Additional arguments
on either platform follow the engine context in the game constructor.

The third argument of `present` selects sprites or the indexed frame.
Its palette is an array of up to 256 RGB integers. The indexed image
must fit inside the sprite color plane. Set `crt=false` for direct
presentation. Call `sampleInput()` when a simulation tick consumes input
to measure browser key handling through submission.

For a real asset set, derive a configuration from `engine::Display`.
[Commando's configuration](../games/commando/source/renderer.hpp) provides the
atlas type and loaders, background, text layout and key bindings.
Vulkan can draw the initial atlas during loading. Poll
`processAssets(false)` or block with `processAssets(true)` before using
the full atlas. WebGPU prepares assets before Play and retains them
across device loss. Audio activation and game-specific input actions
belong to the game.

## Browser hosting

Include [site.cmake](webgpu/site.cmake) and call
`retro_site(game "/path/to/index.html")` after defining the target.
This packs the local `data/` directory and embeds [host.js](webgpu/host.js)
at `@ENGINE_HOST@` in the page template. The host handles progress,
cancellation, retry, Play, suspension and Resume. The game supplies its
controls, launch arguments and optional stats display. See
[Commando's page](../games/commando/web/index.html) and
[build settings](../games/commando/web/browser.cmake) for the DOM and exports.
Use `engine::Archive` to take ownership of downloaded HBS memory. Keep
the archive alive while files or mappings are open.

## Draw one scene

```cpp
#include <engine/canvas.hpp>

using Scene = engine::SpriteCanvas<320, 200, 176>;

void draw(Scene& scene, std::span<const uint32_t> atlas, engine::Tile player)
{
    scene.clearBatch();
    scene.box(0, 0, 320, 200, 0x102038);
    scene.stamp(atlas, player, 90, 60, 16, 24, true);
    scene.box(0, 176, 320, 24, 0x080c10);
}
```

Set `scene.gpu=true` to record quads. Leave it false to draw basic shapes
and sprites into `scene.image` for tests. The third template parameter
limits coverage to the playfield, leaving 24 HUD rows in this example.
It defaults to the full height. Coordinates are logical pixels. Atlas
texels are packed as 0xAARRGGBB. Tile offsets and pitches count texels.
An atlas must cover every source rectangle passed to the canvas.

For depth-tested sprites, clear the cover plane each frame, set
`scenery` while drawing occluders, then clear it and set `feet` to the
actor's depth. The special `Scene::deck` depth uses `below` as a priority
flag. Reset the depth state before drawing the HUD.

## Backend implementation

The application backends perform these steps for each game.

1. Build shaders for the same canvas type. Vulkan uses `spriteDefines<Scene>()`
   with `spriteVertex` and `spriteFragment`. WebGPU uses `spriteShader<Scene>()`.
   Use the bindings in [GLSL](vulkan/shaders.hpp) or [WGSL](webgpu/sprites.wgsl).
2. Reserve at least `scene.storageBytes()` and enough space for one quad
   even on an empty frame. Both backends upload color, coverage and the
   ordered quad list followed by the beam records. Vulkan writes to a fenced mapped allocation and the
   caller flushes it. WebGPU writes to a storage buffer with CopyDst usage.
3. Prepare the beam strips before the scene pass. Inside that pass,
   `scene.drawBatch` interleaves sprite runs and beam composites in draw order.
4. Use `engine::fit` for letterboxing and `engine::History` for CRT persistence.
   Supply distinct nonzero attachment IDs. Reset history after a discontinuity.

[Vulkan submission](vulkan/application.hpp) and
[WebGPU submission](webgpu/graphics.hpp) implement resource bindings,
indexed presentation and beams.

## Beams

```cpp
scene.beam({40, 50}, {230, 110}, {
    .color={1, .1f, .15f}, .radius=2, .glow=18, .intensity=4
});
```

Draw a beam between two logical pixel centers or use identical endpoints
for a flare. Draw foreground sprites afterwards to cover it. Use
`scene.clearBatch()` at the start of each frame to reset sprites and beams.

[BeamStyle](beam.hpp) uses linear RGB for the core, rim and endpoint spot.
Intensity scales all three. Radius scales the core in pixels (up to 64).
Glow sets the Gaussian support in pixels (0 to 96). Set it to zero to
disable the halo. The halo RGB controls the tint of the blurred light.

Vulkan and WebGPU pack the beams into two reusable RGBA16F targets.
They blur along each beam first, then across it during additive composition.
Frames without beams skip both preparation passes. The headless CPU
preview approximates the glow.

## Cached text

Both backends accept an `engine::TextSource` and the same layout callback.
The callback uses `size`, `width` and `draw` in texture pixels. Build the
transparent layer at twice the logical size and select rows with
`textStrip(x,y,width,height,sourceRow,alpha)` in logical pixels.
Vulkan encodes the layer once before sampling it. WebGPU submits it at
construction. See the [title layout](../games/commando/source/title_layout.hpp).

## Tests

From the repository root, run the engine tests without Mango or a GPU.

```sh
cmake -S engine -B engine/build -G Ninja
cmake --build engine/build
ctest --test-dir engine/build --output-on-failure
```

For GPU integration, run Commando's native `--smoke` and browser `?check`
in both WebGPU presets. Check the title, Classic/Remix switch and CRT toggle.

## Pointer input

`engine::PointerWindow<Base>` adapts Mango 3.20.0 native and WebGPU windows to
`onPointer(x, y, buttons, changed)`. Coordinates are drawable pixels, as is
`pointerExtent()`. Bit 0 is left and bit 1 is right. Use `buttons & changed`
for presses. The adapter captures drags until the last button is released and
calls `onPointerBlur()` to clear game input when focus is lost.

Neuromancer uses absolute pointing throughout. Commando requests pointer lock
when a run starts or resumes and releases it on pause or return to menus.
Keep permission prompts, pause screens and resume actions in the application.
