#!/usr/bin/env python3
"""audit-weirdinst.py: weird / hostile instrument, preset and plugin-state files against LYNX's own readers (G.md §4
robustness, audit 0.1.35 round 190ww lane L). Same model as ``audit-codecs.py weird``: every case is opened through an
existing headless route with a 60 s cap, under a hard memory cap (prlimit --as=4G around the LYNX process, timeout -k 5 60) and a file-size cap (a runaway allocation or a
runaway cache write ends the process, never the machine), and classified: loaded / refused / crash / hang / alloc
(over the memory cap or RSS > 2 GB) / disk (cache over 500 MB or the file-size cap hit).

Families and the route each takes (none of these readers has its own headless route):
  sf2 / sf3   SoundFont: a .lynx with one LYNX Soundfont channel ("instrument": "soundfont", "sample": <file>) → --export
  sfz         SFZ: the same channel (SoundFontLoad.cpp loads an .sfz as a one-preset font) → --export
  ncw         Kontakt NCW sample: an audio clip of the file (SampleLibrary's NcwAudioFormat) → --export
  codec       audio files whose length fields lie (WAV data size, RF64 ds64, AIFF COMM/SSND, FLAC STREAMINFO, WavPack,
              MP3 Xing, Ogg granule) → an audio clip → --export (the stream cache trusts the reader's length)
  state       FL-native plugin states as LYNX stores them (base64 "pluginState" of a channel, "state" of a mixer
              effect in a .lynx made by --projectjson from FL's own render-test .flp) mutated → --export
  flp         the same states inside the .flp (FL's plugin-state event 0xD5 = an .fst preset's payload) → --export
  dawproject  .lynxpreset / .lynxfx (JSON) and VST2 .fxp / .fxb / VST3 .vstpreset states inside a .dawproject → --projectjson
  als         Live sets: gzip bomb, nested racks (the device translators of .adg / .adv), huge groove pools → --projectjson
  target      cases aimed at the unchecked fields of untrusted-sizes.md (DirectWave wavOf wrap, SF3 raw-after-Ogg
              offsets, SF2 region product, 300 k presets, SFZ #define doubling / #include fan-out, Ogg granule, 43 k cues)
Not reachable headless (static review only, see untrusted-sizes.md): .gig, .nki, .dwp / .dwb files, .agr files, .scr.

Steps:
  gen <dir>                       write every case (+ the .lynx / .als / .dawproject around it) and <dir>/cases.json
  run <dir> [--range a:b] [--only name,...] [--family f] [--force]   run the cases → <dir>/weirdinst.jsonl (resumable)
  summary <dir> [--json out]      counts per family / verdict, the abnormal rows
Environment: LYNX_APP (binary), LYNX_RUN (runner, default lane L's run-capped.sh: Xvfb :202, test mode, own profile per
run, ulimit -v VCAP_KB / -f FCAP_KB), NOQW=1 skips quietwait. The profile's LYNX-cache *.pcm files are measured and
deleted after every run.

Examples:
  audit-weirdinst.py gen ~/lynx-scratch190ww/light/winst
  heavy.sh audit-weirdinst.py run ~/lynx-scratch190ww/light/winst
  audit-weirdinst.py summary ~/lynx-scratch190ww/light/winst --json evidence/G/_weird-inst/summary.json
  audit-weirdinst.py --selftest
"""
from __future__ import annotations

import argparse
import base64
import gzip
import importlib.util
import io
import json
import math
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import time
import zipfile
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent


def _load(name, file):
    s = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(s)
    sys.modules[name] = m
    s.loader.exec_module(m)
    return m


codecs = _load("audit_codecs", "audit-codecs.py")
sys.path.insert(0, str(HERE))
import flplib  # noqa: E402

APP = os.environ.get("LYNX_APP", "/mnt/e/lynx-work/audit035/tools-data/bin-190wi/LYNX")
RUN = os.environ.get("LYNX_RUN", "/mnt/e/lynx-work/190ww/light/s/run-capped.sh")
PROF = Path(os.environ.get("LYNX_PROF_ROOT", "/home/kauan/lynx-scratch190ww/light/prof"))
RUNS = Path(os.environ.get("LYNX_RUNS_DIR", "/home/kauan/lynx-scratch190ww/light/runs"))
FL = Path("/mnt/c/Program Files/Image-Line/FL Studio 2026")
RENDER_TESTS = FL / "Data/System/Render tests"
DAWPROJECT_BASE = Path("/mnt/e/lynx-work/dawproj190jf/e2e/rich.dawproject")
LIVE_SET = Path("/mnt/e/lynx-work/ableton/xml/DefaultLiveSet.xml")
BPM, PPQ = 120.0, 960
SIGNALS = {128 + 6: "SIGABRT", 128 + 9: "SIGKILL", 128 + 11: "SIGSEGV", 128 + 25: "SIGXFSZ (file-size cap)", 128 + 7: "SIGBUS",
           128 + 8: "SIGFPE", 128 + 4: "SIGILL", 128 + 14: "SIGALRM"}
STATE_PLUGINS = ["Directwave", "Sytrus", "Harmor", "FPC", "Slicex", "Fruity Slicer", "Patcher (generator)", "Gross Beat",
                 "Fruity Convolver", "Sakura", "FLEX", "Fruity Granulizer", "Drumaxx", "Ogun", "Beepmap", "Fruity Vocoder",
                 "Maximus", "Harmless", "Transporter", "Fruity Delay Bank"]
FLP_PLUGINS = ["Directwave", "Sytrus", "FPC", "Slicex", "Patcher (generator)", "Gross Beat", "Fruity Convolver", "FLEX"]


# ------------------------------------------------------------------------------------------------ small writers
def u16(v): return struct.pack("<H", v & 0xFFFF)
def u32(v): return struct.pack("<I", v & 0xFFFFFFFF)
def i32(v): return struct.pack("<i", v)


def chunk(cid: bytes, body: bytes, size: int | None = None) -> bytes:
    b = cid + u32(len(body) if size is None else size) + body
    return b + (b"\0" if len(body) % 2 else b"")


def sine16(n=2000, f=440.0, rate=44100) -> bytes:
    x = (np.sin(2 * np.pi * f * np.arange(n) / rate) * 12000).astype("<i2")
    return x.tobytes()


def sf2(**m) -> bytes:
    """A minimal valid SoundFont 2 (one sample, one instrument, one preset) with mutation hooks (see gen_sf2)."""
    n = m.get("frames", 2000)
    smpl = m.get("smpl_data", sine16(n) + b"\0" * 92)
    s = dict(start=0, end=n, ls=500, le=1500, rate=44100, pitch=60, corr=0, link=0, type=1)
    s.update(m.get("shdr", {}))
    shdr = b"S1".ljust(20, b"\0") + struct.pack("<IIIIIBbHH", s["start"] & 0xFFFFFFFF, s["end"] & 0xFFFFFFFF, s["ls"] & 0xFFFFFFFF,
                                                s["le"] & 0xFFFFFFFF, s["rate"] & 0xFFFFFFFF, s["pitch"] & 0xFF, s["corr"], s["link"] & 0xFFFF, s["type"] & 0xFFFF)
    eos = b"EOS".ljust(20, b"\0") + b"\0" * 26
    if m.get("shdr_raw") is not None:
        shdr, eos = m["shdr_raw"], b""
    igen = m.get("igen", [(43, 0 | 127 << 8), (54, 1), (53, m.get("sample_id", 0))])
    pgen = m.get("pgen", [(41, m.get("inst_id", 0))])
    phdr_rows = m.get("phdr", [("P1", 0, 0, 0)]) + ([] if m.get("no_term") else [("EOP", 0, 0, m.get("eop_bag", 1))])
    inst_rows = m.get("inst", [("I1", 0)]) + ([] if m.get("no_term") else [("EOI", m.get("eoi_bag", 1))])
    pbag_rows = m.get("pbag", [(0, 0)]) + ([] if m.get("no_term") else [(len(pgen), 0)])
    ibag_rows = m.get("ibag", [(0, 0)]) + ([] if m.get("no_term") else [(len(igen), 0)])
    phdr = b"".join(nm.encode().ljust(20, b"\0") + struct.pack("<HHHIII", p, bk, bag & 0xFFFF, 0, 0, 0) for nm, p, bk, bag in phdr_rows)
    inst = b"".join(nm.encode().ljust(20, b"\0") + u16(bag) for nm, bag in inst_rows)
    pbag = b"".join(u16(g) + u16(mo) for g, mo in pbag_rows)
    ibag = b"".join(u16(g) + u16(mo) for g, mo in ibag_rows)
    gens = lambda gl: b"".join(u16(o) + u16(a) for o, a in gl) + (b"" if m.get("no_term") else b"\0\0\0\0")
    mods = b"\0" * 10
    sz = m.get("sizes", {})
    pd = {"phdr": phdr, "pbag": pbag, "pmod": mods, "pgen": gens(pgen), "inst": inst, "ibag": ibag, "imod": mods, "igen": gens(igen),
          "shdr": shdr + (b"" if m.get("no_term") else eos)}
    if m.get("pdta_empty"):
        pd = {k: b"" for k in pd}
    pdta_body = b"pdta" + b"".join(chunk(k.encode(), v, sz.get(k)) for k, v in pd.items())
    info_body = b"INFO" + chunk(b"ifil", u16(2) + u16(m.get("minor", 1))) + chunk(b"isng", b"EMU8000\0") + chunk(b"INAM", b"audit\0")
    if m.get("deep_list"):
        inner = b""
        for _ in range(m["deep_list"]):
            inner = chunk(b"LIST", b"INFO" + inner)
        info_body += inner
    sdta_body = b"sdta" + chunk(b"smpl", smpl, sz.get("smpl")) + (chunk(b"sm24", b"\0" * (len(smpl) // 2), sz.get("sm24")) if m.get("sm24") else b"")
    body = b"sfbk" + chunk(b"LIST", info_body) + chunk(b"LIST", sdta_body, sz.get("sdta")) + ("" == "" and (b"" if m.get("no_pdta") else chunk(b"LIST", pdta_body, sz.get("pdta"))))
    return b"RIFF" + u32(m.get("riff_size", len(body))) + body


def ncw(frames=3000, channels=1, bits=16, rate=44100, **m) -> bytes:
    """A valid NCW (Ncw.cpp's layout: 120-byte header, block table, 512-frame blocks of raw values) + mutation hooks."""
    blocks = (frames + 511) // 512
    sig = bytes([0x01, 0xA8, 0x9E, 0xD6, 0x31, 0x01, 0x00, 0x00])
    x = (np.sin(2 * np.pi * 220 * np.arange(blocks * 512) / 44100.0) * 8000).astype(np.int64)
    width = m.get("width", 16)
    blk = []
    for b in range(blocks):
        body = b""
        for c in range(channels):
            vals = x[b * 512:(b + 1) * 512] & ((1 << width) - 1)
            packed = 0
            for i, v in enumerate(vals):
                packed |= int(v) << (i * width)
            data = packed.to_bytes(width * 512 // 8, "little")
            flags = m.get("flags", 0)
            body += u32(m.get("block_magic", 0x3E9A0C16)) + i32(0) + struct.pack("<hH", -width if not m.get("bad_width") else m["bad_width"], flags) + b"\0" * 4 + data
        blk.append(body)
    offs = [0]
    for b in blk:
        offs.append(offs[-1] + len(b))
    if m.get("reverse_table"):
        offs = offs[::-1]
    table = b"".join(u32(o) for o in offs)
    data = b"".join(blk)
    table_at, data_at = 120, 120 + len(table)
    head = sig + u16(channels) + u16(m.get("bits", bits)) + u32(m.get("rate", rate)) + u32(m.get("frames_field", frames)) \
        + u32(m.get("table_at", table_at)) + u32(m.get("data_at", data_at)) + u32(m.get("data_size", len(data)))
    head = head.ljust(120, b"\0")
    return head + table + data


def wav_bytes(frames=11025, rate=44100, data_size=None, riff_size=None, rf64_size=None) -> bytes:
    pcm = sine16(frames, 330, 44100)
    fmt = chunk(b"fmt ", struct.pack("<HHIIHH", 1, 1, rate & 0xFFFFFFFF, (rate * 2) & 0xFFFFFFFF, 2, 16))
    if rf64_size is not None:
        ds64 = chunk(b"ds64", struct.pack("<QQQI", 0xFFFFFFFF, rf64_size, rf64_size // 2, 0))
        return b"RF64" + u32(0xFFFFFFFF) + b"WAVE" + ds64 + fmt + b"data" + u32(0xFFFFFFFF) + pcm
    data = b"data" + u32(len(pcm) if data_size is None else data_size) + pcm
    body = b"WAVE" + fmt + data
    return b"RIFF" + u32(len(body) if riff_size is None else riff_size) + body


def aiff_bytes(frames=11025, num_frames_field=None, ssnd_size=None) -> bytes:
    pcm = (np.sin(2 * np.pi * 330 * np.arange(frames) / 44100) * 12000).astype(">i2").tobytes()
    # 80-bit extended 44100
    rate = bytes.fromhex("400EAC44000000000000")
    comm = b"COMM" + struct.pack(">I", 18) + struct.pack(">hIh", 1, frames if num_frames_field is None else num_frames_field, 16) + rate
    ssnd_body = struct.pack(">II", 0, 0) + pcm
    ssnd = b"SSND" + struct.pack(">I", len(ssnd_body) if ssnd_size is None else ssnd_size) + ssnd_body
    body = b"AIFF" + comm + ssnd
    return b"FORM" + struct.pack(">I", len(body)) + body


def ff_encode(src: Path, out: Path, args: list[str]) -> bool:
    r = subprocess.run([codecs.FFMPEG, "-v", "error", "-y", "-i", str(src), *args, str(out)], capture_output=True)
    return r.returncode == 0 and out.exists()


# ------------------------------------------------------------------------------------------------ projects around a file
def lynx_soundfont(path: Path, out: Path) -> Path:
    params = [0, 0, 0, 1, 1, -1, 0, 1, 1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 1, 0, 0, 64, 1, 0, 0, 0, 0]
    pat = [[0, 960, 0, 60, 0.8], [960, 960, 0, 64, 0.8]]
    p = {"format": "lynx-project", "version": 1, "savedBy": "0.1.34", "bpm": BPM, "beatsPerBar": 4, "currentPattern": 0,
         "channels": [{"name": "sf", "instrument": "soundfont", "volume": codecs.UNITY_VOLUME, "pan": 0.0, "muted": False,
                       "sample": str(path), "mixer": 1, "modelParams": " ".join(str(x) for x in params)}],
         "patterns": [{"name": "P", "notes": pat}], "automations": [], "playlist": [[0, 0, 0, 3840, 0, 0, -1]],
         "mixer": [{"name": "Master", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []},
                   {"name": "Insert 1", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []}],
         "mode": "song"}
    out.write_text(json.dumps(p))
    return out


def deep_json(levels: int) -> str:
    return "[" * levels + "]" * levels


# ------------------------------------------------------------------------------------------------ generators
def gen_sf2(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    rnd = random.Random(190)
    many_gens = [(43, 0 | 127 << 8)] * 500000 + [(54, 1), (53, 0)]
    cases = {
        "sf2-base": ({}, "valid one-sample font"),
        "sf2-riff-size-huge": ({"riff_size": 0xFFFFFFF0}, "RIFF size 4 GB"),
        "sf2-sdta-list-huge": ({"sizes": {"sdta": 0x7FFFFFF0}}, "LIST sdta size 2 GB"),
        "sf2-smpl-size-huge": ({"sizes": {"smpl": 0x7FFFFFF0}}, "smpl chunk size 2 GB (file 5 KB)"),
        "sf2-smpl-size-odd": ({"sizes": {"smpl": 4001}}, "smpl size odd"),
        "sf2-pdta-list-huge": ({"sizes": {"pdta": 0x7FFFFFF0}}, "LIST pdta size 2 GB"),
        "sf2-shdr-size-huge": ({"sizes": {"shdr": 0x7FFFFFFE}}, "shdr size 2 GB (46 M headers claimed)"),
        "sf2-shdr-size-unaligned": ({"sizes": {"shdr": 47}}, "shdr size not a multiple of 46"),
        "sf2-phdr-size-huge": ({"sizes": {"phdr": 0x7FFFFFFE}}, "phdr size 2 GB"),
        "sf2-igen-size-huge": ({"sizes": {"igen": 0x7FFFFFFC}}, "igen size 2 GB"),
        "sf2-sample-end-past": ({"shdr": {"end": 0x7FFFFFF0, "le": 1500}}, "sample end 2 G frames past smpl"),
        "sf2-sample-start-past": ({"shdr": {"start": 0x7FFFFF00, "end": 0x7FFFFFF0, "ls": 0x7FFFFF10, "le": 0x7FFFFF20}}, "sample start/end past smpl"),
        "sf2-sample-start-gt-end": ({"shdr": {"start": 1800, "end": 100}}, "start > end"),
        "sf2-sample-zero-length": ({"shdr": {"start": 100, "end": 100, "ls": 100, "le": 100}}, "start = end"),
        "sf2-loop-past": ({"shdr": {"ls": 500, "le": 0x7FFFFFF0}}, "loop end past smpl"),
        "sf2-loop-reversed": ({"shdr": {"ls": 1500, "le": 500}}, "loop end < loop start"),
        "sf2-rate-zero": ({"shdr": {"rate": 0}}, "sample rate 0"),
        "sf2-rate-huge": ({"shdr": {"rate": 0xFFFFFFFF}}, "sample rate 4 G"),
        "sf2-link-self": ({"shdr": {"type": 4, "link": 0}}, "left sample linked to itself"),
        "sf2-link-oob": ({"shdr": {"type": 2, "link": 9999}}, "right sample linked to header 9999"),
        "sf2-type-rom": ({"shdr": {"type": 0x8001}}, "ROM sample type"),
        "sf2-phdr-bag-oob": ({"phdr": [("P1", 0, 0, 0xFFFF)]}, "preset bag index 65535"),
        "sf2-phdr-bag-reverse": ({"phdr": [("P1", 0, 0, 1)], "eop_bag": 0}, "preset bags decreasing (negative count)"),
        "sf2-pbag-gen-oob": ({"pbag": [(0xFFFF, 0)]}, "pbag generator index 65535"),
        "sf2-pgen-inst-oob": ({"inst_id": 999}, "preset points at instrument 999"),
        "sf2-pgen-inst-terminal": ({"inst_id": 1}, "preset points at the EOI terminal"),
        "sf2-igen-sample-oob": ({"sample_id": 999}, "instrument points at sample 999"),
        "sf2-igen-sample-terminal": ({"sample_id": 1}, "instrument points at the EOS terminal"),
        "sf2-inst-bag-reverse": ({"inst": [("I1", 1)], "eoi_bag": 0}, "instrument bags decreasing"),
        "sf2-ibag-gen-reverse": ({"ibag": [(3, 0)]}, "ibag generator index after its end"),
        "sf2-no-terminals": ({"no_term": True}, "no EOP / EOI / EOS / terminal bags"),
        "sf2-pdta-empty": ({"pdta_empty": True}, "all pdta chunks empty"),
        "sf2-no-pdta": ({"no_pdta": True}, "no pdta list"),
        "sf2-gen-oper-huge": ({"igen": [(43, 127 << 8), (0xFFFF, 0xFFFF), (54, 1), (53, 0)]}, "generator operator 65535"),
        "sf2-keyrange-inverted": ({"igen": [(43, 127 | 0 << 8), (53, 0)]}, "key range 127..0"),
        "sf2-gen-extreme-amounts": ({"igen": [(43, 127 << 8), (51, 0x7FFF), (52, 0x8000), (8, 0x7FFF), (34, 0x7FFF), (38, 0x7FFF), (56, 0x7FFF), (53, 0)]}, "coarse/fine tune, filter, envelope at int16 limits"),
        "sf2-offset-gens-past": ({"igen": [(43, 127 << 8), (0, 0x7FFF), (4, 0x7FFF), (12, 0x7FFF), (45, 0x7FFF), (54, 1), (53, 0)]}, "start/end address offsets (+coarse) far past the sample"),
        "sf2-many-presets": ({"phdr": [("P", i % 128, i // 128, 0) for i in range(60000)]}, "60,000 presets on one bag"),
        "sf2-many-gens": ({"igen": many_gens}, "500,002 generators in one zone"),
        "sf2-deep-list": ({"deep_list": 20000}, "20,000 nested LIST chunks in INFO"),
        "sf2-version-3-no-ogg": ({"minor": 0, "shdr": {"type": 0x11}}, "sf3 compressed flag on raw PCM"),
        "sf2-sm24-size-huge": ({"sm24": True, "sizes": {"sm24": 0x7FFFFFF0}}, "sm24 chunk size 2 GB"),
    }
    out = []
    for name, (m, what) in cases.items():
        f = d / f"{name}.sf2"
        f.write_bytes(sf2(**m))
        out.append(dict(name=name, family="sf2", what=what, file=str(f), route="soundfont"))
    base = sf2()
    extra = {
        "sf2-empty": (b"", "0 bytes"),
        "sf2-trunc-half": (base[: len(base) // 2], "first half of a valid font"),
        "sf2-trunc-header": (base[:12], "RIFF header only"),
        "sf2-garbage": (b"RIFF" + u32(65536) + b"sfbk" + bytes(rnd.getrandbits(8) for _ in range(65536)), "RIFF sfbk + 64 KB random"),
        "sf2-flip-64": (bytes(b ^ (0xFF if rnd.random() < 64 / len(base) else 0) for b in base), "64 random bytes flipped"),
    }
    for name, (b, what) in extra.items():
        f = d / f"{name}.sf2"
        f.write_bytes(b)
        out.append(dict(name=name, family="sf2", what=what, file=str(f), route="soundfont"))
    # sf3: Ogg-compressed sample flag (0x10) with garbage / huge ranges
    for name, m, what in [("sf3-ogg-garbage", {"minor": 0, "smpl_data": bytes(rnd.getrandbits(8) for _ in range(4096)), "shdr": {"type": 0x11, "end": 4096, "ls": 0, "le": 0}}, "Ogg flag, smpl = random bytes"),
                          ("sf3-ogg-range-past", {"minor": 0, "shdr": {"type": 0x11, "start": 0, "end": 0x7FFFFFF0}}, "Ogg flag, sample bytes 0..2 G (past the chunk)"),
                          ("sf3-ogg-oggs-header-only", {"minor": 0, "smpl_data": b"OggS" + b"\0" * 4092, "shdr": {"type": 0x11, "end": 4096, "ls": 0, "le": 0}}, "Ogg flag, 'OggS' then zeros")]:
        f = d / f"{name}.sf3"
        f.write_bytes(sf2(**m))
        out.append(dict(name=name, family="sf3", what=what, file=str(f), route="soundfont"))
    return out


def gen_sfz(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    (d / "s.wav").write_bytes(wav_bytes(4410))
    out = []

    def add(name, text, what, extra=None):
        f = d / f"{name}.sfz"
        f.write_text(text) if isinstance(text, str) else f.write_bytes(text)
        for fn, t in (extra or {}).items():
            (d / fn).write_text(t)
        out.append(dict(name=name, family="sfz", what=what, file=str(f), route="soundfont"))

    add("sfz-base", "<region> sample=s.wav\n", "valid one-region SFZ")
    add("sfz-include-self", '#include "sfz-include-self.sfz"\n<region> sample=s.wav\n', "#include of itself")
    add("sfz-include-cycle", '#include "cyc-b.sfz"\n<region> sample=s.wav\n', "a includes b includes a", {"cyc-b.sfz": '#include "sfz-include-cycle.sfz"\n'})
    chain = {f"deep{i:04d}.sfz": f'#include "deep{i + 1:04d}.sfz"\n' for i in range(1500)}
    chain["deep1500.sfz"] = "<region> sample=s.wav\n"
    add("sfz-include-deep1500", '#include "deep0000.sfz"\n', "#include chain 1,500 files deep", chain)
    add("sfz-include-missing", '#include "nope/never.sfz"\n<region> sample=s.wav\n', "#include of a missing file")
    add("sfz-include-dir", '#include "."\n<region> sample=s.wav\n', "#include of a directory")
    add("sfz-regions-200k", "<group> sample=s.wav\n" + "<region> key=60\n" * 200000, "200,000 regions on one sample")
    add("sfz-regions-1m-nosample", "<region>\n" * 1000000, "1,000,000 regions without a sample")
    add("sfz-regions-20k-missing", "".join(f"<region> sample=missing/m{i}.wav key={i % 128}\n" for i in range(20000)), "20,000 regions with distinct missing samples")
    defs = "#define $A0 xx\n" + "".join(f"#define $A{i} $A{i - 1}$A{i - 1}\n" for i in range(1, 40))
    add("sfz-define-doubling", defs + "<region> sample=s.wav key=$A39\n", "#define doubling 39 times (2^40 bytes if expanded eagerly)")
    add("sfz-define-self", "#define $A $A$A\n<region> sample=s.wav key=$A\n", "#define that references itself")
    add("sfz-sample-missing", "<region> sample=never.wav\n", "missing sample")
    add("sfz-sample-dir", "<region> sample=.\n", "sample = a directory")
    add("sfz-sample-self", "<region> sample=sfz-sample-self.sfz\n", "sample = the .sfz itself")
    add("sfz-sample-longpath", "<region> sample=" + "a/" * 3000 + "x.wav\n", "6,000-character sample path")
    add("sfz-sample-dotdot", "<control> default_path=" + "../" * 200 + "\n<region> sample=s.wav\n", "default_path 200 × ../")
    add("sfz-opcodes-extreme", "<region> sample=s.wav lokey=-999999 hikey=999999 pitch_keycenter=1000000000 offset=99999999999 end=-5 "
        "loop_start=1000000000000 loop_end=-1 loop_mode=loop_continuous transpose=1000000 tune=1000000000 volume=1e30 amp_veltrack=1e30 "
        "ampeg_release=1e30 ampeg_attack=-1 cutoff=1e30 resonance=1e30 pan=1e30 delay=1e9 count=2147483647\n", "opcodes at absurd values")
    add("sfz-index-opcodes-huge", "<region> sample=s.wav on_locc2147483647=0 set_cc999999999=1 label_cc2000000000=x amp_velcurve_2147483647=1 "
        "eg2147483647_time1=1 eg1_time2147483647=1 xfin_locc99999999=1 sw_last=999999 sw_lokey=-5 sw_hikey=999999 seq_length=2147483647 "
        "seq_position=2147483647 lfo2147483647_freq=1 amplitude_oncc2147483647=1\n<curve> curve_index=2147483647 v127=1\n", "opcode names with huge array indices (cc / eg / lfo / curve)")
    add("sfz-garbage", bytes(random.Random(7).getrandbits(8) for _ in range(65536)), "64 KB random bytes")
    add("sfz-empty", "", "empty file")
    add("sfz-unterminated", "<region sample=s.wav\n<group\n<<<<>>>>\n", "unterminated headers")
    add("sfz-long-line", "<region> sample=s.wav " + "x" * 5_000_000 + "\n", "one 5 MB line")
    return out


def gen_ncw(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    good = ncw()
    cases = {
        "ncw-base": (good, "valid 16-bit mono NCW (3,000 frames)"),
        "ncw-frames-huge": (ncw(frames_field=0x7FFFFFFF), "frame count 2 G (file 7 KB)"),
        "ncw-frames-max-in-limit": (ncw(frames_field=(1 << 28) - 1), "frame count 268 M (the reader's own limit)"),
        "ncw-table-oob": (ncw(table_at=0x7FFFFFF0), "block table offset 2 GB"),
        "ncw-data-at-oob": (ncw(data_at=0x7FFFFFF0), "data offset 2 GB"),
        "ncw-data-size-huge": (ncw(data_size=0x7FFFFFF0), "data size 2 GB"),
        "ncw-table-reversed": (ncw(reverse_table=True), "block offsets decreasing"),
        "ncw-width-33": (ncw(bad_width=-33), "block width −33"),
        "ncw-width-1": (ncw(bad_width=1), "block width 1"),
        "ncw-block-magic": (ncw(block_magic=0), "block magic wrong"),
        "ncw-midside-mono": (ncw(flags=1), "mid/side flag in a mono file"),
        "ncw-bits-0": (ncw(bits=0), "bits 0"),
        "ncw-rate-0": (ncw(rate=0), "rate 0"),
        "ncw-trunc": (good[: len(good) // 2], "first half of a valid file"),
        "ncw-header-only": (good[:120], "header only"),
    }
    out = []
    for name, (b, what) in cases.items():
        f = d / f"{name}.ncw"
        f.write_bytes(b)
        out.append(dict(name=name, family="ncw", what=what, file=str(f), route="clip"))
    return out


def gen_codec(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    out = []

    def add(name, data_or_path, ext, what):
        f = d / f"{name}.{ext}"
        if isinstance(data_or_path, bytes):
            f.write_bytes(data_or_path)
        out.append(dict(name=name, family="codec", what=what, file=str(f), route="clip"))
        return f

    add("wav-datasize-2g", wav_bytes(data_size=0x7FFFFFFF), "wav", "WAV data size 2 GB, file 22 KB (the 4.29 GB cache case)")
    add("wav-datasize-4g", wav_bytes(data_size=0xFFFFFFFF), "wav", "WAV data size 4 GB")
    add("wav-rate-4g-datasize-2g", wav_bytes(rate=0xFFFFFFFF, data_size=0x7FFFFFFF), "wav", "WAV rate 4 GHz + data size 2 GB: under 30 s, so decoded in memory (1.07 G frames)")
    add("wav-rate-200m-datasize-2g", wav_bytes(rate=200_000_000, data_size=0x7FFFFFFF), "wav", "WAV rate 200 MHz + data size 2 GB: 5.4 s, in memory (1.07 G frames)")
    add("wav-riffsize-small", wav_bytes(riff_size=8), "wav", "RIFF size 8 (data past the RIFF end)")
    add("rf64-ds64-1t", wav_bytes(rf64_size=1 << 40), "wav", "RF64 ds64 data size 1 TB")
    add("aiff-frames-huge", aiff_bytes(num_frames_field=0x7FFFFFFF), "aiff", "AIFF COMM frames 2 G")
    add("aiff-ssnd-huge", aiff_bytes(ssnd_size=0x7FFFFFF0), "aiff", "AIFF SSND size 2 GB")
    src = d / "_src.wav"
    src.write_bytes(wav_bytes(44100))
    tmp = d / "_tmp"
    tmp.mkdir(exist_ok=True)
    # FLAC: STREAMINFO total samples (36 bits at byte 8+13.. of the block) = max
    fl = tmp / "a.flac"
    if ff_encode(src, fl, ["-c:a", "flac"]):
        b = bytearray(fl.read_bytes())
        at = 4 + 4 + 13  # 'fLaC' + block header + offset of the 36-bit total (low 4 bits of byte 13, then bytes 14..17)
        b[at] = (b[at] & 0xF0) | 0x0F
        b[at + 1:at + 5] = b"\xff\xff\xff\xff"
        add("flac-total-huge", bytes(b), "flac", "FLAC STREAMINFO total samples 2^36 − 1 (file 1 s)")
    wv = tmp / "a.wv"
    if ff_encode(src, wv, ["-c:a", "wavpack"]):
        b = bytearray(wv.read_bytes())
        b[12:16] = u32(0x7FFFFFF0)  # total_samples of the first block header
        add("wv-total-huge", bytes(b), "wv", "WavPack total samples 2 G (file 1 s)")
    mp = tmp / "a.mp3"
    if ff_encode(src, mp, ["-c:a", "libmp3lame", "-b:a", "128k", "-write_xing", "1"]):
        b = bytearray(mp.read_bytes())
        k = b.find(b"Info") if b.find(b"Info") >= 0 else b.find(b"Xing")
        if k >= 0:
            b[k:k + 4] = b"Xing"
            b[k + 4:k + 8] = struct.pack(">I", 0x0000000F)
            b[k + 8:k + 12] = struct.pack(">I", 0x7FFFFFF0)
            add("mp3-xing-frames-huge", bytes(b), "mp3", "MP3 Xing frame count 2 G (file 1 s)")
    og = tmp / "a.ogg"
    if ff_encode(src, og, ["-c:a", "libvorbis", "-q:a", "3"]):
        b = bytearray(og.read_bytes())
        last = b.rfind(b"OggS")
        b[last + 6:last + 14] = struct.pack("<q", 1 << 40)
        # the page CRC no longer matches: fix it (Ogg CRC32, poly 0x04C11DB7, no reflection)
        b[last + 22:last + 26] = b"\0\0\0\0"
        crc = 0
        for byte in b[last:]:
            crc ^= byte << 24
            for _ in range(8):
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF if crc & 0x80000000 else (crc << 1) & 0xFFFFFFFF
        b[last + 22:last + 26] = struct.pack("<I", crc)
        add("ogg-granule-huge", bytes(b), "ogg", "Ogg last-page granule 2^40 (file 1 s)")
    return out


def projectjson(flp: Path, out: Path, name: str) -> bool:
    r = run_capped(name, ["--projectjson", str(flp), str(out)], timeout=60)
    return r["rc"] == 0 and out.exists()


def mutate_blob(b: bytes, how: str, rnd: random.Random) -> bytes:
    if how == "t50":
        return b[: len(b) // 2]
    if how == "t8":
        return b[:8]
    cands = [k for k in range(0, len(b) - 3, 4) if 1 <= struct.unpack_from("<I", b, k)[0] <= len(b)]
    out = bytearray(b)
    if how == "big-first":
        for k in cands[:4]:
            out[k:k + 4] = u32(0x7FFFFFFF)
    elif how == "big-all":
        for k in cands:
            out[k:k + 4] = u32(0x7FFFFFFF)
    elif how == "neg-all":
        for k in cands:
            out[k:k + 4] = u32(0xFFFFFFFF)
    elif how == "flip64":
        for _ in range(64):
            if out:
                out[rnd.randrange(len(out))] ^= 1 << rnd.randrange(8)
    return bytes(out)


STATE_MUTS = ["t50", "t8", "big-first", "big-all", "neg-all", "flip64"]


def gen_state(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    out = []
    rnd = random.Random(35)
    for plug in STATE_PLUGINS:
        flp = RENDER_TESTS / f"{plug}.flp"
        key = re.sub(r"[^A-Za-z0-9]+", "", plug)
        base = d / f"{key}.json"
        if not flp.exists() or not (base.exists() or projectjson(flp, base, f"wi-pj-{key}")):
            continue
        doc = json.loads(base.read_text())
        targets = [("channels", i, "pluginState") for i, c in enumerate(doc.get("channels", [])) if c.get("pluginState")]
        targets += [("mixer", i, j) for i, m in enumerate(doc.get("mixer", [])) for j, e in enumerate(m.get("effects") or []) if e.get("state")]
        if not targets:
            continue
        for how in STATE_MUTS:
            dd = json.loads(base.read_text())
            for t in targets:
                if t[0] == "channels":
                    c = dd["channels"][t[1]]
                    c["pluginState"] = base64.b64encode(mutate_blob(base64.b64decode(c["pluginState"]), how, rnd)).decode()
                else:
                    e = dd["mixer"][t[1]]["effects"][t[2]]
                    e["state"] = base64.b64encode(mutate_blob(base64.b64decode(e["state"]), how, rnd)).decode()
            f = d / f"state-{key}-{how}.lynx"
            f.write_text(json.dumps(dd))
            out.append(dict(name=f"state-{key}-{how}", family="state", what=f"{plug}: {len(targets)} state blob(s) {how}", file=str(f), route="export"))
    return out


def gen_flp(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    out = []
    rnd = random.Random(36)
    for plug in FLP_PLUGINS:
        flp = RENDER_TESTS / f"{plug}.flp"
        if not flp.exists():
            continue
        key = re.sub(r"[^A-Za-z0-9]+", "", plug)
        f0 = flplib.unscrambled_copy(flplib.read_file(str(flp)))
        recs = [r for r in flplib.plugin_records(f0) if r.state_event >= 0]
        if not recs:
            continue
        for how in ["t50", "big-first", "big-all", "neg-all"]:
            f1 = flplib.unscrambled_copy(f0)
            for r in recs:
                ev = f1.events[r.state_event]
                ev.data = mutate_blob(bytes(ev.data), how, rnd)
            p = d / f"flp-{key}-{how}.flp"
            flplib.write_file(str(p), f1)
            out.append(dict(name=f"flp-{key}-{how}", family="flp", what=f"{plug}.flp: {len(recs)} plugin-state event(s) {how}", file=str(p), route="export"))
    return out


def fxp(kind=b"FxCk", num_params=4, byte_size=None, chunk_size=None, num_programs=None, params=None, body_extra=b"") -> bytes:
    be = lambda v: struct.pack(">I", v & 0xFFFFFFFF)
    if kind in (b"FxCk", b"FPCh"):
        head = be(1) + b"AUDT" + be(1) + be(num_params if kind == b"FxCk" else 0)
        name = b"audit".ljust(28, b"\0")
        if kind == b"FxCk":
            body = b"".join(struct.pack(">f", 0.5) for _ in range(params if params is not None else 4))
        else:
            data = b"\x01" * 64
            body = be(len(data) if chunk_size is None else chunk_size) + data
    else:
        head = be(1) + b"AUDT" + be(1) + be(num_programs if num_programs is not None else 1)
        name = b"\0" * 128
        if kind == b"FBCh":
            data = b"\x02" * 64
            body = be(len(data) if chunk_size is None else chunk_size) + data
        else:
            prog = fxp(b"FxCk")
            body = prog * 1
    payload = kind + head + name + body + body_extra
    return b"CcnK" + be(len(payload) if byte_size is None else byte_size) + payload


def vstpreset(list_at=None, count=None, comp_size=None, comp_off=None) -> bytes:
    cid = b"0123456789ABCDEF0123456789ABCDEF"
    comp = b"\x07" * 64
    head_len = 48
    body = comp
    list_pos = head_len + len(body)
    entries = b"Comp" + struct.pack("<qq", head_len if comp_off is None else comp_off, len(comp) if comp_size is None else comp_size)
    lst = b"List" + struct.pack("<I", 1 if count is None else count) + entries
    head = b"VST3" + struct.pack("<I", 1) + cid + struct.pack("<q", list_pos if list_at is None else list_at)
    return head + body + lst


def gen_dawproject(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    out = []
    if not DAWPROJECT_BASE.exists():
        return out
    z = zipfile.ZipFile(DAWPROJECT_BASE)
    files = {i.filename: z.read(i.filename) for i in z.infolist()}
    xml = files["project.xml"].decode()

    def write(name, what, repl: dict, xml_text=None):
        p = d / f"{name}.dawproject"
        with zipfile.ZipFile(p, "w", zipfile.ZIP_DEFLATED) as w:
            for fn, data in {**files, **repl}.items():
                w.writestr(fn, data)
            if xml_text is not None:
                w.writestr("project.xml", xml_text) if "project.xml" not in repl else None
        out.append(dict(name=name, family="dawproject", what=what, file=str(p), route="projectjson"))

    lead = json.loads(files["plugins/Lead.lynxpreset"])
    write("dp-base", "the base project (Lead.lynxpreset, 2 .lynxfx)", {})
    write("dp-lynxpreset-deep60000", ".lynxpreset = 60,000-level nested JSON", {"plugins/Lead.lynxpreset": deep_json(60000).encode()})
    write("dp-lynxfx-deep60000", ".lynxfx = 60,000-level nested JSON", {"plugins/Reverb.lynxfx": deep_json(60000).encode()})
    big = json.loads(json.dumps(lead))
    big["channel"]["synthSettings"]["osc"] = [[2, 0, 0.0, 1.0, 0, 0.0]] * 1000000
    write("dp-lynxpreset-1m-osc", ".lynxpreset with 1,000,000 oscillators", {"plugins/Lead.lynxpreset": json.dumps(big).encode()})
    wrong = json.loads(json.dumps(lead))
    wrong["channel"]["synthSettings"] = {"osc": "x", "adsr": {"a": 1}, "filter": [None, [], {}]}
    wrong["channel"]["modelParams"] = " ".join(["1e309"] * 100000)
    write("dp-lynxpreset-wrong-types", ".lynxpreset with wrong JSON types, 100,000 modelParams of 1e309", {"plugins/Lead.lynxpreset": json.dumps(wrong).encode()})
    write("dp-lynxpreset-garbage", ".lynxpreset = 4 KB random bytes", {"plugins/Lead.lynxpreset": bytes(random.Random(1).getrandbits(8) for _ in range(4096))})
    # VST2 / VST3 devices: add a Vst2Plugin / Vst3Plugin device after the Lead device
    anchor = '<State path="plugins/Lead.lynxpreset"/>\n          </Device>'
    if anchor not in xml:
        anchor = re.search(r'<State path="plugins/Lead.lynxpreset"/>\s*</Device>', xml).group(0)

    def with_plugin(tag, path):
        dev = (f'\n          <{tag} id="id900" name="AuditPlug" deviceName="AuditPlug" deviceRole="audioFX" deviceVendor="Audit" '
               f'deviceID="{"1096111188" if tag == "Vst2Plugin" else "0123456789ABCDEF0123456789ABCDEF"}" loaded="true">'
               f'<Enabled id="id901" name="On/Off" value="true"/><State path="{path}"/></{tag}>')
        return xml.replace(anchor, anchor + dev, 1)

    fx_cases = {
        "dp-fxp-base": (fxp(), "valid FxCk .fxp"),
        "dp-fxp-numparams-huge": (fxp(num_params=0x7FFFFFFF), "FxCk numParams 2 G (4 present)"),
        "dp-fxp-bytesize-huge": (fxp(byte_size=0x7FFFFFF0), "CcnK byteSize 2 GB"),
        "dp-fxp-chunk-huge": (fxp(kind=b"FPCh", chunk_size=0x7FFFFFF0), "FPCh chunk size 2 GB"),
        "dp-fxp-chunk-negative": (fxp(kind=b"FPCh", chunk_size=0xFFFFFFFF), "FPCh chunk size −1"),
        "dp-fxb-programs-huge": (fxp(kind=b"FxBk", num_programs=0x7FFFFFFF), "FxBk numPrograms 2 G (1 present)"),
        "dp-fxb-chunk-huge": (fxp(kind=b"FBCh", chunk_size=0x7FFFFFF0), "FBCh chunk size 2 GB"),
        "dp-fxp-trunc": (fxp()[:30], "truncated .fxp"),
    }
    for name, (data, what) in fx_cases.items():
        ext = "fxb" if "fxb" in name else "fxp"
        write(name, what, {f"plugins/audit.{ext}": data, "project.xml": with_plugin("Vst2Plugin", f"plugins/audit.{ext}").encode()})
    vs_cases = {
        "dp-vstpreset-base": (vstpreset(), "valid .vstpreset (Comp 64 bytes)"),
        "dp-vstpreset-listat-huge": (vstpreset(list_at=1 << 62), "list offset 2^62"),
        "dp-vstpreset-count-huge": (vstpreset(count=0xFFFFFFFF), "list count 4 G (1 entry present)"),
        "dp-vstpreset-comp-size-huge": (vstpreset(comp_size=1 << 40), "Comp size 1 TB"),
        "dp-vstpreset-comp-offset-neg": (vstpreset(comp_off=-1), "Comp offset −1"),
    }
    for name, (data, what) in vs_cases.items():
        write(name, what, {"plugins/audit.vstpreset": data, "project.xml": with_plugin("Vst3Plugin", "plugins/audit.vstpreset").encode()})
    return out


def gen_als(d: Path) -> list[dict]:
    d.mkdir(parents=True, exist_ok=True)
    out = []
    if not LIVE_SET.exists():
        return out
    base = LIVE_SET.read_text(encoding="utf-8")
    slot = base.find("<Devices />")

    def put(name, what, text=None, raw=None):
        p = d / f"{name}.als"
        if raw is not None:
            p.write_bytes(raw)
        else:
            p.write_bytes(gzip.compress(text.encode("utf-8"), 6))
        out.append(dict(name=name, family="als", what=what, file=str(p), route="projectjson"))

    put("als-base", "Live's DefaultLiveSet (plain)", base)
    for depth in (300, 3000, 30000):
        rack_open = '<AudioEffectGroupDevice Id="0"><Branches><AudioEffectBranch Id="0"><DeviceChain><Devices>'
        rack_close = "</Devices></DeviceChain></AudioEffectBranch></Branches></AudioEffectGroupDevice>"
        devs = rack_open * depth + '<Reverb Id="0" />' + rack_close * depth
        # the third <Devices /> is an audio track's chain (DefaultLiveSet order: 2 MIDI, then audio)
        k = [m.start() for m in re.finditer(r"<Devices />", base)][2]
        put(f"als-rack-nested-{depth}", f"an audio effect rack nested {depth} deep (the .adg / .adv translator path)",
            base[:k] + "<Devices>" + devs + "</Devices>" + base[k + len("<Devices />"):])
    # groove pool with 100,000 grooves and one with a 1,000,000-note clip
    gp = base.find("<GroovePool>")
    gs = base.find("<Grooves>", gp) if gp >= 0 else -1
    if gs >= 0:
        g = ('<Groove Id="{i}"><Name Value="g{i}" /><Clip><Value><MidiClip Id="0" Time="0"><CurrentStart Value="0" /><CurrentEnd Value="4" />'
             '<Loop><LoopStart Value="0" /><LoopEnd Value="4" /><LoopOn Value="true" /></Loop><Notes><KeyTracks><KeyTrack Id="0"><Notes>{notes}</Notes>'
             '<MidiKey Value="60" /></KeyTrack></KeyTracks></Notes></MidiClip></Value></Clip><Grid Value="3" /><BaseValue Value="3" />'
             '<QuantizationAmount Value="100" /><TimingAmount Value="100" /><RandomAmount Value="0" /><VelocityAmount Value="0" /></Groove>')
        note = '<MidiNoteEvent Time="{t}" Duration="0.01" Velocity="100" OffVelocity="64" IsEnabled="true" />'
        many = "".join(g.format(i=i, notes=note.format(t=0)) for i in range(100000))
        at = gs + len("<Grooves>")
        put("als-groovepool-100k", "groove pool with 100,000 more grooves", base[:at] + many + base[at:])
        notes = "".join(note.format(t=f"{i * 4e-6:.6f}") for i in range(1000000))
        put("als-groove-1m-notes", "one more groove whose clip holds 1,000,000 notes", base[:at] + g.format(i=99, notes=notes) + base[at:])
    # gzip bombs: a valid set followed by a huge XML comment (streamed into gzip, the file stays a few MB)
    for gb in (1, 8):
        p = d / f"als-gzip-bomb-{gb}g.als"
        if not p.exists():
            head, tail = base.split("<Ableton", 1)
            with gzip.open(p, "wb", 9) as w:
                w.write((head + "<!--").encode())
                blk = b" " * (1 << 24)
                for _ in range(gb * 64):
                    w.write(blk)
                w.write(("-->\n<Ableton" + tail).encode())
        out.append(dict(name=f"als-gzip-bomb-{gb}g", family="als", what=f"{p.stat().st_size // 1024} KB .als that inflates to {gb} GB (comment)", file=str(p), route="projectjson"))
    return out


def shdr_row(name, start, end, ls, le, rate=44100, pitch=60, link=0, typ=1) -> bytes:
    return name.encode().ljust(20, b"\0") + struct.pack("<IIIIIBbHH", start, end, ls, le, rate, pitch, 0, link, typ)


def dw_chunks(b: bytes):
    out, o = [], 0
    while o + 12 <= len(b):
        i, n = struct.unpack_from("<IQ", b, o)
        if n > len(b) - o - 12:
            return None
        out.append([i, b[o + 12:o + 12 + n]])
        o += 12 + n
    return out if o == len(b) else None


def dw_join(lst) -> bytes:
    return b"".join(struct.pack("<IQ", i, len(c)) + c for i, c in lst)


def dw_overflow_state(state: bytes, embedded: int = 4096) -> bytes | None:
    """DirectWave state (4-byte version + chunks; program 0x1 → zone 0x3 → records) whose first zone claims
    frames = 2^62 + E/4 − 512 (32-bit mono) with an embedded 0x205 sample of E bytes: (frames + 512) × 4 wraps to E, so
    wavOf's size check passes, its buffer is 44 + E − 2048 bytes and its copy loop runs 2^62 times (DirectWave.cpp:2321)."""
    top = dw_chunks(state[4:])
    if not top:
        return None
    for t in top:
        if t[0] != 0x1:
            continue
        prog = dw_chunks(t[1])
        for z in prog or []:
            if z[0] != 0x3:
                continue
            recs = dw_chunks(z[1])
            if not recs:
                continue
            frames = (1 << 62) + embedded // 4 - 512
            fmt = struct.pack("<qiifiiiii", frames, 1, 0, 44100.0, 0, 0, 0, 0, 32)
            recs = [r for r in recs if r[0] not in (0x1F6, 0x1F7, 0x205)]
            recs += [[0x1F6, b"Z:\\nowhere\\never.wav"], [0x1F7, fmt], [0x205, bytes((k * 37) & 0xFF for k in range(embedded))]]
            z[1] = dw_join(recs)
            t[1] = dw_join(prog)
            return state[:4] + dw_join(top)
    return None


def gen_target(d: Path) -> list[dict]:
    """Cases aimed at the unchecked fields of the static review (untrusted-sizes.md)."""
    d.mkdir(parents=True, exist_ok=True)
    out = []

    def add(name, path, what, route):
        out.append(dict(name=name, family="target", what=what, file=str(path), route=route))

    # DirectWave wavOf: through the .flp import (FlpImport → dw::importChannel → saveEmbedded) and a .lynx channel state
    flp = RENDER_TESTS / "Directwave.flp"
    if flp.exists():
        f0 = flplib.unscrambled_copy(flplib.read_file(str(flp)))
        rec = next((r for r in flplib.plugin_records(f0) if r.state_event >= 0 and r.name.lower() == "directwave"), None)
        if rec:
            st = dw_overflow_state(bytes(f0.events[rec.state_event].data))
            if st:
                f1 = flplib.unscrambled_copy(f0)
                f1.events[rec.state_event].data = st
                p = d / "dw-wavof-frames-wrap.flp"
                flplib.write_file(str(p), f1)
                add("dw-wavof-frames-wrap-flp", p, "DirectWave.flp, zone frames 2^62 + E/4 − 512 with a 4 KB embedded sample (wavOf size wrap)", "export")
                add("dw-wavof-frames-wrap-flp-pj", p, "the same .flp through --projectjson", "projectjson")
                base = d.parent / "state" / "Directwave.json"
                if base.exists():
                    doc = json.loads(base.read_text())
                    for c in doc["channels"]:
                        if c.get("instrument") == "directwave" and c.get("pluginState"):
                            st2 = dw_overflow_state(base64.b64decode(c["pluginState"]))
                            if st2:
                                c["pluginState"] = base64.b64encode(st2).decode()
                    p2 = d / "dw-wavof-frames-wrap.lynx"
                    p2.write_text(json.dumps(doc))
                    add("dw-wavof-frames-wrap-lynx", p2, "the same DirectWave state as a .lynx channel's pluginState", "export")
    # SF3: compressed sample, then a raw record whose start lies past the decoded count (tsf.h:944 fix_offset wrap)
    src = d / "_tiny.wav"
    src.write_bytes(wav_bytes(4410))
    og = d / "_tiny.ogg"
    if ff_encode(src, og, ["-c:a", "libvorbis", "-q:a", "2", "-ac", "1"]):
        ogg = og.read_bytes()
        pad = ogg + b"\0" * (len(ogg) % 2)
        raw = shdr_row("C", 0, len(ogg), 0, 0, typ=0x11) + shdr_row("R", 0x00100000, 0x00100100, 0x00100000, 0x00100100, typ=1) + shdr_row("EOS", 0, 0, 0, 0, typ=0)
        p = d / "sf3-raw-after-ogg-start-past.sf3"
        p.write_bytes(sf2(minor=0, smpl_data=pad, shdr_raw=raw, sample_id=1))
        add("sf3-raw-after-ogg-start-past", p, "SF3: an Ogg sample, then a raw sample whose start (1 M) is past the decoded count", "soundfont")
        raw2 = shdr_row("C", 0, len(ogg), 0, 0, typ=0x11) + shdr_row("R", 0x00100000, 0x00100100, 0x00100000, 0x00100100, typ=1)
        p = d / "sf3-raw-last-start-past.sf3"
        p.write_bytes(sf2(minor=0, smpl_data=pad, shdr_raw=raw2, sample_id=1))
        add("sf3-raw-last-start-past", p, "SF3: the same, the raw record last (no EOS): the copy runs to the chunk end from 8 GB below", "soundfont")
    # SF2: instrument references × sample references (tsf.h:762)
    for n in (3000, 10000):
        p = d / f"sf2-region-product-{n}.sf2"
        p.write_bytes(sf2(igen=[(53, 0)] * n, pgen=[(41, 0)] * n))
        add(f"sf2-region-product-{n}", p, f"{n} preset → instrument references × {n} sample references in one zone each ({n * n:,} regions)", "soundfont")
    p = d / "sf2-presets-300k.sf2"
    p.write_bytes(sf2(phdr=[("P", i % 128, (i // 128) % 129, 0) for i in range(300000)]))
    add("sf2-presets-300k", p, "300,000 presets (tsf's O(n^2) preset sort)", "soundfont")
    # SFZ: distinct #define names doubling, #include fan-out
    sd = d / "sfz"
    sd.mkdir(exist_ok=True)
    (sd / "s.wav").write_bytes(wav_bytes(4410))
    names = [f"$Q{chr(97 + i // 26)}{chr(97 + i % 26)}" for i in range(36)]
    txt = f"#define {names[0]} xxxxxxxxxx\n" + "".join(f"#define {names[i]} {names[i - 1]}{names[i - 1]}\n" for i in range(1, 36)) + "<region> sample=s.wav\n"
    (sd / "define-doubling-distinct.sfz").write_text(txt)
    add("sfz-define-doubling-distinct", sd / "define-doubling-distinct.sfz", "#define with 36 distinct names, each twice the one before (10 × 2^35 bytes)", "soundfont")
    (sd / "include-fan4.sfz").write_text('#include "include-fan4.sfz"\n' * 4 + "<region> sample=s.wav\n")
    add("sfz-include-fan4", sd / "include-fan4.sfz", "an .sfz that #includes itself 4 times (depth cap 16 → 4^16 reads)", "soundfont")
    (sd / "include-fan2.sfz").write_text('#include "include-fan2.sfz"\n' * 2 + "<region> sample=s.wav\n")
    add("sfz-include-fan2", sd / "include-fan2.sfz", "an .sfz that #includes itself twice (2^16 reads)", "soundfont")
    # Ogg: last-page granule inside the reader's cap (OggVorbis.cpp:129,189)
    og2 = d / "_a.ogg"
    if ff_encode(src, og2, ["-c:a", "libvorbis", "-q:a", "3"]):
        for tag, g in (("1g", 0x40000000), ("30g", 0x700000000)):
            b = bytearray(og2.read_bytes())
            last = b.rfind(b"OggS")
            b[last + 6:last + 14] = struct.pack("<q", g)
            p = d / f"ogg-granule-{tag}.ogg"
            p.write_bytes(bytes(b))
            add(f"ogg-granule-{tag}", p, f"Ogg last page granule {g:#x} (reserve per channel)", "clip")
    # WAV: 43,000 cue points + 43,000 labels (AudioEdit findCue linear search per label)
    n = 43000
    cue = struct.pack("<I", n) + b"".join(struct.pack("<II4sIII", i + 1, i * 2, b"data", 0, 0, i * 2) for i in range(n))
    adtl = b"adtl" + b"".join(chunk(b"labl", struct.pack("<I", n - i) + b"x\0") for i in range(n))
    pcm = sine16(n * 2 + 100, 330, 44100)
    fmt = chunk(b"fmt ", struct.pack("<HHIIHH", 1, 1, 44100, 88200, 2, 16))
    body = b"WAVE" + fmt + chunk(b"cue ", cue) + chunk(b"LIST", adtl) + chunk(b"data", pcm)
    p = d / "wav-cues-43k.wav"
    p.write_bytes(b"RIFF" + u32(len(body)) + body)
    add("wav-cues-43k", p, "WAV with 43,000 cue points and 43,000 labels (labels in reverse order)", "clip")
    return out


FAMILIES = {"target": gen_target, "sf2": gen_sf2, "sfz": gen_sfz, "ncw": gen_ncw, "codec": gen_codec, "state": gen_state, "flp": gen_flp,
            "dawproject": gen_dawproject, "als": gen_als}


def cmd_gen(a) -> int:
    root = Path(a.dir)
    root.mkdir(parents=True, exist_ok=True)
    cases = []
    for fam, fn in FAMILIES.items():
        if a.family and fam not in a.family.split(","):
            continue
        got = fn(root / fam)
        print(f"{fam}: {len(got)} cases", flush=True)
        cases += got
    old = json.loads((root / "cases.json").read_text()) if (root / "cases.json").exists() else []
    keep = [c for c in old if c["family"] not in {x["family"] for x in cases}]
    (root / "cases.json").write_text(json.dumps(keep + cases, indent=1))
    print(f"{len(keep) + len(cases)} cases in {root / 'cases.json'}")
    return 0


# ------------------------------------------------------------------------------------------------ run
MEM_CAP = "4G"  # coordinator rule (190ww): every fuzz / repro run under a hard memory cap AND a ~60 s wall-clock timeout


def _wrapped_app() -> Path:
    """A one-line wrapper that puts LYNX itself under `timeout -k 5 <t> prlimit --as=4G` (whatever the runner adds), so
    no run of this script can go without both caps."""
    w = RUNS / "_weirdinst-capped-app.sh"
    RUNS.mkdir(parents=True, exist_ok=True)
    body = ('#!/usr/bin/env bash\n# audit-weirdinst.py: LYNX under a hard memory cap and a wall-clock timeout\n'
            f'exec timeout -k 5 "${{WI_TMO:-60}}" prlimit --as=$(( 4 * 1024 * 1024 * 1024 )) "{APP}" "$@"\n')
    if not w.exists() or w.read_text() != body:
        w.write_text(body)
        w.chmod(0o755)
    return w


def run_capped(name: str, args: list[str], timeout: int = 60) -> dict:
    if timeout > 90:
        raise SystemExit("audit-weirdinst.py: timeout above ~60 s is not allowed for fuzz runs (190ww rule)")
    env = dict(os.environ, APP=str(_wrapped_app()), TMO=str(timeout + 10), WI_TMO=str(timeout), VCAP_KB=str(4 * 1024 * 1024))
    t0 = time.time()
    r = subprocess.run([RUN, name, *args], capture_output=True, text=True, env=env, timeout=timeout + 300)
    wall = time.time() - t0
    rss = None
    tf = RUNS / f"{name}.time"
    if tf.exists():
        try:
            last = tf.read_text().strip().splitlines()[-1].split()
            rss = int(last[1]) if len(last) > 1 and last[1].isdigit() else None
        except Exception:
            pass
    outf = RUNS / f"{name}.out"
    text = outf.read_text(errors="replace") if outf.exists() else ""
    return dict(rc=r.returncode, wall_s=round(wall, 2), rss_kb=rss, bad_alloc="bad_alloc" in text, stderr_tail=text.strip()[-200:])


def profile_cache(name: str) -> int:
    """Bytes of LYNX-cache files the run left in its profile; then deletes them (find -delete on the run's own profile)."""
    p = PROF / name
    total = 0
    if p.exists():
        for f in p.rglob("LYNX-cache/*"):
            try:
                total += f.stat().st_blocks * 512
            except OSError:
                pass
        subprocess.run(["find", str(p), "-path", "*LYNX-cache*", "-type", "f", "-delete"], capture_output=True)
    return total


def verdict(r: dict, cache: int, result: str) -> str:
    rc = r["rc"]
    if rc == 124:
        return "hang"
    if rc == 128 + 25 or cache > 500 * 2 ** 20:
        return "disk"
    if r.get("bad_alloc") or (r.get("rss_kb") or 0) > 2 * 2 ** 20:
        return "alloc"
    if rc not in (0, 1):
        return "crash"
    return "loaded" if rc == 0 and "FAIL" not in result else "refused"


def cmd_run(a) -> int:
    root = Path(a.dir)
    cases = json.loads((root / "cases.json").read_text())
    log = root / "weirdinst.jsonl"
    done = {json.loads(l)["name"] for l in log.read_text().splitlines() if l.strip()} if log.exists() and not a.force else set()
    lo, hi = (int(v) for v in (a.range or "0:100000").split(":"))
    only = set(a.only.split(",")) if a.only else None
    fams = set(a.family.split(",")) if a.family else None
    work = root / "_out"
    work.mkdir(exist_ok=True)
    for i, c in enumerate(cases):
        if c["name"] in done or not (lo <= i < hi) or (only and c["name"] not in only) or (fams and c["family"] not in fams):
            continue
        if not os.environ.get("NOQW"):
            subprocess.run(["/mnt/e/lynx-work/coord-scripts/quietwait.sh"], capture_output=True)
        f = Path(c["file"])
        run = f"wi-{c['name']}"
        out = work / f"{c['name']}.out"
        for p in (out, Path(str(out) + ".txt"), work / f"{c['name']}.json", Path(str(work / f"{c['name']}.json") + ".txt")):
            if p.exists():
                p.unlink()
        if c["route"] == "soundfont":
            proj = lynx_soundfont(f, work / f"{c['name']}.lynx")
            args, rep = ["--export", str(proj), str(out.with_suffix(".wav")), "--no-warmup"], Path(str(out.with_suffix(".wav")) + ".txt")
        elif c["route"] == "clip":
            proj = codecs.project_for(f, 2.0, work / f"{c['name']}.lynx")
            args, rep = ["--export", str(proj), str(out.with_suffix(".wav")), "--no-warmup"], Path(str(out.with_suffix(".wav")) + ".txt")
        elif c["route"] == "export":
            args, rep = ["--export", str(f), str(out.with_suffix(".wav")), "--no-warmup"], Path(str(out.with_suffix(".wav")) + ".txt")
        else:
            js = work / f"{c['name']}.json"
            args, rep = ["--projectjson", str(f), str(js)], Path(str(js) + ".txt")
        r = run_capped(run, args, timeout=a.timeout)
        cache = profile_cache(run)
        txt = rep.read_text(errors="replace") if rep.exists() else ""
        result = next((l for l in reversed(txt.splitlines()) if l.startswith("result=")), "")
        row = dict(name=c["name"], family=c["family"], what=c["what"], route=c["route"], rc=r["rc"], signal=SIGNALS.get(r["rc"]),
                   wall_s=r["wall_s"], rss_mb=round((r["rss_kb"] or 0) / 1024, 1), cache_mb=round(cache / 2 ** 20, 1),
                   bad_alloc=r["bad_alloc"], result=result[:220],
                   report={k: v[:200] for k, v in (l.split("=", 1) for l in txt.splitlines() if "=" in l)
                           if k in ("missing_samples", "unsupported", "dropped_effects", "not_reproduced", "partial_effects")})
        row["verdict"] = verdict(r, cache, result)
        if row["verdict"] in ("crash", "hang", "alloc", "disk"):
            row["stderr_tail"] = r["stderr_tail"]
        wav = out.with_suffix(".wav")
        if wav.exists():
            try:
                y, _ = codecs.ffdecode(wav)
                row["finite"] = bool(np.all(np.isfinite(y)))
                row["peak"] = round(float(np.abs(y).max()) if len(y) else 0.0, 4)
            except Exception:
                pass
            wav.unlink()
        row.update(build=codecs.build_id(), date=time.strftime("%Y-%m-%d"), tool="audit-weirdinst.py run",
                   caps=f"timeout -k 5 {a.timeout} s, prlimit --as={MEM_CAP}, FCAP_KB {os.environ.get('FCAP_KB', '1500000')}")
        print(json.dumps({k: row[k] for k in ("name", "verdict", "rc", "wall_s", "rss_mb", "cache_mb")} | {"result": row["result"][:70]}), flush=True)
        with open(log, "a") as fh:
            fh.write(json.dumps(row, ensure_ascii=False) + "\n")
    return 0


def cmd_summary(a) -> int:
    root = Path(a.dir)
    rows = {}
    for l in (root / "weirdinst.jsonl").read_text().splitlines():
        if l.strip():
            r = json.loads(l)
            rows[r["name"]] = r
    rows = list(rows.values())
    fam = {}
    for r in rows:
        fam.setdefault(r["family"], {}).setdefault(r["verdict"], 0)
        fam[r["family"]][r["verdict"]] += 1
    bad = [{k: r.get(k) for k in ("name", "what", "verdict", "rc", "signal", "wall_s", "rss_mb", "cache_mb", "result")} for r in rows
           if r["verdict"] in ("crash", "hang", "alloc", "disk")]
    s = dict(cases=len(rows), per_family=fam, abnormal=bad, max_wall_s=max((r["wall_s"] for r in rows), default=0),
             max_rss_mb=max((r["rss_mb"] for r in rows), default=0), max_cache_mb=max((r["cache_mb"] for r in rows), default=0),
             build=codecs.build_id(), date=time.strftime("%Y-%m-%d"))
    print(json.dumps(s, indent=1, ensure_ascii=False))
    if a.json:
        Path(a.json).write_text(json.dumps(s, indent=1, ensure_ascii=False))
    return 0


# ------------------------------------------------------------------------------------------------ selftest
def selftest() -> int:
    import tempfile
    ok = True

    def check(c, msg):
        nonlocal ok
        print(("ok   " if c else "FAIL ") + msg)
        ok = ok and c

    b = sf2()
    check(b[:4] == b"RIFF" and struct.unpack_from("<I", b, 4)[0] == len(b) - 8 and b[8:12] == b"sfbk", "sf2: RIFF sfbk with the right size")
    check(b.count(b"shdr") == 1 and b.count(b"EOS") == 1, "sf2: one shdr chunk with its EOS terminal")
    k = b.find(b"shdr")
    check(struct.unpack_from("<I", b, k + 4)[0] == 92, "sf2: shdr = 2 headers × 46 bytes")
    m = sf2(sizes={"smpl": 0x7FFFFFF0})
    check(struct.unpack_from("<I", m, m.find(b"smpl") + 4)[0] == 0x7FFFFFF0, "sf2 mutation: smpl size overridden")
    n = ncw()
    check(n[:4] == bytes([0x01, 0xA8, 0x9E, 0xD6]) and struct.unpack_from("<I", n, 16)[0] == 3000, "ncw: magic and frame count")
    blocks = 6
    check(struct.unpack_from("<I", n, 0x14)[0] == 120 and struct.unpack_from("<I", n, 0x18)[0] == 120 + 4 * (blocks + 1), "ncw: table and data offsets")
    check(struct.unpack_from("<I", n, 120 + 4 * (blocks + 1))[0] == 0x3E9A0C16, "ncw: first block magic")
    w = wav_bytes(data_size=0x7FFFFFFF)
    check(struct.unpack_from("<I", w, w.find(b"data") + 4)[0] == 0x7FFFFFFF and len(w) < 30000, "wav: lying data size, small file")
    blob = u32(8) + u32(3) + b"abcdefgh"
    mb = mutate_blob(blob, "big-all", random.Random(1))
    check(mb[:8] == u32(0x7FFFFFFF) * 2 and mb[8:] == b"abcdefgh", "mutate_blob big-all: small u32 fields → 0x7FFFFFFF")
    check(mutate_blob(blob, "t50", random.Random(1)) == blob[:8], "mutate_blob t50 halves")
    v = vstpreset()
    check(v[:4] == b"VST3" and v[struct.unpack_from("<q", v, 40)[0]:][:4] == b"List", "vstpreset: header points at its List")
    f = fxp()
    check(f[:4] == b"CcnK" and f[8:12] == b"FxCk" and struct.unpack(">I", f[4:8])[0] == len(f) - 8, "fxp: CcnK / FxCk with byteSize")
    check(verdict(dict(rc=124), 0, "") == "hang" and verdict(dict(rc=153), 0, "") == "disk" and verdict(dict(rc=139), 0, "") == "crash"
          and verdict(dict(rc=0), 600 * 2 ** 20, "result=OK") == "disk" and verdict(dict(rc=1), 0, "result=FAIL x") == "refused", "verdict classes")
    with tempfile.TemporaryDirectory() as t:
        got = gen_sfz(Path(t) / "sfz")
        check(len(got) >= 20 and all(Path(c["file"]).exists() for c in got), "gen_sfz writes every case")
        got = gen_ncw(Path(t) / "ncw")
        check(len(got) >= 14, "gen_ncw writes every case")
    print("selftest", "OK" if ok else "FAILED")
    return 0 if ok else 1


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--selftest", action="store_true")
    sub = ap.add_subparsers(dest="cmd")
    g = sub.add_parser("gen")
    g.add_argument("dir")
    g.add_argument("--family")
    r = sub.add_parser("run")
    r.add_argument("dir")
    r.add_argument("--range")
    r.add_argument("--only")
    r.add_argument("--family")
    r.add_argument("--force", action="store_true")
    r.add_argument("--timeout", type=int, default=60)
    s = sub.add_parser("summary")
    s.add_argument("dir")
    s.add_argument("--json")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "gen":
        return cmd_gen(a)
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "summary":
        return cmd_summary(a)
    ap.print_help()
    return 1


if __name__ == "__main__":
    sys.exit(main())
