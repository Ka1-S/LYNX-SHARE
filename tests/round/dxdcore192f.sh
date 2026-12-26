#!/usr/bin/env bash
# Round 192f: the core as a library, for the rate comparison on a machine that has FL Studio's files (OUT).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"
FL="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests"
mkdir -p build-rate
for f in $CORE; do
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
    echo "g++ $FL $extra -c $f -o build-rate/$(echo "$f" | tr / _).o"
done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 2; }
ar rcs "$OUT/libcore.a" build-rate/*.o $(find build-local -mindepth 2 -name '*.o'); gzip -1 "$OUT/libcore.a"; ls -la "$OUT"
