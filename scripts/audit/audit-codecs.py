#!/usr/bin/env python3
"""audit-codecs.py: LYNX audio decode / encode matrix against FFmpeg (audit 0.1.35 W5, round 190ww, G-audioDecode / G-audioExport).

LYNX has no route that dumps the PCM it decodes, so decoding is measured through the app's own sample path end to end:
each test file becomes the only audio clip of a tiny .lynx project (channel volume = FL's default 78.125 %, where an
audio clip plays at unity, core/Instruments audioClipUnity; inserts / master at 0 dB, no effects), and
`LYNX --export <project> <out.wav> --rate <file rate> --no-warmup` renders it (24-bit WAV, no dither: Exporter
ExportSettings::toOptions). The export is decoded by FFmpeg and nulled against FFmpeg's decode of the test file
(channels 1–2: the sampler keeps two). The clip is longer than the file: FL / LYNX hold the last value to the clip's end
(Instruments.cpp "FL holds an audio clip's last value as DC"), so the decoded length is where the output stops changing.
`LYNX --analyse` (the same SampleLibrary::load) gives rate / length as a second opinion.

    audit-codecs.py gen <dir>                         # the test set + manifest.json (FFmpeg + own RIFF writer)
    audit-codecs.py decode <dir> [--app LYNX]         # decode null per file -> <dir>/decode.jsonl
    audit-codecs.py encode <dir> [--app LYNX]         # LYNX's export formats re-decoded by FFmpeg -> encode.jsonl
    audit-codecs.py weird <dir> [--app LYNX]          # malformed files through --analyse and --export with a timeout -> weird.jsonl
    audit-codecs.py summary <dir> [--json out]        # tables for the cards
    audit-codecs.py --selftest

Metrics: ESR dB = 10·log10(Σ(test − ref)² / Σ ref²) after the best lag (±4096 samples, cross-correlation), lag in
samples (+ = LYNX later), decoded length vs FFmpeg's. Thresholds (G.md §4): PCM / FLAC ≤ −120 dB, lossy ≤ −60 dB.
Environment: LYNX_APP (default the bin-190wi audit build), LYNX_RUN (a run-app.sh wrapper: Xvfb display, test mode,
own profile), FFMPEG / FFPROBE. Only numpy and the standard library. Every run waits for quietwait.sh per item.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
try:
    import auditlib  # noqa: E402
except Exception:  # pragma: no cover
    auditlib = None

FFMPEG = os.environ.get("FFMPEG", shutil.which("ffmpeg") or "ffmpeg")
FFPROBE = os.environ.get("FFPROBE", shutil.which("ffprobe") or "ffprobe")
APP = os.environ.get("LYNX_APP", "/mnt/e/lynx-work/audit035/tools-data/bin-190wi/LYNX")
RUN = os.environ.get("LYNX_RUN", "/mnt/e/lynx-work/190ww/light/s/run-app.sh")
UNITY_VOLUME = 10000.0 / 12800.0  # FL's default channel volume: an audio clip plays at unity there
PPQ = 960
BPM = 120.0
SECONDS = 2.0


# ------------------------------------------------------------------------------------------------ signals / files
def test_signal(rate: int, channels: int, seconds: float = SECONDS, seed: int = 1) -> np.ndarray:
    """A sweep + a different tone + noise per channel, peak −1 dBFS, ending on noise (so the held last value is visible)."""
    n = int(round(rate * seconds))
    t = np.arange(n) / rate
    rng = np.random.default_rng(seed)
    out = np.zeros((n, channels))
    f0, f1 = 40.0, min(16000.0, rate * 0.45)
    k = math.log(f1 / f0) / seconds
    sweep = np.sin(2 * math.pi * f0 * (np.exp(k * t) - 1) / k)
    for c in range(channels):
        tone = np.sin(2 * math.pi * (220.0 * (c + 1) + 3.0 * c) * t)
        out[:, c] = 0.45 * np.roll(sweep, c * 997) + 0.25 * tone + 0.12 * rng.standard_normal(n)
    out *= (10 ** (-1 / 20)) / np.max(np.abs(out))
    return out


def ffdecode(path: str | Path, channels: int | None = None, extra: list[str] | None = None) -> tuple[np.ndarray, int]:
    info = ffprobe(path)
    ch = channels or info["channels"]
    cmd = [FFMPEG, "-v", "error", *(extra or []), "-i", str(path), "-f", "f64le", "-acodec", "pcm_f64le", "-ac", str(ch), "-"]
    if channels is None:
        cmd = [FFMPEG, "-v", "error", *(extra or []), "-i", str(path), "-f", "f64le", "-acodec", "pcm_f64le", "-"]
    b = subprocess.run(cmd, capture_output=True, check=True).stdout
    return np.frombuffer(b, dtype="<f8").reshape(-1, ch).copy(), info["rate"]


def ffprobe(path: str | Path) -> dict:
    r = subprocess.run([FFPROBE, "-v", "error", "-show_streams", "-show_format", "-of", "json", str(path)], capture_output=True, text=True)
    j = json.loads(r.stdout or "{}")
    s = next((x for x in j.get("streams", []) if x.get("codec_type") == "audio"), {})
    return dict(channels=int(s.get("channels", 0) or 0), rate=int(s.get("sample_rate", 0) or 0), codec=s.get("codec_name"),
                sample_fmt=s.get("sample_fmt"), bits=int(s.get("bits_per_raw_sample", 0) or s.get("bits_per_sample", 0) or 0),
                duration_ts=s.get("duration_ts"), nb_frames=s.get("nb_frames"), tags={**j.get("format", {}).get("tags", {}), **s.get("tags", {})},
                format=j.get("format", {}).get("format_name"), bit_rate=j.get("format", {}).get("bit_rate"),
                side=s.get("side_data_list"), start_time=s.get("start_time"))


def ff(args: list[str]) -> None:
    subprocess.run([FFMPEG, "-v", "error", "-y", *args], check=True)


def write_raw_wav(path: Path, x: np.ndarray, rate: int, bits: int, fmt: int = 1, extra_chunks: list[tuple[bytes, bytes]] | None = None,
                  extensible: bool = False, rf64: bool = False) -> None:
    """Own RIFF writer: PCM 8/16/24/32 (fmt 1), float 32/64 (fmt 3), WAVE_FORMAT_EXTENSIBLE, chunks after 'data', RF64."""
    ch = x.shape[1]
    if fmt == 3:
        data = x.astype("<f4" if bits == 32 else "<f8").tobytes()
    elif bits == 8:
        data = (np.clip(np.round(x * 127.0), -128, 127) + 128).astype(np.uint8).tobytes()
    else:
        q = np.clip(np.round(x * (2 ** (bits - 1) - 1)), -(2 ** (bits - 1)), 2 ** (bits - 1) - 1).astype(np.int64)
        if bits == 16:
            data = q.astype("<i2").tobytes()
        elif bits == 32:
            data = q.astype("<i4").tobytes()
        else:
            b = q.astype("<i4").reshape(-1).view(np.uint8).reshape(-1, 4)[:, :3]
            data = b.tobytes()
    ba = ch * bits // 8
    if extensible:
        mask = {1: 0x4, 2: 0x3, 6: 0x3F}.get(ch, 0)
        guid = struct.pack("<IHH", fmt, 0x0000, 0x0010) + bytes([0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71])
        fmtc = struct.pack("<HHIIHH", 0xFFFE, ch, rate, rate * ba, ba, bits) + struct.pack("<HHI", 22, bits, mask) + guid
    else:
        fmtc = struct.pack("<HHIIHH", fmt, ch, rate, rate * ba, ba, bits) + (struct.pack("<H", 0) if fmt == 3 else b"")
    chunks = [(b"fmt ", fmtc)]
    for cid, body in (extra_chunks or []):
        if cid != b"@after":
            chunks.append((cid, body))
    chunks.append((b"data", data))
    for cid, body in (extra_chunks or []):
        if cid == b"@after":
            chunks.append((body[:4], body[4:]))
    payload = b"".join(c + struct.pack("<I", len(b) if not (rf64 and c == b"data") else 0xFFFFFFFF) + b + (b"\0" if len(b) & 1 else b"") for c, b in chunks)
    if rf64:
        ds64 = struct.pack("<QQQI", 4 + 36 + len(payload), len(data), x.shape[0], 0)
        out = b"RF64" + struct.pack("<I", 0xFFFFFFFF) + b"WAVE" + b"ds64" + struct.pack("<I", len(ds64)) + ds64 + payload
    else:
        out = b"RIFF" + struct.pack("<I", 4 + len(payload)) + b"WAVE" + payload
    path.write_bytes(out)


def cue_chunks(points: list[int], regions: list[tuple[int, int, str]], names: list[str]) -> list[tuple[bytes, bytes]]:
    """'cue ' + LIST/adtl (labl, ltxt for regions) — the chunks a WAV editor writes for markers / regions."""
    allp = [(p, names[i] if i < len(names) else f"M{i+1}", 0) for i, p in enumerate(points)] + [(s, n, e - s) for s, e, n in regions]
    cue = struct.pack("<I", len(allp))
    adtl = b""
    for i, (pos, name, length) in enumerate(allp, 1):
        cue += struct.pack("<II4sIII", i, pos, b"data", 0, 0, pos)
        nb = name.encode("utf-8") + b"\0"
        adtl += b"labl" + struct.pack("<I", 4 + len(nb)) + struct.pack("<I", i) + nb + (b"\0" if (4 + len(nb)) & 1 else b"")
        if length:
            lt = struct.pack("<II4sHHHH", i, length, b"rgn ", 0, 0, 0, 0)
            adtl += b"ltxt" + struct.pack("<I", len(lt)) + lt
    return [(b"cue ", cue), (b"LIST", b"adtl" + adtl)]


def smpl_chunk(loops: list[tuple[int, int]], unity: int = 60) -> tuple[bytes, bytes]:
    body = struct.pack("<IIIIIIIII", 0, 0, 22676, unity, 0, 0, 0, len(loops), 0)
    for i, (s, e) in enumerate(loops):
        body += struct.pack("<IIIIII", i, 0, s, e, 0, 0)
    return (b"smpl", body)


def bext_chunk(desc: str = "LYNX audit bext", origin: str = "audit-codecs", tref: int = 48000 * 3600) -> tuple[bytes, bytes]:
    body = desc.encode()[:256].ljust(256, b"\0") + origin.encode()[:32].ljust(32, b"\0") + b"REF0001".ljust(32, b"\0")
    body += b"2026-12-08" + b"12:00:00" + struct.pack("<II", tref & 0xFFFFFFFF, tref >> 32) + struct.pack("<H", 1) + b"\0" * 64 + b"\0" * 190
    return (b"bext", body)


# ------------------------------------------------------------------------------------------------ the test set
def gen(dirp: Path) -> list[dict]:
    dirp.mkdir(parents=True, exist_ok=True)
    m: list[dict] = []

    def add(name, kind, **kw):
        m.append(dict(name=name, kind=kind, **kw))

    master = {}
    for rate, ch in [(44100, 2), (44100, 1), (48000, 2), (22050, 2), (96000, 2), (192000, 2), (44100, 6)]:
        x = test_signal(rate, ch)
        master[(rate, ch)] = x
        np.save(dirp / f"_master_{rate}_{ch}.npy", x)
    s = master[(44100, 2)]
    for bits, fmt, tag in [(8, 1, "u8"), (16, 1, "s16"), (24, 1, "s24"), (32, 1, "s32"), (32, 3, "f32"), (64, 3, "f64")]:
        write_raw_wav(dirp / f"wav_{tag}_44k_st.wav", s, 44100, bits, fmt)
        add(f"wav_{tag}_44k_st.wav", "pcm", bits=bits)
    write_raw_wav(dirp / "wav_s16_44k_mono.wav", master[(44100, 1)], 44100, 16)
    add("wav_s16_44k_mono.wav", "pcm", bits=16)
    for rate in (22050, 48000, 96000, 192000):
        write_raw_wav(dirp / f"wav_s24_{rate // 1000}k_st.wav", master[(rate, 2)], rate, 24)
        add(f"wav_s24_{rate // 1000}k_st.wav", "pcm", bits=24)
    write_raw_wav(dirp / "wav_s24_44k_5.1.wav", master[(44100, 6)], 44100, 24, extensible=True)
    add("wav_s24_44k_5.1.wav", "pcm", bits=24, note="5.1 extensible: the sampler keeps 2 channels")
    write_raw_wav(dirp / "wav_ext_s24_44k_st.wav", s, 44100, 24, extensible=True)
    add("wav_ext_s24_44k_st.wav", "pcm", bits=24)
    write_raw_wav(dirp / "wav_ext_f32_44k_st.wav", s, 44100, 32, fmt=3, extensible=True)
    add("wav_ext_f32_44k_st.wav", "pcm", bits=32)
    write_raw_wav(dirp / "wav_rf64_s24_44k_st.wav", s, 44100, 24, rf64=True)
    add("wav_rf64_s24_44k_st.wav", "pcm", bits=24, note="RF64 (ds64), data size 0xFFFFFFFF")
    write_raw_wav(dirp / "wav_bext_s24_44k_st.wav", s, 44100, 24, extra_chunks=[bext_chunk()])
    add("wav_bext_s24_44k_st.wav", "pcm", bits=24, meta="bext")
    n = s.shape[0]
    write_raw_wav(dirp / "wav_cue_s16_44k_st.wav", s, 44100, 16, extra_chunks=cue_chunks([11025, 44100], [(22050, 66150, "Region A")], ["Hit", "Bar 2"]))
    add("wav_cue_s16_44k_st.wav", "pcm", bits=16, meta="cue+adtl", markers=dict(points=[11025, 44100], regions=[[22050, 66150, "Region A"]]))
    write_raw_wav(dirp / "wav_smpl_s16_44k_st.wav", s, 44100, 16, extra_chunks=[smpl_chunk([(4410, 39689)])])
    add("wav_smpl_s16_44k_st.wav", "pcm", bits=16, meta="smpl", loop=[4410, 39689])
    write_raw_wav(dirp / "wav_odd_chunks_s16.wav", s, 44100, 16, extra_chunks=[(b"JUNK", b"\0" * 1001), (b"fake", b"x" * 3)])
    add("wav_odd_chunks_s16.wav", "pcm", bits=16, note="odd-sized JUNK / unknown chunk before data (pad bytes)")
    # FFmpeg-made containers
    src = dirp / "wav_f32_44k_st.wav"
    for name, args, kind, bits in [
        ("aiff_s16.aif", ["-c:a", "pcm_s16be"], "pcm", 16), ("aiff_s24.aiff", ["-c:a", "pcm_s24be"], "pcm", 24),
        ("aifc_sowt_s16.aif", ["-c:a", "pcm_s16le"], "pcm", 16), ("aifc_fl32.aif", ["-c:a", "pcm_f32be"], "pcm", 32),
        ("flac_16.flac", ["-c:a", "flac", "-sample_fmt", "s16"], "pcm", 16), ("flac_24.flac", ["-c:a", "flac", "-sample_fmt", "s32", "-bits_per_raw_sample", "24"], "pcm", 24),
        ("wavpack_16.wv", ["-c:a", "wavpack", "-sample_fmt", "s16p"], "pcm", 16), ("wavpack_f32.wv", ["-c:a", "wavpack", "-sample_fmt", "fltp"], "pcm", 32),
        ("ogg_vorbis_q5.ogg", ["-c:a", "libvorbis", "-q:a", "5"], "lossy", 0),
        ("mp3_cbr192.mp3", ["-c:a", "libmp3lame", "-b:a", "192k"], "lossy", 0), ("mp3_vbr_v2.mp3", ["-c:a", "libmp3lame", "-q:a", "2"], "lossy", 0),
        ("mp3_cbr128_noxing.mp3", ["-c:a", "libmp3lame", "-b:a", "128k", "-write_xing", "0"], "lossy", 0),
        ("mp3_id3_cbr192.mp3", ["-c:a", "libmp3lame", "-b:a", "192k", "-id3v2_version", "3", "-metadata", "title=Audit tîtle ✓", "-metadata", "artist=LYNX audit"], "lossy", 0),
        ("mp3_48k_cbr256.mp3", ["-ar", "48000", "-c:a", "libmp3lame", "-b:a", "256k"], "lossy", 0),
        ("m4a_aac192.m4a", ["-c:a", "aac", "-b:a", "192k"], "lossy", 0), ("m4a_alac.m4a", ["-c:a", "alac", "-sample_fmt", "s16p"], "pcm", 16),
        ("aac_adts192.aac", ["-c:a", "aac", "-b:a", "192k", "-f", "adts"], "lossy", 0),
        ("opus_128.opus", ["-c:a", "libopus", "-b:a", "128k"], "unclaimed", 0),
    ]:
        try:
            ff(["-i", str(src), *args, str(dirp / name)])
            add(name, kind, bits=bits)
        except subprocess.CalledProcessError as e:
            add(name, "skipped", error=str(e))
    ff(["-i", str(dirp / "wav_s24_44k_5.1.wav"), "-c:a", "flac", "-sample_fmt", "s32", str(dirp / "flac_24_5.1.flac")])
    add("flac_24_5.1.flac", "pcm", bits=24, note="5.1 FLAC")
    for x in m:
        p = dirp / x["name"]
        if p.exists():
            x["probe"] = {k: v for k, v in ffprobe(p).items() if k in ("channels", "rate", "codec", "sample_fmt", "bits", "format")}
            x["bytes"] = p.stat().st_size
    (dirp / "manifest.json").write_text(json.dumps(m, indent=1, ensure_ascii=False))
    return m


# ------------------------------------------------------------------------------------------------ LYNX side
def project_for(sample: Path, seconds: float, out: Path, volume: float = UNITY_VOLUME) -> Path:
    ticks = int(math.ceil(seconds * BPM / 60.0 * PPQ / 960.0)) * 960
    p = {"format": "lynx-project", "version": 1, "savedBy": "0.1.34", "bpm": BPM, "beatsPerBar": 4, "currentPattern": 0,
         "channels": [{"name": "clip", "instrument": "audioClip", "volume": volume, "pan": 0.0, "muted": False, "sample": str(sample), "mixer": 1}],
         "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [[0, 0, 0, ticks, 0, 1, 0]],
         "mixer": [{"name": "Master", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []},
                   {"name": "Insert 1", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []}],
         "mode": "song"}
    out.write_text(json.dumps(p, ensure_ascii=False))
    return out


def run_app(name: str, args: list[str], timeout: int = 120) -> dict:
    """The app through the lane's run-app.sh (Xvfb, test mode, own profile); rc, wall s, max RSS KB, the .txt result."""
    env = dict(os.environ, APP=APP, TMO=str(timeout))
    t0 = time.time()
    r = subprocess.run([RUN, name, *args], capture_output=True, text=True, env=env, timeout=timeout + 300)
    wall = time.time() - t0
    rss = None
    tf = Path("/home/kauan/lynx-scratch190ww/light/runs") / f"{name}.time"
    if tf.exists():
        try:
            last = tf.read_text().strip().splitlines()[-1].split()
            rss = int(last[1]) if len(last) > 1 and last[1].isdigit() else None
        except Exception:
            pass
    rc = r.returncode
    return dict(rc=rc, wall_s=round(wall, 2), rss_kb=rss, out=(r.stdout or "").strip()[-300:])


def best_lag(ref: np.ndarray, test: np.ndarray, maxlag: int = 4096) -> int:
    a = ref[: min(len(ref), 65536)].sum(1) if ref.ndim > 1 else ref[:65536]
    b = test[: min(len(test), 65536 + maxlag)].sum(1) if test.ndim > 1 else test[: 65536 + maxlag]
    n = 1 << int(math.ceil(math.log2(len(a) + len(b))))
    c = np.fft.irfft(np.fft.rfft(b, n) * np.conj(np.fft.rfft(a, n)), n)
    lags = np.concatenate([np.arange(0, maxlag + 1), np.arange(-maxlag, 0)])
    vals = np.concatenate([c[: maxlag + 1], c[n - maxlag:]])
    return int(lags[int(np.argmax(vals))])


def compare(ref: np.ndarray, test: np.ndarray, maxlag: int = 4096) -> dict:
    ch = min(ref.shape[1], test.shape[1], 2)
    ref, test = ref[:, :ch], test[:, :ch]
    lag = best_lag(ref, test, maxlag)
    if lag >= 0:
        t = test[lag:]
        r = ref
    else:
        t = test
        r = ref[-lag:]
    n = min(len(r), len(t))
    d = t[:n] - r[:n]
    e = float((r[:n] ** 2).sum())
    esr = 10 * math.log10(max(float((d ** 2).sum()), 1e-300) / max(e, 1e-300))
    gain = float((t[:n] * r[:n]).sum() / e) if e > 0 else float("nan")
    return dict(lag=lag, esr_db=round(esr, 2), max_abs_diff=float(np.abs(d).max()) if n else None, gain=round(gain, 6), n=n)


def held_length(y: np.ndarray) -> int:
    """Where the export stops changing (the clip's held last value): the decoded length in samples."""
    # the first run of ≥ 1000 unchanged frames (the clip's end fades the held value out afterwards)
    dif = np.any(np.abs(np.diff(y[:, : min(2, y.shape[1])], axis=0)) > 0, axis=1)
    idx = np.nonzero(dif)[0]
    if not len(idx):
        return 0
    gaps = np.diff(np.concatenate([idx, [len(dif) + 1000]]))
    k = int(np.argmax(gaps >= 1000))
    return int(idx[k] + 2)


def decode_one(dirp: Path, item: dict, scratch: Path) -> dict:
    src = dirp / item["name"]
    info = ffprobe(src)
    rate = info["rate"] or 44100
    row = dict(name=item["name"], kind=item["kind"], rate=rate, channels=info["channels"], codec=info["codec"])
    ref, _ = ffdecode(src)
    row["ff_frames"] = len(ref)
    proj = project_for(src, len(ref) / rate + 0.5, scratch / (src.stem + ".lynx"))
    out = scratch / (src.stem + "-lynx.wav")
    if out.exists():
        out.unlink()
    rate_arg = str(rate if rate in (8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000) else 44100)
    rr = run_app("dec-" + src.stem, ["--export", str(proj), str(out), "--rate", rate_arg, "--no-warmup"])
    row.update(app_rc=rr["rc"], wall_s=rr["wall_s"], rss_kb=rr["rss_kb"])
    txt = Path(str(out) + ".txt")
    row["app_result"] = (txt.read_text().strip().splitlines()[-1] if txt.exists() else "")[:200]
    an = scratch / (src.stem + "-an.json")
    ra = run_app("an-" + src.stem, ["--analyse", str(src), str(an)])
    if an.exists():
        try:
            a = json.loads(an.read_text())
            row["analyse_rate"], row["analyse_length_s"] = a.get("rate"), a.get("length_s")
        except Exception:
            pass
    else:
        t2 = Path(str(an) + ".txt")
        row["analyse_result"] = t2.read_text().strip()[:200] if t2.exists() else f"rc={ra['rc']}"
    if not out.exists() or rr["rc"] != 0:
        row["status"] = "refused" if rr["rc"] in (0, 1) else f"rc{rr['rc']}"
        return row
    y, yr = ffdecode(out)
    row["out_rate"] = yr
    L = held_length(y)
    row["lynx_frames"] = L
    if yr != rate:  # the export has no such rate (ExportOptions sampleRates): the sampler resampled; compare with soxr
        b = subprocess.run([FFMPEG, "-v", "error", "-i", str(src), "-af", f"aresample={yr}:resampler=soxr:precision=28", "-f", "f64le",
                            "-acodec", "pcm_f64le", "-"], capture_output=True).stdout
        ref = np.frombuffer(b, dtype="<f8").reshape(-1, info["channels"])
        row["resampled_to"] = yr
    row["frames_diff"] = L - len(ref)
    c = compare(ref, y[: max(L, 1)])
    row.update(c)
    if info["channels"] > 2:
        dm, _ = ffdecode(src, channels=2)
        row["vs_ffmpeg_downmix"] = compare(dm, y[: max(L, 1)])
    lim = -120.0 if item["kind"] == "pcm" and "resampled_to" not in row else -60.0
    row["threshold_db"] = lim
    row["status"] = "pass" if (c["esr_db"] <= lim and abs(c["lag"]) == 0 and (item["kind"] != "pcm" or "resampled_to" in row or row["frames_diff"] == 0)) else "fail"
    return row


def cmd_decode(a) -> int:
    dirp = Path(a.dir)
    man = json.loads((dirp / "manifest.json").read_text())
    scratch = Path(a.scratch or dirp / "_dec")
    scratch.mkdir(parents=True, exist_ok=True)
    log = dirp / "decode.jsonl"
    done = {json.loads(l)["name"] for l in log.read_text().splitlines() if l.strip()} if log.exists() and not a.force else set()
    for item in man:
        if item["kind"] == "skipped" or item["name"] in done or (a.only and a.only not in item["name"]):
            continue
        qw()
        try:
            row = decode_one(dirp, item, scratch)
        except Exception as e:  # keep going: one bad file is a result
            row = dict(name=item["name"], kind=item["kind"], status="error", error=repr(e)[:300])
        row.update(build=build_id(), date=time.strftime("%Y-%m-%d"), tool="audit-codecs.py decode")
        print(json.dumps({k: row.get(k) for k in ("name", "status", "esr_db", "lag", "frames_diff", "gain", "app_result")}, ensure_ascii=False), flush=True)
        with open(log, "a") as f:
            f.write(json.dumps(row, ensure_ascii=False) + "\n")
        for p in scratch.glob(Path(item["name"]).stem + "-lynx.wav"):
            p.unlink()
    return 0


# ------------------------------------------------------------------------------------------------ encode
def cmd_encode(a) -> int:
    dirp = Path(a.dir)
    scratch = Path(a.scratch or dirp / "_enc")
    scratch.mkdir(parents=True, exist_ok=True)
    src = dirp / "wav_f32_44k_st.wav"
    ref, _ = ffdecode(src)
    proj = project_for(src, len(ref) / 44100 + 0.5, scratch / "enc.lynx")
    log = dirp / "encode.jsonl"
    rows = []
    # the 24-bit WAV export: the reference render every other format is compared with
    for ext, rate in [("wav", 44100), ("flac", 44100), ("aiff", 44100), ("ogg", 44100), ("mp3", 44100), ("m4a", 44100), ("wav", 48000), ("mp3", 48000), ("flac", 96000)]:
        qw()
        out = scratch / f"enc-{rate}.{ext}"
        if out.exists():
            out.unlink()
        rr = run_app(f"enc-{ext}-{rate}", ["--export", str(proj), str(out), "--rate", str(rate), "--no-warmup"])
        txt = Path(str(out) + ".txt")
        row = dict(format=ext, rate_asked=rate, app_rc=rr["rc"], wall_s=rr["wall_s"], rss_kb=rr["rss_kb"],
                   app_result=(txt.read_text().strip().splitlines()[-1] if txt.exists() else rr["out"])[:240])
        if txt.exists():
            for l in txt.read_text().splitlines():
                if l.startswith(("render_ms=", "write_ms=", "song_seconds=", "pdc_trim=", "peak=")):
                    k, v = l.split("=", 1)
                    row[k] = v
        if out.exists() and out.stat().st_size > 0:
            info = ffprobe(out)
            row.update(bytes=out.stat().st_size, out_rate=info["rate"], out_channels=info["channels"], codec=info["codec"], sample_fmt=info["sample_fmt"],
                       bits=info["bits"], bit_rate=info["bit_rate"], tags=info["tags"], start_time=info["start_time"])
            y, _ = ffdecode(out)
            rrate = info["rate"]
            r = ref if rrate == 44100 else ffdecode(src, extra=None)[0]
            if rrate != 44100:  # the reference resampled by FFmpeg's soxr for a level / length check only
                b = subprocess.run([FFMPEG, "-v", "error", "-i", str(src), "-af", f"aresample={rrate}:resampler=soxr:precision=28", "-f", "f64le", "-acodec", "pcm_f64le", "-"], capture_output=True).stdout
                r = np.frombuffer(b, dtype="<f8").reshape(-1, 2)
            row["frames"] = len(y)
            row["expected_frames_song"] = int(round((math.ceil((len(ref) / 44100 + 0.5) * BPM / 60.0) * 60.0 / BPM) * rrate))
            c = compare(r, y)
            row.update(lag=c["lag"], esr_db=c["esr_db"], gain=c["gain"])
            # level of the first second vs the source (loudness proxy: RMS dB difference)
            n = min(len(r), len(y) - max(c["lag"], 0), rrate)
            yy = y[max(c["lag"], 0): max(c["lag"], 0) + n, :2]
            row["rms_diff_db"] = round(20 * math.log10(math.sqrt((yy ** 2).mean()) / math.sqrt((r[:n, :2] ** 2).mean())), 4)
            row["lead_silence"] = int(np.argmax(np.any(np.abs(y[:, :2]) > 1e-4, axis=1)))
            if ext == "mp3":
                row["mp3_header"] = mp3_header_info(out)
                # LAME at the same bitrate on LYNX's own 24-bit WAV render (same input): the quality reference
                wav = scratch / f"enc-{rate}.wav"
                if wav.exists():
                    lame = scratch / f"lame-{rate}.mp3"
                    ff(["-i", str(wav), "-c:a", "libmp3lame", "-b:a", "320k", str(lame)])
                    yl, _ = ffdecode(lame)
                    yw, _ = ffdecode(wav)
                    row["vs_wav"] = compare(yw, y)
                    row["lame_vs_wav"] = compare(yw, yl)
                    row["nmr_proxy"] = nmr_proxy(yw, y, rate), nmr_proxy(yw, yl, rate)
            if ext == "ogg":
                wav = scratch / f"enc-{rate}.wav"
                if wav.exists():
                    ref_ogg = scratch / "ffvorbis.ogg"
                    ff(["-i", str(wav), "-c:a", "libvorbis", "-b:a", "256k", str(ref_ogg)])
                    yw, _ = ffdecode(wav)
                    yo, _ = ffdecode(ref_ogg)
                    row["vs_wav"] = compare(yw, y)
                    row["libvorbis_vs_wav"] = compare(yw, yo)
                    row["nmr_proxy"] = nmr_proxy(yw, y, rate), nmr_proxy(yw, yo, rate)
            if ext in ("flac", "aiff") or (ext == "wav" and rate == 44100):
                wav = scratch / f"enc-{rate}.wav"
                if wav.exists() and ext != "wav":
                    yw, _ = ffdecode(wav)
                    row["vs_wav"] = compare(yw, y)
            if ext == "wav":
                row["chunks"] = riff_chunks(out)
        row.update(build=build_id(), date=time.strftime("%Y-%m-%d"), tool="audit-codecs.py encode")
        rows.append(row)
        print(json.dumps({k: row.get(k) for k in ("format", "rate_asked", "out_rate", "bits", "frames", "lag", "esr_db", "app_result")}), flush=True)
    log.write_text("".join(json.dumps(r, ensure_ascii=False) + "\n" for r in rows))
    return 0


def nmr_proxy(ref: np.ndarray, test: np.ndarray, rate: int) -> float:
    """Noise-to-signal per Bark-ish band (aligned), averaged in dB over bands with signal: a crude NMR stand-in."""
    c = compare(ref, test)
    lag = c["lag"]
    t = test[lag:] if lag >= 0 else test
    r = ref if lag >= 0 else ref[-lag:]
    n = min(len(r), len(t)) // 2048 * 2048
    if n == 0:
        return float("nan")
    r, t = r[:n, :2].mean(1), t[:n, :2].mean(1)
    w = np.hanning(2048)
    R = np.abs(np.fft.rfft(r.reshape(-1, 2048) * w, axis=1)) ** 2
    D = np.abs(np.fft.rfft((t - r).reshape(-1, 2048) * w, axis=1)) ** 2
    f = np.fft.rfftfreq(2048, 1 / rate)
    edges = [0, 100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000, 2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500, 20000]
    vals = []
    for lo, hi in zip(edges, edges[1:]):
        sel = (f >= lo) & (f < hi)
        es, en = R[:, sel].sum(), D[:, sel].sum()
        if es > 1e-9:
            vals.append(10 * math.log10(max(en, 1e-30) / es))
    return round(float(np.mean(vals)), 2) if vals else float("nan")


def mp3_header_info(path: Path) -> dict:
    b = path.read_bytes()[:20000]
    off = 0
    if b[:3] == b"ID3":
        sz = (b[6] << 21) | (b[7] << 14) | (b[8] << 7) | b[9]
        off = 10 + sz
    info = dict(id3v2=off > 0, xing=False, info=False, lame=False)
    for tag in (b"Xing", b"Info"):
        i = b.find(tag, off, off + 200)
        if i >= 0:
            info["xing" if tag == b"Xing" else "info"] = True
            j = b.find(b"LAME", i, i + 200)
            if j < 0:
                j = b.find(b"Lavc", i, i + 200)
            if j >= 0:
                info["lame"] = True
                info["encoder_tag"] = b[j:j + 9].decode("latin1")
                d = b[j + 21:j + 24]
                info["delay"] = (d[0] << 4) | (d[1] >> 4)
                info["padding"] = ((d[1] & 0xF) << 8) | d[2]
    return info


def riff_chunks(path: Path) -> list[str]:
    b = path.read_bytes()
    out, i = [], 12
    while i + 8 <= len(b):
        cid = b[i:i + 4].decode("latin1")
        ln = struct.unpack("<I", b[i + 4:i + 8])[0]
        out.append(f"{cid}:{ln}")
        i += 8 + ln + (ln & 1)
    return out


# ------------------------------------------------------------------------------------------------ weird files
def weird_set(dirp: Path) -> list[tuple[str, str]]:
    """(file, what) — malformed / hostile inputs, all small."""
    w = dirp / "_weird"
    w.mkdir(parents=True, exist_ok=True)
    good = (dirp / "wav_s16_44k_st.wav").read_bytes()
    x = np.load(dirp / "_master_44100_2.npy")[:4410]
    items = []

    def put(name, data, what):
        (w / name).write_bytes(data)
        items.append((name, what))

    put("zero.wav", b"", "zero-length .wav")
    put("riff_only.wav", good[:12], "RIFF header only")
    put("trunc_hdr.wav", good[:30], "truncated inside fmt")
    put("trunc_data.wav", good[: len(good) // 3], "truncated data (size says more)")
    put("trunc_mid_frame.wav", good[:44 + 1001], "data ends mid-frame")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 40, 0x7FFFFFF0)
    put("huge_data_size.wav", bytes(bad), "data chunk size 2 GB, file 260 KB")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 4, 0xFFFFFFFF)
    put("huge_riff_size.wav", bytes(bad), "RIFF size 0xFFFFFFFF")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 16, 0xFFFFFFF0)
    put("huge_fmt_size.wav", bytes(bad), "fmt chunk size 4 GB")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 22, 0)
    put("zero_channels.wav", bytes(bad), "0 channels")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 22, 65535)
    put("65535_channels.wav", bytes(bad), "65535 channels")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 24, 0)
    put("rate0.wav", bytes(bad), "sample rate 0")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 24, 0xFFFFFFFF)
    put("rate_huge.wav", bytes(bad), "sample rate 4294967295")
    bad = bytearray(good)
    struct.pack_into("<I", bad, 24, 1)
    put("rate1.wav", bytes(bad), "sample rate 1 Hz (260 KB = 18 h at 1 Hz)")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 34, 0)
    put("bits0.wav", bytes(bad), "0 bits per sample")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 34, 13)
    put("bits13.wav", bytes(bad), "13 bits per sample")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 20, 0x55)
    put("fmt_mp3_tag_pcm_data.wav", bytes(bad), "format tag 0x55 (MP3) over PCM data")
    bad = bytearray(good)
    struct.pack_into("<H", bad, 32, 0)
    put("blockalign0.wav", bytes(bad), "block align 0")
    nanx = x.copy()
    nanx[100:200] = np.nan
    nanx[300:310] = np.inf
    nanx[400:410] = 1e30
    write_raw_wav(w / "nan_inf_f32.wav", nanx, 44100, 32, fmt=3)
    items.append(("nan_inf_f32.wav", "float WAV with NaN / Inf / 1e30 samples"))
    write_raw_wav(w / "loud_f32.wav", x * 40.0, 44100, 32, fmt=3)
    items.append(("loud_f32.wav", "float WAV at +32 dBFS"))
    write_raw_wav(w / "smpl_bad_loop.wav", x, 44100, 16, extra_chunks=[smpl_chunk([(4000, 10 ** 9), (9000, 100)])])
    items.append(("smpl_bad_loop.wav", "smpl loop end past the file, start > end"))
    big_cue = struct.pack("<I", 0x0FFFFFFF)
    write_raw_wav(w / "cue_count_huge.wav", x, 44100, 16, extra_chunks=[(b"cue ", big_cue)])
    items.append(("cue_count_huge.wav", "cue chunk claims 268 M points"))
    lab = b"adtl" + b"labl" + struct.pack("<I", 0xFFFFFF00) + struct.pack("<I", 1) + b"x"
    write_raw_wav(w / "labl_size_huge.wav", x, 44100, 16, extra_chunks=[(b"cue ", struct.pack("<I", 1) + struct.pack("<II4sIII", 1, 10, b"data", 0, 0, 10)), (b"LIST", lab)])
    items.append(("labl_size_huge.wav", "LIST/adtl labl sub-chunk size 4 GB"))
    write_raw_wav(w / "many_chunks.wav", x, 44100, 16, extra_chunks=[(b"JUNK", b"\0" * 2)] * 400 + cue_chunks([100], [], ["late cue"]))
    items.append(("many_chunks.wav", "400 JUNK chunks before data, cue after them"))
    put("text_as.wav", b"hello, this is not audio\n" * 100, "a text file named .wav")
    put("random.wav", np.random.default_rng(3).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "random bytes .wav")
    put("random.mp3", np.random.default_rng(4).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "random bytes .mp3")
    put("random.flac", b"fLaC" + np.random.default_rng(5).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "fLaC magic + random")
    put("random.ogg", b"OggS" + np.random.default_rng(6).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "OggS magic + random")
    put("random.wv", b"wvpk" + np.random.default_rng(7).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "wvpk magic + random")
    put("random.aiff", b"FORM" + struct.pack(">I", 70000) + b"AIFF" + np.random.default_rng(8).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "FORM/AIFF + random")
    put("random.m4a", np.random.default_rng(9).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "random bytes .m4a (system decoder path)")
    put("random.ncw", b"\x01\xa4\x01\x9c" + np.random.default_rng(10).integers(0, 256, 70000, dtype=np.uint8).tobytes(), "NCW magic + random")
    for nm in ("mp3_cbr192.mp3", "flac_24.flac", "ogg_vorbis_q5.ogg", "wavpack_16.wv", "aiff_s24.aiff", "m4a_aac192.m4a"):
        b = (dirp / nm).read_bytes()
        ext = Path(nm).suffix
        put("trunc_" + Path(nm).stem + ext, b[: len(b) // 2], f"{nm} cut in half")
        put("hdr_" + Path(nm).stem + ext, b[:200], f"{nm}: first 200 bytes")
        flip = bytearray(b)
        rng = np.random.default_rng(len(b))
        for pos in rng.integers(64, len(b), 200):
            flip[int(pos)] ^= 0xFF
        put("flip_" + Path(nm).stem + ext, bytes(flip), f"{nm} with 200 corrupted bytes")
    # an MP3 with a huge ID3v2 tag size, an ID3 tag only
    mp3 = (dirp / "mp3_cbr192.mp3").read_bytes()
    put("id3_only.mp3", b"ID3\x03\x00\x00" + bytes([0x7F, 0x7F, 0x7F, 0x7F]) + b"\0" * 100, "ID3v2 header claiming 256 MB, nothing else")
    put("id3_huge_then_audio.mp3", b"ID3\x03\x00\x00" + bytes([0x7F, 0x7F, 0x7F, 0x7F]) + mp3, "ID3v2 size 256 MB before real frames")
    # names: non-ASCII, very long path
    (w / "ünïcødé 音声 🎵.wav").write_bytes(good)
    items.append(("ünïcødé 音声 🎵.wav", "non-ASCII + emoji file name"))
    deep = w / ("d" * 60) / ("e" * 60) / ("f" * 60) / ("g" * 60)
    deep.mkdir(parents=True, exist_ok=True)
    (deep / ("long_" + "x" * 180 + ".wav")).write_bytes(good)
    items.append((str((deep / ("long_" + "x" * 180 + ".wav")).relative_to(w)), "path of 480+ characters"))
    (w / "wrong_ext_is_flac.wav").write_bytes((dirp / "flac_16.flac").read_bytes())
    items.append(("wrong_ext_is_flac.wav", "FLAC data named .wav"))
    (w / "wrong_ext_is_mp3.wav").write_bytes(mp3)
    items.append(("wrong_ext_is_mp3.wav", "MP3 data named .wav"))
    (w / "wrong_ext_is_wav.mp3").write_bytes(good)
    items.append(("wrong_ext_is_wav.mp3", "WAV data named .mp3"))
    (w / "list.json").write_text(json.dumps(items, ensure_ascii=False, indent=0))
    return items


def cmd_weird(a) -> int:
    dirp = Path(a.dir)
    items = weird_set(dirp)
    w = dirp / "_weird"
    log = dirp / "weird.jsonl"
    done = {json.loads(l)["file"] for l in log.read_text().splitlines() if l.strip()} if log.exists() and not a.force else set()
    lo, hi = (int(v) for v in (a.range or "0:100000").split(":"))
    for i, (name, what) in enumerate(items):
        if name in done or not (lo <= i < hi):
            continue
        qw()
        f = w / name
        row = dict(file=name, what=what)
        an = Path(a.scratch or dirp / "_wout") / f"w{i}.json"
        an.parent.mkdir(parents=True, exist_ok=True)
        for p in (an, Path(str(an) + ".txt")):
            if p.exists():
                p.unlink()
        r = run_app(f"weird-an{i}", ["--analyse", str(f), str(an)], timeout=a.timeout)
        t = Path(str(an) + ".txt")
        row["analyse"] = dict(rc=r["rc"], wall_s=r["wall_s"], rss_kb=r["rss_kb"], result=(t.read_text().strip() if t.exists() else "")[:200])
        if an.exists():
            try:
                j = json.loads(an.read_text())
                row["analyse"].update(rate=j.get("rate"), length_s=j.get("length_s"), peak_db=j.get("peak_db"), lufs=j.get("lufs"))
            except Exception:
                pass
        proj = project_for(f, 2.5, an.parent / f"w{i}.lynx")
        out = an.parent / f"w{i}.wav"
        if out.exists():
            out.unlink()
        r2 = run_app(f"weird-ex{i}", ["--export", str(proj), str(out), "--no-warmup"], timeout=a.timeout)
        t2 = Path(str(out) + ".txt")
        res = t2.read_text() if t2.exists() else ""
        row["export"] = dict(rc=r2["rc"], wall_s=r2["wall_s"], rss_kb=r2["rss_kb"], result=(res.strip().splitlines()[-1] if res.strip() else "")[:200],
                             missing_samples=next((l.split("=", 1)[1] for l in res.splitlines() if l.startswith("missing_samples=")), None))
        if out.exists():
            y, _ = ffdecode(out)
            row["export"]["finite"] = bool(np.all(np.isfinite(y)))
            row["export"]["peak"] = float(np.abs(y).max()) if len(y) else 0.0
            out.unlink()
        rcs = (r["rc"], r2["rc"])
        row["verdict"] = ("hang" if 124 in rcs else "crash" if any(c not in (0, 1) for c in rcs) else
                          "loaded" if r["rc"] == 0 else "refused")
        row.update(build=build_id(), date=time.strftime("%Y-%m-%d"), tool="audit-codecs.py weird")
        print(json.dumps({k: row[k] for k in ("file", "verdict")} | {"an": row["analyse"]["result"][:60], "ex": row["export"]["result"][:60]}, ensure_ascii=False), flush=True)
        with open(log, "a") as fh:
            fh.write(json.dumps(row, ensure_ascii=False) + "\n")
    return 0


# ------------------------------------------------------------------------------------------------ summary
def cmd_summary(a) -> int:
    dirp = Path(a.dir)
    out = {}
    for nm, key in (("decode", "name"), ("encode", None), ("weird", "file")):
        p = dirp / f"{nm}.jsonl"
        rows = [json.loads(l) for l in p.read_text().splitlines() if l.strip()] if p.exists() else []
        if key:  # a re-run (--force) appends: the last row per file counts
            last = {}
            for r in rows:
                last[r[key]] = r
            rows = list(last.values())
        out[nm] = rows
    d = out["decode"]
    out["decode_summary"] = dict(files=len(d), passed=sum(r.get("status") == "pass" for r in d),
                                 failed=[(r["name"], r.get("status"), r.get("esr_db"), r.get("lag"), r.get("frames_diff")) for r in d if r.get("status") != "pass"])
    wv = out["weird"]
    out["weird_summary"] = {v: sum(r["verdict"] == v for r in wv) for v in ("loaded", "refused", "crash", "hang")}
    s = json.dumps(out, indent=1, ensure_ascii=False)
    if a.json:
        Path(a.json).write_text(s)
    print(json.dumps({k: out[k] for k in ("decode_summary", "weird_summary")}, indent=1, ensure_ascii=False))
    return 0


# ------------------------------------------------------------------------------------------------ misc
def qw():
    if auditlib is not None and os.environ.get("NOQW") != "1":
        try:
            auditlib.quietwait()
        except Exception:
            pass


def build_id() -> str:
    p = Path(APP + ".commit")
    return p.read_text().strip() if p.exists() else "unknown"


def selftest() -> int:
    with tempfile.TemporaryDirectory() as td:
        d = Path(td)
        x = test_signal(44100, 2, 0.5)
        for bits, fmt in [(16, 1), (24, 1), (32, 3)]:
            p = d / f"t{bits}.wav"
            write_raw_wav(p, x, 44100, bits, fmt)
            y, r = ffdecode(p)
            assert r == 44100 and y.shape == x.shape, (y.shape, x.shape)
            c = compare(x, y)
            assert c["lag"] == 0 and c["esr_db"] < (-85 if bits == 16 else -130), c
        p = d / "rf.wav"
        write_raw_wav(p, x, 44100, 24, rf64=True)
        y, _ = ffdecode(p)
        assert compare(x, y)["esr_db"] < -130
        z = np.concatenate([np.zeros((37, 2)), x, np.repeat(x[-1:], 500, axis=0)])
        c = compare(x, z)
        assert c["lag"] == 37 and c["esr_db"] < -200, c
        assert held_length(np.concatenate([x, np.repeat(x[-1:], 300, axis=0)])) == len(x)
        b = cue_chunks([5], [(10, 20, "R")], ["a"])
        assert b[0][0] == b"cue " and b[1][1][:4] == b"adtl"
        assert nmr_proxy(x, x + 1e-4 * np.random.default_rng(0).standard_normal(x.shape), 44100) < -40
    print("selftest OK")
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--selftest", action="store_true")
    sub = ap.add_subparsers(dest="cmd")
    for nm in ("gen", "decode", "encode", "weird", "summary"):
        s = sub.add_parser(nm)
        s.add_argument("dir")
        s.add_argument("--scratch")
        s.add_argument("--force", action="store_true")
        s.add_argument("--only")
        s.add_argument("--json")
        s.add_argument("--timeout", type=int, default=60)
        s.add_argument("--range", help="weird: items a:b of the list (light chunks of <= 24 files)")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "gen":
        m = gen(Path(a.dir))
        print(f"{len(m)} files in {a.dir}")
        return 0
    return {"decode": cmd_decode, "encode": cmd_encode, "weird": cmd_weird, "summary": cmd_summary}.get(a.cmd, lambda _: ap.print_help() or 2)(a)


if __name__ == "__main__":
    sys.exit(main())
