#!/bin/bash
# What ends 0.1.35's swap script, and does a session of its own help? (issue #441, throw-away)
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/cause.log") 2>&1
sw_vers; uname -m; echo "session: $(launchctl managername)"
fetch 0.1.35; fetch 0.1.35.1
echo; echo "=== a small app that starts the script both ways"
bash scripts/ci-mac-swap.sh "$W/0.1.35.1.dmg" "$out/small"
for n in as-in-0.1.35 plain; do echo "-- the group of $n (first seen, last seen, pid ppid pgid ...)"
  awk '/^-- /{t=$2; next} {if (!($0 in a)) {a[$0]=t; o[++n]=$0} z[$0]=t} END {for (i=1;i<=n;i++) print a[o[i]], z[o[i]], o[i]}' "$out/small/$n.ps" | cut -c1-200; done
echo; echo "=== the released 0.1.35"
route released "$W/0.1.35.app" "" "" gone
echo; echo "=== LYNX's own 'restart' (platform::relaunchApp) opens the program inside the bundle: what does macOS make of it?"
stop; /usr/bin/open "$A/Contents/MacOS/LYNX"; echo "open: $?"; sleep 12; procs; ps -axo pid,ppid,command | grep '[T]erminal'; screencapture -x "$out/relaunch.png"; stop
exit 0
