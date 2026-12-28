#!/usr/bin/env python3
# Round 193a: the slow Soundfont of tests/round/fontwait193a.sh.
#   fontwait193a.py make <folder>             <folder>/slowlib/lib.sfz (NOTES regions, each its own WAV file: a sine at the
#                                             key's pitch) and <folder>/song.lynx (one LYNX Soundfont channel playing them,
#                                             one note per half second from the song's start)
#   fontwait193a.py check <reference.wav> <file.wav>...  each file's level at every note, next to the reference's (an
#                                             export made after the font had loaded); a note missing or 6 dB quieter is red
import json, math, os, struct, sys, wave

NOTES = 48          # regions = sample files = notes
FIRST = 36          # their keys: FIRST ... FIRST + NOTES - 1
STEP = 480          # ticks between notes (PPQ 960, 120 BPM: 0.25 s)
LENGTH = 360

def make(d):
    lib = os.path.join(d, "slowlib")
    os.makedirs(lib, exist_ok=True)
    rate = 44100
    lines = ["<group> loop_mode=no_loop ampeg_release=0.05"]
    for i in range(NOTES):
        key = FIRST + i
        f = 440.0 * 2 ** ((key - 69) / 12)
        n = int(rate * 0.6)
        with wave.open(os.path.join(lib, "n%02d.wav" % i), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
            w.writeframes(b"".join(struct.pack("<h", int(12000 * math.sin(2 * math.pi * f * j / rate))) for j in range(n)))
        lines.append("<region> sample=n%02d.wav key=%d pitch_keycenter=%d" % (i, key, key))
    with open(os.path.join(lib, "lib.sfz"), "w") as o:
        o.write("\n".join(lines) + "\n")
    notes = [[i * STEP, LENGTH, 0, FIRST + i, 0.8] for i in range(NOTES)]
    end = NOTES * STEP + 1920
    song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
            "channels": [{"name": "Slow SFZ", "instrument": "soundfont", "sample": os.path.join(lib, "lib.sfz"), "volume": 0.8,
                          "pan": 0.0, "muted": False, "engineRev": 32, "mixer": 1}],
            "patterns": [{"name": "Notes", "notes": notes}],
            "playlist": [[0, 0, 0, end, 0, 0, -1]],
            "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "monitor": 1},
                      {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "monitor": 1}],
            "mode": "song"}
    with open(os.path.join(d, "song.lynx"), "w") as o:
        json.dump(song, o, indent=1)
    # a project whose font cannot be loaded: a damaged SF2 (a RIFF header and nothing else)
    with open(os.path.join(d, "broken.sf2"), "wb") as o:
        o.write(b"RIFF\x04\x00\x00\x00sfbk")
    song["channels"][0]["sample"] = os.path.join(d, "broken.sf2")
    song["channels"][0]["name"] = "Broken SF2"
    with open(os.path.join(d, "broken.lynx"), "w") as o:
        json.dump(song, o, indent=1)
    # 192d's scope row: the same song plus a muted channel whose library has moved (a missing SFZ) and one with no notes
    # pointing at the damaged SF2: neither plays, so the render must go on with every note, as 0.1.35.1 did
    song["channels"][0]["sample"] = os.path.join(lib, "lib.sfz")
    song["channels"][0]["name"] = "Slow SFZ"
    song["channels"].append({"name": "Moved library", "instrument": "soundfont", "sample": os.path.join(d, "moved", "gone.sfz"),
                             "volume": 0.8, "pan": 0.0, "muted": True, "engineRev": 32, "mixer": 1})
    song["channels"].append({"name": "Template", "instrument": "soundfont", "sample": os.path.join(d, "broken.sf2"),
                             "volume": 0.8, "pan": 0.0, "muted": False, "engineRev": 32, "mixer": 1})
    song["patterns"][0]["notes"] += [[0, 480, 1, 60, 0.8]]  # (a note on the muted channel)
    with open(os.path.join(d, "unused.lynx"), "w") as o:
        json.dump(song, o, indent=1)
    print("made", NOTES, "notes,", end / 1920.0, "s")

def levels(path):
    with wave.open(path) as w:
        rate, ch, width, n = w.getframerate(), w.getnchannels(), w.getsampwidth(), w.getnframes()
        raw = w.readframes(n)
    if width == 3:
        vals = [int.from_bytes(raw[i:i + 3], "little", signed=True) / 8388608.0 for i in range(0, len(raw), 3)]
    elif width == 2:
        vals = [v / 32768.0 for v in struct.unpack("<%dh" % (len(raw) // 2), raw)]
    elif width == 4:
        vals = list(struct.unpack("<%df" % (len(raw) // 4), raw))
    else:
        raise SystemExit("unknown sample width %d" % width)
    left = vals[0::ch]
    out = []
    for i in range(NOTES):
        a = int((i * STEP / 1920.0 + 0.03) * rate); b = int((i * STEP / 1920.0 + 0.15) * rate)
        part = left[a:b]
        rms = math.sqrt(sum(x * x for x in part) / max(1, len(part)))
        out.append(20 * math.log10(rms) if rms > 1e-7 else -140.0)
    return out

def check(ref, files):
    r = levels(ref)
    bad = 0
    for f in files:
        l = levels(f)
        miss = [i for i in range(NOTES) if l[i] < r[i] - 6.0]
        print("%s: %d of %d notes as loud as the reference%s" % (os.path.basename(f), NOTES - len(miss), NOTES,
              "" if not miss else "; missing or quiet: " + ", ".join("note %d (%.1f s) %.1f dB vs %.1f" % (i + 1, i * STEP / 1920.0, l[i], r[i]) for i in miss[:6])
              + (" ..." if len(miss) > 6 else "")))
        bad |= bool(miss)
    print("reference levels: %.1f ... %.1f dB" % (min(r), max(r)))
    return 1 if bad or min(r) < -60 else 0

if __name__ == "__main__":
    if sys.argv[1] == "make":
        make(sys.argv[2])
    else:
        sys.exit(check(sys.argv[2], sys.argv[3:]))
