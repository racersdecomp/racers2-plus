# Rollback: the snapshot and re-run test

Groundwork for rollback netplay ([PLUS.md](PLUS.md), [NETWORKING.md](NETWORKING.md) option c). Started as a sizing
experiment (son461, 2026-12-21); since son476 (2026-12-22) the simulation of a race is run again bit for bit with `/netsim`,
apart from drawn data listed below. Netplay is built on it since (NETWORKING.md). Sizes of work are relative (S, M, L), not time estimates.

## Answer

**Snapshot, restore and re-run works by copying memory; no per-class save code is needed.** Two things were wrong, and both
were the simulation looking at the picture, not state missing from the snapshot. `/netsim` switches them off:

| Cause | What diverged | With `/netsim` |
| --- | --- | --- |
| A skeleton's bones are posed only if it was drawn since the last tick (`cSkeleton::PreRenderFunc` sets 0x4000, `cAnimMaster::UpdateObject` reads it) | `cLegoSkeleton`, the `cGeneralMobileFadable` objects on its bones | posed in every tick |
| A water sheet steps only if it was drawn since the last tick (`cWaterSheet::Render` sets `m_NeedsUpdate`) | `cWaterSheet` | steps in every tick |
| Drawing draws from the cosmetic random stream, which ticks use too (water drops, effects) | heights, effects | the stream is put back after each frame's drawing (`AppMainLoop`) |
| Drawing clears the "do not interpolate" flag and stores the position to interpolate from | `OldPosition`, a flag bit of hidden or new objects | the tick does the same, so drawing finds it done; the picture is unchanged |
| `IsVisible` caches a moving object's place in the occlusion map | `Occlusion` of wheels, bricks, cars | emptied after each tick and frame (it is written before every read) |

Without `/netsim` nothing changes: the game equals the original as before. With it the game **differs from the original**
from about the start of the race (bones and water that the original would not have moved, and what draws random numbers
after them), so `/netsim` is for netplay only and every player needs it.

## The test

`python tools/rollback.py [SCENARIO] [--n 30] [--every 300] [--cont a|c]` (headless, SSE2). It builds `-DLR2_ROLLBACK=ON` into
`build-port-rollback/`; without that option nothing of the test is compiled (`port/rollback_test.cpp`, two hooks in
`AppMainLoop`, a caller tag in the heap's unused header word). The tool needs the normal build too (`port.py build`) to name
members.

In a race, every `--every` ticks: snapshot S; let the game play N ticks with drawing and sound; snapshot A; restore S but
keep the recorded input; run the N ticks alone (no drawing, no sound) to B; again to C. Compare A with B and B with C byte
for byte over allocated heap blocks and the data ranges. `--cont a` restores A and goes on; `--cont c` goes on from C.

**`--netsim`** is what netplay needs: our exe with `/netsim` against itself, once with the test off and once with `--cont c`
and `--every` = `--n`, so every tick of the race is run again. The two state traces (every field the harness compares,
[PORTING.md](PORTING.md) "The checks") must be equal bit for bit. `--frame F` names the differing members of one frame.
`--drawn` (or `--without Class.member`) leaves the drawn data below out of both traces, to see what else differs; the
plain `--netsim` run compares it and fails.

## Results (son476)

`--netsim`, 30-tick windows covering the race. "Behind" is the same with `--drawn`.

| Scenario | First differing field (strict) | Behind |
| --- | --- | --- |
| `twoplayer` (split screen) | none | equal |
| `race` | frame 1861 `cWeaponBloodhound::m_ExhaustQuads` | equal |
| `weapons`, `fullfire`, `demo`, `demoweapons` | 2633 bloodhound quads (then `cWeaponSlizer::m_Polys`) | equal |
| `fullrace` | 1501 `cSunFlare::m_Fade` | equal |
| `race_dino` | 1471 `cSunFlare::m_Fade` | equal |
| `race_arctic` | 1621 bloodhound quads | equal |
| `race_mars` | 2401 bloodhound quads | equal |
| `race_xalax` | 2341 slizer polygons | equal |
| `bossmars`, `bossarctic` | 3551 / 3011 `cBonusVortex` funnel and cone, sun flare | equal |
| `bossdino`, `bosscc` | 3671 bloodhound quads / 4331 slizer polygons | equal |
| `giveweapons` | 1501 sun flare; see below | differs |
| `adventure`, `bonus` | no window was taken (not a race): **not tested** | |

Longer re-runs, behind: `race` and `fullfire` with 150 ticks, `fullrace` 90, `demo` 300 — equal. Two runs of the same ticks
(B against C) were equal in all windows but one or two in `weapons`, `fullfire`, `race_dino`, `demo` and `bossdino`: 2 to 4
bytes in one 19568-byte block of `InitCollisionSystem`, the upper halves of 16-bit values, which look like stale stack
contents. Not traced further; it shows in no compared field.

**What still differs, all of it data for drawing:**
- Polygon arrays that a weapon's or the boss vortex's `Render` fills and the objects keep: `cWeaponBloodhound::m_ExhaustQuads`,
  `cWeaponSlizer::m_Polys`, `cWeaponNemesis::m_WhorlQuads` / `m_WhispQuads`, `cBonusVortex::m_Funnel` / `m_Cone`. A tick
  that is not drawn leaves them as they were; the next drawn frame fills them. Making them equal means a change in render
  code (not done).
- `cSunFlare::m_Fade` steps in the tick from `m_Visible`, which `Render` sets by looking from the camera. Only the flare
  reads it.
- `giveweapons` hands out weapons from the harness, outside any tick, so a re-run does not get them and 248 fields differ.
  The crash it ended in (son479) was the harness's: it gave the weapon to the car body instead of the racer. Fixed; the
  re-run now ends without a crash.

## Costs (desktop PC, null Direct3D, stand-in sound)

| | |
| --- | --- |
| Heap arena / allocated in a race | 25 MB / 13 to 19 MB in 2700 to 5300 blocks |
| Game units' `.data` / `.bss` | 1.77 MB (most of it renderer statics) |
| Snapshot, whole arena / restore | 3.0 to 4.6 ms / 3.1 to 4.2 ms |
| Copy of the allocated blocks only | 1.7 to 2.9 ms |
| Changed by one tick, `/netsim` | 19 to 109 kB, in 95 to 250 pages of 4 kB (16 to 70 kB before: water now steps every tick) |
| One tick, re-run | median 0.05 to 0.23 ms, p99 0.24 to 0.57 ms |
| One tick in play | median 0.1 to 0.4 ms, p99 0.3 to 0.7 ms |

Restore, re-run 8 ticks and save once is about 8 to 12 ms of a 33 ms tick on this PC. (Plus keeps the 30 Hz tick at any frame
rate, and what it blends for the pictures in between is not in the snapshot: PLUS.md "High refresh rate".) Slower targets were not measured.

## What netplay still needs

Since this list was written, netplay for up to eight exists (NETWORKING.md "Plus: rollback netplay"): items 1, 2, 3, 8 and 10
are done in `port/netplay.cpp`, 4 in part (re-run ticks start no sounds or force feedback; no event queue). The sizes and
texts below are as estimated before it.

1. **Input** (M): the other players' controls, predicted, put in the existing per-controller history, and a rollback when
   the real ones differ. No live device reads in a tick (controller records with `DoesNotReplay`). Only re-runs with the
   *same* input are tested here.
2. **A snapshot module** (M): what `rollback_test.cpp` does, as game code: a ring of snapshots, the heap (page tracking or
   the whole arena), a list of the statics (by symbol or a linker section, not by unit), recorded input kept apart, and the
   C runtime's random seed. Today only the test build wraps `rand()`; the corkscrew trail draws from it in a tick, so
   netplay needs a generator of the game's own.
3. **Seeds and settings from the host** (S-M): all four generators are seeded from the input frame when first made
   (`Random.cpp`). The cosmetic pair now matters too: it places water drops. `cNetworkControl::LoadingComplete` writes the
   two critical seeds from `m_RandomSeed`, which only the missing receive handler would set (NETWORKING.md). The graphics
   detail level changes the water grids and whether they step (`cWaterSheet`): send it, or force one for netplay.
4. **Effects and sound** (L, the largest): a re-run tick starts sounds, force feedback and particles again, and a restore
   rewinds the sound objects but not the mixer. A tick should queue events with their tick number, played once.
5. **Outside handles** (S-M): nothing is created or destroyed in the OS or on the device during a tick that may be rolled
   back. Not instrumented; no crash seen in these runs.
6. **Threads** (S): the sound stream and mixer threads must not read restored memory. Headless runs have neither.
7. **Windows that must not be rolled back** (S): race start and end, pause, loading (the test drops those).
8. **Desync detection** (M): a per-tick hash over an explicit list (racers, both critical generators, weapons, bricks,
   hazards), not over memory, which holds pointers and drawn data (the six members above).
9. **Camera-dependent code in ticks** (S): `cScriptTrigger::UpdateObject` asks `IsVisible` of the last camera (adventure
   prompts, not a race). The sun flare (above). Others were not searched for beyond what the tests show.
10. **The network half** (M-L), which the original never shipped (NETWORKING.md), and the lobby switching `/netsim` on.
11. **Keep `tools/rollback.py --netsim`** passing, behind the drawn data, on every change to the simulation.

## Not checked

Two machines, or two different cameras or graphics settings, against each other (the test only shows that a tick does not
need the frame before it); real Direct3D or SDL GPU and a real sound device; the music and mixer threads; the x87, x86_64
and web builds; the adventure world, bonus games, battle mode, time attack and `/playas`; restores other than to the
window's start; `/netsim` played by a person.
