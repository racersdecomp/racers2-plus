#!/bin/bash
# Permuter for the match-% tail.
#   tools/perm.sh list [--equiv] [--top N] [--min 0.9] [--max-size N]
#   tools/perm.sh run 0xADDR [--budget N | --time S] [--jobs N] [--fp] [--unsafe] [--fresh]
#   tools/perm.sh batch FILE | --top N [--equiv] [run flags]
#   tools/perm.sh status | verify 0xADDR | apply 0xADDR | calibrate --sample N | selftest
# Needs a full build first (tools/cmp.sh): it scores against build/ (exe, pdb, map, objs).
# run/batch take --jobs units of the machine-wide slot pool "perm" when tools/slots.sh exists
# (pool size LR2_PERM_SLOTS, default cores-2); otherwise they just use --jobs processes.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$root/tools/env.sh"
py=(python "$root/tools/permuter/main.py")
cmd="$1"
case "$cmd" in
  run|batch)
    jobs=6  # permuter is background filler: default 6 jobs, at most one batch at a time
    args=("$@")
    for ((i = 0; i < ${#args[@]}; i++)); do
      [ "${args[$i]}" = "--jobs" ] && jobs="${args[$((i + 1))]}"
    done
    max="${LR2_PERM_SLOTS:-6}"
    [ "$jobs" -gt "$max" ] && jobs="$max"
    bmax=$(( ${LR2_CPU_BUDGET:-20} - 8 )); [ "$jobs" -gt "$bmax" ] && jobs="$bmax"   # permuter = background filler (tools/slots.py CPU budget)
    if [ -x "$root/tools/slots.sh" ] || [ -f "$root/tools/slots.sh" ]; then
      exec bash "$root/tools/slots.sh" run perm "$max" --weight "$jobs" --cpu "$jobs" --class perm -- "${py[@]}" "$@" --jobs "$jobs"
    fi
    exec "${py[@]}" "$@" --jobs "$jobs" ;;
  ""|-h|--help) "${py[@]}" --help ;;
  *) exec "${py[@]}" "$@" ;;
esac
