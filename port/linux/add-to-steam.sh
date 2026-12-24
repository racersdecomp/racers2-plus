#!/bin/sh
# Puts the game into Steam's library: name, icon and pictures (made here, from your own game files). Needs no display: for SSH too.
#   add-to-steam.sh             adds it, or brings what is there up to date. Steam must not be running
#   add-to-steam.sh --later     the same as soon as Steam closes, in the background; the report: add-to-steam.log beside lr2.sh
#   add-to-steam.sh --wait      the same, but waits here
#   add-to-steam.sh --dry-run   only says what it would do
#   add-to-steam.sh --remove    takes it out again (also with --dry-run, --wait or --later)
#   add-to-steam.sh --pictures FOLDER   only writes the pictures there, to look at
# It ends with 0: done, or nothing to do; 1: failed; 2: no Steam here; 3: Steam is running, nothing was changed; 4: wrong use, or it cannot wait.
# Your other shortcuts stay as they are, the old list is kept beside the new one, and Steam is never stopped. LINUX.md "Steam's library".
here=$(dirname "$(readlink -f "$0")")
what= when= pictures=
while [ $# -gt 0 ]; do
	case $1 in
	--dry-run) what=$what,dry ;;
	--remove) what=$what,remove ;;
	--wait | --later) when=${1#--} ;;
	--pictures) [ -n "${2:-}" ] && pictures=$2 && shift || when=wrong ;;
	*) when=wrong ;;
	esac
	shift
done
if [ "$when" = wrong ]; then
	sed -n '2,/^here=/s/^# \{0,1\}//p' "$0"
	exit 4
fi

export LR2_INSTALL="$here"
cd "$here" || exit 1

if [ -n "$pictures" ]; then
	case $pictures in /*) ;; *) pictures=${OLDPWD:-.}/$pictures ;; esac
	LR2_STEAM_IMAGES=$pictures exec "$here/LEGORacers2" /steamshortcut
fi
case $when:$what in
later:*dry*) exec "$here/LEGORacers2" "/steamshortcut$what" ;;
later:*) ;;
wait:*) exec "$here/LEGORacers2" "/steamshortcut$what,wait" ;;
*) exec "$here/LEGORacers2" "/steamshortcut$what" ;;
esac

# In the background, and not as a child of this: what Steam has started ends with it, and what SSH has started may.
log=$here/add-to-steam.log
unit=lr2-add-to-steam
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
clean() { # Steam's own libraries are not for the system's programs
	env -u LD_LIBRARY_PATH -u LD_PRELOAD "$@"
}
if command -v systemd-run >/dev/null && clean systemctl --user show-environment >/dev/null 2>&1; then
	clean systemctl --user stop $unit.service 2>/dev/null # an earlier one that still waits
	echo "$(date): waiting for Steam to close" >"$log" || exit 4
	set -- --setenv=LR2_INSTALL="$here" --setenv=LR2_STEAM_RUN="$here/LEGORacers2" --setenv=LR2_STEAM_LOG="$log"
	for name in HOME LR2_GAME_DIR LR2_USER_DIR XDG_DATA_HOME; do
		eval "value=\${$name:-}"
		[ -n "$value" ] && set -- "$@" --setenv="$name=$value"
	done
	# Paths go in by the environment: systemd would replace a "${...}" in an argument.
	clean systemd-run --user --quiet --collect --unit=$unit "$@" \
		sh -c 'exec "$LR2_STEAM_RUN" "/steamshortcut$0,wait" >>"$LR2_STEAM_LOG" 2>&1' "$what" || exit 4
	i=0
	while [ "$(wc -l <"$log")" -lt 2 ]; do # until it says something: the pictures come first
		sleep 0.1
		i=$((i + 1))
		if [ $i -gt 200 ]; then
			echo "What was to wait did not start: journalctl --user -u $unit"
			exit 4
		fi
	done
else
	echo "There is no systemd for users here, so nothing can wait in the background. Close Steam and run this without --later, or use --wait."
	exit 4
fi
sed 1d "$log"
echo "The report goes on in $log"
