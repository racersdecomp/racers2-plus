#!/bin/bash
# Merge queue; see tools/mergequeue.py (submit | status | run | retry | cancel).
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
exec python "$root/tools/mergequeue.py" "$@"
