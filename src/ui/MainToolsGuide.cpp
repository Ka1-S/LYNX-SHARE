// Round 190vg: the main window's side of the Tools guide (core/ToolsGuide.h, ui/ToolsGuide.h): where its windows are, how
// they open, the keys from the key map, the How to use... cards, and the built-in instruments and effects from the plugin
// menus' own lists with the site catalogue's words (core/ToolsGuideCatalog.h). Part of MainComponent.

#include "ui/MainComponent.h"

#include <map>
#include <set>

#include "core/FeatureMap.h" // (round 191u: the LYNX mark on own plugins)
#include "core/PluginHelp.h"
#include "core/ToolsGuideCatalog.h"
#include "core/Workspace.h"
#include "ui/AutomationUi.h" // (round 191u: openModulators)
#include "ui/HowTo.h"
#include "ui/I18n.h"
#include "ui/NewProjectDialog.h"
#include "ui/PluginMonitorWindow.h"
#include "ui/QuickPick.h"
#include "ui/ToolsGuide.h"

namespace lynx
{
namespace
{
// "lynx:gen:3x Osc" -> "3x Osc"
std::string pluginName (const std::string& key)
{
    const auto colon = key.rfind (':');
    return colon == std::string::npos ? key : key.substr (colon + 1);
}

const toolsguide::catalog::Plugin* catalogEntry (const std::string& id)
{
    static const auto byId = [] {
        std::map<std::string, const toolsguide::catalog::Plugin*> m;
        for (const auto& p : toolsguide::catalog::plugins)
            m.emplace (p.id, &p);
        return m;
    }();
    const auto it = byId.find (id);
    return it == byId.end() ? nullptr : it->second;
}

const char* categoryName (const char* id)
{
    for (const auto& c : toolsguide::catalog::categories)
        if (std::string (c.id) == id)
            return c.name;
    return "";
}
} // namespace

toolsguide::Guide& MainComponent::getToolsGuide()
{
    if (toolsGuide != nullptr)
        return *toolsGuide;
    toolsguide::Host host;
    host.window = [this]() -> juce::Component* { return this; };
    host.layout = [this] { return layoutStyle; };
    host.panel = [this] (const std::string& name) -> juce::Component* {
        if (name == "playlist") return &playlist;
        if (name == "channelRack") return &rack;
        if (name == "pianoRoll") return &pianoRoll;
        if (name == "mixer") return &mixer;
        if (name == "browser") return &browser;
        if (name == "clipGrid") return clipGridView.get();
        if (name == "detail") return detailView.get();
        if (name == "hintBar") return &hintBar;
        if (name == "toolbarOverflow") return &overflowButton;
        if (name == "shortcuts") return helpWindow != nullptr ? helpWindow->getContentComponent() : nullptr;
        return nullptr;
    };
    host.open = [this] (const std::string& what) { openGuideTarget (what); };
    host.tryIt = [this] (const std::string& what) { runTryIt (what); }; // (round 191u: the "LYNX's own" rows)
    host.keys = [this] (const std::string& action) { return shortcutText (action.c_str()).trim(); };
    host.howto = [this] (int w) { howto::show ((howto::Window) w, guideAnchor ((howto::Window) w)); };
    host.pluginRows = [this] {
        using toolsguide::Group;
        std::vector<toolsguide::Row> out;
        const auto simple = layoutStyle == layoutstyle::Style::simple;
        const auto clip = layoutStyle == layoutstyle::Style::clipLaunch;
        // where each kind is added: the Plugin picker (Pattern: else the Channel rack's +; Clip-launch: else the Browser),
        // Simple's Add track; effects in the Mixer's slots, Simple's track dock
        const std::string genTarget = simple ? "id:simple.addTrack" : clip ? "tip:Plugin picker|panel:browser" : "tip:Plugin picker|panel:channelRack";
        const std::string genOpen = simple ? "" : clip ? "panel:browser" : "panel:channelRack";
        const std::string fxTarget = simple ? "id:simple.dock.addEffect|id:simple.dock.effects|id:simple.dock|id:simple.addTrack" : "id:mixer.slots|panel:mixer";
        const std::string fxOpen = simple ? "" : "panel:mixer";
        std::set<std::string> ids;
        const auto add = [&] (const std::string& key, const juce::String& label, const juce::String& detail, bool generator) {
            const auto english = pluginName (key);
            const auto slug = pluginhelp::slug (english);
            const auto page = std::string (generator ? "gen-" : "fx-") + slug;
            auto id = std::string (generator ? "gen." : "fx.") + slug;
            if (slug.empty() || ! ids.insert (id).second)
                return; // (one row per plugin)
            toolsguide::Row r;
            r.id = id;
            r.group = generator ? Group::instruments : Group::effects;
            r.name = tr (label).toStdString();
            r.english = english;
            r.own = featuremap::isOwnPlugin (english); // (round 191u: the LYNX mark)
            if (const auto* c = catalogEntry (page))
            {
                r.what = tr (c->what).toStdString();
                r.whatEnglish = c->what;
                r.category = tr (categoryName (c->category)).toStdString();
                r.categoryId = c->category;
            }
            else
            {
                const auto plain = generator ? "A built-in instrument." : "A built-in effect.";
                r.what = (generator ? tr ("A built-in instrument.") : tr ("A built-in effect.")).toStdString();
                if (detail.isNotEmpty() && detail != tr ("built-in"))
                    r.what += " (" + detail.toStdString() + ")";
                r.whatEnglish = plain;
            }
            r.open = generator ? genOpen : fxOpen;
            r.target = generator ? genTarget : fxTarget;
            r.wiki = pluginhelp::pageFor (english, generator);
            out.push_back (std::move (r));
        };
        for (const auto& e : quickpick::generatorEntries (engine))
            if (e.folder != 3 && e.available && e.key.rfind ("lynx:gen:", 0) == 0)
                add (e.key, e.label, e.detail, true);
        for (const auto& e : quickpick::effectEntries (engine))
            if (e.folder != 3 && e.available && e.key.rfind ("lynx:fx:", 0) == 0)
                add (e.key, e.label, e.detail, false);
        return out;
    };
    toolsGuide = std::make_unique<toolsguide::Guide> (std::move (host), persistent);
    return *toolsGuide;
}

// The Tools guide's openers ("panel:<id>", "action:<key-map id>", "window:<key>"; round 191u: a member, so the
// FeatureMap's Try it opens the same way)
void MainComponent::openGuideTarget (const std::string& what)
{
    if (what.rfind ("panel:", 0) == 0)
    {
        if (const auto p = workspace::panelFromId (what.substr (6)))
            showPanel (*p);
        // round 190y0: the Clip-launch layout's new song opens in Live's Session view, where the Arrangement (the
        // Playlist) is out of sight: showing one of the two views switches to it, as Live's Tab does
        if (layoutStyle == layoutstyle::Style::clipLaunch && clipGridView != nullptr)
        {
            if (what == "panel:playlist" && shownGridView == PlaylistArea::GridView::grid)
                setClipGridView (PlaylistArea::GridView::song);
            else if (what == "panel:clipGrid")
            {
                showPanel (Panel::playlist); // (the grid lives in the Playlist panel)
                if (shownGridView == PlaylistArea::GridView::song)
                    setClipGridView (PlaylistArea::GridView::grid);
            }
        }
    }
    else if (what.rfind ("action:", 0) == 0)
        runAction (what.substr (7));
    // round 190yn (190xj's window rows): the tool windows with no key of their own open as their menu items open them
    else if (what == "window:lyrics")
        showLyrics (false); // (View › Lyrics: docked beside the Playlist)
    else if (what == "window:customize")
        showCustomize (0);
    else if (what == "window:plugin-manager")
        showPluginManager();
    else if (what == "window:plugin-monitor")
        showPluginMonitor (engine);
    else if (what == "window:modulators") // (round 191u: FeatureMap's Try it; Tools › Modulators...)
        openModulators (engine);
    else if (what == "window:referenceMatch") // (round 191u: View › Rare windows › Reference match...)
        showReferenceMatch();
    else if (what == "window:new-project")
        // (the window only: the project is replaced when its Create is clicked, after the usual "save changes?")
        showNewProjectDialog ([safe = juce::Component::SafePointer<MainComponent> (this)] (Song song, juce::File file) {
            if (safe != nullptr)
                safe->confirmDiscard ([safe, song = std::move (song), file, offered = takeOfferedProjectFolder()]() mutable {
                    if (safe != nullptr)
                        safe->startNewProject (std::move (song), file, offered);
                });
        });
}

void MainComponent::showToolsGuide() { getToolsGuide().showWindow(); }

void MainComponent::startToolsTour() { getToolsGuide().startTour(); }

void MainComponent::offerToolsTour()
{
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    juce::MessageManager::callAsync ([safe] { // (after the layout the welcome card's answer switched to is laid out)
        if (safe != nullptr && safe->isShowing())
            safe->getToolsGuide().offerTour();
    });
}
} // namespace lynx
