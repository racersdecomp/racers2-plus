# LEGO Racers 2, portable

**This is the plus version** (new features on the portable port): see `PLUS.md`.

A fork of the byte-matching decompilation of **LEGO Racers 2** (PC, Attention To Detail, 2001),
[racersdecomp/racers2](https://github.com/racersdecomp/racers2), that builds with modern compilers and is being moved to
a portable platform layer. Scope and design: [PORTING.md](PORTING.md); what is checked and open: [STATUS.md](STATUS.md).

No original game code or assets are included. You need your own copy of the game disc.

## Target

| | |
|---|---|
| File | `install\LEGO Racers 2.exe` from the retail disc |
| Size | 1,400,832 bytes |
| Link timestamp | 2001-08-13 10:20:09 UTC |
| Toolchain | Visual C++ 6.0 SP5 (linker 6.0), static CRT, static D3DX8, DirectX 8 |
| Protection | none (no packer, no disc check wrapper) |

The exe has no debug info and no RTTI. The main naming aids are the strings the engine passes to
its tagged memory allocator and object factory (`cTerrain2`, `cFileCat: File entry list`, ...), and
the names the PS2 release of the game carries.

## Status and building

The game builds with llvm-mingw (32-bit) on Windows, or on Linux for Wine, and is checked against the original exe. How to
build, run and check it: [PORTING.md](PORTING.md). A native 64-bit Linux build (PC, Steam Deck): [LINUX.md](LINUX.md).
In a browser: [WEB.md](WEB.md);
the public site: [goldenbrick.racing](https://github.com/racersdecomp/goldenbrick.racing). Visual C++ 6.0 and the identical exe belong to the preservation repository, not this one.

## Source layout

- `src/Game Code/<folder>/` - the game itself, grouped by area (AI, Bonus Games, Bricks, Car Builder, Effects,
  Foyer, Front End, Game Objects, Weapons, ...). File and folder names follow the original where they are
  known (from the PS2 release's build); the rest are invented in the same style.
- `src/Engine/` - the engine libraries (Animation, Collision, Core, Direct3D, Input, Physics, Render, Sound,
  Terrain, Windows, ...), laid out the same way.
- `third_party/` - bundled libraries under their own licenses (xiph, and others).
- `tools/` - build, compare and analysis scripts (index in `tools/README.md`); `tools/attic/gtc.py` extracts
  `GAMEDATA.GTC` (not needed to build).
- `hook/` - a small DLL harness used for runtime checks.

## Reading the source

Every function carries `// FUNCTION: LEGORACERS2 0xADDR` (`// STUB:` for a placeholder), and globals carry
`// GLOBAL:`. Comments mark places where the code is a best guess or exists to reproduce the original bytes:

- `STAND-IN` - stands in for original code the linker discarded; a filler or a reconstruction fitted to the output,
  with an invented name. It is not evidence about the original.
- `match-only` - a construct kept only because it reproduces the original bytes, not because the author
  would have written it.
- `*-PAD` (`DEAD-DEBUG-PAD`, `INLINE-PAD`, `LIB-PULL-PAD`, `TEMP-HEADER-PAD`, ...) - a placeholder that
  reproduces layout or code size. `DEAD-DEBUG-PAD` stands in for debug code that was probably compiled out;
  `LIB-PULL-PAD` pulls an engine-library object into the link; `TEMP-HEADER-PAD` is scaffolding until the
  real header declaration is known.
- `UNSURE-FORM` - the code shape was chosen because it matches; the author's spelling may differ.
- `UNSURE-INIT` - an initialiser (often declare, then assign) whose exact form is a guess.
- `UNSURE-NAME` - a name chosen from layout or behaviour, not evidenced.
- `UNSURE-REF` - a reference local (`T& x = obj->m_field`) that may have been spelled otherwise.
- `UNSURE-SIG` / `PS2-DECL` - a signature, or a declaration seen only in the PS2 release, with no PC body.
- `UNSURE-PAREN`, `DOUBLE-PAREN` - extra parenthesis layers on x87 expressions that affect code generation,
  probably a macro in the original.
- `DOUBLE-AUTHOR` - a `double` local used where the author's type is uncertain.
- `HELPER-FIT` - a file-local helper whose boundaries were chosen to fit.
- `ORIGINAL-INLINE-DEPTH` - inline depth that the original evidences (not a match device).

## Contributing

See [`CONTRIBUTING.md`](CONTRIBUTING.md) for how to change the port.

## License

LGPL-3.0-or-later (GNU Lesser General Public License v3.0 or any later version; [`LICENSE`](LICENSE), with the GPL-3.0 text it builds on in [`COPYING`](COPYING)) applies to this
project's own code and tools. `third_party/` keeps its own licenses (for example the xiph libraries are
BSD-style; see the files there). The game, its assets and its original code belong to their owners and are not
included; you need your own copy of the game.
