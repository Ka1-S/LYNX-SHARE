#!/usr/bin/env bash
# Rounds 192a and 192b: LYNX closed by its main window's button during a real-time export, "Save" answered, on a quick and on a slow disk (each fsync
# takes 3 s longer from the click on), with real mouse and keys (for tools/ci-round-linux.sh; the row: tests/round/exportfreeze192b.py --save).
# Builds: 0.1.35.1 as published, LYNX_CI_BASE, this tree; TIMES rounds of each (5). Red only where this tree is wrong.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
for i in 1 2 3; do sudo apt-get update -q > /dev/null 2>&1 && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q xvfb openbox xdotool x11-utils imagemagick jackd2 > "$OUT/apt.log" 2>&1 && break; sleep 20; done
work="$TMPDIR/quitboth"; mkdir -p "$work/rel"
cc -shared -fPIC -O2 tests/round/slowfsync192a.c -o "$work/slowfsync.so" -ldl || exit 2
curl -fsSL -o "$work/rel.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz || { echo "no 0.1.35.1 to compare with"; exit 2; }
tar -C "$work/rel" -xzf "$work/rel.tar.gz"; REL_APP="$(find "$work/rel" -name LYNX -type f -perm -u+x | head -n 1)"
sides192a release
demo="$(find "$work/rel" -name 'Demo.lynx' | head -n 1)"; [ -n "$demo" ] || demo="resources/demos/LYNX Demo - Late Bus.lynx"; echo "project: $demo"
jackd --no-realtime -d dummy -r 48000 -p 512 > "$OUT/jackd.log" 2>&1 & jack=$!; sleep 3; kill -0 $jack || { echo "no sound server"; cat "$OUT/jackd.log"; exit 2; }
export LYNX_FILE_DIALOG=builtin LYNX_OFFLINE=1 LYNX_NO_FL=1; n=90; declare -A bad
for k in $(seq "${TIMES:-5}"); do for ms in 0 3000; do for b in rel base head; do
    case $b in rel) app="$REL_APP";; base) app="${BASE_APP:-}";; head) app="$APP";; esac; [ -n "$app" ] || continue # (the base, left out on purpose)
    n=$((n + 1)); name="$b-$ms-$k"; d="$OUT/$name"; mkdir -p "$d"; cp "$demo" "$d/song.lynx"; chmod u+w "$d/song.lynx"
    printf '#!/bin/bash\nexport LD_PRELOAD="%s" SLOWFSYNC_MS=%s SLOWFSYNC_FROM="%s"\nexec "%s" "$@"\n' "$work/slowfsync.so" "$ms" "$d/slow" "$app" > "$d/lynx.sh"; chmod +x "$d/lynx.sh"
    Xvfb ":$n" -screen 0 1920x1080x24 -nolisten tcp > "$d/xvfb.log" 2>&1 & x=$!; sleep 2; DISPLAY=":$n" openbox > "$d/wm.log" 2>&1 & w=$!; sleep 2
    DISPLAY=":$n" timeout 600 python3 tests/round/exportfreeze192b.py . "$d/lynx.sh" "$d" "$name" --project "$d/song.lynx" --rounds 1 --realtime --then close --save --slow-from "$d/slow" > "$d/row.log" 2>&1; rc=$?
    grep "^$name {" "$d/row.log" || { echo "$name: NO ROW, exit $rc"; tail -n 5 "$d/row.log"; }
    [ $rc = 0 ] && echo "ok   $name" || { echo "FAIL $name"; bad[$b]=$((${bad[$b]:-0} + 1)); }
    kill $w $x 2> /dev/null; wait $w $x 2> /dev/null
done; done; done
# "Save" on a full disk while the export hangs in a plug-in that never returns: LYNX never ends without a copy the next start offers, or without
# saying so. small: a disk of 60 MB for the project (full-project) or for LYNX's own folder too (full-all)
sudo apt-get install -y -q lv2-dev > /dev/null 2>&1; tests/round/stuckplug192b.sh /usr/include "$work/lv2s" || exit 2
for k in $(seq "${FULL_TIMES:-2}"); do for then in full-project full-all full-export; do for b in base head; do
    case $b in base) app="${BASE_APP:-}";; head) app="$APP";; esac; [ -n "$app" ] || continue # (the base, left out on purpose)
    n=$((n + 1)); name="$b-$then-$k"; d="$OUT/$name"; small="$work/small-$name"; mkdir -p "$d" "$small"; sudo mount -t tmpfs -o "size=60m,uid=$(id -u)" tmpfs "$small" || exit 2
    hung="--plugins $work/lv2s --plugin Never"; [ $then = full-export ] && hung=
    to="$d"; [ $then = full-all ] && to="$small/run" && mkdir -p "$to"; cp "$demo" "$small/song.lynx"; chmod u+w "$small/song.lynx"
    printf '#!/bin/bash\nexec "%s" "$@"\n' "$app" > "$to/lynx.sh"; chmod +x "$to/lynx.sh"
    Xvfb ":$n" -screen 0 1920x1080x24 -nolisten tcp > "$d/xvfb.log" 2>&1 & x=$!; sleep 2; DISPLAY=":$n" openbox > "$d/wm.log" 2>&1 & w=$!; sleep 2
    DISPLAY=":$n" LV2_PATH="$work/lv2s" PICTURES="$d" timeout 900 python3 tests/round/exportfreeze192b.py . "$to/lynx.sh" "$to" "$name" --project "$small/song.lynx" $hung --rounds 1 --then $then > "$d/row.log" 2>&1; rc=$?
    grep "^$name {" "$d/row.log" || { echo "$name: NO ROW, exit $rc"; tail -n 5 "$d/row.log"; }
    [ $rc = 0 ] && echo "ok   $name" || { echo "FAIL $name"; bad[$b]=$((${bad[$b]:-0} + 1)); }
    [ "$to" = "$d" ] || cp "$to"/*.png "$to"/lynx.out "$d/" 2> /dev/null
    kill $w $x 2> /dev/null; wait $w $x 2> /dev/null; sudo umount -l "$small"
done; done; done
kill $jack; echo "red: 0.1.35.1 ${bad[rel]:-0}, base ${bad[base]:-0}, this tree ${bad[head]:-0}, of $((2 * ${TIMES:-5})) each, and $((3 * ${FULL_TIMES:-2})) more on a full disk for the last two"
[ "${bad[head]:-0}" = 0 ]
