# Controls (port/input.cpp)

Keyboard and gamepads are live at the same time and nothing has to be chosen. The simulation, replays and netplay still see
only each racer's `cControlData` (four bytes a tick), never the devices.

## How it works
- A game controller (`cController`) can belong to a user (`Input::Attach`): player one, player two, the menus' keyboard, the
  menus' pads. Its mappings are made from the bindings of both devices (`Input::Refresh`), and all of a user's pads read as
  one device (`Input::Pads`). `sLegoControllerMappings::MapController` attaches; the original's device choice is ignored.
- Alone, a player has the keyboard and every pad. Two at one machine (split screen) have one pad each, the first pad the
  first player, and their own keys on the keyboard (the original's two sets).
- On one axis a held key beats the stick; a stick that is moved beats a key that was let go. Sticks have a dead zone of 0.12.
- Bindings: up to two keys and two buttons (or stick directions) for each action. The defaults are `c_defaults` and
  `c_keys2`. Until something is changed the race's keys are those of the save, where the original keeps them; from then on
  `Controls.txt` beside LR2.cfg holds everything (one line for each player, device and action; what is missing or wrong is
  the default). Delete it to start afresh. A pad's buttons have their Xbox names there, a key its DirectInput number.
- A pad that is unplugged, or a machine that has slept (Linux: boot time against monotonic time), pauses the race
  (`Platform::Interrupted`). A pad that comes back, under any name, takes the free number. It is asked every frame, so that
  what happened in the menus does not pause a race that starts later.
- Rumble goes to the pad last used, and to none while the keyboard was used last. The random sign of a jolt does not come
  from the game's random numbers: a pad on one side would put netplay out of step.

- Netplay's emotes (`port/netplay_screen.cpp`) read the devices themselves: F1 to F8, T for the wheel, the right stick of any
  pad. They are not in the bindings; one that the player has bound to an action does not do both.

## Changing them: GAME OPTIONS > CONTROLS > a player > CHOOSE BUTTONS
- The original's page: device (keyboard or gamepad), actions (the race's, or the menus' and pause), then a row for each
  action. Left and right pick the first or the second binding, confirm asks for a new one ("..."), DEFAULT resets the
  actions shown. Pressing what the binding already is takes it away if the action has another. Nothing for five seconds, or
  a button of the other device, leaves it as it was.
- What another action of the same page had goes to that one in exchange. No action can end up without any, so there is always
  a way through the menus; the other player's keys cannot be taken (as in the original). Both are refused with the error sound.
- The menus have one set, shown for both players; pause is each player's own.
- CONTROLS > a player > VIBRATION is a page the original had and never opened on the PC.
- New words are string numbers from 0x7000 (`port/plus_text.h`), in English only.

## Hints and symbols (port/glyphs.cpp)
- Symbols for Xbox, PlayStation, Switch and Steam Deck pads, joysticks without a known layout (numbered buttons) and keys.
  They are our own drawings, made by code at start-up into one 1024 x 1024 texture (with smaller sizes); no art files.
- The game's texts name its ten icons (`~~X` for confirm and so on). `Glyphs::Shown` decides at drawing time what an icon
  looks like, so every hint follows the device last used at once, and shows what the action is bound to. On the keyboard's
  own defaults it is the game's picture. Others: `~~@` and three hex digits (`Glyphs::Code`). The builder's `~~L1` to `~~R2`
  and the tutorial's `~~ACC`, `~~BRK`, `~~REV` name the pad's buttons too when a pad is in use.
- GAME OPTIONS > CONTROLS > BUTTON SYMBOLS: automatic, or one pad's symbols whatever the pad says it is (hints still go to
  the keyboard when that is used), or always the keyboard's. Kept in Controls.txt. Not under `/stretch`.
- Which pad: `Platform::ePadKind`, from SDL's type. Through Steam Input SDL reads the real pad's type from the file Steam
  names in `SteamVirtualGamepadInfo`; without it, Steam's virtual pad (28de:11ff) counts as the Deck's own controls if
  Steam says it runs on a Deck (`SteamDeck=1`), else as an Xbox pad. A Switch pad's symbols follow the place of the button:
  the lower one confirms and is called B.
- The texture takes the last free place of the game's table, so that the game's own textures keep their numbers.
- Limits: the arrows for "select" stay arrows if those keys are changed; key caps show ASCII letters only.

## Touch (port/touch.cpp; the browser build)
- The page's controls (WEB.md "Touch") go into the controller of player one and of the menus' keyboard, on top of what the devices gave
  (`Touch::Apply`, at the end of `PollInputDevice`): netplay's own record is one of player one's, so touch goes over the wire like keys.
- While they are up (`Touch::Shown`) the hints show their signs (`eGlyph_Touch`).

## Defaults on a pad (Xbox names)
Race: left stick or d-pad steers, RT or A accelerates, LT or X reverses (and brakes), B handbrake, RB fires, LB brick boost,
Y talks (in a tour it drops the oil or ice card), right stick click or View looks behind, d-pad up / down next / previous target, Start pauses.
Menus: d-pad or left stick, A confirms, B goes back, LB / RB turn a brick, LT / RT the brick before / after.

## Tests
`LR2_REPLAY_PAD` and `LR2_REPLAY_PADS` script gamepads in a replay (`platform/Replay.h`). `tools/linux.py test` drives virtual
ones through SDL. `LR2_REPLAY_FORCES` lists what the scripted pads would feel.
