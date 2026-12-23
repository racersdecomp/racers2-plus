#!/bin/sh
# Opens the launcher: the game's files, the settings, online play. lr2.sh shows it by itself the first time only.
exec "$(dirname "$(readlink -f "$0")")/lr2.sh" /setup "$@"
