// Round 191u (0.1.35, the discoverability package): core/Discover.h, core/FeatureMap.h, the welcome card's plugin-window
// default (core/Onboarding.h detachFor) and the two new LYNX extras.

#include <set>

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
