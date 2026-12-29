#!/usr/bin/env python3
"""welcomerow602.py <name> <app> <folder>: the first start's welcome card, its setup row (Language, Sound: the output and its
Test button, the plugin count), as a user sees it (PR #602, round 193d). Per language (en, de, pt-BR, ru, pl) and interface
scale (100, 150, 200 %): a fresh profile with only language.txt (what a restart after picking a language leaves), LYNX started
as a user starts it (no --demo), the screen taken and read by OCR (tesseract's word boxes):
  whole:   the row's words read whole: "Language", "Sound:", Test and "Plugins" in that language, no "..." in them
  inside:  the Test button and the plugin text lie inside the card (left of its right edge)
  gaps:    the row's items (runs of pixels apart from the card's colour, 8 px or more apart at 100 %) and the gaps between them
Writes <folder>/result.json and per case the screen, the card's setup row cut out, and the OCR."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time

from PIL import Image

name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
folder.mkdir(parents=True, exist_ok=True)
words = {  # (resources/i18n: "Language", "Sound:", "Test", the first word of "Plugins: {0} found")
    "en": ("Language", "Sound:", "Test", "Plugins:", "eng"),
    "de": ("Sprache", "Klang:", "Test", "Plugins:", "deu"),
    "pt-BR": ("Idioma", "Som:", "Testar", "Plugins:", "por"),
    "ru": ("Язык", "Звук:", "Тест", "Плагины:", "rus"),
    "pl": ("Język", "Dźwięk:", "Test", "Pluginy:", "pol"),
}
result = {"name": name, "cases": {}}


def run(*a, **k):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, **k)


def ocr_words(png, lang):
    tsv = run("tesseract", png, "stdout", "-l", lang + "+eng", "--psm", "11", "tsv").stdout.splitlines()
    out = []
    for line in tsv[1:]:
        f = line.split("\t")
        if len(f) == 12 and f[11].strip() and f[10] not in ("-1",) and float(f[10]) > 20:
            out.append({"text": f[11].strip(), "x": int(f[6]), "y": int(f[7]), "w": int(f[8]), "h": int(f[9])})
    return out


def norm(t):
    return t.strip().lower().replace("…", "...")


for lang, (wl, ws, wt, wp, tl) in words.items():
    for scale in (100, 150, 200):
        case = f"{lang}-{scale}"
        d = folder / case
        for sub in ("home/.config", "profile", "tmp"):
            (d / sub).mkdir(parents=True, exist_ok=True)
        (d / "profile" / "language.txt").write_text(lang)
        env = dict(os.environ, HOME=str(d / "home"), XDG_CONFIG_HOME=str(d / "home/.config"), LYNX_PROFILE_DIR=str(d / "profile"),
                   TMPDIR=str(d / "tmp"), LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_UI_SCALE=str(scale))
        p = subprocess.Popen([app], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / f"{case}.log", "wb"), stderr=subprocess.STDOUT, cwd=str(d))
        time.sleep(30)
        shot = folder / f"{case}-screen.png"
        run("import", "-window", "root", shot)
        trace = "".join(t.read_text(errors="replace") for t in (d / "profile").rglob("startup.log"))
        row = {"cardShown": "welcome card shown" in trace}
        found = ocr_words(shot, tl)
        sound = [w for w in found if norm(w["text"]) == norm(ws)]
        row["soundSeen"] = bool(sound)
        if sound:
            s = sound[0]
            # the setup row: the line of "Sound:", and the line above it (where the row wrapped, Language is there)
            top, bottom = s["y"] - int(s["h"] * 2.6), s["y"] + s["h"] * 2
            band = [w for w in found if top <= w["y"] <= bottom]
            texts = [norm(w["text"]) for w in band]
            row["rowWords"] = [w["text"] for w in band]
            row["languageWhole"] = norm(wl) in texts
            row["testWhole"] = norm(wt) in texts
            row["pluginsWhole"] = norm(wp) in texts
            row["ellipsis"] = [w["text"] for w in band if "..." in norm(w["text"])]
            img = Image.open(shot).convert("RGB")
            # the card: its right edge is where the card's colour ends on the line of "Sound:" (the dim area beside it is darker)
            y = s["y"] + s["h"] // 2
            card = img.getpixel((s["x"] - 4, y))
            right = s["x"]
            for x in range(s["x"], img.width):
                if sum(abs(a - b) for a, b in zip(img.getpixel((x, y)), card)) < 12:
                    right = x
            row["cardRight"] = right
            last = max((w["x"] + w["w"] for w in band if abs(w["y"] - s["y"]) < s["h"]), default=0)
            row["inside"] = last < right
            # the items of the line of "Sound:" (and of Language's line if it is another one): runs of non-card pixels
            lines = sorted({w["y"] // max(1, s["h"]) for w in band})
            items = []
            y0, y1 = s["y"] - s["h"], s["y"] + 2 * s["h"]
            cols = [any(sum(abs(a - b) for a, b in zip(img.getpixel((x, yy)), card)) > 40 for yy in range(max(0, y0), min(img.height, y1), 2))
                    for x in range(0, right)]
            start, gap, end = None, 0, None
            for x, hit in enumerate(cols + [False] * 9):
                if hit:
                    start = x if start is None else start
                    end, gap = x, 0
                elif start is not None:
                    gap += 1
                    if gap >= 8 * scale // 100: # (a space between two words of one part stays inside it)
                        items.append([start, end])
                        start, gap = None, 0
            row["items"] = items
            row["gaps"] = [items[i + 1][0] - items[i][1] - 1 for i in range(len(items) - 1)]
            img.crop((max(0, s["x"] - 700), max(0, top - 10), min(img.width, right + 20), min(img.height, bottom + 30))).save(folder / f"{case}-row.png")
        if p.poll() is None:
            p.terminate()
            try:
                p.wait(10)
            except Exception:
                p.kill()
        result["cases"][case] = row
        print(f"[{name}] {case}: {row}", flush=True)
(folder / "result.json").write_text(json.dumps(result, indent=1, ensure_ascii=False))
