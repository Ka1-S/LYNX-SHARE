#!/usr/bin/env bash
# Round 192a2 (#556): a slow plug-in in LYNX as a user has it: the real program, mouse, keys and window manager, no call into LYNX
# (tools/ci-round-linux.sh tests/round/slowreal192a.sh). The rows and what each asks: tests/round/slowreal192a.py.
# Builds side by side: rel = 0.1.35.1 as published, base = LYNX_CI_BASE when asked for, head = this tree.
# env: ROWS (names, separated by spaces; none: all), BUILDS
set -uo pipefail
python3 -c 'import PIL' 2> /dev/null || { sudo apt-get update -q && sudo apt-get install -y -q python3-pil; } > /dev/null 2>&1
command -v jackd > /dev/null || { sudo apt-get update -q; sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q jackd2; } > /dev/null 2>&1 # (the row held)
work="$TMPDIR/slowreal"; mkdir -p "$work/clap" "$work/rel"
tag=v0.1.35.1-beta
curl -fsSL -o "$work/rel.tar.gz" "https://github.com/Ka1-S/LYNX-SHARE/releases/download/$tag/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz" || { echo "no $tag to compare with"; exit 2; }
tar -C "$work/rel" -xzf "$work/rel.tar.gz"
REL_APP="$(find "$work/rel" -name LYNX -type f -perm -u+x | head -n 1)"; export REL_APP
# the slow plug-in as an instrument and as an effect, and a slow machine: a plug-in's process that starts late (SLOWEXEC_MS)
cc -shared -fPIC -O2 -Ithird_party/clap/include tools/testplugin/lynx_test_slow.c -o "$work/clap/LYNX Test Slow.clap" &&
cc -shared -fPIC -O2 -Ithird_party/clap/include -DLYNX_TEST_SLOW_EFFECT tools/testplugin/lynx_test_slow.c -o "$work/clap/LYNX Test Slow FX.clap" &&
cc -shared -fPIC -O2 tests/round/slowexec192a.c -o "$work/slowexec.so" -ldl || exit 2
WORK="$work" python3 tests/round/slowreal192a.py
