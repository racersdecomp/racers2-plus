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
| Web against native (`web_replay.py`, headless Chrome) | 17 of the 21 without a save fixture; the other 19 cannot run |

Failures, all in the web build:

| Scenario | First failing frame | What | Queue |
|---|---|---|---|
| `demo` | sound 5677 (`rng1` from 4898) | game state and pictures pass | 62 |
| `demoweapons` | sound 5619 (`rng1` from 4898) | game state and pictures pass | 62 |
| `resolution` | sound 617, picture 800 | no resolution slider in the browser; game state passes | 63 |
| `resolutionw` | sound 617, picture 800 | the same | 63 |

## What works on which build

| Build | State | Held to |
|---|---|---|
| x86 SSE2 (`build-port/`, the default) | every scenario | the original: state, draws, sound |
| x86 x87 (`build-port-x87/`) | every scenario | the original: state, draws, sound |
| x86_64 (`build-port-x64/`, SDL GPU only) | every scenario | x86: state, sound buffer controls, sampled pictures |
| SDL GPU backend (`LR2_GFX=sdl`, Direct3D 12) | every scenario | Direct3D 8: pictures at 5 frames each, and movie pictures |
| Web (WebAssembly, WebGPU) | arcade race, menus, builders, adventure start, demo, split screen | native x86: see above |
| Linux, macOS | do not build (PLATFORMS.md) | |

## Never checked, or not in this pass

Never, by anything in the repository:

- What a player hears: music, movie sound, the mixed output on a real device during play.
- Network play (none in the web build; native not connected).
- Other computers: other GPUs and drivers, other capability sets, slower machines.
- A real driver reset or removed device; a real crash or power cut while saving.
- The content the 40 scenarios do not reach: the other adventure worlds and bonus games, end sequences (GRAPHICS.md 1.1).
- Level and movie files that are not the game's own.

Not in this pass:

- Web: Asyncify, Edge, a visible window, save and reload (not run since saving changed, queue 52), the worlds that need a
  save fixture.
- SDL GPU on Vulkan.
- `port_asan.py`, `rollback.py`, the static checks (`port_fpgroup.py`, `port_argorder.py`, `port_layout.py`).
- `port.py shots` (screenshots of both exes on the real display).
- A fresh download by `fetch_portable_toolchain.py` (only `--check`).

## Needs a person

- Play it (PORTING.md "Play it"): the five points there, and Alt-Tab, minimise, full screen in a race.
- Listen: music, movies against their picture, sound quality HIGH.
- Real keyboard, gamepad (rumble, binding screen), two pads, force-feedback wheel, mouse in full screen (queue 37).
- A web session by hand: folder picker or drag and drop, save and reload, gamepad.
- Agree a pixel threshold for the SDL GPU backend (GRAPHICS.md).
