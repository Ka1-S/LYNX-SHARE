#include "platform/FileTypes.h"
#include "platform/FileTypesTable.h"
#include "engine/SafeWrite.h"
#include "core/DesktopEntries.h"
#include "platform/Package.h"
#include "platform/Paths.h"

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <thread>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shlobj.h>
 #include <shellapi.h>
#endif

namespace lynx
{
namespace
{
#if JUCE_LINUX || JUCE_BSD
constexpr const char* entryName = "com.lynx_share.LYNX.desktop"; // = the AppStream id inside the AppImage
constexpr const char* marker = "X-LYNX-AppImage=true";

juce::File dataHome()
{
    const auto xdg = juce::SystemStats::getEnvironmentVariable ("XDG_DATA_HOME", {});
    return juce::File::isAbsolutePath (xdg) ? juce::File (xdg) : juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".local/share");
}

juce::File appImageFile()
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {});
    return juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile() ? juce::File (path) : juce::File();
}

// the mounted AppImage: $APPDIR, else two folders above usr/bin/LYNX
juce::File appDir()
{
    const auto env = juce::SystemStats::getEnvironmentVariable ("APPDIR", {});
    if (juce::File::isAbsolutePath (env) && juce::File (env).isDirectory())
        return juce::File (env);
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory().getParentDirectory().getParentDirectory();
}

juce::File entryFile() { return dataHome().getChildFile ("applications").getChildFile (entryName); }
juce::File mimeFile() { return dataHome().getChildFile ("mime/packages/lynx-mime.xml"); }
juce::File iconFile() { return dataHome().getChildFile ("icons/hicolor/256x256/apps/lynx.png"); }

// the Exec= value for one path: quoted with ", \\, ` and $ escaped, then backslashes doubled again (the desktop file's
// own string escaping) and % doubled (field codes)
juce::String quoted (const juce::String& path)
{
    const auto inner = path.replace ("\\", "\\\\").replace ("\"", "\\\"").replace ("`", "\\`").replace ("$", "\\$");
    return ("\"" + inner + "\"").replace ("\\", "\\\\").replace ("%", "%%");
}

void runQuietly (const juce::StringArray& command)
{
    juce::ChildProcess process;
    if (process.start (command, 0))
        process.waitForProcessToFinish (5000);
}

void refreshDesktopDatabases()
{
    // (both tools are optional: the desktop picks the files up by itself at its next scan)
    runQuietly ({ "update-mime-database", dataHome().getChildFile ("mime").getFullPathName() });
    runQuietly ({ "update-desktop-database", dataHome().getChildFile ("applications").getFullPathName() });
}

// Issue #278 (round 190qr): an entry another program made for this AppImage (Gear Lever, AppImageLauncher, appimaged:
// their own .desktop file in the user's applications folder, pointing at the AppImage they keep), else none
juce::File managerEntry (const juce::File& appImage)
{
    if (appImage == juce::File())
        return {};
    const auto path = appImage.getFullPathName().toStdString();
    const auto folder = dataHome().getChildFile ("applications");
    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, "*.desktop", juce::File::findFiles))
    {
        const auto file = entry.getFile();
        if (file == entryFile() || file.getSize() > 64 * 1024)
            continue;
        if (desktopentries::startsAppImage (file.loadFileAsString().toStdString(), path))
            return file;
    }
    return {};
}

bool writeEntry (const juce::File& appImage)
{
    auto text = appDir().getChildFile (entryName).loadFileAsString();
    if (text.isEmpty())
        text = "[Desktop Entry]\nType=Application\nName=LYNX SHARE\nIcon=lynx\nTerminal=false\nCategories=AudioVideo;Audio;Midi;Music;Sequencer;\n"
               "MimeType=" + juce::String (filetypes::desktopMimeTypes) + "\n"; // (round 190yw: resources/file-types.tsv)
    juce::StringArray lines;
    lines.addLines (text);
    lines.removeEmptyStrings();
    for (int i = lines.size(); --i >= 0;)
        if (lines[i].startsWith ("Exec=") || lines[i].startsWith ("TryExec=") || lines[i].startsWith ("X-LYNX-"))
            lines.remove (i);
    lines.insert (1, "Exec=" + quoted (appImage.getFullPathName()) + " %F");
    lines.insert (2, "TryExec=" + appImage.getFullPathName());
    lines.add (marker);

    // (round 193d: Unix line ends. With JUCE's CR LF registerFileTypes never found its own TryExec line, and wrote the entry again at every start)
    const auto ok = entryFile().getParentDirectory().createDirectory() && safewrite::replaceWithText (entryFile(), lines.joinIntoString ("\n") + "\n", false, false, "\n");
    if (const auto icon = appDir().getChildFile ("lynx.png"); icon.existsAsFile() && iconFile().getParentDirectory().createDirectory())
        icon.copyFileTo (iconFile());
    if (const auto mime = appDir().getChildFile ("usr/share/mime/packages/lynx-mime.xml"); mime.existsAsFile() && mimeFile().getParentDirectory().createDirectory())
        mime.copyFileTo (mimeFile());
    refreshDesktopDatabases();
    return ok;
}
#endif
} // namespace

bool runningAsAppImage()
{
   #if JUCE_LINUX || JUCE_BSD
    return appImageFile() != juce::File();
   #else
    return false;
   #endif
}

bool appImageInMenuByManager()
{
   #if JUCE_LINUX || JUCE_BSD
    return managerEntry (appImageFile()) != juce::File();
   #else
    return false;
   #endif
}

bool appImageMenuEntryInstalled()
{
   #if JUCE_LINUX || JUCE_BSD
    return entryFile().loadFileAsString().contains (marker);
   #else
    return false;
   #endif
}

bool setAppImageMenuEntry (bool on)
{
   #if JUCE_LINUX || JUCE_BSD
    if (on) // (issue #278: an AppImage manager's entry already puts this AppImage in the menu: no second one)
        return runningAsAppImage() && (appImageInMenuByManager() || writeEntry (appImageFile()));
    if (! appImageMenuEntryInstalled())
        return true;
    entryFile().deleteFile();
    mimeFile().deleteFile();
    // the icon stays when the .tar.gz's install.sh put LYNX in the menu too (it uses the same icon file)
    if (! dataHome().getChildFile ("applications/lynx.desktop").existsAsFile())
        iconFile().deleteFile();
    refreshDesktopDatabases();
    return true;
   #else
    juce::ignoreUnused (on);
    return false;
   #endif
}

void registerFileTypes()
{
   #if JUCE_LINUX || JUCE_BSD
    // issue #278 (round 190qr): an AppImage manager (Gear Lever, AppImageLauncher...) put this AppImage in the menu with
    // an entry of its own: LYNX's entry goes, or the menu lists LYNX SHARE twice (the type file and the icon stay: the
    // manager's entry is a copy of LYNX's own, MimeType included). Else, the AppImage moved or was replaced
    // (AppImageUpdate keeps the old file name only with -O): follow it.
    if (const auto appImage = appImageFile(); appImage != juce::File() && appImageMenuEntryInstalled())
    {
        if (managerEntry (appImage) != juce::File())
        {
            entryFile().deleteFile();
            refreshDesktopDatabases();
        }
        else if (! entryFile().loadFileAsString().contains ("TryExec=" + appImage.getFullPathName() + "\n"))
            writeEntry (appImage);
    }
   #endif

   #if JUCE_WINDOWS
    // the Microsoft Store build: its manifest declares the file types (and HKCU writes would only reach the package's
    // private copy of the registry)
    if (platform::runningPackaged())
        return;
    if (platform::testMode()) // (a test build never takes over the user's file types)
        return;
    using juce::WindowsRegistry;
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
    const juce::String classes = "HKEY_CURRENT_USER\\Software\\Classes\\";
    const juce::String progId (filetypes::ownerProgId);
    const auto command = "\"" + exe + "\" \"%1\"";
    const auto icon = "\"" + exe + "\",-2"; // resource id 2 in resources/LYNX.rc: the project-file icon

    // the owner types of resources/file-types.tsv (round 190yw): .lynx projects and .lynxpack packages (Online
    // Sessions, round 168a: a project a friend sent, or a part sent back). Other programs' types (.flp, .als, .mid...)
    // are only offered in "Open with", by the installer's choice: LYNX.exe never adds them by itself.
    bool current = WindowsRegistry::getValue (classes + progId + "\\shell\\open\\command\\") == command
                   && WindowsRegistry::getValue (classes + progId + "\\DefaultIcon\\") == icon;
    for (const auto& type : filetypes::table)
        if (type.owner)
            current = current && WindowsRegistry::getValue (classes + "." + type.extension + "\\") == progId;
    if (current)
        return;

    for (const auto& type : filetypes::table)
    {
        if (! type.owner)
            continue;
        WindowsRegistry::setValue (classes + "." + type.extension + "\\", progId);
        WindowsRegistry::setValue (classes + "." + type.extension + "\\Content Type", juce::String (type.mime));
    }
    WindowsRegistry::setValue (classes + progId + "\\", juce::String (filetypes::ownerDescription));
    WindowsRegistry::setValue (classes + progId + "\\DefaultIcon\\", icon);
    WindowsRegistry::setValue (classes + progId + "\\shell\\open\\command\\", command);
    // Explorer caches icons per type: tell it the association changed
    SHChangeNotify (SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
   #endif
}

namespace
{
std::atomic<int> opensPending { 0 };

std::function<bool (const juce::String&)>& systemOpenStandIn()
{
    static std::function<bool (const juce::String&)> standIn;
    return standIn;
}

// the shell asked to open `target` on this thread (juce::Process::openDocument's call on Windows)
bool openNow (const juce::String& target)
{
    if (auto& standIn = systemOpenStandIn())
        return standIn (target);
    return juce::Process::openDocument (target, {});
}

bool openOffThread (const juce::String& target, std::function<void()> failed)
{
   #if JUCE_WINDOWS
    ++opensPending;
    // (a thread per open: they are rare, a user's click each, and the shell may keep one waiting for seconds)
    std::thread ([target, failed = std::move (failed)]() mutable {
        const auto com = CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        const auto ok = openNow (target);
        if (SUCCEEDED (com))
            CoUninitialize();
        if (! ok && failed)
            juce::MessageManager::callAsync (std::move (failed));
        --opensPending;
    }).detach();
    return true;
   #else
    const auto ok = openNow (target);
    if (! ok && failed)
        failed();
    return true;
   #endif
}
} // namespace

bool openWithSystem (const juce::File& fileOrFolder, std::function<void()> failed)
{
    if (! fileOrFolder.exists())
        return false;
    return openOffThread (fileOrFolder.getFullPathName(), std::move (failed));
}

bool openLinkWithSystem (const juce::String& url)
{
    if (url.trim().isEmpty())
        return false;
    auto u = juce::URL (url.trim()).toString (true);
    if (u.containsChar ('@') && ! u.containsChar (':')) // (as juce::URL::launchInDefaultBrowser)
        u = "mailto:" + u;
    return openOffThread (u, {});
}

bool openAddressWithSystem (const juce::String& address)
{
    if (address.trim().isEmpty())
        return false;
    return openOffThread (address, {});
}

int systemOpensPending() noexcept
{
    return opensPending.load();
}

void setSystemOpenForTest (std::function<bool (const juce::String&)> standIn)
{
    systemOpenStandIn() = std::move (standIn);
}

bool showFileProperties (const juce::File& file)
{
   #if JUCE_WINDOWS
    if (! file.exists())
        return false;
    const auto path = file.getFullPathName();
    SHELLEXECUTEINFOW info {};
    info.cbSize = sizeof (info);
    info.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_NOCLOSEPROCESS; // (FL's mask 0xc)
    info.lpVerb = L"properties";
    info.lpFile = path.toWideCharPointer();
    info.nShow = SW_SHOW;
    const auto ok = ShellExecuteExW (&info) != FALSE;
    if (info.hProcess != nullptr)
        CloseHandle (info.hProcess);
    return ok;
   #else
    juce::ignoreUnused (file);
    return false;
   #endif
}
} // namespace lynx
