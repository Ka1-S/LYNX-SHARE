#!/usr/bin/env python3
# Round 197d: a FAKE Anthropic-compatible server for the AI assistant's user-like rows (tests/round/ai197d.sh). LYNX talks
# to it only with LYNX_TEST_MODE=1 and LYNX_AI_BASE_URL=http://127.0.0.1:<port>. It streams Messages API events in the
# documented shape (message_start, content_block_start/delta/stop, message_delta, message_stop, ping, error) and scripts the
# model's side by the person's words:
#   default        get_project_info -> add_notes (4 notes, pattern 0) -> set_tempo 128 -> a closing text
#   "[remove]"     remove_notes (a destructive tool: LYNX must ask the person first) -> a closing text ("left the notes"
#                  when the tool_result was an error, i.e. declined; "Removed:" when it ran)
#   "[refuse]"     stop_reason "refusal" with stop_details
#   "[slow]"       pings for 60 s (the person presses Stop)
#   "[fallback]"   a refusal partway through, a fallback block, then the fallback model's text (server-side fallback)
# A key other than --key gets a 401 authentication_error. Each request is written to --log (one JSON line: headers that
# matter, the body, and the checks below), so the rows can read what LYNX sent:
#   append_only     the request's messages start with every message of the previous request of the same conversation
#   thinking_kept   the thinking block (with its signature) of an earlier answer comes back unchanged
#   tools_same      the tools and the system prompt are the same as in the conversation's first request
#   results_paired  every tool_use of the last assistant message has one tool_result in the next user message, first
# Usage: fake_anthropic.py --key K --log requests.jsonl --port-file port.txt
import argparse, json, threading, time, uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ap = argparse.ArgumentParser()
ap.add_argument("--key", required=True)
ap.add_argument("--log", required=True)
ap.add_argument("--port-file", required=True)
args = ap.parse_args()
lock = threading.Lock()
previous = {}  # conversation (first user text) -> (messages, tools, system)
SIGNATURE = "sig-" + "A" * 40

def user_texts(messages):
    out = []
    for m in messages:
        if m.get("role") == "user":
            for b in m.get("content", []):
                if isinstance(b, dict) and b.get("type") == "text":
                    out.append(b.get("text", ""))
    return out

def last_text(messages):
    t = user_texts(messages)
    return t[-1] if t else ""

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass

    def send_json(self, status, obj):
        data = json.dumps(obj).encode()
        self.send_response(status)
        self.send_header("content-type", "application/json")
        self.send_header("content-length", str(len(data)))
        self.send_header("request-id", "req_fake")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path.startswith("/v1/models"):
            if self.headers.get("x-api-key") != args.key:
                return self.send_json(401, {"type": "error", "error": {"type": "authentication_error", "message": "invalid x-api-key"}})
            return self.send_json(200, {"data": [{"id": "claude-opus-5-6", "type": "model", "display_name": "Claude Opus 5.6"}], "has_more": False})
        self.send_json(404, {"type": "error", "error": {"type": "not_found_error", "message": "no such path"}})

    def event(self, name, obj):
        self.wfile.write(("event: %s\ndata: %s\n\n" % (name, json.dumps(obj))).encode())
        self.wfile.flush()

    def do_POST(self):
        length = int(self.headers.get("content-length", "0"))
        raw = self.rfile.read(length)
        try:
            body = json.loads(raw)
        except Exception:
            body = {}
        messages = body.get("messages", [])
        texts = user_texts(messages)
        conv = texts[0] if texts else ""
        checks = {}
        with lock:
            prev = previous.get(conv)
            if prev:
                pm, pt, ps = prev
                checks["append_only"] = messages[:len(pm)] == pm
                checks["tools_same"] = body.get("tools") == pt and body.get("system") == ps
                kept = [b for m in messages if m.get("role") == "assistant" for b in m.get("content", []) if b.get("type") == "thinking"]
                checks["thinking_kept"] = any(b.get("signature") == SIGNATURE for b in kept) if kept else None
        # every tool_use of the last assistant message answered first in the next user message
        paired = None
        for i in range(len(messages) - 1):
            if messages[i].get("role") == "assistant":
                uses = [b["id"] for b in messages[i].get("content", []) if b.get("type") == "tool_use"]
                if uses:
                    nxt = messages[i + 1].get("content", [])
                    results = [b.get("tool_use_id") for b in nxt if b.get("type") == "tool_result"]
                    first = [b.get("type") for b in nxt][:len(uses)] == ["tool_result"] * len(uses)
                    paired = (paired is not False) and sorted(results) == sorted(uses) and first
        checks["results_paired"] = paired
        completed = self.headers.get("x-api-key") == args.key and "[slow]" not in last_text(messages) and "[stall]" not in last_text(messages)
        record = {"t": time.time(), "path": self.path, "key_ok": self.headers.get("x-api-key") == args.key,
                  "version": self.headers.get("anthropic-version"), "beta": self.headers.get("anthropic-beta"),
                  "model": body.get("model"), "stream": body.get("stream"), "effort": (body.get("output_config") or {}).get("effort"),
                  "thinking_field": "thinking" in body, "fallbacks": body.get("fallbacks"), "cache_control": body.get("cache_control"),
                  "system_cached": bool(body.get("system")) and "cache_control" in body["system"][-1],
                  "tools": [t.get("name") for t in body.get("tools", [])], "last_text": last_text(messages),
                  "n_messages": len(messages), "checks": checks, "body": body}
        with lock, open(args.log, "a") as f:
            f.write(json.dumps(record) + "\n")
        if self.headers.get("x-api-key") != args.key:
            return self.send_json(401, {"type": "error", "error": {"type": "authentication_error", "message": "invalid x-api-key"}})
        if completed:  # (the next request of this conversation must start with this one's messages; a stopped one doesn't count)
            with lock:
                previous[conv] = (messages, body.get("tools"), body.get("system"))

        self.send_response(200)
        self.send_header("content-type", "text/event-stream")
        self.send_header("connection", "close")
        self.end_headers()
        self.close_connection = True
        model = body.get("model", "claude-opus-5-6")
        start = {"type": "message_start", "message": {"id": "msg_" + uuid.uuid4().hex[:12], "type": "message", "role": "assistant", "content": [],
                 "model": model, "stop_reason": None, "stop_sequence": None,
                 "usage": {"input_tokens": 1200, "cache_creation_input_tokens": 800, "cache_read_input_tokens": 0, "output_tokens": 1}}}
        self.event("message_start", start)
        self.event("ping", {"type": "ping"})
        word = conv
        assistants = sum(1 for m in messages if m.get("role") == "assistant")
        # the step of this conversation: answers already given since the person's last text
        since = 0
        for m in reversed(messages):
            if m.get("role") == "user" and any(b.get("type") == "text" for b in m.get("content", [])):
                break
            if m.get("role") == "assistant":
                since += 1
        last = last_text(messages)
        try:
            if "[stall]" in last:  # message_start, then nothing at all (the person quits LYNX meanwhile)
                time.sleep(90)
                return
            if "[slow]" in last:
                for _ in range(120):
                    self.event("ping", {"type": "ping"})
                    time.sleep(0.5)
                return
            if "[refuse]" in last:
                self.end_message("refusal", 3, {"type": "refusal", "category": None, "explanation": "This request was declined (test)."})
                return
            if "[fallback]" in last and since == 0:
                self.text_block(0, "Let me")
                self.event("content_block_start", {"type": "content_block_start", "index": 1, "content_block": {"type": "fallback", "from": {"model": model}, "to": {"model": "claude-opus-4-8"}, "trigger": {"type": "refusal", "category": "cyber"}}})
                self.event("content_block_stop", {"type": "content_block_stop", "index": 1})
                self.text_block(2, " answer that: the fallback model wrote this.")
                self.end_message("end_turn", 20, None, iterations=[{"type": "message", "model": model, "input_tokens": 1200, "output_tokens": 2, "cache_read_input_tokens": 0, "cache_creation_input_tokens": 0},
                                                                    {"type": "fallback_message", "model": "claude-opus-4-8", "input_tokens": 1100, "output_tokens": 18, "cache_read_input_tokens": 0, "cache_creation_input_tokens": 0}])
                return
            if "[chat]" in last:
                self.text_block(0, "You're welcome.")
                self.end_message("end_turn", 6)
                return
            if "[remove]" in last:
                if since == 0:
                    self.tool_block(0, "remove_notes", {"pattern": 0, "indices": [0]})
                    self.end_message("tool_use", 30)
                else:
                    declined = any(b.get("type") == "tool_result" and b.get("is_error") for b in (messages[-1].get("content") or []) if isinstance(b, dict))
                    self.text_block(0, "All right, I left the notes as they are." if declined else "Removed: the first note is gone.")
                    self.end_message("end_turn", 12)
                return
            # default: read, add 4 notes, set the tempo, then a closing text
            if since == 0:
                self.thinking_block(0)
                self.text_block(1, "I'll look at the project first.")
                self.tool_block(2, "get_project_info", {})
                self.end_message("tool_use", 40)
            elif since == 1:
                self.tool_block(0, "add_notes", {"pattern": 0, "channel": 0, "notes": [{"key": 84, "start": 0, "length": 0.5}, {"key": 86, "start": 1, "length": 0.5},
                                                                                      {"key": 88, "start": 2, "length": 0.5}, {"key": 89, "start": 3, "length": 0.5}]})
                self.end_message("tool_use", 60)
            elif since == 2:
                self.tool_block(0, "set_tempo", {"bpm": 128})
                self.end_message("tool_use", 20)
            else:
                self.text_block(0, "Done: I added 4 notes to the first pattern and set the tempo to 128 BPM.")
                self.end_message("end_turn", 18)
        except (BrokenPipeError, ConnectionResetError):
            with lock, open(args.log, "a") as f:
                f.write(json.dumps({"t": time.time(), "closed_by_client": True, "last_text": last}) + "\n")

    def thinking_block(self, index):
        self.event("content_block_start", {"type": "content_block_start", "index": index, "content_block": {"type": "thinking", "thinking": "", "signature": ""}})
        self.event("content_block_delta", {"type": "content_block_delta", "index": index, "delta": {"type": "thinking_delta", "thinking": ""}})
        self.event("content_block_delta", {"type": "content_block_delta", "index": index, "delta": {"type": "signature_delta", "signature": SIGNATURE}})
        self.event("content_block_stop", {"type": "content_block_stop", "index": index})

    def text_block(self, index, text):
        self.event("content_block_start", {"type": "content_block_start", "index": index, "content_block": {"type": "text", "text": ""}})
        for i in range(0, len(text), 12):
            self.event("content_block_delta", {"type": "content_block_delta", "index": index, "delta": {"type": "text_delta", "text": text[i:i + 12]}})
            time.sleep(0.02)
        self.event("content_block_stop", {"type": "content_block_stop", "index": index})

    def tool_block(self, index, name, tool_input):
        self.event("content_block_start", {"type": "content_block_start", "index": index, "content_block": {"type": "tool_use", "id": "toolu_" + uuid.uuid4().hex[:16], "name": name, "input": {}}})
        raw = json.dumps(tool_input)
        self.event("content_block_delta", {"type": "content_block_delta", "index": index, "delta": {"type": "input_json_delta", "partial_json": ""}})
        for i in range(0, len(raw), 17):
            self.event("content_block_delta", {"type": "content_block_delta", "index": index, "delta": {"type": "input_json_delta", "partial_json": raw[i:i + 17]}})
        self.event("content_block_stop", {"type": "content_block_stop", "index": index})

    def end_message(self, stop, output_tokens, stop_details=None, iterations=None):
        delta = {"stop_reason": stop, "stop_sequence": None}
        if stop_details is not None:
            delta["stop_details"] = stop_details
        usage = {"output_tokens": output_tokens}
        if iterations:
            usage["iterations"] = iterations
        self.event("message_delta", {"type": "message_delta", "delta": delta, "usage": usage})
        self.event("message_stop", {"type": "message_stop"})

server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
with open(args.port_file, "w") as f:
    f.write(str(server.server_address[1]))
server.serve_forever()
