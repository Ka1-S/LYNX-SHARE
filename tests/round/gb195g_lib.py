"""Round 194t (copied for round 195g): a user's hands on LYNX's real window. Remote Control (--demo) only READS where a control is (ui.find, ui.list,
ui.window) and the project (read_project); every press, drag, wheel turn and key goes through the X server with xdotool, as a
user's mouse and keyboard do. Pictures with ImageMagick's import (or xwd)."""
import json, os, shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))
import remote_control as rc

results = []


def ui_scale():
    """LYNX's own interface scale (Settings' uiScale, which prepare wrote): Remote control answers in its logical pixels,
    the mouse moves in the screen's."""
    try:
        f = Path(os.environ["LYNX_PROFILE_DIR"]) / "LYNX" / "ui-options.txt"
        for line in f.read_text().splitlines():
            if line.startswith("uiScale="):
                return int(line.split("=", 1)[1]) / 100.0
    except Exception:
        pass
    return 1.0


def to_screen(v, k):
    if isinstance(v, dict):
        if "screen" in v and isinstance(v["screen"], dict) and k != 1.0:
            v["screen"] = {n: (round(x * k) if isinstance(x, (int, float)) else x) for n, x in v["screen"].items()}
        for x in v.values():
            to_screen(x, k)
    elif isinstance(v, list):
        for x in v:
            to_screen(x, k)
    return v


def call(op, _tries=12, **args):
    last = None
    for _ in range(_tries):
        try:
            return to_screen(rc.Client(rc.default_discovery()).call(op, args), ui_scale())
        except Exception as e:  # (the app may still be starting)
            last = e; time.sleep(0.5)
    return {"error": repr(last)}


def wait_ready(seconds=90):
    end = time.time() + seconds
    while time.time() < end:
        try:
            w = rc.Client(rc.default_discovery()).call("ui.window", {})
            if w.get("screen"):
                return w
        except Exception:
            pass
        time.sleep(1)
    raise SystemExit("LYNX did not answer in %d s" % seconds)


def song():
    for _ in range(20):
        try:
            return json.loads(rc.Client(rc.default_discovery()).read_project()[0])
        except Exception as e:
            last = e; time.sleep(0.5)
    raise SystemExit("no project: " + repr(last))


def find(target, **more):
    a = call("ui.find", _tries=2, target=target, **more)
    return a.get("control") if a.get("found", a.get("control") is not None) else None


def rect(target, **more):
    c = find(target, **more)
    return c["screen"] if c else None


INPUT_COMMANDS = {"mousemove", "click", "mousedown", "mouseup", "key", "keydown", "keyup", "type"}


def xdo(*a, check=True):
    """xdotool. The mouse and the keys go to INPUT_DISPLAY when it is set (a compositor's window on an outer X server, which
    hands them to its clients as a seat's input: COSMIC); everything else asks LYNX's own display."""
    env = None
    if a and a[0] in INPUT_COMMANDS and os.environ.get("INPUT_DISPLAY"):
        env = dict(os.environ, DISPLAY=os.environ["INPUT_DISPLAY"])
    return subprocess.run(["xdotool", *map(str, a)], check=check, timeout=60, capture_output=True, text=True, env=env).stdout


def move(x, y):
    xdo("mousemove", int(x), int(y)); time.sleep(0.15)


def click(x, y, button=1, mods=(), double=False):
    move(x, y)
    for m in mods:
        xdo("keydown", m)
    time.sleep(0.05)
    xdo("click", *(["--repeat", "2", "--delay", "80"] if double else []), button)
    time.sleep(0.05)
    for m in mods:
        xdo("keyup", m)
    time.sleep(0.5)


def click_target(target, fx=0.5, fy=0.5, **kw):
    r = rect(target)
    if not r:
        return None
    click(r["x"] + r["width"] * fx, r["y"] + r["height"] * fy, **kw)
    return r


def drag(x0, y0, x1, y1, steps=20, button=1, mods=(), hold_shot=None):
    move(x0, y0)
    for m in mods:
        xdo("keydown", m)
    xdo("mousedown", button); time.sleep(0.1)
    for i in range(1, steps + 1):
        xdo("mousemove", int(x0 + (x1 - x0) * i / steps), int(y0 + (y1 - y0) * i / steps)); time.sleep(0.03)
    time.sleep(0.3)
    if hold_shot:
        hold_shot()
    xdo("mouseup", button); time.sleep(0.1)
    for m in mods:
        xdo("keyup", m)
    time.sleep(0.4)


def key(*keys, delay=0.3):
    for k in keys:
        xdo("key", "--clearmodifiers", k); time.sleep(delay)


def typ(text):
    xdo("type", "--delay", "60", text); time.sleep(0.3)


def wheel(x, y, up=True, n=1, mods=()):
    move(x, y)
    for m in mods:
        xdo("keydown", m)
    for _ in range(n):
        xdo("click", 4 if up else 5); time.sleep(0.05)
    for m in mods:
        xdo("keyup", m)
    time.sleep(0.4)


def cursor_now():
    """The pointer's cursor as the X server shows it (XFixes): (serial, name, width, height). The serial changes with the
    cursor's shape."""
    import ctypes, ctypes.util
    class Img(ctypes.Structure):
        _fields_ = [("x", ctypes.c_short), ("y", ctypes.c_short), ("width", ctypes.c_ushort), ("height", ctypes.c_ushort),
                    ("xhot", ctypes.c_ushort), ("yhot", ctypes.c_ushort), ("cursor_serial", ctypes.c_ulong),
                    ("pixels", ctypes.c_void_p), ("atom", ctypes.c_ulong), ("name", ctypes.c_char_p)]
    x11 = ctypes.CDLL(ctypes.util.find_library("X11") or "libX11.so.6")
    xf = ctypes.CDLL(ctypes.util.find_library("Xfixes") or "libXfixes.so.3")
    x11.XOpenDisplay.restype = ctypes.c_void_p
    xf.XFixesGetCursorImage.restype = ctypes.POINTER(Img)
    xf.XFixesGetCursorImage.argtypes = [ctypes.c_void_p]
    d = x11.XOpenDisplay((os.environ.get("SHOT_DISPLAY") or os.environ["DISPLAY"]).encode())
    if not d:
        return None
    try:
        im = xf.XFixesGetCursorImage(d)
        if not im:
            return None
        c = im.contents
        return c.cursor_serial, (c.name or b"").decode(errors="replace"), c.width, c.height
    finally:
        x11.XCloseDisplay.argtypes = [ctypes.c_void_p]
        x11.XCloseDisplay(d)


SCRATCH = Path(os.environ.get("TMPDIR", "/tmp")) / "sweep194t-scratch"


def shot(folder, name, crop=None, delay=0.3):
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True)
    out = folder / (name + ".png")
    time.sleep(delay)
    disp = os.environ.get("SHOT_DISPLAY") or os.environ["DISPLAY"]
    if shutil.which("import"):
        args = ["import", "-display", disp, "-window", "root"]
        if crop:
            args += ["-crop", "%dx%d+%d+%d" % (crop["width"], crop["height"], crop["x"], crop["y"])]
        subprocess.run(args + [str(out)], check=False, timeout=60)
    else:  # (local runs: xwd and PIL)
        xwd = subprocess.run(["xwd", "-root", "-silent", "-display", disp], capture_output=True, timeout=60).stdout
        from PIL import Image
        import io, struct
        hs = struct.unpack(">I", xwd[:4])[0]; w, h = struct.unpack(">II", xwd[16:24]); bpl = struct.unpack(">I", xwd[48:52])[0]
        ncol = struct.unpack(">I", xwd[76:80])[0]
        data = xwd[hs + ncol * 12:]
        bpp = struct.unpack(">I", xwd[44:48])[0]
        img = (Image.frombuffer("RGBX", (w, h), data, "raw", "BGRX", bpl, 1) if bpp == 32 else
               Image.frombuffer("RGB", (w, h), data, "raw", "BGR", bpl, 1)).convert("RGB")
        if crop:
            img = img.crop((crop["x"], crop["y"], crop["x"] + crop["width"], crop["y"] + crop["height"]))
        img.save(out)
    return str(out)


def windows():
    """Top-level X windows that are mapped: (id, name, x, y, w, h)."""
    out = []
    for wid in xdo("search", "--onlyvisible", "--name", ".", check=False).split():
        name = xdo("getwindowname", wid, check=False).strip()
        geo = xdo("getwindowgeometry", "--shell", wid, check=False)
        g = dict(l.split("=", 1) for l in geo.split() if "=" in l)
        try:
            out.append((wid, name, int(g["X"]), int(g["Y"]), int(g["WIDTH"]), int(g["HEIGHT"])))
        except KeyError:
            pass
    return out


def check(what, good, detail=""):
    results.append((what, bool(good), detail))
    print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
    return good


def ocr_words(region=None, scale=3, psm="11"):
    """The words on screen as a user reads them (tesseract): [(line key, word, x, y, w, h)] in screen pixels."""
    import tempfile
    from PIL import Image
    tmp = tempfile.mkdtemp()
    path = shot(tmp, "ocr", crop=region)
    from PIL import ImageOps
    img = ImageOps.autocontrast(ImageOps.invert(Image.open(path).convert("L")))  # (light text on a dark theme: dark on light)
    img = img.resize((img.width * scale, img.height * scale), Image.LANCZOS)
    img.save(path)
    tsv = subprocess.run(["tesseract", path, "-", "--psm", psm, "tsv"], capture_output=True, text=True, timeout=120).stdout
    words = []
    for row in tsv.splitlines()[1:]:
        f = row.split("\t")
        if len(f) < 12 or not f[11].strip() or float(f[10]) < 0:
            continue
        x, y, w, h = (int(v) / scale for v in f[6:10])
        if region:
            x += region["x"]; y += region["y"]
        words.append(((f[2], f[3], f[4]), f[11], x, y, w, h))
    return words


def ocr_lines(region=None, scale=3, psm="11"):
    """[(text, x, y, w, h, words)] per line of text tesseract saw, top to bottom."""
    lines = {}
    for key, word, x, y, w, h in ocr_words(region, scale, psm):
        lines.setdefault(key, []).append((x, y, w, h, word))
    out = []
    for ws in lines.values():
        ws.sort()
        x0 = min(v[0] for v in ws); y0 = min(v[1] for v in ws)
        x1 = max(v[0] + v[2] for v in ws); y1 = max(v[1] + v[3] for v in ws)
        out.append((" ".join(v[4] for v in ws), x0, y0, x1 - x0, y1 - y0, ws))
    out.sort(key=lambda l: (l[2], l[1]))
    return [l[:5] for l in out] if False else out


def find_text(text, region=None, tries=3, last=False):
    """Where a text is on screen (upper and lower case alike): (x, y) of the centre of its words, or None. A line that
    starts with it wins; `last`: the lowest such line (e.g. a list's row under a search field holding the same words)."""
    want = text.lower().split()
    for attempt in range(tries):
        hits = []
        for t, x, y, w, h, ws in ocr_lines(region, psm="11" if attempt % 2 == 0 else "4"):
            words = [v[4].lower() for v in ws]
            for i in range(len(words) - len(want) + 1):
                if all(words[i + k].startswith(want[k]) if k == len(want) - 1 else words[i + k] == want[k] for k in range(len(want))):
                    part = ws[i:i + len(want)]
                    cx = (part[0][0] + part[-1][0] + part[-1][2]) / 2
                    cy = sum(v[1] + v[3] / 2 for v in part) / len(part)
                    hits.append((i != 0, -cy if last else cy, cx))
                    break
        if hits:
            hits.sort()
            return hits[0][2], -hits[0][1] if last else hits[0][1]
        time.sleep(0.7)
    return None
