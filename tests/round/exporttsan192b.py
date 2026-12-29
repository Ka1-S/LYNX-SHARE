#!/usr/bin/env python3
"""Round 192b: the start of a real-time export resets the effects on several threads. Effect windows are open and drawing, the song plays or has just stopped; a LYNX built with
ThreadSanitizer must report nothing about it (Linux, on $DISPLAY with a window manager and a running jackd, its dummy backend will do). Real keys and mouse.

  python3 exporttsan192b.py <repo> <LYNX built with -fsanitize=thread> <out folder> <big200.lynx> [--red] [--rounds N]

The song: 12 channels and 40 effects of big200 on ten inserts, a Timeprism among them, and a hardware insert. The windows of Facet EQ, Crest Compressor, Prism Multiband and Timeprism are open.
Each round is a LYNX of its own: Ctrl+R, "Render through the hardware in real time", Export..., Return; four seconds later the export's Cancel. Every second round the song plays before.
Right: the checker is in the program, every export started, and no report has AudioEngine::resetKeptUnits in it (every report is kept in the folder). "--red" (a build whose rack is not
held during the resets): there has to be one."""
import json, os, re, subprocess, sys, time
from collections import Counter
from pathlib import Path

repo, app, out, big = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), Path(sys.argv[4]).resolve()
red, rounds = "--red" in sys.argv, int(sys.argv[sys.argv.index("--rounds") + 1]) if "--rounds" in sys.argv else 4
sys.path.insert(0, str(repo / "tools"))
os.umask(0o077)
os.environ["LYNX_FILE_DIALOG"] = "builtin"
import ui_monkey  # noqa: E402

out.mkdir(parents=True, exist_ok=True)
SWITCH = "text:Render through the hardware in real time"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=120).stdout


def until(f, seconds, step=0.2):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


song = json.loads(big.read_text())
units = {}
for t in song["mixer"]:
    for e in t.get("effects") or []:
        units.setdefault(e["kind"], []).append(e)
kinds, row = sorted(units), []
while len(row) < 39:
    row += [json.loads(json.dumps(units[k][len(row) % len(units[k])])) for k in kinds]
row = [{"kind": "timeprism"}] + row[:39]
song["mixer"] = [{**t, "effects": row[4 * (i - 1):4 * i] if i else [], "sends": [], **({"toMaster": True} if i else {})} for i, t in enumerate(song["mixer"][:12])]
song["automations"], song["channels"] = [], [{**c, "mixer": 1 + i % 10} for i, c in enumerate(song["channels"][:12])]
for p in song["patterns"]:
    p["notes"] = [n for n in p["notes"] if n[2] < 12]
song["playlist"] = [c for c in song["playlist"] if isinstance(c, list) and c[0] == 0][:40]
project = out / "Forty effects.lynx"
project.write_text(json.dumps(song))
shown = [(i, s) for i, t in enumerate(song["mixer"]) for s, e in enumerate(t["effects"]) if e["kind"] in ("facetEq", "crestCompressor", "prismMultiband", "timeprism")]
print(f"{sum(len(t['effects']) for t in song['mixer'])} effects of {len(set(e['kind'] for t in song['mixer'] for e in t['effects']))} kinds; windows of {shown[:4]}", flush=True)

checker = subprocess.run([app, "--version"], capture_output=True, text=True, timeout=300, env={**os.environ, "TSAN_OPTIONS": "help=1"})
if "history_size" not in checker.stdout + checker.stderr:
    sys.exit(f"no ThreadSanitizer in {app}: nothing is proven")
os.environ["TSAN_OPTIONS"] = f"halt_on_error=0:exitcode=0:history_size=5:log_path={out}/tsan:suppressions={repo}/tests/sanitizers/tsan.supp"
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
m = ui_monkey.Monkey(ui_monkey.parse())
(m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
(m.profile / "LYNX/audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="JACK" audioOutputDeviceName="system"'
                                                 ' audioInputDeviceName="system" audioDeviceRate="48000.0" audioDeviceBufferSize="2048"/>\n')


def edit(op, args):
    x = m.call("session.inspect")
    return m.call(op, {**args, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})


def control(target):
    r = m.call("ui.find", {"target": target}, timeout_ok=True)
    return r["control"] if isinstance(r, dict) and r.get("found") else None


def press(target):
    c = until(lambda: control(target), 60)
    if not c:
        sh("import", "-window", "root", out / "problem.png")
        raise RuntimeError(f"no {target}; windows {list(windows().values())}")
    s, k = c["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    sh("xdotool", "mousemove", int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
    time.sleep(0.3)
    sh("xdotool", "click", 1)


results = []
for n in range(1, rounds + 1):
    r = {"round": n, "playing before": n % 2 == 0, "started": False}
    try:
        if m.alive():
            m.proc.kill()
            m.proc.wait(30)
        (m.profile / "control/connection.json").unlink(missing_ok=True)
        if not m.start(""):
            raise RuntimeError("LYNX did not start")
        m.call("ui.welcome", {"choice": "skip"}, timeout_ok=True)
        time.sleep(3)
        for t in ("text:Don't send", "text:Ignore"):
            press(t) if control(t) else None
        m.call("ui.open", {"file": str(project)}, timeout_ok=True)
        until(lambda: any("Forty effects" in t for t in windows().values()), 120)
        time.sleep(8)
        hw = (m.call("effect.catalog", {"query": "Hardware insert"}) or {}).get("effects", [])
        edit("effect.load", {"mixerIndex": 11, "effectId": hw[0]["effectId"]})
        for i, s in shown[:4]:
            m.call("ui.editor", {"insert": i, "slot": s}, timeout_ok=True)
        time.sleep(3)
        main = next(i for i, t in windows().items() if "LYNX SHARE" in t)
        m.call("ui.action", {"id": "transport.playStop"})  # (it sounds before, so that there is something to reset)
        time.sleep(4)
        if n % 2:
            m.call("ui.action", {"id": "transport.playStop"})
            time.sleep(0.5)
        sh("import", "-window", "root", out / f"{n}-before.png")
        sh("xdotool", "windowactivate", "--sync", main)
        sh("xdotool", "key", "ctrl+r")
        press(SWITCH)
        time.sleep(1)
        there = windows()
        press("text:Export...")
        box = until(lambda: next((i for i, x in windows().items() if i not in there and x and x != "menu"), None), 60)
        if not box:
            raise RuntimeError(f"no file dialog: {windows()}")
        time.sleep(2)
        sh("xdotool", "type", "--delay", "40", str(out / f"export-{n}.wav"))
        time.sleep(1)
        for _ in range(2):  # (the folder first, then the file)
            sh("xdotool", "key", "Return")
            time.sleep(2)
        r["started"] = bool(until(lambda: any(x.startswith("Exporting") for x in windows().values()), 30) and until(lambda: (m.call("status", {}, timeout_ok=True) or {}).get("playing"), 30))
        time.sleep(4)
        sh("import", "-window", "root", out / f"{n}-exporting.png")
        r["windows"] = sorted(t for t in windows().values() if t)[:12]
        sh("xdotool", "key", "Escape")
        until(lambda: not any(x.startswith("Exporting") for x in windows().values()), 60)
        m.call("app.quit", {"discard": True}, timeout_ok=True)
        until(lambda: m.proc.poll() is not None, 120)
        r["exit code"] = m.proc.poll()
    except Exception as e:
        r["problem"] = f"{type(e).__name__}: {e}"
    results.append(r)
    print(json.dumps(r), flush=True)
if m.alive():
    m.proc.kill()
text = "\n".join(p.read_text(errors="replace") for p in sorted(out.glob("tsan.*")))
reports = re.findall(r"WARNING: ThreadSanitizer: .*?SUMMARY: ThreadSanitizer: [^\n]*", text, re.S)
ours = [x for x in reports if "resetKeptUnits" in x]
(out / "reports.txt").write_text("\n\n".join(reports))
(out / "ours.txt").write_text("\n\n".join(ours))
for line, n in Counter(re.search(r"SUMMARY: ThreadSanitizer: ([^\n]*)", x)[1] for x in reports).most_common(25):
    print(n, line[:200])
came = all(r["started"] for r in results) and not any("problem" in r for r in results)
print(f"{len(reports)} reports, {len(ours)} with the resets in them; {sum(r['started'] for r in results)} of {len(results)} exports started")
print("\n\n".join(ours)[:3000])
if not came:
    sys.exit("not every export came about: nothing is proven")
sys.exit(0 if bool(ours) == red else 1)
