# Rollback: the snapshot and re-run experiment

Sizing for rollback netplay (PLAN.md "Portable and Plus", NETWORKING.md option c). An experiment, not a feature (son461,
2026-12-21). Sizes of work are relative (S, M, L), not time estimates.

## Answer

**Snapshotting memory works for the simulation, and no per-class save code is needed to start.** With the game heap and the
game units' `.data` / `.bss` restored, running 30 ticks twice gives bit-equal memory except in drawn-only data, and a race
continued from the re-run state matches the original exe in every compared field of the state trace. The work is not in
saving the state: it is in keeping **presentation** (animation, camera, sound, particles) from being rewound or replayed.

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

| Run (30-tick windows) | State trace against the original | B = C |
| --- | --- | --- |
| `race`, continue from A or C | equal, 3600 frames | 7 of 8 |
| `weapons` (runs as a demo race), C | equal, 3300 | 10 of 11 |
| `fullfire` (two full races, weapons), A and C | equal, 7800 | 7 of 8 |
| `race_dino`, `race_arctic`, `race_mars`, `bossdino`, C | equal | 5 of 5 each |
| `race --set heap` (no `.data` / `.bss`) | **differs** at the first window (random stream) | 0 of 1 |
| `race --skip Render --skip Direct3D` (their statics left out) | equal | 4 of 8 (particles, dust, water) |

- A against B always differs, in 70 to 100 kinds of memory: render objects and their vertex buffers, skeletons and
  animation players, the camera, occlusion, terrain detail, clouds, lightning, water sheets, material animators, the sound
  interface, a visibility bit in object flags, the loop timer, and the **cosmetic** random stream. These are written by the
  per-frame code that a re-run skips. None of the racer fields or the critical random stream differed afterwards.
- The one B / C difference in the full snapshot is `cWeaponCorkScrew`'s trail quads (drawn only). Zero-initialised locals
  (`-ftrivial-auto-var-init=zero`) do not change it. Its source is **not found**: something a re-run reads or writes is
  outside the snapshot.
- Draw and sound calls (`race --draws --sound`): with the test off, the rollback build equals the original. With `--dry`
  (snapshot and restore, nothing re-run) too. With `--cont a`, sound is equal and particle quads differ in 41 frames after
  the last window: **a re-run leaves a trace outside the snapshot**. With `--cont c`, sound calls and draws differ from
  the first window on, as expected while presentation is not re-run: it stays where the restore put it.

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
The CRT's `rand()` is only used by the sound engine.

**Does the state comparison cover all simulation state? No.**
- The harness's state trace has the mode, race state, the two critical generators, and each racer's progress, position,
  rotation, velocity and angular velocity (the cosmetic generators are recorded but not compared). **Missing:** weapons and
  projectiles, loose bricks and pickups, hazards and moving objects, computer drivers' internal state, physics contacts and
  timers, race manager timers. An error there shows only once it moves a car. The trail quads above differed while the
  trace was equal.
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
   hazards), not over memory, which holds pointers and drawn data. Extend the harness trace to the same list first: it is
   useful without any networking.
7. **Keep this test** and run it on every step: with presentation separated, A and B should agree in every byte of the
   snapshot, and `--cont c` should pass `--draws --sound`.

Then the network half itself, which the original never shipped (NETWORKING.md, M-L), including the host-sent seed and
settings.

## Not checked

Real Direct3D or SDL GPU and a real sound device; the music and mixer threads; the x87 build; other platforms; the
adventure world, bonus games, battle mode and split screen; windows longer than 30 ticks, or restores other than to the
window's start; any network code.
