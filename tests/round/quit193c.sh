#!/usr/bin/env bash
# Round 193c: LYNX ends at once, without the static objects' destructors, when a look at a film on a network drive that is gone never
# comes back (Main.cpp shutdown). Nothing may be lost by that: the same start, the same save and the same close, once with a
# drive that answers (LYNX ends the usual way) and once with one that never does, have to leave the same profile and temporary
# folder behind, the audio device closed, and a next start that reports no crash. LYNX killed on purpose shows that the check would
# see one. A library in front of libc plays the drive, and writes down how LYNX ended and who looked at the drive.
# LYNX_CI_BASE = without the repair: the window's thread looks at the drive when the project opens (0.25 s a look here, else for ever).
set -uo pipefail
rc=0; bad() { echo "FAIL $*"; rc=1; }
[[ -n "${QUIT193C_LOCAL:-}" ]] || sudo apt-get install -y -qq ffmpeg openbox wmctrl xdotool > "$OUT/apt.log" 2>&1
W="$TMPDIR/quit193c"; P="$W/profile"; rm -rf "${W:?}"; mkdir -p "$W/dead drive" "$W/tmp"; export LC_ALL=C.UTF-8
cat > "$W/drive.c" <<'C'
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <execinfo.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
static pid_t lynx = 0; static int opened = 0, closed = 0;
static void say (const char* text)
{
    const char* list = getenv ("LYNX_DRIVE_LOG"); if (list == NULL) return;
    int f = (int) syscall (SYS_openat, AT_FDCWD, list, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    if (f >= 0) { if (write (f, text, strlen (text)) < 0) {} close (f); }
}
static void ended (const char* how)
{
    char line[160]; struct timespec now; if (getpid() != lynx) return;
    clock_gettime (CLOCK_BOOTTIME, &now);
    snprintf (line, sizeof line, "%d sound devices: %d opened, %d closed\n%d ended %s at %.0f\n", (int) lynx, opened, closed, (int) lynx, how, now.tv_sec * 1e3 + now.tv_nsec / 1e6); say (line);
}
__attribute__ ((constructor)) static void begin (void) { if (strcmp (program_invocation_short_name, "LYNX") == 0) lynx = getpid(); }
__attribute__ ((destructor)) static void end (void) { ended ("the usual way"); }
void _exit (int code) { ended ("at once"); syscall (SYS_exit_group, code); for (;;) {} }
void _Exit (int code) { ended ("at once"); syscall (SYS_exit_group, code); for (;;) {} }
static int dead (void) // always, or (drive193c.sh) from the moment a file is there
{
    const char* from = getenv ("LYNX_DRIVE_DEAD_FROM");
    return getenv ("LYNX_DRIVE_DEAD") != NULL || (from != NULL && syscall (SYS_faccessat, AT_FDCWD, from, F_OK) == 0);
}
// a drive that is merely slow: its first answer takes LYNX_DRIVE_WAKE ms (a disk spinning up), counted from the first look at it once
// the file LYNX_DRIVE_WAKE_FROM is there (none: from the start); then it is awake
static long long clockMs (void) { struct timespec now; clock_gettime (CLOCK_BOOTTIME, &now); return now.tv_sec * 1000ll + now.tv_nsec / 1000000; }
static int asleep (void)
{
    static long long awake = 0; const char *ms = getenv ("LYNX_DRIVE_WAKE"), *from = getenv ("LYNX_DRIVE_WAKE_FROM"); long long none = 0;
    if (ms == NULL || (from != NULL && __atomic_load_n (&awake, __ATOMIC_SEQ_CST) == 0 && syscall (SYS_faccessat, AT_FDCWD, from, F_OK) != 0)) return 0;
    __atomic_compare_exchange_n (&awake, &none, clockMs() + atoll (ms), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return clockMs() < __atomic_load_n (&awake, __ATOMIC_SEQ_CST);
}
static void nap (void) { struct timespec t = { 0, 10000000 }; nanosleep (&t, NULL); }
static void look (const char* path)
{
    if (path == NULL || strstr (path, "dead drive") == NULL || getpid() != lynx) return;
    if (syscall (SYS_gettid) == lynx)
    {
        void* at[24]; char line[1024]; int n = backtrace (at, 24), used = snprintf (line, sizeof line, "%d main thread%s:", (int) lynx, dead() || asleep() ? " waits" : "");
        for (int i = 2; i < n && used < 900; ++i)
        {
            Dl_info info; if (dladdr (at[i], &info) && info.dli_fname && strstr (info.dli_fname, "/LYNX")) used += snprintf (line + used, sizeof line - (size_t) used, " LYNX+0x%lx", (long) ((char*) at[i] - (char*) info.dli_fbase));
        }
        snprintf (line + used, sizeof line - (size_t) used, "\n"); say (line);
        if (dead()) { struct timespec t = { 0, 250000000 }; nanosleep (&t, NULL); } // (not for ever: all such places are seen in one run)
        if (asleep()) { long long t = clockMs(); while (asleep()) nap(); snprintf (line, sizeof line, "%d window stood still for %lld ms\n", (int) lynx, clockMs() - t); say (line); }
        return;
    }
    char name[32] = "", line[96]; const char* only = getenv ("LYNX_DRIVE_DEAD_FOR"); // (one kind of thread alone: drive193c.sh)
    pthread_getname_np (pthread_self(), name, sizeof name); snprintf (line, sizeof line, "%d a thread aside: %s\n", (int) lynx, name); say (line);
    if (only != NULL && strcmp (only, name) == 0) for (;;) pause();
    while (dead() || asleep()) nap(); // (for good, or until drive193c.sh takes the file away: the drive is back)
    if (getenv ("LYNX_DRIVE_SLOW")) { long ms = atol (getenv ("LYNX_DRIVE_SLOW")); struct timespec t = { ms / 1000, ms % 1000 * 1000000 }; nanosleep (&t, NULL); }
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
// the drive dies in the middle of the project being written to it: at the flush, or at the rename that puts it in place
static void dies (const char* at, const char* path)
{
    const char *when = getenv ("LYNX_DRIVE_DIES_AT"), *from = getenv ("LYNX_DRIVE_DEAD_FROM"); char line[64]; int f;
    if (when == NULL || from == NULL || strcmp (when, at) != 0 || path == NULL || strstr (path, "dead drive/project") == NULL || getpid() != lynx) return;
    f = (int) syscall (SYS_openat, AT_FDCWD, from, O_WRONLY | O_CREAT | O_CLOEXEC, 0644); if (f >= 0) close (f);
    snprintf (line, sizeof line, "%d the drive died at the %s\n", (int) lynx, at); say (line); look (path);
}
int fsync (int f) { REAL (fsync); char link[40], path[1024]; ssize_t n; snprintf (link, sizeof link, "/proc/self/fd/%d", f); n = readlink (link, path, sizeof path - 1); path[n < 0 ? 0 : n] = 0; dies ("flush", path); return real (f); }
int rename (const char* a, const char* b) { REAL (rename); dies ("rename", b); return real (a, b); }
DIR* opendir (const char* p) { REAL (opendir); look (p); return real (p); }
int open (const char* p, int f, ...) { REAL (open); va_list a; va_start (a, f); mode_t m = (mode_t) va_arg (a, int); va_end (a); look (p); return real (p, f, m); }
int open64 (const char* p, int f, ...) { REAL (open64); va_list a; va_start (a, f); mode_t m = (mode_t) va_arg (a, int); va_end (a); look (p); return real (p, f, m); }
int snd_pcm_open (void** pcm, const char* name, int stream, int mode) { static int (*real) (void**, const char*, int, int); if (! real) *(void**) &real = dlsym (RTLD_NEXT, "snd_pcm_open"); int r = real (pcm, name, stream, mode); if (r >= 0) __atomic_add_fetch (&opened, 1, __ATOMIC_SEQ_CST); return r; }
int snd_pcm_close (void* pcm) { static int (*real) (void*); if (! real) *(void**) &real = dlsym (RTLD_NEXT, "snd_pcm_close"); __atomic_add_fetch (&closed, 1, __ATOMIC_SEQ_CST); return real (pcm); }
C
gcc -shared -fPIC -O1 -w -o "$W/drive.so" "$W/drive.c" -ldl -lpthread || exit 2
ffmpeg -v error -nostdin -y -f lavfi -i color=c=gray:s=320x180:r=25:d=8 -f lavfi -i sine=frequency=440:sample_rate=48000:duration=8 -pix_fmt yuv420p -shortest "$W/dead drive/film.mp4" || exit 2
printf 'pcm.!default { type null }\nctl.!default { type null }\n' > "$W/sound.conf" # (a sound device that is always there)
for ((i = 1; i < 20; ++i)); do mkdir -p "$W/dead drive/scene $i"; cp "$W/dead drive/film.mp4" "$W/dead drive/scene $i/film $i.mp4"; done # (20 films in 20 folders)
python3 - "resources/demos/LYNX Demo - Sunrise.lynx" "$W/song-0.lynx" "$W/dead drive/film.mp4" <<'P'
import json, sys
song = json.load (open (sys.argv[1], encoding="utf-8"))
song["video"] = {"rate": "25", "startTimecode": 0.0, "rateFromVideo": True, "timecodeRuler": True, "burnIn": False,
                 "tracks": [{"name": "Film", "clips": [{"path": sys.argv[3] if i == 0 else sys.argv[3].replace ("film.mp4", f"scene {i}/film {i}.mp4"),
                                                        "start": 8.0 * i, "offset": 0.0, "length": 8.0, "duration": 8.0} for i in range (20)]}]}
json.dump (song, open (sys.argv[2], "w", encoding="utf-8"))
P
clock() { awk '{printf "%d", $1 * 1000}' /proc/uptime; } # (ms; the date may jump)
wins() { for w in $(wmctrl -l 2> /dev/null | awk '{print $1}'); do xdotool getwindowname "$w"; done | sort; }
session() { # <name> <app> <close|kill> <env...> -- <arguments>: one start to its end; the profile afterwards in $W/after-<name>
    local name="$1" app="$2" how="$3" p t code i; shift 3; local -a vars=(); while [[ "$1" != -- ]]; do vars+=("$1"); shift; done; shift
    rm -rf "${W:?}/tmp"; mkdir -p "$W/tmp"; : > "$OUT/$name-drive.txt"
    env TMPDIR="$W/tmp" LYNX_PROFILE_DIR="$P" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TRACE_STARTUP=1 ALSA_CONFIG_PATH="$W/sound.conf" LYNX_DRIVE_LOG="$OUT/$name-drive.txt" LD_PRELOAD="$W/drive.so" "${vars[@]}" "$app" "$@" > "$OUT/$name.log" 2>&1 & p=$!
    for ((i = 0; i < 120; ++i)); do grep -qs 'start-up finished' "$(find "$P" -name "session-$p.txt" 2> /dev/null | head -n 1)" /dev/null && break; kill -0 "$p" 2> /dev/null || break; sleep 1; done
    sleep "${SETTLE:-8}"; wins > "$OUT/$name-windows.txt"
    [[ -z "${BEFORE:-}" ]] || "$BEFORE" "$p" # (drive193c.sh: what is done in LYNX before that)
    if [[ -n "${SAVE:-}" ]]; then # saved while the drive is silent, as a person does it
        for w in $(wmctrl -lp | awk -v p="$p" '$3 == p {print $1}'); do wmctrl -i -a "$w"; done; sleep 1; xdotool key --clearmodifiers ctrl+s; sleep 3; cp "$W/song.lynx" "$OUT/$name-saved.lynx"
    fi
    if [[ "$how" == kill ]]; then kill -9 "$p"; wait "$p" 2> /dev/null; echo "$name: started in $i s, killed"
    else
        [[ -z "${WELCOME:-}" ]] || { for w in $(wmctrl -lp | awk -v p="$p" '$3 == p {print $1}'); do wmctrl -i -a "$w"; done; sleep 1; xdotool key Escape; } # (the window of the first start)
        sleep 1; touch "$W/closing"; t=$(clock); echo "$t" > "$OUT/$name-closed.txt"
        for ((i = 0; i < 300; ++i)); do ((i % 50 == 0)) && for w in $(wmctrl -lp | awk -v p="$p" '$3 == p {print $1}'); do wmctrl -i -c "$w"; done; kill -0 "$p" 2> /dev/null || break; sleep 0.1; done
        if kill -0 "$p" 2> /dev/null; then kill -9 "$p"; wait "$p" 2> /dev/null; code=hangs; else wait "$p"; code=$?; fi
        sed -i -n "s/^$p //p" "$OUT/$name-drive.txt" # (LYNX's helper processes are LYNX too)
        echo "$name: exit $code, $(($(clock) - t)) ms after the close; $(grep -c '^main' "$OUT/$name-drive.txt") looks at the drive by the window's thread, $(grep -c '^a thread' "$OUT/$name-drive.txt") aside; $(grep '^sound' "$OUT/$name-drive.txt" | tail -n 1); $(grep '^ended' "$OUT/$name-drive.txt" | tail -n 1)"
        echo "$code" > "$OUT/$name-exit.txt"
    fi
    [[ "$how" == kill ]] || (cd "$P" && find . -type f -newer "$W/closing" ! -name startup.log | sort) > "$OUT/$name-late.txt"
    rm -rf "${W:?}/after-$name"; cp -a "$P" "$W/after-$name"; (cd "$W/tmp" && find . | sort) > "$OUT/$name-tmp.txt"
}
back() { rm -rf "${P:?}"; cp -a "$W/after-$1" "$P"; }
times() { # a folder's files with dates, clock times, process numbers and measured milliseconds taken out
    rm -rf "${2:?}"; mkdir -p "$2"; (cd "$1" && find . -type f ! -name audio-glitches.log | sort) | while IFS= read -r f; do mkdir -p "$2/$(dirname "$f")"
        if [[ "$f" == *startup.log ]]; then sed -E 's/^.* MB  //; s/[0-9]+([.,][0-9]+)?//g' "$1/$f" > "$2/$f"
        elif [[ "$f" == *load.log ]]; then sed -E 's/[0-9]+([.,][0-9]+)?//g; s/ +/ /g; s/: (am|pm)//' "$1/$f" | sort > "$2/$f" # (how long loading took, the slowest first)
        elif [[ "$f" == *main-window.txt ]]; then # (maximised; the place to go back to counts the frame in or not: two usual ends differ by it too)
            sed -E 's/^fs -?[0-9]+ -?[0-9]+ /fs <place> /' "$1/$f" > "$2/$f"
        elif grep -qI . "$1/$f"; then sed -E 's/[0-9]{4}-[0-9]{2}-[0-9]{2} at [0-9]{2}h[0-9]{2}/<time>/g; s/[0-9]{4}-[0-9]{2}-[0-9]{2}([T _][0-9]{2}[:h-][0-9]{2}([:-][0-9]{2}([.,][0-9]+)?)?([+-][0-9:]+|Z)?)?/<time>/g; s/\b[0-9]{2}:[0-9]{2}:[0-9]{2}\b/<time>/g; s/\b1[0-9]{9}([0-9]{3})?\b/<time>/g' "$1/$f" > "$2/$f"
        else cp "$1/$f" "$2/$f"; fi
        case "$f" in *[0-9]h[0-9]*) mv "$2/$f" "$2/$(sed -E 's/[0-9]{4}-[0-9]{2}-[0-9]{2} at [0-9]{2}h[0-9]{2}/<time>/' <<< "$f")";; esac; done; } # (a backup's name)
crashed() { [[ $(find "$1" -type f 2> /dev/null | wc -l) -ge 5 ]] || { echo "no profile at all"; return; }; find "$1" \( -name 'crash-history.log' -o -name 'session-*' -o -name 'hang 20*' -o -name 'crash 20*' \) | sed "s|^$1/||"; grep -rsl "closed unexpectedly" "$1" | sed "s|^$1/||; s|\$| (its notice)|"; }

WELCOME=1 session seed "$APP" close -- # (the first start of a profile, with what it asks once)
echo "windows of the first start:"; cat "$OUT/seed-windows.txt"
[[ "$(cat "$OUT/seed-exit.txt")" == 0 && -s "$OUT/seed-windows.txt" && -d "$W/after-seed" ]] || { echo "FAIL LYNX did not start here: nothing is measured"; tail -n 5 "$OUT/seed.log"; exit 1; }
both() { # <prefix> <app>
    cp "$W/song-0.lynx" "$W/song.lynx"; back seed; SAVE=1 session "$1usual" "$2" close -- "$W/song.lynx"
    [[ -n "$1" ]] || { cp "$W/song-0.lynx" "$W/song.lynx"; back seed; SAVE=1 session usual-again "$2" close -- "$W/song.lynx"; } # (what differs between two usual ends)
    cp "$W/song-0.lynx" "$W/song.lynx"; back seed; SAVE=1 session "$1dead" "$2" close LYNX_DRIVE_DEAD=1 -- "$W/song.lynx"; }
opened() { awk '/startup file opened/ {for (i = 1; i < NF; ++i) if ($i ~ /^\+/) {v = $i $(i + 1); gsub (/[^0-9.]/, "", v); print v; exit}}' "$(find "$W/after-$1" -name startup.log | head -n 1)"; } # ms
ends() { # <prefix> <app>: ten ends on the dead drive, for the numbers
    local i n code; for i in 1 2 3 4 5 6 7 8 9 10; do n="$1end-$i"; cp "$W/song-0.lynx" "$W/song.lynx"; back seed; SETTLE=3 session "$n" "$2" close LYNX_DRIVE_DEAD=1 -- "$W/song.lynx" > "$OUT/$n-line.txt" 2>&1
        echo "TABLE $n: opening $(opened "$n") ms, looks by the window's thread $(grep -c '^main' "$OUT/$n-drive.txt"), $(grep -o 'exit .* after the close' "$OUT/$n-line.txt"), $(grep '^ended' "$OUT/$n-drive.txt" | tail -n 1), crash notes $(find "$W/after-$n" -name 'crash 20*' | wc -l), hang reports $(find "$W/after-$n" -name 'hang 20*' | wc -l)"; done; }
both "" "$APP"
# the project saved while the drive is silent: every film's path as it was, and the same file as with a drive that answers
python3 - "$W/song-0.lynx" "$OUT/usual-saved.lynx" "$OUT/dead-saved.lynx" <<'P' || rc=1
import json, sys
first, usual, dead = (json.load (open (p, encoding="utf-8")) for p in sys.argv[1:4])
films = lambda s: [(c["path"], c["start"], c["length"]) for t in s.get ("video", {}).get ("tracks", []) for c in t["clips"]]
ok = lambda good, text: print (("ok   " if good else "FAIL ") + text) or good
a = ok (dead.get ("savedBy") != first.get ("savedBy"), f"the project was saved with the drive silent (savedBy {first.get ('savedBy')} -> {dead.get ('savedBy')})")
b = ok (len (films (first)) == 20 and films (dead) == films (first), f"all {len (films (dead))} films are in the saved file where they were")
c = ok (films (usual) == films (first) and {k for k in usual if usual[k] != dead.get (k)} | (dead.keys() - usual.keys()) <= {"info", "projectId"}, "the file is the one a drive that answers gives")
sys.exit (not (a and b and c))
P
# Today an opening looks twice (the loader, then the Missing files window), 0.4 s each at most: 814 to 820 ms on GitHub. The bound is
# those two looks and their overhead, not a loose one: a third look is red. 0.1.37 brings one look per opening: then 600 here.
u="$(opened usual)"; d="$(opened dead)"; awk -v u="$u" -v d="$d" 'BEGIN {exit ! (u > 0 && d > 0 && d < 1000)}' && echo "ok   20 films on the dead drive hold the opening up by two looks, not more: $u ms with a drive that answers, $d ms without" || bad "opening with 20 films: $u ms with a drive that answers, $d ms without"
grep -q '^ended the usual way' "$OUT/usual-drive.txt" || bad "with a drive that answers LYNX did not end the usual way: nothing to compare with"
grep -q '^ended at once' "$OUT/dead-drive.txt" || bad "with the dead drive LYNX did not take the short end"
for x in usual dead; do
    [[ "$(cat "$OUT/$x-exit.txt")" == 0 ]] || bad "$x: exit $(cat "$OUT/$x-exit.txt")"
    grep -q '^a thread' "$OUT/$x-drive.txt" || bad "$x: nobody looked at the drive, so this says nothing"
    grep -q '^main' "$OUT/$x-drive.txt" && { bad "$x: the window's thread looked at the drive"; grep '^main' "$OUT/$x-drive.txt" | sort | uniq -c | head -n 20; }
    awk '/^sound devices/ {n = $3; c = $5} END {exit ! (n > 0 && n == c)}' "$OUT/$x-drive.txt" || bad "$x: a sound device was not opened, or stayed open"
    left="$(crashed "$W/after-$x")"; [[ -z "$left" ]] && echo "ok   $x: no session, crash or hang file left" || bad "$x: left behind: $left"
    grep -o 'quit: .*' "$(find "$W/after-$x" -name startup.log | head -n 1)" | tr '\n' ';' | sed "s/^/$x: /"; echo
done
times "$W/after-usual" "$W/plain-usual"; times "$W/after-usual-again" "$W/plain-usual-again"
diff -r "$W/plain-usual" "$W/plain-usual-again" > "$OUT/usual-diff.txt" && echo "ok   (control) two usual ends leave the same profile, but for times" || { echo "note two usual ends differ too:"; head -c 1500 "$OUT/usual-diff.txt"; }
times "$W/after-dead" "$W/plain-dead"
# (the quick end's own line: the engine closed while a read on the silent drive was still out, which it leaves to end by
# itself; the usual end has no such read. Said here, then taken out of the comparison)
if grep -q 'quit:   engine: closed, its readers left' "$(find "$W/plain-dead" -name startup.log | head -n 1)" 2> /dev/null; then
    echo "note the quick end's startup.log says: quit:   engine: closed, its readers left"
    find "$W/plain-dead" -name startup.log -exec sed -i '/quit:   engine: closed, its readers left/d' {} +
fi
if diff -r "$W/plain-usual" "$W/plain-dead" > "$OUT/profile-diff.txt"; then echo "ok   the profile is the same after both ends, but for times ($(find "$W/after-dead" -type f | wc -l) files)"; else bad "the profile differs:"; head -c 3000 "$OUT/profile-diff.txt"; fi
diff -rq "$W/after-usual" "$W/after-dead" | sed 's/^/differs only in times, or above: /'
diff "$OUT/usual-tmp.txt" "$OUT/dead-tmp.txt" && echo "ok   the temporary folder is the same ($(($(wc -l < "$OUT/dead-tmp.txt") - 1)) left)" || bad "the temporary folder differs"
cat "$OUT/dead-late.txt"; [[ $(wc -l < "$OUT/dead-late.txt") -ge 3 ]] && diff "$OUT/usual-late.txt" "$OUT/dead-late.txt" && echo "ok   these files were written after the click that closed LYNX, the same ones with both ends" || bad "what LYNX writes while it ends differs"
diff -rq "$W/after-seed" "$W/after-dead" | sed 's/^/changed by the session: /'
for x in usual dead; do
    back "$x"; session "next-$x" "$APP" close --
    left="$(crashed "$W/after-next-$x")"; [[ -z "$left" ]] && echo "ok   the start after \"$x\" reports no crash" || bad "the start after \"$x\": $left"
    back "$x"; session "next-test-$x" "$APP" close LYNX_TEST_MODE=1 --; left="$(crashed "$W/after-next-test-$x")"; [[ -z "$left" ]] || bad "the start after \"$x\" in test mode: $left"
done
[[ -s "$OUT/next-dead-windows.txt" ]] && diff "$OUT/next-usual-windows.txt" "$OUT/next-dead-windows.txt" && echo "ok   the next start has the same windows" || bad "the next start has other windows"
# this check sees a crash: LYNX killed, and the start after it
back seed; session killed "$APP" kill -- "$W/song.lynx"; session next-test-killed "$APP" close LYNX_TEST_MODE=1 --
left="$(crashed "$W/after-next-test-killed")"; grep -q "its notice" <<< "$left" && echo "ok   (control) the start after a kill reports it: $(tr '\n' ' ' <<< "$left")" || bad "(control) the start after a kill reports nothing: this check would not see a crash"
[[ -n "${QUIT193C_LOCAL:-}" ]] || { ends "" "$APP"; for i in 1 2 3 4 5 6 7 8 9 10; do [[ "$(cat "$OUT/end-$i-exit.txt")" == 0 ]] && grep -q '^ended at once' "$OUT/end-$i-drive.txt" && [[ -z "$(crashed "$W/after-end-$i")" && -z "$(find "$W/after-end-$i" -name 'crash 20*')" ]] || bad "end $i on the dead drive"; done; }
if [[ -n "${BASE_APP:-}" ]]; then
    both base- "$BASE_APP"
    n=$(grep -c '^main' "$OUT/base-dead-drive.txt"); ((n > 0)) && echo "ok   red without the repair: the window's thread waited $n times for the drive" || bad "NOT RED without the repair"; ends base- "$BASE_APP"
fi
cp "$(find "$W/after-dead" -name startup.log | head -n 1)" "$OUT/dead-startup.log"; [[ -n "${QUIT193C_LOCAL:-}" ]] || rm -rf "${W:?}"; exit $rc
