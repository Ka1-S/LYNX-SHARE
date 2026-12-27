#pragma once

// A program that has to live on after LYNX has ended: macOS's swap script (ui/MacUpdateInstall.cpp, issue #441, round 193d).
// macOS starts an opened app as a job of launchd, and ends what is left of the job's process group once the app has ended. An
// ordinary child (juce::ChildProcess: fork and exec) is in that group; this one leads a session and a group of its own.
// No JUCE: scripts/ci-mac-swap.sh compiles it into a small app of its own for the real thing on a Mac.

#if ! defined(_WIN32)
 #include <csignal>
 #include <fcntl.h>
 #include <string>
 #include <sys/types.h>
 #include <unistd.h>
 #include <vector>

namespace lynx::platform
{
// Starts args[0] (a full path) with the others; input and outputs are /dev/null. The new process id, -1 when it can't be made.
inline pid_t startDetached (const std::vector<std::string>& args)
{
    if (args.empty())
        return -1;
    std::vector<char*> argv; // (made before the fork: nothing is allocated in the child)
    for (const auto& a : args)
        argv.push_back (const_cast<char*> (a.c_str()));
    argv.push_back (nullptr);
    const auto pid = ::fork();
    if (pid != 0)
        return pid;
    ::setsid();
    for (int s = 1; s < 32; ++s) // (what LYNX catches or ignores is not the script's; SIGKILL and SIGSTOP just refuse)
        ::signal (s, SIG_DFL);
    sigset_t none;
    sigemptyset (&none);
    ::sigprocmask (SIG_SETMASK, &none, nullptr);
    for (int f = 3; f < 1024; ++f) // (LYNX's files and sockets end with LYNX)
        ::close (f);
    if (const auto null = ::open ("/dev/null", O_RDWR); null >= 0)
    {
        ::dup2 (null, 0);
        ::dup2 (null, 1);
        ::dup2 (null, 2);
        if (null > 2)
            ::close (null);
    }
    ::execv (argv[0], argv.data());
    ::_exit (127);
}
} // namespace lynx::platform
#endif
