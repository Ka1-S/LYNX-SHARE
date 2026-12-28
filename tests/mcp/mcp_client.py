#!/usr/bin/env python3
"""Round 196m (issue #465): a small MCP client over stdio, Python's standard library only (run it with python3 -I).

It starts the server command an AI client would start (e.g. `LYNX --mcp`), sends a list of steps, and writes every
answer to a JSON file. A step is {"method": ..., "params": {...}} (a request; "_meta" with protocol version 2026-07-28,
the client's capabilities and name is added unless "legacy" is true or the params carry their own _meta), or
{"notify": ...} (a notification), or {"sleep": seconds}.

  python3 -I tests/mcp/mcp_client.py --out answers.json --steps steps.json [--timeout 30] -- /path/LYNX --mcp

Exit codes: 0 every request got an answer; 3 a request got none within the timeout (or the server ended first);
2 bad use. The answers file lists {"step": n, "method": ..., "answer": {...} | null, "ms": time to the answer}.
"""
import argparse
import json
import os
import queue
import subprocess
import sys
import threading
import time

MODERN = "2026-07-28"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--steps", required=True)
    ap.add_argument("--timeout", type=float, default=30.0)
    ap.add_argument("--stderr", default=None, help="file for the server's stderr")
    ap.add_argument("command", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    command = a.command[1:] if a.command[:1] == ["--"] else a.command
    if not command:
        print("no server command", file=sys.stderr)
        return 2
    with open(a.steps, encoding="utf-8") as f:
        steps = json.load(f)
    err = open(a.stderr, "wb") if a.stderr else subprocess.DEVNULL
    proc = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=err)
    lines = queue.Queue()
    stray = []

    def reader():
        for raw in proc.stdout:
            lines.put(raw)
        lines.put(None)

    threading.Thread(target=reader, daemon=True).start()
    results, rc, ended, next_id = [], 0, False, 1
    for n, step in enumerate(steps):
        if "sleep" in step:
            time.sleep(float(step["sleep"]))
            continue
        if "notify" in step:
            message = {"jsonrpc": "2.0", "method": step["notify"]}
            if "params" in step:
                message["params"] = step["params"]
            proc.stdin.write((json.dumps(message) + "\n").encode())
            proc.stdin.flush()
            continue
        if "raw" in step:  # a line sent as it is (malformed input checks)
            proc.stdin.write(step["raw"].encode() + b"\n")
            proc.stdin.flush()
            wanted = step.get("id", None)
        else:
            params = dict(step.get("params", {}))
            if not step.get("legacy") and "_meta" not in params:
                params["_meta"] = {"io.modelcontextprotocol/protocolVersion": step.get("version", MODERN),
                                   "io.modelcontextprotocol/clientCapabilities": {},
                                   "io.modelcontextprotocol/clientInfo": {"name": "lynx-test-client", "version": "1.0"}}
            wanted = next_id
            next_id += 1
            message = {"jsonrpc": "2.0", "id": wanted, "method": step["method"], "params": params}
            try:
                proc.stdin.write((json.dumps(message) + "\n").encode())
                proc.stdin.flush()
            except BrokenPipeError:
                ended = True
        start = time.monotonic()
        answer = None
        while not ended:
            left = a.timeout - (time.monotonic() - start)
            if left <= 0:
                break
            try:
                raw = lines.get(timeout=left)
            except queue.Empty:
                break
            if raw is None:
                ended = True
                break
            try:
                got = json.loads(raw)
            except ValueError:
                stray.append(raw.decode(errors="replace")[:300])
                continue
            if isinstance(got, dict) and got.get("id") == wanted:
                answer = got
                break
            stray.append(raw.decode(errors="replace")[:300])
        results.append({"step": n, "method": step.get("method", "raw"), "answer": answer,
                        "ms": round((time.monotonic() - start) * 1000)})
        if answer is None:
            rc = 3
            break
    try:
        proc.stdin.close()
    except OSError:
        pass
    try:
        code = proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
        code = proc.wait()
    with open(a.out, "w", encoding="utf-8") as f:
        json.dump({"results": results, "exit": code, "stray": stray}, f, indent=1)
    return rc


if __name__ == "__main__":
    sys.exit(main())
