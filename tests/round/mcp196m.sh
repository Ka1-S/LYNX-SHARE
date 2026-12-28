#!/usr/bin/env bash
# Round 196m (issue #465): LYNX's MCP server, as a person and an AI client use it. Run by scripts/ci-round-check.sh
# (tools/ci-round-linux.sh tests/round/mcp196m.sh with LYNX_CI_BASE=03aabe0b1f, i.e. 0.1.35.1 as BASE_APP).
# Each app (the base first, then the head) gets fresh profiles; rows go to $OUT/rows.txt as "<who> <row> PASS|FAIL <detail>".
#  1 discover   a real MCP client (tests/mcp/mcp_client.py) starts "<app> --mcp": server/discover + tools/list (2026-07-28),
#               and initialize + tools/list + ping (2025-11-25); stdout holds only MCP; it ends when stdin closes
#  9 nodisplay  the same with DISPLAY unset (an AI client started without a desktop session)
#  6 off        LYNX started as a person does, nothing turned on: no TCP/UDP listener of its process (ss), no MCP files,
#               and a tool call says LYNX is not reachable
#  2 switch     Settings (Ctrl+,), "Let AI assistants" typed into Find a setting, the outlined switch clicked with the mouse:
#               the record control/mcp.json (owner-only) and one listener, on 127.0.0.1 only
#  3 notes      add_notes (4 notes in pattern 0) through MCP, then Ctrl+S in LYNX: the saved file has them
#  4 tempo      set_tempo 128, Ctrl+S: the saved file has 128
#  5 undo       Ctrl+Z (keyboard) twice: the tempo, then the notes, come back as they were (each saved with Ctrl+S);
#               undo_change through MCP undoes its own change; after the person's own Ctrl+Z it refuses
#    switch-off the same switch clicked again: the record is deleted, no listener is left
#  8 security   project.edit / project.read refused on the MCP listener with its own token; the Remote API's token does not
#               open it and its token does not open the Remote API; a forged token fails; a record made readable by others
#               or a symlink is refused by the bridge; 200 calls at once: some refused as too many, LYNX still answers
# 10 sdk        the official MCP Python SDK (pip "mcp", on GitHub's machine only) lists the tools and reads the project
#  7 same       with MCP off, a start and quit leave no MCP file; the files that differ from the base are listed (files-off.diff)
# Pictures: $OUT/*.png (the strip, Settings). Red on the base is expected for 1, 2, 3, 4, 5, 8, 9, 10.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
root="$PWD"
client=(python3 -I "$root/tests/mcp/mcp_client.py")
rows=(python3 -I "$root/tests/mcp/rows196m.py")
demo="$root/resources/demos/LYNX Demo - Sunrise.lynx"
R="$OUT/rows.txt"; : > "$R"
row() { local who="$1" name="$2"; shift 2; local line; line="$("$@" 2>&1 | tail -n 1)"; printf '%s %s %s\n' "$who" "$name" "$line" | tee -a "$R"; }
note() { printf '%s %s %s\n' "$1" "$2" "$3" | tee -a "$R"; }
shot() { import -window root "$OUT/$1.png" 2> /dev/null; }

envfor() { echo "HOME=$1/home" "XDG_CONFIG_HOME=$1/home/.config" "LYNX_PROFILE_DIR=$1" "LYNX_TEST_MODE=1"; }
mcp() { # <who> <app> <profile> <name> <steps json> [timeout] [extra env...]
    local who="$1" app="$2" prof="$3" name="$4" steps="$5" to="${6:-30}"; shift 5; [[ $# -gt 0 ]] && shift
    mkdir -p "$prof/home/.config"
    printf '%s' "$steps" > "$OUT/$who-$name.steps.json"
    env $(envfor "$prof") "$@" "${client[@]}" --timeout "$to" --out "$OUT/$who-$name.json" --steps "$OUT/$who-$name.steps.json" \
        --stderr "$OUT/$who-$name.err" -- "$app" --mcp
}
start_app() { # <who> <app> <profile> [project]: LYNX on the X screen as a person starts it; sets pid, win
    mkdir -p "$3/home/.config"
    env $(envfor "$3") ${EXTRA_ENV:-} "$2" ${4:+"$4"} > "$OUT/$1-app.log" 2>&1 & pid=$!
    win=""
    for _ in $(seq 90); do
        sleep 1; win="$(xdotool search --onlyvisible --pid "$pid" --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -z "$win" ]] || break
    done
    sleep 15
}
stop_app() {
    kill "$pid" 2> /dev/null
    for _ in $(seq 30); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
listeners() { ss -Hltunp 2> /dev/null | grep "pid=$1," ; } # the TCP and UDP listening sockets of a process
focus() { xdotool windowactivate --sync "$win" 2> /dev/null; sleep 0.4; }
key() { focus; xdotool key "$@"; sleep 1.5; }

switch_on() { # <who> <profile>: Settings, find the switch, click it
    focus; xdotool key ctrl+comma; sleep 3; shot "$1-settings-open"
    xdotool type --delay 80 "Let AI assistants"; sleep 2.5; shot "$1-settings-found"
    local sw geo xy
    sw="$(xdotool getactivewindow 2> /dev/null)"
    geo="$(xwininfo -id "$sw" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x, y, w, h}')"
    if xy="$(python3 -I "$root/tests/mcp/ring.py" "$OUT/$1-settings-found.png" $geo)"; then
        xdotool mousemove $xy; sleep 0.4; xdotool click 1; sleep 2.5; shot "$1-settings-on"
    else
        echo "$1: no outlined match in Settings"
    fi
    xdotool key Escape; sleep 0.5; xdotool key Escape; sleep 1
}

one() { # <who> <app>
    local who="$1" app="$2" T; T="$(mktemp -d)"
    # --- 1 / 9: the client starts LYNX --mcp (no LYNX running) -------------------------------------------------------------
    local discover='[{"method":"server/discover"},{"method":"tools/list"}]'
    local legacy='[{"method":"initialize","legacy":true,"params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"lynx-legacy-client","version":"1"}}},{"notify":"notifications/initialized"},{"method":"tools/list","legacy":true},{"method":"ping","legacy":true}]'
    mcp "$who" "$app" "$T/p1" discover "$discover" 25; row "$who" discover "${rows[@]}" discover "$OUT/$who-discover.json"
    mcp "$who" "$app" "$T/p1" legacy "$legacy" 25; row "$who" legacy "${rows[@]}" legacy "$OUT/$who-legacy.json"
    (unset DISPLAY; mcp "$who" "$app" "$T/p1" nodisplay "$discover" 25); row "$who" nodisplay "${rows[@]}" discover "$OUT/$who-nodisplay.json"
    if [[ "$who" == head ]]; then # LYNX's own check of the same through real pipes (the one the Windows build runs too)
        (cd "$OUT" && env $(envfor "$T/p1") timeout 90 "$app" --mcpstdiotest "$OUT/$who-stdio.txt" > /dev/null 2>&1)
        note "$who" stdio-selfcheck "$(grep -q '^mcpstdio=OK' "$OUT/$who-stdio.txt" 2> /dev/null && echo PASS || echo FAIL) $(tr '\n' ';' < "$OUT/$who-stdio.txt" 2> /dev/null | cut -c1-200)"
    fi

    # --- 6: a person's start, nothing turned on ------------------------------------------------------------------------------
    start_app "$who" "$app" "$T/p2"
    shot "$who-start"
    local n; n="$(listeners "$pid" | wc -l)"; listeners "$pid" > "$OUT/$who-listeners-off.txt"
    note "$who" off-listeners "$([[ $n == 0 ]] && echo PASS || echo FAIL) $n listening sockets of LYNX's process"
    note "$who" off-files "$([[ ! -e "$T/p2/LYNX/control/mcp.json" && ! -e "$T/p2/LYNX/mcp-control.txt" ]] && echo PASS || echo FAIL) MCP files: $(ls "$T/p2/LYNX/control" "$T/p2/LYNX/mcp-control.txt" 2> /dev/null | tr '\n' ' ')"
    mcp "$who" "$app" "$T/p2" offcall '[{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}}]' 25
    row "$who" off-call "${rows[@]}" unreachable "$OUT/$who-offcall.json"
    stop_app
    (cd "$T/p2" && find . -type f | sort) > "$OUT/$who-files-off.txt"

    # --- 2: the switch, by mouse; 3 / 4 / 5 on a real project ---------------------------------------------------------------
    cp "$demo" "$T/song.lynx"
    start_app "$who" "$app" "$T/p3" "$T/song.lynx"
    switch_on "$who" "$T/p3"
    local rec="$T/p3/LYNX/control/mcp.json"
    local mode; mode="$(stat -c %a "$rec" 2> /dev/null)"
    listeners "$pid" > "$OUT/$who-listeners-on.txt"
    local lines; lines="$(wc -l < "$OUT/$who-listeners-on.txt")"
    local nonlocal; nonlocal="$(grep -vc ' 127\.0\.0\.1:' "$OUT/$who-listeners-on.txt")"
    note "$who" switch "$([[ -f "$rec" && "$mode" == 600 && $lines == 1 && $nonlocal == 0 ]] && echo PASS || echo FAIL) record mode ${mode:-none}, $lines listener(s), $nonlocal not on 127.0.0.1: $(tr -s ' ' < "$OUT/$who-listeners-on.txt" | cut -c1-120)"

    mcp "$who" "$app" "$T/p3" edit '[{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}},
        {"method":"tools/call","params":{"name":"add_notes","arguments":{"pattern":0,"channel":0,"notes":[{"key":84,"start":0,"length":0.5},{"key":86,"start":1,"length":0.5},{"key":88,"start":2,"length":0.5},{"key":89,"start":3,"length":0.5,"velocity":0.9}]}}},
        {"method":"tools/call","params":{"name":"set_tempo","arguments":{"bpm":128}}},{"sleep":2}]' 40
    shot "$who-strip-after-edit"
    row "$who" edit-calls "${rows[@]}" tool-ok "$OUT/$who-edit.json" 0 1 2
    local n0; n0="$("${rows[@]}" get "$OUT/$who-edit.json" 0 result.structuredContent.patterns.0.noteCount)"
    [[ "$n0" =~ ^[0-9]+$ ]] || n0=64
    key ctrl+s; sleep 2; cp "$T/song.lynx" "$OUT/$who-saved-1.lynx" 2> /dev/null
    row "$who" notes "${rows[@]}" project "$T/song.lynx" 128 0 $((n0 + 4)) 84 86 88 89
    row "$who" tempo "${rows[@]}" project "$T/song.lynx" 128 0 $((n0 + 4))
    key ctrl+z; key ctrl+s; sleep 2
    row "$who" undo-tempo "${rows[@]}" project "$T/song.lynx" 112 0 $((n0 + 4)) 84
    key ctrl+z; key ctrl+s; sleep 2
    row "$who" undo-notes "${rows[@]}" project "$T/song.lynx" 112 0 "$n0"
    shot "$who-after-undo"

    # undo_change undoes its own change; after the person's Ctrl+Z it refuses
    mcp "$who" "$app" "$T/p3" undo1 '[{"method":"tools/call","params":{"name":"add_notes","arguments":{"pattern":0,"channel":0,"notes":[{"key":90,"start":0,"length":1}]}}}]' 40
    local r1; r1="$("${rows[@]}" get "$OUT/$who-undo1.json" 0 result.structuredContent.revision)"
    mcp "$who" "$app" "$T/p3" undo2 "[{\"method\":\"tools/call\",\"params\":{\"name\":\"undo_change\",\"arguments\":{\"revision\":${r1:-0}}}}]" 40
    row "$who" undo-tool "${rows[@]}" tool-ok "$OUT/$who-undo2.json" 0
    key ctrl+s; sleep 2
    row "$who" undo-tool-file "${rows[@]}" project "$T/song.lynx" 112 0 "$n0"
    mcp "$who" "$app" "$T/p3" undo3 '[{"method":"tools/call","params":{"name":"add_notes","arguments":{"pattern":0,"channel":0,"notes":[{"key":91,"start":0,"length":1}]}}}]' 40
    local r2; r2="$("${rows[@]}" get "$OUT/$who-undo3.json" 0 result.structuredContent.revision)"
    key ctrl+z
    mcp "$who" "$app" "$T/p3" undo4 "[{\"method\":\"tools/call\",\"params\":{\"name\":\"undo_change\",\"arguments\":{\"revision\":${r2:-0}}}}]" 40
    row "$who" undo-refused "${rows[@]}" tool-error "$OUT/$who-undo4.json" 0 "Nothing was undone"
    key ctrl+s; sleep 2
    row "$who" undo-refused-file "${rows[@]}" project "$T/song.lynx" 112 0 "$n0"

    # --- 8: security ----------------------------------------------------------------------------------------------------------
    local link=(python3 -I "$root/tests/mcp/rawlink.py")
    if [[ -f "$rec" ]]; then
        note "$who" sec-project-edit "$("${link[@]}" --record "$rec" project.edit '{}' | grep -q 'Unsupported operation' && echo PASS || echo FAIL) $("${link[@]}" --record "$rec" project.edit '{}' | cut -c1-120)"
        note "$who" sec-project-read "$("${link[@]}" --record "$rec" project.read '{"limit":1024}' | grep -q 'Unsupported operation' && echo PASS || echo FAIL)"
        note "$who" sec-forged "$("${link[@]}" --record "$rec" --token "$(printf '%064d' 0)" status | grep -q 'AUTH-FAILED' && echo PASS || echo FAIL)"
        note "$who" sec-status "$("${link[@]}" --record "$rec" status | grep -q '"ok": true' && echo PASS || echo FAIL) (the right token works)"
        chmod 644 "$rec"
        mcp "$who" "$app" "$T/p3" sec-mode '[{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}}]' 25
        row "$who" sec-record-mode "${rows[@]}" tool-error "$OUT/$who-sec-mode.json" 0 "refused"
        chmod 600 "$rec"; mv "$rec" "$rec.real"; ln -s "$rec.real" "$rec"
        mcp "$who" "$app" "$T/p3" sec-link '[{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}}]' 25
        row "$who" sec-record-symlink "${rows[@]}" tool-error "$OUT/$who-sec-link.json" 0 "refused"
        rm -f "$rec"; mv "$rec.real" "$rec"
        local burst='[' i; for i in $(seq 200); do burst+='{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}},'; done
        burst+='{"sleep":3},{"method":"tools/call","params":{"name":"get_project_info","arguments":{}}}]'
        mcp "$who" "$app" "$T/p3" burst "$burst" 30
        local refused; refused="$(grep -o 'Too many requests' "$OUT/$who-burst.json" | wc -l)"
        local last; last="$("${rows[@]}" tool-ok "$OUT/$who-burst.json" 201 | cut -c1-4)"
        note "$who" sec-rate "$([[ $refused -gt 0 && "$last" == PASS ]] && kill -0 "$pid" && echo PASS || echo FAIL) $refused of 200 refused as too many; a call 3 s later: $last"
    else
        note "$who" security "FAIL no MCP record"
    fi

    # --- 10: the official Python SDK (on GitHub's machine) ---------------------------------------------------------------------
    if python3 -m venv "$T/venv" > /dev/null 2>&1 && "$T/venv/bin/pip" install -q mcp > "$OUT/$who-pip.log" 2>&1; then
        env $(envfor "$T/p3") timeout 60 "$T/venv/bin/python" "$root/tests/mcp/sdk_client.py" "$app" > "$OUT/$who-sdk.txt" 2>&1
        note "$who" sdk "$(tail -n 1 "$OUT/$who-sdk.txt" | grep -q '^PASS' && echo PASS || echo FAIL) $(tail -n 1 "$OUT/$who-sdk.txt" | cut -c1-200)"
    else
        note "$who" sdk "SKIP the SDK could not be installed ($(tail -n 1 "$OUT/$who-pip.log"))"
    fi
    # turned off the same way: the record goes, nothing listens
    switch_on "$who-off" "$T/p3"
    note "$who" switch-off "$([[ ! -e "$rec" && $(listeners "$pid" | wc -l) == 0 ]] && echo PASS || echo FAIL) record there: $([[ -e "$rec" ]] && echo yes || echo no), $(listeners "$pid" | wc -l) listener(s)"
    stop_app

    # Remote API and MCP tokens do not open each other's listener (both on: the Remote API by its start-up switch)
    EXTRA_ENV="LYNX_CONTROL_ENABLED=1" start_app "$who" "$app" "$T/p3"
    switch_on "$who-again" "$T/p3"
    local rapi="$T/p3/LYNX/control/connection.json"
    if [[ -f "$rec" && -f "$rapi" ]]; then
        note "$who" sec-cross-1 "$("${link[@]}" --record "$rec" --token-from "$rapi" status | grep -q 'AUTH-FAILED' && echo PASS || echo FAIL) (Remote API token on the MCP listener)"
        note "$who" sec-cross-2 "$("${link[@]}" --record "$rapi" --token-from "$rec" status | grep -q 'AUTH-FAILED' && echo PASS || echo FAIL) (MCP token on the Remote API listener)"
        note "$who" both-listeners "$([[ $(listeners "$pid" | wc -l) == 2 ]] && echo PASS || echo FAIL) $(listeners "$pid" | wc -l) listeners with both on"
    else
        note "$who" sec-cross "FAIL records: mcp $([[ -f "$rec" ]] && echo yes || echo no), remote $([[ -f "$rapi" ]] && echo yes || echo no)"
    fi
    stop_app
    rm -rf "$T"
}

[[ -z "${BASE_APP:-}" ]] || one base "$BASE_APP"
one head "$APP"
diff <(sed 's#^\./##' "$OUT/base-files-off.txt" 2> /dev/null) <(sed 's#^\./##' "$OUT/head-files-off.txt") > "$OUT/files-off.diff"
note both same-files "$(grep -qi mcp "$OUT/files-off.diff" && echo FAIL || echo PASS) settings files after a start with MCP off: $(grep -c '^[<>]' "$OUT/files-off.diff") names differ from the base, none of them MCP's (files-off.diff)"
python3 -I - "$R" "${BASE_APP:+base}" << 'PY' | tee "$OUT/verdict.txt"
import sys
rows = [l.rstrip("\n").split(" ", 3) for l in open(sys.argv[1]) if l.strip()]
bad = [r for r in rows if r[0] in ("head", "both") and len(r) > 2 and r[2] == "FAIL"]
for r in bad:
    print("FAIL", " ".join(r))
if sys.argv[2]:
    red = {r[1] for r in rows if r[0] == "base" and len(r) > 2 and r[2] == "FAIL"}
    need = {"discover", "legacy", "switch", "notes", "tempo"}
    print("base red on:", ", ".join(sorted(red)) or "nothing")
    for n in sorted(need - red):
        print("FAIL the base is not red on", n, "(this proves nothing there)"); bad.append(n)
    for n in ("off-listeners", "off-files"):
        if n in red:
            print("note: the base fails", n)
print("RESULT", "GREEN" if not bad else "RED")
sys.exit(1 if bad else 0)
PY
exit "${PIPESTATUS[0]}"
