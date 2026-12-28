"""ctrls192c_win.py <LYNX.exe> <out folder>: does Ctrl+S save the project on Windows, whatever way the main window came to the front? Real mouse and keys.
A row per way: the main window as it started; an instrument's window opened and used, then the main window by a click on its title bar, by a click in the
Playlist, by Alt+Tab, by SetForegroundWindow (what grow192c.py did); and with the instrument's window in front. Each: what is in front, whether the
file was written within 12 s; if not, the toolbar's Save button (has to write)."""
import json, os, shutil, subprocess, sys, time
from pathlib import Path

app, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
shutil.rmtree(out, ignore_errors=True); (out / "profile/LYNX").mkdir(parents=True)
for n, t in (("setup-done.txt", "done\n"), ("onboarding.txt", "choice=skip\npending=0\ntipsOff=1\n"), ("language.txt", "en\n")):
    (out / "profile/LYNX" / n).write_text(t)
project = out / "song.lynx"
json.dump({"format": "lynx-project", "version": 1, "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "pattern", "playlist": [],
           "channels": [{"name": "Drawn", "instrument": "kick", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 0, "uid": "0000010000000001"}],
           "patterns": [{"name": "", "notes": [], "uid": "0000010000000004"}]}, open(project, "w"))
import grow192c_win as win
u, c = win.u, win.c


def title(h):
    t = c.create_unicode_buffer(300); u.GetWindowTextW(h, t, 300); return t.value


def until(what, seconds):
    end = time.time() + seconds
    while time.time() < end:
        r = what()
        if r:
            return r
        time.sleep(0.2)
    return None


def click(x, y):
    win.told("mousemove", x, y); time.sleep(0.4); win.told("click", 1); time.sleep(1)


rows = []


def ctrl_s(way, counts=True):
    before, front = project.stat().st_mtime_ns, title(u.GetForegroundWindow())
    t = time.time(); win.told("key", "ctrl+s")
    done = until(lambda: project.stat().st_mtime_ns != before, 12); took = time.time() - t
    ok = bool(done); button = ""
    if not ok:
        m = main(); win.shot(out / f"{len(rows)}-not-saved.png"); click(m[1] + 1640, m[2] + 21)
        button = "; the Save button " + ("writes it" if until(lambda: project.stat().st_mtime_ns != before, 12) else "does not either")
    if counts:
        rows.append(ok)
    print(("ok   " if ok else "FAIL " if counts else "told ") + f"Ctrl+S, {way}: in front \"{front}\", " + (f"written after {took:.1f} s" if ok else "NOT written") + button, flush=True)
    time.sleep(1.5)


main = lambda: win.named("LYNX SHARE")
instrument = lambda: win.named("^Drawn")
env = dict(os.environ, LYNX_OFFLINE="1", LYNX_DOCKED_PLUGINS="0", LYNX_PROFILE_DIR=str(out / "profile"))
proc = subprocess.Popen([str(app), str(project)], env=env)
try:
    if not until(main, 90):
        print("FAIL LYNX did not open"); sys.exit(2)
    time.sleep(8); win.main_size(main()[0]); m = main()
    ctrl_s("as LYNX started")

    def use_instrument():
        if not instrument():  # (a click on the channel closes a window that is open)
            click(m[1] + 713, m[2] + 164)
        if not until(instrument, 20):
            print("FAIL the instrument's window did not open"); win.shot(out / "no-instrument.png"); sys.exit(2)
        time.sleep(1.5); w = instrument(); click(w[1] + 42, w[2] + 22)  # (its first tab: it has the keyboard now)
    use_instrument(); ctrl_s("the instrument's window in front")
    use_instrument(); click(m[1] + 600, m[2] - 14); ctrl_s("back by a click on the main window's title bar")
    use_instrument(); click(m[1] + 300, m[2] + 420); ctrl_s("back by a click in the Browser's empty part")
    use_instrument(); win.told("keydown", "alt"); time.sleep(0.2); win.told("key", "tab"); time.sleep(0.5); win.told("keyup", "alt"); time.sleep(1); ctrl_s("back by Alt+Tab")
    use_instrument(); win.told("windowactivate", main()[0]); time.sleep(0.5); ctrl_s("back by SetForegroundWindow")
    # the cause of the script's own miss, only told: the same without scan codes, as grow192c.py sent it before
    use_instrument(); win.told("windowactivate", main()[0]); time.sleep(0.5)
    real = win.driver.user.MapVirtualKeyW; win.driver.user.MapVirtualKeyW = lambda *_: 0
    ctrl_s("the same without scan codes", counts=False); win.driver.user.MapVirtualKeyW = real
    ctrl_s("... and with them again")
    win.shot(out / "end.png")
finally:
    proc.terminate()
print("Ctrl+S saves every time" if all(rows) else f"CTRL+S DOES NOT SAVE in {rows.count(False)} of {len(rows)}")
sys.exit(0 if all(rows) else 1)
