#pragma once

// The slider panel of a JSFX script (issue #241, round 190pj; owner decision 4, recommended option): LYNX's generic
// plugin panel look — one row per slider the script shows, a bar for a number, a menu for an enum or a file slider —
// with the script's name, author and id above it. Sliders a script hides ('-' names, slider_show) are left out (they
// stay automatable), unless it hides all of them: then they are all listed, so the window is never empty (issue #568).
// A script with its own display (@gfx, ui/JsfxDisplay.h) opens on that display in a window of the size it asks for, which the
// user may resize; "Display" and "Sliders" in the header switch between the two.

#include <juce_audio_processors/juce_audio_processors.h>

namespace lynx
{
// The editor of a JSFX instance (engine/JsfxFormat.h); nullptr for another plugin
juce::AudioProcessorEditor* makeJsfxPanel (juce::AudioProcessor& jsfxInstance);
// The sliders the panel lists now (tests); -1: not this panel. update: after the pass its timer makes while it is on screen
int jsfxPanelRowsShown (juce::AudioProcessorEditor& editor, bool update = false);
// Its script's display (nullptr: it has none), and the switch (tests, pictures)
class JsfxDisplay;
JsfxDisplay* jsfxPanelDisplay (juce::AudioProcessorEditor& editor);
void jsfxPanelShowDisplay (juce::AudioProcessorEditor& editor, bool display);
juce::String jsfxPanelNote (juce::AudioProcessorEditor& editor); // the line under the header
} // namespace lynx
