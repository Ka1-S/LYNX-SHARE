#!/usr/bin/env python3
"""Round 193c (#404), throw-away branch: the films and the plan of tests/round/frames193c.ps1.

    frames193c.py <folder>

Each frame of a film shows its own number as ten upright stripes, white | black | six bits (black = 0, white = 1, the
highest first) | black | white, so a picture of the video window tells which frame LYNX shows. Two films:
    phone.mp4  frames of uneven length (33, 34, 33, 34, 40 ms ...) as a phone writes them, and frame 20 lasts 0.6 s
    even.mp4   25 frames a second, all the same (the control: 0.1.35.1 was right there)
The frames' times are read back with ffprobe from the written files (not taken from what was asked for). For each film a
project (.lynx) holds the film on one video track and song markers at the places to look at; plan.json says which frame
belongs to each place: the last frame whose own start is not after it.
"""
import json
import math
import os
import subprocess
import sys

W, H = 320, 240
TICKS_PER_SECOND = 960 * 2  # 960 ticks per quarter note at 120 BPM


def frame_bytes(number):
    bits = [(number >> (5 - i)) & 1 for i in range(6)]
    stripes = [1, 0] + bits + [0, 1]
    row = bytearray()
    for x in range(W):
        v = 255 if stripes[x * 10 // W] else 0
        row += bytes((v, v, v))
    return bytes(row) * H


def make(folder, name, durations):
    frames = os.path.join(folder, name + "-frames")
    os.makedirs(frames, exist_ok=True)
    # (one more copy of the last frame where the film ends: the last frame of a file is cut off otherwise)
    for i in range(len(durations) + 1):
        with open(os.path.join(frames, "f%03d.ppm" % i), "wb") as out:
            out.write(b"P6\n%d %d\n255\n" % (W, H) + frame_bytes(min(i, len(durations) - 1)))
    # each frame's own start, set by its number (the image sequence's own rate would round every time to 1/25 s)
    starts, t = [], 0.0
    for d in durations:
        starts.append(t)
        t += d
    starts.append(t)
    expr = "%.6f" % starts[-1]
    for i in range(len(starts) - 2, -1, -1):
        expr = "if(lt(N,%d),%.6f,%s)" % (i + 1, starts[i], expr)
    film = os.path.join(folder, name + ".mp4")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "25", "-i", os.path.join(frames, "f%03d.ppm"),
                    "-vf", "settb=1/90000,setpts='(%s)/TB'" % expr, "-fps_mode", "passthrough", "-enc_time_base:v", "1:90000",
                    "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "12", "-g", "12", "-video_track_timescale", "90000",
                    film], check=True)
    out = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "frame=best_effort_timestamp_time",
                          "-of", "csv=p=0", film], check=True, capture_output=True, text=True).stdout
    starts = [float(x.strip().strip(",")) for x in out.split() if x.strip().strip(",")]
    if len(starts) < len(durations):
        sys.exit("%s: ffprobe gave %d frames, %d were written" % (name, len(starts), len(durations)))
    starts = starts[:len(durations)]
    return film, starts, sum(durations)


def expected(starts, seconds):
    k = 0
    for i, s in enumerate(starts):
        if s <= seconds + 1e-9:
            k = i
    return k


def plan_for(folder, name, film, starts, length, places, rate):
    markers, steps = [], []
    for label, seconds, own_start in places:
        tick = math.ceil(seconds * TICKS_PER_SECOND - 1e-6) if own_start else round(seconds * TICKS_PER_SECOND)
        at = tick / TICKS_PER_SECOND
        markers.append([tick, label, 0, 4])
        steps.append({"label": label, "tick": tick, "seconds": at, "frame": expected(starts, at)})
    project = {
        "format": "lynx-project", "version": 1, "bpm": 120.0, "mode": "song", # (song markers jump in Song mode)
        "video": {"rate": rate, "startTimecode": 0.0, "rateFromVideo": False, "timecodeRuler": True, "burnIn": False,
                  "tracks": [{"name": "Film", "height": 140,
                              "clips": [{"path": film, "start": 0.0, "offset": 0.0, "length": length, "duration": length, "uid": "193c0001"}]}]},
        "arrangements": [{"name": "Arrangement 1", "markers": markers}],
        # (two patterns: Numpad + / - have one to go to)
        "patterns": [{"name": "Pattern 1", "notes": []}, {"name": "Pattern 2", "notes": []}], "currentPattern": 0,
        # (pattern 1 placed in the song: in Song mode step edit moves the song position inside that clip)
        "playlist": [[0, 0, 0, 16 * 4 * 960, 0]],
    }
    path = os.path.join(folder, name + ".lynx")
    with open(path, "w", encoding="utf-8") as out:
        json.dump(project, out, indent=1)
    return {"name": name, "project": path, "film": film, "starts": starts, "markers": steps, "rate": rate}


def main():
    folder = os.path.abspath(sys.argv[1])
    os.makedirs(folder, exist_ok=True)
    cycle = [0.033, 0.034, 0.033, 0.034, 0.040]
    phone = [cycle[i % 5] for i in range(20)] + [0.6] + [cycle[i % 5] for i in range(19)]
    even = [0.04] * 40
    plans = []
    film, s, length = make(folder, "phone", phone)
    plans.append(plan_for(folder, "phone", film, s, length, [
        ("in the middle of frame 10", (s[10] + s[11]) / 2, False),
        ("0.10 s into the long frame 20", s[20] + 0.10, False),
        ("0.30 s into the long frame 20", s[20] + 0.30, False),
        ("0.02 s before the long frame ends", s[21] - 0.02, False),
        ("in the middle of frame 25", (s[25] + s[26]) / 2, False),
        ("the own start of frame 30", s[30], True),
    ], "30/1"))
    film, s, length = make(folder, "even", even)
    plans.append(plan_for(folder, "even", film, s, length, [
        ("in the middle of frame 10", (s[10] + s[11]) / 2, False),
        ("10 ms into frame 20", s[20] + 0.01, False),
        ("in the middle of frame 20", (s[20] + s[21]) / 2, False),
        ("5 ms before frame 21", s[21] - 0.005, False),
        ("in the middle of frame 25", (s[25] + s[26]) / 2, False),
        ("the own start of frame 30", s[30], True),
    ], "25"))
    with open(os.path.join(folder, "plan.json"), "w", encoding="utf-8") as out:
        json.dump(plans, out, indent=1)
    for p in plans:
        print(p["name"], "frame starts:", " ".join("%.4f" % x for x in p["starts"][:32]))
        for m in p["markers"]:
            print("  %-36s tick %5d = %.6f s -> frame %d" % (m["label"], m["tick"], m["seconds"], m["frame"]))


if __name__ == "__main__":
    main()
