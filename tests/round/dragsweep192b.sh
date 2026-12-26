#!/usr/bin/env bash
# The drag sweep of round 192b as a check for tools/ci-round-linux.sh: every knob, fader and value is dragged with the button
# down; one that shows its new state only at the release ("after") fails. In parts side by side: each mostly waits for timers.
set -uo pipefail
pids=()
one() { # <name> <arguments...>
    local name="$1"; shift
    mkdir -p "$OUT/$name" "$TMPDIR/$name/cfg" "$TMPDIR/$name/prof"
    env HOME="$TMPDIR/$name" XDG_CONFIG_HOME="$TMPDIR/$name/cfg" LYNX_PROFILE_DIR="$TMPDIR/$name/prof" \
        timeout -k 5 2400 "$APP" --dragsweep192b "$OUT/$name/r.tsv" "$@" > "$OUT/$name/out.txt" 2>&1 & pids+=($!)
}
for k in 1 2 3 4; do one "fx$k" fx - "$k/4"; done
for k in 1 2 3; do one "inst$k" inst - "$k/3"; done
one main1 main "rack,piano roll"; one main2 main playlist; one main3 main mixer; one main4 main "clip-launch,simple"
for p in "${pids[@]}"; do wait "$p"; done
cat "$OUT"/*/r.tsv | grep -v '^#' | grep -v '^window' > "$OUT/all.tsv"
cut -f5 "$OUT/all.tsv" | sort | uniq -c
rows="$(wc -l < "$OUT/all.tsv")"
echo "rows $rows"
awk -F'\t' '$5 == "after"' "$OUT/all.tsv"
[[ "$rows" -gt 1000 ]] && ! awk -F'\t' '$5 == "after" { f = 1 } END { exit !f }' "$OUT/all.tsv"
