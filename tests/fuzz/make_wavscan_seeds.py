#!/usr/bin/env python3
"""Seeds for the header scans' fuzzer (tests/fuzz/fuzz_wavscan.cpp, round 196t) and the compressed formats JUCE's and LYNX's
readers had no seed for (fuzz_juceaudio, fuzz_audio): small files built here byte by byte, or encoded from a 0.1 s sine by
ffmpeg (FLAC, Ogg Vorbis, MP3, WavPack). Nothing is taken from anyone's file.

    python3 tests/fuzz/make_wavscan_seeds.py [ffmpeg]       writes tests/fuzz/seeds/{wavscan,juceaudio,audio}/...

The first byte of a wavscan / audio seed picks the reader (see the harnesses)."""
import math, os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SEEDS = os.path.join(HERE, "seeds")
RATE, FRAMES = 8000, 400


def pcm16(frames=FRAMES, channels=1):
    return b"".join(struct.pack("<h", int(8000 * math.sin(i * 0.2))) * channels for i in range(frames))


def chunk(tag, body, big=False):
    size = struct.pack(">I" if big else "<I", len(body))
    return tag + size + body + (b"\0" if len(body) & 1 else b"")


def wav(fmt_body, data, extra=b"", riff=b"RIFF", ds64=None):
    body = b"WAVE" + (chunk(b"ds64", ds64) if ds64 else b"") + chunk(b"fmt ", fmt_body) + extra + chunk(b"data", data)
    return riff + struct.pack("<I", 0xFFFFFFFF if ds64 else len(body)) + body


def fmt(tag, channels, bits, rate=RATE):
    block = channels * bits // 8
    return struct.pack("<HHIIHH", tag, channels, rate, rate * block, block, bits)


def fmt_ext(channels, bits, sub_format_tag):
    guid = struct.pack("<H", sub_format_tag) + bytes.fromhex("000000001000800000aa00389b71")
    return fmt(0xFFFE, channels, bits) + struct.pack("<HHI", 22, bits, 3 if channels == 2 else 4) + guid


def cue_chunks():
    cue = struct.pack("<I", 2) + b"".join(struct.pack("<II4sIII", i + 1, at, b"data", 0, 0, at) for i, at in enumerate((0, 200)))
    labl = b"".join(chunk(b"labl", struct.pack("<I", i + 1) + name + b"\0") for i, name in enumerate((b"Intro", b"Drop")))
    ltxt = chunk(b"ltxt", struct.pack("<II4sHHHH", 2, 100, b"rgn ", 0, 0, 0, 0))
    info = chunk(b"INAM", b"Seed\0") + chunk(b"IART", b"LYNX\0")
    smpl = struct.pack("<9I", 0, 0, 125000, 60, 0, 0, 0, 1, 0) + struct.pack("<6I", 0, 0, 50, 350, 0, 0)
    acid = struct.pack("<IHHfIHHf", 0x13, 60, 0x8000, 0.0, 4, 4, 4, 120.0)
    return (chunk(b"cue ", cue) + chunk(b"LIST", b"adtl" + labl + ltxt) + chunk(b"LIST", b"INFO" + info)
            + chunk(b"smpl", smpl) + chunk(b"acid", acid))


def ext80(rate):
    exponent, mantissa = 16383 + 63, int(rate)
    while mantissa < (1 << 63):
        mantissa <<= 1
        exponent -= 1
    return struct.pack(">HQ", exponent, mantissa)


def aiff(aifc=False):
    data = b"".join(struct.pack(">h", int(8000 * math.sin(i * 0.2))) for i in range(FRAMES))
    comm = struct.pack(">hIh", 1, FRAMES, 16) + ext80(RATE) + ((b"NONE" + b"\x0enot compressed\0") if aifc else b"")
    marks = [(1, 0, b"Start"), (2, 100, b"Loop A"), (3, 300, b"Loop B")]
    mark = struct.pack(">H", len(marks)) + b"".join(
        struct.pack(">HI", i, at) + bytes([len(n)]) + n + (b"" if (len(n) + 1) % 2 == 0 else b"\0") for i, at, n in marks)
    inst = struct.pack(">bbbbbbh", 60, 0, 0, 127, 0, 127, 0) + struct.pack(">hhh", 1, 2, 3) + struct.pack(">hhh", 0, 0, 0)
    body = ((b"AIFC" + chunk(b"FVER", struct.pack(">I", 0xA2805140), True)) if aifc else b"AIFF") + chunk(b"COMM", comm, True) \
        + chunk(b"MARK", mark, True) + chunk(b"INST", inst, True) + chunk(b"NAME", b"Seed", True) \
        + chunk(b"SSND", struct.pack(">II", 0, 0) + data, True)
    return b"FORM" + struct.pack(">I", len(body)) + body


def flac_meta(blocks):
    """fLaC + metadata blocks (type, body), the last one flagged, then no frames (the scans read no audio)."""
    out = b"fLaC"
    for i, (t, body) in enumerate(blocks):
        out += bytes([t | (0x80 if i == len(blocks) - 1 else 0)]) + struct.pack(">I", len(body))[1:] + body
    return out


def streaminfo():
    v = (RATE << 44) | (0 << 41) | (15 << 36) | FRAMES
    return struct.pack(">HH", 4096, 4096) + b"\0\0\0\0\0\0" + struct.pack(">Q", v) + b"\0" * 16


def cuesheet():
    tracks = b""
    for number, offset in ((1, 0), (2, 200), (255, FRAMES)):
        idx = [] if number == 255 else [(0, 0), (1, 10)]
        tracks += struct.pack(">Q", offset) + bytes([number]) + b"ABCDEFGHIJKL" + b"\0" * 14 + bytes([len(idx)])
        tracks += b"".join(struct.pack(">Q", o) + bytes([n]) + b"\0\0\0" for n, o in idx)
    return b"\0" * 128 + struct.pack(">Q", 0) + b"\0" * 259 + bytes([3]) + tracks


def vorbis_comment():
    items = [b"TITLE=Seed", b"ARTIST=LYNX", b"CUE_TRACK01_INDEX01=00:00:00"]
    return struct.pack("<I", 4) + b"LYNX" + struct.pack("<I", len(items)) + b"".join(struct.pack("<I", len(x)) + x for x in items)


def write(folder, name, data):
    os.makedirs(os.path.join(SEEDS, folder), exist_ok=True)
    with open(os.path.join(SEEDS, folder, name), "wb") as f:
        f.write(data)


def main():
    ffmpeg = sys.argv[1] if len(sys.argv) > 1 else "ffmpeg"
    plain = wav(fmt(1, 1, 16), pcm16())
    marked = wav(fmt(1, 1, 16), pcm16(), cue_chunks())
    rf64 = wav(fmt(1, 1, 16), pcm16(), riff=b"RF64", ds64=struct.pack("<QQQI", 36 + 2 * FRAMES, 2 * FRAMES, FRAMES, 0))
    f64 = wav(fmt_ext(2, 64, 3), b"".join(struct.pack("<dd", math.sin(i * 0.2), -math.sin(i * 0.2)) for i in range(64)))
    f32 = wav(fmt(3, 1, 32), b"".join(struct.pack("<f", math.sin(i * 0.2)) for i in range(64)))
    p24 = wav(fmt_ext(2, 24, 1), b"".join(struct.pack("<i", int(4e6 * math.sin(i * 0.2)))[:3] * 2 for i in range(64)))
    flac = flac_meta([(0, streaminfo()), (4, vorbis_comment()), (5, cuesheet())])
    crashed = bytearray(marked)
    crashed[4:8] = b"\0\0\0\0"  # (a take left by a crash: the RIFF and data sizes were never written)
    crashed[crashed.index(b"data") + 4:crashed.index(b"data") + 8] = b"\0\0\0\0"
    seeds = {
        "0-aiff-marks": (0, aiff()), "0-aifc-marks": (0, aiff(True)),
        "1-flac-cuesheet": (1, flac),
        "2-wav-tags": (2, marked), "2-aiff-tags": (2, aiff()), "2-flac-tags": (2, flac), "2-rf64": (2, rf64),
        "3-wav": (3, plain), "3-rf64": (3, rf64), "3-aiff": (3, aiff()), "3-float64": (3, f64),
        "4-wav-cues": (4, marked),
        "5-float64-ext": (5, f64), "5-float32": (5, f32), "5-pcm24-ext": (5, p24), "5-aifc": (5, aiff(True)),
        "6-take-crashed": (6, bytes(crashed)), "6-take-float32": (6, f32), "6-take-pcm24": (6, p24),
    }
    for name, (kind, data) in seeds.items():
        write("wavscan", name, bytes([kind]) + data)
    write("juceaudio", "aiff-marks.aif", aiff())
    write("juceaudio", "aifc-marks.aifc", aiff(True))
    write("juceaudio", "wav-cues.wav", marked)
    write("juceaudio", "rf64.wav", rf64)
    # the compressed formats from a 0.1 s sine: JUCE's FLAC / Ogg Vorbis readers, LYNX's MP3 and WavPack (and fuzz_audio's own decoders)
    with tempfile.TemporaryDirectory() as tmp:
        for name, args, kind in (("sine.flac", ["-c:a", "flac"], None), ("sine.ogg", ["-c:a", "libvorbis", "-q:a", "0"], 3),
                                 ("sine.mp3", ["-c:a", "libmp3lame", "-b:a", "32k"], 2), ("sine.wv", ["-c:a", "wavpack"], 1)):
            out = os.path.join(tmp, name)
            subprocess.run([ffmpeg, "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=frequency=440:sample_rate=22050:duration=0.1",
                            "-ac", "2", "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact"] + args + [out], check=True)
            data = open(out, "rb").read()
            write("juceaudio", name, data)
            if kind is not None:
                write("audio", "%d-%s" % (kind, name), bytes([kind]) + data)
    print("seeds written to", SEEDS)


if __name__ == "__main__":
    main()
