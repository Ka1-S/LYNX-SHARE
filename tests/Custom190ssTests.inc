// Round 190ss (0.1.33 block C, the customisation group): the user's toolbar presets (#297), the pinned palette actions
// (#352), the Working time panel (#306), panel widths set by hand (nynsai) and the linked track headers' elements (#300).
// core/ToolbarLayout.h and core/TrackHeaderLayout.h; the app's side is in --selftest (custom190ss) and --custom190ssshot.

#include "core/ExtrasDefaults.h"
#include "core/LynxExtras.h"
#include "core/ToolbarLayout.h"
#include "core/TrackHeaderLayout.h"
#include "core/ViewExtras.h"

TEST (custom190ss_new_panels_hidden_by_default_and_old_lines_get_them_hidden)
{
    using namespace lynx::toolbarlayout;
    const auto d = Layout::makeDefault();
    CHECK (! d.isShown (Group::pinned) && ! d.isShown (Group::worktime));
    CHECK (d.orderToString() == "-link,transport,master,record,snap,windows,-multilink,file,-key,-pinned,chord,-worktime,meters,output");
    // a line saved by 0.1.32 (no pinned / worktime): they arrive hidden at their default places, nothing else moves
    Layout old;
    old.orderFromString ("-link,transport,master,record,snap,windows,-multilink,file,-key,chord,meters,output");
    CHECK (old.orderToString() == d.orderToString());
    CHECK (old.isDefault());
    // and a customised 0.1.32 line keeps its order
    Layout custom;
    custom.orderFromString ("transport,-master,snap,record,file,windows,output,meters");
    CHECK (custom.indexOf (Group::transport) < custom.indexOf (Group::snap) && ! custom.isShown (Group::pinned) && ! custom.isShown (Group::worktime));
    CHECK (rightAligned (Group::worktime) && ! rightAligned (Group::pinned));
    CHECK (std::string (groupId (Group::pinned)) == "pinned" && std::string (groupId (Group::worktime)) == "worktime");
    CHECK (groupOf (Item::pinned) == Group::pinned && groupOf (Item::worktime) == Group::worktime && groupOf (Item::link) == Group::link);
}

TEST (custom190ss_widths_by_hand_resizable_panels_only)
{
    using namespace lynx::toolbarlayout;
    auto l = Layout::makeDefault();
    l.setWidth (Group::snap, 196);
    l.setWidth (Group::record, 300); // (a grid of buttons: never resized)
    l.setWidth (Group::output, 5000);
    l.hintWidth = 410;
    CHECK (l.widthOf (Group::snap) == 196 && l.widthOf (Group::record) == 0 && l.widthOf (Group::output) == maxPanelWidth);
    CHECK (! l.isDefault() && l.hasHandWidths());
    CHECK (widthsToString (l) == "hint:410,snap:196,output:900");
    Layout back = Layout::makeDefault();
    widthsFromString (back, widthsToString (l));
    CHECK (back.widths == l.widths && back.hintWidth == 410);
    widthsFromString (back, "snap:abc,record:200,hint:,output:120,zzz:5");
    CHECK (back.widthOf (Group::output) == 120 && back.widthOf (Group::snap) == 0 && back.widthOf (Group::record) == 0 && back.hintWidth == 0);
    // FL's resizable panels (live check 190ss): hint, position (LYNX: the transport), pattern (the snap and pattern panel), output
    for (auto g : { Group::transport, Group::snap, Group::output })
        CHECK (resizable (g));
    for (auto g : { Group::master, Group::record, Group::windows, Group::file, Group::meters, Group::multilink, Group::link })
        CHECK (! resizable (g));
    // a factory preset puts the widths back; matchingPreset ignores a layout with hand widths
    const auto p = applyPreset (l, Preset::compact);
    CHECK (! p.hasHandWidths() && matchingPreset (p) == (int) Preset::compact);
    CHECK (matchingPreset (l) == presetCount);
}

TEST (custom190ss_pins_text_round_trip_and_escaping)
{
    using namespace lynx::toolbarlayout;
    std::vector<Pin> pins { { "view.mixer", "Mixer", false }, { "menu:File > Export > MP3 file...", "MP3: export, now", true },
                            { "extra:playlist.wheelZones", "Wheel | zones = 100%", false } };
    const auto text = pinsToString (pins);
    CHECK (text.find ('|') == std::string::npos && text.find ('\n') == std::string::npos);
    CHECK (pinsFromString (text) == pins);
    // duplicates and empty ids are dropped
    CHECK (pinsFromString ("view.mixer:Mixer:0,view.mixer:Again:0,:x:0").size() == 1);
    CHECK (pinsFromString ("").empty());
    CHECK (text::unescape ("100%25 %zz %4") == "100% %zz %4"); // (a broken escape stays as it is)
    auto l = Layout::makeDefault();
    l.pins = pins;
    CHECK (l.pinsInRow() && l.indexOfPin ("view.mixer") == 0 && l.indexOfPin ("nope") < 0);
    l.setShown (Group::pinned, true);
    CHECK (! l.pinsInRow()); // (the panel shows them)
    CHECK (l.isDefault() == false); // (the panel shown)
    l.setShown (Group::pinned, false);
    CHECK (l.isDefault()); // (the pins are the user's, not the look: Reset keeps them)
    // a factory preset keeps the pins and the panel's state
    l.setShown (Group::pinned, true);
    const auto m = applyPreset (l, Preset::minimal);
    CHECK (m.pins == pins && m.isShown (Group::pinned));
}

TEST (custom190ss_layout_text_and_user_presets)
{
    using namespace lynx::toolbarlayout;
    auto l = applyPreset (Layout::makeDefault(), Preset::flClassic);
    l.grouped = true;
    l.separators = false;
    l.iconSize = IconSize::large;
    l.uiScale = 150;
    l.setWidth (Group::output, 240);
    l.pins = { { "view.mixer", "Mixer", false } };
    const auto t = toString (l);
    const auto back = fromString (t, 125);
    CHECK (sameLook (back, l) && back.uiScale == 125); // (the Interface size is the screen's: not in a preset)
    CHECK (back.oneRow && back.grouped && ! back.separators && back.iconSize == IconSize::large && back.widthOf (Group::output) == 240);
    CHECK (sameLook (fromString ("junk"), Layout::makeDefault()));
    CHECK (fromString ("v1|transport,windows").isShown (Group::windows)); // (a short line: the rest as a new toolbar)

    std::vector<UserPreset> presets;
    CHECK (savePreset (presets, "Mixing big", l) == 0);
    CHECK (savePreset (presets, "Tracking", Layout::makeDefault()) == 1);
    CHECK (savePreset (presets, "MIXING BIG", Layout::makeDefault()) == 0 && presets.size() == 2); // (same name: replaced in place)
    CHECK (presets[0].name == "MIXING BIG");
    presets[0].layout = l;
    const auto file = presetsToText (presets);
    const auto read = presetsFromText (file + "\n=nameless\nbroken line\nTracking=v1|transport\n", 100);
    CHECK (read.size() == 2 && read[0].name == "MIXING BIG" && sameLook (read[0].layout, l));
    CHECK (matchingUserPreset (read, l) == 0 && matchingUserPreset (read, applyPreset (l, Preset::compact)) < 0);
    auto current = Layout::makeDefault();
    current.uiScale = 175;
    current.visible = false;
    const auto applied = applyUserPreset (current, read[0]);
    CHECK (sameLook (applied, l) && applied.uiScale == 175 && applied.visible);
    // a name with the file's separators
    std::vector<UserPreset> odd { { "a=b\nc|d", Layout::makeDefault() } };
    CHECK (presetsFromText (presetsToText (odd))[0].name == "a=b\nc|d");
}

TEST (custom190ss_track_header_elements_and_room)
{
    using namespace lynx::trackheader;
    Layout l;
    CHECK (l.isDefault() && l.toString().empty() && Layout::fromString ("") == l);
    l.setShown (Element::io, false);
    l.setShown (Element::solo, false);
    l.volumeKnob = true;
    CHECK (l.toString() == "hide=solo,io;volume=knob");
    CHECK (Layout::fromString (l.toString()) == l);
    CHECK (Layout::fromString ("hide=bogus,pan;volume=fader").isShown (Element::mute) && ! Layout::fromString ("hide=bogus,pan").isShown (Element::pan));

    // the linked header's own width (152 px, inserts column 104): the bar as before 0.1.33 (the room left of the pan knob)
    Layout d;
    auto b = body (d, 11, 152 - 9);
    CHECK (b.faderX == 11 && b.faderWidth == 143 - 11 - 26 && b.panX == 11 + b.faderWidth + 6 && b.ioWidth == 0);
    // a header made 300 px wider: the fader stops at 150, the room shows the I/O column
    b = body (d, 11, 443);
    CHECK (b.faderWidth == faderMax && b.ioWidth >= ioMin && b.ioX == b.panX + knob + 10 && b.ioX + b.ioWidth <= 443 - 4);
    // ... unless the extra is off (the cap at the whole room, no I/O): as before
    auto noIo = d;
    noIo.setShown (Element::io, false);
    b = body (noIo, 11, 443, 1 << 20);
    CHECK (b.faderWidth == 443 - 11 - 26 && b.ioWidth == 0);
    // with the knob, the second row holds only the I/O column
    Layout k;
    k.volumeKnob = true;
    b = body (k, 11, 443);
    CHECK (b.faderWidth == 0 && b.panX < 0 && b.ioX == 11 && b.ioWidth == ioMax);
    // no volume: the pan knob first
    Layout nv;
    nv.setShown (Element::volume, false);
    b = body (nv, 11, 143);
    CHECK (b.faderWidth == 0 && b.panX == 17);

    // the I/O rows: input (audio tracks), output, sends; "+N more" when they don't fit
    auto r = ioRows (1, true, 3);
    CHECK (! r.input && r.sends == 0 && r.more);
    r = ioRows (5, true, 2);
    CHECK (r.input && r.sends == 2 && ! r.more);
    r = ioRows (3, false, 5);
    CHECK (! r.input && r.sends == 1 && r.more);
}

TEST (custom190ss_extras_listed_with_their_defaults)
{
    using namespace lynx;
    for (const auto* id : { "toolbar.pinnedActions", "toolbar.workTime", "toolbar.keyboardMiddleClick", "playlist.headerRoom" })
    {
        bool found = false;
        for (const auto& x : extras::items)
            found = found || x.id == id;
        CHECK (found);
    }
    // on: nothing shows until something is pinned; FL does nothing on the middle click; the room of a header made wider by hand
    CHECK (extras::defaultOn ("toolbar.pinnedActions") && toolbarextras::pinnedActions);
    CHECK (extras::defaultOn ("toolbar.keyboardMiddleClick") && toolbarextras::keyboardMiddleClick);
    CHECK (extras::defaultOn ("playlist.headerRoom") && toolbarextras::headerRoom);
    CHECK (! extras::defaultOn ("toolbar.workTime")); // (a panel, hidden: shown from the toolbar menu)
}
