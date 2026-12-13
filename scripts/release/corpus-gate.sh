#!/usr/bin/env bash
# The corpus import gate with a scratch folder of its own (round 190yh). scripts/audit/corpus-gate.sh (round 190wi) and its
# corpus-pass.sh default SCRATCH to one shared folder (/home/kauan/lynx-scratch190wi/corpus): two rounds running the gate
# at once wrote over each other's profile and files there and both got false FAILs (round 190yb: 3 false FAILs; alone:
# PASS). This wrapper gives every run its own SCRATCH and refuses a SCRATCH another live gate is using.
#
#   scripts/release/corpus-gate.sh [corpus-gate.sh arguments: --list FILE --app LYNX --out DIR ...]
#
# SCRATCH: as given, else <scratch root>/<the --out folder's name>-<pid> under CORPUS_SCRATCH_ROOT (default
#          $HOME/lynx-scratch-corpus). The default one is removed when the gate ends; one you give is kept.
# CORPUS_GATE: the gate script (default scripts/audit/corpus-gate.sh of this checkout, else round 190wy's worktree copy).
set -u
here="$(cd "$(dirname "$0")" && pwd)"; repo="$(cd "$here/../.." && pwd)"
gate="${CORPUS_GATE:-$repo/scripts/audit/corpus-gate.sh}"
[ -x "$gate" ] || gate=/home/kauan/projetos/lynx-wt/auditw6_190wy/scripts/audit/corpus-gate.sh
[ -x "$gate" ] || { echo "corpus-gate: no gate script (set CORPUS_GATE)" >&2; exit 2; }
out=""; prev=""
for a in "$@"; do [ "$prev" = "--out" ] && out="$a"; prev="$a"; done
shared=/home/kauan/lynx-scratch190wi/corpus
own=0
if [ -z "${SCRATCH:-}" ]; then
    root="${CORPUS_SCRATCH_ROOT:-$HOME/lynx-scratch-corpus}"
    SCRATCH="$root/$(basename "${out:-run}")-$$"; own=1
fi
case "$(realpath -m "$SCRATCH")" in
    "$(realpath -m "$shared")"|"$(realpath -m "$shared")"/*) echo "corpus-gate: SCRATCH is the shared default ($shared); give a folder of your own" >&2; exit 2 ;;
esac
mkdir -p "$SCRATCH"
lock="$SCRATCH/.corpus-gate.pid"
if [ -f "$lock" ] && kill -0 "$(cat "$lock" 2>/dev/null)" 2>/dev/null; then
    echo "corpus-gate: $SCRATCH is in use by the gate of process $(cat "$lock")" >&2; exit 2
fi
echo $$ > "$lock"
cleanup() { rm -f -- "$lock"; [ $own = 1 ] && rm -rf -- "$SCRATCH"; }
trap cleanup EXIT
echo "corpus-gate: scratch $SCRATCH"
SCRATCH="$SCRATCH" "$gate" "$@"
