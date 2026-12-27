// Loaded into the released 0.1.35 (ad hoc signed, no hardened runtime). Its library setting is taken back at once, so that no program LYNX
// starts (hdiutil!) gets it. Only the start of the swap script changes: mac2/diag runs in its place, from the same forked child.
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
__attribute__ ((constructor)) static void start (void) { unsetenv ("DYLD_INSERT_LIBRARIES"); }
static int my_execvp (const char* file, char* const argv[])
{
    if (argv[0] && argv[1] && strstr (argv[1], "lynx-swap-update.sh") && getenv ("DIAG"))
        return execv (getenv ("DIAG"), argv);
    return execvp (file, argv);
}
#ifdef __APPLE__
__attribute__ ((used, section ("__DATA,__interpose"))) static struct { const void* a; const void* b; } table[] = { { (const void*) my_execvp, (const void*) execvp } };
#endif
