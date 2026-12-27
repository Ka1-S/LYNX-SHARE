#!/usr/bin/env bash
# Round 192e (issue #493, PR #585): audio clips edited while they play, through the program's own way (AudioEngine::publishSong),
# not a snapshot a test hands over itself. Red on the base (the engine handed no Playlist on), green on the head.
set -uo pipefail
bad=0
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    LYNX_PROFILE_DIR="$TMPDIR/p-engine-$v" timeout 1500 "$app" --round190untest "$OUT/$v-engine.txt" 20 > "$OUT/$v-engine.log" 2>&1
    echo "== $v, the engine's own publishes"; grep "E: " "$OUT/$v-engine.txt" | cut -c1-260
done
[[ $(grep -c "^ok   E: " "$OUT/head-engine.txt") -ge 10 ]] || { echo "the check didn't run whole"; bad=1; }
grep -q "^FAIL E: " "$OUT/head-engine.txt" && bad=1
if [[ -n "${BASE_APP:-}" ]]; then
    grep -q "^FAIL E: a sounding clip is deleted" "$OUT/base-engine.txt" || { echo "the base was not red"; bad=1; }
fi
exit $bad
