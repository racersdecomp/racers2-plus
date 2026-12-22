#!/bin/bash
# Instruction diff for one function from the LAST build, without rebuilding (~3 s):
#   tools/diff.sh 0xADDR [more addresses]
# Same as `tools/cmp.sh 0xADDR` minus the compile/link. Uses LR2_BUILD (default: build) like cmp.sh.
# Run tools/cmp.sh first if the build directory does not exist or is stale.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
bdir="$root/${LR2_BUILD:-build}"
[ -f "$bdir/reccmp-build.yml" ] && [ -f "$bdir/LEGORacers2.exe" ] || { echo "diff.sh: no build in $bdir; run tools/cmp.sh first"; exit 1; }
[ -n "$1" ] || { echo "usage: tools/diff.sh 0xADDR [0xADDR ...]"; exit 2; }
cd "$bdir" || exit 1
for a in "$@"; do
  # reccmp prints a screenful of parse warnings first; show from the function header on (DIFF_ALL=1: all)
  out="$(reccmp-reccmp --target LEGORACERS2 --verbose "$a" 2>&1 | sed 's/\x1b\[[0-9;]*m//g')"
  if [ -n "$DIFF_ALL" ]; then echo "$out"; else echo "$out" | awk '/^---$|^0x[0-9a-f]+: /{p=1} p'; fi
done
