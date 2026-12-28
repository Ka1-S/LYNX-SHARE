#pragma once

// Round 192b: a whole path typed where LYNX asks for a project's name ("/home/me/Songs/Track", "C:/Songs/Track.lynx", "~/Songs/") says the place and the
// name; it became a folder called "_home_me_Songs_Track" in the projects folder. A name with a slash in it ("AC/DC") stays a name. For the Save as window
// (SaveProjectDialog.cpp) and the New project window (NewProjectDialog.cpp). Nothing here asks the disk.

#include <juce_core/juce_core.h>

namespace lynx::ui
{
// no file: it is not a whole path
inline juce::File typedPath (const juce::String& typed)
{
   #if JUCE_WINDOWS
    const auto whole = typed.startsWith ("\\\\") || (typed.length() > 2 && typed[1] == ':' && (typed[2] == '\\' || typed[2] == '/'));
   #else
    const auto whole = typed.startsWithChar ('/') || typed.startsWith ("~/");
   #endif
    return whole ? juce::File (typed.replaceCharacter ('/', juce::File::getSeparatorChar())) : juce::File();
}
// written with a separator at its end: the place alone
inline bool endsAsFolder (const juce::String& typed) { return typed.endsWithChar ('/') || typed.endsWithChar (juce::File::getSeparatorChar()); }
} // namespace lynx::ui
