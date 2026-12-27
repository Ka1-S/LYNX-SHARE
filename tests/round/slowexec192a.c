/* A slow machine for tests/round/slowreal192a.sh (round 192a2): LD_PRELOADed into LYNX, a plug-in's own process starts
 * SLOWEXEC_MS later than it was asked for (after fork, before exec: as a cold disk or a busy system does it). Nothing else changes. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static int (*real) (const char*, char* const[]);
static int ms;
__attribute__ ((constructor)) static void ready (void)
{
    const char* v = getenv ("SLOWEXEC_MS");
    real = (int (*) (const char*, char* const[])) dlsym (RTLD_NEXT, "execvp");
    ms = v != NULL ? atoi (v) : 0;
}
int execvp (const char* file, char* const argv[])
{
    if (ms > 0 && argv[0] != NULL && argv[1] != NULL && strstr (argv[1], "lynx-plugin-host") != NULL)
    {
        struct timespec t = { ms / 1000, (ms % 1000) * 1000000L };
        nanosleep (&t, NULL);
    }
    return real (file, argv);
}
