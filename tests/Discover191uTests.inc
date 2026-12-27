// Round 191u (0.1.35, the discoverability package): core/Discover.h, core/FeatureMap.h, the welcome card's plugin-window
// default (core/Onboarding.h detachFor) and the two new LYNX extras.

#include <set>

#include "core/ActionSearch.h"
#include "core/Discover.h"
#include "core/ExtrasDefaults.h"
#include "core/FeatureMap.h"
#include "core/KeyMap.h"
#include "core/Onboarding.h"
#include "core/ToolsGuide.h"

TEST (discover191u_detach_follows_the_choice)
{
    using namespace lynx::onboarding;
    // owner decision O5: Live / Bitwig and Logic / Cubase / Reaper / Pro Tools / Studio One float plugin windows
    CHECK (detachFor (Choice::live) && detachFor (Choice::timeline));
    CHECK (! detachFor (Choice::fl) && ! detachFor (Choice::mobile) && ! detachFor (Choice::newcomer) && ! detachFor (Choice::none));
    CHECK (std::string (next3DetachNote (Choice::live)) == "Plugin windows float. Change it: Settings › General.");
    CHECK (std::string (next3DetachNote (Choice::fl)).empty());
    // Work like ▸: the five choices, FL first
    CHECK (std::size (workLikeOrder) == (std::size_t) choiceCount && workLikeOrder[0] == Choice::fl && workLikeOrder[1] == Choice::live);
    std::set<int> seen;
    for (const auto c : workLikeOrder)
        CHECK (seen.insert ((int) c).second && *workLikeTitle (c) != 0);
}

TEST (discover191u_layout_names)
{
    using namespace lynx;
    using layoutstyle::Style;
    CHECK (std::string (discover::layoutMenuName (Style::pattern)) == "Pattern (FL Studio)");
    CHECK (std::string (discover::layoutMenuName (Style::clipLaunch)) == "Clip-launch (Ableton Live)");
    CHECK (std::string (discover::layoutMenuName (Style::simple)) == "Simple (BandLab)");
    // menus.flExact: 0.1.34's names
    CHECK (std::string (discover::layoutMenuNameFlExact (Style::pattern)) == "Pattern workflow (default)");
    CHECK (std::string (discover::layoutShortName (Style::clipLaunch)) == "Clip-launch");
}

TEST (discover191u_extras)
{
    using namespace lynx;
    CHECK (extras::defaultOn ("plugins.popOutButton") && ! extras::flExactOn ("plugins.popOutButton") && ! extras::gestureDefault ("plugins.popOutButton"));
    CHECK (! extras::defaultOn ("menus.flExact") && extras::flExactOn ("menus.flExact"));
    int listed = 0;
    for (const auto& item : extras::items)
        if (item.id == "plugins.popOutButton" || item.id == "menus.flExact")
        {
            ++listed;
            CHECK (item.note.find ("Its only switch is here.") != std::string_view::npos);
        }
    CHECK (listed == 2);
    // a fresh profile's switches are the defaults
    CHECK (discover::popOutButton && ! discover::menusFlExact);
}

TEST (discover191u_feature_map)
{
    using namespace lynx;
    using namespace lynx::featuremap;
    std::set<std::string> ids;
    int own = 0, news35 = 0;
    for (const auto& f : lynx::featuremap::features())
    {
        CHECK (ids.insert (f.id).second); // ids unique
        CHECK (*f.title != 0 && *f.line != 0);
        const std::string line (f.line);
        CHECK (line.back() == '.' && line.size() <= 110); // one short sentence
        CHECK (std::string (f.title).size() <= 40);
        CHECK (f.value >= 1 && f.value <= 3);
        CHECK (f.layouts != 0 && (f.layouts & ~(unsigned) every) == 0);
        CHECK (*f.since == 0 || versionNumber (f.since) > 0);
        own += f.own ? 1 : 0;
        news35 += std::string (f.since) == "0.1.35" ? 1 : 0;
        // every Try it is a known kind whose target exists
        const std::string text (f.tryIt);
        const auto t = parseTryIt (text);
        CHECK (text.empty() == t.kind.empty());
        if (t.kind == "action")
            CHECK (keys::findAction (t.value) != nullptr);
        else if (t.kind == "guide")
            CHECK (toolsguide::findItem (t.value) != nullptr);
        else if (t.kind == "panel")
            CHECK (t.value == "playlist" || t.value == "channelRack" || t.value == "pianoRoll" || t.value == "mixer" || t.value == "browser"
                   || t.value == "clipGrid");
        else if (t.kind == "settings")
            CHECK (t.value == "general" || t.value == "extras" || t.value == "audio");
        else if (t.kind == "window")
            CHECK (t.value == "customize" || t.value == "referenceMatch" || t.value == "modulators");
        else if (t.kind == "barMenu")
            CHECK (t.value == "File" || t.value == "View" || t.value == "Help");
        else if (t.kind == "addPlugin" || t.kind == "addEffect")
            CHECK (t.value == "Helix" || t.value == "Tetra" || t.value == "LYNX Tune" || t.value == "Facet EQ");
        else if (t.kind == "web")
            CHECK (t.value.rfind ("wiki/", 0) == 0);
    }
    CHECK (own >= 30);
    CHECK (news35 >= 5);
    CHECK (find ("helix") != nullptr && find ("nothing") == nullptr);
    CHECK (parseTryIt ("bogus:x").kind.empty() && parseTryIt ("action:").kind.empty() && parseTryIt ("palette:").kind == "palette");
    CHECK (parseTryIt ("workLike").kind == "workLike");
}

TEST (discover191u_whats_new_versions)
{
    using namespace lynx::featuremap;
    CHECK (versionNumber ("0.1.35") == 1035 && versionNumber ("0.1.35-beta") == 1035 && versionNumber ("v0.1.35") == 1035);
    CHECK (versionNumber ("1.2.3") == 1002003 && versionNumber ("") == -1 && versionNumber ("beta") == -1);
    // an update from 0.1.34 (or older) to 0.1.35: the 0.1.35 entries, best first
    const auto news = newSince ("0.1.34", "0.1.35");
    CHECK (! news.empty());
    for (std::size_t i = 0; i < news.size(); ++i)
    {
        CHECK (std::string (news[i]->since) == "0.1.35");
        if (i > 0)
            CHECK (news[i - 1]->value >= news[i]->value);
    }
    CHECK (newSince ("0.1.33", "0.1.35").size() == news.size()); // (nothing was listed for 0.1.34)
    CHECK (newSince ("", "0.1.35").size() == news.size());        // (no file: this version's)
    CHECK (newSince ("0.1.35", "0.1.35").empty());                // (already shown)
    CHECK (newSince ("0.1.33", "0.1.34").empty());                // (0.1.34 has none: the stale sentence is gone)
    CHECK (newSince ("0.1.35-beta", "0.1.36").empty());           // (nothing newer yet)
}

// ---- round 2 (a1, b1)

TEST (discover191u_round2_extras)
{
    using namespace lynx;
    for (const char* id : { "toolbar.searchField", "menus.lynxCategory", "startPage.suggestions" })
        CHECK (extras::defaultOn (id) && ! extras::flExactOn (id) && ! extras::gestureDefault (id));
    int listed = 0;
    for (const auto& item : extras::items)
        if (item.id == "toolbar.searchField" || item.id == "menus.lynxCategory" || item.id == "startPage.suggestions")
            ++listed;
    CHECK (listed == 3);
    CHECK (discover::searchField && discover::lynxCategory && discover::startSuggestions);
    // FL-exact menus leave the LYNX SHARE groups out too
    discover::menusFlExact = true;
    CHECK (! discover::lynxCategoryShown());
    discover::menusFlExact = false;
    CHECK (discover::lynxCategoryShown());
}

TEST (discover191u_palette_words)
{
    using namespace lynx::actionsearch;
    // other apps' words find LYNX's names (never shown)
    CHECK (synonymsFor ("Clip grid").find ("session") != std::string::npos);
    CHECK (synonymsFor ("Playlist").find ("arrangement") != std::string::npos);
    CHECK (synonymsFor ("Patcher").find ("device view") != std::string::npos && synonymsFor ("Patcher").find ("rack") != std::string::npos);
    CHECK (synonymsFor ("Detached").find ("pop out") != std::string::npos && synonymsFor ("Detached").find ("float") != std::string::npos);
    CHECK (synonymsFor ("LYNX Tune").find ("auto-tune") != std::string::npos);
    CHECK (synonymsFor ("Facet EQ").find ("pro-q") != std::string::npos);
    CHECK (synonymsFor ("Align to a lead vocal...").find ("tighten vocals") != std::string::npos); // (round 192f)
    CHECK (synonymsFor ("Metronome").empty());
    // a row found by its `also` words, after the rows that match by name
    std::vector<Entry> rows (2);
    rows[0].kind = Kind::plugin;
    rows[0].id = "plugin:lynx:fx:LYNX Tune";
    rows[0].text = rows[0].english = "LYNX Tune";
    rows[0].also = synonymsFor ("LYNX Tune");
    rows[1].kind = Kind::menu;
    rows[1].id = "menu:Tools > Auto-tune guide";
    rows[1].text = rows[1].english = "Auto-tune guide";
    const auto found = find (rows, "auto-tune");
    CHECK (found.size() == 2);
    CHECK (find (rows, "melodyne").size() == 1);
}

TEST (discover191u_palette_verb_rows)
{
    using namespace lynx::actionsearch;
    // (round 191u review) the plugin row says what it does ("Add Helix") and still ranks first for the plugin's name; a
    // context menu row that names it ("Replace Kick with Helix") comes after the guide row named after it
    std::vector<Entry> rows (3);
    rows[0].kind = Kind::menu;
    rows[0].text = rows[0].english = "Replace Kick with Helix";
    rows[0].where = "Channel rack > Channel: Kick";
    rows[1].kind = Kind::guide;
    rows[1].text = rows[1].english = "Helix wavetable synth";
    rows[2].kind = Kind::plugin;
    rows[2].text = rows[2].english = "Add Helix";
    rows[2].name = "Helix";
    const auto found = find (rows, "helix");
    CHECK (found.size() == 3 && found[0] == 2 && found[1] == 1 && found[2] == 0);
    const auto prefix = find (rows, "heli"); // (a prefix of the plugin's name ranks as one of the row's text)
    CHECK (prefix.size() == 3 && prefix[0] == 1 && prefix[1] == 2);
}

TEST (discover191u_own_plugins)
{
    using namespace lynx::featuremap;
    CHECK (isOwnPlugin ("Helix") && isOwnPlugin ("Tetra") && isOwnPlugin ("LYNX Model") && isOwnPlugin ("LYNX Tune") && isOwnPlugin ("Facet EQ"));
    CHECK (! isOwnPlugin ("Fruity Parametric EQ 2") && ! isOwnPlugin ("3x Osc") && ! isOwnPlugin (""));
    std::set<std::string> names;
    for (const auto& p : ownPlugins)
        CHECK (names.insert (p.name).second);
}

TEST (discover191u_start_page_cards)
{
    using namespace lynx::featuremap;
    CardState s;
    const auto first = pickCards (s, pattern, 3);
    CHECK (first.size() == 3);
    for (std::size_t i = 1; i < first.size(); ++i)
        CHECK (first[i - 1]->value >= first[i]->value);
    for (const auto* f : first)
        CHECK (f->own && fits (*f, pattern) && *f->tryIt != 0);
    // shown ones go to the back: the next three are others
    noteShown (s, first);
    const auto second = pickCards (s, pattern, 3);
    CHECK (second.size() == 3);
    for (const auto* f : second)
        CHECK (std::find (first.begin(), first.end(), f) == first.end());
    // × closes one for good
    close (s, first[0]->id);
    bool again = false;
    CardState all = s;
    for (int round = 0; round < 20; ++round)
    {
        const auto cards = pickCards (all, pattern, 3);
        for (const auto* f : cards)
            again = again || std::string (f->id) == first[0]->id;
        noteShown (all, cards);
    }
    CHECK (! again);
    // the file round trip (an unknown id is dropped)
    s.show = false;
    const auto back = parseCardState (cardStateText (s) + "seen=nothing-like-this\n");
    CHECK (! back.show && back.seen == s.seen && back.closed == s.closed);
    // the Simple layout's cards fit it
    for (const auto* f : pickCards ({}, simple, 3))
        CHECK (fits (*f, simple));
}

TEST (discover191u_tools_guide_group)
{
    using namespace lynx::toolsguide;
    CHECK (chipOrder[0] == Group::lynxOwn);
    CHECK ((int) std::size (chipOrder) == groupCount);
    std::set<int> groups;
    for (const auto g : chipOrder)
        CHECK (groups.insert ((int) g).second);
    CHECK (std::string (groupName (Group::lynxOwn)) == "LYNX's own");
}

// ---- round 3 (c3, c4, c5, f1)
TEST (discover191u_round3_extras)
{
    using namespace lynx;
    for (const char* id : { "toolbar.layoutSwitch", "tips.layoutSuggest", "tips.didYouKnow" })
        CHECK (extras::defaultOn (id) && ! extras::flExactOn (id) && ! extras::gestureDefault (id));
    CHECK (discover::layoutSwitch && discover::layoutSuggest && discover::didYouKnow);
}

TEST (discover191u_reask_once)
{
    using namespace lynx::onboarding;
    // a profile set up before the card existed, never asked: asked once more
    CHECK (startAction (true, true, false, false) == StartAction::reask);
    // answered (a choice, skip or keep), a fresh profile, a pending card: not
    CHECK (startAction (true, true, false, true) == StartAction::none);
    CHECK (startAction (true, false, false, false) == StartAction::none);
    CHECK (startAction (false, true, true, false) == StartAction::welcomeCard);
    CHECK (startAction (false, false, false) == StartAction::welcomeCard); // (the old three-argument form)
    CHECK (startAction (false, true, false) == StartAction::setupWizard);
    State s;
    keepSetup (s);
    CHECK (s.choice == "keep" && ! s.pending);
    const auto back = parse (serialize (s));
    CHECK (back.choice == "keep" && chosen (back) == Choice::none);
}

TEST (discover191u_layout_suggest)
{
    using namespace lynx::onboarding;
    CHECK (isLiveSignalKey ('B', true, true, false) && isLiveSignalKey ('l', true, true, false) && isLiveSignalKey ('O', true, true, false));
    CHECK (! isLiveSignalKey ('B', true, false, false) && ! isLiveSignalKey ('B', true, true, true) && ! isLiveSignalKey ('\t', false, false, false));
    State s;
    CHECK (canSuggestLayout (s, 100, false) && ! canSuggestLayout (s, 100, true));
    layoutSuggested (s, 100);
    CHECK (! canSuggestLayout (s, 106, false) && canSuggestLayout (s, 107, false));
    layoutSuggested (s, 107);
    CHECK (! canSuggestLayout (s, 500, false)); // (twice ever)
    State off;
    off.layoutSuggestOff = true;
    CHECK (! canSuggestLayout (off, 0, false));
    State tips;
    tips.tipsOff = true;
    CHECK (! canSuggestLayout (tips, 0, false));
    // kept in onboard.txt
    const auto back = parse (serialize (s));
    CHECK (back.layoutSuggests == 2 && back.layoutSuggestDay == 107 && ! back.layoutSuggestOff);
    CHECK (serialize (State {}).find ("layoutSuggest") == std::string::npos); // (nothing written until it showed)
}

TEST (discover191u_did_you_know_tips)
{
    using namespace lynx::featuremap;
    CHECK (tipFor ("addSynth", 2) == nullptr && tipFor ("addSynth", 3) != nullptr && std::string (tipFor ("addSynth", 3)->id) == "helix");
    CHECK (tipFor ("addSynth", 4) == nullptr && tipFor ("nothing", 1) == nullptr);
    for (const auto& t : tipTriggers)
        CHECK (find (t.feature) != nullptr && find (t.feature)->own && t.count >= 1);
    const auto* helix = find ("helix");
    CardState s;
    CHECK (! canTip (s, *helix, false, 599.0, false) && canTip (s, *helix, false, 600.0, false));
    CHECK (! canTip (s, *helix, true, 900.0, false) && ! canTip (s, *helix, false, 900.0, true));
    s.tipped.push_back ("helix");
    CHECK (! canTip (s, *helix, false, 900.0, false));
    const auto back = parseCardState (cardStateText (s));
    CHECK (back.tipped == s.tipped);
}
