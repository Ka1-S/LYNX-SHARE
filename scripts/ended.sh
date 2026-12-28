#!/usr/bin/env bash
# For a check that reads the report of a program and not its exit code (round 192a: a LYNX that crashed while it quit, after it had
# written result=OK, was green):
#
#   "$bin" --selftest "$report" ... || scripts/ended.sh $? "the self-test" "$report"
#
# Exit 0 when the program ended by itself (its report decides, as before); 1, and says so, for an exit code of 128 or more: a
# signal (134 abort, 139 segmentation fault), or a time limit that had to end it (137, 142, 143). The report's end is shown.
#   scripts/ended.sh --selftest
if [ "${1:-}" = --selftest ]; then
    bad=0
    for c in "0 0" "1 0" "77 0" "124 0" "127 0" "128 1" "134 1" "137 1" "139 1" "142 1"; do
        "$0" "${c% *}" "a check" > /dev/null; [ $? = "${c#* }" ] || { echo "FAIL exit code ${c% *}"; bad=1; }
    done
    "$0" "" "a check" > /dev/null; [ $? = 1 ] || { echo "FAIL no exit code"; bad=1; }
    bash -c 'kill -SEGV $$' 2> /dev/null || "$0" $? "a check" > /dev/null; [ $? = 1 ] || { echo "FAIL a real crash"; bad=1; }
    [ $bad = 0 ] && echo "ended: OK" || echo "ended: FAILED"
    exit $bad
fi
case "${1:-}" in
    '' | *[!0-9]*) echo "::error::ended.sh: no exit code given"; exit 1 ;;
esac
[ "$1" -lt 128 ] && exit 0
[ -n "${3:-}" ] && { echo "--- the end of $3"; tail -n 15 "$3" 2> /dev/null; }
echo "::error::${2:-the program} ended with exit code $1 (128 or more: a crash or a time limit), whatever its report says"
exit 1
