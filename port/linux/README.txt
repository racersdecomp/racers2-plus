LEGO Racers 2 for Linux (x86-64), also for the Steam Deck
=========================================================

This is a rebuilt program without the game's files. You need your own copy of the game (PC, 2001), installed.

You need: 64-bit Linux with glibc 2.30 or newer, and a graphics driver with Vulkan. SteamOS has both.

1. Copy your installed game folder (the one with GAMEDATA.GTC and "Game Data" in it) into this folder and name the
   copy "game". Upper and lower case in its file names do not matter. The .exe and .dll files are not needed.
2. Start lr2.sh. Another place for the game's files:  ./lr2.sh "/path/to/the game folder"

Steam Deck
----------
1. Desktop Mode: copy this folder to the Deck, for example to /home/deck/lr2, with the game's files in lr2/game.
2. In a terminal (Konsole):   chmod +x ~/lr2/lr2.sh ~/lr2/LEGORacers2
3. Steam > Games > Add a Non-Steam Game > Browse > lr2.sh (if the list is empty, set
   the file type at its bottom to All Files). Leave "Force the use of a specific Steam Play compatibility
   tool" off: this is a Linux program.
4. Back in Gaming Mode, start it from the library. Controller layout: "Gamepad" (the game reads an Xbox pad).

Controls
--------
Movies: A, B, Start or Escape skips them (not the first one).
Keyboard and gamepads work at the same time; nothing has to be chosen.
Menus: d-pad or left stick, A to confirm, B to go back. LB / RB turn a brick, LT / RT pick the one before / after.
Race: left stick or d-pad steers, RT or A accelerates, LT or X reverses, B is the handbrake, RB fires, LB is the brick
boost, Y talks, a click of the right stick looks behind, Start pauses.
Keyboard: arrows, Enter, Escape. In split screen the first pad is the first player's, the second the second's.

Every key and button can be changed, for menus and pause too: GAME OPTIONS > CONTROLS > PLAYER 1 > CHOOSE BUTTONS.
DEFAULT on that page puts them back.
The hints show the buttons of the pad or keyboard used last. If they show the wrong pad's symbols: GAME OPTIONS >
CONTROLS > BUTTON SYMBOLS.

Rumble can be turned off under GAME OPTIONS > CONTROLS > PLAYER 1 > VIBRATION. A race pauses by itself when the Deck wakes
from sleep or a pad's connection is lost.

Full screen is the normal way, at the desktop's own size and shape; movies are 4:3 with black at the sides. Other sizes
are under GAME OPTIONS > GRAPHICS.

Switches: /windowed (with /width 1024 /height 768), /skipintro.
Saves and settings: ~/.local/share/LEGO Media/LEGO Racers 2/

If something goes wrong, lr2.log beside lr2.sh says what happened.
Network play is not in this version. Licences: the folder "licenses".
