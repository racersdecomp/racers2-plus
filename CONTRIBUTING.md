# Working on the port

The port changes the preservation repository's sources as little as it can and is checked against the original exe.

- Build, run, check: [PORTING.md](PORTING.md) ([LINUX.md](LINUX.md), [WEB.md](WEB.md)). Run `python tools/port.py gate` before
  every commit, and the scenarios that reach your change.
- Mark every changed line of game code with a `// PORT:` comment that gives the reason.
- Add a line to [FIXES.md](FIXES.md) when you fix a porting bug, differ from the original on purpose, or find a bug of the
  original's. Open items go in [STATUS.md](STATUS.md); delete them when done. Say what you did not check.
- Keep the simulation deterministic (PORTING.md "Scope") and follow the float rules ("Floating point").
- Never add game data, the exe, saves, string dumps or disassembly listings.
- Names, file layout and the `STAND-IN` / `UNSURE-*` comments come from the matching work: see the preservation
  repository's CONTRIBUTING.md. Its Visual C++ 6.0 build does not work here, and `tools/README.md` is mostly its tools; the
  port's own are listed in PORTING.md "The checks". Merge from it as PORTING.md "Syncing" says.

Contributions are accepted under the project's license (LGPL-3.0-or-later).
