#!/usr/bin/env bash
# Round 193a (#380): MIDI controllers in the real window (src/Round193aCtrlCheck.inc) on a ThreadSanitizer build: pads are played on
# threads of their own while the sound runs, the project is edited and other projects are loaded.
# Red: a report with a part of the controllers' way in either stack, or a red line of the Fire's (the other lines have time limits
# this slow build may miss).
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
    timeout 2400 "$app" --round193actrltest "$OUT/tsan/report.txt" > "$OUT/tsan/log.txt" 2>&1
echo "tsan: exit $?" | tee -a "$OUT/summary.txt"
grep -E '^FAIL|Fire|^result' "$OUT/tsan/report.txt" | tee -a "$OUT/summary.txt"
python3 - "$OUT/tsan/log.txt" "$OUT" << 'P'
import collections, re, sys
text = open(sys.argv[1], errors="replace").read()
reports = re.findall(r"WARNING: ThreadSanitizer: .*?\n(?:={18}|SUMMARY[^\n]*)", text, re.S)
way = r"FirePads|ControllerSession|ControllerIo|ControllerBridge|ControllerOutbox|AkaiFire|PadKeys|playPad|handleMidiInput|injectMidiInput|LiveEventQueue|SpscQueue|HeldNotes|logPlayedNote|ScoreLog"
own = [r for r in reports if re.search(way, r)]
print(f"tsan: {len(reports)} reports, {len(own)} on the controllers' way in")
for line, n in collections.Counter(re.findall(r"SUMMARY: ThreadSanitizer: ([^\n]*)", text)).most_common(40): print(n, line[:220])
open(sys.argv[2] + "/own.txt", "w").write("\n\n".join(own))
report = open(sys.argv[2] + "/tsan/report.txt", errors="replace").read()
ran = "nothing hangs" in report and "result=" in report
print("tsan: the check " + ("ran to its end" if ran else "did NOT run to its end"))
sys.exit(1 if own or not ran or re.search(r"^FAIL Fire", report, re.M) else 0)
P
