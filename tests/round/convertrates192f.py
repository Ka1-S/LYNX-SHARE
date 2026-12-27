#!/usr/bin/env python3
"""Round 192f (#577, #548): Convert audio files writes 352.8 and 384 kHz files, by real input (--demo only reads where the
controls are and what an open list holds).
    convertrates192f.py <shots folder> <source.wav>    LYNX runs already; <source.wav> a 48 kHz WAV in a folder of its own
Tools > Convert audio files... by real clicks of the X server on the menu bar and the menu; Add files..., the source's path typed
into the file dialog; the Sample rate box opened by a click, 384000 Hz clicked in its list; Convert clicked. The new file's rate,
length and pitch are read from the file itself. "ok" / "FAIL" lines, exit 1 with a FAIL."""
import math, shutil, struct, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

bad = 0


def wav_info(path):
    """(rate, channels, bits, frames, samples of channel 0 as floats) of a PCM / float WAV (RIFF or RF64)"""
    b = path.read_bytes()
    if b[:4] not in (b"RIFF", b"RF64") or b[8:12] != b"WAVE":
        return None
    p, fmt, data = 12, None, None
    while p + 8 <= len(b):
        tag, n = b[p:p + 4], struct.unpack_from("<I", b, p + 4)[0]
        if tag == b"data" and n == 0xFFFFFFFF:
            n = len(b) - p - 8
        if tag == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", b, p + 8)
        elif tag == b"data":
            data = b[p + 8:p + 8 + n]
        p += 8 + n + (n & 1)
    if fmt is None or data is None:
        return None
    kind, ch, rate, _, align, bits = fmt
    if kind == 0xFFFE:
        kind = struct.unpack_from("<H", b, b.find(b"fmt ") + 8 + 24)[0]
    frames = len(data) // align
    step, x = align, []
    for i in range(0, frames * step, step):
        s = data[i:i + bits // 8]
        if kind == 3 and bits == 32:
            x.append(struct.unpack("<f", s)[0])
        elif bits == 16:
            x.append(struct.unpack("<h", s)[0] / 32768.0)
        elif bits == 24:
            x.append(int.from_bytes(s, "little", signed=True) / 8388608.0)
        elif bits == 32:
            x.append(int.from_bytes(s, "little", signed=True) / 2147483648.0)
    return rate, ch, bits, frames, x


def pitch(x, rate):
    a, z = int(rate * 0.3), min(len(x), int(rate * 1.3))
    first = last = None; count = 0
    for i in range(max(1, a), z):
        if x[i - 1] < 0.0 <= x[i]:
            t = i - x[i] / (x[i] - x[i - 1])
            if first is None:
                first = t
            else:
                count += 1; last = t
    return count * rate / (last - first) if count else 0.0


def main(shots, source):
    import remote_control as rc
    shots, source = Path(shots), Path(source)
    shots.mkdir(parents=True, exist_ok=True)
    before = {p.name for p in source.parent.iterdir()}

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

    def find(target, tries=2):
        f = call("ui.find", tries, target=target)
        return f.get("control") if isinstance(f, dict) and f.get("found") else None

    def wait_for(target, seconds=15):
        for _ in range(int(seconds * 2)):
            c = find(target, 1)
            if c:
                return c
            time.sleep(0.5)
        return None

    def click(control):
        r = control["screen"]
        xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2); time.sleep(0.3); xdo("click", 1); time.sleep(0.8)

    def windows():
        out = {}
        for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "."], capture_output=True, text=True, timeout=20).stdout.split():
            out[w] = subprocess.run(["xdotool", "getwindowname", w], capture_output=True, text=True, timeout=20).stdout.strip()
        return out

    def add_by_path_box(path, before):
        """a multi-file dialog (Convert's Add files...): JUCE makes its file: field read-only there (canSelectMultipleItems),
        so the folder is typed into the dialog's folder box (left of its "up" button; Return), and the one file in that
        folder is double-clicked in the list (its first row, just below the folder box)"""
        dialog = [w for w in windows() if w not in before]
        print("     the dialog: " + ", ".join(windows().get(w, "?") for w in dialog))
        up = None
        for _ in range(6):
            up = find("text:up", 1)
            if up:
                break
            time.sleep(0.5)
        if not check("the file dialog has its up button (beside its folder box)", up is not None):
            return False
        r = up["screen"]
        y = r["y"] + r["height"] // 2
        xdo("mousemove", r["x"] - 150, y); time.sleep(0.3); xdo("click", 1); time.sleep(0.5)
        xdo("key", "ctrl+a"); xdo("type", "--delay", "20", str(Path(path).parent)); time.sleep(0.4); xdo("key", "Return"); time.sleep(1.5)
        xdo("mousemove", r["x"] - 300, r["y"] + r["height"] + 14); time.sleep(0.3)
        xdo("click", "--repeat", "2", "--delay", "120", "1"); time.sleep(1.5)
        return check("the file dialog is closed", not any(w in windows() for w in dialog))

    call("status", 120)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.8)
    tools = find("menu:Tools")
    if not check("the menu bar has Tools", tools is not None):
        return
    click(tools)
    item = wait_for("menu:Convert audio files...", 5)
    shot("convert-1-menu")
    if not check("Tools has Convert audio files...", item is not None):
        return
    click(item)
    panel = wait_for("convert.panel")
    shot("convert-2-window")
    if not check("the click opens the Convert audio files window", panel is not None):
        return
    # the source: Add files..., the folder typed into the dialog's folder box, the file double-clicked
    add = find("convert.addFiles")
    if not check("the window has Add files...", add is not None):
        return
    open_before = windows()
    click(add); time.sleep(1.5)
    added = add_by_path_box(source, open_before)
    shot("convert-3-added")
    if not added:
        return
    # the Sample rate box: a click opens its list, the list is read, 384000 Hz is clicked
    box = find("convert.rate")
    if not check("the window has its Sample rate box", box is not None, (box or {}).get("text")):
        return
    click(box); time.sleep(0.8)
    listed = {r: find(f"menu:{r} Hz", 1) is not None for r in (44100, 192000, 352800, 384000)}
    shot("convert-4-rates")
    print("     the open list: " + ", ".join(f"{r} {'yes' if v else 'no'}" for r, v in listed.items()))
    check("the list has 352800 Hz", listed[352800])
    check("the list has 384000 Hz", listed[384000])
    entry = find("menu:384000 Hz", 1)
    if entry is None:
        return
    click(entry)
    box = find("convert.rate")
    check("the box shows 384000 Hz", (box or {}).get("text") == "384000 Hz", (box or {}).get("text"))
    go = find("convert.go")
    if not check("the window has Convert", go is not None):
        return
    click(go)
    made = None
    for _ in range(120):
        time.sleep(0.5)
        new = [p for p in source.parent.iterdir() if p.name not in before and p.suffix.lower() == ".wav"]
        if new and new[0].stat().st_size > 0:
            size = new[0].stat().st_size; time.sleep(1.5)
            if new[0].stat().st_size == size:
                made = new[0]; break
    shot("convert-5-done")
    if not check("Convert writes a new file next to the source", made is not None):
        return
    info, src = wav_info(made), wav_info(source)
    if not check("the new file reads as a WAV", info is not None and src is not None):
        return
    rate, ch, bits, frames, x = info
    srate, _, _, sframes, sx = src
    seconds, sseconds = frames / rate, sframes / srate
    hz, shz = pitch(x, rate), pitch(sx, srate)
    print(f"     {made.name}: {rate} Hz, {ch} ch, {bits} bit, {seconds:.4f} s, tone {hz:.2f} Hz (source {srate} Hz, {sseconds:.4f} s, {shz:.2f} Hz)")
    check("its header says 384000 Hz", rate == 384000, rate)
    check("it is as long as the source", abs(seconds - sseconds) < 0.002, f"{seconds:.4f} s against {sseconds:.4f} s")
    check("its tone is the source's", abs(hz - shz) < 0.5, f"{hz:.2f} Hz against {shz:.2f} Hz")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
    sys.exit(1 if bad else 0)
