#!/usr/bin/env bash
# Round 193b2, issue #576: a real AppImage update, with the published AppImages of LYNX SHARE. This commit and the base commit
# are packaged as an AppImage whose name holds a version, with a menu entry that starts it, and are updated by a click on the
# bar's Update button. Green: the menu entry's file is the published AppImage (its signed SHA-256), executable, the one before
# lies beside it as ".old". The base leaves the menu entry on the old file (the red run). Pictures and logs in $OUT.
set -uo pipefail
root="$PWD"; work="$TMPDIR/ai"; mkdir -p "$work" "$OUT"
unset LYNX_OFFLINE; export LYNX_NO_FL=1 APPIMAGE_EXTRACT_AND_RUN=1
command -v zsyncmake > /dev/null && command -v desktop-file-validate > /dev/null || { sudo apt-get update -qq; sudo apt-get install -y -qq zsync desktop-file-utils file; } > "$OUT/zsync-install.log" 2>&1
failed=0
say() { echo "$*" | tee -a "$OUT/appimage.txt"; }
ok() { if [[ "$2" == 1 ]]; then say "ok   $1${3:+ ($3)}"; else say "FAIL $1${3:+ ($3)}"; [[ "$1" == base* ]] || failed=1; fi; }
sha() { sha256sum "$1" 2> /dev/null | cut -d' ' -f1; }
label="$(sed -n 's/^project(LYNX VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)-beta"
for who in head ${BASE_APP:+base}; do
    bin="$APP"; [[ $who == head ]] || bin="$BASE_APP"
    scripts/package-linux.sh "$bin" "$label" "$work/$who" > "$OUT/package-$who.log" 2>&1 || { tail -n 20 "$OUT/package-$who.log"; exit 1; }
done
# the releases as GitHub lists them, served here (the runners share GitHub's anonymous request limit)
for i in 1 2 3 4 5 6; do curl -fsSL "https://api.github.com/repos/Ka1-S/LYNX-SHARE/releases?per_page=8" -o "$work/releases.json" && break; sleep 60; done
[[ -s "$work/releases.json" ]] || { say "FAIL GitHub gave no list of releases"; exit 1; }
sums() { curl -fsSL --retry 5 "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v$1/SHA256SUMS.txt" | awk -v f="LYNX-$1-x86_64.AppImage" '{ sub(/^\*/, "", $2) } $2 == f { print $1 }'; }
newest=0.1.35.1-beta; before=0.1.35-beta
newSum="$(sums $newest)"; beforeSum="$(sums $before)"
say "signed SHA-256: $newest $newSum, $before $beforeSum"
[[ ${#newSum} == 64 && ${#beforeSum} == 64 ]] || { say "FAIL no signed sums"; exit 1; }
# only these two, so the check stays the same when a newer version is out; and a list whose AppImage is another file
python3 -I - "$work" "$newest" "$before" << 'PY'
import json, sys
work, newest, before = sys.argv[1:]
all_ = [r for r in json.load(open(work + '/releases.json', encoding='utf8')) if r['tag_name'] in ('v' + newest, 'v' + before)]
json.dump(all_, open(work + '/two.json', 'w'))
for r in all_:
    for a in r['assets']:
        if a['name'] == 'LYNX-' + newest + '-x86_64.AppImage':
            a['browser_download_url'] = 'http://127.0.0.1:8193/changed.AppImage'
json.dump(all_, open(work + '/changed.json', 'w'))
PY
head -c 59771384 /dev/zero > "$work/changed.AppImage"
( cd "$work" && exec python3 -m http.server 8193 --bind 127.0.0.1 ) > "$OUT/http.log" 2>&1 & server=$!
sleep 1

# <name> <who> <file name> <version it takes itself for>: a folder with the AppImage and a menu entry, a profile of its own
setup() {
    home="$work/$1"; dir="$home/Applications"; app="$dir/$3"; profile="$home/profile"
    mkdir -p "$dir" "$profile/LYNX" "$profile/Downloads" "$home/menu"
    install -m 755 "$work/$2/LYNX-$label-x86_64.AppImage" "$app"
    date > "$profile/LYNX/setup-done.txt"
    printf '[Desktop Entry]\nType=Application\nName=LYNX SHARE\nExec=%s %%F\n' "$app" > "$home/menu/lynx.desktop"
    oldSum="$(sha "$app")"; version="$4"; log="$profile/Temp/LYNX-update/update.log"
}
entry() { sed -n 's/^Exec=\(.*\) %F$/\1/p' "$home/menu/lynx.desktop"; }
# starts what the menu entry names; extra variables as arguments
start() { env LYNX_PROFILE_DIR="$profile" ${version:+LYNX_UPDATE_VERSION="$version"} "$@" "$(entry)" >> "$OUT/$name-app.log" 2>&1 & pid=$!; }
stop() {
    # the AppImage's own process and what it started, by this start's process group only
    local kids; kids="$(pgrep -P "$pid")"
    kill $kids "$pid" 2> /dev/null; for i in {1..20}; do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done
    kill -9 $kids "$pid" 2> /dev/null; wait "$pid" 2> /dev/null; sleep 1
}
shot() { import -window root "$OUT/$name-$1.png"; }
# the update bar's red stripe on the window's left edge, 3 px wide and as high as the bar: prints the Update button's place
button() {
    import -window root "$work/look.ppm"
    python3 -I - "$work/look.ppm" << 'PY'
import sys
d = open(sys.argv[1], 'rb').read()
parts, i = [], 0
while len(parts) < 4:
    j = i
    while d[j:j+1].isspace(): j += 1
    k = j
    while not d[k:k+1].isspace(): k += 1
    parts.append(d[j:k]); i = k
i += 1
w, h, deep = int(parts[1]), int(parts[2]), 2 if int(parts[3]) > 255 else 1
def px(x, y):
    o = i + (y * w + x) * 3 * deep
    return d[o], d[o + deep], d[o + 2 * deep]
def red(p): return p[0] > 170 and p[1] < 110 and p[2] < 120 and p[0] - p[1] > 90
for x in range(0, w // 2):
    run = 0
    for y in range(0, h // 2):
        if red(px(x, y)) and red(px(x + 2, y)) and not red(px(x + 5, y)):
            run += 1
        else:
            if 24 <= run <= 48:
                mid = y - run // 2
                # the bar's button: the last wide stretch that is no plain bar colour, left of the cross
                right = x
                for step in range(w - 1, x, -1):
                    if px(step, y - 2) == px(x + 200, y - 2):
                        right = step
                        break
                print(right - 75, mid)
                sys.exit(0)
            run = 0
sys.exit(1)
PY
}
clickUpdate() {
    local at=""
    for i in {1..60}; do at="$(button)" && break; at=""; sleep 1.5; done
    [[ -n "$at" ]] || { shot no-bar; return 1; }
    shot offered
    xdotool mousemove $at; sleep 0.5; xdotool click 1
}
waitLog() { for i in $(seq 1 "$2"); do grep -qE "$1" "$log" 2> /dev/null && return 0; sleep 1; done; return 1; }
files() { ( cd "$dir" && stat -c '%A %s %n' * ) | tr '\n' ';'; }

update() { # A: <head|base>, forward, from a file named after 0.1.34
    name="$1-update"; setup "$name" "$1" "LYNX-0.1.34-beta-x86_64.AppImage" 0.1.34
    start LYNX_TEST_MODE=1 LYNX_UPDATE_URL=http://127.0.0.1:8193/two.json
    clickUpdate; ok "$1: the bar offers the update and Update is clicked" $(( $? == 0 ))
    waitLog "AppImage note:|failed" 300; sleep 3; shot ready; stop
    sed "s/^/     /" "$log" | tail -n 12
    say "     $1's folder: $(files)"
    ok "$1: the menu entry's file is the published $newest, checked against its signed sum" $([[ "$(sha "$(entry)")" == "$newSum" ]] && echo 1 || echo 0)
    ok "$1: it is executable" $([[ -x "$(entry)" ]] && echo 1 || echo 0)
    ok "$1: the one before is kept as .old, unchanged" $([[ "$(sha "$(entry).old")" == "$oldSum" ]] && echo 1 || echo 0)
    ok "$1: no second AppImage beside it" $([[ "$(ls "$dir" | grep -vc '\.old$')" == 1 ]] && echo 1 || echo 0) "$(ls "$dir" | tr '\n' ' ')"
    # the menu entry again, as the user does the next day: what runs, and is the update offered once more?
    version=""; [[ "$1" == base ]] && version=0.1.34 # (what it takes itself for: the old file is still the old version)
    start LYNX_TEST_MODE=1 LYNX_UPDATE_URL=http://127.0.0.1:8193/two.json
    sleep 25; shot next-start; stop
    ok "$1: the next start from the menu says it was updated, no update is offered" $(tail -n 4 "$log" | grep -q "after start: AppImage updated to" && [[ -z "$version" ]] && echo 1 || echo 0) "$(tail -n 1 "$log" | cut -c1-160)"
}
: > "$OUT/appimage.txt"
update head
[[ -z "${BASE_APP:-}" ]] || update base

# going back: the same swap the other way
name=back; setup back head "LYNX-$newest-x86_64.AppImage" 0.1.35.1
start LYNX_TEST_MODE=1 LYNX_UPDATE_URL=http://127.0.0.1:8193/two.json LYNX_UPDATE_GO_BACK=1
waitLog "AppImage note:|failed" 300; sleep 3; shot ready; stop
ok "going back: the menu entry's file is the published $before" $([[ "$(sha "$(entry)")" == "$beforeSum" && -x "$(entry)" ]] && echo 1 || echo 0) "$(files)"

# an AppImage that is not the signed one: nothing changes
name=changed; setup changed head "LYNX SHARE.AppImage" 0.1.34
start LYNX_TEST_MODE=1 LYNX_UPDATE_URL=http://127.0.0.1:8193/changed.json
clickUpdate; sleep 25; shot refused; stop
tail -n 4 "$log" | sed "s/^/     /"
ok "a changed AppImage is refused, the old one stays and nothing is left beside it" $([[ "$(sha "$app")" == "$oldSum" && "$(ls "$dir" | wc -l)" == 1 ]] && echo 1 || echo 0) "$(files)"

# a folder LYNX SHARE can't write to: Downloads, and the bar says so
name=readonly; setup readonly head "LYNX-0.1.34-beta-x86_64.AppImage" 0.1.34
chmod 555 "$dir"
start LYNX_TEST_MODE=1 LYNX_UPDATE_URL=http://127.0.0.1:8193/two.json
clickUpdate; waitLog "AppImage note:|failed" 300; sleep 3; shot ready; stop
chmod 755 "$dir"
ok "a read-only folder: the old one is untouched, the new one is in Downloads" $([[ "$(sha "$app")" == "$oldSum" && "$(ls "$dir" | wc -l)" == 1 && "$(sha "$profile/Downloads/LYNX-$newest-x86_64.AppImage")" == "$newSum" ]] && echo 1 || echo 0) "$(ls "$profile/Downloads" | tr '\n' ' ')"

# the start after an update 0.1.35.1 made: the new file beside the old one, the menu entry on the old one
name=repair; setup repair head "LYNX-0.1.34-beta-x86_64.AppImage" ""
printf 'not the new one\n' >> "$app"; oldSum="$(sha "$app")"
fresh="$dir/LYNX-$label-x86_64.AppImage"; install -m 755 "$work/head/LYNX-$label-x86_64.AppImage" "$fresh"; freshSum="$(sha "$fresh")"
printf 'version=%s\nfrom=0.1.34-beta\nrollback=0\nold=%s\n' "$label" "$app" > "$profile/LYNX/appimage-update.txt"
printf 'Exec=%s %%F\n' "$fresh" > "$home/menu/lynx.desktop" # ("Restart now" starts the new file)
start LYNX_TEST_MODE=1; sleep 25; shot first-start; stop
tail -n 4 "$log" | sed "s/^/     /"
ok "after an update made by 0.1.35.1 the new one takes the old one's place at its first start" \
    $([[ "$(sha "$app")" == "$freshSum" && -x "$app" && "$(sha "$app.old")" == "$oldSum" && ! -e "$fresh" ]] && echo 1 || echo 0) "$(files)"

# appimageupdatetool, as a user who has it runs it: no test mode, the real list and the real zsync file
name=tool; setup tool head "LYNX-0.1.34-beta-x86_64.AppImage" 0.1.34
mkdir -p "$work/bin"
if curl -fsSL --retry 5 -o "$work/aut.AppImage" "https://github.com/AppImageCommunity/AppImageUpdate/releases/download/continuous/appimageupdatetool-x86_64.AppImage"; then
    install -m 755 "$work/aut.AppImage" "$work/bin/appimageupdatetool"
    ( unset LYNX_TEST_MODE; export LYNX_PROFILE_DIR="$profile" LYNX_UPDATE_VERSION=0.1.34 PATH="$work/bin:$PATH"; exec "$(entry)" ) > "$OUT/tool-app.log" 2>&1 & pid=$!
    for i in {1..60}; do button > /dev/null && break; sleep 1.5; done; sleep 12; shot start-page; xdotool key Escape; sleep 1 # (the start page)
    clickUpdate; waitLog "AppImage note:|failed" 400; sleep 3; shot ready; stop
    tail -n 12 "$log" | cut -c1-400 | sed "s/^/     /"
    ok "appimageupdatetool ran" $(grep -q "running .*appimageupdatetool" "$log" && echo 1 || echo 0)
    ok "appimageupdatetool: the menu entry's file is the published one, the one before is .old" \
        $([[ "$(sha "$app")" == "$newSum" && "$(sha "$app.old")" == "$oldSum" && "$(ls "$dir" | wc -l)" == 2 ]] && echo 1 || echo 0) "$(files)"
else
    say "SKIP appimageupdatetool could not be downloaded"
fi
kill "$server" 2> /dev/null
for f in "$work"/*/profile/Temp/LYNX-update/update.log; do cp "$f" "$OUT/log-$(basename "$(dirname "$(dirname "$(dirname "$(dirname "$f")")")")").txt"; done
exit $failed
