#!/usr/bin/env python3
"""Round 192a (#556): an export in real time that starts while plug-ins still load in their own processes, in the real LYNX on Windows, with real mouse
and keyboard input (SendInput) and a sound card (VB-CABLE); any build, the released ones too.

  python realtimeload192a.py <repo> <LYNX.exe> <out folder> <label> <folder of the slow test plug-ins> [--times N]

Only on a GitHub-hosted runner (tools/wininput.py refuses elsewhere: it takes over the screen).
The project: a kick through "LYNX Test Slow FX" (a quarter as loud behind it), then a note of "LYNX Test Slow", both always in a separate process, and a
hardware insert on an insert nothing plays through, which makes LYNX offer "Render through the hardware in real time". LYNX's own scan has found both before.
Each plug-in needs LOAD_S to load (asleep all that time: LYNX gives up on one that does nothing for 30 s). Each row opens the project, which waits for them in every version; then both plug-ins'
processes end, as in a crash, and LYNX's own "Reload" is clicked; while they load again: File > Export, the switch, Export..., a typed file name, Return.
  whole   the file has both plug-ins' sound, as loud as in a second export made once they are there
  cancel  the export's Cancel while it waits: gone within 3 s, no file, LYNX goes on; an export after the load is whole
  device  the sound card is switched off while it waits (issue #493): it ends within 10 s, no file, a message; LYNX goes on and closes well
  lost    the plug-ins' processes end while it waits: no file, or a whole one, never one without them; a message is on the screen (its picture)
In every row: the window answers Windows (WM_NULL) all the time; Windows' own level meter shows LYNX's sound on the cable during an export that was made
(so it is that device LYNX plays through, not a guess from its settings); LYNX closes with code 0. An export that began after the load, or did not begin at all,
is "not tried", neither right nor wrong. Exit code: 0 all right, 1 one wrong, 3 one not tried."""
import ctypes as c, ctypes.wintypes as w, io, json, os, re, shutil, subprocess, sys, threading, time, wave
from pathlib import Path

repo, app, out, label, plugs = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4], Path(sys.argv[5]).resolve()
times = int(sys.argv[sys.argv.index("--times") + 1]) if "--times" in sys.argv else 2
LOAD_S, NAMES = 25, ("LYNX Test Slow", "LYNX Test Slow FX")
sys.path.insert(0, str(repo / "tools"))
import numpy, psutil  # noqa: E402,E401
import ui_monkey, wininput  # noqa: E402,E401

driver = wininput.Driver("Default")  # (first of all: once a library has opened a window on this thread, Windows refuses it another desktop)
import comtypes, winsound  # noqa: E402,E401
from pycaw.pycaw import AudioUtilities, IAudioMeterInformation  # noqa: E402

out.mkdir(parents=True, exist_ok=True)
u = c.WinDLL("user32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetForegroundWindow", [], w.HWND), ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                     ("GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), ("GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL), ("IsWindowVisible", [w.HWND], w.BOOL),
                     ("SetForegroundWindow", [w.HWND], w.BOOL), ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD),
                     ("PostMessageW", [w.HWND, w.UINT, w.WPARAM, w.LPARAM], w.BOOL),
                     ("SendMessageTimeoutW", [w.HWND, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, c.POINTER(c.c_size_t)], w.LPARAM)):
    getattr(u, f).argtypes, getattr(u, f).restype = args, res


def text(h, f=None):
    t = c.create_unicode_buffer(300)
    (f or u.GetWindowTextW)(h, t, 300)
    return t.value


def rect(h):
    r = w.RECT()
    u.GetWindowRect(h, c.byref(r))
    return [r.left, r.top, r.right, r.bottom]


def until(f, seconds, step=0.05):
    end = time.time() + seconds
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(step)
    return None


class Cable(threading.Thread):
    """Windows' own level meter of one program's sound on the default output, which is the virtual cable (the runner has no other sound card): the
    loudest sample of every look, with its time. (A recording at the cable's far end was refused: MME error 1.)"""

    def __init__(self):
        super().__init__(daemon=True)
        self.pid, self.heard, self.wrong, self.device = os.getpid(), [], None, None
        self.start()
        # a tone of this program's own: a meter that can't be read must not pass for silence
        rate, tone = 48000, io.BytesIO()
        with wave.open(tone, "wb") as f:
            f.setnchannels(1), f.setsampwidth(2), f.setframerate(rate)
            f.writeframes((numpy.sin(numpy.arange(rate * 2) * 2 * numpy.pi * 440 / rate) * 8000).astype("<i2").tobytes())
        t0 = time.time()
        winsound.PlaySound(tone.getvalue(), winsound.SND_MEMORY)
        own = self.loudest(t0, time.time())
        print(f"default output: {self.device}; the test tone (0.244) on its meter: {own}; {self.wrong or 'no error'}", flush=True)
        if own < 0.05 or "CABLE" not in str(self.device):
            sys.exit("realtimeload192a: the meter does not hear the test tone on the cable")

    def run(self):
        comtypes.CoInitialize()
        while True:
            try:
                if self.device is None:
                    self.device = AudioUtilities.CreateDevice(AudioUtilities.GetDeviceEnumerator().GetDefaultAudioEndpoint(0, 1)).FriendlyName
                v = max((x._ctl.QueryInterface(IAudioMeterInformation).GetPeakValue() for x in AudioUtilities.GetAllSessions() if x.ProcessId == self.pid), default=0.0)
                self.heard.append((time.time(), float(v)))
            except Exception as e:
                self.wrong = repr(e)
            time.sleep(0.03)

    def loudest(self, a, b):
        return round(max((v for t, v in list(self.heard) if a <= t <= b), default=0.0), 3)


def level(f):  # the loudest sample of a WAV file, 0..1, in 0..0.5 s (the kick through the effect) and 1.2..1.8 s (the synth); None: no file
    try:
        b = f.read_bytes()
    except OSError:
        return None
    at, i = {}, 12
    while i + 8 <= len(b):
        at[b[i:i + 4]] = i
        i += 8 + int.from_bytes(b[i + 4:i + 8], "little") + (b[i + 4] & 1)
    if b"data" not in at or b"fmt " not in at:
        return "no sound in it"
    i, h = at[b"data"], at[b"fmt "] + 8
    n, rate, bits = int.from_bytes(b[h + 2:h + 4], "little"), int.from_bytes(b[h + 4:h + 8], "little"), int.from_bytes(b[h + 14:h + 16], "little")
    if bits != 24:
        return f"{bits} bit"
    d = b[i + 8:i + 8 + int.from_bytes(b[i + 4:i + 8], "little")]
    top = lambda a, z: round(max((abs(int.from_bytes(d[j:j + 3], "little", signed=True)) for j in range(int(a * rate) * n * 3, min(int(z * rate) * n * 3, len(d) - 3), 3)), default=0) / 2 ** 23, 3)
    return [top(0, .5), top(1.2, 1.8)]


class Lynx:
    runs = 0

    def __init__(self, load_s):
        Lynx.runs += 1
        self.out = out / f"run{Lynx.runs}"
        args, sys.argv = sys.argv, ["ui_monkey.py", "--app", app, "--out", str(self.out), "--windows"]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        sys.argv = args
        p = self.m.profile / "LYNX"
        if (out / "seed").exists():
            shutil.copytree(out / "seed", p, dirs_exist_ok=True)
        p.mkdir(parents=True, exist_ok=True)
        ends = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-PnpDevice -Class AudioEndpoint -Status OK | ForEach-Object FriendlyName"], capture_output=True, text=True).stdout.splitlines()
        (p / "audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="Windows Audio" audioOutputDeviceName="%s" audioInputDeviceName=""'
                                            ' audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n' % next((n.strip() for n in ends if n.startswith("CABLE Input")), ""))
        (p / "plugin-folders.txt").write_text(str(plugs) + "\n")
        (p / "separate-process.txt").write_text("".join(n + "\n" for n in NAMES))
        self.slow, self.made_before = self.out / "slow.log", 0
        env = {**self.m.env(), "LYNX_TEST_SLOW_CREATE": str(load_s * 1000), "LYNX_TEST_SLOW_LOG": str(self.slow), "LYNX_TEST_SLOW_GAIN": "0.25"}
        self.log = open(self.out / "lynx.out", "ab")
        disc = self.m.profile / "control/connection.json"
        self.proc = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT, cwd=str(self.out))

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                self.m.call("ui.window", timeout_ok=True)
                return True
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            sys.exit(f"realtimeload192a: LYNX did not start (exit {self.proc.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(3)
        cable.pid = self.proc.pid
        self.silent, self.watching = [], True  # (from, to) of the times the main window did not answer
        threading.Thread(target=self.watch, daemon=True).start()

    def watch(self):
        since = None
        while self.watching and self.proc.poll() is None:
            h = self.main()
            ok = h is None or u.SendMessageTimeoutW(h, 0, 0, 0, 0, 100, c.byref(c.c_size_t()))
            now = time.time()
            if ok and since is not None:
                self.silent.append((since, now))
                since = None
            elif not ok and since is None:
                since = now - 0.1
            time.sleep(0.02)
        if since is not None:
            self.silent.append((since, time.time()))

    def longest(self, a, b):
        return round(max((min(e, b) - max(s, a) for s, e in self.silent if e > a and s < b), default=0.0), 1)

    def windows(self, untitled=False):
        found = []

        def one(h, _):
            pid = w.DWORD()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == self.proc.pid and u.IsWindowVisible(h) and (untitled or text(h) not in ("", "tooltip")):
                found.append(h)
            return True
        u.EnumWindows(Enum(one), 0)
        return found

    def named(self, start):
        return next((h for h in self.windows() if text(h).startswith(start)), None)

    def main(self):
        return next((h for h in self.windows() if "LYNX SHARE" in text(h)), None)

    def front(self, h):
        for _ in range(8):
            if u.GetForegroundWindow() == h:
                return
            u.SetForegroundWindow(h)
            time.sleep(0.25)

    def made(self):  # how many plug-ins have finished loading since the Reload (their own log)
        return (sum(" made " in line for line in self.slow.read_text(errors="replace").splitlines()) if self.slow.exists() else 0) - self.made_before

    def hosts(self):  # the plug-ins' processes: only children of the LYNX this check started
        try:
            return [p for p in psutil.Process(self.proc.pid).children(recursive=True) if any("lynx-plugin-host" in a for a in p.cmdline())]
        except psutil.Error:
            return []

    def close(self):  # its own close button, as Windows sends it
        t = time.time()
        for _ in range(4):
            if self.windows() and len(self.windows()) > 1:
                chord("escape")
        if self.main():
            u.PostMessageW(self.main(), 0x10, 0, 0)
        until(lambda: self.proc.poll() is not None or found(self, "text:Discard"), 20)
        asked = self.proc.poll() is None and press(self, "text:Discard")
        until(lambda: self.proc.poll() is not None, 60)
        r = {"code": self.proc.poll(), "closed after s": round(time.time() - t, 1), "asked": bool(asked), "crash files": [p.name for p in (self.m.profile / "LYNX/autosave").glob("crash 2*.txt")]}
        self.end()
        return r

    def end(self):
        self.watching = False
        if self.proc.poll() is None:
            for p in self.hosts():
                p.kill()
            self.proc.kill()
            self.proc.wait(20)
        self.log.close()


def click(x, y):
    driver.move(int(x), int(y))
    time.sleep(0.1)
    driver.button(1, True, False)
    time.sleep(0.08)
    driver.button(1, False, True)
    time.sleep(0.3)


def chord(*names):
    driver.keys(list(names), True, False)
    time.sleep(0.08)
    driver.keys(list(reversed(names)), False, True)
    time.sleep(0.3)


def type_text(s):
    for ch in s:
        for up in (0, 2):
            i = wininput.INPUT()
            i.type = 1
            i.u.ki = wininput.KEYBDINPUT(0, ord(ch), 4 | up, 0, 0)
            driver._send(i)
        time.sleep(0.005)


def found(x, target):
    a = x.m.call("ui.find", {"target": target})
    return a if isinstance(a, dict) and a.get("found") else None


def press(x, target):  # a real click in the middle of what LYNX says is there
    f = found(x, target)
    if not f:
        return False
    s, scale = f["control"]["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click((s["x"] + s["width"] / 2) * scale, (s["y"] + s["height"] / 2) * scale)
    return True


def menu_click(x, name):  # a real click on the menu entry of that name (its place: Windows' UI Automation)
    import uiautomation as auto

    def look():
        for h in x.windows(untitled=True):
            for e, _ in auto.WalkControl(auto.ControlFromHandle(h), maxDepth=8):
                if e.ControlTypeName == "MenuItemControl" and e.Name.startswith(name) and e.BoundingRectangle.width() > 0:
                    q = e.BoundingRectangle
                    return (q.left + q.right) // 2, (q.top + q.bottom) // 2
        return None
    try:
        at = until(look, 8, 0.3)
    except Exception as e:
        return f"{name}: {e}"
    if at:
        click(*at)
        time.sleep(0.7)
    return bool(at)


def picture(x, name):
    try:
        from PIL import ImageGrab
        ImageGrab.grab().save(out / f"{label}-{name}.png")
    except Exception as e:
        print(f"  no picture: {e}", flush=True)


def start_export(x, name):
    """the export's file, once Return was pressed in the file box; or what went wrong"""
    x.front(x.main())
    tried = []  # (by the menu: Ctrl+R opened nothing on these machines (round 192b), and UI Automation fails now and then)
    for _ in range(3):
        tried.append([menu_click(x, n) for n in ("File", "Export", "Wave file")])
        if x.proc.poll() is not None or until(lambda: found(x, "text:Export..."), 6, 0.3):
            break
        chord("escape")
        chord("escape")
    else:
        picture(x, f"{name}-no-export-window")
        return f"no Export window; File, Export, Wave file: {tried}"
    if x.proc.poll() is not None:
        return "LYNX ended"
    time.sleep(0.5)
    if not press(x, "text:Render through the hardware in real time"):
        picture(x, f"{name}-no-switch")
        return "no real-time switch"
    time.sleep(0.4)
    picture(x, f"{name}-window")
    before = set(x.windows())
    if not press(x, "text:Export..."):
        return "no Export... button"
    box = until(lambda: next((h for h in x.windows() if h not in before and text(h, u.GetClassNameW) == "#32770"), None), 20, 0.1)
    if not box:
        picture(x, f"{name}-no-box")
        return f"no file box; {[text(h) for h in x.windows()]}"
    time.sleep(1)
    target = x.out / f"{name}.wav"
    chord("alt", "n")
    chord("ctrl", "a")
    type_text(str(target))
    time.sleep(0.3)
    picture(x, f"{name}-typed")
    chord("return")
    return target


def export(x, name, meanwhile=None, limit=240):
    """one export: seconds, loudness of the file, what the cable heard, how long the window gave no answer, the windows at its end"""
    r = {"loaded before": x.made()}
    target = start_export(x, name)
    if isinstance(target, str):
        return {**r, "problem": target}
    t = r["at"] = time.time()
    r["loaded at the start"] = x.made()
    bar = until(lambda: x.named("Exporting"), 10)
    if meanwhile:
        time.sleep(3)
        picture(x, f"{name}-waits")
        r["waited then"] = bool(bar and x.named("Exporting") and x.made() == 0 and not target.exists())
        r.update(meanwhile(x, bar))
    elif bar and r["loaded at the start"] < 2:
        time.sleep(3)
        picture(x, f"{name}-waits")
    until(lambda: x.proc.poll() is not None or not x.named("Exporting"), limit, 0.1)
    end = time.time()
    time.sleep(2)
    picture(x, f"{name}-end")
    r.update({"seconds": round(end - t, 1), "bar": bool(bar), "level": level(target), "cable": cable.loudest(t, end), "no answer for s": x.longest(t, end),
              "windows": [text(h) for h in x.windows() if h != x.main()], "files": [f"{p.name} {p.stat().st_size}" for p in x.out.glob(f"{name}*")]})
    for _ in range(4):
        if len(x.windows()) > 1:
            x.front(next(h for h in x.windows() if h != x.main()))
            chord("escape")
    return r


def cancel(x, bar):
    q, t = rect(bar) if bar else [0, 0, 0, 0], time.time()
    click((q[0] + q[2]) // 2, q[3] - 23)
    gone = until(lambda: not x.named("Exporting"), 30)
    return {"gone after s": round(time.time() - t, 1) if gone else None}


def lose(x, bar):
    mine = x.hosts()
    for p in mine:
        p.kill()
    return {"ended": len(mine)}


OUTPUTS = []  # the outputs that were on before the first switch


def outputs():  # the ids of the sound outputs Windows has on now
    found = AudioUtilities.GetDeviceEnumerator().EnumAudioEndpoints(0, 1)
    return [found.Item(i).GetId() for i in range(found.GetCount())]


def sound_card(on):
    """Disable / Enable of the Sound control panel for every output (Windows' IPolicyConfig::SetEndpointVisibility, slot 14; disabling the
    virtual card in the Device Manager needs a restart, round 192e). True: Windows itself lists no output any more, or all of them again."""
    comtypes.CoInitialize()
    OUTPUTS[:] = OUTPUTS or outputs()
    p, said = c.c_void_p(), []
    guid = lambda text: c.byref(comtypes.GUID(text))
    c.OleDLL("ole32").CoCreateInstance(guid("{870AF99C-171D-4F9E-AF0D-E63DF40C2BC9}"), None, 23, guid("{F8679F50-850A-41CF-9C72-430F290290C8}"), c.byref(p))
    slots = c.cast(p, c.POINTER(c.POINTER(c.c_void_p)))[0]
    for name in OUTPUTS:
        said.append("0x%08x" % (c.WINFUNCTYPE(c.c_long, c.c_void_p, c.c_wchar_p, c.c_int)(slots[14])(p, name, int(on)) & 0xFFFFFFFF))
    c.WINFUNCTYPE(c.c_ulong, c.c_void_p)(slots[2])(p)
    done = bool(OUTPUTS) and until(lambda: len(outputs()) == (len(OUTPUTS) if on else 0), 10, 0.05) is not None
    print(f"the sound outputs {'on' if on else 'off'}: Windows answered {said}; on now: {len(outputs())} of {len(OUTPUTS)}", flush=True)
    return done


def unplug(x, bar):
    t = time.time()
    off = sound_card(False)
    gone = until(lambda: not x.named("Exporting"), 30)
    return {"switched off": off, "gone after s": round(time.time() - t, 1) if gone else None}


def seed():  # LYNX's own scan finds both plug-ins, and the project names them as that scan does
    x = Lynx(0)
    xml = x.m.profile / "LYNX/plugins.xml"
    both = lambda: xml.exists() and all(f'name="{n}"' in xml.read_text(errors="replace") for n in NAMES)
    for _ in range(6):
        x.m.call("plugin.scan", {"folders": [str(plugs)]})
        if until(both, 25, 0.5):
            break
    else:
        picture(x, "seed")
        sys.exit("realtimeload192a: the scan did not find both plug-ins")
    time.sleep(2)
    print("seed closed:", x.close(), flush=True)
    refs = []
    for name in NAMES:
        a = dict(re.findall(r'(\w+)="([^"]*)"', re.search(r'<PLUGIN\b[^>]*name="%s"[^>]*>' % name, xml.read_text(errors="replace"))[0]))
        h = 0
        for ch in a["file"]:
            h = (h * 31 + ord(ch)) & 0xffffffff
        refs.append(dict(id="%s-%s-%x-%s" % (a["format"], a["name"], h, a["uniqueId"]), name=a["name"], state="", separateProcess=True))
    synth, fx = refs
    hardware = dict(kind="hardwareInsert", on=True, params=[.5, .5, 1, 0, 0, 0, 0, 0, 0, 0])
    effects = {1: [dict(kind="plugin", on=True, params=[], plugin=fx)], 3: [hardware]}
    song = dict(format="lynx-project", version=1, bpm=120.0, beatsPerBar=4, channelGroups=[], currentPattern=0, mode="song", automations=[], playlistTrackColours=[], playlistTrackGroups=[],
                channels=[dict(name="Kick", instrument="kick", volume=.8, pan=0.0, muted=False, mixer=1), dict(name="Synth", instrument="plugin", volume=.8, pan=0.0, muted=False, mixer=2, plugin=synth)],
                patterns=[dict(name="Pattern 1", notes=[[0, 480, 0, 60, .8], [1920, 1800, 1, 60, .8]])], playlist=[[0, 0, 0, 3840, 0, 0, 0]],
                mixer=[dict(name="Master" if i == 0 else "Insert %d" % i, volume=.8, pan=0.0, muted=False, solo=False, effects=effects.get(i, [])) for i in range(5)])
    (out / "load.lynx").write_text(json.dumps(song, indent=1))
    (out / "seed").mkdir()
    for f in ("plugins.xml", "setup-done.txt", "language.txt", "whats-new-shown.txt", "onboarding.txt", "support-note.txt"):
        if (xml.parent / f).exists():
            shutil.copy(xml.parent / f, out / "seed" / f)


def row(kind, n):
    x, name = Lynx(LOAD_S), f"{kind}{n}"
    r = {"row": kind, "round": n}
    t = time.time()
    opener = ui_monkey.Client(x.m.profile / "control/connection.json")  # (a connection of its own: this answer may take as long as the load)
    threading.Thread(target=lambda: opener.call("ui.open", {"file": str(out / "load.lynx")}), daemon=True).start()
    until(lambda: x.main() and "load" in text(x.main()) and x.made() >= 2, 120)
    time.sleep(3)
    r["opened after s"], r["processes"] = round(time.time() - t - 3, 1), len(x.hosts())
    if x.named("Missing files") or r["processes"] != 2:
        picture(x, f"{name}-not-open")
        r.update({"first": {"problem": f"the project did not open with both plug-ins: {[text(h) for h in x.windows()]}"}, "ended on its own": x.proc.poll(), "no answer for s": x.longest(t, time.time()), "close": x.close()})
        return r
    x.made_before = x.made()
    r["Reload clicked"], t, clicked = 0, time.time(), None
    for p in x.hosts():  # (one after the other: LYNX asks about one plug-in at a time)
        p.kill()
        if until(lambda: found(x, "text:Reload"), 60, 0.1):  # (0.1.35.1 asks about the second one once the first is loaded)
            picture(x, f"{name}-reload-{r['Reload clicked'] + 1}")
            r["Reload clicked"] += press(x, "text:Reload")
            clicked = clicked or time.time()
            until(lambda: not found(x, "text:Reload"), 5, 0.1)
    r["processes after it"] = len(x.hosts())
    r["first"] = export(x, name, {"cancel": cancel, "lost": lose, "device": unplug}.get(kind))
    r["export started after the Reload, s"] = round(r["first"].get("at", 0) - clicked, 1) if clicked and r["first"].get("at") else None
    r["ended on its own"] = x.proc.poll()
    if kind == "device":
        sound_card(True)
        time.sleep(5)
    elif kind != "lost" and r["ended on its own"] is None:
        until(lambda: x.made() >= 2, 180)
        time.sleep(3)
        r["after"] = export(x, name + "-after")
    r["no answer for s"] = x.longest(t, time.time())
    r["close"] = x.close()
    return r


def judge(r):
    first, after = r["first"], r.get("after", {})
    whole = lambda e: isinstance(e.get("level"), list) and min(e["level"]) > 0.01 and e.get("cable", 0) > 0.01
    if r["ended on its own"] is not None or r["close"]["crash files"]:
        return "WRONG"  # (a crash is no try that did not happen)
    if "problem" in first or "problem" in after or r["processes after it"] != 2 and r["no answer for s"] < 2:
        return "not tried"
    if first["loaded at the start"] >= 2 and (r["export started after the Reload, s"] or 0) > 1.5 * LOAD_S:
        return "WRONG"  # (the mouse and keys did nothing until both were loaded, one after the other: no export can start meanwhile)
    if r["row"] != "whole" and not first.get("waited then") or r["row"] == "lost" and not first.get("ended"):
        return "not tried" if r["no answer for s"] < 2 else "WRONG"  # (it did not wait because LYNX stood still until the plug-ins were there)
    ok = r["no answer for s"] < 2 and r["close"]["code"] == 0 and not r["close"]["crash files"]
    if r["row"] == "whole":
        if first["loaded at the start"] >= 2 and r["no answer for s"] < 2:
            return "not tried"
        ok = ok and whole(first) and whole(after) and all(abs(a - b) < 0.02 for a, b in zip(first["level"], after["level"]))
    elif r["row"] == "device":
        if not first.get("switched off"):
            return "not tried"
        ok = ok and first["gone after s"] is not None and first["gone after s"] <= 10 and not first["files"] and any(n.startswith("Could not export") for n in first["windows"])
    elif r["row"] == "cancel":
        ok = ok and first["gone after s"] is not None and first["gone after s"] <= 3 and not first["files"] and whole(after)
    else:
        ok = ok and bool(first["windows"]) and (first["level"] is None and not first["files"] or whole(first))
    return "right" if ok else "WRONG"


cable = Cable()
seed()
results = []
for n in range(1, times + 1):
    for kind in ("whole", "cancel", "lost", "device"):
        r = row(kind, n)
        r["is"] = judge(r)
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
(out / f"realtimeload-{label}.json").write_text(json.dumps(results, indent=1))
for kind in ("whole", "cancel", "lost", "device"):
    print(f"{label}: {kind}: " + ", ".join(r["is"] for r in results if r["row"] == kind), flush=True)
said = {r["is"] for r in results}
sys.exit(1 if "WRONG" in said else 3 if "not tried" in said else 0)
