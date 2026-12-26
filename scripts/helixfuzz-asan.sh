#!/usr/bin/env bash
# Builds tools/helixfuzz.cpp (Helix's fuzzer, round 190yz) with AddressSanitizer + UBSan (g++) and runs it:
#   scripts/helixfuzz-asan.sh [helixfuzz options...]     e.g. --mode engine --iters 400 --seed 7, --mode inst --seconds 20
# Helix links on its own (core/WavetableSynth.cpp, WavetableTables.cpp, WavetableUser.cpp), so this stays a small target.
# Objects go to ${O:-build-helixfuzz}/. SAN=thread builds with ThreadSanitizer instead (the --mode inst race check).
set -euo pipefail
cd "$(dirname "$0")/.."
SAN=${SAN:-address,undefined}
O=${O:-build-helixfuzz}-${SAN//,/-}; mkdir -p "$O"
SRC="src/core/WavetableSynth.cpp src/core/WavetableTables.cpp src/core/WavetableUser.cpp tools/helixfuzz.cpp"
FL="-std=c++20 -O1 -g -fno-omit-frame-pointer -fsanitize=$SAN -fno-sanitize-recover=undefined -Isrc -Ithird_party/sse2neon -w"
NEWEST_H=$(find src/core \( -name "*.h" -o -name "*.inc" \) -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p') # (not ls | head: with pipefail a closed pipe ended the script by chance)
objs=()
for f in $SRC; do objs+=("$O/$(echo "$f" | tr / _).o"); done
for f in $SRC; do
    o="$O/$(echo "$f" | tr / _).o"
    [[ -f $o && $o -nt $f && $o -nt $NEWEST_H ]] || echo "g++ $FL -c $f -o $o"
done | xargs -P "${JOBS:-3}" -I{} sh -c '{}'
g++ -fsanitize=$SAN "${objs[@]}" -lpthread -o "$O/helixfuzz"
if [[ $SAN == thread ]]; then export TSAN_OPTIONS=${TSAN_OPTIONS:-halt_on_error=1}; else export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0}; fi
"$O/helixfuzz" "$@"
