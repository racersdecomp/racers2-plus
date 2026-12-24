# The Windows package

The x64 program (PORTING.md "64-bit and other systems") for a player's own game files, with a starter that keeps it up to date from goldenbrick.racing.
Made on Linux; **run only under Wine so far, never on real Windows.**

```
python3 -I tools/fetch_portable_toolchain.py --online    # once
python3 tools/windows.py package                         # build-windows/lr2-plus-windows.zip (--site: as the site's build makes it)
python3 tools/update_windows_test.py                     # the starter and its updates, under Wine: about a minute (--real: with the game)
```

- **Why x64 only**: Windows 11 has no 32-bit edition and Windows 10 is hardly used in one, and ARM64 Windows 11 runs x64 programs. x86 would be a second download to test for
  almost nobody. It is still what is compared with the original (`port.py gate`); x64 is compared with it (`port_replay.py`).
- **No game data**: `tools/windows.py` builds in `build-windows/` with an icon of our own. `port.py build` takes the original's icons and dialog from your copy
  of the game, so **its exe must not be given out**. `CONTENTS` lists all that may be in the package. Without the dialog `/options` does nothing.
- The same commit gives the same bytes.

## What is in it

| | |
|---|---|
| `LEGO Racers 2 Plus.exe` | the starter, `port/windows/start.cpp`. An update never replaces it |
| `Launcher.cmd` | the same with `/setup` |
| `program/` | the version put there by hand: the game, `lr2online.dll`, `update.exe` (the starter's code again: it fetches the next version) |
| `updates/` | made at the first start: other versions, `state`, `update.log`, `off` |
| `lr2.log` | the last start: version, system, updates, driver, exit code |

## Updates

As on Linux (LINUX.md "Updates"): the same list (`/windows/latest.txt`), limits of time, checks, state, way back, `LR2_STARTED` and off switch. What differs:

- One program without a console window does what the three scripts do there. It uses Windows' own WinHTTP and SHA-256, and unpacks the zip file itself (`platform/Inflate.h`): only
  `program/` of it, only plain names. Files are on the disk before anything names them.
- Of a proxy it knows the one that is set in Windows; it does not look for one (WPAD) and runs no proxy script.
- Exit code 1 counts as stopped from outside (Task Manager), others as a crash. A program that cannot start ends with 3.
- What an update brings has no "from the internet" mark. By what is known SmartScreen looks only at the first start of what was downloaded by a browser.
- Each version is a file of its own for Windows' firewall, which may ask again. Rooms work without its yes in most networks, as the connection goes out.
- **Trust** is the same: whoever controls the site can run a program on every installed copy. The hash finds damage, not malice.

## Not signed

SmartScreen says "Windows protected your PC" (More info > Run anyway) for a downloaded program that is not signed and that few people have. Smart App Control, on some
fresh installations of Windows 11, blocks it without a way around but turning it off. A virus scanner may dislike a small unsigned program that downloads another. A certificate
costs money every year, and SmartScreen still wants a reputation first.
