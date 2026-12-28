#!/usr/bin/env python3
"""Judges tools/hostkeys192a.py's results (discussion #345, round 196h): what each build did, beside what the new build must do.

  hostkeys345_judge.py old=<old.json> [r5=<r5.json>] new=<new.json>

One line per case and question: each build's answer, the rule, and whether the last build named keeps it (ok / FAIL) and
whether the first one broke it (red). Exit status 1 when the last build breaks a rule, 0 otherwise.
"""
import json, sys


def toggles(states):
    """How often playback changed while Space was held (the driver's list of states, starting from stopped)."""
    if not isinstance(states, list):
        return None
    n, prev = 0, False
    for s in states:
        if s != prev:
            n, prev = n + 1, s
    return n


def answers(r):
    """The facts of one case, by question."""
    a = {}
    get = lambda q, k="plays": (r.get(q) or {}).get(k) if isinstance(r.get(q), dict) else None  # noqa: E731
    a["opened by"] = r.get("opened by", "remote (ui.editor)")
    a["Space before a click plays"] = get("not clicked: space")
    a["Space plays"] = get("space")
    space_seen = get("space", "plugin") or []
    a["plug-in got Space"] = any("spacebar" in s or s.startswith("text") for s in space_seen)
    a["held Space: playback changes"] = toggles(get("space held", "more"))
    a["Ctrl+Space plays"] = get("ctrl space")
    a["F9 changed the mixer"] = r.get("f9 changed the mixer")
    a["tooltip shown: Space plays"] = get("tooltip shown: space")
    a["menu open: Space plays"] = get("menu open: space")
    a["box open: Space plays"] = get("box open: space")
    a["typed a, Space, b: plays"] = get("typed: a, space, b")
    typed = get("typed: a, space, b", "plugin") or []
    a["typed a, Space, b: field ends with"] = typed[-1][-12:] if typed else None
    a["main window, held Space: playback changes"] = toggles(get("LYNX's own window: space held", "more"))
    a["Esc closed the window"] = r.get("escape closed it")
    a["error"] = r.get("error")
    if "LYNX alive" in r:  # (the Faults row: a plug-in popup whose hit test from outside faults)
        a = {"opened by": a["opened by"], "popup opened": r.get("popup opened"), "popup faulted": r.get("popup faulted"),
             "popup open: Space plays": get("popup open: space"),
             "plug-in got Space": any("spacebar" in x for x in (get("popup open: space", "plugin") or [])),
             "LYNX alive": r.get("LYNX alive"), "error": r.get("error")}
    return a


def rules(case):
    """What the new build must answer in this case: {question: test}."""
    kind = case.split("-")[1]
    first, boxoff = case.endswith("-lynxfirst"), case.endswith("-boxoff")
    if kind == "Faults":  # LYNX lives through the fault it causes, and the key stays the plug-in's
        return {"error": lambda v: v is None, "LYNX alive": lambda v: v is True, "popup open: Space plays": lambda v: v is False,
                "plug-in got Space": lambda v: v is True}
    must = {
        "error": lambda v: v is None,
        "menu open: Space plays": lambda v: v is False,
        "box open: Space plays": lambda v: v is False,
        "main window, held Space: playback changes": lambda v: v == 1,  # (one start per held Space)
    }
    # a tooltip of the plug-in shown: Space as without it (a plug-in that leaves it plays; one that uses it, or a text field, keeps it)
    must["tooltip shown: Space plays"] = (lambda v: v is True) if kind == "Leaves" and not boxoff else (lambda v: v is False)
    if boxoff:  # only the plug-in gets the keys, Esc still closes the window
        must["Space plays"] = lambda v: v is False
        must["F9 changed the mixer"] = lambda v: v is False
        must["Esc closed the window"] = lambda v: v is True
        must["held Space: playback changes"] = lambda v: v == 0
    elif kind == "Leaves" or (kind == "Uses" and first):
        must["Space plays"] = lambda v: v is True
        must["held Space: playback changes"] = lambda v: v == 1
        if kind == "Uses":  # LYNX first: the plug-in that uses Space doesn't get it
            must["plug-in got Space"] = lambda v: v is False
    else:  # the plug-in uses Space, or a text field of it has the keyboard (LYNX first or not)
        must["Space plays"] = lambda v: v is False
        must["plug-in got Space"] = lambda v: v is True
        must["held Space: playback changes"] = lambda v: v == 0
    if kind == "Field":
        must["typed a, Space, b: plays"] = lambda v: v is False
    return must


def main():
    builds = []
    for arg in sys.argv[1:]:
        tag, _, path = arg.partition("=")
        builds.append((tag, {r["case"]: r for r in json.load(open(path, encoding="utf-8"))}))
    if len(builds) < 2:
        raise SystemExit(__doc__)
    cases = [c for c in builds[-1][1]]
    width = max(len(t) for t, _ in builds)
    bad = 0
    print("%-24s %-44s %s   rule  new  red" % ("case", "question", "  ".join("%-*s" % (max(width, 7), t) for t, _ in builds)))
    for case in cases:
        must = rules(case)
        facts = [(t, answers(b[case]) if case in b else None) for t, b in builds]
        for q in facts[-1][1]:
            vals = [f[q] if f is not None else "-" for _, f in facts]
            test = must.get(q)
            verdict = red = ""
            if test is not None:
                ok = test(vals[-1])
                verdict = "ok" if ok else "FAIL"
                bad += not ok
                red = "red" if facts[0][1] is not None and not test(vals[0]) else ""
            print("%-24s %-44s %s   %-5s %-4s %s" % (case, q, "  ".join("%-*s" % (max(width, 7), json.dumps(v)) for v in vals),
                                                     "rule" if test else "", verdict, red))
    print("rules broken by %s: %d" % (builds[-1][0], bad))
    return 1 if bad else 0


sys.exit(main())
