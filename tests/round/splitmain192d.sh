#!/usr/bin/env bash
# Round 192d, for the plan to split src/Main.cpp into units: memory and time of a unit (tests/round/splitmain192d.py), clang on Linux.
set -uo pipefail
sudo apt-get install -y -q clang-18 time > /dev/null || exit 2
w="$(mktemp -d "$PWD/build-split.XXXX")"
curl -fsSL -o "$w/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz && mkdir "$w/juce" && tar xzf "$w/juce.tar.gz" -C "$w/juce" --strip-components 1 || exit 2
cmake -S . -B "$w/b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_JUCE="$w/juce" -DLYNX_LTO=OFF \
    -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 -DCMAKE_EXPORT_COMPILE_COMMANDS=ON > "$w/cmake.log" 2>&1 || { tail -n 20 "$w/cmake.log"; exit 2; }
c="$(python3 - "$w/b/compile_commands.json" << 'P'
import json, sys
print(next(e["command"] for e in json.load(open(sys.argv[1])) if e["file"].endswith("src/Main.cpp") and "LYNX.dir" in e["command"]))
P
)"
bad=0
for u in "1 -1" "1 0" "4 0" "4 1" "8 0" "8 1" "8 5" "12 0" "12 1" "12 7"; do
    read -r n k <<< "$u"
    python3 -I tests/round/splitmain192d.py "$n" "$k" src/MainUnit192d.cpp
    (cd "$w/b" && /usr/bin/time -f "[$n $k] %M KB, %e s" bash -c "exec ${c//src\/Main.cpp/src/MainUnit192d.cpp}" > "$w/log" 2>&1) || bad=1
    grep -E " KB, |error" "$w/log" | tail -n 4
    size "$w"/b/CMakeFiles/LYNX.dir/src/MainUnit192d.cpp.o | tail -n 1
done
exit $bad
