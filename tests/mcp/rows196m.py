#!/usr/bin/env python3
"""Round 196m (issue #465): the verdicts of tests/round/mcp196m.sh's rows (python3 -I, standard library only).

  rows196m.py discover <answers.json>          server/discover + tools/list (2026-07-28)
  rows196m.py legacy <answers.json>            initialize (2025-11-25) + tools/list + ping
  rows196m.py unreachable <answers.json>       a tool call while MCP is off: a tool error that says so
  rows196m.py project <file.lynx> <bpm> <pattern> <notes> [<key>...]   the saved project: tempo, note count, those keys there
  rows196m.py get <answers.json> <step> <dotted.path>                  one value of an answer (for the shell)
  rows196m.py tool-ok <answers.json> <step>...  these tool calls succeeded (isError false)
  rows196m.py tool-error <answers.json> <step> <text>                  this tool call failed, its text holds <text>
Prints "PASS <detail>" or "FAIL <detail>"; exit 0 / 1.
"""
import json
import sys

TOOLS = ["get_project_info", "list_mixer_tracks", "get_pattern_notes", "get_playlist", "inspect_plugin", "find_instruments",
         "find_effects", "play", "stop", "set_tempo", "add_notes", "remove_notes", "create_pattern", "set_pattern", "set_channel",
         "set_mixer_track", "add_channel", "replace_instrument", "set_plugin_parameters", "add_effect", "remove_effect",
         "place_pattern_clip", "undo_change", "redo_change"]


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def answer(doc, step):
    for r in doc["results"]:
        if r["step"] == step:
            return r["answer"]
    return None


def verdict(ok, detail):
    print(("PASS " if ok else "FAIL ") + detail)
    return 0 if ok else 1


def dig(value, path):
    for part in path.split("."):
        if isinstance(value, list):
            value = value[int(part)]
        elif isinstance(value, dict):
            value = value.get(part)
        else:
            return None
    return value


def tool_names(a):
    return [t["name"] for t in (dig(a, "result.tools") or [])]


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "discover":
        doc = load(args[0])
        d, t = answer(doc, 0), answer(doc, 1)
        if d is None or t is None:
            return verdict(False, "no answer (exit %s)" % doc.get("exit"))
        names = tool_names(t)
        ok = ("2026-07-28" in (dig(d, "result.supportedVersions") or []) and dig(d, "result.resultType") == "complete"
              and dig(d, "result.capabilities.tools") is not None and names == TOOLS and not doc["stray"] and doc["exit"] == 0)
        return verdict(ok, f"versions {dig(d, 'result.supportedVersions')}, {len(names)} tools, stray lines {len(doc['stray'])}, "
                           f"exit {doc['exit']}, discover {doc['results'][0]['ms']} ms")
    if cmd == "legacy":
        doc = load(args[0])
        i, t, p = answer(doc, 0), answer(doc, 2), answer(doc, 3)
        if i is None or t is None or p is None:
            return verdict(False, "no answer (exit %s)" % doc.get("exit"))
        ok = (dig(i, "result.protocolVersion") == "2025-11-25" and dig(i, "result.serverInfo.name") == "lynx-share"
              and tool_names(t) == TOOLS and p.get("result") == {} and not doc["stray"] and doc["exit"] == 0)
        return verdict(ok, f"protocol {dig(i, 'result.protocolVersion')}, {len(tool_names(t))} tools, exit {doc['exit']}")
    if cmd == "unreachable":
        doc = load(args[0])
        a = answer(doc, 0)
        text = dig(a, "result.content.0.text") or ""
        return verdict(a is not None and dig(a, "result.isError") is True and "not reachable" in text, text[:160])
    if cmd == "project":
        path, bpm, pattern, count, keys = args[0], float(args[1]), int(args[2]), int(args[3]), [int(k) for k in args[4:]]
        raw = open(path, "rb").read().lstrip(b"\x00").decode("utf-8-sig")
        song = json.loads(raw)
        notes = song["patterns"][pattern].get("notes", [])
        got_keys = {n[3] for n in notes}
        ok = abs(song["bpm"] - bpm) < 1e-6 and len(notes) == count and all(k in got_keys for k in keys)
        return verdict(ok, f"bpm {song['bpm']} (want {bpm}), pattern {pattern}: {len(notes)} notes (want {count}), keys {keys} there: "
                           f"{all(k in got_keys for k in keys)}")
    if cmd == "get":
        print(json.dumps(dig(answer(load(args[0]), int(args[1])), args[2])))
        return 0
    if cmd == "tool-ok":
        doc = load(args[0])
        bad = [s for s in args[1:] if dig(answer(doc, int(s)), "result.isError") is not False]
        texts = [(dig(answer(doc, int(s)), "result.content.0.text") or "")[:200] for s in bad]
        return verdict(not bad, f"steps {args[1:]} ok" if not bad else f"steps {bad} failed: {texts}")
    if cmd == "tool-error":
        doc = load(args[0])
        a = answer(doc, int(args[1]))
        text = dig(a, "result.content.0.text") or ""
        return verdict(dig(a, "result.isError") is True and args[2] in text, text[:200])
    print("unknown command", cmd, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main())
