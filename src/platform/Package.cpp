#include "platform/Package.h"
#include "platform/DeletableFileStream.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include "core/StorePackage.h"
#include "platform/Paths.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace lynx::platform
{
namespace
{
struct Identity
{
    juce::String family, fullName;
    bool simulated = false;
};

const Identity& identity()
{
    static const Identity id = [] {
        Identity result;
       #if JUCE_WINDOWS
        // looked up at run time: kernel32 has them since Windows 8, and MinGW's appmodel.h depends on _WIN32_WINNT
        using GetName = LONG (WINAPI*) (UINT32*, PWSTR);
        if (auto* kernel = GetModuleHandleW (L"kernel32.dll"))
        {
            const auto query = [kernel] (const char* function) -> juce::String {
                auto* get = reinterpret_cast<GetName> (reinterpret_cast<void*> (GetProcAddress (kernel, function)));
                if (get == nullptr)
                    return {};
                UINT32 length = 0;
                if (get (&length, nullptr) != ERROR_INSUFFICIENT_BUFFER || length == 0 || length > 1024)
                    return {}; // APPMODEL_ERROR_NO_PACKAGE: a normal, unpackaged process
                std::wstring name (length, L'\0');
                if (get (&length, name.data()) != ERROR_SUCCESS)
                    return {};
                return juce::String (name.c_str());
            };
            result.family = query ("GetCurrentPackageFamilyName");
            result.fullName = query ("GetCurrentPackageFullName");
        }
       #endif
        if (result.family.isEmpty())
        {
            const auto simulated = juce::SystemStats::getEnvironmentVariable ("LYNX_SIMULATE_PACKAGE_FAMILY", {}).trim();
            if (simulated.isNotEmpty() && ! simulated.containsAnyOf ("\\/:*?\"<>|"))
            {
                result.family = simulated;
                result.simulated = true;
            }
        }
        return result;
    }();
    return id;
}

// Copies the installer build's preferences once (core/StorePackage.h lists what comes along).
void migrateFromUnpackaged (const juce::File& target)
{
    const auto marker = target.getChildFile (store::migrationMarker);
    if (marker.exists())
        return;
    // a packaged process reading %APPDATA%\LYNX sees the real folder merged with its redirected one; the redirected
    // one is `target` itself, so whatever is found there that `target` lacks is the real, unpackaged folder's
    const auto old = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("LYNX");
    juce::StringArray copied;
    if (old.isDirectory() && old != target)
    {
        for (const auto& entry : juce::RangedDirectoryIterator (old, false, "*", juce::File::findFilesAndDirectories))
        {
            const auto& file = entry.getFile();
            const auto name = file.getFileName();
            if (! store::migratesFromUnpackaged (name.toStdString(), entry.isDirectory()))
                continue;
            const auto destination = target.getChildFile (name);
            if (destination.exists())
                continue; // never overwrite what the packaged LYNX already has
            if (entry.isDirectory() ? file.copyDirectoryTo (destination) : file.copyFileTo (destination))
                copied.add (name);
        }
    }
    safewrite::replaceWithText (marker, "Copied from " + old.getFullPathName() + " on first start of the packaged LYNX SHARE:\n"
                            + copied.joinIntoString ("\n") + "\n");
}
} // namespace

bool runningPackaged() { return identity().family.isNotEmpty(); }
juce::String packageFamilyName() { return identity().family; }
juce::String packageFullName() { return identity().fullName; }

juce::File packagedSettingsFolder()
{
    static const juce::File folder = [] {
        if (! runningPackaged())
            return juce::File();
       #if JUCE_WINDOWS
        const auto local = juce::File::getSpecialLocation (juce::File::windowsLocalAppData).getFullPathName();
       #else
        const auto local = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getFullPathName();
       #endif
        const auto path = store::packagedSettingsFolder (local.toStdString(), packageFamilyName().toStdString());
        if (path.empty())
            return juce::File();
        juce::File f (lynx::utf8text::toJuce (path));
        if (! f.createDirectory())
            return juce::File();
        migrateFromUnpackaged (f);
        return f;
    }();
    return folder;
}

#if JUCE_WINDOWS
namespace
{
juce::Result windowsError (DWORD code)
{
    WCHAR text[512] {};
    FormatMessageW (FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, 0, text, (DWORD) std::size (text) - 1, nullptr);
    return juce::Result::fail (text[0] != 0 ? juce::String (text).trim() : "Windows error " + juce::String ((int) code));
}
} // namespace

DeletableFileStream::DeletableFileStream (const juce::File& file) : path (file.getFullPathName())
{
    const auto h = CreateFileW (path.toWideCharPointer(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    LARGE_INTEGER length {}, zero {};
    if (h == INVALID_HANDLE_VALUE || SetFilePointerEx (h, zero, &length, FILE_END) == 0)
    {
        status = windowsError (GetLastError());
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle (h);
        return;
    }
    handle = h;
    at = end = length.QuadPart;
    buffer.malloc (size);
}

DeletableFileStream::~DeletableFileStream()
{
    if (handle != nullptr)
    {
        empty();
        CloseHandle ((HANDLE) handle);
    }
}

bool DeletableFileStream::put (const void* data, size_t bytes)
{
    for (auto* from = static_cast<const char*> (data); bytes > 0;)
    {
        DWORD written = 0;
        const auto part = (DWORD) std::min (bytes, (size_t) (64 * 1024 * 1024));
        const auto ok = WriteFile ((HANDLE) handle, from, part, &written, nullptr) != 0;
        if (! ok || written == 0)
        {
            status = windowsError (ok ? ERROR_WRITE_FAULT : GetLastError()); // (nothing written and no error: Windows would say that all went well)
            return false;
        }
        at += (juce::int64) written;
        end = std::max (end, at);
        from += written;
        bytes -= written;
    }
    return true;
}

bool DeletableFileStream::empty()
{
    return used == 0 || put (buffer.get(), std::exchange (used, 0));
}

bool DeletableFileStream::write (const void* data, size_t bytes)
{
    if (handle == nullptr)
        return false;
    if (used + bytes > size && ! empty())
        return false;
    if (bytes >= size)
        return put (data, bytes);
    std::memcpy (buffer.get() + used, data, bytes);
    used += bytes;
    return true;
}

bool DeletableFileStream::stillThere() const
{
    FILE_STANDARD_INFO info {};
    if (GetFileInformationByHandleEx ((HANDLE) handle, FileStandardInfo, &info, sizeof (info)) != 0 && (info.DeletePending || info.NumberOfLinks == 0 || info.EndOfFile.QuadPart < end))
        return false;
    if (GetFileAttributesW (path.toWideCharPointer()) != INVALID_FILE_ATTRIBUTES)
        return true;
    const auto code = GetLastError(); // (another answer than "not there", from a network drive say, proves nothing)
    return code != ERROR_FILE_NOT_FOUND && code != ERROR_PATH_NOT_FOUND;
}

void DeletableFileStream::flush()
{
    if (handle == nullptr || ! empty())
        return;
    if (FlushFileBuffers ((HANDLE) handle) == 0)
        status = windowsError (GetLastError());
    // (another program may delete or move it too while it is open: then the export has no file, and it is no success)
    else if (! stillThere())
        status = windowsError (ERROR_FILE_NOT_FOUND);
}

bool DeletableFileStream::setPosition (juce::int64 position)
{
    if (handle == nullptr || ! empty())
        return false;
    LARGE_INTEGER to {}, now {};
    to.QuadPart = position;
    if (SetFilePointerEx ((HANDLE) handle, to, &now, FILE_BEGIN) == 0)
        return false;
    at = now.QuadPart;
    return at == position;
}
#endif

bool relaunchApp (const juce::File& fileToOpen)
{
    const auto file = fileToOpen == juce::File() ? juce::String() : fileToOpen.getFullPathName();
    safewrite::flushPendingWrites (30000); // (round 192b: the new LYNX reads the settings that may still wait for the disk)
   #if JUCE_WINDOWS
    if (runningPackaged() && ! identity().simulated && file.isEmpty())
    {
        const auto target = juce::String (store::appsFolderTarget (packageFamilyName().toStdString()));
        const auto result = (INT_PTR) ShellExecuteW (nullptr, L"open", target.toWideCharPointer(), nullptr, nullptr, SW_SHOWNORMAL);
        if (result > 32)
            return true;
    }
    if (runningPackaged() && ! identity().simulated && file.isNotEmpty())
    {
        // (round 192a: with a file by the package's own command, resources/msix/AppxManifest.xml.in: the program inside the package can't be
        // started from here, and the file itself may belong to another program)
        const auto alias = juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {})).getChildFile ("Microsoft\\WindowsApps\\lynx.exe").getFullPathName();
        if ((INT_PTR) ShellExecuteW (nullptr, L"open", alias.toWideCharPointer(), file.quoted().toWideCharPointer(), nullptr, SW_SHOWNORMAL) > 32)
            return true;
    }
   #endif
   #if JUCE_MAC
    // (issue #441, round 193d: the program inside the bundle, opened as a file, runs in a Terminal window: measured on macOS 15.
    // The bundle is opened, and `open` is waited for: the caller quits next)
    if (const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile); app.isDirectory())
    {
        juce::ChildProcess open;
        juce::StringArray command { "/usr/bin/open", "-n" };
        for (const auto* name : { "LYNX_PROFILE_DIR", "LYNX_OFFLINE", "LYNX_NO_FL", "LYNX_CONTROL_ENABLED", "LYNX_CONTROL_DISCOVERY" }) // (round 192a: `open` starts it without this program's surroundings: another profile)
            if (const auto value = juce::SystemStats::getEnvironmentVariable (name, {}); value.isNotEmpty())
                command.addArray ({ "--env", juce::String (name) + "=" + value });
        command.add (app.getFullPathName());
        if (file.isNotEmpty())
            command.addArray ({ "--args", file });
        if (open.start (command, 0) && open.waitForProcessToFinish (10000) && open.getExitCode() == 0)
            return true;
    }
   #endif
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).startAsProcess (file.isEmpty() ? file : file.quoted());
}

juce::String packageReport()
{
    juce::StringArray lines;
    bool ok = true;
    const auto& id = identity();
    lines.add ("packaged=" + juce::String (runningPackaged() ? (id.simulated ? "simulated" : "yes") : "no"));
    lines.add ("family=" + id.family);
    lines.add ("fullName=" + id.fullName);
    lines.add ("exe=" + juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName());
    const auto settings = settingsFolder();
    lines.add ("settings=" + settings.getFullPathName());
    lines.add ("cache=" + cacheFolder ("wavecache").getFullPathName());
    lines.add ("temp=" + juce::File::getSpecialLocation (juce::File::tempDirectory).getFullPathName());
    lines.add ("pluginFolders=" + standardPluginFolders().toString());

    if (runningPackaged())
    {
        // the settings folder must be the package's real folder, so Explorer and other programs find its files
        // (LYNX_PROFILE_DIR, a test profile, wins over the package folder on purpose)
        const auto expected = packagedSettingsFolder();
        const bool profile = profileOverride() != juce::File();
        const bool inPackageData = expected != juce::File() && settings == expected;
        lines.add ("settingsIsPackageFolder=" + juce::String (inPackageData ? "yes" : profile ? "no (LYNX_PROFILE_DIR)" : "NO"));
        ok = ok && (inPackageData || profile);
        lines.add ("migration=" + settings.getChildFile (store::migrationMarker).loadFileAsString().replace ("\n", " | ").trim());
    }

    // a file written to the settings folder can be read back (the CI step checks it from outside the package too)
    const auto probe = settings.getChildFile ("package-probe.txt");
    const auto stamp = juce::String (juce::Time::currentTimeMillis());
    const bool wrote = safewrite::replaceWithText (probe, stamp) && probe.loadFileAsString() == stamp;
    lines.add ("probe=" + probe.getFullPathName() + (wrote ? " written" : " FAILED"));
    ok = ok && wrote;
    if (! runningPackaged())
        probe.deleteFile(); // (packaged, it stays: the release workflow looks for it from outside the package)
    lines.add (juce::String ("result=") + (ok ? "OK" : "FAILED"));
    return lines.joinIntoString ("\n") + "\n";
}
} // namespace lynx::platform
