#!/usr/bin/env python3
"""Issue #575 (round 192f): reads rack575.ps1's folder: the screen recording (screen.mkv, 60 frames a second) and LYNX's log of
the rack (paint.log). analyze575.py <folder> [ffmpeg]
On screen: for each frame, which of the 16 step columns carries the playhead column (its tint against the frames before Play).
In the log: each step the rack's frame step showed ("frame") with where the audio was then, and each paint ("paint").
A pattern of 16 steps at 130 BPM moves a step every 115.4 ms (6.9 frames at 60 Hz). Red ("FAIL"):
  - on screen the column holds one step for more than 2.5 steps' time, or moves less than 80 % as often as the audio, or
  - the step shown lags the audio by more than one step, or the log's frame steps move less than 80 % as often as the audio.
"ok" / "FAIL" lines, the numbers, exit 1 with a FAIL, 2 when nothing could be measured."""
import re, subprocess, sys
from pathlib import Path

STEP_MS = 60000.0 / 130.0 / 4.0
bad = 0


def check(what, good, detail=""):
    global bad
    print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
    bad += not good


def main(folder, ffmpeg):
    folder = Path(folder)
    log = (folder / "paint.log").read_text(errors="replace").splitlines() if (folder / "paint.log").exists() else []
    geom = None
    frames_log, paints = [], []
    for line in log:
        m = re.match(r"([\d.]+) (paint|frame) step=(-?\d+) expect=(-?[\d.]+)", line)
        if not m:
            continue
        t, kind, step, expect = float(m[1]), m[2], int(m[3]), float(m[4])
        if kind == "paint":
            g = re.search(r"geom=(-?\d+),(-?\d+),([\d.]+),([\d.]+),(\d+),([\d.]+)", line)
            if g and step < 0 and geom is None:
                geom = (int(g[1]), int(g[2]), float(g[3]), float(g[4]), int(g[5]), float(g[6]))
            paints.append((t, step, expect))
        else:
            frames_log.append((t, step, expect))
    print(f"log: {len(paints)} paints, {len(frames_log)} frame steps, grid {geom}")
    if geom is None or not frames_log:
        print("nothing measured: no grid or no step in the log")
        return 2

    # --- LYNX's own side: the steps it showed against the audio ---
    span = frames_log[-1][0] - frames_log[0][0]
    audio_steps = frames_log[-1][2] - frames_log[0][2]
    lags = [((e - s) % 16) for _, s, e in frames_log if s >= 0 and e >= 0]
    gaps = [b[0] - a[0] for a, b in zip(frames_log, frames_log[1:])]
    print(f"log: {len(frames_log)} steps shown in {span:.0f} ms while the audio moved {audio_steps:.1f} steps; "
          f"gaps ms: min {min(gaps):.1f} max {max(gaps):.1f}; lag behind the audio, steps: max {max(lags) if lags else -1:.2f}")
    played = [e for _, _, e in frames_log if e >= 0]
    if len(played) < 2 or max(played) - min(played) < 4:  # (the audio position must have moved through the pattern)
        print("nothing measured: the song position did not move (no audio device?)")
        return 2
    check("LYNX shows each step: its frame steps move as often as the audio (80 % or more)", len(frames_log) - 1 >= 0.8 * audio_steps,
          f"{len(frames_log) - 1} moves, {audio_steps:.1f} audio steps")
    check("no step shown later than one step behind the audio", max(lags) <= 1.0, f"{max(lags):.2f}")

    # --- the screen ---
    sx, sy, sw, rh, rows, scale = geom
    probe = subprocess.run([ffmpeg, "-v", "error", "-i", str(folder / "screen.mkv"), "-f", "null", "-"], capture_output=True)
    size = subprocess.run(["ffprobe" if ffmpeg == "ffmpeg" else str(Path(ffmpeg).with_name("ffprobe.exe")), "-v", "error", "-select_streams", "v:0",
                           "-show_entries", "stream=width,height", "-of", "csv=p=0", str(folder / "screen.mkv")], capture_output=True, text=True).stdout.strip()
    if "," not in size:
        print("nothing measured: no recording", probe.stderr[-300:])
        return 2
    width, height = map(int, size.split(",")[:2])
    raw = subprocess.run([ffmpeg, "-v", "error", "-i", str(folder / "screen.mkv"), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    frame_bytes = width * height * 3
    count = len(raw) // frame_bytes
    y0, y1 = sy, min(height, int(sy + rows * rh))
    cols = [(int(sx + c * sw + 1), int(sx + (c + 1) * sw - 1)) for c in range(16)]

    def tint(f):
        base = f * frame_bytes
        out = []
        for x0, x1 in cols:
            total, n = 0, 0
            for y in range(y0, y1, 2):
                row = base + (y * width) * 3
                for x in range(max(0, x0), min(width, x1), 2):
                    i = row + x * 3
                    r, g, b = raw[i], raw[i + 1], raw[i + 2]
                    total += r - (g + b) / 2
                    n += 1
            out.append(total / max(1, n))
        return out

    tints = [tint(f) for f in range(count)]
    ref = [sum(t[c] for t in tints[:20]) / 20 for c in range(16)]
    shown = []
    for t in tints:
        d = [t[c] - ref[c] for c in range(16)]
        best = max(range(16), key=lambda c: d[c])
        shown.append(best if d[best] > 2.0 else -1)
    print("screen: " + str(count) + " frames; column per frame: " + "".join("." if s < 0 else "0123456789abcdef"[s] for s in shown))
    playing = [i for i, s in enumerate(shown) if s >= 0]
    if len(playing) < 60:
        check("the column shows on screen while playing", False, f"{len(playing)} frames with a column")
        return 1
    first, last = playing[0], playing[-1]
    moves, holds, run = 0, [], 1
    for a, b in zip(shown[first:last], shown[first + 1:last + 1]):
        if b != a:
            moves += 1
            holds.append(run)
            run = 1
        else:
            run += 1
    seconds = (last - first) / 60.0
    expected = seconds * 1000.0 / STEP_MS
    print(f"screen: {moves} column moves in {seconds:.2f} s (the audio: {expected:.1f}); longest hold {max(holds)} frames "
          f"({max(holds) * 1000 / 60:.0f} ms, a step is {STEP_MS:.0f} ms)")
    check("on screen the column moves as often as the audio (80 % or more)", moves >= 0.8 * expected, f"{moves} of {expected:.1f}")
    check("on screen no step holds longer than 2.5 steps", max(holds) * 1000 / 60 <= 2.5 * STEP_MS, f"{max(holds)} frames")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "ffmpeg"))
