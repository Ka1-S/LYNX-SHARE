"""counted.py <out folder>...: the dumps of count.sh, 45 edits of each kind in a row (the first five of each are left out, as in the program itself)"""
import glob, re, sys
for to in sys.argv[1:]:
    parts = {}
    for f in glob.glob(to + '/cg*'):
        t = open(f, errors='replace').read(); m = re.search(r'^part: (\d+)', t, re.M); s = re.search(r'^(?:totals|summary): (\d+)', t, re.M)
        parts[int(m.group(1)) if m else 10 ** 6] = int(s.group(1)) if s else 0
    n = [parts[k] for k in sorted(parts)]
    while n and n[0] == 0: n.pop(0)                       # (what was before the first edit)
    print('%s: %d edits counted' % (to, len(n)))
    if len(n) != 180: print('FAIL not 180 edits:', n[:5], n[-5:]); continue
    for k, what in enumerate(("a pattern's colour", "a channel's name", 'an audio clip moved', 'a pattern clip moved')):
        z = sorted(n[k * 45 + 5:k * 45 + 45]); print('  %-22s median %9d  least %9d  most %9d' % (what, z[len(z) // 2], z[0], z[-1]))
