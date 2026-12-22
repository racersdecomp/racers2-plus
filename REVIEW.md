# Review of the code written on 2026-12-21

By op328 (Claude Opus 5.6), 2026-12-22. Covered: `platform/`, `gfx/`, the 64-bit and file-reader changes, and the test tools'
blind spots. What was fixed has its own commit; what was not is in [PORT_QUEUE.md](PORT_QUEUE.md) (numbers 50-60).

Later the same day son469 worked through the open findings: their state is in PORT_QUEUE.md, not in the tables here.

## In short

The new code is careful where it was measured against the original, and weak where the harness replaces it: failure paths,
the real devices, 64-bit code outside the two scenarios that were run. The frame comparison is a strong test, but "the gate
passes" said nothing about the SDL backend, the audio device or movies.

The most useful result is a tool: `tools/port_asan.py`, the x64 build under clang's sanitizers. It found the second 64-bit
bug below, a use after free, and half a dozen places in the game's code that worked only by luck.

## Findings, worst first

Fixed

| # | Finding | How it showed |
| --- | --- | --- |
| 1 | x64 crashed in the Mars demo race: `Water Courses.cpp` stepped through an array by `0x3c`, the 32-bit size | ran `port_replay.py demo`; only `menu` and `race` had been run. son464 found and fixed the same bug at the same time |
| 2 | x64 wrote past the animated texture list (`0x80` bytes: 32 pointers became 16), silently: all 40 replay scenarios were equal with it; the material lists had the same fault | address sanitizer, `demo` |
| 3 | The gate never ran the SDL GPU backend, the only one on x64 and other systems | with its draws left out, the old gate had nothing that could fail; the new check does |
| 4 | Collision hull reader (`scFile Read.cpp`): offsets and counts from the file used unchecked, for reading and writing | read; then 564 hulls x 300 corruptions with guard pages: no crash |
| 5 | The front end's 46 car names were read past the end of another array, right only while the linker puts them together | address sanitizer |
| 6 | SDL backend: an unclaimed window gave a silent empty picture; a failed vertex buffer was bound as null; rectangles to lock were not checked; `Reset` kept the old render states; leaks on failure paths | read |
| 7 | Mixer: a NaN volume or pitch indexed outside the filter table | read; platform test |
| 8 | Typed text: the event kept SDL's string, which SDL frees at the next pump | read; platform test |
| 9 | Full screen with the SDL backend stayed on top after Alt-Tab | read; **not tried by hand** |
| 10 | Registry string could come back without an end; appended save paths and a screen shot at the screen's edge overran | read |
| 11 | `.IFL` last line ended one byte past its buffer; a model shares bitmap 9 of 5; lap timers read a dead description; short head names were compared from before their start; the menu ring's angle came from a pointer's bits (at a high address its catch-up loop would not end) | sanitizers |
| 12 | Mouse motion under one pixel was dropped; audio init and quit did not balance | read; the mouse in the platform test |

Not fixed (queue number)

| Finding | |
| --- | --- |
| No recovery from a lost GPU device, and nothing tells the player | 50 |
| A movie that draws nothing passes every automatic check | 51 |
| Saving overwrites in place: a crash then loses the old save too | 52 |
| Save paths over about 87 characters are cut | 53 |
| Gamepads plugged in later are not seen; no frame limit in a window or minimised | 54, 55 |
| Music stream can hang at the end after a failed open (original's) | 56 |
| Leaving a world, the camera reads the deleted car (original's; its movement depends on it, so clearing it is a difference) | 61 |
| Level files and movies are trusted | 57 |
| Texture memory twice, pipelines made at first use | 58 |

## Can the checks pass on broken code?

The code was broken on purpose and the gate run:

| Broken | Before | Now |
| --- | --- | --- |
| Engine torque bonus + 0.001 | fails (frame 948 of `race`) | fails |
| An overlay colour off by one | fails (draw calls) | fails |
| SDL backend draws nothing | not covered | fails |
| Files never closed | **passed** | platform test fails |
| Audio device never started | **passed** | platform test fails |
| Movies draw nothing | **passed** | **still passes** (51) |

Also closed: `port_replay.py` called two empty runs, or runs that never reached the race, equal; `port.py check` ignored
values that only one side had.

Results on the final code: the gate; all 39 scenarios but `boot` equal to the original in state (SSE2); all 40 equal on x64
and x86; the sanitizers clean in 38 (not `boot`, `resolution`), apart from six known index expressions listed in the tool
and the camera of number 61, which is cut in that build. In those 38 there was no float-to-integer overflow and no
oversized shift, two things that ARM and WebAssembly answer differently.

## What stands in the way of other systems

- Windows types in the sound code, `long` sizes and `wchar_t`: listed in [PLATFORMS.md](PLATFORMS.md); nothing new found.
- The music thread is still Win32.
- Sizes written as numbers: the source was searched for byte steps and constant allocation sizes. The ones left hold no
  pointers, but a search by pattern does not prove there are no others.
- Opening a file on a case-sensitive system lists every directory of its path each time (not measured).
- Rollback: nothing found in `platform/` or `gfx/` that blocks it. The snapshot code itself was not reviewed.

## Not reviewed

- The web build, `port/rollback_test.cpp`, the simulation changes in `src/` that other workers made that day, and the
  harness in `hook/` beyond what the checks above exercise.
- The shaders' arithmetic: only that three frames each of `race` and `resolution` differ from D3D8 in at most 23 pixels.
- `third_party/`, SDL itself, `sound_probe.cpp`, the pattern-search tools (`port_fpgroup.py` and others).
- Anything that needs a person: how it sounds, a real gamepad or wheel, Alt-Tab, minimising, a real device loss.

## The code's quality

Good: small files with one job, comments that give the reason and the measurement, honest lists of what was not checked,
no needless layers. The mixer and the replay are the best parts.

Weak: results of SDL calls ignored or only logged; "equal" reported from few scenarios (x64 was called equal after one track);
sizes as numbers left in game code after the 64-bit pass. These are what comes of testing only against an
oracle: what it cannot see was not looked for.
