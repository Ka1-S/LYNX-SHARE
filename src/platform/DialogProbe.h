#pragma once

// Round 191f (JUCE fix 491): the native dialogs of this process that another thread owns (a juce::FileChooser's native
// dialog runs on its own thread on Windows), for the self-test "round191f". Windows only; elsewhere every call answers
// "none" / false.

#include <string>

namespace lynx::platform
{
    // How many visible dialog windows (class "#32770") of this process belong to a thread other than the caller's
    int foreignDialogCount();

    // Types `name` into the first such dialog's file-name box and presses its default button (Open): for a name that
    // does not exist the dialog shows its own "not found" box over itself. false when no dialog or no name box was found.
    bool typeIntoForeignFileDialog (const std::wstring& name);
}
