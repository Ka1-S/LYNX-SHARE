#!/usr/bin/env bash
# Round 197a, research row 15: the Plugin manager's yabridge helper, with a stand-in yabridgectl (a script that writes down how
# it was called) on PATH. The user's way: the command palette opens the Plugin manager, the "yabridge..." button is clicked, the
# window shows `yabridgectl status`; "Sync..." is clicked, the question box shows the exact command and Enter runs it. Red: no
# window, status not run, or sync run without the question / not run after it. Without yabridgectl on PATH the button must not
# be there (a click on its place opens nothing). A pass where the stand-in's sync fails (exit 3) must say so in the window
# (192d: an exit code read as 0 showed success). The release and the base have no button (their red is shown, expected).
set -uo pipefail
. tests/round/lib197a.sh
install197a
release197a
mkdir -p "$TMPDIR/bin"
cat > "$TMPDIR/bin/yabridgectl" <<EOS
#!/bin/sh
echo "\$*" >> "$OUT/yabridgectl-calls.txt"
case "\$1" in
    status) echo "yabridge path: /fake/yabridge"; echo "Plugin locations:"; echo "/fake/Windows/VST3 :: VST3, 1 plugin"; echo "  Fake.vst3 :: VST3, synced" ;;
    sync) if [ -n "\$YB_FAIL" ]; then echo "Error: could not set up plugins" >&2; exit 3; fi
          echo "Setting up VST2, VST3 and CLAP plugins in '/fake/Windows/VST3'"; echo "Finished setting up 1 plugin." ;;
    --version) echo "yabridgectl 5.1.1" ;;
esac
EOS
chmod +x "$TMPDIR/bin/yabridgectl"
bad=0
while read -r who app; do
    for kind in with failing without; do
        [[ "$who" == release && "$kind" != with ]] && continue
        : > "$OUT/yabridgectl-calls.txt"
        path="$PATH"; [[ "$kind" != without ]] && path="$TMPDIR/bin:$PATH"
        fail=""; [[ "$kind" == failing ]] && fail=1
        start197a "$who-$kind" "$app" LYNX_TEST_MODE=1 PATH="$path" YB_FAIL="$fail" LYNX_SYSTEM_CLIPBOARD=1 || { echo "$who $kind: no main window"; bad=1; continue; }
        palette197a "Plugin manager"
        pm="$(window197a '^Plugin manager$' 8)"
        [[ -n "$pm" ]] || { echo "$who $kind: no Plugin manager window"; shot197a "$who-$kind-nopm"; stop197a; bad=1; continue; }
        eval "$(where197a "$pm" p)"
        shot197a "$who-$kind-manager"
        # the bottom row from the right: Add plugin file... 150, 8, Plugin folders... 140, 8, yabridge... 110 (14 px margins)
        click197a $((pX + pW - 14 - 150 - 8 - 140 - 8 - 55)) $((pY + pH - 12 - 15))
        yb="$(window197a '^yabridge$' 6)"
        sync_asked=0
        if [[ -n "$yb" ]]; then
            sleep 2; shot197a "$who-$kind-yabridge"
            eval "$(where197a "$yb" y)"
            click197a $((yX + yW - 16 - 100 - 8 - 160 - 8 - 55)) $((yY + yH - 16 - 15)) # Sync...
            sleep 1; shot197a "$who-$kind-question"
            grep -qx sync "$OUT/yabridgectl-calls.txt" && echo "FAIL $who $kind: sync ran before the question was answered" && bad=1
            ask="$(window197a 'yabridgectl sync' 4)"; [[ -n "$ask" ]] || ask="$(xdotool getactivewindow 2> /dev/null)"
            xdotool key Return; sleep 3; sync_asked=1
            shot197a "$who-$kind-synced"
            # what the window says: click into its text, select all, copy (a user's way of quoting it)
            click197a $((yX + yW / 2)) $((yY + yH / 2)); xdotool key ctrl+a; sleep 0.3; xdotool key ctrl+c; sleep 0.5
            xclip -o -selection clipboard > "$OUT/$who-$kind-words.txt" 2> /dev/null
        fi
        stop197a
        calls="$(paste -sd' ' "$OUT/yabridgectl-calls.txt")"
        echo "$who $kind: window ${yb:+yes}${yb:-no}, yabridgectl calls: [${calls}]"
        if [[ "$who" == base && "$kind" == failing && -n "$yb" ]]; then # (a base with the helper: does it show the failure?)
            grep -q 'exit code 3' "$OUT/base-failing-words.txt" && echo "base failing: shown as failed" || echo "base failing: NOT shown as failed (red on the base)"
        fi
        if [[ "$who" == head && "$kind" == failing ]]; then
            [[ -n "$yb" ]] || { echo "FAIL head failing: no yabridge window"; bad=1; continue; }
            echo "head failing: the window says:"; tail -n 4 "$OUT/head-failing-words.txt"
            grep -q 'exit code 3' "$OUT/head-failing-words.txt" || { echo "FAIL head failing: the failed sync is not shown as failed"; bad=1; }
            grep -q 'Sync finished' "$OUT/head-failing-words.txt" && { echo "FAIL head failing: a failed sync reads as finished"; bad=1; }
        elif [[ "$who" == head && "$kind" == with ]]; then
            grep -q 'Sync finished' "$OUT/head-with-words.txt" || { echo "FAIL head: the window does not say the sync finished"; bad=1; }
            [[ -n "$yb" ]] || { echo "FAIL head: no yabridge window"; bad=1; continue; }
            grep -qx status "$OUT/yabridgectl-calls.txt" || { echo "FAIL head: yabridgectl status was not run"; bad=1; }
            grep -qx sync "$OUT/yabridgectl-calls.txt" || { echo "FAIL head: yabridgectl sync did not run after the question (asked $sync_asked)"; bad=1; }
            [[ "$(grep -cx sync "$OUT/yabridgectl-calls.txt")" -le 1 ]] || { echo "FAIL head: sync ran more than once"; bad=1; }
        elif [[ "$who" == head ]]; then
            [[ -z "$yb" && ! -s "$OUT/yabridgectl-calls.txt" ]] || { echo "FAIL head without yabridgectl: a yabridge window or a call"; bad=1; }
        fi
    done
done < <(apps197a)
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
