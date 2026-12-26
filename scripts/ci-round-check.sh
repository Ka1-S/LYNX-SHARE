#!/usr/bin/env bash
# One check of round-linux.yml (round 192d): scripts/ci-round-check.sh <check> <folder of the built apps> <work folder, outside $HOME>
#   <check>  a group of scripts/release/checks-linux.sh, or a .sh file of the tree. The file runs from the tree's root with:
#     APP       the built LYNX;  TOOLS  the folder of the other asked programs (LYNX_CI_TARGETS)
#     BASE_APP, BASE_TOOLS       the same of the base commit, when one was asked (LYNX_CI_BASE)
#     OUT       everything written here comes back;  DISPLAY  an X screen of 2560 x 1440 with openbox
#     HOME, XDG_CONFIG_HOME, LYNX_PROFILE_DIR, TMPDIR   fresh folders;  LYNX_OFFLINE=1, LYNX_NO_FL=1
#   Its exit code is the verdict.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 2
check="$1"; builds="$(realpath "$2")"; mkdir -p "$3/out" "$3/work" || exit 2; root="$(realpath "$3")"
for b in "$builds"/linux-*; do
    name="${b##*/linux-}"; mkdir -p "$root/$name" && tar -C "$root/$name" -xzf "$b/LYNX-linux.tar.gz" || exit 2
done
export APP="$root/head/LYNX" TOOLS="$root/head/tools" OUT="$root/out"
[[ -x "$APP" ]] || { echo "ci-round-check: no built app in $builds"; exit 2; }
if [[ -d "$root/base" ]]; then export BASE_APP="$root/base/LYNX" BASE_TOOLS="$root/base/tools"; fi

if [[ "$check" != *.sh ]]; then
    if [[ "$check" == windows-* ]]; then
        # against the asked base commit, else the newest release
        PREV_APP="${BASE_APP:-}"
        if [[ -z "$PREV_APP" ]]; then
            # (by its tag: every LYNX release is a pre-release, which GitHub never calls the latest)
            tag="$(gh release list --repo "$GITHUB_REPOSITORY" --exclude-drafts --limit 1 --json tagName --jq '.[0].tagName')"
            [[ -n "$tag" ]] || { echo "ci-round-check: no published release to compare with"; exit 2; }
            echo "compared with $tag"
            gh release download "$tag" --repo "$GITHUB_REPOSITORY" --pattern '*-linux-x86_64.tar.gz' --dir "$root/prev-download" || exit 2
            mkdir -p "$root/prev" && tar -C "$root/prev" -xzf "$root"/prev-download/*.tar.gz || exit 2
            PREV_APP="$(find "$root/prev" -name LYNX -type f -perm -u+x | head -n 1)"
        fi
        export PREV_APP
    fi
    GATE_OUT="$OUT" SEED=$(( ${SEED:-1} % 1000000 )) SLEEPCHECK="$TOOLS/sleepcheck" exec scripts/release/checks-linux.sh "$check" "$root/work"
fi

unset WAYLAND_DISPLAY GH_TOKEN; helpers=()
trap 'kill "${helpers[@]}" 2> /dev/null' EXIT
Xvfb :97 -screen 0 2560x1440x24 -nolisten tcp > "$root/work/xvfb.log" 2>&1 & helpers+=($!)
sleep 2; DISPLAY=:97 openbox > "$root/work/openbox.log" 2>&1 & helpers+=($!)
sleep 2; kill -0 "${helpers[@]}" 2> /dev/null || { echo "ci-round-check: no X display or window manager"; cat "$root"/work/*.log; exit 2; }
mkdir -p "$root/home/.config" "$root/profile" "$root/tmp"
env DISPLAY=:97 HOME="$root/home" XDG_CONFIG_HOME="$root/home/.config" LYNX_PROFILE_DIR="$root/profile" TMPDIR="$root/tmp" \
    LYNX_OFFLINE=1 LYNX_NO_FL=1 bash "$check" 2>&1 | tee "$OUT/$(basename "$check" .sh).log"
rc=${PIPESTATUS[0]}
echo "ci-round-check: $check exit $rc"
exit "$rc"
