#!/usr/bin/env bash
# Round 193c (JUCE fix 743): the numeric keypad's keys by real keys on Linux, on a US and on a German layout
# (tests/round/numpadkeys193c.py: Numpad + - 1..9 0 * / with the typing keyboard to piano on and off, then "+12-3*4/5" in a
# name and "+12" in a value box; and a key recorded on Numpad + with 0.1.35.1, saved as "+", still works). Green: every row of the head on both layouts. With LYNX_CI_BASE the base's rows are
# printed beside them; LYNX_EXPECT_BASE=red|green says what the base must show.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
for tool in setxkbmap:x11-xkb-utils xset:x11-xserver-utils; do
    command -v "${tool%%:*}" > /dev/null || sudo apt-get install -y -q "${tool##*:}" > /dev/null 2>&1 || { sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q "${tool##*:}" > /dev/null 2>&1; }
done
h=0; b=0
for layout in us de; do
    setxkbmap "$layout" || { echo "could not set the $layout layout"; exit 2; }
    python3 -I "$here/numpadkeys193c.py" "$APP" "$OUT/head-$layout" head "$layout"; r=$?; [[ $r -gt $h ]] && h=$r
    if [[ -n "${BASE_APP:-}" ]]; then
        python3 -I "$here/numpadkeys193c.py" "$BASE_APP" "$OUT/base-$layout" base "$layout"; r=$?; [[ $r -gt $b ]] && b=$r
    fi
done
# a key recorded on Numpad + with 0.1.35.1 on Linux (saved as "+") keeps working; the base's row is shown, not judged
setxkbmap us
python3 -I "$here/numpadkeys193c.py" "$APP" "$OUT/head-oldkey" head us oldkey; r=$?; [[ $r -gt $h ]] && h=$r
[[ -n "${BASE_APP:-}" ]] && python3 -I "$here/numpadkeys193c.py" "$BASE_APP" "$OUT/base-oldkey" base us oldkey
setxkbmap us
echo "== head $h, base $b (0 green, 1 red, 2 could not tell)"
[[ $h -eq 2 || $b -eq 2 ]] && exit 2
[[ $h -ne 0 ]] && exit 1
case "${LYNX_EXPECT_BASE:-}" in
    red) [[ $b -eq 1 ]] || { echo "the base was not red: this proves nothing"; exit 1; } ;;
    green) [[ $b -eq 0 ]] || { echo "the base was red"; exit 1; } ;;
esac
exit 0
