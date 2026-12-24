#!/bin/sh
# Starts LEGO Racers 2 with the player's own game files, which the program asks for the first time. README.txt says more.
#   lr2.sh [GAME FOLDER] [the game's switches, such as /windowed or /skipintro]
#
# Before that, update.sh looks for a new version. This script, which Steam's shortcut names, is never replaced by an update: it picks
# the version, goes back to the one before when a new one does not run, and leaves everything else to that version's own
# update.sh and play.sh. LINUX.md "Updates" has the whole of it.
here=$(dirname "$(readlink -f "$0")")
updates=$here/updates
state=$updates/state

# The version that lies in a folder; nothing if it is not whole.
version() {
	v=
	[ -x "$1/LEGORacers2" ] && [ -f "$1/play.sh" ] && read -r v _ 2>/dev/null <"$1/BUILD"
	case $v in *[!0-9a-f]* | '') return 1 ;; esac
	echo "$v"
}
# Where a version is: one that came as an update, or the one that was put here by hand.
folder() {
	if [ "$1" = "$base" ]; then
		echo "$here"
	elif [ "$1" != - ] && [ "$(version "$updates/$1")" = "$1" ]; then
		echo "$updates/$1"
	else
		return 1
	fi
}
# One line, replaced as a whole: the version put here by hand, the one to play, the last good one before it, how often the one to
# play was started without a sign that it runs ("ok": it does), and one that did not run.
save() {
	[ -d "$updates" ] && echo "$base $current $previous $tries $bad" >"$state.new" 2>/dev/null && mv -f "$state.new" "$state"
}
go_back() {
	echo "version $current does not run: back to $previous" >&2
	bad=$current
	folder "$previous" >/dev/null || previous=$base
	current=$previous
	previous=$base
	tries=ok
	save
}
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

base=$(version "$here") || base=-
current=$base previous=$base tries=ok bad=-
if [ -r "$state" ]; then
	read -r b c p t x <"$state"
	if [ "$b" = "$base" ] && folder "$c" >/dev/null; then # else a newer package was put here by hand, or files are missing
		current=$c previous=$p tries=$t bad=$x
	fi
fi
[ -e "$updates/started" ] && tries=ok
case $tries in ok | 0 | 1) ;; *) go_back ;; esac # it was started twice, and stopped from outside before it had come up

export LR2_INSTALL="$here"
dir=$(folder "$current") || dir=$here
if [ -f "$dir/update.sh" ] && [ ! -e "$updates/off" ] && mkdir -p "$updates" 2>/dev/null && command -v timeout >/dev/null; then
	# Whatever happens in there, the game starts: at the latest after this time.
	(
		flock -n 9 || exit # another one is at it
		rm -f "$updates/next"
		timeout -k 5 150 sh "$dir/update.sh" "$current" "$bad"
	) 9>"$updates/lock" >"$updates/update.log" 2>&1
	next=
	[ -f "$updates/next" ] && read -r next <"$updates/next"
	rm -f "$updates/next"
	if [ -n "$next" ] && [ "$next" != "$current" ] && folder "$next" >/dev/null; then
		[ "$tries" = ok ] && previous=$current
		current=$next tries=0
		rm -f "$updates/started" # that was the other one's
		[ "$current" = "$base" ] && tries=ok
		if save; then
			for old in "$updates"/*/; do # only this one and the one before are kept
				old=$(basename "$old")
				case $old in "$current" | "$previous") ;; *) rm -rf "${updates:?}/$old" ;; esac
			done
		fi
		dir=$(folder "$current")
	fi
fi

# One start; sets $code.
play() {
	rm -f "$updates/started"
	LR2_STARTED=$updates/started
	export LR2_STARTED
	[ "$tries" = ok ] || { tries=$((tries + 1)) && save; } # before it: it may take the whole machine with it
	sh "$dir/play.sh" "$@"
	code=$?
	if [ "$tries" != ok ]; then
		if [ -e "$updates/started" ]; then
			tries=ok
		elif [ $code -eq 0 ] || [ $code -eq 78 ]; then
			tries=0 # left at once, or no game files: that says nothing
		fi
		save
	fi
}

play "$@"
case $code in
0 | 78 | 129 | 130 | 137 | 143) ;; # 78 is play.sh's own, the high ones: stopped from outside
*)
	if [ "$tries" != ok ]; then
		new=$current
		go_back
		dir=$(folder "$current") || dir=$here
		play "$@"
		if [ $code -ne 0 ] && [ ! -e "$updates/started" ]; then # neither runs: not the new version's fault
			previous=$current current=$new tries=0 bad=-
			save
		fi
	fi
	;;
esac
case $code in
0 | 129 | 130 | 137 | 143) ;;
78) say "No game files in the folder that lr2.sh was given (GAMEDATA.GTC is missing). Start it without a folder to look for them." ;;
*) say "LEGO Racers 2 ended with an error ($code). Details are in lr2.log, beside lr2.sh or in ${XDG_CACHE_HOME:-$HOME/.cache}." ;;
esac
exit $code
