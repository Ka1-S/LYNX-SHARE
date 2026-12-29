"""Cloud copies (round 197c, server/app/lynx_cloud.py): python3 -m unittest discover -s server/tests -p 'test_*.py'.

The app seals every part on the user's computer; here sealed parts are stood in for by MAGIC + random bytes, which is
all the server can ever check."""
import asyncio
import base64
import hashlib
import os
import secrets
import sys
import tempfile
import time
import unittest
from collections import namedtuple
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "app"))
from aiohttp.test_utils import TestClient, TestServer  # noqa: E402

import lynx_api as api  # noqa: E402
import lynx_cloud as cloud  # noqa: E402
import lynx_common as common  # noqa: E402

ALPHA = "abcdefghijklmnopqrstuvwxyz234567"
Usage = namedtuple("Usage", "total used free")


def rid() -> str:
    return "".join(secrets.choice(ALPHA) for _ in range(26))


def sealed(n: int) -> bytes:
    return cloud.MAGIC + secrets.token_bytes(max(0, n - 4))


class Account:
    def __init__(self):
        self.id = rid()
        self.token = secrets.token_hex(32)

    def headers(self, meta: bytes | None = None, token: str | None = None) -> dict:
        h = {"X-Lynx-Account": self.id, "Authorization": "Bearer " + (token or self.token)}
        if meta is not None:
            h["X-Lynx-Meta"] = base64.b64encode(meta).decode()
        return h


class CloudTests(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.patches = [
            patch.dict(os.environ, {"LYNX_DATA_DIR": self.tmp.name}),
            patch.object(api, "DATA_DIR", self.tmp.name), patch.object(api, "SHARES_DIR", os.path.join(self.tmp.name, "shares")),
            patch.object(cloud, "MIN_FREE_BYTES", 0), patch.object(cloud, "DISK_MAX_PERCENT", 100),
            patch.object(cloud, "account_limiter", common.RateLimiter(1000, 3600)),
            patch.object(cloud, "upload_account_limiter", common.RateLimiter(1000, 3600)),
            patch.object(cloud, "upload_client_limiter", common.RateLimiter(1000, 3600)),
            patch.object(cloud, "read_limiter", common.RateLimiter(1000, 60)),
            patch.object(cloud, "locks", {}), patch.dict(cloud.state, {"total": 0}),
        ]
        for p in self.patches:
            p.start()
        self.client = TestClient(TestServer(api.make_app()))
        await self.client.start_server()

    async def asyncTearDown(self):
        await self.client.close()
        for p in reversed(self.patches):
            p.stop()
        self.tmp.cleanup()

    async def put(self, acct, project, copy, body, meta=None, token=None):
        meta = meta if meta is not None else sealed(120)
        return await self.client.post(f"/v1/cloud/copies/{project}/{copy}", data=body, headers=acct.headers(meta, token))

    async def listing(self, acct, token=None):
        r = await self.client.get("/v1/cloud/copies", headers=acct.headers(token=token))
        return r.status, (await r.json())

    # ---- the round trip ---------------------------------------------------------------------------------------

    async def test_upload_list_fetch_delete_round_trip(self):
        a, project, copy = Account(), rid(), rid()
        body, meta = sealed(5000), sealed(300)
        r = await self.put(a, project, copy, body, meta)
        self.assertEqual(r.status, 201, await r.text())
        status, data = await self.listing(a)
        self.assertEqual(status, 200)
        self.assertEqual(len(data["copies"]), 1)
        c = data["copies"][0]
        self.assertEqual((c["project"], c["copy"], c["size"]), (project, copy, len(body)))
        self.assertEqual(base64.b64decode(c["meta"]), meta)
        self.assertEqual(c["expires"] - c["created"], cloud.KEEP_DAYS * 86400)
        r = await self.client.get(f"/v1/cloud/copies/{project}/{copy}", headers=a.headers())
        self.assertEqual(r.status, 200)
        self.assertEqual(await r.read(), body)
        self.assertEqual(base64.b64decode(r.headers["X-Lynx-Meta"]), meta)
        r = await self.client.delete(f"/v1/cloud/copies/{project}/{copy}", headers=a.headers())
        self.assertEqual(r.status, 204)
        self.assertEqual((await self.listing(a))[1]["copies"], [])
        self.assertEqual(cloud.state["total"], 0)

    async def test_files_on_disk_hold_no_names_and_are_private(self):
        a, project, copy = Account(), rid(), rid()
        await self.put(a, project, copy, sealed(1000))
        folder = Path(cloud.account_dir(a.id))
        self.assertEqual(oct(folder.stat().st_mode & 0o777), "0o700")
        record = (folder / "account.json").read_text()
        self.assertNotIn(a.token, record)  # only the token's hash
        self.assertIn(hashlib.sha256(a.token.encode()).hexdigest(), record)
        for f in folder.rglob("*"):
            if f.is_file():
                self.assertEqual(oct(f.stat().st_mode & 0o777), "0o600", f)

    async def test_unknown_account_lists_nothing(self):
        status, data = await self.listing(Account())
        self.assertEqual((status, data["copies"]), (200, []))
        r = await self.client.get("/v1/cloud/quota", headers=Account().headers())
        self.assertEqual((await r.json())["used"], 0)

    # ---- who may ----------------------------------------------------------------------------------------------

    async def test_wrong_token_is_refused_everywhere(self):
        a, project, copy = Account(), rid(), rid()
        await self.put(a, project, copy, sealed(1000))
        wrong = secrets.token_hex(32)
        self.assertEqual((await self.listing(a, wrong))[0], 401)
        self.assertEqual((await self.put(a, project, rid(), sealed(1000), token=wrong)).status, 401)
        r = await self.client.get(f"/v1/cloud/copies/{project}/{copy}", headers=a.headers(token=wrong))
        self.assertEqual(r.status, 401)
        r = await self.client.delete(f"/v1/cloud/copies/{project}/{copy}", headers=a.headers(token=wrong))
        self.assertEqual(r.status, 401)
        r = await self.client.delete("/v1/cloud", headers=a.headers(token=wrong))
        self.assertEqual(r.status, 401)
        self.assertEqual(len((await self.listing(a))[1]["copies"]), 1)

    async def test_malformed_ids_and_paths_are_refused(self):
        a = Account()
        for project, copy in (("../../etc", rid()), (rid(), "x" * 25 + "1"), (rid().upper(), rid()), (rid(), rid() + "a")):
            r = await self.client.post(f"/v1/cloud/copies/{project}/{copy}", data=sealed(100), headers=a.headers(sealed(60)))
            self.assertIn(r.status, (400, 404), (project, copy))
        bad = {"X-Lynx-Account": "../" + rid()[:23], "Authorization": "Bearer " + a.token}
        r = await self.client.get("/v1/cloud/copies", headers=bad)
        self.assertEqual(r.status, 401)
        r = await self.client.get("/v1/cloud/copies", headers={"X-Lynx-Account": a.id, "Authorization": "Bearer short"})
        self.assertEqual(r.status, 401)
        self.assertFalse(any(Path(self.tmp.name, "etc").exists() for _ in [0]))

    async def test_not_sealed_or_wrong_sizes_are_refused(self):
        a = Account()
        self.assertEqual((await self.put(a, rid(), rid(), b"PK\x03\x04" + b"x" * 100)).status, 400)
        self.assertEqual((await self.put(a, rid(), rid(), sealed(100), meta=b"plain text meta that is long enough....")).status, 400)
        self.assertEqual((await self.put(a, rid(), rid(), sealed(100), meta=sealed(cloud.META_MAX + 1))).status, 400)
        r = await self.client.post(f"/v1/cloud/copies/{rid()}/{rid()}", data=sealed(100), headers={**a.headers(), "X-Lynx-Meta": "%%%"})
        self.assertEqual(r.status, 400)
        with patch.object(cloud, "MAX_COPY", 1000):
            r = await self.put(a, rid(), rid(), sealed(1001))
            self.assertEqual(r.status, 413)
            self.assertEqual((await r.json())["code"], "too_big")
        self.assertEqual((await self.listing(a))[1]["copies"], [])
        self.assertEqual(list(Path(self.tmp.name, "cloud").rglob("*.part")), [])

    # ---- limits -----------------------------------------------------------------------------------------------

    async def test_quota_full_is_refused_with_its_own_code(self):
        a = Account()
        with patch.object(cloud, "QUOTA", 10000):
            self.assertEqual((await self.put(a, rid(), rid(), sealed(6000))).status, 201)
            r = await self.put(a, rid(), rid(), sealed(6000))
            self.assertEqual(r.status, 507)
            self.assertEqual((await r.json())["code"], "quota")
            r = await self.client.get("/v1/cloud/quota", headers=a.headers())
            q = await r.json()
            self.assertEqual((q["quota"], q["copies"]), (10000, 1))
            self.assertGreater(q["used"], 6000)

    async def test_per_project_keeps_the_newest_n(self):
        a, project = Account(), rid()
        with patch.object(cloud, "KEEP_PER_PROJECT", 3):
            ids = []
            for i in range(5):
                copy = rid()
                ids.append(copy)
                with patch.object(cloud.time, "time", return_value=time.time() + i):
                    self.assertEqual((await self.put(a, project, copy, sealed(500))).status, 201)
            kept = [c["copy"] for c in (await self.listing(a))[1]["copies"]]
            self.assertEqual(kept, list(reversed(ids[2:])))  # newest first; the two oldest were pushed out
            other = rid()
            self.assertEqual((await self.put(a, other, rid(), sealed(500))).status, 201)
            self.assertEqual(len((await self.listing(a))[1]["copies"]), 4)  # another project is never pushed out

    async def test_quota_counts_the_copy_a_new_one_pushes_out(self):
        a, project = Account(), rid()
        with patch.object(cloud, "KEEP_PER_PROJECT", 1), patch.object(cloud, "QUOTA", 8000):
            self.assertEqual((await self.put(a, project, rid(), sealed(6000))).status, 201)
            self.assertEqual((await self.put(a, project, rid(), sealed(6000))).status, 201)

    async def test_same_copy_id_twice_is_a_safe_retry(self):
        a, project, copy = Account(), rid(), rid()
        first, second = sealed(3000), sealed(3000)
        self.assertEqual((await self.put(a, project, copy, first)).status, 201)
        self.assertEqual((await self.put(a, project, copy, second)).status, 201)
        copies = (await self.listing(a))[1]["copies"]
        self.assertEqual(len(copies), 1)
        r = await self.client.get(f"/v1/cloud/copies/{project}/{copy}", headers=a.headers())
        self.assertEqual(await r.read(), second)

    async def test_disk_guard_stops_uploads_at_80_percent(self):
        a = Account()
        with patch.object(cloud, "DISK_MAX_PERCENT", 80), \
                patch.object(cloud.shutil, "disk_usage", return_value=Usage(100 * 2**30, 80 * 2**30, 20 * 2**30)):
            r = await self.put(a, rid(), rid(), sealed(1000))
            self.assertEqual(r.status, 507)
            self.assertEqual((await r.json())["code"], "server_full")
        with patch.object(cloud, "DISK_MAX_PERCENT", 80), \
                patch.object(cloud.shutil, "disk_usage", return_value=Usage(100 * 2**30, 70 * 2**30, 30 * 2**30)):
            self.assertEqual((await self.put(a, rid(), rid(), sealed(1000))).status, 201)

    async def test_total_cap(self):
        a, b = Account(), Account()
        with patch.object(cloud, "TOTAL_CAP", 5000):
            self.assertEqual((await self.put(a, rid(), rid(), sealed(3000))).status, 201)
            r = await self.put(b, rid(), rid(), sealed(3000))
            self.assertEqual(r.status, 507)
            self.assertEqual((await r.json())["code"], "server_full")

    async def test_rate_limits(self):
        with patch.object(cloud, "account_limiter", common.RateLimiter(2, 86400)):
            self.assertEqual((await self.put(Account(), rid(), rid(), sealed(100))).status, 201)
            self.assertEqual((await self.put(Account(), rid(), rid(), sealed(100))).status, 201)
            self.assertEqual((await self.put(Account(), rid(), rid(), sealed(100))).status, 429)
        a = Account()
        with patch.object(cloud, "upload_account_limiter", common.RateLimiter(2, 3600)):
            for status in (201, 201, 429):
                self.assertEqual((await self.put(a, rid(), rid(), sealed(100))).status, status)
        with patch.object(cloud, "read_limiter", common.RateLimiter(1, 60)):
            self.assertEqual((await self.listing(a))[0], 200)
            self.assertEqual((await self.listing(a))[0], 429)

    # ---- time -------------------------------------------------------------------------------------------------

    async def test_expiry_and_idle_accounts(self):
        a, project = Account(), rid()
        await self.put(a, project, rid(), sealed(1000))
        later = time.time() + cloud.KEEP_DAYS * 86400 + 1
        with patch.object(cloud.time, "time", return_value=later):
            self.assertEqual((await self.listing(a))[1]["copies"], [])
        gone = cloud.gc(later)
        self.assertEqual(gone["accounts"], 0)  # the account stays a while after its last copy
        self.assertTrue(Path(cloud.account_dir(a.id)).exists())
        self.assertEqual(cloud.state["total"], 0)
        gone = cloud.gc(later + cloud.IDLE_DAYS * 86400 + 1)
        self.assertEqual(gone["accounts"], 1)
        self.assertFalse(Path(cloud.account_dir(a.id)).exists())

    async def test_gc_counts_and_drops_stale_half_uploads(self):
        a, project = Account(), rid()
        await self.put(a, project, rid(), sealed(2000))
        stale = Path(cloud.account_dir(a.id), project, rid() + ".blob.part")
        stale.write_bytes(b"x" * 10)
        os.utime(stale, (time.time() - 7200, time.time() - 7200))
        cloud.state["total"] = 0
        cloud.gc()
        self.assertFalse(stale.exists())
        self.assertGreater(cloud.state["total"], 2000)

    async def test_delete_all(self):
        a, b = Account(), Account()
        for _ in range(3):
            await self.put(a, rid(), rid(), sealed(500))
        await self.put(b, rid(), rid(), sealed(500))
        r = await self.client.delete("/v1/cloud", headers=a.headers())
        self.assertEqual(r.status, 204)
        self.assertFalse(Path(cloud.account_dir(a.id)).exists())
        self.assertEqual(len((await self.listing(b))[1]["copies"]), 1)

    async def test_health_shows_only_a_total(self):
        await self.put(Account(), rid(), rid(), sealed(500))
        data = await (await self.client.get("/health")).json()
        self.assertGreater(data["cloudBytes"], 500)

    async def test_parallel_first_uploads_of_one_account_agree_on_its_token(self):
        a = Account()
        rs = await asyncio.gather(*[self.put(a, rid(), rid(), sealed(300)) for _ in range(4)])
        self.assertEqual(sorted(r.status for r in rs), [201] * 4)
        intruder = Account()
        intruder.id = a.id
        self.assertEqual((await self.put(intruder, rid(), rid(), sealed(300))).status, 401)


if __name__ == "__main__":
    unittest.main()
