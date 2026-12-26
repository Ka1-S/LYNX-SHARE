#!/usr/bin/env bash
# Build the current work tree for Linux on GitHub's machines, run checks there and bring the results back (round 192d;
# .github/workflows/round-linux.yml). The Linux counterpart of tools/ci-round-build.sh: run it from the root of a checkout; it
# sends the committed work, changes to tracked files and new files under the source folders. Exit code: the run's result.
#
#   tools/ci-round-linux.sh                       the app only (out: build-ci-linux/run-<number>/head)
#   tools/ci-round-linux.sh selftest sweeps       the app and these checks, one machine each
#   tools/ci-round-linux.sh tests/round/x.sh      a script of the tree as a check (its environment: scripts/ci-round-check.sh)
#
# Checks: selftest (both self-tests of the Tests job, the same way), sweeps (natives without FL, menus, hover, freeze), monkey, sleepcheck, windows-100, windows-150 (every
# window against LYNX_CI_BASE, else the newest release), or .sh files. Not for GitHub: anything that needs FL Studio's or
# another maker's files, and speed or instruction measurements.
#   LYNX_CI_SUITE=all | <filter>   also the core suite (clang), whole or only the tests whose name holds the filter
#                                  (upper and lower case count; no test found is red)
#   LYNX_CI_BASE=<commit>          also build this commit: scripts get it as BASE_APP (a red run beside the green one)
#   LYNX_CI_TARGETS="perfbench"    more CMake targets, for the scripts (in $TOOLS)
#   LYNX_CI_MINUTES=90             time limit of a check;  LYNX_CI_WAIT=240  how long to wait for the run, in minutes
#   LYNX_CI_FETCH_APP=0            do not download the built app;  OUT=build-ci-linux
# Results: $OUT/run-<number>/files/result-<check>
# A branch pushed to wip/** gets the suite on four machines, the self-tests, the hosting checks and both apps by itself (the
# artifacts LYNX-linux and LYNX-selftest-bin): use this only for what that run does not do, or for uncommitted work.
# The pushed tree is public: don't use this for anything that must stay private.
set -euo pipefail
repo="${LYNX_CI_REPO:-Ka1-S/LYNX-SHARE}"
out="${OUT:-build-ci-linux}"
here="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
branch="ci-linux/$(basename "$PWD")-$$"
base=""
[[ -z "${LYNX_CI_BASE:-}" ]] || base="$(git rev-parse --verify "$LYNX_CI_BASE^{commit}")"
if [[ -n "$base" ]] && ! git merge-base --is-ancestor "$base" HEAD; then
    echo "round checks: LYNX_CI_BASE has to be an ancestor of HEAD (GitHub gets only this tree's history)" >&2; exit 2
fi

index="$(mktemp)"; request="$(mktemp)"
trap 'rm -f "$index" "$request"' EXIT
python3 - "$request" "$base" "${LYNX_CI_SUITE:-}" "${LYNX_CI_TARGETS:-}" "${LYNX_CI_MINUTES:-90}" "$@" << 'PY'
import json, sys
to, base, suite, targets, minutes, *checks = sys.argv[1:]
json.dump({"checks": checks, "suite": suite, "base": base, "targets": targets, "minutes": int(minutes)}, open(to, "w"), indent=1)
PY
python3 "$here/scripts/ci-round-plan.py" "$request"

# the tree to build, made with a private index so the work tree and its staging stay as they are
cp "$(git rev-parse --git-path index)" "$index"
export GIT_INDEX_FILE="$index"
git add -u
for dir in src tests resources scripts tools third_party cmake; do
    [[ -d "$dir" ]] && git add "$dir"
done
put() { git update-index --add --cacheinfo "$1,$(git hash-object -w "$2"),$3"; }
put 100644 "$request" .github/round-linux.json
# a tree from before this round gets the workflow and its scripts from here
for f in .github/workflows/round-linux.yml scripts/ci-round-plan.py scripts/ci-round-check.sh scripts/selftest-ci.sh scripts/release/checks-linux.sh scripts/release/gate_step.py; do
    git cat-file -e ":$f" 2> /dev/null || put "$([[ -x "$here/$f" ]] && echo 100755 || echo 100644)" "$here/$f" "$f"
done
tree="$(git write-tree)"
unset GIT_INDEX_FILE
sha="$(git commit-tree "$tree" -p HEAD -m "Round checks of $(git rev-parse --short HEAD)")"

# LYNX_CI_FORBIDDEN (optional, set on the machine): a text that must never leave it. Never put its value in this file.
if [[ -n "${LYNX_CI_FORBIDDEN:-}" ]] && git grep -qIi -e "$LYNX_CI_FORBIDDEN" "$sha" --; then
    echo "round checks: the tree holds a forbidden string, not pushing" >&2; exit 4
fi

trap 'rm -f "$index" "$request"; git push -q origin --delete "$branch" 2> /dev/null || true' EXIT
"$(dirname "$(readlink -f "$0")")/ci-wait-release.sh" || exit 7
pushed=""
for attempt in 1 2 3 4 5; do
    if git -c http.postBuffer=524288000 push -q origin "$sha:refs/heads/$branch"; then pushed=1; break; fi
    sleep $((attempt * 30))
done
[[ -n "$pushed" ]] || { echo "round checks: push failed, NOTHING RAN" >&2; exit 5; }

run=""
for _ in $(seq 60); do
    run="$(gh run list -R "$repo" --branch "$branch" --workflow round-linux.yml --limit 1 --json databaseId -q '.[0].databaseId // empty' 2> /dev/null || true)"
    [[ -n "$run" ]] && break
    sleep 5
done
[[ -n "$run" ]] || { echo "round checks: no run started for $branch" >&2; exit 3; }
echo "https://github.com/$repo/actions/runs/$run"

end=$((SECONDS + ${LYNX_CI_WAIT:-240} * 60))
until [[ "$(gh run view "$run" -R "$repo" --json status -q .status 2> /dev/null || true)" == completed ]]; do
    if ((SECONDS > end)); then echo "round checks: not finished after ${LYNX_CI_WAIT:-240} min, cancelled" >&2; gh run cancel "$run" -R "$repo" || true; exit 6; fi
    sleep 30
done
gh run view "$run" -R "$repo" --json jobs -q '.jobs[] | "\(.conclusion)\t\(.name)"'
# (a folder per run: nothing of an earlier run can be taken for this one's)
got="$out/run-$run"; mkdir -p "$got/files"
what=(-p 'result-*'); [[ "${LYNX_CI_FETCH_APP:-1}" == 0 ]] || what+=(-p 'linux-*')
gh run download "$run" -R "$repo" "${what[@]}" -D "$got/files" || echo "round checks: nothing to download" >&2
for d in "$got"/files/linux-*/; do
    [[ -d "$d" ]] || continue
    name="$(basename "$d")"; mkdir -p "$got/${name#linux-}" && tar -C "$got/${name#linux-}" -xzf "$d/LYNX-linux.tar.gz"
done
[[ "$(gh run view "$run" -R "$repo" --json conclusion -q .conclusion)" == success ]] || { echo "round checks: not green" >&2; exit 1; }
# (a check that could not run is neither green nor red)
skipped="$(cat "$got"/files/result-*/out/skipped.txt 2> /dev/null || true)"
[[ -z "$skipped" ]] || { printf '%s\n' "$skipped"; echo "round checks: NOT green, these did not run; the others passed, results in $got" >&2; exit 8; }
echo "round checks: green, results in $got"
