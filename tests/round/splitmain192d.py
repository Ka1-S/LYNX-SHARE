"""Round 192d, for the plan to split src/Main.cpp: writes src/Main.cpp as it would be in unit <k> of <n>: every member keeps its
declaration, only the unit's own functions keep their bodies (marked used, so that they are compiled), the others trap.
usage: splitmain192d.py <n> <k> <out.cpp>    (k = -1: only what stands before the class; prints the lines kept)"""
import re, sys

n, k, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
lines = []
for l in open("src/Main.cpp", encoding="utf-8").read().split("\n"):
    g = re.match(r'\s*#\s*include\s+"([^"]+\.inc)"', l)
    if g and g.group(1) != "SelfTestPlan191h.inc":
        lines += open("src/" + g.group(1), encoding="utf-8").read().split("\n")
    else:
        lines.append(l)
top = next(i for i, l in enumerate(lines) if l.startswith("class LynxApplication"))
if k < 0:
    open(out, "w", encoding="utf-8").write("\n".join(lines[:top]) + "\n")
    print("unit: %d lines before the class" % top)
    raise SystemExit
body, i, last = [], top + 2, 0
while i < len(lines):
    if lines[i] == "    {" and i > 0:
        j = next((j for j in range(i + 1, len(lines)) if lines[j] in ("    }", "    };")), None)
        s = i - 1  # the first line of the signature
        while re.match(r"     +\S", lines[s]) and not re.match(r"    \S", lines[s]):
            s -= 1
        head = " ".join(lines[s:i]).strip()
        text = lines[i:j + 1] if j else []
        level = [bool(re.match(r"\s*#\s*if", t)) - bool(re.match(r"\s*#\s*endif", t)) for t in text]
        signature = re.match(r"(static |inline |\[\[nodiscard\]\] )*(?!if|for|while|return|else|auto|template|struct|class|enum|do|switch|using)[\w:<>,&* ]+[ &*]\w+ \(.*\)( const| noexcept| override)*( //.*)?$", head)
        if j and lines[j] == "    }" and signature and not lines[s - 1].strip().startswith("template") and "constexpr" not in head and "auto" not in head.split("(")[0] and sum(level) == 0 and i > last:
            body.append((s, i, j))
            last = j
        i = (j or i) + 1
    else:
        i += 1
load = [0] * n
unit = {}
for s, i, j in sorted(body, key=lambda b: b[1] - b[2]):  # the biggest first, each to the emptiest unit
    u = load.index(min(load))
    unit[(s, i, j)] = u
    load[u] += j - i
for (s, i, j), u in unit.items():
    if u == k:
        lines[s] = "    __attribute__ ((used)) " + lines[s].strip()
    else:
        lines[i] = "    { __builtin_trap(); }"
        for t in range(i + 1, j + 1):
            lines[t] = ""
open(out, "w", encoding="utf-8").write("\n".join(lines))
print("unit %d of %d: %d functions, %d lines of bodies (all: %d functions, %d lines; biggest %d)"
      % (k, n, sum(u == k for u in unit.values()), load[k], len(body), sum(load), max(j - i for _, i, j in body)))
