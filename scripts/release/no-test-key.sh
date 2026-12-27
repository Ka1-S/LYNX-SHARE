#!/usr/bin/env bash
# Round 191h-C (audit J-updater 237afb): a release binary must not be a CI test build that trusts a second update key
# (CMake -DLYNX_UPDATER_TEST_KEY=ON / build-windows-zig.sh LYNX_UPDATER_TEST_KEY=1: src/ui/Updater.cpp then logs with the
# marker "LYNX-UPDATER-TEST-KEY"). Fails when any of the given files holds the marker.
#   scripts/release/no-test-key.sh <binary>...
set -u
[ $# -gt 0 ] || { echo "usage: $0 <binary>..." >&2; exit 2; }
bad=0
for f in "$@"; do
    [ -f "$f" ] || { echo "no-test-key: $f: no such file" >&2; bad=1; continue; }
    ! LC_ALL=C grep -a -q 'LYNX-JSFX-TEST-HOOKS' "$f" || { echo "::error::$f is a test build (LYNX_JSFX_TEST_HOOKS): never release it" >&2; bad=1; continue; } # (round 193a)
    if LC_ALL=C grep -a -q 'LYNX-UPDATER-TEST-KEY' "$f"; then
        echo "::error::$f is a CI test build (it trusts the update test key): never release it" >&2; bad=1
    else
        echo "no-test-key: $f: no update test key"
    fi
done
exit $bad
