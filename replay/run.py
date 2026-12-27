# run.py <out folder> <ui_monkey.py's arguments>: the replay, with the number of visible top-level windows on the run's desktop, twice a second
import ctypes, os, runpy, sys, threading, time
out = os.path.abspath(sys.argv[1]); sys.argv = ["tools/ui_monkey.py"] + sys.argv[2:]
sys.path.insert(0, os.path.abspath("tools"))
import winsandbox
u = ctypes.WinDLL("user32"); CB = ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)
u.IsWindowVisible.argtypes = [ctypes.c_void_p]; u.EnumDesktopWindows.argtypes = [ctypes.c_void_p, CB, ctypes.c_void_p]
start = winsandbox.start_sandboxed
def counted(*a, **k):
    proc = start(*a, **k); desk = proc.desktop
    def watch():
        with open(os.path.join(os.path.dirname(out), os.path.basename(out) + "-windows.tsv"), "w") as f:
            while proc.desktop:
                n = [0]
                def one(h, _):
                    n[0] += bool(u.IsWindowVisible(h)); return 1
                u.EnumDesktopWindows(desk, CB(one), None)
                f.write("%.2f\t%d\n" % (time.time(), n[0])); f.flush(); time.sleep(0.5)
    threading.Thread(target=watch, daemon=True).start()
    return proc
winsandbox.start_sandboxed = counted
runpy.run_path("tools/ui_monkey.py", run_name="__main__")
