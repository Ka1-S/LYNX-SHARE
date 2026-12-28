#!/usr/bin/env bash
# Round 193d (195r's reading of 0.1.35.1): an oscillator position below 0 (-0.5) or NaN in Helix crashed LYNX as soon as Helix's
# window painted (the wave display read frames before its table). As a user, on both builds: File > Open with Ctrl+O, the path
# typed into the dialog, Enter; then a real click on the Helix channel's button in the Channel rack (xdotool; --demo's ui.find
# only says where things are). Files: a project LYNX saved with one Helix channel (--demo's instrument.replace and file.save
# make it), the same with oscillator 1's position at -0.5 and at "nan" (what LYNX writes for a NaN, and JUCE reads back as
# one), and LYNX's own Live export of it (Helix -> Wavetable), plain and with Voice_Oscillator1_Wavetables_WavePosition -0.5.
# The base has to crash on each bad file (and live through the valid ones); the head opens every window. The valid project
# renders the same in both builds; the head's render of the -0.5 file is a sound. Pictures: $OUT/<build>/<file>/.
set -uo pipefail
py=tests/round/helixpos193d.py; files="$OUT/files"; work="$TMPDIR/helixpos"; rc=0
bad() { echo "FAIL $*"; rc=1; }
mkdir -p "$files" "$work"

# --- the files, from LYNX's own output ---
python3 "$py" seed "$work/seed.lynx" || exit 2
timeout 300 python3 "$py" prepare "$APP" "$work/seed.lynx" "$work/valid.lynx" "$work" || exit 2
python3 "$py" variants "$work/valid.lynx" "$files" || exit 2
HOME="$work/home" timeout 300 "$APP" --convert190rm "$files/pos-valid.lynx" "$work/als/pos-valid.als" > "$work/als.log" 2>&1
tr -d '\r' < "$work/als/pos-valid.als.txt" 2>/dev/null | grep -E '^(als|result)=' # (JUCE's replaceWithText writes CR LF)
exported="$(tr -d '\r' < "$work/als/pos-valid.als.txt" 2>/dev/null | sed -n 's/^als=//p')"
[[ -f "$exported" ]] || { echo "no Live set exported"; cat "$work/als.log"; exit 2; }
cp "$exported" "$files/pos-valid.als"
python3 "$py" als "$exported" "$files/pos-minus.als" -0.5 || exit 2
grep -o '"modelParams": "[^ ]* [^ ]* [^ ]* [^ ]*' "$files"/pos-*.lynx

# --- as a user, per build and file ---
declare -A got
run() { # <build> <app> <file>
    local f="$3" d="$OUT/$1/$(basename "$3" | tr . -)"
    timeout 400 python3 "$py" drive "$2" "$files/$f" "$d" "$work" "$1"; got["$1 $f"]=$?
}
for f in pos-valid.lynx pos-minus.lynx pos-nan.lynx pos-valid.als pos-minus.als; do
    [[ -n "${BASE_APP:-}" ]] && run base "$BASE_APP" "$f"
    run head "$APP" "$f"
done
# the wave display of -0.5 against the valid file's, in one build: changed pixels (ImageMagick AE, colours within 10 % alike)
how="AE, fuzz 10%"
wave() { # <build> <ext>: the count, or "none"
    local a="$OUT/$1/pos-valid-$2/wave.png" b="$OUT/$1/pos-minus-$2/wave.png"
    [[ -f "$a" && -f "$b" ]] || { echo none; return; }
    compare -metric AE -fuzz 10% "$a" "$b" "$OUT/$1/wave-$2-diff.png" 2>&1 > /dev/null | cut -d' ' -f1
}
# what is drawn in a crop: the pixels unlike its most common colour (the display's background), so that two blank crops
# (the display not drawn yet, the box beside it, a window over it) never pass as "the same wave"
drawn() { # <png>: the count, or "none"
    [[ -f "$1" ]] || { echo none; return; }
    local bg size; bg="$(convert "$1" -format %c histogram:info:- | sort -rn | head -1 | grep -oE '#[0-9A-Fa-f]{6}')"
    size="$(identify -format %wx%h "$1")"; convert -size "$size" "xc:$bg" "${1%.png}-bg.png"
    compare -metric AE -fuzz 10% "$1" "${1%.png}-bg.png" null: 2>&1 | cut -d' ' -f1
}
for build in head ${BASE_APP:+base}; do
    for f in pos-valid-lynx pos-minus-lynx pos-valid-als pos-minus-als; do
        [[ $build == base && ${got["base ${f%-*}.${f##*-}"]} == 3 ]] && continue # (LYNX gone: no picture)
        n=$(drawn "$OUT/$build/$f/wave.png"); echo "$build, ${f%-*}.${f##*-}: $n pixels of the wave display drawn ($how, against its background)"
        [[ "$n" =~ ^[0-9]+$ && $n -gt 300 ]] || bad "$build, ${f%-*}.${f##*-}: no wave drawn in the crop ($n pixels): the comparison would say nothing"
    done
done
for f in pos-valid.lynx pos-minus.lynx pos-nan.lynx pos-valid.als pos-minus.als; do
    [[ ${got["head $f"]} == 0 ]] || bad "head, $f: Helix's window did not open with LYNX running (${got["head $f"]})"
    [[ -n "${BASE_APP:-}" ]] || continue
    case "$f" in
        pos-valid.*) [[ ${got["base $f"]} == 0 ]] || bad "base, $f: the valid file does not open its window in the base either: the check says nothing" ;;
        pos-nan.*) [[ ${got["base $f"]} == 3 ]] || { echo "the base is not red for $f (LYNX did not end)"; rc=1; } ;;
    esac
done
# -0.5: the base reads a frame before the table (it crashes, or draws a wrong wave); the head draws frame 0, as at position 0
for ext in lynx als; do
    h=$(wave head "$ext"); echo "head, pos-minus.$ext: $h pixels of the wave display differ from pos-valid.$ext's ($how; green: at most 20)"
    [[ "$h" =~ ^[0-9]+$ && $h -le 20 ]] || bad "head, pos-minus.$ext: the wave display is not the one of position 0 ($h pixels)"
    [[ -n "${BASE_APP:-}" ]] || continue
    if [[ ${got["base pos-minus.$ext"]} == 3 ]]; then echo "base, pos-minus.$ext: LYNX is gone"
    else
        b=$(wave base "$ext"); echo "base, pos-minus.$ext: $b pixels of the wave display differ from pos-valid.$ext's ($how; red: more than 500)"
        [[ "$b" =~ ^[0-9]+$ && $b -gt 500 ]] || { echo "the base is not red for pos-minus.$ext"; rc=1; }
    fi
done

# --- the sound: the valid project, head against base (and each against itself); the head's -0.5 and NaN files ---
render() { HOME="$work/home" timeout 300 "$1" --render "$2" "$3" 5 > /dev/null 2>&1; tr -d '\r' < "$3.txt" 2>/dev/null | grep '^result=' | sed "s|^|  $(basename "$3"): |"; [[ -s "$3" ]]; }
render "$APP" "$files/pos-valid.lynx" "$work/head1.wav" && render "$APP" "$files/pos-valid.lynx" "$work/head2.wav" || bad "the head does not render the valid project"
echo -n "head against itself: "; python3 "$py" compare "$work/head1.wav" "$work/head2.wav" | tee "$work/hh.txt"
if [[ -n "${BASE_APP:-}" ]]; then
    render "$BASE_APP" "$files/pos-valid.lynx" "$work/base1.wav" && render "$BASE_APP" "$files/pos-valid.lynx" "$work/base2.wav" || bad "the base does not render the valid project"
    echo -n "base against itself: "; python3 "$py" compare "$work/base1.wav" "$work/base2.wav" | tee "$work/bb.txt"
    echo -n "head against base:   "; python3 "$py" compare "$work/head1.wav" "$work/base1.wav" | tee "$work/hb.txt"
    hb=$(grep -oE 'difference [0-9.e+-]+' "$work/hb.txt" | cut -d' ' -f2)
    self=$(cat "$work/hh.txt" "$work/bb.txt" | grep -oE 'difference [0-9.e+-]+' | cut -d' ' -f2 | sort -g | tail -1)
    if [[ "$self" == 0 ]]; then
        [[ "$hb" == 0 ]] || bad "the valid project sounds different in the head (bit-exact renders, difference $hb)"
    else # (renders that are not bit for bit the same between two runs: within twice that, at most 1e-5)
        python3 -c "import sys; sys.exit(0 if float('$hb') <= min(1e-5, 2 * float('$self')) else 1)" || bad "the valid project sounds different in the head ($hb; one build against itself: $self)"
    fi
fi
for f in pos-minus pos-nan; do
    render "$APP" "$files/$f.lynx" "$work/head-$f.wav" || bad "the head does not render $f.lynx"
    echo -n "head, $f.lynx: "; python3 "$py" level "$work/head-$f.wav" || bad "the head's render of $f.lynx is silent or not a number"
done

[[ $rc == 0 ]] && echo "helixpos193d=OK" || echo "helixpos193d=FAIL"
exit $rc
