# The game in a browser

A first build. Chrome and Edge on Windows 11 play the intro movies, the menus, a whole arcade race (Sandy Bay) to its
results, and the start of the adventure; a game saves and loads across a reload. 32-bit wasm, SDL3 GPU on WebGPU, JSPI where the browser has it, else Asyncify.

    python -I tools/fetch_portable_toolchain.py --web    Emscripten and Node, pinned by hash
    python tools/web.py build                            SDL3 once, then build-web/
    python tools/web.py serve                            http://127.0.0.1:8420/ (this machine only)
    node tools/web_browser.mjs STEPS...                  drive Chrome or Edge (the file's first lines)
    python tools/web_replay.py fullrace_end --shot 2000  the same scripted run natively and in the browser, compared

`web.py` runs Emscripten with the system's Python. The first build also fetches emdawnwebgpu, which Emscripten pins
by SHA-512 itself.

## On Linux

No root; needs python3, cmake and ninja (the system's). The same four commands, with `python3`. `--web` also fetches a
pinned Chrome for Testing, which `web_browser.mjs` and `web_replay.py` use headless (`LR2_BROWSER`: another one). It
draws on the processor (SwiftShader, its own software Vulkan), so no graphics card is needed and none is tried.

```
python3 -I tools/fetch_portable_toolchain.py --linux --web
python3 tools/port.py setup --game "/a/COPY/of/the/game/LEGO Racers 2.exe"   # names the game's folder
python3 tools/web.py build
python3 tools/linux.py build                      # the native side of the comparison: no Wine needed
python3 tools/web_replay.py fullrace_end --shot 2000,5000
```

`web_replay.py` compares with the native Linux build ([LINUX.md](LINUX.md)), drawing with the same SwiftShader driver, so
pictures are equal pixel for pixel. `--native x86` compares with the Windows build under Wine instead ([PORTING.md](PORTING.md)
"Linux"): state and sound are the same, but two software rasterisers differ in several hundred edge pixels of a race
picture, more than the tool allows. By default only the dumped frames are drawn (a full race: under half a minute);
`--present` draws every frame, at about 15 a second.

## The game's files

The player brings their own; nothing of the game is in the page or in git. The dev server gives the page the files of
the installed game that `toolchain/local.json` names (about 430 MB, all read into memory before the game starts,
because its static constructors already read them). Without the server, or with `?pick`, the page asks for the
installed game's folder (folder picker, or drag and drop). Saves go to IndexedDB.

**Movies on demand.** A page need not have the movies at the start: with an empty file in the place of each, the game calls
`Module.bringMovie(path)`, if the page defines it, and waits for its promise before it opens that movie. A file that is still
empty then is a movie that is skipped. `shell.html` does not use it; the public site does.

**Touch.** The page draws the controls, not the game. If it defines `Module.touch(set)`, the game calls it each time it reads its
devices. `set` says what the game needs now: 0 nothing (a world loads), 1 a menu, 2 a race, 3 the adventure's world, 4 the car
builder, 5 letters (Plus). The answer is what is held: bits 0 to 9 the race's buttons (go, handbrake, reverse, weapon, boost, talk,
look behind, next target, previous target, pause), 10 to 16 the menus' (confirm, back, brick before, brick after, turn it left,
right, pause), 17 to 20 left, right, up, down, 21 to 28 the wheel as a signed byte (-127 to 127). It goes into the first
player's control data like a pad's (`port/touch.cpp`), so recordings and races over a network hold it. A finger on the
picture itself is the menus' mouse, which the original has and never switches on. `shell.html` has no controls; the public site has.

Query parameters: `?asyncify`, `?perf` ("Measuring"), `?pick`, `?nomovies`, `?args=/width,640` (command line), `?env=NAME=value`.

## How far it gets

| Step | State |
|---|---|
| compile and link | both programs (`lr2.wasm` 4.0 MB Asyncify, `lr2-jspi.wasm` 2.8 MB JSPI) |
| movies | the intro movies play, then the menu and the attract demo |
| menus | main menu, name entry, character builder, car builder |
| race | arcade, Sandy Bay: a whole race by the replay's autosteer to the results screen |
| adventure | new game, both builders, driving in the Sandy Bay world |
| saves | SAVE GAME in the adventure, reload, CONTINUE GAME puts the car back in the world (JSPI, Chrome) |

Seen in screenshots: Chrome (JSPI and Asyncify) and Edge (JSPI), headless.

## Against the native build

`tools/web_replay.py` (headless Chrome, 2026-12-22), the native side the 32-bit build on the SDL backend:

| Run | Game and sound state | Pictures (630x447) |
|---|---|---|
| `fullrace_end`, 6000 frames | equal bit for bit, every frame | 6 frames: at most 3 pixels differ, none by more than 8 of 255 |
| `adventure`, 7440 frames | equal bit for bit, every frame | 4 frames: at most 1 pixel differs |

All 38 scenarios that apply to a browser (the save fixture's too), 2 pictures each: state, random streams and sound
equal in every frame; pictures within the tool's limit, except `graphics`' own screen (below).

On Linux (2026-12-22, headless Chrome 159 with SwiftShader, the native Linux build drawing with the same driver): all 38
scenarios that apply to a browser, 139,290 frames: state, random streams and sound equal in every frame, 179 pictures equal
pixel for pixel.

## Sound

The page's thread runs the game and the mixer. `web_sound.js` keeps a queue of mixed sound, which an AudioWorklet plays: 60 ms, more (to
200 ms) after gaps, less again when it is never half empty. Only a page that is busy for longer than the queue is heard, as a short silence
that fades. Loading a level may be that long. The music's file is read as its buffer plays, from the mixer.

## Measuring

`?perf` in the page's address (the public site's too, before the version is chosen) shows, in the corner and every five seconds in the
console: pictures a second, the time between two, the page's own work, waits for the graphics card, gaps in the sound, the time from a key to
the picture that was made with it. `copy(lr2Perf.report())` in the console copies all of it, with the times when the page was held up over 50 ms.

What tells hitches apart: "card's answer after" (from handing a picture over until the browser says it is drawn), "pipelines" (made before
the first picture and later, and how long until the browser had them ready), and "later than 50 ms because of": the largest part of each late picture, the page
itself, the wait for the refresh, for the card, or a timer; "new pipelines" if it waited just after some were made. The report lists the last 25.

**Firefox** (162) looks for finished work only when it is handed more, or ten times a second: a picture that took the card longer than a refresh
was followed by a gap of up to 100 ms. `web_card.js` hands over nothing every 2 ms while an answer is owed (less
often the longer none comes), in Firefox only. Measured on Linux with SwiftShader and made-up loads, before and after: a picture of 25 ms
20 to 37 a second, then 56 to 59, longest gap 103 ms, then 35; of 60 ms 17 to 18, then 38 to 39. Not measured on a real card, nor how long
its pipelines take there.

**Pipelines** are all made with the first picture (`MakePipelines` in `gfx/DeviceSDL.cpp`): 29, all that the 44 scenarios use.
If `?perf` counts some later, they are missing in that list.

Software drawing (headless Chrome here) says nothing about a real card's frame rate. Its counts and the page's own work do carry over.
2026-12-23, Sandy Bay race at 320 x 240, 8 s each, before and after the sound queue and the new order of a frame:

| | before | after |
|---|---|---|
| a page held up 150 ms, 12 times | old sound repeated 12 times, 725 ms | 2 gaps, 11 ms |
| music read while the page is held up (22.1 KB/s is right) | 17.7 KB/s: behind for good | 22.4 KB/s |
| from reading the keys to handing the picture over | 61 ms (a whole frame) | 4.5 ms |
| timers waited for, a frame | 20 | 2.5 |
| writes of uniform buffers, a frame | 506 | 5 |
| mixing, Plus | 55 ms a second | 35 ms |

## Frame rate

One frame per screen refresh (`gfx::WaitForScreen`, after the present): 100 fps on this machine's 100 Hz screen (GeForce RTX 40
series) during the race, in Chrome (JSPI and Asyncify) and Edge, with 3 to 5 ms of main-thread time a frame. Measured
with the replay running (`web_browser.mjs` `fps:SECONDS`). No slower machine has been tried.

## Open

- **Not tried**: what the 40 scenarios do not reach, the folder picker and drag and drop, gamepads, a visible (not
  headless) window.
- **Not checked**: sound and music by ear (the mixer's state equals the native one's; nobody has listened), the
  movies' sound. No gaps were counted in either.
- No network play: `web_network.cpp` stands in for the DirectPlay units.
- For a public page: the 430 MB load should become files read on demand and cached, and the main loop should return
  to the browser each frame instead of relying on JSPI / Asyncify.

## Differences from the native build

- No CD check: `cSecondaryManager::DoCDCheck` answers yes, a page has no drive to look at.
- Always windowed (the canvas), and no `/options` dialog. Full screen is the browser's: F11, or the page's own `requestFullscreen`; the
  game leaves both alone.
- The music's refill runs with the mixer (`web_sound.cpp`), not from a thread. From the frame it lost refills: an event set twice
  between two frames counts once.
- Indexed triangle strips are drawn as lists (below).
- GAME OPTIONS > GRAPHICS has no SCREEN RESOLUTION slider (three rows, the native build has four). The game shows it
  only with more than one display mode, and SDL's browser driver lists one. `web_replay.py` refuses `resolution` and
  `resolutionw` for that: their keys would move through another menu. In `graphics` the state is equal and a picture of
  that screen differs by the missing row.
- WebGPU has no wireframe fill: the game's wireframe overlays (the car builder's ghost brick) are drawn as line lists,
  with the back faces left out on the CPU.
- The C library's `rand` / `srand` are replaced by Microsoft's generator (`web_compat.cpp`): the game times its
  intermittent sounds with it.

## Traps

- emdawnwebgpu (the WebGPU C++ library) allocates through the game's global `operator new`. A movie switches the game's
  new to `malloc` (`m_UseCrt`), so the library's blocks were freed into the other heap: "memory access out of bounds"
  releasing a texture. On wasm `FreeMemory` now gives a block back to the heap its address is in.
- The same library's blocks then stayed in the game's heap (25 MB) between the game's own. Every world left some, the largest free piece
  shrank from 22 MB to under 4, and the fifth return from the adventure to the main menu found no 4 MB for a font: `cFont::Load` wrote through
  null, which is memory like any other in wasm, over the program's variables. The game's `new` has a name of its own now (`web_compat.h`), so
  libraries get `malloc`'s; and what finds no place in the game's heap comes from `malloc` too, with a line on the console (`FromCrt` in `Memory.cpp`).
  `web_replay.py requit` goes in and out seven times and fails on that line.
- clang turns a loop that measures 16-bit text into a call of `wcslen`, and Emscripten's counts 4-byte characters.
  `-fno-builtin-wcslen`. It crashed New Game's name entry.
- The game's heap must stay the game's: sending its allocations to `malloc` made the menu crash (its overruns then hit
  other people's blocks).

## SDL in the browser (pinned commit)

Fixed in a copy of its source at build time (`SDL_FIXES` in `tools/web.py`):

- the depth test was off unless depth writes were on as well (the sea was drawn over the cars);
- a negative depth bias was cast to unsigned (found by reading, not seen);
- making a window that is not full screen ended the full screen of any element of the page;
- F11 was taken from the browser (`preventDefault`), as every key is;
- closing the sound device left its callback in place: one more call, on freed memory, once the game had opened the device again. On a busy
  computer about every third start crashed ("function signature mismatch", "table index is out of bounds"). The game no longer uses SDL's
  sound driver here ("Sound");
- with two frames under way it asked for the next one with timers, 4 ms and more apart and away from the screen's refresh: at the next refresh;
- each setting of a draw's uniforms was a write of its own, some hundreds a frame: one for each buffer.

Worked around in `gfx/DeviceSDL.cpp`:

- strip pipelines take 32-bit indices only, the game's are 16-bit: every indexed strip was rejected;
- binding a pipeline forgets the bound textures.

Seen by reading, not hit: a 1 MiB uniform buffer per command buffer and stage (about 2000 pushes of this game's
vertex uniforms; SDL logs "Cannot push vertex uniform data" when it is full), and a bind group cache keyed by the
textures alone, not the layout.
