// Loaded into the released 0.1.35 (ad hoc signed, no hardened runtime): changes only how its swap script is started.
// WAY=as-is | session | orphan (a session of its own and no longer LYNX's child) | group (a group of its own)
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int my_execvp (const char* file, char* const argv[])
{
    if (argv[0] && argv[1] && strstr (argv[1], "lynx-swap-update.sh"))
    {
        const char* way = getenv ("WAY"); if (! way) way = "as-is";
        struct sigaction s; sigset_t m; char line[512]; int n, i, fd = open (getenv ("WAY_LOG"), O_WRONLY | O_CREAT | O_APPEND, 0644);
        sigprocmask (SIG_SETMASK, NULL, &m);
        n = snprintf (line, sizeof line, "way %s: pid %d parent %d group %d; ignored:", way, getpid(), getppid(), getpgrp());
        for (i = 1; i < 32; ++i) if (sigaction (i, NULL, &s) == 0 && s.sa_handler == SIG_IGN) n += snprintf (line + n, sizeof line - n, " %d", i);
        n += snprintf (line + n, sizeof line - n, "; blocked:");
        for (i = 1; i < 32; ++i) if (sigismember (&m, i)) n += snprintf (line + n, sizeof line - n, " %d", i);
        line[n++] = '\n'; write (fd, line, n); close (fd);
        if (! strcmp (way, "group")) setpgid (0, 0);
        if (! strcmp (way, "session") || ! strcmp (way, "orphan")) setsid();
        if (! strcmp (way, "orphan") && fork() > 0) _exit (0);
        unsetenv ("DYLD_INSERT_LIBRARIES");
    }
    return execvp (file, argv);
}
__attribute__ ((used, section ("__DATA,__interpose"))) static struct { const void* a; const void* b; } table[] = { { (const void*) my_execvp, (const void*) execvp } };
