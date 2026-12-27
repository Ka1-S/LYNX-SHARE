"""render.py <folder of takes and projects by the old code> <renders>: the projects rendered by the published 0.1.35.1 and by the new code"""
import sys
from pathlib import Path
import numpy as np
import soundfile
keep, out = Path(sys.argv[1]), Path(sys.argv[2])
bad = 0
for p in sorted(keep.glob("*.lynx")):
    a, _ = soundfile.read(str(out / f"{p.stem} - 0.1.35.1.wav"), always_2d=True)
    b, _ = soundfile.read(str(out / f"{p.stem} - head.wav"), always_2d=True)
    n = min(len(a), len(b))
    def end(x): # the last frame that is not silent
        k = np.flatnonzero(np.abs(x).max(axis=1) > 1e-6)
        return int(k[-1]) + 1 if len(k) else 0
    diff = float(np.abs(a[:n] - b[:n]).max())
    there = [(f.stat().st_size - 44) // (soundfile.info(str(f)).channels * {"PCM_16": 2, "PCM_24": 3, "FLOAT": 4}[soundfile.info(str(f)).subtype]) for f in sorted(keep.glob(p.stem + " - *.wav"))]
    loaded = [(out / f"{p.stem} - {v}.wav.txt").read_text().replace("\n", " ") for v in ("0.1.35.1", "head")]
    good = diff < 1e-6 and end(a) == end(b) and end(a) >= 30 * 44100 and all("result=OK" in t for t in loaded)
    bad += not good
    print(f"{'ok  ' if good else 'FAIL'} {p.stem}: the takes hold {there} frames; heard until {end(a)} in 0.1.35.1, {end(b)} in the new code, silence after it until {len(a)} and {len(b)}; "
          f"furthest apart {diff:.7f}; {loaded[0]}| {loaded[1]}")
sys.exit(1 if bad else 0)
