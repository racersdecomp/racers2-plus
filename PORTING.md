# Porting: the clang build

The game builds with llvm-mingw (clang, i686, strict SSE2; x87 as an option); `port/` is the CMake project and the only build. Visual C++ 6.0 is no longer
supported here: the matching build lives in the preservation repository. What is checked and what is open: [STATUS.md](STATUS.md).
Fixes, differences and kept quirks: [FIXES.md](FIXES.md) (add a line with every such change).

## Scope

- **Portable is what a player can do in the shipped game, on a modern stack**: Windows, Linux (Steam Deck), the browser, later
  macOS. Multiplayer is split screen only; the network code stays in the source, switched off.
- Anything a player could not do in the retail game belongs to racers2-plus, all network play included (NETWORKING.md).
- The original exe is the reference: every step is checked against its behaviour. Original replays need not stay compatible;
  determinism within the port is kept (fixed step, seeded generators, no new dependence on the clock), for netplay later.
- License: LGPL-3.0-or-later, as the preservation repository; the bundled libraries keep their own.

## Build and run

```
python -I tools/fetch_portable_toolchain.py          # once: llvm-mingw, CMake, Ninja, SDL3's source into toolchain/ (pinned, SHA-256 checked)
python tools/port.py setup --shared DIR --game EXE   # once: DIR has build-hook/d3d8_capture.txt; EXE = the original
python tools/port.py build                           # incremental; build-port/LEGORacers2.exe (SSE2). The first time also SDL3 (1-2 minutes)
python tools/port.py build "path/to/LEGO Racers 2.iso" # with your copy of the game (iso, drive or exe): also its icon and dialog
python tools/port.py build --x87                     # the x87 build, build-port-x87/; --x87 works on check and calls too
```

Run the exe with the installed game's directory as the current directory (`/windowed` for a window, `/skipintro` to start without
the three boot videos). No game data goes into the repository: the retail exe taken from your disc stays in iso/, which git ignores.

## Linux (cross-build and check under Wine)

The native Linux program is another build: [LINUX.md](LINUX.md).

The same Windows exes, built with a Linux llvm-mingw and run under Wine on an X server. Needs cmake, ninja, python3,
wine (32-bit; wine64 too for the 64-bit exe) and Xvfb; no root. Tried on Debian 13 with wine 10.0.

```
python3 -I tools/fetch_portable_toolchain.py      # llvm-mingw for Linux and SDL3's source, pinned and SHA-256 checked
export WINEPREFIX=/a/new/dir/for/this DISPLAY=:86 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
Xvfb :86 -screen 0 1280x1024x24 -nolisten tcp &   # any free display number
wineboot -i                                       # once
python3 tools/port.py setup --game "/a/COPY/of/the/game/LEGO Racers 2.exe"
python3 tools/port.py gate
```

`toolchain/local.json` is shared by all worktrees. To give one worktree its own game copy, set
`LR2_CONFIG=/path/of/its/own/local.json` before `setup` and every later command.

Once per prefix and checkout, besides:

- The original's disc check (ours makes it too): the registry key `HKLM\SOFTWARE\LEGO media\games\LEGO Racers 2`
  (`CDpath`, `moviespath`) and a Wine drive of type `cdrom` holding the disc, as an installed game has them. Without them
  the game waits at "insert the CD": a replay stays in game mode 0. An empty `language/export.Swe` will do as the disc:

  ```
  mkdir -p /a/disc/language && touch /a/disc/language/export.Swe
  ln -sfn /a/disc "$WINEPREFIX/dosdevices/e:"
  wine reg add 'HKLM\Software\Wine\Drives' /v e: /d cdrom /f /reg:64    # Wine's own key: the 64-bit view in a 64-bit prefix
  K='HKLM\SOFTWARE\LEGO media\games\LEGO Racers 2'                     # the game reads the 32-bit view, x64 build too
  wine reg add "$K" /v CDpath /d 'E:\' /f /reg:32
  wine reg add "$K" /v moviespath /d 'Z:\a\COPY\of\the\game\' /f /reg:32
  wineserver -w
  ```
- The null Direct3D's capture, `build-hook/d3d8_capture.txt` in the shared directory: set `LR2HOOK_D3DCAPTURE` to a
  `Z:\...` path and run `port.py check menu --real-display` once (Wine's own Direct3D answers), then put the file there.

`port_replay.py` and `port_asan.py` run here too. The 64-bit exes (x64 replay, the sanitizers) need wine64 and a 64-bit
prefix; `--only x86` does without. The sanitizer build is large there (4.8 GB resident seen, flat over a run).

What differs from Windows: one game at a time (side by side on one X display both exes ended early); the harness sets the
prefix's caption height so that the window frame is Windows' 10 x 33 pixels; full screen does not work (the original
leaves at once, scenario `resolution`). Wine's C runtime math rounds to the x87's precision, which the game sets to 24
bits; Windows' does not. So the port calls `fma` and `log2` at 53 bits (`port/include/port_crt53.h`) and computes `log10`
itself. A new call of an inexact CRT math function needs the same.

## Play it

For a person, in PowerShell at the repository's root, on Windows with the game installed. `LR2_USER_DIR` puts saves and
`LR2.cfg` in a test directory (it must exist and be short: the game's path buffers hold 128 bytes), so the real ones in
My Documents are not touched. One thing is not redirected: changing the language writes the registry value the original
uses.

```
python tools/port.py build
$exe = (Resolve-Path build-port\LEGORacers2.exe).Path
$env:LR2_USER_DIR = "$env:TEMP\lr2play"; New-Item -ItemType Directory -Force $env:LR2_USER_DIR | Out-Null
$game = "C:\Program Files (x86)\LEGO Media\LEGO Racers 2"     # your installed game
Start-Process $exe -ArgumentList /windowed -WorkingDirectory $game
```

Without `/windowed` it runs full screen. GAME OPTIONS > GRAPHICS > SCREEN RESOLUTION changes the display mode there and
the window's size in a window (the original: full screen only); the choice is kept at once (PLUS.md "The settings menu"). Menus: arrows, Enter, Escape. For the picture's size see "Screen size and shape" below. Look and
listen for:

1. **Intro movies**: `LEGO splash` (about 20 s, cannot be skipped), `ATD splash` (4 s; its sound track is silent), then the
   LEGO Racers 2 movie (85 s). Escape skips the last two. Picture the right way up, natural colours, filling the window,
   no stutter; sound clean and in step with the picture to the end; no leftover sound after a skip. The window can be
   dragged and closed while a movie plays.
2. **Menus**: music, a sound on each move; the car builder's model turns and looks right.
3. **A race** (1 Player): engines and pickups sound from the correct side, pitch falls as a car passes; Escape pauses; the
   keys (or a pad, with rumble) feel right.
4. **Adventure**: the world's movies play and can be skipped, the game continues after them with its music.
5. **Save, quit, start again, load**: the save is there, and new files are only under `$env:LR2_USER_DIR`.

Also worth a try: Alt-Tab away and back (sound effects mute without the focus), minimise, another window size.

## Plus: walkers, Berg, the dinosaurs, the blimp, the shuttle and the sea plane

Car select (LEFT of the first car) and the lobby (after the cars) offer Dino Island's sea plane and four dinosaurs, the
shuttle, the blimp, Berg and the brick-built red mech. They drive like a car. `/playas plane`, `trex`, `stegosaurus`, `triceratops`,
`pteranodon`, `shuttle`, `blimp`, `berg` or `bricks` (the red mech) puts the player in one without choosing, in a one-player arcade, quick or league race. Rules: [PLUS.md](PLUS.md).

`/playas mech` (the Mars boss mech), `redmech`, `hopper` or `beast` (the other Martian walkers) are real walkers, in the same
races only. In the "Play it" commands above: `-ArgumentList "/windowed /playas mech"`. Up runs, Left / Right turn, Space
brakes; there is no reverse (turn on the spot). The fire button fires a picked-up weapon.

## Plus: the tour

Start with `/tour` (`-ArgumentList "/windowed /tour"`), then 1 Player > TOUR: name, driver, car, and five races follow, one
on a random track of each world and Rocket Racer one against one last. After each race choose "next race", then one of
three upgrade cards. Rules and card effects: [PLUS.md](PLUS.md). `/tourseed N` repeats a draw of tracks and cards. The
adventure save is not touched.

## Plus: two to eight players over a network

By room code: MULTIPLAYER > ONLINE. That needs `tools/fetch_portable_toolchain.py --online` before the build (libdatachannel and Mbed TLS;
the build puts `lr2online.dll` and `cacert.pem` beside the program) and a room service: `tools/rooms.py serve` on this computer, or
[rooms/README.md](rooms/README.md). Whoever hands on the Windows build adds the licences: `online.add_licenses` in `tools/online.py`.
By address:

One game starts with `/host`, the others with `/join <the host's address>`. All show the lobby: the leader picks the mode and
track, each picks or builds a driver and a car, and READY on all starts. Player one's keys on both. Switches, limits and internet play: [NETWORKING.md](NETWORKING.md)
"Plus: rollback netplay".

## Screen size and shape

How a player picks the resolution:

| Wanted | How |
| --- | --- |
| Full screen at the desktop's resolution | nothing: the default |
| Full screen or a window at another resolution | GAME OPTIONS > GRAPHICS > SCREEN RESOLUTION; kept at once in `plus.cfg` (PLUS.md "The settings menu") |
| A window | `/windowed`: three quarters of the desktop; resize or maximise it and the picture is redrawn at its size |
| A window or full screen of a given size, this run only | `/width 2560 /height 1440` |
| The original's picture, stretched to the screen's shape | `/stretch` |

`LR2.cfg` holding 640 x 480 x 16 counts as nothing chosen (the original writes that with every save), so it gives the
desktop's resolution; picking 640 x 480 in 16-bit in the menu is therefore not remembered.

At other shapes than 4:3 (`src/Engine/Render/Screen Shape.h`; drawing only):

- The 3D view shows more to the sides (below 4:3, more above and below). Split screen keeps each half's 4:3 framing and
  widens it the same way. There is no cap for very wide screens.
- Menus, text and the mouse pointer keep to a centred 4:3 part; what covers the whole width (fades, backgrounds) fills the
  screen. The race HUD's corner elements move out to the screen's edges.
- Movies keep to 4:3, black beside them.

The harness asks for `/stretch`: its picture, 630 x 447, is not 4:3, and it compares with the original.

## The checks

| Command | What | Time (22 threads) |
| --- | --- | --- |
| `python tools/port.py build` | incremental build | 1-3 s for a unit, 12-20 s after `maths.h`, 40 s full |
| `python tools/port.py gate` | **run this before every commit**: both builds + 4 scenarios each against the original, and on x87 the platform layer's test (input, files, mixer) and the draw and sound calls of menu, builder, options, highsound, resolution; on SSE2 also `resolution` on the SDL GPU backend (state, no error logged, a picture there) | about 1 min |
| `python tools/port.py check NAME...` | any scenarios of `tools/rt.py`, four at a time | 2-37 s each, plus one recording of the original |
| `python tools/port.py check NAME... --draws --sound` | also every frame's draw calls and every sound call (below) | about 1.2x `check` |
| `python tools/port.py draws NAME --frame N` | the draw calls of one frame of both exes as a text diff | 2-30 s |
| `python tools/port.py state NAME --frame N` | the game objects of one frame of both exes: the members that differ, by name (below) | 20 s, 1 min the first time |
| `python tools/rtobjects.py` | writes `tools/rtobjects.txt`, the compared members of every object class, again (after a class layout changes) | 40 s |
| `python tools/port.py frames NAME --at N,mN` | the back buffer of our exe at those frames with the D3D8 and the SDL backend (`LR2_GFX`), compared pixel by pixel ("Graphics") | 1-4 min |
| `python tools/port.py shots NAME --at S,S` | screenshots of both exes on the real display, at game times in seconds; counts differing pixels | 1-4 min |
| `python tools/port.py calls NAME --frame N` | which function calls differ first (see below) | 10-100 s |
| `python tools/port.py calls NAME --frame N --io` | function tests: which functions give other outputs for equal inputs (below) | 1-5 min |
| `python tools/port_fpgroup.py [--unit TEXT]` | float grouping and rounding of all functions against the original | 12 s |
| `python tools/port_argorder.py` | expressions whose operands have side effects (argument order) | 1 min |
| `python tools/port_trigsites.py` | every trig instruction of the original and what consumes its result unrounded | 20 s |
| `python tools/port_layout.py` | class sizes and member offsets, clang against VC6 | 73 s |
| `python tools/port_asan.py [NAME...] --keep-going` | what no comparison shows: the x64 build under clang's address and undefined behaviour sanitizers, every block of the game's heap apart, in replay scenarios, the start-up movies and a save and load; builds its own `build-port-asan/` | 3-20 s each, 1 min to build |
| `python tools/port_replay.py [NAME...]` | x64 against x86, the state of every frame ("64-bit and other systems"); `--sides x86,linux`: the native Linux build ([LINUX.md](LINUX.md)) | 10-20 s each |
| `python tools/rollback.py [NAME]` | the rollback experiment ([NETWORKING.md](NETWORKING.md) "Rollback"): snapshot, re-run, compare; builds its own `build-port-rollback/` | 10-30 s |

`check` runs our exe with scripted keys, a fixed-step clock and a null Direct3D (both exes still make a window: it goes on a
desktop of its own, so nothing shows; `LR2HOOK_HIDDEN_DESKTOP=0` shows it), writes the game state after every
frame and compares it with the original's, **bit for bit**. It stops at the first different frame, so a failure costs a few
seconds. The original's traces are cached in `build-ref/` of the main checkout and recorded again only when the harness
changes. Exit codes: 0 pass, 1 different or crashed, 2 could not check (also when the original never got to the game mode the
scenario is for). Crashes print our call stack, hangs stop after 30 s.

What the state covers: game mode, race state, the random generators, every racer's position, rotation, velocity and
progress, and **every object of the game's main list** (weapons, pickups, hazards, AI drivers, cars and wheels, timers,
triggers, managers, effects: 144 classes, about 150 000 dwords in a race; the columns `o.<class>` are a count and a hash,
`o.other` counts objects of no listed class). Numbers are compared bit for bit (-0 as 0), a pointer to another object as
that object's place in the list, any other pointer as null or not. On a mismatch, `port.py state NAME --frame N` names the
members. Not covered: memory no object holds (file statics, the C runtime, sound and renderer internals), arrays behind
pointers other than wheels and ghost cars, and the members listed with reasons in `tools/rtobjects.py` (`SKIP`).

**The heap is zeroed for this.** Many members are never written before they are read here, and hold stale pointers, so the
harness clears every block of the game's heap in both exes. `check --dirty-heap` leaves the heap as a player has it and
compares no objects; the gate's `--draws --sound` half runs that way, so an unwritten read that changes a picture or a
sound still shows. Cost: about 3 s on a `race` run (14 s against 12 s), a 5 MB trace.

### The harness and the platform layer

Our exe gets its window, events and clock from `platform/` (SDL3, linked statically; "The platform layer"). The original is tapped at its
Windows imports and time-stamp reads as before; in ours the harness replaces the layer's clock, timer and `WindowVisible`
functions (`p_*` in `TAPS`, `InstallPlatformClock` in `hook/hookmain.cpp`). SDL itself keeps the real clock.

- The original measures its clock's frequency for a quarter of a second; ours asks for it. The harness repeats the original's
  reads there, so both exes get the same (slightly wrong) frequency and start at the same time.
- The original's window is 640 x 480 *with* its frame, so it draws 630 x 447. Ours opens a 640 x 480 picture; the harness passes
  `/width 630 /height 447` (`OUR_ARGS`) to compare equal pictures. With other window frames that number changes: read
  "back buffer" in the original's `tap.log`.
- A function added to the layer that depends on time, focus or the user needs a tap too.
- Saves: the harness gives each run an empty documents directory (`LR2HOOK_DOCS`): `SHGetFolderPathA` in the original,
  `Platform::UserPath` in ours. A save fixture's `LR2.cfg` sets the original's window size; ours is given the same picture.
- Input: scripted and fixed-step runs replace `ReadKeyboard`, `ReadMouse`, `KeyHit` and `GamepadCount` with the script (no
  mouse, no controllers); the original gets the same through its DirectInput and `GetAsyncKeyState`, and enumerates no
  controllers. So the scenarios do not run the layer's own input code: `build-port/lr2platformtest.exe`
  (`port/platform_test.cpp`) does, with injected SDL events and a virtual gamepad.

## Full screen and 16-bit modes

Windows lists 16-bit display modes to a program on its first run only, or with its compatibility fix
`DWM8And16BitMitigation`; the retail exe usually has that registered, a new exe or a copy does not. The default mode is
640 x 480 x 16, so ours falls back to 32-bit (`cDisplay::Init`). To compare full screen on the real display
(`port.py shots resolution`), set `__COMPAT_LAYER=DWM8And16BitMitigation`, else the original quits at once. The headless
`resolution` scenario needs neither: it replays the recorded mode list.

## The platform layer

SDL3 does window, events, input, gamepads, timing, files and audio output, behind `platform/`.

- `Platform.h` is all the game may use: no SDL and no Windows types. `PlatformSDL.cpp` implements it; `PlatformWin32.h` is the
  Windows-only rest (window handle). Plain functions, one window, polled; add a function only when game code needs it.
  Everything that reads the clock goes through the layer, because the harness replaces those functions in our exe (below).
- Input: the keyboard is read by PC scan code, which is DirectInput's DIK number (saved bindings hold it). Every pad reads as
  DirectInput shows an Xbox controller. Force effects carry the numbers the original gave DirectInput; wheels get them through
  SDL's haptics, rumble pads a motor mix (`UpdateRumble`: our choice, no DirectInput rule exists).
- Files: `ResolvePath` takes either slash and any case; `UserPath` is where saves go (My Documents on Windows, where the
  original's are, else `SDL_GetPrefPath`); the two registry keys read as absent outside Windows. The layer allocates with SDL,
  never `new`: in the game `new` is the game's own heap, which is not thread-safe.
- Sound (`Sound.h`): the `IDirectSound8` interfaces the game already speaks, on our own mixer (`SoundSDL.cpp`) and an SDL3
  audio stream. Volume, pan, distance, direction and doppler follow what DirectSound did when measured
  (`port/sound_probe.cpp`); buffers go silent without the focus.
- SDL3 is pinned source (a development commit, for its WebGPU backend; hash in `tools/fetch_portable_toolchain.py`), built as a
  static library with only the parts in use (`SDL_OFF` in `tools/port.py`). Move the pin on purpose and run the gate.

## Graphics

The game makes every Direct3D call through `gfx::Device` (`gfx/Device.h`), a narrow interface under `cDisplay`. Two backends:
`gfx/DeviceD3D8.cpp` (the reference, Windows) and `gfx/DeviceSDL.cpp` (SDL's GPU API: Direct3D 12, Vulkan, Metal, WebGPU).
In Plus the second is the default (PLUS.md "The settings menu"), the first with `/stretch`; `LR2_GFX=sdl` or `d3d8` picks one on Windows; `LR2_GFX_DEBUG=1` and `LR2_GFX_LOG=FILE` help. Only `DeviceD3D8.cpp` and
`port/d3dx_port.cpp` include Direct3D headers; `gfx/D3D8Names.h` names the numbers, which keep Direct3D 8's values.

What the game asks of Direct3D 8 (measured on 2026-12-21 over the scenarios, on one machine's capabilities;
`tools/gfx_inventory.py`): seven vertex formats; triangle lists and strips and a line list; two texture-stage setups; eight
blend settings; stencil for shadows; no fog, no render targets, no read-back during play; A8R8G8B8, X8R8G8B8 and DXT3
textures (BC2; unpacked only where it is missing). A frame may skip the clear (a skybox covers it), so contents carry over.

The SDL backend records each frame, uploads once and replays it into an offscreen colour and depth target that is then shown.
Vertex lighting, texture stages, alpha test and the transformed (`XYZRHW`) vertices are done in one shader,
`gfx/shaders/screen.hlsl`; `tools/build_shaders.py` compiles it to DXIL, SPIR-V, MSL and WGSL, and the result is committed.
(For MSL the entry point is `main0`; the MSL has never been compiled.) The backend allocates from the C runtime, not the
game's heap.

Differences from Direct3D 8 (last compared on Windows, Direct3D 12, 40 scenarios, at most 0.21% of a frame): mostly single
edge pixels, probably because the drivers' fixed-function transforms round differently from our shader (not proven); cube maps
are filtered across face edges. Full screen is a borderless window with the picture scaled, not a mode change. No 16-bit
modes. The original's screen shot code writes rows without BMP padding, so a width that is not a multiple of 4 gives a broken
file; kept. A lost device or a failed submit makes a new GPU device and uploads the textures again (`Recover`).

## Movies

pl_mpeg (`third_party/pl_mpeg`, MIT) decodes; `platform/Movie.cpp` plays the sound through the mixer's one streamed
source; `Movie Renderer.cpp` draws. The clock is `Platform::Milliseconds`, so under the harness our movies take the same
frames in every run. The original's run on the wall clock, so a movie's own frames differ by construction and are not compared ("Pictures
and sound" below); what follows them is (`intro`). To decode every movie without a window:
`build-port/lr2platformtest.exe --movie "FILE|FILE|..."` (size, pictures, length, seconds with sound, peak).

## Pictures and sound

- `--draws` (null Direct3D): per presented frame, a hash of the clears and, at every draw, of the state, transforms, lights,
  textures and the exact bytes of the vertices read. Redundant or reordered state calls do not count, only what is in effect.
  Compressed textures count only as size, format and, for the top level, blank or not: our DXT compressor
  (`port/d3dx_port.cpp`) is not D3DX's.
  Not covered: render targets, `CopyRects` to the back buffer, anything a real driver does with the calls.
- Sound device: every headless run of both exes uses a stand-in DirectSound (`hook/nulldsound.cpp`: the original's at its
  import, ours in place of `Platform::SoundCreate`) whose play positions follow the fixed clock. With the real device some
  draws differed from run to run in both exes (bonus: the water's vertices; why is not known; seen before our mixer).
- Movies (`intro`): while one plays, the harness counts no frames, and a scripted run holds ESC down, which ends the
  skippable ones; the fake clock is set back afterwards. The movies' pictures are not compared.
- `--sound`: compares the stand-in's log. It has every create / play (with a hash of the samples) / stop / volume / pan /
  frequency / 3D position call. Not covered:
  movie sound (the original's is DirectShow's, ours does not go through DirectSound), the music stream's refills (its notifications never fire), what is heard.
- What is heard is our mixer's job, checked apart from the game: `lr2platformtest` (in the gate) renders it without a device
  and holds it to the gains, frequencies, positions and notifications measured from DirectSound. The comparison with
  DirectSound itself is by hand: `cmake --build build-port --target lr2soundprobe`, then `build-port/lr2soundprobe.exe`
  (plays quiet tones for two minutes on the default device, captures only its own output). 2026-12-21, stereo speakers: at
  most 0.011 of full scale (0.14 dB) and 0.03% in frequency apart over 137 cases. `lr2soundprobe --listen PID SECONDS [MS]`
  shows how loud the running game is (both exes mute without the focus). Resampling: flat to 8 kHz from 22050 Hz data, as
  DirectSound (9.5 kHz: 0.8 dB down). A sum beyond full scale is not clipped by the mixer: Windows' limiter holds it down,
  DirectSound's and ours alike. Not compared: the 3D rules on a device that is not
  stereo, rolloff and distance factors (the game sets neither; they answer `E_NOTIMPL`).
- For the platform layer: these compare the calls into Direct3D 8 and DirectSound. A layer that replaces those interfaces
  needs the same logs taken at its own boundary; the original's logs stay the reference.

Scenarios that continue a saved game (`race_*`, `boss*`, `bonus`, `*cheats`) need the local save fixture
`build-hook/rtsaves/continue1` of the shared checkout.
It is a save (`GameSave`, `LR2.cfg`): local only, never committed. To make one without a player's save: under the
harness with a documents directory of its own, start a new adventure, drive, and save from the pause menu. Then edit the
file (both checksums are `cSecondaryManager::CalculateCheckSum`): in the settings block every arcade world unlocked in
the order Sandy Bay, Dino, Mars, Arctic, Xalax; in the story block `m_StoryScript` 7, all race golden bricks, the three
car upgrades (without them Xalax stays shut), all worlds, tracks and bonus games open in that order, every world visited
with a car record (`m_Records[0..4]`). With other choices the boss scenarios' timed dialog keys miss.

### Results

The latest results of all scenarios: [STATUS.md](STATUS.md).

x87 build (`--x87`), 2026-12-21:

- Screenshots of menu, race and car builder look the same in both; 1, 73-108 and about 5500 pixels of 281610 differ (the
  builder: texture compression).

- race also with the real Direct3D (`--real-display`, 1200 frames).

Equal in what the scenarios run, not proven equal: see "Floating point".

### Sound quality HIGH is quieter (as in the original)

**Plus: only under `/stretch`.** Without it HIGH is about 5 dB under MEDIUM (PLUS.md "Sound quality HIGH"). `tools/audio_test.py` holds
the levels of what is heard, menu and race, on MEDIUM and HIGH; `--sound` compares only the calls.

SOUND -> QUALITY is LOW / MEDIUM (default) / HIGH: the drivers `cSoundMono`, `cSoundStereo` and `cSound3D`
(`PC Sound Engine.cpp`), switched at once. HIGH makes much of the game quieter, and that is the game's own doing:

- Its volume curve is 2.5 times as steep in dB (`Sound 3D.cpp` `VolumeToDb3D` against `Sound Device.h` `VolumeToDb`).
  With level = log10(10 v): MEDIUM 40 (level - 1) dB, HIGH 100 (level - 1) dB; v = 0.8: -3.9 and -9.7, v = 0.5: -12 and -30.
- Every HIGH sound is a DirectSound 3D buffer, also menu sounds, and DirectSound plays a source ahead 7.8 dB down.
  The menu move sound at the default SFX volume: -3.9 dB on MEDIUM, -17.5 dB on HIGH.

Measured 2026-12-21: `highsound --x87 --draws --sound` is equal to the original in every call (menu and race, about 1.5
million sound calls). 218 settings of sounds played in that log, through DirectSound and our mixer with test tones
(`lr2soundprobe --cases`): the louder side within 1.0 dB (0.25 dB above -50 dB of the tone). The far ear of a source
nearly straight to one side, 20 dB or more under the near ear, is up to 14 dB apart. Both compare on today's Windows;
what 1999 sound hardware did with the same calls is not known.

Both games captured end to end the same day (the same fixed-step race, paced to real time): menu sounds and the race
within 0.3 dB in most 10 s blocks on both settings. MEDIUM to HIGH, a menu sound drops 13.7 dB in the original and 13.6 in
ours. In one capture ours was 3 dB louder (-30 against -33 dB) for about 4 s at the start of a HIGH race, while 12 engine
loops (two samples, six cars) sound together. That is not a difference of ours: the six copies of a sample start in the same
frame, and the doppler shift while the cars drop in leaves them 10-20 samples (under 1 ms) apart until revving separates
them, so the loudness hangs on their phases. `lr2soundprobe --together` shows both mixers adding copies in phase when they
start together and apart when some ms part them. The same logged calls replayed with noise for samples, 9 runs:
DirectSound -57.6 to -53.2 dB (typically -55.2), ours -54.8 every run.

## Floating point

The default build is strict SSE2: `-msse2 -mfpmath=sse -ffp-contract=off`, no fast-math, no `long double`, and the
transcendentals from CORE-MATH (`third_party/core-math`), so every platform computes the same. `-DLR2_X87=ON` (`--x87`) keeps
the original's x87, the reference for porting bugs.

- What an x87 transcendental returns keeps its extra bits until the first operation rounds it. `port_compat.h` imitates that:
  `sinf` etc. give an `ExtFloat`, a correctly rounded double that rounds after one operation (binary64 functions for that
  reason; a float `sinf` would round twice). `float s = sinf(a)` rounds at once; where the original kept the value, the x87
  build may still do so, the SSE2 one does not.
- `(float) largeInt * c` rounds twice on SSE and once on x87. Above 2^24 write `(float) ((double) i * c)` (the clock in
  seconds: one ulp there made the loading screen present one frame less).

Two traps that made SSE2 draws differ, both because the game runs with the x87 at 24 bits, SSE2 build too:

- clang converts an unsigned 64-bit integer to double with `fildll` + `fadds` on i386, and `fadds` rounds to a float.
  CORE-MATH's rarely taken accurate paths so returned float-precision doubles. Cast to `int64_t` first where it fits; look
  for `fildll` followed by `fadd` in the exe after adding third-party double code.
- `powf` is not like the trig functions: the original's ends in an addition at 24 bits, so its result is a float, and the
  exponent's fraction is rounded on the way (`port_powf` in `port_compat.h`).

## Finding a difference

1. `port.py check NAME` gives the first different frame N.
2. `port.py calls NAME --frame N --only "Physics,maths,Objects,Game Objects"` records the calls (arguments and what they point
   to) of the annotated functions in both exes and lists the first ones whose floats differ in the last digits. The cause is in
   the code that ran just before the first listed call. It is a hint, not proof: nearly equal bodies can be paired the wrong
   way round, and memory past the end of a small object can show up. If the first frame of the range already differs, raise
   `--back`; keep `--only` small (Collision and Terrain are slow).
   For draws that differ only in the last bits, `port.py draws NAME --frame N --exact` prints transforms and vertices as hex and,
   after each draw line, the return addresses on the stack (`@4c7580`: a car shadow).
If no function test fails but draws differ, or recording calls makes the difference go away or move, suspect an
uninitialised local: build with `-ftrivial-auto-var-init=zero` (`FP_FLAGS` in `port/CMakeLists.txt`); if that fixes it,
give the flag to half of the source files at a time (`set_source_files_properties`) until one is left.

3. Compare the function with the original's disassembly, fix it, `// PORT: reason`, `port.py gate`, then the scenario again.

### Function tests (`--io`)

`calls NAME --frame N --io --back B --samples S` records each call's **return** as well as its entry, in both exes, on S frames
(at most 64) spread over the B frames before N. A paired call whose float inputs are equal bit for bit and whose result (ST0,
or what it wrote to `this` and its pointer arguments) is not has failed: the difference is in that function or in an
unannotated callee. There is no offline replay: both exes compute the same inputs themselves until they drift, so the
recording is the test. No captured data is kept.

Limits: it sees the first 1 KB of `this` (up to the class's size) and 64 bytes behind each pointer argument, not globals or
what those objects point to. A function whose other inputs differ shows up as a false failure (`cDisplay::GetProjectedSize`:
the projection matrix lies beyond 1 KB), and one that differs once, in a frame not sampled, is missed. When no test fails near
the drift, follow the bad value back with the plain mode (`--only "Rigid Physics.h"` shows when a moving object first
differs), then use `--io --samples 60 --back 60` there, or `--show FIRST-LAST` to see one call's inputs.

## What makes clang's x87 floats differ

The game runs the x87 at 24-bit precision (control word 0x7f on the main thread, read in both exes at every traced call, in races
and while loading), so every operation rounds to a float and the order of operations matters.
Exactness is reachable; do not add tolerances.

- **Grouping.** VC6 regroups an unparenthesised `a + b + c`; clang keeps the source's order. Write the original's grouping with
  parentheses. `Vector::Dot` is `(z + y) + x`; `DotXYZ` is `(x + y) + z`; `DotXZY` is `(x + z) + y`.
- **Trig results.** Where the original stored an `fsin` / `fcos` result as a float before using it, write `F32(sinf(a))`.
  Without `F32` the value keeps 64 bits, which is right where the original used it at once.
- **Trig results used unrounded.** The reverse: the original keeps an `fsin` result in a register and multiplies by it
  (`fmul st(1)`, or `fst [x]` followed by `fmul [x]`: unrounded times rounded). `float s = sinf(a)` loses that; declare
  `ExtFloat s`. A compound assignment (`v.x *= s`) and a `float` parameter (`vector *= s`, `(float) sin(a) * k`) round
  first too: write `v.x = v.x * s`. All 11 drifts of the first SSE2 build were this (and one more place that only moved draws).
- **Division by a literal.** VC6 compiles `x / 60.0f` as `x * (1.0f / 60.0f)`. Division by a variable (also a `const float`)
  stays a division. All literal divisors in `src/` that are not powers of two were checked (son432); write new ones as products.
- **Argument evaluation order.** VC6 evaluates arguments right to left: in `Vector(rand(), rand(), rand())` the first draw is z.
  Draw into locals in the original's order, read from its disassembly: with inline helpers it is often not right to left
  (hot fragments draw y, x, z; the snow gust x, z). The random generators' state matches either way, so only the objects show it.
- **`powf`** follows VC6's CRT (`port/include/port_compat.h`).
- On SSE, ARM and WebAssembly plain float arithmetic rounds like this too, except trig and `powf`, which need care there,
  and products below 1.2e-38 inside a longer expression: x87 registers keep them exact to 24 bits, SSE rounds them to a
  denormal. Only `Matrix::GetMatMul` imitates that (`TinySum`), the one place where it showed.

Static initialisers: they run in link order as in the original (`port/static_order.cpp` undoes MinGW's reverse order), and
VC6 ran them at 53-bit precision, so a float expression there rounds once (`Car Builder Overlays.cpp`).

Other traps met so far: a reference named in `__asm` (clang reads the object, not its address); calls on stand-in classes bound
at compile time (call through a pointer); VC6 for-scope; a function-local static whose constructor asks for it again (clang
recurses, see `cApplication::GetApp`); vtables have one more destructor slot than VC6's; functions the harness replaces must
not be inlined.

## Syncing from the preservation repository

One way only: preservation (remote `upstream`) into portable. Never push to `upstream`.

```
git remote add upstream https://github.com/racersdecomp/racers2.git    # once
git fetch upstream
git merge --no-ff upstream/main        # a real merge commit, so the next sync starts from it; never rebase it
```

- Conflicts: take upstream's names and keep the `// PORT:` change. The count of `PORT:` lines must not drop.
- Stays removed: the VC6 build (CMake files, `cmake/lr2_flags` / `lr2_libs`, `reccmp-project.yml`, `tools/build.py`), link-order
  pragmas (`LIB-PULL-PAD` `#pragma comment`), DirectShow. `STAND-IN` functions and `UNIT-COUNT-PAD` declarations stay.
- A merge without conflicts can still change behaviour: upstream may rewrite an expression (a new inline helper) that VC6
  compiles the same but clang does not. So: build both, `port.py gate`, then every scenario but `boot`, state on both builds
  and `--draws --sound` on x87. First sync (2026-12-21): `GetAxis` in the steering product regrouped a float
  multiplication and drifted race at frame 1212.
- A new `D3D*` name from upstream does not compile until `gfx/D3D8Names.h` has it (value from `d3d8types.h` /
  `d3d8caps.h`); upstream's `#include <d3d8.h>` stays removed.
- `CONTRIBUTING.md`: keep ours.
- Renames: look in `tools/rename_applied.tsv`'s new lines and grep `hook/`, `platform/`, `gfx/` and `tools/port*.py` for old names.

## 64-bit and other systems

The x86_64 Windows build and the native Linux build ([LINUX.md](LINUX.md)) exist; 32-bit stays the default.

    python tools/port.py --x64 build          # build-port-x64/, SDL GPU backend only
    python tools/port.py build                # the x86 build it is compared with
    python tools/port_replay.py menu race     # both run the same replay; the game state of every frame, bit for bit

**Run a 64-bit exe only under a memory limit.** An early one reached 34 GB and took the machine down (pointer arrays cleared
by `* 4` made a render list into a cycle). `port_replay.py` limits both exes and sets a timeout; for anything else use
`python tools/memcap.py --timeout 300 -- <full path of the exe>`.

The harness reads the original's addresses, so it cannot drive a 64-bit exe. `platform/Replay.h` is the check: `LR2_REPLAY`
fixes the clock and keys, skips movies and writes each frame's state (`port/replay_state.cpp`). It does not compare the other
game objects, pictures between the sampled frames, or what is heard.

Rules when changing code:

- `long` is 8 bytes on 64-bit Linux and macOS: use `LONG` / `DWORD` / `gfx::Long` for Windows' 32 bits.
- `wchar_t` is 16 bits (`-fshort-wchar`) outside Windows; do not pass the game's text to the C library.
- Pointers go in pointer-sized types; arrays of them are sized by `sizeof`. Sizes or offsets written as numbers fail only
  when the code runs. The structs that read a class by hand-written views (`Anim Master.h`, `Weapon Oilslick.h`,
  `Script Trigger.h`) are padded to the x86_64 layout by number: a field added behind one moves it silently (only
  `Anim Master.cpp` checks).
- Structs read from files that hold pointers are read field by field or converted (`Model File.h`, `Terrain File.h`,
  `ConvertHullBlock`). `port_64bit.py` lists the records whose layout changes, `port_windows.py` the Windows names left.
- The game calls the C library's `rand` and expects Microsoft's sequence; web and Linux replace it.
- What macOS would take: a Mac or Apple's headers and ARM64; the calls, types and 16-bit characters are solved by the Linux
  build's headers (`port/web/include`, `port/linux/linux_compat.cpp`).

## The PORT: list

Every changed line of game code has a `// PORT:` comment (`grep -rn "PORT:" src third_party`). Most are arithmetic: "grouped as the
original", "times the reciprocal", "rounded / not rounded, as in the original". The others:

| Where | Change |
| --- | --- |
| `Engine/Core/Asm Memory.h` | copy / fill macros use memcpy / memset |
| Inline asm outside `Engine/Direct3D` | C++: memcpy / memset, `lrintf`, plain float sums, `__builtin_debugtrap`; the x87 control word is GNU asm |
| `Render/Model File.h`, `Terrain/Terrain File.h` | structs with pointers read from files field by field ("64-bit and other systems") |
| `scFile Read.cpp` (`ConvertHullBlock`) | collision blocks converted from the file's 32-bit layout |
| Pointers kept in `int` | pointer-sized types (`intptr_t`), pointer arrays by `sizeof` |
| `Core/Text Case.h` and its users | own stricmp / strupr / strlwr; `GlobalAlloc` is `malloc` / `calloc` |
| `Engine/Core/maths.h` | `DotXYZ`, `DotXZY` |
| `Engine/Collision/Hull Model.h`, `scShell.h` | a union member with a constructor; a doubled anonymous struct |
| `D3D Buffers.h`, `D3D Renderer Setup.h` | pure functions of classes that are used in arrays got empty bodies |
| `D3D Rendering.cpp` | a reference used in `__asm` |
| `D3D Textures.cpp` | D3DX8 calls replaced by `port/d3dx_port.cpp` (no `d3dx8.lib`); const |
| `D3D Renderer Setup.h`, `D3D Buffers.h` | our own `gfx/D3D8Names.h` instead of `d3d8.h`; the Direct3D and device pointers are opaque |
| `Screen Shot.cpp`, `Lighting.h` | on `gfx::Device`; `gfx::Light` |
| `Pause.h`, `Pause.cpp` | const parameter |
| `CD Music.cpp`, `Sound Streaming.cpp` | mingw's `IDirectSound8` is another type |
| `PC Sound Engine.cpp` | redeclaration outside the class removed |
| `Wheel.h` | placement new comes from `<new>` |
| `Network menu.cpp`, `hud.cpp` | `wchar_t` casts |
| `cReverbArea.cpp` | for-scope |
| `Load World.cpp` | `GetApp()`: its static is marked built before the constructor runs, as in VC6 |
| `Memory.cpp` | `GetMemorySys()` builds the application first: its constructor can ask for the heap again |
| `Game Code/Movies/` | DirectShow replaced by pl_mpeg (`platform/Movie.h`) and a renderer on `gfx::Device` |
| `Script Trigger.cpp` | call through a pointer |
| `File Support.cpp`, `Commentary Player.cpp`, `Wav Stream.cpp`, `Game Control.cpp`, `Secondaries.cpp` and others | files, directories, drive type and registry through the platform layer |
| `PC Inputs.cpp`, `Keyboard / Mouse / Joystick Device.cpp`, `Multimedia Timer.cpp` | input and the poll lock on the platform layer; DIEFFECT builders fill `Platform::sForce` |
| `WinMain.cpp`, `Window Setup.cpp`, `Timing.cpp`, `Multimedia Timer.cpp` | on the platform layer; the editor's window, the window class and the clock and processor measurements are gone |
| `D3D Rendering.cpp` | draws while the window is visible, not only with the focus |
| `Load World.h`, `Network Control.cpp` | typed characters for the chat instead of the window message hook |
| `port/static_order.cpp` | static constructors run in link order, not reversed |
| `xiph/ogg/os_types.h` | integer types for mingw |

The VC6-only fallbacks (assembly copy macros, link-order pragmas, the `F32` no-op) are gone. One-off check before that
(2026-12-21): the same sources built with the preservation VC6 toolchain still compile and link; reccmp scores 4545 functions
at 100% against 4668 at the fork point (127 lost, 4 gained; accuracy 98.83% against 99.01%), the loss being the `// PORT:` edits.
