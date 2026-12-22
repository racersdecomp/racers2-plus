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
  for all input); identical results on 64-bit, ARM, other compilers or WebAssembly (verified only on 32-bit x86 Windows);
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
simulation step that runs several times per frame. State size and step cost: measured since, in [ROLLBACK.md](ROLLBACK.md).

**(d)** avoids determinism across machines, which helps if 64-bit, ARM and browser players must mix. The ghost-car overlay
(`Lego Racer.cpp:923`) shows position playback exists, but it is not a network protocol.

If network play is wanted, a sensible order is b (build on a's socket layer, with the state hash from the start), measure
desyncs across platforms, and choose d only if they cannot be fixed. Rollback later only if play over the internet with b
feels bad.

## Where "portable" ends and "plus" begins (proposal; the owner decides)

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

`port/netplay.cpp`. Two players, peer to peer, no server. Both machines run the same split-screen race; only the 4-byte
controls of each tick travel, over UDP. A tick whose remote controls are missing runs with the last ones that arrived; a
wrong guess puts the memory back and runs the ticks again, at most 8 behind (beyond that the side that is ahead waits).
Every datagram repeats all controls not yet acknowledged, so a lost one costs nothing more than lateness. Each confirmed
tick's hash (random generators, racers, physical objects) is compared; a difference ends the link with a message.

```powershell
LEGORacers2.exe /windowed /host                      # player 1; UDP 47624, /host <port> for another
LEGORacers2.exe /windowed /join 192.168.1.20         # player 2; /join host:port
python tools/netplay_test.py --lag 80 --jitter 20 --loss 3     # two instances on this computer, loopback only
python tools/netplay_test.py --unlike --laps 1 --speed 4 --lag 15 --loss 2   # the joiner's settings and window differ
python tools/netplay_fuzz.py lobby                             # a hostile peer; also race, silent, host
python tools/netplay_test.py --port 47811 --keys host.txt join.txt   # menu key scripts with screenshots
```

Both games show the lobby. Command line defaults for the host's choices: `/netmode n` (0 race, 1 league, 2 tour),
`/netmap world track`, `/netlaps n`, and `/netdelay n` (ticks of input delay, default 2). Either side: `/netcar n`,
`/netbind address`, `/netlag`, `/netjitter`, `/netloss`, `/netlog file`. `/netauto` readies and continues without a key.

### The lobby

`port/lobby.cpp` (the page and the checks), `port/netplay.cpp` (the messages). After the hello, each side sends its state
five times a second while it is at the lobby or a builder: its car (the 756 bytes of the game's car record), driver, name,
ready and the series round; the host also its series (mode, tracks, points). When both are ready the host sends the start:
seed, delay, detail level, the series and a hash of both cars as it has them; the joiner starts only if they match its
own. Both then set up the race from the same two records, and the lockstep runs as before. After the race both games
return to the lobby; each counts the points from its own simulation.

In a tour the state and the start also carry each player's upgrade cards (counts, checked against each card's limit).
The three cards offered come from the series' seed, the round and the player, so neither side sends offers. The host
sends its state along with the start: it can start before the 200 ms state with its last pick has gone out.

**What arrives is not trusted.** Datagrams are only taken from the peer's address, by size; every number is range checked
before use: brick ids against the brick list and each rotation's model, the chassis brick last and nowhere else, chassis
number, positions and bounds finite, driver part indices against the part lists, the name printable ASCII, mode, world,
track, laps and points. A car or driver that fails is not shown and cannot start a race. There is still no encryption or
authentication: whoever knows the address and port of a waiting host can become player 2.

### What more than two players would take

Two is built into the race and the protocol; nothing here has been tried with more.

- **The race.** It is set up as split screen, which the game has for two. More needs the set-up to give each further
  player a human-controlled racer without a view of its own, and each game to show only its own player's view (that
  would help with two as well).
- **Connections.** One peer today. Simplest is a star through the host: it takes several joiners, gives each a slot and
  passes every player's controls on. A joiner's controls then reach another joiner over two links.
- **Lockstep.** Controls, the confirmed tick, acknowledgements and hashes per player; a tick is confirmed when all are in.
  A rollback costs about the same, but happens more often, and the worst link sets it for everybody.
- **The lobby.** `c_players`, one state and one ready per player, a start with every car's hash and cards, rows for more
  names and cars (the page has room for two), points per player.
- **Leaving.** The host has to tell the others from which tick a leaver is driven by the computer, or they fall out of
  step. A host that leaves ends it for all.

### What was measured (two instances on one PC, simulated link, lag = each way)

| Link | Ticks | Rollbacks (deepest) | Result |
| --- | --- | --- | --- |
| none | 900 | 0 | hashes equal |
| 10% loss | 900 | 0 (input delay covers it) | hashes equal |
| 80 ms, delay 5 | 900 | 0 to 1 | hashes equal |
| 60 ms, 15 ms jitter, 2% loss, one whole lap | 3730 | about 400 (3) | hashes equal, same finish tick and state |
| 80 ms, 20 ms jitter, 3% loss | 900 | 112 (4) | hashes equal |
| 150 ms, 40 ms jitter, 5% loss | 900 | 111 to 113 (8), the host waited at times | hashes equal |
| joiner killed | 300 | | host says "lost the connection" after 5 s and races on against the computer |

A snapshot is 18 MB; saving one takes about 3.1 to 3.6 ms and restoring about 3 ms. The nine buffers are about 180 MB.

### Internet play without a server of our own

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

Not protected: nothing is encrypted or authenticated. The first caller with the same build becomes player 2; afterwards
datagrams from other addresses are ignored, but whoever can forge the peer's address can end or spoil the race. What
does hold (`tools/netplay_fuzz.py`): damaged, cut, absurd or oversized datagrams, floods, another build, a peer that goes
silent or sends no controls. The rest is in [REVIEW.md](REVIEW.md) "racers2-plus".

The table above was measured between two copies with the same settings, and before `/netlaps` worked: "one whole lap" is
two laps.
