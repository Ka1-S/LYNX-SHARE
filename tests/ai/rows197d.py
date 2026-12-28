#!/usr/bin/env python3
"""Round 197d: helpers for tests/round/ai197d.sh (the AI assistant's user-like rows).

  rows197d.py place <test-mode.log> <name> [timeout]      the centre "x y" of a control the panel logged ("aiui <name> x y w h")
  rows197d.py wait <test-mode.log> <regex> [timeout]      waits for a log line (after "aiui "), prints it; exit 1 on timeout
  rows197d.py lastid <test-mode.log> <kind> [regex]       the id of the newest panel entry of that kind (and text)
  rows197d.py project <file.lynx> <bpm> <pattern> <count> the saved project: PASS/FAIL line
  rows197d.py notes <file.lynx> <pattern>                 the note count of a pattern
  rows197d.py requests <requests.jsonl> <since> <what>    checks on what LYNX sent to the fake server (PASS/FAIL line)
"""
import importlib.util
import json
import os
import re
import sys
import time


def verdict(ok, detail):
    print(("PASS " if ok else "FAIL ") + detail)
    return 0 if ok else 1


def lines(log):
    try:
        with open(log, encoding="utf-8", errors="replace") as f:
            for line in f:
                at = line.find("aiui ")
                if at >= 0:
                    yield line[at + 5:].rstrip("\n")
    except FileNotFoundError:
        return


def wait_for(log, regex, timeout):
    end = time.time() + timeout
    pattern = re.compile(regex)
    while time.time() < end:
        found = [l for l in lines(log) if pattern.search(l)]
        if found:
            return found[-1]
        time.sleep(0.5)
    return None


def load_project(path):
    raw = open(path, "rb").read().lstrip(b"\x00").decode("utf-8-sig")
    return json.loads(raw)


def tools_of_mcp():
    here = os.path.dirname(os.path.abspath(__file__))
    spec = importlib.util.spec_from_file_location("rows196m", os.path.join(here, "..", "mcp", "rows196m.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return list(mod.TOOLS)


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "place":
        line = wait_for(args[0], r"^" + re.escape(args[1]) + r" -?\d+ -?\d+ \d+ \d+$", float(args[2]) if len(args) > 2 else 20)
        if line is None:
            return 1
        x, y, w, h = (int(v) for v in line.split()[-4:])
        print(x + w // 2, y + h // 2)
        return 0
    if cmd == "check":  # as wait, as a row: PASS <the line> / FAIL
        line = wait_for(args[0], args[1], float(args[2]) if len(args) > 2 else 30)
        return verdict(line is not None, line if line is not None else "no log line matching " + args[1])
    if cmd == "wait":
        line = wait_for(args[0], args[1], float(args[2]) if len(args) > 2 else 30)
        if line is None:
            return 1
        print(line)
        return 0
    if cmd == "idle":  # the panel's Send button shows Send again (its newest place line)
        end = time.time() + (float(args[1]) if len(args) > 1 else 60)
        while time.time() < end:
            last = [l for l in lines(args[0]) if re.match(r"^(send|stop) ", l)]
            if last and last[-1].startswith("send "):
                return 0
            time.sleep(0.5)
        return 1
    if cmd == "lastid":
        kind, regex = args[1], re.compile(args[2] if len(args) > 2 else "")
        best = None
        for l in lines(args[0]):
            m = re.match(r"entry (\d+) (\w+)(.*)$", l)
            if m and m.group(2) == kind and regex.search(m.group(3)):
                best = m.group(1)
        if best is None:
            return 1
        print(best)
        return 0
    if cmd == "project":
        path, bpm, pattern, count = args[0], float(args[1]), int(args[2]), int(args[3])
        try:
            song = load_project(path)
        except Exception as e:
            return verdict(False, f"cannot read {path}: {e}")
        notes = song["patterns"][pattern].get("notes", [])
        return verdict(abs(song["bpm"] - bpm) < 1e-6 and len(notes) == count,
                       f"bpm {song['bpm']} (want {bpm}), pattern {pattern}: {len(notes)} notes (want {count})")
    if cmd == "notes":
        song = load_project(args[0])
        print(len(song["patterns"][int(args[1])].get("notes", [])), song["bpm"])
        return 0
    if cmd == "requests":
        path, since, what = args[0], float(args[1]), args[2]
        reqs = []
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                reqs = [json.loads(l) for l in f if l.strip()]
        reqs = [r for r in reqs if r.get("t", 0) >= since]
        posts = [r for r in reqs if r.get("path") == "/v1/messages"]
        if what == "none":
            return verdict(not reqs, f"{len(reqs)} requests reached the fake server")
        if what == "shape":
            if not posts:
                return verdict(False, "no request")
            mcp = sorted(tools_of_mcp())
            bad = []
            for r in posts:
                if r["version"] != "2026-10-21": bad.append("version " + str(r["version"]))
                if not r["key_ok"]: bad.append("key")
                if r["stream"] is not True: bad.append("stream")
                if r["effort"] != "medium": bad.append("effort " + str(r["effort"]))
                if r["thinking_field"]: bad.append("thinking field sent")
                if r["cache_control"] != {"type": "ephemeral"}: bad.append("no top-level cache_control")
                if not r["system_cached"]: bad.append("system block without cache_control")
                if sorted(r["tools"]) != mcp: bad.append("tools differ from MCP's: " + ",".join(sorted(set(r["tools"]) ^ set(mcp))))
                if r["model"] != "claude-opus-5-6": bad.append("model " + str(r["model"]))
                if r["fallbacks"] != "default" or r["beta"] != "server-side-fallback-2026-07-01": bad.append("fallbacks")
                for k in ("append_only", "tools_same", "results_paired", "thinking_kept"):
                    if r["checks"].get(k) is False: bad.append(k)
            return verdict(not bad, f"{len(posts)} requests; {len(mcp)} MCP tools; problems: {sorted(set(bad))[:8]}")
        if what == "declined":
            ok = any("declined" in json.dumps(r["body"]["messages"][-1]) and "is_error" in json.dumps(r["body"]["messages"][-1]) for r in posts)
            return verdict(ok, f"{len(posts)} requests; a tool_result is_error 'declined' sent: {ok}")
        if what == "fallback-sent-back":
            ok = any(any(b.get("type") == "fallback" for m in r["body"]["messages"] if m["role"] == "assistant" for b in m["content"]) for r in posts)
            return verdict(ok, f"the fallback block went back in a later request: {ok}")
        if what == "closed":
            ok = any(r.get("closed_by_client") for r in reqs)
            return verdict(ok, f"the slow answer's connection closed by LYNX: {ok}")
        return verdict(False, "unknown check " + what)
    print("unknown command", cmd, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
