# Plus: what the code shows (2026-12-22)

Reading only: nothing built or run, so every behaviour below is from code, not observed.
Code: `racers2-portable/src` at 20d48c142. Paths are relative to it; `GC/` = `Game Code/`.
Many names are guesses in the decomp itself. UNVERIFIED = my inference or not checked.

## 1. Upgrades and power-ups

### Engine / shield / tyres: three numbers per racer, all with real effects
- Save data: per kind (wheels 0, shield 1, engine 2) one "boss" flag and a 0-10 bonus count
  (`GC/Game Control/Story Control.h:30-45`). Value = `count * 0.08 + 0.2 if flag`, so 0 to 1.0
  (`GC/Game Control/Story Control.cpp:309-320`).
- Flag: beating a boss, by world (`Story Control.cpp:757-775`). Count: the bonus-game award menu, pick 1 of 3
  (`GC/Front End/Menu.cpp:3302-3304`, `GC/Bonus Games/Bonus Games Common.cpp:531,552`).
- Applied at race setup (`GC/Front End/Secondaries.cpp:1120-1162`): adventure = saved values; time attack =
  0.4 / 0 / 0.4; other modes = 0; SuperSpeed cheat = engine and tyres 1.0; Dino boss = tyres 1.0, engine 0.1;
  Xalax boss = tyres 1.0, shield 0.5, engine 0.6; other AI = 0.

| Upgrade v (0..1) | Effect in the simulation | Evidence |
|---|---|---|
| Engine | factor `f = 1 + 2v + 2*boost`; torque cap x f, torque build-up x f^2 (f is applied twice). Top-speed effect not measured | `GC/Game Objects/Lego Car.cpp:439,646-662` |
| Engine | flame trails above 50 mph when v != 0 (cosmetic) | `GC/Game Objects/Lego Wheel.cpp:70-100` |
| Engine, AI car | node slow-down becomes `slow*(1+v)`: AI brakes harder | `GC/AI/Car AI.cpp:694-700` |
| Tyres | surface grip `+ 0.5v`, total capped at 1.2 | `Lego Car.cpp:1437-1446`, used `Lego Wheel.cpp:281-283` |
| Shield | collision hit strength x `(1 - 0.9v)`, adventure and foyer only; does not reduce weapon damage | `Lego Car.cpp:1411-1415` |
| Shield | 2.5 s shield visual on hits; needs the boss flag (not just count); does not block the hit | `GC/Game Objects/Lego Racer.cpp:1212-1245`, `Lego Normal Racer.cpp:470-506` |

Consequences: count-only shield still reduces collision damage but shows nothing. Outside adventure, only the
`SetRaceData` branch above has to change to give a player any of the three.

### Other multipliers a card could use
- Rage boost (turbo): meter 0..1 (+0.2 per collision hit, `Lego Normal Racer.cpp:203`); using it gives boost 0.5 if full
  else 0.25 (`Lego Racer.cpp:759-795`), so `f` gets +1.0 or +0.5.
- Catch-up: `m_TorqueScale = 0.9..1.3` from distance to the field's middle (`GC/Game Control/Race Control.cpp:881-912`);
  it multiplies tyre force too (`Lego Wheel.cpp:281-283`).

### Power-ups (weapons)
Kinds (`GC/Weapons/Lego Weapons.h:18-27`): 1 tornado, 2 shockwave, 3 bloodhound, 4 corkscrew, 5 slizer disk,
6 thunderball, 7 stealth, 8 oil slick, 9 ice crystal.
- Pickups give 1-7 only, weighted by race position, three tables for 8 / 6 / 4 racers
  (`GC/Weapons/Weapons Manager.cpp:43-76,398-445`). Leader never gets tornado or shockwave. AI's shockwave weight is
  folded into corkscrew (`:438-441`). Battle has fixed weights (`:409-416`); time attack is corkscrew only (`:418-426`).
- 8 and 9 are never random: only the Dino boss (oil) and Berg (ice) demand them.
- No upgrade levels for weapons found.

### Unused or cosmetic
- Cosmetic: engine flame trails; the shield bubble; chassis type picks the engine sound (`Lego Car.cpp:157-195`).
- Car-builder bricks: no per-brick weight or stat found (search of `GC/Bricks`, `GC/Car Builder` only, UNVERIFIED).
  Brick count sets how much health each brick is worth (`12 / count`, `Lego Car.cpp:449-457`).
- Chassis: wheel positions differ per chassis (`WheelData[41]`, `GC/Car Builder/Car Builder.cpp:118`), so handling
  probably differs (UNVERIFIED); wheel radius, spring, friction are the same for all (`Lego Car.cpp:136-150`).
  Chassis types above 8 do not draw their wheels (`Lego Car.cpp:420-428`).
- I found no unused upgrade kind. Not an exhaustive dead-code search.

## 2. Boss abilities

Boss = TrackID 5 in Arctic, Dino, Mars, Xalax, adventure mode (`Secondaries.cpp:945-971`). Class by racer type
(`Lego Racer.cpp:115-132`). Sandy has no boss (track 5 has 0 laps, `Secondaries.cpp:145`).

| Boss | Implementation | For a player car |
|---|---|---|
| Dino | Ordinary car + AI timer: demands weapon 8 and fires it; interval 10 s, -0.05 per use, floor 1 s (`Car AI.cpp:299-301,1695-1709,68`) | Easy. Send the same two messages on a button or card. `DropASplat` already accepts a Normal racer (`Weapon Oilslick.cpp:168`) |
| Arctic (Berg) | `cLegoBergRacer` walker; AI demands weapon 9 and fires, interval starts 2 s (`Berg AI.cpp:773-794,50`). Weapon hits ignored (`Lego Berg Racer.cpp:272-280`) | Ice spikes: medium. `DropASpike` requires ArcticBoss type and casts to Berg for ground contact and normal (`Weapon Icespikes.cpp:336-352`); give the car equivalents. Immunity: easy flag in `HitRacerWithWeapon` |
| Mars (mech) | `cLegoMechRacer` walker; no attack. A weapon hit raises a 5 s shield and the hit does nothing else (`Lego Mech Racer.cpp:336-360`). Starts 10 units up, grid slot 6 | Easy as a card: in the car's `HitRacerWithWeapon`, shield and return. Needs shield texture loaded (`CanHaveShield`) |
| Xalax (Rocket Racer) | Ordinary car with stats 1.0 / 0.5 / 0.6; no special ability found | Already possible: set the three numbers |

Caveats: the weapon pool has 8 of kind 8 and 8 of kind 9 (`Weapons Manager.cpp:263-336`), shared with the boss. A
player's manual oil drop also needs car flag 8 (UNVERIFIED meaning, probably on-ground).

## 3. Models

### What each is
| Thing | What it is in the data / code | Moves by |
|---|---|---|
| Berg | `animation\theberg` skinned skeleton (md2 + bsb + skn + BSA clips). Drivable class already: `cLegoBergRacer : cLegoRacer`, body `cBergBody : cWalkerSkeleton` (`Lego Berg Racer.cpp:22-99`) | own walker physics |
| Mars boss mech | `animation\bluemech`, same pattern, `cLegoMechRacer` (`Lego Mech Racer.cpp:46-113`) | own walker physics |
| Other walkers (red mech, hopper, beige beast; also dinosaurs) | `cLegoStomperMech : cSkeleton`, scripted footsteps and camera shake (`GC/Game Objects/Stomper Mech.cpp:35-245`), in `MARS.WRL` / `DINO.WRL` | spline (`cSplineSkeleton`) |
| Martian minifig | alien body skeleton on a normal racer (`Minifigs.cpp:83-92,128`); BeMartian cheat (`Secondaries.cpp:1306-1318`) | it is a driver, not a vehicle |
| Blimp | `Sandy Island\Objects\Models\air_ship.MD2` + two `air_ship_prop`; in `SANDY.WRL` named `dino_blimp`, a `cGeneralMobile` with `cSpinner` props | spline (UNVERIFIED) + spinners |
| Spaceship | Probably `LOM\Objects\Models\shuttle.MD2`, the `lomjump_shuttle` GeneralMobile in `SANDY.WRL`. UNVERIFIED that it is the one meant (there is also a `SHUTTLE` model under Sandy) | scripted (jump-point scene) |
| Postman's house | No object by that name found. Houses are `Town_house01/02a/02b/03.MD2`, `cGeneralStatic` in `SANDY.WRL`. Which is the postman's: unknown, ask the owner | does not move |

`cLegoMechRacer::UpdateObject` and `cLegoBergRacer::UpdateObject` already read the pad and steer
(`Lego Mech Racer.cpp:150-170`, `Lego Berg Racer.cpp:112-134`), and both have a chase camera (mech distance 20,
Berg 8). AI drives them through the same control data.

### To make each drivable, easiest first
1. **Mars mech** (small). Set the human slot's RacerType to MarsBoss. Has: physics body, collision, camera,
   footsteps, shield. Missing: weapon firing (lives only in `Lego Normal Racer.cpp:203-215`), rage, pickups and pit
   handling (UNVERIFIED), rider, HUD bits tied to a car, shield gating for humans. Test outside Mars for asset loading.
2. **Berg** (small). Same as the mech; add a fire button for the ice spikes (the Berg AI's two messages).
3. **Red mech / hopper / beast** (medium). A second skeleton description on the mech class. They have only
   WALK/RUN clips; the mech class asks for IDLE_LOOP and SUPERRUN_LOOP (`Lego Mech Racer.cpp:96-100`). Walk speed,
   collision size, camera distance need tuning per model.
4. **Blimp, spaceship** (medium). Recommended: keep a normal `cLegoCar` (physics, collision, camera, weapons, HUD,
   replays all work), use a hidden-wheel chassis type (>8; 13 already has the UFO engine sound), and draw the model,
   scaled, instead of the bricks. Props attach as spinning children. It drives like a hovering car; real flight
   would be a new physics body and checkpoint rules (large).
5. **Postman's house** (medium to large). Same car route once identified; it is a static mesh, so the work is scale,
   a collision box that fits the track's gaps, camera distance (`m_CamScale` comes from brick bounds,
   `Lego Car.cpp:460-466`), and optional walking legs (none exist).

Risk for 4-5: the mesh swap itself is not prototyped; model sizes versus a car were not measured.

## 4. Tour mode

### How a race is set up and chained today
- One global `sRaceData`: RaceType, WorldID (0 Sandy, 1 Arctic, 2 Dino, 3 Mars, 4 Xalax), TrackID 1-5, laps,
  8 racer slots, league arrays of 10 (`GC/Game Control/Game Data.h:322-346`).
- `tGSLoadWorld` -> `SetRaceData()` -> `LoadWorld()` (`GC/Game Control/Game Control.cpp:467-515,651-679`); world file
  `Saved Worlds\<name>.wrl` (`:705-735`); `LoadTrack` loads layer `Track N` and its AI and checkpoint supervisors
  (`:1075-1150`). AI difficulty by world outside adventure: 0.35 / 0.5 / 0.7 (`:1140-1160`).
- Opponents: count from detail level (4/6/8), type from race type, characters and cars per world
  (`Secondaries.cpp:945-971,1176-1320`).
- Finish: `InformRaceHasFinished`, end script, post-race menu (`Race Control.cpp:240-355`).
- League: start fills world/track/laps from index 0 (`Menu.cpp:450-456`); "next race" calls
  `NextRace(world, track, laps)` (`Secondaries.cpp:719-735`), which goes through destroy world -> load world, so
  `SetRaceData` runs again. Same world and track only restarts (`Race Control.cpp:966-983`).

### Where the tour hooks in
1. Start: a menu entry that picks a random TrackID 1-4 per world (Sandy, Arctic, Dino, Mars; order to taste) and
   fills the league arrays with those four plus Xalax; `NumLeagueRaces = 5`. Draw with a seed stored in the tour.
   Xalax has five tracks; its boss race (track 5) is the Rocket Racer one, 3 laps.
2. Finale: a league race makes ordinary opponents (`SetComputerRacerType` picks bosses only in adventure), and
   the boss character 0x35 is chosen only there (`ChooseAIPlayers`). Add a tour case for both. "Rocket Racer
   circuit" = `WorldID 4, TrackID 5` (UNVERIFIED that the owner means that one and not the whole Xalax world).
3. Cards: between the post-race screen and `tMenuReturnNextRace`. The `tMenuBonusAward` page is already a
   three-choice pick and can be the model (`Menu.cpp:2083-2090,3302-3312`).
4. Applying cards: keep the tour's own totals and set them in the upgrade branch of `SetRaceData`
   (`Secondaries.cpp:1120-1145`); do not write adventure save data. Ability cards are racer flags read by the
   weapon-fire and hit code (section 2).
5. Decide: win-to-continue or points (league counts wins, `Post Race.cpp:68-93`); whether AI also gets cards;
   catch-up on or off (it hides upgrade differences); saving a tour in progress (no league resume found, UNVERIFIED).

## 5. Widescreen and full resolution

Already fine: the engine takes any back-buffer size; cameras are full/half of `gpDisplayChars`
(`Game Control.cpp:888-950`); culling planes follow the FOV (`Engine/Render/Camera.cpp:159+`); rain and snow read
the viewport shape.

### Assumptions found
| Area | What happens on a wide screen | Where |
|---|---|---|
| 3D FOV | landscape viewports fix horizontal FOV, so wider = less top and bottom | `Engine/Render/Camera.cpp:150-156` |
| Ortho projection | uses height/width of the screen; menu 3D models keep shape but may not line up with 2D | `Engine/Direct3D/D3D Rendering.cpp:1040-1044`, `Render/Display Options.h:27` |
| Point-sprite / particle size | scales with width / 640 | `D3D Rendering.cpp:1047,1663` |
| 2D sprites, HUD, menus | positions 0..1 of the viewport: stretched | `D3D Rendering.cpp:1450-1490`; viewport set `D3D Renderer Setup.cpp:1434-1441` |
| Text | size in 640x480 units (1/640, 1/480) | `Engine/Render/Overlay.h:91-96` |
| Special glyphs | aspect x 0.75 | `GC/Overlay/Lego Special Chars.cpp:82` |
| HUD map | 0.75, 0.375 (top/bottom split), 1.5 (side split) | `GC/Overlay/HUD Map.cpp:119-126` |
| Mouse cursor | 0..1 screen space; size and hotspot are fixed fractions (25/512 x 1/12) | `GC/Front End/Mouse Control.cpp:17-25` |
| Movies | quad fills the whole target: stretched | `GC/Movies/Movie Renderer.cpp:76-90` |
| Present | letterboxes in full screen only; a window stretches | `gfx/DeviceSDL.cpp:1476-1490` |
| Defaults | 640x480x16 | `GC/Load World.cpp:589`, `D3D Renderer Setup.cpp:774`, `gfx/DeviceSDL.cpp:429`, `D3D Textures.cpp:2142` |
| Resolution menu | refused in a window; full screen at other sizes only tried in the menu | `Secondaries.cpp:1560`, `PORT_QUEUE.md` 40-41 |
| Split screen | halves from screen size; same FOV rule; map constants above | `Game Control.cpp:888-950` |

### Approach
1. Back buffer = window's pixel size; default to desktop resolution; rebuild on resize (PORT_QUEUE 40).
2. Hor+ camera: compute vertical FOV as the original would for the 4:3 shape of that viewport
   (reference aspect = `4/3 * (vw/W) / (vh/H)`), then horizontal from the real aspect. Identical at 4:3, keeps split
   screen framing. Check cinematics and sky for edges never seen before; optional cap for ultrawide.
3. 2D: one mapping in the overlay draw: 0..1 -> a centred 4:3 rectangle inside the viewport; full-screen fades and
   backgrounds flagged to fill. Apply the same to text, clip windows, rotated sprites and the mouse. Then add
   left/right/centre anchors so HUD elements move to the edges.
4. Menu and HUD 3D models: give their camera the same 4:3 rectangle.
5. Particle size from height / 480. Movies pillarboxed.
6. Netplay/replay safety: keep all of it render-only (UNVERIFIED that no gameplay reads the FOV or screen size;
   `D3D Rendering.cpp:704` does a screen-bounds test whose callers need checking).
