# Rollback: the snapshot and re-run experiment

Sizing for rollback netplay (PLAN.md "Portable and Plus", NETWORKING.md option c). An experiment, not a feature (son461,
2026-12-21). Sizes of work are relative (S, M, L), not time estimates.

## Answer

**Snapshotting memory works for the simulation, and no per-class save code is needed to start.** With the game heap, the
game units' `.data` / `.bss` and the C runtime's random seed restored, running 30 ticks twice gives bit-equal memory
(one 2-byte exception below). The work is not in saving the state: it is in keeping **presentation** (animation, camera,
sound, particles) from being rewound, replayed or skipped. A race continued from re-run state is **not** equal to the
original: objects posed by per-frame animation lag behind (son466, with every game object compared).

## The test

`python tools/rollback.py [SCENARIO] [--n 30] [--every 300] [--cont a|c] [--set heap] [--skip UNIT] [--dry]` (headless,
SSE2). It builds `-DLR2_ROLLBACK=ON` into `build-port-rollback/`; without that option nothing of the test is compiled
(`port/rollback_test.cpp`, two hooks in `AppMainLoop`, a caller tag in the heap's unused header word).

In a race (also the demo race), every `--every` ticks: snapshot S; let the game play N ticks with rendering and sound;
snapshot A; restore S but keep the recorded input; run the N ticks alone (no render, no sound) to B; again to C.
Compare A with B and B with C byte for byte over allocated heap blocks and the data ranges, and name each difference by
the block's vtable or allocating function, or by symbol. `--cont a` restores A and goes on; `--cont c` goes on from C.
The usual comparison with the original runs at the same time.

## Results

son466 (2026-12-22), state trace with every game object (son462). `cont a`: go on from the normal play's state, so the
test should leave no trace. `cont c`: go on from the re-run state.

| Run (30-tick windows) | State trace against the original | B = C |
| --- | --- | --- |
| `race`, `weapons`, `fullfire`, A, with `--draws --sound` | equal, draws and sound too | 26 of 26 |
| `race_dino`, `race_arctic`, `race_mars`, A | equal | 7 of 7 each |
| `bossdino`, A | equal | 6 of 7 |
| `race`, `weapons`, `fullfire`, `race_dino`, `race_arctic`, `race_mars`, `bossdino`, C | **differs** after the first window | 1 of 1 each |
| `race --set heap` (no `.data` / `.bss`) | **differs** at the first window (random stream) | 0 of 1 |
| `race --skip Render --skip Direct3D` (their statics left out), C | **differs**, as with C above | 0 of 1 |

- **C differs in what the per-frame code advances**: `cLegoSkeleton` poses, the `cGeneralMobileFadable` objects that move
  with them (position and rotation) and, in some tracks, `cWaterSheet` counters. Racers and the critical random stream
  are equal in that frame. Whether anything collides with those mobiles was not checked: if so, their animation is
  simulation and belongs in the tick. The run stops at the first differing frame, so later windows are not measured.
- A against B always differs, in 45 to 100 kinds of memory: render objects and their vertex buffers, skeletons and
  animation players, the camera, occlusion, terrain detail, clouds, lightning, water sheets, material animators, the sound
  interface, a visibility bit in object flags, the loop timer, and the **cosmetic** random stream.
- **The C runtime's `rand()` is state** (son466). `cWeaponCorkScrew::UpdateEngineEffect` sizes the trail quads with it,
  inside a tick. Its seed is outside the game's memory, so two re-runs drew different trails, and a restore left the seed
  advanced: the two differences son461 found (trail quads B against C; 41 frames of quads under `--draws`). The rollback
  build now wraps `rand()` with the same generator and saves its seed with the snapshot, and logs each caller: the
  corkscrew was the only one in these runs (the sound engine also calls it, not reached with the stand-in sound).
  A netplay build needs the same: a generator of the game's own, or one for effects apart from anything that must match.
- `bossdino` A, second window: 2 bytes differ between B and C in a block of `InitCollisionSystem`; not traced.
- With the test off, the rollback build equals the original.

## Costs (desktop PC, null Direct3D, stand-in sound)

| | |
| --- | --- |
| Heap arena / allocated in a race | 25 MB / 18 to 19 MB in 4700 to 5300 blocks |
| Game units' `.data` / `.bss` | 1.77 MB (1.45 MB of it in Render and Direct3D units: `g_display` 0.8 MB, `g_dynamicData` 0.4 MB) |
| Snapshot, whole arena / restore | 3 to 5 ms / 3 to 5 ms (allocated blocks only: 2 to 3 ms) |
| Changed by one tick | 16 to 70 kB, in 160 to 240 pages of 4 kB; `.data` / `.bss` under 1 kB |
| Changed by 30 ticks | 30 to 95 kB, in 170 to 250 pages |
| One tick, re-run | median 0.05 to 0.17 ms, p99 0.2 to 0.6 ms |
| One tick in play | median 0.1 to 0.45 ms, p99 0.3 to 0.7 ms |

At 30 ticks a second, the crudest form (restore the arena, re-run 8 ticks, save once) is about 9 to 10 ms of a 33 ms tick on
this PC: affordable there, without any clever tracking. Slower targets (browser, Steam Deck) were not measured. Copying only
changed pages would be under 1 MB a tick (estimate from the page counts; not built).

## The two questions

**Can the clock-seeded random stream reach the simulation? Yes, through the seed.** All four generators are seeded from the
input frame when first constructed (`Random.cpp:15`, `:24`; 1 in the harness runs). The critical pair drives the computer
drivers and weapons; `cGameManager::LoadTrack` takes the race's critical seed from wherever the stream stands, and
`ReinitialiseObjectsAndManagers` puts it back at each restart. So it depends on the machine's history. On one machine a
snapshot covers it (`.bss`). Between machines the host must send it: `cNetworkControl::LoadingComplete` already writes the
two seeds, from `m_RandomSeed`, which only the missing receive handler would set (NETWORKING.md). The cosmetic pair
(`m_Float1`, `m_Int1`) is drawn by rendering and by effects in ticks; the draws looked at set particles, textures, faces
and force feedback. That none reaches physics is **not proven** (not traced: the sea and water users, scripted actors).
The CRT's `rand()` (seed 1, never set) is used by the sound engine and the corkscrew trail (above).

**Does the state comparison cover all simulation state? No.**
- The harness's state trace has the mode, race state, the two critical generators, each racer's progress and motion, and
  (since son462) a count and hash of every game object's members by class (PORTING.md "The checks"). Not in it: file
  statics, the C runtime (the `rand()` seed), sound and renderer internals.
- The experiment's memory comparison is wider, but leaves out: the platform layer's, `gfx/`'s, SDL's, the C runtime's and
  the third-party libraries' memory; memory owned by Direct3D or the mixer; free heap blocks; stacks; the floating-point
  control word.

## What breaks, or would

1. **Presentation is rewound.** Restoring memory rewinds animation, camera and sound bookkeeping that only per-frame code
   advances. The mixer is not rewound, so the game's sound objects and what is playing disagree.
2. **Events repeat.** A re-run tick starts sounds, force feedback and effects again (here they went to stand-ins).
3. **Statics are state.** Heap alone desyncs at once.
4. **Outside handles.** A sound buffer, texture or file made or freed inside a window leaves a dangling pointer or a leak
   after a restore. No crash in these runs; not instrumented, so not known to be rare.
5. **Threads.** The sound stream thread and the mixer's thread may touch restored memory. Headless runs have neither.
6. **Live reads.** Controller records with `DoesNotReplay` poll the device inside a tick.
7. **Race end, pause and loading** change far more than a tick does; a window must not cross them (the test drops those).

## Recommended design

Keep the memory snapshot; do not write per-class serialisation (about 90 classes, and every omission a silent desync).

1. **One arena for what a tick can change** (S-M): allocate it so the pages written can be tracked (`MEM_WRITE_WATCH`,
   `mprotect`; WebAssembly has neither, so compare pages or copy all). Keep a ring of per-tick page copies.
2. **Collect the simulation's statics** (M): a linker section, or a generated list of symbols. Exclude by symbol, not by
   unit: leaving out whole renderer units broke re-run determinism for particles.
3. **Separate presentation** (L, the main work): a tick must not start sounds or effects directly but queue events with
   their tick number, played once when that tick is first run; animation, camera and sound bookkeeping live outside the
   snapshot (a second arena), or are recomputed from simulation state. The loop refactor planned for the web build is the
   place.
4. **Defer outside resources** (S-M): nothing is created or destroyed in the OS or on the device during a tick that may be
   rolled back.
5. **Input** (S-M): predicted remote input in the existing per-controller history, rolled back on mismatch; no live reads
   in a tick.
6. **Desync detection** (M): a per-tick hash over an explicit list (racers, both critical generators, weapons, bricks,
   hazards), not over memory, which holds pointers and drawn data. The harness trace now compares these objects (son462), which is
   useful without any networking.
7. **Keep this test** and run it on every step: with presentation separated, A and B should agree in every byte of the
   snapshot, and `--cont c` should pass `--draws --sound`.

Then the network half itself, which the original never shipped (NETWORKING.md, M-L), including the host-sent seed and
settings.

## Not checked

Real Direct3D or SDL GPU and a real sound device; the music and mixer threads; the x87 build; other platforms; the
adventure world, bonus games, battle mode and split screen; windows longer than 30 ticks, or restores other than to the
window's start; any network code.
