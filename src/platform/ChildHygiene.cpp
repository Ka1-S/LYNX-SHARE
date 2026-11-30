#include "platform/ChildHygiene.h"

#include <atomic>

#if defined(__linux__)
 #include <cerrno>
 #include <cstdlib>
 #include <dirent.h>
 #include <fcntl.h>
 #include <sys/types.h>
 #include <sys/wait.h>
 #include <unistd.h>

namespace
{
std::atomic<int> rescued { 0 };

// the descriptors open when the process started (before main): fds 0-1023, one bit each
constexpr int trackedFds = 1024;
unsigned long long startFds[trackedFds / 64] = {};

template <typename Fn>
void forEachOpenFd (Fn&& fn) noexcept
{
    if (auto* dir = ::opendir ("/proc/self/fd"))
    {
        const auto own = ::dirfd (dir);
        while (auto* entry = ::readdir (dir))
        {
            char* end = nullptr;
            const auto fd = std::strtol (entry->d_name, &end, 10);
            if (end != entry->d_name && *end == 0 && fd != own)
                fn ((int) fd);
        }
        ::closedir (dir);
    }
}

__attribute__ ((constructor)) void recordStartFds() noexcept
{
    forEachOpenFd ([] (int fd) {
        if (fd >= 0 && fd < trackedFds)
            startFds[fd / 64] |= 1ULL << (fd % 64);
    });
}
} // namespace

// See ChildHygiene.h. Exported from the executable (CMakeLists.txt: --export-dynamic-symbol=waitpid).
extern "C" __attribute__ ((visibility ("default"))) pid_t waitpid (pid_t pid, int* status, int options)
{
    const auto result = ::wait4 (pid, status, options, nullptr);
    if (result < 0 && errno == ECHILD && pid > 0 && status != nullptr)
    {
        *status = 0; // (errno stays ECHILD)
        rescued.fetch_add (1, std::memory_order_relaxed);
    }
    return result;
}

namespace lynx::childhygiene
{
void closeOnExecForOwnDescriptors() noexcept
{
    forEachOpenFd ([] (int fd) {
        if (fd <= 2 || startedWith (fd))
            return;
        const auto flags = ::fcntl (fd, F_GETFD);
        if (flags >= 0 && (flags & FD_CLOEXEC) == 0)
            ::fcntl (fd, F_SETFD, flags | FD_CLOEXEC);
    });
}

int rescuedWaits() noexcept { return rescued.load (std::memory_order_relaxed); }
const void* exportedWaitpid() noexcept { return reinterpret_cast<const void*> (&::waitpid); }
bool startedWith (int fd) noexcept { return fd >= 0 && fd < trackedFds && (startFds[fd / 64] & (1ULL << (fd % 64))) != 0; }
} // namespace lynx::childhygiene

#else

namespace lynx::childhygiene
{
void closeOnExecForOwnDescriptors() noexcept {}
int rescuedWaits() noexcept { return 0; }
const void* exportedWaitpid() noexcept { return nullptr; }
bool startedWith (int) noexcept { return false; }
} // namespace lynx::childhygiene

#endif
