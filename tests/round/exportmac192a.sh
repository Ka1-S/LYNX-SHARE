#!/bin/bash
# Round 192a: exports stopped and LYNX closed during one, on a Mac, as a user does it: the rows of tests/round/exportfreeze192b.py with real mouse and keys
# (macdesk192a.py). exportmac192a.sh <LYNX.app> <folder for the results> <label> [rows] ; TIMES: how often each (2). exit 1: a row is not right
#   cancel            Cancel in an offline export, then a whole one      cancel-realtime   the same through the sound card (BlackHole 2ch)
#   save              Cmd+Q during an export, "Save"                     save-realtime     the same in real time
#   stuck-cancel      a plug-in that never comes back: Cancel, "Save a copy and quit", the next start offers the copy
#   stuck-quit        the same plug-in: Cmd+Q, "Discard": its windows, the Dock's sign that it is open and LYNX itself are gone within a second of the click, no half file
#   stuck-quit-again  ... and a second after the click LYNX is opened again, as by its icon
# Needs PY (a python with pyobjc-framework-Quartz) and DEMO (Demo.lynx). (bash 3.2: the Mac's own)
set -uo pipefail
app="$1/Contents/MacOS/LYNX"; mkdir -p "$2"; out="$(cd "$2" && pwd)"; label="$3"; rows="${4:-cancel cancel-realtime save save-realtime stuck-cancel stuck-quit}"
app="$(cd "$(dirname "$app")" && pwd)/LYNX"; repo="$(cd "$(dirname "$0")/../.." && pwd)"; bad=0; tried=0
plug="$out/plugins/Never Returns.clap"; mkdir -p "$plug/Contents/MacOS"
cc -bundle -O2 -arch arm64 -I"$repo/third_party/clap/include" "$repo/tests/round/stuckclap192b.c" -o "$plug/Contents/MacOS/Never Returns" || exit 2
cat > "$plug/Contents/Info.plist" <<'X'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Never Returns</string><key>CFBundleIdentifier</key><string>test.lynx.never-returns</string>
<key>CFBundleName</key><string>Never Returns</string><key>CFBundlePackageType</key><string>BNDL</string><key>CFBundleVersion</key><string>1</string></dict></plist>
X
codesign --force --sign - "$plug" || exit 2
# (a check that sees no window can't say anything: the list is tried on a LYNX of its own first)
LYNX_PROFILE_DIR="$out/seen" LYNX_OFFLINE=1 LYNX_NO_FL=1 "$app" > "$out/seen.log" 2>&1 & first=$!; seen=""
for k in $(seq 60); do sleep 1; seen="$(cd "$repo/tests/round" && "$PY" -c 'import macdesk192a as m; print([w["title"] for w in m.windows()])')"; case "$seen" in *"LYNX SHARE"*) break;; esac; done
kill -9 $first; wait $first 2>/dev/null; echo "windows seen: $seen"; case "$seen" in *"LYNX SHARE"*) ;; *) echo "the check does not see LYNX's windows: nothing is known"; exit 2;; esac
export LYNX_FILE_DIALOG=builtin LYNX_OFFLINE=1 LYNX_NO_FL=1 DISPLAY=mac
one() { # <name> <arguments>
  local name="$label-$1"; shift; mkdir -p "$out/$name"; cp "$DEMO" "$out/$name/song.lynx"; tried=$((tried + 1)); echo "== $name"
  "$PY" "$repo/tests/round/exportfreeze192b.py" "$repo" "$app" "$out/$name" "$name" --project "$out/$name/song.lynx" "$@" & local pid=$! k
  for k in $(seq 900); do kill -0 $pid 2>/dev/null || break; sleep 1; done
  if kill -0 $pid 2>/dev/null; then echo "$name: STOPPED after 15 min"; kill $pid; fi
  wait $pid || bad=$((bad + 1))
  local lynx; lynx="$(sed -n 's/ LYNX$//p' "$out/$name/pids" 2>/dev/null | tail -1)" # (a LYNX that stays would sit in front of the next row)
  if [ -n "$lynx" ] && [ "$(ps -o comm= -p "$lynx" 2>/dev/null)" = "$app" ]; then echo "$name: LYNX $lynx is still there, ended"; kill -9 "$lynx"; sleep 2; fi
}
for k in $(seq "${TIMES:-2}"); do for r in $rows; do
  case "$r" in
    cancel) one "$r-$k" --rounds 2 --every 2 --then cancel;;
    cancel-realtime) one "$r-$k" --rounds 1 --then cancel --realtime;;
    save) one "$r-$k" --rounds 1 --then close --save;;
    save-realtime) one "$r-$k" --rounds 1 --then close --save --realtime;;
    stuck-cancel) one "$r-$k" --rounds 1 --then stuck-cancel --turn "$k" --plugins "$out/plugins" --plugin Never;;
    stuck-quit|stuck-quit-again) one "$r-$k" --rounds 1 --then "$r" --plugins "$out/plugins" --plugin Never;;
  esac
done; done
echo "$label: $((tried - bad)) of $tried right"; [ $bad = 0 ]
