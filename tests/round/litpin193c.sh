#!/usr/bin/env bash
# Round 193c, issue #588: is a pinned action that is on told apart by more than its colour? Two pins with the same orange colour
# of their own (Options > Metronome and Show project notes; ui-options.txt of a fresh profile), the Metronome pin clicked on
# and off (xdotool), a picture of the screen each time. In the pictures (tests/round/litpin193c.py):
#   bar    the 3 px left of the lit pin's own colour stripe are the accent colour (and not when it is off)
#   bold   the lit pin's name has clearly more text pixels than when it is off
# Red: either is missing while the cue is on. The head with the switch off (toolbarLitPinCue=0) has to be red both ways, and with
# LYNX_CI_BASE (0.1.35.1) the base has to be red.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
one() { # <who> <app> [extra ui-options line]: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid r
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    printf 'toolbarPins=menu%%3AOptions > Metronome:Metronome:1:FFF0A030,view.notes:Notes:1:FFF0A030\n%s\n' "${3:-}" > "$prof/LYNX/ui-options.txt"
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" > "$O/lynx.log" 2>&1 & pid=$!
    sleep 25
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"
    [[ -n "$win" ]] || { echo "$who: no LYNX window"; kill "$pid"; return 2; }
    xdotool windowactivate --sync "$win" 2> /dev/null; xdotool mousemove 2 2; sleep 1
    import -window root "$O/off.png"
    local at; at="$(python3 -I "$here/litpin193c.py" where "$O/off.png")"
    [[ -n "$at" ]] || { echo "$who: the two pins are not on the screen"; kill "$pid"; return 2; }
    # a real click on the Metronome pin lights it (the metronome on), the pointer parked away, a picture; again: off
    xdotool mousemove $at click 1; sleep 0.3; xdotool mousemove 2 2; sleep 1.5; import -window root "$O/on.png"
    xdotool mousemove $at click 1; sleep 0.3; xdotool mousemove 2 2; sleep 1.5; import -window root "$O/off-again.png"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    python3 -I "$here/litpin193c.py" "$O/off.png" "$O/on.png" "$O/off-again.png" | tee "$O/verdict.txt"
    r=${PIPESTATUS[0]}; echo "$who: $(tail -n 1 "$O/verdict.txt")" >> "$OUT/table.txt"; return "$r"
}
: > "$OUT/table.txt"
one head "$APP"; head=$?
# the switch back (Settings > LYNX extras): off, the head must be red as before
# (as the switch writes it: the value and the extra in the user-set list; without that list a file is taken as one from
# before 0.1.32 and every extra the user never set goes to its default, on)
one head-off "$APP" $'toolbarLitPinCue=0\npinnedActions=1\nextrasUserSet=toolbar.litPinCue,toolbar.pinnedActions,general.startPage'; off=$?
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
cat "$OUT/table.txt"
echo "== head $head, head with the switch off $off, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
[[ $off -eq 1 ]] || { echo "the switch back does not turn the cue off"; exit 1; }
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
