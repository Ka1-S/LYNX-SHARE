import sys, re
rows = [l.rstrip("\n") for l in open(sys.argv[1], errors="replace")]; pid = sys.argv[2]
def at(l):
    m = re.search(r"(\d+):(\d+):(\d+)\.(\d+) ", l); return None if m is None else int(m[1]) * 3600 + int(m[2]) * 60 + int(m[3]) + int(m[4]) / 1000
end = [at(l) for l in rows if re.search(r" exit +" + pid + " ", l)]
script = [at(l) for l in rows if "swap-update" in l and " exec " in l]
print("LYNX's end:", end, " the script's start:", script)
if end or script:
    a = min(script or end) - 0.5; b = max(end or script) + 3
    pick = sorted((at(l), l) for l in rows if at(l) is not None and a <= at(l) <= b)
    pick = [x for x in pick if not re.search(r' (ps|awk|perl|sleep|pgrep|seq) (how|parent)', x[1]) and 'signal 20 ' not in x[1]]  # (the watcher's own; SIGCHLD)
    for _, l in pick[:260]: print("  ", l[12:190])
