#!/usr/bin/env python3
"""A file server on 127.0.0.1 for the update tests: ci-slow-server.py <port> <folder>. A file under slow/ comes in small pieces
until the file "go" exists in <folder>, so a test has time to change the project while the update downloads."""
import functools
import http.server
import pathlib
import sys
import time

root = pathlib.Path(sys.argv[2])


class Handler(http.server.SimpleHTTPRequestHandler):
    def copyfile(self, source, outputfile):
        slow = "/slow/" in self.path and self.path.endswith((".exe", ".zip"))
        while data := source.read(1 << 14 if slow and not (root / "go").exists() else 1 << 20):
            outputfile.write(data)
            if slow and not (root / "go").exists():
                time.sleep(0.2)


http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), functools.partial(Handler, directory=str(root))).serve_forever()
