#!/usr/bin/env python3
"""Round 192b: what the audio callback does and costs during a real-time export, one version of LYNX against another; from the recordings of the probe
tests/round/rtcallback192b.c.

  python rtcallback192b.py <old> <new> <recording>...      "<old>2" is the same program as <old> once more (A/A); a recording: <version>=<probe's file>=<exportfreeze192b.py --realtime's output, a time in seconds before each line>[=<LYNX>]
  python rtcallback192b.py --proved <probe's file>         recorded with RTCB_PROVE=1: the probe saw its own memory and lock in every 100th callback

An export lasts from its row's time less its "seconds" to its row's time; "in the middle" leaves out its first 3 s and its last 2 s. Right (else exit 1): <new> asks for memory,
gives some back, waits, reads or writes no more often in a callback than <old>, over the whole export and in the middle, and in no more callbacks (a burst at the start is
not lost in a mean); takes no more locks per callback; its helper threads (workers, render-ahead) ask for no more memory; and the CPU time of its callbacks, middle,
95th and 99.9th percentile (the median over the exports), is inside <old>'s own spread: no more than the longest of all single exports of <old>, <old>2 and "released" (the
coordinator's rule; there is no percentage to spare). Waits for the helper threads
that <old> has too (its callbacks wait for a chunk's last unit) are counted the same way, by their mean: how many there are is the machine's moment; one more than none is too many. The longest
callback by the clock is wrong when it is over 5 ms and over one and a half times <old>'s and <old>2's in two exports or more (the n-th of each compared). Written down but no reason to fail, since they hang on the machine's moment: the other longest
callbacks, locks waited for, turns given up, pages touched first, and the helpers' CPU time (they spin while they wait). Linux with JACK only. With <LYNX> the calls that asked for memory or waited are named."""
import json, re, struct, subprocess, sys
from collections import defaultdict
from statistics import median

KINDS = ("asked for memory", "gave memory back", "locks taken", "locks waited for", "other waits", "turns given up", "reads and writes", "pages touched first")
STRICT = (0, 1, 4, 6)
STACKS, DEPTH, HEAD, SIZE, MOST = 256, 24, 32, 56, 400000
FIRST = 5  # (a call: time, by the clock, CPU, the helpers' CPU, render-ahead's part of it, then the kinds, the helpers' first four, frames)


def recording(path):
    b = open(path, "rb").read()
    if b[:8] != b"rtcb192b":
        sys.exit(f"rtcallback192b: {path} is no recording")
    calls, _, untimed = struct.unpack_from("<QQQ", b, 8)
    if calls >= MOST or untimed:
        print(f"{path}: {'cut off after ' + str(calls) + ' callbacks; ' if calls >= MOST else ''}{untimed} callbacks not timed")
    seen = [struct.unpack_from(f"<QII{DEPTH}Q", b, HEAD + i * (16 + 8 * DEPTH)) for i in range(STACKS)]
    at = HEAD + STACKS * (16 + 8 * DEPTH)
    return [struct.unpack_from("<dffff13H", b, at + SIZE * i) for i in range(calls)], [s for s in seen if s[0]]


def named(app, offsets):
    good = [o for o in offsets if 0 < o < 1 << 32]
    if not app or not good:
        return [hex(o) for o in good]
    lines = subprocess.run(["addr2line", "-Cfe", app, *map(hex, good)], capture_output=True, text=True, errors="replace").stdout.splitlines()
    return [re.sub(r"\(.*", "", x)[:90] for x in lines[::2] if x != "??"]


def percentile(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p * len(v)))]


if sys.argv[1] == "--proved":
    calls, seen = recording(sys.argv[2])
    ones = calls[::100]
    ok = len(ones) > 5 and all(min(c[FIRST:FIRST + 3]) >= 7 for c in ones) and any(s[1] == 0 for s in seen)
    print(f"the probe's own memory and lock: seen in {sum(min(c[FIRST:FIRST + 3]) >= 7 for c in ones)} of {len(ones)} callbacks that did it, {len(calls)} callbacks in all")
    sys.exit(0 if ok else 1)

old, new = sys.argv[1:3]
exports, stacks, offline = defaultdict(list), defaultdict(list), defaultdict(int)
for argument in sys.argv[3:]:
    version, probe, rows, *app = argument.split("=")
    calls, seen = recording(probe)
    for s in seen:
        stacks[version].append((KINDS[s[1]], s[2], named(app[0] if app else None, s[3:])))
    for line in open(rows, errors="replace"):
        m = re.match(r"([\d.]+) \S+ (\{.*\})\s*$", line)
        r = json.loads(m[2]) if m else {}
        if not r.get("seconds") or not r.get("file"):
            continue
        if (r.get("real time") or {}).get("on") is False:  # (the check's own switch is pressed in a LYNX's first round only: the later ones are offline exports)
            offline[version] += 1
            continue
        end = float(m[1])
        whole = [c for c in calls if end - r["seconds"] <= c[0] <= end]
        middle = [c for c in whole if end - r["seconds"] + 3 <= c[0] <= end - 2]
        if len(middle) < 200:
            print(f"{version}: only {len(middle)} callbacks in the middle of an export")
            continue
        e = {"callbacks": len(whole), "middle us": percentile([c[2] for c in middle], 0.5), "95 % us": percentile([c[2] for c in middle], 0.95),
             "longest us": max(c[2] for c in middle), "95 % us, by the clock": percentile([c[1] for c in middle], 0.95),
             "99.9 % us, by the clock, whole": percentile([c[1] for c in whole], 0.999), "longest us, by the clock, whole": max(c[1] for c in whole),
             "99.9 % us": percentile([c[2] for c in middle], 0.999), "helpers' CPU us": sum(c[3] for c in middle) / len(middle),
             "render-ahead's CPU us": sum(c[4] for c in middle) / len(middle)}
        for i, k in enumerate(KINDS):
            e[k], e[k + ", in the middle"] = sum(c[FIRST + i] for c in whole), sum(c[FIRST + i] for c in middle)
            e["callbacks with: " + k] = sum(c[FIRST + i] > 0 for c in whole)
        for i, k in enumerate(KINDS[:4]):
            e["helpers: " + k] = sum(c[FIRST + len(KINDS) + i] for c in whole)
        e["locks per callback"] = e["locks taken, in the middle"] / len(middle)
        exports[version].append(e)
        print(f"{version} {json.dumps({k: round(v, 2) for k, v in e.items()})}")
for version, them in stacks.items():
    for kind, times, names in sorted(them, key=lambda s: -s[1])[:12]:
        print(f"{version}: {kind}, {times} times since the start: {' < '.join(names[:12])}")
if not exports[old] or not exports[new]:
    sys.exit("rtcallback192b: no exports to compare")
if offline:
    print(f"left out, not in real time: {dict(offline)}")
bad = []
CPU = ("middle us", "95 % us", "99.9 % us")
twin = exports.get(old + "2")
same = [e for v in (old, old + "2", "released") for e in exports.get(v, [])]  # (one program, or the released build of it)
limit = {k: max(e[k] for e in same) for k in CPU}
if not twin:
    print(f"no recording of {old}2: its spread is known from {len(same)} exports only")
for v in exports:
    on = [e["render-ahead's CPU us"] for e in exports[v]]
    print(f"{v}: render-ahead worked in {sum(x > 1 for x in on)} of {len(on)} exports ({min(on):.0f} to {max(on):.0f} us per callback)")
for k in exports[old][0]:
    a, b = median(e[k] for e in exports[old]), median(e[k] for e in exports[new])
    more = sum(e[k] for e in exports[new]) / len(exports[new]) - sum(e[k] for e in exports[old]) / len(exports[old])
    if "other waits" in k and more > 0:
        base = [sum(e[k] for e in exports[v]) / len(exports[v]) for v in (old, old + "2") if exports.get(v)]
        more = max(0, more - base[0] * max(0.05, 2 * abs(base[-1] / base[0] - 1))) if base[0] else more
    wrong = b > limit[k] if k in CPU else b > a + 0.01 if k == "locks per callback" else more > 0 if k.replace("callbacks with: ", "").startswith(tuple(KINDS[i] for i in STRICT)) or k == "helpers: " + KINDS[0] else False
    bad += [k] if wrong else []
    others = "".join(f", {v} {median(e[k] for e in exports[v]):.2f}" for v in exports if v not in (old, new))
    print(f"{'MORE ' if wrong else 'ok   '}{k}: {old} {a:.2f} ({min(e[k] for e in exports[old]):.2f} to {max(e[k] for e in exports[old]):.2f}), "
          f"{new} {b:.2f} ({min(e[k] for e in exports[new]):.2f} to {max(e[k] for e in exports[new]):.2f}){others}" + (f"; {100 * (b / a - 1):+.1f} %; {old}'s own {len(same)} exports {min(e[k] for e in same):.1f} to {limit[k]:.1f}, {new}'s " + " ".join(f"{e[k]:.1f}" for e in exports[new]) if k in CPU else ""))
LONG = "longest us, by the clock, whole"
over = [i + 1 for i, e in enumerate(exports[new]) if e[LONG] > max([5000] + [1.5 * exports[v][i][LONG] for v in (old, old + "2") if i < len(exports.get(v, []))])]
print(f"{'MORE ' if len(over) > 1 else 'ok   '}{LONG}, export by export: " + "; ".join(f"{v} " + " ".join(f"{e[LONG] / 1000:.1f}" for e in exports[v]) + " ms" for v in exports) + (f"; too long in export {over}" if over else ""))
bad += [LONG] if len(over) > 1 else []
print(f"{len(exports[old])} exports of {old}, {len(exports[new])} of {new}: {'more than before: ' + ', '.join(bad) if bad else 'nothing more than before'}")
sys.exit(1 if bad else 0)
