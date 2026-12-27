#!/usr/bin/env bash
# The gold gate (round 190xq, audit 0.1.35 L-goldRenders: it lived in the coordinator's folder and needed FL Studio).
# Every project of a list is exported with `LYNX --export` and the WAV's hash compared with a baseline: the renders that
# should not change, did not. Moved from the coordinator's gold.sh (rounds 190wp / 190wr, rollup 0.1.34) with the list as
# data, FL Studio's folder as a parameter, and projects without their data skipped with a note.
#
#   scripts/gold-gate.sh <LYNX> <out folder> [--list <list.tsv>] [--baseline <baseline.txt>] [--update]
#
#   --list      tests/gold/gold-list.tsv (default: the 35 of the release checklist; FL demos, FL render tests, one .lynx, 3 Live sets)
#               or tests/gold/ci-list.tsv (CI: the repository's demos and core/PerfProjects.h's synthetic songs)
#   --baseline  "<12-hex md5 prefix> <file name>" lines (default tests/gold/baseline-local.txt = the 0.1.34 release)
#   --update    write the run's hashes into the baseline file (after the owner approved every CHANGED render)
# env: FL_DIR (FL Studio's install folder; fl-* rows are skipped without it), GOLD_EXTRA (':'-separated project files for
#      the list's "extra" rows), TMO (seconds per export, default 1800), GOLD_ONLY (a grep -E pattern of names to run),
#      GOLD_PLUGINS (':'-separated plugin files for the list's "hosted" rows: a repository project with a hosted plugin,
#      exported with `--plugin <file>` for each; without it those rows are SKIPPED; round 191h, L-goldRenders 29b134),
#      plus LD_LIBRARY_PATH / DISPLAY as LYNX needs them (an export opens no window and needs no display).
# Each export starts with an empty profile and render cache (<out>/run). A hash that differs keeps its evidence in
# <out>/gold-mismatch/ (the WAV, LYNX's output, an index line). <out>/gold.txt: one line per project, then the total.
# Exit: 0 when nothing CHANGED or failed (NEW = no baseline line yet, SKIPPED = no data: listed, not failures), else 1.
set -uo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
app="$(readlink -f "$1")"; out="$2"; shift 2
list="$here/tests/gold/gold-list.tsv"; baseline="$here/tests/gold/baseline-local.txt"; update=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --list) list="$2"; shift 2 ;;
        --baseline) baseline="$2"; shift 2 ;;
        --update) update=1; shift ;;
        *) echo "gold-gate: unknown argument $1" >&2; exit 2 ;;
    esac
done
[[ -x "$app" ]] || { echo "gold-gate: no LYNX binary at $app" >&2; exit 2; }
mkdir -p "$out"; out="$(cd "$out" && pwd)"
report="$out/gold.txt"; : > "$report"
run="$out/run"; gen="$out/generated"; mismatch="$out/gold-mismatch"
mkdir -p "$run" "$gen"

expected() { # <file name> -> the baseline's hash or nothing
    [[ -f "$baseline" ]] || return 0
    awk -v b="$1" '{ sub(/\r$/, "") } /^#/ { next } { n = $0; sub(/^[0-9a-f]+ /, "", n); if (n == b) { print $1; exit } }' "$baseline"
}
locate() { # <kind> <name> -> the project file, or nothing (and the reason on fd 3)
    local kind="$1" name="$2" f=""
    case "$kind" in
        fl-demo)
            [[ -n "${FL_DIR:-}" && -d "$FL_DIR/Data/Demo projects" ]] || { echo "no FL_DIR" >&3; return 0; }
            f="$(find "$FL_DIR/Data/Demo projects" -name "$name" -type f 2>/dev/null | grep -v Render | head -1)" ;;
        fl-render)
            [[ -n "${FL_DIR:-}" && -d "$FL_DIR/Data/System/Render tests" ]] || { echo "no FL_DIR" >&3; return 0; }
            f="$(find "$FL_DIR/Data/System/Render tests" -name "$name" -type f 2>/dev/null | head -1)" ;;
        extra)
            local IFS=':'
            for p in ${GOLD_EXTRA:-}; do [[ "$(basename "$p")" == "$name" && -f "$p" ]] && f="$p"; done
            [[ -n "$f" ]] || { echo "not in GOLD_EXTRA" >&3; return 0; } ;;
        repo) f="$here/$name" ;;
        hosted) # (round 191h) a repository project that plays a plugin file of GOLD_PLUGINS (CI builds the test plugins)
            [[ -n "${GOLD_PLUGINS:-}" ]] || { echo "no GOLD_PLUGINS" >&3; return 0; }
            f="$here/$name" ;;
        perf)
            if [[ ! -f "$gen/$name.lynx" ]]; then
                # (core/PerfProjects.h: the same code makes the same song, bit for bit)
                LYNX_PROFILE_DIR="$run/perfgen-profile" XDG_CACHE_HOME="$run/perfgen-cache" LYNX_TEST_MODE=1 \
                    "${limit[@]}" "$app" --perfgen "$gen" "$gen/perfgen-$name.txt" "$name" > "$gen/perfgen-$name.out" 2>&1
            fi
            f="$(find "$gen" -maxdepth 2 -name "$name.lynx" -type f | head -1)" ;;
        *) echo "unknown kind $kind" >&3; return 0 ;;
    esac
    [[ -n "$f" && -f "$f" ]] && echo "$f" || echo "not found" >&3
}

# (round 190zt, audit L-goldRenders ad32db: the same script on the Windows runner's Git Bash and on macOS) the time limit
# and the lower priority where the system has them: macOS has no `timeout`, a Git Bash may lack `nice`
limit=()
if command -v timeout > /dev/null; then limit=(timeout -k 30 "${TMO:-1800}"); elif command -v gtimeout > /dev/null; then limit=(gtimeout -k 30 "${TMO:-1800}"); fi
command -v nice > /dev/null && limit+=(nice -n 10)

k=0; changed=0; identical=0; new=0; skipped=0; failed=0; hashes=()
while IFS=$'\t' read -r -u 4 kind name; do
    name="${name%$'\r'}" # (round 190zt: a Windows checkout's list has CRLF lines; the CR made every row "not found")
    [[ -z "$kind" || "$kind" == \#* ]] && continue
    [[ -n "${GOLD_ONLY:-}" ]] && ! grep -qE "$GOLD_ONLY" <<< "$name" && continue
    k=$((k + 1))
    base="$(basename "$name")"; [[ "$kind" == perf ]] && base="$name.lynx"
    why="$({ f="$(locate "$kind" "$name")"; echo "FILE:$f"; } 3>&1)"
    file="$(sed -n 's/^FILE://p' <<< "$why")"; why="$(grep -v '^FILE:' <<< "$why" | head -1)"
    g="$(expected "$base")"
    if [[ -z "$file" ]]; then
        echo "$k base ${g:--} head - SKIPPED ($why) $base" | tee -a "$report"; skipped=$((skipped + 1)); continue
    fi
    # an empty profile and render cache for every export (no cached render can hide a change)
    find "$run" -mindepth 1 -delete 2>/dev/null
    mkdir -p "$run/profile" "$run/cache" "$run/config" "$run/home"
    wav="$run/head.wav"
    # FL's data when FL_DIR is given (FL's own instruments read their samples / presets from it, as the release baseline
    # did), else none at all (LYNX_NO_FL: a CI runner and a desktop with FL installed render the same)
    if [[ -n "${FL_DIR:-}" ]]; then flenv=(LYNX_FL_INSTALL="$FL_DIR"); else flenv=(LYNX_NO_FL=1); fi
    plugargs=()
    if [[ "$kind" == hosted ]]; then IFS=':' read -r -a plugs <<< "$GOLD_PLUGINS"; for p in "${plugs[@]}"; do plugargs+=(--plugin "$p"); done; fi
    env -u LYNX_FL_INSTALL -u LYNX_NO_FL HOME="$run/home" LYNX_PROFILE_DIR="$run/profile" XDG_CACHE_HOME="$run/cache" XDG_CONFIG_HOME="$run/config" \
        LYNX_TEST_MODE=1 "${flenv[@]}" "${limit[@]}" "$app" --export "$file" "$wav" ${plugargs[@]+"${plugargs[@]}"} > "$out/last-export.out" 2>&1
    rc=$?
    if command -v md5sum > /dev/null; then h="$(md5sum < "$wav" 2>/dev/null | cut -c1-12)"; else h="$(md5 -q "$wav" 2>/dev/null | cut -c1-12)"; fi
    [[ -s "$wav" ]] || h=""
    if [[ -z "$h" ]]; then status="FAILED (export rc=$rc, no WAV)"; failed=$((failed + 1))
    elif [[ $rc -ge 128 ]]; then status="FAILED (export rc=$rc: it crashed after the WAV)"; failed=$((failed + 1))
    elif [[ -z "$g" ]]; then status=NEW; new=$((new + 1))
    elif [[ "$h" == "$g" ]]; then status=IDENTICAL; identical=$((identical + 1))
    else status=CHANGED; changed=$((changed + 1)); fi
    echo "$k base ${g:--} head ${h:--} $status $base" | tee -a "$report"
    [[ -n "$h" ]] && hashes+=("$h $base")
    if [[ "$status" != IDENTICAL && "$status" != NEW ]]; then
        mkdir -p "$mismatch"; sb="$(tr -c 'A-Za-z0-9.\n' '_' <<< "$base")"
        [[ -s "$wav" ]] && cp "$wav" "$mismatch/$sb-$h.wav"
        cp "$out/last-export.out" "$mismatch/$sb-${h:-none}.out"
        echo "$(date '+%F %T') $base: hash ${h:-none} (expected ${g:-none}), export rc=$rc, wav $(wc -c < "$wav" 2>/dev/null | tr -d ' ' || echo 0) bytes" >> "$mismatch/index.txt"
    fi
    find "$run" -name head.wav -delete
done 4< "$list"
echo "GOLD DONE $(date +%T) identical $identical changed $changed new $new skipped $skipped failed $failed (of $k)" | tee -a "$report"

if [[ "$update" == 1 ]]; then
    tmp="$(mktemp)"
    { grep '^#' "$baseline" 2>/dev/null; awk '!/^#/' "$baseline" 2>/dev/null | while read -r hash rest; do
          printf '%s\n' "${hashes[@]}" | grep -qF " $rest" || echo "$hash $rest"; done
      printf '%s\n' "${hashes[@]}"; } > "$tmp"
    mv "$tmp" "$baseline"
    echo "gold-gate: $baseline updated with ${#hashes[@]} hashes"
fi
[[ $changed -eq 0 && $failed -eq 0 ]]
