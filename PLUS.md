# racers2-plus: plan (2026-12-21)

This is the "plus" line: new features on top of the faithful port (`racers2-portable`, remote `upstream`).
Merge upstream into plus only, never the other way. No game assets in the repo: new features use the player's own game data.
What reading the code found is in [PLUS_RESEARCH.md](PLUS_RESEARCH.md); what is unchecked or open in [STATUS.md](STATUS.md) "Plus".

## v1 wishlist
1. Widescreen and ultrawide, full native resolution.
2. Online multiplayer, rollback, peer to peer, ideally with no server of our own.
3. A tour mode in the spirit of "Galactic Racer": one random race per world, finishing on the Rocket Racer circuit,
   picking an upgrade card between races: speed / power / grip, maybe the specific engine / shield / tyre upgrades if
   they do anything in the game, and the boss abilities.
4. More playable models: the blimp, the spaceship, the Martian walkers, the postman's house, Berg.

## To find out first (investigate in the decomp before designing)
- What the engine / shield / tyre upgrades actually change; how boss abilities are implemented and whether a player car
  can use them.
- How the named models are built (car, animated object, scenery): what a playable one needs (physics body, wheels,
  camera, collision).
- Where 4:3 is assumed: projection, HUD, menus, movies, split screen.

## Netplay notes
- Rollback suits peer to peer (it was designed for it); no game server is needed. The sim is deterministic in every
  scenario tested (32-bit x86 Windows only), so only inputs travel.
- Connecting is the catch: LAN broadcast or direct address needs nothing; internet play through home routers needs a
  small rendezvous step (public STUN, or codes pasted between players), and some router pairs need a relay. The browser
  build needs WebRTC and a signalling step. Decide then; prefer zero server, say plainly who that leaves out.
- Cost grows with players (each extra player is another source of mispredictions): test at 2, then up to 8.
- Needs save / restore / re-run of the whole simulation first: the simulation re-runs identically with `/netsim`; what
  netplay does with it is in [NETWORKING.md](NETWORKING.md) "Plus: rollback netplay".

## Answers and additions (2026-12-22)
- "The spaceship" is the Mars shuttle. The tour finale is the Xalax boss race.
- The postman's house is backburnered (a small easter egg; which building it is is not known).
- The tour is also a multiplayer mode: the lobby lets the host pick it alongside the other modes.
- In the lobby, readying up includes picking a prebuilt car from any world and building your own racer.

## Multiplayer target (owner, 2026-12-22)

Steps 1 to 3 are done: netplay on Linux, Windows and Linux in one race, a full screen for each player, up to eight players, the
full lobby, and WebRTC with room codes, the browser included ([NETWORKING.md](NETWORKING.md) "Playing by room code"). What is left
for the owner: deploy the room service ([rooms/README.md](rooms/README.md)) and try it over the internet.

- Crossplay: multiplayer works between all platforms plus runs on.
- Up to 8 players in a lobby.
- No text chat (no user moderation); maybe an emote wheel.
- Web build is included (WebRTC; browsers have no raw sockets).
- Lobby: the leader chooses the game mode; each player picks a minifig / profile and a car; the leader can
  promote another player to leader and kick players.

Connection design (agreed 2026-12-22):
- WebRTC data channels on every platform, web included.
- Join by room code. A Cloudflare Durable Object per room holds the member list and leader and passes connection
  details; game traffic goes between players.
- No TURN at launch. A player who can reach both relays for a pair that cannot connect directly; otherwise show a clear
  message. Keep the relay server a setting so TURN can be added; count failed connections in testing.
- No typed names (preset or word-list names) and no public room list, so there is nothing to moderate.

## Steam Deck (owner, 2026-12-22): Plus is what gets played on the Deck (portable only for compatibility checks)
- Input auto-detection: keyboard and gamepad both live, at once, with no CONTROLS setting needed; hints follow the
  last one used. In split screen each device stays with its own player.
- D-pad works in menus.
- Start pauses.
- Full remapping of keyboard and controller: every game action, menus and pause included; reset to defaults.
- Menu hints show controller buttons, not keyboard keys.
- Glyphs for all the major controllers (Xbox, PlayStation, Switch, Steam Deck; keyboard), following the pad in use,
  with a manual override. Art: Kenney "Input Prompts" (CC0; check the pack covers each). Test what Steam Input reports.
  Decided, review: the symbols are drawn by our own code (INPUT.md), because kenney.nl refused the automated download.
- Native Linux build of Plus, widescreen at the Deck's 1280x800.
- Built (2026-12-22): all of the above, with rumble, and a race that pauses after a sleep or a lost pad; see INPUT.md.
  Decided, review: each action has two bindings on each device; the menus' bindings are one set for both players; the
  original's unused VIBRATION page is reachable. Not yet tried on a real Deck, through Steam Input or with a real pad.

## Also agreed (owner, 2026-12-22)
- Online: each player gets a full screen of their own, not split screen.
- Rollback snapshots: measure with 8 players; consider saving only what changed (diffs) instead of full copies.
- No computer racers online, Rocket Racer included: the multiplayer tour finale is players only, on his track.
- Find out how many racers a track can hold before designing the 8-player lobby.
- In-game settings menu: resolution, renderer, frame limit, volumes, draw distance; no config files or variables needed.
  Built (2026-12-22): "The settings menu" below.
- First-run setup: point at a disc image or installed folder. Built (2026-12-22): LINUX.md "The launcher". Decided, review: a
  folder set up this way needs no disc in the drive on Windows either.
- High refresh rate (90 fps and up) with a fixed simulation rate; design together with multiplayer.
  Built (2026-12-22): "High refresh rate" below.
- Rumble; suspend and resume on the Deck.
- Not for now: ghost sharing, photo mode. (Spectating is decided and built: "Watching a race" below.)

## Sound quality HIGH

The original's HIGH (3D sound) has the effects 14 to 20 dB under MEDIUM while the music stays (PORTING.md "Sound quality HIGH is
quieter"), and the choice is kept in the save, so a game loaded later is quiet too. In plus HIGH uses MEDIUM's volume curve and
is about 5 dB under MEDIUM (the owner's choice, 2026-12-22): 6.5 in the menus, 6 in the island worlds, about 3 in a
race, as its distances work otherwise. `c_plusCentre` in `Sound 3D.cpp`. `/stretch` keeps the original's.
The volumes in `plus.cfg` count from the first sound on. `tools/audio_test.py` checks both, by the mixer's output.

## Checkpoint sound in a crowd

The original plays the 12 most important sounds, by priority and distance. Sounds without a place (checkpoint, fanfares, countdown) count
as near, but the original ranks them by the distance an earlier sound in the same slot had, say an engine in the last race on
another track. Then a dozen engine sounds nearby take all the places and the checkpoint is silent. In plus their distance is 0;
`/stretch` keeps the original's.

## More sounds at once

Up to 64 sounds play at once, not 12 (`c_plusVoices`; `/stretch`: 12). A race of eight wants about 20, 32 at the most: every car has two
engine sounds, so 12 were gone with six cars, and what came after was cut off for good (impacts, shots) or stuttered (engines).
- An impact sound was one for all cars, and one car's cut off another's. There are four of each now, chosen by the car.
- At a race's start more sounds add up to more; the mixer turns itself down there (`Platform::SoundLimit`), so it is as loud as before.
- `tools/audio_test.py` counts the sounds at a race's start.

## The table of loaded sounds

Every sound an object may ever play is loaded with it and keeps a place. The original has 512 places; eight red mechs on Sandy Bay 4
use 506. In plus there are 1024 (`c_soundSlots` in `PC Sound Engine.h`; netplay follows it).
- When all are in use, a further sound is left out and its owner gets a silent one that is never in use. In the original the
  owner gets no sound, and most callers do not look: a crash.
- Samples (the files behind the sounds, shared) have 256 places, 144 at most were used. A sound without its sample is silent too.
- `tools/netplay_test.py` and `tools/audio_test.py` fail when more than three quarters of either table is used or a sound was left out.
  `LR2_SOUND_SLOTS=300 python3 tools/netplay_test.py ...` tries out a full table.

The list of all objects had the same trouble: 1500 places, not checked, and every brick of a car is an object. Eight brick-built vehicles on
Sandy Bay 4 make 1526, and the race crashed while loading. Now 4000 (`GetMaxcObjects`); `netplay_test.py` checks it too.

## The settings menu: decided, review

- GAME OPTIONS > GRAPHICS, by pad or keyboard: DISPLAY, SCREEN RESOLUTION, FRAME LIMIT, DRAW DISTANCE, MORE (the
  original page: detail level, picture quality, texture compression; and UI OFFSET, RENDERER). Volumes stay under GAME OPTIONS > SOUND and
  in the pause menu.
- Every choice is kept in `plus.cfg` in the saves' folder at once, without saving a game. B keeps them too, as EXIT does.
- DISPLAY: full screen (the default) or a window, changed on leaving the page and kept for the next start. The new one gets
  the desktop's size, or three quarters of it, unless a size was chosen with it. `/windowed` starts in a window whatever
  is kept.
- SCREEN RESOLUTION: DESKTOP (full screen; the default), the driver's modes, and the usual heights in the desktop's own
  shape, so a wide screen gets wide sizes. A kept size bigger than the desktop is ignored. `/width` and `/height` win.
- FRAME LIMIT: the screen's own rate (vertical sync, the default), 30, 60, 90, 120, 144, 165, 240, or none. Drawing
  only: the game is still computed 30 times a second, and drawn in between ("High refresh rate" below). A limit equal to
  the screen's rate leaves the timing to the screen.
- DRAW DISTANCE: how far away objects still appear, near (150) to furthest (8142); the original's detail levels give
  150 to 750. Far (750) is the default. Drawing only: races compute the same (near, far and furthest compared).
- RENDERER: **SDL GPU is the default**, with Direct3D 8 to choose in the 32-bit Windows program (from the next start).
  Every scenario was compared between them (PORTING.md "Graphics") and nothing speaks for Direct3D 8 as the default. If SDL cannot
  open the graphics card, Direct3D 8 is used by itself. `LR2_GFX=d3d8|sdl` overrides the choice.
- The detail level applies from the start. The original showed 10 on the page but drew at 8 until a save was loaded or the
  slider moved.
- `/stretch` (the harness) keeps the original menu page, sizes, distances and Direct3D 8.

## No explanations on the pages (owner, 2026-12-23)

"Let's remove the random explanatory text from menus." For every page of the game's menus, the launcher and the site:

- No text that says how to use the page or what a feature is. Titles, labels, values, states, errors with their reason, questions
  before something is lost, and legal texts stay. The original's texts stay.
- What nobody could find otherwise and needs is said in a few words (FIRE WITH NO WEAPON, FROM THE NEXT RACE, DONE. NOT SAVED YET).
- Longer explanations belong in the README files. A line for states and errors is empty until there is one; the menu's box may
  change its size for it (`cMenuBox::Update`).

## The launcher: decided, review

Asked by the owner on 2026-12-23: takes the disc, sets the first settings, and the room service's address. How it works: LINUX.md "The launcher".

- It is the program itself, not a second one: one download, one place for each setting, and no pad code twice. `/setup` opens it;
  `launcher.sh` (Linux package) and `Launcher.cmd` (beside the Windows program) do so without typing.
- It comes by itself once, until PLAY: with no game files, or with files but no `plus.cfg` and no switch. Who has played before does not
  see it. In Steam with launch options and files already there it does not come either; add `launcher.sh` for that.
- The owner's disc needs no unpacking: the game lies loose on it. The archives are read all the same, for editions that differ.
- What was chosen in the launcher goes before a `game` folder beside the program (it was the other way round).
- A program that lies in the installed game's folder always uses that folder; the launcher then does not offer another.
- **Language**: the disc has the texts of all nine, but the American program never offered them. The launcher does, when the files have
  more than one. Plus's own words stay English. The game's menu still has no row for it.
- **Room service**: `wss://rooms.goldenbrick.racing` is built in (desktop only; the site tells the web build). Order: `/roomserver`,
  `LR2_ROOMS`, `plus.cfg` (`rooms ADDRESS`), built in. Nothing is asked until the player checks, or opens or joins a room.
- An address without `wss://` gets it; `https://` becomes `wss://`.
- Tests cannot reach the real service: a script's run asks only one on the same computer.

## Car shadows end at the ground: decided, review

- With image quality at 9 or 10 (and detail at 10) a car's shadow is a volume. The original's is 50 units long and open at its end, so it
  went through a road and showed on what is under it: in Dino Island's volcano the spiral's turns are about 25 units apart.
- Here it ends a little past the first road, ground or building below the car, and is closed there. Drawing only. `/stretch` keeps
  the original's. At image quality 8 (the default) and below the shadow is a flat texture, as in the original.

## High refresh rate: decided, review

- **The simulation stays at 30 ticks a second.** It always was fixed: `GetPhysicsFPS` is 30, and the main loop runs as many
  ticks as the clock asks for, whatever the frame rate. (Menus and loading
  do go on by the frame.)
- Why not 60 or 120: the driving is tuned for 30. With the tick rate changed and nothing else, the same keys give another
  game: the player's speed one second after the start is 6.0 at 30, 7.9 at 60, 9.9 at 120 (Sandy Bay), and the other worlds
  are alike. It would also double what a rollback re-runs in the same time (NETWORKING.md "Rollback": 8 ticks in 8 to 12 ms).
- **Pictures between ticks.** The original already draws cars, bricks, wheels and the camera between their last two ticks.
  Everything else stood still for a tick: at 90 a second, two pictures of three. Now particles, the pictures and texts over
  the race, bones, the sea and other water, rain, clouds, pickups, flames, weapon effects, spinning scenery and the camera's
  shake are blended too (`src/Engine/Render/Sub Frame.h`, `port/sub_frame.cpp`).
- The blended values are put in just before a frame is drawn and the exact ones back after it, so no tick sees them. They
  are outside netplay's snapshots, and netplay's own tick loop uses the same calls.
- As in the original the picture is up to one tick (33 ms) behind the simulation.
- Still in steps of 1/30 s: animated textures (picture by picture), lightning, tyre marks, the thunderball's blast and shooting
  stars.
- The original's shockwave sparks flew off above 60 frames a second (each drawing moved them on from the last); mended.
- A picture's colour is blended only while it stays the same picture: the menus' backgrounds change both at once, and flashed red or
  yellow for a frame. Test: `tools/flash_test.py` looks at every frame of a walk through the menus.
- What a menu's slot shows is blended from where that thing was, not from what the slot showed before: cars to choose from came
  apart, bricks jumping up and down, whenever the car changed or the builder's row moved on. A car not there a tick ago is not
  blended, nor are the builder's cameras and driver when the car changes. Test: `tools/carselect_test.py`.
- Off under `/stretch`. Test: `tools/rate_test.py` runs the same race with one and with several frames a tick and compares the
  state of every tick.

## Multiplayer decisions (owner, 2026-12-22): built (2026-12-22)
- A player who drops mid-race: their car is removed (no computer takes it over). "Netplay" below.
- Joining a room with a race running is allowed: the newcomer spectates it, then joins the lobby. "Watching a race" below.
- Finish limit stays 30 s after the winner.
- Grid: the first race by rating, the best at the back (owner, 2026-12-23; before: random), then the last result, winner first.
- Catch-up (tour): the bottom third (rounded down, at least one) takes an extra upgrade card. "The tour for several players" below.

## Special vehicles in the main game (owner, 2026-12-22), to build after the multiplayer decisions
- Walkers, blimp and shuttle are picked in car select and the lobby (not only /playas), and work online and in split screen.
- Walker handling improved (they weave; only Sandy Bay 1 has been lapped).
- Fairness: every weapon affects walkers (bloodhound, oil too); Berg has neither weapon immunity nor a shield (owner, 2026-12-22,
  after playing: no ice spikes and no shield, he is a car in all but looks, sound and how damage shows).
- The owner's other wishes after playing (2026-12-22), all built: the shuttle of real bricks, with all its fins and rocket sounds;
  a higher camera for the red mech and Berg.
- Built: the red mech ("Brick-built walkers"), the shuttle ("The shuttle"), Berg and the blimp ("Berg and the blimp"), the plane
  and the dinosaurs ("Dino Island plane and dinosaurs"), the Mars 3-wheeler and the two big walkers ("Chopped vehicles").
- Mechs are built from real bricks and lose them like cars (owner likes the look). Next the hopper and beast (and the boss mech if the 35 loose brick limit allows). Berg instead shrinks with each hit until he pops into a
  minifig; popped or wrecked works like a car: on foot until a repair lane, which restores him.

## Brick-built walkers (the red mech): decided, review

- In car select and in the lobby it is under PLUS ("Lobby selection screens"); `/playas bricks` puts it
  in place of the chosen car (arcade, quick, league). Any race that has car select, split screen, battle and online.
- Underneath it is a car: speed, steering, jumps, weapons, rage boost, repair lane, wreck and driver on foot are the car's
  own and so are the computer drivers' weapons against it. No start wheelie, engine, tyre marks or wheel dust.
- 35 bricks come off, the outermost of a limb first and near the hit first (the side a missile, a car or a wall came from,
  for a second after it). 16 black and grey ones never do: it runs on them until its health is gone.
- Legs: a foot that is down stays where it is on the ground; stride and step rate follow the speed, so at full speed it
  runs. It stands with its feet under it, sets them on slopes, hangs them in the air and gives at the knees on landing. The
  body stays half way between the road's upright and the world's and leans into speed and turns.
- Sounds: the Martian mechs' own steps, joints and start, quiet when it walks slowly, louder with speed.
- The camera stands and looks higher than a car's (`m_LookUp`, `m_EyeUp` in the layout), so that the road shows over its back.
- It is a brick set like any other, recognised by its bricks, so saves, the lobby and netplay carry it unchanged. All
  players need this version (the version check sees to that). In the original's mode (`/stretch`) it is not offered.
- Another walker is one more table in `Plus Brick Walker Layout.h`: pieces, frame, one to four legs, seat, sounds.

## The shuttle: decided, review

- Built of the car builder's bricks like the red mech, by the same code: a layout without legs, which hovers. 35 bricks come off,
  the outermost first and near the hit first, and come back in the repair lane; six (black plates and bricks, the engine fans) stay.
- After the shuttle on Mars and at Sandy Bay's rocket jump. That model has one tail fin, leaning to one side, and none on the other:
  so it is in the game's own data. This one has a pair. Its cargo bay is three studs shorter, else it would be longer
  than any car. The driver sits under the canopy and is seen.
- It drives as a hovering car, leans into turns and lifts its nose as it gains speed.
- Sounds: no engine. The game has no sound named for a rocket; these are the two that the shuttle's own launch at Sandy Bay's rocket
  jump plays: `engines\rageboom` when it sets off and `engines\looped\rageloop` all the time, louder and higher with speed.
  They are also every car's rage boost, which the shuttle has on top.
- In car select and in the lobby it is under PLUS with the others; `/playas shuttle`, `/netcar 103`.

## Berg and the blimp: decided, review

- In car select and in the lobby, under PLUS, in this order: red mech, Berg, blimp, shuttle, T-Rex, stegosaurus, triceratops, pteranodon, sea plane, 3-wheeler, red walker, four-legged walker, Mars boulder.
  `/playas berg|blimp` puts one in place of the chosen car (arcade, quick, league), `/netcar 101|102` in a room.
  Everywhere a car can be chosen, split screen and online included.
- Underneath each is an ordinary car, as with the red mech, and recognised in the same way, by a brick set of its own. So
  Berg drives and fires like a car: speed, steering, jump, rage boost, pickups, repair lane. All players need this version.
- **Berg** has no bricks. His size is his health: full size down to 0.4 of it, collision box too, within a third of a second
  of a hit. Crashes count as they do for a car. At no health he pops into a puff of snow and the driver goes on on foot. The
  repair lane brings him back small and he grows there; nowhere else.
- Nothing else sets him apart: no ice spikes and no shield of his own, in any mode. Weapons, a tour's cards and the shield upgrade
  act on him as on any car.
- He runs in step with the ground, stands when he stops, leans, and keeps half way between the road's upright and the
  world's. Steps, "ow" and the pop have his own sounds, higher the smaller he is; no engine. His camera is higher than a car's.
- **The blimp** is drawn in place of the bricks, wheels and driver. Twelve loose bricks in its colours fly off as a car's do and
  come back in the repair lane; the model stays whole until the wreck. It sounds like a snow scooter. No tyre marks or
  wheel dust. Parts of the model reach beyond the collision box. It is Sandy Bay's Adventurers airship, its propellers turning.
- In the original's mode (`/stretch`) none of these is offered.

## Playable walkers (v1 item 4, the Mars boss mech): decided, review

- Berg was one of these; he is a car now, see above.
- Selected by `/playas mech`; arcade, quick and league races only. Not adventure (story and boss scripts expect a car
  and a rider there), time attack (the ghost would be a car), battle, bonus games, split screen or network.
- It keeps its boss ability, the shield when hit by a weapon (now outside adventure too).
- It collects pickups and fires weapons 1-7 like a car. AI weapons that need a car in driving mode (bloodhound lock, oil
  slick) still pass walkers by, as they do the bosses.
- Speed and jumping are the boss walker's own. Start grid place is the player's usual one (the mech drops in from 10
  units up, as the boss does).
- No rage boost and no start boost (the walker classes have neither); the rage ring stays on the HUD.

## The other walkers (red mech, hopper, beige beast) and walker steering: decided, review

- `/playas redmech|hopper|beast`, in the same races. In the game they are scenery on Mars (`cLegoStomperMech`); here they
  are other bodies of the played boss mech, so they have its shield, weapons and controls, and no jump.
- Size: the red mech at 0.4 and the beast at 0.28 of the scenery's size, the hopper at 0.8 (at full size they are bigger
  than the houses and stick at the start gate). The drawing and the collision boxes shrink together.
- Speed: a steady 45 at a full run (the boss mech's own reaches 56). Their clips' root motion is 4 to 20 units a second,
  and the hopper's jerks, so it is not used. Each has the scenery walker's step sounds. The beast's model faces the other
  way and is turned half round.
- Steering, all walkers (the boss mech too): a human's turn now follows the steering value (before, full rate
  whenever it was past 0.1, so a key kept turning while it ramped down), and a walker slows to 0.65 at full turn. The top
  turn rate is the boss's own.
- Checkpoints: a played walker's height is left out of the gate test (within 25 units): the boss mech walks high enough
  to pass over gates uncounted. It stays as big as before.
- A lap by key input works for all five on Sandy Bay track 1 (scripted keys along `tools/steer/sandybay_walker.txt`). It
  is still harder than in a car: the walkers weave, and the boss mech's first lap took about 2.5 minutes or more. No other
  track was lapped.

## Tour (v1 item 3): decided, review

- `/tour` on the command line; One Player then shows TOUR in Arcade's place (the menu has no free row, and without the
  switch the screen must stay as it was). Name, driver and car as usual, then the races start.
- Five races, run as a one-player league: a random track 1-4 of Sandy Bay, Arctic, Dino and Mars in that order, then
  Xalax track 5 one against one with Rocket Racer (the adventure's boss car and driver). Default laps.
- Points, not win-to-continue: every race leads to a card and the next one; the post-race screen counts wins as a league
  does. Beating Rocket Racer wins the tour ("TOUR WON!", else "TOUR OVER").
- After each of the first four races, one of three random cards (maximum held): ENGINE (engine upgrade +0.2, 5), GRIP
  TYRES (tyre upgrade +0.3, 4), ARMOUR (shield upgrade +0.4: crash damage x (1 - 0.9 v), 3), TURBO (boost meter fills in
  25 / 12 / 8 s, 3), OIL SLICK and ICE SPIKES (fire with no weapon held, once in 8 / 4 / 2.7 s; with both they take turns,
  3 each), MARS SHIELD (a weapon hit is blocked, then 12 / 6 s before the next, 2). Oil and ice go on whatever the car
  stands on (road, bridge); pressed in the air, nothing happens and nothing is used up. No separate "top speed" card: the
  only speed factors in the game are the engine's and the boost's.
- The cards last for the tour only and are not saved; a tour in progress is not saved either. The adventure save is not
  read or written by any of it.
- The other drivers get no cards. Catch-up is off in a tour (it would hide what the cards do).

## Netplay, first version (v1 item 2): decided, review

- Started from the command line (`/host`, `/join address`); both games then show the lobby (below). How and what was measured:
  [NETWORKING.md](NETWORKING.md).
- Two to eight players and nobody else: no computer racers, no Rocket Racer. No battle, adventure or `/playas`.
- Each screen shows its own player only, with that player's HUD, place, map and results.
- Everybody uses player one's keys and devices.
- Input delay 2 to 5 ticks (67 to 167 ms) by the longest round trip, rollback window 8 ticks. The leader's delay and graphics
  detail level apply.
- Catch-up is off, and so are the cheats that touch the race ("Cheats"). Force feedback only for the own car.
- **Finish**: once the first is in, the others have 30 s, with a countdown; then the race ends and the places are as they are.
  **Grid**: the first race's by rating, the best at the back ("Rating"), after that as the last race ended, the winner in front. Who was not in that race stands behind.
- No pause while others are racing. After the finish each goes back to the lobby; once all others are gone, the game goes on alone
  (its pause menu has quit).
- A player leaving or lost (5 s without a datagram): a message, and the car is gone, with driver, held weapon and dot on the map;
  what it had fired and bricks lying on the road stay their time. Those behind move up a place, and the race does not wait for it.
  Who had finished already keeps his place, and his car stands where it is. Who is out of step with most of the
  others leaves the room and drives on alone, the only car left; there is no resynchronisation.
- All need builds of the same sources and the same game files, byte for byte (hashes are compared); Windows x86 and Linux mix.
  Windows x64 compiles, not run.
- A rollback restores the heap and the game units' globals except the Direct3D ones; re-run ticks start no sounds, music,
  commentary or force feedback, and afterwards the playing voices are matched to what the corrected ticks made.
- While netplay is on, the game's heap hands out zeroed memory.

## The multiplayer lobby: decided, review

- A page of the game's own menu. MULTIPLAYER > ONLINE leads to it by room code; under `/host` or `/join` it is shown instead of
  the main menu.
- Three pages: LOBBY (mode, track, ready), YOUR RACER, PLAYERS. The list of players with ready, connection and points is beside each.
- The first player leads. The leader picks the mode (single race, league, tour) and the track or world; the others see them greyed.
  League here is the four tracks of one world in order. **Battle is not offered**: its end and its scoring are a different
  game manager that netplay does not run yet.
- On PLAYERS the leader makes somebody else the leader or removes him from the room; the removed cannot come back in that room
  (until they restart the game). When the leader leaves, the player with the lowest number leads.
- Laps are the track's own (`/netlaps n` changes them).
- YOUR RACER: left and right choose the name (from fixed words, for example TURBO FOX). CHOOSE DRIVER and CHOOSE CAR open the
  adventure's screens ("Lobby selection screens"). All worlds are open here, whatever the adventure has unlocked. No typed name is
  shown to anybody.
- **Emotes** instead of chat: eight fixed phrases, on F1 to F8; T shows the wheel; on a pad the right stick points at one and
  letting go says it. Not remappable; a key or stick the player has bound to something else is left alone. One a second.
- A choice that changes (mode, track) takes READY back. The race starts when all, two or more, are ready.
- Points per race: how many finished behind (7 for the winner of eight). Standings stay on the lobby until the next series.
- LEAVE ends the connection and gives the main menu. A series goes on with those who are left; who comes in during a race watches it first.
- What the lobby writes: the game's own in-memory copies of the builders' results (saved cars, drivers), as in a
  one-player visit to them. Nothing goes to disk unless the player saves from the main menu.

## Watching a race: decided, review

- Who comes into a room while a race runs is shown A RACE IS RUNNING, and a second or two later the race,
  a tenth of a second behind the others. After it the lobby, and the next race with everybody.
- The view starts at who leads. Left and right (or the target keys) go to another player; if the one watched leaves the race, the
  view goes on by itself. HUD, place and map are those of the player watched, whose name is below.
- The pause key leaves the race for the lobby; that race is not shown again.
- A spectator takes one of the eight places of the room. Emotes go both ways. While a race loads, the door is closed for a moment.
- If all who race have gone, the spectator is back in the lobby. A spectator leads the room only when nobody races.
- Who lost the connection in a race may come back into the room and watch the rest of it, once his own race alone is left.

## Online in the menu: decided, review

- **MULTIPLAYER in the main menu now opens a page with SPLIT SCREEN and ONLINE.** The page and its texts are the original's, which
  never showed it; SPLIT SCREEN is what MULTIPLAYER was. Under `/stretch` the menu is as it was.
- ONLINE has OPEN A ROOM, ROOM CODE, JOIN THIS ROOM and BACK. The code is typed, or set with left and right for a pad.
- LEAVE gives the main menu.
- The room service is `wss://rooms.goldenbrick.racing`, or what the launcher says ("The launcher"). Without an address (the web build on a site
  that names none) the page says ONLINE PLAY IS NOT SET UP IN THIS VERSION.
- Two who cannot connect play through a third player; nobody is told. If there is none: CANNOT CONNECT TO THIS ROOM.
- The players of a room learn each other's internet addresses. The site's Read Me and the Linux package's README say so; ONLINE no longer does ("No explanations on the pages").
- Libraries, beside the program: `lr2online.dll` / `liblr2online.so` and `cacert.pem`. Without them all else works.

## Rating (owner, 2026-12-23): built; the details decided, review

"And how about a multiplayer elo rating? It'll just be stored locally so easy to cheat, but it's not that serious lol", and: "sort the
initial grid by elo reverse so best player is in back".

- Everybody starts at 1000. Each keeps only their own, in plus.cfg (`elo`, 100 to 3000), so the site's "Download everything" has it.
  In a race all compute from the numbers that each told the others in the lobby.
- After a race every pair of racers counts as one game of Elo (scale 400); the change is 32 times the mean of (result - expected). So at most
  32 whether two or eight race: between equals +16 for the first, -16 for the last, nothing for the middle.
- **Every online race counts**: single, each of a league, each of a tour (cards and all), laps as they are. Split screen on one computer
  does not: it has no online players, and online there is one player for each computer. Who watches is not rated.
- **Who leaves, or whose program ends, in a race** is behind all who stayed. The loss is written when the race starts and replaced at the
  finish, so ending the program does not help. Who leaves after their own finish keeps their place.
- **A lost connection**: who falls out of the room themselves (or out of step) keeps the old rating; for the others they were last. If all the others
  fall silent, nobody can tell whose connection it was, so those count for nothing; those who said goodbye count as beaten once the
  one who is left finishes. Pulling the cable therefore saves a rating: accepted. If the leader goes, the race and its rating go on.
- A race that nobody finishes changes nothing; nor does leaving while the race loads.
- **First grid**: the lowest rating in front, the best at the back, equal ones in random order. "First" is a room's first race; later ones, a new
  league or tour included, start as the last race ended. The leader makes the grid from the same ratings and sends it with the race.
- Shown: the rating beside each name in the lobby; on the results page, below the box, places, new ratings and changes.
- What another player says of themselves is only range checked: a false number changes at most 32 points of others in a race.

## The tour for several players: decided, review

- MODE: TOUR in the lobby. Five races drawn once for all (a track of Sandy Bay, Arctic, Dino and Mars, then Rocket
  Racer's), back to the lobby after each. No `/tour` switch is needed.
- Before races 2 to 5 each player takes one of three upgrade cards: three lobby rows turn into them, and the line below
  says FIRE WITH NO WEAPON for the two that have to be fired. Each player is offered their own three and does not see the other's picks until
  the race. A card only changes its owner's car. The same cards and limits as the one-player tour.
- **Catch-up**: after each race the third with the fewest points in the tour so far (rounded down, at least one) picks one more. So
  one of two to five players, two of six to eight. Of two with the same points it is who was behind in the last race. The
  row then says PICK 2 UPGRADE CARDS. "The bottom" could also have meant the last race only: decided, review.
- Who comes into a running tour picks one card for each race that is done, and has no points from them.
- The last race is on Rocket Racer's track, without him.
- Standings are points over the five races, for each race the number of racers finished behind. The most points win the tour.
- Driver and car may be changed between races once the card is taken.

## Save slots (asked by owner 2026-12-22; built, the details below decided, review)
- Several saves, picked from the menu: new, load, copy, delete (with a confirm), each with its own autosave and backups.
- A slot is labelled by its minifig and progress (golden bricks, world, date), so no typing is needed.
- The existing GameSave becomes slot 1, untouched. Slots are plain files that can be copied in and out.

- LOAD / SAVE is one page with eight slots: left and right on SLOT look through them. Files: `Saved Games/GameSave`, `GameSave2` to
  `GameSave8`. The slot last loaded or saved is loaded at the next start (`slot` in `plus.cfg`).
- SAVE GAME writes the slot in play only; COPY goes to the first empty slot.
- NEW GAME in 1 PLAYER goes to the slot in play if that has no adventure yet, else to the first empty one, and starts with nothing
  won; settings stay. All eight full: it cannot be chosen, and a line says ALL SLOTS ARE IN USE. On the LOAD / SAVE page it goes to the empty slot shown.
- A new adventure is saved as soon as its world is there. One that is left before that leaves the slot in play as it was.
- Nothing is destroyed: DELETE moves the slot's files to `Saved Games/Old saves/`, with date and time in the name. A damaged file is shown
  as such, cannot be loaded, and is moved there before anything is written in its place.
- `/stretch` has the original's page and `GameSave` only.
- Test: `tools/slots_test.py` (keys, gamepad and mouse; also under Wine): after each run every save that was there before must still be somewhere.

## The mouse in the menus: decided, review
- The original has a pointer for all menus (hover, click, right click for back, sliders, the name's letters, the builders' bar) and never
  switches it on. Plus does, but not with `/stretch`. In a window it is the system's pointer; in full screen the game's own, there once the mouse moves
  and gone at the next key or button.
- On the results of a race and the tour's cards as well.
- Not by mouse: the pause menu in a race, placing bricks in the car builder, and skipping its introduction (20 s, or ENTER).

## Autosave: decided, review

- Writes the game's own `GameSave` (story and settings) in adventure mode: after a race or bonus game, and whenever the
  progress changes (golden bricks, unlocks, bonus rewards, a new world, a new car). Never between worlds, before the new
  world's car is built. Single races and settings changes on their own do not write.
- Each slot has its own `.bak`: the file before this run's first save to it. `.previous`, the adventure a new game replaced, comes only
  with `/stretch` now: otherwise a new game takes a slot of its own. `/noautosave` turns it off.

## Dino Island plane and dinosaurs: decided, review

Asked by the owner 2026-12-22: picked in car select and the lobby like the other special vehicles, drive like a car, no engine
sound, online and split screen. Shrinking like Berg and the plane of bricks were proposals, not confirmed.

- Five: T-Rex, stegosaurus, triceratops, pteranodon (all of Dino Island's living dinosaurs) and the sea plane. In car select
  and in the lobby under PLUS. `/playas trex|stegosaurus|triceratops|pteranodon|plane`,
  `/netcar 104` to `108` in that order. All players need this version.
- Left out: the three still dinosaurs that stand in Dino Island's foyer (the same animals, without bones to move), and the
  planes and the helicopter of the Arctic (not Dino Island).
- Underneath each is an ordinary car, as with Berg: it drives and fires like one, and every weapon acts on it as on one.
- **The dinosaurs** are Berg's code with other figures: size is health, down to 0.4, then they pop into a puff in their colour and
  the driver goes on on foot; the repair lane brings them back small and they grow there.
- The T-Rex runs as its clip does. The stegosaurus and the triceratops only have a slow walk: at speed it is played faster, their legs
  swing further than in the clip and they bound, a gallop. They stand on straight legs. The pteranodon flies low over
  the road, banks in turns and flaps faster with speed; it is a car all the same, so it does not fly over anything.
- Sounds: no engine. The game's own steps (those its T-Rex and stegosaurus tread with), and its roars and bird calls when they
  are hit, when they pop and when a rage boost starts. The stegosaurus has the triceratops' roar, lower.
- **The sea plane** is built of the car builder's bricks by the shuttle's code: 35 come off, 24 stay (keel, middle of the wing,
  propellers, struts). After the plane at Dino Island, but shorter and with narrower wings, else it would be far larger than a car.
  It hovers on its floats, the driver sits behind the windscreen and the propellers turn faster with speed.
- Its sound is the one that plane has in the game (`engines\looped\planeidl`), louder and higher with speed. It is an engine's, but it is
  the plane's own.
- Cameras stand higher than a car's, so that the road shows over their backs.
- Car select had room for 80 cars and could be given 82 (all prebuilt, 40 own, two unlocked, the special ones); now 128.

## Chopped vehicles (the Mars 3-wheeler, the big red walker, the four-legged walker): decided, review

Asked by the owner 2026-12-22: drivable like the other special vehicles; the walkers big, "janky and kinda weird"; brick-built by
chopping the game's own models into new bricks, if that works. It does, and all three are made that way: none has a stock piece.

- In car select and in the lobby under PLUS: 3-WHEELER, RED WALKER, MARS CRAWLER (four legs). `/playas fourlegs|redwalker|3wheeler`, `/netcar 111|110|109`. All players need this version. The small brick red mech and
  `/playas redmech|beast` are unchanged.
- **Chopping**: when the vehicle is loaded, the game's model is sorted into what hangs together in it, large parts are cut at planes, and
  every chunk becomes a model of its own. The repository only has the numbers of the parts and the planes (`Plus Chop Table.h`).
- Chunks fall off, lie on the road and come back in the repair lane like bricks: 30 of the 3-wheeler, 34 of the red walker, 35 of the
  four-legged one (35 is the most the brick format takes), the outermost of a limb first and near the hit first. The rest never comes off:
  it goes on that until its health is gone, then the driver is on foot. A chunk is bigger than a brick, and hollow.
- Underneath each is an ordinary car: speed, steering, weapons, collision box. So the walkers' legs go through things that a car passes.
- **Size**: the 3-wheeler 0.85 of its model, about a car; the walkers as big as they stand on Mars.
- **Low ceilings**: a walker shrinks while something is over it, ahead of it or between it and its camera, down to 0.27, and grows again after.
- **Gates**: in the Mars boss race only the start lights are tall; its checkpoints are the usual posts. When a walker races, every track
  gets those start lights, and the banners over the road hover 16.6 higher where there is room above them. Checkpoints count as for a car.
- The walkers move as their clips do; the four-legged one's clip is a slow walk, played faster and with a longer swing.
- Sounds: the 3-wheeler has a car's engine, the walkers have the Martian mechs' steps and no engine.
- Cameras stand further back and higher with the walkers' size. Known: scenery without collision (a blue pipe on Mars) is not seen by them,
  so the camera can pass through it.

## Mars boulder (decided, review)
- A boulder from the cave behind the waterfall on Mars (`waterfall_rock.md2`, at .72 of its size there), the driver on top.
  In car select and in the lobby under PLUS, the last;
  `/playas boulder`, `/netcar 112`. All players need this version. Split screen, online, arcade, quick and league races.
- Underneath an ordinary car: speed, grip, weapons, pickups and health are a car's.
- It rolls as far as it travels. The driver looks ahead and runs against the roll: backwards when it rolls forwards,
  forwards when it reverses. The pace follows the speed. The driver leans and shuffles to the side in a turn, stands when it stands,
  and waves both arms in the air and after a hit.
- Damage: 24 chips (`s_BoulderChips` in `Plus Chop Table.h`) fly off as a car's bricks do and lie on the road; a smaller rock
  is left inside. The lost corners count: rock and driver sit lower where chips are gone. At no health the rock is gone and the driver is on foot; the
  repair lane brings it back, chip by chip.
- Sounds: no engine. The game's own rumble of driving on grass, louder and higher with speed, and a knock now and then
  as an edge comes down. Dust behind it.
- Camera further back and higher than a car's, so that the road shows over the driver.

## Opening and joining a room (owner, 2026-12-23): built; decided, review

- Asked for: no delay and no unasked jump to the driver and car screens.
- OPEN A ROOM and JOIN THIS ROOM answer at once: a page OPENING A ROOM or JOINING ROOM ABCDEF with something that moves and CANCEL (Esc, B and right
  click too). A second press right after the first does nothing. If it fails, back to ONLINE with the reason; a typed code is still there.
- Then the lobby, and it stays: the room's code large at the top, C or a click on it copies it (not by pad); the list of players, each READY (green) or
  NOT READY.
- **DRIVER AND CAR** is a row of the lobby and opens YOUR RACER. Without it a player has the driver last built (or a ready-made one) and a
  prebuilt car by chance, so READY is possible at once. The choice stays until the game ends.
- After a race the lobby comes directly; the main menu was there for a second before.
- The mouse works on the results page (BACK TO THE LOBBY, NEXT RACE ...) and the tour's cards, in races of one player too; not under `/stretch`.
- Right click goes back on the lobby's pages.

## Lobby selection screens (owner, 2026-12-22): built; the details decided, review

- Asked for: minifig and car are picked in the fancier adventure-mode screens; car = first the world, then its prebuilt cars; no
  building in the lobby, but players can bring cars they have built; the special vehicles in their own "Plus" category.
- YOUR RACER > CHOOSE DRIVER opens the character builder; CHOOSE CAR opens CARS FROM (the five worlds and PLUS), then that world's cars in the car
  builder's row, without the rest of the builder. Each starts at the driver or car he had. The tick ends it. (Nobody is asked on entering a room any more.)
- Back (Esc, B, right click): from the driver or the worlds to the lobby, from the cars to the worlds. What was not finished
  changes nothing.
- **Own cars** stand behind their world's prebuilt ones: the garage of the save slot in play, and the car the adventure drives in
  that world if it is not in the garage. The bricks go to the others; no player needs the other's save.
- The lobby's rows for eight ready-made drivers and all cars in one line are gone.
- **Car select** (arcade, quick, league, split screen) has a second row, "CARS: SANDY BAY" ... "CARS: PLUS": left and right (or a
  click) change it; the row above goes through that category only. Under `/stretch` it is the original's one list, without PLUS.
- Right click goes back in the character builder too, in the adventure as well; not under `/stretch`.
- The special vehicles are shown without a driver on these screens, framed by their own size.

## Cheats (asked by owner 2026-12-23: a menu, "always alien", wide angle by default): built; the details decided, review

- Where: GAME OPTIONS > CHEATS (the row the European versions have for LANGUAGE), and CHEATS in the pause menu of a race or an adventure
  world. SWITCH ON OR OFF has the lasting ones, UNLOCK AND AWARD the ones that happen once; a race's pause menu goes to the
  switches directly. Keyboard, pad, mouse (a click on the name or on ON / OFF).
- Switches: ALWAYS ALIEN, WIDE ANGLE, VIEW FROM ABOVE, MIRRORED, SUPER SPEED. Kept in `plus.cfg` at once (`alien`, `wideangle`,
  `topdown`, `mirror`, `superspeed`, 0 or 1), not in the save: they are the player's, not the adventure's. The button codes still work,
  change the same settings, and the page shows it. The mirror's code still needs the original's `/fol`; the page does not. The camera's
  and the mirror change in the middle of a race; the alien and super speed from the next race or world on (the page says so).
- WIDE ANGLE is on until the player turns it off, which is kept; a `plus.cfg` from before counts as never chosen. `/stretch` is the
  original: all cheats off at the start, codes only, nothing kept, Mars only for the alien, no page. The gate and the comparisons with
  the original run with `/stretch`, so the new default does not reach them.
- ALWAYS ALIEN is off by default. It is the alien the original's cheat takes, in every world: races (both players of a split screen, a time
  attack's ghost), adventure, on foot, cutscenes, the page before a race, the car builder, the lobby. Looks only: name, voice, car and save
  stay the player's. So on Mars too he keeps his car; the original also gave him a Martian one. The driver himself is still
  shown where he is chosen or told apart: CHOOSE RACER, the character builder, the save slots. Text boxes show no portrait for an alien.
- Unlocks: EVERYTHING, TRACKS (left and right: ALL or one world), BONUS GAMES, CAR UPGRADES, HIDDEN BRICKS; the last two only in an
  adventure. Each asks first, NO is preselected. They do what the codes do: in an adventure they change it (autosave writes that), elsewhere what
  the menus offer, which LOAD / SAVE > SAVE GAME keeps. EVERYTHING in the menus adds the bonus games, which the code forgets.
- Left out: the stream replay and store codes, which are developer's tools.
- Online: WIDE ANGLE and VIEW FROM ABOVE are each player's own. They move only the camera; two players with different ones stay equal in
  every tick (`tools/netplay_test.py --unlike 64`: the joiners have every cheat the other way). MIRRORED and SUPER SPEED are off in an online
  race and back after it: the one turns the steering of all racers inside the tick, the other is a better car. The alien goes with
  driver and car, so all see it; YOUR RACER has a row for it. Codes do nothing in an online race, and its pause menu has no CHEATS.
- Code: `Front End/Plus Cheats.h`. Test: `tools/cheats_test.py` (pages, codes, `/stretch`, unlocks and saves, and that the camera's cheats and
  the alien leave the racers as they are, to the bit).
