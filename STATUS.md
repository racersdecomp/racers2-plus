# What is open

Add what you find or leave untried, and delete it when done. What the checks cover: [PORTING.md](PORTING.md) "The checks".

Since 2026-12-22 the work is done on Linux: the Windows programs are checked under Wine with Xvfb, the Linux and web ones natively with software
drawing. **Nothing of Plus has been run on real Windows, on a Steam Deck or on a real graphics card in these checks.** macOS does not build
(PORTING.md "64-bit and other systems").

Of the 40 scenarios against the original, all pass but three:

- `bossarctic` stops at frame 3508 (FIXES.md "Uninitialised memory"), so it cannot show a new difference after that frame.
- `bossdino`: draws differ in 4 frames from 1430, the volcano flicker fix (FIXES.md).
- `resolution`: full screen does not work under Wine; the gate leaves it out on Linux.

## Needs a person

- Play it (PORTING.md "Play it"), and listen: no check covers what is heard. Movies against their picture, sound quality HIGH.
- Real keyboard and gamepads (steering, rumble, binding), two pads, a force-feedback wheel (its path has never run), the mouse in full screen.
- A Steam Deck: start from Gaming Mode, gamescope, Steam Input, sound, speed, suspend and resume. Any real GPU, Wayland.
- A browser by hand: save and reload, gamepad, folder picker, a visible window.
- Online: different computers, home routers, the internet; how many pairs need a third player or a relay.
- Names above the cars in a real race: their size, whether they are in the way in a crowd, and on a phone.
- The profile (YOUR RACER) by hand: a car and a minifig really built, with a real pad, and after an update of the site.
- Agree a pixel threshold for the SDL GPU backend against Direct3D 8.
- Touch controls on a real phone or tablet: speed, memory, the sizes of the keys, sound after a call. Only Chrome's touch emulation was tried. Emotes and the
  previous target have no key there.

## Needs Windows

- Build and `port.py gate`; `port_asan.py` from a fresh `build-port-asan/`. The x64 build has only been run under Wine.
- Resolution change in a window and full screen, in a race and with Alt-Tab.

## Enhanced graphics (PLUS.md "The settings menu")

- Seen only on one Windows laptop (Direct3D 12). In a browser: headless Chrome on the same laptop only. Not tried: the Deck or
  any Vulkan, Firefox, Safari, phones, Metal, frame rate on weak hardware.
- LR2_GFX_DEBUG=1 hangs the program at its start on that laptop.

## Online play

- Two browsers behind one router that do not find each other's hidden local name and whose router does not send packets back in have no way to each other
  without a third player, a relay (none is set up) or the microphone permission, which the site offers then (NETWORKING.md "Two players on one network"). Seen on
  real computers on 12-23; the permission helped there. The site's offer has only been tried with names broken on purpose.
- **Forged datagrams** (play by address; by room code the channels are encrypted). Nothing but the address and the room's
  number says who sends. A random token in every datagram would stop everybody who cannot read the traffic.
- A peer with the right build is believed: a cheating one can send any controls. Switches that change the race (`/cars`, `/racers`,
  `/track`, `/startpos`) are not compared: on one side only they put it out of step.
- A new window size or a lost graphics device during a race: a rollback puts back a heap that points to the old device objects. 25 resizes with
  rollbacks did not crash, on the null device only.
- Commentary queued in a tick that is run again is lost.
- Battle is not offered: its end and its scoring are a different game manager.
- A removed player is known by a key that a restarted game draws anew.

## Code

- Uninitialised values left as the original has them: the listener position with no listener, `FindPaletteColour`'s `best` when no entry has the alpha,
  `cHUD::UpdateNetworkRaceResultsText`, `value` for a mouse in `Game Data.cpp`, a thruster's steam culling radius (if thrusters vanish at a
  screen edge where the original's do not, this is why).
- The camera reads a deleted car when leaving a world (kept: clearing it changes `bossmars` frame 2375). It works only while
  the freed block keeps its contents, so no other heap may go under the game before this is dealt with.
- Level files are trusted (counts, sizes, the tiles' mip offsets); this matters only for files that are not the game's own.
- SSE2 rounding in code no scenario runs may differ from the original's (PORTING.md "What makes clang's x87 floats differ").
- `cMenuBox::SetUpMenuBoxOverlays` positions differ in the last digits (menu, frame 674); cosmetic. The DXT compressor is plain: texels
  differ slightly from D3DX 8's.
- Saves made by the retail exe still carry leftover memory bytes; sharing one shares them.
- The `/options` dialog and the crash filter are still Win32. Game paths longer than 260 characters fail unless long paths are switched on.

## Not covered by any check

- Other GPUs, drivers and slower machines, a real device loss, a crash or power cut while saving.
- Content the scenarios do not reach: the other adventure worlds' hubs and bonus games, end sequences.
- Metal (MSL shaders are generated but never compiled), ARM64.

The shadercross download in `tools/fetch_portable_toolchain.py` (needed only to change a shader) is a CI artifact that expires 2027-03-18: keep a copy or
build it from source before then.
