"""Offline tests of the opt-in session counter service (round 190xv): python3 -m unittest discover -s server/tests -p 'test_*.py'.

The bodies here are the ones tests/Sweep190xvTests.inc checks on the app side (core/SessionCounter.h buildBody)."""
import asyncio
import json
import sqlite3
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "app"))
import lynx_session as session

GOOD = b'{"schema":1,"version":"0.1.35","os":"windows","arch":"x86_64","ended":"clean","minutes":"5-30"}'


def body(**change):
    b = json.loads(GOOD)
    b.update(change)
    return json.dumps(b, separators=(",", ":")).encode()


class BodyTests(unittest.TestCase):
    def test_the_app_body_is_accepted(self):
        self.assertIsNotNone(session.check_body(GOOD))
        self.assertIsNotNone(session.check_body(b'{"schema":1,"version":"0.1.35.1","os":"linux","arch":"arm64","ended":"crash","minutes":"0-5"}'))
        self.assertIsNotNone(session.check_body(body(version="other", ended="unclean", minutes="120+", os="macos")))

    def test_anything_more_or_else_is_refused(self):
        refused = [
            b"", b"{}", b"[]", b"null", b"\xff\xfe", GOOD[:-1],
            body(extra="x"),                         # a seventh key (an id, say)
            body(machine="abc"),
            body(schema=2), body(schema=True), body(schema=1.0), body(schema="1"),
            body(version="0.1.35-dev"), body(version="a" * 17), body(version="1"), body(version=35),
            body(os="windows 11"), body(os="Windows"), body(arch="x86"), body(ended="killed"), body(minutes="7"),
            body(minutes=7),
            GOOD + b" " * 200,                       # over 256 bytes
        ]
        for raw in refused:
            with self.subTest(raw=raw[:60]):
                self.assertIsNone(session.check_body(raw))
        missing = json.loads(GOOD)
        del missing["arch"]
        self.assertIsNone(session.check_body(json.dumps(missing).encode()))


class CounterTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.db = session.open_db(str(Path(self.tmp.name) / "s" / "c.sqlite3"))

    def tearDown(self):
        self.db.close()
        self.tmp.cleanup()

    def test_counts_only_the_six_fields_per_day(self):
        b = session.check_body(GOOD)
        for _ in range(3):
            self.assertTrue(session.add(self.db, b, "2026-12-10"))
        self.assertTrue(session.add(self.db, session.check_body(body(ended="crash")), "2026-12-10"))
        rows = self.db.execute("SELECT * FROM counts ORDER BY ended").fetchall()
        self.assertEqual(rows, [("2026-12-10", "0.1.35", "windows", "x86_64", "clean", "5-30", 3),
                                ("2026-12-10", "0.1.35", "windows", "x86_64", "crash", "5-30", 1)])
        columns = [c[1] for c in self.db.execute("PRAGMA table_info(counts)").fetchall()]
        self.assertEqual(columns, ["day", "version", "os", "arch", "ended", "minutes", "n"])  # nothing about the sender

    def test_daily_caps(self):
        old_cap, old_rows = session.DAY_CAP, session.ROW_CAP
        try:
            session.DAY_CAP, session.ROW_CAP = 3, 2
            b = session.check_body(GOOD)
            self.assertTrue(session.add(self.db, b, "d1"))
            self.assertTrue(session.add(self.db, session.check_body(body(ended="hang")), "d1"))
            self.assertFalse(session.add(self.db, session.check_body(body(ended="crash")), "d1"))  # a third row
            self.assertTrue(session.add(self.db, b, "d1"))
            self.assertFalse(session.add(self.db, b, "d1"))  # 3 increments that day
            self.assertTrue(session.add(self.db, b, "d2"))
        finally:
            session.DAY_CAP, session.ROW_CAP = old_cap, old_rows


class HttpTests(unittest.TestCase):
    """The handlers through aiohttp's test client (no network)."""

    def run_async(self, coro):
        return asyncio.new_event_loop().run_until_complete(coro)

    def test_post_rate_limit_and_stats(self):
        from aiohttp.test_utils import TestClient, TestServer

        async def scenario(tmp):
            app = session.make_app(str(Path(tmp) / "c.sqlite3"))
            session.limiter.buckets.clear()
            async with TestClient(TestServer(app)) as client:
                r = await client.post("/v1/session", data=GOOD, headers={"X-Forwarded-For": "192.0.2.9"})
                self.assertEqual(r.status, 200)
                self.assertEqual(await r.json(), {"ok": True})
                r = await client.post("/v1/session", data=body(id="x"), headers={"X-Forwarded-For": "192.0.2.9"})
                self.assertEqual(r.status, 400)
                r = await client.post("/v1/session", data=GOOD + b" " * 300, headers={"X-Forwarded-For": "192.0.2.9"})
                self.assertEqual(r.status, 413)
                r = await client.get("/v1/session", headers={"X-Forwarded-For": "192.0.2.9"})
                self.assertEqual(r.status, 405)
                # through Caddy (X-Forwarded-For): no stats
                r = await client.get("/v1/session/stats", headers={"X-Forwarded-For": "192.0.2.9"})
                self.assertEqual(r.status, 404)
                r = await client.get("/v1/session/stats")
                self.assertEqual(r.status, 200)
                data = await r.json()
                self.assertEqual(len(data["rows"]), 1)
                self.assertEqual(data["rows"][0][1:], ["0.1.35", "windows", "x86_64", "clean", "5-30", 1])
                # 30 an hour per address, then 429; another address still counts
                statuses = []
                for _ in range(session.PER_HOUR + 2):
                    r = await client.post("/v1/session", data=GOOD, headers={"X-Forwarded-For": "198.51.100.7"})
                    statuses.append(r.status)
                self.assertEqual(statuses.count(200), session.PER_HOUR)
                self.assertEqual(statuses[-1], 429)
                r = await client.post("/v1/session", data=GOOD, headers={"X-Forwarded-For": "198.51.100.8"})
                self.assertEqual(r.status, 200)

        with tempfile.TemporaryDirectory() as tmp:
            self.run_async(scenario(tmp))


if __name__ == "__main__":
    unittest.main()
