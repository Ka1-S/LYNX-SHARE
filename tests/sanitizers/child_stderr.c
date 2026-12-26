/* Loaded with LD_PRELOAD into the app's sanitizer run only (scripts/release/asan-app.sh, round 192d; from round 191o).
   UBSan writes its reports to stderr alone, and LYNX starts its helper processes (plugin hosts, the Browser's indexer) with
   stderr closed or on /dev/null, so their reports were lost. A LYNX process whose stderr is not a file writes it to
   $LYNX_SAN_ERR.<pid>, with its command line first: a report can then be told by its process (--faulttest crashes on
   purpose). */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

__attribute__ ((constructor)) static void childStderr (void)
{
    const char* base = getenv ("LYNX_SAN_ERR");
    char exe[4096], path[4200], args[4096];
    struct stat s;
    const ssize_t n = readlink ("/proc/self/exe", exe, sizeof exe - 1);
    if (base == NULL || n < 5)
        return;
    exe[n] = 0;
    if (strcmp (exe + n - 5, "/LYNX") != 0 || (fstat (2, &s) == 0 && S_ISREG (s.st_mode)))
        return;
    snprintf (path, sizeof path, "%s.%d", base, (int) getpid());
    const int f = open (path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f >= 0 && f != 2)
    {
        dup2 (f, 2);
        close (f);
    }
    const int c = open ("/proc/self/cmdline", O_RDONLY);
    const ssize_t k = c >= 0 ? read (c, args, sizeof args - 1) : 0;
    if (c >= 0)
        close (c);
    if (k <= 0)
        return;
    for (ssize_t i = 0; i < k; ++i)
        if (args[i] == 0 || args[i] == '\n')
            args[i] = ' ';
    args[k] = 0;
    dprintf (2, "ARGS %s\n", args);
}
