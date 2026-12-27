#!/usr/bin/env bash
# Round 193a (#568): the JSFX display test on a ThreadSanitizer build. Red: a report that names LYNX's own JSFX sources.
# (A script's own memory is shared by its display and its sound without a lock, as in REAPER: EEL2's code does that.)
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$root" || exit 1
CC=clang CXX=clang++ SAN=thread BUILD="$root/build-tsan" NOBUILD=1 scripts/build-sanitize.sh -DLYNX_BUILD_TESTS=OFF -DLYNX_JSFX_TEST_HOOKS=ON > "$OUT/configure.log" 2>&1 || { tail -30 "$OUT/configure.log"; exit 1; }
(while sleep 300; do grep -o '^\[[0-9/]*\]' "$OUT/build.log" | tail -1; done) & beat=$!
cmake --build "$root/build-tsan" -j 4 --target LYNX > "$OUT/build.log" 2>&1; built=$?
kill "$beat"
[[ $built == 0 ]] || { grep -m 20 'error' "$OUT/build.log"; tail -5 "$OUT/build.log"; exit 1; }
app="$(find "$root/build-tsan/LYNX_artefacts" -name LYNX -type f -perm -u+x | head -1)"
mkdir -p "$OUT/tsan"
TSAN_OPTIONS="halt_on_error=0:exitcode=0:second_deadlock_stack=1:history_size=4:external_symbolizer_path=$(command -v llvm-symbolizer || ls /usr/bin/llvm-symbolizer-* | tail -1)" \
    timeout 1800 "$app" --jsfxtest "$OUT/tsan" > "$OUT/tsan/log.txt" 2>&1
echo "tsan: exit $? $(cat "$OUT/tsan/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
python3 - "$OUT/tsan/log.txt" "$OUT" << 'P'
import collections, re, sys
text = open(sys.argv[1], errors="replace").read()
reports = re.findall(r"WARNING: ThreadSanitizer: .*?\n(?:={18}|SUMMARY[^\n]*)", text, re.S)
own = [r for r in reports if re.search(r"src/(ui|engine|core)/\w*Jsfx", r)]
# (only the test's own look at a script's variable, Script::var in JsfxDisplayTest.cpp, as one of the two accesses; the same memory
# read or written from anywhere else stays a race)
access = r"(?:Read|Write|Previous read|Previous write|Atomic \w+|Previous atomic \w+) of size \d+ at [^\n]*\n"
looks = [r for r in own if re.search(access + r"\s*#0 ysfx_read_var [^\n]*\n\s*#1 lynx::\(anonymous namespace\)::Script::var\(char const\*\) const [^\n]*/src/ui/JsfxDisplayTest\.cpp:\d+", r)]
own = [r for r in own if r not in looks]
print(f"tsan: {len(looks)} where the test reads a script's variable while it draws")
print(f"tsan: {len(reports)} reports, {len(own)} with LYNX's JSFX sources in a stack")
for line, n in collections.Counter(m for m in re.findall(r"SUMMARY: ThreadSanitizer: ([^\n]*)", text)).most_common(40): print(n, line[:220])
open(sys.argv[2] + "/own.txt", "w").write("\n\n".join(own))
sys.exit(1 if own or not re.search("jsfx190pj=OK|OK", text) else 0)
P
