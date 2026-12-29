#!/usr/bin/env python3
"""Round 192b: the box of a zipped loop package or a DAWproject file being written (Linux, on $DISPLAY with a window manager; any build). Up to 0.1.35.1
nobody could stop it: it had no Cancel. The real program, the export through File > Export with real clicks (tests/round/packagekill192b.py).

  python3 boxstill192b.py <repo> <LYNX> <out folder> <label> --slow <fsync192b.so> [--rounds N] [--report-only]

"still": the disk does not come back for 200 s. Half a minute after the box stands still it has to offer "Save a copy and quit" and "Keep waiting";
even rounds click "Keep waiting" first, and the offer has to come again. Then the copy: LYNX ends by itself with code 0, no crash file, nothing under
the chosen name, and the next start offers the copy.
"works, package" / "works, dawproject": a disk that is slow but works, about 60 s for the file (a song with a 60 MB sample): in even rounds the system takes the
writes at once and the wait for the disk is long. The box shows how far it is and offers nothing; the file is whole at the end.
"full" (--rows full --small <a drive with 300 MB free>, and only that): 500 MB of samples on a drive without room for them: how long until LYNX says so (its box
"Could not save", or the DAWproject export's own), nothing left on the drive, the old file under the name untouched.
"fast" (--rows fast, and only that): how long the write of 500 MB takes.
"decodes" (--long <file.wv>): a DAWproject file from a song with a twenty-minute WavPack sample, which has to be decoded and packed again (FLAC), on a computer so
slow that this takes a minute and more (LYNX is stopped nine tenths of the time, by signals). The box names the sample and offers nothing; the file is whole at the end.
"cancel" (--rows cancel, and only these): a click on Cancel eight seconds after the box came. The box goes within one step of the write (12 s; most of it is the wait for
the disk in even rounds), without another box; nothing is left of the new file, the one that was there under the name is untouched, LYNX goes on and quits normally.
  "cancel, package" / "cancel, dawproject": the slow disk of "works". "cancel, decodes": the long sample of "decodes", while it is decoded (30 s, on that slow computer).
  "cancel, still": the disk answers after 45 s only; even rounds click Cancel once the offer is there, odd ones before: "Save a copy and quit" is offered all the
  same, and when the disk answers the box goes and the file is dropped.
"quit" (--rows quit, and only these): LYNX is closed while such a file is written (as its window's close button does it; a question about the project is answered "Don't save").
  "quit, package" / "quit, dawproject": the slow disk, more than a minute and a half for the file. A quit is no Cancel: the box stays in sight until the file is whole, and
  only then LYNX ends, by itself, with code 0.
  "quit, then Cancel": a click on Cancel in that box ten seconds after the quit still stops it: nothing is left of the new file, the old one is untouched, LYNX ends.
"quit, full" (--rows quitfull --small <a drive with 300 MB free>, and only that): the drive has no room for the file: LYNX says so, and ends once that is read (OK)."""
import json, os, signal, struct, sys, threading, time, zipfile
from pathlib import Path

sys.path.insert(0, str(Path(sys.argv[1]).resolve() / "tests/round"))
import packagekill192b as pk  # noqa: E402

pk.KINDS = {"package": pk.KINDS["package"], "dawproject": pk.KINDS["dawproject"]}
OFFER, KEEP = "text:Save a copy and quit", "text:Keep waiting"


def still(kind, n):
    folder = pk.out / f"still-{kind}{n}"
    target = folder / f"files/Kept{pk.KINDS[kind][1]}"
    target.parent.mkdir(parents=True)
    r = {}
    x = pk.Lynx(folder, "A", preload={"SLOW192B_S": "200"})
    try:
        x.m.call("tempo.set", (lambda s: {"bpm": 77, "expectedProjectId": s["project"]["id"], "expectedEpoch": s["controlEpoch"], "expectedRevision": s["revision"]})(x.m.call("session.inspect")))
        if why := pk.export(x, kind, target):
            return {**r, "problem": why}
        if not pk.until(lambda: "slow192b:" in (folder / "A.out").read_text(errors="replace"), 60, 0.05):
            return {**r, "problem": "the disk was not asked for the new file"}
        t = time.time()
        r["offered after s"] = round(time.time() - t, 1) if pk.until(lambda: x.shows(OFFER), 75, 0.3) else None
        pk.picture(folder, "A-box")
        if not r["offered after s"]:
            return {**r, "right": False, "a way out": "none for 75 s"}
        if n % 2 == 0:
            r["Keep waiting clicked"] = x.press(KEEP)
            time.sleep(2)
            pk.picture(folder, "A-waiting")
            time.sleep(31)
            r["still there"] = bool(x.shows(OFFER)) and x.p.poll() is None
        t = time.time()
        r["clicked"] = x.press(OFFER)
        pk.until(lambda: x.p.poll() is not None, 60)
        r.update({"ended after s": round(time.time() - t, 1), "code": x.p.poll()})
    finally:
        x.end()
    profile = next(p.parent for p in folder.rglob("autosave"))
    r["crash files"] = [p.name for p in (profile / "autosave").glob("crash 2*.txt")]
    r["under the name"] = target.stat().st_size if target.exists() else "nothing"
    y = Next(folder)
    try:
        r["next start offers the copy"] = bool(pk.until(lambda: y.shows("text:Open backup"), 25, 0.3))
        pk.picture(folder, "B-started")
        if r["next start offers the copy"] and y.press("text:Open backup"):
            time.sleep(6)
            r["the copy, bpm"] = (y.m.call("session.inspect") or {}).get("bpm")
    finally:
        y.end()
    return {**r, "right": 25 <= r["offered after s"] <= 36 and r.get("still there", True) and r["code"] == 0 and r["ended after s"] <= 20 and not r["crash files"]
            and r["under the name"] == "nothing" and r["next start offers the copy"] and r.get("the copy, bpm") == 77}


def with_samples(project, samples):
    """the song with these files as audio clips in the Playlist (a DAWproject file takes the samples of clips, not those of a channel nothing plays)"""
    for i, sample in enumerate(samples):
        project["channels"].append({**project["channels"][0], "name": Path(sample).stem, "instrument": "audioClip", "sample": str(sample)})
        project["playlist"].append([0, 8 + i, 0, 15360, 0, 1, len(project["channels"]) - 1])
    return project


class Next(pk.Lynx):
    """the next start: nothing is clicked away or opened first"""

    def __init__(self, folder):
        import subprocess
        sys.argv = ["ui_monkey.py", "--app", pk.app, "--out", str(folder), "--display", pk.os.environ["DISPLAY"]]
        self.m, self.folder, self.name = pk.ui_monkey.Monkey(pk.ui_monkey.parse()), folder, "B"
        disc = folder / "B.json"
        self.log = open(folder / "B.out", "ab")
        self.p = subprocess.Popen([pk.app, "--demo"], env={**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(disc)}, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)

        def up():
            try:
                self.m.client = pk.ui_monkey.Client(disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not pk.until(lambda: disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"the next start did not come up (exit {self.p.poll()})")


def slow_song(folder, data, **disk):
    """LYNX with a song that has a sample of `data` bytes, on a disk that takes 16 ms for each 16 KB of the new file"""
    wav, song = folder / "long.wav", folder / "Late Bus long.lynx"
    with wav.open("wb") as f:
        f.write(b"RIFF" + struct.pack("<I", 36 + data) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 2, 48000, 192000, 4, 16) + b"data" + struct.pack("<I", data))
        f.write(os.urandom(data))  # (nothing a zip can make smaller)
    song.write_text(json.dumps(with_samples(json.loads(pk.song.read_text()), [wav])))
    pk.song, before = song, pk.song
    try:
        return pk.Lynx(folder, "A", preload={"SLOW192B_US": "16000", "SLOW192B_S": "0", **disk})
    finally:
        pk.song = before


def dropped(x, folder, target, clicked, limit):
    """after a click on Cancel: what is left, and whether LYNX goes on"""
    r = {"the box was gone after, s": round(time.time() - clicked, 1) if pk.until(lambda: not x.shows("text:Cancel") and not x.shows(OFFER), limit + 20, 0.2) else None}
    time.sleep(3)
    pk.picture(folder, "A-cancelled")
    r["another box"] = bool(x.shows("text:OK"))
    r["files there"] = sorted(p.name for p in target.parent.iterdir())
    r["the old file is untouched"] = target.exists() and target.read_bytes() == b"the file that was there"
    r["LYNX answers"] = bool(x.m.call("session.inspect"))
    x.m.call("app.quit", {"discard": True}, timeout_ok=True)
    pk.until(lambda: x.p.poll() is not None, 30)
    r["quits with"] = x.p.poll()
    r["right"] = (r["the box was gone after, s"] is not None and r["the box was gone after, s"] <= limit and not r["another box"] and r["files there"] == [target.name]
                  and r["the old file is untouched"] and r["LYNX answers"] and r["quits with"] == 0)
    return r


def there(folder, kind):
    target = folder / f"files/Kept{pk.KINDS[kind][1]}"
    target.parent.mkdir(parents=True)
    target.write_bytes(b"the file that was there")
    return target


def cancel(kind, n):
    folder = pk.out / f"cancel-{kind}{n}"
    target = there(folder, kind)
    x = slow_song(folder, 60 * 1000 * 1000, **({} if n % 2 else {"SLOW192B_CACHED": "1"}))
    try:
        if why := pk.export(x, kind, target):
            return {"problem": why}
        time.sleep(8)
        pk.picture(folder, "A-writes")
        if not any(p.name.startswith(".Kept_temp") for p in target.parent.iterdir()):
            return {"problem": "it was not being written after 8 s"}
        t = time.time()
        if not x.press("text:Cancel"):
            return {"right": False, "Cancel": "there is none"}
        return dropped(x, folder, target, t, 12)
    finally:
        x.end()


def cancel_still(kind, n):
    folder = pk.out / f"cancel-still-{kind}{n}"
    target = there(folder, kind)
    r, x = {}, pk.Lynx(folder, "A", preload={"SLOW192B_S": "45"})
    try:
        if why := pk.export(x, kind, target):
            return {"problem": why}
        if not pk.until(lambda: "slow192b:" in (folder / "A.out").read_text(errors="replace"), 60, 0.05):
            return {"problem": "the disk was not asked for the new file"}
        t = time.time()
        if n % 2:
            time.sleep(2)
            if not x.press("text:Cancel"):
                return {"right": False, "Cancel": "there is none"}
        r["offered after, s"] = round(time.time() - t, 1) if pk.until(lambda: x.shows(OFFER), 40, 0.3) else None
        pk.picture(folder, "A-offered")
        if not n % 2 and not x.press("text:Cancel"):
            return {**r, "right": False, "Cancel": "there is none next to the offer"}
        r.update(dropped(x, folder, target, t + 45, 5))
    finally:
        x.end()
    return {**r, "right": r["right"] and 25 <= (r["offered after, s"] or 0) <= 36}


def cancel_decodes(n):
    folder = pk.out / f"cancel-decodes{n}"
    target = there(folder, "dawproject")
    song = folder / "Late Bus long.lynx"
    song.write_text(json.dumps(with_samples(json.loads(pk.song.read_text()), [long])))
    pk.song, before = song, pk.song
    try:
        x = pk.Lynx(folder, "A")
    finally:
        pk.song = before
    slow = threading.Event()
    try:
        time.sleep(15)
        if why := pk.export(x, "dawproject", target):
            return {"problem": why}
        threading.Thread(target=throttle, args=(x, slow), daemon=True).start()
        time.sleep(8)
        pk.picture(folder, "A-decodes")
        if any(p.name.startswith(".Kept_temp") for p in target.parent.iterdir()) or target.stat().st_size > 100:
            return {"problem": "it was decoded before the click"}
        t = time.time()
        if not x.press("text:Cancel"):
            return {"right": False, "Cancel": "there is none"}
        return dropped(x, folder, target, t, 30)
    finally:
        slow.set()
        time.sleep(0.3)
        if x.p.poll() is None:
            os.kill(x.p.pid, signal.SIGCONT)
        x.end()


BOX = {"package": "Zipped loop package", "dawproject": "Export DAWproject"}


def close(x):
    """the window's close button's way, and "Don't save" if LYNX asks"""
    x.m.call("app.quit", timeout_ok=True)
    if pk.until(lambda: x.p.poll() is not None or x.shows("text:Don't save"), 2, 0.2) and x.p.poll() is None:
        x.press("text:Don't save")


def quits(kind, n, stop=False):
    folder = pk.out / f"quit-{kind}-{'cancel' if stop else 'wait'}{n}"
    target = there(folder, kind)
    data = 100 * 1000 * 1000
    x = slow_song(folder, data)
    r = {}
    try:
        if why := pk.export(x, kind, target):
            return {"problem": why}
        time.sleep(6)
        if not any(p.name.startswith(".Kept_temp") for p in target.parent.iterdir()):
            return {"problem": "it was not being written before the quit"}
        t = time.time()
        close(x)
        sizes, gone = [], None  # (how much is written, every two seconds; when the box was not to be seen while LYNX still ran and the file was not whole)
        while x.p.poll() is None and time.time() - t < (10 if stop else 200):
            sizes.append(max([p.stat().st_size for p in target.parent.iterdir() if p.name.startswith(".Kept_temp")] or [0]))
            if gone is None and time.time() - t > 3 and target.stat().st_size < 100 and not any(BOX[kind] in w for w in pk.windows().values()) and x.p.poll() is None and target.stat().st_size < 100:
                gone = round(time.time() - t, 1)
            for at in (5, 40, 75):
                if at <= time.time() - t < at + 2:
                    pk.picture(folder, f"A-{at}s")
            time.sleep(2)
        if stop:
            if x.p.poll() is not None:
                return {"right": False, "ended before the click": True}
            t = time.time()
            r["Cancel clicked"] = bool(x.press("text:Cancel"))
            pk.until(lambda: x.p.poll() is not None, 60)
        r.update({"ended after, s": round(time.time() - t, 1) if x.p.poll() is not None else None, "code": x.p.poll(), "the box was gone after, s": gone,
                  "went on, MB": [s >> 20 for s in sizes[::5]]})
    finally:
        x.end()
    r["files there"] = sorted(p.name for p in target.parent.iterdir())
    only = r["code"] == 0 and r["files there"] == [target.name] and gone is None
    if stop:
        r["the old file is untouched"] = target.read_bytes() == b"the file that was there"
        return {**r, "right": only and r["Cancel clicked"] and r["the old file is untouched"] and r["ended after, s"] <= 12}
    r["whole"] = zipfile.is_zipfile(target) and zipfile.ZipFile(target).testzip() is None and target.stat().st_size > data
    if r["whole"] and r["ended after, s"] < 70:
        return {**r, "problem": "the file was written within the minute: nothing is proven"}
    return {**r, "right": only and r["whole"]}


def works(kind, n):
    folder = pk.out / f"works-{kind}{n}"
    target = folder / f"files/Kept{pk.KINDS[kind][1]}"
    target.parent.mkdir(parents=True)
    data, r = 60 * 1000 * 1000, {}
    x = slow_song(folder, data, **({} if n % 2 else {"SLOW192B_CACHED": "1"}))
    try:
        if why := pk.export(x, kind, target):
            return {**r, "problem": why}
        t, offered, picture = time.time(), None, False
        while time.time() - t < 150 and not target.exists():
            if offered is None and x.shows(OFFER):
                offered = round(time.time() - t, 1)
            if not picture and time.time() - t > 35:
                picture = True
                pk.picture(folder, "A-35s")
            time.sleep(0.3)
        r.update({"written after s": round(time.time() - t, 1), "offered after s": offered})
        time.sleep(2)
        r["whole"] = target.exists() and zipfile.ZipFile(target).testzip() is None and target.stat().st_size > data
    finally:
        x.end()
    if not r["whole"] or r["written after s"] < 40:
        return {**r, "problem": "the package was not written slowly: nothing is proven"}
    return {**r, "right": offered is None}


def throttle(x, over):
    """LYNX runs a tenth of the time"""
    while not over.is_set() and x.p.poll() is None:
        os.kill(x.p.pid, signal.SIGSTOP)
        time.sleep(0.18)
        os.kill(x.p.pid, signal.SIGCONT)
        time.sleep(0.02)


def decodes(n):
    folder = pk.out / f"decodes{n}"
    target = folder / "files/Kept.dawproject"
    target.parent.mkdir(parents=True)
    song = folder / "Late Bus long.lynx"
    song.write_text(json.dumps(with_samples(json.loads(pk.song.read_text()), [long])))
    pk.song, before = song, pk.song
    r, slow = {}, threading.Event()
    try:
        x = pk.Lynx(folder, "A")
    finally:
        pk.song = before
    try:
        time.sleep(15)  # (the song's own load of that sample is over)
        if why := pk.export(x, "dawproject", target):
            return {**r, "problem": why}
        threading.Thread(target=throttle, args=(x, slow), daemon=True).start()
        t, offered, picture = time.time(), None, False
        while time.time() - t < 600 and not target.exists() and x.p.poll() is None:
            if offered is None and x.shows(OFFER):
                offered = round(time.time() - t, 1)
                pk.picture(folder, "A-offered")
            if not picture and time.time() - t > 35:
                picture = True
                pk.picture(folder, "A-35s")
            time.sleep(1)
        slow.set()
        time.sleep(1)
        r.update({"written after s": round(time.time() - t, 1), "offered after s": offered})
        time.sleep(3)
        r["whole"] = target.exists() and zipfile.is_zipfile(target) and zipfile.ZipFile(target).testzip() is None
    finally:
        slow.set()
        time.sleep(0.3)
        if x.p.poll() is None:
            os.kill(x.p.pid, signal.SIGCONT)
        x.end()
    if not r["whole"] or r["written after s"] < 45:
        return {**r, "problem": "the file was not written slowly: nothing is proven"}
    return {**r, "right": offered is None}


def fast(kind, disk, n):
    """how long a file with 500 MB of samples takes to write, from its temporary file's first moment to the whole file: on this computer's own disk, or on a hard
    disk (100 MB a second, 25 ms more for each time LYNX waits for it). For one build beside another on one machine"""
    folder = pk.out / f"fast-{kind}-{disk}{n}"
    target = folder / f"files/Kept{pk.KINDS[kind][1]}"
    target.parent.mkdir(parents=True)
    song, data = folder / "Late Bus long.lynx", 100 * 1000 * 1000
    wavs = [folder / f"long{i}.wav" for i in range(5)]
    for wav in wavs:
        with wav.open("wb") as f:
            f.write(b"RIFF" + struct.pack("<I", 36 + data) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 2, 48000, 192000, 4, 16) + b"data" + struct.pack("<I", data))
            for _ in range(100):
                f.write(os.urandom(1000000))
    os.sync()
    song.write_text(json.dumps(with_samples(json.loads(pk.song.read_text()), wavs)))
    pk.song, before = song, pk.song
    try:
        x = pk.Lynx(folder, "A", preload={"SLOW192B_US": "164", "SLOW192B_CACHED": "1", "SLOW192B_SYNC_MS": "25"} if disk == "hard disk" else False)
    finally:
        pk.song = before
    first, whole, done = [], [], threading.Event()

    def watch():
        while not done.is_set() and not whole:
            if not first and any(p.name.startswith(".Kept_temp") for p in target.parent.iterdir()):
                first.append(time.time())
            if first and target.exists():
                whole.append(time.time())
            time.sleep(0.002)
    try:
        time.sleep(8)  # (the song's own load of the samples is over)
        threading.Thread(target=watch, daemon=True).start()
        why = pk.export(x, kind, target)
        if not pk.until(lambda: whole, 150):
            return {"problem": why or "no whole file after 150 s, or its beginning was not seen"}
        time.sleep(1)
        good = target.stat().st_size > 5 * data and zipfile.ZipFile(target).testzip() is None
    finally:
        done.set()
        x.end()
        for p in (*wavs, target):
            p.unlink(missing_ok=True)
    return {"right": good, "write, s": round(whole[0] - first[0], 2)}


def full(kind, n, quit=False):
    small = Path(pk.option("--small")).resolve() / f"full-{kind}{n}"
    small.mkdir()
    folder, target = pk.out / f"full-{kind}{n}", small / f"Kept{pk.KINDS[kind][1]}"
    folder.mkdir(parents=True)
    target.write_bytes(b"the file that was there")
    song, data = folder / "Late Bus long.lynx", 100 * 1000 * 1000
    wavs = [folder / f"long{i}.wav" for i in range(5)]
    for wav in wavs:
        with wav.open("wb") as f:
            f.write(b"RIFF" + struct.pack("<I", 36 + data) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 2, 48000, 192000, 4, 16) + b"data" + struct.pack("<I", data))
            for _ in range(100):
                f.write(os.urandom(1000000))
    song.write_text(json.dumps(with_samples(json.loads(pk.song.read_text()), wavs)))
    pk.song, before = song, pk.song
    try:
        x = pk.Lynx(folder, "A", preload={"SLOW192B_US": "164", "SLOW192B_CACHED": "1", "SLOW192B_SYNC_MS": "25"})
    finally:
        pk.song = before
    first, said, done, there = [], [], threading.Event(), set()
    call, one = x.m.call, threading.Lock()  # (two threads ask LYNX here: one question at a time)

    def asked(*what, **how):
        with one:
            return call(*what, **how)
    x.m.call = asked

    def watch():
        while not done.is_set() and not said:
            if not first and any(p.name.startswith(".Kept_temp") for p in small.iterdir()):
                first.append(time.time())
            if first and x.shows("text:OK"):  # (the box that says it has one; the box of the write has no button)
                said.append((time.time(), next((t for i, t in pk.windows().items() if i not in there and t), "")))
            time.sleep(0.02)
    try:
        time.sleep(8)
        there.update(pk.windows())
        threading.Thread(target=watch, daemon=True).start()
        why = pk.export(x, kind, target)
        if quit:
            if not pk.until(lambda: first or said, 60, 0.02) or said:
                return {"problem": "it was not being written before the quit"}
            close(x)
            if pk.until(lambda: said or x.p.poll() is not None, 120) and not said:
                return {"right": False, "said": "nothing, LYNX was gone", "code": x.p.poll()}
            pk.picture(folder, "A-nothing-said")
            return {"problem": why or "nothing said after 120 s, or the write's beginning was not seen"}
        time.sleep(0.5)
        pk.picture(folder, "A-said")
        left = sorted(p.name for p in small.iterdir() if p != target)
        if quit:
            time.sleep(3)
            r = {"said": said[0][1], "LYNX waited for OK": x.p.poll() is None, "OK clicked": bool(x.press("text:OK"))}
            t = time.time()
            r["ended after, s"] = round(time.time() - t, 1) if pk.until(lambda: x.p.poll() is not None, 30) else None
            return {**r, "code": x.p.poll(), "left on the drive": left, "right": bool(r["LYNX waited for OK"] and r["OK clicked"] and x.p.poll() == 0 and not left and target.read_bytes() == b"the file that was there")}
        return {"said after s": round(said[0][0] - first[0], 2), "said": said[0][1], "left on the drive": left, "right": not left and target.read_bytes() == b"the file that was there"}
    finally:
        done.set()
        x.end()
        for p in (*wavs, target):
            p.unlink(missing_ok=True)


long = Path(pk.option("--long")).resolve() if pk.option("--long") else None
results = []
CANCELS = [(f"cancel, {k}", lambda n, k=k: cancel(k, n)) for k in pk.KINDS] + [("cancel, still", lambda n: cancel_still(("package", "dawproject")[(n - 1) // 2 % 2], n))] + \
    ([("cancel, decodes", cancel_decodes)] if long else [])
QUITS = [(f"quit, {k}", lambda n, k=k: quits(k, n)) for k in pk.KINDS] + [("quit, then Cancel", lambda n: quits(("package", "dawproject")[(n - 1) % 2], n, True))]
QUITFULL = [(f"quit, full, {k}", lambda n, k=k: full(k, n, True)) for k in pk.KINDS]
for row, do in QUITS if pk.option("--rows") == "quit" else QUITFULL if pk.option("--rows") == "quitfull" else CANCELS if pk.option("--rows") == "cancel" else [(f"full, {k}", lambda n, k=k: full(k, n)) for k in pk.KINDS] if pk.option("--rows") == "full" else [(f"fast, {k}, {d}", lambda n, k=k, d=d: fast(k, d, n)) for k in pk.KINDS for d in ("own disk", "hard disk")] if pk.option("--rows") == "fast" else [(f"still, {k}", lambda n, k=k: still(k, n)) for k in pk.KINDS] + [(f"works, {k}", lambda n, k=k: works(k, n)) for k in pk.KINDS] + ([("decodes", decodes)] if long else []):
    for n in range(1, (pk.rounds if row.startswith(("still", "fast", "full", "cancel", "quit")) else 2) + 1):
        try:
            r = do(n)
        except Exception as e:
            r = {"problem": f"{type(e).__name__}: {e}"}
        r = {"row": row, "round": n, "right": False, **r}
        results.append(r)
        print(f"{pk.label} {json.dumps(r)}", flush=True)
    rs = [r for r in results if r["row"] == row]
    print(f"{pk.label}: {row}: {sum(r['right'] for r in rs)} of {len(rs)} right; {sum('problem' in r for r in rs)} did not come about", flush=True)
(pk.out / f"boxstill-{pk.label}.json").write_text(json.dumps(results, indent=1))
sys.exit(0 if pk.report_only else 1 if any("problem" in r for r in results) else 3 if not all(r["right"] for r in results) else 0)
