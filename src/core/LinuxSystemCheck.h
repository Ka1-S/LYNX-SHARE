#pragma once

// Round 197a (research row 2, "Linux system check"; LYNX's own, FL Studio has no Linux build): Help › Check this Linux
// system... and the button under Settings › Audio's real-time line. It READS how this Linux system is set up for audio
// and says, in plain words, what could be better and how; it never changes anything (every fix is a command shown for
// the user to copy and run, or not).
//
// This header is the rules only (no JUCE, no files): `Facts` is what platform/LinuxSystemCheck.cpp read from /proc, /sys,
// getrlimit and PipeWire; `evaluate` turns them into rows; the parsers take the text of those files, so the core tests
// check every case with made-up contents.
//
// Rows: the audio thread's priority (what LinuxRealtime got), the real-time limit (RLIMIT_RTPRIO) and the audio group, the
// locked-memory limit (RLIMIT_MEMLOCK: the sampler locks large libraries in RAM, engine/SampleLibrary.cpp), the CPU
// frequency governor, PipeWire's graph (quantum, its limits, a forced quantum or rate) against LYNX's buffer and rate,
// vm.swappiness and the kernel's preemption.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif

namespace lynx::syscheck
{
inline constexpr std::int64_t unlimited = -2; // a limit of RLIM_INFINITY
inline constexpr std::int64_t unknownLimit = -1;

struct Facts
{
    // the audio thread (lynx::rt::status / describe)
    enum class Thread { unknown, realtime, denied };
    Thread thread = Thread::unknown;
    std::string threadDetail;          // "RealtimeKit, priority 20"
    bool rtkitInstalled = false;       // rtkit-daemon found in a usual place

    std::int64_t rtprioSoft = unknownLimit, rtprioHard = unknownLimit;
    std::int64_t memlockSoft = unknownLimit; // bytes, or `unlimited`
    std::string user;
    bool audioGroupExists = false, inAudioGroup = false;
    bool realtimeGroupExists = false, inRealtimeGroup = false; // Arch's realtime-privileges

    std::vector<std::string> governors; // one per CPU that has cpufreq (empty: no cpufreq here, e.g. a virtual machine)
    std::string cpufreqDriver;          // scaling_driver of cpu0: "intel_pstate", "amd-pstate-epp", "acpi-cpufreq"...

    int swappiness = -1;
    std::string kernelVersion;          // uname -v: "#1 SMP PREEMPT_DYNAMIC ..."
    bool realtimeKernel = false;        // /sys/kernel/realtime is 1
    std::string preemptMode;            // the selected mode of /sys/kernel/debug/sched/preempt or preempt= on the command line
    bool threadirqs = false;            // "threadirqs" on the kernel command line

    // LYNX's audio device
    std::string driver;                 // the device type: "PipeWire", "JACK", "ALSA"...; empty = no device open
    int buffer = 0, rate = 0;           // what LYNX's device runs at

    // PipeWire's graph (clock.* of the "settings" metadata); pipewire false = no PipeWire daemon answered
    bool pipewire = false;
    int pwRate = 0, pwQuantum = 0, pwMinQuantum = 0, pwMaxQuantum = 0, pwForceQuantum = 0, pwForceRate = 0;
    int pwRunningQuantum = 0;           // the quantum LYNX's PipeWire stream saw in its last cycle (0: not known)
};

struct Row
{
    enum class Level { ok, advice, info };
    Level level = Level::info;
    std::string id;                     // stable, for tests and the report: "thread", "rtprio", "memlock", "governor"...
    const char* title = "";             // TR_NOOP
    std::string value;                  // the fact as read, untranslated ("SCHED_FIFO 20 (RLIMIT_RTPRIO)", "rtprio 0")
    const char* text = "";              // TR_NOOP, may hold {0}, {1}...
    std::vector<std::string> args;
    std::string commands;               // what the user may run (several lines); empty = nothing to run
};

inline std::string trimmed (std::string_view s)
{
    const auto a = s.find_first_not_of (" \t\r\n");
    if (a == std::string_view::npos)
        return {};
    return std::string (s.substr (a, s.find_last_not_of (" \t\r\n") - a + 1));
}

// "Max realtime priority  0  0" / "Max locked memory  8388608  8388608  bytes" lines of /proc/self/limits: soft, hard
// (`unlimited` for "unlimited"); false when the line is missing
inline bool parseLimit (std::string_view limitsText, std::string_view name, std::int64_t& soft, std::int64_t& hard)
{
    std::istringstream in { std::string (limitsText) };
    std::string line;
    while (std::getline (in, line))
    {
        if (line.rfind (std::string (name), 0) != 0)
            continue;
        std::istringstream rest (line.substr (name.size()));
        std::string a, b;
        rest >> a >> b;
        const auto value = [] (const std::string& s, std::int64_t& out) {
            if (s == "unlimited")
                return (out = unlimited), true;
            if (s.empty() || s.find_first_not_of ("0123456789") != std::string::npos)
                return false;
            out = (std::int64_t) std::strtoll (s.c_str(), nullptr, 10);
            return true;
        };
        return value (a, soft) && value (b, hard);
    }
    return false;
}

// /sys/kernel/debug/sched/preempt: "none voluntary (full) lazy" -> "full"; a plain word stays as it is
inline std::string selectedPreempt (std::string_view text)
{
    const auto open = text.find ('('), close = text.find (')');
    if (open != std::string_view::npos && close != std::string_view::npos && close > open)
        return std::string (text.substr (open + 1, close - open - 1));
    return trimmed (text);
}

// the kernel command line's preempt=<mode> and threadirqs
inline void parseCmdline (std::string_view cmdline, std::string& preempt, bool& threadirqs)
{
    std::istringstream in { std::string (cmdline) };
    std::string word;
    while (in >> word)
    {
        if (word == "threadirqs")
            threadirqs = true;
        else if (word.rfind ("preempt=", 0) == 0 && preempt.empty())
            preempt = word.substr (8);
    }
}

// "user : user adm audio" (id -nG-style list) -> whether `group` is one of them
inline bool hasWord (std::string_view list, std::string_view word)
{
    std::istringstream in { std::string (list) };
    std::string w;
    while (in >> w)
        if (w == word)
            return true;
    return false;
}

inline std::string bytesText (std::int64_t bytes)
{
    if (bytes == unlimited)
        return "unlimited";
    if (bytes < 0)
        return "?";
    if (bytes >= (std::int64_t) 1 << 30)
        return std::to_string (bytes >> 30) + " GiB";
    if (bytes >= (std::int64_t) 1 << 20)
        return std::to_string (bytes >> 20) + " MiB";
    return std::to_string (bytes >> 10) + " KiB";
}

inline constexpr std::int64_t memlockWanted = (std::int64_t) 512 << 20; // below this, big sample libraries are read, not locked

inline std::string limitsFix (bool memlockToo)
{
    std::string s = "sudo usermod -aG audio \"$USER\"\n"
                    "echo '@audio - rtprio 95' | sudo tee /etc/security/limits.d/95-lynx-audio.conf\n";
    if (memlockToo)
        s += "echo '@audio - memlock unlimited' | sudo tee -a /etc/security/limits.d/95-lynx-audio.conf\n";
    return s + "# then log out and in again";
}

inline std::vector<Row> evaluate (const Facts& f)
{
    std::vector<Row> rows;
    using L = Row::Level;
    const auto add = [&rows] (L level, std::string id, const char* title, std::string value, const char* text, std::vector<std::string> args = {},
                              std::string commands = {}) {
        Row r;
        r.level = level;
        r.id = std::move (id);
        r.title = title;
        r.value = std::move (value);
        r.text = text;
        r.args = std::move (args);
        r.commands = std::move (commands);
        rows.push_back (std::move (r));
    };
    const auto rtLimitOk = f.rtprioHard == unlimited || f.rtprioHard > 0;

    // 1. the audio thread
    if (f.thread == Facts::Thread::realtime)
        add (L::ok, "thread", TR_NOOP ("Audio thread"), f.threadDetail, TR_NOOP ("Runs with real-time priority."));
    else if (f.thread == Facts::Thread::denied)
        add (L::advice, "thread", TR_NOOP ("Audio thread"), "normal priority",
             f.rtkitInstalled ? TR_NOOP ("Runs at normal priority, so the sound breaks up more easily under load. RealtimeKit is installed but did not "
                                         "allow it: allow real-time priority through the audio group (commands below).")
                              : TR_NOOP ("Runs at normal priority, so the sound breaks up more easily under load. Install RealtimeKit (the package is "
                                         "usually called rtkit), or allow real-time priority through the audio group (commands below)."),
             {}, rtLimitOk ? std::string() : limitsFix (false));
    else
        add (L::info, "thread", TR_NOOP ("Audio thread"), "-", TR_NOOP ("Not known yet: no audio device has played since LYNX SHARE started. "
                                                                         "Open an audio device in Settings › Audio, play a moment, then check again."));

    // 2. the real-time limit and the audio group
    {
        auto value = "rtprio " + (f.rtprioHard == unlimited ? std::string ("unlimited") : f.rtprioHard < 0 ? std::string ("?") : std::to_string (f.rtprioHard));
        if (f.audioGroupExists)
            value += f.inAudioGroup ? ", in group audio" : ", not in group audio";
        if (f.realtimeGroupExists)
            value += f.inRealtimeGroup ? ", in group realtime" : ", not in group realtime";
        if (f.rtprioHard < 0 && f.rtprioHard != unlimited)
            add (L::info, "rtprio", TR_NOOP ("Real-time limit"), value, TR_NOOP ("Could not be read."));
        else if (rtLimitOk)
            add (L::ok, "rtprio", TR_NOOP ("Real-time limit"), value, TR_NOOP ("Programs you start may ask for real-time priority themselves (as JACK does)."));
        else if (f.thread == Facts::Thread::realtime)
            add (L::ok, "rtprio", TR_NOOP ("Real-time limit"), value, TR_NOOP ("No limit of your own, but the audio thread got real-time priority another way "
                                                                               "(RealtimeKit, the desktop portal or the driver): nothing to do."));
        else
            add (L::advice, "rtprio", TR_NOOP ("Real-time limit"), value,
                 f.inAudioGroup ? TR_NOOP ("You are in the audio group, but it has no real-time limit (or you have not logged in again since joining it).")
                                : TR_NOOP ("Your account may not ask for real-time priority. The usual way (as for JACK) is the audio group with an rtprio limit. "
                                           "Some systems name it differently: Arch's realtime-privileges package uses the realtime group, and Debian / Ubuntu ask "
                                           "\"Enable realtime process priority?\" in sudo dpkg-reconfigure jackd2."),
                 {}, limitsFix (f.memlockSoft != unlimited && f.memlockSoft >= 0 && f.memlockSoft < memlockWanted));
    }

    // 3. locked memory
    if (f.memlockSoft == unknownLimit)
        add (L::info, "memlock", TR_NOOP ("Locked-memory limit"), "?", TR_NOOP ("Could not be read."));
    else if (f.memlockSoft == unlimited || f.memlockSoft >= memlockWanted)
        add (L::ok, "memlock", TR_NOOP ("Locked-memory limit"), bytesText (f.memlockSoft), TR_NOOP ("Large sample libraries can be kept locked in RAM."));
    else
        add (L::info, "memlock", TR_NOOP ("Locked-memory limit"), bytesText (f.memlockSoft),
             TR_NOOP ("Small: large sample libraries are read into RAM instead of being locked there. They sound the same; with little free RAM "
                      "the system may swap them out and playback can stutter. Raise it with the audio group's memlock line."),
             {}, "echo '@audio - memlock unlimited' | sudo tee -a /etc/security/limits.d/95-lynx-audio.conf\n# then log out and in again");

    // 4. the CPU governor
    if (f.governors.empty())
        add (L::info, "governor", TR_NOOP ("CPU frequency governor"), "-", TR_NOOP ("This system does not show one (a virtual machine, or a fixed clock)."));
    else
    {
        std::vector<std::string> kinds;
        for (const auto& g : f.governors)
            if (std::find (kinds.begin(), kinds.end(), g) == kinds.end())
                kinds.push_back (g);
        std::string value;
        for (const auto& k : kinds)
            value += (value.empty() ? "" : ", ") + k;
        if (! f.cpufreqDriver.empty())
            value += " (" + f.cpufreqDriver + ")";
        const auto all = [&] (std::string_view g) { return std::all_of (f.governors.begin(), f.governors.end(), [g] (const std::string& x) { return x == g; }); };
        const auto any = [&] (std::string_view g) { return std::any_of (f.governors.begin(), f.governors.end(), [g] (const std::string& x) { return x == g; }); };
        const auto pstate = f.cpufreqDriver.rfind ("intel_pstate", 0) == 0 || f.cpufreqDriver.rfind ("amd-pstate", 0) == 0
                         || f.cpufreqDriver.rfind ("intel_cpufreq", 0) == 0;
        const std::string fix = "sudo cpupower frequency-set -g performance   # until the next start\n"
                                "powerprofilesctl set performance            # on desktops with power-profiles-daemon";
        // (schedutil follows the scheduler's load at once, with any driver: fine for audio; a CI runner's intel_cpufreq showed it)
        if (all ("performance") || all ("schedutil"))
            add (L::ok, "governor", TR_NOOP ("CPU frequency governor"), value, TR_NOOP ("The CPU speeds up quickly when the audio needs it."));
        else if (any ("powersave") && pstate)
            add (L::info, "governor", TR_NOOP ("CPU frequency governor"), value,
                 TR_NOOP ("The CPU's own driver raises the clock under load, which suits most work. If small buffers still drop out, the performance "
                          "governor (or the Performance power profile) while making music can help."), {}, fix);
        else
            add (L::advice, "governor", TR_NOOP ("CPU frequency governor"), value,
                 TR_NOOP ("The CPU may stay slow while the audio needs it, which causes dropouts at small buffers. Use the performance governor (or the "
                          "Performance power profile) while making music."), {}, fix);
    }

    // 5. PipeWire's graph against LYNX's buffer and rate
    if (! f.pipewire)
        add (L::info, "pipewire", TR_NOOP ("PipeWire"), "-", TR_NOOP ("No PipeWire daemon answered."));
    else
    {
        const auto graph = "quantum " + std::to_string (f.pwQuantum) + " (" + std::to_string (f.pwMinQuantum) + "-" + std::to_string (f.pwMaxQuantum) + ")"
                         + (f.pwForceQuantum > 0 ? ", forced " + std::to_string (f.pwForceQuantum) : std::string())
                         + ", rate " + std::to_string (f.pwRate) + (f.pwForceRate > 0 ? ", forced " + std::to_string (f.pwForceRate) : std::string())
                         + (f.pwRunningQuantum > 0 ? ", runs " + std::to_string (f.pwRunningQuantum) : std::string());
        const auto viaPipeWire = f.driver == "PipeWire" || f.driver == "JACK";
        const auto b = std::to_string (f.buffer), r = std::to_string (f.rate);
        if (f.driver.empty() || f.buffer <= 0)
            add (L::info, "pipewire", TR_NOOP ("PipeWire"), graph, TR_NOOP ("No audio device of LYNX SHARE is open, so there is nothing to compare."));
        else if (f.driver == "ALSA")
            add (L::advice, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("PipeWire runs, but LYNX SHARE uses ALSA directly: the sound card may be busy, and other programs go silent while LYNX "
                          "SHARE holds it. Choose the PipeWire driver in Settings › Audio unless you need ALSA on purpose."));
        else if (! viaPipeWire)
            add (L::info, "pipewire", TR_NOOP ("PipeWire"), graph, TR_NOOP ("LYNX SHARE does not use PipeWire now (driver {0})."), { f.driver });
        else if (f.pwForceQuantum > 0 && f.pwForceQuantum != f.buffer)
            add (L::advice, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("PipeWire is forced to {0} frames (clock.force-quantum), so LYNX SHARE's buffer of {1} has no effect. Clear the forced value, or "
                          "set it to the buffer you want."), { std::to_string (f.pwForceQuantum), b },
                 "pw-metadata -n settings 0 clock.force-quantum 0      # PipeWire follows the programs again\n"
                 "pw-metadata -n settings 0 clock.force-quantum " + b + "    # or: always " + b + " frames");
        else if (f.pwMinQuantum > 0 && f.buffer < f.pwMinQuantum)
            add (L::advice, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("LYNX SHARE asks for {0} frames, but PipeWire never goes below {1} (clock.min-quantum): the sound comes later than the buffer "
                          "says. Lower PipeWire's minimum, or choose a buffer of {1} or more."), { b, std::to_string (f.pwMinQuantum) },
                 "pw-metadata -n settings 0 clock.min-quantum " + b + "   # until PipeWire restarts");
        else if (f.pwMaxQuantum > 0 && f.buffer > f.pwMaxQuantum)
            add (L::advice, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("LYNX SHARE asks for {0} frames, but PipeWire never goes above {1} (clock.max-quantum): it runs smaller cycles than the buffer "
                          "you chose. Raise PipeWire's maximum, or choose a buffer of {1} or less."), { b, std::to_string (f.pwMaxQuantum) },
                 "pw-metadata -n settings 0 clock.max-quantum " + b + "   # until PipeWire restarts");
        else if (f.pwRunningQuantum > 0 && f.pwRunningQuantum != f.buffer)
            add (L::info, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("PipeWire runs {0} frames while LYNX SHARE asks for {1}: another program asks for a different size, and PipeWire runs the "
                          "smallest one asked. LYNX SHARE works in its own block size either way."), { std::to_string (f.pwRunningQuantum), b });
        else if (f.pwRunningQuantum <= 0) // (the stream has not had a cycle yet: nothing to say about what it runs)
            add (L::info, "pipewire", TR_NOOP ("PipeWire"), graph,
                 TR_NOOP ("LYNX SHARE's stream has not played yet, so what PipeWire runs for it is not known. Play a moment, then check again."));
        else
            add (L::ok, "pipewire", TR_NOOP ("PipeWire"), graph, TR_NOOP ("Runs the buffer LYNX SHARE asks for ({0} frames)."), { b });

        const auto graphRate = f.pwForceRate > 0 ? f.pwForceRate : f.pwRate;
        if (viaPipeWire && f.rate > 0 && graphRate > 0 && graphRate != f.rate)
            add (L::info, "pwrate", TR_NOOP ("PipeWire sample rate"), std::to_string (graphRate) + " / " + r,
                 TR_NOOP ("PipeWire runs at {0} Hz and LYNX SHARE at {1} Hz, so PipeWire converts the rate (a little more CPU and latency). Let "
                          "PipeWire switch to {1} Hz, or choose {0} Hz in Settings › Audio."), { std::to_string (graphRate), r },
                 "pw-metadata -n settings 0 clock.force-rate " + r + "   # until PipeWire restarts; 0 = automatic again");
    }

    // 6. swappiness
    if (f.swappiness > 10)
        add (L::info, "swappiness", TR_NOOP ("Swappiness"), "vm.swappiness " + std::to_string (f.swappiness),
             TR_NOOP ("The system moves idle memory to disk early. With little RAM a low value (10) keeps samples and plugins in memory."), {},
             "sudo sysctl vm.swappiness=10   # until the next start\necho 'vm.swappiness=10' | sudo tee /etc/sysctl.d/90-lynx-audio.conf");
    else if (f.swappiness >= 0)
        add (L::ok, "swappiness", TR_NOOP ("Swappiness"), "vm.swappiness " + std::to_string (f.swappiness), TR_NOOP ("Memory stays in RAM as long as it can."));

    // 7. kernel preemption
    {
        const auto& v = f.kernelVersion;
        const auto mode = f.preemptMode;
        std::string value = f.realtimeKernel || v.find ("PREEMPT_RT") != std::string::npos ? "PREEMPT_RT"
                          : ! mode.empty()                                              ? "preempt " + mode
                          : v.find ("PREEMPT_DYNAMIC") != std::string::npos              ? "PREEMPT_DYNAMIC"
                          : v.find ("PREEMPT ") != std::string::npos || (v.size() >= 7 && v.compare (v.size() - 7, 7, "PREEMPT") == 0) ? "PREEMPT"
                                                                                         : "-";
        if (f.threadirqs)
            value += ", threadirqs";
        if (value.rfind ("PREEMPT_RT", 0) == 0 || value.rfind ("preempt full", 0) == 0 || value.rfind ("preempt lazy", 0) == 0 || value.rfind ("PREEMPT,", 0) == 0
            || value == "PREEMPT")
            add (L::ok, "kernel", TR_NOOP ("Kernel"), value, TR_NOOP ("Preempts quickly: good for small buffers."));
        else
            add (L::info, "kernel", TR_NOOP ("Kernel"), value,
                 TR_NOOP ("Most work runs fine on this kernel. For very small buffers (64 frames or less) a low-latency kernel, or preempt=full on the "
                          "kernel command line, answers the audio sooner."));
    }
    return rows;
}

inline int adviceCount (const std::vector<Row>& rows)
{
    return (int) std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.level == Row::Level::advice; });
}

// the plain-text report (English rows as written: the window translates; this is what "Copy report" copies, so a reply in
// a forum reads the same in any language). `fill` puts the args into a text.
inline std::string fillArgs (std::string text, const std::vector<std::string>& args)
{
    for (std::size_t i = 0; i < args.size(); ++i)
    {
        const auto key = "{" + std::to_string (i) + "}";
        for (auto at = text.find (key); at != std::string::npos; at = text.find (key, at + args[i].size()))
            text.replace (at, key.size(), args[i]);
    }
    return text;
}

inline std::string report (const std::vector<Row>& rows, std::string_view header)
{
    std::string s (header);
    s += "\n";
    for (const auto& r : rows)
    {
        s += (r.level == Row::Level::ok ? "[ok]     " : r.level == Row::Level::advice ? "[advice] " : "[info]   ");
        s += std::string (r.title) + ": " + r.value + "\n         " + fillArgs (r.text, r.args) + "\n";
        if (! r.commands.empty())
        {
            std::istringstream in (r.commands);
            std::string line;
            while (std::getline (in, line))
                s += "           $ " + line + "\n";
        }
    }
    return s;
}
} // namespace lynx::syscheck
