#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Song.h"

namespace lynx
{
// FL 2026's "Save as" window (TNewProjForm), the window FL opens for the first save of a project that was never saved
// (Ctrl+S, File › Save as..., Save new version); checked live in round 190ue. A saved project's Save as... is the regular
// file dialog in FL, and so it is in LYNX unless the LYNX extra "file.saveWindowAlways" is on.
//  - Name: filled in for you ("Project_1", "Project_2"...: the first whose project folder is free; or the project's own name).
//  - Location: the folder the project file goes in (with "Create new project folder": <location>/<name>/), Auto (LYNX's
//    default projects folder) and a folder button.
//  - Create new project folder (on), Copy used samples to the project folder (on; greyed without a project folder), and
//    what happens to the files recorded for this project: Move / Copy / Don't move or copy (greyed without a folder).
//  - Information... (folded): Title, Author, Web link, Genre.
//  - Don't show this in the future; Skip (the regular file dialog instead), Save, Cancel. Enter saves, Esc cancels.
// A name that is taken asks first, as FL: "the selected project folder is not empty" / "the project file already exists".
struct SaveProjectSetup
{
    juce::File folder;           // the Location offered (made when missing); empty: LYNX's default projects folder
    juce::String name;           // the name offered; empty: FL's "Project_N"
    bool ownFolder = true;       // "Create new project folder"
    bool copySamples = true;     // "Copy used samples to the project folder" (FL's default)
    int createdFiles = 0;        // 0 Move, 1 Copy, 2 Don't move or copy (FL's "files created for this project")
    ProjectInfo info;            // Information... (title, author, web link, genre)
    juce::File defaultFolder;    // what Auto sets; empty: LYNX's default projects folder
};

struct SaveProjectRequest
{
    enum class Kind
    {
        save, // write `file`
        skip  // Skip: the regular file dialog instead
    };
    Kind kind = Kind::save;
    juce::File file;             // where the project is written (Kind::save)
    bool ownFolder = true;       // the file is in a project folder of its own (<location>/<name>/<name>.lynx)
    bool copySamples = false;    // copy the samples used from outside the folder into it first (only with ownFolder)
    int createdFiles = 2;        // the recordings made for this project: 0 move, 1 copy, 2 leave (only with ownFolder)
    ProjectInfo info;            // the Information fields as they were left (title, author, url, genre)
    bool dontShowAgain = false;  // "Don't show this in the future" was ticked
};

using SaveProjectCallback = std::function<void (SaveProjectRequest)>;
// Asks a Yes / No question (FL's warnings before a taken name is used); the default shows an alert window. Checks give
// their own answer.
using SaveProjectConfirm = std::function<void (const juce::String& title, const juce::String& text, std::function<void (bool yes)> answer)>;

// Opens the window (tool window "save-project"); on Save or Skip it closes and `onDone` runs; Cancel / Esc runs nothing.
void showSaveProjectDialog (SaveProjectSetup setup, SaveProjectCallback onDone);

// The window's content, for --snapshot and the checks (nothing is saved). Its parts carry component IDs for the checks:
// "name", "location", "auto", "browse", "ownFolder", "copySamples", "createdFiles", "info", "title", "author", "url",
// "genre", "dontShow", "skip", "save", "cancel".
std::unique_ptr<juce::Component> makeSaveProjectPanel (SaveProjectSetup setup, SaveProjectCallback onDone = {},
                                                       SaveProjectConfirm confirm = {});

// LYNX's default folder for new projects (<Documents>/LYNX/Projects): the window's Auto.
juce::File defaultProjectsFolder();

// Which save opens the window (FL 2026, round 190ue): for a project never saved, unless FL's "Don't show this in the
// future" turned `askForNew` off; for a saved project's Save as..., only with the LYNX extra "file.saveWindowAlways".
inline bool saveOpensWindow (bool neverSaved, bool askForNew, bool extraOn) noexcept { return neverSaved ? askForNew : extraOn; }
} // namespace lynx
