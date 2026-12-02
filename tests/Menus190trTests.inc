// Round 190tr (0.1.33): #300's menu editor (core/MenuCustom.h: the filter over a built menu, the saved text) and #349's
// defaults for clip fades and crossfades (core/FadeDefaults.h: every switch off = today's clips; the split, imported and
// recorded fades). The app's side is in --selftest (round190tr) and --round190trtest.

#include "core/FadeDefaults.h"
#include "core/MenuCustom.h"

namespace
{
std::vector<lynx::menucustom::Live> live190tr (std::initializer_list<const char*> keys)
{
    std::vector<lynx::menucustom::Live> out;
    for (const auto* k : keys)
    {
        lynx::menucustom::Live l;
        l.key = k;
        l.separator = lynx::menucustom::isSeparator (k);
        l.header = lynx::menucustom::isHeader (k);
        out.push_back (l);
    }
    return out;
}
std::string keys190tr (const std::vector<lynx::menucustom::Placed>& rows)
{
    std::string s;
    for (const auto& r : rows)
        s += (s.empty() ? "" : ",") + (r.separator ? std::string ("-") : r.key);
    return s;
}
} // namespace

TEST (menus190tr_untouched_menu_is_as_built)
{
    using namespace lynx::menucustom;
    const auto live = live190tr ({ "New", "Open...", "sep:Open...", "Save", "Save as...", "sep:Save as...", "Exit" });
    CHECK (keys190tr (arrange (live, nullptr)) == "New,Open...,-,Save,Save as...,-,Exit");
    Store s;
    CHECK (s.isEmpty() && s.find ("File") == nullptr && ! s.touches ("File"));
    CHECK (Store::fromString (s.toString()).menus.empty());
}

TEST (menus190tr_hide_colour_move_separators)
{
    using namespace lynx::menucustom;
    const auto live = live190tr ({ "New", "Open...", "sep:Open...", "Save", "Save as...", "sep:Save as...", "Exit" });
    // hidden and coloured, LYNX's order kept
    auto rows = arrangeAll (live, nullptr);
    rows[1].hidden = true;
    rows[3].colour = 2;
    auto m = menuOf (rows);
    CHECK (! m.ordered && m.entries.size() == 2);
    CHECK (keys190tr (arrange (live, &m)) == "New,-,Save,Save as...,-,Exit");
    CHECK (arrange (live, &m)[2].colour == 2);
    // every item of a section hidden: no double separator, none first or last
    rows = arrangeAll (live, nullptr);
    rows[0].hidden = rows[1].hidden = true;
    rows[6].hidden = true;
    m = menuOf (rows);
    CHECK (keys190tr (arrange (live, &m)) == "Save,Save as...");
    // moved: ordered from then on
    rows = arrangeAll (live, nullptr);
    CHECK (moveRow (rows, 4, -4));
    m = menuOf (rows);
    CHECK (m.ordered);
    CHECK (keys190tr (arrange (live, &m)) == "Save as...,Open...,-,Save,New,-,Exit");
    // a separator of the user's, and only those can be removed
    rows = arrangeAll (live, &m);
    const auto at = addSeparator (rows, 0);
    CHECK (at == 1 && isUserSeparator (rows[1].key));
    CHECK (! removeRow (rows, 3) && removeRow (rows, 1) && rows.size() == live.size());
    addSeparator (rows, 0);
    m = menuOf (rows);
    CHECK (keys190tr (arrange (live, &m)) == "Save as...,-,Open...,-,Save,New,-,Exit");
}

TEST (menus190tr_new_items_land_after_the_item_they_follow)
{
    using namespace lynx::menucustom;
    const auto before = live190tr ({ "A", "B", "C" });
    auto rows = arrangeAll (before, nullptr);
    moveRow (rows, 2, -2); // C, A, B
    const auto m = menuOf (rows);
    // a later LYNX (or a recent project) adds X after A and Y first; B is gone
    const auto after = live190tr ({ "Y", "A", "X", "C" });
    CHECK (keys190tr (arrange (after, &m)) == "Y,C,A,X");
}

TEST (menus190tr_headers_with_only_hidden_items_go)
{
    using namespace lynx::menucustom;
    const auto live = live190tr ({ "head:Macros", "Stop sound", "Cancel recording", "sep:Cancel recording", "head:Clipboard", "Save audio clipboard" });
    auto rows = arrangeAll (live, nullptr);
    rows[1].hidden = rows[2].hidden = true;
    const auto m = menuOf (rows);
    CHECK (keys190tr (arrange (live, &m)) == "head:Clipboard,Save audio clipboard");
}

TEST (menus190tr_saved_text_round_trip_per_menu_and_submenu)
{
    using namespace lynx::menucustom;
    Store s;
    auto& file = s.menus["File"];
    file.entries.push_back ({ "Open...", true, 0 });
    file.entries.push_back ({ "Save", false, 4 });
    auto& sub = s.menus["File > Export"];
    sub.ordered = true;
    sub.entries = { { "MP3 file...", false, 0 }, { "+sep:1", false, 0 }, { "WAV file...", false, 1 } };
    s.menus["Edit"] = {}; // (empty: not saved)
    const auto text = s.toString();
    const auto back = Store::fromString (text);
    CHECK (back.menus.size() == 2 && back.toString() == text);
    CHECK (back.touches ("File") && back.find ("File > Export") != nullptr && back.find ("File > Export")->ordered);
    CHECK (! back.touches ("Edit"));
    // tabs and line breaks in a key never break a line
    Store t;
    t.menus["Piano Roll"].entries.push_back ({ clean ("a\tb\nc"), true, 0 });
    CHECK (Store::fromString (t.toString()).find ("Piano Roll")->entries[0].key == "a b c");
    // reset: the menu and its submenus
    auto r = back;
    r.reset ("File");
    CHECK (r.menus.empty());
    CHECK (Store::fromString ("garbage\nitem\t1\t0\tX\nmenu\tA\t0\nitem\t1\t9\tB\n").find ("A")->entries[0].colour == colourCount - 1);
}

TEST (menus190tr_menu_ids_are_english)
{
    using namespace lynx::menucustom;
    CHECK (mainMenus().size() == 8 && std::string (mainMenus().front()) == "File" && std::string (mainMenus().back()) == "Help");
    CHECK (contextMenus().size() == 6);
    CHECK (colourArgb (0) == 0u && colourArgb (1) != 0u);
}

TEST (fades190tr_defaults_are_today_clips)
{
    using namespace lynx;
    using namespace lynx::fadedefaults;
    const Defaults d;
    CHECK (d.isDefault() && ! d.anyOn() && d.toString().empty() && current().isDefault());
    CHECK (Defaults::fromString ("").isDefault() && Defaults::fromString (d.toString()) == d);
    Clip c;
    c.kind = ClipKind::audio;
    c.length = 8 * ppq;
    auto before = c;
    onImported (c, 120.0);
    onRecorded (c, 120.0);
    CHECK (c.fadeIn == before.fadeIn && c.fadeOut == before.fadeOut && c.flFadeFlags == before.flFadeFlags && c.linearFades == before.linearFades);
    // no scope open: splitClip is round 190sr's
    {
        const SplitScope scope (120.0); // (every switch off: opens nothing)
        CHECK (activeSplit() == nullptr);
        auto left = c;
        const auto right = splitClip (left, 4 * ppq);
        CHECK (left.fadeOut == 0 && right.fadeIn == 0 && left.end() == right.start);
    }
}

TEST (fades190tr_split_imported_recorded)
{
    using namespace lynx;
    using namespace lynx::fadedefaults;
    Clip c;
    c.kind = ClipKind::audio;
    c.start = 0;
    c.length = 8 * ppq;
    Defaults d;
    d.split = true;
    {
        const SplitScope scope (120.0, d);
        auto left = c;
        const auto right = splitClip (left, 4 * ppq);
        CHECK (left.fadeOut == msToTicks (5, 120.0) && right.fadeIn == msToTicks (5, 120.0) && left.end() == right.start);
        CHECK ((left.flFadeFlags & 2u) != 0 && (right.flFadeFlags & 1u) != 0);
    }
    CHECK (activeSplit() == nullptr);
    // a pattern clip is never faded
    {
        const SplitScope scope (120.0, d);
        Clip p;
        p.kind = ClipKind::pattern;
        p.length = 8 * ppq;
        const auto rest = splitClip (p, 4 * ppq);
        CHECK (p.fadeOut == 0 && rest.fadeIn == 0);
    }
    // crossfades: left / right / centred overlap by the crossfade, the audio lines up
    for (const auto where : { SplitCrossfade::left, SplitCrossfade::right, SplitCrossfade::centred })
    {
        Defaults x;
        x.splitCrossfade = where;
        x.crossfadeMs = 100;
        const SplitScope scope (120.0, x);
        auto left = c;
        const auto right = splitClip (left, 4 * ppq);
        const auto len = msToTicks (100, 120.0);
        CHECK (left.end() - right.start == len);
        CHECK (right.offset - left.offset == right.start - left.start);
        CHECK (left.fadeOut == len && right.fadeIn == len);
        CHECK (left.length + right.length == c.length + len);
        if (where == SplitCrossfade::left)
            CHECK (left.end() == 4 * ppq);
        if (where == SplitCrossfade::right)
            CHECK (right.start == 4 * ppq);
    }
    // a crossfade longer than a piece stops at what the pieces have
    {
        Defaults x;
        x.splitCrossfade = SplitCrossfade::left;
        x.crossfadeMs = 1000;
        const SplitScope scope (120.0, x);
        auto left = c;
        const auto right = splitClip (left, 100);
        CHECK (left.end() - right.start < 100 && right.start >= 0 && right.offset >= 0);
    }
    // imported / recorded: the default fade at both ends, at most half the clip, an existing fade kept
    Defaults imp;
    imp.imported = true;
    imp.fadeMs = 50;
    imp.fadeShape = Shape::straight;
    auto a = c;
    a.fadeOut = 7;
    onImported (a, 120.0, imp);
    CHECK (a.fadeIn == msToTicks (50, 120.0) && a.fadeOut == 7 && (a.linearFades & 1) != 0 && (a.flFadeFlags & 1u) != 0);
    auto shortClip = c;
    shortClip.length = 20;
    onImported (shortClip, 120.0, imp);
    CHECK (shortClip.fadeIn == 10 && shortClip.fadeOut == 10);
    Defaults rec;
    rec.recorded = true;
    auto r = c;
    onImported (r, 120.0, rec);
    CHECK (r.fadeIn == 0);
    onRecorded (r, 120.0, rec);
    CHECK (r.fadeIn == msToTicks (5, 120.0) && r.fadeOut == msToTicks (5, 120.0));
}
