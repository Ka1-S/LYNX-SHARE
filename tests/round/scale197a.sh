#!/usr/bin/env bash
# Round 197a, research row 12: the first start on a Linux desktop set to 150 % that LYNX's toolkit does not see (KDE's
# kdeglobals [KScreen] ScaleFactor=1.5; GNOME's monitors.xml <scale>1.5</scale>; GDK_SCALE=2), on a 2560 x 1440 screen where
# 0.1.35.1 offers nothing (not 4K, not small). A fresh profile, no test mode (the hint is a first start's): the notice at the
# lower right must say the desktop's size; its "Use 150 %" button is clicked with the mouse and the profile must then hold
# uiScale=150. Without any desktop setting the head must offer nothing (as 0.1.35.1). The release and the base offer nothing
# with the setting too (their red is shown, expected).
set -uo pipefail
. tests/round/lib197a.sh
install197a
release197a
bad=0
case197a() { # <who> <app> <case>: sets SCALE (the saved uiScale after the click, or "-")
    local who="$1" app="$2" kind="$3" envs=()
    local home="$TMPDIR/scale-$who-$kind"; mkdir -p "$home/.config" "$home/profile"
    case "$kind" in
        kde) printf '[KScreen]\nScaleFactor=1.5\nScreenScaleFactors=screen=1.5;\n' > "$home/.config/kdeglobals" ;;
        gnome) printf '<monitors version="2"><configuration><logicalmonitor><x>0</x><y>0</y><scale>1.5</scale><primary>yes</primary></logicalmonitor></configuration></monitors>\n' > "$home/.config/monitors.xml" ;;
        gdk) envs=(GDK_SCALE=2) ;;
        none) ;;
    esac
    env HOME="$home" XDG_CONFIG_HOME="$home/.config" LYNX_PROFILE_DIR="$home/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 "${envs[@]}" "$app" > "$OUT/$who-$kind-app.log" 2>&1 &
    PID=$!
    MAIN="$(window197a '^LYNX SHARE' 60)"
    [[ -n "$MAIN" ]] || { echo "$who $kind: no main window"; SCALE="x"; stop197a; return; }
    xdotool windowsize "$MAIN" 1600 1000; xdotool windowmove "$MAIN" 40 40; sleep 6 # (the notice comes 2.5 s after the window)
    eval "$(where197a "$MAIN" m)"
    shot197a "$who-$kind-notice"
    # the notice card: 380 px wide, 16 px from the right, its bottom 52 px above the window's; its action button 12 px above its
    # bottom, at the text's left (round 190zg-c's card, ui/Notices.cpp)
    click197a $((mX + mW - 16 - 380 + 60)) $((mY + mH - 52 - 12 - 12))
    sleep 2; shot197a "$who-$kind-after"
    kill "$PID" 2> /dev/null; sleep 4; stop197a
    SCALE="$(grep -rhoa 'uiScale=[0-9]*' "$home/profile" "$home/.config" 2> /dev/null | tail -n 1 | cut -d= -f2)"
    SCALE="${SCALE:--}"
    echo "$who $kind: uiScale after the click: $SCALE"
}
while read -r who app; do
    for kind in kde gnome gdk none; do
        [[ "$who" != head && "$kind" != kde && "$kind" != none ]] && continue
        case197a "$who" "$app" "$kind"
        if [[ "$who" == head ]]; then
            case "$kind" in
                kde|gnome) [[ "$SCALE" == 150 ]] || { echo "FAIL head $kind: the desktop's 150 % was not offered / applied ($SCALE)"; bad=1; } ;;
                gdk) [[ "$SCALE" == 200 ]] || { echo "FAIL head gdk: GDK_SCALE=2 was not offered / applied ($SCALE)"; bad=1; } ;;
                none) [[ "$SCALE" == 150 || "$SCALE" == 200 ]] && { echo "FAIL head none: a size was offered without any desktop setting ($SCALE)"; bad=1; } ;;
            esac
        fi
    done
done < <(apps197a)
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
