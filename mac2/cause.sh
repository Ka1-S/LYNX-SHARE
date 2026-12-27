#!/bin/bash
# What ends 0.1.35's swap script, and does a session of its own help? (issue #441, throw-away)
set -u; TRACE=1; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/cause.log") 2>&1
sw_vers; uname -m; echo "session: $(launchctl managername)"
fetch 0.1.35; fetch 0.1.35.1
clang -dynamiclib -arch arm64 -o "$W/way.dylib" mac2/way.c || exit 1; codesign --force --sign - "$W/way.dylib"
serve
echo; echo "=== the released 0.1.35, untouched"
route released "$W/0.1.35.app" "" "" gone
for w in as-is session group orphan; do [ $SECONDS -gt 840 ] && { echo "no time for $w"; continue; }; echo; echo "=== the released 0.1.35, its script started this way: $w"; WAY=$w route "way-$w" "$W/0.1.35.app" "" "" back; done
echo; grep '^RESULT' "$out/cause.log"
exit 0
