#!/bin/sh
# Installs LEGO Racers 2 Plus on 64-bit Linux and the Steam Deck, or renews it:
#
#   curl -fsSL https://goldenbrick.racing/linux/install.sh | sh
#
# It fetches the program (about 5 MB, without the game's files), checks it, puts it into ~/lr2-plus-linux and into the applications menu. Where
# there is Steam, it goes into its library too (add-to-steam.sh). No root. LINUX.md "Install". Other ways:
#   ... | sh -s -- --no-steam         not into Steam
#   ... | LR2_DIR=/some/folder sh     somewhere else
site=https://goldenbrick.racing/linux

say() {
	printf '%s\n' "$@"
}
fail() {
	say "" "Not installed: $*" >&2
	exit 1
}
fetch() { # only https, only that address, nothing from ~/.curlrc
	env -u LD_LIBRARY_PATH -u LD_PRELOAD curl -q --proto '=https' --tlsv1.2 -fsS -A lr2-plus-linux --connect-timeout 10 "$@"
}

# All of it is in here, so that half of this script, from a broken connection, does nothing.
main() {
	steam=1
	for argument; do
		case $argument in
		--no-steam) steam= ;;
		*) fail "it does not know \"$argument\"" ;;
		esac
	done
	[ "$(uname -s) $(uname -m)" = "Linux x86_64" ] || fail "this is $(uname -s) $(uname -m), and the program is for 64-bit Linux on a PC (x86_64)."
	[ "$(id -u)" != 0 ] || fail "run it as yourself, not as root (without sudo)."
	for program in curl tar gzip sha256sum mktemp; do
		command -v $program >/dev/null || fail "\"$program\" is missing on this system."
	done
	dir=${LR2_DIR:-$HOME/lr2-plus-linux}
	case $dir in /*) ;; *) dir=$PWD/$dir ;; esac
	if [ -e "$dir" ] && [ ! -f "$dir/lr2.sh" ] && [ -n "$(ls -A "$dir" 2>/dev/null)" ]; then
		fail "$dir is there already and is something else."
	fi

	say "LEGO Racers 2 Plus: looking on goldenbrick.racing ..."
	list=$(fetch --max-time 30 --max-filesize 4096 "$site/latest.txt") || fail "no answer from goldenbrick.racing."
	version= size= sha= format=
	while read -r key value _; do
		case $key in
		lr2-plus-linux) format=$value ;;
		version) version=$value ;;
		size) size=$value ;;
		sha256) sha=$value ;;
		esac
	done <<EOF
$list
EOF
	case $version$sha in *[!0-9a-f]*) format= ;; esac
	case $size in *[!0-9]* | '') format= ;; esac
	[ "$format" = 1 ] && [ ${#version} -eq 16 ] && [ ${#sha} -eq 64 ] && [ ${#size} -le 8 ] || fail "the site's list is not one that this script knows."

	mkdir -p "$(dirname "$dir")" && new=$(mktemp -d "$dir.new.XXXXXX") || fail "nothing can be written beside $dir."
	trap 'rm -rf "$new"' EXIT
	trap 'exit 1' INT TERM HUP
	fetch --max-time 900 --speed-limit 500 --speed-time 60 --max-filesize "$size" -o "$new/package" "$site/lr2-plus-linux.$version.tar.gz" || fail "the download failed."
	found=$(sha256sum <"$new/package")
	[ "${found%% *}" = "$sha" ] || fail "the download is damaged. Try it again."
	tar -xzf "$new/package" -C "$new" && [ -x "$new/lr2-plus-linux/LEGORacers2" ] && [ -f "$new/lr2-plus-linux/lr2.sh" ] || fail "it cannot be unpacked (is the disk full?)."
	if [ -e "$dir/lr2.sh" ]; then
		# File by file over the old one: what else is in there (updates, the game's files, lr2.log) stays. lr2.sh comes last, with BUILD: by them
		# the start knows a whole version.
		(cd "$new/lr2-plus-linux" && find . -type f ! -name BUILD ! -name lr2.sh && echo ./lr2.sh && echo ./BUILD) >"$new/files"
		while read -r file; do
			mkdir -p "$dir/$(dirname "$file")" && mv -f "$new/lr2-plus-linux/$file" "$dir/$file" || fail "$dir/$file cannot be written. Run this again."
		done <"$new/files"
		say "Renewed: $dir (version $version)"
	else
		rmdir "$dir" 2>/dev/null
		mv "$new/lr2-plus-linux" "$dir" || fail "$dir cannot be made."
		say "Installed: $dir (version $version)"
	fi

	menu=${XDG_DATA_HOME:-$HOME/.local/share}/applications
	quoted=$(printf %s "$dir/lr2.sh" | sed 's/[\\"`$]/\\\\&/g; s/%/%%/g')
	mkdir -p "$menu" && printf '%s\n' "[Desktop Entry]" "Type=Application" "Name=LEGO Racers 2 Plus" "Exec=\"$quoted\"" "Icon=applications-games" "Terminal=false" \
		"Categories=Game;" "Actions=launcher;" "" "[Desktop Action launcher]" "Name=Settings and game files" "Exec=\"$quoted\" /setup" \
		>"$menu/lr2-plus.desktop" && say "It is in the applications menu, under Games."

	if [ -n "$steam" ] && [ -f "$dir/add-to-steam.sh" ]; then
		say "" "Steam:"
		sh "$dir/add-to-steam.sh" --later </dev/null
		case $? in
		0 | 2) ;; # done or waiting, or no Steam here: it has said so
		*) say "It could not be added to Steam. You can do that later: $dir/add-to-steam.sh" ;;
		esac
	fi
	say "" "You need your own copy of the game (PC, 2001). Put an image of its disc (.iso or .bin) into Downloads; the first start finds it." \
		"To start: \"LEGO Racers 2 Plus\" in the menu or in Steam, or $dir/lr2.sh"
}
main "$@"
