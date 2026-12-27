"""blocks.py <name=folder>...: the dumps of fb.cpp, one audio block each"""
import glob, re, sys
got = {}
for a in sys.argv[1:]:
    v, to = a.split('=')
    for f in glob.glob(to + '/cg*'):
        t = open(f, errors='replace').read(); m = re.search(r'^desc: Trigger: Client Request: (.*)$', t, re.M); s = re.search(r'^(?:totals|summary): (\d+)', t, re.M)
        if m and s: got.setdefault(m.group(1), {}).setdefault(v, []).append(int(s.group(1)))
for what in sorted(got):
    print(what)
    for v, n in got[what].items(): n.sort(); print('  %-16s %3d blocks, median %9d  most %9d' % (v, len(n), n[len(n) // 2], n[-1]))
if len(got) != 8: print('FAIL %d kinds, not 8' % len(got))
