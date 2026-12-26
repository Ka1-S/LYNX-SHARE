#!/usr/bin/env python3
"""Pictures of the real LYNX window with Helix's new page open (round 192c).

Starts LYNX --demo, a private profile and a window of a given size, puts Helix on the first channel,
opens its window in every layout and copies the screen: what a user sees, not what LYNX draws into a picture. The page is
driven through the Remote Control operations of --demo (docs/DEMO_MODE.md); no keyboard or mouse input is sent.

  helix_page_shots.py --app LYNX --out <new folder> [--sizes 1400x860,1000x700]

Needs Pillow, and a desktop (Windows) or an X display (Linux: Xvfb). Exit 0: every picture was made.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "examples"))
from remote_control import Client  # noqa: E402
from PIL import ImageGrab  # noqa: E402

LAYOUTS = ("pattern", "clipLaunch", "simple")
PAGE, SOURCE, MORE, GRID = -1000, -980, -960, -847  # HelixPage.inc's keys


def big_screen():
    """Windows runners start at 1024x768: the largest mode up to 1920x1080 (nothing changes where it is that large)."""
    if os.name != "nt":
        return
    import ctypes as c
    from ctypes import wintypes as w

    class Mode(c.Structure):
        _fields_ = [("name", w.WCHAR * 32), ("spec", w.WORD), ("driver", w.WORD), ("size", w.WORD), ("extra", w.WORD), ("fields", w.DWORD),
                    ("x", c.c_long), ("y", c.c_long), ("orient", w.DWORD), ("fixed", w.DWORD), ("color", c.c_short), ("duplex", c.c_short),
                    ("yres", c.c_short), ("tt", c.c_short), ("collate", c.c_short), ("form", w.WCHAR * 32), ("logpix", w.WORD),
                    ("bpp", w.DWORD), ("width", w.DWORD), ("height", w.DWORD), ("flags", w.DWORD), ("freq", w.DWORD), ("rest", w.DWORD * 8)]
    user = c.windll.user32
    modes, i, m = set(), 0, Mode()
    m.size = c.sizeof(Mode)
    while user.EnumDisplaySettingsW(None, i, c.byref(m)):
        modes.add((m.width, m.height))
        i += 1
    now = (user.GetSystemMetrics(0), user.GetSystemMetrics(1))
    fit = max((x for x in modes if x[0] <= 1920 and x[1] <= 1080), key=lambda x: x[0] * x[1], default=now)
    if fit[0] * fit[1] > now[0] * now[1]:
        m.width, m.height, m.fields = fit[0], fit[1], 0x180000
        print("screen", now, "->", fit, "answer", user.ChangeDisplaySettingsW(c.byref(m), 0))
        time.sleep(2)
    print("screen is", user.GetSystemMetrics(0), "x", user.GetSystemMetrics(1), "modes", sorted(modes))


def grab(path, box=None):
    image = ImageGrab.grab(bbox=box) if os.name == "nt" else ImageGrab.grab(bbox=box, xdisplay=os.environ["DISPLAY"])
    image.convert("RGB").save(path)
    lo, hi = image.convert("L").getextrema()
    print(f"{path.name} {image.width}x{image.height}")
    if hi - lo < 20:
        raise RuntimeError(f"{path.name} is empty (one colour)")


def view(client, op, args):
    """A view operation. LYNX can miss the call's time limit when it writes a settings file on a busy disk (it waits for
    the disk on its main thread): these are safe to go on from, so wait until it answers again."""
    try:
        return client.call(op, args)
    except RuntimeError as e:
        if "did not answer in time" not in str(e):
            raise
        print("slow:", op, args)
    for _ in range(12):
        try:
            client.call("ui.window", {})
            return None
        except (OSError, RuntimeError):
            time.sleep(1)
    raise RuntimeError(f"LYNX stopped answering at {op}")


def run(app, out, size, layout):
    """One start of LYNX per layout, so that Helix's window is opened in it: one left open by another layout stays behind
    the new layout's panels, and ui.editor doesn't raise a window that is open."""
    prof = out / f"profile-{size}-{layout}"
    settings = prof / "LYNX"
    settings.mkdir(parents=True)
    (settings / "language.txt").write_text("en")
    width, height = (int(n) for n in size.split("x"))
    (settings / "main-window.txt").write_text(f"0 0 {width} {height}")
    disc = settings / "control/connection.json"
    env = {**os.environ, "LYNX_PROFILE_DIR": str(prof), "LYNX_TEST_MODE": "1", "LYNX_CONTROL_DISCOVERY": str(disc)}
    with open(out / f"lynx-{size}-{layout}.out", "wb") as log:
        proc = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=str(out))
        try:
            client = None
            for _ in range(180):
                if proc.poll() is not None:
                    raise RuntimeError(f"LYNX ended at its start ({proc.returncode})")
                try:
                    client = Client(disc)
                    client.call("ui.window", {})
                    break
                except (OSError, ValueError, RuntimeError):
                    client = None
                    time.sleep(0.5)
            if client is None:
                raise RuntimeError("LYNX did not answer")
            try:
                client.call("ui.welcome", {"choice": "skip"})
            except RuntimeError:
                pass
            time.sleep(6)
            # the Simple layout's own welcome card, and the New track chooser that its "Start empty" opens
            view(client, "ui.layout", {"style": "simple"})
            time.sleep(2)
            for target in ("tour.welcome.empty", "text:\u00d7"):
                if client.call("ui.find", {"target": target})["found"]:
                    view(client, "ui.click", {"target": target})
                    time.sleep(2)
                else:
                    print("not there:", target.encode("ascii", "backslashreplace").decode())
            view(client, "ui.layout", {"style": layout})
            time.sleep(1)
            helix = next(i for i in client.call("instrument.catalog", {"query": "Helix"})["instruments"] if i["name"] == "Helix")
            state = client.call("status", {})
            guard = {"expectedProjectId": state["projectId"], "expectedEpoch": state["controlEpoch"], "expectedRevision": state["revision"]}
            channel = client.call("channel.create", {"instrumentId": helix["instrumentId"], **guard})["channelIndex"]
            time.sleep(1)
            view(client, "ui.editor", {"channel": channel})
            time.sleep(2)
            window = client.call("ui.window", {})
            if window["layout"] != layout:
                raise RuntimeError(f"the layout is {window['layout']}, not {layout}")
            print(size, layout, "window", window["screen"])
            grab(out / f"{size}-{layout}-screen.png")
            page = client.call("ui.find", {"target": f"helixpick.{PAGE}"})
            print(size, layout, "Helix's page:", page["control"].get("screen") if page["found"] else "not there")
            if not page["found"]:
                return
            # the page's own preset arrow, to Reese Bend (Init, Wide Supersaw, Reese Bend), whose macros have names
            # (a window of its own has them in its strip, a docked one in the page)
            arrow = next(a for a in ("helixpreset.next", "channelpreset.next") if client.call("ui.find", {"target": a})["found"])
            for _ in range(3):
                client.call("ui.click", {"target": arrow})
                time.sleep(1.2)
            grab(out / f"{size}-{layout}-preset-screen.png")
            views = [("effects", (PAGE + 1,)), ("modulation", (PAGE + 2,)), ("grid", (GRID,))]
            if layout == "pattern":
                views += [("list", (GRID - 1, PAGE)), ("off-source", (SOURCE + 2,)), ("more", (SOURCE, MORE, MORE + 6, MORE + 8)), ("sub", (SOURCE + 3,)), ("granular", (SOURCE + 6,))]
            for name, clicks in views:
                for key in clicks:
                    if client.call("ui.find", {"target": f"helixpick.{key}"})["found"]:  # (a section that is at work has no link)
                        client.call("ui.click", {"target": f"helixpick.{key}"})
                    time.sleep(0.4)
                time.sleep(0.8)
                grab(out / f"{size}-{layout}-{name}-screen.png")
        finally:
            proc.terminate()
            try:
                proc.wait(20)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(20)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--app", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--sizes", default="1400x860,1000x700")
    a = p.parse_args()
    out = Path(a.out).resolve()
    out.mkdir(parents=True)
    big_screen()
    failed = 0
    for size, layout in ((s, l) for s in a.sizes.split(",") for l in LAYOUTS):
        try:
            run(str(Path(a.app).resolve()), out, size, layout)
        except Exception as e:  # (the others still give their pictures)
            failed += 1
            print(f"{size} {layout}: {type(e).__name__}: {e}")
    return int(failed > 0)


if __name__ == "__main__":
    sys.exit(main())
