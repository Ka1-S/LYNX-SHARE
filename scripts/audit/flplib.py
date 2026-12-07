#!/usr/bin/env python3
"""flplib.py: read and write FL Studio .flp / .fst event streams (round 190wi, audit 0.1.35 lane A1).

A clean-room reader / writer of the container that src/flp/Flp.cpp parses (no FL code or data is copied):

* ``FLhd`` chunk (u32 size, u16 format, u16 channel count, u16 PPQ), then ``FLdt`` (u32 size) and the events;
* an event = 1-byte ID (0xAC escapes a 32-bit ID), payload by size class of the ID's top two bits:
  0 → u8, 1 → u16, 2 → u32, 3 → varint length + data;
* projects saved by a trial FL 21+ XOR their u8/u16/u32 values once event 0x1C = 0 has been read (Flp.cpp
  ``EventReader::next``): ``read_events`` undoes it, ``write_events`` writes plain values (FL reads both).

The audit uses it to make one ``.flp`` per FL factory preset from a template project: the template's channel
generator (or mixer-slot effect) plugin-state event 0xD5 is replaced by the preset's own 0xD5 record, so FL's own
``/R`` render (scripts/flref-fl.sh) plays the preset with no GUI input (A.md / B.md §6 "the template trick").

    python3 flplib.py dump <file.flp|.fst> [--limit N]       one line per event
    python3 flplib.py plugins <file.flp|.fst>                the plugin records (channel / slot, name, state size)
    python3 flplib.py --selftest
"""
from __future__ import annotations

import argparse
import os
import struct
import sys
from dataclasses import dataclass, field

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

EV_CHANNEL_ENABLED = 0x00
EV_CHANNEL_TYPE = 0x15
EV_NEW_CHANNEL = 0x40
EV_MIXER_SLOT_INDEX = 0x62
EV_VERSION = 0xC7
EV_PLUGIN_INTERNAL_NAME = 0xC9
EV_CHANNEL_NAME = 0xCB
EV_PLUGIN_NEW = 0xD4
EV_PLUGIN_STATE = 0xD5
EV_MIXER_INSERT_PARAMS = 0xEC
EV_REGISTERED = 0x1C


@dataclass
class Event:
    id: int
    value: int = 0          # u8 / u16 / u32 payload (size classes 0-2)
    data: bytes = b""       # variable payload (size class 3)
    offset: int = 0         # file offset of the event (read only)

    @property
    def size_class(self) -> int:
        return ((self.id >> 24) if self.id > 0xFF else self.id) >> 6

    @property
    def is_data(self) -> bool:
        return self.size_class == 3

    def text(self) -> str:
        """The payload as text: UTF-16LE when it looks like it (FL 12+), else Latin-1; up to the first NUL."""
        d = self.data
        if len(d) >= 2 and len(d) % 2 == 0 and d[1:2] == b"\x00":
            s = d.decode("utf-16-le", "replace")
        else:
            s = d.decode("latin-1")
        return s.split("\x00", 1)[0]


@dataclass
class FlpFile:
    format: int = 0
    channels: int = 0
    ppq: int = 96
    header_extra: bytes = b""
    events: list = field(default_factory=list)


def _version_number(text: str) -> int:
    parts = [int(p) if p.isdigit() else 0 for p in (text.split(".") + ["0", "0", "0"])[:3]]
    return parts[0] * 1_000_000 + parts[1] * 1_000 + parts[2]


def read_events(buf: bytes) -> FlpFile:
    if len(buf) < 22 or buf[:4] != b"FLhd":
        raise ValueError("not a .flp/.fst file (missing FLhd header)")
    hsize = struct.unpack_from("<I", buf, 4)[0]
    if hsize < 6 or 8 + hsize + 8 > len(buf):
        raise ValueError("invalid FLhd header")
    fmt, nch, ppq = struct.unpack_from("<HHH", buf, 8)
    f = FlpFile(fmt, nch, ppq, bytes(buf[14:8 + hsize]))
    pos = 8 + hsize
    if buf[pos:pos + 4] != b"FLdt":
        raise ValueError("missing FLdt chunk")
    pos += 8  # (the declared FLdt size is not reliable: read to the end, as FL and Flp.cpp do)
    scrambled, version = False, 0
    n = len(buf)

    def unscramble(start, size, raw):
        if not scrambled:
            return raw
        key = (0x79 - start) & 0xFF
        for j in range(size):
            raw ^= key << (8 * j)
            key = (key + 3) & 0xFF
        return raw

    while pos < n:
        start = pos
        eid = buf[pos]
        pos += 1
        if eid == 0xAC:
            eid = struct.unpack_from("<I", buf, pos)[0]
            pos += 4
        sc = ((eid >> 24) if eid > 0xFF else eid) >> 6
        ev = Event(eid, offset=start)
        if sc == 0:
            ev.value = unscramble(pos, 1, buf[pos]); pos += 1
        elif sc == 1:
            ev.value = unscramble(pos, 2, struct.unpack_from("<H", buf, pos)[0]); pos += 2
        elif sc == 2:
            ev.value = unscramble(pos, 4, struct.unpack_from("<I", buf, pos)[0]); pos += 4
        else:
            size, shift = 0, 0
            while True:
                if pos >= n:
                    raise ValueError(f"truncated varint at {pos}")
                b = buf[pos]; pos += 1
                size |= (b & 0x7F) << shift
                shift += 7
                if not b & 0x80:
                    break
                if shift > 28:
                    raise ValueError(f"invalid varint at {pos}")
            if pos + size > n:
                raise ValueError(f"truncated data event 0x{eid:X} at {start}")
            ev.data = bytes(buf[pos:pos + size]); pos += size
        if eid == EV_VERSION:
            version = _version_number(ev.text())
        elif eid == EV_REGISTERED and ev.value == 0 and version >= _version_number("20.99.1"):
            scrambled = True
        f.events.append(ev)
    return f


def read_file(path) -> FlpFile:
    with open(path, "rb") as fh:
        return read_events(fh.read())


def _varint(n: int) -> bytes:
    out = bytearray()
    while True:
        b = n & 0x7F
        n >>= 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def write_events(f: FlpFile) -> bytes:
    body = bytearray()
    for ev in f.events:
        if ev.id > 0xFF:
            body += b"\xAC" + struct.pack("<I", ev.id)
        else:
            body.append(ev.id)
        sc = ev.size_class
        if sc == 0:
            body.append(ev.value & 0xFF)
        elif sc == 1:
            body += struct.pack("<H", ev.value & 0xFFFF)
        elif sc == 2:
            body += struct.pack("<I", ev.value & 0xFFFFFFFF)
        else:
            body += _varint(len(ev.data)) + ev.data
    hdr = struct.pack("<HHH", f.format, f.channels, f.ppq) + f.header_extra
    return b"FLhd" + struct.pack("<I", len(hdr)) + hdr + b"FLdt" + struct.pack("<I", len(body)) + bytes(body)


def write_file(path, f: FlpFile) -> None:
    with open(path, "wb") as fh:
        fh.write(write_events(f))


def unscrambled_copy(f: FlpFile) -> FlpFile:
    """The same events with event 0x1C set to 1 so a writer's plain values are read back as written."""
    g = FlpFile(f.format, f.channels, f.ppq, f.header_extra, [Event(e.id, e.value, e.data) for e in f.events])
    for e in g.events:
        if e.id == EV_REGISTERED:
            e.value = 1
    return g


# ------------------------------------------------------------------------------------------------- plugin records
@dataclass
class PluginRecord:
    where: str          # "channel" | "slot" | "preset"
    index: int          # channel index, or mixer insert for slots (-1 when unknown)
    slot: int           # slot index for "slot" (from the closing 0x62), else -1
    name: str           # internal plugin name (0xC9), "" for the sampler
    state_event: int    # index into events of the 0xD5 record (-1 when none)
    state_size: int


def plugin_records(f: FlpFile) -> list[PluginRecord]:
    """The channel generators and mixer-slot effects of a project (or the one plugin of an .fst preset).

    Channels: 0x40 opens a channel; its 0xC9 name, 0xD4 record and 0xD5 state follow. Slots: after the first 0xEC (mixer
    insert params) the plugin events 0xC9 / 0xD4 / 0xD5 describe an effect slot; 0xD4's first two i32 are the mixer
    insert and the slot (FL 3.3's render tests have no 0x62 slot-index event)."""
    out: list[PluginRecord] = []
    channel, insert = -1, -1
    in_mixer = False
    pending_name, d4 = "", None
    for i, e in enumerate(f.events):
        if e.id == EV_NEW_CHANNEL:
            channel = e.value
            pending_name, d4 = "", None
            in_mixer = False
        elif e.id == EV_MIXER_INSERT_PARAMS:
            in_mixer = True
            insert += 1
            pending_name, d4 = "", None
        elif e.id == EV_PLUGIN_INTERNAL_NAME:
            pending_name = e.text()
        elif e.id == EV_PLUGIN_NEW and len(e.data) >= 8:
            d4 = struct.unpack_from("<ii", e.data, 0)  # i32 mixer insert (or channel), i32 slot
        elif e.id == EV_PLUGIN_STATE:
            if in_mixer:
                ins, slot = d4 if d4 else (insert, -1)
                out.append(PluginRecord("slot", ins, slot, pending_name, i, len(e.data)))
            else:
                out.append(PluginRecord("channel" if channel >= 0 else "preset", channel, -1, pending_name, i, len(e.data)))
            pending_name, d4 = "", None
    return out


def preset_state(preset: FlpFile) -> tuple[str, bytes]:
    """(plugin name, state bytes) of an .fst preset: the last 0xD5 record (a channel preset's generator)."""
    recs = [r for r in plugin_records(preset) if r.state_event >= 0]
    if not recs:
        raise ValueError("no plugin state (0xD5) in the preset")
    r = recs[-1]
    return r.name, preset.events[r.state_event].data


def replace_state(template: FlpFile, preset: FlpFile, where: str = "channel", name: str | None = None,
                  occurrence: int = 0) -> FlpFile:
    """A copy of ``template`` with the state of its ``occurrence``-th plugin record of kind ``where`` whose name matches
    ``name`` (case-insensitive; any when None) replaced by the preset's state. Raises when nothing matches."""
    pname, state = preset_state(preset)
    want = (name or "").lower()
    cands = [r for r in plugin_records(template) if r.where == where and r.state_event >= 0
             and (not want or r.name.lower() == want)]
    if len(cands) <= occurrence:
        raise ValueError(f"template has no {where} plugin record named {name!r} (preset plugin {pname!r})")
    out = unscrambled_copy(template)
    out.events[cands[occurrence].state_event].data = bytes(state)
    return out



# ------------------------------------------------------------------------------------------------- preset banks (A / B)
# Shared by audit-presetbank.py (instruments: the channel generator's state) and audit-fxbank.py (effects: a mixer
# slot's state). Steps: plan (stratified sample) → make-fl (one .flp per preset from a template, queued for
# scripts/flref-fl.sh: FL is never started here) → render-lynx (renderwav on the same .flp, or genrender / fxrender
# with the preset) → score (flref_compare + fxparity's 0-10 scale, A.md §4.1 table over the bank).
FL_ROOT_DEFAULT = "/mnt/c/Program Files/Image-Line/FL Studio 2026"


def preset_dirs(fl_root: str, plugin: str, kind: str) -> list:
    """The FL factory preset folders of a plugin: Plugin presets/<Generators|Effects>/<plugin>, and for generators also
    Channel presets/<plugin> (3x Osc keeps its 171 presets there)."""
    base = os.path.join(fl_root, "Data", "Patches")
    sub = "Generators" if kind == "gen" else "Effects"
    cands = [os.path.join(base, "Plugin presets", sub, plugin)]
    if kind == "gen":
        cands.append(os.path.join(base, "Channel presets", plugin))
    return [d for d in cands if os.path.isdir(d)]


def list_presets(dirs: list) -> list:
    out = []
    for d in dirs:
        for root, _subs, files in os.walk(d):
            for fn in files:
                if fn.lower().endswith(".fst"):
                    p = os.path.join(root, fn)
                    out.append({"path": p, "folder": os.path.relpath(root, os.path.dirname(d)), "name": fn[:-4]})
    out.sort(key=lambda r: (r["folder"].lower(), r["name"].lower()))
    return out


def stratified_sample(presets: list, n: int, seed: int = 35) -> list:
    """``n`` presets spread over the sub-folders in proportion to their size (at least one per folder while n allows),
    deterministic for a seed; "Default" presets are always taken."""
    import random
    if n <= 0 or n >= len(presets):
        return list(presets)
    rng = random.Random(seed)
    by = {}
    for p in presets:
        by.setdefault(p["folder"], []).append(p)
    chosen = [p for p in presets if p["name"].lower() == "default"][:n]
    left = n - len(chosen)
    folders = sorted(by)
    total = sum(len(v) for v in by.values())
    quota = {f: max(1, round(left * len(by[f]) / total)) for f in folders}
    while sum(quota.values()) > left:  # trim the biggest quotas first
        f = max(quota, key=lambda k: (quota[k], k))
        if quota[f] <= 0:
            break
        quota[f] -= 1
    for f in folders:
        pool = [p for p in by[f] if p not in chosen]
        rng.shuffle(pool)
        chosen += pool[:quota[f]]
    pool = [p for p in presets if p not in chosen]
    rng.shuffle(pool)
    chosen += pool[:max(0, n - len(chosen))]
    chosen.sort(key=lambda r: (r["folder"].lower(), r["name"].lower()))
    return chosen[:n]


def safe_key(p: dict) -> str:
    import re
    return re.sub(r"[^A-Za-z0-9._-]+", "_", (p["folder"] + "__" + p["name"]))[:120]


def flref_wav_path(flp_path: str, cache: str, fl_root: str = FL_ROOT_DEFAULT) -> str:
    """Where scripts/flref-fl.sh puts FL's render of ``flp_path`` (its <group> rule: the path relative to FL's Data
    folder, or the whole path when outside it, with ' ' → '_' and '/' → '-')."""
    prefix = fl_root.rstrip("/") + "/Data/"
    rel = flp_path[len(prefix):] if flp_path.startswith(prefix) else flp_path
    group = os.path.dirname(rel).replace(" ", "_").replace("/", "-")
    return os.path.join(cache, "fl", group, os.path.splitext(os.path.basename(flp_path))[0] + ".wav")


def default_template(fl_root: str, plugin: str) -> str | None:
    """FL's own render test of the plugin (Data/System/Render tests/<name>.flp), the template the bank reuses."""
    d = os.path.join(fl_root, "Data", "System", "Render tests")
    aliases = {"3x osc": "3OSC", "fruity waveshaper": "Fruity Waveshaper", "drumsynth live": "Drumsynth Live",
               "fruity drumsynth live": "Drumsynth Live", "patcher": "Patcher (generator)"}
    for name in (aliases.get(plugin.lower()), plugin):
        if name and os.path.exists(os.path.join(d, name + ".flp")):
            return os.path.join(d, name + ".flp")
    if os.path.isdir(d):
        for fn in os.listdir(d):
            if fn.lower() == plugin.lower() + ".flp":
                return os.path.join(d, fn)
    return None


def bank_score(rows: list, phase_blind: bool = False, total: int | None = None) -> dict:
    """A.md §4.1's dimension-2 table over a bank: rows carry ``score`` (0-10 or None), ``block`` (sub-folder),
    ``loads`` and, for 10, ``esr_db``. Returns mean, per-block means, coverage and the dimension score with reasons."""
    total = len(rows) if total is None else total
    loaded = [r for r in rows if r.get("loads")]
    scored = [r for r in rows if isinstance(r.get("score"), (int, float))]
    cov = 100.0 * len(loaded) / total if total else 0.0
    out = {"presets": total, "loaded": len(loaded), "scored": len(scored), "coverage_pct": round(cov, 1)}
    if not scored:
        out.update(dim2="unmeasured", reason="no scored pair (FL renders pending or LYNX renders missing)")
        return out
    mean = sum(r["score"] for r in scored) / len(scored)
    blocks = {}
    for r in scored:
        blocks.setdefault(r.get("block", ""), []).append(r["score"])
    bmeans = {b: round(sum(v) / len(v), 2) for b, v in blocks.items()}
    worst_block = min(bmeans.values())
    out.update(mean=round(mean, 2), blocks=bmeans, worst_block=worst_block)
    silent = any(r.get("silent") == "lynx" for r in scored) or len(loaded) < total
    if phase_blind:
        ok = [r for r in scored if abs(r.get("rms_db", 9)) <= 0.5 and r.get("spec_db", 9) <= 0.6 and r.get("env_corr", 0) >= 0.98]
        out["phase_blind_ok_pct"] = round(100.0 * len(ok) / len(scored), 1)
        dim = 8 if len(ok) == len(scored) else (6 if len(ok) >= 0.8 * len(scored) else 4)
        out.update(dim2=dim, reason="phase-random engine: phase-blind metrics only (RMS ≤ 0.5 dB, spectrum ≤ 0.6 dB, envelope ≥ 0.98 → 8)")
        return out
    if all(r.get("esr_db", 0) <= -70 for r in scored) and cov >= 100 and len(scored) == total:
        dim, why = 10, "every render ESR ≤ −70 dB, coverage 100 %"
    elif mean >= 9.0 and worst_block >= 8 and cov >= 98:
        dim, why = 9, "mean ≥ 9.0, no block under 8, coverage ≥ 98 %"
    elif mean >= 8.0 and worst_block >= 7:
        dim, why = 8, "mean ≥ 8.0, no block under 7"
    elif mean >= 6.5:
        dim, why = (7 if mean >= 7.25 else 6), "mean ≥ 6.5"
    elif mean >= 4.5:
        dim, why = (5 if mean >= 5.25 else 4), "mean ≥ 4.5"
    else:
        dim, why = (3 if mean >= 3 else 2), "mean < 4.5"
    both_silent = sum(1 for r in rows if str(r.get("why", "")).startswith("both renders silent"))
    need = min(20, total - both_silent)  # a preset silent in FL and LYNX alike has nothing to score
    if len(scored) < need and dim > 3:
        out["cap_note"] = f"cap 3: only {len(scored)} renders scored (< {need}; A.md §4.1 '< 20 renders scored' row, or the whole bank when it is smaller)"
        dim = 3
    if silent and dim > 1:
        out["silent_or_failed"] = True
    out.update(dim2=dim, reason=why)
    return out

def _main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["dump", "plugins"])
    ap.add_argument("file", nargs="?")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--selftest", action="store_true", help="synthetic .flp/.fst pair: read, replace the state, write, read back")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd or not a.file:
        ap.print_help()
        return 2
    f = read_file(a.file)
    if a.cmd == "dump":
        print(f"format={f.format} channels={f.channels} ppq={f.ppq} events={len(f.events)}")
        for i, e in enumerate(f.events[:a.limit or None]):
            pay = (f"len={len(e.data)} {e.text()[:40]!r}" if e.id in (0xC0, 0xC1, 0xC2, 0xC4, 0xC7, 0xC9, 0xCB, 0xCC)
                   else f"len={len(e.data)}") if e.is_data else f"value={e.value}"
            print(f"{i:6d} @{e.offset:<8d} 0x{e.id:02X} {pay}")
    else:
        for r in plugin_records(f):
            print(f"{r.where}\t{r.index}\t{r.slot}\t{r.name}\tstate_event={r.state_event}\tbytes={r.state_size}")
    return 0


def make_fixture(gen_name="3x Osc", state=b"\x01\x02\x03", fx_name="Fruity Limiter", fx_state=b"\x09" * 5) -> FlpFile:
    """A tiny synthetic project: version, one channel with a generator, one mixer insert with one effect slot."""
    ev = [Event(EV_VERSION, data=b"24.1.1.4234\x00"), Event(EV_REGISTERED, 1), Event(0x9C, 120000),
          Event(EV_NEW_CHANNEL, 0), Event(EV_CHANNEL_TYPE, 2),
          Event(EV_PLUGIN_INTERNAL_NAME, data=gen_name.encode("utf-16-le") + b"\x00\x00"),
          Event(EV_PLUGIN_NEW, data=b"\x00" * 52), Event(EV_PLUGIN_STATE, data=state),
          Event(EV_MIXER_INSERT_PARAMS, data=b"\x00" * 12),
          Event(EV_PLUGIN_INTERNAL_NAME, data=fx_name.encode("utf-16-le") + b"\x00\x00"),
          Event(EV_PLUGIN_NEW, data=struct.pack("<ii", 1, 0) + b"\x00" * 44), Event(EV_PLUGIN_STATE, data=fx_state),
          Event(EV_MIXER_SLOT_INDEX, 0), Event(0x8000 | 0x40000000, 7)]
    return FlpFile(0, 1, 96, b"", ev)


def selftest() -> int:
    from auditlib import SelfTest
    with SelfTest("flplib") as t:
        proj = make_fixture()
        raw = write_events(proj)
        back = read_events(raw)
        t.check(write_events(back) == raw, "write → read → write is byte-identical")
        recs = plugin_records(back)
        t.check([(r.where, r.name, r.state_size) for r in recs] == [("channel", "3x Osc", 3), ("slot", "Fruity Limiter", 5)] and (recs[1].index, recs[1].slot) == (1, 0),
                f"plugin records {[(r.where, r.name, r.state_size) for r in recs]}")
        t.check(back.events[-1].id == 0x40008000 and back.events[-1].value == 7, "32-bit extended ID round trip")
        preset = FlpFile(0, 1, 96, b"", [Event(EV_VERSION, data=b"24.1\x00"),
                                         Event(EV_PLUGIN_INTERNAL_NAME, data="3x Osc".encode("utf-16-le")),
                                         Event(EV_PLUGIN_STATE, data=b"PRESETSTATE")])
        out = read_events(write_events(replace_state(back, preset, "channel", "3x osc")))
        r = plugin_records(out)
        t.check(out.events[r[0].state_event].data == b"PRESETSTATE" and out.events[r[1].state_event].data == b"\x09" * 5,
                "channel state replaced, slot state kept")
        fx = FlpFile(0, 0, 96, b"", [Event(EV_PLUGIN_INTERNAL_NAME, data="Fruity Limiter".encode("utf-16-le")),
                                     Event(EV_PLUGIN_STATE, data=b"LIMIT")])
        out2 = replace_state(back, fx, "slot", "Fruity Limiter")
        t.check(out2.events[plugin_records(out2)[1].state_event].data == b"LIMIT", "slot state replaced")
        # scrambled values (trial save): value byte j XOR (0x79 - offset + 3j)
        scr = FlpFile(0, 0, 96, b"", [Event(EV_VERSION, data=b"21.0.0\x00"), Event(EV_REGISTERED, 0), Event(0x9C, 0)])
        b = bytearray(write_events(scr))
        off = len(b) - 4
        val = 140000
        key = (0x79 - off) & 0xFF
        for j in range(4):
            b[off + j] = ((val >> (8 * j)) & 0xFF) ^ key
            key = (key + 3) & 0xFF
        t.check(read_events(bytes(b)).events[-1].value == val, "trial-scrambled u32 is unscrambled")
        try:
            replace_state(back, preset, "channel", "Sytrus")
            t.check(False, "a missing plugin name must raise")
        except ValueError:
            t.check(True, "missing plugin name raises")
    return 0


if __name__ == "__main__":
    sys.exit(_main())
