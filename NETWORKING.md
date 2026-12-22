# Networking: what the original really has, and the options

Investigation only (son438, 2026-12-21); no code changed, nothing run or connected. Claims cite `src/` lines or addresses
of the retail exe (SHA-256 `074899f5...`, the reccmp target). **UNVERIFIED** marks what the code or binary did not confirm. Line numbers are as of commit `bc7b4a0b5`.
Short names: `Network.cpp`, `PC Network.cpp` = `src/Engine/Networking/`; `Network Control.cpp` = `src/Game Code/Network/`.

## Answer: is there multiplayer?

**No working network multiplayer ships. About half of it is there, and no menu reaches that half.** The owner's recollection
is right. The "half" is not simply send or receive: the whole engine layer (both directions) and the game's **sending**
side are present; the game's **receiving** side is absent.

| Piece | State |
| --- | --- |
| Engine layer: DirectPlay 8 session, send, receive queue, input exchange | present, **both directions** |
| Menus: network, host, session list, lobby, chat display | present |
| Game side that sends: name, car, minifig, race start, requests, drop, finish | present |
| Lobby and pre-race state machine | present, but stops where it needs a reply |
| **Game message handler** (chat, name, car, race start, ready, finished...) | **absent** |
| **Network start-up** (`cNetworkManager::Initialise`) | present, **never called** |
| **Enabling the "Network" menu row** | **never done** |
| **Menu that contains that row** | **never opened** |

Evidence, from the retail binary (a byte and disassembly scan of its own, not only our source):

- `Initialise` (0x4b1550) has no direct caller; its only reference is its vtable slot (0x535be8). The object (0x654768) is
  referenced by its constructor, the two DirectPlay callbacks and `gpNetworkManager` alone, and no call through that pointer
  uses slot 0. Slots for shutdown, device and provider listing and selection are never used either. So no DirectPlay object
  is ever created.
- `Initialise`'s second argument is the only way a game message handler gets installed (`PC Network.cpp:146-155`). The engine
  hands every game message (type >= 0) to it (`Network.cpp:249-259`). With no call there is no handler, and no function in
  the game's network unit consumes messages.
- State that only a receive handler could write is never written: the shared random seed `m_RandomSeed` (one read at
  `Network Control.cpp:707`; the only access to offset 0x2b08 in `.text`), the input delay `m_FrameOffset` (only set to 0,
  `Control Generic.cpp:62`), racers' `m_NetworkID` (only -1) and the "driven by the network" control type (compared, never
  set). Server state "loading" (3), "racing" (7) and client states 5 and 9 are assigned nowhere, so after START RACE the
  host waits forever and a race can never be reported finished.
- The "Network" row is greyed unless the network control object's state is 7 (`Menu.cpp:1149`); nothing sets it.
- The multiplayer menu (type 3: split screen / network) is never opened: none of the 55 `PushMenu` call sites passes 3 as a
  constant, and no source call passes it at all. The main menu's two-player item opens split screen directly (`Menu.cpp:2301-2307`).
- No command-line switch for networking exists. DirectPlay "lobby launch" cannot work either: the lobby object is made
  inside `Initialise`.

The second exe in the local install (SHA-256 `f588662763bb...`, another build) also never calls its `Initialise`. Other
releases, demos and patches: **UNVERIFIED** (none examined).

### Can a player reach it?

Not by any game input, option or file. Only by patching memory: our hook harness (`hook/hookmain.cpp`, `LR2HOOK_NETMENU`;
`tools/attic/netpair.sh`) calls `Initialise` with guessed sizes, selects TCP/IP, writes the state 7 and repoints the
two-player item to the multiplayer menu. Worker net1 (lr2 notes, 2026-11-23) ran two original instances that way on one
machine: host and join worked, the client reached the lobby; the host never showed the joiner's name and START RACE did
nothing. Discovery failed in about half of the pairs.

### Could a full game ever have run?

Not with these binaries. Our headers record that the PS2 build names `cNetworkControl::MessageHandler`, `ReceiveCarData`,
`ReceiveMinifigData`, `ReceiveName` and packet types for them (`Network Control.h:94-96,227-230`), with no code on PC; the
PS2 `cNetworkManager` is 34 empty stubs (`Network.h:11-17`). So a receiving half existed in the source at some point.
Whether it ever worked in a development build is **UNVERIFIED**; it cannot be recovered from the PC binary, only written
again.

## How the present half is built

### API and transport
DirectPlay 8 peer (`IDirectPlay8Peer`, `PC Network.cpp:168-181`); no sockets of its own. Service providers are whatever
DirectPlay lists: TCP/IP, IPX, serial, modem (`PC Network.cpp:335-400`). Application GUID at `PC Network.cpp:52`.
`dplay8.h` is Windows-only, so Linux, macOS and the browser must replace or stub this layer whatever is decided.

### Setup and discovery
- Host: a session named after the first three letters of the profile name, "xxx's Game" (`Network Control.cpp:116-133`),
  no session flags, so no host migration (`PC Network.cpp:513-547`).
- Join: `EnumHosts` with an address holding only the provider (`PC Network.cpp:434-447`), restarted every 5 s
  (`Network Control.cpp:336-344`); at most 5 sessions listed. For TCP/IP that is **LAN broadcast only**:
  `SelectServiceProvider` reads the values it is given and never adds them to the address (`PC Network.cpp:488-508`), and
  there is no address entry screen.
- Lobby: each joiner sends name (0x1c bytes), car (0x2fc) and minifig (0x18) (`Network Control.cpp:369-384,432-464`).
- Start: host sends 0x15, later race settings, grid order, start delay and a time value (0xbc bytes,
  `Network Control.cpp:506-581`); then "loading complete" from everyone and a sync pulse (`:701-728`).

### Topology
A DirectPlay peer session (every pair connected), used mostly as a star: a client sends input to the host only
(`Network.cpp:904-918`), the host relays it to all (`Network.cpp:987-1014`). Re-requests of lost frames go **directly** to
the player who owns the input (`Network.cpp:963-984`), so peers must reach each other.

### What is sent, how often, how big
Every packet has an 8-byte header: size, byte-sum checksum, send id (`Network.cpp:23-27,474-486`). The checksum is never
checked on receipt.

| Packet | Payload | When | Delivery |
| --- | --- | --- | --- |
| input (-100): type, player, 4 bytes of controls, frame | 16 bytes | every input frame, per player | unreliable, sequential |
| input request (-1000) | 8 bytes | after 90 ms of waiting | unreliable |
| player id (-1, -10) | 12 bytes | on join | reliable |
| chat | 0x34 bytes | on Enter | unreliable (flags 0x4a) |
| lobby and race messages | 8 to 0x2fc bytes | events | reliable |

The control bytes are two signed axes and two button bytes. Rate: 30 per second (`Load World.h:173-176`, one physics tick
per input frame, `:140`). With N players a client sends 30 packets/s; the host sends 30·N·(N-1): 60/s for 2 players,
1680/s for 8, about 40 kB/s of game bytes and 87 kB/s with IP and UDP headers. DirectPlay's own framing and coalescing:
**UNVERIFIED**.

### Is it input lockstep?
**Yes, delay-based input lockstep** (verified in code, never run in a race).
- Each machine simulates every car, computer drivers included. No positions or car states are ever sent.
- Input sampled for frame f is used at frame f - `m_FrameOffset` (`Control Generic.cpp:367-379`).
- A frame whose remote input has not arrived stops the game until it does (`Control Generic.cpp:347-350`,
  `Network.cpp:1057-1113`); the host also stops when a client falls behind by more than the delay (`Network.cpp:944-947`).
- Start delay is meant to be 5 frames plus measured latency (`Network Control.cpp:545-558`). The latency term divides what
  look like seconds by milliseconds, so it would always be 5 frames (167 ms) (**UNVERIFIED**: the receiver that would apply
  it is missing).

Authority: the host decides player ids, race settings, grid order, seed, start time and the frame at which a dropped car
goes to the computer. **Nothing is authoritative about the simulation, and there is no desync detection** (no state hash
anywhere).

### Latency, loss, drops, late joins
- **Latency:** fixed input delay, then stalls. No prediction, no adaptive delay.
- **Loss:** input packets are not retransmitted by DirectPlay; a missing frame is re-requested one at a time after 90 ms,
  so every lost packet that matters is a visible hitch.
- **Stall:** a busy loop with no timeout and no window messages (`Network.cpp:1076-1082`); only DirectPlay dropping the
  player ends it.
- **Player drop:** the host sends the last frame received plus the delay; at that frame the car becomes a computer car
  (`Network Control.cpp:104-113,230-245`). The receiving side of that message is missing.
- **Host drop:** no migration ("Asked to become the new host" is only printed). In the lobby the client leaves after 2 s;
  in a race all network cars become computer cars and the client quits (`Network Control.cpp:611-633`).
- **Late join:** none. The host can refuse queries and connects (`Network.cpp:181-185`), and there is no way to transfer a
  running race.

### Players and modes
Up to 8 (`m_Players[8]`, `Network Control.h:213`; `m_Ids[8]` in the start message), one per machine. Host menu: arcade
race, league (up to 10 races), battle. The DirectPlay player limit comes from the `Initialise` call that does not exist.
Chat lines are 18 characters.

### Latent faults in the present half
A full revival would hit at least these (read, not run): the session-list lock stays held on an error path
(`Network.cpp:218-225`); the locks are plain `volatile` test-and-set across threads; a new player's drop frame is reset in
slot `n` instead of the new slot (`Network Control.cpp:655-656`, as the original); the delay units above; the stall loop;
network races do not set the catch-up option, laps or racer setup locally (`Secondaries.cpp:1016-1062`), so the missing
handler had to.

## What the simulation depends on

| Dependency | State |
| --- | --- |
| Frame rate | Simulation is a fixed 30 Hz step, separate from rendering (`Object Control.cpp:521-600`, main loop `:620-640`); input is indexed by tick (`Platform Support.cpp:23-28`). Good for any model. That no render-rate code writes simulation state: **UNVERIFIED**. |
| Random numbers | A "critical" stream, reseeded per race from a settable seed (`Game Control.cpp:643-646,1079-1081`, `Network Control.cpp:706-709`), and a cosmetic stream plus `rand()` seeded from the clock (`Random.cpp:15`) that are not shared. The cosmetic uses looked at in weapons, wheels and cars are visual or force feedback; that none reaches the simulation is **UNVERIFIED**. |
| Floats | Lockstep needs bit-equal results on every machine for the whole race. |
| Local settings | Catch-up (depends on the local option), mirror-steering cheat (applied to all input read, `Control Generic.cpp:386-396`), other cheats, leftover state from earlier races. All must be fixed by the host. |
| Version and data | No version or data check when joining. |

### What strict IEEE buys
- **Buys:** the same build fed the same inputs and seed computes the same state; the SSE2 build has no x87 precision modes,
  and CORE-MATH removes CRT and libm differences. That is the precondition for lockstep and rollback, and for replays.
- **Does not buy:** agreement with the original exe (x87; SSE2 matches its game state in the tested scenarios, not proven
  for all input); identical results on ARM or other compilers (x86_64, native Linux and WebAssembly are equal in the scenarios; STATUS.md);
  protection from uninitialised memory, iteration order, unshared random streams or local settings. A per-tick state hash
  is needed to find these.

## Options

Sizes are relative (S, M, L, XL), not time estimates. All network options first need the **missing half written**
(M to L): start-up call, menu route, the message handler for types 1, 2, 3, 4, 0xc, 0xe, 0x15, 0x16, 0x17, 0x19, 0x1b,
0x1c, 0x1e, 0x29, race setup for remote racers, seed and delay, post-race flow. It is new code designed from the sending
side, with no original behaviour to compare against.

| Option | Cost | Risk | Needs from the engine |
| --- | --- | --- | --- |
| **0. As shipped**: no network play; DirectPlay compiled out behind the platform layer | S | none | a stub `cNetworkManager` |
| **a. Original model over plain sockets** | M-L plus the missing half | desyncs; hitches on loss; full mesh or added relaying | UDP layer with a reliable channel replacing the 34 virtuals; host-fixed settings; state hash |
| **b. Same model, better transport and NAT traversal** | L (a plus) | NAT and relay need a server someone runs; still stalls on latency | star through the host; last N inputs in every packet; adjustable delay; join by address or code; optional relay |
| **c. Rollback** | XL | highest: missed state gives silent desyncs; weapons and effects replayed wrongly | save, restore and silently re-run the simulation |
| **d. State sync with a host** | L-XL | visible corrections on cars and weapons; most new protocol | remote cars driven by snapshots; replicated weapons, pickups, hazards, race progress |

**(a) Playing against the original exe: not feasible.** The original cannot run a network race at all. It would take
injected code on the original side that supplies the missing half, and our port speaking DirectPlay 8's wire protocol (not
assessed; on Windows the real DirectPlay could be kept for it), and matching x87 results (the x87 build). It would be a
two-sided mod with nobody to be compatible with. Dropping wire compatibility frees the packet format.

**(c) What rollback takes here.** The state is spread over pointer-linked objects (87 direct subclasses of `cObject`, plus
managers, the physics and collision structures, AI, weapons, random generators, function-local statics) with no
serialisation anywhere. Two routes: put the whole simulation in its own memory arena and snapshot it (needs simulation
allocations separated from renderer, sound and file handles, and every global found), or write save/restore per class
(large, and each omission is a desync). Both need sound, particles, force feedback and HUD made safe to re-run, and a
simulation step that runs several times per frame. State size and step cost: measured since, under "Rollback" below.

**(d)** avoids determinism across machines, which helps if 64-bit, ARM and browser players must mix. The ghost-car overlay
(`Lego Racer.cpp:923`) shows position playback exists, but it is not a network protocol.

If network play is wanted, a sensible order is b (build on a's socket layer, with the state hash from the start), measure
desyncs across platforms, and choose d only if they cannot be fixed. Rollback later only if play over the internet with b
feels bad.

## Where "portable" ends and "plus" begins

Rule: **portable = what the shipped game lets a player do, on a modern stack.** Anything a player could not do in the
retail game is plus.

| Portable | Plus |
| --- | --- |
| Split screen (the shipped multiplayer) | **Any network play**, LAN or internet, finishing the hidden half included |
| Network menu unreachable, as shipped; DirectPlay stubbed, source kept | Join by address, relay, matchmaking, more than the original modes |
| SDL3 window, input, gamepads, audio; saves; Windows, Linux, macOS, Steam Deck, browser | Widescreen layout, higher frame rate by interpolation, new options |
| Parity with the original: pictures, sound, physics | Mods, new tracks and cars, tools |
| Fixing crashes that modern systems expose | Changes to gameplay or balance |

So networking is **not a blocker and not part of portable**. The one thing worth doing in portable: keep the simulation
deterministic (fixed step, seeded critical stream, no new clock dependence), which plus networking will rely on.

The alternative is a "restored" tier between the two: finish LAN play with the original menus, as the game evidently
intended. It costs the missing half plus a transport and has no original behaviour to test against.

## Rollback: the snapshot and re-run experiment

Sizing for rollback netplay (option c above). An experiment, not a feature (son461,
2026-12-21). Sizes of work are relative (S, M, L), not time estimates.

### Answer

**Snapshotting memory works for the simulation, and no per-class save code is needed to start.** With the game heap, the
game units' `.data` / `.bss` and the C runtime's random seed restored, running 30 ticks twice gives bit-equal memory
(one 2-byte exception below). The work is not in saving the state: it is in keeping **presentation** (animation, camera,
sound, particles) from being rewound, replayed or skipped. A race continued from re-run state is **not** equal to the
original: objects posed by per-frame animation lag behind (son466, with every game object compared).

### The test

`python tools/rollback.py [SCENARIO] [--n 30] [--every 300] [--cont a|c] [--set heap] [--skip UNIT] [--dry]` (headless,
SSE2). It builds `-DLR2_ROLLBACK=ON` into `build-port-rollback/`; without that option nothing of the test is compiled
(`port/rollback_test.cpp`, two hooks in `AppMainLoop`, a caller tag in the heap's unused header word).

In a race (also the demo race), every `--every` ticks: snapshot S; let the game play N ticks with rendering and sound;
snapshot A; restore S but keep the recorded input; run the N ticks alone (no render, no sound) to B; again to C.
Compare A with B and B with C byte for byte over allocated heap blocks and the data ranges, and name each difference by
the block's vtable or allocating function, or by symbol. `--cont a` restores A and goes on; `--cont c` goes on from C.
The usual comparison with the original runs at the same time.

### Results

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

### Costs (desktop PC, null Direct3D, stand-in sound)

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

### The two questions

**Can the clock-seeded random stream reach the simulation? Yes, through the seed.** All four generators are seeded from the
input frame when first constructed (`Random.cpp:15`, `:24`; 1 in the harness runs). The critical pair drives the computer
drivers and weapons; `cGameManager::LoadTrack` takes the race's critical seed from wherever the stream stands, and
`ReinitialiseObjectsAndManagers` puts it back at each restart. So it depends on the machine's history. On one machine a
snapshot covers it (`.bss`). Between machines the host must send it: `cNetworkControl::LoadingComplete` already writes the
two seeds, from `m_RandomSeed`, which only the missing receive handler would set (above). The cosmetic pair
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

### What breaks, or would

1. **Presentation is rewound.** Restoring memory rewinds animation, camera and sound bookkeeping that only per-frame code
   advances. The mixer is not rewound, so the game's sound objects and what is playing disagree.
2. **Events repeat.** A re-run tick starts sounds, force feedback and effects again (here they went to stand-ins).
3. **Statics are state.** Heap alone desyncs at once.
4. **Outside handles.** A sound buffer, texture or file made or freed inside a window leaves a dangling pointer or a leak
   after a restore. No crash in these runs; not instrumented, so not known to be rare.
5. **Threads.** The sound stream thread and the mixer's thread may touch restored memory. Headless runs have neither.
6. **Live reads.** Controller records with `DoesNotReplay` poll the device inside a tick.
7. **Race end, pause and loading** change far more than a tick does; a window must not cross them (the test drops those).

### Recommended design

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

Then the network half itself, which the original never shipped (above, M-L), including the host-sent seed and
settings.

### Not checked

Real Direct3D or SDL GPU and a real sound device; the music and mixer threads; the x87 build; other platforms; the
adventure world, bonus games, battle mode and split screen; windows longer than 30 ticks, or restores other than to the
window's start; any network code.
