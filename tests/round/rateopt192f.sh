#!/usr/bin/env bash
# Round 192f (Q73): "Same sound at every sample rate" by real input, and what it changes in a real export.
#  1. The song: PoiZone with issue #577's delay (feedback 0.9), one note, 9 bars (written by the head: --rateopt192fsong).
#  2. Settings > Project > the switch, by real clicks, saved with Ctrl+S (tests/round/rateopt192f.py).
#  3. The command line's export (`--export song.lynx out.wav --rate N`, the real binary) of the song as written (off) and as
#     saved (on) at 44.1 and 96 kHz: off keeps FL's sound (96 kHz rings about 40 dB louder at 15-16 s than 44.1 kHz, as in
#     0.1.35.1); on, 96 kHz within 3 dB of 44.1 kHz, and 44.1 kHz's samples the same as off.
# 0.1.35.1 (no switch) and the base (the switch without the PoiZone change) must be red; the head green.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drive() { # <who> <app>
    local d="$OUT/$1" p="$TMPDIR/$1" pid rc=0; mkdir -p "$d" "$p/home" "$p/tmp" "$p/LYNX"
    HOME="$p/home" LYNX_PROFILE_DIR="$p" timeout 120 "$APP" --rateopt192fsong "$p/song.lynx" > "$d/song.log" 2>&1 || { echo "FAIL the song was not written"; return 2; }
    cp "$p/song.lynx" "$p/song-off.lynx"
    LYNX_PROFILE_DIR="$p" HOME="$p/home" TMPDIR="$p/tmp" "$2" "$p/song.lynx" --demo > "$d/app.log" 2>&1 & pid=$!
    LYNX_PROFILE_DIR="$p" timeout 600 python3 "$here/rateopt192f.py" "$d" "$p/song.lynx" | tee "$d/report.txt"; [[ ${PIPESTATUS[0]} == 0 ]] || rc=1
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    for w in off:song-off on:song; do
        for r in 44100 96000; do
            HOME="$p/home" LYNX_PROFILE_DIR="$p" timeout 300 "$2" --export "$p/${w#*:}.lynx" "$d/${w%%:*}-$r.wav" --rate "$r" > "$d/export-${w%%:*}-$r.log" 2>&1
        done
    done
    python3 -I - "$d" <<'PY' || rc=1
import math, struct, sys
from pathlib import Path
d = Path(sys.argv[1])
def read(p):
    b = p.read_bytes(); q = 12; fmt = data = None
    while q + 8 <= len(b):
        tag, n = b[q:q + 4], struct.unpack_from("<I", b, q + 4)[0]
        if tag == b"fmt ": fmt = struct.unpack_from("<HHIIHH", b, q + 8)
        elif tag == b"data": data = b[q + 8:q + 8 + n]; break
        q += 8 + n + (n & 1)
    code, ch, rate, _, align, bits = fmt; frames = len(data) // align
    if code == 3 or bits == 32 and code == 0xFFFE: v = struct.unpack("<%df" % (frames * ch), data[:frames * align])
    elif bits == 16: v = [x / 32768 for x in struct.unpack("<%dh" % (frames * ch), data[:frames * align])]
    else: v = [int.from_bytes(data[i:i + 3], "little", signed=True) / 8388608 for i in range(0, frames * align, 3)]
    return rate, [v[i * ch] for i in range(frames)], data
def rms(x, rate, a, b):
    s = x[int(a * rate):int(b * rate)]
    return math.sqrt(sum(v * v for v in s) / max(1, len(s)))
got = {}
for w in ("off", "on"):
    for r in (44100, 96000):
        p = d / f"{w}-{r}.wav"
        if not p.exists(): print(f"FAIL {p.name} was not written"); sys.exit(1)
        rate, x, data = read(p); got[(w, r)] = (rms(x, rate, 15.0, 16.0), data, len(x) / rate)
        print(f"     {w} {r} Hz: {len(x) / rate:.2f} s, RMS at 15-16 s {got[(w, r)][0]:.6f}")
db = lambda a, b: 20 * math.log10(max(a, 1e-12) / max(b, 1e-12))
bad = 0
def check(what, good, detail):
    global bad
    print(("ok   " if good else "FAIL ") + what + f"  ({detail})"); bad += not good
check("off: 96 kHz rings much longer than 44.1 kHz, as FL's PoiZone (0.1.35.1: +40 dB)", db(got[("off", 96000)][0], got[("off", 44100)][0]) > 20,
      f"{db(got[('off', 96000)][0], got[('off', 44100)][0]):+.1f} dB")
check("on: 96 kHz within 3 dB of 44.1 kHz", abs(db(got[("on", 96000)][0], got[("on", 44100)][0])) < 3,
      f"{db(got[('on', 96000)][0], got[('on', 44100)][0]):+.1f} dB")
check("on: 44.1 kHz's samples are off's", got[("on", 44100)][1] == got[("off", 44100)][1], "same bytes" if got[("on", 44100)][1] == got[("off", 44100)][1] else "differ")
sys.exit(1 if bad else 0)
PY
    return "$rc"
}
rc=0
rel="$TMPDIR/rel135"; mkdir -p "$rel"
for try in 1 2 3; do gh release download v0.1.35.1-beta -R "${GITHUB_REPOSITORY:-Ka1-S/LYNX-SHARE}" -p 'LYNX-0.1.35.1-beta-linux-x86_64.tar.gz' -D "$rel" --clobber > /dev/null 2>&1 && break; sleep 20; done
if [[ -s "$rel/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz" ]] \
   && tar -xzf "$rel"/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz -C "$rel" && relapp=$(find "$rel" -type f -name LYNX -perm -u+x | head -n 1) && [[ -n "$relapp" ]]; then
    echo "== 0.1.35.1"; drive rel135 "$relapp" && { echo "FAIL 0.1.35.1 is green too"; rc=1; }
else
    echo "FAIL 0.1.35.1 could not be downloaded"; rc=1
fi
if [[ -n "${BASE_APP:-}" ]]; then echo "== base"; drive base "$BASE_APP" && { echo "FAIL the base is green too"; rc=1; }; fi
echo "== head"; drive head "$APP" || rc=1
# 192d: with the switch off, the sound at 96 kHz is the base's (R5's engines) byte for byte, not only at 44.1 kHz
if [[ -n "${BASE_APP:-}" && -s "$OUT/head/off-96000.wav" && -s "$OUT/base/off-96000.wav" ]]; then
    if cmp -s "$OUT/head/off-96000.wav" "$OUT/base/off-96000.wav"; then echo "ok   off at 96 kHz: the head's file is the base's, byte for byte"
    else echo "FAIL off at 96 kHz: the head's file differs from the base's"; rc=1; fi
else
    echo "FAIL off at 96 kHz: no pair of files to compare"; rc=1
fi
[[ $rc == 0 ]] && echo "rateopt192f.sh: OK"; exit $rc
