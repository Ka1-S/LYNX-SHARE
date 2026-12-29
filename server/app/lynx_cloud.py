"""LYNX SHARE cloud copies (round 197c): opt-in, temporary, end-to-end encrypted copies of .lynx project files.

Part of lynx-api (lynx_api.py registers the routes under /v1/cloud). What the app sends and why: docs/design/SHARE_API.md
§ Cloud copies and PRIVACY.md § Cloud copies. LYNX SHARE (AGPL-3.0-or-later).

What this service can see: an account id (128 random-looking bits the app derives from the user's recovery code), the
SHA-256 of the account's token, and per copy a project id, a copy id, the sizes and times, and two opaque sealed blobs
(the copy and its small description). The key that opens them never leaves the user's computer; names, paths and
contents are inside the blobs. Clients are told apart for rate limits only by lynx_common.client_key (a salted hash kept
in memory). Nothing about contents is logged.

Storage: $LYNX_DATA_DIR/cloud/<account[:2]>/<account>/account.json and <project>/<copy>.blob + <copy>.json (700 / 600).

Load estimate (2 vCPU, 7.7 GB RAM, 96 GB disk): uploads are streamed to disk in 1 MiB pieces (never held whole in RAM)
and cost one write each; listing reads one small JSON per copy. 1,000 active users x 10 saves a day x 1 MB = 10 GB a day
in, ~0.12 MB/s on average. Storage at worst is quota x accounts, so LYNX_CLOUD_TOTAL_BYTES (40 GiB) is the ceiling: ~200
accounts filling their 200 MB, or thousands at the usual 1-5 MB; the 80 % disk guard is the hard stop before that.
"""
from __future__ import annotations

import asyncio
import base64
import binascii
import json
import os
import re
import shutil
import time

from aiohttp import web

from lynx_common import (RateLimiter, bearer, client_key, env_int, env_str, fail, json_response, token_hash, token_matches)

MiB = 1024 ** 2
GiB = 1024 ** 3
DAY = 86400

QUOTA = env_int("LYNX_CLOUD_QUOTA_BYTES", 200 * MiB)          # per account, all its copies together
MAX_COPY = env_int("LYNX_CLOUD_MAX_COPY_BYTES", 32 * MiB)      # one sealed copy
TOTAL_CAP = env_int("LYNX_CLOUD_TOTAL_BYTES", 40 * GiB)        # every account together
KEEP_DAYS = env_int("LYNX_CLOUD_KEEP_DAYS", 14)                # a copy is deleted this long after its upload
KEEP_PER_PROJECT = env_int("LYNX_CLOUD_KEEP_PER_PROJECT", 10)  # the newest copies of one project; an 11th pushes out the oldest
IDLE_DAYS = env_int("LYNX_CLOUD_IDLE_DAYS", 14)                # an account with no copies is forgotten after this
DISK_MAX_PERCENT = env_int("LYNX_CLOUD_DISK_MAX_PERCENT", 80)  # no upload while the disk is this full
MIN_FREE_BYTES = env_int("LYNX_MIN_FREE_BYTES", 10 * GiB)      # (the same floor the shares keep)
META_MAX = 2048                                                # the sealed description, decoded
ACCOUNTS_PER_DAY = env_int("LYNX_CLOUD_ACCOUNTS_PER_DAY", 5)   # new accounts per client
UPLOADS_PER_HOUR_ACCOUNT = env_int("LYNX_CLOUD_UPLOADS_PER_HOUR", 30)
UPLOADS_PER_HOUR_CLIENT = env_int("LYNX_CLOUD_CLIENT_UPLOADS_PER_HOUR", 60)
READS_PER_MINUTE = env_int("LYNX_CLOUD_READS_PER_MINUTE", 120)
CHUNK = MiB

MAGIC = b"LYC1"            # every sealed part the app makes starts so (core/CloudCrypto.h)
SEAL_OVERHEAD = 4 + 24 + 16  # magic, nonce, MAC
ID_RE = re.compile(r"^[a-z2-7]{26}$")
TOKEN_RE = re.compile(r"^[0-9a-f]{64}$")

account_limiter = RateLimiter(ACCOUNTS_PER_DAY, DAY)
upload_account_limiter = RateLimiter(UPLOADS_PER_HOUR_ACCOUNT, 3600)
upload_client_limiter = RateLimiter(UPLOADS_PER_HOUR_CLIENT, 3600)
read_limiter = RateLimiter(READS_PER_MINUTE, 60)
locks: dict[str, asyncio.Lock] = {}
state = {"total": 0}  # bytes of every stored copy (blob + description), recounted by gc()


def root() -> str:
    return os.path.join(env_str("LYNX_DATA_DIR", "/var/lib/lynx"), "cloud")


def account_dir(acct: str) -> str:
    return os.path.join(root(), acct[:2], acct)


def copy_paths(acct: str, project: str, copy: str) -> tuple[str, str]:
    base = os.path.join(account_dir(acct), project, copy)
    return base + ".blob", base + ".json"


def write_json(path: str, data: dict) -> None:
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(data, f, separators=(",", ":"))
    os.chmod(tmp, 0o600)
    os.replace(tmp, path)


def read_json(path: str) -> dict | None:
    try:
        with open(path, encoding="utf-8") as f:
            data = json.load(f)
        return data if isinstance(data, dict) else None
    except (OSError, ValueError):
        return None


def read_account(acct: str) -> dict | None:
    return read_json(os.path.join(account_dir(acct), "account.json"))


def copies_of(acct: str, now: float | None = None) -> list[dict]:
    """The account's live copies (expired ones are deleted as they are met), oldest first."""
    now = now or time.time()
    out = []
    folder = account_dir(acct)
    try:
        projects = os.listdir(folder)
    except OSError:
        return out
    for project in projects:
        if not ID_RE.match(project):
            continue
        try:
            names = os.listdir(os.path.join(folder, project))
        except OSError:
            continue
        for name in names:
            if not name.endswith(".json") or not ID_RE.match(name[:-5]):
                continue
            copy = name[:-5]
            meta = read_json(os.path.join(folder, project, name))
            if not meta or now >= meta.get("expires", 0):
                remove_copy(acct, project, copy)
                continue
            out.append({"project": project, "copy": copy, "size": int(meta["size"]), "created": int(meta["created"]),
                        "expires": int(meta["expires"]), "meta": meta["meta"], "stored": int(meta.get("stored", meta["size"]))})
    out.sort(key=lambda c: (c["created"], c["copy"]))
    return out


def remove_copy(acct: str, project: str, copy: str) -> int:
    """Deletes one copy; the bytes it held (0 if it was not there)."""
    blob, meta = copy_paths(acct, project, copy)
    freed = 0
    for path in (blob, meta):
        try:
            freed += os.path.getsize(path)
            os.remove(path)
        except OSError:
            pass
    state["total"] = max(0, state["total"] - freed)
    try:
        os.rmdir(os.path.join(account_dir(acct), project))  # only when it was the project's last copy
    except OSError:
        pass
    return freed


def view(c: dict) -> dict:
    return {k: c[k] for k in ("project", "copy", "size", "created", "expires", "meta")}


def disk_too_full(incoming: int) -> bool:
    try:
        du = shutil.disk_usage(env_str("LYNX_DATA_DIR", "/var/lib/lynx"))
    except OSError:
        return True
    return du.used + incoming > du.total * DISK_MAX_PERCENT / 100 or du.free - incoming < MIN_FREE_BYTES


def credentials(request: web.Request) -> tuple[str, str] | web.Response:
    acct = request.headers.get("X-Lynx-Account", "")
    token = bearer(request)
    if not ID_RE.match(acct) or not TOKEN_RE.match(token):
        return fail(401, "missing or malformed account or token")
    return acct, token


def check(request: web.Request) -> tuple[str, dict | None] | web.Response:
    """The caller's account id and its record (None: no such account yet), or the refusal."""
    got = credentials(request)
    if isinstance(got, web.Response):
        return got
    acct, token = got
    record = read_account(acct)
    if record is not None and not token_matches(token, record.get("tokenHash", "")):
        return fail(401, "missing or wrong token")
    return acct, record


def lock_of(acct: str) -> asyncio.Lock:
    return locks.setdefault(acct, asyncio.Lock())


def refusal(status: int, code: str, error: str, headers: dict | None = None) -> web.Response:
    return json_response(status, {"ok": False, "code": code, "error": error}, headers)


# ---- handlers -------------------------------------------------------------------------------------------------

async def quota(request: web.Request) -> web.Response:
    if not read_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    copies = copies_of(acct) if record else []
    return json_response(200, {"ok": True, "used": sum(c["stored"] for c in copies), "quota": QUOTA, "copies": len(copies),
                               "maxCopyBytes": MAX_COPY, "keepDays": KEEP_DAYS, "keepPerProject": KEEP_PER_PROJECT})


async def list_copies(request: web.Request) -> web.Response:
    if not read_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    copies = copies_of(acct) if record else []
    return json_response(200, {"ok": True, "used": sum(c["stored"] for c in copies), "quota": QUOTA,
                               "copies": [view(c) for c in reversed(copies)]})  # newest first


async def upload(request: web.Request) -> web.Response:
    key = client_key(request)
    project, copy = request.match_info["project"], request.match_info["copy"]
    if not ID_RE.match(project) or not ID_RE.match(copy):
        return fail(400, "bad project or copy id")
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    size = request.content_length
    if size is None:
        return fail(411, "Content-Length required")
    if size > MAX_COPY:
        return refusal(413, "too_big", f"copy too large (at most {MAX_COPY} bytes)")
    if size < SEAL_OVERHEAD:
        return fail(400, "not a sealed LYNX SHARE copy")
    try:
        meta_b64 = request.headers["X-Lynx-Meta"]
        meta = base64.b64decode(meta_b64, validate=True)
    except (KeyError, binascii.Error, ValueError):
        return fail(400, "X-Lynx-Meta header (base64) required")
    if not SEAL_OVERHEAD <= len(meta) <= META_MAX or meta[:4] != MAGIC:
        return fail(400, "X-Lynx-Meta must be a sealed description of at most 2048 bytes")
    if not upload_client_limiter.allow(key) or not upload_account_limiter.allow(acct):
        return fail(429, "too many uploads, try again later", {"Retry-After": "600"})
    stored = size + len(meta_b64)

    lock = lock_of(acct)
    async with lock:
        record = read_account(acct)  # (again, under the lock: a parallel first upload may have made it)
        if record is not None and not token_matches(bearer(request), record.get("tokenHash", "")):
            return fail(401, "missing or wrong token")
        if record is None and not account_limiter.allow(key):
            return fail(429, "too many new accounts from here, try again tomorrow", {"Retry-After": "3600"})
        if disk_too_full(stored) or state["total"] + stored > TOTAL_CAP:
            return refusal(507, "server_full", "server storage is full, try again later", {"Retry-After": "3600"})
        copies = copies_of(acct) if record else []
        used = sum(c["stored"] for c in copies)
        same = [c for c in copies if c["project"] == project and c["copy"] == copy]
        if same:
            used -= same[0]["stored"]
        siblings = [c for c in copies if c["project"] == project and c["copy"] != copy]
        evict = siblings[:max(0, len(siblings) - (KEEP_PER_PROJECT - 1))]  # the oldest, so this one is the Nth
        used -= sum(c["stored"] for c in evict)
        if used + stored > QUOTA:
            return refusal(507, "quota", "cloud copies full: delete older copies first")

        folder = account_dir(acct)
        if record is None:
            os.makedirs(folder, mode=0o700, exist_ok=True)
            record = {"tokenHash": token_hash(bearer(request)), "created": int(time.time())}
        os.makedirs(os.path.join(folder, project), mode=0o700, exist_ok=True)
        blob, meta_path = copy_paths(acct, project, copy)
        part = blob + ".part"
        written = 0
        try:
            with open(part, "wb") as f:
                os.chmod(part, 0o600)
                async for chunk in request.content.iter_chunked(CHUNK):
                    if written == 0 and chunk[:4] != MAGIC[:len(chunk[:4])]:
                        raise ValueError("magic")
                    written += len(chunk)
                    if written > size:
                        raise ValueError("size")
                    f.write(chunk)
            with open(part, "rb") as f:
                if f.read(4) != MAGIC:
                    raise ValueError("magic")
        except ValueError:
            os.remove(part)
            return fail(400, "not a sealed LYNX SHARE copy, or more bytes than Content-Length")
        except (OSError, ConnectionError, asyncio.CancelledError):
            try:
                os.remove(part)
            except OSError:
                pass
            raise
        if written != size:
            os.remove(part)
            return fail(400, "fewer bytes than Content-Length")
        if same:
            remove_copy(acct, project, copy)
            os.makedirs(os.path.join(folder, project), mode=0o700, exist_ok=True)
        os.replace(part, blob)
        now = time.time()
        info = {"size": size, "stored": stored, "created": int(now), "expires": int(now + KEEP_DAYS * DAY), "meta": meta_b64}
        write_json(meta_path, info)
        state["total"] += os.path.getsize(blob) + os.path.getsize(meta_path)
        for c in evict:
            remove_copy(acct, c["project"], c["copy"])
        record["lastUpload"] = int(now)
        write_json(os.path.join(folder, "account.json"), record)
    return json_response(201, {"ok": True, "project": project, "copy": copy, "size": size, "created": info["created"],
                               "expires": info["expires"], "used": used + stored, "quota": QUOTA, "replaced": len(evict)})


async def fetch(request: web.Request) -> web.StreamResponse:
    if not read_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    project, copy = request.match_info["project"], request.match_info["copy"]
    if not ID_RE.match(project) or not ID_RE.match(copy):
        return fail(400, "bad project or copy id")
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    blob, meta_path = copy_paths(acct, project, copy)
    meta = read_json(meta_path) if record else None
    if not meta or time.time() >= meta.get("expires", 0) or not os.path.exists(blob):
        return fail(404, "no such copy (it may have expired)")
    return web.FileResponse(blob, headers={"Content-Type": "application/octet-stream", "Cache-Control": "private, no-store",
                                           "X-Content-Type-Options": "nosniff", "X-Lynx-Meta": meta["meta"]})


async def delete_copy(request: web.Request) -> web.Response:
    if not read_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    project, copy = request.match_info["project"], request.match_info["copy"]
    if not ID_RE.match(project) or not ID_RE.match(copy):
        return fail(400, "bad project or copy id")
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    async with lock_of(acct):
        if not record or not os.path.exists(copy_paths(acct, project, copy)[1]):
            return fail(404, "no such copy (it may have expired)")
        remove_copy(acct, project, copy)
    return web.Response(status=204)


async def delete_all(request: web.Request) -> web.Response:
    if not read_limiter.allow(client_key(request)):
        return fail(429, "slow down", {"Retry-After": "60"})
    got = check(request)
    if isinstance(got, web.Response):
        return got
    acct, record = got
    async with lock_of(acct):
        if record:
            freed = folder_bytes(account_dir(acct))
            shutil.rmtree(account_dir(acct), ignore_errors=True)
            state["total"] = max(0, state["total"] - freed)
    # (the lock stays: an upload waiting on it must not race one that would make a new lock; 192d)
    return web.Response(status=204)


# ---- housekeeping ---------------------------------------------------------------------------------------------

def folder_bytes(folder: str) -> int:
    total = 0
    for base, _, files in os.walk(folder):
        for name in files:
            if name.endswith(".blob") or (name.endswith(".json") and name != "account.json"):
                try:
                    total += os.path.getsize(os.path.join(base, name))
                except OSError:
                    pass
    return total


def gc(now: float | None = None) -> dict:
    """Expired copies, half-written uploads, empty projects and idle accounts go; the total is recounted."""
    now = now or time.time()
    removed = {"copies": 0, "accounts": 0}
    total = 0
    try:
        shards = os.listdir(root())
    except OSError:
        state["total"] = 0
        return removed
    for shard in shards:
        try:
            accounts = os.listdir(os.path.join(root(), shard))
        except OSError:
            continue
        for acct in accounts:
            if not ID_RE.match(acct) or acct[:2] != shard:
                continue
            if lock_of(acct).locked():  # (an upload is running: its account is looked at next time)
                total += folder_bytes(account_dir(acct))
                continue
            folder = account_dir(acct)
            for base, _, files in os.walk(folder):
                for name in files:
                    path = os.path.join(base, name)
                    if (name.endswith(".part") or name.endswith(".tmp")) and now - os.path.getmtime(path) > 3600:
                        os.remove(path)
            before = sum(1 for _ in iter_copy_metas(folder))
            live = copies_of(acct, now)
            removed["copies"] += before - len(live)
            record = read_account(acct) or {}
            last = max(record.get("lastUpload", 0), record.get("created", 0))
            # (no copies for IDLE_DAYS: its last copy expired KEEP_DAYS after the last upload)
            if not live and now - last > (KEEP_DAYS + IDLE_DAYS) * DAY:
                shutil.rmtree(folder, ignore_errors=True)
                locks.pop(acct, None)
                removed["accounts"] += 1
                continue
            total += folder_bytes(folder)
        try:
            os.rmdir(os.path.join(root(), shard))
        except OSError:
            pass
    state["total"] = total
    return removed


def iter_copy_metas(folder: str):
    for base, _, files in os.walk(folder):
        for name in files:
            if name.endswith(".json") and name != "account.json" and ID_RE.match(name[:-5]):
                yield os.path.join(base, name)


def stats() -> dict:
    return {"cloudBytes": state["total"]}


async def on_startup(app: web.Application) -> None:
    os.makedirs(root(), mode=0o700, exist_ok=True)
    gc()


def setup(app: web.Application) -> None:
    app.on_startup.append(on_startup)
    app.router.add_get("/v1/cloud/quota", quota)
    app.router.add_get("/v1/cloud/copies", list_copies)
    app.router.add_delete("/v1/cloud", delete_all)
    app.router.add_post("/v1/cloud/copies/{project}/{copy}", upload)
    app.router.add_get("/v1/cloud/copies/{project}/{copy}", fetch)
    app.router.add_delete("/v1/cloud/copies/{project}/{copy}", delete_copy)
