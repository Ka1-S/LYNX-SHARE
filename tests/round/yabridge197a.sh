#!/usr/bin/env bash
# Round 197a, research row 15: the Plugin manager's yabridge helper, with a stand-in yabridgectl (a script that writes down how
# it was called) on PATH. The user's way: the command palette opens the Plugin manager, the "yabridge..." button is clicked, the
# window shows `yabridgectl status`; "Sync..." is clicked, the question box shows the exact command and Enter runs it. Red: no
# window, status not run, or sync run without the question / not run after it. Without yabridgectl on PATH the button must not
# be there (a click on its place opens nothing). The release and the base have no button (their red is shown, expected).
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
    sync) echo "Setting up VST2, VST3 and CLAP plugins in '/fake/Windows/VST3'"; echo "Finished setting up 1 plugin." ;;
    --version) echo "yabridgectl 5.1.1" ;;
esac
EOS
chmod +x "$TMPDIR/bin/yabridgectl"
bad=0
while read -r who app; do
    for kind in with without; do
        [[ "$who" != head && "$kind" == without ]] && continue
        : > "$OUT/yabridgectl-calls.txt"
        path="$PATH"; [[ "$kind" == with ]] && path="$TMPDIR/bin:$PATH"
        start197a "$who-$kind" "$app" LYNX_TEST_MODE=1 PATH="$path" || { echo "$who $kind: no main window"; bad=1; continue; }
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
        fi
        stop197a
        calls="$(paste -sd' ' "$OUT/yabridgectl-calls.txt")"
        echo "$who $kind: window ${yb:+yes}${yb:-no}, yabridgectl calls: [${calls}]"
        if [[ "$who" == head && "$kind" == with ]]; then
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
