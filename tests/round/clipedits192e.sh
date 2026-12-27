#!/usr/bin/env bash
# Round 192e (issue #493, PR #585): audio clips edited while they play, through the program's own way (AudioEngine::publishSong),
# not a snapshot a test hands over itself. Red on the base (the engine handed no Playlist on), green on the head.
set -uo pipefail
bad=0
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    LYNX_PROFILE_DIR="$TMPDIR/p-engine-$v" timeout 1500 "$app" --round190untest "$OUT/$v-engine.txt" 20 > "$OUT/$v-engine.log" 2>&1
    echo "== $v, the engine's own publishes"; grep -E "[ER]: " "$OUT/$v-engine.txt" | cut -c1-260
done
[[ $(grep -c "^ok   E: " "$OUT/head-engine.txt") -ge 32 ]] || { echo "the check didn't run whole"; bad=1; }
grep -q "^FAIL [ER]: " "$OUT/head-engine.txt" && bad=1
if [[ -n "${BASE_APP:-}" ]]; then
    grep -q "^FAIL E: ${BASE_RED:-a sounding clip is deleted}" "$OUT/base-engine.txt" || { echo "the base was not red: E"; bad=1; }
fi
# the same with real mouse and key events, what is played written to a file (a screen of its own, Xvfb :98)
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    for ahead in 1 0; do
        timeout 900 python3 -I tests/round/clipedits192e.py "$app" "$OUT/mouse" "$v-ahead$ahead" "$ahead" | cut -c1-260
        rc=${PIPESTATUS[0]}
        [[ $v == base || $rc == 0 ]] || bad=1
        [[ $v == head ]] || for c in delete delete-track split-at-silence drag-onto-muted-track drag-past-the-play-head drag-sideways delete-another-clip drag-another-clip; do
            grep -q "^FAIL $c: " "$OUT/mouse/$v-ahead$ahead.txt" || { echo "the base was not red: $c, render ahead $ahead"; bad=1; }
        done
    done
done
# other projects: saved by LYNX 0.1.31, from before clips had ids, and two clips with one id
for kind in old no-ids same-ids; do
    CLIPEDITS_SONG=$kind timeout 900 python3 -I tests/round/clipedits192e.py "$APP" "$OUT/mouse" "head-$kind" 1 \
        delete split-at-silence drag-sideways drag-to-another-track delete-another-clip drag-another-clip | cut -c1-260
    [[ ${PIPESTATUS[0]} == 0 ]] || bad=1
done
# Split at silence into 40 pieces with the song position in the 30th, a clip with a fade-out, and two clips the same stacked
# (both split): Ctrl+Z (and Ctrl+Y) while it
# sounds (round 192e, 192d's reading); the base only told
for kind in pieces fade-out stacked; do
    for v in base head; do
        app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
        [[ -n "$app" ]] || continue
        CLIPEDITS_SONG=$kind timeout 900 python3 -I tests/round/clipedits192e.py "$app" "$OUT/mouse" "$v-$kind" 1 split-at-silence | cut -c1-260
        [[ $v == base || ${PIPESTATUS[0]} == 0 ]] || bad=1
    done
done
exit $bad
