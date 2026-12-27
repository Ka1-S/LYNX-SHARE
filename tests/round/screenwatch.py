#!/usr/bin/env python3
"""Every different picture an X screen shows in a square, read as fast as it goes until a file appears (round 193b2, issue
#415: is there a dark flash when a menu opens?). Report: when each picture came, how long it stood, and how much of the
part that changed against the first picture of its series is one single colour.
  screenwatch.py <left> <top> <width> <height> <stop file> <report> <picture prefix>   (pictures: PPM, 80 at most)"""
import ctypes, os, sys, time
from collections import Counter
left, top, w, h = map(int, sys.argv[1:5]); stop, report, prefix = sys.argv[5:8]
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
def read():
    im = X.XGetImage(d, root, left, top, w, h, 0xffffffff, 2)
    if not im: return b""
    data = ctypes.string_at(im.contents.data, im.contents.bytes_per_line * h)
    X.XFree(im.contents.data); X.XFree(im)
    return data
start, last, seen, reads = time.perf_counter(), None, [], 0
while not os.path.exists(stop) and time.perf_counter() - start < 900:
    p = read(); reads += 1
    if p != last:
        last = p
        if len(seen) < 80: seen.append(((time.perf_counter() - start) * 1000, p))
end = (time.perf_counter() - start) * 1000
def changed(a, b): # the box of what differs, and its commonest colour's share
    if len(a) != len(b): return "-"
    rows = [y for y in range(h) if a[y * w * 4:(y + 1) * w * 4] != b[y * w * 4:(y + 1) * w * 4]]
    if not rows: return "-"
    y0, y1 = rows[0], rows[-1]; x0, x1 = w, 0
    for y in rows:
        ra, rb = a[y * w * 4:(y + 1) * w * 4], b[y * w * 4:(y + 1) * w * 4]
        x0 = min(x0, next(x for x in range(w) if ra[x * 4:x * 4 + 3] != rb[x * 4:x * 4 + 3]) if ra != rb else w)
        x1 = max(x1, next(x for x in range(w - 1, -1, -1) if ra[x * 4:x * 4 + 3] != rb[x * 4:x * 4 + 3]))
    c = Counter(b[(y * w + x) * 4:(y * w + x) * 4 + 3] for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)); n = (y1 - y0 + 1) * (x1 - x0 + 1)
    colour, k = c.most_common(1)[0]
    return f"changed {x1 - x0 + 1}x{y1 - y0 + 1} at {left + x0},{top + y0}: {len(c)} colours, {100 * k / n:.1f} % #{colour[::-1].hex()}"
with open(report, "w") as f:
    print(f"{reads} reads in {end:.0f} ms ({end / max(1, reads):.2f} ms each)", file=f)
    for i, (t, p) in enumerate(seen):
        with open(f"{prefix}-{i:02d}.ppm", "wb") as out:
            out.write(b"P6 %d %d 255\n" % (w, h) + b"".join(p[k + 2:k + 3] + p[k + 1:k + 2] + p[k:k + 1] for k in range(0, len(p), 4)))
        nxt = seen[i + 1][0] if i + 1 < len(seen) else end
        print(f"{i:02d} {t:9.1f} ms  stood {nxt - t:8.1f} ms  {changed(seen[i - 1][1], p) if i else 'first'}", file=f)
