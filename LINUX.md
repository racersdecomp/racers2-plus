# The native Linux build (x86_64, Steam Deck)

The game as a Linux program: SDL3 for window, sound and input, SDL's GPU backend on Vulkan for the picture. No Wine and no
Windows code. It runs on 64-bit Linux with glibc 2.30 or newer and a Vulkan driver.

## Build

On Linux, no root; needs python3, cmake and ninja.

```
python3 -I tools/fetch_portable_toolchain.py --linux   # once: llvm-mingw, SDL3's source, the Steam Runtime's SDK (pinned, SHA-256 checked)
python3 tools/linux.py build                           # build-linux/LEGORacers2; the first time also SDL3 (under a minute)
python3 tools/linux.py test                            # the platform layer's test (needs a display: Xvfb will do)
python3 tools/linux.py package                         # build-linux/lr2-plus-linux/ and lr2-plus-linux.tar.gz, for players (--site: "Updates")
python3 tools/linux.py symbolize lr2.log               # the functions of a crash in a player's log (same build)
```

The compiler is llvm-mingw's clang, which can also make Linux programs. Headers and libraries are those of Valve's Steam
Runtime 3 "sniper" (Debian 11), so the program asks for nothing newer than what every SteamOS has. The C++ library and
SDL3 are linked in; X11, Wayland, PipeWire, PulseAudio, ALSA, udev and Vulkan are looked for when the program runs.

## Play

`port/linux/README.txt` goes into the package and says it for players, the Steam Deck included. In short: the installed
game's files are asked for at the first start ("The launcher" below), then `lr2.sh` starts the game. Saves, `LR2.cfg` and `settings.txt` (what Windows keeps in the
registry) are in `~/.local/share/LEGO Media/LEGO Racers 2/`; `LR2_USER_DIR` moves them. `lr2.log` beside the script has the
driver, the exit code and the addresses of a crash.

## Install

`curl -fsSL https://goldenbrick.racing/linux/install.sh | sh` (`port/linux/install.sh`): fetches the site's package, checks it, puts it into `~/lr2-plus-linux`, into the
applications menu and, where there is Steam, into its library (`add-to-steam.sh --later`). Over an older one it renews the files and leaves the rest. `install.desktop` runs
the same from a double click. The site gives out both beside the package. `python3 tools/update_test.py install` tries it.

## Updates

The package follows goldenbrick.racing, so that Linux and web players always have the same netplay version. The site's build makes the package
(`linux.py package --site`) from the same checkout as its web programs and refuses to deploy when they differ. It stops as well when anything but the
program is in the package (`CONTENTS` in `tools/linux.py`): never the game's files.

- **`lr2.sh`**, which Steam's shortcut names, never changes by an update. It runs `update.sh` of the version in use (150 seconds at most, whatever happens),
  picks the version, starts its `play.sh`, and goes back when needed.
- **`update.sh`** reads `https://goldenbrick.racing/linux/latest.txt` (3 seconds to connect, 5 in all), downloads `lr2-plus-linux.VERSION.tar.gz` (90 seconds, or 15
  without data; after that not again for two hours; what is there already is kept, if the site can send the rest), compares size and SHA-256, unpacks to `updates/new` and renames that to `updates/VERSION`. It needs the system's
  `curl`, `flock`, `timeout`, `tar` and `sha256sum`, which SteamOS has; without them there are no updates.
- The switch is `updates/state`, one line that is replaced as a whole: the version put there by hand, the one in use, the one before, whether it is known to run, a bad one.
- **It follows the site back too**: another version, not only a newer one. One that is still there is not downloaded again.
- A package made by hand (without `--site`) stays until the site has a later commit, so that it can be tried before a deploy. Extracting a package over the
  folder always wins over the updates.
- **Does it run?** The program makes the file `LR2_STARTED` once it has shown pictures for ten seconds. If a new version ends with an error before that, `lr2.sh` starts the one before at
  once and does not fetch the bad one again. If it was stopped from outside twice before that (it hangs, the battery), the third start goes back. If the one before does not
  run either, the new one is not blamed. A crash later on changes nothing.
- While it loads, the installed program shows it (`/updating`, `port/setup.cpp`), by pad as well: Game Mode has nothing else. Without a picture the update goes on all the same.
- Off: the launcher's Settings > Updates, or a file `updates/off`. The version in use stays.
- **Trust**: https, that host only, no forwarding. The SHA-256 comes from the same site: it finds damage, not malice. Whoever controls the site, its Cloudflare account or the
  computer that deploys can run a program as the player on every installed copy. A signature with a key kept elsewhere would be the next step; there is none.

`python3 tools/update_test.py` tries all of this on this computer; `--real` with the package and the game itself, `--site` with a running `site.mjs local`.

## The launcher (Windows too)

`port/setup.cpp` (the pages), `platform/GameFiles.cpp` (looking, reading, copying) and `platform/Cabinet.cpp` (the installer's
archives). By pad, keyboard or mouse. It is part of the program and comes:

- at the first start: there are no game files yet, or nothing was ever chosen (no `plus.cfg`) and no switch is given;
- with `/setup`, at any time. `launcher.sh` in the Linux package and `Launcher.cmd` beside the Windows program do that.

Every other start goes straight into the game. The program uses, in this order: the working directory if it has
`GAMEDATA.GTC` (as ever; the harness), `LR2_GAME_DIR`, the folder chosen in the launcher, the program's own folder, `game` beside it.
(`LR2_INSTALL`: the folder of `lr2.sh`, which counts as the program's own.) PLAY starts the program again in that folder, because the game's static objects read its files before `main`.

**The game's files**
- It looks through Downloads, Desktop, Documents, home, discs in drives, `/run/media`, Wine, Proton and Bottles prefixes (Windows: the
  installer's registry values, Program Files, the user's folder, all drives), and lists what is a copy of the game. The
  player can also go through the folders.
- Images: ISO 9660 with Joliet names, in 2048-byte or raw sectors (`.iso`, `.bin`, `.img`, `.mdf`, `.nrg`). On Linux a disc that no
  folder shows (`/dev/sr0`; Game Mode does not mount discs) is read the same way. The files are found by name,
  wherever they lie on the disc: `GAMEDATA.GTC`, `FILELIST.INF`, `COMPRESS.INF`, `movies/*.mpg`, `music/*.1` to `.5`.
- **The retail disc** (USA, 2001): all of these lie loose under `install/`. Its InstallShield 6 archive (`data1.hdr`,
  `data1.cab`, `data2.cab`, together under 600 KB) has only the installer's own parts; it lists the game's files as lying outside.
- Should another edition have them inside, they are unpacked (InstallShield 5 to 9; the original's installer is not run). What is
  loose comes first, the archives fill in the rest.
- A disc or image is copied; an installed folder is used where it is or copied. The copy goes to `game` in the saves'
  folder (Windows: `%LOCALAPPDATA%\LEGO Racers 2 plus`), first as `game.new`. `gamefolder.txt` there holds the chosen
  folder. A source is never changed.
- Windows, in a folder set up this way: no check for the disc, and movies and music come from that folder and not from
  where the installer's registry values say. Started in the installed folder itself, everything is as before.

**Settings**: display, picture size, frame rate limit, draw distance, renderer (32-bit Windows), volumes, language. They are the ones
of the game's own menus in the same place (`plus.cfg`; the language where the original keeps it).

**Online play**: the room service's address, typed or put together with a pad, a way back to the usual one, and a check. The
check opens the service's `/v1/check`, which it refuses with a "no": that proves who it is and opens no room.

`python3 tools/setup_test.py --game DIR [--disc IMAGE]` goes through all of it by scripted pad, with images and archives it makes itself
(`tools/make_cabinet.py`). A script's run never asks a room service that is not on this computer (`Net::MayAskRooms`).

## Steam's library

`add-to-steam.sh` and the launcher's "Add to Steam" (shown when a Steam with a user is there) make the game a non-Steam game with a name, an icon and pictures.
Both run the same code, `port/linux/steam_shortcut.h` and `steam_art.h`; `LEGORacers2 /steamshortcut:dry,remove,wait` needs no display.

- **The list**, `userdata/USER/config/shortcuts.vdf`, of every user of every Steam in the home folder (its own, Flatpak, Snap). Other entries are copied byte for
  byte, which is checked before anything is written; a file that is not understood to its last byte is left alone. The new one is written beside it,
  read again and renamed over it; the one before stays as `shortcuts.vdf.before-lr2-DATE`. After a removal those behind move up by one.
- **An entry that starts this `lr2.sh`** is used and not doubled: only name and icon change, not its number, launch options, times or tags. Of several, the one
  with our name, else the one that Steam named after the file, else the first.
- **Steam running**: it reads the list at its start and writes all of it whenever something in it changes (starting such a game does). So nothing is written then:
  exit code 3 and what to do. `--wait` waits for Steam to close; `--later` does so as a systemd unit of the user (`lr2-add-to-steam`), which outlives the
  launcher that Steam started. A restart of the computer ends it. Nothing ever stops Steam.
- **The pictures**, in `config/grid/` by the entry's number: 600x900, 920x430, 1920x620, the logo and the icon. They are drawn at the player's from `GAMEDATA.GTC` (the
  logo without its ground, the menu's bricks and signs). **Neither the source nor the package has any of the game's art**, and `linux.py package` lets no picture in.
  Without the game's files: plain ones of our own, which the launcher replaces once the files are set up. Our files have a remark in them; others are never
  replaced or removed.
- After an update `play.sh` puts the script beside `lr2.sh` if it is not there; it runs the version in use. An update alone never changes anything of Steam's.
- The code is in headers, taken in by `port/setup.cpp`, because `port/CMakeLists.txt` is part of netplay's version.

`python3 tools/linux.py package`, then `python3 tools/steam_test.py [--launcher] --game DIR`: half a minute, against made-up Steam folders. `add-to-steam.sh --pictures DIR`
writes the five to look at. The rules about Steam's files are from what is known of them, not from Valve's documentation.

## What differs from the Windows build

- Full screen is a borderless window over the desktop; the desktop's mode is not changed and the picture is scaled. Without
  a chosen size it is the desktop's (1280x800 on a Deck), as on Windows (PORTING.md "Screen size and shape").
- Keyboard and gamepads are both live (INPUT.md).
- A start that fails (no display, no Vulkan) ends with exit code 1 and its reason in `lr2.log`; Windows ends with 0.
- No `/options` dialog, no disc check, no DirectPlay (the original's network menu is off everywhere), no Direct3D 8 backend.
- `wchar_t` is 16 bits (`-fshort-wchar`): the game's text is UTF-16. Do not pass such text to the C library.
- `long` is 64 bits: use `LONG` / `DWORD` / `gfx::Long` where Windows' 32 bits are meant.
- The Windows names left in `src/` come from the web build's `port/web/include/windows.h`; what they do on Linux is in
  `port/linux/linux_compat.cpp`. `rand` is Microsoft's sequence.

## Plus

Everything of Plus is in this build, netplay included: `./LEGORacers2 /windowed /host` and `/join address`, against Linux or
Windows ([NETWORKING.md](NETWORKING.md) "Plus: rollback netplay"). `netplay_ranges.txt` must lie beside the program; `tools/linux.py`
makes it from the link map and packs it. The firewall must let UDP 47624 in on the host.
Play by room code needs `tools/fetch_portable_toolchain.py --online` before the build; without it the rest works. The package then has
`liblr2online.so`, `cacert.pem` and their licences.

Plus's own code must open files with `Platform::FileOpen`, not `fopen`: the game's paths have backslashes.

## Checked against the Windows build

```
export DISPLAY=:86 WINEPREFIX=...                                          # PORTING.md "Linux": the x86 build under Wine
python3 tools/port_replay.py --sides x86,linux --shot 300,800,1100,1700,2500,4000 menu race
```

Both run the same scripted replay (PORTING.md "64-bit and other systems"): mode, random generators, racers and sound controls of every frame, and the dumped
pictures pixel for pixel. `resolution` and `resolutionw` cannot be compared here: under Wine on Xvfb there is one screen mode and so no SCREEN RESOLUTION
row, and the scripted keys land on other rows.

Only the dumped frames are drawn (`LR2_GFX_NOPRESENT`), because a server's software Vulkan is slow; `--present` draws all.
