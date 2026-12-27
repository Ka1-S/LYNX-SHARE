/* Loaded with LD_PRELOAD into LYNX --perfgen by scripts/perf-gate.sh (round 192d; Linux). Counts what a save asks of the disk: the
   write and sync calls on files in the folders of LYNX_SAVE_IO (separated by ':'), and the time the sync calls took. The gate times
   saving in a folder in memory, where a sync costs nothing, so one more of them shows here only. Calls inside libc (fwrite) are not
   seen; ProjectFile::save writes with write(). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <time.h>
#include <unistd.h>

static atomic_llong writes, syncs, syncUs;

/* {write calls, sync calls, microseconds in the sync calls} since the program started */
void lynx_save_io (long long* out)
{
    out[0] = atomic_load (&writes), out[1] = atomic_load (&syncs), out[2] = atomic_load (&syncUs);
}

static int inFolders (const char* path)
{
    const char* f = getenv ("LYNX_SAVE_IO");
    while (f != NULL && *f != 0)
    {
        const size_t n = strcspn (f, ":");
        if (n > 0 && strncmp (path, f, n) == 0 && (path[n] == 0 || path[n] == '/'))
            return 1;
        f += n + (f[n] == ':');
    }
    return 0;
}

static int counted (int fd)
{
    char link[64], path[4096];
    snprintf (link, sizeof link, "/proc/self/fd/%d", fd);
    const ssize_t n = readlink (link, path, sizeof path - 1);
    if (n <= 0)
        return 0;
    path[n] = 0;
    return inFolders (path);
}

static long long now (void)
{
    struct timespec t;
    clock_gettime (CLOCK_MONOTONIC, &t);
    return (long long) t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

#define REAL(name) __typeof__ (&name) real = (__typeof__ (&name)) dlsym (RTLD_NEXT, #name)
#define SYNC(name, declared, passed, fd)                                                                               \
    int name declared                                                                                                  \
    {                                                                                                                  \
        REAL (name);                                                                                                   \
        const int c = counted (fd);                                                                                    \
        const long long from = now();                                                                                  \
        const int r = real passed;                                                                                     \
        if (c)                                                                                                         \
            atomic_fetch_add (&syncs, 1), atomic_fetch_add (&syncUs, now() - from);                                    \
        return r;                                                                                                      \
    }
#define WRITE(name, declared, passed, fd)                                                                              \
    ssize_t name declared                                                                                              \
    {                                                                                                                  \
        REAL (name);                                                                                                   \
        if (counted (fd))                                                                                              \
            atomic_fetch_add (&writes, 1);                                                                             \
        return real passed;                                                                                            \
    }

SYNC (fsync, (int fd), (fd), fd)
SYNC (fdatasync, (int fd), (fd), fd)
SYNC (syncfs, (int fd), (fd), fd)
SYNC (sync_file_range, (int fd, off64_t at, off64_t n, unsigned int flags), (fd, at, n, flags), fd)
WRITE (write, (int fd, const void* data, size_t n), (fd, data, n), fd)
WRITE (writev, (int fd, const struct iovec* v, int n), (fd, v, n), fd)
WRITE (pwrite, (int fd, const void* data, size_t n, off_t at), (fd, data, n, at), fd)
WRITE (pwrite64, (int fd, const void* data, size_t n, off64_t at), (fd, data, n, at), fd)

void sync (void) /* (all disks: a save's too) */
{
    REAL (sync);
    const long long from = now();
    real();
    atomic_fetch_add (&syncs, 1), atomic_fetch_add (&syncUs, now() - from);
}

/* (a file opened with O_SYNC or O_DSYNC waits for the disk at every write) */
#define OPEN(name)                                                                                                     \
    int name (const char* path, int flags, ...)                                                                        \
    {                                                                                                                  \
        REAL (name);                                                                                                   \
        va_list more;                                                                                                  \
        va_start (more, flags);                                                                                        \
        const mode_t mode = (flags & (O_CREAT | O_TMPFILE)) != 0 ? va_arg (more, mode_t) : 0;                          \
        va_end (more);                                                                                                 \
        if ((flags & O_DSYNC) != 0 && inFolders (path))                                                                \
            atomic_fetch_add (&syncs, 1);                                                                              \
        return real (path, flags, mode);                                                                               \
    }
OPEN (open)
OPEN (open64)
