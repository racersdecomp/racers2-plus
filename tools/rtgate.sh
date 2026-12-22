#!/bin/bash
# Runtime regression gate: hook build + scenario menu/race clean exits + visual menu against
# tools/rtgate_baseline.json. See tools/rtgate.py and notes/tooling.md "Runtime gate". Exit 0 pass, 1 fail, 2 no verdict.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh" > /dev/null || exit 2
exec python "$root/tools/rtgate.py" "$@"
