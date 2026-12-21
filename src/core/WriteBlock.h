#pragma once

// Round 191s (Discord: "could not create C:\Users\...\Documents\LYNX\Projects\<song>\Audio\Recorded\<take>.wav"): why a
// file could not be written, in the user's words. LYNX makes the folder, so Windows refused the file itself; on Windows
// that is almost always Controlled folder access (Windows Security › Ransomware protection), which guards Documents,
// Pictures, Music, Videos and Desktop against programs it does not know. The recording, the project save and the export
// used to say only "could not create <path>" (a recording's under the title "Audio input needed", with an Audio settings
// button), so the user could not tell what to change.
//
// Here: the operating system's error code of the failed call (captured right after it), sorted into a few kinds; a probe
// that tries to create a file in a folder to learn its kind when the failing code path kept no code (JUCE's streams, the
// Windows error texts in the system's language); and the dialog's choices per platform. The UI (ui/WriteBlockedDialog)
// writes the words and the buttons. A LYNX extra, "files.explainBlockedWrites", on by default (FL Studio shows its own
// short error); off, the short messages stay as they were. No JUCE: tests/WriteBlock191sTests.inc.

#include <cstdint>
#include <string>
#include <string_view>

namespace lynx::writeblock
{
// Settings › LYNX extras "files.explainBlockedWrites" (ui-options.txt "explainBlockedWrites"); on by default
inline bool explain = true;

enum class Kind : std::uint8_t
{
    none,     // nothing failed (a probe that could write)
    blocked,  // the system refused: no permission, or (Windows) Controlled folder access / an antivirus
    readOnly, // a read-only drive or file system
    diskFull, // no room left (or a quota)
    missing,  // the folder or drive is not there (removed, offline network folder)
    inUse,    // another program holds the file
    other     // anything else (the system's own text is kept)
};

// An operating-system error code: a Win32 error (GetLastError) or an errno value
struct OsError
{
    int code = 0;
    bool win32 = false; // true: a Win32 error code; false: errno
    bool failed() const noexcept { return code != 0; }
};

Kind classifyWin32 (unsigned long code) noexcept;
Kind classifyErrno (int code) noexcept;
Kind classify (OsError e) noexcept;
// From a failure's English text (core/SafeWrite's reasons, JUCE's English system texts): a fallback when no code was kept
Kind classifyText (std::string_view text) noexcept;

// The calling thread's last error, right after a failed call: GetLastError() on Windows when it is set, else errno
OsError lastError() noexcept;
// Clears both before the call whose error lastError() will read
void clearLastError() noexcept;

// Tries to create (and remove) a small file in `folderUtf8`: none when that works, else the kind and the code. The
// folder must exist (a missing folder answers `missing`). A Windows Security "unauthorized change blocked" toast can
// show for the probe, as it did for the write that failed.
struct Probe
{
    Kind kind = Kind::none;
    OsError error;
};
Probe probeFolder (const std::string& folderUtf8);

// Windows' Controlled folder access (EnableControlledFolderAccess in Windows Defender's Exploit Guard key): 1 on,
// 2 audit only, 0 off, -1 unknown (not Windows, or the setting could not be read)
int controlledFolderAccess();

// What the dialog offers for a kind on this platform
struct Choices
{
    bool windowsSecurity = false; // "Open Windows Security" (windowsdefender://ransomwareprotection)
    bool chooseAnother = false;   // "Choose another folder"
};
Choices choicesFor (Kind kind, bool windows) noexcept;

// Whether a failure of this kind gets the explaining dialog (the extra on and a kind it has words for)
constexpr bool explains (Kind kind, bool extraOn) noexcept
{
    return extraOn && (kind == Kind::blocked || kind == Kind::readOnly || kind == Kind::diskFull || kind == Kind::missing || kind == Kind::inUse);
}

// The Windows Security page that holds Controlled folder access
inline constexpr const char* windowsSecurityUri = "windowsdefender://ransomwareprotection";
} // namespace lynx::writeblock
