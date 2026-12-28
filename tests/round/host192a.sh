#!/usr/bin/env bash
# Round 192a: the hosting cases of --slowhost191ptest on Linux (tools/ci-round-linux.sh tests/round/host192a.sh).
#   host192a-j.sh runs the cases J alone, on a machine of its own. One report per group in $OUT. With a base app
#   (LYNX_CI_BASE) the same cases run there too, for comparison only.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
export VST3_SDK="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
bash scripts/ci-test-plugins.sh linux "$TMPDIR/plugins" > /dev/null || exit 2
export LYNX_TEST_SYNTH_VST3="$TMPDIR/plugins/LYNX Test Synth.vst3"
read -ra groups <<< "${CASES:-A,C,D G P Q H I K L M N B512}"
run() { # <app> <tag> <cases>
    local report="$OUT/$2-${3//,/}.txt" from=$SECONDS
    LYNX_PROFILE_DIR="$TMPDIR/profile-$2-${3//,/}" timeout 1500 "$1" --slowhost191ptest "$report" "$TMPDIR/plugins/LYNX Test Slow.clap" "$3" > "$OUT/$2-${3//,/}.log" 2>&1
    local rc=$?
    echo "== $2 $3: exit $rc, $((SECONDS - from)) s, $(grep -acE '^ *ok ' "$report") ok, $(grep -acE '^ *FAIL' "$report") failed"
    grep -aE '^ *FAIL' "$report"
    return $rc
}
bad=0
for g in "${groups[@]}"; do run "$APP" head "$g" || bad=1; done
LYNX_PROFILE_DIR="$TMPDIR/profile-busy" LYNX_SANDBOX_LOG="$OUT/busy.log" timeout 900 "$APP" --busyhost192atest "$OUT/busy.txt" "$TMPDIR/plugins/LYNX Test Slow.clap" > "$OUT/busy-run.log" 2>&1
cat "$OUT/busy.txt"; grep -q '^result=OK' "$OUT/busy.txt" || bad=1
LYNX_PROFILE_DIR="$TMPDIR/profile-rate" timeout 600 "$APP" --ratechangetest "$OUT/rate.txt" --plugin "$LYNX_TEST_SYNTH_VST3" > "$OUT/rate.log" 2>&1
cat "$OUT/rate.txt"; grep -q '^result=OK' "$OUT/rate.txt" || bad=1
if [[ -n "${BASE_APP:-}" ]]; then for g in "${groups[@]}"; do run "$BASE_APP" base "$g"; done; fi
exit $bad
