#pragma once

// Round 190tr (#300): the user's menus (core/MenuCustom.h) on JUCE's PopupMenu. The main window's menu bar
// (MainComponent::getMenuForIndex) and the main context menus (the Playlist's track and clip menus, the Channel Rack's
// channel menu, the Mixer's insert menu, the Piano Roll's menu) call apply() on the menu they just built; the command
// palette reads the menus before that, so a hidden item still runs from there and from its shortcut. Customize › Menus
// edits the store (ui/MenuEditorPage.h). Saved in the settings folder (menus.txt), never in the project.

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>
#include <vector>

#include "core/MenuCustom.h"

namespace lynx::menuui
{
menucustom::Store& store();
// the settings file (menus.txt in the settings folder); `persistent` false (--selftest, the shots, an off-screen window):
// the store lives in memory only
void load (bool persistent);
bool save();                                 // writes the file (when persistent); false on an error
bool saveTo (const juce::File& file);         // (the round's check: a file of its own)
bool loadFrom (const juce::File& file);
juce::File file();

// An item's key: its English text without the shortcut and the mnemonic marker, and without a value in brackets at its
// end ("New (Basic with limiter)" → "New"), so the edit outlives a change of language or of the value
std::string keyOf (const juce::String& shownText);
// The menu's top-level rows with their keys (a key seen twice gets "#2"...)
std::vector<menucustom::Live> liveItems (const juce::PopupMenu& menu);
// The shown text of each row (for the editor), same order as liveItems
juce::StringArray liveTexts (const juce::PopupMenu& menu);
// The submenu of a row, or nullptr
const juce::PopupMenu* subMenuOf (const juce::PopupMenu& menu, int liveIndex);

// The user's edits on `menu` (id: "File", "Playlist track", ...), its submenus too ("File > Export"). Untouched menus are
// left as they are (a map lookup).
void apply (juce::PopupMenu& menu, const std::string& id);
juce::Colour colourOf (int colour);
} // namespace lynx::menuui
