# Round 192a: the rows of tests/round/closeslow192a.sh. The Mixer is opened (its place is a setting that is saved), in two rows a plug-in's
# window too, inside LYNX or in a process of its own; then Alt+F4 on the main window. Timed: until no window of LYNX or of the
# plug-in's process is on the screen, and until LYNX is gone. The settings have to be the same text as after a close on a fast disk.
from realuser192a import *
MOST = .5 # s
LATER = 1 # s
WAITS = 65 # s: at most 60 s for the settings files, then LYNX ends

def settings(L):
    o = {}
    for f in sorted(os.listdir(L.prof)):
        p = L.prof + '/' + f
        if os.path.isfile(p) and f.endswith(('.txt', '.json')): o[f] = re.sub(r'\t\d{12,}\t', '\tTIME\t', open(p, errors='replace').read().replace(L.home, 'HOME')) # (the browser's index: when a folder changed)
    return o

def same(f, a, c): # the main window's place may be the frame's or the window's own corner (any build, one start in three)
    if f != 'main-window.txt' or a is None or c is None: return a == c
    a, c = a.split(), c.split(); return len(a) == len(c) and a[2:] == c[2:] and all(abs(int(x) - int(y)) <= 24 for x, y in zip(a[:2], c[:2]))

def onscreen(tree): return [g for g in map(tree.visible, tree.kids()) if g and g[2] > 60 and g[3] > 30]

def row(build, name, ms, plugin=None, sep=False, limit=110):
    project(plugin, sep); r = dict(build=build, row=name); start = W + '/slow-from-now'
    if os.path.exists(start): os.remove(start)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            tree = Tree(); empty = len(onscreen(tree))
            L = Lynx(build, name, scale=100, test_mode=True, env=dict(LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=ms, SLOWFSYNC_FROM=start, SLOWFSYNC_LOG=W + '/%s-%s.fsync' % (name, build)))
            m = L.main(); SC.keys('F9'); time.sleep(1.5); SC.click(m['x'] + NOTIPS[0], m['y'] + NOTIPS[1]); time.sleep(.7)
            if plugin: m = L.main(); SC.click(m['x'] + SLOT[0], m['y'] + SLOT[1]); time.sleep(4)
            r['windows'] = len(L.others()) + 1
            m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.6); L.shot('before'); r['old'] = settings(L); open(start, 'w').close(); SC.keys('F9'); SC.keys('F9'); time.sleep(.5) # (a change to save a moment before)
            t = time.time(); SC.keys('alt+F4')
            off = lambda: len(onscreen(tree)) <= empty
            if not until(off, 2, .02): L.shot('2s-later')
            r['gone_s'] = round(time.time() - t, 2) if until(off, 60, .02) else None
            try: L.p.wait(limit)
            except P.TimeoutExpired: pass
            r['ended_s'] = round(time.time() - t, 1); r['exit'] = L.p.poll(); r['notes'] = [n[:5] for n in L.notes()]; r['files'] = settings(L)
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    return r

def again(b): # a project double-clicked 0.4 s after Alt+F4, while the first LYNX still writes: it opens in a new one
    project(); shutil.copy(W + '/one.lynx', W + '/second.lynx'); r = dict(build=b, row='again'); start = W + '/slow-from-now'; p = None
    if os.path.exists(start): os.remove(start)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, 'again', scale=100, test_mode=True, env=dict(LYNX_WINDOWS=1, LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=1500, SLOWFSYNC_FROM=start))
            m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.6); open(start, 'w').close(); SC.keys('F9'); SC.keys('F9'); time.sleep(.5); SC.keys('alt+F4'); time.sleep(.4)
            t = time.time(); p = P.Popen([BUILDS[b], W + '/second.lynx'], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL)
            r['opened_s'] = round(time.time() - t, 1) if until(lambda: any('second' in w['name'] for w in windows()), 40, .05) else None
            time.sleep(1); L.shot('second'); r['second_alive'] = p.poll() is None
            try: L.p.wait(110)
            except P.TimeoutExpired: pass
            r['exit'] = L.p.poll()
        except Exception as e: r['error'] = repr(e)
        finally:
            if p and p.poll() is None:
                p.terminate()
                try: p.wait(60)
                except P.TimeoutExpired: p.kill(); p.wait()
            if L: L.stop()
    r['ok'] = r.get('opened_s') is not None and r['second_alive'] and r['exit'] == 0; return r

def cut(b, plugin): # each fsync takes 25 s: LYNX ends before its files are through (it waits 60 s at most). Each file is whole: the old one or the new one, nothing half-written lies beside them, and the mark of a running session is gone
    fast = row(b, 'cut-fast', 0, plugin).get('files', {}); slow = row(b, 'cut-slow', 25000, plugin, limit=300); old, now = slow.pop('old', {}), slow.pop('files', {})
    slow['old'] = [f for f in now if now[f] == old.get(f) != fast.get(f)]; slow['broken'] = [f for f in set(old) | set(now) if not (same(f, now.get(f), old.get(f)) or same(f, now.get(f), fast.get(f)))]
    slow['mark_left'] = [f for f in now if f.startswith('session-running')]; slow['ok'] = slow['exit'] == 0 and not slow['broken'] and not slow['mark_left'] and slow['gone_s'] is not None and slow['gone_s'] <= MOST; return slow, now, old, fast

class Disk: # a disk of its own under LYNX's settings folder, which can be pulled: from then on every read and write of it fails (dmsetup's "error" target; needs sudo)
    NAME = 'lynxpull192a'
    def __init__(s): s.file = W + '/pulled.img'; s.loop = None
    def root(s, *a): return P.run(['sudo', '-n', *a], capture_output=True, text=True)
    def must(s, *a):
        r = s.root(*a)
        if r.returncode: raise Exception('%s: %s' % (' '.join(a), r.stderr.strip()[-300:]))
        return r.stdout.strip()
    def under(s, L): # (Lynx's `ready`)
        with open(s.file, 'wb') as f: f.truncate(256 << 20)
        s.loop = s.must('losetup', '-f', '--show', s.file); s.size = s.must('blockdev', '--getsz', s.loop); s.dev = '/dev/mapper/' + s.NAME; s.place = L.home + '/prof'
        s.must('dmsetup', 'create', s.NAME, '--table', '0 %s linear %s 0' % (s.size, s.loop)); s.must('mkfs.ext4', '-q', s.dev); keep = L.home + '/prof-kept'; os.rename(s.place, keep); os.mkdir(s.place)
        s.must('mount', s.dev, s.place); s.must('cp', '-a', keep + '/.', s.place); s.must('chown', '-R', '%d:%d' % (os.getuid(), os.getgid()), s.place)
        s.hand = P.Popen(['sudo', '-n', 'sh', '-c', "read x; dmsetup suspend --noflush --nolockfs %s; dmsetup load %s --table '0 %s error'; dmsetup resume %s; echo pulled" % (s.NAME, s.NAME, s.size, s.NAME)], stdin=P.PIPE, stdout=P.PIPE, text=True)
    def pull(s): s.hand.stdin.write('now\n'); s.hand.stdin.flush(); return s.hand.stdout.readline().strip() == 'pulled'
    def back(s): # plugged in again, checked as a system does it
        s.must('umount', s.place); s.must('dmsetup', 'load', s.NAME, '--table', '0 %s linear %s 0' % (s.size, s.loop)); s.must('dmsetup', 'resume', s.NAME); r = s.root('e2fsck', '-p', s.dev); s.must('mount', s.dev, s.place); return r.returncode
    def gone(s):
        if s.loop:
            if s.hand.poll() is None: s.hand.stdin.close(); s.hand.wait(20)
            s.root('umount', '-l', s.place); s.root('dmsetup', 'remove', '--retry', s.NAME); s.root('losetup', '-d', s.loop)

DEAD = 75 # s: LYNX waits 60 s for its settings files, then it ends
def dead(b, name): # no plug-in was loaded; the disk with the settings goes as LYNX is closed by Alt+F4: LYNX is gone within DEAD, not left running without a window, and the next start (the disk is back) is an ordinary one
    #   hangs       no file sync comes back any more (a network drive that is gone)
    #   pulled      every read and write fails (a USB drive pulled out)
    project(); r = dict(build=b, row='dead-' + name); start = W + '/slow-from-now'; disk = Disk() if name == 'pulled' else None
    if os.path.exists(start): os.remove(start)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            slow = dict(LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=4000000, SLOWFSYNC_FROM=start, SLOWFSYNC_LOG=OUT + '/%s-%s.fsync' % (r['row'], b)) if name == 'hangs' else {}
            L = Lynx(b, r['row'], env=slow, ready=disk.under if disk else None); tree = Tree(); m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.6); before = set(os.listdir(L.prof))
            if not disk: open(start, 'w').close()
            SC.keys('F9'); SC.keys('F9'); time.sleep(.2); t = time.time(); SC.keys('alt+F4'); r['pulled'] = disk.pull() if disk else True
            r['gone_s'] = round(time.time() - t, 2) if until(lambda: not windows(), 90, .02) else None
            try: L.p.wait(max(1, DEAD + 25 - (time.time() - t)))
            except P.TimeoutExpired: L.stacks('still-there')
            r['exit'] = L.p.poll(); r['ended_s'] = round(time.time() - t, 1) if r['exit'] is not None else None
            if r['exit'] is None: L.p.kill(); L.p.wait()
            if disk: r['fsck'] = disk.back()
            else: os.remove(start)
            r['half'] = sorted(f for f in set(os.listdir(L.prof)) - before if '_temp' in f); r['marks'] = sorted(f for f in os.listdir(L.prof) if f.startswith('session-running'))
            L.p = P.Popen([BUILDS[b], L.project], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); r['next'] = bool(until(lambda: L.main(), 60, .2)); time.sleep(6); L.shot('next')
            try: r['mode'] = next((l.strip()[15:] for l in open(L.prof + '/sessions/session-%d.txt' % L.p.pid, errors='replace') if l.startswith('info.startMode=')), None)
            except OSError as e: r['mode'] = repr(e)
            r['boxes'] = [w['name'] for w in L.others()]; SC.keys('Escape'); time.sleep(.6); r['next_exit'] = close(L).get('exit'); r['notes'] = [n[:5] for n in L.notes()]
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
            if disk: disk.gone()
    r['ok'] = 'error' not in r and r['pulled'] and r['gone_s'] is not None and r['exit'] == 0 and r['ended_s'] <= DEAD and not r['half'] and r['next'] and r['mode'] == 'normal' and r['next_exit'] == 0 and not r['notes'] and (bool(disk) or not r['boxes'] and not r['marks'])
    return r # (pulled: LYNX can't take the mark of its running session off a disk that is not there; what the next start says is in `boxes`)

def notes(f):
    try: return sum(len(p['notes']) for p in json.load(open(f))['patterns'])
    except (OSError, ValueError, KeyError): return None
def saves(b, name): # the project saved by Ctrl+S on a slow disk (every file sync 3 s longer), after a step was clicked in the Channel rack
    #   twice       another step and Ctrl+S 0.4 s later: the window answers a click meanwhile, and the file gets both steps
    #   quit        Alt+F4 0.4 s later: the windows go at once, the file is whole
    #   twice-quit  both
    #   long        quit, with 8 s for each file sync: after 10 s a small window says that LYNX still saves; it can't be closed, and goes with LYNX
    #   fails       Alt+F4 while the project's folder takes no file: the windows come back and LYNX says so
    project(); r = dict(build=b, row='save-' + name); start = W + '/slow-from-now'
    if os.path.exists(start): os.remove(start)
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, r['row'], env=dict(LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=8000 if name == 'long' else 3000, SLOWFSYNC_FROM=start, SLOWFSYNC_LOG=OUT + '/%s-%s.fsync' % (r['row'], b)));
            SC.keys('F6'); time.sleep(1.5); m = L.main(); step = lambda i: SC.click(m['x'] + 820 + 18 * i, m['y'] + 165)
            step(0); time.sleep(.5); L.shot('step'); open(start, 'w').close(); SC.keys('ctrl+s'); time.sleep(.4)
            if name.startswith('twice'): step(4); time.sleep(.2); SC.keys('ctrl+s'); time.sleep(.2)
            if name == 'twice':
                r['answers_s'] = [answers(L), answers(L)]; t = time.time(); until(lambda: notes(L.project) == 2, 60, .1); r['written_s'] = round(time.time() - t, 1); L.shot('written'); os.remove(start); time.sleep(4); r.update(close(L))
            else:
                if name == 'fails': os.chmod(L.home, 0o555)
                t = time.time(); SC.keys('alt+F4'); off = lambda: not windows(); r['gone_s'] = round(time.time() - t, 2) if until(off, 90, .02) else None
                if name == 'fails':
                    r['back'] = bool(until(lambda: L.main(), 90, .1)); time.sleep(2); r['alive'] = L.alive(); L.shot('back'); os.chmod(L.home, 0o755); os.remove(start); SC.keys('Escape'); time.sleep(.5); SC.keys('Escape'); time.sleep(.5); SC.keys('Escape')
                    r['answers_s'] = answers(L); SC.keys('ctrl+s'); until(lambda: notes(L.project) == 1, 20, .1); time.sleep(1); r.update(close(L))
                else:
                    if name == 'long':
                        w = until(lambda: next(iter(windows()), None), 25, .05); r['says_after_s'] = round(time.time() - t, 1) if w else None; time.sleep(.5); L.shot('saving')
                        if w: SC.click(w['x'] + 70, w['y'] + 68); time.sleep(.6); L.shot('details'); ask(w['id'], '_NET_CLOSE_WINDOW'); time.sleep(1); r['stays'] = bool(windows()) and L.alive()
                    try: L.p.wait(150)
                    except P.TimeoutExpired: L.stacks('150s')
                    r['ended_s'] = round(time.time() - t, 1); r['exit'] = L.p.poll()
            r['steps'] = notes(L.project); r['notes'] = [n[:5] for n in L.notes()]
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: os.chmod(L.home, 0o755); L.stop()
    quick = lambda s: s is not None and s <= MOST; want = 2 if name.startswith('twice') else 1
    r['ok'] = r.get('exit') == 0 and r.get('steps') == want and not r['notes'] and (all(s is not None and s < 1 for s in r['answers_s']) if name == 'twice' else quick(r.get('gone_s'))) and (name != 'long' or r['says_after_s'] is not None and 9 <= r['says_after_s'] <= 13 and r['stays']) and (name != 'fails' or r['back'] and r['alive'] and r['answers_s'] is not None)
    return r

def osc(address, *args): # one OSC message of strings
    pad = lambda s: s.encode() + b'\0' * (4 - len(s.encode()) % 4)
    return pad(address) + pad(',' + 's' * len(args)) + b''.join(pad(a) for a in args)
def nsm(b): # LYNX started by a session manager (NSM; round 197a), Ctrl+S on a slow disk (8 s for each file sync), Alt+F4 0.4 s later: the windows are gone and LYNX waits
    # for the file. Then the manager's "open" comes, late: it gets an answer (an error: LYNX is closing), nothing is opened, and LYNX ends with its project whole
    import socket
    project(); r = dict(build=b, row='nsm'); start = W + '/slow-from-now'; server = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); server.bind(('127.0.0.1', 0)); server.settimeout(.2)
    if os.path.exists(start): os.remove(start)
    def said(what, limit): # the first message whose text has `what`; (seconds, its strings)
        t = time.time()
        while time.time() - t < limit and (L is None or L.p.poll() is None or what != 'open'):
            try: data, who = server.recvfrom(65536)
            except socket.timeout: continue
            if what.encode() in data: return round(time.time() - t, 1), [x.decode('utf8', 'replace') for x in data.split(b'\0') if x], who
        return None
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, 'nsm', env=dict(NSM_URL='osc.udp://127.0.0.1:%d/' % server.getsockname()[1], LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=8000, SLOWFSYNC_FROM=start)); hello = said('/nsm/server/announce', 20); r['announced'] = bool(hello)
            other = L.home + '/other'; os.mkdir(other); shutil.copy(W + '/one.lynx', other + '/other.lynx')
            SC.keys('F6'); time.sleep(1.5); m = L.main(); SC.click(m['x'] + 820, m['y'] + 165); time.sleep(.5); open(start, 'w').close(); SC.keys('ctrl+s'); time.sleep(.4); t = time.time(); SC.keys('alt+F4')
            r['gone_s'] = round(time.time() - t, 2) if until(lambda: not windows(), 30, .02) else None; time.sleep(1)
            if hello: server.sendto(osc('/nsm/client/open', other, 'other', 'nLYNX'), hello[2])
            a = said('open', 60); r['answer_s'], r['answer'] = (a[0], a[1]) if a else (None, None); seen = []; end = time.time() + 170
            while time.time() < end and L.p.poll() is None: seen += [w['name'] for w in windows() if w['name'] not in seen]; time.sleep(.1)
            r['ended_s'] = round(time.time() - t, 1); r['exit'] = L.p.poll(); r['seen'] = seen; r['steps'] = notes(L.project); r['notes'] = [n[:5] for n in L.notes()]
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
            server.close()
    r['ok'] = 'error' not in r and r['announced'] and r['gone_s'] is not None and r['gone_s'] <= MOST and bool(r['answer']) and r['answer'][0] == '/error' and 'closing' in ' '.join(r['answer']) and r['answer_s'] <= 20 and r['exit'] == 0 and r['steps'] == 1 and not any('other' in s for s in r['seen']) and not r['notes']
    return r

def pack(home): return sum(f.endswith('.jsfx') for _, _, k in os.walk(home + '/prof/LYNX/JSFX pack') for f in k)
def first(b): # LYNX's first start on a slow disk (its JSFX scripts are being written), closed after about 10 s: the scripts do not hold the end up, and the next start has them all
    project(); r = dict(build=b, row='first'); start = W + '/slow-from-now'; open(start, 'w').close()
    with Desk(1920, 1080) as SC:
        L = None
        try:
            L = Lynx(b, 'first', scale=100, test_mode=True, env=dict(LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_MS=700, SLOWFSYNC_FROM=start, SLOWFSYNC_LOG=OUT + '/first-%s.fsync' % b)); tree = Tree()
            m = L.main(); ask(m['id'], '_NET_ACTIVE_WINDOW'); time.sleep(.6); r['written'] = pack(L.home); t = time.time(); SC.keys('alt+F4'); r['gone_s'] = round(time.time() - t, 2) if until(lambda: not windows(), 100, .02) else None
            try: L.p.wait(25)
            except P.TimeoutExpired: L.stacks('25s')
            try: L.p.wait(150)
            except P.TimeoutExpired: pass
            r['ended_s'] = round(time.time() - t, 1); r['exit'] = L.p.poll(); r['notes'] = [n[:5] for n in L.notes()]; r['written_at_end'] = pack(L.home); os.remove(start)
            L.p = P.Popen([BUILDS[b], L.project], env=L.env, cwd=L.home, stdout=P.DEVNULL, stderr=P.DEVNULL); until(lambda: L.main(), 60, .2); full = 0
            for i in range(30): # (until the number stays the same for 3 s)
                n = pack(L.home); time.sleep(3)
                if n == pack(L.home) and n > 0 and i > 2: full = n; break
            r['after_next_start'] = full; r['next'] = L.main() is not None
        except Exception as e: r['error'] = repr(e)
        finally:
            if L: L.stop()
    r['ok'] = r.get('gone_s') is not None and r['gone_s'] <= MOST and r['ended_s'] <= 20 and r['exit'] == 0 and not r['notes'] and r['next']; return r

def main():
    with Desk(1920, 1080): plugins = seed()
    if 'CLAP' not in plugins: print('no plug-in was found'); return 2
    ends = {} # row -> build -> when LYNX was gone, on the slow disk
    bad = {b: 0 for b in BUILDS}; n = 0; rows = os.environ.get('ROWS', 'alone inside apart again first save-twice save-quit save-twice-quit save-long save-fails cut dead-hangs dead-pulled nsm').split()
    for name, plugin, sep in (('alone', None, False), ('inside', plugins['CLAP'], False), ('apart', plugins['CLAP'], True)):
        if name not in rows: continue
        for b in BUILDS:
            fast, slow = row(b, name + '-fast', 0, plugin, sep), row(b, name + '-slow', 1500, plugin, sep); fast.pop('old', 0); slow.pop('old', 0); a, c = fast.pop('files', {}), slow.pop('files', {})
            differ = [f for f in sorted(set(a) | set(c)) if not same(f, a.get(f), c.get(f))]; ends.setdefault(name + '-slow', {})[b] = slow.get('ended_s') if slow.get('exit') is not None else None; slow['differ'] = differ; slow['saved'] = len(c); n += 1
            ok = all(x.get('gone_s') is not None and x['gone_s'] <= MOST and x.get('exit') == 0 and not x['notes'] for x in (fast, slow)) and 'main-window.txt' in c and not differ
            bad[b] += not ok; print('ok  ' if ok else 'FAIL', json.dumps(fast), json.dumps(slow), flush=True)
            for f in differ[:4]: print('     ', f, repr(a.get(f, 'NONE')[:300]), '|', repr(c.get(f, 'NONE')[:300]))
    for b in BUILDS if 'again' in rows else (): r = again(b); n += 1; bad[b] += not r['ok']; print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True)
    for name in ('twice', 'quit', 'twice-quit', 'long', 'fails'):
        for b in BUILDS if 'save-' + name in rows else (): r = saves(b, name); ends.setdefault('save-' + name, {})[b] = r.get('ended_s') if r.get('exit') is not None else None; n += 1; bad[b] += not r['ok']; print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True)
    done = [first(b) for b in BUILDS] if 'first' in rows else []; full = max([r.get('after_next_start', 0) for r in done] or [0])
    for r in done: ends.setdefault('first', {})[r['build']] = r.get('ended_s') if r.get('exit') is not None else None
    for r in done: ok = r['ok'] and r['after_next_start'] == full > 0; n += 1; bad[r['build']] += not ok; print('ok  ' if ok else 'FAIL', json.dumps(r), flush=True)
    for b in BUILDS if 'cut' in rows else ():
        r, now, old, fast = cut(b, plugins['CLAP']); ends.setdefault('cut-slow', {})[b] = r.get('ended_s') if r.get('exit') is not None else None; n += 1; bad[b] += not r['ok']; print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True)
        for f in r['broken'][:4]: print('     ', f, repr(old.get(f, 'NONE')[:200]), '|', repr(now.get(f, 'NONE')[:200]), '|', repr(fast.get(f, 'NONE')[:200]))
    for b in BUILDS if 'nsm' in rows else (): # (0.1.35.1 knows no session manager)
        if b == 'rel': continue
        r = nsm(b); n += 1; bad[b] += not r['ok']; print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True)
    for name in ('hangs', 'pulled'):
        for b in BUILDS if 'dead-' + name in rows else (): r = dead(b, name); n += 1; bad[b] += not r['ok']; print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True)
    # and LYNX does not stay longer in the background than 0.1.35.1 did (its windows are gone long before; LATER s: less than one file sync of these rows).
    # The one exception, decided by the coordinator (12-28): `cut`, a plug-in loaded and 25 s for each file sync. LYNX waits up to 60 s for its settings
    # files there, 0.1.35.1 was gone after 30 s, all of them with its window frozen on the screen (run 52309928546: 60.0 s against 30.0 s, the window
    # gone after 0.02 s against 30.04 s; no file with its old contents in either). `dead` has a limit of its own, 0.1.35.1 stayed for good
    for name, e in ends.items():
        if 'rel' not in e or 'head' not in e or name in ('save-twice', 'save-fails'): continue
        stated = name == 'cut-slow' # (the exception: not longer than its own limit)
        ok = e['head'] is not None and (e['head'] <= WAITS if stated else e['rel'] is None or e['head'] <= e['rel'] + LATER); n += 1; bad['head'] += not ok
        if stated: print('ok  ' if ok else 'FAIL', 'stated exception, up to %d s in the background: %s, %s s against %s s in 0.1.35.1' % (WAITS, name, e['head'], e['rel']), flush=True); continue
        print('ok  ' if ok else 'FAIL', 'not longer in the background than 0.1.35.1: %s, %s s against %s s' % (name, e['head'], e['rel']), flush=True)
    print('rows %d; red: %s' % (n, bad)); return 1 if bad['head'] else 0
sys.exit(main())
