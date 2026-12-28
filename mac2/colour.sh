#!/bin/bash
# Issue #584's pictures show "@color after change: New" on a Mac; on Linux the same version shows "New" (throw-away)
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; fetch 0.1.35.1; defaults read -g AppleLanguages; defaults read -g AppleLocale
try() { # <name> <app> [arguments]
  local n=$1 app=$2; shift 2; say "== $n"; stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" /Applications/LYNX.app*; ditto "$app" "$A"
  /usr/bin/open -n "$A" --args --demo "$@"; sleep 14
  python3 - <<'P'
import sys, time
sys.path.insert(0, "mac2"); sys.path.insert(0, "examples")
import remote_control as rc
def call(op, **a):
    try: return str(rc.Client(rc.default_discovery()).call(op, a))[:160]
    except Exception as e: return repr(e)[:160]
print(call("ui.welcome", choice="skip")); time.sleep(3); print(call("ui.action", id="pattern.rename")); time.sleep(4)
P
  screencapture -x "$out/$n.png"; cat "$S/language.txt" 2>/dev/null; echo
}
try rel-en "$W/0.1.35.1.app"; try rel-en-us "$W/0.1.35.1.app" -AppleLanguages "(en-US)"; try rel-lang-en "$W/0.1.35.1.app" --lang en; try rel-de "$W/0.1.35.1.app" --lang de
try new-en "$1"; stop
