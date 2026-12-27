#!/usr/bin/env bash
# Round 193c: the changed app files compiled by clang (macOS' and Windows' rules), and a deliberate error that must be found.
# Each file is asked for by the target it belongs to (the app or the core library). CLANG193C_FILES: only these, for a try.
set -uo pipefail
w="$TMPDIR/clang"; mkdir -p "$w/juce"; clang++ --version | head -n 1
curl -fsSL -o "$w/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz || exit 2
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $w/juce.tar.gz" | sha256sum -c - || exit 2
tar xzf "$w/juce.tar.gz" -C "$w/juce" --strip-components 1
cmake -S . -B "$w/b" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS_DEBUG="-O0 -Werror=c++11-narrowing" -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DLYNX_LTO=OFF -DFETCHCONTENT_SOURCE_DIR_JUCE="$w/juce" > "$OUT/cmake.log" 2>&1 || { tail -n 30 "$OUT/cmake.log"; exit 2; }
rc=0; ninja -C "$w/b" -t targets all > "$OUT/targets.txt"
for f in ${CLANG193C_FILES:-src/Main.cpp src/core/MissingFiles.cpp src/engine/ProjectFile.cpp src/ui/MainComponent.cpp src/ui/VideoMedia.cpp src/ui/VideoTracks.cpp src/ui/VideoPlayerView.cpp src/ui/ExportDialog.cpp src/core/VideoPlayer.cpp src/engine/AudioEngine.cpp src/engine/VideoWriter.cpp}; do
    o="$(grep -oE "^CMakeFiles/[A-Za-z_]+\.dir/$f\.o" "$OUT/targets.txt" | sort -u | head -n 1)"; [[ -n "$o" ]] || { echo "NO TARGET builds $f"; rc=1; continue; }
    if cmake --build "$w/b" --target "$o" -- -j 2 > "$OUT/clang.log" 2>&1; then echo "clean $f ($(cut -d/ -f2 <<< "$o"), $(stat -c %s "$w/b/$o") bytes)"; else echo "ERRORS $f"; grep -A3 "error" "$OUT/clang.log" | head -n 20; rc=1; fi
done
echo 'int lynxCanary = notDeclaredHere;' >> src/ui/VideoMedia.cpp
cmake --build "$w/b" --target CMakeFiles/LYNX.dir/src/ui/VideoMedia.cpp.o > "$OUT/canary.log" 2>&1 && { echo "CANARY NOT FOUND: this check proves nothing"; rc=1; } || { grep -q notDeclaredHere "$OUT/canary.log" && echo "canary found" || { echo "canary failed for another reason"; tail "$OUT/canary.log"; rc=1; }; }
exit $rc
