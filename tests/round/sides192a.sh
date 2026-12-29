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
