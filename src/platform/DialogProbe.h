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

    // Round 191s (#506): where the first such dialog is in the windows' z-order against `window` (a top-level HWND): 1
    // above it, 0 under it, -1 unknown (no dialog, no window, not Windows)
    int foreignDialogAbove (void* window);
    // Whether the foreground window belongs to this process (Windows lets the foreground process bring its new windows to
    // the front; another process in front makes them open behind)
    bool ownProcessIsForeground();
}
