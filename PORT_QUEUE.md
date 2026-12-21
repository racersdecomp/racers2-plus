# Port: open issues

One line per task. Read "Finding a difference" in [PORTING.md](PORTING.md) first; finish with `python tools/port.py gate` and the
scenario named in the line. Several drifts may share a cause: after each fix run the other drift scenarios again.

## Next, in order (owner 2026-12-21): after the drifts (1-10), before any SDL3 work

23. Strict floating point: switch from x87 to SSE2 as PLAN.md "Floating point and determinism" says (-ffp-contract=off, no -ffast-math, no long double, a bundled correctly rounded float math library). Measure with the gate and every drift scenario; record what moves and why, and do not chase expensive x87-only spots.
24. Picture and sound check, built before the platform layer changes either: per-frame comparison of the draw calls of both exes (see 16), a few real screenshots (menu, race, car builder; see 19), and a log of the sound calls (which sound, start/stop, volume, position) from both exes.

## Drifts from the original (the first different frame)

1. `demo`, `weapons`, `demoweapons`, `fullfire`: frame 2164, r0.angvel. Same attract-mode race in all four. The racers were still equal at 1390-1396, where `calls` shows other bodies with tiny spin differences (the listed 1393 pair is probably two equal bodies swapped).
2. `fullrace`, `giveweapons`: frame 4262, r7 jumps by 2 mm in one frame (looks like a weapon or a hit, not rounding).
3. `race_mars_t1`: frame 2355, r6 position, a jump as in 2.
4. `race_arctic`: frame 2511, r7 position, a jump.
5. `race_arctic_t1`: frame 2620, r2 position, a jump.
   Findings (son420): `calls race_arctic --frame 2511` first showed small float differences from frame 2274 (cWeaponSlizer::UpdateObject sin/cos rounded, the sparks strength of cLegoWheel / cLegoCarBrick::CollisionEffectCallBack summed z,y,x where the original's out-of-line GetLength 0x4403a0 sums x,y,z; both fixed, the first small difference moved to 2445). The jump frames did not move in any of 2-10 (fullrace 4261, mars_t1 2355, arctic 2511, arctic_t1 2620, xalax_t1 2689, xalax 2834, dino 2983, mars 3191, bossdino 3862, demo 2164). Still open: in arctic frame 2445 a body's matrix (m[1][1]) differs by 1 ulp in `StoreCurrentInvI` after `Matrix::operator=(Quaternion)` 0x4a4d30 (our disassembly looks equivalent; maybe bodies mispaired, see 22). A global `GetLength` as x,y,z breaks arctic at 1285: other inlined callers use z,y,x.
6. `race_xalax_t1`: frame 2689.
7. `race_xalax`: frame 2834.
8. `race_dino`: frame 2983.
9. `race_mars`: frame 3191, r3 position.
10. `bossdino`: frame 3862.

## Known differences in single functions (`port_fpgroup.py` lists them)

11. Trig rounding (`F32`): VizConeGeneric 0x502000, VizSphereGeneric 0x502180, VizCylinderGeneric 0x502550, UpdateMapHUDItems 0x497d80, cCarBuilderManager::UpdateCameras 0x469c50, CustomSizeZoom 0x45cd90, cCircularThing::CalcIconPos 0x412ca0.
12. The same in effects and weapons (may explain 2-5): cExplosionHotFragments::Initiate 0x4718d0, cFireWork::Update 0x474e70, cLegoCarBrick::UpdateObject 0x43f9b0, cWeaponIcespikes 0x485d40, cWeaponSlizer::UpdateObject 0x48c060, cWeaponPickupBandRenderer 0x490830.
13. Dot-product orders to check by hand in the disassembly (the labels are unreliable for vectors on the stack): DoObjectToCPCheck 0x4bbb70, cCarAIObject::UpdateObject 0x4560f0, cEffectCameraShaker::Update 0x46fb50, cFireWork::Update 0x474e70, CalcScreenPosOfObject 0x432c30, SetSensorPosition 0x48d8d0.
14. 37 functions have another number of dot products in the two exes (inlining), so the tool cannot compare them: check those that run in a race.
15. `cMenuBox::SetUpMenuBoxOverlays`: positions 0.199999958 in the original, 0.199999988 in ours (menu, frame 674); cosmetic.

## Coverage

16. The front end is barely compared: trace the menu state, or hash the draw calls of each frame in `hook/nulld3d8.cpp`.
17. Never run on our exe: `race_*_t2`, `fullrace_end`. Run them and add what differs here.
18. `boot` (start-up with the movies) differs in the random generators at frame 259 and takes 112 s: find out whether the wall-clock movies make it unrepeatable (run the original twice), or fix it.
19. Pictures: compare a few screens (menu, race, car builder) of both exes on the real display.
20. Sound, music, movies and multiplayer: nobody has listened, watched or connected yet.
21. Function-local statics whose constructor reaches the same function again (as `cApplication::GetApp` did): read the other singletons (`grep "static c.*;"`).

## Tools

22. `port.py calls`: pairing by address order only helps calls on heap objects; methods on stack temporaries (`Vector::operator*=(Matrix const&)` in 1, frame 1395) still pair in the wrong order and show as a false lead. Pair those by return site instead (needs the caller's function in both exes).

## Known x87-only spots / checks recorded

- VC6 one-off (2026-12-21): the sources still build with the preservation VC6 toolchain; reccmp 4545 functions at 100% against 4668 at the fork point (127 lost, 4 gained), all in functions edited with `// PORT:` (list: notes son419). Not fixed; VC6 is no longer a goal.
