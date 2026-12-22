#!/bin/sh
# Starts LEGO Racers 2 with the player's own game files. README.txt beside this file says how.
#   lr2.sh [GAME FOLDER] [the game's switches, such as /windowed or /skipintro]
here=$(dirname "$(readlink -f "$0")")
game=${LR2_GAME_DIR:-$here/game}
if [ -d "${1:-}" ]; then
	game=$1
	shift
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

if [ -z "$(find -L "$game" -maxdepth 1 -iname gamedata.gtc 2>/dev/null)" ]; then
	say "No game files in $game (GAMEDATA.GTC is missing). Copy your installed LEGO Racers 2 folder there; see README.txt."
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

cd "$game" || exit 1
LR2_GFX_LOG="$log" "$here/LEGORacers2" "$@" >>"$log" 2>&1
code=$?
echo "exit $code" >>"$log"
if [ $code -ne 0 ]; then
	say "LEGO Racers 2 ended with an error ($code). Details are in $log."
fi
exit $code
