#!/usr/bin/env python3
"""Projects for oldauto193d.sh: LYNX's own effects, one per insert, with an automation clip on every parameter they store.

oldauto193d.py make <folder>            <folder>/plain/*.lynx: the effects at their defaults (0.1.35.1 opens and saves them)
oldauto193d.py automate <in> <out>      a clip on each saved parameter, the slot's switch and its mix; the same for three synths
oldauto193d.py shift <in> <out>         every parameter number one lower: has to sound different (else the comparison says nothing)
oldauto193d.py same <a> <b>             the automations' targets, points and the effects' values are the same in both folders
"""
import json
import pathlib
import random
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
BEAT = 960
# the hidden parameters with a control of their own (Effects.cpp, kHiddenWithControl), not in a new slot's saved list
HIDDEN = {"utility": range(7, 13), "ridgeStrip": range(90, 96)}
SYNTHS = {6: "tetra", 7: "helix", 8: "lynxmodel"}


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def write(path, project):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(project), encoding="utf-8")


def make(folder):
    source = (ROOT / "src/engine/ProjectFile.cpp").read_text(encoding="utf-8")
    body = source[source.index("const char* effectId"):]
    kinds = [k for k in re.findall(r'return "(\w+)"', body[:body.index("\n}")]) if k not in ("plugin", "none")]
    groups = [kinds[i:i + 9] for i in range(0, len(kinds), 9)] + [["synths"]]
    for n, group in enumerate(groups):
        project = read(ROOT / "resources/demos/LYNX Demo - Late Bus.lynx")
        project.pop("automations", None)
        for track in project["mixer"]:
            track.pop("effects", None)
        for c, channel in enumerate(project["channels"]):
            channel["mixer"] = c + 1
            if group == ["synths"] and c in SYNTHS:
                project["channels"][c] = {k: channel[k] for k in ("name", "volume", "pan", "muted", "mixer")} | {"instrument": SYNTHS[c]}
        if group != ["synths"]:
            for t, kind in enumerate(group):
                project["mixer"][t + 1]["effects"] = [{"kind": kind, "on": True}]
        write(folder / "plain" / f"g{n:02}.lynx", project)
    print(len(kinds), "effects,", len(groups), "projects")


def automate(path, to):
    project, clips = read(path), []
    rng = random.Random(193)

    def clip(target, start, points, name):
        clips.append({"name": name, "target": target, "points": points})
        project["playlist"].append([0, 20 + len(clips) % 200, start, points[-1][0], 0, 2, len(clips) - 1])

    def sweep(target, i, count, last, name):
        at = i if count <= 56 else i * 56 // count
        clip(target, at * BEAT, [[0, round(rng.random(), 3)], [BEAT // 2, round(rng.random(), 3)], [BEAT, last]], name)

    for t, track in enumerate(project["mixer"]):
        for effect in track.get("effects", [])[:1]:
            values = effect["params"]
            numbers = sorted(set(range(len(values))) | set(HIDDEN.get(effect["kind"], ())))
            for i, k in enumerate(numbers):
                sweep(["effectParam", t, 0, k], i, len(numbers), values[k] if k < len(values) else 0.5, f"{effect['kind']} {k}")
            clip(["effectEnabled", t, 0, 0], 20 * BEAT, [[0, 1], [BEAT // 2, 0], [BEAT, 1]], effect["kind"] + " on")
            clip(["effectMix", t, 0, 0], 30 * BEAT, [[0, 1], [BEAT // 2, 0.3], [BEAT, 1]], effect["kind"] + " mix")
    for c, channel in enumerate(project["channels"]):
        if channel["instrument"] in SYNTHS.values():
            for k in range(56):
                sweep(["channelParam", c, 0, k], k, 56, 0.5, f"{channel['instrument']} {k}")
    project["automations"] = clips
    write(to / path.name, project)
    return len(clips)


def shift(path, to):
    project = read(path)
    for a in project["automations"]:
        if a["target"][0] in ("effectParam", "channelParam"):
            a["target"][3] = max(0, a["target"][3] - 1)
    write(to / path.name, project)


def same(a, b):
    apart = 0
    for path in sorted(a.glob("*.lynx")):
        x, y = read(path), read(b / path.name)
        for key in ("automations", "mixer", "playlist"):
            if x.get(key) != y.get(key):
                apart += 1
                print(f"{path.name}: {key} not the same")
        if [c.get("params") for c in x["channels"]] != [c.get("params") for c in y["channels"]]:
            apart += 1
            print(f"{path.name}: channels not the same")
    print(apart, "differences")
    return 1 if apart else 0


def main():
    what, first = sys.argv[1], pathlib.Path(sys.argv[2])
    if what == "make":
        make(first)
    elif what == "same":
        return same(first, pathlib.Path(sys.argv[3]))
    else:
        files = sorted(first.glob("*.lynx"))
        done = [(automate if what == "automate" else shift)(p, pathlib.Path(sys.argv[3])) for p in files]
        print(len(files), "projects", sum(n or 0 for n in done) or "", "automation clips" if what == "automate" else "shifted")
    return 0


sys.exit(main())
