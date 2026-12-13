#pragma once

// Issue #346 (round 190sq): every "Could not open" box names the file LYNX tried to open. A bare "file not found" said
// nothing when the file was a literal "%F" from a desktop entry's command, so the path always comes first, then the
// reason. Message thread only.

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/I18n.h"

namespace lynx::ui
{
// The box's text: the full path, a blank line, the reason (the reason alone when it already names the path).
inline juce::String couldNotOpenText (const juce::File& file, const juce::String& error)
{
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
