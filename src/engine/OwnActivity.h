#pragma once

// What this process has done so far, for the "still working" rule (core/PluginScanPolicy.h): the plugin scan's child
// (round 190fw, engine/PluginHost.cpp) and, since round 191p, a separate-process plugin's child while it makes the plugin
// (engine/SandboxWorker.cpp, also in the 32-bit bridge).

#include "core/PluginScanPolicy.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <psapi.h>
#else
 #include <pthread.h>
 #include <sys/resource.h>
 #include <ctime>
#endif

namespace lynx
{
inline scanpolicy::ChildActivity ownActivity()
{
    scanpolicy::ChildActivity a;
   #if JUCE_WINDOWS
    FILETIME created, ended, kernel, user;
    if (GetProcessTimes (GetCurrentProcess(), &created, &ended, &kernel, &user))
    {
        const auto ticks = [] (const FILETIME& t) { return ((long long) t.dwHighDateTime << 32) | t.dwLowDateTime; };
        a.cpuMs = (ticks (kernel) + ticks (user)) / 10000;
    }
    IO_COUNTERS io {};
    if (GetProcessIoCounters (GetCurrentProcess(), &io))
        a.readBytes = (long long) io.ReadTransferCount;
    PROCESS_MEMORY_COUNTERS memory {};
    if (K32GetProcessMemoryInfo (GetCurrentProcess(), &memory, sizeof (memory)))
        a.faults = (long long) memory.PageFaultCount;
    struct Count
    {
        DWORD pid;
        int visible = 0;
        // (a named CALLBACK function: a lambda does not turn into one in the 32-bit bridge, where the calling conventions differ)
        static BOOL CALLBACK add (HWND window, LPARAM data)
        {
            auto& c = *reinterpret_cast<Count*> (data);
            DWORD pid = 0;
            GetWindowThreadProcessId (window, &pid);
            if (pid == c.pid && IsWindowVisible (window))
                ++c.visible;
            return TRUE;
        }
    } count { GetCurrentProcessId() };
    EnumWindows (Count::add, (LPARAM) &count);
    a.windows = count.visible;
   #else
    rusage usage {};
    if (getrusage (RUSAGE_SELF, &usage) == 0)
    {
        a.cpuMs = (long long) (usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000 + (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1000;
        a.readBytes = (long long) usage.ru_inblock * 512;
        a.faults = (long long) (usage.ru_minflt + usage.ru_majflt);
    }
   #endif
    return a;
}

// The CPU time of the thread that makes one of these, readable from another thread: in a process that other plugins run in
// too, the process's own numbers say nothing about the one that is being made. macOS: 0 (nothing seen of it).
class ThreadCpuClock
{
public:
    ThreadCpuClock()
    {
       #if JUCE_WINDOWS
        if (! DuplicateHandle (GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &thread, THREAD_QUERY_INFORMATION, FALSE, 0))
            thread = nullptr;
       #elif JUCE_LINUX
        ok = pthread_getcpuclockid (pthread_self(), &clock) == 0;
       #endif
    }
    ~ThreadCpuClock()
    {
       #if JUCE_WINDOWS
        if (thread != nullptr)
            CloseHandle (thread);
       #endif
    }
    ThreadCpuClock (const ThreadCpuClock&) = delete;
    ThreadCpuClock& operator= (const ThreadCpuClock&) = delete;

    long long ms() const
    {
       #if JUCE_WINDOWS
        FILETIME created, ended, kernel, user;
        const auto ticks = [] (const FILETIME& t) { return ((long long) t.dwHighDateTime << 32) | t.dwLowDateTime; };
        return thread != nullptr && GetThreadTimes (thread, &created, &ended, &kernel, &user) ? (ticks (kernel) + ticks (user)) / 10000 : 0;
       #elif JUCE_LINUX
        timespec t {};
        return ok && clock_gettime (clock, &t) == 0 ? (long long) t.tv_sec * 1000 + t.tv_nsec / 1000000 : 0;
       #else
        return 0;
       #endif
    }

private:
   #if JUCE_WINDOWS
    HANDLE thread = nullptr;
   #elif JUCE_LINUX
    clockid_t clock {};
    bool ok = false;
   #endif
};
} // namespace lynx
