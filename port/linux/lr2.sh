#!/bin/sh
# Starts LEGO Racers 2 with the player's own game files, which the program asks for the first time. README.txt says more.
#   lr2.sh [GAME FOLDER] [the game's switches, such as /windowed or /skipintro]
# Switches in a file "launch-options" beside this script are added at every start.
here=$(dirname "$(readlink -f "$0")")
game=${LR2_GAME_DIR:-}
if [ -d "${1:-}" ]; then
	game=$1
	shift
fi
if [ -r "$here/launch-options" ]; then
	set -f # a switch is no file name pattern
	set -- "$@" $(tr -d '\r' <"$here/launch-options")
	set +f
fi

say() {
	echo "$1" >&2
	if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
		if command -v kdialog >/dev/null; then
			kdialog --title "LEGO Racers 2" --error "$1"
		elif command -v zenity >/dev/null; then
			zenity --error --title "LEGO Racers 2" --text "$1"
		fi
	fi
}

if [ -n "$game" ] && [ -z "$(find -L "$game" -maxdepth 1 -iname gamedata.gtc 2>/dev/null)" ]; then
	say "No game files in $game (GAMEDATA.GTC is missing). Start lr2.sh without a folder to look for them."
	exit 1
fi

log=$here/lr2.log
if ! touch "$log" 2>/dev/null; then
	log=${XDG_CACHE_HOME:-$HOME/.cache}/lr2.log
	mkdir -p "$(dirname "$log")"
fi
{
	date
	cat "$here/VERSION"
	(. /etc/os-release && echo "system: $PRETTY_NAME, $(uname -r), session ${XDG_SESSION_TYPE:-?}/${XDG_CURRENT_DESKTOP:-?}")
	echo "arguments: $*"
} >"$log" 2>/dev/null

export LR2_INSTALL="$here" # the launcher's "Add to Steam" names this script
cd "${game:-$here}" || exit 1 # without a folder the program finds "game" here, or the one set up before, or asks
LR2_GFX_LOG="$log" "$here/LEGORacers2" "$@" >>"$log" 2>&1
code=$?
echo "exit $code" >>"$log"
case $code in
0 | 129 | 130 | 137 | 143) ;; # the high ones: stopped from outside
*) say "LEGO Racers 2 ended with an error ($code). Details are in $log." ;;
esac
exit $code
