#!/usr/bin/env python3
"""Opus seeds for fuzz_juceaudio (round 192d): Ogg Opus, WebM and Matroska files built by hand, no encoder and no
recording in them. The reader (core/OpusDecode.cpp, engine/OpusFormat.cpp) came in with round 190xc without a seed, so the
fuzzer had to find "OggS" / EBML and a valid OpusHead by itself.

    python3 tests/fuzz/make_opus_seeds.py <out dir>      (scripts/fuzz-seeds-make.sh calls it for seeds/juceaudio)

An Opus packet is one TOC byte (mode, bandwidth, frame size, channels, frame count) and range-coded data; any bytes are
valid range-coded data, so fixed pseudo-random bytes (an LCG, the same on every machine) decode as noise. The packets go
through SILK, hybrid and CELT, 2.5 to 60 ms, one, two and several frames each. Files:
    ogg-mono.opus      mapping family 0, one packet a page, the end trimmed by the last granule position
    ogg-stereo.opus    several packets a page, one packet over two pages, output gain
    ogg-quad.opus      mapping family 1, four channels (two coupled streams)
    simple.webm        SimpleBlocks without lacing, unknown-size segment and cluster (as a live recorder writes them)
    laced.mka          Xiph, fixed and EBML lacing, a BlockGroup with discard padding, codec delay
    video-first.webm   a video track before the sound: LYNX leaves such a file to the video path
"""
import os
import struct
import sys


def noise(seed, n):
    out, x = bytearray(), seed & 0xFFFFFFFF
    for _ in range(n):
        x = (x * 1664525 + 1013904223) & 0xFFFFFFFF
        out.append(x >> 24)
    return bytes(out)


def packet(config, stereo, seed, size, code=0):
    """TOC = config (RFC 6716 table 2) << 3 | stereo << 2 | code; code 1 = two frames of equal size, 3 = a counted number."""
    toc = bytes([config << 3 | (4 if stereo else 0) | code])
    if code == 1:
        return toc + noise(seed, size & ~1)
    if code == 3:
        return toc + bytes([3]) + noise(seed, size - size % 3)  # (three frames, constant bit rate, no padding)
    return toc + noise(seed, size)


# (config, frame samples at 48 kHz): SILK NB 20 / 60 ms, SILK WB 10 ms, hybrid SWB 20 ms, hybrid FB 10 ms, CELT NB 2.5 ms,
# CELT WB 5 ms, CELT FB 20 ms
KINDS = [(1, 960), (3, 2880), (8, 480), (13, 960), (14, 480), (16, 120), (21, 240), (31, 960)]


def packets(stereo, seed):
    out = []
    for k, (config, samples) in enumerate(KINDS):
        out.append((packet(config, stereo, seed + k, 24 + 5 * k), samples))
    out.append((packet(31, stereo, seed + 50, 40, code=1), 1920))
    out.append((packet(16, stereo, seed + 51, 30, code=3), 360))
    out.append((bytes([31 << 3 | (4 if stereo else 0)]), 960))  # (a TOC alone: a lost frame)
    return out


def opus_head(channels, pre_skip=312, gain=0, mapping=b"\0"):
    return b"OpusHead" + struct.pack("<BBHIh", 1, channels, pre_skip, 48000, gain) + mapping


TAGS = b"OpusTags" + struct.pack("<I", 4) + b"LYNX" + struct.pack("<I", 1) + struct.pack("<I", 10) + b"TITLE=seed"

# --- Ogg -----------------------------------------------------------------------------------------------------------------
CRC = []
for i in range(256):
    r = i << 24
    for _ in range(8):
        r = (r << 1 ^ 0x04C11DB7 if r & 0x80000000 else r << 1) & 0xFFFFFFFF
    CRC.append(r)


def page(flags, granule, serial, number, segments, body):
    head = b"OggS" + struct.pack("<BBqIIIB", 0, flags, granule, serial, number, 0, len(segments)) + bytes(segments)
    crc = 0
    for b in head + body:
        crc = (crc << 8 & 0xFFFFFFFF) ^ CRC[crc >> 24 ^ b]
    return head[:22] + struct.pack("<I", crc) + head[26:] + body


def lacing(n):
    return [255] * (n // 255) + [n % 255]


def ogg(head, audio, per_page, trim=0, split=False):
    out, number, granule = b"", 0, 0
    for flags, body in ((2, head), (0, TAGS)):
        out += page(flags, 0, 7, number, lacing(len(body)), body)
        number += 1
    if split:  # (one long packet over two pages: the first ends in a full segment, the second carries the continued flag)
        long_packet = packet(31, True, 99, 509)
        out += page(0, -1, 7, number, [255], long_packet[:255])
        granule += 960
        out += page(1, granule, 7, number + 1, [255, 0], long_packet[255:])
        number += 2
    for i in range(0, len(audio), per_page):
        group = audio[i:i + per_page]
        last = i + per_page >= len(audio)
        granule += sum(s for _, s in group)
        out += page(4 if last else 0, granule - (trim if last else 0), 7, number, sum((lacing(len(p)) for p, _ in group), []),
                    b"".join(p for p, _ in group))
        number += 1
    return out


def multistream(seed):
    """Two coupled streams in one packet: the first self-delimited (RFC 6716 appendix B, its length after the TOC byte)."""
    out = []
    for k in range(4):
        a, b = packet(31, True, seed + k, 30 + k), packet(31, True, seed + 20 + k, 36)
        out.append((a[:1] + bytes([len(a) - 1]) + a[1:] + b, 960))
    return out


# --- EBML / Matroska -------------------------------------------------------------------------------------------------------
def element(ident, data, unknown=False):
    raw = ident.to_bytes((ident.bit_length() + 7) // 8, "big")
    if unknown:
        return raw + b"\x01" + b"\xff" * 7 + data
    n = len(data)
    return raw + (bytes([0x80 | n]) if n < 127 else (0x4000 | n).to_bytes(2, "big") if n < 16383 else (0x10000000 | n).to_bytes(4, "big")) + data


def uint(v):
    return v.to_bytes(max(1, (v.bit_length() + 7) // 8), "big")


def header(kind):
    return element(0x1A45DFA3, element(0x4286, uint(1)) + element(0x42F7, uint(1)) + element(0x42F2, uint(4)) + element(0x42F3, uint(8))
                   + element(0x4282, kind) + element(0x4287, uint(4)) + element(0x4285, uint(2)))


INFO = element(0x1549A966, element(0x2AD7B1, uint(1000000)) + element(0x4D80, b"LYNX") + element(0x5741, b"LYNX"))


def audio_track(number, head, channels, delay_ns=0):
    sound = element(0xE1, element(0xB5, struct.pack(">d", 48000.0)) + element(0x9F, uint(channels)))
    return element(0xAE, element(0xD7, uint(number)) + element(0x73C5, uint(number)) + element(0x83, uint(2)) + element(0x86, b"A_OPUS")
                   + (element(0x56AA, uint(delay_ns)) if delay_ns else b"") + element(0x63A2, head) + sound)


def block(number, time, data, lace=0, flags=0x80):
    return bytes([0x80 | number]) + struct.pack(">hB", time, flags | lace << 1) + data


def webm_simple(head, audio):
    blocks, time = b"", 0
    for p, samples in audio:
        blocks += element(0xA3, block(1, time, p))
        time += samples // 48
    return header(b"webm") + element(0x18538067, INFO + element(0x1654AE6B, audio_track(1, head, 1))
                                     + element(0x1F43B675, element(0xE7, uint(0)) + blocks, unknown=True), unknown=True)


def mka_laced(head):
    p = [packet(31, True, 200 + k, 30 + 3 * k) for k in range(4)]
    same = [packet(31, True, 210 + k, 40) for k in range(3)]
    xiph = bytes([3]) + bytes(len(x) for x in p[:3]) + b"".join(p)
    fixed = bytes([2]) + b"".join(same)
    # (EBML lacing: the first size as a number, then signed differences, one byte each: 0x80 | difference + 63)
    ebml = bytes([3, 0x80 | len(p[0])]) + bytes(0x80 | len(p[k]) - len(p[k - 1]) + 63 for k in (1, 2)) + b"".join(p)
    group = element(0xA0, element(0xA1, block(1, 220, packet(31, True, 230, 40), flags=0))
                    + element(0x75A2, (6500000).to_bytes(4, "big", signed=True)))
    blocks = element(0xA3, block(1, 0, xiph, 1)) + element(0xA3, block(1, 80, fixed, 2)) + element(0xA3, block(1, 140, ebml, 3)) + group
    return header(b"matroska") + element(0x18538067, INFO + element(0x1654AE6B, audio_track(1, head, 2, 6500000))
                                         + element(0x1F43B675, element(0xE7, uint(0)) + blocks))


def webm_video(head, audio):
    video = element(0xAE, element(0xD7, uint(1)) + element(0x73C5, uint(1)) + element(0x83, uint(1)) + element(0x86, b"V_VP9")
                    + element(0xE0, element(0xB0, uint(16)) + element(0xBA, uint(16))))
    blocks = b"".join(element(0xA3, block(2, 20 * k, p)) for k, (p, _) in enumerate(audio[:3]))
    return header(b"webm") + element(0x18538067, INFO + element(0x1654AE6B, video + audio_track(2, head, 1))
                                     + element(0x1F43B675, element(0xE7, uint(0)) + blocks))


def seeds():
    mono, stereo = opus_head(1), opus_head(2, gain=-512)
    quad = opus_head(4, mapping=bytes([1, 2, 2, 0, 1, 2, 3]))
    return {
        "ogg-mono.opus": ogg(mono, packets(False, 1), 1, trim=400),
        "ogg-stereo.opus": ogg(stereo, packets(True, 100), 4, split=True),
        "ogg-quad.opus": ogg(quad, multistream(300), 2),
        "simple.webm": webm_simple(mono, packets(False, 400)),
        "laced.mka": mka_laced(opus_head(2)),
        "video-first.webm": webm_video(mono, packets(False, 500)),
    }


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    for name, data in seeds().items():
        with open(os.path.join(sys.argv[1], name), "wb") as f:
            f.write(data)
