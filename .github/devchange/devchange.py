#!/usr/bin/env python3
"""Round 192e (issue #493), throw-away: what a Windows audio device change does to LYNX while it plays.
  devchange.py <LYNX.exe> <devices.json> <out folder>
LYNX plays a 440 Hz tone on "CABLE Input" (Windows Audio, a fresh profile); Play is a real Space key (SendInput). Then, while
it plays, a second device is disabled and enabled (pnputil), the device LYNX plays on is lost for 3 s and back (its endpoint,
then by the Sound panel's Disable/Enable; then the second card is removed and added, and the Windows Audio service
restarted). probe.py (its own process) measures the message thread's answers every 5 ms, record.py records
"CABLE Output". Per change: the longest message-thread stall and the longest output gap. Exit code 1: the run itself failed
(no window, no sound after Play); the measured stalls never fail it."""
import array, bisect, ctypes as C, ctypes.wintypes as W, json, math, os, shutil, subprocess, sys, time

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
u.SendMessageTimeoutW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM, W.UINT, W.UINT, C.POINTER(C.c_size_t)]; u.SendMessageTimeoutW.restype = C.c_size_t
u.IsHungAppWindow.argtypes = [W.HWND]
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
# (round 192e) every step of the run has its own limit: a step that hangs is named, pictured and left behind, and the run goes
# on (before, one hang ate the job's 40 minutes and nothing was uploaded). Whether LYNX itself answered then is logged too:
# LYNX not answering while a device changes is a fault of LYNX, not of the test.
import threading
LYNX_WINDOW = [None]
def lynx_answers():
    h = LYNX_WINDOW[0]
    if not h: return 'no window known'
    res = C.c_size_t(); t = pc()
    ok = u.SendMessageTimeoutW(h, 0, 0, 0, 0x0002, 5000, C.byref(res))   # WM_NULL, SMTO_ABORTIFHUNG, 5 s
    return 'LYNX answers (%.0f ms)' % ((pc() - t) * 1000) if ok else 'LYNX DOES NOT ANSWER (5 s, hung %s)' % bool(u.IsHungAppWindow(h))
def bounded(name, fn, limit=60.0):
    box = {}
    def work():
        try: C.OleDLL('ole32').CoInitializeEx(None, 0)   # (the COM calls run on this thread: SetDefaultEndpoint, visibility)
        except OSError: pass
        try: box['out'] = fn()
        except Exception as e: box['out'] = 'error %r' % (e,)
    th = threading.Thread(target=work, daemon=True); th.start(); th.join(limit)
    if th.is_alive():
        msg = 'TIMEOUT: step %s still running after %.0f s; %s' % (name, limit, lynx_answers())
        say(msg); shot('timeout-' + name)
        return msg
    return box.get('out')
def uilog_size():
    try: return os.path.getsize(UILOG)
    except OSError: return 0

# the Sound control panel's endpoint Disable / Enable: IPolicyConfig::SetEndpointVisibility (undocumented, Windows 7 and later;
# vtable slot 14 after IUnknown's 3: GetMixFormat .. SetDefaultEndpoint, SetEndpointVisibility)
import uuid
ole32 = C.OleDLL('ole32')
class GUID(C.Structure): _fields_ = [('Data1', C.c_uint32), ('Data2', C.c_uint16), ('Data3', C.c_uint16), ('Data4', C.c_ubyte * 8)]
def guid(text):
    g, v = GUID(), uuid.UUID(text); g.Data1, g.Data2, g.Data3 = v.fields[0], v.fields[1], v.fields[2]; g.Data4[:] = list(v.bytes[8:]); return g
try: ole32.CoInitializeEx(None, 0)
except OSError as e: say('CoInitializeEx: %r' % (e,))
def visibility(endpoint, visible):
    p = C.c_void_p()
    ole32.CoCreateInstance(C.byref(guid('870af99c-171d-4f9e-af0d-e63df40c2bc9')), None, 23, C.byref(guid('f8679f50-850a-41cf-9c72-430f290290c8')), C.byref(p))
    vt = C.cast(p, C.POINTER(C.POINTER(C.c_void_p)))[0]
    hr = C.WINFUNCTYPE(C.c_long, C.c_void_p, C.c_wchar_p, C.c_int)(vt[14])(p, endpoint, visible)
    C.WINFUNCTYPE(C.c_ulong, C.c_void_p)(vt[2])(p)
    return 'hr 0x%08x' % (hr & 0xffffffff)
# (round 192e) IPolicyConfig::SetDefaultEndpoint (vtable slot 13): Windows' default output for every role (console,
# multimedia, communications), as the Sound panel's "Set as default" does
def set_default(endpoint):
    p = C.c_void_p()
    ole32.CoCreateInstance(C.byref(guid('870af99c-171d-4f9e-af0d-e63df40c2bc9')), None, 23, C.byref(guid('f8679f50-850a-41cf-9c72-430f290290c8')), C.byref(p))
    vt = C.cast(p, C.POINTER(C.POINTER(C.c_void_p)))[0]
    hrs = [C.WINFUNCTYPE(C.c_long, C.c_void_p, C.c_wchar_p, C.c_int)(vt[13])(p, endpoint, role) & 0xffffffff for role in (0, 1, 2)]
    C.WINFUNCTYPE(C.c_ulong, C.c_void_p)(vt[2])(p)
    return 'hr ' + ' '.join('0x%08x' % h for h in hrs)
def default_output():
    try:
        import sounddevice as sd
        sd._terminate(); sd._initialize()
        for h in sd.query_hostapis():
            if h['name'] == 'Windows WASAPI' and h['default_output_device'] >= 0: return sd.query_devices(h['default_output_device'])['name']
    except Exception as e: return 'error %r' % (e,)
    return None
# what JUCE's DSoundDeviceList::scan does (DirectSoundEnumerateW, then DirectSoundCaptureEnumerateW), timed in this process
DSCB = C.WINFUNCTYPE(W.BOOL, C.c_void_p, W.LPCWSTR, W.LPCWSTR, C.c_void_p)
def ds_scan():
    try:
        ds = C.WinDLL('dsound'); names = []
        cb = DSCB(lambda g, desc, mod, ctx: names.append(desc) or True)
        t = pc(); ds.DirectSoundEnumerateW(cb, None); t1 = pc(); ds.DirectSoundCaptureEnumerateW(cb, None); t2 = pc()
        return 'outputs %.1f ms + inputs %.1f ms, %d names: %s' % ((t1 - t) * 1000, (t2 - t1) * 1000, len(names), names)
    except Exception as e: return 'error %r' % (e,)

# a reference tone from this process into LYNX's output endpoint (1500 Hz, quiet): CABLE Output must hear it, whatever LYNX
# does; it tells a silent LYNX from a broken cable (run 3: after the endpoint's Disable / Enable LYNX said "back" and played,
# and nothing came through)
REF_HZ = 1500.0
def ref_tone(name, seconds=1.0):
    try:
        import sounddevice as sd, numpy as np
        listed = bounded(name + '-devices', lambda: (sd._terminate(), sd._initialize(), list(enumerate(sd.query_devices())))[2], 20.0)
        if not isinstance(listed, list): say('%s: the device list did not come: %s' % (name, listed)); return
        found = [(i, d) for i, d in listed if d['max_output_channels'] > 0 and d['name'] == dev['lynx_output']
                 and sd.query_hostapis(d['hostapi'])['name'] == 'Windows WASAPI']
        if not found: say('%s: no %r' % (name, dev['lynx_output'])); return
        i, d = found[0]; rate = int(d['default_samplerate'])
        t = np.arange(int(rate * seconds)) / rate; y = (0.05 * np.sin(2 * np.pi * REF_HZ * t)).astype(np.float32)
        y = np.stack([y] * min(2, d['max_output_channels']), 1)
        a = pc(); bounded(name, lambda: sd.play(y, rate, device=i, blocking=True), 20.0); b = pc()
        events.append((name, a, b, uilog_size())); say('%s: %.0f ms on %r' % (name, (b - a) * 1000, d['name']))
    except Exception as e: say('%s: error %r' % (name, e))

# --- the recording
RAW = os.path.join(OUT, 'cable-output.raw')
rec = subprocess.Popen([sys.executable, '-I', os.path.join(HERE, 'record.py'), dev['record_input'] or 'CABLE Output', RAW, STOP],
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
# (round 192e) the repair's jobs lost their runner ("lost communication": a process starving it for CPU or memory) where
# 0.1.35.1's did not: LYNX runs below normal priority here, and a watchdog writes its CPU, memory, threads and handles every
# second to lynx-usage.txt and stops LYNX past 6 GB or 3.5 cores for 10 s, naming the step it was at
WATCH = {'step': 'start-up', 'stopped': None}
def watchdog():
    try:
        import psutil
        p = psutil.Process(app.pid)
        try: p.nice(psutil.BELOW_NORMAL_PRIORITY_CLASS)
        except Exception as e: say('priority: %r' % (e,))
        p.cpu_percent(None); hot = 0
        with open(os.path.join(OUT, 'lynx-usage.txt'), 'w', buffering=1) as f:
            f.write('# s step cpu%% rss_MB threads handles\n')
            while app.poll() is None and not os.path.exists(STOP):
                time.sleep(1.0)
                try: cpu, mem, th, hd = p.cpu_percent(None), p.memory_info().rss / 1e6, p.num_threads(), p.num_handles()
                except Exception: break
                f.write('%.1f %s %.0f %.0f %d %d\n' % (pc() - t_launch, WATCH['step'], cpu, mem, th, hd))
                hot = hot + 1 if cpu > 350 else 0
                if mem > 6000 or hot >= 10:
                    WATCH['stopped'] = 'WATCHDOG: LYNX stopped at step %s: cpu %.0f %%, rss %.0f MB, threads %d, handles %d' % (WATCH['step'], cpu, mem, th, hd)
                    say(WATCH['stopped']); shot('watchdog'); app.kill(); break
    except Exception as e: say('watchdog: %r' % (e,))
threading.Thread(target=watchdog, daemon=True).start()

# (round 192e) a lost runner left no log twice: every 15 s what is known so far (these notes, LYNX's test-mode.log with every
# device start, stop, loss and reopen, the end of ui.log and of lynx-usage.txt) goes to devlog/<job>.txt on the throw-away
# branch screen/192e-devlog, through the GitHub API, so it is there whatever happens to the runner
def uploader():
    import base64, json as js, urllib.request
    token, repo = os.environ.get('GH_TOKEN'), os.environ.get('GITHUB_REPOSITORY', 'Ka1-S/LYNX-SHARE')
    if not token: say('uploader: no token'); return
    branch, path = 'screen/192e-devlog', 'devlog/%s.txt' % os.path.basename(OUT)
    def api(method, url, body=None):
        req = urllib.request.Request('https://api.github.com/repos/%s/%s' % (repo, url), method=method, data=js.dumps(body).encode() if body is not None else None,
                                     headers={'Authorization': 'Bearer ' + token, 'Accept': 'application/vnd.github+json', 'User-Agent': 'devchange-192e'})
        with urllib.request.urlopen(req, timeout=20) as r: return js.loads(r.read() or b'{}')
    try: api('GET', 'git/ref/heads/' + branch)
    except Exception:
        try: api('POST', 'git/refs', {'ref': 'refs/heads/' + branch, 'sha': os.environ['GITHUB_SHA']})
        except Exception as e: say('uploader: branch: %r' % (e,)); return
    sha = None
    def tail(f, n):
        try: return ''.join(open(f, errors='replace').readlines()[-n:])
        except OSError: return '(none)\n'
    while not os.path.exists(STOP):
        text = ('== %s, %.0f s after start\n== notes\n%s\n== test-mode.log\n%s== ui.log (end)\n%s== lynx-usage.txt (end)\n%s' % (
            os.path.basename(OUT), pc() - t_launch, '\n'.join(notes), tail(os.path.join(PROF, 'LYNX', 'test-mode.log'), 200), tail(UILOG, 60),
            tail(os.path.join(OUT, 'lynx-usage.txt'), 30)))
        try:
            if sha is None:
                try: sha = api('GET', 'contents/%s?ref=%s' % (path, branch)).get('sha')
                except Exception: sha = None
            body = {'message': 'devlog %s' % os.path.basename(OUT), 'branch': branch, 'content': base64.b64encode(text.encode()).decode()}
            if sha: body['sha'] = sha
            sha = api('PUT', 'contents/' + path, body)['content']['sha']
        except Exception as e: print('uploader: %r' % (e,), flush=True); sha = None
        time.sleep(15)
threading.Thread(target=uploader, daemon=True).start()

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
    ws = windows(app.pid); main = ws[0][1]; LYNX_WINDOW[0] = main
    say('windows now: %s' % ws)
    shot('started')
    probe = subprocess.Popen([sys.executable, '-I', os.path.join(HERE, 'probe.py'), str(main), os.path.join(OUT, 'probe.txt'), STOP])
    time.sleep(3)
    say('DirectSound scan in this process before Play: %s' % ds_scan())
    ref_tone('ref-before-play'); time.sleep(1)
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

    def change(name, what, fn, after):           # one change: fn() runs it and returns its text
        WATCH['step'] = name
        a = pc(); before = uilog_size()
        out = bounded(name, fn, 60.0)
        b = pc()
        events.append((name, a, b, before))
        say('%-20s %s: %.0f ms: %s' % (name, what, (b - a) * 1000, ' '.join(str(out).split())[-300:]))
        time.sleep(after)
    def run(cmd):
        try: r = subprocess.run(cmd, capture_output=True, text=True, timeout=55)
        except subprocess.TimeoutExpired: return 'TIMEOUT after 55 s (%s)' % lynx_answers()
        return 'exit %d: %s' % (r.returncode, (r.stdout + r.stderr).strip())
    def pnp(name, verb, instance, after):
        change(name, 'pnputil /%s-device %s' % (verb, instance), lambda: run(['pnputil', '/%s-device' % verb, instance]), after)
    other = dev.get('other_card')
    if other:
        pnp('other-off', 'disable', other, 4)
        pnp('other-on', 'enable', other, 4)
    else: say('no second device: the other-device cases are skipped')
    q0 = pc(); time.sleep(4); events.append(('quiet', q0, pc(), None))
    # (run 1: pnputil /disable-device on LYNX's endpoint said "disabled" and LYNX played on: kept as a devnode change)
    pnp('lynx-endpoint-off', 'disable', dev['lynx_endpoint'], 3)
    pnp('lynx-endpoint-on', 'enable', dev['lynx_endpoint'], 5)
    epid = dev['lynx_endpoint'].split('\\')[-1]
    # (round 192e) Windows' default output switched to the other card and back while LYNX plays on its own (chosen) device
    say('Windows default output now: %s' % bounded('default-output', default_output, 20.0))
    SKIP = set(filter(None, os.environ.get('DEVCHANGE_SKIP', '').split(',')))   # (round 192e: 'default', 'readd')
    say('cases left out: %s' % (', '.join(sorted(SKIP)) or 'none'))
    if dev.get('other_output') and 'default' not in SKIP:
        oid = dev['other_output'].split('\\')[-1]
        change('default-to-other', 'SetDefaultEndpoint(%s)' % oid, lambda: set_default(oid), 4)
        say('Windows default output now: %s' % bounded('default-output', default_output, 20.0))
        change('default-back', 'SetDefaultEndpoint(%s)' % epid, lambda: set_default(epid), 4)
        say('Windows default output now: %s' % bounded('default-output', default_output, 20.0))
    else: say('no other output endpoint: the default-switch cases are skipped')
    # the Sound control panel's Disable / Enable of LYNX's endpoint (IPolicyConfig::SetEndpointVisibility): the device lost
    # (when CABLE Input is Windows' default output, as here, this is also the default device unplugged and plugged in again)
    change('lynx-hide', 'SetEndpointVisibility(%s, 0)' % epid, lambda: visibility(epid, 0), 3)
    shot('hidden')
    change('lynx-show', 'SetEndpointVisibility(%s, 1)' % epid, lambda: visibility(epid, 1), 8)
    shot('shown')
    ref_tone('ref-after-show'); time.sleep(2)
    if other:
        pnp('other-off-2', 'disable', other, 4)
        pnp('other-on-2', 'enable', other, 4)
        if other.upper().startswith('ROOT\\MEDIA') and dev.get('devcon') and dev.get('other_inf'):
            # removed and added again (DBT_DEVICEREMOVECOMPLETE / ARRIVAL; the new one gets a new instance id); clicker.ps1
            # answers the publisher prompt again, if it comes
            pnp('other-remove', 'remove', other, 4)
            def add():
                ck = subprocess.Popen(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', dev['clicker'], '60', os.path.join(OUT, 'clicker.log')])
                try: return run([dev['devcon'], 'install', dev['other_inf'], dev['other_hwid']])
                finally: ck.kill()
            change('other-add', 'devcon install %s %s' % (dev['other_inf'], dev['other_hwid']), add, 6)
    # every device lost at once and back: the Windows Audio service restarted (the recorder loses its stream too)
    change('audiosrv-restart', 'Restart-Service Audiosrv -Force', lambda: run(['powershell', '-NoProfile', '-Command', 'Restart-Service Audiosrv -Force; (Get-Service Audiosrv).Status']), 10)
    shot('after-audiosrv')
    ref_tone('ref-after-audiosrv'); time.sleep(2)
    # (round 192e) LYNX's own card removed and added again: the default device unplugged and plugged in (devcon; pnputil's
    # disable of this card needs a reboot). Last: the endpoints are made anew
    if dev.get('devcon') and dev.get('lynx_inf') and 'readd' not in SKIP:
        change('lynx-remove', 'devcon remove %s' % dev['lynx_hwid'], lambda: run([dev['devcon'], 'remove', dev['lynx_hwid']]), 4)
        say('Windows default output now: %s' % bounded('default-output', default_output, 20.0))
        change('lynx-add', 'devcon install %s %s' % (dev['lynx_inf'], dev['lynx_hwid']), lambda: run([dev['devcon'], 'install', dev['lynx_inf'], dev['lynx_hwid']]), 12)
        say('Windows default output now: %s' % bounded('default-output', default_output, 20.0))
        shot('after-readd')
        ref_tone('ref-after-readd'); time.sleep(2)
    else: say('no devcon / inf: the remove-and-add case is skipped')
    say('DirectSound scan in this process at the end: %s' % ds_scan())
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
        if len(p) >= 4 and not l.startswith('#'): probe_lines.append((float(p[0]), float(p[1]), p[2] == '1', int(p[3])))
def stall(a, b):                                   # the longest round trip of a call whose wait overlaps [a, b]: (ms, at s after a)
    best = (0.0, None)
    for t, ms, ok, c in probe_lines:
        if t <= b and t + ms / 1000 >= a and ms > best[0]: best = (ms, t - a)
    return best
PTIMES = [p[0] for p in probe_lines]
def busy(a, b):                                    # the message thread's CPU cycles in [a, b], millions (None: unknown)
    i, j = bisect.bisect_left(PTIMES, a), bisect.bisect_right(PTIMES, b) - 1
    if j <= i or probe_lines[i][3] < 0: return None
    return (probe_lines[j][3] - probe_lines[i][3]) / 1e6
wm = []                                            # (perf_counter, wParam) of the WM_DEVICECHANGE broadcasts probe.py's window got
try:
    for l in open(os.path.join(OUT, 'probe.txt.wmdev')):
        p = l.split()
        if len(p) == 2 and not l.startswith('#'): wm.append((float(p[0]), p[1]))
except OSError: pass
try:
    import winreg
    MHZ = winreg.QueryValueEx(winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'HARDWARE\DESCRIPTION\System\CentralProcessor\0'), '~MHz')[0]
except (OSError, ImportError): MHZ = 0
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
import numpy as np
PIECES = []                                        # (t, LYNX's 440 Hz amplitude or None for a hole in the recording, seconds, ref amplitude)
xa, last_t, n5 = np.frombuffer(x.tobytes(), dtype=np.float32) if len(x) else np.zeros(0, np.float32), None, int(RATE_REC * WIN)
HANN = np.hanning(n5); ks = np.arange(n5) / RATE_REC
P440, PREF = np.exp(-2j * np.pi * HZ * ks) * HANN, np.exp(-2j * np.pi * REF_HZ * ks) * HANN
for t_end, frames, first in blocks:
    t0 = t_end - frames / RATE_REC
    if last_t is not None and t0 - last_t > 0.05: PIECES.append((last_t, None, t0 - last_t, 0.0))   # (the recorder lost the endpoint)
    m = frames // n5
    if m:
        X = xa[first:first + m * n5].reshape(m, n5).astype(np.float64)
        a440, aref = 2 * np.abs(X @ P440) / HANN.sum(), 2 * np.abs(X @ PREF) / HANN.sum()   # (each tone's amplitude, Hann window)
        PIECES.extend((t0 + k * WIN, float(a440[k]), WIN, float(aref[k])) for k in range(m))
    last_t = t_end
PT = [p[0] for p in PIECES]
def windows5(a, b): return PIECES[bisect.bisect_left(PT, a):bisect.bisect_right(PT, b)]
SILENT = 0.02                                      # LYNX's tone: amplitude about 0.27 on CABLE Output; under 0.02 = silent
def gaps(a, b):                                    # (longest silence ms, its start s after a, silent pieces, longest recorder hole ms)
    best, start, run, run0, count, hole = 0.0, None, 0.0, None, 0, 0.0
    for t, r, d, _ in windows5(a, b):
        if r is None: hole = max(hole, d * 1000); run, run0 = 0.0, None; continue
        if r < SILENT:
            count += 1
            if run0 is None: run0 = t
            run += d
            if run > best: best, start = run, run0 - a
        else: run, run0 = 0.0, None
    return best * 1000, start, count, hole
def heard(a, b):                                   # (median ref amplitude, median 440 amplitude) in [a, b]
    w = [p for p in windows5(a, b) if p[1] is not None]
    if not w: return None, None
    return sorted(p[3] for p in w)[len(w) // 2], sorted(p[1] for p in w)[len(w) // 2]
def back(a, b):                                    # after a loss (silence or a recorder hole) after a: when 200 ms of sound come
    lost, run = False, 0.0                         # again (s after a); 'no loss': it never went; None: it never came back
    for t, r, d, _ in windows5(a, b):
        if r is None or r < SILENT: lost, run = True, 0.0; continue
        run += d
        if lost and run >= 0.2: return t + d - 0.2 - a
    return None if lost else 'no loss'
say('')
say('CPU ~%s MHz; busy = message-thread CPU in [+0.3 s, end of the command + 1.5 s] (JUCE rescans 500 ms after WM_DEVICECHANGE), '
    'quiet = the same length of quiet time; wm = WM_DEVICECHANGE broadcasts seen within 3 s (s after the change, wParam)' % MHZ)
say('%-18s %7s %9s %8s %9s %8s %8s %7s  %s' % ('case', 'cmd ms', 'stall ms', 'at s', 'gap ms', 'at s', 'hole ms', 'busy Mc', 'notes'))
evs = {e[0]: e for e in events}
play = evs.get('play')
cases = []
if play: cases.append(('quiet-after-play', play[1] + 2.5, play[1] + 6.5, None))
for name, a, b, _ in events:
    if name == 'play': continue
    if name.startswith('quiet'): cases.append((name, a, b, None)); continue
    cases.append((name, a, b if name.startswith('ref-') else b + 3.0, b))
quiet = [(a, b) for name, a, b, c in cases if c is None and not name.startswith('ref-')]
def quiet_busy(seconds):                           # the quiet periods' message-thread cycles for that many seconds (median)
    v = []
    for a, b in quiet:
        t = a
        while t + seconds <= b:
            x_ = busy(t, t + seconds)
            if x_ is not None: v.append(x_)
            t += seconds / 2
    return sorted(v)[len(v) // 2] if v else None
RESTORE = {'other-on', 'lynx-endpoint-on', 'lynx-show', 'other-on-2', 'other-add', 'audiosrv-restart', 'default-to-other', 'default-back', 'lynx-add'}
PAIRS = {'lynx-remove': 'lynx-add', 'default-to-other': 'default-back', 'other-off': 'other-on', 'lynx-endpoint-off': 'lynx-endpoint-on', 'lynx-hide': 'lynx-show', 'other-off-2': 'other-on-2', 'other-remove': 'other-add'}
for name, a, b, cmd_end in cases:
    if name.startswith('ref-'):
        ra, la = heard(a + 0.1, cmd_end - 0.1)
        say('%-18s reference %d Hz from this process: amplitude %s on CABLE Output (0.05 sent); LYNX\'s 440 Hz meanwhile %s' % (
            name, REF_HZ, '%.3f' % ra if ra is not None else '-', '%.3f' % la if la is not None else '-'))
        rows.append(dict(case=name, ref_amplitude=ra, lynx_amplitude=la)); continue
    ms, at = stall(a, b)
    g, gat, cnt, hole = gaps(a, b)
    notes_ = []
    bz = busy(a + 0.3, (cmd_end or b) + 1.5) if cmd_end else busy(a, b)
    if cmd_end:
        qb = quiet_busy((cmd_end + 1.5) - (a + 0.3))
        if qb is not None and bz is not None: notes_.append('quiet %.1f Mc' % qb)
        seen = ['%+.2f %s' % (t - a, w) for t, w in wm if a - 0.05 <= t <= b]
        notes_.append('wm: ' + (', '.join(seen[:8]) + (' ...(%d)' % len(seen) if len(seen) > 8 else '') if seen else 'none'))
    if name in RESTORE and cmd_end:
        nx = [e[1] for e in events if e[1] > a and e[0] != 'play']; bk = back(a, min([cmd_end + 12] + nx)); notes_.append('sound: no loss' if bk == 'no loss' else 'sound back %s s after it began' % ('%.2f' % bk if bk is not None else 'NEVER (before the next change, at most 12 s)'))
    if name in PAIRS and cmd_end and PAIRS[name] in evs:
        on = evs[PAIRS[name]]; nx = [e[1] for e in events if e[1] > on[1]]; g2 = gaps(a, min([on[2] + 12] + nx))[0]; notes_.append('%s..%s (+12 s at most): longest silence %.0f ms' % (name, PAIRS[name], g2))
    say('%-18s %7s %9.1f %8s %9.0f %8s %8.0f %7s  %s' % (name, '%.0f' % ((cmd_end - a) * 1000) if cmd_end else '-', ms, '%.2f' % at if at is not None else '-',
                                                     g, '%.2f' % gat if gat is not None else '-', hole, '%.1f' % bz if bz is not None else '-', '; '.join(notes_)))
    rows.append(dict(case=name, stall_ms=ms, stall_at=at, gap_ms=g, gap_at=gat, recorder_hole_ms=hole, busy_mcycles=bz, note='; '.join(notes_)))
if probe_lines:
    say('probe: %d calls, longest round trip overall %.1f ms, failed calls %d; WM_DEVICECHANGE broadcasts seen: %d' % (
        len(probe_lines), max(p[1] for p in probe_lines), sum(1 for p in probe_lines if not p[2]), len(wm)))
    big = [(t, ms) for t, ms, ok, c in probe_lines if ms > 30]
    for t, ms in big[:60]:
        near = min(events, key=lambda e: abs(t - e[1])) if events else None
        say('  stall %.1f ms at %.3f (%s %+.2f s)' % (ms, t, near[0] if near else '?', t - near[1] if near else 0))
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
# --- round 192e: the verdicts (red on 0.1.35.1, green on the repair): LYNX's own 440 Hz after each loss as loud as before it,
# and the audio thread at its pace after the audio service restarted
verdicts = []
def verdict(ok, what, detail):
    line = '%s %s (%s)' % ('ok  ' if ok else 'FAIL', what, detail); verdicts.append(line); say(line)
def lynx440(a, b):
    w = sorted(p[1] for p in windows5(a, b) if p[1] is not None)
    return w[len(w) // 2] if w else None
base = lynx440(play[1] + 2.5, play[1] + 6.5) if play else None
def as_before(name, what, wait_s=4.0, span_s=4.0):
    e = evs.get(name)
    if e is None: verdict(False, what, 'the change %s did not run' % name); return
    nx = [x[1] for x in events if x[1] > e[2] and not x[0].startswith('ref-')]
    a = e[2] + wait_s; b = min([a + span_s] + nx)
    now = lynx440(a, b)
    ok = base is not None and now is not None and 0.89 * base <= now <= 1.12 * base
    verdict(ok, what, "LYNX's 440 Hz %s s after it: %s, before the changes %s" % (
        '%.0f-%.0f' % (a - e[2], b - e[2]), '%.4f' % now if now is not None else '-', '%.4f' % base if base is not None else '-'))
if 'default' not in SKIP: as_before('default-back', "Windows' default output switched away and back: LYNX plays on as loud as before")
as_before('lynx-show', "LYNX's device hidden for 3 s and shown again (unplugged and plugged in): as loud as before")
as_before('audiosrv-restart', 'the Windows Audio service restarted: LYNX as loud as before', wait_s=6.0)
if 'readd' not in SKIP: as_before('lynx-add', "LYNX's device removed and added again (unplugged and plugged in): as loud as before", wait_s=8.0)
try:
    import re
    lines = open(os.path.join(OUT, 'ui-marked.log') if os.path.exists(os.path.join(OUT, 'ui-marked.log')) else UILOG, errors='replace').read().split('\n')
except OSError: lines = []
before_cb, after_cb, seen = [], [], False
for l in lines:
    if 'audiosrv-restart begins here' in l: seen = True
    m = re.search(r'audio: callbacks (\d+)', l)
    if m: (after_cb if seen else before_cb).append(int(m.group(1)))
normal = sorted(before_cb)[len(before_cb) // 2] if before_cb else None
most = max(after_cb) if after_cb else None
verdict(normal is not None and most is not None and most <= 3 * max(normal, 1), 'the Windows Audio service restarted: the audio thread keeps its pace',
        'callbacks a second: %s at most after it, %s before it (median)' % (most, normal))
json.dump(rows, open(os.path.join(OUT, 'results.json'), 'w'), indent=1)

open(os.path.join(OUT, 'notes.txt'), 'w').write('\n'.join(notes) + '\n')
summary = os.environ.get('GITHUB_STEP_SUMMARY')
if summary:
    with open(summary, 'a') as s: s.write('### Device change: %s\n```\n%s\n```\n' % (os.path.basename(OUT), '\n'.join(notes[-45:])))
if failed: say('FAILED: %s' % failed); sys.exit(1)
