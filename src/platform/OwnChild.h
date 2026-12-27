#pragma once

// Round 192a: a process LYNX started, held so that LYNX can end it by force without ever ending another one: its number may
// belong to a different process by then (core/HostEnd.h). take() gives nothing when the process cannot be shown to be LYNX's
// own child, and end() looks again; whoever asked writes the reason to the log and leaves the process alone.
//   Linux: a pidfd stands for this one process; /proc gives the parent and the start time. Without pidfds (before 5.3): both
//   are read again right before the signal.
//   macOS: the parent and the start time (proc_pidinfo), read again right before the signal.
//   Windows: the open handle stands for this one process; the snapshot gives the parent, GetProcessTimes the start.
// Plain C++ (no JUCE): tests/HostEnd192aTests.inc.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <thread>

#include "core/HostEnd.h"
#include "core/Utf8Path.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <tlhelp32.h>
#elif defined(__linux__)
 #include <cerrno>
 #include <csignal>
 #include <poll.h>
 #include <sys/syscall.h>
 #include <unistd.h>
#elif defined(__APPLE__)
 #include <csignal>
 #include <libproc.h>
 #include <unistd.h>
#endif

namespace lynx
{
class OwnChild
{
public:
    using Identity = hostend::Identity;

    // what the system says about a process now; nullopt: there is none with that number (or it cannot be looked at)
    static std::optional<Identity> look (int pid)
    {
        if (pid <= 0)
            return std::nullopt;
       #if defined(__linux__)
        char path[64], text[1024];
        std::snprintf (path, sizeof (path), "/proc/%d/stat", pid);
        auto* f = upath::openFile (path, "re");
        if (f == nullptr)
            return std::nullopt;
        const auto n = std::fread (text, 1, sizeof (text) - 1, f);
        std::fclose (f);
        text[n] = 0;
        // "pid (name) state ppid ... starttime ...": the name may hold spaces and brackets, so from the last bracket on
        const auto* at = std::strrchr (text, ')');
        if (at == nullptr)
            return std::nullopt;
        Identity id;
        id.pid = pid;
        int field = 3; // (the state)
        for (at += 1; *at != 0 && field <= 22; ++field)
        {
            while (*at == ' ')
                ++at;
            if (field == 3 && (*at == 'Z' || *at == 'X'))
                return std::nullopt; // (it ended; only its entry is left)
            if (field == 4)
                id.parent = std::atoi (at);
            else if (field == 22)
                id.started = std::atoll (at);
            while (*at != 0 && *at != ' ')
                ++at;
        }
        return id.started > 0 ? std::optional<Identity> (id) : std::nullopt;
       #elif defined(__APPLE__)
        proc_bsdinfo info {};
        if (proc_pidinfo (pid, PROC_PIDTBSDINFO, 0, &info, (int) sizeof (info)) != (int) sizeof (info) || info.pbi_status == 5 /* SZOMB */)
            return std::nullopt;
        return Identity { pid, (int) info.pbi_ppid, (long long) info.pbi_start_tvsec * 1000000 + (long long) info.pbi_start_tvusec };
       #elif defined(_WIN32)
        const auto h = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, (DWORD) pid);
        if (h == nullptr)
            return std::nullopt;
        auto id = lookAt (h, pid);
        CloseHandle (h);
        return id;
       #else
        return std::nullopt;
       #endif
    }

    static int ownPid() noexcept
    {
       #if defined(_WIN32)
        return (int) GetCurrentProcessId();
       #else
        return (int) ::getpid();
       #endif
    }

    // The child with that number, or nullptr and why not. `expected` (tests): it must be this very process.
    static std::shared_ptr<OwnChild> take (int pid, std::string& why, const Identity* expected = nullptr)
    {
        std::shared_ptr<OwnChild> child (new OwnChild());
        // (held first, looked at then: what holds it stands for one process, whatever its number means later)
       #if defined(_WIN32)
        child->handle = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, (DWORD) std::max (0, pid));
        const auto seen = child->handle != nullptr ? lookAt (child->handle, pid) : std::nullopt;
       #else
        #if defined(__linux__) && defined(SYS_pidfd_open)
        child->fd = pid > 1 ? (int) ::syscall (SYS_pidfd_open, (pid_t) pid, 0) : -1;
        #endif
        const auto seen = look (pid);
       #endif
        const auto us = look (ownPid());
        if (! seen || child->ended())
            why = "there is no such process";
        else if (! us || ! hostend::isChildOf (*seen, *us))
            why = "it is not a process LYNX started";
        else if (expected != nullptr && ! hostend::sameProcess (*seen, *expected))
            why = "it is another process than the one expected";
        else
        {
            child->identity = *seen;
            return child;
        }
        return nullptr;
    }

    ~OwnChild()
    {
       #if defined(_WIN32)
        if (handle != nullptr)
            CloseHandle (handle);
       #elif defined(__linux__)
        if (fd >= 0)
            ::close (fd);
       #endif
    }
    OwnChild (const OwnChild&) = delete;
    OwnChild& operator= (const OwnChild&) = delete;

    const Identity& who() const noexcept { return identity; }

    // true: it ended (at the latest after `ms`)
    bool waitForEnd (int ms) const
    {
       #if defined(_WIN32)
        return WaitForSingleObject (handle, (DWORD) std::max (0, ms)) == WAIT_OBJECT_0;
       #else
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds (std::max (0, ms));
        for (;;)
        {
            if (ended())
                return true;
            const auto left = (int) std::chrono::duration_cast<std::chrono::milliseconds> (until - std::chrono::steady_clock::now()).count();
            if (left <= 0)
                return false;
           #if defined(__linux__)
            if (fd >= 0)
            {
                pollfd p { fd, POLLIN, 0 };
                (void) ::poll (&p, 1, left);
                continue;
            }
           #endif
            std::this_thread::sleep_for (std::chrono::milliseconds (std::min (left, 200)));
        }
       #endif
    }

    // Ends it by force. False and why not: it is gone already, or it is no longer the one that was taken (nothing is done then).
    bool end (std::string& why) const
    {
        if (ended())
        {
            why = "it ended already";
            return false;
        }
       #if defined(_WIN32)
        const auto now = lookAt (handle, identity.pid);
       #else
        const auto now = look (identity.pid);
       #endif
        if (! now || ! hostend::sameProcess (*now, identity))
        {
            why = "its number belongs to another process now";
            return false;
        }
       #if defined(_WIN32)
        const auto done = TerminateProcess (handle, 1) != FALSE;
       #else
        auto done = false;
        #if defined(__linux__) && defined(SYS_pidfd_send_signal)
        if (fd >= 0)
            done = ::syscall (SYS_pidfd_send_signal, fd, SIGKILL, nullptr, 0) == 0;
        else
        #endif
            done = ::kill ((pid_t) identity.pid, SIGKILL) == 0;
       #endif
        if (! done)
            why = "the system refused";
        return done;
    }

    // whether the process has ended (any thread; without a pidfd this reads /proc)
    bool hasEnded() const { return ended(); }
    void pretendForTest (const Identity& other) noexcept { identity = other; }

private:
    OwnChild() = default;

    bool ended() const
    {
       #if defined(_WIN32)
        return handle == nullptr || WaitForSingleObject (handle, 0) == WAIT_OBJECT_0;
       #else
        #if defined(__linux__)
        if (fd >= 0)
        {
            pollfd p { fd, POLLIN, 0 };
            return ::poll (&p, 1, 0) > 0 && (p.revents & POLLIN) != 0;
        }
        #endif
        if (identity.pid == 0)
            return false; // (take(): not looked at yet)
        const auto now = look (identity.pid);
        return ! now || ! hostend::sameProcess (*now, identity);
       #endif
    }

   #if defined(_WIN32)
    static std::optional<Identity> lookAt (HANDLE h, int pid)
    {
        FILETIME created {}, exited {}, kernel {}, user {};
        if (! GetProcessTimes (h, &created, &exited, &kernel, &user))
            return std::nullopt;
        Identity id;
        id.pid = pid;
        id.started = ((long long) created.dwHighDateTime << 32) | created.dwLowDateTime;
        const auto all = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
        if (all == INVALID_HANDLE_VALUE)
            return std::nullopt;
        PROCESSENTRY32W e {};
        e.dwSize = sizeof (e);
        auto found = false;
        for (auto more = Process32FirstW (all, &e); more && ! found; more = Process32NextW (all, &e))
            if ((int) e.th32ProcessID == pid)
            {
                id.parent = (int) e.th32ParentProcessID;
                found = true;
            }
        CloseHandle (all);
        return found ? std::optional<Identity> (id) : std::nullopt;
    }
    HANDLE handle = nullptr;
   #elif defined(__linux__)
    int fd = -1;
   #endif
    Identity identity;
};
} // namespace lynx
