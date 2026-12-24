LEGO Racers 2 plus for Linux (x86-64), also for the Steam Deck
==============================================================

The game with additions: controllers with their own button hints, wide screens, and more (switches below).
This is a rebuilt program without the game's files. You need your own copy of the game (PC, 2001): an image of its disc
(.iso or .bin), the disc itself, or the folder it is installed in.

You need: 64-bit Linux with glibc 2.30 or newer, and a graphics driver with Vulkan. SteamOS has both.

Start lr2.sh. The first time it opens the launcher. "Find the game's files" looks for your copy of the game (a disc in a
drive, Downloads, the home folder, memory cards, Wine and Proton) and shows what it found: choose it. "Look for it myself"
goes through the folders. A disc or an image is copied (about 450 MB, to ~/.local/share/LEGO Media/LEGO Racers 2/game); an
installed folder can also be used where it is. "Settings" has the screen, the volumes and the language. Then PLAY.

From then on lr2.sh starts the game at once. launcher.sh opens the launcher again.

Updates
-------
At each start lr2.sh asks https://goldenbrick.racing whether there is another version (5 seconds at most), fetches it (about 4 MB,
with a picture that shows how far it is; A or B plays without waiting) and starts it. So the game always is the one that the site has,
and you can race with those who play there. Without a connection, or when anything goes wrong, the version you have starts. If a new
version does not run, the one before comes back by itself.
Your saves, settings, buttons, the game's files and the Steam shortcut are not touched. Updates lie in the folder "updates" here.
This means trust: whoever runs that site, or gets into it, decides what program runs here with your rights. To turn it off:
launcher.sh > Settings > Updates, or make an empty file named "off" in "updates".

If an image cannot be read: install the game (Windows or Wine) and choose the installed folder.

Steam Deck
----------
1. Desktop Mode: put the image of the game's disc into Downloads, or have it on a memory card. Open a terminal (Konsole) and type:
   curl -fsSL https://goldenbrick.racing/linux/install.sh | sh
   That fetches this package into /home/deck/lr2-plus-linux, or renews the one that is there, and puts it into Steam's library. By hand instead:
   tar -xzf ~/Downloads/lr2-plus-linux.tar.gz -C ~   and   ~/lr2-plus-linux/add-to-steam.sh --later
2. Close Steam (its menu: Steam > Exit) and start it again. "LEGO Racers 2 Plus" is in the library now, with an icon and pictures. ("In
   Steam's library" below has more.)
   Leave "Force the use of a specific Steam Play compatibility tool" off: this is a Linux program.
3. Back in Gaming Mode, start it from the library. Controller layout: "Gamepad". The first start opens the launcher: d-pad,
   A to choose, B to go back. No keyboard or mouse is needed. To have the launcher in the library too: Steam > Games > Add a
   Non-Steam Game > Browse > launcher.sh (if the list is empty, set the file type at its bottom to All Files).
4. If lr2.sh does not start, in a terminal (Konsole):
   chmod +x ~/lr2-plus-linux/*.sh ~/lr2-plus-linux/LEGORacers2
5. You may leave the network off: it plays. Updates come at the next start with a connection.
Hints show the Deck's own buttons; with another pad connected, that pad's.

In Steam's library
------------------
launcher.sh > Add to Steam, or add-to-steam.sh in a terminal (over SSH too), gives the game its name, an icon and pictures in Steam's
library, for everybody who has signed in to Steam here. The pictures are made on your computer from your own game files; before
those are set up there are plain ones, and the launcher changes them by itself later.
A shortcut to lr2.sh that you made before is used: its launch options, playing time and collections stay. (If it had another name,
choose its controller layout again if need be: Steam may remember that by the name.) Pictures of your own stay as well.
Steam must be closed for it, because it would write its own list over the new one. If it is running, the launcher (or
add-to-steam.sh --later) waits in the background until it closes. In Gaming Mode: STEAM button > Power > Switch to Desktop. Do not
restart the Deck instead: that ends what is waiting. Steam's list as it was before is kept beside the new one.
add-to-steam.sh --dry-run only says what it would do, --remove takes it out again.

A folder named "game" beside lr2.sh with the game's files, as earlier versions wanted it, still works.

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

Full screen is the normal way, at the desktop's own size and shape; movies are 4:3 with black at the sides.
GAME OPTIONS > GRAPHICS has a window, other sizes, a frame limit and the draw distance; GAME OPTIONS > SOUND has the volumes. They
are kept as soon as they are changed.

Switches (in Steam: the game's Properties > Launch Options): /windowed (with /width 1024 /height 768), /skipintro,
/tour (a series of races with upgrade cards, in Arcade's place in the menu).
Saves and settings: ~/.local/share/LEGO Media/LEGO Racers 2/ (a deleted or replaced save is moved to "Old saves" beside the others)

Playing with others (two to eight)
----------------------------------
MULTIPLAYER in the main menu has the split screen and ONLINE. There one player opens a room and tells the others its code of
six letters (C, or a click on it, copies it; COPY INVITE LINK copies a link that
opens the room in a browser); they type it, or set it with left and right, and join.
YOUR RACER there has your name, driver and car (profile.cfg, beside the settings). All need the same version of this program. The room server is
rooms.goldenbrick.racing; launcher.sh > "Online play" checks whether it answers and can name another one.
To see how to connect, players' programs tell each other their internet addresses. The room server passes that on and
keeps none of it. Some networks let no connection through; then the two play through a third player, if there is one.

Without a room server, by address: one starts lr2.sh with /host, the others with /join ADDRESS. That uses UDP port 47624,
which the host's router must let in unless all are in one house.

If something goes wrong, lr2.log beside lr2.sh says what happened, also with the updates.
Licences: the folder "licenses".
