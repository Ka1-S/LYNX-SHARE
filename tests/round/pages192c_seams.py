"""Round 192c: photographs LYNX's window after many partial repaints and after a repaint of the whole window, and compares.
pages192c_seams.py <LYNX> <folder> <scale>...  Red: a difference outside what the two knobs
paint; more than 4 of 255 inside, 8 in the outermost columns of a painted place (JUCE's software renderer cuts shapes a little
early there); 500 steps that differ from one by more than 1, in the outermost columns only where the 500 steps are the ones further
from the whole repaint; a photograph that differs from the same one later. (One step alone can be the one that is off there: Braid at
175 %, in some photographs, 43 pixels of the column at the right edge of a painted place, by up to 3, the 500 steps clean. The limits
above hold for it too.)
Single pixels may be more, up to 32 and 12 of them on a page, always printed: JUCE rounds the ends of curves by where the
painted image begins (likely the reason for Toxic's two pixels at 150 %, in 5 of 20 photographs; not shown)."""
import os, subprocess, sys, time
from pathlib import Path
import numpy as np
from PIL import ImageGrab

PAGES = os.environ.get("SEAM_PAGES", "Drumaxx,Toxic Biohazard,GMS,Braid,Kepler,Sawer").split(",")


def grab(box):
    kw = {} if os.name == "nt" else {"xdisplay": os.environ["DISPLAY"]}
    return ImageGrab.grab(**kw).convert("RGB").crop(box)


def run(app, out, scale, again=0):
    folder = out / (f"scale-{scale}" + (f"-{again}" if again else ""))
    folder.mkdir(parents=True)
    env = {**os.environ, "LYNX_PROFILE_DIR": str(folder / "profile"), "LYNX_TEST_MODE": "1", "LYNX_UI_SCALE": scale, "LYNX_DOCKED_PLUGINS": "1"}
    proc = subprocess.Popen([app, "--round192cseams", str(folder), *PAGES], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    pictures, bad, n, end = {}, [], 0, time.time() + 420
    try:
        while time.time() < end and not (folder / "end.txt").exists():
            ask = folder / f"{n}.ask"
            if not ask.exists():
                if proc.poll() is not None:
                    break
                time.sleep(0.02)
                continue
            time.sleep(0.1)
            page, stage, place, first, second, painted, since = ask.read_text(encoding="utf-8").rstrip("\n").split("\t")
            x, y, w, h = (int(v) for v in place.split())
            image = grab((x, y, x + w, y + h))
            if stage in ("opened", "automation-whole"):  # (the whole screen, to be looked at)
                grab(None).save(folder / f"{page.replace(' ', '-')}-screen-{stage}.png")
            image.save(folder / f"{page.replace(' ', '-')}-{stage}.png")
            pictures.setdefault(page, {"knobs": f"{first} / {second}"})[stage.split("-")[0] if stage.startswith("automation") and stage != "automation-whole" else stage] = np.asarray(image).astype(int)
            pictures[page]["painted"] = [[int(v) for v in r.split()] for r in painted.split(";")]
            pictures[page].setdefault("times", {})[stage.split("-values")[0]] = round(int(since) / 1000, 1)
            if stage.startswith("automation") and stage != "automation-whole":
                pictures[page]["values"] = stage.split("-")[1]
            (folder / f"{n}.done").write_text("ok")
            n += 1
        code = proc.wait(30)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(20)
    for page in PAGES:
        p = pictures.get(page, {})
        if "automation-whole" not in p:
            bad.append(f"{scale} {page}: no pictures")
            continue
        moved = {}

        def diff(a, b):
            """the largest difference of each pixel; a docked window can move by a pixel meanwhile: said, not counted"""
            best = None
            for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
                d = np.abs(np.roll(p[a], (dy, dx), (0, 1)) - p[b]).max(axis=2)
                if (dx, dy) != (0, 0):
                    d[:2], d[-2:], d[:, :2], d[:, -2:] = 0, 0, 0, 0
                if best is None or (d > 12).sum() < (best > 12).sum():
                    best = d
                    if (dx, dy) != (0, 0):
                        moved[f"{a}/{b}"] = (dx, dy)
            return best
        steps, once, auto = diff("steps", "steps-whole"), diff("one-step", "steps-whole"), diff("automation", "automation-whole")
        still, opened = diff("steps-whole", "steps-whole-again"), diff("opened", "opened-whole")
        same, later = diff("steps", "one-step"), diff("one-step", "one-step-later")
        near, columns, more = np.zeros(once.shape, bool), np.zeros(once.shape, bool), -(-int(scale) // 100)
        for x, y, w, h in p["painted"]:  # (rounded outward to whole points of the window, then to whole pixels of the display)
            rows = slice(max(0, y - more), y + h + more)
            near[rows, max(0, x - more):x + w + more] = True
            for edge in (x, x + w - 1):
                columns[rows, max(0, edge - more):edge + more + 1] = True
        elsewhere = max(int(((d > 0) & ~near).sum()) for d in (steps, once, auto))
        single = np.where(columns, steps - once > 1, same > 1) & near
        for d in (steps, once, auto):
            single |= (d > np.where(columns, 8, 4)) & near
        dots = max(int(d.max()) for d in (steps, once, auto, same))
        places = ", ".join(f"{x} {y}" for y, x in list(zip(*np.nonzero(single)))[:12])
        print(f"{scale} % {page} {p['steps'].shape[1]}x{p['steps'].shape[0]} ({p['knobs']}): 500 steps {steps.max()} at {(steps > 0).sum()} pixels, {elsewhere} outside what the two knobs paint ({near.mean() * 100:.1f} % of the page); "
              f"one step {once.max()} at {(once > 0).sum()}; 500 against one {same.max()}; one step and the same a little later {later.max()}; automation ({p['values']} values shown) {auto.max()} at {(auto > 0).sum()}; whole twice {still.max()}; just opened {opened.max()}"
              + (f"; SINGLE PIXELS {single.sum()}, up to {dots}, at {places}" if single.any() else "")
              + (f"; THE WINDOW MOVED {moved}, seconds after opening {p['times']}" if moved else ""))
        if single.sum() > 12 or dots > 32 or opened.max() > 4 or still.max() > 0 or later.max() > 0 or elsewhere > 0:
            bad.append(f"{scale} {page}")
        if int(p["values"]) < 5 or p["steps"].max() - p["steps"].min() < 60:
            bad.append(f"{scale} {page}: nothing was seen")
    if code != 0:
        bad.append(f"{scale}: exit {code}")
    return bad


out = Path(sys.argv[2]).resolve()
bad = [b for scale in sys.argv[3:] for again in range(int(os.environ.get("SEAM_TIMES", "1"))) for b in run(str(Path(sys.argv[1]).resolve()), out, scale, again)]
print("FAIL " + "; ".join(bad) if bad else "ok   every page at every scale")
sys.exit(1 if bad else 0)
