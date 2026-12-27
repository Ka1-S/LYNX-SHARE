#!/usr/bin/env bash
# Round 192f (#577, #579): proof that the video check sees a wrong rate. The same app and check, with an ffmpeg that writes
# every AAC sound at 48 kHz: exactly the line on the two rates has to be red, and it has to print 384000 and 48000 (OUT).
set -uo pipefail
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
real=$(command -v ffmpeg); mkdir -p "$OUT/bin"
cat > "$OUT/bin/ffmpeg" <<S
#!/usr/bin/env bash
a=(); for x in "\$@"; do a+=("\$x"); [[ \$x == aac ]] && a+=(-ar 48000); done
exec "$real" "\${a[@]}"
S
chmod +x "$OUT/bin/ffmpeg"
PATH="$OUT/bin:$PATH" LYNX_NEEDS_FFMPEG=1 timeout 900 "$APP" --round193cvtest "$OUT/red.txt" "$OUT/red" > "$OUT/red.log" 2>&1
tr -d '\r' < "$OUT/red.txt" | grep -E "^FAIL|^round193cv=|384"
[[ $(tr -d '\r' < "$OUT/red.txt" | grep -c "^FAIL") == 1 ]] && tr -d '\r' < "$OUT/red.txt" | grep -qE "^FAIL C the mix has 384 kHz, the video's sound 96 .*384000 and 48000 Hz"
