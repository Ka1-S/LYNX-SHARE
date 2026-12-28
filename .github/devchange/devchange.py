#!/usr/bin/env python3
"""Round 192e (issue #493), throw-away: what a Windows audio device change does to LYNX while it plays.
  devchange.py <LYNX.exe> <devices.json> <out folder>
LYNX plays a 440 Hz tone on "CABLE Input" (Windows Audio, a fresh profile); Play is a real Space key (SendInput). Then, while
it plays, a second device is disabled and enabled (pnputil), the device LYNX plays on is lost for 3 s and back (its endpoint,
then the whole card). probe.py (its own process) measures the message thread's answers every 5 ms, record.py records
"CABLE Output". Per change: the longest message-thread stall and the longest output gap. Exit code 1: the run itself failed
(no window, no sound after Play); the measured stalls never fail it."""
import array, ctypes as C, ctypes.wintypes as W, json, math, os, shutil, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
APP, DEVS, OUT = os.path.abspath(sys.argv[1]), sys.argv[2], os.path.abspath(sys.argv[3])
dev = json.load(open(DEVS, encoding='utf-8-sig'))
shutil.rmtree(OUT, ignore_errors=True)
PROF = os.path.join(OUT, 'profile'); os.makedirs(os.path.join(PROF, 'LYNX'))
STOP = os.path.join(OUT, 'stop')
pc = time.perf_counter
notes = []
def say(s):
    print(s, flush=True); notes.append(s)

# --- the tone, the project, the profile
RATE, HZ, SECONDS = 44100, 440.0, 60        # (440 Hz * 60 s: whole periods, so the clips join without a step)
wav = os.path.join(OUT, 'tone.wav')
a = array.array('h')
for i in range(RATE * SECONDS):
    v = int(9000 * math.sin(2 * math.pi * HZ * i / RATE)); a.append(v); a.append(v)
import wave
w = wave.open(wav, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(a.tobytes()); w.close()
CLIPTICKS = SECONDS * 1920                  # (960 ticks a beat, 120 BPM: 1920 a second)
song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "beatsLaw190gx": True, "warpLaw190ik": True, "clipNotes190lq": True, "bpm": 120.0,
        "beatsPerBar": 4, "mixerLevelPdc190hq": True, "currentPattern": 0,
        "channels": [{"name": "Tone", "instrument": "audioClip", "volume": 0.78, "pan": 0.0, "muted": False, "sample": wav, "engineRev": 32, "mixer": 1,
                      "samplerSettings": {"pitch": 0.0, "attack": 0.0, "decay": 0.0, "sustain": 1.0, "release": 0.0, "stretchBeats": 0.0, "keepPitch": False, "region": [0.0, 1.0],
                                          "reverse": False, "cut": False, "filter": [20000.0, 0.0, 0], "declickMode": 1}, "uid": "0000010000000001"}],
        "patterns": [{"name": "Pattern 1", "colour": "d9534f", "notes": []}], "automations": [], "sfModBase190he": True,
        # the tone file three times in a row on track One (3 minutes of sound); an empty pattern on track 6 keeps the song long
        "playlist": [[0, 5, 0, 3 * CLIPTICKS + 9600, 0, 0, -1]] +
                    [[0, 0, k * CLIPTICKS, CLIPTICKS, 0, 1, 0, 0, 0, 1.0, False, 0.0, 0.0, 0.0, False, 1.0, '00000100000000%02d' % (k + 2)] for k in range(3)],
        "clipFadesPerClip": True, "playlistTracks": [[0, "One", False], [1, "Two", False]], "playlistRowHeight": 48,
        "arrangements": [{"name": "Arrangement 1"}], "currentArrangement": 0, "mode": "song",
        "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}, {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}]}
PROJECT = os.path.join(OUT, 'devchange.lynx')
json.dump(song, open(PROJECT, 'w'))
def xmlattr(s): return s.replace('&', '&amp;').replace('"', '&quot;').replace('<', '&lt;')
profile = {'audio-device.xml': '<?xml version="1.0" encoding="UTF-8"?>\n\n<DEVICESETUP deviceType="Windows Audio" audioOutputDeviceName="%s" audioInputDeviceName="" '
           'audioDeviceInChans="0" audioDeviceOutChans="11"/>\n' % xmlattr(dev['lynx_output']),
           'language.txt': 'en', 'setup-done.txt': '2026-12-26T20:03:35.337-03:00', 'support-note.txt': 'launches=2\nnext=999\nshow=0\n',
           'ui-scale-hint.txt': '1', 'whats-new-shown.txt': '9.9.9', 'defaults-seen.txt': '9.9.9', 'windows-tip.txt': '3', 'scan-retry.txt': '3', 'plugin-database.txt': ''}
for f, t in profile.items(): open(os.path.join(PROF, 'LYNX', f), 'w', encoding='utf-8').write(t)
UILOG = os.path.join(PROF, 'LYNX', 'ui.log')

# --- Win32
u, k32 = C.WinDLL('user32', use_last_error=True), C.WinDLL('kernel32', use_last_error=True)
EnumProc = C.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
u.EnumWindows.argtypes = [EnumProc, W.LPARAM]
u.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]; u.GetWindowThreadProcessId.restype = W.DWORD
u.GetWindowTextW.argtypes = [W.HWND, W.LPWSTR, C.c_int]
u.GetClassNameW.argtypes = [W.HWND, W.LPWSTR, C.c_int]
u.GetWindowRect.argtypes = [W.HWND, C.POINTER(W.RECT)]
u.IsWindowVisible.argtypes = u.IsIconic.argtypes = u.SetForegroundWindow.argtypes = u.BringWindowToTop.argtypes = [W.HWND]
u.GetForegroundWindow.restype = W.HWND
u.ShowWindow.argtypes = [W.HWND, C.c_int]
u.AttachThreadInput.argtypes = [W.DWORD, W.DWORD, W.BOOL]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.MapVirtualKeyW.argtypes = [W.UINT, W.UINT]
def pid_of(h):
    p = W.DWORD(); u.GetWindowThreadProcessId(h, C.byref(p)); return p.value
def text(h, fn=u.GetWindowTextW):
    b = C.create_unicode_buffer(256); fn(h, b, 256); return b.value
def windows(pid):                           # [(area, hwnd, title, class)] of the visible top-level windows of pid
    found = []
    def cb(h, _):
        if pid_of(h) == pid and u.IsWindowVisible(h):
            r = W.RECT(); u.GetWindowRect(h, C.byref(r))
            found.append(((r.right - r.left) * (r.bottom - r.top), h, text(h), text(h, u.GetClassNameW), (r.left, r.top, r.right, r.bottom)))
        return True
    u.EnumWindows(EnumProc(cb), 0)
    return sorted(found, reverse=True)
class KEYBDINPUT(C.Structure): _fields_ = [('wVk', W.WORD), ('wScan', W.WORD), ('dwFlags', W.DWORD), ('time', W.DWORD), ('dwExtraInfo', C.c_size_t)]
class MOUSEINPUT(C.Structure): _fields_ = [('dx', W.LONG), ('dy', W.LONG), ('mouseData', W.DWORD), ('dwFlags', W.DWORD), ('time', W.DWORD), ('dwExtraInfo', C.c_size_t)]
class _IU(C.Union): _fields_ = [('ki', KEYBDINPUT), ('mi', MOUSEINPUT)]
class INPUT(C.Structure): _fields_ = [('type', W.DWORD), ('u', _IU)]
u.SendInput.argtypes = [W.UINT, C.POINTER(INPUT), C.c_int]
def key(vk):
    scan = u.MapVirtualKeyW(vk, 0)
    for flags in (0, 2):                    # down, KEYEVENTF_KEYUP
        i = INPUT(type=1); i.u.ki = KEYBDINPUT(vk, scan, flags, 0, 0)
        n = u.SendInput(1, C.byref(i), C.sizeof(INPUT))
        if n != 1: say('SendInput failed: %d' % C.get_last_error())
        time.sleep(0.05)
def front(h, pid):
    if u.IsIconic(h): u.ShowWindow(h, 9)
    for attempt in range(5):
        if pid_of(u.GetForegroundWindow()) == pid: return True
        fg = u.GetForegroundWindow()
        me, fgt, tgt = k32.GetCurrentThreadId(), u.GetWindowThreadProcessId(fg, None), u.GetWindowThreadProcessId(h, None)
        u.AttachThreadInput(me, fgt, True); u.AttachThreadInput(me, tgt, True)
        u.BringWindowToTop(h); u.SetForegroundWindow(h)
        u.AttachThreadInput(me, fgt, False); u.AttachThreadInput(me, tgt, False)
        time.sleep(0.3)
    return pid_of(u.GetForegroundWindow()) == pid
def shot(name):
    try:
        from PIL import ImageGrab
        ImageGrab.grab(all_screens=True).save(os.path.join(OUT, 'shot-%s.png' % name))
    except Exception as e: say('no shot %s: %r' % (name, e))
def uilog_size():
    try: return os.path.getsize(UILOG)
    except OSError: return 0

# --- the recording
RAW = os.path.join(OUT, 'cable-output.raw')
rec = subprocess.Popen([sys.executable, '-I', os.path.join(HERE, 'record.py'), 'CABLE Output', RAW, STOP],
                       stdout=open(os.path.join(OUT, 'record.out'), 'w'), stderr=subprocess.STDOUT)
def level(seconds):                         # the recording's RMS over its last seconds (None: nothing yet)
    try:
        rate = int(open(RAW + '.rate').read()); n = int(rate * seconds) * 4
        with open(RAW, 'rb') as f:
            f.seek(0, 2); size = f.tell(); f.seek(max(0, size - n) // 4 * 4); b = f.read()
        x = array.array('f'); x.frombytes(b[:len(b) // 4 * 4])
        return math.sqrt(sum(s * s for s in x) / max(1, len(x))) if len(x) else None
    except (OSError, ValueError): return None

# --- LYNX
env = dict(os.environ, LYNX_PROFILE_DIR=PROF, LYNX_TRACE_UI='1', LYNX_OFFLINE='1', LYNX_NO_FL='1')
t_launch = pc()
app = subprocess.Popen([APP, PROJECT], env=env, cwd=os.path.dirname(APP), stdout=open(os.path.join(OUT, 'lynx-stdout.log'), 'w'), stderr=subprocess.STDOUT)
say('LYNX pid %d: %s %s' % (app.pid, APP, PROJECT))
events, probe, failed = [], None, None
try:
    main = None
    for _ in range(240):
        time.sleep(0.5)
        if app.poll() is not None: failed = 'LYNX ended at start (exit %s)' % app.returncode; break
        ws = windows(app.pid)
        if ws and ws[0][0] > 400 * 300: main = ws[0][1]
        if main and os.path.exists(UILOG) and 'audio: callbacks' in open(UILOG, errors='replace').read(): break
    if failed is None and main is None: failed = 'no LYNX window in 120 s'
    if failed: raise RuntimeError(failed)
    say('window after %.1f s; windows: %s' % (pc() - t_launch, windows(app.pid)))
    time.sleep(8)                                  # (start-up settles: a fresh profile's first second is busy)
    ws = windows(app.pid); main = ws[0][1]
    say('windows now: %s' % ws)
    shot('started')
    probe = subprocess.Popen([sys.executable, '-I', os.path.join(HERE, 'probe.py'), str(main), os.path.join(OUT, 'probe.txt'), STOP])
    time.sleep(3)
    say('level before Play: %s' % level(0.5))
    ok = front(main, app.pid)
    say('LYNX in front: %s (foreground %r)' % (ok, text(u.GetForegroundWindow())))
    events.append(('play', pc(), None, uilog_size())); key(0x20)
    time.sleep(2.5)
    lv = level(0.5); say('level 2.5 s after Space: %s' % lv)
    if not lv or lv < 0.003:
        shot('no-sound'); say('no sound: Space again')
        front(main, app.pid); key(0x20); time.sleep(2.5); lv = level(0.5); say('level after a second Space: %s' % lv)
        if not lv or lv < 0.003: failed = 'no sound on CABLE Output after Play'
    shot('playing')
    time.sleep(4)                                  # quiet: [play + 2.5, play + 6.5]

    def pnp(name, verb, instance, after):
        a = pc(); before = uilog_size()
        r = subprocess.run(['pnputil', '/%s-device' % verb, instance], capture_output=True, text=True)
        b = pc()
        out = (r.stdout + r.stderr).strip().replace('\r', '')
        if r.returncode not in (0, 3010):     # (pnputil missing the verb: PowerShell's own)
            ps = 'Disable-PnpDevice' if verb == 'disable' else 'Enable-PnpDevice'
            r2 = subprocess.run(['powershell', '-NoProfile', '-Command', "%s -InstanceId '%s' -Confirm:$false" % (ps, instance)], capture_output=True, text=True)
            b = pc(); out += ' | %s: %d %s' % (ps, r2.returncode, (r2.stdout + r2.stderr).strip())
        events.append((name, a, b, before))
        say('%-22s %s %s: %.0f ms, exit %d: %s' % (name, verb, instance, (b - a) * 1000, r.returncode, out[-300:]))
        time.sleep(after)
    other = dev.get('other_card')
    if other:
        pnp('other-off', 'disable', other, 4)
        pnp('other-on', 'enable', other, 4)
    else: say('no second device: the other-device cases are skipped')
    q0 = pc(); time.sleep(4); events.append(('quiet', q0, pc(), None))
    pnp('lynx-endpoint-off', 'disable', dev['lynx_endpoint'], 3)
    shot('endpoint-off')
    pnp('lynx-endpoint-on', 'enable', dev['lynx_endpoint'], 7)
    shot('endpoint-on')
    pnp('lynx-card-off', 'disable', dev['lynx_card'], 3)
    shot('card-off')
    pnp('lynx-card-on', 'enable', dev['lynx_card'], 9)
    shot('card-on')
    if other:
        pnp('other-off-2', 'disable', other, 4)
        pnp('other-on-2', 'enable', other, 4)
    q0 = pc(); time.sleep(3); events.append(('quiet-end', q0, pc(), None))
    shot('end')
except Exception as e:
    failed = failed or repr(e); say('stopped: %r' % (e,))
finally:
    open(STOP, 'w').write('stop')
    for p in (probe, rec):
        if p is None: continue
        try: p.wait(20)
        except subprocess.TimeoutExpired: p.kill()
    alive = app.poll() is None
    say('LYNX alive at the end: %s' % alive)
    if alive:
        for area, h, *_ in windows(app.pid): u.PostMessageW(h, 0x0010, 0, 0)   # WM_CLOSE
        try: app.wait(15)
        except subprocess.TimeoutExpired: shot('close'); app.kill()
json.dump([list(e) for e in events], open(os.path.join(OUT, 'events.json'), 'w'), indent=1)

# --- what was measured
rows = []
probe_lines = []
if os.path.exists(os.path.join(OUT, 'probe.txt')):
    for l in open(os.path.join(OUT, 'probe.txt')):
        p = l.split()
        if len(p) == 3: probe_lines.append((float(p[0]), float(p[1]), p[2] == '1'))
def stall(a, b):                                   # the longest round trip of a call whose wait overlaps [a, b]: (ms, at s after a)
    best = (0.0, None)
    for t, ms, ok in probe_lines:
        if t <= b and t + ms / 1000 >= a and ms > best[0]: best = (ms, t - a)
    return best
blocks = []                                        # (perf_counter at the block's end, frames, block's first frame)
x = array.array('f')
try:
    RATE_REC = int(open(RAW + '.rate').read())
    x.frombytes(open(RAW, 'rb').read()[:os.path.getsize(RAW) // 4 * 4])
    prev = 0
    for l in open(RAW + '.clock'):
        p = l.split()
        if len(p) >= 2: t, tot = float(p[0]), int(p[1]); blocks.append((t, tot - prev, prev)); prev = tot
except (OSError, ValueError) as e:
    RATE_REC = 48000; say('no recording: %r' % (e,))
WIN = 0.005
import bisect, numpy as np
PIECES = []                                        # (t, rms or None for a hole in the recording, seconds) in time order
xa, last_t, n5 = np.frombuffer(x.tobytes(), dtype=np.float32) if len(x) else np.zeros(0, np.float32), None, int(RATE_REC * WIN)
for t_end, frames, first in blocks:
    t0 = t_end - frames / RATE_REC
    if last_t is not None and t0 - last_t > 0.05: PIECES.append((last_t, None, t0 - last_t))   # (the recorder lost the endpoint)
    m = frames // n5
    if m:
        r = np.sqrt(np.mean(xa[first:first + m * n5].reshape(m, n5).astype(np.float64) ** 2, axis=1))
        PIECES.extend((t0 + k * WIN, float(r[k]), WIN) for k in range(m))
    last_t = t_end
PT = [p[0] for p in PIECES]
def windows5(a, b): return PIECES[bisect.bisect_left(PT, a):bisect.bisect_right(PT, b)]
SILENT = 0.003
def gaps(a, b):                                    # (longest silence ms, its start s after a, silent pieces, longest recorder hole ms)
    best, start, run, run0, count, hole = 0.0, None, 0.0, None, 0, 0.0
    for t, r, d in windows5(a, b):
        if r is None: hole = max(hole, d * 1000); run, run0 = 0.0, None; continue
        if r < SILENT:
            count += 1
            if run0 is None: run0 = t
            run += d
            if run > best: best, start = run, run0 - a
        else: run, run0 = 0.0, None
    return best * 1000, start, count, hole
def back(a, b):                                    # the first time after a that sound lasts 200 ms (s after a), None: never
    run = 0.0
    for t, r, d in windows5(a, b):
        run = run + d if r is not None and r >= SILENT else 0.0
        if run >= 0.2: return t - 0.2 - a
    return None
say('')
say('%-20s %10s %10s %9s %12s %12s %8s %s' % ('case', 'cmd ms', 'stall ms', 'stall at', 'gap ms', 'gap at', 'silent5ms', 'recorder hole ms / sound back'))
evs = {e[0]: e for e in events}
play = evs.get('play')
cases = []
if play: cases.append(('quiet-after-play', play[1] + 2.5, play[1] + 6.5, None))
for name, a, b, _ in events:
    if name == 'play': continue
    if name.startswith('quiet'): cases.append((name, a, b, None)); continue
    cases.append((name, a, b + 3.0, b))
for name, a, b, cmd_end in cases:
    ms, at = stall(a, b)
    g, gat, cnt, hole = gaps(a, b)
    extra = ''
    if name.endswith('-on') and cmd_end:
        bk = back(a, cmd_end + 10); extra = 'sound back %s s after the enable began' % ('%.2f' % bk if bk is not None else 'NEVER (10 s)')
    if name.endswith('-off') and cmd_end:
        nxt = [e for e in events if e[1] > a and e[0].endswith('-on')]
        if nxt: g2, gat2, cnt2, hole2 = gaps(a, nxt[0][1] + 10); extra = 'off..on+10 s: longest silence %.0f ms' % g2
    say('%-20s %10s %10.1f %9s %12.0f %12s %8d %s %s' % (name, '%.0f' % ((cmd_end - a) * 1000) if cmd_end else '-', ms, '%.2f' % at if at is not None else '-',
                                                     g, '%.2f' % gat if gat is not None else '-', cnt, '%.0f' % hole, extra))
    rows.append(dict(case=name, stall_ms=ms, gap_ms=g, recorder_hole_ms=hole, note=extra))
if probe_lines:
    say('probe: %d calls, longest round trip overall %.1f ms, failed calls %d' % (len(probe_lines), max(p[1] for p in probe_lines), sum(1 for p in probe_lines if not p[2])))
    big = [(t, ms) for t, ms, ok in probe_lines if ms > 50]
    for t, ms in big[:60]:
        near = min(events, key=lambda e: abs(t - e[1])) if events else None
        say('  stall %.1f ms at %.3f (%s %+.2f s)' % (ms, t, near[0] if near else '?', t - near[1] if near else 0))
json.dump(rows, open(os.path.join(OUT, 'results.json'), 'w'), indent=1)

# LYNX's own lines: ui.log with the changes marked where the file was when each began
try:
    log = open(UILOG, 'rb').read()
    marks = sorted([(e[3], e[0]) for e in events if e[3] is not None])
    parts, pos = [], 0
    for off, name in marks:
        parts.append(log[pos:off]); parts.append(('======== %s begins here (ui.log is written once a second)\n' % name).encode()); pos = off
    parts.append(log[pos:])
    open(os.path.join(OUT, 'ui-marked.log'), 'wb').write(b''.join(parts))
except OSError as e: say('no ui.log: %r' % (e,))
open(os.path.join(OUT, 'notes.txt'), 'w').write('\n'.join(notes) + '\n')
summary = os.environ.get('GITHUB_STEP_SUMMARY')
if summary:
    with open(summary, 'a') as s: s.write('### Device change: %s\n```\n%s\n```\n' % (os.path.basename(OUT), '\n'.join(notes[-40:])))
if failed: say('FAILED: %s' % failed); sys.exit(1)
