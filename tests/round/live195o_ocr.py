#!/usr/bin/env python3
"""Find words on a picture of the screen with tesseract (round 195o: live sessions driven like a user).
  live195o_ocr.py find <png> <phrase> [x y w h]   -> "cx cy x y w h" of the first line holding the phrase (screen pixels), exit 1 if none
  live195o_ocr.py text <png> [x y w h]            -> every line read, "y x text"
The picture is cut to the box, made grey, inverted (LYNX is dark), and doubled before tesseract reads it."""
import os, subprocess, sys, tempfile
mode, png = sys.argv[1], sys.argv[2]
rest = sys.argv[3:]
phrase = rest.pop(0) if mode in ("find", "all") else None
box = list(map(int, rest[:4])) if len(rest) >= 4 else None
tmp = tempfile.mkdtemp()
src = os.path.join(tmp, "in.png")
args = ["convert", png]
if box: args += ["-crop", f"{box[2]}x{box[3]}+{box[0]}+{box[1]}", "+repage"]
scale = int(os.environ.get("OCR_SCALE", "2"))
args += ["-colorspace", "Gray", "-negate", "-resize", f"{scale * 100}%", src]
subprocess.run(args, check=True)
ox, oy = (box[0], box[1]) if box else (0, 0)
lines = {}
for psm in ("11", "3"):
    out = subprocess.run(["tesseract", src, "-", "--psm", psm, "tsv"], capture_output=True, text=True).stdout
    for row in out.splitlines()[1:]:
        f = row.split("\t")
        if len(f) < 12 or not f[11].strip() or f[0] != "5": continue
        key = (psm, f[2], f[3], f[4])
        lines.setdefault(key, []).append((int(f[6]) // scale + ox, int(f[7]) // scale + oy, int(f[8]) // scale, int(f[9]) // scale, f[11].strip()))
    if mode == "find":
        want = phrase.lower().split()
        for key, words in lines.items():
            if key[0] != psm: continue
            low = [w[4].lower().strip(".,:;!?…") for w in words]
            for i in range(len(low) - len(want) + 1):
                if all(low[i + k].startswith(want[k].strip(".,:;!?…")) for k in range(len(want))):
                    ws = words[i:i + len(want)]
                    x0, y0 = min(w[0] for w in ws), min(w[1] for w in ws)
                    x1, y1 = max(w[0] + w[2] for w in ws), max(w[1] + w[3] for w in ws)
                    print((x0 + x1) // 2, (y0 + y1) // 2, x0, y0, x1 - x0, y1 - y0)
                    sys.exit(0)
if mode == "find": sys.exit(1)
if mode == "all": # every word starting with the phrase: "x y w h word", one per line (both reading modes, duplicates dropped)
    seen = []
    for key, words in lines.items():
        for x, y, w, h, t in words:
            if t.lower().startswith(phrase.lower()) and not any(abs(x - a) < 6 and abs(y - b) < 6 for a, b in seen):
                seen.append((x, y)); print(x, y, w, h, t)
    sys.exit(0 if seen else 1)
seen = set()
for key, words in sorted(lines.items(), key=lambda kv: (kv[1][0][1], kv[1][0][0])):
    t = " ".join(w[4] for w in words)
    if (t, words[0][1] // 4) in seen: continue
    seen.add((t, words[0][1] // 4))
    print(words[0][1], words[0][0], t)
