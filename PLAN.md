# racers2-portable: broad plan

## Goal and shape
- A fork of the byte-exact tree that builds with modern compilers and runs on Windows, Linux and macOS (Steam Deck as a target).
- The preservation tree stays the reference oracle: every port step is checked against the original's behaviour.
- Stored in racersdecomp/racers2-portable (exists, empty, private); this plan becomes its PLAN.md.

## Phase 0: modern compiler, same platform
- Fork from preservation main; CMake with clang-cl / MSVC 2022, 32-bit, permissive flags, x87 (/arch:IA32).
- Fix VC6-only C++ (for-scope, typename, old headers); keep the old DX8 SDK libs for now.
- Exit: runs and passes the runtime race test against the preservation exe.

- VC6 compatibility (owner 12-21): not a goal. Phase 0 ends with ONE cheap check (build the portable source with VC6, compare to the original exe; skip it if it takes real effort), then VC6 support and its shims are dropped and CMake + clang is the only build.

## Order after Phase 0 (owner 12-21)
- Fix the Phase 0 drifts, then switch to strict SSE2 floating point, then add the picture and sound check, then start the platform layer (PORT_QUEUE.md items 1-10, 23, 24).

## Platform layer (replaces Win32 / DirectInput / DirectSound)
- SDL3 for window, events, input, gamepads, timing and audio output; one thin `platform/` layer the game calls.

### The interface (`platform/`)
- `Platform.h` is all the game may use: no SDL and no Windows types. `PlatformSDL.cpp` implements it. `PlatformWin32.h` is the
  Windows-only rest (window handle) for code that has not moved yet; it shrinks to nothing.
- Now: `GameMain` (the layer owns the system's entry point), `Init` / `Quit` / `ClaimSingleInstance`; one window (`OpenWindow`,
  `CloseWindow`, `GetWindowSize`, `WindowVisible`, `RaiseWindow`, `ShowCursor`); `PollEvent` with two events, close and typed
  text (`SetTextInput`); `Milliseconds`, `Counter`, `CounterFrequency`, `Delay`, `AddTimer`, `RemoveTimer`.
- Input: `ReadKeyboard` (by PC scan code, which is DirectInput's DIK number: saved bindings hold it), `KeyHit`, `ReadMouse`,
  `GamepadCount`, `GetGamepadInfo`, `ReadGamepad`, `StartForce` / `StopForce`, `SetAutoCentre`, and `NewLock` / `TryLock`.
  Every pad reads as DirectInput shows an Xbox controller. Force effects carry the numbers the original gave DirectInput;
  wheels get them through SDL's haptics, rumble pads a motor mix (`UpdateRumble`: our choice, no DirectInput rule exists).
- Files: `FileOpen` / `FileRead` / `FileWrite` / `FileSeek` / `FileSize` / `FileClose`, `PathExists`, `MakeDirectory`,
  `ResolvePath` (either slash, any case: parts are matched against the directory when the system minds case), `UserPath`
  (where saves go), and the two registry keys (`UserSetting`, `InstallSetting`). The layer allocates with SDL, never `new`:
  in the game `new` is the game's own heap, which is not thread-safe.
- Sound (`Sound.h`, separate because its types are DirectSound's): `SoundCreate` gives the `IDirectSound8` interfaces the
  game already speaks, on our own mixer (`SoundSDL.cpp`) and an SDL3 audio stream. Volume, pan, distance, direction and
  doppler follow what DirectSound did when measured (`port/sound_probe.cpp`); buffers go silent without the focus, as
  DirectSound's do. Another system needs declarations of those types.
- Rules: plain functions, one window, polled; add a function only when game code needs it. Everything that reads the clock goes
  through the layer, because the harness replaces those functions in our exe (PORTING.md).
- SDL3 comes as pinned source (development commit `5bd067c`, reports 3.5.3; SHA-256 in `tools/fetch_portable_toolchain.py`,
  unpacked in `toolchain/sdl3-5bd067c`).
  `tools/port.py` builds it once as a static library with only the parts in use (`SDL_OFF` there lists the rest). Source rather
  than the prebuilt DLL: the browser needs a source build anyway, one exe, and WebGPU can be switched on later.

### Steps, one at a time
1. Done 12-21: window, events, timing. Direct3D 8 and the rest of Windows run on SDL's window handle.
2. Done 12-21: input. DirectInput is gone; the harness feeds its script at the layer's functions in our exe and at
   DirectInput in the original, and neither sees a game controller. New against the original: rumble on pads (DirectInput
   shows no force feedback for an Xbox controller).
3. Done 12-21: files. The game's archive code (`cFileCat`) stays above the layer. Saves and settings stay in My Documents on
   Windows, where the original's are (elsewhere `SDL_GetPrefPath`). Still on Windows calls: the `/options` dialog's registry
   values. Outside Windows the two registry keys read as absent.
4. Done 12-21: audio. Our mixer behind the DirectSound interfaces, not behind the `cSound*` drivers: the game's sound code
   is unchanged but for the call that creates the device, and the harness logs the same calls in both exes. CD music (MCI,
   unreachable: the game always plays its music files) and `SetNativeMessageHook` are gone. Left: the music stream's
   thread and its message loop (`Wav Stream.cpp`), and the Windows types in the sound code.
5. Renderer (Graphics, below). With Direct3D 8 go `NativeWindow`, the screen shot's GDI code and the DPI setting ("unaware",
   as the original).
- Left on Windows calls until someone needs them: the error box, the `/options` dialog, the crash filter.

### The rest of the layer
- Files: one virtual file layer (case-insensitive, backslash paths, the game's archives), no Win32 file calls in game code.
- Audio: SDL3 audio streams with our own mixer in place of DirectSound 3D; current libvorbis/libogg (or stb_vorbis).
- Movies: done 12-21 (below).
- Networking: identify what the multiplayer code uses (DirectPlay or sockets); port to plain sockets later, not a blocker.

## Graphics
- The game is D3D8 fixed-function. Step 1: a renderer interface carved out of display / renderstate code, with the D3D8 backend kept as reference.
- Step 2: a modern backend through SDL3's GPU API (Vulkan / Metal / D3D12, WebGPU in the browser), emulating the fixed-function states the game uses with a small shader set.
- Compare frames against the original (hook harness screenshots) per scene; widescreen and resolution options come after parity.

## Floating point and determinism (settled 12-21)
- Fact: the game never passes D3DCREATE_FPU_PRESERVE and never sets the FPU control word itself, so D3D8 puts the main thread's x87 into single precision (24-bit, round to nearest) at CreateDevice. Gameplay math on the main thread therefore already rounds every add/sub/mul/div/sqrt to float, which is what IEEE float on SSE/NEON/wasm does. Code before device creation and on other threads runs at the CRT default (53-bit).
- Plan: strict IEEE everywhere (SSE2 / NEON / wasm): no -ffast-math, -ffp-contract=off, no long double, and a bundled correctly rounded float math library (e.g. CORE-MATH) for sin/cos/atan2/pow etc. Result: identical on every platform and the browser, and expected to be nearly bit-identical to the original.
- Remaining differences to expect: the few double variables on the game thread (13 lines in 10 files; at 24-bit precision the original computed them at float precision), unsuffixed double constants (rare double-rounding cases), x87's wider exponent range (overflow/denormal edge cases), and transcendentals where x87 fsin/fpatan round differently from a correctly rounded result (rare).
- Phase 0 keeps x87 so porting bugs and FP drift stay separate; the switch then gets measured with the frame-by-frame diff, and trace-driven function tests get built only for functions that actually drift.
- Original replays need not stay compatible (owner 12-21); pin determinism within the port (netplay, its own replays).
- Done 12-21 (the main thread's control word is 0x7f, 24-bit): SSE2 is the default, `LR2_X87` keeps x87. Measured drifts: PORT_QUEUE.md 26.

## 64-bit and data
- Find every place that loads raw structs from files or stores pointers in 32-bit fields; replace with explicit readers.
- Only then build 64-bit; the inline asm (about seven files) gets rewritten in C++ first.

## Testing
- Keep the hook harness and race scenarios as behaviour oracles; add input-replay tests and frame captures.
- CI on all three platforms once Phase 1 builds.

## Licensing
- LGPL-3.0-or-later like the main repo; SDL3 (zlib) and libvorbis (BSD) are compatible.

## Graphics decisions (owner 2026-12-21, answers GRAPHICS.md section 5)
- Device interface below cDisplay (option B). Keep DXT3, unpack only where BC2 is missing. Commit compiled shaders.
- SDL: one pinned development commit for desktop and web (built from source) until a release has the web GPU backend;
  move the pin on purpose and run the gate; desktop may fall back to a release if the pin causes trouble.
- Browser spike done (SPIKE_WEBGPU.md). Web main loop (owner 12-21): Asyncify (JSPI where present) first; refactor the
  loop to one frame per call later, with the simulation extraction for rollback. A game thread with a command list is a
  shelved alternative.
- A later step may rewrite rendering and the core loop if that ends up cleaner: the original is the oracle. A rewritten
  renderer is judged by game state and pictures, no longer by draw calls.

## Movies (owner 2026-12-21)
- The seven movies are MPEG-1 (.mpg). Decode with pl_mpeg (single C file; confirm its license when fetched and that the
  audio is MP2), behind one interface, after the SDL3 audio mixer. No FFmpeg.

- Done 12-21 (son445): `platform/Movie.h` (pl_mpeg c871f2b, MIT; all seven are 512x384 with MP2 sound, `ATD splash`'s
  is silent), drawn by `Game Code/Movies/Movie Renderer.cpp` through `gfx::Device`. DirectShow, its base classes and with
  them the DirectX 8 SDK are no longer part of the build.

## Portable and Plus (owner 2026-12-21)
- Portable is what a player can do in the shipped game, on a modern stack. Multiplayer there is split screen only; the
  network code stays in the source, switched off.
- Plus will be its own repo, racers2-plus (owner 12-21), started once portable is ready for it.
- All network play, LAN included, is Plus: the retail game never had a working receiving side (NETWORKING.md).
- Plus netplay targets ROLLBACK (owner 2026-12-21): needs the whole simulation saved, restored and re-run; keep the step fixed
  and deterministic, and prefer choices that keep simulation state separable (NETWORKING.md option c).

## Later
- Mods and tools (worlds, bricks, cars, minifigs), widescreen, online play; Rust only for new tools or isolated systems, not a rewrite.

## Open questions for the owner
- Backend (owner 12-21): SDL3 GPU only, for every platform including the browser. Upstream WebGPU support for SDL GPU looks near-term (libsdl-org/SDL issue #16852; experimental SDL_WEBGPU option); build SDL3 from source with it enabled to try the web build early. No separate GLES/WebGL backend unless that path stalls.

## Decided
- Original replays: no compatibility needed (owner 12-21).
- Fork timing: after the survivor fit lands (owner 12-21).
- Platforms: Windows, Linux, macOS, Steam Deck, and the browser (Emscripten; SDL3 core already supports it for window, input, audio).
