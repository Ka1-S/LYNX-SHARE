#!/usr/bin/env bash
# Round 192f: Korean, Japanese and Chinese on a Linux whose only font for them is Droid Sans Fallback (Ghostscript and
# ImageMagick bring it; it knows next to no Korean), and on one that has none at all: LYNX's own face does the rest, for its texts
# and for the names of files and tracks. The machine's other fonts are hidden from LYNX.
# Called by tools/ci-round-linux.sh (APP, OUT) and by scripts/selftest-ci.sh.
set -uo pipefail
work="$OUT/koreanfont"; mkdir -p "$work/none" "$work/cache"
droid=$(fc-list 2> /dev/null | grep -i "DroidSansFallback" | head -n 1 | cut -d: -f1)
if [ -z "$droid" ]; then # (the package beside, not installed: the other checks keep their fonts)
    (cd "$work" && apt-get download fonts-droid-fallback > apt.log 2>&1 && dpkg-deb -x fonts-droid-fallback_*.deb droid)
    droid=$(find "$work/droid/usr/share/fonts" -name "DroidSansFallback*.ttf" 2> /dev/null | head -n 1)
fi
[ -n "$droid" ] || { echo "koreanfont192f: skipped, because fonts-droid-fallback could not be fetched"; exit 77; }
rc=0
for fonts in droid none; do
    dir="$work/none"; [ "$fonts" = droid ] && dir="$(dirname "$droid")"
    printf '<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "fonts.dtd">\n<fontconfig><dir>%s</dir><cachedir>%s</cachedir></fontconfig>\n' "$dir" "$work/cache" > "$work/fonts.conf"
    r="$OUT/koreanfont-$fonts.txt"
    env FONTCONFIG_FILE="$work/fonts.conf" JUCE_FONT_PATH="$dir" "$APP" --round190zpatest "$r" "$OUT/koreanfont-$fonts" > "$work/$fonts.log" 2>&1 || rc=1
    echo "== fonts: $fonts"; grep -aE "CJK|asking|^FAIL|round190zpA=" "$r" || rc=1
done
echo "koreanfont192f: $([ $rc = 0 ] && echo OK || echo FAILED)"; exit $rc
