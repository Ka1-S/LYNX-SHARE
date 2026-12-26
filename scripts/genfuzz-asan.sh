#!/usr/bin/env bash
# Builds tools/genfuzz.cpp (the generators' fuzzer, round 170i2) with AddressSanitizer + UBSan (g++) and runs it:
#   scripts/genfuzz-asan.sh [genfuzz options...]     e.g. --rounds 2, --fl "<FL Studio>/Data", --dir <folder>, --only <name>
# Objects go to build-asan/ (shared with scripts/fxfuzz-asan.sh). The C decoders come from build-local/.
# LYNX_FUZZ_BUILD_ONLY=1 stops after the link (round 192d: the Release checks build once, then run several shards at a time).
set -euo pipefail
cd "$(dirname "$0")/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh # (round 192d: the C decoders alone, up to date in a second; the full core build and its tests were needed before)
O=build-asan; mkdir -p "$O"
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
FL="-std=c++20 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fsanitize-recover=address,undefined -Isrc -Ithird_party/wavpack/include -Ithird_party/vorbis/include -Ithird_party/lame/include -Ithird_party/sse2neon -Ithird_party/pocketpy -Ithird_party/monocypher -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -w"
NEWEST_H=$(find src \( -name "*.h" -o -name "*.inc" \) -printf '%T@ %p\n' | sort -rn | sed -n '1s/^[^ ]* //p') # (not ls | head: with pipefail a closed pipe ended the script by chance)
objs=()
for f in $CORE tools/genfuzz.cpp; do objs+=("$O/$(echo "$f" | tr / _).o"); done
for f in $CORE tools/genfuzz.cpp; do
    o="$O/$(echo "$f" | tr / _).o"
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline" # (GCC 15 miscompiles Slayer's x87 engine when inlining: CMakeLists.txt)
    [[ -f $o && $o -nt $f && $o -nt $NEWEST_H ]] || echo "g++ $FL $extra -c $f -o $o"
done | xargs -P "${JOBS:-8}" -I{} sh -c '{}'
g++ -fsanitize=address,undefined "${objs[@]}" build-local/wavpack/*.o build-local/vorbis/*.o build-local/lame/*.o build-local/pocketpy/*.o build-local/monocypher/*.o build-local/opus/*.o build-local/libxmp/*.o -o "$O/genfuzz"
[[ -z "${LYNX_FUZZ_BUILD_ONLY:-}" ]] || exit 0
ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=0} "$O/genfuzz" "$@"
