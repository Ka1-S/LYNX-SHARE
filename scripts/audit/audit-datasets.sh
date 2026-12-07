#!/usr/bin/env bash
# audit-datasets.sh: prepares the labelled subsets of the 0.1.35 audit (protocol D §2 / §5, round 190wi).
#
#   audit-datasets.sh                       dry run: the plan (sets, items, sizes, licences, URLs) and the free-space check
#   audit-datasets.sh --fetch SET[,SET…]    fetch those sets (guarded); --fetch all = every automatic set
#   audit-datasets.sh --check-urls          probe every URL with a 1-byte range request (no download)
#   audit-datasets.sh --selftest            guard + plan + datasets.py's self-test (local fixtures, no network)
# options: --data DIR (default $AUDIT035_DATA or /mnt/e/lynx-work/audit035/data), --n N (items per set), --seconds S
#
# Sets: musdb18hq-test (stems), maestro-subset / egmd-subset / guitarset / slakh-baby (audio to MIDI), giantsteps-tempo,
# giantsteps-key, ebu-loudness (generated EBU 3341 / 3342 cases), vctk-demand (manual: DataShare refuses scripts).
# Each set folder gets LICENCE.txt, SOURCE.json, CHECKSUMS.sha256 and MANIFEST-<tool>.tsv for audit-smart.py.
# Big archives are read by HTTP range requests (only the excerpt's bytes are downloaded); BabySlakh streams 882 MB.
#
# Rules: the data stays outside the repository (owner decision 12-06: MUSDB18-HQ / MAESTRO internal evaluation only,
# nothing shipped or committed). Refuses to fetch when the data drive would have less than 60 GB free afterwards
# (COMMON §6: stop a wave below 60 GB free on E:). AUDIT_FREE_GB overrides the measured free space (self-test only).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
DATA="${AUDIT035_DATA:-/mnt/e/lynx-work/audit035/data}"
FETCH=""; N=""; SECONDS_ARG=""; CHECK=0; SELFTEST=0; MIN_FREE_GB=60

usage () { sed -n '2,19p' "$0" | sed 's/^# \{0,1\}//'; }
while [[ $# -gt 0 ]]; do
    case "$1" in
        --fetch) FETCH="$2"; shift 2 ;;
        --data) DATA="$2"; shift 2 ;;
        --n) N="$2"; shift 2 ;;
        --seconds) SECONDS_ARG="$2"; shift 2 ;;
        --check-urls) CHECK=1; shift ;;
        --selftest) SELFTEST=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done

# free GB on the drive that holds $DATA (its nearest existing parent)
free_gb () {
    if [[ -n "${AUDIT_FREE_GB:-}" ]]; then echo "$AUDIT_FREE_GB"; return; fi
    local d="$DATA"; while [[ ! -d "$d" ]]; do d="$(dirname "$d")"; done
    df -BG --output=avail "$d" | tail -1 | tr -dc '0-9'
}
# planned MB of a comma list of sets (datasets.py's estimates)
planned_mb () {
    python3 -I "$HERE/datasets.py" plan --sets "$1" --data "$DATA" | awk -F'\t' 'NR>2 && $3 ~ /^[0-9]+$/ {s+=$3} END {print s+0}'
}
# guard: 0 = allowed, 3 = refused (prints why)
guard () {
    local sets="$1" free need
    free=$(free_gb); need=$(( ($(planned_mb "$sets") + 1023) / 1024 ))
    if (( free - need < MIN_FREE_GB )); then
        echo "REFUSED: $free GB free on the data drive, the sets need ~$need GB and $MIN_FREE_GB GB must stay free" >&2
        return 3
    fi
    echo "guard: $free GB free, ~$need GB planned, $MIN_FREE_GB GB kept free: OK"
}

if (( SELFTEST )); then
    fails=0; checks=0
    ck () { checks=$((checks+1)); if eval "$1"; then :; else echo "  FAIL $2"; fails=$((fails+1)); fi; }
    out=$(AUDIT_FREE_GB=60 guard musdb18hq-test 2>&1); rc=$?
    ck "[[ $rc == 3 && \"\$out\" == *REFUSED* ]]" "guard refuses at 60 GB free with ~1 GB planned"
    out=$(AUDIT_FREE_GB=200 guard musdb18hq-test,ebu-loudness 2>&1); rc=$?
    ck "[[ $rc == 0 && \"\$out\" == *OK* ]]" "guard allows at 200 GB free"
    p=$(python3 -I "$HERE/datasets.py" plan --data "$DATA")
    ck "[[ \"\$p\" == *musdb18hq-test*CC\ BY* || \"\$p\" == *musdb18hq-test* ]] && [[ \"\$p\" == *'total'* ]]" "plan lists the sets and a total"
    python3 -I "$HERE/datasets.py" --selftest > /dev/null 2>&1; rc=$?
    ck "[[ $rc == 0 ]]" "datasets.py --selftest"
    echo "selftest audit-datasets: $([[ $fails == 0 ]] && echo PASS || echo FAIL) ($checks checks, $fails failures)"
    exit $(( fails > 0 ))
fi

if (( CHECK )); then
    python3 -I "$HERE/datasets.py" check-urls; exit $?
fi

if [[ -z "$FETCH" ]]; then
    echo "dry run (no download): add --fetch SET[,SET…] to fetch"
    python3 -I "$HERE/datasets.py" plan --data "$DATA"
    echo "free on the data drive: $(free_gb) GB (fetch refused below $MIN_FREE_GB GB after the fetch)"
    exit 0
fi

[[ "$FETCH" == all ]] && FETCH="musdb18hq-test,maestro-subset,egmd-subset,guitarset,slakh-baby,giantsteps-tempo,giantsteps-key,ebu-loudness"
case "$DATA" in "$HERE"/*|*/projetos/lynx*) echo "REFUSED: the data folder is inside a repository: $DATA" >&2; exit 2 ;; esac
guard "$FETCH" || exit 3
mkdir -p "$DATA"
IFS=',' read -r -a list <<< "$FETCH"
for s in "${list[@]}"; do
    [[ -x /mnt/e/lynx-work/coord-scripts/quietwait.sh ]] && /mnt/e/lynx-work/coord-scripts/quietwait.sh
    guard "$s" || exit 3
    args=(fetch "$s" --data "$DATA"); [[ -n "$N" ]] && args+=(--n "$N"); [[ -n "$SECONDS_ARG" ]] && args+=(--seconds "$SECONDS_ARG")
    nice -n 10 python3 -I "$HERE/datasets.py" "${args[@]}" || echo "fetch $s failed (rc $?)" >&2
done
