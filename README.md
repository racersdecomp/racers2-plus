# LEGO Racers 2 Plus

LEGO Racers 2 (Attention To Detail, 2001) on today's computers, with additions: wide screens and high frame rates, controllers
with their own button hints, online races for up to eight, more vehicles, a tour, save slots and more. It runs on Windows, on
Linux and the Steam Deck, and in a browser ([goldenbrick.racing](https://goldenbrick.racing)). An unofficial fan project.

**No game files are in here.** You need your own copy of the game (PC, 2001).

It is built on [racers2-portable](https://github.com/racersdecomp/racers2-portable), the same game without additions, which comes from
[racers2](https://github.com/racersdecomp/racers2), a decompilation that reproduces the original program byte for byte.

## Build and play

On Linux, with git, Python 3, CMake and Ninja:

```
python3 -I tools/fetch_portable_toolchain.py --linux --online   # once: compiler, SDL3 and the libraries for online play, pinned and checked
python3 tools/linux.py package                                  # build-linux/lr2-plus-linux/ and a .tar.gz of it
build-linux/lr2-plus-linux/lr2.sh                               # the first start asks for your copy of the game
```

| | |
|---|---|
| Linux, Steam Deck; the launcher | [LINUX.md](LINUX.md) |
| The Windows package | [WINDOWS.md](WINDOWS.md) |
| Windows, on Windows or from Linux; how it is checked; design | [PORTING.md](PORTING.md) |
| In a browser | [WEB.md](WEB.md); the public site is [a repository of its own](https://github.com/racersdecomp/goldenbrick.racing) |
| What Plus adds, and what was decided about it | [PLUS.md](PLUS.md) |
| Online play | [NETWORKING.md](NETWORKING.md), the room service: [rooms/README.md](rooms/README.md) |
| Keyboard and controllers | [INPUT.md](INPUT.md) |
| Differences from the original game | [FIXES.md](FIXES.md) |
| What is open or was never tried | [STATUS.md](STATUS.md) |
| Changing it | [CONTRIBUTING.md](CONTRIBUTING.md) |

## Source layout

- `src/Game Code/`, `src/Engine/`: the game and its engine, by area. File and folder names are the original's where they are known.
  What Plus adds to the game is in files named `Plus ...` and in lines marked `PLUS:`.
- `platform/`: window, input, files, sound and movies on SDL3. `gfx/`: graphics (SDL's GPU interface, or Direct3D 8).
- `port/`: the build, online play, the launcher, and what differs by system. `rooms/`: the room service.
- `tools/`: build and check scripts ([tools/README.md](tools/README.md)). `hook/`: the harness that runs a build and the original side by side.
- `third_party/`: bundled libraries under their own licenses.

Functions carry their address in the original (`// FUNCTION: LEGORACERS2 0xADDR`), globals too. `// PORT:` marks what differs from the
decompilation, with the reason. `STAND-IN`, `match-only`, `*-PAD`, `UNSURE-*`, `HELPER-FIT` and the like come from the decompilation and
say that a name or a form is a guess, or exists only to reproduce the original's bytes; racers2's README explains each. Tools and files that a comment names
and that are not here (`tools/header_pads.tsv`, `tools/foldsyms.py` ...) are racers2's.

## License

LGPL-3.0-or-later (GNU Lesser General Public License v3.0 or any later version; [`LICENSE`](LICENSE), with the GPL-3.0 text it builds on in
[`COPYING`](COPYING)) applies to this project's own code and tools. `third_party/` keeps its own licenses (see the files there). The game,
its assets and its original code belong to their owners and are not included; you need your own copy of the game.
