#!/usr/bin/env bash
# Round 193c (issue #589): what the Global sampler costs. A heavy project (--perfgen q3big, made by the base) in three set-ups
# of a fresh profile: off (as every profile starts), on with the Master, on with insert 1 (ui-options.txt as the window and
# the switch write them); and the base (LYNX_CI_BASE, before the Global sampler).
#   export   File > Export through the control API's file.export (the app's own offline export): the WAV's sound data,
#            byte for byte. Off must equal the base exactly
#   cpu      the song plays 25 s; LYNX_TRACE_UI's summary per second in ui.log gives the audio CPU (JUCE's getCpuUsage);
#            the median of the last 18 s. Three rounds, the order turned each round
# Exit 1 when off's export differs from the base's.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
[[ -n "${BASE_APP:-}" ]] || { echo "needs LYNX_CI_BASE"; exit 2; }
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
"$BASE_APP" --perfgen "$OUT/projects" "$OUT/perfgen.txt" q3big > "$OUT/perfgen.log" 2>&1
project="$OUT/projects/q3big.lynx"; [[ -s "$project" ]] || { cat "$OUT/perfgen.txt"; exit 2; }
start() { # <who> <setup>: LYNX with a fresh profile; sets pid, conn, prof
    local who="$1" setup="$2" app="$APP"
    [[ "$who" == base* ]] && app="$BASE_APP"
    prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; printf 'startPage=0\n' > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    case "$setup" in
        again) ;; # (the base a second time: an export that is not the same twice would prove nothing)
        master) printf 'globalSampler=1\nglobalSamplerTrack=0\nextrasUserSet=tools.globalSampler\n' >> "$prof/LYNX/ui-options.txt" ;;
        insert) printf 'globalSampler=1\nglobalSamplerTrack=1\nextrasUserSet=tools.globalSampler\n' >> "$prof/LYNX/ui-options.txt" ;;
    esac
    LYNX_TRACE_UI=1 LYNX_PROFILE_DIR="$prof" "$app" --demo > "$OUT/$who-$setup.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || return 1
    sleep 5
    op ui.open "{\"file\":\"$project\"}" > /dev/null; sleep 6
}
stop() { kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null; }
datahash() { python3 -I -c '
import hashlib, sys
d = open(sys.argv[1], "rb").read(); i = d.find(b"data")
print(hashlib.sha256(d[i + 8:] if i >= 0 else d).hexdigest()[:16], len(d))' "$1" 2> /dev/null || echo "none 0"; }
: > "$OUT/export.txt"
for run in head:off head:master head:insert base:off base:again; do
    who="${run%%:*}"; setup="${run##*:}"
    if ! start "$who" "$setup"; then echo "$who $setup: no control API" | tee -a "$OUT/export.txt"; stop; continue; fi
    op file.export "{\"path\":\"$OUT/$who-$setup.wav\"}" > "$OUT/$who-$setup-export.json"
    echo "$who $setup: $(datahash "$OUT/$who-$setup.wav")" | tee -a "$OUT/export.txt"
    stop
done
off="$(grep '^head off:' "$OUT/export.txt" | awk '{print $3}')"; base="$(grep '^base off:' "$OUT/export.txt" | awk '{print $3}')"
rc=0
again="$(grep '^base again:' "$OUT/export.txt" | awk '{print $3}')"
[[ "$base" == "$again" ]] && echo "ok   (control) the base's export is the same twice" || echo "note the base's export differs from itself ($base, $again): the comparison can't tell"
if [[ -n "$off" && "$off" != none && "$off" == "$base" ]]; then echo "ok   export: off is byte for byte the base's sound ($off)"; else echo "FAIL export: off $off, base $base"; rc=1; fi
: > "$OUT/cpu.txt"
order=(off master insert base);
for round in 1 2 3; do
    for setup in "${order[@]}"; do
        who=head; s="$setup"; [[ "$setup" == base ]] && { who=base; s=off; }
        if ! start "$who" "$s"; then echo "$who $s: no control API"; stop; continue; fi
        op ui.action '{"id":"transport.play"}' > /dev/null; sleep 25
        log="$(find "$prof" -name ui.log | head -n 1)"
        python3 -I - "$log" "$setup" "$round" << 'EOF' | tee -a "$OUT/cpu.txt"
import re, statistics, sys
vals = [float(m) for m in re.findall(r"cpu ([\d.]+)%", open(sys.argv[1], errors="replace").read())] if sys.argv[1] else []
last = vals[-18:]
print(f"{sys.argv[2]} round {sys.argv[3]}: median {statistics.median(last):.1f} % of {len(last)} s" if last else f"{sys.argv[2]} round {sys.argv[3]}: no readings")
EOF
        stop
    done
    order=("${order[@]:1}" "${order[0]}")
done
python3 -I - "$OUT/cpu.txt" << 'EOF'
import re, statistics, sys
by = {}
for line in open(sys.argv[1]):
    if m := re.match(r"(\w+) round \d+: median ([\d.]+)", line):
        by.setdefault(m[1], []).append(float(m[2]))
for k in ("off", "master", "insert", "base"):
    v = by.get(k, [])
    print(f"== cpu {k}: " + (f"median of rounds {statistics.median(v):.1f} % (rounds {', '.join(f'{x:.1f}' for x in v)})" if v else "none"))
EOF
exit $rc
