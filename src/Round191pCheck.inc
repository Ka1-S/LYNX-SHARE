    // Round 191p (the 0.1.35 idle regression vs 0.1.34). Included in the app class of Main.cpp; --round191ptest <report> and
    // --selftest "round191p". Opens no window.
    // The toolbar's RAM readout (toolbar::PerformanceMeter::processTreeMemoryBytes) listed every process of the system every
    // 2 s to find LYNX's helpers: on Windows CreateToolhelp32Snapshot, ~23 M cycles a listing, 0.3 % of a core at rest
    // (round 191o's table: the empty project 2.2 vs 1.8 %, 8 x Surge stopped 6.8 vs 6.5 %). It now lists again only when the
    // tree can have changed (core/TreeListing.h):
    //  A. reads with nothing started: no listing;
    //  B. a program started through juce::ChildProcess is counted (JUCE fix 510) and the next read lists the tree again,
    //     and finds that program among the helpers while it runs;
    //  C. a helper that ended is dropped at the next read, without a listing;
    //  D. the memory breakdown's read (fresh) lists afresh.
    juce::String round191pCheck (juce::String& log)
    {
        juce::String result = "OK";
        const auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
            log << (ok ? "ok   " : "FAIL ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : juce::String()) << "\n";
            if (! ok && result == "OK")
                result = "ERROR " + what + (detail.isNotEmpty() ? " " + detail : juce::String());
        };
       #if JUCE_WINDOWS || JUCE_LINUX
        using Meter = lynx::toolbar::PerformanceMeter;
        const auto starts = [] { return juce::lynxChildProcessStarts.load (std::memory_order_relaxed); };

        // ---- A. at rest: reads do not list
        {
            Meter::processTreeMemoryBytes(); // (the first read of this process may list)
            const auto s0 = starts();
            const auto l0 = Meter::processTreeListings();
            for (int i = 0; i < 20; ++i)
                Meter::processTreeMemoryBytes();
            // (a program another part of LYNX started meanwhile lists once: not this check's case)
            if (starts() == s0)
                check ("A 20 reads with nothing started list nothing", Meter::processTreeListings() == l0,
                       juce::String (Meter::processTreeListings() - l0) + " listings");
            else
                log << "skip A: a program started meanwhile\n";
        }

        // ---- B. a program started: counted, listed at the next read, counted among the helpers while it runs
        juce::ChildProcess child;
        {
            const auto s0 = starts();
           #if JUCE_WINDOWS
            const auto started = child.start ("cmd.exe /c ping -n 4 127.0.0.1 >NUL", 0);
           #else
            const auto started = child.start (juce::StringArray { "/bin/sh", "-c", "sleep 3" }, 0);
           #endif
            check ("B a helper program starts", started);
            check ("B ChildProcess counted the start (JUCE fix 510)", starts() != s0, juce::String ((int) (starts() - s0)));
            const auto l0 = Meter::processTreeListings();
            Meter::processTreeMemoryBytes();
            check ("B the next read lists the tree again", Meter::processTreeListings() == l0 + 1,
                   juce::String (Meter::processTreeListings() - l0) + " listings");
            check ("B the running helper is among the children", ! started || Meter::childProcessCount() >= 1,
                   juce::String (Meter::childProcessCount()) + " children");
        }

        // ---- C. the helper ended: dropped at the next read, without a listing
        {
            const auto children = Meter::childProcessCount();
            const auto ended = child.waitForProcessToFinish (15000);
            check ("C the helper ended", ended);
            juce::Thread::sleep (50);
            const auto s0 = starts();
            const auto l0 = Meter::processTreeListings();
            Meter::processTreeMemoryBytes();
            if (starts() == s0)
            {
                check ("C no listing for it", Meter::processTreeListings() == l0, juce::String (Meter::processTreeListings() - l0) + " listings");
                check ("C the ended helper is no longer counted", ! ended || Meter::childProcessCount() < children,
                       juce::String (children) + " -> " + juce::String (Meter::childProcessCount()));
            }
            else
                log << "skip C: a program started meanwhile\n";
        }

        // ---- D. the breakdown lists afresh
        {
            const auto l0 = Meter::processTreeListings();
            Meter::processTreeMemoryBytes (true);
            check ("D a fresh read lists", Meter::processTreeListings() == l0 + 1, juce::String (Meter::processTreeListings() - l0) + " listings");
        }
       #else
        log << "skip: the readout counts only this process here (macOS)\n";
       #endif
        return result;
    }
