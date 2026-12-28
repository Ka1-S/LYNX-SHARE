/* Round 192b, for backups192b.py (Linux): a disk that takes its time over one file. The first fsync of a file whose name contains
   $SLOW192B sleeps $SLOW192B_S seconds; every other write goes as usual. Build: cc -shared -fPIC -O2 tests/round/fsync192b.c -o slow.so -ldl */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static atomic_int done;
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
        if (strstr (path, part) != NULL && atomic_exchange (&done, 1) == 0)
        {
            fprintf (stderr, "slow192b: %s\n", path);
            sleep ((unsigned) atoi (getenv ("SLOW192B_S")));
        }
    }
    return real (fd);
}
