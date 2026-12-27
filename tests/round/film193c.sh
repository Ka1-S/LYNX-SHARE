#!/usr/bin/env bash
# Round 193c: a film that was missing, half copied or on a drive that is gone (src/Round193cFilmCheck.inc). A library in front of
# libc makes every look into "gone drive" take 2 s, as a network drive that is gone does, and writes down which thread looked at
# what. Every look into "dead drive" never ends, nor one into "dying drive" once the file "it died" is beside it.
# LYNX_CI_BASE = the same check without the repair: K1, K2, K3 and K5 must be red there (run without the library: with it the old
# window stands still for minutes in K4 and never writes its report), its window must look at the gone drive itself (K4), and with
# a dead drive it must hang. FILM193C_TIMES: how often LYNX ends with a dead drive (10).
set -uo pipefail
rc=0; [[ -n "${QUIT193C_LOCAL:-}" ]] || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1; ffmpeg -version | head -n 1
cat > "$OUT/looks.c" <<'C'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
static int there (const char* path) { return syscall (SYS_faccessat, AT_FDCWD, path, F_OK) == 0; }
static void dead (const char* path)
{
    const char* dying = strstr (path, "dying drive");
    if (strstr (path, "dead drive") == NULL)
    {
        char mark[4096];
        if (dying == NULL || (size_t) (dying - path) + 8 > sizeof mark) return;
        memcpy (mark, path, (size_t) (dying - path)); strcpy (mark + (dying - path), "it died");
        if (! there (mark)) return;
    }
    for (;;) pause();
}
static void look (const char* path)
{
    if (path == NULL) return;
    dead (path);
    const char* what = strstr (path, "gone drive") ? "gone" : strstr (path, "put back.mp4") ? "back" : NULL;
    if (what == NULL) return;
    const char* list = getenv ("LYNX_LOOKS");
    if (list != NULL)
    {
        struct timespec t; clock_gettime (CLOCK_MONOTONIC, &t);
        char line[128]; int n = snprintf (line, sizeof line, "%s %s %ld\n", what, syscall (SYS_gettid) == getpid() ? "main" : "thread", (long) t.tv_sec);
        int f = (int) syscall (SYS_openat, AT_FDCWD, list, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        if (f >= 0) { if (write (f, line, (size_t) n) < 0) {} close (f); }
    }
    if (what[0] == 'g') { struct timespec t = { 2, 0 }; nanosleep (&t, NULL); }
}
#define REAL(name) static __typeof__ (name)* real; if (! real) real = (__typeof__ (name)*) dlsym (RTLD_NEXT, #name)
int stat (const char* p, struct stat* s) { REAL (stat); look (p); return real (p, s); }
int stat64 (const char* p, struct stat64* s) { REAL (stat64); look (p); return real (p, s); }
int lstat (const char* p, struct stat* s) { REAL (lstat); look (p); return real (p, s); }
int lstat64 (const char* p, struct stat64* s) { REAL (lstat64); look (p); return real (p, s); }
int fstatat (int d, const char* p, struct stat* s, int f) { REAL (fstatat); look (p); return real (d, p, s, f); }
int fstatat64 (int d, const char* p, struct stat64* s, int f) { REAL (fstatat64); look (p); return real (d, p, s, f); }
int statx (int d, const char* p, int f, unsigned m, struct statx* s) { REAL (statx); look (p); return real (d, p, f, m, s); }
int access (const char* p, int m) { REAL (access); look (p); return real (p, m); }
DIR* opendir (const char* p) { REAL (opendir); look (p); return real (p); }
int open (const char* p, int f, ...) { REAL (open); va_list a; va_start (a, f); mode_t m = (mode_t) va_arg (a, int); va_end (a); dead (p); return real (p, f, m); }
int open64 (const char* p, int f, ...) { REAL (open64); va_list a; va_start (a, f); mode_t m = (mode_t) va_arg (a, int); va_end (a); dead (p); return real (p, f, m); }
C
gcc -shared -fPIC -O1 -o "$OUT/looks.so" "$OUT/looks.c" -ldl || exit 2
run() { # <name> <app>
    local code; LYNX_NEEDS_FFMPEG=1 LYNX_LOOKS="$OUT/$1-looks.txt" timeout -k 5 "${3:-900}" env LD_PRELOAD="${4-$OUT/looks.so}" "$2" --round193cfilmtest "$OUT/$1.txt" "$OUT/work-$1" > "$OUT/$1.log" 2>&1; code=$?
    echo "$code $(date +%s%N) $(stat -c %.Y "$OUT/$1.txt" 2>/dev/null || echo 0)" | awk '{printf "%d %.0f\n", $1, $2 / 1e6 - $3 * 1000}' > "$OUT/$1-end.txt" # the exit code; ms from the report to the end of the process
    echo "$1: exit $code, ended $(cut -d' ' -f2 "$OUT/$1-end.txt") ms after its report"
    [[ ! -f "$OUT/$1.txt" ]] || sed -i 's/\r$//' "$OUT/$1.txt" # (after the time above: this writes the file again)
    sed "s/^/$1 | /" "$OUT/$1.txt"; echo "$1 | looks at the disk (gone = 8 s open; back = missing, then copied): "; cut -d" " -f1,2 "$OUT/$1-looks.txt" 2> /dev/null | sort | uniq -c
}
export LYNX_TEST_MODE=1; run head "$APP"
# K6 to K8: LYNX ends with looks that never do; ten times, since a crash at the end comes only now and then
for ((i = 1; i <= ${FILM193C_TIMES:-10}; ++i)); do
    LYNX_DEAD_DRIVE=$(( i == 1 ? 1 : 2 )) run "head-dead-$i" "$APP" 300 > "$OUT/head-dead-$i.out"; [[ $i == 1 ]] && cat "$OUT/head-dead-$i.out"
    read -r code ms < "$OUT/head-dead-$i-end.txt"; echo "dead drive $i: exit $code, ended $ms ms after its report, $(grep -c '^FAIL' "$OUT/head-dead-$i.txt") FAIL"
    [[ $code == 0 && $ms -lt 4000 ]] && grep -q '^round193cfilm=OK$' "$OUT/head-dead-$i.txt" && grep -q '^ok   K7' "$OUT/head-dead-$i.txt" || { echo "NOT GREEN: head-dead-$i"; rc=1; }
done
if [[ -n "${BASE_APP:-}" ]]; then run base "$BASE_APP" 900 ""
    for k in "K1 all of it" "K2 copied to the end" "K3 an export with half" "K3 an export with the film" "K5 "; do grep -q "^FAIL $k" "$OUT/base.txt" || { echo "NOT RED without the repair: $k"; rc=1; }; done
    run base-gone "$BASE_APP" 120; n=$(grep -c "^gone main" "$OUT/base-gone-looks.txt"); ((n > 0)) && echo "ok   red without the repair: the window looked at the gone drive $n times, 2 s each" || { echo "NOT RED without the repair: K4"; rc=1; }
    LYNX_DEAD_DRIVE=1 run base-dead "$BASE_APP" 240; read -r code ms < "$OUT/base-dead-end.txt"; [[ $code == 124 || $code == 137 ]] || { echo "NOT RED without the repair: a dead drive (exit $code)"; rc=1; }
fi
timeout 600 "$APP" --round190zcWtest "$OUT/zcw.txt" > "$OUT/zcw.log" 2>&1; echo "round190zcW: exit $?"; grep -E "FAIL|4a5a54|round190zcW" "$OUT/zcw.txt"; grep -q "^FAIL" "$OUT/zcw.txt" && rc=1
unset LYNX_TEST_MODE; run head-no-test-mode "$APP"
for x in head head-no-test-mode; do
    grep -q '^round193cfilm=OK$' "$OUT/$x.txt" || { echo "NOT GREEN: $x"; rc=1; }
    grep -q "^gone thread" "$OUT/$x-looks.txt" || { echo "the library saw no look at the gone drive: it says nothing"; rc=1; }
    grep -q "^gone main" "$OUT/$x-looks.txt" && { echo "the message thread looked at the gone drive: $x"; rc=1; }
done
rm -rf "$OUT"/work-*; exit $rc
