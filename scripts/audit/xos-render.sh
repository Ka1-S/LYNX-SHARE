#!/usr/bin/env bash
# xos-render.sh (round 190wi, audit 0.1.35, protocol E.md §5 "determinism-xos"): the cross-OS render set of one machine.
# Renders, with the core tools only (no FL Studio, no app):
#   - every instrument engine `genrender --list` says is available without FL Studio, note script chordline, 3 s,
#     48 kHz / 512 (inst-<kind>.wav)
#   - the engine audit's synthetic projects (flpgen cases) through renderwav (flp-<case>.wav)
# and writes hashes.tsv (file, sha256, bytes) beside them. .github/workflows/determinism-xos.yml runs it on Linux, macOS
# and Windows and scripts/audit/audit-xos-compare.py compares the three sets.
#
#   xos-render.sh <bin folder> <out folder> [--exe .exe] [--selftest]
# --selftest: runs against stub tools in a temporary folder (checks the loop, names and the hash file)
set -euo pipefail
usage() { sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-0}"; }
[[ "${1:-}" == -h || "${1:-}" == --help ]] && usage 0
if [[ "${1:-}" == --selftest ]]; then
    t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
    mkdir -p "$t/bin"
    printf '#!/usr/bin/env bash\nif [[ "$1" == --list ]]; then printf "0\\tKick\\tavailable\\n7\\tPlugin\\tneeds FL Studio\\n12\\tSakura\\tavailable\\n"; exit 0; fi\nfor a; do last="$a"; done; printf "RIFFwav%%s" "$1" > "$last"\n' > "$t/bin/genrender"
    printf '#!/usr/bin/env bash\nif [[ "$1" == --list ]]; then printf "clicks\\npanlaw\\n"; exit 0; fi\nprintf flp > "$2"\n' > "$t/bin/flpgen"
    printf '#!/usr/bin/env bash\nprintf "RIFFrender" > "$2"\n' > "$t/bin/renderwav"
    chmod +x "$t/bin/"*
    "$0" "$t/bin" "$t/out" > "$t/log" 2>&1 || { cat "$t/log"; echo "selftest xos-render: FAIL (run)"; exit 1; }
    n=$(tail -n +2 "$t/out/hashes.tsv" | wc -l)
    if [[ "$n" == 4 ]] && grep -q '^inst-0.wav' "$t/out/hashes.tsv" && grep -q '^flp-panlaw.wav' "$t/out/hashes.tsv" && ! grep -q 'inst-7' "$t/out/hashes.tsv"; then
        echo "selftest xos-render: PASS (4 renders hashed, the FL-only engine skipped)"; exit 0
    fi
    cat "$t/out/hashes.tsv"; echo "selftest xos-render: FAIL"; exit 1
fi
[[ $# -ge 2 ]] || usage 2
bin=$1 out=$2 exe=""
shift 2
while [[ $# -gt 0 ]]; do case "$1" in --exe) exe=$2; shift 2 ;; *) usage 2 ;; esac; done
mkdir -p "$out"
fails=0
"$bin/genrender$exe" --list | tr -d '\r' > "$out/engines.tsv"
while IFS=$'\t' read -r kind name avail; do
    [[ "$avail" == available ]] || continue
    if ! "$bin/genrender$exe" "$kind" --notes builtin:chordline --seconds 3 --rate 48000 --block 512 "$out/inst-$kind.wav" > "$out/inst-$kind.log" 2>&1; then
        echo "genrender $kind ($name) failed"; fails=$((fails + 1))
    fi
done < "$out/engines.tsv"
for c in $("$bin/flpgen$exe" --list | tr -d '\r'); do
    if "$bin/flpgen$exe" "$c" "$out/flp-$c.flp" > "$out/flp-$c.log" 2>&1; then
        "$bin/renderwav$exe" "$out/flp-$c.flp" "$out/flp-$c.wav" >> "$out/flp-$c.log" 2>&1 || { echo "renderwav $c failed"; fails=$((fails + 1)); }
    else
        echo "flpgen $c failed"; fails=$((fails + 1))
    fi
done
sha() { if command -v sha256sum > /dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
printf 'file\tsha256\tbytes\n' > "$out/hashes.tsv"
for f in "$out"/*.wav; do
    [[ -f "$f" ]] || continue
    printf '%s\t%s\t%s\n' "$(basename "$f")" "$(sha "$f")" "$(wc -c < "$f" | tr -d ' ')" >> "$out/hashes.tsv"
done
echo "xos-render: $(($(wc -l < "$out/hashes.tsv") - 1)) renders, $fails failures -> $out/hashes.tsv"
exit 0
