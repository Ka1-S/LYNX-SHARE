#!/bin/bash
# run.sh <part>: the table of round 192e (#493): old/ = the released 0.1.35.1, main/ = main 03aabe0b1f (+ tests), new/ = d46cdc7840
set -uo pipefail
T=$PWD/t; O=$PWD/out; mkdir -p "$O"; P="python3 -I"; rel=$(find "$PWD/old" -name LYNX -type f | head -1); main=$PWD/main/LYNX; new=$PWD/new/LYNX; ls -la "$rel" "$main" "$new"; nproc
drop() { find "$O" -name '*.raw' -delete; find "$O" -name 'sweep.wav' -delete; }
case $1 in
tables)
    for a in 1 0; do $P t/clipedits192e.py "$rel" "$O/m" "old-ahead$a" $a; $P t/clipedits192e.py "$new" "$O/m" "new-ahead$a" $a; done
    for k in 1 2 3; do for a in 1 0; do $P t/clipedits192e.py "$new" "$O/m" "new-sideways-ahead$a-$k" $a drag-sideways; done; done ;;
kinds)
    for kind in old no-ids same-ids; do for v in old new; do app=$rel; [[ $v == new ]] && app=$new
        CLIPEDITS_SONG=$kind $P t/clipedits192e.py "$app" "$O/m" "$v-$kind" 1 delete split-at-silence drag-sideways drag-to-another-track delete-another-clip drag-another-clip; done; done
    for a in 1 0; do echo "== low tone, 0.1.35.1, a click on the ruler, ahead $a"; $P t/lowtone.py "$rel" "$O/l" "old-jump$a" $a jump; echo "== low tone, new, drag sideways and undo, ahead $a"; $P t/lowtone.py "$new" "$O/l" "new-drag$a" $a drag; done ;;
bits)
    export LYNX_OFFLINE=1 LYNX_NO_FL=1; python3 t/projects.py "$T"
    python3 - "$T" <<'P'
import json, sys
s = json.load(open(sys.argv[1] + '/clipedits192e_031.lynx')); s['channels'][0]['sample'] = sys.argv[1] + '/tone.wav'; json.dump(s, open(sys.argv[1] + '/saved031.lynx', 'w'))
P
    for p in sunrise latebus clips1501 tempo saved031; do for v in old main new; do app=$rel; [[ $v == main ]] && app=$main; [[ $v == new ]] && app=$new
        h=$PWD/h-$v-$p; mkdir -p "$h"; env HOME="$h" XDG_RUNTIME_DIR="$h" LYNX_PROFILE_DIR="$h/p" timeout 600 xvfb-run -a "$app" --render "$T/$p.lynx" "$PWD/$v-$p.wav" 60 > "$O/render-$v-$p.log" 2>&1; done
        ls -la old-$p.wav main-$p.wav new-$p.wav | awk '{print $5, $9}'
        cmp main-$p.wav new-$p.wav && echo "export $p: main and new byte for byte the same"; cmp old-$p.wav new-$p.wav && echo "export $p: 0.1.35.1 and new byte for byte the same"; done
    for a in 1 0; do for against in main old; do was=$main; [[ $against == old ]] && was=$rel
      for t in 1 2 3 4 5 6 7 8; do
        $P t/plain.py "$was" "$PWD/b" was $a > /dev/null 2>&1; $P t/plain.py "$new" "$PWD/b" new $a > /dev/null 2>&1
        r=$(timeout 200 $P t/bits2.py b/work-was/out.raw b/work-new/out.raw); echo "$against against new, render ahead $a, pair $t: $r"; [[ "$r" == *", 0 frames without a match, blocks left out at []"* ]] && { echo "CLEAN $against ahead $a"; break; }; done; done; done ;;
rows)
    for v in old main before new; do app=$PWD/$v/LYNX; h=$PWD/h-$v; mkdir -p "$h"; env HOME="$h" XDG_RUNTIME_DIR="$h" TMPDIR="$h" LYNX_PROFILE_DIR="$h/p" LYNX_OFFLINE=1 LYNX_NO_FL=1 timeout 1500 xvfb-run -a "$app" --round190untest "$O/rows-$v.txt" 20 > "$O/rows-$v.log" 2>&1
        echo "== $v, exit $?"; grep -E "[ER]: |^result" "$O/rows-$v.txt"; done ;;
esac 2>&1 | tee "$O/$1.txt"
drop
