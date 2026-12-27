#pragma once
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
// LYNX --lv2windowtest plugin.lv2 report.txt [pictures folder] (round 192a, issue #567; Linux): an LV2 plugin's own view is
// really on the screen in every way its window opens. The plugin is LYNX's own test plugin (tools/testplugin/
// lynx_test_lv2ui.c), whose view is one colour; the check reads the whole screen from the X server and counts that colour,
// so an open window with a black view is red (0.1.35 had that, and every check looked only at "editor open"). A window of
// its own (after "Loading <plugin>..."), the options page and back, the options page while still loading, pinned and
// unpinned, closed and opened again, opened by the project, and in a separate process; with LYNX_DOCKED_PLUGINS=1 the
// docked window too: minimised, hidden and shown, detached and docked back, opened by the project. The view also makes
// itself larger, and after every step no window may go on changing its size.
// Run it with LYNX_PROFILE_DIR set; LYNX_UI_SCALE=150 for another UI scale. A step that fails leaves a picture of the screen.
void runLv2WindowTest (const juce::String& pluginPath, const juce::String& reportPath, const juce::File& pictures,
                       juce::LookAndFeel* lookAndFeel, std::function<void (bool)> done);

// LYNX --viewsizetest report.txt plugin... (round 192a, issue #567; Linux): test plugins built with -DLYNX_TEST_VIEW
// (tools/testplugin/lynx_test_view.h: the same view as VST3, CLAP, VST2 and LV2), each in LYNX and in a separate process:
// opened, larger by the plugin's own wish, and its window pulled larger. Each time the view's size is written down, all
// of it must be on the screen, and the windows come to rest: a handful of sizes each, and none in the second after that.
void runViewSizeTest (const juce::StringArray& plugins, const juce::String& reportPath, juce::LookAndFeel* lookAndFeel, std::function<void (bool)> done);
} // namespace lynx
