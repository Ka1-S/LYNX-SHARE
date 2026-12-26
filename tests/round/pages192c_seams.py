"""Round 192c: photographs LYNX's window after many partial repaints and after a repaint of the whole window, and compares.
pages192c_seams.py <LYNX> <folder> <scale>...  Red: more than 3 of 255 between the two, or 500 steps that differ from one."""
import os, subprocess, sys, time
from pathlib import Path
import numpy as np
from PIL import ImageGrab

PAGES = ["Drumaxx", "Toxic Biohazard", "GMS", "Braid", "Kepler", "Sawer"]


def grab(box):
    kw = {} if os.name == "nt" else {"xdisplay": os.environ["DISPLAY"]}
    return ImageGrab.grab(**kw).convert("RGB").crop(box)


def run(app, out, scale):
    folder = out / f"scale-{scale}"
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
            page, stage, place, first, second = ask.read_text(encoding="utf-8").rstrip("\n").split("\t")
            x, y, w, h = (int(v) for v in place.split())
            image = grab((x, y, x + w, y + h))
            image.save(folder / f"{page.replace(' ', '-')}-{stage}.png")
            pictures.setdefault(page, {"knobs": f"{first} / {second}"})[stage.split("-")[0] if stage.startswith("automation") and stage != "automation-whole" else stage] = np.asarray(image).astype(int)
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
        diff = lambda a, b: np.abs(p[a] - p[b]).max(axis=2)
        steps, once, auto = diff("steps", "steps-whole"), diff("one-step", "steps-whole"), diff("automation", "automation-whole")
        still, same = diff("steps-whole", "steps-whole-again"), diff("steps", "one-step")
        opened = diff("opened", "opened-whole")
        print(f"{scale} % {page} {p['steps'].shape[1]}x{p['steps'].shape[0]} ({p['knobs']}): 500 steps {steps.max()} at {(steps > 0).sum()} pixels, one step {once.max()} at "
              f"{(once > 0).sum()}, 500 against one {same.max()}; automation ({p['values']} values shown) {auto.max()} at {(auto > 0).sum()}; whole twice {still.max()}; just opened {opened.max()} at {(opened > 0).sum()}; contrast {p['steps'].max() - p['steps'].min()}")
        if steps.max() > 3 or auto.max() > 3 or once.max() > 3 or same.max() > 0 or still.max() > 0 or opened.max() > 3:
            bad.append(f"{scale} {page}")
        if int(p["values"]) < 5 or p["steps"].max() - p["steps"].min() < 60:
            bad.append(f"{scale} {page}: nothing was seen")
    if code != 0:
        bad.append(f"{scale}: exit {code}")
    return bad


out = Path(sys.argv[2]).resolve()
bad = [b for scale in sys.argv[3:] for b in run(str(Path(sys.argv[1]).resolve()), out, scale)]
print("FAIL " + "; ".join(bad) if bad else "ok   every page at every scale")
sys.exit(1 if bad else 0)
