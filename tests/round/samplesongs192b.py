#!/usr/bin/env python3
"""Round 192b: two projects for the real-time export's memory and window rows, made from a project LYNX wrote (its big200, --perfgen).

  python3 samplesongs192b.py <big200.lynx> <folder>

samples.lynx: 100 sampler channels, each with a stereo file of its own of 20 s (about 700 MB in memory), every third one normalized, turned over and faded (LYNX works
those out into a sample of their own). stretch.lynx: 12 sampler channels with a file of 60 s each that keep their pitch at another length. No effects: the memory is the samples'."""
import copy, json, math, struct, sys, wave
from pathlib import Path

base, folder = json.loads(Path(sys.argv[1]).read_text()), Path(sys.argv[2]).resolve()


def sound(path, seconds, seed):
    rate, period = 44100, 4410
    loop = b"".join(struct.pack("<hh", int(9000 * math.sin(2 * math.pi * (3 + seed % 40) * i / period)), int(7000 * math.sin(2 * math.pi * (5 + seed % 31) * i / period))) for i in range(period))
    with wave.open(str(path), "wb") as w:
        w.setparams((2, 2, rate, 0, "NONE", ""))
        w.writeframes(struct.pack("<hh", seed + 1, -seed - 1) + loop * (seconds * rate // period))  # (each file its own)


def project(name, count, seconds, sampler):
    here = folder / name
    here.mkdir(parents=True, exist_ok=True)
    s = copy.deepcopy(base)
    model = next(c for c in s["channels"] if c["instrument"] == "sampler")
    s["automations"], s["channels"], notes = [], [], []
    s["mixer"] = [{**t, "effects": [], "sends": [], **({"toMaster": True} if i else {})} for i, t in enumerate(s["mixer"][:10])]
    for i in range(count):
        file = here / f"sound{i}.wav"
        sound(file, seconds, i)
        s["channels"].append({**model, "name": f"Sound {i + 1}", "sample": str(file), "mixer": 1 + i % 8, "volume": 0.1, **({"sampler": sampler(i)} if sampler(i) else {})})
        notes.append([960 * (i % 16), 480, i, 60, 0.6])
    notes.sort()
    s["patterns"] = [{**s["patterns"][0], "notes": notes}]
    clip = next(c for c in s["playlist"] if isinstance(c, list) and c[0] == 0)
    s["playlist"] = [[0, 0, 0, 15360, 0, 0, -1][:len(clip)]] if len(clip) >= 4 else [clip]
    (folder / f"{name}.lynx").write_text(json.dumps(s))
    print(f"{name}: {count} channels, {count * seconds * 44100 * 8 / 1e6:.0f} MB of samples as 32-bit stereo")


project("samples", 100, 20, lambda i: {"precomputed": {"normalize": True, "reversePolarity": True, "fadeOut": 300}} if i % 3 == 0 else None)
project("stretch", 12, 60, lambda i: {"stretchBeats": 100.0 + i, "keepPitch": True})
