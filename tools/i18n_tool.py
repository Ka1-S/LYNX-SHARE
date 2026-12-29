# Translation workflow helper for resources/i18n/<lang>.txt (JUCE LocalisedStrings tables).
# English is the source language; resources/i18n/pt-BR.txt is the reference table: every key it has must
# exist in every other language file.
#
# Usage (from the repository root):
#   python3 tools/i18n_tool.py status                      coverage of every language
#   python3 tools/i18n_tool.py export <lang> <dir> [N]     writes the keys <lang> still lacks to <dir>/src-NN.txt
#                                                          (N keys per chunk, default 400), with the pt-BR text as
#                                                          a hint; translate into <dir>/out-NN.txt
#   python3 tools/i18n_tool.py check <lang> <dir>          validates <dir>/out-*.txt (placeholders, escapes...)
#   python3 tools/i18n_tool.py merge <lang> <dir>          merges <dir>/out-*.txt into resources/i18n/<lang>.txt
#   python3 tools/i18n_tool.py lint <lang>                 validates resources/i18n/<lang>.txt itself
#   python3 tools/i18n_tool.py pending                     rewrites resources/i18n/pending.keys with the pt-BR keys
#                                                          some other table still lacks (the tests accept those)
#   python3 tools/i18n_tool.py lint all                    lint of every language (CI)
#   python3 tools/i18n_tool.py terms [--baseline F] [--update-baseline] [--show N] [--langs de,ja] [--selftest]
#                                                          terminology (resources/i18n/GLOSSARY.tsv) and English left
#                                                          in, per language; fails when a language gets worse than
#                                                          the committed baseline (resources/i18n/terms-baseline.tsv)
#
# Output chunk format: one line per string, exactly like the tables:  "English text" = "Translation"
# (escapes \n \t \" \\; keep {0} {1}... placeholders, % signs, and leading/trailing spaces and punctuation).
import pathlib, re, sys

root = pathlib.Path(__file__).resolve().parent.parent
i18n = root / "resources/i18n"
sys.path.insert(0, str(root / "tools"))
from i18n_keys import unescape, escape, table  # noqa: E402

# id, file header "language:" name, JUCE "countries:" codes
LANGUAGES = {
    "pt-BR": ("Português (Brasil)", "br"),
    "es": ("Español", "es mx ar co cl pe ve"),
    "fr": ("Français", "fr be ch ca lu"),
    "de": ("Deutsch", "de at ch li lu"),
    "it": ("Italiano", "it ch sm"),
    "ru": ("Русский", "ru by kz"),
    "pl": ("Polski", "pl"),
    "tr": ("Türkçe", "tr"),
    "ja": ("日本語", "jp"),
    "ko": ("한국어", "kr"),
    "zh-Hans": ("简体中文", "cn sg"),
    "zh-Hant": ("繁體中文", "tw hk mo"),
    "id": ("Bahasa Indonesia", "id"),
    "nl": ("Nederlands", "nl be"),
}

PAIR = re.compile(r'^"((?:[^"\\]|\\.)*)"\s*=\s*"((?:[^"\\]|\\.)*)"\s*$')


def reference():
    return table(i18n / "pt-BR.txt")


def placeholders(s):
    return sorted(re.findall(r"\{\d\}", s))


def problems(english, text):
    """Reasons a translation is not acceptable (empty list = fine)."""
    out = []
    if not text.strip():
        out.append("empty")
    if placeholders(english) != placeholders(text):
        out.append("placeholders differ")
    if english.count("\n") != text.count("\n"):
        out.append("line breaks differ")
    if english.count("\t") != text.count("\t"):
        out.append("tabs differ")
    if english.count("%") != text.count("%"):
        out.append("% signs differ")
    mice = lambda t: sorted(re.findall(r"\[(?:LMB|2xLMB|RMB|MMB|Wheel)\]", t))
    if mice(english) != mice(text):
        out.append("[LMB]/[RMB]/[Wheel] mouse tokens differ (keep them in English)")
    if english[:1] == " " and text[:1] != " ":
        out.append("leading space lost")
    if english[-1:] == " " and text[-1:] != " ":
        out.append("trailing space lost")
    if english.endswith("...") and not (text.endswith("...") or text.endswith("…")):
        out.append("trailing ... lost")
    # QUEUE-0.1.37 Q81 (round 194t): a value starting with "@" shows a context key as text ("@color after change: New" in
    # 0.1.32 to 0.1.34); trc() strips the "@context: " part only from the key itself
    if text.startswith("@"):
        out.append('value starts with "@" (a context key shown as text)')
    return out


def read_chunks(folder):
    entries, bad = {}, []
    for path in sorted(pathlib.Path(folder).glob("out-*.txt")):
        for n, line in enumerate(path.read_text(encoding="utf-8").split("\n"), 1):
            s = line.strip()
            if not s or s.startswith("#"):
                continue
            m = PAIR.match(s)
            if not m:
                bad.append(f"{path.name}:{n}: not a \"key\" = \"value\" line: {s[:80]}")
                continue
            entries[unescape(m.group(1))] = unescape(m.group(2))
    return entries, bad


def cmd_status():
    ref = reference()
    for lang in LANGUAGES:
        path = i18n / f"{lang}.txt"
        t = table(path) if path.exists() else {}
        have = sum(1 for k in ref if t.get(k))
        print(f"{lang:8} {have:5}/{len(ref)}")


def cmd_export(lang, folder, size=400):
    ref = reference()
    path = i18n / f"{lang}.txt"
    t = table(path) if path.exists() else {}
    todo = [k for k in ref if not t.get(k)]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for i in range(0, len(todo), size):
        lines = [f"# chunk {i // size + 1:02}: translate each \"English\" into {LANGUAGES[lang][0]} ({lang});",
                 "# the '# pt-BR:' line is the Brazilian Portuguese translation, only as a hint for the meaning.", ""]
        for k in todo[i:i + size]:
            lines.append(f"# pt-BR: {escape(ref[k])}")
            lines.append(f'"{escape(k)}" = ""')
        (folder / f"src-{i // size + 1:02}.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{len(todo)} keys -> {(len(todo) + size - 1) // size} chunk(s) in {folder}")


def cmd_check(lang, folder):
    ref = reference()
    entries, bad = read_chunks(folder)
    for b in bad:
        print(b)
    count = 0
    for k, v in entries.items():
        if k not in ref:
            print(f"unknown key (typo in the English?): \"{escape(k)[:90]}\"")
            count += 1
            continue
        for p in problems(k, v):
            print(f"{p}: \"{escape(k)[:90]}\"")
            count += 1
    path = i18n / f"{lang}.txt"
    t = table(path) if path.exists() else {}
    missing = [k for k in ref if not entries.get(k) and not t.get(k)]
    print(f"{lang}: {len(entries)} translated in chunks, {len(missing)} still missing, {count + len(bad)} problem(s)")
    return count + len(bad)


def cmd_merge(lang, folder):
    ref = reference()
    path = i18n / f"{lang}.txt"
    current = table(path) if path.exists() else {}
    entries, _ = read_chunks(folder) if folder else ({}, [])
    merged = {k: v for k, v in current.items()}
    merged.update({k: v for k, v in entries.items() if k in ref and not problems(k, v)})
    name, countries = LANGUAGES[lang]
    out = [f"language: {name}", f"countries: {countries}", "",
           f"# LYNX interface in {name} (JUCE LocalisedStrings format).",
           "# One line per string: \"English text\" = \"Translation\"  (escapes: \\n \\t \\\" \\\\)",
           "# Every key of pt-BR.txt must be here; terms: docs/i18n/" + lang + "-glossary.md; how to help: docs/i18n/README.md",
           "# After editing, run: python3 tools/make_i18n.py  (embeds the tables in src/ui/I18nData.h)"]
    # same order and sections as pt-BR.txt
    for line in (i18n / "pt-BR.txt").read_text(encoding="utf-8").split("\n"):
        s = line.strip()
        if s.startswith("# ---"):
            out += ["", s]
            continue
        m = PAIR.match(s)
        if m:
            k = unescape(m.group(1))
            if merged.get(k):
                out.append(f'"{escape(k)}" = "{escape(merged[k])}"')
    # entries this language has beyond pt-BR (kept, at the end)
    extra = [k for k in merged if k not in ref and merged[k]]
    if extra:
        out += ["", "# --- Not in pt-BR.txt (yet)"] + [f'"{escape(k)}" = "{escape(merged[k])}"' for k in extra]
    path.write_text("\n".join(out) + "\n", encoding="utf-8")
    have = sum(1 for k in ref if merged.get(k))
    print(f"{path.name}: {have}/{len(ref)} keys")


def cmd_lint(lang):
    ref = reference()
    t = table(i18n / f"{lang}.txt")
    n = 0
    for k, v in t.items():
        for p in problems(k, v):
            print(f"{p}: \"{escape(k)[:90]}\"")
            n += 1
    missing = [k for k in ref if not t.get(k)]
    print(f"{lang}: {len(t)} entries, {len(missing)} missing, {n} problem(s)")
    return n


def cmd_pending():
    ref = reference()
    path = i18n / "pending.keys"
    head = [l for l in path.read_text(encoding="utf-8").split("\n") if l.startswith("#")] if path.exists() else []
    lacking = []
    for lang in LANGUAGES:
        p = i18n / f"{lang}.txt"
        if lang == "pt-BR" or not p.exists():
            continue
        t = table(p)
        lacking += [k for k in ref if not t.get(k) and k not in lacking]
    path.write_text("\n".join(head + [f'"{escape(k)}"' for k in lacking]) + "\n", encoding="utf-8")
    print(f"{len(lacking)} pending key(s) in {path.name}")


# --- terms: glossary consistency + English left in (round 190wt) ---------------------------------------------------
# GLOSSARY.tsv columns: term, lang, preferred, note.
#   lang = a table id   the preferred translation of the term in that language; "a | b" lists accepted variants the
#                       language's glossary doc names (e.g. a window's proper name and its generic word in prose)
#   lang = *            the default for every language without its own row (empty preferred = the table's own
#                       translation of the bare term)
#   lang = -            an English context in which the word is NOT this term ("web browser" for Browser): entries
#                       whose English key contains it are not checked
# An entry whose English text contains the term (word match, optional plural "s", case ignored; "@context: " key
# prefixes ignored) is consistent when its translation contains the preferred term or one of its variants.
# Inflected languages are matched on word stems (each word minus its last 2 letters when longer than 5), as the
# audit tool (scripts/audit/audit-i18n-terms.py) does.
STEMMED = {"ru", "pl", "tr", "de", "nl", "it", "es", "pt-BR", "fr", "id"}
NEUTRAL_WORDS = {"Hz", "kHz", "dB", "ms", "Ctrl", "Alt", "Shift", "FL", "LYNX", "VST", "VST3", "CLAP", "AU", "MIDI", "SHARE",
                 "LV2", "ASIO", "WASAPI", "JACK", "ALSA", "BPM", "LFO", "EQ", "ADSR", "OK", "URL", "ID", "CPU", "RAM", "PDC",
                 # integration 190zi: Timeprism's Order values (Live Spectral Time's "Frz > Dly" / "Dly > Frz"), which the engine's
                 # value text shows in English too (core/LiveFxSuite.inc)
                 "Frz", "Dly",
                 # 0.1.35 (owner): the Support window's "GitHub Sponsors" button keeps the service's name in every language
                 "GitHub", "Sponsors"}
GLOSSARY = i18n / "GLOSSARY.tsv"
BASELINE = i18n / "terms-baseline.tsv"


def read_glossary(path):
    """-> {term: {"skip": [phrases], lang or "*": [variants]}} in file order"""
    g = {}
    for n, line in enumerate(pathlib.Path(path).read_text(encoding="utf-8").split("\n"), 1):
        if not line.strip() or line.startswith("#"):
            continue
        cols = (line.split("\t") + ["", "", "", ""])[:4]
        term, lang, pref = cols[0].strip(), cols[1].strip(), cols[2].strip()
        if term == "term" and lang == "lang":
            continue
        if not term or not lang:
            raise SystemExit(f"{path}:{n}: a row needs a term and a lang")
        row = g.setdefault(term, {"skip": []})
        if lang == "-":
            row["skip"].append(pref.lower())
        else:
            row[lang] = [v.strip() for v in pref.split("|") if v.strip()]
    return g


def neutral(k):
    words = re.findall(r"[A-Za-z]{2,}", k)
    if not words or len(k) <= 3:
        return True
    return all(w.isupper() or w in NEUTRAL_WORDS for w in words)


def english_left(t):
    """multi-word, non-neutral entries whose translation is still the English text"""
    return [k for k, v in t.items() if v == k and not neutral(k) and len(re.findall(r"[A-Za-z]{2,}", k)) >= 2]


def fold(s):
    """lower case; Turkish dotted capital I lowers to i + U+0307 in Python: drop the combining dot"""
    return s.lower().replace("\u0307", "")


def has_variant(trans, variant, lang):
    low = fold(trans)
    if lang not in STEMMED:
        return fold(variant) in low
    return all((w[:-2] if len(w) > 5 else w) in low for w in re.findall(r"\w+", fold(variant)))


def term_offenders(t, glossary, lang):
    """-> (entries checked, [(term, key, translation, preferred)])"""
    checked, off = 0, []
    for term, row in glossary.items():
        prefs = row.get(lang) or row.get("*")
        if prefs is None:
            continue
        if not prefs:  # "*" with an empty preferred: the table's own translation of the bare term
            own = t.get(term) or t.get(term[:1].upper() + term[1:]) or term
            prefs = [own]
        rx = re.compile(r"(?<![A-Za-z])" + re.escape(term) + r"(?:s|es)?(?![A-Za-z])", re.I)
        for k, v in t.items():
            visible = re.sub(r"^@[^:]{1,60}:\s*", "", k)
            if not v or not rx.search(visible) or any(s in visible.lower() for s in row["skip"]):
                continue
            checked += 1
            if not any(has_variant(v, p, lang) for p in prefs):
                off.append((term, k, v, prefs[0]))
    return checked, off


def read_baseline(path):
    out = {}
    if pathlib.Path(path).exists():
        for line in pathlib.Path(path).read_text(encoding="utf-8").split("\n"):
            c = line.split("\t")
            if len(c) >= 3 and not line.startswith("#") and c[0] != "lang":
                out[c[0]] = (int(c[1]), int(c[2]))
    return out


def write_baseline(path, counts):
    lines = ["# per language: glossary-term entries that miss the preferred term, multi-word entries left in English.",
             "# `python3 tools/i18n_tool.py terms` fails when a count goes UP; after fixing entries, lower it with",
             "# `python3 tools/i18n_tool.py terms --update-baseline` and commit this file.",
             "lang\tterm_offenders\tenglish_left"]
    lines += [f"{l}\t{o}\t{e}" for l, (o, e) in counts.items()]
    pathlib.Path(path).write_text("\n".join(lines) + "\n", encoding="utf-8")


def terms_report(tables, glossary, baseline, show=0, out=print):
    """-> (counts {lang: (offenders, english_left)}, regressions [str])"""
    counts, worse = {}, []
    for lang, t in tables.items():
        checked, off = term_offenders(t, glossary, lang)
        eng = english_left(t)
        counts[lang] = (len(off), len(eng))
        share = 100.0 * (checked - len(off)) / checked if checked else 100.0
        b = baseline.get(lang)
        note = ""
        if b:
            if len(off) > b[0]:
                worse.append(f"{lang}: {len(off)} term offenders, baseline {b[0]}")
            if len(eng) > b[1]:
                worse.append(f"{lang}: {len(eng)} entries left in English, baseline {b[1]}")
            if (len(off), len(eng)) < b and len(off) <= b[0] and len(eng) <= b[1]:
                note = f"  (better than the baseline {b[0]} / {b[1]}: --update-baseline)"
        out(f"{lang:8} terms {share:5.1f} % of {checked:5} ({len(off):4} off)   english-left {len(eng):4}{note}")
        for term, k, v, p in off[:show]:
            out(f"           {term!r} -> {p!r}: \"{escape(k)[:60]}\" = \"{escape(v)[:60]}\"")
    return counts, worse


def cmd_terms(args):
    def opt(name, default=None):
        return args[args.index(name) + 1] if name in args else default
    if "--selftest" in args:
        return terms_selftest()
    glossary = read_glossary(opt("--glossary", GLOSSARY))
    langs = opt("--langs", ",".join(LANGUAGES)).split(",")
    tables = {l: table(i18n / f"{l}.txt") for l in langs}
    base_path = opt("--baseline", BASELINE)
    counts, worse = terms_report(tables, glossary, read_baseline(base_path), int(opt("--show", 0)))
    if "--update-baseline" in args:
        old = read_baseline(base_path)
        old.update(counts)
        write_baseline(base_path, {l: old[l] for l in LANGUAGES if l in old})
        print(f"baseline written: {base_path}")
        return 0
    for w in worse:
        print("WORSE THAN BASELINE: " + w)
    if worse:
        print("Use the glossary's preferred term (resources/i18n/GLOSSARY.tsv, docs/i18n/<lang>-glossary.md) or translate "
              "the entry; list offenders with --show 20 --langs <lang>.")
    return 1 if worse else 0


def terms_selftest():
    import tempfile
    ok = True

    def check(cond, what):
        nonlocal ok
        print(("PASS " if cond else "FAIL ") + what)
        ok = ok and cond
    d = pathlib.Path(tempfile.mkdtemp(prefix="i18n-terms-selftest-"))
    g = d / "GLOSSARY.tsv"
    g.write_text("term\tlang\tpreferred\tnote\n"
                 "Mixer\tde\tMixer\tproper name\n"
                 "Mixer\tru\tMixer | микшер\tproper name; generic word in prose\n"
                 "Browser\t*\t\ttable's own\n"
                 "Browser\t-\tweb browser\tnot the window\n"
                 "Save as\tja\t名前を付けて保存\t\n", encoding="utf-8")
    gl = read_glossary(g)
    check(gl["Mixer"]["ru"] == ["Mixer", "микшер"] and gl["Browser"]["skip"] == ["web browser"], "glossary rows, variants, skips")
    de = {"Mixer": "Mixer", "Show the mixer": "Mixer anzeigen", "Mixer tracks": "Mischpult-Spuren",
          "Browser": "Browser", "Open in your web browser": "Im Webbrowser öffnen", "Sample browser": "Sample-Browser",
          "Show the mixer window": "Show the mixer window", "Hz": "Hz", "VST3 MIDI": "VST3 MIDI"}
    n, off = term_offenders(de, gl, "de")
    check(n == 6 and [o[1] for o in off] == ["Mixer tracks"], f"de: 6 checked, 1 offender ({n}, {[o[1] for o in off]})")
    check(english_left(de) == ["Show the mixer window"], "english-left: multi-word only, neutral keys excluded")
    ru = {"Mixer": "Mixer", "Mixer level": "Уровень микшера", "Mixer insert": "Инсерт микшеров", "Open the mixer": "Открыть пульт"}
    n, off = term_offenders(ru, gl, "ru")
    check(n == 4 and [o[1] for o in off] == ["Open the mixer"], "ru: variants and stems (микшера / микшеров)")
    ja = {"Save as": "保存形式", "Save as...": "名前を付けて保存..."}
    n, off = term_offenders(ja, gl, "ja")
    check(n == 2 and [o[1] for o in off] == ["Save as"], "ja: bare key checked too")
    check(has_variant("İşaretçiyi sil", "işaretçi", "tr"), "tr: dotted capital İ matches i")
    tables = {"de": de, "ru": ru}
    counts, worse = terms_report(tables, gl, {"de": (1, 1), "ru": (1, 0)}, out=lambda s: None)
    check(counts == {"de": (1, 1), "ru": (1, 0)} and not worse, "equal to the baseline passes")
    counts, worse = terms_report(tables, gl, {"de": (0, 1), "ru": (1, 0)}, out=lambda s: None)
    check(len(worse) == 1 and worse[0].startswith("de:"), "one more offender than the baseline fails")
    write_baseline(d / "b.tsv", counts)
    check(read_baseline(d / "b.tsv") == counts, "baseline round trip")
    import shutil
    shutil.rmtree(d, ignore_errors=True)
    print("terms selftest: " + ("OK" if ok else "FAILED"))
    return 0 if ok else 1


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a:
        print(__doc__ or open(__file__).read().split("import")[0])
    elif a[0] == "status":
        cmd_status()
    elif a[0] == "export":
        cmd_export(a[1], a[2], int(a[3]) if len(a) > 3 else 400)
    elif a[0] == "check":
        sys.exit(1 if cmd_check(a[1], a[2]) else 0)
    elif a[0] == "merge":
        cmd_merge(a[1], a[2] if len(a) > 2 else None)
    elif a[0] == "pending":
        cmd_pending()
    elif a[0] == "lint":
        langs = list(LANGUAGES) if a[1] == "all" else [a[1]]
        bad = sum(cmd_lint(l) for l in langs)
        if a[1] == "all":  # (Q81: the English display table too: no value may start with "@")
            shown = [k for k, v in table(i18n / "en" / "display.txt").items() if v.startswith("@")]
            for k in shown:
                print(f'en/display.txt: value starts with "@": "{escape(k)[:90]}"')
            bad += len(shown)
        sys.exit(1 if bad else 0)
    elif a[0] == "terms":
        sys.exit(cmd_terms(a[1:]))
    else:
        sys.exit(f"unknown command: {a[0]}")
