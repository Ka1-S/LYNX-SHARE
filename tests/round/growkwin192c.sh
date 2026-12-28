#!/usr/bin/env bash
# round 192c: an instrument's window closed and opened again under KWin: this build against the published 0.1.35.1, with the same steps, idle and with every core
# busy. Each opening is a title bar lower in 0.1.35.1 (JUCE fix 730, round 193b, repairs it). Red when a window goes somewhere here and never did in 0.1.35.1,
# or when an opening of the plain rows is at another place than its counterpart there. env EDGE_OPENS (6), BUSY (3 rounds), WM (kwin; openbox: growopenbox192c.sh)
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; rc=0; export EDGE_OPENS="${EDGE_OPENS:-6}"
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q python3-pil openbox xdotool imagemagick dbus-x11 kwin-x11 breeze > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
rel=LYNX-0.1.35.1-beta-linux-x86_64; mkdir -p "$TMPDIR/rel"
curl -fsSL -o "$TMPDIR/rel.tar.gz" "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/$rel.tar.gz" || exit 2
echo "715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0  $TMPDIR/rel.tar.gz" | sha256sum -c > /dev/null || { echo "another 0.1.35.1 than the published one"; exit 2; }
tar -xzf "$TMPDIR/rel.tar.gz" -C "$TMPDIR/rel"; old="$TMPDIR/rel/$rel/LYNX"; [[ -x "$old" ]] || { echo "no LYNX in the published archive"; exit 2; }
under() { # <name> <program> <busy cores>
    local n=$((140 + RANDOM % 800)) x wm busy=()
    export DISPLAY=":$n"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; mkdir -p "$TMPDIR/run$n"; chmod 700 "$TMPDIR/run$n"
    if [[ "${WM:-kwin}" == openbox ]]; then export RESIZE_BIT=1; openbox > "$OUT/$1-wm.txt" 2>&1 & wm=$!; else
    XDG_RUNTIME_DIR="$TMPDIR/run$n" LIBGL_ALWAYS_SOFTWARE=1 dbus-run-session -- kwin_x11 > "$OUT/$1-kwin.txt" 2>&1 & wm=$!; fi; sleep 8
    for ((i = 0; i < $3; ++i)); do (while :; do :; done) & busy+=($!); done
    echo "== $1"; timeout 1200 python3 "$here/grow192c.py" "$2" "$OUT/$1" 4 > "$OUT/$1.txt" 2>&1; echo "exit $?"
    grep "^opened\|^drawn [0-9]\|started again\|edge:\|^FAIL\|^KNOWN" "$OUT/$1.txt"
    kill "${busy[@]}" "$wm" "$x" 2> /dev/null; wait 2> /dev/null
    [[ "$(grep -c '^move:' "$OUT/$1.txt")" == "$((2 * EDGE_OPENS))" ]] || { echo "FAIL $1 did not get to its end"; rc=1; }
}
under now "$APP" 0; under old "$old" 0
for k in $(seq "${BUSY:-3}"); do under "now-busy$k" "$APP" "$(($(nproc) * 2))"; under "old-busy$k" "$old" "$(($(nproc) * 2))"; done
echo "=== the plain openings (place only: 0.1.35.1 loses the drawn size)"
for w in now old; do grep "^opened again" "$OUT/$w.txt" | sed 's/.* at //' | tr '\n' ';' | tee "$OUT/$w-places.txt"; echo " $w"; done
cmp -s "$OUT/now-places.txt" "$OUT/old-places.txt" || { echo "FAIL the plain openings are at other places than in 0.1.35.1"; rc=1; }
for part in "" -busy; do
    echo "=== at the edges${part:+, every core busy}: how often"
    for w in now old; do cat $(ls "$OUT/$w"$part*.txt | grep "/$w$part[0-9]*\.txt$") | grep "^move:" | sort | uniq -c | tee "$OUT/$w$part-moves.txt" | sed "s/^/   $w /"; done
    while read -r _ what; do grep -qF "$what" "$OUT/old$part-moves.txt" || { echo "FAIL here and not in 0.1.35.1: ${what#move: }"; rc=1; }; done < "$OUT/now$part-moves.txt"
done
exit $rc
