#!/usr/bin/env bash
# Round 192f: exports that can not be written whole, from the real Export window (tests/round/cutoffui192f.py: real keys and
# clicks, the path typed into the file dialog). Pictures in $OUT.
#   aiff4g: a 63-minute song as a 24-bit AIFF at 192 kHz (4.3 GB: JUCE's AIFF writer stops at 4 GB). Red without the repair: the
#           cut file replaces the older one and nothing is said.
#   full:   a 6-minute song as a 16-bit WAV onto a disk of 48 MB that has 30 MB free (the disk's own fault: refused before too).
# BASE_APP: a build without the repair (it has to be red in aiff4g). Needs sudo for the small disk (GitHub's machines have it).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
project() { # <file> <minutes>
    python3 -I - "$1" "$2" <<'PY'
import json, sys
bars = int(float(sys.argv[2]) * 130 / 4) + 1
notes = [[s * 240, 120, 0, 60, 0.8] for s in range(0, 16, 4)] + [[s * 240, 120, 1, 64, 0.6] for s in range(0, 16, 2)]
ch = lambda n: {"name": n, "instrument": "synth", "volume": 0.6, "pan": 0.0, "muted": False, "mixer": 0}
song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0,
        "channels": [ch("Kick"), ch("Hat")], "patterns": [{"name": "Pattern 1", "notes": notes}], "automations": [],
        "playlist": [[0, 0, b * 3840, 3840, 0, 0, -1] for b in range(bars)], "currentArrangement": 0, "mode": "song",
        "arrangements": [{"name": "Arrangement 1"}]}
open(sys.argv[1], "w").write(json.dumps(song))
PY
}
drive() { # <who> <app> <case>
    local who="$1" app="$2" case="$3" d="$OUT/$1-$3" p="$TMPDIR/$1-$3" pid rc dest
    mkdir -p "$d" "$p/home" "$p/tmp" "$p/LYNX"
    if [[ $case == aiff4g ]]; then
        project "$p/song.lynx" 63; dest="$TMPDIR/out-$who"; mkdir -p "$dest"; target="$dest/song.aif"
        printf 'format=4\naiffBits=24\nsampleRate=192000\n' > "$p/LYNX/export-settings.txt"
    else
        project "$p/song.lynx" 6; dest="$TMPDIR/full-$who"; image="$TMPDIR/full-$who.img"
        truncate -s 48M "$image"; /usr/sbin/mkfs.ext4 -q -F -m 0 "$image"; mkdir -p "$dest"
        sudo -n mount -o loop "$image" "$dest" || { echo "FAIL no mount"; return 2; }
        sudo -n chown "$(id -u):$(id -g)" "$dest"; target="$dest/song.wav"
        head -c 15000000 /dev/zero > "$dest/filler.bin"
        printf 'format=0\nwavBits=16\nsampleRate=44100\n' > "$p/LYNX/export-settings.txt"
    fi
    head -c 3000 /dev/urandom > "$target"; cp "$target" "$d/older-copy"
    echo "free on the target's disk: $(df -h --output=avail "$dest" | tail -n 1)"
    LYNX_PROFILE_DIR="$p" HOME="$p/home" LYNX_FILE_DIALOG=builtin TMPDIR="$p/tmp" "$app" "$p/song.lynx" --demo > "$d/app.log" 2>&1 & pid=$!
    LYNX_PROFILE_DIR="$p" timeout 1800 python3 "$here/cutoffui192f.py" "$d" "$target" "$case" | tee "$d/report.txt"; rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $who $case: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    ls -la "$dest" > "$d/target-folder.txt"
    if [[ $case == full ]]; then sudo -n umount "$dest"; else rm -rf "$dest"; fi
    return "$rc"
}
rc=0
for c in aiff4g full; do
    if [[ -n "${BASE_APP:-}" ]]; then
        echo "== base $c"; drive base "$BASE_APP" "$c"; r=$?
        [[ $c == aiff4g && $r == 0 ]] && { echo "FAIL the base is green in aiff4g"; rc=1; }
    fi
    echo "== head $c"; drive head "$APP" "$c" || rc=1
done
[[ $rc == 0 ]] && echo "cutoffui192f.sh: OK"; exit $rc
