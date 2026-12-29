#!/usr/bin/env bash
# Round 192b: the engine goes while its rack is held for a real-time export's start (Linux, a LYNX built with AddressSanitizer).
#   exportheld192b.sh <LYNX built with -fsanitize=address> <out folder> [red]
# Green: the checker is in the program (proved by its own help), the rack was held, no report. "red" (the code without the repair): the report has to be there.
set -uo pipefail
app="$1"; out="$2"; want="${3:-green}"; mkdir -p "$out"; out="$(cd "$out" && pwd)"
[ "$(ASAN_OPTIONS=help=1 timeout 120 "$app" --version 2>&1 | grep -c 'detect_leaks')" -ge 1 ] || { echo "no memory checker in $app: nothing is proven"; exit 1; }
LYNX_EXPORTTWICE_ONLY=held LYNX_OFFLINE=1 LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$out/profile" ASAN_OPTIONS="log_path=$out/san:detect_leaks=0:abort_on_error=0:halt_on_error=0" \
  timeout 600 xvfb-run -a "$app" --exporttwicetest "$out/held.txt" > "$out/lynx.txt" 2>&1; echo "LYNX: exit $?"
cat "$out/held.txt"; grep -q "^ok   the engine goes while its rack is held" "$out/held.txt" || { echo "the rack was not held: nothing is proven"; exit 1; }
n=$(cat "$out"/san* 2> /dev/null | grep -c "ERROR: AddressSanitizer" || true); echo "reports: $n"; cat "$out"/san* 2> /dev/null | grep -A9 "ERROR: AddressSanitizer" | head -30
if [ "$want" = red ]; then cat "$out"/san* 2> /dev/null | grep -A12 "heap-use-after-free" | grep -q "waitForStart\|BounceAhead"; else [ "$n" = 0 ]; fi
