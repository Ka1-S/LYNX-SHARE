# Round 192a2 (#556): the rows of tests/round/slowreal192a.sh
from realuser192a import *

def song(name, fx=[], notes=[], *more): # (realuser192a's project() has one plug-in, this one notes too)
    ins = [dict(name='Master' if i == 0 else 'Insert %d' % i, volume=.8, pan=0.0, muted=False, solo=False, effects=fx if i == 1 else []) for i in range(5)]
    s = dict(format='lynx-project', version=1, bpm=120.0, beatsPerBar=4, channelGroups=[], currentPattern=0, channels=[dict(name=n, instrument='kick', volume=.8, pan=0.0, muted=False, mixer=1) for n in ('Kick', 'Kick 2')] + list(more),
             patterns=[dict(name='Pattern 1', notes=notes)], automations=[], playlist=[], playlistTrackColours=[], playlistTrackGroups=[], mixer=ins, mode='pattern')
    json.dump(s, open('%s/%s.lynx' % (W, name), 'w'), indent=1)

def seed(): # what a user has before: LYNX set up, both plug-ins found by its own scan, "always in a separate process" for them
    d = W + '/seed'; os.makedirs(d + '/prof/LYNX'); os.makedirs(d + '/.clap')
    for f in ('LYNX Test Slow.clap', 'LYNX Test Slow FX.clap'): os.symlink(W + '/clap/' + f, d + '/.clap/' + f)
    for f, t in (('setup-done.txt', '1'), ('language.txt', 'en'), ('support-note.txt', 'next=1000\nshow=0\n'), ('whats-new-shown.txt', '9.9.9'),
                 ('onboarding.txt', 'choice=\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=9\nhintsOff=0\nenlaunches=9\n'),
                 ('separate-process.txt', 'LYNX Test Slow\nLYNX Test Slow FX\n')):
        open(d + '/prof/LYNX/' + f, 'w').write(t)
    L = Lynx(next(iter(BUILDS)), 'seed', project='two', env=dict(LYNX_TEST_SLOW_CREATE=0)); x = L.prof + '/plugins.xml'
    n = until(lambda: os.path.exists(x) and open(x, errors='replace').read().count('name="LYNX Test Slow') >= 2, 90, .5)
    L.shot('scan'); ex = close(L); print('seed: scan', 'found both' if n else 'DID NOT FIND BOTH', ex, flush=True)
    time.sleep(.5); shutil.copy(x, d + '/prof/LYNX/plugins.xml')
    print('seed files:', sorted(os.listdir(L.prof)), flush=True)
    open(d + '/prof/LYNX/scan-at-start.txt', 'w').write('0')
    return bool(n)

def look(b):
    L = Lynx(b, 'look', env=dict(LYNX_TEST_SLOW_CREATE=6000)); print(b, windows(), flush=True); L.shot('start'); m = L.main(); o = (m['x'], m['y'])
    SC.keys('F6'); time.sleep(1); L.shot('F6'); SC.keys('F6'); time.sleep(.6); SC.keys('F9'); time.sleep(1); L.shot('F9')
    SC.keys('ctrl+f'); time.sleep(.6); SC.type('Test Slow'); time.sleep(1.5); L.shot('search'); SC.keys('Escape'); time.sleep(.5)
    SC.click(o[0] + 24, o[1] + 20); time.sleep(1); L.shot('File'); SC.keys('Escape'); time.sleep(.5)
    SC.click(o[0] + 1149 if False else 1149, 86); time.sleep(.8); L.shot('metronome-area'); print(b, 'end', close(L), L.notes(), flush=True)

# --- an export after a plug-in's process ended (192d's row: a set-up given up on refused every later export, or the plug-in was silent)
def level(f): # the loudest sample of a WAV file (24 bit), 0..1, in 0..0.5 s (the kick through the effect) and 1.2..1.8 s (the synth); None: no file
    try: b = open(f, 'rb').read()
    except OSError: return None
    at = {}; i = 12
    while i + 8 <= len(b): at[b[i:i + 4]] = i; i += 8 + int.from_bytes(b[i + 4:i + 8], 'little') + (b[i + 4] & 1)
    if b'data' not in at or b'fmt ' not in at: return 'no sound in it'
    i, h = at[b'data'], at[b'fmt '] + 8; rate, n, bits = int.from_bytes(b[h + 4:h + 8], 'little'), int.from_bytes(b[h + 12:h + 14], 'little'), int.from_bytes(b[h + 14:h + 16], 'little')
    d = b[i + 8:i + 8 + int.from_bytes(b[i + 4:i + 8], 'little')]; w = bits // 8
    top = lambda a, z: round(max((abs(int.from_bytes(d[j:j + w], 'little', signed=True)) for j in range(int(a * rate) * n, min(int(z * rate) * n, len(d) - w), w)), default=0) / 2 ** (bits - 1), 3)
    return [top(0, .5), top(1.2, 1.8)]

def export(L, name, limit=40): # File > Export > Wave file... by the mouse, the file's name typed, Start; seconds and loudness, or no file
    f = L.home + '/' + name + '.wav'; m = L.main(); at = lambda x, y: (m['x'] + x, m['y'] + y); SC.click(*at(24, 20)); time.sleep(.8); SC.click(*at(58, 477)); time.sleep(.8); L.shot(name + '-menu')
    SC.click(*at(380, 477)); w = until(lambda: next((w for w in windows() if w['name'] == 'Export audio'), None), 6, .1)
    if not w: L.shot(name + '-no-window'); SC.keys('Escape'); SC.keys('Escape'); return dict(file=False, level=None, why='no export window')
    time.sleep(.8); L.shot(name + '-window'); SC.keys('Return'); box = until(lambda: next((o for o in windows() if o['name'] == 'Export audio' and o['id'] != w['id']), None), 20, .1); time.sleep(1); print('     box', box, 'window', w, flush=True)
    if not box: L.shot(name + '-no-box'); SC.keys('Escape'); return dict(file=False, level=None, why='no file box')
    SC.click(w['x'] + 277, w['y'] + 525); SC.keys('ctrl+a'); time.sleep(.2); SC.type(name + '.wav'); time.sleep(.4); L.shot(name + '-typed')
    t = time.time(); SC.click(w['x'] + 585, w['y'] + 563); until(lambda: os.path.exists(f) and os.path.getsize(f) > 44 or any('Could not export' in w['name'] for w in windows()), limit, .1); came = os.path.exists(f); r = dict(seconds=round(time.time() - t, 1)); time.sleep(2); L.shot(name + '-end')
    r.update(file=bool(came), level=level(f)); r['windows'] = [w['name'] for w in L.others()]
    for i in range(3):
        if L.others(): SC.keys('Escape'); time.sleep(.6)
    return r

def found(name): # a plug-in the seed's scan found, as a project names it
    x = open(W + '/seed/prof/LYNX/plugins.xml', errors='replace').read(); m = re.search(r'<PLUGIN\b[^>]*name="%s"[^>]*>' % name, x)[0]; a = dict(re.findall(r'(\w+)="([^"]*)"', m)); h = 0
    for c in a['file']: h = (h * 31 + ord(c)) & 0xffffffff
    return dict(id='%s-%s-%x-%s' % (a['format'], a['name'], h, a['uniqueId']), name=a['name'], state='', detached=True, separateProcess=True)

def lost(b, row): # a kick through the effect, then the synth; both processes are killed. lost-idle: while nothing happens; lost-setup: while they are set
    # up again after an export; lost-gone: and the effect's file is gone too, so it can't start again
    during = row == 'lost-setup'; clap = W + '/clap/LYNX Test Slow FX.clap'
    song('fx', [dict(kind='plugin', on=True, params=[], plugin=found('LYNX Test Slow FX'))], [[0, 480, 0, 60, .8], [1920, 1800, 2, 60, .8]], dict(name='Synth', instrument='plugin', volume=.8, pan=0.0, muted=False, mixer=2, plugin=found('LYNX Test Slow')))
    L = Lynx(b, row, project='fx', env=dict(LYNX_TEST_SLOW_GAIN=.25, **(dict(LYNX_TEST_SLOW_ACTIVATE=20000) if during else {}))); r = dict(build=b, row=L.row, hosts=len(hosts()))
    try:
        L.shot('start'); r['before'] = export(L, 'one', 90)
        for p in hosts(): kill(p)
        if row == 'lost-gone': os.rename(clap, clap + '.away')
        time.sleep(1.5); L.shot('killed'); r['prompt'] = [w['name'] for w in L.others()]
        for i in range(3):
            if L.others(): SC.keys('Escape'); time.sleep(.8)
        r['after'] = export(L, 'two', 90); r['again'] = export(L, 'three', 90); r['alive'] = L.alive(); r.update(close(L))
    except Exception as e: r['error'] = repr(e)
    finally:
        L.stop()
        if os.path.exists(clap + '.away'): os.rename(clap + '.away', clap)
    # both plug-ins can start again: both later exports are the same as the first one, none without a plug-in, none refused. One can't:
    # no file, and LYNX says so (the picture <n>-two-end shows whether it names the plug-in)
    whole = r.get('before', {}).get('level'); as_first = lambda e: e.get('level') == whole; told = lambda e: e.get('file') is False and any('Could not export' in w for w in e.get('windows', []))
    r['ok'] = isinstance(whole, list) and min(whole) > 0 and all((told if row == 'lost-gone' else as_first)(r.get(k, {})) for k in ('after', 'again')) and r.get('exit') == 0
    print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True); return r['ok']

def main():
    global SC
    with Desk(1920, 1080) as SC:
        song('one'); song('two')
        if not seed(): return 1
        rows = os.environ.get('ROWS', 'lost-idle lost-setup lost-gone').split()
        for b in BUILDS if 'look' in rows else (): look(b)
        bad = {b: 0 for b in BUILDS}
        for name in ('lost-idle', 'lost-setup', 'lost-gone'):
            for b in BUILDS if name in rows else (): bad[b] += not lost(b, name)
        print('red: %s' % bad); return 1 if bad.get('head') else 0
sys.exit(main())
