# Round 192a (#556, Q35): the rows of tests/round/crashlist192a.sh. A plug-in's window is opened by its slot and stays open; LYNX is ended by force. The
# next LYNX (by its icon) shows its "closed unexpectedly" window; what it offers is in the picture <n>-box, its answer is given by keys or the mouse.
# open-once: the window was only open: the plug-in is on no list, before and after "Don't send", and runs inside LYNX when the project is opened again.
# open-twice: the same twice in a row: offered with its tick: a process of its own from then on.
# open-close-open: a session that ended well in between: as open-once.
# declined: twice in a row, the tick taken away: on no list.
# downgrade: this LYNX ends so twice, and the next one is 0.1.35.1, with this one's session file and open-at-the-end.txt in its folder: it starts, opens
#   the project with the plug-in and closes as always, and leaves that file alone; then this LYNX again.
from realuser192a import *
from longsession192a import seed, end

def lists(L): # the two lists a plug-in runs in a process of its own by
    o = {}
    for f in ('crashed-plugins.txt', 'separate-process.txt'):
        p = L.prof + '/' + f; o[f] = [l.strip() for l in open(p, errors='replace') if l.strip()] if os.path.exists(p) else []
    return o
def box(L, untick=False): # the start-up box: its window; "Don't send" by the mouse (its place from the window's corner is the same at every height: from below)
    w = until(lambda: next((w for w in L.others() if 'closed unexpectedly' in w['name']), None), 25, .1)
    if not w: L.shot('no-box'); return False
    time.sleep(1); w = next(o for o in L.others() if o['id'] == w['id']); L.shot('box')
    if untick: Screen.now.click(w['x'] + 28, w['y'] + w['h'] - 150); time.sleep(.5); L.shot('unticked')
    Screen.now.click(w['x'] + w['w'] - 16 - 110 - 8 - 55, w['y'] + w['h'] - 65); time.sleep(1); L.shot('answered'); return not any(o['id'] == w['id'] for o in L.others())

def again(L, b, project=None): # another LYNX in the same home
    L.build = b; L.p = P.Popen([BUILDS[b]] + ([project] if project else []), env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); until(lambda: L.main(), 60, .1); time.sleep(6)
def opened(L): # the plug-in's window, by its slot
    SC = Screen.now; m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.5)
    w = lambda: any('LYNX Test Child' in w['name'] for w in L.others())
    if not w(): SC.click(m['x'] + SLOT[0], m['y'] + SLOT[1])
    r = bool(until(w, 10, .05)); time.sleep(1); return r

def row(b, name):
    project(PLUGIN); r = dict(build=b, row=name)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, name, scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            r['open'] = opened(L); r['inside_first'] = not hosts(); L.shot('open'); end(L, signal.SIGKILL)
            twice = name in ('open-twice', 'declined'); again(L, b, L.project if twice else None); r['first'] = lists(L); r['box'] = box(L); r['answered'] = lists(L)
            if name == 'open-close-open': r['closed'] = close(L); again(L, b, L.project); r['open2'] = opened(L); end(L, signal.SIGKILL); again(L, b); r['box2'] = box(L)
            if twice: r['open2'] = opened(L); end(L, signal.SIGKILL); again(L, b); r['before2'] = lists(L); r['box2'] = box(L, untick=name == 'declined')
            r['last'] = lists(L); r['closed_last'] = close(L); again(L, b, L.project); r['open_last'] = opened(L); r['own_process'] = len(hosts()); L.shot('last'); close(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    free = lambda l: isinstance(l, dict) and not l['crashed-plugins.txt'] and not l['separate-process.txt']
    r['tried'] = bool(r.get('open') and r.get('inside_first') and r.get('box') and r.get('open_last') and r.get('open2', True) and r.get('box2', True) and 'error' not in r)
    r['ok'] = r['tried'] and free(r['first']) and free(r['answered']) and ((r['own_process'] > 0 and not free(r['last'])) if name == 'open-twice' else (r['own_process'] == 0 and free(r['last'])))
    return r

def downgrade(b):
    project(PLUGIN); r = dict(build=b, row='downgrade')
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, 'downgrade', scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            r['open'] = opened(L); end(L, signal.SIGKILL); again(L, b, L.project); r['box'] = box(L); f = L.prof + '/open-at-the-end.txt'; r['file'] = open(f).read() if os.path.exists(f) else None
            r['open2'] = opened(L); s = glob.glob(L.prof + '/sessions/session-*.txt'); r['line'] = any('info.startFinished=' in open(x, errors='replace').read() for x in s); end(L, signal.SIGKILL)
            again(L, 'rel', L.project); r['older'] = bool(L.main()); L.shot('older'); r['older_box'] = box(L); r['older_open'] = opened(L); r['older_closed'] = close(L); r['file_after'] = open(f).read() if os.path.exists(f) else None
            again(L, b, L.project); r['back'] = bool(L.main()); L.shot('back'); r['back_closed'] = close(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    r['tried'] = bool(r.get('open') and r.get('open2') and r.get('file') and r.get('line') and 'error' not in r)
    r['ok'] = r['tried'] and r['older'] and r['older_open'] and r['older_closed']['exit'] == 0 and not r['older_closed']['notes'] and r['file_after'] == r['file'] and r['back'] and r['back_closed']['exit'] == 0
    return r

if __name__ == '__main__':
    PLUGIN = seed(); bad = {b: [] for b in BUILDS}; only = os.environ.get('ROWS', '').split()
    if not PLUGIN: print('FAIL the scan did not find the test plug-in'); sys.exit(2)
    for name in ('open-once', 'open-twice', 'open-close-open', 'declined'):
        if only and name not in only: continue
        for b in BUILDS:
            r = row(b, name); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', b, name, json.dumps(r), flush=True)
            if not r['ok']: bad[b].append(name)
    if 'rel' in BUILDS and 'head' in BUILDS and (not only or 'downgrade' in only):
        r = downgrade('head'); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', 'head, then 0.1.35.1', json.dumps(r), flush=True)
        if not r['ok']: bad['head'].append('downgrade')
    print('red rows:', bad); sys.exit(1 if bad.get('head') else 0)
