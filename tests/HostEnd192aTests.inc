// Round 192a: the end of a plugin's process (core/HostEnd.h), the order of its messages (core/HostQueue.h) and the process
// LYNX may end by force (platform/OwnChild.h).

#include "core/HostEnd.h"
#include "core/HostQueue.h"
#include "platform/OwnChild.h"
#if defined(__linux__) || defined(__APPLE__)
 #include <csignal>
 #include <sys/wait.h>
 #include <unistd.h>
#endif

namespace
{
// the ms after which an EndWatch asked every 250 ms says stop (-1: not within an hour). `cpu` ms of work per second;
// the message thread saves a state that began at stateFrom (relative to the request to end) and is done at stateTo
int endsAfter192a (lynx::hostend::Limits l, int cpuPerSecond, int stateFrom = 1, int stateTo = 0, int worksUntil = 1 << 30)
{
    lynx::hostend::EndWatch w (l);
    lynx::scanpolicy::ChildActivity a;
    for (int t = 0; t < 3600000; t += 250)
    {
        if (t < worksUntil)
            a.cpuMs += cpuPerSecond / 4;
        if (w.expired (t, a, t < stateTo ? t - stateFrom : -1))
            return t;
    }
    return -1;
}
} // namespace

TEST (host192a_a_process_that_hangs_ends_by_the_app_limits)
{
    const lynx::hostend::Limits app;
    CHECK (app.idleMs == 30000 && app.busyMs == 300000 && app.stateMs == 300000);
    CHECK (endsAfter192a (app, 0) == 30000);            // it does nothing
    CHECK (endsAfter192a (app, 500) == 300000);         // it works without an end
    CHECK (endsAfter192a (app, 500, 1, 0, 60000) >= 89000 && endsAfter192a (app, 500, 1, 0, 60000) <= 90250); // it works for a minute, then hangs
    CHECK (endsAfter192a (app, 20) == 30000);           // 2 % of a processor is no work
}

TEST (host192a_a_state_in_progress_gets_its_own_time)
{
    const lynx::hostend::Limits app;
    CHECK (endsAfter192a (app, 0, -10000, 1 << 30) == 290000); // began 10 s before: five minutes from then
    CHECK (endsAfter192a (app, 0, -299000, 1 << 30) == 1000);  // it had nearly used them up
    CHECK (endsAfter192a (app, 0, -1000, 120000) >= 149000);   // done after two minutes without a sign: 30 s for the rest
    CHECK (endsAfter192a (app, 0, -1000, 120000) <= 150250);
    CHECK (endsAfter192a (app, 500, 200000, 1 << 30) == 300000); // one that begins late does not lengthen the whole
}

TEST (host192a_lynx_waits_longer_than_the_process_itself)
{
    const lynx::hostend::Limits app;
    CHECK (lynx::hostend::reapAfterMs (app) == 360000);
    const auto quick = lynx::hostend::limitsFrom ("1500,4000,6000,3000");
    CHECK (quick.idleMs == 1500 && quick.busyMs == 4000 && quick.stateMs == 6000 && lynx::hostend::reapAfterMs (quick) == 9000);
    for (const auto* wrong : { "", "1,2,3", "0,1,1,1", "a,b,c,d", "10,-1,10,10" }) // (never a shorter time by mistake)
        CHECK (lynx::hostend::limitsFrom (wrong).idleMs == 30000 && lynx::hostend::limitsFrom (wrong).marginMs == 60000);
    CHECK (lynx::hostend::limitsFrom (nullptr).busyMs == 300000);
}

TEST (host192a_only_the_process_lynx_started_is_its_child)
{
    using lynx::hostend::Identity;
    const Identity us { 500, 1, 1000 }, child { 600, 500, 1200 };
    CHECK (lynx::hostend::isChildOf (child, us));
    CHECK (! lynx::hostend::isChildOf ({ 600, 501, 1200 }, us)); // somebody else's
    CHECK (! lynx::hostend::isChildOf ({ 600, 500, 900 }, us));  // older than LYNX: a parent's number that was given again
    CHECK (! lynx::hostend::isChildOf (us, us) && ! lynx::hostend::isChildOf ({ 1, 500, 1200 }, us) && ! lynx::hostend::isChildOf ({}, us));
    CHECK (! lynx::hostend::isChildOf (child, {}));
    CHECK (lynx::hostend::sameProcess (child, child));
    CHECK (! lynx::hostend::sameProcess (child, { 600, 500, 1201 })); // the number was given to another one
    CHECK (! lynx::hostend::sameProcess (child, { 600, 1, 1200 }) && ! lynx::hostend::sameProcess ({}, {}));
}

#if defined(__linux__) || defined(__APPLE__)
TEST (host192a_the_wrong_process_is_never_ended)
{
    using lynx::OwnChild;
    const auto start = [] {
        const auto pid = ::fork();
        if (pid == 0)
        {
            for (;;)
                ::pause();
        }
        return (int) pid;
    };
    const auto runs = [] (int pid) { return ::waitpid (pid, nullptr, WNOHANG) == 0; };
    std::string why;

    CHECK (OwnChild::take ((int) ::getppid(), why) == nullptr && ! why.empty()); // not ours
    CHECK (OwnChild::take ((int) ::getpid(), why) == nullptr);
    CHECK (OwnChild::take (0, why) == nullptr && OwnChild::take (-1, why) == nullptr && OwnChild::take (1, why) == nullptr);

    const auto pid = start();
    CHECK (pid > 0);
    if (pid <= 0)
        return;
    const auto seen = OwnChild::look (pid);
    CHECK (seen && seen->parent == (int) ::getpid() && seen->started > 0);
    if (seen)
    {
        auto other = *seen;
        other.started += 1;
        CHECK (OwnChild::take (pid, why, &other) == nullptr); // that number, another start
        CHECK (runs (pid));
        if (const auto child = OwnChild::take (pid, why, &*seen); child != nullptr)
        {
            CHECK (! child->waitForEnd (50));
            child->pretendForTest (other); // (as if the number had been given to this one meanwhile)
            CHECK (! child->end (why) && ! why.empty());
            CHECK (runs (pid));
            child->pretendForTest (*seen);
            CHECK (child->end (why));
            CHECK (child->waitForEnd (5000));
            CHECK (! child->end (why)); // (it is gone: nothing is sent to that number)
        }
        else
            CHECK (false);
    }
    ::kill (pid, SIGKILL); // (this test's own child, when something above failed)
    ::waitpid (pid, nullptr, 0);
    CHECK (OwnChild::take (pid, why) == nullptr);
}
#endif

TEST (host192a_messages_keep_their_order_and_windows_pass_only_reads)
{
    using namespace lynx::hostqueue;
    const auto all = [] (Queue<std::string>& q) {
        std::string s;
        while (const auto m = q.next())
            s += *m + " ";
        return s;
    };
    {
        Queue<std::string> q;
        q.add (Kind::other, "open1");
        q.add (Kind::other, "load1");
        q.add (Kind::read, "read1");
        q.add (Kind::other, "load1b");
        q.add (Kind::read, "read1b");
        CHECK (all (q) == "open1 load1 read1 load1b read1b ");
    }
    {
        Queue<std::string> q;
        q.add (Kind::other, "load1");
        q.add (Kind::read, "read1");
        q.add (Kind::read, "read2");
        q.add (Kind::window, "show2");
        q.add (Kind::read, "read3");
        q.add (Kind::window, "hide2");
        CHECK (all (q) == "load1 show2 hide2 read1 read2 read3 "); // (among themselves in order, never before the load)
    }
    {
        Queue<std::string> q;
        q.add (Kind::read, "read1");
        q.add (Kind::close, "close1");
        q.add (Kind::read, "read2");
        q.add (Kind::window, "show2");
        CHECK (all (q) == "read1 close1 show2 read2 ");
    }
}

TEST (host192a_a_process_that_ends_does_only_what_still_counts)
{
    using namespace lynx::hostqueue;
    for (const auto reads : { false, true })
    {
        Queue<std::string> q;
        q.add (Kind::read, "read1");
        q.add (Kind::other, "load2");
        q.add (Kind::close, "close1");
        q.add (Kind::window, "show2");
        q.end (reads, "end");
        q.end (! reads, "again");
        q.add (Kind::other, "late");
        std::string s;
        while (const auto m = q.next())
            s += *m + " ";
        CHECK (s == (reads ? "read1 close1 end " : "close1 end "));
    }
}
