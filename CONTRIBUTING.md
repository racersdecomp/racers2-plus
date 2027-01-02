# Working on Plus

- Build, run, check: [PORTING.md](PORTING.md) ([LINUX.md](LINUX.md), [WEB.md](WEB.md)). Run `python tools/port.py gate` before every
  commit, and the tests of what you changed ([tools/README.md](tools/README.md)).
- `/stretch` is the original: a feature must be off under it, because the comparisons with the original run with it.
- Mark changed lines of game code with a `// PORT:` or `// PLUS:` comment that gives the reason.
- Add a line to [FIXES.md](FIXES.md) when you differ from the original on purpose or find a bug of the original's. Open items go in
  [STATUS.md](STATUS.md); delete them when done. Say what you did not check.
- Keep the simulation deterministic (PORTING.md "Scope") and follow the float rules ("Floating point"). New vehicles and rules go
  through `tools/netplay_test.py`.
- Never add game data, the exe, saves, string dumps or disassembly listings.

Changes of the files that `tools/netplay_build.py` lists (all of `src/`, comments too) change the version that online players must share.

## Builds on our own machines

Nothing runs on GitHub's machines. `scripts/ci.sh` is what a build machine runs, as builds of the Forge project (Forge's README, "Builds"),
once each and then on every new commit on `main`:

```
forge project add-build racers2-plus ci-linux 'bash scripts/ci.sh' --require linux
forge project add-build racers2-plus ci-windows 'bash scripts/ci.sh' --require dc-laptop
forge project build-on-push racers2-plus on
```

Linux: the Linux package, the platform layer's test, the room service's test (cmake, ninja, python3, xvfb-run). Windows: the three
Windows programs and the platform layer's test (python). Neither needs the game. The toolchain goes to the machine's `$FORGE_CACHE` the first
time (on Linux 1.2 GB more). `scripts/ci.sh gate` is `port.py gate` with the game from the build's `input:game-exe`; as a build it was never tried.

## Merging from racers2-portable

One way only: racers2 into racers2-portable, racers2-portable into this (`git merge --no-ff upstream/main`), never back. Most of what is not
needed here (the matching tools in `tools/`, `third_party/strmbase`, `PLUS_RESEARCH.md` ...) was deleted on 2026-12-23. Git reports each such file that
changed there as "deleted by us": it stays deleted.

```
git status --porcelain | grep '^DU' | cut -c4-          # look at the list: is there anything Plus needs now?
git diff --name-only --diff-filter=U -z | while IFS= read -r -d '' f; do git cat-file -e ":2:$f" 2>/dev/null || git rm -q -- "$f"; done
git diff --cached --diff-filter=A --name-only           # new files: delete new matching tools as well
```

- `tools/rt.py`, `rtstate.py` and `rtvisual.py` are cut down to what the checks use: take over scenarios, leave the rest out.
- The documents here are Plus's own: keep ours (`git checkout --ours FILE`) and carry over what is true here too.
- Everything else as in PORTING.md "Syncing".

Contributions are accepted under the project's license (LGPL-3.0-or-later).
