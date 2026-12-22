#!/bin/bash
# Ship sidecar + auto-retry for the merge queue; see tools/shipwatch.py (run | status).
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
exec python "$root/tools/shipwatch.py" "$@"
