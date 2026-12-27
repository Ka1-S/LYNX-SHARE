#!/usr/bin/env bash
# A release goes first (rule of 26 December 2026; the account runs 40 jobs at once, 5 of them on Macs): waits while a run of a
# tag or of audit-ci/** (not audit-ci/updater-*: tests of the updater, no release) has a job that is queued for a machine. Called by ci-round-linux.sh and ci-round-build.sh before they push;
# call it yourself before `git push` or `gh workflow run`. Exit 1 after LYNX_CI_RELEASE_WAIT minutes (180).
set -uo pipefail
repo="${LYNX_CI_REPO:-Ka1-S/LYNX-SHARE}"; end=$((SECONDS + ${LYNX_CI_RELEASE_WAIT:-180} * 60)); told=""
waiting() { # prints the queued release jobs; fails when GitHub gives no answer
    local status id runs
    for status in queued in_progress waiting pending; do
        runs="$(gh api "repos/$repo/actions/runs?status=$status&per_page=100" --jq '.workflow_runs[] | select(.head_branch // "" | test("^(v[0-9]|audit-ci/)")) | select(.head_branch | startswith("audit-ci/updater-") | not) | .id')" || return 1
        for id in $runs; do
            gh api "repos/$repo/actions/runs/$id/jobs?per_page=100" --jq '.jobs[] | select(.status == "queued") | .name' || return 1
        done
    done
}
while :; do
    if jobs="$(waiting)"; then
        [[ -n "$jobs" ]] || exit 0
        [[ -n "$told" ]] || { echo "waiting for the release, queued: $(tr '\n' ';' <<< "$jobs")" >&2; told=1; }
    fi
    if ((SECONDS > end)); then echo "ci-wait-release: a release job is still queued (or GitHub does not answer)" >&2; exit 1; fi
    sleep 60
done
