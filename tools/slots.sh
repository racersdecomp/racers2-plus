#!/bin/bash
# Machine-wide slot pool; see tools/slots.py (run | status | clean).
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
exec python "$root/tools/slots.py" "$@"
