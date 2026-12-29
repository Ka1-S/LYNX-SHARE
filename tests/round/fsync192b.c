/* Round 192b, for backups192b.py (Linux): a disk that takes its time over one file. The first fsync of a file whose name contains
   $SLOW192B sleeps $SLOW192B_S seconds; every other write goes as usual. With $SLOW192B_US each 16 KB written to such a file take that many
   microseconds longer (however large the pieces are that they come in): a disk that is slow but works. With $SLOW192B_CACHED=1 too the
   write is taken at once, as the system's cache does, and the fsync after it takes that time; $SLOW192B_SYNC_MS: and each fsync that
   many milliseconds more (a hard disk's head). Build: cc -shared -fPIC -O2 tests/round/fsync192b.c -o slow.so -ldl */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static atomic_int done;
static atomic_llong waiting; /* bytes the "cache" holds */
static void take (long long bytes)
{
    const char* us = getenv ("SLOW192B_US");
    const long long all = us != NULL && bytes > 0 ? (long long) atoi (us) * (bytes / 16384 + 1) : 0;
    struct timespec t = { (time_t) (all / 1000000), (long) (all % 1000000) * 1000 };
    if (all > 0) nanosleep (&t, NULL);
}
int fsync (int fd)
{
    static int (*real) (int);
    const char* part = getenv ("SLOW192B");
    char link[64], path[4096];
    ssize_t n;
    if (real == NULL) real = (int (*) (int)) dlsym (RTLD_NEXT, "fsync");
    snprintf (link, sizeof (link), "/proc/self/fd/%d", fd);
    n = part != NULL ? readlink (link, path, sizeof (path) - 1) : -1;
    if (n > 0)
    {
        path[n] = 0;
        if (strstr (path, part) != NULL)
        {
            take (atomic_exchange (&waiting, 0));
            if (getenv ("SLOW192B_SYNC_MS") != NULL) usleep (1000 * (useconds_t) atoi (getenv ("SLOW192B_SYNC_MS")));
        }
        if (strstr (path, part) != NULL && atomic_exchange (&done, 1) == 0)
        {
            fprintf (stderr, "slow192b: %s\n", path);
            sleep ((unsigned) atoi (getenv ("SLOW192B_S") != NULL ? getenv ("SLOW192B_S") : "0"));
        }
    }
    return real (fd);
}
ssize_t write (int fd, const void* data, size_t size)
{
    static ssize_t (*real) (int, const void*, size_t);
    const char *part = getenv ("SLOW192B"), *us = getenv ("SLOW192B_US");
    char link[64], path[4096];
    ssize_t n;
    if (real == NULL) real = (ssize_t (*) (int, const void*, size_t)) dlsym (RTLD_NEXT, "write");
    if (part != NULL && us != NULL && fd > 2)
    {
        snprintf (link, sizeof (link), "/proc/self/fd/%d", fd);
        n = readlink (link, path, sizeof (path) - 1);
        if (n > 0)
        {
            path[n] = 0;
            if (strstr (path, part) != NULL)
            {
                if (getenv ("SLOW192B_CACHED") != NULL) atomic_fetch_add (&waiting, (long long) size);
                else take ((long long) size);
            }
        }
    }
    return real (fd, data, size);
}
