#include "engine/SafeWrite.h"
#include "ui/Downloader.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "engine/SafeText.h"

// Round 190xa: see ui/Downloader.h. Only in builds with LYNX_DOWNLOADER (never in the Microsoft Store package).

#include <atomic>
#include <cstring>
#include <mutex>

#include "core/Offline.h"
#include "core/SampleAnalysis.h"
#include "core/SampleFiles.h"
#include "core/UpdateCheck.h"
#include "engine/OpusFormat.h"
#include "platform/Paths.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

namespace juce { extern std::atomic<juce::uint32> lynxChildProcessStarts; } // (JUCE fix 510, round 191p: its own starts are counted too)

#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <cerrno>
 #include <fcntl.h>
 #include <signal.h>
 #include <spawn.h>
 #include <sys/stat.h>
 #include <sys/wait.h>
 #include <unistd.h>
extern char** environ;
#endif

namespace lynx::downloader
{
namespace
{
juce::String fromUtf8 (const std::string& s) { return lynx::utf8text::toJuce (s); }
juce::String env (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}).trim(); }

const char* osName()
{
   #if JUCE_WINDOWS
    return "windows";
   #elif JUCE_MAC
    return "macos";
   #else
    return "linux";
   #endif
}

const char* cpuName()
{
   #if defined(__aarch64__) || defined(_M_ARM64)
    return "arm64";
   #else
    return "x86_64";
   #endif
}

juce::String userAgent() { return "LYNX-SHARE/" + juce::String (JUCE_APPLICATION_VERSION_STRING) + " (downloader setup)"; }

juce::String& releaseUrlOverride()
{
    static juce::String url;
    return url;
}
juce::String releaseUrl()
{
    if (releaseUrlOverride().isNotEmpty())
        return releaseUrlOverride();
    if (const auto e = env ("LYNX_DOWNLOADER_RELEASE_URL"); e.isNotEmpty() && platform::testMode())
        return e;
    return latestReleaseUrl;
}

juce::String& jsReleaseUrlOverride()
{
    static juce::String url;
    return url;
}
juce::String jsReleaseUrl()
{
    if (jsReleaseUrlOverride().isNotEmpty())
        return jsReleaseUrlOverride();
    if (const auto e = env ("LYNX_JS_RUNTIME_RELEASE_URL"); e.isNotEmpty() && platform::testMode())
        return e;
    return jsRuntimeReleaseUrl;
}

juce::File& checkBase()
{
    static juce::File base;
    return base;
}
juce::File settingsPath (const juce::String& name) { return checkBase() != juce::File() ? checkBase().getChildFile (name) : platform::settingsFile (name); }

std::atomic<int>& consentAnswer()
{
    static std::atomic<int> a { -1 };
    return a;
}

std::atomic<int>& jsConsentAnswer()
{
    static std::atomic<int> a { -1 };
    return a;
}

std::atomic<int>& runningCount()
{
    static std::atomic<int> n { 0 };
    return n;
}

#if JUCE_WINDOWS
// A PE image for this kind of CPU ("MZ", then "PE\0\0" with an x64, ARM64 or x86 machine)
bool isWindowsProgram (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk())
        return false;
    unsigned char head[4096] = {};
    const auto n = in.read (head, (int) sizeof (head));
    if (n < 64 || head[0] != 'M' || head[1] != 'Z')
        return false;
    const auto pe = (int) (head[0x3c] | (head[0x3d] << 8) | (head[0x3e] << 16) | ((unsigned) head[0x3f] << 24));
    if (pe < 64 || pe + 6 > n || head[pe] != 'P' || head[pe + 1] != 'E' || head[pe + 2] != 0 || head[pe + 3] != 0)
        return false;
    const auto machine = head[pe + 4] | (head[pe + 5] << 8);
    return machine == 0x8664 || machine == 0xAA64 || machine == 0x014c;
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// A process of our own: an argument list (never a shell), stdout and stderr in one pipe, stdin from the null device, and
// an end that reaches only the process tree it started (Windows: a job object that kills its members when closed;
// macOS / Linux: a process group of its own: the downloader's single-file build starts a child of its own).
class ToolProcess
{
public:
    ToolProcess() = default;
    ToolProcess (const ToolProcess&) = delete;
    ToolProcess& operator= (const ToolProcess&) = delete;
    ~ToolProcess()
    {
        if (started)
            stop();
        closePipe();
       #if JUCE_WINDOWS
        if (process != nullptr)
            CloseHandle (process);
        if (job != nullptr)
            CloseHandle (job); // (KILL_ON_JOB_CLOSE: anything still in it ends here)
       #endif
    }

    bool start (const juce::StringArray& args)
    {
        if (args.isEmpty() || started)
            return false;
        juce::lynxChildProcessStarts.fetch_add (1, std::memory_order_relaxed); // (round 191p: the RAM readout lists the tree again)
       #if JUCE_WINDOWS
        // only a Windows program: a damaged or foreign file would make Windows show its own "unsupported 16-bit
        // application" box on the user's screen (a custom path pointing at anything, round 190xa's Windows run)
        if (! isWindowsProgram (juce::File (args[0])))
            return false;
        job = CreateJobObjectW (nullptr, nullptr);
        if (job == nullptr)
            return false;
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits {};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject (job, JobObjectExtendedLimitInformation, &limits, sizeof (limits));
        SECURITY_ATTRIBUTES sa { sizeof (SECURITY_ATTRIBUTES), nullptr, TRUE };
        HANDLE writeEnd = nullptr;
        if (! CreatePipe (&readEnd, &writeEnd, &sa, 1 << 16))
            return false;
        SetHandleInformation (readEnd, HANDLE_FLAG_INHERIT, 0);
        HANDLE nul = CreateFileW (L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
        // only these two handles reach the child (nothing else of LYNX's)
        HANDLE inherit[2] { writeEnd, nul };
        SIZE_T attrSize = 0;
        InitializeProcThreadAttributeList (nullptr, 1, 0, &attrSize);
        juce::HeapBlock<char> attrBytes (attrSize, true);
        auto* attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST> (attrBytes.getData());
        const bool haveAttrs = InitializeProcThreadAttributeList (attrs, 1, 0, &attrSize)
                               && UpdateProcThreadAttribute (attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof (inherit), nullptr, nullptr);
        STARTUPINFOEXW si {};
        si.StartupInfo.cb = sizeof (si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = nul;
        si.StartupInfo.hStdOutput = writeEnd;
        si.StartupInfo.hStdError = writeEnd;
        si.lpAttributeList = haveAttrs ? attrs : nullptr;
        juce::String commandLine;
        for (const auto& a : args)
            commandLine << (commandLine.isEmpty() ? "" : " ") << quote (a);
        auto environment = environmentBlock();
        PROCESS_INFORMATION pi {};
        DWORD oldMode = 0;
        SetThreadErrorMode (SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &oldMode); // (no system box for a bad image)
        const auto ok = CreateProcessW (args[0].toWideCharPointer(), (LPWSTR) commandLine.toWideCharPointer(), nullptr, nullptr, TRUE,
                                        CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | (haveAttrs ? EXTENDED_STARTUPINFO_PRESENT : 0),
                                        environment.data(), nullptr, &si.StartupInfo, &pi);
        SetThreadErrorMode (oldMode, nullptr);
        if (haveAttrs)
            DeleteProcThreadAttributeList (attrs);
        CloseHandle (writeEnd);
        if (nul != INVALID_HANDLE_VALUE)
            CloseHandle (nul);
        if (! ok)
            return false;
        AssignProcessToJobObject (job, pi.hProcess);
        ResumeThread (pi.hThread);
        CloseHandle (pi.hThread);
        process = pi.hProcess;
       #else
        int fds[2];
        if (pipe (fds) != 0)
            return false;
        fcntl (fds[0], F_SETFD, FD_CLOEXEC);
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init (&actions);
        posix_spawn_file_actions_addclose (&actions, fds[0]);
        posix_spawn_file_actions_addopen (&actions, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_adddup2 (&actions, fds[1], 1);
        posix_spawn_file_actions_adddup2 (&actions, fds[1], 2);
        posix_spawn_file_actions_addclose (&actions, fds[1]);
        posix_spawnattr_t attr;
        posix_spawnattr_init (&attr);
        sigset_t none, all;
        sigemptyset (&none);
        sigfillset (&all);
        sigdelset (&all, SIGKILL);
        sigdelset (&all, SIGSTOP);
        posix_spawnattr_setsigmask (&attr, &none);
        posix_spawnattr_setsigdefault (&attr, &all);
        posix_spawnattr_setpgroup (&attr, 0); // (a process group of its own: the end reaches its children too)
        posix_spawnattr_setflags (&attr, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
        std::vector<std::string> argStore, envStore;
        for (const auto& a : args)
            argStore.push_back (a.toStdString());
        std::vector<char*> argv;
        for (auto& a : argStore)
            argv.push_back (a.data());
        argv.push_back (nullptr);
        for (char** e = environ; e != nullptr && *e != nullptr; ++e)
            if (std::strncmp (*e, "PYTHONIOENCODING=", 17) != 0 && std::strncmp (*e, "PYTHONUTF8=", 11) != 0)
                envStore.emplace_back (*e);
        envStore.emplace_back ("PYTHONIOENCODING=utf-8");
        envStore.emplace_back ("PYTHONUTF8=1");
        std::vector<char*> envp;
        for (auto& e : envStore)
            envp.push_back (e.data());
        envp.push_back (nullptr);
        pid_t child = -1;
        const auto rc = posix_spawn (&child, argv[0], &actions, &attr, argv.data(), envp.data());
        posix_spawn_file_actions_destroy (&actions);
        posix_spawnattr_destroy (&attr);
        close (fds[1]);
        if (rc != 0)
        {
            close (fds[0]);
            return false;
        }
        pid = child;
        readFd = fds[0];
        fcntl (readFd, F_SETFL, fcntl (readFd, F_GETFL) | O_NONBLOCK);
       #endif
        started = true;
        ++runningCount();
        return true;
    }

    // What the process wrote since the last call (empty: nothing new)
    std::string read()
    {
        std::string out;
        char buffer[4096];
       #if JUCE_WINDOWS
        for (;;)
        {
            DWORD available = 0;
            if (readEnd == nullptr || ! PeekNamedPipe (readEnd, nullptr, 0, nullptr, &available, nullptr) || available == 0)
                break;
            DWORD got = 0;
            if (! ReadFile (readEnd, buffer, (DWORD) juce::jmin<DWORD> (available, (DWORD) sizeof (buffer)), &got, nullptr) || got == 0)
                break;
            out.append (buffer, got);
        }
       #else
        for (;;)
        {
            if (readFd < 0)
                break;
            const auto n = ::read (readFd, buffer, sizeof (buffer));
            if (n <= 0)
                break;
            out.append (buffer, (std::size_t) n);
        }
       #endif
        return out;
    }

    bool running()
    {
        if (! started || ended)
            return false;
       #if JUCE_WINDOWS
        if (WaitForSingleObject (process, 0) == WAIT_TIMEOUT)
            return true;
        DWORD code = 1;
        GetExitCodeProcess (process, &code);
        exit = (int) code;
        // (the downloader's own child may still hold the pipe: the job ends it with its parent)
        TerminateJobObject (job, (UINT) code);
       #else
        int status = 0;
        const auto r = waitpid (pid, &status, WNOHANG);
        if (r == 0)
            return true;
        exit = r == pid ? (WIFEXITED (status) ? WEXITSTATUS (status) : 128 + (WIFSIGNALED (status) ? WTERMSIG (status) : 0)) : 1;
        ::kill (-pid, SIGKILL); // (the group's other members, if any; the leader is reaped, but nothing reuses the group id
                                //  while a member lives)
       #endif
        ended = true;
        --runningCount();
        return false;
    }

    // Ends the process tree it started (and nothing else)
    void stop()
    {
        if (! started || ended)
            return;
       #if JUCE_WINDOWS
        TerminateJobObject (job, 1);
        WaitForSingleObject (process, 5000);
        exit = 1;
       #else
        // a polite end first (the downloader removes its partial file), then the group is killed; the leader stays a
        // zombie until then, so its id (the group's) can't be reused under us
        ::kill (-pid, SIGTERM);
        siginfo_t info {};
        for (int i = 0; i < 30; ++i)
        {
            info.si_pid = 0;
            if (waitid (P_PID, (id_t) pid, &info, WEXITED | WNOHANG | WNOWAIT) == 0 && info.si_pid == pid)
                break;
            juce::Thread::sleep (50);
        }
        ::kill (-pid, SIGKILL);
        int status = 0;
        waitpid (pid, &status, 0);
        exit = 128 + SIGTERM;
       #endif
        ended = true;
        --runningCount();
    }

    int exitCode() const noexcept { return exit; }

private:
    void closePipe()
    {
       #if JUCE_WINDOWS
        if (readEnd != nullptr)
            CloseHandle (readEnd);
        readEnd = nullptr;
       #else
        if (readFd >= 0)
            close (readFd);
        readFd = -1;
       #endif
    }

   #if JUCE_WINDOWS
    // CommandLineToArgvW's rules (what the downloader's runtime reads)
    static juce::String quote (const juce::String& a)
    {
        if (a.isNotEmpty() && ! a.containsAnyOf (" \t\n\v\""))
            return a;
        juce::String out ("\"");
        int slashes = 0;
        for (auto p = a.getCharPointer(); ! p.isEmpty(); ++p)
        {
            const auto c = *p;
            if (c == '\\')
            {
                ++slashes;
                continue;
            }
            if (c == '"')
                out << juce::String::repeatedString ("\\", slashes * 2 + 1) << "\"";
            else
                out << juce::String::repeatedString ("\\", slashes) << juce::String::charToString (c);
            slashes = 0;
        }
        out << juce::String::repeatedString ("\\", slashes * 2) << "\"";
        return out;
    }

    // LYNX's environment, with the downloader's text output in UTF-8 (file names in any script)
    static std::vector<wchar_t> environmentBlock()
    {
        std::vector<wchar_t> block;
        if (auto* strings = GetEnvironmentStringsW())
        {
            for (auto* p = strings; *p != 0; p += wcslen (p) + 1)
                if (_wcsnicmp (p, L"PYTHONIOENCODING=", 17) != 0 && _wcsnicmp (p, L"PYTHONUTF8=", 11) != 0)
                    block.insert (block.end(), p, p + wcslen (p) + 1);
            FreeEnvironmentStringsW (strings);
        }
        for (const auto* extra : { L"PYTHONIOENCODING=utf-8", L"PYTHONUTF8=1" })
            block.insert (block.end(), extra, extra + wcslen (extra) + 1);
        block.push_back (0);
        return block;
    }

    HANDLE job = nullptr, process = nullptr, readEnd = nullptr;
   #else
    pid_t pid = -1;
    int readFd = -1;
   #endif
    bool started = false, ended = false;
    int exit = -1;
};

// ---------------------------------------------------------------------------------------------------------------------
// GitHub (the release list, the checksums, the file): a plain GET. Linux: the curl program (LYNX is built without libcurl,
// JUCE_USE_CURL=0), as the updater; elsewhere the system's HTTP stack. "" or the reason.
// ---------------------------------------------------------------------------------------------------------------------
juce::String httpGet (const juce::String& url, const juce::File& dest, std::int64_t maxBytes, const std::function<bool()>& cancelled,
                      const std::function<void (double)>& progress, std::int64_t expected)
{
    if (offline::enabled())
        return tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded.");
    dest.getParentDirectory().createDirectory();
    dest.deleteFile();
   #if JUCE_LINUX || JUCE_BSD
    juce::ChildProcess child;
    if (! child.start ({ "curl", "-sS", "-L", "--proto", "=http,https", "--max-redirs", "8", "--connect-timeout", "15", "--speed-limit", "1",
                         "--speed-time", "45", "--max-filesize", juce::String (maxBytes), "-A", userAgent(), "-o", dest.getFullPathName(), "-w",
                         "%{http_code}", url },
                       juce::ChildProcess::wantStdOut))
        return tr ("the curl program is missing (install curl, then try again)");
    while (child.isRunning())
    {
        if (cancelled && cancelled())
        {
            child.kill();
            dest.deleteFile();
            return tr ("Cancelled");
        }
        if (progress && expected > 0)
            progress (juce::jlimit (0.0, 1.0, (double) dest.getSize() / (double) expected));
        juce::Thread::sleep (100);
    }
    const auto code = child.readAllProcessOutput().trim().getIntValue();
    if (code != 200 || child.getExitCode() != 0)
    {
        dest.deleteFile();
        return child.getExitCode() == 63 ? trd ("The file is larger than expected.") : code == 0 ? tr ("no connection") : "HTTP " + juce::String (code);
    }
    return {};
   #else
    juce::WebInputStream web (juce::URL (url), false);
    web.withExtraHeaders ("User-Agent: " + userAgent()).withConnectionTimeout (20000).withNumRedirectsToFollow (8);
    if (! web.connect (nullptr))
        return tr ("no connection");
    if (web.getStatusCode() != 200)
        return "HTTP " + juce::String (web.getStatusCode());
    const auto total = web.getTotalLength() > 0 ? web.getTotalLength() : expected;
    juce::FileOutputStream out (dest);
    if (! out.openedOk())
        return tr ("can't write {0}", { dest.getFullPathName() });
    juce::HeapBlock<char> buffer (65536);
    std::int64_t got = 0;
    while (! web.isExhausted())
    {
        if (cancelled && cancelled())
        {
            out.flush();
            dest.deleteFile();
            return tr ("Cancelled");
        }
        const auto n = web.read (buffer, 65536);
        if (n < 0 || (n == 0 && web.isError()))
        {
            dest.deleteFile();
            return tr ("the connection was lost");
        }
        if (n == 0)
        {
            juce::Thread::sleep (10);
            continue;
        }
        if (! out.write (buffer, (std::size_t) n))
            return tr ("can't write {0}", { dest.getFullPathName() });
        got += n;
        if (got > maxBytes)
        {
            out.flush();
            dest.deleteFile();
            return trd ("The file is larger than expected.");
        }
        if (progress && total > 0)
            progress (juce::jlimit (0.0, 1.0, (double) got / (double) total));
    }
    out.flush();
    return out.getStatus().wasOk() ? juce::String() : tr ("can't write {0}", { dest.getFullPathName() });
   #endif
}

juce::String fetchText (const juce::String& url, std::int64_t maxBytes, juce::String& text, const std::function<bool()>& cancelled)
{
    const auto file = toolsFolder().getChildFile (".fetch-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()) + ".tmp");
    const auto error = httpGet (url, file, maxBytes, cancelled, {}, 0);
    if (error.isEmpty())
        text = file.loadFileAsString();
    file.deleteFile();
    return error;
}

std::string sha256Of (const juce::File& file)
{
    update::Sha256Stream hash;
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return {};
    juce::HeapBlock<char> buffer (1 << 16);
    for (int n; (n = in.read (buffer, 1 << 16)) > 0;)
        hash.add (buffer, (std::size_t) n);
    return hash.finish();
}

void logLine (const juce::String& line)
{
    const auto log = settingsPath ("downloader.log");
    if (log.getSize() > 256 * 1024)
        log.deleteFile();
    log.appendText (juce::Time::getCurrentTime().toISO8601 (true) + " " + line + "\n");
}

std::mutex& installLock()
{
    static std::mutex m;
    return m;
}

bool decodesM4a()
{
   #if JUCE_LINUX || JUCE_BSD
    return findFfmpeg().existsAsFile(); // (Linux: M4A / AAC through the user's ffmpeg, engine/SampleLibrary)
   #else
    return true; // (Windows: Media Foundation; macOS: Core Audio)
   #endif
}
} // namespace

juce::String trd (const char* englishUtf8) { return tr (englishUtf8); }
juce::String trd (const char* englishUtf8, std::initializer_list<juce::String> args) { return tr (englishUtf8, args); }

// --- where it is ------------------------------------------------------------------------------------------------------
juce::File toolsFolder()
{
    if (checkBase() != juce::File())
        return checkBase().getChildFile ("tools");
    if (platform::profileOverride() != juce::File())
        return platform::settingsFile ("tools"); // (a test profile keeps everything inside it)
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::windowsLocalAppData).getChildFile ("LYNX").getChildFile ("tools");
   #elif JUCE_MAC
    return platform::settingsFile ("tools"); // ~/Library/Application Support/LYNX/tools
   #else
    const auto xdg = juce::SystemStats::getEnvironmentVariable ("XDG_DATA_HOME", {});
    const auto data = xdg.startsWithChar ('/') ? juce::File (xdg) : juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".local/share");
    return data.getChildFile ("LYNX").getChildFile ("tools");
   #endif
}

juce::File ownProgram() { return toolsFolder().getChildFile (fromUtf8 (programFileName (osName()))); }

juce::File findInstalled()
{
    const auto name = fromUtf8 (programFileName (osName()));
    juce::StringArray path;
   #if JUCE_WINDOWS
    path.addTokens (env ("PATH"), ";", "\"");
   #else
    path.addTokens (env ("PATH"), ":", "");
   #endif
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
   #if JUCE_WINDOWS
    const auto local = juce::File::getSpecialLocation (juce::File::windowsLocalAppData);
    path.add (local.getChildFile ("Microsoft\\WinGet\\Links").getFullPathName());
    path.add (home.getChildFile ("scoop\\shims").getFullPathName());
    path.add ("C:\\ProgramData\\chocolatey\\bin");
   #elif JUCE_MAC
    for (const auto* p : { "/opt/homebrew/bin", "/usr/local/bin", "/opt/local/bin" })
        path.add (p);
    path.add (home.getChildFile (".local/bin").getFullPathName());
   #else
    for (const auto* p : { "/usr/bin", "/usr/local/bin", "/snap/bin" })
        path.add (p);
    path.add (home.getChildFile (".local/bin").getFullPathName());
    path.add (home.getChildFile ("bin").getFullPathName());
   #endif
    for (const auto& dir : path)
    {
        if (dir.trim().isEmpty() || ! juce::File::isAbsolutePath (dir.trim()))
            continue;
        const auto f = juce::File (dir.trim()).getChildFile (name);
        if (f.existsAsFile() && f != ownProgram())
            return f;
    }
    return {};
}

Settings loadSettings() { return parseSettings (safewrite::loadTextLatest (settingsPath ("downloader.txt")).toStdString()); }

void saveSettings (const Settings& s)
{
    const auto file = settingsPath ("downloader.txt");
    file.getParentDirectory().createDirectory();
    safewrite::saveWithoutSync (file, fromUtf8 (formatSettings (s)));
}

Tool currentTool()
{
    const auto s = loadSettings();
    if (! s.customPath.empty())
    {
        const juce::File custom (fromUtf8 (s.customPath));
        return { custom, custom.existsAsFile() ? Source::custom : Source::none };
    }
    if (ownProgram().existsAsFile())
        return { ownProgram(), Source::own };
    if (const auto found = findInstalled(); found.existsAsFile())
        return { found, Source::found };
    return {};
}

juce::String queryVersion (const juce::File& program)
{
    ToolProcess p;
    juce::StringArray args { program.getFullPathName() };
    for (const auto& a : versionArguments())
        args.add (fromUtf8 (a));
    if (! p.start (args))
        return {};
    std::string out;
    const auto started = juce::Time::getMillisecondCounter();
    while (p.running())
    {
        out += p.read();
        if (out.size() > 4096 || juce::Time::getMillisecondCounter() - started > 60000)
        {
            p.stop();
            return {};
        }
        juce::Thread::sleep (20);
    }
    out += p.read();
    return p.exitCode() == 0 ? fromUtf8 (versionFromOutput (out)) : juce::String();
}

// --- install / update -------------------------------------------------------------------------------------------------
juce::String installBlocking (const std::function<bool()>& cancelled, const std::function<void (double)>& progress, bool onlyIfNewer)
{
    const std::lock_guard<std::mutex> lock (installLock());
    if (offline::enabled())
        return tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded.");
    const auto asset = assetFor (osName(), cpuName());
    if (asset.empty())
        return trd ("The downloader has no release file for this computer.");
    toolsFolder().createDirectory();
    auto settings = loadSettings();
    settings.lastCheckMs = juce::Time::currentTimeMillis();
    saveSettings (settings); // (a failed check is not retried at every start: once a day)

    juce::String json;
    if (const auto error = fetchText (releaseUrl(), 4 << 20, json, cancelled); error.isNotEmpty())
        return error;
    std::string why;
    const auto releases = update::parseReleases (json.toStdString(), &why);
    if (releases.empty())
        return trd ("GitHub's answer about the downloader's release could not be read.");
    const auto& release = releases.front();
    if (onlyIfNewer && ownProgram().existsAsFile() && ! isNewer (release.tag, settings.installedTag))
    {
        logLine ("up to date: " + fromUtf8 (release.tag));
        return {};
    }
    const update::Asset *file = nullptr, *sums = nullptr;
    for (const auto& a : release.assets)
    {
        if (a.name == asset)
            file = &a;
        else if (a.name == checksumsAsset)
            sums = &a;
    }
    if (file == nullptr)
        return trd ("The downloader's release has no file for this computer ({0}).", { fromUtf8 (asset) });
    if (sums == nullptr)
        return trd ("The downloader's release has no checksums (SHA2-256SUMS), so nothing was installed.");
    juce::String sumsText;
    if (const auto error = fetchText (fromUtf8 (sums->url), 1 << 20, sumsText, cancelled); error.isNotEmpty())
        return error;
    const auto expected = update::checksumFor (sumsText.toStdString(), asset);
    if (expected.empty())
        return trd ("The downloader's checksums don't list {0}, so nothing was installed.", { fromUtf8 (asset) });
    const auto part = toolsFolder().getChildFile (ownProgram().getFileName() + ".part");
    if (const auto error = httpGet (fromUtf8 (file->url), part, 400LL << 20, cancelled, progress, file->size); error.isNotEmpty())
    {
        part.deleteFile();
        return error;
    }
    const auto actual = sha256Of (part);
    if (! update::checksumMatches (expected, actual))
    {
        part.deleteFile();
        logLine ("checksum mismatch for " + fromUtf8 (asset) + ": expected " + fromUtf8 (expected) + ", got " + fromUtf8 (actual));
        return trd ("The downloaded file does not match the release's SHA-256 checksum, so it was deleted and nothing was installed.");
    }
   #if ! JUCE_WINDOWS
    chmod (part.getFullPathName().toRawUTF8(), 0755);
   #endif
    const auto dest = ownProgram();
    if (dest.existsAsFile() && ! dest.deleteFile())
    {
        part.deleteFile();
        return tr ("can't write {0}", { dest.getFullPathName() });
    }
    if (! part.moveFileTo (dest))
    {
        part.deleteFile();
        return tr ("can't write {0}", { dest.getFullPathName() });
    }
    settings = loadSettings();
    settings.installedTag = release.tag;
    settings.lastCheckMs = juce::Time::currentTimeMillis();
    saveSettings (settings);
    logLine ("installed " + fromUtf8 (release.tag) + " " + fromUtf8 (asset) + " sha256 " + fromUtf8 (actual));
    return {};
}

bool removeOwnCopy()
{
    const std::lock_guard<std::mutex> lock (installLock());
    if (! ownProgram().existsAsFile())
        return false;
    if (! ownProgram().deleteFile())
        return false;
    auto s = loadSettings();
    s.installedTag.clear();
    saveSettings (s);
    logLine ("removed LYNX's copy");
    return true;
}

// --- the JavaScript runtime (round 190xc) --------------------------------------------------------------------------------
juce::File ownJsRuntime() { return toolsFolder().getChildFile (fromUtf8 (jsRuntimeFileName (osName()))); }

JsRuntime currentJsRuntime()
{
    if (ownJsRuntime().existsAsFile())
        return { ownJsRuntime(), Source::own };
    const auto name = fromUtf8 (jsRuntimeFileName (osName()));
    juce::StringArray path;
   #if JUCE_WINDOWS
    path.addTokens (env ("PATH"), ";", "\"");
   #else
    path.addTokens (env ("PATH"), ":", "");
   #endif
    path.add (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".deno").getChildFile ("bin").getFullPathName());
    for (const auto& dir : path)
        if (dir.trim().isNotEmpty() && juce::File::isAbsolutePath (dir.trim()))
            if (const auto f = juce::File (dir.trim()).getChildFile (name); f.existsAsFile() && f != ownJsRuntime())
                return { f, Source::found };
    return {};
}

juce::String queryJsRuntimeVersion (const juce::File& program)
{
    ToolProcess p;
    if (! p.start ({ program.getFullPathName(), "--version" }))
        return {};
    std::string out;
    const auto started = juce::Time::getMillisecondCounter();
    while (p.running())
    {
        out += p.read();
        if (out.size() > 4096 || juce::Time::getMillisecondCounter() - started > 60000)
        {
            p.stop();
            return {};
        }
        juce::Thread::sleep (20);
    }
    out += p.read();
    return p.exitCode() == 0 ? fromUtf8 (jsRuntimeVersionFromOutput (out)) : juce::String();
}

juce::String installJsRuntimeBlocking (const std::function<bool()>& cancelled, const std::function<void (double)>& progress, bool onlyIfNewer)
{
    const std::lock_guard<std::mutex> lock (installLock());
    if (offline::enabled())
        return tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded.");
    const auto asset = jsRuntimeAssetFor (osName(), cpuName());
    if (asset.empty())
        return trd ("The JavaScript runtime has no release file for this computer.");
    toolsFolder().createDirectory();
    auto settings = loadSettings();
    settings.jsLastCheckMs = juce::Time::currentTimeMillis();
    saveSettings (settings); // (a failed check is not retried at every start: once a day)

    juce::String json;
    if (const auto error = fetchText (jsReleaseUrl(), 4 << 20, json, cancelled); error.isNotEmpty())
        return error;
    const auto releases = update::parseReleases (json.toStdString());
    if (releases.empty())
        return trd ("GitHub's answer about the JavaScript runtime's release could not be read.");
    const auto& release = releases.front();
    if (onlyIfNewer && ownJsRuntime().existsAsFile() && ! isNewer (release.tag, settings.jsInstalledTag))
    {
        logLine ("JavaScript runtime up to date: " + fromUtf8 (release.tag));
        return {};
    }
    const update::Asset *file = nullptr, *sums = nullptr;
    for (const auto& a : release.assets)
    {
        if (a.name == asset)
            file = &a;
        else if (a.name == jsRuntimeSumsAsset (asset))
            sums = &a;
    }
    if (file == nullptr)
        return trd ("The JavaScript runtime's release has no file for this computer ({0}).", { fromUtf8 (asset) });
    // the checksum: the release's own file and GitHub's digest; both must agree when both are there, one is needed
    std::string fromSums;
    if (sums != nullptr)
    {
        juce::String sumsText;
        if (const auto error = fetchText (fromUtf8 (sums->url), 64 << 10, sumsText, cancelled); error.isNotEmpty())
            return error;
        fromSums = checksumInText (sumsText.toStdString());
    }
    const auto fromDigest = sha256FromDigest (file->digest);
    if (fromSums.empty() && fromDigest.empty())
        return trd ("The JavaScript runtime's release has no checksum for {0}, so nothing was installed.", { fromUtf8 (asset) });
    if (! fromSums.empty() && ! fromDigest.empty() && fromSums != fromDigest)
        return trd ("The JavaScript runtime's release lists two different checksums for {0}, so nothing was installed.", { fromUtf8 (asset) });
    const auto expected = fromSums.empty() ? fromDigest : fromSums;
    const auto zip = toolsFolder().getChildFile (fromUtf8 (asset) + ".part");
    if (const auto error = httpGet (fromUtf8 (file->url), zip, 300LL << 20, cancelled, progress, file->size); error.isNotEmpty())
    {
        zip.deleteFile();
        return error;
    }
    const auto actual = sha256Of (zip);
    if (! update::checksumMatches (expected, actual))
    {
        zip.deleteFile();
        logLine ("JavaScript runtime checksum mismatch for " + fromUtf8 (asset) + ": expected " + fromUtf8 (expected) + ", got " + fromUtf8 (actual));
        return trd ("The downloaded file does not match the release's SHA-256 checksum, so it was deleted and nothing was installed.");
    }
    // the one program out of the zip (by its name at the zip's top level; at most 600 MB unpacked)
    const auto dest = ownJsRuntime();
    const auto part = toolsFolder().getChildFile (dest.getFileName() + ".part");
    juce::String error;
    {
        juce::ZipFile archive (zip);
        const auto* entry = archive.getEntry (dest.getFileName());
        if (entry == nullptr || entry->isSymbolicLink)
            error = trd ("The JavaScript runtime's release file does not hold {0}.", { dest.getFileName() });
        else if (entry->uncompressedSize <= 0 || entry->uncompressedSize > (juce::int64) 600 << 20)
            error = trd ("The file is larger than expected.");
        else
        {
            std::unique_ptr<juce::InputStream> in (archive.createStreamForEntry (*entry));
            part.deleteFile();
            juce::FileOutputStream out (part);
            if (in == nullptr || ! out.openedOk())
                error = tr ("can't write {0}", { part.getFullPathName() });
            else
            {
                juce::HeapBlock<char> buffer (1 << 16);
                juce::int64 written = 0;
                for (int n; error.isEmpty() && (n = in->read (buffer, 1 << 16)) > 0;)
                {
                    written += n;
                    if (written > entry->uncompressedSize || ! out.write (buffer, (std::size_t) n))
                        error = trd ("The file is larger than expected.");
                    else if (cancelled && cancelled())
                        error = tr ("Cancelled");
                }
                out.flush();
                if (error.isEmpty() && (written != entry->uncompressedSize || ! out.getStatus().wasOk()))
                    error = tr ("can't write {0}", { part.getFullPathName() });
            }
        }
    }
    zip.deleteFile();
    if (error.isNotEmpty())
    {
        part.deleteFile();
        return error;
    }
   #if ! JUCE_WINDOWS
    chmod (part.getFullPathName().toRawUTF8(), 0755);
   #endif
    if ((dest.existsAsFile() && ! dest.deleteFile()) || ! part.moveFileTo (dest))
    {
        part.deleteFile();
        return tr ("can't write {0}", { dest.getFullPathName() });
    }
    settings = loadSettings();
    settings.jsInstalledTag = release.tag;
    settings.jsLastCheckMs = juce::Time::currentTimeMillis();
    saveSettings (settings);
    logLine ("installed JavaScript runtime " + fromUtf8 (release.tag) + " " + fromUtf8 (asset) + " sha256 " + fromUtf8 (actual));
    return {};
}

bool removeOwnJsRuntime()
{
    const std::lock_guard<std::mutex> lock (installLock());
    if (! ownJsRuntime().existsAsFile() || ! ownJsRuntime().deleteFile())
        return false;
    auto s = loadSettings();
    s.jsInstalledTag.clear();
    saveSettings (s);
    logLine ("removed LYNX's copy of the JavaScript runtime");
    return true;
}

namespace
{
// The install with a progress window (Cancel ends it at once; the thread winds down behind it)
class InstallJob final : private juce::Thread,
                         private juce::Timer
{
public:
    explicit InstallJob (std::function<void (bool)> d, bool javascript = false)
        : juce::Thread ("LYNX downloader install"), done (std::move (d)), js (javascript)
    {
        window = std::make_unique<juce::AlertWindow> (js ? trd ("Install the JavaScript runtime") : trd ("Install the downloader"),
                                                      js ? trd ("Getting the JavaScript runtime from its official GitHub release...")
                                                         : trd ("Getting the downloader from its official GitHub release..."),
                                                      juce::MessageBoxIconType::NoIcon);
        window->addProgressBarComponent (shown);
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<juce::AlertWindow> alive (window.get());
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this, alive] (int) {
                                     if (alive != nullptr)
                                         cancelled = true;
                                 }),
                                 false);
        startThread (juce::Thread::Priority::low);
        startTimer (100);
    }
    ~InstallJob() override
    {
        stopTimer();
        stopThread (20000);
    }

private:
    void run() override
    {
        const auto stop = [this] { return cancelled.load() || threadShouldExit(); };
        const auto shown = [this] (double p) { progress = p; };
        error = js ? installJsRuntimeBlocking (stop, shown) : installBlocking (stop, shown);
    }
    void timerCallback() override
    {
        shown = progress.load();
        if (isThreadRunning())
            return;
        stopTimer();
        window.reset();
        const auto ok = error.isEmpty() && ! cancelled.load();
        if (! ok && ! cancelled.load())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, js ? trd ("Install the JavaScript runtime") : trd ("Install the downloader"),
                                                    js ? trd ("The JavaScript runtime was not installed: {0}", { error })
                                                       : trd ("The downloader was not installed: {0}", { error }));
        auto d = std::move (done);
        juce::MessageManager::callAsync ([this] { delete this; });
        if (d)
            d (ok);
    }

    std::function<void (bool)> done;
    std::unique_ptr<juce::AlertWindow> window;
    double shown = 0.0;
    std::atomic<double> progress { -1.0 };
    std::atomic<bool> cancelled { false };
    juce::String error;
    bool js = false;
};

juce::String consentText (bool found, const juce::String& foundPath)
{
    auto text = found ? trd ("LYNX SHARE found the downloader on this computer: {0}", { foundPath })
                      : trd ("To get the audio of this link, LYNX SHARE needs the downloader.");
    text << "\n\n"
         << trd ("The downloader is yt-dlp: free, open-source software by a third party (license: Unlicense). It downloads from many sites. It is not part of LYNX SHARE.");
    if (! found)
        text << "\n\n"
             << trd ("Install gets it from its official GitHub release, checks it against the release's SHA-256 sums, keeps it in LYNX's tools folder and keeps it up to date.");
    text << "\n\n" << trd ("You are responsible for respecting each site's terms and the copyright of what you download.");
    return text;
}

std::unique_ptr<juce::AlertWindow> makeConsentWindow (bool found, const juce::String& foundPath)
{
    auto w = std::make_unique<juce::AlertWindow> (found ? trd ("Use the downloader?") : trd ("Install the downloader?"), consentText (found, foundPath),
                                                  juce::MessageBoxIconType::QuestionIcon);
    w->addButton (found ? trd ("Use it") : trd ("Install"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (trd ("Open official page"), 2);
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setComponentID ("downloader.consent");
    return w;
}

std::unique_ptr<juce::AlertWindow> makeJsConsentWindow()
{
    auto text = trd ("This site needs a JavaScript runtime for the downloader.");
    text << "\n\n"
         << trd ("The JavaScript runtime is Deno: free, open-source software by a third party (license: MIT). The downloader runs the site's scripts with it. It is not part of LYNX SHARE.")
         << "\n\n"
         << trd ("Install gets it from its official GitHub release, checks its SHA-256 checksum, keeps it in LYNX's tools folder and keeps it up to date.");
    auto w = std::make_unique<juce::AlertWindow> (trd ("Install a JavaScript runtime?"), text, juce::MessageBoxIconType::QuestionIcon);
    w->addButton (trd ("Install"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (trd ("Open official page"), 2);
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setComponentID ("downloader.jsConsent");
    return w;
}
} // namespace

void installJsRuntimeWithProgress (std::function<void (bool ok)> done)
{
    if (offline::enabled())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, trd ("Install the JavaScript runtime"),
                                                tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded."));
        if (done)
            done (false);
        return;
    }
    new InstallJob (std::move (done), true); // (deletes itself)
}

void offerJsRuntime (std::function<void (bool installed)> then)
{
    auto answered = [then] (int choice) {
        if (choice == 2)
        {
            lynx::openLinkWithSystem (jsRuntimePage);
            then (false);
            return;
        }
        if (choice != 1)
        {
            then (false);
            return;
        }
        installJsRuntimeWithProgress ([then] (bool ok) { then (ok && ownJsRuntime().existsAsFile()); });
    };
    if (const auto preset = jsConsentAnswer().exchange (-1); preset >= 0)
    {
        answered (preset);
        return;
    }
    auto* w = makeJsConsentWindow().release();
    w->enterModalState (true, juce::ModalCallbackFunction::create (answered), true);
    keepAboveMainWindow (*w);
}

void installWithProgress (std::function<void (bool ok)> done)
{
    if (offline::enabled())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, trd ("Install the downloader"),
                                                tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded."));
        if (done)
            done (false);
        return;
    }
    new InstallJob (std::move (done)); // (deletes itself)
}

void ensureReady (std::function<void (bool ready)> then)
{
    auto settings = loadSettings();
    const auto tool = currentTool();
    if (settings.consent && tool.ready())
    {
        then (true);
        return;
    }
    const auto found = tool.ready(); // (custom or found: only the consent is missing)
    auto answered = [then, found] (int choice) {
        if (choice == 2)
        {
            lynx::openLinkWithSystem (officialPage);
            then (false);
            return;
        }
        if (choice != 1)
        {
            then (false);
            return;
        }
        auto s = loadSettings();
        s.consent = true;
        saveSettings (s);
        if (found)
            then (true);
        else
            installWithProgress ([then] (bool ok) { then (ok && currentTool().ready()); });
    };
    if (const auto preset = consentAnswer().exchange (-1); preset >= 0)
    {
        answered (preset);
        return;
    }
    auto window = makeConsentWindow (found, tool.program.getFullPathName());
    auto* w = window.release();
    w->enterModalState (true, juce::ModalCallbackFunction::create (answered), true);
    keepAboveMainWindow (*w);
}

// --- the automatic update -----------------------------------------------------------------------------------------------
namespace
{
class AutoUpdater final : private juce::Thread,
                          private juce::Timer
{
public:
    explicit AutoUpdater (std::function<bool()> b) : juce::Thread ("LYNX downloader update"), busy (std::move (b)) { startTimer (20000); }
    ~AutoUpdater() override
    {
        stopTimer();
        stopThread (20000);
    }

private:
    void timerCallback() override
    {
        // (never while playing or recording: it waits a minute and asks again)
        if (busy && busy())
        {
            startTimer (60000);
            return;
        }
        stopTimer();
        const auto s = loadSettings();
        const auto now = juce::Time::currentTimeMillis();
        if (! updateDue (s, ownProgram().existsAsFile(), now) && ! jsRuntimeUpdateDue (s, ownJsRuntime().existsAsFile(), now))
            return;
        startThread (juce::Thread::Priority::background);
    }
    void run() override
    {
        // the song started meanwhile: the download stops and the next start tries again
        const auto stop = [this] { return threadShouldExit() || (busy && busy()); };
        const auto s = loadSettings();
        const auto now = juce::Time::currentTimeMillis();
        if (updateDue (s, ownProgram().existsAsFile(), now))
            if (const auto error = installBlocking (stop, {}, true); error.isNotEmpty())
                logLine ("automatic update: " + error);
        // (round 190xc: LYNX's copy of the JavaScript runtime, the same rule)
        if (! stop() && jsRuntimeUpdateDue (loadSettings(), ownJsRuntime().existsAsFile(), now))
            if (const auto error = installJsRuntimeBlocking (stop, {}, true); error.isNotEmpty())
                logLine ("automatic update of the JavaScript runtime: " + error);
    }

    std::function<bool()> busy; // (atomic reads of the transport: any thread)
};

std::unique_ptr<AutoUpdater>& autoUpdater()
{
    static std::unique_ptr<AutoUpdater> u;
    return u;
}
} // namespace

void startAutomaticUpdate (std::function<bool()> busy)
{
    if (offline::enabled() || (platform::testMode() && env ("LYNX_DOWNLOADER_RELEASE_URL").isEmpty()))
        return;
    autoUpdater() = std::make_unique<AutoUpdater> (std::move (busy));
}

void stopAutomaticUpdate() { autoUpdater().reset(); }

// --- a download ----------------------------------------------------------------------------------------------------------
juce::String messageFor (ErrorKind kind, const juce::String& line)
{
    switch (kind)
    {
        case ErrorKind::none: return {};
        case ErrorKind::unsupported: return trd ("The downloader doesn't know this site. Download the file with your browser instead: LYNX lists it under Recent downloads.");
        case ErrorKind::extractor: return trd ("The downloader could not read this page. Sites change often: an update of the downloader usually fixes it.");
        case ErrorKind::needsLogin: return trd ("This page needs a sign-in or is private. LYNX never signs in to sites.");
        case ErrorKind::unavailable: return trd ("This page's audio is not available (removed, private or blocked here).");
        case ErrorKind::tooLarge: return tr ("The file is larger than 1 GB.");
        case ErrorKind::noFormat: return trd ("This page offers no audio LYNX can open.");
        case ErrorKind::network: return tr ("no connection");
        case ErrorKind::jsRuntime: return trd ("This site needs a JavaScript runtime for the downloader.");
        case ErrorKind::other: break;
    }
    return line.isNotEmpty() ? trd ("The downloader stopped: {0}", { line.substring (0, 300) }) : trd ("The downloader stopped without saving a file.");
}

Result download (const Tool& tool, const juce::String& url, const juce::File& folder, const std::function<bool()>& cancelled,
                 const std::function<void (double, double)>& progress)
{
    Result r;
    const auto fail = [&r] (ErrorKind k, const juce::String& text) {
        r.kind = k;
        r.error = text;
        return r;
    };
    std::string why;
    if (! validLink (url.toStdString(), &why))
        return fail (ErrorKind::other, tr ("That is not a web link (it should start with https://)."));
    if (offline::enabled())
        return fail (ErrorKind::network, tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded."));
    if (! tool.ready())
        return fail (ErrorKind::other, trd ("The downloader is not installed."));
    if (! folder.createDirectory())
        return fail (ErrorKind::other, tr ("can't write {0}", { folder.getFullPathName() }));
    // a private folder while it runs (partial files never show in Recent downloads), removed afterwards
    const auto work = folder.getChildFile (".lynx-downloading-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    work.createDirectory();
    struct Clean
    {
        juce::File f;
        ~Clean() { f.deleteRecursively(); }
    } clean { work };

    // (round 190xc: LYNX's copy of the JavaScript runtime goes to the downloader by path; an old downloader that doesn't
    // know the option runs again without it)
    auto jsRuntime = ownJsRuntime().existsAsFile() ? ownJsRuntime().getFullPathName().toStdString() : std::string();
    const auto started = juce::Time::currentTimeMillis();
    std::string output, pending, savedPath;
    int exitCode = -1;
    const auto consume = [&] (const std::string& chunk) {
        pending += chunk;
        for (auto nl = pending.find_first_of ("\r\n"); nl != std::string::npos; nl = pending.find_first_of ("\r\n"))
        {
            const auto line = pending.substr (0, nl);
            pending.erase (0, nl + 1);
            if (const auto pr = parseProgress (line); pr.valid)
            {
                if (progress)
                    progress (pr.fraction(), (double) pr.done);
                continue; // (progress lines are not kept)
            }
            if (const auto f = parseFileLine (line); ! f.empty())
                savedPath = f;
            output += line + "\n";
            if (output.size() > maxOutputChars)
                output.erase (0, output.size() - maxOutputChars);
        }
        if (pending.size() > maxOutputChars) // (a line without an end)
            pending.erase (0, pending.size() - maxOutputChars);
    };
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        output.clear();
        pending.clear();
        savedPath.clear();
        juce::StringArray args { tool.program.getFullPathName() };
        for (const auto& a : downloadArguments (url.toStdString(), work.getFullPathName().toStdString(), decodesM4a(), maxFileBytes, jsRuntime))
            args.add (fromUtf8 (a));
        ToolProcess p;
        if (! p.start (args))
            return fail (ErrorKind::other, trd ("The downloader could not be started: {0}", { tool.program.getFullPathName() }));
        while (p.running())
        {
            consume (p.read());
            if (cancelled && cancelled())
            {
                p.stop();
                return fail (ErrorKind::none, tr ("Cancelled"));
            }
            if (juce::Time::currentTimeMillis() - started > maxRunMs)
            {
                p.stop();
                return fail (ErrorKind::other, trd ("The downloader took more than 30 minutes, so it was stopped."));
            }
            juce::Thread::sleep (50);
        }
        consume (p.read() + "\n");
        exitCode = p.exitCode();
        if (exitCode == 0 || jsRuntime.empty() || ! refusedJsRuntimeOption (output))
            break;
        logLine ("the downloader does not know --js-runtimes: running it again without");
        jsRuntime.clear();
    }
    std::string errorLine;
    auto kind = classifyError (output, &errorLine);
    if (exitCode != 0 || savedPath.empty())
    {
        logLine ("download failed (exit " + juce::String (exitCode) + "): " + fromUtf8 (errorLine));
        // (round 190xc: the site needs a JavaScript runtime and LYNX has none to give: the panel offers one)
        if (needsJsRuntime (output) && ! ownJsRuntime().existsAsFile())
            kind = ErrorKind::jsRuntime;
        return fail (kind == ErrorKind::none ? ErrorKind::other : kind, messageFor (kind == ErrorKind::none ? ErrorKind::other : kind, fromUtf8 (errorLine)));
    }
    if (needsJsRuntime (output))
        logLine ("the downloader asked for a JavaScript runtime (the file was saved anyway)");
    const juce::File got (fromUtf8 (savedPath));
    if (! got.existsAsFile() || ! got.isAChildOf (work))
        return fail (ErrorKind::other, trd ("The downloader stopped without saving a file."));

    // what came: a format LYNX opens as it is, else converted with the user's ffmpeg
    auto ext = got.getFileExtension().trimCharactersAtStart (".").toLowerCase();
    auto audio = got;
    const auto opensAsIs = (isSampleExtension (ext.toStdString()) && ext != "speech" && ext != "ncw" && ((ext != "m4a" && ext != "aac") || decodesM4a()))
                           || ((ext == "webm" || ext == "mkv") && isAudioOnlyMatroska (got)); // (round 190xc: Opus / Vorbis in WebM)
    if (! opensAsIs)
    {
        const auto ffmpeg = findFfmpeg();
        if (! ffmpeg.existsAsFile())
            return fail (ErrorKind::noFormat, trd ("This page only offers audio as {0}, which LYNX opens with ffmpeg. Install ffmpeg (free), then get the link again.", { ext.toUpperCase() }));
        const auto wav = got.withFileExtension ("wav");
        ToolProcess convert;
        if (! convert.start ({ ffmpeg.getFullPathName(), "-nostdin", "-v", "error", "-y", "-i", got.getFullPathName(), "-vn", "-sn", "-c:a", "pcm_s24le", wav.getFullPathName() }))
            return fail (ErrorKind::other, trd ("ffmpeg could not be started."));
        while (convert.running())
        {
            convert.read();
            if (cancelled && cancelled())
            {
                convert.stop();
                return fail (ErrorKind::none, tr ("Cancelled"));
            }
            juce::Thread::sleep (50);
        }
        if (convert.exitCode() != 0 || ! wav.existsAsFile())
            return fail (ErrorKind::noFormat, trd ("ffmpeg could not convert the downloaded audio."));
        audio = wav;
        ext = "wav";
    }
    // the bytes must be audio, and the name's extension what they are
    unsigned char head[64] = {};
    std::size_t n = 0;
    {
        juce::FileInputStream in (audio);
        if (in.openedOk())
            n = (std::size_t) juce::jmax (0, in.read (head, (int) sizeof (head)));
    }
    const auto signature = juce::String (sampleanalysis::audioSignature (head, n));
    if (signature.isEmpty())
        return fail (ErrorKind::noFormat, tr ("The link did not bring an audio file, so nothing was kept."));
    auto name = juce::File::createLegalFileName (audio.getFileNameWithoutExtension());
    if (name.isEmpty())
        name = "download";
    const auto agrees = ext == signature || (signature == "aiff" && ext == "aif") || (signature == "m4a" && ext == "aac") || (signature == "aac" && ext == "m4a")
                        || (signature == "ogg" && (ext == "opus" || ext == "oga")) || (signature == "webm" && (ext == "weba" || ext == "mka" || ext == "mkv"));
    const auto finalExt = "." + (agrees ? ext : signature);
    const auto dest = folder.getNonexistentChildFile (name, finalExt, false);
    if (! audio.moveFileTo (dest))
        return fail (ErrorKind::other, tr ("can't write {0}", { dest.getFullPathName() }));
    r.saved = dest;
    logLine ("saved " + dest.getFullPathName());
    return r;
}

// --- Settings › Downloader ----------------------------------------------------------------------------------------------
namespace
{
class DownloaderPage final : public settingsui::ScrollingPage,
                             private juce::Timer
{
public:
    DownloaderPage()
    {
        setComponentID ("settings.downloader");
        add (title);
        settingsui::styleNote (intro, trd ("The downloader gets the audio of a page link for Get from a link (Tools › Analyze sample). It is yt-dlp: free, open-source software by a third party (license: Unlicense), not part of LYNX SHARE.")
                                          + " " + trd ("You are responsible for respecting each site's terms and the copyright of what you download."));
        add (intro);
        for (auto* l : { &statusCaption, &pathCaption, &updatesCaption })
            add (settingsui::styleLabel (*l, {}, false));
        statusCaption.setText (trd ("Status"), juce::dontSendNotification);
        pathCaption.setText (trd ("Program"), juce::dontSendNotification);
        updatesCaption.setText (trd ("Updates"), juce::dontSendNotification);
        for (auto* l : { &statusValue, &pathValue })
        {
            settingsui::styleLabel (*l, {}, true);
            l->setMinimumHorizontalScale (1.0f);
            add (*l);
        }
        auto button = [this] (juce::TextButton& b, const juce::String& id, std::function<void()> click) {
            b.setComponentID ("downloader." + id);
            b.onClick = std::move (click);
            add (b);
        };
        button (installButton, "install", [this] {
            auto st = loadSettings();
            st.consent = true; // (the page says what the consent says)
            saveSettings (st);
            installWithProgress ([safe = juce::Component::SafePointer<DownloaderPage> (this)] (bool) {
                if (safe != nullptr)
                    safe->refresh (true);
            });
        });
        button (customButton, "custom", [this] { chooseCustom(); });
        button (clearButton, "clearCustom", [this] {
            auto st = loadSettings();
            st.customPath.clear();
            saveSettings (st);
            refresh (true);
        });
        button (removeButton, "remove", [this] {
            removeOwnCopy();
            refresh (true);
        });
        button (pageButton, "official", [] { lynx::openLinkWithSystem (officialPage); });
        customButton.setButtonText (trd ("Use a custom path..."));
        clearButton.setButtonText (trd ("Stop using the custom path"));
        removeButton.setButtonText (trd ("Remove"));
        pageButton.setButtonText (trd ("Open official page"));
        installButton.setTooltip (trd ("Gets the newest release from the official GitHub release, checked against its SHA-256 sums"));
        removeButton.setTooltip (trd ("Deletes LYNX's copy of the downloader from the tools folder"));
        autoUpdate.setButtonText (trd ("Keep LYNX's copy up to date (checked at start, at most once a day, never while playing)"));
        autoUpdate.setComponentID ("downloader.autoUpdate");
        autoUpdate.onClick = [this] {
            auto st = loadSettings();
            st.autoUpdate = autoUpdate.getToggleState();
            saveSettings (st);
        };
        add (autoUpdate);
        // round 190xc: the JavaScript runtime the downloader needs for some sites (Deno)
        add (jsTitle);
        jsTitle.setComponentID ("downloader.jsTitle");
        settingsui::styleNote (jsIntro, trd ("Some sites need a JavaScript runtime for the downloader. It is Deno: free, open-source software by a third party (license: MIT), not part of LYNX SHARE. LYNX offers it when a site needs it."));
        add (jsIntro);
        for (auto* l : { &jsStatusCaption, &jsPathCaption })
            add (settingsui::styleLabel (*l, {}, false));
        jsStatusCaption.setText (trd ("Status"), juce::dontSendNotification);
        jsPathCaption.setText (trd ("Program"), juce::dontSendNotification);
        for (auto* l : { &jsStatusValue, &jsPathValue })
        {
            settingsui::styleLabel (*l, {}, true);
            l->setMinimumHorizontalScale (1.0f);
            add (*l);
        }
        button (jsInstallButton, "jsInstall", [this] {
            installJsRuntimeWithProgress ([safe = juce::Component::SafePointer<DownloaderPage> (this)] (bool) {
                if (safe != nullptr)
                    safe->refresh (true);
            });
        });
        button (jsRemoveButton, "jsRemove", [this] {
            removeOwnJsRuntime();
            refresh (true);
        });
        button (jsPageButton, "jsOfficial", [] { lynx::openLinkWithSystem (jsRuntimePage); });
        jsRemoveButton.setButtonText (trd ("Remove"));
        jsPageButton.setButtonText (trd ("Open official page"));
        jsInstallButton.setTooltip (trd ("Gets the newest release of Deno from its official GitHub release, checked against its SHA-256 checksum"));
        jsRemoveButton.setTooltip (trd ("Deletes LYNX's copy of the JavaScript runtime from the tools folder"));
        settingsui::styleNote (privacy, trd ("LYNX only contacts github.com for the downloader once you installed it, or when you choose Install or Update now. Offline mode stops it."));
        add (privacy);
        refresh (true);
        startTimer (1000);
    }
    ~DownloaderPage() override
    {
        stopTimer();
        if (versionThread != nullptr)
            versionThread->waitForThreadToExit (65000);
        if (jsVersionThread != nullptr)
            jsVersionThread->waitForThreadToExit (65000);
    }

    int layout (int width) override
    {
        const int x = 20, w = width - 40, labelW = 150;
        int y = 14;
        title.setBounds (x, y, w, 30);
        y += 34;
        const auto noteHeight = [w] (juce::Label& l) {
            juce::GlyphArrangement g;
            g.addJustifiedText (l.getFont(), l.getText(), 0.0f, 0.0f, (float) (w - 10), juce::Justification::topLeft);
            return (int) std::ceil (g.getBoundingBox (0, -1, true).getHeight()) + 8;
        };
        intro.setBounds (x, y, w, noteHeight (intro));
        y = intro.getBottom() + 8;
        const auto row = [&] (juce::Label& caption, int h = 26) {
            caption.setBounds (x, y, labelW, h);
            auto r = juce::Rectangle<int> (x + labelW, y, w - labelW, h);
            y += h + 6;
            return r;
        };
        statusValue.setBounds (row (statusCaption));
        pathValue.setBounds (row (pathCaption));
        {
            auto r = juce::Rectangle<int> (x + labelW, y, w - labelW, 28);
            y += 34;
            const auto place = [&r] (juce::TextButton& b) {
                if (! b.isVisible())
                    return;
                const auto bw = theme::font (theme::type::body).getStringWidth (b.getButtonText()) + 28;
                b.setBounds (r.removeFromLeft (bw));
                r.removeFromLeft (8);
            };
            place (installButton);
            place (removeButton);
            place (pageButton);
        }
        {
            auto r = juce::Rectangle<int> (x + labelW, y, w - labelW, 28);
            y += 34;
            const auto bw = theme::font (theme::type::body).getStringWidth (customButton.getButtonText()) + 28;
            customButton.setBounds (r.removeFromLeft (bw));
            r.removeFromLeft (8);
            if (clearButton.isVisible())
                clearButton.setBounds (r.removeFromLeft (theme::font (theme::type::body).getStringWidth (clearButton.getButtonText()) + 28));
        }
        autoUpdate.setBounds (row (updatesCaption, 26));
        // the JavaScript runtime (round 190xc)
        y += 10;
        jsTitle.setBounds (x, y, w, 30);
        y += 34;
        jsIntro.setBounds (x, y, w, noteHeight (jsIntro));
        y = jsIntro.getBottom() + 6;
        jsStatusValue.setBounds (row (jsStatusCaption));
        jsPathValue.setBounds (row (jsPathCaption));
        {
            auto r = juce::Rectangle<int> (x + labelW, y, w - labelW, 28);
            y += 34;
            for (auto* b : { &jsInstallButton, &jsRemoveButton, &jsPageButton })
                if (b->isVisible())
                {
                    b->setBounds (r.removeFromLeft (theme::font (theme::type::body).getStringWidth (b->getButtonText()) + 28));
                    r.removeFromLeft (8);
                }
        }
        y += 4;
        privacy.setBounds (x, y, w, noteHeight (privacy));
        return privacy.getBottom() + 14;
    }

private:
    void timerCallback() override { refresh (false); }

    void refresh (bool queryAgain)
    {
        const auto st = loadSettings();
        const auto tool = currentTool();
        const auto own = ownProgram().existsAsFile();
        juce::String status;
        if (! st.customPath.empty() && ! tool.ready())
            status = trd ("The custom path does not exist.");
        else if (tool.source == Source::none)
            status = trd ("Not installed. Install gets it from its official GitHub release.");
        else
        {
            const auto v = version.isNotEmpty() ? version : (tool.source == Source::own && ! st.installedTag.empty() ? fromUtf8 (st.installedTag) : juce::String ("..."));
            status = tool.source == Source::own ? trd ("LYNX's copy, version {0}", { v })
                   : tool.source == Source::custom ? trd ("Your own copy (custom path), version {0}", { v })
                                                   : trd ("Found on this computer, version {0}", { v });
        }
        statusValue.setText (status, juce::dontSendNotification);
        pathValue.setText (tool.program != juce::File() ? tool.program.getFullPathName() : fromUtf8 (st.customPath), juce::dontSendNotification);
        installButton.setButtonText (own ? trd ("Update now") : trd ("Install"));
        removeButton.setVisible (own);
        clearButton.setVisible (! st.customPath.empty());
        autoUpdate.setToggleState (st.autoUpdate, juce::dontSendNotification);
        autoUpdate.setEnabled (own);
        const auto offline = offline::enabled();
        installButton.setEnabled (! offline);
        if (queryAgain || tool.program != versionOf)
            startVersionQuery (tool.program);
        // the JavaScript runtime
        const auto js = currentJsRuntime();
        const auto jsOwn = js.source == Source::own;
        if (! js.ready())
            jsStatusValue.setText (trd ("Not installed. LYNX offers it when a site needs it."), juce::dontSendNotification);
        else
        {
            const auto v = jsVersion.isNotEmpty() ? jsVersion : (jsOwn && ! st.jsInstalledTag.empty() ? fromUtf8 (st.jsInstalledTag).trimCharactersAtStart ("v") : juce::String ("..."));
            jsStatusValue.setText (jsOwn ? trd ("LYNX's copy, version {0}", { v }) : trd ("Found on this computer, version {0}", { v }), juce::dontSendNotification);
        }
        jsPathValue.setText (js.program.getFullPathName(), juce::dontSendNotification);
        jsInstallButton.setButtonText (jsOwn ? trd ("Update now") : trd ("Install"));
        jsInstallButton.setEnabled (! offline);
        jsRemoveButton.setVisible (jsOwn);
        if (queryAgain || js.program != jsVersionOf)
            startJsVersionQuery (js.program);
        resized();
    }

    void startJsVersionQuery (const juce::File& program)
    {
        // round 190zp (monkey gate stall): not while the page is not on screen. The palette's Settings index builds an
        // off-screen panel and destroys it at once, and the destructor waited ~2 s for the program's version query
        // (a 2 s UI stall on the palette's first open); the 1 s timer asks again once the page shows.
        if (! isShowing())
            return;
        jsVersionOf = program;
        jsVersion.clear();
        if (! program.existsAsFile() || (jsVersionThread != nullptr && jsVersionThread->isThreadRunning()))
            return;
        struct Query final : public juce::Thread
        {
            juce::Component::SafePointer<DownloaderPage> page;
            juce::File program;
            Query (DownloaderPage& p, juce::File f) : juce::Thread ("LYNX JavaScript runtime version"), page (&p), program (std::move (f)) {}
            void run() override
            {
                const auto v = queryJsRuntimeVersion (program);
                juce::MessageManager::callAsync ([safe = page, v, f = program] {
                    if (safe != nullptr && safe->jsVersionOf == f)
                    {
                        safe->jsVersion = v.isNotEmpty() ? v : trd ("unknown (it did not start)");
                        safe->refresh (false);
                    }
                });
            }
        };
        jsVersionThread = std::make_unique<Query> (*this, program);
        jsVersionThread->startThread (juce::Thread::Priority::low);
    }

    void startVersionQuery (const juce::File& program)
    {
        // round 190zp (monkey gate stall): not while the page is not on screen. The palette's Settings index builds an
        // off-screen panel and destroys it at once, and the destructor waited ~2 s for the program's version query
        // (a 2 s UI stall on the palette's first open); the 1 s timer asks again once the page shows.
        if (! isShowing())
            return;
        versionOf = program;
        version.clear();
        if (! program.existsAsFile() || (versionThread != nullptr && versionThread->isThreadRunning()))
            return;
        struct Query final : public juce::Thread
        {
            juce::Component::SafePointer<DownloaderPage> page;
            juce::File program;
            Query (DownloaderPage& p, juce::File f) : juce::Thread ("LYNX downloader version"), page (&p), program (std::move (f)) {}
            void run() override
            {
                const auto v = queryVersion (program);
                juce::MessageManager::callAsync ([safe = page, v, f = program] {
                    if (safe != nullptr && safe->versionOf == f)
                    {
                        safe->version = v.isNotEmpty() ? v : trd ("unknown (it did not start)");
                        safe->refresh (false);
                    }
                });
            }
        };
        versionThread = std::make_unique<Query> (*this, program);
        versionThread->startThread (juce::Thread::Priority::low);
    }

    void chooseCustom()
    {
        chooser = ui::makeFileChooser (trd ("Use a custom path..."), juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*");
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [safe = juce::Component::SafePointer<DownloaderPage> (this)] (const juce::FileChooser& c) {
                               if (safe == nullptr || ! c.getResult().existsAsFile())
                                   return;
                               auto st = loadSettings();
                               st.customPath = c.getResult().getFullPathName().toStdString();
                               st.consent = true;
                               saveSettings (st);
                               safe->refresh (true);
                           });
    }

    settingsui::SectionTitle title { trd ("Downloader") };
    juce::Label intro, statusCaption, statusValue, pathCaption, pathValue, updatesCaption, privacy;
    juce::TextButton installButton, customButton, clearButton, removeButton, pageButton;
    juce::ToggleButton autoUpdate;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File versionOf;
    juce::String version;
    std::unique_ptr<juce::Thread> versionThread;
    // round 190xc: the JavaScript runtime
    settingsui::SectionTitle jsTitle { trd ("Helper: JavaScript runtime") };
    juce::Label jsIntro, jsStatusCaption, jsStatusValue, jsPathCaption, jsPathValue;
    juce::TextButton jsInstallButton, jsRemoveButton, jsPageButton;
    juce::File jsVersionOf;
    juce::String jsVersion;
    std::unique_ptr<juce::Thread> jsVersionThread;
};
} // namespace

std::unique_ptr<juce::Component> makeSettingsPage() { return std::make_unique<DownloaderPage>(); }

// --- tests ---------------------------------------------------------------------------------------------------------------
void setReleaseUrlForCheck (const juce::String& url) { releaseUrlOverride() = url; }
void setFoldersForCheck (const juce::File& base) { checkBase() = base; }

void setEnvForCheck (const char* name, const juce::String& value)
{
   #if JUCE_WINDOWS
    SetEnvironmentVariableW (juce::String (name).toWideCharPointer(), value.isEmpty() ? nullptr : value.toWideCharPointer());
   #else
    if (value.isEmpty())
        unsetenv (name);
    else
        setenv (name, value.toRawUTF8(), 1);
   #endif
}
void answerConsentForCheck (int answer) { consentAnswer() = answer; }
void answerJsConsentForCheck (int answer) { jsConsentAnswer() = answer; }
void setJsReleaseUrlForCheck (const juce::String& url) { jsReleaseUrlOverride() = url; }
std::unique_ptr<juce::Component> makeJsConsentForShot() { return makeJsConsentWindow(); }
int runningProcessesForCheck() { return runningCount().load(); }

std::unique_ptr<juce::Component> makeConsentForShot (bool found, const juce::String& foundPath) { return makeConsentWindow (found, foundPath); }

std::unique_ptr<juce::Component> makeProgressForShot (double fraction)
{
    struct Holder final : public juce::AlertWindow
    {
        double value;
        explicit Holder (double v) : juce::AlertWindow (trd ("Install the downloader"), trd ("Getting the downloader from its official GitHub release..."), juce::MessageBoxIconType::NoIcon), value (v)
        {
            addProgressBarComponent (value);
            addButton (tr ("Cancel"), 0);
        }
    };
    return std::make_unique<Holder> (fraction);
}

bool runFakeIfAsked (const juce::String& commandLine, int& exitCode)
{
    const auto mode = env ("LYNX_FAKE_DOWNLOADER");
    if (mode.isEmpty())
        return false;
    const auto args = juce::StringArray::fromTokens (commandLine, true);
    const auto say = [] (const juce::String& line) {
        const auto text = line + "\n";
       #if JUCE_WINDOWS
        DWORD written = 0;
        WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), text.toRawUTF8(), (DWORD) text.getNumBytesAsUTF8(), &written, nullptr);
       #else
        [[maybe_unused]] const auto w = ::write (1, text.toRawUTF8(), text.getNumBytesAsUTF8());
       #endif
    };
    // the record of what it was given (the check compares the link: one argument, as pasted)
    if (const auto record = env ("LYNX_FAKE_DOWNLOADER_ARGS"); record.isNotEmpty())
        juce::File (record).replaceWithText (args.joinIntoString ("\n"));
    if (args.size() == 1 && args[0] == "--version") // (round 190xc: asked as the JavaScript runtime)
    {
        say ("deno 2.9.8 (stable, release, x86_64-unknown-linux-gnu)");
        say ("v8 14.0.0");
        exitCode = 0;
        return true;
    }
    if (args.contains ("--version"))
    {
        say ("2026.12.06");
        exitCode = 0;
        return true;
    }
    // round 190xc: the JavaScript runtime. "jsruntime": a site that needs one (it works once LYNX hands over a runtime that
    // exists); "oldjs": a downloader from before --js-runtimes
    const auto jsAt = args.indexOf ("--js-runtimes");
    if (mode == "oldjs" && jsAt >= 0)
    {
        say ("Usage: yt-dlp [OPTIONS] URL [URL...]");
        say ("");
        say ("yt-dlp: error: no such option: --js-runtimes");
        exitCode = 2;
        return true;
    }
    if (mode == "jsruntime" && ! (jsAt >= 0 && args[jsAt + 1].unquoted().startsWith ("deno:")
                                  && juce::File (args[jsAt + 1].unquoted().fromFirstOccurrenceOf ("deno:", false, false)).existsAsFile()))
    {
        say ("[generic] Extracting URL: " + args[args.size() - 1].unquoted());
        say ("WARNING: [generic] No supported JavaScript runtime could be found. Only deno is enabled by default; to use another runtime add  --js-runtimes RUNTIME[:PATH]  to your command/config.");
        say ("ERROR: [generic] Requested format is not available. Use --list-formats for a list of available formats");
        exitCode = 1;
        return true;
    }
    if (mode == "extractor")
    {
        say ("[generic] Extracting URL: " + args[args.size() - 1].unquoted());
        say ("ERROR: [generic] Unable to extract title; please report this issue on https://github.com/yt-dlp/yt-dlp/issues");
        exitCode = 1;
        return true;
    }
    if (mode == "hang")
    {
        for (int i = 0; i < 600; ++i)
            juce::Thread::sleep (100); // (the check cancels it long before)
        exitCode = 0;
        return true;
    }
    if (mode == "flood")
    {
        const juce::String line (juce::String::repeatedString ("x", 1000));
        for (int i = 0; i < 2000; ++i)
            say (line);
        say ("ERROR: flood done");
        exitCode = 1;
        return true;
    }
    const auto folder = juce::File (args[args.indexOf ("-P") + 1].unquoted());
    const auto source = juce::File (env ("LYNX_FAKE_DOWNLOADER_SOURCE"));
    const auto out = folder.getChildFile (mode == "webm" ? "Fake title.webm" : "Fake title" + source.getFileExtension());
    for (int i = 1; i <= 4; ++i)
    {
        say (juce::String (progressMarker) + juce::String (i * 250000) + " 1000000 NA");
        juce::Thread::sleep (30);
    }
    if (! source.copyFileTo (out))
    {
        say ("ERROR: fake: cannot write " + out.getFullPathName());
        exitCode = 1;
        return true;
    }
    say (juce::String (fileMarker) + out.getFullPathName());
    exitCode = 0;
    return true;
}
} // namespace lynx::downloader
