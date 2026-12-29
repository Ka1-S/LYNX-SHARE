#!/usr/bin/env python3
"""Round 197c: cloud copies, driven like a user in LYNX's real window (xdotool on Xvfb, --demo only to find where controls
are), against a local copy of the server (server/app/lynx_api.py) on 127.0.0.1.

    cloud197c.py rows <app> <out folder>        every row of the feature; "ok" / "FAIL" lines, exit 1 with a FAIL
    cloud197c.py off <app> <out folder> <tag>   the switch left off: saves twice, writes <out>/off-<tag>.json (connections to
                                                the cloud server, files written in the profile) for the 0.1.35.1 comparison
    cloud197c.py compare <out folder>           off-base.json against off-head.json

A build without cloud copies (0.1.35.1) is red at the first row: Settings has no "Cloud copies of projects" switch.
Needs: python3 with aiohttp (the server), xdotool, strace (rows that count connections).
On a Mac (tests/round/cloudmac197c.sh): real events through CGEventPost (macinput197c.py, pyobjc-framework-Quartz) instead of
xdotool, screencapture instead of import, and a counting relay in front of the server instead of strace."""
import hashlib, json, os, secrets, shutil, signal, socket, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAC = sys.platform == "darwin"
if MAC:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import macinput197c as mac
sys.path.insert(0, str(ROOT / "examples"))
ALPHA = "abcdefghijklmnopqrstuvwxyz234567"
TOGGLE_TEXT = "Cloud copies of projects (encrypted, kept 14 days)"
bad = 0


def check(what, good, detail=""):
    global bad
    print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
    bad += not good
    return good


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


# ---- the local server -------------------------------------------------------------------------------------------

class Server:
    def __init__(self, data, port, **env):
        self.data, self.port = Path(data), port
        e = dict(os.environ, LYNX_DATA_DIR=str(data), LYNX_API_HOST="127.0.0.1", LYNX_API_PORT=str(port), LYNX_MIN_FREE_BYTES="0",
                 LYNX_CLOUD_DISK_MAX_PERCENT="100", LYNX_SALT="round197c", LYNX_PUBLIC_URL=f"http://127.0.0.1:{port}")
        e.update({k: str(v) for k, v in env.items()})
        self.log = open(Path(data).parent / f"server-{port}-{int(time.time())}.log", "w")
        self.proc = subprocess.Popen([sys.executable, str(ROOT / "server/app/lynx_api.py")], cwd=str(ROOT / "server/app"), env=e,
                                     stdout=self.log, stderr=subprocess.STDOUT)
        for _ in range(100):
            try:
                socket.create_connection(("127.0.0.1", port), 0.2).close()
                return
            except OSError:
                time.sleep(0.1)
        raise SystemExit("the local server did not start")

    def blobs(self):
        return sorted((self.data / "cloud").rglob("*.blob"))

    def stop(self):
        self.proc.terminate()
        self.proc.wait(10)
        self.log.close()


class CountingRelay:
    """A relay in front of the server that counts the connections made to it (the Mac's stand-in for strace)"""
    def __init__(self, target):
        import threading
        self.target, self.count = target, 0
        self.sock = socket.socket()
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(16)
        self.port = self.sock.getsockname()[1]
        threading.Thread(target=self.loop, daemon=True).start()

    def loop(self):
        import threading
        while True:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            self.count += 1
            try:
                u = socket.create_connection(("127.0.0.1", self.target), 5)
            except OSError:
                c.close()
                continue
            for a, b in ((c, u), (u, c)):
                threading.Thread(target=self.pipe, args=(a, b), daemon=True).start()

    @staticmethod
    def pipe(a, b):
        try:
            while True:
                d = a.recv(65536)
                if not d:
                    break
                b.sendall(d)
        except OSError:
            pass
        for x in (a, b):
            try:
                x.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass


RELAYS = {}  # strace file -> its relay (Mac)


# ---- LYNX -------------------------------------------------------------------------------------------------------

class Lynx:
    def __init__(self, app, profile, port, out, name, offline=False, strace=None):
        self.profile, self.out, self.name = Path(profile), Path(out), name
        self.profile.mkdir(parents=True, exist_ok=True)
        (self.profile / "home").mkdir(exist_ok=True)
        e = dict(os.environ, LYNX_PROFILE_DIR=str(self.profile), HOME=str(self.profile / "home"), LYNX_TEST_MODE="1",
                 LYNX_CLOUD_ENDPOINT=f"http://127.0.0.1:{port}/v1/cloud", LYNX_CLOUD_MIN_GAP_S="0", LYNX_CLOUD_RETRY_S="3")
        e.pop("LYNX_OFFLINE", None)
        e.pop("XDG_CONFIG_HOME", None)
        if offline:
            e["LYNX_OFFLINE"] = "1"
        os.environ["LYNX_PROFILE_DIR"] = str(self.profile)  # (the Remote API client finds the app through it)
        cmd = [app, "--demo"]
        if MAC:
            # (the menus in the window too, so File > Versions is clicked there; the Mac's own bar is the system's)
            options = self.profile / "LYNX" / "ui-options.txt"
            options.parent.mkdir(parents=True, exist_ok=True)
            if not options.exists():
                options.write_text("macMenuBar=1\n")
            if strace:
                relay = CountingRelay(port)
                RELAYS[str(strace)] = relay
                e["LYNX_CLOUD_ENDPOINT"] = f"http://127.0.0.1:{relay.port}/v1/cloud"
        elif strace:
            cmd = ["strace", "-f", "-qq", "-e", "trace=connect", "-o", str(strace)] + cmd
        self.log = open(self.out / f"app-{name}.log", "w")
        self.proc = subprocess.Popen(cmd, env=e, stdout=self.log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        for _ in range(120):
            if "error" not in self.call("ui.window", _tries=1):
                break
            time.sleep(1)
        time.sleep(3)
        if MAC:
            self.bring_to_front()

    def bring_to_front(self):
        """(Mac) a program started from a shell is not the front one: its keys would go to Finder. A click on its title bar, as
        a user does, makes it the front program"""
        subprocess.run(["osascript", "-e", f'tell application "System Events" to set frontmost of (first process whose unix id is {self.proc.pid}) to true'],
                       capture_output=True, timeout=20)
        point = mac.title_bar_point(self.proc.pid)
        if point:
            mac.click(*point)
        time.sleep(0.8)

    def call(self, op, _tries=12, **args):
        import remote_control as rc
        last = None
        for _ in range(_tries):
            try:
                return rc.Client(rc.default_discovery()).call(op, args)
            except Exception as e:  # noqa: BLE001
                last = e
                time.sleep(0.5)
        return {"error": repr(last)}

    def find(self, target, wait=10.0):
        end = time.time() + wait
        while True:
            r = self.call("ui.find", target=target, _tries=2)
            c = r.get("control") if isinstance(r, dict) else None
            if c and c.get("showing", True) and r.get("found", True):
                return c
            if time.time() > end:
                return None
            time.sleep(0.4)

    def click(self, target, wait=10.0, dy=None):
        c = self.find(target, wait)
        if not c:
            return False
        s = c["screen"]
        x = int(s["x"] + s["width"] / 2)
        y = int(s["y"] + (dy if dy is not None else s["height"] / 2))
        if MAC:
            mac.click(x, y)
        else:
            xdo("mousemove", "--sync", x, y)
            time.sleep(0.15)
            xdo("click", 1)
        time.sleep(0.7)
        return True

    def shot(self, name):
        time.sleep(0.3)
        out = str(self.out / f"{self.name}-{name}.png")
        if MAC:
            mac.picture(out)
        elif shutil.which("import"):
            subprocess.run(["import", "-window", "root", out], stdin=subprocess.DEVNULL, check=False)

    def quit(self):
        self.call("app.quit", discard=True, _tries=2)
        try:
            self.proc.wait(30)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait(10)
        self.log.close()


def xdo(*args):
    subprocess.run(["xdotool", *map(str, args)], check=False, timeout=30)


def key(*keys):
    for k in keys:
        if MAC:
            mac.key(k)
        else:
            xdo("key", "--clearmodifiers", k)
        time.sleep(0.4)


def typed(text):
    if MAC:
        mac.type_text(text)
    else:
        xdo("type", "--delay", 40, text)
    time.sleep(0.5)


def make_project(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    song = json.loads((ROOT / "resources/demos/LYNX Demo - Sunrise.lynx").read_text())
    path = folder / "Cloud Test Song — Canção.lynx"  # (a name beyond ASCII, 193r)
    path.write_text(json.dumps(song, indent=1))
    return path


def open_settings_at_switch(lx):
    key("ctrl+comma")
    time.sleep(1.5)
    typed("cloud copies")
    time.sleep(1.0)
    return lx.find("settings.cloudCopies", 8)


def close_settings():
    key("Escape", "Escape")
    time.sleep(0.8)


def save_and_wait(lx, server, before, what, wait=40):
    key("ctrl+s")
    end = time.time() + wait
    while time.time() < end and len(server.blobs()) <= before:
        time.sleep(0.5)
    return len(server.blobs()) > before


def open_versions(lx):
    for title in ("menu:File", "menu:FILE"):
        if lx.click(title, 3):
            break
    time.sleep(0.6)
    if not lx.click("menu:Versions", 5):
        return False
    return lx.find("versions", 8) is not None


def text_of(lx, target, wait=3.0):
    c = lx.find(target, wait)
    return (c or {}).get("text", "")


def wait_text(lx, target, needle, wait=30.0):
    end = time.time() + wait
    t = ""
    while time.time() < end:
        t = text_of(lx, target, 1.0)
        if needle in t:
            return True, t
        time.sleep(0.7)
    return False, t


def connects_to(trace, port):
    if MAC:
        relay = RELAYS.get(str(trace))
        return relay.count if relay else -1
    try:
        lines = Path(trace).read_text(errors="replace").splitlines()
    except OSError:
        return -1
    return sum(1 for l in lines if f"sin_port=htons({port})" in l)


def profile_files(profile):
    skip = ("startup.log", "test-mode.log", "crash", "breadcrumb", "session-", "sessions", "Cache", "cache", "control")
    out = []
    for p in sorted(Path(profile).rglob("*")):
        rel = str(p.relative_to(profile))
        if p.is_file() and not any(s in rel for s in skip):
            out.append(rel)
    return out


# ---- the rows ---------------------------------------------------------------------------------------------------

def rows(app, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    work = out / "work"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir()
    port = free_port()
    server = Server(work / "srv", port)
    project = make_project(work / "projects")
    lx = None
    try:
        # 1. switched on by clicks: a new recovery code
        lx = Lynx(app, work / "pc1", port, out, "pc1")
        lx.call("ui.open", file=str(project))
        time.sleep(3)
        if not check("Settings has the Cloud copies switch (found by searching 'cloud copies')", open_settings_at_switch(lx) is not None):
            lx.shot("no-switch")
            return
        check("the switch starts off", lx.find("settings.cloudCopies").get("on") is False)
        lx.click("settings.cloudCopies")
        check("switching on asks for a recovery code", lx.find("cloudSetup.new", 8) is not None)
        lx.shot("1-setup")
        lx.click("cloudSetup.new")
        code = text_of(lx, "cloudSetup.code", 5)
        lx.shot("1b-code")
        check("a new recovery code is shown", code.startswith("LYNXC-") and len(code) == 36, code[:6] + "...")
        ok_btn = lx.find("cloudSetup.ok")
        check("Turn on waits until 'I have written down...' is ticked", ok_btn is not None and ok_btn.get("enabled") is False)
        lx.click("cloudSetup.written")
        lx.click("cloudSetup.ok")
        time.sleep(1)
        check("the switch is on after Turn on", (lx.find("settings.cloudCopies") or {}).get("on") is True)
        secret = (work / "pc1/LYNX/cloud-copies-secret.txt")
        stored = secret.read_text() if secret.exists() else ""
        check("the code is kept in cloud-copies-secret.txt, only the owner can read it",
              "on=1" in stored and code.replace("-", "").lower()[5:] in stored and (secret.stat().st_mode & 0o077) == 0,
              oct(secret.stat().st_mode & 0o777) if secret.exists() else "missing")
        lx.shot("2-on")
        close_settings()

        # 2. a save sends one encrypted copy
        check("Ctrl+S sends a copy to the server", save_and_wait(lx, server, 0, "first save"))
        original = project.read_bytes()
        blobs = server.blobs()
        everything = b"".join(p.read_bytes() for p in (work / "srv/cloud").rglob("*") if p.is_file())
        check("the server holds no project name, path or content", b"Cloud Test Song" not in everything and "Canção".encode() not in everything
              and b"projects" not in everything
              and original[:200] not in everything and len(blobs) == 1)

        # 3. File > Versions shows it; the Cloud copies window lists it
        check("File > Versions opens by clicks", open_versions(lx))
        good, line = wait_text(lx, "versions.cloudStatus", "last sent", 10)
        check("Versions says the copy was sent", good, line)
        lx.shot("3-versions")
        lx.click("versions.cloud")
        good, line = wait_text(lx, "cloud.status", "1 copy,", 20)
        check("the Cloud copies window lists the copy", good, line)
        lx.shot("4-cloud-list")

        # 4. the local file is deleted; Restore by clicks brings it back byte for byte
        project.unlink()
        lx.click("cloud.list", dy=22)  # (the first row)
        lx.shot("4b-selected")
        check("Restore is enabled for the chosen copy", (lx.find("cloud.restore") or {}).get("enabled") is True)
        lx.click("cloud.restore")
        end = time.time() + 30
        while time.time() < end and not project.exists():
            time.sleep(0.5)
        restored = project.read_bytes() if project.exists() else b""
        check("Restore writes the project back where it was, byte for byte", restored == original,
              f"sha256 {hashlib.sha256(restored).hexdigest()[:12]} vs {hashlib.sha256(original).hexdigest()[:12]}")
        lx.shot("5-restored")

        # 4b. a copy changed on the server (one byte) is refused, nothing is written
        blob = server.blobs()[0]
        data = bytearray(blob.read_bytes())
        data[-5] ^= 1
        blob.write_bytes(bytes(data))
        before = sorted(p.name for p in project.parent.iterdir())
        lx.click("cloud.list", dy=22)
        lx.click("cloud.restore")
        good, line = wait_text(lx, "cloud.status", "Not restored", 20)
        after = sorted(p.name for p in project.parent.iterdir())
        check("a copy changed on the server is refused and nothing is written", good and before == after, line)
        data[-5] ^= 1
        blob.write_bytes(bytes(data))
        lx.shot("5b-tampered")
        lx.quit()
        lx = None

        # 5. another computer: a wrong code finds nothing and fails cleanly; text that is no code is refused
        lx = Lynx(app, work / "pc2", port, out, "pc2")
        open_settings_at_switch(lx)
        lx.click("settings.cloudCopies")
        lx.click("cloudSetup.have")
        lx.click("cloudSetup.code")
        typed("not a code at all")
        lx.click("cloudSetup.ok")
        check("text that is no recovery code is refused, the switch stays off",
              (lx.find("cloudSetup.problem", 3) or {}).get("showing", False) and (lx.find("settings.cloudCopies") or {}).get("on") is False)
        lx.click("cloudSetup.code")
        key("ctrl+a")
        wrong = "".join(secrets.choice(ALPHA) for _ in range(26))
        typed(wrong)
        lx.click("cloudSetup.ok")
        time.sleep(1)
        lx.click("settings.cloudCopiesWindow")
        good, line = wait_text(lx, "cloud.status", "No cloud copies for this recovery code", 20)
        check("a wrong recovery code lists nothing and says so", good, line)
        lx.shot("6-wrong-code")
        # ... the right code: the copy is there and readable
        lx.click("cloud.code")
        lx.click("cloudSetup.have")
        lx.click("cloudSetup.code")
        key("ctrl+a")
        typed(code.lower().replace("-", " "))
        lx.click("cloudSetup.ok")
        time.sleep(1)
        lx.click("cloud.refresh")
        good, line = wait_text(lx, "cloud.status", "1 copy,", 20)
        check("the right code on another computer lists the copy", good, line)
        lx.shot("7-right-code")
        close_settings()
        lx.quit()
        lx = None

        # 6. quota full: the server allows almost nothing; the save says so
        server.stop()
        server = Server(work / "srv", port, LYNX_CLOUD_QUOTA_BYTES=1500)
        lx = Lynx(app, work / "pc1", port, out, "pc1-quota")
        lx.call("ui.open", file=str(project))
        time.sleep(3)
        key("ctrl+s")
        notice = lx.find("text:Cloud copies are full", 20) is not None
        lx.shot("8-quota")
        good, line = (open_versions(lx) and wait_text(lx, "versions.cloudStatus", "cloud copies full", 20)) or (False, "")
        check("a full quota is said: File > Versions shows 'cloud copies full'", good, line + ("; the notice card was found" if notice else ""))
        check("nothing was added on the server", len(server.blobs()) == 1)
        lx.quit()
        lx = None

        # 7. offline mode: switched on, but not a single connection to the server
        server.stop()
        server = Server(work / "srv", port)
        trace = work / "offline.strace"
        lx = Lynx(app, work / "pc1", port, out, "pc1-offline", offline=True, strace=trace)
        lx.call("ui.open", file=str(project))
        time.sleep(3)
        key("ctrl+s")
        time.sleep(8)
        if open_versions(lx):
            good, line = wait_text(lx, "versions.cloudStatus", "Offline mode", 5)
            check("Versions says cloud copies are paused by Offline mode", good, line)
        n = connects_to(trace, port)
        check("offline mode: no connection to the cloud server", n == 0, f"{n} connects")
        check("offline mode: nothing new on the server", len(server.blobs()) == 1)
        lx.quit()
        lx = None
        # 8. quit while an upload hangs (a server that takes the request and never answers): no longer than 0.1.35.1's
        # quit + 2 s, no crash file, and the next start sends the copy
        def visible(pid):
            if MAC:
                return mac.has_window(pid)
            r = subprocess.run(["xdotool", "search", "--onlyvisible", "--pid", str(pid)], capture_output=True, text=True, timeout=10)
            return bool(r.stdout.strip())

        def timed_quit(l):
            """(exit code, seconds to exit, seconds until no window of it shows, start time)"""
            if not visible(l.proc.pid):
                check("its window is found by pid before the quit (so its going can be timed)", False)
            t0 = time.time()
            l.call("app.quit", discard=True, _tries=2)
            gone = None
            while time.time() - t0 < 90:
                if gone is None and not visible(l.proc.pid):
                    gone = time.time() - t0
                if l.proc.poll() is not None:
                    break
                time.sleep(0.02)
            if gone is None:
                gone = time.time() - t0
            try:
                rc_ = l.proc.wait(max(1, 90 - (time.time() - t0)))
            except subprocess.TimeoutExpired:
                l.proc.kill()
                rc_ = "still running after 90 s"
            l.log.close()
            return rc_, time.time() - t0, gone, t0

        base = os.environ.get("BASE_APP", "")
        base_took = base_gone = None
        if base and os.path.realpath(base) != os.path.realpath(app):
            # (0.1.35.1's own spread: three quits, the slowest counts; coordinator)
            shutil.copy(project, work / "projects" / "Base Quit.lynx")
            tooks, gones = [], []
            for n in range(3):
                bl = Lynx(base, work / f"pc-base-quit-{n}", port, out, f"base-quit-{n}")
                bl.call("ui.open", file=str(work / "projects" / "Base Quit.lynx"))
                time.sleep(3)
                key("ctrl+s")
                time.sleep(4)
                rc_, t_, g_, _ = timed_quit(bl)
                tooks.append(t_)
                gones.append(g_)
            base_took, base_gone = max(tooks), max(gones)
            print(f"info 0.1.35.1 quits in {', '.join('%.2f' % t for t in tooks)} s, its window gone after {', '.join('%.2f' % g for g in gones)} s",
                  flush=True)
        stall = Stall()
        os.environ["LYNX_CLOUD_TEST_STUCK_MS"] = "5000"  # (the uploader stays in "the request" 5 s after the stop)
        lx = Lynx(app, work / "pc1", stall.port, out, "pc1-stall")
        os.environ.pop("LYNX_CLOUD_TEST_STUCK_MS", None)
        lx.call("ui.open", file=str(project))
        time.sleep(3)
        key("ctrl+s")
        end = time.time() + 20
        while time.time() < end and stall.accepted == 0:
            time.sleep(0.3)
        check("the upload reached the hanging server", stall.accepted > 0)
        time.sleep(2)
        rc_, took, gone, t0 = timed_quit(lx)
        lx = None
        crashes = [str(p.relative_to(work / "pc1")) for p in (work / "pc1").rglob("*")
                   if p.is_file() and p.stat().st_mtime >= t0 - 1  # (made by this quit: not a slow first Settings page earlier in the rows)
                   and (p.name.lower().startswith(("crash ", "hang ")) or (p.name.startswith("session-") and p.parent.name == "sessions"))]
        said = [l for l in (work / "pc1/LYNX/test-mode.log").read_text(errors="replace").splitlines() if "cloud copies: the quit waited" in l] \
            if (work / "pc1/LYNX/test-mode.log").exists() else []
        check("the quit took the 'still under way' path after the windows were gone, and said so",
              bool(said) and "left to the process's end" in said[-1] and "windows gone" in said[-1],
              said[-1].split("skipped: ")[-1][:90] if said else "no line")
        limit = (base_took + 0.02) if base_took is not None else 6.0  # (the slowest of 0.1.35.1's three, plus one 20 ms polling step)
        check("quit during a hanging upload: exit 0, no crash or hang file, no later than 0.1.35.1's slowest of three quits", rc_ == 0 and took <= limit and not crashes,
              f"exit {rc_}, this build {took:.2f} s, 0.1.35.1 {'%.2f s' % base_took if base_took is not None else 'not measured'}, limit {limit:.2f} s, crash/hang files {crashes or 'none'}")
        if base_gone is not None:
            check("quit during a hanging upload: the window is gone no later than 0.1.35.1's slowest of three (+ one 20 ms polling step)", gone <= base_gone + 0.02,
                  f"this build {gone:.2f} s, 0.1.35.1 {base_gone:.2f} s")
        closed = [c - t0 for c in stall.closed if c >= t0]
        check("quit during a hanging upload: the upload is cut at once, not waited for (its connection closed within 0.5 s)",
              bool(closed) and min(closed) <= 0.5, f"closed {min(closed):.2f} s after the quit" if closed else "never closed")
        secret = (work / "pc1/LYNX/cloud-copies-secret.txt").read_text()
        check("the unsent copy is kept as pending for the next start", f"pending={project}" in secret)
        stall.stop()
        gone = work / "projects" / "Deleted Before Start.lynx"
        with open(work / "pc1/LYNX/cloud-copies-secret.txt", "a", encoding="utf-8") as f:
            f.write(f"pending={gone}\n")  # (a project deleted before the next start)
        before = len(server.blobs())
        lx = Lynx(app, work / "pc1", port, out, "pc1-next-start")
        end = time.time() + 60
        while time.time() < end and len(server.blobs()) <= before:
            time.sleep(0.5)
        check("the next start sends the copy the quit left", len(server.blobs()) > before, f"{before} -> {len(server.blobs())} copies")
        time.sleep(2)
        secret = (work / "pc1/LYNX/cloud-copies-secret.txt").read_text()
        check("... and it is no longer pending, nor the project deleted before the start", "pending=" not in secret, secret.count("pending="))
        lx.quit()
        lx = None
    finally:
        if lx is not None:
            lx.quit()
        server.stop()


class Stall:
    """Takes connections and reads forever without an answer."""
    def __init__(self):
        import threading
        self.sock = socket.socket()
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(8)
        self.port = self.sock.getsockname()[1]
        self.accepted = 0
        self.closed = []
        self.open = True
        threading.Thread(target=self.loop, daemon=True).start()

    def loop(self):
        import threading
        while self.open:
            try:
                c, _ = self.sock.accept()
            except OSError:
                return
            self.accepted += 1
            threading.Thread(target=self.drain, args=(c,), daemon=True).start()

    def drain(self, c):
        try:
            while c.recv(65536):
                pass
        except OSError:
            pass
        self.closed.append(time.time())

    def stop(self):
        self.open = False
        self.sock.close()


def pendingquit(app, out):
    """192a's case: project A's upload hangs, the user saves project B and quits. B's copy must be marked pending at the quit
    and sent at the next start (before the fix only the upload thread wrote the mark, and the quit stopped it first)."""
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    work = out / "work-pendingquit"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir()
    a = make_project(work / "projects")
    b = a.with_name("Second Song.lynx")
    b.write_text(a.read_text())
    secret = work / "pc" / "LYNX" / "cloud-copies-secret.txt"
    secret.parent.mkdir(parents=True, exist_ok=True)
    secret.write_text("on=1\ncode=" + "".join(secrets.choice(ALPHA) for _ in range(26)) + "\n")
    os.chmod(secret, 0o600)
    stall = Stall()
    lx = Lynx(app, work / "pc", stall.port, out, "pendingquit")
    try:
        lx.call("ui.open", file=str(a))
        time.sleep(3)
        key("ctrl+s")
        end = time.time() + 20
        while time.time() < end and stall.accepted == 0:
            time.sleep(0.3)
        check("project A's upload reached the hanging server", stall.accepted > 0)
        lx.call("ui.open", file=str(b))
        time.sleep(3)
        key("ctrl+s")
        time.sleep(1.0)
        lx.call("app.quit", discard=True, _tries=2)
        try:
            lx.proc.wait(60)
        except subprocess.TimeoutExpired:
            lx.proc.kill()
        lx.log.close()
        lx = None
    finally:
        if lx is not None:
            lx.quit()
        stall.stop()
    text = secret.read_text(encoding="utf-8") if secret.exists() else ""
    check("after the quit, project B (saved during A's hanging upload) is marked pending", f"pending={b}" in text,
          ", ".join(l for l in text.splitlines() if l.startswith("pending=")) or "no pending line")
    check("... and project A too", f"pending={a}" in text)
    port = free_port()
    server = Server(work / "srv", port)
    try:
        lx = Lynx(app, work / "pc", port, out, "pendingquit-next")
        end = time.time() + 60
        while time.time() < end and len(server.blobs()) < 2:
            time.sleep(0.5)
        check("the next start sends both copies", len(server.blobs()) >= 2, f"{len(server.blobs())} copies on the server")
        time.sleep(2)
        lx.quit()
    finally:
        server.stop()
    text = secret.read_text(encoding="utf-8") if secret.exists() else ""
    check("... and nothing stays pending", "pending=" not in text, str(text.count("pending=")))


def off(app, out, tag):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    work = out / f"work-off-{tag}"
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir()
    port = free_port()
    server = Server(work / "srv", port)
    project = make_project(work / "projects")
    trace = work / "app.strace"
    lx = Lynx(app, work / "pc", port, out, f"off-{tag}", strace=trace)
    try:
        lx.call("ui.open", file=str(project))
        time.sleep(3)
        key("ctrl+s")
        time.sleep(4)
        key("ctrl+s")
        time.sleep(10)
    finally:
        lx.quit()
        server.stop()
    result = {"connectsToCloud": connects_to(trace, port), "serverFiles": [str(p.relative_to(work / "srv")) for p in (work / "srv").rglob("*") if p.is_file()],
              "profileFiles": profile_files(work / "pc")}
    (out / f"off-{tag}.json").write_text(json.dumps(result, indent=1))
    print(json.dumps(result, indent=1))


def compare(out):
    out = Path(out)
    base = json.loads((out / "off-base.json").read_text())
    head = json.loads((out / "off-head.json").read_text())
    check("switch off: 0.1.35.1 and this build connect to the cloud server 0 times",
          base["connectsToCloud"] == 0 and head["connectsToCloud"] == 0, f"base {base['connectsToCloud']}, head {head['connectsToCloud']}")
    check("switch off: the server got nothing from either", not base["serverFiles"] and not head["serverFiles"])
    extra = sorted(set(head["profileFiles"]) - set(base["profileFiles"]))
    gone = sorted(set(base["profileFiles"]) - set(head["profileFiles"]))
    check("switch off: no cloud file is written in the profile", not any("cloud" in f for f in head["profileFiles"]), ", ".join(extra))
    print(f"note profile files only in this build: {extra or 'none'}; only in 0.1.35.1: {gone or 'none'}")


if __name__ == "__main__":
    mode = sys.argv[1]
    if mode == "rows":
        rows(sys.argv[2], sys.argv[3])
    elif mode == "pendingquit":
        pendingquit(sys.argv[2], sys.argv[3])
    elif mode == "off":
        off(sys.argv[2], sys.argv[3], sys.argv[4])
    elif mode == "compare":
        compare(sys.argv[2])
    sys.exit(1 if bad else 0)
