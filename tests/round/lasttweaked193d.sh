#!/usr/bin/env bash
# Round 193d (PR #549): "Automation for last tweaked parameter" and Tools > Last tweaked keep the control that was moved when
# channels, slots or mixer tracks around it are deleted, moved or undone. With BASE_APP: the same checks there, for the record.
set -uo pipefail
run() { timeout 900 "$1" --round190titest "$OUT/$2.txt" "$OUT/$2" > "$OUT/$2.log" 2>&1; local rc=$?; echo "== $2: exit $rc"; grep -E 'last tweaked|^round190ti=' "$OUT/$2.txt"; return $rc; }
[[ -z "${BASE_APP:-}" ]] || run "$BASE_APP" base || true
run "$APP" head
