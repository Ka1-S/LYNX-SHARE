#pragma once

// Issue #495 (round 190xm): closing a plugin's editor on macOS crashed LYNX when the plugin's own view (or a view
// inside it, a text field's field editor) was the window's first responder. AppKit keeps the first responder and its
// automatic focus ring (macOS 26) unretained: the editor's deletion freed the view, then the window's teardown
// (-[NSView removeFromSuperview] -> +[_NSAutomaticFocusRing hideForView:]) or the message's autorelease pool touched it
// (crash reports 47c5be92, 4c4468ed, 9c9dc4e3: Pro-Q 4, Plastic Funeral; #495: SynthMaster 2 FX, Synplant AU).
// releasePluginViewFocus hands the first responder to the window's own view (`hostView`: the JUCE peer's NSView)
// before the editor is deleted. Windows / Linux: nothing to do (the plugin's window is a child window there).
namespace lynx::platform
{
#if defined(__APPLE__)
void releasePluginViewFocus (void* hostView) noexcept;
#else
inline void releasePluginViewFocus (void*) noexcept {}
#endif
} // namespace lynx::platform
