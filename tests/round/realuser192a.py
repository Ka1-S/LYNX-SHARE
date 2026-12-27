# LYNX as a user has it (round 192a): the real program on a screen of its own, with openbox. Everything goes in by the X server's test
# events (what xdotool uses) and wmctrl, everything is read from the screen, the window manager's list, the process list and LYNX's
# exit code. For slowreal192a.py and viewcap192a.py; env: WORK (a folder with seed/ and the projects), OUT, APP, BASE_APP, REL_APP, BUILDS
import ctypes as C, glob, json, os, re, shutil, signal, subprocess as P, sys, time
from PIL import ImageGrab, ImageChops
W = os.environ['WORK']; OUT = os.environ['OUT']; HOSTS = 'lynx-plugin-host'
BUILDS = {k: v for k, v in (('rel', os.environ.get('REL_APP')), ('base', os.environ.get('BASE_APP')), ('head', os.environ.get('APP'))) if v}
if os.environ.get('BUILDS'): BUILDS = {k: v for k, v in BUILDS.items() if k in os.environ['BUILDS'].split()}
X = C.CDLL('libX11.so.6'); T = C.CDLL('libXtst.so.6'); Win = C.c_ulong; VP = C.c_void_p
X.XOpenDisplay.restype = VP; X.XOpenDisplay.argtypes = [C.c_char_p]; X.XSync.argtypes = [VP, C.c_int]
X.XKeysymToKeycode.argtypes = [VP, C.c_ulong]; X.XKeysymToKeycode.restype = C.c_ubyte; X.XStringToKeysym.argtypes = [C.c_char_p]; X.XStringToKeysym.restype = C.c_ulong
T.XTestFakeMotionEvent.argtypes = [VP, C.c_int, C.c_int, C.c_int, C.c_ulong]; T.XTestFakeButtonEvent.argtypes = [VP, C.c_uint, C.c_int, C.c_ulong]; T.XTestFakeKeyEvent.argtypes = [VP, C.c_uint, C.c_int, C.c_ulong]
ON_ERROR = C.CFUNCTYPE(C.c_int, VP, VP)(lambda d, e: 0); X.XSetErrorHandler(ON_ERROR) # (a window may go while it is read)
DN = ':98'

class Screen:
    now = None
    def __init__(s): s.d = X.XOpenDisplay(DN.encode()); assert s.d; Screen.now = s
    def move(s, x, y): T.XTestFakeMotionEvent(s.d, -1, int(x), int(y), 0); X.XSync(s.d, 0)
    def button(s, down, b=1): T.XTestFakeButtonEvent(s.d, b, int(down), 0); X.XSync(s.d, 0)
    def click(s, x, y, b=1, rest=.25): s.move(x, y); time.sleep(rest); s.button(1, b); time.sleep(.05); s.button(0, b)
    def keys(s, chord): # "ctrl+z"
        codes = [X.XKeysymToKeycode(s.d, X.XStringToKeysym({'ctrl': 'Control_L', 'shift': 'Shift_L', 'alt': 'Alt_L'}.get(k, k).encode())) for k in chord.split('+')]
        for c in codes: T.XTestFakeKeyEvent(s.d, c, 1, 0)
        for c in codes[::-1]: T.XTestFakeKeyEvent(s.d, c, 0, 0)
        X.XSync(s.d, 0)
    def drag(s, a, b, hold=.25): # a hand's drag: about 0.6 s, a moment over the target, let go; returns when it was let go
        s.move(*a); time.sleep(.2); s.button(1); time.sleep(.12)
        for i in range(1, 21): s.move(a[0] + (b[0] - a[0]) * i / 20, a[1] + (b[1] - a[1]) * i / 20); time.sleep(.025)
        time.sleep(hold); s.move(b[0] + 1, b[1]); time.sleep(.1); s.button(0); return time.time()
    def shot(s, box=None): return ImageGrab.grab(bbox=box, xdisplay=DN).convert('RGB')

def sh(*a, **k): return P.run(a, capture_output=True, text=True, errors='replace', **k).stdout
def windows(): # the window manager's list: id, x, y, w, h, title
    o = []
    for l in sh('wmctrl', '-lG').splitlines():
        p = l.split(None, 7)
        if len(p) == 8: o.append(dict(id=p[0], x=int(p[2]), y=int(p[3]), w=int(p[4]), h=int(p[5]), name=p[7]))
    return o
def hosts(): # the plug-ins' own processes, whoever started them
    o = []
    for d in glob.glob('/proc/[0-9]*'):
        try:
            if HOSTS in open(d + '/cmdline').read() and open(d + '/stat').read().rsplit(')', 1)[1].split()[0] != 'Z': o.append(int(d[6:]))
        except OSError: pass
    return o
def until(f, limit, step=.01):
    t = time.time()
    while time.time() - t < limit:
        v = f()
        if v: return v
        time.sleep(step)
    return None

class Lynx:
    n = 0
    def __init__(s, build, row, project='one', env={}, pictures=True, scale=100, test_mode=False):
        Lynx.n += 1; s.build, s.row, s.pictures = build, row, pictures; s.home = '%s/run-%03d-%s-%s' % (W, Lynx.n, row, build); s.shots = 0
        shutil.copytree(W + '/seed', s.home, symlinks=True); s.prof = s.home + '/prof/LYNX'; s.log = s.home + '/slow.log'
        s.project = s.home + '/%s.lynx' % project; shutil.copy(W + '/%s.lynx' % project, s.project)
        e = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'PULSE_SERVER', 'LYNX_TEST_MODE')}
        e.update(DISPLAY=DN, HOME=s.home, XDG_CONFIG_HOME=s.home + '/.config', LYNX_PROFILE_DIR=s.home + '/prof', LYNX_OFFLINE='1', LYNX_NO_FL='1', LYNX_UI_SCALE=str(scale),
                 LYNX_TEST_SLOW_LOG=s.log, LYNX_SANDBOX_LOG=s.home + '/sandbox.log', **{k: str(v) for k, v in env.items()})
        if test_mode: e['LYNX_TEST_MODE'] = '1' # (a window of a fixed size, no questions)
        s.p = P.Popen([BUILDS[build], s.project], env=e, cwd=s.home, stdout=open(s.home + '/out.txt', 'w'), stderr=P.STDOUT)
        if not until(lambda: s.main(), 60, .2): s.shot('no-window'); raise Exception('no main window')
        time.sleep(6); Screen.now.keys('Escape'); time.sleep(.6)
    def alive(s): return s.p.poll() is None
    def main(s): m = [w for w in windows() if 'LYNX SHARE' in w['name'] and w['w'] > 900]; return m[0] if m else None
    def others(s): return [w for w in windows() if not ('LYNX SHARE' in w['name'] and w['w'] > 900)]
    def shot(s, name):
        if s.pictures: s.shots += 1; Screen.now.shot().save('%s/%s-%s-%d-%s.png' % (OUT, s.row, s.build, s.shots, name))
    def made(s): # how many plug-ins were made (the plug-in's own log)
        try: return sum(' made ' in l for l in open(s.log))
        except OSError: return 0
    def notes(s): a = s.prof + '/autosave'; return sorted(x for x in os.listdir(a) if x.startswith(('crash', 'hang'))) if os.path.isdir(a) else []
    def ended(s, limit=60): # exit code, seconds until LYNX was gone, seconds the plug-ins' processes outlived it, how many were left
        t = time.time()
        try: s.p.wait(limit)
        except P.TimeoutExpired: s.shot('still-there'); s.p.kill(); s.p.wait(); return dict(exit='KILLED by the check after %d s' % limit)
        gone = time.time(); left = len(hosts()); until(lambda: not hosts(), 40, .05); more = hosts()
        r = dict(exit=s.p.returncode, close_s=round(gone - t, 2), left_at_end=left, outlived_s=round(time.time() - gone, 2), left_after_40s=len(more), notes=[n for n in s.notes() if n.startswith('crash')])
        for p in more:
            try: os.kill(p, signal.SIGKILL)
            except OSError: pass
        return r
    def stop(s):
        if s.alive(): s.p.terminate(); until(lambda: not s.alive(), 10, .1)
        if s.alive(): s.p.kill(); s.p.wait()
        until(lambda: not hosts(), 15, .1)
        for p in hosts():
            try: os.kill(p, signal.SIGKILL)
            except OSError: pass

def close(L): # the window's own close button, as the window manager sends it
    m = L.main(); sh('wmctrl', '-i', '-c', m['id']) if m else None; return L.ended()

class Desk: # with Desk(w, h) as SC: an X server and openbox
    def __init__(s, w, h): s.size = w, h
    def __enter__(s):
        os.environ['DISPLAY'] = DN
        s.x = P.Popen(['Xvfb', DN, '-screen', '0', '%dx%dx24' % s.size, '-nolisten', 'tcp'], stdout=P.DEVNULL, stderr=P.DEVNULL); time.sleep(2)
        s.wm = P.Popen(['openbox', '--sm-disable'], stdout=P.DEVNULL, stderr=P.DEVNULL); time.sleep(2); return Screen()
    def __exit__(s, *a):
        for p in (s.wm, s.x): p.terminate(); p.wait()
