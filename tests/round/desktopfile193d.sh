#!/usr/bin/env bash
# Round 193d: the applications-menu entry LYNX writes for its AppImage (src/platform/FileTypes.cpp) has Unix line ends, like the
# desktop files of other programs, and is written once: LYNX looks for its own TryExec line at each start, and with CR LF it never found it,
# so it wrote the file again and ran update-mime-database and update-desktop-database at every start.
# No real AppImage: $APPIMAGE and $APPDIR as its runtime sets them, a data folder of its own, stand-ins for the two tools.
set -uo pipefail
rc=0; bad() { echo "FAIL $*"; rc=1; }
one() { # <name> <app>
    local d="$OUT/$1" n f pid i; mkdir -p "$d/home" "$d/data/applications" "$d/bin" "$d/AppDir" "$d/a b"
    f="$d/data/applications/com.lynx_share.LYNX.desktop"; echo x > "$d/a b/LYNX ü.AppImage"
    printf '[Desktop Entry]\nType=Application\nName=LYNX SHARE\nExec=LYNX %%F\nIcon=lynx\nMimeType=application/x-lynx-project;\n' > "$d/AppDir/com.lynx_share.LYNX.desktop"
    printf '[Desktop Entry]\nType=Application\nName=LYNX SHARE\nExec="/gone/LYNX.AppImage" %%F\nTryExec=/gone/LYNX.AppImage\nX-LYNX-AppImage=true\n' > "$f" # (switched on once, for a file that has moved)
    for n in update-mime-database update-desktop-database; do printf '#!/bin/sh\necho "$0" >> "%s/calls"\n' "$d" > "$d/bin/$n"; chmod +x "$d/bin/$n"; done
    for n in 1 2; do
        : > "$d/calls"
        HOME="$d/home" XDG_DATA_HOME="$d/data" LYNX_PROFILE_DIR="$d/profile" LYNX_TEST_MODE=1 APPIMAGE="$d/a b/LYNX ü.AppImage" APPDIR="$d/AppDir" PATH="$d/bin:$PATH" \
            "$2" --demo > "$d/app$n.log" 2>&1 & pid=$!
        for i in $(seq 40); do sleep 1; [[ -s "$d/profile/LYNX/control/connection.json" ]] && break; done; sleep 3
        kill -0 "$pid" 2> /dev/null || bad "$1: LYNX is not running at start $n"
        kill "$pid" 2> /dev/null; for i in $(seq 20); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
        rm -f "$d/profile/LYNX/control/connection.json"; cp "$f" "$d/entry$n.desktop"
        echo "$1, start $n: $(tr -cd '\r' < "$f" | wc -c) carriage returns, $(wc -l < "$d/calls") calls of the two tools"
    done
    grep -aqF "TryExec=$d/a b/LYNX ü.AppImage" "$f" && grep -aqF "Exec=\"$d/a b/LYNX ü.AppImage\" %F" "$f" || bad "$1: the entry does not lead to this AppImage"
    [[ "$(tr -cd '\r' < "$f" | wc -c)" == 0 ]] || bad "$1: carriage returns in the entry"
    [[ "$(wc -l < "$d/calls")" == 0 ]] || bad "$1: written again at the second start"
    if command -v desktop-file-validate > /dev/null; then desktop-file-validate "$f" || bad "$1: desktop-file-validate"; fi
}
one head "$APP"; cat -A "$OUT/head/entry2.desktop"
if [[ -n "${BASE_APP:-}" ]]; then # red without the change
    was=$rc; rc=0; one base "$BASE_APP"; [[ $rc != 0 ]] && echo "the base is red, as it should be" && rc=$was || { rc=0; bad "the base passes too"; }
fi
[[ $rc == 0 ]] && echo "desktopfile193d: OK"; exit $rc
