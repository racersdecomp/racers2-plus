# Port: open issues

One line per task. Read "Finding a difference" in [PORTING.md](PORTING.md) first; finish with `python tools/port.py gate` and the
scenario named in the line. Several drifts may share a cause: after each fix run the other drift scenarios again.

## Next, in order (owner 2026-12-21): after the drifts (1-10), before any SDL3 work

24. Picture and sound check, built before the platform layer changes either: per-frame comparison of the draw calls of both exes (see 16), a few real screenshots (menu, race, car builder; see 19), and a log of the sound calls (which sound, start/stop, volume, position) from both exes.

## Drifts from the original (the first different frame)

None open: items 1-10 are fixed (son422: argument order of random draws, the dot order in `scOBox::Overlap`; son423: the dot
order of the tornado's racer distance, which was 6, 7 and 8).

## SSE2 build: drifts left after item 23 (x87 passes all of these)

26. Last-digit drifts, first different frame: race_arctic 1611, race_dino_t1 1750, race 1854, race_arctic_t2 2266,
    race_xalax 2391, bossmars 3134, race_arctic_t1 3258, bossdino 4962, demo / demoweapons / fullfire 5730, fullrace_end 7595.
    Causes not found. In `race` the first differing floats `port.py calls` lists are cosmetic (skid and minifig values, the
    camera at frame 1539), which hides where the physics starts to differ: function-level tests (the original's inputs and
    outputs of a function replayed on ours) look necessary. Candidates: arithmetic with double constants or variables (rounded
    to float by each x87 operation, not by SSE2), trig results the original kept unrounded in a variable (`float s = sinf(a)`;
    changing those in `maths.cpp` and `BuildRotationMatrix` moved no drift frame), int to float above 2^24, static initialisers
    (53-bit in the original).

## Known differences in single functions (`port_fpgroup.py` lists them)

11. Trig rounding (`F32`): VizConeGeneric 0x502000, VizSphereGeneric 0x502180, VizCylinderGeneric 0x502550, UpdateMapHUDItems 0x497d80, cCarBuilderManager::UpdateCameras 0x469c50, CustomSizeZoom 0x45cd90, cCircularThing::CalcIconPos 0x412ca0.
12. The same in effects and weapons: cExplosionHotFragments::Initiate 0x4718d0, cFireWork::Update 0x474e70, cLegoCarBrick::UpdateObject 0x43f9b0, cWeaponIcespikes 0x485d40, cWeaponSlizer::UpdateObject 0x48c060, cWeaponPickupBandRenderer 0x490830.
13. Dot-product orders to check by hand in the disassembly (the labels are unreliable for vectors on the stack): DoObjectToCPCheck 0x4bbb70, cCarAIObject::UpdateObject 0x4560f0, cEffectCameraShaker::Update 0x46fb50, cFireWork::Update 0x474e70, CalcScreenPosOfObject 0x432c30, SetSensorPosition 0x48d8d0.
14. 37 functions have another number of dot products in the two exes (inlining), so the tool cannot compare them: check those that run in a race.
15. `cMenuBox::SetUpMenuBoxOverlays`: positions 0.199999958 in the original, 0.199999988 in ours (menu, frame 674); cosmetic.

## Coverage

25. Argument and operand order: searched with `tools/port_argorder.py` (son423); found and fixed one more (cloud positions,
    cosmetic stream). Not seen by the tool: const methods that change something, constructors with side effects. Its `--one`
    list was judged by the callee names, not read line by line.

16. The front end is barely compared: trace the menu state, or hash the draw calls of each frame in `hook/nulld3d8.cpp`.
18. `boot` (start-up with the movies) differs in the random generators at frame 259 and takes 112 s: find out whether the wall-clock movies make it unrepeatable (run the original twice), or fix it.
27. `intro` is flaky in both builds (frame 141): waits on another thread advance the fake clock by a wall-clock amount
    (`sleeps` in tap.log differ from run to run). Make the harness count such waits the same way.
19. Pictures: compare a few screens (menu, race, car builder) of both exes on the real display.
20. Sound, music, movies and multiplayer: nobody has listened, watched or connected yet.
21. Function-local statics whose constructor reaches the same function again (as `cApplication::GetApp` did): read the other singletons (`grep "static c.*;"`).

## Tools

22. `port.py calls`: now pairs by calling function, and calls on stack objects in execution order (son422; not checked against a known
    mispairing). It compares only nearly equal floats (within 0x40 ulps), so a larger difference (a swapped random draw, a contact
    depth) is not listed: compare the records exactly (multiset per function) when the listed calls explain nothing.

## Known x87-only spots / checks recorded

- VC6 one-off (2026-12-21): the sources still build with the preservation VC6 toolchain; reccmp 4545 functions at 100% against 4668 at the fork point (127 lost, 4 gained), all in functions edited with `// PORT:` (list: notes son419). Not fixed; VC6 is no longer a goal.
