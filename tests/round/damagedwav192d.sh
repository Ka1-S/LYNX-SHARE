#!/usr/bin/env bash
# Round 192d: a WAV whose header claims 16642 channels, opened through the app (Helix's wave display, then as a metronome sound;
# src/Round190uyCheck.inc). BASE_APP, when given, is the same source without JUCE fix 691: it has to hang there; APP has to finish.
set -uo pipefail
sudo apt-get install -y -q gdb > /dev/null || true
export LYNX_TEST_MODE=1
one() { # name app
    local out="$OUT/$1.txt" p t=0
    LYNX_PROFILE_DIR="$OUT/profile-$1" "$2" --round190uytest "$out" > "$OUT/$1.log" 2>&1 & p=$!
    while kill -0 "$p" 2> /dev/null && (( t < 120 )); do sleep 1; t=$((t + 1)); done
    if kill -0 "$p" 2> /dev/null; then
        echo "== $1: still running after $t s; the stack:"
        sudo gdb -p "$p" -batch -ex bt 2> /dev/null | grep -E '^#' | cut -c1-200 | head -n 25
        kill -KILL "$p"; return 1
    fi
    [[ -f "$out" ]] || { echo "== $1: ended after $t s without a report (crashed?)"; cat "$OUT/profile-$1"/LYNX/autosave/crash* 2> /dev/null; return 2; }
    echo "== $1: done after $t s"; grep -E "damaged WAV|FAIL|round190uy=" "$out"
    grep -q "round190uy=OK" "$out" || return 2
}
one after "$APP"; after=$?
before=1; [[ -z "${BASE_APP:-}" ]] || { one before "$BASE_APP"; before=$?; }
echo "after=$after (0: finished, OK)  before=$before (1: hangs)"
[[ $after == 0 && $before == 1 ]]
