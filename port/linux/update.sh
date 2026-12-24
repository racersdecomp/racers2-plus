#!/bin/sh
# lr2.sh runs this before the game: update.sh THIS-VERSION BAD-VERSION. Is there another version on the site? Then it is fetched, checked
# and unpacked to updates/VERSION, and updates/next names it; lr2.sh does the rest. When anything fails, nothing has changed.
# LINUX.md "Updates".
site=https://goldenbrick.racing/linux
here=$(dirname "$(readlink -f "$0")")
updates=${LR2_INSTALL:?}/updates
window=
umask 022

# Only https, only that address (no forwarding), nothing from ~/.curlrc. Steam's own libraries are not for the system's curl.
# Ends the shell it is in: call it as $(fetch ...) or "fetch ... &", and what is killed then is curl itself.
fetch() {
	exec env -u LD_LIBRARY_PATH -u LD_PRELOAD curl -q --proto '=https' --tlsv1.2 -fsS -A lr2-plus-linux --connect-timeout 3 "$@"
}
stop() {
	[ -n "$1" ] && echo "$1"
	if [ -n "$window" ]; then
		kill "$window" 2>/dev/null
		i=0
		while kill -0 "$window" 2>/dev/null && [ $i -lt 20 ]; do
			sleep 0.1
			i=$((i + 1))
		done
		kill -9 "$window" 2>/dev/null
	fi
	rm -rf "$updates/new" "$updates/skip"
	exit 0
}
hex() { # a number of $2 digits
	case $1 in *[!0-9a-f]*) return 1 ;; esac
	[ ${#1} -eq "$2" ]
}

rm -rf "$updates/new" "$updates/skip"
command -v curl >/dev/null || stop "no curl on this system: no updates"
list=$(fetch --max-time 5 --max-filesize 4096 "$site/latest.txt") || stop "no answer from the site ($?)"
version= size= sha= time= format=
while read -r key value _; do
	case $key in
	lr2-plus-linux) format=$value ;;
	version) version=$value ;;
	time) time=$value ;;
	size) size=$value ;;
	sha256) sha=$value ;;
	esac
done <<EOF
$list
EOF
[ "$format" = 1 ] && hex "$version" 16 && hex "$sha" 64 || stop "the site's list is not one for this program"
case $size$time in *[!0-9]*) stop "the site's list is damaged" ;; esac
[ ${#time} -gt 0 ] && [ ${#size} -ge 5 ] && [ ${#size} -le 8 ] || stop "the site's list is damaged"

[ "$version" = "$1" ] && stop "this is the newest version"
[ "$version" = "$2" ] && stop "$version did not run here before: waiting for another"
read -r _ mine kind _ <"$here/BUILD"
if [ "$kind" = own ] && [ "$mine" -gt "$time" ]; then
	stop "this version was made by hand and is newer than the site's"
fi
take() {
	echo "$version" >"$updates/next.new" && mv -f "$updates/next.new" "$updates/next"
	stop "version $version is next"
}
for old in "$LR2_INSTALL" "$updates/$version"; do # the one before, when the site has gone back
	v=
	[ -f "$old/BUILD" ] && read -r v _ <"$old/BUILD"
	[ "$v" = "$version" ] && [ -x "$old/LEGORacers2" ] && take
done

# It took too long a short while ago: do not make the player wait at every start.
late=$updates/late
if [ -f "$late" ] && read -r v <"$late" && [ "$v" = "$version" ] && [ -n "$(find "$late" -mmin -120)" ]; then
	stop "version $version took too long to load less than two hours ago"
fi

# The download goes on where an earlier one stopped, if the site can do that; else it begins again.
file=$updates/$version.tar.gz
for old in "$updates"/*.tar.gz; do
	[ "$old" = "$file" ] || rm -f "$old"
done
have() {
	n=$(wc -c 2>/dev/null <"$file")
	echo $((${n:-0}))
}
[ "$(have)" -le "$size" ] || rm -f "$file"
LR2_UPDATE_FILE=$file LR2_UPDATE_SIZE=$size LR2_UPDATE_SKIP=$updates/skip "$here/LEGORacers2" /updating >/dev/null 2>&1 &
window=$!
trap 'kill $window $load 2>/dev/null; exit 1' TERM INT HUP

download() {
	fetch --max-time 90 --speed-limit 2000 --speed-time 15 --max-filesize "$size" -C - -o "$file" "$site/lr2-plus-linux.$version.tar.gz" &
	load=$!
	while kill -0 $load 2>/dev/null; do
		if [ -e "$updates/skip" ]; then
			kill $load
			wait $load
			stop "the player did not want to wait"
		fi
		sleep 0.1
	done
	wait $load
}
if [ "$(have)" -lt "$size" ]; then
	download
	result=$?
	if [ $result -eq 33 ] || [ $result -eq 36 ]; then # it cannot go on in the middle
		rm -f "$file"
		download
		result=$?
	fi
	[ $result -eq 23 ] && rm -f "$file" # the disk is full: leave no more behind
	[ $result -eq 28 ] && echo "$version" >"$late"
	[ $result -eq 0 ] || stop "the download failed ($result)"
fi
found=$(sha256sum <"$file")
if [ "${found%% *}" != "$sha" ]; then
	rm -f "$file"
	stop "the download is damaged"
fi

mkdir "$updates/new" && tar -xzf "$file" -C "$updates/new" || {
	rm -f "$file"
	stop "it cannot be unpacked"
}
new=$updates/new/lr2-plus-linux
v=
read -r v _ <"$new/BUILD"
[ "$v" = "$version" ] && [ -x "$new/LEGORacers2" ] && [ -f "$new/play.sh" ] && [ -f "$new/update.sh" ] || {
	rm -f "$file"
	stop "the package is not what the list says"
}
sync -f "$new/LEGORacers2" # on the disk before anything names it
rm -rf "${updates:?}/$version"
mv "$new" "$updates/$version" || stop "it cannot be put in its place"
rm -f "$file" "$late"
take
