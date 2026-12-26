#!/usr/bin/env bash
# Round 192a: LYNX ended in every way it can meet, and what its next start says; the newest release beside this build
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
sudo apt-get install -y -q openbox wmctrl > /dev/null || exit 2
mkdir -p "$TMPDIR/rel" "$TMPDIR/a" "$TMPDIR/b"
curl -sSfL -o "$TMPDIR/rel/lynx.tar.gz" "$(curl -sSf "https://api.github.com/repos/$GITHUB_REPOSITORY/releases?per_page=1" | grep -o 'https://[^"]*-linux-x86_64.tar.gz' | head -n 1)" && tar -C "$TMPDIR/rel" -xzf "$TMPDIR/rel/lynx.tar.gz"
old="$(find "$TMPDIR/rel" -name LYNX -type f -perm -u+x | head -n 1)"; ok=0
[ -n "$old" ] && python3 tests/round/endings192a.py "$old" released "$TMPDIR/a" | tee "$OUT/released.txt"
python3 tests/round/endings192a.py "$APP" now "$TMPDIR/b" | tee "$OUT/now.txt"; [ "${PIPESTATUS[0]}" = 0 ] || ok=1
for l in 'now | SIGINT .*ended by SIGINT' 'now | SIGKILL .*last sign of life' 'now | out of memory .*for lack of memory' 'now | computer restarted .*started again'; do
  grep -q "$l" "$OUT/now.txt" || { echo "FAIL not found: $l"; ok=1; }
done
exit $ok
