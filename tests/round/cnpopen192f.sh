#!/usr/bin/env bash
# Round 192f (issue #545): a Cakewalk Next project (this check's own, tests/round/cnpopen192f.py) opened the two ways a user
# opens it: "arg" = the system's "Open with" (the .cnp as LYNX's first argument), "open" = File > Open... by real clicks and
# the path typed into the file dialog. Then its song is read through --demo and exported by real input. 0.1.35.1 and the
# base (BASE_APP) can't open it (red); the head must, both ways. Pictures in $OUT.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
drive() { # <who> <app> <arg|open>
    local d="$OUT/$1-$3" p="$TMPDIR/$1-$3" pid rc first=(); mkdir -p "$d" "$p/home" "$p/tmp" "$p/LYNX" "$p/out"
    python3 -I "$here/cnpopen192f.py" write "$p" || return 2
    printf 'format=0\nwavBits=32\nsampleRate=44100\ntail=0\n' > "$p/LYNX/export-settings.txt"
    [[ $3 == arg ]] && first=("$p/Song/Song.cnp")
    LYNX_PROFILE_DIR="$p" HOME="$p/home" LYNX_FILE_DIALOG=builtin TMPDIR="$p/tmp" "$2" "${first[@]}" --demo > "$d/app.log" 2>&1 & pid=$!
    LYNX_PROFILE_DIR="$p" timeout 900 python3 "$here/cnpopen192f.py" drive "$d" "$p/out/song.wav" "$3" "$p/Song/Song.cnp" | tee "$d/report.txt"; rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    cp "$p/out/song.wav" "$d/" 2> /dev/null
    return "$rc"
}
rc=0
rel="$TMPDIR/rel135"; mkdir -p "$rel"
if gh release download v0.1.35.1-beta -R "${GITHUB_REPOSITORY:-Ka1-S/LYNX-SHARE}" -p 'LYNX-0.1.35.1-beta-linux-x86_64.tar.gz' -D "$rel" > /dev/null 2>&1 \
   && tar -xzf "$rel"/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz -C "$rel" && relapp=$(find "$rel" -type f -name LYNX -perm -u+x | head -n 1) && [[ -n "$relapp" ]]; then
    for how in arg open; do echo "== 0.1.35.1, $how"; drive rel135 "$relapp" $how && { echo "FAIL 0.1.35.1 opens it too ($how)"; rc=1; }; done
else
    echo "FAIL 0.1.35.1 could not be downloaded"; rc=1
fi
if [[ -n "${BASE_APP:-}" ]]; then for how in arg open; do echo "== base, $how"; drive base "$BASE_APP" $how && { echo "FAIL the base is green too ($how)"; rc=1; }; done; fi
for how in arg open; do echo "== head, $how"; drive head "$APP" $how || rc=1; done
[[ $rc == 0 ]] && echo "cnpopen192f.sh: OK"; exit $rc
