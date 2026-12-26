#!/usr/bin/env python3
"""Round 190za: the paint-allocation lint. The paint gate (scripts/paint-gate.sh) measures a frame's instructions; this
lint keeps the cheapest cause of paint drift out before anything is built: a juce::String, Path, Font, glyph layout or
container made inside the paint() of a component that paints in every frame (the views --paintbench measures).

    python3 tools/paint_alloc_lint.py            # check (CI's "Paint allocation lint"): fails on a count that grew
    python3 tools/paint_alloc_lint.py --update   # write the counts of today as the new baseline (after a review)
    python3 tools/paint_alloc_lint.py --list     # every function's counts

Each listed function's own body is read (comments and string literals left out) and its constructions are counted per
kind (KINDS below). The counts of today are in tools/paint_alloc_baseline.json; a function whose count of a kind grows
fails the check. A new construction there should be built once (a member kept for the inputs it was made from, a
static, ui::textcache / ui::paths' kept shapes) instead of at every frame; if it really must be per frame (it changes
with every frame), --update the baseline in the same commit and say why in the message. Callees are not followed: the
lint guards the hot functions' own code; paint-callgrind.sh reports allocation call counts per frame for the rest.
"""
import json, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tools" / "paint_alloc_baseline.json"

# The functions that run in every frame of a --paintbench view (from callgrind of big200 / Thief / Patience: the paint
# functions with the largest inclusive cost, and every function they call per clip, row, strip or key).
# "file": ["Qualified::name", ...]  (every overload of a name is checked, numbered in order of appearance)
HOT = {
    "src/ui/PlaylistComponent.cpp": [
        "PlaylistComponent::paint", "PlaylistComponent::paintBody", "PlaylistComponent::PlayheadCache::paint", "PlaylistComponent::paintOverChildren",
        "PlaylistComponent::paintAudioClip", "PlaylistComponent::paintAutomationClip", "PlaylistComponent::paintClipEnvelope",
        "PlaylistComponent::paintLanes", "PlaylistComponent::paintLaneHeaders", "PlaylistComponent::paintClipLaneHeader",
        "PlaylistComponent::paintLiveClipFrame", "PlaylistComponent::paintLiveClipTitle", "PlaylistComponent::paintLiveGrid",
        "PlaylistComponent::paintLiveLanesCached", "PlaylistComponent::paintLiveEnvelopeLanes", "PlaylistComponent::makeEnvelopeLane",
        "PlaylistComponent::paintStickyTitles", "PlaylistComponent::paintSpacers", "PlaylistComponent::paintOverview",
        "PlaylistComponent::paintPinMarks", "PlaylistComponent::paintSimpleHeaderControls", "PlaylistComponent::paintMutedTracks",
        "PlaylistComponent::paintTrackStateMarks", "PlaylistComponent::paintCornerTags", "PlaylistComponent::paintPlayhead", "PlaylistComponent::paintPlayheadAt",
        "PatternPicker::paint", "paintClipFrame", "paintClipFrameTitle",
    ],
    "src/ui/MixerComponent.cpp": [
        "MixerStrips::paint", "MixerStrips::paintOverChildren", "MixerStrips::paintStripInserts", "MixerStrips::paintMeterLevels",
        "MixerStrips::paintMeterLevel", "MixerStrips::paintNameBars", "MixerStrips::paintPeakValue", "MixerStrips::paintRouting",
    ],
    "src/ui/ChannelRackComponent.cpp": [
        "ChannelRackComponent::paint", "ChannelRackComponent::paintLane", "ChannelRackComponent::paintAutomationButtons",
        "ChannelRackComponent::paintAutomationButton", "ChannelRackComponent::paintKeycap", "ChannelRackComponent::paintStepHit",
    ],
    "src/ui/PianoRollComponent.cpp": ["PianoRollComponent::paint", "PianoRollComponent::paintOverChildren", "PianoRollComponent::paintOverview"],
    "src/ui/Toolbar.cpp": ["SongPositionBar::paint", "TimeDisplay::paint", "TimeDisplay::paintLook", "LoopField::paint", "PerformanceMeter::paint"],
    "src/ui/MainComponent.cpp": ["MainComponent::paint"],
    "src/ui/EditorTools.cpp": ["OverviewBar::paint", "ToolStrip::paint"],
    "src/ui/Workspace.cpp": ["Workspace::paint"],
}

# (name, regex) per kind of construction; matched on the body with comments and string literals blanked
KINDS = [
    ("String", r"\bjuce::String\s*(?:\(|\{|::formatted\b|::fromUTF8\b|::charToString\b|::toHexString\b)|\bjuce::String\s+\w+\s*[=({;]"
               r"|\bString\s*\(|\.toString\s*\(|\bstd::to_string\b|\bstd::string\b"),
    ("String concatenation", r"\"\s*\+|\+\s*\"|<<\s*\"|\+\s*juce::String\b|\+\s*tr\s*\("),
    ("Path", r"\bjuce::Path\b(?!\s*&)(?!\s*\*)|\bPath\s+\w+\s*[;=({]"),
    ("Font", r"\bjuce::Font\s*(?:\(|\{|\s+\w+\s*[=({;])|\bjuce::FontOptions\b|\.withPointHeight\s*\(|\.boldened\s*\(|\.italicised\s*\("),
    ("Text layout", r"\bjuce::(?:GlyphArrangement|TextLayout|AttributedString)\b"),
    ("Image", r"\bjuce::Image\s*(?:\(|\{|\s+\w+\s*[=({;])|\.rescaled\s*\(|\.createCopy\s*\("),
    ("Container", r"\bstd::(?:vector|map|set|unordered_map|unordered_set|deque|list)\s*<|\bjuce::(?:Array|StringArray|OwnedArray|HashMap)\s*[<\s(]"),
    ("Heap", r"\bnew\s+[A-Za-z_]|\bstd::make_(?:unique|shared)\b"),
]


def blank(s: str) -> str:
    """the source with comments, string and character literals replaced by spaces (positions kept; a literal keeps its
    quotes so `"x" + y` still reads as a concatenation)"""
    out, i, n = list(s), 0, len(s)
    while i < n:
        c = s[i]
        if s.startswith("//", i):
            j = s.find("\n", i)
            j = n if j < 0 else j
            out[i:j] = " " * (j - i)
            i = j
        elif s.startswith("/*", i):
            j = s.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out[i:j] = [ch if ch == "\n" else " " for ch in s[i:j]]
            i = j
        elif c == 'R' and s.startswith('R"', i) and (i == 0 or not (s[i - 1].isalnum() or s[i - 1] == '_')):
            d = s.find("(", i + 2)
            end = ")" + s[i + 2:d] + '"'
            j = s.find(end, d)
            j = n if j < 0 else j + len(end)
            out[i + 1:j - 1] = [ch if ch == "\n" else " " for ch in s[i + 1:j - 1]]
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and s[j] != c:
                j += 2 if s[j] == "\\" else 1
            out[i + 1:j] = " " * (j - i - 1)
            i = j + 1
        else:
            i += 1
    return "".join(out)


def bodies(text: str, qualified: str):
    """the bodies (blanked) of every definition of `qualified` in a file, in order"""
    clean = blank(text)
    found = []
    head = re.compile(r"^[^\n;{}#]*?(?<![\w:])" + re.escape(qualified) + r"\s*\(", re.M)
    for m in head.finditer(clean):
        i, depth = m.end(), 1
        while i < len(clean) and depth:
            depth += {"(": 1, ")": -1}.get(clean[i], 0)
            i += 1
        rest = re.match(r"[\w\s&]*(?:->\s*[\w:<>,\s&*]+)?\s*(?::[^{;]*)?\{", clean[i:])  # (const, noexcept, override, init list)
        if not rest:
            continue  # (a declaration or a call)
        start = i + rest.end()
        j, depth = start, 1
        while j < len(clean) and depth:
            depth += {"{": 1, "}": -1}.get(clean[j], 0)
            j += 1
        found.append(clean[start:j - 1])
    return found


def class_bodies(text: str, qualified: str):
    """a member defined inside its class (`Outer::Inner::paint` with `class Outer::Inner ... { void paint (...) {...} }`):
    the bodies of `paint` in the class's own body"""
    owner, _, member = qualified.rpartition("::")
    if not owner:
        return []
    clean = blank(text)
    found = []
    for m in re.finditer(r"\b(?:class|struct)\s+(?:\w+::)*" + re.escape(owner.rpartition("::")[2]) + r"\b[^;{]*\{", clean):
        i, depth = m.end(), 1
        while i < len(clean) and depth:
            depth += {"{": 1, "}": -1}.get(clean[i], 0)
            i += 1
        found += bodies(clean[m.end():i - 1], member)
    return found


def counts():
    result, missing = {}, []
    for rel, names in HOT.items():
        path = ROOT / rel
        if not path.exists():
            missing.append(rel)
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for q in names:
            got = bodies(text, q) or class_bodies(text, q)
            if not got:
                missing.append(f"{rel}: {q}")
            for k, body in enumerate(got):
                key = f"{rel}: {q}" + (f" #{k + 1}" if len(got) > 1 else "")
                result[key] = {name: len(re.findall(rx, body)) for name, rx in KINDS}
    return result, missing


def main(argv):
    now, missing = counts()
    if "--list" in argv:
        for k, v in sorted(now.items()):
            print(k, " ".join(f"{n}={c}" for n, c in v.items() if c))
        return 0
    if missing:
        print("paint_alloc_lint: listed paint functions not found (renamed or moved? fix HOT):\n  " + "\n  ".join(missing))
        return 1
    if "--update" in argv:
        BASELINE.write_text(json.dumps(now, indent=1, sort_keys=True) + "\n", encoding="utf-8")
        print(f"paint_alloc_lint: baseline written ({len(now)} functions)")
        return 0
    if not BASELINE.exists():
        print(f"paint_alloc_lint: no baseline ({BASELINE.name}): run --update")
        return 1
    base = json.loads(BASELINE.read_text(encoding="utf-8"))
    grew, fell = [], []
    for k, v in sorted(now.items()):
        b = base.get(k)
        if b is None:
            grew.append(f"{k}: not in the baseline (run --update after a review)")
            continue
        for name, c in v.items():
            if c > b.get(name, 0):
                grew.append(f"{k}: {name} {b.get(name, 0)} -> {c}")
            elif c < b.get(name, 0):
                fell.append(f"{k}: {name} {b.get(name, 0)} -> {c}")
    if fell:
        print("paint_alloc_lint: fewer than the baseline (good; --update to keep it):\n  " + "\n  ".join(fell))
    if grew:
        print("paint_alloc_lint: FAIL, new constructions in a paint function that runs every frame:\n  " + "\n  ".join(grew)
              + "\nBuild them once (a kept member, ui::textcache, ui::paths) or, if they must be per frame, --update the"
                " baseline in the same commit and say why.")
        return 1
    print(f"paint_alloc_lint: {len(now)} paint functions, no new constructions")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
