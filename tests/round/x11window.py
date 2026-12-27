# x11window.py <name> <seconds> <most wide> <most high> [scale]: a plain X11 window of 982 x 364 px that tells the window manager
# this largest size (0 0: none); round 193b, issue #581 (tests/round/193b-i581.sh)
import ctypes as C, sys, time
X = C.CDLL("libX11.so.6"); P, L, I, U = C.c_void_p, C.c_ulong, C.c_int, C.c_uint
class Hints(C.Structure):
    _fields_ = [("flags", C.c_long)] + [(n, I) for n in "x y w h minw minh maxw maxh winc hinc ax ay bx by bw bh gravity".split()]
X.XOpenDisplay.restype = P; X.XDefaultRootWindow.argtypes = [P]; X.XDefaultRootWindow.restype = L
X.XCreateSimpleWindow.argtypes = [P, L, I, I, U, U, U, L, L]; X.XCreateSimpleWindow.restype = L
X.XSetWMNormalHints.argtypes = [P, L, P]; X.XStoreName.argtypes = [P, L, C.c_char_p]; X.XMapWindow.argtypes = [P, L]; X.XSync.argtypes = [P, I]
name, seconds, wide, high = sys.argv[1], float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
d = X.XOpenDisplay(None); w = X.XCreateSimpleWindow(d, X.XDefaultRootWindow(d), 430, 302, 982, 364, 0, 0, 0xffffff)
h = Hints(flags=1 | 2 | 16 | (32 if wide else 0), x=430, y=302, w=982, h=364, minw=1, minh=1, maxw=wide, maxh=high)
X.XStoreName(d, w, name.encode()); X.XSetWMNormalHints(d, w, C.byref(h)); X.XMapWindow(d, w); X.XSync(d, 0); time.sleep(seconds)
