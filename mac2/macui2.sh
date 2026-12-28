#!/bin/bash
# Round 193d, throw-away: the released 0.1.35.1 against this build on a real Mac, real keys and clicks.
#   wheel:   Settings › General just opened by command + comma; the wheel turned (3 lines down) at the page's left margin,
#            then at its middle, then at its middle again, each time from the page's top; did the page move? (Linux: every
#            point of a 7 x 8 grid scrolls; the earlier Mac row turned the middle FIRST and it stood still)
#   welcome: a fresh profile, `open -a LYNX.app song.lynx` (the file comes by Apple event, as a double click): is the
#            welcome card over the project? (the start-up trace and the picture); then a plain start: the card
# macui2.sh <this build's app>
set -u; export LC_ALL=en_US.UTF-8; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/macui2.log") 2>&1
sw_vers; fetch 0.1.35.1; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
setwin() { "$W/box" list | sed -n 's/.*layer 0 on screen  *\(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\) "Settings".*/\1 \2 \3 \4/p' | head -1; }
wheel() { # <name> <app>
  local name=$1 d="$out/wheel-$1" n where x y k; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; mkdir -p "$S"; ditto "$2" "$A"; cp mac2/profile/* "$S/"
  printf '0 25 1024 700\n' > "$S/main-window.txt"
  /usr/bin/open -n "$A" --args --demo; sleep 25; /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 2
  "$W/box" key 53; sleep 2
  "$W/box" key 43 cmd; sleep 3
  local st; st=$(setwin); if [ -z "$st" ]; then echo "RESULT wheel $name: Settings did not open"; stop; return; fi
  set -- $st; local r="$(( $1 + 20 )),$(( $2 + 90 )),$(( $3 - 60 )),$(( $4 - 170 ))" margin="$(( $1 + 40 ))" middle="$(( $1 + $3 / 2 ))" y=$(( $2 + $4 / 2 ))
  screencapture -x "$d/0-opened.png"
  k=0
  for where in margin middle middle-again; do
    k=$(( k + 1 ))
    if [ $where = margin ]; then x=$margin; else x=$middle; fi
    # (from the page's top: ten turns up first, at the same place; then the picture, then three turns down)
    for i in 1 2 3 4 5 6 7 8 9 10; do "$W/box" scroll $x $y 5; done; sleep 0.8
    screencapture -x -R "$r" "$d/$k-$where-a.png"
    for i in 1 2 3; do "$W/box" scroll $x $y -5; done; sleep 1
    screencapture -x -R "$r" "$d/$k-$where-b.png"
    cmp -s "$d/$k-$where-a.png" "$d/$k-$where-b.png" && echo "RESULT wheel $name $k $where: still" || echo "RESULT wheel $name $k $where: moved"
  done
  screencapture -x "$d/9-end.png"
  stop
}
welcome() { # <name> <app>
  local name=$1 d="$out/welcome-$1"; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; ditto "$2" "$A" # (a fresh profile: no settings folder at all)
  cp mac2/song.lynx "$W/song193d.lynx"
  /usr/bin/open -a "$A" "$W/song193d.lynx"; sleep 30; screencapture -x "$d/1-with-file.png"
  echo "-- trace:"; grep -a 'after the window' "$S/startup.log" 2>/dev/null | sed 's/^/  /'
  local m; m=$(grep -ao 'after the window: welcome card[^"]*\|after the window: setup wizard shown' "$S/startup.log" 2>/dev/null | tail -1)
  echo "RESULT welcome $name with the file: ${m:-no card mark} | windows: $("$W/box" list | grep -o '"[^"]*"' | tr '\n' ' ')"
  stop; : > "$S/startup.log" 2>/dev/null
  /usr/bin/open -a "$A"; sleep 30; screencapture -x "$d/2-plain.png"
  m=$(grep -ao 'after the window: welcome card[^"]*\|after the window: setup wizard shown' "$S/startup.log" 2>/dev/null | tail -1)
  echo "RESULT welcome $name plain start after it: ${m:-no card mark}"
  stop
}
wheel 0.1.35.1 "$W/0.1.35.1.app"; wheel this-build "$1"
welcome 0.1.35.1 "$W/0.1.35.1.app"; welcome this-build "$1"
# #322 and #598 again (the hint bar in Pattern and Simple at 1024 and 820 px; the Chord helper from the Mac menu bar)
bash mac2/macui.sh "$1"
echo; echo "== all"; grep '^RESULT' "$out/macui2.log"
