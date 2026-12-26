/* Round 192b: a slow disk for one thread and one part of the file system (Linux, LD_PRELOAD).
   Every file call the MAIN thread makes on a path that contains one of LYNX_SLOWDISK's words (separated by ':') is counted and
   takes LYNX_SLOWDISK_MS longer. LYNX --slowdisk192b reads the count (lynx_slowdisk_calls) around each menu it opens: a menu
   that never waits for a disk makes none. LYNX_SLOWDISK_LOG=1 names each call on stderr.
   LYNX_SLOWSYNC_MS: every fsync / fdatasync, of any file and any thread, takes this much longer (a busy disk); the main
   thread's are counted (lynx_slowdisk_syncs) and named with LYNX_SLOWDISK_LOG=1. LYNX --slowwrites192b. */
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

static int calls;
int lynx_slowdisk_calls (void) { return calls; }

static void hit (const char* what, const char* path)
{
    static int ready, delay, log;
    static char words[1024];
    if (path == NULL || syscall (SYS_gettid) != getpid())
        return;
    if (! ready)
    {
        const char *w = getenv ("LYNX_SLOWDISK"), *d = getenv ("LYNX_SLOWDISK_MS");
        snprintf (words, sizeof words, "%s", w != NULL ? w : "");
        delay = d != NULL ? atoi (d) : 0;
        log = getenv ("LYNX_SLOWDISK_LOG") != NULL;
        ready = 1;
    }
    for (const char* w = words; *w;)
    {
        const size_t n = strcspn (w, ":");
        if (n > 0 && memmem (path, strlen (path), w, n) != NULL)
        {
            ++calls;
            if (log)
                fprintf (stderr, "slowdisk %s %s\n", what, path);
            if (delay > 0)
                usleep ((useconds_t) delay * 1000);
            return;
        }
        w += n + (w[n] == ':');
    }
}

#define NEXT(name) static __typeof__ (&name) next; if (next == NULL) next = (__typeof__ (&name)) dlsym (RTLD_NEXT, #name)
#define MODE int m = 0; if (flags & (O_CREAT | O_TMPFILE)) { va_list a; va_start (a, flags); m = va_arg (a, int); va_end (a); }
int open (const char* p, int flags, ...) { MODE NEXT (open); hit ("open", p); return next (p, flags, m); }
int open64 (const char* p, int flags, ...) { MODE NEXT (open64); hit ("open", p); return next (p, flags, m); }
int openat (int d, const char* p, int flags, ...) { MODE NEXT (openat); hit ("openat", p); return next (d, p, flags, m); }
int openat64 (int d, const char* p, int flags, ...) { MODE NEXT (openat64); hit ("openat", p); return next (d, p, flags, m); }
FILE* fopen (const char* p, const char* m) { NEXT (fopen); hit ("fopen", p); return next (p, m); }
FILE* fopen64 (const char* p, const char* m) { NEXT (fopen64); hit ("fopen", p); return next (p, m); }
DIR* opendir (const char* p) { NEXT (opendir); hit ("opendir", p); return next (p); }
int stat (const char* p, struct stat* s) { NEXT (stat); hit ("stat", p); return next (p, s); }
int stat64 (const char* p, struct stat64* s) { NEXT (stat64); hit ("stat", p); return next (p, s); }
int lstat (const char* p, struct stat* s) { NEXT (lstat); hit ("lstat", p); return next (p, s); }
int lstat64 (const char* p, struct stat64* s) { NEXT (lstat64); hit ("lstat", p); return next (p, s); }
int access (const char* p, int m) { NEXT (access); hit ("access", p); return next (p, m); }
int mkdir (const char* p, mode_t m) { NEXT (mkdir); hit ("mkdir", p); return next (p, m); }
int unlink (const char* p) { NEXT (unlink); hit ("unlink", p); return next (p); }
int remove (const char* p) { NEXT (remove); hit ("remove", p); return next (p); }
int rename (const char* a, const char* b) { NEXT (rename); hit ("rename", b); return next (a, b); }

static int syncs;
int lynx_slowdisk_syncs (void) { return syncs; }
static void slow_sync (int fd)
{
    const char* d = getenv ("LYNX_SLOWSYNC_MS");
    if (syscall (SYS_gettid) == getpid())
    {
        ++syncs;
        if (getenv ("LYNX_SLOWDISK_LOG") != NULL)
        {
            char link[64], path[1024];
            snprintf (link, sizeof link, "/proc/self/fd/%d", fd);
            const ssize_t n = readlink (link, path, sizeof path - 1);
            path[n > 0 ? n : 0] = 0;
            fprintf (stderr, "slowsync on the message thread: %s\n", path);
        }
    }
    if (d != NULL)
        usleep ((useconds_t) atoi (d) * 1000);
}
int fsync (int fd) { NEXT (fsync); slow_sync (fd); return next (fd); }
int fdatasync (int fd) { NEXT (fdatasync); slow_sync (fd); return next (fd); }
