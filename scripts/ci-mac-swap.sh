#!/bin/bash
# The macOS in-place update on a real Mac (issue #441, round 193d): the swap script of this checkout (src/core/MacUpdateSwap.h),
# the real /usr/bin/open and the packaged app. LYNX runs, the script waits beside it, LYNX ends, the bundles are swapped, and LYNX
# has to be back by itself: once without and once with a project (a path with a space, a quote and an umlaut).
# tests/Issues190xmUiTests.inc runs the same script on Linux with stand-ins; whether macOS opens the new app shows only here.
#
#   scripts/ci-mac-swap.sh <the dmg, or a LYNX.app> <folder for the logs>        green: "macswap=OK"
#
# Needs a Mac with a logged-in session (GitHub's have one). Ends only the LYNX processes of its own test folder.
set -u
src=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); repo=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d "${RUNNER_TEMP:-/tmp}/macswap.XXXXXX") || exit 2
W=$(cd "$W" && pwd -P)
if [ -d "$src" ]; then ditto "$src" "$W/new.app"; else
  mkdir "$W/dmg" && hdiutil attach -nobrowse -readonly -mountpoint "$W/dmg" "$src" >/dev/null || { echo "macswap=FAIL the dmg does not open"; exit 1; }
  ditto "$W/dmg/LYNX.app" "$W/new.app"; hdiutil detach "$W/dmg" >/dev/null
fi
cat > "$W/gen.cpp" <<'CPP'
#include "core/MacUpdateSwap.h"
#include <cstdio>
#include <cstdlib>
int main (int, char** v)
{
    lynx::macupdate::SwapPlan p;
    p.pid = (std::uint32_t) std::atoi (v[1]);
    p.staged = v[2]; p.target = v[3]; p.project = v[4]; p.log = v[5]; p.result = v[6];
    std::fputs (lynx::macupdate::swapScript (p).c_str(), stdout);
}
CPP
c++ -std=c++20 -I"$repo/src" -o "$W/gen" "$W/gen.cpp" || { echo "macswap=FAIL the script's generator does not compile"; exit 1; }

pids() { ps -axwwo pid=,command= | while read -r p c; do case "$c" in "$T/Contents/MacOS/LYNX"*) echo "$p";; esac; done; }
end() { local p; for p in $(pids); do kill -9 "$p" 2>/dev/null; done; sleep 1; }
bad=0
one() { # <name> <project or "">
  local name=$1 project=$2 old new log="$out/$1.log" result="$out/$1.result" k
  T="$W/$name app/LYNX.app"; mkdir -p "$W/$name app"
  ditto "$W/new.app" "$T"; ditto "$W/new.app" "$T.update"; touch "$T.update/Contents/swapped-in"
  rm -f "$log" "$result"
  echo "== $name"
  /usr/bin/open -n "$T" || echo "open for the old one: $?"
  for k in $(seq 60); do old=$(pids | head -1); [ -n "$old" ] && break; sleep 1; done
  if [ -z "$old" ]; then echo "  FAIL the old LYNX does not start"; bad=1; return; fi
  sleep 10
  "$W/gen" "$old" "$T.update" "$T" "$project" "$log" "$result" > "$W/$name.sh"
  /bin/sh "$W/$name.sh" & local script=$!
  sleep 2; kill "$old"; sleep 5; kill -9 "$old" 2>/dev/null
  wait "$script"; echo "  the script's exit code: $?"
  sed 's/^/  | /' "$log"
  new=$(pids); ps -axwwo pid=,command= | grep -F "$T/" | grep -v grep | sed 's/^/  /'
  if [ -f "$T/Contents/swapped-in" ]; then echo "  ok   the new app is in place"; else echo "  FAIL the new app is not in place"; bad=1; fi
  if [ -n "$new" ] && [ "$new" != "$old" ]; then echo "  ok   LYNX is back (process $(echo $new))"; else echo "  FAIL LYNX is not back"; bad=1; fi
  if [ "$(echo "$new" | grep -c .)" -gt 1 ]; then echo "  FAIL more than one LYNX"; bad=1; fi
  if [ -s "$result" ]; then echo "  FAIL it left a message: $(cat "$result")"; bad=1; fi
  # how many tries it took is worth seeing: 0.1.35 asked once and did not look (#441)
  if grep -q 'try 1: exit code 0' "$log" && ! grep -q 'try 2' "$log"; then echo "  the first open did it"; else echo "::warning::macswap $name: the first open did not bring LYNX back"; fi
  screencapture -x "$out/$name.png" 2>/dev/null || true
  end
}
one plain ""
printf '{}' > "$W/My 'song' ü.lynx"
one project "$W/My 'song' ü.lynx"
rm -rf "${W:?}"
if [ $bad = 0 ]; then echo "macswap=OK"; else echo "macswap=FAIL"; fi
exit $bad
