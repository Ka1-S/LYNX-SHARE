#pragma once

// Round 192b: a save dialog asks before it replaces the file that was chosen in it. When LYNX adds the ending itself ("Song" typed, "Song.lynx" written;
// zenity, kdialog and JUCE's own dialog add none), the file that is written is another one, and nobody asked about it. (The song export has its own
// question, about all its files: ExportDialog.cpp, round 193c.)

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/SaveEnding.h"
#include "ui/I18n.h"

namespace lynx::ui
{
// `write` at once, or after "Replace" when `file` is there and is not the `chosen` one. Message thread
inline void askBeforeReplacing (const juce::String& title, const juce::File& chosen, const juce::File& file, std::function<void()> write)
{
    if (! saveending::asksFirst (chosen.getFullPathName().toStdString(), file.getFullPathName().toStdString(), file.existsAsFile()))
    {
        write();
        return;
    }
    auto* w = new juce::AlertWindow (title, tr ("{0} already exists. Replace it?", { file.getFullPathName() }), juce::MessageBoxIconType::QuestionIcon);
    w->addButton (tr ("Replace"), 1);
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* cancel = w->getButton (1);
    w->getButton (0)->setExplicitFocusOrder (2); // (Return presses the button that has the focus: Cancel, never Replace by itself)
    w->enterModalState (true, juce::ModalCallbackFunction::create ([write = std::move (write)] (int result) {
                            if (result == 1)
                                write();
                        }),
                        true);
    cancel->grabKeyboardFocus();
}
} // namespace lynx::ui
