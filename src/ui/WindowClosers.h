#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <utility>
#include <vector>

namespace lynx::ui
{
// Windows kept in a list of their own (a static one, or none at all) register how to close them, as the image caches do
// (ui/ImageCaches.h; message thread only). ~MainComponent closes them all while the engine and JUCE are still there. Round 193d:
// a video window left open at quit outlived both, was destroyed with its static list at the process's exit, and crashed there.
inline std::vector<std::function<void()>>& windowClosers()
{
    static std::vector<std::function<void()>> closers;
    return closers;
}

// returns true, so a file's list can register from a static initialiser
inline bool registerWindowCloser (std::function<void()> close)
{
    windowClosers().push_back (std::move (close));
    return true;
}

// for windows that delete themselves when closed and are in no list
template <typename Window>
void deleteOpenWindows()
{
    for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
        delete dynamic_cast<Window*> (juce::TopLevelWindow::getTopLevelWindow (i));
}

inline void closeRegisteredWindows()
{
    for (auto& close : windowClosers())
        close();
}
} // namespace lynx::ui
