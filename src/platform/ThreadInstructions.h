#pragma once

// Rollup 0.1.30 step 9 (round 190lu): the instructions the calling thread retires in user space, for --paintbench (the
// performance gate's paint cells). A software-rendered frame of the same pixels retires nearly the same instructions on
// every run and on any x86-64 model, so the gate can hold paint to a tight limit where wall / CPU time (divided by a
// calculation-bound calibration) moves with the runner's memory system. Linux only (perf_event_open, as tools/perfbench
// counts the audio rendering); -1 where the counter cannot be read (macOS, Windows, a VM without the PMU,
// perf_event_paranoid too strict).

#if defined(__linux__)
 #include <linux/perf_event.h>
 #include <sys/ioctl.h>
 #include <sys/syscall.h>
 #include <unistd.h>
 #include <cstdint>
 #include <cstdio>
 #include <cstdlib>
 #include <cstring>
 #include <string>
#endif

namespace lynx::platform
{
#if defined(__linux__) && defined(__x86_64__)
// Throwaway (round 192c): a machine whose processor gives no counter (GitHub's) runs LYNX under callgrind, and callgrind counts. Each
// look has it write what the threads did since the last one (LYNX_CALLGRIND=<its --callgrind-out-file>, with --separate-threads=yes)
// and adds the main thread's part. A request is five instructions that do nothing outside valgrind (valgrind.h)
namespace callgrindcount
{
inline std::uintptr_t request (std::uintptr_t what, const void* text = nullptr)
{
    volatile std::uintptr_t args[6] = { what, (std::uintptr_t) text, 0, 0, 0, 0 };
    std::uintptr_t result = 0;
    __asm__ volatile ("rolq $3, %%rdi; rolq $13, %%rdi; rolq $61, %%rdi; rolq $51, %%rdi; xchgq %%rbx, %%rbx"
                      : "=d" (result) : "a" (&args[0]), "0" (result) : "cc", "memory");
    return result;
}
inline const char* file()
{
    static const char* const name = request (0x1001) != 0 ? std::getenv ("LYNX_CALLGRIND") : nullptr;
    return name;
}
inline long long now()
{
    static long long total = 0;
    static int part = 0;
    request (0x43540003, "gate"); // (dump and start again from 0)
    ++part;
    bool found = false;
    for (int thread = 1; thread < 100; ++thread) // (one file for each thread that did something)
    {
        const auto path = std::string (file()) + "." + std::to_string (part) + "-" + (thread < 10 ? "0" : "") + std::to_string (thread);
        if (thread == 1)
            if (auto* f = std::fopen (path.c_str(), "r"))
            {
                char line[4096];
                while (std::fgets (line, sizeof (line), f) != nullptr)
                    if (std::strncmp (line, "totals:", 7) == 0)
                        total += std::atoll (line + 7), found = true;
                std::fclose (f);
            }
        ::unlink (path.c_str());
    }
    if (! found)
        std::fprintf (stderr, "callgrind: no count of part %d\n", part);
    request (0x43540001); // (what this look itself cost)
    return found ? total : -1;
}
} // namespace callgrindcount
#endif

class ThreadInstructions
{
public:
#if defined(__linux__)
    ThreadInstructions()
    {
#if defined(__x86_64__)
        if (callgrindcount::file() != nullptr)
            return;
#endif
        perf_event_attr a {};
        a.type = PERF_TYPE_HARDWARE;
        a.size = sizeof (a);
        a.config = PERF_COUNT_HW_INSTRUCTIONS;
        a.disabled = 1;
        a.exclude_kernel = 1;
        a.exclude_hv = 1;
        fd = (int) syscall (SYS_perf_event_open, &a, 0, -1, -1, 0);
        if (fd >= 0)
            ioctl (fd, PERF_EVENT_IOC_ENABLE, 0);
    }
    ~ThreadInstructions()
    {
        if (fd >= 0)
            close (fd);
    }
    // the running count (-1: not available); the difference of two reads is what the thread retired between them
    long long now() const
    {
#if defined(__x86_64__)
        if (callgrindcount::file() != nullptr)
            return callgrindcount::now();
#endif
        long long v = -1;
        if (fd < 0 || ::read (fd, &v, sizeof (v)) != (ssize_t) sizeof (v))
            return -1;
        return v;
    }
    bool available() const { return fd >= 0; }

private:
    int fd = -1;
#else
    ThreadInstructions() = default;
    long long now() const { return -1; }
    bool available() const { return false; }
#endif
    ThreadInstructions (const ThreadInstructions&) = delete;
    ThreadInstructions& operator= (const ThreadInstructions&) = delete;
};
} // namespace lynx::platform
