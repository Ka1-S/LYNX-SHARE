// Round 197a (research row 2): the Linux system check's rules (core/LinuxSystemCheck.h), with made-up /proc and /sys texts
// and made-up facts. The window itself is checked by tests/round/syscheck197a.sh on a real Xvfb screen.

#include "core/LinuxSystemCheck.h"

namespace syscheck197a
{
inline const lynx::syscheck::Row* find (const std::vector<lynx::syscheck::Row>& rows, const char* id)
{
    for (const auto& r : rows)
        if (r.id == id)
            return &r;
    return nullptr;
}

// a well set-up machine: every row OK
inline lynx::syscheck::Facts good()
{
    lynx::syscheck::Facts f;
    f.thread = lynx::syscheck::Facts::Thread::realtime;
    f.threadDetail = "RealtimeKit, priority 20";
    f.rtprioSoft = f.rtprioHard = 95;
    f.memlockSoft = lynx::syscheck::unlimited;
    f.audioGroupExists = f.inAudioGroup = true;
    f.governors = { "performance", "performance" };
    f.cpufreqDriver = "acpi-cpufreq";
    f.swappiness = 10;
    f.kernelVersion = "#1 SMP PREEMPT_RT Thu Jan  1 00:00:00 UTC 2026";
    f.driver = "PipeWire";
    f.buffer = 256;
    f.rate = 48000;
    f.pipewire = true;
    f.pwRate = 48000;
    f.pwQuantum = 1024;
    f.pwMinQuantum = 32;
    f.pwMaxQuantum = 2048;
    f.pwRunningQuantum = 256;
    return f;
}
} // namespace syscheck197a

TEST (syscheck197a_parsers)
{
    using namespace lynx::syscheck;
    const char* limits = "Limit                     Soft Limit           Hard Limit           Units     \n"
                         "Max locked memory         8388608              8388608              bytes     \n"
                         "Max realtime priority     0                    95                             \n"
                         "Max realtime timeout      unlimited            unlimited            us        \n";
    std::int64_t soft = 7, hard = 7;
    CHECK (parseLimit (limits, "Max realtime priority", soft, hard));
    CHECK (soft == 0 && hard == 95);
    CHECK (parseLimit (limits, "Max locked memory", soft, hard));
    CHECK (soft == 8388608 && hard == 8388608);
    CHECK (parseLimit (limits, "Max realtime timeout", soft, hard));
    CHECK (soft == unlimited && hard == unlimited);
    CHECK (! parseLimit (limits, "Max nice priority", soft, hard));

    CHECK (selectedPreempt ("none voluntary (full) lazy\n") == "full");
    CHECK (selectedPreempt ("voluntary\n") == "voluntary");
    std::string preempt;
    bool irqs = false;
    parseCmdline ("BOOT_IMAGE=/vmlinuz root=UUID=x ro quiet splash threadirqs preempt=full", preempt, irqs);
    CHECK (preempt == "full" && irqs);
    CHECK (hasWord ("kauan adm audio sudo", "audio"));
    CHECK (! hasWord ("kauan adm audiox", "audio"));
    CHECK (bytesText (8388608) == "8 MiB" && bytesText (unlimited) == "unlimited" && bytesText ((std::int64_t) 2 << 30) == "2 GiB");
    CHECK (fillArgs ("{0} and {1}, {0}", { "a", "b" }) == "a and b, a");
}

TEST (syscheck197a_good_machine_has_no_advice)
{
    using namespace lynx::syscheck;
    const auto rows = evaluate (syscheck197a::good());
    CHECK (adviceCount (rows) == 0);
    for (const char* id : { "thread", "rtprio", "memlock", "governor", "pipewire", "swappiness", "kernel" })
    {
        const auto* r = syscheck197a::find (rows, id);
        CHECK (r != nullptr);
        if (r != nullptr && r->level != Row::Level::ok)
            std::printf ("  %s is not OK: %s\n", id, r->value.c_str());
        CHECK (r != nullptr && r->level == Row::Level::ok);
    }
    CHECK (syscheck197a::find (rows, "pwrate") == nullptr); // same rate: no row
    const auto text = report (rows, "header");
    CHECK (text.rfind ("header\n", 0) == 0);
    CHECK (text.find ("[ok]     Audio thread: RealtimeKit, priority 20") != std::string::npos);
    CHECK (text.find ("[advice]") == std::string::npos);
}

TEST (syscheck197a_each_problem_gives_advice_and_a_fix)
{
    using namespace lynx::syscheck;
    using T = Facts::Thread;
    {   // no real-time anywhere: thread + rtprio advice, with the limits.d lines (memlock too, as it is small)
        auto f = syscheck197a::good();
        f.thread = T::denied;
        f.rtprioSoft = f.rtprioHard = 0;
        f.inAudioGroup = false;
        f.memlockSoft = 8388608;
        const auto rows = evaluate (f);
        const auto* t = syscheck197a::find (rows, "thread");
        const auto* p = syscheck197a::find (rows, "rtprio");
        const auto* m = syscheck197a::find (rows, "memlock");
        CHECK (t != nullptr && t->level == Row::Level::advice && t->commands.find ("rtprio 95") != std::string::npos);
        CHECK (p != nullptr && p->level == Row::Level::advice && p->value == "rtprio 0, not in group audio");
        CHECK (p != nullptr && p->commands.find ("usermod -aG audio") != std::string::npos && p->commands.find ("memlock unlimited") != std::string::npos);
        CHECK (m != nullptr && m->level == Row::Level::info && m->value == "8 MiB");
    }
    {   // rtprio 0 but RealtimeKit gave the thread real-time: nothing to do
        auto f = syscheck197a::good();
        f.rtprioSoft = f.rtprioHard = 0;
        const auto* p = syscheck197a::find (evaluate (f), "rtprio");
        CHECK (p != nullptr && p->level == Row::Level::ok && p->commands.empty());
    }
    {   // ondemand governor: advice; intel_pstate's powersave: only a note
        auto f = syscheck197a::good();
        f.governors = { "ondemand", "ondemand" };
        auto rows = evaluate (f);
        CHECK (syscheck197a::find (rows, "governor")->level == Row::Level::advice);
        CHECK (syscheck197a::find (rows, "governor")->commands.find ("cpupower frequency-set -g performance") != std::string::npos);
        f.governors = { "powersave" };
        f.cpufreqDriver = "intel_pstate";
        rows = evaluate (f);
        CHECK (syscheck197a::find (rows, "governor")->level == Row::Level::info);
        CHECK (syscheck197a::find (rows, "governor")->value == "powersave (intel_pstate)");
        f.governors = { "schedutil", "schedutil" };
        f.cpufreqDriver = "intel_cpufreq";
        CHECK (syscheck197a::find (evaluate (f), "governor")->level == Row::Level::ok);
        f.governors.clear();
        CHECK (syscheck197a::find (evaluate (f), "governor")->level == Row::Level::info);
    }
    {   // PipeWire: forced quantum, a buffer under the minimum, over the maximum, another program's smaller quantum, another rate
        auto f = syscheck197a::good();
        f.pwForceQuantum = 1024;
        auto* r = syscheck197a::find (evaluate (f), "pipewire");
        CHECK (r != nullptr && r->level == Row::Level::advice && r->commands.find ("clock.force-quantum 0") != std::string::npos);
        f = syscheck197a::good();
        f.pwMinQuantum = 512;
        auto rows = evaluate (f);
        r = syscheck197a::find (rows, "pipewire");
        CHECK (r != nullptr && r->level == Row::Level::advice && r->commands.find ("clock.min-quantum 256") != std::string::npos);
        CHECK (r != nullptr && fillArgs (r->text, r->args).find ("never goes below 512") != std::string::npos);
        f = syscheck197a::good();
        f.buffer = 4096;
        f.pwRunningQuantum = 2048;
        r = syscheck197a::find (evaluate (f), "pipewire");
        CHECK (r != nullptr && r->level == Row::Level::advice && r->commands.find ("clock.max-quantum 4096") != std::string::npos);
        f = syscheck197a::good();
        f.pwRunningQuantum = 128;
        rows = evaluate (f);
        r = syscheck197a::find (rows, "pipewire");
        CHECK (r != nullptr && r->level == Row::Level::info && r->value.find ("runs 128") != std::string::npos);
        f = syscheck197a::good();
        f.pwRunningQuantum = 0; // (the stream has not run: never "runs the buffer asked")
        r = syscheck197a::find (evaluate (f), "pipewire");
        CHECK (r != nullptr && r->level == Row::Level::info && fillArgs (r->text, r->args).find ("not played yet") != std::string::npos);
        f = syscheck197a::good();
        f.pwRate = 44100;
        r = syscheck197a::find (evaluate (f), "pwrate");
        CHECK (r != nullptr && r->level == Row::Level::info && r->commands.find ("clock.force-rate 48000") != std::string::npos);
        f = syscheck197a::good();
        f.driver = "ALSA";
        CHECK (syscheck197a::find (evaluate (f), "pipewire")->level == Row::Level::advice);
        f.pipewire = false;
        CHECK (syscheck197a::find (evaluate (f), "pipewire")->level == Row::Level::info);
        f = syscheck197a::good();
        f.driver.clear();
        f.buffer = 0;
        CHECK (syscheck197a::find (evaluate (f), "pipewire")->level == Row::Level::info);
    }
    {   // swappiness 60 and a voluntary kernel: notes with the sysctl line
        auto f = syscheck197a::good();
        f.swappiness = 60;
        f.kernelVersion = "#38-Ubuntu SMP PREEMPT_DYNAMIC Fri Oct  2 2026";
        const auto rows = evaluate (f);
        CHECK (syscheck197a::find (rows, "swappiness")->level == Row::Level::info);
        CHECK (syscheck197a::find (rows, "swappiness")->commands.find ("vm.swappiness=10") != std::string::npos);
        CHECK (syscheck197a::find (rows, "kernel")->level == Row::Level::info);
        CHECK (syscheck197a::find (rows, "kernel")->value == "PREEMPT_DYNAMIC");
        f.preemptMode = "full";
        f.threadirqs = true;
        CHECK (syscheck197a::find (evaluate (f), "kernel")->level == Row::Level::ok);
        CHECK (syscheck197a::find (evaluate (f), "kernel")->value == "preempt full, threadirqs");
    }
    {   // nothing known about the thread yet: a note, never advice
        auto f = syscheck197a::good();
        f.thread = T::unknown;
        CHECK (syscheck197a::find (evaluate (f), "thread")->level == Row::Level::info);
    }
}

TEST (pipewire197a_stream_names_follow_the_project)
{
    // research row 11: node.name stays "LYNX" (not part of these); no project = exactly 0.1.35.1's names
    using lynx::prefs::pipewireNames;
    CHECK (pipewireNames ("", true).description == "LYNX" && pipewireNames ("", true).mediaName == "LYNX output");
    CHECK (pipewireNames ("", false).description == "LYNX (input)" && pipewireNames ("", false).mediaName == "LYNX input");
    CHECK (pipewireNames ("   ", true).description == "LYNX");
    CHECK (pipewireNames ("My song", true).description == "LYNX SHARE \xe2\x80\x93 My song");
    CHECK (pipewireNames ("My song", true).mediaName == "My song");
    CHECK (pipewireNames ("My song", false).description == "LYNX SHARE \xe2\x80\x93 My song (input)");
    CHECK (pipewireNames ("My song", false).mediaName == "My song (input)");
    CHECK (pipewireNames (" a\tb\n", true).mediaName == "a b"); // (control characters become spaces, the ends are trimmed)
}
