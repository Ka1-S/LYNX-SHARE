#!/usr/bin/env bash
# Round 192f (#577): the command line's export (`LYNX --export song.lynx out.wav --rate N`, in the wiki's Command line page)
# writes no file above 192 kHz either: --rate 352800 / 384000 give a 192 kHz file, as 0.1.35.1 does. Other rates as before.
# The rate is read from the written file's own header. BASE_APP: a build that writes 384 kHz files (red).
set -uo pipefail
song="$TMPDIR/song.lynx"
python3 -I - "$song" <<'PY'
import json, sys
notes = [[s * 240, 120, 0, 60 + s % 5, 0.8] for s in range(16)]
song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0,
        "channels": [{"name": "Synth", "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": False, "mixer": 0}],
        "patterns": [{"name": "Pattern 1", "notes": notes}], "automations": [],
        "playlist": [[0, 0, 0, 3840, 0, 0, -1]], "currentArrangement": 0, "mode": "song", "arrangements": [{"name": "Arrangement 1"}]}
open(sys.argv[1], "w").write(json.dumps(song))
PY
rate_of() { # the "fmt " chunk's sample rate of a RIFF / RF64 WAV
    python3 -I - "$1" <<'PY'
import struct, sys
b = open(sys.argv[1], "rb").read()
if b[:4] not in (b"RIFF", b"RF64") or b[8:12] != b"WAVE": print("not-a-wav"); sys.exit()
p = 12
while p + 8 <= len(b):
    tag, n = b[p:p + 4], struct.unpack_from("<I", b, p + 4)[0]
    if tag == b"fmt ": print(struct.unpack_from("<I", b, p + 12)[0]); sys.exit()
    p += 8 + n + (n & 1)
print("no-fmt")
PY
}
check() { # <who> <app>  -> 0 when every rate is as expected
    local who="$1" app="$2" bad=0 r want got d="$OUT/cli-$1"; mkdir -p "$d" "$TMPDIR/$1-home"
    for r in 48000 96000 192000 352800 384000; do
        want=$r; (( r > 192000 )) && want=192000
        rm -f "$d/out-$r.wav"
        HOME="$TMPDIR/$1-home" LYNX_PROFILE_DIR="$TMPDIR/$1-home" timeout 300 "$app" --export "$song" "$d/out-$r.wav" --rate "$r" > "$d/log-$r.txt" 2>&1
        if [[ -s "$d/out-$r.wav" ]]; then got=$(rate_of "$d/out-$r.wav"); else got=no-file; fi
        if [[ "$got" == "$want" ]]; then echo "ok   $who: --rate $r writes a $got Hz file"; else echo "FAIL $who: --rate $r writes $got (wanted $want Hz)"; bad=1; fi
    done
    return $bad
}
rc=0
# 0.1.35.1, the release this one must not be worse than (its Linux tar.gz; GH_TOKEN is the check's own)
rel="$TMPDIR/rel135"; mkdir -p "$rel"
if gh release download v0.1.35.1-beta -R "${GITHUB_REPOSITORY:-Ka1-S/LYNX-SHARE}" -p 'LYNX-0.1.35.1-beta-linux-x86_64.tar.gz' -D "$rel" > /dev/null 2>&1 \
   && tar -xzf "$rel"/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz -C "$rel" && relapp=$(find "$rel" -type f -name LYNX -perm -u+x | head -n 1) && [[ -n "$relapp" ]]; then
    echo "== 0.1.35.1 ($relapp)"; check rel135 "$relapp" || { echo "FAIL 0.1.35.1 differs from what the head must write"; rc=1; }
else
    echo "FAIL 0.1.35.1 could not be downloaded"; rc=1
fi
if [[ -n "${BASE_APP:-}" ]]; then echo "== base"; check base "$BASE_APP" && { echo "FAIL the base is green too"; rc=1; }; fi
echo "== head"; check head "$APP" || rc=1
[[ $rc == 0 ]] && echo "noratescli192f.sh: OK"; exit $rc
