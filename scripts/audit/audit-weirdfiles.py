#!/usr/bin/env python3
"""audit-weirdfiles.py: the weird-file robustness set (G.md §3 / §4 "Robustness"; dimension 6 of the G cards).

Generates, per project format, broken / hostile variants of a small valid base file and opens each one the way
File › Open does (``LYNX --projectjson <file> <out.json>``, headless) with a timeout per file. Every case is classed:

  crash    the process died on a signal (rc >= 128, or no report written)          → a CRASHES.md entry
  hang     the timeout hit (rc 124)
  refused  result=FAIL with a message (``next_step`` = the message names something the user can do)
  opened   result=OK (fine for "missing sample / plugin", "path" and "future version" cases; for a broken file it
           means LYNX read what it could: the class counts are kept so a silent empty project shows)

Case families (each format gets the ones that make sense for its container):
  zero        zero-length file
  trunc-N     truncated to N % of its bytes (1, 25, 50, 90, 99) and to the bare magic
  garbage     a valid header / magic followed by random bytes
  flip-K      K seeded random byte flips inside the body
  bigsize     a chunk / length field set to a huge value (FLhd / FLdt / event varint; MThd / MTrk; mmpz length; zip sizes)
  surrogate   a lone UTF-16 surrogate in an FL text event (comment, title, channel name)  (B4-1)
  future      a future format / program version number
  deep        deep nesting (XML / JSON) / entity expansion (XML)
  nan         NaN / huge numbers in numeric fields
  missing-sample, missing-plugin   references that cannot be resolved
  path-unicode, path-long          the valid base under a non-ASCII folder / a > 300-character path
  zipslip     a .dawproject entry named ../../outside (nothing may be written outside the scratch folder)

usage:
  audit-weirdfiles.py gen  --out DIR [--formats flp,als,...]           only write the files (DIR/<fmt>/<case>.<ext>)
  audit-weirdfiles.py run  --out DIR [--app LYNX] [--timeout 60] [--formats ...] [--card-lines]
  audit-weirdfiles.py saveback --out DIR [--app LYNX]   every "opened" case of DIR/weird.jsonl saved as .lynx with
                                                         --convert190rm (open → save → read back, the B4-1 check):
                                                         DIR/saveback.jsonl + a summary line per format
  audit-weirdfiles.py --selftest | --help
Outputs: DIR/cases.tsv (fmt case class rc wall_s rss_mb next_step message), DIR/weird.jsonl (resumable), DIR/summary.json,
DIR/repro/ (a copy of every crash / hang file). Bases default to local files (FL 2026 Data, the 190ug .als list, repo demos);
override with --base fmt=path. Display: the route runs headless (DISPLAY unset), as corpus-pass.sh does.
"""
from __future__ import annotations

import argparse
import gzip
import io
import json
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import time
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

FL = "/mnt/c/Program Files/Image-Line/FL Studio 2026/Data"
REPO = HERE.parent.parent
BASES = {
    "flp": FL + "/System/Render tests/3OSC.flp",
    "flp-sampler": FL + "/System/Render tests/Sampler.flp",
    "als": "/mnt/c/ProgramData/Ableton/Live 12 Trial/Resources/Core Library/Lessons/Sets/Driver Error Compensation.als",
    "dawproject": "/mnt/e/lynx-work/dawproj190jf/e2e/rich.dawproject",
    "flm": "/mnt/e/lynx-work/tutorials190pg/content/Sunrise.flm",
    "mid": "",   # picked from the corpus list (smallest file with notes) unless --base mid=…
    "mmp": "/mnt/e/lynx-work/lmms_190tx/test/proj/t3_afp.mmp",
    "mmpz": "/home/kauan/lynx-scratch190ww/G/lmms/squashfs-root/usr/share/lmms/projects/shorties/Greshz-CoolSnip.mmpz",
    "lynx": str(REPO / "resources/demos/LYNX Demo - Sunrise.lynx"),
    "mod": "/mnt/e/lynx-work/190nw/modules/10kdub.mod",
    "xm": "/mnt/e/lynx-work/190nw/modules/amanitadream.xm",
    "it": "/mnt/e/lynx-work/190nw/modules/alonely.it",
    "s3m": "/mnt/e/lynx-work/190nw/modules/tr-solarwar.s3m",
    "blx": "/mnt/e/lynx-work/bandlab190jr/a1/jr/j-blx/Scratch Song.blx",
    # (190ww wave 2) a modern GarageBand song (a folder: Alternatives/000/ProjectData is the binary song)
    "band": "/mnt/e/lynx-work/band190ic/samples/Pluckypan_Astronomia/repo/Astronomia Mac.band",
    # (190ww wave 2) packages opened the app's way (File › Open of a .zip: extracted, then the project inside opens);
    # the base is LYNX's own zipped package of a demo, the .flp cases use the flp base
    "zipapp": "/mnt/e/lynx-work/190ww/formats/pkg/sunrise.zip",
}
# (190ww wave 3) bases for the recipes of evidence/G/_weird/untrusted-sizes.md (static read of the readers)
BASES.update({
    "als-midi": "/mnt/e/lynx-work/ableton034_190ug/live/saved/s2-live Project/s2-voice.als",
    "mmp-bb": "/mnt/e/lynx-work/lmms_190tx/test/proj/t4_bb.mmp",
})
APP_ROUTE = {"zipapp"}          # formats opened through the app's start-up open (--opentime on Xvfb), not --projectjson
GIB = 1 << 30
APP_DEFAULT = "/mnt/e/lynx-work/audit035/tools-data/bin-190wi/LYNX"
NEXT_STEP = re.compile(r"\b(try|re-?save|save it|open it|update|newer|install|download|locate|find|check|repair|export|"
                       r"older|instead|again|contact|report|use |choose|select|convert)\b", re.I)


# --------------------------------------------------------------------------------------------- generic mutations
def generic(base: bytes, ext: str, magic_len: int, rnd: random.Random):
    n = len(base)
    yield "zero", b""
    yield "trunc-magic", base[:magic_len]
    for pct in (1, 25, 50, 90, 99):
        yield f"trunc-{pct}", base[: max(magic_len + 1, n * pct // 100)]
    yield "garbage", base[:magic_len] + bytes(rnd.getrandbits(8) for _ in range(min(n, 65536)))
    for k in (1, 16, 256):
        b = bytearray(base)
        for _ in range(k):
            i = rnd.randrange(magic_len, n) if n > magic_len else 0
            b[i] = rnd.getrandbits(8)
        yield f"flip-{k}", bytes(b)


# --------------------------------------------------------------------------------------------- .flp
def flp_events(buf: bytes):
    """(offset, id, header_len, payload_len) of every event after FLdt; clean-room reader of the container."""
    assert buf[:4] == b"FLhd"
    hl = struct.unpack_from("<I", buf, 4)[0]
    p = 8 + hl
    assert buf[p:p + 4] == b"FLdt"
    p += 8
    out = []
    while p < len(buf):
        o = p
        eid = buf[p]; p += 1
        if eid < 64:
            ln = 1
        elif eid < 128:
            ln = 2
        elif eid < 192:
            ln = 4
        else:
            ln = 0; sh = 0
            while True:
                c = buf[p]; p += 1
                ln |= (c & 0x7F) << sh; sh += 7
                if not c & 0x80:
                    break
        out.append((o, eid, p - o, ln))
        p += ln
    return out


def varint(n: int) -> bytes:
    o = bytearray()
    while True:
        c = n & 0x7F; n >>= 7
        o.append(c | (0x80 if n else 0))
        if not n:
            return bytes(o)


def flp_replace_text(buf: bytes, eid: int, data: bytes, insert_after: int = 199) -> bytes:
    """replace (or insert after event `insert_after`) the text event `eid`; fixes the FLdt size."""
    ev = flp_events(buf)
    hl = struct.unpack_from("<I", buf, 4)[0]
    dt = 8 + hl
    new_ev = bytes([eid]) + varint(len(data)) + data
    for o, i, h, ln in ev:
        if i == eid:
            out = buf[:o] + new_ev + buf[o + h + ln:]
            break
    else:
        at = next((o + h + ln for o, i, h, ln in ev if i == insert_after), dt + 8)
        out = buf[:at] + new_ev + buf[at:]
    out = bytearray(out)
    struct.pack_into("<I", out, dt + 4, len(out) - dt - 8)
    return bytes(out)


def gen_flp(base: bytes, rnd, extra: dict):
    yield from generic(base, "flp", 22, rnd)
    hl = struct.unpack_from("<I", base, 4)[0]
    dt = 8 + hl
    b = bytearray(base); struct.pack_into("<I", b, 4, 0xFFFFFFFF); yield "bigsize-FLhd", bytes(b)
    b = bytearray(base); struct.pack_into("<I", b, dt + 4, 0x7FFFFFFF); yield "bigsize-FLdt", bytes(b)
    b = bytearray(base); struct.pack_into("<H", b, 12, 0xFFFF); yield "bigsize-channels", bytes(b)
    b = bytearray(base); struct.pack_into("<H", b, 14, 0); yield "ppq-zero", bytes(b)
    ev = flp_events(base)
    o, i, h, ln = next(e for e in ev if e[1] >= 192 and e[3] > 4)
    yield "bigsize-event", base[:o] + bytes([i]) + varint(0x0FFFFFFF) + base[o + h:]
    lone = "ab".encode("utf-16-le") + struct.pack("<H", 0xD83D) + "c".encode("utf-16-le") + b"\0\0"
    yield "surrogate-comment", flp_replace_text(base, 0xC3, lone)
    yield "surrogate-title", flp_replace_text(base, 0xC2, lone)
    yield "surrogate-lowonly", flp_replace_text(base, 0xC3, struct.pack("<H", 0xDC00) + b"\0\0")
    yield "surrogate-channelname", flp_replace_text(base, 0xCB, lone, insert_after=0x40 if any(e[1] == 0x40 for e in ev) else 199)
    yield "future-version", flp_replace_text(base, 0xC7, b"99.9.9.9999\0")
    b = bytearray(base); struct.pack_into("<H", b, 8, 0x7FFF); yield "future-format", bytes(b)
    if extra.get("sampler"):
        sb = extra["sampler"]
        yield "missing-sample", flp_replace_text(sb, 0xC4, "Z:\\no\\such\\folder\\gone.wav\0".encode("utf-16-le"))
    # missing plugin: rename the first plugin-name event (0xC9) to a plugin that does not exist
    if any(e[1] == 0xC9 for e in ev):
        yield "missing-plugin", flp_replace_text(base, 0xC9, "No Such Plugin 9000\0".encode("utf-16-le"))


# --------------------------------------------------------------------------------------------- XML (.als / .mmp)
def gen_xmltext(xml: bytes, kind: str, rnd):
    """mutations of the XML text (wrapped by the caller: gzip for .als, raw for .mmp, length+zlib for .mmpz)."""
    s = xml.decode("utf-8", "replace")
    yield "xml-trunc-50", xml[: len(xml) // 2]
    yield "xml-garbage", xml[:200] + bytes(rnd.getrandbits(8) for _ in range(4096))
    yield "xml-notxml", b"this is not XML at all \x00\x01\x02"
    yield "deep", ("<?xml version='1.0'?>" + "<a>" * 200000 + "</a>" * 200000).encode()
    lol = ("<?xml version='1.0'?><!DOCTYPE l [<!ENTITY a 'lollollollollollollol'>" +
           "".join(f"<!ENTITY {chr(98 + k)} '{('&' + chr(97 + k) + ';') * 10}'>" for k in range(8)) +
           "]><Ableton><x>&i;</x></Ableton>")
    yield "entity-expansion", lol.encode()
    if kind == "als":
        yield "future-version", re.sub(r'MajorVersion="\d+"', 'MajorVersion="99"', re.sub(r'Creator="[^"]*"', 'Creator="Ableton Live 99.0"', s)).encode()
        yield "nan", re.sub(r'(<Tempo>.*?<Manual Value=")[^"]*', r"\g<1>nan", s, count=1, flags=re.S).replace(
            '<Manual Value="', '<Manual Value="1e308', 1).encode()
        yield "missing-sample", re.sub(r'(<Path Value=")[^"]*', r"\1/no/such/folder/gone.wav", re.sub(r'(<RelativePath Value=")[^"]*', r"\1../gone/gone.wav", s)).encode()
        yield "missing-plugin", re.sub(r'(<PlugName Value=")[^"]*', r"\1No Such Plugin 9000", s).encode()
    else:
        yield "future-version", re.sub(r'version="[^"]*"', 'version="99.0"', s, count=1).replace('creatorversion="', 'creatorversion="99.', 1).encode()
        yield "nan", re.sub(r'bpm="[^"]*"', 'bpm="nan"', s).encode()
        yield "missing-sample", re.sub(r'src="[^"]*"', 'src="/no/such/folder/gone.wav"', s).encode()


def gen_als(base: bytes, rnd, extra):
    yield from generic(base, "als", 2, rnd)
    xml = gzip.decompress(base)
    yield "gzip-of-trunc", gzip.compress(xml[: len(xml) // 3])
    yield "plain-xml", xml
    for name, x in gen_xmltext(xml, "als", rnd):
        yield name, gzip.compress(x)


def gen_mmp(base: bytes, rnd, extra):
    yield from generic(base, "mmp", 5, rnd)
    yield from gen_xmltext(base, "mmp", rnd)


def gen_mmpz(base: bytes, rnd, extra):
    yield from generic(base, "mmpz", 4, rnd)
    xml = zlib.decompress(base[4:])
    yield "bigsize-length", struct.pack(">I", 0xFFFFFFF0) + base[4:]
    yield "zero-length-field", struct.pack(">I", 0) + base[4:]
    for name, x in gen_xmltext(xml, "mmp", rnd):
        yield name, struct.pack(">I", len(x)) + zlib.compress(x)


# --------------------------------------------------------------------------------------------- zip (.dawproject / .blx)
def zip_rewrite(base: bytes, edit) -> bytes:
    zin = zipfile.ZipFile(io.BytesIO(base))
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for it in zin.infolist():
            r = edit(it.filename, zin.read(it.filename))
            if r is None:
                continue
            for name, data in (r if isinstance(r, list) else [(it.filename, r)]):
                z.writestr(name, data)
    return out.getvalue()


def gen_zip(base: bytes, rnd, extra, kind):
    yield from generic(base, kind, 4, rnd)
    zin = zipfile.ZipFile(io.BytesIO(base))
    names = zin.namelist()
    main = next((n for n in names if n.endswith("project.xml")), None) or next((n for n in names if n.endswith((".json", ".xml"))), names[0])
    yield "no-main-entry", zip_rewrite(base, lambda n, d: None if n == main else d)
    yield "main-garbage", zip_rewrite(base, lambda n, d: bytes(rnd.getrandbits(8) for _ in range(2048)) if n == main else d)
    yield "main-trunc", zip_rewrite(base, lambda n, d: d[: len(d) // 2] if n == main else d)
    yield "zipslip", zip_rewrite(base, lambda n, d: [(n, d), ("../../../../lynx-weird-zipslip.txt", b"outside")] if n == main else d)
    yield "deep", zip_rewrite(base, lambda n, d: (("<?xml version='1.0'?>" + "<a>" * 200000 + "</a>" * 200000).encode() if main.endswith(".xml")
                                                  else ("[" * 200000 + "]" * 200000).encode()) if n == main else d)
    t = zin.read(main).decode("utf-8", "replace")
    if main.endswith(".xml"):
        yield "future-version", zip_rewrite(base, lambda n, d: re.sub(r'version="[^"]*"', 'version="99.0"', t, count=1).encode() if n == main else d)
        yield "nan", zip_rewrite(base, lambda n, d: re.sub(r'(bpm|value|time|duration)="[0-9.eE+-]+"', r'\1="nan"', t).encode() if n == main else d)
        yield "missing-sample", zip_rewrite(base, lambda n, d: None if n.lower().endswith((".wav", ".flac", ".ogg", ".mp3", ".aif", ".aiff")) else d)
    # huge declared size in the first local header (the reader must not trust it)
    b = bytearray(base)
    if b[:4] == b"PK\x03\x04":
        struct.pack_into("<I", b, 22, 0xFFFFFFF0)
        yield "bigsize-entry", bytes(b)


# --------------------------------------------------------------------------------------------- MIDI
def gen_mid(base: bytes, rnd, extra):
    yield from generic(base, "mid", 14, rnd)
    b = bytearray(base); struct.pack_into(">I", b, 4, 0x7FFFFFFF); yield "bigsize-MThd", bytes(b)
    i = base.find(b"MTrk")
    if i > 0:
        b = bytearray(base); struct.pack_into(">I", b, i + 4, 0x7FFFFFFF); yield "bigsize-MTrk", bytes(b)
    b = bytearray(base); struct.pack_into(">H", b, 10, 0xFFFF); yield "ntracks-65535", bytes(b)
    b = bytearray(base); struct.pack_into(">H", b, 12, 0); yield "division-zero", bytes(b)
    b = bytearray(base); struct.pack_into(">H", b, 12, 0xE250); yield "division-smpte", bytes(b)
    trk = b"\x00\xFF\x51\x03\x00\x00\x00" + b"\x00\x90\x3C\x64" + b"\x00\xF0\x8F\xFF\xFF\xFF\x7F\x01" + b"\x00\xFF\x2F\x00"
    yield "tempo-zero+sysex-huge", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk
    trk = b"\x00\x3C\x64" + b"\x60\x3C\x00" + b"\x00\xFF\x2F\x00"
    yield "running-status-no-status", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk
    trk = b"".join(b"\x00\x90\x3C\x64" for _ in range(200000)) + b"\x00\xFF\x2F\x00"
    yield "200k-overlapping-notes", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk
    trk = b"\x8F\xFF\xFF\xFF\x7F\x90\x3C\x64\x00\x80\x3C\x00\x00\xFF\x2F\x00"
    yield "delta-huge", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk


# --------------------------------------------------------------------------------------------- .lynx (JSON)
def gen_lynx(base: bytes, rnd, extra):
    yield from generic(base, "lynx", 1, rnd)
    d = json.loads(base)
    s = base.decode("utf-8")
    yield "deep", ("[" * 200000 + "]" * 200000).encode()
    yield "future-version", json.dumps({**d, "version": 999, "format": d.get("format")}).encode()
    yield "nan", re.sub(r'"bpm"\s*:\s*[0-9.]+', '"bpm": 1e999', s).encode()
    yield "negative-sizes", re.sub(r'"(length|len|bars)"\s*:\s*[0-9.]+', r'"\1": -1e9', s).encode()
    yield "surrogate", s.replace('"name": "', '"name": "\\ud83d x', 1).replace('"name":"', '"name":"\\ud83d x', 1).encode()
    yield "missing-sample", re.sub(r'"(sample|file|path)"\s*:\s*"[^"]+\.(wav|flac|mp3|ogg|aif)"', r'"\1": "/no/such/folder/gone.wav"', s).encode()
    yield "missing-plugin", re.sub(r'"(pluginId|pluginPath|fileOrIdentifier|identifier)"\s*:\s*"[^"]*"', r'"\1": "/no/such/NoSuchPlugin9000.vst3"', s).encode()
    yield "wrong-types", json.dumps({**d, "channels": "x", "patterns": 5, "mixer": None}).encode()


# --------------------------------------------------------------------------------------------- modules / flm
def gen_module(base: bytes, rnd, extra, ext):
    yield from generic(base, ext, {"mod": 20, "xm": 60, "it": 4, "s3m": 48}[ext], rnd)
    b = bytearray(base)
    if ext == "xm" and len(b) > 80:
        struct.pack_into("<H", b, 70, 0xFFFF); struct.pack_into("<H", b, 72, 0xFFFF); yield "bigsize-counts", bytes(b)
    elif ext == "mod" and len(b) > 1084:
        for s in range(31):
            struct.pack_into(">H", b, 20 + s * 30 + 22, 0xFFFF)
        b[950] = 128
        yield "bigsize-counts", bytes(b)
    elif ext == "it" and len(b) > 40:
        for o in (32, 34, 36, 38):
            struct.pack_into("<H", b, o, 0xFFFF)
        yield "bigsize-counts", bytes(b)
    elif ext == "s3m" and len(b) > 40:
        for o in (32, 34, 36):
            struct.pack_into("<H", b, o, 0xFFFF)
        yield "bigsize-counts", bytes(b)


def gen_flm(base: bytes, rnd, extra):
    yield from generic(base, "flm", 8, rnd)
    b = bytearray(base)
    for off in (4, 8, 12):
        if len(b) > off + 4:
            c = bytearray(base); struct.pack_into("<I", c, off, 0x7FFFFFFF); yield f"bigsize-at{off}", bytes(c)


# --------------------------------------------------------------------------------------------- wave 2 (190ww lead): bombs etc.
def zip_stream(entries) -> bytes:
    """entries: (name, bytes | ("zeros", n)); big zero entries are written in pieces (the zip stays small)."""
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, data in entries:
            if isinstance(data, tuple):
                with z.open(name, "w", force_zip64=True) as w:
                    left, piece = data[1], bytes(16 << 20)
                    while left > 0:
                        n = min(left, len(piece)); w.write(piece[:n]); left -= n
            else:
                z.writestr(name, data)
    return out.getvalue()


def gen_zip_bombs(base: bytes, kind):
    """.dawproject: the main XML inflated to 512 MiB (RAM), an audio entry inflated to 1 GiB (disk / RAM), 100k entries."""
    zin = zipfile.ZipFile(io.BytesIO(base))
    names = zin.namelist()
    main = next((n for n in names if n.endswith("project.xml")), names[0])
    t = zin.read(main)
    pad = t.replace(b"?>", b"?>" + b" " * 64, 1)
    ents = [(n, zin.read(n)) for n in names if n != main]
    # project.xml with 512 MiB of white space before the root element
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        with z.open(main, "w", force_zip64=True) as w:
            head, rest = t.split(b"?>", 1) if b"?>" in t else (b"", t)
            w.write(head + b"?>" if head else b"")
            piece = b" " * (16 << 20)
            for _ in range(32):
                w.write(piece)
            w.write(rest)
        for n, d in ents:
            z.writestr(n, d)
    yield "bomb-main-512m", out.getvalue()
    audio = next((n for n in names if n.lower().endswith((".wav", ".flac", ".ogg", ".aif", ".aiff", ".mp3"))), None)
    if audio:
        yield "bomb-audio-1g", zip_stream([(main, t)] + [(n, ("zeros", GIB) if n == audio else d) for n, d in ents])
    yield "entries-100k", zip_stream([(main, t)] + ents + [(f"x/{i:06d}.txt", b"") for i in range(100000)])
    del pad


def gen_zipapp(base: bytes, rnd, extra):
    """packages through File › Open (.zip → extracted into Documents/LYNX/Projects/Unpacked → the project inside opens)."""
    zin = zipfile.ZipFile(io.BytesIO(base))
    proj = next(n for n in zin.namelist() if n.endswith(".lynx"))
    lyn = zin.read(proj)
    flp = extra.get("flp", b"")
    yield "flpzip-base", zip_stream([("Song/Song.flp", flp)])
    yield "flpzip-trunc", zip_stream([("Song/Song.flp", flp[: len(flp) // 2])])
    yield "flpzip-garbage", zip_stream([("Song/Song.flp", bytes(rnd.getrandbits(8) for _ in range(4096)))])
    yield "no-project", zip_stream([("readme.txt", b"no project here")])
    yield "zipslip", zip_stream([(proj, lyn), ("../../../../lynx-weird-zipslip-app.txt", b"outside")])
    yield "bomb-1g", zip_stream([(proj, lyn), ("Samples/big.wav", ("zeros", GIB))])
    yield "entries-100k", zip_stream([(proj, lyn)] + [(f"x/{i:06d}.txt", b"") for i in range(100000)])
    yield "deep-path", zip_stream([(proj, lyn), ("/".join(["d"] * 400) + "/x.txt", b"x")])
    b = bytearray(base)
    cd = b.rfind(b"PK\x01\x02")
    while cd >= 0:      # every central-directory entry claims ~4 GiB uncompressed
        struct.pack_into("<I", b, cd + 24, 0xFFFFFFF0)
        cd = b.rfind(b"PK\x01\x02", 0, cd)
    yield "declared-huge", bytes(b)
    yield "flpzip-band-name", zip_stream([("Song/Song.flp", flp), ("Song.band/projectData", b"<?xml version='1.0'?><plist/>")])


def band_folder(path: Path, data: bytes, src: Path):
    """a .band package folder holding <data> as Alternatives/000/ProjectData (plus the small plists of the base)."""
    (path / "Alternatives/000").mkdir(parents=True, exist_ok=True)
    (path / "Alternatives/000/ProjectData").write_bytes(data)
    for rel in ("projectData", "Resources/ProjectInformation.plist", "Alternatives/000/MetaData.plist"):
        if (src / rel).exists():
            (path / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src / rel, path / rel)


def gen_band(base: bytes, rnd, extra):
    """mutations of Alternatives/000/ProjectData (chunks: '#G\\xc0\\xab' header, u64 size at +16)."""
    yield from generic(base, "band", 4, rnd)
    heads = [m.start() for m in re.finditer(re.escape(b"#G\xc0\xab"), base)][:4]
    for k, h in enumerate(heads):
        for tag, v in (("huge", 0x7FFFFFFFFFFFFFF0), ("4g", 0xFFFFFFF0), ("neg", 0xFFFFFFFFFFFFFFFF), ("zero", 0)):
            if h + 24 <= len(base):
                b = bytearray(base); struct.pack_into("<Q", b, h + 16, v); yield f"chunk{k}-size-{tag}", bytes(b)
    # (wave 3) the plist beside the song: nested 200,000 deep, and a binary plist whose offset table repeats one big object
    yield "plist-deep::" , b"<?xml version='1.0'?><plist version='1.0'>" + b"<array>" * 200000 + b"</array>" * 200000 + b"</plist>"
    yield "bplist-dup-offsets::", bplist_dup_offsets()
    # 20,000 copies of the second chunk header with no body (a chunk-count flood)
    if len(heads) > 1:
        yield "chunk-flood", base + base[heads[1]:heads[1] + 24] * 20000


def gen_mid2(base: bytes, rnd, extra):
    trk = b"\x00\x90\x3C\x64" + b"\x00\x3C\x00\x00\x3C\x64" * 500000 + b"\x00\xFF\x2F\x00"
    yield "running-status-flood-1m", b"MThd" + struct.pack(">IHHH", 6, 1, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk
    one = b"\x00\x90\x3C\x64\x60\x80\x3C\x00\x00\xFF\x2F\x00"
    yield "tracks-65535-real", b"MThd" + struct.pack(">IHHH", 6, 1, 65535, 96) + (b"MTrk" + struct.pack(">I", len(one)) + one) * 65535
    yield "chunk-len-past-eof", b"MThd" + struct.pack(">IHHH", 6, 1, 2, 96) + b"MTrk" + struct.pack(">I", len(one)) + one + b"MTrk" + struct.pack(">I", 0x7FFFFFF0) + one
    meta = b"\x00\xFF\x03\x8F\xFF\xFF\xFF\x7F" + b"x" * 16 + b"\x00\xFF\x2F\x00"
    yield "meta-len-huge", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(meta)) + meta
    yield "ppq-zero-notes", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 0) + b"MTrk" + struct.pack(">I", len(one)) + one


def gen_module2(base: bytes, rnd, extra, ext):
    b = bytearray(base)
    if ext == "mod" and len(b) > 1084:
        b[950] = 128
        for i in range(128):
            b[952 + i] = 127                          # 128 patterns × 1 KiB past the end of the file
        yield "orders-past-eof", bytes(b)
        c = bytearray(base)
        for s_ in range(31):
            struct.pack_into(">H", c, 20 + s_ * 30 + 26, 0xFFF0); struct.pack_into(">H", c, 20 + s_ * 30 + 28, 0xFFFF)
        yield "loops-past-eof", bytes(c)
    elif ext == "xm" and len(b) > 80:
        hs = struct.unpack_from("<I", b, 60)[0]
        p0 = 60 + hs
        if p0 + 9 <= len(b):
            c = bytearray(base); struct.pack_into("<H", c, p0 + 7, 0xFFFF); yield "pattern-packed-past-eof", bytes(c)
            c = bytearray(base); struct.pack_into("<H", c, p0 + 5, 0xFFFF); yield "pattern-rows-65535", bytes(c)
            c = bytearray(base); struct.pack_into("<I", c, p0, 0x7FFFFFF0); yield "pattern-header-huge", bytes(c)
    elif ext in ("it", "s3m") and len(b) > 0x70:
        if ext == "it":
            o, i_, s_, p_ = struct.unpack_from("<4H", b, 0x20); base_ = 0xC0 + o; width = 4
            ptrs = [("ins", base_), ("smp", base_ + 4 * i_), ("pat", base_ + 4 * i_ + 4 * s_)]
            counts = {"ins": i_, "smp": s_, "pat": p_}
        else:
            o, i_, p_ = struct.unpack_from("<3H", b, 0x20); base_ = 0x60 + o; width = 2
            ptrs = [("ins", base_), ("pat", base_ + 2 * i_)]
            counts = {"ins": i_, "pat": p_}
        for tag, off in ptrs:
            if counts[tag] and off + width <= len(b):
                c = bytearray(base)
                struct.pack_into("<I" if width == 4 else "<H", c, off, 0xFFFFFFF0 if width == 4 else 0xFFF0)
                yield f"{tag}-pointer-past-eof", bytes(c)
        if ext == "it":
            # the first sample header's length and the pattern's packed length set huge
            so = struct.unpack_from("<I", b, base_ + 4 * i_)[0] if s_ else 0
            if so and so + 0x50 <= len(b):
                c = bytearray(base); struct.pack_into("<I", c, so + 0x30, 0x7FFFFFF0); yield "sample-length-huge", bytes(c)
            po = struct.unpack_from("<I", b, base_ + 4 * i_ + 4 * s_)[0] if p_ else 0
            if po and po + 8 <= len(b):
                c = bytearray(base); struct.pack_into("<H", c, po, 0xFFFF); struct.pack_into("<H", c, po + 2, 0xFFFF); yield "pattern-len-rows-huge", bytes(c)


# --------------------------------------------------------------------------------------------- wave 3: untrusted-sizes.md recipes
def deep_inside_root(xml: bytes, root: bytes, n=200000) -> bytes:
    i = xml.find(b"<" + root); j = xml.find(b">", i) + 1
    return xml[:j] + b"<a>" * n + b"</a>" * n + xml[j:]


def bplist_dup_offsets(n=1000000) -> bytes:
    """binary plist: object 0 = <data> of n bytes at offset 8; an offset table of n entries all pointing at it."""
    obj = b"\x4F\x12" + struct.pack(">I", n) + bytes(n)
    off_table = bytes([8]) * n
    body = b"bplist00" + obj
    trailer = bytes(6) + bytes([1, 1]) + struct.pack(">QQQ", n, 0, len(body))
    return body + off_table + trailer


def it_shared_samples(nsmp=1024, size=8 << 20) -> bytes:
    """an .it with nsmp sample headers that all point at one header claiming 0x0FFFFFFF frames, the file padded to size."""
    ordn = 2
    hdr = bytearray(0xC0)
    hdr[0:4] = b"IMPM"; hdr[4:12] = b"shared  "
    struct.pack_into("<HHHHHHHH", hdr, 0x20, ordn, 0, nsmp, 0, 0x0214, 0x0200, 0x0009, 0)
    hdr[0x30] = 128; hdr[0x31] = 48; hdr[0x32] = 6; hdr[0x33] = 125; hdr[0x34] = 128
    for c in range(64):
        hdr[0x40 + c] = 32; hdr[0x80 + c] = 64
    orders = bytes([0, 255])
    smp_at = 0xC0 + ordn + 4 * nsmp
    data_at = smp_at + 0x50
    sh = bytearray(0x50)
    sh[0:4] = b"IMPS"; sh[0x11] = 64; sh[0x12] = 0x01; sh[0x13] = 64
    struct.pack_into("<IIIIII", sh, 0x30, 0x0FFFFFFF, 0, 0, 8363, 0, 0)
    struct.pack_into("<I", sh, 0x48, data_at)
    sh[0x2E] = 0x01
    f = bytes(hdr) + orders + struct.pack("<I", smp_at) * nsmp + bytes(sh)
    return f + bytes(size - len(f))


def gen_wave3(fmt, base: bytes, bases: dict):
    if fmt == "als":
        xml = gzip.decompress(base)
        yield "deep-inside-root", gzip.compress(deep_inside_root(xml, b"Ableton"))
        if os.path.exists(bases.get("als-midi", "")):
            m = gzip.decompress(open(bases["als-midi"], "rb").read())
            m2 = re.sub(rb'<LoopOn Value="true"', b'<LoopOn Value="false"', m)
            for tag, val in (("minus1e30", b"-1e30"), ("minusinf", b"-inf"), ("nan", b"nan")):
                yield f"note-time-{tag}", gzip.compress(re.sub(rb'(<MidiNoteEvent Time=")[^"]*', rb"\g<1>" + val, m2, count=1))
    elif fmt == "mmp":
        yield "deep-inside-root", deep_inside_root(base, b"lmms-project")
        if os.path.exists(bases.get("mmp-bb", "")):
            b = open(bases["mmp-bb"], "rb").read()
            yield "bbtco-len-1e12", re.sub(rb'(<bbtco[^>]*\blen=")[^"]*', rb"\g<1>1000000000000", b)
            yield "bbtco-len-1e12-timesig", re.sub(rb'timesig_denominator="[^"]*"', b'timesig_denominator="1000000"',
                                                    re.sub(rb'(<bbtco[^>]*\blen=")[^"]*', rb"\g<1>1000000000000", b))
    elif fmt == "dawproject":
        zin = zipfile.ZipFile(io.BytesIO(base)); t = zin.read("project.xml")
        yield "deep-inside-root", zip_rewrite(base, lambda n, d: deep_inside_root(d, b"Project") if n == "project.xml" else d)
        selfref = t.replace(b'<Clips id="id47">', b'<Clips id="id47"><Clip time="0" duration="4" reference="id46"/>', 1)
        yield "clip-self-reference", zip_rewrite(base, lambda n, d: selfref if n == "project.xml" else d)
        loop2 = t.replace(b'reference="id48"/>', b'reference="id47"/>', 1)
        yield "clip-references-own-clips", zip_rewrite(base, lambda n, d: loop2 if n == "project.xml" else d)
    elif fmt == "flp":
        b = bytearray(base)
        ev = b"".join(b"\x41" + struct.pack("<H", c) + b"\x40" + struct.pack("<H", c) + b"\x44\x01\x00" for c in range(65536))
        x = bytes(b) + ev; x = bytearray(x); struct.pack_into("<I", x, 18, len(x) - 22)
        yield "event-flood-channels-patterns", bytes(x)
        x = bytearray(bytes(b) + b"\xEC\x00" * 10_000_000); struct.pack_into("<I", x, 18, len(x) - 22)
        yield "event-flood-inserts-1e7", bytes(x)
    elif fmt == "mid":
        trk = b"\x00\x90\x3C\x40" + b"\x01\x3C\x40" * 2_000_000 + b"\x00\xFF\x2F\x00"
        yield "noteon-flood-2m-no-offs", b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk
        one = b"\x00\x90\x3C\x64\x60\x80\x3C\x00\x00\xFF\x2F\x00"
        yield "smpte-0-ticks", b"MThd" + struct.pack(">IHH", 6, 0, 1) + bytes([0xE2, 0x00]) + b"MTrk" + struct.pack(">I", len(one)) + one
    elif fmt == "it":
        yield "shared-sample-pointers-1024", it_shared_samples()


# --------------------------------------------------------------------------------------------- driver
def pick_mid(listfile: str | None) -> str:
    cands = []
    if listfile and os.path.exists(listfile):
        for line in open(listfile):
            if line.startswith("mid|"):
                p = line.strip().split("|", 1)[1]
                try:
                    data = open(p, "rb").read()
                except OSError:
                    continue
                if data[:4] == b"MThd" and b"\x90" in data and 200 < len(data) < 20000:
                    cands.append((len(data), p))
    return sorted(cands)[0][1] if cands else ""


def generate(out: Path, formats, bases, seed=35) -> list[tuple[str, str, Path]]:
    rnd = random.Random(seed)
    made = []
    for fmt in formats:
        bp = bases.get(fmt)
        if not bp or not os.path.exists(bp):
            print(f"  {fmt}: no base file ({bp or 'none'}), skipped", file=sys.stderr)
            continue
        bpath = Path(bp)
        if fmt == "band":
            base = (bpath / "Alternatives/000/ProjectData").read_bytes()
        else:
            base = open(bp, "rb").read()
        ext = fmt
        d = out / fmt
        d.mkdir(parents=True, exist_ok=True)
        extra = {}
        if fmt == "zipapp" and os.path.exists(bases.get("flp", "")):
            extra["flp"] = open(bases["flp"], "rb").read()
        if fmt == "flp" and os.path.exists(bases.get("flp-sampler", "")):
            extra["sampler"] = open(bases["flp-sampler"], "rb").read()
        g = {"flp": gen_flp, "als": gen_als, "mmp": gen_mmp, "mmpz": gen_mmpz, "mid": gen_mid, "lynx": gen_lynx, "flm": gen_flm,
             "dawproject": lambda b, r, e: gen_zip(b, r, e, "dawproject"), "blx": gen_lynx,
             "mod": lambda b, r, e: gen_module(b, r, e, "mod"), "xm": lambda b, r, e: gen_module(b, r, e, "xm"),
             "it": lambda b, r, e: gen_module(b, r, e, "it"), "s3m": lambda b, r, e: gen_module(b, r, e, "s3m"),
             "band": gen_band, "zipapp": gen_zipapp}[fmt]
        wave2 = {"dawproject": lambda b, r, e: gen_zip_bombs(b, "dawproject"), "mid": gen_mid2,
                 "mod": lambda b, r, e: gen_module2(b, r, e, "mod"), "xm": lambda b, r, e: gen_module2(b, r, e, "xm"),
                 "it": lambda b, r, e: gen_module2(b, r, e, "it"), "s3m": lambda b, r, e: gen_module2(b, r, e, "s3m")}.get(fmt)
        if wave2:
            g0 = g
            g = (lambda g0, w: lambda b, r, e: (x for gen in (g0(b, r, e), w(b, r, e)) for x in gen))(g0, wave2)
        if fmt == "zipapp":
            ext = "zip"
        made.append((fmt, "base", Path(bp)))
        g1 = g
        g = (lambda g1, fmt: lambda b, r, e: (x for gen in (g1(b, r, e), gen_wave3(fmt, b, bases)) for x in gen))(g1, fmt)
        for name, data in g(base, rnd, extra):
            p = d / f"{name}.{ext}"
            if fmt == "band":
                if name.endswith("::"):          # the case replaces projectData (the plist), not the binary song
                    name = name[:-2]; p = d / f"{name}.{ext}"
                    if p.exists():
                        shutil.rmtree(p)
                    band_folder(p, base, bpath); (p / "projectData").write_bytes(data)
                else:
                    if p.exists():
                        shutil.rmtree(p)
                    band_folder(p, data, bpath)
            else:
                p.write_bytes(data)
            made.append((fmt, name, p))
        # paths: the valid base under a non-ASCII folder and under a > 300-character path
        u = d / "Ação 音楽 🎵 Ünïcödé — test"
        u.mkdir(exist_ok=True)
        if bpath.is_dir():
            if (u / f"Projeto ç 曲 {bpath.stem[:20]}.{ext}").exists():
                shutil.rmtree(u / f"Projeto ç 曲 {bpath.stem[:20]}.{ext}")
            shutil.copytree(bp, u / f"Projeto ç 曲 {bpath.stem[:20]}.{ext}")
        else:
            shutil.copyfile(bp, u / f"Projeto ç 曲 {Path(bp).stem[:20]}.{ext}")
        made.append((fmt, "path-unicode", u / f"Projeto ç 曲 {Path(bp).stem[:20]}.{ext}"))
        lp = d
        while len(str(lp)) < 300:
            lp = lp / ("very long folder name " + "x" * 40)
        lp.mkdir(parents=True, exist_ok=True)
        if bpath.is_dir():
            if not (lp / f"base.{ext}").exists():
                shutil.copytree(bp, lp / f"base.{ext}")
        else:
            shutil.copyfile(bp, lp / f"base.{ext}")
        made.append((fmt, "path-long", lp / f"base.{ext}"))
    return made


# (190ww wave 2) every run is capped: 4 GiB address space (coordinator rule 12-08: faulty RAM) (a runaway allocation fails instead of taking the machine) and
# 1.5 GiB per written file (a zip bomb stops there); a capped run shows as crash / refused with the RSS or disk number
LIMITS = ["prlimit", f"--as={4 << 30}", f"--fsize={3 << 29}"]
BLOWUP_RSS_MB = 2048
BLOWUP_DISK_MB = 512


def dir_bytes(d: Path) -> int:
    n = 0
    for root, _, files in os.walk(d):
        for f in files:
            try:
                n += os.lstat(os.path.join(root, f)).st_size
            except OSError:
                pass
    return n


def run_app(app: str, path: Path, scratch: Path, timeout: float) -> dict:
    """File › Open the app's way: LYNX --opentime <file> <report> 1 on the lane's Xvfb (:201, nothing on the owner's
    screen); a .zip is extracted into <profile>/Documents/LYNX/Projects/Unpacked first. A refusal shows a message box,
    so a run that never writes its report is 'blocked' (a box or a hang: the screenshot tells)."""
    prof = scratch / "aprof"
    unpacked = prof / "Documents/LYNX/Projects/Unpacked"
    if unpacked.exists():
        shutil.rmtree(unpacked)
    rep = scratch / "app-report.txt"
    if rep.exists():
        rep.unlink()
    env = dict(os.environ, HOME=str(scratch / "home"), XDG_CONFIG_HOME=str(scratch / "cfg"), LYNX_PROFILE_DIR=str(prof),
               LYNX_TEST_MODE="1", DISPLAY=os.environ.get("WEIRD_DISPLAY", ":201"),
               LD_LIBRARY_PATH="/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu")
    env.pop("WAYLAND_DISPLAY", None)
    for k in ("home", "cfg"):
        (scratch / k).mkdir(parents=True, exist_ok=True)
    tf = scratch / "time.txt"
    t0 = time.time()
    proc = subprocess.Popen(LIMITS + ["/usr/bin/time", "-f", "rss_kb=%M", "-o", str(tf), "timeout", "-k", "5", str(int(timeout)), "nice", "-n", "10",
                             app, "--opentime", str(path), str(rep), "1"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
    shot = None
    try:
        _, err = proc.communicate(timeout=max(5, timeout - 8))
    except subprocess.TimeoutExpired:
        shot = scratch / f"shot-{path.stem}.png"
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-video_size", "1920x1080", "-i", env["DISPLAY"], "-frames:v", "1", str(shot)],
                       capture_output=True)
        _, err = proc.communicate()
    wall = time.time() - t0
    rc = proc.returncode
    rss = 0
    try:
        t = tf.read_text()
        m = re.search(r"rss_kb=(\d+)", t); rss = int(m.group(1)) // 1024 if m else 0
        m2 = re.search(r"Command terminated by signal (\d+)", t)
        if m2:
            rc = 128 + int(m2.group(1))
    except OSError:
        pass
    disk = dir_bytes(unpacked) if unpacked.exists() else 0
    res = ""
    if rep.exists():
        res = next((l[7:] for l in rep.read_text(errors="replace").splitlines() if l.startswith("result=")), "")
    if res.startswith("OK"):
        cls = "opened"
    elif rc in (124, 137) and wall >= timeout - 1:
        cls = "blocked"
    elif rc >= 128:
        cls = "crash"
    else:
        cls = "refused"
    if unpacked.exists():
        shutil.rmtree(unpacked)
    return {"class": cls, "rc": rc, "wall_s": round(wall, 2), "rss_mb": rss, "disk_mb": round(disk / 1048576, 1), "message": res[:400],
            "next_step": None, "counts": {}, "route": "app --opentime", "shot": str(shot) if shot else "",
            "stderr_tail": "\n".join(l for l in (err or "").splitlines() if "jack" not in l.lower() and "Jack" not in l)[-600:] if cls != "opened" else ""}


def run_one(app: str, path: Path, scratch: Path, timeout: float) -> dict:
    # MIDI: --projectjson sends every non-.lynx file through the .flp import pipeline, which refuses .mid ("missing FLhd
    # header"; the route's gap, 190ww); File › Open reads .mid with MidiFileIo, as --convert190rm <in> <out.lynx> does
    midi = path.suffix.lower() in (".mid", ".midi")
    out = scratch / ("o.lynx" if midi else "o.json")
    for f in (out, Path(str(out) + ".txt")):
        if f.exists():
            f.unlink()
    env = dict(os.environ, HOME=str(scratch / "home"), XDG_CONFIG_HOME=str(scratch / "cfg"), LYNX_PROFILE_DIR=str(scratch / "prof"),
               LYNX_TEST_MODE="1", LYNX_FL_INSTALL=os.environ.get("LYNX_FL_INSTALL", "/mnt/c/Program Files/Image-Line/FL Studio 2026"))
    env.pop("DISPLAY", None); env.pop("WAYLAND_DISPLAY", None)
    ldp = "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu"
    env["LD_LIBRARY_PATH"] = ldp
    for k in ("home", "cfg", "prof"):
        (scratch / k).mkdir(parents=True, exist_ok=True)
    t0 = time.time()
    tf = scratch / "time.txt"
    p = subprocess.run(LIMITS + ["/usr/bin/time", "-f", "rss_kb=%M", "-o", str(tf), "timeout", "-k", "5", str(int(timeout)), "nice", "-n", "10",
                        app, "--convert190rm" if midi else "--projectjson", str(path), str(out)], env=env, capture_output=True, text=True, errors="replace")
    wall = time.time() - t0
    rc = p.returncode
    rss = 0
    try:
        m = re.search(r"rss_kb=(\d+)", tf.read_text())
        rss = int(m.group(1)) // 1024 if m else 0
        m2 = re.search(r"Command terminated by signal (\d+)", tf.read_text())
        if m2:
            rc = 128 + int(m2.group(1))
    except OSError:
        pass
    rep = Path(str(out) + ".txt")
    res, classes = "", ""
    if rep.exists():
        for line in rep.read_text(errors="replace").splitlines():
            if line.startswith("result="):
                res = line[7:]
            elif line.startswith("classes="):
                classes = line[8:]
    if rc in (124, 137) and wall >= timeout - 1:
        cls = "hang"
    elif rc >= 128 or (not rep.exists()):
        cls = "crash"
    elif res.startswith("OK"):
        cls = "opened"
    else:
        cls = "refused"
    msg = res[5:] if res.startswith("FAIL ") else res[6:] if res.startswith("ERROR ") else res
    counts = {}
    for kv in classes.split():
        if "=" in kv:
            k, v = kv.split("=", 1)
            if k in ("channels", "patterns", "playlist", "mixer", "automations", "audioClips"):
                counts[k] = int(v) if v.isdigit() else v
    return {"class": cls, "rc": rc, "wall_s": round(wall, 2), "rss_mb": rss, "message": msg[:400],
            "next_step": bool(NEXT_STEP.search(msg)) if cls == "refused" else None, "counts": counts,
            "stderr_tail": (p.stderr or "")[-600:] if cls in ("crash", "hang") else ""}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("cmd", nargs="?", choices=["gen", "run", "saveback"])
    ap.add_argument("--out", default="/mnt/e/lynx-work/audit035/evidence/G/_weird")
    ap.add_argument("--files-dir", default="/home/kauan/lynx-scratch190ww/G/weird", help="where the generated files go")
    ap.add_argument("--app", default=os.environ.get("APP", APP_DEFAULT))
    ap.add_argument("--timeout", type=float, default=60)
    ap.add_argument("--formats", default="flp,als,dawproject,flm,mid,mmp,mmpz,lynx,mod,xm,it,s3m,blx,band,zipapp")
    ap.add_argument("--base", action="append", default=[], help="fmt=path")
    ap.add_argument("--list", default="/mnt/e/lynx-work/190ww/formats/corpus/list.txt", help="corpus list (to pick a MIDI base)")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd:
        ap.print_help(); return 2
    if a.cmd == "saveback":
        return saveback(a)
    bases = dict(BASES)
    if not bases["mid"]:
        bases["mid"] = pick_mid(a.list)
    for kv in a.base:
        k, v = kv.split("=", 1); bases[k] = v
    fdir = Path(a.files_dir)
    made = generate(fdir, a.formats.split(","), bases)
    out = Path(a.out); out.mkdir(parents=True, exist_ok=True)
    json.dump({k: v for k, v in bases.items()}, open(out / "bases.json", "w"), indent=1)
    if a.cmd == "gen":
        print(f"{len(made)} files under {fdir}"); return 0
    log = out / "weird.jsonl"
    done = set()
    if log.exists():
        for line in log.read_text().splitlines():
            try:
                r = json.loads(line); done.add((r["fmt"], r["case"]))
            except Exception:
                pass
    scratch = Path("/home/kauan/lynx-scratch190ww/G/weird-run"); scratch.mkdir(parents=True, exist_ok=True)
    build = (Path(a.app + ".commit").read_text().strip()[:10] if Path(a.app + ".commit").exists() else "?")
    qw = "/mnt/e/lynx-work/coord-scripts/quietwait.sh"
    for fmt, case, p in made:
        if (fmt, case) in done:
            continue
        if os.path.exists(qw) and not os.environ.get("AUDIT_NO_QUIETWAIT"):
            subprocess.run([qw])
        r = run_app(a.app, p, scratch, a.timeout) if fmt in APP_ROUTE else run_one(a.app, p, scratch, a.timeout)
        if r["class"] not in ("crash", "hang") and (r["rss_mb"] >= BLOWUP_RSS_MB or r.get("disk_mb", 0) >= BLOWUP_DISK_MB):
            r["blowup"] = f"RSS {r['rss_mb']} MB, disk {r.get('disk_mb', 0)} MB"
        r.update(fmt=fmt, case=case, file=str(p), build=build, date=time.strftime("%Y-%m-%d"))
        # zip slip: nothing may appear outside the scratch / files folder
        if case == "zipslip":
            hits = [str(q / n) for q in (fdir.parent, scratch.parent, scratch, scratch / "aprof", scratch / "aprof/Documents", scratch / "aprof/Documents/LYNX",
                                         Path("/home/kauan"), Path("/home/kauan/lynx-scratch190ww"))
                    for n in ("lynx-weird-zipslip.txt", "lynx-weird-zipslip-app.txt") if (q / n).exists()]
            r["zipslip_written"] = hits
        if r["class"] in ("crash", "hang") or r.get("blowup"):
            rp = out / "repro"; rp.mkdir(exist_ok=True)
            if p.is_dir():
                if not (rp / f"{fmt}-{case}{p.suffix}").exists():
                    shutil.copytree(p, rp / f"{fmt}-{case}{p.suffix}")
            else:
                shutil.copyfile(p, rp / f"{fmt}-{case}{p.suffix}")
        with open(log, "a") as f:
            f.write(json.dumps(r, ensure_ascii=False) + "\n")
        print(f"{fmt:10s} {case:28s} {r['class']:8s} rc={r['rc']:<4} {r['wall_s']:6.1f}s {r['rss_mb']:5d}MB"
              f"{' disk ' + str(r['disk_mb']) + 'MB' if r.get('disk_mb') else ''}{' BLOWUP' if r.get('blowup') else ''}  {r['message'][:90]}", flush=True)
    rows = [json.loads(l) for l in log.read_text().splitlines()]
    with open(out / "cases.tsv", "w") as f:
        f.write("fmt\tcase\tclass\trc\twall_s\trss_mb\tnext_step\tmessage\n")
        for r in rows:
            f.write(f"{r['fmt']}\t{r['case']}\t{r['class']}\t{r['rc']}\t{r['wall_s']}\t{r['rss_mb']}\t{r['next_step']}\t{r['message']}\n")
    summ = {}
    for r in rows:
        s = summ.setdefault(r["fmt"], {"cases": 0, "crash": 0, "hang": 0, "refused": 0, "opened": 0, "blocked": 0, "blowup": 0,
                                       "refused_next_step": 0, "max_rss_mb": 0, "max_disk_mb": 0})
        s["cases"] += 1; s[r["class"]] += 1; s["max_rss_mb"] = max(s["max_rss_mb"], r["rss_mb"])
        s["max_disk_mb"] = max(s["max_disk_mb"], r.get("disk_mb", 0)); s["blowup"] += 1 if r.get("blowup") else 0
        if r["class"] == "refused" and r["next_step"]:
            s["refused_next_step"] += 1
    json.dump({"tool": "audit-weirdfiles.py", "app": a.app, "build": build, "date": time.strftime("%Y-%m-%d"), "summary": summ},
              open(out / "summary.json", "w"), indent=1)
    for fmt, s in summ.items():
        ok = s["cases"] - s["crash"] - s["hang"]
        line = (f"G/{fmt}\tweird files: {ok}/{s['cases']} without crash / hang ({s['crash']} crash, {s['hang']} hang), refused "
                f"{s['refused']} ({s['refused_next_step']} with a next step), opened {s['opened']}"
                f"{', blocked by a box ' + str(s['blocked']) if s['blocked'] else ''}{', RAM/disk blow-ups ' + str(s['blowup']) if s['blowup'] else ''}, "
                f"max RSS {s['max_rss_mb']} MB{', max disk ' + str(s['max_disk_mb']) + ' MB' if s['max_disk_mb'] else ''} — "
                f"`audit-weirdfiles.py run --formats {fmt}` — {build} — {time.strftime('%Y-%m-%d')}")
        print(line if a.card_lines else line.split("\t", 1)[1])
    return 0


def saveback(a):
    """the opened weird cases saved as .lynx (File › Save's write + read-back check)."""
    out = Path(a.out)
    rows = [json.loads(l) for l in (out / "weird.jsonl").read_text().splitlines() if l.strip()]
    log = out / "saveback.jsonl"
    done = {(json.loads(l)["fmt"], json.loads(l)["case"]) for l in log.read_text().splitlines()} if log.exists() else set()
    scratch = Path("/home/kauan/lynx-scratch190ww/G/weird-run"); scratch.mkdir(parents=True, exist_ok=True)
    ldp = "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu"
    env = dict(os.environ, HOME=str(scratch / "home"), XDG_CONFIG_HOME=str(scratch / "cfg"), LYNX_PROFILE_DIR=str(scratch / "prof"),
               LYNX_TEST_MODE="1", LD_LIBRARY_PATH=ldp)
    env.pop("DISPLAY", None)
    for r in rows:
        if r["class"] != "opened" or (r["fmt"], r["case"]) in done:
            continue
        o = scratch / "sb.lynx"
        for f in (o, Path(str(o) + ".txt")):
            if f.exists():
                f.unlink()
        p = subprocess.run(["timeout", "-k", "5", "120", "nice", "-n", "10", a.app, "--convert190rm", r["file"], str(o)], env=env,
                           capture_output=True, text=True, errors="replace")
        rep = Path(str(o) + ".txt").read_text(errors="replace") if Path(str(o) + ".txt").exists() else ""
        res = next((l[7:] for l in rep.splitlines() if l.startswith("result=")), "NO_REPORT")
        rec = {"fmt": r["fmt"], "case": r["case"], "rc": p.returncode, "saved": res.startswith("OK"), "result": res[:300]}
        with open(log, "a") as f:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")
        print(f"{r['fmt']:10s} {r['case']:28s} rc={p.returncode:<4} {res[:100]}", flush=True)
    rows2 = [json.loads(l) for l in log.read_text().splitlines()] if log.exists() else []
    per = {}
    for r in rows2:
        s_ = per.setdefault(r["fmt"], [0, 0]); s_[0] += 1; s_[1] += 1 if r["saved"] else 0
    for fmt, (n, ok) in per.items():
        print(f"G/{fmt}\tweird files opened then saved: {ok}/{n} save + read back OK — `audit-weirdfiles.py saveback` — {time.strftime('%Y-%m-%d')}")
    return 0


def selftest():
    import tempfile
    fails = 0
    def check(c, what):
        nonlocal fails
        if not c:
            fails += 1; print("  FAIL", what)
    with tempfile.TemporaryDirectory() as td:
        t = Path(td)
        # a tiny flp: FLhd(6) + FLdt + events (199 version text, 0xC3 comment)
        ev = bytes([0xC7]) + varint(5) + b"21.0\0" + bytes([0x40]) + b"\x00\x00" + bytes([0xC3]) + varint(4) + "a".encode("utf-16-le") + b"\0\0"
        flp = b"FLhd" + struct.pack("<IHHH", 6, 0, 1, 96) + b"FLdt" + struct.pack("<I", len(ev)) + ev
        (t / "a.flp").write_bytes(flp)
        e = flp_events(flp)
        check([x[1] for x in e] == [0xC7, 0x40, 0xC3], "event reader")
        s = flp_replace_text(flp, 0xC3, struct.pack("<H", 0xD83D) + b"\0\0")
        check(struct.unpack_from("<I", s, 18)[0] == len(s) - 22, "FLdt size fixed")
        check(b"\x3d\xd8" in s, "lone surrogate written")
        # tiny mid, mmp, lynx, zip
        trk = b"\x00\x90\x3C\x64\x60\x80\x3C\x00\x00\xFF\x2F\x00"
        (t / "a.mid").write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 96) + b"MTrk" + struct.pack(">I", len(trk)) + trk)
        (t / "a.mmp").write_bytes(b'<?xml version="1.0"?><lmms-project version="1.0" creatorversion="1.2.2"><head bpm="120"/></lmms-project>')
        (t / "a.lynx").write_bytes(json.dumps({"format": "lynx-project", "version": 3, "bpm": 120, "channels": [{"name": "a"}]}).encode())
        zb = io.BytesIO()
        with zipfile.ZipFile(zb, "w") as z:
            z.writestr("project.xml", '<Project version="1.0"><Transport><Tempo value="120"/></Transport></Project>')
        (t / "a.dawproject").write_bytes(zb.getvalue())
        bases = {"flp": str(t / "a.flp"), "mid": str(t / "a.mid"), "mmp": str(t / "a.mmp"), "lynx": str(t / "a.lynx"), "dawproject": str(t / "a.dawproject")}
        made = generate(t / "w", list(bases), bases)
        names = {(f, c) for f, c, _ in made}
        for want in [("flp", "surrogate-comment"), ("flp", "future-version"), ("flp", "bigsize-FLdt"), ("mid", "bigsize-MTrk"),
                     ("mmp", "entity-expansion"), ("lynx", "deep"), ("dawproject", "zipslip"), ("flp", "path-unicode"), ("lynx", "path-long")]:
            check(want in names, f"case {want}")
        check(all(p.exists() for _, _, p in made), "all files written")
        check(len(str([p for f, c, p in made if c == "path-long"][0])) > 300, "long path > 300")
        # classifier with a stub app
        stub = t / "LYNX"
        stub.write_text("#!/usr/bin/env bash\ncase \"$(head -c 4 \"$2\")\" in FLhd) printf 'classes=channels=1\\nresult=OK\\n' > \"$3.txt\";;\n"
                        "MThd) kill -SEGV $$;;\n'') printf 'result=FAIL The file is empty. Try saving it again.\\n' > \"$3.txt\"; exit 1;;\n*) sleep 30;; esac\n")
        stub.chmod(0o755)
        sc = t / "scr"
        r = run_one(str(stub), t / "a.flp", sc, 5); check(r["class"] == "opened" and r["counts"].get("channels") == 1, f"opened {r}")
        r = run_one(str(stub), t / "a.mid", sc, 5); check(r["class"] == "crash", f"crash {r['class']} rc {r['rc']}")
        (t / "z.flp").write_bytes(b"")
        r = run_one(str(stub), t / "z.flp", sc, 5); check(r["class"] == "refused" and r["next_step"], f"refused {r}")
        r = run_one(str(stub), t / "a.mmp", sc, 2); check(r["class"] == "hang", f"hang {r['class']}")
    print(f"selftest audit-weirdfiles: {'PASS' if not fails else 'FAIL'} ({fails} failures)")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
