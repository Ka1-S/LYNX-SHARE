// Round 193a: a test-only LD_PRELOAD library that makes the opening of chosen files slow, so that a Soundfont's load takes
// longer than an export waited before (60 s). Every file whose path holds $LYNX_SLOWOPEN_MATCH (e.g. "/slowlib/") waits
// $LYNX_SLOWOPEN_MS milliseconds before it opens. Built by tests/round/fontwait193a.sh: cc -shared -fPIC -o slowopen.so
// slowopen193a.c -ldl. Nothing of LYNX changes: the same library slows 0.1.35.1, the rollup and the repair alike.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void slow (const char* path)
{
    const char* match = getenv ("LYNX_SLOWOPEN_MATCH");
    const char* ms = getenv ("LYNX_SLOWOPEN_MS");
    if (path == NULL || match == NULL || *match == 0 || ms == NULL || strstr (path, match) == NULL)
        return;
    const long n = atol (ms);
    struct timespec t = { n / 1000, (n % 1000) * 1000000L };
    while (nanosleep (&t, &t) != 0) {}
}

#define FORWARD_OPEN(name)                                                                  \
    int name (const char* path, int flags, ...)                                             \
    {                                                                                       \
        static int (*real) (const char*, int, ...) = NULL;                                  \
        if (real == NULL) real = (int (*) (const char*, int, ...)) dlsym (RTLD_NEXT, #name); \
        mode_t mode = 0;                                                                    \
        if (flags & (O_CREAT | O_TMPFILE)) { va_list a; va_start (a, flags); mode = va_arg (a, mode_t); va_end (a); } \
        slow (path);                                                                        \
        return real (path, flags, mode);                                                    \
    }
FORWARD_OPEN (open)
FORWARD_OPEN (open64)

#define FORWARD_OPENAT(name)                                                                \
    int name (int dir, const char* path, int flags, ...)                                    \
    {                                                                                       \
        static int (*real) (int, const char*, int, ...) = NULL;                             \
        if (real == NULL) real = (int (*) (int, const char*, int, ...)) dlsym (RTLD_NEXT, #name); \
        mode_t mode = 0;                                                                    \
        if (flags & (O_CREAT | O_TMPFILE)) { va_list a; va_start (a, flags); mode = va_arg (a, mode_t); va_end (a); } \
        slow (path);                                                                        \
        return real (dir, path, flags, mode);                                               \
    }
FORWARD_OPENAT (openat)
FORWARD_OPENAT (openat64)

#define FORWARD_FOPEN(name)                                                                 \
    FILE* name (const char* path, const char* mode)                                         \
    {                                                                                       \
        static FILE* (*real) (const char*, const char*) = NULL;                             \
        if (real == NULL) real = (FILE* (*) (const char*, const char*)) dlsym (RTLD_NEXT, #name); \
        slow (path);                                                                        \
        return real (path, mode);                                                           \
    }
FORWARD_FOPEN (fopen)
FORWARD_FOPEN (fopen64)
