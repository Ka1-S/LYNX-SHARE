"""find.py <text> <seconds> [click]   Exit 0: LYNX shows a control with that text"""
import sys, time
import remote_control as rc
end = time.time() + float(sys.argv[2]); a = None
while time.time() < end:
    try:
        a = rc.Client(rc.default_discovery()).call("ui.click" if len(sys.argv) > 3 else "ui.find", {"target": "text:" + sys.argv[1]})
        if a.get("found", True) and "error" not in a: print("  shown:", sys.argv[1]); sys.exit(0)
    except Exception as e: a = repr(e)
    time.sleep(1)
print("  NOT shown:", sys.argv[1], str(a)[:200]); sys.exit(1)
