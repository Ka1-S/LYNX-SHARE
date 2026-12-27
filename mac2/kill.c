// Loaded into the repaired build: its swap script is ended by SIGKILL before its first line (it is started suspended, and killed)
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
// (taken back at once: a program LYNX starts, hdiutil above all, must not get this library)
__attribute__ ((constructor)) static void start (void) { unsetenv ("DYLD_INSERT_LIBRARIES"); }
static int my_spawn (pid_t* pid, const char* file, const posix_spawn_file_actions_t* f, const posix_spawnattr_t* a, char* const argv[], char* const env[])
{
    short flags = 0; int r, fd;
    if (! a || ! argv[1] || ! strstr (argv[1], "lynx-swap-update.sh")) return posix_spawn (pid, file, f, a, argv, env);
    posix_spawnattr_getflags (a, &flags);
    posix_spawnattr_setflags ((posix_spawnattr_t*) a, flags | POSIX_SPAWN_START_SUSPENDED);
    r = posix_spawn (pid, file, f, a, argv, env);
    if (r == 0) kill (*pid, SIGKILL);
    if ((fd = open (getenv ("KILL_LOG"), O_WRONLY | O_CREAT, 0644)) >= 0) { write (fd, "killed\n", 7); close (fd); }
    return r;
}
__attribute__ ((used, section ("__DATA,__interpose"))) static struct { const void* a; const void* b; } table[] = { { (const void*) my_spawn, (const void*) posix_spawn } };
