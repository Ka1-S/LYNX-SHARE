#!/usr/bin/env bash
# Round 192a: JUCE's list of child processes while several threads start some (fix 667), and a start that is given up (fix 668), under
# ThreadSanitizer: JUCE as it is published (it has to be red) beside JUCE with LYNX's fixes. Linux.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
work="${TMPDIR:-/tmp}/childlist192a"; mkdir -p "$work/plain" "$work/fixed"
[ -s "$work/juce.tar.gz" ] || curl -fsSL -o "$work/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $work/juce.tar.gz" | sha256sum -c - || exit 2
for v in plain fixed; do tar -C "$work/$v" --strip-components 1 -xzf "$work/juce.tar.gz" || exit 2; done
"${CMAKE:-cmake}" -DJUCE_DIR="$work/fixed" -P cmake/LynxPatchJuce.cmake > "$work/patch.log" 2>&1 || { cat "$work/patch.log"; exit 2; }
declare -A rc
for v in plain fixed; do
    m="$work/$v/modules"; more=(); [ "$v" = fixed ] && more=(-DLYNX_GIVE_UP=1)
    "${CXX:-c++}" -std=c++20 -O1 -g -w -fsanitize=thread -DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 -DJUCE_STANDALONE_APPLICATION=1 -DJUCE_USE_CURL=0 -DJUCE_MODAL_LOOPS_PERMITTED=1 -DNDEBUG=1 "${more[@]}" \
        -I"$m" tests/round/childlist192a.cpp "$m/juce_core/juce_core.cpp" "$m/juce_core/juce_core_CompilationTime.cpp" "$m/juce_events/juce_events.cpp" -o "$work/$v/check" -ldl -lpthread -lrt || { echo "$v does not build"; exit 2; }
    TSAN_OPTIONS="halt_on_error=0 exitcode=66" timeout 300 "$work/$v/check" > "${OUT:-$work}/childlist-$v.txt" 2>&1; rc[$v]=$?
    echo "== $v: exit ${rc[$v]}, $(grep -c 'WARNING: ThreadSanitizer' "${OUT:-$work}/childlist-$v.txt") reports"; grep -E '^(ok|FAIL)|SUMMARY' "${OUT:-$work}/childlist-$v.txt" | sort | uniq -c | head -20
done
[ "${rc[plain]}" != 0 ] || echo "NOTE: JUCE as published was not red this time"
exit "$([ "${rc[fixed]}" = 0 ] && echo 0 || echo 1)"
