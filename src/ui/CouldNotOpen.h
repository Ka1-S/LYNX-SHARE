#pragma once

// Issue #346 (round 190sq): every "Could not open" box names the file LYNX tried to open. A bare "file not found" said
// nothing when the file was a literal "%F" from a desktop entry's command, so the path always comes first, then the
// reason. Message thread only.

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SafeLimits.h"
#include "ui/I18n.h"

namespace lynx::ui
{
// Round 190wx: a file a reader refused as damaged (core/SafeLimits.h: nested too deep, sizes it cannot hold, a zip
// bomb...) gets one plain message with what to do next; the reader's own words follow as the detail.
inline juce::String readableReason (const juce::String& error)
{
    const auto mark = juce::String (saferead::damagedMark.data(), saferead::damagedMark.size());
    if (! error.contains (mark))
        return error;
    return tr ("This file is damaged or incomplete, so LYNX did not open it, and nothing was changed. Open a backup or an earlier copy of it, or ask for the file again.")
           + "\n\n" + tr ("Technical detail (in English): {0}", { error.fromFirstOccurrenceOf (mark, false, false) }); // (round 191d, NOTES-SWEEP B24: the reader's own words stay English, marked as such)
}

// The box's text: the full path, a blank line, the reason (the reason alone when it already names the path).
inline juce::String couldNotOpenText (const juce::File& file, const juce::String& rawError)
{
    const auto error = readableReason (rawError);
    const auto path = file.getFullPathName();
    if (path.isEmpty() || error.contains (path))
        return error;
    return error.isEmpty() ? path : path + "\n\n" + error;
}

// The text of the last box shown (for the checks)
inline juce::String& lastCouldNotOpenText()
{
    static juce::String text;
    return text;
}

inline void showCouldNotOpen (const juce::File& file, const juce::String& error)
{
    lastCouldNotOpenText() = couldNotOpenText (file, error);
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not open: check the file below, then try again"), lastCouldNotOpenText());
}
} // namespace lynx::ui
