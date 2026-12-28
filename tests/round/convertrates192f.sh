#!/usr/bin/env bash
# Round 192f (#577, #548): Convert audio files writes a 384 kHz file, by real input (tests/round/convertrates192f.py). Green on
# the head; red on 0.1.35.1 (no Convert audio files: the release's Linux tar.gz, run as a user would have it). Pictures in $OUT.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drive() { # <who> <app>
    local d="$OUT/$1" p="$TMPDIR/$1" pid rc; mkdir -p "$d" "$p/home" "$p/tmp" "$p/src"
    python3 -I - "$p/src/tone48k.wav" <<'PY'
import math, struct, sys, wave
with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(48000)
    w.writeframes(b"".join(struct.pack("<h", int(16000 * math.sin(2 * math.pi * 330 * i / 48000))) for i in range(2 * 48000)))
PY
    LYNX_PROFILE_DIR="$p" HOME="$p/home" LYNX_FILE_DIALOG=builtin TMPDIR="$p/tmp" "$2" --demo > "$d/app.log" 2>&1 & pid=$!
    LYNX_PROFILE_DIR="$p" timeout 300 python3 "$here/convertrates192f.py" "$d" "$p/src/tone48k.wav" | tee "$d/report.txt"; rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    ls -la "$p/src" > "$d/source-folder.txt"
    return "$rc"
}
rc=0
rel="$TMPDIR/rel135"; mkdir -p "$rel"
if gh release download v0.1.35.1-beta -R "${GITHUB_REPOSITORY:-Ka1-S/LYNX-SHARE}" -p 'LYNX-0.1.35.1-beta-linux-x86_64.tar.gz' -D "$rel" > /dev/null 2>&1 \
   && tar -xzf "$rel"/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz -C "$rel" && relapp=$(find "$rel" -type f -name LYNX -perm -u+x | head -n 1) && [[ -n "$relapp" ]]; then
    echo "== 0.1.35.1"; drive rel135 "$relapp" && { echo "FAIL 0.1.35.1 is green too"; rc=1; }
else
    echo "FAIL 0.1.35.1 could not be downloaded"; rc=1
fi
echo "== head"; drive head "$APP" || rc=1
[[ $rc == 0 ]] && echo "convertrates192f.sh: OK"; exit $rc
