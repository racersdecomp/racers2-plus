# What Plus adds, and what was decided

New features on top of racers2-portable. Features use the player's own game data; nothing of the game is in the repository.
**"Review"** marks what was decided while building and the owner may still change. What is open or untried: [STATUS.md](STATUS.md).

`/stretch` is the original's mode: none of this is on under it, and the comparisons with the original run with it.

## The owner's list and decisions (2026-12-22, 12-23)

First version, all built but the last item:

1. Widescreen and ultrawide, full native resolution (PORTING.md "Screen size and shape").
2. Online multiplayer: rollback, peer to peer, ideally with no server of our own.
3. A tour in the spirit of "Galactic Racer": one random race per world, the finale on the Rocket Racer circuit, an upgrade card between races.
4. More playable models: the blimp, the spaceship (the Mars shuttle), the Martian walkers, Berg. The postman's house waits: a small easter
   egg, and which building it is is not known.

Multiplayer:

- Crossplay between all platforms Plus runs on, the browser included (WebRTC data channels everywhere). Up to 8 players in a lobby.
- No text chat, no public list of rooms: nothing to moderate. Emotes instead. Names were from fixed words at first; since 12-24 a player types one ("Player names").
  They are shown to the players of a room only, whom somebody has given its code.
- Join by room code. A Cloudflare Durable Object per room holds the members and the leader and passes on connection details; game traffic goes
  between the players.
- No TURN relay at launch: a player who can reach both relays for a pair that cannot connect, else a clear message. The relay stays a setting, and
  failed connections are counted in testing.
- The leader chooses the mode, can make another player leader, and can remove players. Each picks a driver and a car.
- Each player has a full screen of their own, not split screen.
- No computer racers online, Rocket Racer included: the multiplayer tour's finale is players only, on his track.
- Who drops in a race: the car is removed, no computer takes it over. Joining a room with a race running is allowed: watch, then the lobby.
- 30 s for the others after the winner. Grid: the first race by rating, the best at the back, then the last result, winner first.
- Catch-up in the tour: the bottom third takes an extra card and the leader chooses from two instead of three. One reroll a race. The last race counts enough to win from behind.
- The tour is also a multiplayer mode that the host picks in the lobby.

Steam Deck (Plus is what gets played there; portable only for compatibility checks): keyboard and gamepad both live with no setting; hints
follow the one used last, with symbols for Xbox, PlayStation, Switch, Steam Deck and keyboard and a manual override; in split screen each
device stays with its player; d-pad in menus; Start pauses; full remapping, menus and pause included, with reset; rumble; suspend and resume;
native Linux build at 1280 x 800. All built ([INPUT.md](INPUT.md)). Review:

- The symbols are drawn by our own code: the pack that was wanted (Kenney "Input Prompts", CC0) could not be downloaded automatically.
- Each action has two bindings on each device; the menus' bindings are one set for both players; the original's unused VIBRATION page is
  reachable.

Also: a settings menu, with no config files or variables needed; first-run setup from a disc image or an installed folder; 90 fps and up with a fixed
simulation rate. **Not for now**: ghost sharing, photo mode.

Special vehicles: picked in car select and the lobby, online and in split screen too. Every weapon affects walkers (bloodhound and oil too).
Berg has no weapon immunity, no ice spikes and no shield: a car in all but looks, sound and how damage shows. Mechs are built of real bricks and lose
them like cars; Berg sheds shards of ice until he pops into a minifig. Popped or wrecked works as for a car: on foot until a repair lane. The
shuttle is of real bricks, with all its fins and rocket sounds; the red mech and Berg have a higher camera. Wanted next in bricks: the hopper and the beast, and
the boss mech if the limit of 35 loose bricks allows.

## No explanations on the pages

"Let's remove the random explanatory text from menus." For every page of the game's menus, the launcher and the site:

- No text that says how to use the page or what a feature is. Titles, labels, values, states, errors with their reason, questions
  before something is lost, legal texts and the original's texts stay.
- What nobody could find otherwise and needs is said in a few words (FIRE WITH NO WEAPON, FROM THE NEXT RACE, DONE. NOT SAVED YET).
- Longer explanations belong in the README files. A line for states and errors is empty until there is one; the menu's box may
  change its size for it (`cMenuBox::Update`).

## The settings menu (review)

- GAME OPTIONS > GRAPHICS: DISPLAY, SCREEN RESOLUTION, FRAME LIMIT, DRAW DISTANCE, MORE (the original page: detail level, picture quality, texture
  compression; and UI OFFSET, RENDERER). Volumes stay under GAME OPTIONS > SOUND and in the pause menu.
- Every choice is kept in `plus.cfg` in the saves' folder at once, without saving a game. B keeps them too, as EXIT does.
- DISPLAY: full screen (the default) or a window, changed on leaving the page. The new one gets the desktop's size, or three quarters of it, unless
  a size was chosen with it. `/windowed` starts in a window whatever is kept.
- SCREEN RESOLUTION: DESKTOP (full screen; the default), the driver's modes, and the usual heights in the desktop's own shape. A kept size
  bigger than the desktop is ignored. `/width` and `/height` win.
- FRAME LIMIT: the screen's own rate (the default), 30 to 240, or none. Drawing only. A limit equal to the screen's rate leaves the timing to
  the screen.
- DRAW DISTANCE: 150 to 8142; the original's detail levels give 150 to 750. Far (750) is the default. Drawing only.
- RENDERER: **SDL GPU is the default**; Direct3D 8 can be chosen in the 32-bit Windows program (from the next start) and is used by itself if SDL cannot open
  the graphics card. `LR2_GFX=d3d8|sdl` overrides the choice.
- The detail level applies from the start. The original showed 10 but drew at 8 until a save was loaded or the slider moved.

## The launcher (review)

How it works: LINUX.md "The launcher".

- It is the program itself, not a second one: one download, one place for each setting. `/setup` opens it; `launcher.sh` and `Launcher.cmd`
  do so without typing.
- It comes by itself once, until PLAY: with no game files, or with files but no `plus.cfg` and no switch. Who has played before does not
  see it. In Steam with launch options and files already there it does not come either; add `launcher.sh` for that.
- The game lies loose on the retail disc. Installer archives are read all the same, for editions that differ.
- What was chosen in the launcher goes before a `game` folder beside the program.
- A program that lies in the installed game's folder always uses that folder; the launcher then does not offer another.
- **Language**: the launcher offers what the files have, up to nine. Plus's own words stay English. The game's menu has no row for it.
- **Room service**: `wss://rooms.goldenbrick.racing` is built in (desktop only; the site tells the web build). Order: `/roomserver`,
  `LR2_ROOMS`, `plus.cfg` (`rooms ADDRESS`), built in. Nothing is asked until the player checks, or opens or joins a room. An address without
  `wss://` gets it; `https://` becomes `wss://`. Tests cannot reach the real service: a script's run asks only one on the same computer.

## Save slots (review)

Asked for: several saves with new, load, copy and delete, each with its own autosave and backups, labelled by minifig and progress, so no
typing. The existing GameSave is slot 1, untouched; slots are plain files.

- LOAD / SAVE is one page with eight slots. Files: `Saved Games/GameSave`, `GameSave2` to `GameSave8`. The slot last loaded or saved is loaded at the
  next start (`slot` in `plus.cfg`).
- SAVE GAME writes the slot in play only.
- NEW GAME in 1 PLAYER goes to the slot in play if that has no adventure yet, else to the first empty one, and starts with nothing
  won; settings stay. With all eight full it cannot be chosen (ALL SLOTS ARE IN USE). On the LOAD / SAVE page it goes to the empty slot shown.
- A new adventure is saved as soon as its world is there. One that is left before that leaves the slot in play as it was.
- Nothing is destroyed: DELETE moves the files to `Saved Games/Old saves/`, with date and time in the name. A damaged file is shown as such, cannot
  be loaded, and is moved there before anything is written in its place.

### Copy and move (decided, review)

Asked for: "can we add a "copy/move save to slot"". In the game (LOAD / SAVE > COPY / MOVE) and on the site's Saves page.

- The page shows what is in the slot chosen; it opens with the first empty one. A slot with a save asks REPLACE SLOT 3? with that save's name
  and golden bricks, NO first. What is replaced goes to `Old saves` with its backups. A damaged save can be replaced, not copied or moved.
- **Move** takes the slot's `.bak` and `.previous` along and leaves the old slot empty. **Copy** takes the save alone: the backups are the history of
  the slot it came from, and the new one starts its own with its first save.
- The slot in play and `slot` in `plus.cfg` follow a move: the game goes on, and saves by itself, where the save is now. A copy changes neither.
- If the slot in play is the one replaced, it stays in play and what is in it now is loaded; else the next autosave would bring the old one back.
- What is there is put aside first, then the save is renamed (move) or written whole (copy). If a step fails, all is put back. If the program ends in
  between, every save is still in a slot or in `Old saves`; the next start may then load another slot.
- The site's mark "Classic" follows a move, on the page and in the game there. The desktop's Classic and the original always read slot 1.

## Autosave (review)

- In the adventure: after a race or bonus game, and whenever the progress changes (golden bricks, unlocks, bonus rewards, a new world, a new
  car). Never between worlds, before the new world's car is built. Single races and settings changes on their own do not write.
- Each slot has its own `.bak`: the file before this run's first save to it. `.previous`, the adventure a new game replaced, comes only
  with `/stretch`. `/noautosave` turns it off.

## The mouse in the menus (review)

- The original has a pointer for all menus (hover, click, right click for back, sliders, name entry, the builders' bar) and never switches it on. Plus
  does. In a window it is the system's pointer; in full screen the game's own, there once the mouse moves and gone at the next key or button.
- On the results of a race and the tour's cards as well. Right click goes back in the lobby and the character builder too.
- Not by mouse: the pause menu in a race, placing bricks in the car builder, and skipping its introduction (20 s, or ENTER).

## Cheats (the details: review)

Asked for: a menu, "always alien", wide angle by default.

- GAME OPTIONS > CHEATS, and CHEATS in the pause menu of a race or an adventure world. SWITCH ON OR OFF has the lasting ones, UNLOCK AND AWARD
  those that happen once; a race's pause menu goes to the switches directly.
- Switches: ALWAYS ALIEN, WIDE ANGLE, VIEW FROM ABOVE, MIRRORED, SUPER SPEED. Kept in `plus.cfg` at once (`alien`, `wideangle`, `topdown`, `mirror`,
  `superspeed`, 0 or 1), not in the save. The button codes still work and change the same settings. The mirror's code still needs the original's
  `/fol`; the page does not. The camera's and the mirror change in the middle of a race; the alien and super speed from the next race or world on.
- WIDE ANGLE is on until the player turns it off; a `plus.cfg` from before counts as never chosen. Under `/stretch`: all cheats off at the start, codes
  only, nothing kept, Mars only for the alien, no page.
- ALWAYS ALIEN is off by default. It is the alien of the original's cheat, in every world: races (both players of a split screen, a time attack's
  ghost), adventure, on foot, cutscenes, the page before a race, the car builder, the lobby. Looks only: name, voice, car and save stay the player's, on
  Mars too (the original also gave a Martian car). The driver himself is still shown where he is chosen or told apart: CHOOSE
  RACER, the character builder, the save slots. Text boxes show no portrait for an alien.
- Unlocks: EVERYTHING, TRACKS (ALL or one world), BONUS GAMES, CAR UPGRADES, HIDDEN BRICKS; the last two only in an adventure. Each asks first, NO is
  preselected. They do what the codes do: in an adventure they change it (autosave writes that), elsewhere what the menus offer, which LOAD /
  SAVE > SAVE GAME keeps. EVERYTHING in the menus adds the bonus games, which the code forgets.
- Left out: the stream replay and store codes, which are developer's tools.
- Online: WIDE ANGLE and VIEW FROM ABOVE are each player's own. MIRRORED and SUPER SPEED are off in an online race and back after it: the one turns the
  steering of all racers inside the tick, the other is a better car. The alien goes with driver and car, so all see it; YOUR RACER has a row for it.
  Codes do nothing in an online race, and its pause menu has no CHEATS.

## High refresh rate (review)

- **The simulation stays at 30 ticks a second**, as in the original (`GetPhysicsFPS`). Menus and loading go on by the frame. Not 60 or 120: the driving
  is tuned for 30 (a car's speed one second after the start is 6.0 at 30, 7.9 at 60, 9.9 at 120), and a rollback would run twice as much again.
- **Pictures between ticks.** The original draws cars, bricks, wheels and the camera between their last two ticks. Now particles, the pictures and texts
  over the race, bones, water, rain, clouds, pickups, flames, weapon effects, spinning scenery and the camera's shake are blended too
  (`src/Engine/Render/Sub Frame.h`, `port/sub_frame.cpp`).
- The blended values are put in just before a frame is drawn and the exact ones back after it, so no tick sees them; they are outside netplay's
  snapshots. As in the original the picture is up to one tick (33 ms) behind the simulation.
- Still in steps of 1/30 s: animated textures, lightning, tyre marks, the thunderball's blast, shooting stars.
- The shockwave's sparks stay in place above 60 frames a second (in the original each drawing moved them on).
- A picture's colour is blended only while it stays the same picture. What a menu's slot shows is blended from where that thing was, not from what the slot
  showed before; a car not there a tick ago is not blended, nor are the builder's cameras and driver when the car changes.

## Sound

### Sound quality HIGH

The original's HIGH (3D sound) has the effects 14 to 20 dB under MEDIUM while the music stays, and the save keeps the choice. In
Plus HIGH uses MEDIUM's volume curve and is about 5 dB under it (the owner's choice; `c_plusCentre` in `Sound 3D.cpp`). The volumes in `plus.cfg` count
from the first sound on.

### Checkpoint sound in a crowd

The original ranks sounds without a place (checkpoint, fanfares, countdown) by the distance an earlier sound in the same slot had, so with a dozen
engines near the checkpoint is silent. In Plus their distance is 0.

### More sounds at once

Up to 64 at once, not 12 (`c_plusVoices`): every car has two engine sounds, and a race of eight wants 20 to 32.

- There are four of each impact sound, chosen by the car; before, one car's cut off another's.
- At a race's start the mixer turns itself down (`Platform::SoundLimit`), so more sounds are not louder.

### The table of sounds

Every sound an object may ever play keeps a place. The original has 512; eight red mechs on Sandy Bay 4 use 506. Plus has 1024 (`c_soundSlots` in
`PC Sound Engine.h`).

- When all are in use, a further sound is left out and its owner gets a silent one. In the original it gets none, and most callers crash. A sound without
  its sample (256 places, at most 144 seen in use) is silent too.
- `netplay_test.py` and `audio_test.py` fail when more than three quarters of either table is used or a sound was left out.
  `LR2_SOUND_SLOTS=300` tries out a full table.
- The list of all objects had 1500 places, unchecked; eight brick-built vehicles on Sandy Bay 4 make 1526. Now 4000 (`GetMaxcObjects`), and it grows when full.

## Car shadows end at the ground (review)

At image quality 9 or 10 (and detail 10) a car's shadow is a volume. The original's is 50 units long and open at its end, so it showed on roads below, as in
Dino Island's volcano. Here it ends a little past the first road, ground or building below the car. Drawing only.

## Special vehicles

Wherever a car is chosen they are under PLUS, all 50 from the start: car select (arcade, quick, league, time attack, bonus games, split screen, battle), the
lobby and online races, and the car builder, whose top row has BUILD A CAR, the garage and PLUS; so also in the adventure ("PLUS vehicles in the adventure").
In the order of the table below.

`/netcar N` puts one in place of the chosen car in a room:

| Vehicle | `/netcar` | | Vehicle | `/netcar` | | Vehicle | `/netcar` |
|---|---|---|---|---|---|---|---|
| `bricks` (red mech) | 100 | | `coasttrike` | 117 | | `beigehover` | 134 |
| `berg` | 101 | | `dumper` | 118 | | `spacebuggy` | 135 |
| `blimp` | 102 | | `lifeboat` | 119 | | `polarbear` | 136 |
| `shuttle` | 103 | | `dinghy` | 120 | | `albatross` | 137 |
| `trex` | 104 | | `firedinghy` | 121 | | `icemonster` | 138 |
| `stegosaurus` | 105 | | `coastheli` | 122 | | `firetruck` | 139 |
| `triceratops` | 106 | | `fireheli` | 123 | | `chill` | 140 |
| `pteranodon` | 107 | | `policeheli` | 124 | | `duster` | 141 |
| `plane` (sea plane) | 108 | | `newsheli` | 125 | | `freeze` | 142 |
| `3wheeler` | 109 | | `transporter` | 126 | | `ghost` | 143 |
| `redwalker` | 110 | | `arcticheli` | 127 | | `lightor` | 144 |
| `fourlegs` (Mars crawler) | 111 | | `cargoplane` | 128 | | `snake` | 145 |
| `boulder` | 112 | | `snowplane` | 129 | | `warrior` | 146 |
| `bluemech` | 113 | | `submarine` | 130 | | `rocketracer` | 147 |
| `marshopper` | 114 | | `redhover` | 131 | | `sinister` | 148 |
| `towtruck` | 115 | | `bluehover` | 132 | | `bonuscar` | 149 |
| `towncar` | 116 | | `purplehover` | 133 | |  | |

For all of them (review):

- Underneath each is an ordinary car: speed, steering, jumps, weapons, rage boost, pickups, repair lane, wreck and driver on foot are the car's own,
  and every weapon acts on it as on a car. Each is a brick set, recognised by its bricks, so saves, the lobby and netplay carry it unchanged.
- No engine sound (but the 3-wheeler, the planes and the machines below), no tyre marks or wheel dust. Cameras stand higher than a car's, so that the road shows.
- 24 to 35 parts come off where a vehicle is of bricks (35 is the most the format takes), the outermost first and near the hit first, and come back in the repair
  lane. The rest never comes off: it goes on that until its health is gone.
- They are shown without a driver on the selection screens, framed by their own size. Car select has room for 192 cars.

### Brick-built walkers (the red mech) (review)

- 35 bricks come off, 16 black and grey ones stay. No start wheelie.
- A foot that is down stays where it is on the ground; stride and step rate follow the speed. It stands with its feet under it, sets them on slopes,
  hangs them in the air and gives at the knees on landing. The body stays half way between the road's upright and the world's and leans.
- Sounds: the Martian mechs' own steps, joints and start, louder with speed.
- Another walker is one more table in `Plus Brick Walker Layout.h`: pieces, frame, one to four legs, seat, sounds.

### The shuttle (review)

- By the same code, a layout without legs, which hovers. 35 bricks come off, six stay.
- After the shuttle on Mars and at Sandy Bay's rocket jump. That model has one tail fin; this one has a pair. Its cargo bay is three studs shorter, else it
  would be longer than any car. The driver sits under the canopy. It leans into turns and lifts its nose with speed.
- Sounds: the game has none named for a rocket. These are the two of the shuttle's own launch: `engines\rageboom` when it sets off and
  `engines\looped\rageloop` all the time. They are also every car's rage boost, which the shuttle has on top.

### Berg and the blimp (review)

- **Berg** stays full size. Each hit knocks shards of ice (18 white and light blue bricks) off him, which the repair lane brings back; at no health he
  pops into a puff of snow. Steps, "ow" and the pop have his own sounds.
- **Damage shows on the figure** (the beasts all): each shard stands for a patch of the skin, which caves in jagged and darkens while the shard is off
  (`port/dents.cpp`; drawing only).
- A tour's cards and the shield upgrade act on him as on any car.
- **The blimp** is Sandy Bay's Adventurers airship. Twelve loose bricks in its colours fly off and come back; the model stays whole until the wreck. It sounds
  like a snow scooter. Parts of the model reach beyond the collision box.

### Dino Island plane and dinosaurs (review)

- T-Rex, stegosaurus, triceratops, pteranodon (all of Dino Island's living dinosaurs) and the sea plane. Left out: the three still dinosaurs in the
  foyer. The plane of bricks was a proposal, not confirmed by the owner.
- **The dinosaurs** are Berg's code with other figures: full size, brown or grey shards, then a puff in their colour.
- The stegosaurus and the triceratops only have a slow walk: at speed it is played faster with a longer swing, a gallop. The pteranodon flies low over the
  road; it is a car all the same and does not fly over anything.
- Sounds: the game's own steps, roars and bird calls (hit, pop, rage boost). The stegosaurus has the triceratops' roar, lower.
- **The sea plane** is built by the shuttle's code: 35 bricks come off, 24 stay. Shorter and with narrower wings than Dino Island's, else it would be far
  larger than a car. It hovers on its floats. Its sound is that plane's own in the game (`engines\looped\planeidl`).

### Chopped vehicles (the 3-wheeler, the red walker, the four-legged walker) (review)

Asked for: the walkers big, "janky and kinda weird", brick-built by chopping the game's own models into new bricks.

- When the vehicle is loaded, the game's model is sorted into what hangs together in it, large parts are cut at planes, and every chunk becomes
  a model. The repository only has the numbers of the parts and the planes (`Plus Chop Table.h`).
- 30 chunks of the 3-wheeler come off, 34 of the red walker, 35 of the four-legged one. A chunk is bigger than a brick, and hollow.
- The collision box is a car's, so the walkers' legs go through things that a car passes.
- **Size**: the 3-wheeler 0.85 of its model, about a car; the walkers as big as they stand on Mars.
- They stay full size, with the collision box and the camera rays of a car: what a car passes under, they pass through.
- The four-legged one's clip is a slow walk, played faster and with a longer swing. The 3-wheeler has a car's engine, the walkers the mechs' steps.
- Known: scenery without collision (a blue pipe on Mars) is not seen by them, so the camera can pass through it.

### Mars boulder (review)

- A boulder from the cave behind the waterfall on Mars (`waterfall_rock.md2`, at .72 of its size), the driver on top. It rolls as far as it travels; the
  driver runs against the roll, leans in a turn, and waves both arms in the air and after a hit.
- 24 chips (`s_BoulderChips`) fly off; a smaller rock is left inside. Rock and driver sit lower where chips are gone. At no health the rock is
  gone; the repair lane brings it back, chip by chip.
- Sounds: the game's own rumble of driving on grass, and a knock now and then as an edge comes down. Dust behind it.

### Touch controls and pads (decided, review)

"Let's make trigger the default "go" button for controllers, and take a first pass at touch controls. Will help test the multiplayer".

- **Pads**: right trigger goes, left trigger brakes and reverses; A and X do the same as before. This has been Plus's default since its first pad code
  (INPUT.md), so there is no older default to carry over; who has changed a binding keeps it. Classic keeps the original's buttons (A goes, no triggers).
- **Touch**, in the browser build only, both versions: the site's page draws the controls and the game says which it needs (WEB.md "Touch"). They are signs without words.
  Race: a steering zone on the left (the middle is where the thumb goes down), on the right go, brake, weapon, boost, handbrake; above look behind, next target, pause; talk in
  the adventure's worlds. Menus: arrows, confirm, back, and a tap on the picture is a click; the car builder's four more; letters for a room's code and for a name.
- A thumb that went down on "go" stays on it while it slides over the others, so go and weapon can be held with one thumb. There is no automatic go, no tilt steering, no
  previous target and no emotes by touch.
- They show on a device without a mouse, or once a screen is touched; a key, a mouse or a pad takes them away.
- The hints show the same signs while they are up, and the race's map stands beside the pedals instead of under them.
- Held upright: the picture above, the controls below, and a sign to turn the phone; it can be played that way.

### Machines: the worlds' traffic and parked vehicles (decided, review)

- 26 vehicles of the worlds (21 in the menus: the model postman's van, patrol car, coast guard car, digger and site dumper are left out, Sandy Bay has them as cars of bricks; a save with one still loads), chopped like the 3-wheeler but by rule when they are loaded (`CutByRule` in `Plus Chop.cpp`): `sMachines` in `Plus Chop Table.h` has a row
  for each with model, front, size, seat, engine and rotors, no parts. Wheels are found by their shape, turn and steer, and go up and down with the car's suspension; 30 chunks come off.
- Sizes: near a car's, so that all fit where a car fits. The dino transporter is long, its collision box is not.
- Boats, helicopters, planes, the submarine and Mars' hovercraft hover low over the road and lean; they do not fly or dive. Rotors turn. Their engines are the
  game's own loops for such a vehicle.
- **The blue mech** (the Mars champion's) and **the Mars hopper** are walkers like the red one, cut by the same rule; big.
- **Polar bear, albatross and ice monster** (the Arctic's `tyreman`, who carries tyres) are Berg's code: they shed ice shards.

### The game's own brick cars (decided, review)

- **The Xalax racers** (Chill, Duster, Freeze, Ghost, Lightor, Snake, Warrior) are ordinary brick cars that only computers drove. They are offered as they are.
- Rocket Racer's car, Sam Sinister's and Sandy Bay's bonus car too, without being unlocked first. The unlocks stay: won in the adventure, the first two are also
  among their world's cars, as before.
- The big fire truck is one of Sandy Bay's garage cars; here it can also be had in the other worlds. The brick post van too.

### Every vehicle in the worlds

| World | Moves or stands there | |
|---|---|---|
| Sandy Bay | blimp, shuttle | already there |
| | 4x4, trike, digger, dumper, tow truck, town car, patrol car, coast guard, fire and police helicopters; parked: postman's van, site dumper, lifeboat, two dinghies | added |
| | large ship | scenery, 169 units long, never moves |
| Dino Island | sea plane, pteranodon, stegosaurus, T-Rex, triceratops | already there |
| | parked: dino transporter | added |
| Arctic | Berg | already there |
| | helicopter, submarine, albatross, polar bear, ice monster; parked: cargo plane, snow plane | added |
| | icebergs, mobile outposts, crashed plane | scenery |
| Mars | red mech and walker, four-legged walker, boulder, 3-wheeler | already there |
| | red, blue and purple hovercraft, hopper, the champion's blue mech; parked: space buggy | added |
| | space pod, tentacle, shield generator, wheels | not vehicles |
| Xalax | the seven racers, Rocket Racer | added |
| | lights and billboards | not vehicles |
| in no world | news helicopter, beige hovercraft | in the game's data, added |

### Hidden planes (decided, review)

An Easter egg: one plane stands somewhere in every free-roam world: Sandy Bay's, and the EXPLORE of the other four. No menu, map or text mentions them.
Who drives up to one takes off (`Plus Plane.cpp`; places and speeds in its table; the models are the game's, in the pieces of `Plus Chop Table.h`).

| World | Plane | Place |
|---|---|---|
| Sandy Bay | the light plane | the small beach under the waterfalls, north-west |
| Dino Island | the big sea plane | the river's mouth, south |
| Mars | the space shuttle | the dead end of the canyon, south-west |
| Arctic | the cargo plane | the snowfield behind the mountain, north-west |
| Xalax | the red jet | between the rock spikes and the wall behind the loop, east; it rises straight up |

- **Controls:** steering banks. Up and down arrow, the pad's left stick or cross, the steering thumb on a touch screen: climb and dive. Boost and brake (and the pad's or
  screen's pedals): faster, slower. Nothing pressed: it flies level, and over hills by itself. Look behind works.
- **Down again:** anywhere, on wheels or on water. Standing still for a second near its place, for five elsewhere, or the talk button at any time: back in the car.
- **Forgiving:** no stall. A graze costs three bricks, a crash all of them; two seconds later it is whole again above the place, facing where there is room.
  Stuck on the ground with gas: it goes straight up. The edge of the world turns it round, the ceiling (300 to 330 m) is soft.
- **The car stays where it stopped**, held as in a dialogue. Triggers, collectibles, exits and saves go by the car, so nothing is started, skipped or stored from
  the air, and CHANGE CAR and pause work as ever. Nothing new is in a save.
- Not in races, online, or with `/stretch`; free roam has no split screen. Each plane has an engine loop of the game's own. `tools/planes_test.py` flies in every world.

### PLUS vehicles in the adventure (decided, review)

- PLUS is in the car builder's top row: at a new game, at the first visit to a world, and at **CHANGE CAR** in the pause menu while driving about in a world. Music and
  effects volume are one row further there, under SOUND, as the menu has no free row. CHANGE CAR also takes another car of the garage or builds one; "back" on the top
  row keeps the car. The world is then loaded again, at the last place the game knows.
- The own car is kept: in the garage row after the others if it is not one of them. Taking it, or any other car of this world, is the way back.
- **Saves**: the vehicle is in the record of the second player, one a world, which a one-player adventure neither reads nor writes. The first player's record is always
  a car of the original's kind; if a world had none yet, its first garage car. So Classic and the original go on with that car, and Plus with the vehicle afterwards.
- The Sandy Bay bonus games have their own car, as always. All else (races, bosses, other bonus games) is driven in the vehicle, with the car upgrades won.

### Best times with PLUS vehicles (decided, review)

- They have times of their own, shown while racing in one; a normal car's record is never touched. In the save they are in places the original never uses: laps in
  `BestRaceTimes`, bonus games after the first ten of `BestBonusTimes`. The menus and the website show the normal ones.
- Sandy Bay's fire truck, Rocket Racer's and Sam Sinister's cars count as normal cars: Classic has them too.
- The ghost in time attack lasts until the race is left, and is the vehicle that was driven.

## Tour (review)

- One player: TOUR in the 1 PLAYER menu (BEST TIMES, whose row it has, is under TIME ATTACK). It opens the lobby's page without a room: LENGTH, then
  NAME, DRIVER, CAR (the lobby's YOUR RACER, on the same profile, so any world's cars and the PLUS vehicles), START and BACK, with the car and driver
  shown. The game's names have nine letters: of a longer two-word name the race shows the second word.
- Two on a split screen: TOUR in the split screen's menu, then START TOUR and TOUR RACES. Not under `/stretch`. `/tourseed N` repeats a draw,
  `/tourraces N` sets the first length.
- Six races as a league of the game's (3 to 10, chosen before the start): a random track 1-4 of each of Sandy Bay, Arctic, Dino, Mars and Xalax in a random order,
  then Xalax track 5, Rocket Racer's arena, with the same field (he is not in it). A longer tour goes through the worlds again, on other tracks; a shorter
  one leaves some out. Never one world twice in a row, and no race twice. Default laps.
- **The same rivals all tour** (alone): seven, with the drivers and cars they have in the first race. On a split screen there are the two players only.
- **Points**: 10, 8, 6, 5, 4, 3, 2, 1 by place, for the standings. The last race counts (races + 1) / 2 times, halves dropped. The most points
  win; of two equal ones the better in the last race.
- **To spend**: 5 for everybody after a race, 2 more for winning, 1 more for second, and 2 more for finishing ahead of the best-placed of those
  who lead the tour (not for a leader). So first is always worth going for, and whoever trails can still catch up.
- **After every race** the finish screen shows the standings (name, points from this race, total). Alone, the rivals have made-up names.
- **The shop** (UPGRADE YOUR CAR, after every race but the last, over the race; the same alone, on a split screen and online). The car's three
  stats on the left with the race's own upgrade pictures, three cards on the right; LB and RB (Q and E) go between them. Unspent points stay.
  - POWER, SHIELD and GRIP, 5 levels each; the next level costs its number (1, 2, 3, 4, 5). A level is +8 engine, 12 less damage, or 15 grip.
    A SHIELD level also takes 15 off the speed a weapon hit costs and the hop it gives. Back takes the last stat bought back.
  - A card, 4 points: one of three. REROLL, 1 point, swaps the offer, once a race. Down from a card goes to it. A third of the time or so the third one is the next level of a card held.
- **What the car has** shows on the HUD (the three stats; the cards as a row of marks along the bottom) and on the pause page (the cards and what
  they do). A card's mark stands up lit while it works, with what it is worth where that varies: the engine's factor (CLEAN RUN, HOARDER), places
  further back (LUCKY DIP, LUCKY BRICKS), the shot count (DOUBLE SHOT), seconds to wait (oil, ice, MARS SHIELD), else the level.
- **Conditions** are drawn for each race from the tour's seed, and the shop names them for the next one. Rain or snow (snow for rain in
  the Arctic) half of the time, but none on Mars or in Xalax, where neither shows. Mirrored a third of the time, and reversed (the
  track driven the other way round) a third of the time, except boss tracks and Arctic 2. Each world but Xalax also has a second sky:
  sunset, overcast, storm clouds or night.
- **Flyover.** Before a single race, a series race or a tour race the camera goes round the track for 8 s, under the track's name and
  the race's conditions. Offline, pressing accelerate ends it.
- **Cards** all change how a race is driven; the plain numbers are the three stats. Levels held at most in brackets.
  - TURBO (boost meter fills by itself in 60 / 30 / 20 s, 3), OIL SLICK and ICE SPIKES (one drops behind the car by itself, with a weapon held or not, once in
    8 / 4 / 2.7 s while it drives; with both they take turns, 3 each), MARS SHIELD (a weapon hit is blocked, then 12 / 6 s before the next, 2). In the air oil and ice wait
    for the ground.
  - SLIPSTREAM (boost meter fills close behind another car), BIG AIR (in the air), DRIFTER (sliding), BATTERING RAM (boosting into a car hits it). 2 each.
  - OFF-ROAD TYRES (less off-road drag), SCRAPPER (a crash gives boost, and does +100 damage), LUCKY DIP (pickups rolled 1 / 2 places further back),
    HEAD START (full boost at the start / at every lap), DOUBLE SHOT (every 3rd / 2nd weapon comes back to be fired again). 2 each.
  - LUCKY BRICKS (boost meter half / full: pickups rolled further back), TRIGGER HAPPY (+25 / +40 boost per weapon fired, a quarter for an oil or ice
    drop), CLEAN RUN (engine builds up until a crash or weapon hit), BRICK ARMOUR (a weapon hit that the boost meter can pay for costs boost instead),
    HOARDER (more engine while a weapon is held). 2 each.
  None of the numbers have been playtested. No "top speed" card: the game's only speed factors are the engine's and the boost's.
- **Rivals** earn points to spend and use them between races: mostly on stats, now and then on OIL SLICK, ICE SPIKES, TURBO or HEAD START. They keep oil and ice
  for somebody close behind.
- A tour in progress is not saved; the adventure save is not touched. Catch-up is off in a tour (it would hide what the cards do).

- A card that drops things shows as a second, smaller ring by the weapon's: red after a drop and draining, under it OIL or ICE.

### The tour for several players (review)

- MODE: TOUR in the lobby, and on the row below it the length, 3 to 10 races (6 unless changed; fixed once the tour runs). The races are drawn once for all; back to the lobby after each. The last is on Rocket Racer's track, without him.
- Between races the same shop, over the finished race, each player's own; who left it unfinished finds it in the lobby. The others do not see what
  was bought until the race. No computer drivers.
- Who comes into a running tour gets 6 points to spend for each race that is done, and has none in the standings.
- The last race's weight is as above.
- **Giving up a race** (any mode): online the race goes on under the pause page (Esc, Start), with the car's keys let go. Fire there, and fire
  again within 3 s, gives up: last place, the computer drives the car on, and the player watches.
- Driver and car may be changed between races after DONE in the shop.

## Online races

How it works: [NETWORKING.md](NETWORKING.md).

### Races (review)

- Two to eight players and nobody else. No battle, adventure or real walkers. Each screen shows its own player, with that player's HUD, place, map and results.
- Everybody uses player one's keys and devices. Force feedback only for the own car.
- Input delay 2 to 5 ticks (67 to 167 ms) by the longest round trip, rollback window 8 ticks. The leader's delay and graphics detail level apply.
- The game's catch-up is off, and so are the cheats that touch the race.
- **Finish**: once the first is in, the others have 30 s, with a countdown; then the places are as they are.
- Who is in may look at the others until then: left and right (or the target keys), as who came to watch.
- **Grid**: who was not in the last race stands behind.
- No pause while others are racing. After the finish each goes back to the lobby; once all others are gone, the game goes on alone.
- A player leaving or lost (5 s without a datagram): a message, and the car is gone, with driver, held weapon and dot on the map; what it had fired and
  bricks on the road stay their time. Who had finished already keeps his place, and his car stands where it is. Who is out of step with most of the
  others leaves the room and drives on alone; there is no resynchronisation.
- All need builds of the same sources and the same game files, byte for byte.

### Opening and joining a room (review)

Asked for: no delay and no unasked jump to the driver and car screens.

- **MULTIPLAYER in the main menu opens a page with SPLIT SCREEN and ONLINE** (the original's page, which it never showed).
- ONLINE has OPEN A ROOM, ROOM CODE, JOIN THIS ROOM, YOUR RACER ("The profile") and BACK. The code is typed, or set with left and right for a pad. Without a room service the page says ONLINE PLAY IS NOT
  SET UP IN THIS VERSION.
- Both answer at once: a page OPENING A ROOM or JOINING ROOM ABCDEF with something that moves and CANCEL. A second press does nothing. If it fails, back to
  ONLINE with the reason; a typed code is still there.
- Then the lobby, and it stays: the code large at the top, C or a click copies it, the invite link beside it (below); the players, each READY (green) or NOT READY.
- A player comes with the name, driver and car of the profile, so READY is possible at once.
- Two who cannot connect play through a third player; nobody is told. If there is none: CANNOT CONNECT TO THIS ROOM.
- The players of a room learn each other's internet addresses. The site's Read Me and the Linux package's README say so.

### Invite links (decided, review)

Asked for: "let's add invite links": a friend clicks one and lands in the room.

- COPY INVITE LINK beside the code, for everybody in the room, by mouse, keys, pad and touch (a seventh row, above MODE). It copies `https://goldenbrick.racing/?room=CODE`,
  the desktop programs too. C and a click on the code still copy the code alone.
- In a browser used by touch that has a share sheet it says SEND INVITE LINK and opens that.
- Not offered with another room service than the built-in one (the link would lead to the wrong one), unless `LR2_INVITE` names its page, nor by address.
- The site shows the room and one button, JOIN THE ROOM: browsers allow sound and full screen only after a click. Then everything goes by itself, the boot movies left out.
- Two builds met: if the site has a newer version than the page, a window offers it, and the code is kept. The opener is asked too, but only while alone in the room.
- A room that is full or gone: ONLINE says so, with the code still there.

### The lobby (review)

- Pages: LOBBY (mode, track, NAME, DRIVER, CAR, ready), YOUR RACER, PLAYERS, with the list of players, connection, rating and points beside each. Under `/host` or `/join` it is
  shown instead of the main menu; after a race it comes directly.
- The first player leads. The leader picks single race, league or tour, and the track or world; the others see them greyed. A league is the four tracks of
  one world in order. **Battle is not offered**: netplay does not run its game manager yet.
- On PLAYERS the leader makes somebody else the leader or removes him; the removed cannot come back in that room (until they restart the
  game). When the leader leaves, the player with the lowest number leads.
- Laps are the track's own (`/netlaps n`). All worlds are open, whatever the adventure has unlocked.
- A choice that changes takes READY back. The race starts when all, two or more, are ready.
- Points per race: how many finished behind (7 for the winner of eight). Standings stay until the next series.
- **Emotes**: eight fixed phrases, on F1 to F8; T shows the wheel; on a pad the right stick points at one and letting go says it. Not remappable; a key
  or stick the player has bound to something else is left alone. One a second.
- LEAVE ends the connection and gives the main menu. A series goes on with those who are left.
- Nothing goes to disk unless the player saves from the main menu.

### Lobby selection screens (review)

Asked for: minifig and car are picked in the adventure's screens; first the world, then its prebuilt cars; no building in the lobby, but players can bring cars they have
built; the special vehicles in their own "Plus" category.

- YOUR RACER, in the lobby and on ONLINE: NAME ("Player names"). CHOOSE DRIVER opens the character builder; CHOOSE CAR opens CARS FROM (the five
  worlds and PLUS), then that world's cars in the car builder's row. Each starts at the driver or car he had. The tick ends it.
- Back: from the driver or the worlds to the lobby, from the cars to the worlds. What was not finished changes nothing.
- **Own cars** stand behind their world's prebuilt ones: the garage of the save slot in play, and the car the adventure drives in that world. The bricks go to
  the others; no player needs the other's save.
- **Car select** (arcade, quick, league, split screen) has a second row, "CARS: SANDY BAY" ... "CARS: PLUS"; the row above goes through that category only.

### The profile (decided, review)

"Let's add the ability to set up a multiplayer profile that persists (separately from the save, so it doesn't break compat with classic), with
name/minifig/car".

- One profile: name, minifig, car. It is a file of its own, `profile.cfg` beside `plus.cfg` (`port/profile.h`), **never in a save**.
- **Where**: YOUR RACER, on the ONLINE page (no room needed) and in the lobby. What is chosen is kept at once. Opening or joining a room, by code or by an invite
  link, uses it; nobody is asked anything.
- **The first time** online it is made from what there is: the name of before (`plus.cfg`; else two words by chance), the minifig last built in the save (else a
  ready-made one), a car by chance. From then on the player is the same each time. Before, driver and car were forgotten when the game ended.
- **The minifig is the player's online only.** Building one there used to replace the one in the save's settings, which the next SAVE GAME then wrote; that is over.
- **A built car or minifig is a copy.** What happens to the save later (car changed or deleted, slot deleted, moved or replaced) does not change the profile; to take
  the newer one, choose it again. A car that the save in play no longer has still stands behind its world's cars in CHOOSE CAR, as YOUR OWN. A PLUS vehicle is
  kept by its name, so a later version's shape of it is taken.
- **A damaged file**: each part that is no good is the one of a first time, the others stay. It is not written over until the player chooses something; then it is
  put aside as `profile.old`. So is one of a later version.
- ALWAYS ALIEN and NAME TAGS stay in `plus.cfg`: they are not online play's alone. The rating too.
- The website: "Download everything" and Upload have it; Classic never gets it, and copying, moving or deleting saves leaves it alone.
- Not in it: more than one profile. Split screen and single player do not use it.
- What the others send is checked as before; the own file goes through the same checks.

### Player names (decided, review)

"Since we're doing room codes (no matchmaking or anything) I think we can let folks type a name, and maybe show names above cars in-game?"

- **Typing one**: NAME in YOUR RACER opens the game's own ENTER NAME page, as for a new adventure, with 14 letters instead of 8. By
  keyboard, by pad or mouse on its letters, by touch on a panel like the one for a room's code. Kept in the profile.
- **Nobody is asked.** Without a name a player has two words by chance, as before (TURBO FOX); an invite link and a room's code lead straight into the lobby. The page is
  empty the first time and has the current name after that. An empty one changes nothing.
- **Letters**: A to Z, 0 to 9, space, `- . ' ! ?` and the accented capitals that the game's font has. Small ones become capitals; everything else is left out. What comes from
  another player goes through the same filter (`port/player_name.h`); one with nothing left is PLAYER and his number. No filter of words.
- **The same name twice**: both get their number in the room, FOX #1 and FOX #3. Nobody can type the `#`.
- **Shown**: lobby, results with the ratings, WATCHING and WAITING FOR, and above the other cars. A long one is made smaller where there is little room.
- **Above the cars** (`port/name_tags.cpp`): white on a dark strip, in a race and while watching one, not above one's own. Smaller from 18 to 100 units away, fading from 110,
  gone at 280. The HUD is drawn over them. Of cars close together the nearest keeps its place and the next go above it, two at most; the rest have none until there is room.
- **They show through hills and walls**: where somebody is behind a bend is worth knowing, and they fade with distance anyway. They are not on the finish pictures or in cutscenes.
- **Split screen** has them too, each view the other player's, with the name of the save (1UP and 2UP without).
- **NAME TAGS: ON / OFF** in YOUR RACER and on the split screen's page; one setting, on at first (`nametags`). Only drawing: races are the same with and without, and players
  in one room may differ.
- Not in single player: the computer's drivers have no tags.
- Names go from player to player with the car and driver. The room service never gets them, and the logs have none.

### Watching a race (review)

- Who comes into a room while a race runs is shown A RACE IS RUNNING, then the race, a tenth of a second behind the others. After it the lobby, and
  the next race with everybody.
- The view starts at who leads. Left and right (or the target keys) go to another player. HUD, place and map are those of the player watched.
- The pause key leaves the race for the lobby; that race is not shown again.
- A spectator takes one of the eight places of the room. Emotes go both ways. While a race loads, the door is closed for a moment.
- If all who race have gone, the spectator is back in the lobby. A spectator leads the room only when nobody races.
- Who lost the connection in a race may come back into the room and watch the rest of it, once his own race alone is left.

### Rating (the details: review)

"And how about a multiplayer elo rating? It'll just be stored locally so easy to cheat, but it's not that serious lol", and: "sort the
initial grid by elo reverse so best player is in back".

- Everybody starts at 1000. Each keeps only their own, in plus.cfg (`elo`, 100 to 3000). In a race all compute from the numbers that each told the others
  in the lobby; they are only range checked: a false number changes at most 32 points of others in a race.
- After a race every pair of racers counts as one game of Elo (scale 400); the change is 32 times the mean of (result - expected), so at most
  32 whether two or eight race.
- **Every online race counts**: single, each of a league, each of a tour (cards and all). Split screen does not. Who watches is not rated.
- **Who leaves, or whose program ends, in a race** is behind all who stayed. The loss is written when the race starts and replaced at the
  finish. Who leaves after their own finish keeps their place.
- **A lost connection**: who falls out of the room themselves (or out of step) keeps the old rating; for the others they were last. If all the others
  fall silent, those count for nothing; those who said goodbye count as beaten once the one who is left finishes. Pulling the cable therefore saves a
  rating: accepted. If the leader goes, the race and its rating go on.
- A race that nobody finishes changes nothing; nor does leaving while the race loads.
- **First grid**: the lowest rating in front, equal ones in random order. "First" is a room's first race; later ones, a new league or tour included, start as the
  last race ended.
- Shown: beside each name in the lobby; on the results page, places, new ratings and changes.
