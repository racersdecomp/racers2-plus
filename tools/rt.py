"""The scripted scenarios (keys, clock, what counts as reached) that tools/port.py and the other checks run, and the reader of
the launcher's result file. A library: `port.py check NAME` runs one; the names are the keys of SCENARIOS.

Cut down in Plus from the preservation repository's tool of this name, which also runs the original with parts of our code."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SHARED = Path(os.environ.get("LR2_SHARED") or ROOT)
# Games at once (named mutexes in lr2launch, released by the kernel if a launcher dies), and how long one waits for its turn.
SLOTS = int(os.environ.get("RT_SLOTS", "8"))
SLOT_WAIT = int(os.environ.get("RT_SLOT_WAIT", "1800"))
# Game command line for every launch: windowed, so the desktop stays usable and screenshots work.
GAME_ARGS = os.environ.get("LR2_GAME_ARGS", "/windowed").split()
# Game-state check at the timeout (launcher --probe; "A" = dword at A, "A>OFF" = dword at [A]+OFF) and the values
# a pass requires ("0x554450=4"): a run that is alive but did not get there is a FAIL with outcome NOT-REACHED.
PROBE = ""
EXPECT = []
FRAMES = None  # explicit frame budget (--frames, or the scenario's FIXED_FRAMES); None = timeout s of game time


def die(msg, code=2):
    print(f"rt: {msg}")
    sys.exit(code)


def parse_result(path):
    r = {"windows": [], "hits": {}, "exc": [], "msgs": [], "outcome": "NONE", "samples": [], "laststack": []}
    if not path.exists():
        return r
    for line in path.read_text(errors="replace").splitlines():
        p = line.split(" ", 1)
        k, rest = p[0], p[1] if len(p) > 1 else ""
        if k == "outcome":
            r["outcome"] = rest
        elif k in ("exitcode", "dllbase"):
            r[k] = int(rest, 16)
        elif k in ("elapsed_ms", "stage", "hooks", "exceptions", "msgboxes", "messages", "slotwait_ms", "cpu_ms",
                   "launcher_cpu_ms", "frames"):
            r[k] = int(rest)
        elif k == "window":
            r["windows"].append(rest)
        elif k == "hit":
            a, n = rest.split()
            r["hits"][int(a, 16)] = int(n)
        elif k == "exc":
            t = rest.split()
            e = {"code": int(t[2], 16), "eip": int(t[4], 16), "info0": int(t[6], 16), "info1": int(t[7], 16),
                 "unhandled": t[9] == "1"}
            i = 12
            while i < len(t) and t[i] != "stack":
                e[t[i]] = int(t[i + 1], 16)
                i += 2
            e["stack"] = [int(x, 16) for x in t[i + 1:]]
            r["exc"].append(e)
        elif k == "msgbox":
            r["msgbox"] = rest
        elif k == "msg":
            r["msgs"].append(rest.split(" ", 1)[1] if " " in rest else rest)
        elif k == "sample":
            ms, eip = rest.split()
            r["samples"].append((int(ms), int(eip, 16)))
        elif k == "laststack":
            r["laststack"] = [int(x, 16) for x in rest.split()]
        elif k == "shot":
            r["shot"] = rest
        elif k == "probe":
            e, v = rest.rsplit(" ", 1)
            r.setdefault("probe", {})[e] = None if v == "?" else int(v, 16)
        elif k == "stop":  # (perfA) fixed-step frame-count stop: REACHED / STALLED / WALL-TIMEOUT, stop frame
            t = rest.split()
            r["stop"] = t[0]
            r["stop_frame"] = int(t[1])
        elif k == "close":  # launcher --close: state, exit code, ms, exceptions recorded before the close
            t = rest.split()
            r["close"] = {"state": t[0], "code": int(t[1], 16), "ms": int(t[2]), "exc": int(t[3])}
    if "close" in r:  # exception slots filled during the close (8 slots; the last one is overwritten when full)
        n0, n = r["close"]["exc"], r.get("exceptions", 0)
        for i, e in enumerate(r["exc"]):
            e["at_close"] = i >= n0 or (n0 >= len(r["exc"]) and i == len(r["exc"]) - 1 and n > n0)
    return r


# (rt10) Save fixtures: LR2_SAVES=<name> (a scenario's env) = the directory $LR2_SHARED/build-hook/rtsaves/<name>/ holding
# a GameSave (+ LR2.cfg). Every launch gets a private copy as <docs>/Games/LEGO Racers 2/Saved Games/ (a short path: the original's buffers hold 128 bytes) and
# lr2tap answers the game's "My Documents" query with <docs> (LR2HOOK_DOCS): the scenario starts from
# that saved game (CONTINUE GAME), every launch reads the same bytes, and nothing the game saves reaches the user's
# documents. Fixtures are local-only (a player's save: never committed); a missing fixture stops the run.
SAVES_DIR = SHARED / "build-hook" / "rtsaves"


def saves_fixture():
    name = os.environ.get("LR2_SAVES")
    if not name:
        return None
    d = SAVES_DIR / name
    if not (d / "GameSave").is_file():
        die(f"save fixture {d} has no GameSave (local only; how to make one: PORTING.md, The save fixture)")
    return d


_disc = [None]


def disc_state():
    """The game's CD check (0x40a6d0): registry HKLM\\SOFTWARE\\LEGO media\\games\\LEGO Racers 2 `CDpath`, then
    `<CDpath>\\language\\export.Swe` must exist on a CD-ROM drive. Returns (ok, message)."""
    if _disc[0] is None:
        import ctypes
        import winreg
        try:
            k = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\LEGO media\games\LEGO Racers 2", 0,
                               winreg.KEY_READ | winreg.KEY_WOW64_32KEY)
            cd = winreg.QueryValueEx(k, "CDpath")[0]
        except OSError:
            _disc[0] = (False, "DISC CHECK WILL FAIL: no CDpath in the registry (game not installed?)")
            return _disc[0]
        root = cd.rstrip("\\")[:2] + "\\"
        f = Path(cd.rstrip("\\") + "\\language\\export.Swe")
        if not f.exists():
            _disc[0] = (False, f"DISC NOT MOUNTED: {f} missing; the game will wait at the CD check. Mount your "
                               "disc image (PowerShell: Mount-DiskImage -ImagePath '<path>\\LEGO Racers 2.iso') "
                               f"so that it appears as {cd}")
        elif ctypes.windll.kernel32.GetDriveTypeW(root) != 5:  # DRIVE_CDROM
            _disc[0] = (False, f"DISC CHECK WILL FAIL: {root} is not a CD-ROM drive")
        else:
            _disc[0] = (True, f"disc: {cd} mounted")
    return _disc[0]


# Canned scenarios: game command line, scripted keys, timeout. Coverage (functions / units of ours that ran)
# is the metric. Keys: ESC skips the 2nd and 3rd intro movie (FUN_00499500 polls GetAsyncKeyState(VK_ESCAPE)
# every 100 ms; the first movie, "LEGO splash", is not skippable), so ESC is pressed every 1.5 s through the
# movie phase.
def _every(key, start, end, step):
    out, t = [], start
    while t <= end:
        out.append(f"{t:g}:{key}")
        t += step
    return ",".join(out)


_SKIP_MOVIES = _every("ESC/A", 3, 40, 1.5)  # /A: GetAsyncKeyState only, so the menus never see it
# Front end -> arcade race (zero-hook walk checked with screenshots, fast start; the main menu is up at ~10 s):
# 1 PLAYER, DOWN to ARCADE, world SANDY BAY, track DIG-A-BRICK, LAPS 2, ENTER NAME (the tick is preselected),
# CHOOSE RACER, car, -> loading -> race (racing at ~50 s). /D = DirectInput only.
# Times are ACTIVE time (LR2HOOK_KEYCLOCK=active: frames, <= 50 ms each; ~ wall time - 7 s here), so slower
# loading (all hooks, 8 parallel instances in a bisect) stretches the script instead of breaking it. Two spare
# ENTERs (34, 37) cover a late "ARE YOU HAPPY WITH YOUR CHOICES"; they are harmless in the race.
_TO_RACE = ("6:ENTER/D,8:DOWN/D,10:ENTER/D,13:ENTER/D,16:ENTER/D,19:ENTER/D,22:ENTER/D,25:ENTER/D,28:ENTER/D,"
            "31:ENTER/D,34:ENTER/D,37:ENTER/D")
# (rt10) Adventure > CONTINUE GAME > YES (the confirmation defaults to NO): the saved game's world, mode 3 at ~25 s.
_ADV_CONTINUE = "6:ENTER/D,9:ENTER/D,12:DOWN/D,14:ENTER/D,17:LEFT/D,19:ENTER/D"


def _yes_pairs(start, end, step, double=False):
    """LEFT then ENTER one second later, every step s: advances dialogs and answers a YES/NO question YES.
    double (tools16): a second LEFT 0.6 s later and ENTER at 1.1 s, for a YES/NO box that opens between the first LEFT
    and the ENTER (the Dino jump question, at 5.75 s of its script, was answered NO that way)."""
    out, t = [], start
    while t <= end:
        out.append(f"{t:g}:LEFT/D,{t + 0.6:g}:LEFT/D,{t + 1.1:g}:ENTER/D" if double else f"{t:g}:LEFT/D,{t + 1:g}:ENTER/D")
        t += step
    return ",".join(out)


# In a race: g_unk0x554450 (game mode) = 4 and the race manager's state [[0x554474]+0x58] = 2 (arcade, racing).
_RACE_PROBE = ("0x554450;0x554474>0x58", ["0x554450=4", "0x554474>0x58=2"])
# name: (game command line, scripted keys, timeout s, what "reached" means, fast start)
SCENARIOS = {
    "boot": ("/windowed", "", 25, "start-up and the intro movies, no input", False),
    "intro": ("/windowed", _SKIP_MOVIES, 55, "intro movies skipped with ESC, front end", False),
    "menu": ("/windowed", "", 20, "front end main menu (fast start)", True),
    "race": ("/windowed", _TO_RACE + ",42:UP/D:20000", 70, "arcade race Sandy Bay, accelerating 20 s", True),
    # (rt6) zero-hook walks checked with screenshots (fast start, --fixed-step 33333, key clock active):
    # pause: the race, ESC at 50 s opens PAUSED (RESUME / RESTART / MUSIC VOL / SFX VOL / QUIT RACE), DOWN DOWN to
    # MUSIC VOL, LEFT / RIGHT (volume back where it was), ESC resumes.
    "pause": ("/windowed", _TO_RACE + ",42:UP/D:20000,50:ESC/D,53:DOWN/D,55:DOWN/D,57:LEFT/D,59:RIGHT/D,61:ESC/D",
              80, "arcade race with the pause menu", True),
    # builder: MAIN MENU 1 PLAYER -> ADVENTURE -> NEW GAME -> the character builder (up at ~40 s), browse faces.
    "builder": ("/windowed", "6:ENTER/D,9:ENTER/D,13:ENTER/D,17:ENTER/D,44:RIGHT/D,46:RIGHT/D,48:LEFT/D,50:ENTER/D,"
                "53:RIGHT/D,55:ENTER/D", 65, "adventure new game, character builder", True),
    # options: GAME OPTIONS -> SOUND, ESC, CONTROLS, ESC, CATCH UP, ESC (GRAPHICS is skipped: nothing is changed or
    # written).
    "options": ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,15:ESC/D,17:DOWN/D,18:ENTER/D,21:ESC/D,"
                "23:DOWN/D,24:DOWN/D,25:ENTER/D,28:ESC/D,30:ESC/D", 40, "game options screens", True),
    # twoplayer: MAIN MENU 2 PLAYER, ENTER through both players' choices -> split-screen race (~52 s), both idle
    # then player 1 accelerating.
    "twoplayer": ("/windowed", "6:DOWN/D,7:ENTER/D," + ",".join(f"{t}:ENTER/D" for t in range(10, 65, 3))
                  + ",70:UP/D:20000", 100, "2-player split-screen arcade race", True),
    # demo: no input; after 45 s idle on the main menu the attract mode starts AI-only demo races that cycle the
    # worlds (Mars at ~90 s, Arctic at ~210 s of game time); race state 3 = demo racing. (rt9) Timeout 200 s: the
    # second demo race runs ~172-232 s; at 240 s even the zero-hook original was between races (NOT-REACHED).
    "demo": ("/windowed", "", 200, "attract-mode demo races (AI only, other worlds)", True),
    # (rt7) fullrace: the race scenario's menu path, then lr2hook's autosteer (LR2HOOK_AUTOSTEER, hook/hookmain.cpp)
    # drives the player round Sandy Bay along an AI racer's lap (tools/steer/sandybay.txt) to the finish and the
    # results screen. The decision is a function of the presented state, so fixed-step runs stay deterministic.
    "fullrace": ("/windowed", _TO_RACE, 260, "arcade race Sandy Bay driven to the finish (autosteer)", True),
    # (rt9) adventure: 1P > ADVENTURE > NEW GAME, ENTER through the character builder (~40 s) and the car builder's
    # tutorial (~66 s), three ESCs up to the car builder's top bar, RIGHT to the garage, ENTER through Sparky's
    # introduction in the Sandy Bay adventure world (game mode 3 = foyer / explore, ~150 s), then drive 30 s
    # (UP, a LEFT and a RIGHT tap; the car ends in the sea and respawns). Zero-hook walk checked with screenshots.
    "adventure": ("/windowed", "6:ENTER/D,9:ENTER/D,13:ENTER/D,17:ENTER/D," + _every("ENTER/D", 44, 120, 4)
                  + ",124:ESC/D,128:ESC/D,132:ESC/D,136:RIGHT/D," + _every("ENTER/D", 140, 196, 4)
                  + ",200:UP/D:30000,210:LEFT/D:600,220:RIGHT/D:600", 248,
                  "adventure new game: character + car builder, then driving in the Sandy Bay world", True),
    # (rt10) Save-game adventure scenarios: 1P > ADVENTURE > CONTINUE GAME > YES loads the save fixture LR2_SAVES
    # (a local-only copy of a player's save that has the other worlds open; see SAVES_DIR) into the Sandy Bay world
    # (mode 3) at ~25 s. lr2hook's scripted teleports (LR2HOOK_ACTIONS, tools/steer/*_act.txt) then put the car into
    # a trigger sphere instead of driving there. bossmars / bossarctic: the jump point to Mars / the Arctic, the talk
    # button (key 3, DIK 0x04), LEFT + ENTER pairs answer YES through Sparky's dialog, the world loads (~80 s), a
    # second teleport into the foyer's boss gate starts the boss challenge race (mode 4, game kind 6, track 5; the
    # mech / the berg), the player holds UP. bonus: into the lower Sandy Bay bonus vortex -> the bonus game (mode 6),
    # LEFT + ENTER through its introduction, then UP. Zero-hook walks checked with screenshots (rt10).
    "bossmars": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3) + "," + _yes_pairs(93, 99, 3)
                 + ",102:UP/D:50000", 170, "adventure save: jump to Mars, the Mars boss challenge race (mech)", True),
    "bossarctic": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3) + "," + _yes_pairs(93, 99, 3)
                   + ",102:UP/D:50000", 170, "adventure save: jump to the Arctic, the Arctic boss challenge race (berg)",
                   True),
    "bonus": ("/windowed", _ADV_CONTINUE + "," + _yes_pairs(34, 100, 3) + ",104:UP/D:30000", 150,
              "adventure save: the Sandy Bay bonus game (through the bonus vortex)", True),
    # (tools16) the other two bosses, same route as bossmars (teleports: tools/steer/boss{dino,cc}_act.txt; gate
    # positions and indices from DINO.WRL / CARCRAZE.WRL: build/scratch-tools16/hs.py).
    "bossdino": ("/windowed", _ADV_CONTINUE + ",34:0x04/D," + _yes_pairs(38, 71, 3, True) + "," + _yes_pairs(93, 99, 3)
                 + ",102:UP/D:50000", 170, "adventure save: jump to Dino Island, its boss challenge race (Sanister)",
                 True),
    "bosscc": ("/windowed", _ADV_CONTINUE + ",34:0x04/D,45.5:0x04/D,48.5:0x04/D," + _yes_pairs(38, 71, 3, True) + "," + _yes_pairs(93, 99, 3)
               + ",102:UP/D:50000", 170, "adventure save: jump to Xalax, its boss challenge race (Rocket Racer)", True),
    # (cov1) coverage scenarios for the equivalent-not-identical tail. weapons: the Sandy Bay
    # race with the player holding UP and tapping every candidate fire / weapon key (SPACE, CTRL, ALT, SHIFT, digits 1,2,4)
    # every 1.5 s from 52 s, so the player's picked-up weapons and the AI's fire (nemesis, shockwave, ice spikes ...).
    "weapons": ("/windowed", _TO_RACE + ",42:UP/D:40000," + _every("SPACE/D", 52, 100, 1.5) + "," + _every("CTRL/D", 52.5, 100, 1.5)
                + "," + _every("0x02/D", 53, 100, 1.5) + "," + _every("0x03/D", 53.5, 100, 1.5) + "," + _every("ALT/D", 54, 100, 3),
                110, "arcade race Sandy Bay, fire keys tapped throughout", True),
    # fullfire: the fullrace lap (autosteer round Sandy Bay, picks up the powerup bricks on the way) with the default keyboard
    # player 1 buttons 1..6 (DIK 0x02..0x07; gamemgr.cpp SetDefaultControllerMappings) tapped in turn every 0.4 s from 52 s:
    # one of them fires the held weapon.
    "fullfire": ("/windowed", _TO_RACE + "," + ",".join(_every(f"0x0{d}/D", 52 + 0.4 * (d - 2), 235, 2.4) for d in range(2, 8)),
                 260, "arcade race Sandy Bay driven to the finish, weapon buttons tapped throughout", True),
    # options2: SOUND with LEFT/RIGHT on the sliders, CONTROLS with ENTER (rebind prompt) then ESC.
    "options2": ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,13.5:DOWN/D,14.5:LEFT/D,15.2:LEFT/D,16:RIGHT/D,16.7:RIGHT/D,"
                 "17.5:DOWN/D,18.5:LEFT/D,19.2:RIGHT/D,20.5:ESC/D,22:ESC/D,24:DOWN/D,25:ENTER/D,27:DOWN/D,28:ENTER/D,30:ESC/D,32:RIGHT/D,"
                 "33:ENTER/D,35:ESC/D,37:ESC/D,39:ESC/D", 50, "game options: sound sliders, controls rebind attempt", True),
}
# highsound: GAME OPTIONS -> SOUND -> QUALITY, one right from the default (MEDIUM, stereo) to "high" (DirectSound3D: the game's
# other driver, cSound3D), back out to the main menu with its move sounds, then the race scenario's path, 26 s later.
SCENARIOS["highsound"] = ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:ENTER/D,14:DOWN/D,15:DOWN/D,16:ENTER/D,"
                          "19:RIGHT/D,20:ENTER/D,22:ESC/D,24:ESC/D,28:UP/D,29:UP/D,30:UP/D,"
                          + ",".join(f"{float(t.split(':')[0]) + 26:g}:{t.split(':', 1)[1]}" for t in _TO_RACE.split(","))
                          + ",68:UP/D:20000", 100, "sound quality set to high (DirectSound3D), then an arcade race", True)
# (cov2) cheats: the front-end main menu's cLegoCheatDetector (cSecondaryManager::UpdateMenu) sees the stick-edge codes
# g_cheatSequence11 (LEFT x4, RIGHT x4, UP x4, DOWN x4; stick dir 0..3 = AxesBits 1, 2, 4, 8 = left, right, up, down) and
# g_cheatSequence12 (L R U D L R, each x3); taps 0.16 s apart, held 70 ms (the default hold is 250 ms, which merges taps into one edge) (repeat limit 0.3 s on the game clock). With the save fixture loaded the cheat
# reaches cStoryManager::ActivateCheat when gpRaceData->m_unk0x04 is set.
def _cheat_taps(start, groups):
    out, t = [], start
    for key, n in groups:
        for _ in range(n):
            out.append(f"{t:g}:{key}/D:70")
            t += 0.16
    return ",".join(out)


SCENARIOS["cheats"] = ("/windowed", _cheat_taps(8, [("LEFT", 4), ("RIGHT", 4), ("UP", 4), ("DOWN", 4)]) + ","
                       + _cheat_taps(14, [(k, 3) for k in ("LEFT", "RIGHT", "UP", "DOWN", "LEFT", "RIGHT")]), 30,
                       "front-end main menu: stick cheat codes 11 and 12 typed with the arrow keys", True)
# advcheats: the same codes in the Sandy Bay adventure world (save fixture, ~25 s in): ESC opens the pause menu (UpdateMenu), then
# the codes, where gpRaceData->m_unk0x04 should be set, so cLegoCheatDetector::ActivateCheat reaches cStoryManager::ActivateCheat.
SCENARIOS["advcheats"] = ("/windowed", _ADV_CONTINUE + ",40:ESC/D," + _cheat_taps(44, [("LEFT", 4), ("RIGHT", 4), ("UP", 4), ("DOWN", 4)]) + "," + _cheat_taps(52, [(k, 3) for k in ("LEFT", "RIGHT", "UP", "DOWN", "LEFT", "RIGHT")]), 70,
                          "adventure save: pause menu, stick cheat codes 11 and 12", True)
# giveweapons: the fullrace lap (autosteer), and lr2hook's "weapon MS TYPE" actions (tools/steer/giveweapons_act.txt) hand the
# player's racer weapon types 1..7 in turn (cWeaponsManager::RacerDemandsAWeapon); buttons 1..6 and SPACE are tapped every 6 s
# so the held weapon is fired (the AI racers rarely get shockwave / ice spikes etc.). Needs no save fixture.
SCENARIOS["giveweapons"] = ("/windowed", _TO_RACE + "," + ",".join(_every(f"0x0{d}/D", 52 + 1.0 * (d - 2), 150, 7) for d in range(2, 8)),
                            200, "arcade race Sandy Bay, player given weapon types 1..7 in turn and firing", True)
# demoweapons: the attract-mode demo (AI only), lr2hook's "weapon MS TYPE" actions (tools/steer/demoweapons_act.txt) give its first
# racer weapon types 1..7 in turn (key clock: there is no key script, so it may not run); the AI fires them itself (carai.cpp StandardProjectileUsage). (A human player's fire
# key does not fire a given weapon in giveweapons:.)
SCENARIOS["demoweapons"] = ("/windowed", "1:ESC/A", 200, "attract-mode demo race, its first racer given shockwave then ice spikes", True)
# fullrace_end: fullrace, then ENTER taps (hold 100 ms) every 4 s from 150 s: past the finish the results screen (race state 6) waits
# for a human's button press, after which cRaceManager::AdjustDynamicDifficulty runs (if m_unk0x60 == 0) and the next states follow.
SCENARIOS["fullrace_end"] = ("/windowed", SCENARIOS["fullrace"][1] + "," + _every("ENTER/D:100", 150, 255, 4), 270,
                             "arcade race Sandy Bay driven to the finish, ENTER taps through the results screens", True)
# graphics: GAME OPTIONS -> GRAPHICS (3rd entry: the screen that builds the cSlider rows, cSlider::FUN_0041a340): LEFT then RIGHT on
# the first slider (net zero change; the display-mode slider, which would call cDisplay::SetMode, is not touched), ESC out.
SCENARIOS["graphics"] = ("/windowed", "6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:DOWN/D,13:DOWN/D,15:ENTER/D,18:LEFT/D:70,"
                         "19.5:RIGHT/D:70,21:ESC/D,23:ESC/D,25:ESC/D", 40, "game options: graphics screen, first slider left/right", True)
# resolution: GAME OPTIONS -> GRAPHICS -> 4th slider two steps up, confirm (the device is reset), back to the main menu. Full
# screen, on a desktop of its own. In a window (resolutionw) the original does nothing and the port resizes it, so from the
# confirmation on the two differ.
_RESOLUTION = ("6:DOWN/D,7:DOWN/D,8:DOWN/D,9:ENTER/D,12:DOWN/D,13:DOWN/D,15:ENTER/D,17:DOWN/D,18:DOWN/D,19:DOWN/D,"
               "20.5:RIGHT/D:70,21.5:RIGHT/D:70,22.5:DOWN/D,23.5:ENTER/D,28:ESC/D,30:ESC/D")
SCENARIOS["resolution"] = ("", _RESOLUTION, 40, "full screen: change the screen resolution", True)
SCENARIOS["resolutionw"] = ("/windowed", _RESOLUTION, 40, "the same in a window: ours resizes it, the original does nothing", True)
# (cov1) arcade races in the other worlds. Needs the save fixture (LR2_SAVES=continue1) so the worlds are open: the CHOOSE WORLD
# list is SANDY BAY (selected), DINO ISLAND, MARS, ARCTIC, XALAX; n DOWNs then ENTER at ~13 s, then the _TO_RACE path.
def _world_race(n, fire=True, track=0):
    keys = "6:ENTER/D,8:DOWN/D,10:ENTER/D," + ",".join(f"{12 + 0.4 * i:g}:DOWN/D" for i in range(n))
    keys += ",13.8:ENTER/D," + ",".join(f"{15 + 0.4 * i:g}:DOWN/D" for i in range(track)) + ",16.5:ENTER/D,19:ENTER/D,22:ENTER/D,25:ENTER/D,28:ENTER/D,31:ENTER/D,34:ENTER/D,37:ENTER/D,42:UP/D:40000"
    if fire:
        keys += "," + _every("SPACE/D", 52, 100, 2) + "," + _every("CTRL/D", 53, 100, 2)
    return keys


for _n, _w in ((1, "dino"), (2, "mars"), (3, "arctic"), (4, "xalax")):
    SCENARIOS[f"race_{_w}"] = ("/windowed", _world_race(_n), 110, f"arcade race in {_w} (save fixture, world select DOWN x{_n})", True)
# (perfA) frame budgets of fixed-step runs (frames at 33333 us = 30 per game second), where the scenario's timeout
# (wall seconds, tuned for the real clock) would be too short as game time: the race's statediff window must reach
# well past the race start (frame ~1260) - rt7's culprits diverged at frames 2565 (0x456a00) and 6544 (demo).
FIXED_FRAMES = {"race": 6000}
# Extra lr2hook environment per scenario (rt7).
_SCENARIO_ENV = {
    "fullrace": {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt")},
    # (rt9) the adventure world has no race manager: trace the foyer manager's state and its player car
    "fullfire": {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt")},
    "adventure": {"LR2_TRACE_EXTRA": str(Path(__file__).resolve().parent / "steer" / "adventure_trace.txt")},
    # (rt10) save-game adventure scenarios: the save fixture, the scripted teleports, the extra trace fields
    **{name: {"LR2_SAVES": "continue1",
              "LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / f"{name}_act.txt"),
              "LR2_TRACE_EXTRA": str(Path(__file__).resolve().parent / "steer" / "adventure2_trace.txt"),
              # (tools16) the fixed-step clock: on the wall clock ~half of all-hook runs (and some zero-hook runs) crash
              # at ~21 s in cScriptTrigger::VTable0x18 -> cObject::IsVisible with gpCurrentCamera not yet set while the
              # saved world loads; fixed-step runs never did (20+ runs) and finish the 170 s budget in ~6 s headless
              "LR2HOOK_FIXEDSTEP": "33333"}
       for name in ("bossmars", "bossarctic", "bonus", "bossdino", "bosscc")},
}
_SCENARIO_ENV["giveweapons"] = {"LR2HOOK_AUTOSTEER": str(Path(__file__).resolve().parent / "steer" / "sandybay.txt"),
                                "LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / "giveweapons_act.txt"),
                                "LR2HOOK_FIXEDSTEP": "33333"}  # (cov2)
_SCENARIO_ENV["demoweapons"] = {"LR2HOOK_ACTIONS": str(Path(__file__).resolve().parent / "steer" / "demoweapons_act.txt")}  # (cov2)
_SCENARIO_ENV["fullrace_end"] = dict(_SCENARIO_ENV["fullrace"])  # (cov2)
_SCENARIO_ENV["cheats"] = {"LR2_SAVES": "continue1"}  # (cov2)
_SCENARIO_ENV["advcheats"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# Each boss race left by the pause menu's last entry, back into the world. Xalax's starts later, after its introduction.
for _n, _t in (("bossmars", 135), ("bossarctic", 135), ("bossdino", 135), ("bosscc", 185)):
    _keys = ("ESC", "DOWN", "DOWN", "DOWN", "DOWN", "ENTER", "LEFT", "ENTER")
    SCENARIOS[f"{_n}_quit"] = ("/windowed", SCENARIOS[_n][1].split(",102:")[0] + "".join(
        f",{_t + 2 * _i}:{_k}/D" for _i, _k in enumerate(_keys)), _t + 40, SCENARIOS[_n][3] + ", then quit", True)
    _SCENARIO_ENV[f"{_n}_quit"] = _SCENARIO_ENV[_n]
# Seven times into the adventure's world and back to the main menu: what stays behind in the game's heap adds up. In a browser the fifth
# return crashed (blocks of the WebGPU library between the game's).
def _requit(times):
    keys = []
    for i in range(times):
        t = 6 + 50 * i
        keys += [(t, "ENTER"), (t + 3, "ENTER"), (t + 6, "DOWN"), (t + 8, "ENTER"), (t + 11, "LEFT"), (t + 13, "ENTER"), (t + 30, "ESC"),
                 (t + 32, "UP"), (t + 35, "ENTER"), (t + 37, "LEFT"), (t + 39, "ENTER")]
    return ",".join(f"{t}:{key}/D" for t, key in keys)


SCENARIOS["requit"] = ("/windowed", _requit(7), 356, "continue the adventure and quit to the menu, seven times", True)
_SCENARIO_ENV["requit"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# (cov1) the same with the track list moved down: race_<world>_t<k> = the k-th track below the first (snow, night sky ...)
for _n, _w in ((1, "dino"), (2, "mars"), (3, "arctic"), (4, "xalax")):
    for _k in (1, 2):
        SCENARIOS[f"race_{_w}_t{_k}"] = ("/windowed", _world_race(_n, track=_k), 110,
                                          f"arcade race in {_w}, track {_k} down the list (save fixture)", True)
for _w in [f"{w}{t}" for w in ("dino", "mars", "arctic", "xalax") for t in ("", "_t1", "_t2")]:  # (cov1) fixed-step clock for determinism (as the boss scenarios)
    _SCENARIO_ENV[f"race_{_w}"] = {"LR2_SAVES": "continue1", "LR2HOOK_FIXEDSTEP": "33333"}
# Scenarios whose "reached" is checked by a memory probe at the timeout (mode 4 = race; race state 2 / 3 = demo).
_PROBES = {
    "race": _RACE_PROBE,
    "pause": _RACE_PROBE,
    "highsound": _RACE_PROBE,
    "twoplayer": _RACE_PROBE,
    "demo": ("0x554450;0x554474>0x58", ["0x554450=4"]),
    "adventure": ("0x554450", ["0x554450=3"]),  # game mode 3: foyer / explore (adventure world)
    "fullrace": ("0x554450;0x554474>0x58", ["0x554450=4", "0x554474>0x58=6"]),  # race over: state 2 racing -> 4 finished -> 6 results
    # (rt10) racing (mode 4, race state 2) the boss challenge (game kind 6) of world 3 (Mars) / 1 (Arctic)
    "bossmars": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc",
                 ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=3"]),
    "bossarctic": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc",
                   ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=1"]),
    "bonus": ("0x554450;0x53e3c0>0xc", ["0x554450=6", "0x53e3c0>0xc=0"]),  # game mode 6: bonus game, Sandy Bay
    # (tools16) world 2 = Dino Island, 4 = Xalax (cc); +0x1e04 of the story manager = the track unlock bits (shown)
    "bossdino": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc;0x554484>0x1e04",
                 ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=2"]),
    "bosscc": ("0x554450;0x554474>0x58;0x53e3c0>0x8;0x53e3c0>0xc;0x554484>0x1e04",
               ["0x554450=4", "0x554474>0x58=2", "0x53e3c0>0x8=6", "0x53e3c0>0xc=4"]),
}


def set_clock(speed=None, fixed_step=None, fast=None):
    """Clock / fast-start options for lr2hook.dll (env vars, part of the result-cache key)."""
    for k, v in (("LR2HOOK_SPEED", speed), ("LR2HOOK_FIXEDSTEP", fixed_step)):
        if v is not None:
            os.environ[k] = str(v)
    if fast is not None:
        if fast:
            os.environ["LR2HOOK_FASTSTART"] = "1"
        else:
            os.environ.pop("LR2HOOK_FASTSTART", None)


# (nd1) Headless mode: lr2hook / lr2tap give the game a null Direct3D 8 (hook/nulld3d8.cpp) whose adapter answers are
# replayed from D3D_CAPTURE, recorded once on the real device (LR2HOOK_D3DCAPTURE, PORTING.md "Linux"). No display is
# needed; state and draw-call traces are those of the real device (validated:); screenshots are
# black (pixel oracle: --real-display). The capture's content is part of every cache key (d3d_key).
D3D_CAPTURE = SHARED / "build-hook" / "d3d8_capture.txt"


def set_headless(flag=None):
    if flag is None:
        flag = os.environ.get("RT_HEADLESS", "0") == "1"
    if not flag:
        os.environ.pop("LR2HOOK_HEADLESS", None)
        os.environ.pop("LR2HOOK_D3DDATA", None)
        return
    if not D3D_CAPTURE.exists():
        print(f"rt: --headless needs {D3D_CAPTURE}: record it once (PORTING.md, Linux) "
              "or use --real-display", flush=True)
        sys.exit(2)
    os.environ["LR2HOOK_HEADLESS"] = "1"
    os.environ["LR2HOOK_D3DDATA"] = str(D3D_CAPTURE)


# ---------------------------------------------------------------- state traces (rt4; tools/rtstate.py)
STATE_FIXED_STEP = "33333"  # us per frame (30 fps: half the frames to render per game second): the deterministic clock statediff / bisect --state use by default


def scenario_env(name, extra_keys=None, fixed_step=True):
    """Set the environment of scenario `name` (keys, args, fast start, key clock, probe) for later launches;
    with fixed_step the deterministic clock (and main-thread timers) unless --fixed-step / --speed were given.
    Returns the scenario's timeout."""
    global GAME_ARGS, PROBE, EXPECT
    if name not in SCENARIOS:
        die(f"unknown scenario {name}")
    args, keys, timeout, what, fast = SCENARIOS[name]
    for k, v in _SCENARIO_ENV.get(name, {}).items():
        os.environ.setdefault(k, v)
    if "LR2HOOK_FASTSTART" not in os.environ and fast:
        set_clock(fast=True)
    if keys or extra_keys:
        os.environ.setdefault("LR2HOOK_KEYCLOCK", "active")
    if name in _PROBES and not EXPECT:
        PROBE, EXPECT = _PROBES[name][0], list(_PROBES[name][1])
    if extra_keys:
        keys = ",".join(k for k in (keys, extra_keys) if k)
    GAME_ARGS = args.split()
    if keys:
        os.environ["LR2HOOK_KEYS"] = keys
    if fixed_step and "LR2HOOK_FIXEDSTEP" not in os.environ and "LR2HOOK_SPEED" not in os.environ:
        os.environ["LR2HOOK_FIXEDSTEP"] = STATE_FIXED_STEP
    _scenario_frames(name)
    return timeout


def _scenario_frames(name):
    """Fixed-step clock and no --frames: the scenario's frame budget (FIXED_FRAMES) at 33333 us per frame, scaled
    to the step in use (the same game time)."""
    global FRAMES
    step = os.environ.get("LR2HOOK_FIXEDSTEP")
    if FRAMES is None and step and name in FIXED_FRAMES:
        FRAMES = int(round(FIXED_FRAMES[name] * 33333 / int(float(step))))
