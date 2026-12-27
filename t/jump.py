#!/usr/bin/env python3
"""jump.py: the same measure for something that isn't an edit: a click on the Playlist's ruler while the clip sounds (the play head jumps)"""
S=os.path.dirname(os.path.abspath(__file__))
s=open(S+'/clipedits192e.py').read()
i=s.index("CASES = ["); j=s.index("marks = []")
s=s[:i]+"""CASES = [('jump-%d' % x, (lambda x: lambda: press(x, 199))(x), 0.0) for x in (764, 780, 797, 828, 845, 860)] if ONLY == ['jump'] else [('drag-%d' % n, (lambda n: lambda: drag(900, Y, [(900 + 2 * i, Y) for i in range(1, n)]))(n), -4.0) for n in (13, 17, 21, 25)]
ONLY = []
"""+s[j:]
s=s.replace("key('Control_L+z')","None if name.startswith('jump') else key('Control_L+z')")
# how long is it louder than 1.2x?
s=s.replace("    ok = loud < 1.2;","    over = sum(rms(i, 88) > 1.2 * one for i in range(index(a), index(f), 88)) * 88 / 44.1; lines.append('info %s: louder than 1.2x for %.0f ms' % (name, over))\n    ok = loud < 1.2;")
exec(compile(s, S+'/clipedits192e.py', 'exec'))
