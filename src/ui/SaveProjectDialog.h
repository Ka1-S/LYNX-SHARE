#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
// FL 2026's Save as window for a project (the window FL opens for a new project and for Save as): a name filled in for
// you ("Project_1", "Project_2"...; a name of yours that is taken gets "_2", as FL's Save new version), the location, a
// folder of the project's own and copying the samples it uses into that folder.
struct SaveProjectRequest
{
    juce::File file;             // where the project is written
    bool ownFolder = true;       // the file is in a folder of its own (the folder is then <location>/<name>)
    bool copySamples = false;    // copy the samples used from outside the folder into it first
};

using SaveProjectCallback = std::function<void (SaveProjectRequest)>;

// `startFolder`: the location offered (made when it is missing); `currentName`: the name offered (empty: FL's Project_N);
// `ownFolder`/`copySamples`: the initial switches. On Save the window closes and `onSave` runs with the file to write.
void showSaveProjectDialog (juce::File startFolder, juce::String currentName, bool ownFolder, bool copySamples,
                            SaveProjectCallback onSave);

// The window's content, for --snapshot (nothing is saved).
std::unique_ptr<juce::Component> makeSaveProjectPanel (juce::File startFolder, juce::String currentName, bool ownFolder,
                                                       bool copySamples, SaveProjectCallback onSave = {});
} // namespace lynx
