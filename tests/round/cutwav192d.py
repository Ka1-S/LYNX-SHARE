#!/usr/bin/env python3
"""cutwav192d.py <LYNX> <out folder>: see cutwav192d.sh. Drives `LYNX --demo` through its control API (docs/DEMO_MODE.md)."""
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, str(Path(__file__).resolve().parent.parent.parent / "examples"))
from remote_control import Client  # noqa: E402

APP, OUT = sys.argv[1], Path(sys.argv[2]).absolute()
red = []


def chunk(name, data):
    return name + struct.pack("<I", len(data)) + data + (b"\0" if len(data) & 1 else b"")


def wavs():
    n = 44100
    sound = b"".join(struct.pack("<hh", int(9000 * math.sin(i * 0.0627)), int(9000 * math.sin(i * 0.0941))) for i in range(n))
    cue = struct.pack("<I", 4) + b"".join(struct.pack("<IIIIII", k + 1, k * 11025, 0x61746164, 0, 0, k * 11025) for k in range(4))
    names = [b"Intro", b"Verse one", b"Chorus", b"Outro end"]
    labels = b"adtl" + b"".join(chunk(b"labl", struct.pack("<I", k + 1) + t + b"\0") for k, t in enumerate(names))
    body = b"WAVE" + chunk(b"fmt ", struct.pack("<HHIIHH", 1, 2, 44100, 176400, 4, 16)) + chunk(b"data", sound) + chunk(b"cue ", cue) + chunk(b"LIST", labels)
    whole = b"RIFF" + struct.pack("<I", len(body)) + body
    return {"whole.wav": whole, "cutsound.wav": whole[:120000], "cutlist.wav": whole[:-10]}


FILES = wavs()


class Run:
    def __init__(self, name, project=None):
        self.name, self.out = name, OUT / name
        shutil.rmtree(self.out, ignore_errors=True)
        p = self.profile = self.out / "profile"
        (p / "LYNX").mkdir(parents=True)
        (p / "control").mkdir(mode=0o700)
        self.folder = self.out / "Downloads test"
        self.folder.mkdir()
        for f, data in FILES.items():
            (self.folder / f).write_bytes(data)
        for f in ("browser-folders.txt", "sample-browser-folders.txt"):
            (p / "LYNX" / f).write_text(str(self.folder) + "\n")
        env = {**os.environ, "HOME": str(self.out), "LYNX_PROFILE_DIR": str(p), "XDG_CONFIG_HOME": str(p / "config"), "XDG_DATA_HOME": str(p / "data"),
               "XDG_CACHE_HOME": str(p / "cache"), "LYNX_CONTROL_ENABLED": "1", "LYNX_CONTROL_DISCOVERY": str(p / "control/connection.json")}
        self.client, start = None, time.time()
        self.proc = subprocess.Popen([APP, "--demo"] + ([str(project)] if project else []), env=env, stdin=subprocess.DEVNULL,
                                     stdout=open(self.out / "lynx.log", "wb"), stderr=subprocess.STDOUT, cwd=str(self.out))
        why = ""
        while time.time() - start < 90 and self.proc.poll() is None:
            try:
                self.client = Client(p / "control/connection.json")
                self.client.call("ui.window")
                break
            except Exception as e:  # (not up yet)
                self.client, why = None, str(e)[:100]
                time.sleep(0.5)
        self.say(f"started, answers after {time.time() - start:.1f} s" if self.client else f"NO ANSWER in 90 s ({why})")

    def say(self, text):
        print(f"[{self.name}] {text}", flush=True)

    def bad(self, text):
        red.append(f"{self.name}: {text}")
        self.say("RED " + text)

    def call(self, op, args=None, wait=20):
        got, begin = [], time.time()

        def go():
            try:
                got.append(self.client.call(op, args or {}))
            except Exception as e:
                got.append({"error": f"{type(e).__name__} {e}"[:200]})

        t = threading.Thread(target=go, daemon=True)
        t.start()
        t.join(wait)
        self.ms = (time.time() - begin) * 1000
        return got[0] if got else {"error": f"no answer in {wait} s"}

    def cpu(self, seconds=4):
        def ticks():
            f = open(f"/proc/{self.proc.pid}/stat").read().rsplit(")", 1)[1].split()
            return int(f[11]) + int(f[12])

        if self.proc.poll() is not None:
            return -1
        a = ticks()
        time.sleep(seconds)
        return (ticks() - a) / seconds

    def answers(self, after, idle=True):
        slowest = 0
        for _ in range(10):
            r = self.call("ui.window", wait=10)
            slowest = max(slowest, self.ms)
            if "error" in r:
                ended = f", ended with {self.proc.poll()}" if self.proc.poll() is not None else ""
                self.bad(f"after {after}: the window does not answer ({r['error']}{ended}), CPU {self.cpu():.0f} %")
                self.stack()
                return False
            time.sleep(0.3)
        load = self.cpu()
        text = f"after {after}: the window answers (slowest {slowest:.0f} ms), CPU {load:.0f} %"
        if idle and load > 70:
            self.bad(text + ", a thread never ends")
            self.stack()
        else:
            self.say(text)
        return True

    def stack(self):
        r = subprocess.run(["sudo", "-n", "gdb", "-p", str(self.proc.pid), "-batch", "-ex", "thread apply all bt 6"], capture_output=True, text=True)
        (self.out / "stacks.txt").write_text(r.stdout[-200000:] + r.stderr[-2000:])
        for line in r.stdout.splitlines():
            if "AudioFormatReader" in line or "createReader" in line:
                self.say("  " + line[:150])

    def picture(self, name):
        subprocess.run(["import", "-window", "root", str(self.out / (name + ".png"))], stderr=subprocess.DEVNULL)

    def open_folder(self):
        self.call("ui.show", {"panel": "browser"})
        for _ in range(4):
            if "error" not in self.call("ui.find", {"target": "browser.tree", "cell": {"row": 0, "name": "whole.wav"}}):
                return True
            r = self.call("ui.click", {"target": "browser.tree", "cell": {"row": 0, "name": self.folder.name}})
            self.say("opens the folder: " + str(r.get("error", "clicked")))
            time.sleep(2)
        self.bad("the test's folder does not open in the Browser")
        self.picture("no-folder")
        return False

    def click(self, file, **more):
        return self.call("ui.click", {"target": "browser.tree", "cell": {"row": 0, "name": file}, **more})

    def end(self):
        if self.proc.poll() is None:
            self.call("app.quit", {"discard": True}, wait=5)
            begin = time.time()
            while self.proc.poll() is None and time.time() - begin < 20:
                time.sleep(0.2)
            if self.proc.poll() is None:
                self.bad("does not quit in 20 s")
                self.proc.kill()
                self.proc.wait()
            else:
                self.say(f"quit after {time.time() - begin:.1f} s, exit {self.proc.returncode}")
        for f, data in FILES.items():
            if (self.folder / f).read_bytes() != data:
                self.bad(f"{f} was changed")
        extra = sorted(str(p.name) for p in self.folder.iterdir() if p.name not in FILES)
        if extra:
            self.bad(f"new files beside the samples: {extra}")


def drop(run, file):
    run.call("ui.show", {"panel": "playlist"})
    return run.call("ui.drag", {"from": {"target": "browser.tree", "cell": {"row": 0, "name": file}},
                                "to": {"target": "playlist", "cell": {"row": 0, "column": 4}}, "seconds": 1.0})


def heard(run, name):
    """The song, rendered to a WAV: its seconds, peak and the hash of its sound"""
    to = run.out / (name + "-heard.wav")
    r = run.call("file.export", {"format": "wav", "path": str(to)}, wait=60)
    if "error" in r or not to.exists():
        return r.get("error", "no file")
    data = to.read_bytes()
    at = data.find(b"data")
    to.unlink()
    return f"{r.get('seconds', 0):.3f} s, peak {r.get('peakDb', 0):.2f} dB, sound {hashlib.md5(data[at + 8:]).hexdigest()[:12]}"


# 1. a click in the Browser, on the cut files and then on the whole one
r = Run("browser")
if r.client and r.open_folder():
    for f in ("cutsound.wav", "cutlist.wav", "whole.wav"):
        r.say(f"click on {f}: {r.click(f).get('error', 'clicked')}")
        time.sleep(3)
        r.picture("clicked-" + f)
        if not r.answers("a click on " + f):
            break
r.end()

# 2. a drag into the Playlist; what is heard; the project saved for part 3
sounds, projects = {}, {}
for f in ("whole.wav", "cutsound.wav", "cutlist.wav"):
    r = Run("playlist-" + f.split(".")[0])
    if r.client and r.open_folder():
        r.say(f"drag of {f}: {drop(r, f).get('error', 'dropped')}")
        time.sleep(3)
        if r.answers("the drag"):
            r.picture("dropped")
            sounds[f] = heard(r, f)
            r.say("heard: " + sounds[f])
            to = OUT / (f + ".lynx")
            saved = r.call("file.save", {"path": str(to)})
            if "error" in saved:
                r.say("save: " + saved["error"])
            elif f == "whole.wav":
                projects[f] = to.read_text(encoding="utf-8")
    r.end()
if sounds.get("cutlist.wav") != sounds.get("whole.wav") or "peak" not in str(sounds.get("whole.wav")):
    red.append(f"the file cut in its list does not sound like the whole one: {sounds}")
if "peak" not in str(sounds.get("cutsound.wav")) or sounds.get("cutsound.wav") == sounds.get("whole.wav"):
    red.append(f"the file cut in its sound: {sounds}")

# 3. a project that uses it (the project of the whole file, naming the cut one)
if projects:
    keep = OUT / "samples of the project"
    keep.mkdir(exist_ok=True)
    for f, data in FILES.items():
        (keep / f).write_bytes(data)
    text = projects["whole.wav"]
    old = str(OUT / "playlist-whole" / "Downloads test" / "whole.wav")
    print("the project names the file", text.count(old), "times")
    for f in ("cutsound.wav", "cutlist.wav"):
        project = OUT / ("uses-" + f + ".lynx")
        project.write_text(text.replace(old, str(keep / f)), encoding="utf-8")
        r = Run("project-" + f.split(".")[0], project)
        if r.client is None:
            r.bad("the window never answered")
            r.stack()
        elif r.answers("the project opened"):
            time.sleep(2)
            got = heard(r, f)
            r.say("heard: " + got)
            if f == "cutlist.wav" and got != sounds.get("whole.wav"):
                r.bad("does not sound like the whole file")
        r.end()
        if (keep / f).read_bytes() != FILES[f]:
            red.append(f"{f} was changed by the project")
else:
    red.append("no project was saved, part 3 did not run")

# 4. "Find similar samples" reads every sample of the Browser's folders
r = Run("similar")
if r.client and r.open_folder():
    r.click("whole.wav", right=True)
    time.sleep(1)
    r.say("Find similar samples: " + str(r.call("ui.click", {"target": "menu:Find similar samples"}).get("error", "clicked")))
    time.sleep(25)
    r.picture("similar")
    r.answers("Find similar samples (25 s)")
r.end()
index = list((OUT / "similar" / "profile").rglob("browser-similar.idx"))
data = index[0].read_bytes() if index else b""
print("the index holds", [f for f in FILES if f.encode() in data])
if len([f for f in FILES if f.encode() in data]) != 3:
    red.append("Find similar samples did not finish the folder")

print(json.dumps({"red": red}, indent=1))
sys.exit(1 if red else 0)
