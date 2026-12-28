// Round 191s (Discord: a take "could not create C:\Users\...\Documents\LYNX\Projects\<song>\Audio\Recorded\<take>.wav"):
// core/WriteBlock.h sorts the system's error of a refused write into the kinds the explaining dialog has words for.
// Here: the Win32 and errno tables, the text fallback, the probe of a folder (a read-only folder where the system
// enforces it: not as root), the take writer keeping the system's code, the dialog's choices and the extra's default.

#include <cerrno>
#include <sys/stat.h>

#include "core/ChangedDefaults.h"
#include "core/ExtrasDefaults.h"
#include "core/TakeRecording.h"
#include "core/WriteBlock.h"

TEST (writeblock191s_win32_codes)
{
    using lynx::writeblock::Kind;
    using lynx::writeblock::classifyWin32;
    CHECK (classifyWin32 (0) == Kind::none);
    CHECK (classifyWin32 (5) == Kind::blocked);    // ERROR_ACCESS_DENIED: Controlled folder access answers with this
    CHECK (classifyWin32 (225) == Kind::blocked);  // ERROR_VIRUS_INFECTED
    CHECK (classifyWin32 (1314) == Kind::blocked); // ERROR_PRIVILEGE_NOT_HELD
    CHECK (classifyWin32 (19) == Kind::readOnly);  // ERROR_WRITE_PROTECT
    CHECK (classifyWin32 (112) == Kind::diskFull); // ERROR_DISK_FULL
    CHECK (classifyWin32 (39) == Kind::diskFull);
    CHECK (classifyWin32 (1295) == Kind::diskFull);
    CHECK (classifyWin32 (3) == Kind::missing);  // ERROR_PATH_NOT_FOUND
    CHECK (classifyWin32 (21) == Kind::missing); // ERROR_NOT_READY (a removed drive)
    CHECK (classifyWin32 (53) == Kind::missing); // ERROR_BAD_NETPATH
    CHECK (classifyWin32 (32) == Kind::inUse);   // ERROR_SHARING_VIOLATION
    CHECK (classifyWin32 (87) == Kind::other);   // ERROR_INVALID_PARAMETER: no words for it
    CHECK (classify (lynx::writeblock::OsError { 5, true }) == Kind::blocked);
    CHECK (classify (lynx::writeblock::OsError { 5, false }) == lynx::writeblock::classifyErrno (5)); // (errno 5 is EIO)
}

TEST (writeblock191s_errno_codes)
{
    using lynx::writeblock::Kind;
    using lynx::writeblock::classifyErrno;
    CHECK (classifyErrno (0) == Kind::none);
    CHECK (classifyErrno (EACCES) == Kind::blocked);
    CHECK (classifyErrno (EPERM) == Kind::blocked);
    CHECK (classifyErrno (EROFS) == Kind::readOnly);
    CHECK (classifyErrno (ENOSPC) == Kind::diskFull);
#ifdef EDQUOT
    CHECK (classifyErrno (EDQUOT) == Kind::diskFull);
#endif
    CHECK (classifyErrno (ENOENT) == Kind::missing);
    CHECK (classifyErrno (ENOTDIR) == Kind::missing);
    CHECK (classifyErrno (EBUSY) == Kind::inUse);
    CHECK (classifyErrno (EIO) == Kind::other);
}

TEST (writeblock191s_text_fallback)
{
    using lynx::writeblock::Kind;
    using lynx::writeblock::classifyText;
    CHECK (classifyText ("") == Kind::none);
    CHECK (classifyText ("the folder can't be written to") == Kind::blocked); // (core/SafeWrite's reason)
    CHECK (classifyText ("the disk is full") == Kind::diskFull);
    CHECK (classifyText ("Access is denied.") == Kind::blocked);
    CHECK (classifyText ("Permission denied") == Kind::blocked);
    CHECK (classifyText ("Read-only file system") == Kind::readOnly);
    CHECK (classifyText ("The process cannot access the file because it is being used by another process.") == Kind::inUse);
    CHECK (classifyText ("The system cannot find the path specified.") == Kind::missing);
    CHECK (classifyText ("the plugin crashed") == Kind::other);
}

TEST (writeblock191s_choices_and_what_gets_the_dialog)
{
    using namespace lynx::writeblock;
    // Windows: a refused folder offers Windows Security and another folder; elsewhere only another folder
    CHECK (choicesFor (Kind::blocked, true).windowsSecurity && choicesFor (Kind::blocked, true).chooseAnother);
    CHECK (! choicesFor (Kind::blocked, false).windowsSecurity && choicesFor (Kind::blocked, false).chooseAnother);
    CHECK (! choicesFor (Kind::diskFull, true).windowsSecurity && choicesFor (Kind::diskFull, true).chooseAnother);
    CHECK (! choicesFor (Kind::none, true).chooseAnother);
    // the kinds with words, only while the extra is on; "other" keeps the short message with the system's text
    for (const auto k : { Kind::blocked, Kind::readOnly, Kind::diskFull, Kind::missing, Kind::inUse })
    {
        CHECK (explains (k, true));
        CHECK (! explains (k, false));
    }
    CHECK (! explains (Kind::other, true) && ! explains (Kind::none, true));
    CHECK (std::string (windowsSecurityUri) == "windowsdefender://ransomwareprotection");
    // a LYNX extra, on by default, off in FL-exact
    CHECK (lynx::extras::defaultOn ("files.explainBlockedWrites") && ! lynx::extras::flExactOn ("files.explainBlockedWrites"));
    CHECK (lynx::extras::titleOf ("files.explainBlockedWrites") == "Explain blocked recordings, saves and exports (LYNX)");
    CHECK (explain); // (the preference's own initial value matches the default)
}

TEST (writeblock191s_probe_and_the_take_writer)
{
    namespace fs = std::filesystem;
    using lynx::writeblock::Kind;
    const auto root = fs::temp_directory_path() / ("lynx-writeblock-test-" + processTempTag());
    fs::remove_all (root);
    fs::create_directories (root / "open");
    fs::create_directories (root / "locked");

    // a writable folder: nothing left behind
    const auto good = lynx::writeblock::probeFolder ((root / "open").string());
    CHECK (good.kind == Kind::none && ! good.error.failed());
    CHECK (fs::is_empty (root / "open"));
    // a folder that is not there
    CHECK (lynx::writeblock::probeFolder ((root / "gone").string()).kind == Kind::missing);
    CHECK (lynx::writeblock::probeFolder ("").kind == Kind::missing);

    // a take into a folder that is not there keeps the system's code
    {
        lynx::takes::WavTakeWriter w;
        CHECK (! w.open ((root / "gone" / "Take1.wav").string(), 48000.0, 2, lynx::takes::SampleFormat::pcm24));
        CHECK (w.osError().failed());
        CHECK (lynx::writeblock::classify (w.osError()) == Kind::missing);
    }

    // a read-only folder (the stand-in for a folder Windows' Controlled folder access guards): the probe and the take
    // writer both say "blocked". As root (or on a file system without permissions) the folder stays writable: skipped.
    ::chmod ((root / "locked").string().c_str(), 0555);
    const auto locked = lynx::writeblock::probeFolder ((root / "locked").string());
    if (locked.kind != Kind::none)
    {
        CHECK (locked.kind == Kind::blocked);
        CHECK (locked.error.code == EACCES && ! locked.error.win32);
        lynx::takes::WavTakeWriter w;
        CHECK (! w.open ((root / "locked" / "Take1.wav").string(), 48000.0, 2, lynx::takes::SampleFormat::pcm24));
        CHECK (lynx::writeblock::classify (w.osError()) == Kind::blocked);
        CHECK (w.error() == "could not create the file"); // (the short text stays for the log and the extra off)
    }
    ::chmod ((root / "locked").string().c_str(), 0755);
    // a good take clears the code of the last failure
    {
        lynx::takes::WavTakeWriter w;
        CHECK (w.open ((root / "open" / "Take1.wav").string(), 48000.0, 2, lynx::takes::SampleFormat::pcm24));
        CHECK (! w.osError().failed());
        w.close();
    }
    fs::remove_all (root);
}
