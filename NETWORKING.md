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

## Plus: rollback netplay

Two to eight players, peer to peer, no server, **on Windows and Linux and between them**. Every machine runs the whole race
and shows its own player on the whole screen; only the 4-byte controls of each tick travel, over UDP, from everybody to
everybody. A tick for which somebody's controls are missing runs with the last ones that arrived; a wrong guess puts the memory
back and runs the ticks again, at most 8 behind (beyond that the side that is ahead waits). Every datagram repeats all
controls not yet acknowledged, so a lost one costs nothing more than lateness. Each confirmed tick's hash (random
generators, racers, physical objects) is compared.

| File | What |
| --- | --- |
| `port/netplay.cpp` | the race: start, lockstep, rollback, leavers |
| `port/netplay_room.cpp` | who is in the room, who leads, the lobby's messages |
| `port/lobby.cpp` | the lobby's pages and the checks on what arrives |
| `port/netplay_screen.cpp` | messages, the countdown, emotes and their wheel |
| `port/netplay_socket.cpp` | UDP |
| `port/rating.h` | the sums of the ratings; `netplay.cpp` "the rating" uses them |

The datagrams go through `Net::cTransport` (`port/netplay_transport.h`), which asks only for what a WebRTC data channel also
gives. There are two: UDP (`port/netplay_socket.cpp`), below, and WebRTC by room code ("Playing by room code").

```powershell
LEGORacers2.exe /windowed /host                      # opens a room; UDP 47624, /host <port> for another
LEGORacers2.exe /windowed /join 192.168.1.20         # joins it; /join host:port
python tools/netplay_test.py --lag 80 --jitter 20 --loss 3     # two instances on this computer, loopback only
python tools/netplay_test.py --players 8 --sides linux,x86 --lag 40 --loss 2              # eight, of two builds
python tools/netplay_test.py --players 5 --each 1 "/netvanish 500" --gone 1              # the leader dies in the race
python tools/netplay_test.py --unlike --laps 1 --speed 4 --lag 15 --loss 2   # the joiners' settings and window differ
python tools/netplay_test.py --sides linux,x86 --map 2 3 --ticks 9000 --speed 6 --lag 12 --loss 3   # crossplay
python tools/netplay_test.py --sides linux,x86 --hitch 100 --races 3 --mode 1 --cut 150 --ticks 9000 -- /netfinish 0   # slow computers: races end, and are left, in frames of several ticks
python tools/netplay_test.py --sides linux,linux,linux --late 15 --mode 1 --races 2 --cut 700 --ticks 9000 -- /netfinish 0   # joins a race late: no frame may hang afterwards
python tools/netplay_fuzz.py lobby                             # a hostile peer; also race, silent, host; --side linux
python tools/netplay_test.py --port 47811 --keys host.txt join.txt   # menu key scripts with screenshots; also PAD, CLICK, RCLICK (port/netplay.cpp); a web side gets them as the browser's own
python tools/netplay_test.py --keys host.txt join.txt --save 1 GameSave   # side 1 has a saved game: its garage's cars
```

All show the lobby. Command line defaults for the leader's choices: `/netmode n` (0 race, 1 league, 2 tour),
`/netmap world track` (world 0 to 4, track 1 to 4; anything else is an ERROR in the log and gives Sandy Bay 1), `/netlaps n`, `/netfinish n` (seconds the others have after the first finisher, default 30, 0: no limit) and
`/netdelay n` (ticks of input delay; without it 2 to 5 by the longest round trip). Any side: `/netcar n`,
`/netbind address`, `/netlag`, `/netjitter`, `/netloss`, `/netlog file`. `/netauto` readies and continues without a key.
Nobody is asked for driver and car: both are there from the start, and the lobby's DRIVER AND CAR changes them.
`/netstates file` writes the hashes of every tick that is final; `netplay_test.py` compares the files tick by tick.
On Linux the program is `LEGORacers2`; the game reads its command line in lower case, so paths in switches must be, too.

### Windows and Linux in one race

What stood in the way was not the simulation. The version check hashed the exe, and the snapshots assumed 32-bit addresses.
- **Version**: the protocol number and a hash of the sources (`NETPLAY_BUILD`, made by `tools/netplay_build.py` in each build), so
  every build of the same sources fits. The x87 build differs on purpose: it computes otherwise.
- **`netplay_ranges.txt`** comes from the linker's map in both builds and counts from where the program is loaded. A mark in
  it shows that it belongs to this very program. It must lie beside the program; the Linux package has it.
- **Messages** are the same bytes in 32 and 64 bits, checked when compiling.

Every tick of every run below was equal between the Windows x86 build (under Wine) and native Linux: random generators, racers, and
each physical object's position, rotation and velocity.

### One view for each player

The race is still the game's split-screen race, with a human in every car. Each machine has one camera and one HUD, for its own racer (`LocalRacer()` in
`src/Engine/Core/Net Play.h`); "the player is racer 0" was replaced where only the view, sound, rumble or messages are meant.

**The danger is the cosmetic random stream.** It also places loose bricks, which cars hit, so it must stay shared. What only one
view needs (its snow, for example) must not draw from it: such code runs inside `cLocalView`, which swaps in a stream of the
view's own. With `cLocalView` switched off, Arctic fell out of step at tick 460, in that stream; Sandy Bay and Mars did not. New code
that depends on the camera and draws random numbers in a tick needs it too: run `netplay_test.py` on all five worlds.

### The race with N players

- **Snapshots are taken every fourth tick**, not every tick: a snapshot costs as much as several ticks. A rollback goes to the last
  one before the wrong tick and runs a few ticks more. While replaying, one is taken only at the first tick that is still a guess.
  Five buffers of about 20 MB, instead of nine.
- **Somebody leaves** (says so, is silent for 5 s, or sends no controls for 10 s): all others must take the car out of the race in the
  same tick, though each has got his controls up to another one. Whoever learns of it takes no more from him and says so,
  with how far he has them; when everybody has said so, the leader names the last tick that anybody has; those who lack
  controls up to there get them from those who have them. What one has agreed to stays, should the leader go too.
- **The car goes** (`cLegoNormalRacer::LeaveRace`): the racer stays in all tables, with a flag; car, bricks and driver sleep and
  hit nothing, and the checkpoints rank him last, outside the order. New code that goes through the racers asks `HasLeftRace()`.
- **The leader leaves**: the lowest slot of those who race leads, or the lowest if none does. All find the same one without asking.
- **Out of step**: whoever differs from more than half of the others leaves the room and drives on alone, without the other cars; the others race on.
- **Finish**: 30 s after the first is in the computer drives whoever is still out, and the race ends (`c_finishSeconds`).
- **Grid**: the first race's order is by rating, the best at the back, later ones start as the last race ended, the winner in front (`c_grid` and `MakeGrid`).
- The game's table of active weapons held 16; eight armed cars overran it. It has 64 now, and a check.

### The room and the lobby

A room is a random number that the first player draws; every datagram carries it. A stranger says hello with the build, a
hash of the game files and a key of his own. The leader answers with a slot (0 to 7, his for as long as he stays) or a reason:
another build, other game files, full, a race is about to start, removed before. A member who does not lead names the leader's address.
The leader sends the list of members, with addresses, five times a second; members then knock at each other. Two who do not
reach each other in 15 s: the later one leaves with a message.

At the lobby or a builder each sends five times a second its ready, tour cards and series round; the leader also the series
(mode, tracks, points by slot). Car, driver and name (780 bytes) go out until each has them. When all are ready the leader sends
the start: seed, delay, detail level, finish limit, grid, cards, the series and a hash of every car as he has it. Each
compares that with what he got from the players themselves and accepts; when all have, the leader says go. After the race all
return to the lobby; each counts the points from its own simulation, and the leader's count.

**Game files**: all bytes of `FILELIST.INF`, `COMPRESS.INF` and `GAMEDATA.GTC` (or `GAMEDATA.DAT`) are hashed at the start, about
30 ms when the system has them in memory. Strict on purpose: another language or an unpacked copy counts as other files.

**What arrives is not trusted.** Datagrams are taken by size and only from members; every number is range checked before
use: brick ids against the brick list and each rotation's model, the chassis brick last and nowhere else, chassis number,
positions and bounds finite, driver part indices against the part lists, the name's number, mode, world, track, laps, cards,
points, slots and grid. A car or driver that fails is not shown and cannot start a race. There is still no encryption or
authentication: whoever knows the address and port of a waiting room can join it, and the leader can remove him; a removed
player's key is refused until the room closes, but a restarted game has another key.

### Ratings

What counts: [PLUS.md](PLUS.md) "Rating". Each player's `eState` has his rating (clamped by who gets it), the leader's start all of them; a member accepts the start
only if each is what that player told him. From the start on they do not change, and each side computes all changes with + - * /
alone, so all get the same. `PlusSettings` is not among the memory that a rollback puts back: plus.cfg is written in a race.
`netplay_test.py` compares every side's changes and the stored rating; `--rating 1000,1200` gives them at the start. (`/netcut` ends
racer 1's race where he is: his place is then the one he has, not the first.)

### Spectators

Who comes in while a race runs is a member with a slot like any other and drives from the next race on. This one he watches.

**What he gets is the race's start and the controls of every tick so far**, not a copy of the game's memory. The start is the leader's
of `OnStart` and each racer's car and driver, checked in the same way. He loads the race, runs all its ticks as fast as he can without
a sound, and from then on goes with the clock, about four ticks behind the last one that came. He runs final ticks only, so he takes no
snapshots and never goes back. A copy of the memory was the other way: it holds addresses, and the 32 bit, 64 bit and browser builds
lay it out differently, so it would have to be translated piece by piece.

| Measured with 7 racers | Size |
| --- | --- |
| a snapshot of the game's memory (Linux) | 22.1 MB; gzip 5.2 MB, zstd 5.0 MB, xz 3.4 MB |
| the controls of 2601 ticks (87 s), as they are | 73 kB |
| the same in the code of `port/netplay_history.cpp`, all seven steering a little differently in every tick (`/netshaky`) | 37 kB |
| the start: cars, drivers and all else | 5.7 kB |

| Joining a race of 7 racers (all steering restlessly) as the eighth, by room code | Linux | Windows build under Wine | web |
| --- | --- | --- | --- |
| ticks to make up | 3782 | 3671 | 3889 |
| from asking to having the start | 0.79 s | 0.63 s | 0.81 s |
| from asking to having caught up | 2.99 s | 2.04 s | 2.58 s |
| of that, after the race was loaded | 1.87 s | 1.12 s | 1.25 s |
| time for a tick | 0.17 ms | 0.22 ms | 0.22 ms |
| received, with what was sent again | 285 kB | 195 kB | 182 kB |

One run each, all eight games on one PC, 25 ms each way with 5 ms jitter and 1% loss, the race at four times its speed (at the usual
speed fewer ticks come in meanwhile). One run does not say which build is faster. With two or
three racers and less to make up (470 to 860 ticks) it was 1.0 to 1.8 s after asking.

- **Every racer keeps the controls** (`port/netplay_history.cpp`, 44 bytes a tick) and gives them to whoever asks, also from the lobby
  until the next race starts. The code: how many ticks changed nothing, then for one that did which racers' which bytes.
- **On the way** (`Serve`): up to 32 datagrams, 3 in a frame, so that the racer who sends them is not disturbed; what is lost is sent again from
  there on. Once he is close, all that he has not confirmed goes out about 15 times a second. When nothing comes for 2 s he asks
  the next racer.
- **Each datagram has the hash of its last tick.** If his is another one he is out of step and leaves the race.
- **Between two who do not race each other** the race's own datagram does not go. `eHere` does, five times a second: still here, which
  race, who leads, emotes. The leader's list goes round during a race too.
- **Tests**: `netplay_test.py --late SECONDS`, the last side starts later. `netplay_fuzz.py watch`: a made-up race, damaged.

### Playing by room code

One player opens a room and gets a code of six letters; the others type it. Windows, Linux and the browser can be in one
race. The design is the one agreed in [PLUS.md](PLUS.md) "Multiplayer target". **So far it has run on one computer only**: no real
internet connection, router or STUN server, and the room service has not been deployed ([rooms/README.md](rooms/README.md)
says how).

| File | What it does |
| --- | --- |
| `rooms/worker.js` | the room service: a Cloudflare Worker, one Durable Object for each room, one for each address that asks |
| `port/netplay_rtc.cpp` | `Net::cTransport` by room code: who is there, one connection for each pair, passing on for others |
| `port/online/` | WebRTC and the WebSocket on Windows and Linux: `lr2online.dll` / `liblr2online.so`, built by `tools/online.py` |
| `port/web/web_online.cpp` | the same interface in the browser, in JavaScript |
| `port/online/server.h` | the built-in address of the room service, for all but the web build. Empty: ONLINE says that it is not set up |
| `tools/rooms.py` | the service on this computer in Cloudflare's `workerd`, and its test |

```
/netroom host | CODE        open a room or join one from the command line; the menu's way is MULTIPLAYER > ONLINE
/roomserver URL             another room service, ws:// or wss://; then the environment's LR2_ROOMS, the launcher's (plus.cfg), the built-in one
LR2_RELAY="URL USER PASSWORD"   one more STUN or TURN server for this player; the service gives its own list
/netblock n                 testing: no direct connection with number n
python3 tools/netplay_test.py --code --sides linux,x86,web --lag 15 --loss 2          # a race through a local service
python3 tools/netplay_test.py --code --sides linux,linux,linux --each 2 "/netblock 1"   # passed on by the third
python3 tools/netplay_test.py --code --sides linux,linux,linux --outage 4 9             # the service is away meanwhile
python3 tools/netplay_test.py --code --sides linux,linux,linux --late 6 --mode 1 --races 2 --cut 900 --ticks 9000 -- /netfinish 0   # a newcomer: watches, then drives
```

**The libraries** are libdatachannel v0.25.0 with libjuice, usrsctp and plog, and Mbed TLS 3.6.8, all pinned in
`tools/fetch_portable_toolchain.py --online`. Licences and our one changed line: `online.txt` in the package. Mozilla's root certificates
lie beside the program (`cacert.pem`), since Mbed TLS brings none.

**Why a library of its own.** The game's `operator new` is one heap for one thread, and a rollback puts it back. A library
with threads must not touch it. So it is a separate file with its own C++ runtime and one exported function, and the game
polls it for events; nothing calls back. In the browser the same reason spoke against datachannel-wasm, which the plan named:
its C++ objects would lie in the heap that is put back. There the browser's own objects are used from JavaScript.

**The room service.**
- 6 characters of 31 (no I, L, O, 0, 1), about 890 million codes. For one address 30 attempts a minute and 10 wrong codes in ten
  minutes (IPv6: for one /64).
- It gives each player a number and passes on signals, a change of leader and a removal. It stores numbers, a random key each and
  who leads; no names or addresses. Empty rooms go at once, all after a day. It sleeps while nobody says anything.
- Whoever loses the connection to it has 45 s to come back with the key. A race does not need it.
- It counts pairs: direct, passed on, failed. Without addresses.

**A pair.** The lower number makes the offer. After 5 s without a channel the two go through a player who has a channel to
both, the shortest way by measured time, and it is tried afresh every 12 s. A newcomer who reaches nobody in 25 s leaves with
"CANNOT CONNECT TO THIS ROOM". Channels are unordered and do not repeat. A datagram is skipped while the last ones have not
gone out; the next one repeats what matters.

**Secrecy.** Channels are encrypted, and each side's key is checked against its description, which came through the room
service: as safe as that is. `wss://` with an unknown authority, a wrong name or no `cacert.pem` was refused in the test. The
players of a room learn each other's network addresses; the site's Read Me and the Linux package's README say so.

**On the way in.** The menu's page changes in the frame of the choice: OPENING A ROOM or JOINING ROOM, with CANCEL (port/lobby.cpp
`Proper`). The lobby comes once the service has given the code (`Room::Inside`) or the leader a slot. Ends with a reason, back at ONLINE: three refused
connections to the service (about 4 s); no answer from it in 15 s; 40 s in all without getting in, not counting a race that is just loading; the room is full.
How long it takes: with the service on the same computer 15 ms to open and about 100 ms to join, 60 ms to open in Chrome. The 0.6 s (1.5 s for who joined)
that came on top, and then the driver's and car's screens unasked, were the game's own and are gone. Over the internet it is a DNS and TLS
start and a few round trips, which nobody has measured yet.

**State from before the race.** Two things of the game live on from the menus or an earlier race and draw from the shared
random stream when their time comes: the wind (`cEffectWind`) and the shafts of light (`ShaftsMaterialAnimator`). By code the host
waits longer in the lobby than the others, and world 4's second track then fell out of step within 25 ticks in 10 of 18 runs
(by address it was not seen, though nothing prevented it). Both start afresh with the race now. Anything else that outlives a race and draws random
numbers needs the same; `--late` tests it.

**The browser.** The globals' ranges come from the WebAssembly link map. The game's `operator new` has a name of its own there
(`web_compat.h`): before, Emscripten's WebGPU library allocated from the game's heap too, left thousands of blocks in it, and the
second race of a session did not load. A hidden tab is slowed down by the browser and counts as
gone after a while (not tried). It may offer its local address under a made-up name (mDNS), which the others' system must resolve;
if it cannot, the pair needs STUN or a third player.

Measured by code, everything on one computer, lag is each way; every tick compared was equal:

| Sides | Ticks | Link | Rollbacks on the first side, mean cost |
| --- | --- | --- | --- |
| Linux, x86 (Wine), Chrome | 2399 | 15 ms, 5 ms jitter, 2 % loss, 3 times the speed | 320, 2.7 ms |
| Chrome opens the room, Linux joins | 1198 | the same | 53, 3.8 ms (browser) |
| Chrome with Linux or x86, a track in each world | 1486 to 2398 | the same | 33 to 156, 1.5 to 2.4 ms |
| Chrome, Chrome | 1486 | the same | 21, 3.0 ms |
| three; two of them only through the third | 900 | the same | 14, 3.2 ms |
| four; two pairs only through others | 900 | the same | 59, 4.2 ms |
| eight, Linux and x86 | 900 | 40 ms, 8 ms, 2 %, normal speed | 10, 4.3 ms; 22 kB/s up each |
| league of four races, three players | 5004 | 12 ms, 4 ms, 2 %, 4 times the speed | 35, 1.7 ms |
| leader dies; one leaves; service gone for 5 s or for good | 900 to 2400 | none to 12 ms | the others stay equal |
| a newcomer after the first race, all five worlds | 1401 | 12 ms, 4 ms, 2 % | equal |

Two who cannot connect and have no third: the message after 26 s.

### Eight players and the lobby: what is left

Battle is not offered: its end and its scoring are a different game manager. A removed player is known by a key that a restarted
game draws anew, by code as well.

### What was measured with up to eight (all on one PC, simulated link, lag = each way)

20 cores, all copies at once, so that they share the memory's speed: one copy alone is faster (below). Per player:

| Players | Link | Speed | Rollbacks in 1200 ticks | One rollback, mean (worst) | Snapshot: size, save, restore | Up, with UDP and IP headers |
| --- | --- | --- | --- | --- | --- | --- |
| 8 | 40 ms, 8 ms jitter, 2% loss | normal | 16 to 34 | 2.4 to 4.5 ms (5.6) | 20 to 22 MB, 1.9 to 3.2 ms, 1.9 to 3.8 ms | 22 kB/s in 210 datagrams a second |
| 8 | 100 ms, 20 ms jitter, 2% loss | normal | 1040 to 1099 | 3.3 to 5.5 ms (15.4) | the same | 25 kB/s in 210 datagrams a second |

Input delay 2 in both, no waiting in either. A tick takes 0.2 to 0.4 ms. Two players at 4 times speed: save 1.3 ms, restore 1.2 ms. A tick has 33 ms, so
snapshots of the changed memory only are not worth their risk. A slower computer (Steam Deck) was not measured.

Every final tick was compared on all sides, Windows x86 under Wine and native Linux mixed; all were equal:

| Race | Players | Ticks |
| --- | --- | --- |
| one track in each world, about 6000 to 9000 ticks, 8 ms, 3 ms jitter, 2% loss, 6 times speed | 4 | 32,995 |
| one lap to the finish | 8; 3 with other settings | 2064; 2146 |
| league of three races, tour of five (cut short) | 4 | 1353; 1505 |
| one dies, one says goodbye, the leader dies, the leader and another die together, one falls out of step | 5 and 6 | 1500 to 1800 each |

`netplay_fuzz.py` lobby, race, silent, host and watch pass. Not checked: real Windows, several computers, a real graphics card, people playing,
the x64 build (it compiles), the web build.

### What was measured with two, before the change to eight

| Link | Ticks | Rollbacks (deepest) | Result |
| --- | --- | --- | --- |
| none | 900 | 0 | hashes equal |
| 10% loss | 900 | 0 (input delay covers it) | hashes equal |
| 80 ms, delay 5 | 900 | 0 to 1 | hashes equal |
| 60 ms, 15 ms jitter, 2% loss, one whole lap | 3730 | about 400 (3) | hashes equal, same finish tick and state |
| 80 ms, 20 ms jitter, 3% loss | 900 | 112 (4) | hashes equal |
| 150 ms, 40 ms jitter, 5% loss | 900 | 111 to 113 (8), the host waited at times | hashes equal |
| joiner killed | 300 | | host says "lost the connection" after 5 s and races on against the computer (at that time; now the car is removed) |

(With a snapshot at every tick.) A snapshot is 18 MB; saving one takes about 3.1 to 3.6 ms and restoring about 3 ms. Both
differ by track: on Linux and with one view 13 to 20 MB and 2 to 3.5 ms were seen.

With one view each, `x86` = the Windows build under Wine, every final tick compared:

| Builds (host, joiner) | Race | Link | Ticks equal | Rollbacks (deepest) |
| --- | --- | --- | --- | --- |
| both ways round | one track in each of the five worlds, about 9000 ticks each | 12 ms, 4 ms jitter, 3% loss, 6 times speed | all 44,992 | 699 to 2011 a run (8) |
| both ways round | the same five, about 3000 ticks each | 15 ms, 5 ms jitter, 3% loss, 4 times speed | all | |
| x86, linux and linux, x86 | Sandy Bay, both laps to the finish | simulated | all 3714 and 3500, same finish tick | |
| one Linux, one x86 | league of four races; tour of five (each race cut short) | simulated | all 6004; all 7505 | |
| x86, linux | the joiner's settings and window differ | simulated | all 2999 | |
| x86, linux | Sandy Bay at normal speed | 60 ms, 15 ms jitter, 2% loss | all 900 | 110 (2) |

Both cars drive by a script (Sandy Bay's waypoints, also in the other worlds).

### Internet play without a server of our own

(Written before WebRTC, for `/host` and `/join`. Items 1 to 3 are what "Playing by room code" does now; the table of failing pairs holds for it too.)

`/host` and `/join` send plain IPv4 UDP. As they stand they work on one network, and over the internet when the host has a
public address or forwards the port (Windows will ask to let the game through its firewall). Nothing else is written.
What it would take, without running a server:

1. **The public address and port** of each side. A public STUN server tells them (an outside service, one datagram each
   way); or the game asks the player's own router to open a port (UPnP / NAT-PMP / PCP: no outside service, but often off
   and useless behind a second NAT).
2. **Codes pasted between the players.** Each game shows a short code (public address and port, local address, a random
   token); both paste the other's code; both then send to every address in it until one answers (hole punching). This
   needs a screen or a command-line flow, and the token in every datagram.
3. **IPv6** sockets: with it there is usually no address translation, only the router's firewall, which sending from both
   sides normally opens.

Which pairs still fail (mapping: does the router keep one public port for all destinations; filtering: whom it lets in):

| One side \ other | Keeps the port, lets in any port of a known address | Keeps the port, lets in only the exact address and port | New port per destination ("symmetric") |
| --- | --- | --- | --- |
| Keeps the port, known address | works | works | works |
| Keeps the port, exact address and port | works | works | **fails** |
| Symmetric | works | **fails** | **fails** |

Symmetric mapping is mostly found on mobile and carrier-grade NAT and on some company networks. Two players behind the
same carrier NAT also fail if it does not loop back to itself. Networks that block UDP fail always. The failing pairs need
a relay (TURN), which is a server somebody has to run; without one the game can only say so and suggest port forwarding
or a virtual LAN.

Not protected (UDP only): nothing is encrypted or authenticated. Datagrams from other addresses than the members'
are ignored, but whoever can forge one can end or spoil the race. What
does hold (`tools/netplay_fuzz.py`): damaged, cut, absurd or oversized datagrams, floods, another build, a peer that goes
silent or sends no controls. What is open is in [STATUS.md](STATUS.md) "Plus".

The table above was measured between two copies with the same settings, and before `/netlaps` worked: "one whole lap" is
two laps.

## Rollback: the snapshot and re-run test

Groundwork for rollback netplay ([PLUS.md](PLUS.md), option c above). Started as a sizing
experiment (son461, 2026-12-21); since son476 (2026-12-22) the simulation of a race is run again bit for bit with `/netsim`,
apart from drawn data listed below. Netplay is built on it since. Sizes of work are relative (S, M, L), not time estimates.

### Answer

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

### The test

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

### Results (son476)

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

### Costs (desktop PC, null Direct3D, stand-in sound)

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

### What netplay still needs

Since this list was written, netplay for up to eight exists ("Plus: rollback netplay" above): items 1, 2, 3, 8 and 10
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
   two critical seeds from `m_RandomSeed`, which only the missing receive handler would set. The graphics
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
10. **The network half** (M-L), which the original never shipped, and the lobby switching `/netsim` on.
11. **Keep `tools/rollback.py --netsim`** passing, behind the drawn data, on every change to the simulation.

### Not checked

Two machines, or two different cameras or graphics settings, against each other (the test only shows that a tick does not
need the frame before it); real Direct3D or SDL GPU and a real sound device; the music and mixer threads; the x87, x86_64
and web builds; the adventure world, bonus games, battle mode, time attack and `/playas`; restores other than to the
window's start; `/netsim` played by a person.
