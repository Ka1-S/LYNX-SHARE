#pragma once

// Round 191s (Discord: a take "could not create C:\Users\...\Documents\LYNX\Projects\<song>\Audio\Recorded\<take>.wav"):
// a recording, a project save or an export that the system refused to write says why in plain words and what to do
// (core/WriteBlock.h has the kinds). On Windows a refused folder is almost always Controlled folder access: the dialog
// names it and offers "Open Windows Security" (its Ransomware protection page), "Choose another folder" and "Close". On
// Linux and macOS a plain permission message with the folder. A LYNX extra, "files.explainBlockedWrites", on by default;
// off (and FL-exact), the short messages stay as they were.

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "core/WriteBlock.h"

namespace lynx::writeblocked
{
enum class What
{
    recording,
    project,
    exportFile
};

// The kind of a failure to write `target` (a file): the system's code when the failing call kept one, else a probe of
// the file's folder (it tries to create a file there), else the failure's English text
writeblock::Kind kindOf (const juce::File& target, writeblock::OsError code, const juce::String& errorText);

// Shows the explaining dialog when the failure is one it has words for and the extra is on: true. `chooseAnother` runs
// for "Choose another folder" (none: no such button). The dialog is asynchronous.
bool explain (What what, const juce::File& target, writeblock::Kind kind, std::function<void()> chooseAnother);

// A failed export or render of `file` (ui/ExportDialog): the dialog, its "Choose another folder" opening the Export
// window again (openExportWindow, set by the main window). True when shown.
bool explainExport (const juce::File& file, const juce::String& error);
inline std::function<void()> openExportWindow;

// The dialog's parts, for the checks and the text-fit pass
juce::String titleFor (What what);
juce::String messageFor (writeblock::Kind kind, const juce::File& target, bool windows);
juce::Component* openDialogForCheck(); // the dialog shown last while it is open

// The folder chooser that "Choose another folder" opens for a recording: `done` gets the folder (not called on Cancel).
// It starts in the user's home folder: Controlled folder access guards Documents and Music (LYNX's default places), not
// the home folder itself.
void chooseRecordingFolder (std::function<void (const juce::File&)> done);
} // namespace lynx::writeblocked
