#include "platform/LinuxRealtime.h"
#include "core/RealtimePause.h"
#include "engine/SafeWrite.h"
#include "platform/CrashGuard.h"

#if JUCE_LINUX

 #include <array>
 #include <atomic>
 #include <cerrno>
 #include <cstring>
 #include <dlfcn.h>
 #include <fcntl.h>
 #include <pthread.h>
 #include <sched.h>
 #include <signal.h>
 #include <sys/resource.h>
 #include <sys/syscall.h>
 #include <thread>
 #include <unistd.h>

 #ifndef SCHED_RESET_ON_FORK
  #define SCHED_RESET_ON_FORK 0x40000000
 #endif

namespace lynx::rt
{
namespace
{
// --- the noted threads ------------------------------------------------------------------------------------------
struct Slot
{
    std::atomic<pid_t> tid { 0 };
    std::atomic<bool> device { false };
};
std::array<Slot, 64> slots;
std::atomic<int> epoch { 1 };
std::atomic<Status> deviceStatus { Status::unknown };
std::atomic<int> devicePriority { 0 };
std::atomic<bool> deviceNoted { false };

// --- the limit of a real-time thread (round 192a, issue #572) ---------------------------------------------------
// With RLIMIT_RTTIME the kernel looks at how long a real-time thread works without a pause: at the soft limit it sends SIGXCPU,
// at the hard one SIGKILL. RealtimeKit gives nobody a priority without that limit, so LYNX (limitRtTime) and PipeWire's library
// in this process (module-rt, when it asks RealtimeKit) set it, both of them the soft limit to the same value as the hard one,
// 200 ms: an audio thread that had more to do than time for that long ended LYNX without a word, no crash file, no step. JACK's
// library sets none. Now the soft limit always comes first; at it every real-time thread of the process goes back to normal
// priority for a while (the sound may break up, LYNX goes on). The hard limit is never raised.
struct Lowered
{
    std::atomic<pid_t> tid { 0 };
    std::atomic<int> priority { 0 };
};
std::array<Lowered, 128> lowered;
std::atomic<int> loweredCount { 0 };
std::atomic<bool> lowering { false }, gaveWay { false }, overloadToTell { false };
// message thread:
rtlimit::Pause givenWay;
bool limitGuard = true; // (test: false = as it was before)
int giveWaysForTest = 0;

// At the soft limit, a signal handler: only system calls, no lock, no memory from the heap. The signal goes to the process, not
// to the thread that overran, so all of them are looked at: LYNX's, the driver's library's, a plugin's own
void onTimeLimit (int)
{
    const auto kept = errno;
    if (! lowering.exchange (true))
    {
        const auto folder = ::open ("/proc/self/task", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        alignas (8) char entries[4096];
        for (long n = 0; folder >= 0 && (n = ::syscall (SYS_getdents64, folder, entries, sizeof (entries))) > 0;)
            for (long at = 0; at < n;)
            {
                // struct linux_dirent64: inode 8, offset 8, length 2, type 1, then the name
                unsigned short length = 0;
                std::memcpy (&length, entries + at + 16, sizeof (length));
                pid_t tid = 0;
                for (const char* c = entries + at + 19; *c >= '0' && *c <= '9'; ++c)
                    tid = tid * 10 + (*c - '0');
                at += length;
                const auto policy = tid > 0 ? ::sched_getscheduler (tid) & ~SCHED_RESET_ON_FORK : SCHED_OTHER;
                if (policy != SCHED_FIFO && policy != SCHED_RR)
                    continue;
                sched_param was {}, normal {};
                ::sched_getparam (tid, &was);
                if (::sched_setscheduler (tid, SCHED_OTHER | SCHED_RESET_ON_FORK, &normal) != 0) // (the flag: RealtimeKit's threads may not lose it)
                    continue;
                if (const auto i = loweredCount.fetch_add (1); i < (int) lowered.size())
                {
                    lowered[(std::size_t) i].priority = was.sched_priority;
                    lowered[(std::size_t) i].tid = tid;
                }
            }
        if (folder >= 0)
            ::close (folder);
        gaveWay = true;
        lowering = false;
    }
    errno = kept;
}

void guardTimeLimit()
{
    rlimit rl {};
    if (! limitGuard || getrlimit (RLIMIT_RTTIME, &rl) != 0 || (rl.rlim_max == RLIM_INFINITY && rl.rlim_cur == RLIM_INFINITY))
        return;
    struct sigaction action {};
    if (sigaction (SIGXCPU, nullptr, &action) != 0)
        return;
    if (action.sa_handler == SIG_DFL)
    {
        action = {};
        action.sa_handler = onTimeLimit;
        sigfillset (&action.sa_mask);
        action.sa_flags = SA_RESTART;
        if (sigaction (SIGXCPU, &action, nullptr) != 0)
            return;
    }
    else if (action.sa_handler != onTimeLimit)
        return; // (a library answers it already)
    // (looked at again and again: a library may set its own later, and the kernel moves the soft limit on by a second each time
    // it has sent the signal)
    if (rl.rlim_max != RLIM_INFINITY && rl.rlim_cur > rl.rlim_max / 4 * 3)
    {
        rl.rlim_cur = rl.rlim_max / 4 * 3;
        setrlimit (RLIMIT_RTTIME, &rl);
    }
}

// --- libdbus-1, loaded at run time (only the calls RealtimeKit and the portal need) ---------------------------------
struct DBusErrorStorage
{
    const char* name;
    const char* message;
    unsigned int dummy;
    void* padding;
    char spare[32];
};
struct DBusIterStorage
{
    alignas (8) unsigned char bytes[128]; // DBusMessageIter is 72 bytes on 64-bit systems
};
constexpr int busSession = 0, busSystem = 1;
constexpr int typeInvalid = 0, typeInt32 = 'i', typeUInt32 = 'u', typeInt64 = 'x', typeUInt64 = 't', typeString = 's', typeVariant = 'v';

struct DBus
{
    void (*errorInit) (DBusErrorStorage*) = nullptr;
    void (*errorFree) (DBusErrorStorage*) = nullptr;
    void* (*busGetPrivate) (int, DBusErrorStorage*) = nullptr;
    void (*setExitOnDisconnect) (void*, unsigned int) = nullptr;
    void* (*newMethodCall) (const char*, const char*, const char*, const char*) = nullptr;
    unsigned int (*appendArgs) (void*, int, ...) = nullptr;
    void* (*sendWithReplyAndBlock) (void*, void*, int, DBusErrorStorage*) = nullptr;
    void (*messageUnref) (void*) = nullptr;
    unsigned int (*iterInit) (void*, DBusIterStorage*) = nullptr;
    int (*iterArgType) (DBusIterStorage*) = nullptr;
    void (*iterRecurse) (DBusIterStorage*, DBusIterStorage*) = nullptr;
    void (*iterGetBasic) (DBusIterStorage*, void*) = nullptr;

    static DBus* get()
    {
        static DBus* dbus = [] () -> DBus* {
            auto* lib = dlopen ("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
            if (lib == nullptr)
                return nullptr;
            auto* d = new DBus();
            auto ok = true;
            auto load = [&] (auto& fn, const char* name) {
                fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (dlsym (lib, name));
                ok = ok && fn != nullptr;
            };
            load (d->errorInit, "dbus_error_init");
            load (d->errorFree, "dbus_error_free");
            load (d->busGetPrivate, "dbus_bus_get_private");
            load (d->setExitOnDisconnect, "dbus_connection_set_exit_on_disconnect");
            load (d->newMethodCall, "dbus_message_new_method_call");
            load (d->appendArgs, "dbus_message_append_args");
            load (d->sendWithReplyAndBlock, "dbus_connection_send_with_reply_and_block");
            load (d->messageUnref, "dbus_message_unref");
            load (d->iterInit, "dbus_message_iter_init");
            load (d->iterArgType, "dbus_message_iter_get_arg_type");
            load (d->iterRecurse, "dbus_message_iter_recurse");
            load (d->iterGetBasic, "dbus_message_iter_get_basic");
            if (! ok)
            {
                delete d;
                return nullptr;
            }
            return d;
        }();
        return dbus;
    }

    // One private connection per bus for the whole session (message thread only)
    void* bus (int which)
    {
        auto& c = which == busSystem ? system : session;
        auto& tried = which == busSystem ? triedSystem : triedSession;
        if (c == nullptr && ! tried)
        {
            tried = true;
            DBusErrorStorage e {};
            errorInit (&e);
            c = busGetPrivate (which, &e);
            errorFree (&e);
            if (c != nullptr)
                setExitOnDisconnect (c, 0);
        }
        return c;
    }

    // Properties.Get of an integer property; `fallback` when it is not there
    std::int64_t property (int which, const char* dest, const char* path, const char* iface, const char* name, std::int64_t fallback)
    {
        auto* c = bus (which);
        if (c == nullptr)
            return fallback;
        auto* m = newMethodCall (dest, path, "org.freedesktop.DBus.Properties", "Get");
        if (m == nullptr)
            return fallback;
        appendArgs (m, typeString, &iface, typeString, &name, typeInvalid);
        DBusErrorStorage e {};
        errorInit (&e);
        auto* reply = sendWithReplyAndBlock (c, m, 1000, &e);
        messageUnref (m);
        errorFree (&e);
        if (reply == nullptr)
            return fallback;
        auto value = fallback;
        DBusIterStorage it {}, sub {};
        if (iterInit (reply, &it) != 0 && iterArgType (&it) == typeVariant)
        {
            iterRecurse (&it, &sub);
            const auto t = iterArgType (&sub);
            if (t == typeInt32 || t == typeUInt32)
            {
                std::int32_t v = 0;
                iterGetBasic (&sub, &v);
                value = v;
            }
            else if (t == typeInt64 || t == typeUInt64)
            {
                std::int64_t v = 0;
                iterGetBasic (&sub, &v);
                value = v;
            }
        }
        messageUnref (reply);
        return value;
    }

    bool call (void* m, int which)
    {
        auto* c = bus (which);
        if (c == nullptr)
        {
            messageUnref (m);
            return false;
        }
        DBusErrorStorage e {};
        errorInit (&e);
        auto* reply = sendWithReplyAndBlock (c, m, 1000, &e);
        messageUnref (m);
        errorFree (&e);
        if (reply == nullptr)
            return false;
        messageUnref (reply);
        return true;
    }

    void* system = nullptr;
    void* session = nullptr;
    bool triedSystem = false, triedSession = false;
};

// RealtimeKit refuses threads of processes without an RLIMIT_RTTIME (a runaway real-time thread could freeze the
// machine); set it to what it allows, as PipeWire does.
void limitRtTime (std::int64_t maxMicroseconds)
{
    rlimit rl {};
    if (maxMicroseconds <= 0 || getrlimit (RLIMIT_RTTIME, &rl) != 0)
        return;
    const auto limit = (rlim_t) maxMicroseconds;
    if (rl.rlim_max == RLIM_INFINITY || rl.rlim_max > limit)
        rl.rlim_max = limit;
    rl.rlim_cur = rl.rlim_max;
    setrlimit (RLIMIT_RTTIME, &rl);
}

bool viaRtkit (pid_t tid, int wanted, int& granted)
{
    auto* d = DBus::get();
    if (d == nullptr || d->bus (busSystem) == nullptr)
        return false;
    constexpr auto dest = "org.freedesktop.RealtimeKit1", path = "/org/freedesktop/RealtimeKit1";
    const auto max = (int) d->property (busSystem, dest, path, dest, "MaxRealtimePriority", 20);
    limitRtTime (d->property (busSystem, dest, path, dest, "RTTimeUSecMax", 200000));
    const auto priority = (std::uint32_t) juce::jlimit (1, juce::jmax (1, max), wanted);
    auto* m = d->newMethodCall (dest, path, dest, "MakeThreadRealtime");
    if (m == nullptr)
        return false;
    std::uint64_t thread = (std::uint64_t) tid;
    d->appendArgs (m, typeUInt64, &thread, typeUInt32, &priority, typeInvalid);
    if (! d->call (m, busSystem))
        return false;
    granted = (int) priority;
    return true;
}

bool viaPortal (pid_t tid, int wanted, int& granted)
{
    auto* d = DBus::get();
    if (d == nullptr || d->bus (busSession) == nullptr)
        return false;
    constexpr auto dest = "org.freedesktop.portal.Desktop", path = "/org/freedesktop/portal/desktop", iface = "org.freedesktop.portal.Realtime";
    const auto max = (int) d->property (busSession, dest, path, iface, "MaxRealtimePriority", 0);
    if (max <= 0)
        return false;
    limitRtTime (d->property (busSession, dest, path, iface, "RTTimeUSecMax", 200000));
    const auto priority = (std::uint32_t) juce::jlimit (1, max, wanted);
    auto* m = d->newMethodCall (dest, path, iface, "MakeThreadRealtimeWithPID");
    if (m == nullptr)
        return false;
    std::uint64_t process = (std::uint64_t) getpid(), thread = (std::uint64_t) tid;
    d->appendArgs (m, typeUInt64, &process, typeUInt64, &thread, typeUInt32, &priority, typeInvalid);
    if (! d->call (m, busSession))
        return false;
    granted = (int) priority;
    return true;
}

Status promote (pid_t tid, int wanted, int& granted)
{
    const auto policy = sched_getscheduler (tid) & ~SCHED_RESET_ON_FORK;
    if (policy == SCHED_FIFO || policy == SCHED_RR)
    {
        sched_param p {};
        sched_getparam (tid, &p);
        granted = p.sched_priority;
        return Status::alreadyRealtime;
    }
    if (policy < 0)
        return Status::unknown; // the thread is gone

    rlimit rl {};
    if (getrlimit (RLIMIT_RTPRIO, &rl) == 0 && rl.rlim_cur > 0)
    {
        sched_param p {};
        p.sched_priority = juce::jlimit (1, juce::jmin ((int) rl.rlim_cur, sched_get_priority_max (SCHED_FIFO)), wanted);
        if (sched_setscheduler (tid, SCHED_FIFO | SCHED_RESET_ON_FORK, &p) == 0)
        {
            granted = p.sched_priority;
            return Status::direct;
        }
    }

    const auto sandboxed = juce::File ("/.flatpak-info").exists();
    if (sandboxed && viaPortal (tid, wanted, granted))
        return Status::portal;
    if (viaRtkit (tid, wanted, granted))
        return Status::rtkit;
    if (! sandboxed && viaPortal (tid, wanted, granted))
        return Status::portal;
    return Status::denied;
}

bool disabled()
{
    static const auto off = juce::SystemStats::getEnvironmentVariable ("LYNX_NO_RT", {}).isNotEmpty();
    return off;
}
} // namespace

void noteAudioThread (bool deviceThread) noexcept
{
    thread_local int notedEpoch = 0;
    const auto now = epoch.load (std::memory_order_relaxed);
    if (notedEpoch == now)
        return;
    if (notedEpoch == 0)
        crashguard::noteAudioThread(); // (round 192a)
    notedEpoch = now;
    const auto tid = (pid_t) syscall (SYS_gettid);
    const auto isDevice = deviceThread && ! deviceNoted.exchange (true);
    for (auto& s : slots)
    {
        pid_t empty = 0;
        if (s.tid.compare_exchange_strong (empty, tid))
        {
            s.device = isDevice;
            return;
        }
    }
}

bool promotePending()
{
    guardTimeLimit();
    auto changed = false;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (gaveWay.exchange (false))
    {
        const auto forMs = givenWay.gaveWay (now);
        ++giveWaysForTest;
        overloadToTell = true;
        crashguard::note ("the audio threads worked without a pause up to Linux's limit: normal priority for " + std::to_string ((int) (forMs / 1000.0)) + " s");
    }
    if (givenWay.active (now))
        return false;
    if (givenWay.takeEnd (now)) // each gets back what it had
    {
        for (int i = 0; i < std::min ((int) lowered.size(), loweredCount.load()); ++i)
            if (const auto tid = lowered[(std::size_t) i].tid.exchange (0); tid != 0 && juce::File ("/proc/self/task/" + juce::String (tid)).isDirectory())
            {
                int granted = 0;
                promote (tid, lowered[(std::size_t) i].priority.load(), granted);
            }
        loweredCount = 0;
        guardTimeLimit();
    }
    for (auto& s : slots)
    {
        const auto tid = s.tid.load();
        if (tid == 0)
            continue;
        const auto isDevice = s.device.load();
        int granted = 0;
        const auto result = disabled() ? Status::denied : promote (tid, isDevice ? 70 : 65, granted);
        if (isDevice)
        {
            deviceStatus = result;
            devicePriority = granted;
            changed = true;
        }
        s.tid = 0;
    }
    if (changed)
        guardTimeLimit();
    return changed;
}

bool takeOverload() { return overloadToTell.exchange (false); }

int timeLimitForTest (bool guarded)
{
    limitGuard = guarded;
    givenWay = rtlimit::Pause (300.0, 3000.0, 60000.0); // (ten seconds in LYNX)
    rlimit rl { 200000, 200000 };                       // (as RealtimeKit and PipeWire have it)
    if (setrlimit (RLIMIT_RTTIME, &rl) != 0)
        return 77;
    const auto isRealtime = [] (pid_t tid) { return (sched_getscheduler (tid) & ~SCHED_RESET_ON_FORK) == SCHED_FIFO; };
    std::atomic<bool> stop { false };
    std::atomic<pid_t> tids[2] {};
    std::thread audio ([&] { // one LYNX knows, and one it does not (a driver's library made it)
        tids[0] = (pid_t) syscall (SYS_gettid);
        noteAudioThread();
        while (! stop) {}
    });
    std::thread other ([&] {
        sched_param p {};
        p.sched_priority = 40;
        sched_setscheduler (0, SCHED_FIFO | SCHED_RESET_ON_FORK, &p);
        tids[1] = (pid_t) syscall (SYS_gettid);
        while (! stop) {}
    });
    auto wasRealtime = false, bothLowered = true;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (auto seen = 0; juce::Time::getMillisecondCounterHiRes() - start < 4000.0;)
    {
        juce::Thread::sleep (10);
        promotePending();
        wasRealtime = wasRealtime || (tids[0] != 0 && isRealtime (tids[0]) && tids[1] != 0 && isRealtime (tids[1]));
        if (giveWaysForTest != seen)
        {
            seen = giveWaysForTest;
            bothLowered = bothLowered && ! isRealtime (tids[0]) && ! isRealtime (tids[1]);
        }
    }
    stop = true;
    audio.join();
    other.join();
    rlimit left {};
    getrlimit (RLIMIT_RTTIME, &left);
    // 150 ms real-time, 300 normal, 150, 600, 150, 1200, 150, ...: never two at the same distance
    crashguard::note ("test: gave way " + std::to_string (giveWaysForTest) + " times in 4 s, " + (bothLowered ? "both threads" : "NOT both threads")
                      + ", hard limit " + std::to_string ((long long) left.rlim_max));
    return ! wasRealtime ? 77 : bothLowered && giveWaysForTest >= 2 && giveWaysForTest <= 5 && left.rlim_max == 200000 ? 0 : 1;
}

Status status() { return deviceStatus.load(); }

void resetForNewDevice()
{
    deviceNoted = false;
    deviceStatus = Status::unknown;
    devicePriority = 0;
    ++epoch;
}

juce::String describe()
{
    const auto p = devicePriority.load();
    switch (deviceStatus.load())
    {
        case Status::alreadyRealtime: return "driver thread, SCHED_FIFO " + juce::String (p);
        case Status::direct:          return "SCHED_FIFO " + juce::String (p) + " (RLIMIT_RTPRIO)";
        case Status::rtkit:           return "RealtimeKit, priority " + juce::String (p);
        case Status::portal:          return "desktop portal, priority " + juce::String (p);
        case Status::denied:          return "normal priority";
        case Status::unknown:         break;
    }
    return {};
}

bool shouldShowHint (const juce::File& flagFile)
{
    if (deviceStatus.load() != Status::denied || safewrite::existsLatest (flagFile))
        return false;
    safewrite::saveSetting (flagFile, "shown\n");
    return true;
}
} // namespace lynx::rt

#else

namespace lynx::rt
{
void noteAudioThread (bool) noexcept {}
bool promotePending() { return false; }
bool takeOverload() { return false; }
int timeLimitForTest (bool) { return 77; }
Status status() { return Status::unknown; }
void resetForNewDevice() {}
juce::String describe() { return {}; }
bool shouldShowHint (const juce::File&) { return false; }
} // namespace lynx::rt

#endif
