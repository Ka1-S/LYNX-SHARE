#!/usr/bin/env bash
# Build the current work tree for Windows on GitHub Actions and put the result in OUT (default build-win).
# Run it from the root of a checkout. The build covers committed work, changes to tracked files and new files under
# the source folders; nothing else in the tree is sent. Exits with the run's result.
# LYNX_CI_SELFTEST=1 also runs the Windows self-test on the build; LYNX_CI_CHECK=<name> runs --<name>test after it (see below).
# The pushed tree is public: don't use this for anything that must stay private.
set -euo pipefail
repo="${LYNX_CI_REPO:-Ka1-S/LYNX-SHARE}"
out="${OUT:-build-win}"
limit="${LYNX_CI_LIMIT:-10}"
workflow="${LYNX_CI_WORKFLOW:-$(dirname "$(readlink -f "$0")")/../.github/workflows/round-build.yml}"
branch="ci/$(basename "$PWD")-$$"

# round 190xq: a .cpp in CMakeLists.txt but not in scripts/build-windows-zig.sh only fails the link, 20 minutes in
if [[ -f scripts/check-zig-sources.py ]] && ! python3 scripts/check-zig-sources.py; then
    echo "round build: not pushed (fix the source list first)" >&2
    exit 1
fi

# the tree to build, made with a private index so the work tree and its staging stay as they are
index="$(mktemp)"
trap 'rm -f "$index"' EXIT
cp "$(git rev-parse --git-path index)" "$index"
export GIT_INDEX_FILE="$index"
git add -u
for dir in src tests resources scripts tools third_party cmake; do
    [[ -d "$dir" ]] && git add "$dir"
done
if ! git cat-file -e "HEAD:.github/workflows/round-build.yml" 2>/dev/null; then
    blob="$(git hash-object -w "$workflow")"
    git update-index --add --cacheinfo "100644,$blob,.github/workflows/round-build.yml"
fi
tree="$(git write-tree)"
unset GIT_INDEX_FILE
# LYNX_CI_RELEASE_OPT=1: the release's code generation (real -O3 + ThinLTO, round 190kz) instead of the fast default
msg="Round build of $(git rev-parse --short HEAD)"
[[ "${LYNX_CI_RELEASE_OPT:-0}" == 1 ]] && msg="$msg [release-opt]"
# Round 190xq (NOTES-SWEEP B46: this script never asked for it, so rounds' Windows self-tests were silently skipped):
# LYNX_CI_SELFTEST=1 adds "[selftest]": round-build.yml then runs release.yml's Windows self-test on the build (no
# LYNX_TEST_MODE, a fresh profile, ~10 runner-minutes) and the run, so this script's exit code, fails when it fails.
# LYNX_CI_CHECK=<name> (implies the self-test) also runs `--<name>test` alone after it, e.g. LYNX_CI_CHECK=stab190xd.
# The report (selftest.txt, focused.txt) is downloaded into $out/selftest-report/.
selftest=""
if [[ -n "${LYNX_CI_CHECK:-}" ]]; then
    [[ "$LYNX_CI_CHECK" =~ ^[A-Za-z0-9_]+$ ]] || { echo "round build: LYNX_CI_CHECK must be a check name ([A-Za-z0-9_])" >&2; exit 2; }
    selftest=1; msg="$msg [selftest] [check:$LYNX_CI_CHECK]"
elif [[ "${LYNX_CI_SELFTEST:-0}" == 1 ]]; then
    selftest=1; msg="$msg [selftest]"
fi
# Round 196t: LYNX_CI_CORETESTS=1 adds "[coretests]": the build also makes lynx_tests.exe and round-build.yml runs the core
# suite on windows-latest (scripts/run-tests.sh, four at a time); its log is downloaded into $out/coretests-windows/.
[[ "${LYNX_CI_CORETESTS:-0}" == 1 ]] && msg="$msg [coretests]"
sha="$(git commit-tree "$tree" -p HEAD -m "$msg")"

# LYNX_CI_FORBIDDEN (optional, set on the machine): a text that must never leave it. Never put its value in this file.
if [[ -n "${LYNX_CI_FORBIDDEN:-}" ]] && git grep -qIi -e "$LYNX_CI_FORBIDDEN" "$sha" --; then
    echo "round build: the tree holds a forbidden string, not pushing" >&2
    exit 4
fi

running_builds() {
    gh run list -R "$repo" --limit 60 --json status,workflowName \
        -q '[.[] | select(.workflowName == "Round build" and .status != "completed")] | length'
}
# leave room for the project's own CI
until [[ "$(running_builds 2>/dev/null || echo "$limit")" -lt "$limit" ]]; do sleep 60; done

trap 'rm -f "$index"; git push -q origin --delete "$branch" 2>/dev/null || true' EXIT
"$(dirname "$(readlink -f "$0")")/ci-wait-release.sh" || exit 7
# large or busy pushes can time out (HTTP 408): retry, and say so plainly if it never goes through
pushed=""
for attempt in 1 2 3 4 5; do
    if git -c http.postBuffer=524288000 push -q origin "$sha:refs/heads/$branch" 2>"$index.err"; then pushed=1; break; fi
    tail -2 "$index.err" >&2
    sleep $((attempt * 30))
done
rm -f "$index.err"
[[ -n "$pushed" ]] || { echo "round build: push failed, NOTHING WAS BUILT, $out is unchanged" >&2; exit 5; }

run=""
for _ in $(seq 60); do
    run="$(gh run list -R "$repo" --branch "$branch" --limit 5 --json databaseId,workflowName \
             -q '[.[] | select(.workflowName == "Round build")][0].databaseId // empty' 2>/dev/null || true)"
    [[ -n "$run" ]] && break
    sleep 5
done
[[ -n "$run" ]] || { echo "round build: no run started for $branch" >&2; exit 3; }
echo "https://github.com/$repo/actions/runs/$run"

# (one request a look: all rounds share GitHub's 5000 an hour; no answer means look again, not red)
until state="$(gh api "repos/$repo/actions/runs/$run" --jq '"\(.status) \(.conclusion)"' 2>/dev/null || true)"; [[ "$state" == completed* ]]; do sleep "${LYNX_CI_POLL:-120}"; done
conclusion="${state#completed }"
if [[ -n "$selftest" ]]; then
    mkdir -p "$out/selftest-report"
    if gh run download "$run" -R "$repo" -n selftest-report -D "$out/selftest-report" 2>/dev/null; then
        echo "self-test: $(grep -m1 '^result=' "$out/selftest-report/selftest.txt" 2>/dev/null || echo 'no result line') ($out/selftest-report)"
        grep -E '=(FAIL|ERROR)|^result=' "$out/selftest-report/selftest.txt" 2>/dev/null | grep -v '^result=OK' | tail -20 >&2 || true
    else
        echo "self-test: no report (the build or the self-test job did not run)" >&2
    fi
fi
if [[ "${LYNX_CI_CORETESTS:-0}" == 1 ]]; then
    mkdir -p "$out/coretests-windows"
    gh run download "$run" -R "$repo" -n coretests-windows -D "$out/coretests-windows" 2>/dev/null \
        && echo "core tests (Windows): $(tail -n 1 "$out/coretests-windows/suite.txt" 2>/dev/null) ($out/coretests-windows)" \
        || echo "core tests (Windows): no log (the build or the job did not run)" >&2
fi
if [[ "$conclusion" != success ]]; then
    gh run view "$run" -R "$repo" --log-failed 2>/dev/null | grep -E 'error:|Error |FAILED|fatal' | tail -40 >&2 || true
    echo "round build: $conclusion" >&2
    exit 1
fi
mkdir -p "$out"
gh run download "$run" -R "$repo" -n build-win -D "$out.dl$$"
for f in "$out.dl$$"/*; do mv -f "$f" "$out/"; done
rmdir "$out.dl$$"
ls -la "$out/LYNX.exe"
