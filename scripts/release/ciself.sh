#!/usr/bin/env bash
# The self-test the way CI runs it (round 190yh: the rollups' ciself.sh, in the repository; audit L-releaseProcess):
# no LYNX_TEST_MODE, fresh HOME / settings / profile, no FL Studio, on a private X display. Checks run this way open the
# notices test mode hides, so a check that leaves a modal window behind fails here as on CI.
#
#   scripts/release/ciself.sh <LYNX binary> <output folder> [display number, default 183]
#
# Writes <out>/selftest.txt and <out>/run.out; prints the result line and the =FAIL / =ERROR checks. Starts its own Xvfb
# when the display is free (XVFB=<Xvfb binary>, default from PATH) and stops it again. Exit 0 = result=OK, and no crash at the end.
# env: APP_LD_LIBRARY_PATH (LYNX's libraries on a machine without them installed), TMO (s, default 1800), QUIETWAIT
# (a script to wait on first, e.g. /mnt/e/lynx-work/coord-scripts/quietwait.sh).
set -u
app="$(realpath "$1")"; out="$(mkdir -p "$2" && realpath "$2")"; dn="${3:-183}"
[ -x "$app" ] || { echo "ciself: no LYNX binary at $1" >&2; exit 2; }
xpid=""
if [ ! -e "/tmp/.X11-unix/X$dn" ]; then
    xvfb="${XVFB:-$(command -v Xvfb)}"
    [ -n "$xvfb" ] || { echo "ciself: display :$dn is not running and there is no Xvfb" >&2; exit 2; }
    "$xvfb" ":$dn" -screen 0 1920x1080x24 -nolisten tcp > "$out/xvfb.log" 2>&1 & xpid=$!
    for _ in $(seq 50); do [ -e "/tmp/.X11-unix/X$dn" ] && break; sleep 0.2; done
fi
trap '[ -n "$xpid" ] && kill "$xpid" 2> /dev/null' EXIT
h="$(mktemp -d "$out/home.XXXXXX")"; mkdir -p "$h/cfg" "$h/prof"
[ -n "${QUIETWAIT:-}" ] && "$QUIETWAIT"
(cd "$out" && env -u LYNX_TEST_MODE -u LYNX_FL_INSTALL -u WAYLAND_DISPLAY DISPLAY=":$dn" HOME="$h" XDG_CONFIG_HOME="$h/cfg" \
    LYNX_PROFILE_DIR="$h/prof" LYNX_NO_FL=1 LD_LIBRARY_PATH="${APP_LD_LIBRARY_PATH:-${LD_LIBRARY_PATH:-}}" \
    timeout -k 10 "${TMO:-1800}" nice -n 10 "$app" --selftest "$out/selftest.txt" "$out/selftest-demo.lynx" > "$out/run.out" 2>&1)
rc=$?
echo "ciself: exit $rc, $(grep -m1 '^result=' "$out/selftest.txt" 2>/dev/null || echo 'no result line'), $(grep -c '=OK$' "$out/selftest.txt" 2>/dev/null || echo 0) =OK"
grep -E '^[A-Za-z0-9_]+=(FAIL|ERROR)' "$out/selftest.txt" 2>/dev/null | cut -c1-300
"$(dirname "$(readlink -f "$0")")/../ended.sh" "$rc" "the self-test" && grep -q '^result=OK' "$out/selftest.txt" 2>/dev/null
