#pragma once

// Issue #441 (round 193d): the Windows portable zip updates in place, as the installer build does. ui/Updater.cpp checks the
// download (signature and SHA-256) and unpacks it here; the --apply-update helper swaps the files once LYNX SHARE has ended.
//
// Everything stays in one folder inside the program's own: <folder>/.lynx-update
//     new/       the new version's files        old/       copies of the files they replace
//     plan.txt   the files, with the new ones' SHA-256 (written when every new file is on the disk)
//     swapping   there while files are being replaced: a start that finds it puts the old version back (putBack)
//     lock       held by the LYNX SHARE that prepares the update and by the helper that swaps
//
// Only files the package brings are touched, and only when the name is the program's (programFile). A file of another name
// that is already there is the user's: the update stops before anything is changed. Nothing in the folder is deleted.
// Every file is replaced by one rename, LYNX.exe last: at any moment there is a LYNX.exe that starts, and until the last
// rename it is the old one, which puts the others back.
//
// No JUCE: tests/Portable193dTests.inc runs it with a stop after every single step.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace lynx::portable
{
constexpr const char* workFolderName = ".lynx-update";
constexpr const char* programName = "LYNX.exe";

// --- the package's names ----------------------------------------------------------------------------------------------
// The path inside the program folder of an entry of the zip ("LYNX-0.1.36-beta-windows-x64/licenses/x.txt" -> "licenses/x.txt"),
// "" for a folder's entry and for the top folder itself. False when the name could write outside its folder or name something
// else than it says on Windows (a drive, "..", a stream, a device, a name ending in a dot or a space, no top folder).
bool relativeName (const std::string& zipEntry, std::string& out);
// A file every portable zip so far brought, so one that is there may be replaced ("LYNX.exe", "licenses/..."). A project in the
// package (Demo.lynx) is not: the user may have saved it.
bool programFile (const std::string& relative);

struct Item
{
    std::string name;   // relative, with '/'
    std::string sha256; // of the new file
    bool replaces = false; // a file was there (its copy is in old/)
};
struct Plan
{
    std::string version, from; // the new version and the one it replaces
    std::vector<Item> items;   // LYNX.exe last
};
std::string formatPlan (const Plan&);
bool parsePlan (const std::string& text, Plan& out);

// --- the steps --------------------------------------------------------------------------------------------------------
struct Outcome
{
    bool ok = false;
    std::string error; // English, for the log ("onnxruntime.dll: ...")
    std::string file;  // the file it is about ("" = none)
    bool inTheWay = false; // `file` is the user's own (prepare), nothing was changed
    bool unchanged = true; // the program's files are as they were
};
// After every single change on the disk; false: stop there, as when the power goes (tests, the CI test build).
using Step = std::function<bool (const std::string& what)>;

std::filesystem::path workFolder (const std::filesystem::path& folder);
// The names of the new files (relative) -> which of them go into this folder. A LYNX.exe on its own (none of the package's
// other program files beside it: the bare download) gets the new LYNX.exe and nothing else.
std::vector<std::string> wanted (const std::vector<std::string>& package, const std::filesystem::path& folder);
// new/ is complete: checks the names against what is in `folder` and writes plan.txt
Outcome prepare (const std::filesystem::path& folder, const std::vector<std::string>& names, const std::string& version, const std::string& from);
// The swap. When a step fails the old version is put back (Outcome::unchanged says whether all of it is).
Outcome swapIn (const std::filesystem::path& folder, const Step& step = {});
// The old version's files back in their places, from old/ (a file the update added goes, when it still is the update's)
Outcome putBack (const std::filesystem::path& folder, const Step& step = {});

enum class State
{
    none,        // no update here
    prepared,    // new files wait, or only leftovers: the program's files are untouched
    interrupted, // the swap was cut off before LYNX.exe: putBack
    finished     // LYNX.exe is the new one: every other file is too
};
State stateOf (const std::filesystem::path& folder);
void clear (const std::filesystem::path& folder); // removes .lynx-update

std::string fileSha256 (const std::filesystem::path& file); // "" = not readable

// Held while an update is prepared or swapped; the system lets go of it when the process ends
class Lock
{
public:
    explicit Lock (const std::filesystem::path& folder); // (makes .lynx-update when `folder` can be written)
    ~Lock();
    bool held() const noexcept;
    Lock (const Lock&) = delete;
    Lock& operator= (const Lock&) = delete;

private:
#if defined(_WIN32)
    void* handle = nullptr;
#else
    int handle = -1;
#endif
};
// True when another process prepares or swaps an update of this folder
bool lockedByAnother (const std::filesystem::path& folder);
} // namespace lynx::portable
