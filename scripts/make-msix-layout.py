#!/usr/bin/env python3
"""Builds the MSIX package layout (the folder `makeappx pack /d` packs) for the Microsoft Store build (round 165n).

Usage:
  scripts/make-msix-layout.py --version 0.1.34[-beta] --bin <folder with LYNX.exe> --out <layout folder>
                              [--identity-name N] [--publisher P] [--publisher-display D] [--display-name L]
                              [--test-identity]
                              [--extra file ...]

The identity defaults come from the environment (MSIX_IDENTITY_NAME, MSIX_PUBLISHER, MSIX_PUBLISHER_DISPLAY: the
repository variables, copied from Partner Center › Product identity) and fall back to the same values; MSIX_DISPLAY_NAME
is the app name reserved in Partner Center (default "LYNX SHARE"; Start menu, taskbar and the app itself say LYNX SHARE too). --test-identity
appends Windows' "unsigned package" OID to the publisher, so `Add-AppxPackage -AllowUnsigned` installs the package
for a test (it can then never clash with the Store-signed one). See docs/STORE.md.
"""
import argparse
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# LYNX's identity in Partner Center (Product identity; family name KA1WARE.LYNXSHARE_sj8hjwabzpdr8, Store ID
# 9NQRFBFDCX6N): the defaults, so a local package matches the release workflow's (whose repository variables hold
# the same values)
DEFAULT_NAME = "KA1WARE.LYNXSHARE"
DEFAULT_PUBLISHER = "CN=BACBB786-A595-4AC3-9807-A70EAA268E4C"
DEFAULT_DISPLAY = "KA1WARE"
UNSIGNED_OID = "OID.2.25.311729368913984317654407730594956997722=1"
APP_FILES = ("LYNX.exe", "lynx-asio.dll", "onnxruntime.dll", "LYNX-bridge32.exe")  # (lynx-asio32.dll is for registering with 32-bit hosts: not in the package)


def msix_version(version, store_build=0):
    """'0.1.20' / '0.1.20-alpha' -> '0.1.200.0' ('0.1.34-beta' -> '0.1.340.0': the stage is not in it); a hotfix '0.1.31.1-alpha' -> '0.1.311.0'. The Store reserves the fourth part (it must be 0), so a repackaged
    build of the same release (a resubmission after a failed certification) needs a higher third part: the third part
    is patch * 10 + store_build (0..9), which keeps every later release above every rebuild (0.1.209 < 0.1.210).
    0.1.20 shipped as 0.1.20.0, below all of these. Each part 0..65535."""
    m = re.match(r"^(\d+)\.(\d+)\.(\d+)(?:\.(\d+))?(?:[-+].*)?$", version.strip())
    if not m:
        raise ValueError(f"not a version: {version!r}")
    # a hotfix's fourth number ('0.1.31.1' -> '0.1.311.0') takes the rebuild digits from the bottom: a hotfix and its
    # rebuilds share 1..9 (revision + store_build), still below the next release
    revision = int(m.group(4) or 0)
    if not 0 <= store_build <= 9 or not 0 <= revision + store_build <= 9:
        raise ValueError(f"store build + hotfix number must be 0..9: {store_build!r} + {revision!r}")
    major, minor, patch = (int(p) for p in m.groups()[:3])
    parts = [major, minor, patch * 10 + revision + store_build]
    if any(p > 65535 for p in parts):
        raise ValueError(f"version part above 65535: {version!r}")
    return ".".join(str(p) for p in parts) + ".0"


def xml_escape(text):
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;")


# Round 190xa: the Microsoft Store package never carries the user's downloader (GitHub and site builds only). Its LYNX.exe
# is built with LYNX_DOWNLOADER=0 (scripts/build-windows-zig.sh); an exe that still has the downloader's words (ASCII or
# UTF-16) is refused here, and the documents lose their lines between these marks.
# (round 190xc: and its JavaScript runtime, Deno)
DOWNLOADER_MARKS = (b"yt-dlp", b"SHA2-256SUMS", b"LYNX_FAKE_DOWNLOADER", b"Install the downloader", b"denoland/deno",
                    b"Install a JavaScript runtime")
DOC_START, DOC_END = "<!-- downloader:start -->", "<!-- downloader:end -->"


def downloader_marks(path):
    """The downloader's words found in a file (ASCII or UTF-16LE), empty when there are none."""
    with open(path, "rb") as f:
        data = f.read()
    found = []
    for mark in DOWNLOADER_MARKS:
        if mark in data or mark.decode().encode("utf-16-le") in data:
            found.append(mark.decode())
    return found


def strip_downloader_lines(path):
    """Drops the lines between the downloader marks (and the marks) of a text document copied into the package."""
    with open(path, encoding="utf-8") as f:
        lines = f.read().split("\n")
    out, inside = [], False
    for line in lines:
        if DOC_START in line:
            inside = True
            continue
        if DOC_END in line:
            inside = False
            continue
        if not inside:
            out.append(line)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(out))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--version", required=True)
    ap.add_argument("--bin", required=True, help="folder with LYNX.exe (and lynx-asio.dll)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--identity-name", default=os.environ.get("MSIX_IDENTITY_NAME") or DEFAULT_NAME)
    ap.add_argument("--publisher", default=os.environ.get("MSIX_PUBLISHER") or DEFAULT_PUBLISHER)
    ap.add_argument("--publisher-display", default=os.environ.get("MSIX_PUBLISHER_DISPLAY") or DEFAULT_DISPLAY)
    ap.add_argument("--display-name", default=os.environ.get("MSIX_DISPLAY_NAME") or "LYNX SHARE")
    ap.add_argument("--store-build", type=int, default=int(os.environ.get("MSIX_STORE_BUILD") or 0),
                    help="0..9: repackaged build of the same release (see msix_version)")
    ap.add_argument("--test-identity", action="store_true")
    ap.add_argument("--loose", action="store_true",
                    help="also write unqualified logo names, for Add-AppxPackage -Register without makepri's resources.pri")
    ap.add_argument("--extra", nargs="*", default=[], help="more files for the package root (Demo.lynx, LICENSE...)")
    a = ap.parse_args(argv)

    if not re.match(r"^[A-Za-z0-9.\-]{3,50}$", a.identity_name):
        raise SystemExit(f"bad identity name {a.identity_name!r} (3-50 of A-Z a-z 0-9 . -)")
    if not a.publisher.startswith("CN="):
        raise SystemExit(f"publisher must be a distinguished name starting with CN=: {a.publisher!r}")
    publisher = a.publisher + (", " + UNSIGNED_OID if a.test_identity and UNSIGNED_OID not in a.publisher else "")

    if os.path.exists(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    for name in APP_FILES:
        src = os.path.join(a.bin, name)
        if os.path.exists(src):
            shutil.copy2(src, a.out)
        elif name == "LYNX.exe":
            raise SystemExit(f"missing {src}")
    for extra in a.extra:
        if os.path.isdir(extra):  # a folder (the third-party licence texts, round 190nk) keeps its name
            shutil.copytree(extra, os.path.join(a.out, os.path.basename(os.path.normpath(extra))), dirs_exist_ok=True)
        else:
            shutil.copy2(extra, a.out)
            if extra.lower().endswith((".md", ".txt")):
                strip_downloader_lines(os.path.join(a.out, os.path.basename(extra)))
    # round 190xa: the Store's exe must have been built without the downloader
    for name in ("LYNX.exe",):
        marks = downloader_marks(os.path.join(a.out, name))
        if marks:
            raise SystemExit(f"{name} carries the downloader ({', '.join(marks)}): build it with LYNX_DOWNLOADER=0 for the Microsoft Store package")
    for root_dir, _dirs, files in os.walk(a.out):
        for name in files:
            if name.lower().endswith((".md", ".txt", ".html")) and downloader_marks(os.path.join(root_dir, name)):
                raise SystemExit(f"{name} in the package names the downloader")
    assets = os.path.join(a.out, "Assets")
    shutil.copytree(os.path.join(ROOT, "resources", "msix", "Assets"), assets)
    if a.loose:
        for base in ("Square44x44Logo", "Square150x150Logo", "Wide310x150Logo", "SmallTile", "LargeTile", "StoreLogo", "ProjectFile"):
            shutil.copy2(os.path.join(assets, base + ".scale-100.png"), os.path.join(assets, base + ".png"))

    with open(os.path.join(ROOT, "resources", "msix", "AppxManifest.xml.in"), encoding="utf-8") as f:
        manifest = f.read()
    fields = {
        "@IDENTITY_NAME@": a.identity_name,
        "@PUBLISHER@": publisher,
        "@PUBLISHER_DISPLAY@": a.publisher_display,
        "@VERSION@": msix_version(a.version, a.store_build),
        "@DISPLAY_NAME@": a.display_name,
    }
    for key, value in fields.items():
        manifest = manifest.replace(key, xml_escape(value))
    if "@" in re.sub(r"<!--.*?-->", "", manifest, flags=re.S):
        raise SystemExit("unfilled field left in the manifest")
    with open(os.path.join(a.out, "AppxManifest.xml"), "w", encoding="utf-8", newline="\r\n") as f:
        f.write(manifest)
    print(f"layout {a.out}: {a.identity_name} {fields['@VERSION@']} publisher={publisher!r}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
