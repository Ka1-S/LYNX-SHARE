# Round 192a (#556, Q35): the rows of tests/round/crashlist192a.sh. A plug-in's window is opened by its slot and stays open; LYNX is ended by force. The
# next LYNX (by its icon) shows its "closed unexpectedly" window; what it offers is in the picture <n>-box, its answer is given by keys or the mouse.
# open-once: the window was only open: the plug-in is on no list, before and after "Don't send", and runs inside LYNX when the project is opened again.
# open-twice: the same twice in a row: offered with its tick: a process of its own from then on.
# open-close-open: a session that ended well in between: as open-once.
# declined: twice in a row, the tick taken away: on no list.
# small-closed, small-no: no reports are sent (Options > Crash reports > Never): a small box asks. The first time the window was only open: Escape puts the
#   plug-in on no list. Open the next time too: Escape is no answer, it runs in a process of its own as in 0.1.35.1; "No" keeps it inside LYNX.
# downgrade: this LYNX ends so twice, and the next one is 0.1.35.1, with this one's session file and open-at-the-end.txt in its folder: it starts, opens
#   the project with the plug-in and closes as always, and leaves that file alone; then this LYNX again.
from realuser192a import *
import gzip
from longsession192a import seed, end

def lists(L): # the two lists a plug-in runs in a process of its own by
    o = {}
    for f in ('crashed-plugins.txt', 'separate-process.txt'):
        p = L.prof + '/' + f; o[f] = [l.strip() for l in open(p, errors='replace') if l.strip()] if os.path.exists(p) else []
    return o
def ticks(w): # the ticked boxes at the window's left edge (red squares): their middles, from above
    im = Screen.now.shot((w['x'] + 18, w['y'] + 24, w['x'] + 34, w['y'] + w['h'] - 110)); red = [y for y in range(im.height) if sum(p[0] > 190 and p[1] < 120 and p[2] < 120 for p in (im.getpixel((x, y)) for x in range(im.width))) >= 8]; o = []
    for y in red:
        if o and y - o[-1][-1] <= 6: o[-1].append(y)
        else: o.append([y])
    return [w['y'] + 24 + (g[0] + g[-1]) // 2 for g in o]
def box(L, untick=False): # the start-up box: its window; "Don't send" by the mouse (its place from the window's corner is the same at every height: from below)
    w = until(lambda: next((w for w in L.others() if 'closed unexpectedly' in w['name']), None), 25, .1)
    if not w: L.shot('no-box'); return False
    time.sleep(1); w = next(o for o in L.others() if o['id'] == w['id']); L.shot('box'); on = ticks(w); L.ticked = len(on)
    if untick:
        if not on: return False
        Screen.now.click(w['x'] + 26, on[0]); time.sleep(.5); L.shot('unticked'); L.ticked_after = len(ticks(w))
    Screen.now.click(w['x'] + w['w'] - 16 - 110 - 8 - 55, w['y'] + w['h'] - 94); time.sleep(1); L.shot('answered'); return not any(o['id'] == w['id'] for o in L.others())

def small(L, how): # the small box (no dialog of its own): Escape, or its "No", the last button
    w = until(lambda: next((w for w in L.others() if 'closed unexpectedly' in w['name']), None), 25, .1)
    if not w: L.shot('no-box'); return False
    time.sleep(1); w = next(o for o in L.others() if o['id'] == w['id']); L.shot('box'); ask(w['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.5)
    if how == 'no': Screen.now.keys('n')
    else: Screen.now.keys('Escape')
    time.sleep(1); L.shot('answered'); return not any(o['id'] == w['id'] for o in L.others())
def smallrow(b, name):
    project(PLUGIN); r = dict(build=b, row=name)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, name, scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7); open(L.prof + '/crash-reports.txt', 'w').write('never')
            r['open'] = opened(L); end(L, signal.SIGKILL); again(L, b, L.project); r['box'] = small(L, 'closed'); r['first'] = lists(L)
            r['open2'] = opened(L); end(L, signal.SIGKILL); again(L, b); r['box2'] = small(L, name[6:]); r['last'] = lists(L)
            r['closed_last'] = close(L); again(L, b, L.project); r['open_last'] = opened(L); r['own_process'] = len(hosts()); L.shot('last'); close(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    free = lambda l: isinstance(l, dict) and not l['crashed-plugins.txt'] and not l['separate-process.txt']
    r['tried'] = bool(r.get('open') and r.get('box') and r.get('open2') and r.get('box2') and r.get('open_last') and 'error' not in r)
    r['ok'] = r['tried'] and free(r['first']) and ((r['own_process'] > 0 and not free(r['last'])) if name == 'small-closed' else (r['own_process'] == 0 and free(r['last'])))
    return r

def again(L, b, project=None): # another LYNX in the same home
    L.env.pop('LYNX_TEST_MODE', None) # (in the test mode LYNX shows no such window)
    L.build = b; L.p = P.Popen([BUILDS[b]] + ([project] if project else []), env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); until(lambda: L.main(), 60, .1); time.sleep(6)
def opened(L): # the plug-in's window, by its slot
    SC = Screen.now; m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.5); SC.keys('Escape'); time.sleep(.5) # (the Start page, an offered backup)
    w = lambda: any('LYNX Test Child' in w['name'] for w in L.others())
    if not w():
        if not mixer(L): L.shot('no-mixer'); return False
        m = L.main(); SC.click(m['x'] + SLOT[0], m['y'] + SLOT[1])
    r = bool(until(w, 10, .05)); time.sleep(1); return r

def row(b, name):
    project(PLUGIN); r = dict(build=b, row=name)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, name, scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            r['open'] = opened(L); r['inside_first'] = not hosts(); L.shot('open'); end(L, signal.SIGKILL)
            twice = name in ('open-twice', 'declined'); again(L, b, L.project if twice else None); r['first'] = lists(L); r['box'] = box(L); r['ticked'] = getattr(L, 'ticked', None); r['answered'] = lists(L)
            if name == 'open-close-open': r['closed'] = close(L); again(L, b, L.project); r['open2'] = opened(L); end(L, signal.SIGKILL); again(L, b); r['box2'] = box(L)
            if twice: r['open2'] = opened(L); end(L, signal.SIGKILL); again(L, b); r['before2'] = lists(L); r['box2'] = box(L, untick=name == 'declined'); r['ticked2'] = getattr(L, 'ticked', None); r['ticked2_after'] = getattr(L, 'ticked_after', None)
            r['last'] = lists(L); r['closed_last'] = close(L); again(L, b, L.project); r['open_last'] = opened(L); r['own_process'] = len(hosts()); L.shot('last'); close(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    free = lambda l: isinstance(l, dict) and not l['crashed-plugins.txt'] and not l['separate-process.txt']
    r['tried'] = bool(r.get('open') and r.get('inside_first') and r.get('box') and r.get('open_last') and r.get('open2', True) and r.get('box2', True) and 'error' not in r)
    r['ok'] = r['tried'] and r['ticked'] == 0 and r.get('ticked2', 0) == (1 if name in ('open-twice', 'declined') else 0) and free(r['first']) and free(r['answered']) and ((r['own_process'] > 0 and not free(r['last'])) if name == 'open-twice' else (r['own_process'] == 0 and free(r['last'])))
    return r

def downgrade(b):
    project(PLUGIN); r = dict(build=b, row='downgrade')
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, 'downgrade', scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            r['open'] = opened(L); end(L, signal.SIGKILL); again(L, b, L.project); r['box'] = box(L); f = L.prof + '/open-at-the-end.txt'; r['file'] = open(f).read() if os.path.exists(f) else None
            r['open2'] = opened(L); s = glob.glob(L.prof + '/sessions/session-*.txt'); r['line'] = any('startupLine=1\n' in t and 'info.startFinished=1' in t for t in (open(x, errors='replace').read() for x in s)); end(L, signal.SIGKILL)
            again(L, 'rel', L.project); r['older'] = bool(L.main()); L.shot('older'); r['older_box'] = box(L); r['older_open'] = opened(L); r['older_closed'] = close(L); r['file_after'] = open(f).read() if os.path.exists(f) else None
            # and 0.1.35.1 finds the crash file of a session of this LYNX (it reads its name from the step): its report, kept on this PC (offline), names it
            r['open3'] = again(L, b, L.project) or opened(L); [os.remove(x) for x in glob.glob(L.prof + '/crash-reports/**/*.json.gz', recursive=True)]; end(L, signal.SIGSEGV)
            crash = sorted(os.path.basename(x) for x in glob.glob(L.prof + '/autosave/crash 2*.txt')); open(L.prof + '/crash-reports.txt', 'w').write('always'); again(L, 'rel', L.project)
            sent = until(lambda: glob.glob(L.prof + '/**/pending/*.json.gz', recursive=True), 20, .2) or []; r['crash_file'] = crash[-1:]; r['reports'] = len(sent)
            r['named'] = bool(crash) and any(crash[-1] in gzip.open(x, 'rt', errors='replace').read() for x in sent); L.shot('older-report'); r['older_closed2'] = close(L).get('exit')
            again(L, b, L.project); r['back'] = bool(L.main()); L.shot('back'); r['back_closed'] = close(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    r['tried'] = bool(r.get('open') and r.get('open2') and r.get('file') and r.get('line') and 'error' not in r)
    r['ok'] = r['tried'] and r['older'] and r['older_open'] and r['older_closed']['exit'] == 0 and not r['older_closed']['notes'] and r['file_after'] == r['file'] and r['named'] and r['back'] and r['back_closed']['exit'] == 0
    return r

if __name__ == '__main__':
    PLUGIN = seed(); bad = {b: [] for b in BUILDS}; only = os.environ.get('ROWS', '').split()
    if not PLUGIN: print('FAIL the scan did not find the test plug-in'); sys.exit(2)
    for name in ('open-once', 'open-twice', 'open-close-open', 'declined'):
        if only and name not in only: continue
        for b in BUILDS:
            r = row(b, name); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', b, name, json.dumps(r), flush=True)
            if not r['ok']: bad[b].append(name)
    for name in ('small-closed', 'small-no'):
        for b in BUILDS if not only or name in only else ():
            r = smallrow(b, name); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', b, name, json.dumps(r), flush=True)
            if not r['ok']: bad[b].append(name)
    if 'rel' in BUILDS and 'head' in BUILDS and (not only or 'downgrade' in only):
        for b in ('base', 'head'):
            if b not in BUILDS: continue
            r = downgrade(b); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', b + ', then 0.1.35.1', json.dumps(r), flush=True)
            if not r['ok']: bad[b].append('downgrade')
    print('red rows:', bad); sys.exit(1 if bad.get('head') else 0)
