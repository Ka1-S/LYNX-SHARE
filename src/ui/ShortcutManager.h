#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/KeyMap.h"

namespace lynx
{
// The Shortcut manager (FL Studio's "Manage shortcuts", interpreted): every action of LYNX's key map with where it
// works and its keys; search by name or key, change a shortcut by pressing the new keys (a clash with another
// action of the same panel is shown first), clear, reset one or all. Saved at once in %APPDATA%\LYNX\keys.json
// (only the changed actions); `onChanged` reloads the key map in the main window.
// flFileKeys: the Pattern layout's FL keys (Ctrl+N = Save new version, round 190rs) are the defaults shown
// `changeAction` (issue #351, round 190sr: the command palette's "Change shortcut..."): that action selected, waiting for its new keys
void showShortcutManager (std::function<void()> onChanged, bool flFileKeys = false, const std::string& changeAction = {});

// The content, for --snapshot mode (`persistent` false: a sample change, nothing saved).
std::unique_ptr<juce::Component> makeShortcutManagerPanel (bool persistent, std::function<void()> onChanged = {});
// Issue #350 (round 190sr), checks: the panel shows a key conflict ("Assign anyway" / "Cancel") for its selected action.
bool showShortcutConflictForCheck (juce::Component& panel);
// Issue #298 (round 190sr), checks: "Find by keys" pressed with `chord`: the ids listed, and the count line
juce::StringArray findShortcutForCheck (juce::Component& panel, keys::Chord chord, juce::String* countText = nullptr);
// Issue #351 (round 190sr), checks: the panel opened by the palette's "Change shortcut..." for `id`, then `press`: the message
// line (a clash says so; "not catching" when it did not wait for keys)
juce::String changeShortcutForCheck (juce::Component& panel, const std::string& id, keys::Chord press);
// round 190yv (shortcuts bb44c0), checks: the row menu's Copy text for `id` ("Action<TAB>Keys", keys joined by ", ")
// Round 190zc-W (C-shortcuts 256138), checks: Export... / Import... without the file chooser (the message, empty = done)
juce::String shortcutExportForCheck (juce::Component& panel, const juce::File& file);
juce::String shortcutImportForCheck (juce::Component& panel, const juce::File& file);
juce::String shortcutRowCopyTextForCheck (juce::Component& panel, const std::string& id);

// The key map file (%APPDATA%\LYNX\keys.json).
juce::File keyMapFile();
// Issue #412 (round 190vq): the chosen shortcut set (keys-set.txt beside keys.json; FL Studio's when there is none)
keys::ShortcutSet savedShortcutSet();
void saveShortcutSet (keys::ShortcutSet set);

// JUCE key event -> LYNX key map chord, as the key map looks it up (a numeric keypad * + - / with KeyMap::numpadFallback:
// a key the user recorded on the plain character on Windows or Linux before 0.1.36 keeps working; not on macOS)
// `focus`: the place that has the keys (Q91: the fallback only weighs that place's actions and the global ones)
keys::Chord chordFromKeyPress (const juce::KeyPress& key, keys::Context focus);
// ... the key itself, as the Shortcut manager records it (no fallback)
keys::Chord recordedChordFromKeyPress (const juce::KeyPress& key);
} // namespace lynx
