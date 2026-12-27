#!/usr/bin/env bash
# Round 192f (discussion #577): the units the first table (dxdtable192f.sh, before any repair) found different above 192 kHz,
# measured again with the repairs: 188 against 192 kHz (what a change of rate does anyway), then 352.8 and 384 against 192 kHz,
# with the place of the largest difference; and the mixer path with its corrected cases.
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"
FL="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
mkdir -p build-rate "$OUT/units"
for f in $CORE tools/ratecheck.cpp; do
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
    echo "g++ $FL $extra -c $f -o build-rate/$(echo "$f" | tr / _).o"
done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 2; }
g++ build-rate/*.o $(find build-local -mindepth 2 -name '*.o') -lpthread -ldl -o build-rate/ratecheck || exit 2
cp build-rate/ratecheck "$OUT/ratecheck"; gzip -1 "$OUT/ratecheck"
export PATH="$PWD/build-rate:$PATH"
ratecheck mix --where > "$OUT/units/mix.tsv" 2> "$OUT/units/mix.err"; echo "mix: exit $?"
one() {
    IFS=$'\t' read -r what name <<< "$1"; f="$OUT/units/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _)"
    timeout 1500 ratecheck "$what" --only "$name" --configs 24 --where --rates 188000,192000,352800,384000 > "$f.tsv" 2> "$f.err"; echo "$? $1" > "$f.rc"
}
export -f one
cat > wanted.txt <<'END'
Corrode
Delay
Distructor
Effector
Emphasis
Frequency Shifter
Frequency shifter
Fret Channel
Fruity 7 Band EQ
Fruity Bass Boost
Fruity Chorus
Fruity Compressor
Fruity Delay 3
Fruity Flanger
Fruity Multiband Compressor
Fruity Phaser
Harmonia
Hush De-esser
Hyper Chorus
LYNX Tune
Limiter
Lo-fi
Low Lifter
LuxeVerb
Pitch Shifter
Pitch correction
Pitch shift
Pocket Distortion
Pocket EQ
Pocket Filter
Pocket Gate
Pocket Graphic EQ
Pocket Multiband Compressor
Pocket Phaser
Pocket Spreader
Pocket Tremolo
Pocket Waveshaper
Reverb
Spreader
Timeprism
Transmitter
Transporter
Vintage Phaser
Vocodex
Voice Shift
3x Osc
BassDrum
BeepMap
Braid
FL Slayer
Fruity DrumSynth Live
GMS
Helix
Kepler
Kepler Exo
LYNX Model
Plucked!
Pocket SuperSaw
PoiZone
Sawer
Tetra
END
ratecheck list | awk -F'\t' 'NR == FNR { want[$1]; next } $2 in want' wanted.txt - > "$OUT/list.txt"; wc -l wanted.txt "$OUT/list.txt"
xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'one "$1"' _ {}
echo "--- exit codes other than 0 (124 = 25 minutes were not enough)"; cat "$OUT"/units/*.rc | grep -v "^0 "
cat "$OUT"/units/*.tsv | grep -v '^#' > "$OUT/table.tsv"; wc -l "$OUT/table.tsv"
cat "$OUT/units/mix.tsv"
true
