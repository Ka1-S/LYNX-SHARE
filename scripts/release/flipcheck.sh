#!/usr/bin/env bash
# RAM bit-flip guard (round 190yh: the rollups' flipcheck.sh, in the repository; this PC's faulty RAM flipped bits in
# checked-out files twice): every tracked file of the work tree hashed again and compared with the index. A file that
# differs without an edit is a flip; one under src/ may change the code. Run it before every commit of a rollup.
#   scripts/release/flipcheck.sh [work tree, default: this checkout]          exit 1 when a file differs
set -u
cd "${1:-$(dirname "$0")/../..}" || exit 2
t="$(mktemp -d)"; trap 'rm -rf -- "$t"' EXIT
git ls-files -s | awk '$1 != "160000" {print $2 "\t" substr($0, index($0, "\t") + 1)}' > "$t/idx"
cut -f2 "$t/idx" | git hash-object --stdin-paths > "$t/now"
paste "$t/idx" "$t/now" | awk -F'\t' '$1 != $3 {w = ($2 ~ /^src\//) ? "under src/: code may be affected" : "not under src/"; print "DIFFERS: " $2 " (" w ")"; n++} END {print "flipcheck: " NR " files, " n+0 " differ"; exit (n > 0)}'
