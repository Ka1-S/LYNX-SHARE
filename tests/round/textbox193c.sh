#!/usr/bin/env bash
# Round 193c, issue #584 (a measuring run before the repair): where the text of LYNX's one-line text boxes sits in their
# height, at the interface sizes 100, 150 and 200 % (ui-options.txt uiScale). LYNX starts with --demo so that its control API
# can open the places and say where each box is (ui.find by the text it shows); the pictures are of the real screen. Each box
# twice: as it opens (its hint or its text), and after a real click into it and typing "HAMBURG" with xdotool (capitals only:
# a descender pulled the reader's baseline down once the caret was taken out; the descenders have their own row). tests/round/textbox193c.py reads the offset of the caps' middle from the box's middle.
# The places of the issue's pictures: Simple layout's Instrument "Search sounds", the start page's recent projects, the
# Browser, Project info (Genre, Web link), the Plugin manager, the Plugin picker, the Quick-add palette, Rename and colour
# (Name), Settings > Theme (Hex), the Lyrics panel. Exit 0 when it ran (it measures, it does not judge yet).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
shots() { # <file without .png>: four pictures 0.25 s apart (the caret blinks every 0.38 s: off in at least one; the reader keeps
    # only ink that is in all four)
    import -window root "$1.png"; local k; for k in b c d; do sleep 0.25; import -window root "$1-$k.png"; done
}
caps() { # the last "LYNX caps: calls N shapes M" line of the log (fix 741's counter, LYNX_TEST_CAPSCOUNT): "N M", or "0 0"
    local l; l="$(grep -a 'LYNX caps: calls' "$O/lynx-$pct.log" | tail -n 1)"; [[ -n "$l" ]] && echo "$l" | awk '{print $4, $6}' || echo "0 0"
}
descend() { # (192d, fix 741) the Browser search with "gjpqy": the text's full ink height and the room below it, and how many
    # times typing 50 characters made the box place its line (calls) and shape an "H" (shapes)
    local x y w h px py pw ph f c0 s0 c1 s1
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"browser.search"}')")"
    [[ "$x" -ge 0 && "$w" -gt 0 ]] || read -r x y w h <<< "$(rect "$(op ui.find '{"target":"text:Search (Ctrl+F)"}')")"
    if [[ "$x" -lt 0 || "$w" -le 0 ]]; then echo "$who $pct% descenders: the Browser search not found" | tee -a "$OUT/table.txt"; return; fi
    read -r px py pw ph <<< "$(python3 -c "s = $pct / 100; print(round($x * s), round($y * s), round($w * s), round($h * s))")"
    f="$O/$pct-descenders"
    xdotool mousemove "$((px + pw * 3 / 4))" "$((py + ph / 2))" click 1; sleep 0.4
    xdotool key ctrl+a; xdotool type --delay 40 "gjpqy"; sleep 0.3
    xdotool mousemove 2 2; sleep 0.8; shots "$f"
    echo "$who $pct% descenders \"gjpqy\": $(python3 -I "$here/textbox193c.py" "$f.png,$f-b.png,$f-c.png,$f-d.png" "$px" "$py" "$pw" "$ph" "$(python3 -c "print($pct / 100)")" "$(python3 -c "print(round(30 * $pct / 100))")" extent)" | tee -a "$OUT/table.txt"
    xdotool mousemove "$((px + pw * 3 / 4))" "$((py + ph / 2))" click 1; sleep 0.3; xdotool key ctrl+a BackSpace; sleep 1
    read -r c0 s0 <<< "$(caps)"
    xdotool type --delay 60 "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwx"; sleep 1.5
    read -r c1 s1 <<< "$(caps)"
    echo "$who $pct% typing 50 characters: the line placed $((c1 - c0)) times, an \"H\" shaped $((s1 - s0)) times (before the cache, every placing shaped one)" | tee -a "$OUT/table.txt"
    xdotool key ctrl+a BackSpace Escape; sleep 0.3
}
measure() { # <place> <shown text> [left logical px not read: an icon at the box's left]: both pictures of that box
    local place="$1" text="$2" icon="${3:-30}" x y w h s px py pw ph f found focused
    found="$(op ui.find "{\"target\":\"text:$text\"}")"; echo "$found" > "$O/find-$pct-$place.json"
    read -r x y w h <<< "$(rect "$found")"
    if [[ "$x" -lt 0 || "$w" -le 0 ]]; then echo "$who $pct% $place: \"$text\" not found" | tee -a "$OUT/table.txt"; return; fi
    focused="$(python3 -I -c 'import json, sys; print(str(((json.loads(sys.argv[1]).get("result") or {}).get("control") or {}).get("focused", False)).lower())' "$found")"
    s="$(python3 -c "print($pct / 100)")"
    read -r px py pw ph <<< "$(python3 -c "s = $pct / 100; print(round($x * s), round($y * s), round($w * s), round($h * s))")"
    f="$O/$pct-$place"
    local left; left="$(python3 -c "print(round($icon * $s))")"
    xdotool mousemove 2 2; sleep 0.8; import -window root "$f-shown.png"
    if [[ "$focused" == true && "$text" != "Pattern 1" ]]; then
        echo "$who $pct% $place shown: the box has the keys as it opens, so its hint is not shown (typed only)" | tee -a "$OUT/table.txt"
    else
        local how=rows; [[ "$text" =~ ^[A-Z] ]] && how=first
        echo "$who $pct% $place shown \"$text\": $(python3 -I "$here/textbox193c.py" "$f-shown.png" "$px" "$py" "$pw" "$ph" "$s" "$left" "$how")" | tee -a "$OUT/table.txt"
    fi
    xdotool mousemove "$((px + pw * 3 / 4))" "$((py + ph / 2))" click 1; sleep 0.4
    xdotool key ctrl+a; xdotool type --delay 40 "HAMBURG"; sleep 0.3
    xdotool mousemove 2 2; sleep 0.8; shots "$f-typed"
    echo "$who $pct% $place typed: $(python3 -I "$here/textbox193c.py" "$f-typed.png,$f-typed-b.png,$f-typed-c.png,$f-typed-d.png" "$px" "$py" "$pw" "$ph" "$s" "$left" first)" | tee -a "$OUT/table.txt"
    # (the smallest box the repair moves: its descenders, "gjpqy", must keep their whole height; the Browser's search was
    # not moved, run 52361832816)
    if [[ "$place" == renameName ]]; then
        xdotool key ctrl+a; xdotool type --delay 40 "gjpqy"; sleep 0.3; xdotool mousemove 2 2; sleep 0.8; shots "$f-descenders"
        echo "$who $pct% descenders in $place \"gjpqy\": $(python3 -I "$here/textbox193c.py" "$f-descenders.png,$f-descenders-b.png,$f-descenders-c.png,$f-descenders-d.png" "$px" "$py" "$pw" "$ph" "$s" "$left" extent)" | tee -a "$OUT/table.txt"
    fi
    xdotool key ctrl+a BackSpace Escape; sleep 0.3
}
one() { # <who> <app> <percent>
    who="$1"; local app="$2"; pct="$3"; local prof pid
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    printf 'uiScale=%s\n' "$pct" > "$prof/LYNX/ui-options.txt"
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_TEST_CAPSCOUNT=1 LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx-$pct.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who $pct%: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return; }
    sleep 8
    op ui.window '{}' > "$O/window-$pct.json"
    op ui.show '{"panel":"browser"}' > /dev/null; sleep 1.5
    measure browser "Search (Ctrl+F)"
    descend
    op ui.show '{"panel":"pluginManager"}' > /dev/null; sleep 2
    measure pluginManager "Search name, vendor, format or file"; xdotool key Escape; sleep 0.5
    op ui.action '{"id":"view.closeWindows"}' > /dev/null; sleep 0.8 # (the Plugin manager stayed over the Lyrics panel: run 52381037230 read its list)
    op ui.action '{"id":"view.pluginPicker"}' > /dev/null; sleep 2
    measure pluginPicker "Find (name, vendor, format or category)"; op ui.action '{"id":"view.pluginPicker"}' > /dev/null; sleep 0.8
    op ui.action '{"id":"panel.quickAdd"}' > /dev/null; sleep 2
    measure quickAdd "Type to filter (e.g. reverb, synth OR bass, -delay)"; op ui.action '{"id":"panel.quickAdd"}' > /dev/null; sleep 0.8
    op ui.action '{"id":"view.lyrics"}' > /dev/null; sleep 1.5
    measure lyrics "Search the lyrics"; op ui.action '{"id":"view.lyrics"}' > /dev/null; sleep 0.8
    op ui.action '{"id":"view.projectInfo"}' > /dev/null; sleep 2
    measure projectGenre "e.g. House, Trap, Lo-fi"
    measure projectLink "https://"; op ui.action '{"id":"view.projectInfo"}' > /dev/null; sleep 0.8
    op ui.action '{"id":"view.settings"}' > /dev/null; sleep 2
    op ui.click '{"target":"text:Theme"}' > "$O/theme-$pct.json"; sleep 1.5
    measure themeHex "#E5383B"; op ui.action '{"id":"view.settings"}' > /dev/null; sleep 0.8
    op ui.action '{"id":"pattern.rename"}' > /dev/null; sleep 2; xdotool key End; sleep 0.3 # (the name opens selected: no highlight in its picture)
    measure renameName "Pattern 1"; xdotool key Escape; sleep 0.8
    op ui.action '{"id":"view.startPage"}' > /dev/null; sleep 2
    measure startPage "Search recent projects" 40; op ui.action '{"id":"view.startPage"}' > /dev/null; sleep 0.8
    op ui.layout '{"style":"simple"}' > /dev/null; sleep 2; op ui.show '{"panel":"dock"}' > /dev/null; sleep 2
    measure simpleSounds "Search sounds" 40
    import -window root "$O/$pct-end.png"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
: > "$OUT/table.txt"
for pct in 100 150 200; do one head "$APP" "$pct"; done
if [[ -n "${BASE_APP:-}" ]]; then for pct in 100 150 200; do one base "$BASE_APP" "$pct"; done; fi
cat "$OUT/table.txt"
# (round 193c, JUCE fix 741: the rule is the capitals on the box's middle, within half a logical pixel, in every row of the head)
python3 -I - "$OUT/table.txt" << 'PY'
import re, sys
rows = {"head": [], "base": []}
for line in open(sys.argv[1]):
    m = re.match(r"(head|base) (\d+)% (\S+) (shown|typed).*offset ([-+][\d.]+) logical px", line)
    if m:
        rows[m.group(1)].append((m.group(2), m.group(3), m.group(4), float(m.group(5))))
for who, r in rows.items():
    out = [x for x in r if abs(x[3]) > 0.5]
    print(f"== {who}: {len(r)} measured rows, {len(out)} off the middle by more than 0.5 px" + ("" if not out else ": " + ", ".join(f"{p}% {b} {k} {o:+.2f}" for p, b, k, o in out)))
sys.exit(1 if rows["head"] and any(abs(x[3]) > 0.5 for x in rows["head"]) else 0)
PY
