"""LYNX SHARE relay service: Online Sessions P2/P4 WebSocket relay skeleton (rooms of up to 4 peers).

Runs on 127.0.0.1:8082 behind Caddy (relay.lynx-share.com). The relay only forwards frames: it never reads them.
LYNX encrypts every session frame end to end (docs/design/ONLINE_SESSIONS.md §6.4), so the relay sees opaque bytes.
Protocol reference: docs/design/SHARE_API.md ("Relay").
LYNX SHARE (AGPL-3.0-or-later).
"""
from __future__ import annotations

import asyncio
import json
import os
import re
import time

from aiohttp import WSMsgType, web

from lynx_common import (VERSION, RateLimiter, bearer, client_key, env_int, env_str, errors_middleware, fail,
                         json_response, random_id, random_token, setup_logging, token_hash, token_matches)

log = setup_logging("lynx-relay")

MAX_PEERS = env_int("LYNX_RELAY_MAX_PEERS", 4)
MAX_ROOMS = env_int("LYNX_RELAY_MAX_ROOMS", 200)
ROOM_HOURS = env_int("LYNX_RELAY_ROOM_HOURS", 12)          # a room lives this long after its last connection
MAX_FRAME = env_int("LYNX_RELAY_MAX_FRAME", 1024 * 1024)   # bytes per WebSocket message
PEER_BYTES_PER_SEC = env_int("LYNX_RELAY_PEER_BPS", 4 * 1024 * 1024)
ROOMS_PER_HOUR = env_int("LYNX_RELAY_ROOMS_PER_HOUR", 10)
# Abuse limits (round 190ah): the relay is free and blind, so nobody may fill the server or use it as a tunnel.
# LYNX itself stops a session's audio files at 8 GiB (docs/design/ONLINE_SESSIONS.md §8.4), below the room's limit.
ROOM_BYTES = env_int("LYNX_RELAY_ROOM_BYTES", 12 * 1024 ** 3)              # bytes one room may relay in all
CLIENT_BYTES_DAY = env_int("LYNX_RELAY_CLIENT_BYTES_DAY", 32 * 1024 ** 3)  # bytes one client may send per 24 h
ROOMS_PER_CLIENT = env_int("LYNX_RELAY_ROOMS_PER_CLIENT", 8)               # rooms one client may have open at once
ROOM_MAX_HOURS = env_int("LYNX_RELAY_ROOM_MAX_HOURS", 72)                  # a room's whole life, even when busy
ROOM_IDLE_HOURS = env_int("LYNX_RELAY_ROOM_IDLE_HOURS", 12)                # connected, but no frame for this long
MAX_TEXT = 4096                                                            # bytes per control (text) message
CLOSE_LIMIT = 4001                                                         # WebSocket close code: a limit was reached
CLOSE_SLOW = 4002                                                          # WebSocket close code: the peer reads too slowly
# Round 190oh: what may wait for one peer that reads slowly before it is closed (it reconnects and resumes). Every
# peer has its own outbox, so a slow reader never holds up what its sender sends to the others.
PEER_QUEUE_BYTES = env_int("LYNX_RELAY_PEER_QUEUE", 16 * 1024 * 1024)
CLOSE_REMOVED = 4003                                                       # WebSocket close code: the host removed this peer
# Round 190xf: the relay restarts (a deploy, an update): every room is kept and the peers are closed with this code, so
# LYNX connects again by itself (with back-off) and the session goes on. Before, a restart sent 4000 like a room the host
# closed, and guests were told "the host ended the live session".
CLOSE_RESTART = 4004
# Where the rooms wait while the relay restarts: written once at shutdown, read and deleted at start ("" = rooms are not
# kept). Only what the relay already holds in memory goes there: room ids, SHA-256 hashes of the tokens, times, byte
# counts and the salted client keys of the limits and bans (never an address, never a frame).
STATE_FILE = env_str("LYNX_RELAY_STATE", os.path.join(env_str("LYNX_DATA_DIR", ""), "relay-restart.json") if env_str("LYNX_DATA_DIR", "") else "")
ROOM_ID = re.compile(r"^[a-z2-7]{10}$")
MAX_BANS = 64                                                              # removed clients remembered per room
SUBPROTOCOL = "lynx-relay.v1"
# A room token the host chose (LYNX derives it from the invite code, so a guest who has the code can connect without the
# server ever handing the token out). Only its SHA-256 is kept, like every token here.
CHOSEN_TOKEN = re.compile(r"^[A-Za-z0-9_-]{43,128}$")

STARTED = time.time()
room_limiter = RateLimiter(ROOMS_PER_HOUR, 3600)
connect_limiter = RateLimiter(60, 60)
frames_total = 0
bytes_total = 0
limits_hit = 0
rooms_restored = 0      # rooms read back after the last restart
rooms_reregistered = 0  # rooms a host registered again after the relay lost them (a crash: nothing was saved)


class DayBudget:
    """Bytes per client key in a 24 h window that starts with the client's first frame. In memory (one process)."""

    def __init__(self, limit: int, window: float = 86400.0):
        self.limit, self.window = int(limit), float(window)
        self.used: dict[str, tuple[float, int]] = {}

    def spend(self, key: str, size: int) -> bool:
        now = time.monotonic()
        start, used = self.used.get(key, (now, 0))
        if now - start >= self.window:
            start, used = now, 0
        used += size
        self.used[key] = (start, used)
        return used <= self.limit

    def sweep(self) -> None:
        now = time.monotonic()
        for key in [k for k, (start, _) in self.used.items() if now - start >= self.window]:
            del self.used[key]


client_budget = DayBudget(CLIENT_BYTES_DAY)


class Room:
    def __init__(self, rid: str, token: str, host_token: str, creator: str = ""):
        self.id = rid
        self.token_hash = token_hash(token)
        self.host_hash = token_hash(host_token)
        self.peers: dict[int, web.WebSocketResponse] = {}
        self.created = time.time()
        self.touched = self.created
        self.creator = creator         # the salted client key (rate limits only; never logged)
        self.bytes = 0                 # relayed so far
        self.last_frame = self.created
        self.outboxes: dict[int, Outbox] = {}  # round 190oh: one per connected peer
        # round 190on: the host can remove a peer (kick). Each connection's salted client key is kept (in memory, never
        # logged) so that a removed peer cannot come back into this room from the same address with the old code.
        self.peer_keys: dict[int, str] = {}
        self.banned: set[str] = set()
        self.closing: set[asyncio.Task] = set()   # (kicks under way: kept so the tasks are not collected early)

    def over_limit(self, now: float) -> str:
        """Why this room must close now ("" = it may go on)."""
        if self.bytes > ROOM_BYTES:
            return "traffic limit"
        if now - self.created > ROOM_MAX_HOURS * 3600:
            return "open too long"
        if self.peers and now - self.last_frame > ROOM_IDLE_HOURS * 3600:
            return "idle too long"
        return ""

    def expires(self) -> float:
        return self.touched + ROOM_HOURS * 3600

    def free_slot(self) -> int | None:
        for n in range(1, MAX_PEERS + 1):
            if n not in self.peers:
                return n
        return None


rooms: dict[str, Room] = {}


class Outbox:
    """Round 190oh: what goes to one peer, in order, written by a task of its own. Before this the relay forwarded each
    frame with `await peer.send_bytes(...)` inside the sender's read loop, so one peer that read slowly held up
    everything its sender sent to everyone else (a 128 KiB/s reader delayed edits to another peer by 4.5 s median,
    12 s at worst). Now `put` never waits; a peer with more than PEER_QUEUE_BYTES waiting is closed (CLOSE_SLOW)."""

    def __init__(self, ws: web.WebSocketResponse, limit: int | None = None):
        self.ws = ws
        self.limit = PEER_QUEUE_BYTES if limit is None else limit
        self.queue: asyncio.Queue = asyncio.Queue()
        self.waiting = 0               # bytes queued and not yet written
        self.closed_slow = False
        self.task = asyncio.create_task(self.run())

    def put(self, item: bytes | str) -> bool:
        """Queues a frame (bytes) or a control message (str); False when the peer is gone or was too slow."""
        if self.closed_slow or self.ws.closed:
            return False
        self.waiting += len(item)
        if self.waiting > self.limit:
            self.closed_slow = True
            log.warning("a peer read too slowly (%d bytes waiting): closed", self.waiting)
            asyncio.create_task(self.ws.close(code=CLOSE_SLOW, message=b"too slow"))
            return False
        self.queue.put_nowait(item)
        return True

    async def run(self) -> None:
        try:
            while True:
                item = await self.queue.get()
                if item is None:
                    return
                self.waiting -= len(item)
                if self.ws.closed:
                    continue
                if isinstance(item, str):
                    await self.ws.send_str(item)
                else:
                    await self.ws.send_bytes(item)
        except (ConnectionError, RuntimeError, asyncio.CancelledError):
            return

    async def finish(self) -> None:
        self.queue.put_nowait(None)
        self.task.cancel()
        try:
            await self.task
        except asyncio.CancelledError:
            pass


def room_token_from(request: web.Request) -> str:
    """Native clients send Authorization: Bearer <token>; browsers cannot, so the token may also come as a second
    WebSocket subprotocol "token.<token>" (never in the URL, which ends up in logs)."""
    tok = bearer(request)
    if tok:
        return tok
    for p in request.headers.get("Sec-WebSocket-Protocol", "").split(","):
        p = p.strip()
        if p.startswith("token."):
            return p[6:]
    return ""


async def health(request: web.Request) -> web.Response:
    return json_response(200, {
        "ok": True, "service": "lynx-relay", "api": VERSION, "uptime": int(time.time() - STARTED),
        "rooms": len(rooms), "peers": sum(len(r.peers) for r in rooms.values()), "maxPeers": MAX_PEERS,
        "frames": frames_total, "bytes": bytes_total, "limitsHit": limits_hit,
        "restored": rooms_restored, "reregistered": rooms_reregistered, "keepsRooms": bool(STATE_FILE),
        "limits": {"frame": MAX_FRAME, "roomBytes": ROOM_BYTES, "clientBytesDay": CLIENT_BYTES_DAY,
                   "roomsPerClient": ROOMS_PER_CLIENT, "roomHours": ROOM_MAX_HOURS, "idleHours": ROOM_IDLE_HOURS},
    })


async def create_room(request: web.Request) -> web.Response:
    creator = client_key(request)
    if not room_limiter.allow(creator):
        return fail(429, "too many rooms, try again later", {"Retry-After": "600"})
    if sum(1 for r in rooms.values() if r.creator == creator) >= ROOMS_PER_CLIENT:
        return fail(429, "too many rooms open from this connection, close one first", {"Retry-After": "600"})
    if len(rooms) >= MAX_ROOMS:
        return fail(503, "relay is full, try again later", {"Retry-After": "300"})
    # optional body {"token": "<43..128 url-safe chars>"}: the room token the host chose (SHARE_API.md §3.1)
    chosen = ""
    again, again_host = "", ""
    if request.can_read_body:
        try:
            body = await request.json()
        except ValueError:
            return fail(400, "the body must be JSON")
        if not isinstance(body, dict):
            return fail(400, "the body must be a JSON object")
        chosen = body.get("token") or ""
        if chosen and (not isinstance(chosen, str) or not CHOSEN_TOKEN.match(chosen)):
            return fail(400, "token: 43 to 128 characters A-Z a-z 0-9 _ -")
        # round 190xf: {"room": id, "hostToken": …} registers a room again that this relay lost (it crashed, so nothing
        # was kept): the host of a live session goes on under the same id, so its guests' invite code still works
        again, again_host = body.get("room") or "", body.get("hostToken") or ""
        if again or again_host:
            if not isinstance(again, str) or not ROOM_ID.match(again):
                return fail(400, "room: 10 characters a-z 2-7")
            if not isinstance(again_host, str) or not CHOSEN_TOKEN.match(again_host) or not chosen:
                return fail(400, "registering a room again needs its token and hostToken")
    # Body reads yield to other creates: reserve capacity only after the last await.
    if again:
        global rooms_reregistered
        known = rooms.get(again)
        if known is not None:
            # (the room is still here: its host may set the token it has now, e.g. after an invite code change)
            if not token_matches(again_host, known.host_hash):
                return fail(409, "that room exists")
            known.token_hash = token_hash(chosen)
            known.touched = time.time()
            return json_response(200, {"ok": True, "room": again, "token": "", "hostToken": "", "again": True,
                                       "maxPeers": MAX_PEERS, "expires": int(known.expires()), "subprotocol": SUBPROTOCOL})
        if len(rooms) >= MAX_ROOMS:
            return fail(503, "relay is full, try again later", {"Retry-After": "300"})
        room = Room(again, chosen, again_host, creator)
        rooms[again] = room
        rooms_reregistered += 1
        log.info("room %s… registered again by its host (%d rooms)", again[:4], len(rooms))
        return json_response(201, {"ok": True, "room": again, "token": "", "hostToken": "", "again": True,
                                   "maxPeers": MAX_PEERS, "expires": int(room.expires()), "subprotocol": SUBPROTOCOL})
    if len(rooms) >= MAX_ROOMS:
        return fail(503, "relay is full, try again later", {"Retry-After": "300"})
    rid = random_id(7)[:10]
    while rid in rooms:
        rid = random_id(7)[:10]
    token, host_token = chosen or random_token(), random_token()
    room = Room(rid, token, host_token, creator)
    rooms[rid] = room
    log.info("room created %s… (%d rooms)", rid[:4], len(rooms))
    base = env_str("LYNX_RELAY_PUBLIC_URL", "wss://relay.lynx-share.com").rstrip("/")
    return json_response(201, {"ok": True, "room": rid, "token": "" if chosen else token, "hostToken": host_token,
                               "maxPeers": MAX_PEERS, "expires": int(room.expires()),
                               "ws": f"{base}/v1/rooms/{rid}/ws", "subprotocol": SUBPROTOCOL})


async def close_room(request: web.Request) -> web.Response:
    room = rooms.get(request.match_info["room"])
    if not room:
        return fail(404, "no such room")
    if not token_matches(bearer(request), room.host_hash):
        return fail(401, "missing or wrong host token")
    await drop_room(room, "closed by host")
    return web.Response(status=204)


async def kick(request: web.Request) -> web.Response:
    """Round 190on: the host removes a peer. Body {"peer": n, "ban": true, "token": "<new room token>"}: the peer's
    socket is closed with 4003 (its slot is free at once); "ban" (default true) keeps its client address out of this
    room; "token" replaces the room token for new connections (the peers already connected stay: the invite code
    changed for new joins only). Every field but "peer" is optional; "peer" 0 with a token only changes the token."""
    room = rooms.get(request.match_info["room"])
    if not room:
        return fail(404, "no such room")
    if not token_matches(bearer(request), room.host_hash):
        return fail(401, "missing or wrong host token")
    try:
        body = await request.json()
    except ValueError:
        return fail(400, "the body must be JSON")
    if not isinstance(body, dict):
        return fail(400, "the body must be a JSON object")
    peer = body.get("peer", 0)
    if not isinstance(peer, int) or isinstance(peer, bool) or peer < 0 or peer > MAX_PEERS:
        return fail(400, f"peer: 0 to {MAX_PEERS}")
    ban = body.get("ban", True)
    if not isinstance(ban, bool):
        return fail(400, "ban: true or false")
    new_token = body.get("token") or ""
    if new_token and (not isinstance(new_token, str) or not CHOSEN_TOKEN.match(new_token)):
        return fail(400, "token: 43 to 128 characters A-Z a-z 0-9 _ -")
    # (the body read may have yielded: the room may be gone)
    if rooms.get(room.id) is not room:
        return fail(404, "no such room")
    removed = False
    if peer:
        key = room.peer_keys.get(peer)
        # (never the host's own address: a guest on the host's network would lock the host out of its room)
        if ban and key and key != client_key(request) and len(room.banned) < MAX_BANS:
            room.banned.add(key)
        ws = room.peers.get(peer)
        if ws is not None and not ws.closed:
            removed = True
            # (the close handshake waits for the peer: the host gets its answer at once; the slot is freed when the
            # peer's connection ends, at the latest after aiohttp's close timeout)
            task = asyncio.create_task(ws.close(code=CLOSE_REMOVED, message=b"removed by host"))
            room.closing.add(task)
            task.add_done_callback(room.closing.discard)
    if new_token:
        room.token_hash = token_hash(new_token)
    log.info("room %s…: host removed peer %d%s%s", room.id[:4], peer, " (banned)" if ban and peer else "",
             ", new token" if new_token else "")
    return json_response(200, {"ok": True, "removed": removed, "peers": sorted(room.peers)})


async def drop_room(room: Room, reason: str, code: int = 4000) -> None:
    rooms.pop(room.id, None)
    for ws in list(room.peers.values()):
        await ws.close(code=code, message=reason.encode()[:120])
    room.peers.clear()


async def close_for_limit(room: Room, reason: str) -> None:
    global limits_hit
    limits_hit += 1
    log.warning("room %s…: closed, %s (%d bytes relayed)", room.id[:4], reason, room.bytes)
    await drop_room(room, reason, CLOSE_LIMIT)


async def send_json(ws: web.WebSocketResponse, msg: dict, room: Room | None = None, slot: int | None = None) -> None:
    text = json.dumps(msg, separators=(",", ":"))
    box = room.outboxes.get(slot) if room is not None and slot is not None else None
    if box is not None and box.ws is ws:
        box.put(text)  # (in order with the frames already waiting for that peer)
    elif not ws.closed:
        await ws.send_str(text)


async def broadcast(room: Room, msg: dict, skip: int | None = None) -> None:
    for n, ws in list(room.peers.items()):
        if n != skip:
            await send_json(ws, msg, room, n)


async def connect(request: web.Request) -> web.StreamResponse:
    if not connect_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    room = rooms.get(request.match_info["room"])
    if not room:
        return fail(404, "no such room")
    if not token_matches(room_token_from(request), room.token_hash):
        return fail(401, "missing or wrong room token")
    if client_key(request) in room.banned:  # round 190on: removed by the host
        return fail(403, "the host removed you from this session")
    slot = room.free_slot()
    if slot is None:
        return fail(409, f"room is full ({MAX_PEERS} peers)")

    ws = web.WebSocketResponse(protocols=(SUBPROTOCOL,), heartbeat=25, max_msg_size=MAX_FRAME)
    await ws.prepare(request)
    room.peers[slot] = ws
    room.outboxes[slot] = box = Outbox(ws)
    room.peer_keys[slot] = client_key(request)
    room.touched = time.time()
    await send_json(ws, {"type": "welcome", "peer": slot, "peers": sorted(room.peers), "maxPeers": MAX_PEERS}, room, slot)
    await broadcast(room, {"type": "join", "peer": slot}, skip=slot)
    log.info("room %s…: peer %d joined (%d/%d)", room.id[:4], slot, len(room.peers), MAX_PEERS)

    global frames_total, bytes_total, limits_hit
    sender = client_key(request)
    budget, last = float(PEER_BYTES_PER_SEC), time.monotonic()
    try:
        async for msg in ws:
            if msg.type == WSMsgType.BINARY:
                data: bytes = msg.data
                now = time.monotonic()
                budget = min(PEER_BYTES_PER_SEC, budget + (now - last) * PEER_BYTES_PER_SEC)
                last = now
                budget -= len(data)
                if budget < 0:  # over the rate: wait instead of dropping (the stream is reliable)
                    await asyncio.sleep(-budget / PEER_BYTES_PER_SEC)
                if len(data) < 1:
                    continue
                # the limits (round 190ah): what one client sends in a day, what one room relays in all
                if not client_budget.spend(sender, len(data)):
                    limits_hit += 1
                    log.warning("room %s…: peer %d is over the daily traffic limit", room.id[:4], slot)
                    await ws.close(code=CLOSE_LIMIT, message=b"daily traffic limit")
                    break
                room.bytes += len(data)
                room.last_frame = time.time()
                bytes_total += len(data)
                if room.bytes > ROOM_BYTES:
                    await close_for_limit(room, "traffic limit")
                    break
                dest = data[0]
                frames_total += 1
                out = bytes([slot]) + data[1:]
                targets = [n for n in room.peers if n != slot] if dest == 0 else [dest]
                for n in targets:  # (round 190oh: never waits for a slow reader)
                    target = room.outboxes.get(n)
                    if target is not None:
                        target.put(out)
            elif msg.type == WSMsgType.TEXT:
                if len(msg.data) > MAX_TEXT:
                    await send_json(ws, {"type": "error", "error": "control message too long"}, room, slot)
                    continue
                try:
                    ctl = json.loads(msg.data)
                except ValueError:
                    ctl = {}
                if ctl.get("type") == "ping":
                    await send_json(ws, {"type": "pong", "t": ctl.get("t")}, room, slot)
                elif ctl.get("type") == "peers":
                    await send_json(ws, {"type": "peers", "peers": sorted(room.peers)}, room, slot)
                else:
                    await send_json(ws, {"type": "error", "error": "unknown control message"}, room, slot)
            elif msg.type == WSMsgType.ERROR:
                break
    finally:
        if room.peers.get(slot) is ws:
            del room.peers[slot]
            room.peer_keys.pop(slot, None)
        if room.outboxes.get(slot) is box:
            del room.outboxes[slot]
        await box.finish()
        room.touched = time.time()
        await broadcast(room, {"type": "leave", "peer": slot})
        log.info("room %s…: peer %d left (%d/%d)", room.id[:4], slot, len(room.peers), MAX_PEERS)
    return ws


async def index(request: web.Request) -> web.Response:
    return json_response(200, {"ok": True, "service": "lynx-relay", "api": VERSION,
                               "docs": "https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/design/SHARE_API.md"})


async def gc_loop(app: web.Application) -> None:
    while True:
        await asyncio.sleep(300)
        now = time.time()
        await sweep(now)


async def sweep(now: float) -> None:
    """Forgets empty rooms nobody came back to and closes the ones over a limit (too old, connected but silent)."""
    for room in list(rooms.values()):
        if not room.peers and now >= room.expires():
            rooms.pop(room.id, None)
            log.info("room %s… expired", room.id[:4])
        elif reason := room.over_limit(now):
            await close_for_limit(room, reason)
    client_budget.sweep()


def room_state(room: Room) -> dict:
    return {"id": room.id, "token": room.token_hash, "host": room.host_hash, "created": room.created,
            "touched": room.touched, "lastFrame": room.last_frame, "bytes": room.bytes, "creator": room.creator,
            "banned": sorted(room.banned)}


def save_rooms(path: str = "") -> int:
    """Round 190xf: writes every room to the state file (at shutdown); returns how many."""
    path = path or STATE_FILE
    if not path:
        return 0
    data = {"version": 1, "saved": time.time(), "rooms": [room_state(r) for r in rooms.values()]}
    tmp = path + ".tmp"
    fd = os.open(tmp, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        json.dump(data, f, separators=(",", ":"))
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)
    return len(data["rooms"])


def load_rooms(path: str = "", now: float | None = None) -> int:
    """Round 190xf: the rooms kept over a restart come back (then the file goes); returns how many. A room that expired
    or went over a limit meanwhile, or a damaged entry, is left out."""
    global rooms_restored
    path = path or STATE_FILE
    if not path or not os.path.exists(path):
        return 0
    now = time.time() if now is None else now
    try:
        with open(path) as f:
            data = json.load(f)
        entries = data.get("rooms", []) if isinstance(data, dict) and data.get("version") == 1 else []
    except (OSError, ValueError):
        entries = []
    count = 0
    for e in entries[:MAX_ROOMS]:
        try:
            rid = e["id"]
            if not isinstance(rid, str) or not ROOM_ID.match(rid) or rid in rooms:
                continue
            room = Room(rid, "", "", str(e.get("creator", "")))
            room.token_hash, room.host_hash = str(e["token"]), str(e["host"])
            if not re.fullmatch(r"[0-9a-f]{64}", room.token_hash) or not re.fullmatch(r"[0-9a-f]{64}", room.host_hash):
                continue
            room.created, room.touched = float(e["created"]), float(e["touched"])
            room.last_frame, room.bytes = float(e.get("lastFrame", room.touched)), int(e.get("bytes", 0))
            room.banned = set(str(b) for b in e.get("banned", [])[:MAX_BANS])
        except (KeyError, TypeError, ValueError):
            continue
        if now >= room.expires() or room.over_limit(now):
            continue
        rooms[rid] = room
        count += 1
    try:
        os.remove(path)
    except OSError:
        pass
    rooms_restored = count
    if count:
        log.info("%d rooms kept over the restart", count)
    return count


async def on_startup(app: web.Application) -> None:
    load_rooms()
    app["gc"] = asyncio.create_task(gc_loop(app))


async def close_for_restart() -> None:
    """Round 190xf: every peer is told the relay restarts (4004); the rooms stay (saved first when STATE_FILE is set)."""
    try:
        kept = save_rooms()
    except OSError as e:
        kept = 0
        log.warning("could not keep the rooms over the restart: %s", e)
    sockets = [ws for room in rooms.values() for ws in room.peers.values() if not ws.closed]
    log.info("restarting: %d rooms kept, %d peers told", kept, len(sockets))
    await asyncio.gather(*(ws.close(code=CLOSE_RESTART, message=b"relay restarting") for ws in sockets), return_exceptions=True)


async def on_shutdown(app: web.Application) -> None:
    await close_for_restart()
    app["gc"].cancel()


def make_app() -> web.Application:
    app = web.Application(middlewares=[errors_middleware], client_max_size=16 * 1024)
    app.router.add_get("/", index)
    app.router.add_get("/health", health)
    app.router.add_post("/v1/rooms", create_room)
    app.router.add_delete("/v1/rooms/{room}", close_room)
    app.router.add_post("/v1/rooms/{room}/kick", kick)
    app.router.add_get("/v1/rooms/{room}/ws", connect)
    app.on_startup.append(on_startup)
    app.on_shutdown.append(on_shutdown)
    return app


if __name__ == "__main__":
    # round 191d (NOTES-SWEEP B27): aiohttp waits up to 60 s by default for open handlers at shutdown; every peer has been
    # told "relay restarting" (4004) by then and comes back on its own, so a stuck handler (a peer that never answers the
    # close, a slow writer) may hold a restart for at most 3 s (server/tests/test_relay_restart.py)
    web.run_app(make_app(), host=env_str("LYNX_RELAY_HOST", "127.0.0.1"), port=env_int("LYNX_RELAY_PORT", 8082),
                access_log=None, shutdown_timeout=env_int("LYNX_RELAY_SHUTDOWN_S", 3))
