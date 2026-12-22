#include "core/WriteBlock.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <string>

#include "core/Utf8Path.h"

#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#else
 #include <fcntl.h>
 #include <unistd.h>
#endif

namespace lynx::writeblock
{
Kind classifyWin32 (unsigned long code) noexcept
{
    switch (code)
    {
        case 0:
            return Kind::none;
        case 5:    // ERROR_ACCESS_DENIED (Controlled folder access, an ACL, a folder marked for an admin)
        case 225:  // ERROR_VIRUS_INFECTED (an antivirus refused the write)
        case 226:  // ERROR_VIRUS_DELETED
        case 740:  // ERROR_ELEVATION_REQUIRED
        case 1314: // ERROR_PRIVILEGE_NOT_HELD
            return Kind::blocked;
        case 19: // ERROR_WRITE_PROTECT
            return Kind::readOnly;
        case 39:   // ERROR_HANDLE_DISK_FULL
        case 112:  // ERROR_DISK_FULL
        case 1295: // ERROR_DISK_QUOTA_EXCEEDED
            return Kind::diskFull;
        case 2:    // ERROR_FILE_NOT_FOUND
        case 3:    // ERROR_PATH_NOT_FOUND
        case 15:   // ERROR_INVALID_DRIVE
        case 21:   // ERROR_NOT_READY
        case 53:   // ERROR_BAD_NETPATH
        case 67:   // ERROR_BAD_NET_NAME
        case 1167: // ERROR_DEVICE_NOT_CONNECTED
            return Kind::missing;
        case 32: // ERROR_SHARING_VIOLATION
        case 33: // ERROR_LOCK_VIOLATION
            return Kind::inUse;
        default:
            return Kind::other;
    }
}

Kind classifyErrno (int code) noexcept
{
    if (code == 0)
        return Kind::none;
    if (code == EACCES || code == EPERM)
        return Kind::blocked;
    if (code == EROFS)
        return Kind::readOnly;
    if (code == ENOSPC || code == EFBIG
#ifdef EDQUOT
        || code == EDQUOT
#endif
    )
        return Kind::diskFull;
    if (code == ENOENT || code == ENOTDIR || code == ENXIO || code == ENODEV)
        return Kind::missing;
    if (code == EBUSY
#ifdef ETXTBSY
        || code == ETXTBSY
#endif
    )
        return Kind::inUse;
    return Kind::other;
}

Kind classify (OsError e) noexcept
{
    return e.win32 ? classifyWin32 ((unsigned long) e.code) : classifyErrno (e.code);
}

Kind classifyText (std::string_view text) noexcept
{
    std::string lower (text);
    std::transform (lower.begin(), lower.end(), lower.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    const auto has = [&lower] (const char* s) { return lower.find (s) != std::string::npos; };
    if (lower.empty())
        return Kind::none;
    if (has ("disk is full") || has ("no space") || has ("not enough space") || has ("disk full") || has ("quota"))
        return Kind::diskFull;
    if (has ("read-only file system") || has ("write-protected") || has ("write protected"))
        return Kind::readOnly;
    if (has ("can't be written to") || has ("permission") || has ("access is denied") || has ("access denied") || has ("not permitted"))
        return Kind::blocked;
    if (has ("being used by another process") || has ("in use by another program"))
        return Kind::inUse;
    if (has ("cannot find the path") || has ("no such file or directory") || has ("not ready"))
        return Kind::missing;
    return Kind::other;
}

OsError lastError() noexcept
{
#if defined(_WIN32)
    if (const auto code = GetLastError(); code != 0)
        return { (int) code, true };
#endif
    return { errno, false };
}

void clearLastError() noexcept
{
#if defined(_WIN32)
    SetLastError (0);
#endif
    errno = 0;
}

Probe probeFolder (const std::string& folderUtf8)
{
    Probe result;
    if (folderUtf8.empty())
    {
        result.kind = Kind::missing;
        return result;
    }
    const auto stamp = (long long) std::chrono::steady_clock::now().time_since_epoch().count();
    auto name = folderUtf8;
    if (name.back() != '/' && name.back() != '\\')
        name += '/';
    name += ".lynx-write-check-" + std::to_string (stamp & 0xffffffffffLL) + ".tmp";
#if defined(_WIN32)
    SetLastError (0);
    const auto wide = upath::wide (name);
    // (deleted when closed: nothing is left behind, also when the process ends)
    const auto h = CreateFileW (wide.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE)
    {
        result.error = { (int) GetLastError(), true };
        result.kind = classify (result.error);
        return result;
    }
    CloseHandle (h);
#else
    errno = 0;
    const auto fd = ::open (name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
    {
        result.error = { errno, false };
        result.kind = classify (result.error);
        return result;
    }
    ::close (fd);
    ::unlink (name.c_str());
#endif
    return result;
}

int controlledFolderAccess()
{
#if defined(_WIN32)
    HKEY key = nullptr;
    if (RegOpenKeyExW (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Defender\\Windows Defender Exploit Guard\\Controlled Folder Access", 0,
                       KEY_READ | KEY_WOW64_64KEY, &key)
        != ERROR_SUCCESS)
        return -1;
    DWORD value = 0, size = sizeof (value), type = 0;
    const auto ok = RegQueryValueExW (key, L"EnableControlledFolderAccess", nullptr, &type, reinterpret_cast<LPBYTE> (&value), &size) == ERROR_SUCCESS
                    && type == REG_DWORD;
    RegCloseKey (key);
    return ok ? (int) value : -1;
#else
    return -1;
#endif
}

Choices choicesFor (Kind kind, bool windows) noexcept
{
    Choices c;
    c.chooseAnother = kind != Kind::none;
    c.windowsSecurity = windows && kind == Kind::blocked;
    return c;
}
} // namespace lynx::writeblock
