#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace lynx
{
// LYNX --editorstorm report.txt <rounds> <own|docked|separate|pinned> plugin... (round 192a, issue #572): every plugin in one
// insert, beside effects of LYNX's own; each round opens their editors and closes them again within a second, the last first
void runEditorCloseStorm (const juce::String& reportPath, int rounds, const juce::String& how, const juce::StringArray& plugins,
                          juce::LookAndFeel* lookAndFeel, std::function<void (bool)> done);
} // namespace lynx
