#!/usr/bin/env bash
# Round 193d: projects saved by the released 0.1.35.1, with automation on every stored parameter of all of LYNX's own effects
# (and three synths), sound bit for bit the same in this build, and a save keeps every target. The parameter numbers shifted
# by one have to sound different (the red run).
set -uo pipefail
url=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz
sum=715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0
w="$(mktemp -d)"; py=tests/round/oldauto193d.py
curl -fsSL --retry 4 -o "$w/old.tar.gz" "$url" && echo "$sum  $w/old.tar.gz" | sha256sum -c - && tar -C "$w" -xzf "$w/old.tar.gz" || exit 2
old="$(find "$w" -name LYNX -type f -perm -u+x | head -n 1)"
save() { mkdir -p "$3"; for f in "$2"/*.lynx; do timeout 300 "$1" --convert190rm "$f" "$3/$(basename "$f")" > /dev/null 2>&1; grep -q '^result=OK' "$3/$(basename "$f").txt" || { echo "not saved: $f"; return 1; }; done; }
render() { for f in "$2"/*.lynx; do timeout 600 "$1" --render "$f" "$w/out.wav" 45 > /dev/null 2>&1; echo "$(basename "$f") $(md5sum < "$w/out.wav" | cut -c1-32)"; rm -f "$w/out.wav"; done; }
python3 "$py" make "$w" && save "$old" "$w/plain" "$w/plain-saved" && python3 "$py" automate "$w/plain-saved" "$w/auto" && save "$old" "$w/auto" "$w/old-saved" || exit 1
python3 "$py" shift "$w/old-saved" "$w/shifted"; save "$APP" "$w/old-saved" "$w/new-saved" || exit 1
mkdir -p "$OUT/projects"; cp "$w"/old-saved/*.lynx "$OUT/projects/"
render "$old" "$w/old-saved" > "$OUT/old.txt"; render "$old" "$w/old-saved" > "$OUT/old-again.txt"
render "$APP" "$w/old-saved" > "$OUT/new.txt"; render "$APP" "$w/shifted" > "$OUT/shifted.txt"
rc=0; all=$(wc -l < "$OUT/old.txt")
python3 "$py" same "$w/old-saved" "$w/new-saved" || rc=1
[[ "$(sort -u -k2,2 "$OUT/old.txt" | wc -l)" -gt $(( all * 3 / 4 )) ]] || { echo "the projects sound alike: the check says nothing"; rc=1; }
diff "$OUT/old.txt" "$OUT/old-again.txt" > /dev/null || { echo "0.1.35.1 differs from itself:"; diff "$OUT/old.txt" "$OUT/old-again.txt"; }
if diff "$OUT/old.txt" "$OUT/new.txt"; then echo "$all of $all projects sound the same as in 0.1.35.1"; else echo "NOT the same as in 0.1.35.1"; rc=1; fi
moved=$(diff "$OUT/new.txt" "$OUT/shifted.txt" | grep -c '^>'); echo "shifted by one: $moved of $all sound different"; [[ $moved -gt $(( all * 3 / 4 )) ]] || rc=1
exit $rc
