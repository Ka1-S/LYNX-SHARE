#!/usr/bin/env bash
# Round 192f (193r's must on de8283a9f5): Chorus and Pitch shift, the read position that rounds up to the line's length.
#  1. Instructions (callgrind, exact): Chorus::process and PitchShift::process while nativebench renders them at 44.1 and
#     192 kHz, the base (LYNX_CI_BASE = 0.1.35.1) against this commit. Not more than 0.1.35.1 (0.1 %) in any row.
#  2. Safety under AddressSanitizer: tools/fxfuzz built with ASan + UBSan, replaying Chorus at a rate a hair above 192 kHz
#     (192000 + 1 ulp: 12 ms of delay is then 2304 + 4.5e-13 samples, so at the write position 2304 the read position rounds
#     up to the line's length) with Depth 0, and Pitch shift at 0 semitones with Window 0 (head B's delay rounds the same
#     way). The head must be clean; the same source with no guard samples behind the lines (0.1.35.1's buffers, the loops
#     as they are) must be red for both.
set -uo pipefail
[[ -n "${BASE_TOOLS:-}" ]] || { echo "needs LYNX_CI_BASE and LYNX_CI_TARGETS=nativebench"; exit 2; }
rc=0
# 1. instructions: callgrind (exact Ir, perf_event gives 0 on GitHub's runners) of nativebench rendering Chorus and Pitch shift,
#    the self instructions of Chorus::process and PitchShift::process (read() is inlined into it), base against head
for i in 1 2 3 4 5 6; do sudo apt-get install -y -q valgrind > /dev/null 2>&1 && break; sleep 20; done
for who in base head; do
    nb="$TOOLS/nativebench"; [[ $who == head ]] || nb="$BASE_TOOLS/nativebench"
    for r in 44100 192000; do
        timeout 3000 valgrind --tool=callgrind --callgrind-out-file="$OUT/cg-$who-$r.out" "$nb" --only "chorus,pitch shift" --kinds fx \
            --rates "$r" --blocks 512 --seconds 2 > "$OUT/cg-$who-$r.log" 2>&1
        echo "callgrind $who $r Hz exit $?"
        callgrind_annotate --inclusive=no --threshold=100 "$OUT/cg-$who-$r.out" 2> /dev/null | grep -E "Chorus::process|PitchShift::process" > "$OUT/fn-$who-$r.txt"
    done
done
python3 -I - "$OUT" <<'PY' | tee "$OUT/instructions.txt"
import re, sys
from pathlib import Path
out = Path(sys.argv[1]); worse = measured = 0
def ir(who, rate, fn):
    total = 0
    for line in (out / f"fn-{who}-{rate}.txt").read_text().splitlines():
        if fn in line:
            m = re.match(r"\s*([\d,]+)", line)
            if m: total += int(m[1].replace(",", ""))
    return total
print("function\trate\t0.1.35.1 Ir\thead Ir\tchange")
for rate in (44100, 192000):
    for fn in ("Chorus::process", "PitchShift::process"):
        a, b = ir("base", rate, fn), ir("head", rate, fn)
        if a <= 0 or b <= 0:
            print(fn, rate, a, b, "NOT MEASURED", sep="\t"); continue
        measured += 1
        bad = b > a * 1.001
        worse += bad
        print(fn, rate, a, b, f"{(b - a) / a * 100:+.3f} %" + ("  WORSE" if bad else ""), sep="\t")
print("measured", measured, "worse", worse)
if measured < 4: print("NOTHING MEASURED")
PY
grep -q "NOTHING MEASURED\|WORSE" "$OUT/instructions.txt" && rc=1
# 1b. the sound: nativebench's output hashes (every mode: signal, silence, smart, automation; Chorus and Pitch shift with their
#     defaults and its automation of their first two parameters) at 44.1 and 192 kHz, the base against this commit: identical
for who in base head; do
    nb="$TOOLS/nativebench"; [[ $who == head ]] || nb="$BASE_TOOLS/nativebench"
    timeout 1200 "$nb" --only "chorus,pitch shift" --kinds fx --rates 44100,192000 --blocks 512 --hashes "$OUT/hash-$who.txt" > "$OUT/hash-$who.log" 2>&1
    echo "hashes $who exit $? ($(wc -l < "$OUT/hash-$who.txt" 2> /dev/null || echo 0) lines)"
done
if [[ -s "$OUT/hash-base.txt" ]] && cmp -s "$OUT/hash-base.txt" "$OUT/hash-head.txt"; then echo "ok   the sound is 0.1.35.1's, bit for bit ($(wc -l < "$OUT/hash-head.txt") rows)"
else echo "FAIL the sound differs from 0.1.35.1 (or was not hashed)"; diff "$OUT/hash-base.txt" "$OUT/hash-head.txt" | head -20; rc=1; fi
# 2. ASan: the head, then the same source with no guard samples (only Effects.cpp is built again)
src="$TMPDIR/src"; rm -rf "$src"; mkdir -p "$src"
cp -r src tools tests scripts third_party CMakeLists.txt "$src/"
rate=$(python3 -c "import math; print(repr(math.nextafter(192000.0, 1e9)))")
for who in head noguard; do
    if [[ $who == noguard ]]; then
        sed -i 's/static constexpr std::size_t guardSamples = 2;/static constexpr std::size_t guardSamples = 0;/' "$src/src/core/Effects.cpp"
        [[ $(grep -c "guardSamples = 0;" "$src/src/core/Effects.cpp") == 2 ]] || { echo "FAIL the guard could not be taken out"; rc=1; break; }
    fi
    ( cd "$src" && LYNX_FUZZ_BUILD_ONLY=1 JOBS=4 bash scripts/fxfuzz-asan.sh > "$OUT/asan-build-$who.log" 2>&1 ); b=$?
    echo "fxfuzz ASan build ($who) exit $b"
    [[ $b == 0 ]] || { tail -n 30 "$OUT/asan-build-$who.log"; rc=1; break; }
    # Chorus (kind 8) with Depth 0: 12 ms = 2304 + 4.5e-13 samples, the read at write 2304 rounds up to 9604, the length;
    # Pitch shift (kind 13) at 0 semitones with Window 0 (20 ms): head B's delay 1921 + 2.3e-13, at write 1921 it rounds
    # up to 24968, the length
    for fx in "8:Chorus:[0]=0.45 [1]=0 [2]=1 [3]=0" "13:Pitch shift:[0]=0.5 [1]=0.5 [2]=1 [3]=0"; do
        kind=${fx%%:*}; rest=${fx#*:}; name=${rest%%:*}; params=${rest#*:}
        ASAN_OPTIONS=detect_leaks=0 timeout 900 "$src/build-asan/fxfuzz" --replay "$kind" "$rate" "$params" > "$OUT/asan-$who-$kind.txt" 2>&1; e=$?
        over=$(grep -c "heap-buffer-overflow" "$OUT/asan-$who-$kind.txt")
        echo "replay $name at $rate Hz ($who): exit $e, heap-buffer-overflow reports $over"
        if [[ $who == head ]]; then [[ $e == 0 && $over == 0 ]] || { echo "FAIL the head reads outside $name's line"; rc=1; }
        else [[ $over -ge 1 ]] || { echo "FAIL without guard samples ASan sees nothing in $name: the case is not reached"; rc=1; }; fi
    done
done
[[ $rc == 0 ]] && echo "chorusperf192f.sh: OK"
exit $rc
