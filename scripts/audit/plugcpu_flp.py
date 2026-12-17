#!/usr/bin/env python3
"""plugcpu_flp.py: N instances of one plugin channel in an .flp, for audit-plugcpu-vs-fl.sh (round 190wi).

    plugcpu_flp.py make <template.flp> <out.flp> [--instances 8] [--plugin NAME]
    plugcpu_flp.py explain <template.flp> [--plugin NAME]      the channel block that would be copied (event IDs)
    plugcpu_flp.py summary <runs.jsonl> --item ID --instances 8 [--card-lines]   per-instance cycles, LYNX / FL, score
    plugcpu_flp.py --selftest

The template is a project with ONE channel of the plugin playing the measurement notes (the preset-bank / render-test
template of audit-presetbank.py, or FL's render-test project of that plugin). ``make`` copies the plugin's channel
block (event 0x40 = new channel, up to the next channel or the first project-level event) N − 1 times with new
channel indices, and copies every note of that channel in every pattern (0xE0 records, 24 bytes, u16 channel at
offset 6) to the new channels, so all N instances play the same notes. The header's channel count is updated. The
result must still be opened once in FL (W1, under the FL lock) before its numbers count: the block boundary rule is
the reader's (src/flp/Flp.cpp), not FL's own.
"""
from __future__ import annotations

import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flplib  # noqa: E402

NEW_CHANNEL, NEW_PATTERN, PATTERN_NOTES = 0x40, 0x41, 0xE0
# project-level events that end a channel block (patterns, arrangements, playlist, mixer; src/flp/FlpWrite.cpp names)
BLOCK_END = {0x40, 0x41, 0x63, 0x64, 0x67, 0x62, 0x93, 0x9A, 0xE9, 0xEB, 0xEC, 0xEE, 0xEF, 0xF1, 0xF2}


def channel_block(f, plugin=None):
    """(start, end, channel index, plugin name) of the first channel whose generator matches ``plugin`` (any plugin
    channel when None)."""
    want = (plugin or "").lower()
    recs = [r for r in flplib.plugin_records(f) if r.where == "channel" and (not want or r.name.lower() == want)]
    if not recs:
        raise ValueError(f"no channel with plugin {plugin!r} in the template")
    rec = recs[0]
    start = max(i for i in range(rec.state_event + 1) if f.events[i].id == NEW_CHANNEL)
    end = start + 1
    while end < len(f.events) and f.events[end].id not in BLOCK_END:
        end += 1
    return start, end, f.events[start].value, rec.name


def make(template, n, plugin=None):
    f = flplib.unscrambled_copy(template)
    start, end, ch, name = channel_block(f, plugin)
    used = {e.value for e in f.events if e.id == NEW_CHANNEL}
    new_idx = []
    k = max(used) + 1
    while len(new_idx) < n - 1:
        if k not in used:
            new_idx.append(k)
        k += 1
    copies = []
    for idx in new_idx:
        blk = [flplib.Event(e.id, e.value, e.data) for e in f.events[start:end]]
        blk[0].value = idx
        copies += blk
    events = f.events[:end] + copies + f.events[end:]
    for e in events:
        if e.id == PATTERN_NOTES and len(e.data) % 24 == 0:
            recs = [e.data[i:i + 24] for i in range(0, len(e.data), 24)]
            out = bytearray()
            for r in recs:
                out += r
            for idx in new_idx:
                for r in recs:
                    if struct.unpack_from("<H", r, 6)[0] == ch:
                        out += r[:6] + struct.pack("<H", idx) + r[8:]
            # FL keeps the notes sorted by position
            rr = [bytes(out[i:i + 24]) for i in range(0, len(out), 24)]
            rr.sort(key=lambda r: struct.unpack_from("<I", r, 0)[0])
            e.data = b"".join(rr)
    f.events = events
    f.channels = len(used) + len(new_idx)
    return f, name, ch, new_idx


SLOT_INDEX = 0x62


def make_effect(template, n, plugin=None):
    """Round 190zv: N instances of one mixer-slot effect in the same insert. The slot's events (0xC9 name … 0xD5 state,
    and its closing 0x62 slot index when the file has one) are copied N − 1 times right after it, each copy with the next
    slot number in its 0xD4 record (and 0x62); the insert's audio passes through all N in series. The template's slots
    after the effect must be empty (FL's render tests use slot 0 only)."""
    f = flplib.unscrambled_copy(template)
    want = (plugin or "").lower()
    recs = [r for r in flplib.plugin_records(f) if r.where == "slot" and (not want or r.name.lower() == want)]
    if not recs:
        raise ValueError(f"no mixer slot with plugin {plugin!r} in the template")
    rec = recs[0]
    start = max(i for i in range(rec.state_event + 1) if f.events[i].id == flplib.EV_PLUGIN_INTERNAL_NAME)
    end = rec.state_event + 1
    if end < len(f.events) and f.events[end].id == SLOT_INDEX:
        end += 1
    if rec.slot + n > 10:
        raise ValueError(f"{n} instances from slot {rec.slot} do not fit in an insert's 10 slots")
    used = {r.slot for r in flplib.plugin_records(f) if r.where == "slot" and r.index == rec.index}
    copies = []
    for k in range(1, n):
        slot = rec.slot + k
        if slot in used:
            raise ValueError(f"slot {slot} of insert {rec.index} is not empty")
        for e in f.events[start:end]:
            c = flplib.Event(e.id, e.value, e.data)
            if c.id == flplib.EV_PLUGIN_NEW and len(c.data) >= 8:
                c.data = c.data[:4] + struct.pack("<i", slot) + c.data[8:]
            if c.id == SLOT_INDEX:
                c.value = slot
            copies.append(c)
    f.events = f.events[:end] + copies + f.events[end:]
    return f, rec.name, rec.index, [rec.slot + k for k in range(1, n)]


def notes_per_channel(f):
    out = {}
    for e in f.events:
        if e.id == PATTERN_NOTES and len(e.data) % 24 == 0:
            for i in range(0, len(e.data), 24):
                c = struct.unpack_from("<H", e.data, i + 6)[0]
                out[c] = out.get(c, 0) + 1
    return out


def summary(path, item, n, root=None, card_lines=False):
    """Per app: median cycles/s of x1 and xN, per-instance = (xN − x1) / (N − 1); LYNX / FL ratio → dimension 5 (A.md
    §4.6: ≤ 0.5× FL → 10, ≤ 1× → 8, ≤ 1.5× → 6, else 4)."""
    import json
    import statistics as st
    import auditlib
    rows = [json.loads(l) for l in open(path) if l.strip()]
    per = {}
    for r in rows:
        cm = r.get("r", {}).get("cyclemeter") if isinstance(r.get("r"), dict) else None
        if not cm:
            continue
        per.setdefault(r["app"], {}).setdefault(r["project"], []).append(cm["cycles"] / cm["seconds"])
    out = {"item": item, "instances": n, "apps": {}}
    for app, d in per.items():
        if "x1" in d and f"x{n}" in d:
            a1, an = st.median(d["x1"]), st.median(d[f"x{n}"])
            out["apps"][app] = {"x1_cycles_per_s": a1, f"x{n}_cycles_per_s": an, "per_instance_cycles_per_s": (an - a1) / (n - 1),
                                "reps": min(len(d["x1"]), len(d[f"x{n}"]))}
    lx, fl = out["apps"].get("lx"), out["apps"].get("fl")
    recs = []
    if lx and fl and fl["per_instance_cycles_per_s"] > 0:
        ratio = lx["per_instance_cycles_per_s"] / fl["per_instance_cycles_per_s"]
        out["ratio_lynx_fl"] = ratio
        out["score_dim5"] = auditlib.score_from_thresholds(ratio, 0.5, 1.0, 1.5, 1e9)
        recs.append(auditlib.evidence("CPU per instance LYNX / FL", round(ratio, 3), "x", "audit-plugcpu-vs-fl.sh",
                                      f"{item} --instances {n}", item=item, machine_note="Windows native, cycles, quiet window"))
    for app, v in out["apps"].items():
        recs.append(auditlib.evidence(f"{app}: cycles per second per instance", round(v["per_instance_cycles_per_s"] / 1e6, 2),
                                      "Mcycles/s", "audit-plugcpu-vs-fl.sh", f"{item} --instances {n}", item=item, reps=v["reps"]))
    out["evidence"] = recs
    if root is not None:
        auditlib.write_json(auditlib.evidence_dir(item, root) / "plugcpu-summary.json", out)
    print(f"{item}: " + ", ".join(f"{a} {v['per_instance_cycles_per_s'] / 1e6:.1f} Mcyc/s per instance" for a, v in out["apps"].items())
          + (f"; LYNX/FL {out['ratio_lynx_fl']:.2f} → dimension 5: {out['score_dim5']}" if "ratio_lynx_fl" in out else "; no LYNX/FL pair yet"))
    if card_lines:
        for r in recs:
            print("  " + auditlib.evidence_line(r))
    return out


def fixture():
    note = lambda pos, ch, key: struct.pack("<IHHIHHBBBBBBBB", pos, 0x4000, ch, 96, key, 0, 120, 0, 64, 0, 64, 100, 128, 128)
    ev = [flplib.Event(flplib.EV_VERSION, data=b"24.1.1.4234\x00"), flplib.Event(flplib.EV_REGISTERED, 1),
          flplib.Event(NEW_PATTERN, 1), flplib.Event(PATTERN_NOTES, data=note(0, 0, 60) + note(0, 0, 64) + note(96, 1, 36)),
          flplib.Event(NEW_CHANNEL, 0), flplib.Event(flplib.EV_CHANNEL_TYPE, 2),
          flplib.Event(flplib.EV_PLUGIN_INTERNAL_NAME, data="3x Osc".encode("utf-16-le") + b"\x00\x00"),
          flplib.Event(flplib.EV_PLUGIN_NEW, data=b"\x00" * 52), flplib.Event(flplib.EV_PLUGIN_STATE, data=b"\x01\x02"),
          flplib.Event(0xE4, data=b"\x00" * 8),
          flplib.Event(NEW_CHANNEL, 1), flplib.Event(flplib.EV_CHANNEL_TYPE, 0),
          flplib.Event(0x63, 0), flplib.Event(0xE9, data=b"\x00" * 32),
          flplib.Event(flplib.EV_MIXER_INSERT_PARAMS, data=b"\x00" * 12)]
    return flplib.FlpFile(0, 2, 96, b"", ev)


def selftest():
    from auditlib import SelfTest
    with SelfTest("plugcpu_flp") as t:
        src = fixture()
        p = t.tmp / "t.flp"
        flplib.write_file(p, src)
        f, name, ch, new = make(flplib.read_file(p), 8, "3x Osc")
        q = t.tmp / "x8.flp"
        flplib.write_file(q, f)
        g = flplib.read_file(q)
        recs = [r for r in flplib.plugin_records(g) if r.where == "channel" and r.name == "3x Osc"]
        t.check(name == "3x Osc" and ch == 0 and new == [2, 3, 4, 5, 6, 7, 8], f"new channel indices {new}")
        t.check(len(recs) == 8, f"8 plugin channels ({len(recs)})")
        t.check(g.channels == 9, f"header channel count {g.channels}")
        npc = notes_per_channel(g)
        t.check(npc.get(0) == 2 and all(npc.get(i) == 2 for i in new) and npc.get(1) == 1, f"notes per channel {npc}")
        ids = [e.id for e in g.events]
        t.check(ids.index(0x63) > max(i for i, e in enumerate(g.events) if e.id == NEW_CHANNEL and e.value == 8),
                "copies end before the arrangement")
        t.check(ids.count(0xE4) == 8, "the channel's own events are copied with it")
        import json
        j = t.tmp / "runs.jsonl"
        with open(j, "w") as fh:
            for app, c1, c8 in (("fl", 1.0e9, 3.1e9), ("lx", 0.5e9, 1.2e9)):
                for rep in range(3):
                    fh.write(json.dumps({"app": app, "project": "x1", "rep": rep, "r": {"cyclemeter": {"cycles": c1 * 20, "seconds": 20}}}) + "\n")
                    fh.write(json.dumps({"app": app, "project": "x8", "rep": rep, "r": {"cyclemeter": {"cycles": c8 * 20, "seconds": 20}}}) + "\n")
        out = summary(j, "A-3xOsc", 8, t.tmp / "root", True)
        t.check(abs(out["ratio_lynx_fl"] - (0.7 / 2.1)) < 1e-9 and out["score_dim5"] == 10, f"ratio {out.get('ratio_lynx_fl')}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["make", "explain", "summary"])
    ap.add_argument("--item", default="")
    ap.add_argument("--root", default=None, help="audit folder for the summary JSON (default: none written)")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("template", nargs="?")
    ap.add_argument("out", nargs="?")
    ap.add_argument("--instances", type=int, default=8)
    ap.add_argument("--plugin", help="the generator's internal name (default: the first plugin channel)")
    ap.add_argument("--effect", action="store_true", help="the plugin is a mixer-slot effect: copies go into the next slots of its insert (round 190zv)")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        selftest()
    if a.cmd == "explain" and a.template:
        f = flplib.read_file(a.template)
        s, e, ch, name = channel_block(f, a.plugin)
        print(f"channel {ch} ({name}): events {s}..{e - 1}: " + " ".join(f"{ev.id:02X}" for ev in f.events[s:e]))
        print(f"next event: {f.events[e].id:02X}" if e < len(f.events) else "end of file")
        return 0
    if a.cmd == "summary" and a.template:
        summary(a.template, a.item, a.instances, a.root, a.card_lines)
        return 0
    if a.cmd == "make" and a.template and a.out and a.effect:
        f, name, ins, slots = make_effect(flplib.read_file(a.template), a.instances, a.plugin)
        flplib.write_file(a.out, f)
        print(f"{a.out}: {name} in insert {ins}, copies in slots {slots}")
        return 0
    if a.cmd == "make" and a.template and a.out:
        f, name, ch, new = make(flplib.read_file(a.template), a.instances, a.plugin)
        flplib.write_file(a.out, f)
        print(f"{a.out}: {name} channel {ch} + copies {new}; notes per channel {notes_per_channel(f)}")
        return 0
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
