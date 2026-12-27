# Round 192a (#567): the rows of tests/round/viewcap192a.sh. A plug-in's window is opened by a click on its mixer slot:
#   greedy   its view asks for twice its size again and again
#   options  LYNX's own options page of the plug-in is opened and left three times (0.1.35.1 at 200 %, ZL Equalizer 2 as LV2: the
#            window doubled with each answer until LYNX crashed)
# LYNX has to live, answer a click, keep every window within twice the screen and its memory within bounds, and close with code 0.
import html
from realuser192a import *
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
    L = Lynx('rel', 'seed'); x = L.prof + '/plugins.xml'; found = lambda: known(open(x, errors='replace').read()) if os.path.exists(x) else {}
    until(lambda: len(found()) == 4, 90, .5); f = found(); L.shot('scan'); L.stop()
    # (the plug-ins stay where that start found them)
    shutil.copy(x, d + '/prof/LYNX/plugins.xml'); open(d + '/prof/LYNX/scan-at-start.txt', 'w').write('0')
    for q in ('.lv2', '.vst3', '.clap', '.vst'): shutil.rmtree(d + '/' + q); os.symlink(L.home + '/' + q, d + '/' + q)
    print('seed: found', f, flush=True); return f

def peak(L): # MB: the most memory LYNX and its plug-ins' processes ever had
    o = 0
    for p in [L.p.pid] + hosts():
        try: o += int(re.search(r'VmHWM:\s+(\d+)', open('/proc/%d/status' % p).read())[1]) // 1024
        except (OSError, TypeError): pass
    return o

def answers(L, k): # LYNX's File menu by a click: seconds until its window is there
    m = L.main()
    if m is None: return None
    r = Tree(); before = set(r.kids()); Screen.now.click(m['x'] + 24 * k, m['y'] + 20 * k); t = time.time()
    came = until(lambda: any(g[2] > 100 and g[3] > 200 for g in map(r.geo, set(r.kids()) - before) if g), 10); s = round(time.time() - t, 2); Screen.now.keys('Escape'); return s if came else None

class Tree: # the root's own windows (a menu is none the window manager knows)
    class Attr(C.Structure): _fields_ = [(n, C.c_int) for n in ('x', 'y', 'w', 'h', 'b', 'd')] + [('rest', C.c_char * 200)]
    def __init__(s):
        s.d = Screen.now.d; X.XDefaultRootWindow.restype = Win; X.XDefaultRootWindow.argtypes = [VP]; s.root = X.XDefaultRootWindow(s.d)
        X.XQueryTree.argtypes = [VP, Win, C.POINTER(Win), C.POINTER(Win), C.POINTER(C.POINTER(Win)), C.POINTER(C.c_uint)]; X.XGetWindowAttributes.argtypes = [VP, Win, VP]; X.XFree.argtypes = [VP]
    def kids(s):
        r, p, k, n = Win(), Win(), C.POINTER(Win)(), C.c_uint(); X.XQueryTree(s.d, s.root, r, p, k, n); o = [k[i] for i in range(n.value)]
        if k: X.XFree(k)
        return o
    def geo(s, w):
        a = Tree.Attr(); return (a.x, a.y, a.w, a.h) if X.XGetWindowAttributes(s.d, w, C.byref(a)) else None

def row(build, kind, fmt, plugin, sep, scale):
    k = scale / 100; size = (1920, 1080) if scale == 100 else (3840, 2160); tag = '%s-%s-%s-%d' % (kind, fmt, 'apart' if sep else 'inside', scale)
    project(plugin, sep); r = dict(build=build, row=tag, largest=(0, 0), opened=False, trips=0); big = [0, 0]
    with Desk(*size) as SC:
        L = None
        try:
            L = Lynx(build, tag, env=dict(LYNX_TEST_VIEW_KIND='greedy' if kind == 'greedy' else ''), scale=scale, test_mode=True)
            mine = lambda: [w for w in L.others() if plugin['name'] in w['name']]
            def watch(sec):
                t = time.time()
                while time.time() - t < sec and L.alive():
                    for w in mine(): r['opened'] = True; big[0] = max(big[0], w['w']); big[1] = max(big[1], w['h'])
                    time.sleep(.05)
            m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0] * k, m['y'] + NOTIPS[1] * k); time.sleep(.7)
            m = L.main(); SC.click(m['x'] + SLOT[0] * k, m['y'] + SLOT[1] * k); watch(10 if kind == 'greedy' else 4); L.shot('open')
            if kind == 'options' and mine():
                for i in range(3):
                    if not (L.alive() and mine()): break
                    w = mine()[0]; SC.click(w['x'] + 84 * k, w['y'] + 23 * k); watch(2)
                    if not (L.alive() and mine()): break
                    w = mine()[0]; SC.click(w['x'] + 43 * k, w['y'] + 23 * k); watch(3); r['trips'] = i + 1
                L.shot('after')
            r['alive'] = L.alive(); r['peak_mb'] = peak(L) if L.alive() else None; r['answers_s'] = answers(L, k) if L.alive() else None
            r.update(close(L) if L.alive() else dict(exit=L.p.returncode)); r['notes'] = [n[:5] for n in L.notes()]
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop(); shutil.rmtree(L.home + '/prof', ignore_errors=True)
    r['largest'] = tuple(big)
    r['ok'] = bool(r['opened'] and r.get('alive') and r.get('answers_s') is not None and r['answers_s'] < 3 and big[0] <= 2 * size[0] and big[1] <= 2 * size[1]
                   and (r['peak_mb'] or 9e9) < 2000 and r.get('exit') == 0 and 'crash' not in r['notes'] and (kind == 'greedy' or r['trips'] == 3))
    print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True); return r

def main():
    with Desk(1920, 1080): plugins = seed()
    if len(plugins) < 4: print('not every format was found'); return 2
    bad = {b: 0 for b in BUILDS}; n = 0
    for kind, scales, modes in (('greedy', (100, 200), (False, True)), ('options', (150, 200), (False,))):
        for fmt in ('LV2', 'VST3', 'CLAP', 'VST'):
            for scale in scales:
                for sep in modes:
                    n += 1
                    for b in BUILDS: bad[b] += not row(b, kind, fmt, plugins[fmt], sep, scale)['ok']
    print('rows %d; red: %s' % (n, bad)); return 1 if bad['head'] else 0
sys.exit(main())
