    // Round 190th (issue #359: closing Xfer Shrub's editor hung LYNX). Included in the app class of Main.cpp;
    // --children190thtest <report> and --selftest "children190th". What a hosted plugin's child processes get from LYNX
    // (Linux; "OK" elsewhere), checked the way a plugin does it (waitpid looked up as a plugin binds to it):
    // - waitpid: plugins get LYNX's exported one, and JUCE 8's killChild loop (juce::WebBrowserComponent's web-view
    //   helper, built into Shrub) ends once the helper died of SIGTERM (it spun for ever: 100 % CPU in kill + wait4);
    // - a child (fork + exec) gets no blocked or ignored signal of the watched ones (SIGPIPE: LYNX catches it now, it
    //   ignored it) and no descriptor LYNX opened (only the ones LYNX was started with);
    // - a forked copy (no exec) starts with the default action for SIGSEGV / SIGABRT / SIGTERM / SIGHUP / SIGPIPE and
    //   without a SIGPIPE its thread blocked (libjack leaves it blocked on the message thread), and SIGTERM ends it (it ran LYNX's handler, which wrote into LYNX's pipe: LYNX ended, the copy lived on).
    juce::String children190thCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + " " + detail;
        };
#if JUCE_LINUX
        using Wait = pid_t (*) (pid_t, int*, int);
        const auto bound = reinterpret_cast<Wait> (dlsym (RTLD_DEFAULT, "waitpid"));
        check ("plugins bind waitpid to LYNX's", bound != nullptr && reinterpret_cast<const void*> (bound) == lynx::childhygiene::exportedWaitpid());
        if (bound == nullptr)
            return result;

        const auto nowMs = [] { return juce::Time::getMillisecondCounterHiRes(); };
        const auto spawn = [] (const char* script, int out) -> pid_t {
            const auto pid = ::fork();
            if (pid == 0)
            {
                if (out >= 0)
                    ::dup2 (out, 1);
                ::execl ("/bin/sh", "sh", "-c", script, (char*) nullptr);
                ::_exit (127);
            }
            return pid;
        };
        const auto waitFor = [&] (pid_t pid, int& status, double ms) {
            const auto until = nowMs() + ms;
            for (;;)
            {
                const auto r = bound (pid, &status, WNOHANG);
                if (r == pid)
                    return true;
                if ((r < 0 && errno != EINTR) || nowMs() > until)
                    return false;
                juce::Thread::sleep (5);
            }
        };
        const auto reapHard = [&] (pid_t pid) {
            int status = 0;
            ::kill (pid, SIGKILL);
            waitFor (pid, status, 3000.0);
        };

        // JUCE 8.0's GtkChildProcess::killChild with a helper that outlives the grace (3 x 20 ms here, 15 x 100 ms in JUCE)
        {
            const auto rescuedBefore = lynx::childhygiene::rescuedWaits();
            const auto childProcess = spawn ("exec sleep 30", -1);
            const auto t0 = nowMs();
            int status = 0, waited = 0;
            waited = bound (childProcess, &status, WNOHANG);
            for (int i = 0; i < 3 && (! WIFEXITED (status) || waited != childProcess); ++i)
            {
                juce::Thread::sleep (20);
                waited = bound (childProcess, &status, WNOHANG);
            }
            status = 0;
            bool spun = false;
            long loops = 0;
            if (childProcess > 0 && (! WIFEXITED (status) || waited != childProcess))
                for (;;)
                {
                    ::kill (childProcess, SIGTERM);
                    bound (childProcess, &status, 0);
                    if (WIFEXITED (status))
                        break;
                    if ((++loops & 1023) == 0 && nowMs() - t0 > 4000.0)
                    {
                        spun = true;
                        break;
                    }
                }
            check ("JUCE's killChild loop ends after its helper died of SIGTERM", childProcess > 0 && ! spun && loops <= 2,
                   juce::String (loops) + " turns, " + juce::String (nowMs() - t0, 0) + " ms, rescued "
                       + juce::String (lynx::childhygiene::rescuedWaits() - rescuedBefore));
        }

        // a child's signals and descriptors (SIGPIPE as LYNX's windows inbox and the video export set it)
        lynx::crashguard::quietBrokenPipes();
        {
            // two programs started straight from here (fork + exec, no shell: dash clears the signal mask it inherits):
            // grep reads its own status, ls lists its own descriptors (its directory one aside)
            std::string out;
            bool finished = true;
            const auto run = [&] (const char* const* argv) {
                int fds[2] = { -1, -1 };
                if (::pipe2 (fds, O_CLOEXEC) != 0)
                {
                    finished = false;
                    return;
                }
                const auto pid = ::fork();
                if (pid == 0)
                {
                    ::dup2 (fds[1], 1);
                    ::execv (argv[0], const_cast<char* const*> (argv));
                    ::_exit (127);
                }
                ::close (fds[1]);
                char buffer[1024];
                for (;;)
                {
                    const auto n = ::read (fds[0], buffer, sizeof (buffer));
                    if (n > 0)
                        out.append (buffer, (std::size_t) n);
                    else if (! (n < 0 && errno == EINTR))
                        break;
                }
                ::close (fds[0]);
                int status = 0;
                const auto done = pid > 0 && waitFor (pid, status, 3000.0);
                if (pid > 0 && ! done)
                    reapHard (pid);
                finished = finished && done && WIFEXITED (status) && WEXITSTATUS (status) == 0;
            };
            const char* const grep[] = { "/bin/grep", "-E", "^Sig(Blk|Ign):", "/proc/self/status", nullptr };
            const char* const ls[] = { "/bin/ls", "-l", "/proc/self/fd", nullptr };
            run (grep);
            run (ls);
            check ("the probe children ran", finished, juce::String (out).substring (0, 200));
            const auto field = [&out] (const char* name) {
                const auto at = out.find (name);
                return at == std::string::npos ? ~0ULL : std::strtoull (out.c_str() + at + std::strlen (name), nullptr, 16);
            };
            const auto blocked = field ("SigBlk:"), ignored = field ("SigIgn:");
            juce::String badBlocked, badIgnored;
            for (const auto sig : { SIGHUP, SIGPIPE, SIGTERM, SIGCHLD, SIGALRM, SIGUSR1, SIGUSR2, SIGPROF, SIGCONT, SIGWINCH })
            {
                const auto bit = 1ULL << (sig - 1);
                if (blocked != ~0ULL && (blocked & bit) != 0)
                    badBlocked << " " << sig;
                if (ignored != ~0ULL && (ignored & bit) != 0)
                    badIgnored << " " << sig;
            }
            check ("a child gets no blocked signal", blocked != ~0ULL && badBlocked.isEmpty(), badBlocked.trim());
            check ("a child gets no ignored signal (SIGPIPE ...)", ignored != ~0ULL && badIgnored.isEmpty(), badIgnored.trim());
            // "lrwx------ 1 user user 64 date 3 -> socket:[123]": the number before " -> "
            juce::StringArray leaked;
            for (const auto& line : juce::StringArray::fromLines (juce::String (out)))
                if (const auto arrow = line.indexOf (" -> "); arrow > 0)
                {
                    const auto fd = line.substring (0, arrow).fromLastOccurrenceOf (" ", false, false).getIntValue();
                    const auto target = line.substring (arrow + 4).trim();
                    if (fd > 2 && ! lynx::childhygiene::startedWith (fd) && ! (target.startsWith ("/proc/") && target.endsWith ("/fd")))
                        leaked.add (juce::String (fd) + " " + line.substring (arrow + 4));
                }
            check ("a child gets no descriptor LYNX opened", leaked.isEmpty(), leaked.joinIntoString ("; "));
        }

        if (! sanitizerOwnsSignals())
        {
            // a forked copy's dispositions and mask (pthread_atfork's child handler): bit k set = signal k of the list kept a
            // handler; bit 6 = SIGPIPE still blocked (blocked here first, as libjack leaves the thread that opens a client)
            sigset_t pipeOnly, before;
            sigemptyset (&pipeOnly);
            sigaddset (&pipeOnly, SIGPIPE);
            pthread_sigmask (SIG_BLOCK, &pipeOnly, &before);
            const auto pid = ::fork();
            if (pid == 0)
            {
                int bits = 0, k = 0;
                for (const auto sig : { SIGSEGV, SIGBUS, SIGABRT, SIGTERM, SIGHUP, SIGPIPE })
                {
                    struct sigaction current {};
                    if (::sigaction (sig, nullptr, &current) == 0 && current.sa_handler != SIG_DFL && current.sa_handler != SIG_IGN)
                        bits |= 1 << k;
                    ++k;
                }
                sigset_t now;
                if (sigprocmask (SIG_SETMASK, nullptr, &now) != 0 || sigismember (&now, SIGPIPE))
                    bits |= 1 << 6;
                ::_exit (bits);
            }
            pthread_sigmask (SIG_SETMASK, &before, nullptr);
            int status = 0;
            const auto finished = pid > 0 && waitFor (pid, status, 3000.0);
            if (pid > 0 && ! finished)
                reapHard (pid);
            check ("a forked copy starts with the default actions", finished && WIFEXITED (status) && WEXITSTATUS (status) == 0,
                   "kept (SEGV BUS ABRT TERM HUP PIPE, PIPE blocked bits): " + juce::String (finished && WIFEXITED (status) ? WEXITSTATUS (status) : -1));

            // SIGTERM ends a forked copy, and only the copy (LYNX goes on: this check returns)
            const auto copy = ::fork();
            if (copy == 0)
                for (;;)
                    ::pause();
            juce::Thread::sleep (100);
            ::kill (copy, SIGTERM);
            status = 0;
            const auto ended = copy > 0 && waitFor (copy, status, 3000.0);
            if (copy > 0 && ! ended)
                reapHard (copy);
            check ("SIGTERM ends a forked copy (LYNX goes on)", ended && WIFSIGNALED (status) && WTERMSIG (status) == SIGTERM,
                   ended ? (WIFSIGNALED (status) ? "signal " + juce::String (WTERMSIG (status)) : "exit " + juce::String (WEXITSTATUS (status))) : juce::String ("still running"));
        }

        // the threads LYNX has now: none with a watched signal blocked (a plugin's child gets its thread's mask)
        {
            juce::StringArray masked;
            for (const auto& task : juce::File ("/proc/self/task").findChildFiles (juce::File::findDirectories, false))
            {
                const auto status = task.getChildFile ("status").loadFileAsString();
                const auto at = status.indexOf ("SigBlk:");
                if (at < 0)
                    continue;
                const auto mask = std::strtoull (status.substring (at + 7).trim().toRawUTF8(), nullptr, 16);
                const auto watched = (1ULL << (SIGTERM - 1)) | (1ULL << (SIGCHLD - 1)) | (1ULL << (SIGPIPE - 1)) | (1ULL << (SIGHUP - 1));
                if ((mask & watched) != 0)
                    masked.add (status.fromFirstOccurrenceOf ("Name:", false, false).upToFirstOccurrenceOf ("\n", false, false).trim() + " "
                                + juce::String::toHexString ((juce::int64) mask));
            }
            const auto self = juce::File ("/proc/thread-self/status").loadFileAsString();
            const auto at = self.indexOf ("SigBlk:");
            check ("the message thread blocks no signal", at >= 0 && std::strtoull (self.substring (at + 7).trim().toRawUTF8(), nullptr, 16) == 0);
            log << "info threads with SIGTERM / SIGCHLD / SIGPIPE / SIGHUP blocked: " << masked.size()
                << (masked.isEmpty() ? juce::String() : " (" + masked.joinIntoString (", ") + ")") << "\n";
        }
#else
        check ("Linux only", true);
#endif
        return result;
    }
