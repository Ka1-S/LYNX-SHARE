#!/usr/bin/env bash
# Round 193a (#497, #447): MIDI controllers in the real window (src/Round193aCtrlCheck.inc) with pictures, and pictures of the
# handbook's two pages as a browser shows them.
set -u
timeout 600 "$APP" --round193actrltest "$OUT/report.txt" "$OUT/lynx" > "$OUT/app.log" 2>&1
code=$?
cat "$OUT/report.txt"
grep -q '^result=OK' "$OUT/report.txt"; rc=$?
echo "exit $code"
[[ $code == 0 ]] || rc=1

# with LYNX_CI_BASE = the commit before the marks' fix (SessionMixer.cpp): there exactly this one line has to be red
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 600 "$BASE_APP" --round193actrltest "$OUT/base.txt" "$OUT/base" > "$OUT/base.log" 2>&1
    red="$(grep '^FAIL' "$OUT/base.txt")"; echo "without the fix: ${red:-nothing red}" | tee -a "$OUT/summary.txt"
    [[ "$(grep -c '^FAIL' "$OUT/base.txt")" == 1 && "$red" == *"marked over another insert's"* ]] || rc=1
fi

# an output that never comes back, at quit: the process has to end by itself, soon after the report is written
LYNX_CTL_BLOCKED_QUIT=1 timeout 300 "$APP" --round193actrltest "$OUT/blocked.txt" > "$OUT/blocked.log" 2>&1; code=$?
late=$(( $(date +%s%3N) - $(date -r "$OUT/blocked.txt" +%s%3N) ))
echo "quit with a blocked output: exit $code, $late ms after the report" | tee -a "$OUT/summary.txt"
[[ $code == 0 && $late -lt 5000 ]] || rc=1

python3 website/_src/build.py | tail -n 1
browser="$(command -v google-chrome || command -v chromium || command -v chromium-browser || command -v firefox)"
if [[ -z "$browser" ]]; then
    echo "handbook pages: skipped, because there is no browser" | tee "$OUT/skipped.txt"
else
    python3 -m http.server 8193 --bind 127.0.0.1 --directory website > "$OUT/server.log" 2>&1 & server=$!
    sleep 2
    for page in connect-a-controller midi-controllers; do
        for size in 1280,4200 420,6400; do
            timeout 90 "$browser" --headless=new --no-sandbox --disable-gpu --hide-scrollbars --window-size="$size" --virtual-time-budget=6000 \
                --user-data-dir="$TMPDIR/browser-${size%,*}-$page" --screenshot="$OUT/$page-${size%,*}.png" "http://127.0.0.1:8193/wiki/$page/" > "$OUT/browser.log" 2>&1
        done
    done
    kill "$server"
    [[ -s "$OUT/connect-a-controller-1280.png" ]] || { echo "no picture of the page"; tail -n 5 "$OUT/browser.log"; rc=1; }
fi
exit "$rc"
