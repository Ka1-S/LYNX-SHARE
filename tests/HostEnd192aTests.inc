// Round 192a: the end of a plugin's process (core/HostEnd.h), the order of its messages (core/HostQueue.h), the process LYNX
// may end by force (platform/OwnChild.h), what LYNX has asked of one (core/HostRequests.h) and what a late plugin still hears of
// the blocks it missed (core/MissedMidi.h).

#include "core/HostEnd.h"
#include "core/HostedSize.h"
#include "core/HostQueue.h"
#include "core/HostRequests.h"
#include "core/LiveDeadline.h"
#include "core/MissedMidi.h"
#include "core/PluginScanPolicy.h"
#if defined(__linux__) || defined(__APPLE__) // (not on Windows: <windows.h> and its macros stay out of this file's tests)
 #include "platform/OwnChild.h"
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

TEST (host192a_a_process_is_stuck_only_when_it_gives_no_sign)
{
    using namespace lynx::hostrequests;
    Book b;
    CHECK (b.isEmpty() && ! b.isBehind() && b.silentForMs (1.0e6) == 0.0 && b.current() == nullptr);
    std::vector<int> seqs;
    for (int slot = 0; slot < 20; ++slot)
        seqs.push_back (b.add (slot, Kind::readState, 1000.0));
    CHECK (! b.isAlone (seqs[0]) && b.silentForMs (500000.0) == 0.0); // (nobody has stopped waiting: nothing is late)
    for (const auto s : seqs)
        b.setOverdue (s);
    CHECK (b.isBehind());
    // twenty plugins that take 30 s each: ten minutes in all, and never stuck
    auto now = 1000.0, longest = 0.0;
    for (const auto s : seqs)
    {
        b.begun (s, now);
        CHECK (b.current() != nullptr && b.current()->seq == s && b.isBegun (s));
        longest = std::max (longest, b.silentForMs (now + 29999.0));
        now += 30000.0;
        const auto r = b.answered (s, now);
        CHECK (r && r->overdue && r->begunMs == now - 30000.0);
    }
    CHECK (longest < 30000.0 && b.isEmpty() && ! b.isBehind());
    // one that never comes back
    const auto stuck = b.add (3, Kind::readState, now);
    CHECK (b.isAlone (stuck));
    b.begun (stuck, now + 10.0);
    b.setOverdue (stuck);
    const auto inLine = b.add (4, Kind::readState, now + 200000.0);
    CHECK (b.silentForMs (now + 300010.0) == 300000.0 && ! b.isBegun (inLine)); // (a new question is no sign of it)
    CHECK (! b.answered (9999, now + 1.0)); // (an answer to nothing that was asked)
}

TEST (host192a_a_timed_backup_waits_for_no_plugin_that_opens)
{
    using namespace lynx::hostrequests;
    Book b;
    const auto read = b.add (1, Kind::readState, 0.0);
    CHECK (! b.settingUp());
    (void) b.answered (read, 1.0);
    const auto open = b.add (2, Kind::open, 2.0);
    CHECK (b.settingUp()); // (it loads beside LYNX's window: what is asked of the process's other plugins comes after it)
    b.begun (open, 2.0);
    b.cancel (open);
    CHECK (b.settingUp());
    (void) b.answered (open, 6000.0);
    const auto setUp = b.add (1, Kind::setUp, 6000.0);
    CHECK (b.settingUp());
    (void) b.answered (setUp, 6001.0);
    CHECK (! b.settingUp());
}

TEST (host192a_a_set_up_that_gives_no_sign_explains_nothing)
{
    using namespace lynx::hostrequests;
    Book b;
    CHECK (! b.settingUpWell (0.0));
    const auto open = b.add (2, Kind::open, 1000.0);
    b.begun (open, 1000.0);
    CHECK (b.settingUpWell (1001.0) && b.settingUpWell (120999.0) && ! b.settingUpWell (121000.0)); // (wanted: two minutes)
    b.cancel (open);
    CHECK (b.settingUpWell (10999.0) && ! b.settingUpWell (11000.0)); // (undone: 10 s)
    CHECK (b.settingUp()); // (a backup still waits for nothing behind it)
    const auto second = b.add (3, Kind::open, 12000.0);
    CHECK (b.settingUpWell (12000.0)); // (one that is wanted stands in line)
    (void) b.answered (open, 20000.0);
    CHECK (b.settingUpWell (139999.0) && ! b.settingUpWell (140000.0)); // (an answer is a sign)
    (void) b.answered (second, 140000.0);
    CHECK (! b.settingUpWell (140001.0));
}

TEST (host192a_a_window_does_not_make_a_process_late)
{
    using namespace lynx::hostrequests;
    Book b;
    const auto read = b.add (1, Kind::readState, 0.0), show = b.add (2, Kind::showWindow, 100.0);
    b.begun (read, 0.0);
    CHECK (b.windowWaitsMs (2, 900.0) == 800.0 && b.windowWaitsMs (1, 900.0) == 0.0);
    CHECK (b.current()->slot == 1);
    (void) b.answered (read, 1000.0);
    b.begun (show, 1000.0);
    CHECK (b.silentForMs (1.0e9) == 0.0 && ! b.isBehind()); // (a licence box may stand there for an hour)
    CHECK (b.lastSignMs (2000.0) == 1000.0);
    (void) b.answered (show, 5000.0);
    CHECK (b.windowWaitsMs (2, 6000.0) == 0.0);
}

TEST (host192a_a_plugin_in_line_is_not_the_one_that_hangs)
{
    using namespace lynx::hostrequests;
    Book b;
    const auto save = b.add (1, Kind::readState, 0.0);
    b.begun (save, 0.0);
    b.setOverdue (save);
    const auto open = b.add (2, Kind::open, 1000.0), other = b.add (3, Kind::open, 1000.0);
    CHECK (b.opensInLine() == std::vector<int> ({ 2, 3 }) && ! b.isBegun (open) && b.lastSignMs (300000.0) == 300000.0);
    (void) b.answered (save, 20000.0);
    b.begun (open, 20000.0);
    CHECK (b.opensInLine() == std::vector<int> { 3 } && b.lastSignMs (21000.0) == 1000.0);
    b.forget (other);
    CHECK (b.opensInLine().empty() && b.isAlone (open));
}

TEST (host192a_a_cancelled_plugin_is_answered_not_made)
{
    using namespace lynx::hostrequests;
    Book b;
    const auto save = b.add (1, Kind::readState, 0.0);
    b.begun (save, 0.0);
    const auto open = b.add (2, Kind::open, 1000.0);
    b.cancel (open);
    CHECK (b.opensInLine().empty() && ! b.isBehind() && ! b.isAlone (save)); // (nobody's plugin, and nothing held against the process)
    (void) b.answered (save, 20000.0);
    b.begun (open, 20000.0);
    CHECK (! b.answered (open, 20001.0)->wanted && b.isEmpty());

    // the process's side: the message keeps its place, what is asked for around it is done as before
    namespace hq = lynx::hostqueue; // (its Kind is another one than hostrequests')
    hq::Queue<std::string> q;
    q.add (hq::Kind::other, "open 2");
    q.add (hq::Kind::read, "read 1");
    q.forEach ([] (std::string& m) { if (m == "open 2") m = "answer 2"; });
    q.add (hq::Kind::close, "close 2");
    CHECK (*q.next() == "answer 2" && *q.next() == "read 1" && *q.next() == "close 2" && ! q.next());
}

TEST (host192a_a_state_loaded_later_makes_the_answer_worthless)
{
    using namespace lynx::hostrequests;
    Book b;
    const auto one = b.add (1, Kind::readState, 0.0), other = b.add (2, Kind::readState, 0.0), load = b.add (1, Kind::loadState, 0.0);
    b.dropStates (1);
    const auto after = b.add (1, Kind::readState, 1.0);
    CHECK (! b.answered (one, 2.0)->wanted && b.answered (other, 2.0)->wanted && b.answered (load, 2.0)->wanted && b.answered (after, 2.0)->wanted);
}

TEST (host192a_plugins_behind_a_slow_one_share_its_wait)
{
    lynx::hostrequests::SharedWait w;
    CHECK (w.limit (1, 10000) == 10000 && w.limit (0, 10000) == 10000);
    w.timedOut (1, 10000.0);
    CHECK (w.limit (1, 10000) == 0);                                  // the next one of this save
    CHECK (w.limit (2, 10000) == 10000 && w.limit (0, 10000) == 10000); // another save, and a plugin read alone
    w.timedOut (1, 0.0);
    CHECK (w.limit (1, 60000) == 50000); // (one known to need longer gets the rest of its own time)
    w.answered();
    CHECK (w.limit (1, 10000) == 10000); // the process goes on
    w.timedOut (2, 4000.0);
    CHECK (w.limit (2, 10000) == 6000 && w.limit (1, 10000) == 10000);
}

namespace
{
struct Midi192a
{
    int offset = -1;
    std::uint8_t size = 0, bytes[3] {};
};
// what `room` events a block give back at a time, as hex bytes: "c0 05 b0 07 64"
std::string missed192a (std::initializer_list<std::initializer_list<int>> events, int room = 512, int blocks = 1, bool keys = false)
{
    lynx::MissedMidi m;
    for (const auto& e : events)
    {
        std::vector<std::uint8_t> bytes (e.begin(), e.end());
        m.keep (bytes.data(), (int) bytes.size(), keys);
    }
    std::string out;
    for (int b = 0; b < blocks; ++b)
    {
        std::vector<Midi192a> given ((std::size_t) room);
        const auto n = m.give (given.data(), room);
        for (int i = 0; i < n; ++i)
            for (int k = 0; k < given[(std::size_t) i].size; ++k)
            {
                char hex[4];
                std::snprintf (hex, sizeof (hex), "%02x", given[(std::size_t) i].bytes[k]);
                out += (out.empty() ? "" : " ") + std::string (hex);
            }
    }
    return out;
}
} // namespace

TEST (host192a_a_late_plugin_hears_the_last_program_and_pressure)
{
    CHECK (missed192a ({ { 0xc0, 5 } }) == "c0 05");
    CHECK (missed192a ({ { 0xc0, 5 }, { 0xc3, 1 }, { 0xc0, 9 } }) == "c0 09 c3 01");
    CHECK (missed192a ({ { 0xd2, 100 }, { 0xd2, 0 } }) == "d2 00");
    CHECK (missed192a ({ { 0x90, 60, 100 }, { 0xa0, 60, 50 }, { 0xf8 } }) == ""); // (a key pressed meanwhile does not sound late)
}

TEST (host192a_a_late_plugin_hears_them_in_the_order_they_came)
{
    // a program goes to the bank that was chosen when it came
    CHECK (missed192a ({ { 0xb0, 0, 1 }, { 0xb0, 32, 2 }, { 0xc0, 5 } }) == "b0 00 01 b0 20 02 c0 05");
    CHECK (missed192a ({ { 0xb0, 0, 1 }, { 0xb0, 32, 2 }, { 0xc0, 5 }, { 0xb0, 0, 3 } }) == "b0 20 02 b0 00 01 c0 05 b0 00 03");
    CHECK (missed192a ({ { 0xb0, 0, 1 }, { 0xc0, 5 }, { 0xb0, 0, 3 }, { 0xc0, 6 } }) == "b0 00 03 c0 06");
    // a controller moved after the program is not undone by it, one before it is not put on top of it
    CHECK (missed192a ({ { 0xb0, 74, 10 }, { 0xc0, 5 }, { 0xb0, 7, 90 } }) == "b0 4a 0a c0 05 b0 07 5a");
    CHECK (missed192a ({ { 0xb0, 7, 10 }, { 0xc0, 5 }, { 0xb0, 7, 90 } }) == "c0 05 b0 07 5a");
    // a registered parameter: its number (101, 100) before its value (6)
    CHECK (missed192a ({ { 0xb0, 101, 0 }, { 0xb0, 100, 0 }, { 0xb0, 6, 12 } }) == "b0 65 00 b0 64 00 b0 06 0c");
    // a key let go of under the pedal is held by the pedal
    CHECK (missed192a ({ { 0xb0, 64, 127 }, { 0x80, 60, 0 } }) == "b0 40 7f 80 3c 40");
    CHECK (missed192a ({ { 0x90, 60, 0 }, { 0xe1, 1, 64 }, { 0xd0, 3 } }) == "80 3c 40 d0 03 e1 01 40");
}

TEST (host192a_a_plugin_that_works_is_told_from_one_that_hangs)
{
    using namespace lynx::scanpolicy;
    ChildWatch w (30000, 30000, 300000, false);
    CHECK (! w.works (0));
    ChildActivity a;
    for (int ms = 500; ms <= 310000; ms += 500)
    {
        a.cpuMs += 400;
        w.report (ms, a);
    }
    CHECK (w.works (310000) && w.expired (310000)); // (past the cap, and at work: a progress window goes on waiting)
    CHECK (w.works (339000) && ! w.works (341000) && w.expired (341000));
}

TEST (host192a_a_key_held_since_a_set_up_sounds_after_it)
{
    const auto during = [] (std::initializer_list<std::initializer_list<int>> events) { return missed192a (events, 512, 1, true); };
    CHECK (during ({ { 0x90, 60, 100 } }) == "90 3c 64");
    CHECK (during ({ { 0x90, 60, 100 }, { 0x80, 60, 0 } }) == "80 3c 40"); // (let go of meanwhile: it does not sound late)
    CHECK (during ({ { 0x80, 60, 0 }, { 0x91, 60, 1 }, { 0x91, 62, 127 } }) == "80 3c 40 91 3c 01 91 3e 7f");
    CHECK (during ({ { 0x90, 60, 100 }, { 0xb0, 123, 0 } }) == "90 3c 64 b0 7b 00"); // (all notes off came after it)
    // the pedal, the pitch bend and the end of a note from before the set-up arrive too, in their order
    CHECK (during ({ { 0xb0, 64, 127 }, { 0x90, 60, 100 }, { 0xe0, 0, 80 }, { 0x80, 48, 0 }, { 0xe0, 1, 90 } }) == "b0 40 7f 90 3c 64 80 30 40 e0 01 5a");
    CHECK (during ({ { 0x90, 60, 100 }, { 0xa0, 60, 10 }, { 0xa0, 60, 50 }, { 0xa1, 127, 1 } }) == "90 3c 64 a0 3c 32 a1 7f 01"); // (each key's pressure)
    CHECK (during ({ { 0x90, 60, 100 }, { 0xa0, 60, 50 }, { 0x80, 60, 0 } }) == "80 3c 40");
    CHECK (during ({ { 0xb0, 64, 127 }, { 0xb0, 64, 0 }, { 0x90, 60, 100 } }) == "b0 40 00 90 3c 64");
}

TEST (host192a_what_does_not_fit_a_block_comes_with_the_next)
{
    CHECK (missed192a ({ { 0xb0, 0, 1 }, { 0xc0, 5 }, { 0xb0, 0, 3 }, { 0xd0, 7 } }, 1, 6) == "b0 00 01 c0 05 b0 00 03 d0 07");
    CHECK (missed192a ({ { 0xc0, 5 } }, 0, 1) == "");
}

TEST (host192a_late_plugins_share_the_time_until_the_block_is_due)
{
    using namespace lynx::livedeadline;
    constexpr double block64 = 1000.0 * 64 / 48000.0, block512 = 1000.0 * 512 / 48000.0;
    const auto same = [] (double a, double b) { return std::abs (a - b) < 1.0e-9; };
    CHECK (same (callbackMs (block64), 5.0) && same (callbackMs (block512), 16.0));
    const std::int64_t start = 1000000000, due = after (start, callbackMs (block512));
    CHECK (waitMs (due, start, block512) == 16);
    CHECK (waitMs (due, after (start, 10.0), block512) == 6); // (the first late one took 10 ms: the next has the rest)
    CHECK (waitMs (due, after (start, 16.0), block512) == 1 && waitMs (due, after (start, 40.0), block512) == 1);
    CHECK (waitMs (due, start, 1000.0 * 40 / 48000.0) == 16); // (a piece before a loop's wrap has the whole block's time)
    CHECK (waitMs (0, start, block512) == 16 && waitMs (0, start, block64) == 5); // (a block on its own)
    // the render-ahead thread: what its ring holds, less a block; an empty one leaves what the callback has
    CHECK (same (aheadMs (16 * block64, block64), 15 * block64));
    CHECK (same (aheadMs (0.0, block64), 5.0) && same (aheadMs (block512, block512), 16.0));
    patient() = true;
    CHECK (same (callbackMs (block64), 500.0) && waitMs (0, start, block64) == 500);
    patient() = false;
}

// Round 192a (issue #556): a plugin that gets a process of its own loads there while LYNX's window goes on, but only in an edit
// that says so (AudioEngine::editSongBesideLoads, editSongOrCancel, editSongStructural). An effect dropped on a Mixer slot went
// through the plain editSong, and the window stood still for the whole load. So: no part of the interface brings one in with that.
TEST (loadaside192a_the_interface_brings_no_plugin_in_with_the_plain_edit)
{
    const std::vector<std::string> brings { "insertEffectAt", "pasteEffect", "duplicateEffect", "importClips", "importChannels", "duplicateTrack (", "replaceGenerator",
                                            "applyMixerTrackState", "uniqueClonesChannels", "cloneChannel", "= InstrumentKind::plugin;", "= EffectKind::plugin;", "] = fx;" };
    const std::vector<std::string> testSources { "Test.cpp", "Check.h", "Check.cpp", "Check.inc", "Shot.cpp", "Storm.cpp" };
    auto files = 0, edits = 0;
    for (const auto& entry : std::filesystem::directory_iterator ("src/ui"))
    {
        const auto name = entry.path().filename().string();
        const auto ext = entry.path().extension();
        if ((ext != ".cpp" && ext != ".h") || std::any_of (testSources.begin(), testSources.end(), [&name] (const std::string& c) { return name.size() > c.size() && name.ends_with (c); }))
            continue;
        ++files;
        std::ifstream in (entry.path(), std::ios::binary);
        const std::string text ((std::istreambuf_iterator<char> (in)), {});
        for (auto at = text.find ("editSong ("); at != std::string::npos; at = text.find ("editSong (", at + 1))
        {
            if (at > 0 && (std::isalnum ((unsigned char) text[at - 1]) || text[at - 1] == '_'))
                continue;
            ++edits;
            auto end = at + 10;
            for (auto depth = 1; depth > 0 && end < text.size(); ++end)
                depth += text[end] == '(' ? 1 : text[end] == ')' ? -1 : 0;
            const auto body = text.substr (at, end - at);
            if (body.find ("sharedPluginRef") != std::string::npos) // (a live session's plugin: its host plays it)
                continue;
            for (const auto& b : brings)
            {
                CHECK (body.find (b) == std::string::npos);
                if (body.find (b) != std::string::npos)
                    std::printf ("  %s:%d brings a plugin in (%s) with the plain editSong\n", name.c_str(), (int) std::count (text.begin(), text.begin() + (std::ptrdiff_t) at, '\n') + 1, b.c_str());
            }
        }
    }
    CHECK (files > 100 && edits > 500);
}

// Round 192a (Q88; FL Studio 2026.1.7, measured 12-28): a generator replaced while its note is held is cut at once, and the new one
// takes the note over without another press; one that still loads takes it when it is there. A rebuild of the same generator does not.
namespace heldnotes192a
{
struct Recorder : lynx::Instrument
{
    std::vector<std::pair<int, float>> ons;
    std::vector<int> offs;
    void prepare (double) noexcept override {}
    void noteOn (int key, float velocity) noexcept override { ons.push_back ({ key, velocity }); }
    void noteOff (int key) noexcept override { offs.push_back (key); }
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
};
struct Loader final : Recorder
{
    bool stillLoads() const noexcept override { return true; }
};
} // namespace heldnotes192a

TEST (heldnotes192a_a_replaced_generator_hands_its_held_notes_over)
{
    using namespace lynx;
    using heldnotes192a::Recorder;
    auto song = Song::makeDefault();
    song.playlist.clear();
    song.mode = PlayMode::pattern;
    song.channels.clear();
    ChannelDef c;
    c.instrument = InstrumentKind::plugin;
    c.plugin.id = "old";
    song.channels.push_back (c);
    for (auto& p : song.patterns)
        p.notes.clear();
    Note held, over;
    held.length = 64 * ticksPerStep;
    held.key = 60;
    held.velocity = 0.6f;
    held.pan = 0.25f;
    over.length = ticksPerStep / 2; // (ended before the swap)
    over.key = 67;
    song.patterns[0].notes.push_back (held);
    song.patterns[0].notes.push_back (over);

    std::shared_ptr<Recorder> now; // the last instrument made
    RackState::Factories factories;
    factories.pluginInstruments = [&now] (const PluginRef&, double) { return now = std::make_shared<Recorder>(); };
    constexpr double rate = 48000.0;
    constexpr int frames = 256;
    RackRenderer renderer;
    renderer.prepare (rate, frames);
    std::vector<float> l (frames), r (frames);
    auto tick = 0.0;
    const auto play = [&] (const RackState& state, int blocks) {
        for (int i = 0; i < blocks; ++i, tick += frames * state.song.bpm / 60.0 * ppq / rate)
            renderer.process (&state, true, tick, frames, l.data(), r.data());
    };
    const auto first = RackState::build (song, nullptr, rate, factories);
    const auto old = now;
    play (*first, 40);
    CHECK (old->ons.size() == 2 && old->offs.size() == 1 && old->offs[0] == 67);

    // another one that is there at once
    song.channels[0].plugin.id = "new";
    const auto second = RackState::build (song, first.get(), rate, factories);
    const auto fresh = now;
    CHECK (fresh != old);
    play (*second, 2);
    CHECK (fresh->ons.size() == 1);
    if (! fresh->ons.empty())
        CHECK (fresh->ons[0].first == 60 && std::abs (fresh->ons[0].second - old->ons[0].second) < 1.0e-6f);
    play (*second, 20);
    CHECK (fresh->ons.size() == 1); // (once)
    CHECK (old->ons.size() == 2);   // (the old one hears nothing more)

    // one that loads first: it gets the note when it is there
    song.channels[0].plugin.id = "slow";
    factories.loadingInstruments = [] (const PluginRef&, double) { return std::make_shared<heldnotes192a::Loader>(); };
    const auto loading = RackState::build (song, second.get(), rate, factories);
    play (*loading, 20);
    factories.loadingInstruments = nullptr;
    factories.rebuildPlugin = [] (const PluginRef&) { return true; };
    const auto third = RackState::build (song, loading.get(), rate, factories);
    const auto there = now;
    CHECK (there != fresh);
    play (*third, 4);
    CHECK (there->ons.size() == 1 && there->ons[0].first == 60);

    // the same generator built again (its wrapper's settings, say) starts nothing
    const auto again = RackState::build (song, third.get(), rate, factories);
    const auto same = now;
    CHECK (same != there);
    play (*again, 20);
    CHECK (same->ons.empty());

    // ... nor does one whose channel is muted, or that comes after the note's end
    factories.rebuildPlugin = nullptr;
    song.channels[0].muted = true;
    song.channels[0].plugin.id = "muted";
    const auto quiet = RackState::build (song, again.get(), rate, factories);
    play (*quiet, 4);
    CHECK (now->ons.empty());
}

TEST (host192a_a_plugins_window_has_a_largest_size)
{
    using lynx::hostedsize::longestSide;
    CHECK (longestSide (3840, 1.0) == 7680);  // twice the largest screen
    CHECK (longestSide (1920, 2.0) == 3840);  // the same screen at a scale of 200 %
    CHECK (longestSide (800, 1.0) == 4096);   // a small screen: a view may still be larger than two of them
    CHECK (longestSide (0, 1.0) == 4096);     // no screen known
    CHECK (longestSide (20000, 1.0) == 16384);
    CHECK (longestSide (2000000000, 0.0) == 16384);
    CHECK (longestSide (15360, 2.0) == 8192); // never more than 16384 pixels
}
