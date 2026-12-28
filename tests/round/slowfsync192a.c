/* Round 192a: LD_PRELOAD for tests/round/closeslow192a.sh: a busy disk. Each fsync / fdatasync takes SLOWFSYNC_MS longer, once the file
 * SLOWFSYNC_FROM exists. gdb may attach to the process (for the stacks of one that does not end). SLOWFSYNC_LOG: one line per call: when it began, how long it took, the thread, the file. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

__attribute__ ((constructor)) static void open_to_gdb (void) { prctl (PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0); }
static double now (void) { struct timespec t; clock_gettime (CLOCK_REALTIME, &t); return (double) t.tv_sec + (double) t.tv_nsec / 1e9; }
static int slow (int fd, const char* name)
{
    int (*real) (int) = (int (*) (int)) dlsym (RTLD_NEXT, name);
    const char *ms = getenv ("SLOWFSYNC_MS"), *from = getenv ("SLOWFSYNC_FROM"), *to = getenv ("SLOWFSYNC_LOG");
    char link[64], path[512];
    ssize_t n;
    const double t = now();
    int r;
    snprintf (link, sizeof link, "/proc/self/fd/%d", fd);
    n = readlink (link, path, sizeof path - 1);
    path[n > 0 ? n : 0] = 0;
    if (ms != NULL && atoi (ms) > 0 && (from == NULL || access (from, F_OK) == 0)) usleep (1000u * (unsigned) atoi (ms));
    r = real (fd);
    if (to != NULL)
    {
        FILE* f = fopen (to, "a");
        if (f != NULL) { fprintf (f, "%.3f %.3f %s %s\n", t, now() - t, getpid() == (pid_t) syscall (SYS_gettid) ? "main" : "other", path); fclose (f); }
    }
    return r;
}
int fsync (int fd) { return slow (fd, "fsync"); }
int fdatasync (int fd) { return slow (fd, "fdatasync"); }
