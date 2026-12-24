#!/bin/sh
# lr2.sh runs this: one start of the version in this folder. LR2_INSTALL is the folder of lr2.sh, where the log goes.
here=$(dirname "$(readlink -f "$0")")
install=${LR2_INSTALL:-$here}
game=${LR2_GAME_DIR:-}
if [ -d "${1:-}" ]; then
	game=$1
	shift
fi
if [ -n "$game" ] && [ -z "$(find -L "$game" -maxdepth 1 -iname gamedata.gtc 2>/dev/null)" ]; then
	exit 78 # lr2.sh says so
fi

# An update brings add-to-steam.sh, which a person looks for beside lr2.sh. (That one runs the version in use's.)
[ "$here" != "$install" ] && [ ! -e "$install/add-to-steam.sh" ] && cp -p "$here/add-to-steam.sh" "$install/" 2>/dev/null

log=$install/lr2.log
if ! touch "$log" 2>/dev/null; then
	log=${XDG_CACHE_HOME:-$HOME/.cache}/lr2.log
	mkdir -p "$(dirname "$log")"
fi
{
	date
	cat "$here/VERSION"
	(. /etc/os-release && echo "system: $PRETTY_NAME, $(uname -r), session ${XDG_SESSION_TYPE:-?}/${XDG_CURRENT_DESKTOP:-?}")
	echo "arguments: $*"
	[ -f "$install/updates/update.log" ] && sed 's/^/update: /' "$install/updates/update.log"
	[ -f "$install/updates/state" ] && echo "versions: $(cat "$install/updates/state")"
} >"$log" 2>/dev/null

cd "${game:-$install}" || exit 1 # without a folder the program finds "game" here, or the one set up before, or asks
LR2_GFX_LOG="$log" "$here/LEGORacers2" "$@" >>"$log" 2>&1
code=$?
echo "exit $code" >>"$log"
exit $code
