#!/usr/bin/env python3
"""Round 192b, throw-away: does an undo do the same in two apps, and where does its time go? A recording is replayed as
tools/ui_monkey.py --replay does (same arguments). Before each undo / redo action and after each of its single steps the project is saved,
also while it plays, and the text kept (docs/<sum>.z). Around the step alone: the time until LYNX's window answers again (the save before it
has waited for whatever the action before left to do), the processor time and the file operations of LYNX's process.

  python undo_state.py --windows --api-only --app LYNX.exe --out <out> --layout clipLaunch --replay <actions.jsonl>
  python undo_state.py --report <run A> <run B> [<run A again>]   (folders with undo.jsonl and docs/)

--report compares the projects at the same step, without times, ids and window places, and names the first step where they differ. The
third run is the first app once more: a difference that shows between its own two runs is chance, not the app."""
import ctypes, hashlib, json, os, re, statistics, sys, time, zlib
from pathlib import Path

KEEP = ("revision", "canUndo", "canRedo", "channelCount", "patternCount", "playing")
VOLATILE = {"savedBy", "projectId", "created", "workSeconds", "windowLayout", "windowPlaces", "clipLaunchView"}  # (the version, ids, times, window places)
UUID = re.compile(r"[0-9a-fA-F]{8}-?[0-9a-fA-F]{4}-?[0-9a-fA-F]{4}-?[0-9a-fA-F]{4}-?[0-9a-fA-F]{12}")


class Meter:
    """Processor time (ms) and file operations of a process so far; None where Windows is not there to ask."""

    def __init__(self, pid):
        self.h = None
        if os.name == "nt":
            from ctypes import wintypes as w
            self.k = ctypes.WinDLL("kernel32", use_last_error=True)
            self.k.OpenProcess.restype = w.HANDLE
            self.k.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
            self.k.GetProcessTimes.argtypes = [w.HANDLE] + [ctypes.c_void_p] * 4
            self.k.GetProcessIoCounters.argtypes = [w.HANDLE, ctypes.c_void_p]
            self.h = self.k.OpenProcess(0x0400, False, pid)  # PROCESS_QUERY_INFORMATION

    def now(self):
        if not self.h:
            return None
        t, io = (ctypes.c_uint64 * 4)(), (ctypes.c_uint64 * 6)()
        a = ctypes.addressof(t)
        self.k.GetProcessTimes(self.h, a, a + 8, a + 16, a + 24)
        self.k.GetProcessIoCounters(self.h, ctypes.addressof(io))
        return [t[2] / 1e4, t[3] / 1e4, io[0], io[1], io[2]]  # kernel ms, user ms, reads, writes, other (opens, folders, questions)


def run():
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import ui_monkey

    class Undo(ui_monkey.Monkey):
        meter = None

        def state(self):
            s = self.call("status")
            return {k: s.get(k) for k in KEEP} if isinstance(s, dict) else {}

        def document(self):
            target = self.out / "state.lynx"
            for _ in range(2):
                answer = self.call("file.save", {"path": str(target)})
                try:
                    text = target.read_bytes()
                    target.unlink()  # (so that a save that did not happen is seen)
                    break
                except OSError:
                    text = None
                    time.sleep(0.2)
            if text is None:
                return "not saved: " + str(answer)[:120]
            text = text.decode("utf-8", "replace")
            for own in (str(self.out), str(self.out).replace("\\", "\\\\"), str(self.out).replace("\\", "/")):
                text = text.replace(own, "<out>")
            name = hashlib.sha256(text.encode("utf-8")).hexdigest()[:20]
            folder = self.out / "docs"
            folder.mkdir(exist_ok=True)
            if not (folder / (name + ".z")).exists():
                (folder / (name + ".z")).write_bytes(zlib.compress(text.encode("utf-8"), 6))
            return name

        def measured(self, what):
            self.meter = self.meter or Meter(self.proc.pid)
            a, t = self.meter.now(), time.perf_counter()
            answer = what()
            self.call("status")  # (LYNX's window answers again)
            ms, b = (time.perf_counter() - t) * 1000, self.meter.now()
            return {"ms": round(ms, 1), "used": [round(y - x, 1) for x, y in zip(a, b)] if a and b else None,
                    "error": answer.get("error") if isinstance(answer, dict) else None}

        def run_action(self, act):
            line = {"n": act["n"], "k": act["k"], "what": act.get("target") or act.get("id") or act.get("panel") or act.get("from") or ""}
            if act["k"] == "undo_redo":
                line["before"] = dict(self.state(), document=self.document())
                line["steps"] = []
                for a in act["seq"]:
                    before = self.state()  # (a save alone may count the revision up)
                    step = self.measured(lambda: self.call("ui.action", {"id": a}))
                    after = self.state()
                    line["steps"].append(dict(step, do=a, before=before, after=after, document=self.document()))
            else:
                line.update(self.measured(lambda: super(Undo, self).run_action(act)))
            line["state"] = self.state()
            with open(self.out / "undo.jsonl", "a", encoding="utf-8") as f:
                f.write(json.dumps(line) + "\n")

    return Undo(ui_monkey.parse()).main()


def plain(folder, name, cache={}):
    """The project's text without times, ids and window places, as {place in the document: value}."""
    if (folder, name) in cache:
        return cache[folder, name]
    file = Path(folder, "docs", str(name) + ".z")
    if not file.exists():
        return {"": f"no document in {name}"}
    root = json.loads(zlib.decompress(file.read_bytes()).decode("utf-8-sig"))
    out, ids = {}, {}

    def number(v):
        return ids.setdefault(str(v), f"<id {len(ids) + 1}>")

    def walk(v, at, key):
        if isinstance(v, dict):
            for k, x in v.items():
                if k not in VOLATILE:
                    walk(x, f"{at}.{k}", k)
            out[at + "{}"] = len([k for k in v if k not in VOLATILE])
        elif isinstance(v, list):
            out[at + "[]"] = len(v)
            for i, x in enumerate(v):
                walk(x, f"{at}[{i}]", key)
        elif key.lower().endswith("uid") and v:
            out[at] = number(v)
        else:
            out[at] = UUID.sub(lambda m: number(m.group(0)), v) if isinstance(v, str) else v
    walk(root, "", "")
    cache[folder, name] = out
    return out


def compare(a, b, names, limit=8):
    """The first step at which two runs hold different projects; how many steps were compared."""
    steps = missing = 0
    for x, y in zip(*(r["lines"] for r in (a, b))):
        if x["n"] != y["n"] or x["k"] != y["k"]:
            return print(f"  {names}: the runs hold different actions at {x['n']} / {y['n']}")
        if x["k"] != "undo_redo":
            continue
        states = [("before", x["before"], y["before"])] + [(f"step {i + 1} {s['do']}", dict(s["after"], document=s["document"]), dict(t["after"], document=t["document"]))
                                                           for i, (s, t) in enumerate(zip(x["steps"], y["steps"]))]
        for what, s, t in states:
            p, q = plain(a["folder"], s["document"]), plain(b["folder"], t["document"])
            flags = {k: (s.get(k), t.get(k)) for k in ("canUndo", "canRedo") if s.get(k) != t.get(k)}
            if "" in p or "" in q:
                missing += 1  # (never counted as the same)
                continue
            steps += 1
            if p != q or flags:
                places = [k for k in dict.fromkeys(list(p) + list(q)) if p.get(k) != q.get(k)]
                print(f"  {names}: DIFFER first at action {x['n']}, {what}; {len(places)} places in the project; {flags}")
                for k in places[:limit]:
                    print(f"      {k}: {str(p.get(k))[:90]} | {str(q.get(k))[:90]}")
                return
    print(f"  {names}: the same project at all {steps} places compared (before and after every single undo / redo); not compared: {missing}")


def report(folders):
    runs = [{"folder": f, "lines": [json.loads(x) for x in open(Path(f, "undo.jsonl"), encoding="utf-8") if x.strip()]} for f in folders]
    for r in runs:
        steps = [s for x in r["lines"] for s in x.get("steps", [])]
        wanted = [s for s in steps if s["before"].get("canUndo" if "undo" in s["do"] else "canRedo")]
        real = [s for s in wanted if s["after"].get("revision") != s["before"].get("revision")]
        print(f"{r['folder']}: {len(r['lines'])} actions, {sum(1 for x in r['lines'] if x['k'] == 'undo_redo')} of them undo / redo with {len(steps)} steps; "
              f"{len(wanted)} had something to undo or redo, {len(real)} of those changed the project")
        for what, part in (("steps that changed the project", real), ("steps with nothing to do", [s for s in steps if s not in wanted]),
                           ("ordinary actions", [x for x in r["lines"] if x["k"] in ("action", "show", "api_click")])):
            if part:
                used = [s["used"] for s in part if s.get("used")]
                print(f"    {what}: {len(part)}, median {statistics.median(s['ms'] for s in part):.1f} ms, together {sum(s['ms'] for s in part):.0f} ms"
                      + (", mean: kernel %.1f ms, user %.1f ms, reads %.1f, writes %.1f, other file operations %.1f" % tuple(statistics.mean(u[i] for u in used) for i in range(5)) if used else ""))
    print("Projects compared, all of the saved text but: " + ", ".join(sorted(VOLATILE)) + "; the run's own folder; ids are numbered in order (same id = same number)")
    compare(runs[0], runs[1], "main before / 192b-files")
    if len(runs) > 2:
        compare(runs[0], runs[2], "main before / main before again")
        compare(runs[2], runs[1], "main before again / 192b-files")


if __name__ == "__main__":
    sys.exit(report(sys.argv[2:]) if sys.argv[1:2] == ["--report"] else run())
