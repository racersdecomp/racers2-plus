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

223 warnings in 53 files (86 int to pointer, 56 pointer to int, 24 int to `void*`, 18 `void*` to int, 39 `size_t`
narrowed). The most: `scPartitionerMobile.cpp` 50, `Network.cpp` 14, `Lego Car.cpp` 13, `Textures.cpp` 10,
`scTriangle.cpp` 10, `Lego Wheel.cpp` 9. A pointer to int cast is not a bug where only low bits are wanted (alignment) or
where the value is a small integer kept in a pointer; each needs reading.

Errors: 20. 19 are size checks (`FE_SIZE_CHECK` in `Menu.cpp`, four in `D3D Renderer Setup.cpp`, two in
`gfx/DeviceD3D8.cpp`), which are expected to fail; one is `DialogBoxParamA`'s callback type in `Load World.cpp`.

982 records of `src/` compared, 561 change size or offsets. That matters only where a size or offset is written as a number
(allocations such as `GetMemory(0x1894, ...)`, `operator new(0x14)`, `count * 4` for pointers, loops over `int*`) or comes
from a file.

## Structs loaded from files

| Data | Structs whose layout changes | State |
| --- | --- | --- |
| Model files: detail levels, render groups, vertex buffer header, materials | `sModelGroup`, `cRenderGroup`, `cSourceVertexBuffer`, `cMaterialProps` | done: `Render/Model File.h` |
| Terrain `TerrData.tdf`: tile table, texture order | `sTerrainTile` (`sMapGrid`), `sTerrainTile**` | read: `Terrain/Terrain File.h`. `WriteTerrainData` (runs only if the file is missing) still writes the structs raw |
| Localisation lookup (not read from the file, allocated as 8 bytes an entry) | `sLocalisationLookup` | done |
| Collision hulls | `cCollisionShell`, `scShape`, `scAABBtree`, `scTerrain`, `scMesh`, `scTriangle`, `scChilds`, its array of shell pointers | open |

The hulls are one 32-bit block whose pointer slots are patched in place (`scFile Read.cpp`, `scHierarchy.cpp`), and the
slots double as "this part is there" flags. `Models.cpp` reads the block from the file, and copies it with `memcpy` and
patches it again; terrain and box hulls are packed from memory by `scFile Write.cpp` into blocks of fixed size (0x1894,
0x8c). A 64-bit reader has to build a larger block (a size pass, then a converting copy), keep its length for the copy, and
the packer has to write the file's layout or build the native one.

Unchanged on x86_64, so read as they are: saves (`sSaveData`), `LR2.cfg`, car records, object descriptors (`sInit*`,
`sObjectDesc`), animation and skeleton headers, `FILELIST.INF`, `Compress.Inf`, control recordings, brick collision
headers. Read field by field: skin blend vertices, shadow data.

This list comes from the read calls and the casts of loaded buffers that were looked at; a struct reached some other way
would not show. Only a 64-bit build that loads every level proves it.

## What a 64-bit build would take

1. The hulls and the terrain writer from the table above.
2. The casts and written sizes above.
3. A renderer without `Engine/Direct3D`'s asm and 32-bit assumptions (the graphics work). Windows x64 has Direct3D 9 and
   later, no Direct3D 8 (not checked here: the toolchain's x86_64 libraries).
4. The build: `port/toolchain.cmake` for `x86_64-w64-mingw32`, SDL3 built a second time for it, no `--image-base 0x400000`.
5. A check: the harness reads the original's addresses and layouts, so a 64-bit exe cannot be traced by it as it is.
   Comparing a 64-bit build with the 32-bit SSE2 one needs a state trace that does not depend on layout.

## What Linux or macOS would take

Downloads we do not have: a compiler and headers for the system (a machine or a sysroot), its SDL3 build dependencies. Code:
a `gfx` backend (no Direct3D), the calls and types above, 16-bit characters, `DWORD` and friends declared by us,
DirectSound's declarations for the mixer's interface, the registry settings as a file.
