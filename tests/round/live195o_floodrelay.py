#!/usr/bin/env python3
"""Round 195o: a fake LYNX SHARE relay that floods the WebSocket (the receive-buffer row; coordinator's must 3).
  live195o_floodrelay.py <port> <giant | fragments | pings> <log> [cap MiB = 1536]
POST /v1/rooms opens a room as the real relay answers it; the WebSocket upgrade is accepted, then the server sends without
end: "giant" one binary frame whose header says 1 GiB, "fragments" a binary message of 64 KiB pieces that never ends,
"pings" 125-byte pings without a pause (the client's pongs are counted: a client that answers every one queues them). It
stops after <cap> MiB (so a LYNX without a limit shows its growth without taking the machine) and logs what it did."""
import asyncio, base64, hashlib, json, sys, time
port, mode, logf = int(sys.argv[1]), sys.argv[2], sys.argv[3]
cap = int(sys.argv[4]) << 20 if len(sys.argv) > 4 else 1536 << 20
def log(*a):
    with open(logf, "a") as f: print(f"{time.time():.3f}", *a, file=f, flush=True)
async def handle(r, w):
    try:
        head = await r.readuntil(b"\r\n\r\n")
    except Exception:
        w.close(); return
    lines = head.decode("latin-1").split("\r\n"); method, path = lines[0].split()[:2]
    h = {l.split(":", 1)[0].strip().lower(): l.split(":", 1)[1].strip() for l in lines[1:] if ":" in l}
    if int(h.get("content-length", "0") or 0): await r.readexactly(int(h["content-length"]))
    log("request", method, path)
    if method == "POST" and path == "/v1/rooms":
        body = json.dumps({"ok": True, "room": "floodroomz", "token": "", "hostToken": "h" * 43, "ws": f"ws://127.0.0.1:{port}/v1/rooms/floodroomz/ws",
                           "subprotocol": "lynx-relay.v1"}).encode()
        w.write(b"HTTP/1.1 201 Created\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n" % len(body) + body)
        await w.drain(); w.close(); return
    if method == "DELETE":
        w.write(b"HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n"); await w.drain(); w.close(); return
    if "sec-websocket-key" not in h:
        w.write(b"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"); await w.drain(); w.close(); return
    accept = base64.b64encode(hashlib.sha1((h["sec-websocket-key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
    w.write(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n"
             "Sec-WebSocket-Protocol: lynx-relay.v1\r\n\r\n" % accept).encode())
    await w.drain()
    log("upgraded, flooding:", mode)
    sent = 0; chunk = bytes(65535) # (fits the 16-bit length of a 126 header)
    got = [0]
    async def reader():
        try:
            while True:
                b = await r.read(65536)
                if not b: log("client closed the connection; it had sent", got[0] >> 10, "KiB"); return
                got[0] += len(b)
                if b[0] & 0x0F == 8: log("client sent close", b[:8].hex())
        except Exception as e: log("read ended", repr(e))
    rt = asyncio.ensure_future(reader())
    try:
        ping = bytes([0x89, 125]) + bytes(125)
        if mode == "giant":
            w.write(bytes([0x82, 127]) + (1 << 30).to_bytes(8, "big"))
        elif mode == "pings":
            chunk = ping * 512
        else:
            w.write(bytes([0x02, 126]) + len(chunk).to_bytes(2, "big") + chunk)
        while sent < cap and not rt.done():
            if mode == "giant" or mode == "pings": w.write(chunk)
            else: w.write(bytes([0x00, 126]) + len(chunk).to_bytes(2, "big") + chunk)
            sent += len(chunk)
            await w.drain()
        log("stopped sending after", sent >> 20, "MiB", "(the client went away)" if rt.done() else "(cap)", "; the client sent", got[0] >> 10, "KiB")
        await asyncio.sleep(30)
    except Exception as e:
        log("send ended after", sent >> 20, "MiB:", repr(e))
    w.close()
async def main():
    srv = await asyncio.start_server(handle, "127.0.0.1", port)
    log("listening", port, mode)
    async with srv: await srv.serve_forever()
asyncio.run(main())
