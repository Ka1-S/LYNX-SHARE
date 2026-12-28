#!/usr/bin/env python3
"""Round 196m (issue #465): one request straight to a LYNX listener (Remote API or MCP), standard library only.

  python3 -I tests/mcp/rawlink.py --record <connection.json | mcp.json> [--token-from <other record> | --token <hex>]
                                  [--port-from <record>] <op> [<args json>]

Prints the listener's answer (or "AUTH-FAILED: ..." / "NO-CONNECTION: ...") as one line. --token-from / --token / --port-from
mix records on purpose (the security rows: one listener's token must not open the other).
"""
import argparse
import hashlib
import hmac
import json
import secrets
import socket
import sys

PROTOCOL = "lynx-control/1"


def proof(token, role, c, s):
    return hmac.new(token.encode(), f"{PROTOCOL}\n{role}\n{c}\n{s}".encode(), hashlib.sha256).hexdigest()


def line(sock, buf):
    while b"\n" not in buf[0]:
        chunk = sock.recv(65536)
        if not chunk:
            raise ConnectionError("closed")
        buf[0] += chunk
    first, _, rest = buf[0].partition(b"\n")
    buf[0] = rest
    return json.loads(first)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--record", required=True)
    ap.add_argument("--token-from")
    ap.add_argument("--token")
    ap.add_argument("--port-from")
    ap.add_argument("op")
    ap.add_argument("args", nargs="?", default="{}")
    a = ap.parse_args()
    record = json.load(open(a.record))
    token = a.token or (json.load(open(a.token_from))["token"] if a.token_from else record["token"])
    port = json.load(open(a.port_from))["port"] if a.port_from else record["port"]
    try:
        sock = socket.create_connection(("127.0.0.1", port), timeout=10)
    except OSError as e:
        print("NO-CONNECTION:", e)
        return 0
    buf = [b""]
    c = secrets.token_hex(16)
    sock.sendall((json.dumps({"type": "hello", "protocol": PROTOCOL, "nonce": c}) + "\n").encode())
    try:
        ch = line(sock, buf)
    except (ConnectionError, ValueError, OSError) as e:
        print("AUTH-FAILED: no challenge", e)
        return 0
    if ch.get("type") != "challenge":
        print("AUTH-FAILED:", json.dumps(ch))
        return 0
    server_ok = hmac.compare_digest(ch.get("proof", ""), proof(token, "server", c, ch["nonce"]))
    if not server_ok:
        # (a client must stop here; it still answers, to show the listener refuses a wrong proof too)
        print("SERVER-PROOF-MISMATCH", end=" ")
    sock.sendall((json.dumps({"type": "auth", "proof": proof(token, "client", c, ch["nonce"])}) + "\n").encode())
    try:
        ready = line(sock, buf)
    except (ConnectionError, ValueError, OSError) as e:
        print("AUTH-FAILED: no answer", e)
        return 0
    if ready.get("type") != "ready":
        print("AUTH-FAILED:", json.dumps(ready))
        return 0
    sock.sendall((json.dumps({"op": a.op, "args": json.loads(a.args)}) + "\n").encode())
    try:
        print(json.dumps(line(sock, buf)))
    except (ConnectionError, ValueError, OSError) as e:
        print("NO-ANSWER:", e)
    return 0


if __name__ == "__main__":
    sys.exit(main())
