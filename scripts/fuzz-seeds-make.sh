#!/usr/bin/env bash
# Makes the small seed files of the fuzz harnesses kept in the repository, tests/fuzz/seeds/<reader> (round 190yh, audit
# L-fuzz). Every seed is a file LYNX itself writes, or a tiny hand-made one: nothing from another product's factory
# content or a user's project (round 190yb's big seed corpora were partly made from FL Studio's factory files and stay
# off the repository). scripts/fuzz-release.sh replays them before each reader is fuzzed.
#
#   scripts/fuzz-seeds-make.sh <LYNX binary> <build-fuzz folder (fuzz_seeds)> [out, default tests/fuzz/seeds]
#
# LYNX writes its demo project (--showcase) and converts it (--convert190rm) to .flp, .als, .dawproject, .flm and .mid;
# fuzz_seeds cuts the plug-in states out of the .flp and makes small SoundFonts. The harnesses that take a selector
# byte first (containers, otherprojects, audio) get one seed per reader they choose. Run headless (no display needed).
# env: APP_LD_LIBRARY_PATH (LYNX's libraries on a machine without them installed)
set -euo pipefail
app="$(realpath "$1")"; fuzz="$(realpath "$2")"
cd "$(dirname "$0")/.."
out="$(mkdir -p "${3:-tests/fuzz/seeds}" && realpath "${3:-tests/fuzz/seeds}")"
work="$(mktemp -d)"; trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/home" "$work/prof"
lynx() { env -u DISPLAY -u WAYLAND_DISPLAY HOME="$work/home" LYNX_PROFILE_DIR="$work/prof" LYNX_TEST_MODE=1 LYNX_NO_FL=1 \
             LD_LIBRARY_PATH="${APP_LD_LIBRARY_PATH:-${LD_LIBRARY_PATH:-}}" timeout 600 "$app" "$@" > /dev/null 2>&1; }
lynx --showcase "$work/demo.lynx" || true
[ -s "$work/demo.lynx" ] || { echo "fuzz-seeds-make: LYNX did not write its demo project" >&2; exit 1; }
for ext in flp als dawproject flm mid; do
    lynx --convert190rm "$work/demo.lynx" "$work/demo.$ext" || true
    [ -s "$work/demo.$ext" ] || echo "fuzz-seeds-make: no .$ext written (skipped)" >&2
done
for r in flp flpstate als containers flm dawproject otherprojects sf2 sfz audio midi lynx juceaudio; do
    rm -rf -- "${out:?}/$r"; mkdir -p "$out/$r"
done
# (fuzz_lynx and fuzz_midi read a selector / flags byte first: 0 = a .lynx project; 0 = the MIDI import's defaults)
{ printf '\000'; cat "$work/demo.lynx"; } > "$out/lynx/demo.lynx"
for ext in flp als dawproject flm; do [ -s "$work/demo.$ext" ] && cp "$work/demo.$ext" "$out/$ext/demo.$ext"; done
[ -s "$work/demo.mid" ] && { printf '\000'; cat "$work/demo.mid"; } > "$out/midi/demo.mid"
[ -s "$work/demo.flp" ] && "$fuzz/fuzz_seeds" flpstate "$out/flpstate" "$work/demo.flp" > /dev/null
"$fuzz/fuzz_seeds" sf2 "$out/sf2" > /dev/null
python3 - "$work" "$out" << 'PY'
import gzip, io, math, os, struct, sys, zipfile, zlib
work, out = sys.argv[1], sys.argv[2]
def put(reader, name, data):
    with open(os.path.join(out, reader, name), "wb") as f:
        f.write(data)
def wav(bits, fmt, channels=2, frames=64, rate=44100, extra=b""):
    if fmt == 1:
        width = bits // 8
        body = bytearray()
        for i in range(frames):
            for c in range(channels):
                v = int(0.4 * math.sin(i * 0.3 + c) * (2 ** (bits - 1) - 1))
                body += (v + 128).to_bytes(1, "little") if bits == 8 else v.to_bytes(width, "little", signed=True)
    else:
        code = "f" if bits == 32 else "d"
        body = b"".join(struct.pack("<" + code, 0.4 * math.sin(i * 0.3 + c)) for i in range(frames) for c in range(channels))
    block = channels * bits // 8
    fmt_chunk = struct.pack("<HHIIHH", fmt, channels, rate, rate * block, block, bits)
    chunks = b"fmt " + struct.pack("<I", len(fmt_chunk)) + fmt_chunk + extra + b"data" + struct.pack("<I", len(body)) + bytes(body)
    return b"RIFF" + struct.pack("<I", 4 + len(chunks)) + b"WAVE" + chunks
# a loop (smpl) and a cue point, as samples carry them
smpl = struct.pack("<9I", 0, 0, 22675, 60, 0, 0, 0, 1, 0) + struct.pack("<6I", 0, 0, 8, 56, 0, 0)
cue = struct.pack("<I", 1) + struct.pack("<II4sIII", 1, 16, b"data", 0, 0, 16)
looped = wav(16, 1, extra=b"smpl" + struct.pack("<I", len(smpl)) + smpl + b"cue " + struct.pack("<I", len(cue)) + cue)
for name, data in (("pcm8.wav", wav(8, 1, 1)), ("pcm16.wav", wav(16, 1)), ("pcm24.wav", wav(24, 1)), ("float32.wav", wav(32, 3)),
                   ("float64.wav", wav(64, 3)), ("looped.wav", looped)):
    put("juceaudio", name, data)
put("audio", "wav-looped", b"\x00" + looped)
put("audio", "wav-float", b"\x00" + wav(32, 3))
# containers: the selector byte, then gzip / zlib / raw deflate / zip / XML
project = open(os.path.join(work, "demo.lynx"), "rb").read()[:65536]
put("containers", "gzip", b"\x00" + gzip.compress(project, 9, mtime=0))
put("containers", "zlib", b"\x01" + zlib.compress(project, 9))
raw = zlib.compressobj(9, zlib.DEFLATED, -15); put("containers", "deflate", b"\x02" + raw.compress(project) + raw.flush())
dawproject = os.path.join(work, "demo.dawproject")
if os.path.exists(dawproject):
    put("containers", "zip", b"\x03" + open(dawproject, "rb").read())
    with zipfile.ZipFile(dawproject) as z:
        put("containers", "xml", b"\x04" + z.read("project.xml"))
# otherprojects: LMMS (0), a tracker module (1), BandLab (2)
lmms = b'''<?xml version="1.0"?><!DOCTYPE lmms-project><lmms-project version="1.0" creator="LMMS"><head bpm="128" timesig_numerator="4" timesig_denominator="4" mastervol="100"/><song><trackcontainer type="song"><track type="0" name="Kicker" muted="0"><instrumenttrack vol="100" pan="0" basenote="57" fxch="0"><instrument name="kicker"><kicker startfreq="150" endfreq="40" decay="440"/></instrument></instrumenttrack><pattern steps="16" pos="0" name="Beat"><note pos="0" len="48" key="57" vol="100" pan="0"/><note pos="96" len="48" key="57" vol="100" pan="0"/></pattern></track></trackcontainer><fxmixer><fxchannel num="0" name="Master" volume="1"/></fxmixer></song></lmms-project>'''
put("otherprojects", "lmms.mmp", b"\x00" + lmms)
put("otherprojects", "lmms.mmpz", b"\x00" + struct.pack(">I", len(lmms)) + zlib.compress(lmms))
mod = bytearray(b"LYNX seed".ljust(20, b"\0"))
sample = bytes((int(60 * math.sin(i / 4.0)) & 0xff) for i in range(64))
for s in range(31):
    mod += b"square".ljust(22, b"\0") + (struct.pack(">HBBHH", len(sample) // 2, 0, 64, 0, 1) if s == 0 else struct.pack(">HBBHH", 0, 0, 0, 0, 1))
mod += bytes([1, 127]) + bytes([0] * 128) + b"M.K."
pattern = bytearray(64 * 4 * 4)
for row in range(0, 64, 4):
    pattern[row * 16:row * 16 + 4] = bytes([0x10 | 0x01, 0xAC, 0x00, 0x00])  # sample 1 at C-2 (period 428)
mod += pattern + sample
put("otherprojects", "module.mod", b"\x01" + bytes(mod))
blx = b'{"revisionId":"seed","song":{"tempo":120,"tracks":[{"id":"t1","name":"Synth","volume":0.8,"pan":0,"type":"midi","regions":[{"id":"r1","startPosition":0,"endPosition":2,"notes":[{"pitch":60,"startPosition":0,"endPosition":0.5,"velocity":100}]}]}]}}'
put("otherprojects", "bandlab.json", b"\x02" + blx)
# sfz: small hand-written ones (a group, a region per key, the #define / #include forms the reader takes)
put("sfz", "basic.sfz", b"<control> default_path=samples/\n<global> ampeg_release=0.3\n<group> lovel=1 hivel=127\n<region> sample=kick.wav key=36\n<region> sample=snare.wav lokey=37 hikey=40 pitch_keycenter=38 loop_mode=one_shot\n")
put("sfz", "defines.sfz", b"#define $KEY 60\n<master> volume=-3\n<group> trigger=attack seq_length=2\n<region> sample=a.wav key=$KEY seq_position=1\n<region> sample=b.wav key=$KEY seq_position=2 tune=-10\n<curve> curve_index=7 v000=0 v127=1\n")
PY
python3 tests/fuzz/make_opus_seeds.py "$out/juceaudio" # (round 192d: Ogg Opus, WebM, Matroska)
find "$out" -type f | sort | while read -r f; do echo "$(stat -c %s "$f") ${f#$out/}"; done
echo "fuzz-seeds-make: $(find "$out" -type f | wc -l) seeds, $(du -sh "$out" | cut -f1)"
