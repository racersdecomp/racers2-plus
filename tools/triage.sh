#!/bin/bash
# tools/triage.sh 0xADDR [...] | --json 0xADDR | --similar-fixes 0xADDR [-k 5] | --all   (see tools/triage.py)
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
if [ "$1" = "--all" ] && [ -z "$LR2_NOSLOT" ] && [ -f "$root/tools/slots.sh" ]; then
  exec "$root/tools/slots.sh" run - 1 --cpu 2 --class build --quiet -- python "$root/tools/triage.py" "$@"
fi
exec python "$root/tools/triage.py" "$@"
