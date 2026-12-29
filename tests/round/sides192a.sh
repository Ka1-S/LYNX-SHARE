# Round 192a (192d's audit): sourced by checks that compare builds. A side that is missing stops the check with a reason (exit 2: nothing is known); it is never
# left out in silence, which would let the result rest on this tree alone. sides192a base | release. WITHOUT_BASE=1: run without that side on purpose; the log says so.
sides192a() {
    local side app
    for side in "$@"; do
        case $side in base) app="${BASE_APP:-}";; release) app="${REL_APP:-}";; *) echo "sides192a: what is '$side'?"; exit 2;; esac
        if [ -n "$app" ] && [ -x "$app" ]; then continue; fi
        if [ "$side" = base ] && [ "${WITHOUT_BASE:-}" = 1 ]; then echo "NO RED SIDE: run without the base on purpose (WITHOUT_BASE=1)"; continue; fi
        case $side in
            base) echo "MISSING SIDE: no base build${app:+ at $app} (LYNX_CI_BASE was not given, or its build is missing): nothing is known";;
            release) echo "MISSING SIDE: no 0.1.35.1${app:+ at $app} (its download or its program is missing): nothing is known";;
        esac
        exit 2
    done
}
# base_has <a text of the test itself>: the base's program has that test inside. One that has not (0.1.35.1, and every build from before the test) starts as usual when it
# is asked for it, reports nothing and is ended after a while: that says nothing about the fault, neither that it is there nor that it is not (#556 was reported with
# 0.1.35.1). So the base is not asked, and the log says that this job has no red side: that one is shown with a base that has the test and not the repair.
# The head's program has to have the text: one that was reworded since would make every base look like one without the test
base_has() {
    grep -aqF -- "$1" "$APP" || { echo "CHECK FAULT: this tree's own program does not have '$1' either: the text has changed, name the new one here"; exit 2; }
    [ -n "${BASE_APP:-}" ] || { BASE_NOT_TESTED=1; return 1; } # (left out on purpose: sides192a has said so)
    grep -aqF -- "$1" "$BASE_APP" && return 0
    echo "NOTHING KNOWN OF THE BASE: its program does not have this test ('$1'), as 0.1.35.1's has not. NO RED SIDE in this job; only the head is judged"
    BASE_NOT_TESTED=1; return 1
}
# the last line of such a check: <its exit code>
sides_end() {
    [ -z "${BASE_NOT_TESTED:-}" ] || echo "RESULT: head $([ "$1" = 0 ] && echo green || echo RED); base not tested"
    exit "$1"
}
