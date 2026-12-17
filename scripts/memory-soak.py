#!/usr/bin/env python3
"""memory-soak.py (round 190zo-C, ledger M-memory:6.0:a7498f "No long-session memory growth test"; from round 190zl's
longsess.py): a long open / play / close loop in the real Linux app, the process's memory sampled every minute, and a
gate on its growth.

One run: LYNX starts headless (--demo, LYNX_TEST_MODE, a private profile under --out; DISPLAY must name an X server,
e.g. Xvfb) and is driven over the Remote Control API (examples/remote_control.py). Each cycle opens the next project of
the list (ui.open), plays it in song mode for --play seconds, stops and closes it (File > New). Every --sample seconds
the script writes a row: private memory (smaps_rollup Private_Clean + Private_Dirty = what the process alone holds,
the "private working set"), RSS, anonymous RSS, threads, the cycle and the project. The helper processes LYNX started
(plugin sandboxes) are summed apart (children_mb).

Gate (after --warmup minutes, while caches and the undo history fill): the private memory may grow by at most
max(--max-growth-pct % of its value at the end of the warm-up, --max-growth-mb) between the end of the warm-up and the
end of the run, and its least-squares slope over that part must stay under --max-slope MB per hour. Exit 0 = pass,
1 = fail, 2 = the run could not be made (LYNX ended, no API). <out>/soak.tsv (the samples) and <out>/soak.json (the
verdict, the numbers, the load average) are written either way.

usage: scripts/memory-soak.py --bin build/LYNX --out DIR --project a.lynx [--project b.flp ...] [--minutes 60]
                              [--play 90] [--sample 60] [--warmup 10] [--max-growth-mb 48] [--max-growth-pct 10]
                              [--max-slope 24] [--env NAME=VALUE ...]
       scripts/memory-soak.py --selftest      (the gate's arithmetic on made-up series; no LYNX needed)
Audio: by default the profile names no device (the engine still opens projects; the transport runs only with a device).
For playback headless, start a JACK server with the dummy driver and pass --env JACK_DEFAULT_SERVER=<name> --jack.
"""
import argparse, json, os, signal, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "examples"))


def mem(pid):
    out = {"private_mb": 0.0, "rss_mb": 0.0, "anon_mb": 0.0, "threads": 0}
    try:
        for line in open(f"/proc/{pid}/status"):
            k, _, v = line.partition(":")
            if k == "VmRSS":
                out["rss_mb"] = int(v.split()[0]) / 1024.0
            elif k == "RssAnon":
                out["anon_mb"] = int(v.split()[0]) / 1024.0
            elif k == "Threads":
                out["threads"] = int(v)
        private = 0
        for line in open(f"/proc/{pid}/smaps_rollup"):
            k, _, v = line.partition(":")
            if k in ("Private_Clean", "Private_Dirty"):
                private += int(v.split()[0])
        out["private_mb"] = private / 1024.0
    except OSError:
        pass
    return out


def descendants(pid):
    kids, frontier = [], [pid]
    while frontier:
        nxt = []
        for p in frontier:
            try:
                for t in os.listdir(f"/proc/{p}/task"):
                    try:
                        nxt += [int(x) for x in open(f"/proc/{p}/task/{t}/children").read().split()]
                    except OSError:
                        pass
            except OSError:
                pass
        kids += nxt
        frontier = nxt
    return kids


def slope_per_hour(points):
    """least-squares slope of (seconds, MB) points, in MB per hour"""
    n = len(points)
    if n < 2:
        return 0.0
    mx = sum(t for t, _ in points) / n
    my = sum(v for _, v in points) / n
    den = sum((t - mx) ** 2 for t, _ in points)
    return 0.0 if den == 0 else 3600.0 * sum((t - mx) * (v - my) for t, v in points) / den


def verdict(samples, warmup_s, max_growth_mb, max_growth_pct, max_slope):
    """samples: [(seconds, private MB)]; the gate on the part after the warm-up"""
    after = [(t, v) for t, v in samples if t >= warmup_s]
    if len(after) < 3:
        return {"pass": False, "reason": "too few samples after the warm-up", "samples_after_warmup": len(after)}
    start, end = after[0][1], after[-1][1]
    growth = end - start
    allowed = max(max_growth_mb, start * max_growth_pct / 100.0)
    slope = slope_per_hour(after)
    ok = growth <= allowed and slope <= max_slope
    return {"pass": ok, "start_mb": round(start, 1), "end_mb": round(end, 1), "growth_mb": round(growth, 1), "allowed_growth_mb": round(allowed, 1),
            "slope_mb_per_h": round(slope, 1), "max_slope_mb_per_h": max_slope, "samples_after_warmup": len(after),
            "reason": "" if ok else ("growth" if growth > allowed else "slope")}


def selftest():
    ok = True

    def check(cond, what):
        nonlocal ok
        print(("PASS " if cond else "FAIL ") + what)
        ok = ok and cond
    flat = [(60 * i, 300.0 + (i % 3)) for i in range(60)]
    v = verdict(flat, 600, 48, 10, 24)
    check(v["pass"] and abs(v["slope_mb_per_h"]) < 3, "a flat series passes")
    leak = [(60 * i, 300.0 + 1.0 * i) for i in range(60)]  # 60 MB/h
    v = verdict(leak, 600, 48, 10, 24)
    check(not v["pass"] and v["reason"] == "growth" and abs(v["slope_mb_per_h"] - 60) < 0.5, "1 MB/min growth fails")
    slow = [(60 * i, 300.0 + 0.5 * i) for i in range(60)]  # 30 MB/h, 25 MB over 50 min: under the growth cap, over the slope
    v = verdict(slow, 600, 48, 10, 24)
    check(not v["pass"] and v["reason"] == "slope", "30 MB/h fails on the slope")
    warm = [(60 * i, 200.0 + (100.0 if i >= 5 else 20.0 * i)) for i in range(60)]
    check(verdict(warm, 600, 48, 10, 24)["pass"], "growth inside the warm-up is not counted")
    check(not verdict(warm[:10], 600, 48, 10, 24)["pass"], "too short a run fails")
    print("memory-soak selftest: " + ("OK" if ok else "FAILED"))
    return 0 if ok else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bin")
    p.add_argument("--out")
    p.add_argument("--project", action="append", default=[])
    p.add_argument("--minutes", type=float, default=60)
    p.add_argument("--play", type=float, default=90)
    p.add_argument("--sample", type=float, default=60)
    p.add_argument("--warmup", type=float, default=10)
    p.add_argument("--max-growth-mb", type=float, default=48)
    p.add_argument("--max-growth-pct", type=float, default=10)
    p.add_argument("--max-slope", type=float, default=24)
    p.add_argument("--env", action="append", default=[])
    p.add_argument("--jack", action="store_true", help="name JACK as the device (with --env JACK_DEFAULT_SERVER=...)")
    p.add_argument("--selftest", action="store_true")
    a = p.parse_args()
    if a.selftest:
        return selftest()
    if not a.bin or not a.out or not a.project:
        p.error("--bin, --out and at least one --project are needed")
    from remote_control import Client  # examples/remote_control.py

    out = Path(a.out).resolve()
    prof = out / "profile"
    for d in ("home", "cfg", "data", "cache", "control", "LYNX"):
        (prof / d).mkdir(parents=True, exist_ok=True)
    (prof / "control").chmod(0o700)  # (LYNX's Remote Control wants its discovery folder private: with a 022 umask it refused to start)
    if a.jack:
        (prof / "LYNX" / "audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="JACK" '
                                                        'audioOutputDeviceName="system" audioInputDeviceName="" '
                                                        'audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
    disc = prof / "control" / "connection.json"
    if disc.exists():
        disc.unlink()
    env = dict(os.environ)
    env.pop("WAYLAND_DISPLAY", None)
    env.update({"HOME": str(prof / "home"), "XDG_CONFIG_HOME": str(prof / "cfg"), "XDG_DATA_HOME": str(prof / "data"),
                "XDG_CACHE_HOME": str(prof / "cache"), "LYNX_PROFILE_DIR": str(prof), "LYNX_TEST_MODE": "1", "LYNX_OFFLINE": "1",
                "LYNX_CONTROL_ENABLED": "1", "LYNX_CONTROL_DISCOVERY": str(disc)})
    for kv in a.env:
        k, _, v = kv.partition("=")
        env[k] = v
    log = open(out / "lynx.out", "ab")
    proc = subprocess.Popen([a.bin, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT, cwd=str(prof))
    tsv = open(out / "soak.tsv", "w")
    tsv.write("t_s\tcycle\tevent\tproject\tprivate_mb\trss_mb\tanon_mb\tthreads\tchildren_mb\tload\n")
    result = {"bin": a.bin, "projects": a.project, "minutes": a.minutes, "play_s": a.play}
    samples = []
    code = 2
    try:
        client = None
        deadline = time.time() + 120
        while time.time() < deadline and proc.poll() is None:
            if disc.exists():
                try:
                    client = Client(disc)
                    client.call("status")
                    break
                except Exception:
                    client = None
            time.sleep(0.5)
        if client is None:
            result["error"] = "no Remote Control API (LYNX ended or did not start)"
            return 2

        def call(op, args=None):
            return client.call(op, args or {})

        def guarded(op, args):
            for attempt in range(6):
                s = call("status")
                x = dict(args)
                x.update({"expectedProjectId": s["projectId"], "expectedEpoch": s["controlEpoch"], "expectedRevision": s["revision"]})
                try:
                    return client.call(op, x)
                except RuntimeError as e:
                    if attempt < 5 and ("Project changed" in str(e) or "changed while preparing" in str(e)):
                        time.sleep(0.5 + attempt * 0.5)
                        continue
                    raise

        t0 = time.time()
        next_sample = 0.0
        cycle = 0

        def sample(event, project):
            m = mem(proc.pid)
            kids = sum(mem(k)["private_mb"] for k in descendants(proc.pid))
            t = time.time() - t0
            load = open("/proc/loadavg").read().split()[0]
            tsv.write(f"{t:.0f}\t{cycle}\t{event}\t{Path(project).name if project else ''}\t{m['private_mb']:.1f}\t{m['rss_mb']:.1f}\t"
                      f"{m['anon_mb']:.1f}\t{m['threads']}\t{kids:.1f}\t{load}\n")
            tsv.flush()
            samples.append((t, m["private_mb"]))

        while time.time() - t0 < a.minutes * 60:
            project = a.project[cycle % len(a.project)]
            call("ui.open", {"file": str(Path(project).resolve())})
            st = call("status")
            if not st.get("songMode"):
                call("ui.action", {"id": "transport.toggleMode"})
            guarded("transport.play", {})
            event = "open+play"
            until = time.time() + a.play
            while time.time() < until and time.time() - t0 < a.minutes * 60:
                if proc.poll() is not None:
                    result["error"] = f"LYNX ended (rc {proc.returncode}) in cycle {cycle}"
                    return 2
                if time.time() - t0 >= next_sample:
                    sample(event, project)
                    event = "-"
                    next_sample += a.sample
                time.sleep(1)
            guarded("transport.stop", {})
            call("ui.action", {"id": "file.new"})
            cycle += 1
        sample("end", "")
        result.update(verdict(samples, a.warmup * 60, a.max_growth_mb, a.max_growth_pct, a.max_slope))
        result["cycles"] = cycle
        code = 0 if result["pass"] else 1
        return code
    except Exception as e:  # (the verdict file says why)
        result["error"] = f"{type(e).__name__}: {e}"
        return 2
    finally:
        tsv.close()
        result["load_end"] = open("/proc/loadavg").read().split()[0]
        (out / "soak.json").write_text(json.dumps(result, indent=2) + "\n")
        if proc.poll() is None:
            try:
                Client(disc).call("app.quit", {"discard": True})
                proc.wait(timeout=30)
            except Exception:
                pass
        if proc.poll() is None:
            proc.send_signal(signal.SIGTERM)
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        log.close()
        print(json.dumps(result))


if __name__ == "__main__":
    sys.exit(main())
