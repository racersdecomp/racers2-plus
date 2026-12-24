LEGO Racers 2 Plus for Windows 10 and 11 (64-bit)
=================================================

The game with additions: controllers with their own button hints, wide screens, online races, and more (switches below).
This is a rebuilt program without the game's files. You need your own copy of the game (PC, 2001): the disc, an image of it (.iso or .bin),
or the folder it is installed in. Unofficial, and not connected with the LEGO Group.

Install
-------
1. Extract the whole zip file (right click > Extract All) to a folder that you may write to, such as one in Documents. Do not start it from inside the zip
   file, and do not put it into Program Files: it could not update itself there.
2. Start "LEGO Racers 2 Plus". Windows will probably say "Windows protected your PC", because the program is not signed (a certificate costs money
   every year): More info > Run anyway. If Windows does not offer that, Smart App Control is on; it lets no unsigned program run that it does
   not know, and has no exceptions. Whether to turn it off is up to you: it is about your whole computer.
3. The launcher opens. "Find the game's files" looks for your copy of the game and shows what it found: choose it. "Look for it myself" goes
   through the folders. A disc or an image is copied (about 450 MB, to %LOCALAPPDATA%\LEGO Racers 2 plus); an installed folder can also be used
   where it is. "Settings" has the screen, the volumes and the language. Then PLAY.

From then on "LEGO Racers 2 Plus" starts the game at once. "Launcher" opens the launcher again. For the desktop: right click on
"LEGO Racers 2 Plus" > Send to > Desktop. In Steam: Games > Add a Non-Steam Game > Browse.

Updates
-------
At each start it asks https://goldenbrick.racing whether there is another version (5 seconds at most), fetches it (about 5 MB, with a picture that
shows how far it is; Escape plays without waiting) and starts it. So the game always is the one that the site has, and you can race with those who
play there. Without a connection, or when anything goes wrong, the version you have starts. If a new version does not run, the one before comes
back by itself.
Your saves, settings, buttons and the game's files are not touched. Updates lie in the folder "updates" here.
This means trust: whoever runs that site, or gets into it, decides what program runs here with your rights. To turn it off:
Launcher > Settings > Updates, or make an empty file named "off" in "updates".
For online races Windows may ask whether the program may use the network, and again after an update. Races usually work with either answer.

Controls
--------
Keyboard and gamepads work at the same time; nothing has to be chosen.
Menus: d-pad or left stick, A to confirm, B to go back. LB / RB turn a brick, LT / RT pick the one before / after.
Race: left stick or d-pad steers, RT or A accelerates, LT or X reverses, B is the handbrake, RB fires, LB is the brick
boost, Y talks, a click of the right stick looks behind, Start pauses.
Keyboard: arrows, Enter, Escape. Every key and button can be changed: GAME OPTIONS > CONTROLS > PLAYER 1 > CHOOSE BUTTONS.

Switches (behind the program in a shortcut's Target, or in Steam's Launch Options): /windowed (with /width 1024 /height 768), /skipintro,
/tour (a series of races with upgrade cards, in Arcade's place in the menu).

Playing with others (two to eight)
----------------------------------
MULTIPLAYER in the main menu has the split screen and ONLINE. There one player opens a room and tells the others its code of six letters; they
type it and join, from Windows, Linux, the Steam Deck or a browser. All need the same version. To see how to connect, players' programs
tell each other their internet addresses. The room server passes that on and keeps none of it.

Remove it
---------
Delete this folder and %LOCALAPPDATA%\LEGO Racers 2 plus (the game's files). Saves are in Documents\Games\LEGO Racers 2, where the original
game has them too. The language is in the
registry, under HKEY_CURRENT_USER\Software\LEGO media\games.

If something goes wrong, lr2.log here says what happened, also with the updates.
Licences: the folder "program\licenses". Source: https://github.com/racersdecomp/racers2-plus
