#!/usr/bin/env bash
# The per-release regression gate for every window (round 190xq; MASTER-0.1.35 §0 output, NOTES-SWEEP A1).
#
#   scripts/window-gate.sh <LYNX head> <LYNX baseline> <out folder>
#
# Runs `LYNX --windowgate190xq` (src/WindowGate190xq.inc: every built-in effect / instrument window and every menu's "..."
# window, opened twice, measured and pictured) for the head build and its baseline (the last release, or the rollup's
# merge base), at each interface scale in SCALES (default "100 150", LYNX_UI_SCALE), RUNS times each (default 2,
# alternating head / baseline), then compares them with scripts/window_gate.py: <out>/window-gate-<scale>.md, and the
# head's and baseline's pictures in <out>/shots-{head,base}-<scale>/ for the LOOK rows.
# Exit 1 when a FAIL row is found (a window missing or opening nothing, second open or first paint +3 % instructions).
# A baseline build older than the gate (no --windowgate190xq) gives no report: the head's reports are kept as the next
# release's baseline and the gate says so (exit 0; the last line is then "window gate: nothing compared", round 192d).
# env: DISPLAY (an X server; on Linux the windows are real ones), SCALES, RUNS, APP_LD_LIBRARY_PATH (LYNX's libraries),
#      NO_INSTRUCTIONS=1 (round 192d: the two builds are not built alike, or the machine counts no instructions: only missing
#      and empty windows fail), TMO (seconds per run, default 1800). Each run: a fresh profile, LYNX_TEST_MODE=1, offline, and a do-nothing
#      xdg-open first in PATH (no browser can open whatever a window does).
set -uo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
head_app="$(readlink -f "$1")"; base_app="$(readlink -f "$2")"; out="$3"
scales="${SCALES:-100 150}"; runs="${RUNS:-2}"
mkdir -p "$out"; out="$(cd "$out" && pwd)"
[[ -x "$head_app" && -x "$base_app" ]] || { echo "window-gate: needs two LYNX binaries" >&2; exit 2; }
nobrowser="$out/no-browser"; mkdir -p "$nobrowser"
for b in xdg-open x-www-browser sensible-browser wslview; do printf '#!/bin/sh\nexit 0\n' > "$nobrowser/$b"; chmod +x "$nobrowser/$b"; done

one() { # <app> <name> <scale> <run>
    # (one profile path for every run, emptied first: a path in a window, e.g. the Plugin manager's File column, then
    # reads the same for head and baseline)
    local app="$1" name="$2" scale="$3" k="$4" prof="$out/profile" shots=()
    [[ "$k" == 1 ]] && shots=("$out/shots-$name-$scale")
    mkdir -p "$prof"; find "$prof" -mindepth 1 -delete
    env -u WAYLAND_DISPLAY PATH="$nobrowser:$PATH" LD_LIBRARY_PATH="${APP_LD_LIBRARY_PATH:-${LD_LIBRARY_PATH:-}}" \
        LYNX_PROFILE_DIR="$prof" XDG_CONFIG_HOME="$prof/config" XDG_CACHE_HOME="$prof/cache" LYNX_TEST_MODE=1 LYNX_OFFLINE=1 \
        LYNX_UI_SCALE="$scale" timeout -k 30 "${TMO:-1800}" "$app" --windowgate190xq "$out/$name-$scale-$k.tsv" "${shots[@]}" \
        > "$out/$name-$scale-$k.out" 2>&1
    local rc=$?
    if [[ $name != base ]]; then "$here/scripts/ended.sh" "$rc" "window-gate: $name $scale % run $k" || status=1
    # (not red: an older build's crash is not this build's fault, but it is one that users have)
    elif [[ $rc -ge 128 ]]; then echo "::warning::window-gate: the baseline ended with exit code $rc ($scale %, run $k): a crash users have today"; fi
    echo "window-gate: $name $scale % run $k: exit $rc, $(grep -vc '^#' "$out/$name-$scale-$k.tsv" 2>/dev/null || echo 0) rows"
}

status=0; compared=0; extra=(); [[ -n "${NO_INSTRUCTIONS:-}" ]] && extra=(--no-instructions)
for scale in $scales; do
    for k in $(seq "$runs"); do
        one "$head_app" head "$scale" "$k"
        one "$base_app" base "$scale" "$k"
    done
    heads=(); bases=()
    for k in $(seq "$runs"); do
        [[ -s "$out/head-$scale-$k.tsv" ]] && heads+=("$out/head-$scale-$k.tsv")
        [[ -s "$out/base-$scale-$k.tsv" ]] && bases+=("$out/base-$scale-$k.tsv")
    done
    if [[ ${#heads[@]} -eq 0 ]]; then
        echo "window-gate: the head build wrote no report at $scale % (see $out/head-$scale-1.out)" >&2; status=1; continue
    fi
    if [[ ${#bases[@]} -eq 0 ]]; then
        echo "window-gate: the baseline wrote no report at $scale % (a build older than --windowgate190xq): the head's reports" \
             "($out/head-$scale-*.tsv) are the next release's baseline; nothing compared"
        continue
    fi
    python3 "$here/scripts/window_gate.py" "$out/window-gate-$scale.md" --head "${heads[@]}" --base "${bases[@]}" --label "$scale %" "${extra[@]}" || status=1
    compared=$((compared + 1))
done
[[ $status == 0 && $compared == 0 ]] && { echo "window gate: nothing compared"; exit 0; }
[[ $status == 0 ]] && echo "window gate: passed" || echo "window gate: FAILED"
exit $status
