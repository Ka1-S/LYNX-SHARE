#!/bin/bash
# The whole way with this checkout's build as the old version (issue #441, throw-away): route.sh <green app> <red app>
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
fetch 0.1.35.1
for a in "$1" "$2"; do /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$a/Contents/Info.plist"; codesign --force --deep --sign - "$a"; done
cp mac2/song.lynx "$HOME/My 'song' ü.lynx"
route red "$2" "" "" gone
for i in 1 2 3; do route "green$i" "$1" "$HOME/My 'song' ü.lynx" "" back; done
route unsaved "$1" "$HOME/My 'song' ü.lynx" dirty back
stop; echo; grep '^RESULT' "$out/route.log"
[ "$(grep -c '^RESULT.*LYNX is back' "$out/route.log")" = 4 ] && grep -q '^RESULT red: not replaced' "$out/route.log"
