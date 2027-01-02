#!/usr/bin/env bash
# What the owner's machines run after each push to main, as builds of the Forge project (CONTRIBUTING.md "Builds on
# our own machines"). Nothing runs on GitHub's machines. No game files are needed, except by `gate`.
#   ci.sh         Linux: the Linux package, the platform layer's test, the room service's test
#                 Windows: the three Windows programs (x87, SSE2, x64) and the platform layer's test
#   ci.sh gate    tools/port.py gate, against the original: needs your copy of the game in $LR2_GAME_EXE or
#                 $FORGE_INPUT_GAME_EXE, and on Linux Wine as PORTING.md "Linux" sets it up
# The toolchain (pinned, SHA-256 checked) goes to $FORGE_CACHE, so only the first build downloads it.
set -euo pipefail
cd "$(dirname "$0")/.."

py=python3
[[ $OSTYPE == msys* || $OSTYPE == cygwin* ]] && py=python
if [ -n "${FORGE_CACHE:-}" ] && [ -z "${LR2_TOOLCHAIN:-}" ]; then
  export LR2_TOOLCHAIN="$FORGE_CACHE/racers2-plus-toolchain"
  mkdir -p "$LR2_TOOLCHAIN"
fi
step() { printf '\n== %s\n' "$*"; }

if [ "${1:-}" = gate ]; then
  game=${LR2_GAME_EXE:-${FORGE_INPUT_GAME_EXE:-}}
  [ -f "$game" ] || { echo "ci.sh gate: no copy of the game (LR2_GAME_EXE or the build's input:game-exe)"; exit 2; }
  export LR2_GAME_EXE=$game
  $py -I tools/fetch_portable_toolchain.py
  if [ "$py" = python3 ]; then
    command -v wine >/dev/null || { echo "ci.sh gate: no wine (PORTING.md \"Linux\")"; exit 2; }
    [ -n "${WINEPREFIX:-}" ] || { echo "ci.sh gate: set WINEPREFIX to the harness's prefix (PORTING.md \"Linux\")"; exit 2; }
    export WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
    [ -n "${DISPLAY:-}" ] || exec xvfb-run -a -s "-screen 0 1280x1024x24 -nolisten tcp" $py tools/port.py gate
  fi
  exec $py tools/port.py gate
fi

if [ "$py" = python ]; then
  step "toolchain"
  $py -I tools/fetch_portable_toolchain.py --online
  step "Windows programs: SSE2, x87, x64"
  $py tools/port.py build
  $py tools/port.py --x87 build
  $py tools/port.py --x64 build
  step "platform layer's test"
  # In a folder of its own under the system's temporary one: the test writes beside itself, and in a Forge session's
  # folder (C:\ProgramData\forge-USER\...) three of its checks of a save held open by another program failed (2027-01-02, not explained).
  exe=$PWD/build-port-x87/lr2platformtest.exe
  dir=$(mktemp -d)
  (cd "$dir" && "$exe") || { rm -rf "$dir"; exit 1; }
  rm -rf "$dir"
  exit
fi

step "toolchain"
$py -I tools/fetch_portable_toolchain.py --linux --online --rooms
step "Linux package"
$py tools/linux.py package
step "platform layer's test"
if [ -n "${DISPLAY:-}" ]; then $py tools/linux.py test; else xvfb-run -a $py tools/linux.py test; fi
step "room service's test"
$py tools/rooms.py test
