#!/usr/bin/env bash
# One case of 193b-i487.sh, 193b-i582.sh or 193b-resize.sh, and one line about it the moment it ends (a cancelled run then still says
# what it knew):  193b-one.sh <limit in seconds> <script> <the case's arguments...>
from=$SECONDS; timeout "$1" bash "$2" "${@:3}"; rc=$?
python3 -I - "$OUT" "$(basename "$2" .sh)" "$rc" "$((SECONDS - from))" "${@:3}" <<'PY'
import pathlib, sys
out, script, rc, s, *args = sys.argv[1:]; args = args[:-1]; out = pathlib.Path(out) # (the last one: the X display's number)
head = f"ended: {' '.join(args)} ({s} s{'' if rc == '0' else ', exit ' + rc})"
def lines(name): f = out / name; return f.read_text(errors="replace").splitlines() if f.exists() else []
if script == "193b-resize":
    wm, who, case, sc = args; rows = [[p.strip() for p in l.split("|")] for l in lines(f"{case}-{sc}-{who}/rows.txt")]
    print(head + ":", "; ".join(f"{r[2]} {r[3]} {r[4]} -> {r[5]}" for r in rows if r[2] != "control") or "no row of a table", flush=True)
else: # (from the place given last, title bar included; the verdict at the end reads the same lines more closely)
    at = None; most = (0, 0, "-"); n = 0
    for l in lines("places.txt"):
        who, case, sc, step, x, y, w, h, *frame = l.split()
        if [who, case, sc] != args: continue
        side = frame[0].split(",") if frame else []; x, y = int(x), int(y); n += 1
        if len(side) == 4 and all(v.isdigit() for v in side): x -= int(side[0]); y -= int(side[2])
        if step == "gone": most = (9999, 9999, "LYNX went away")
        elif step in ("user", "placed") or step.endswith("moved"): at = (x, y)
        elif at and not step.startswith("scaled") and max(abs(x - at[0]), abs(y - at[1])) > max(abs(most[0]), abs(most[1])): most = (x - at[0], y - at[1], step)
    say = [f"{n} places, the farthest from where it was put {most[0]:+d},{most[1]:+d} px ({most[2]})"] if n else []
    own = lines("-".join(args) + "/check.txt") # (LYNX's own window check)
    if own: say.append(f"window check {sum(l.startswith('ok') for l in own)} ok, {sum(l.startswith('FAIL') for l in own)} red, {'to its end' if any(l.startswith('round190xm=') for l in own) else 'BROKEN OFF'}")
    print(head + ":", "; ".join(say) or "no places", flush=True)
PY
exit 0
