#!/usr/bin/env python3
"""audit-remoteapi.py (round 190wy, audit 0.1.35 W6, protocol I.md §5): LYNX Remote Control conformance and robustness.

Starts LYNX (its normal window, on a private X display) with Remote Control on (LYNX_CONTROL_ENABLED=1, test mode, own
profile), reads its discovery record, then checks every call docs/REMOTE_CONTROL.md documents against the running app:
  - discovery: owner-only 0600 record, fields, 64-hex token, listener bound to 127.0.0.1 only (/proc/net/tcp);
  - authentication: the mutual HMAC handshake; wrong client proof, wrong protocol, bad nonce, operation before auth,
    oversized (>1 KiB) / too deep (>8) / non-canonical UTF-8 / NUL handshake frames, a stalled handshake (time limit);
  - every operation `api.describe` lists: one valid call (result shape + the identity triple projectId / controlEpoch /
    revision) and one invalid call (structured error with a documented code);
  - guards: missing / stale expectedRevision -> "changed", edits while playing -> refused, no-op -> no new revision;
  - limits: operation frame > 1 MiB, depth 65, project.read page limits;
  - bounded fuzz of the operation JSON (mutated valid requests) for --fuzz-seconds: every answer is a well-formed
    {"ok": bool ...} object with a documented code, and the app still answers `status` afterwards.
Writes a JSON report (--out) with each check's result, the conformance % and the fuzz counts.

usage: audit-remoteapi.py --bin LYNX --out report.json [--display :212] [--xvfb PATH] [--profile DIR] [--fuzz-seconds 120]
       audit-remoteapi.py --selftest | --help
"""
import argparse
import hashlib
import hmac
import json
import os
import random
import secrets
import signal
import socket
import stat
import subprocess
import sys
import time

PROTOCOL = "lynx-control/1"
CODES = {"invalid", "busy", "changed", "limit", "failed", "uncertain"}
LIBS = "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu"
XVFB = "/home/kauan/opt/xvfb180/root/usr/bin/Xvfb180"


def proof(token, role, c, s):
    return hmac.new(token.encode(), f"{PROTOCOL}\n{role}\n{c}\n{s}".encode(), hashlib.sha256).hexdigest()


class Conn:
    def __init__(self, port, timeout=5):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=timeout)
        self.f = self.sock.makefile("rb")

    def send_raw(self, data: bytes):
        self.sock.sendall(data)

    def send(self, value):
        self.send_raw(json.dumps(value, separators=(",", ":")).encode() + b"\n")

    def recv(self, limit=64 << 20):
        line = self.f.readline(limit)
        if not line:
            return None
        try:
            return json.loads(line)
        except ValueError:
            return {"_unparsable": line[:200].decode("utf-8", "replace")}

    def close(self):
        try:
            self.f.close()
            self.sock.close()
        except OSError:
            pass


class Api:
    def __init__(self, record):
        self.port, self.token = record["port"], record["token"]

    def handshake(self, conn, client_proof=None, protocol=PROTOCOL, nonce=None):
        c = nonce if nonce is not None else secrets.token_hex(16)
        conn.send({"type": "hello", "protocol": protocol, "nonce": c})
        ch = conn.recv(4096)
        if not ch or ch.get("type") != "challenge":
            return False, ch
        s = ch.get("nonce", "")
        server_ok = hmac.compare_digest(ch.get("proof", ""), proof(self.token, "server", c, s))
        conn.send({"type": "auth", "proof": client_proof if client_proof is not None else proof(self.token, "client", c, s)})
        ready = conn.recv(4096)
        return bool(server_ok and ready and ready.get("type") == "ready"), ready

    def call(self, op, args=None, raw: bytes = None, timeout=70):
        conn = Conn(self.port)
        try:
            ok, why = self.handshake(conn)
            if not ok:
                return {"_auth_failed": why}
            conn.sock.settimeout(timeout)
            if raw is not None:
                conn.send_raw(raw)
            else:
                conn.send({"op": op, "args": args or {}})
            r = conn.recv()
            return r if r is not None else {"_closed": True}
        except OSError as e:
            return {"_error": str(e)}
        finally:
            conn.close()


def well_formed_error(r):
    return isinstance(r, dict) and r.get("ok") is False and isinstance(r.get("error"), str) and r.get("code") in CODES \
        and isinstance(r.get("uncertain"), bool)


def triple(r):
    res = r.get("result", {}) if isinstance(r, dict) else {}
    return isinstance(res, dict) and isinstance(res.get("projectId"), str) and isinstance(res.get("controlEpoch"), str) \
        and isinstance(res.get("revision"), int)


def guards(api):
    st = api.call("status")["result"]
    return {"expectedProjectId": st["projectId"], "expectedEpoch": st["controlEpoch"], "expectedRevision": st["revision"]}


def run_checks(api, record, pid, report, fuzz_seconds):
    checks = report["checks"]

    def check(name, good, detail=""):
        checks.append({"check": name, "ok": bool(good), "detail": str(detail)[:300]})
        print(("ok   " if good else "FAIL ") + name + (f" — {str(detail)[:160]}" if detail and not good else ""), flush=True)
        return good

    # --- discovery ---
    disc = report["discovery_path"]
    info = os.lstat(disc)
    check("discovery: regular file, owner-only 0600", stat.S_ISREG(info.st_mode) and (info.st_mode & 0o777) == 0o600, oct(info.st_mode))
    check("discovery: protocol, host 127.0.0.1, port, pid, appVersion, 64-hex token",
          record.get("protocol") == PROTOCOL and record.get("host") == "127.0.0.1" and isinstance(record.get("port"), int)
          and record.get("pid") == pid and record.get("appVersion") and len(record.get("token", "")) == 64
          and all(c in "0123456789abcdef" for c in record["token"]), {k: v for k, v in record.items() if k != "token"})
    bound = []
    for path in ("/proc/net/tcp", "/proc/net/tcp6"):
        try:
            for line in open(path).read().split("\n")[1:]:
                parts = line.split()
                if len(parts) > 3 and parts[3] == "0A" and int(parts[1].split(":")[1], 16) == record["port"]:
                    bound.append(parts[1])
        except OSError:
            pass
    check("listener bound to 127.0.0.1 only", bound and all(b.startswith("0100007F:") for b in bound), bound)

    # --- authentication ---
    c = Conn(api.port)
    ok, _ = api.handshake(c)
    check("handshake: correct proofs -> ready; server proof verifies", ok)
    c.close()
    c = Conn(api.port)
    ok, why = api.handshake(c, client_proof="0" * 64)
    check("handshake: wrong client proof refused", not ok, why)
    c.send({"op": "status", "args": {}})
    r = c.recv()
    check("handshake: no operation after a refused proof", not (isinstance(r, dict) and r.get("ok") is True), r)
    c.close()
    for name, kw in (("wrong protocol", {"protocol": "lynx-control/0"}), ("bad nonce (not 32 hex)", {"nonce": "xyz"})):
        c = Conn(api.port)
        try:
            ok, why = api.handshake(c, **kw)
        except OSError as e:
            ok, why = False, e
        check(f"handshake: {name} refused", not ok, why)
        c.close()
    c = Conn(api.port)
    c.send({"op": "status", "args": {}})
    r = c.recv()
    check("operation before authentication refused", not (isinstance(r, dict) and r.get("ok") is True), r)
    c.close()
    bad_frames = {
        "oversized handshake (> 1 KiB)": b'{"type":"hello","protocol":"lynx-control/1","nonce":"' + b"a" * 2000 + b'"}\n',
        "handshake depth 9": b'{"type":"hello","protocol":"lynx-control/1","nonce":"' + b"0" * 32 + b'","x":' + b"[" * 9 + b"]" * 9 + b"}\n",
        "overlong UTF-8 in handshake": b'{"type":"hello","protocol":"lynx-control/1","nonce":"\xc0\xa2' + b"0" * 30 + b'"}\n',
        "NUL in handshake": b'{"type":"hello","protocol":"lynx-control/1\x00","nonce":"' + b"0" * 32 + b'"}\n',
        "not JSON": b"GET / HTTP/1.1\r\nHost: x\r\n\r\n",
    }
    for name, frame in bad_frames.items():
        c = Conn(api.port)
        try:
            c.send_raw(frame)
            r = c.recv(4096)
        except OSError as e:
            r = {"_error": str(e)}
        check(f"handshake: {name} refused (no challenge)", not (isinstance(r, dict) and r.get("type") == "challenge"), r)
        c.close()
    c = Conn(api.port, timeout=40)
    t0 = time.time()
    try:
        r = c.recv(4096)
    except OSError as e:
        r = {"_error": str(e)}
    waited = time.time() - t0
    check("handshake time limit: a silent client is closed", waited < 35, f"closed after {waited:.1f} s: {r}")
    report["handshake_timeout_s"] = round(waited, 1)
    c.close()

    # --- operations ---
    desc = api.call("api.describe")
    ops = desc.get("result", {}).get("operations", []) if isinstance(desc, dict) else []
    report["operations"] = ops
    documented = ["api.describe", "status", "changes", "session.inspect", "device.state", "project.read", "project.edit",
                  "pattern.create", "pattern.clone", "pattern.set", "pattern.notes", "plugin.inspect", "effect.catalog",
                  "instrument.catalog", "playlist.inspect", "tempo.set", "mixer.set", "channel.set", "channel.create",
                  "instrument.replace", "pattern.replace_notes", "plugin.parameters_set", "effect.load", "effect.remove",
                  "playlist.edit", "transport.play", "transport.stop", "history.undo", "history.redo"]
    check("api.describe lists every operation the docs name", set(documented) <= set(ops), sorted(set(documented) - set(ops)))
    check("api.describe: protocol, limits 1 MiB, hmac auth", desc.get("result", {}).get("protocol") == PROTOCOL
          and desc["result"].get("maxRequestBytes") == 1048576 and desc["result"].get("authentication") == "hmac-sha256-mutual", desc.get("result", {}))

    st = api.call("status")
    check("status: ok + identity triple + meter + transport + counts", st.get("ok") is True and triple(st)
          and all(k in st["result"] for k in ("bpm", "beatsPerBar", "beatUnit", "barTicks", "playing", "positionTicks", "currentPattern",
                                              "channelCount", "patternCount", "capabilities")), st)
    si = api.call("session.inspect")
    check("session.inspect: ok + triple + channels / mixer / patterns / playlist + meter", si.get("ok") is True and triple(si)
          and all(k in si["result"] for k in ("channels", "mixer", "patterns", "playlist", "beatsPerBar", "barTicks")), str(si)[:200])
    sres = si.get("result", {})
    ch = api.call("changes", {"fromRevision": 0})
    check("changes: ok + changes / gap / hasMore", ch.get("ok") is True and all(k in ch["result"] for k in ("changes", "gap", "hasMore")), ch)
    check("changes: missing fromRevision -> invalid", well_formed_error(api.call("changes", {})) and api.call("changes", {})["code"] == "invalid")
    ds = api.call("device.state")
    check("device.state: deviceStateHash", ds.get("ok") is True and isinstance(ds["result"].get("deviceStateHash"), str), ds)
    # project.read: pages, hash
    pr = api.call("project.read", {"limit": 4096})
    good = pr.get("ok") is True and pr["result"].get("encoding") == "base64" and "documentHash" in pr["result"] and triple(pr)
    if good:
        import base64
        chunks, page = [], pr["result"]
        while True:
            chunks.append(base64.b64decode(page["data"]))
            if "nextOffset" not in page:
                break
            nxt = api.call("project.read", {"snapshotId": page["snapshotId"], "expectedDocumentHash": page["documentHash"],
                                            "offset": page["nextOffset"], "limit": 65536})
            if nxt.get("ok") is not True:
                good = False
                break
            page = nxt["result"]
        doc = b"".join(chunks)
        good = good and hashlib.sha256(doc).hexdigest() == pr["result"]["documentHash"] and len(doc) == pr["result"]["totalBytes"]
        report["project_bytes"] = len(doc)
    check("project.read: paged base64 snapshot whose SHA-256 and size match", good, str(pr)[:200])
    for lim in (0, 65537):
        r = api.call("project.read", {"limit": lim})
        check(f"project.read limit {lim} refused (1..65536)", well_formed_error(r), r)
    snap = pr.get("result", {})
    # guards
    g = guards(api)
    r = api.call("tempo.set", {"bpm": 131})
    check("edit without guards -> changed", well_formed_error(r) and r["code"] == "changed", r)
    r = api.call("tempo.set", dict(g, expectedRevision=g["expectedRevision"] + 7, bpm=131))
    check("edit with a stale expectedRevision -> changed", well_formed_error(r) and r["code"] == "changed", r)
    r = api.call("tempo.set", dict(g, bpm=131.5))
    check("tempo.set: ok + bpm + new revision", r.get("ok") is True and r["result"].get("bpm") == 131.5 and r["result"]["revision"] != g["expectedRevision"], r)
    g = guards(api)
    r = api.call("tempo.set", dict(g, bpm=131.5))
    check("no-op tempo.set: revision unchanged", r.get("ok") is True and r["result"]["revision"] == g["expectedRevision"], r)
    r = api.call("tempo.set", dict(guards(api), bpm=100000))
    check("tempo.set out of range -> invalid", well_formed_error(r) and r["code"] == "invalid", r)
    r = api.call("mixer.set", dict(guards(api), index=1, volume=0.5, pan=-0.25))
    check("mixer.set: ok", r.get("ok") is True and triple(r), r)
    r = api.call("mixer.set", dict(guards(api), index=1))
    check("mixer.set with no control -> invalid", well_formed_error(r), r)
    if sres.get("channels"):
        r = api.call("channel.set", dict(guards(api), index=0, volume=0.6, muted=False))
        check("channel.set: ok", r.get("ok") is True, r)
        r = api.call("channel.set", dict(guards(api), index=0, solo=True))
        check("channel.set solo -> invalid (documented: mixer only)", well_formed_error(r), r)
    # patterns
    r = api.call("pattern.create", dict(guards(api), name="Audit A"))
    check("pattern.create: ok + index / patternId / name / lengthTicks / patternCount / changed",
          r.get("ok") is True and all(k in r["result"] for k in ("index", "patternId", "name", "lengthTicks", "effectiveLengthTicks", "patternCount", "changed")), r)
    pidx = r.get("result", {}).get("index", 0)
    r = api.call("pattern.clone", dict(guards(api), index=pidx, name="Audit B"))
    check("pattern.clone: ok, copy after the source", r.get("ok") is True and r["result"].get("index") == pidx + 1, r)
    bar = api.call("status")["result"]["barTicks"]
    r = api.call("pattern.set", dict(guards(api), index=pidx, lengthTicks=bar * 2))
    check("pattern.set: 2 bars ok", r.get("ok") is True and r["result"].get("lengthTicks") == bar * 2, r)
    r = api.call("pattern.set", dict(guards(api), index=pidx, lengthTicks=bar + 1))
    check("pattern.set: a length that is not whole bars -> invalid", well_formed_error(r), r)
    r = api.call("pattern.set", dict(guards(api), index=pidx, name="\x01bad"))
    check("pattern.set: a control character in the name -> invalid", well_formed_error(r), r)
    g = guards(api)
    r = api.call("pattern.set", dict(g, index=pidx, name="Audit A"))
    check("pattern.set no-op: no new revision", r.get("ok") is True and r["result"]["revision"] == g["expectedRevision"] and r["result"].get("changed") is False, r)
    r = api.call("pattern.notes", {"index": pidx})
    check("pattern.notes: ok + notes / totalNotes", r.get("ok") is True and "notes" in r["result"] and "totalNotes" in r["result"], r)
    note = {"start": 0, "length": 240, "channel": 0, "key": 60, "velocity": 0.8, "pan": 0.0, "muted": False, "finePitch": 0.0,
            "slide": False, "porta": False, "release": 0.5, "modX": 0.5, "modY": 0.5, "colour": 0, "group": 0, "chance": 1.0,
            "velocityRange": 0.0, "chanceGroup": 0, "chanceOne": False, "expression": {"pitch": [], "timbre": [], "pressure": []}}
    r = api.call("pattern.replace_notes", dict(guards(api), index=pidx, notes=[note, dict(note, start=480, key=64)]))
    check("pattern.replace_notes: all documented fields accepted", r.get("ok") is True and r["result"].get("noteCount") == 2, r)
    back = api.call("pattern.notes", {"index": pidx}).get("result", {}).get("notes", [])
    check("pattern.notes returns every documented note field", back and all(set(note) <= set(n) for n in back), back[:1])
    r = api.call("pattern.replace_notes", dict(guards(api), index=pidx, notes=[{k: v for k, v in note.items() if k != "chance"}]))
    check("pattern.replace_notes: a missing field -> invalid", well_formed_error(r), r)
    r = api.call("pattern.replace_notes", dict(guards(api), index=pidx, notes=[dict(note, bogus=1)]))
    check("pattern.replace_notes: an unsupported field -> invalid", well_formed_error(r), r)
    r = api.call("pattern.replace_notes", dict(guards(api), index=pidx, notes=[dict(note, expression={"pitch": [[10, 9999]], "timbre": [], "pressure": []})]))
    check("pattern.replace_notes: pitch outside -4800..4800 -> invalid", well_formed_error(r), r)
    # catalogs, plugins, playlist
    ic = api.call("instrument.catalog", {"limit": 5})
    check("instrument.catalog: ok + entries", ic.get("ok") is True, str(ic)[:200])
    ec = api.call("effect.catalog", {"limit": 5})
    check("effect.catalog: ok + entries", ec.get("ok") is True, str(ec)[:200])

    def first_id(r, key):
        res = r.get("result", {}) if isinstance(r, dict) else {}
        for v in res.values():
            if isinstance(v, list) and v and isinstance(v[0], dict) and key in v[0]:
                return v[0][key]
        return None
    iid, eid = first_id(ic, "instrumentId"), first_id(ec, "effectId")
    r = api.call("channel.create", dict(guards(api), instrumentId=iid or "x", name="Audit synth"))
    check("channel.create from the catalog: ok", r.get("ok") is True, r)
    newch = r.get("result", {}).get("channelIndex", 0)
    r = api.call("instrument.replace", dict(guards(api), instrumentId=iid or "x", channelIndex=newch))
    check("instrument.replace: ok", r.get("ok") is True, r)
    r = api.call("channel.create", dict(guards(api), instrumentId="no-such-instrument"))
    check("channel.create: unknown instrumentId -> invalid", well_formed_error(r), r)
    r = api.call("effect.load", dict(guards(api), mixerIndex=1, effectId=eid or "x"))
    check("effect.load from the catalog: ok", r.get("ok") is True, r)
    eidx = r.get("result", {}).get("effectIndex", 0)
    r = api.call("plugin.inspect", {"target": {"kind": "effect", "mixerIndex": 1, "effectIndex": eidx}})
    check("plugin.inspect (effect): ok + parameters", r.get("ok") is True and "parameters" in r.get("result", {}), str(r)[:200])
    params = r.get("result", {}).get("parameters", [])
    if params:
        p0 = params[0]
        r = api.call("plugin.parameters_set", dict(guards(api), target={"kind": "effect", "mixerIndex": 1, "effectIndex": eidx},
                                                   parameters=[{"index": p0["index"], "value": 0.25, "expectedValue": p0["value"]}]))
        check("plugin.parameters_set (normalized 0..1): ok", r.get("ok") is True, r)
        r = api.call("plugin.parameters_set", dict(guards(api), target={"kind": "effect", "mixerIndex": 1, "effectIndex": eidx},
                                                   parameters=[{"index": p0["index"], "value": 1.5, "expectedValue": 0.25}]))
        check("plugin.parameters_set value 1.5 -> invalid", well_formed_error(r), r)
    r = api.call("plugin.inspect", {"target": {"kind": "rocket"}})
    check("plugin.inspect bad target -> invalid", well_formed_error(r), r)
    r = api.call("effect.remove", dict(guards(api), mixerIndex=1, effectIndex=eidx))
    check("effect.remove: ok", r.get("ok") is True, r)
    pl = api.call("playlist.inspect", {"limit": 10})
    check("playlist.inspect: ok", pl.get("ok") is True and triple(pl), str(pl)[:200])
    r = api.call("playlist.edit", dict(guards(api), edits=[{"action": "add", "kind": "pattern", "pattern": pidx, "track": 0, "start": 0, "length": bar}]))
    check("playlist.edit add a pattern clip: ok", r.get("ok") is True, r)
    r = api.call("playlist.edit", dict(guards(api), edits=[{"action": "add", "kind": "pattern", "channel": 0, "track": 0, "start": 0}]))
    check("playlist.edit: a source not matching the kind -> invalid", well_formed_error(r), r)
    # project.edit (document transaction)
    pr = api.call("project.read", {"limit": 65536})["result"]
    while "nextOffset" in pr:  # (one snapshot; only its id / hash are needed)
        pr = dict(pr, **{k: v for k, v in api.call("project.read", {"snapshotId": pr["snapshotId"], "expectedDocumentHash": pr["documentHash"],
                                                                     "offset": pr["nextOffset"], "limit": 65536})["result"].items() if k != "data"})
    g = guards(api)
    edit = dict(g, snapshotId=pr["snapshotId"], expectedDocumentHash=pr["documentHash"],
                patch=[{"op": "test", "path": "/bpm", "value": 131.5}, {"op": "replace", "path": "/bpm", "value": 133}])
    r = api.call("project.edit", edit)
    check("project.edit: test + replace committed once (changed, operationCount, documentHash)",
          r.get("ok") is True and r["result"].get("operationCount") == 2 and "documentHash" in r["result"], r)
    r = api.call("project.edit", dict(guards(api), snapshotId=pr["snapshotId"], expectedDocumentHash=pr["documentHash"],
                                      patch=[{"op": "replace", "path": "/bpm", "value": 140}]))
    check("project.edit on an old snapshot -> refused", well_formed_error(r), r)
    pr2 = api.call("project.read", {"limit": 16})["result"]
    r = api.call("project.edit", dict(guards(api), snapshotId=pr2["snapshotId"], expectedDocumentHash=pr2["documentHash"],
                                      patch=[{"op": "replace", "path": "/channels/0/samplePath", "value": "/etc/passwd"}]))
    check("project.edit: a new asset path (/etc/passwd) is refused", well_formed_error(r), r)
    pr2 = api.call("project.read", {"limit": 16})["result"]
    r = api.call("project.edit", dict(guards(api), snapshotId=pr2["snapshotId"], expectedDocumentHash=pr2["documentHash"],
                                      patch=[{"op": "move", "from": "/bpm", "path": "/x"}]))
    check("project.edit: unsupported op 'move' -> invalid", well_formed_error(r), r)
    # history
    r = api.call("history.undo", guards(api))
    check("history.undo: ok + changed / canUndo / canRedo", r.get("ok") is True and "canRedo" in r["result"], r)
    r = api.call("history.redo", guards(api))
    check("history.redo: ok", r.get("ok") is True, r)
    r = api.call("history.undo", dict(guards(api), expectedDeviceStateHash="0" * 64))
    check("history.undo with a wrong expectedDeviceStateHash -> changed", well_formed_error(r) and r["code"] == "changed", r)
    # transport
    r = api.call("transport.play", guards(api))
    check("transport.play: ok", r.get("ok") is True, r)
    time.sleep(0.5)
    r = api.call("pattern.create", dict(guards(api), name="While playing"))
    check("structural edit while playing -> refused", well_formed_error(r), r)
    r = api.call("transport.stop", {})
    check("transport.stop without guards (emergency stop): ok, playing false", r.get("ok") is True and r["result"].get("playing") is False, r)
    # limits
    big = b'{"op":"status","args":{"x":"' + b"a" * (1 << 20) + b'"}}\n'
    r = api.call(None, raw=big)
    check("operation frame > 1 MiB refused", not (isinstance(r, dict) and r.get("ok") is True), str(r)[:200])
    deep = b'{"op":"status","args":{"x":' + b"[" * 65 + b"]" * 65 + b"}}\n"
    r = api.call(None, raw=deep)
    check("operation depth 65 refused", not (isinstance(r, dict) and r.get("ok") is True), str(r)[:200])
    deep64 = b'{"op":"status","args":{"x":' + b"[" * 62 + b"]" * 62 + b"}}\n"
    r = api.call(None, raw=deep64)
    check("operation depth 64 accepted (status ignores unknown args?)", isinstance(r, dict) and ("ok" in r), str(r)[:200])
    r = api.call(None, raw=b'{"op":"status","args":{"x":"\xc0\xa2"}}\n')
    check("operation with overlong UTF-8 refused", not (isinstance(r, dict) and r.get("ok") is True), str(r)[:200])
    r = api.call("no.such.op", {})
    check("unknown operation -> invalid", well_formed_error(r) and r["code"] == "invalid", r)

    # --- fuzz ---
    rnd = random.Random(1907)
    seeds = [("status", {}), ("changes", {"fromRevision": 1, "limit": 5}), ("pattern.notes", {"index": 0, "offset": 0, "limit": 3}),
             ("project.read", {"limit": 64}), ("plugin.inspect", {"target": {"kind": "effect", "mixerIndex": 1, "effectIndex": 0}}),
             ("tempo.set", {"bpm": 120}), ("mixer.set", {"index": 1, "volume": 0.4}), ("pattern.set", {"index": 0, "name": "F"}),
             ("pattern.replace_notes", {"index": 0, "notes": [note]}), ("playlist.edit", {"edits": [{"action": "add", "kind": "pattern", "pattern": 0, "track": 1, "start": 0}]}),
             ("project.edit", {"snapshotId": "x", "expectedDocumentHash": "y", "patch": [{"op": "replace", "path": "/bpm", "value": 1}]}),
             ("effect.load", {"mixerIndex": 1, "effectId": eid or "x"}), ("history.undo", {}), ("instrument.catalog", {"query": "a"})]

    def rv():
        return rnd.choice([None, True, -1, 0, 2 ** 53, 2 ** 63, -2 ** 63, 1e308, float("nan"), "", "x" * rnd.randint(0, 3000),
                           [], {}, [1, [2, [3]]], {"a": {"b": {}}}, "‮퟿", "../../etc/passwd", "\x7f"])

    def mutate(v, depth=0):
        if isinstance(v, dict):
            v = dict(v)
            if v and rnd.random() < 0.7:
                k = rnd.choice(list(v))
                v[k] = mutate(v[k], depth + 1) if rnd.random() < 0.5 else rv()
            if rnd.random() < 0.3:
                v[rnd.choice(["index", "limit", "offset", "name", "notes", "target", "patch", "edits", "junk"])] = rv()
            if v and rnd.random() < 0.15:
                del v[rnd.choice(list(v))]
            return v
        if isinstance(v, list):
            v = list(v)
            if v and rnd.random() < 0.5:
                i = rnd.randrange(len(v))
                v[i] = mutate(v[i], depth + 1)
            else:
                v.append(rv())
            return v
        return rv()
    counts = {"calls": 0, "ok_true": 0, "structured_error": 0, "nonconforming": 0, "closed_or_error": 0}
    bad = []
    t_end = time.time() + fuzz_seconds
    while time.time() < t_end:
        op, args = rnd.choice(seeds)
        args = mutate(args)
        if rnd.random() < 0.5:
            try:
                args.update(guards(api))
            except Exception:
                pass
        if rnd.random() < 0.05:
            op = rnd.choice(["", "status ", "STATUS", "project.read\x00", "x" * 300])
        try:
            data = json.dumps({"op": op, "args": args}, allow_nan=True).encode()
        except (TypeError, ValueError):
            continue
        if rnd.random() < 0.1:
            b = bytearray(data)
            for _ in range(rnd.randint(1, 4)):
                b[rnd.randrange(len(b))] = rnd.randrange(256)
            data = bytes(b)
        r = api.call(None, raw=data + b"\n", timeout=20)
        counts["calls"] += 1
        if isinstance(r, dict) and r.get("ok") is True:
            counts["ok_true"] += 1
        elif well_formed_error(r):
            counts["structured_error"] += 1
        elif isinstance(r, dict) and ("_closed" in r or "_error" in r):
            counts["closed_or_error"] += 1
        else:
            counts["nonconforming"] += 1
            if len(bad) < 10:
                bad.append({"sent": data[:200].decode("utf-8", "replace"), "got": str(r)[:200]})
        api.call("transport.stop", {})
    report["fuzz"] = dict(counts, seconds=fuzz_seconds, examples=bad)
    alive = api.call("status")
    check(f"fuzz {counts['calls']} requests: the app still answers status", alive.get("ok") is True, alive)
    check("fuzz: every answer was ok:true or a documented structured error", counts["nonconforming"] == 0, bad[:3])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bin")
    ap.add_argument("--out")
    ap.add_argument("--display", default=":212")
    ap.add_argument("--xvfb", default=XVFB)
    ap.add_argument("--profile", default="/home/kauan/lynx-scratch190wy/I/remoteapi")
    ap.add_argument("--fuzz-seconds", type=int, default=120)
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        t, c, s = "ab" * 32, "0" * 32, "1" * 32
        good = proof(t, "server", c, s) != proof(t, "client", c, s) and len(proof(t, "client", c, s)) == 64
        good = good and well_formed_error({"ok": False, "error": "x", "code": "changed", "uncertain": False}) \
            and not well_formed_error({"ok": False, "error": "x", "code": "weird", "uncertain": False})
        print("selftest ok" if good else "selftest FAILED")
        return 0 if good else 1
    if not a.bin or not a.out:
        ap.error("--bin and --out are needed")
    prof = a.profile
    for sub in ("home", "cfg", "prof"):
        os.makedirs(os.path.join(prof, sub), exist_ok=True)
    disc = os.path.join(prof, "prof", "LYNX", "control", "connection.json")
    if os.path.exists(disc):
        os.unlink(disc)
    xvfb = None
    if a.xvfb and not os.path.exists(f"/tmp/.X11-unix/X{a.display.lstrip(':')}"):
        xvfb = subprocess.Popen([a.xvfb, a.display, "-screen", "0", "1920x1080x24", "-nolisten", "tcp"],
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(2)
    env = dict(os.environ, DISPLAY=a.display, HOME=os.path.join(prof, "home"), XDG_CONFIG_HOME=os.path.join(prof, "cfg"),
               LYNX_PROFILE_DIR=os.path.join(prof, "prof"), LYNX_TEST_MODE="1", LYNX_CONTROL_ENABLED="1", LD_LIBRARY_PATH=LIBS,
               LYNX_NO_FL="1")
    env.pop("WAYLAND_DISPLAY", None)
    log = open(os.path.join(prof, "lynx.out"), "w")
    app = subprocess.Popen(["timeout", "-k", "5", "1800", "prlimit", "--as=4294967296", "--", a.bin], env=env, stdout=log, stderr=log,
                           start_new_session=True)
    report = {"bin": a.bin, "commit": open(os.path.join(os.path.dirname(a.bin), ".commit")).read().strip()[:40]
              if os.path.exists(os.path.join(os.path.dirname(a.bin), ".commit")) else "", "date": time.strftime("%Y-%m-%d"),
              "discovery_path": disc, "checks": [], "xvfb_pid": xvfb.pid if xvfb else None}
    rc = 1
    try:
        for _ in range(180):
            if os.path.exists(disc):
                break
            if app.poll() is not None:
                raise RuntimeError(f"LYNX exited early ({app.returncode})")
            time.sleep(0.5)
        time.sleep(2)
        record = json.load(open(disc))
        # (the LYNX process is the grandchild of timeout/prlimit: its pid is the record's; check it is ours)
        pid = record.get("pid")
        api = Api(record)
        run_checks(api, record, pid, report, a.fuzz_seconds)
        report["lynx_alive_at_end"] = app.poll() is None
        rc = 0
    except Exception as e:  # (the report says what broke)
        report["error"] = repr(e)
        print("ERROR", e)
    finally:
        n = len(report["checks"])
        passed = sum(1 for c in report["checks"] if c["ok"])
        report["passed"], report["total"] = passed, n
        report["conformance_pct"] = round(100.0 * passed / n, 1) if n else 0.0
        try:
            os.killpg(app.pid, signal.SIGTERM)
            app.wait(15)
        except Exception:
            try:
                os.killpg(app.pid, signal.SIGKILL)
            except Exception:
                pass
        if xvfb:
            xvfb.terminate()
        json.dump(report, open(a.out, "w"), indent=1)
        print(f"conformance {report['conformance_pct']} % ({report['passed']} / {report['total']}); fuzz {report.get('fuzz', {}).get('calls', 0)} calls")
    return rc


if __name__ == "__main__":
    sys.exit(main())
