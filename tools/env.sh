# Source this from Git Bash to put the VC6 toolchain and the project venv on PATH.
# usage: source tools/env.sh
# Works from the main checkout or from any git worktree of it: the toolchain, venv, original exe,
# Ghidra exports and notes are local-only and live in the main checkout, exported as LR2_SHARED.
# LR2_MSVC selects the toolchain directory under tools/ (default: msvc600-sp5 if present, else msvc600).
_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
_common="$(git -C "$_root" rev-parse --path-format=absolute --git-common-dir 2>/dev/null)"
# (this tree first: git answers with the real path when the tree is reached through a subst drive, tools/build.py)
if [ -d "$_root/tools/msvc600" ]; then
  LR2_SHARED="$_root"
elif [ -n "$_common" ] && [ -d "$_common/../tools/msvc600" ]; then
  LR2_SHARED="$(cd "$_common/.." && pwd)"
else
  LR2_SHARED="$_root"
fi
export LR2_SHARED
# tools/pysite/sitecustomize.py hooks reccmp: pairs function-local statics, atexit thunks and init guards
# (tools/staticpairs.py, rule D8). Always this tree's copy; LR2_NOSTATICPAIRS=1 turns the pairing off.
_pysite="$(cygpath -w "$_root/tools/pysite")"
case ";$PYTHONPATH;" in *";$_pysite;"*) ;; *) export PYTHONPATH="$_pysite${PYTHONPATH:+;$PYTHONPATH}";; esac
unset _pysite
_wshared="$(cygpath -w "$LR2_SHARED")"
_vc="${LR2_MSVC:-msvc600-sp5}"
[ -d "$LR2_SHARED/tools/$_vc" ] || _vc=msvc600
export PATH="$LR2_SHARED/.venv/Scripts:$LR2_SHARED/tools/$_vc/VC98/Bin:$LR2_SHARED/tools/$_vc/VC/Common/MSDev98/Bin:$PATH"
export INCLUDE="$(cygpath -w "$LR2_SHARED/tools/$_vc/VC98/Include")"
export LIB="$(cygpath -w "$LR2_SHARED/tools/$_vc/VC98/Lib")"
unset _root _common _wshared _vc
export PYTHONIOENCODING=utf-8 PYTHONUTF8=1
# Machine-local overrides (never committed), e.g. LR2_GAME_EXE when the installed original has another name.
[ -f "$LR2_SHARED/tools/env.local.sh" ] && . "$LR2_SHARED/tools/env.local.sh"

# Guard: `python -` (script on stdin / heredoc) hangs under Git Bash here and has filled the disk twice.
python() {
    local a
    for a in "$@"; do
        if [ "$a" = "-" ]; then
            echo "tools/env.sh: 'python -' is banned (hangs and floods the disk). Write a script FILE and run that." >&2
            return 2
        fi
    done
    command python "$@"
}
