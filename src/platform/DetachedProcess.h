#pragma once

// A program that has to live on after LYNX has ended: macOS's swap script (ui/MacUpdateInstall.cpp, issue #441, round 193d).
// Nothing of LYNX's goes with it: posix_spawn (no fork handlers), a session of its own, no blocked and no ignored signals, and
// on macOS no open files. Its output may go to a log, which is opened for it: no log, no start. No JUCE: tests/Issues190xmUiTests.inc and scripts/ci-mac-swap.sh (a small app of its own on a real Mac) use it too.

#if ! defined(_WIN32)
 #include <csignal>
 #include <fcntl.h>
 #include <spawn.h>
 #include <string>
 #include <sys/types.h>
 #include <unistd.h>
 #include <vector>

extern char** environ;

namespace lynx::platform
{
// Starts args[0] (a full path) with the others. Input is /dev/null; both outputs are added to the end of `log` (made when it isn't
// there; "" = /dev/null). The new process id (it leads a session and a group of that number), -1 when it can't be started or the
// log can't be opened.
inline pid_t startDetached (const std::vector<std::string>& args, const std::string& log = {})
{
    if (args.empty())
        return -1;
    std::vector<char*> argv;
    for (const auto& a : args)
        argv.push_back (const_cast<char*> (a.c_str()));
    argv.push_back (nullptr);

    posix_spawn_file_actions_t files;
    posix_spawnattr_t attr;
    if (posix_spawn_file_actions_init (&files) != 0)
        return -1;
    if (posix_spawnattr_init (&attr) != 0)
    {
        posix_spawn_file_actions_destroy (&files);
        return -1;
    }
    posix_spawn_file_actions_addopen (&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen (&files, 1, log.empty() ? "/dev/null" : log.c_str(), log.empty() ? O_WRONLY : O_WRONLY | O_CREAT | O_APPEND, 0644);
    posix_spawn_file_actions_adddup2 (&files, 1, 2);
    sigset_t none, all;
    sigemptyset (&none);
    sigfillset (&all);
    sigdelset (&all, SIGKILL);
    sigdelset (&all, SIGSTOP);
    posix_spawnattr_setsigmask (&attr, &none);
    posix_spawnattr_setsigdefault (&attr, &all);
    int flags = POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF;
   #if defined(POSIX_SPAWN_SETSID)
    flags |= POSIX_SPAWN_SETSID;
   #else
    flags |= POSIX_SPAWN_SETPGROUP;
    posix_spawnattr_setpgroup (&attr, 0);
   #endif
   #if defined(POSIX_SPAWN_CLOEXEC_DEFAULT) // (macOS: every file but the three above is closed)
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;
   #endif
    posix_spawnattr_setflags (&attr, (short) flags);
    pid_t pid = -1;
    const auto failed = posix_spawn (&pid, argv[0], &files, &attr, argv.data(), environ);
    posix_spawn_file_actions_destroy (&files);
    posix_spawnattr_destroy (&attr);
    return failed == 0 ? pid : -1;
}
} // namespace lynx::platform
#endif
