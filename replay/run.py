# run.py <out folder> <ui_monkey.py's arguments>: the replay; beside it, twice a second, the titles of the visible windows on the run's
# desktop and a picture of it (the last 16 stay)
import ctypes, os, runpy, sys, threading, time
out = os.path.abspath(sys.argv[1]); sys.argv = ["tools/ui_monkey.py"] + sys.argv[2:]
sys.path.insert(0, os.path.abspath("tools"))
import winsandbox
u = ctypes.WinDLL("user32"); CB = ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)
for f in ("IsWindowVisible", "EnumDesktopWindows", "SetThreadDesktop", "GetWindowTextW", "GetWindowRect", "GetClassNameW"):
    getattr(u, f).restype = ctypes.c_int
u.IsWindowVisible.argtypes = [ctypes.c_void_p]; u.EnumDesktopWindows.argtypes = [ctypes.c_void_p, CB, ctypes.c_void_p]
u.SetThreadDesktop.argtypes = [ctypes.c_void_p]; u.GetWindowTextW.argtypes = [ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_int]
u.GetClassNameW.argtypes = [ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_int]; u.GetWindowRect.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
start = winsandbox.start_sandboxed
keep = []
def watched(*a, **k):
    proc = start(*a, **k); desk = proc.desktop
    def watch():
        shots = []
        print("SetThreadDesktop", u.SetThreadDesktop(desk), flush=True)
        with open(out + "-windows.txt", "w", encoding="utf-8") as f:
            f.write("start %.2f\n" % time.time())
            while proc.desktop:
                seen = []
                def one(h, _):
                    if u.IsWindowVisible(h):
                        t = ctypes.create_unicode_buffer(200); c = ctypes.create_unicode_buffer(100); r = (ctypes.c_long * 4)()
                        u.GetWindowTextW(h, t, 200); u.GetClassNameW(h, c, 100); u.GetWindowRect(h, r)
                        seen.append("%s [%s] %s" % (t.value, c.value[:12], list(r)))
                    return 1
                u.EnumDesktopWindows(desk, CB(one), None)
                f.write("%.2f\t%s\n" % (time.time(), " | ".join(seen))); f.flush()
                try:
                    from PIL import ImageGrab
                    p = out + "-shot-%.2f.png" % time.time(); ImageGrab.grab().save(p); shots.append(p)
                    if len(shots) > 16: os.remove(shots.pop(0))
                except Exception as e:
                    f.write("no picture: %r\n" % (e,))
                time.sleep(0.5)
    def hooks():
        log = open(out + "-hooks.txt", "w", encoding="utf-8")
        def told(m, _):
            log.write("%.3f %s\n" % (time.time(), m.get("payload") or m)); log.flush()
        try:
            import frida
            addr = os.environ.get("QUIT_ADDR", "[]")
            src = open("replay/hooks.js", encoding="utf-8").read().replace("(APP)", "('LYNX.exe')").replace("of ADDR", "of " + addr)
            s = frida.attach(proc.pid); s.on("detached", lambda *a: told({"payload": "detached %r" % (a,)}, None))
            script = s.create_script(src); script.on("message", told); script.load(); keep.append((s, script))
        except Exception as e:
            told({"payload": "no hooks: %r" % (e,)}, None)
    threading.Thread(target=watch, daemon=True).start()
    threading.Thread(target=hooks, daemon=True).start()
    return proc
winsandbox.start_sandboxed = watched
runpy.run_path("tools/ui_monkey.py", run_name="__main__")
