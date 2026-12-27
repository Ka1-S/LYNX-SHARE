#!/usr/bin/env python3
"""null192e.py <a> <b> <name>: two raw float dumps or two WAVs of the same length: the difference against the first one's level."""
import array, os, struct, sys, math
def read (p):
    d = open (p, 'rb').read()
    if p.endswith ('.f32'):
        a = array.array ('f'); a.frombytes (d[:len (d) // 4 * 4]); return a
    fmt = None; at = 12; data = b''
    while at + 8 <= len (d):
        n = struct.unpack ('<I', d[at + 4:at + 8])[0]
        if d[at:at + 4] == b'fmt ': fmt = struct.unpack ('<HHIIHH', d[at + 8:at + 24])
        if d[at:at + 4] == b'data': data = d[at + 8:at + 8 + n]
        at += 8 + n + (n & 1)
    bits = fmt[5]
    if bits == 32: a = array.array ('f'); a.frombytes (data); return a
    if bits == 16: a = array.array ('h'); a.frombytes (data); return array.array ('f', (x / 32768.0 for x in a))
    return array.array ('f', (int.from_bytes (data[i:i + 3], 'little', signed = True) / 8388608.0 for i in range (0, len (data) - 2, 3)))
a, b, name = sys.argv[1:4]
if not (os.path.exists (a) and os.path.exists (b)):
    print ('MISSING', name, a if not os.path.exists (a) else b); sys.exit (2)
x, y = read (a), read (b)
peak = max ((abs (v) for v in x), default = 0.0)
if x == y and peak > 0.001:
    print (f'same    {name}: {len (x)} values, bit-identical, peak {peak:.3f}'); sys.exit (0)
worst = 0.0; first = -1; total = 0.0; whole = 0.0
for i in range (min (len (x), len (y))):
    d = abs (x[i] - y[i])
    if d > 0.0 and first < 0: first = i
    worst = max (worst, d); total += d * d; whole += x[i] * x[i]
print (f'DIFFERS {name}: {len (x)} / {len (y)} values, peak {peak:.3f}, worst {20 * math.log10 (max (worst, 1e-12)):.1f} dBFS, '
       f'rms against the first {10 * math.log10 (max (total, 1e-24) / max (whole, 1e-24)):.1f} dB, from value {first}')
sys.exit (1)
