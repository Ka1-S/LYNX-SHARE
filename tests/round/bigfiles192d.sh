#!/usr/bin/env bash
# Round 192d: memory and time clang needs for LYNX's biggest files. GitHub's Macs have 7 GB: Main.cpp and MainComponent.cpp side by
# side took 75 of the 82 minutes of an app build with 97 % cache hits (Tests 51925374291).
set -uo pipefail
sudo apt-get install -y -q clang-18 time > /dev/null || exit 2
w="$(mktemp -d "$PWD/build-big.XXXX")"
curl -fsSL -o "$w/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz && mkdir "$w/juce" && tar xzf "$w/juce.tar.gz" -C "$w/juce" --strip-components 1 || exit 2
cmake -S . -B "$w/b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_JUCE="$w/juce" -DLYNX_LTO=OFF \
    -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 -DCMAKE_EXPORT_COMPILE_COMMANDS=ON > "$w/cmake.log" 2>&1 || { tail -n 20 "$w/cmake.log"; exit 2; }
one() { # <file> <extra flags>
    local c; c="$(python3 - "$w/b/compile_commands.json" "$1" << 'P'
import json, sys
print(next(e["command"] for e in json.load(open(sys.argv[1])) if e["file"].endswith(sys.argv[2]) and "LYNX.dir" in e["command"]))
P
)"
    (cd "$w/b" && /usr/bin/time -f "$1 [$2]: %M KB, %e s" bash -c "exec $c $2" 2>&1 | grep -E " KB, |error" | tail -n 3)
}
one src/Main.cpp ""
one src/ui/MainComponent.cpp ""
one src/ui/PianoRollComponent.cpp ""
one src/ui/ChannelRackComponent.cpp ""
one src/Main.cpp "-O1"
one src/Main.cpp "-fsyntax-only"
