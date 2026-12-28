#!/usr/bin/env python3
"""The project of round 195o's live-session checks: four sampler channels on real WAV files (11 MB: a short hit, a tone
loop FLAC packs well, noise it does not, a long 24-bit stereo take) and, with --plugin, a channel on LYNX Test Synth (VST3),
which the guest does not have (its part reaches the guest as a stand-in).
  live195o_project.py <folder> [--plugin]   -> <folder>/live195o.lynx"""
import json, math, os, random, struct, sys, wave
to = sys.argv[1]; plugin = "--plugin" in sys.argv[2:]
os.makedirs(os.path.join(to, "Samples"), exist_ok=True)
def wav(name, seconds, channels, width, fn):
    rate = 48000; n = int(seconds * rate); path = os.path.join(to, "Samples", name)
    with wave.open(path, "wb") as w:
        w.setnchannels(channels); w.setsampwidth(width); w.setframerate(rate)
        frames = bytearray(); top = (1 << (8 * width - 1)) - 1
        for i in range(n):
            for c in range(channels):
                v = max(-1.0, min(1.0, fn(i / rate, c)))
                frames += int(v * top).to_bytes(width, "little", signed=True)
        w.writeframes(bytes(frames))
    return path
rng = random.Random(195)
def plugin_id():
    # JUCE's identifier of the scanned plug-in (format-name-hash of its file-uid), read from the host's plugins.xml when given
    import re
    xml = os.environ.get("PLUGINS_XML", "")
    if xml and os.path.exists(xml):
        for m in re.finditer(r"<PLUGIN [^>]*>", open(xml, errors="replace").read()):
            tag = m.group(0); a = dict(re.findall(r'(\w+)="([^"]*)"', tag))
            if a.get("name") == "LYNX Test Synth" and a.get("format") == "VST3":
                h = 0
                for ch in a.get("file", a.get("fileOrIdentifier", "")): h = (31 * h + ord(ch)) & 0xffffffff
                return f"VST3-LYNX Test Synth-{h:x}-{int(a['uniqueId'], 16):x}"
    return "VST3-LYNX Test Synth-0-40cc1abb"
kick = wav("kick.wav", 0.3, 1, 2, lambda t, c: math.sin(2 * math.pi * (50 + 120 * math.exp(-t * 30)) * t) * math.exp(-t * 9))
loop = wav("loop.wav", 8, 2, 2, lambda t, c: 0.3 * (math.sin(2 * math.pi * 220 * t) + math.sin(2 * math.pi * (277.2 if c else 329.6) * t)))
noise = wav("noise.wav", 10, 1, 2, lambda t, c: rng.uniform(-0.5, 0.5))
take = wav("take.wav", 30, 2, 3, lambda t, c: 0.4 * math.sin(2 * math.pi * (196 + 3 * math.sin(t * 5)) * t) + rng.uniform(-0.02, 0.02))
channels = []
for i, (name, path, colour) in enumerate([("Kick", kick, "d9534f"), ("Loop", loop, "f0ad4e"), ("Noise", noise, "5bc0de"), ("Take", take, "5cb85c")]):
    channels.append({"name": name, "instrument": "sampler", "sample": os.path.abspath(path), "volume": 0.78, "pan": 0.0, "muted": False, "mixer": i + 1, "colour": colour})
if plugin:
    channels.append({"name": "LYNX Test Synth", "instrument": "plugin", "volume": 0.78125, "pan": 0.0, "muted": False, "mixer": 5,
                     "plugin": {"id": plugin_id(), "name": "LYNX Test Synth", "state": ""}})
notes = [[t, 240, 0, 60, 0.78] for t in (0, 960, 1920, 2880)] + [[0, 240, 1, 60, 0.78], [1920, 240, 2, 60, 0.5], [480, 240, 3, 60, 0.7]]
if plugin:
    notes += [[t * 480, 400, 4, 60 + (0, 4, 7, 12, 7, 4, 0, -5)[t], 0.78] for t in range(8)]
mixer = [{"name": "Master", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}]
mixer += [{"name": f"Insert {i}", "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(1, 6)]
song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 124.0, "beatsPerBar": 4, "currentPattern": 0, "channels": channels,
        "patterns": [{"name": "Beat", "colour": "d9534f", "notes": notes}], "automations": [], "playlist": [[0, 0, 0, 3840, 0, 0, -1]],
        "mixer": mixer, "mode": "pattern"}
with open(os.path.join(to, "live195o.lynx"), "w") as f:
    json.dump(song, f, indent=1)
print(os.path.join(to, "live195o.lynx"))
