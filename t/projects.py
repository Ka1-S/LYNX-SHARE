"""projects.py <folder>: the two projects of the instruction count (round 192e, #493), made here, nothing of anybody else's in them.
clips1501.lynx: 12 audio channels, 1,500 audio clips and 1 pattern clip. tempo.lynx: 37 channels (25 audio, 12 generators), 1,351 audio clips, 140 pattern clips,
3 automation clips, the first one moving the tempo: the size of the FL project that is used on the PC and can't be uploaded."""
import json, math, struct, sys, wave
D = sys.argv[1]
w = wave.open(D + '/tone.wav', 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
w.writeframes(b''.join(struct.pack('<hh', *(2 * (int(6000 * math.sin(i * .03)),))) for i in range(44100 * 8))); w.close()
def channel(i, kind):
    c = {"name": "S%d" % i, "instrument": kind, "volume": 0.5, "pan": 0.0, "muted": False, "engineRev": 32, "mixer": 1 + i % 8, "uid": "%016x" % (0x10000000001 + i)}
    if kind == 'audioClip':
        c.update(sample=D + '/tone.wav', samplerSettings={"pitch": 0.0, "attack": 0.0, "decay": 0.0, "sustain": 1.0, "release": 0.0, "stretchBeats": 0.0, "keepPitch": False, "region": [0.0, 1.0],
                                                          "reverse": False, "cut": False, "filter": [20000.0, 0.0, 0], "declickMode": 1})
    return c
def song(channels, patterns, automations, playlist, inserts):
    return {"format": "lynx-project", "version": 1, "savedBy": "0.1.35.1", "beatsLaw190gx": True, "warpLaw190ik": True, "clipNotes190lq": True, "bpm": 120.0, "beatsPerBar": 4,
            "mixerLevelPdc190hq": True, "currentPattern": 0, "channels": channels, "patterns": patterns, "automations": automations, "sfModBase190he": True, "playlist": playlist,
            "clipFadesPerClip": True, "playlistTracks": [], "playlistRowHeight": 48, "arrangements": [{"name": "Arrangement 1"}], "currentArrangement": 0, "mode": "song",
            "mixer": [{"name": "Master" if i == 0 else "Insert %d" % i, "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(inserts + 1)]}
uid = lambda i: "%016x" % (0x20000000000 + i)
audio = lambda i, track, start, ch: [0, track, start, 3840, 0, 1, ch, 0, 0, 1.0, False, 0.0, 0.0, 0.0, False, 1.0, uid(i)]
one = song([channel(i, 'audioClip') for i in range(12)], [{"name": "Pattern 1", "colour": "d9534f", "notes": []}], [],
           [audio(i, i % 12, i // 12 * 3840, i % 12) for i in range(1500)] + [[0, 13, 0, 3840, 0, 0, -1]], 8)
json.dump(one, open(D + '/clips1501.lynx', 'w'))
kinds = ['kick', 'snare', 'hat', 'clap'] + ['synth'] * 8
two = song([channel(i, 'audioClip') for i in range(25)] + [channel(25 + i, k) for i, k in enumerate(kinds)],
           [{"name": "Pattern %d" % p, "colour": "d9534f", "notes": [[240 * n, 200, 25 + (n + p) % 12, 48 + (n * 7 + p) % 24, 0.781] for n in range(64)]} for p in range(20)],
           [{"name": "Tempo", "uid": uid(9000), "target": ["tempo", 0, 0, 0], "points": [[0, 0.2, 0.0], [38400, 0.25, 0.0], [76800, 0.22, 0.0]]}]
           + [{"name": "Volume %d" % k, "uid": uid(9001 + k), "target": ["channelVolume", k, 0, 0], "points": [[0, 0.5, 0.0], [38400, 0.7, 0.0]]} for k in range(2)],
           [audio(i, i % 25, i // 25 * 3840, i % 25) for i in range(1351)] + [[p % 20, 26 + p % 5, p // 5 * 15360, 15360, 0, 0, -1] for p in range(140)]
           + [[0, 32 + k, 0, 76800, 0, 2, k] for k in range(3)], 8)
json.dump(two, open(D + '/tempo.lynx', 'w'))
