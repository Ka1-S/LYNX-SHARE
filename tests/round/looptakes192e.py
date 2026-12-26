#!/usr/bin/env python3
"""looptakes192e.py <base report> <head report>: the same cases, line by line. A recorded note may lie one tick off (its time comes
from the clock of the check); everything else has to be the same. Where the selection moved during the recording, the audio clips
may differ from the base's: there every click has to lie where it was heard (the head's "placed" line)."""
import re, sys
def cases (p):
    out = {}; name = None
    for line in open (p, encoding = 'utf-8'):
        line = line.rstrip()
        if line.startswith ('== '): name = line[3:]; out[name] = []
        elif name is not None and not line.startswith ('result='): out[name].append (line)
    return out
def same (a, b):
    if a == b: return True
    if not (a.startswith ('pattern ') and b.startswith ('pattern ') and '@' in a): return False
    x, y = (re.findall (r'(\d+)@(\d+)\+(\d+)(m?)', t) for t in (a, b))
    return a.split (':')[0] == b.split (':')[0] and len (x) == len (y) and all (
        p[0] == q[0] and p[3] == q[3] and abs (int (p[1]) - int (q[1])) <= 1 and abs (int (p[2]) - int (q[2])) <= 1 for p, q in zip (x, y))
def placed (lines):
    m = [re.match (r'placed: (\d+) of (\d+) ', l) for l in lines]
    return next (((int (x[1]), int (x[2])) for x in m if x), (0, 0))
base, head = cases (sys.argv[1]), cases (sys.argv[2])
bad = moved = misplaced = roll = 0
if not base or base.keys() != head.keys():
    print ('FAIL not the same cases:', len (base), 'and', len (head)); bad = 1
for name in base:
    a, b = base[name], head.get (name, [])
    own_ok = any (l.startswith ('ok ') for l in b)
    if not own_ok: bad = 1; print ('FAIL', name, '(head alone):', ' / '.join (l[:700] for l in b if l.startswith (('FAIL', 'notes:', 'error', 'no device'))))
    if 'not in this version' in a: roll += 1; continue
    if 'moved while recording' in name:
        moved += 1
        (was, clicks), (now, all_) = placed (a), placed (b)
        misplaced += was < clicks
        if now != all_ or all_ < 20: bad = 1; print ('FAIL', name, f'(head: {now} of {all_} clicks where they were heard, base {was} of {clicks})')
        own = lambda l: l.startswith (('audio clip', 'placed:', 'ok ', 'FAIL '))
        a, b = [l for l in a if not own (l)], [l for l in b if not own (l)]
    wrong = [(x, y) for x, y in zip (a, b) if not same (x, y)]
    if wrong or len (a) != len (b):
        bad = 1; print ('FAIL', name, f'({len (a)} and {len (b)} lines)')
        for x, y in wrong[:6]: print ('   base:', x[:300]); print ('   head:', y[:300])
if moved < 60 or roll < 60: bad = 1; print ('FAIL only', moved, 'cases moved,', roll, 'with the Piano roll')
print (f'{len (base)} cases compared,', 'all the same' if not bad else 'NOT the same')
print (f'{roll} of them (the Piano roll\'s selection) are not in the base: the head alone')
print (f'{moved} of them moved the selection while recording; the base puts clicks of {misplaced} of these in the wrong place')
sys.exit (bad)
