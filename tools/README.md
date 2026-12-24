# The tools

Python 3 and nothing else, unless said. Each file's head says how to use it.
`slots_test.py`, `profile_test.py`, `cheats_test.py`, `flash_test.py`, `carselect_test.py`, `vehicles_test.py`, `planes_test.py` and `rate_test.py` run the Linux program in `build-game/`: put a copy of the
installed game's folder there (git ignores it).

| Build | |
|---|---|
| `fetch_portable_toolchain.py` | downloads compiler, SDL3 and libraries into `toolchain/`, pinned and SHA-256 checked |
| `port.py` | the Windows programs, and the checks against the original (PORTING.md "The checks") |
| `linux.py`, `web.py` | the Linux program and its package; the web build and a local server |
| `windows.py` | the Windows package (WINDOWS.md) |
| `online.py`, `netplay_build.py`, `port_resources.py`, `link_order.txt` | parts of those: the library for room codes, netplay's version and memory ranges, the exe's icons, the order of the units |
| `build_shaders.py` | compiles `gfx/shaders/screen.hlsl` into the committed headers |

| Check | |
|---|---|
| `port.py gate` | against the original; **before every commit** |
| `port_replay.py`, `web_replay.py`, `rate_test.py` | the same race on two systems, natively and in the browser, at two frame rates |
| `rollback.py` | every tick run again |
| `port_asan.py`, `port_layout.py` | sanitizers; class layouts |
| `linux.py test` | the platform layer: input, files, sound (155 checks) |
| `netplay_test.py`, `netplay_fuzz.py`, `rooms.py test` | online races on one computer, a hostile peer, the room service (NETWORKING.md) |
| `update_test.py` | the Linux package's updates: every failure, a whole one with the real game (LINUX.md "Updates") |
| `update_windows_test.py` | the same for the Windows package's, under Wine (WINDOWS.md) |
| `steam_test.py` | the Linux package in Steam's library: the list, the pictures, Steam running (LINUX.md "Steam's library") |
| `setup_test.py`, `slots_test.py`, `cheats_test.py` | the launcher, the save slots, the cheats pages |
| `profile_test.py` | the profile for online play: kept, copied, damaged; the saves the same byte for byte |
| `vehicles_test.py` | every PLUS vehicle, car swaps, grids of eight; how full the fixed tables get |
| `planes_test.py` | the hidden planes: flights in every world, crashes, edges, the way back, the saves the same |
| `audio_test.py`, `flash_test.py`, `carselect_test.py` | loudness and sound counts, pictures between ticks |

Used by these: `rt.py` (the scripted scenarios), `rtstate.py`, `rtobjects.py`, `rtobjects.txt` (what of the game's state is compared), `rtvisual.py` (pictures),
`web_browser.mjs` (drives Chrome), `memcap.py` (memory limit), `make_cabinet.py` (installer archives), `steer/` (waypoints and scripted events).
