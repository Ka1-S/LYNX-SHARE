#!/usr/bin/env bash
# Round 192f (discussion #577): what stays after the sound has ended, per sample rate (filters of a few Hz whose pole single
# precision rounds onto 1): every effect and every instrument with tools/restcheck, each setting at every rate, at usual,
# odd and DXD rates. A made-up fault at each rate must be found first (--control). (Pitch correction
# under ASan: pitchstress192f.sh.)
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"; FAST="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
build() { # <folder> <flags> <tools>
    local dir=$1 flags=$2; shift 2; mkdir -p "$dir"
    for f in $CORE "$@"; do
        extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
        echo "g++ $flags $extra -c $f -o $dir/$(echo "$f" | tr / _).o"
    done | xargs -P 4 -I{} sh -c '{}' > "$OUT/$dir.log" 2>&1 || { tail -n 20 "$OUT/$dir.log"; exit 2; }
}
build build-fast "$FAST" tools/restcheck.cpp
DEC=$(find build-local -mindepth 2 -name '*.o'); LIB=$(ls build-fast/*.o | grep -v '/tools_')
g++ $LIB build-fast/tools_restcheck.cpp.o $DEC -lpthread -ldl -o build-fast/restcheck || exit 2
export PATH="$PWD/build-fast:$PATH" RATES=44100,48000,88200,96000,176400,192000,200000,352800,384000
mkdir -p "$OUT/rest"; rc=0
restcheck --control --rates $RATES || exit 3
for i in $(seq 1 16); do echo "timeout 5400 restcheck --rates 48000,96000,176400,192000,200000,352800,384000 --shard $i/16 > '$OUT/rest/fx-$i.log' 2>&1; echo \"\$? effects $i/16\" > '$OUT/rest/fx-$i.rc'"
    echo "timeout 5400 restcheck --instruments --rates $RATES --shard $i/16 > '$OUT/rest/gen-$i.log' 2>&1; echo \"\$? instruments $i/16\" > '$OUT/rest/gen-$i.rc'"; done | tr '\n' '\0' | xargs -0 -P 4 -I{} bash -c '{}'
echo "--- exit codes (1 = findings, 124 = 90 minutes were not enough)"; cat "$OUT"/rest/*.rc | sort | uniq -c -w 3
echo "--- coverage"; grep -hE "^(restcheck:|UNHEARD|not played)" "$OUT"/rest/*.log
echo "--- findings"; grep -hE "^REST" "$OUT"/rest/*.log | sort && rc=1; cat "$OUT"/rest/*.rc | grep -vq "^[01] " && rc=1
exit "$rc"
