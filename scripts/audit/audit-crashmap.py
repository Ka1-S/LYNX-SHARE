#!/usr/bin/env python3
"""audit-crashmap.py: crash-service reports → signatures → source files → inventory items (L.md §5).

Reads the full crash-service reports (one JSON per report, as 190we's crash_fetch.py stores them) and attributes each
crash / hang to inventory items, per version and OS. Attribution, in order of strength:
  1. ``symbols``: the stack's app frames are named with llvm-symbolizer against the release binary of the report's
     commit (``--symbols DIR``: ``DIR/<commit>/LYNX`` (ELF with debug info) or ``DIR/<commit>/LYNX.exe`` (+ its PDB));
     the first app frame outside the crash handler gives a source file → the inventory's ``code`` owners;
  2. ``module``: the faulting module is a third-party plugin binary (not the app, not a system library) → the hosting
     item of that plugin's format (from the report's ``plugins`` list), "third-party code";
  3. ``steps``: the report's breadcrumb trail (``steps``): the last unfinished action before the crash / hang
     (loading a plugin, making / opening / closing its editor, opening a project of a format, opening the audio device);
  4. ``unattributed`` (kept, counted per version: the share that needs symbols).
Known classes (``KNOWN``: signature + version → item, e.g. 0.1.33's quick-tip bubble crash) are applied first. A
breadcrumb counts only when the crash / hang line comes within 15 s of it.
Today's reports carry module+offset frames only (no names), so without ``--symbols`` the attribution rests on 2 and 3.

The crash-service admin key is read from ``~/.config/lynx/crash-admin-key`` by ``--fetch`` only, passed in an HTTP header
from inside this process, and never printed, logged or put on a command line.

Outputs: ``<root>/evidence/L/crashmap.json`` (per report: id, version, OS, kind, machine hash, signature, attribution;
per item × version: reports, machines, signatures; totals) and, with ``--card-lines``, a dimension-6 "crashes" line per
item.

usage:
  audit-crashmap.py [--reports DIR] [--versions 0.1.31 0.1.32 ...] [--symbols DIR] [--root DIR] [--out FILE]
                    [--card-lines] [--item ID] [--fetch [--fetch-dir DIR]] [--selftest]
"""
from __future__ import annotations

import argparse
import collections
import gzip
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

DEFAULT_REPORTS = al.WORK / "audit035_190we/crash/full"
API = "https://lynx-share.com/api/reports.php"
KEY_FILE = Path(os.path.expanduser("~/.config/lynx/crash-admin-key"))
SYS = re.compile(r"^(libc|libpthread|libstdc|libgcc|ntdll|KERNEL|kernelbase|win32u|USER32|gdi32|combase|libsystem|libdispatch|"
                 r"libc\+\+|ucrtbase|vcruntime|msvcp|CoreFoundation|HIToolbox|AppKit|Foundation|libobjc|libglib|libgobject|"
                 r"libX11|libxcb|libGL|libEGL|libnvidia|nvoglv|ld-linux|libm\.|libdl|d3d|dxgi|opengl32|amdxx|atio|ig\w+icd|"
                 r"libgallium|libvulkan|radeonsi|iris_dri|libdrm|libwayland|libgtk|libgdk|libfreetype|libharfbuzz|libfontconfig|"
                 r"libpipewire|libasound|libjack|libpulse|libdbus|libsystemd|libz\.|libcurl|libssl|libcrypto|HIServices|"
                 r"SkyLight|libswiftCore|CoreGraphics|QuartzCore|Metal|AudioToolbox|CoreAudio|"
                 # (round 190yw: Windows' own audio stack, in a hang inside a WASAPI / DirectSound open; not a plugin)
                 r"AudioSes|MMDevAPI|dsound|wdmaud|ksuser|avrt|AUDIOKSE|ole32|rpcrt4|sechost)", re.I)
# known signatures (signature substring, version prefix, item, note): classes fixed and documented in CHANGELOG
KNOWN = [("LYNX+0x1c4c4a9", "0.1.33", "K-feedback", "0.1.33 X11 quick-tip bubble recursion (#401 #403 #408 #423), fixed in 0.1.34"),
         ("LYNX+0x1c4c4e6", "0.1.33", "K-feedback", "0.1.33 X11 quick-tip bubble recursion (#401 #403 #408 #423), fixed in 0.1.34")]
STEP_WINDOW_S = 15
HANDLER = re.compile(r"onFault|handleCrash|onCrash|getStackBacktrace|_sigtramp|KiUserExceptionDispatcher|UnhandledExceptionFilter|"
                     r"RtlRaiseException|_C_specific_handler|crashguard|CrashGuard")
EXT_ITEM = {"flp": "G-flpImport", "als": "G-alsImport", "lynx": "G-lynx", "dawproject": "G-dawproject", "flm": "G-flm",
            "mid": "G-midiImport", "midi": "G-midiImport", "mmp": "G-lmms", "mmpz": "G-lmms", "band": "G-band",
            "blx": "G-blx", "mod": "G-modules", "xm": "G-modules", "it": "G-modules", "s3m": "G-modules"}
FMT_ITEM = {"VST3": "H-vst3", "CLAP": "H-clap", "VST": "H-vst2", "VST2": "H-vst2", "LV2": "H-lv2", "AU": "H-au",
            "AudioUnit": "H-au", "JSFX": "H-jsfx"}
DEVICE_ITEM = [(r"ASIO", "F-asio"), (r"Windows Audio|WASAPI|DirectSound", "F-wasapi"), (r"CoreAudio|Core Audio", "F-coreAudio"),
               (r"PipeWire", "F-pipewire"), (r"JACK|ALSA", "F-jackAlsa")]


# ------------------------------------------------------------------------------------------------- report parsing
def osname(r):
    o = (r.get("system") or {}).get("os", "")
    return "Windows" if o.startswith("Win") else "macOS" if o.startswith("Mac") else "Linux" if o.startswith("Linux") else (o or "?")


def machine_hash(r) -> str:
    s = r.get("system") or {}
    ov = re.sub(r"kernel \S+", "", re.sub(r"^<machine>\s*", "", s.get("osVersion", "")))[:40]
    return hashlib.sha1(repr((osname(r), s.get("cpu"), s.get("cores"), s.get("memoryMb"), ov)).encode()).hexdigest()[:10]


def stack_text(r) -> str:
    return (r.get("crash") or {}).get("text") or (r.get("hang") or {}).get("text") or ""


def frames(text):
    """[(symbol, module, offset hex)] innermost first; ('EXC', module, offset) alone for a Windows exception line."""
    out = []
    for l in text.replace("\r", "").split("\n"):
        if l.startswith("LYNX UI thread not responding") and out:
            break  # a hang report: the first sample only
        m = re.search(r"exception 0x([0-9a-f]+).*? at (\S+)\+0x([0-9a-f]+)", l)
        if m:
            return [("EXC", m.group(2), m.group(3))] + out
        m = re.match(r"\s*\d+:\s+(\S+?)\+0x([0-9a-f]+)(?:\s+\((.+)\))?\s*$", l)
        if m:
            out.append(((m.group(3) or "").strip(), m.group(1), m.group(2)))
            continue
        m = re.match(r".*/([^/(]+)\((\S*?)\+0x([0-9a-f]+)\)", l)
        if m:
            out.append((m.group(2), m.group(1), m.group(3)))
            continue
        m = re.match(r"\d+\s+(.+?)\s{2,}0x[0-9a-f]+ (\S+) \+ (\d+)", l)
        if m:
            out.append((m.group(2), m.group(1).strip(), hex(int(m.group(3)))[2:]))
    return out


def is_app(module: str) -> bool:
    return module in ("LYNX", "LYNX SHARE") or module.lower().endswith(".exe")  # renamed copies of LYNX.exe included


def app_frames(fr, kind):
    """Frames after the crash handler (the signal / exception frames), app or not."""
    if fr and fr[0][0] == "EXC":
        return fr[:1]
    idx = 0
    for i, f in enumerate(fr):
        if HANDLER.search(f[0] or "") or (f[1].startswith("libc") and i < 6 and kind != "hang"):
            idx = i + 1
    return fr[idx:] or fr


def signature(r):
    t = stack_text(r)
    if not t:
        return "(no stack)", None
    fr = frames(t)
    if fr and fr[0][0] == "EXC":
        return f"EXC {fr[0][1]}+0x{fr[0][2]}", fr[0]
    rest = app_frames(fr, r.get("kind"))
    for f in rest:
        if not SYS.match(f[1]):
            name = f[0] if f[0] and not f[0].startswith("py_tpbase") else ""
            # (round 190zt, audit L-crashLinux 441727) yabridge's library runs a bridged Windows plugin: its stalls and
            # crashes are a plugin's, filed apart from LYNX's own
            tag = "bridged plugin (yabridge) " if f[1].startswith("libyabridge") else ""
            return tag + f"{f[1]}+0x{f[2]}" + (f" {name[:60]}" if name else ""), f
    return (f"{rest[0][1]}+0x{rest[0][2]}" if rest else "(unparsed)"), (rest[0] if rest else None)


# ------------------------------------------------------------------------------------------------- symbols
class Symbolizer:
    def __init__(self, symdir: Path | None):
        self.dir = symdir
        self.tool = os.environ.get("LLVM_SYMBOLIZER") or shutil.which("llvm-symbolizer") or next(
            (p for p in ("/home/kauan/opt/llvm18-190kz/usr/bin/llvm-symbolizer-18", "/home/kauan/opt/llvm-dl/root/usr/bin/llvm-symbolizer-22")
             if os.path.exists(p)), None)
        self.cache = {}

    def binary(self, commit: str, module: str):
        if not self.dir or not commit:
            return None
        for cand in (self.dir / commit / module, self.dir / commit[:10] / module, self.dir / commit / ("LYNX.exe" if module.lower().endswith(".exe") else "LYNX")):
            if cand.exists():
                return cand
        return None

    def files(self, commit: str, module: str, offsets: list[str]) -> list[str]:
        """Source files (repo-relative, innermost first) of the given module offsets, or []."""
        b = self.binary(commit, module)
        if not b or not self.tool:
            return []
        base = 0
        if b.suffix.lower() == ".exe":
            import struct
            head = b.read_bytes()[:4096]
            pe = struct.unpack_from("<I", head, 0x3C)[0]
            magic = struct.unpack_from("<H", head, pe + 24)[0]
            base = struct.unpack_from("<Q", head, pe + 48)[0] if magic == 0x20B else struct.unpack_from("<I", head, pe + 52)[0]
        out = []
        for off in offsets:
            key = (str(b), off)
            if key not in self.cache:
                p = subprocess.run([self.tool, "--obj=" + str(b), "--inlining=false", hex(base + int(off, 16))],
                                   capture_output=True, text=True, timeout=120, errors="replace")
                lines = [l for l in p.stdout.splitlines() if l.strip()]
                self.cache[key] = lines[1].rsplit(":", 2)[0] if len(lines) >= 2 and not lines[1].startswith("??") else ""
            f = self.cache[key]
            if f:
                m = re.search(r"((?:src|tools|tests|third_party)/.+)$", f.replace("\\", "/"))
                out.append(m.group(1) if m else f)
        return out


# ------------------------------------------------------------------------------------------------- attribution
def owners(inv: al.Inventory):
    exact, prefix = collections.defaultdict(set), []
    for iid, r in inv.items.items():
        toks = r.get("code", "").split()
        skip = False
        for t in toks:
            if skip:
                skip = False
                continue
            if t == "enum":
                skip = True
                continue
            t = t.lstrip("!")
            if "/" not in t:
                continue
            rel = t if t.startswith(("src/", "tools/", "tests/", "scripts/", ".github/")) else "src/" + t
            if rel.endswith("/*"):
                prefix.append((rel[:-1], iid))
            elif os.path.splitext(rel)[1]:
                exact[rel].add(iid)
            else:
                prefix.append((rel + ".", iid))
    return exact, prefix


def items_of_file(f, own):
    exact, prefix = own
    hit = set(exact.get(f, set()))
    hit |= {iid for p, iid in prefix if f.startswith(p)}
    return hit


def from_steps(r):
    """(items, evidence text) from the breadcrumb trail: the last unfinished action before the crash / hang line."""
    raw = r.get("steps") or []
    secs = []
    for x in raw:
        m = re.match(r"^(\d\d):(\d\d):(\d\d) ", x)
        secs.append(int(m.group(1)) * 3600 + int(m.group(2)) * 60 + int(m.group(3)) if m else None)
    steps = [re.sub(r"^\d\d:\d\d:\d\d ", "", x) for x in raw]
    # round 190yw (ledger F-deviceSetup): a hang report carries the stack of ONE stall, named by its file; the trail is
    # cut at that stall's line, not at the session's first one (a 2 s stall while the device opened at start-up made
    # later, unrelated stalls count as "device open": 0.1.32 / 0.1.33 LYNX.exe+0x3a5662, +0x2262f98, +0x1734f9)
    hang_file = ((r.get("hang") or {}).get("file") or "") if r.get("kind") != "crash" else ""
    cut = next((i for i, x in enumerate(steps) if hang_file and x.startswith("UI not responding") and x.endswith(hang_file)), None)
    if cut is None:
        cut = next((i for i, x in enumerate(steps) if x.startswith(("crashed:", "UI not responding"))), len(steps))
    t_end = secs[cut] if cut < len(steps) else None
    steps = steps[:cut]

    def near(i):  # the action happened within STEP_WINDOW_S before the crash / hang line (unknown time: accepted)
        if t_end is None or secs[i] is None:
            return True
        return 0 <= (t_end - secs[i]) % 86400 <= STEP_WINDOW_S
    fmt_of = {p.get("name"): p.get("format") for p in (r.get("plugins") or [])}
    for i in range(len(steps) - 1, -1, -1):
        s = steps[i]
        later = steps[i + 1:]
        if not near(i):
            break
        m = re.match(r"loading plugin (.+?) \((\w+)", s)
        if m and not any(x.startswith("loaded plugin " + m.group(1)) for x in later):
            return {FMT_ITEM.get(m.group(2), "H-pluginState"), "H-scan" if "scan" in s else FMT_ITEM.get(m.group(2), "H-pluginState")}, s
        m = re.match(r"(making|opening|closing) the editor of (.+)$", s)
        if m and not (m.group(1) != "closing" and any(x.startswith("editor shown: " + m.group(2)) for x in later)):
            return {"H-pluginState"} | ({FMT_ITEM[fmt_of[m.group(2)]]} if fmt_of.get(m.group(2)) in FMT_ITEM else set()), s
        m = re.match(r"opening project .*\.(\w+)$", s)
        if m and not later:
            return {EXT_ITEM.get(m.group(1).lower(), "J-loading"), "J-loading"}, s
        if s.startswith("opening the audio device") and not any(x.startswith("audio device opened") for x in later):
            it = next((iid for rx, iid in DEVICE_ITEM if re.search(rx, s)), "F-deviceSetup")
            return {it, "F-deviceSetup"}, s
        if s == "closing" and not later:
            return {"J-saveSafety"} if False else set(), s  # shutdown crashes: kept unattributed, the step is recorded
    return set(), ""


def plugin_of_module(mod: str, plugins: list):
    """The plugin of the report's list whose name matches a module file name ("Serum2.dll" ~ "Serum 2")."""
    key = re.sub(r"[^a-z0-9]", "", re.sub(r"\.(dll|vst3|so|clap|component|dylib|exe)$", "", mod.lower()))
    for p in plugins:
        n = re.sub(r"[^a-z0-9]", "", (p.get("name") or "").lower())
        if n and key and (n in key or key in n):
            return p
    return None


def attribute(r, sig_frame, sym: Symbolizer, own):
    commit = (r.get("app") or {}).get("commit", "")
    sig = signature(r)[0]
    ver = (r.get("app") or {}).get("version", "")
    for sub, vp, iid, note in KNOWN:
        if sub in stack_text(r) and (ver == vp or ver.startswith(vp + ".")):
            return [iid], "known", note
    fr = frames(stack_text(r))
    rest = app_frames(fr, r.get("kind"))
    # 1. symbols
    app = [f for f in rest if is_app(f[1])]
    if app and sym.dir:
        files = sym.files(commit, app[0][1], [f[2] for f in app[:12]])
        for f in files:
            its = items_of_file(f, own)
            if its:
                return sorted(its), "symbols", f
    # 2. third-party module
    mod = sig_frame[1] if sig_frame else ""
    if mod and not is_app(mod) and not SYS.match(mod):
        m = re.search(r"yabridge-(vst3|vst2|clap)", mod.lower())
        p = plugin_of_module(mod, r.get("plugins") or [])
        if m:
            its = {FMT_ITEM[m.group(1).upper()]}
        elif p and p.get("format") in FMT_ITEM:
            its = {FMT_ITEM[p["format"]]}
        else:
            its = {"H-pluginState"}
        return sorted(its | {"H-sandbox"}), "module", f"third-party module {mod}" + (f" ({p.get('name')})" if p else "")
    # 3. steps
    its, why = from_steps(r)
    if its:
        return sorted(its), "steps", why
    return [], "unattributed", why


def load_reports(d: Path, versions):
    out = []
    for f in sorted(d.glob("*.json")):
        try:
            r = json.loads(f.read_text(encoding="utf-8", errors="replace"))
        except json.JSONDecodeError:
            continue
        if r.get("test") or not r.get("kind"):
            continue
        v = (r.get("app") or {}).get("version", "")
        if versions and not any(v == p or v.startswith(p + ".") for p in versions):
            continue
        out.append(r)
    return out


def build_map(reports, inv, sym):
    own = owners(inv)
    rows = []
    for r in reports:
        sig, sf = signature(r)
        its, how, why = attribute(r, sf, sym, own)
        rows.append({"id": r.get("id"), "version": (r.get("app") or {}).get("version", ""), "os": osname(r),
                     "kind": r.get("kind"), "machine": machine_hash(r), "signature": sig, "items": its,
                     "attributed_by": how, "why": why[:160], "commit": (r.get("app") or {}).get("commit", "")})
    per_item = collections.defaultdict(lambda: collections.defaultdict(lambda: {"reports": 0, "crash": 0, "hang": 0, "machines": set(), "signatures": collections.Counter()}))
    for x in rows:
        if x["kind"] not in ("crash", "hang", "manual"):
            continue
        for iid in x["items"]:
            c = per_item[iid][x["version"]]
            c["reports"] += 1
            c[x["kind"] if x["kind"] in ("crash", "hang") else "crash"] += 0 if x["kind"] == "manual" else 1
            c["machines"].add(x["machine"])
            c["signatures"][x["signature"]] += 1
    items = {}
    for iid, vs in per_item.items():
        items[iid] = {v: {"reports": c["reports"], "crash": c["crash"], "hang": c["hang"], "machines": len(c["machines"]),
                          "top_signatures": c["signatures"].most_common(3)} for v, c in sorted(vs.items())}
    tot = collections.Counter(x["attributed_by"] for x in rows if x["kind"] in ("crash", "hang", "manual"))
    by_ver = collections.defaultdict(collections.Counter)
    for x in rows:
        by_ver[x["version"]][x["kind"]] += 1
    return {"reports": rows, "items": items, "attribution": dict(tot), "by_version": {v: dict(c) for v, c in sorted(by_ver.items())}}


def card_line(iid, entry, build, date):
    if not entry:
        return f"{iid}\tcrashes 0 attributed (crash service, all versions read) {al.EM_DASH} `audit-crashmap.py --item {iid}` {al.EM_DASH} {build} {al.EM_DASH} {date}"
    parts = ", ".join(f"{v}: {c['crash']} crash / {c['hang']} hang on {c['machines']} machines" for v, c in entry.items())
    top = max((s for c in entry.values() for s in c["top_signatures"]), key=lambda s: s[1], default=("", 0))
    return (f"{iid}\tcrash reports {parts}; top signature `{top[0]}` {al.EM_DASH} `audit-crashmap.py --item {iid}` "
            f"{al.EM_DASH} {build} {al.EM_DASH} {date}")


# ------------------------------------------------------------------------------------------------- fetch
def fetch(dest: Path, versions) -> None:
    """List + fetch full reports into dest (skips present ones). The key never leaves this process except as a header."""
    al.make_dir(dest)
    key = KEY_FILE.read_text().strip()
    hdr = {"X-Admin-Key": key, "User-Agent": "lynx-audit"}
    lst = json.loads(urllib.request.urlopen(urllib.request.Request(API + "?action=list", headers=hdr), timeout=60).read())
    (dest.parent / "list.json").write_text(json.dumps(lst))
    reps = [r for r in lst.get("reports", []) if not versions or any(r.get("version", "") == p or r.get("version", "").startswith(p + ".") for p in versions)]
    done = fail = 0
    for r in reps:
        f = dest / (r["id"] + ".json")
        if f.exists():
            continue
        try:
            data = urllib.request.urlopen(urllib.request.Request(API + "?action=get&id=" + r["id"], headers=hdr), timeout=30).read()
            try:
                data = gzip.decompress(data)
            except OSError:
                pass
            d = json.loads(data)
            d.setdefault("received", r.get("received"))
            f.write_text(json.dumps(d))
            done += 1
        except Exception as e:  # noqa: BLE001 — print the type only (never the request, which holds the key)
            fail += 1
            print("fail", r["id"], type(e).__name__)
        time.sleep(0.05)
    del key, hdr
    print(f"fetch: selected={len(reps)} fetched={done} failed={fail} → {dest}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    al.add_common_args(ap)
    ap.add_argument("--reports", help=f"folder of full report JSONs (default: tools-data/crash/full if present, else {DEFAULT_REPORTS})")
    ap.add_argument("--versions", nargs="*", default=["0.1.31", "0.1.32", "0.1.33", "0.1.34"])
    ap.add_argument("--symbols", help="folder <commit>/LYNX(.exe) of release binaries with symbols")
    ap.add_argument("--out", help="default <root>/evidence/L/crashmap.json")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--item")
    ap.add_argument("--fetch", action="store_true", help="refresh the reports from the crash service first (key file, header only)")
    ap.add_argument("--fetch-dir", help="default tools-data/crash/full")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    root = Path(a.root)
    fd = Path(a.fetch_dir) if a.fetch_dir else al.tools_data("crash", create=False) / "full"
    if a.fetch:
        fetch(fd, a.versions)
    rd = Path(a.reports) if a.reports else (fd if fd.exists() and any(fd.glob("*.json")) else DEFAULT_REPORTS)
    if not rd.is_dir():
        ap.error(f"no {rd}: set LYNX_WORK to the work folder, or give --reports (or --fetch)")
    inv = al.Inventory(root)
    reports = load_reports(rd, a.versions)
    m = build_map(reports, inv, Symbolizer(Path(a.symbols) if a.symbols else None))
    build = al.git_build()
    out = {"tool": "audit-crashmap.py", "args": f"--reports {rd} --versions {' '.join(a.versions)}" + (f" --symbols {a.symbols}" if a.symbols else ""),
           "build": build, "date": al.today(), "machine": al.machine(), **m}
    op = Path(a.out) if a.out else root / "evidence" / "L" / "crashmap.json"
    al.write_json(op, out)
    n = sum(m["attribution"].values())
    print(f"reports {len(reports)} (crash/hang/manual {n}); attributed: " +
          ", ".join(f"{k} {v} ({100 * v / max(n, 1):.0f} %)" for k, v in sorted(m["attribution"].items())) +
          f"; items with crashes {len(m['items'])} → {op}")
    if a.card_lines:
        for iid in ([a.item] if a.item else sorted(m["items"])):
            print(card_line(iid, m["items"].get(iid), build, al.today()))
    return 0


def selftest():
    with al.SelfTest("audit-crashmap") as t:
        rd = t.tmp / "full"
        rd.mkdir()
        sysw = {"os": "Windows 11", "osVersion": "x", "cpu": "c", "cores": 8, "memoryMb": 16000}
        reps = [
            {"id": "a", "kind": "crash", "app": {"version": "0.1.33", "commit": "abc"}, "system": sysw,
             "plugins": [{"name": "Serum 2", "format": "VST3"}],
             "crash": {"text": "exception 0xc0000005 (access violation) at Serum2.dll+0x1234\n0: Serum2.dll+0x1234\n"}},
            {"id": "b", "kind": "hang", "app": {"version": "0.1.33", "commit": "abc"}, "system": dict(sysw, os="Linux"),
             "steps": ["10:00:00 opening project <file>.flp", "10:00:05 UI not responding: stack in x"],
             "hang": {"text": "LYNX UI thread not responding for 2000 ms (sample 1)\n0: libc.so.6+0xecb9f  (clock_nanosleep)\n1: LYNX+0x215f550\n"}},
            {"id": "c", "kind": "crash", "app": {"version": "0.1.34", "commit": "def"}, "system": sysw,
             "steps": ["10:00:00 loading plugin Vital (VST3, Vital.vst3)", "10:00:01 crashed: backtrace"],
             "crash": {"text": "exception 0xc0000005 (access violation) at LYNX.exe+0x99\n"}},
            {"id": "d", "kind": "crash", "app": {"version": "0.1.34", "commit": "def"}, "system": sysw,
             "crash": {"text": "exception 0xc0000005 (access violation) at LYNX.exe+0x77\n"}},
            {"id": "f", "kind": "crash", "app": {"version": "0.1.33", "commit": "abc"}, "system": dict(sysw, os="Linux"),
             "steps": ["10:00:00 opening project <file>.lynx", "10:09:00 crashed: backtrace"],
             "crash": {"text": "0: LYNX+0x1c4c4a9\n1: LYNX+0x5\n"}},
            {"id": "g", "kind": "crash", "app": {"version": "0.1.33", "commit": "abc"}, "system": dict(sysw, os="Linux"),
             "steps": ["10:00:00 opening project <file>.lynx", "10:09:00 crashed: backtrace"],
             "crash": {"text": "0: LYNX+0x123\n"}},
            {"id": "e", "kind": "crash", "test": True, "app": {"version": "0.1.34"}, "system": sysw},
            # round 190yw: the three field hangs the audit had under "device open" (their own stall came later; the trail
            # was cut at the first stall, during the open): regression cases, never F-deviceSetup by steps
            {"id": "h1", "kind": "hang", "app": {"version": "0.1.32", "commit": "abc"}, "system": sysw,
             "steps": ["01:58:13 opening the audio device Windows Audio: Speakers (High Definition Audio Device)",
                       "01:58:14 UI not responding: stack in autosave\\hang 2026-12-02 01-58-14.txt", "01:58:14 audio device opened",
                       "01:58:21 Playlist picture: 1003 x 704 px at 125 %", "01:59:34 UI not responding: stack in autosave\\hang 2026-12-02 01-59-34.txt"],
             "hang": {"file": "hang 2026-12-02 01-59-34.txt",
                      "text": "LYNX UI thread not responding for 2105 ms (sample 1)\n0: win32u.dll+0x2944  (NtUserGetWindowPlacement + 0x14)\n1: LYNX.exe+0x3a5662\n"}},
            {"id": "h2", "kind": "hang", "app": {"version": "0.1.32", "commit": "abc"}, "system": sysw,
             "steps": ["23:07:00 opening the audio device Windows Audio: Headphones (High Definition Audio Device)",
                       "23:07:01 UI not responding: stack in autosave\\hang 2026-12-02 23-07-01.txt", "23:07:01 audio device opened",
                       "23:07:10 UI responding again after 5 s", "23:07:12 UI not responding: stack in autosave\\hang 2026-12-02 23-07-12.txt"],
             "hang": {"file": "hang 2026-12-02 23-07-12.txt",
                      "text": "LYNX UI thread not responding for 3061 ms (sample 1)\n0: win32u.dll+0xae54  (NtUserPrintWindow + 0x14)\n1: LYNX.exe+0x2262f98\n"}},
            {"id": "h3", "kind": "hang", "app": {"version": "0.1.33", "commit": "abc"}, "system": sysw,
             "steps": ["11:09:45 opening the audio device Windows Audio: Speakers (Realtek High Definition Audio)",
                       "11:09:47 UI not responding: stack in autosave\\hang 2026-12-05 11-09-47.txt", "11:09:48 audio device opened",
                       "11:09:55 UI not responding: stack in autosave\\hang 2026-12-05 11-09-55.txt"],
             "hang": {"file": "hang 2026-12-05 11-09-55.txt",
                      "text": "LYNX UI thread not responding for 73974 ms (sample 1)\n0: win32u.dll+0x1104  (NtUserGetMessage + 0x14)\n1: USER32.dll+0x2212e  (GetMessageW + 0x2e)\n2: LYNX.exe+0x1734f9\n"}},
            # ... and a stall that IS inside the open (its own line before "audio device opened") still is
            {"id": "h4", "kind": "hang", "app": {"version": "0.1.33", "commit": "abc"}, "system": sysw,
             "steps": ["11:09:45 opening the audio device Windows Audio: Speakers (Realtek High Definition Audio)",
                       "11:09:47 UI not responding: stack in autosave\\hang 2026-12-05 11-09-47.txt", "11:09:58 audio device opened"],
             "hang": {"file": "hang 2026-12-05 11-09-47.txt",
                      "text": "LYNX UI thread not responding for 2000 ms (sample 1)\n0: AudioSes.dll+0x1234\n1: LYNX.exe+0x99\n"}},
        ]
        for r in reps:
            (rd / (r["id"] + ".json")).write_text(json.dumps(r))
        root = t.tmp / "audit"
        root.mkdir()
        al.write_tsv(root / "INVENTORY.tsv", [{"id": "G-flpImport", "domain": "G", "name": "flp", "code": "core/FlpImport"}],
                     ["id", "domain", "name", "code"])
        out = t.tmp / "cm.json"
        import contextlib
        import io
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = main(["--reports", str(rd), "--root", str(root), "--out", str(out), "--card-lines", "--versions", "0.1.32", "0.1.33", "0.1.34"])
        t.check(rc == 0, "runs")
        d = json.loads(out.read_text())
        by = {x["id"]: x for x in d["reports"]}
        t.check(len(by) == 10, "test report skipped")
        for hid in ("h1", "h2", "h3"):
            t.check("F-deviceSetup" not in by[hid]["items"], f"{hid}: a later stall is not the device open ({by[hid]})")
        t.check(by["h4"]["attributed_by"] == "steps" and {"F-deviceSetup", "F-wasapi"} <= set(by["h4"]["items"]),
                f"a stall inside the open is ({by['h4']})")
        t.check(by["f"]["items"] == ["K-feedback"] and by["f"]["attributed_by"] == "known", "known 0.1.33 bubble class")
        t.check(by["g"]["attributed_by"] == "unattributed", "a step 9 min before the crash is not its cause")
        t.check(by["a"]["attributed_by"] == "module" and "H-vst3" in by["a"]["items"], f"third-party module → H-vst3 ({by['a']})")
        t.check(by["b"]["attributed_by"] == "steps" and "G-flpImport" in by["b"]["items"], "steps: opening an .flp → G-flpImport")
        t.check(by["b"]["signature"] == "LYNX+0x215f550", f"hang signature skips libc ({by['b']['signature']})")
        t.check(by["c"]["items"] == ["H-vst3"], f"unfinished plugin load → H-vst3 ({by['c']['items']})")
        t.check(by["d"]["attributed_by"] == "unattributed", "no clue → unattributed")
        t.check(d["items"]["H-vst3"]["0.1.34"]["crash"] == 1, "per item per version count")
        t.check("G-flpImport\tcrash reports 0.1.33: 0 crash / 1 hang" in buf.getvalue(), "card line")
        # the key never appears in output (the self-test has no key; check the code path does not print headers)
        t.check("X-Admin-Key" not in buf.getvalue(), "no key header in output")


if __name__ == "__main__":
    sys.exit(main())
