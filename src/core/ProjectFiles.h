#pragma once

// Round 191k-B (191h D4, audit J-cleanup:1.0:079ff5): the list the Project files window shows. FL Studio 2026 has no single
// window for a project's files; LYNX's window puts FL's own pieces side by side (strings of FLEngine_x64.dll, FL 2026):
//   - the Browser's Current project › Samples, "Samples used in project": every audio file the project uses (LYNX's Current
//     project › Audio files; here with what uses it, as the Missing files window names it);
//   - the Browser's "Show missing files" / "Locate missing file..." and FL's missing-samples message ("Missing sample",
//     "Locate sample"): a used file that is not on this computer shows as missing (LYNX's Missing files window locates it);
//   - File › "Delete unused files and save project" (Tools › Macros, MacroDeleteUnusedFilesAndSaveAction): "This project has
//     %d unused sample file(s). You created, downloaded or recorded %d sample file(s) that are no longer used": the
//     recordings of this project that nothing uses any more (LYNX's Delete unused recordings and save...).
// No JUCE: the file system comes in through `exists`.

#include <functional>
#include <string>
#include <vector>

#include "core/MissingFiles.h"
#include "core/ProjectSafety.h"
#include "core/Song.h"

namespace lynx::projectfiles
{
struct Entry
{
    std::string path;
    std::vector<std::string> usedBy; // English, as core/MissingFiles names them ("Kick", "Audio clip: Vocals", "Insert 3: effect")
    bool missing = false;            // used, and not on this computer
    bool unusedRecording = false;    // recorded for this project, used by nothing
};

// The project's samples (project order, each once, with its users), then its recordings nothing uses.
inline std::vector<Entry> list (const Song& song, const std::vector<std::string>& recordings, const std::function<bool (const std::string&)>& exists)
{
    std::vector<Entry> out;
    // (findMissingSamples lists every user sample `exists` denies, with its users: asked with "none exists" it lists them all)
    for (auto& m : findMissingSamples (song, [] (const std::string&) { return false; }))
    {
        Entry e;
        e.missing = ! exists (m.path);
        e.path = std::move (m.path);
        e.usedBy = std::move (m.usedBy);
        out.push_back (std::move (e));
    }
    for (auto& r : safety::unusedRecordings (recordings, safety::referencedSamples (song)))
    {
        Entry e;
        e.path = std::move (r);
        e.unusedRecording = true;
        out.push_back (std::move (e));
    }
    return out;
}

struct Counts
{
    int used = 0, missing = 0, unusedRecordings = 0;
};

inline Counts count (const std::vector<Entry>& entries)
{
    Counts c;
    for (const auto& e : entries)
    {
        if (e.unusedRecording)
            ++c.unusedRecordings;
        else
            ++c.used;
        if (e.missing)
            ++c.missing;
    }
    return c;
}
} // namespace lynx::projectfiles
