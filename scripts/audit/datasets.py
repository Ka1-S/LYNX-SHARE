#!/usr/bin/env python3
"""datasets.py: the labelled sets of the 0.1.35 audit, fetched as small subsets (helper of audit-datasets.sh, round 190wi).

Every set lands in ``<data>/<set>/`` (default /mnt/e/lynx-work/audit035/data, never the repository, never /tmp) with:
  LICENCE.txt        licence name + URL + the owner rule (internal evaluation only, nothing shipped or committed)
  SOURCE.json        URLs, fetch date, archive sizes, the subset rule
  CHECKSUMS.sha256   sha256 of every file written (``sha256sum -c`` compatible)
  MANIFEST-<tool>.tsv  ready for ``audit-smart.py <tool> MANIFEST-<tool>.tsv`` (header ``audio<TAB>reference[<TAB>mode]``)

Large archives are never downloaded whole: zip members are read through HTTP range requests (``RangeFile`` + zipfile),
and only the bytes of the excerpt are inflated (as 190wg's MUSDB fetch). Tar archives (BabySlakh, 880 MB) are streamed.

    python3 datasets.py plan [--sets a,b] [--data DIR]          sizes, licences, URLs (no network)
    python3 datasets.py fetch <set> [--n N] [--seconds S] [--data DIR]
    python3 datasets.py check-urls [--sets a,b]                  HEAD / range probe of every URL (small requests)
    python3 datasets.py --selftest
The free-space guard is in audit-datasets.sh (refuses below 60 GB free on the data drive).
"""
from __future__ import annotations

import argparse
import csv
import datetime as dt
import hashlib
import importlib.util
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import zipfile
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402

import auditlib  # noqa: E402

UA = {"User-Agent": "audio-eval-client"}
DATA = Path(os.environ.get("AUDIT035_DATA", str(auditlib.AUDIT_ROOT / "data")))
OWNER_RULE = ("Owner decision 2026-12-06 (audit 0.1.35 framework §9.2): research-licence data is used for INTERNAL "
              "evaluation only; nothing is shipped, committed or redistributed; delete or compress after the wave.")

SETS = {
    "musdb18hq-test": {
        "tools": ["stems"], "licence": "MUSDB18-HQ: academic / non-commercial research use (see the Zenodo record)",
        "licence_url": "https://zenodo.org/records/3338373", "url": "https://zenodo.org/records/3338373/files/musdb18hq.zip",
        "rule": "test split, N tracks (default the 8 of 190wg), seconds 30–90 of each stem", "est_mb_per_item": 52, "n": 8},
    "maestro-subset": {
        "tools": ["audio2midi"], "licence": "MAESTRO v3.0.0: CC BY-NC-SA 4.0",
        "licence_url": "https://magenta.tensorflow.org/datasets/maestro",
        "url": "https://storage.googleapis.com/magentadata/datasets/maestro/v3.0.0/maestro-v3.0.0.zip",
        "csv": "https://storage.googleapis.com/magentadata/datasets/maestro/v3.0.0/maestro-v3.0.0.csv",
        "midi": "https://storage.googleapis.com/magentadata/datasets/maestro/v3.0.0/maestro-v3.0.0-midi.zip",
        "rule": "test split, N performances spread over the list, 30 s from second 10, notes cropped (mode harmony)",
        "est_mb_per_item": 11, "n": 20},
    "egmd-subset": {
        "tools": ["audio2midi"], "licence": "E-GMD v1.0.0: CC BY 4.0", "licence_url": "https://magenta.tensorflow.org/datasets/e-gmd",
        "url": "https://storage.googleapis.com/magentadata/datasets/e-gmd/v1.0.0/e-gmd-v1.0.0.zip",
        "csv": "https://storage.googleapis.com/magentadata/datasets/e-gmd/v1.0.0/e-gmd-v1.0.0.csv",
        "rule": "test split beats, N clips over different kits, at most 30 s (mode drums)", "est_mb_per_item": 6, "n": 20},
    "guitarset": {
        "tools": ["audio2midi"], "licence": "GuitarSet: CC BY 4.0", "licence_url": "https://zenodo.org/records/3371780",
        "url": "https://zenodo.org/records/3371780/files/audio_mono-mic.zip",
        "annotations": "https://zenodo.org/records/3371780/files/annotation.zip",
        "rule": "N recordings (mono mic), 30 s, note_midi annotations → notes (mode melody for solos, harmony for comps)",
        "est_mb_per_item": 3, "n": 20, "fixed_mb": 40},
    "slakh-baby": {
        "tools": ["audio2midi"], "licence": "Slakh2100 / BabySlakh: CC BY 4.0", "licence_url": "https://zenodo.org/records/4603870",
        "url": "https://zenodo.org/records/4603870/files/babyslakh_16k.tar.gz",
        "rule": "BabySlakh (the first 20 Slakh tracks, 16 kHz): the mix, 30 s from second 10, all pitched sources (no drums)",
        "est_mb_per_item": 2, "n": 20, "download_mb": 882},
    "giantsteps-tempo": {
        "tools": ["tempo"], "licence": "GiantSteps tempo annotations: CC BY-SA 4.0 (audio: Beatport previews, local only)",
        "licence_url": "https://github.com/GiantSteps/giantsteps-tempo-dataset",
        "url": "https://github.com/GiantSteps/giantsteps-tempo-dataset/archive/refs/heads/master.zip",
        "audio": "https://www.cp.jku.at/datasets/giantsteps/backup/",
        "rule": "N excerpts (2-minute previews) with their v2 tempo; md5-checked; mp3 → WAV with ffmpeg", "est_mb_per_item": 21, "n": 200},
    "giantsteps-key": {
        "tools": ["key"], "licence": "GiantSteps key annotations: CC BY-SA 4.0 (audio: Beatport previews, local only)",
        "licence_url": "https://github.com/GiantSteps/giantsteps-key-dataset",
        "url": "https://github.com/GiantSteps/giantsteps-key-dataset/archive/refs/heads/master.zip",
        "audio": "https://www.cp.jku.at/datasets/giantsteps/backup/",
        "rule": "N previews with their key; md5-checked; mp3 → WAV with ffmpeg", "est_mb_per_item": 21, "n": 40},
    "ebu-loudness": {
        "tools": ["loudness"], "licence": "generated by loudness.py (EBU Tech 3341 cases 1–5, Tech 3342 cases 1–4 by their definition)",
        "licence_url": "https://tech.ebu.ch/publications/tech3341",
        "url": "generated",
        "rule": "1 kHz stereo sines; the EBU's own set (authentic programme, true-peak cases) is a manual download: the site "
                "refuses scripted clients (403); put its WAVs in <data>/ebu-loudness/official/ and re-run fetch",
        "est_mb_per_item": 20, "n": 9},
    # round 191d (NOTES-SWEEP B48): real songs the smart tools got wrong in a round, kept as regression rows (key only
    # where the song has no steady tempo). Each row: file name, source URL, licence, reference key, optional local copy.
    "lynx-regressions": {
        "tools": ["key"], "licence": "per row (see REGRESSION_ROWS): CC BY / CC0 music from Wikimedia Commons",
        "licence_url": "https://commons.wikimedia.org/wiki/Commons:Licensing",
        "url": "per row", "rule": "every row of REGRESSION_ROWS, whole file, converted to stereo WAV with ffmpeg",
        "est_mb_per_item": 35, "n": 1},
    "vctk-demand": {
        "tools": [], "licence": "VCTK-DEMAND (Valentini 2017): CC BY 4.0", "licence_url": "https://datashare.ed.ac.uk/handle/10283/2791",
        "url": "manual", "rule": "noisy / clean test sets: the DataShare links answer with an HTML page to scripted clients; "
                                 "download the two test zips by hand into <data>/vctk-demand/ (≈ 150 MB)", "est_mb_per_item": 0, "n": 0},
}


# round 191d (NOTES-SWEEP B48): songs a round saw the analyser get wrong. "local" = a copy already on this PC (no request).
REGRESSION_ROWS = [
    {"name": "gymnopedie-no1", "key": "D major", "tempo": "free",
     "title": "Gymnopedie No. 1 (Erik Satie, performed by Kevin MacLeod)", "licence": "CC BY 3.0 (Kevin MacLeod, incompetech.com)",
     "page": "https://commons.wikimedia.org/wiki/File:Gymnopedie_No._1..ogg",
     "url": "https://upload.wikimedia.org/wikipedia/commons/b/b7/Gymnopedie_No._1..ogg",
     "local": "/mnt/e/lynx-work/linkimport035_190xa/winrun/live/live190xa/Downloaded/Gymnopedie No. 1..ogg",
     "seen": "round 190xa: LYNX's Analyse sample said E minor / 117 BPM at low confidence (D major, free tempo)"},
]


# ---------------------------------------------------------------------------------------------------------- range IO
class RangeFile(io.RawIOBase):
    """A seekable read-only file over HTTP range requests (or a local path, for the self-test), 1 MB read-ahead."""

    def __init__(self, url, block=1 << 20):
        self.url, self.block, self.pos, self.cache = url, block, 0, {}
        self.local = not url.startswith(("http://", "https://"))
        if self.local:
            self.size = os.path.getsize(url)
        else:
            r = urllib.request.urlopen(urllib.request.Request(url, headers=dict(UA, Range="bytes=0-0")), timeout=60)
            self.size = int(r.headers["Content-Range"].split("/")[-1])
            r.close()
        self.fetched = 0

    def readable(self):
        return True

    def seekable(self):
        return True

    def tell(self):
        return self.pos

    def seek(self, off, whence=0):
        self.pos = off if whence == 0 else self.pos + off if whence == 1 else self.size + off
        return self.pos

    def _block(self, i):
        if i not in self.cache:
            a, b = i * self.block, min(self.size, (i + 1) * self.block) - 1
            if self.local:
                with open(self.url, "rb") as f:
                    f.seek(a)
                    data = f.read(b - a + 1)
            else:
                req = urllib.request.Request(self.url, headers=dict(UA, Range=f"bytes={a}-{b}"))
                data = urllib.request.urlopen(req, timeout=120).read()
            self.fetched += len(data)
            if len(self.cache) > 64:
                self.cache.clear()
            self.cache[i] = data
        return self.cache[i]

    def readinto(self, b):
        if self.pos >= self.size:
            return 0
        i, off = divmod(self.pos, self.block)
        data = self._block(i)[off:off + len(b)]
        b[:len(data)] = data
        self.pos += len(data)
        return len(data)


def remote_zip(url):
    return zipfile.ZipFile(io.BufferedReader(RangeFile(url), 1 << 20))


def wav_excerpt_from_stream(stream, start_s, seconds):
    """(samples float [n, ch], rate) of seconds [start, start+len) of a PCM WAV read from a forward stream: only the
    bytes up to the excerpt's end are read (and so inflated / downloaded)."""
    head = stream.read(1 << 16)
    if head[:4] != b"RIFF":
        raise ValueError("not a WAV member")
    pos, fmt = 12, None
    while pos + 8 <= len(head):
        cid, size = head[pos:pos + 4], int.from_bytes(head[pos + 4:pos + 8], "little")
        if cid == b"fmt ":
            tag, ch, rate = (int.from_bytes(head[pos + 8:pos + 10], "little"), int.from_bytes(head[pos + 10:pos + 12], "little"),
                             int.from_bytes(head[pos + 12:pos + 16], "little"))
            bits = int.from_bytes(head[pos + 22:pos + 24], "little")
            fmt = (tag, ch, rate, bits)
        if cid == b"data":
            break
        pos += 8 + size + (size & 1)
    if fmt is None:
        raise ValueError("no fmt chunk in the first 64 KB")
    tag, ch, rate, bits = fmt
    bpf = ch * bits // 8
    data0 = pos + 8
    a, n = int(start_s * rate) * bpf, (int(seconds * rate) if seconds else 10 ** 12) * bpf
    need = data0 + a + n
    buf = bytearray(head)
    while len(buf) < need:
        c = stream.read(1 << 20)
        if not c:
            break
        buf += c
    raw = bytes(buf[data0 + a:need])
    raw = raw[:len(raw) // bpf * bpf]
    if bits == 16:
        x = np.frombuffer(raw, "<i2").astype(np.float64) / 32768.0
    elif bits == 24:
        u = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((u[:, 0] | (u[:, 1] << 8) | (u[:, 2] << 16)) << 8 >> 8) / 8388608.0
    elif tag == 3 and bits == 32:
        x = np.frombuffer(raw, "<f4").astype(np.float64)
    else:
        raise ValueError(f"{bits}-bit format {tag}")
    return x.reshape(-1, ch), rate


# ---------------------------------------------------------------------------------------------------------- helpers
def smart():
    spec = importlib.util.spec_from_file_location("audit_smart", Path(__file__).with_name("audit-smart.py"))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def crop_notes(notes, start, seconds):
    out = []
    for n in notes:
        s, e = n["t"], n["t"] + n["len"]
        if e <= start or s >= start + seconds:
            continue
        s2, e2 = max(s, start), min(e, start + seconds)
        if s < start:  # a note held into the excerpt has no onset in it: dropped (onset metrics)
            continue
        out.append({"t": round(s2 - start, 6), "len": round(e2 - s2, 6), "key": n["key"], "vel": n.get("vel", 100)})
    return out


def spread(rows, n):
    if n >= len(rows):
        return rows
    step = len(rows) / n
    return [rows[int(i * step)] for i in range(n)]


def get_bytes(url):
    if not url.startswith(("http://", "https://")):
        return Path(url).read_bytes()
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=300).read()


class SetWriter:
    def __init__(self, data, name):
        self.dir = Path(data) / name
        self.dir.mkdir(parents=True, exist_ok=True)
        self.name, self.spec = name, SETS[name]
        self.written, self.manifests = [], {}

    def wav(self, rel, x, rate):
        p = self.dir / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        auditlib.write_wav(p, x, rate, 16)
        self.written.append(p)
        return rel

    def text(self, rel, s):
        p = self.dir / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(s)
        self.written.append(p)
        return rel

    def row(self, tool, audio, ref, mode=None):
        self.manifests.setdefault(tool, []).append((audio, ref, mode))

    def finish(self, extra=None):
        (self.dir / "LICENCE.txt").write_text(f"{self.spec['licence']}\n{self.spec['licence_url']}\n\n{OWNER_RULE}\n")
        for tool, rows in self.manifests.items():
            has_mode = any(m for _, _, m in rows)
            lines = ["audio\treference" + ("\tmode" if has_mode else "")]
            lines += [f"{a}\t{r}" + (f"\t{m or ''}" if has_mode else "") for a, r, m in rows]
            (self.dir / f"MANIFEST-{tool}.tsv").write_text("\n".join(lines) + "\n")
        with open(self.dir / "CHECKSUMS.sha256", "w") as f:
            for p in sorted(set(self.written)):
                if p.exists():
                    f.write(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(self.dir)}\n")
        src = {"set": self.name, "urls": {k: v for k, v in self.spec.items() if k in ("url", "csv", "midi", "annotations", "audio")},
               "rule": self.spec["rule"], "fetched": dt.datetime.now().isoformat(timespec="seconds"),
               "files": len(set(self.written)), "bytes": sum(p.stat().st_size for p in set(self.written) if p.exists())}
        src.update(extra or {})
        auditlib.write_json(self.dir / "SOURCE.json", src)
        print(f"{self.name}: {src['files']} files, {src['bytes'] / 1e6:.1f} MB in {self.dir}")
        return src


# ---------------------------------------------------------------------------------------------------------- fetchers
MUSDB_TRACKS = ["Al James - Schoolboy Facination", "Zeno - Signs", "Moosmusic - Big Dummy Shake",
                "Signe Jakobsen - What Have You Done To Me", "PR - Oh No", "Little Chicago's Finest - My Own",
                "The Easton Ellises - Falcon 69", "Bobby Nobody - Stitch Up"]


def fetch_musdb(w, n, seconds, url=None):
    zf = remote_zip(url or w.spec["url"])
    names = sorted({m.split("/")[1] for m in zf.namelist() if m.startswith("test/") and m.count("/") >= 2})
    pick = [t for t in MUSDB_TRACKS if t in names][:n]
    pick += [t for t in spread(names, n) if t not in pick][:max(0, n - len(pick))]
    for t in pick:
        d = re.sub(r"[^A-Za-z0-9_-]+", "_", t)
        start = 30.0
        for stem in ("mixture", "drums", "bass", "other", "vocals"):
            with zf.open(f"test/{t}/{stem}.wav") as s:
                x, rate = wav_excerpt_from_stream(s, start, seconds)
            if len(x) < int(seconds * rate * 0.9) and stem == "mixture":
                start = 0.0  # a short song: from the start
                with zf.open(f"test/{t}/{stem}.wav") as s:
                    x, rate = wav_excerpt_from_stream(s, start, seconds)
            w.wav(f"{d}/mixture.wav" if stem == "mixture" else f"{d}/ref/{stem}.wav", x, rate)
        w.row("stems", f"{d}/mixture.wav", f"{d}/ref")
    return {"tracks": pick, "seconds": seconds}


def fetch_maestro(w, n, seconds):
    rows = list(csv.DictReader(io.StringIO(get_bytes(w.spec["csv"]).decode())))
    rows = spread(sorted((r for r in rows if r["split"] == "test"), key=lambda r: r["audio_filename"]), n)
    az, mz = remote_zip(w.spec["url"]), zipfile.ZipFile(io.BytesIO(get_bytes(w.spec["midi"])))
    sm = smart()
    mnames = {Path(m).name: m for m in mz.namelist()}
    anames = {Path(m).name: m for m in az.namelist()}
    for r in rows:
        stem = Path(r["audio_filename"]).stem
        with az.open(anames[Path(r["audio_filename"]).name]) as s:
            x, rate = wav_excerpt_from_stream(s, 10.0, seconds)
        tmp = w.dir / "_tmp.mid"
        tmp.write_bytes(mz.read(mnames[Path(r["midi_filename"]).name]))
        notes = crop_notes(sm.read_midi(tmp), 10.0, seconds)
        tmp.unlink()
        w.wav(f"audio/{stem}.wav", x, rate)
        w.text(f"ref/{stem}.json", json.dumps(notes))
        w.row("audio2midi", f"audio/{stem}.wav", f"ref/{stem}.json", "harmony")
    return {"rows": len(rows)}


def fetch_egmd(w, n, seconds):
    rows = list(csv.DictReader(io.StringIO(get_bytes(w.spec["csv"]).decode())))
    rows = [r for r in rows if r["split"] == "test" and r["beat_type"] == "beat"]
    seen, pick = set(), []
    for r in sorted(rows, key=lambda r: (r["kit_name"], r["audio_filename"])):
        if r["kit_name"] not in seen:
            seen.add(r["kit_name"])
            pick.append(r)
    pick = spread(pick, n)
    zf = remote_zip(w.spec["url"])
    names = {m.split("/", 1)[-1]: m for m in zf.namelist()}
    sm = smart()
    for r in pick:
        stem = Path(r["audio_filename"]).stem
        with zf.open(names[r["audio_filename"]]) as s:
            x, rate = wav_excerpt_from_stream(s, 0.0, seconds)
        tmp = w.dir / "_tmp.mid"
        tmp.write_bytes(zf.read(names[r["midi_filename"]]))
        notes = crop_notes(sm.read_midi(tmp), 0.0, seconds)
        tmp.unlink()
        w.wav(f"audio/{stem}.wav", x, rate)
        w.text(f"ref/{stem}.json", json.dumps(notes))
        w.row("audio2midi", f"audio/{stem}.wav", f"ref/{stem}.json", "drums")
    return {"kits": len(seen)}


def jams_notes(jams):
    notes = []
    for ann in jams.get("annotations", []):
        if ann.get("namespace") == "note_midi":
            for o in ann.get("data", []):
                notes.append({"t": float(o["time"]), "len": float(o["duration"]), "key": float(o["value"])})
    return sorted(notes, key=lambda n: (n["t"], n["key"]))


def fetch_guitarset(w, n, seconds, audio_url=None, ann_url=None):
    az = zipfile.ZipFile(io.BytesIO(get_bytes(ann_url or w.spec["annotations"])))
    jams = {Path(m).stem: m for m in az.namelist() if m.endswith(".jams")}
    zf = remote_zip(audio_url or w.spec["url"])
    wavs = sorted(m for m in zf.namelist() if m.endswith("_mic.wav"))
    for m in spread(wavs, n):
        stem = Path(m).stem[:-len("_mic")]
        if stem not in jams:
            continue
        with zf.open(m) as s:
            x, rate = wav_excerpt_from_stream(s, 0.0, seconds)
        notes = crop_notes(jams_notes(json.loads(az.read(jams[stem]))), 0.0, seconds)
        w.wav(f"audio/{stem}.wav", x, rate)
        w.text(f"ref/{stem}.json", json.dumps(notes))
        w.row("audio2midi", f"audio/{stem}.wav", f"ref/{stem}.json", "melody" if stem.endswith("solo") else "harmony")
    return {}


def fetch_slakh(w, n, seconds):
    sm = smart()
    tracks = {}
    req = urllib.request.Request(w.spec["url"], headers=UA)
    with urllib.request.urlopen(req, timeout=600) as r, tarfile.open(fileobj=r, mode="r|gz") as tf:
        for ti in tf:
            parts = ti.name.split("/")
            if not ti.isfile() or len(parts) < 3:
                continue
            tr = parts[-2] if parts[-1] in ("mix.wav", "all_src.mid") else None
            if tr is None or (tr not in tracks and len(tracks) >= n):
                continue
            tracks.setdefault(tr, {})[parts[-1]] = tf.extractfile(ti).read()
    for tr, f in sorted(tracks.items()):
        if "mix.wav" not in f or "all_src.mid" not in f:
            continue
        x, rate = wav_excerpt_from_stream(io.BytesIO(f["mix.wav"]), 10.0, seconds)
        tmp = w.dir / "_tmp.mid"
        tmp.write_bytes(f["all_src.mid"])
        notes = crop_notes([nn for nn in sm.read_midi(tmp) if nn.get("ch") != 9], 10.0, seconds)  # no GM drum channel
        tmp.unlink()
        w.wav(f"audio/{tr}.wav", x, rate)
        w.text(f"ref/{tr}.json", json.dumps(notes))
        w.row("audio2midi", f"audio/{tr}.wav", f"ref/{tr}.json", "harmony")
    return {"tracks": sorted(tracks)}


def fetch_giantsteps(w, n, kind):
    zf = zipfile.ZipFile(io.BytesIO(get_bytes(w.spec["url"])))
    if kind == "tempo":
        ann = {Path(m).stem.split(".")[0]: m for m in zf.namelist() if "/annotations_v2/tempo/" in m and m.endswith(".bpm")}
        ann = ann or {Path(m).stem.split(".")[0]: m for m in zf.namelist() if "/annotations/tempo/" in m and m.endswith(".bpm")}
    else:
        ann = {Path(m).stem.split(".")[0]: m for m in zf.namelist() if "/annotations/key/" in m and m.endswith(".key")}
    md5 = {Path(m).stem.split(".")[0]: zf.read(m).decode().split()[0] for m in zf.namelist() if "/md5/" in m and m.endswith(".md5")}
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise SystemExit("ffmpeg is needed to convert the mp3 previews")
    got = 0
    for gid in spread(sorted(ann), n):
        val = zf.read(ann[gid]).decode(errors="replace").strip().split("\n")[0].strip()
        mp3 = w.dir / "mp3" / f"{gid}.mp3"
        mp3.parent.mkdir(parents=True, exist_ok=True)
        if not mp3.exists():
            try:
                data = get_bytes(w.spec["audio"] + f"{gid}.LOFI.mp3")
            except Exception:  # noqa: BLE001
                continue
            if gid in md5 and hashlib.md5(data).hexdigest() != md5[gid]:
                print(f"md5 mismatch {gid}: skipped")
                continue
            mp3.write_bytes(data)
        wav = w.dir / "audio" / f"{gid}.wav"
        wav.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([ffmpeg, "-nostdin", "-loglevel", "error", "-y", "-i", str(mp3), "-ac", "2", str(wav)], check=True)
        mp3.unlink()
        w.written.append(wav)
        w.row(kind, f"audio/{gid}.wav", val)
        got += 1
    return {"items": got}


def fetch_ebu(w, n, seconds):
    import loudness
    exp = loudness.gen_ebu(w.dir / "generated")
    for e in exp:
        w.written.append(w.dir / "generated" / e["file"])
        ref = f"I={e['expected']}" if e["metric"] == "I" else f"LRA={e['expected']}"
        w.row("loudness", f"generated/{e['file']}", ref)
    off = w.dir / "official"
    if off.is_dir():
        for f in sorted(off.glob("*.wav")):
            w.row("loudness", f"official/{f.name}", "-")
    return {"cases": [e["case"] for e in exp]}


def fetch_regressions(w, rows=None):
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise SystemExit("ffmpeg is needed to convert the regression songs")
    got, licences = 0, []
    for r in rows or REGRESSION_ROWS:
        src = r["local"] if r.get("local") and Path(r["local"]).exists() else None
        raw = w.dir / "src" / Path(r["url"]).name
        if not src:
            raw.parent.mkdir(parents=True, exist_ok=True)
            raw.write_bytes(get_bytes(r["url"]))
            src = str(raw)
        wav = w.dir / "audio" / f"{r['name']}.wav"
        wav.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([ffmpeg, "-nostdin", "-loglevel", "error", "-y", "-i", src, "-ac", "2", str(wav)], check=True)
        if raw.exists():
            raw.unlink()
        w.written.append(wav)
        w.row("key", f"audio/{r['name']}.wav", r["key"])
        licences.append(f"{r['name']}: {r['title']}, {r['licence']}, {r['page']}")
        got += 1
    return {"items": got, "rows": licences}


def fetch(name, data, n=None, seconds=30.0):
    w = SetWriter(data, name)
    spec = SETS[name]
    n = n or spec["n"]
    if name == "musdb18hq-test":
        extra = fetch_musdb(w, n, seconds if seconds != 30.0 else 60.0)
    elif name == "maestro-subset":
        extra = fetch_maestro(w, n, seconds)
    elif name == "egmd-subset":
        extra = fetch_egmd(w, n, seconds)
    elif name == "guitarset":
        extra = fetch_guitarset(w, n, seconds)
    elif name == "slakh-baby":
        extra = fetch_slakh(w, n, seconds)
    elif name in ("giantsteps-tempo", "giantsteps-key"):
        extra = fetch_giantsteps(w, n, name.split("-")[1])
    elif name == "ebu-loudness":
        extra = fetch_ebu(w, n, seconds)
    elif name == "lynx-regressions":
        extra = fetch_regressions(w)
    else:
        raise SystemExit(f"{name}: {spec['rule']}")
    return w.finish(extra)


def plan_mb(name, n=None):
    s = SETS[name]
    return s.get("fixed_mb", 0) + s["est_mb_per_item"] * (n or s["n"])


def plan(names, data):
    print(f"data folder: {data}")
    print("set\titems\test_MB_kept\tdownload\tlicence\turl")
    tot = 0
    for k in names:
        s = SETS[k]
        mb = plan_mb(k)
        tot += mb
        dl = f"{s['download_mb']} MB whole" if "download_mb" in s else ("range reads ≈ kept size" if s["url"].endswith(".zip") else s["url"])
        print(f"{k}\t{s['n']}\t{mb}\t{dl}\t{s['licence']}\t{s['url']}")
    print(f"total ≈ {tot / 1000:.1f} GB kept (budget ≤ 14 GB, D.md §6)")
    return tot


def check_urls(names):
    bad = 0
    for k in names:
        for key in ("url", "csv", "midi", "annotations"):
            u = SETS[k].get(key, "")
            if not u.startswith("http"):
                continue
            try:
                r = urllib.request.urlopen(urllib.request.Request(u, headers=dict(UA, Range="bytes=0-0")), timeout=30)
                print(f"OK {r.status} {k}.{key} {r.headers.get('Content-Range', '')} {u}")
            except Exception as ex:  # noqa: BLE001
                bad += 1
                print(f"FAIL {k}.{key} {type(ex).__name__}: {ex} {u}")
    return bad


# ---------------------------------------------------------------------------------------------------------- self-test
def selftest():
    with auditlib.SelfTest("datasets") as t:
        d = t.tmp
        # a fake MUSDB zip: two test tracks of 3 s (stored + deflated members)
        z = d / "musdb.zip"
        with zipfile.ZipFile(z, "w") as zf:
            for i, name in enumerate(["Zeno - Signs", "Other Song"]):
                for stem in ("mixture", "drums", "bass", "other", "vocals"):
                    b = io.BytesIO()
                    p = d / "tmp.wav"
                    auditlib.write_wav(p, np.stack([auditlib.sine(220 * (i + 1), 3, 8000, 0.3)] * 2, 1), 8000, 16)
                    zf.write(p, f"test/{name}/{stem}.wav", compress_type=zipfile.ZIP_DEFLATED if i else zipfile.ZIP_STORED)
                    del b
        rf = RangeFile(str(z), block=4096)
        zz = zipfile.ZipFile(io.BufferedReader(rf, 4096))
        with zz.open("test/Zeno - Signs/vocals.wav") as s:
            x, rate = wav_excerpt_from_stream(s, 1.0, 1.0)
        t.check(rate == 8000 and x.shape == (8000, 2), f"excerpt shape {x.shape}")
        t.check(abs(x[0, 0] - 0.3 * np.sin(2 * np.pi * 220 * 1.0)) < 1e-3, "excerpt starts at second 1")
        w = SetWriter(d / "data", "musdb18hq-test")
        extra = fetch_musdb(w, 2, 1.0, url=str(z))
        src = w.finish(extra)
        man = (d / "data" / "musdb18hq-test" / "MANIFEST-stems.tsv").read_text().splitlines()
        t.check(man[0] == "audio\treference" and len(man) == 3 and man[1].startswith("Zeno_-_Signs/mixture.wav\tZeno_-_Signs/ref"),
                f"manifest {man}")
        t.check(src["files"] == 10 and (d / "data" / "musdb18hq-test" / "LICENCE.txt").read_text().count("INTERNAL") == 1,
                "licence + 10 files")
        ok = subprocess.run(["sha256sum", "-c", "--quiet", "CHECKSUMS.sha256"], cwd=d / "data" / "musdb18hq-test").returncode
        t.check(ok == 0, "CHECKSUMS.sha256 verifies")
        # GuitarSet-like: JAMS notes, cropped
        jam = {"annotations": [{"namespace": "note_midi", "data": [{"time": 0.5, "duration": 1.0, "value": 64.2},
                                                                   {"time": 40.0, "duration": 1.0, "value": 60}]}]}
        t.check(len(crop_notes(jams_notes(jam), 0, 30)) == 1, "JAMS notes cropped to the excerpt")
        t.check(crop_notes([{"t": 9.0, "len": 2.0, "key": 60}], 10.0, 5.0) == [], "a note held into the excerpt is dropped")
        # EBU generated set → loudness manifest
        w2 = SetWriter(d / "data", "ebu-loudness")
        w2.finish(fetch_ebu(w2, 0, 0))
        lm = (d / "data" / "ebu-loudness" / "MANIFEST-loudness.tsv").read_text().splitlines()
        t.check(len(lm) == 10 and lm[1].endswith("\tI=-23.0"), f"EBU manifest {lm[:2]}")
        t.check(plan(list(SETS), d) < 14000, "planned sizes fit the 14 GB budget")
        # (round 191d, B48) the regression rows: a local source -> WAV + key manifest, no request
        if shutil.which("ffmpeg"):
            src = d / "tone.wav"
            auditlib.write_wav(src, np.stack([auditlib.sine(293.66, 1, 8000, 0.3)] * 2, 1), 8000, 16)
            w3 = SetWriter(d / "data", "lynx-regressions")
            w3.finish(fetch_regressions(w3, [{"name": "tone", "key": "D major", "title": "t", "licence": "CC0", "page": "p",
                                              "url": "https://invalid.example/none.ogg", "local": str(src)}]))
            km = (d / "data" / "lynx-regressions" / "MANIFEST-key.tsv").read_text().splitlines()
            t.check(km == ["audio\treference", "audio/tone.wav\tD major"], f"regression manifest {km}")
        t.check(any(r["name"] == "gymnopedie-no1" and r["key"] == "D major" for r in REGRESSION_ROWS), "Gymnopedie row (B48)")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["plan", "fetch", "check-urls"])
    ap.add_argument("set", nargs="?")
    ap.add_argument("--sets", help="comma list for plan / check-urls (default all)")
    ap.add_argument("--n", type=int, help="items (default per set)")
    ap.add_argument("--seconds", type=float, default=30.0, help="excerpt length (MUSDB default 60)")
    ap.add_argument("--data", default=str(DATA))
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        selftest()
    names = a.sets.split(",") if a.sets else list(SETS)
    if a.cmd == "plan":
        plan(names, a.data)
    elif a.cmd == "check-urls":
        return 1 if check_urls(names) else 0
    elif a.cmd == "fetch":
        if a.set not in SETS:
            ap.error(f"set: one of {', '.join(SETS)}")
        fetch(a.set, a.data, a.n, a.seconds)
    else:
        ap.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())
