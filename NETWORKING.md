# Online play

Rollback netplay for two to eight players, peer to peer, by room code or by address. What was decided about it: [PLUS.md](PLUS.md) "Online
races". What is open: [STATUS.md](STATUS.md).

The original shipped about half of a network mode (DirectPlay 8 sessions, menus and the sending side; no receiving side, and nothing starts
it), so there was nothing to revive. Its lockstep of controls and its fixed step of 30 ticks a second are what this builds on.

## Plus: rollback netplay

Every machine runs the whole race and shows its own player on the whole screen; only the 4-byte controls of each tick travel, over UDP, from
everybody to everybody. A tick for which somebody's controls are missing runs with the last ones that arrived; a wrong guess puts the memory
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

- **Version**: the protocol number and a hash of the sources (`NETPLAY_BUILD`, made by `tools/netplay_build.py` in each build), so
  every build of the same sources fits. The x87 build differs on purpose: it computes otherwise.
- **`netplay_ranges.txt`** comes from the linker's map in both builds and counts from where the program is loaded. A mark in
  it shows that it belongs to this very program. It must lie beside the program; the Linux package has it.
- **Messages** are the same bytes in 32 and 64 bits, checked when compiling.

### One view for each player

The race is still the game's split-screen race, with a human in every car. Each machine has one camera and one HUD, for its own racer (`LocalRacer()` in
`src/Engine/Core/Net Play.h`); "the player is racer 0" was replaced where only the view, sound, rumble or messages are meant.

**The danger is the cosmetic random stream.** It also places loose bricks, which cars hit, so it must stay shared. What only one
view needs (its snow, for example) must not draw from it: such code runs inside `cLocalView`, which swaps in a stream of the
view's own. New code that
depends on the camera and draws random numbers in a tick needs it too: run `netplay_test.py` on all five worlds.

### The race with N players

- **Snapshots are taken every fourth tick**, not every tick: a snapshot costs as much as several ticks. A rollback goes to the last
  one before the wrong tick and runs a few ticks more. While replaying, one is taken only at the first tick that is still a guess.
  Five buffers of about 20 MB. Saving only what changed is not worth its risk ("Costs").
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

### The room and the lobby

A room is a random number that the first player draws; every datagram carries it. A stranger says hello with the build, a
hash of the game files and a key of his own. The leader answers with a slot (0 to 7, his for as long as he stays) or a reason:
another build, other game files, full, a race is about to start, removed before. A member who does not lead names the leader's address.
The leader sends the list of members, with addresses, five times a second; members then knock at each other. Two who do not
reach each other in 15 s: the later one leaves with a message.

At the lobby or a builder each sends five times a second its ready, tour cards and series round; the leader also the series
(mode, tracks, points by slot). Car, driver and name (792 bytes) go out until each has them. When all are ready the leader sends
the start: seed, delay, detail level, finish limit, grid, cards, the series and a hash of every car as he has it. Each
compares that with what he got from the players themselves and accepts; when all have, the leader says go. After the race all
return to the lobby; each counts the points from its own simulation, and the leader's count.

**Game files**: all bytes of `FILELIST.INF`, `COMPRESS.INF` and `GAMEDATA.GTC` (or `GAMEDATA.DAT`) are hashed at the start, about
30 ms when the system has them in memory. Strict on purpose: another language or an unpacked copy counts as other files.

**What arrives is not trusted.** Datagrams are taken by size and only from members; every number is range checked before
use: brick ids against the brick list and each rotation's model, the chassis brick last and nowhere else, chassis number,
positions and bounds finite, driver part indices against the part lists, mode, world, track, laps, cards,
points, slots and grid. A name is 16 bytes of Latin-1 that are cut to 14 letters of a fixed set before anything else sees them
(`port/player_name.h`; the own one is in the profile, `port/profile.h`); it is only drawn, never a format, a path or a part of a hash. The room service does not get it, and `/netlog` leaves it out. A car or driver that fails is not shown and cannot start a race. There is still no encryption or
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

Joining a race of seven after some 3800 ticks (over two minutes) took 2 to 3 s and 180 to 290 kB: 0.17 to 0.22 ms a tick, on one PC.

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
race. The room service: [rooms/README.md](rooms/README.md).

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
polls it for events; nothing calls back. In the browser the browser's own objects are used from JavaScript.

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

**State from before the race.** What lives on from the menus or an earlier race and draws from the shared random stream puts the race out of step,
because by code the players wait in the lobby for different times. The wind (`cEffectWind`) and the shafts of light (`ShaftsMaterialAnimator`)
therefore start afresh with the race. Anything else of the kind needs the same; `--late` tests it.

**The browser.** The globals' ranges come from the WebAssembly link map. The game's `operator new` has a name of its own there
(`web_compat.h`), so that Emscripten's WebGPU library does not allocate from the game's heap.

**A hidden page** (another tab, a window in front of it, full screen on another desk) gets no animation frames and its timers once a second. Until 12-23 the game stood
still then: whoever opened a room and switched to another window to pass on the code answered nobody, and the others read "CANNOT CONNECT TO THIS ROOM". From the first
socket to `Shutdown` a worker's clock now stands in for both while the page is hidden (`web_online.cpp`), so the room and the race go on. Time in which a program stood
still all the same (a computer asleep) does not count against the way in.

**Two browsers behind one router** may find no way to each other. A page is not told its computer's address: the browser offers a made-up name
(`….local`) instead, which the other one's system must look up on the local network (mDNS). If that fails, only the public address is left, and that needs a router
that sends its own network's packets back in ("hairpin"), which many do not. The name is not found when multicast is blocked between
the two: a guest network or "client isolation", a VPN, a firewall (Windows: the network is set to "public"), or macOS not allowing the browser
"Local Network" (Privacy & Security). A desktop build at either end does not hide its address: such a pair needs neither.

**Two players on one network: the microphone.** A page that may use the microphone (or camera) is told the address. So after 8 s, when a pair has no way to each other, NO PATH, SAME
ADDRESS, and this side offered only a NAME that the other did not find, the game (in the lobby, once a room) calls `Module.askForAddress`. The page explains and offers the permission; its
promise says whether addresses can be seen now, and `Module.askNoMore` ends it. `shell.html` has neither; the public site does (`src/core/nearby.js` there).

- One side is enough: the other then calls the open address, and the answer goes back the way it came. Both are offered it, since a firewall may need both. A name that was
  found means the address is known already: nothing to gain, no offer. Each tells the other whether the name was found (`signal ... name`).
- While a player reads, neither side's time limits run (`signal ... wait`, every 5 s). After a yes, that side makes new connections, or asks for them (`again`).
- Chrome shows the address as soon as it is allowed, with no stream running. Firefox (162) only if "Remember" was ticked in its question, though the permission reads "granted"
  either way; without it, it asks again only after the page is loaded again. Without a microphone Chrome and Firefox do not ask. Safari: not tried.

**Invite links.** `Net::Invite()` is the page that a code goes behind: `NETPLAY_INVITE` (`port/online/server.h`) with the built-in room service, else the environment's
`LR2_INVITE`, which the site sets to itself. When two builds meet, the game calls `Module.otherBuild(code, leads)`, and the site looks for a newer version of its page
(`src/core/invite.js` and `launch.js` there). `/netbuild n` pretends to be another build.

**When it does not work** the page shows a line, the browser's console and the log have it too. It says how far the pair came and what each side offered:

```
NO PATH. YOU: NAME+PUBLIC. OTHER: NAME+PUBLIC. SAME ADDRESS. NAME NOT FOUND
```

| Word | Meaning |
| --- | --- |
| NO ANSWER | the other game did not answer the offer: it stands still, or is gone |
| ANSWER NOT TAKEN | the other's description arrived, the browser or library refused it: its console says why |
| NO PATH | both know each other's addresses, no packet came through (ICE) |
| NO KEY, NO CHANNEL | packets come through; the encryption (DTLS) or the channel did not come about |
| NO REPLY | the channel was there; the game at the other end did not let this one in |
| NAME, LOCAL | a hidden local address, an open one |
| PUBLIC | what STUN found. Missing: STUN did not answer (UDP blocked) |
| RELAY | a TURN server |
| SAME ADDRESS | the public address of both is the same: one router (or one provider's shared address) |
| NAME NOT FOUND, NAME FOUND | the other's hidden local address could not be looked up; or it could, and the packets did not come through. Only a browser says so |

NO PATH with SAME ADDRESS is the case above. NO PATH with PUBLIC on both sides and different addresses is the table in "Which pairs connect directly". Anything else is worth a
look at the code.

### Playing by address

`/host` and `/join` send plain IPv4 UDP: on one network, or over the internet when the host has a public address or forwards the port. Nothing is
encrypted or authenticated: datagrams from other addresses than the members' are ignored, but whoever can forge one can end or spoil the race. What does
hold (`tools/netplay_fuzz.py`): damaged, cut, absurd or oversized datagrams, floods, another build, a peer that goes silent or sends no controls.

### Which pairs connect directly

By room code. Mapping: does the router keep one public port for all destinations; filtering: whom it lets in.

| One side \ other | Keeps the port, lets in any port of a known address | Keeps the port, lets in only the exact address and port | New port per destination ("symmetric") |
| --- | --- | --- | --- |
| Keeps the port, known address | works | works | works |
| Keeps the port, exact address and port | works | works | **fails** |
| Symmetric | works | **fails** | **fails** |

Symmetric mapping is mostly found on mobile and carrier-grade NAT and on some company networks. Networks that block UDP fail always. The
failing pairs go through a third player, or need a relay (TURN; rooms/README.md).

### Costs

Eight players on one PC (20 cores, all copies at once), 40 to 100 ms each way with 2% loss, per player:

- a snapshot 20 to 22 MB, 1.9 to 3.2 ms to save and 1.9 to 3.8 ms to put back; a tick 0.2 to 0.4 ms, of the 33 ms there are;
- a rollback 2.4 to 5.5 ms on average, 15.4 at worst; up to 25 kB/s up, in 210 datagrams a second.

A slower computer (Steam Deck) was not measured. `netplay_test.py` compares every
final tick of all sides, with Windows (under Wine), Linux and Chrome mixed as asked.

## Rollback

Snapshot, restore and re-run copy memory: the game's heap and the game units' globals (`netplay_ranges.txt`), but the Direct3D ones. No class needs save code.

**`/netsim`** is what netplay switches on for all: a tick then does not depend on what was drawn. Skeletons are posed and water stepped in every tick,
drawing does not move the shared random stream, and the tick settles the interpolation flags and occlusion that drawing would. With it the game
differs from the original from about the start of a race, so it is off otherwise.

- Re-run ticks start no sounds, music, commentary or force feedback; afterwards the playing voices are matched to what the corrected ticks made.
- Nothing may be created or destroyed in the system or on the graphics device in a tick that may be rolled back.
- The sound threads must not read restored memory.
- While netplay is on, the game's heap hands out zeroed memory.

`python tools/rollback.py [SCENARIO] --netsim` tests it (headless; its own build with `-DLR2_ROLLBACK=ON`, `port/rollback_test.cpp`): every tick of a race
is run again and the state must be equal bit for bit. **Keep it passing on every change to the simulation.** `--drawn` leaves out what only `Render` writes and
only drawing reads, and what therefore differs: the polygons of the bloodhound, slizer, nemesis and boss vortex, and `cSunFlare::m_Fade`. `--frame F` names the
members. `giveweapons` differs because the harness hands out its weapons outside a tick.
