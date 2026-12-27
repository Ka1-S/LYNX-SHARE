#!/usr/bin/env bash
# Round 192e: the disk is full (src/FullDisk192eCheck.inc): at Record, while recording, and when the project is saved, on a small ext4
# image of its own, with slow syncs for the saves (tests/slowdisk/slowdisk.c). Needs sudo for the mount (GitHub's machines have it).
# The base app (LYNX_CI_BASE: 0.1.35.1 with that file) shows the faults.
set -uo pipefail
bad=0
cc -shared -fPIC -O1 -o "$TMPDIR/slowdisk.so" "$(dirname "$0")/../slowdisk/slowdisk.c" -ldl || exit 2
for v in head base; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    image="$TMPDIR/full-$v.img"; disk="$TMPDIR/full-$v"
    truncate -s 48M "$image"; /usr/sbin/mkfs.ext4 -q -F -m 0 "$image"; mkdir -p "$disk"
    sudo -n mount -o loop "$image" "$disk" || { echo "FAIL no mount"; exit 2; }
    sudo -n chown "$(id -u):$(id -g)" "$disk"
    LYNX_PROFILE_DIR="$TMPDIR/p-full-$v" LYNX_SLOWSYNC_MS=0 LD_PRELOAD="$TMPDIR/slowdisk.so" \
        timeout 1500 "$app" --fulldisk192etest "$OUT/full-$v.txt" "$disk/lynx" "$OUT/full-$v" > "$OUT/full-$v.log" 2>&1
    echo "== $v"; cut -c1-330 "$OUT/full-$v.txt" || tail -5 "$OUT/full-$v.log"
    [[ $v == base ]] || grep -q '^result=OK' "$OUT/full-$v.txt" || bad=1
    # ordinary takes of five seconds; takes that end on the full disk: every format, looped, two inputs; these opened again by a new process
    # with a new profile
    for part in plain takes reopen; do
        kept="$OUT/takes-$v"; [[ $part == plain ]] && kept="$OUT/plain-$v"
        LYNX_PROFILE_DIR="$TMPDIR/p-$part-$v" timeout 900 "$app" --fulldisk192etest "$OUT/$part-$v.txt" "$disk/$part-takes" "$kept" $part > "$OUT/$part-$v.log" 2>&1
        echo "== $v, $part"; cut -c1-330 "$OUT/$part-$v.txt" || tail -5 "$OUT/$part-$v.log"
        [[ $v == base ]] || grep -q '^result=OK' "$OUT/$part-$v.txt" || bad=1
        [[ $part != plain ]] || find "$disk/plain-takes" -delete # (the disk is small)
    done
    python3 -c 'import soundfile' 2> /dev/null || pip3 install -q --break-system-packages soundfile numpy
    echo "== $v, other readers"; python3 "$(dirname "$0")/takewav192e.py" "$OUT/takes-$v" | tee "$OUT/readers-$v.txt"
    [[ ${PIPESTATUS[0]} == 0 || $v == base ]] || bad=1
    if [[ $v == base ]]; then # the old code's takes, opened by the new one: nothing is written to them
        prints() { find "$disk/takes-takes" "$OUT/takes-base" -name '*.wav' -printf '%T@ %s %p\n' -exec sha256sum {} \; | sort; }
        prints > "$TMPDIR/before.txt"
        LYNX_PROFILE_DIR="$TMPDIR/p-old" timeout 900 "$APP" --fulldisk192etest "$OUT/old-head.txt" "$disk/old" "$OUT/takes-base" old > "$OUT/old-head.log" 2>&1
        echo "== the old code's takes in the head"; cut -c1-330 "$OUT/old-head.txt" || tail -5 "$OUT/old-head.log"
        grep -q '^result=OK' "$OUT/old-head.txt" || bad=1
        prints > "$TMPDIR/after.txt"
        if [[ -s "$TMPDIR/before.txt" ]] && cmp "$TMPDIR/before.txt" "$TMPDIR/after.txt"; then echo "ok   $(grep -c '^[0-9.]* [0-9]* /' "$TMPDIR/before.txt") old files: same bytes, same times"; else echo "FAIL an old file was changed"; bad=1; fi
    fi
    sudo -n umount "$disk"
done
if [[ -n "${BASE_APP:-}" ]]; then # an ordinary take: the same file, byte for byte
    n=0
    for f in "$OUT"/plain-base/*.wav; do
        if cmp "$f" "$OUT/plain-head/${f##*/}"; then echo "ok   ordinary take, ${f##*/}: the same $(stat -c %s "$f") bytes from the old and the new code"; n=$((n + 1)); else bad=1; fi
    done
    [[ $n == 7 ]] || { echo "FAIL $n of 7 ordinary takes the same"; bad=1; }
fi
exit $bad
