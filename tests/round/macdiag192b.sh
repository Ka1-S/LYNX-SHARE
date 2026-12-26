#!/usr/bin/env bash
# TEMPORARY (round 192b): see .github/workflows/mac-diag-192b.yml
bin="$PWD/build/LYNX_artefacts/Release/LYNX.app/Contents/MacOS/LYNX"; out="$PWD/macdiag"; mkdir -p "$out"
one () { # <folder> <seconds> <LYNX arguments...>
  local d="$out/$1" limit=$2; shift 2; mkdir -p "$d/home" "$d/cfg" "$d/prof" "$d/tmp"
  HOME="$d/home" XDG_CONFIG_HOME="$d/cfg" LYNX_PROFILE_DIR="$d/prof" TMPDIR="$d/tmp" LYNX_MACDIAG="$d" LYNX_OFFLINE=1 "$bin" "$@" > "$d/run.out" 2>&1 & local p=$!
  for ((s = 0; s < limit; ++s)); do kill -0 $p 2> /dev/null || break; sleep 1; done
  kill -9 $p 2> /dev/null && echo "(stopped after $limit s)"; wait $p 2> /dev/null; echo "::group::$(basename "$d") after $s s"; }
# 1. the user's way (case b): the real window, the app's own loop; without and with the fix
LYNX_NOBOXFIX=1 one boxwithout 90 --macnamebox "$out/boxwithout/report.txt"; cat "$out/boxwithout/report.txt"; echo "::endgroup::"
one boxwith 90 --macnamebox "$out/boxwith/report.txt"; cat "$out/boxwith/report.txt"; echo "::endgroup::"
LYNX_NOBOXFIX=1 one checkwithout 90 --nameboxtest "$out/checkwithout/report.txt" "$out/checkwithout"; cat "$out/checkwithout/report.txt"; echo "::endgroup::"
one checkwith 90 --nameboxtest "$out/checkwith/report.txt" "$out/checkwith"; cat "$out/checkwith/report.txt"; echo "::endgroup::"
# 2. flparity190tc in the self-test's order, the old and the new pump in turn, each until its first late message or 8 times
red_old=0; red_new=0
for k in 1 2 3 4 5 6 7 8; do
  for pump in old new; do
    eval "[ \$red_$pump = 0 ]" || continue
    d="$pump$k"; [ $pump = old ] && export LYNX_OLDPUMP=1 || unset LYNX_OLDPUMP
    LYNX_NOBOXFIX=1 LYNX_MACDIAG_STOP=tc one $d 1500 --selftest "$out/$d/selftest.txt" "$out/$d/demo.lynx" --selftest-group 0/1 --selftest-plan tests/selftest-plan.txt
    cat "$out/$d/diag.txt"; echo "::endgroup::"
    grep -q LATE "$out/$d/diag.txt" && { eval "red_$pump=1"; echo "RED with the $pump pump in run $k"; }
  done
done
echo "result: old pump red=$red_old, new pump red=$red_new"
exit 0
