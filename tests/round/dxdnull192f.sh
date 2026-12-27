#!/usr/bin/env bash
# Round 192f (discussion #577): the null test. Every built-in effect and instrument and the mixer path, this tree against the
# base commit it started from, bit for bit at 44.1, 48, 88.2, 96, 176.4 and 192 kHz.
# Two bases: the last release (BASE; nothing may differ) and this branch's own starting point (OWN), which says whether a
# difference is this branch's or came with 0.1.36. Against OWN also the processor time at 44.1 and 48 kHz, as counted
# instructions (callgrind: the same twice, unlike a clock on a shared machine).
# (Sawer at 176.4 kHz alone is meant to differ: the old one leaves a constant offset there after its notes, bda029fb09. The
# report shows both builds' levels side by side, and it is red if the old one leaves nothing or the new one does.)
# ONLY=<unit>: that unit alone, without the instruction count. The base runs twice: what isn't the same twice in one
# build (a random start) is listed on its own and counts for nothing.
set -uo pipefail
BASE=dc81d413c2 # v0.1.35.1-beta
OWN=e3fa4f7c23
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/fxaudit.sh)"
FL="$FL -Ithird_party/opus/include -Ithird_party/libxmp-lite/include/libxmp-lite -iquote tests -iquote tools"
OBJ=$(find "$PWD/build-local" -mindepth 2 -name '*.o'); HERE=$PWD
git cat-file -e "$BASE^{commit}" 2>/dev/null && git cat-file -e "$OWN^{commit}" 2>/dev/null || git fetch -q --unshallow origin || git fetch -q origin "$(git rev-parse HEAD)" --depth=2000
for tree in "base $BASE" "own $OWN"; do
    read -r dir commit <<< "$tree"
    mkdir -p "../null-$dir" && git archive "$commit" | tar -x -C "../null-$dir" || { echo "no $dir"; exit 2; }
    cp tools/ratecheck.cpp "../null-$dir/tools/ratecheck.cpp" # (the same tool on every side)
done
build() { # tree, name
    cd "$1" || exit 2; mkdir -p build-null
    for f in $CORE tools/ratecheck.cpp; do
        [[ -f $f ]] || continue
        extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
        echo "g++ $FL $extra -c $f -o build-null/$(echo "$f" | tr / _).o"
    done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build-$2.log" 2>&1 || { tail -n 20 "$OUT/build-$2.log"; exit 2; }
    g++ build-null/*.o $OBJ -lpthread -ldl -o "$HERE/ratecheck-$2" || exit 2; cd "$HERE" || exit 2
}
build "$HERE/../null-base" base; build "$HERE/../null-own" own; build "$HERE" head
one() { # build, output, unit
    IFS=$'\t' read -r what name <<< "$3"; f="$OUT/$2/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _).tsv"
    timeout 900 "./ratecheck-$1" "$what" --only "$name" --configs 24 --seconds 1.5 --hash --rates 44100,48000,88200,96000,176400,192000 > "$f" 2> /dev/null || echo "$1 $2 $3: exit $?" >> "$OUT/failed.txt"
}
export -f one
./ratecheck-head list > "$OUT/list.txt"; [[ -z ${ONLY:-} ]] || { grep -P "\t$ONLY\$" "$OUT/list.txt" > "$OUT/one.txt" || exit 2; mv "$OUT/one.txt" "$OUT/list.txt"; }; touch "$OUT/failed.txt"
play() { # build, output, units
    exe=$1 to=$2; mkdir -p "$OUT/$to"
    "./ratecheck-$exe" mix --hash --rates 44100,48000,88200,96000,176400,192000 > "$OUT/$to/mix.tsv" 2> /dev/null || echo "$exe $to mix: exit $?" >> "$OUT/failed.txt"
    xargs -a "$3" -d '\n' -P 4 -I{} bash -c 'one "$1" "$2" "$3"' _ "$exe" "$to" {}
    cat "$OUT/$to"/*.tsv | grep -v '^#' | sort > "$OUT/$to.tsv"; wc -l "$OUT/$to.tsv"
}
play base base "$OUT/list.txt"; play base again "$OUT/list.txt"; play head head "$OUT/list.txt"
# the branch point only for the units that differ from the release
python3 -I - "$OUT" <<'PY'
import sys
o = sys.argv[1]
lines = {n: set(open(f'{o}/{n}.tsv', encoding='utf-8', errors='replace')) for n in ('base', 'head')}
units = {l.split('\t')[0] for l in lines['base'] ^ lines['head']}
open(f'{o}/differing.txt', 'w', encoding='utf-8').writelines(l for l in open(f'{o}/list.txt', encoding='utf-8') if l.rstrip('\n').split('\t')[1] in units)
PY
wc -l "$OUT/differing.txt"; play own own "$OUT/differing.txt"
cat "$OUT/failed.txt"
python3 -I - "$OUT" <<'PY'
import sys, collections
def read(n):
    d = {}
    for line in open(f'{sys.argv[1]}/{n}.tsv', encoding='utf-8', errors='replace'):
        c = line.rstrip('\n').split('\t'); d[tuple(c[:3])] = c[3:]
    return d
base, again, own, head = read('base'), read('again'), read('own'), read('head')
loose = {k for k in base if again.get(k) != base[k]}
meant = [k for k in base if k[0] == 'Sawer' and k[2] == '176400']
moved = [k for k in base if k not in loose and k not in meant and head.get(k) != base[k]]
print(f'Sawer at 176.4 kHz, meant to differ: {sum(head.get(k) != base[k] for k in meant)} of {len(meant)}')
print(f'{len(base)} renders of {len({k[0] for k in base})} units; {len(loose)} not repeatable in the base itself: {sorted({k[0] for k in loose})}')
print(f'only in one of the two: {sorted(set(base) ^ set(head))[:10]}')
mine = [k for k in own if k not in loose and head.get(k) != own[k]]
print(f'against the branch point: {len(mine)} of {len(own)} differ')
for k in mine[:60]: print('THIS BRANCH', *k, own[k], head.get(k), sep='\t')
units = {}
for k in moved: units.setdefault(k[0], []).append(k)
for u, ks in units.items(): print('DIFFERENT', u, f'{len(ks)} of {sum(b[0] == u for b in base)}', 'this branch' if any(k in mine for k in ks) else 'came with 0.1.36', sep='\t')
for k in moved[:200]: print('DIFFERENT AT', *k, base[k], head.get(k), sep='\t')
print('NULL' if not moved and not set(base) ^ set(head) else f'{len(moved)} renders differ')
sys.exit(bool(moved) or bool(set(base) ^ set(head)))
PY
rc=$?; [[ -s "$OUT/failed.txt" ]] && rc=1
for b in base head; do "./ratecheck-$b" gen --only Sawer --configs 24 --seconds 4 --levels --rates 176400,192000 2> /dev/null | grep -v '^#' > "$OUT/sawer-$b.tsv"; done
python3 -I - "$OUT" <<'PY' || rc=1
import sys
def read(n):
    return {tuple(c[1:3]): [float(x) for x in c[3:]] for c in (l.rstrip('\n').split('\t') for l in open(f'{sys.argv[1]}/sawer-{n}.tsv', encoding='utf-8', errors='replace'))}
old, new = read('base'), read('head')
print('Sawer at 176.4 kHz: peak / RMS / peak and mean of the last half second, 1.3 s after its last note')
left = bad = 0
for k in old:
    if k[1] != '176400': continue
    a, b, usual = old[k], new.get(k, [0] * 5), new.get((k[0], '192000'), [0] * 5)
    show = lambda v: f'{v[1]:.4f} / {v[2]:.4f} / {v[3]:.4f} {v[4]:+.4f}' if v[0] else 'not finite'
    left += not a[0] or a[3] > 0.001 and a[3] > 10 * usual[3]
    wrong = not b[0] or b[3] > 0.001 and b[3] > 2 * usual[3]; bad += wrong
    print(f'  {k[0]}\told {show(a)}\tnew {show(b)}\tnew at 192 kHz {show(usual)}' + ('\tWRONG' if wrong else ''))
print(f'the old one leaves something in {left} settings, the new one in {bad}')
sys.exit(left == 0 or bad > 0)
PY
[[ -z ${ONLY:-} ]] || exit $rc
# the processor time at the usual rates
command -v valgrind > /dev/null || sudo apt-get install -y -qq valgrind > "$OUT/apt.log" 2>&1; mkdir -p "$OUT/count"
count() { # unit
    IFS=$'\t' read -r what name <<< "$1"; line="$1"
    for b in own head; do
        n=$(timeout 900 valgrind --tool=callgrind --callgrind-out-file=/dev/null "./ratecheck-$b" "$what" --only "$name" --configs 2 --seconds 0.5 --hash --rates 44100,48000 2>&1 > /dev/null | sed -n 's/.*Collected : //p')
        line="$line"$'\t'"${n:-0}"
    done
    echo "$line" > "$OUT/count/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _)"
}
export -f count
xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'count "$1"' _ {}
cat "$OUT"/count/* > "$OUT/count.tsv"
python3 -I - "$OUT/count.tsv" <<'PY' || rc=1
import sys
rows, bad = [], []
for line in open(sys.argv[1], encoding='utf-8'):
    kind, name, a, b = line.rstrip('\n').split('\t'); a, b = int(a), int(b)
    if min(a, b) == 0: bad.append(name)
    else: rows.append((b / a - 1, name, a, b))
rows.sort(reverse=True)
print(f'instructions at 44.1 and 48 kHz, this branch against its starting point: {len(rows)} units, all together {sum(r[3] for r in rows) / max(1, sum(r[2] for r in rows)) - 1:+.3%}; not counted: {bad}')
for r in rows[:15] + rows[-5:]: print(f'  {r[0]:+.2%}\t{r[1]}\t{r[2] / 1e6:.1f} -> {r[3] / 1e6:.1f} M')
sys.exit(bool(bad) or not rows or rows[0][0] > 0.01)
PY
exit $rc
