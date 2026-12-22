#!/bin/bash
# Unattended last-mile pass on a shipped commit (started by tools/shipwatch.py when notes/landq/config.json has
# "lastmile": true; can also be run by hand):   tools/lastmile_auto.sh <sha> [--band N]
# Uses its own worktree ../lr2-wt/lmauto (created on first use), checked out at <sha> on branch w/lmauto:
# cmp.sh, `lastmile.py run --band N` (default 90), then `lastmile.py apply --commit --submit w/lmauto-<sha7>`
# (apply keeps only WINs: 100% + equiv OK + nothing dropping; with no WIN nothing is committed or submitted).
# One instance at a time (lock dir in the worktree's build/). Log: notes/landq/log-lastmile-<sha7>.txt.
sha="$1"; band=90
[ "$2" = "--band" ] && band="$3"
[ -n "$sha" ] || { echo "usage: tools/lastmile_auto.sh <sha> [--band N]"; exit 1; }
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
shared="$(cd "$(git -C "$root" rev-parse --path-format=absolute --git-common-dir)/.." && pwd)"
dir="$(dirname "$shared")/lr2-wt/lmauto"
export LR2_SHARED="$shared"
s7="${sha:0:7}"
log="$shared/notes/landq/log-lastmile-$s7.txt"
exec >>"$log" 2>&1
echo "== lastmile_auto $s7 band $band $(date)"
if [ ! -d "$dir" ]; then
  (cd "$root" && bash tools/worktree.sh lmauto "$sha") || { echo "worktree failed"; exit 1; }
fi
cd "$dir" || exit 1
mkdir -p build
mkdir build/lastmile_auto.lock 2>/dev/null || { echo "already running"; exit 0; }
trap 'rmdir "$dir/build/lastmile_auto.lock"' EXIT
git checkout -q -B w/lmauto "$sha" || exit 1
source tools/env.sh
timeout 3000 tools/cmp.sh >build/lastmile_auto_cmp.txt 2>&1 || { echo "cmp failed"; exit 1; }
timeout 5400 python tools/lastmile.py run --band "$band" || echo "run exit $?"
if python tools/lastmile.py status | grep -q WIN; then
  timeout 5400 python tools/lastmile.py apply --commit --submit "w/lmauto-$s7" || echo "apply exit $?"
else
  echo "no WIN"
fi
echo "== done $(date)"
