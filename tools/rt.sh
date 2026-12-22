#!/bin/bash
# Runtime check of our functions inside the original game (lr2hook harness). See tools/rt.py and
#. Subcommands: build | run | bisect | unit <unit.cpp> | status.
# Exit codes: 0 pass, 1 fail, 2 harness error.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh" > /dev/null || exit 2
exec timeout 7200 python "$root/tools/rt.py" "$@"
