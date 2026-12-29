/* Round 192b, for restart192b.py (Linux): which process changes files in LYNX's settings folder, and when. LD_PRELOAD; each open for writing, rename, unlink or
 * truncate of a path that contains $WRITES192B is a line in $WRITES192B_LOG: the time, the process, the call, the path.
 * Build: cc -shared -fPIC -O2 tests/round/writes192b.c -o writes.so -ldl */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void tell (const char* what, const char* path)
{
    const char *part = getenv ("WRITES192B"), *to = getenv ("WRITES192B_LOG");
    static int (*real) (const char*, int, ...);
    char line[1200];
    struct timespec t;
    int fd, n;
    if (part == NULL || to == NULL || path == NULL || strstr (path, part) == NULL) return;
    if (real == NULL) real = (int (*) (const char*, int, ...)) dlsym (RTLD_NEXT, "open");
    clock_gettime (CLOCK_REALTIME, &t);
    n = snprintf (line, sizeof line, "%ld.%03ld %d %s %s\n", (long) t.tv_sec, t.tv_nsec / 1000000, (int) getpid(), what, path);
    if ((fd = real (to, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600)) >= 0)
    {
        if (write (fd, line, (size_t) n) < 0) {}
        close (fd);
    }
}
#define OPENS(name) \
int name (const char* path, int flags, ...) \
{ \
    static int (*real) (const char*, int, ...); \
    va_list a; \
    unsigned mode; \
    va_start (a, flags); mode = (flags & (O_CREAT | O_TMPFILE)) ? va_arg (a, unsigned) : 0; va_end (a); \
    if (real == NULL) real = (int (*) (const char*, int, ...)) dlsym (RTLD_NEXT, #name); \
    if (flags & (O_WRONLY | O_RDWR | O_CREAT | O_TRUNC)) tell ("open", path); \
    return real (path, flags, mode); \
}
OPENS (open)
OPENS (open64)
#define FOPENS(name) \
FILE* name (const char* path, const char* mode) \
{ \
    static FILE* (*real) (const char*, const char*); \
    if (real == NULL) real = (FILE* (*) (const char*, const char*)) dlsym (RTLD_NEXT, #name); \
    if (strpbrk (mode, "wa+") != NULL) tell ("fopen", path); \
    return real (path, mode); \
}
FOPENS (fopen)
FOPENS (fopen64)
#define ONE(name, type) \
int name (const char* path) \
{ \
    static int (*real) (const char*); \
    if (real == NULL) real = (int (*) (const char*)) dlsym (RTLD_NEXT, #name); \
    tell (#name, path); \
    return real (path); \
}
ONE (unlink, int)
ONE (remove, int)
int rename (const char* from, const char* to)
{
    static int (*real) (const char*, const char*);
    if (real == NULL) real = (int (*) (const char*, const char*)) dlsym (RTLD_NEXT, "rename");
    tell ("rename", to);
    return real (from, to);
}
