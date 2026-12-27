"""Settings > General > Language: Deutsch, then "Restart now" in the question. language.py <shots folder> [ask]   Exit 0 = clicked."""
import subprocess, sys, time
from pathlib import Path
import remote_control as rc
shots = Path(sys.argv[1]); shots.mkdir(parents=True, exist_ok=True)

def call(op, **args):
    try:
        return rc.Client(rc.default_discovery()).call(op, args)
    except Exception as e:
        return {"ok": False, "error": repr(e)}

def click(target, seconds=30):
    end = time.time() + seconds
    while time.time() < end:
        a = call("ui.click", target=target)
        if "error" not in a:
            print("click", target, "ok", flush=True); return
        time.sleep(1)
    print("click", target, "NOT", str(a)[:300], flush=True)
    if sys.platform == "darwin": subprocess.run(["/usr/sbin/screencapture", "-x", str(shots / "x.png")])
    sys.exit(4)

for k in range(120):
    if "error" not in call("status"): break
    time.sleep(1)
call("ui.welcome", choice="skip"); time.sleep(2)
print(str(call("ui.action", id="view.settings"))[:80]); time.sleep(3)
click("text:English"); click("menu:Deutsch")
click("text:Jetzt neu starten") if len(sys.argv) < 3 else print(str(call("ui.find", target="text:Jetzt neu starten"))[:200])
sys.exit(0)
