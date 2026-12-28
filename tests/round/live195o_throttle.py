#!/usr/bin/env python3
"""Round 195o: a slow uplink between LYNX and a local relay (the heartbeat-under-a-burst row).
  live195o_throttle.py <listen port> <relay port> <bytes per second, client -> relay> <log>
Bytes from the client reach the relay at most at the given rate, in order (as a slow home upload does: a pong sent behind
a media burst waits behind it); the relay -> client direction is not slowed. Logs each connection's bytes and end."""
import asyncio, sys, time
lport, rport, rate, logf = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
def log(*a):
    with open(logf, "a") as f: print(f"{time.time():.3f}", *a, file=f, flush=True)
n = [0]
async def pipe(r, w, limit, name):
    total = 0; start = time.time()
    try:
        while True:
            b = await r.read(16384 if limit else 65536)
            if not b: break
            w.write(b); await w.drain(); total += len(b)
            if limit:
                ahead = total / limit - (time.time() - start)
                if ahead > 0: await asyncio.sleep(ahead)
    except Exception as e:
        log(name, "error", repr(e))
    log(name, "ended after", total, "bytes")
    try: w.close()
    except Exception: pass
async def handle(cr, cw):
    n[0] += 1; k = n[0]
    rr, rw = await asyncio.open_connection("127.0.0.1", rport)
    log(f"connection {k} opened")
    await asyncio.gather(pipe(cr, rw, rate, f"c{k} up"), pipe(rr, cw, 0, f"c{k} down"))
async def main():
    srv = await asyncio.start_server(handle, "127.0.0.1", lport)
    async with srv: await srv.serve_forever()
asyncio.run(main())
