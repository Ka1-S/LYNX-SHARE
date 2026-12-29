#!/usr/bin/env python3
"""Round 195o: the rows of one host/guest pair from their result folders (tests/round/live195o.sh host | guest).
  live195o_report.py <host out> <guest out>   -> a table on stdout
Times of the two machines are compared directly (both keep NTP time; GitHub's runners are within a millisecond)."""
import os, re, statistics, sys
H, G = sys.argv[1:3]
def lines(d, f):
    p = os.path.join(d, f)
    return [l.rstrip("\n") for l in open(p, errors="replace")] if os.path.exists(p) else []
def rows(d): return {l.split()[0]: " ".join(l.split()[1:]) for l in lines(d, "rows.tsv") if l.strip()}
def clicks(d, who):
    out = []
    for l in lines(d, f"clicks-{who}.tsv"):
        f = l.split(); out.append((float(f[0]), " ".join(f[1:])))
    return out
def changes(d, f):
    out = []
    for l in lines(d, f):
        f2 = l.split()
        if len(f2) >= 3 and f2[1] != "start": out.append((float(f2[0]), f2[1], f2[2]))
    return out
def first(chs, cell, after, before=1e18):
    for t, c, _ in chs:
        if c == cell and after <= t < before: return t
    return None
def ms(x): return "-" if x is None else f"{x * 1000:.0f} ms"
def med(v):
    v = [x for x in v if x is not None]
    return "-" if not v else f"median {statistics.median(v) * 1000:.0f} ms, max {max(v) * 1000:.0f} ms ({len(v)} of 10)"
hr, gr = rows(H), rows(G); hc, gc = clicks(H, "host"), clicks(G, "guest")
hs, gs = changes(H, "steps-host.tsv"), changes(G, "steps-guest.tsv")
print("| row | value |\n|---|---|")
for k in ("host_room_open_s", "first_quit_s", "first_quit"):
    if k in hr: print(f"| host: {k} | {hr[k]} |")
for k in ("knock_s", "join_live_s", "samples_all_s"):
    if k in gr: print(f"| guest: {k} | {gr[k]} |")
# P1: host clicks Track 2, the guest's echo on Track 3 comes back
rtt, one = [], []
for t, what in hc:
    m = re.match(r"click T2:(\d+)", what)
    if not m: continue
    k = m.group(1)
    a = first(hs, f"T3:{k}", t); rtt.append(None if a is None else a - t)
    b = first(gs, f"T2:{k}", t); one.append(None if b is None else b - t)
print(f"| edit host -> guest (one way, two clocks) | {med(one)} |")
print(f"| edit round trip host -> guest -> host (host clock, incl. the guest's reaction) | {med(rtt)} |")
g2h = []
for t, what in gc:
    m = re.match(r"click T4:(\d+)", what)
    if m: a = first(hs, f"T4:{m.group(1)}", t); g2h.append(None if a is None else a - t)
print(f"| edit guest -> host (one way, two clocks) | {med(g2h).replace('of 10', 'of 5')} |")
# P3 chat
def chat(sender, sc, receiver, name):
    t = next((t for t, w in sc if w == "chat sent"), None)
    hs2 = changes(receiver, f"hint-{name}.tsv")
    a = next((x for x, _, _ in hs2 if t is not None and x > t), None)
    txt = " ".join(lines(receiver, f"{name}-chat-in.txt"))
    return t, (None if a is None or t is None else a - t), ("hello" in txt.lower())
t, lat, seen = chat(H, hc, G, "guest")
print(f"| chat host -> guest: hint bar changed after | {ms(lat)}; text read on the guest's screen: {'yes' if seen else 'NO'} |")
t, lat, seen = chat(G, gc, H, "host")
print(f"| chat guest -> host: hint bar changed after | {ms(lat)}; text read on the host's screen: {'yes' if seen else 'NO'} |")
# P4 undo per user: host added T5:44, guest added T6:44 and pressed Ctrl+Z
def final_changed(chs, cell): return len([1 for _, c, _ in chs if c == cell])
z = next((t for t, w in gc if w == "ctrl+z"), None)
print(f"| undo per user: host's clip (T5) changes seen host/guest | {final_changed(hs, 'T5:44')}/{final_changed(gs, 'T5:44')} (1/1 = kept) |")
print(f"| undo per user: guest's clip (T6) changes seen host/guest | {final_changed(hs, 'T6:44')}/{final_changed(gs, 'T6:44')} (2/2 = added and undone everywhere) |")
if z:
    a = [t for t, c, _ in hs if c == "T6:44" and t > z]
    print(f"| undo reached the host after | {ms(a[0] - z) if a else '-'} |")
# P5 reconnect
cut = next((t for t, w in gc if w == "cut"), None); back = next((t for t, w in gc if w == "back"), None)
if cut and back:
    ts = [(float(l.split()[0]), " ".join(l.split()[1:])) for l in lines(G, "titles-guest.tsv") if l.strip()]
    rec = next((t for t, x in ts if cut < t and "Reconnecting" in x), None)
    live = next((t for t, x in ts if back < t and x.endswith("[LIVE]")), None)
    print(f"| guest cut off for {back - cut:.0f} s: 'Reconnecting...' shown after | {ms(None if rec is None else rec - cut)} |")
    print(f"| back on line -> [LIVE] again after | {ms(None if live is None else live - back)} |")
    a = first(hs, "T8:44", cut); b = first(gs, "T7:44", cut)
    print(f"| guest's offline edit reached the host | {ms(None if a is None else a - back)} after the line came back |")
    print(f"| host's edit made during the cut reached the guest | {ms(None if b is None else b - back)} after the line came back |")
    ht = [(float(l.split()[0]), " ".join(l.split()[1:])) for l in lines(H, "titles-host.tsv") if l.strip()]
    print(f"| host's titles during the session | {'; '.join(x for _, x in ht)} |")
    print(f"| guest's titles during the session | {'; '.join(x for _, x in ts)} |")
# P7: ten undos, each 2 s after its clip: from Ctrl+Z to the clip's going on the host
uz = []
for t, w in gc:
    m = re.match(r"undo (T6:\d+)", w)
    if m: a = first(hs, m.group(1), t); uz.append(None if a is None else a - t)
if uz: print(f"| undo reached the host (10 tries) | {med(uz)} |")
# P6: a 5 s hiccup must pass without a notice or a reconnect
hic = next((t for t, w in gc if w == "hiccup"), None)
if hic:
    ts = [(float(l.split()[0]), " ".join(l.split()[1:])) for l in lines(G, "titles-guest.tsv") if l.strip()]
    bad = [x for t, x in ts if hic <= t < hic + 25 and ("Reconnecting" in x or "Waiting" in x)]
    print(f"| a 5 s hiccup: notices or reconnects in the 25 s after it | {len(bad)} ({'none' if not bad else bad[0]}) |")
# media
m = [l.split(None, 2) for l in lines(G, "media-guest.tsv") if l.strip()]
j = float(gr.get("guest_join_at", "0") or 0)
print(f"| files arriving on the guest | {len(m)}: " + ", ".join(f"{os.path.basename(x[2])} ({int(x[1]) // 1024} KiB)" for x in m) + " |")
