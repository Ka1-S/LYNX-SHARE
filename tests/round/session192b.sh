#!/usr/bin/env bash
# Round 192b: the steps kept for a crash report survive a LYNX that is killed while it writes them, as a check for
# tools/ci-round-linux.sh. A library holds every write of the session's file 200 ms between opening and filling it (round
# 193d's way to show the fault) and logs each call on it, and the kill, with its time. Kinds:
#   step-cut1..3, step-read  LYNX ends inside a write, or right after one while its file is read; the earlier step is on file
#   step-killed (20 times)   the earlier step is on file, then LYNX is killed during the next write
#   step-first (20 times)    LYNX is killed during its first write: no text can be on file. It counts as that only if the log
#                            shows that no write was finished before the kill
# After each case a real LYNX starts on what is left: it must come up and name the right step, or "unknown".
# With LYNX_CI_BASE the same on the base build (expected to fail); only the head's result counts. Windows: the self-test's
# fault_report has both kinds, forced inside the write.
set -uo pipefail
cat > "$TMPDIR/stall.c" <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define REAL(type, name, ...) static type (*real) (__VA_ARGS__); if (real == NULL) real = (type (*) (__VA_ARGS__)) dlsym (RTLD_NEXT, name)
static void note (const char* what, const char* path, long size)
{
    const char* to = getenv ("CALLS_LOG");
    const char* name = path != NULL ? strrchr (path, '/') : NULL;
    char line[300];
    struct timespec t;
    int fd;
    if (to == NULL || (path != NULL && strstr (path, "session.txt") == NULL))
        return;
    clock_gettime (CLOCK_MONOTONIC, &t);
    snprintf (line, sizeof (line), "%.3f %s %s %ld\n", t.tv_sec * 1000.0 + t.tv_nsec / 1.0e6, what, name != NULL ? name + 1 : "-", size);
    fd = open (to, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd >= 0) { if (write (fd, line, strlen (line)) < 0) {} close (fd); }
}
static long sizeOf (const char* path) { struct stat s; return stat (path, &s) == 0 ? (long) s.st_size : -1; }
static FILE* stall (const char* path, const char* mode)
{
    REAL (FILE*, "fopen64", const char*, const char*);
    FILE* f = real (path, mode);
    if (f != NULL && mode[0] == 'w' && strstr (path, "session.txt") != NULL)
    {
        note ("opened", path, sizeOf (path));
        usleep (200000);
    }
    return f;
}
FILE* fopen (const char* path, const char* mode) { return stall (path, mode); }
FILE* fopen64 (const char* path, const char* mode) { return stall (path, mode); }
int fclose (FILE* f)
{
    REAL (int, "fclose", FILE*);
    char link[64], path[1000] = "";
    int rc;
    snprintf (link, sizeof (link), "/proc/self/fd/%d", fileno (f));
    if (readlink (link, path, sizeof (path) - 1) < 0) path[0] = 0;
    rc = real (f);
    if (path[0] != 0) note ("closed", path, sizeOf (path));
    return rc;
}
int rename (const char* from, const char* to)
{
    REAL (int, "rename", const char*, const char*);
    const int rc = real (from, to);
    note (rc == 0 ? "renamed-to" : "rename-failed", to, sizeOf (to));
    return rc;
}
int remove (const char* path) { REAL (int, "remove", const char*); const int rc = real (path); note ("removed", path, rc); return rc; }
int kill (pid_t pid, int sig) { REAL (int, "kill", pid_t, int); if (sig == SIGKILL) note ("killed", NULL, 0); return real (pid, sig); }
C
cc -shared -fPIC -o "$TMPDIR/stall.so" "$TMPDIR/stall.c" -ldl || exit 1
command -v strace > /dev/null || sudo -n apt-get install -y -qq strace > "$OUT/strace-install.log" 2>&1 || true

# what the log says about one case: the calls up to the kill (ms from the first one), and how many whole texts were in place
calls() { # <log>
    awk 'BEGIN { whole = 0 } $2 == "killed" && line == "" { next } # (strace ends a test process of its own first)
         line == "" { t0 = $1 }
         { line = line sprintf ("%s%s %s(%s) @%.0f", line != "" ? ", " : "", $2, $3, $4, $1 - t0); if ($2 == "killed") dead = 1 }
         ! dead && $3 == "session.txt" && $4 > 0 && ($2 == "renamed-to" || $2 == "closed") { ++whole }
         END { printf "%d|%s", whole, line }' "$1" 2> /dev/null || printf '%s' '-1|no log'
}
next() { # <case folder> <app>: a real start on what is left; its last step and the seconds until it told
    local h; h="$(mktemp -d "$TMPDIR/next.XXXXXX")"; local s="$h/prof/LYNX/sessions" f pid log="$h/prof/LYNX/test-mode.log" from=$SECONDS told
    mkdir -p "$s" "$h/cfg"
    for f in "$1"/session.txt*; do [[ ! -e "$f" ]] || cp -p "$f" "$s/session-2100000001.txt${f##*/session.txt}"; done
    env HOME="$h" XDG_CONFIG_HOME="$h/cfg" LYNX_PROFILE_DIR="$h/prof" LYNX_TEST_MODE=1 "$2" > "$1/next.txt" 2>&1 & pid=$!
    while ((SECONDS - from < 40)) && kill -0 "$pid" 2> /dev/null && ! grep -aqs 'closed unexpectedly' "$log"; do
        sleep 0.5
    done
    told="$(grep -ahs 'closed unexpectedly' "$log" | tr -d '\r' | sed 's/.*last step: \(.*\))$/\1/' | tail -n 1)"
    kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ -z "$(ls "$s" | grep 2100000001)" ]] || told="$told (its file stays)"
    printf '%s|%s' "$((SECONDS - from))" "${told:-nothing told}"
}
one() { # <head or base> <app> <kind> <number> [library]
    local d="$OUT/$1/$3$4" h="$TMPDIR/$1" f r=ok whole=- log=- told=- secs=- wanted trace=()
    mkdir -p "$d" "$h/cfg" "$h/prof"
    [[ "$4" == strace ]] && trace=(strace -f -ttt -e "trace=openat,write,close,rename,renameat,renameat2,unlink,unlinkat,kill,exit_group" -o "$d/strace.txt")
    # (its own shell takes the message about the kill)
    ( env HOME="$h" XDG_CONFIG_HOME="$h/cfg" LYNX_PROFILE_DIR="$h/prof" CALLS_LOG="$d/calls.txt" LD_PRELOAD="${5:-}" timeout -k 5 60 "${trace[@]}" "$2" --faulttest "$3" "$d" > "$d/out.txt" 2>&1 ) 2> /dev/null
    f="$d/session.txt"
    [[ -z "${5:-}" ]] || { IFS='|' read -r whole log <<< "$(calls "$d/calls.txt")"; }
    if [[ "$3" == step-first ]]; then
        wanted=unknown
        if [[ "$log" != opened* || "$log" != *killed* ]]; then r="NO PROOF: the log shows no write before the kill"
        elif [[ "$whole" != 0 ]]; then r="NO PROOF: a write was finished before the kill"
        elif [[ -s "$f" ]]; then wanted=start-up # (the write ended between the log's kill and the kill)
        fi
    else
        wanted='an earlier step'; [[ "$3" == step-read ]] && wanted='the last click'
        if [[ ! -s "$f" ]]; then r="LOST: the file is $([[ -e "$f" ]] && echo empty || echo gone)"
        elif ! grep -q '^LYNX session' "$f" || ! grep -q 'an earlier step' "$f"; then r="LOST: the earlier step"
        elif [[ "$3" == step-read ]] && ! grep -q 'the last click' "$f"; then r="LOST: the last step"
        elif [[ -n "${5:-}" && "$whole" -lt 1 ]]; then r="NO PROOF: no text was on file before the kill"
        fi
        ! grep -qs 'the last click' "$f" || wanted='the last click'
    fi
    [[ ! -e "$d/problem.txt" ]] || r="PROBLEM $(cat "$d/problem.txt")"
    IFS='|' read -r secs told <<< "$(next "$d" "$2")"
    [[ "$told" == "$wanted" ]] || r="$r; the next start told \"$told\", wanted \"$wanted\""
    echo "$1|$3 $4|$r|whole texts in place before the kill: $whole|left: $(cd "$d" && stat -c '%n(%s)' session.txt* 2> /dev/null | tr '\n' ' ')|next start: $told, ${secs} s|$log"
    [[ "$r" == ok ]]
}
# files made by hand, which no write of LYNX leaves (each opens its file empty): a cut-off text with a whole one behind it, as
# the self-test's own child left on macOS (6 + 13 bytes), and the zeros of a power cut. The next start reads them safely too
given() { # <app>
    local bad=0 k d wanted secs told
    for k in 1 2 3 4; do
        d="$OUT/head/given$k"; mkdir -p "$d"; wanted=start-up
        case $k in
            1) printf 'LYNX sLYNX session\n' > "$d/session.txt.new" ;;
            2) printf 'LYNX sLYNX session\n' > "$d/session.txt" ;;
            3) printf 'LYNX session\nversion=0.1LYNX session\nversion=0.1.36\nstep=10:00:00 an earlier step\n' > "$d/session.txt.new"; wanted='an earlier step' ;;
            4) head -c 64 /dev/zero > "$d/session.txt"; wanted=unknown ;;
        esac
        IFS='|' read -r secs told <<< "$(next "$d" "$1")"
        [[ "$told" == "$wanted" ]] || bad=$((bad + 1))
        echo "given $k: $(cd "$d" && stat -c '%n(%s)' session.txt*); the next start told \"$told\", wanted \"$wanted\", $secs s"
    done
    echo "given: $bad of 4 wrong"
    [[ $bad == 0 ]]
}
all() { # <head or base> <app>
    local bad=0 k many="${3:-20}"
    for k in step-cut1 step-cut2 step-cut3 step-read; do one "$1" "$2" "$k" 1 || bad=$((bad + 1)); done
    for k in $(seq "$many"); do one "$1" "$2" step-killed "$k" "$TMPDIR/stall.so" || bad=$((bad + 1)); done
    for k in $(seq "$many"); do one "$1" "$2" step-first "$k" "$TMPDIR/stall.so" || bad=$((bad + 1)); done
    echo "$1: $bad of $((4 + 2 * many)) wrong"
    if command -v strace > /dev/null; then # (the system's own record of one case of each kind; strace slows it: not counted)
        for k in step-killed step-first; do
            one "$1" "$2" "$k" strace "$TMPDIR/stall.so" || true
            grep -aE 'session\.txt|SIGKILL' "$OUT/$1/${k}strace/strace.txt" | cut -c1-200 | sed "s/^/    /"
        done
    fi
    [[ $bad == 0 ]]
}
rc=0
all head "$APP" || rc=1
given "$APP" || rc=1
[[ -z "${BASE_APP:-}" ]] || all base "$BASE_APP" || true
exit $rc
