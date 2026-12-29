#!/usr/bin/env python3
"""tweakname193d.py <name> <app> <folder> <lang>: the Last tweaked read-out after a real drag on Facet EQ's band 1 Attack (tweakname193d.sh),
from deadclipsreal193d.py (wip/193d-deadclips f0bfc80ebc); here only its language path is used: the read-out's picture and words.

From deadclipsreal193d.py: round 193d's Facet EQ menus, by a user's own input (deadclipsreal193d.sh).

Set-up (files and --demo operations, none of them the action under test): a fresh profile, a project with Facet EQ in
insert 1, slot 0 (its band 1 a dynamic bell with the Free side chain, so the band's panel shows Gain, Attack, Release and
SC Low), the editor opened (ui.editor) and moved (ui.place). Where the controls are: the band panel's shape menu
(ui.find, the editor's cell row 2) and the panel's layout from there, checked by OCR of each control's own caption.

The action under test is real X input from outside the process (xdotool): a right click on each control, the menu's picture
(import), the menu found as the new X window that opened (xwininfo), its entries read by OCR (tesseract), Escape to close it.
Then a drag on band 1's Attack and the key bound to "automation.lastTweaked" (keys.json: it has no default key), and the
hint bar read by OCR. Writes <folder>/result.json and the pictures."""
import difflib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))
from remote_control import Client  # noqa: E402

from PIL import Image, ImageOps  # noqa: E402

ENTRIES = ["Edit events in the pattern", "Edit events in new window", "Create automation clip", "Link to internal controller",
           "Modulate with"]
KEY = "ctrl+shift+F6"  # (bound in keys.json below: "Ctrl+Shift+F6" is free in LYNX's map and in openbox's)
name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
lang = sys.argv[4] if len(sys.argv) > 4 else ""  # (another language: the hint bar's picture only, no menus)
folder.mkdir(parents=True, exist_ok=True)
log_lines = []


def say(*parts):
    line = " ".join(str(p) for p in parts)
    print(f"[{name}] {line}", flush=True)
    log_lines.append(line)


def run(*args, check=False, text=True):
    return subprocess.run([str(a) for a in args], capture_output=True, text=text, check=check)


def xdo(*args):
    r = run("xdotool", *args)
    if r.returncode != 0:
        say("xdotool", *args, "failed:", r.stderr.strip())
    return r.stdout.strip()


def shot(path):
    run("import", "-window", "root", path, check=True)
    return Image.open(path).convert("RGB")


def norm(s):
    return re.sub(r"[^a-z]", "", s.lower())


def ocr(img, psm=6):
    """the text of a picture: grey, inverted when dark (LYNX's menus are light text on dark), 3x, tesseract"""
    g = ImageOps.grayscale(img)
    if sum(g.resize((1, 1), Image.BILINEAR).getdata()) < 128:
        g = ImageOps.invert(g)
    g = ImageOps.autocontrast(g).resize((g.width * 3, g.height * 3), Image.LANCZOS)
    tmp = folder / "ocr-tmp.png"
    g.save(tmp)
    r = run("tesseract", tmp, "stdout", "--psm", str(psm))
    return r.stdout


def has_entry(lines, entry):
    """an entry among OCR lines: the line (or its start) close to the entry's letters; 0.88 forgives a letter or two"""
    want = norm(entry)
    best = 0.0
    for line in lines:
        got = norm(line)
        if not got:
            continue
        for cand in (got, got[:len(want)], got[:len(want) + 2]):
            best = max(best, difflib.SequenceMatcher(None, want, cand).ratio())
        if want in got:
            best = 1.0
    return best >= 0.88, round(best, 2)  # (look-alikes that stay: "Link to controller..." 0.80, "Edit automation clip..." 0.84)


def windows():
    """X's top-level windows that are showing: {id: (x, y, w, h)} (a popup menu is one of them, outside any frame)"""
    out = run("xwininfo", "-root", "-children").stdout
    found = {}
    for m in re.finditer(r"^\s+(0x[0-9a-f]+) .*?\s(\d+)x(\d+)\+(-?\d+)\+(-?\d+)\s", out, re.M):
        wid = m.group(1)
        info = run("xwininfo", "-id", wid).stdout
        if "IsViewable" in info:
            ax = re.search(r"Absolute upper-left X:\s+(-?\d+)", info)
            ay = re.search(r"Absolute upper-left Y:\s+(-?\d+)", info)
            found[wid] = (int(ax.group(1)) if ax else int(m.group(4)), int(ay.group(1)) if ay else int(m.group(5)),
                          int(m.group(2)), int(m.group(3)))
    return found


def window_geometry(pattern):
    ids = [w for w in xdo("search", "--onlyvisible", "--name", pattern).split() if w]
    res = []
    for w in ids:
        g = run("xdotool", "getwindowgeometry", "--shell", w).stdout
        vals = dict(line.split("=", 1) for line in g.splitlines() if "=" in line)
        res.append((w, run("xdotool", "getwindowname", w).stdout.strip(), vals.get("X"), vals.get("Y"), vals.get("WIDTH"), vals.get("HEIGHT")))
    return res



def ocr_lines(img):
    """the lines of a menu's picture with where they are: [(text, (x0, y0, x1, y1) in the picture, brightness)]"""
    g = ImageOps.grayscale(img)
    inv = ImageOps.autocontrast(ImageOps.invert(g)).resize((g.width * 3, g.height * 3), Image.LANCZOS)
    tmp = folder / "ocr-tmp.png"
    inv.save(tmp)
    out = run("tesseract", tmp, "stdout", "--psm", "6", "tsv").stdout
    lines = {}
    for row in out.splitlines()[1:]:
        c = row.split("\t")
        if len(c) < 12 or not c[11].strip():
            continue
        key = (c[2], c[3], c[4])
        x, y, w_, h_ = (int(v) // 3 for v in c[6:10])
        t, b = lines.get(key, ("", None))
        box = (x, y, x + w_, y + h_) if b is None else (min(b[0], x), min(b[1], y), max(b[2], x + w_), max(b[3], y + h_))
        lines[key] = ((t + " " + c[11]).strip(), box)
    res = []
    for t, b in lines.values():
        px = sorted(g.crop(b).getdata()) if b[2] > b[0] and b[3] > b[1] else [0]
        res.append((t, b, px[int(len(px) * 0.97)]))  # (the text's own light: about 225 enabled, about 120 greyed)
    return sorted(res, key=lambda r: r[1][1])


def ocr_words(img):
    """the words of a picture with their boxes: [(word, (x0, y0, x1, y1))]"""
    g = ImageOps.autocontrast(ImageOps.invert(ImageOps.grayscale(img))).resize((img.width * 3, img.height * 3), Image.LANCZOS)
    tmp = folder / "ocr-tmp.png"
    g.save(tmp)
    res = []
    for row in run("tesseract", tmp, "stdout", "--psm", "11", "tsv").stdout.splitlines()[1:]:
        c = row.split("\t")
        if len(c) >= 12 and c[11].strip():
            x, y, w_, h_ = (int(v) // 3 for v in c[6:10])
            res.append((c[11], (x, y, x + w_, y + h_)))
    return res


def open_menu(ctl, tag):
    """a real right click on a control; the menu's new X window, its picture and its lines"""
    cx, cy = targets[ctl]
    xdo("mousemove", cx, cy)
    time.sleep(0.8)
    before = windows()
    xdo("click", 3)
    time.sleep(1.5)
    new = {k: v for k, v in windows().items() if (k not in before or before[k] != v) and v[2] > 40 and v[3] > 40}
    img = shot(folder / f"{tag}.png")
    if not new:
        say(f"{tag}: no menu window opened")
        return None
    x0, y0 = min(v[0] for v in new.values()), min(v[1] for v in new.values())
    x1, y1 = max(v[0] + v[2] for v in new.values()), max(v[1] + v[3] for v in new.values())
    crop = img.crop((x0, y0, x1, y1))
    crop.save(folder / f"{tag}-crop.png")
    return {"origin": (x0, y0), "lines": ocr_lines(crop), "windows": set(new)}


def click_entry(menu, entry, tag):
    """a real left click on a menu's entry found by its words; (found, enabled)"""
    best = None
    for t, b, light in menu["lines"]:
        r = difflib.SequenceMatcher(None, norm(entry), norm(t)[:len(norm(entry)) + 2]).ratio()
        if best is None or r > best[0]:
            best = (r, t, b, light)
    if best is None or best[0] < 0.85:
        say(f"{tag}: no line reads {entry!r}; the menu: {[l[0] for l in menu['lines']]}")
        xdo("key", "Escape")
        time.sleep(0.8)
        return False, None
    r, t, b, light = best
    enabled = light >= 170
    x, y = menu["origin"][0] + (b[0] + b[2]) // 2, menu["origin"][1] + (b[1] + b[3]) // 2
    say(f"{tag}: entry {t!r} at {x},{y}, text light {light} -> {'enabled' if enabled else 'greyed'}; real click")
    xdo("mousemove", x, y)
    time.sleep(0.4)
    xdo("click", 1)
    time.sleep(1.2)
    if any(k in windows() for k in menu["windows"]):  # (a greyed entry leaves the menu open)
        xdo("key", "Escape")
        time.sleep(0.8)
    return True, enabled


def song_now():
    doc = json.loads(client.read_project()[0])
    fxp = doc["mixer"][1]["effects"][0]["params"]
    att = fxp[150] if len(fxp) > 150 else 0.0
    inits = [v for v in doc.get("initialValues", []) if isinstance(v, list) and len(v) == 5 and v[1:4] == [1, 0, 150]]
    links = [l for l in doc.get("midiLinks", []) if "150" in json.dumps(l)]
    return round(att, 4), inits, links, doc


def knob(tag):
    x, y, wd, ht = result["controls"]["Attack"]["rect"]
    shot(folder / "knob-tmp.png").crop((x - 4, y - 4, x + wd + 4, y + ht + 4)).save(folder / f"{tag}.png")


def inject_cc(cc, values):
    return client.call("midi.input", {"events": [{"type": "cc", "cc": cc, "value": v, "at": 0.15 * i} for i, v in enumerate(values)]})


def entries_part():
    facts = result.setdefault("entries", {})
    cx, cy = targets["Attack"]
    # 1. Init song with this position
    a0, inits, _, _ = song_now()
    menu = open_menu("Attack", "a-init-menu")
    found, enabled = click_entry(menu, "Init song with this position", "Init song") if menu else (False, None)
    a1, inits, _, _ = song_now()
    say(f"Init song: Attack stored {a0}; initial values for it after the click: {inits}")
    xdo("mousemove", cx, cy); time.sleep(0.4); xdo("mousedown", 1)
    for k in range(1, 7):
        time.sleep(0.05); xdo("mousemove", cx, cy - 7 * k)
    xdo("mouseup", 1); time.sleep(0.8)
    a2, _, _, _ = song_now()
    knob("a-init-knob-moved")
    xdo("key", "space"); time.sleep(1.5)  # (Play and Stop: the song starts from its initial values)
    try:
        client.read_project()
        playing = False
    except RuntimeError as e:  # (the project is not read while the song plays: that says it plays)
        playing = "busy" in str(e).lower() or "playback" in str(e).lower()
    xdo("key", "space"); time.sleep(1.0)
    say(f"Init song: Space pressed: the song {'played' if playing else 'did NOT play'}")
    a3, _, _, doc = song_now()
    knob("a-init-knob-after-play")
    reset = bool(inits) and abs(a3 - inits[0][4]) < 0.002 and abs(a2 - a3) > 0.002
    say(f"Init song: moved to {a2}; after Play / Stop (mode {doc.get('mode')}) {a3} -> {'back to the initial value' if reset else 'NOT reset'}")
    facts["Init song with this position"] = {"found": found, "enabled": enabled, "written": bool(inits), "before": a0, "moved": a2, "afterPlay": a3, "played": playing, "resetAtPlay": reset}
    # 2. Delete initial value
    menu = open_menu("Attack", "a-delete-menu")
    found, enabled = click_entry(menu, "Delete initial value", "Delete initial value") if menu else (False, None)
    _, inits2, _, _ = song_now()
    say(f"Delete initial value: initial values for Attack after the click: {inits2}")
    facts["Delete initial value"] = {"found": found, "enabled": enabled, "before": bool(inits), "after": bool(inits2)}
    # 3. Link to controller...: its dialog, a controller moved (the --demo midi.input op: the runner has no MIDI device), Accept
    menu = open_menu("Attack", "a-link-menu")
    before = windows()
    found, enabled = click_entry(menu, "Link to controller...", "Link to controller") if menu else (False, None)
    time.sleep(1.0)
    dialog = {k: v for k, v in windows().items() if k not in before and v[2] > 100 and v[3] > 100}
    img = shot(folder / "a-link-dialog.png")
    words = ""
    accepted = False
    if dialog:
        x0, y0 = min(v[0] for v in dialog.values()), min(v[1] for v in dialog.values())
        x1, y1 = max(v[0] + v[2] for v in dialog.values()), max(v[1] + v[3] for v in dialog.values())
        crop = img.crop((x0, y0, x1, y1))
        crop.save(folder / "a-link-dialog-crop.png")
        words = " ".join(ocr(crop, 6).split())
        say(f"Link to controller: a window opened at {x0},{y0} {x1 - x0}x{y1 - y0}: {words[:300]!r}")
        say("Link to controller: midi.input CC 21 = 100, 110, 120 (no MIDI device on the runner):", inject_cc(21, [100, 110, 120]))
        time.sleep(1.5)
        img = shot(folder / "a-link-dialog-detected.png")
        crop = img.crop((x0, y0, x1, y1))
        crop.save(folder / "a-link-dialog-detected-crop.png")
        acc = [wd for wd in ocr_words(crop) if norm(wd[0]) == "accept"]
        if not acc:  # (the button row alone: the dialog's lower edge, light words on dark buttons)
            low = crop.crop((0, max(0, crop.height - 90), crop.width, crop.height))
            acc = [(t, (b[0], b[1] + crop.height - low.height, b[2], b[3] + crop.height - low.height))
                   for t, b in ocr_words(low) if norm(t) == "accept"]
        if not acc:  # (OCR has not read the button row in two runs: the dialog's lower right button, where its picture shows Accept)
            acc = [("Accept (by place: the dialog's lower right button)", (crop.width - 110, crop.height - 46, crop.width - 10, crop.height - 10))]
        if acc:
            t, b = acc[-1]
            ax, ay = x0 + (b[0] + b[2]) // 2, y0 + (b[1] + b[3]) // 2
            say(f"Link to controller: real click on {t!r} at {ax},{ay}")
            xdo("mousemove", ax, ay); time.sleep(0.4); xdo("click", 1); time.sleep(1.5)
            accepted = not any(k in windows() for k in dialog)
        else:
            say("Link to controller: no Accept read:", [l[0] for l in ocr_lines(crop)])
        if any(k in windows() for k in dialog):
            say("Link to controller: the dialog is still open")
    else:
        say("Link to controller: no window opened")
    b4, _, links, _ = song_now()
    say("Link to controller: midi.input CC 21 = 20:", inject_cc(21, [20]))
    time.sleep(1.2)
    b5, _, links, _ = song_now()
    knob("a-link-knob")
    say(f"Link to controller: links to Attack {links}; Attack {b4} -> {b5} after CC 21 = 20")
    facts["Link to controller..."] = {"found": found, "enabled": enabled, "dialog": bool(dialog), "accepted": accepted, "links": links, "before": b4, "after": b5,
                                      "moved": abs(b5 - b4) > 0.002}
    # 4. Quick link: move a knob on the controller (LYNX)
    menu = open_menu("Attack", "a-quick-menu")
    found, enabled = click_entry(menu, "Quick link: move a knob on the controller (LYNX)", "Quick link") if menu else (False, None)
    bar = shot(folder / "a-quick-armed.png").crop((w["screen"]["x"], w["screen"]["y"] + 25, w["screen"]["x"] + 700, w["screen"]["y"] + 80))
    bar.save(folder / "a-quick-armed-bar.png")
    say("Quick link: hint bar after the click:", repr(" ".join(ocr(bar, 6).split())))
    say("Quick link: midi.input CC 22 = 90:", inject_cc(22, [90]))
    time.sleep(1.2)
    c0, _, _, _ = song_now()
    inject_cc(22, [10])
    time.sleep(1.2)
    c1, _, links, _ = song_now()
    knob("a-quick-knob")
    say(f"Quick link: links to Attack {links}; Attack {c0} -> {c1} after CC 22 = 10")
    facts["Quick link"] = {"found": found, "enabled": enabled, "links": links, "before": c0, "after": c1, "moved": abs(c1 - c0) > 0.002}

# --- the profile: a user who has answered the first start; the key for the last tweaked control's automation --------------
profile = folder / "profile"
settings = profile / "LYNX"
settings.mkdir(parents=True, exist_ok=True)
(folder / "home/.config").mkdir(parents=True, exist_ok=True)
(settings / "setup-done.txt").write_text("")
(settings / "onboarding.txt").write_text("choice=skip\npending=0\n")
(settings / "updates.txt").write_text("automatic=0\n")
(settings / "ui-options.txt").write_text("startPage=0\n")
(settings / "keys.json").write_text('{\n  "$keymap": "2",\n  "automation.lastTweaked": ["Ctrl+Shift+F6"]\n}\n')
start = folder / "start.lynx"
start.write_text(json.dumps({"format": "lynx-project", "version": 1, "bpm": 120,
                             "mixer": [{"name": "Master"}, {"name": "Insert 1", "effects": [{"kind": "facetEq"}]}]}))
discovery = profile / "control/connection.json"
env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), HOME=str(folder / "home"), XDG_CONFIG_HOME=str(folder / "home/.config"),
           LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(discovery), LYNX_OFFLINE="1", LYNX_NO_FL="1")
appout = open(folder / "app.log", "wb")
proc = subprocess.Popen([app, "--demo"] + (["--lang", lang] if lang else []), env=env, stdin=subprocess.DEVNULL, stdout=appout, stderr=subprocess.STDOUT, cwd=str(folder))
result = {"name": name, "controls": {}, "lastTweaked": None, "setup": [], "errors": []}
client = None


# (round 193d: LYNX_UI_SCALE=200 for the 200 % pictures) LYNX answers where its controls are in its own points; the screen and
# xdotool are in pixels, F times as many. 1 at 100 %.
F = int(os.environ.get("LYNX_UI_SCALE", "100") or 100) / 100.0
S = lambda v: int(round(v * F))  # noqa: E731


def scaled(v):
    if F == 1.0:
        return v
    if isinstance(v, dict):
        return {k: (S(x) if k in ("x", "y", "width", "height") and isinstance(x, (int, float)) else scaled(x)) for k, x in v.items()}
    if isinstance(v, list):
        return [scaled(x) for x in v]
    return v


def call(op, args=None):
    r = scaled(client.call(op, args or {}))
    result["setup"].append({"op": op, "args": args or {}})
    return r


try:
    deadline = time.time() + 120
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"LYNX ended at the start (exit {proc.returncode})")
        if discovery.exists():
            try:
                client = Client(discovery)
                client.call("ui.window")
                break
            except Exception:  # (not ready yet)
                client = None
        time.sleep(0.5)
    if client is None:
        raise RuntimeError("no Remote Control answer in 120 s")
    time.sleep(3)

    # the project with the band's state, written from LYNX's own reading of the first one (every other value its default)
    call("ui.open", {"file": str(start)})  # (a file after --demo on the command line is not opened)
    time.sleep(3)
    document, _ = client.read_project()
    (folder / "start-read.json").write_bytes(document)
    project = json.loads(document)
    say("project read back: bpm", project.get("bpm"), "mixer tracks", len(project.get("mixer", [])),
        "insert 1 effects", [e.get("kind") for e in project["mixer"][1].get("effects", [])] if len(project.get("mixer", [])) > 1 else None)
    fx = project["mixer"][1]["effects"][0]
    assert fx["kind"] == "facetEq", fx.get("kind")
    p = list(fx["params"])
    p += [0.0] * max(0, 167 - len(p))
    p[0] = 1 / 8                                   # band 1: Bell (facet::shapeValue)
    p[1] = 0.575218                                # 1 kHz (hzValue: ln(100) / ln(3000))
    p[2] = 0.6                                     # +6 dB (gainValue)
    p[42] = 0.25                                   # range -15 dB (rangeValue): dynamic
    p[50] = 0.5                                    # threshold -40 dB
    p[64] = 0.0                                    # powered
    p[166] = 0.5                                   # side chain: Free filtering (sideChainValue (false, true))
    fx["params"] = p
    # an old project's slot: Facet EQ's engine revision 32, where a band's own attack, release and side chain are hidden
    # parameters that no clip moves (round 193d). (192c's Q23 makes them automatable from revision 33: a revision-33 row,
    # with all five automation entries on Attack, Release and SC Low, can go beside this one.)
    fx["engineRev"] = 32
    project["mode"] = "song"  # (Song mode: Play resets the song to its initial values, as FL does)
    facet_file = folder / "facet.lynx"
    facet_file.write_text(json.dumps(project))
    say("project: read", len(document), "bytes; facetEq with", len(p), "params ->", facet_file.name)
    call("ui.open", {"file": str(facet_file)})
    time.sleep(3)
    check_doc = json.loads(client.read_project()[0])
    q = check_doc["mixer"][1]["effects"][0]["params"]
    say("project reopened: band 1 shape/gain/range/side chain =", [round(q[i], 3) if i < len(q) else None for i in (0, 2, 42, 166)])

    w = call("ui.window")
    say("ui.window:", json.dumps(w))
    if w.get("layout") != "pattern":
        call("ui.layout", {"style": "pattern"})
        time.sleep(1)
    for g in window_geometry("LYNX SHARE"):
        say("main window by xdotool: id", g[0], repr(g[1]), "at", g[2], g[3], "size", g[4], "x", g[5])
    ed = call("ui.editor", {"insert": 1, "slot": 0})
    say("ui.editor:", json.dumps(ed))
    time.sleep(1.5)
    placed = call("ui.place", {"target": "editor", "x": int(1500 / F), "y": 60})
    say("ui.place:", json.dumps(placed))
    time.sleep(2)
    editor = call("ui.find", {"target": "facetEq"})["control"]["screen"]
    shape = call("ui.find", {"target": "facetEq", "cell": {"row": 2, "column": 0}})["control"]["screen"]
    say("facetEq component on screen:", editor, "band panel's shape menu:", shape)
    for g in window_geometry("Facet"):
        say("editor window by xdotool: id", g[0], repr(g[1]), "at", g[2], g[3], "size", g[4], "x", g[5])

    # where each control is: FacetEqEditor's band panel (shape menu at panel + (12, 30); FREQ, GAIN, the dynamics, the side chain)
    px, py = shape["x"] - S(12), shape["y"] - S(30)
    layout = {"Gain": (px + S(198), py + S(2), S(96), S(112), 2, "GAIN"), "Attack": (px + S(412), py + S(34), S(52), S(80), 150, "ATTACK"),
              "Release": (px + S(464), py + S(34), S(52), S(80), 158, "RELEASE"), "SC Low": (px + S(524), py + S(60), S(45), S(22), 174, "HZ")}
    picture = shot(folder / "editor.png")
    targets = {}
    for ctl, (x, y, wd, ht, param, caption) in layout.items():
        found = call("ui.find", {"target": f"param:insert.1.0.{param}"})
        src = "panel layout"
        if found.get("found"):
            s = found["control"]["screen"]
            x, y, wd, ht, src = s["x"], s["y"], s["width"], s["height"], "ui.find param"
        crop = picture.crop((x - 4, y - 4, x + wd + 4, y + ht + 4))
        crop.save(folder / f"control-{norm(ctl)}.png")
        read = " ".join(ocr(crop, 6).split())
        ok = norm(caption) in norm(read)
        cx, cy = x + wd // 2, y + ht // 2
        targets[ctl] = (cx, cy)
        say(f"{ctl}: param {param}: ui.find param: {'found' if found.get('found') else 'not found'}; rect {x},{y} {wd}x{ht} ({src});"
            f" click at {cx},{cy}; OCR of the control: {read!r} -> caption {caption} {'seen' if ok else 'NOT seen'}")
        result["controls"][ctl] = {"rect": [x, y, wd, ht], "click": [cx, cy], "caption": read, "captionSeen": ok, "source": src}

    # --- the action under test: a real right click on each control ----------------------------------------------------------
    for ctl in ([] if lang else ["Attack", "Release", "SC Low", "Gain"]):
        cx, cy = targets[ctl]
        xdo("mousemove", cx, cy)
        time.sleep(1.0)
        before = windows()
        shot(folder / f"before-{norm(ctl)}.png")
        xdo("click", 3)
        time.sleep(1.5)
        after = windows()
        img = shot(folder / f"menu-{norm(ctl)}.png")
        new = {k: v for k, v in after.items() if k not in before or before[k] != v}
        new = {k: v for k, v in new.items() if v[2] > 40 and v[3] > 40}
        if new:
            x0 = min(v[0] for v in new.values()); y0 = min(v[1] for v in new.values())
            x1 = max(v[0] + v[2] for v in new.values()); y1 = max(v[1] + v[3] for v in new.values())
            how = f"new X window(s) {sorted(new)}"
        else:  # (no window of its own: the region around the click)
            x0, y0, x1, y1 = max(0, cx - 700), max(0, cy - 900), min(img.width, cx + 700), min(img.height, cy + 900)
            how = "no new X window: the area around the click"
        menu = img.crop((x0, y0, x1, y1))
        menu.save(folder / f"menu-{norm(ctl)}-crop.png")
        text = ocr(menu, 6)
        (folder / f"menu-{norm(ctl)}.txt").write_text(text)
        lines = [l for l in text.splitlines() if l.strip()]
        seen = {e: has_entry(lines, e) for e in ENTRIES}
        say(f"{ctl}: menu at {x0},{y0} {x1 - x0}x{y1 - y0} ({how}); {len(lines)} OCR lines")
        for l in lines:
            say("    |", l)
        say(f"{ctl}: entries:", "; ".join(f"{e}={'yes' if v[0] else 'no'}({v[1]})" for e, v in seen.items()))
        result["controls"][ctl].update({"menuArea": [x0, y0, x1 - x0, y1 - y0], "menuFoundBy": how, "ocr": lines,
                                        "entries": {e: v[0] for e, v in seen.items()}, "scores": {e: v[1] for e, v in seen.items()}})
        xdo("key", "Escape")
        time.sleep(1.0)
        left = {k for k in new if k in windows()}
        if left:
            say(f"{ctl}: the menu is still open after Escape; Escape again")
            xdo("key", "Escape")
            time.sleep(1.0)
            left = {k for k in new if k in windows()}
        result["controls"][ctl]["closedByEscape"] = not left
        still = client.call("ui.find", {"target": "facetEq"})
        if not still.get("found"):
            result["errors"].append(f"the editor is gone after {ctl}'s menu")
            say("the editor is gone after", ctl)
            break

    # --- a real drag on band 1's Attack, then the key of "Automation for last tweaked parameter" ----------------------------
    if "Attack" in targets and client.call("ui.find", {"target": "facetEq"}).get("found"):
        cx, cy = targets["Attack"]
        xdo("mousemove", cx, cy)
        time.sleep(0.5)
        xdo("mousedown", 1)
        for k in range(1, 9):
            time.sleep(0.05)
            xdo("mousemove", cx, cy - S(6) * k)
        xdo("mouseup", 1)
        time.sleep(0.8)
        img0 = shot(folder / "dragged.png")
        # (tweakname193d) the Last tweaked read-out: the hint row's right part (the toolbar's left end, under the menu bar)
        wx0, wy0 = w["screen"]["x"], w["screen"]["y"]
        ro = img0.crop((wx0, wy0 + S(25), wx0 + S(700), wy0 + S(80)))
        ro.save(folder / "readout.png")
        langs = {"ru": "rus+eng"}.get(lang, "eng")
        g = ImageOps.grayscale(ro)
        g = ImageOps.autocontrast(ImageOps.invert(g)).resize((g.width * 4, g.height * 4), Image.LANCZOS)
        g.save(folder / "readout-ocr.png")  # (4x: at 3x "1 Attack" beside the caption was missed in Indonesian, run 52419162032)
        result["readout"] = " ".join(run("tesseract", folder / "readout-ocr.png", "stdout", "-l", langs, "--psm", "6").stdout.split())
        say("Last tweaked read-out reads:", repr(result["readout"]))
        tries = []
        clips = lambda: len(json.loads(client.read_project()[0]).get("automations") or [])  # noqa: E731
        clips_before = clips()
        for attempt in ("the editor window has the focus", "the main window activated"):
            if attempt.startswith("the main"):
                main = [g[0] for g in window_geometry("LYNX SHARE")]
                if main:
                    xdo("windowactivate", "--sync", main[-1])
                    time.sleep(0.5)
            xdo("key", KEY)
            time.sleep(0.7)
            img = shot(folder / f"hint-{len(tries) + 1}.png")
            # the hint bar: the main window's top left, under the menu bar (its own words, as a user reads them). Up to
            # 1c3dba5fa4 the reason sat in the bar's value pill, a third of the bar wide, cut to "not for this ..."; now it
            # is in the hint's text and has to be read whole
            wx, wy = w["screen"]["x"], w["screen"]["y"]
            bar = img.crop((wx, wy + 25, wx + 700, wy + 80))
            bar.save(folder / f"hintbar-{len(tries) + 1}.png")
            text = ocr(bar, 6)
            (folder / f"hint-{len(tries) + 1}.txt").write_text(text)
            flat = " ".join(text.split())  # (the bar's two lines and the LAST TWEAKED box beside them come out interleaved)
            made = clips() - clips_before
            said = "notforthis" in norm(flat)
            tries.append({"attempt": attempt, "hint": flat, "automationHint": "automationforlast" in norm(flat) and "tweakedparameter" in norm(flat), "notForThisControl": said, "wholeReason": "notforthiscontrol" in norm(flat),
                          "picture": f"hint-{len(tries) + 1}.png", "bar": f"hintbar-{len(tries) + 1}.png", "clipsMade": made})
            say(f"key {KEY} ({attempt}): hint bar reads: {flat!r}; 'not for this' {'seen' if said else 'not seen'}; automation clips made: {made}")
            m = tries[-1]["automationHint"]
            if m or tries[-1]["notForThisControl"] or made:
                break
        result["lastTweaked"] = tries
        result["automationsAfterKey"] = tries[-1]["clipsMade"] if tries else None

    # --- round 193d (a): the other entries of a control no clip moves (band 1 Attack), each by a real click on it ----------
    if not lang and "Attack" in targets and client.call("ui.find", {"target": "facetEq"}).get("found"):
        entries_part()
except Exception as e:  # noqa: BLE001
    import traceback
    result["errors"].append(f"{type(e).__name__}: {e}")
    say("ERROR", type(e).__name__, e, traceback.format_exc())
finally:
    try:
        shot(folder / "end.png")
    except Exception:  # noqa: BLE001
        pass
    proc.terminate()
    try:
        proc.wait(10)
    except subprocess.TimeoutExpired:
        proc.kill()
    (folder / "result.json").write_text(json.dumps(result, indent=1))
    (folder / "log.txt").write_text("\n".join(log_lines) + "\n")
