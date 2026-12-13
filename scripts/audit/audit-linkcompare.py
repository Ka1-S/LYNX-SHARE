#!/usr/bin/env python3
"""audit-linkcompare.py (round 190wy, lane F): Ableton Link phase offset and tempo propagation between LYNX and a peer.

Inputs (both stamped with the same steady clock, CLOCK_MONOTONIC ns):
  - LYNX's `--linkprobe out.tsv [seconds] [tempoAt]` TSV (src/engine/AuditW6F.cpp): steady_ns, call_late_us, lynx_beat,
    session_tempo, peers, playing, event
  - the peer's TSV (linkpeer.cpp in /mnt/e/lynx-work/190wy/F/linkpeer): steady_ns, beat, tempo, peers, event
Output: the phase offset LYNX − peer (ms, beats folded into ±2 of a 4-beat quantum, peer beat interpolated at LYNX's
block times; rows within 300 ms after a late probe callback are skipped), per tempo, and the tempo propagation times
(peer 'set133' → LYNX session tempo 133; LYNX 'lynx110' → peer tempo 110).

  audit-linkcompare.py compare lynx.tsv peer.tsv [--json out.json]
  audit-linkcompare.py --selftest
"""
import argparse, bisect, json, statistics as st, sys


def rows(path):
    out = []
    for ln in open(path):
        if ln.startswith('#') or ln.startswith('steady'):
            continue
        out.append(ln.rstrip('\n').split('\t'))
    return out


def stats(v):
    if not v:
        return {}
    a = sorted(abs(x) for x in v)
    return {'n': len(v), 'mean_ms': st.mean(v), 'median_ms': st.median(v), 'abs_p99_ms': a[int(.99 * (len(a) - 1))], 'abs_max_ms': a[-1]}


def compare(L, P):
    pt = [int(r[0]) for r in P]
    pb = [float(r[1]) for r in P]
    ptempo = [float(r[2]) for r in P]

    def peer_beat(ns):
        i = bisect.bisect_left(pt, ns)
        if i <= 0 or i >= len(pt):
            return None
        t0, t1, b0, b1 = pt[i - 1], pt[i], pb[i - 1], pb[i]
        if b1 < b0 or t1 - t0 > 5e6:
            return None
        return b0 + (b1 - b0) * (ns - t0) / (t1 - t0)

    res = {}
    ev = {r[6]: int(r[0]) for r in L if len(r) > 6 and r[6]}
    pev = {r[4]: int(r[0]) for r in P if len(r) > 4 and r[4]}
    res['lynx_events_s'] = {k: (v - int(L[0][0])) / 1e9 for k, v in ev.items()}
    late = sorted(float(r[1]) for r in L)
    res['probe_call_late_us'] = {'median': st.median(late), 'p99': late[int(.99 * (len(late) - 1))], 'max': late[-1]}
    if 'set133' in pev:
        t = pev['set133']
        seen = next((int(r[0]) for r in L if int(r[0]) >= t and abs(float(r[3]) - 133) < 0.01), None)
        res['peer_to_lynx_tempo_ms'] = None if seen is None else (seen - t) / 1e6
    if 'lynx110' in ev:
        t = ev['lynx110']
        seen = next((pt[i] for i in range(len(pt)) if pt[i] >= t and abs(ptempo[i] - 110) < 0.01), None)
        res['lynx_to_peer_tempo_ms'] = None if seen is None else (seen - t) / 1e6
    offs, segs, lastlate = [], {}, -1e18
    for r in L:
        if float(r[1]) > 1000:
            lastlate = int(r[0])
        if r[5] != '1' or int(r[0]) - lastlate < 300e6:
            continue
        ns, lb, tempo = int(r[0]), float(r[2]), float(r[3])
        b = peer_beat(ns)
        if b is None or tempo <= 0:
            continue
        i = min(bisect.bisect_left(pt, ns), len(pt) - 1)
        if abs(ptempo[i] - tempo) > 0.01:
            continue
        ms = (((lb - b) + 2.0) % 4.0 - 2.0) * 60000.0 / tempo
        offs.append(ms)
        segs.setdefault(str(round(tempo, 1)), []).append(ms)
    res['phase_lynx_minus_peer'] = stats(offs)
    res['by_tempo'] = {k: stats(v) for k, v in segs.items()}
    return res


def selftest():
    # a peer at 120 bpm and LYNX 0.5 ms behind it (beat smaller by 0.5 ms × 2 beats/s), tempo 133 first seen on the LYNX row 4.5 ms after set133
    P, L = [], []
    for k in range(4000):
        ns = k * 1_000_000
        tempo = 120.0 if k < 2000 else 133.0
        beat = ns / 1e9 * 2.0 if k < 2000 else 4.0 + (ns - 2e9) / 1e9 * 133 / 60
        P.append([str(ns), f'{beat:.6f}', f'{tempo:.4f}', '1', 'set133' if k == 2000 else ''])
    for k in range(0, 4000, 2):
        ns = k * 1_000_000 + 500_000
        tempo = 120.0 if ns < 2_003_000_000 else 133.0
        beat = ns / 1e9 * 2.0 if ns < 2e9 else 4.0 + (ns - 2e9) / 1e9 * 133 / 60
        beat -= 0.0005 * tempo / 60
        L.append([str(ns), '10.0', f'{beat:.6f}', f'{tempo:.4f}', '1', '1', ''])
    r = compare(L, P)
    ok = abs(r['by_tempo']['120.0']['median_ms'] + 0.5) < 0.01 and abs(r['peer_to_lynx_tempo_ms'] - 4.5) < 0.01
    print('selftest', 'ok' if ok else 'FAILED', json.dumps({'120': r['by_tempo']['120.0']['median_ms'], 'prop': r['peer_to_lynx_tempo_ms']}))
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('cmd', nargs='?')
    ap.add_argument('lynx', nargs='?')
    ap.add_argument('peer', nargs='?')
    ap.add_argument('--json')
    ap.add_argument('--selftest', action='store_true')
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if a.cmd != 'compare' or not a.lynx or not a.peer:
        ap.print_help()
        return 2
    r = compare(rows(a.lynx), rows(a.peer))
    print(json.dumps(r, indent=1))
    if a.json:
        json.dump(r, open(a.json, 'w'), indent=1)
    return 0


if __name__ == '__main__':
    sys.exit(main())
