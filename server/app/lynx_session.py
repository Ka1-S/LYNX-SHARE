"""LYNX SHARE session counter: the server side of the app's OPT-IN anonymous session counter (round 190xv).

The app (src/core/SessionCounter.h), only when its Settings switch is on (off by default), POSTs one body per ended
session to https://api.lynx-share.com/v1/session:

    {"schema":1,"version":"0.1.35","os":"windows","arch":"x86_64","ended":"clean","minutes":"5-30"}

This service checks that body field by field (exactly these six keys, closed lists of values, at most 256 bytes) and
adds 1 to the counter (UTC day, version, os, arch, ended, minutes) in one SQLite table. That is all it keeps:
- no request data: no address, no user agent, no headers, no time finer than the day;
- the rate limit uses lynx_common.client_key (a salted hash kept in memory only, never written, never next to a count);
- nothing is logged per request (aiohttp's access log is off; Caddy's access log has no addresses).

Read side: GET /v1/session/stats (JSON, the daily table) answers only requests that did NOT come through Caddy (no
X-Forwarded-For), i.e. from the VPS itself (`ssh lynx-vps curl -s 127.0.0.1:8083/v1/session/stats`). Caddy routes only
the exact path /v1/session to this service.

Runs on 127.0.0.1:8083 (LYNX_SESSION_PORT). LYNX SHARE (AGPL-3.0-or-later).
"""
from __future__ import annotations

import json
import os
import re
import sqlite3
import time

from aiohttp import web

from lynx_common import RateLimiter, client_key, env_int, env_str, errors_middleware, fail, json_response, setup_logging

log = setup_logging("lynx-session")

DATA_DIR = env_str("LYNX_DATA_DIR", "/var/lib/lynx")
DB_PATH = env_str("LYNX_SESSION_DB", os.path.join(DATA_DIR, "sessions", "counter.sqlite3"))
MAX_BODY = 256
PER_HOUR = env_int("LYNX_SESSION_PER_HOUR", 30)          # bodies per client address per hour (a few windows + retries)
DAY_CAP = env_int("LYNX_SESSION_DAY_CAP", 500000)        # all increments of one UTC day together
ROW_CAP = env_int("LYNX_SESSION_DAY_ROWS", 4000)         # distinct counter rows of one UTC day

KEYS = ("schema", "version", "os", "arch", "ended", "minutes")
OS = {"windows", "linux", "macos"}
ARCH = {"x86_64", "arm64"}
ENDED = {"clean", "crash", "hang", "unclean"}
MINUTES = {"0-5", "5-30", "30-120", "120+"}
VERSION_RE = re.compile(r"^(?:\d{1,4}(?:\.\d{1,4}){1,3}|other)$")

limiter = RateLimiter(PER_HOUR, 3600)
STARTED = time.time()


def check_body(raw: bytes) -> dict | None:
    """The six fields, or None. Anything else (another key, a type, a value outside the lists) is refused."""
    if len(raw) > MAX_BODY:
        return None
    try:
        body = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, ValueError):
        return None
    if not isinstance(body, dict) or tuple(sorted(body)) != tuple(sorted(KEYS)):
        return None
    if type(body["schema"]) is not int or body["schema"] != 1:
        return None
    if not all(isinstance(body[k], str) for k in KEYS[1:]):
        return None
    version = body["version"]
    if len(version) > 16 or not VERSION_RE.match(version):
        return None
    if body["os"] not in OS or body["arch"] not in ARCH or body["ended"] not in ENDED or body["minutes"] not in MINUTES:
        return None
    return body


def open_db(path: str = DB_PATH) -> sqlite3.Connection:
    os.makedirs(os.path.dirname(path), mode=0o700, exist_ok=True)
    db = sqlite3.connect(path, isolation_level=None)
    db.execute("PRAGMA journal_mode=WAL")
    db.execute("PRAGMA synchronous=NORMAL")
    db.execute("""CREATE TABLE IF NOT EXISTS counts (
                    day TEXT NOT NULL, version TEXT NOT NULL, os TEXT NOT NULL, arch TEXT NOT NULL,
                    ended TEXT NOT NULL, minutes TEXT NOT NULL, n INTEGER NOT NULL,
                    PRIMARY KEY (day, version, os, arch, ended, minutes)) WITHOUT ROWID""")
    return db


def utc_day() -> str:
    return time.strftime("%Y-%m-%d", time.gmtime())


def add(db: sqlite3.Connection, body: dict, day: str | None = None) -> bool:
    """+1 on the body's row of `day`; False when the day's caps are reached (nothing written)."""
    day = day or utc_day()
    total, rows = db.execute("SELECT COALESCE(SUM(n), 0), COUNT(*) FROM counts WHERE day = ?", (day,)).fetchone()
    if total >= DAY_CAP:
        return False
    key = (day, body["version"], body["os"], body["arch"], body["ended"], body["minutes"])
    exists = db.execute("SELECT 1 FROM counts WHERE day=? AND version=? AND os=? AND arch=? AND ended=? AND minutes=?", key).fetchone()
    if not exists and rows >= ROW_CAP:
        return False
    db.execute("INSERT INTO counts VALUES (?, ?, ?, ?, ?, ?, 1) "
               "ON CONFLICT (day, version, os, arch, ended, minutes) DO UPDATE SET n = n + 1", key)
    return True


async def health(request: web.Request) -> web.Response:
    return json_response(200, {"ok": True, "service": "lynx-session", "uptime": int(time.time() - STARTED)})


async def post_session(request: web.Request) -> web.Response:
    if request.content_length is not None and request.content_length > MAX_BODY:
        return fail(413, "too large")
    if not limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "3600"})
    raw = await request.content.read(MAX_BODY + 1)
    body = check_body(raw)
    if body is None:
        return fail(400, "bad body")
    if not add(request.app["db"], body):
        return fail(503, "full for today")
    return json_response(200, {"ok": True})


async def stats(request: web.Request) -> web.Response:
    # only on the VPS itself: every request through Caddy carries X-Forwarded-For
    if "X-Forwarded-For" in request.headers or request.remote not in ("127.0.0.1", "::1"):
        return fail(404, "not found")
    try:
        days = max(1, min(366, int(request.query.get("days", "30"))))
    except ValueError:
        days = 30
    since = time.strftime("%Y-%m-%d", time.gmtime(time.time() - (days - 1) * 86400))
    rows = request.app["db"].execute(
        "SELECT day, version, os, arch, ended, minutes, n FROM counts WHERE day >= ? ORDER BY day, version, os, arch, ended, minutes",
        (since,)).fetchall()
    return json_response(200, {"ok": True, "columns": ["day", "version", "os", "arch", "ended", "minutes", "n"], "rows": rows})


def make_app(db_path: str = DB_PATH) -> web.Application:
    app = web.Application(middlewares=[errors_middleware], client_max_size=1024)
    app["db"] = open_db(db_path)
    app.router.add_get("/health", health)
    app.router.add_post("/v1/session", post_session)
    app.router.add_get("/v1/session/stats", stats)

    async def close(app_: web.Application) -> None:
        app_["db"].close()

    app.on_cleanup.append(close)
    return app


if __name__ == "__main__":
    web.run_app(make_app(), host=env_str("LYNX_SESSION_HOST", "127.0.0.1"), port=env_int("LYNX_SESSION_PORT", 8083),
                access_log=None, print=None)
