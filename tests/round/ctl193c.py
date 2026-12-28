#!/usr/bin/env python3
"""ctl193c.py <connection.json> <operation> [JSON arguments]: one operation of LYNX's control API (docs/REMOTE_CONTROL.md),
its answer printed as one line of JSON. Round 193c: only to find where a control is (ui.find) and to open an editor; every
action a check judges is done with real input (xdotool)."""
import hashlib
import hmac
import json
import secrets
import socket
import sys

PROTOCOL = "lynx-control/1"
connection = json.load(open(sys.argv[1]))
sock = socket.create_connection(("127.0.0.1", int(connection["port"])), timeout=20)
stream = sock.makefile("rwb")


def send(value):
    stream.write((json.dumps(value) + "\n").encode())
    stream.flush()


def receive():
    return json.loads(stream.readline())


nonce = secrets.token_hex(16)
send({"type": "hello", "protocol": PROTOCOL, "nonce": nonce})
challenge = receive()
send({"type": "auth", "proof": hmac.new(connection["token"].encode(), f"{PROTOCOL}\nclient\n{nonce}\n{challenge['nonce']}".encode(),
                                        hashlib.sha256).hexdigest()})
receive()
send({"op": sys.argv[2], "args": json.loads(sys.argv[3]) if len(sys.argv) > 3 else {}})
print(json.dumps(receive()))
