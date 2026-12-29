# LYNX SHARE server API — share links (Online Sessions P1), relay (P2/P4 skeleton) and cloud copies

Status: **live since round 168v (2026-11-02)**, not used by the app yet. The app round that ships *Send project to a
friend…* (ONLINE_SESSIONS.md §9 P1) and later the relay link builds on this contract. Server code and deployment:
`server/` (README there). This is a LYNX-own feature (no FL Studio equivalent, ONLINE_SESSIONS.md §0).

| Service | Base URL | Runs as |
|---|---|---|
| API (health, share links) | `https://api.lynx-share.com` | `lynx-api.service`, 127.0.0.1:8081 behind Caddy |
| Relay (WebSocket rooms) | `https://relay.lynx-share.com` / `wss://relay.lynx-share.com` | `lynx-relay.service`, 127.0.0.1:8082 behind Caddy |

Conventions: JSON bodies and answers (`Content-Type: application/json`), errors are `{"ok": false, "error": "<text
for a human>"}` with a meaningful status code. Tokens always travel in `Authorization: Bearer <token>`, never in a
URL (URLs end up in logs and chat apps). `api` in `/health` is the API version (`"1"`); a client that sees a newer
major version than it knows should tell the user to update. Every limit below is a server setting
(`/etc/lynx/lynx.env`, defaults in `server/env.example`).

---

## 1. Health

`GET /health` on either host → `200`

```json
{"ok":true,"service":"lynx-api","api":"1","uptime":3600,"shares":2,"shareBytes":81234567,"diskFree":101094068224}
{"ok":true,"service":"lynx-relay","api":"1","uptime":3600,"rooms":1,"peers":2,"maxPeers":4,"frames":1234}
```

The VPS checks both every 5 minutes (`lynx-monitor.timer`, local and through public HTTPS) and restarts what hangs.

---

## 2. Share links (P1: *Send project to a friend…*)

The host's LYNX uploads a `.lynxpack` (the zip of ONLINE_SESSIONS.md §9 P1); the server answers a link the user
pastes into WhatsApp / e-mail; the friend opens the link (a small page with a Download button) or pastes it into
LYNX's *Open a friend's project…*, which downloads it directly.

### 2.1 Lifecycle

```
POST   /v1/shares                  create (declare name, size, optional sha256, days)  -> id, token, uploadUrl
PATCH  /v1/shares/<id>             upload bytes from Upload-Offset (repeat; resumable)  [token]
GET    /v1/shares/<id>             metadata incl. "received" (resume point) and "complete"
GET    /v1/shares/<id>/download    the file (Range supported)                          (public, by unguessable id)
GET    /s/<id>                     human page with a Download button                   (the link users share)
DELETE /v1/shares/<id>             delete now                                          [token]
```

- **id**: 128 random bits, 26 lowercase base-32 chars (`[a-z2-7]{26}`); knowing the link = being allowed to
  download. There is no listing of any kind.
- **token** (returned once, at create): 256 random bits. It is the upload *and* delete key; the server keeps only its
  SHA-256. The app stores it next to the share (in the profile's `shares.json`) so the user can *Stop sharing* later.
- **Expiry**: `days` 1…30 (default 7). Expired shares and uploads not finished within 24 h are deleted
  automatically (checked every 10 minutes and on every access).

### 2.2 Create

`POST /v1/shares`

```json
{"name": "My song.lynxpack", "size": 81234567, "days": 7, "sha256": "<64 hex, optional but recommended>"}
```

- `name`: a file name ending in `.lynxpack`, at most 120 characters, no slashes or control characters.
- `size`: exact byte count, at most **2 GiB** (`2147483648`).

`201 Created`

```json
{"ok":true,"id":"ohqg5s…","name":"My song.lynxpack","size":81234567,"received":0,"complete":false,
 "created":1793645658,"expires":1794250458,
 "url":"https://api.lynx-share.com/s/ohqg5s…","downloadUrl":"https://api.lynx-share.com/v1/shares/ohqg5s…/download",
 "token":"<keep secret>","uploadUrl":"https://api.lynx-share.com/v1/shares/ohqg5s…","offset":0,"chunkSize":8388608}
```

Errors: `400` bad field · `413` over 2 GiB · `429` limits (`Retry-After`): 20 creates per hour and 8 GiB declared per
day per client · `507` the server's share storage (60 GiB) or disk is full.

### 2.3 Upload (resumable, tus-like)

`PATCH /v1/shares/<id>` with `Authorization: Bearer <token>`, `Upload-Offset: <n>`,
`Content-Type: application/offset+octet-stream`, body = the bytes from offset `n` on (any length up to the rest of
the file; `chunkSize` is only a suggestion — 8 MiB pieces give a smooth progress bar and lose little on a drop).

- `200` → the metadata with `"offset": <new offset>` (also in the `Upload-Offset` header). When the offset reaches
  `size`, the server checks the file (zip signature, and the `sha256` if one was declared) and answers
  `"complete": true, "sha256": "<hex>"`.
- **Resume after a drop**: `GET /v1/shares/<id>` → `"received"` is where to continue (what arrived before the drop is
  kept).
- `409` + `Upload-Offset: <server's offset>`: the offset does not match (send again from that offset), or another
  upload to the same share is running, or it is already complete · `401` wrong token · `413` more bytes than declared ·
  `415` the file does not start like a zip · `422` the finished file failed the check (sha256 / format): the share is
  deleted, start again · `404` unknown or expired.

### 2.4 Download

`GET /v1/shares/<id>/download` → the file, `Content-Disposition: attachment; filename*=UTF-8''<name>`, with
`Content-Length`, `Range` / `206` support (resumable downloads) and `ETag`/`Last-Modified`. `409` while the upload is
not finished, `404` unknown/expired. The app verifies the `sha256` from `GET /v1/shares/<id>` after downloading.

`GET /s/<id>` is the page people see when they open the link in a browser: name, size, expiry, a Download button
and "Open it with LYNX SHARE". Later (P3) it can also offer a `lynx://open?share=<id>` button.

### 2.5 Delete

`DELETE /v1/shares/<id>` with the token → `204`. `401` wrong token, `404` unknown/expired.

### 2.6 What the app round should do (P1)

1. *File › Send project to a friend…*: build the `.lynxpack`, hash it (SHA-256) while writing, `POST`, then `PATCH`
   in 8 MiB pieces on a background thread with a progress bar and a Cancel button (Cancel = `DELETE`). On a network
   error, retry with back-off from `received`. Show the `url` with *Copy link* and the expiry date.
2. Keep `{id, token, name, expires}` in the profile (`shares.json`); *Manage shared projects…* lists them with
   *Copy link* / *Stop sharing*.
3. *File › Open a friend's project…* accepts a link `https://api.lynx-share.com/s/<id>` (or the bare id), reads
   the metadata, downloads with resume (`Range`), checks `sha256`, then opens the package as a local `.lynxpack`.
4. Use JUCE `URL` / `WebInputStream` (already used by the crash reporter) — no new dependency. Test against a local
   `python3 server/app/lynx_api.py` (env `LYNX_DATA_DIR`, `LYNX_PUBLIC_URL`, `LYNX_API_PORT`), never the live server.
5. PRIVACY.md / Store answers: the project and its samples are uploaded **only when the user sends a project**, kept
   until the chosen expiry (or *Stop sharing*), readable by whoever has the link; no address is stored (the access log
   has no client addresses, rate limits use an in-memory salted hash).

---

## 3. Relay (P2/P4 skeleton)

A dumb, end-to-end-blind forwarder for sessions whose peers cannot reach each other directly (ONLINE_SESSIONS.md
§6.1 `RelayLink`, §9 P4). LYNX encrypts every frame before it reaches the relay (§6.4); the relay only routes by a
one-byte peer number. Rooms live in memory; a relay restart keeps them (round 190xf, §3.5). Today it only forwards/echoes; the session protocol on top is the app's (§6.2).

### 3.1 Rooms

`POST /v1/rooms` (no body, or `{"token": "<43..128 characters A-Z a-z 0-9 _ ->"}`) → `201`

```json
{"ok":true,"room":"2syq75e66t","token":"<room token>","hostToken":"<host token>","maxPeers":4,
 "expires":1793688858,"ws":"wss://relay.lynx-share.com/v1/rooms/2syq75e66t/ws","subprotocol":"lynx-relay.v1"}
```

- **A token the host chose** (round 169b, how LYNX SHARE's live sessions use it): the body's `token` becomes the room
  token and the answer's `token` is `""` (the relay never hands it back). LYNX derives it from the invite code's
  secret (ONLINE_SESSIONS.md §6.4 as built), so every guest computes the same token from the code alone and the relay
  never learns the secret or the session key. `400` for a body that is not a JSON object or a token of the wrong shape.
- The **room token** goes to everyone the host invites (inside the encrypted invite / knock flow, never in clear on
  a public channel); the **host token** stays with the host and closes the room:
  `DELETE /v1/rooms/<room>` with `Authorization: Bearer <hostToken>` → `204` (every peer is disconnected, close code
  4000).
- A room expires 12 h after its last connection ended. Limits: 10 rooms per hour per client, 200 rooms on the relay
  (`503` when full), **4 peers per room** (ONLINE_SESSIONS.md §10 Q3: 4 proposed).
- **Abuse limits (round 190ah)**, all by environment (`server/env.example`), so the relay cannot be used as a free
  tunnel: `LYNX_RELAY_ROOM_BYTES` 12 GiB relayed per room in all, `LYNX_RELAY_CLIENT_BYTES_DAY` 32 GiB sent per client
  address per 24 h, `LYNX_RELAY_ROOMS_PER_CLIENT` 8 rooms open at once per client address (`429`),
  `LYNX_RELAY_ROOM_MAX_HOURS` 72 h for a room's whole life, `LYNX_RELAY_ROOM_IDLE_HOURS` 12 h connected without a
  frame, 4 KiB per control (text) message. A room or connection that hits one is closed with WebSocket code **4001**
  (the app then tells the user and does not reconnect). `/health` → `relay.limits` lists them and `limitsHit` counts
  how often one was hit; no addresses are logged. Rooms live in memory; only a restart writes them down for a moment
  (§3.5).
- **Per-peer outboxes (round 190oh)**: every peer has its own queue, written by a task of its own, so a peer that
  reads slowly never holds up what its sender sends to the others (before, one 128 KiB/s reader delayed another peer's
  edits by 4.5 s median, 12 s at worst; now 0.5 ms median locally). A peer with more than `LYNX_RELAY_PEER_QUEUE`
  (16 MiB) waiting is closed with code **4002** ("too slow"); the app reconnects and its transfers go on from where
  they were.

### 3.2 Connect

`GET wss://relay.lynx-share.com/v1/rooms/<room>/ws`, subprotocol `lynx-relay.v1`, room token as
`Authorization: Bearer <token>` (native clients) or, for browsers that cannot set headers, as a second subprotocol
`token.<token>`. Refusals before the upgrade: `401` wrong token, `404` unknown room, `409` room full, `429` too many
connection attempts (60 per minute per client).

On connect the relay assigns the lowest free **peer number 1…4** and sends text frames:

| Server → client (text, JSON) | When |
|---|---|
| `{"type":"welcome","peer":2,"peers":[1,2],"maxPeers":4}` | right after connecting |
| `{"type":"join","peer":3}` / `{"type":"leave","peer":3}` | another peer connects / disconnects |
| `{"type":"pong","t":<echo>}` | answer to `{"type":"ping","t":…}` |
| `{"type":"peers","peers":[1,2,3]}` | answer to `{"type":"peers"}` |
| `{"type":"error","error":"…"}` | unknown control message |

**Data = binary frames**: byte 0 is the destination peer (`0` = every other peer; your own number = echo back to
yourself, for tests and RTT), bytes 1… are the payload. The relay delivers `[source peer][payload]`. At most 1 MiB per
frame (`LYNX_RELAY_MAX_FRAME`); each peer may send 4 MiB/s on average (beyond that the relay slows the reader
down instead of dropping, so the stream stays reliable and ordered). WebSocket pings every 25 s keep NAT mappings
alive.

### 3.4 Removing a peer (round 190on)

`POST /v1/rooms/<room>/kick` with `Authorization: Bearer <hostToken>` and the body
`{"peer": 2, "ban": true, "token": "<new room token>"}` → `200 {"ok":true,"removed":true,"peers":[1,3]}`.

- `peer` (0…4): its socket is closed with WebSocket code **4003** ("removed by host"); its peer number is free at once.
  `0` removes nobody (only the token changes).
- `ban` (default `true`): the peer's client address (the same salted in-memory key as the rate limits, never logged)
  may not connect to this room again: `403` before the upgrade. The host's own address is never banned (a guest on the
  host's network), and a room remembers at most 64.
- `token` (optional, 43…128 characters as in §3.1): the room token for **new** connections from now on; the peers
  already connected stay. LYNX SHARE sends the derived token of a new invite code (same room, new secret), and gives the
  new code to the guests still in the session inside the encrypted stream, so only newcomers need it.
- `400` for a body that is not a JSON object or a field of the wrong shape, `401` wrong host token, `404` unknown room.
- LYNX SHARE also calls it (with `ban`, no `token`) for a knocker the host turned away, so that one can't knock again
  with the same code.

### 3.5 Restarts (round 190xf)

- On shutdown (a deploy, `systemctl restart`) the relay writes every room to `LYNX_RELAY_STATE` (default
  `$LYNX_DATA_DIR/relay-restart.json`, mode 600) and closes every peer with WebSocket code **4004** ("relay restarting").
  The file holds what the relay already keeps in memory: room ids, SHA-256 hashes of the room and host tokens, times,
  byte counts and the salted client keys of the limits and bans — no address, no frame. The new process reads it at
  start and deletes it; rooms that expired or went over a limit meanwhile are left out. `/health` → `restored`.
- LYNX SHARE treats 4004 (and an older relay's 4000 "relay restarting") as a dropped connection: it reconnects with
  back-off (about 1 s, then up to 5 s apart while the relay restarts), shows *Reconnecting...* and the session goes on
  from where it was (guests find the host again and resume from the commits they missed). Only the host's own "end"
  message says the host ended the session.
- A relay that crashed kept nothing: the host gets `404` when it reconnects and registers its room again with
  `POST /v1/rooms` and the body `{"token": "<room token>", "room": "<id>", "hostToken": "<its host token>"}` → `201`
  (the same id, so the guests' invite code still works; `200` when the room is still there, which also sets the token).
  A wrong `hostToken` for a room that exists → `409`; a malformed id or a missing token → `400`. Guests that get `404`
  keep trying for 3 minutes before they give up.

### 3.3 Mapping to ONLINE_SESSIONS.md

- §6.1 `RelayLink` = one WebSocket per peer; the `SessionLink` framing (`u32 length | u8 type | u8 stream |
  payload`, Noise-encrypted) is the payload of the relay frame, so the relay never sees message types.
- §6.3 rendezvous: the PHP mailbox planned on Hostinger can move here as plain HTTP endpoints of `lynx-api` (no PHP
  time limits, real long polling or a WebSocket) — decided in P3.
- §6.5 privacy: through the relay, peers do **not** see each other's IP address (only the relay does, and it logs
  none).

---

## 4. Cloud copies (round 197c)

Opt-in, temporary, end-to-end encrypted copies of `.lynx` files (Settings › General › Backup › *Cloud copies of
projects*). Code: `server/app/lynx_cloud.py` (routes registered by `lynx_api.py`), app side `src/ui/CloudCopies.cpp`,
encryption `src/core/CloudCrypto.h`. Tests: `server/tests/test_cloud.py`, `tests/Cloud197cTests.inc`.

What the server sees: an account id (26 characters `a-z2-7`, derived on the user's computer from their recovery code),
the SHA-256 of the account token, and per copy a project id and a copy id (26 characters each, opaque), sizes, times and
two sealed parts (the copy and its description). Sealed parts start with `LYC1` (then nonce, MAC, cipher text,
XChaCha20-Poly1305); the server checks only that prefix and the sizes.

Every request carries `X-Lynx-Account: <id>` and `Authorization: Bearer <64 hex digits>`. An unknown account is created
by its first upload (5 new accounts a day per client); for an unknown account, the list and quota answer empty.

| Request | Answer |
|---|---|
| `GET /v1/cloud/quota` | `200 {"used","quota","copies","maxCopyBytes","keepDays","keepPerProject"}` |
| `GET /v1/cloud/copies` | `200 {"used","quota","copies":[{"project","copy","size","created","expires","meta"}]}`, newest first; `meta` = the sealed description, base64 |
| `POST /v1/cloud/copies/<project>/<copy>` | body = the sealed copy (`Content-Length` required, at most 32 MiB), header `X-Lynx-Meta` = the sealed description, base64 (at most 2048 bytes decoded) → `201`. The same copy id again replaces it (a retry). An 11th copy of one project deletes that project's oldest. |
| `GET /v1/cloud/copies/<project>/<copy>` | `200` the sealed copy (`X-Lynx-Meta` header too); `404` gone or expired |
| `DELETE /v1/cloud/copies/<project>/<copy>` | `204`; `404` |
| `DELETE /v1/cloud` | `204`: every copy of the account and the account itself |

Refusals: `401` missing, malformed or wrong token; `400` a bad id, a part not starting with `LYC1`, a body shorter or
longer than `Content-Length`; `411` no length; `413 {"code":"too_big"}`; `507 {"code":"quota"}` (200 MB per account:
the app says "Cloud copies are full" and nothing is deleted to make room); `507 {"code":"server_full"}` (40 GiB in all, or
the disk is 80 % full); `429` with `Retry-After` (30 uploads an hour per account, 60 per client, 120 reads a minute per
client).

Housekeeping (every 10 minutes with the shares): copies older than 14 days, half-written uploads older than an hour, and
accounts with no copies for 14 days are deleted. `/health` adds `cloudBytes` (the total stored). Nothing about a copy's
content or the client's address is logged.
