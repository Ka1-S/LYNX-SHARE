#!/usr/bin/env bash
# Round 192d, for tools/ci-round-linux.sh: how much memory and time clang needs for one test chunk, by the number of chunks
# (GitHub's Macs have 7 GB and compiled three at once: 86 minutes in run 51913728341).
set -uo pipefail
command -v clang++-18 > /dev/null || sudo apt-get install -y -q clang-18 > /dev/null || exit 2
sudo apt-get install -y -q time > /dev/null
flags="$(CXX=clang++-18 bash -c 'source <(sed -n "/^FLAGS=/,/[^\\\\]$/p" scripts/build-local.sh); echo $FLAGS')"
echo "flags: $flags"; tmp="$(mktemp -d "$PWD/build-chunks.XXXX")"
for n in 3 6 9 12; do
    python3 scripts/split-tests.py tests/tests.cpp "$tmp/s$n" "$n" || exit 2
    for k in 0 $((n / 2)); do
        f="$tmp/s$n/chunk$k.cpp"; [[ -f "$f" ]] || f="$(ls "$tmp/s$n"/chunk*.cpp | sed -n "$((k + 1))p")"
        # shellcheck disable=SC2086 # a list of flags
        /usr/bin/time -f "$n chunks, $(basename "$f"): %M KB, %e s" clang++-18 $flags -c "$f" -o "$f.o" 2>&1 | grep -E "KB|error" | tail -3
    done
done
f="$(ls "$tmp/s12"/chunk*.cpp | head -n 1)"
# shellcheck disable=SC2086
/usr/bin/time -f "12 chunks, parse only: %M KB, %e s" clang++-18 $flags -fsyntax-only "$f" 2>&1 | grep KB
