# The native Linux build (x86_64, Steam Deck)

The game as a Linux program: SDL3 for window, sound and input, SDL's GPU backend on Vulkan for the picture. No Wine and no
Windows code. It runs on 64-bit Linux with glibc 2.30 or newer and a Vulkan driver. Not run on a Steam Deck or on a real
graphics card yet (below).

## Build

On Linux, no root; needs python3, cmake and ninja.

```
python3 -I tools/fetch_portable_toolchain.py --linux   # once: llvm-mingw, SDL3's source, the Steam Runtime's SDK (pinned, SHA-256 checked)
python3 tools/linux.py build                           # build-linux/LEGORacers2; the first time also SDL3 (under a minute)
python3 tools/linux.py test                            # the platform layer's test (needs a display: Xvfb will do)
python3 tools/linux.py package                         # build-linux/lr2-plus-linux/ and lr2-plus-linux.tar.gz, for players
python3 tools/linux.py symbolize lr2.log               # the functions of a crash in a player's log (same build)
```

The compiler is llvm-mingw's clang, which can also make Linux programs. Headers and libraries are those of Valve's Steam
Runtime 3 "sniper" (Debian 11), so the program asks for nothing newer than what every SteamOS has. The C++ library and
SDL3 are linked in; X11, Wayland, PipeWire, PulseAudio, ALSA, udev and Vulkan are looked for when the program runs.

## Play

`port/linux/README.txt` goes into the package and says it for players, the Steam Deck included. In short: the installed
game's files are asked for at the first start ("First start" below), then `lr2.sh` starts the game. Saves, `LR2.cfg` and `settings.txt` (what Windows keeps in the
registry) are in `~/.local/share/LEGO Media/LEGO Racers 2/`; `LR2_USER_DIR` moves them. `lr2.log` beside the script has the
driver, the exit code and the addresses of a crash.

## First start (Windows too)

`port/setup.cpp` (the screen) and `platform/GameFiles.cpp` (looking, reading, copying). The program uses, in this order: the
working directory if it has `GAMEDATA.GTC` (as ever; the harness), `LR2_GAME_DIR`, the program's own folder, `game` beside it,
the folder set up before. With none of them, or with `/setup`, it asks, by pad, keyboard or mouse:

- It looks through Downloads, Desktop, Documents, home, `/run/media`, Wine, Proton and Bottles prefixes (Windows: the
  installer's registry values, Program Files, the user's folder, all drives), and lists what is a copy of the game. The
  player can also go through the folders.
- Images: ISO 9660 with Joliet names, in 2048-byte or raw sectors (`.iso`, `.bin`, `.img`, `.mdf`, `.nrg`). The files are found by name,
  wherever they lie on the disc: `GAMEDATA.GTC`, `FILELIST.INF`, `COMPRESS.INF`, `movies/*.mpg`, `music/*.1` to `.5`.
  Files packed for InstallShield (`data1.cab`) are not unpacked; the screen says to install the game first.
- A disc or image is copied; an installed folder is used where it is or copied. The copy goes to `game` in the saves'
  folder (Windows: `%LOCALAPPDATA%\LEGO Racers 2 plus`), first as `game.new`. `gamefolder.txt` there holds the chosen
  folder. A source is never changed.
- The game's static objects read its files before `main`, so the program then starts itself again in the chosen folder.
- Windows, in a folder set up this way: no check for the disc, and movies and music come from that folder and not from
  where the installer's registry values say. Started in the installed folder itself, everything is as before.

`python3 tools/setup_test.py` makes images from a game folder (`--game`), goes through the screen with a scripted pad and compares the
copy. **No image of the real disc was at hand**: how its files lie is a guess from what is known of it.

## What differs from the Windows build

- Full screen is a borderless window over the desktop; the desktop's mode is not changed and the picture is scaled. Without
  a chosen size it is the desktop's (1280x800 on a Deck), as on Windows (PORTING.md "Screen size and shape").
- Keyboard and gamepads are both live (INPUT.md).
- A start that fails (no display, no Vulkan) ends with exit code 1 and its reason in `lr2.log`; Windows ends with 0.
- No `/options` dialog, no disc check, no DirectPlay (network play is off everywhere), no Direct3D 8 backend.
- `wchar_t` is 16 bits (`-fshort-wchar`): the game's text is UTF-16. Do not pass such text to the C library.
- `long` is 64 bits: use `LONG` / `DWORD` / `gfx::Long` where Windows' 32 bits are meant.
- The Windows names left in `src/` come from the web build's `port/web/include/windows.h`; what they do on Linux is in
  `port/linux/linux_compat.cpp`. `rand` is Microsoft's sequence.

## Plus

Everything of Plus is in this build except netplay: `/host` and `/join` do nothing (`port/CMakeLists.txt` leaves out
`netplay.cpp`, `netplay_socket.cpp` and `lobby.cpp`, so `gpNetplay` stays null). It would need:

- `netplay_socket.cpp` on the system's sockets instead of Winsock.
- `netplay_ranges.txt` for this program: `tools/port.py` makes it from lld's map of a Windows exe at a fixed address with
  32-bit addresses; here they are 64 bits and the program is loaded anywhere.
- What `netplay.cpp` asks of Windows: the program's path, the clock, the process heap.
- For a race against a Windows player: the version check compares hashes of the exe, and both sides must compute the same.

Plus's own code must open files with `Platform::FileOpen`, not `fopen`: the game's paths have backslashes.

## Checked against the Windows build

```
export DISPLAY=:86 WINEPREFIX=...                                          # PORTING.md "Linux": the x86 build under Wine
python3 tools/port_replay.py --sides x86,linux --shot 300,800,1100,1700,2500,4000 menu race
```

Both run the same scripted replay (PLATFORMS.md). On 2026-12-22 38 of the 40 scenarios were equal: mode, random generators,
racers, sound controls in every frame, and every dumped picture pixel for pixel. The other two, `resolution` and
`resolutionw`, cannot be compared here: under Wine on Xvfb there is one screen mode and so no SCREEN RESOLUTION row, the
Linux build lists several, and the scripted keys land on other rows.

Only the dumped frames are drawn (`LR2_GFX_NOPRESENT`), because a server's software Vulkan is slow; `--present` draws all.

By hand on Xvfb (1280x800, Mesa's software Vulkan, a scripted virtual gamepad): the boot movies, menus, both builders,
an arcade race, saving, leaving the game, a window (`/windowed`).

**Not checked:** a Steam Deck, any real graphics card or driver, Wayland and gamescope, sound that can be heard, a real
gamepad and its rumble, suspend and resume, speed.
