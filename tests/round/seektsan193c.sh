#!/usr/bin/env bash
# Round 193c: the song position with no audio callback running, under stress, on a ThreadSanitizer build of this tree
# (src/SeekStress193cCheck.inc: a stand-in device that starts, stops and holds blocks for 300-600 ms while the engine's 30 Hz
# timer and position requests run). Red: any ThreadSanitizer report, or a lost / overwritten position (seekstress193c=FAILED).
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$root" || exit 1
CC=clang CXX=clang++ SAN=thread BUILD="$root/build-tsan" NOBUILD=1 scripts/build-sanitize.sh -DLYNX_BUILD_TESTS=OFF > "$OUT/configure.log" 2>&1 || { tail -30 "$OUT/configure.log"; exit 1; }
(while sleep 300; do grep -o '^\[[0-9/]*\]' "$OUT/build.log" | tail -1; done) & beat=$!
cmake --build "$root/build-tsan" -j 4 --target LYNX > "$OUT/build.log" 2>&1; built=$?
kill "$beat"
[[ $built == 0 ]] || { grep -m 20 'error' "$OUT/build.log"; tail -5 "$OUT/build.log"; exit 1; }
app="$(find "$root/build-tsan/LYNX_artefacts" -name LYNX -type f -perm -u+x | head -1)"
mkdir -p "$OUT/tsan"
TSAN_OPTIONS="halt_on_error=0:exitcode=0:second_deadlock_stack=1:history_size=4:external_symbolizer_path=$(command -v llvm-symbolizer || ls /usr/bin/llvm-symbolizer-* | tail -1)" \
    timeout 1800 "$app" --seekstress193ctest "$OUT/tsan/report.txt" 60 > "$OUT/tsan/log.txt" 2>&1
echo "tsan: exit $?" | tee -a "$OUT/summary.txt"
cat "$OUT/tsan/report.txt" 2> /dev/null | tee -a "$OUT/summary.txt"
python3 - "$OUT/tsan/log.txt" "$OUT/tsan/report.txt" "$OUT" << 'P'
import collections, re, sys
text = open(sys.argv[1], errors="replace").read()
try:
    report = open(sys.argv[2], errors="replace").read()
except OSError:
    report = ""
reports = re.findall(r"WARNING: ThreadSanitizer: .*?\n(?:={18}|SUMMARY[^\n]*)", text, re.S)
engine = [r for r in reports if re.search(r"src/engine/AudioEngine|SeekStress193c|rtPatternPass|takePositionRequests|applyPositionRequests", r)]
print(f"tsan: {len(reports)} reports, {len(engine)} with the engine's position code in a stack")
for line, n in collections.Counter(re.findall(r"SUMMARY: ThreadSanitizer: ([^\n]*)", text)).most_common(40):
    print(n, line[:220])
open(sys.argv[3] + "/reports.txt", "w").write("\n\n".join(reports))
ok = "seekstress193c=OK" in report
print("stress: " + ("OK" if ok else "FAILED or did not finish"))
sys.exit(0 if ok and not reports else 1)
P
