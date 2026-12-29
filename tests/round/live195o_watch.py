#!/usr/bin/env python3
"""Wait until a box of the X screen changes (round 195o), reading it as fast as X gives it.
  live195o_watch.py <x> <y> <w> <h> <timeout s> [stable ms]
Prints the wall-clock time (time.time(), seconds) of the first read that differs from the first one and stays different for
<stable ms> (default 60), then the number of reads; exit 1 on timeout. DISPLAY picks the screen."""
import ctypes, sys, time
x, y, w, h = map(int, sys.argv[1:5]); timeout = float(sys.argv[5]); stable = float(sys.argv[6]) / 1000 if len(sys.argv) > 6 else 0.06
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
    im = X.XGetImage(d, root, x, y, w, h, 0xffffffff, 2)
    if not im: return b""
    data = ctypes.string_at(im.contents.data, im.contents.bytes_per_line * h)
    X.XFree(im.contents.data); X.XFree(im)
    return data
first = read(); reads = 1; start = time.time(); since = None
while time.time() - start < timeout:
    p = read(); reads += 1
    if p != first:
        if since is None: since = time.time()
        elif time.time() - since >= stable:
            print(f"{since:.4f} {reads}"); sys.exit(0)
    else:
        since = None
    time.sleep(0.002)
print(f"timeout {reads}"); sys.exit(1)
