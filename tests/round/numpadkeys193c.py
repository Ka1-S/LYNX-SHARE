#!/usr/bin/env python3
"""numpadkeys193c.py <LYNX> <out folder> <who> [<layout>]: what the numeric keypad's keys do in LYNX, by real keys.

Round 193c (JUCE fix 743), the same rows on Linux (xdotool through the X server; <layout> "us" or "de", set with setxkbmap)
and on Windows (SendInput with scan codes, as a keyboard sends them). Num Lock is on, as for a user typing digits.
With the typing keyboard to piano on (LYNX's default) and then off (its toolbar button, as a user switches it), in the Playlist:
    Numpad +  the next pattern            Numpad -  the previous pattern
    Numpad 1..9  pattern 1..9 (FL's "Select pattern")
    Numpad 0, *, /  the pattern stays
and no key plays a note (FL's typing keyboard has no key on the numeric keypad). Then text: Numpad "+12-3*4/5" typed into
"Rename and color the pattern" (F2) gives that name, Numpad "+12" typed into the tempo's "Type value" box (a double-click
on the tempo) gives 12 BPM.
Read only through LYNX's control API (ctl193c.py): the current pattern, its name and the tempo from a save of the
project to a copy; where a control is (ui.find). A note is seen in the hint bar ("Note on: ..." / "Note off: ..."): its
picture after the key is compared with the one a typing-keyboard key (Q) gave.
Lines: "<who> <state> <key>: ... -> ok|RED". Exit: 0 every row ok, 1 a row red, 2 could not tell."""
import json
import os
import struct
import subprocess
import sys
import tempfile
import time
import zlib

app, out, who = sys.argv[1], sys.argv[2], sys.argv[3]
layout = sys.argv[4] if len(sys.argv) > 4 else "us"
# "oldkey": a profile from 0.1.35.1 on Linux, where recording Numpad + in the Shortcut manager saved "+" (JUCE gave the
# keypad as the main keyboard's characters): the metronome on it. Numpad + must still switch the metronome
mode = sys.argv[5] if len(sys.argv) > 5 else "keys"
here = os.path.dirname(os.path.abspath(__file__))
windows = os.name == "nt"
os.makedirs(out, exist_ok=True)
table = open(os.path.join(out, "table.txt"), "a", encoding="utf-8")


def say(line):
    print(line, flush=True)
    table.write(line + "\n")
    table.flush()


# --- input and pictures, per system -------------------------------------------------------------------------------
if windows:
    import ctypes
    from ctypes import wintypes

    user32, gdi32 = ctypes.WinDLL("user32", use_last_error=True), ctypes.WinDLL("gdi32")

    class KEYBDINPUT(ctypes.Structure):
        _fields_ = [("wVk", wintypes.WORD), ("wScan", wintypes.WORD), ("dwFlags", wintypes.DWORD), ("time", wintypes.DWORD),
                    ("dwExtraInfo", ctypes.c_size_t)]

    class MOUSEINPUT(ctypes.Structure):
        _fields_ = [("dx", wintypes.LONG), ("dy", wintypes.LONG), ("mouseData", wintypes.DWORD), ("dwFlags", wintypes.DWORD),
                    ("time", wintypes.DWORD), ("dwExtraInfo", ctypes.c_size_t)]

    class INPUTUNION(ctypes.Union):
        _fields_ = [("ki", KEYBDINPUT), ("mi", MOUSEINPUT)]

    class INPUT(ctypes.Structure):
        _fields_ = [("type", wintypes.DWORD), ("u", INPUTUNION)]

    # the keys: virtual key, extended (the keypad's / and the main Enter's twin are extended keys)
    VK = {"KP_Add": (0x6B, False), "KP_Subtract": (0x6D, False), "KP_Multiply": (0x6A, False), "KP_Divide": (0x6F, True),
          "F2": (0x71, False), "F6": (0x75, False), "Return": (0x0D, False), "q": (0x51, False), "t": (0x54, False),
          "ctrl": (0x11, False), "Num_Lock": (0x90, False), "Escape": (0x1B, False)}
    for d in range(10):
        VK["KP_%d" % d] = (0x60 + d, False)

    def key_input(name, up):
        vk, ext = VK[name]
        scan = user32.MapVirtualKeyW(vk, 0)
        flags = 0x0008 | (0x0002 if up else 0) | (0x0001 if ext else 0) # (KEYEVENTF_SCANCODE, KEYUP, EXTENDEDKEY)
        i = INPUT(type=1)
        i.u.ki = KEYBDINPUT(vk, scan, flags, 0, 0)
        return i

    def send(*inputs):
        arr = (INPUT * len(inputs))(*inputs)
        user32.SendInput(len(inputs), arr, ctypes.sizeof(INPUT))

    def key(name, mod=None):
        if mod:
            send(key_input(mod, False)); time.sleep(0.12)
        send(key_input(name, False), key_input(name, True)); time.sleep(0.25)
        if mod:
            send(key_input(mod, True))

    def move(x, y):
        user32.SetCursorPos(int(x), int(y)); time.sleep(0.05)

    def click(x, y, count=1):
        move(x, y)
        for _ in range(count):
            down, up = INPUT(type=0), INPUT(type=0)
            down.u.mi = MOUSEINPUT(0, 0, 0, 0x0002, 0, 0); up.u.mi = MOUSEINPUT(0, 0, 0, 0x0004, 0, 0)
            send(down, up); time.sleep(0.06)

    def numlock_on():
        return bool(user32.GetKeyState(0x90) & 1)

    def grab(x, y, w, h):
        screen = user32.GetDC(0)
        dc = gdi32.CreateCompatibleDC(screen)
        bmp = gdi32.CreateCompatibleBitmap(screen, w, h)
        gdi32.SelectObject(dc, bmp)
        gdi32.BitBlt(dc, 0, 0, w, h, screen, x, y, 0x00CC0020)
        class BITMAPINFOHEADER(ctypes.Structure):
            _fields_ = [("biSize", wintypes.DWORD), ("biWidth", wintypes.LONG), ("biHeight", wintypes.LONG), ("biPlanes", wintypes.WORD),
                        ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD), ("biSizeImage", wintypes.DWORD),
                        ("biXPelsPerMeter", wintypes.LONG), ("biYPelsPerMeter", wintypes.LONG), ("biClrUsed", wintypes.DWORD),
                        ("biClrImportant", wintypes.DWORD)]
        info = BITMAPINFOHEADER(ctypes.sizeof(BITMAPINFOHEADER), w, -h, 1, 32, 0, 0, 0, 0, 0, 0)
        buf = ctypes.create_string_buffer(w * h * 4)
        gdi32.GetDIBits(dc, bmp, 0, h, buf, ctypes.byref(info), 0)
        gdi32.DeleteObject(bmp); gdi32.DeleteDC(dc); user32.ReleaseDC(0, screen)
        raw = buf.raw
        rgb = bytearray(w * h * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = raw[2::4], raw[1::4], raw[0::4]
        return w, h, bytes(rgb)
else:
    def xdo(*args):
        subprocess.run(["xdotool", *args], check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def key(name, mod=None):
        xdo("key", (mod + "+" if mod else "") + name); time.sleep(0.25)

    def move(x, y):
        xdo("mousemove", str(int(x)), str(int(y))); time.sleep(0.05)

    def click(x, y, count=1):
        xdo("mousemove", str(int(x)), str(int(y)), "click", "--repeat", str(count), "--delay", "80", "1")

    def numlock_on():
        q = subprocess.run(["xset", "q"], capture_output=True, text=True).stdout
        return "Num Lock: on" in " ".join(q.split())

    def grab(x, y, w, h):
        ppm = subprocess.run(["import", "-window", "root", "-crop", "%dx%d+%d+%d" % (w, h, x, y), "+repage", "-depth", "8", "ppm:-"],
                             capture_output=True).stdout
        parts, at = [], 0
        while len(parts) < 4: # P6, width, height, maxval
            while ppm[at:at + 1].isspace():
                at += 1
            end = at
            while not ppm[end:end + 1].isspace():
                end += 1
            parts.append(ppm[at:end]); at = end
        at += 1
        gw, gh = int(parts[1]), int(parts[2])
        return gw, gh, ppm[at:at + gw * gh * 3]


def save_png(path, picture):
    w, h, rgb = picture
    rows = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows))
                           + chunk(b"IEND", b""))


def grey(picture):
    w, h, rgb = picture
    return [(rgb[i] + rgb[i + 1] + rgb[i + 2]) // 3 for i in range(0, w * h * 3, 3)]


def crop(picture, x, y, w, h):
    pw, ph, rgb = picture
    return w, h, b"".join(rgb[((y + r) * pw + x) * 3:((y + r) * pw + x + w) * 3] for r in range(h))


def differ(a, b):
    """the share of pixels that differ by more than 40 of 255 (grey)"""
    ga, gb = grey(a), grey(b)
    return sum(1 for p, q in zip(ga, gb) if abs(p - q) > 40) / max(1, len(ga))


# --- LYNX ----------------------------------------------------------------------------------------------------------
prof = tempfile.mkdtemp(prefix="np193c-")
os.makedirs(os.path.join(prof, "LYNX"))
for name, text in (("setup-done.txt", "done\n"), ("language.txt", "en\n"), ("ui-options.txt", "startPage=0\n"),
                   ("onboarding.txt", "choice=keep\ntipsOff=1\n")): # (no start page, welcome card or setup over the window)
    open(os.path.join(prof, "LYNX", name), "w").write(text)
if mode == "oldkey":
    # (as the Shortcut manager saves it; "1" as 0.1.35.1 on Linux saved Numpad 1: the main keyboard's digit)
    open(os.path.join(prof, "LYNX", "keys.json"), "w").write('{\n  "transport.metronome": ["+", "1"]\n}\n')
project = os.path.join(out, "ten.lynx")
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 4,
           "patterns": [{"name": "Pattern %d" % (i + 1), "notes": []} for i in range(10)]}, open(project, "w"))
env = dict(os.environ, LYNX_PROFILE_DIR=prof, LYNX_TEST_MODE="1")
log = open(os.path.join(out, "lynx.log"), "w")
proc = subprocess.Popen([app, "--demo"], env=env, stdout=log, stderr=subprocess.STDOUT) # (--demo: the control API; the project is opened through it)
conn = None
for _ in range(120):
    for root, _dirs, files in os.walk(prof):
        if "connection.json" in files:
            conn = os.path.join(root, "connection.json")
    if conn:
        break
    time.sleep(0.5)


def op(name, args=None):
    r = subprocess.run([sys.executable, "-I", os.path.join(here, "ctl193c.py"), conn, name, json.dumps(args or {})], capture_output=True, text=True)
    try:
        return json.loads(r.stdout.strip().splitlines()[-1])
    except Exception:
        return {}


def screen_of(found):
    r = ((found.get("result") or {}).get("control") or {}).get("screen") or {}
    return (r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))


saves = [0]


def song():
    saves[0] += 1
    path = os.path.join(out, "s%d.lynx" % saves[0])
    op("file.save", {"path": path})
    for _ in range(40):
        if os.path.exists(path) and os.path.getsize(path) > 0:
            try:
                return json.load(open(path, encoding="utf-8"))
            except ValueError:
                pass
        time.sleep(0.25)
    return {}


def pattern():
    return song().get("currentPattern", "?")


def finish(code):
    proc.kill()
    table.close()
    sys.exit(code)


if not conn:
    say("%s: LYNX's control API did not start" % who)
    finish(2)
op("ui.open", {"file": project}); time.sleep(3) # (opened as File > Open does)
time.sleep(8)
win = op("ui.window").get("result") or {}
wr = win.get("screen") or {}
wx, wy, ww, wh = wr.get("x", 0), wr.get("y", 0), wr.get("width", 1280), wr.get("height", 800)
if not windows:
    subprocess.run("w=$(xdotool search --onlyvisible --name 'LYNX SHARE' | head -n 1); [ -n \"$w\" ] && xdotool windowactivate --sync $w", shell=True)
# Num Lock on, as for a user typing digits on the keypad
if not numlock_on():
    key("Num_Lock"); time.sleep(0.4)
say("%s: Num Lock %s, layout %s" % (who, "on" if numlock_on() else "OFF (could not switch it on)", layout if not windows else "Windows (US)"))
op("ui.show", {"panel": "playlist"}); time.sleep(1.5)
save_png(os.path.join(out, "start.png"), grab(wx, wy, ww, wh))
header = screen_of(op("ui.find", {"target": "text:Playlist"}))
if header[0] >= 0:
    hx, hy = header[0] + header[2] // 2, header[1] + header[3] // 2
else: # (the Playlist's title without its name shown: right of its Window options button, on the title strip)
    menu = screen_of(op("ui.find", {"target": "panelmenu:playlist"}))
    if menu[0] < 0:
        say("%s: neither the Playlist's header nor its Window options button is on the screen (start.png)" % who)
        finish(2)
    hx, hy = menu[0] + menu[2] + 40, menu[1] + menu[3] // 2
say("%s: the Playlist gets the keys by a click at %d,%d" % (who, hx, hy))


def focus_playlist():
    click(hx, hy); time.sleep(0.6)


def reset_hint():
    """another hint in the bar: the pointer over a control with one, then back over the Playlist's header"""
    for target in ("toolbar.tempo", "typingPiano", "metronome"):
        x, y, w, h = screen_of(op("ui.find", {"target": target}))
        if x >= 0 and w > 0:
            move(x + w // 2, y + h // 2); time.sleep(0.5)
            break
    move(hx, hy); time.sleep(0.5)


focus_playlist()
band = (wx, wy, ww, max(120, wh // 4))
# the hint bar's place and a note's look in it: Q on the typing keyboard (on by default)
reset_hint()
before = grab(*band)
key("q"); time.sleep(0.8)
after = grab(*band)
save_png(os.path.join(out, "calibrate-before.png"), before); save_png(os.path.join(out, "calibrate-q.png"), after)
gb, ga = grey(before), grey(after)
bw, bh = band[2], before[1]
cols = [x for x in range(bw) if any(abs(gb[y * bw + x] - ga[y * bw + x]) > 40 for y in range(bh))]
if not cols:
    say("%s: Q (the typing keyboard, on by default) changed nothing at the window's top: no note to compare with" % who)
    finish(2)
# the first run of changed columns from the left (gaps under 40 px): the hint's text
left = right = cols[0]
for c in cols[1:]:
    if c - right > 40:
        break
    right = c
rows = [y for y in range(bh) if any(abs(gb[y * bw + x] - ga[y * bw + x]) > 40 for x in range(left, right + 1))]
top, bottom = rows[0], rows[-1]
# the ink of the note's text after Q: its first 30 % ("Note off") is what any note shows
ink = [x for x in range(left, right + 1) if any(ga[y * bw + x] > 150 for y in range(top, bottom + 1))]
noteW = max(12, int((ink[-1] - ink[0] + 1) * 0.30)) if ink else 40
hintBox = (band[0] + left - 2, band[1] + top - 2, noteW + 4, bottom - top + 5)
template = grab(*hintBox)
save_png(os.path.join(out, "note-template.png"), template)
say("%s: the hint bar's note text at %d,%d (%dx%d), from Q" % (who, hintBox[0], hintBox[1], hintBox[2], hintBox[3]))


def is_note(picture):
    return differ(picture, template) < 0.08


def typing_off():
    x, y, w, h = screen_of(op("ui.find", {"target": "typingPiano"}))
    if x >= 0 and w > 0:
        click(x + w // 2, y + h // 2); time.sleep(0.8)
        say("%s: the typing keyboard switched off by its button at %d,%d" % (who, x + w // 2, y + h // 2))
    else: # (off the runner's narrow toolbar: Ctrl+T with the Browser holding the keys, where Ctrl+T is only the global key)
        bx, by, bw, bh = screen_of(op("ui.find", {"target": "panelmenu:browser"}))
        if bx < 0:
            say("%s: neither the typing keyboard button nor the Browser is on the screen" % who)
            return False
        click(bx + bw + 40, by + bh // 2); time.sleep(0.5)
        key("t", "ctrl"); time.sleep(0.8)
        say("%s: the typing keyboard switched off by Ctrl+T after a click on the Browser's title (its button is not on the screen)" % who)
    return True


def metronome():
    return str(((op("ui.find", {"target": "metronome"}).get("result") or {}).get("control") or {}).get("on", "?")).lower()


if mode == "oldkey":
    red = cannot = 0
    for state in ("on", "off"):
        if state == "off" and not typing_off():
            cannot += 1
            continue
        focus_playlist()
        reset_hint(); key("q"); time.sleep(0.8); q = grab(*hintBox)
        if is_note(q) != (state == "on"):
            say("%s oldkey typing %s: Q %s a note: the typing keyboard is not %s" % (who, state, "played" if is_note(q) else "played no", state))
            cannot += 1
            continue
        for k, saved in (("KP_Add", "+"), ("KP_1", "1")):
            for attempt in range(4):
                reset_hint(); time.sleep(0.5 * attempt)
                h0 = grab(*hintBox)
                if not is_note(h0):
                    break
            p0 = pattern(); m0 = metronome()
            key(k); time.sleep(0.8)
            h1 = grab(*hintBox); p1 = pattern(); m1 = metronome()
            save_png(os.path.join(out, "oldkey-%s-%s.png" % (state, k)), h1)
            note = is_note(h1) and not is_note(h0)
            ok = m0 in ("true", "false") and m1 != m0 and m1 in ("true", "false") and p1 == p0 and not note
            if m0 not in ("true", "false") or p0 == "?":
                cannot += 1
            elif not ok:
                red += 1
            say("%s oldkey typing %s: Numpad %s with \"%s\" saved on the metronome (0.1.35.1's Linux recording) -> metronome %s -> %s (want switched), pattern %s -> %s, %s -> %s"
                % (who, state, saved, saved, m0, m1, p0 + 1 if isinstance(p0, int) else p0, p1 + 1 if isinstance(p1, int) else p1, "a note played" if note else "no note", "ok" if ok else "RED"))
    finish(2 if cannot else 1 if red else 0)

keys = ["KP_5", "KP_Add", "KP_Subtract"] + ["KP_%d" % d for d in range(1, 10)] + ["KP_0", "KP_Multiply", "KP_Divide"]
label = {"KP_Add": "Numpad +", "KP_Subtract": "Numpad -", "KP_Multiply": "Numpad *", "KP_Divide": "Numpad /"}
red = cannot = 0
for state in ("on", "off"):
    if state == "off": # (a click on the toolbar's typing keyboard button: Ctrl+T in the Playlist is FL's "Time markers: Add auto")
        if not typing_off():
            cannot += 1
            continue
    focus_playlist()
    # the typing keyboard's state, as the user sees it: Q plays a note or not
    reset_hint(); key("q"); time.sleep(0.8); q = grab(*hintBox)
    save_png(os.path.join(out, "typing-%s-q.png" % state), q)
    if is_note(q) != (state == "on"):
        say("%s typing %s: Q %s a note: the typing keyboard is not %s" % (who, state, "played" if is_note(q) else "played no", state))
        cannot += 1
        continue
    for k in keys:
        # (another hint in the bar before the key, else a note is not told from one before: up to 4 tries, longer each)
        for attempt in range(4):
            reset_hint(); time.sleep(0.5 * attempt)
            h0 = grab(*hintBox)
            if not is_note(h0):
                break
        save_png(os.path.join(out, "%s-%s-before.png" % (state, k)), h0)
        p0 = pattern()
        key(k); time.sleep(0.8)
        h1 = grab(*hintBox)
        p1 = pattern()
        save_png(os.path.join(out, "%s-%s.png" % (state, k)), h1)
        note = is_note(h1) and not is_note(h0)
        if k == "KP_Add":
            want = p0 + 1 if isinstance(p0, int) else "?"
        elif k == "KP_Subtract":
            want = p0 - 1 if isinstance(p0, int) else "?"
        elif k in ("KP_0", "KP_Multiply", "KP_Divide"):
            want = p0
        else:
            want = int(k[3:]) - 1
        ok = p1 == want and not note and p0 != "?"
        if p0 == "?" or p1 == "?" or is_note(h0):
            cannot += 1
            say("%s typing %s %s: could not tell (%s)" % (who, state, label.get(k, "Numpad " + k[3:]),
                                                     "the hint bar still showed a note before the key" if is_note(h0) else "no pattern read"))
        elif not ok:
            red += 1
        say("%s typing %s %s: pattern %s -> %s (want %s), %s -> %s" % (who, state, label.get(k, "Numpad " + k[3:]), p0 + 1 if isinstance(p0, int) else p0,
                                                                 p1 + 1 if isinstance(p1, int) else p1, want + 1 if isinstance(want, int) else want,
                                                                 "a note played" if note else "no note", "ok" if ok else "RED"))
# text: the keypad's characters in a name and in a value box
focus_playlist()
key("F2"); time.sleep(1.5) # (Rename and color the pattern: the name opens selected)
for k in ["KP_Add", "KP_1", "KP_2", "KP_Subtract", "KP_3", "KP_Multiply", "KP_4", "KP_Divide", "KP_5"]:
    key(k); time.sleep(0.1)
key("Return"); time.sleep(1.0)
s = song()
cur = s.get("currentPattern", -1)
name = (s.get("patterns") or [{}] * 10)[cur].get("name", "?") if isinstance(cur, int) and 0 <= cur < len(s.get("patterns") or []) else "?"
ok = name == "+12-3*4/5"
red += 0 if ok else 1
say("%s text name: Numpad \"+12-3*4/5\" typed into Rename -> the pattern's name %s (want \"+12-3*4/5\") -> %s" % (who, json.dumps(name), "ok" if ok else "RED"))
x, y, w, h = screen_of(op("ui.find", {"target": "toolbar.tempo"}))
if x < 0:
    say("%s text value: the tempo is not on the screen" % who); cannot += 1
else:
    click(x + w // 4, y + h // 2, 2); time.sleep(1.5) # (a double-click on the tempo: "Type value", its number selected)
    for k in ["KP_Add", "KP_1", "KP_2"]:
        key(k); time.sleep(0.1)
    key("Return"); time.sleep(1.0)
    bpm = song().get("bpm", "?")
    ok = isinstance(bpm, (int, float)) and abs(bpm - 12.0) < 1e-6
    red += 0 if ok else 1
    say("%s text value: Numpad \"+12\" typed into the tempo's Type value -> %s BPM (want 12) -> %s" % (who, bpm, "ok" if ok else "RED"))
save_png(os.path.join(out, "end.png"), grab(wx, wy, ww, wh))
finish(2 if cannot else 1 if red else 0)
