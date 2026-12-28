#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>
#include <optional>

#include "engine/ProjectFile.h"

namespace lynx
{
struct Song;
}

// Round 192a (issue #556): a plugin's window that never finishes closing holds the message thread for good, and with it the
// timed backup: ending LYNX then cost everything since the last one. While a close runs, another thread watches it. After 3 s it
// writes the unsaved project to the backup folder as "recovered <time>" (safety::isRescueCopy's name: no rotation deletes it, and
// nobody's file is written over), and the session gets a step that the next start reads. What it writes is a snapshot the message
// thread took as the close began (core/CloseWatch.h), never the project itself, which the message thread may change even inside
// the plugin's call. The plugins are not asked for anything: their settings are those of the last capture.
namespace lynx::closerescue
{
constexpr int afterMs = 3000;

struct Source
{
    std::function<const Song*()> unsaved; // message thread, as a close begins: the project if it has something to lose, else null
    juce::File folder;
    std::function<ProjectFile::WindowLayout()> layout; // message thread, with it: where the windows are, for the copy
};
// Message thread. The main window's project; nullopt: none (it goes, or LYNX quits and was told what to do with it)
void setSource (std::optional<Source> source);

// Message thread, around the calls that close a plugin's window. One within another counts as the outer one
class Closing
{
public:
    explicit Closing (const juce::String& plugin);
    ~Closing();
    Closing (const Closing&) = delete;
    Closing& operator= (const Closing&) = delete;

private:
    bool watched = false;
};

// The session's step, and what the next start reads in the steps of a session that did not end well
struct Kept
{
    juce::String plugin, file;
};
juce::String step (const Kept& kept);
Kept keptIn (const juce::StringArray& steps);
} // namespace lynx::closerescue
