#!/usr/bin/env bash
# Round 193d (PR #549): "Automation for last tweaked parameter" and Tools > Last tweaked keep the control that was moved when
# channels, slots or mixer tracks around it are deleted, moved or undone. With BASE_APP: the same checks there, for the record.
set -uo pipefail
run() { timeout 900 "$1" --round190titest "$OUT/$2.txt" "$OUT/$2" > "$OUT/$2.log" 2>&1; local rc=$?; echo "== $2: exit $rc"; grep -E 'last tweaked|^round190ti=' "$OUT/$2.txt"; return $rc; }
[[ -z "${BASE_APP:-}" ]] || run "$BASE_APP" base || true
rc=0
run "$APP" head || rc=1
# the plugin window's own item (--flctlshot's checks) and the pictures of its menu
timeout 900 "$APP" --flctlshot "$OUT/flctl" > "$OUT/flctl.log" 2>&1; echo "== flctlshot: exit $?"
for want in last_tweaked_greyed=OK last_tweaked_offered=OK; do
    grep -rqsF --include='flctl*' "$want" "$OUT" && echo "ok   $want" || { echo "FAIL $want"; rc=1; }
done
exit $rc
