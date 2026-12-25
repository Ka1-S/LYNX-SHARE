#!/usr/bin/env bash
# Signs a release's SHA256SUMS.txt with the owner's minisign key (round 190zt, audit J-updater 7bb084 / I-updateCheck
# a271b0). LYNX SHARE 0.1.35 and newer install an update (or offer the tar.gz) only when SHA256SUMS.txt.minisig checks
# out with the public key compiled into the app (src/core/UpdateCheck.h releasePublicKey) and its trusted comment names
# the release's tag. Run it LAST, once every file of the release is uploaded (the macOS dmg, the Linux re-upload, the
# SignPath-signed Windows files): the workflows that rewrite SHA256SUMS.txt remove the old signature, and then the app
# refuses the update until this runs again.
#
#   scripts/release/sign-sums.sh <tag>                 the GitHub release <tag>: downloads SHA256SUMS.txt and every file it
#                                                      names, checks them (sha256sum --strict -c), signs, checks the
#                                                      signature with the app's key, uploads SHA256SUMS.txt.minisig
#   scripts/release/sign-sums.sh --no-upload <tag>     the same, without the upload (the signature stays in the work folder)
#   scripts/release/sign-sums.sh --dir <folder> <tag>  a local folder with SHA256SUMS.txt and its files (a test, or a
#                                                      release built by hand): writes <folder>/SHA256SUMS.txt.minisig
#   scripts/release/sign-sums.sh --check <tag>         no key needed: checks the release's SHA256SUMS.txt.minisig as the
#                                                      app does (key, tag) and that SHA256SUMS.txt names the release's files
#
# env: LYNX_MINISIGN_KEY        the secret key file (required to sign; the owner's is ~/.config/lynx/minisign.key)
#      LYNX_MINISIGN_PASS_FILE  its password file (minisign reads it on stdin; it is never printed or logged); unset
#                               for a key without a password
#      LYNX_SIGN_WORK           work folder (default ~/.cache/lynx-sign/<tag>; on disk, the files can be large)
#      LYNX_SIGN_PUBKEY         the public key to check against (default: the app's, read from src/core/UpdateCheck.h;
#                               only tests with a throwaway key set it)
#      MINISIGN                 the minisign program (default: minisign on PATH, else ~/.local/bin/minisign)
#      GH_REPO                  default Ka1-S/LYNX-SHARE
# Exit 0 = signed (and uploaded) / checked; anything else = nothing uploaded.
set -euo pipefail

mode=release; upload=1; dir=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --no-upload) upload=0; shift ;;
        --dir) mode=dir; dir="$(realpath "$2")"; upload=0; shift 2 ;;
        --check) mode=check; upload=0; shift ;;
        -h|--help) sed -n '2,29p' "$0"; exit 0 ;;
        -*) echo "sign-sums: unknown option $1" >&2; exit 2 ;;
        *) break ;;
    esac
done
[[ $# -eq 1 ]] || { echo "usage: sign-sums.sh [--no-upload | --dir <folder> | --check] <tag>" >&2; exit 2; }
tag="$1"
[[ "$tag" =~ ^v[0-9][0-9A-Za-z.+-]*$ ]] || { echo "sign-sums: '$tag' is not a release tag (v0.1.35-beta)" >&2; exit 2; }
repo="${GH_REPO:-Ka1-S/LYNX-SHARE}"
here="$(cd "$(dirname "$0")" && pwd)"; root="$(cd "$here/../.." && pwd)"

minisign="${MINISIGN:-$(command -v minisign || true)}"
[[ -z "$minisign" && -x "$HOME/.local/bin/minisign" ]] && minisign="$HOME/.local/bin/minisign"
[[ -n "$minisign" && -x "$minisign" ]] || { echo "sign-sums: minisign not found (set MINISIGN)" >&2; exit 3; }

pub="${LYNX_SIGN_PUBKEY:-$(sed -n 's/.*constexpr const char\* releasePublicKey = "\([A-Za-z0-9+\/=]*\)".*/\1/p' "$root/src/core/UpdateCheck.h")}"
[[ -n "$pub" ]] || { echo "sign-sums: no public key (src/core/UpdateCheck.h releasePublicKey)" >&2; exit 3; }
tc_expected="tag:$tag"

# the signature checked as the app checks it: minisign -V with the app's key, and the trusted comment names the tag
check_sig() { # <folder>
    local out comment
    out="$("$minisign" -V -P "$pub" -m "$1/SHA256SUMS.txt" -x "$1/SHA256SUMS.txt.minisig" 2>&1)" || { echo "sign-sums: the signature does not check out with the app's key: $out" >&2; return 1; }
    comment="$(sed -n 's/^Trusted comment: //p' <<< "$out")"
    if ! tr '\t' '\n' <<< "$comment" | grep -qxF -- "$tc_expected"; then
        echo "sign-sums: the trusted comment ($comment) does not name $tag" >&2; return 1
    fi
    echo "signature OK with the app's key: $comment"
}

# every file SHA256SUMS.txt names is there and has its hash
check_files() { # <folder>
    (cd "$1" && sha256sum --strict --quiet -c SHA256SUMS.txt) || { echo "sign-sums: SHA256SUMS.txt does not match the files" >&2; return 1; }
    echo "files OK: $(grep -c . "$1/SHA256SUMS.txt") lines of SHA256SUMS.txt match"
}

names() { awk 'NF >= 2 { n = $2; sub(/^\*/, "", n); sub(/^\.\//, "", n); print n }' "$1/SHA256SUMS.txt"; }

work="${LYNX_SIGN_WORK:-$HOME/.cache/lynx-sign/$tag}"
if [[ "$mode" == dir ]]; then
    work="$dir"
    [[ -f "$work/SHA256SUMS.txt" ]] || { echo "sign-sums: $work has no SHA256SUMS.txt" >&2; exit 4; }
else
    command -v gh > /dev/null || { echo "sign-sums: gh not found" >&2; exit 3; }
    mkdir -p "$work"
    gh release download "$tag" -R "$repo" -D "$work" -p SHA256SUMS.txt --clobber
    if [[ "$mode" == check ]]; then
        gh release download "$tag" -R "$repo" -D "$work" -p SHA256SUMS.txt.minisig --clobber || { echo "sign-sums: $tag has no SHA256SUMS.txt.minisig" >&2; exit 5; }
        check_sig "$work"
        # (the release's assets that SHA256SUMS.txt names exist; their sizes are GitHub's, the hashes were checked at signing)
        missing=0
        assets="$(gh release view "$tag" -R "$repo" --json assets -q '.assets[].name')"
        while IFS= read -r n; do grep -qxF -- "$n" <<< "$assets" || { echo "sign-sums: SHA256SUMS.txt names $n, which the release lacks" >&2; missing=1; }; done < <(names "$work")
        [[ $missing == 0 ]] && echo "check: $tag OK"
        exit $missing
    fi
    while IFS= read -r n; do
        [[ "$n" == */* || "$n" == .* ]] && { echo "sign-sums: odd file name in SHA256SUMS.txt: $n" >&2; exit 4; }
        gh release download "$tag" -R "$repo" -D "$work" -p "$(sed 's/[][*?]/\\&/g' <<< "$n")" --clobber
    done < <(names "$work")
    # (release files SHA256SUMS.txt does not cover: listed, not fatal; the plugin pack has its own sums)
    gh release view "$tag" -R "$repo" --json assets -q '.assets[].name' | while IFS= read -r a; do
        case "$a" in SHA256SUMS.txt|SHA256SUMS.txt.minisig|SHA256SUMS.minisig) continue ;; esac
        names "$work" | grep -qxF -- "$a" || echo "note: $a is not in SHA256SUMS.txt (the updater never takes it)"
    done
fi

check_files "$work"

[[ -n "${LYNX_MINISIGN_KEY:-}" && -f "$LYNX_MINISIGN_KEY" ]] || { echo "sign-sums: set LYNX_MINISIGN_KEY to the secret key file" >&2; exit 3; }
comment="$(printf 'timestamp:%s\tfile:SHA256SUMS.txt\ttag:%s' "$(date +%s)" "$tag")"
rm -f "$work/SHA256SUMS.txt.minisig"
if [[ -n "${LYNX_MINISIGN_PASS_FILE:-}" ]]; then
    [[ -f "$LYNX_MINISIGN_PASS_FILE" ]] || { echo "sign-sums: LYNX_MINISIGN_PASS_FILE is not a file" >&2; exit 3; }
    "$minisign" -S -s "$LYNX_MINISIGN_KEY" -m "$work/SHA256SUMS.txt" -x "$work/SHA256SUMS.txt.minisig" -t "$comment" \
        -c "signature from the LYNX SHARE release key" < "$LYNX_MINISIGN_PASS_FILE" > /dev/null 2>&1 || { echo "sign-sums: minisign could not sign (key or password)" >&2; exit 6; }
else
    "$minisign" -S -s "$LYNX_MINISIGN_KEY" -m "$work/SHA256SUMS.txt" -x "$work/SHA256SUMS.txt.minisig" -t "$comment" \
        -c "signature from the LYNX SHARE release key" < /dev/null > /dev/null 2>&1 || { echo "sign-sums: minisign could not sign" >&2; exit 6; }
fi
check_sig "$work"

if [[ $upload == 1 ]]; then
    # (the release's SHA256SUMS.txt must still be the file signed: a workflow may have rewritten it meanwhile)
    mkdir -p "$work/recheck"
    gh release download "$tag" -R "$repo" -D "$work/recheck" -p SHA256SUMS.txt --clobber
    cmp -s "$work/SHA256SUMS.txt" "$work/recheck/SHA256SUMS.txt" || { echo "sign-sums: the release's SHA256SUMS.txt changed while signing: run again" >&2; exit 7; }
    gh release upload "$tag" -R "$repo" "$work/SHA256SUMS.txt.minisig" --clobber
    echo "uploaded SHA256SUMS.txt.minisig to $tag"
else
    echo "signed: $work/SHA256SUMS.txt.minisig (not uploaded)"
fi
