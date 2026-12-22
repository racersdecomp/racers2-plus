# Plus: controls (port/input.cpp)

Keyboard and gamepads are live at the same time and nothing has to be chosen. The simulation, replays and netplay still see
only each racer's `cControlData` (four bytes a tick), never the devices.

## How it works
- A game controller (`cController`) can belong to a user (`Input::Attach`): player one, player two, the menus' keyboard, the
  menus' pads. Its mappings are made from the bindings of both devices (`Input::Refresh`), and all of a user's pads read as
  one device (`Input::Pads`). `sLegoControllerMappings::MapController` attaches; the original's device choice is ignored.
- Alone, a player has the keyboard and every pad. Two at one machine (split screen) have one pad each, the first pad the
  first player, and their own keys on the keyboard (the original's two sets).
- On one axis a held key beats the stick; a stick that is moved beats a key that was let go. Sticks have a dead zone of 0.12.
- The pad's bindings are in `c_defaults`. The race's first keys are those of the save, where the original keeps them.
- A pad that is unplugged, or a machine that has slept (Linux: boot time against monotonic time), pauses the race
  (`Platform::Interrupted`). A pad that comes back, under any name, takes the free number.
- Rumble goes to the pad last used, and to none while the keyboard was used last. The random sign of a jolt no longer comes
  from the game's random numbers: a pad on one side would have put netplay out of step.

## Defaults on a pad (Xbox names)
Race: left stick or d-pad steers, RT or A accelerates, LT or X reverses (and brakes), B handbrake, RB fires, LB brick boost,
Y talks, right stick click or View looks behind, d-pad up / down next / previous target, Start pauses.
Menus: d-pad or left stick, A confirms, B goes back, LB / RB turn a brick, LT / RT the brick before / after.

## Tests
`LR2_REPLAY_PAD` and `LR2_REPLAY_PADS` script gamepads in a replay (`platform/Replay.h`). `tools/linux.py test` drives virtual
ones through SDL. With no pad and only the original's keys every scenario of `tools/rt.py` equals the build before this.
