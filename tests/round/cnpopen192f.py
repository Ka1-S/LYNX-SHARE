#!/usr/bin/env python3
"""Round 192f (issue #545): a Cakewalk Next project opened the way a user opens it, and its song exported by real input.
    cnpopen192f.py write <folder>                       writes <folder>/Song/Song.cnp and <folder>/Song/Audio/*.wav
    cnpopen192f.py drive <shots folder> <target.wav> arg            LYNX runs already, opened with Song.cnp as its first argument
    cnpopen192f.py drive <shots folder> <target.wav> open <.cnp>    LYNX runs already without a project: File > Open... by real
                                                                     clicks, the .cnp's path typed into the file dialog
The project is this check's own (no tester's file): 90 BPM in 3/4 at 44.1 kHz, written in the block layout of Next 1.1;
  - "Lead": an audio clip of chirp.wav (a sine rising from 300 Hz by 100 Hz a second), seconds 1 to 3 of the file placed at
    bar 2 (2.0 s), with a 0.25 s fade-in;
  - "Low": a muted audio track with a 220 Hz tone over the whole song;
  - "Keys": a MIDI track with one note, written on all 16 MIDI channels (as Next writes them);
  - the Master and one bus.
The driver reads the opened song through --demo's project.read (tempo, meter, clips, notes), then exports it by real input
(Ctrl+R, a click on Export..., the path typed into the file dialog's name field) and reads the WAV: silence before 2.0 s, the
chirp at 400 Hz when it starts and 600 Hz when it ends at 4.0 s, the fade-in, nothing of the muted 220 Hz tone.
Red on a LYNX that can't open .cnp files. "ok" / "FAIL" lines, exit 1 with a FAIL."""
import json, math, re, shutil, struct, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

bad = 0
RATE = 44100


# ---- the project ----------------------------------------------------------------------------------------------------
def u(v, n): return int(v).to_bytes(n, "little", signed=False)
def f64(v): return struct.pack("<d", v)
def text(s):
    if not s:
        return u(0, 4)
    b = s.encode("utf-8") + b"\0"
    return u(len(b), 4) + b
def block(tag, version, content=b""): return u(14 + len(content), 8) + tag[::-1].encode("latin1") + u(version, 2) + content
def ticks(t): return block("time", 0, b"\x03" + struct.pack("<q", round(t * 1e6)))
def secs(s): return block("time", 0, b"\x02" + f64(s))
def ident(n): return "%032x" % n
ZEROS = "0" * 32


def trck(n, name, colour, parent=ZEROS):
    own = text(ident(n)) + text(parent) + text(colour) + text(name) + bytes(12)
    return block("trck", 1, block("trck", 0, own) + block("trck", 1, f64(1.0)))


def strip(volume, pan, mute):
    pin = u(3, 4) + block("rout", 1, block("rout", 0, u(0, 4) + text(ident(9000))) + block("rout", 1, text(ZEROS)))
    for v in (volume, pan, 1.0 if mute else 0.0, 1.0, 0.0, 0.0):
        pin += block("prmb", 0, f64(v) + u(1, 4))
    proc = text(ident(7000)) + text("Track: strip") + block("opin", 0, block("ppin", 0, pin))
    return block("atrs", 0, block("mixs", 0, block("proc", 0, proc)))


def regn(src, length, start, end, fade_in, fade_out):
    return block("regn", 0, src + length + ticks(start) + ticks(end) + b"\0" + fade_in + b"\0" + fade_out + ticks(start))


def clip_base(cid, file, name, region):
    own = text(ident(cid)) + u(0, 4) + text(file) + text(name) + ticks(15) + ticks(15) + bytes(6) + region
    return block("clip", 1, block("clip", 0, own) + block("clip", 1, b"\0"))


def audio_clip(cid, file, src, length, start, end, fade_in=0.0):
    return block("aclp", 0, clip_base(cid, file, file, regn(secs(src), secs(length), start, end, secs(fade_in), secs(0.0))) + f64(90.0))


def midi_clip(cid, notes, src, length, start, end):
    events = u(len(notes), 4)
    for on, off in notes:
        events += u(2, 4)
        for t, status, key, vel in (on, off):
            events += u(3, 4) + f64(t * 1e6) + bytes((status, key, vel))
    return block("mclp", 0, clip_base(cid, "", "Keys clip", regn(ticks(src), ticks(length), start, end, secs(0.0), secs(0.0))) + block("mdcl", 0, events))


def vclp(clips): return block("vclp", 0, u(len(clips), 4) + b"".join(clips))


def project():
    own = b"".join(text(ZEROS if i == 4 else ident(100 + i)) for i in range(5)) + u(1, 4) + u(1, 4) + u(0, 4)
    own += text("Song") + text("C:\\Users\\someone\\Cakewalk\\Next\\Projects\\Song\\Song.cnp") + u(0, 4) + text("") + bytes(12)
    own += text("Me") + text("Test") + bytes(24) + text("Bus 1 (Bus 1)") + text("Speakers (Audio)") + bytes(28)
    own += f64(10.0) + f64(90.0) + u(3, 4) + u(4, 4) + bytes(17) + block("past", 0, bytes(4))
    prat = block("prat", 1, block("prat", 0, own) + block("prat", 1, u(RATE, 4)))
    lead = block("autk", 0, trck(2, "Lead", "ff6bb569") + vclp([audio_clip(51, "chirp.wav", 1.0, 2.0, 2880, 5760, 0.25)]) + strip(0.79587, 0.5, False))
    low = block("autk", 0, trck(3, "Low", "ff787878") + vclp([audio_clip(52, "low.wav", 0.0, 6.0, 0, 8640)]) + strip(0.79587, 0.5, True))
    notes = [((960.0, 0x90 | ch, 72, 100), (1920.0, 0x80 | ch, 72, 0)) for ch in range(16)]
    keys = block("mdtk", 1, block("mdtk", 0, trck(4, "Keys", "ffc98b40") + vclp([midi_clip(53, notes, 0.0, 2880.0, 8640, 11520)]) + strip(0.79587, 0.5, False))
                 + block("mdtk", 1, u(0xFFFFFFFF, 4)))
    master = block("tkbs", 0, trck(1, "Master", "ffc8c8c8") + strip(0.79587, 0.5, False))
    bus = block("tkbs", 0, trck(5, "Bus", "ffc2763d") + strip(0.79587, 0.5, False))
    base = prat + master + lead + low + keys + bus
    proj = block("proj", 0, base) + block("proj", 1, b"\0") + block("proj", 2)
    doc = block("docc", 1, block("docc", 0, u(0, 4) + text("Next") + text("1.1.0.235"))) + block("proj", 2, proj)
    return block("docu", 1, doc)


def wav(path, samples):
    data = b"".join(struct.pack("<h", max(-32767, min(32767, round(s * 32767)))) for s in samples)
    path.write_bytes(b"RIFF" + u(36 + len(data), 4) + b"WAVEfmt " + u(16, 4) + u(1, 2) + u(1, 2) + u(RATE, 4) + u(RATE * 2, 4) + u(2, 2) + u(16, 2)
                     + b"data" + u(len(data), 4) + data)


def write(folder):
    song = Path(folder) / "Song"
    (song / "Audio").mkdir(parents=True, exist_ok=True)
    (song / "Song.cnp").write_bytes(project())
    # chirp: phase = 2 pi (300 t + 50 t^2), frequency 300 + 100 t
    wav(song / "Audio" / "chirp.wav", [0.5 * math.sin(2 * math.pi * (300 * t + 50 * t * t)) for t in (i / RATE for i in range(4 * RATE))])
    wav(song / "Audio" / "low.wav", [0.5 * math.sin(2 * math.pi * 220 * i / RATE) for i in range(6 * RATE)])


# ---- reading the export ---------------------------------------------------------------------------------------------
def read_wav(path):
    b = Path(path).read_bytes()
    p, fmt, data = 12, None, None
    while p + 8 <= len(b):
        tag, n = b[p:p + 4], struct.unpack_from("<I", b, p + 4)[0]
        if tag == b"fmt ":
            fmt = struct.unpack_from("<HHIIHH", b, p + 8)
        elif tag == b"data":
            data = b[p + 8:p + 8 + n]
            break
        p += 8 + n + (n & 1)
    code, ch, rate, _, align, bits = fmt
    frames = len(data) // align
    if code == 3 or (code == 0xFFFE and bits == 32):
        vals = struct.unpack("<%df" % (frames * ch), data[:frames * align])
    elif bits == 16:
        vals = [v / 32768 for v in struct.unpack("<%dh" % (frames * ch), data[:frames * align])]
    elif bits == 24:
        vals = [int.from_bytes(data[i:i + 3], "little", signed=True) / 8388608 for i in range(0, frames * align, 3)]
    else:
        vals = [v / 2147483648 for v in struct.unpack("<%di" % (frames * ch), data[:frames * align])]
    return rate, [sum(vals[i * ch:(i + 1) * ch]) / ch for i in range(frames)]


def peak(x, a, b): return max((abs(v) for v in x[max(0, a):max(0, b)]), default=0.0)


def frequency(x, rate, a, b):
    """mean frequency in samples [a, b) by rising zero crossings (with sub-sample positions)"""
    cross = []
    for i in range(max(1, a), min(len(x), b)):
        if x[i - 1] < 0 <= x[i]:
            cross.append(i - 1 + x[i - 1] / (x[i - 1] - x[i]))
    return (len(cross) - 1) / ((cross[-1] - cross[0]) / rate) if len(cross) > 2 else 0.0


def tone_level(x, rate, hz, a, b):
    """amplitude of a sine of `hz` in samples [a, b)"""
    n = max(1, b - a)
    re_, im = 0.0, 0.0
    for i in range(a, b):
        w = 2 * math.pi * hz * i / rate
        re_ += x[i] * math.cos(w)
        im += x[i] * math.sin(w)
    return 2 * math.hypot(re_, im) / n


# ---- the driver -----------------------------------------------------------------------------------------------------
def drive(shots, target, how="arg", cnp=""):
    import remote_control as rc
    shots, target = Path(shots), Path(target)
    shots.mkdir(parents=True, exist_ok=True)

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
        elif shutil.which("xwd") and shutil.which("ffmpeg"):
            subprocess.run(["xwd", "-root", "-silent", "-out", str(shots / (name + ".xwd"))], check=False)
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(shots / (name + ".xwd")), str(shots / (name + ".png"))], check=False)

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

    def windows():
        out = {}
        for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "."], capture_output=True, text=True, timeout=20).stdout.split():
            out[w] = subprocess.run(["xdotool", "getwindowname", w], capture_output=True, text=True, timeout=20).stdout.strip()
        return out

    def type_path(path, before):
        dialog = [w for w in windows() if w not in before]
        print("     the dialog: " + ", ".join(windows().get(w, "?") for w in dialog))
        # the name field first (the dialog opens with the keys on its file list)
        field = find("row:file:", 3)
        check("the file dialog has its file: field", field is not None)
        if field:
            click(field)
        xdo("key", "ctrl+a"); xdo("type", "--delay", "20", str(path)); time.sleep(0.4); xdo("key", "Return"); time.sleep(1.2)
        if dialog and any(w in windows() for w in dialog):
            xdo("key", "Return"); time.sleep(1.5)
        return check("the file dialog is closed", not any(w in windows() for w in dialog))

    status = call("status", 120)
    time.sleep(3)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    names = [n for n in windows().values() if n]
    print("     windows: " + " | ".join(names)[:300])
    shot("cnp-1-opened")
    if how == "open":
        # File > Open... by real clicks, the path typed into the dialog's name field
        menu = find("menu:File")
        if not check("the menu bar has File", menu is not None):
            return
        click(menu)
        item = wait_for("menu:Open...", 5)
        if not check("File has Open...", item is not None):
            return
        before = windows()
        click(item); time.sleep(1.5)
        if not type_path(cnp, before):
            return
        time.sleep(8)
        shot("cnp-1b-opened-by-file-open")
    # 1. the opened song, read through --demo (project.read: the song as LYNX holds it)
    try:
        doc = b""
        request = {}
        while True:
            page = rc.Client(rc.default_discovery()).call("project.read", request)
            import base64
            doc += base64.b64decode(page["data"])
            if "nextOffset" not in page:
                break
            request = {"snapshotId": page["snapshotId"], "expectedDocumentHash": page["documentHash"], "offset": len(doc)}
        song = json.loads(doc)
    except Exception as e:
        song = {}
        print(f"     project.read: {e!r}")
    check("the song opened is the project's: 90 BPM in 3/4", song.get("bpm") == 90.0 and song.get("beatsPerBar") == 3, f"{song.get('bpm')} BPM, {song.get('beatsPerBar')}/")
    if not song:
        return
    channels = song.get("channels", [])
    clips = song.get("playlist", [])
    audio = [c for c in clips if len(c) >= 7 and c[5] == 1]
    lead = [c for c in audio if 0 <= c[6] < len(channels) and str(channels[c[6]].get("sample", "")).endswith("chirp.wav")]
    print(f"     {len(clips)} clips, {len(audio)} audio; lead: {lead[:1]}")
    check("the Lead clip: chirp.wav from 1.0 s, at bar 2 (2880 ticks), 2880 ticks long, a 360-tick fade-in",
          len(lead) == 1 and lead[0][2] == 2880 and lead[0][3] == 2880 and lead[0][4] == 1440 and len(lead[0]) >= 9 and lead[0][7] == 360,
          lead[:1])
    patterns = song.get("patterns", [])
    pclips = [c for c in clips if len(c) < 6 or c[5] == 0]
    notes = [n for c in pclips if 0 <= c[0] < len(patterns) for n in patterns[c[0]].get("notes", [])]
    check("the Keys clip at 8640 ticks holds its note once (Next wrote it on 16 channels)", len(pclips) == 1 and pclips[0][2] == 8640 and len(notes) == 1,
          f"{len(pclips)} clips, {len(notes)} notes")
    # 2. the export, by real input. An import opens its report window ("Project import") on top: read and closed first, as a
    # user does (Escape on it)
    for _ in range(10):
        report = [w for w, n in windows().items() if n == "Project import"]
        if report:
            break
        time.sleep(0.5)
    for w in report:
        subprocess.run(["xdotool", "windowactivate", "--sync", w], check=False, timeout=20); time.sleep(0.5)
        xdo("key", "Escape"); time.sleep(1.0)
    check("the import report window is closed", not any(n == "Project import" for n in windows().values()),
          " | ".join(windows().values())[:200])
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.8)
    xdo("key", "ctrl+r")
    panel = wait_for("export.window")
    shot("cnp-2-export")
    if not check("Ctrl+R opens the Export window", panel is not None):
        return
    summary = (find("export.summary") or {}).get("text", "?")
    print("     the window says: " + summary.replace("\n", " | ")[:300])
    said = re.search(r"Total time: ([\d:]+)", summary)
    total = 0
    for part in (said[1].split(":") if said else []):
        total = total * 60 + int(part or 0)
    check("the Export window renders the whole song (8 s)", 7 <= total <= 10, f"{total} s")
    start = find("export.start")
    if not check("its Export... button is there", start is not None):
        return
    before = windows()
    click(start); time.sleep(1.5)
    if not type_path(target, before):
        return
    began = time.time()
    while time.time() - began < 300:
        time.sleep(2)
        if find("export.window", 1) is None and find("export.cancel", 1) is None:
            break
    time.sleep(2)
    shot("cnp-3-after")
    if not check("the WAV is written", target.exists(), target):
        return
    rate, x = read_wav(target)
    s = lambda t: int(round(t * rate))
    print(f"     {target.name}: {rate} Hz, {len(x) / rate:.3f} s")
    check("silence before bar 2 (2.0 s)", peak(x, 0, s(1.99)) < 1e-3, f"peak {peak(x, 0, s(1.99)):.5f}")
    f_start, f_end = frequency(x, rate, s(2.30), s(2.40)), frequency(x, rate, s(3.85), s(3.95))
    print(f"     chirp: {f_start:.1f} Hz at 2.3-2.4 s (want 435), {f_end:.1f} Hz at 3.85-3.95 s (want 590)")
    check("the clip plays the file from 1.0 s: 435 Hz at 2.35 s", abs(f_start - 435.0) < 3.0, f"{f_start:.1f} Hz")
    check("and 590 Hz at 3.9 s (it ends at 3.0 s of the file)", abs(f_end - 590.0) < 3.0, f"{f_end:.1f} Hz")
    a_early, a_full = peak(x, s(2.0), s(2.06)), peak(x, s(2.5), s(2.6))
    check("the fade-in: quiet at its start, full after 0.25 s", a_full > 0.05 and a_early < 0.5 * a_full, f"{a_early:.4f} then {a_full:.4f}")
    check("the clip ends at 4.0 s", peak(x, s(4.01), s(4.9)) < 0.02 * max(a_full, 1e-9), f"peak after {peak(x, s(4.01), s(4.9)):.5f}")
    low = tone_level(x, rate, 220.0, s(0.2), s(1.8))
    check("the muted Low track is silent (no 220 Hz)", low < 1e-3, f"{low:.5f}")
    # 3. a picture of the song as it opened, in the Playlist: the Channel rack (open over it) closed, the Playlist zoomed to all
    ids0 = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids0:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids0[-1]], check=False, timeout=20); time.sleep(0.5)
    if find("panelmenu:channelRack", 1):  # (View > Channel rack: closes it)
        v = find("menu:View")
        if v:
            click(v); item = wait_for("menu:Channel rack", 3)
            click(item) if item else xdo("key", "Escape")
            time.sleep(0.8)
    pm = find("panelmenu:playlist", 1)  # (the Playlist's menu > Zoom > Zoom to show everything)
    if pm:
        click(pm); z = wait_for("menu:Zoom", 3)
        if z:
            click(z); everything = wait_for("menu:Zoom to show everything", 3)
            click(everything) if everything else xdo("key", "Escape")
        else:
            xdo("key", "Escape")
        time.sleep(1.0)
    shot("cnp-1c-playlist")


if __name__ == "__main__":
    if sys.argv[1] == "write":
        write(sys.argv[2])
    else:
        drive(sys.argv[2], sys.argv[3], sys.argv[4] if len(sys.argv) > 4 else "arg", sys.argv[5] if len(sys.argv) > 5 else "")
    sys.exit(1 if bad else 0)
