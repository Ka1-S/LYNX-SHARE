#!/usr/bin/env bash
# audit-flqueue.sh (round 190wl): the W1 FL render queue. Renders the .flp files of one or more lists with FL itself
# (scripts/flref-fl.sh: FL64 /R, one FL at a time) in batches, each batch holding the GUI lock then the FL lock (the
# order audit-flshots.sh / perf-vs-fl.sh use) for at most MAXHOLD_S seconds, after the quiet-lock wait and an owner
# idle gate (watch/useridle.ps1 ≥ 60 s). No input is injected; FL's audio settings are never touched; FL never records.
# Between batches the locks are released for PAUSE_S seconds so other rounds can take them.
#
#   audit-flqueue.sh <cache dir> <list.txt> [<list.txt> …]      (lists: one Linux .flp path per line)
#   audit-flqueue.sh --status <cache dir> <list.txt> …          how many renders exist / are missing
# env: MAXHOLD_S (1500), PAUSE_S (120), LOCKWAIT_S (3600 per attempt), ATTEMPTS (48), NIGHT_ONLY (0: any hour;
#      1: start a batch only between 00:00 and 07:59), FLREF_TIMEOUT (per project, flref-fl.sh: 300 here)
# log: <cache>/queue.log
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
FLREF="$HERE/../flref-fl.sh"
FL_ROOT="${FL_ROOT:-/mnt/c/Program Files/Image-Line/FL Studio 2026}"
PS=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe

wav_of () { # the flref-fl.sh cache rule (flplib.flref_wav_path)
    local flp="$1" cache="$2" rel group
    rel="${flp#"$FL_ROOT/Data/"}"
    group=$(dirname "$rel" | tr ' /' '_-')
    echo "$cache/fl/$group/$(basename "$flp" .flp).wav"
}

if [[ "${1:-}" == "--status" ]]; then
    shift; CACHE="$1"; shift
    have=0; miss=0
    for l in "$@"; do while IFS= read -r f; do [[ -z "$f" ]] && continue
        if [[ -s "$(wav_of "$f" "$CACHE")" ]]; then have=$((have+1)); else miss=$((miss+1)); fi; done < "$l"; done
    echo "rendered $have, missing $miss"; exit 0
fi
[[ $# -lt 2 ]] && { sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
CACHE="$1"; shift
mkdir -p "$CACHE/fl"
LOG="$CACHE/queue.log"
MAXHOLD="${MAXHOLD_S:-1500}"; PAUSE="${PAUSE_S:-120}"; LW="${LOCKWAIT_S:-3600}"; ATT="${ATTEMPTS:-48}"
export FLREF_TIMEOUT="${FLREF_TIMEOUT:-300}"
log () { echo "$(date '+%m-%d %T') $*" | tee -a "$LOG"; }

pending () { for l in "$@"; do while IFS= read -r f; do [[ -n "$f" && ! -s "$(wav_of "$f" "$CACHE")" ]] && echo "$f"; done < "$l"; done; }

for ((a = 1; a <= ATT; a++)); do
    todo="$CACHE/todo.$$"
    pending "$@" > "$todo"
    n=$(wc -l < "$todo")
    (( n == 0 )) && { log "queue done"; rm -f "$todo"; exit 0; }
    if [[ "${NIGHT_ONLY:-0}" == 1 ]]; then
        h=$(date +%H); h=$((10#$h))
        if (( h >= 8 )); then log "waiting for the night window ($n pending)"; timeout 1800 tail -f /dev/null; continue; fi
    fi
    /mnt/e/lynx-work/coord-scripts/quietwait.sh
    log "attempt $a: $n pending; waiting for the GUI lock, then the FL lock"
    (
        exec 8>~/.cache/lynx-wingui.lock; flock -w "$LW" 8 || { log "no GUI lock in $LW s"; exit 6; }
        exec 9>~/.cache/lynx-fl.lock; flock -w "$LW" 9 || { log "no FL lock in $LW s"; exit 6; }
        # a quiet window may have begun while this batch waited for the locks (190ww lane G, 11:26): skip the batch
        [[ -e ~/.cache/lynx-quiet.lock && "${LYNX_QUIET_OWNER:-0}" != 1 ]] && { log "quiet lock appeared during the lock wait: batch skipped"; exit 5; }
        idle=$("$PS" -NoProfile -ExecutionPolicy Bypass -File 'E:\lynx-work\watch\useridle.ps1' -Min 60 < /dev/null 2>/dev/null | tr -d '\r')
        [[ $? -ne 0 || -z "$idle" || "$idle" -lt 60 ]] && { log "owner active ($idle s idle): batch skipped"; exit 5; }
        log "locks held (holder $BASHPID); batch of up to $MAXHOLD s"
        start=$(date +%s); done_n=0
        while IFS= read -r f; do
            (( $(date +%s) - start > MAXHOLD )) && break
            one="$CACHE/one.$$"; echo "$f" > "$one"
            bash "$FLREF" "$one" "$CACHE" < /dev/null > /dev/null 2>&1
            rm -f "$one"; done_n=$((done_n + 1))
        done < "$todo"
        log "batch end: $done_n projects in $(( $(date +%s) - start )) s; locks released"
    )
    rc=$?
    rm -f "$todo"
    case $rc in
        0) timeout "$PAUSE" tail -f /dev/null ;;
        5) timeout 300 tail -f /dev/null ;;
        *) timeout 600 tail -f /dev/null ;;
    esac
done
log "gave up after $ATT attempts"; exit 3
