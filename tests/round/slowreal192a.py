# Round 192a2 (#556): the rows of tests/round/slowreal192a.sh
from realuser192a import *
import socket, struct

def save_button(im): # the middle of the question's red "Save" (about 74 x 26 px) in this picture of the window's middle; None: it is not there
    red = lambda p: p[0] > 200 and p[1] < 80 and p[2] < 80; runs = []
    for j in range(im.height):
        c = [i for i in range(0, im.width, 2) if red(im.getpixel((i, j)))]
        if len(c) >= 15 and 60 <= c[-1] - c[0] <= 90: # (not the box's red line on top, which is longer)
            if runs and j - runs[-1][-1][0] <= 2 and abs(runs[-1][-1][1] - c[0]) <= 6: runs[-1].append((j, c[0], c[-1]))
            else: runs.append([(j, c[0], c[-1])])
    for r in runs:
        if r[-1][0] - r[0][0] >= 15: return (r[len(r) // 2][1] + r[len(r) // 2][2]) // 2, (r[0][0] + r[-1][0]) // 2
def discard(L, limit=45): # "Save changes to ...?" on LYNX's window: "Discard" by the mouse, again while it is still there; seconds until it was asked, None: it was not
    t = time.time(); asked = None
    while L.alive() and time.time() - t < limit:
        m = L.main()
        if m is None: break
        x, y = m['x'] + m['w'] // 2, m['y'] + m['h'] // 2
        b = save_button(SC.shot((x - 300, y - 150, x + 300, y + 200)))
        if b: # ("Discard" is beside it: 84 px from middle to middle)
            asked = since(t) if asked is None else asked; SC.click(x - 300 + b[0] + 84, y - 150 + b[1]); L.answered = time.time(); time.sleep(.4); continue
        if asked is not None: break
        time.sleep(.05)
    return asked
def close(L): # the window's close button; a changed project is not saved
    m = L.main(); ask(m['id'], '_NET_CLOSE_WINDOW') if m else None; asked = discard(L); return dict(L.ended(), unsaved_s=asked)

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
    return r

# --- a plug-in dragged from the Browser onto a mixer slot, and what the user does while it loads
PLUGIN = (160, 399) # (its line under Plugin database > Effects > Installed, once those are open; from the main window's corner)
def desk(b, row, **env): # LYNX with that folder and the mixer open
    L = Lynx(b, row, test_mode=True, env=env); m = L.main()
    for p in ((95, 231), (81, 279), (98, 375)): SC.click(m['x'] + p[0], m['y'] + p[1]); time.sleep(.8)
    SC.keys('F9'); time.sleep(1.2); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.6); return L
def drop(L): # returns when it was let go
    m = L.main(); return SC.drag((m['x'] + PLUGIN[0], m['y'] + PLUGIN[1]), (m['x'] + SLOT[0], m['y'] + SLOT[1]))
def since(t): return round(time.time() - t, 2)

def loading(b): # a load of 6 s: LYNX answers meanwhile; undo and redo; the slot's window; then the end
    L = desk(b, 'loading', LYNX_TEST_SLOW_CREATE=6000); r = {}
    try:
        t = drop(L); r['answers_s'] = answers(L); L.shot('loads'); r['menu_after_s'] = since(t); r['loaded'] = bool(until(lambda: L.made() >= 1, 20)); r['loaded_s'] = since(t); time.sleep(1); L.shot('loaded')
        t = time.time(); SC.keys('ctrl+z'); r['undone'] = bool(until(lambda: not hosts(), 20)); r['undone_s'] = since(t)
        t = time.time(); SC.keys('ctrl+y'); r['redone'] = bool(until(lambda: L.made() >= 2, 20)); r['redone_s'] = since(t); time.sleep(1); r['processes'] = len(hosts())
        m = L.main(); SC.click(m['x'] + SLOT[0], m['y'] + SLOT[1]); r['window'] = bool(until(lambda: any('Slow' in w['name'] for w in L.others()), 8, .05)); L.shot('window'); r.update(close(L))
        r['ok'] = r['answers_s'] is not None and r['answers_s'] < 1 and r['loaded'] and r['undone'] and r['undone_s'] < 10 and r['redone'] and r['processes'] == 1 and r['window'] and r['exit'] == 0 and r['outlived_s'] < 10
    finally: L.stop()
    return r

def rack(b): # the instrument dragged from the Browser into the Channel rack, a load of 4 s; undo and redo; the saved project has the channel
    L = Lynx(b, 'rack', test_mode=True, env=dict(LYNX_TEST_SLOW_CREATE=4000)); r = {}
    try:
        m = L.main()
        for p in ((95, 231), (81, 255), (98, 375)): SC.click(m['x'] + p[0], m['y'] + p[1]); time.sleep(.8)
        SC.keys('F6'); time.sleep(1.2); L.shot('rack'); t = SC.drag((m['x'] + PLUGIN[0], m['y'] + PLUGIN[1]), (m['x'] + 878, m['y'] + 228)); r['answers_s'] = answers(L); L.shot('loads')
        r['loaded'] = bool(until(lambda: L.made() >= 1, 20)); r['loaded_s'] = since(t); time.sleep(1); L.shot('loaded'); SC.keys('ctrl+z'); r['undone'] = bool(until(lambda: not hosts(), 20))
        SC.keys('ctrl+y'); r['redone'] = bool(until(lambda: L.made() >= 2, 20)); time.sleep(1); SC.keys('ctrl+s'); channels = lambda: len(json.load(open(L.project))['channels']); until(lambda: channels() == 3, 10, .2); r['channels'] = channels(); r['processes'] = len(hosts()); r.update(close(L))
        r['ok'] = r['answers_s'] is not None and r['answers_s'] < 1 and r['loaded'] and r['undone'] and r['redone'] and r['channels'] == 3 and r['processes'] == 1 and r['exit'] == 0
    finally: L.stop()
    return r

def osc(path, value): # an OSC controller on this computer: one float (port 9000's setting: osc.txt in moved())
    pad = lambda b: b + b'\0' * (4 - len(b) % 4); k = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); k.sendto(pad(path.encode()) + pad(b',f') + struct.pack('>f', value), ('127.0.0.1', 19191)); k.close()
def state(text): # a plug-in's settings in a project (JUCE's own base 64: the size, a dot, 6 bits a letter, the lowest first)
    n, d = text.split('.', 1); v = 0
    for i, ch in enumerate(d): v |= '.ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+'.index(ch) << 6 * i
    return v.to_bytes(int(n) + 8, 'little')[:int(n)]
def slot(f): # the slow instrument of a project: its Value as saved, and the parameters moved while it loaded
    p = next((c['plugin'] for c in json.load(open(f))['channels'] if c.get('plugin', {}).get('name') == 'LYNX Test Slow'), None)
    if p is None: return dict(value=None, moved=None)
    m = re.findall(rb'value=([0-9.]+)', state(p['state'])) if '.' in p.get('state', '') else []; return dict(value=round(float(m[-1]), 3) if m else None, moved=p.get('movedWhileLoading'))
def reopened(b, name): # the project <name> opened in the build b; once its plug-in is there the tempo is changed by OSC and it is saved by Ctrl+S
    L = Lynx(b, 'moved', project=name, test_mode=True, env=dict(LYNX_TEST_SLOW_CREATE=0)); r = dict(before=slot(L.project))
    try:
        r['there'] = bool(until(lambda: L.made() >= 1, 30, .1)); time.sleep(2); L.shot(name + '-open'); r['windows'] = [w['name'] for w in L.others()]; osc('/lynx/tempo', 133.0); time.sleep(.7); SC.keys('ctrl+s')
        r['saved'] = bool(until(lambda: abs(json.load(open(L.project))['bpm'] - 133) < .01, 15, .2)); time.sleep(1); r['after'] = slot(L.project); shutil.copy(L.project, W + '/%s-again.lynx' % name); r.update(close(L))
    finally: L.stop()
    r['ok'] = r['there'] and r['saved'] and not r['windows'] and r['exit'] == 0 and not r['notes']; return r
def moved(b): # an instrument dragged into the Channel rack; an OSC knob moves its first parameter while it loads (15 s), Ctrl+S meanwhile. Then that file: in this build,
    # in 0.1.35.1 (which has to open it as if nothing had been moved, without a word), and what 0.1.35.1 saved of it in this build again
    if b == 'rel': return dict(ok=True, note='its window stands still during a load: nothing can be moved')
    cfg = W + '/seed/prof/LYNX/osc.txt'; open(cfg, 'w').write('enabled=1\nlan=0\nport=19191\nreply=19192\nfeedback=0\nweb=0\nallow=127.0.0.1\n'); r = {}; L = None
    try:
        L = Lynx(b, 'moved', test_mode=True, env=dict(LYNX_TEST_SLOW_CREATE=15000)); m = L.main()
        for p in ((95, 231), (81, 255), (98, 375)): SC.click(m['x'] + p[0], m['y'] + p[1]); time.sleep(.8)
        SC.keys('F6'); time.sleep(1.2); SC.drag((m['x'] + PLUGIN[0], m['y'] + PLUGIN[1]), (m['x'] + 878, m['y'] + 228)); time.sleep(2)
        for v in (.2, .5, .8): osc('/lynx/selected/param/1', v); time.sleep(.3)
        time.sleep(1); L.shot('knob'); SC.keys('ctrl+s'); r['saved'] = bool(until(lambda: len(json.load(open(L.project))['channels']) == 3, 8, .2)); r['still_loading'] = L.made() == 0; r['file'] = slot(L.project); shutil.copy(L.project, W + '/moved.lynx')
        until(lambda: L.made() >= 1, 30); time.sleep(1.5); r.update(close(L)); r['here'] = reopened(b, 'moved')
        if 'rel' in BUILDS: shutil.copy(W + '/moved.lynx', W + '/older.lynx'); r['in_0.1.35.1'] = reopened('rel', 'older'); r['back'] = reopened(b, 'older-again')
    finally:
        if L: L.stop()
        os.remove(cfg)
    has = lambda s: s['moved'][1] if s['moved'] and s['moved'][0] == 0 else s['value'] # (no sound device here: no block has taken the parameter to the plug-in, so the project goes on keeping it beside the settings)
    near = lambda x, y: x is not None and abs(x - y) < .01; old = r.get('in_0.1.35.1', {}); back = r.get('back', {})
    r['ok'] = bool(r.get('saved') and r.get('still_loading') and r['exit'] == 0 and r['file']['moved'] and r['here']['ok'] and near(has(r['here']['after']), .8)
                   and old.get('ok') and old['after']['value'] is not None and not near(old['after']['value'], .8) and not old['after']['moved'] and back.get('ok') and near(back['after']['value'], old['after']['value']))
    return r

def savewait(b): # "All plug-ins in one process": the project's effect runs, an instrument dragged into the rack loads beside it (8 s), Ctrl+S meanwhile. LYNX says at once
    # what it waits for, and answers; the file is written once, after the load. The second time Escape: it is not written at all, also not later
    P0 = W + '/seed/prof/LYNX/'; own = open(P0 + 'separate-process.txt').read(); os.remove(P0 + 'separate-process.txt'); open(P0 + 'sandbox.txt', 'w').write('all'); r = {}; L = None
    fx = found('LYNX Test Slow FX'); fx.pop('separateProcess'); song('share', [dict(kind='plugin', on=True, params=[], plugin=fx)])
    try:
        for way in ('wait', 'cancel'):
            L = Lynx(b, 'savewait-' + way, project='share', test_mode=True, env=dict(LYNX_TEST_SLOW_CREATE=8000)); q = r[way] = dict(open=bool(until(lambda: L.made() >= 1, 30, .1))); time.sleep(2); m = L.main()
            for p in ((95, 231), (81, 255), (98, 375)): SC.click(m['x'] + p[0], m['y'] + p[1]); time.sleep(.8)
            SC.keys('F6'); time.sleep(1.2); SC.drag((m['x'] + PLUGIN[0], m['y'] + PLUGIN[1]), (m['x'] + 878, m['y'] + 228)); time.sleep(1.2); q['processes'] = len(hosts()); q['still_loading'] = L.made() == 1
            text = lambda: open(L.project, 'rb').read(); before = text(); t = time.time(); SC.keys('ctrl+s'); w = until(lambda: next((o for o in L.others() if o['name'] == 'Save project'), None), 4, .02); q['asked_s'] = since(t) if w else None; time.sleep(.5); L.shot('waits')
            q['unwritten'] = text() == before and L.made() == 1
            if way == 'cancel': SC.keys('Escape'); q['gone'] = bool(until(lambda: not any(o['name'] == 'Save project' for o in L.others()), 3, .05))
            seen = [before]; until(lambda: L.made() >= 2, 20, .02); q['made_first'] = text() == before; end = time.time() + 6
            while time.time() < end:
                now = text()
                if now != seen[-1] and now: seen.append(now)
                time.sleep(.02)
            q['written'] = len(seen) - 1; q['channels'] = len(json.loads(seen[-1])['channels']); L.shot('after'); q['others'] = [o['name'] for o in L.others()]; q.update(close(L)); L.stop(); L = None
    finally:
        if L: L.stop()
        os.remove(P0 + 'sandbox.txt'); open(P0 + 'separate-process.txt', 'w').write(own)
    good = lambda q: q['open'] and q['processes'] == 1 and q['still_loading'] and q['asked_s'] is not None and q['asked_s'] < 1.5 and q['unwritten'] and q['made_first'] and all(o.startswith('LYNX Test Slow') for o in q['others']) and q['exit'] == 0 # (the added plug-in's own window, and no message)
    r['ok'] = good(r['wait']) and r['wait']['written'] == 1 and r['wait']['channels'] == 3 and good(r['cancel']) and r['cancel']['gone'] and r['cancel']['written'] == 0
    return r

def held(b): # a song that plays (a sound server without a card), its first channel's note held for 32 s; a slow instrument (3 s) is dropped on that channel. The new
    # one plays the held note once it is there, without another press, once (its own log); how long nothing sounded, from the drop
    cfg = W + '/seed/prof/LYNX/audio-device.xml'; r = {}; L = None
    if not shutil.which('jackd'): return dict(ok=False, error='not tried: no jackd')
    jack = P.Popen(['jackd', '--no-realtime', '-d', 'dummy', '-r', '48000', '-p', '512'], stdout=open(OUT + '/jackd.log', 'a'), stderr=P.STDOUT); time.sleep(3)
    open(cfg, 'w').write('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="JACK" audioOutputDeviceName="system" audioInputDeviceName="system" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
    song('held', [], [[0, 30720, 0, 60, .8]]); ons = lambda what='on': sum(' %s ' % what in l for l in open(L.log, errors='replace')) if os.path.exists(L.log) else 0
    try:
        L = Lynx(b, 'held', project='held', test_mode=True, env=dict(LYNX_TEST_SLOW_CREATE=3000)); m = L.main(); at = lambda x, y: (m['x'] + x, m['y'] + y)
        for p in ((95, 231), (81, 255), (98, 375)): SC.click(*at(*p)); time.sleep(.8)
        SC.keys('F6'); time.sleep(1.2); SC.keys('space'); time.sleep(1.5); a = SC.shot((m['x'], m['y'], m['x'] + m['w'], m['y'] + 60)); time.sleep(.5); r['plays'] = ImageChops.difference(a, SC.shot((m['x'], m['y'], m['x'] + m['w'], m['y'] + 60))).getbbox() is not None; L.shot('plays')
        t = SC.drag(at(*PLUGIN), at(714, 165)); r['made_s'] = since(t) if until(lambda: L.made() >= 1, 20, .01) else None; r['sounds_s'] = since(t) if until(lambda: ons() > 0, 8, .01) else None; time.sleep(1.5); L.shot('after')
        r['ons'] = ons(); before = ons('off'); SC.keys('space'); time.sleep(1); r['ends'] = ons('off') > before or ons('cc') > 0; SC.keys('ctrl+s'); time.sleep(1.5); c = json.load(open(L.project))['channels']; r['replaced'] = len(c) == 2 and c[0].get('plugin', {}).get('name') == 'LYNX Test Slow'; r.update(close(L))
        r['tried'] = r['plays'] and r['made_s'] is not None and r['replaced']; r['ok'] = r['tried'] and r['sounds_s'] is not None and r['sounds_s'] - r['made_s'] < 1 and r['ons'] == 1 and r['ends'] and r['exit'] == 0
    finally:
        if L: L.stop()
        os.remove(cfg); jack.terminate(); jack.wait()
    return r

def undo(b): # a load of 20 s undone after 1.5 s: its process does not go on for nothing
    L = desk(b, 'undo', LYNX_TEST_SLOW_CREATE=20000); r = {}
    try:
        drop(L); time.sleep(1.5); r['processes'] = len(hosts()); t = time.time(); SC.keys('ctrl+z'); r['gone'] = bool(until(lambda: not hosts(), 40)); r['gone_s'] = since(t); r['made'] = L.made()
        r['answers_s'] = answers(L); r.update(close(L)); r['ok'] = r['processes'] == 1 and r['gone_s'] < 10 and r['exit'] == 0
    finally: L.stop()
    return r

def edge(b): # undone at the moment its load ends, 50 times, 20 ms before to 20 ms after; and the plug-in then hangs for 30 s while it closes.
    # left: its process still ran 12 s after it was undone before it had loaded (it has nothing to save). closing: one that had loaded: it may take its 30 s to close
    L = desk(b, 'edge', LYNX_TEST_SLOW_CREATE=1500, LYNX_TEST_SLOW_DESTROY=30000); r = dict(times=0, longest_s=0, left=0, closing=0)
    try:
        t = drop(L); until(lambda: L.made() >= 1, 20, .002); takes = time.time() - t; time.sleep(.5); SC.keys('ctrl+z'); until(lambda: not hosts(), 45)
        n = L.made(); t = time.time(); SC.keys('ctrl+y'); until(lambda: L.made() > n, 20, .002); takes = time.time() - t; time.sleep(.5); SC.keys('ctrl+z'); until(lambda: not hosts(), 45); r['load_s'] = round(takes, 2)
        for i in range(50):
            if not L.alive(): break
            t = time.time(); before = L.made(); SC.keys('ctrl+y'); time.sleep(max(0, takes + (i % 9 - 4) * .005 - (time.time() - t))); t = time.time(); was = L.made(); SC.keys('ctrl+z'); time.sleep(.3)
            gone = until(lambda: not hosts(), 12, .02); r['times'] = i + 1; r['longest_s'] = max(r['longest_s'], since(t)); r['left' if was == before else 'closing'] += not gone
            if not gone: until(lambda: not hosts(), 40)
        r['alive'] = L.alive(); r.update(close(L)); r['ok'] = r["times"] == 50 and r['left'] == 0 and r['exit'] == 0 and r['outlived_s'] < 10
    finally: L.stop()
    return r

def quit_(b, wait, start=0): # (30 ms at least: keys that fall together with the release of the mouse reach no window, in any version) Alt+F4 while it loads (a load of 20 s), `wait` s after it was let go; start: the plug-in's process itself needs that long to start
    L = desk(b, 'quit-%s%d' % ('start-' if start else '', wait * 1000), LYNX_TEST_SLOW_CREATE=20000, **(dict(LD_PRELOAD=W + '/slowexec.so', SLOWEXEC_MS=start) if start else {})); r = {}
    try:
        t = drop(L); time.sleep(max(0, wait - (time.time() - t))); t = time.time(); SC.keys('alt+F4'); r['asked_s'] = discard(L); t = getattr(L, 'answered', t); r['window_s'] = since(t) if until(lambda: not windows(), 40, .02) else None; r.update(L.ended())
        r['ok'] = r['exit'] == 0 and (r['asked_s'] or 0) < 2 and r['window_s'] is not None and r['window_s'] < 3 and r['close_s'] < 3 and r['outlived_s'] < 10 and not r['left_after_40s'] and not r['notes']
    finally: L.stop()
    return r

def reload_(b): # its process dies; Reload in LYNX's own question
    L = desk(b, 'reload', LYNX_TEST_SLOW_CREATE=2000); r = {}
    try:
        drop(L); until(lambda: L.made() >= 1, 20); time.sleep(1.5)
        for p in hosts(): kill(p)
        w = until(lambda: next((w for w in L.others() if w['name'] == 'Plugin crashed'), None), 10, .05); r['asked'] = bool(w); time.sleep(.8)
        if w: SC.click(w['x'] + 398, w['y'] + 175)
        t = time.time(); r['answers_s'] = answers(L); r['again'] = bool(until(lambda: L.made() >= 2, 20)); r['again_s'] = since(t); time.sleep(1); r['processes'] = len(hosts()); L.shot('reloaded'); r.update(close(L))
        r['ok'] = r['asked'] and r['again'] and r['processes'] == 1 and r['exit'] == 0 and r['outlived_s'] < 10
    finally: L.stop()
    return r

def other(b): # another project double-clicked while it loads
    song('two'); L = desk(b, 'other', LYNX_TEST_SLOW_CREATE=20000, LYNX_WINDOWS=1); r = {}
    try:
        shutil.copy(W + '/two.lynx', L.home + '/two.lynx'); drop(L); time.sleep(1.5); t = time.time(); P.run([BUILDS[b], L.home + '/two.lynx'], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL, timeout=60); r['asked_s'] = discard(L)
        r['opened'] = bool(until(lambda: L.main() and '- two' in L.main()['name'], 40, .02)); r['opened_s'] = since(t); r['gone'] = bool(until(lambda: not hosts(), 40)); r['gone_s'] = since(t); L.shot('two'); r.update(close(L))
        r['ok'] = r['opened'] and r['opened_s'] < 5 and r['gone_s'] < 13 and r['exit'] == 0
    finally: L.stop()
    return r

def missing(b): # a project with an effect that is not on this PC, and another one inside a Patcher: the Export window names both (picture <n>-one-window), the file is made; --export says it too, --strict makes it an error
    song('gone', [dict(kind='plugin', on=True, params=[], plugin=dict(id='CLAP-LYNX Not Here-1-1', name='LYNX Not Here', state='')),
                  dict(kind='patcher', on=True, params=[], patcher=dict(nodes=[dict(effect=dict(kind='plugin', on=True, params=[], plugin=dict(id='CLAP-LYNX Not Inside-1-1', name='LYNX Not Inside', state='')), x=100, y=100)],
                                                                        wires=[[0, -1, 0, 0, 0, 1.0, True], [0, 0, 0, -2, 0, 1.0, True]]))], [[0, 480, 0, 60, .8]]); L = Lynx(b, 'missing', project='gone'); r = {}
    try:
        for i in range(3):
            if L.others(): SC.keys('Escape'); time.sleep(.8)
        r['made'] = export(L, 'one'); r.update(close(L)); r['rc'] = []
        for extra in ([], ['--strict']):
            out = L.home + '/line%d.wav' % len(extra); p = P.run([BUILDS[b], '--export', L.project, out] + extra, env=L.env, cwd=L.home, capture_output=True, timeout=120); r['rc'].append(p.returncode)
            said = ''.join(open(f, errors='replace').read() for f in glob.glob(L.home + '/line*.txt')) + p.stdout.decode('utf8', 'replace'); r['said'] = 'not_in_export=LYNX Not Here, LYNX Not Inside' in said
        r['ok'] = r['made']['file'] and r['exit'] == 0 and r['rc'][0] == 0 and r['rc'][1] != 0 and r['said']
    finally: L.stop()
    return r

ROWS = [(n, lambda b, n=n: lost(b, n)) for n in ('lost-idle', 'lost-setup', 'lost-gone')] + [('missing', missing), ('loading', loading), ('rack', rack), ('moved', moved), ('savewait', savewait), ('held', held), ('undo', undo), ('edge', edge), ('reload', reload_), ('other', other)] \
    + [('quit-%d' % (w * 1000), lambda b, w=w: quit_(b, w)) for w in (.03, .1, .2, 2)] + [('quit-start', lambda b: quit_(b, 1, 10000))]
def main():
    global SC
    song('one'); song('two')
    with Desk(1920, 1080) as SC:
        if not seed(): return 2
    only = os.environ.get('ROWS', '').split(); bad = {b: 0 for b in BUILDS}; n = 0
    for name, row in ROWS:
        if only and name not in only: continue
        n += 1
        for b in BUILDS:
            with Desk(1920, 1080) as SC:
                try: r = row(b)
                except Exception as e: r = dict(ok=False, error=repr(e))
            bad[b] += not r.get('ok'); print('ok  ' if r.get('ok') else 'FAIL', name, b, json.dumps(r), flush=True)
    print('rows %d; red: %s' % (n, bad)); return 1 if bad.get('head') else 0
sys.exit(main())
