#pragma once

// Crash / freeze reports (round 159). After LYNX closed unexpectedly (a crash, a freeze the user ended, a fail-fast),
// the next start can send one report to lynx-share.com — only with the user's consent (Settings › General: Ask /
// Always send / Never) — or open GitHub's bug form prefilled. This part is the platform-independent logic: consent,
// anonymising, the report JSON (schema 1, website/api/crash.php checks it) and the GitHub URL. Collecting the system
// facts, the dialog and the upload are in ui/CrashReporter.cpp.
//
// What leaves the computer is exactly buildJson()'s text (the dialog's "Show what will be sent" shows it): no audio,
// no projects, no machine name, no address; user names in paths become <user>, file names of projects / audio become
// <file>.<extension> unless the user ticks "include file names".

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lynx::crashreport
{
// ---- consent -----------------------------------------------------------------------------------------------------
enum class Consent
{
    ask,    // default: the start-up dialog asks every time
    always, // send without asking
    never   // never send, never ask (the plain "closed unexpectedly" notice only)
};
Consent parseConsent (std::string_view text); // "ask" / "always" / "never"; anything else = ask
const char* consentName (Consent);

enum class Action
{
    askUser,
    sendSilently,
    dontSend
};
// What the start after an unclean end does. A report is never sent without consent: only `always` sends unasked.
Action actionFor (Consent);

// ---- anonymising -------------------------------------------------------------------------------------------------
struct Anonymiser
{
    std::vector<std::string> userNames;    // the logon name, the full name (each word of 3+ letters too)
    std::vector<std::string> homeDirs;     // the home folder(s), any slash style
    std::vector<std::string> machineNames; // the computer's name
    bool keepFileNames = false;            // the user ticked "include file names"

    // Every path's user folder -> <user> (C:\Users\<user>, /home/<user>, /Users/<user>, also other accounts'),
    // the known names -> <user> / <machine>, UNC servers -> \\<host>, OneDrive for Business' organisation -> <org>;
    // without keepFileNames, project / audio / archive file names -> <file>.<ext> and the folders of their paths ->
    // <dir> (common folders such as Desktop, Documents, Music, OneDrive, Área de Trabalho stay).
    std::string apply (std::string_view text) const;
};
// project / audio / MIDI / archive extensions whose file names are hidden ("flp", "wav", ...; lower case, no dot)
bool isContentExtension (std::string_view extension);

// ---- the report --------------------------------------------------------------------------------------------------
struct Gpu
{
    std::string name, driver;
};
struct Screen
{
    int width = 0, height = 0;
    double scale = 1.0;
};
struct PluginInfo
{
    std::string name, vendor, format, version;
};

struct ReportInput
{
    std::string id;           // newId()-style UUID v4
    std::string kind;         // "crash", "hang", "unclean" (ended without a crash file) or "manual"
    bool test = false;        // a test report (the server keeps it apart)
    std::string created;      // ISO 8601 time
    std::string version, build, commit, language;
    // round 190xd (audit W6 J-updater): how this install gets updates: the flavour ("installer", "portable", "store",
    // "macos", "appimage", "tarball"), the automatic check ("auto", "off"; "store": the Store updates it) and the version
    // the bar's "Skip this version" skipped ("" none). In "app" of the JSON; empty fields are left out.
    std::string flavour, updateCheck, updateSkipped;
    std::string startMode;    // round 190yi (S9): how that session started (normal / asked / safe / clean; "" = unknown)
    std::string os, osVersion, cpu;
    int cpuCores = 0, memoryMb = 0;
    std::vector<Gpu> gpus;
    std::vector<Screen> screens;
    std::string audioDriver, audioDevice;
    double sampleRate = 0.0;
    int bufferSize = 0;
    std::string crashFile, crashText; // file name and contents of autosave\crash *.txt
    std::string hangFile, hangText;   // ... of autosave\hang *.txt
    std::vector<std::string> steps;   // the session's last steps, oldest first
    std::vector<PluginInfo> plugins;  // third-party plugins loaded in that session
    std::vector<std::pair<std::string, bool>> settings; // gpuRendering, pluginSandbox, ...
    std::string userText, email;      // the manual report's description / optional contact
};

constexpr std::size_t maxSteps = 60;
constexpr std::size_t defaultMaxBytes = 512 * 1024; // the JSON (the server takes up to 4 MB raw / 1 MB gzip)

// The report JSON (UTF-8, invalid sequences repaired), every text through `anonymiser`, at most `maxBytes`: when
// larger, the crash / hang texts are shortened first (head and tail kept), then the steps, plugins and user text;
// what was cut is listed in "notes".
std::string buildJson (const ReportInput& input, const Anonymiser& anonymiser, std::size_t maxBytes = defaultMaxBytes);

std::string jsonEscape (std::string_view utf8);     // the quoted JSON string
std::string repairUtf8 (std::string_view text);     // invalid bytes -> U+FFFD
std::string truncateUtf8 (std::string_view text, std::size_t maxBytes); // never cuts a character
bool validId (std::string_view id);                 // lower-case UUID v4 (what the server accepts)
// Issue #32 (round 174a): a "freeze" whose sampled UI stack is inside Windows' own fatal-error report (heap corruption
// found by free(), or another exception Windows is reporting: RtlReportException / WER under KiUserExceptionDispatcher)
// is the process dying, not a frozen UI. Its hang file is the only stack such a crash leaves (a fail-fast skips the
// crash handler), so the report says "crash".
bool hangIsFatalReport (std::string_view hangText);
// Issue #32 (round 174a): a fault inside a plugin's own editor window that LYNX caught (the editor was closed, LYNX went
// on) is a session step "plugin editor crashed: <name> (<what> at <module+offset>), trace in autosave\<file>". A later
// report of the session carries that trace when it has no crash file of its own, and the start-up dialog offers that
// plugin a separate process.
constexpr const char* editorCrashStepPrefix = "plugin editor crashed: ";
// Round 192a (#517, #556): a file of the autosave folder as the steps name it. Windows' separator on every system: 0.1.35.1 finds the crash
// file of a session by it, also one of this LYNX after a downgrade (192d's reading)
inline std::string inAutosave (std::string_view file)
{
    return "autosave\\" + std::string (file);
}
// The words before the file's name in the steps that name one of that folder. Only behind them is a separator changed: a path of the user's with
// a folder of that name stays as it is
inline constexpr std::string_view autosaveMarkers[] = { "backtrace in ", "stack in ", ", trace in ", "the unsaved project is kept in " };
inline std::string withSeparator (std::string text, char from, char to)
{
    for (const auto marker : autosaveMarkers)
    {
        const auto wanted = std::string (marker) + "autosave" + from;
        for (auto at = text.find (wanted); at != std::string::npos; at = text.find (wanted, at + wanted.size()))
            text[at + wanted.size() - 1] = to;
    }
    return text;
}
// A step as it is stored and sent, whichever separator it came with: the server groups the reports of all systems by it. The preview of a
// report shows this too: exactly what is sent
inline std::string storedStep (std::string step) { return withSeparator (std::move (step), '/', '\\'); }
// ... and as the user reads steps in the start-up box, in crash-history.log and on the page for an issue: with the system's own separator
inline std::string shownStep (std::string steps)
{
#if defined(_WIN32)
    return steps;
#else
    return withSeparator (std::move (steps), '\\', '/');
#endif
}
// Where `before` + "autosave" and a separator of either kind (an older LYNX's step) come last in `text`: the place and the length
// up to the file's name; npos: nowhere
inline std::pair<std::size_t, std::size_t> findInAutosave (std::string_view text, std::string_view before)
{
    const auto length = before.size() + 9;
    auto at = std::string_view::npos;
    for (const auto* folder : { "autosave/", "autosave\\" })
        if (const auto found = text.rfind (std::string (before) + folder); found != std::string_view::npos && (at == std::string_view::npos || found > at))
            at = found;
    return { at, length };
}
struct EditorCrashStep
{
    std::string plugin, traceFile; // both empty when the step is another one
};
EditorCrashStep parseEditorCrashStep (std::string_view step); // with or without the "HH:MM:SS " time
// Issue #507 (round 190yr): the plugin module that holds the top frames of a crash file, "" when none. The frames are
// the "--- frames" part's "N: <module>+0x<offset>" lines (the faulting thread, from the crash handler outwards); LYNX's
// own and the system's modules are passed over, and a module counts only when it is a plugin's: a .vst3 / .clap binary,
// or one whose full path in the backtrace above lies inside a .vst3 / .clap / .lv2 bundle or a VST folder. The name
// returned is the bundle's (or the file's) without its extension ("DecentSampler" for
// ~/.vst3/DecentSampler.vst3/Contents/x86_64-linux/DecentSampler.so). Only the first `maxFrames` frames are looked at.
std::string pluginOfCrashFrames (std::string_view crashText, int maxFrames = 10);
// Whether a fault with this exception code (NTSTATUS) inside a plugin's editor window may be caught and the editor
// closed (platform/CrashGuard.h dispatchGuarded): errors and C++ exceptions yes; debugger events, heap corruption,
// stack overflow and fail-fast never (going on with a damaged heap or stack only moves the crash)
bool editorFaultCatchable (std::uint32_t code) noexcept;
// Round 190ci: whether this exception code (NTSTATUS) is a processor fault (access violation, illegal instruction,
// division by zero...): the ones the crash handler reports straight from the first-chance hook when the faulting
// stack cannot be walked (platform/CrashGuard.h setUnwalkableFaultHandler). Never C++ exceptions, debugger events,
// stack overflows (no room left for a handler) or fail-fasts.
bool processorFault (std::uint32_t code) noexcept;
std::string formatUuid (const std::uint8_t (&bytes)[16]); // the v4 UUID text of 16 random bytes (version bits set)

// ---- GitHub ------------------------------------------------------------------------------------------------------
// The fields of .github/ISSUE_TEMPLATE/bug_report.yml (ids version, os, os-details, audio, kind, steps, expected,
// plugins, logs). `os` and `kind` must be one of the form's dropdown options to be preselected.
struct IssueFields
{
    std::string title, version, os, osDetails, audio, kind, steps, expected, plugins, logs;
};
constexpr const char* issueFormBase = "https://github.com/Ka1-S/LYNX-SHARE/issues/new";
constexpr std::size_t defaultMaxUrl = 8000;

// The new-issue URL with the form prefilled; at most `maxLength` bytes: the longest fields (logs, steps, plugins)
// are shortened with "…" (never inside a %-escape or a character).
std::string githubIssueUrl (const IssueFields& fields, std::size_t maxLength = defaultMaxUrl);
std::string percentEncode (std::string_view utf8); // RFC 3986 unreserved characters stay
// The form's dropdown option for an OS name ("Windows 11", "macOS (Apple silicon)", "Linux (AppImage)"...; "" when unknown)
std::string githubOsOption (std::string_view osName, std::string_view arch = {}, bool appImage = false);
// "crash" -> "LYNX closed (crash)", "hang" -> "LYNX froze (not responding)", else "Other"
std::string githubKindOption (std::string_view kind);
// The report's title from its kind and the last step (issue #115): "Crash: " only with a crash file; a session that
// ended without one says so instead of naming its last step a crash.
std::string githubTitle (std::string_view kind, const std::string& lastStep);
} // namespace lynx::crashreport
