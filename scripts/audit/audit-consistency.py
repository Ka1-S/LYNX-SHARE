#!/usr/bin/env python3
"""audit-consistency.py: the design-system consistency counts of protocol K §4.4 (round 190wi).

Turns round 190wd's static findings C1–C17 (/mnt/e/lynx-work/audit035_190wd/draft-static.md) into counted metrics that
are re-run every release over ``src/`` (.cpp / .h / .inc). Each metric has a target; K-consistency's dimension 1 score:
every count at its target → 10, ≥ 80 % of the counts at target → 8, ≥ 50 % → 6, else 4 (K §4.4). The counts are greps:
leads, not verdicts (COMMON §3). FL-exact exceptions (plugin looks copied from FL) go in ``--exceptions`` (a TSV of
``metric<TAB>file`` pairs) and are listed, not counted.

Metrics (id, what, target):
  C1   accent-family colours copied into members / setters (stale after a live theme change, #454)        0
  C2   distinct clip / overload reds (red literals on clip / overload / meter lines + colour::meterClip)  1
  C3   fixed reds acting as accent (skin::colour::crimson uses + the ChannelSettings hover/edge pair)     0
  C5   menu toggles that reword instead of ticking (#429: "Mute"/"Unmute" pairs …)                        0
  C6   inline "\\t<key>" shortcut captions (go stale after a remap)                                        0
  C7   tooltip key formats in use ("(Ctrl+X)", "[Ctrl+X]", " - Ctrl+X")                                   1
  C8   files with fades / blinks / animators that never read Settings › Animations (motion::enabled)     0
  C9   distinct fade / animation durations in ms literals                                                  ≤ 4
  C10  distinct accent alphas (accent.withAlpha (x))                                                      ≤ 4
  C12  font-size literals that bypass Text size (font (12), FontOptions (12.0f) …)                         0
  C13  fonts made directly with juce::FontOptions / juce::Font outside ui/Theme.cpp                       0
  C14  UK spellings in user-facing strings (tr / TR_NOOP: colour, quantise, normalise, randomise …)      0
  C15  distinct disabled alphas (withAlpha on lines that test isEnabled / disabled)                       1
  C17  Clip-launch rack variation menu without key captions (RackEditor variation items lacking a caption) 0
C4 (record red), C11 (hover rule) and C16 (element heights) need a person: listed as "manual" with 190wd's note.

Output: ``evidence/K/K-consistency/consistency-<build>.json`` (+ ``consistency-latest.json``); ``--prev <json>`` adds
the trend; ``--card-lines`` prints the dimension 1 line.

Usage:
  audit-consistency.py [--repo ~/projetos/lynx] [--prev old.json] [--card-lines] [--files]   (--files: top files per metric)
  audit-consistency.py --selftest
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-consistency.py"
ITEM = "K-consistency"


def red(hexrgb: str) -> bool:
    r, g, b = int(hexrgb[0:2], 16), int(hexrgb[2:4], 16), int(hexrgb[4:6], 16)
    return r >= 0xb0 and g <= 0x60 and b <= 0x60


def load_sources(repo: Path) -> dict:
    out = {}
    for p in sorted((repo / "src").rglob("*")):
        if p.suffix in (".cpp", ".h", ".inc") and p.is_file():
            try:
                out[str(p.relative_to(repo))] = p.read_text(encoding="utf-8", errors="replace")
            except OSError:
                pass
    return out


def count_re(src: dict, pattern: str, flags=0, skip=None) -> tuple[int, Counter]:
    rx = re.compile(pattern, flags)
    per = Counter()
    for f, text in src.items():
        if skip and re.search(skip, f):
            continue
        n = len(rx.findall(text))
        if n:
            per[f] += n
    return sum(per.values()), per


def distinct_re(src: dict, pattern: str, line_filter: str | None = None, value_filter=None) -> tuple[set, Counter]:
    rx = re.compile(pattern)
    lf = re.compile(line_filter) if line_filter else None
    vals, per = set(), Counter()
    for f, text in src.items():
        for line in text.splitlines():
            if lf and not lf.search(line):
                continue
            for m in rx.finditer(line):
                v = m.group(1)
                if value_filter and not value_filter(v):
                    continue
                vals.add(v.lower())
                per[f] += 1
    return vals, per


def norm_alpha(v: str) -> str:
    try:
        return f"{float(v.rstrip('fF')):g}"
    except ValueError:
        return v


def strip_comments(text: str) -> str:
    """// line comments and /* */ blocks blanked (strings kept; a '//' inside a string literal is rare in these files)."""
    text = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)
    return re.sub(r'^((?:[^"/\n]|"(?:[^"\\\n]|\\.)*"|/(?!/))*)//[^\n]*', r"\1", text, flags=re.M)


def load_exceptions(path: Path | None) -> list[tuple[str, str, str]]:
    """metric<TAB>file regex<TAB>reason lines (# comments): listed, not counted (round 190zg-c)."""
    out = []
    if path and path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.strip() and not line.startswith("#"):
                parts = line.split("\t")
                if len(parts) >= 2:
                    out.append((parts[0].strip(), parts[1].strip(), parts[2].strip() if len(parts) > 2 else ""))
    return out


# test-only sources (self-test checks, shot tools): no user-facing colour (round 190zg-c)
TEST_SRC = re.compile(r"src/(?:\w*Check\w*|\w*Shot\w*|\w*Selftest\w*)\.(?:inc|cpp|h)$")


def measure(src: dict, exceptions: list | None = None) -> list[dict]:
    m = []
    exceptions = exceptions or []

    def except_for(mid: str, files: dict) -> dict:
        rx = [re.compile(f) for x, f, _ in exceptions if x == mid]
        return {f: t for f, t in files.items() if not any(r.search(f) for r in rx)}

    ui_src = {f: t for f, t in src.items() if not TEST_SRC.search(f)}
    code_src = {f: strip_comments(t) for f, t in ui_src.items()}
    ui_code = code_src

    def add(mid, title, value, target, per, detail="", op="<="):
        at = value <= target if op == "<=" else value == target
        m.append({"id": mid, "title": title, "value": value, "target": target, "at_target": at, "detail": detail,
                  "files": per.most_common(6)})

    # round 190zg-c: IconButton's colour setters keep a colour ROLE since issue #454 (round 190wm: Icons.cpp stores
    # theme::LiveColour::of (c)), so a live accent change reaches them: those setters are not copies. Any other setter is.
    icons = src.get("src/ui/Icons.cpp", "")
    keeping = set(re.findall(r"void IconButton::(set\w*Colour\w*)\s*\(juce::Colour \w+\)\s*\{\s*\w+\s*=\s*theme::LiveColour::of", icons))
    setter = r"set(?:On|Icon|Text|Off)\w*Colour\w*"
    if keeping:
        setter = r"(?!(?:" + "|".join(sorted(keeping)) + r")\b)" + setter
    n, per = count_re(ui_src, r"\." + setter + r"\s*\([^;\n]*colour::accent", skip=r"ui/Theme(Settings)?\.cpp$")
    n2, per2 = count_re(ui_src, r"\b\w+(?:Colour|colour_)\s*=\s*(?:lynx::)?(?:theme::)?colour::accent\w*\s*[;,)]")
    add("C1", "accent colours copied into members / setters", n + n2, 0, per + per2,
        f"role-keeping setters not counted: {', '.join(sorted(keeping))}" if keeping else "")

    # (round 190zg-c: code only, not comments; "\bover\b", so "accentHover" is no clip line)
    vals, per = distinct_re(except_for("C2", code_src), r"0x[fF]{2}([0-9a-fA-F]{6})\b", r"[Cc]lip|[Oo]verload|\b[Oo]ver\b|meterClip", red)
    vals2, per2 = distinct_re(except_for("C2", code_src), r"Colour\s*\(\s*0x[fF]{2}([0-9a-fA-F]{6})", r"[Cc]lip|[Oo]verload", red)
    allv = sorted(vals | vals2)
    add("C2", "distinct clip / overload reds", len(allv), 1, per + per2, ", ".join(allv[:12]))

    # round 190zg-c: skin::colour::crimson is the accent's ROLE since issue #454 / round 190yn (PluginSkin.h:
    # LiveColour::ofRole (Role::accent, ...)): it follows the theme, so its uses are the accent, not a fixed red
    skin = src.get("src/ui/PluginSkin.h", "")
    crimson_is_role = re.search(r"crimson\s*=\s*theme::LiveColour::ofRole\s*\(\s*theme::LiveColour::Role::accent", skin) is not None
    n, per = (0, Counter()) if crimson_is_role else count_re(ui_code, r"\bcrimson\b")
    n2, per2 = count_re(ui_code, r"0x[fF]{2}(?:6e252b|8a2d33)\b", re.I)
    add("C3", "fixed reds acting as accent", n + n2, 0, per + per2, "crimson = the accent role (190yn)" if crimson_is_role else "")

    # round 190zg-c: a menu ITEM (addItem) whose two texts are a state and its negation (Mute / Unmute, Fold / Unfold,
    # Show / Hide, Add to / Remove from, Enable / Disable): #429's rule wants one name + a tick there. Buttons, tooltips,
    # hints and titles that change with a state are not menu toggles, and an action pair where the second text only
    # names more targets ("Unfreeze" / "Unfreeze selected channels") is no rewording
    pairs = [("un", ""), ("show", "hide"), ("add to", "remove from"), ("enable", "disable"), ("fold", "unfold")]

    def negation(a: str, b: str) -> bool:
        a, b = a.lower().strip(), b.lower().strip()
        for x, y in ((a, b), (b, a)):
            if x.startswith("un") and x[2:].split(" ")[0] == y.split(" ")[0] and x[2:].split(" ")[1:] == y.split(" ")[1:]:
                return True
            for p1, p2 in pairs[1:]:
                if x.startswith(p1) and y.startswith(p2) and x[len(p1):].strip() == y[len(p2):].strip():
                    return True
        return False

    toggle = re.compile(r'addItem\s*\(\s*\(?\s*[^;?]*?\?\s*(?:tr|TRANS|trc)\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\)\s*:\s*(?:tr|TRANS|trc)\s*\(\s*"((?:[^"\\]|\\.)*)"', re.S)
    per, listed = Counter(), Counter()
    exc = [re.compile(f) for x, f, _ in exceptions if x == "C5"]
    for f, text in code_src.items():
        for mt in toggle.finditer(text):
            a, b = (re.sub(r"^@[^:]*:\s*", "", t) for t in (mt.group(1), mt.group(2)))
            if negation(a, b):
                (listed if any(r.search(f) for r in exc) else per)[f] += 1
    add("C5", "menu toggles reworded (one name + tick rule, #429)", sum(per.values()), 0, per,
        f"exceptions (Live-exact wording) {sum(listed.values())}: " + ", ".join(f"{k} {v}" for k, v in listed.items()) if listed else "")

    keys = r"(?:Ctrl|Alt|Shift|Cmd|Del|Delete|Ins|Insert|F[0-9]{1,2}|Enter|Esc|Tab|Space|Home|End|PgUp|PgDn|Backspace)"
    # (round 191i, K-consistency ea7f32: code only, as C12: comments that show the format ("\\tCtrl+Q") and the self-test
    # checks that compare a menu row with the caption it must show are no captions; exceptions = keys a plugin face handles
    # itself, which the key map does not hold)
    n, per = count_re(except_for("C6", code_src), r'"[^"\n]*\\t' + keys + r'[^"\n]*"')
    add("C6", 'inline "\\t<key>" shortcut captions', n, 0, per)

    fmts = Counter()
    for f, text in src.items():
        for tip in re.findall(r'setTooltip\s*\(([^;]*)\)\s*;', text):
            if re.search(r"\((?:Ctrl|Alt|Shift|Cmd)\+", tip):
                fmts["(Ctrl+X)"] += 1
            if re.search(r"\[(?:Ctrl|Alt|Shift|Cmd)\+", tip):
                fmts["[Ctrl+X]"] += 1
            if re.search(r" [-–] (?:Ctrl|Alt|Shift|Cmd)\+", tip):
                fmts["- Ctrl+X"] += 1
    add("C7", "tooltip key formats in use", len(fmts), 1, Counter(), ", ".join(f"{k} {v}" for k, v in fmts.items()))

    # (round 190zg-c: interface motion only. An audio fade's fields (a clip's fadeIn / fadeOut, Settings' fade length) are
    # sound, and a blink (record, MIDI activity, a launch waiting) is a live status indicator, which keeps its rate as FL's
    # and Live's do (ui/Motion.h): neither is motion that Settings › Animations turns off)
    anim = re.compile(r"ComponentAnimator|fadeOutComponent|fadeInComponent|animateComponent|(?<![.\w])fade(?:Alpha|Ms|Start)\w*|\bsetAlpha\s*\(\s*(?:fade|alpha|t|u|f)\b")
    timer = re.compile(r"startTimer(?:Hz)?\s*\(|VBlankAttachment|getMillisecondCounter")
    per = Counter()
    for f, text in src.items():
        if not re.match(r"src/(ui/|Main\.cpp)", f):
            continue
        text = strip_comments(text)
        if anim.search(text) and timer.search(text) and "motion::enabled" not in text and "Animations" not in text and "splashStill" not in text:
            per[f] = len(anim.findall(text))
    add("C8", "files animating without reading Settings › Animations", len(per), 0, per)

    ui = {f: t for f, t in src.items() if re.match(r"src/(ui/|Main\.cpp)", f)}
    vals, per = distinct_re(ui, r"(?:[Ff]ade|[Aa]nimat|[Bb]link)\w*(?:Ms|Millis|Duration)\w*\s*=\s*([0-9]+)")
    vals2, per2 = distinct_re(ui, r"(?:fadeOutComponent|animateComponent)\s*\([^;]*?,\s*([0-9]{2,4})\s*[,)]")
    allv = sorted(vals | vals2, key=lambda s: int(s))
    add("C9", "distinct fade / animation durations (ms)", len(allv), 4, per + per2, ", ".join(allv))

    # round 190zg-c: theme::alpha is the accent-alpha scale (ui/Theme.h); literals are what bypasses it. 0 (the
    # transparent end of a gradient) is no tint and not counted; plugin faces (FL-exact art) are exceptions
    scale = re.findall(r"\b(\w+)\s*=\s*([0-9.]+)f", re.search(r"namespace alpha\s*\{\s*namespace base\s*\{(.*?)\}", src.get("src/ui/Theme.h", ""), re.S).group(1)) \
        if re.search(r"namespace alpha\s*\{\s*namespace base", src.get("src/ui/Theme.h", "")) else []
    vals, per = distinct_re(except_for("C10", ui_code), r"accent\w*\s*\.withAlpha\s*\(\s*([0-9.]+f?)\s*\)", None, lambda v: float(v.rstrip("fF")) > 0)
    allv = sorted({norm_alpha(v) for v in vals}, key=float)
    add("C10", "distinct accent alphas (literals outside theme::alpha)", len(allv), 4, per,
        (f"scale {len(scale)} steps; " if scale else "") + ", ".join(allv))

    # (round 190zg-c: code only; exceptions = plugin faces, which FL draws at its GUI scaling only: FL has no text size)
    n, per = count_re(except_for("C12", ui_code), r"(?:theme::font|FontOptions|juce::Font|setFont|\bfont)\s*\(\s*[0-9]+(?:\.[0-9]+)?f?\s*[,)]",
                      skip=r"ui/Theme\.(cpp|h)$")
    add("C12", "font-size literals bypassing Text size", n, 0, per)

    n, per = count_re(except_for("C13", ui_code), r"juce::FontOptions\s*[({]", skip=r"ui/Theme\.(cpp|h)$|ui/LynxLookAndFeel")
    add("C13", "fonts made directly (juce::FontOptions)", n, 0, per)

    uk = r"\b(?:[Cc]olou?r(?=s?\b)|[Qq]uantis\w*|[Nn]ormalis\w*|[Rr]andomis\w*|[Oo]ptimis\w*|[Cc]entre\w*|[Ff]avourit\w*|[Bb]ehaviour\w*)"
    per = Counter()
    hits = Counter()
    for f, text in src.items():
        for s in re.findall(r'(?:\btr|TR_NOOP|TRANS)\s*\(\s*"((?:[^"\\]|\\.)*)"', text):
            for w in re.findall(uk, s):
                if re.match(r"[Cc]olor$", w):
                    continue
                if w.lower().startswith("colo") and "colour" not in w.lower():
                    continue
                hits[w.lower()] += 1
                per[f] += 1
    add("C14", "UK spellings in user-facing strings", sum(hits.values()), 0, per,
        ", ".join(f"{k} {v}" for k, v in hits.most_common(8)))

    vals, per = distinct_re(src, r"(?:withAlpha|withMultipliedAlpha|setAlpha)\s*\((?:[^;]*?:\s*)?\s*([0-9.]+f?)\s*\)", r"isEnabled\s*\(\s*\)\s*\?|[Dd]isabled\w*\s*\?|[Dd]isabled[A-Za-z]*Alpha")
    allv = sorted({norm_alpha(v) for v in vals}, key=float)
    add("C15", "distinct disabled alphas", len(allv), 1, per, ", ".join(allv))

    rack = src.get("src/ui/RackEditor.cpp", "").splitlines()
    miss = 0
    for i, line in enumerate(rack):
        if re.search(r'tr\s*\(\s*"(?:Rename|Duplicate|Delete)"\s*\)', line) and "Variation" in " ".join(rack[i:i + 1]) \
                and "\\t" not in line and "shortcutText" not in line:
            miss += 1
    add("C17", "Clip-launch rack menu items without key captions (Rename / Duplicate / Delete)", miss, 0, Counter())

    for mid, title in (("C4", "record red stays red (owner decision)"), ("C11", "one hover rule (custom-painted rows)"),
                       ("C16", "element heights as tokens (tabs, title rows, list rows)")):
        m.append({"id": mid, "title": title, "value": None, "target": None, "at_target": None, "detail": "manual (190wd draft-static.md)", "files": []})
    return m


def score(metrics: list[dict]) -> tuple[int, float]:
    counted = [x for x in metrics if x["at_target"] is not None]
    share = sum(1 for x in counted if x["at_target"]) / len(counted) if counted else 0.0
    return (10 if share >= 0.999 else 8 if share >= 0.8 else 6 if share >= 0.5 else 4), share


def main_run(repo: Path, root: Path, prev: str | None, card: bool, files: bool, write: bool = True,
             exceptions: str | None = None) -> dict:
    src = load_sources(repo)
    exc_path = Path(exceptions) if exceptions else repo / "scripts/audit/consistency-exceptions.tsv"
    metrics = measure(src, load_exceptions(exc_path))
    sc, share = score(metrics)
    build, date = al.git_build(repo), al.today()
    old = {}
    if prev and Path(prev).exists():
        old = {x["id"]: x.get("value") for x in json.loads(Path(prev).read_text())["metrics"]}
    for x in metrics:
        if x["id"] in old:
            x["prev"] = old[x["id"]]
        v = "manual" if x["value"] is None else x["value"]
        tr = f" (was {x['prev']})" if "prev" in x else ""
        mark = "" if x["at_target"] is None else ("ok " if x["at_target"] else "-- ")
        print(f"{mark:3}{x['id']:4} {x['title'][:62]:62} {v!s:>6}{tr}  target {x['target']}  {x['detail'][:70]}")
        if files and x["files"]:
            print("       " + "; ".join(f"{f} {n}" for f, n in x["files"]))
    print(f"at target: {share * 100:.0f} % of the counted metrics -> K-consistency dimension 1 score {sc} (K §4.4)")
    res = {"tool": TOOL, "build": build, "date": date, "machine": al.machine(), "files_scanned": len(src),
           "metrics": metrics, "score": sc, "share_at_target": round(share, 3)}
    if write:
        d = al.evidence_dir(ITEM, root)
        al.write_json(d / f"consistency-{build}.json", res)
        al.write_json(d / "consistency-latest.json", res)
        print(f"-> {d / ('consistency-' + build + '.json')}")
    if card:
        rec = al.evidence("design-system counts at target", round(share * 100), "%", TOOL, "", build=build, date=date,
                          ref=f"{len([x for x in metrics if x['at_target'] is not None])} metrics")
        print("dim 1: " + al.evidence_line(rec) + f" (score {sc}, K §4.4)")
    return res


def selftest() -> None:
    with al.SelfTest("audit-consistency") as t:
        repo = t.tmp / "repo"
        (repo / "src/ui").mkdir(parents=True)
        (repo / "src/ui/A.cpp").write_text(
            'auto clipLamp = juce::Colour (0xffff3b3f);\n'
            'g.setColour (juce::Colour (0xfff2545a)); // accentHover: no clip line (comment only)\n'
            'g.setColour (colour::accent.withAlpha (theme::alpha::wash)); g.setColour (colour::accent.withAlpha (0.0f));\n'
            'auto overload = juce::Colour (0xffe03c3c); // clip lamp\n'
            'm.addItem (1, "Cut\\tCtrl+X");\n'
            'b.setTooltip (tr ("Cut (Ctrl+X)"));\n'
            'b.setTooltip (tr ("Copy [Ctrl+C]"));\n'
            'g.setColour (colour::accent.withAlpha (0.35f)); g.setColour (colour::accent.withAlpha (0.4f));\n'
            'g.setFont (theme::font (12.0f));\n'
            'auto f = juce::FontOptions (11.0f);\n'
            'm.addItem (2, muted ? tr ("Unmute") : tr ("Mute"));\n'
            'auto s = tr ("Quantise the colour");\n'
            'g.setColour (isEnabled() ? c : c.withAlpha (0.4f));\n'
            'int fadeMs = 140; startTimerHz (60); blinkOn = true;\n'
            'b.setOnColour (colour::accent); onColour = colour::accent;\n')
        (repo / "src/ui/B.cpp").write_text('int fadeMs = 110; startTimer (10); if (motion::enabled()) {}\n')
        os.environ["AUDIT_BUILD"] = "selftest"
        res = main_run(repo, t.tmp / "audit", None, True, True)
        v = {x["id"]: x["value"] for x in res["metrics"]}
        t.check(v["C2"] == 2, f"C2 two clip reds ({v['C2']})")
        t.check(v["C6"] == 1, f"C6 one inline caption ({v['C6']})")
        t.check(v["C7"] == 2, f"C7 two tooltip formats ({v['C7']})")
        t.check(v["C10"] == 2, f"C10 two accent alphas ({v['C10']})")
        t.check(v["C12"] >= 1 and v["C13"] == 1, f"C12/C13 fonts ({v['C12']}, {v['C13']})")
        t.check(v["C5"] == 1, f"C5 reworded toggle ({v['C5']})")
        t.check(v["C14"] == 2, f"C14 UK spellings ({v['C14']})")
        t.check(v["C8"] == 1, f"C8 one ungated animating file ({v['C8']})")
        t.check(v["C1"] == 2, f"C1 accent copies ({v['C1']})")
        t.check(v["C9"] == 2 and v["C15"] == 1, f"C9 durations {v['C9']}, C15 disabled alphas {v['C15']}")
        t.check(res["score"] in (4, 6), f"score {res['score']}")
        p = t.tmp / "audit/evidence/K/K-consistency/consistency-latest.json"
        res2 = main_run(repo, t.tmp / "audit", str(p), False, False, write=False)
        t.check(all("prev" in x for x in res2["metrics"] if x["value"] is not None), "trend vs previous JSON")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=str(al.REPO), help="LYNX checkout (default: this one)")
    ap.add_argument("--prev", help="a previous consistency JSON (trend)")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--files", action="store_true", help="print the top files per metric")
    ap.add_argument("--no-write", action="store_true", help="print only")
    ap.add_argument("--exceptions", help="metric<TAB>file regex<TAB>reason TSV (default: scripts/audit/consistency-exceptions.tsv)")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    main_run(Path(a.repo), Path(a.root), a.prev, a.card_lines, a.files, not a.no_write, a.exceptions)


if __name__ == "__main__":
    main()
