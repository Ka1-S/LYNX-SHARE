#!/usr/bin/env python3
"""audit-i18n-fit.py: text fit of the UI in the 15 languages (protocol K §4.2 / §6, round 190wi).

Two modes:
  run    for each language × project: ``LYNX --windowshots <project> <outdir> --lang <code>`` with
         ``LYNX_TEXTFIT_LOG=<outdir>/textfit.tsv`` (headless, test mode, an isolated profile, nice 10, quietwait before
         each run, timeout per run); the app logs every label / button / menu text it had to ellipsize, shrink below the
         minimum size or clip, as ``window component lang kind text needed_px available_px [x y w h]``.
  parse  ``--logs <dir or files>``: the same analysis on logs that already exist (e.g. from a CI or a Windows run).

Analysis: one cut = a distinct (window, component, text) per language. Per language over the windows logged:
0 cuts → 10, ≤ 3 → 8, ≤ 10 → 6, else 4 (K §4.2 "text fit", K-lang-<code> dimension 3). Per window over the 15
languages: the same mapping for the window's C card, dimension 8 ("no text cut in the 15 languages").
A contact sheet of the worst cases: ``worst.html`` (cut texts, needed vs available width, the window shot beside them)
and, with Pillow, ``worst.png`` (crops when the log carries x y w h, else the window shots scaled down).

Outputs (``--out``, default ``evidence/K/_shared/textfit-<build>/``): ``runs/<lang>/<project>/`` (shots + log, run mode),
``textfit.json`` (per language × window counts, scores), ``worst.html`` / ``worst.png``; per language
``evidence/K/K-lang-<code>/textfit.json``; per window with a matching C item ``evidence/C/<ID>/textfit.json``.

Usage:
  audit-i18n-fit.py --app <LYNX binary> --projects a.lynx,b.flp [--langs all|de,ja] [--scale 1.5] [--timeout 600]
  audit-i18n-fit.py --logs /path/to/runs            (parse only)
  audit-i18n-fit.py --selftest                      (a stub app writes fake logs and PNGs)
Light compute: ≈ 45 offscreen runs ≈ 25 min with one build (K §7); not a heavy job unless it renders > 50 shots per run.
"""
from __future__ import annotations

import argparse
import html
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-i18n-fit.py"
LANGS = "en pt-BR es fr de it ru pl tr ja ko zh-Hans zh-Hant id nl".split()
FIELDS = ["window", "component", "lang", "kind", "text", "needed_px", "available_px"]


def score_cuts(n: int) -> int:
    return 10 if n == 0 else 8 if n <= 3 else 6 if n <= 10 else 4


def run_app(app: Path, project: str, lang: str, out: Path, scale: float, timeout: int, xvfb: bool) -> tuple[int, Path]:
    out.mkdir(parents=True, exist_ok=True)
    log = out / "textfit.tsv"
    if log.exists():
        log.unlink()
    prof = out.parent.parent.parent / "_profile"
    env = {"LYNX_TEXTFIT_LOG": str(log), "LYNX_TEST_MODE": "1", "HOME": str(prof / "home"),
           "XDG_CONFIG_HOME": str(prof / "cfg"), "LYNX_PROFILE_DIR": str(prof / "prof")}
    for k in ("home", "cfg", "prof"):
        (prof / k).mkdir(parents=True, exist_ok=True)
    cmd = [str(app), "--windowshots", project, str(out), "--lang", lang]
    if scale and abs(scale - 1.0) > 1e-6:
        cmd += ["--shot-scale", f"{scale:g}", "--shot-suffix", f"@{int(round(scale * 100))}"]
    if xvfb and os.environ.get("DISPLAY") is None:
        import shutil
        xr = shutil.which("xvfb-run")
        if xr:
            cmd = [xr, "-a"] + cmd
    al.quietwait()
    rc, so, se, wall, rss = al.run(cmd, timeout=timeout, env=env)
    (out / "run.txt").write_text(f"rc={rc}\nwall_s={wall:.1f}\ncmd={' '.join(cmd)}\n--- stdout\n{so[-4000:]}\n--- stderr\n{se[-4000:]}\n")
    return rc, log


def read_logs(paths: list[Path]) -> list[dict]:
    rows = []
    for p in paths:
        files = sorted(p.rglob("textfit*.tsv")) if p.is_dir() else [p]
        for f in files:
            try:
                rs = al.read_tsv(f)
            except Exception:
                continue
            for r in rs:
                if r.get("window") == "window" or not r.get("window"):
                    continue
                r["_log"] = str(f)
                rows.append(r)
    return rows


def c_items(root: Path) -> dict:
    try:
        inv = al.Inventory(root)
    except FileNotFoundError:
        return {}
    return {re.sub(r"[^a-z0-9]", "", r["id"][2:].lower()): r["id"] for r in inv.by_domain("C")}


def analyse(rows: list[dict], langs_run: list[str]) -> dict:
    cuts = defaultdict(lambda: defaultdict(set))  # lang → window → {(component, text)}
    detail = defaultdict(list)
    for r in rows:
        key = (r.get("component", ""), r.get("text", ""))
        lang, win = r.get("lang", "?"), r.get("window", "?")
        if key in cuts[lang][win]:
            continue
        cuts[lang][win].add(key)
        try:
            deficit = float(r.get("needed_px") or 0) - float(r.get("available_px") or 0)
        except ValueError:
            deficit = 0.0
        detail[lang].append(dict(r, deficit=deficit))
    langs = sorted(set(langs_run) | set(cuts))
    windows = sorted({w for l in cuts.values() for w in l})
    per_lang = {l: {"cuts": sum(len(v) for v in cuts[l].values()), "windows": {w: len(cuts[l].get(w, ())) for w in windows}}
                for l in langs}
    for l in per_lang:
        per_lang[l]["score"] = score_cuts(per_lang[l]["cuts"])
    per_window = {w: {"cuts": sum(len(cuts[l].get(w, ())) for l in langs),
                      "langs": {l: len(cuts[l].get(w, ())) for l in langs if cuts[l].get(w)}} for w in windows}
    for w in per_window:
        per_window[w]["score"] = score_cuts(per_window[w]["cuts"])
    worst = sorted((d for l in detail.values() for d in l), key=lambda d: -d["deficit"])[:40]
    return {"languages": per_lang, "windows": per_window, "worst": worst}


def contact_sheet(res: dict, out: Path, shots_root: Path | None) -> None:
    lines = ["<!doctype html><meta charset='utf-8'><title>Text fit: worst cases</title>",
             "<style>body{font:13px sans-serif;background:#15161a;color:#eceef2}td,th{padding:3px 6px;border-bottom:1px solid #333}"
             "img{max-width:420px}</style><h1>Text fit: worst cases</h1><table><tr><th>lang</th><th>window</th><th>component</th>"
             "<th>kind</th><th>text</th><th>needed / available px</th><th>shot</th></tr>"]
    for d in res["worst"]:
        shot = ""
        if shots_root:
            cand = list(shots_root.rglob(f"{d.get('window', '')}*.png"))
            cand = [c for c in cand if f"/{d.get('lang')}/" in str(c)] or cand
            if cand:
                shot = f"<img src='{html.escape(os.path.relpath(cand[0], out))}'>"
        lines.append("<tr>" + "".join(f"<td>{html.escape(str(x))}</td>" for x in (
            d.get("lang"), d.get("window"), d.get("component"), d.get("kind"), d.get("text"),
            f"{d.get('needed_px')} / {d.get('available_px')}")) + f"<td>{shot}</td></tr>")
    lines.append("</table>")
    (out / "worst.html").write_text("\n".join(lines), encoding="utf-8")
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        return
    tiles = []
    for d in res["worst"][:24]:
        if not shots_root:
            break
        cand = [c for c in shots_root.rglob(f"{d.get('window', '')}*.png") if f"/{d.get('lang')}/" in str(c)]
        if not cand:
            continue
        try:
            im = Image.open(cand[0]).convert("RGB")
        except Exception:
            continue
        if all(d.get(k, "") not in ("", None) for k in ("x", "y", "w", "h")):
            x, y, w, h = (int(float(d[k])) for k in ("x", "y", "w", "h"))
            im = im.crop((max(0, x - 20), max(0, y - 10), x + w + 20, y + h + 10))
        im.thumbnail((360, 200))
        tile = Image.new("RGB", (360, 222), (21, 22, 26))
        tile.paste(im, (0, 22))
        ImageDraw.Draw(tile).text((4, 4), f"{d.get('lang')} {d.get('window')}: {str(d.get('text'))[:40]}", fill=(236, 238, 242))
        tiles.append(tile)
    if tiles:
        cols = 3
        sheet = Image.new("RGB", (cols * 360, ((len(tiles) + cols - 1) // cols) * 222), (21, 22, 26))
        for i, t in enumerate(tiles):
            sheet.paste(t, ((i % cols) * 360, (i // cols) * 222))
        sheet.save(out / "worst.png")


def write_outputs(res: dict, out: Path, root: Path, build: str, date: str, card: bool, scale: float = 1.0) -> None:
    out.mkdir(parents=True, exist_ok=True)
    # a run at another UI scale keeps its own per-item files (textfit@150.json), so it never overwrites the 100 % evidence
    fn = "textfit.json" if not scale or abs(scale - 1.0) < 1e-6 else f"textfit@{int(round(scale * 100))}.json"
    al.write_json(out / "textfit.json", dict(res, tool=TOOL, build=build, date=date, machine=al.machine()))
    cmap = c_items(root)
    for l, v in res["languages"].items():
        al.write_json(al.evidence_dir(f"K-lang-{l}", root) / fn, dict(v, lang=l, tool=TOOL, build=build, date=date))
    for w, v in res["windows"].items():
        cid = cmap.get(re.sub(r"[^a-z0-9]", "", w.lower()))
        if cid:
            al.write_json(al.evidence_dir(cid, root) / fn, dict(v, window=w, tool=TOOL, build=build, date=date))
    for l, v in sorted(res["languages"].items()):
        print(f"{l:8} cuts {v['cuts']:4}  score {v['score']}  " + " ".join(f"{w}:{n}" for w, n in v["windows"].items() if n))
    for w, v in sorted(res["windows"].items()):
        print(f"  window {w:24} cuts over languages {v['cuts']:4} score {v['score']} (C card dim 8 -> {cmap.get(re.sub(r'[^a-z0-9]', '', w.lower()), '-')})")
    if card:
        for l, v in sorted(res["languages"].items()):
            rec = al.evidence("texts cut", v["cuts"], f"over {len(v['windows'])} windows", TOOL, f"--lang {l}", build=build, date=date)
            print(f"  K-lang-{l} dim 3: " + al.evidence_line(rec) + f" (score {v['score']})")
    print(f"-> {out / 'textfit.json'}")


def selftest() -> None:
    with al.SelfTest("audit-i18n-fit") as t:
        root = t.tmp / "audit"
        root.mkdir()
        al.write_tsv(root / "INVENTORY.tsv", [{"id": "C-playlist", "domain": "C", "name": "Playlist"},
                                               {"id": "C-mixer", "domain": "C", "name": "Mixer"}], ["id", "domain", "name"])
        stub = t.tmp / "LYNX"
        stub.write_text(
            "#!/usr/bin/env python3\n"
            "import os, sys, base64\n"
            "a = sys.argv; out = a[a.index('--windowshots') + 2]; lang = a[a.index('--lang') + 1]\n"
            "os.makedirs(out, exist_ok=True)\n"
            "png = base64.b64decode('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==')\n"
            "for w in ('playlist', 'mixer'): open(os.path.join(out, w + '.png'), 'wb').write(png)\n"
            "rows = []\n"
            "if lang == 'de': rows = [('mixer', 'Mixer/Insert 1/name', 'ellipsized', 'Lautstärkeregler', 80, 52), ('mixer', 'Mixer/Insert 2/name', 'ellipsized', 'Lautstärkeregler', 80, 52)]\n"
            "if lang == 'ru': rows = [('playlist', 'Playlist/toolbar/snap', 'shrunk', 'Привязка к сетке', 96, 60)] * 2\n"
            "with open(os.environ['LYNX_TEXTFIT_LOG'], 'w') as f:\n"
            "    f.write('window\\tcomponent\\tlang\\tkind\\ttext\\tneeded_px\\tavailable_px\\n')\n"
            "    for r in rows: f.write('\\t'.join(map(str, (r[0], r[1], lang) + r[2:])) + '\\n')\n")
        stub.chmod(0o755)
        out = t.tmp / "fit"
        langs = ["en", "de", "ru"]
        for l in langs:
            rc, _ = run_app(stub, "-", l, out / "runs" / l / "none", 1.0, 30, False)
            t.check(rc == 0, f"stub run {l}")
        res = analyse(read_logs([out / "runs"]), langs)
        t.check(res["languages"]["de"]["cuts"] == 2 and res["languages"]["ru"]["cuts"] == 1, "distinct cuts per language (duplicates folded)")
        t.check(res["languages"]["en"]["score"] == 10 and res["languages"]["de"]["score"] == 8, "language scores")
        t.check(res["windows"]["mixer"]["cuts"] == 2 and res["windows"]["playlist"]["score"] == 8, "window roll-up")
        t.check(res["worst"][0]["deficit"] == 36.0, f"worst case first ({res['worst'][0]['deficit']})")
        os.environ["AUDIT_BUILD"] = "selftest"
        write_outputs(res, out, root, "selftest", "2026-12-06", True)
        contact_sheet(res, out, out / "runs")
        t.check((root / "evidence/C/C-mixer/textfit.json").exists(), "C card evidence by window id")
        t.check((root / "evidence/K/K-lang-de/textfit.json").exists(), "K-lang evidence")
        t.check((out / "worst.html").exists(), "worst.html written")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--app", help="LYNX binary (run mode; default $AUDIT_BIN_DIR/LYNX)")
    ap.add_argument("--projects", default="-", help="comma-separated projects ('-' = the empty start project)")
    ap.add_argument("--langs", default="all")
    ap.add_argument("--scale", type=float, default=1.0)
    ap.add_argument("--timeout", type=int, default=600)
    ap.add_argument("--xvfb", action="store_true", help="wrap each run in xvfb-run when there is no DISPLAY")
    ap.add_argument("--logs", nargs="*", help="parse these logs / folders instead of running")
    ap.add_argument("--out", help="output folder (default evidence/K/_shared/textfit-<build>)")
    ap.add_argument("--card-lines", action="store_true")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    root = Path(a.root)
    # the build of the numbers is the LYNX binary's (<binary>.commit), not this checkout's: resolve the binary first
    app_bin = Path(a.app) if a.app else (None if a.logs else al.find_binary("LYNX"))
    build, date = al.git_build(binary=str(app_bin) if app_bin else None), al.today()
    out = Path(a.out) if a.out else root / "evidence" / "K" / "_shared" / f"textfit-{build}"
    langs = LANGS if a.langs == "all" else a.langs.split(",")
    if a.logs:
        rows = read_logs([Path(p) for p in a.logs])
        shots = Path(a.logs[0]) if Path(a.logs[0]).is_dir() else None
    else:
        app = Path(a.app) if a.app else al.find_binary("LYNX")
        if not app or not app.exists():
            ap.error("no LYNX binary (--app or $AUDIT_BIN_DIR)")
        for l in langs:
            for i, p in enumerate(a.projects.split(",")):
                d = out / "runs" / l / (Path(p).stem if p != "-" else "empty")
                rc, log = run_app(app, p, l, d, a.scale, a.timeout, a.xvfb)
                print(f"{l:8} {p}: rc={rc} {'log' if log.exists() else 'NO LOG'}")
        rows = read_logs([out / "runs"])
        shots = out / "runs"
    res = analyse(rows, langs)
    write_outputs(res, out, root, build, date, a.card_lines, a.scale or 1.0)
    contact_sheet(res, out, shots)


if __name__ == "__main__":
    main()
