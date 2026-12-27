#!/usr/bin/env bash
# Round 193a (#568): the sound at 128 samples beside three heavy displays, five times without and with them in turns. Red: more
# late blocks with the displays than without (a few are the machine's own).
set -u
d="$OUT/scripts"; mkdir -p "$d" "$OUT/audio"
{ echo "$d"; for n in 1 2 3; do echo "$d/heavy$n.jsfx"; done; } > "$OUT/list.txt"
for n in 1 2 3; do cat > "$d/heavy$n.jsfx" << 'S'
desc:Round 193a - heavy display
options:gfx_hz=60
slider1:gain=0<-60,12,0.1>Gain
@init
i = 0; loop(20000, tab[i] = sin(i * 0.01); i += 1);
@sample
g = 10^(gain/20); k = 0; s = 0;
loop(60, pos = (pos + 7) % 20000; s += tab[pos] * 0.001; k += 1);
spl0 = spl0 * g + s; spl1 = spl1 * g + s;
hist[at] = spl0; at = (at + 1) % 4096;
@gfx 1000 660
!made ? (made = 1; gfx_setimgdim(1, 700, 500); gfx_dest = 1; y = 0; loop(500, gfx_set(y / 500, 0.4, 0.6); gfx_line(0, y, 700, y); y += 1); gfx_dest = -1;);
phase += 0.05;
gfx_a = 1; gfx_blit(1, 1, 0, 0, 0, 700, 500, 0, 0, gfx_w, gfx_h);
j = 0; loop(6, gfx_a = 0.3; gfx_blit(1, 1 + 0.1 * sin(phase + j), 0.2 * j + phase, 0, 0, 700, 500, 50, 50, 800, 500); j += 1);
gfx_a = 1; gfx_set(1, 1, 1); gfx_x = 0; gfx_y = 330; x = 0; loop(1000, gfx_lineto(x, 330 + hist[(x * 4) % 4096] * 300, 1); x += 1);
sprintf(#text, "%.3f", hist[at]); gfx_setfont(1, "Arial", 20); j = 0; loop(40, gfx_x = 20; gfx_y = j * 16; gfx_drawstr(#text); j += 1);
S
done
uptime | tee -a "$OUT/summary.txt"; nproc | tee -a "$OUT/summary.txt"
LYNX_JSFX_SHOT_LIST="$OUT/list.txt" LYNX_JSFX_SHOT_MODE=audio timeout 600 "$APP" --jsfxshots "$OUT/audio" > "$OUT/audio/log.txt" 2>&1
tee -a "$OUT/summary.txt" < "$OUT/audio/jsfxshots.txt"
python3 - "$OUT/audio/jsfxshots.txt" << 'P' | tee -a "$OUT/summary.txt"
import re, sys
late = {"with": 0, "without": 0}; pairs = 0
for line in open(sys.argv[1]):
    m = re.match(r"(with|without) displays.*over 2\.67 ms: (\d+)", line)
    if m: late[m[1]] += int(m[2]); pairs += m[1] == "with"
print(f"sound: {pairs} pairs, late blocks {late['without']} without displays, {late['with']} with them:", "ok" if pairs == 5 and late["with"] <= late["without"] + 3 else "WORSE")
P
grep -q '^sound: .*: ok$' "$OUT/summary.txt"
