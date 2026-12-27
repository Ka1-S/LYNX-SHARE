#!/bin/bash
# What ends 0.1.35's swap script, and does a session of its own help? (issue #441, throw-away)
set -u; TRACE=1; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/cause.log") 2>&1
sw_vers; uname -m; echo "session: $(launchctl managername)"
fetch 0.1.35; fetch 0.1.35.1
clang -dynamiclib -arch arm64 -arch arm64e -arch x86_64 -o "$W/way.dylib" mac2/way.c || clang -dynamiclib -arch arm64 -o "$W/way.dylib" mac2/way.c || exit 1; codesign --force --sign - "$W/way.dylib"
clang++ -std=c++20 -o "$W/diag" mac2/diag.cpp || exit 1
serve
echo; echo "=== the released 0.1.35, untouched: the system calls of its shell"
SYS=1 route released "$W/0.1.35.app" "" "" gone
echo; echo "=== the released 0.1.35: what it hands on to the script, and one thing changed at a time"
WAY=diag route diag "$W/0.1.35.app" "" "" gone
echo; grep '^RESULT' "$out/cause.log"
exit 0
