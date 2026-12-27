#pragma once

// Round 193c (issue #548): Tools › Convert audio files..., LYNX's own window (FL Studio has none): a list of files that is
// filled by drag and drop or by choosing, the format, the place and the name of the new files, and a few changes to the
// sound that are all off. The work runs in the background (engine/AudioConvert); the window can be closed meanwhile: a
// notice says when the files are done. Message thread only.

#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioConvert.h"

namespace lynx
{
class AudioEngine;
}

namespace lynx::convertui
{
// Opens the window (an open one comes to the front) and adds these files and folders to its list
void open (AudioEngine& engine, const juce::Array<juce::File>& filesAndFolders = {});

// The app is going: a conversion stops, its unfinished files are deleted, nothing of it runs afterwards
void shutdown();

// How high the window's content is where `available` px are left for it: the list gives way first, down to three rows, so the bar
// with the progress, Cancel and Convert stays in view. With less than that the whole content scrolls.
int contentHeight (int available);

// --- tests / shots -------------------------------------------------------------------------------------------------------
// The window's content showing these rows and choices, without any work behind it
std::unique_ptr<juce::Component> makeForShot (const std::vector<convert::Row>& rows, const convert::Settings& settings, bool running);
// The window's content, its list and its work (`engine` may be null: finished files don't play)
std::unique_ptr<juce::Component> makePanel (AudioEngine* engine);
// What the timer does: brings the list up to date. True while files are being looked for or converted
bool updateForCheck();
std::vector<convert::Row> rowsForCheck();
convert::Settings settingsForCheck();
} // namespace lynx::convertui
