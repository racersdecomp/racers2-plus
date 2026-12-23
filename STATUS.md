# Status

As of 2026-12-22, `main` after 4b63be3b1. This is the one list of what has been checked and what is still open: add new open
items here, and delete them when done. "Equal" means equal in what the scripted scenarios of `tools/rt.py` (40) run, not
proven equal.

Since the work moved to a Linux server, **nothing has been run on Windows**. The Linux results are under Wine 10 and Xvfb on
Debian 13, or native with a software Vulkan.

## Checked on Linux

The numbers are from the runs that made each change, each on the tree of that moment. Of these only `port.py gate` was
rerun when this file was last rewritten.

| Check | Result |
|---|---|
| `port.py gate` (x86 SSE2 and x87 against the original) | pass |
| Platform layer test | Wine 143 / 143; native Linux 140 / 140 |
| All 40 scenarios, state, draw and sound calls, SSE2 and x87 (at fe08d5a9e) | 37 pass in each; the other three below |
| Native Linux x86_64 against x86 (`port_replay.py --sides x86,linux`) | 38 of 40 equal: state, sound controls, pictures; `resolution`, `resolutionw` not comparable |
| Web against native Linux (`web_replay.py`, headless Chrome) | all 38 that apply to a browser: state, random streams and sound equal (139,290 frames), 179 pictures equal |
| x64 Windows exe against x86, under wine64 | `menu`, `race`, `adventure`, `demo` equal (the other 36 not run here) |
| `port_asan.py`, under wine64 | `platform`, `movies`, `saveload`, `menu`, `race`, `adventure`, `demo` clean (other scenarios not run) |

The three that do not pass:

- `bossarctic` stops at frame 3508: the original reads an unset stack slot (FIXES.md "Uninitialised memory"). The scenario
  therefore cannot show a new difference after that frame.
- `bossdino`: draws differ in 4 frames from 1430. This is the volcano flicker fix (FIXES.md).
- `resolution`: full screen does not work under Wine; the gate leaves it out on Linux.

**Save fixture.** The scenarios that continue a saved game (19 of them) need `build-hook/rtsaves/continue1`, which is local
only and never committed. It was made again on the server from a new game (recipe: PORTING.md "Pictures and sound"), so its
frames differ from the earlier Windows runs. Whether the cheat codes in the `*cheats` scenarios take effect was not checked.

## Last Windows run

e6c4113ac (Windows 11, RTX 4080 Laptop), none of it rerun on Windows since: builds from a fresh worktree (x86, x87, x64,
web); all 40 scenarios against the original (SSE2 and x87); x64 against x86 40 / 40; SDL GPU on Direct3D 12 against
Direct3D 8, 40 / 40 run with at most 0.21% of a frame differing; gate; web against native 37 of 38.

## What works on which build

| Build | State |
|---|---|
| x86 SSE2 (`build-port/`, the default) and x87 (`build-port-x87/`) | every scenario, against the original |
| x86_64 Windows (`build-port-x64/`, SDL GPU only) | every scenario on Windows; four rerun since |
| Native Linux x86_64 (`build-linux/`, Vulkan; [LINUX.md](LINUX.md)) | builds and plays on a server; no real GPU or Steam Deck |
| Web (WebAssembly, WebGPU; [WEB.md](WEB.md)) | builds on Linux and Windows; the JSPI program passes, the Asyncify one only reached the menu on Linux |
| macOS | does not build (PORTING.md "64-bit and other systems") |

## Open

### Needs a person

- Play it (PORTING.md "Play it"): the five points there, Alt-Tab, minimise, full screen in a race.
- Listen: music, movies against their picture, sound quality HIGH. No check covers what is heard.
- Real keyboard (menus, name entry, key binding, F10), gamepad (steering, rumble, binding screen), two pads, a
  force-feedback wheel (the haptic path has never run), the mouse in full screen.
- A Steam Deck: start from Gaming Mode, gamescope, pad, sound, speed, suspend and resume. Also any real GPU or Wayland.
- A web session by hand: folder picker or drag and drop, save and reload, gamepad, a visible window.
- Agree a pixel threshold for the SDL GPU backend against Direct3D 8.

### Needs Windows

- Build and `port.py gate` there. `log10` (sound volumes) and the pad, window and save changes affect the Windows build.
- `port_asan.py` from a fresh `build-port-asan/`: such a folder could be built without the sanitizer until that was fixed,
  so an earlier "clean" from a folder of unknown age is in doubt. The use-after-return check does not exist there, and
  objects keep a pointer to a description on the stack (`pDesc`) that may be gone.
- Resolution change in a window (checked only under Wine with a doctored mode list; a mode larger than the desktop not
  tried), and full screen at another resolution in a race and with Alt-Tab.

### Steam Deck behaviour (decide or test; mostly from reading the code)

- The d-pad does nothing and Start does not pause (the original's rules); hints show keyboard keys.
- A save keeps each player's controls: one made with the keyboard cannot be driven on a Deck until the pad is chosen under
  CONTROLS. A pad plugged in after the start is not the default device.
- A pad that returns under another name (dock, sleep) becomes a new device; the race listens to the old one.
- Desktop Mode without Steam Input may show the pad twice (unverified). How Steam starts a non-Steam Linux program was not
  established.

### Code

- Uninitialised values left as the original has them: the listener position with no listener, `FindPaletteColour`'s `best`
  when no entry has the alpha, `cHUD::UpdateNetworkRaceResultsText`, `value` for a mouse in `Game Data.cpp`, a thruster's
  steam culling radius (if thrusters vanish at a screen edge where the original's do not, this is why).
- The camera reads a deleted car when leaving a world (kept: clearing it changes `bossmars` frame 2375). It works only while
  the freed block keeps its contents, so no other heap may go under the game before this is dealt with.
- Level files are trusted (counts, sizes, the tiles' mip offsets); this matters only for files that are not the game's own.
  A cut-off install was not played.
- SSE2 rounding in code no scenario runs: `float x = sinf(...)` multiplied again may differ (PORTING.md "What makes clang's
  x87 floats differ"); other `GetLength()` callers may need another grouping; multiply-adds other than `Matrix::GetMatMul`
  can round denormals differently.
- Not compared in the disassembly: the dot products of skin blending and `RayTriangleIntersect`.
- `cMenuBox::SetUpMenuBoxOverlays` positions differ in the last digits (menu, frame 674); cosmetic.
- `port/d3dx_port.cpp`'s DXT compressor is plain: texels differ slightly from D3DX 8's.
- Saves made by the retail exe or an older port build still carry leftover memory bytes; sharing one shares them.
- More than 16 weapons live at once has never been forced by a run.
- Chat typing in the lobby, the CD music's end-of-track message, minimising and high-density displays were not checked on
  SDL's window. The `/options` dialog and the crash filter are still Win32.
- Game paths longer than 260 characters still fail unless long paths are switched on.

### Not covered by any check

- Network play (none shipped; NETWORKING.md), other GPUs, drivers and slower machines, a real device loss, a crash or power
  cut while saving.
- Content the 40 scenarios do not reach: the other adventure worlds' hubs and bonus games, end sequences.
- Not reviewed by a second worker: `port/rollback_test.cpp`, the `hook/` harness, the shaders' arithmetic, `third_party/`.

### Tools and other systems

- Under Wine: run one game at a time on a display. `port.py shots`, `frames` and `draws` were barely used on Linux.
  `port_argorder.py` failed on Linux when last tried, `port_layout.py` needs VC6, `port_fpgroup.py` and `port.py calls` need
  capstone and pefile. `web_browser.mjs --edge` does nothing on Linux.
- macOS build, Metal (MSL shaders are generated but never compiled), ARM64.
- The shadercross download in `fetch_portable_toolchain.py` is a CI artifact that expires 2027-03-18: keep a copy or build it
  from source before then.

## Plus

Everything above is portable's list. In Plus the points of "Steam Deck behaviour" are done (INPUT.md), but not tried on a
real Deck. What a feature's own tests covered stands with it in PLUS.md, NETWORKING.md, INPUT.md and LINUX.md. Open (from the
review of the first version and since):

- **Forged datagrams** (play by address; by room code the channels are encrypted). Nothing but the address and the room's
  number says who sends. A random token in every datagram would stop everybody who cannot read the traffic.
- A peer with the right build is believed: a cheating one can send any controls. Switches that change the race (`/cars`, `/racers`,
  `/track`, `/startpos`) are not compared: on one side only they put it out of step.
- A new window size or a lost graphics device during a netplay race: a rollback puts back a heap that points to the old device
  objects. 25 resizes with rollbacks did not crash, on the null device only.
- Commentary queued in a tick that is run again is lost.
- The cheats a player had on are off after a netplay race and do not come back.
- Never tried: netplay between two different computers (`sinf` and the like, the CPU, the Windows version), over the internet,
  with sound that somebody heard; anything of Plus on real Windows since the work moved to Linux.
