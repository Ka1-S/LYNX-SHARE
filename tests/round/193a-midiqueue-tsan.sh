#!/usr/bin/env bash
# Round 193a: notes from the window and from a keyboard at once (src/MidiQueue193aCheck.inc) on a ThreadSanitizer build, twice: as
# the code is, where it has to be clean, and without the lock in AudioEngine::injectMidiInput (0.1.35.1's way), where it has to report
# a race between that function and the MIDI thread's. Green only when both are so.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$root" || exit 1
CC=clang CXX=clang++ SAN=thread BUILD="$root/build-tsan" NOBUILD=1 scripts/build-sanitize.sh -DLYNX_BUILD_TESTS=OFF > "$OUT/configure.log" 2>&1 || { tail -30 "$OUT/configure.log"; exit 1; }
symbols="$(command -v llvm-symbolizer || ls /usr/bin/llvm-symbolizer-* | tail -1)"
# <name>: build what stands here and run the check
build_and_run() {
    (while sleep 300; do grep -o '^\[[0-9/]*\]' "$OUT/build-$1.log" | tail -1; done) & beat=$!
    cmake --build "$root/build-tsan" -j 4 --target LYNX > "$OUT/build-$1.log" 2>&1; built=$?
    kill "$beat"
    [[ $built == 0 ]] || { grep -m 20 'error' "$OUT/build-$1.log"; tail -5 "$OUT/build-$1.log"; return 1; }
    app="$(find "$root/build-tsan/LYNX_artefacts" -name LYNX -type f -perm -u+x | head -1)"
    TSAN_OPTIONS="halt_on_error=0:exitcode=0:second_deadlock_stack=1:history_size=4:external_symbolizer_path=$symbols" \
        timeout 1200 "$app" --midiqueue193atest "$OUT/$1.txt" > "$OUT/$1-tsan.txt" 2>&1
    echo "$1: exit $?"; cat "$OUT/$1.txt"
}
build_and_run fixed || exit 1
sed -i '/(inject: tests\/round\/193a-midiqueue-tsan.sh/d' src/engine/AudioEngine.cpp
[[ "$(git diff --numstat -- src/engine/AudioEngine.cpp | cut -f 1,2)" == "0	2" ]] || { echo "the lock's two lines were not found"; exit 1; }
build_and_run without-lock || exit 1
git checkout -- src/engine/AudioEngine.cpp
python3 - "$OUT" << 'P'
import re, sys
out = sys.argv[1]
def reports(name):
    text = open(f"{out}/{name}-tsan.txt", errors="replace").read()
    found = re.findall(r"WARNING: ThreadSanitizer: .*?\n(?:={18}|SUMMARY[^\n]*)", text, re.S)
    way = [r for r in found if re.search(r"handleMidiInput|injectMidiInput|SpscQueue|HeldNotes|LiveEventQueue|holdMidiLocks", r)]
    both = [r for r in way if "injectMidiInput" in r and "handleIncomingMidiMessage" in r and "data race" in r]
    print(f"tsan {name}: {len(found)} reports, {len(way)} on the MIDI way in, {len(both)} between the window's sender and the MIDI thread's")
    open(f"{out}/{name}-own.txt", "w").write("\n\n".join(way))
    return len(way), len(both)
fixed, without = reports("fixed"), reports("without-lock")
report = open(f"{out}/fixed.txt", errors="replace").read()
good = fixed[0] == 0 and without[1] > 0 and "result=OK" in report
print("RESULT", "OK: clean with the lock, red without it" if good else "FAIL")
sys.exit(0 if good else 1)
P
