#!/usr/bin/env bash
# Round 193a (#568): the JSFX format's own test, on this build and (when LYNX_CI_BASE asked for it) on the base one.
set -u
run() { # <name> <app>
    mkdir -p "$OUT/$1"
    timeout 600 "$2" --jsfxtest "$OUT/$1" > "$OUT/$1/log.txt" 2>&1
    echo "$1: exit $? $(cat "$OUT/$1/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
}
[[ -z "${BASE_APP:-}" ]] || run base "$BASE_APP"
run head "$APP"
grep -q '^jsfx190pj=OK' "$OUT/head/report.txt"
rc=$?

# LYNX quits while a closed display still waits for a file: for ever (0), or waking up at any moment of the quit (the window
# waits 250 ms for the frame, the process is gone some 60 ms later)
quit=0
for ms in 0 0 $(seq 200 2 420); do
    mkdir -p "$OUT/quit"; from=$(date +%s%N)
    LYNX_JSFX_QUIT_MS=$ms timeout 60 "$APP" --jsfxtest "$OUT/quit" > "$OUT/quit/log.txt" 2>&1; code=$?
    echo "quit $ms: exit $code after $(( ($(date +%s%N) - from) / 1000000 )) ms, $(cat "$OUT/quit/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
    [[ $code == 0 ]] || quit=1
done

# the display in a separate plugin process (its own window there): it draws, and a real click reaches the script
script="$HOME/Documents/LYNX/JSFX/round193a.jsfx"
[[ -n "${JSFX_DIR:-}" ]] && script="$JSFX_DIR/round193a.jsfx"
mkdir -p "$(dirname "$script")"
cat > "$script" <<'S'
desc:Round 193a
slider1:gain=0<-60,12,0.1>Gain
@sample
g = 10^(gain/20); spl0 *= g; spl1 *= g;
@gfx 300 200
mouse_cap & 1 ? clicked = 1;
gfx_set(clicked ? 0 : 1, clicked ? 1 : 0, 0); gfx_rect(0, 0, gfx_w, gfx_h);
gfx_set(1, 1, 1); gfx_x = 20; gfx_y = 20; gfx_setfont(1, "Arial", 24); gfx_drawstr("LYNX");
S
"$APP" --sandboxtest "$script" "$OUT/separate.txt" --editor > "$OUT/separate.log" 2>&1 & app=$!
colour() { import -window root "$OUT/separate-$1.png"; convert "$OUT/separate-$1.png" -fill black +opaque "$2" -fill white -opaque "$2" -format '%[fx:int(mean*w*h)]' info:; }
for _ in $(seq 60); do sleep 0.5; red=$(colour before 'rgb(255,0,0)'); [[ "${red:-0}" -gt 30000 ]] && break; done
where=$(convert "$OUT/separate-before.png" -fill black +opaque 'rgb(255,0,0)' -trim -format '%X %Y %w %h' info: | tr -d +); read -r x y w h <<< "$where"
xdotool mousemove $((x + w / 2)) $((y + h * 3 / 4)); sleep 0.2; xdotool mousedown 1; sleep 0.2; xdotool mouseup 1; sleep 0.5
green=$(colour after 'rgb(0,255,0)')
wait "$app"
echo "separate process: red before the click $red, green after it $green, at $where; $(tr '\n' ' ' < "$OUT/separate.txt")" | tee -a "$OUT/summary.txt"
[[ $rc == 0 && $quit == 0 && "${red:-0}" -gt 30000 && "${green:-0}" -gt 30000 ]]
