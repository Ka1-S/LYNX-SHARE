#!/usr/bin/env python3
"""auditlib.py: shared helpers of the 0.1.35 audit tools (scripts/audit/, round 190wi).

Every audit tool imports this module (``sys.path`` holds the script's own folder). It keeps the conventions of
``audit035/protocols/COMMON.md`` in one place:

* paths: the audit folder (``$AUDIT035_ROOT``, default $LYNX_WORK/audit035; LYNX_WORK = the machine's work folder), its ``tools-data/`` and
  ``evidence/<domain>/<ID>/`` folders; nothing of the audit's data lives in the repository;
* the inventory (``INVENTORY.tsv``, ``INVENTORY-SUBROWS.tsv``, ``INVENTORY-LEDGER.tsv``) as dicts;
* evidence records: one JSON object per measured number (value, unit, method = tool + args, build, date, machine,
  reference version) and the card's one-line form ``value unit — tool args — build — date`` (COMMON §3);
* resumable JSONL output (``JsonlLog``: per-item results, a re-run skips the keys already written);
* threshold tables → rubric scores (10 / 8 / 6 / 4, else 2; COMMON §2);
* WAV input / output (16 / 24-bit PCM, 32-bit float, mono / stereo) with numpy, and the common audio metrics;
* ``quietwait()`` before every item of a loop (COMMON-RULES: the perf rounds' quiet window);
* a tiny self-test runner: every tool has ``--selftest`` that builds a fixture in a temporary folder and checks itself.

Only the standard library and numpy are used (no scipy on the audit machine).
"""
from __future__ import annotations

import csv
import datetime as _dt
import io
import json
import math
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import traceback
import wave
from pathlib import Path

WORK = Path(os.environ.get("LYNX_WORK", "$LYNX_WORK"))
AUDIT_ROOT = Path(os.environ.get("AUDIT035_ROOT", str(WORK / "audit035")))
TOOLS_DATA = Path(os.environ.get("AUDIT035_TOOLS_DATA", str(AUDIT_ROOT / "tools-data")))
REPO = Path(__file__).resolve().parents[2]
QUIETWAIT = Path(os.environ.get("AUDIT_QUIETWAIT", str(WORK / "coord-scripts/quietwait.sh")))
DOMAINS = {
    "A": "Instruments", "B": "Effects", "C": "Windows and editors", "D": "Tools and smart features",
    "E": "Engine and sound", "F": "Recording and I/O", "G": "Formats and interop", "H": "Third-party hosting",
    "I": "Collaboration and online", "J": "Project lifecycle", "K": "Design, UX, accessibility, i18n",
    "L": "Stability and reliability", "M": "Performance",
}
DIMENSIONS = [
    "Function parity & completeness", "Output quality", "Professional details & visual feedback", "UX",
    "Performance", "Reliability", "Interop", "Docs & i18n",
]
TIER_WEIGHT = {"top": 3, "common": 2, "rare": 1}
EM_DASH = "—"


# ---------------------------------------------------------------------------------------------------------- paths
def make_dir(d: Path) -> None:
    """The folder and its parents; stops when it hangs on LYNX_WORK and that isn't set."""
    if "$LYNX_WORK" in d.parts:
        sys.exit(f"no folder for {d}: set LYNX_WORK to the work folder (or give this file's own option)")
    d.mkdir(parents=True, exist_ok=True)


def evidence_dir(item_id: str, root: Path | None = None, create: bool = True) -> Path:
    """``<root>/evidence/<domain>/<ID>/`` (the domain is the ID's prefix before the first '-')."""
    root = Path(root) if root else AUDIT_ROOT
    d = root / "evidence" / domain_of(item_id) / item_id
    if create:
        make_dir(d)
    return d


def domain_of(item_id: str) -> str:
    return item_id.split("-", 1)[0] if "-" in item_id else item_id[:1]


def tools_data(*parts: str, create: bool = True) -> Path:
    d = TOOLS_DATA.joinpath(*parts)
    if create:
        make_dir(d)
    return d


# ---------------------------------------------------------------------------------------------------------- TSV
def read_tsv(path: Path | str) -> list[dict]:
    """A tab-separated file with a header row as a list of dicts (no quoting; CR stripped)."""
    with open(path, encoding="utf-8", errors="replace", newline="") as f:  # newline="": a stray CR inside a field is no line end
        text = f.read().replace("\r", "")
    return list(csv.DictReader(io.StringIO(text), delimiter="\t", quoting=csv.QUOTE_NONE))


def write_tsv(path: Path | str, rows: list[dict], fields: list[str] | None = None) -> None:
    fields = fields or (list(rows[0].keys()) if rows else [])
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write("\t".join(fields) + "\n")
        for r in rows:
            f.write("\t".join(str(r.get(k, "")).replace("\t", " ").replace("\n", " ") for k in fields) + "\n")


class Inventory:
    """The Phase 1 inventory: ``items`` (id → row), ``subrows(id)``, ``ledger(id)``."""

    def __init__(self, root: Path | str | None = None):
        self.root = Path(root) if root else AUDIT_ROOT
        self.items = {r["id"]: r for r in read_tsv(self.root / "INVENTORY.tsv")}
        self._sub = None
        self._led = None

    def subrows(self, item_id: str) -> list[dict]:
        if self._sub is None:
            self._sub = {}
            p = self.root / "INVENTORY-SUBROWS.tsv"
            for r in (read_tsv(p) if p.exists() else []):
                self._sub.setdefault(r["parent"], []).append(r)
        return self._sub.get(item_id, [])

    def ledger(self, item_id: str) -> list[dict]:
        if self._led is None:
            self._led = {}
            p = self.root / "INVENTORY-LEDGER.tsv"
            for r in (read_tsv(p) if p.exists() else []):
                self._led.setdefault(r.get("inventory_id", ""), []).append(r)
        return self._led.get(item_id, [])

    def by_domain(self, domain: str) -> list[dict]:
        return [r for r in self.items.values() if r["domain"] == domain]

    def find(self, text: str) -> dict | None:
        """An item by ID, or by name (case-insensitive, exact name first, then a unique substring)."""
        if text in self.items:
            return self.items[text]
        low = text.lower()
        exact = [r for r in self.items.values() if r["name"].lower() == low]
        if exact:
            return exact[0]
        part = [r for r in self.items.values() if low in r["name"].lower()]
        return part[0] if len(part) == 1 else None


# ---------------------------------------------------------------------------------------------------------- build / machine
def git_build(repo: Path | str | None = None, binary: Path | str | None = None) -> str:
    """The build a number was measured with: ``$AUDIT_BUILD`` if set, else ``<binary>.commit`` beside a binary, else the
    short commit of the repository (``-dirty`` when the tree has changes)."""
    if os.environ.get("AUDIT_BUILD"):
        return os.environ["AUDIT_BUILD"]
    if binary:
        side = Path(str(binary) + ".commit")
        if side.exists():
            return side.read_text().strip()[:12]
    repo = Path(repo) if repo else REPO
    try:
        c = subprocess.run(["git", "-C", str(repo), "rev-parse", "--short=10", "HEAD"], capture_output=True, text=True,
                           timeout=20).stdout.strip()
        dirty = subprocess.run(["git", "-C", str(repo), "status", "--porcelain", "--untracked-files=no"],
                               capture_output=True, text=True, timeout=30).stdout.strip()
        return (c or "unknown") + ("-dirty" if dirty else "")
    except Exception:
        return "unknown"


def machine() -> str:
    """'CI', 'Linux WSL', 'Linux', 'Windows native' or 'macOS' (COMMON §3: every number names its machine)."""
    if os.environ.get("CI") or os.environ.get("GITHUB_ACTIONS"):
        return "CI " + platform.system()
    s = platform.system()
    if s == "Linux":
        return "Linux WSL" if "microsoft" in platform.release().lower() else "Linux"
    return {"Windows": "Windows native", "Darwin": "macOS"}.get(s, s)


def today() -> str:
    return _dt.date.today().isoformat()


# ---------------------------------------------------------------------------------------------------------- evidence
def evidence(metric: str, value, unit: str, tool: str, args: str = "", build: str | None = None,
             date: str | None = None, ref: str = "", item: str = "", **extra) -> dict:
    """One measured number with everything COMMON §3 asks for."""
    rec = {"item": item, "metric": metric, "value": value, "unit": unit, "tool": tool, "args": args,
           "build": build or git_build(), "date": date or today(), "machine": machine(), "ref": ref}
    rec.update(extra)
    return rec


def fmt_value(v) -> str:
    if isinstance(v, float):
        if math.isnan(v) or math.isinf(v):
            return str(v)
        a = abs(v)
        return f"{v:.0f}" if a >= 1000 else f"{v:.1f}" if a >= 100 else f"{v:.2f}" if a >= 1 else f"{v:.3g}"
    return str(v)


def evidence_line(rec: dict) -> str:
    """The card's form: ``value unit — tool args — build — date`` (args and ref only when present)."""
    tool = f"`{rec['tool']}{(' ' + rec['args']) if rec.get('args') else ''}`"
    ref = f" (ref {rec['ref']})" if rec.get("ref") else ""
    return (f"{rec['metric']} {fmt_value(rec['value'])} {rec['unit']}".strip() + f" {EM_DASH} {tool}{ref} {EM_DASH} "
            f"{rec['build']} {EM_DASH} {rec['date']}")


class JsonlLog:
    """Append-only, resumable JSONL output: ``done(key)`` tells a re-run which items are already measured."""

    def __init__(self, path: Path | str, key: str = "key"):
        self.path = Path(path)
        self.key = key
        make_dir(self.path.parent)
        self.rows = []
        if self.path.exists():
            for line in self.path.read_text(encoding="utf-8").splitlines():
                line = line.strip()
                if line:
                    try:
                        self.rows.append(json.loads(line))
                    except json.JSONDecodeError:
                        pass  # a line cut by a kill: ignored, the item is measured again
        self._keys = {str(r.get(self.key)) for r in self.rows}

    def done(self, k) -> bool:
        return str(k) in self._keys

    def add(self, row: dict) -> None:
        with open(self.path, "a", encoding="utf-8") as f:
            f.write(json.dumps(row, ensure_ascii=False, sort_keys=True) + "\n")
        self.rows.append(row)
        self._keys.add(str(row.get(self.key)))


def write_json(path: Path | str, data, indent: int = 1) -> None:
    make_dir(Path(path).parent)
    tmp = Path(str(path) + ".tmp")
    tmp.write_text(json.dumps(data, indent=indent, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")
    os.replace(tmp, path)


# ---------------------------------------------------------------------------------------------------------- rubric
def score_from_thresholds(value: float, t10, t8, t6, t4, higher_is_better: bool = False) -> int:
    """A metric onto the rubric with a protocol's 10 / 8 / 6 / 4 thresholds: meeting t10 → 10, t8 → 8, t6 → 6, t4 → 4,
    else 2. ``None`` / NaN → -1 (the caller writes "unmeasured")."""
    if value is None or (isinstance(value, float) and math.isnan(value)):
        return -1
    for t, s in ((t10, 10), (t8, 8), (t6, 6), (t4, 4)):
        if t is None:
            continue
        if (value >= t) if higher_is_better else (value <= t):
            return s
    return 2


def cap(score: int, limit: int, reason: str, caps: list) -> int:
    """Apply a cap and remember why (cards list the caps they applied)."""
    if score > limit:
        caps.append(f"cap {limit}: {reason}")
        return limit
    return score


# ---------------------------------------------------------------------------------------------------------- loop helpers
def quietwait() -> None:
    """Wait while a perf round holds the quiet lock (no-op when the helper is missing or AUDIT_NO_QUIETWAIT=1)."""
    if os.environ.get("AUDIT_NO_QUIETWAIT") == "1" or not QUIETWAIT.exists():
        return
    subprocess.run(["bash", str(QUIETWAIT)], check=False)


def run(cmd: list, timeout: float = 600, env: dict | None = None, cwd=None) -> tuple[int, str, str, float, int]:
    """Run a command with a timeout, nice 10: (rc, stdout, stderr, wall seconds, peak RSS KB of the child)."""
    import resource
    import time
    e = dict(os.environ)
    if env:
        e.update(env)
    t0 = time.monotonic()
    before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    try:
        p = subprocess.run(["nice", "-n", "10"] + [str(c) for c in cmd], capture_output=True, text=True, timeout=timeout,
                           env=e, cwd=cwd, errors="replace")
        rc, out, err = p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired as ex:
        rc, out, err = 124, (ex.stdout or b"").decode("utf-8", "replace") if isinstance(ex.stdout, bytes) else (ex.stdout or ""), "timeout"
    after = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
    return rc, out, err, time.monotonic() - t0, max(after, before)


def find_binary(name: str, env_var: str | None = None) -> Path | None:
    """A LYNX tool binary: ``$<env_var>``, then ``$AUDIT_BIN_DIR/<name>``, then PATH."""
    for cand in ([os.environ.get(env_var)] if env_var else []) + [
            os.path.join(os.environ["AUDIT_BIN_DIR"], name) if os.environ.get("AUDIT_BIN_DIR") else None,
            shutil.which(name)]:
        if cand and os.path.exists(cand):
            return Path(cand)
    return None


# ---------------------------------------------------------------------------------------------------------- audio
def _np():
    import numpy as np
    return np


def read_wav(path: Path | str):
    """(samples float64 [n, channels], rate). 16 / 24 / 32-bit PCM and 32-bit float (WAVE_FORMAT_IEEE_FLOAT and
    WAVE_FORMAT_EXTENSIBLE), parsed by hand because the ``wave`` module refuses float files."""
    np = _np()
    data = Path(path).read_bytes()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise ValueError(f"{path}: not a RIFF/WAVE file")
    pos, fmt, raw = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], int.from_bytes(data[pos + 4:pos + 8], "little")
        body = data[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            tag, ch, rate = int.from_bytes(body[0:2], "little"), int.from_bytes(body[2:4], "little"), int.from_bytes(body[4:8], "little")
            bits = int.from_bytes(body[14:16], "little")
            if tag == 0xFFFE and len(body) >= 26:
                tag = int.from_bytes(body[24:26], "little")
            fmt = (tag, ch, rate, bits)
        elif cid == b"data":
            raw = body
        pos += 8 + size + (size & 1)
    if fmt is None or raw is None:
        raise ValueError(f"{path}: no fmt / data chunk")
    tag, ch, rate, bits = fmt
    if tag == 3 and bits == 32:
        x = np.frombuffer(raw[:len(raw) // 4 * 4], "<f4").astype(np.float64)
    elif tag == 3 and bits == 64:
        x = np.frombuffer(raw[:len(raw) // 8 * 8], "<f8").astype(np.float64)
    elif bits == 16:
        x = np.frombuffer(raw[:len(raw) // 2 * 2], "<i2").astype(np.float64) / 32768.0
    elif bits == 24:
        a = np.frombuffer(raw[:len(raw) // 3 * 3], np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((a[:, 0] | (a[:, 1] << 8) | (a[:, 2] << 16)) << 8 >> 8).astype(np.float64) / 8388608.0
    elif bits == 32:
        x = np.frombuffer(raw[:len(raw) // 4 * 4], "<i4").astype(np.float64) / 2147483648.0
    elif bits == 8:
        x = (np.frombuffer(raw, np.uint8).astype(np.float64) - 128.0) / 128.0
    else:
        raise ValueError(f"{path}: {bits}-bit format {tag}")
    n = len(x) // ch
    return x[:n * ch].reshape(n, ch), rate


def write_wav(path: Path | str, x, rate: int, bits: int = 32) -> None:
    """Write [n] or [n, ch] samples: bits 32 = float, 16 / 24 = PCM (clipped)."""
    np = _np()
    x = np.asarray(x, dtype=np.float64)
    if x.ndim == 1:
        x = x[:, None]
    n, ch = x.shape
    if bits == 32:
        raw, tag = x.astype("<f4").tobytes(), 3
    elif bits == 16:
        raw, tag = (np.clip(np.round(x * 32767.0), -32768, 32767).astype("<i2")).tobytes(), 1
    elif bits == 24:
        v = np.clip(np.round(x * 8388607.0), -8388608, 8388607).astype(np.int32)
        b = np.empty((v.size, 3), np.uint8)
        f = v.reshape(-1)
        b[:, 0], b[:, 1], b[:, 2] = f & 255, (f >> 8) & 255, (f >> 16) & 255
        raw, tag = b.tobytes(), 1
    else:
        raise ValueError(bits)
    block = ch * bits // 8
    fmt = (tag.to_bytes(2, "little") + ch.to_bytes(2, "little") + int(rate).to_bytes(4, "little")
           + (int(rate) * block).to_bytes(4, "little") + block.to_bytes(2, "little") + bits.to_bytes(2, "little"))
    with open(path, "wb") as f:
        f.write(b"RIFF" + (4 + 8 + len(fmt) + 8 + len(raw)).to_bytes(4, "little") + b"WAVE")
        f.write(b"fmt " + len(fmt).to_bytes(4, "little") + fmt)
        f.write(b"data" + len(raw).to_bytes(4, "little") + raw)


def db(x, floor: float = 1e-12) -> float:
    return 20.0 * math.log10(max(float(x), floor))


def rms(x) -> float:
    np = _np()
    x = np.asarray(x, dtype=np.float64)
    return float(np.sqrt(np.mean(x * x))) if x.size else 0.0


def mono(x):
    return x.mean(axis=1) if getattr(x, "ndim", 1) == 2 else x


def esr_db(ref, test) -> float:
    """Error-to-signal ratio 20·log10(rms(test − ref) / rms(ref)) over the common length."""
    np = _np()
    n = min(len(ref), len(test))
    r, t = np.asarray(ref[:n], np.float64), np.asarray(test[:n], np.float64)
    return db(rms(t - r) / max(rms(r), 1e-15))


def find_lag(ref, test, maxlag: int = 4096) -> int:
    """Samples ``test`` is late (+) relative to ``ref`` (FFT cross-correlation of the mono sums)."""
    np = _np()
    a, b = mono(np.asarray(ref, np.float64)), mono(np.asarray(test, np.float64))
    n = 1 << int(math.ceil(math.log2(max(len(a) + len(b), 2))))
    c = np.fft.irfft(np.fft.rfft(b, n) * np.conj(np.fft.rfft(a, n)), n)
    lags = np.concatenate([np.arange(0, maxlag + 1), np.arange(-maxlag, 0)])
    vals = np.concatenate([c[:maxlag + 1], c[-maxlag:]])
    return int(lags[int(np.argmax(vals))])


def third_octave_levels(x, rate: int, lo: float = 31.5, hi: float = 16000.0):
    """(centre frequencies, levels in dB) of a long-term spectrum (Hann-windowed 8192-point Welch average)."""
    np = _np()
    x = mono(np.asarray(x, np.float64))
    nfft = 8192
    if len(x) < nfft:
        x = np.pad(x, (0, nfft - len(x)))
    w = np.hanning(nfft)
    hop = nfft // 2
    acc = np.zeros(nfft // 2 + 1)
    frames = 0
    for s in range(0, len(x) - nfft + 1, hop):
        acc += np.abs(np.fft.rfft(x[s:s + nfft] * w)) ** 2
        frames += 1
    acc /= max(frames, 1)
    f = np.fft.rfftfreq(nfft, 1.0 / rate)
    centres, levels = [], []
    fc = lo
    while fc <= hi * 1.001:
        a, b = fc / 2 ** (1 / 6), fc * 2 ** (1 / 6)
        m = (f >= a) & (f < b)
        centres.append(fc)
        levels.append(10 * math.log10(max(float(acc[m].sum()), 1e-30)))
        fc *= 2 ** (1 / 3)
    return np.array(centres), np.array(levels)


def sine(freq: float, seconds: float, rate: int, amp: float = 0.5, phase: float = 0.0):
    np = _np()
    t = np.arange(int(round(seconds * rate))) / rate
    return amp * np.sin(2 * math.pi * freq * t + phase)


# ---------------------------------------------------------------------------------------------------------- CLI
def add_common_args(ap) -> None:
    ap.add_argument("--selftest", action="store_true", help="build a tiny fixture in a temporary folder, run the tool on it and check the result; exit 0 on success")
    ap.add_argument("--root", default=str(AUDIT_ROOT), help="audit folder (default $AUDIT035_ROOT or $LYNX_WORK/audit035)")


class SelfTest:
    """``with SelfTest('name') as t: t.check(cond, 'what')`` — prints PASS / FAIL lines and exits 1 on any failure."""

    def __init__(self, name: str):
        self.name = name
        self.failures = 0
        self.checks = 0
        self.tmp = None

    def __enter__(self):
        base = os.environ.get("AUDIT_SELFTEST_TMP")
        self.tmp = Path(tempfile.mkdtemp(prefix=f"selftest-{self.name}-", dir=base))
        os.environ.setdefault("AUDIT_NO_QUIETWAIT", "1")
        return self

    def check(self, cond, what: str) -> bool:
        self.checks += 1
        if not cond:
            self.failures += 1
            print(f"  FAIL {what}")
        return bool(cond)

    def __exit__(self, et, ev, tb):
        if et is not None:
            self.failures += 1
            print(f"  FAIL exception: {ev!r}")
            traceback.print_exception(et, ev, tb)
        if self.tmp and os.environ.get("AUDIT_SELFTEST_KEEP") != "1":
            shutil.rmtree(self.tmp, ignore_errors=True)
        status = "PASS" if self.failures == 0 else "FAIL"
        print(f"selftest {self.name}: {status} ({self.checks} checks, {self.failures} failures)")
        sys.exit(0 if self.failures == 0 else 1)


if __name__ == "__main__":
    # the library's own self-test: WAV round trip, evidence line, thresholds, JSONL resume
    with SelfTest("auditlib") as t:
        np = _np()
        x = np.stack([sine(440, 0.1, 48000), sine(660, 0.1, 48000, 0.25)], axis=1)
        for bits, tol in ((32, 1e-7), (24, 2e-7), (16, 4e-5)):
            p = t.tmp / f"x{bits}.wav"
            write_wav(p, x, 48000, bits)
            y, sr = read_wav(p)
            t.check(sr == 48000 and y.shape == x.shape and float(np.max(np.abs(y - x))) < tol, f"wav {bits}-bit round trip")
        t.check(find_lag(x, np.roll(x, 7, axis=0), 64) == 7, "lag search finds +7")
        t.check(esr_db(x[:, 0], x[:, 0] * 1.001) < -55, "ESR of a 0.1 % gain error")
        t.check(score_from_thresholds(0.1, 0.05, 0.2, 0.5, 1.5) == 8, "threshold lower-is-better")
        t.check(score_from_thresholds(0.86, 0.9, 0.85, 0.75, 0.65, True) == 8, "threshold higher-is-better")
        t.check(score_from_thresholds(None, 1, 2, 3, 4) == -1, "unmeasured")
        rec = evidence("ESR", -81.68, "dB", "flref_compare.py", "pair a b", build="abc1234567", date="2026-12-06")
        line = evidence_line(rec)
        t.check(line == "ESR -81.68 dB — `flref_compare.py pair a b` — abc1234567 — 2026-12-06", f"evidence line: {line}")
        log = JsonlLog(t.tmp / "r.jsonl")
        log.add({"key": "a", "v": 1})
        t.check(JsonlLog(t.tmp / "r.jsonl").done("a") and not JsonlLog(t.tmp / "r.jsonl").done("b"), "jsonl resume")
        c, l = third_octave_levels(sine(1000, 1.0, 48000), 48000)
        t.check(abs(c[int(np.argmax(l))] - 1000) < 120, "third-octave peak at 1 kHz")
