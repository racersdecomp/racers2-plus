# The game in a browser

A first build. Chrome and Edge on Windows 11 go from the start of the page through the menus into an arcade race
(Sandy Bay), and the car drives. 32-bit wasm, SDL3 GPU on WebGPU, JSPI where the browser has it, else Asyncify.

    python -I tools/fetch_portable_toolchain.py --web    Emscripten and Node, pinned by hash
    python tools/web.py build                            SDL3 once, then build-web/
    python tools/web.py serve                            http://127.0.0.1:8420/ (this machine only)
    node tools/web_browser.mjs STEPS...                  drive an installed Chrome or Edge (the file's first lines)

`web.py` runs Emscripten with the system's Python. The first build also fetches emdawnwebgpu, which Emscripten pins
by SHA-512 itself.

## The game's files

The player brings their own; nothing of the game is in the page or in git. The dev server gives the page the files of
the installed game that `toolchain/local.json` names (about 430 MB, all read into memory before the game starts,
because its static constructors already read them). Without the server, or with `?pick`, the page asks for the
installed game's folder (folder picker, or drag and drop). Saves go to IndexedDB.

Query parameters: `?asyncify`, `?pick`, `?movies`, `?args=/width,640` (command line), `?env=NAME=value`.

## How far it gets

| Step | State |
|---|---|
| compile and link | both programs (`lr2.wasm` 4.0 MB Asyncify, `lr2-jspi.wasm` 2.8 MB JSPI) |
| menus | main menu, name entry, character builder, car builder |
| race | arcade, Sandy Bay: loads, renders, the car drives, the HUD runs |

Seen in screenshots: Chrome (JSPI and Asyncify) and Edge (JSPI), headless.

## Open

- **The movies crash the page**, so their files are left out and the game skips them. With `?movies`: "memory access
  out of bounds" in `SDL_free` <- `WEBGPU_INTERNAL_ReleaseTexture` <- `HandlePendingDestroys`, at a Present inside
  `cGmMoviePlayer::PlayVideo`. An AddressSanitizer build did not reach it: it stops earlier at the game's own
  over-reads (`cBodypartManager` and `cSecondaryManager::InitialiseObject`, harmless in a plain build).
- **Not tried**: a whole race to the results screen, the other worlds, the adventure world, split screen, battle and
  bonus games, saving and loading, the folder picker and drag and drop, gamepads, a visible (not headless) window.
- **Not checked**: sound and music (nobody has listened), frame rate, the picture against the native build's (no
  pixel comparison), determinism (the replay check does not run on wasm).
- No network play: `web_network.cpp` stands in for the DirectPlay units.
- For a public page: the 430 MB load should become files read on demand and cached, and the main loop should return
  to the browser each frame instead of relying on JSPI / Asyncify.

## Differences from the native build

- No CD check: `cSecondaryManager::DoCDCheck` answers yes, a page has no drive to look at.
- Always windowed (the canvas), and no `/options` dialog.
- The music's refill runs from the frame's event pump, not from a thread.
- Indexed triangle strips are drawn as lists (below).

## Traps

- clang turns a loop that measures 16-bit text into a call of `wcslen`, and Emscripten's counts 4-byte characters.
  `-fno-builtin-wcslen`. It crashed New Game's name entry.
- The game's heap must stay the game's: sending its allocations to `malloc` made the menu crash (its overruns then hit
  other people's blocks).

## SDL's WebGPU backend (pinned commit)

Fixed in a copy of its source at build time (`SDL_FIXES` in `tools/web.py`):

- the depth test was off unless depth writes were on as well (the sea was drawn over the cars);
- a negative depth bias was cast to unsigned (found by reading, not seen).

Worked around in `gfx/DeviceSDL.cpp`:

- strip pipelines take 32-bit indices only, the game's are 16-bit: every indexed strip was rejected;
- binding a pipeline forgets the bound textures.

Seen by reading, not hit: a 1 MiB uniform buffer per command buffer and stage (about 2000 pushes of this game's
vertex uniforms; SDL logs "Cannot push vertex uniform data" when it is full), and a bind group cache keyed by the
textures alone, not the layout.
