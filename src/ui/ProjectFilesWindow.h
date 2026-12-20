#pragma once

// Round 191k-B (191h D4, audit J-cleanup:1.0:079ff5): File › Project files... — the samples the project uses (with what
// uses them, the missing ones marked) and the recordings nothing uses any more, with FL's clean-up actions beside them.
// FL Studio 2026 has no such window; it is made of FL's own pieces (core/ProjectFiles.h lists which), the list rows as
// LYNX's Missing files window draws them.

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ProjectFiles.h"

namespace lynx
{
struct ProjectFilesInfo
{
    std::vector<projectfiles::Entry> entries;
    juce::String projectName;
    juce::File projectFile; // (none: not saved yet)
};

// FL's actions, as the main window runs them (each may be empty: its button is then disabled)
struct ProjectFilesActions
{
    std::function<ProjectFilesInfo()> reload;  // the list again (after an action, when the window comes back to the front)
    std::function<void()> missingFiles;        // LYNX's Missing files window (FL's missing-samples message, "Locate sample")
    std::function<void()> purgeUnusedClips;    // FL's Tools › Macros › Purge unused audio clips
    std::function<void()> deleteUnusedAndSave; // FL's File › Delete unused files and save project (LYNX: its recordings)
    std::function<void()> collectAndSave;      // LYNX's Collect all and save (FL's "Collect project data files")
    std::function<void()> openProjectFolder;
};

// The window (non-modal, above the main window; one at a time: a second call brings the open one to the front, reloaded).
void showProjectFilesWindow (ProjectFilesInfo info, ProjectFilesActions actions);

// The window's content, for --snapshot mode and the checks (`selectedRow` >= 0 selects a row).
std::unique_ptr<juce::Component> makeProjectFilesPanel (ProjectFilesInfo info, ProjectFilesActions actions, int selectedRow = -1);

// Sample content for the snapshots: used, missing and unused files.
ProjectFilesInfo projectFilesSnapshotInfo();

// --selftest: the panel lays out and paints at 100 % and 150 % with every kind of row, rows past the end draw nothing,
// and the buttons follow what the list holds. "OK" or "ERROR ..."
juce::String projectFilesSelfTest();
} // namespace lynx
