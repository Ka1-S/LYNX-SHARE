#!/usr/bin/env bash
# Round 195g: Gross Beat's Slot banks without FL Studio (LYNX_NO_FL=1), as a user reaches them: Find an effect on the Master,
# a click on the preset box, Slot banks > Stutters, Ctrl+S, LYNX's renderer; then Slot banks > Grooves and gates. The
# render of a pitch-rising test loop has to stutter / follow the gate pattern. Every press and key through the X server.
#   APP: the build with the banks (green). BASE_APP (R5) and the released 0.1.35.1 have to be red at "Slot banks".
#   0.1.35.1 is also driven to its own LYNX presets (Time > Stutter 1/8): what a user had before.
# Then the null test: projects saved by 0.1.35.1 with Gross Beat set by hand sound bit for bit the same in APP.
set -uo pipefail
py=tests/round/gbpresets195g.py
url=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz
sum=715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0
w="$(mktemp -d)"
curl -fsSL --retry 4 -o "$w/old.tar.gz" "$url" && echo "$sum  $w/old.tar.gz" | sha256sum -c - && tar -C "$w" -xzf "$w/old.tar.gz" || exit 2
old="$(find "$w" -name LYNX -type f -perm -u+x | head -n 1)"
export PYTHONPATH="$PWD/examples:$PWD/tests/round"

drive() { # <name> <app> <mode>: one fresh profile, the test loop open, the steps of gbpresets195g.py
    local d="$OUT/$1" p="$w/$1" pid rc
    mkdir -p "$d" "$p/home/.config" "$p/tmp" "$p/LYNX"
    python3 "$py" make "$p/proj" || return 2
    printf '40 60 2400 1300' > "$p/LYNX/main-window.txt"
    # (a user who has used LYNX before opens a file: no welcome card, no audio question)
    printf 'choice=skip\npending=0\nnext3Hidden=0\nticked=0\ntipsOff=0\n' > "$p/LYNX/onboarding.txt"
    printf '2026-12-27T19:58:44.453-03:00' > "$p/LYNX/setup-done.txt"
    printf 'uiScale=100\n' > "$p/LYNX/ui-options.txt"
    HOME="$p/home" XDG_CONFIG_HOME="$p/home/.config" LYNX_PROFILE_DIR="$p" TMPDIR="$p/tmp" "$2" "$p/proj/open.lynx" --demo > "$d/app.log" 2>&1 & pid=$!
    HOME="$p/home" XDG_CONFIG_HOME="$p/home/.config" LYNX_PROFILE_DIR="$p" TMPDIR="$p/tmp" RUN_APP="$2" RUN_PROJECT="$p/proj/open.lynx" RUN_MODE="$3" \
        timeout 600 python3 "$py" run "$d" | tee "$d/report.txt"; rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    cp "$p/proj/open.lynx" "$d/saved.lynx" 2> /dev/null
    return "$rc"
}

rc=0
echo "== head (the banks)"; drive head "$APP" new || rc=1
if [[ -n "${BASE_APP:-}" ]]; then
    echo "== base (R5)"; if drive base "$BASE_APP" new; then echo "FAIL the base is green too: the row says nothing"; rc=1; else echo "base red, as it must be"; fi
fi
echo "== 0.1.35.1"; if drive old "$old" new; then echo "FAIL 0.1.35.1 is green too"; rc=1; else echo "0.1.35.1 red, as it must be"; fi
echo "== 0.1.35.1, its own LYNX presets (what a user had)"; drive oldpresets "$old" old-presets || echo "(0.1.35.1's own presets: see the lines above)"

# ---- null test: projects saved by 0.1.35.1 with Gross Beat set by hand
echo "== null test"
n="$w/null"; mkdir -p "$n/plain" "$n/saved"
python3 "$py" handset "$n/plain" "$OUT/oldpresets/saved.lynx" || rc=1
for f in "$n"/plain/*.lynx; do
    b="$(basename "$f")"
    timeout 300 "$old" --convert190rm "$f" "$n/saved/$b" > /dev/null 2>&1
    grep -q '^result=OK' "$n/saved/$b.txt" || { echo "not saved by 0.1.35.1: $b"; rc=1; }
done
[[ -f "$OUT/oldpresets/saved.lynx" ]] && cp "$OUT/oldpresets/saved.lynx" "$n/saved/gui-saved-0.1.35.1.lynx"
mkdir -p "$OUT/null"; cp "$n"/saved/*.lynx "$OUT/null/"
same=0; all=0
for f in "$n"/saved/*.lynx; do
    b="$(basename "$f")"; all=$((all + 1))
    sums=""
    for who in old old2 head; do
        a="$old"; [[ $who == head ]] && a="$APP"
        timeout 300 "$a" --render "$f" "$n/$who.wav" 8 > /dev/null 2>&1
        sums+=" $(md5sum < "$n/$who.wav" 2> /dev/null | cut -c1-12)"; rm -f "$n/$who.wav"
    done
    read -r so so2 sh <<< "$sums"
    echo "$b: 0.1.35.1 $so (again $so2), head $sh"
    [[ "$so" == "$so2" ]] || echo "  (0.1.35.1 differs from itself)"
    [[ -n "$so" && "$so" == "$sh" ]] && same=$((same + 1))
done
echo "null test: $same of $all projects sound bit for bit the same as in 0.1.35.1"
[[ $all -gt 0 && $same == "$all" ]] || rc=1
[[ $rc == 0 ]] && echo "gbpresets195g.sh: OK"
exit $rc
