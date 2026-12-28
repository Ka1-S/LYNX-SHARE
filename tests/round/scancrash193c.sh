#!/usr/bin/env bash
# Round 193c (JUCE fix 724): a plug-in that crashes while LYNX's scan child loads it. On Linux and macOS the child's crash read
# as exit code 0 (a clean end): the plug-in was blacklisted as "ended without an answer", its crash and code never said.
# LYNX's test CLAP "LYNX Test Crash" with LYNX_TEST_CRASH=load writes to a null pointer in clap_entry.init. A profile whose only
# plug-in folder holds it; LYNX started as a user starts it (its background scan at the start), ended with Alt+F4, twice.
# Read (only): the profile's scan-failures.log and plugins.xml (the known list with its blacklist).
# Green: after the first start the log names the plug-in as crashed with a signal's exit code (128 + N) (0.1.35.1 blacklists it too, as "ended
# without an answer": the crash and its code are what it could not say) and the known list has it blacklisted; the
# second start scans it no more (no new line). With LYNX_CI_BASE (0.1.35.1) the base's rows are printed beside it.
set -uo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
W="$(mktemp -d)"; mkdir -p "$W/plugins"
cc -shared -fPIC -O2 -I"$root/third_party/clap/include" "$root/tools/testplugin/lynx_test_crash.c" -o "$W/plugins/LYNX Test Crash.clap" || exit 2
start() { # <who> <app> <profile> <n>
    LYNX_TEST_CRASH=load LYNX_PROFILE_DIR="$3" "$2" > "$OUT/$1/lynx-$4.log" 2>&1 & local pid=$!
    sleep 40
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"
    [[ -n "$win" ]] && { xdotool windowactivate --sync "$win" 2> /dev/null; import -window root "$OUT/$1/start-$4.png"; xdotool key alt+F4; }
    for _ in $(seq 1 40); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
one() { # <who> <app>: 0 green, 1 red
    local who="$1" app="$2" prof log first second listed row=ok
    mkdir -p "$OUT/$who"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    echo "$W/plugins" > "$prof/LYNX/plugin-folders.txt"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window)
    log="$prof/LYNX/scan-failures.log"
    start "$who" "$app" "$prof" 1
    first="$(grep -c 'LYNX Test Crash' "$log" 2> /dev/null || echo 0)"
    cp "$log" "$OUT/$who/scan-failures-1.log" 2> /dev/null; cp "$prof/LYNX/plugins.xml" "$OUT/$who/plugins-1.xml" 2> /dev/null
    listed="$(grep -c 'BLACKLISTED.*LYNX Test Crash\|LYNX Test Crash.*BLACKLISTED\|<BLACKLISTED[^>]*Test Crash' "$prof/LYNX/plugins.xml" 2> /dev/null || echo 0)"
    start "$who" "$app" "$prof" 2
    second="$(grep -c 'LYNX Test Crash' "$log" 2> /dev/null || echo 0)"
    cp "$log" "$OUT/$who/scan-failures-2.log" 2> /dev/null
    local why; why="$(grep 'LYNX Test Crash' "$log" 2> /dev/null | head -n 1 | cut -d'|' -f3 | xargs)"
    # (the code of a signal: 128 + its number. The scan child's own crash guard ends it with SIGKILL after its report, so
    # the runner read 137, not 139: what counts is that a crash is named with its signal, not a clean end)
    [[ "$first" -ge 1 && "$why" =~ exit\ code\ 1(29|[3-5][0-9]) && "$listed" -ge 1 && "$second" -eq "$first" ]] || row=RED
    echo "$who: after start 1 the log names it $first time(s) (\"${why:-nothing}\"), blacklisted in plugins.xml: $listed; after start 2: $second line(s) -> $row" | tee -a "$OUT/table.txt"
    [[ $row == ok ]]
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
cat "$OUT/table.txt"
echo "== head $h, base ${BASE_APP:+$b}${BASE_APP:-not asked} (0 green, 1 red)"
exit $h
