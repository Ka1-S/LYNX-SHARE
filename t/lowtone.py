#!/usr/bin/env python3
"""lowtone.py <LYNX> <out> <name> <ahead> jump|drag: a 50.07 Hz tone at -3 dB: how sharp is the change of place, by a click on the ruler or by a sideways drag and its undo"""
import sys, os
S=os.path.dirname(os.path.abspath(__file__)); KINDCASE=sys.argv[5]
s=open(S+'/clipedits192e.py').read()
def r(a,b):
    global s
    assert s.count(a)==1,(a,s.count(a)); s=s.replace(a,b)
r("RATE, TONE, GAP = 44100, 3.0, 1.0","RATE, TONE, GAP = 44100, 1000.0, 1.0")
r("FIRST, SLOPE = 200.0, 20.0","FIRST, SLOPE = 50.07, 0.0")
r("int(9000 * g * math.sin(ph))","int(23197 * g * math.sin(ph))")
i=s.index("CASES = ["); j=s.index("marks = []")
s=s[:i]+("""CASES = [('jump-%d' % x, (lambda x: lambda: press(x, 199))(x), 0.0) for x in (764, 783, 797, 811, 828, 845, 860)]""" if KINDCASE=='jump' else """CASES = [('drag-%d' % n, (lambda n: lambda: drag(900, Y, [(900 + 2 * i, Y) for i in range(1, n)]))(n), 0.0) for n in (17, 25, 33, 17, 25, 33, 17)]""")+"\nONLY = []\n"+s[j:]
if KINDCASE=='jump': r("key('Control_L+z')","press(770, 199)")
s=s[:s.index("v = array.array('f')")]+"""
import numpy as np
x=np.fromfile(raw,dtype=np.float32); x=x[:len(x)//2*2][0::2].astype(float)
clock=[tuple(map(float,l.split())) for l in open(raw+'.clock') if len(l.split())==2]; ct=[k[0] for k in clock]
def index(t):
    i=min(max(1,bisect.bisect(ct,t)),len(ct)-1); (t0,f0),(t1,f1)=clock[i-1],clock[i]; return int(f0+(f1-f0)*(t-t0)/max(1e-9,t1-t0))
w=2*math.pi*FIRST/RATE; spec=np.hanning(1025); spec/=spec.sum()
for name,want,a,b,c,e,f in marks:
    amp=np.sqrt(2)*np.median([q for q in (np.sqrt(np.mean(x[i:i+882]**2)) for i in range(0,len(x)-882,882)) if q>1e-3])
    for what,p,q in (('',a,c),(' second',c,f)):
        z=x[index(p):index(q)]/amp
        d2=np.abs(np.diff(z,2)).max(); d1=np.abs(np.diff(z)).max()
        # what is above ~1 kHz (a third-order difference would favour the top): fourier of the 46 ms around the sharpest place
        k=int(np.abs(np.diff(z,2)).argmax()); seg=z[max(0,k-1024):k+1024]; F=np.abs(np.fft.rfft(seg*np.hanning(len(seg)))); fr=np.fft.rfftfreq(len(seg),1/RATE)
        hi=math.sqrt((F[fr>1000]**2).sum()/(F**2).sum())
        print('%s%s: steepest %.4f a sample (the tone %.4f), sharpest bend %.4f, above 1 kHz %.1f dB under the tone, loudest %.2fx'%(name,what,d1,w,d2,20*math.log10(max(hi,1e-9)),np.abs(z).max()))
"""
exec(compile(s, S+'/clipedits192e.py', 'exec'))
