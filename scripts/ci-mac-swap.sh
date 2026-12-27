#!/bin/bash
# The macOS in-place update on a real Mac (issue #441, round 193d): this checkout's swap script (src/core/MacUpdateSwap.h) and
# the way LYNX starts it (src/platform/DetachedProcess.h), the real /usr/bin/open and the packaged app as the new version.
# The old version is a stand-in: a bundle with LYNX's name and identifier whose program does what LYNX does at "Restart now":
# it writes the script, starts it, and ends. It is opened the way the Finder opens an app, so macOS cleans up after it: that is
# what 0.1.35's script did not survive, and what no run from a shell shows. Once without and once with a project (a path with
# a space, a quote and an umlaut), and once with 0.1.35's way of starting, which has to fail as it did (else the check says so).
# tests/Issues190xmUiTests.inc runs the same script on Linux with stand-ins.
#
#   scripts/ci-mac-swap.sh <the dmg, or a LYNX.app> <folder for the logs>        green: "macswap=OK"
#
# Needs a Mac with a logged-in session (GitHub's have one). Ends only the LYNX processes of its own test folder.
# <name>.ps in the log folder: every 0.1 s, the processes of the stand-in's group and the script.
set -u
src=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); repo=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d "${RUNNER_TEMP:-/tmp}/macswap.XXXXXX") || exit 2
W=$(cd "$W" && pwd -P)
if [ -d "$src" ]; then ditto "$src" "$W/new.app"; else
  mkdir "$W/dmg" && hdiutil attach -nobrowse -readonly -mountpoint "$W/dmg" "$src" >/dev/null || { echo "macswap=FAIL the dmg does not open"; exit 1; }
  ditto "$W/dmg/LYNX.app" "$W/new.app"; hdiutil detach "$W/dmg" >/dev/null
fi
cat > "$W/old.cpp" <<'CPP'
// <way: detached | child> <target> <project> <log> <result> <script>
#include "core/MacUpdateSwap.h"
#include "platform/DetachedProcess.h"
#include <cstdio>
int main (int, char** v)
{
    ::sleep (3);
    lynx::macupdate::SwapPlan p;
    p.pid = (std::uint32_t) ::getpid();
    p.target = v[2]; p.staged = lynx::macupdate::stagedPathFor (p.target); p.project = v[3]; p.log = v[4]; p.result = v[5];
    if (auto* f = std::fopen (v[6], "w")) { std::fputs (lynx::macupdate::swapScript (p).c_str(), f); std::fclose (f); }
    if (auto* f = std::fopen (v[5], "w")) { std::fprintf (f, "%s\n", lynx::macupdate::swapNotBegun); std::fclose (f); }
    if (std::string (v[1]) == "detached") lynx::platform::startDetached ({ "/bin/sh", v[6] });
    else if (::fork() == 0) { ::execl ("/bin/sh", "/bin/sh", v[6], (char*) nullptr); ::_exit (127); } // (juce::ChildProcess)
    ::usleep (100000); // (LYNX took about 0.1 s to quit)
}
CPP
old="$W/old.app"; mkdir -p "$old/Contents/MacOS"
c++ -std=c++20 -I"$repo/src" -o "$old/Contents/MacOS/LYNX" "$W/old.cpp" || { echo "macswap=FAIL the stand-in does not compile"; exit 1; }
cat > "$old/Contents/Info.plist" <<'XML'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>LYNX</string><key>CFBundleIdentifier</key><string>com.ka1-s.lynx</string>
<key>CFBundlePackageType</key><string>APPL</string><key>CFBundleShortVersionString</key><string>0.0.1</string></dict></plist>
XML
codesign --force --sign - "$old" 2>/dev/null

pids() { ps -axwwo pid=,command= | while read -r p c; do case "$c" in "$T/Contents/MacOS/LYNX"*) echo "$p";; esac; done; }
end() { local p; for p in $(pids); do kill -9 "$p" 2>/dev/null; done; sleep 1; }
bad=0
one() { # <name> <detached | child> <project or "">
  local name=$1 way=$2 project=$3 pid new k watcher log="$out/$1.log" result="$out/$1.result" sh="$out/$1.sh"
  T="$W/$name app/LYNX.app"; mkdir -p "$W/$name app"
  ditto "$old" "$T"; ditto "$W/new.app" "$T.update"
  rm -f "$log" "$result"
  echo "== $name"
  /usr/bin/open -n "$T" --args "$way" "$T" "$project" "$log" "$result" "$sh"; echo "  open for the old one: $?"
  for k in $(seq 50); do pid=$(pids | head -1); [ -n "$pid" ] && break; sleep 0.1; done
  if [ -z "$pid" ]; then echo "  FAIL the stand-in does not start"; bad=1; return; fi
  ( for k in $(seq 100); do echo "-- $(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
      ps -axwwo pid=,ppid=,pgid=,stat=,command= | awk -v g="$pid" -v s="$sh" '($3 == g || index($0, s)) && !/awk/'; sleep 0.1; done > "$out/$name.ps" ) & watcher=$!
  for k in $(seq 90); do
    if [ -n "$(pids)" ] && [ "$(pids | head -1)" != "$pid" ] && grep -q 'LYNX runs' "$log" 2>/dev/null; then break; fi
    [ "$way" = child ] && [ "$k" -ge 25 ] && break
    sleep 1
  done
  wait "$watcher"
  sed 's/^/  | /' "$log" 2>/dev/null
  new=$(pids); ps -axwwo pid=,command= | grep -F "$T/" | grep -v grep | sed 's/^/  /'
  if [ "$way" = child ]; then
    if [ -d "$T.update" ] && [ -z "$new" ] && grep -q '^not-swapped' "$result"; then echo "  ok   0.1.35's way fails here as it did, and the next start is told"
    else echo "::warning::macswap: 0.1.35's way of starting the script worked here: this run doesn't show that the new way is needed"; fi
    end; return
  fi
  if cmp -s "$T/Contents/Info.plist" "$W/new.app/Contents/Info.plist" && [ ! -e "$T.update" ]; then echo "  ok   the new app is in place"; else echo "  FAIL the new app is not in place"; bad=1; fi
  if [ -n "$new" ] && [ "$new" != "$pid" ]; then echo "  ok   LYNX is back (process $(echo $new))"; else echo "  FAIL LYNX is not back"; bad=1; fi
  if [ -e "$result" ]; then echo "  FAIL it left a message: $(cat "$result")"; bad=1; fi
  if grep -q 'try 1: exit code 0' "$log" && ! grep -q 'try 2' "$log"; then echo "  the first open did it"; else echo "::warning::macswap $name: the first open did not bring LYNX back"; fi
  screencapture -x "$out/$name.png" 2>/dev/null || true
  end
}
one as-in-0.1.35 child ""
one plain detached ""
printf '{}' > "$W/My 'song' ü.lynx"
one project detached "$W/My 'song' ü.lynx"
rm -rf "${W:?}"
if [ $bad = 0 ]; then echo "macswap=OK"; else echo "macswap=FAIL"; fi
exit $bad
