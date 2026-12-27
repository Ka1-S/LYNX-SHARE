#!/usr/bin/env python3
"""Zips for scripts/ci-portable-update.ps1 (issue #441, round 193d): a release's portable zip made into the next version.
   ci-portable-zip.py <release zip> <LYNX.exe | -> <out zip> [climb | crash=<exe>]
The new version: the given LYNX.exe, a changed PRIVACY.md and onnxruntime.dll, a new licence, another Demo.lynx."""
import sys
import zipfile

base, exe, out = sys.argv[1:4]
mode = sys.argv[4] if len(sys.argv) > 4 else ""
with zipfile.ZipFile(base) as z, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as n:
    top = z.namelist()[0].split("/")[0]
    for i in z.infolist():
        data = z.read(i)
        name = i.filename[len(top) + 1:]
        if name == "LYNX.exe" and exe != "-":
            data = open(exe, "rb").read() + b"\nround 193d: the new version\n"
        if name == "LYNX.exe" and mode.startswith("crash="):
            data = open(mode[6:], "rb").read()
        if name in ("PRIVACY.md", "onnxruntime.dll", "Demo.lynx"):
            data += b"\nround 193d: the new version\n"
        n.writestr(i.filename, data)
    n.writestr(top + "/licenses/new-193d.txt", "a licence the old version hasn't\n")
    if mode == "climb":
        n.writestr(top + "/../../climbed-193d.txt", "outside\n")
