#!/usr/bin/env bash
# Round 192d (JUCE fix 692): what a WAV that broke off while it was copied does in LYNX, once cut in its sound and once in its list
# of cue labels at the end: a click in the Browser, a drag into the Playlist, a project that uses it, "Find similar samples" over
# its folder. The app has to answer all the time, the sound that is there has to play and no file may change. The published
# 0.1.35.1 runs first, for the record only (its list-cut file hung).
set -uo pipefail
url=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz
mkdir -p "$TMPDIR/public" && curl -fsSL "$url" | tar -xz -C "$TMPDIR/public"
public="$(find "$TMPDIR/public" -name LYNX -type f -perm -u+x | head -n 1)"
if [[ -n "$public" ]]; then echo "==== 0.1.35.1"; timeout 1500 python3 tests/round/cutwav192d.py "$public" "$OUT/public" || echo "(0.1.35.1: red)"; else echo "==== 0.1.35.1 did not download"; fi
echo "==== this build"; timeout 1500 python3 tests/round/cutwav192d.py "$APP" "$OUT/head"; rc=$?
rm -rf "$OUT"/*/*/profile/cache
exit "$rc"
