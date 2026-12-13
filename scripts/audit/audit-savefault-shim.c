// Round 190wy (audit 0.1.35 W6, lane J): an LD_PRELOAD fault injector for LYNX's save path (no rebuild needed).
// Built by audit-savefault.py: cc -shared -fPIC -O1 -o shim.so audit-savefault-shim.c -ldl
// Only file descriptors / paths that contain SHIM_MATCH (a folder) are touched; everything else passes through.
//   SHIM_KILL_AT=<n>        SIGKILL the process when the n-th byte would be written to a matching file (a power cut mid-write)
//   SHIM_KILL_PHASE=<name>  SIGKILL at: fsync-before | fsync-after | rename-before | rename-after | open-<k> (the k-th open
//                           of a matching path for writing) | read-<k> (the k-th open of a matching path for reading)
//   SHIM_ENOSPC_AT=<n>      writes to matching files fail with ENOSPC once n bytes were written (a short write first)
//   SHIM_FSYNC_EIO=1        fsync of a matching file fails with EIO
//   SHIM_LOG=<file>         appends one line per matching call (phase, path, bytes so far)
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static ssize_t (*real_write) (int, const void*, size_t);
static int (*real_fsync) (int);
static int (*real_rename) (const char*, const char*);
static int (*real_open) (const char*, int, ...);
static int (*real_open64) (const char*, int, ...);
static const char* match;
static long long killAt = -1, enospcAt = -1, written;
static const char* phase;
static int fsyncEio, opensW, opensR;
static int inited;

static void init (void)
{
    if (inited)
        return;
    inited = 1;
    real_write = dlsym (RTLD_NEXT, "write");
    real_fsync = dlsym (RTLD_NEXT, "fsync");
    real_rename = dlsym (RTLD_NEXT, "rename");
    real_open = dlsym (RTLD_NEXT, "open");
    real_open64 = dlsym (RTLD_NEXT, "open64");
    match = getenv ("SHIM_MATCH");
    if (getenv ("SHIM_KILL_AT"))
        killAt = atoll (getenv ("SHIM_KILL_AT"));
    if (getenv ("SHIM_ENOSPC_AT"))
        enospcAt = atoll (getenv ("SHIM_ENOSPC_AT"));
    phase = getenv ("SHIM_KILL_PHASE");
    fsyncEio = getenv ("SHIM_FSYNC_EIO") != NULL;
}

static void logLine (const char* what, const char* path)
{
    const char* f = getenv ("SHIM_LOG");
    if (! f)
        return;
    char line[4400];
    int n = snprintf (line, sizeof line, "%s %lld %s\n", what, written, path ? path : "");
    int fd = real_open (f, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd >= 0)
    {
        real_write (fd, line, (size_t) n);
        close (fd);
    }
}

static int pathMatches (const char* path) { return match && path && strstr (path, match) != NULL; }

static int fdPath (int fd, char* out, size_t size)
{
    char p[64];
    snprintf (p, sizeof p, "/proc/self/fd/%d", fd);
    ssize_t n = readlink (p, out, size - 1);
    if (n < 0)
        return 0;
    out[n] = 0;
    return 1;
}

static void die (const char* what, const char* path)
{
    logLine (what, path);
    kill (getpid(), SIGKILL);
    for (;;)
        pause();
}

static int phaseIs (const char* name) { return phase && strcmp (phase, name) == 0; }

ssize_t write (int fd, const void* data, size_t n)
{
    init();
    char path[4096];
    if (match && fd > 2 && fdPath (fd, path, sizeof path) && pathMatches (path))
    {
        if (killAt >= 0 && written + (long long) n > killAt)
        {
            // the bytes before the cut reach the file, the rest never does
            size_t part = (size_t) (killAt - written);
            if (part > 0)
                real_write (fd, data, part);
            written += (long long) part;
            die ("kill-at-byte", path);
        }
        if (enospcAt >= 0)
        {
            if (written >= enospcAt)
            {
                logLine ("enospc", path);
                errno = ENOSPC;
                return -1;
            }
            if (written + (long long) n > enospcAt)
                n = (size_t) (enospcAt - written); // a short write, as a filling disk gives
        }
        ssize_t r = real_write (fd, data, n);
        if (r > 0)
            written += r;
        return r;
    }
    return real_write (fd, data, n);
}

int fsync (int fd)
{
    init();
    char path[4096];
    if (match && fdPath (fd, path, sizeof path) && pathMatches (path))
    {
        if (phaseIs ("fsync-before"))
            die ("kill-fsync-before", path);
        if (fsyncEio)
        {
            logLine ("fsync-eio", path);
            errno = EIO;
            return -1;
        }
        int r = real_fsync (fd);
        if (phaseIs ("fsync-after"))
            die ("kill-fsync-after", path);
        return r;
    }
    return real_fsync (fd);
}

int rename (const char* from, const char* to)
{
    init();
    if (pathMatches (to))
    {
        if (phaseIs ("rename-before"))
            die ("kill-rename-before", to);
        int r = real_rename (from, to);
        logLine ("rename", to);
        if (phaseIs ("rename-after"))
            die ("kill-rename-after", to);
        return r;
    }
    return real_rename (from, to);
}

static void onOpen (const char* path, int flags)
{
    if (! pathMatches (path) || ! phase)
        return;
    char name[32];
    if ((flags & (O_WRONLY | O_RDWR)) != 0)
    {
        snprintf (name, sizeof name, "open-%d", ++opensW);
        if (phaseIs (name))
            die ("kill-open-write", path);
    }
    else
    {
        snprintf (name, sizeof name, "read-%d", ++opensR);
        if (phaseIs (name))
            die ("kill-open-read", path);
    }
}

int open (const char* path, int flags, ...)
{
    init();
    mode_t mode = 0;
    if (flags & O_CREAT)
    {
        va_list ap;
        va_start (ap, flags);
        mode = (mode_t) va_arg (ap, int);
        va_end (ap);
    }
    onOpen (path, flags);
    return real_open (path, flags, mode);
}

int open64 (const char* path, int flags, ...)
{
    init();
    mode_t mode = 0;
    if (flags & O_CREAT)
    {
        va_list ap;
        va_start (ap, flags);
        mode = (mode_t) va_arg (ap, int);
        va_end (ap);
    }
    onOpen (path, flags);
    return real_open64 ? real_open64 (path, flags, mode) : real_open (path, flags, mode);
}
