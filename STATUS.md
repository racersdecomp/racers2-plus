# Status

Full verification of `main` at e6c4113ac, 2026-12-22 (Windows 11, 22 threads, RTX 4080 Laptop), before `racers2-plus` is
forked from it. "Equal" means equal in what the 40 scenarios of `tools/rt.py` run, not proven equal.

## Checks

| Check | Result |
|---|---|
| Fresh worktree: `port.py build`, `build --x87`, `--x64 build`, `web.py build` | pass (toolchain and SDL3 libraries reused) |
| SDL3 from the pinned source, same options as `port.py` | pass |
| State against the original, SSE2 | 40 / 40 |
| State, draw calls, sound calls, x87 (original's traces recorded again) | 40 / 40 |
| The same with `--dirty-heap` (no object comparison), x87 | 40 / 40 |
| State, draw calls, sound calls, SSE2 | 40 / 40 |
| `port.py gate` (platform test 143 / 143) | pass |
| x64 against x86 (`port_replay.py`, state and sampled pictures) | 40 / 40 |
| SDL GPU (Direct3D 12) against Direct3D 8 (`port.py frames`) | 40 / 40 run, 210 frames, at most 0.21% of a frame differs; no threshold agreed |
| Web against native (`web_replay.py`, headless Chrome; rerun after queue 62, 63) | 37 of 38; `graphics`: one picture lacks a menu row a browser cannot have (WEB.md) |

The web build's failures of that pass (`demo`, `demoweapons`, `resolution`, `resolutionw`) and those the save fixtures
then showed (`race_mars_t1`, `race_mars_t2`, a picture in `adventure`) are dealt with (queue 62, 63; son474). After that
change: the 40 scenarios against the original (SSE2; state, draws, sound) 40 / 40; web as above, state, all random
streams and sound equal in all 38 that apply. x87, x64, frames and the gate were not rerun.

## What works on which build

| Build | State | Held to |
|---|---|---|
| x86 SSE2 (`build-port/`, the default) | every scenario | the original: state, draws, sound |
| x86 x87 (`build-port-x87/`) | every scenario | the original: state, draws, sound |
| x86_64 (`build-port-x64/`, SDL GPU only) | every scenario | x86: state, sound buffer controls, sampled pictures |
| SDL GPU backend (`LR2_GFX=sdl`, Direct3D 12) | every scenario | Direct3D 8: pictures at 5 frames each, and movie pictures |
| Web (WebAssembly, WebGPU) | the 38 scenarios that apply to a browser | native x86: see above |
| Linux x86_64 (`build-linux/`, SDL GPU on Vulkan; [LINUX.md](LINUX.md)) | 38 scenarios; `resolution`, `resolutionw` not comparable | x86 under Wine: state, sound buffer controls, sampled pictures |
| macOS | does not build (PLATFORMS.md) | |

## Never checked, or not in this pass

Never, by anything in the repository:

- What a player hears: music, movie sound, the mixed output on a real device during play.
- Network play (none in the web build; native not connected).
- Other computers: other GPUs and drivers, other capability sets, slower machines.
- A real driver reset or removed device; a real crash or power cut while saving.
- The content the 40 scenarios do not reach: the other adventure worlds and bonus games, end sequences (GRAPHICS.md 1.1).
- Level and movie files that are not the game's own.

Not in this pass:

- Web: Asyncify, Edge, a visible window, save and reload (not run since saving changed, queue 52).
- SDL GPU on Vulkan with a real driver (Mesa's software one: LINUX.md).
- `port_asan.py`, `rollback.py`, the static checks (`port_fpgroup.py`, `port_argorder.py`, `port_layout.py`).
- `port.py shots` (screenshots of both exes on the real display).
- A fresh download by `fetch_portable_toolchain.py` (only `--check`).

## Needs a person

- Play it (PORTING.md "Play it"): the five points there, and Alt-Tab, minimise, full screen in a race.
- Listen: music, movies against their picture, sound quality HIGH.
- Real keyboard, gamepad (rumble, binding screen), two pads, force-feedback wheel, mouse in full screen (queue 37).
- The Linux build on a Steam Deck: start from Gaming Mode, pad, sound, speed, suspend and resume (LINUX.md).
- A web session by hand: folder picker or drag and drop, save and reload, gamepad.
- Agree a pixel threshold for the SDL GPU backend (GRAPHICS.md).
