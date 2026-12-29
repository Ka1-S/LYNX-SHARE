#!/usr/bin/env bash
# Round 193d, PR #604 (FKHR26, "Keep the dropped playhead position in continuous scrolling"): where the Playlist's playhead
# sits after a click on the time ruler while the song plays with Follow and Continuous scrolling on, by real X input
# (xdotool) on the real window: tests/round/playhead604.py, on the base (BASE_APP: rollup R6 4753ae629e, today's code, the
# playhead held at a third of the grid) and on the head (APP: R6 + the PR, the playhead held where it was dropped).
# It RECORDS the fractions of the visible grid's width (in the screen's picture and by LYNX's own geometry); it does not judge
# which behaviour is right (FL Studio's measurement decides). The steps, as a user: open a 14-minute song, Follow on, the
# Follow button's right-click menu > Continuous scrolling, Space; once the view scrolls a click on the ruler at 75 % (pictures
# +2 s, +5 s), Space (Stop) and Space (Play) (+3 s), a click at 95 % and one at 99 % (+2 s, +5 s each).
# Pictures and result.json: $OUT/base/, $OUT/head/. Last line: playhead604=OK when both builds ran every step and every
# step was measured in its picture (exit 0), else playhead604=FAIL (exit 1).
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
mkdir -p "$OUT"
need=()
command -v xdotool > /dev/null || need+=(xdotool)
command -v import > /dev/null || need+=(imagemagick)
python3 -c 'import PIL' 2> /dev/null || need+=(python3-pil)
# a sound server with a null sink, ALSA through it (as tests/round/194t-claims.sh): the transport needs a device to run
command -v pulseaudio > /dev/null || need+=(pulseaudio pulseaudio-utils libasound2-plugins)
if (( ${#need[@]} )); then
    for i in 1 2 3; do sudo -n apt-get install -y -q "${need[@]}" > "$OUT/apt.log" 2>&1 && break
        sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done
fi
fail() { echo "playhead604: $*"; echo "playhead604=FAIL"; exit 1; }
command -v xdotool > /dev/null && command -v import > /dev/null || { tail -n 5 "$OUT/apt.log" 2> /dev/null; fail "no xdotool / ImageMagick"; }
[[ -n "${BASE_APP:-}" ]] || fail "no base build (BASE_APP)"
[[ -x "$APP" && -x "$BASE_APP" ]] || fail "APP or BASE_APP is not a program"
echo "screen: $(xdpyinfo 2> /dev/null | grep -m1 dimensions)"

# the picture detector on drawn pictures first (needs PIL to draw them; the check itself reads pictures with PIL or ImageMagick)
if python3 -c 'import PIL' 2> /dev/null; then
    python3 "$here/tests/round/playhead604.py" --selftest "$OUT/selftest" || fail "the picture detector's self-test is red"
fi

pa=""
if command -v pulseaudio > /dev/null; then
    export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-$TMPDIR/xdg-run}"; mkdir -p "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
    export PULSE_SERVER="unix:$TMPDIR/pulse604.sock"
    pulseaudio -n --daemonize=no --exit-idle-time=-1 --log-target="file:$OUT/pulse.log" \
        -L "module-null-sink sink_name=lynx604" -L "module-native-protocol-unix auth-anonymous=1 socket=$TMPDIR/pulse604.sock" &
    pa=$!
    sleep 2; pactl set-default-sink lynx604 2> /dev/null; pactl info 2> /dev/null | grep -E 'Default Sink|Server Name'
else
    echo "playhead604: no pulseaudio (Space may not start the song without a sound device)"
fi

timeout 900 python3 "$here/tests/round/playhead604.py" base "$BASE_APP" "$OUT/base"
timeout 900 python3 "$here/tests/round/playhead604.py" head "$APP" "$OUT/head"

# (the sound server this script started, by its PID, after checking that it is still that program)
if [[ -n "$pa" ]] && [[ "$(cat "/proc/$pa/comm" 2> /dev/null)" == pulseaudio ]]; then kill "$pa"; wait "$pa" 2> /dev/null; fi

python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
r = {}
for b in ("base", "head"):
    p = out / b / "result.json"
    r[b] = json.loads(p.read_text()) if p.exists() else {"errors": ["no result.json"], "steps": [], "complete": False}
fmt = lambda v: f"{v:.4f}" if isinstance(v, (int, float)) else "  -   "
order = ["pre-a", "pre-b", "click75+0", "click75+2s", "click75+5s", "stopped+1s", "replay+3s", "click95+2s", "click95+5s", "click99+2s", "click99+5s"]
print("fraction of the visible grid's width where the playhead is (picture / LYNX's own geometry); expected: base ~0.333, PR ~ where clicked")
for step in order:
    for b in ("base", "head"):
        s = next((x for x in r[b]["steps"] if x["step"] == step), None)
        if s is None:
            print(f"{step:<12} {b}: not measured")
            continue
        extra = f" | {s['mismatch']}" if "mismatch" in s else ""
        print(f"{step:<12} {b}: picture {fmt(s['pictureFraction'])}  read {fmt(s['readFraction'])}  (x {s['pictureX']}, bar {s['positionBars']}, playing {s['playing']}){extra}")
ok = True
for b in ("base", "head"):
    g = r[b].get("geometry", {})
    print(f"{b}: grid {g.get('gridLeft')}..{g.get('gridRight')} (width {g.get('gridWidth')}), {g.get('pixelsPerBar')} px a bar, "
          f"continuous scrolling saved {g.get('continuousSaved')}, clicks at x {g.get('click75')} / {g.get('click95')} / {g.get('click99')}")
    for n in r[b].get("notes", []):
        print(f"{b}: note: {n}")
    for e in r[b].get("errors", []):
        print(f"{b}: error: {e}")
    ok = ok and bool(r[b].get("complete"))
print("playhead604=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
