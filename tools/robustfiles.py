#!/usr/bin/env python3
"""Damaged-file regression set (round 190wx, 0.1.35 robustness batch 7; audit W5's CRASHES.md G-1..G-9, L-1..L-9).

Every file is opened by a LYNX binary the way File > Open does (--convert190rm), or, for a sample or a SoundFont, played
by a one-channel .lynx (--export), under hard caps: an address-space cap (prlimit --as, default 4 GB), a file-size cap
(1.5 GB) and `timeout -k 5 <s>` (default 60 s). A run passes when LYNX ends by itself within the caps (it opened the
file, or refused it with a reason); it fails on a crash, a hang, a runaway allocation or a runaway write.

  robustfiles.py run --app <LYNX> [--dir <repro folder> ...] [--smoke] [--out results.jsonl] [--timeout 60]
      --dir    every file of these folders (the W5 repro folders hold the CRASHES.md files)
      --smoke  small damaged files made here (the CI job: deep JSON / XML, a clip that refers to itself, an SFZ that
               includes itself or doubles its defines, a WAV whose data size lies, MIDI without a time division, ...)
Exit code 1 when any run failed. Never run these files without the caps: some fill the disk or take the RAM.
"""
from __future__ import annotations

import argparse
import io
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from pathlib import Path

UNITY = 10000.0 / 12800.0
SOUNDFONT = {".sf2", ".sf3", ".sfz"}
AUDIO = {".wav", ".flac", ".ogg", ".wv", ".aif", ".aiff", ".mp3"}
PROJECT = {".lynx", ".flp", ".mmp", ".mmpz", ".dawproject", ".mid", ".midi", ".zip", ".als", ".band", ".blx", ".flm", ".json",
           ".mod", ".xm", ".s3m", ".it"}  # (round 191d: tracker modules too, the IT shared-samples seed)
RENDER = {"dw-wavof-frames-wrap.flp"}  # (a DirectWave zone is read when the channel plays)


def soundfont_project(path: Path, out: Path) -> Path:
    params = [0, 0, 0, 1, 1, -1, 0, 1, 1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 1, 0, 0, 64, 1, 0, 0, 0, 0]
    p = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
         "channels": [{"name": "sf", "instrument": "soundfont", "volume": UNITY, "pan": 0.0, "muted": False, "sample": str(path),
                       "mixer": 1, "modelParams": " ".join(str(x) for x in params)}],
         "patterns": [{"name": "P", "notes": [[0, 960, 0, 60, 0.8], [960, 960, 0, 64, 0.8]]}], "automations": [],
         "playlist": [[0, 0, 0, 3840, 0, 0, -1]], "mode": "song",
         "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []},
                   {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}]}
    out.write_text(json.dumps(p))
    return out


def clip_project(path: Path, out: Path) -> Path:
    p = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
         "channels": [{"name": "clip", "instrument": "audioClip", "volume": UNITY, "pan": 0.0, "muted": False, "sample": str(path), "mixer": 1}],
         "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [[0, 0, 0, 3840, 0, 1, 0]], "mode": "song",
         "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []},
                   {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}]}
    out.write_text(json.dumps(p))
    return out


# ------------------------------------------------------------------------------------------------ the smoke set
def wav(frames: int = 4410, data_size: int | None = None, rate: int = 44100) -> bytes:
    pcm = b"\x00\x10" * frames
    fmt = b"fmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16)
    data = b"data" + struct.pack("<I", len(pcm) if data_size is None else data_size) + pcm
    body = b"WAVE" + fmt + data
    return b"RIFF" + struct.pack("<I", len(body)) + body


def dawproject(xml: str) -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("project.xml", xml)
        z.writestr("metadata.xml", '<?xml version="1.0"?><MetaData/>')
    return buf.getvalue()


def smoke_set(d: Path) -> list[Path]:
    d.mkdir(parents=True, exist_ok=True)
    files: dict[str, bytes | str] = {
        "deep-json-60000.lynx": "[" * 60000 + "]" * 60000,
        "deep-json-in-object.lynx": '{"format":"lynx-project","version":1,"channels":' + "[" * 30000 + "]" * 30000 + "}",
        "deep-xml-60000.mmp": '<?xml version="1.0"?><lmms-project version="1.0"><song>' + "<a>" * 60000 + "</a>" * 60000 + "</song></lmms-project>",
        "self-reference.dawproject": dawproject(
            '<?xml version="1.0"?><Project version="1.0"><Structure/><Arrangement><Lanes id="L1"><Clips>'
            '<Clip time="0" duration="4" reference="L1"/></Clips></Lanes></Arrangement></Project>'),
        "deep-xml.dawproject": dawproject('<?xml version="1.0"?><Project version="1.0">' + "<a>" * 60000 + "</a>" * 60000 + "</Project>"),
        "include-self.sfz": '#include "include-self.sfz"\n#include "include-self.sfz"\n<region> sample=s.wav\n',
        "define-doubling.sfz": "#define $A0 xx\n" + "".join(f"#define $A{i} $A{i - 1}$A{i - 1}\n" for i in range(1, 40)) + "<region> sample=$A39.wav\n",
        "sample-is-folder.sfz": "<region> sample=.\n",
        "s.wav": wav(),
        "wav-datasize-2g.wav": wav(data_size=0x7FFFFFFF),
        "wav-rate-200m.wav": wav(data_size=0x7FFFFFFF, rate=200_000_000),
        "midi-division-zero.mid": b"MThd" + struct.pack(">IHHH", 6, 0, 1, 0) + b"MTrk" + struct.pack(">I", 12)
                                  + bytes([0, 0x90, 60, 100, 0x60, 0x80, 60, 0, 0, 0xFF, 0x2F, 0]),
    }
    # FL Studio projects with event floods (G-5: 65,536 channels and patterns; G-6: a million mixer-insert events)
    def flp(events: bytes) -> bytes:
        version = b"20.8.4.0\0"
        data = bytes([0xC7, len(version)]) + version + events
        return b"FLhd" + struct.pack("<IhHH", 6, 0, 1, 96) + b"FLdt" + struct.pack("<I", len(data)) + data
    flood = bytearray()
    for k in range(65536):
        flood += bytes([0x41, (k % 999) & 0xFF, (k % 999) >> 8, 0x40, k & 0xFF, k >> 8, 0x44, 1, 0])
    files["flp-channel-flood.flp"] = flp(bytes(flood))
    files["flp-insert-flood.flp"] = flp(bytes([0xEC, 0]) * 1_000_000)
    # a zipped package whose sample unpacks to 1 GiB of zeros (G-8, about 1 MB)
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr("bomb/bomb.lynx", json.dumps({"format": "lynx-project", "version": 1, "bpm": 120.0, "channels": [], "patterns": [], "playlist": [], "mixer": []}))
        with z.open("bomb/Samples/big.wav", "w", force_zip64=True) as w:
            block = bytes(1 << 20)
            for _ in range(1024):
                w.write(block)
    files["package-bomb-1g.zip"] = buf.getvalue()
    # a MIDI file of 1,000,000 note on / off pairs with running status (G-7, 3 MB)
    body = bytearray([0, 0x90])
    for _ in range(500_000):
        body += bytes([60, 100, 1, 60, 0, 1])
    body += bytes([0, 0xFF, 0x2F, 0])
    files["midi-flood.mid"] = b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(body)) + bytes(body)
    out = []
    for name, content in files.items():
        p = d / name
        p.write_bytes(content.encode() if isinstance(content, str) else content)
        if name != "s.wav":
            out.append(p)
    return out


# ------------------------------------------------------------------------------------------------ running one file
def run_one(app: Path, f: Path, work: Path, timeout: int, vcap_gb: float) -> dict:
    prof = work / "profile"
    if prof.exists():
        shutil.rmtree(prof)
    for sub in ("home", "cfg", "prof"):
        (prof / sub).mkdir(parents=True, exist_ok=True)
    ext = f.suffix.lower()
    if ext in SOUNDFONT or ext in AUDIO or f.name in RENDER:
        proj = f if f.name in RENDER else (soundfont_project(f, work / "case.lynx") if ext in SOUNDFONT else clip_project(f, work / "case.lynx"))
        out = work / "out.wav"
        args = ["--export", str(proj), str(out), "--no-warmup"]
    else:
        out = work / "out.lynx"
        args = ["--convert190rm", str(f), str(out)]
    report = Path(str(out) + ".txt")
    for p in (out, report):
        if p.exists():
            p.unlink()
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    env.update(HOME=str(prof / "home"), XDG_CONFIG_HOME=str(prof / "cfg"), LYNX_PROFILE_DIR=str(prof / "prof"), LYNX_TEST_MODE="1", LYNX_NO_FL="1")
    timing = work / "time.txt"
    cmd = ["bash", "-c", f"ulimit -f {1500 * 1024}; ulimit -c 0; exec \"$@\"", "run",
           "/usr/bin/time", "-f", "%e %M", "-o", str(timing),
           "timeout", "-k", "5", str(timeout), "prlimit", f"--as={int(vcap_gb * (1 << 30))}", "nice", "-n", "10", str(app), *args]
    t0 = time.time()
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace", env=env, cwd=work)
    wall = time.time() - t0
    rss_kb = 0
    if timing.exists():
        last = timing.read_text().strip().splitlines()[-1:] or [""]
        parts = last[0].split()
        rss_kb = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 0
    txt = report.read_text(errors="replace") if report.exists() else ""
    result = next((l for l in reversed(txt.splitlines()) if l.startswith("result=")), "")
    tail = (r.stderr or "")[-400:]
    rc = r.returncode
    disk = sum(p.stat().st_size for p in prof.rglob("*") if p.is_file())
    if rc in (124, 137) and wall >= timeout - 1:
        verdict = "hang"
    elif rc == 153 or "File size limit" in tail:
        verdict = "disk"
    elif "bad_alloc" in tail:
        verdict = "alloc"
    elif rc >= 128 or rc < 0 or "terminate called" in tail:
        verdict = "crash"
    elif result.startswith("result=OK"):
        verdict = "opened"
    elif result.startswith("result=ERROR"):
        verdict = "refused"
    else:
        verdict = "ended" if rc in (0, 1) else "crash"
    shutil.rmtree(prof, ignore_errors=True)
    for p in (out, report):
        if p.exists():
            p.unlink()
    return dict(file=f.name, verdict=verdict, ok=verdict in ("opened", "refused", "ended"), rc=rc, wall_s=round(wall, 2),
                rss_mb=round(rss_kb / 1024, 1), profile_mb=round(disk / 2 ** 20, 1), result=result[:200],
                stderr_tail=tail[-200:] if verdict not in ("opened", "refused", "ended") else "")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    run = sub.add_parser("run")
    run.add_argument("--app", required=True, type=Path)
    run.add_argument("--dir", action="append", type=Path, default=[])
    run.add_argument("--smoke", action="store_true")
    run.add_argument("--only", action="append", default=[], help="file names to run (default: all)")
    run.add_argument("--out", type=Path)
    run.add_argument("--timeout", type=int, default=60)
    run.add_argument("--vcap-gb", type=float, default=4.0)
    run.add_argument("--work", type=Path, help="scratch folder (default: a new temporary one, removed after)")
    a = ap.parse_args()

    work = a.work or Path(tempfile.mkdtemp(prefix="lynx-robustfiles-"))
    work.mkdir(parents=True, exist_ok=True)
    files: list[Path] = []
    for d in a.dir:
        files += sorted(p for p in d.iterdir() if p.is_file() and (p.suffix.lower() in PROJECT | SOUNDFONT | AUDIO) and p.name != "s.wav")
    if a.smoke:
        files += smoke_set(work / "smoke")
    if a.only:
        files = [f for f in files if f.name in a.only]
    failed = 0
    rows = []
    for f in files:
        if os.environ.get("LYNX_QUIETWAIT"):  # (a shared machine: a script that waits while a perf round measures)
            subprocess.run([os.environ["LYNX_QUIETWAIT"]])
        row = run_one(a.app.resolve(), f, work, a.timeout, a.vcap_gb)
        rows.append(row)
        failed += 0 if row["ok"] else 1
        print(json.dumps(row, ensure_ascii=False), flush=True)
    if a.out:
        a.out.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rows))
    if a.work is None:
        shutil.rmtree(work, ignore_errors=True)
    print(f"{len(rows) - failed} / {len(rows)} ended within the caps", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
