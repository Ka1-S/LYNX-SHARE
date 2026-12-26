#!/usr/bin/env bash
# Round 192f (discussion #577): the sample-rate table of every built-in effect and instrument and of the mixer path (OUT).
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
ratecheck mix > "$OUT/units/mix.tsv" 2> "$OUT/units/mix.err"; echo "mix: exit $?"
one() {
    IFS=$'\t' read -r what name <<< "$1"; f="$OUT/units/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _)"
    timeout 900 ratecheck "$what" --only "$name" --configs 40 > "$f.tsv" 2> "$f.err"; echo "$? $1" > "$f.rc"
}
export -f one
ratecheck list > "$OUT/list.txt"
xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'one "$1"' _ {}
echo "--- exit codes other than 0 (124 = 15 minutes were not enough)"; cat "$OUT"/units/*.rc | grep -v "^0 "
(head -n 1 "$OUT/units/mix.tsv"; cat "$OUT"/units/*.tsv | grep -v '^#') > "$OUT/table.tsv"; wc -l "$OUT/table.tsv"
cat "$OUT/units/mix.tsv"
awk -F'\t' '$2 == "default" && $4 == 384000' "$OUT/table.tsv"
true
