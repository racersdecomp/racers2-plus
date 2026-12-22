#!/bin/bash
# The coordinator's verify step as one command; see tools/ship.py. ship.py serialises itself through slot pool "verify".
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
export LR2_CPU_CLASS=verify   # its clean build draws from the CPU budget as the top class
exec python "$root/tools/ship.py" "$@"
