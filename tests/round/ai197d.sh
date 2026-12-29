#!/usr/bin/env bash
# Round 197d: the in-app AI assistant, as a person uses it. Run by scripts/ci-round-check.sh (tools/ci-round-linux.sh
# tests/round/ai197d.sh with LYNX_CI_BASE=03aabe0b1f, i.e. 0.1.35.1 as BASE_APP). A FAKE Anthropic-compatible server
# (tests/ai/fake_anthropic.py) on 127.0.0.1 scripts the model's side; LYNX reaches it only through LYNX_AI_BASE_URL, which
# LYNX honours only with LYNX_TEST_MODE=1. Every click and key below is a real X event (xdotool); the panel logs where its
# controls are (LYNX_TEST_MODE) so the clicks land on them. Rows go to $OUT/rows.txt as "<who> <row> PASS|FAIL <detail>".
#  off        LYNX started as a person does, no key: no request reaches the server, no assistant file is written
#  setup      Settings (Ctrl+,), "AI assistant" typed into Find a setting, "Set up the AI assistant..." clicked, the key typed
#             into its field and Save key clicked: the key file is in the owner-only folder (0700 / 0600)
#  testkey    Test key clicked: "The key works."
#  open       Alt+F1 opens the panel (FL's Gopher key)
#  edit       the prompt typed and Send clicked: the fake model reads the project, adds 4 notes and sets 128 BPM; Ctrl+S: the
#             saved project has 4 more notes in pattern 0 and 128 BPM; the panel lists both changes with Undo
#  shape      what LYNX sent: anthropic-version 2026-10-21, the key, stream, effort medium, no thinking field, both cache
#             breakpoints, server-side fallback, the MCP server's exact tool list, append-only history, the thinking block
#             with its signature sent back, one tool_result per tool_use
#  undo       Undo clicked on the tempo row, then on the notes row; Ctrl+S: the project is as before the assistant
#  deny       "[remove]": the assistant asks before removing notes; Deny clicked; nothing removed, the model is told so
#  remove     the same with Allow: one note goes; the row says "1 removed, N in all" (notes-words: "4 added, N in all")
#  refusal    "[refuse]": the panel says the model declined, and starts a new conversation
#  fallback   "[fallback]": a refusal partway, another model continues; the fallback block goes back in the next request
#  stop       "[slow]": Stop clicked; the panel says Stopped, the request's connection is closed
#  wrongkey   a wrong key saved: Test key says the key was refused (401), and a message gets the same clean error
#  secret     the key appears in no log, no project, and Settings > Export (a real export through the menu) holds neither
#             ai-assistant file
#  offline    LYNX_OFFLINE=1: Send says offline mode is on; no request reaches the server
# Red on the base is expected for every row but off.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
root="$PWD"
rows=(python3 -I "$root/tests/ai/rows197d.py")
demo="$root/resources/demos/LYNX Demo - Sunrise.lynx"
R="$OUT/rows.txt"; : > "$R"
KEY="sk-ant-test-$RANDOM$RANDOM-197d"
note() { printf '%s %s %s\n' "$1" "$2" "$3" | tee -a "$R"; }
row() { local who="$1" name="$2"; shift 2; local line; line="$("$@" 2>&1 | tail -n 1)"; note "$who" "$name" "$line"; }
shot() { import -window root "$OUT/$1.png" 2> /dev/null; }

python3 -I "$root/tests/ai/fake_anthropic.py" --key "$KEY" --log "$OUT/requests.jsonl" --port-file "$OUT/port.txt" > "$OUT/fake.log" 2>&1 & fake=$!
trap 'kill $fake 2> /dev/null' EXIT
for _ in $(seq 20); do [[ -s "$OUT/port.txt" ]] && break; sleep 0.5; done
BASE_URL="http://127.0.0.1:$(cat "$OUT/port.txt")"

envfor() { echo "HOME=$1/home" "XDG_CONFIG_HOME=$1/home/.config" "LYNX_PROFILE_DIR=$1" "LYNX_TEST_MODE=1" "LYNX_AI_BASE_URL=$BASE_URL" "LYNX_FILE_DIALOG=juce"; }
start_app() { # <who> <app> <profile> [project]
    mkdir -p "$3/home/.config" "$3/home/Documents" # (a home as desktops have it: Export settings starts in ~/Documents)
    env -u LYNX_OFFLINE $(envfor "$3") ${EXTRA_ENV:-} "$2" ${4:+"$4"} > "$OUT/$1-app.log" 2>&1 & pid=$!
    win=""
    for _ in $(seq 90); do
        sleep 1; win="$(xdotool search --onlyvisible --pid "$pid" --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -z "$win" ]] || break
    done
    sleep 15
    LOG="$3/LYNX/test-mode.log"
}
stop_app() {
    kill "$pid" 2> /dev/null
    for _ in $(seq 30); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
focus() { xdotool windowactivate --sync "$win" 2> /dev/null; sleep 0.4; }
winrect() { # <window id> -> "x y w h" on the screen (xdotool: the runners have no xwininfo)
    xdotool getwindowgeometry --shell "$1" 2> /dev/null | awk -F= '/^X=/{x=$2} /^Y=/{y=$2} /^WIDTH=/{w=$2} /^HEIGHT=/{h=$2} END{if (w) print x, y, w, h}'
}
settings_win() { # <who> -> the Settings window's id: the visible window of LYNX named "Settings" with the smallest area
    # (round 197d: `search --name '^Settings$' | head -n 1` gave a window as big as the main one on the runner, so ring.py
    #  searched the main window and picked the Find box; every candidate is now logged to clicks.txt)
    local id name r best="" area barea=0 w h
    for id in $(xdotool getactivewindow 2> /dev/null) $(xdotool search --onlyvisible --pid "$pid" "" 2> /dev/null); do
        name="$(xdotool getwindowname "$id" 2> /dev/null)"; r="$(winrect "$id")"
        echo "$1 window candidate $id '$name' $r" >> "$OUT/clicks.txt"
        [[ "$name" == "Settings" && -n "$r" ]] || continue
        read -r _ _ w h <<< "$r"; area=$(( w * h ))
        (( w > 200 && h > 200 )) || continue
        if [[ -z "$best" ]] || (( area < barea )); then best="$id"; barea=$area; fi
    done
    echo "$best"
}
close_named() { # <who> <window name>: each visible LYNX window of that name gets the keyboard and an Escape (logged)
    local id n
    for id in $(xdotool search --onlyvisible --pid "$pid" "" 2> /dev/null); do
        n="$(xdotool getwindowname "$id" 2> /dev/null)"; [[ "$n" == "$2" ]] || continue
        xdotool windowactivate --sync "$id" 2> /dev/null; sleep 0.4; xdotool key Escape; sleep 0.8
        echo "$1 closed '$2' ($id) with Escape" >> "$OUT/clicks.txt"
    done
}
click_at() { xdotool mousemove $1 $2; sleep 0.3; xdotool click 1; sleep 1; }
click() { # <control name>: a real click on a control the panel logged
    local xy; xy="$("${rows[@]}" place "$LOG" "$1" "${2:-20}")" || { echo "no place for $1"; return 1; }
    click_at $xy
}
typein() { xdotool type --delay 40 "$1"; sleep 0.5; }
save() { focus; xdotool key ctrl+s; sleep 3; }
send() { # <who> <step> <text>: types into the panel's box and clicks Send
    click input && typein "$3" && click send; sleep 1; shot "$1-$2-sent"
}
wait_idle() { sleep 2; "${rows[@]}" idle "$LOG" "${1:-60}"; sleep 1; }

setup_key() { # <who> <key>: View > AI assistant by its key (Alt+F1), the panel's "Set up the AI assistant...", the key typed, Save key
    focus; xdotool key alt+F1; sleep 3; shot "$1-panel-nokey"
    click setup 15 || { echo "$1: no setup button in the panel"; return 1; }
    sleep 2; shot "$1-setup-open"
    click setup-key 10 || return 1
    xdotool key ctrl+a; typein "$2"; click setup-save; sleep 1; shot "$1-setup-saved"
}
settings_shot() { # <who>: Settings > General with the AI assistant section in view (a picture for the review), and the
    # find bar's hit 1 for the button's exact caption (typed without its "...", so the other button matches too: 2 hits) (clicked: the Setup window opens). Round 197d:
    # it outlined "Copy setup for AI apps", whose search words hold "setup" and "AI assistant" and which sits higher up
    local who="$1" sw geo gx gy gw gh xy n0 n1
    focus; xdotool key ctrl+comma; sleep 3; xdotool type --delay 80 "Set up the AI assistant"; sleep 2.5; shot "$who-settings-ai"
    sw="$(settings_win "$who")"; geo=""; [[ -n "$sw" ]] && geo="$(winrect "$sw")"
    read -r gx gy gw gh <<< "${geo:-0 0 0 0}"; geo="$gx $gy $gw $(( gh > 90 ? gh - 90 : 0 ))"; (( gw > 0 && gw < 2000 )) || geo=""
    echo "$who settings-find: Settings window ${sw:-none}, searched rectangle $geo" >> "$OUT/clicks.txt"
    n0="$(grep -c 'aiui setup-key ' "$LOG" 2> /dev/null)"
    if xy="$(python3 -I "$root/tests/mcp/ring.py" "$OUT/$who-settings-ai.png" $geo)"; then
        read -r ex ey <<< "$xy"; echo "$who settings-find: click $((ex + 60)) $ey" >> "$OUT/clicks.txt"; click_at $((ex + 60)) "$ey"; sleep 2.5
    fi
    n1="$(grep -c 'aiui setup-key ' "$LOG" 2> /dev/null)"
    note "$who" settings-find "$( (( n1 > n0 )) && echo PASS || echo FAIL) hit 1 for \"Set up the AI assistant...\" clicked: Setup window $( (( n1 > n0 )) && echo opened || echo 'not opened') [rectangle $geo]"
    shot "$who-settings-find-clicked"
    # (the Setup window that click opened, then Settings: each closed with the keyboard on it; a stray Escape went to the
    #  main window before, and the export step's typing then played notes there)
    close_named "$who" "Set up the AI assistant"
    close_named "$who" "Settings"; close_named "$who" "Settings"
    [[ -z "$(settings_win "$who")" ]] || echo "$who settings-find: Settings still open" >> "$OUT/clicks.txt"
}

one() { # <who> <app>
    local who="$1" app="$2" T t0; T="$(mktemp -d)"
    # --- off -------------------------------------------------------------------------------------------------------------
    t0="$(date +%s.%N)"
    start_app "$who" "$app" "$T/p0"; shot "$who-start"; stop_app
    row "$who" off-requests "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" none
    note "$who" off-files "$([[ -z "$(ls "$T/p0/LYNX" 2> /dev/null | grep -i 'ai-assistant')" && ! -e "$T/p0/LYNX/control/ai-assistant-secret.bin" ]] && echo PASS || echo FAIL) assistant files: $(ls "$T/p0/LYNX" "$T/p0/LYNX/control" 2> /dev/null | grep -i ai-assistant | tr '\n' ' ')"
    (cd "$T/p0" && find . -type f | sort) > "$OUT/$who-files-off.txt"

    # --- setup / open / edit / shape / undo -----------------------------------------------------------------------------
    cp "$demo" "$T/song.lynx"
    read -r notes0 bpm0 <<< "$("${rows[@]}" notes "$T/song.lynx" 0)"
    start_app "$who" "$app" "$T/p1" "$T/song.lynx"
    t0="$(date +%s.%N)"
    if setup_key "$who" "$KEY"; then
        local sec="$T/p1/LYNX/control/ai-assistant-secret.bin"
        note "$who" setup "$([[ "$(stat -c %a "$sec" 2> /dev/null)" == 600 && "$(stat -c %a "$(dirname "$sec")")" == 700 ]] && echo PASS || echo FAIL) key file mode $(stat -c %a "$sec" 2> /dev/null), folder $(stat -c %a "$(dirname "$sec")" 2> /dev/null)"
        click setup-test; row "$who" testkey "${rows[@]}" check "$LOG" "^test-key The key works" 30
        xdotool key Escape; sleep 1
    else
        note "$who" setup "FAIL no setup window"
    fi
    shot "$who-panel"
    note "$who" open "$("${rows[@]}" place "$LOG" input 15 > /dev/null && echo PASS || echo FAIL) panel input placed"
    send "$who" edit "Add a short melody to the first pattern and set the tempo to 128"
    "${rows[@]}" wait "$LOG" "entry \d+ assistant .*Done:" 90 > /dev/null; wait_idle; shot "$who-edit-done"
    # the panel at its smallest size (360 x 420): the whole disclosure line must show (a picture for the review)
    local pw="" ixy=""; ixy="$("${rows[@]}" place "$LOG" input 5)" # (the panel's window: the one under its input box)
    if [[ -n "$ixy" ]]; then xdotool mousemove $ixy; sleep 0.3; pw="$(xdotool getmouselocation --shell 2> /dev/null | sed -n 's/^WINDOW=//p')"; fi
    if [[ -n "$pw" ]]; then
        xdotool windowsize "$pw" 360 420; sleep 1.5; shot "$who-panel-smallest"
        winrect "$pw" > "$OUT/$who-panel-smallest.txt" 2>&1
        xdotool windowsize "$pw" 460 640; sleep 1
    fi
    local early uxy; early="$("${rows[@]}" lastid "$LOG" action 'Notes')" # (the greyed Undo and its tooltip: a picture)
    if [[ -n "$early" ]] && uxy="$("${rows[@]}" place "$LOG" "undo $early" 5)"; then
        xdotool mousemove $uxy; sleep 2.5; shot "$who-undo-tooltip"; xdotool mousemove 5 5; sleep 0.5
    fi
    save
    row "$who" edit "${rows[@]}" project "$T/song.lynx" 128 0 $(( notes0 + 4 ))
    row "$who" shape "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" shape
    local tempoRow notesRow
    tempoRow="$("${rows[@]}" lastid "$LOG" action 'Tempo')"; notesRow="$("${rows[@]}" lastid "$LOG" action 'Notes')"
    note "$who" actions "$([[ -n "$tempoRow" && -n "$notesRow" ]] && echo PASS || echo FAIL) action rows: tempo ${tempoRow:-none}, notes ${notesRow:-none}"
    # (the notes row says what changed: 4 added, not only the new total; the coordinator read "68 notes" as 68 changed)
    row "$who" notes-words "${rows[@]}" check "$LOG" "entry \d+ action .*Notes of .*: 4 added, $(( notes0 + 4 )) in all" 5
    [[ -n "$tempoRow" ]] && click "undo $tempoRow"; sleep 1
    [[ -n "$notesRow" ]] && click "undo $notesRow"; sleep 1; shot "$who-undone"
    save
    row "$who" undo "${rows[@]}" project "$T/song.lynx" "$bpm0" 0 "$notes0"

    # --- deny / refusal / fallback / stop -------------------------------------------------------------------------------
    send "$who" deny "[remove] remove the first note"
    local ask; ask="$("${rows[@]}" wait "$LOG" "^deny \d+" 40)"
    if [[ -n "$ask" ]]; then
        shot "$who-deny-card"
        local cid="${ask#deny }"; cid="${cid%% *}"
        click "details $cid" 5 && { sleep 1; shot "$who-deny-card-details"; }
        click "deny $cid"
    fi
    "${rows[@]}" wait "$LOG" "entry \d+ assistant .*left the notes" 40 > /dev/null; wait_idle; save
    local nd; read -r nd _ <<< "$("${rows[@]}" notes "$T/song.lynx" 0)"
    note "$who" deny "$([[ -n "$ask" && "$nd" == "$notes0" ]] && echo PASS || echo FAIL) asked: ${ask:-no}; notes $nd (want $notes0)"
    row "$who" deny-told "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" declined
    # a real delete: the same request, Allow clicked; one note goes and the row says so
    send "$who" remove "[remove] remove the first note"
    local before="${cid:-}" rid=""; ask=""
    for _ in $(seq 80); do # (the new card: a confirm entry after the denied one)
        rid="$("${rows[@]}" lastid "$LOG" confirm 'pending')"; [[ -n "$rid" && "$rid" != "$before" ]] && break; rid=""; sleep 0.5
    done
    if [[ -n "$rid" ]]; then ask="card $rid"; sleep 1; click "allow $rid"; fi
    "${rows[@]}" wait "$LOG" "entry \d+ assistant .*Removed:" 40 > /dev/null; wait_idle; save; shot "$who-removed"
    local nr; read -r nr _ <<< "$("${rows[@]}" notes "$T/song.lynx" 0)"
    note "$who" remove "$([[ -n "$ask" && "$nr" == "$(( notes0 - 1 ))" ]] && echo PASS || echo FAIL) asked: ${ask:-no}; notes $nr (want $(( notes0 - 1 )))"
    row "$who" remove-words "${rows[@]}" check "$LOG" "entry \d+ action .*Notes of .*: 1 removed, $(( notes0 - 1 )) in all" 5
    send "$who" refusal "[refuse] something"
    row "$who" refusal "${rows[@]}" check "$LOG" "entry \d+ error .*declined this request" 40
    "${rows[@]}" wait "$LOG" "entry \d+ divider" 10 > /dev/null; wait_idle
    send "$who" fallback "[fallback] a question"
    row "$who" fallback "${rows[@]}" check "$LOG" "entry \d+ assistant .*fallback model wrote this" 40
    wait_idle
    send "$who" fallback2 "[chat] Thanks"
    wait_idle
    row "$who" fallback-back "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" fallback-sent-back
    send "$who" stop "[slow] take your time"
    sleep 3; click stop; sleep 2; shot "$who-stopped"
    row "$who" stop "${rows[@]}" check "$LOG" "entry \d+ notice Stopped" 20
    sleep 2; row "$who" stop-closed "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" closed
    wait_idle

    # --- quit while the answer has stalled (192d): a clean exit, no crash file, the quit no slower than ~2 s more --------
    send "$who" stall "[stall] take a moment"
    sleep 3; shot "$who-stalled"
    local q0 q1 rc crashes
    q0="$(date +%s.%N)"; focus; xdotool key alt+F4
    for _ in $(seq 60); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    q1="$(date +%s.%N)"
    if kill -0 "$pid" 2> /dev/null; then shot "$who-quit-stuck"; rc=stuck; stop_app; else wait "$pid"; rc=$?; fi
    crashes="$(find "$T/p1" -newermt "@${q0%.*}" -type f \( -iname '*crash*' -o -name 'hang*' \) 2> /dev/null | head -n 5)"
    note "$who" quit-stalled "$([[ "$rc" == 0 && -z "$crashes" ]] && echo PASS || echo FAIL) exit $rc after $(python3 -I -c "print(round($q1 - $q0, 1))") s, crash files: ${crashes:-none}$(grep -h 'aiui quit' "$LOG" 2> /dev/null | tail -n 1 | sed 's/^.*aiui / | /')"
    # --- the same quit with the worker kept busy 5 s after cancel (LYNX_AI_TEST_STUCK_MS, test mode only): the quit's 2 s
    #     run out, the session is left to the process's end and LYNX leaves through its clean exit (192d) -----------------
    EXTRA_ENV="LYNX_AI_TEST_STUCK_MS=5000" start_app "$who" "$app" "$T/p1" "$T/song.lynx"
    focus; xdotool key alt+F1; sleep 3
    send "$who" stall2 "[stall] take another moment"
    sleep 3
    q0="$(date +%s.%N)"; focus; xdotool key alt+F4
    for _ in $(seq 60); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    q1="$(date +%s.%N)"
    if kill -0 "$pid" 2> /dev/null; then shot "$who-quit2-stuck"; rc=stuck; stop_app; else wait "$pid"; rc=$?; fi
    crashes="$(find "$T/p1" -newermt "@${q0%.*}" -type f \( -iname '*crash*' -o -name 'hang*' \) 2> /dev/null | head -n 5)"
    local left; left="$(grep -c "aiui quit: a request was still under way after 2 s; left to the process's end" "$LOG" 2> /dev/null)"
    note "$who" quit-leftbehind "$([[ "$rc" == 0 && -z "$crashes" && "${left:-0}" -ge 1 ]] && echo PASS || echo FAIL) exit $rc after $(python3 -I -c "print(round($q1 - $q0, 1))") s, crash files: ${crashes:-none}, 'left to the process's end' lines: ${left:-0}"
    start_app "$who" "$app" "$T/p1" "$T/song.lynx"
    focus; xdotool key alt+F1; sleep 3

    # --- wrong key ------------------------------------------------------------------------------------------------------
    click settings; sleep 2
    click setup-key 10 && { xdotool key ctrl+a; typein "sk-ant-wrong-197d"; click setup-save; click setup-test; }
    row "$who" wrongkey-test "${rows[@]}" check "$LOG" "^test-key .*refused \(401\)" 30
    xdotool key Escape; sleep 1; shot "$who-wrongkey-setup"
    send "$who" wrongkey "hello"
    row "$who" wrongkey "${rows[@]}" check "$LOG" "entry \d+ error .*refused \(401\)" 30
    wait_idle

    # --- secret: logs, project, a real Settings > Export ----------------------------------------------------------------
    settings_shot "$who"
    local sw geo xy zip="$T/settings-export.zip"
    focus; xdotool key ctrl+comma; sleep 3; sw="$(settings_win "$who")"
    [[ -n "$sw" ]] || { echo "$who export: no Settings window after Ctrl+, (once more)" >> "$OUT/clicks.txt"; focus; xdotool key ctrl+comma; sleep 3; sw="$(settings_win "$who")"; }
    [[ -n "$sw" ]] && { xdotool windowactivate --sync "$sw" 2> /dev/null; sleep 0.4; xdotool key ctrl+f; sleep 0.4; xdotool type --delay 80 "Export settings"; sleep 2.5; }
    shot "$who-export-found"
    geo=""; [[ -n "$sw" ]] && geo="$(winrect "$sw")"
    # (the Settings window without its bottom strip: the Find box there has an accent outline too, wider than a button)
    local gx gy gw gh; read -r gx gy gw gh <<< "${geo:-0 0 0 0}"; geo="$gx $gy $gw $(( gh > 90 ? gh - 90 : 0 ))"
    (( gw > 0 && gw < 2000 )) || geo="" # (no Settings window found, or one as wide as the main window: nothing is proven)
    echo "$who export: Settings window ${sw:-none}, searched rectangle $geo" | tee -a "$OUT/clicks.txt"
    if xy="$(python3 -I "$root/tests/mcp/ring.py" "$OUT/$who-export-found.png" $geo)"; then
        read -r ex ey <<< "$xy"; echo "$who export: click $((ex + 60)) $ey" >> "$OUT/clicks.txt"; click_at $((ex + 60)) "$ey"; sleep 3; shot "$who-export-dialog"
        # the Export window's own name and folder (~/Documents) taken as they are: Return saves there
        xdotool key Return; sleep 4; shot "$who-export-done"
        local made; made="$(ls -t "$T/p1/home/Documents/"*.zip 2> /dev/null | head -n 1)"
        [[ -n "$made" ]] && cp "$made" "$zip"
        echo "$who export: file ${made:-none}" >> "$OUT/clicks.txt"
    fi
    xdotool key Escape; sleep 1; xdotool key Escape; sleep 1
    stop_app
    local listing; listing="$(unzip -l "$zip" 2> /dev/null)"
    note "$who" export "$([[ -s "$zip" ]] && ! grep -qi 'ai-assistant' <<< "$listing" && echo PASS || echo FAIL) [rectangle $geo] zip $(stat -c %s "$zip" 2> /dev/null || echo none) bytes, $(grep -c '' <<< "$listing") lines, ai-assistant entries: $(grep -ci 'ai-assistant' <<< "$listing")"
    local leaks; leaks="$(grep -rl --binary-files=text -e "$KEY" -e "sk-ant-wrong-197d" "$T" "$OUT"/*-app.log 2> /dev/null | grep -v 'ai-assistant-secret.bin' | head -n 5)"
    note "$who" secret "$([[ -z "$leaks" ]] && echo PASS || echo FAIL) files holding a key outside the key file: ${leaks:-none}"

    # --- offline --------------------------------------------------------------------------------------------------------
    EXTRA_ENV="LYNX_OFFLINE=1" start_app "$who" "$app" "$T/p1" "$T/song.lynx"
    t0="$(date +%s.%N)"
    focus; xdotool key alt+F1; sleep 3
    click input 15 && typein "hello" && click send
    sleep 3; shot "$who-offline"
    row "$who" offline "${rows[@]}" check "$LOG" "^status .*[Oo]ffline" 15
    row "$who" offline-requests "${rows[@]}" requests "$OUT/requests.jsonl" "$t0" none
    stop_app
}

# the request code itself (head only: the base has no such check and would just start): a throwing answer handler, a
# stalled stream ending after the idle time, Stop
( cd "$OUT" && env -u LYNX_OFFLINE LYNX_TEST_MODE=1 timeout 90 "$APP" --aistreamtest "$OUT/aistream.txt" > /dev/null 2>&1 )
note head aistream "$(grep -q '^aistream=OK' "$OUT/aistream.txt" 2> /dev/null && echo PASS || echo FAIL) $(tr '\n' ';' < "$OUT/aistream.txt" 2> /dev/null | cut -c1-300)"
if [[ -x "${TOOLS:-}/lynx_ai_tests" ]]; then # (LYNX_CI_TARGETS=lynx_ai_tests: the framing, the error texts, the export rule)
    "$TOOLS/lynx_ai_tests" > "$OUT/unit.txt" 2>&1
    note head unit "$(grep -q '^aiassistant=OK' "$OUT/unit.txt" && echo PASS || echo FAIL) $(grep -c '^ok' "$OUT/unit.txt") ok, $(grep -c '^FAIL' "$OUT/unit.txt") failed"
fi
[[ -n "${BASE_APP:-}" ]] && one base "$BASE_APP"
one head "$APP"
if [[ -n "${BASE_APP:-}" ]]; then # with the assistant untouched, a start leaves the same files as 0.1.35.1's
    diff "$OUT/base-files-off.txt" "$OUT/head-files-off.txt" > "$OUT/files-off.diff"
    note head same-files "$(! grep -qi 'ai-assistant' "$OUT/files-off.diff" && echo PASS || echo FAIL) no assistant file differs from the base after a start without a key ($(grep -c '^[<>]' "$OUT/files-off.diff") differing lines in all, from any round: files-off.diff)"
fi
cp "$OUT/requests.jsonl" "$OUT/requests-all.jsonl" 2> /dev/null
echo "--- rows"; cat "$R"
! grep -q '^head .* FAIL' "$R"
