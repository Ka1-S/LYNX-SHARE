#!/usr/bin/env bash
# (in the repository since round 190yh, from the rollup folder) round 190ve (coordinator 5 Dec, after batch 4's slip: a cherry-pick committed with conflict markers): every commit, amend or
# cherry-pick / merge --continue of the rollup goes through this. It checks the STAGED files first and aborts on a hit:
#   1. git diff --cached --check (leftover conflict markers, whitespace errors);
#   2. grep -nE '^(<<<<<<<|=======|>>>>>>>)( |$)' over every staged file (as staged, from the index).
# usage (in the worktree): gitguard.sh <git args...>, e.g. gitguard.sh cherry-pick --continue / commit --amend --no-edit / commit -m ...
# With no args it only checks (exit 1 on a hit). The git command runs with core.commentChar=';' (cherry-picks keep '#' lines).
hit=0
if ! out=$(git diff --cached --check 2>&1); then echo "gitguard: git diff --cached --check:"; echo "$out" | head -20; hit=1; fi
while IFS= read -r -d '' f; do
  m=$(git show ":$f" 2>/dev/null | grep -nE '^(<<<<<<<|=======|>>>>>>>)( |$)' | head -5)
  [ -n "$m" ] && { echo "gitguard: conflict marker in $f:"; echo "$m"; hit=1; }
done < <(git diff --cached --name-only -z --diff-filter=ACMR)
# (a merge / cherry-pick in progress: unmerged paths are a hit too)
u=$(git diff --name-only --diff-filter=U); [ -n "$u" ] && { echo "gitguard: unmerged paths: $u"; hit=1; }
[ $hit = 0 ] || { echo "gitguard: ABORTED, nothing committed"; exit 1; }
[ $# -eq 0 ] && exit 0
GIT_EDITOR=${GIT_EDITOR:-true} exec git -c core.commentChar=';' "$@"
