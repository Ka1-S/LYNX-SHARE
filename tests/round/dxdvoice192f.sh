#!/usr/bin/env bash
# Round 192f (discussion #577): every built-in effect at 96, 192, 352.8 and 384 kHz with the second test signal (sung notes 30 cents
# flat, a tone in steps from -60 to +6 dB), which reaches what an effect decides by its input's pitch or level. And, per setting, how
# far the output is from following the level, with the usual signal and with this one. No verdict, only the table (OUT).
# VOICE_PART=1/2: every second effect only.
# VOICE_TREE=<commit>: that tree instead of this one, with this tree's tool (dxdvoiceold192f.sh: the one without the repairs).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"
FL="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
OBJ=$(find "$PWD/build-local" -mindepth 2 -name '*.o'); HERE=$PWD
if [[ -n ${VOICE_TREE:-} ]]; then
    git cat-file -e "$VOICE_TREE^{commit}" 2>/dev/null || git fetch -q --unshallow origin || git fetch -q origin "$(git rev-parse HEAD)" --depth=2000
    mkdir -p ../voice-tree && git archive "$VOICE_TREE" | tar -x -C ../voice-tree || { echo "no $VOICE_TREE"; exit 2; }
    cp tools/ratecheck.cpp ../voice-tree/tools/; cd ../voice-tree || exit 2
fi
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE'); mkdir -p build-rate "$OUT/units"
for f in $CORE tools/ratecheck.cpp; do
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
    echo "g++ $FL $extra -c $f -o build-rate/$(echo "$f" | tr / _).o"
done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 2; }
g++ build-rate/*.o $OBJ -lpthread -ldl -o "$HERE/ratecheck" || exit 2; cd "$HERE" || exit 2
one() {
    f="$OUT/units/$(echo "$1" | tr -c 'A-Za-z0-9\n' _)"
    timeout 1200 ./ratecheck fx --only "$1" --configs 40 --signal voice --where > "$f.tsv" 2> /dev/null; echo "$? $1" > "$f.rc"
    timeout 600 ./ratecheck fx --only "$1" --configs 40 --reach > "$f.reach" 2> /dev/null; echo "$? $1, reach" >> "$f.rc"
}
export -f one
./ratecheck list | grep "^fx" | cut -f2 > "$OUT/list.txt"; [[ -z ${VOICE_PART:-} ]] || awk -v p="$VOICE_PART" 'BEGIN { split (p, a, "/") } NR % a[2] == a[1] - 1' "$OUT/list.txt" > "$OUT/part.txt" && [[ ! -f "$OUT/part.txt" ]] || mv "$OUT/part.txt" "$OUT/list.txt"
wc -l "$OUT/list.txt"
xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'one "$1"' _ {}
echo "--- exit codes other than 0 (124: not enough time)"; cat "$OUT"/units/*.rc | grep -v "^0 " | tee "$OUT/failed.txt"
cat "$OUT"/units/*.tsv | grep -v '^#' > "$OUT/table.tsv"; cat "$OUT"/units/*.reach | grep -v '^#' > "$OUT/reach.tsv"; wc -l "$OUT/table.tsv" "$OUT/reach.tsv"
awk -F'\t' '$3 == 192000 && ($14 ~ /^(NOT|SILENT)/ || $9 > 5 || $9 < -5)' "$OUT/table.tsv" | head -n 80
[[ ! -s "$OUT/failed.txt" && -s "$OUT/table.tsv" ]]
