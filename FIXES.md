# Fixes and differences

One line each. Add a line when you fix a porting bug, choose to differ from the original, or find a bug of the original's.
Details: [PORTING.md](PORTING.md), `// PORT:` comments, the git log. "Original" is the retail Visual C++ 6.0 exe.

## Porting bugs fixed (ours differed from the original)

Start-up and crashes

- Start-up with a saved game recursed for ever: a function-local static's constructor asked for it again (`cApplication::GetApp`).
- The localisation buffer was as long as the file, but is copied by dwords: up to 3 bytes over (the original too; its
  heap's 16-byte rounding hid it). Found by the address sanitizer.
- Files layer allocated with the game's own `new`, which crashed (`demo`); it uses SDL's allocator.
- Static constructors ran in reverse link order (MinGW), so a level load updated some objects a different number of times.
- Under Wine only: the CRT's `fma`, `log2` and `log10` follow the x87's 24 bits or are another library's, so trig,
  `powf` and sound volumes differed in the last bit (`port/include/port_crt53.h`, `port_log10`).

- x86_64: water courses stepped through their pieces by the 32-bit size (the Mars demo race crashed), and the lists of
  animated textures and materials had room for 16 instead of 32 (the demo wrote past the end).
- x86_64 Windows exe: the game was built without unwind tables, which Win64 needs to walk its stack. A crash log lost the
  stack, and the address sanitizer's own walk faulted and recursed until the stack overflowed (`race`, `adventure`, `demo`).

Pictures

- All DXT-compressed textures were blank (our D3DX stand-in had no compressor).
- The window's picture was 620 x 437 instead of 630 x 447 (PE subsystem version).
- Water courses were garbage in the x87 build (a sign error in our `powf`, affecting Bezier curves).
- Car builder frame edges rounded twice; the original computes them at 53 bits.
- Pickup band vertices rounded a cosine before scaling it.
- Cloud positions drew their random numbers in another order (cosmetic).
- Options menu: the music and effects volume sliders called the neighbouring sound methods (the same slot-number
  stand-in mistake as below).
- Bonus games: picking up an item freed the HUD textures and crashed, and being hit called the pickup handler with junk
  instead of dropping the items. A stand-in class called by slot number; clang's tables have two destructor slots.

Randomness and argument order (VC6 evaluates arguments right to left, with exceptions in inlined code)

- Debris velocity and spin, smoke puffs, rain and snow drew x and z swapped.
- Hot fragment velocity and snow gusts had been rewritten right to left where the original does not.

Float grouping and rounding

- SSE2 only: `Matrix::GetMatMul` rounded products below the smallest normal float before adding them, x87 registers do not:
  1e-45 instead of 0 in a minifig's inertia and spin (`bossmars` frame 1537; nothing visible).
- Sums added in another order than VC6's: `Vector::Dot`, spline length, box overlap tests, contact force, tornado distance,
  follow camera distance, bump map binormal length, spark and minifig spark strength, water cell heights, steering input.
- Found by reading the disassembly, no scenario showed them: firework trail length, computer car's standstill test, slizer
  sensor, lightning radius, triangle overlap test, quaternion blend's sign test.
- Trig results rounded early or late: bloodhound missile turn limit, boss walker steering, rotation matrices, quaternions
  from angles (golden brick, spinner), material animators, scrolling and circular menus, cinematic zooms, blast ring, builder
  orbit, bonus map arrow, rotated overlays, projection and view matrices, map icons, fireworks, returning brick, Slizer.
- The CRT's `acos` rounds differently from ours (bonus game AI steering).
- Divisions by a literal stayed divisions; VC6 multiplies by the reciprocal (shadows of built cars and others).
- The clock in seconds rounded twice (the loading screen presented one frame less).
- HIGH sound quality: one volume in 1.5 million was 0.01 dB off (`log10f` against `log10`).
- SSE2 build: some sines and cosines came out with float precision (clang's unsigned 64-bit to double goes through the x87).
- SSE2 build: `powf` kept more bits than the original's (water courses, Bezier curves).

Game state that no scenario showed until every object was compared (son462)

- Start-line boost: the optimum press time was one bit late (the original computes it in a static initialiser at 53 bits).
- A water fall's bounding radius and the checkpoint arrow's flight time summed x, y, z; the original x, z, y.
- Values decaying below the smallest normal float (engine torque, the computer drivers' path offset) rounded once where
  the x87 rounds twice; in the x87 build the torque also stayed in a register between the original's stores.

Sound

- The mixer's linear resampling lost the high frequencies (3.5 dB at 8 kHz).
- The mixer clipped loud sums, up to 2.7 dB louder and distorted; Windows' limiter handles them now, as DirectSound's.

Uninitialised memory (ours read other stack junk than the original)

- Ray test of the collision tree left the box half extents unset on unsplit axes (sun glare, arctic). Now 0. Remaining
  difference, on purpose: in `bossarctic` the original shows the sun flare 3 frames later (frame 3508 on). Its stack slot
  holds the height of a bone (1.52) of the last animated model drawn; with 0 written there in the original, all 5100
  frames are equal in state, draws and sound. The tree's full extent there matches less (from frame 3360).
- Terrain geometry left the height lift unset when no tile is processed.
- Sea, shooting star and thunder ball materials took their opacity from stack junk (now 0, which draws as the original).
- A collision list insert compared an unset variable; the original compares the new id with itself there.
- A hot fragment brightness read an unset scale (multiplied by 0; a junk NaN would have spread).
- The car hit's direction was passed unset: which crash animation the driver plays now matches the original's.
- A thruster's steam points left "starts asleep" unset. The junk is nonzero in the Windows builds and the original, zero
  in the browser, where the steam ran and moved the cosmetic random stream (and with it the sounds). Now set.
- Browser: intermittent sounds were timed by another C library's `rand`; the wireframe ghost brick was drawn solid.

Harness only (the game was right, the check was not)

- Movies counted frames by real time; real DirectSound made draws vary from run to run; blank-texture and picture size
  comparisons.

## Deliberate differences from the original

- The table of active weapons holds every weapon. The original's holds 16 of the 42, unchecked, and the 17th overwrites the
  pickup band's drawing object behind it (with 8 cars all armed and firing it crashes).
- Built by clang with strict SSE2 floats and CORE-MATH trig by default (every checked frame is equal to the original, as with
  `--x87`, which keeps the original's arithmetic).
- SDL3 window, events, timing and input instead of Win32 and DirectInput; rumble on gamepads is new (the original shows none
  for an Xbox controller), with our own motor mix.
- A car with small wheels (Dino Island's boss) takes its collision spheres back before its wheels are deleted, not after.
- The full screen window is not topmost (the original's was): after Alt-Tab the game stayed drawn over the other program.
- Our own mixer instead of DirectSound, following rules measured from it.
- Movies are decoded by pl_mpeg and drawn through Direct3D, not DirectShow; they take frames from the game's clock.
- CD audio through MCI and the CD volume control are gone (unreachable: the game always plays its music files).
- The game draws while the window is visible, not only while it has the focus.
- No time-stamp counter calibration: the clock's frequency is asked for.
- DXT compression is our own, so compressed textures differ slightly in their texels.
- Static constructors are forced into the original's order; files are found whatever their case or slash.
- Full screen starts when Windows lists no 16-bit modes (32-bit is tried next); the original quits at once.
- SCREEN RESOLUTION works in a window too: moving the slider and confirming resizes it (the original does nothing). The
  colour depth stays the desktop's; the choice is saved as in full screen, when a game is saved. Scenario `resolutionw`
  equals the original only up to the confirmation where the slider is shown (it needs more than one listed mode).
- Linux: a player's device in a race is a gamepad when one is there at the start and nothing is saved; the original's is always
  the keyboard, and a Steam Deck has none.
- Linux: full screen leaves the desktop's mode alone. No disc check and no `/options` dialog. (Portable's first start takes a
  4:3 size; here it is the desktop's, below.)
- SDL GPU: with the window hidden or minimised the game waits for the graphics card after each frame. The frames piled up
  before (more than 6 GB in a replay on software Vulkan).
- The music stream's destructor reads its thread's state afresh each time (the compiler could keep it in a register and wait
  for ever).
- `LR2_USER_DIR` moves saves and `LR2.cfg`, for test runs.
- Plus: without a chosen size, the desktop's resolution (640 x 480 x 16 in `LR2.cfg` counts as none); a resized window
  gets a back buffer of its size; other shapes than 4:3 see more (Hor+) instead of being stretched, with 2D and movies in a
  4:3 part and the race HUD at the edges. `/stretch` gives the original's picture ([PORTING.md](PORTING.md), "Screen size").
- `/skipintro` starts without the three boot videos (new; the story's movies still play).
- Plus, wide screens: loading screens stay 4:3 with the colours at the background's edges carried into the sides; the bonus games' score and
  carried items go out to the edge (they followed the map).
- Plus, wide screens: the sun's flare and glare are no longer cut off at the edges of the 4:3 part.
- Plus: terrain keeps its detail four times further from the camera (`/loddist N`).
- Plus: the adventure autosaves after races and bonus games and whenever progress changes, with a brick icon; the
  replaced save is kept as `GameSave.bak` once a run (`/noautosave` turns it off).
- Plus: eight save slots, with copy and delete; a new adventure no longer replaces the old one. Loading a save clears the
  adventure in memory first (the original kept parts of the one before). [PLUS.md](PLUS.md), "Save slots".
- Plus: the mouse works in the menus (the original has the code and never switches it on).
- Plus: leaving the GRAPHICS page without moving SCREEN RESOLUTION keeps the full screen's size. The page lists 4:3 sizes
  and 1280 x 1024 only, so it took one of those instead of the desktop's.
- Plus: the 32-bit Windows program may use 4 GB of addresses. Two-player netplay on Sandy Bay track 2 with the SDL
  backend ran out of 2 GB and crashed at the start (seen under Wine with a software Vulkan driver).
- Plus: the GRAPHICS page has wide sizes, a frame limit, the draw distance and the renderer, and the detail level applies from
  the start (PLUS.md "The settings menu").
- Plus: what a tick moves without physics (particles, menus and HUD, water, bones, effects) is drawn between ticks above 30
  frames a second, and the shockwave's sparks stay in place above 60 (PLUS.md "High refresh rate").
- Plus: `/stretch` keeps the original's checkpoint sound, which goes missing with many cars near (PLUS.md "Checkpoint sound in a crowd").
- Plus: cars to choose from (CHOOSE CAR, the lobby, the car builder) and the builders' rows of icons no longer come apart for a
  tick above 30 frames a second when the car changes or the row moves; plus's own blending did it (PLUS.md "High refresh rate").
- Plus: DISPLAY on the GRAPHICS page changes between full screen and a window while the game runs.
- Plus: the first start asks for the game's files (a disc image, the disc or an installed folder) and sets them up; LINUX.md
  "The launcher".
- Plus: a UI OFFSET setting (GRAPHICS > MORE, 0 - 10, kept in `plus.cfg`) brings the race HUD in from the screen's edges.
- The exe gets the original's icons and dialog from your own copy of the game at build time (`port.py build <iso>`).

- Reads and writes outside an array, right in the original only by what its linker or heap put there: the front end's car
  names were read past the end of the sound file list; an `.IFL` file's last line was ended one byte past its buffer; one
  model shares bitmap 9 of 5; the menu ring took an angle from a pointer's bits; lap timers read a description that was gone.
- A save or `LR2.cfg` is written beside the old file and renamed over it; the original writes over it, so a crash or a
  full disk loses the old one too. Same bytes.
- Dino Island's volcano no longer flickers. The list of opaque groups holds 512; when it filled up in mid-frame the original
  drew it without forgetting the last object, so after lava, sea or terrain had set the world matrix, that object's other
  groups were drawn at the lava's place for a frame. It takes two full lists in a frame (seen at detail level 10, not at 8 or 9).
  Only those frames differ from the original's.
- The checkpoint sound (and others without a place) no longer goes missing with many cars near: the original ranks it among the 12
  audible voices by the distance an earlier sound had left in its slot. Now that distance is 0 (`UpdateVoices`).
- Terrain no longer vanishes for a single frame. With the camera exactly on a line of the height map's grid the original found no
  ground cell under it and took it to be under the ground, which draws only what the map's holes can see: on the hill after the
  bridge on Sandy Bay's track 4 most of the ground was gone. About one frame in 20 000 to 50 000 meets a line, and on most of those
  nothing is missing. Only those frames differ from the original's.
- A lost GPU device is made again by the SDL backend itself; the game is not told (the original has Direct3D 8's
  `TestCooperativeLevel` path, which the D3D8 backend keeps).
- Save, settings and screen shot paths may be long; the original's are cut at 128 bytes (saves then fail).
- The music stream's destructor ends when its file could not be opened or its thread has not started to wait; the
  original hangs.
- A gamepad plugged in after the start is seen; the original looks for them once.
- A gamepad's stick rests in the middle whatever its first move. The original doubles the range of an axis (all but left X)
  that is past half way when the first input of the session arrives, so after a quick flick the resting stick read as held
  up or left until the game was started again. Joysticks and wheels SDL does not know keep the original's guess.
- A gamepad plugged in while the game uses the C heap (movies, sound changes) no longer crashes the game when it ends: a block
  goes back to the heap it came from. (Ours only: the original has no late gamepads.)
- Damaged collision hulls in a model file are refused; the original follows their offsets anywhere.
- Plus: `/playas mech|berg` (PORTING.md) lets a player drive a boss walker. For such a driver only: held at the start and
  finish, own position updated (mech), pickups and firing, put back when off the world, the mech's shield in every race.
  Changed lines are marked `PLUS:`.
- Plus: after a window resize the menus' model windows (driver and car select, the builders) are placed again, and
  rain and snow take the new viewport's shape.
- Plus: `/netsim` (for rollback netplay, [NETWORKING.md](NETWORKING.md) "Rollback"; off otherwise): skeletons are posed and water stepped
  whether drawn or not, drawing does not move the cosmetic random stream, and the tick settles what drawing writes into
  objects. The game then differs from the original in what follows from those. **Decided, review:** a command line switch,
  not the default, so that the comparison with the original stays; netplay will set it for all players.
- A save holds no leftover memory. The original writes what follows a player name's end, the car records' unused bricks and,
  in a save made outside an adventure, about 7.6 KB of the story block straight from uninitialised memory (in one of ours, part
  of a folder path). Those bytes are zero, also when an older save is loaded and saved again.

## Original-game quirks kept (candidates for Plus)

- A thruster's steam points are built without a position, so their culling radius comes from stale stack memory (about
  1e36 in the original under the harness, so never culled; 1.55 in ours). Draw calls were equal in the runs compared.
- A spline skeleton's run speed is read past the end of an older, shorter level record.

Player-visible

- The chosen resolution is written to `LR2.cfg` only when a game is saved.
- Sound quality HIGH makes much of the game quieter (steeper volume curve, every sound a 3D source).
- At a HIGH race's start the engine loops are under 1 ms apart, so DirectSound's own loudness there differs by up to 4 dB
  from run to run (ours is the same every run, about its typical level).
- The gamepad's d-pad does nothing.
- There is no working network play: the receiving side and the start-up were never shipped ([NETWORKING.md](NETWORKING.md)).
- Changing the language writes the registry.

In the code (harmless or nearly so; fix with care, game state may depend on them)

- The car hit passes an unset direction vector; the rider always plays the front crash animation.
- The collision tree's ray test and the terrain's height lift read unset stack slots.
- Bump map vertex colours get an alpha byte that is never set.
- The listener position is unset when no listener qualifies (all three sound drivers).
- A collision list insert from a cursor at the list's end rejects the id.
- Swapping two nodes in the collision lists writes the wrong neighbour (`scPartitionerList.h`).
- Leaving a world (every boss and the bonus game), the camera goes on following the deleted car until the next world is
  loaded, and the foyer keeps its racer's address. Its movement depends on the freed block keeping its contents.
- Leaving Xalax's boss race, the picture drawn right after places the thrusters' flares by their deleted owners.
- In a window or minimised nothing limits the frame rate: one core is always busy.
- Objects added or removed while a level loads inside the update loop leave some updated once more or less than others.
