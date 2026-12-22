#!/bin/bash
# Create a private worktree and branch for one piece of work, ready for a fast first build.
#   tools/worktree.sh <tag> [base-branch]
# Creates branch w/<tag> from <base-branch> (default: integration if it exists, else main) in
# ../lr2-wt/<tag>, next to the main checkout, and prints the path. Then pre-warms the build directory: configures it
# and restores every object that is in the machine-wide object cache (tools/pbuild.py), so the first tools/cmp.sh only
# links and compares (about 20 s with a warm cache; LR2_NOPREWARM=1 skips this). Remove with:
#   git worktree remove ../lr2-wt/<tag> && git branch -D w/<tag>
set -e
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
shared="$(cd "$(git -C "$root" rev-parse --path-format=absolute --git-common-dir)/.." && pwd)"
tag="$1"; [ -n "$tag" ] || { echo "usage: tools/worktree.sh <tag> [base-branch]"; exit 1; }
base="$2"
if [ -z "$base" ]; then
  if git -C "$shared" show-ref --verify --quiet refs/heads/integration; then base=integration; else base=main; fi
fi
dir="$(dirname "$shared")/lr2-wt/$tag"
mkdir -p "$(dirname "$dir")"
if [ -z "$LR2_SHARED" ] || ! command -v cl >/dev/null 2>&1; then
  echo "################################################################################"
  echo "# WARNING: tools/env.sh was not sourced in this shell (no VC6 cl / LR2_SHARED)."
  echo "# worktree.sh sources it for its own pre-warm, but in YOUR shell run the two"
  echo "# setup lines printed at the end before any build."
  echo "################################################################################"
fi
git -C "$shared" worktree add -q -b "w/$tag" "$dir" "$base"
echo "$dir"
if [ -z "$LR2_NOPREWARM" ]; then
  if grep -q LR2_PREWARM "$dir/tools/cmp.sh" 2>/dev/null; then
    t0=$(date +%s)
    ( cd "$dir" && export LR2_SHARED="$shared" LR2_PREWARM=1 && bash tools/cmp.sh ) || echo "worktree.sh: pre-warm failed (harmless; the first tools/cmp.sh does the work)"
    echo "worktree.sh: pre-warm took $(( $(date +%s) - t0 )) s"
  else
    echo "worktree.sh: base '$base' has no object cache support yet (tools/cmp.sh lacks LR2_PREWARM): no pre-warm"
  fi
fi
echo
echo "Next, in your shell (Git Bash):"
echo "  export LR2_SHARED=$shared"
echo "  cd $dir && source tools/env.sh"
