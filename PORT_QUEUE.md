# Port: open issues

One line per task. Read "Finding a difference" in [PORTING.md](PORTING.md) first; finish with `python tools/port.py gate` and the
scenario named in the line. Several drifts may share a cause: after each fix run the other drift scenarios again.

## Next, in order (owner 2026-12-21): after the drifts (1-10), before any SDL3 work

24. Done (son427): `check --draws --sound`, `draws`, `shots` (PORTING.md "Pictures and sound"). Found and fixed: compressed textures were blank (no DXT compression in our D3DX stand-in), the window's client area was 10 pixels smaller (PE subsystem 6.0 against 4.0), the follow camera's distance clamp summed the length in another order, one trig result in `cCircularThing::CalcIconPos` was not rounded.
28. Done (son428): race frame 951. The static constructors ran in reverse link order (`port/static_order.cpp`), which changed
    which objects are updated twice while a level loads (pickup spin one step behind); the pickup band's vertices rounded the
    cosine before scaling it.
29. Done (son428): adventure frame 1922. The car builder's frame edges are computed at 53 bits in the original's static initialiser.
33. Done (son440, son443): x87 draw and sound calls and state are equal in every frame of every scenario but `boot`.
    son443's causes: `scAABBtree::Intersect` read an uninitialised `half` (race_mars_t2, race_arctic_t2, bossarctic);
    `cDisplay::GetTerrainGeometry` read an uninitialised `lift`; harness: blank test of compressed textures (demo,
    demoweapons, fullfire), movies (intro), real DirectSound (bonus varied from run to run).
39. Done (son449) as far as tools see: clang `-Wconditional-uninitialized` / `-Wsometimes-uninitialized` and `--analyze` over
    `src/`, warnings read in the source; every scenario but `boot` passes x87 `--draws --sound` with
    `-ftrivial-auto-var-init=pattern` (five found and fixed: FIXES.md). Left as in the original, value there unknown: the
    listener position with no listener (three sound drivers, `GetNearestListenerPosition`); `FindPaletteColour`'s `best` when
    no entry has the alpha; `cHUD::UpdateNetworkRaceResultsText` (network only); `Game Data.cpp` `value` for a mouse.
    Heap memory and code no scenario runs were not tested dynamically.
34. Done (son434): every `fsin` / `fcos` / `fptan` / `fpatan` of the original checked against our source (`port_trigsites.py`
    lists them with what consumes each result). Also: the CRT's `acos` rounds its square root at 24 bits and leaves the arc
    tangent unrounded (bonus game steering).
30. `GetLength()` sums (z*z + y*y) + x*x; callers may need another grouping, as the follow camera did (`Lego Racer.cpp`): check them against the disassembly. `port.py calls` + `draws` find the ones that run.
31. Done (son456): every scenario but `boot` equal on SSE2 in state, draws and sound (PORTING.md "Floating point": two
    causes). `port.py gate` does not check SSE2 draws.
32. `port/d3dx_port.cpp`'s DXT compressor is a plain one: texels differ slightly from D3DX 8's (visible only as compression noise).

## Drifts from the original (the first different frame)

None open: items 1-10 are fixed (son422: argument order of random draws, the dot order in `scOBox::Overlap`; son423: the dot
order of the tornado's racer distance, which was 6, 7 and 8).

## SSE2 build

26. Done (son429, `port.py calls --io`): no drift left. All 11 were porting bugs, not expected rounding: trig results that the
    original keeps unrounded and ours rounded, in `cWeaponBloodhound`'s constructor (race_arctic, race, race_dino_t1,
    race_arctic_t1/t2, race_xalax, bossdino, demo, demoweapons, fullfire, fullrace_end: the missile's turn limit) and
    `cWalkerSkeleton::SteerWalkerSkeletonByAngle` (bossmars). `Matrix::RotAnglesToMatrix` had the same (minifigs; no drift).
    The same pattern may sit elsewhere in code the scenarios do not run: `float x = sinf(...)` / `static = cosf(...)` whose
    value is multiplied again (items 11, 12).

## Known differences in single functions (`port_fpgroup.py` lists them)

11. Done (son434, item 34): trig rounding.
13. Done (son449): read in the disassembly. Car AI, firework and sensor were wrong; `DoObjectToCPCheck`, the camera shaker and
    `CalcScreenPosOfObject` were right (the tool's labels for stack vectors).
14. Partly done (son449): of the functions whose dot-product counts differ, the 11 where each exe has an order the other
    lacks were looked at; triangle overlap, quaternion blend and lightning were wrong. Read: those three, scOBox::Intersect
    (both), checkpoint, fudge factory, racer camera, shadow texture. Not read: skin blending, `RayTriangleIntersect`
    (covered by the draw / state checks), and functions whose two sets of orders agree but whose counts do not.
15. `cMenuBox::SetUpMenuBoxOverlays`: positions 0.199999958 in the original, 0.199999988 in ours (menu, frame 674); cosmetic.

## Coverage

25. Argument and operand order: searched with `tools/port_argorder.py` (son423); found and fixed one more (cloud positions,
    cosmetic stream). Not seen by the tool: const methods that change something, constructors with side effects. Its `--one`
    list was judged by the callee names, not read line by line.

16. Done for x87 (son427): draw calls per frame in menu, builder, options are equal and in the gate.
18. Done (son466, item 46): `check boot` passes (state only).
27. Done (son443): the movies no longer count frames or advance the fake clock (PORTING.md "Pictures and sound").
19. Done for menu, race, car builder (son427, `port.py shots`); other screens not looked at.
20. Music (the stream), movies and multiplayer: nobody has listened, watched or connected yet. Sound effect calls are compared
    (24). Measured only (son439): the real game puts out a steady signal in the menu through our mixer.
21. Done (son495): function-local statics whose constructor reaches the same function again. All guarded statics of the
    x87 objects (66 owner functions), searched by direct calls and address references; `GetTimeBar` and
    `GetLoopTimeController` (inlined everywhere) read by hand; virtual calls not followed. One more besides `GetApp`:
    `GetMemorySys` -> `GetApp` -> `LoadConfigFile` with a saved `LR2.cfg` -> `GetMemorySys`. It needs the heap to be asked
    for before `GetApp`, which today's order does not do; `GetMemorySys` now builds the application first. Forced both
    ways with temporary code (without the fix the heap was built twice).

## Tools

22. `port.py calls`: now pairs by calling function, and calls on stack objects in execution order (son422; not checked against a known
    mispairing). It compares only nearly equal floats (within 0x40 ulps), so a larger difference (a swapped random draw, a contact
    depth) is not listed: compare the records exactly (multiset per function) when the listed calls explain nothing.

## Known x87-only spots / checks recorded

- VC6 one-off (2026-12-21): the sources still build with the preservation VC6 toolchain; reccmp 4545 functions at 100% against 4668 at the fork point (127 lost, 4 gained), all in functions edited with `// PORT:` (list: notes son419). Not fixed; VC6 is no longer a goal.

## Platform layer (steps: PLAN.md)

35. Not checked on SDL's window (op327): chat typing in the
    lobby, the end-of-track message of CD music, minimising, a high-density display.
37. Input (son439), needs a person: play with the real keyboard (menus, name entry, key binding screen, F10, ESC in movies),
    a gamepad (steering, buttons, rumble, the binding screen; the d-pad does nothing, as in the original), two pads, a
    force-feedback wheel (the haptic path has never run), the mouse in full screen.
38. Done (son443): `intro` runs all 1650 frames, equal, with pl_mpeg in our exe (see 27).
36. Done (son449): the 30 s hang limit starts at the launcher's "started pid", not while it waits for a game slot.

40. Done (son494): the resolution changes in a window too (FIXES.md). Looked at under Wine after a change: menus, both
    builders and a race, up to 1024x768 and down to 640x480. Not tried: Windows, a mode larger than the desktop.
41. Full screen at another resolution was looked at only in the menu (son448), not in a race, nor with Alt-Tab.

42. Done (son455): the collision hull reader, `WriteTerrainData` in the file's layout, the pointer casts and written sizes
    (PLATFORMS.md says what is left: Direct3D's `int` interface, the build itself and a check for it).
43. Done (son460): the x86_64 build and its replay check (PLATFORMS.md). Done (son464): every scenario in the replay check,
    with state, pictures and sound buffer controls equal to x86.

## Movies (after the SDL3 audio mixer)

- Done (son445): pl_mpeg behind `platform/Movie.h` (PORTING.md "Movies"). Not checked by ear: sound against picture.
- The original's movie sound may keep playing without the focus (DirectShow); ours does too, not compared.

## Test windows (owner 12-21)

- Done (son449): every headless run of both exes is on a desktop of its own (`port.py` sets `LR2HOOK_HIDDEN_DESKTOP`;
  `=0` shows them). `shots` and `--real-display` stay visible. Checked: all scenarios but boot, x87 `--draws --sound`, and
  the originals' logs equal the earlier visible ones (racer heap addresses aside).

## State comparison (son462)

43. Done (son466): all 49 calls of the out-of-line `Dot` 0x431ef0 (adds z, y, x) looked up in our source. Two were wrong
    (rain: distance before the drops are set up again; top-down race camera: speed), both changed by an earlier grouping
    fix, now `GetLength()` again. Sites where the original inlines the sum are `port_fpgroup.py`'s; `GetLength` is item 30.
44. Done (son466): the original's 959 start-up initialisers computed at 53 bits and in float steps: of those storing to a
    fixed address, two computations differ (`RS_PowerOptimumTime`, the car builder frame), both already handled. Not
    covered: arithmetic inside constructors more than a few calls deep from an initialiser.
45. A thruster's steam culling radius is stack junk in both exes (FIXES.md). If thrusters vanish at a screen edge where the
    original's do not, this is why.
46. Done (son466): harness. `boot` traces no state while a movie plays, so `check` took the silence for a hang after 30 s;
    it now waits 180 s. `check boot` passes (state; draws and sound of `boot` not run).

## Review of the 12-21 code (op328; findings and reasons in REVIEW.md)

50. Done (son469): a failed submit, swapchain or command buffer makes a new GPU device and uploads the textures again from
    their copies (`Recover` in gfx/DeviceSDL.cpp); after ten failed seconds a message says so. Forced with
    `LR2_GFX_LOSE=<present>[:<failures>]`: later frames of `race` and `resolution` are equal to an undisturbed run's. Not
    tried: a real driver reset or removed device, Vulkan, Metal, WebGPU, a loss during a movie or a resolution change.
51. Done (son469): the gate plays `boot` on the SDL backend and wants a picture in movie pictures 60 or 120 (3 s; fails with
    `ShowPicture`'s draw left out). Not whether it is the right picture, nor the Direct3D 8 backend.
52. Done (son469): saves and `LR2.cfg` are written as `<name>.new`, flushed and renamed over the old file
    (`Platform::SaveFile`). Not forced: a real crash or power cut; on other systems the directory is not flushed.
53. Done (son469): the save, `LR2.cfg` and screen shot paths are 1024 bytes. Forced with a 150 character user folder
    (`port_replay.py bossmars`, TEMP long): before, the saved game was not found. Still Windows' 260 characters, unless
    long paths are switched on.
54. Done (son469): a pad plugged in later is opened and the game gets a device for it; a replugged one takes its old
    number. Tested with SDL's virtual pads at the platform layer; not with hardware, nor choosing one in the game's menu.
55. Kept, as the original (son469): the simulation takes its step from the frame time, so a limit changes what it is
    given.
56. Done (son469): both waits end (FIXES.md). The failed `Open` was forced (the game hung at exit, now exits); the missing
    message queue was not.
57. Done for cut-off files (son469, son495). Every read ends in `cFile::ReadRaw` or `ReadCompressed`: a short read now
    zeroes what it did not fill, and a chunk of `GameData.gtc` that is out of range, cut off or inconsistent in
    `Compress.Inf` reads as zeros and fails, as a loose file's read does (forced with temporary code; the real
    `Compress.Inf`'s 2187 chunks all pass). Cut-off movies (6 lengths of one) end in `lr2platformtest`. A texture order
    entry outside the tile table is refused. Not done: a level file with wrong contents is still trusted (counts, sizes,
    the tiles' mip offsets), so zeros can still crash what parses them; a cut-off install was not played. Only matters
    for files that are not the game's own.
58. Measured, left (son469): in `race` the 21 pipelines took 2.8 ms in all, the largest 0.8 ms (D3D12 on this computer, its
    driver's shader cache probably warm). The texture copies are what a lost device is made again from (50).
59. Done (son469): with no menu open, `Selected` names the member the original reads (`cObject`'s radius) and the three
    switches on the open screen (`Screen`) take no case, as before.
60. Partly (son469, son495, son497). `port_asan.py` has cases for the game's own movie code (`movies`) and for saving and
    loading (`saveload`). son495 fixed: a fresh `build-port-asan/` could be built without the sanitizer, so every run was
    "clean". **A clean `port_asan` result from a build folder of unknown age is in doubt: run it again on Windows.**
    Run here with wine64 (son497): `platform`, `movies`, `saveload`, `menu` clean after one fix (the localisation buffer,
    FIXES.md). **Open:** `race` (frame 947, both times), `adventure` (frame 4563) and `demo` (frame 1389) end in a stack
    overflow with no sanitizer report (Wine: `virtual_setup_exception stack overflow`, seen for `race` and `adventure`);
    a 16 MB stack overflows at the same frame in `race`, so something recurses. The x64 build without the sanitizer passes
    all three (`port_replay.py`). Not known whether Windows does it: run `port_asan.py race` there. The use-after-return
    check does not exist on Windows; objects keep a pointer to a description on the stack (`pDesc`) that may be gone.
61. Kept (son469; FIXES.md). The original reads the deleted car too and its camera moves by it: clearing the camera's
    target makes `o.cCamera` differ (`bossmars` frame 2375). Right only while the freed block keeps its contents, so another
    heap must not be put under the game before this is dealt with.

## Full verification before racers2-plus (son471, 2026-12-22; STATUS.md)

62. Done (son474). `cThrusterMobile::InitialiseObject` left the steam points' `m_StartAsleep` unset: nonzero stack junk
    in the Windows builds and the original (asleep; `rng1` draws equal the original's in every frame of `demo`), zero in
    wasm, so 28 more steam points ran and drew from `rng1`. Now 1. Native code was exposed to the same: any compiler change
    could have left zero there. `web_replay.py` now compares `rng1` / `rng3` too.
63. Done (son474). A browser has one display mode, so there is no SCREEN RESOLUTION slider (WEB.md): `web_replay.py`
    refuses `resolution` and `resolutionw`.

## Found with the save fixture (son496, op338, 2026-12-22)

64. Closed (op338), a difference on purpose: `check bossarctic` fails at frame 3508 on both builds (`cSunFlare` m_Visible,
    draws in 8 frames). The original reads an unset stack slot (FIXES.md "Uninitialised memory").
65. Done (op338). `bossmars` on SSE2, frame 1537: denormals in `Matrix::GetMatMul` (PORTING.md "What makes clang's x87
    floats differ").
