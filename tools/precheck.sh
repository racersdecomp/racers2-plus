#!/bin/bash
# Pre-report gate: run from a worktree root before reporting / merging.
#   tools/precheck.sh [--base REF] [--notes FILE] [--no-build] [--static] [--all-low]
# See tools/precheck.py for the checks (incl. "spec": tools/speclint.py when docs/spec/ changed). Exit status 1 if any check FAILs.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
cd "$root" || exit 1
exec python "$root/tools/precheck.py" "$@"
