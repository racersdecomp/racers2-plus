# racers2-portable: broad plan

## Goal and shape
- A fork of the byte-exact tree that builds with modern compilers and runs on Windows, Linux and macOS (Steam Deck as a target).
- The preservation tree stays the reference oracle: every port step is checked against the original's behaviour.
- Stored in racersdecomp/racers2-portable (exists, empty, private); this plan becomes its PLAN.md.

## Phase 0: modern compiler, same platform
- Fork from preservation main; CMake with clang-cl / MSVC 2022, 32-bit, permissive flags, x87 (/arch:IA32).
- Fix VC6-only C++ (for-scope, typename, old headers); keep the old DX8 SDK libs for now.
- Exit: runs and passes the runtime race test against the preservation exe.

## Platform layer (replaces Win32 / DirectInput / DirectSound)
- SDL3 for window, events, input, gamepads, timing and audio output; one thin `platform/` layer the game calls.
- Files: one virtual file layer (case-insensitive, backslash paths, the game's archives), no Win32 file calls in game code.
- Audio: SDL3 audio streams with our own mixer in place of DirectSound 3D; current libvorbis/libogg (or stb_vorbis).
- Movies: identify the format first; then a small decoder or FFmpeg behind one interface.
- Networking: identify what the multiplayer code uses (DirectPlay or sockets); port to plain sockets later, not a blocker.

## Graphics
- The game is D3D8 fixed-function. Step 1: a renderer interface carved out of display / renderstate code, with the D3D8 backend kept as reference.
- Step 2: a modern backend through SDL3's GPU API (Vulkan / Metal / D3D12) or bgfx, emulating the fixed-function states the game uses with a small shader set.
- Compare frames against the original (hook harness screenshots) per scene; widescreen and resolution options come after parity.

## Floating point and determinism
- The original uses x87 with its own precision; SSE2 will drift slightly in physics and replays.
- Phase 0 keeps x87 to separate porting bugs from FP drift; then move to SSE2 with /fp:precise-style settings and measure drift with recorded-input replays against the preservation build.
- Owner 12-21: replays from the original need not stay compatible, so SSE2 drift is acceptable; pin determinism only within the port (network sync, its own replays).

## 64-bit and data
- Find every place that loads raw structs from files or stores pointers in 32-bit fields; replace with explicit readers.
- Only then build 64-bit; the inline asm (about seven files) gets rewritten in C++ first.

## Testing
- Keep the hook harness and race scenarios as behaviour oracles; add input-replay tests and frame captures.
- CI on all three platforms once Phase 1 builds.

## Licensing
- LGPL-3.0-or-later like the main repo; SDL3 (zlib), bgfx (BSD-2), libvorbis (BSD) are compatible.

## Later
- Mods and tools (worlds, bricks, cars, minifigs), widescreen, online play; Rust only for new tools or isolated systems, not a rewrite.

## Open questions for the owner
- Backend: SDL3 GPU is the lead choice (owner wants a browser build too). Stock SDL3 has no web GPU backend yet; an experimental WebGPU backend is in upstream work (SDL_WEBGPU option, off by default, needs Asyncify) and a fork (XDL) ships one. Re-check upstream status when the fork starts; fallback for web only: a small GLES3/WebGL2 path behind the same renderer interface. Precedent: isle-portable (LEGO Island) uses SDL3 for platform + miniaudio, and several 3D backends behind one interface (SDL3 GPU, D3D9, OpenGL, OpenGL ES, software); the GLES backend is what a browser can run.

## Decided
- Original replays: no compatibility needed (owner 12-21).
- Fork timing: after the survivor fit lands (owner 12-21).
- Platforms: Windows, Linux, macOS, Steam Deck, and the browser (Emscripten; SDL3 core already supports it for window, input, audio).
