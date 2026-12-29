# LYNX as a user has it (round 192a): the real program on a screen of its own, with openbox. Everything goes in by the X server's test
# events (what xdotool uses) and requests to the window manager, everything is read from the screen, the window manager's list, the process list and LYNX's
# exit code. For slowreal192a.py, viewcap192a.py and closeslow192a.py; env: WORK (a folder with seed/ and the projects), OUT, APP, BASE_APP, REL_APP, BUILDS
import ctypes as C, glob, html, json, os, re, shutil, signal, subprocess as P, sys, time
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
    def type(s, text): # by the keys, one by one
        names = {' ': 'space', '/': 'slash', '-': 'minus', '.': 'period', '_': 'underscore'}
        for ch in text: s.keys(('shift+' if ch.isupper() or ch == '_' else '') + names.get(ch, ch)); time.sleep(.03)
    def drag(s, a, b, hold=.25): # a hand's drag: about 0.6 s, a moment over the target, let go; returns when it was let go
        s.move(*a); time.sleep(.2); s.button(1); time.sleep(.12)
        for i in range(1, 21): s.move(a[0] + (b[0] - a[0]) * i / 20, a[1] + (b[1] - a[1]) * i / 20); time.sleep(.025)
        time.sleep(hold); s.move(b[0] + 1, b[1]); time.sleep(.1); s.button(0); return time.time()
    def shot(s, box=None): return ImageGrab.grab(bbox=box, xdisplay=DN).convert('RGB')

def sh(*a, **k): return P.run(a, capture_output=True, text=True, errors='replace', **k).stdout
class Event(C.Structure): _fields_ = [('type', C.c_int), ('serial', C.c_ulong), ('send', C.c_int), ('d', VP), ('w', Win), ('t', C.c_ulong), ('format', C.c_int), ('l', C.c_long * 5), ('pad', C.c_long * 24)]
X.XInternAtom.argtypes = [VP, C.c_char_p, C.c_int]; X.XInternAtom.restype = Win; X.XDefaultRootWindow.argtypes = [VP]; X.XDefaultRootWindow.restype = Win; X.XFree.argtypes = [VP]
X.XSendEvent.argtypes = [VP, Win, C.c_int, C.c_long, VP]; X.XGetGeometry.argtypes = [VP, Win, VP, VP, VP, VP, VP, VP, VP]; X.XTranslateCoordinates.argtypes = [VP, Win, Win, C.c_int, C.c_int, VP, VP, VP]
X.XGetWindowProperty.argtypes = [VP, Win, Win, C.c_long, C.c_long, C.c_int, Win, VP, VP, VP, VP, VP]
def prop(w, name): # a window's property as bytes (32-bit items take 8 each)
    d = Screen.now.d; t, f, n, left, v = Win(), C.c_int(), C.c_ulong(), C.c_ulong(), VP()
    if X.XGetWindowProperty(d, w, X.XInternAtom(d, name.encode(), 0), 0, 4096, 0, 0, C.byref(t), C.byref(f), C.byref(n), C.byref(left), C.byref(v)) or not v: return b''
    o = C.string_at(v, n.value * {8: 1, 16: 2, 32: 8}.get(f.value, 0)); X.XFree(v); return o
def windows(): # the window manager's list: id, x, y, w, h (without its frame), title
    d = Screen.now.d; root = X.XDefaultRootWindow(d); ids = prop(root, '_NET_CLIENT_LIST'); o = []
    for i in range(0, len(ids), 8):
        w = int.from_bytes(ids[i:i + 8], 'little'); r, c, x, y = Win(), Win(), C.c_int(), C.c_int(); W_, H_, b, depth = C.c_uint(), C.c_uint(), C.c_uint(), C.c_uint()
        if not X.XGetGeometry(d, w, C.byref(r), C.byref(x), C.byref(y), C.byref(W_), C.byref(H_), C.byref(b), C.byref(depth)): continue
        X.XTranslateCoordinates(d, w, root, 0, 0, C.byref(x), C.byref(y), C.byref(c))
        o.append(dict(id=w, x=x.value, y=y.value, w=W_.value, h=H_.value, name=(prop(w, '_NET_WM_NAME') or prop(w, 'WM_NAME')).decode('utf8', 'replace')))
    return o
def ask(w, what): # the window manager: '_NET_CLOSE_WINDOW' (its close button, a taskbar) or '_NET_ACTIVE_WINDOW'
    d = Screen.now.d; e = Event(type=33, w=w, t=X.XInternAtom(d, what.encode(), 0), format=32); e.l[0 if what == '_NET_ACTIVE_WINDOW' else 1] = 2
    X.XSendEvent(d, X.XDefaultRootWindow(d), 0, (1 << 19) | (1 << 20), C.byref(e)); X.XSync(d, 0)
OWN = {} # the plug-ins' processes seen by hosts(): number -> when it started
def started(pid): # when the process with this number started, if it is a plug-in's process of a LYNX of this check; else None
    try:
        name, env, stat = (open('/proc/%d/%s' % (pid, f), 'rb').read() for f in ('cmdline', 'environ', 'stat')); stat = stat.rsplit(b')', 1)[1].split()
        return stat[19] if HOSTS.encode() in name and ('HOME=' + W + '/').encode() in env and stat[0] != b'Z' else None
    except OSError: return None
def hosts(): # the plug-ins' processes of the LYNX under test (its home folder is this check's own); never another LYNX's on this computer
    o = {int(d[6:]): started(int(d[6:])) for d in glob.glob('/proc/[0-9]*')}; o = {p: s for p, s in o.items() if s}; OWN.update(o); return list(o)
def kill(pid): # only a process recorded above that is still the same one
    if OWN.get(pid) and started(pid) == OWN[pid]:
        try: os.kill(pid, signal.SIGKILL)
        except OSError: pass
def until(f, limit, step=.01):
    t = time.time()
    while time.time() - t < limit:
        v = f()
        if v: return v
        time.sleep(step)
    return None

class Lynx:
    n = 0
    def __init__(s, build, row, project='one', env={}, pictures=True, scale=100, test_mode=False, ready=None):
        Lynx.n += 1; s.build, s.row, s.pictures = build, row, pictures; s.home = '%s/run-%03d-%s-%s' % (W, Lynx.n, row, build); s.shots = 0
        shutil.copytree(W + '/seed', s.home, symlinks=True); s.prof = s.home + '/prof/LYNX'; s.log = s.home + '/slow.log'
        s.project = s.home + '/%s.lynx' % project; shutil.copy(W + '/%s.lynx' % project, s.project)
        e = {k: v for k, v in os.environ.items() if k not in ('WAYLAND_DISPLAY', 'PULSE_SERVER', 'LYNX_TEST_MODE')}
        e.update(DISPLAY=DN, HOME=s.home, XDG_CONFIG_HOME=s.home + '/.config', LYNX_PROFILE_DIR=s.home + '/prof', LYNX_OFFLINE='1', LYNX_NO_FL='1', LYNX_UI_SCALE=str(scale),
                 LYNX_TEST_SLOW_LOG=s.log, LYNX_SANDBOX_LOG=s.home + '/sandbox.log', **{k: str(v) for k, v in env.items()})
        if test_mode: e['LYNX_TEST_MODE'] = '1' # (a window of a fixed size, no questions)
        if ready: ready(s) # (its folders are there, LYNX does not run yet)
        s.env = e; s.p = P.Popen([BUILDS[build], s.project], env=e, cwd=s.home, stdout=open(s.home + '/out.txt', 'w'), stderr=P.STDOUT)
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
        try: s.p.wait(15)
        except P.TimeoutExpired: s.stacks('15s')
        try: s.p.wait(max(1, limit - (time.time() - t)))
        except P.TimeoutExpired: s.stacks('%ds' % limit); s.shot('still-there'); s.p.kill(); s.p.wait(); return dict(exit='KILLED by the check after %d s' % limit)
        gone = time.time(); left = len(hosts()); until(lambda: not hosts(), 40, .05); more = hosts()
        r = dict(exit=s.p.returncode, close_s=round(gone - t, 2), left_at_end=left, outlived_s=round(time.time() - gone, 2), left_after_40s=len(more), notes=[n for n in s.notes() if n.startswith('crash')])
        for p in more: kill(p)
        return r
    def stacks(s, name): # what every thread of a LYNX that does not end is doing (gdb: the variable GDB, or the one installed)
        gdb = os.environ.get('GDB') or shutil.which('gdb')
        if gdb: open('%s/%s-%s-stacks-%s.txt' % (OUT, s.row, s.build, name), 'w').write(sh(gdb, '-batch', '-nx', '-p', str(s.p.pid), '-ex', 'thread apply all bt 16'))
    def stop(s):
        if s.alive(): s.p.terminate(); until(lambda: not s.alive(), 10, .1)
        if s.alive(): s.p.kill(); s.p.wait()
        until(lambda: not hosts(), 15, .1)
        for p in hosts(): kill(p)

def close(L): # the window's own close button, as the window manager sends it
    m = L.main(); ask(m['id'], '_NET_CLOSE_WINDOW') if m else None; return L.ended()

class Desk: # with Desk(w, h) as SC: an X server and openbox
    def __init__(s, w, h): s.size = w, h
    def __enter__(s):
        os.environ['DISPLAY'] = DN
        s.x = P.Popen(['Xvfb', DN, '-screen', '0', '%dx%dx24' % s.size, '-nolisten', 'tcp'], stdout=P.DEVNULL, stderr=P.DEVNULL); time.sleep(2)
        s.wm = P.Popen(['openbox', '--sm-disable'], stdout=P.DEVNULL, stderr=P.DEVNULL); time.sleep(2); return Screen()
    def __exit__(s, *a):
        for p in (s.wm, s.x): p.terminate(); p.wait()

# --- a project with one of the test plug-ins that have a window (tests/round/testviews192a.sh), in a mixer slot
SLOT, NOTIPS = (1463, 644), (1613, 729) # (from the main window's corner at 100 %, in the window a test start has)
FILES = {'VST3': 'LYNX Test Crash', 'CLAP': 'LYNX Test Child', 'VST': 'LYNX Test SC', 'LV2': 'lynx_test_view.lv2'}

def known(xml):
    o = {}
    for m in re.finditer(r'<PLUGIN\b.*?/>', xml, re.S):
        a = {k: html.unescape(v) for k, v in re.findall(r'(\w+)="([^"]*)"', m[0])}; h = 0
        for c in a['file']: h = (h * 31 + ord(c)) & 0xffffffff
        f = 'VST' if a['format'].startswith('VST') and a['format'] != 'VST3' else a['format']
        if f in FILES and (f == 'LV2' and 'lynx' in a['file'] or FILES[f] in a['file']): o[f] = dict(id='%s-%s-%x-%s' % (a['format'], a['name'], h, a['uniqueId']), name=a['name'])
    return o

def mixer(L, k=1): # the Mixer is on the screen (its empty part, left of where a notice comes up, has one colour; the Playlist has lines there); F9 if it is not. False: it did not come
    def there():
        m = L.main()
        if m is None: return False
        c = Screen.now.shot((int(m['x'] + 760 * k), int(m['y'] + 640 * k), int(m['x'] + 1220 * k), int(m['y'] + 880 * k))).getcolors(4); return c is not None and len(c) == 1
    for i in range(3):
        if until(there, 3, .3): return True
        m = L.main()
        if m is None: return False
        ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.5); Screen.now.keys('F9'); time.sleep(1.5)
    return there()

def project(plugin=None, sep=False):
    ref = dict(plugin or {}, state='', detached=True, **(dict(separateProcess=True) if sep else {}))
    ins = [dict(name='Master' if i == 0 else 'Insert %d' % i, volume=.8, pan=0.0, muted=False, solo=False, effects=[dict(kind='plugin', on=True, params=[], plugin=ref)] if plugin and i == 1 else []) for i in range(5)]
    s = dict(format='lynx-project', version=1, bpm=120.0, beatsPerBar=4, channelGroups=[], currentPattern=0, channels=[dict(name='Kick', instrument='kick', volume=.8, pan=0.0, muted=False, mixer=0)],
             patterns=[dict(name='Pattern 1', notes=[])], automations=[], playlist=[], playlistTrackColours=[], playlistTrackGroups=[], mixer=ins, mode='pattern')
    json.dump(s, open(W + '/one.lynx', 'w'), indent=1)

def seed():
    d = W + '/seed'; os.makedirs(d + '/prof/LYNX'); project()
    for f, t in (('setup-done.txt', '1'), ('language.txt', 'en'), ('support-note.txt', 'next=1000\nshow=0\n'),
                 ('onboarding.txt', 'choice=\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=9\nhintsOff=0\nenlaunches=9\n')):
        open(d + '/prof/LYNX/' + f, 'w').write(t)
    L = Lynx(next(iter(BUILDS)), 'seed'); x = L.prof + '/plugins.xml'; found = lambda: known(open(x, errors='replace').read()) if os.path.exists(x) else {}
    until(lambda: len(found()) == 4, 90, .5); f = found(); L.shot('scan'); L.stop()
    # (the plug-ins stay where that start found them)
    shutil.copy(x, d + '/prof/LYNX/plugins.xml'); open(d + '/prof/LYNX/scan-at-start.txt', 'w').write('0')
    for q in ('.lv2', '.vst3', '.clap', '.vst'): shutil.rmtree(d + '/' + q); os.symlink(L.home + '/' + q, d + '/' + q)
    print('seed: found', f, flush=True); return f

class Tree: # the root's own windows (a menu is none the window manager knows)
    class Attr(C.Structure): _fields_ = [(n, C.c_int) for n in ('x', 'y', 'w', 'h', 'b', 'd')] + [('visual', VP), ('root', Win)] + [(n, C.c_int) for n in ('kind', 'bg', 'wg', 'store')] + [('planes', Win), ('pixel', Win), ('under', C.c_int), ('map', Win), ('installed', C.c_int), ('state', C.c_int), ('rest', C.c_char * 200)]
    def __init__(s):
        s.d = Screen.now.d; X.XDefaultRootWindow.restype = Win; X.XDefaultRootWindow.argtypes = [VP]; s.root = X.XDefaultRootWindow(s.d)
        X.XQueryTree.argtypes = [VP, Win, C.POINTER(Win), C.POINTER(Win), C.POINTER(C.POINTER(Win)), C.POINTER(C.c_uint)]; X.XGetWindowAttributes.argtypes = [VP, Win, VP]; X.XFree.argtypes = [VP]
    def kids(s):
        r, p, k, n = Win(), Win(), C.POINTER(Win)(), C.c_uint(); X.XQueryTree(s.d, s.root, r, p, k, n); o = [k[i] for i in range(n.value)]
        if k: X.XFree(k)
        return o
    def geo(s, w):
        a = Tree.Attr(); return (a.x, a.y, a.w, a.h) if X.XGetWindowAttributes(s.d, w, C.byref(a)) else None
    def visible(s, w): # the same, only while it is on the screen
        a = Tree.Attr(); return (a.x, a.y, a.w, a.h) if X.XGetWindowAttributes(s.d, w, C.byref(a)) and a.state == 2 else None

def answers(L, k=1): # LYNX's File menu by a click: seconds until its window is there
    m = L.main()
    if m is None: return None
    r = Tree(); before = set(r.kids()); Screen.now.click(m['x'] + 24 * k, m['y'] + 20 * k); t = time.time()
    came = until(lambda: any(g[2] > 100 and g[3] > 200 for g in map(r.geo, set(r.kids()) - before) if g), 10); s = round(time.time() - t, 2); L.shot('menu'); Screen.now.keys('Escape'); return s if came else None
