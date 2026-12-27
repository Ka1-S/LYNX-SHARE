#!/usr/bin/env bash
# Round 192f (discussion #577): the null test. Every built-in effect and instrument and the mixer path, this tree against the
# base commit it started from, bit for bit at 44.1, 48, 88.2, 96, 176.4 and 192 kHz.
# (Sawer at 176.4 kHz is meant to differ: its guard filter ran away there, wip/192f-sawer.) The base runs twice: what isn't the same twice in one
# build (a random start) is listed on its own and counts for nothing.
set -uo pipefail
BASE=03aabe0b1f
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"
FL="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
OBJ=$(find "$PWD/build-local" -mindepth 2 -name '*.o'); HERE=$PWD
git cat-file -e "$BASE^{commit}" 2>/dev/null || git fetch -q --unshallow origin || git fetch -q origin "$(git rev-parse HEAD)" --depth=2000
mkdir -p "$PWD/../null-base" && git archive "$BASE" | tar -x -C "$PWD/../null-base" || { echo "no base"; exit 2; }
cp tools/ratecheck.cpp ../null-base/tools/ratecheck.cpp # (the same tool on both sides)
build() { # tree, name
    cd "$1" || exit 2; mkdir -p build-null
    for f in $CORE tools/ratecheck.cpp; do
        [[ -f $f ]] || continue
        extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
        echo "g++ $FL $extra -c $f -o build-null/$(echo "$f" | tr / _).o"
    done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build-$2.log" 2>&1 || { tail -n 20 "$OUT/build-$2.log"; exit 2; }
    g++ build-null/*.o $OBJ -lpthread -ldl -o "$HERE/ratecheck-$2" || exit 2; cd "$HERE" || exit 2
}
build "$HERE/../null-base" base; build "$HERE" head
one() { # build, output, unit
    IFS=$'\t' read -r what name <<< "$3"; f="$OUT/$2/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _).tsv"
    timeout 900 "./ratecheck-$1" "$what" --only "$name" --configs 24 --seconds 1.5 --hash --rates 44100,48000,88200,96000,176400,192000 > "$f" 2> /dev/null || echo "$1 $2 $3: exit $?" >> "$OUT/failed.txt"
}
export -f one
./ratecheck-head list > "$OUT/list.txt"; touch "$OUT/failed.txt"
for run in "base base" "base again" "head head"; do
    read -r exe to <<< "$run"; mkdir -p "$OUT/$to"
    "./ratecheck-$exe" mix --hash --rates 44100,48000,88200,96000,176400,192000 > "$OUT/$to/mix.tsv" 2> /dev/null || echo "$run mix: exit $?" >> "$OUT/failed.txt"
    xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'one "$1" "$2" "$3"' _ "$exe" "$to" {}
    cat "$OUT/$to"/*.tsv | grep -v '^#' | sort > "$OUT/$to.tsv"; wc -l "$OUT/$to.tsv"
done
cat "$OUT/failed.txt"
python3 -I - "$OUT" <<'PY'
import sys, collections
def read(n):
    d = {}
    for line in open(f'{sys.argv[1]}/{n}.tsv', encoding='utf-8', errors='replace'):
        c = line.rstrip('\n').split('\t'); d[tuple(c[:3])] = c[3:]
    return d
base, again, head = read('base'), read('again'), read('head')
loose = {k for k in base if again.get(k) != base[k]}
meant = [k for k in base if k[0] == 'Sawer' and k[2] == '176400']
moved = [k for k in base if k not in loose and k not in meant and head.get(k) != base[k]]
print(f'Sawer at 176.4 kHz, meant to differ: {sum(head.get(k) != base[k] for k in meant)} of {len(meant)}')
print(f'{len(base)} renders of {len({k[0] for k in base})} units; {len(loose)} not repeatable in the base itself: {sorted({k[0] for k in loose})}')
print(f'only in one of the two: {sorted(set(base) ^ set(head))[:10]}')
for k in moved[:60]: print('DIFFERENT', *k, base[k], head.get(k), sep='\t')
print('NULL' if not moved and not set(base) ^ set(head) else f'{len(moved)} renders differ')
sys.exit(bool(moved) or bool(set(base) ^ set(head)))
PY
rc=$?; [[ -s "$OUT/failed.txt" ]] && rc=1; exit $rc
