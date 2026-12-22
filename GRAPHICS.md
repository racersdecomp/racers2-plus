# Portable graphics: Direct3D 8 inventory and SDL GPU design

Status: steps 1 to 8 of section 4 are done (2026-12-22): `gfx::Device` (`gfx/Device.h`) with the Direct3D 8 backend
(`gfx/DeviceD3D8.cpp`; the default until 2026-12-22, when Plus made SDL it: PLUS.md "The settings menu"), no Direct3D header outside that backend, the spike (SPIKE_WEBGPU.md), and the SDL GPU
backend (`gfx/DeviceSDL.cpp`, `LR2_GFX=sdl`), compared with Direct3D 8 on every scenario (see "Steps 7 and 8"). Open:
step 9, and what that section lists.
Sections 1 and 2 describe the code before step 1; section 3 is the design as written before the spike.
Decided already: SDL3 GPU on every platform, including the browser (WebGPU); the D3D8 backend stays as the reference;
compare against the original with the draw-call check and screenshots.

Marks: **measured** = seen in the run-time traces of section 1; **source** = read in the code; **UNVERIFIED** = not
checked against a header, official document or run.

## Summary

- The game uses a small part of D3D8: 7 vertex layouts, 2 texture-stage setups (one or two stages), 8 blend settings,
  no fog, no render targets, no CPU read-back during play, three texture formats.
- Recommended cut: a narrow device interface **below** `cDisplay` (where the D3D calls are now), not a second
  `cRenderer`. The game-side logic (materials, lights, terrain, particles, texture conversion) stays single.
- SDL GPU: record each frame, upload once, replay in one render pass into an offscreen target. About 50 distinct
  fixed GPU states measured; expect 50-120 pipelines.
- Biggest risk: WebGPU. It is only in SDL's development branch (3.5.3 / 3.6), not in the 3.4.22 release the
  toolchain has, is marked experimental, and needs Asyncify.

## 1. Inventory

### 1.1 How it was measured

`hook/nulld3d8.cpp` (the harness's null Direct3D device) logs what the **original** exe asks of it when
`LR2HOOK_INVENTORY=<file>` is set (`hook/ndinventory.h`). `tools/gfx_inventory.py run` drives all 37 scenarios of
`tools/rt.py`; `report` merges the files; `counts` prints pipeline and shader key totals. All 37 ran to their last
frame: 132,470 frames, 48.7 million draws, at most 1,895 draws and 313k vertices in a frame.

The scenarios cover: boot and intro movies, menus, options, graphics options, cheat screens, car builder, pause,
split screen, demo, single races on 3 tracks in each of 4 worlds, a full race to the results, weapons, the Sandy Bay
adventure world, the 4 boss races and one bonus game.

**Not traced:**

- Anything the capabilities of one machine hide. The null device replays this machine's recorded caps, so every
  fallback for other hardware (16-bit textures, no DXT, no stencil, fewer stages, software vertex processing,
  GeForce 8-stage materials) never ran.
- Fullscreen, 16-bit colour, multisampling, triple buffering, `/wireframe`, a resolution change during a run.
- A lost device (the null device never loses one).
- The other bonus games, adventure hubs other than Sandy Bay beyond what the boss routes pass through, the end
  sequences and any cutscene not on those routes, the track editor if one is reachable.
- Networked multiplayer (the port is split screen only, see PLAN.md).

### 1.2 Vertex formats and draws (measured)

| FVF | contents | bytes | draw calls used |
|---|---|---|---|
| 0x112 | XYZ, normal, 1 UV | 32 | indexed list, strip |
| 0x152 | XYZ, normal, diffuse, 1 UV | 36 | indexed list, strip |
| 0x212 | XYZ, normal, 2 UV | 40 | indexed list, strip |
| 0x142 | XYZ, diffuse, 1 UV | 24 | indexed list, strip; `DrawPrimitiveUP` strip |
| 0x102 | XYZ, 1 UV | 20 | indexed list and **line list** (race_dino) |
| 0x002 | XYZ | 12 | indexed list (stencil volumes) |
| 0x1c4 | XYZRHW, diffuse, specular, 1 UV (screen space) | 32 | `DrawPrimitiveUP` strip, indexed list |

Primitive types: triangle list, triangle strip, line list. No fans, no points. Indices are 16-bit. One vertex stream.
`DrawPrimitiveUP` is about a third of all draws (2D, particles-like quads, overlays).

Buffers: static vertex buffers `WRITEONLY`, dynamic ones `DYNAMIC|WRITEONLY` locked with `DISCARD` or no flag (and
`NOSYSLOCK`; `NOOVERWRITE` never). Static buffers are locked far more often than created. Index buffers are created often (about 9 per menu frame), so
the backend must make small buffers cheap (sub-allocation).

In source but never seen: `XYZRHW|DIFFUSE|TEX1/TEX2` polygons (`RenderPolygon`), `XYZ|NORMAL` triangle lists
(`RenderTriangleList`), `ProcessVertices` (software vertex processing only).

### 1.3 Render states at draw time (measured)

| state | values seen at draws |
|---|---|
| Z enable / write / func | on/off; on/off; LESSEQUAL, ALWAYS (skybox) |
| Alpha blend (src, dst) | off, or one of the 7 pairs below |
| Alpha test | on/off; func GREATER, ref 0x7f (never changes) |
| Cull | NONE, CW (mirrored), CCW |
| Fill | SOLID; **WIREFRAME** (4,800 draws, adventure: the material wireframe overlay) |
| Shade mode | GOURAUD |
| Z bias | 0, 2 |
| Stencil | off; on with func LESSEQUAL or ALWAYS, ref 0/1, pass KEEP/ZERO/INCR/DECR, masks all ones (shadows) |
| Specular enable | on/off |
| Lighting | on/off; local viewer on; normalize normals off; world matrices never scaled |
| Material sources | material or vertex colour 1 for diffuse, ambient, emissive (with `COLORVERTEX`); specular from material |
| Ambient, texture factor | many values (texture factor alpha is the reflection strength) |
| Fog, dither, edge AA, last pixel, clip planes, vertex blend | never enabled |

The blend pairs (source, destination): (SRCALPHA, INVSRCALPHA), (SRCALPHA, ONE), (ONE, ONE), (ONE, INVSRCCOLOR),
(ZERO, INVSRCCOLOR), (ZERO, INVSRCALPHA), and (ZERO, ONE), colour untouched, for the stencil-only passes. Blend
operation and colour write mask are never set. `CLIPPING` is toggled; a GPU clips anyway.

### 1.4 Texture stages and textures (measured)

Only two setups exist:

1. **One stage:** colour = texture × diffuse; alpha = texture × diffuse, or diffuse alone (`SELECTARG2`).
2. **Two stages** (68k draws): stage 0 as above; stage 1 colour = `BLENDCURRENTALPHA(texture, current)`, alpha =
   texture factor. This is the reflection layer.

Untextured draws bind a 4×4 white texture. Sampling: linear min/mag/mip, wrap or clamp, no anisotropy, LOD bias 0.
`MIPFILTER` point is only ever set around `ValidateDevice`.

Texture coordinate sources: UV set 0; UV set 1; camera-space reflection vector (`TCI 0x30000`), transformed by
`TEXTURE0`/`TEXTURE1` with 2 or 3 output coordinates, sampling a 2D map or a cube map. Camera-space normal (0x10000,
in source) never.

| format | use |
|---|---|
| A8R8G8B8 | most textures, mipped, up to 1024×512; cube maps 32 to 256 |
| DXT3 | compressed textures: the game compresses A8R8G8B8 itself at load (`D3DXLoadSurfaceFromSurface`) |
| X8R8G8B8 | 512×512 movie tiles |

All sizes are powers of two. Textures are filled by locking a `SYSTEMMEM` copy and `UpdateTexture` to a `DEFAULT`
one (the DXT path reads the `SYSTEMMEM` A8R8G8B8 back with a read-only lock). No palettes on the device.

In source but never: R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, X4R4G4B4, DXT1/2/4/5, stages 2-7, the
`D3DTOP_DOTPRODUCT3` bump path and its other texture ops, `MultiplyTransform`.

### 1.5 Transforms, lights, materials

- Transforms set: world, view, projection, texture0, texture1. Projection is always perspective (w = z, left-handed,
  centred); the orthographic code never ran. Mirrored tracks negate x and swap the cull mode (source).
- Viewport: full window, plus small rectangles for split screen and the 3D previews in menus; depth range 0..1.
- Lights: directional (at most 3 on at once), point (at most 8), spot (at most 4), at most 8 together; some have an
  ambient term and specular; point/spot attenuation is linear only (0, 1, 0) with a range. Index 31 is toggled
  without `SetLight` (a quirk to keep harmless).
- Material: diffuse alpha, ambient, emissive, specular and power all vary. Lighting is per vertex.
- Fog: **never** (`FOGENABLE` stays 0; the `SetFog*` methods exist).

### 1.6 Targets, clearing, present, lost device

- One windowed swap chain per run: X8R8G8B8, D24S8, `SWAPEFFECT_DISCARD`, no multisampling.
- Render targets: **never** at run time. `cDisplay::SetRenderTarget`, render-target cube textures and `CopyRects`
  are source only.
- `Clear` (colour, Z 1, stencil 0) happens at most once per frame and not on every frame: when a skybox overwrites
  the screen the game skips it, so depth and colour can carry over. The backend must not assume a clear.
- The quad-drawing clear (`EraseBackSurface` flag 8) is never requested by any caller.
- No read-back during play (`SunIsVisibleAt` is a stub). `GetFrontBuffer` is only the screenshot key (source).
  Gamma ramps are never set.
- Lost device: `TestCooperativeLevel` every frame. `Reset`, releasing and restoring `DEFAULT` resources, and
  `SetScreenResolution` are source only (never traced).
- `ValidateDevice` is used once at load to accept the two-stage material (measured).

## 2. Where D3D8 is touched (source)

Device method calls (137), wrapper calls of `cDisplay::SetRenderState` (about 200) and stage-state writes (about 43).
Comments excluded; DirectInput and force feedback excluded.

| file (under `src/`) | device calls | state writes (RS / TSS) | notes |
|---|---|---|---|
| `Engine/Direct3D/D3D Rendering.cpp` | 57 | 137 / 4 | 16 `DrawPrimitiveUP`, 10 `SetTransform`, frame, clear, present, lost device |
| `Engine/Direct3D/D3D Render States.cpp` | 14 | 6 / 17 | material system, `ValidateDevice` |
| `Engine/Direct3D/D3D Lighting.cpp` | 14 | | `SetLight`, `LightEnable` |
| `Engine/Direct3D/D3D Textures.cpp` | 13 | | create, `UpdateTexture`, `Reset`, 17 surface calls |
| `Engine/Direct3D/D3D Renderer Setup.cpp` | 12 | 41 / 19 | device creation, caps, default states |
| `Game Code/Movies/DirectShow Renderer.cpp` | 11 | 1 / 0 | **its own** textures, draws and scene |
| `Engine/Direct3D/D3D Render Terrain.cpp` | 8 | 14 / 2 | dynamic buffer, `ProcessVertices` |
| `Engine/Direct3D/D3D Renderer Setup.h` | 4 | 1 / 1 | the state caches |
| `Engine/Direct3D/D3D Buffers.cpp` | 2 | | vertex and index buffer creation, locks |
| `Engine/Windows/Screen Shot.cpp` | 2 | | front buffer read |

D3D types outside those: `Engine/Render/Texture Slot.h` (holds `IDirect3DBaseTexture8*` and releases it),
`Game Code/Movies/DirectShow Renderer.h`; `port/d3dx_port.cpp` implements the D3DX functions over surfaces.
The hook tools (`hook/`) use D3D8 to observe the game and are not part of the port.

## 3. Design

### 3.1 The cut

The game already talks to an abstract `cRenderer` (`Engine/Render/Renderer.h`, about 100 virtuals), implemented by
`cDisplay`. Two places to cut:

- **A. A second `cRenderer`** beside `cDisplay`. No change to existing code, but material passes, light allocation,
  terrain, particle projection, texture conversion and overlay code would exist twice and drift apart.
- **B. A device interface under `cDisplay`** (recommended). Every D3D call goes to `gfx::Device`; the D3D8 backend
  forwards one to one. The game sends the same stream to both backends, and step 1 can be checked bit-exactly with
  the draw-call hashes.

`gfx::Device`, only what section 1 and the source need (own enum and handle types, no D3D headers; state values keep
D3D8's numbering so the D3D8 backend is a cast):

| group | operations |
|---|---|
| life | open (window, size, bit depth) with a capability struct back, resize/reset, device status, close |
| frame | begin, clear (colour, depth, stencil), set viewport, end, present, capture to memory |
| state | render state, stage state, transform (5), material, light, light enable, texture per stage |
| geometry | create/lock/release vertex and index buffer, set stream, set indices, vertex layout, draw, draw indexed, draw from memory |
| textures | create 2D/cube, lock a level (pointer and pitch), upload, release, format query |
| odds | validate the material setup (`ValidateDevice`) |

The existing state caches in `cDisplay` stay where they are. The movie renderer and the screenshot code move onto the
interface. `Texture Slot.h` holds an opaque texture handle. DXT compression happens in `Device::LoadSurface`, on the
backend's surfaces.

### 3.2 SDL GPU facts the design rests on

From `SDL_gpu.h` of SDL 3.4.22 (the toolchain's) unless noted:

- Primitives: triangle list/strip, line list/strip, point list. No fans (none needed).
- Fixed state is baked into pipeline objects (vertex layout, shaders, blend, depth-stencil, raster, target formats);
  viewport, scissor, stencil reference and blend constants are dynamic.
- No alpha test, no fixed-function lighting or texture stages: all in shaders.
- Depth bias exists (constant, slope, clamp). Line fill exists but falls back to solid on many Android devices.
- Convention: D3D-like. NDC y up, depth 0..1, viewport and texture origin top left; SDL flips for Vulkan.
- Data is uploaded in copy passes, not inside a render pass. Buffers and textures can be "cycled".
- Uniforms: 4 slots per stage, pushed data keeps its value within a command buffer.
- Formats: `B8G8R8A8_UNORM` and `D16` are guaranteed; BC2 is **not**; either `D24_S8` or `D32F_S8` exists, so query.
- Vertex formats include `UBYTE4_NORM` but no BGRA variant.
- Shader formats: SPIR-V (Vulkan), DXIL (D3D12), MSL/metallib (Metal), with fixed binding-set orders per format.

WebGPU, read from SDL's `main` branch and issue tracker on 2026-12-21 (not from a release, not run):

- `SDL_WEBGPU` is a CMake option, "Enable experimental WebGPU support", default on only under Emscripten; the branch
  calls itself 3.5.3.
- The backend takes **WGSL**. The header comment gives the bind groups: 0 and 1 for vertex resources and uniforms,
  2 and 3 for fragment, textures before samplers.
- It needs Asyncify (issue #16852). A guard for that was merged (PR #16853) and reverted a day later.
- Its pipeline builder reads no fill mode, casts the constant depth bias to an unsigned integer, and lists BC texture
  compression as an optional feature (WebGPU allows ETC2+ASTC adapters without BC). Its source notes that uniform
  data beyond 1 MiB breaks it.
- UNVERIFIED: the value and name of the WGSL shader-format flag, BC gating in the format query, behaviour in any
  browser.

### 3.3 Frame structure

Draws are recorded into a CPU command list during the game's frame; vertex data from `DrawPrimitiveUP`, dynamic
locks and texture updates go to a per-frame arena. At present: one copy pass uploads everything, one render pass
replays the list into an **offscreen** colour + depth-stencil target, which is then blitted to the swapchain. The
offscreen target gives the carried-over contents (1.6), screenshots by download (whether the swapchain texture can be
downloaded directly is UNVERIFIED) and later scaling and widescreen. A `Clear` becomes the pass's load op, or a second pass
if draws preceded it; no clear means load.

A buffer that is re-locked between two draws of the same frame must give the earlier draw its old contents: write
each lock to a new arena range.

### 3.4 What must be emulated

| D3D8 feature | SDL GPU |
|---|---|
| Vertex lighting (directional, point, spot; specular; material sources; global ambient) | vertex shader, up to 8 lights in a uniform array, D3D8's published formulas |
| Texture transform and reflection-vector coordinates | vertex shader |
| Two stage setups, specular add, texture factor | fragment shader |
| Alpha test GREATER 0x7f | `discard` in a shader variant |
| `XYZRHW` screen-space vertices | vertex shader: viewport-relative pixels to NDC, `w = 1/rhw` |
| Blend, depth, stencil, cull | pipeline state |
| Stencil ref | dynamic |
| Z bias 2 | rasterizer depth bias; D3D8's ZBIAS has no defined scale, so tune by screenshot (UNVERIFIED) |
| Wireframe overlay | line fill; on WebGPU draw a line index list instead |
| `DrawPrimitiveUP`, lock/`DISCARD` | arena (3.3) |
| Lost device | handled by SDL; the interface reports "ok" and the D3D8 recovery path stays in that backend |
| `ValidateDevice` | answer yes for the two setups |

### 3.5 D3D8 conventions that differ

- **Half pixel.** D3D8 pixel centres are at integer coordinates; modern APIs put them at +0.5. Move every vertex
  half a pixel right and down in the shader: `x += w / vpWidth`, `y -= w / vpHeight` in clip space. The game's 2D
  quads use integer and quarter-pixel positions without compensating (measured), so this decides whether the UI is
  sharp. Edge rules and sub-pixel precision can still differ by single pixels (UNVERIFIED).
- **Screen-space vertices** are absolute target pixels even under a small viewport; subtract the viewport origin.
- **Clip space** matches (y up, z 0..1). D3D matrices are row-vector: declare them `row_major` and write `v × M`.
- **Winding:** `CULL_CCW` = front face clockwise, cull back; `CULL_CW` = cull front.
- **Colour order:** `D3DCOLOR` is B,G,R,A in memory: read as `UBYTE4_NORM` and swizzle `.bgra` in the shader.
  A8R8G8B8 textures upload directly as `B8G8R8A8_UNORM`.
- **Gamma:** none. Use UNORM (not sRGB) targets and swapchain.
- **Stencil ops:** D3D `INCR`/`DECR` wrap (SDL `..._AND_WRAP`).
- **DXT3** = BC2.

### 3.6 Shaders

Write HLSL once, compile offline, commit the generated blobs (our own code) with the script that makes them:

- SPIR-V for Vulkan (DXC), DXIL for D3D12 (DXC), MSL for Metal (SDL_shadercross, through SPIRV-Cross).
  SDL_shadercross takes HLSL or SPIR-V and emits SPIR-V, DXBC, DXIL, MSL, HLSL; **not WGSL**.
- WGSL: from the SPIR-V with Naga or Tint. The descriptor sets 0-3 line up with SDL's WebGPU bind groups, but
  WebGPU wants separate texture and sampler bindings in a set order: UNVERIFIED that either tool gives that layout
  from SDL-style SPIR-V. This is the first spike (step 3). Fallback: hand-written WGSL for the few shaders.

Set of shaders: one vertex source with variants per vertex layout (about 7; lights and texture-coordinate modes are
uniforms), one fragment source with variants for one or two stages and alpha test on or off (4; specular add is
harmless when zero).

Uniforms: per frame (view, projection, viewport), per light change (lights), per draw (world, material, flags,
texture matrices). Push only what changed: a full 1 KB per draw would be about 2 MB in the heaviest frames, over the
WebGPU backend's 1 MiB limit.

### 3.7 Pipeline count

Measured over all draws: 100 distinct raw keys (primitive, layout, depth/blend/cull/fill/stencil/bias states), 218
raw shader-state keys, 23 distinct vertex-program settings and 5 fragment settings.

Dropping don't-care values (blend factors with blending off, stencil ops with stencil off, Z settings with Z off)
leaves **50 pipelines** by primitive and layout, from 26 fixed states, 8 blend settings (counting off) and 8
depth-stencil settings. Specular and alpha-test shader variants can split some; alpha test largely follows the blend
mode. Estimate **50-120**. Create them lazily in a cache keyed on (layout, primitive, state bits, shader variant).
On the web, pre-create the known list at load to avoid hitches.

## 4. Plan

Each step is small and ends with a check. Commit per step.

| # | step | check |
|---|---|---|
| 0 | Inventory (this document) | `tools/gfx_inventory.py run; counts` |
| 1 | `gfx::Device` + D3D8 backend; move calls file by file (states, lights, transforms, draws, buffers, textures) | `port.py gate`, then `check --draws` on the whole set: the same results as before each move (some race scenarios already differ, PORT_QUEUE.md) |
| 2 | Remove D3D types from shared headers; movie renderer and screenshot onto the interface | only the D3D8 backend includes `d3d8.h`; draws unchanged; movie and screenshot keys tried by hand |
| 3 | **Spike**, throwaway: a textured, blended triangle through SDL GPU on Vulkan and D3D12, and in a browser with SDL `main` + WebGPU; prove the HLSL → SPIR-V/DXIL/MSL/WGSL chain | screenshot on each; decides SDL version and shader tools |
| 4 | SDL backend: device, frame recording, textures, `XYZRHW` draws, blends, viewports; a backend switch (env var) | menu, boot, intro: screenshot differences against the D3D8 backend at the same frames |
| 5 | Transforms, static and dynamic buffers, unlit 3D, culling, depth | builder and race geometry, screenshots |
| 6 | Lighting, material, specular, texture factor, two stages, reflection and cube maps | race, builder; per-pixel difference thresholds agreed |
| 7 | Stencil shadows, depth bias, wireframe, skybox no-clear | bosses, weapons, adventure, split screen |
| 8 | Movies, screenshot, resize, minimise, fullscreen | all 37 scenarios run; manual resize and Alt-Tab |
| 9 | Linux (Vulkan), macOS (Metal), web (WebGPU) | the same screenshots per platform; CI builds |

For steps 4-8: the SDL backend makes no D3D calls, so the draw-call check cannot see it. Add (a) a frame dump by
frame number in both backends, under the harness's fixed time, and an image compare; (b) if a difference is hard to
place, a text log of the `gfx::Device` calls from each backend (they must be identical). `port.py shots` compares two
exes on the real display today; it needs a way to run the port twice with different backends.

### Risks

1. **WebGPU in SDL is unreleased and experimental**: API churn, Asyncify size and speed cost, browser differences,
   the 1 MiB uniform limit, no line fill, depth-bias cast. Mitigation: spike early; desktop first; pin a commit.
2. **WGSL toolchain** (3.6): may force hand-written web shaders.
3. **Look differences**: lighting formulas, half pixel, ZBIAS, filtering and mip selection, dithering on 16-bit
   originals. Screenshots will not be pixel-equal; agree a threshold.
4. **BC2 absent** on some web and mobile GPUs: decompress to RGBA8 at upload.
5. **Caps-dependent paths never traced** (1.1): the interface must report one fixed capability set (DXT3, D24S8 or
   D32F_S8, 8 stages or 2, no software vertex processing) so those paths cannot be reached.
6. **Frame timing**: present mode and vsync interact with the SDL3 platform layer's timing work.
7. **Buffer churn** (index buffers every frame, re-locked static buffers): needs the arena and sub-allocation from
   the start.

### After step 2: what step 4 starts from

The interface:

- `gfx/Device.h` (the calls) and `gfx/Types.h` (the structures, Direct3D 8's layouts) need no Direct3D header.
  `gfx/D3D8Names.h` names the numbers (`D3DRS_*`, `D3DFMT_*` ...): the SDL backend includes it to decode them. `cDisplay`
  uses the same names; a new one is added there with Direct3D 8's value.
- Only `gfx/DeviceD3D8.cpp` and `port/d3dx_port.cpp` (its `LoadSurface`) include Direct3D headers; the harness's `hook/`
  does too and is not part of the game.
- `Open` and `CreateDevice` hand out opaque pointers that `cDisplay` only tests for 0. `GetDevice()` returns one fixed
  object: the backend switch goes there.

Needed before the first SDL triangle of the game:

- SDL3 built with the GPU API: take `GPU` and `VULKAN` off `SDL_OFF` in `tools/port.py` (a second library, beside the old).
- Shaders: the pinned tools of SPIKE_WEBGPU.md (DXC, Tint, shadercross) in `tools/fetch_portable_toolchain.py` or a script
  of their own, and the compiled blobs committed. Fetching them is a download.
- The window: `CreateDevice` gets the value of `g_appState.m_View`, the `HWND`; SDL needs its `SDL_Window`, so
  `platform/` has to hand that to the backend.
- A capability answer that passes `cDisplay`'s start-up (section 1.1's risk 5): one adapter and its display modes;
  `DevCaps` with hardware T&L, hardware rasterisation and `DRAWPRIMTLVERTEX` (without T&L the game asks for software
  vertex processing and `ProcessVertices`); `TextureCaps`, `TextureFilterCaps`, `TextureOpCaps`, two or more blend
  stages and textures, maximum texture sizes; `CheckDeviceFormat` (textures, depth), `CheckDeviceMultiSampleType`,
  `GetAvailableTextureMem`, `ValidateDevice`, `TestCooperativeLevel` = 0.
- Surfaces are part of the interface, not only draws: textures are filled by locking a system-memory surface,
  `LoadSurface` converts or compresses between two of them, `UpdateTexture` copies to the drawn one. The SDL backend keeps
  its system copies in memory and needs its own `LoadSurface` (the converter in `port/d3dx_port.cpp` is written against
  `IDirect3DSurface8`; its pixel and DXT code would move to plain memory).
- `GetFrontBuffer` (screen shot) reads back the offscreen target. The screen shot code still crops it with
  `GetSystemMetrics` / `GetClientRect` positions of a whole screen, so the backend has to give that picture or the code
  has to change.
- A way to compare: a frame dump by frame number in both backends (section 4, below). `boot` cannot be one of the scenes
  (the original fails in it under the harness, PORT_QUEUE.md 18); `menu` and `intro` can.

### Step 4: what there is (2026-12-21)

- `LR2_GFX=sdl` or `d3d8` picks the backend (`gfx/Select.cpp`); without it SDL, or Direct3D 8 with `/stretch`. `LR2_GFX_DEBUG=1`: the GPU API's debug mode.
  `LR2_GFX_LOG=FILE`: the driver, errors, and at exit the presents and the skipped draws. SDL's `SDL_GPU_DRIVER`
  picks `direct3d12` (the default here) or `vulkan`.
- Draws are recorded and replayed at present (3.3) into an offscreen colour and depth-stencil target, blitted to the
  window. Every draw's vertices are copied into the frame's arena, in one 40-byte layout; buffers are plain memory.
- One shader, `gfx/shaders/screen.hlsl`: two stages (the ops the game can set, but not the bump ones), alpha test,
  specular add, half pixel. The compiled DXIL, SPIR-V, MSL and WGSL are committed in `screen_shaders.h`;
  `tools/build_shaders.py` makes it, with the compilers of `tools/fetch_portable_toolchain.py --shaders`.
- Also there, ahead of their step and **not yet compared**: blend, depth, stencil, cull and wireframe state in the
  pipelines, partial clears, the screen shot's front buffer, mip and sampler settings beyond the 2D quads'.
- Draws of transformed geometry are skipped. Cube maps are bound as white.
- The game replaces the global `operator new` with its own heap of a fixed size: the backend allocates from the C runtime
  (the first run ran out in the middle of loading).

The check is `tools/port.py frames SCENARIO --at N,...`: our exe twice on the real display, D3D8 then SDL, the back buffer
dumped at those presented frames (`mN`: the Nth movie picture), under the harness's fixed clock. D3D8 against itself gives
0 differing pixels, so every difference is the backend's. SDL (Direct3D 12) against D3D8, 630 x 447 (281,610 pixels), on
an RTX 4080 Laptop:

| scenario | frames | pixels differing |
|---|---|---|
| `menu` | 2, 100, 300, 598 | 0 (also on Vulkan: 2, 300) |
| `intro` | m1, m10, m100, m300, m450; 2, 100, 300, 600 | 0 |
| `boot` | m200, m520, m560, m900, m1500, m2400; 2, 60 | 0 |
| `options` | 100, 400, 700 | 0 |
| `options` | 1100 | 1, by 126: one text edge pixel (a rasteriser tie) |

With `LR2_GFX=sdl`, `port.py check menu builder options race adventure` (game state against the original) passes.

### Steps 5 and 6: what there is (2026-12-21)

- One vertex layout (position, diffuse, specular, two UVs, normal) and one shader for all draws. A draw copies what it
  reads into the frame's arena, from static and dynamic buffers alike, so a re-lock between two draws needs nothing more.
  Static buffers kept on the GPU are not done (an optimisation; frame time is not measured).
- Vertex shader: world x view x projection (made on the CPU), Direct3D 8's vertex lighting in camera space (directional,
  point, spot; up to 8; the light of an index never set is Direct3D's white directional one), material sources, texture
  coordinate generation (camera-space normal, position, reflection vector) and the two texture matrices.
- Fragment shader: stage 0 and 1 take a 2D or a cube texture.
- Culling and depth are pipeline state; transformed draws are clipped at the near and far planes; the viewport's depth
  range applies to them.
- `LR2_GFX_UNLIT=1`, in both backends: no lighting, specular or second stage, to compare geometry alone.

SDL (Direct3D 12) against D3D8 with `tools/port.py frames`, RTX 4080 Laptop. "Large" is a difference of more than 8 of
255 in some channel. Frames are 281,610 pixels, or 745,290 where marked *.

| scenario | frames | pixels differing (large) |
|---|---|---|
| `builder`, unlit (step 5) | 300, 700, 1000, 1300, 1600, 1900 | 0 to 4 (0 to 4) |
| `race`, unlit (step 5) | 900, 1200, 1500, 1800, 2000 | 2 to 20 (0 to 2) |
| `menu` | 100, 300, 598 | 0 |
| `builder` | 300, 1000, 1900 | 0, 12, 5 (0, 2, 3) |
| `race` | 900, 1500, 2000, 2500, 3000, 3500 | 3 to 24 (0 to 2) |
| `twoplayer` | 1500, 2500, 3000 | 29, 11, 16 (1, 0, 0) |
| `adventure` | 2000, 4000, 6000, 7000 | 1, 2, 708, 4 (1, 1, 4, 0) |
| `weapons` | 2000, 3000 | 18, 1 (0, 0) |
| `race_mars` * | 1500, 2500 | 88, 1577 (6, 10) |
| `race_arctic` * | 1500, 2500 | 213, 728 (11, 18) |
| `race_dino` * | 1500, 2500 | 164, 260 (53, 29) |
| `race_xalax` * | 1500, 2500 | 386, 353 (65, 147) |
| `bossmars` * | 2000, 3000 | 631, 151 (7, 8) |

The most is 0.21% of a frame. The large ones are single scattered pixels in the one frame looked at (`race_xalax` 2500);
their cause is not looked into. On Vulkan: `builder` 1000, 1900: 10, 6; `race` 1500, 2500: 141, 143 (0, 1); `race_xalax`
2500: 1422 (148). No threshold is agreed yet (step 6 of section 4); these would pass "under 0.5% of the pixels".

With `LR2_GFX=sdl`, `port.py check menu builder options race adventure` passes, and the gate passes.

### Steps 7 and 8: what there is (2026-12-22)

Step 7:

- Depth bias: each `D3DRS_ZBIAS` level is 84 of the depth format's smallest steps towards the viewer (0.000005 of a
  24-bit range; `LR2_GFX_ZBIAS` overrides it for tries). **Not tuned by picture:** the biased draws of the race frames
  looked at change no pixel in either backend, whatever the value.
- Stencil shadows (`bossmars`, `adventure`), the wireframe overlay (`adventure`) and frames without a clear compare equal
  without further changes.

Step 8:

- Movies: equal (`intro`, `boot`), and seen in a window and in full screen.
- Screen shot (F10): was black, because reading the picture first replayed the next frame's clear, which the game
  records before it looks at the key. Now it reads what was presented, stretched to the window as it is shown. The
  photos of the two backends look the same, in a window and in full screen.
- Full screen: a borderless window over the desktop, the picture scaled with its shape kept (black beside it). The
  display mode is not changed, unlike Direct3D 8. The default 640 x 480 x 16 falls back to 32 bit, as with Direct3D 8
  on current Windows: the backend lists no 16-bit modes.
- Minimise and restore work in a window and in full screen. A resolution change in full screen (`resolution`) compares
  like any other frame.
- The window has no resizable border (the platform layer's, with either backend), so there is no live resize; another
  size is `/width` and `/height`.

The original's screen shot code writes rows without the BMP padding, so a photo whose width is not a multiple of 4 (634
in a window with 3-pixel borders) is a broken file, with both backends. Kept as it is.

### Differences from Direct3D 8 after step 8

`tools/port.py frames` on all 40 scenarios of `tools/rt.py`, 205 frames, SDL on
Direct3D 12, RTX 4080 Laptop. "Large": more than 8 of 255 in some channel.

| scenarios | frame pixels | most differing in a frame | most large |
|---|---|---|---|
| `menu`, `boot` | 281,610 | 0 | 0 |
| `builder`, `options`, `options2`, `graphics`, `resolutionw`, `intro` | 281,610 | 7 | 3 |
| `pause`, `highsound`, `twoplayer`, `race`, `weapons`, `giveweapons` | 281,610 | 21 | 8 |
| `demo`, `demoweapons`, `fullrace`, `fullrace_end`, `fullfire` | 281,610 | 89 | 30 |
| `adventure` | 281,610 | 702 (0.25%) | 5 |
| `resolution` (1024 x 768 after the change) | 786,432 | 23 | 23 |
| `cheats`, `advcheats` | 745,290 | 145 | 32 |
| `bossdino`, `bossarctic`, `bosscc`, `bossmars`, `bonus` | 745,290 | 1119 (0.15%) | 144 |
| `race_dino`, `race_mars`, `race_arctic` (and `_t1`, `_t2`) | 745,290 | 302 | 47 |
| `race_xalax`, `_t1`, `_t2` | 745,290 | 1539 (0.21%) | 235 |

Causes:

- Fixed: the half pixel added in the shader rounded differently from vertex to vertex. As a viewport offset it gives
  less than half as many differing pixels in several race frames. The large ones did not change.
- The large ones are mostly scattered single pixels. About 70% are edge pixels: one backend's colour is there in a
  neighbouring pixel of the other (a triangle edge or depth tie that falls the other way, most where geometry is small
  and dense, as Xalax's crowds; where the clear colour is behind, a seam shows it in one backend and not the other).
  That the drivers' fixed-function transforms round differently from our shader is the likely reason, **not proven**.
- Cube maps: Direct3D 12 filters across face edges and Direct3D 8 does not; the reflecting windows of the adventure
  world differ slightly there (inferred from where the pixels are).

No threshold is agreed yet; all would pass "under 0.5% of the pixels".

### Frame time

Milliseconds per frame, the whole game under the harness's fixed-step clock on the real display, windowed, no vsync
(the time between two frame dumps; two runs; the game's own work and the harness's are in both columns):

| scene | Direct3D 8 | SDL GPU |
|---|---|---|
| `race` | 5.6, 6.4 | 3.2, 4.3 |
| `race_xalax` | 5.1, 6.4 | 4.7, 4.2 |
| `adventure` | 3.8, 3.9 | 1.5, 2.0 |
| `bossmars` | 4.5, 4.8 | 3.1, 3.3 |

Inside the SDL backend, a `race_xalax` frame (about 600 draws, 60-70k vertices) took about 3.3 ms of CPU, 1.7 ms of it
replaying the draws. Replay now sets only what changes, and the vertex and index uploads keep their transfer buffers:
about 1.9 ms. Copying each draw's vertices, from static and dynamic buffers alike, is about 0.6 ms of that, so static
buffers are not kept on the GPU.

Not checked: Vulkan since step 6 (also not the new viewport offset and scissor on it), Metal and WebGPU (compiled only),
other GPUs, `LR2_GFX_DEBUG=1`, device loss, Alt-Tab by hand, sound during the real-display runs.

## 5. Open questions for the owner

1. Cut below `cDisplay` (B, recommended) or a second `cRenderer` (A)?
2. For the browser: pin an SDL `main` commit for WebGPU now, or ship desktop on 3.4 and wait for 3.6?
3. DXT3: keep it (same look as the original, BC2) or upload A8R8G8B8 everywhere (sharper, 4× texture memory, differs
   from the original)?
4. Commit generated shader blobs (recommended) or require the shader tools for every build?
