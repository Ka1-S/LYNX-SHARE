#!/usr/bin/env python3
"""Round 192f: an export that can not be written whole, from the real Export window (xdotool: Ctrl+R, a click on Export..., the
path typed into the file dialog, Return). --demo only reads where the controls are and what the window says.
    cutoffui192f.py <shots folder> <target file> <case>    LYNX runs already, with the project and the saved settings of <case>
<case>: "aiff4g" (an AIFF longer than 4 GB: JUCE's writer stops at 4 GB) or "full" (a WAV onto a nearly full disk).
The target holds an older file. Green: LYNX says the file could not be written, and the older file is still there, byte for byte.
"ok" / "FAIL" lines, exit 1 with a FAIL."""
import re
import hashlib, shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

bad = 0


def main(shots, target, case):
    import remote_control as rc
    shots, target = Path(shots), Path(target)
    shots.mkdir(parents=True, exist_ok=True)
    older = hashlib.sha256(target.read_bytes()).hexdigest()

    def call(op, _tries=12, **args):
        last = None
        for _ in range(_tries):
            try:
                return rc.Client(rc.default_discovery()).call(op, args)
            except Exception as e:
                last = e; time.sleep(0.5)
        return {"error": repr(last)}

    def check(what, good, detail=""):
        global bad
        print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
        bad += not good
        return good

    def shot(name):
        time.sleep(0.3)
        if shutil.which("import"):
            subprocess.run(["import", "-window", "root", str(shots / (name + ".png"))], stdin=subprocess.DEVNULL, check=False)

    xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=True, timeout=20)

    def find(target_id, tries=2):
        f = call("ui.find", tries, target=target_id)
        return f.get("control") if isinstance(f, dict) and f.get("found") else None

    def wait_for(target_id, seconds=15):
        for _ in range(int(seconds * 2)):
            c = find(target_id, 1)
            if c:
                return c
            time.sleep(0.5)
        return None

    def click(control):
        r = control["screen"]
        xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2); time.sleep(0.3); xdo("click", 1); time.sleep(0.8)

    call("status", 120)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.8)
    if case == "aiff4g":  # (Ctrl+R is FL's "Export WAV"; an AIFF is File > Export > AIFF file...)
        f = find("menu:File")
        if not check("the menu bar has File", f is not None):
            return
        click(f)
        e = wait_for("menu:Export", 5)
        if not check("File has Export", e is not None):
            return
        click(e)
        a = wait_for("menu:AIFF file...", 5)
        if not check("Export has AIFF file...", a is not None):
            return
        click(a)
    else:
        xdo("key", "ctrl+r")
    panel = None
    for _ in range(30):
        time.sleep(0.5)
        panel = find("export.window", 1)
        if panel:
            break
    shot(f"{case}-1-window")
    if not check("the Export window opens" + (" for AIFF" if case == "aiff4g" else " (Ctrl+R)"), panel is not None):
        return
    summary = find("export.summary")
    print("     the window says: " + (summary or {}).get("text", "?").replace("\n", " | ")[:300])
    # the song was opened (not the start-up song): its total time
    said = re.search(r"Total time: ([\d:]+)", (summary or {}).get("text", ""))
    seconds = 0
    for part in (said[1].split(":") if said else []):
        seconds = seconds * 60 + int(part or 0)
    if not check("the window renders the whole song", seconds >= ((63.0 if case == "aiff4g" else 6.0) - 1) * 60, f"{seconds} s"):
        return
    start = find("export.start")
    if not check("its Export... button is there", start is not None):
        return
    def windows():
        out = {}
        for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "."], capture_output=True, text=True, timeout=20).stdout.split():
            out[w] = subprocess.run(["xdotool", "getwindowname", w], capture_output=True, text=True, timeout=20).stdout.strip()
        return out

    open_before = windows()
    click(start)
    time.sleep(1.5)
    shot(f"{case}-2-dialog")
    dialog = [w for w in windows() if w not in open_before]
    print("     the dialog: " + ", ".join(windows().get(w, "?") for w in dialog))
    # the file dialog's name field has the keys: Return takes a typed path (its folder and name), a second Return the file
    # the name field first (a click on it: the dialog opens with the keys on its file list, where Ctrl+A and the typed
    # path went before and the first Return opened a folder)
    field = find("row:file:", 3)
    check("the file dialog has its file: field", field is not None)
    if field:
        click(field)
    xdo("key", "ctrl+a"); xdo("type", "--delay", "20", str(target)); time.sleep(0.4); xdo("key", "Return"); time.sleep(1.2)
    if dialog and any(w in windows() for w in dialog):
        xdo("key", "Return"); time.sleep(1.5)
    shot(f"{case}-3-typed")
    # "replace the file?" (the older file is there on purpose)
    asked = [n for w, n in windows().items() if w not in open_before and w not in dialog]
    for answer in ("Replace", "Overwrite", "Yes"):
        b = find(answer, 1)
        if b and b.get("kind") == "button":
            print(f"     the dialog asks ({', '.join(asked)}); clicked {answer!r}")
            click(b)
            break
    else:
        if any(k in n.lower() for n in asked for k in ("exist", "replace", "overwrite")):
            print(f"     a box is open ({', '.join(asked)}) without a Replace button: Return")
            xdo("key", "Return"); time.sleep(1.0)
    check("the file dialog is closed", not any(w in windows() for w in dialog))
    # the render: until the Export window is gone and its progress window ("Exporting audio...") too, at most 25 minutes
    began = time.time()
    while time.time() - began < 1500:
        time.sleep(5)
        busy = any(n.lower().startswith(("exporting", "rendering")) for n in windows().values())
        if not busy and find("export.window", 1) is None and find("export.cancel", 1) is None:
            break
    time.sleep(3)
    shot(f"{case}-4-after")
    # what LYNX says: its message boxes are windows of their own, with the box's title as the window's name
    names = []
    for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "."], capture_output=True, text=True, timeout=20).stdout.split():
        n = subprocess.run(["xdotool", "getwindowname", w], capture_output=True, text=True, timeout=20).stdout.strip()
        if n and not n.startswith("LYNX SHARE"):
            names.append(n)
    told = any(n.lower().startswith(("could not export", "could not render", "the export could not be written")) for n in names)
    print(f"     after {time.time() - began:.0f} s; windows: " + " | ".join(names)[:400])
    now = hashlib.sha256(target.read_bytes()).hexdigest() if target.exists() else "gone"
    size = target.stat().st_size if target.exists() else -1
    check("LYNX says the file could not be written", told)
    check("the older file is still there, byte for byte", now == older, f"{size} bytes now")
    strays = [p.name for p in target.parent.iterdir() if p.name != target.name and p.suffix.lower() in (".aif", ".aiff", ".wav", ".tmp")]
    print("     other files there: " + (", ".join(strays) if strays else "none"))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
    sys.exit(1 if bad else 0)
