#!/usr/bin/env python3
"""audit-m-matrix.py: domain M's per-window rows → dimension-5 card lines and scenario tables (M.md §5).

Input: one or more ``ITEMS-M.tsv`` files (190wd's format: os, build, project, step, window, frames, fps, p50_ms, p95_ms,
p99_ms, max_ms, gaps33, gaps50, missed_vblanks, show_ms, cpu_cycles_pct, cpu_tick_pct, msg_thread_pct, presents_s,
callbacks, over_deadline, latency, command), as ``s/uitab.py`` writes them from ``--uiperf`` reports.

Each row is attributed by its step / window text to a window item (domain C, or a K-layout item) and a scenario item
(domain M) and a gesture class (idle, playing, scroll, zoom, drag, open, latency, resize, other), then checked against
M.md §4 / C.md §4 (display period P = 1000 / --hz, 144 Hz here):
  playing / animating   p50 ≤ P, p99 ≤ 2P, 0 gaps > 33 ms, missed v-blanks ≤ 5 %
  gesture (scroll / zoom / drag / resize)   ≥ 55 fps, 0 gaps > 50 ms
  idle                  ≤ 1 frame / s
  open                  show ≤ 100 ms (view / menu / page) or ≤ 250 ms (a window)
  latency               p95 ≤ 2P
Linux (Xvfb) rows use --hz-linux (60). Dimension 5 (C.md): every check passed → 10, one miss → 8, two → 6, more → 4; capped at 8 while the FL gesture column is
missing (190wd §5) and marked "noisy" when the row's build says a build ran or LYNX_TRACE_UI was on (CPU % from those
rows is never used: Windows CPU only in cycles, and only from quiet runs); scores from noisy rows are marked provisional,
``--exclude-noisy`` leaves those rows out (an item with only noisy rows is then "unmeasured").

Outputs (``--out``, default ``<root>/evidence/M``): ``m-matrix.json`` (rows with item, gesture, checks), one
``<ID>/matrix.md`` table per item, ``m-matrix-trend.json`` (one entry per ``--release``; deltas vs the previous entry),
and with ``--card-lines`` one dimension-5 line per item.

Round 190wu (W4) rules on top:
  - invalid rows: Windows gesture rows (scroll / zoom / drag / latency) of a build whose text says its "gesture rows
    [are] invalid" (190wd W1, before 6551a9c3e6: the events never reached the docked panels) are left out, always;
  - --supersede: the TSV files are given oldest first; a row is dropped when a later file has the same os + project +
    step, so a W4 quiet re-run replaces W1 / W2 / W-cal rows of the same step (when the later file has only main-window
    rows for the step, e.g. a build without per-window probes, the earlier files' other windows are kept);
  - window attribution: the row's own window decides where it is not the step's view: on Windows the main window
    ("(main window probe)" / "main") is the toolbar + hint bar (C-toolbar: its ticker cap is 72 Hz); a named native window
    (Formula / Envelope / Gross Beat / Fruity … effect windows) → C-nativeEditorKit, the plugin picker → C-pluginPicker; a
    docked panel named after another view than the step's target (e.g. the Playlist playing behind a Browser scroll) is
    checked as that view "playing"; one-frame tooltip cards (TipCard) and unnamed W1 panels are left out;
  - the card line also gives the share of passed checks.

usage:
  audit-m-matrix.py [ITEMS-M.tsv ...] [--release 0.1.34] [--hz 144] [--out DIR] [--card-lines] [--item ID] [--selftest]
"""
from __future__ import annotations

import argparse
import collections
import json
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

DEFAULT_TSV = Path("/mnt/e/lynx-work/audit035_190wd/res/ITEMS-M.tsv")
# (regex on "step | window", window item(s), scenario item); first match wins, order matters
RULES = [
    (r"hosted plugin|plugin's editor", ["C-pluginWrapper"], "M-uiPluginEditors"),
    (r"effect windows|Gross Beat|Formula|Envelope controller", ["C-nativeEditorKit"], "M-uiPluginEditors"),
    (r"plugin picker", ["C-pluginPicker"], "M-uiPluginEditors"),
    (r"Tools guide", ["C-toolsGuide"], None),
    (r"Settings", ["C-settings"], None),
    (r"command palette", ["C-palette"], None),
    (r"\bmenu\b", ["C-toolbar"], None),
    (r"automation editor", ["C-automation"], None),
    (r"Clip-launch layout", ["K-layoutClipLaunch"], "M-uiClipLaunch"),
    (r"Pattern layout", ["K-layoutPattern"], None),
    (r"clip grid", ["C-clipGrid"], "M-uiClipLaunch"),
    (r"clip arrangement", ["C-liveArrangement"], "M-uiClipLaunch"),
    (r"simple layout", ["C-simpleTimeline"], "M-uiSimple"),
    (r"rack \+ mixer", ["C-channelRack", "C-mixer"], "M-uiMixer"),
    (r"channel rack", ["C-channelRack"], "M-uiChannelRack"),
    (r"piano roll|note \(piano", ["C-pianoRoll"], "M-uiPianoRoll"),
    (r"mixer|fader|pan knob|mute click", ["C-mixer"], "M-uiMixer"),
    (r"[Bb]rowser", ["C-browser"], "M-uiBrowser"),
    (r"playlist|clip drag|clip held", ["C-playlist"], "M-uiPlaylist"),
    (r"panels resized|desktop|whole window|drag \(released\)|stopped during the drag", ["C-workspace"], "M-uiPlaylist"),
]
GESTURES = [("latency", r"latency"), ("open", r"\bopen(:|\b)|\bclose\b|closed"), ("idle", r"^idle|stopped$"),
            ("zoom", r"zoom"), ("scroll", r"scroll|edgescroll"), ("drag", r"drag|resized"), ("playing", r"playing|launched|repainted|after the|settles")]


def num(x):
    try:
        return float(x)
    except (TypeError, ValueError):
        return None


PANEL_ITEMS = [(r"Playlist", "C-playlist", "M-uiPlaylist"), (r"PianoRoll", "C-pianoRoll", "M-uiPianoRoll"),
               (r"ChannelRack", "C-channelRack", "M-uiChannelRack"), (r"Mixer", "C-mixer", "M-uiMixer"),
               (r"Browser", "C-browser", "M-uiBrowser"), (r"ClipGrid|Session", "C-clipGrid", "M-uiClipLaunch"),
               (r"Simple", "C-simpleTimeline", "M-uiSimple"), (r"Automation", "C-automation", None)]
NATIVE_WIN = r"Formula|Envelope|Gross Beat|Fruity|Utility|Effect|Controller|Patcher|Peak Contr"


def window_attr(row, step_items):
    """(items, scenario, gesture override, drop?) from the row's own window (190wu)."""
    w = (row.get("window") or "").strip()
    osn = (row.get("os") or "").lower()
    if not w or w.startswith("(main window probe)") and osn != "win":
        return None
    if re.match(r"TipCard", w):
        return ([], None, None, True)
    if osn == "win" and (w == "main" or w.startswith("(main window probe)")):
        return (["C-toolbar"], None, None, False)
    if re.match(r"^panel$", w):  # W1: a docked panel without a name
        return ([], None, None, True)
    if re.search(r"PluginPicker", w):
        return (["C-pluginPicker"], "M-uiPluginEditors", None, False)
    if re.search(NATIVE_WIN, w) and not re.search(r"PanelFrame|Component|Viewpor|Area", w):
        return (["C-nativeEditorKit"], "M-uiPluginEditors", None, False)
    for rx, it, sc in PANEL_ITEMS:
        if re.search(rx, w):
            if it in step_items:
                return None
            return ([it], sc, "playing", False)
    return None


def classify(row):
    text = f"{row.get('step', '')} | {row.get('window', '')}"
    items, scen = [], None
    for rx, its, sc in RULES:
        if re.search(rx, text, re.I):
            items, scen = its, sc
            break
    step = row.get("step", "")
    g = next((name for name, rx in GESTURES if re.search(rx, re.sub(r"^q3?5? ", "", step), re.I)), "other")
    is_main = (row.get("window") or "").strip() in ("main", "") or (row.get("window") or "").startswith("(main window probe)")
    if g in ("open", "latency"):
        # show time and input -> paint are step-level numbers (repeated on every window row): the main row carries them
        if not is_main:
            return items, scen, None, "nocheck"
        wa = None
    else:
        wa = window_attr(row, items)
    if wa is not None:
        items, scen2, gover, drop = wa
        scen = scen2 if scen2 is not None or not items else scen
        if gover == "playing" and not re.search(r"playing|launched", step, re.I):
            gover = "idle"
        if gover:
            g = gover
        if drop:
            return [], None, None, "drop"
    if g == "idle" or step.startswith("idle"):
        scen_idle = "M-idle"
    else:
        scen_idle = None
    return items, scen, scen_idle, g


def checks(row, g, period):
    out = []
    fps, p50, p95, p99 = num(row.get("fps")), num(row.get("p50_ms")), num(row.get("p95_ms")), num(row.get("p99_ms"))
    g33, g50, show = num(row.get("gaps33")), num(row.get("gaps50")), num(row.get("show_ms"))
    frames, missed = num(row.get("frames")), num(row.get("missed_vblanks"))
    if g == "playing":
        if p50 is not None:
            out.append(("p50 <= P", p50 <= period * 1.05, f"{p50} ms"))
        if p99 is not None:
            out.append(("p99 <= 2P", p99 <= 2 * period * 1.05, f"{p99} ms"))
        if g33 is not None:
            out.append(("0 gaps > 33 ms", g33 == 0, f"{g33:.0f}"))
        if missed is not None and frames:
            out.append(("missed v-blanks <= 5 %", missed / frames <= 0.05, f"{100 * missed / frames:.1f} %"))
    elif g in ("scroll", "zoom", "drag"):
        if fps is not None:
            out.append((">= 55 fps", fps >= 55, f"{fps} fps"))
        if g50 is not None:
            out.append(("0 gaps > 50 ms", g50 == 0, f"{g50:.0f}"))
    elif g == "idle":
        if fps is not None:
            out.append(("idle <= 1 frame/s", fps <= 1.0, f"{fps} fps"))
    elif g == "open":
        if show is not None and show > 0:
            lim = 250.0 if re.search(r"window|effect windows|editor", row.get("step", ""), re.I) else 100.0
            out.append((f"show <= {lim:.0f} ms", show <= lim, f"{show} ms"))
    elif g == "latency":
        if p95 is not None:
            out.append(("p95 <= 2P", p95 <= 2 * period * 1.05, f"{p95} ms"))
    return [{"check": c, "pass": bool(ok), "value": v} for c, ok, v in out]


EXCLUDE_NOISY = False


def item_score(rows):
    rows = [r for r in rows if not (EXCLUDE_NOISY and r["noisy"])]
    misses = sum(1 for r in rows for c in r["checks"] if not c["pass"])
    n = sum(len(r["checks"]) for r in rows)
    if n == 0:
        return -1, misses, n
    s = 10 if misses == 0 else 8 if misses == 1 else 6 if misses == 2 else 4
    return min(s, 8), misses, n  # cap 8: no FL gesture column yet (190wd §5)


SUPERSEDE = False


def load(paths):
    rows = []
    for i, p in enumerate(paths):
        date = al._dt.date.fromtimestamp(Path(p).stat().st_mtime).isoformat()
        for r in al.read_tsv(p):
            r["_src"], r["_date"], r["_file"] = str(p), date, i
            rows.append(r)
    if SUPERSEDE:
        # a later file replaces the step's rows of earlier files; when the later file has only main-window rows for the
        # step (a build without the per-window probes, e.g. the Linux bin-190wi), only the earlier main-window rows go
        mainw = lambda r: (r.get("window") or "") in MAIN_WINDOWS
        last, last_any = {}, {}
        for r in rows:
            k = (r.get("os"), r.get("project"), r.get("step"))
            last[k] = max(last.get(k, -1), r["_file"])
            if not mainw(r):
                last_any[k] = max(last_any.get(k, -1), r["_file"])
        def keep(r):
            k = (r.get("os"), r.get("project"), r.get("step"))
            if r["_file"] == last[k]:
                return True
            # an earlier file's other window survives only when no later file measured other windows for the step
            return not mainw(r) and last_any.get(k, -1) == r["_file"]
        rows = [r for r in rows if keep(r)]
    return rows


MAIN_WINDOWS = ("(main window probe)", "main", "LYNX SHARE")


HZ_LINUX = 60.0


def build_matrix(rows, hz):
    out = []
    for r in rows:
        # (190wu) Linux rows come from Xvfb (no display; FrameTicker's 60 Hz fallback): their period is 1000 / --hz-linux
        period = 1000.0 / (HZ_LINUX if (r.get("os") or "").lower() == "linux" else hz)
        items, scen, scen_idle, g = classify(r)
        if g == "drop":
            continue
        if g == "nocheck":
            g = "other"
        if (r.get("os") == "win" and re.search(r"gesture rows invalid", r.get("build", ""), re.I)
                and g in ("scroll", "zoom", "drag", "latency")):
            continue  # 190wd W1: the events never reached the docked panels
        noisy = bool(re.search(r"noisy|TRACE_UI|build ran", r.get("build", ""), re.I))
        targets = list(items) + ([scen] if scen else []) + ([scen_idle] if scen_idle else [])
        out.append({"os": r.get("os"), "build": r.get("build"), "project": r.get("project"), "step": r.get("step"),
                    "window": r.get("window"), "gesture": g, "items": targets, "noisy": noisy,
                    "fps": num(r.get("fps")), "p50_ms": num(r.get("p50_ms")), "p99_ms": num(r.get("p99_ms")),
                    "gaps33": num(r.get("gaps33")), "show_ms": num(r.get("show_ms")),
                    "cpu_cycles_pct": None if noisy else num(r.get("cpu_cycles_pct")),
                    "command": r.get("command", ""), "src": r["_src"], "date": r["_date"], "checks": checks(r, g, period)})
    return out


def per_item(matrix):
    d = collections.defaultdict(list)
    for r in matrix:
        for i in r["items"]:
            d[i].append(r)
    return d


def table_md(iid, rows):
    lines = [f"# {iid}: domain-M rows (audit-m-matrix.py)", "",
             "| OS | project | step | gesture | fps | p50 ms | p99 ms | gaps>33 | show ms | cycles % | checks | build |",
             "|---|---|---|---|---:|---:|---:|---:|---:|---:|---|---|"]
    for r in rows:
        ch = "; ".join(("" if c["pass"] else "MISS ") + f"{c['check']} ({c['value']})" for c in r["checks"]) or "-"
        f = lambda v: "" if v is None else f"{v:g}"
        lines.append(f"| {r['os']} | {r['project']} | {r['step']} | {r['gesture']} | {f(r['fps'])} | {f(r['p50_ms'])} | "
                     f"{f(r['p99_ms'])} | {f(r['gaps33'])} | {f(r['show_ms'])} | {f(r['cpu_cycles_pct'])} | {ch} | "
                     f"{(r['build'] or '')[:40]}{' (noisy)' if r['noisy'] else ''} |")
    return "\n".join(lines) + "\n"


def card_line(iid, rows, date):
    s, misses, n = item_score(rows)
    worst = [f"{r['os']} {r['step']}: {c['check']} {c['value']}" for r in rows for c in r["checks"] if not c["pass"]][:3]
    builds = sorted({(r["build"] or "")[:24] for r in rows})
    noisy = sum(1 for r in rows if r["noisy"])
    share = f" ({100.0 * (n - misses) / n:.0f} % passed)" if n else ""
    return (f"{iid}\tdim5 {s if s >= 0 else 'unmeasured'}: {n} frame checks over {len(rows)} rows, {misses} missed{share}"
            + (f" ({'; '.join(worst)})" if worst else "")
            + (f"; {noisy} of {len(rows)} rows measured under load (noisy){' and left out' if EXCLUDE_NOISY else ': provisional'}" if noisy else "")
            + f"; cap 8 (no FL gesture column) {al.EM_DASH} `audit-m-matrix.py` on ITEMS-M.tsv (`--uiperf`) {al.EM_DASH} "
            f"{', '.join(builds)} {al.EM_DASH} {date}")


def trend(path: Path, release: str, items: dict):
    data = json.loads(path.read_text()) if path.exists() else {"releases": {}}
    snap = {}
    for iid, rows in items.items():
        cells = {}
        for r in rows:
            key = f"{r['os']}|{r['project']}|{r['step']}"
            cells[key] = {"fps": r["fps"], "p99_ms": r["p99_ms"], "show_ms": r["show_ms"]}
        snap[iid] = {"score": item_score(rows)[0], "cells": cells}
    prev_rel = [k for k in data["releases"] if k != release]
    deltas = {}
    if prev_rel:
        prev = data["releases"][prev_rel[-1]]
        for iid, cur in snap.items():
            for key, c in cur["cells"].items():
                p = prev.get(iid, {}).get("cells", {}).get(key)
                if not p:
                    continue
                for m in ("p99_ms", "show_ms"):
                    if c[m] is not None and p.get(m) not in (None, 0) and c[m] > p[m] * 1.10:
                        deltas.setdefault(iid, []).append(f"{key} {m} {p[m]}→{c[m]}")
                if c["fps"] is not None and p.get("fps") and c["fps"] < p["fps"] * 0.90:
                    deltas.setdefault(iid, []).append(f"{key} fps {p['fps']}→{c['fps']}")
    data["releases"][release] = snap
    data.setdefault("deltas", {})[release] = {"vs": prev_rel[-1] if prev_rel else None, "worse_10pct": deltas}
    al.write_json(path, data)
    return deltas


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    al.add_common_args(ap)
    ap.add_argument("tsv", nargs="*")
    ap.add_argument("--release", default="0.1.34", help="label of this measurement in the trend file")
    ap.add_argument("--hz", type=float, default=144.0, help="display rate of the Windows PC (period = 1000 / hz)")
    ap.add_argument("--out", help="default <root>/evidence/M")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--item")
    ap.add_argument("--exclude-noisy", action="store_true", help="leave rows measured under load out of the scores")
    ap.add_argument("--hz-linux", type=float, default=60.0, help="period of Linux (Xvfb) rows: 1000 / this (190wu)")
    ap.add_argument("--supersede", action="store_true", help="files oldest first: a later file's os + project + step replaces earlier rows")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    global EXCLUDE_NOISY, SUPERSEDE
    EXCLUDE_NOISY = a.exclude_noisy
    SUPERSEDE = a.supersede
    global HZ_LINUX
    HZ_LINUX = a.hz_linux
    paths = [Path(p) for p in a.tsv] or [DEFAULT_TSV]
    matrix = build_matrix(load(paths), a.hz)
    items = per_item(matrix)
    out = Path(a.out) if a.out else Path(a.root) / "evidence" / "M"
    out.mkdir(parents=True, exist_ok=True)
    al.write_json(out / "m-matrix.json", {"tool": "audit-m-matrix.py", "sources": [str(p) for p in paths], "hz": a.hz,
                                          "date": al.today(), "release": a.release, "rows": matrix})
    for iid, rows in items.items():
        d = out.parent / al.domain_of(iid) / iid if al.domain_of(iid) != "M" else out / iid
        d.mkdir(parents=True, exist_ok=True)
        (d / "matrix.md").write_text(table_md(iid, rows), encoding="utf-8")
    deltas = trend(out / "m-matrix-trend.json", a.release, items)
    unattr = sum(1 for r in matrix if not r["items"])
    print(f"rows {len(matrix)} → items {len(items)} (unattributed rows {unattr}); trend deltas (>10 % worse) {sum(len(v) for v in deltas.values())} → {out}")
    if a.card_lines:
        date = max((r["date"] for r in matrix), default=al.today())
        for iid in ([a.item] if a.item else sorted(items)):
            print(card_line(iid, items.get(iid, []), date))
    return 0


def selftest():
    with al.SelfTest("audit-m-matrix") as t:
        hdr = ["os", "build", "project", "step", "window", "frames", "fps", "p50_ms", "p95_ms", "p99_ms", "max_ms", "gaps33", "gaps50",
               "missed_vblanks", "show_ms", "cpu_cycles_pct", "cpu_tick_pct", "msg_thread_pct", "presents_s", "callbacks", "over_deadline", "latency", "command"]
        def row(step, **kw):
            r = {k: "" for k in hdr}
            r.update(os="win", build="0.1.34", project="thief", step=step, window="(main window probe)", command="s/window.sh")
            r.update({k: str(v) for k, v in kw.items()})
            return r
        dock = "docked PanelFrame (PlaylistArea)"
        rows = [row("q3 playlist scroll down/up, song playing", fps=140, gaps50=0, frames=400, window=dock),
                row("playlist maximised, playing", fps=140, p50_ms=6.9, p99_ms=20.0, gaps33=0, frames=500, missed_vblanks=3, window=dock),
                row("q3 open: Settings window (General)", show_ms=206),
                row("idle: mixer, stopped", fps=0.4),
                row("q3 latency: mixer mute click", p95_ms=10.0)]
        p = t.tmp / "ITEMS-M.tsv"
        al.write_tsv(p, rows, hdr)
        import contextlib
        import io
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = main([str(p), "--out", str(t.tmp / "M"), "--card-lines", "--release", "r1"])
        t.check(rc == 0, "runs")
        m = json.loads((t.tmp / "M" / "m-matrix.json").read_text())["rows"]
        t.check(m[0]["gesture"] == "scroll" and m[0]["items"][0] == "C-playlist", f"scroll row → C-playlist ({m[0]['gesture']}, {m[0]['items']})")
        t.check(m[1]["gesture"] == "playing" and any(not c["pass"] and c["check"] == "p99 <= 2P" for c in m[1]["checks"]), "p99 20 ms misses 2P at 144 Hz")
        t.check(m[2]["items"][0] == "C-settings" and m[2]["checks"][0]["check"] == "show <= 250 ms" and m[2]["checks"][0]["pass"], "Settings window 206 ms passes a window's 250 ms")
        t.check("M-idle" in m[3]["items"] and m[3]["checks"][0]["pass"], "idle row → M-idle, 0.4 fps passes")
        t.check(m[4]["items"][0] == "C-mixer" and m[4]["checks"][0]["pass"], "latency row → C-mixer")
        out = buf.getvalue()
        t.check("C-playlist\tdim5 8:" in out and "1 missed" in out, "C-playlist line: one miss → 8")
        t.check((t.tmp / "C" / "C-playlist" / "matrix.md").exists(), "per-item table written")
        rows[0]["fps"] = "30"
        al.write_tsv(p, rows, hdr)
        with contextlib.redirect_stdout(io.StringIO()):
            main([str(p), "--out", str(t.tmp / "M"), "--release", "r2"])
        tr = json.loads((t.tmp / "M" / "m-matrix-trend.json").read_text())
        t.check(set(tr["releases"]) == {"r1", "r2"} and tr["deltas"]["r2"]["vs"] == "r1", "trend keeps both releases")
        t.check(any("fps 140.0→30.0" in x for x in tr["deltas"]["r2"]["worse_10pct"].get("C-playlist", [])), "fps drop found by the trend")
        # 190wu rules: invalid W1 gesture rows, window attribution, supersede
        w1 = "branch x CI (W1; gesture rows invalid for docked panels)"
        r2 = [row("playlist zoom (Ctrl+wheel)", fps=3, gaps50=9, build=w1, window="panel"),
              row("playlist maximised, playing", fps=40, p50_ms=20, p99_ms=60, gaps33=3, frames=80, window="main"),
              row("playlist maximised, playing", fps=140, p50_ms=6.9, p99_ms=7.1, gaps33=0, frames=280, window="docked PanelFrame (PlaylistArea)"),
              row("q35 browser scroll down/up, song playing", fps=14, p50_ms=49, p99_ms=190, gaps33=20, frames=28, window="PlaylistArea"),
              row("Gross Beat window, song playing", fps=29, p50_ms=34, p99_ms=40, gaps33=1, frames=58, window="Envelope Contr")]
        p2 = t.tmp / "W1.tsv"
        al.write_tsv(p2, r2, hdr)
        with contextlib.redirect_stdout(io.StringIO()):
            main([str(p2), "--out", str(t.tmp / "M2"), "--release", "w"])
        m2 = json.loads((t.tmp / "M2" / "m-matrix.json").read_text())["rows"]
        t.check(not any(r["step"].startswith("playlist zoom") for r in m2), "invalid W1 gesture row left out")
        t.check(any(r["window"] == "main" and "C-toolbar" in r["items"] and "C-playlist" not in r["items"] for r in m2), "Windows main window → C-toolbar")
        t.check(any(r["window"].startswith("docked") and "C-playlist" in r["items"] for r in m2), "docked Playlist panel → C-playlist")
        t.check(any(r["window"] == "PlaylistArea" and r["items"][0] == "C-playlist" and r["gesture"] == "playing" for r in m2),
                "Playlist playing behind a Browser scroll → C-playlist playing")
        t.check(any(r["window"] == "Envelope Contr" and r["items"][0] == "C-nativeEditorKit" for r in m2), "Envelope controller → nativeEditorKit")
        p3 = t.tmp / "W4.tsv"
        al.write_tsv(p3, [row("playlist maximised, playing", fps=144, p50_ms=6.9, p99_ms=7.0, gaps33=0, frames=288, window="docked PanelFrame (PlaylistArea)")], hdr)
        with contextlib.redirect_stdout(io.StringIO()):
            main([str(p2), str(p3), "--supersede", "--out", str(t.tmp / "M3"), "--release", "w4"])
        m3 = json.loads((t.tmp / "M3" / "m-matrix.json").read_text())["rows"]
        t.check(sum(1 for r in m3 if r["step"] == "playlist maximised, playing") == 1, "supersede: the later file's step replaces the older rows")
        p4 = t.tmp / "W4main.tsv"
        al.write_tsv(p4, [row("Gross Beat window, song playing", fps=60, p50_ms=16, p99_ms=17, gaps33=0, frames=120, window="(main window probe)")], hdr)
        with contextlib.redirect_stdout(io.StringIO()):
            main([str(p2), str(p4), "--supersede", "--out", str(t.tmp / "M4"), "--release", "w4"])
        m4 = json.loads((t.tmp / "M4" / "m-matrix.json").read_text())["rows"]
        gb = [r["window"] for r in m4 if r["step"] == "Gross Beat window, song playing"]
        t.check(sorted(gb) == ["(main window probe)", "Envelope Contr"], "supersede: a main-only later file keeps the earlier other windows")


if __name__ == "__main__":
    sys.exit(main())
