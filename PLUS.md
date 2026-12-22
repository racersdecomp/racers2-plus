# racers2-plus: plan (2026-12-21)

This is the "plus" line: new features on top of the faithful port (`racers2-portable`, remote `upstream`).
Merge upstream into plus only, never the other way. No game assets in the repo: new features use the player's own game data.
What reading the code found is in `PLUS_RESEARCH.md`.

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
  netplay still needs is in [ROLLBACK.md](ROLLBACK.md).

## Open questions
- Which house is the postman's house?
- Is "the spaceship" the Mars shuttle (`shuttle.MD2`)?
- Is the "Rocket Racer circuit" the Xalax boss race (world 4, track 5)?

## Playable walkers (v1 item 4, Mars mech and Berg): decided, review

- Selected by `/playas mech|berg`; arcade, quick and league races only. Not adventure (story and boss scripts expect a car
  and a rider there), time attack (the ghost would be a car), battle, bonus games, split screen or network.
- Each keeps its boss ability: the mech's 5 s shield when hit by a weapon (now outside adventure too); Berg ignores
  weapon hits and drops ice spikes (fire with no weapon held, one a second).
- Both collect pickups and fire weapons 1-7 like a car. AI weapons that need a car in driving mode (bloodhound lock, oil
  slick) still pass walkers by, as they do the bosses.
- Speed, turning and jumping are the boss walkers' own, not tuned: turning is slow for the narrow tracks. Start grid place
  is the player's usual one (the mech drops in from 10 units up, as the boss does).
- No rage boost and no start boost (the walker classes have neither); the rage ring stays on the HUD.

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
  3 each), MARS SHIELD (a weapon hit is blocked, then 12 / 6 s before the next, 2). No separate "top speed" card: the
  only speed factors in the game are the engine's and the boost's.
- The cards last for the tour only and are not saved; a tour in progress is not saved either. The adventure save is not
  read or written by any of it.
- The other drivers get no cards. Catch-up is off in a tour (it would hide what the cards do).
