#!/usr/bin/env python3
"""Round 192b, throw-away: does an undo do the same in two apps? A recording is replayed as tools/ui_monkey.py --replay does (same
arguments), and LYNX's own status is asked after every action and around every single undo / redo: is there anything to undo, and did the
project change (its revision counts up at every published change)? <out>/undo.jsonl holds it, with the time of the undo alone (the status
before it has waited for whatever the action before it left to do).

  python undo_state.py --windows --api-only --app LYNX.exe --out <out> --layout clipLaunch --replay <actions.jsonl>
  python undo_state.py --report <undo.jsonl of app A> <undo.jsonl of app B>"""
import json, sys, time
from pathlib import Path

KEEP = ("revision", "canUndo", "canRedo", "channelCount", "patternCount", "currentPattern", "bpm", "beatsPerBar", "songMode", "playing")


def run():
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import ui_monkey

    class Undo(ui_monkey.Monkey):
        def state(self, document=False):
            s = self.call("status")
            r = {k: s.get(k) for k in KEEP} if isinstance(s, dict) else {}
            if isinstance(s, dict) and ("error" in s or "oserror" in s):
                r["error"] = str(s)[:120]
            if document and not r.get("playing"):  # (refused while it plays)
                d = self.call("project.read", {"limit": 1})
                r["document"] = d.get("documentHash") if isinstance(d, dict) else None
            return r

        def run_action(self, act):
            steps = []
            if act["k"] == "undo_redo":
                now = self.state(True)
                for a in act["seq"]:
                    t = time.perf_counter()
                    answer = self.call("ui.action", {"id": a})
                    answered = time.perf_counter() - t
                    after = self.state()
                    settled = time.perf_counter() - t
                    after.update(self.state(True))
                    steps.append({"do": a, "before": now, "after": after, "answered": round(answered, 4), "settled": round(settled, 4),
                                  "error": answer.get("error") if isinstance(answer, dict) else None})
                    now = after
            else:
                super().run_action(act)
            what = act.get("target") or act.get("id") or act.get("panel") or act.get("from") or ""
            line = {"n": act["n"], "k": act["k"], "what": what, "steps": steps, "state": self.state()}
            with open(self.out / "undo.jsonl", "a", encoding="utf-8") as f:
                f.write(json.dumps(line) + "\n")

    return Undo(ui_monkey.parse()).main()


def report(paths):
    runs = [[json.loads(x) for x in open(p, encoding="utf-8") if x.strip()] for p in paths]
    for p, r in zip(paths, runs):
        steps = [s for x in r for s in x["steps"]]
        asked = [s for s in steps if s["before"].get("canUndo" if "undo" in s["do"] else "canRedo")]
        real = [s for s in asked if s["after"].get("revision") != s["before"].get("revision")]
        other = [s for s in real if s["before"].get("document") and s["after"].get("document") and s["before"]["document"] != s["after"]["document"]]
        ms = sorted(s["settled"] * 1000 for s in real)
        print(f"{p}: {len(r)} actions, {len(steps)} undo/redo steps, {len(asked)} with something to undo or redo, {len(real)} changed the project"
              f" ({len(other)} seen in the document), refused though possible: {len(asked) - len(real)}, errors {sum(1 for s in steps if s['error'])};"
              + (f" a real step takes {ms[len(ms) // 2]:.0f} ms (median), {sum(ms):.0f} ms together, longest {ms[-1]:.0f}" if ms else ""))
    a, b = runs[:2]
    differ = 0
    for x, y in zip(a, b):
        sx, sy = ({k: s["state"].get(k) for k in KEEP if k not in ("revision", "playing")} for s in (x, y))
        ex, ey = ([(s["do"], s["before"].get("canUndo"), s["before"].get("canRedo"), s["after"].get("canUndo"), s["after"].get("canRedo"),
                    s["after"].get("revision") != s["before"].get("revision")) for s in r["steps"]] for r in (x, y))
        if sx != sy or ex != ey:
            differ += 1
            if differ <= 12:
                print(f"  differs at {x['n']} {x['k']} {x['what']}: {({k: (sx[k], sy[k]) for k in sx if sx[k] != sy[k]})}" + ("" if ex == ey else f" steps {ex} / {ey}"))
    print(f"actions after which the two differ: {differ} of {min(len(a), len(b))}")


if __name__ == "__main__":
    sys.exit(report(sys.argv[2:]) if sys.argv[1:2] == ["--report"] else run())
