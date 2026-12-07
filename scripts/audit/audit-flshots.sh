#!/usr/bin/env bash
# audit-flshots.sh (round 190wi): the WSL side of audit-flshots.ps1 — takes the GUI lock, then the FL lock (the order
# perf-vs-fl.sh uses; watch/lockorder.sh flags the reverse), waits for a quiet-lock-free moment, and runs the
# PowerShell capture with -GuiLockPid = this holder's PID. Locks are released when the batch ends (≤ -MaxHoldS s).
#
#   audit-flshots.sh <list.tsv> <out folder> [round]      (Linux paths; converted with wslpath)
#   audit-flshots.sh --whatif <list.tsv> <out folder>     the plan only, no lock, nothing started
#   audit-flshots.sh --selftest                           the PowerShell self-test (own off-screen window only)
# env: SETTLE_S (12), MAXHOLD_S (1500), FL_EXE (Windows path of FL64.exe)
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
PS=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
PS1="$(wslpath -w "$HERE/audit-flshots.ps1")"
case "${1:-}" in
    -h|--help|"") sed -n '2,11p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    --selftest) "$PS" -NoProfile -ExecutionPolicy Bypass -File "$PS1" -SelfTest 2>&1 | tr -d '\r'; exit "${PIPESTATUS[0]}" ;;
    --whatif) "$PS" -NoProfile -ExecutionPolicy Bypass -File "$PS1" -List "$(wslpath -w "$2")" -OutDir "$(wslpath -w "$3")" -WhatIf 2>&1 | tr -d '\r'; exit 0 ;;
esac
LIST="$1"; OUT="$2"; ROUND="${3:-190wi}"
mkdir -p "$OUT"
[[ -x /mnt/e/lynx-work/coord-scripts/quietwait.sh ]] && /mnt/e/lynx-work/coord-scripts/quietwait.sh
(
    exec 8>~/.cache/lynx-wingui.lock; flock -w 3600 8 || { echo "no GUI lock in 1 h" >&2; exit 6; }
    exec 9>~/.cache/lynx-fl.lock; flock -w 3600 9 || { echo "no FL lock in 1 h" >&2; exit 6; }
    args=(-List "$(wslpath -w "$LIST")" -OutDir "$(wslpath -w "$OUT")" -GuiLockPid "$BASHPID" -Round "$ROUND"
          -SettleS "${SETTLE_S:-12}" -MaxHoldS "${MAXHOLD_S:-1500}")
    [[ -n "${FL_EXE:-}" ]] && args+=(-FlExe "$FL_EXE")
    "$PS" -NoProfile -ExecutionPolicy Bypass -File "$PS1" "${args[@]}" < /dev/null 2>&1 | tr -d '\r'
    exit "${PIPESTATUS[0]}"
)
