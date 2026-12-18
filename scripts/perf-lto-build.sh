#!/usr/bin/env bash
# perf-lto-build.sh (round 191c): tools/perfbench of a git ref built with link-time optimisation everywhere
# (-DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON), the way the shipped app's engine is compiled. LYNX_LTO only links the LYNX
# app with -flto: perfbench, the Tests workflow's build and every perfbench a gate used before 0.1.35 had none. GCC inlines
# differently with link-time optimisation (round 191b: polyBlep4 stayed a call in the synth's sample loop; 0.1.35's
# automation cells were under 0.1.34 without LTO and over it with LTO), so the release gate compares LTO with LTO:
# `scripts/perf-gate.sh lto` runs this for both sides.
#
#   scripts/perf-lto-build.sh <ref> <output file>
#
# <ref> HEAD: this checkout, built in $LTO_WORK/build-head against $LTO_WORK/juce-head. Any other ref (a tag such as
# v0.1.34-beta, a commit): a detached worktree of it in $LTO_WORK/src-<ref>, built in $LTO_WORK/build-<ref> against its own
# copy of JUCE ($LTO_WORK/juce-<ref>, patched by that ref's own cmake/LynxPatchJuce.cmake: never a copy another version
# patched). The output is copied there and stamped (<output>.stamp: the commit and the compiler); a matching stamp means
# nothing is built.
#
# env: LTO_WORK      work folder (default build-perf-lto in this checkout; keep it on a local disk)
#      JUCE_TARBALL  JUCE 8.0.4's .tar.gz (default: downloaded once into $LTO_WORK and checked against JUCE_SHA256)
#      JOBS          parallel compiles (default 3: GCC with -flto on src/ needs ~2 GB each)
#      BUILD_WRAP    a command each build step runs through (local: the coordinator's build-slot script)
#      CMAKE_ARGS_FILE  more configure arguments, one per line (local: the devroot's -isystem flags)
set -eu
cd "$(dirname "$0")/.."
ROOT=$PWD
ref=${1:?usage: perf-lto-build.sh <ref> <output file>}; out=${2:?usage: perf-lto-build.sh <ref> <output file>}
LTO_WORK=${LTO_WORK:-$ROOT/build-perf-lto}
JUCE_VERSION=${JUCE_VERSION:-8.0.4}
JUCE_SHA256=${JUCE_SHA256:-0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005}
JOBS=${JOBS:-3}
mkdir -p "$LTO_WORK" "$(dirname "$out")"
LTO_WORK=$(cd "$LTO_WORK" && pwd)

commit=$(git rev-parse "$ref^{commit}")
compiler=$( (${CXX:-c++} --version 2> /dev/null || echo unknown) | head -n 1)
stamp="$commit $compiler lto"
if [ -x "$out" ] && [ -f "$out.stamp" ] && [ "$(cat "$out.stamp")" = "$stamp" ]; then
    echo "perf-lto-build: $out is $ref ($commit) with LTO already"
    exit 0
fi

name=$([ "$ref" = HEAD ] && echo head || echo "$ref" | tr '/ ' '__')
if [ "$ref" = HEAD ]; then
    src=$ROOT
else
    src=$LTO_WORK/src-$name
    if [ ! -d "$src/.git" ] && [ ! -f "$src/.git" ]; then
        git worktree add --detach "$src" "$commit" > /dev/null
    else
        git -C "$src" checkout -q --detach "$commit"
    fi
fi

# the ref's own copy of JUCE (its configure patches it in place)
juce=$LTO_WORK/juce-$name
if [ ! -f "$juce/CMakeLists.txt" ]; then
    tarball=${JUCE_TARBALL:-$LTO_WORK/juce-$JUCE_VERSION.tar.gz}
    if [ ! -f "$tarball" ]; then
        curl -fsSL -o "$tarball.part" "https://github.com/juce-framework/JUCE/archive/refs/tags/$JUCE_VERSION.tar.gz"
        mv "$tarball.part" "$tarball"
    fi
    echo "$JUCE_SHA256  $tarball" | sha256sum -c - > /dev/null
    mkdir -p "$juce"
    tar xzf "$tarball" -C "$juce" --strip-components 1
fi

extra=()
if [ -n "${CMAKE_ARGS_FILE:-}" ]; then
    while IFS= read -r line; do [ -n "$line" ] && extra+=("$line"); done < "$CMAKE_ARGS_FILE"
fi
wrap=(); [ -n "${BUILD_WRAP:-}" ] && wrap=($BUILD_WRAP)
build=$LTO_WORK/build-$name
"${wrap[@]}" cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON \
    -DFETCHCONTENT_SOURCE_DIR_JUCE="$juce" "${extra[@]}" > "$LTO_WORK/configure-$name.log" 2>&1 \
    || { tail -n 30 "$LTO_WORK/configure-$name.log" >&2; echo "perf-lto-build: configure of $ref failed" >&2; exit 2; }
"${wrap[@]}" cmake --build "$build" --target perfbench -- -j "$JOBS" > "$LTO_WORK/build-$name.log" 2>&1 \
    || { tail -n 30 "$LTO_WORK/build-$name.log" >&2; echo "perf-lto-build: build of $ref failed" >&2; exit 2; }
cp "$build/perfbench" "$out.part" && mv "$out.part" "$out"
echo "$stamp" > "$out.stamp"
echo "perf-lto-build: $out = $ref ($commit) with LTO"
