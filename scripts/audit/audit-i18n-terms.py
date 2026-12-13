#!/usr/bin/env python3
"""audit-i18n-terms.py: terminology consistency and English left in, per UI language (protocol K §4.2, round 190wi).

Three counts per language table (resources/i18n/<lang>.txt, read with tools/i18n_keys.py ``table``):
  1. Terminology consistency: for each glossary term (``tools-data/i18n/glossary.tsv``), the table entries whose English
     key contains the term; an entry is consistent when its translation contains the term's preferred translation
     (the glossary's value for the language; when empty, the table's own translation of the bare term, e.g. the entry
     "Piano roll"). Inflected languages are matched on word stems (each word minus its last 2 letters when longer
     than 5). Score: ≥ 99 % → 10, ≥ 97 → 8, ≥ 92 → 6, ≥ 85 → 4, else 2 (K §4.2).
  2. Split terms: keys that differ only in case ("Piano roll" / "Piano Roll") but are translated differently.
  3. English left in (190we i18n_same.py): entries whose translation equals the English key, minus "neutral" keys
     (no 2+ letter words, ≤ 3 characters, all acronyms / units / names). Multi-word non-neutral ones are the count.
     Score: ≤ 20 → 10, ≤ 60 → 8, ≤ 150 → 6, else 4 (K §4.2).
Leads (COMMON §3): a native speaker decides; the lists name every entry.

Glossary TSV: ``term<TAB>lang<TAB>preferred<TAB>fl_official<TAB>note`` — lang "*" = every language (preferred taken from
the table), a language row overrides it (e.g. FL's official German term).

Outputs: ``evidence/K/K-lang-<code>/i18n-terms.json`` per language (+ offender lists) and
``evidence/K/_shared/i18n-terms-<build>.json`` (all languages); ``--card-lines`` prints each language card's lines.

Usage:
  audit-i18n-terms.py [--repo ~/projetos/lynx] [--langs de,ja] [--glossary file.tsv] [--card-lines] [--show 10]
  audit-i18n-terms.py --selftest
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-i18n-terms.py"
LANGS = "pt-BR es fr de it ru pl tr ja ko zh-Hans zh-Hant id nl".split()
NEUTRAL_WORDS = {"Hz", "kHz", "dB", "ms", "Ctrl", "Alt", "Shift", "FL", "LYNX", "VST", "VST3", "CLAP", "AU", "MIDI", "SHARE",
                 "LV2", "ASIO", "WASAPI", "JACK", "ALSA", "BPM", "LFO", "EQ", "ADSR", "OK", "URL", "ID", "CPU", "RAM", "PDC"}
CJK = {"ja", "ko", "zh-Hans", "zh-Hant"}


def load_table(repo: Path, lang: str) -> dict:
    sys.path.insert(0, str(repo / "tools"))
    from i18n_keys import table  # noqa: E402
    return table(repo / f"resources/i18n/{lang}.txt")


def neutral(k: str) -> bool:
    words = re.findall(r"[A-Za-z]{2,}", k)
    if not words or len(k) <= 3:
        return True
    return all(w.isupper() or w in NEUTRAL_WORDS for w in words)


def english_left(t: dict) -> list[str]:
    return [k for k, v in t.items() if v == k and not neutral(k) and len(re.findall(r"[A-Za-z]{2,}", k)) >= 2]


def stems(s: str, lang: str) -> list[str]:
    s = s.lower()
    if lang in CJK:
        return [s]
    out = []
    for w in re.findall(r"\w+", s):
        out.append(w[:-2] if len(w) > 5 and lang in ("ru", "pl", "tr", "de", "nl", "it", "es", "pt-BR", "fr", "id") else w)
    return out


def contains(trans: str, pref: str, lang: str) -> bool:
    low = trans.lower()
    return all(st in low for st in stems(pref, lang)) if pref else False


def read_glossary(path: Path) -> dict:
    """term → {lang or '*': preferred}"""
    g = defaultdict(dict)
    if not path.exists():
        return g
    for r in al.read_tsv(path):
        if r.get("term") and not r["term"].startswith("#"):
            g[r["term"]][r.get("lang") or "*"] = r.get("preferred", "")
    return g


def term_consistency(t: dict, glossary: dict, lang: str) -> tuple[dict, list]:
    per_term, offenders = {}, []
    for term, prefs in glossary.items():
        pref = prefs.get(lang) or t.get(term) or t.get(term[:1].upper() + term[1:]) or ""
        if not pref or pref == term and lang not in ("en",):
            # untranslated by design (FL keeps it in English) or no entry: consistency = entries keeping the English term
            pref = pref or term
        rx = re.compile(r"(?<![A-Za-z])" + re.escape(term) + r"(?![A-Za-z])", re.I)
        n = ok = 0
        for k, v in t.items():
            visible = re.sub(r"^@[^:]{1,60}:\s*", "", k)  # "@context: text" keys: only the text is shown
            if visible.lower() == term.lower() or not rx.search(visible) or not v:
                continue
            n += 1
            if contains(v, pref, lang):
                ok += 1
            else:
                offenders.append({"term": term, "preferred": pref, "key": k, "translation": v})
        if n:
            per_term[term] = {"preferred": pref, "entries": n, "consistent": ok}
    return per_term, offenders


def split_terms(t: dict) -> list:
    by = defaultdict(list)
    for k in t:
        by[k.lower()].append(k)
    out = []
    for low, ks in by.items():
        if len(ks) > 1 and len({t[k] for k in ks}) > 1:
            out.append({k: t[k] for k in ks})
    return out


def run_lang(repo, root, lang, glossary, show, card, build, date, write=True) -> dict:
    t = load_table(repo, lang)
    per_term, off = term_consistency(t, glossary, lang)
    n = sum(v["entries"] for v in per_term.values())
    ok = sum(v["consistent"] for v in per_term.values())
    share = ok / n if n else 1.0
    eng = english_left(t)
    splits = split_terms(t)
    res = {"lang": lang, "entries": len(t), "term_entries": n, "term_consistent": ok, "consistency": round(share, 4),
           "score_terms": al.score_from_thresholds(share, 0.99, 0.97, 0.92, 0.85, True),
           "english_left": len(eng), "same_as_english_all": sum(1 for k, v in t.items() if v == k),
           "score_english_left": max(4, al.score_from_thresholds(len(eng), 20, 60, 150, None)),
           "split_terms": len(splits), "per_term": per_term, "tool": TOOL, "build": build, "date": date}
    print(f"{lang:8} entries {len(t):5}  terms {100 * share:5.1f} % of {n:4} (score {res['score_terms']})  "
          f"english-left {len(eng):4} (score {res['score_english_left']})  split keys {len(splits)}")
    for o in off[:show]:
        print(f"           {o['term']!r}: {o['key'][:50]!r} -> {o['translation'][:50]!r} (pref {o['preferred']!r})")
    if write:
        d = al.evidence_dir(f"K-lang-{lang}", root)
        al.write_json(d / "i18n-terms.json", dict(res, offenders=off, english_left_list=eng, splits=splits))
    if card:
        ev = lambda m, v, u: al.evidence_line(al.evidence(m, v, u, TOOL, f"--langs {lang}", build=build, date=date))  # noqa: E731
        print(f"  K-lang-{lang} dim 2: " + ev("terminology consistency", round(100 * share, 1), f"% of {n} entries"))
        print(f"  K-lang-{lang} dim 4: " + ev("multi-word entries equal to English", len(eng), "entries"))
    return res


def selftest() -> None:
    with al.SelfTest("audit-i18n-terms") as t:
        repo = t.tmp / "repo"
        (repo / "tools").mkdir(parents=True)
        (repo / "resources/i18n").mkdir(parents=True)
        (repo / "tools/i18n_keys.py").write_text(
            "import pathlib, re\n"
            "def table(path):\n"
            "    e = {}\n"
            "    for l in pathlib.Path(path).read_text(encoding='utf-8').split('\\n'):\n"
            "        m = re.match(r'^\"(.*)\"\\s*=\\s*\"(.*)\"$', l.strip())\n"
            "        if m: e[m.group(1)] = m.group(2)\n"
            "    return e\n")
        (repo / "resources/i18n/de.txt").write_text("\n".join([
            '"Piano roll" = "Piano Roll"', '"Piano Roll" = "Pianorolle"', '"Open the piano roll" = "Piano Roll öffnen"',
            '"Piano roll tools" = "Pianorollen-Werkzeuge"', '"Clear the piano roll" = "Klavierrolle leeren"', '"@piano roll tools: Glue" = "Verbinden"',
            '"Show the mixer" = "Show the mixer"', '"Volume" = "Lautstärke"', '"VST3 MIDI" = "VST3 MIDI"', '"Hz" = "Hz"']) + "\n")
        g = t.tmp / "glossary.tsv"
        al.write_tsv(g, [{"term": "Piano roll", "lang": "*", "preferred": "", "fl_official": "", "note": ""}],
                     ["term", "lang", "preferred", "fl_official", "note"])
        sys.modules.pop("i18n_keys", None)
        res = run_lang(repo, t.tmp / "audit", "de", read_glossary(g), 5, True, "selftest", "2026-12-06")
        t.check(res["term_entries"] == 3 and res["term_consistent"] == 2, f"2 of 3 consistent ({res['term_consistent']}/{res['term_entries']})")
        t.check(res["split_terms"] == 1, "Piano roll / Piano Roll split found")
        t.check(res["english_left"] == 1, f"one multi-word English entry ({res['english_left']})")
        t.check(res["score_terms"] == 2 and res["score_english_left"] == 10, "scores")
        t.check((t.tmp / "audit/evidence/K/K-lang-de/i18n-terms.json").exists(), "evidence written")
        t.check(contains("Пианоролла открыта", "Пианоролл", "ru"), "stem match (ru)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=str(al.REPO))
    ap.add_argument("--langs", default=",".join(LANGS))
    ap.add_argument("--glossary", default=str(al.TOOLS_DATA / "i18n" / "glossary.tsv"))
    ap.add_argument("--show", type=int, default=0, help="print N offenders per language")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--no-write", action="store_true")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    repo, root = Path(a.repo), Path(a.root)
    glossary = read_glossary(Path(a.glossary))
    if not glossary:
        print(f"no glossary at {a.glossary}: terminology skipped", file=sys.stderr)
    build, date = al.git_build(repo), al.today()
    allres = [run_lang(repo, root, l, glossary, a.show, a.card_lines, build, date, not a.no_write) for l in a.langs.split(",")]
    if not a.no_write:
        d = root / "evidence" / "K" / "_shared"
        al.write_json(d / f"i18n-terms-{build}.json", {"tool": TOOL, "build": build, "date": date,
                                                        "languages": [{k: v for k, v in r.items() if k != "per_term"} for r in allres]})
        print(f"-> {d / ('i18n-terms-' + build + '.json')}")


if __name__ == "__main__":
    main()
