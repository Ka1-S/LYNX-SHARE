#!/usr/bin/env python3
"""audit-a11y.py: accessibility measurements (protocol K §4.3 / §6, round 190wi).

Modes (combine freely):
  --contrast         WCAG 2 contrast of the theme tokens, per built-in theme. The palettes are derived exactly as LYNX
                     does (a Python port of core/ThemePalette.cpp derivePalette, with the built-in palette, the Palette
                     field order and the built-in themes parsed from the source, so it follows code changes). Pairs and
                     floors: text 4.5:1, disabled text 3:1, UI parts (outlines, arcs, accent marks) 3:1. Card: K-a11yVision
                     dimension 2 (all pairs pass → 10 when no colour-only information is counted; ≤ 2 failing pairs → 6;
                     more → 4) — the "colour-only" count is a manual column.
  --colourblind [png …]  Machado, Oliveira & Fernandes 2009 (severity 1.0) protanopia / deuteranopia / tritanopia in
                     linear RGB. Without PNGs: ΔE (CIE76, Lab) of the state pairs that must stay apart (LED on/off, meter
                     low/mid/clip, step on/off, accent vs record, selection vs panel …) per theme and simulation; a pair
                     whose simulated ΔE < 12 while the normal one is ≥ 12 is a colour-blind risk. With PNGs: writes
                     <name>-<sim>.png beside --out (Pillow, or the built-in PNG reader/writer).
  --counts           the 190we a11y_counts.sh greps in Python (setTitle / setDescription / setHelpText /
                     createAccessibilityHandler / keyboard focus / focus traversers / tooltips / colour-blind and
                     high-contrast options / key-map actions / literal font sizes). K-a11yScreenReader / Keyboard leads.
  --atspi --app LYNX  start LYNX headless under Xvfb with an AT-SPI bus and walk the accessible tree per top window:
                     % of interactive controls with a name, role and value (K §4.3 "Screen reader"). Needs the
                     gi.repository.Atspi bindings, dbus-launch and at-spi2-registryd; when missing it says what is
                     missing and exits 3 (not available on the audit WSL today: no Atspi typelib).

Outputs: ``evidence/K/K-a11yVision/contrast.json``, ``colourblind.json``, ``evidence/K/K-a11yScreenReader/counts.json``
(+ ``atspi.json``); ``--card-lines`` prints the card lines.

Usage:
  audit-a11y.py --contrast --colourblind --counts [--repo ~/projetos/lynx] [--card-lines]
  audit-a11y.py --colourblind shots/*.png --out /tmp/cb
  audit-a11y.py --atspi --app build/LYNX [--seconds 20]
  audit-a11y.py --selftest
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-a11y.py"
STEP_GROUP_LIFT, STEP_GROUP_TINT = 0.10, 0.09


# ------------------------------------------------------------------------------------------ colour maths (port)
def ch(c, s):
    return (c >> s) & 0xff


def rgb(r, g, b):
    cl = lambda v: max(0, min(255, int(v)))  # noqa: E731
    return 0xff000000 | (cl(r) << 16) | (cl(g) << 8) | cl(b)


def mix(a, b, t):
    t = max(0.0, min(1.0, t))
    f = lambda x, y: int(round_half_away(x + (y - x) * t))  # noqa: E731
    return rgb(f(ch(a, 16), ch(b, 16)), f(ch(a, 8), ch(b, 8)), f(ch(a, 0), ch(b, 0)))


def round_half_away(v):
    import math
    return math.floor(v + 0.5) if v >= 0 else -math.floor(-v + 0.5)


def lum(c):
    def lin(v):
        v /= 255.0
        return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
    return 0.2126 * lin(ch(c, 16)) + 0.7152 * lin(ch(c, 8)) + 0.0722 * lin(ch(c, 0))


def contrast(a, b):
    la, lb = lum(a), lum(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


def readable_on(bg):
    white, dark = 0xffffffff, 0xff111214
    return white if contrast(white, bg) * 1.7 >= contrast(dark, bg) else dark


def with_contrast(c, bg, ratio):
    c |= 0xff000000
    if contrast(c, bg) >= ratio:
        return c
    dark_bg = lum(bg) < lum(c) or (lum(bg) == lum(c) and lum(bg) < 0.18)
    for target in ((0xffffffff, 0xff000000) if dark_bg else (0xff000000, 0xffffffff)):
        if contrast(target, bg) < ratio:
            continue
        lo, hi = 0.0, 1.0
        for _ in range(24):
            m = 0.5 * (lo + hi)
            if contrast(mix(c, target, m), bg) >= ratio:
                hi = m
            else:
                lo = m
        amount = hi
        while amount <= 1.0:
            cc = mix(c, target, amount)
            if contrast(cc, bg) >= ratio:
                return cc
            amount += 1.0 / 512.0
        return target
    return 0xffffffff if contrast(0xffffffff, bg) >= contrast(0xff000000, bg) else 0xff000000


class PaletteSource:
    """Field order (Palette struct), the built-in palette and the built-in themes, parsed from the source tree."""

    def __init__(self, repo: Path):
        h = (repo / "src/core/ThemePalette.h").read_text(encoding="utf-8")
        cpp = (repo / "src/core/ThemePalette.cpp").read_text(encoding="utf-8")
        body = re.search(r"struct Palette\s*\{(.*?)bool operator==", h, re.S).group(1)
        body = re.sub(r"//[^\n]*", "", body)
        self.fields = re.findall(r"(\w+)\s*(?=[,;])", re.sub(r"std::uint32_t", "", body))
        bi = re.search(r"constexpr Palette builtIn\s*\{(.*?)\};", cpp, re.S).group(1)
        vals = [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{8})", re.sub(r"//[^\n]*", "", bi))]
        if len(vals) != len(self.fields):
            raise ValueError(f"palette parse: {len(vals)} values for {len(self.fields)} fields")
        self.builtin = dict(zip(self.fields, vals))
        self.themes = [(n, int(a, 16), int(b, 16)) for n, a, b in
                       re.findall(r'make\s*\(\s*"([^"]+)"\s*,\s*(?:0x)?([0-9a-fA-F]{8}|defaultAccent)\s*,\s*(?:0x)?([0-9a-fA-F]{8}|defaultBackground)\s*\)', cpp)
                       if a != "defaultAccent"]
        self.themes.insert(0, ("LYNX", self.builtin["accent"], self.builtin["bg1"]))

    def derive(self, accent, background):
        b = self.builtin
        accent |= 0xff000000
        background |= 0xff000000
        if accent == b["accent"] and background == b["bg1"]:
            return dict(b)
        p = dict(b)
        light = lum(background) > 0.4
        sign = -1 if light else 1
        for k in ("bg0", "bg1", "bg2", "bg3", "bg4", "bg5", "bg6", "border", "borderStrong", "knobTrack", "stepOff", "gridBar",
                  "gridBeat", "gridStep", "keyBlack", "rowWhite", "rowBlack", "noteMuted", "ledOff", "outline"):
            t = p[k]
            p[k] = rgb(ch(background, 16) + sign * (ch(t, 16) - ch(b["bg1"], 16)), ch(background, 8) + sign * (ch(t, 8) - ch(b["bg1"], 8)),
                       ch(background, 0) + sign * (ch(t, 0) - ch(b["bg1"], 0)))
        if light:
            p.update(textPrimary=0xff16181c, textSecondary=0xff4c515b, textDisabled=0xff8d929b, knobArc=0xff4c515b)
        if contrast(p["textPrimary"], p["bg2"]) < 4.5:
            p["textPrimary"] = readable_on(p["bg2"])
        if accent == b["accent"]:
            p["accentMuted"] = mix(background, accent, 0.34)
        else:
            p.update(accent=accent, accentHover=mix(accent, 0xffffffff, 0.14), accentPressed=mix(accent, 0xff000000, 0.18),
                     accentMuted=mix(background, accent, 0.34), onAccent=readable_on(accent),
                     selectionFill=(accent & 0x00ffffff) | 0x2e000000,
                     stepNote=mix(accent, 0xff000000 if light else 0xffffffff, 0.55), noteHard=mix(accent, 0xffffffff, 0.26),
                     noteSoft=mix(accent, 0xff808080, 0.42))
        p["stepOffAlt"] = mix(mix(p["stepOff"], p["textPrimary"], STEP_GROUP_LIFT), p["accent"], STEP_GROUP_TINT)
        p["textSecondary"] = with_contrast(p["textSecondary"], p["bg3"], 4.5)
        p["textDisabled"] = with_contrast(p["textDisabled"], p["bg3"], 3.0)
        p["outline"] = with_contrast(p["outline"], p["bg4"], 3.0)
        return p


# fixed (non-themed) tokens of ui/Theme.h that state colours use
FIXED = {"record": 0xffff3b3f, "ledOn": 0xff3ddc84, "meterLow": 0xff3ddc84, "meterMid": 0xfff5c542, "meterClip": 0xffff3b3f,
         "automation": 0xff4cc9c0, "info": 0xff6ea8fe, "warning": 0xfff5b942}


def theme_fixed(repo: Path) -> dict:
    out = dict(FIXED)
    p = repo / "src/ui/Theme.h"
    if p.exists():
        for k, v in re.findall(r"inline juce::Colour (\w+) \{ 0x([0-9a-fA-F]{8}) \}", p.read_text(encoding="utf-8")):
            if k in out:
                out[k] = int(v, 16)
    return out


PAIRS = [  # (foreground, background, floor, role)
    ("textPrimary", "bg0", 4.5, "text"), ("textPrimary", "bg1", 4.5, "text"), ("textPrimary", "bg2", 4.5, "text"),
    ("textPrimary", "bg3", 4.5, "text"), ("textPrimary", "bg4", 4.5, "text"), ("textPrimary", "bg5", 4.5, "text (hover)"),
    ("textSecondary", "bg1", 4.5, "text"), ("textSecondary", "bg2", 4.5, "text"), ("textSecondary", "bg3", 4.5, "text"),
    ("textDisabled", "bg3", 3.0, "disabled text"), ("textDisabled", "bg2", 3.0, "disabled text"),
    ("onAccent", "accent", 3.0, "icon on accent"), ("outline", "bg4", 3.0, "control outline"), ("outline", "bg3", 3.0, "control outline"),
    ("knobArc", "bg2", 3.0, "knob arc"), ("knobTrack", "bg2", 1.0, "knob track (decorative, reported)"),
    ("accent", "bg2", 3.0, "accent mark"), ("accent", "bg3", 3.0, "accent mark"), ("stepNote", "stepOff", 3.0, "step state"),
]
STATE_PAIRS = [("ledOn", "ledOff"), ("meterLow", "meterMid"), ("meterMid", "meterClip"), ("meterLow", "meterClip"),
               ("accent", "stepOff"), ("accent", "record"), ("accent", "bg2"), ("automation", "accent"), ("info", "accent"),
               ("warning", "accent"), ("noteHard", "noteSoft"), ("stepOffAlt", "stepOff")]


def contrast_report(repo: Path) -> dict:
    src = PaletteSource(repo)
    res = {"themes": [], "fail": 0, "pairs": 0}
    for name, acc, bg in src.themes:
        p = src.derive(acc, bg)
        rows = []
        for f, b, floor, role in PAIRS:
            r = contrast(p[f], p[b])
            ok = r >= floor
            rows.append({"fg": f, "bg": b, "ratio": round(r, 2), "floor": floor, "role": role, "pass": ok})
            res["pairs"] += 1
            res["fail"] += not ok
        res["themes"].append({"theme": name, "pairs": rows, "fails": [x for x in rows if not x["pass"]]})
    res["score"] = 10 if res["fail"] == 0 else 6 if res["fail"] <= 2 else 4
    return res


# ------------------------------------------------------------------------------------------ colour blindness
MACHADO = {
    "protanopia": [[0.152286, 1.052583, -0.204868], [0.114503, 0.786281, 0.099216], [-0.003882, -0.048116, 1.051998]],
    "deuteranopia": [[0.367322, 0.860646, -0.227968], [0.280085, 0.672501, 0.047413], [-0.011820, 0.042940, 0.968881]],
    "tritanopia": [[1.255528, -0.076749, -0.178779], [-0.078411, 0.930809, 0.147602], [0.004733, 0.691367, 0.303900]],
}


def srgb_to_lin(v):
    import numpy as np
    v = np.asarray(v, dtype=np.float64) / 255.0
    return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)


def lin_to_srgb(v):
    import numpy as np
    v = np.clip(v, 0.0, 1.0)
    return np.where(v <= 0.0031308, v * 12.92, 1.055 * v ** (1 / 2.4) - 0.055) * 255.0


def simulate(rgb_arr, sim):
    import numpy as np
    m = np.array(MACHADO[sim])
    lin = srgb_to_lin(rgb_arr)
    return lin_to_srgb(lin @ m.T)


def lab(rgb_arr):
    import numpy as np
    lin = srgb_to_lin(rgb_arr)
    M = np.array([[0.4124564, 0.3575761, 0.1804375], [0.2126729, 0.7151522, 0.0721750], [0.0193339, 0.1191920, 0.9503041]])
    xyz = lin @ M.T / np.array([0.95047, 1.0, 1.08883])
    f = np.where(xyz > 216 / 24389, np.cbrt(xyz), (24389 / 27 * xyz + 16) / 116)
    return np.stack([116 * f[..., 1] - 16, 500 * (f[..., 0] - f[..., 1]), 200 * (f[..., 1] - f[..., 2])], axis=-1)


def delta_e(a, b):
    import numpy as np
    return float(np.linalg.norm(lab(np.array(a, float)) - lab(np.array(b, float))))


def tok_rgb(c):
    return [ch(c, 16), ch(c, 8), ch(c, 0)]


def colourblind_tokens(repo: Path) -> dict:
    src = PaletteSource(repo)
    fixed = theme_fixed(repo)
    res = {"themes": [], "risks": 0}
    for name, acc, bg in src.themes:
        p = dict(src.derive(acc, bg), **fixed)
        rows = []
        for a, b in STATE_PAIRS:
            ca, cb = tok_rgb(p[a]), tok_rgb(p[b])
            normal = delta_e(ca, cb)
            row = {"a": a, "b": b, "normal": round(normal, 1)}
            for sim in MACHADO:
                d = delta_e(simulate(ca, sim), simulate(cb, sim))
                row[sim] = round(d, 1)
                if normal >= 12 and d < 12:
                    row.setdefault("risk", []).append(sim)
            res["risks"] += bool(row.get("risk"))
            rows.append(row)
        res["themes"].append({"theme": name, "pairs": rows})
    return res


def read_png(path: Path):
    """RGB(A) 8-bit PNG → numpy [h, w, 3] (Pillow when present, else a minimal non-interlaced reader)."""
    import numpy as np
    try:
        from PIL import Image
        return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64)
    except ImportError:
        pass
    data = path.read_bytes()
    pos, idat, w = 8, b"", 0
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        t = data[pos + 4:pos + 8]
        c = data[pos + 8:pos + 8 + n]
        if t == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", c[:10])
            if depth != 8 or ctype not in (2, 6) or c[12] != 0:
                raise ValueError("only 8-bit RGB / RGBA, non-interlaced")
            bpp = 3 if ctype == 2 else 4
        elif t == b"IDAT":
            idat += c
        pos += 12 + n
    raw = zlib.decompress(idat)
    stride = w * bpp
    out = np.zeros((h, stride), np.uint8)
    prev = np.zeros(stride, np.int32)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = np.frombuffer(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)], np.uint8).astype(np.int32)
        cur = np.zeros(stride, np.int32)
        for x in range(stride):
            a = cur[x - bpp] if x >= bpp else 0
            b = prev[x]
            cc = prev[x - bpp] if x >= bpp else 0
            if f == 0:
                v = line[x]
            elif f == 1:
                v = line[x] + a
            elif f == 2:
                v = line[x] + b
            elif f == 3:
                v = line[x] + (a + b) // 2
            else:
                pa, pb, pc = abs(b - cc), abs(a - cc), abs(a + b - 2 * cc)
                v = line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else cc)
            cur[x] = v & 255
        out[y] = cur
        prev = cur
    return out.reshape(h, w, bpp)[:, :, :3].astype(np.float64)


def write_png(path: Path, arr):
    import numpy as np
    a = np.clip(np.round(arr), 0, 255).astype(np.uint8)
    try:
        from PIL import Image
        Image.fromarray(a, "RGB").save(path)
        return
    except ImportError:
        pass
    h, w, _ = a.shape
    raw = b"".join(b"\x00" + a[y].tobytes() for y in range(h))
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)  # noqa: E731
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def colourblind_pngs(pngs: list[Path], out: Path) -> list[str]:
    out.mkdir(parents=True, exist_ok=True)
    made = []
    for p in pngs:
        img = read_png(p)
        for sim in MACHADO:
            q = out / f"{p.stem}-{sim}.png"
            write_png(q, simulate(img, sim))
            made.append(str(q))
    return made


# ------------------------------------------------------------------------------------------ counts
COUNTS = [
    ("setTitle (screen-reader name)", r"setTitle\s*\("), ("setDescription", r"setDescription\s*\("),
    ("setHelpText", r"setHelpText\s*\("), ("createAccessibilityHandler", r"createAccessibilityHandler"),
    ("setWantsKeyboardFocus(true)", r"setWantsKeyboardFocus\s*\(\s*true"),
    ("focus traverser", r"createKeyboardFocusTraverser|createFocusTraverser"), ("hasKeyboardFocus (focus paint)", r"hasKeyboardFocus"),
    ("setTooltip", r"setTooltip\s*\("), ("colour-blind option", r"[Cc]olou?r.?[Bb]lind|deuteran|protan"),
    ("high-contrast option", r"[Hh]igh.?[Cc]ontrast"),
]


def counts(repo: Path) -> dict:
    files = [p for p in (repo / "src").rglob("*") if p.suffix in (".cpp", ".h", ".inc") and p.is_file()]
    texts = {p: p.read_text(encoding="utf-8", errors="replace") for p in files}
    res = {"src_files": len(files), "metrics": {}}
    for name, rx in COUNTS:
        r = re.compile(rx)
        calls = sum(len(r.findall(t)) for t in texts.values())
        nfiles = sum(1 for t in texts.values() if r.search(t))
        res["metrics"][name] = {"calls": calls, "files": nfiles}
    km = repo / "src/core/KeyMap.cpp"
    res["keymap_actions"] = len(set(re.findall(r'\{ *"([a-zA-Z0-9]+\.[a-zA-Z0-9.]+)"', km.read_text(encoding="utf-8")))) if km.exists() else 0
    lit = re.compile(r"(?:theme::font|FontOptions|juce::Font|setFont) *\( *([0-9]+(?:\.[0-9]+)?)f?")
    sizes = [float(m) for t in texts.values() for m in lit.findall(t) if float(m) >= 5]
    res["literal_font_px"] = {"total": len(sizes), "lt9": sum(s < 9 for s in sizes), "9to11": sum(9 <= s < 11 for s in sizes),
                              "ge11": sum(s >= 11 for s in sizes)}
    return res


# ------------------------------------------------------------------------------------------ AT-SPI
def atspi_walk(app: Path, seconds: int, out: Path) -> int:
    missing = []
    try:
        import gi
        gi.require_version("Atspi", "2.0")
        from gi.repository import Atspi  # noqa: F401
    except Exception:
        missing.append("gi.repository.Atspi (gir1.2-atspi-2.0)")
    for tool in ("Xvfb", "dbus-launch"):
        if not shutil.which(tool):
            missing.append(tool)
    if not any(Path(d).exists() for d in ("/usr/libexec/at-spi2-registryd", "/usr/lib/at-spi2-core/at-spi2-registryd",
                                          "/usr/lib/x86_64-linux-gnu/at-spi2-core/at-spi2-registryd")):
        missing.append("at-spi2-registryd")
    if missing:
        print("audit-a11y --atspi: unavailable on this machine, missing: " + ", ".join(missing))
        print("  (install at-spi2-core + gir1.2-atspi-2.0 + dbus-x11, or run on a CI Linux runner; Windows: UIA spot-check under the GUI lock)")
        return 3
    from gi.repository import Atspi
    env = dict(os.environ, LYNX_TEST_MODE="1", GTK_MODULES="gail:atk-bridge", NO_AT_BRIDGE="0", QT_ACCESSIBILITY="1")
    disp = ":97"
    xv = subprocess.Popen(["Xvfb", disp, "-screen", "0", "1920x1080x24"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    env["DISPLAY"] = disp
    lx = None
    try:
        lx = subprocess.Popen(["dbus-launch", "--exit-with-session", str(app)], env=env, stdout=subprocess.DEVNULL,
                              stderr=subprocess.DEVNULL)
        time.sleep(seconds)
        desktop = Atspi.get_desktop(0)
        interactive = {"push button", "toggle button", "check box", "radio button", "slider", "spin button", "combo box",
                       "menu item", "check menu item", "page tab", "text", "entry", "list item", "scroll bar", "dial"}
        stats = {}
        for i in range(desktop.get_child_count()):
            a = desktop.get_child_at_index(i)
            if not a or "lynx" not in (a.get_name() or "").lower():
                continue
            for w in range(a.get_child_count()):
                win = a.get_child_at_index(w)
                s = {"controls": 0, "named": 0, "with_value": 0}
                stack = [win]
                while stack:
                    n = stack.pop()
                    try:
                        role = n.get_role_name()
                        if role in interactive:
                            s["controls"] += 1
                            s["named"] += bool(n.get_name())
                            try:
                                s["with_value"] += n.get_value_iface() is not None or n.get_text_iface() is not None
                            except Exception:
                                pass
                        stack.extend(n.get_child_at_index(k) for k in range(n.get_child_count()))
                    except Exception:
                        continue
                stats[win.get_name() or f"window{w}"] = s
        al.write_json(out, {"tool": TOOL, "windows": stats, "date": al.today(), "build": al.git_build(binary=app)})
        for k, s in stats.items():
            pct = 100.0 * s["named"] / s["controls"] if s["controls"] else 0.0
            print(f"{k:30} controls {s['controls']:4} named {pct:5.1f} %  with value {s['with_value']}")
        return 0
    finally:
        for p in (lx, xv):
            if p and p.poll() is None:
                p.terminate()


# ------------------------------------------------------------------------------------------ main
def run(a, repo: Path, root: Path) -> dict:
    build, date = al.git_build(repo), al.today()
    out = {}
    if a.contrast:
        r = contrast_report(repo)
        out["contrast"] = r
        for th in r["themes"]:
            worst = min(th["pairs"], key=lambda x: x["ratio"] / x["floor"])
            print(f"contrast {th['theme']:9} {len(th['pairs']) - len(th['fails']):2}/{len(th['pairs'])} pass; worst {worst['fg']} on "
                  f"{worst['bg']} {worst['ratio']}:1 (floor {worst['floor']})" + "".join(f"; FAIL {x['fg']}/{x['bg']} {x['ratio']}" for x in th["fails"]))
        if a.write:
            al.write_json(al.evidence_dir("K-a11yVision", root) / "contrast.json", dict(r, tool=TOOL, build=build, date=date))
        if a.card_lines:
            rec = al.evidence("token pairs below their WCAG floor", r["fail"], f"of {r['pairs']} (6 themes)", TOOL, "--contrast", build=build, date=date)
            print("K-a11yVision dim 2: " + al.evidence_line(rec) + f" (score {r['score']} before the colour-only count)")
    if a.colourblind is not None:
        if a.colourblind:
            made = colourblind_pngs([Path(p) for p in a.colourblind], Path(a.out or (root / "evidence/K/K-a11yVision/colourblind")))
            print(f"colour-blind simulations: {len(made)} PNGs -> {Path(made[0]).parent if made else '-'}")
            out["colourblind_pngs"] = made
        else:
            r = colourblind_tokens(repo)
            out["colourblind"] = r
            for th in r["themes"]:
                risks = [f"{x['a']}/{x['b']} ({','.join(x['risk'])})" for x in th["pairs"] if x.get("risk")]
                print(f"colour-blind {th['theme']:9} risks {len(risks)}: {'; '.join(risks) or '-'}")
            if a.write:
                al.write_json(al.evidence_dir("K-a11yVision", root) / "colourblind.json", dict(r, tool=TOOL, build=build, date=date))
            if a.card_lines:
                rec = al.evidence("state pairs that merge under a colour-blind simulation", r["risks"], "pairs (6 themes x 12)", TOOL,
                                  "--colourblind", build=build, date=date)
                print("K-a11yVision dim 1: " + al.evidence_line(rec))
    if a.counts:
        r = counts(repo)
        out["counts"] = r
        print(f"src files: {r['src_files']}")
        for k, v in r["metrics"].items():
            print(f"  {k:34} calls={v['calls']:<5} files={v['files']}")
        print(f"  key-map actions: {r['keymap_actions']}; literal font px: {r['literal_font_px']}")
        if a.write:
            al.write_json(al.evidence_dir("K-a11yScreenReader", root) / "counts.json", dict(r, tool=TOOL, build=build, date=date))
        if a.card_lines:
            m = r["metrics"]
            rec = al.evidence("components with an accessibility handler", m["createAccessibilityHandler"]["calls"], "calls", TOOL, "--counts", build=build, date=date)
            print("K-a11yScreenReader dim 1 (lead): " + al.evidence_line(rec) + f"; setTitle {m['setTitle (screen-reader name)']['calls']}, setDescription {m['setDescription']['calls']}")
    if a.atspi:
        app = Path(a.app) if a.app else al.find_binary("LYNX")
        if not app:
            print("--atspi needs --app")
            sys.exit(2)
        rc = atspi_walk(app, a.seconds, al.evidence_dir("K-a11yScreenReader", root) / "atspi.json")
        if rc:
            sys.exit(rc)
    return out


def selftest() -> None:
    with al.SelfTest("audit-a11y") as t:
        import numpy as np
        t.check(abs(contrast(0xffffffff, 0xff000000) - 21.0) < 1e-9, "white on black is 21:1")
        t.check(abs(contrast(0xff767b85, 0xff23262c) - 3.6) < 0.1, "LYNX disabled text 3.6:1 on bg3 (Theme.h note)")
        repo = Path(os.environ.get("AUDIT_A11Y_REPO", str(al.REPO)))
        if (repo / "src/core/ThemePalette.cpp").exists():
            src = PaletteSource(repo)
            t.check(len(src.fields) == len(src.builtin) and src.themes[0][0] == "LYNX" and len(src.themes) >= 2, f"palette parsed ({len(src.fields)} fields, {len(src.themes)} themes)")
            p = src.derive(0xff3d8bfd, 0xff12161d)
            t.check(contrast(p["textSecondary"], p["bg3"]) >= 4.5 and contrast(p["outline"], p["bg4"]) >= 3.0, "derived theme meets the floors")
            light = src.derive(0xff3d8bfd, 0xfff0f0f0)
            t.check(light["textPrimary"] == 0xff16181c, "light background gets dark text")
            r = contrast_report(repo)
            t.check(r["pairs"] == len(PAIRS) * len(src.themes), "every pair of every theme checked")
        # Machado: red and green merge for a deuteranope, not for normal vision
        red_, green_ = [220, 40, 40], [40, 160, 40]
        t.check(delta_e(red_, green_) > 40 and delta_e(simulate(red_, "deuteranopia"), simulate(green_, "deuteranopia")) < delta_e(red_, green_) / 2,
                "deuteranopia brings red and green together")
        img = np.zeros((4, 5, 3))
        img[:, :, 0] = 200
        img[1, 2] = [10, 200, 30]
        p = t.tmp / "x.png"
        write_png(p, img)
        back = read_png(p)
        t.check(back.shape == (4, 5, 3) and back[1, 2, 1] == 200, "PNG round trip")
        made = colourblind_pngs([p], t.tmp / "cb")
        t.check(len(made) == 3 and all(Path(m).exists() for m in made), "three simulations written")
        crepo = t.tmp / "repo"
        (crepo / "src/ui").mkdir(parents=True)
        (crepo / "src/core").mkdir(parents=True)
        (crepo / "src/ui/A.cpp").write_text('b.setTitle ("x"); b.setTooltip ("y"); setWantsKeyboardFocus (true); g.setFont (theme::font (8.0f));\n')
        (crepo / "src/core/KeyMap.cpp").write_text('{ "a.b", TR_NOOP ("x") }, { "a.c", TR_NOOP ("y") }\n')
        c = counts(crepo)
        t.check(c["metrics"]["setTitle (screen-reader name)"]["calls"] == 1 and c["keymap_actions"] == 2 and c["literal_font_px"]["lt9"] == 1, "counts")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--contrast", action="store_true")
    ap.add_argument("--colourblind", nargs="*", default=None, metavar="PNG")
    ap.add_argument("--counts", action="store_true")
    ap.add_argument("--atspi", action="store_true")
    ap.add_argument("--app")
    ap.add_argument("--seconds", type=int, default=20)
    ap.add_argument("--out", help="output folder for simulated PNGs")
    ap.add_argument("--repo", default=str(al.REPO))
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--no-write", dest="write", action="store_false")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    if not (a.contrast or a.colourblind is not None or a.counts or a.atspi):
        ap.error("choose --contrast, --colourblind, --counts or --atspi")
    run(a, Path(a.repo), Path(a.root))


if __name__ == "__main__":
    main()
