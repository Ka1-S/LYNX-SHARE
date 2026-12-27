# firstopen.py <LYNX.exe> <out folder>: every instrument on a channel of its own that never had a window, opened for the first time; its
# window (frame and content) beside the free screen, in LYNX's pixels
# (LYNX_DOCKED_PLUGINS=0: windows of their own, not in LYNX's workspace)
import argparse, ctypes, ctypes.wintypes as w, os, subprocess, sys, time
sys.path.insert(0, os.path.abspath("tools"))
import ui_monkey
scale = int(os.environ.get("LYNX_UI_SCALE", "100")) / 100
u = ctypes.WinDLL("user32"); u.SetProcessDPIAware()
CB = ctypes.WINFUNCTYPE(ctypes.c_int, w.HWND, w.LPARAM)
app, out = sys.argv[1], sys.argv[2]
m = ui_monkey.Monkey(argparse.Namespace(out=out, windows=True, app=app, start_seconds=90, os_input=False, actions=None, replay=None, seed=1, disable=None))
free = w.RECT(); u.SystemParametersInfoW(48, 0, ctypes.byref(free), 0)
room = ((free.right - free.left) / scale, (free.bottom - free.top) / scale)
p = subprocess.Popen([app, "--demo"], env=m.env(), cwd=out)
disc = m.profile / "control/connection.json"; end = time.time() + 90; client = None
while client is None and time.time() < end:
    try:
        client = ui_monkey.Client(disc); client.call("ui.window", {})
    except Exception:
        client = None; time.sleep(0.5)
assert client, "no connection"
def windows():
    found = {}
    def one(h, _):
        pid = w.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if pid.value == p.pid and u.IsWindowVisible(h):
            r, c, t = w.RECT(), w.RECT(), ctypes.create_unicode_buffer(200)
            u.GetWindowRect(h, ctypes.byref(r)); u.GetClientRect(h, ctypes.byref(c)); u.GetWindowTextW(h, t, 200)
            found[h] = ((r.left, r.top, r.right, r.bottom), (c.right, c.bottom), t.value)
        return 1
    u.EnumWindows(CB(one), 0); return found
client.call("ui.welcome", {"choice": "skip"}); time.sleep(2)
session = client.call("session.inspect", {})
print("# free screen %.0f x %.0f, from %d, %d; session %s" % (*room, free.left, free.top, sorted(session)))
print("instrument\tcontent\tframe left, top, right, bottom\toutside the free screen: right, bottom")
bad = 0
for e in client.call("instrument.catalog", {"limit": 512})["instruments"]:
    if e["type"] != "native" or not e["available"]:
        continue
    try:
        s = client.call("session.inspect", {})
        made = client.call("channel.create", {"instrumentId": e["instrumentId"], "expectedProjectId": s["project"]["id"], "expectedRevision": s["revision"], "expectedEpoch": s["controlEpoch"]})
        before = set(windows()); client.call("ui.editor", {"channel": made["channelIndex"]}); time.sleep(1.2)
        new = {h: r for h, r in windows().items() if h not in before}
        if not new:
            print("%s\tno window" % e["name"]); bad += 1
        for h, (r, c, t) in new.items():
            f = [round(v / scale) for v in r]
            print("%s\t%.0f x %.0f\t%s\t%d, %d\t%s" % (e["name"], c[0] / scale, c[1] / scale, f, max(0, round((r[2] - free.right) / scale)), max(0, round((r[3] - free.bottom) / scale)), t))
            if e["name"] in ("3x Osc", "Harmor", "BassDrum"):
                try:
                    from PIL import ImageGrab
                    ImageGrab.grab().save(os.path.join(out, "first-%s.png" % e["name"].replace(" ", "-")))
                except Exception as x:
                    print("# no picture:", x)
            u.PostMessageW(h, 0x10, 0, 0)
        time.sleep(0.3)
    except Exception as x:
        print("%s\tERROR %s" % (e["name"], x)); bad += 1
    sys.stdout.flush()
p.kill(); print("# end, without a window: %d" % bad)
