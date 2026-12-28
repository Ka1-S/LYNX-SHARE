# Round 192a (#567): the rows of tests/round/viewcap192a.sh. A plug-in's window is opened by a click on its mixer slot:
#   greedy   its view asks for twice its size again and again
#   options  LYNX's own options page of the plug-in is opened and left three times (0.1.35.1 at 200 %, ZL Equalizer 2 as LV2: the
#            window doubled with each answer until LYNX crashed)
#   closing  its view keeps changing between two ordinary sizes; its window is opened and closed 40 times
# LYNX has to live, close that window when asked, answer a click, keep every window within twice the screen (4096 at least) and its memory within bounds, and close with code 0.
#   handoff  (VST3) three parts of the plug-in listen to one source and take themselves back while the first is called, 30 times a second for 6 s
from realuser192a import *
def peak(L): # MB: the most memory LYNX and its plug-ins' processes ever had
    o = 0
    for p in [L.p.pid] + hosts():
        try: o += int(re.search(r'VmHWM:\s+(\d+)', open('/proc/%d/status' % p).read())[1]) // 1024
        except (OSError, TypeError): pass
    return o

def most(side, k): return max(2 * side, 4096) + 60 * k # (core/HostedSize.h, and LYNX's own header above the view)

def row(build, kind, fmt, plugin, sep, scale):
    k = scale / 100; size = (1920 * scale // 100, 1080 * scale // 100); tag = '%s-%s-%s-%d' % (kind, fmt, 'apart' if sep else 'inside', scale)
    project(plugin, sep); r = dict(build=build, row=tag, largest=(0, 0), opened=False, trips=0); big = [0, 0]
    with Desk(*size) as SC:
        L = None
        try:
            L = Lynx(build, tag, env=dict(LD_PRELOAD=W + '/slowfsync.so', SLOWFSYNC_LOG='%s/%s-%s.fsync' % (OUT, tag, build), LYNX_TEST_VIEW_KIND=dict(greedy='greedy', closing='swing', handoff='handoff').get(kind, '')), scale=scale, test_mode=True)
            mine = lambda: [w for w in L.others() if plugin['name'] in w['name']]
            def watch(sec):
                t = time.time()
                while time.time() - t < sec and L.alive():
                    for w in mine(): r['opened'] = True; big[0] = max(big[0], w['w']); big[1] = max(big[1], w['h'])
                    time.sleep(.05)
            r['mixer'] = mixer(L, k); m = L.main(); SC.click(m['x'] + NOTIPS[0] * k, m['y'] + NOTIPS[1] * k); time.sleep(.7)
            m = L.main(); SC.click(m['x'] + SLOT[0] * k, m['y'] + SLOT[1] * k); watch(10 if kind == 'greedy' else 6 if kind == 'handoff' else 4); L.shot('open')
            if kind == 'closing':
                for i in range(40):
                    if not L.alive(): break
                    for w in mine(): ask(w['id'], '_NET_CLOSE_WINDOW')
                    if not until(lambda: not mine(), 5, .02): break
                    r['trips'] = i + 1; m = L.main()
                    if m is None: break
                    SC.click(m['x'] + SLOT[0] * k, m['y'] + SLOT[1] * k); until(mine, 5, .02); time.sleep(.3 + .037 * (i % 9))
            if kind == 'options' and mine():
                for i in range(3):
                    if not (L.alive() and mine()): break
                    w = mine()[0]; SC.click(w['x'] + 84 * k, w['y'] + 23 * k); watch(2)
                    if not (L.alive() and mine()): break
                    w = mine()[0]; SC.click(w['x'] + 43 * k, w['y'] + 23 * k); watch(3); r['trips'] = i + 1
                L.shot('after')
            if kind == 'closing' and L.alive(): # (its view goes on changing: a menu of LYNX does not stay open beside it, in 0.1.35.1 either)
                L.shot('last')
                for w in mine(): ask(w['id'], '_NET_CLOSE_WINDOW')
                until(lambda: not mine(), 5, .05); time.sleep(.5)
            if kind == 'greedy' and L.alive() and mine(): # (it covers the screen: the user closes it, as from its icon's menu or a taskbar)
                for w in mine(): ask(w['id'], '_NET_CLOSE_WINDOW')
                r['closed'] = bool(until(lambda: not mine(), 5, .05)); time.sleep(.5)
            r['alive'] = L.alive(); r['peak_mb'] = peak(L) if L.alive() else None; r['answers_s'] = answers(L, k) if L.alive() else None
            r.update(close(L) if L.alive() else dict(exit=L.p.returncode)); r['notes'] = [n[:5] for n in L.notes()]
        except Exception as e: r['error'] = repr(e)
        finally:
            if L:
                L.stop()
                for f in L.notes(): shutil.copy(L.prof + '/autosave/' + f, '%s/%s-%s-%s' % (OUT, tag, build, f)) # (the stacks, for whoever reads a red row)
                shutil.rmtree(L.home + '/prof', ignore_errors=True)
    r['largest'] = tuple(big)
    r['ok'] = bool(r['opened'] and r.get('alive') and r.get('answers_s') is not None and r['answers_s'] < 3 and r.get('closed', True) and big[0] <= most(size[0], k) and big[1] <= most(size[1], k)
                   and (r['peak_mb'] or 9e9) < 2000 and r.get('exit') == 0 and 'crash' not in r['notes'] and r['trips'] == dict(greedy=0, options=3, closing=40, handoff=0)[kind])
    print('ok  ' if r['ok'] else 'FAIL', json.dumps(r), flush=True); return r

def main():
    with Desk(1920, 1080): plugins = seed()
    if len(plugins) < 4: print('not every format was found'); return 2
    bad = {b: 0 for b in BUILDS}; n = 0; only = os.environ.get('ROWS', '').split()
    for kind, scales, modes in (('greedy', (100, 200), (False, True)), ('options', (150, 200), (False,)), ('closing', (100,), (False,)), ('handoff', (100,), (False, True))):
        for fmt in ('LV2', 'VST3', 'CLAP', 'VST') if kind != 'handoff' else ('VST3',):
            for scale in scales:
                for sep in modes:
                    if only and '%s-%s-%s-%d' % (kind, fmt, 'apart' if sep else 'inside', scale) not in only: continue
                    n += 1
                    for b in BUILDS: bad[b] += not row(b, kind, fmt, plugins[fmt], sep, scale)['ok']
    print('rows %d; red: %s' % (n, bad)); return 1 if bad['head'] else 0
sys.exit(main())
