#!/usr/bin/env bash
# Fetches the symbols of LYNX SHARE releases for the crash ranking / symbolizer (round 190xd, audit W6 gap 10):
#
#   scripts/crash-symbols-fetch.sh <symbols folder> [tag ...]      (no tag: every release that has LYNX-<label>-symbols.zip)
#
# Each release's LYNX-<label>-symbols.zip (release.yml's publish job, from 0.1.35) is laid out by the commit its crash
# reports name ("app.commit"), the layout scripts/audit/audit-crashrank.py --symbols reads:
#   <folder>/<commit>/LYNX                   Linux x86_64 symbol table (addr2line / llvm-symbolizer / nm)
#   <folder>/<commit>/linux-aarch64/LYNX     Linux arm64
#   <folder>/<commit>/macos/LYNX             macOS universal (atos -arch arm64|x86_64)
#   <folder>/<commit>/macos/LYNX.dSYM        macOS line tables (from 0.1.35, round 190zt): llvm-symbolizer
#                                            --obj=macos/LYNX.dSYM/Contents/Resources/DWARF/LYNX --default-arch arm64 0x100000000+offset
#   <folder>/<commit>/win/LYNX.exe + LYNX.pdb  Windows (the exe from the release's windows-x64.zip; the exe names its PDB
#                                            relatively: run the symbolizer inside win/, or `LYNX.exe --symbolize`)
# A release already fetched (its commit folder exists) is skipped. Needs gh (GitHub CLI, any login or GH_TOKEN) and unzip.
# Older releases (to 0.1.34) have no symbols asset: their CI artifacts (LYNX-symbols*) expire after 90 days; fetch them
# with `gh run download <run id> -p 'LYNX-symbols*'` while they exist.
set -euo pipefail
repo="${LYNX_REPO:-Ka1-S/LYNX-SHARE}"
dir="$(mkdir -p "$1" && realpath "$1")"; shift
gh="${GH:-$(command -v gh || echo /home/kauan/opt/gh_2.102.0_linux_amd64/bin/gh)}"
tags=("$@")
if [ ${#tags[@]} -eq 0 ]; then
    mapfile -t tags < <("$gh" api "repos/$repo/releases?per_page=100" --jq '.[] | select(any(.assets[]; .name | endswith("-symbols.zip"))) | .tag_name')
fi
work="$(mktemp -d "$dir/.fetch.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
for tag in "${tags[@]}"; do
    label="${tag#v}"
    rm -rf -- "$work/s" && mkdir -p "$work/s"
    if ! "$gh" release download "$tag" -R "$repo" -p "LYNX-$label-symbols.zip" -D "$work" --clobber 2> /dev/null; then
        echo "$tag: no symbols asset (older than 0.1.35?)"; continue
    fi
    unzip -q -o "$work/LYNX-$label-symbols.zip" -d "$work/s"
    commit="$(tr -d '[:space:]' < "$work/s/commit.txt")"
    [ -n "$commit" ] || { echo "$tag: the archive names no commit"; continue; }
    out="$dir/$commit"
    if [ -d "$out" ]; then echo "$tag: $commit already there"; continue; fi
    mkdir -p "$out.part"
    [ -f "$work/s/linux-x86_64.debug" ] && cp "$work/s/linux-x86_64.debug" "$out.part/LYNX"
    [ -f "$work/s/linux-aarch64.debug" ] && mkdir -p "$out.part/linux-aarch64" && cp "$work/s/linux-aarch64.debug" "$out.part/linux-aarch64/LYNX"
    [ -f "$work/s/macos-universal.sym" ] && mkdir -p "$out.part/macos" && cp "$work/s/macos-universal.sym" "$out.part/macos/LYNX"
    # (round 190zt, audit L-crashMac d7ce45) the macOS line tables (from 0.1.35): macos/LYNX.dSYM beside the symbol table
    if [ -f "$work/s/macos-universal.dSYM.zip" ]; then
        mkdir -p "$out.part/macos"
        unzip -q -o "$work/s/macos-universal.dSYM.zip" -d "$out.part/macos"
    fi
    if [ -f "$work/s/windows/LYNX.pdb" ]; then
        mkdir -p "$out.part/win"
        cp "$work/s/windows/LYNX.pdb" "$out.part/win/"
        if "$gh" release download "$tag" -R "$repo" -p "LYNX-$label-windows-x64.zip" -D "$work" --clobber 2> /dev/null; then
            unzip -q -o -j "$work/LYNX-$label-windows-x64.zip" '*LYNX.exe' -d "$out.part/win" 2> /dev/null || echo "$tag: no LYNX.exe in the zip"
            rm -f -- "$work/LYNX-$label-windows-x64.zip"
        fi
    fi
    echo "$label" > "$out.part/version.txt"
    mv "$out.part" "$out"
    rm -f -- "$work/LYNX-$label-symbols.zip"
    echo "$tag: $commit ($(ls "$out" | tr '\n' ' '))"
done
