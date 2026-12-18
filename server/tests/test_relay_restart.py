"""Round 191d (NOTES-SWEEP B27): how long the relay takes to stop on SIGTERM with peers in a room.

    python3 server/tests/test_relay_restart.py [max_seconds]   (needs aiohttp; starts its own relay on a free port)
    python3 -m unittest discover -s server/tests -p 'test_*.py'   (CI: tests.yml; skipped without aiohttp)

Two peers join one room: one well-behaved aiohttp client (answers the close frame) and one silent peer that finished the
WebSocket handshake and then never reads or answers (a stuck client, a dead NAT path). The relay gets SIGTERM; it must
tell both (4004 to the good one), keep the room in its state file, and exit within max_seconds (default 6). Exit 0 = pass.
"""
from __future__ import annotations

import asyncio
import base64
import json
import os
import signal
import socket
import subprocess
import sys
import tempfile
import time

try:
    import aiohttp
except ImportError:  # (the unittest run skips)
    aiohttp = None
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
RELAY = os.path.join(HERE, "..", "app", "lynx_relay.py")
LIMIT = float(sys.argv[1]) if __name__ == "__main__" and len(sys.argv) > 1 else 6.0


def free_port() -> int:
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


async def main() -> int:
    port = free_port()
    state = os.path.join(tempfile.mkdtemp(prefix="relay191d-"), "relay-restart.json")
    env = dict(os.environ, LYNX_RELAY_PORT=str(port), LYNX_RELAY_HOST="127.0.0.1", LYNX_RELAY_STATE=state)
    proc = subprocess.Popen([sys.executable, RELAY], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    base = f"http://127.0.0.1:{port}"
    ok = True
    try:
        async with aiohttp.ClientSession() as http:
            t_start = time.monotonic()
            for _ in range(400):
                try:
                    async with http.get(base + "/health") as r:
                        if r.status == 200:
                            break
                except aiohttp.ClientError:
                    await asyncio.sleep(0.05)
            print(f"info the relay answered /health {time.monotonic() - t_start:.1f} s after it was started")
            async with http.post(base + "/v1/rooms", json={}) as r:
                room = await r.json()
            rid, token, proto = room["room"], room["token"], room["subprotocol"]
            good = await http.ws_connect(f"{base}/v1/rooms/{rid}/ws", protocols=(proto,),
                                         headers={"Authorization": "Bearer " + token}, autoclose=True)
            hello = await good.receive_json()
            ok &= hello.get("type") == "welcome"
            # the silent peer: a raw handshake, then nothing
            raw = socket.create_connection(("127.0.0.1", port))
            key = base64.b64encode(os.urandom(16)).decode()
            raw.sendall((f"GET /v1/rooms/{rid}/ws HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\n"
                         f"Connection: Upgrade\r\nSec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n"
                         f"Sec-WebSocket-Protocol: {proto}\r\nAuthorization: Bearer {token}\r\n\r\n").encode())
            raw.settimeout(5)
            head = raw.recv(4096)
            ok &= head.startswith(b"HTTP/1.1 101")
            await asyncio.sleep(0.3)
            t0 = time.monotonic()
            proc.send_signal(signal.SIGTERM)
            told = False
            while True:  # (the silent peer's "join" comes first)
                msg = await good.receive(timeout=LIMIT + 5)
                if msg.type in (aiohttp.WSMsgType.CLOSE, aiohttp.WSMsgType.CLOSING, aiohttp.WSMsgType.CLOSED):
                    told = good.close_code == 4004 or msg.data == 4004
                    break
                if msg.type == aiohttp.WSMsgType.ERROR:
                    break
            print(("ok   " if told else "FAIL ") + f"the good peer was told the relay restarts (close {good.close_code or msg.data})")
            ok &= told
            while proc.poll() is None and time.monotonic() - t0 < LIMIT + 60:
                await asyncio.sleep(0.05)
            took = time.monotonic() - t0
            exited = proc.poll() is not None
            print(("ok   " if exited and took <= LIMIT else "FAIL ") + f"relay exited {took:.1f} s after SIGTERM (limit {LIMIT:.0f} s)")
            ok &= exited and took <= LIMIT
            kept = os.path.exists(state) and rid in json.load(open(state)).get("rooms", {}) if os.path.exists(state) else False
            if not kept and os.path.exists(state):
                kept = rid in open(state).read()
            print(("ok   " if kept else "FAIL ") + "the room is kept in the state file")
            ok &= kept
            raw.close()
            await good.close()
    finally:
        if proc.poll() is None:
            proc.kill()
        proc.wait()
    print("result=" + ("OK" if ok else "FAIL"))
    return 0 if ok else 1


@unittest.skipIf(aiohttp is None, "needs aiohttp")
class RelayRestartTime(unittest.TestCase):
    def test_sigterm_with_a_good_and_a_silent_peer(self) -> None:
        self.assertEqual(asyncio.run(main()), 0)


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
