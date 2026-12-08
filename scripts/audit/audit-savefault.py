#!/usr/bin/env python3
"""audit-savefault.py (round 190wy, audit 0.1.35 W6, lane J): fault injection on LYNX's save path.

A save is cut at a random byte of the file being written, or at a phase (the temporary file's creation, before / after its
fsync, before / after the rename over the project, during the read-back), by an LD_PRELOAD shim
(audit-savefault-shim.c: SIGKILL from inside the process = a power cut for the process, no rebuild needed), or by a
SIGKILL at a random wall-clock time. After each trial the project file on disk must be the previous version or the new
one, byte for byte, never anything else (engine/SafeWrite.h's promise). Disk-full (ENOSPC after n bytes, and a real
full tmpfs in a user + mount namespace), fsync EIO, read-only folder and read-only file are run the same way: the file
must stay the previous version and the save must report failure.

Drivers (all save through ProjectFile::save -> safewrite::writeText, the function File > Save's worker calls):
  showcase  `LYNX --showcase <file> <0|1>` (any release): two variants A / B alternate, so old != new
  perfgen   `LYNX --perfgen <folder> <report>` (any release): 5 projects (20 KB - 8.7 MB) x 5 saves, all deterministic
  route     `LYNX --w6j-savefault <source> <file> --loops N --backups <dir> --keep K` (W6 build): File > Save's whole
            sequence (copy of the replaced file into the backups, save, rotation); A / B alternate

usage:
  audit-savefault.py run --app LYNX --driver showcase|perfgen|route --trials N --work DIR --out results.jsonl [--seed S]
         [--source P] [--keep K] [--loops N]
  audit-savefault.py faults --app LYNX --work DIR --out results.jsonl [--driver showcase|route] [--source P]
         (ENOSPC at random bytes x5, fsync EIO, read-only folder, read-only file, real full tmpfs; needs unshare -Urm)
  audit-savefault.py summary results.jsonl [...]
  audit-savefault.py --selftest
Every LYNX run goes through LX (default /mnt/e/lynx-work/190wy/J/s/lx.sh: own profile, Xvfb, prlimit 4 GB, timeout).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import random
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
SHIM_SRC = os.path.join(HERE, "audit-savefault-shim.c")
LX = os.environ.get("LX", "/mnt/e/lynx-work/190wy/J/s/lx.sh")
PHASES = ["open-1", "fsync-before", "fsync-after", "rename-before", "rename-after", "read-1"]


def sha(path, ignore_id=False):
    """first 16 hex of the file's SHA-256; ignore_id: of the JSON without its top-level "projectId" (a fresh random id
    per process for a project made from demo:<n> / an import, so two processes never write the same bytes)"""
    try:
        with open(path, "rb") as f:
            data = f.read()
    except FileNotFoundError:
        return None
    if ignore_id:
        try:
            j = json.loads(data.decode("utf-8"))
            if isinstance(j, dict):
                j.pop("projectId", None)
            data = json.dumps(j, sort_keys=True).encode("utf-8")
        except Exception:
            return "unparsable-" + hashlib.sha256(data).hexdigest()[:8]
    return hashlib.sha256(data).hexdigest()[:16]


def build_shim(work):
    so = os.path.join(work, "savefault-shim.so")
    if not os.path.exists(so) or os.path.getmtime(so) < os.path.getmtime(SHIM_SRC):
        subprocess.run(["cc", "-shared", "-fPIC", "-O1", "-o", so, SHIM_SRC, "-ldl"], check=True)
    return so


def lynx(app, args, env_extra=None, timeout=120, prof="savefault"):
    env = dict(os.environ)
    env["APP"] = app
    env["PROF"] = prof
    env["TMO"] = str(timeout)
    if env_extra:
        env.update(env_extra)
    t0 = time.time()
    p = subprocess.run([LX] + args, env=env, capture_output=True, text=True, errors="replace")
    return p.returncode, p.stdout, p.stderr, time.time() - t0


def leftovers(folder):
    return sorted(f for f in os.listdir(folder) if "_temp" in f)


class Driver:
    """knows how to run one save into `target` (variant v), and the reference bytes of each variant"""

    def __init__(self, kind, app, work, source=None, keep=5, loops=1):
        self.kind, self.app, self.work, self.source, self.keep, self.loops = kind, app, work, source, keep, loops
        self.dir = os.path.join(work, kind)
        os.makedirs(self.dir, exist_ok=True)
        self.backups = os.path.join(self.dir, "backups")
        self.refs = {}

    def target(self):
        return os.path.join(self.dir, "project.lynx")

    def args(self, variant):
        if self.kind == "showcase":
            return ["--showcase", self.target(), str(variant)]
        if self.kind == "perfgen":
            return ["--perfgen", self.dir, os.path.join(self.work, "perfgen-report.txt")]
        # route: --variant = the variant of the first loop (they alternate); with --loops 1 one save of that variant
        return ["--w6j-savefault", self.source, self.target(), "--loops", str(self.loops), "--variant", str(variant),
                "--backups", self.backups, "--keep", str(self.keep), "--norefs"]

    def prepare(self):
        """clean references: showcase / route: A and B; perfgen: each project's file after a clean run"""
        if self.kind == "showcase":
            for v in (0, 1):
                rc, *_ = lynx(self.app, ["--showcase", os.path.join(self.dir, f"ref{v}.lynx"), str(v)])
                self.refs[v] = sha(os.path.join(self.dir, f"ref{v}.lynx"))
            lynx(self.app, self.args(0))
        elif self.kind == "perfgen":
            lynx(self.app, self.args(0), timeout=300)
            for f in sorted(os.listdir(self.dir)):
                if f.endswith(".lynx"):
                    self.refs[f] = sha(os.path.join(self.dir, f))
        else:
            rc, out, err, _ = lynx(self.app, ["--w6j-savefault", self.source, self.target(), "--loops", "1"])
            self.refs[0] = sha(self.target() + ".refA", True)
            self.refs[1] = sha(self.target() + ".refB", True)
        return self.refs

    def total_bytes(self):
        if self.kind == "perfgen":
            return 5 * sum(os.path.getsize(os.path.join(self.dir, f)) for f in self.refs)
        # route: loop 0 = backup copy + save, loop 1 = backup copy + save (4 writes of about the file's size)
        return max(os.path.getsize(self.target()), 1) * (4 if self.kind == "route" else 1) + 4096

    def check(self, before_variant, new_variant):
        """state of the project files after a trial: intact-old / intact-new / BROKEN / MISSING"""
        if self.kind == "perfgen":
            bad = [f for f, h in self.refs.items() if sha(os.path.join(self.dir, f)) != h]
            return ("BROKEN:" + ",".join(bad)) if bad else "intact", {}
        h = sha(self.target(), self.kind == "route")
        state = "intact-old" if h == self.refs[before_variant] else "intact-new" if h == self.refs[new_variant] else (
            "MISSING" if h is None else "BROKEN")
        extra = {}
        if self.kind == "route" and os.path.isdir(self.backups):
            bk = [f for f in os.listdir(self.backups) if f.endswith(".lynx") and not f.startswith(".")]
            extra["backups"] = len(bk)
            extra["backups_bad"] = [f for f in bk if sha(os.path.join(self.backups, f), True) not in (self.refs[0], self.refs[1])]
            extra["backup_leftovers"] = len(leftovers(self.backups))
        return state, extra


def current_variant(d):
    h = sha(d.target(), d.kind == "route")
    return 0 if h == d.refs.get(0) else 1 if h == d.refs.get(1) else None


def cmd_run(a):
    os.makedirs(a.work, exist_ok=True)
    shim = build_shim(a.work)
    rnd = random.Random(a.seed)
    d = Driver(a.driver, a.app, a.work, a.source, a.keep, a.loops)
    refs = d.prepare()
    print(f"refs {refs}", flush=True)
    with open(a.out, "a") as out:
        for t in range(a.trials):
            before = current_variant(d) if a.driver != "perfgen" else 0
            if before is None:
                before = 0
            new = 1 - before
            mode = rnd.random()
            env = {"LD_PRELOAD": shim, "SHIM_MATCH": d.dir + "/"}
            if a.driver == "route":
                env["SHIM_MATCH"] = d.dir + "/"
            if mode < 0.65:
                kind, at = "kill-at-byte", rnd.randrange(0, d.total_bytes())
                env["SHIM_KILL_AT"] = str(at)
            elif mode < 0.9:
                kind, at = "kill-phase", rnd.choice(PHASES)
                env["SHIM_KILL_PHASE"] = at
            else:
                kind, at = "sigkill-wall", None
            if kind == "sigkill-wall":
                env_full = dict(os.environ, APP=a.app, PROF="savefault", TMO="120")
                p = subprocess.Popen([LX] + d.args(new), env=env_full, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                delay = rnd.uniform(0.05, 6.0 if a.driver == "perfgen" else 0.6)
                at = round(delay, 3)
                time.sleep(delay)
                # the LYNX process is the deepest child of lx.sh (timeout -> prlimit -> nice -> LYNX: exec chain = one pid)
                try:
                    os.kill(p.pid, 9)
                except ProcessLookupError:
                    pass
                for c in children(p.pid):
                    try:
                        os.kill(c, 9)
                    except ProcessLookupError:
                        pass
                p.wait()
                rc = p.returncode
                wall = delay
            else:
                rc, so, se, wall = lynx(a.app, d.args(new), env, timeout=180)
            state, extra = d.check(before, new)
            rec = dict(trial=t, driver=a.driver, fault=kind, at=at, rc=rc, wall_s=round(wall, 2), state=state,
                       before=before, new=new, leftovers=len(leftovers(d.dir)), **extra)
            out.write(json.dumps(rec) + "\n")
            out.flush()
            print(json.dumps(rec), flush=True)
            if state.startswith("BROKEN") or state == "MISSING":
                # keep the evidence, restore a good file for the next trial
                shutil.copy(d.target() if a.driver != "perfgen" else os.path.join(d.dir, state.split(":")[1].split(",")[0]),
                            os.path.join(a.work, f"broken-{a.driver}-{t}.bin"))
                d.prepare()


def children(pid):
    out = []
    try:
        for c in open(f"/proc/{pid}/task/{pid}/children").read().split():
            out.append(int(c))
            out += children(int(c))
    except Exception:
        pass
    return out


def cmd_faults(a):
    os.makedirs(a.work, exist_ok=True)
    shim = build_shim(a.work)
    d = Driver(a.driver, a.app, a.work, a.source)
    d.prepare()
    res = []

    def trial(name, env=None, pre=None, post=None, ns=None):
        before = current_variant(d)
        new = 1 - (before or 0)
        if pre:
            pre()
        if ns:
            rc, so, se = ns(d.args(new))
        else:
            rc, so, se, _ = lynx(a.app, d.args(new), env)
        if post:
            post()
        state, extra = d.check(before or 0, new)
        msg = [l for l in (so or "").splitlines() if "FAIL" in l][:2]
        r = dict(fault=name, rc=rc, state=state, message=msg, leftovers=len(leftovers(d.dir)), **extra)
        res.append(r)
        print(json.dumps(r), flush=True)

    rnd = random.Random(a.seed)
    size = os.path.getsize(d.target())
    for _ in range(5):
        n = rnd.randrange(0, size)
        trial(f"enospc-after-{n}", {"LD_PRELOAD": shim, "SHIM_MATCH": d.dir + "/", "SHIM_ENOSPC_AT": str(n)})
    trial("fsync-eio", {"LD_PRELOAD": shim, "SHIM_MATCH": d.dir + "/", "SHIM_FSYNC_EIO": "1"})
    trial("readonly-folder", pre=lambda: os.chmod(d.dir, 0o555), post=lambda: os.chmod(d.dir, 0o755))
    trial("readonly-file", pre=lambda: os.chmod(d.target(), 0o444), post=lambda: os.chmod(d.target(), 0o644))

    def tmpfs_full(args):
        # a 64 KB tmpfs mounted over the project folder's copy, filled so that the new file cannot fit next to the old one
        tdir = d.dir + "-tmpfs"
        os.makedirs(tdir, exist_ok=True)
        old = d.target()
        script = (f"mount -t tmpfs -o size=96k tmpfs {tdir} && cp {old} {tdir}/project.lynx && "
                  f"(dd if=/dev/zero of={tdir}/filler bs=4k count=64 2>/dev/null; true) && "
                  f"{LX} {' '.join(x.replace(d.target(), tdir + '/project.lynx') for x in args)}; rc=$?; "
                  f"sha256sum {tdir}/project.lynx | cut -c1-16; ls -a {tdir} | grep -c _temp; echo rc=$rc")
        env = dict(os.environ, APP=a.app, PROF="savefault-ns", TMO="60")
        p = subprocess.run(["unshare", "-Urm", "sh", "-c", script], env=env, capture_output=True, text=True)
        lines = p.stdout.strip().splitlines()
        h = lines[-3] if len(lines) >= 3 else None
        rc = int(lines[-1].split("=")[1]) if lines and lines[-1].startswith("rc=") else p.returncode
        state = "intact-old" if h == sha(old) else "BROKEN" if h else "unknown"
        r = dict(fault="tmpfs-full (real ENOSPC, unshare -Urm)", rc=rc, state=state, temp_left=lines[-2] if len(lines) >= 2 else None,
                 message=[l for l in lines if "FAIL" in l][:2])
        res.append(r)
        print(json.dumps(r), flush=True)
        return None

    tmpfs_full(d.args(1 - (current_variant(d) or 0)))
    with open(a.out, "a") as out:
        for r in res:
            out.write(json.dumps(r) + "\n")


def cmd_summary(a):
    rows = []
    for p in a.files:
        rows += [json.loads(l) for l in open(p) if l.strip()]
    by = {}
    for r in rows:
        k = (r.get("driver", "faults"), r.get("fault", "").split("-after-")[0] if "enospc" in r.get("fault", "") else r.get("fault"))
        by.setdefault(k, []).append(r)
    total = len(rows)
    broken = [r for r in rows if str(r.get("state", "")).startswith("BROKEN") or r.get("state") == "MISSING"]
    print(f"trials {total}, broken / missing {len(broken)}")
    for k, v in sorted(by.items(), key=lambda kv: str(kv[0])):
        states = {}
        for r in v:
            states[r["state"]] = states.get(r["state"], 0) + 1
        lo = max((r.get("leftovers", 0) for r in v), default=0)
        print(f"{k[0]:9s} {str(k[1]):40s} n={len(v):4d} {states} max-leftover-temp-files={lo}")
    return 1 if broken else 0


def selftest():
    import tempfile
    w = tempfile.mkdtemp(prefix="savefault-selftest-")
    so = build_shim(w)
    target = os.path.join(w, "x.bin")
    env = dict(os.environ, LD_PRELOAD=so, SHIM_MATCH=w + "/", SHIM_KILL_AT="100")
    p = subprocess.run([sys.executable, "-c", f"import os; f = os.open({target!r}, os.O_WRONLY | os.O_CREAT | os.O_TRUNC); d = bytes(1000)\nwhile d: d = d[os.write(f, d):]"], env=env)
    ok1 = p.returncode != 0 and os.path.getsize(target) == 100
    env = dict(os.environ, LD_PRELOAD=so, SHIM_MATCH=w + "/", SHIM_ENOSPC_AT="10")
    p = subprocess.run([sys.executable, "-c", f"import os; f = os.open({target!r}, os.O_WRONLY | os.O_CREAT | os.O_TRUNC); d = bytes(1000)\nwhile d: d = d[os.write(f, d):]"], env=env, capture_output=True)
    ok2 = p.returncode != 0 and os.path.getsize(target) == 10
    shutil.rmtree(w)
    print("selftest", "ok" if ok1 and ok2 else f"FAIL kill={ok1} enospc={ok2}")
    return 0 if ok1 and ok2 else 1


def main():
    if "--selftest" in sys.argv:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    r = sp.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--driver", choices=["showcase", "perfgen", "route"], default="showcase")
    r.add_argument("--trials", type=int, default=100)
    r.add_argument("--work", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--seed", type=int, default=190)
    r.add_argument("--source", default="demo:1")
    r.add_argument("--keep", type=int, default=5)
    r.add_argument("--loops", type=int, default=1)
    f = sp.add_parser("faults")
    f.add_argument("--app", required=True)
    f.add_argument("--driver", choices=["showcase", "route"], default="showcase")
    f.add_argument("--work", required=True)
    f.add_argument("--out", required=True)
    f.add_argument("--seed", type=int, default=190)
    f.add_argument("--source", default="demo:1")
    s = sp.add_parser("summary")
    s.add_argument("files", nargs="+")
    a = ap.parse_args()
    return {"run": cmd_run, "faults": cmd_faults, "summary": cmd_summary}[a.cmd](a) or 0


if __name__ == "__main__":
    sys.exit(main())
