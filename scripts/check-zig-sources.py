#!/usr/bin/env python3
"""Every LYNX source file CMakeLists.txt builds must also be in scripts/build-windows-zig.sh (round 190xq).

The Windows release and CI builds do not read CMakeLists.txt: build-windows-zig.sh lists its own sources. A .cpp added to
CMake only builds and passes everywhere else, then fails the Windows link (undefined symbols): 190xe AlsDevicesLot7.cpp,
190xf LiveSoak.cpp, 190xm. A plain text compare, no build: every `src/....cpp` / `.c` path outside a `#` comment in
CMakeLists.txt must appear outside a comment in build-windows-zig.sh, except .mm files and the lines of
scripts/zig-sources-skip.txt. The unit suite has the same check (tests/ZigSources190xqTests.inc).

  scripts/check-zig-sources.py [repository root]      exit 1 and the missing paths when one is missing
"""
import pathlib
import re
import sys

PATH = re.compile(r"(?<![\w/.])(src/[\w/+.-]+\.(?:cpp|c))\b")


def paths(text):
    found = set()
    for line in text.splitlines():
        code = line.split("#", 1)[0]
        found.update(PATH.findall(code))
    return found


def main():
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent)
    cmake = paths((root / "CMakeLists.txt").read_text(errors="replace"))
    zig = paths((root / "scripts/build-windows-zig.sh").read_text(errors="replace"))
    skip = set()
    for line in (root / "scripts/zig-sources-skip.txt").read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            skip.add(line.split()[0])
    missing = sorted(p for p in cmake - zig - skip if (root / p).exists())
    if missing:
        print("check-zig-sources: in CMakeLists.txt but not in scripts/build-windows-zig.sh (the Windows link will fail):")
        for p in missing:
            print("  " + p)
        print("Add each to build-windows-zig.sh (APP_SOURCES / the core list), or to scripts/zig-sources-skip.txt with the reason.")
        return 1
    print(f"check-zig-sources: OK ({len(cmake)} CMake sources, {len(skip)} skipped on purpose)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
