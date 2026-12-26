#!/usr/bin/env bash
# round 192c: a project with Braid saved by the released 0.1.35.1 (its AppImage) opens and sounds the same in this build
set -uo pipefail
cd "$TMPDIR" || exit 2
u=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta
curl -fsSLO "$u/LYNX-0.1.35.1-beta-x86_64.AppImage" || exit 2
curl -fsSL "$u/SHA256SUMS.txt" -o sums 2>/dev/null && grep -F LYNX-0.1.35.1-beta-x86_64.AppImage sums | grep -v zsync | sha256sum -c -
chmod +x LYNX-0.1.35.1-beta-x86_64.AppImage && ./LYNX-0.1.35.1-beta-x86_64.AppImage --appimage-extract > /dev/null || exit 2
old="$TMPDIR/squashfs-root/AppRun"
"$APP" --braid192cwrite "$TMPDIR/made.lynx" || { echo "not written"; exit 1; }
timeout 300 "$old" --projectjson "$TMPDIR/made.lynx" "$OUT/saved-by-0.1.35.1.lynx" || { echo "the released LYNX did not save it"; exit 1; }
rc=0
"$APP" --braid192copen "$OUT/saved-by-0.1.35.1.lynx" "$OUT/open.txt" || rc=1
cat "$OUT/open.txt"
timeout 600 "$old" --render "$OUT/saved-by-0.1.35.1.lynx" "$TMPDIR/old-1.wav" 8
timeout 600 "$old" --render "$OUT/saved-by-0.1.35.1.lynx" "$TMPDIR/old-2.wav" 8
timeout 600 "$APP" --render "$OUT/saved-by-0.1.35.1.lynx" "$TMPDIR/new.wav" 8
ls -l "$TMPDIR"/*.wav; cat "$TMPDIR"/*.wav.txt 2>/dev/null
cmp "$TMPDIR/old-1.wav" "$TMPDIR/old-2.wav" && echo "0.1.35.1 twice: the same" || { echo "0.1.35.1 differs from itself"; rc=1; }
cmp "$TMPDIR/old-1.wav" "$TMPDIR/new.wav" && echo "0.1.35.1 and this build: the same" || { echo "this build sounds different"; rc=1; }
python3 - "$TMPDIR/new.wav" <<'P' || rc=1
import sys,wave
w=wave.open(sys.argv[1]); d=w.readframes(w.getnframes())
peak=max(abs(int.from_bytes(d[i:i+3],'little',signed=True)) for i in range(0,len(d),3))/2**23
print('seconds',w.getnframes()/w.getframerate(),'peak',round(peak,4)); sys.exit(0 if peak>.01 else 1)
P
exit $rc
