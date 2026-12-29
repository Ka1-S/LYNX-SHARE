#!/usr/bin/env bash
# Round 192a: LYNX closed while an export hangs in a plug-in, with real mouse and keys (for tools/ci-round-linux.sh; on a Mac: exportmac192a.sh). 0.1.35.1 as published, LYNX_CI_BASE, this tree
#   stuck-quit         "Discard": its windows are gone and LYNX has ended within a second of the click, and no half file is left (0.1.35.1 is gone too, but leaves one)
#   stuck-quit-again   ... and a second after the click LYNX is started again: a LYNX to work with
#   save-stuck         "Save", the disk slow from then on (each fsync 3 s longer): the project is saved whole, whatever hangs, and then LYNX ends
#   close-realtime     a real-time export that is not stuck: "Discard" ends LYNX as before (the times of both builds are printed)
#   quit, quitfull     round 192b's rows (boxstill192b.py): a zipped loop package or a DAWproject file that is still being written stays in sight until it is whole, and what failed is seen
# env: TIMES (3)
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
for i in 1 2 3; do sudo apt-get update -q > /dev/null 2>&1 && sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q xvfb openbox xdotool x11-utils imagemagick lv2-dev > "$OUT/apt.log" 2>&1 && break; sleep 20; done
work="$TMPDIR/quitaway"; mkdir -p "$work/rel"
curl -fsSL -o "$work/rel.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz || { echo "no 0.1.35.1 to compare with"; exit 2; }
tar -C "$work/rel" -xzf "$work/rel.tar.gz"; REL_APP="$(find "$work/rel" -name LYNX -type f -perm -u+x | head -n 1)"; sides192a release
demo="$(find "$work/rel" -name 'Demo.lynx' | head -n 1)"; [ -n "$demo" ] || demo="resources/demos/LYNX Demo - Late Bus.lynx"
tests/round/stuckplug192b.sh /usr/include "$work/lv2s" || exit 2
cc -shared -fPIC -O2 tests/round/fsync192b.c -o "$work/slow.so" -ldl || exit 2
export LYNX_FILE_DIALOG=builtin LYNX_OFFLINE=1 LYNX_NO_FL=1; n=70; declare -A bad; tried=0
desk() { n=$((n + 1)); Xvfb ":$n" -screen 0 1920x1080x24 -nolisten tcp > "$1/xvfb.log" 2>&1 & x=$!; sleep 2; DISPLAY=":$n" openbox > "$1/wm.log" 2>&1 & w=$!; sleep 2; }
gone() { kill $w $x 2> /dev/null; wait $w $x 2> /dev/null; }
for k in $(seq "${TIMES:-3}"); do for then in stuck-quit stuck-quit-again; do for b in rel base head; do
    case $b in rel) app="$REL_APP";; base) app="${BASE_APP:-}";; head) app="$APP";; esac; [ -n "$app" ] || continue # (the base, left out on purpose)
    name="$b-$then-$k"; d="$OUT/$name"; mkdir -p "$d"; cp "$demo" "$d/song.lynx"; chmod u+w "$d/song.lynx"; desk "$d"
    DISPLAY=":$n" LV2_PATH="$work/lv2s" timeout 600 python3 tests/round/exportfreeze192b.py . "$app" "$d" "$name" --project "$d/song.lynx" --plugins "$work/lv2s" --plugin Never --rounds 1 --then "$then" > "$d/row.log" 2>&1; rc=$?
    grep "^$name {" "$d/row.log" || { echo "$name: NO ROW, exit $rc"; tail -n 5 "$d/row.log"; }
    [ $rc = 0 ] && echo "ok   $name" || { echo "FAIL $name"; bad[$b]=$((${bad[$b]:-0} + 1)); }
    gone
done; done; done
cc -shared -fPIC -O2 tests/round/slowfsync192a.c -o "$work/slowfsync.so" -ldl || exit 2
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -q jackd2 > /dev/null 2>&1; jackd --no-realtime -d dummy -r 48000 -p 512 > "$OUT/jackd.log" 2>&1 & jack=$!; sleep 3; kill -0 $jack || { echo "no sound server"; cat "$OUT/jackd.log"; exit 2; }
for k in $(seq "${TIMES:-3}"); do for row in save-stuck close-realtime; do for b in rel base head; do
    case $b in rel) app="$REL_APP";; base) app="${BASE_APP:-}";; head) app="$APP";; esac; [ -n "$app" ] || continue
    name="$b-$row-$k"; d="$OUT/$name"; mkdir -p "$d"; cp "$demo" "$d/song.lynx"; chmod u+w "$d/song.lynx"; desk "$d"
    if [ $row = save-stuck ]; then args=(--save --slow-from "$d/slow" --plugins "$work/lv2s" --plugin Never); else args=(--realtime); fi
    printf '#!/bin/bash\nexport LD_PRELOAD="%s" SLOWFSYNC_MS=3000 SLOWFSYNC_FROM="%s"\nexec "%s" "$@"\n' "$work/slowfsync.so" "$d/slow" "$app" > "$d/lynx.sh"; chmod +x "$d/lynx.sh"
    DISPLAY=":$n" LV2_PATH="$work/lv2s" timeout 600 python3 tests/round/exportfreeze192b.py . "$d/lynx.sh" "$d" "$name" --project "$d/song.lynx" --rounds 1 --then close "${args[@]}" > "$d/row.log" 2>&1; rc=$?
    grep "^$name {" "$d/row.log" || { echo "$name: NO ROW, exit $rc"; tail -n 5 "$d/row.log"; }
    [ $rc = 0 ] && echo "ok   $name" || { echo "FAIL $name"; bad[$b]=$((${bad[$b]:-0} + 1)); }
    gone
done; done; done
kill $jack
small="$work/small"; mkdir -p "$small"; sudo mount -t tmpfs -o "size=300m,uid=$(id -u)" tmpfs "$small" || exit 2
for b in base head; do
    case $b in base) app="${BASE_APP:-}";; head) app="$APP";; esac; [ -n "$app" ] || continue
    for rows in quit quitfull; do
        d="$OUT/$b-$rows"; mkdir -p "$d"; desk "$d"; extra=(); [ $rows = quitfull ] && extra=(--small "$small")
        DISPLAY=":$n" timeout 3000 python3 tests/round/boxstill192b.py . "$app" "$d" "$b" --slow "$work/slow.so" --rows $rows --rounds 2 "${extra[@]}" > "$d/row.log" 2>&1; rc=$?
        grep -aE "^(ok|FAIL|$b)|\{" "$d/row.log" | cut -c1-900; [ $rc = 0 ] && echo "ok   $b $rows" || { echo "FAIL $b $rows (exit $rc)"; tail -n 4 "$d/row.log" | cut -c1-300; bad[$b]=$((${bad[$b]:-0} + 1)); }
        gone
    done
done
sudo umount -l "$small"; echo "red: 0.1.35.1 ${bad[rel]:-0}, base ${bad[base]:-0}, this tree ${bad[head]:-0}"
[ "${bad[head]:-0}" = 0 ]
