# Round 192a (#572): the rows of tests/round/longsession192a.sh. The first LYNX is worked in (a plug-in's window opened by its slot and closed by its
# own close button, again and again) and ended by force; the next one is started by its icon, with no file and no test switch.
# long-killed, long-crashed: after more steps than the session file keeps (60). short-killed: after a few. All three: a normal start, the panels and the
#   window's place kept, no word of a safe start.
# early-killed: ended before it was through its start: a safe start, as before. early-twice: that safe start ended early too: a clean start.
# writes: how often a start writes its session file, each time a new file that a virus scanner may look at (Windows) and the window may wait for: no
#   more often than 0.1.35.1.
# upgrade: long-killed, but the first LYNX is 0.1.35.1 and the next one the build under test.
from realuser192a import *

def seed():
    d = W + '/seed'; os.makedirs(d + '/prof/LYNX'); os.makedirs(d + '/.clap'); os.symlink(W + '/clap/LYNX Test Child.clap', d + '/.clap/LYNX Test Child.clap'); project()
    for f, t in (('setup-done.txt', '1'), ('language.txt', 'en'), ('support-note.txt', 'next=1000\nshow=0\n'), ('whats-new-shown.txt', '9.9.9'),
                 ('onboarding.txt', 'choice=\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=9\nhintsOff=0\nenlaunches=9\n')):
        open(d + '/prof/LYNX/' + f, 'w').write(t)
    with Desk(1920, 1080):
        L = Lynx(next(iter(BUILDS)), 'seed'); x = L.prof + '/plugins.xml'; found = lambda: known(open(x, errors='replace').read()) if os.path.exists(x) else {}
        f = until(lambda: found().get('CLAP'), 90, .5); L.shot('scan'); print('seed: closed', close(L), 'found', f, flush=True)
    shutil.copy(x, d + '/prof/LYNX/plugins.xml'); open(d + '/prof/LYNX/scan-at-start.txt', 'w').write('0'); return f

def session(L): # the session file of the LYNX that runs: its lines
    f = '%s/sessions/session-%d.txt' % (L.prof, L.p.pid)
    try: return open(f, errors='replace').read().splitlines()
    except OSError: return []
def steps(L): return [l[14:] for l in session(L) if l.startswith('step=')] # (without "step=HH:MM:SS ")
def history(L):
    f = L.prof + '/crash-history.log'; return open(f, errors='replace').read() if os.path.exists(f) else ''

def end(L, sig): # as the system does it, or a crash
    os.kill(L.p.pid, sig); L.p.wait(60); time.sleep(.5)
def early(L, b): # another start in the same home, ended by force before it was through: it has begun its session file and is not through (True: ended in that moment)
    L.env.pop('LYNX_TEST_MODE', None); p = P.Popen([BUILDS[b]], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); L.p = p
    n = until(lambda: any(l.startswith('info.startMode=') for l in session(L)), 30, .002); os.kill(p.pid, signal.SIGKILL); p.wait(30); return bool(n) and 'start-up finished' not in steps(L)

def start(L, b): # LYNX by its icon, in the home of L; what kind of start it was
    L.env.pop('LYNX_TEST_MODE', None)
    for f in glob.glob(L.prof + '/startup.log'): os.remove(f)
    L.build = b; L.p = P.Popen([BUILDS[b]], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); r = dict(window=bool(until(lambda: L.main(), 60, .1)))
    log = lambda: open(L.prof + '/startup.log', errors='replace').read() if os.path.exists(L.prof + '/startup.log') else ''
    until(lambda: 'after the window' in log() or 'safe start' in log() or 'clean start' in log(), 25, .2); time.sleep(3); L.shot('next-start')
    r['kind'] = 'clean' if 'clean start (' in log() else 'safe' if 'safe start (' in log() else 'normal' if log() else 'no start-up log'
    r['set_aside'] = sorted(f for f in os.listdir(L.prof) if 'before safe start' in f or 'before the clean start' in f)
    r['mode'] = next((l for l in session(L) if l.startswith('info.startMode=')), ''); return r

def row(b, name, windows, sig, first=None, wanted='normal'):
    project(PLUGIN); r = dict(build=b, row=name)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(first or b, name, scale=100, test_mode=True); m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            until(lambda: 'start-up finished' in steps(L), 20, .1); r['start_noted'] = 'start-up finished' in steps(L); opened = 0
            for i in range(windows):
                m = L.main(); SC.click(m['x'] + SLOT[0], m['y'] + SLOT[1]); w = until(lambda: next((w for w in L.others() if 'LYNX Test Child' in w['name']), None), 10, .05)
                if not w: continue
                opened += 1; time.sleep(.4); ask(w['id'], '_NET_CLOSE_WINDOW'); until(lambda: not L.others(), 10, .05); time.sleep(.2)
            r['opened'] = opened; L.shot('worked'); s = steps(L); r['steps'] = len(s); r['start_still_in_steps'] = 'start-up finished' in s; r['old_files'] = [f for f in ('main-window.txt', 'workspace.txt') if os.path.exists(L.prof + '/' + f)]
            if name.startswith('early'):
                r.update(closed=close(L)); r['early'] = early(L, b)
                if name == 'early-twice': r['early2'] = early(L, b)
            else: end(L, sig)
            r['next'] = start(L, b)
            if name == 'upgrade': r['closed_after'] = close(L).get('exit'); r['after'] = start(L, b).get('kind')
            r['path_in_history'] = sorted(set(re.findall(r'autosave.', history(L))))
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    n = r.get('next', {}); tried = r.get('opened') == windows and (not name.startswith(('long', 'upgrade')) or r.get('steps') == 60 and not r['start_still_in_steps']) and r.get('start_noted')
    r['ok'] = bool(tried and 'error' not in r and n.get('window') and n.get('kind') == wanted and (wanted != 'normal' or not n['set_aside'])); r['tried'] = bool(tried)
    if name == 'upgrade': r['ok'] = r['ok'] and r.get('closed_after') == 0 and r.get('after') == 'normal'
    if name == 'long-crashed': r['ok'] = r['ok'] and r.get('path_in_history') == ['autosave/']
    return r

def writes(b): # in the first 12 s of a start by the icon, with nothing done (`open` is watched too: Linux makes one event of two equal ones in a row, and 0.1.35.1 writes twice in a row at the start)
    project(); r = dict(build=b, row='writes')
    with Desk(1920, 1080):
        L = None
        try:
            L = Lynx(b, 'writes', scale=100, test_mode=True); close(L); d = L.prof + '/sessions'; os.makedirs(d, exist_ok=True); out = open(L.home + '/writes.txt', 'w')
            w = P.Popen(['inotifywait', '-m', '-q', '-e', 'open', '-e', 'moved_to', '-e', 'close_write', '--format', '%e %f', d], stdout=out, stderr=P.DEVNULL); time.sleep(1)
            L.p = P.Popen([BUILDS[b]], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); time.sleep(12); r['window'] = bool(L.main()); r['finished'] = 'start-up finished' in steps(L)
            w.terminate(); w.wait(); mine = [l for l in open(L.home + '/writes.txt') if 'session-%d.txt' % L.p.pid in l]
            r['moved_in_place'] = sum(l.startswith('MOVED_TO') for l in mine); r['written'] = sum(l.startswith('CLOSE_WRITE') for l in mine); r.update(close(L))
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    r['tried'] = bool(r.get('window') and r.get('finished') and r.get('written') and 'error' not in r); return r

ROWS = [('long-killed', 15, signal.SIGKILL, None, 'normal'), ('long-crashed', 15, signal.SIGSEGV, None, 'normal'), ('short-killed', 2, signal.SIGKILL, None, 'normal'),
        ('early-killed', 1, 0, None, 'safe'), ('early-twice', 1, 0, None, 'clean'), ('upgrade', 15, signal.SIGKILL, 'rel', 'safe')] # (0.1.35.1's own file can't tell an hour of work from a start with 30 plug-ins: judged as 0.1.35.1 does, once)
if __name__ == '__main__':
    PLUGIN = seed()
    if not PLUGIN: print('FAIL the scan did not find the test plug-in'); sys.exit(2)
    bad = {b: [] for b in BUILDS}; only = os.environ.get('ROWS', '').split()
    for name, windows_, sig, first, wanted in ROWS:
        if only and name not in only: continue
        for b in BUILDS:
            if first and (b == first or first not in BUILDS): continue
            r = row(b, name, windows_, sig, first, wanted); print('ok  ' if r['ok'] else 'FAIL' if r['tried'] else 'FAIL (not tried)', b, name, json.dumps(r), flush=True)
            if not r['ok']: bad[b].append(name)
    if not only or 'writes' in only: # (three starts of each: the number varies a little)
        got = {b: [writes(b) for i in range(3)] for b in BUILDS}; least = {b: min((r['written'] for r in v if r['tried']), default=None) for b, v in got.items()}
        for b, v in got.items(): print('     ', b, 'writes', json.dumps(v), flush=True)
        fine = least.get('head') is not None and (least.get('rel') is None or least['head'] <= least['rel']); print('ok  ' if fine else 'FAIL', 'writes of the session file in a start:', least, flush=True)
        if not fine and 'head' in bad: bad['head'].append('writes')
    print('red rows:', bad); sys.exit(1 if bad.get('head') else 0)
