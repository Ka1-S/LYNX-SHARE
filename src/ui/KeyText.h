#pragma once

// Issue #393 (round 190uv): the JUCE side of core/KeyText.h. A text naming the key of a key-map action takes that key from
// the live key map (#378's per-platform defaults, the user's own keys), as the platform's menus write it:
//     trKeys ("Search ({0})", { ui::keytext::action ("browser.search") })   // "Search (Ctrl+F)", on a Mac "Search (⌘F)"
// Gesture modifiers and the keys a panel reads itself ("Ctrl+click", "[Alt] no snap") need nothing: tr() gives them the
// platform's names (ui/I18n.cpp).

#include "core/KeyMap.h"
#include "engine/SafeText.h"
#include "core/KeyText.h"

#include <juce_core/juce_core.h>

namespace lynx::ui::keytext
{
// The key map the texts read: MainComponent's (set when it is made, cleared when it goes); before that (and in the plugin
// runtime) the platform's defaults
inline const keys::KeyMap*& liveMap() noexcept
{
    static const keys::KeyMap* map = nullptr;
    return map;
}
inline void setKeyMap (const keys::KeyMap* map) noexcept { liveMap() = map; }

inline const keys::KeyMap& map()
{
    if (const auto* live = liveMap())
        return *live;
    static const keys::KeyMap defaults;
    return defaults;
}

// The first key of `actionId` as the platform writes it ("Ctrl+F"; macOS "⌘F"); "" when it has none
inline juce::String action (const char* actionId)
{
    return lynx::utf8text::toJuce (lynx::keytext::actionLabel (map(), actionId, lynx::keytext::displayOs()));
}

// A chord as the platform writes it
inline juce::String chord (const keys::Chord& c)
{
    return lynx::utf8text::toJuce (lynx::keytext::chordLabel (c, lynx::keytext::displayOs()));
}

// A key text written with Windows names ("Ctrl+Shift+J", a menu's shortcut column) as the platform writes it; a text that
// is not one key stays as it is
inline juce::String chordText (const juce::String& windowsText)
{
    if (lynx::keytext::displayOs() != modmap::Os::mac || windowsText.isEmpty())
        return windowsText;
    if (const auto c = keys::parseChord (windowsText.trim().toStdString()); c.has_value() && c->isValid())
        return chord (*c);
    return lynx::utf8text::toJuce (lynx::keytext::platformText (windowsText.toStdString(), modmap::Os::mac));
}
} // namespace lynx::ui::keytext
