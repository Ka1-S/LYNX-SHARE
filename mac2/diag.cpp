// Runs where 0.1.35 starts /bin/sh for its swap script (issue #441, throw-away): what LYNX hands on, and the same first lines with one thing
// changed at a time. The real script then runs in this very process, as before, except that the shell's stderr is a file.
#include "new_DetachedProcess.h"
#include "first_DetachedProcess.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <climits>
static std::string dir;
static FILE* out;
static void put (const std::string& name, const std::string& text) { if (auto* f = std::fopen ((dir + "/" + name).c_str(), "w")) { std::fputs (text.c_str(), f); std::fclose (f); } }
static void show (const std::string& name)
{
    char line[400]; auto* f = std::fopen ((dir + "/" + name).c_str(), "r");
    if (f == nullptr) { std::fprintf (out, "      %s: not there\n", name.c_str()); return; }
    int n = 0; while (std::fgets (line, sizeof line, f) && n++ < 40) std::fprintf (out, "      %s: %s", name.c_str(), line);
    if (n == 0) std::fprintf (out, "      %s: empty\n", name.c_str());
    std::fclose (f);
}
static void ended (const char* what, pid_t pid)
{
    int st = 0; pid_t got = 0;
    for (int i = 0; i < 300 && (got = ::waitpid (pid, &st, WNOHANG)) == 0; ++i) ::usleep (10000);
    if (got == 0) { ::kill (pid, SIGKILL); ::waitpid (pid, &st, 0); std::fprintf (out, "%-34s still ran after 3 s\n", what); }
    else if (WIFEXITED (st)) std::fprintf (out, "%-34s exit code %d%s\n", what, WEXITSTATUS (st), WEXITSTATUS (st) == 7 ? " (all lines ran)" : "");
    else std::fprintf (out, "%-34s signal %d\n", what, WTERMSIG (st));
}
static void variant (const char* what, const char* id, const char* script, const std::function<void()>& change)
{
    std::fflush (out);
    const auto path = dir + "/" + script, err = dir + "/" + id + ".err";
    ::setenv ("T", (dir + "/" + id).c_str(), 1);
    const auto pid = ::fork();
    if (pid == 0)
    {
        change();
        ::dup2 (::open (err.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644), 2);
        char sh[] = "/bin/sh"; char* const a[] = { sh, const_cast<char*> (path.c_str()), nullptr };
        ::execv (sh, a); ::_exit (126);
    }
    ended (what, pid); show (std::string (id) + ".err"); show (std::string (id) + ".log");
}
static void limit (const char* n, int r) { rlimit l {}; const auto e = ::getrlimit (r, &l); std::fprintf (out, "  limit %-8s %d  %llu / %llu\n", n, e, (unsigned long long) l.rlim_cur, (unsigned long long) l.rlim_max); }
static void tried (const char* what, long r) { const auto e = errno; std::fprintf (out, "  %-34s %ld%s%s\n", what, r, r < 0 ? "  " : "", r < 0 ? std::strerror (e) : ""); }

int main (int, char** argv)
{
    dir = std::getenv ("DIAG_OUT"); out = std::fopen ((dir + "/diag.txt").c_str(), "w");
    std::fprintf (out, "pid %d parent %d group %d session %d, arguments: %s | %s\n", ::getpid(), ::getppid(), ::getpgrp(), ::getsid (0), argv[0], argv[1]);
    limit ("NOFILE", RLIMIT_NOFILE); limit ("NPROC", RLIMIT_NPROC); limit ("FSIZE", RLIMIT_FSIZE); limit ("STACK", RLIMIT_STACK); limit ("DATA", RLIMIT_DATA); limit ("AS", RLIMIT_AS); limit ("CORE", RLIMIT_CORE);
    std::fprintf (out, "  getdtablesize %d, sysconf %ld\n", ::getdtablesize(), ::sysconf (_SC_OPEN_MAX));
    for (int fd = 0; fd < 400; ++fd)
    {
        const auto f = ::fcntl (fd, F_GETFD);
        if (f < 0) continue;
        char path[4096] = "";
       #ifdef F_GETPATH
        if (::fcntl (fd, F_GETPATH, path) < 0) std::snprintf (path, sizeof path, "(%s)", std::strerror (errno));
       #endif
        std::fprintf (out, "  file %d  flags %x  close on exec %d  %s\n", fd, (unsigned) ::fcntl (fd, F_GETFL), f & FD_CLOEXEC, path);
    }
    sigset_t m; ::sigprocmask (SIG_SETMASK, nullptr, &m);
    for (int i = 1; i < 32; ++i)
    {
        struct sigaction s {}; ::sigaction (i, nullptr, &s);
        if (s.sa_handler == SIG_IGN || sigismember (&m, i)) std::fprintf (out, "  signal %d%s%s\n", i, s.sa_handler == SIG_IGN ? " ignored" : "", sigismember (&m, i) ? " blocked" : "");
    }
    tried ("fcntl (1, F_DUPFD, 10)", ::fcntl (1, F_DUPFD, 10));
    tried ("fcntl (2, F_DUPFD, 10)", ::fcntl (2, F_DUPFD, 10));
    std::fflush (out);
    // the others in a child of its own, the real script here
    if (::fork() != 0)
    {
        ::dup2 (::open ((dir + "/real.err").c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644), 2);
        char sh[] = "/bin/sh"; char* const a[] = { sh, argv[1], nullptr };
        ::execv (sh, a); ::_exit (126);
    }
    ::setsid();
    const std::string lines = "trap '' HUP\necho first\necho \"$(date): second\"\nexit 7\n";
    put ("state.sh", "ulimit -a\nls -l /dev/fd/\nexit 7\n");
    put ("old.sh", "exec >>\"$T.log\" 2>&1\n" + lines);
    put ("half.sh", "exec >>\"$T.log\"\n" + lines);
    put ("none.sh", lines);
    variant ("the state, as the shell sees it", "state", "state.sh", [] { ::dup2 (::open ((dir + "/state.log").c_str(), O_WRONLY | O_CREAT, 0644), 1); });
    variant ("old lines, as they are", "as-is", "old.sh", [] {});
    variant ("only >>log, no 2>&1", "half", "half.sh", [] {});
    variant ("no exec line, log opened before", "opened", "none.sh", [] { ::dup2 (::open ((dir + "/opened.log").c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644), 1); });
    variant ("old lines, file limit 256", "limit", "old.sh", [] { rlimit l {}; ::getrlimit (RLIMIT_NOFILE, &l); l.rlim_cur = 256; ::setrlimit (RLIMIT_NOFILE, &l); });
    variant ("old lines, files from 3 on closed", "closed", "old.sh", [] { for (int fd = 3; fd < 1024; ++fd) ::close (fd); });
    variant ("old lines, both", "both", "old.sh", [] { for (int fd = 3; fd < 1024; ++fd) ::close (fd); rlimit l {}; ::getrlimit (RLIMIT_NOFILE, &l); l.rlim_cur = 256; ::setrlimit (RLIMIT_NOFILE, &l); });
    variant ("old lines, signals as at login", "signals", "old.sh", [] { sigset_t n; sigemptyset (&n); ::sigprocmask (SIG_SETMASK, &n, nullptr); for (int i = 1; i < 32; ++i) ::signal (i, SIG_DFL); });
    // the two versions of the repair, from this same state
    std::fflush (out); ::setenv ("T", (dir + "/first").c_str(), 1);
    ended ("e5e370f994's start, exec line", first::startDetached ({ "/bin/sh", dir + "/old.sh" })); show ("first.log");
    std::fflush (out);
    ended ("335b79cbfb's start, LYNX's log", lynx::platform::startDetached ({ "/bin/sh", dir + "/none.sh" }, dir + "/second.log")); show ("second.log");
    std::fprintf (out, "diag: done\n"); std::fclose (out);
    return 0;
}
