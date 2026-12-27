import sys, numpy as np
def load(p):
    a=np.fromfile(p,dtype=np.float32); a=a[:len(a)//2*2].reshape(-1,2); k=np.flatnonzero(np.abs(a).sum(1))[0]; return a[k:]
ref=load(sys.argv[1])
for p in sys.argv[2:]:
    b=load(p); i=j=0; same=0; jumps=[]; lost=0; W=1024; end=20*44100
    while i<min(len(ref),end) and j<len(b):
        n=min(len(ref)-i,len(b)-j,end-i); d=np.flatnonzero((ref[i:i+n]!=b[j:j+n]).any(1))
        if len(d)==0: same+=n; break
        same+=d[0]; i+=d[0]; j+=d[0]; hit=None
        # one of the two lost some blocks here: go on where the next 1024 frames are the same again
        for s in range(0,60000):
            for x,y in ((s,0),(0,s)):
                if i+x+W<=len(ref) and j+y+W<=len(b) and (ref[i+x]==b[j+y]).all() and np.array_equal(ref[i+x:i+x+W],b[j+y:j+y+W]) and np.abs(ref[i+x:i+x+W]).max()>0: hit=(x,y); break
            if hit: break
        if not hit:
            i+=64; j+=64; lost+=64; continue
        jumps.append((round(i/44100,2),)+hit); i+=hit[0]; j+=hit[1]
    print('%s: %.2f s the same bit for bit, %d frames without a match, blocks left out at %s'%(p.split('work-')[1].split('/')[0], same/44100, lost, jumps))
