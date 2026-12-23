# The game in a browser

The public site (Classic and Plus, download, offline play, Cloudflare) is in [site/](site/README.md). This is about the build itself.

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

Both sides get the same switches (`/stretch`: 12 voices, a 4:3 picture); `--plus` compares without `/stretch`, as Plus is played.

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

Query parameters: `?asyncify`, `?pick`, `?nomovies`, `?args=/width,640` (command line), `?env=NAME=value`.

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

## Frame rate

One frame per screen refresh (`WaitForAnimationFrame`): 100 fps on this machine's 100 Hz screen (GeForce RTX 40
series) during the race, in Chrome (JSPI and Asyncify) and Edge, with 3 to 5 ms of main-thread time a frame. Measured
with the replay running (`web_browser.mjs` `fps:SECONDS`). No slower machine has been tried.

## Open

- **Not tried**: what the 40 scenarios do not reach, the folder picker and drag and drop, gamepads, a visible (not
  headless) window.
- **Not checked**: sound and music by ear (the mixer's state equals the native one's; nobody has listened), the
  movies' sound.
- Network play is by room code only ([NETWORKING.md](NETWORKING.md) "Playing by room code"); `web_network.cpp` stands in for the
  DirectPlay units. Tried in headless Chrome only.
- The main loop should return to the browser each frame instead of relying on JSPI / Asyncify.

## Differences from the native build

- No CD check: `cSecondaryManager::DoCDCheck` answers yes, a page has no drive to look at.
- Always windowed (the canvas), and no `/options` dialog. Full screen is the browser's: F11, or the page's own `requestFullscreen`; the
  game leaves both alone.
- The music's refill runs from the frame's event pump, not from a thread.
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
  computer about every third start crashed ("function signature mismatch", "table index is out of bounds").

Worked around in `gfx/DeviceSDL.cpp`:

- strip pipelines take 32-bit indices only, the game's are 16-bit: every indexed strip was rejected;
- binding a pipeline forgets the bound textures.

Seen by reading, not hit: a 1 MiB uniform buffer per command buffer and stage (about 2000 pushes of this game's
vertex uniforms; SDL logs "Cannot push vertex uniform data" when it is full), and a bind group cache keyed by the
textures alone, not the layout.
