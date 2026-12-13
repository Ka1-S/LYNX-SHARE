// Round 190tr (#300; 0.1.33): the user's own menus (Customize › Menus; core/MenuCustom.h, ui/MenuCustomUi.h,
// ui/MenuEditorPage.h), included at the end of MainComponent.cpp. The menu bar's menus get the user's edits here; the
// command palette and the pins read the menus as LYNX builds them (indexingMenusForPalette), so a hidden item still runs
// from the palette and from its shortcut.

#include "ui/MainComponent.h" // (included at the end of MainComponent.cpp)

#include "ui/MenuCustomUi.h"

namespace lynx
{
std::string MainComponent::barMenuId (int barIndex) const
{
    // the bar's order (getMenuBarNames): File Edit Add Patterns View Options Tools [Window] Help
    barIndex = fullBarIndex (barIndex); // (round 190xw: no PATTERNS in the Simple / Clip-launch layouts' bar)
    if (windowMenuShown)
    {
        if (barIndex == 7)
            return "Window";
        if (barIndex > 7)
            --barIndex;
    }
    const auto& ids = menucustom::mainMenus();
    return juce::isPositiveAndBelow (barIndex, (int) ids.size()) ? std::string (ids[(std::size_t) barIndex]) : std::string ("Help");
}

juce::PopupMenu MainComponent::getMenuForIndex (int barIndex, const juce::String& name)
{
    auto menu = buildBarMenu (barIndex, name);
    if (! indexingMenusForPalette) // (the palette lists every item, the hidden ones too)
        menuui::apply (menu, barMenuId (barIndex));
    return menu;
}

juce::PopupMenu MainComponent::menuForCustomize (const std::string& id)
{
    // (built as the palette builds them: the Add menu without its tree of every generator's presets)
    const juce::ScopedValueSetter<bool> indexing (indexingMenusForPalette, true);
    const auto& ids = menucustom::mainMenus();
    for (int i = 0; i < (int) ids.size(); ++i)
        if (id == ids[(std::size_t) i])
        {
            const auto names = getMenuBarNames();
            // (the bar's index of that menu: Window sits before Help while it shows)
            const auto bar = windowMenuShown && i >= 7 ? i + 1 : i;
            auto menu = buildBarMenu (bar, names[bar]);
            menuBar.getProperties().set ("lynxOneColumnMenu", false); // (buildBarMenu set it for the View menu)
            return menu;
        }
    const auto& song = engine.getSong();
    if (id == "Playlist track")
        return playlist.getTrackMenuForSnapshot (0);
    if (id == "Playlist clip" || id == "Playlist audio clip")
    {
        const auto audio = id == "Playlist audio clip";
        for (int c = 0; c < (int) song.playlist.size(); ++c)
            if ((song.playlist[(std::size_t) c].kind == ClipKind::audio) == audio)
                return playlist.getClipMenuForSnapshot (c);
        return {};
    }
    if (id == "Channel Rack channel")
    {
        if (song.channels.empty())
            return {};
        return rack.getChannelMenuForSnapshot (juce::jlimit (0, (int) song.channels.size() - 1, engine.getSelectedChannel()));
    }
    if (id == "Mixer insert")
        return mixer.getStripsForSnapshot().buildMenu (juce::jmin (1, (int) song.mixer.size() - 1));
    if (id == "Piano Roll")
        return pianoRoll.moreMenuForSnapshot();
    return {};
}
} // namespace lynx
