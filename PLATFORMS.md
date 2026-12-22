# 64-bit and other systems: what is left

Measured 2026-12-21 on the sources of this commit. Numbers come from two tools; run them again after changes (both need a
configured and built `build-port/`):

- `python tools/port_64bit.py [--records]`: every unit syntax-checked for x86_64 (the toolchain has those headers already),
  pointer casts and errors by file, records whose layout changes.
- `python tools/port_windows.py [--files]`: Windows headers, type names and imported calls in `src/`.

Neither compiles for Linux or macOS: the toolchain has no headers for them. What is said about those below is from reading
the code.

## Windows left in `src/` (outside `platform/` and `gfx/`)

| Header | Files that include it |
| --- | --- |
| `<windows.h>` | 16 |
| `<dsound.h>` | 5 |
| `<mmsystem.h>` | 4 |
| `<new.h>` | 2 (`Skidmark.cpp`, `Game Control.cpp`) |
| `<mmreg.h>`, `<objbase.h>`, `<shfolder.h>`, `<dplay8.h>`, `<dplobby8.h>` | 1 each |

No Direct3D header is included outside the D3D8 backend any more. Windows and Direct* type names: 828 uses in 10 files of
`Engine/Direct3D` (our own declarations of the Direct3D values now), 556 uses in 48 files elsewhere, mostly networking
(`Network.cpp`, `PC Network.cpp`, `Network.h`: 153), sound (`Wav Stream`, `Sound 3D`, `Sound Mono`, `Sound Stereo`,
`Commentary Player`: the DirectSound interfaces of `platform/Sound.h`) and `File Support`. COM methods are calls through a
vtable and are only seen as these type names.

Imported calls: 27 functions from 11 units.

| What | Calls | Where | Portable way |
| --- | --- | --- | --- |
| Wide strings | `MultiByteToWideChar`, `WideCharToMultiByte` | `Network.cpp`, `PC Network.cpp` (network play is off), `CD Music.cpp` (never runs) | own conversion (game text is UTF-16) |
| Music stream thread | `CreateThread`, `CreateEventA`, `PostThreadMessageA`, `PeekMessageA`, `MsgWaitForMultipleObjects`, `WaitForSingleObject`, `SetThreadPriority`, `CloseHandle` | `Wav Stream.cpp` | a thread and queue in `platform/`; not a plain swap: the thread's message loop is the logic |
| `/options` dialog | `DialogBoxParamA`, `EndDialog`, `SendDlgItemMessageA`, `Reg*` | `Load World.cpp` | Windows only; leave out elsewhere |
| Window measurements | `GetClientRect`, `GetSystemMetrics`, `GetWindowRect` | `Screen Shot.cpp`, `Window Setup.cpp` | a layer function for the window's size |
| Crash filter, COM | `SetUnhandledExceptionFilter`, `CoInitializeEx`, `CoUninitialize`, `CoCreateInstance` | `WinMain.cpp`, `PC Network.cpp` | drop the filter elsewhere; COM goes with DirectPlay |
| Keyboard layout | `GetKeyboardLayoutNameA` | `Secondaries.cpp` | a layer function |
| Renderer | `GlobalMemoryStatus`, `strupr` | `Engine/Direct3D` | as elsewhere (`SDL_GetSystemRAM`, `Core/Text Case.h`) |

Done (son450): Microsoft's C string calls (`Core/Text Case.h`), `GlobalAlloc` / `GlobalFree`, `MessageBoxA`
(`Platform::ErrorBox`), `OutputDebugStringA`.

Also outside Windows:

- **`wchar_t` is 4 bytes there.** The localisation files and the game's text are UTF-16: 166 uses of `wchar_t` in 29 files.
  This breaks a Linux or macOS build even at 32 bits; it needs a 16-bit character type.
- `long` is 8 bytes on 64-bit Linux and macOS (4 on Win64): 35 uses, and `DWORD` / `LONG` once we declare them ourselves.
- Paths are written with backslashes (589 string literals contain `\\`, not all of them paths); `Platform::ResolvePath`
  handles those that reach a file call through the layer.
- `platform/PlatformSDL.cpp` itself has a few Windows calls (registry, single instance, window raising) and
  `platform/Sound.h` takes DirectSound's types from `<dsound.h>`: another system needs those declarations.
- `gfx/D3D8Names.h` includes `<windows.h>` for `HRESULT` and `DWORD`, and `gfx/Types.h` uses `long` and `unsigned long`
  where Direct3D 8 has 32 bits (the backend's size checks fail where `long` is 8 bytes).
- `hook/` (the test harness) is Windows only and stays so: it compares against the original exe.

## Inline asm

Outside `Engine/Direct3D` none of Microsoft's `__asm` is left. What remains there is GNU asm that only x86 compiles:
`Windows/Platform Support.cpp` (x87 control word, guarded by `__i386__` / `__x86_64__`) and `port/include/port_compat.h`
(x87 transcendentals, only with `LR2_X87`).

`Engine/Direct3D` still has `__asm` in 6 files (lines with `__asm`): `D3D Rendering.cpp` 27, `D3D Textures.cpp` 10,
`D3D Render Terrain.cpp` 9, `D3D Renderer Setup.cpp` 9, `D3D Lighting.cpp` 8, `Platform Specific Accelerator.cpp` 2. It
needs `-fasm-blocks` and an x86 target; the graphics work owns it.

## Pointers in 32-bit fields, int / pointer casts (x86_64)

Done (son455): pointers that were kept in `int` are in pointer-sized types (the collision lists' node data, scripted
events, menu items, message data, the network queue), and pointer arrays are allocated by `sizeof`. On i686 `intptr_t` is
`int`, so the assembly of every unit of `src/` stayed the same but `Overlay.cpp` (`SetText` wrote a pointer into its
`int` parameter) and the units of the hull change.

Left: 49 warnings. 34 are `size_t` / `ptrdiff_t` narrowed to `int` (string lengths, list counts: no pointer is lost). The
others are in `Engine/Direct3D` or at its `int` interface (`Models.cpp`, `GetPlatformSpecificGeometry`): the graphics
work's. 19 errors, all size checks that are expected to fail (`FE_SIZE_CHECK` in `Menu.cpp`, `D3D Renderer Setup.cpp`,
`gfx/DeviceD3D8.cpp`).

988 records of `src/` compared, 563 change size or offsets. That matters only where a size or offset is written as a
number or comes from a file. The allocations and loops looked at for this were those of `GetMemory` / `operator new`
with a literal or `* 4`; a size written another way would not show.

## Structs loaded from files

| Data | Structs whose layout changes | State |
| --- | --- | --- |
| Model files: detail levels, render groups, vertex buffer header, materials | `sModelGroup`, `cRenderGroup`, `cSourceVertexBuffer`, `cMaterialProps` | done: `Render/Model File.h` |
| Terrain `TerrData.tdf`: tile table, texture order | `sTerrainTile` (`sMapGrid`), `sTerrainTile**` | done: `Terrain/Terrain File.h`, read and written |
| Localisation lookup (not read from the file, allocated as 8 bytes an entry) | `sLocalisationLookup` | done |
| Collision hulls | `cCollisionShell`, `scShape`, `scAABBtree`, `scTerrain`, `scMesh`, `scTriangle`, `scChilds`, its array of shell pointers | done: `ConvertHullBlock` |

The hulls are one block whose pointer slots are patched in place and double as "this part is there" flags. Done (son455):
`ConvertHullBlock` (`scFile Read.cpp`) converts a model file's block into the build's own layout, which the in-place
patching then works on (so does the copy of a model), and the packer and unpacker use `sizeof`. In a 32-bit build the
converted block equals the file's (compared byte for byte on every load of 13 scenarios, temporary code). On 64-bit the
block's parts are not aligned to 8 bytes (fine on x86-64 and ARM64, not strictly C++).

Unchanged on x86_64, so read as they are: saves (`sSaveData`), `LR2.cfg`, car records, object descriptors (`sInit*`,
`sObjectDesc`), animation and skeleton headers, `FILELIST.INF`, `Compress.Inf`, control recordings, brick collision
headers. Read field by field: skin blend vertices, shadow data.

This list comes from the read calls and the casts of loaded buffers that were looked at; a struct reached some other way
would not show. Only a 64-bit build that loads every level proves it.

## The x86_64 Windows build (son460)

    python tools/port.py --x64 build          # build-port-x64/, SDL GPU backend only
    python tools/port.py build                # the x86 build it is compared with
    python tools/port_replay.py menu race     # both run the same replay; the game state of every frame, bit for bit
    python tools/port_replay.py --shot 300,1500,3000,4500,6000 all   # every scenario, pictures too: about 11 min

The 32-bit builds stay the default. `Engine/Direct3D`'s asm has C++ versions for x86_64.

**Run the 64-bit exe only under a memory limit.** An early one reached 34 GB and took the machine down (a render list
whose pointer arrays were cleared by `* 4` became a cycle). `port_replay.py` starts both exes in a job object limited to
2 GB, with a timeout; for anything else use `python tools/memcap.py --timeout 300 -- <full path of the exe>`.

The harness reads the original's addresses, so it cannot drive this exe. `platform/Replay.h` is the check: `LR2_REPLAY`
fixes the clock and the keys, skips movies and writes each frame's state (`port/replay_state.cpp`). It also does the
harness's autosteer, teleports and weapon grants (`LR2_REPLAY_STEER`, `LR2_REPLAY_ACTIONS`), and mixes a frame of sound
per presented frame, so that play positions follow the fake clock.

Equal to x86 (son464), all 40 scenarios of `tools/rt.py`: mode, race state, random generators, racers, the foyer / bonus
player's car, a hash of every sound buffer's controls, and the pictures at the `--shot` frames, pixel for pixel. The
platform test passes (112 of 112). One bug was found: `Water Courses.cpp` stepped its grids by `0x3c` (crash in `intro`).

Not compared on x86_64: the other game objects (the harness's per-class object trace reads the original's addresses),
pictures between the sampled frames, the samples and the mixed output, the streamed music, the movies' pictures and
sound, the Direct3D 8 backend (not in this build), the `/options` dialog, the debug visualisation views, networking,
saving a game, a real window, device, keyboard or pad.

Still true: the structs the engine reads by hand-written views (`Anim Master.h`, `Weapon Oilslick.h`, `Script Trigger.h`)
are padded to the x86_64 layout by number. A field added to the class behind one of them moves it silently, except in
`Anim Master.cpp`, which checks its offsets when compiled. Other places with a size or offset written as a number may
remain: they show up only when the code runs.

## What Linux or macOS would take

The game calls the C library's `rand` (intermittent sounds, the corkscrew's trail) and expects Microsoft's sequence: take
the replacement in `port/web/web_compat.cpp` along.

Downloads we do not have: a compiler and headers for the system (a machine or a sysroot), its SDL3 build dependencies. Code:
a `gfx` backend (no Direct3D), the calls and types above, 16-bit characters, `DWORD` and friends declared by us,
DirectSound's declarations for the mixer's interface, the registry settings as a file.
