#include "ui/CloseRescue.h"

#include "core/CloseWatch.h"
#include "core/CrashReport.h"
#include "engine/SafeText.h"
#include "engine/ProjectFile.h"
#include "platform/CrashGuard.h"

namespace lynx::closerescue
{
namespace
{
const juce::String stepStart ("the window of "), stepMiddle (" does not finish closing: the unsaved project is kept in ");

std::optional<Source>& source() // message thread only
{
    static std::optional<Source> s;
    return s;
}
int depth = 0; // message thread only

// the watch's thread
std::function<void()> keep (const juce::File& folder, const Song& song, const std::string& name)
{
    const auto plugin = lynx::utf8text::toJuce (name);
    const auto file = folder.getNonexistentChildFile ("recovered " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ProjectFile::extension, false);
    folder.createDirectory();
    juce::String error;
    if (! ProjectFile::save (song, file, error))
    {
        crashguard::note (("the window of " + plugin + " does not finish closing, and the project could not be kept: " + error).toStdString());
        return nullptr;
    }
    crashguard::note (step ({ plugin, file.getFileName() }).toStdString());
    // it closed after all: LYNX goes on with the project itself
    return [plugin, file] {
        file.deleteFile();
        crashguard::note (("the window of " + plugin + " closed after all; its copy of the project is gone").toStdString());
    };
}

// (never destroyed: its thread runs until the process ends)
CloseWatch& watch()
{
    static auto* w = new CloseWatch (afterMs, [folder = source()->folder] (const Song& song, const std::string& name) { return keep (folder, song, name); });
    return *w;
}
} // namespace

void setSource (std::optional<Source> s) { source() = std::move (s); }

Closing::Closing (const juce::String& plugin)
{
    if (depth++ > 0 || ! source())
        return;
    const auto* song = source()->unsaved();
    if (song == nullptr)
        return;
    watched = true;
    watch().begin (CloseWatch::snapshotOf (*song), plugin.toStdString());
}

Closing::~Closing()
{
    --depth;
    if (watched)
        watch().end();
}

juce::String step (const Kept& kept) { return stepStart + kept.plugin + stepMiddle + lynx::utf8text::toJuce (crashreport::inAutosave (kept.file.toStdString())); }

Kept keptIn (const juce::StringArray& steps)
{
    for (int i = steps.size(); --i >= 0;)
    {
        if (const auto text = steps[i].toStdString(); steps[i].startsWith (stepStart))
            if (const auto [at, length] = crashreport::findInAutosave (text, stepMiddle.toStdString()); at != std::string::npos)
                return { lynx::utf8text::toJuce (text.substr (0, at)).fromFirstOccurrenceOf (stepStart, false, false), lynx::utf8text::toJuce (text.substr (at + length)).trim() };
        if (steps[i].startsWith (stepStart)) // (it closed after all)
            return {};
    }
    return {};
}
} // namespace lynx::closerescue
