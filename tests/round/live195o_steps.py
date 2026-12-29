#!/usr/bin/env python3
"""The Channel rack's step buttons on screen, and what happens to them (round 195o).
  live195o_steps.py find <png> <y> <x from> [count=16]   -> JSON [[x, y, w, h], ...]: the step buttons on the row at y, right of x
  live195o_steps.py mark <png> <cells.json>... <out.png>  -> the picture with every found button outlined (to check by eye)
  live195o_steps.py log <cells.json> <stop file> <out.tsv> -> every change of a button: "<time> <cell> <brightness>" until the stop file
     (cells.json: {"row name": [[x, y, w, h] ...], ...}; time = time.time(); DISPLAY picks the screen)
  live195o_steps.py state <cells.json>                     -> one line per row: the brightness of each button now
  live195o_steps.py echo <cells.json> <from row> <to row> <until> <out.tsv>
     -> each time a button of <from row> changes, click the same button of <to row> (xdotool), until the time <until>
A button is read as the mean brightness of its middle (the edges carry hover and focus rings)."""
import ctypes, json, os, subprocess, sys, time
def ppm(png):
    raw = subprocess.run(["convert", png, "-depth", "8", "rgb:-"], capture_output=True, check=True).stdout
    w, h = map(int, subprocess.run(["identify", "-format", "%w %h", png], capture_output=True, text=True, check=True).stdout.split())
    return raw, w, h
def runs(line):
    out, start = [], 0
    for i in range(1, len(line) + 1):
        if i == len(line) or max(abs(a - b) for a, b in zip(line[i], line[start])) > 18:
            out.append((start, i - start, line[start])); start = i
    return out
mode = sys.argv[1]
if mode == "dots":
    # the Playlist's track rows by their green "on" dots: live195o_steps.py dots <png> <x0> <x1> <y0> <y1> -> "x y" of each dot
    png, x0, x1, y0, y1 = sys.argv[2], *map(int, sys.argv[3:7])
    raw, w, h = ppm(png)
    found = []
    for x in range(x0, x1):
        ys = [y for y in range(y0, y1) if (lambda p: p[1] > 150 and p[0] < 120 and p[2] < 170)(raw[(y * w + x) * 3:(y * w + x) * 3 + 3])]
        runs, start = [], None
        for a, b in zip([None] + ys, ys + [None]):
            if b is None or a is None or b != a + 1:
                if a is not None and start is not None: runs.append((start, a))
                start = b
        if len(runs) >= 6: found = [(x, (r0 + r1) // 2) for r0, r1 in runs]; break
    for x, y in found: print(x, y)
    sys.exit(0 if found else 1)
if mode == "find":
    png, y, x0 = sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); count = int(sys.argv[5]) if len(sys.argv) > 5 else 16
    raw, w, h = ppm(png)
    best = []
    for dy in (0, -2, 2, -4, 4):
        yy = y + dy
        line = [tuple(raw[(yy * w + x) * 3:(yy * w + x) * 3 + 3]) for x in range(x0, w)]
        segs = [s for s in runs(line) if 8 <= s[1] <= 60]
        for i in range(len(segs)):
            chain = [segs[i]]
            for s in segs[i + 1:]:
                last = chain[-1]
                period = (chain[1][0] - chain[0][0]) if len(chain) > 1 else None
                gap = s[0] - last[0]
                if abs(s[1] - chain[0][1]) <= 2 and gap > last[1] and gap <= 3 * last[1] + 12 and (period is None or abs(gap - period) <= 3 or abs(gap - period) <= period * 0.6):
                    chain.append(s)
                elif s[0] - last[0] > 3 * last[1] + 40:
                    break
            if len(chain) > len(best): best = [(x0 + c[0], c[1]) for c in chain]; by = yy
        if len(best) >= count: break
    if len(best) < count: sys.exit(f"only {len(best)} buttons found")
    best = best[:count]
    # the button's height: up and down from the row while the colour stays
    def colour(x, yy): return tuple(raw[(yy * w + x) * 3:(yy * w + x) * 3 + 3])
    cx = best[0][0] + best[0][1] // 2; c0 = colour(cx, by); top = by; bottom = by
    while top > 0 and max(abs(a - b) for a, b in zip(colour(cx, top - 1), c0)) <= 18: top -= 1
    while bottom < h - 1 and max(abs(a - b) for a, b in zip(colour(cx, bottom + 1), c0)) <= 18: bottom += 1
    print(json.dumps([[x, top, bw, bottom - top + 1] for x, bw in best]))
elif mode == "mark":
    png, files, out = sys.argv[2], sys.argv[3:-1], sys.argv[-1]
    draw = []
    for f in files:
        cells = json.load(open(f))
        for row in (cells.values() if isinstance(cells, dict) else [cells]):
            for x, y, bw, bh in row: draw += ["-draw", f"rectangle {x - 1},{y - 1} {x + bw},{y + bh}"]
    subprocess.run(["convert", png, "-fill", "none", "-stroke", "#00ff00"] + draw + [out], check=True)
else:
    cells = json.load(open(sys.argv[2]))
    X = ctypes.CDLL("libX11.so.6")
    class Image(ctypes.Structure):
        _fields_ = [("width", ctypes.c_int), ("height", ctypes.c_int), ("xoffset", ctypes.c_int), ("format", ctypes.c_int), ("data", ctypes.POINTER(ctypes.c_ubyte)),
                    ("byte_order", ctypes.c_int), ("bitmap_unit", ctypes.c_int), ("bitmap_bit_order", ctypes.c_int), ("bitmap_pad", ctypes.c_int), ("depth", ctypes.c_int),
                    ("bytes_per_line", ctypes.c_int), ("bits_per_pixel", ctypes.c_int)]
    X.XOpenDisplay.restype = ctypes.c_void_p; X.XDefaultRootWindow.restype = ctypes.c_ulong; X.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
    X.XGetImage.restype = ctypes.POINTER(Image)
    X.XGetImage.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int, ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int]
    X.XFree.argtypes = [ctypes.c_void_p]
    d = X.XOpenDisplay(None) or sys.exit("no display"); root = X.XDefaultRootWindow(d)
    allc = [(name, i, c) for name, row in cells.items() for i, c in enumerate(row)]
    bx0 = min(c[0] for _, _, c in allc); by0 = min(c[1] for _, _, c in allc)
    bx1 = max(c[0] + c[2] for _, _, c in allc); by1 = max(c[1] + c[3] for _, _, c in allc)
    bw, bh = bx1 - bx0, by1 - by0
    def read():
        im = X.XGetImage(d, root, bx0, by0, bw, bh, 0xffffffff, 2)
        if not im: return None
        bpl = im.contents.bytes_per_line; data = ctypes.string_at(im.contents.data, bpl * bh)
        X.XFree(im.contents.data); X.XFree(im)
        vals = {}
        for name, i, (x, y, cw, ch) in allc:
            s = n = 0
            for yy in range(y - by0 + ch // 3, y - by0 + ch - ch // 3):
                row = data[yy * bpl + (x - bx0 + cw // 4) * 4: yy * bpl + (x - bx0 + cw - cw // 4) * 4]
                s += sum(row[k] + row[k + 1] + row[k + 2] for k in range(0, len(row), 4)); n += len(row) // 4
            vals[(name, i)] = round(s / max(1, 3 * n))
        return vals
    if mode == "state":
        v = read()
        for name, row in cells.items(): print(name, " ".join(str(v[(name, i)]) for i in range(len(row))))
        sys.exit(0)
    if mode == "echo":
        src, dst, until, out = sys.argv[3], sys.argv[4], float(sys.argv[5]), sys.argv[6]
        last = read()
        with open(out, "a") as f:
            while time.time() < until:
                v = read(); t = time.time()
                if v is None: continue
                for (name, i), b in v.items():
                    if name == src and abs(b - last[(name, i)]) > 12:
                        last[(name, i)] = b
                        x, y, cw, ch = cells[dst][i]
                        subprocess.run(["xdotool", "mousemove", str(x + cw // 2), str(y + ch // 2), "click", "1", "mousemove", "1910", "1070"])
                        print(f"{t:.4f} saw {src}:{i} -> clicked {dst}:{i} at {time.time():.4f}", file=f, flush=True)
                time.sleep(0.003)
        sys.exit(0)
    stop, out = sys.argv[3], sys.argv[4]
    last = read()
    with open(out, "a") as f:
        print(f"{time.time():.4f} start " + " ".join(f"{k[0]}:{k[1]}={v}" for k, v in last.items()), file=f, flush=True)
        while not os.path.exists(stop):
            v = read(); t = time.time()
            if v is None: continue
            for k, b in v.items():
                if abs(b - last[k]) > 12:
                    print(f"{t:.4f} {k[0]}:{k[1]} {last[k]}->{b}", file=f, flush=True); last[k] = b
            time.sleep(0.003)
