#!/usr/bin/env bash
# Round 197a, research row 10: LYNX SHARE under the New Session Manager, driven by its real server (nsmd) over OSC as NSM's own
# windows drive it: a new session, LYNX added (nsmd starts it with NSM_URL), Save, Close (nsmd ends it with SIGTERM), Open
# again. Red: LYNX does not answer the open (no project in the client's folder), does not save when asked, does not end at
# Close, or does not open its project again. The release and the base do not speak NSM (their red is shown, expected).
set -uo pipefail
. tests/round/lib197a.sh
install197a new-session-manager
release197a
command -v nsmd > /dev/null || { echo "no nsmd: nothing is known"; echo "nsm197a: skipped, because nsmd could not be installed" > "$OUT/skipped.txt"; exit 0; }
here="$PWD/tests/round"
osc() { python3 -I "$here/nsm197a.py" "$port" "$@"; }
bad=0; port=15197
while read -r who app; do
    root="$TMPDIR/nsm-$who"; home="$TMPDIR/nsmhome-$who"; mkdir -p "$root" "$home/.config" "$home/profile" "$TMPDIR/nsmbin-$who"
    # (nsmd starts clients by their executable's name, from PATH: a small wrapper gives this LYNX a fresh profile)
    printf '#!/bin/sh\nexec env HOME="%s" XDG_CONFIG_HOME="%s/.config" LYNX_PROFILE_DIR="%s/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 "%s" "$@"\n' \
        "$home" "$home" "$home" "$app" > "$TMPDIR/nsmbin-$who/LYNX"
    chmod +x "$TMPDIR/nsmbin-$who/LYNX"
    PATH="$TMPDIR/nsmbin-$who:$PATH" nsmd --osc-port "$port" --session-root "$root" > "$OUT/$who-nsmd.log" 2>&1 & nsmd=$!
    sleep 2
    osc 3 /nsm/server/new "song" > "$OUT/$who-new.txt"
    osc 40 /nsm/server/add LYNX > "$OUT/$who-add.txt"
    shot197a "$who-nsm-added"
    file="$(find "$root/song" -name '*.lynx' 2> /dev/null | head -n 1)"
    echo "$who: project after add: ${file:-none}"
    before="$( [[ -n "$file" ]] && stat -c %Y "$file")"
    sleep 2
    osc 20 /nsm/server/save > "$OUT/$who-save.txt"
    after="$( [[ -n "$file" ]] && stat -c %Y "$file")"
    lynx="$(pgrep -nx LYNX || true)"
    osc 20 /nsm/server/close > "$OUT/$who-close.txt"
    sleep 3
    still=0; [[ -n "$lynx" ]] && kill -0 "$lynx" 2> /dev/null && still=1
    osc 40 /nsm/server/open "song" > "$OUT/$who-open.txt"
    reopened="$(pgrep -nx LYNX || true)"
    shot197a "$who-nsm-reopened"
    osc 20 /nsm/server/close > /dev/null
    sleep 3; kill "$nsmd" 2> /dev/null; wait "$nsmd" 2> /dev/null
    for p in $(pgrep -x LYNX); do kill -9 "$p"; done
    echo "--- $who nsmd log:"; tail -n 40 "$OUT/$who-nsmd.log"
    for f in add save close open; do echo "$who $f replies: $(paste -sd'|' "$OUT/$who-$f.txt")"; done
    if [[ "$who" == head ]]; then
        [[ -n "$file" ]] || { echo "FAIL head: no project in the client's folder after the open"; bad=1; continue; }
        [[ "$file" == "$root/song/"*"/"*.lynx ]] || { echo "FAIL head: the project is not inside the client's own folder: $file"; bad=1; }
        grep -qi 'client.*saved\|save.*ok\|Saved' "$OUT/head-nsmd.log" "$OUT/head-save.txt" || [[ "$after" != "$before" ]] || { echo "FAIL head: the save left the file as it was"; bad=1; }
        [[ "$still" == 0 ]] || { echo "FAIL head: LYNX still runs after Close"; bad=1; }
        [[ -n "$reopened" ]] || { echo "FAIL head: no LYNX after the session was opened again"; bad=1; }
        grep -q 'Opened' "$OUT/head-nsmd.log" || echo "note: nsmd's log does not repeat LYNX's 'Opened' reply"
    else
        [[ -z "$file" ]] && echo "$who: made no project for NSM (expected)" || echo "$who: made a project?"
    fi
done < <(apps197a)
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
