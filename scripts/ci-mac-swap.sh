#!/bin/bash
# The macOS in-place update on a real Mac (issue #441, round 193d): this checkout's swap script (src/core/MacUpdateSwap.h) and
# the way LYNX starts it (src/platform/DetachedProcess.h), the real /usr/bin/open and the packaged app as the new version.
# The old version is a stand-in: a bundle with LYNX's name and identifier whose program does what LYNX does at "Restart now":
# it writes the script, starts it, waits for its first line, and ends. It is opened the way the Finder opens an app. Once without
# and once with a project (a path with a space, a quote and an umlaut). (0.1.35's fault did not show with a stand-in that wrote the
# script itself: LYNX had written it with Windows' line ends. Both use writeSwapScript now.)
# Then what must not leave a user without a LYNX that starts: an app folder with an umlaut (LYNX has to be found among the running
# programs), a new version that ends at once and a staged copy that is not whole: the old one is there and open, with the project.
# And another window of the same app that still runs: nothing is swapped under it (192d's reading), the window that quit comes back.
# A helper of the same app left behind by a session that crashed (here: a scan child) is no window: the update goes on.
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
if [ -d "$src" ]; then ditto "$src" "$W/new.app"; codesign --force --deep --sign - "$W/new.app"; else # (a build's app as a release has it: signed whole)
  mkdir "$W/dmg" && hdiutil attach -nobrowse -readonly -mountpoint "$W/dmg" "$src" >/dev/null || { echo "macswap=FAIL the dmg does not open"; exit 1; }
  ditto "$W/dmg/LYNX.app" "$W/new.app"; hdiutil detach "$W/dmg" >/dev/null
fi
cat > "$W/old.cpp" <<'CPP'
// <target> <project> <log> <result> <script>; opened again by the script (the project or nothing): notes that and stays
#include "core/MacUpdateSwap.h"
#include "platform/DetachedProcess.h"
#include <cstdio>
int main (int n, char** v)
{
    if (n < 6)
    {
        const std::string me = v[0];
        if (auto* f = std::fopen ((me.substr (0, me.rfind ("/LYNX.app/")) + "/reopened").c_str(), "w")) { std::fprintf (f, "%s\n", n > 1 ? v[1] : "no project"); std::fclose (f); }
        ::sleep (60);
        return 0;
    }
    ::sleep (3);
    lynx::macupdate::SwapPlan p;
    p.pid = (std::uint32_t) ::getpid();
    p.target = v[1]; p.staged = lynx::macupdate::stagedPathFor (p.target); p.project = v[2]; p.log = v[3]; p.result = v[4];
    if (! lynx::macupdate::writeSwapScript (v[5], p)) return 1;
    if (auto* f = std::fopen (v[4], "w")) { std::fprintf (f, "%s\n", lynx::macupdate::swapNotBegun); std::fclose (f); }
    if (lynx::platform::startDetached ({ "/bin/sh", v[5] }, p.log) < 0) return 1;
    for (int i = 0; i < 100; ++i)
    {
        if (lynx::macupdate::scriptWaits (p.log, 0, p.pid)) return 0;
        ::usleep (20000);
    }
    return 2; // (LYNX would stay open)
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
ends="$W/ends.app"; ditto "$W/new.app" "$ends"; echo 'int main() { return 1; }' > "$W/ends.c"; cc -o "$ends/Contents/MacOS/LYNX" "$W/ends.c"
codesign --force --deep --sign - "$ends" 2>/dev/null; codesign --verify --deep --strict "$ends" || { echo "macswap=FAIL the app that ends at once has no signature"; exit 1; }
half="$W/half.app"; ditto "$W/new.app" "$half"; : > "$half/Contents/MacOS/LYNX"

# (an app opened by `open` is listed with its path decomposed: "o" and the two dots; the check compares the composed form)
nfc() { perl -MUnicode::Normalize -CS -ne 'print NFC($_)'; }
pids() { LC_ALL=en_US.UTF-8 ps -axwwo pid=,command= | nfc | while read -r p c; do case "$c" in "$(printf '%s' "$T" | nfc)/Contents/MacOS/LYNX"*) echo "$p";; esac; done; }
end() { local p; for p in $(pids); do kill -9 "$p" 2>/dev/null; done; sleep 1; }
# (LYNX's own helpers, such as the browser indexer the new LYNX starts, run the same program: no second window) -- the options are helperdock::helperOptions() and the sandbox prefix (src/core/HelperDock.h, src/core/PluginSandbox.h): keep them together
windows() { LC_ALL=en_US.UTF-8 ps -axwwo pid=,command= | nfc | while read -r p c; do case "$c" in *" --browser-indexer"*|*" --scan-one"*|*" --pluginthumbs"*|*" --apply-update"*|*" --faulttest"*|*" --recoverychild"*|*" --lynx-plugin-host:"*) ;; "$(printf '%s' "$T" | nfc)/Contents/MacOS/LYNX"*) echo "$p";; esac; done; }
bad=0
one() { # <name> <project or ""> [the staged app, when it must not stay] [what the next start is told then] [other: another window runs; helper: a scan child left running]
  local name=$1 project=$2 staged=${3:-$W/new.app} told=${4:-} other=${5:-} want=$W/new.app pid new k watcher log="$out/$1.log" result="$out/$1.result" sh="$out/$1.sh" o=""
  T="$W/$name app/LYNX.app"; mkdir -p "$W/$name app"
  ditto "$old" "$T"; ditto "$staged" "$T.update"; [ -z "$told" ] || want=$old
  rm -f "$log" "$result"
  echo "== $name"
  if [ -n "$other" ]; then
    if [ "$other" = helper ]; then /usr/bin/open -n "$T" --args --scan-one VST3 /x.vst3 "$W/r.xml"; else /usr/bin/open -n "$T"; fi
    for k in $(seq 50); do o=$(pids | head -1); [ -n "$o" ] && break; sleep 0.1; done; echo "  $other of the old one: process $o"
  fi
  /usr/bin/open -n "$T" --args "$T" "$project" "$log" "$result" "$sh"; echo "  open for the old one: $?"
  for k in $(seq 50); do pid=$(pids | grep -vx "${o:-none}" | head -1); [ -n "$pid" ] && break; sleep 0.1; done
  if [ -z "$pid" ]; then echo "  FAIL the stand-in does not start"; bad=1; return; fi
  ( for k in $(seq 100); do echo "-- $(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
      ps -axwwo pid=,ppid=,pgid=,stat=,command= | awk -v g="$pid" -v s="$sh" '($3 == g || index($0, s)) && !/awk/'; sleep 0.1; done > "$out/$name.ps" ) & watcher=$!
  for k in $(seq 150); do
    if [ -n "$(pids)" ] && [ "$(pids | head -1)" != "$pid" ] && grep -q 'LYNX runs' "$log" 2>/dev/null; then break; fi
    sleep 1
  done
  sleep 2; wait "$watcher" # (the script takes the old app away right after that line)
  sed 's/^/  | /' "$log" 2>/dev/null
  new=$(pids | grep -vx "${o:-none}"); ps -axwwo pid=,command= | grep -F "$T/" | grep -v grep | sed 's/^/  /'
  if cmp -s "$T/Contents/Info.plist" "$want/Contents/Info.plist" && [ ! -e "$T.old" ] && [ ! -e "$T.failed" ]; then echo "  ok   the right app is in place"; else echo "  FAIL the wrong app is in place, or a copy is left"; bad=1; fi
  if [ -n "$new" ] && [ "$new" != "$pid" ]; then echo "  ok   LYNX is back (process $(echo $new))"; else echo "  FAIL LYNX is not back"; bad=1; fi
  if [ -n "$told" ]; then
    if [ "$(cat "$result" 2>/dev/null)" = "$told" ]; then echo "  ok   the next start is told: $told"; else echo "  FAIL told: $(cat "$result" 2>/dev/null)"; bad=1; fi
    if [ "$(cat "$W/$name app/reopened" 2>/dev/null)" = "$project" ]; then echo "  ok   the project is open again"; else echo "  FAIL opened with: $(cat "$W/$name app/reopened" 2>/dev/null)"; bad=1; fi
  else
    if [ -e "$result" ] || [ -e "$T.update" ]; then echo "  FAIL it left a message or the staged copy: $(cat "$result" 2>/dev/null)"; bad=1; fi
    if grep -q 'try 1: exit code 0' "$log" && ! grep -q 'try 2' "$log"; then echo "  the first open did it"; else echo "::warning::macswap $name: the first open did not bring LYNX back"; fi
    if [ "$(windows | grep -vx "${o:-none}" | wc -w)" -gt 1 ]; then echo "  FAIL more than one LYNX runs"; bad=1; fi
  fi
  screencapture -x "$out/$name.png" 2>/dev/null || true
  end
}
one plain ""
printf '{}' > "$W/My 'song' ü.lynx"
one project "$W/My 'song' ü.lynx"
one "Töne ü" "$W/My 'song' ü.lynx"
one ends "$W/My 'song' ü.lynx" "$ends" "not-swapped the new version did not start"
one half "$W/My 'song' ü.lynx" "$half" "not-swapped the new app is not complete"
one busy "$W/My 'song' ü.lynx" "$W/new.app" "not-swapped another LYNX window was still open" other
one leftover "$W/My 'song' ü.lynx" "" "" helper
rm -rf "${W:?}"
if [ $bad = 0 ]; then echo "macswap=OK"; else echo "macswap=FAIL"; fi
exit $bad
