#!/usr/bin/env python3
"""takewav192e.py <folder>: the takes that --fulldisk192etest ... takes copied there, read by programs that are not LYNX: Python's wave
(16 and 24 bit) and libsndfile (every format; `pip install soundfile numpy`). Each file has to hold as much as its header says, all of it
the sound that was played. Exit code 1 when one does not."""
import sys
import wave
from pathlib import Path

import numpy as np
import soundfile

bad = 0
files = [f for f in sorted(Path(sys.argv[1]).glob("*.wav")) if f.name != "old.wav"]
for f in files:
    info = soundfile.info(str(f))
    x, rate = soundfile.read(str(f), dtype="float32", always_2d=True)
    i = np.arange(len(x))
    played = np.float32(0.4) * np.sin((i % 44100).astype(np.float32) * np.float32(0.0627)) + np.float32(0.3) * np.sin((i % 30011).astype(np.float32) * np.float32(0.0011))
    off = float(np.abs(np.abs(x) - np.abs(played)[:, None]).max()) if len(x) else 9.0
    there = (f.stat().st_size - 44) // (info.channels * {"PCM_16": 2, "PCM_24": 3, "FLOAT": 4}[info.subtype])
    said = "wave can't read float"
    good = len(x) == there and off < 6.0e-5 and len(x) > 30 * rate
    if info.subtype != "FLOAT":
        with wave.open(str(f)) as w:
            claimed, got = w.getnframes(), len(w.readframes(w.getnframes())) // (w.getnchannels() * w.getsampwidth())
        said = f"wave: header {claimed}, read {got}"
        good = good and claimed == got == there
    print(f"{'ok  ' if good else 'FAIL'} {f.name}: {info.subtype}, {info.channels} channel(s), the file has {there} frames, libsndfile reads {len(x)}, {said}, furthest from what was played {off:.6f}")
    bad += not good
print(f"{len(files)} files, {bad} bad")
sys.exit(1 if bad or len(files) != 7 else 0)
