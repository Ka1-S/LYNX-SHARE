// Round 191u (0.1.35, the discoverability package; study /mnt/e/lynx-work/ux036_191r/PROPOSAL.md § a, § b): the main
// window's side of core/FeatureMap.h. A feature's "Try it", the command palette's plugin / guide / help / layout rows
// (built on the palette's first open and kept until the layout, the plugin list or the language changes), Help › What LYNX
// can do... and the "New in <version>" card.

#include "ui/MainComponent.h"

#include "core/ActionSearch.h"
#include "core/Discover.h"
#include "core/FeatureMap.h"
#include "core/UpdateCheck.h"
#include "engine/PluginHost.h"
#include "platform/Paths.h"
#include "ui/ActionSearch.h"
#include "ui/HowTo.h"
#include "ui/I18n.h"
#include "ui/Notices.h"
#include "ui/OpenLink.h"
#include "ui/QuickPick.h"
#include "ui/SettingsDialog.h"
#include "ui/SimpleWorkflow.h"
#include "ui/StartPage.h"
#include "engine/SafeWrite.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#include "ui/ToolsGuide.h"

namespace lynx
{
namespace
{
juce::String str (const std::string& s) { return lynx::utf8text::toJuce (s); }

// The "New in <version>" card (§ b, surface 4): each entry with its line and Try it, then the release notes
class WhatsNewCard final : public juce::Component
{
public:
    WhatsNewCard (const juce::String& version, std::vector<const featuremap::Feature*> list, std::function<void (const std::string&)> tryIt,
                  std::function<void()> notes)
        : entries (std::move (list)), heading (tr ("New in {0}", { version }))
    {
        setComponentID ("whatsNew.card");
        for (const auto* f : entries)
        {
            auto* b = buttons.add (new juce::TextButton (tr ("Try it")));
            b->setComponentID (juce::String ("whatsNew.try.") + f->id);
            b->setVisible (*f->tryIt != 0);
            b->onClick = [tryIt, text = std::string (f->tryIt)] {
                if (tryIt)
                    tryIt (text);
            };
            addChildComponent (b);
        }
        notesButton.setButtonText (tr ("Full release notes"));
        notesButton.setComponentID ("whatsNew.notes");
        notesButton.onClick = std::move (notes);
        addAndMakeVisible (notesButton);
        setSize (cardWidth, headerHeight + juce::jmax (1, (int) entries.size()) * rowHeight + footerHeight);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        auto r = getLocalBounds().reduced (pad, 0);
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::title, true));
        g.drawText (heading, r.removeFromTop (headerHeight), juce::Justification::centredLeft, true);
        if (entries.empty())
        {
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (tr ("Nothing is listed for this version yet: the release notes have every change."), r.removeFromTop (rowHeight),
                              juce::Justification::centredLeft, 2);
            return;
        }
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto* f = entries[(std::size_t) i];
            auto row = r.removeFromTop (rowHeight).reduced (0, 6);
            if (i > 0)
            {
                g.setColour (theme::colour::border);
                g.drawHorizontalLine (row.getY() - 6, (float) row.getX(), (float) row.getRight());
            }
            row.removeFromRight (buttonWidth + 12);
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body, true));
            g.drawText (tr (f->title), row.removeFromTop (20), juce::Justification::centredLeft, true);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (tr (f->line), row, juce::Justification::topLeft, 2);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (pad, 0);
        r.removeFromTop (headerHeight);
        for (int i = 0; i < buttons.size(); ++i)
        {
            const auto row = r.removeFromTop (rowHeight);
            buttons[i]->setBounds (row.withTrimmedLeft (row.getWidth() - buttonWidth).withSizeKeepingCentre (buttonWidth, 26));
        }
        const auto footer = getLocalBounds().removeFromBottom (footerHeight).reduced (pad, 10);
        const auto w = juce::jmin (footer.getWidth(), notesButton.getBestWidthForHeight (28) + 24);
        notesButton.setBounds (footer.withTrimmedLeft (footer.getWidth() - w));
    }

    int rows() const noexcept { return (int) entries.size(); }

private:
    static constexpr int cardWidth = 560, pad = 18, headerHeight = 48, rowHeight = 64, footerHeight = 52, buttonWidth = 84;
    std::vector<const featuremap::Feature*> entries;
    juce::String heading;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::TextButton notesButton;
};

SettingsPage settingsPageOf (const std::string& id)
{
    if (id == "extras")
        return SettingsPage::extras;
    if (id == "audio")
        return SettingsPage::audio;
    if (id == "midi")
        return SettingsPage::midi;
    return SettingsPage::general;
}
} // namespace

// --- Try it ---------------------------------------------------------------------------------------------------------------
bool MainComponent::runTryIt (const std::string& text)
{
    const auto t = featuremap::parseTryIt (text);
    if (t.kind.empty())
        return false;
    platform::testModeLog ("try it: " + str (text));
    if (t.kind == "action")
        return runAction (t.value);
    if (t.kind == "panel" || t.kind == "window")
    {
        openGuideTarget (t.kind + ":" + t.value);
        return true;
    }
    if (t.kind == "guide")
        return getToolsGuide().showMe (t.value);
    if (t.kind == "settings")
    {
        openSettings ((int) settingsPageOf (t.value));
        return true;
    }
    if (t.kind == "barMenu")
    {
        const auto index = getMenuBarNames().indexOf (tr (t.value.c_str()));
        if (index < 0)
            return false;
        if (menuBar.isShowing())
            menuBar.showMenu (index);
        else // (the macOS bar: the menu at the mouse)
            getMenuForIndex (index, {}).showMenuAsync (juce::PopupMenu::Options().withMousePosition());
        return true;
    }
    if (t.kind == "palette")
    {
        showActionSearch();
        if (actionSearch != nullptr)
            actionSearch->setQueryAndSelectForCheck (str (t.value), 0);
        return true;
    }
    if (t.kind == "addPlugin" || t.kind == "addEffect")
        return addBuiltinPlugin (t.value, t.kind == "addPlugin");
    if (t.kind == "workLike")
    {
        workLikeMenu().showMenuAsync (juce::PopupMenu::Options().withMousePosition());
        return true;
    }
    if (t.kind == "web")
    {
        lynx::openWebLink (howto::siteUrl (str (t.value)));
        return true;
    }
    return false;
}

// A built-in instrument (by its English name) as this layout adds one: a Channel rack channel, or a track in the Simple
// layout; an effect into the selected insert's first empty slot
bool MainComponent::addBuiltinPlugin (const std::string& english, bool instrument)
{
    if (instrument)
    {
        for (auto& e : quickpick::generatorEntries (engine))
            if (e.available && e.key == "lynx:gen:" + english)
                if (auto c = e.make())
                {
                    engine.getPluginHost().notePluginPicked (e.key);
                    addInstrumentFromPalette (std::move (*c));
                    return true;
                }
        return false;
    }
    for (auto& e : quickpick::effectEntries (engine))
        if (e.available && e.key == "lynx:fx:" + english)
            if (auto fx = e.make())
            {
                engine.getPluginHost().notePluginPicked (e.key);
                return addEffectFromPalette (std::move (*fx), str (english));
            }
    return false;
}

void MainComponent::addInstrumentFromPalette (ChannelDef c)
{
    if (layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr)
    {
        simpleWorkflow->addInstrumentTrack (std::move (c));
        return;
    }
    showPanel (Panel::channelRack);
    rack.addGeneratorChannel (std::move (c));
}

bool MainComponent::addEffectFromPalette (EffectSlot fx, const juce::String& name)
{
    if (layoutStyle != layoutstyle::Style::simple)
        showPanel (Panel::mixer);
    const auto track = mixer.getSelectedTrack();
    const auto slot = mixer.addEffectToSelectedTrack (std::move (fx));
    if (slot == EffectsPanel::cancelledAdd)
        return true; // (round 192a: the user's own Cancel says enough)
    if (slot < 0)
    {
        ui::postHint ({ tr ("This insert has no free slot: delete an effect or pick another insert first.") }, 4000);
        return false;
    }
    ui::postHint ({ tr ("{0} added to insert {1}", { name, track == 0 ? tr ("Master") : juce::String (track) }) }, 3000);
    return true;
}

// --- the palette's rows ----------------------------------------------------------------------------------------------------
void MainComponent::addDiscoverPaletteItems (std::vector<PaletteItem>& items)
{
    auto& host = engine.getPluginHost();
    const auto stamp = juce::String ((int) layoutStyle) + "/" + juce::String (host.getKnownPlugins().getNumTypes()) + "/" + i18n::current()
                       + "/" + juce::String ((int) discover::lynxCategory) + "/" + juce::String ((int) trackerview::shown); // (#486: the guides' rows)
    if (stamp != discoverPaletteStamp || discoverPaletteCache.empty())
    {
        discoverPaletteStamp = stamp;
        discoverPaletteCache.clear();
        const juce::Component::SafePointer<MainComponent> safe (this);
        auto& out = discoverPaletteCache;
        // layouts (Enter switches, as View › Layout does)
        for (const auto style : { layoutstyle::Style::pattern, layoutstyle::Style::clipLaunch, layoutstyle::Style::simple })
        {
            PaletteItem p;
            p.entry.kind = actionsearch::Kind::layout;
            p.entry.id = std::string ("layout:") + layoutstyle::id (style);
            p.entry.text = tr ("Layout: {0}", { tr (discover::layoutMenuName (style)) }).toStdString();
            p.entry.english = std::string ("Layout: ") + discover::layoutMenuName (style);
            p.entry.where = (tr ("View") + " > " + tr ("Layout: {0}", { tr (discover::layoutShortName (layoutStyle)) })).toStdString();
            p.entry.also = "switch layout workflow style";
            p.run = [safe, style] {
                if (safe == nullptr)
                    return false;
                safe->setLayoutStyle (style);
                safe->saveUiSettings();
                return true;
            };
            out.push_back (std::move (p));
        }
        // the built-in instruments and effects (Enter adds one as this layout does)
        const auto addRow = [&out, safe] (const std::string& key, const juce::String& label, bool instrument) {
            const auto english = quickpick::builtinName (key);
            PaletteItem p;
            p.entry.kind = actionsearch::Kind::plugin;
            p.entry.id = "plugin:" + key;
            // (the verb first: the context menus' rows for the same plugin say Insert / Replace, round 191u review)
            p.entry.text = tr ("Add {0}", { label }).toStdString();
            p.entry.english = "Add " + english;
            p.entry.name = english;
            p.entry.where = (instrument ? tr ("Instruments") : tr ("Effects")).toStdString();
            p.entry.also = std::string (instrument ? "instrument add" : "effect add") + (featuremap::isOwnPlugin (english) ? " lynx share own" : "");
            p.run = [safe, english, instrument] { return safe != nullptr && safe->addBuiltinPlugin (english, instrument); };
            out.push_back (std::move (p));
        };
        for (const auto& e : quickpick::generatorEntries (engine))
            if (e.available && e.folder != 3 && e.key.rfind ("lynx:gen:", 0) == 0 && ! host.isHidden (e.key))
                addRow (e.key, quickpick::shownName (engine, e.key, e.label), true);
        for (const auto& e : quickpick::effectEntries (engine))
            if (e.available && e.folder != 3 && e.key.rfind ("lynx:fx:", 0) == 0 && ! host.isHidden (e.key))
                addRow (e.key, quickpick::shownName (engine, e.key, e.label), false);
        // the installed plugins
        for (const auto& type : host.getKnownPlugins().getTypes())
        {
            PluginRef ref;
            ref.id = type.createIdentifierString().toStdString();
            ref.name = type.name.toStdString();
            if (host.isHidden (ref.id))
                continue;
            PaletteItem p;
            p.entry.kind = actionsearch::Kind::plugin;
            p.entry.id = "plugin:" + ref.id;
            p.entry.text = tr ("Add {0}", { str (ref.name) }).toStdString();
            p.entry.english = "Add " + ref.name;
            p.entry.name = ref.name;
            p.entry.where = ((type.isInstrument ? tr ("Instruments") : tr ("Effects")) + " > " + type.manufacturerName + " (" + type.pluginFormatName + ")").toStdString();
            p.entry.also = type.isInstrument ? "instrument add" : "effect add";
            p.run = [safe, ref, instrument = type.isInstrument] {
                if (safe == nullptr)
                    return false;
                if (instrument)
                {
                    ChannelDef c;
                    c.name = ref.name;
                    c.instrument = InstrumentKind::plugin;
                    c.plugin = ref;
                    safe->engine.getPluginHost().notePluginPicked (ref.id);
                    safe->addInstrumentFromPalette (std::move (c));
                    return true;
                }
                EffectSlot slot;
                slot.kind = EffectKind::plugin;
                slot.plugin = ref;
                safe->engine.getPluginHost().notePluginPicked (ref.id);
                return safe->addEffectFromPalette (std::move (slot), str (ref.name));
            };
            out.push_back (std::move (p));
        }
        // the Tools guide's rows (LYNX's own features first; the plugins are the plugin rows above). After the plugin rows: a
        // tie in rank keeps the list's order, so "lynx tune" lists Add LYNX Tune before the feature's own row (round 191u review)
        for (const auto& r : getToolsGuide().rows (false))
        {
            PaletteItem p;
            p.entry.kind = actionsearch::Kind::guide;
            p.entry.id = "guide:" + r.id;
            p.entry.text = r.name;
            p.entry.english = r.english;
            p.entry.where = (tr ("Tools guide") + " > " + tr (toolsguide::groupName (r.group))).toStdString();
            p.entry.also = r.whatEnglish + (r.keywords.empty() ? std::string() : " " + r.keywords);
            p.run = [safe, id = r.id] { return safe != nullptr && safe->getToolsGuide().showMe (id); };
            out.push_back (std::move (p));
        }
        for (auto& i : out) // (other apps' words once, here; the rows above are only copied at each opening)
            if (const auto more = actionsearch::synonymsFor (i.entry.name.empty() ? i.entry.english : i.entry.name); ! more.empty())
                i.entry.also += (i.entry.also.empty() ? "" : " ") + more;
    }
    // Help's How-to cards and web pages are help rows (the same items, tagged as help); every row gets other apps' words
    for (auto& i : items)
    {
        if (i.entry.kind == actionsearch::Kind::menu
            && (i.entry.id.rfind ("menu:Help > How to use...", 0) == 0 || i.entry.id.rfind ("menu:Help > Tutorials", 0) == 0
                || i.entry.id.rfind ("menu:Help > Manual", 0) == 0 || i.entry.id.rfind ("menu:Help > FAQ", 0) == 0
                || i.entry.id.rfind ("menu:Help > What's new", 0) == 0 || i.entry.id.rfind ("menu:Help > What LYNX can do", 0) == 0))
            i.entry.kind = actionsearch::Kind::help;
        const auto more = actionsearch::synonymsFor (i.entry.english);
        if (! more.empty())
            i.entry.also += (i.entry.also.empty() ? "" : " ") + more;
    }
    items.insert (items.end(), discoverPaletteCache.begin(), discoverPaletteCache.end());
}

// --- the start page's "Did you know" strip (§ b, surface 3) ---------------------------------------------------------------
namespace
{
juce::File didYouKnowFile() { return platform::settingsFile ("did-you-know.txt"); }
featuremap::CardState loadCardState() { return featuremap::parseCardState (safewrite::loadTextLatest (didYouKnowFile()).toStdString()); }
void saveCardState (const featuremap::CardState& s) { safewrite::saveSetting (didYouKnowFile(), str (featuremap::cardStateText (s))); }
} // namespace

unsigned MainComponent::featureLayoutBit() const
{
    return layoutStyle == layoutstyle::Style::simple ? (unsigned) featuremap::simple
         : layoutStyle == layoutstyle::Style::clipLaunch ? (unsigned) featuremap::clipLaunch : (unsigned) featuremap::pattern;
}

void MainComponent::addStartPageSuggestions (startpageui::Host& host)
{
    host.suggestionsShown = discover::startSuggestions;
    if (! host.suggestionsShown)
        return;
    auto state = loadCardState();
    host.suggestionsOn = state.show;
    host.setSuggestionsOn = [] (bool on) {
        auto s = loadCardState();
        s.show = on;
        saveCardState (s);
    };
    host.closeSuggestion = [] (const juce::String& id) {
        auto s = loadCardState();
        featuremap::close (s, id.toStdString());
        saveCardState (s);
    };
    if (! state.show)
        return;
    // four picked: the fourth steps in when one is closed with ×
    const auto picked = featuremap::pickCards (state, featureLayoutBit(), 4);
    for (const auto* f : picked)
        host.suggestions.push_back ({ f->id, tr (f->title), tr (f->line), *f->tryIt != 0 });
    // the three shown now go to the end of the rotation (the next start shows the next ones)
    featuremap::noteShown (state, std::vector<const featuremap::Feature*> (picked.begin(), picked.begin() + (std::ptrdiff_t) juce::jmin<std::size_t> (3, picked.size())));
    saveCardState (state);
}

// --- round 191u (round 3, item c4): "Coming from Ableton Live?" -----------------------------------------------------------
namespace
{
std::int64_t daysSinceEpoch() { return juce::Time::currentTimeMillis() / (1000LL * 60 * 60 * 24); }
} // namespace

bool MainComponent::tipsBusy() const
{
    return engine.getTransport().playing.load() || engine.isRecording() || setupOverlay != nullptr
           || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0;
}

void MainComponent::noteLiveSignal (bool strong)
{
    if (layoutStyle == layoutstyle::Style::clipLaunch)
        return;
    if (strong || ++liveKeyPresses == onboarding::liveKeyPresses)
        maybeSuggestLayout();
}

bool MainComponent::maybeSuggestLayout()
{
    const auto today = todayOverrideForCheck >= 0 ? todayOverrideForCheck : daysSinceEpoch();
    if (! discover::layoutSuggest || ! onboardingOn || layoutStyle == layoutstyle::Style::clipLaunch || ! onboarding::canSuggestLayout (onboard, today, tipsBusy()))
        return false;
    onboarding::layoutSuggested (onboard, today);
    saveOnboarding();
    const juce::Component::SafePointer<MainComponent> safe (this);
    ui::Notice n;
    n.id = "tips.layoutSuggest";
    n.text = tr ("Coming from Ableton Live?");
    n.detail = tr ("The Clip-launch layout has a clip grid with scenes and Live's keys.");
    n.actionText = tr ("Switch to Clip-launch");
    n.action = [safe] {
        if (safe == nullptr)
            return;
        safe->setLayoutStyle (layoutstyle::Style::clipLaunch);
        safe->saveUiSettings();
    };
    n.secondText = tr ("Don't suggest again");
    n.second = [safe] {
        if (safe == nullptr)
            return;
        safe->onboard.layoutSuggestOff = true;
        safe->saveOnboarding();
    };
    n.holdMs = 15000;
    ui::notify (std::move (n));
    return true;
}

// --- round 191u (round 3, item f1): "Did you know" tips ----------------------------------------------------------------------
void MainComponent::noteTipSignal (const std::string& signal)
{
    if (! discover::didYouKnow)
        return;
    if (const auto* f = featuremap::tipFor (signal, ++tipSignalCounts[signal]))
    {
        pendingTip = f->id; // (the newest wins; tipTick shows it when it may)
        tipTick();
    }
}

void MainComponent::tipTick()
{
    if (! pendingTip.empty() && maybeShowTip (pendingTip))
        pendingTip.clear();
}

bool MainComponent::maybeShowTip (const std::string& featureId)
{
    const auto* f = featuremap::find (featureId);
    if (f == nullptr || ! discover::didYouKnow || ! onboardingOn || onboard.tipsOff || onboard.hintsOff)
    {
        pendingTip.clear(); // (never: nothing to wait for)
        return false;
    }
    auto state = loadCardState();
    const auto seconds = secondsSinceStartOverrideForCheck >= 0.0 ? secondsSinceStartOverrideForCheck
                                                                  : (juce::Time::getMillisecondCounterHiRes() - tipSessionStartMs) / 1000.0;
    if (std::find (state.tipped.begin(), state.tipped.end(), f->id) != state.tipped.end() || didYouKnowShown)
    {
        pendingTip.clear();
        return false;
    }
    if (! featuremap::canTip (state, *f, didYouKnowShown, seconds, tipsBusy()))
        return false; // (not yet: it waits)
    didYouKnowShown = true;
    state.tipped.push_back (f->id);
    saveCardState (state);
    const juce::Component::SafePointer<MainComponent> safe (this);
    ui::Notice n;
    n.id = "tips.didYouKnow";
    n.text = tr ("Did you know: {0}", { tr (f->title) });
    n.detail = tr (f->line);
    if (*f->tryIt != 0)
    {
        n.actionText = tr ("Try it");
        n.action = [safe, tryIt = std::string (f->tryIt)] {
            if (safe != nullptr)
                safe->runTryIt (tryIt);
        };
    }
    n.secondText = tr ("No more tips");
    n.second = [safe] {
        if (safe == nullptr)
            return;
        onboarding::TipGate::noMoreTips (safe->onboard);
        safe->saveOnboarding();
    };
    n.holdMs = 15000;
    ui::notify (std::move (n));
    return true;
}

// --- Help › What LYNX can do... and the "New in" card ---------------------------------------------------------------------
void MainComponent::showWhatLynxCanDo() { getToolsGuide().showWindowOn ((int) toolsguide::Group::lynxOwn); }

juce::Component* MainComponent::showWhatsNewCard (const juce::String& runningOverride, const juce::String& lastSeenOverride)
{
    const juce::String running = runningOverride.isNotEmpty() ? runningOverride : juce::String (JUCE_APPLICATION_VERSION_STRING);
    auto entries = featuremap::newSince (lastSeenOverride.toStdString(), running.toStdString());
    const juce::Component::SafePointer<MainComponent> safe (this);
    auto card = std::make_unique<WhatsNewCard> (
        running, std::move (entries),
        [safe] (const std::string& tryIt) {
            if (safe == nullptr)
                return;
            if (auto* w = findToolWindow ("whatsNew"))
                if (auto* c = w->getContentComponent())
                    closeToolWindowOf (*c);
            safe->runTryIt (tryIt);
        },
        [] { lynx::openWebLink (howto::siteUrl ("updates/") + "#" + juce::String (lynx::update::releaseTag (JUCE_APPLICATION_VERSION_STRING, LYNX_RELEASE_STAGE))); });
    auto* shown = card.get();
    if (auto* w = findToolWindow ("whatsNew"))
        if (auto* c = w->getContentComponent())
            closeToolWindowOf (*c);
    openToolWindow (std::move (card), tr ("What's new"), "whatsNew", true);
    return shown;
}
} // namespace lynx
