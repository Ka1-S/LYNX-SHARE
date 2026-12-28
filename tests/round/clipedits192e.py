#!/usr/bin/env python3
"""Round 192e (issue #493, PR #585): an audio clip edited while it sounds, in the real program: real mouse and key events on a
screen of its own, a sound card that isn't there, and what LYNX plays read from the file it was written to.
  clipedits192e.py <LYNX> <out folder> <name> [render ahead 1|0] [case...]
The clip's file is a rising tone (its pitch tells which place of the file is heard) with a second of silence after every three.
Each case: Play, the edit, 2.4 s, Ctrl+Z, 2.4 s. Exit code 1: a case isn't as it should be."""
import array, bisect, ctypes as C, json, math, os, shutil, subprocess, sys, time, wave

HERE = os.path.dirname(os.path.abspath(__file__))
APP, OUT, NAME = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
AHEAD = sys.argv[4] if len(sys.argv) > 4 else '1'
ONLY = sys.argv[5:]
# which project: '' = as LYNX saves it now; 'old' = the same one saved by LYNX 0.1.31; 'no-ids' = as before clips had ids (0.1.20);
# 'same-ids' = a silent clip that starts earlier has the sounding one's id; 'pieces' = a file that Split at silence cuts into 40
# pieces, the song position in the 30th; 'fade-out' = the clip 14.5 s long with a fade-out over its last half second; 'stacked' =
# the clip twice on one spot (twice as loud), Split at silence takes both (round 192e)
KIND = os.environ.get('CLIPEDITS_SONG', '')
W = os.path.join(OUT, 'work-' + NAME)
RATE, TONE, GAP = 44100, 3.0, 1.0
FIRST, SLOPE = 200.0, 20.0                      # Hz at the file's start, Hz a second
CLIPLEN, FADE = (14.5, 0.5) if KIND == 'fade-out' else (50.0, 0.0)
WAIT = {'pieces': 14.0, 'fade-out': 8.0}.get(KIND, 9.0)  # seconds from Play to the edit
def sound(t):                                    # the file's level at t: 1 in a tone, 0 in silence (with 10 ms / 5 ms edges)
    if KIND == 'pieces':                         # 29 short tones every 0.3 s, one from 9 to 24 s, 10 short ones from 25 s
        for at, n, long in ((0.0, 29, 0.02), (9.0, 1, 15.0), (25.0, 10, 0.02)):
            k = t - at
            if 0 <= k < n * 0.3 - 0.28 + long - 0.02 and k % 0.3 < long if n > 1 else 0 <= k < long:
                k = k % 0.3 if n > 1 else k; e = .005 if long < 1 else .01
                return min(1.0, k / e, (long - k) / e)
        return 0.0
    k = t % (TONE + GAP)
    return min(1.0, k / .01, (TONE - k) / .01) if k < TONE else 0.0
def gate(p):                                     # what is heard at the file's place p: 1 a tone, 0 silence, None either (an edge)
    if p > CLIPLEN + .1: return 0
    if p > CLIPLEN - FADE - .1: return None
    if KIND == 'pieces':
        if 9.1 < p < 23.9: return 1
        if 24.1 < p < 24.9 or 28.1 < p: return 0
        return None
    k = p % (TONE + GAP)
    return 1 if .1 < k < TONE - .1 else 0 if TONE + .1 < k < TONE + GAP - .1 else None
shutil.rmtree(W, ignore_errors=True)
for d in ('profile/LYNX', 'home'): os.makedirs(os.path.join(W, d))
os.makedirs(OUT, exist_ok=True)

# --- the sound, the project, the card, the profile
def sweep(path, seconds):
    a, ph = array.array('h'), 0.0
    for i in range(RATE * seconds):
        t = i / RATE; ph += 2 * math.pi * (FIRST + SLOPE * t) / RATE; g = sound(t)
        v = int(9000 * g * math.sin(ph)); a.append(v); a.append(v)
    w = wave.open(path, 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(a.tobytes()); w.close()
sweep(os.path.join(W, 'sweep.wav'), 52)
CLIP = '0000010000000002'
song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "beatsLaw190gx": True, "warpLaw190ik": True, "clipNotes190lq": True, "bpm": 120.0,
        "beatsPerBar": 4, "mixerLevelPdc190hq": True, "currentPattern": 0,
        "channels": [{"name": "Sweep", "instrument": "audioClip", "volume": 0.78, "pan": 0.0, "muted": False, "sample": os.path.join(W, 'sweep.wav'), "engineRev": 32, "mixer": 1,
                      "samplerSettings": {"pitch": 0.0, "attack": 0.0, "decay": 0.0, "sustain": 1.0, "release": 0.0, "stretchBeats": 0.0, "keepPitch": False, "region": [0.0, 1.0],
                                          "reverse": False, "cut": False, "filter": [20000.0, 0.0, 0], "declickMode": 1}, "uid": "0000010000000001"}],
        "patterns": [{"name": "Pattern 1", "colour": "d9534f", "notes": []}], "automations": [], "sfModBase190he": True,
        # the clip from bar 2, 25 bars long; an empty pattern on track 6 keeps the song long when the clip goes
        "playlist": [[0, 5, 0, 192000, 0, 0, -1], [0, 0, 3840, 96000, 0, 1, 0, 0, 0, 1.0, False, 0.0, 0.0, 0.0, False, 1.0, CLIP]],
        "clipFadesPerClip": True, "playlistTracks": [[0, "One", False], [1, "Muted", True], [2, "Three", False], [3, "Four", False]], "playlistRowHeight": 48,
        "arrangements": [{"name": "Arrangement 1"}], "currentArrangement": 0, "mode": "song",
        "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}, {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}]}
if KIND == 'fade-out':
    song['playlist'][1][3], song['playlist'][1][8] = int(CLIPLEN * 1920), int(FADE * 1920)   # (ticks: 960 a beat, 2 beats a second)
if KIND == 'stacked':
    twin = list(song['playlist'][1]); twin[-1] = '0000010000000004'; song['playlist'].insert(2, twin)
if KIND == 'old':
    song = json.load(open(os.path.join(HERE, 'clipedits192e_031.lynx'))); assert song['savedBy'].startswith('0.1.31')
    song['channels'][0]['sample'] = os.path.join(W, 'sweep.wav')
if KIND == 'no-ids':
    song['savedBy'] = '0.1.20'; del song['channels'][0]['uid']; song['playlist'][1].pop()
if KIND == 'same-ids':
    song['channels'].append(dict(song['channels'][0], name='Silent', volume=0.0, uid='0000010000000003'))
    silent = list(song['playlist'][1]); silent[1], silent[2], silent[6] = 2, 0, 1   # its track, start and channel
    song['playlist'].insert(1, silent)
json.dump(song, open(os.path.join(W, 'edits.lynx'), 'w'))
subprocess.run(['gcc', '-shared', '-fPIC', '-O1', '-w', os.path.join(HERE, 'clipedits192e_card.c'), '-o', os.path.join(W, 'card.so'), '-ldl'], check=True)
open(os.path.join(W, 'asound.conf'), 'w').write('pcm.fakecard { type null\n hint { show on description "fakecard" } }\npcm.!default { type null\n hint { show on description "default" } }\n')
profile = {'audio-device.xml': '<?xml version="1.0" encoding="UTF-8"?>\n\n<DEVICESETUP deviceType="ALSA" audioOutputDeviceName="fakecard" audioInputDeviceName="fakecard" audioDeviceRate="44100.0" '
           'audioDeviceInChans="0" audioDeviceOutChans="11"/>\n', 'language.txt': 'en', 'setup-done.txt': '2026-12-26T20:03:35.337-03:00', 'support-note.txt': 'launches=2\nnext=999\nshow=0\n',
           'ui-options.txt': 'renderAhead=%s\n' % AHEAD, 'ui-scale-hint.txt': '1', 'whats-new-shown.txt': '9.9.9', 'defaults-seen.txt': '9.9.9', 'windows-tip.txt': '3', 'scan-retry.txt': '3', 'plugin-database.txt': ''}
for f, t in profile.items(): open(os.path.join(W, 'profile/LYNX', f), 'w').write(t)

# --- the screen, the program
display, helpers = os.environ.get('CLIPEDITS_DISPLAY'), []
if not display:
    display = ':98'; helpers.append(subprocess.Popen(['Xvfb', display, '-screen', '0', '1920x1080x24', '-nolisten', 'tcp'], stderr=subprocess.DEVNULL)); time.sleep(2)
env = {k: v for k, v in os.environ.items() if k not in ('PULSE_SERVER', 'WAYLAND_DISPLAY', 'DBUS_SESSION_BUS_ADDRESS')}
raw = os.path.join(W, 'out.raw')
env.update(DISPLAY=display, HOME=os.path.join(W, 'home'), XDG_RUNTIME_DIR=os.path.join(W, 'home'), LYNX_PROFILE_DIR=os.path.join(W, 'profile'), ALSA_CONFIG_PATH=os.path.join(W, 'asound.conf'),
           LD_PRELOAD=os.path.join(W, 'card.so'), LYNX_CARD_OUT=raw, LYNX_OFFLINE='1', LYNX_NO_FL='1')
if os.environ.get('CLIPEDITS_LIBS'): env['LD_LIBRARY_PATH'] = os.environ['CLIPEDITS_LIBS']
app = subprocess.Popen([APP, os.path.join(W, 'edits.lynx')], env=env, stdout=open(os.path.join(OUT, NAME + '-app.log'), 'w'), stderr=subprocess.STDOUT)

X, T = C.CDLL('libX11.so.6'), C.CDLL('libXtst.so.6')
X.XOpenDisplay.restype = C.c_void_p; X.XStringToKeysym.restype = C.c_ulong; X.XKeysymToKeycode.argtypes = [C.c_void_p, C.c_ulong]; X.XKeysymToKeycode.restype = C.c_ubyte
X.XSync.argtypes = [C.c_void_p, C.c_int]
T.XTestFakeKeyEvent.argtypes = T.XTestFakeButtonEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]; T.XTestFakeMotionEvent.argtypes = [C.c_void_p, C.c_int, C.c_int, C.c_int, C.c_ulong]
d = X.XOpenDisplay(display.encode())
X.XGetInputFocus.argtypes = [C.c_void_p, C.c_void_p, C.c_void_p]; X.XSetInputFocus.argtypes = [C.c_void_p, C.c_ulong, C.c_int, C.c_ulong]
def focused(): w, r = C.c_ulong(), C.c_int(); X.XGetInputFocus(d, C.byref(w), C.byref(r)); return w.value
def focus():                                     # (no window manager here: a closed dialog leaves the keyboard with nobody)
    if focused() != main: print('info: the keyboard was at window %x, given back to %x' % (focused(), main), flush=True); X.XSetInputFocus(d, main, 1, 0); X.XSync(d, 0); time.sleep(.05)
mono = lambda: time.clock_gettime(time.CLOCK_MONOTONIC)
def to(x, y): T.XTestFakeMotionEvent(d, -1, int(x), int(y), 0); X.XSync(d, 0)
def button(b, down): T.XTestFakeButtonEvent(d, b, down, 0); X.XSync(d, 0)
def press(x, y, b=1): to(x, y); time.sleep(.12); button(b, 1); time.sleep(.07); button(b, 0)
def key(names):
    c = [X.XKeysymToKeycode(d, X.XStringToKeysym(n.encode())) for n in names.split('+')]
    for k in c: T.XTestFakeKeyEvent(d, k, 1, 0)
    X.XSync(d, 0); time.sleep(.05)
    for k in reversed(c): T.XTestFakeKeyEvent(d, k, 0, 0)
    X.XSync(d, 0)
def hold(name, down): T.XTestFakeKeyEvent(d, X.XKeysymToKeycode(d, X.XStringToKeysym(name.encode())), down, 0); X.XSync(d, 0)
# (the windows on the screen by name: a dialog or menu left open spoils every later case, round 192e; no window manager here, so
# every top-level window is a child of the root)
class XWA(C.Structure):
    _fields_ = [('x', C.c_int), ('y', C.c_int), ('width', C.c_int), ('height', C.c_int), ('border_width', C.c_int), ('depth', C.c_int),
                ('visual', C.c_void_p), ('root', C.c_ulong), ('cls', C.c_int), ('bit_gravity', C.c_int), ('win_gravity', C.c_int),
                ('backing_store', C.c_int), ('backing_planes', C.c_ulong), ('backing_pixel', C.c_ulong), ('save_under', C.c_int),
                ('colormap', C.c_ulong), ('map_installed', C.c_int), ('map_state', C.c_int), ('all_event_masks', C.c_long),
                ('your_event_mask', C.c_long), ('do_not_propagate_mask', C.c_long), ('override_redirect', C.c_int), ('screen', C.c_void_p)]
X.XDefaultRootWindow.argtypes = [C.c_void_p]; X.XDefaultRootWindow.restype = C.c_ulong
X.XQueryTree.argtypes = [C.c_void_p, C.c_ulong, C.POINTER(C.c_ulong), C.POINTER(C.c_ulong), C.POINTER(C.POINTER(C.c_ulong)), C.POINTER(C.c_uint)]
X.XGetWindowAttributes.argtypes = [C.c_void_p, C.c_ulong, C.POINTER(XWA)]
X.XFetchName.argtypes = [C.c_void_p, C.c_ulong, C.POINTER(C.c_char_p)]
X.XFree.argtypes = [C.c_void_p]
def shown():                                     # the names of the windows shown now ('' for one without a name)
    r, p, ch, n, names = C.c_ulong(), C.c_ulong(), C.POINTER(C.c_ulong)(), C.c_uint(), []
    X.XSync(d, 0); X.XQueryTree(d, X.XDefaultRootWindow(d), C.byref(r), C.byref(p), C.byref(ch), C.byref(n))
    for k in range(n.value):
        a, nm = XWA(), C.c_char_p()
        if X.XGetWindowAttributes(d, ch[k], C.byref(a)) and a.map_state == 2:
            X.XFetchName(d, ch[k], C.byref(nm)); names.append((nm.value or b'').decode('utf-8', 'replace'))
    if n.value: X.XFree(ch)
    return sorted(names)
def extra(before):                               # the windows shown now that weren't before
    now = shown()
    for w in before:
        if w in now: now.remove(w)
    return now
PROJECT = os.path.join(W, 'edits.lynx')
def saved_clips():                               # Ctrl+S, then the saved project's Playlist length; None: it wasn't saved
    t0 = os.path.getmtime(PROJECT); focus(); key('Control_L+s')
    for _ in range(30):
        time.sleep(.1)
        if os.path.getmtime(PROJECT) != t0: time.sleep(.3); return len(json.load(open(PROJECT))['playlist'])
    return None
invalid = None                                   # why the running case can't be read (a step that didn't happen)
shooting = []
def shot(what): # (in the background, so a slow picture never moves the check's timing; ffmpeg, else ImageMagick's import)
    path = os.path.join(OUT, '%s-%s.png' % (NAME, what))
    if shutil.which('ffmpeg'): cmd = ['ffmpeg', '-y', '-loglevel', 'error', '-f', 'x11grab', '-video_size', '1920x1080', '-i', display, '-frames:v', '1', path]
    elif shutil.which('import'): cmd = ['import', '-display', display, '-window', 'root', path]
    else: print('info: no picture of %s' % what, flush=True); return
    shooting.append(subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
def drag(x, y, way, held=.15):
    to(x, y); time.sleep(.12); button(1, 1); time.sleep(.12)
    for p in way: to(*p); time.sleep(.012)
    time.sleep(held); button(1, 0)

# --- where things are on this screen (a 1920 x 1080 one, LYNX's own first layout)
PLAY, STOP, SLICE, DRAW = (703, 103), (751, 103), (988, 155), (842, 155)
BAR = lambda b: 636 + 16 * (b - 1)
Y = 240                                          # the clip, on track One; the tracks are 48 px high
OTHER = 336 if KIND == 'same-ids' else 480       # the silent clip on track 3, or the pattern clip on track 6
def slice_():
    press(*SLICE); time.sleep(.15); x = BAR(8); drag(x, 215, [(x, 215 + 3 * i) for i in range(1, 16)]); press(*DRAW)
def menu(at, b, entry): press(*at, b); time.sleep(.6); press(*entry)
def pitch(): X.XSync(d, 0); hold('Control_L', 1); press(900, Y); hold('Control_L', 0); time.sleep(.3); key('8')   # (selected, then a semitone up)
first = None                                     # the saved project's clips before Split at silence (counted before Play)
def silence():
    global invalid
    if KIND == 'stacked': # (both selected: the clip clicked with Ctrl, then Ctrl+A; the menu's Split at silence takes the selection)
        X.XSync(d, 0); hold('Control_L', 1); press(900, Y); hold('Control_L', 0); time.sleep(.3); key('Control_L+a'); time.sleep(.3)
    # (its window's OK clicked: Return went to the threshold box or nowhere, and the window stayed open over every later case)
    menu((659, 219), 1, (1124, 383)); time.sleep(.8)
    if not any('Split at silence' in w for w in shown()): invalid = 'the Split at silence window did not open'; return
    press(1123, 714); time.sleep(.6)
    if any('Split at silence' in w for w in shown()): invalid = 'the Split at silence window did not close'; return
    then = saved_clips()
    if first is None or then is None: invalid = 'Ctrl+S did not save the project, the clips were not counted'
    elif then <= first: invalid = 'the clips did not become more (%d, then %d)' % (first, then)
CASES = [  # name, the edit, what is heard after it: None = nothing, else how much later in the file (s), against before
    ('delete', lambda: press(900, Y, 3), None),
    ('delete-track', lambda: menu((545, 222), 3, (795, 472)), None),
    ('slice', slice_, 0.0),
    ('shorten', lambda: drag(1049, Y, [(1049 - 10 * i, Y) for i in range(1, 37)] + [(BAR(4), Y)]), None),
    ('split-at-silence', silence, 0.0),
    ('drag-onto-muted-track', lambda: drag(900, Y, [(900, Y + 6 * i) for i in range(1, 9)]), None),
    ('mute-track', lambda: press(617, 248), None),
    ('drag-past-the-play-head', lambda: drag(900, Y, [(900 + 5 * i, Y) for i in range(1, 33)]), None),
    ('drag-sideways', lambda: drag(900, Y, [(900 + 2 * i, Y) for i in range(1, 17)]), -4.0),
    ('drag-to-another-track', lambda: drag(900, Y, [(900, Y + 6 * i) for i in range(1, 17)]), 0.0),
    # another clip that starts earlier goes away, or starts later than the sounding one: that one's number in the list changes
    ('delete-another-clip', lambda: press(900, OTHER, 3), 0.0),
    ('drag-another-clip', lambda: drag(900, OTHER, [(900 + 2 * i, OTHER) for i in range(1, 25)]), 0.0),
    # the first pitched clip of a channel: the channel gets a new instrument while the clip sounds, and again when it is undone
    ('pitch-clip', pitch, 0.0),
    ('100-quick-edits', lambda: drag(900, Y, [(900, Y + (96 if i % 2 else 0)) for i in range(100)] + [(900, Y)]), 0.0),
]
RATIO = {'pitch-clip': 2 ** (1 / 12)}            # how much higher it sounds after the edit
REDO = ('split-at-silence', 'pitch-clip')         # also Ctrl+Y after the Ctrl+Z
marks, bad, lines = [], 0, []
try:
    deadline = time.time() + 120
    while time.time() < deadline and not (os.path.exists(raw) and os.path.getsize(raw) > 8 * RATE): time.sleep(.5)
    time.sleep(8); press(1220, 195); time.sleep(1); shot('start'); main = focused()   # (the Channel rack away)
    for name, edit, want in CASES:
        if ONLY and name not in ONLY: continue
        if app.poll() is not None: break
        press(*STOP); time.sleep(.4); press(*STOP); time.sleep(.6)
        if edit is silence: first = saved_clips()   # (before Play: the count's save doesn't move the Undo later in the song)
        press(*PLAY); time.sleep(WAIT)
        invalid, windows = None, shown()
        a = mono(); edit(); b = mono(); time.sleep(1.2); shot(name); time.sleep(max(0.0, 2.4 - (mono() - b)))
        left = extra(windows)
        if invalid is None and left: invalid = 'left open after the edit: %s' % ', '.join(repr(w) for w in left)
        if invalid is not None: lines.append('INVALID %s: %s; no case after it was run' % (name, invalid)); bad += 1; shot(name + '-invalid'); break
        c = mono()
        focus(); key('Control_L+z')
        e = mono(); time.sleep(2.4 if not FADE else 5.5); f = mono(); shot(name + '-undone')   # (the fade-out: past the clip's end)
        g = h = None
        if name in REDO and not FADE: # (and Ctrl+Y: the edit again, while the clip sounds)
            focus(); key('Control_L+y'); g = mono(); time.sleep(2.4); h = mono(); shot(name + '-redone')
        left = extra(windows)
        if left: lines.append('INVALID %s: left open after Ctrl+Z / Ctrl+Y: %s; no case after it was run' % (name, ', '.join(repr(w) for w in left))); bad += 1; break
        marks.append((name, want, a, b, c, e, f, g, h))
        press(*STOP); time.sleep(.3)
        if g is not None: focus(); key('Control_L+z'); time.sleep(.3)   # (back to the project as it was, for the next case)
    alive = app.poll() is None
finally:
    for p in shooting:
        try: p.wait(30)
        except subprocess.TimeoutExpired: p.kill()
    app.terminate()
    try: app.wait(20)
    except subprocess.TimeoutExpired: app.kill()
    for h in helpers: h.terminate()

# --- what was heard
v = array.array('f'); v.frombytes(open(raw, 'rb').read()[:os.path.getsize(raw) // 8 * 8]); x = v[0::2]
clock = [tuple(map(float, l.split())) for l in open(raw + '.clock') if len(l.split()) == 2]; ct = [k[0] for k in clock]
def index(t):
    i = min(max(1, bisect.bisect(ct, t)), len(ct) - 1); (t0, f0), (t1, f1) = clock[i - 1], clock[i]
    return int(f0 + (f1 - f0) * (t - t0) / max(1e-9, t1 - t0))
def rms(i, n): z = x[max(0, i):i + n]; return math.sqrt(sum(s * s for s in z) / max(1, len(z)))
def place(i, n, ratio=1.0):                      # the file's place heard in the middle of x[i:i+n]
    z, up = x[i:i + n], []
    for k in range(1, len(z)):
        if z[k - 1] < 0 <= z[k]: up.append(k - 1 + z[k - 1] / (z[k - 1] - z[k]))
    return None if len(up) < 5 else ((len(up) - 1) * RATE / (up[-1] - up[0]) / ratio - FIRST) / SLOPE
N = int(.1 * RATE)
def listen(fr, until, off, want, one, ratio=1.0):
    """every tenth of a second: silent where it should be, else at its place and at one voice's level"""
    wrong, n, t = [], 0, fr
    while t + .1 < until:
        i = index(t); level = rms(i, N) / one
        if want is None:
            n += 1
            if level > .01: p = place(i, N); wrong.append('%+.1f s: heard%s' % (t - fr, '' if p is None else ' at %.2f s' % p))
        else:
            p = i / RATE + .05 + off + want; k = gate(p)
            if k == 1:
                n += 1; q = place(i, N, ratio)
                if not .93 < level < 1.07 or q is None or abs(q - p) > .12: wrong.append('%+.1f s: %.2fx at %s, not at %.2f s' % (t - fr, level, 'no place' if q is None else '%.2f s' % q, p))
            elif k == 0:
                n += 1
                if level > .01: wrong.append('%+.1f s: %.2fx in the silent part' % (t - fr, level))
        t += .1
    return wrong, n
for name, want, a, b, c, e, f, g, h in marks:
    end = h if h is not None else f
    # before the edit: a tenth of a second inside a tone, for the level and the place
    off = one = None
    for back in range(1, 25):
        i = index(a - .1 * back)
        if rms(i, N) < 1e-3 or rms(i - N, N) < 1e-3 or rms(i + N, N) < 1e-3: continue
        p = place(i, N)
        if p is not None: off, one = p - i / RATE - .05, rms(i, N); break
    if off is None: lines.append('FAIL %s: nothing was heard before the edit' % name); bad += 1; continue
    z = range(index(a), index(end), 441); loud = max(rms(i, 441) for i in z) / one
    amp, top = one * math.sqrt(2), 2 * math.pi * (FIRST + SLOPE * 52) / RATE
    s = x[index(a):index(end)]; jump = max(abs(s[k] - 2 * s[k - 1] + s[k - 2]) for k in range(2, len(s))) / (amp * top * top)
    if name == 'split-at-silence': # (the Ctrl+Z must come while a middle piece sounds: else no voice is handed on and it proves nothing)
        p = index(c) / RATE + off
        middle = gate(p) == 1 and (KIND == 'pieces' or 0 < int(p // (TONE + GAP)) < int((CLIPLEN - .001) // (TONE + GAP)))
        if not middle:
            lines.append('INVALID %s: the Ctrl+Z came at %.2f s of the file, not inside a middle piece' % (name, p)); bad += 1; continue
        lines.append('info %s: the Ctrl+Z came at %.2f s of the file, inside a middle piece' % (name, p))
    heard = [('', listen(b + .3, c, off, want, one, RATIO.get(name, 1.0))), (', undone', listen(e + .4, f, off, 0.0, one))]
    if g is not None: heard.append((', redone', listen(g + .4, h, off, want, one, RATIO.get(name, 1.0))))
    for what, (w, n) in heard:
        ok = not w and n >= 5; bad += not ok
        lines.append('%s %s%s: %s' % ('ok  ' if ok else 'FAIL', name, what, ('%d moments right' % n) if ok else '%d of %d moments wrong; %s' % (len(w), n, '; '.join(w[:2]))))
    if FADE: # (the clip's fade-out after the Undo: as loud as before 0.7 s ahead of its end, below 3/4 in its middle)
        at = lambda q: int((q - off) * RATE)
        early, late = rms(at(CLIPLEN - .8), N) / one, rms(at(CLIPLEN - .3), N) / one
        ok = early > .9 and late < .75; bad += not ok
        lines.append('%s %s, undone: its fade-out, %.2fx 0.75 s before its end, %.2fx 0.25 s before it' % ('ok  ' if ok else 'FAIL', name, early, late))
    ok = loud < 1.105; bad += not ok
    lines.append('%s %s: the loudest 10 ms %.2fx one voice' % ('ok  ' if ok else 'FAIL', name, loud))
    # (a jump by a tenth of the tone's height would be 3; a voice that ends or starts with its short fade stays under 2)
    ok = jump < 3; bad += not ok
    lines.append('%s %s: no click, the sharpest bend is %.1f (the tone itself at most 1)' % ('ok  ' if ok else 'FAIL', name, jump))
if not alive: lines.append('FAIL LYNX ended by itself'); bad += 1
if len(marks) < (len(ONLY) or len(CASES)): lines.append('FAIL only %d cases ran' % len(marks)); bad += 1
text = '\n'.join(['== %s, render ahead %s%s' % (NAME, 'on' if AHEAD == '1' else 'off', ', project: ' + KIND if KIND else '')] + lines + ['result=' + ('OK' if not bad else 'RED %d' % bad)])
open(os.path.join(OUT, NAME + '.txt'), 'w').write(text + '\n'); print(text)
# (each case's moments as frames of the recording: before the edit, after it, its end, the undo, its end; for a closer look)
json.dump([[m[0]] + [None if t is None else index(t) for t in m[2:]] for m in marks], open(os.path.join(OUT, NAME + '-marks.json'), 'w'))
for f in ('out.raw', 'sweep.wav'):
    if not os.environ.get('CLIPEDITS_KEEP'): os.remove(os.path.join(W, f))   # (CLIPEDITS_KEEP=1: the recording stays, for a closer look)
sys.exit(1 if bad else 0)
