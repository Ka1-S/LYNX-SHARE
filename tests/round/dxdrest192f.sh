#!/usr/bin/env bash
# Round 192f (discussion #577): what stays after the sound has ended, per sample rate (filters of a few Hz whose pole single
# precision rounds onto 1): every effect with tools/restcheck, every instrument with genfuzz's stuck-note check, at usual,
# odd and DXD rates. Sawer at 176.4 and 384 kHz is the known case and must be found. Then Pitch correction's stress run
# under ASan alone, since 15 minutes were not enough for it (OUT).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"; FAST="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
eval "$(grep -E '^FL=' scripts/genfuzz-asan.sh)"; ASAN="$FL -D_GLIBCXX_ASSERTIONS -iquote tools"
build() { # <folder> <flags> <tools>
    local dir=$1 flags=$2; shift 2; mkdir -p "$dir"
    for f in $CORE "$@"; do
        extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
        echo "g++ $flags $extra -c $f -o $dir/$(echo "$f" | tr / _).o"
    done | xargs -P 4 -I{} sh -c '{}' > "$OUT/$dir.log" 2>&1 || { tail -n 20 "$OUT/$dir.log"; exit 2; }
}
build build-fast "$FAST" tools/restcheck.cpp tools/genfuzz.cpp
DEC=$(find build-local -mindepth 2 -name '*.o'); LIB=$(ls build-fast/*.o | grep -v '/tools_')
g++ $LIB build-fast/tools_restcheck.cpp.o $DEC -lpthread -ldl -o build-fast/restcheck && g++ $LIB build-fast/tools_genfuzz.cpp.o $DEC -lpthread -ldl -o build-fast/genfuzz || exit 2
export PATH="$PWD/build-fast:$PATH" RATES=44100,48000,88200,96000,176400,192000,200000,352800,384000
mkdir -p "$OUT/rest"
for i in $(seq 1 16); do echo "timeout 3000 restcheck --rates 48000,96000,176400,192000,200000,352800,384000 --shard $i/16 > '$OUT/rest/fx-$i.log' 2>&1; echo \"\$? effects $i/16\" > '$OUT/rest/fx-$i.rc'"
    echo "timeout 3000 genfuzz --rates $RATES --rounds 9 --shard $i/16 > '$OUT/rest/gen-$i.log' 2>&1; echo \"\$? instruments $i/16\" > '$OUT/rest/gen-$i.rc'"; done | tr '\n' '\0' | xargs -0 -P 4 -I{} bash -c '{}'
echo "--- exit codes (1 = findings, 124 = 50 minutes were not enough)"; cat "$OUT"/rest/*.rc | sort | uniq -c -w 3
echo "--- coverage"; grep -hE "^(restcheck|coverage|genfuzz):" "$OUT"/rest/*.log
echo "--- findings"; grep -hE "^(REST|STUCK|NON)" "$OUT"/rest/*.log | sort
if grep -qhE "^STUCK +Sawer" "$OUT"/rest/*.log; then echo "control: Sawer found"; else echo "control: Sawer NOT found, the check is blind"; exit 2; fi
build build-rate "$ASAN" tools/ratecheck.cpp
g++ -fsanitize=address,undefined build-rate/*.o $DEC -lpthread -ldl -o build-rate/ratecheck || exit 2
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 UBSAN_OPTIONS=print_stacktrace=1
# (--stress plays only the rates above 192 kHz)
printf '%s\n' "352800 1 20" "384000 2 20" "352800 3 60" "384000 4 60" | xargs -P 4 -I{} bash -c 'set -- {}; n=$3
    /usr/bin/time -v timeout 4500 build-rate/ratecheck fx --only "Pitch correction" --stress --rates $1 --seconds 2.6 --configs $n > "$OUT/pitch-$2.log" 2>&1; echo "$? Pitch correction, $1 Hz, $n settings" > "$OUT/pitch-$2.rc"'
cat "$OUT"/pitch-*.rc; grep -hE "Maximum resident|Elapsed" "$OUT"/pitch-*.log
! grep -hE "AddressSanitizer|runtime error|Assertion|NONFINITE" "$OUT"/pitch-*.log | cut -c1-200
