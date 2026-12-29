#!/usr/bin/env bash
# Round 192a (#572): LYNX ended by force after a long session starts normally the next time, and only one that never finished starting
# is a safe start; the real LYNX by mouse and keys (for tools/ci-round-linux.sh; the rows: tests/round/longsession192a.py). Builds:
# 0.1.35.1 as published, LYNX_CI_BASE, this tree.
set -uo pipefail
{ sudo apt-get update -q; sudo apt-get install -y -q python3-pil inotify-tools; } > /dev/null 2>&1
work="$TMPDIR/longsession"; mkdir -p "$work/rel" "$work/clap"
cc -shared -fPIC -O2 -DLYNX_TEST_VIEW -Ithird_party/clap/include tools/testplugin/lynx_test_child.c -o "$work/clap/LYNX Test Child.clap" -ldl || exit 2
curl -fsSL -o "$work/rel.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz || { echo "no 0.1.35.1 to compare with"; exit 2; }
tar -C "$work/rel" -xzf "$work/rel.tar.gz"
REL_APP="$(find "$work/rel" -name LYNX -type f -perm -u+x | head -n 1)"; export REL_APP
WORK="$work" python3 tests/round/longsession192a.py
