# Differences from the original

One line each. Add a line when you choose to differ from the original, or find a bug of the original's. "Original" is the retail Visual C++ 6.0 exe.
Bugs of the port that were fixed: the `// PORT:` comments and the git log; what kinds there were: PORTING.md "What makes clang's x87 floats differ".
What Plus adds: [PLUS.md](PLUS.md).

## Uninitialised memory

Where the original reads what its stack or heap happened to hold, ours has a set value.

- The ray test of the collision tree leaves the box half extents unset on unsplit axes (sun glare): 0 here. Remaining difference, on purpose: in
  `bossarctic` the original shows the sun flare 3 frames later (frame 3508 on), because its stack slot holds the height of a bone of the last animated model
  drawn. With 0 written there in the original, all 5100 frames are equal.
- The localisation buffer is as long as the file, but copied by dwords: up to 3 bytes over in the original. Rounded up here.
- Terrain's height lift when no tile is processed; the opacity of sea, shooting star and thunder ball materials (0, which draws as the original); the
  brightness scale of a hot fragment; whether a thruster's steam starts asleep.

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
- `/skipintro` starts without the three boot videos (new; the story's movies still play).
- Plus, wide screens: loading screens stay 4:3 with the colours at the background's edges carried into the sides; the bonus games' score and
  carried items go out to the edge (they followed the map).
- Plus, wide screens: the sun's flare and glare are no longer cut off at the edges of the 4:3 part.
- Plus: terrain keeps its detail four times further from the camera (`/loddist N`).
- Plus: the frame of a chopped vehicle was drawn with a distance that nothing had set. It is now each piece's own. Where the leftover bytes
  made a huge number the game crashed: in the browser at each CHANGE CAR to the four-legged walker in Sandy Bay. Pieces out of view are left out.
- Plus: room for 250 materials (125; eight different vehicles come to 105) and 1024 pools of vertices (128; the original takes the memory
  behind the table when they are all in use). How full each table gets: `tools/vehicles_test.py`.
- Plus: room for 1600 textures and 9000 buffer objects (800 and 5000): every vehicle is loaded in the menus, which takes about 810 textures. One that finds
  no place is drawn white; a run by script (`LR2_REPLAY`) stops there with "no texture slot is free".
- Plus: the 32-bit Windows program may use 4 GB of addresses. Two-player netplay on Sandy Bay track 2 with the SDL
  backend ran out of 2 GB and crashed at the start (seen under Wine with a software Vulkan driver).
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
- Tables of fixed size that the original writes past when they are full: the render lists, the list of all objects (it now grows), the
  grounds that take shadows, particle clients, animated materials and textures. What finds no place in the others is not drawn.
- The marker of Sandy Bay's bonus game went into a render list with its distance (up to 8192) for a key; the list has 801. Far away it was
  written behind the table.
- A gamepad plugged in after the start is seen; the original looks for them once.
- A gamepad's stick rests in the middle whatever its first move. The original doubles the range of an axis (all but left X)
  that is past half way when the first input of the session arrives, so after a quick flick the resting stick read as held
  up or left until the game was started again. Joysticks and wheels SDL does not know keep the original's guess.
- A gamepad plugged in while the game uses the C heap (movies, sound changes) no longer crashes the game when it ends: a block
  goes back to the heap it came from. (Ours only: the original has no late gamepads.)
- Damaged collision hulls in a model file are refused; the original follows their offsets anywhere.
- Plus: `/playas mech|berg` lets a player drive a boss walker. For such a driver only: held at the start and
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
