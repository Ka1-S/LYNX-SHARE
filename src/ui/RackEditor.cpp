#include "core/SampleFiles.h"
#include "engine/SafeText.h"
#include "ui/RackEditor.h"
#include "ui/FlMods.h" // (issue #393: FL's Ctrl role, ⌘ on a Mac, as the texts say)
#include "engine/SafeWrite.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "core/AlsExport.h"
#include "core/AlsImport.h"
#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/LayoutStyle.h"
#include "core/NativeEngines.h"
#include "core/NoteNames.h"
#include "core/Patcher.h"
#include "core/Rack.h"
#include "core/Details190mr.h"
#include "core/Vfx.h"
#include "engine/PluginHost.h"
#include "engine/ProjectFile.h"
#include "engine/SampleLibrary.h"
#include "platform/Paths.h"
#include "ui/BrowserComponent.h"
#include "ui/ControllerKnob.h"
#include "ui/DetailView.h"
#include "ui/FileChoosers.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/LiveLook.h"
#include "ui/MixerComponent.h"
#include "ui/PatcherEditor.h"
#include "ui/PluginPicker.h"
#include "ui/PluginWindow.h"
#include "ui/Theme.h"
#include "core/LynxDrums.h"
#include "ui/ToolWindow.h"
#include "ui/WindowOwner.h"

// Layout from Live 12.4's rack (REA_rodada183c §8 [SHOT] live/ref-live-rack-deviceview.png), drawn in LYNX's style:
// view column | variations | macros (2 rows) | chain list | zone editor | the selected chain's devices.
// A Drum Rack (round 190ec, docs/analise/REA_rodada190ec.md) adds its pad view between the macros and the chain list (the
// 4 × 4 pads and the overview of all 128 at their left, Live's ArePadsVisible / PadScrollPosition [DATA]) and, in the
// chain list, the I-O (Receive, Play, Choke, Audio To), S (a send per return chain) and R (the return chains) sections
// (Live's IsMidiSectionVisible / AreSendsVisible / IsReturnBranchesListVisible [DATA]).

namespace lynx
{
namespace
{
namespace col = theme::colour;

constexpr int viewColumn = 22, variationsWidth = 150, macroWidth = 64, chainListWidth = 236, zoneWidth = 268, deviceWidth = 112, mapListWidth = 330;
constexpr int rowHeight = 18, headerStrip = 22;
// Drum Rack (round 190ec): the pad view (overview strip + 4 × 4 pads). Its chain list (round 190el, Live's columns from
// 190ei shots/live-drumrack-chainlist-zoom.png): Chain · Receive · Play · Choke · Send-a · Send-b … · Vol · Pan ·
// activator · S · Audio To (Receive / Play / Choke / Audio To with I-O on, a send per return chain with S on)
constexpr int padOverviewWidth = 26, padCellMax = 50, padsWidth = 6 + padOverviewWidth + 6 + 4 * padCellMax + 6;
constexpr int drumNameWidth = 92, receiveWidth = 40, playWidth = 36, chokeWidth = 40, sendWidth = 44, audioToWidth = 128;
constexpr int volWidth = 52, panWidth = 30, ledWidth = 18, soloWidth = 18;

juce::String str (const std::string& s) { return lynx::utf8text::toJuce (s); }

// Round 190nc (DL-95): Live 12.4's rack in the Device View with the selected chain's devices inline, and its Macro Map
// overlay, measured in 190my raw/l8.png (Map on, Glue Compressor's Attack picked) and 190mv raw/mm6.png (Map on). Only
// in the Clip-launch layout's Live look (the Device View card; a rack's own window keeps LYNX's devices pane).
//  - a chain device: Live's device chrome as the Device View's cards (17 px #464646 title bar, the 13 px power disc, the
//    name, round wells), its body #363636; devices 2 px apart on #242424 (l8 x 379..381, 676..678), no meters between;
//  - the rack's own title bar spans only its own part (rack x 249..378 title, Glue Compressor's title from x 381);
//  - Map on: the M well #00DA48 in a #111111 rim with a dark M (l8 x 312..324 y 809..821); a "Map" pill under each macro
//    (#1E1E1E in a #111111 rim, #B5B5B5 word, 13 px high, l8 x 274..316 y 889..901); every mappable device parameter
//    on #25693C (37,105,60), a mapped one on #226639 with an "M n" label 21 x 13 at its top right (#464646 in a 1 px
//    #00DA48 rim, #B5B5B5 text, l8 x 516..536 y 919..931); the picked one framed by #919191 corner brackets, 7 px arms,
//    1 px (190my B2); the chain list's volume and pan tinted #00D94B at 31.5 % (mm6 x 474..575 y 863: 36 -> 25,93,48);
//  - the Macro Mappings list in the Browser's place (mm6 / l8 x 9..462 y 88..206): the title band, a 19 px #464646
//    header (Macro ▲ | Path | Name | Min | Max, #757575 1 px separators at 142 / 242 / 342 / 392 / 442), 18 px rows on
//    #363636 with 1 px #242424 lines, the macro cell in its macro's plate colour, Min in a #242424 field and Max in a
//    #007383 field (48 x 13, #111111 rim).
const juce::Colour liveMapWell { 0xff00da48 }, liveMapWellRim { 0xff111111 }, liveMappable { 0xff25693c }, liveMapped { 0xff226639 },
    liveMapBracket { 0xff919191 }, liveMapTint { 0x5000d94b }, liveMinField { 0xff242424 }, liveMaxField { 0xff007383 },
    liveListLine { 0xff757575 };
constexpr int inlineGap = 2, inlineFoldedWidth = 22, inlineAddWidth = 44, inlineEmptyWidth = 200, inlineTitle = 17;
constexpr int inlineKnobColumn = 62, inlineKnobRow = 70, inlineMaxKnobs = 7, inlinePictureWidth = 172;
constexpr int liveMapTitle = 23, liveMapHeader = 19, liveMapPitch = 19;
constexpr int liveMapWidths[] { 142, 100, 100, 50, 50 };

// a device's name turned on its side (a folded device, as the Device View's)
void drawSideways (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area)
{
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) area.getCentreX(), (float) area.getCentreY()));
    const auto turned = juce::Rectangle<int> (area.getHeight(), area.getWidth()).withCentre (area.getCentre());
    g.drawText (text, turned.reduced (4, 0), juce::Justification::centredRight, true);
}

// a chain volume as Live shows it ("-6.0 dB", "-inf dB")
juce::String volumeText (float gain)
{
    if (gain <= 0.0f)
        return "-inf dB";
    return juce::String (20.0f * std::log10 (gain), 1) + " dB";
}

// a chain's colour: its own (ARGB), else LYNX's hue wheel by its place (Live colours its chains [SHOT])
juce::Colour chainColour (const RackChain& c, int index)
{
    return c.colour >= 0 ? juce::Colour ((juce::uint32) c.colour).withAlpha (1.0f) : theme::noteGroupHue (1 + (index * 5) % 15);
}

juce::String keyText (int key) { return juce::String (notenames::keyName (std::clamp (key, 0, 127))); }

juce::String panText (float pan)
{
    const auto p = (int) std::lround (pan * 50.0f);
    return p == 0 ? juce::String ("C") : juce::String (std::abs (p)) + (p < 0 ? "L" : "R");
}

// the name of a device's parameter p (built-in: its info; a running plugin: its own; else "Parameter p + 1")
juce::String parameterName (const PatchNode& node, int p, const std::shared_ptr<Effect>& running)
{
    if (! node.generator && node.effect.kind != EffectKind::plugin && node.effect.kind != EffectKind::patcher)
    {
        const auto& info = effectInfo (node.effect.kind);
        if (p >= 0 && p < (int) info.params.size())
            return info.params[(std::size_t) p].name;
    }
    if (auto* fx = dynamic_cast<PluginEffect*> (running.get()); fx != nullptr && ! fx->hasCrashed())
        if (auto& instance = fx->getInstance(); p >= 0 && p < instance.getParameters().size())
            return instance.getParameters()[p]->getName (40);
    if (rack::isRack (node.effect) || rack::isRack (node.channel))
        return tr ("Macro {0}", { juce::String (p + 1) });
    return tr ("Parameter {0}", { juce::String (p + 1) });
}
} // namespace

struct RackView::Impl
{
    RackView& owner;
    AudioEngine& engine;
    RackLocator locate;
    std::optional<AutomationTarget> automation;
    juce::String key;
    bool ownHeader = false;
    std::function<void (int)> openNode;

    PatcherDoc shown; // what was last painted
    // --- round 190nc (DL-95): the chain's devices inline (Live's look in the Device View) and the Map overlay
    struct InlineCard
    {
        int node = -1, position = 0;
        juce::Rectangle<int> box;
        bool folded = false;
        std::vector<int> params; // the knobs: the device's first parameters (none: a plugin, an instrument, a rack)
    };
    std::vector<InlineCard> inlineCards;
    juce::Rectangle<int> inlineAdd;       // the "+" card (an empty chain: Live's drop area)
    std::set<int> foldedNodes;            // view-local, as the Device View's folds (not saved)
    int selectedNode = -1;
    std::optional<RackMapping> picked;    // Map mode: the parameter clicked, waiting for a macro's Map button
    int knobNode = -1, knobParam = -1;    // an inline knob being dragged
    std::unique_ptr<juce::Component> mappingsPanel; // the Macro Mappings list over the Browser (Map mode)
    juce::Component::SafePointer<juce::Component> mappingsHost;
    std::function<void (bool)> syncAccessory; // the title bar's M follows Map mode
    std::vector<std::unique_ptr<ctlui::Knob>> knobs;
    juce::TextButton rand { "Rand" }, map { "Map" };
    std::uint32_t seed = 0x183c183cu;
    std::function<bool()> isOn;
    std::function<void()> toggleOn;
    int lastWidth = 0;

    // the sections laid out by place()
    juce::Rectangle<int> header, column, variations, macros, chains, zones, devices, mapList;
    int deviceScroll = 0; // the devices pane scrolls sideways when the card is narrower than its devices (Device View)
    // a drag in progress
    enum class Drag { none, volume, pan, selector, zoneMove, zoneLo, zoneHi, zoneFadeLo, zoneFadeHi, morph, mapMin, mapMax, padScroll, pad, send, inlineKnob,
                      chainOut }; // (chainOut, round 190yz: a chain row held, dragged out of the rack it extracts)
    Drag drag = Drag::none;
    int dragChain = -1, dragMacro = -1, dragMapping = -1;
    // a Drum Rack (round 190ec): its pad view, an empty pad picked (view-local), the pad dragged / previewed, the chain
    // list's scroll (rows), the sample chooser
    juce::Rectangle<int> pads, padGrid, overview;
    int emptyPadKey = -1, dragKey = -1, dragReturn = -1, previewKey = -1, listScroll = 0;
    // Live's similar-sample swapping on a pad (round 190el, its pad menu's Next / Previous Similar, Save as Similarity
    // Reference, Return to Reference): per pad key, the reference sample, the samples like it (the Browser's "Find
    // similar samples" index, nearest first) and the one playing (−1 = the reference). View-local, as a session's
    // browsing.
    struct PadSwap
    {
        juce::String reference;
        juce::Array<juce::File> list;
        int index = -1;
        bool asked = false;
    };
    std::map<int, PadSwap> swaps;
    std::unique_ptr<juce::FileChooser> chooser;
    float dragStartValue = 0.0f;
    juce::Point<int> dragStart;
    RackZone dragZone;
    // a variation launched with LYNX's glide (decision D6): the macros move from `from` to `to` over glideMs
    struct Glide
    {
        std::array<float, rackMacroCount> from {}, to {};
        std::array<bool, rackMacroCount> moves {};
        double start = 0.0, length = 0.0;
        int variation = -1;
    };
    std::optional<Glide> glide;

    Impl (RackView& o, AudioEngine& e, RackLocator l, std::optional<AutomationTarget> a, juce::String k, bool h, std::function<void (int)> open)
        : owner (o), engine (e), locate (std::move (l)), automation (std::move (a)), key (std::move (k)), ownHeader (h), openNode (std::move (open))
    {
        for (int m = 0; m < rackMacroCount; ++m)
        {
            ui::ValueSpec spec;
            spec.name = tr ("Macro {0}", { juce::String (m + 1) });
            spec.minimum = 0.0;
            spec.maximum = 127.0;
            spec.defaultValue = 0.0;
            spec.toText = [this, m] (double v) { return macroText (m, (float) v); };
            if (automation)
            {
                auto t = *automation;
                t.param = m;
                spec.target = t;
            }
            auto knob = std::make_unique<ctlui::Knob> (
                &engine, spec,
                [this, m] {
                    const auto* r = rack::rackOf (shown);
                    return r != nullptr ? (double) r->macros[(std::size_t) m].value : 0.0;
                },
                [this, m] (double v) { edit ([m, v] (PatcherDoc& d) { rack::setMacro (d, m, (float) v); }, false); });
            knob->compact = true; // (the rack draws the name plate above and the value below, as Live [SHOT])
            owner.addChildComponent (*knob);
            knobs.push_back (std::move (knob));
        }
        rand.setTooltip (tr ("Randomize the mapped macros"));
        map.setTooltip (tr ("Map mode: assign parameters to the macros"));
        map.setClickingTogglesState (true);
        rand.onClick = [this] { edit ([this] (PatcherDoc& d) { rack::randomize (d, seed); }); };
        map.onClick = [this] { owner.setMapMode (map.getToggleState()); };
        if (ownHeader)
        {
            owner.addAndMakeVisible (rand);
            owner.addAndMakeVisible (map);
        }
    }

    PatcherDoc* doc (Song& song) const { return locate ? locate (song) : nullptr; }
    const RackDoc* rack() const { return rack::rackOf (shown); }
    bool drum() const { const auto* r = rack(); return r != nullptr && r->drum; }

    // Round 190lr (DL-94, capture live-drumrack-pad-lit.png): a Drum Rack pad whose note sounds lights its ▶ (Live: orange
    // #FFAD56) and its cell in the pad overview, for at least 200 ms (Live lights it while the sample sounds; the engine
    // tells which keys are held or struck). Read on the view's 30 Hz tick; the pads repaint only when a light changes.
    NoteMask soundingShown {};
    std::array<double, 128> litUntil {};
    bool padLit (int key) const noexcept
    {
        return key >= 0 && key < 128 && (soundingShown[(std::size_t) (key >> 6)] >> (key & 63) & 1u) != 0;
    }
    // Round 190mr (DL-92, Live's chain list "Auto Select"): while it is on, the chains that process now are lit as
    // selected and the first of them becomes the selected chain (its devices show), read on the view's 30 Hz tick.
    // View only: the selection changes without an edit (no rebuild, no undo step); nothing runs while it is off.
    std::vector<int> autoLit;
    std::optional<std::array<std::uint64_t, 2>> keysForCheck; // (--details190mrshot)
    int selectedBeforeAuto = -1;
    // Live's info text (capture 190mr B2): "all chains which are able to process an incoming note will become selected in
    // the Chain List for the duration of the note" — incoming notes (MIDI inputs, the typing keyboard) on the rack's
    // channel when it is the selected one; the song playing a clip selects nothing (captured: no change while playing).
    // An Audio Effect Rack: the chains its chain selector opens.
    void watchAutoSelect()
    {
        const auto* r = rack();
        if (r == nullptr || ! r->autoSelect || ! r->showChains)
        {
            if (! autoLit.empty())
            {
                autoLit.clear();
                owner.repaint();
            }
            selectedBeforeAuto = -1;
            return;
        }
        NoteMask keys {};
        if (keysForCheck)
            keys = *keysForCheck;
        else if (const auto channel = channelOfRack(); channel >= 0 && channel == engine.getSelectedChannel())
            for (int m = 0; m < 16; ++m)
            {
                const auto held = engine.heldInputKeyBits (m);
                keys[0] |= held[0];
                keys[1] |= held[1];
            }
        auto now = details190mr::processingChains (*r, keys);
        if (now == autoLit)
            return;
        const auto wasLit = ! autoLit.empty();
        autoLit = std::move (now);
        auto select = -1;
        if (! autoLit.empty() && std::find (autoLit.begin(), autoLit.end(), r->selectedChain) == autoLit.end() && emptyPadKey < 0)
        {
            if (! wasLit)
                selectedBeforeAuto = r->selectedChain;
            select = autoLit.front();
        }
        else if (autoLit.empty() && wasLit && r->kind != RackDoc::Kind::audioEffect && selectedBeforeAuto >= 0)
            select = std::exchange (selectedBeforeAuto, -1); // (the note is over: the selection from before)
        if (select >= 0)
            if (auto* d = doc (const_cast<Song&> (engine.getSong())))
                if (auto* live = rack::rackOf (*d))
                    live->selectedChain = select; // (view only: no edit, no rebuild)
        refresh();
        owner.repaint();
    }
    bool autoSelected (int slot) const { return std::find (autoLit.begin(), autoLit.end(), slot) != autoLit.end(); }
    // the switch's place (capture 190mr B2, live-rack-autoselect.png): the foot of the rack's left column, above the save
    // button — Live: a square "‖▶" switch, lit #FFAD56 with dark ink, else #1E1E1E with grey ink
    juce::Rectangle<int> autoSelectButton (const RackDoc&) const
    {
        const auto save = saveButton();
        if (save.isEmpty())
            return {};
        const auto side = theme::livelook::active() ? 16 : viewColumn - 4;
        return juce::Rectangle<int> (side, theme::livelook::active() ? 16 : 18).withCentre ({ column.getCentreX(), save.getY() - 4 - (theme::livelook::active() ? 8 : 9) });
    }
    void paintAutoSelect (juce::Graphics& g, const RackDoc& r, juce::Rectangle<float> b) const
    {
        const auto live = theme::livelook::active();
        const auto on = r.autoSelect;
        g.setColour (on ? (live ? juce::Colour (0xffffad56) : col::accent) : (live ? juce::Colour (0xff1e1e1e) : col::bg4));
        g.fillRoundedRectangle (b, live ? 2.0f : theme::radius::sm);
        g.setColour (on ? (live ? juce::Colour (0xff1a140d) : col::onAccent) : (live ? juce::Colour (0xffa0a0a0) : col::textSecondary));
        const auto c = b.getCentre();
        g.fillRect (juce::Rectangle<float> (c.x - 5.0f, c.y - 3.5f, 1.6f, 7.0f));
        g.fillRect (juce::Rectangle<float> (c.x - 2.4f, c.y - 3.5f, 1.6f, 7.0f));
        juce::Path tri;
        tri.addTriangle (c.x + 0.2f, c.y - 4.0f, c.x + 0.2f, c.y + 4.0f, c.x + 5.2f, c.y);
        g.fillPath (tri);
    }

    void watchSounding()
    {
        const auto channel = channelOfRack();
        if (pads.isEmpty() || channel < 0)
        {
            if (soundingShown != NoteMask {})
            {
                soundingShown = {};
                owner.repaint();
            }
            return;
        }
        const auto keys = engine.soundingKeys (channel);
        const auto now = juce::Time::getMillisecondCounterHiRes();
        NoteMask lit {};
        for (int k = 0; k < 128; ++k)
        {
            if ((keys[(std::size_t) (k >> 6)] >> (k & 63) & 1u) != 0)
                litUntil[(std::size_t) k] = juce::jmax (litUntil[(std::size_t) k], now + 200.0);
            if (litUntil[(std::size_t) k] > now)
                lit[(std::size_t) (k >> 6)] |= std::uint64_t (1) << (k & 63);
        }
        if (lit != soundingShown)
        {
            soundingShown = lit;
            owner.repaint (pads);
        }
    }

    void refresh()
    {
        auto& song = const_cast<Song&> (engine.getSong());
        const auto* d = doc (song);
        if (d == nullptr ? ! shown.empty() : ! (*d == shown))
        {
            shown = d != nullptr ? *d : PatcherDoc {};
            owner.resized();
            owner.repaint();
            if (mappingsPanel != nullptr) // (round 190nc: the Macro Mappings list follows)
                mappingsPanel->repaint();
        }
    }

    void edit (std::function<void (PatcherDoc&)> fn, bool undoable = true)
    {
        engine.editSong ([l = locate, fn] (Song& song) {
            if (auto* d = l ? l (song) : nullptr)
                fn (*d);
        },
                         undoable);
        refresh();
    }

    // --- text -------------------------------------------------------------------------------------------------------
    juce::String macroName (int m) const
    {
        const auto* r = rack();
        if (r == nullptr)
            return {};
        std::string param;
        if (r->macros[(std::size_t) m].mappings.size() == 1)
            param = mappingName (r->macros[(std::size_t) m].mappings.front()).toStdString();
        return str (rack::macroName (*r, m, param));
    }

    juce::String macroText (int m, float value) const
    {
        const auto* r = rack();
        if (r == nullptr)
            return {};
        const auto& macro = r->macros[(std::size_t) m];
        if (macro.mappings.size() == 1) // (one mapping: the target's own units, as Live shows them)
        {
            const auto& x = macro.mappings.front();
            const auto v = rack::mappedValue (x, value);
            if (x.target == RackMapping::Target::chainVolume)
                return volumeText (rack::volumeGain (v));
            if (x.target == RackMapping::Target::chainPan)
                return panText (v * 2.0f - 1.0f);
            if (x.target == RackMapping::Target::selector)
                return juce::String (juce::roundToInt (v * 127.0f));
            if (x.node >= 0 && x.node < (int) shown.nodes.size())
            {
                const auto& node = shown.nodes[(std::size_t) x.node];
                if (! node.generator && node.effect.kind != EffectKind::plugin && node.effect.kind != EffectKind::patcher)
                    if (const auto text = str (formatEffectParam (node.effect.kind, x.param, v, engine.getSong().bpm)); text.isNotEmpty())
                        return text;
            }
        }
        return juce::String (juce::roundToInt (value));
    }

    std::shared_ptr<Effect> runningNode (int n) const
    {
        if (! automation)
            return nullptr;
        auto* graph = automation->kind == AutomationTargetKind::channelParam ? patcher::graphOf (engine.getChannelInstrument (automation->index).get())
                                                                              : patcher::graphOf (engine.getEffect (automation->index, automation->slot).get());
        return graph != nullptr && n >= 0 && n < graph->nodeCount() ? graph->effectAt (n) : nullptr;
    }

    juce::String nodeName (int n) const
    {
        if (n < 0 || n >= (int) shown.nodes.size())
            return "?";
        const auto& node = shown.nodes[(std::size_t) n];
        if (! node.label.empty())
            return str (node.label);
        if (rack::isRack (node.effect) || rack::isRack (node.channel))
            return node.generator ? (rack::isDrumRack (node.channel) ? tr ("Drum Rack") : tr ("Instrument Rack")) : tr ("Audio Effect Rack");
        return str (patcher::nodeName (node));
    }

    juce::String chainOfNode (int n) const
    {
        if (const auto* r = rack())
            for (int slot = 0; slot < rack::chainSlots (*r); ++slot)
                if (const auto* c = rack::chainAt (*r, slot); std::find (c->nodes.begin(), c->nodes.end(), n) != c->nodes.end())
                    return str (c->name);
        return {};
    }

    juce::String mappingName (const RackMapping& x) const
    {
        switch (x.target)
        {
            case RackMapping::Target::chainVolume: return tr ("Chain Volume");
            case RackMapping::Target::chainPan: return tr ("Chain Pan");
            case RackMapping::Target::selector: return tr ("Chain Selector");
            case RackMapping::Target::param: break;
        }
        if (x.node < 0 || x.node >= (int) shown.nodes.size())
            return "?";
        return parameterName (shown.nodes[(std::size_t) x.node], x.param, runningNode (x.node));
    }

    juce::String mappingPath (const RackMapping& x) const
    {
        const auto* r = rack();
        if (r == nullptr)
            return {};
        if (x.target == RackMapping::Target::selector)
            return tr ("Rack");
        if (x.target != RackMapping::Target::param)
            return x.chain >= 0 && x.chain < (int) r->chains.size() ? str (r->chains[(std::size_t) x.chain].name) + " | " + tr ("Mixer") : "?";
        return chainOfNode (x.node) + " | " + nodeName (x.node);
    }

    // --- layout -----------------------------------------------------------------------------------------------------
    int macroColumns() const
    {
        const auto* r = rack();
        const auto n = r != nullptr ? r->shownMacros : 8;
        return n <= 1 ? 1 : (n + 1) / 2;
    }

    // the devices pane's content: every device card and the "+" card
    static int devicesContentWidth (const RackDoc& r)
    {
        return (int) (std::max<std::size_t> (1, rack::devices (r, r.selectedChain).size()) + 1) * (deviceWidth + 4) + 8;
    }

    // the chain list's width: a Drum Rack's grows by its I-O and send columns
    static int chainsWidth (const RackDoc& r)
    {
        if (! r.drum)
            return chainListWidth;
        return 4 + drumNameWidth + (r.showIO ? receiveWidth + playWidth + chokeWidth + audioToWidth : 0) + (r.showSends ? sendWidth * (int) r.returns.size() : 0)
             + volWidth + panWidth + ledWidth + soloWidth + 6;
    }

    // a chain list row's cells: the name, the chain's volume, pan, activator and solo; a Drum Rack's in Live's column
    // order with its Receive / Play / Choke, sends and Audio To (empty when hidden; a return chain has no Receive / Play
    // / Choke and LYNX has no sends between return chains)
    struct RowCells
    {
        juce::Rectangle<int> name, receive, play, choke, vol, pan, led, solo, audioTo;
        std::vector<juce::Rectangle<int>> sends;
    };
    RowCells rowCells (const RackDoc& r, juce::Rectangle<int> row, bool isReturn = false) const
    {
        RowCells x;
        auto cells = row.reduced (2, 1);
        x.name = cells.removeFromLeft (drumNameWidth);
        if (! r.drum)
        {
            if (r.kind != RackDoc::Kind::midiEffect) // (MIDI chains have no volume / pan)
            {
                x.vol = cells.removeFromLeft (volWidth);
                x.pan = cells.removeFromLeft (panWidth);
            }
            x.led = cells.removeFromLeft (ledWidth);
            x.solo = cells.removeFromLeft (soloWidth);
            return x;
        }
        cells.removeFromLeft (2);
        if (r.showIO)
        {
            x.receive = cells.removeFromLeft (receiveWidth);
            x.play = cells.removeFromLeft (playWidth);
            x.choke = cells.removeFromLeft (chokeWidth);
            if (isReturn)
                x.receive = x.play = x.choke = {};
        }
        if (r.showSends)
            for (int k = 0; k < (int) r.returns.size(); ++k)
            {
                const auto cell = cells.removeFromLeft (sendWidth);
                x.sends.push_back (isReturn ? juce::Rectangle<int>() : cell);
            }
        x.vol = cells.removeFromLeft (volWidth);
        x.pan = cells.removeFromLeft (panWidth);
        x.led = cells.removeFromLeft (ledWidth);
        x.solo = cells.removeFromLeft (soloWidth);
        if (r.showIO)
            x.audioTo = cells.removeFromLeft (audioToWidth).withTrimmedLeft (2);
        return x;
    }
    // a Drum Rack's zone editor buttons (Vel / Chain / Hide, LYNX's: Live's Drum Rack has none) sit in a strip under its
    // chain list, the column titles taking the strip above it
    juce::Rectangle<int> chainsFooter() const { return chains.withTrimmedTop (std::max (0, chains.getHeight() - headerStrip)); }
    juce::Rectangle<int> chainRowsArea (const RackDoc& r) const
    {
        auto area = chains.withTrimmedTop (headerStrip);
        return r.drum ? area.withTrimmedBottom (headerStrip) : area;
    }

    // --- round 190nc (DL-95): Live's look in the Device View shows the chain's devices inline ---------------------------
    bool inlineLook() const { return ! ownHeader && theme::livelook::active(); }
    bool inlineShown() const
    {
        const auto* r = rack();
        return inlineLook() && r != nullptr && r->showDevices;
    }
    // the strip over the rack's own part kept for the Device View's title bar (its devices draw their own beside it)
    int ownTop() const { return inlineShown() ? inlineTitle + 2 : 0; }
    std::vector<int> inlineParams (const PatchNode& node) const
    {
        std::vector<int> out;
        if (node.generator || node.effect.kind == EffectKind::plugin || node.effect.kind == EffectKind::patcher || rack::isRack (node.effect))
            return out;
        const auto count = std::min (inlineMaxKnobs, (int) effectInfo (node.effect.kind).params.size());
        for (int p = 0; p < count; ++p)
            out.push_back (p);
        return out;
    }
    int inlineWidthOf (int n) const
    {
        if (foldedNodes.count (n) > 0)
            return inlineFoldedWidth;
        const auto params = inlineParams (shown.nodes[(std::size_t) n]);
        return params.empty() ? inlinePictureWidth : std::max (136, 16 + ((int) params.size() + 1) / 2 * inlineKnobColumn);
    }
    int inlineContentWidth (const RackDoc& r) const
    {
        int w = inlineGap;
        for (const auto n : shownDevices (r))
            w += inlineWidthOf (n) + inlineGap;
        return w + (shownDevices (r).empty() ? inlineEmptyWidth : inlineAddWidth) + inlineGap;
    }
    // the rack's own part (everything left of its devices)
    int ownPartWidth (const RackDoc& r) const
    {
        int w = viewColumn;
        if (r.showVariations)
            w += variationsWidth;
        if (r.showMacros)
            w += macroColumns() * macroWidth + 8;
        if (r.drum && r.showPads)
            w += padsWidth;
        if (r.showChains)
            w += chainsWidth (r) + (r.zoneEditor >= 0 ? zoneWidth : 0);
        // round 190oj (CS-16): the rack's own part carries its title bar — the power disc (21 px), a few letters of the
        // name, the R / M wells (Live look; Rand / Map otherwise) and the card's three title buttons. With every panel
        // hidden it was ~93 px and the R well covered half of the power disc; Live's narrowest rack title is ~134 px
        const auto live = theme::livelook::active();
        return std::max (w, 21 + 18 + (live ? 32 : RackView::titleAccessoryWidth) + 4 + 3 * (live ? 16 : 18) + 4);
    }
    void layoutInline (const RackDoc& r)
    {
        inlineCards.clear();
        inlineAdd = {};
        if (! inlineShown() || devices.isEmpty())
            return;
        auto x = devices.getX() + inlineGap;
        int position = 0;
        for (const auto n : shownDevices (r))
        {
            InlineCard c;
            c.node = n;
            c.position = position++;
            c.folded = foldedNodes.count (n) > 0;
            c.params = c.folded ? std::vector<int> {} : inlineParams (shown.nodes[(std::size_t) n]);
            const auto w = inlineWidthOf (n);
            c.box = { x, devices.getY(), w, devices.getHeight() };
            x += w + inlineGap;
            inlineCards.push_back (std::move (c));
        }
        inlineAdd = { x, devices.getY(), inlineCards.empty() ? inlineEmptyWidth : inlineAddWidth, devices.getHeight() };
    }
    static juce::Rectangle<int> inlineLed (const InlineCard& c) { return { c.box.getX() + 3, c.box.getY() + 2, 13, 13 }; }
    static juce::Rectangle<int> inlineWindow (const InlineCard& c) { return { c.box.getRight() - 16, c.box.getY() + 2, 13, 13 }; }
    static juce::Rectangle<int> inlineTitleBar (const InlineCard& c) { return c.box.withHeight (inlineTitle); }
    static juce::Rectangle<int> inlineKnob (const InlineCard& c, int k)
    {
        return { c.box.getX() + 8 + (k / 2) * inlineKnobColumn, c.box.getY() + inlineTitle + 6 + (k % 2) * inlineKnobRow, inlineKnobColumn - 8, inlineKnobRow - 6 };
    }
    // the device box at chain position i (inline cards or the pane's cards), for drops
    juce::Rectangle<int> deviceBox (int i) const
    {
        if (! inlineCards.empty() || inlineShown())
            return i >= 0 && i < (int) inlineCards.size() ? inlineCards[(std::size_t) i].box : inlineAdd;
        return deviceCard (i);
    }
    RackMapping paramMapping (int node, int param) const
    {
        RackMapping x;
        x.node = node, x.param = param;
        return x;
    }
    float nodeValue (int n, int p) const
    {
        if (n < 0 || n >= (int) shown.nodes.size() || p < 0 || p >= (int) shown.nodes[(std::size_t) n].effect.params.size())
            return 0.0f;
        return shown.nodes[(std::size_t) n].effect.params[(std::size_t) p];
    }
    void setNodeValue (int n, int p, float v, bool undoable)
    {
        edit ([n, p, v = std::clamp (v, 0.0f, 1.0f)] (PatcherDoc& d) {
            if (n < (int) d.nodes.size() && p >= 0 && p < (int) d.nodes[(std::size_t) n].effect.params.size())
                d.nodes[(std::size_t) n].effect.params[(std::size_t) p] = v;
        },
              undoable);
    }
    juce::String nodeValueText (int n, int p) const
    {
        const auto& node = shown.nodes[(std::size_t) n];
        return str (formatEffectParam (node.effect.kind, p, nodeValue (n, p), engine.getSong().bpm));
    }
    // Map mode: a parameter picked; the status line says what comes next (Live's "(Press the Map button of a Macro
    // Control to make an assignment.)", 190my l8)
    void pick (const RackMapping& x)
    {
        picked = x;
        ui::postHint ({ tr ("(Press the Map button of a Macro Control to make an assignment.)"), {} }, 4000);
        owner.repaint();
    }
    void mapPicked (int m)
    {
        if (! picked)
            return;
        edit ([m, x = *picked] (PatcherDoc& d) { rack::map (d, m, x); });
        if (mappingsPanel != nullptr)
            mappingsPanel->repaint();
    }

    // (`devicesOnly`: the narrowest width, with the devices pane one card wide; it scrolls)
    int width (int /*height*/, bool devicesOnly = false) const
    {
        const auto* r = rack();
        if (r == nullptr)
            return 200;
        int w = ownPartWidth (*r);
        if (r->showDevices)
            w += inlineShown() ? inlineContentWidth (*r) : devicesOnly ? deviceWidth + 12 : devicesContentWidth (*r);
        if (owner.mapping && ownHeader)
            w += mapListWidth;
        return std::max (w, viewColumn + 60);
    }

    void place()
    {
        auto area = owner.getLocalBounds();
        header = ownHeader ? area.removeFromTop (headerStrip) : juce::Rectangle<int>();
        if (ownHeader)
        {
            auto h = header.reduced (3, 2);
            map.setBounds (h.removeFromRight (34));
            h.removeFromRight (3);
            rand.setBounds (h.removeFromRight (40));
        }
        const auto* r = rack();
        const auto top = ownTop(); // (round 190nc: the Device View's title bar over the rack's own part)
        const auto cut = [top] (juce::Rectangle<int> x) { return x.withTrimmedTop (top); };
        column = cut (area.removeFromLeft (viewColumn));
        if (owner.mapping && ownHeader)
            mapList = area.removeFromRight (mapListWidth);
        else
            mapList = {};
        variations = r != nullptr && r->showVariations ? cut (area.removeFromLeft (variationsWidth)) : juce::Rectangle<int>();
        macros = r != nullptr && r->showMacros ? cut (area.removeFromLeft (macroColumns() * macroWidth + 8)) : juce::Rectangle<int>();
        pads = r != nullptr && r->drum && r->showPads ? cut (area.removeFromLeft (padsWidth)) : juce::Rectangle<int>();
        if (! pads.isEmpty())
        {
            auto inner = pads.reduced (6);
            overview = inner.removeFromLeft (padOverviewWidth);
            inner.removeFromLeft (6);
            const auto cell = std::max (12, std::min (padCellMax, std::min (inner.getWidth(), inner.getHeight()) / 4));
            padGrid = inner.withSize (cell * 4, cell * 4);
        }
        else
            overview = padGrid = {};
        chains = r != nullptr && r->showChains ? cut (area.removeFromLeft (chainsWidth (*r))) : juce::Rectangle<int>();
        zones = r != nullptr && r->showChains && r->zoneEditor >= 0 ? cut (area.removeFromLeft (zoneWidth)) : juce::Rectangle<int>();
        devices = r != nullptr && r->showDevices ? area : juce::Rectangle<int>();
        deviceScroll = r != nullptr && ! inlineShown() ? juce::jlimit (0, std::max (0, devicesContentWidth (*r) - devices.getWidth()), deviceScroll) : 0;
        if (r != nullptr)
            layoutInline (*r);

        // the macro knobs: 2 rows (Live: 2 × 4 for 8 shown), a Map button under each in Map mode
        const auto shownCount = r != nullptr ? r->shownMacros : 0;
        const auto cols = macroColumns();
        for (int m = 0; m < rackMacroCount; ++m)
        {
            auto& k = *knobs[(std::size_t) m];
            const auto visible = ! macros.isEmpty() && m < shownCount;
            k.setVisible (visible);
            if (! visible)
                continue;
            const auto rowsArea = macros.reduced (4);
            const auto cellH = rowsArea.getHeight() / 2;
            auto cell = juce::Rectangle<int> (rowsArea.getX() + (m % cols) * macroWidth, rowsArea.getY() + (m / cols) * cellH, macroWidth, cellH);
            cell.removeFromTop (16); // (the name plate, painted)
            if (owner.mapping)
                cell.removeFromBottom (15); // (the Map button, painted)
            cell.removeFromBottom (13); // (the value, painted)
            k.setBounds (cell.reduced (4, 1));
            k.liveRing = theme::livelook::active(); // (round 190jn: Live's open-ring knob in the Clip-launch layout's Live look)
        }
        const auto w = width (owner.getHeight());
        if (w != lastWidth)
        {
            lastWidth = w;
            if (owner.onPreferredWidthChanged)
                owner.onPreferredWidthChanged();
        }
    }

    juce::Rectangle<int> macroCell (int m) const
    {
        const auto rowsArea = macros.reduced (4);
        const auto cols = macroColumns();
        const auto cellH = rowsArea.getHeight() / 2;
        return { rowsArea.getX() + (m % cols) * macroWidth, rowsArea.getY() + (m / cols) * cellH, macroWidth, cellH };
    }

    // a macro's Map button (Map mode): under its value, 13 px (Live's pill)
    juce::Rectangle<int> mapButton (int m) const
    {
        const auto cell = macroCell (m);
        return cell.withTrimmedTop (cell.getHeight() - 15).reduced (8, 1);
    }
    juce::Rectangle<int> powerLed() const { return { header.getX() + 7, header.getCentreY() - 5, 10, 10 }; }
    juce::Rectangle<int> columnButton (int k) const
    {
        // Live's look (round 190jn, CL-21): round 13 px toggles on a 17 px pitch (live-session.png rack 1227..1239, y 828 / 845)
        if (theme::livelook::active())
            return { column.getX() + 4, column.getY() + 4 + k * 17, 13, 13 };
        return { column.getX() + 2, column.getY() + 4 + k * 20, viewColumn - 4, 18 };
    }
    // the view column's buttons, top to bottom. An Instrument / Audio Effect / MIDI Effect Rack: M C D V + −. A Drum
    // Rack in Live's order (round 190el, 190ei B1c: macros, + / − while the macros show, variations, pads, chain list,
    // then I-O / S / R while the chain list shows), then LYNX's devices toggle (D) last
    enum class ColumnItem { macros, chains, devices, variations, more, fewer, pads, io, sends, returns };
    std::vector<ColumnItem> columnItems() const
    {
        using I = ColumnItem;
        const auto* r = rack();
        if (r == nullptr || ! r->drum)
            return { I::macros, I::chains, I::devices, I::variations, I::more, I::fewer };
        std::vector<ColumnItem> items { I::macros };
        if (r->showMacros)
            items.insert (items.end(), { I::more, I::fewer });
        items.insert (items.end(), { I::variations, I::pads, I::chains });
        if (r->showChains)
            items.insert (items.end(), { I::io, I::sends, I::returns });
        items.push_back (I::devices);
        return items;
    }
    static const char* columnLabel (ColumnItem item)
    {
        switch (item)
        {
            case ColumnItem::macros: return "M";
            case ColumnItem::chains: return "C";
            case ColumnItem::devices: return "D";
            case ColumnItem::variations: return "V";
            case ColumnItem::more: return "+";
            case ColumnItem::fewer: return "-";
            case ColumnItem::pads: return "P";
            case ColumnItem::io: return "I-O";
            case ColumnItem::sends: return "S";
            case ColumnItem::returns: return "R";
        }
        return "";
    }
    static bool columnLit (const RackDoc& r, ColumnItem item)
    {
        switch (item)
        {
            case ColumnItem::macros: return r.showMacros;
            case ColumnItem::chains: return r.showChains;
            case ColumnItem::devices: return r.showDevices;
            case ColumnItem::variations: return r.showVariations;
            case ColumnItem::pads: return r.showPads;
            case ColumnItem::io: return r.showIO;
            case ColumnItem::sends: return r.showSends;
            case ColumnItem::returns: return r.showReturns;
            case ColumnItem::more:
            case ColumnItem::fewer: break;
        }
        return false;
    }
    static void toggleColumn (RackDoc& x, ColumnItem item)
    {
        switch (item)
        {
            case ColumnItem::macros: x.showMacros = ! x.showMacros; break;
            case ColumnItem::chains: x.showChains = ! x.showChains; break;
            case ColumnItem::devices: x.showDevices = ! x.showDevices; break;
            case ColumnItem::variations: x.showVariations = ! x.showVariations; break;
            case ColumnItem::pads: x.showPads = ! x.showPads; break;
            case ColumnItem::io: x.showIO = ! x.showIO; break;
            case ColumnItem::sends: x.showSends = ! x.showSends; break;
            case ColumnItem::returns: x.showReturns = ! x.showReturns; break;
            case ColumnItem::more: x.shownMacros = rack::moreMacros (x.shownMacros); break;
            case ColumnItem::fewer: x.shownMacros = rack::fewerMacros (x.shownMacros); break;
        }
    }
    juce::Rectangle<int> chainRow (int c) const { return { chains.getX(), chains.getY() + headerStrip + (c - listScroll) * rowHeight, chains.getWidth(), rowHeight }; }
    juce::Rectangle<int> zoneRow (int c) const { return { zones.getX() + 6, zones.getY() + headerStrip + (c - listScroll) * rowHeight, zones.getWidth() - 12, rowHeight }; }
    // the chain list's rows: the chains, then (a Drum Rack with R on) a divider and the return chains. A row's chain slot
    // (rack::chainAt), the slots listed, and a slot's row
    int listedSlots (const RackDoc& r) const { return (int) r.chains.size() + (r.drum && r.showReturns ? (int) r.returns.size() : 0); }
    juce::Rectangle<int> slotRow (const RackDoc& r, int slot) const { return chainRow (slot < (int) r.chains.size() ? slot : slot + 1); }
    bool rowVisible (const juce::Rectangle<int>& row) const { return row.getY() >= chains.getY() + headerStrip; } // (not scrolled off the top)
    juce::Rectangle<int> variationRow (int v) const { return { variations.getX() + 4, variations.getY() + variationTop() + v * rowHeight, variations.getWidth() - 8, rowHeight }; }

    // --- round 190yz: the mappable variation commands (Live 12's MIDI / Key Map Mode strip, raw/l15z.png) -------------
    static constexpr int stripHeight = 22;
    bool stripForSnapshot = false;
    remotemap::Mode stripMode = remotemap::Mode::off; // (the map mode the strip was last laid out for)
    std::optional<RemoteAction> learning;             // a MIDI learn of a command waiting for a controller
    std::uint64_t learnSerial = 0;
    // a channel's or a mixer slot's rack (a nested rack has no address a mapping can keep)
    bool commandable() const
    {
        return automation.has_value() && (automation->kind == AutomationTargetKind::channelParam || automation->kind == AutomationTargetKind::effectParam);
    }
    bool mapStrip() const { return commandable() && (stripForSnapshot || engine.getMapMode() != remotemap::Mode::off); }
    int variationTop() const { return 28 + (mapStrip() ? stripHeight : 0); }
    juce::Rectangle<int> newButton() const { return { variations.getX() + 40, variations.getY() + 5, variations.getWidth() - 80, 18 }; }
    // the strip's cells, Live's order: 0 launch ▶, 1 down ↓, 2 up ↑, 3 the Select value, 4 "Latest" (the rest of the row: its
    // translations are short words; the value cell is as wide as "127")
    juce::Rectangle<int> stripCell (int k) const
    {
        auto row = juce::Rectangle<int> (variations.getX() + 6, variations.getY() + 27, variations.getWidth() - 12, 18);
        constexpr int widths[] { 20, 20, 20, 26 };
        for (int i = 0; i < k && i < 4; ++i)
            row.removeFromLeft (widths[i] + 3);
        return k < 4 ? row.withWidth (widths[k]) : row;
    }
    remotemap::Target commandTarget (RemoteAction a) const { return remotemap::Target::rackCommand (a, automation.value_or (AutomationTarget {})); }
    static juce::String commandName (RemoteAction a)
    {
        switch (a)
        {
            case RemoteAction::rackVariationLaunch: return tr ("Variation Launch");
            case RemoteAction::rackVariationUp: return tr ("Variation Up");
            case RemoteAction::rackVariationDown: return tr ("Variation Down");
            case RemoteAction::rackVariationSelect: return tr ("Variation Select");
            case RemoteAction::rackVariationLatest: return tr ("Latest Variation Launch");
            case RemoteAction::rackVariationNew: return tr ("New");
            default: return {};
        }
    }
    static constexpr RemoteAction commands[] { RemoteAction::rackVariationLaunch, RemoteAction::rackVariationUp, RemoteAction::rackVariationDown,
                                               RemoteAction::rackVariationSelect, RemoteAction::rackVariationLatest, RemoteAction::rackVariationNew };
    void mapSpots (std::vector<mapmode::Spot>& out) const
    {
        if (! commandable() || variations.isEmpty() || rack() == nullptr)
            return;
        out.push_back ({ newButton(), commandTarget (RemoteAction::rackVariationNew) });
        if (! mapStrip())
            return;
        const RemoteAction cells[] { RemoteAction::rackVariationLaunch, RemoteAction::rackVariationDown, RemoteAction::rackVariationUp,
                                     RemoteAction::rackVariationSelect, RemoteAction::rackVariationLatest };
        for (int k = 0; k < 5; ++k)
            if (cells[k] != RemoteAction::rackVariationSelect || engine.getMapMode() != remotemap::Mode::key) // (a key has no value to select with)
                out.push_back ({ stripCell (k), commandTarget (cells[k]) });
    }
    void paintStrip (juce::Graphics& g, const RackDoc& r) const
    {
        const auto live = theme::livelook::active();
        for (int k = 0; k < 5; ++k)
        {
            const auto cell = stripCell (k).toFloat();
            g.setColour (live ? theme::livelook::raised : col::bg4);
            g.fillRoundedRectangle (cell, k == 4 ? cell.getHeight() * 0.5f : theme::radius::sm);
            g.setColour (live ? theme::livelook::text : col::textPrimary);
            if (k < 3)
            {
                // ▶ (launch), ↓ (down), ↑ (up) as LYNX vectors
                const auto c = cell.getCentre();
                juce::Path p;
                if (k == 0)
                    p.addTriangle (c.x - 3.5f, c.y - 4.5f, c.x - 3.5f, c.y + 4.5f, c.x + 4.5f, c.y);
                else
                {
                    const auto dir = k == 1 ? 1.0f : -1.0f;
                    p.addTriangle (c.x - 4.0f, c.y + dir * 0.5f, c.x + 4.0f, c.y + dir * 0.5f, c.x, c.y + dir * 4.5f);
                    p.addRectangle (c.x - 1.0f, dir > 0 ? c.y - 4.5f : c.y - 0.5f, 2.0f, 5.0f);
                }
                g.fillPath (p);
            }
            else if (k == 3) // (the highlighted variation's number, which Select sets)
                g.drawFittedText (r.selectedVariation >= 0 ? juce::String (r.selectedVariation + 1) : juce::String ("-"), cell.toNearestInt(),
                                  juce::Justification::centred, 1, 1.0f);
            else
                ui::drawFittingText (g, tr ("Latest"), cell.reduced (2.0f, 0.0f), juce::Justification::centred, g.getCurrentFont(), 7.0f);
        }
    }
    // a command's MIDI learn outside the map modes (the Pattern / Simple layouts): the next controller moved or key
    // pressed (the engine's Auto-detect message) is mapped to it
    void startLearn (RemoteAction a)
    {
        learning = a;
        learnSerial = engine.lastControllerSeen().serial;
        ui::postHint ({ commandName (a) + ": " + tr ("Move a knob/fader on the MIDI controller to link it to the parameter..."), {}, false, false }, 6000);
        owner.repaint();
    }
    void watchLearn()
    {
        if (! learning || ! commandable())
            return;
        const auto seen = engine.lastControllerSeen();
        if (seen.serial == learnSerial || seen.cc < 0)
            return;
        const auto a = *learning;
        learning.reset();
        const remotemap::MidiControl control { seen.channel, seen.cc, seen.port };
        engine.editSong ([t = commandTarget (a), control] (Song& song) { remotemap::assignMidi (song, t, control); });
        const auto assigned = remotemap::midiOf (engine.getSong(), commandTarget (a));
        ui::postHint ({ commandName (a), mapmode::assignedText (assigned, remotemap::Mode::midi), false, false }, 3000);
        owner.repaint();
    }
    // the variations menu's mapping items: Live's map mode in the Clip-launch layout (the element selected in it), LYNX's
    // learn elsewhere (FL's "Link to controller" words), each command with its controller; Remove link drops them all
    void addCommandItems (juce::PopupMenu& menu)
    {
        if (! commandable())
            return;
        const auto mapMode = layoutstyle::current() == layoutstyle::Style::clipLaunch && mapmode::onEditMap != nullptr;
        juce::PopupMenu sub;
        auto any = false;
        for (const auto a : commands)
        {
            const auto assigned = remotemap::midiOf (engine.getSong(), commandTarget (a));
            any = any || assigned.found;
            auto text = commandName (a);
            if (assigned.found)
                text << "  (" << mapmode::assignedText (assigned, remotemap::Mode::midi) << ")";
            sub.addItem (text, true, learning == a, [this, a, mapMode] {
                if (mapMode)
                    mapmode::onEditMap (false, commandTarget (a));
                else
                    startLearn (a);
            });
        }
        sub.addSeparator();
        sub.addItem (tr ("Remove link"), any, false, [this] {
            engine.editSong ([this] (Song& song) {
                for (const auto a : commands)
                    remotemap::unmap (song, commandTarget (a), remotemap::Mode::midi);
            });
        });
        if (learning)
            sub.addItem (tr ("Cancel"), [this] { learning.reset(); });
        menu.addSeparator();
        menu.addSubMenu (mapMode ? tr ("Edit MIDI Map") : tr ("Link to controller"), sub);
    }
    juce::Rectangle<int> deviceCard (int i) const
    {
        return { devices.getX() + 4 + i * (deviceWidth + 4) - deviceScroll, devices.getY() + 4, deviceWidth, devices.getHeight() - 8 };
    }
    // the wheel over a devices pane that doesn't show them all; false = not handled (the Device View's chain scrolls)
    bool wheel (juce::Point<int> p, float delta)
    {
        const auto* r = rack();
        if (r != nullptr && r->drum && pads.contains (p) && delta != 0.0f) // (the pad view scrolls a row a step)
        {
            setPadScroll (r->padScroll + (delta > 0.0f ? -1 : 1));
            return true;
        }
        if (r != nullptr && r->drum && chains.contains (p) && delta != 0.0f)
        {
            const auto rows = listedSlots (*r) + (r->showReturns && ! r->returns.empty() ? 1 : 0);
            const auto fits = std::max (1, (chains.getHeight() - headerStrip) / rowHeight);
            listScroll = juce::jlimit (0, std::max (0, rows - fits), listScroll + (delta > 0.0f ? -1 : 1));
            owner.repaint();
            return true;
        }
        if (r == nullptr || ! devices.contains (p) || devicesContentWidth (*r) <= devices.getWidth())
            return false;
        const auto before = deviceScroll;
        deviceScroll = juce::jlimit (0, devicesContentWidth (*r) - devices.getWidth(), deviceScroll - juce::roundToInt (delta * 240.0f));
        owner.repaint();
        return deviceScroll != before || delta != 0.0f;
    }
    juce::Rectangle<int> morphSlider() const { return { variations.getX() + 8, variations.getBottom() - 22, variations.getWidth() - 16, 14 }; }
    juce::Rectangle<int> mapRow (int i) const { return { mapList.getX() + 4, mapList.getY() + 24 + i * rowHeight, mapList.getWidth() - 8, rowHeight }; }

    // the zone the editor shows for chain c
    RackZone zoneOf (const RackChain& c) const
    {
        return zoneEditorKind() == 0 ? c.key : zoneEditorKind() == 1 ? c.velocity : c.select;
    }
    // the zone editor shown (a Drum Rack has no Key zones, its pads take the key: Vel instead)
    int zoneEditorKind() const
    {
        const auto* r = rack();
        const auto which = r != nullptr ? r->zoneEditor : 2;
        return r != nullptr && r->drum && which == 0 ? 1 : which;
    }
    int zoneMin() const { return zoneEditorKind() == 1 ? 1 : 0; }
    float zoneX (const juce::Rectangle<int>& row, float v) const { return (float) row.getX() + (float) row.getWidth() * (v - (float) zoneMin()) / (128.0f - (float) zoneMin()); }
    float zoneValueAt (const juce::Rectangle<int>& row, int x) const
    {
        return std::clamp ((float) zoneMin() + (float) (x - row.getX()) * (128.0f - (float) zoneMin()) / (float) row.getWidth(), (float) zoneMin(), 127.0f);
    }

    // A zone's right-click menu (round 190yo, ledger A-InstrumentRack:6.0:150810; Live 12 checked, raw/l24 … l27): Live's
    // Delete (the chain) and Distribute Ranges Equally, in Live's order. Live's third part (Small / Medium / Large, the
    // zone editor's height) is not built: LYNX's zone rows have one height. Live has no "Select All With Same Range".
    void showZoneMenu (int c)
    {
        edit ([c] (PatcherDoc& d) { rack::rackOf (d)->selectedChain = c; }, false);
        zoneMenu (c).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }
    juce::PopupMenu zoneMenu (int c)
    {
        juce::PopupMenu menu;
        const auto* r = rack();
        if (r == nullptr)
            return menu;
        addMenuItem (menu, tr ("Delete"), shortcut (juce::KeyPress::deleteKey, false), r->chains.size() > 1 || r->drum,
                     [this, c] { edit ([c] (PatcherDoc& d) { rack::removeChain (d, c); }); });
        menu.addSeparator();
        menu.addItem (tr ("Distribute Ranges Equally"), r->chains.size() > 1, false, [this] { distributeZones(); });
        return menu;
    }

    // Distribute Ranges Equally: the shown zones (Key, Vel or Chain) of every chain side by side over the whole range, in
    // the chains' order, without fades (Live's "stairstep": one equal part each, the last one up to 127). LYNX selects one
    // chain at a time, so every chain takes part (Live: the selected chains).
    void distributeZones()
    {
        const auto lowest = zoneMin();
        edit ([this, lowest] (PatcherDoc& d) {
            const auto* r = rack::rackOf (d);
            if (r == nullptr || r->chains.empty())
                return;
            const auto n = (int) r->chains.size();
            const auto span = 128 - lowest;
            for (int c = 0; c < n; ++c)
            {
                RackZone z;
                z.lo = z.fadeLo = lowest + c * span / n;
                z.hi = z.fadeHi = c + 1 == n ? 127 : lowest + (c + 1) * span / n - 1;
                setZone (d, c, z);
            }
        });
    }

    void setZone (PatcherDoc& d, int c, const RackZone& z)
    {
        auto* r = rack::rackOf (d);
        if (r == nullptr || c < 0 || c >= (int) r->chains.size())
            return;
        auto& chain = r->chains[(std::size_t) c];
        const auto which = r->drum && r->zoneEditor == 0 ? 1 : r->zoneEditor;
        (which == 0 ? chain.key : which == 1 ? chain.velocity : chain.select) = z;
        rack::compile (d);
    }

    // --- paint ------------------------------------------------------------------------------------------------------
    void paint (juce::Graphics& g)
    {
        const auto live = theme::livelook::active();
        const auto* r = rack();
        if (const auto top = ownTop(); top > 0 && r != nullptr) // (round 190nc: the title strip stays the Device View's)
        {
            g.setColour (theme::livelook::surface);
            g.fillRect (0, top, devices.getX(), owner.getHeight() - top);
            g.setColour (theme::livelook::separator);
            g.fillRect (devices);
        }
        else
            g.fillAll (live ? theme::livelook::surface : col::bg2);
        if (r == nullptr)
            return;
        g.setFont (theme::font (theme::type::caption));
        if (ownHeader)
        {
            g.setColour (col::bg3);
            g.fillRect (header);
            if (isOn) // the on / off LED (Live's title bar [SHOT])
            {
                g.setColour (isOn() ? col::ledOn : col::ledOff);
                g.fillEllipse (powerLed().toFloat());
            }
            g.setColour (col::textPrimary);
            g.setFont (theme::font (theme::type::small, true));
            auto title = ! r->name.empty() ? str (r->name)
                         : r->drum                                ? tr ("Drum Rack")
                         : r->kind == RackDoc::Kind::instrument ? tr ("Instrument Rack") : r->kind == RackDoc::Kind::midiEffect ? tr ("MIDI Effect Rack") : tr ("Audio Effect Rack");
            if (r->kind == RackDoc::Kind::midiEffect)
                title << "  -  " << (r->children.empty() ? tr ("No children yet: select channels in the Channel Rack, then use Set children in the chain menu.")
                                                          : tr ("Plays {0} channels", { juce::String ((int) r->children.size()) }));
            g.drawText (title, header.reduced (8, 0).withTrimmedLeft (isOn ? 16 : 0), juce::Justification::centredLeft);
            g.setFont (theme::font (theme::type::caption));
        }

        // view column: macros, chains, devices, variations, + / − (Live's selectors [SHOT]); a Drum Rack's in Live's order
        g.setColour (live ? theme::livelook::surface : col::bg3);
        g.fillRect (column);
        const auto items = columnItems();
        for (int k = 0; live && k < (int) items.size(); ++k) // Live: round toggles, lit #FFAD56 with dark ink, else #1E1E1E
        {
            const auto b = columnButton (k).toFloat();
            g.setColour (theme::livelook::drawWell (g, b, columnLit (*r, items[(std::size_t) k])));
            g.setFont (theme::font (theme::px (9.0f), true));
            g.drawText (columnLabel (items[(std::size_t) k]), b, juce::Justification::centred, false);
        }
        for (int k = 0; ! live && k < (int) items.size(); ++k)
        {
            const auto b = columnButton (k).toFloat();
            const auto lit = columnLit (*r, items[(std::size_t) k]);
            if (r->drum && items[(std::size_t) k] == ColumnItem::devices) // (LYNX's own toggle: set apart from Live's)
            {
                g.setColour (col::border);
                g.drawHorizontalLine (juce::roundToInt (b.getY()) - 2, b.getX() + 2.0f, b.getRight() - 2.0f);
            }
            g.setColour (lit ? col::accent : col::bg4);
            g.fillRoundedRectangle (b, theme::radius::sm);
            g.setColour (lit ? col::onAccent : col::textSecondary);
            g.drawFittedText (columnLabel (items[(std::size_t) k]), b.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }

        if (const auto save = saveButton(); ! save.isEmpty() && save.getY() > (items.empty() ? column.getY() : columnButton ((int) items.size() - 1).getBottom()))
        {
            g.setColour (col::bg4);
            g.fillRoundedRectangle (save.toFloat(), theme::radius::sm);
            // a floppy disk (Live's Save Preset glyph [190gu shot]), drawn
            const auto d = save.toFloat().withSizeKeepingCentre (11.0f, 11.0f);
            g.setColour (col::textSecondary);
            g.drawRoundedRectangle (d, 1.5f, 1.2f);
            g.fillRect (d.withTrimmedLeft (3.0f).withTrimmedRight (3.0f).withHeight (3.5f));
            g.fillRect (d.withTrimmedTop (6.5f).reduced (2.5f, 0.0f).withTrimmedBottom (1.5f));
        }

        if (const auto ab = autoSelectButton (*r); ! ab.isEmpty() && ab.getY() > (items.empty() ? column.getY() : columnButton ((int) items.size() - 1).getBottom()))
            paintAutoSelect (g, *r, ab.toFloat()); // round 190mr (DL-92)
        if (! variations.isEmpty())
            paintVariations (g, *r);
        if (! macros.isEmpty())
            paintMacros (g, *r);
        if (! pads.isEmpty())
            paintPads (g, *r);
        if (! chains.isEmpty())
            paintChains (g, *r);
        if (! zones.isEmpty())
            paintZones (g, *r);
        if (! devices.isEmpty())
        {
            if (inlineShown())
                paintInline (g, *r);
            else
                paintDevices (g, *r);
        }
        if (! mapList.isEmpty())
            paintMapList (g, *r);
        if (dropMarkerX >= 0 && ! devices.isEmpty()) // (round 190hr: where a dragged device lands)
        {
            g.setColour (col::accent);
            g.fillRect (dropMarkerX - 1, devices.getY() + 4, 3, devices.getHeight() - 8);
        }
    }

    void paintVariations (juce::Graphics& g, const RackDoc& r)
    {
        g.setColour (col::bg1);
        g.fillRect (variations.reduced (1));
        const auto newBox = newButton().toFloat();
        g.setColour (col::bg4);
        g.fillRoundedRectangle (newBox, theme::radius::sm);
        g.setColour (col::textPrimary);
        g.drawText (tr ("New"), newBox, juce::Justification::centred);
        if (mapStrip()) // (round 190yz: Live's map-mode strip under New)
            paintStrip (g, r);
        for (int v = 0; v < (int) r.variations.size(); ++v)
        {
            const auto row = variationRow (v);
            if (row.getBottom() > variations.getBottom() - (r.morphOn ? 26 : 2))
                break;
            if (v == r.selectedVariation)
            {
                g.setColour (col::accentMuted);
                g.fillRect (row);
            }
            g.setColour (col::textSecondary);
            g.drawText (juce::String::fromUTF8 ("\xe2\x96\xa3"), row.withWidth (16), juce::Justification::centred); // (store: overwrite)
            g.setColour (col::textPrimary);
            auto name = str (r.variations[(std::size_t) v].name);
            if (r.morphOn && v == r.morphA)
                name = "A  " + name;
            else if (r.morphOn && v == r.morphB)
                name = "B  " + name;
            g.drawText (name, row.withTrimmedLeft (18).withTrimmedRight (18), juce::Justification::centredLeft);
            g.drawText (juce::String::fromUTF8 ("\xe2\x96\xb6"), row.withTrimmedLeft (row.getWidth() - 16), juce::Justification::centred); // (launch)
        }
        if (r.variations.empty())
        {
            g.setColour (col::textDisabled);
            g.drawText (tr ("Macro Variations"), variations.withTrimmedTop (variationTop() + 2), juce::Justification::centred);
        }
        if (r.morphOn) // LYNX's own morph (decision D6): A → B
        {
            const auto s = morphSlider().toFloat();
            g.setColour (col::bg4);
            g.fillRoundedRectangle (s, theme::radius::sm);
            g.setColour (col::info);
            g.fillRoundedRectangle (s.withWidth (s.getWidth() * r.morph), theme::radius::sm);
            g.setColour (col::textPrimary);
            g.drawText (tr ("Morph"), s, juce::Justification::centred);
        }
    }

    void paintMacros (juce::Graphics& g, const RackDoc& r)
    {
        for (int m = 0; m < r.shownMacros && m < rackMacroCount; ++m)
        {
            const auto cell = macroCell (m);
            auto plate = cell.withHeight (16).reduced (2, 1).toFloat();
            const auto mapped = ! r.macros[(std::size_t) m].mappings.empty();
            // Live's look (round 190jn): a mapped macro's plate #B5B5B5 with #070707 ink (190ei 909 Core Kit "Low Gain"),
            // its cell framed #242424 on #363636
            const auto live = theme::livelook::active();
            if (live)
            {
                g.setColour (theme::livelook::separator);
                g.drawRect (cell.reduced (1, 0), 1);
            }
            g.setColour (live ? (mapped ? theme::livelook::padName : theme::livelook::raised) : mapped ? col::info.withAlpha (0.35f) : col::bg3);
            g.fillRoundedRectangle (plate, live ? 0.0f : theme::radius::sm);
            g.setColour (live ? (mapped ? theme::livelook::ink : theme::livelook::text) : mapped ? col::textPrimary : col::textDisabled);
            g.drawFittedText (macroName (m), plate.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 1.0f);
            auto valueRow = cell.withTrimmedBottom (owner.mapping ? 15 : 0);
            valueRow = valueRow.removeFromBottom (13);
            g.setColour (live ? theme::livelook::text : mapped ? col::textPrimary : col::textSecondary);
            g.drawFittedText (macroText (m, r.macros[(std::size_t) m].value), valueRow, juce::Justification::centred, 1, 1.0f);
            if (owner.mapping && live) // round 190nc: Live's Map pill (190my l8 x 274..316 y 889..901)
            {
                const auto button = mapButton (m).toFloat();
                g.setColour (liveMapWellRim);
                g.fillRoundedRectangle (button, button.getHeight() * 0.5f);
                g.setColour (theme::livelook::well);
                g.fillRoundedRectangle (button.reduced (1.0f), button.getHeight() * 0.5f - 1.0f);
                g.setColour (theme::livelook::text);
                g.drawText (tr ("Map"), button, juce::Justification::centred);
            }
            else if (owner.mapping)
            {
                auto button = cell.withTrimmedTop (cell.getHeight() - 15).reduced (8, 1).toFloat();
                g.setColour (col::accentMuted);
                g.fillRoundedRectangle (button, theme::radius::sm);
                g.setColour (col::textPrimary);
                g.drawText (tr ("Map"), button, juce::Justification::centred);
            }
        }
    }

    // the zone editor's buttons' strip (Live: above the chain list [SHOT]; a Drum Rack: under it, its column titles above)
    juce::Rectangle<int> zoneButtonStrip (const RackDoc& r) const
    {
        return (r.drum ? chainsFooter() : chains.withWidth (chainListWidth).withHeight (headerStrip)).reduced (4, 3);
    }

    // the rack's name as its title bar shows it (Live's Audio To menu: "<rack> | a Mix Bus")
    juce::String rackTitle (const RackDoc& r) const
    {
        return ! r.name.empty() ? str (r.name)
             : r.drum           ? tr ("Drum Rack")
             : r.kind == RackDoc::Kind::instrument ? tr ("Instrument Rack") : r.kind == RackDoc::Kind::midiEffect ? tr ("MIDI Effect Rack") : tr ("Audio Effect Rack");
    }
    // a chain's name in the list (a return chain with its letter: "a Mix Bus")
    juce::String slotName (const RackDoc& r, int slot) const
    {
        if (rack::isReturnSlot (r, slot))
            return str (rack::returnLabel (r, slot - (int) r.chains.size()));
        const auto* c = rack::chainAt (r, slot);
        return c != nullptr ? str (c->name) : juce::String();
    }

    void paintChains (juce::Graphics& g, const RackDoc& r)
    {
        g.setColour (col::bg1);
        g.fillRect (chains.reduced (1));
        auto strip = zoneButtonStrip (r);
        const auto instrumentLike = r.kind != RackDoc::Kind::audioEffect;
        const juce::String names[] { tr ("Key"), tr ("Vel"), tr ("Chain"), tr ("Hide") };
        for (int k = 3; k >= 0; --k)
        {
            if ((! instrumentLike && (k == 0 || k == 1)) || (r.drum && k == 0))
                continue;
            auto b = strip.removeFromRight (40).reduced (1, 0).toFloat();
            const auto lit = k < 3 ? zoneEditorKind() == k : r.zoneEditor < 0;
            g.setColour (lit ? col::accent : col::bg4);
            g.fillRoundedRectangle (b, theme::radius::sm);
            g.setColour (lit ? col::onAccent : col::textSecondary);
            g.drawText (names[k], b, juce::Justification::centred);
        }
        if (r.drum) // the column titles (Live: Chain, Receive, Play, Choke, Send-a, Send-b, Vol, Pan, Audio To)
        {
            const auto head = rowCells (r, chains.withHeight (headerStrip));
            g.setColour (col::textSecondary);
            const auto title = [&g] (const juce::String& text, juce::Rectangle<int> cell) {
                if (! cell.isEmpty())
                    g.drawFittedText (text, cell.reduced (2, 0), juce::Justification::centredLeft, 1, 1.0f);
            };
            title (tr ("Chain"), head.name);
            title (tr ("Receive"), head.receive);
            title (tr ("Play"), head.play);
            title (tr ("Choke"), head.choke);
            for (int k = 0; k < (int) head.sends.size(); ++k)
                title (tr ("Send-{0}", { str (rack::returnLetter (k)) }), head.sends[(std::size_t) k]);
            title (tr ("Vol"), head.vol);
            title (tr ("Pan"), head.pan);
            title (tr ("Audio To"), head.audioTo);
        }
        const juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (chainRowsArea (r));
        for (int slot = 0; slot < listedSlots (r); ++slot)
        {
            const auto& chain = *rack::chainAt (r, slot);
            const auto isReturn = rack::isReturnSlot (r, slot);
            auto row = slotRow (r, slot);
            if (row.getBottom() > chains.getBottom() && ! r.drum)
                break;
            if (! row.intersects (chains))
                continue;
            if (isReturn && slot == (int) r.chains.size()) // (the line between the chains and the return chains)
            {
                g.setColour (col::borderStrong);
                g.drawHorizontalLine (row.getY() - rowHeight / 2, (float) chains.getX() + 4.0f, (float) chains.getRight() - 4.0f);
            }
            if ((slot == r.selectedChain && emptyPadKey < 0) || (r.autoSelect && autoSelected (slot)))
            {
                g.setColour (col::accentMuted);
                g.fillRect (row);
            }
            const auto cells = rowCells (r, row, isReturn);
            auto nameCell = cells.name.toFloat();
            const auto tint = isReturn ? col::warning : chainColour (chain, slot); // (Live: return chains in their own colour)
            g.setColour (chain.active ? tint : tint.withSaturation (0.1f).darker (0.6f));
            g.fillRoundedRectangle (nameCell, theme::radius::sm);
            g.setColour (tint.getPerceivedBrightness() > 0.55f ? col::bg0 : col::textPrimary);
            g.drawText (slotName (r, slot), nameCell.reduced (4, 0), juce::Justification::centredLeft);
            const auto box = [&g] (juce::Rectangle<int> cell, const juce::String& text, bool enabled = true) {
                if (cell.isEmpty())
                    return;
                const auto b = cell.reduced (1, 0).toFloat();
                g.setColour (col::bg4);
                g.fillRoundedRectangle (b, theme::radius::sm);
                g.setColour (enabled ? col::textPrimary : col::textDisabled);
                g.drawFittedText (text, b.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 1.0f);
            };
            if (r.drum && ! isReturn)
            {
                const auto all = chain.receive < 0; // (Live greys Play and Choke out for "All Notes" [190ei B2])
                box (cells.receive, ioText (r, chain, 0));
                box (cells.play, ioText (r, chain, 1), ! all);
                box (cells.choke, ioText (r, chain, 2), ! all);
                for (int k = 0; k < (int) cells.sends.size(); ++k)
                {
                    const auto send = k < (int) chain.sends.size() ? chain.sends[(std::size_t) k] : RackSend {};
                    const auto cell = cells.sends[(std::size_t) k].reduced (1, 0).toFloat();
                    g.setColour (col::bg4);
                    g.fillRoundedRectangle (cell, theme::radius::sm);
                    g.setColour (col::info.withAlpha (send.on ? 0.55f : 0.2f));
                    g.fillRoundedRectangle (cell.withWidth (cell.getWidth() * std::clamp (rack::volumeValue (send.level) / rack::unityVolume, 0.0f, 1.0f)), theme::radius::sm);
                    g.setColour (send.on ? col::textPrimary : col::textDisabled);
                    g.drawFittedText (volumeText (send.level), cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                }
            }
            if (! cells.vol.isEmpty())
            {
                g.setColour (col::textPrimary);
                g.drawText (volumeText (chain.volume), cells.vol, juce::Justification::centred);
                g.drawText (panText (chain.pan), cells.pan, juce::Justification::centred);
                if (owner.mapping && inlineLook() && ! isReturn) // round 190nc: mappable in Map mode (Live tints them green)
                {
                    g.setColour (liveMapTint);
                    g.fillRect (cells.vol);
                    g.fillRect (cells.pan);
                    if (picked && picked->chain == slot && picked->target != RackMapping::Target::param)
                        paintBrackets (g, picked->target == RackMapping::Target::chainVolume ? cells.vol : cells.pan);
                }
            }
            auto led = cells.led.toFloat().withSizeKeepingCentre (9.0f, 9.0f);
            g.setColour (chain.active ? col::ledOn : col::ledOff);
            g.fillEllipse (led);
            auto solo = cells.solo.toFloat().reduced (1.0f, 2.0f);
            g.setColour (chain.solo ? col::warning : col::bg4);
            g.fillRoundedRectangle (solo, theme::radius::sm);
            g.setColour (chain.solo ? col::bg0 : col::textSecondary);
            g.drawText ("S", solo, juce::Justification::centred);
            if (r.drum)
                box (cells.audioTo, isReturn ? tr ("Rack Output") : ioText (r, chain, 3));
        }
        const auto rows = listedSlots (r) + (r.drum && r.showReturns && ! r.returns.empty() ? 1 : 0);
        const auto hintTop = headerStrip + (rows - listScroll) * rowHeight + 6;
        if (hintTop < chainRowsArea (r).getBottom() - chains.getY() - 14)
        {
            g.setColour (col::textDisabled);
            g.drawText (r.drum ? tr ("Drop an instrument or sample here")
                        : r.kind == RackDoc::Kind::instrument ? tr ("Drop an instrument or effect here") : tr ("Drop effects here"),
                        chains.withTrimmedTop (hintTop), juce::Justification::centredTop);
        }
    }

    // an I-O cell's text: Receive (a key / All), Play (a key), Choke (None / 1…16), Audio To (Live's "Rack Output", or
    // "<rack> | a Mix Bus" for a return chain, 190ei B1f)
    juce::String ioText (const RackDoc& r, const RackChain& c, int column) const
    {
        switch (column)
        {
            case 0: return c.receive < 0 ? tr ("All") : keyText (c.receive); // (Live's cell: "All" [190ei shots/live-drumrack-receive-allnotes.png])
            case 1: return keyText (c.play);
            case 2: return c.choke <= 0 ? tr ("None") : juce::String (c.choke);
            default: return audioToText (r, c.audioTo);
        }
    }
    juce::String audioToText (const RackDoc& r, int target) const
    {
        return target >= 0 && target < (int) r.returns.size() ? rackTitle (r) + " | " + str (rack::returnLabel (r, target)) : tr ("Rack Output");
    }

    // --- the pad view (Drum Rack) -----------------------------------------------------------------------------------
    // a pad's place in the 4 × 4 grid (empty when its row isn't shown)
    juce::Rectangle<int> padRect (const RackDoc& r, int key) const
    {
        const auto row = rack::padRow (key) - r.padScroll;
        if (row < 0 || row >= 4 || padGrid.isEmpty())
            return {};
        const auto cell = padGrid.getWidth() / 4;
        return { padGrid.getX() + (key % rack::drumPadColumns) * cell, padGrid.getY() + row * cell, cell - 3, cell - 3 };
    }
    // a pad's Mute, Play and Solo buttons (its bottom strip, Live's pad [MAN])
    juce::Rectangle<int> padButton (const juce::Rectangle<int>& pad, int k) const
    {
        auto strip = pad.withTrimmedTop (pad.getHeight() - 14).reduced (2, 1);
        const auto w = strip.getWidth() / 3;
        return strip.withX (strip.getX() + k * w).withWidth (w - 1);
    }
    int padAt (const RackDoc& r, juce::Point<int> p) const
    {
        for (int row = r.padScroll; row < r.padScroll + 4 && row < rack::drumPadRows; ++row)
            for (int col = 0; col < rack::drumPadColumns; ++col)
            {
                const auto key = rack::rowFirstKey (row) + col;
                if (padRect (r, key).contains (p))
                    return key;
            }
        return -1;
    }
    int selectedPadKey (const RackDoc& r) const
    {
        if (emptyPadKey >= 0)
            return emptyPadKey;
        if (r.chains.empty()) // (Live's new Drum Rack: C1 selected [190ei shots/live-drumrack-empty.png])
            return rack::drumFirstPad;
        return r.selectedChain >= 0 && r.selectedChain < (int) r.chains.size() ? r.chains[(std::size_t) r.selectedChain].receive : -1;
    }
    static int firstFreeKey (const RackDoc& r)
    {
        for (int k = rack::drumFirstPad; k < rack::drumPadCount; ++k)
            if (rack::padChain (r, k) < 0)
                return k;
        for (int k = 0; k < rack::drumFirstPad; ++k)
            if (rack::padChain (r, k) < 0)
                return k;
        return rack::drumFirstPad;
    }
    void setPadScroll (int row)
    {
        edit ([v = juce::jlimit (0, rack::drumPadRows - 4, row)] (PatcherDoc& d) { rack::rackOf (d)->padScroll = v; }, false);
    }
    int channelOfRack() const { return automation && automation->kind == AutomationTargetKind::channelParam ? automation->index : -1; }

    static juce::Colour padLitColour() { return theme::livelook::active() ? juce::Colour (0xffffad56) : col::accent; }

    void paintPads (juce::Graphics& g, const RackDoc& r)
    {
        g.setColour (theme::livelook::active() ? theme::livelook::surface : col::bg1);
        g.fillRect (pads.reduced (1));
        // the overview: all 128 pads, 32 rows of 4 (C-2 at the bottom), the shown rows framed
        const auto rowH = (float) overview.getHeight() / (float) rack::drumPadRows;
        const auto colW = (float) overview.getWidth() / (float) rack::drumPadColumns;
        for (int row = 0; row < rack::drumPadRows; ++row)
            for (int c = 0; c < rack::drumPadColumns; ++c)
            {
                const auto key = rack::rowFirstKey (row) + c;
                const auto chain = rack::padChain (r, key);
                g.setColour (chain >= 0 && padLit (key) ? padLitColour() : chain >= 0 ? chainColour (r.chains[(std::size_t) chain], chain) : col::bg3);
                g.fillRect (juce::Rectangle<float> ((float) overview.getX() + (float) c * colW, (float) overview.getY() + (float) row * rowH, colW - 1.0f, std::max (1.0f, rowH - 1.0f)));
            }
        g.setColour (col::accent);
        g.drawRect (juce::Rectangle<float> ((float) overview.getX() - 1.0f, (float) overview.getY() + (float) r.padScroll * rowH - 1.0f, (float) overview.getWidth() + 1.0f, rowH * 4.0f + 1.0f), 1.0f);

        const auto selected = selectedPadKey (r);
        for (int row = r.padScroll; row < r.padScroll + 4 && row < rack::drumPadRows; ++row)
            for (int c = 0; c < rack::drumPadColumns; ++c)
            {
                const auto key = rack::rowFirstKey (row) + c;
                const auto pad = padRect (r, key);
                const auto chainIndex = rack::padChain (r, key);
                if (chainIndex < 0)
                {
                    g.setColour (col::bg2);
                    g.fillRoundedRectangle (pad.toFloat(), theme::radius::sm);
                    g.setColour (col::border);
                    g.drawRoundedRectangle (pad.toFloat().reduced (0.5f), theme::radius::sm, 1.0f);
                    g.setColour (col::textDisabled);
                    g.drawText (keyText (key), pad, juce::Justification::centred);
                }
                else if (theme::livelook::active())
                {
                    // Live 12.4's pad (round 190jn; 190ei mn_drumrack-choke-menu.png 645..860 × 828..990): a #242424 frame,
                    // the name area #B5B5B5 (selected #637E86) with #070707 ink, the M ▶ S strip in #363636 cells with
                    // #B5B5B5 letters; lit buttons keep LYNX's colours (Live's lit pad buttons were not captured)
                    namespace ll = theme::livelook;
                    const auto& chain = r.chains[(std::size_t) chainIndex];
                    g.setColour (ll::separator);
                    g.fillRect (pad);
                    const auto nameArea = pad.reduced (1).withTrimmedBottom (14);
                    g.setColour (key == selected ? ll::selectionUnfocused : chain.active ? ll::padName : ll::padName.withMultipliedBrightness (0.7f));
                    g.fillRect (nameArea);
                    g.setColour (ll::ink);
                    g.drawFittedText (str (chain.name), nameArea.reduced (3, 0), juce::Justification::centredTop, 2, 1.0f);
                    const bool lit[] { ! chain.active, previewKey == key, chain.solo };
                    const char* labels[] { "M", "\xe2\x96\xb6", "S" };
                    const juce::Colour on[] { col::warning, col::accent, col::warning };
                    for (int k = 0; k < 3; ++k)
                    {
                        const auto b = padButton (pad, k).toFloat();
                        g.setColour (lit[k] ? on[k] : ll::surface);
                        g.fillRect (b);
                        // (round 190lr: a sounding pad's ▶ glyph turns Live's orange, its cell stays)
                        g.setColour (lit[k] ? col::bg0 : k == 1 && padLit (key) ? padLitColour() : k == 1 ? ll::raised.brighter (0.3f) : ll::text);
                        g.drawText (lynx::utf8text::toJuce (labels[k]), b, juce::Justification::centred);
                    }
                }
                else
                {
                    const auto& chain = r.chains[(std::size_t) chainIndex];
                    const auto tint = chainColour (chain, chainIndex);
                    g.setColour (col::bg3);
                    g.fillRoundedRectangle (pad.toFloat(), theme::radius::sm);
                    g.setColour (chain.active ? tint : tint.withSaturation (0.1f).darker (0.6f));
                    g.fillRect (pad.withHeight (3).reduced (2, 0));
                    g.setColour (chain.active ? col::textPrimary : col::textDisabled);
                    g.drawFittedText (str (chain.name), pad.withTrimmedTop (4).withTrimmedBottom (15).reduced (3, 0), juce::Justification::centred, 2, 1.0f);
                    // Mute (lit when the pad is muted), Play (held: the preview), Solo
                    const bool lit[] { ! chain.active, previewKey == key, chain.solo };
                    const char* labels[] { "M", "\xe2\x96\xb6", "S" };
                    const juce::Colour on[] { col::warning, col::accent, col::warning };
                    for (int k = 0; k < 3; ++k)
                    {
                        const auto b = padButton (pad, k).toFloat();
                        g.setColour (lit[k] ? on[k] : col::bg4);
                        g.fillRoundedRectangle (b, 2.0f);
                        g.setColour (lit[k] ? col::bg0 : k == 1 && padLit (key) ? padLitColour() : col::textSecondary); // (round 190lr)
                        g.drawText (lynx::utf8text::toJuce (labels[k]), b, juce::Justification::centred);
                    }
                }
                if (key == selected && ! (chainIndex >= 0 && theme::livelook::active())) // (Live: the selected pad's fill)
                {
                    g.setColour (col::accent);
                    g.drawRoundedRectangle (pad.toFloat().reduced (0.5f), theme::radius::sm, 2.0f);
                }
                if (drag == Drag::pad && dragKey >= 0 && key != dragKey && pad.contains (owner.getMouseXYRelative()))
                {
                    g.setColour (col::accent.withAlpha (theme::alpha::fill));
                    g.fillRoundedRectangle (pad.toFloat(), theme::radius::sm);
                }
            }
    }

    void paintZones (juce::Graphics& g, const RackDoc& r)
    {
        g.setColour (col::bg0);
        g.fillRect (zones.reduced (1));
        const auto rulerRow = zoneRow (0).withY (zones.getY() + 2).withHeight (headerStrip - 4);
        g.setColour (col::textSecondary);
        for (int v = 0; v <= 127; v += 16)
            g.drawText (juce::String (v), juce::Rectangle<float> (zoneX (rulerRow, (float) v) - 10.0f, (float) rulerRow.getY(), 20.0f, (float) rulerRow.getHeight()),
                        juce::Justification::centred);
        g.setColour (col::bg2);
        for (int v = 8; v < 128; v += 8)
        {
            const auto x = zoneX (rulerRow, (float) v);
            g.drawVerticalLine (juce::roundToInt (x), (float) (zones.getY() + headerStrip), (float) zones.getBottom() - 2.0f);
        }
        for (int c = 0; c < (int) r.chains.size(); ++c)
        {
            const auto row = zoneRow (c);
            if (row.getBottom() > zones.getBottom())
                break;
            if (row.getY() < zones.getY() + headerStrip) // (a Drum Rack's list scrolled past it)
                continue;
            if (c == r.selectedChain)
            {
                g.setColour (col::accentMuted.withAlpha (theme::alpha::half));
                g.fillRect (row);
            }
            const auto z = zoneOf (r.chains[(std::size_t) c]);
            const auto x0 = zoneX (row, (float) z.lo), x1 = zoneX (row, (float) z.hi + 1.0f);
            const auto f0 = zoneX (row, (float) z.fadeLo), f1 = zoneX (row, (float) z.fadeHi + 1.0f);
            const auto top = (float) row.getY() + 3.0f, mid = (float) row.getY() + 7.0f, bottom = (float) row.getBottom() - 2.0f;
            g.setColour (chainColour (r.chains[(std::size_t) c], c).interpolatedWith (col::info, 0.55f).withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, mid, x1, bottom));
            // the fades: a line ramping up to the full part [SHOT]
            juce::Path ramp;
            ramp.startNewSubPath (x0, mid);
            ramp.lineTo (f0, top);
            ramp.lineTo (f1, top);
            ramp.lineTo (x1, mid);
            g.setColour (col::textPrimary);
            g.strokePath (ramp, juce::PathStrokeType (1.2f));
        }
        if (r.zoneEditor == 2) // the chain selector [SHOT: a marker over the ruler]
        {
            const auto x = zoneX (rulerRow, r.selector + 0.5f);
            g.setColour (col::automation);
            g.fillRect (juce::Rectangle<float> (x - 2.0f, (float) zones.getY() + 2.0f, 4.0f, (float) (zones.getHeight() - 4)).withHeight ((float) headerStrip));
            g.drawText (juce::String (juce::roundToInt (r.selector)), juce::Rectangle<float> (x + 3.0f, (float) zones.getY() + 2.0f, 30.0f, 14.0f), juce::Justification::centredLeft);
        }
    }

    // the devices pane's chain: the selected one (a Drum Rack's empty pad picked, or no pads yet: none)
    const std::vector<int>& shownDevices (const RackDoc& r) const
    {
        static const std::vector<int> none;
        if (r.drum && (emptyPadKey >= 0 || rack::chainAt (r, r.selectedChain) == nullptr))
            return none;
        return rack::devices (r, r.selectedChain);
    }
    bool emptyPadPane (const RackDoc& r) const { return r.drum && (emptyPadKey >= 0 || rack::chainAt (r, r.selectedChain) == nullptr); }

    void paintDevices (juce::Graphics& g, const RackDoc& r)
    {
        const auto& list = shownDevices (r);
        // the chain's bracket (Live: the rack's devices sit between brackets)
        g.setColour (col::borderStrong);
        g.drawRect (devices.reduced (1));
        const juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (devices.reduced (2));
        if (deviceScroll > 0 || devicesContentWidth (r) - deviceScroll > devices.getWidth()) // (more to the side: a scroll bar)
        {
            const auto track = devices.reduced (6, 0).removeFromBottom (5).translated (0, -2).toFloat();
            const auto content = (float) devicesContentWidth (r);
            g.setColour (col::bg4);
            g.fillRoundedRectangle (track.withX (track.getX() + track.getWidth() * (float) deviceScroll / content)
                                        .withWidth (track.getWidth() * (float) devices.getWidth() / content), 2.0f);
        }
        int i = 0;
        for (const auto n : list)
        {
            const auto card = deviceCard (i++);
            const auto& node = shown.nodes[(std::size_t) n];
            g.setColour (col::bg3);
            g.fillRoundedRectangle (card.toFloat(), theme::radius::md);
            auto title = card.withHeight (20).reduced (4, 2);
            const auto enabled = node.generator || node.effect.enabled;
            g.setColour (enabled ? col::ledOn : col::ledOff);
            g.fillEllipse (title.removeFromLeft (12).toFloat().withSizeKeepingCentre (9.0f, 9.0f));
            g.setColour (col::textPrimary);
            g.drawFittedText (nodeName (n), title.withTrimmedLeft (4), juce::Justification::centredLeft, 1, 1.0f);
            g.setColour (col::textSecondary);
            const auto kind = node.generator ? (node.channel.instrument == InstrumentKind::vfx ? tr ("MIDI effect") : tr ("Instrument")) : tr ("Effect");
            g.drawText (kind, card.withTrimmedTop (24).withHeight (14), juce::Justification::centred);
            auto open = card.withTrimmedTop (card.getHeight() - 26).reduced (10, 4).toFloat();
            g.setColour (col::bg4);
            g.fillRoundedRectangle (open, theme::radius::sm);
            g.setColour (col::textPrimary);
            g.drawText (tr ("Edit"), open, juce::Justification::centred);
        }
        // the "+" card: add a device to the selected chain (a Drum Rack's empty pad: its instrument, Live's "Drop an
        // instrument or sample here")
        const auto plus = deviceCard (i).toFloat();
        if (emptyPadPane (r))
        {
            g.setColour (col::textDisabled);
            g.drawFittedText (tr ("Drop an instrument or sample here"), devices.withTrimmedLeft (deviceWidth + 12).reduced (8), juce::Justification::centredLeft, 3);
        }
        else if (list.empty()) // (round 190hr: an empty chain is Live's drop area, "Drop Audio Effects Here" [190gu shot])
        {
            g.setColour (col::textDisabled);
            g.drawFittedText (r.kind == RackDoc::Kind::instrument ? tr ("Drop an instrument or effect here") : tr ("Drop effects here"),
                              devices.withTrimmedLeft (deviceWidth + 12).reduced (8), juce::Justification::centredLeft, 3);
        }
        g.setColour (col::bg1);
        g.fillRoundedRectangle (plus, theme::radius::md);
        g.setColour (col::textSecondary);
        g.setFont (theme::font (theme::type::title));
        g.drawText ("+", plus, juce::Justification::centred);
        g.setFont (theme::font (theme::type::caption));
    }

    // --- round 190nc (DL-95): the chain's devices inline, in Live's device chrome --------------------------------------
    static void paintBrackets (juce::Graphics& g, juce::Rectangle<int> box)
    {
        // Live's picked parameter (190my B2): four L-shaped corners, 7 px arms, 1 px, #919191
        g.setColour (liveMapBracket);
        const auto x0 = box.getX(), y0 = box.getY(), x1 = box.getRight() - 1, y1 = box.getBottom() - 1;
        g.fillRect (x0, y0, 7, 1), g.fillRect (x0, y0, 1, 7);
        g.fillRect (x1 - 6, y0, 7, 1), g.fillRect (x1, y0, 1, 7);
        g.fillRect (x0, y1, 7, 1), g.fillRect (x0, y1 - 6, 1, 7);
        g.fillRect (x1 - 6, y1, 7, 1), g.fillRect (x1, y1 - 6, 1, 7);
    }

    void paintInline (juce::Graphics& g, const RackDoc& r)
    {
        namespace ll = theme::livelook;
        const juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (devices);
        for (const auto& c : inlineCards)
            if (g.clipRegionIntersects (c.box))
                paintInlineCard (g, r, c);
        if (! inlineAdd.isEmpty() && g.clipRegionIntersects (inlineAdd))
        {
            const bool hot = inlineAdd.contains (owner.getMouseXYRelative()) && owner.isMouseOver();
            g.setColour (hot ? ll::raised : ll::surface);
            g.fillRoundedRectangle (inlineAdd.toFloat(), 3.0f);
            g.setColour (hot ? col::textPrimary : ll::text);
            if (inlineCards.empty()) // (an empty chain: Live's drop area, "Drop Audio Effects Here")
            {
                g.setFont (theme::font (theme::type::small));
                g.drawFittedText (emptyPadPane (r)                         ? tr ("Drop an instrument or sample here")
                                  : r.kind == RackDoc::Kind::instrument ? tr ("Drop an instrument or effect here")
                                                                         : tr ("Drop effects here"),
                                  inlineAdd.reduced (10), juce::Justification::centred, 3);
            }
            else
            {
                g.setFont (theme::font (theme::px (22.0f)));
                g.drawText ("+", inlineAdd, juce::Justification::centred, false);
            }
        }
    }

    void paintInlineCard (juce::Graphics& g, const RackDoc& r, const InlineCard& c)
    {
        namespace ll = theme::livelook;
        const auto& node = shown.nodes[(std::size_t) c.node];
        const bool on = node.generator || node.effect.enabled;
        const bool selected = c.node == selectedNode;
        const auto box = c.box.toFloat();
        const auto bar = selected ? ll::selectionUnfocused : ll::raised;
        g.setColour (c.folded ? bar : ll::surface);
        g.fillRoundedRectangle (box, 3.0f);
        if (! c.folded)
        {
            juce::Path title;
            title.addRoundedRectangle (box.getX(), box.getY(), box.getWidth(), (float) inlineTitle, 3.0f, 3.0f, true, true, false, false);
            g.setColour (bar);
            g.fillPath (title);
        }
        ll::drawPower (g, inlineLed (c).toFloat(), on);
        g.setColour (selected ? ll::ink : ll::text);
        g.setFont (theme::font (theme::type::small));
        if (c.folded)
        {
            drawSideways (g, nodeName (c.node), c.box.withTrimmedTop (inlineTitle));
            return;
        }
        g.drawText (nodeName (c.node), inlineTitleBar (c).withTrimmedLeft (20).withTrimmedRight (20), juce::Justification::centredLeft, true);
        {
            // the window well: a small frame with its title band (the Device View's)
            const auto well = inlineWindow (c).toFloat();
            g.setColour (ll::drawWell (g, well, false));
            const auto f = juce::Rectangle<float> (7.0f, 6.0f).withCentre (well.getCentre());
            g.drawRect (f, 1.0f);
            g.fillRect (f.withHeight (2.0f));
        }
        const auto body = [&] {
            if (c.params.empty()) // a plugin, an instrument, a rack: its name in a well (its own window has its controls)
            {
                const auto area = c.box.withTrimmedTop (inlineTitle + 6).reduced (8, 0).withHeight (80);
                g.setColour (ll::well);
                g.fillRect (area);
                g.setColour (col::textSecondary);
                g.setFont (theme::font (theme::type::small, true));
                g.drawFittedText (nodeName (c.node), area.reduced (6), juce::Justification::centred, 2);
                return;
            }
            const auto& info = effectInfo (node.effect.kind);
            for (int k = 0; k < (int) c.params.size(); ++k)
            {
                const auto p = c.params[(std::size_t) k];
                const auto cell = inlineKnob (c, k);
                int mappedIndex = -1;
                const auto macro = rack::macroOf (r, paramMapping (c.node, p), &mappedIndex);
                const auto mapping = owner.mapping;
                if (mapping)
                {
                    g.setColour (macro >= 0 ? liveMapped : liveMappable);
                    g.fillRect (cell);
                }
                const auto hot = knobNode == c.node && knobParam == p;
                auto rr = cell;
                g.setColour (hot ? col::textPrimary : ll::text);
                g.setFont (theme::font (theme::type::small));
                g.drawText (str (info.params[(std::size_t) p].name), rr.removeFromTop (14), juce::Justification::centred, true);
                const auto knob = rr.removeFromTop (30).toFloat().withSizeKeepingCentre (27.0f, 27.0f);
                const auto dim = macro >= 0; // (a macro drives it: Live greys it)
                if (dim)
                    g.beginTransparencyLayer (0.5f);
                ll::drawKnob (g, knob, nodeValue (c.node, p), std::clamp (info.params[(std::size_t) p].defaultValue, 0.0f, 1.0f));
                g.setColour (hot ? col::textPrimary : ll::text);
                g.drawText (nodeValueText (c.node, p), rr.removeFromTop (14), juce::Justification::centred, true);
                if (dim)
                    g.endTransparencyLayer();
                if (mapping && macro >= 0) // "M n" at the top right
                {
                    const auto label = juce::Rectangle<int> (cell.getRight() - 21, cell.getY(), 21, 13);
                    g.setColour (liveMapWell);
                    g.fillRect (label);
                    g.setColour (ll::raised);
                    g.fillRect (label.reduced (1));
                    g.setColour (ll::text);
                    g.setFont (theme::font (theme::type::small));
                    g.drawText ("M " + juce::String (macro + 1), label, juce::Justification::centred, false);
                }
                if (mapping && picked && picked->target == RackMapping::Target::param && picked->node == c.node && picked->param == p)
                    paintBrackets (g, cell);
            }
        };
        if (on)
            body();
        else // switched off: its controls dim (the Device View's)
        {
            g.beginTransparencyLayer (0.45f);
            body();
            g.endTransparencyLayer();
        }
    }

    // round 190nc: the Macro Mappings list in Live's look (190mv mm6 / 190my l8, the Browser's place)
    // Live's column widths (453 px wide there), scaled down when the Browser is narrower so Min and Max stay in view
    std::array<int, 5> liveMapColumns() const
    {
        std::array<int, 5> w {};
        const auto total = 442, have = std::max (120, mapList.getWidth() - 8);
        for (int k = 0; k < 5; ++k)
            w[(std::size_t) k] = have >= total ? liveMapWidths[k] : liveMapWidths[k] * have / total;
        return w;
    }
    juce::Rectangle<int> liveMapRow (int i) const { return { mapList.getX(), mapList.getY() + liveMapTitle + liveMapHeader + i * liveMapPitch, mapList.getWidth(), liveMapPitch - 1 }; }
    juce::String mappingValueText (const RackMapping& x, float v) const
    {
        if (x.target == RackMapping::Target::chainVolume)
            return volumeText (rack::volumeGain (v));
        if (x.target == RackMapping::Target::chainPan)
            return panText (v * 2.0f - 1.0f);
        if (x.target == RackMapping::Target::selector)
            return juce::String (juce::roundToInt (v * 127.0f));
        if (x.node >= 0 && x.node < (int) shown.nodes.size())
        {
            const auto& node = shown.nodes[(std::size_t) x.node];
            if (! node.generator && node.effect.kind != EffectKind::plugin && node.effect.kind != EffectKind::patcher)
                if (const auto text = str (formatEffectParam (node.effect.kind, x.param, v, engine.getSong().bpm)); text.isNotEmpty())
                    return text;
        }
        return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    }
    void paintMapListLive (juce::Graphics& g, const RackDoc& r)
    {
        namespace ll = theme::livelook;
        g.setColour (ll::surface);
        g.fillRect (mapList);
        g.setFont (theme::font (theme::type::small));
        g.setColour (ll::text);
        g.drawText (tr ("Macro Mappings"), mapList.withHeight (liveMapTitle).withTrimmedLeft (6), juce::Justification::centredLeft, true);
        const auto head = juce::Rectangle<int> (mapList.getX(), mapList.getY() + liveMapTitle, mapList.getWidth(), liveMapHeader);
        g.setColour (ll::raised);
        g.fillRect (head);
        const juce::String titles[] { tr ("Macro"), tr ("Path"), tr ("Name"), tr ("Min"), tr ("Max") };
        const auto widths = liveMapColumns();
        auto x = mapList.getX();
        for (int k = 0; k < 5; ++k)
        {
            const auto cell = juce::Rectangle<int> (x, head.getY(), widths[(std::size_t) k], head.getHeight());
            g.setColour (ll::text);
            g.setFont (theme::font (theme::type::small, true));
            g.drawFittedText (titles[k], cell.reduced (4, 0).withTrimmedRight (k == 0 ? 12 : 0), juce::Justification::centredLeft, 1, 1.0f);
            if (k == 0) // (Live sorts by macro: its ▲, rows of whole pixels)
            {
                g.setColour (juce::Colour (0xff5c5c5c));
                for (int row = 0; row < 4; ++row)
                    g.fillRect (cell.getRight() - 12 + 3 - row, cell.getCentreY() - 2 + row, 1 + 2 * row, 1);
            }
            x += widths[(std::size_t) k];
            g.setColour (liveListLine);
            g.fillRect (x - 1, head.getY() + 3, 1, head.getHeight() - 6);
        }
        int i = 0;
        for (int m = 0; m < rackMacroCount; ++m)
            for (const auto& mp : r.macros[(std::size_t) m].mappings)
            {
                const auto row = liveMapRow (i++);
                if (row.getBottom() > mapList.getBottom())
                    return;
                g.setColour (ll::separator);
                g.fillRect (row.getX(), row.getBottom(), row.getWidth(), 1);
                auto cells = row;
                const auto macroCellArea = cells.removeFromLeft (widths[0]);
                g.setColour (ll::padName); // (the macro's plate: mapped)
                g.fillRect (macroCellArea);
                g.setColour (ll::ink);
                g.setFont (theme::font (theme::type::small));
                g.drawText (macroName (m), macroCellArea.reduced (5, 0), juce::Justification::centredLeft, true);
                g.setColour (ll::text);
                g.drawText (mappingPath (mp).fromLastOccurrenceOf (" | ", false, false), cells.removeFromLeft (widths[1]).reduced (4, 0), juce::Justification::centredLeft, true);
                g.drawText (mappingName (mp), cells.removeFromLeft (widths[2]).reduced (4, 0), juce::Justification::centredLeft, true);
                for (const auto low : { true, false })
                {
                    const auto column = cells.removeFromLeft (widths[low ? 3 : 4]);
                    const auto field = column.withSizeKeepingCentre (std::min (48, column.getWidth() - 2), 13);
                    g.setColour (liveMapWellRim);
                    g.fillRect (field);
                    g.setColour (low ? liveMinField : liveMaxField);
                    g.fillRect (field.reduced (1));
                    g.setColour (ll::text);
                    g.drawFittedText (mappingValueText (mp, low ? mp.min : mp.max), field.reduced (1, 0), juce::Justification::centred, 1, 1.0f);
                }
            }
        if (i == 0)
        {
            g.setColour (ll::text.withAlpha (0.6f));
            g.drawFittedText (tr ("Click a device parameter, then a macro's Map button"), mapList.withTrimmedTop (liveMapTitle + liveMapHeader + 8).reduced (8, 0),
                              juce::Justification::centredTop, 2);
        }
    }

    void paintMapList (juce::Graphics& g, const RackDoc& r)
    {
        if (theme::livelook::active())
            return paintMapListLive (g, r);
        g.setColour (col::bg1);
        g.fillRect (mapList);
        auto head = mapList.withHeight (22).reduced (4, 2);
        g.setColour (col::textSecondary);
        g.setFont (theme::font (theme::type::caption, true));
        const int widths[] { 66, 104, 84, 34, 34 };
        const juce::String titles[] { tr ("Macro"), tr ("Path"), tr ("Name"), tr ("Min"), tr ("Max") };
        for (int k = 0; k < 5; ++k)
            g.drawText (titles[k], head.removeFromLeft (widths[k]), juce::Justification::centredLeft);
        g.setFont (theme::font (theme::type::caption));
        int i = 0;
        for (int m = 0; m < rackMacroCount; ++m)
            for (const auto& x : r.macros[(std::size_t) m].mappings)
            {
                auto row = mapRow (i++);
                if (row.getBottom() > mapList.getBottom())
                    return;
                g.setColour (col::textPrimary);
                g.drawFittedText (macroName (m), row.removeFromLeft (widths[0]), juce::Justification::centredLeft, 1, 1.0f);
                g.drawFittedText (mappingPath (x), row.removeFromLeft (widths[1]), juce::Justification::centredLeft, 1, 1.0f);
                g.drawFittedText (mappingName (x), row.removeFromLeft (widths[2]), juce::Justification::centredLeft, 1, 1.0f);
                for (const auto v : { x.min, x.max })
                {
                    auto cell = row.removeFromLeft (widths[3]).reduced (1, 1).toFloat();
                    g.setColour (col::bg4);
                    g.fillRoundedRectangle (cell, theme::radius::sm);
                    g.setColour (col::info);
                    g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + "%", cell, juce::Justification::centred);
                }
            }
        if (i == 0)
        {
            g.setColour (col::textDisabled);
            g.drawFittedText (tr ("Click a macro's Map button to assign a parameter"), mapList.withTrimmedTop (30).reduced (8), juce::Justification::centredTop, 2);
        }
    }

    // --- mouse ------------------------------------------------------------------------------------------------------
    void mouseDown (const juce::MouseEvent& e)
    {
        const auto* r = rack();
        if (r == nullptr)
            return;
        const auto p = e.getPosition();
        drag = Drag::none;
        dragStart = p;
        if (ownHeader && toggleOn && powerLed().expanded (3).contains (p))
            return toggleOn();
        if (ownHeader && header.contains (p) && e.getNumberOfClicks() > 1)
            return renameRack();

        const auto items = columnItems();
        for (int k = 0; k < (int) items.size(); ++k)
            if (columnButton (k).contains (p))
            {
                const auto item = items[(std::size_t) k];
                edit ([item] (PatcherDoc& d) { toggleColumn (*rack::rackOf (d), item); });
                return;
            }
        if (const auto* now = rack(); now != nullptr && autoSelectButton (*now).contains (p) && ! e.mods.isPopupMenu()) // round 190mr (DL-92)
            return edit ([on = ! now->autoSelect] (PatcherDoc& d) { rack::rackOf (d)->autoSelect = on; }, false);
        if (saveButton().contains (p) && ! e.mods.isPopupMenu())
            return saveLivePreset();

        if (variations.contains (p))
            return variationsDown (e, *r);
        if (macros.contains (p) && owner.mapping)
            for (int m = 0; m < r->shownMacros; ++m)
                if (macroCell (m).withTrimmedTop (macroCell (m).getHeight() - 15).contains (p))
                {
                    // round 190nc (Live, 190my B2): a parameter picked first goes to this macro; nothing picked: LYNX's
                    // menu of what it can drive
                    if (picked && ! e.mods.isPopupMenu())
                        return mapPicked (m);
                    return showMapMenu (m);
                }
        if (macros.contains (p) && e.mods.isPopupMenu())
            for (int m = 0; m < r->shownMacros; ++m)
                if (macroCell (m).withHeight (16).contains (p))
                    return showMacroMenu (m);
        if (pads.contains (p))
            return padsDown (e, *r);
        if (chains.contains (p))
            return chainsDown (e, *r);
        if (zones.contains (p))
            return zonesDown (e, *r);
        if (devices.contains (p))
            return inlineShown() ? inlineDown (e, *r) : devicesDown (e, *r);
        if (mapList.contains (p))
            return mapListDown (e, *r);
    }

    // round 190nc (DL-95): a click on the inline devices — the power disc, the window well, the title (select; double-click
    // folds), a knob (drag; double-click / Alt resets; Map mode: picks it), "+" / the drop area (add)
    void inlineDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        for (const auto& c : inlineCards)
        {
            if (! c.box.contains (p))
                continue;
            const auto n = c.node;
            if (e.mods.isPopupMenu())
                return showDeviceMenu (r.selectedChain, c.position, n);
            const auto& node = shown.nodes[(std::size_t) n];
            if (inlineLed (c).expanded (2).contains (p))
            {
                if (! node.generator)
                    edit ([n] (PatcherDoc& d) {
                        if (n < (int) d.nodes.size())
                        {
                            d.nodes[(std::size_t) n].effect.enabled = ! d.nodes[(std::size_t) n].effect.enabled;
                            rack::compile (d);
                        }
                    });
                return;
            }
            if (! c.folded && inlineWindow (c).contains (p))
                return openDevice (n);
            if (c.folded || inlineTitleBar (c).contains (p))
            {
                selectedNode = n;
                if (e.getNumberOfClicks() > 1)
                    toggleFold (n);
                owner.repaint();
                return;
            }
            for (int k = 0; k < (int) c.params.size(); ++k)
            {
                if (! inlineKnob (c, k).contains (p))
                    continue;
                const auto param = c.params[(std::size_t) k];
                if (owner.mapping) // (Live: picking leaves the device's selection as it is, 190my l8)
                    return pick (paramMapping (n, param));
                selectedNode = n;
                if (rack::macroOf (r, paramMapping (n, param)) >= 0) // (a macro drives it)
                    return;
                if (ui::isResetClick (e) || e.getNumberOfClicks() > 1)
                {
                    setNodeValue (n, param, std::clamp (effectInfo (node.effect.kind).params[(std::size_t) param].defaultValue, 0.0f, 1.0f), true);
                    return;
                }
                drag = Drag::inlineKnob;
                knobNode = n, knobParam = param;
                dragStartValue = nodeValue (n, param);
                setNodeValue (n, param, dragStartValue, true); // (the drag's one undo step)
                ui::postHint ({ str (effectInfo (node.effect.kind).params[(std::size_t) param].name), nodeValueText (n, param), false, false }, 1200);
                owner.repaint();
                return;
            }
            selectedNode = n;
            owner.repaint();
            return;
        }
        if (inlineAdd.contains (p))
        {
            if (emptyPadPane (r))
                return showPadAddMenu (emptyPadKey >= 0 ? emptyPadKey : firstFreeKey (r));
            showAddMenu (r.selectedChain);
        }
    }
    // --- round 190yz: Live's extract (ledger A-InstrumentRack:4.5:c9d4e6, B-AudioEffectRack:4.5:c30590,
    // B-LiveAudioEffectRack:3.0:42455c, A-DrumRack:4.5:a19567) -------------------------------------------------------
    // A chain row or a pad dragged out of the rack carries the chain (a pad: all its chains) in a new rack of the same
    // kind, as a Browser device drag does (BrowserComponent::startPluginDrag): the drop targets that take a dragged
    // instrument or effect take it — the Clip-launch grid's drop area (a new MIDI / audio track, Live's), a track,
    // the Channel Rack (a new channel), a mixer track. The source rack keeps the chain (a copy); the drop is one undo step.
    bool extractPayload (int chain, int padKey, std::optional<ChannelDef>& channel, std::optional<EffectSlot>& slot) const
    {
        const auto* r = rack::rackOf (shown);
        if (r == nullptr)
            return false;
        auto doc = padKey >= 0 ? rack::extractPad (shown, padKey) : rack::extractChain (shown, chain);
        if (! doc)
            return false;
        const auto name = padKey >= 0 ? rack::padName (*r, padKey) : rack::extractName (shown, chain);
        if (r->kind == RackDoc::Kind::audioEffect)
            slot = rack::extractedSlot (std::move (*doc));
        else
            channel = rack::extractedChannel (std::move (*doc), name);
        return true;
    }
    // the main window's drag container when the rack is in a floating window of its own
    juce::Component* dragContainerOwner() const
    {
        if (juce::DragAndDropContainer::findParentDragContainerFor (&owner) != nullptr)
            return nullptr;
        auto& desktop = juce::Desktop::getInstance();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto* w = dynamic_cast<juce::ResizableWindow*> (desktop.getComponent (i)))
                if (auto* content = w->getContentComponent(); dynamic_cast<juce::DragAndDropContainer*> (content) != nullptr)
                    return content;
        return nullptr;
    }
    void startExtract (int chain, int padKey)
    {
        engine.capturePluginStates(); // (a plugin in the chain goes with its state now)
        refresh();
        std::optional<ChannelDef> channel;
        std::optional<EffectSlot> slot;
        if (! extractPayload (chain, padKey, channel, slot))
            return;
        const auto label = channel ? str (channel->name) : str (rack::rackOf (slot->patcher)->name);
        juce::Image image (juce::Image::ARGB, 150, 22, true);
        {
            juce::Graphics g (image);
            g.setColour (col::bg4.withAlpha (0.9f));
            g.fillRoundedRectangle (image.getBounds().toFloat().reduced (1.0f), theme::radius::sm);
            g.setColour (col::textPrimary);
            g.setFont (theme::font (theme::px (12.0f)));
            g.drawFittedText (label, image.getBounds().reduced (6, 0), juce::Justification::centredLeft, 1, 1.0f);
        }
        std::function<std::optional<ChannelDef>()> generator;
        std::function<std::optional<EffectSlot>()> effect;
        if (channel)
            generator = [c = std::move (*channel)] { return std::optional<ChannelDef> (c); };
        else
            effect = [x = std::move (*slot)] { return std::optional<EffectSlot> (x); };
        BrowserComponent::startPluginDrag (owner, std::move (generator), std::move (effect), label, image, dragContainerOwner());
    }

    void toggleFold (int n)
    {
        if (foldedNodes.erase (n) == 0)
            foldedNodes.insert (n);
        owner.resized(); // (the rack's width changes: the Device View lays its chain out again)
        owner.repaint();
    }

    void variationsDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        if (newButton().contains (p))
            return edit ([] (PatcherDoc& d) { rack::storeVariation (d); });
        if (r.morphOn && morphSlider().contains (p))
        {
            drag = Drag::morph;
            return mouseDrag (e);
        }
        for (int v = 0; v < (int) r.variations.size(); ++v)
        {
            const auto row = variationRow (v);
            if (! row.contains (p))
                continue;
            if (e.mods.isPopupMenu())
                return showVariationMenu (v);
            if (p.x < row.getX() + 16)
                return edit ([v] (PatcherDoc& d) { rack::overwriteVariation (d, v); });
            if (p.x > row.getRight() - 16)
                return launch (v);
            return edit ([v] (PatcherDoc& d) { rack::rackOf (d)->selectedVariation = v; }, false);
        }
        if (e.mods.isPopupMenu())
            showVariationMenu (-1);
    }

    void chainsDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        // the zone editor's buttons
        auto strip = zoneButtonStrip (r);
        const auto instrumentLike = r.kind != RackDoc::Kind::audioEffect;
        for (int k = 3; k >= 0; --k)
        {
            if ((! instrumentLike && (k == 0 || k == 1)) || (r.drum && k == 0))
                continue;
            if (strip.removeFromRight (40).contains (p))
                return edit ([k] (PatcherDoc& d) { rack::rackOf (d)->zoneEditor = k < 3 ? k : -1; }, false);
        }
        if (p.y < chains.getY() + headerStrip || (r.drum && chainsFooter().contains (p)))
            return;
        for (int c = 0; c < listedSlots (r); ++c)
        {
            const auto row = slotRow (r, c);
            if (! row.contains (p) || ! rowVisible (row))
                continue;
            if (e.mods.isPopupMenu())
                return showChainMenu (c);
            const auto& chain = *rack::chainAt (r, c);
            const auto isReturn = rack::isReturnSlot (r, c);
            const auto cells = rowCells (r, row, isReturn);
            emptyPadKey = -1;
            edit ([c] (PatcherDoc& d) { rack::rackOf (d)->selectedChain = c; }, false);
            if (owner.mapping && inlineLook() && ! isReturn && (cells.vol.contains (p) || cells.pan.contains (p))) // (round 190nc)
            {
                RackMapping x;
                x.chain = c;
                x.target = cells.vol.contains (p) ? RackMapping::Target::chainVolume : RackMapping::Target::chainPan;
                if (x.target == RackMapping::Target::chainVolume)
                    x.min = 0.0f, x.max = rack::unityVolume;
                return pick (x);
            }
            if (cells.led.contains (p))
                return edit ([c, on = ! chain.active] (PatcherDoc& d) { rack::setActive (d, c, on); });
            if (cells.solo.contains (p))
                return edit ([c, on = ! chain.solo] (PatcherDoc& d) { rack::setSolo (d, c, on); });
            if (cells.vol.contains (p))
            {
                drag = Drag::volume;
                dragChain = c;
                dragStartValue = rack::volumeValue (chain.volume);
                if (ui::isResetClick (e))
                    edit ([c] (PatcherDoc& d) { rack::setChainVolume (d, c, 1.0f); });
                return;
            }
            if (cells.pan.contains (p))
            {
                drag = Drag::pan;
                dragChain = c;
                dragStartValue = chain.pan;
                if (ui::isResetClick (e))
                    edit ([c] (PatcherDoc& d) { rack::setChainPan (d, c, 0.0f); });
                return;
            }
            if (r.drum && drumCellDown (e, r, c, cells, isReturn))
                return;
            if (! isReturn && ! e.mods.isPopupMenu()) // (round 190yz: held, it can be dragged out onto the tracks)
            {
                drag = Drag::chainOut;
                dragChain = c;
            }
            if (owner.isShowing() && r.showDevices == false)
                edit ([] (PatcherDoc& d) { rack::rackOf (d)->showDevices = true; }, false);
            return;
        }
        if (e.mods.isPopupMenu())
            showChainMenu (-1);
    }

    // a Drum Rack chain's I-O cell (a menu) or send cell (a drag; a reset click: −inf); false: none was hit
    bool drumCellDown (const juce::MouseEvent& e, const RackDoc& r, int c, const RowCells& cells, bool isReturn)
    {
        const auto p = e.getPosition();
        if (isReturn) // (a return chain plays into the rack's output: Live's only choice in a preset)
        {
            if (cells.audioTo.contains (p))
            {
                juce::PopupMenu menu;
                menu.addItem (tr ("Rack Output"), true, true, [] {});
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
                return true;
            }
            return false;
        }
        const juce::Rectangle<int> io[] { cells.receive, cells.play, cells.choke, cells.audioTo };
        for (int k = 0; k < 4; ++k)
            if (io[k].contains (p))
            {
                if ((k == 1 || k == 2) && r.chains[(std::size_t) c].receive < 0) // (greyed out for "All Notes", as Live)
                    return true;
                showIoMenu (c, k);
                return true;
            }
        for (int k = 0; k < (int) cells.sends.size(); ++k)
            if (cells.sends[(std::size_t) k].contains (p))
            {
                const auto& chain = r.chains[(std::size_t) c];
                const auto send = k < (int) chain.sends.size() ? chain.sends[(std::size_t) k] : RackSend {};
                if (ui::isResetClick (e))
                {
                    edit ([c, k] (PatcherDoc& d) { rack::setSend (d, c, k, 0.0f); });
                    return true;
                }
                drag = Drag::send;
                dragChain = c;
                dragReturn = k;
                dragStartValue = rack::volumeValue (send.level);
                return true;
            }
        return false;
    }

    // Receive (All Notes + the keys by octave), Play (the keys), Choke (None, 1…16), Audio To (the rack's output or a
    // return chain)
    void showIoMenu (int c, int column)
    {
        auto menu = ioMenu (c, column);
        if (menu.getNumItems() > 0)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }
    juce::PopupMenu ioMenu (int c, int column)
    {
        juce::PopupMenu menu;
        const auto* r = rack();
        if (r == nullptr || c < 0 || c >= (int) r->chains.size())
            return menu;
        const auto& chain = r->chains[(std::size_t) c];
        auto keys = [this, c] (juce::PopupMenu& m, int current, bool receive) {
            for (int octave = 0; octave < 11; ++octave)
            {
                juce::PopupMenu sub;
                bool has = false;
                for (int key = octave * 12; key < std::min (128, octave * 12 + 12); ++key)
                {
                    has = has || key == current;
                    sub.addItem (keyText (key), true, key == current, [this, c, key, receive] {
                        edit ([c, key, receive] (PatcherDoc& d) { receive ? rack::setReceive (d, c, key) : rack::setPlay (d, c, key); });
                    });
                }
                m.addSubMenu (keyText (octave * 12) + " - " + keyText (std::min (127, octave * 12 + 11)), sub, true, juce::Image(), has);
            }
        };
        switch (column)
        {
            case 0:
                menu.addItem (tr ("All Notes"), true, chain.receive < 0, [this, c] { edit ([c] (PatcherDoc& d) { rack::setReceive (d, c, -1); }); });
                menu.addSeparator();
                keys (menu, chain.receive, true);
                break;
            case 1: keys (menu, chain.play, false); break;
            case 2:
                for (int group = 0; group <= rack::drumChokeGroups; ++group)
                    menu.addItem (group == 0 ? tr ("None") : juce::String (group), true, chain.choke == group, [this, c, group] {
                        edit ([c, group] (PatcherDoc& d) { rack::setChoke (d, c, group); });
                    });
                break;
            default: // (Live: "Rack Output", then "<rack> | a Mix Bus" per return chain, 190ei B1f)
                menu.addItem (audioToText (*r, -1), true, chain.audioTo < 0, [this, c] { edit ([c] (PatcherDoc& d) { rack::setAudioTo (d, c, -1); }); });
                for (int k = 0; k < (int) r->returns.size(); ++k)
                    menu.addItem (audioToText (*r, k), true, chain.audioTo == k, [this, c, k] { edit ([c, k] (PatcherDoc& d) { rack::setAudioTo (d, c, k); }); });
                break;
        }
        return menu;
    }

    // the pad view: the overview scrolls, a pad selects its chain (or, empty, itself), its M / ▶ / S buttons, a drag
    // onto another pad swaps them (Live), the right button its menu
    void padsDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        if (overview.expanded (2).contains (p))
        {
            drag = Drag::padScroll;
            return mouseDrag (e);
        }
        const auto key = padAt (r, p);
        if (key < 0)
            return;
        if (owner.isShowing()) // (the pad's shortcuts: Ctrl+R, Del, Ctrl+arrows)
            owner.grabKeyboardFocus();
        const auto c = rack::padChain (r, key);
        if (e.mods.isPopupMenu())
            return c >= 0 ? showPadMenu (key, c) : showPadAddMenu (key);
        if (c >= 0)
        {
            const auto pad = padRect (r, key);
            const auto& chain = r.chains[(std::size_t) c];
            if (padButton (pad, 0).contains (p))
                return edit ([c, on = ! chain.active] (PatcherDoc& d) { rack::setActive (d, c, on); });
            if (padButton (pad, 2).contains (p))
                return edit ([c, on = ! chain.solo] (PatcherDoc& d) { rack::setSolo (d, c, on); });
            if (padButton (pad, 1).contains (p))
            {
                if (const auto channel = channelOfRack(); channel >= 0)
                {
                    previewKey = key;
                    engine.sendLiveNote (channel, key, 0.8f, true);
                    owner.repaint();
                }
                return;
            }
            emptyPadKey = -1;
            edit ([c] (PatcherDoc& d) { rack::rackOf (d)->selectedChain = c; }, false);
        }
        else
        {
            emptyPadKey = key;
            owner.repaint();
        }
        drag = Drag::pad;
        dragKey = key;
    }

    void zonesDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        if (r.zoneEditor == 2 && p.y < zones.getY() + headerStrip)
        {
            drag = Drag::selector;
            return mouseDrag (e);
        }
        for (int c = 0; c < (int) r.chains.size(); ++c)
        {
            const auto row = zoneRow (c);
            if (! row.expanded (0, 1).contains (p))
                continue;
            if (e.mods.isPopupMenu())
                return showZoneMenu (c);
            const auto z = zoneOf (r.chains[(std::size_t) c]);
            const auto x0 = zoneX (row, (float) z.lo), x1 = zoneX (row, (float) z.hi + 1.0f);
            const auto f0 = zoneX (row, (float) z.fadeLo), f1 = zoneX (row, (float) z.fadeHi + 1.0f);
            const auto upper = p.y < row.getY() + 7; // the upper strip sets the fades (Live [MAN] 25.5)
            const auto nearX = [&p] (float x) { return std::abs ((float) p.x - x) <= 4.0f; };
            dragChain = c;
            dragZone = z;
            if (upper)
                drag = nearX (f0) ? Drag::zoneFadeLo : nearX (f1) ? Drag::zoneFadeHi : Drag::none;
            else
                drag = nearX (x0) ? Drag::zoneLo : nearX (x1) ? Drag::zoneHi : ((float) p.x > x0 && (float) p.x < x1 ? Drag::zoneMove : Drag::none);
            edit ([c] (PatcherDoc& d) { rack::rackOf (d)->selectedChain = c; }, false);
            return;
        }
    }

    void devicesDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto p = e.getPosition();
        const auto& list = shownDevices (r);
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto card = deviceCard (i);
            if (! card.contains (p))
                continue;
            const auto n = list[(std::size_t) i];
            if (e.mods.isPopupMenu())
                return showDeviceMenu (r.selectedChain, i, n);
            if (card.withHeight (20).reduced (4, 2).withWidth (16).contains (p) && ! shown.nodes[(std::size_t) n].generator)
                return edit ([n] (PatcherDoc& d) {
                    if (n < (int) d.nodes.size())
                    {
                        d.nodes[(std::size_t) n].effect.enabled = ! d.nodes[(std::size_t) n].effect.enabled;
                        rack::compile (d);
                    }
                });
            if (card.withTrimmedTop (card.getHeight() - 26).contains (p) || e.getNumberOfClicks() > 1)
                openDevice (n);
            return;
        }
        if (deviceCard ((int) list.size()).contains (p))
        {
            if (emptyPadPane (r))
                return showPadAddMenu (emptyPadKey >= 0 ? emptyPadKey : firstFreeKey (r));
            showAddMenu (r.selectedChain);
        }
    }

    void mapListDown (const juce::MouseEvent& e, const RackDoc& r)
    {
        const auto live = theme::livelook::active(); // (round 190nc: Live's columns)
        int i = 0;
        for (int m = 0; m < rackMacroCount; ++m)
            for (int k = 0; k < (int) r.macros[(std::size_t) m].mappings.size(); ++k)
            {
                auto row = live ? liveMapRow (i++) : mapRow (i++);
                if (! row.contains (e.getPosition()))
                    continue;
                if (e.mods.isPopupMenu())
                {
                    juce::PopupMenu menu;
                    menu.addItem (tr ("Invert Range"), [this, m, k] { edit ([m, k] (PatcherDoc& d) { rack::invertRange (d, m, k); }); });
                    menu.addItem (tr ("Delete"), [this, m, k] { edit ([m, k] (PatcherDoc& d) { rack::unmap (d, m, k); }); });
                    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner));
                    return;
                }
                const auto lw = liveMapColumns();
                row.removeFromLeft (live ? lw[0] + lw[1] + lw[2] : 66 + 104 + 84);
                const auto minCell = row.removeFromLeft (live ? lw[3] : 34), maxCell = row.removeFromLeft (live ? lw[4] : 34);
                const auto& x = r.macros[(std::size_t) m].mappings[(std::size_t) k];
                if (minCell.contains (e.getPosition()) || maxCell.contains (e.getPosition()))
                {
                    drag = minCell.contains (e.getPosition()) ? Drag::mapMin : Drag::mapMax;
                    dragMacro = m;
                    dragMapping = k;
                    dragStartValue = drag == Drag::mapMin ? x.min : x.max;
                }
                return;
            }
    }

    void mouseDrag (const juce::MouseEvent& e)
    {
        const auto* r = rack();
        if (r == nullptr || drag == Drag::none)
            return;
        const auto dy = (float) (dragStart.y - e.getPosition().y) * (flmods::ctrl (e.mods) ? 0.1f : 1.0f);
        switch (drag)
        {
            case Drag::volume:
            {
                const auto v = std::clamp (dragStartValue + dy / 150.0f, 0.0f, 1.0f);
                edit ([c = dragChain, v] (PatcherDoc& d) { rack::setChainVolume (d, c, rack::volumeGain (v)); }, false);
                break;
            }
            case Drag::pan:
                edit ([c = dragChain, v = std::clamp (dragStartValue + dy / 100.0f, -1.0f, 1.0f)] (PatcherDoc& d) { rack::setChainPan (d, c, v); }, false);
                break;
            case Drag::selector:
                edit ([v = std::round (zoneValueAt (zoneRow (0), e.getPosition().x))] (PatcherDoc& d) { rack::setSelector (d, v); }, false);
                break;
            case Drag::morph:
            {
                const auto s = morphSlider();
                edit ([v = std::clamp ((float) (e.getPosition().x - s.getX()) / (float) s.getWidth(), 0.0f, 1.0f)] (PatcherDoc& d) { rack::setMorph (d, v); }, false);
                break;
            }
            case Drag::inlineKnob: // round 190nc: 200 px for the whole range (Ctrl: fine)
                if (knobNode >= 0)
                {
                    setNodeValue (knobNode, knobParam, dragStartValue + dy / 200.0f, false);
                    const auto& node = shown.nodes[(std::size_t) knobNode];
                    ui::postHint ({ str (effectInfo (node.effect.kind).params[(std::size_t) knobParam].name), nodeValueText (knobNode, knobParam), false, false }, 1200);
                }
                break;
            case Drag::mapMin:
            case Drag::mapMax:
            {
                const auto v = std::clamp (dragStartValue + dy / 150.0f, 0.0f, 1.0f);
                edit ([m = dragMacro, k = dragMapping, low = drag == Drag::mapMin, v] (PatcherDoc& d) {
                    auto* x = rack::rackOf (d);
                    if (k < (int) x->macros[(std::size_t) m].mappings.size())
                    {
                        auto& mapping = x->macros[(std::size_t) m].mappings[(std::size_t) k];
                        (low ? mapping.min : mapping.max) = v;
                        rack::compile (d);
                    }
                }, false);
                break;
            }
            case Drag::zoneMove:
            case Drag::zoneLo:
            case Drag::zoneHi:
            case Drag::zoneFadeLo:
            case Drag::zoneFadeHi:
            {
                const auto row = zoneRow (dragChain);
                const auto steps = (int) std::lround ((float) (e.getPosition().x - dragStart.x) * (128.0f - (float) zoneMin()) / (float) row.getWidth());
                auto z = dragZone;
                const auto lo = zoneMin();
                switch (drag)
                {
                    case Drag::zoneMove:
                    {
                        const auto shift = std::clamp (steps, lo - z.lo, 127 - z.hi);
                        z.lo += shift, z.hi += shift, z.fadeLo += shift, z.fadeHi += shift;
                        break;
                    }
                    case Drag::zoneLo:
                        z.lo = std::clamp (z.lo + steps, lo, z.hi);
                        z.fadeLo = std::max (z.fadeLo, z.lo);
                        z.fadeHi = std::max (z.fadeHi, z.fadeLo);
                        break;
                    case Drag::zoneHi:
                        z.hi = std::clamp (z.hi + steps, z.lo, 127);
                        z.fadeHi = std::min (z.fadeHi, z.hi);
                        z.fadeLo = std::min (z.fadeLo, z.fadeHi);
                        break;
                    case Drag::zoneFadeLo: z.fadeLo = std::clamp (z.fadeLo + steps, z.lo, z.fadeHi); break;
                    default: z.fadeHi = std::clamp (z.fadeHi + steps, z.fadeLo, z.hi); break;
                }
                edit ([this, c = dragChain, z] (PatcherDoc& d) { setZone (d, c, z); }, false);
                break;
            }
            case Drag::padScroll: // (the overview: the row under the mouse becomes the second shown)
            {
                const auto rowH = (float) overview.getHeight() / (float) rack::drumPadRows;
                const auto row = (int) std::floor ((float) (e.getPosition().y - overview.getY()) / std::max (1.0f, rowH)) - 1;
                if (juce::jlimit (0, rack::drumPadRows - 4, row) != r->padScroll)
                    setPadScroll (row);
                break;
            }
            case Drag::pad:
                // round 190yz (Live, ledger A-DrumRack:4.5:a19567): a pad with a chain dragged out of the rack goes onto
                // the tracks as a new track holding it
                if (! owner.getLocalBounds().contains (e.getPosition()) && dragKey >= 0 && rack::padChain (*r, dragKey) >= 0)
                {
                    const auto key = std::exchange (dragKey, -1);
                    drag = Drag::none;
                    startExtract (-1, key);
                    return;
                }
                owner.repaint();
                break;
            case Drag::chainOut: // (round 190yz: out of the rack, the chain is carried onto the tracks)
                if (! owner.getLocalBounds().contains (e.getPosition()) && dragChain >= 0)
                {
                    drag = Drag::none;
                    startExtract (dragChain, -1);
                }
                return;
            case Drag::send:
            {
                const auto v = std::clamp (dragStartValue + dy / 150.0f, 0.0f, rack::unityVolume); // (−inf … 0 dB)
                edit ([c = dragChain, k = dragReturn, v] (PatcherDoc& d) {
                    const auto* x = rack::rackOf (d);
                    const auto on = k < (int) x->chains[(std::size_t) c].sends.size() ? x->chains[(std::size_t) c].sends[(std::size_t) k].on : true;
                    rack::setSend (d, c, k, v <= 0.0f ? 0.0f : rack::volumeGain (v), on);
                }, false);
                break;
            }
            case Drag::none: break;
        }
    }

    void mouseUp (const juce::MouseEvent& e)
    {
        if (drag == Drag::inlineKnob) // (round 190nc: its undo step was made when it began)
        {
            knobNode = knobParam = -1;
            drag = Drag::none;
            owner.repaint();
            return;
        }
        if (previewKey >= 0) // (a pad's Play button let go: the note ends)
        {
            if (const auto channel = channelOfRack(); channel >= 0)
                engine.sendLiveNote (channel, previewKey, 0.0f, false);
            previewKey = -1;
            owner.repaint();
        }
        if (drag == Drag::pad)
        {
            drag = Drag::none;
            const auto* r = rack();
            const auto to = r != nullptr ? padAt (*r, e.getPosition()) : -1;
            const auto from = dragKey;
            dragKey = -1;
#if JUCE_MAC
            const auto copying = e.mods.isAltDown(); // (Live's copy-drag: Option on a Mac)
#else
            const auto copying = e.mods.isCtrlDown();
#endif
            if (r != nullptr && to >= 0 && to != from && e.getDistanceFromDragStart() > 4 && copying && rack::padChain (*r, from) >= 0)
            {
                // round 190yo (ledger A-DrumRack:9.0:7f8642; Live 12 checked, raw/l05 + l06): Ctrl-drag of a pad onto
                // another copies it there: the target's chains go, the source's are copied onto the target's note (an
                // empty target too); the source stays. Live's Edit menu has no Copy / Paste / Duplicate for a pad (raw/l03).
                edit ([from, to] (PatcherDoc& d) { rack::copyPadOnto (d, from, to); });
                emptyPadKey = -1;
            }
            else if (r != nullptr && to >= 0 && to != from && e.getDistanceFromDragStart() > 4)
            {
                // Live's drag of a pad onto another: the two trade places (an empty one too)
                const auto had = rack::padChain (*r, from) >= 0;
                edit ([from, to] (PatcherDoc& d) { rack::swapPads (d, from, to); });
                emptyPadKey = had ? -1 : to;
            }
            // (a click on an empty pad only selects it, as Live [190ei B7a]: its instrument comes from the devices pane's
            // "+", a drop, or LYNX's right-click menu)
            owner.repaint();
            return;
        }
        if (drag == Drag::padScroll || drag == Drag::chainOut) // (chainOut: let go inside the rack, nothing changed)
        {
            drag = Drag::none;
            return;
        }
        if (drag != Drag::none)
            edit ([] (PatcherDoc&) {}); // (one undo step for the whole drag)
        drag = Drag::none;
    }

    void mouseDoubleClick (const juce::MouseEvent& e)
    {
        const auto* r = rack();
        if (r == nullptr)
            return;
        for (int c = 0; c < listedSlots (*r); ++c)
            if (slotRow (*r, c).withWidth (96).contains (e.getPosition()) && chains.contains (e.getPosition()))
                return renameChain (c);
        if (r->drum && pads.contains (e.getPosition()))
            if (const auto key = padAt (*r, e.getPosition()); key >= 0 && rack::padChain (*r, key) >= 0)
                return renameChain (rack::padChain (*r, key));
        for (int v = 0; v < (int) r->variations.size(); ++v)
            if (variationRow (v).reduced (18, 0).contains (e.getPosition()))
                return renameVariation (v);
        for (int m = 0; m < r->shownMacros; ++m)
            if (macroCell (m).withHeight (16).contains (e.getPosition()))
                return renameMacro (m);
    }

    // --- menus and dialogs ------------------------------------------------------------------------------------------
    void askName (const juce::String& title, const juce::String& current, std::function<void (juce::String)> done)
    {
        auto* box = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon, &owner);
        box->addTextEditor ("name", current);
        box->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        box->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<RackView> safe (&owner);
        box->enterModalState (true, juce::ModalCallbackFunction::create ([box, safe, done] (int result) {
                                  if (result == 1 && safe != nullptr)
                                      done (box->getTextEditorContents ("name").trim());
                              }),
                              true);
    }

    void renameRack()
    {
        askName (tr ("Rename"), str (rack()->name), [this] (juce::String n) {
            edit ([n] (PatcherDoc& d) { rack::rackOf (d)->name = n.toStdString(); });
        });
    }

    void renameChain (int c)
    {
        const auto* r = rack();
        const auto* chain = r != nullptr ? rack::chainAt (*r, c) : nullptr;
        if (chain == nullptr)
            return;
        askName (tr ("Rename chain"), str (chain->name), [this, c] (juce::String n) {
            if (n.isNotEmpty())
                edit ([c, n] (PatcherDoc& d) {
                    if (auto* x = rack::chainAt (*rack::rackOf (d), c))
                        x->name = n.toStdString();
                });
        });
    }

    void renameVariation (int v)
    {
        const auto* r = rack();
        askName (tr ("Rename variation"), str (r->variations[(std::size_t) v].name), [this, v] (juce::String n) {
            edit ([v, n] (PatcherDoc& d) { rack::renameVariation (d, v, n.toStdString()); });
        });
    }

    void renameMacro (int m)
    {
        askName (tr ("Rename macro"), macroName (m), [this, m] (juce::String n) {
            edit ([m, n] (PatcherDoc& d) {
                rack::rackOf (d)->macros[(std::size_t) m].name = n.toStdString();
                rack::compile (d);
            });
        });
    }

    void showChainMenu (int c) { chainMenu (c).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition()); }

    juce::PopupMenu chainMenu (int c)
    {
        juce::PopupMenu menu;
        if (drum()) // (round 190ec) a Drum Rack: a new chain on the first free pad; return chains
        {
            const auto* r = rack();
            menu.addItem (tr ("Add chain"), [this, key = firstFreeKey (*r)] {
                emptyPadKey = -1;
                edit ([key] (PatcherDoc& d) { rack::addPad (d, key, tr ("Chain").toStdString()); });
            });
            menu.addItem (tr ("Add return chain"), [this] { edit ([] (PatcherDoc& d) { rack::addReturn (d); rack::rackOf (d)->showReturns = true; }); });
            if (rack::isReturnSlot (*r, c))
            {
                menu.addItem (tr ("Rename"), [this, c] { renameChain (c); });
                menu.addItem (tr ("Delete return chain"), [this, k = c - (int) r->chains.size()] { edit ([k] (PatcherDoc& d) { rack::removeReturn (d, k); }); });
                return menu;
            }
        }
        else
            menu.addItem (tr ("Add chain"), [this] { edit ([] (PatcherDoc& d) { rack::addChain (d); }); });
        // round 190yo (ledger A-InstrumentRack:4.5:c9d4e6, B-AudioEffectRack:4.5:c30590; Live 12 checked, raw/l07 + l08):
        // Live's chain menu starts with Cut Ctrl+X and Copy Ctrl+C; Live pastes with Edit › Paste, which LYNX's rack has
        // no route to, so Paste is the next item here (into a rack of the same kind: after the chain right-clicked)
        menu.addSeparator();
        if (c >= 0)
        {
            addMenuItem (menu, tr ("Cut"), shortcut ('X', true), true, [this, c] { copyChain (c, true); });
            addMenuItem (menu, tr ("Copy"), shortcut ('C', true), true, [this, c] { copyChain (c, false); });
        }
        addMenuItem (menu, tr ("Paste"), shortcut ('V', true), canPasteChain(), [this, c] { pasteChain (c); });
        if (c >= 0)
        {
            menu.addSeparator();
            menu.addItem (tr ("Rename"), [this, c] { renameChain (c); });
            menu.addItem (tr ("Duplicate"), [this, c] { edit ([c] (PatcherDoc& d) { rack::duplicateChain (d, c); }); });
            menu.addItem (tr ("Delete"), rack()->chains.size() > 1 || drum(), false, [this, c] { edit ([c] (PatcherDoc& d) { rack::removeChain (d, c); }); });
            menu.addSeparator();
            menu.addItem (tr ("Move up"), c > 0, false, [this, c] { edit ([c] (PatcherDoc& d) { rack::moveChain (d, c, c - 1); }); });
            menu.addItem (tr ("Move down"), c + 1 < (int) rack()->chains.size(), false, [this, c] { edit ([c] (PatcherDoc& d) { rack::moveChain (d, c, c + 1); }); });
        }
        // a standalone MIDI Effect Rack (decision R1): the channels it plays, set from the Channel Rack's selection as a
        // Layer's children are
        if (rack()->kind == RackDoc::Kind::midiEffect && automation && automation->kind == AutomationTargetKind::channelParam)
        {
            menu.addSeparator();
            menu.addItem (tr ("Set children"), [this, self = automation->index] {
                auto selected = engine.getSelectedChannels();
                std::erase (selected, self);
                edit ([selected] (PatcherDoc& d) { rack::rackOf (d)->children = std::vector<int> (selected.begin(), selected.end()); });
            });
            menu.addItem (tr ("Show children"), ! rack()->children.empty(), false, [this] {
                const auto children = rack()->children;
                engine.setChannelSelection (children, children.front());
            });
        }
        menu.addSeparator();
        menu.addItem (tr ("Chain Selector Filters MIDI Ctrl"), rack()->kind != RackDoc::Kind::audioEffect, rack()->selectorFiltersCtrl, [this] {
            edit ([] (PatcherDoc& d) {
                rack::rackOf (d)->selectorFiltersCtrl = ! rack::rackOf (d)->selectorFiltersCtrl;
                rack::compile (d);
            });
        });
        return menu;
    }

    juce::PopupMenu variationMenu (int v)
    {
        const auto* r = rack();
        juce::PopupMenu menu;
        menu.addItem (tr ("New"), [this] { edit ([] (PatcherDoc& d) { rack::storeVariation (d); }); });
        if (v >= 0)
        {
            menu.addItem (tr ("Launch"), [this, v] { launch (v); });
            menu.addItem (tr ("Overwrite"), [this, v] { edit ([v] (PatcherDoc& d) { rack::overwriteVariation (d, v); }); });
            menu.addItem (tr ("Rename"), [this, v] { renameVariation (v); });
            menu.addItem (tr ("Duplicate"), [this, v] { edit ([v] (PatcherDoc& d) { rack::duplicateVariation (d, v); }); });
            menu.addItem (tr ("Delete"), [this, v] { edit ([v] (PatcherDoc& d) { rack::deleteVariation (d, v); }); });
        }
        // LYNX's own (decision D6): morph between two variations, off by default
        menu.addSeparator();
        menu.addItem (tr ("Variation morph (LYNX)"), true, r->morphOn, [this] {
            edit ([] (PatcherDoc& d) {
                auto* x = rack::rackOf (d);
                x->morphOn = ! x->morphOn;
                if (x->morphOn && x->morphA < 0 && x->variations.size() >= 2)
                    x->morphA = 0, x->morphB = 1;
                rack::compile (d);
            });
        });
        juce::PopupMenu glideMenu; // LYNX's own (decision D6): a launch moves the macros over a time instead of jumping
        for (const auto ms : { 0, 100, 250, 500, 1000, 2000, 4000 })
            glideMenu.addItem (ms == 0 ? tr ("Off") : juce::String (ms) + " ms", true, std::abs (r->glideMs - (float) ms) < 0.5f, [this, ms] {
                edit ([ms] (PatcherDoc& d) { rack::rackOf (d)->glideMs = (float) ms; });
            });
        menu.addSubMenu (tr ("Launch glide (LYNX)"), glideMenu);
        if (v >= 0 && r->morphOn)
        {
            menu.addItem (tr ("Morph from this variation (A)"), [this, v] { edit ([v] (PatcherDoc& d) { rack::rackOf (d)->morphA = v; rack::compile (d); }); });
            menu.addItem (tr ("Morph to this variation (B)"), [this, v] { edit ([v] (PatcherDoc& d) { rack::rackOf (d)->morphB = v; rack::compile (d); }); });
        }
        addCommandItems (menu); // (round 190yz)
        return menu;
    }

    void showVariationMenu (int v)
    {
        variationMenu (v).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    // a variation's launch: Live's instant jump, or LYNX's glide when one is set
    void launch (int v)
    {
        const auto* r = rack();
        if (r == nullptr || v < 0 || v >= (int) r->variations.size())
            return;
        if (r->glideMs <= 0.0f)
            return edit ([v] (PatcherDoc& d) { rack::launchVariation (d, v); });
        Glide g;
        const auto& x = r->variations[(std::size_t) v];
        for (int m = 0; m < rackMacroCount; ++m)
        {
            g.from[(std::size_t) m] = r->macros[(std::size_t) m].value;
            g.to[(std::size_t) m] = x.values[(std::size_t) m];
            g.moves[(std::size_t) m] = x.has[(std::size_t) m] && ! r->macros[(std::size_t) m].excludeFromVariations;
        }
        g.start = juce::Time::getMillisecondCounterHiRes();
        g.length = r->glideMs;
        g.variation = v;
        glide = g;
    }

    void stepGlide()
    {
        if (! glide)
            return;
        const auto t = std::clamp ((juce::Time::getMillisecondCounterHiRes() - glide->start) / std::max (1.0, glide->length), 0.0, 1.0);
        const auto g = *glide;
        if (t >= 1.0)
            glide.reset();
        edit ([g, t] (PatcherDoc& d) {
            for (int m = 0; m < rackMacroCount; ++m)
                if (g.moves[(std::size_t) m])
                    rack::setMacro (d, m, g.from[(std::size_t) m] + (g.to[(std::size_t) m] - g.from[(std::size_t) m]) * (float) t);
            if (t >= 1.0)
                rack::rackOf (d)->selectedVariation = g.variation;
        }, t >= 1.0);
    }

    void showMacroMenu (int m)
    {
        const auto* r = rack();
        const auto& macro = r->macros[(std::size_t) m];
        juce::PopupMenu menu;
        menu.addItem (tr ("Rename"), [this, m] { renameMacro (m); });
        menu.addItem (tr ("Exclude Macro from Randomization"), true, macro.excludeFromRandom, [this, m] {
            edit ([m] (PatcherDoc& d) { auto& x = rack::rackOf (d)->macros[(std::size_t) m]; x.excludeFromRandom = ! x.excludeFromRandom; });
        });
        menu.addItem (tr ("Exclude Macro from Variations"), true, macro.excludeFromVariations, [this, m] {
            edit ([m] (PatcherDoc& d) {
                auto& x = rack::rackOf (d)->macros[(std::size_t) m];
                x.excludeFromVariations = ! x.excludeFromVariations;
                rack::compile (d);
            });
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    // Map: what macro m can drive (LYNX: a menu of the rack's devices and their parameters, the chains' volume / pan and
    // the chain selector; Live highlights the parameters themselves [MAN] 25.7.1)
    void showMapMenu (int m)
    {
        const auto* r = rack();
        juce::PopupMenu menu;
        auto add = [this, m] (juce::PopupMenu& to, const juce::String& name, RackMapping x) {
            const auto owner_ = rack::macroOf (*rack(), x);
            to.addItem (name, true, owner_ == m, [this, m, x] { edit ([m, x] (PatcherDoc& d) { rack::map (d, m, x); }); });
        };
        for (int c = 0; c < (int) r->chains.size(); ++c)
        {
            const auto& chain = r->chains[(std::size_t) c];
            juce::PopupMenu sub;
            if (r->kind != RackDoc::Kind::midiEffect)
            {
                RackMapping v;
                v.target = RackMapping::Target::chainVolume, v.chain = c, v.min = 0.0f, v.max = rack::unityVolume;
                add (sub, tr ("Chain Volume"), v);
                RackMapping p;
                p.target = RackMapping::Target::chainPan, p.chain = c;
                add (sub, tr ("Chain Pan"), p);
            }
            for (const auto n : chain.nodes)
            {
                const auto& node = shown.nodes[(std::size_t) n];
                juce::PopupMenu params;
                int count = 0;
                if (rack::isRack (node.effect) || rack::isRack (node.channel))
                    count = rackMacroCount;
                else if (! node.generator && node.effect.kind != EffectKind::plugin && node.effect.kind != EffectKind::patcher)
                    count = (int) effectInfo (node.effect.kind).params.size();
                else if (auto* fx = dynamic_cast<PluginEffect*> (runningNode (n).get()); fx != nullptr && ! fx->hasCrashed())
                    count = std::min (256, fx->getInstance().getParameters().size());
                else
                    count = node.generator ? 0 : 32;
                for (int k = 0; k < count; ++k)
                {
                    RackMapping x;
                    x.node = n, x.param = k;
                    add (params, parameterName (node, k, runningNode (n)), x);
                }
                if (params.getNumItems() > 0)
                    sub.addSubMenu (nodeName (n), params);
            }
            menu.addSubMenu (str (chain.name), sub);
        }
        RackMapping sel;
        sel.target = RackMapping::Target::selector;
        add (menu, tr ("Chain Selector"), sel);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    void showDeviceMenu (int chain, int position, int node)
    {
        juce::PopupMenu menu;
        if (inlineShown()) // round 190nc: an inline device folds as the Device View's devices do
            menu.addItem (foldedNodes.count (node) > 0 ? tr ("Unfold") : tr ("Fold"), [this, node] { toggleFold (node); });
        menu.addItem (tr ("Edit"), [this, node] { openDevice (node); });
        menu.addItem (tr ("Move left"), position > 0, false, [this, chain, position] { edit ([chain, position] (PatcherDoc& d) { rack::moveDevice (d, chain, position, position - 1); }); });
        menu.addItem (tr ("Move right"), true, false, [this, chain, position] { edit ([chain, position] (PatcherDoc& d) { rack::moveDevice (d, chain, position, position + 1); }); });
        menu.addSeparator();
        menu.addItem (tr ("Delete"), [this, chain, position] { edit ([chain, position] (PatcherDoc& d) { rack::removeDevice (d, chain, position); }); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    void addDevice (int chain, PatchNode node)
    {
        edit ([chain, node] (PatcherDoc& d) {
            if (rack::addDevice (d, chain, node) < 0)
                juce::ignoreUnused (d);
        });
    }

    // --- round 190hr: Live's drop area (racks-065) ------------------------------------------------------------------
    // Where a drop at `p` goes: the chain row under it in the chain list, else the selected chain (a Drum Rack's empty
    // pad: a new pad on it); before the device card whose middle is right of `p` in the devices pane, else last
    int dropChainAt (const RackDoc& r, juce::Point<int> p) const
    {
        if (chains.contains (p) && p.y >= chains.getY() + headerStrip)
            for (int c = 0; c < listedSlots (r); ++c)
                if (slotRow (r, c).contains (p) && rowVisible (slotRow (r, c)))
                    return c;
        return emptyPadPane (r) ? -1 : r.selectedChain;
    }
    int dropPositionAt (const RackDoc& r, juce::Point<int> p) const
    {
        if (! devices.contains (p))
            return -1;
        const auto n = (int) shownDevices (r).size();
        for (int i = 0; i < n; ++i)
            if (p.x < deviceBox (i).getCentreX())
                return i;
        return -1;
    }
    // What the rack kind takes [Live MAN 25.2; 190gu shot live-audio-effect-rack-empty-default.png "Drop Audio Effects
    // Here"]: an Audio Effect Rack (and a Drum Rack's return chain) audio effects; a MIDI Effect Rack MIDI effects; an
    // Instrument Rack's chain MIDI effects, one instrument and audio effects. "" = taken.
    juce::String refusal (const RackDoc& r, int chain, const PatchNode& n) const
    {
        const auto midiEffect = n.generator && n.channel.instrument == InstrumentKind::vfx;
        const auto instrument = n.generator && ! midiEffect;
        if (r.kind == RackDoc::Kind::midiEffect)
            return midiEffect ? juce::String() : tr ("A MIDI Effect Rack takes MIDI effects only");
        if (r.kind == RackDoc::Kind::audioEffect || rack::isReturnSlot (r, chain))
            return n.generator ? tr ("An Audio Effect Rack takes audio effects only") : juce::String();
        if (instrument && chain >= 0)
            for (const auto x : rack::devices (r, chain))
                if (x >= 0 && x < (int) shown.nodes.size() && shown.nodes[(std::size_t) x].generator
                    && shown.nodes[(std::size_t) x].channel.instrument != InstrumentKind::vfx)
                    return tr ("This chain has an instrument already");
        return {};
    }
    bool dropNode (PatchNode node, juce::Point<int> p)
    {
        const auto* r = rack();
        if (r == nullptr)
            return false;
        const auto chain = dropChainAt (*r, p);
        if (chain < 0 && r->drum)
        {
            // an empty pad: a new pad there holding the instrument (Live's "Drop an Instrument or Sample Here")
            if (! node.generator || node.channel.instrument == InstrumentKind::vfx)
                return ui::postHint ({ tr ("Drop an instrument or sample here"), {} }, 3000), false;
            const auto key = emptyPadKey >= 0 ? emptyPadKey : firstFreeKey (*r);
            const auto name = node.channel.name.empty() ? std::string (node.channel.plugin.name) : node.channel.name;
            edit ([key, name, node] (PatcherDoc& d) { rack::addPad (d, key, name, node); });
            emptyPadKey = -1;
            return true;
        }
        if (const auto why = refusal (*r, chain, node); why.isNotEmpty())
            return ui::postHint ({ why, {} }, 3000), false;
        const auto position = dropPositionAt (*r, p);
        int added = -1;
        engine.editSong ([l = locate, chain, position, node, &added] (Song& song) {
            if (auto* d = l ? l (song) : nullptr)
                added = rack::addDevice (*d, chain, node, position);
        });
        refresh();
        return added >= 0;
    }
    // a device built from a preset file: an FL effect preset (.fst), a Live device / rack preset (.adv / .adg: an effect,
    // else an instrument)
    std::optional<PatchNode> nodeFromFile (const juce::File& file) const
    {
        juce::MemoryBlock data;
        if (! file.loadFileAsData (data))
            return std::nullopt;
        const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
        const std::vector<std::uint8_t> v (bytes, bytes + data.getSize());
        PatchNode n;
        if (file.hasFileExtension ("adv;adg"))
        {
            if (auto fx = importLiveDevicePreset (v, livePresetImportOptions (file)))
            {
                n.effect = std::move (fx->slot);
                n.label = fx->name;
                return n;
            }
            if (auto inst = importLiveInstrumentPreset (v, livePresetImportOptions (file)))
            {
                n.generator = true;
                n.channel = std::move (inst->channel);
                n.label = inst->name;
                return n;
            }
            return std::nullopt;
        }
        if (auto fx = effectFromFlPreset (v, engine.getSong().bpm, natives::flDataReader (flStudioAccess())))
        {
            n.effect = std::move (*fx);
            return n;
        }
        return std::nullopt;
    }
    bool dropFile (const juce::File& file, juce::Point<int> p)
    {
        if (auto n = nodeFromFile (file))
            return dropNode (std::move (*n), p);
        ui::postHint ({ tr ("LYNX SHARE can't build a device from this preset. Try another preset."), {} }, 3000);
        return false;
    }
    int dropMarkerX = -1; // a drop over the devices pane: where it lands (paintDevices draws the marker)

    // --- round 190hr: Live's rack Save Preset (racks-068): the disk button at the foot of the view column [190gu shot
    // live-audio-effect-rack-empty-default.png: hot-swap, save and "…" at the bottom of the rack's left strip] ---------
    juce::Rectangle<int> saveButton() const
    {
        return column.isEmpty() ? juce::Rectangle<int>() : juce::Rectangle<int> (column.getX() + 2, column.getBottom() - 22, viewColumn - 4, 18);
    }
    void saveLivePreset()
    {
        const auto* r = rack();
        if (r != nullptr)
            RackWindows::saveLivePreset (engine, locate, ! r->name.empty() ? str (r->name) : rackKindName (*r));
    }
    static juce::String rackKindName (const RackDoc& r)
    {
        return r.drum ? tr ("Drum Rack") : r.kind == RackDoc::Kind::instrument ? tr ("Instrument Rack") : r.kind == RackDoc::Kind::midiEffect ? tr ("MIDI Effect Rack") : tr ("Audio Effect Rack");
    }

    // the "+" card: what the rack kind takes (Live [MAN] 25.2): audio effects; MIDI effects; or both and one instrument
    void showAddMenu (int chain)
    {
        const auto* r = rack();
        juce::PopupMenu menu;
        juce::Component::SafePointer<RackView> safe (&owner);
        if (r->kind != RackDoc::Kind::midiEffect)
        {
            juce::PopupMenu builtIn;
            for (const auto kind : addableEffects())
                builtIn.addItem (addableEffectName (kind), addableEffectAvailable (kind), false, [this, chain, kind] {
                    if (const auto fx = newAddableEffect (kind, engine.getSong().bpm))
                    {
                        PatchNode n;
                        n.effect = *fx;
                        addDevice (chain, n);
                    }
                });
            juce::PopupMenu plugins;
            addPluginItems (plugins, engine, false, [safe, chain] (PluginRef ref) {
                if (safe == nullptr)
                    return;
                PatchNode n;
                n.effect.kind = EffectKind::plugin;
                n.effect.plugin = ref;
                safe->impl->addDevice (chain, n);
            }, &owner);
            menu.addSubMenu (tr ("Effects"), builtIn);
            menu.addSubMenu (tr ("Plugin effects"), plugins);
            juce::PopupMenu rackMenu;
            rackMenu.addItem (tr ("Audio Effect Rack"), [this, chain] {
                PatchNode n;
                n.effect = rack::makeRackSlot (RackDoc::Kind::audioEffect);
                addDevice (chain, n);
            });
            menu.addSubMenu (tr ("Racks"), rackMenu);
        }
        const auto returnSlot = rack::isReturnSlot (*r, chain); // (a Drum Rack's return chain: audio effects only)
        if (r->kind != RackDoc::Kind::audioEffect && ! returnSlot)
        {
            juce::PopupMenu midi;
            for (const auto kind : vfx::allKinds)
                midi.addItem (vfx::flName (kind), [this, chain, kind] {
                    PatchNode n;
                    n.generator = true;
                    vfx::makeChannel (n.channel, kind);
                    addDevice (chain, n);
                });
            menu.addSubMenu (tr ("MIDI effects"), midi);
        }
        if (r->kind == RackDoc::Kind::instrument && ! returnSlot)
        {
            juce::PopupMenu instruments;
            instruments.addItem (tr ("Synth"), [this, chain] {
                PatchNode n;
                n.generator = true;
                n.channel.instrument = InstrumentKind::synth;
                n.channel.name = tr ("Synth").toStdString();
                addDevice (chain, n);
            });
            instruments.addItem (tr ("Instrument Rack"), [this, chain] {
                PatchNode n;
                n.generator = true;
                n.channel.instrument = InstrumentKind::patcher;
                n.channel.patcher = rack::makeRack (RackDoc::Kind::instrument);
                addDevice (chain, n);
            });
            instruments.addItem (tr ("Drum Rack"), [this, chain] { // (round 190ec: Live nests a Drum Rack in a chain too)
                PatchNode n;
                n.generator = true;
                n.channel.instrument = InstrumentKind::patcher;
                n.channel.patcher = rack::makeDrumRack();
                addDevice (chain, n);
            });
            juce::PopupMenu plugins;
            addPluginItems (plugins, engine, true, [safe, chain] (PluginRef ref) {
                if (safe == nullptr)
                    return;
                PatchNode n;
                n.generator = true;
                n.channel.instrument = InstrumentKind::plugin;
                n.channel.name = ref.name;
                n.channel.plugin = ref;
                safe->impl->addDevice (chain, n);
            }, &owner);
            instruments.addSubMenu (tr ("Plugin instruments"), plugins);
            menu.addSubMenu (tr ("Instruments"), instruments);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    // --- Drum Rack pads (round 190ec) ---------------------------------------------------------------------------------
    // a pad's menu (round 190el, decision 3 of 190ei): Live's items in Live's order (shots/live-drumrack-pad-context-menu
    // .png: Rename Ctrl+R, Delete Del | Save as Default Pad | Next Similar Ctrl+Right, Previous Similar Ctrl+Left, Save as
    // Similarity Reference Ctrl+Up, Return to Reference Ctrl+Down), then LYNX's own below a line (Duplicate, Choke)
    // written as Live's menu writes them ("Ctrl+R", "Del", "Ctrl+→"; Cmd on a Mac)
    static juce::String shortcut (int key, bool command)
    {
        juce::String name;
        if (key == juce::KeyPress::deleteKey)
            name = "Del";
        else if (key == juce::KeyPress::rightKey)
            name = juce::String::fromUTF8 ("\xe2\x86\x92");
        else if (key == juce::KeyPress::leftKey)
            name = juce::String::fromUTF8 ("\xe2\x86\x90");
        else if (key == juce::KeyPress::upKey)
            name = juce::String::fromUTF8 ("\xe2\x86\x91");
        else if (key == juce::KeyPress::downKey)
            name = juce::String::fromUTF8 ("\xe2\x86\x93");
        else
            name = juce::String::charToString ((juce::juce_wchar) key);
#if JUCE_MAC
        const char* modifier = "Cmd+";
#else
        const char* modifier = "Ctrl+";
#endif
        return command ? modifier + name : name;
    }
    void addMenuItem (juce::PopupMenu& menu, const juce::String& text, const juce::String& keys, bool enabled, std::function<void()> action)
    {
        juce::PopupMenu::Item item (text);
        item.shortcutKeyDescription = keys;
        item.isEnabled = enabled;
        item.action = std::move (action);
        menu.addItem (std::move (item));
    }

    void showPadMenu (int key, int c)
    {
        auto menu = padMenu (key, c);
        if (menu.getNumItems() > 0)
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }
    juce::PopupMenu padMenu (int key, int c)
    {
        juce::PopupMenu menu;
        const auto* r = rack();
        if (r == nullptr || c < 0 || c >= (int) r->chains.size())
            return menu;
        addMenuItem (menu, tr ("Rename"), shortcut ('R', true), true, [this, c] { renameChain (c); });
        addMenuItem (menu, tr ("Delete"), shortcut (juce::KeyPress::deleteKey, false), true, [this, key] { deletePad (key); });
        menu.addSeparator();
        menu.addItem (tr ("Save as Default Pad"), [this, c] { saveDefaultPad (c); });
        menu.addSeparator();
        addMenuItem (menu, tr ("Next Similar"), shortcut (juce::KeyPress::rightKey, true), canSwap (key, 1), [this, key] { swapSimilar (key, 1); });
        addMenuItem (menu, tr ("Previous Similar"), shortcut (juce::KeyPress::leftKey, true), canSwap (key, -1), [this, key] { swapSimilar (key, -1); });
        addMenuItem (menu, tr ("Save as Similarity Reference"), shortcut (juce::KeyPress::upKey, true), awayFromReference (key), [this, key] { saveReference (key); });
        addMenuItem (menu, tr ("Return to Reference"), shortcut (juce::KeyPress::downKey, true), awayFromReference (key), [this, key] { returnToReference (key); });
        menu.addSeparator(); // (LYNX's own)
        menu.addItem (tr ("Duplicate"), [this, c] { edit ([c] (PatcherDoc& d) { rack::duplicateChain (d, c); }); });
        juce::PopupMenu choke;
        for (int group = 0; group <= rack::drumChokeGroups; ++group)
            choke.addItem (group == 0 ? tr ("None") : juce::String (group), true, r->chains[(std::size_t) c].choke == group,
                           [this, c, group] { edit ([c, group] (PatcherDoc& d) { rack::setChoke (d, c, group); }); });
        menu.addSubMenu (tr ("Choke"), choke);
        return menu;
    }

    // Live's Delete on a pad: its chains go, the pad stays selected (empty)
    void deletePad (int key)
    {
        emptyPadKey = key;
        edit ([key] (PatcherDoc& d) {
            for (auto* r = rack::rackOf (d); r != nullptr;)
            {
                const auto c = rack::padChain (*r, key);
                if (c < 0)
                    break;
                rack::removeChain (d, c);
                r = rack::rackOf (d);
            }
        });
    }

    // The chain clipboard (round 190yo): the rack's document as it was when a chain was cut or copied, and that chain.
    // One for the whole app, so a chain goes from one rack to another of the same kind.
    struct ChainClipboard
    {
        std::optional<PatcherDoc> doc;
        int chain = -1;
    };
    static ChainClipboard& chainClipboard()
    {
        static ChainClipboard clip;
        return clip;
    }
    void copyChain (int c, bool cut)
    {
        const auto* r = rack();
        if (r == nullptr || c < 0 || c >= (int) r->chains.size())
            return;
        chainClipboard() = { shown, c };
        if (cut && (r->chains.size() > 1 || r->drum))
            edit ([c] (PatcherDoc& d) { rack::removeChain (d, c); });
    }
    bool canPasteChain() const
    {
        const auto& clip = chainClipboard();
        const auto* src = clip.doc ? rack::rackOf (*clip.doc) : nullptr;
        const auto* r = rack();
        return src != nullptr && r != nullptr && src->kind == r->kind && src->drum == r->drum;
    }
    void pasteChain (int after)
    {
        if (! canPasteChain())
            return;
        const auto clip = chainClipboard();
        emptyPadKey = -1;
        edit ([clip, after] (PatcherDoc& d) { rack::pasteChain (*clip.doc, clip.chain, d, after); });
    }

    // the pad's own keys while it has the keyboard focus (Live's shortcuts in its pad menu)
    bool padKey (const juce::KeyPress& k)
    {
        const auto* r = rack();
        // round 190yo: the chain menu's Cut / Copy / Paste keys while the chain list is shown (Live's Ctrl+X / C / V on a
        // selected chain; a Drum Rack's pad itself has none in Live, raw/l03)
        if (r != nullptr && r->showChains && k.getModifiers().isCommandDown() && ! k.getModifiers().isShiftDown() && ! k.getModifiers().isAltDown())
        {
            const auto code = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) k.getKeyCode());
            const auto c = r->selectedChain;
            const auto valid = c >= 0 && c < (int) r->chains.size() && (! r->drum || emptyPadKey < 0);
            if ((code == 'C' || code == 'X') && valid)
                return copyChain (c, code == 'X'), true;
            if (code == 'V' && canPasteChain())
                return pasteChain (valid ? c : -1), true;
        }
        if (r == nullptr || ! r->drum || emptyPadKey >= 0)
            return false;
        const auto key = selectedPadKey (*r);
        const auto c = key >= 0 ? rack::padChain (*r, key) : -1;
        if (c < 0)
            return false;
        const auto command = k.getModifiers().isCommandDown();
        if (command && (k.getKeyCode() == 'R' || k.getKeyCode() == 'r'))
            return renameChain (c), true;
        if (! command && (k.getKeyCode() == juce::KeyPress::deleteKey))
            return deletePad (key), true;
        if (command && k.getKeyCode() == juce::KeyPress::rightKey)
            return canSwap (key, 1) ? swapSimilar (key, 1) : void(), true;
        if (command && k.getKeyCode() == juce::KeyPress::leftKey)
            return canSwap (key, -1) ? swapSimilar (key, -1) : void(), true;
        if (command && k.getKeyCode() == juce::KeyPress::upKey)
            return awayFromReference (key) ? saveReference (key) : void(), true;
        if (command && k.getKeyCode() == juce::KeyPress::downKey)
            return awayFromReference (key) ? returnToReference (key) : void(), true;
        return false;
    }

    // --- Save as Default Pad (Live: the pad saved as the default pad preset; a sample dropped on an empty pad then gets
    // that pad's devices and settings, its Sampler playing the sample). One per user, in the settings folder.
    static juce::File defaultPadFile() { return platform::settingsFile ("drum-default-pad.lynx"); }

    void saveDefaultPad (int c)
    {
        Song song;
        song.channels.resize (1);
        auto& channel = song.channels[0];
        channel.instrument = InstrumentKind::patcher;
        channel.name = "Default Pad";
        channel.patcher = rack::makeDrumRack();
        if (rack::copyPad (shown, c, channel.patcher, rack::drumFirstPad) < 0)
            return;
        auto write = [song] {
            juce::String error;
            const auto file = defaultPadFile();
            file.getParentDirectory().createDirectory();
            if (! ProjectFile::save (song, file, error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save as Default Pad"), error);
        };
        if (! defaultPadFile().existsAsFile())
            return write();
        // (Live asks before it overwrites the default pad preset)
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Save as Default Pad"), tr ("Replace the default pad?"), tr ("Replace"),
                                            tr ("Cancel"), &owner, juce::ModalCallbackFunction::create ([write] (int result) {
                                                if (result != 0)
                                                    write();
                                            }));
    }

    // the saved default pad (its Drum Rack, the pad its first chain), if any
    static std::optional<PatcherDoc> defaultPad()
    {
        const auto file = defaultPadFile();
        if (! file.existsAsFile())
            return std::nullopt;
        juce::String error;
        auto song = ProjectFile::load (file, error);
        if (! song || song->channels.empty() || ! rack::isDrumRack (song->channels[0]) || rack::rackOf (song->channels[0].patcher)->chains.empty())
            return std::nullopt;
        return song->channels[0].patcher;
    }

    // --- similar-sample swapping (Live's Next / Previous Similar on a pad) --------------------------------------------
    // the file the pad's Sampler plays ("" when the pad has no Sampler with a sample)
    juce::String padSample (int key) const
    {
        const auto* r = rack();
        const auto c = r != nullptr ? rack::padChain (*r, key) : -1;
        if (c < 0)
            return {};
        for (const auto n : r->chains[(std::size_t) c].nodes)
            if (const auto& x = shown.nodes[(std::size_t) n]; x.generator && x.channel.instrument == InstrumentKind::sampler && ! x.channel.samplePath.empty())
                return str (x.channel.samplePath);
        return {};
    }
    bool canSwap (int key, int step) const
    {
        if (padSample (key).isEmpty())
            return false;
        const auto s = swaps.find (key);
        if (step < 0)
            return s != swaps.end() && s->second.index >= 0;
        return s == swaps.end() || ! s->second.asked || s->second.index + 1 < s->second.list.size();
    }
    bool awayFromReference (int key) const
    {
        const auto s = swaps.find (key);
        return s != swaps.end() && s->second.reference.isNotEmpty() && padSample (key).isNotEmpty() && padSample (key) != s->second.reference;
    }
    void swapSimilar (int key, int step)
    {
        const auto current = padSample (key);
        if (current.isEmpty())
            return;
        auto& s = swaps[key];
        if (s.reference.isEmpty())
            s.reference = current;
        if (step > 0 && ! s.asked) // (the first Next: the samples like the reference, from the Browser's index)
        {
            s.asked = true;
            juce::Component::SafePointer<RackView> safe (&owner);
            BrowserComponent::findSimilarSamples (juce::File (s.reference), [safe, key] (juce::Array<juce::File> found) {
                if (safe == nullptr)
                    return;
                auto& x = safe->impl->swaps[key];
                found.removeIf ([&x] (const juce::File& f) { return f.getFullPathName() == x.reference; });
                x.list = found;
                if (! found.isEmpty())
                {
                    x.index = 0;
                    safe->impl->setPadSample (key, found.getReference (0));
                }
            });
            return;
        }
        const auto next = s.index + step;
        if (next < -1 || next >= s.list.size())
            return;
        s.index = next;
        setPadSample (key, next < 0 ? juce::File (s.reference) : s.list[next]);
    }
    void saveReference (int key)
    {
        swaps[key] = PadSwap { padSample (key), {}, -1, false };
        owner.repaint();
    }
    void returnToReference (int key)
    {
        auto& s = swaps[key];
        if (s.reference.isEmpty())
            return;
        s.index = -1;
        setPadSample (key, juce::File (s.reference));
    }
    // the pad's Sampler plays `file`; a pad (and Sampler) named after its old sample takes the new one's name
    void setPadSample (int key, const juce::File& file)
    {
        edit ([key, path = file.getFullPathName().toStdString(), stem = file.getFileNameWithoutExtension().toStdString()] (PatcherDoc& d) {
            auto* r = rack::rackOf (d);
            const auto c = r != nullptr ? rack::padChain (*r, key) : -1;
            if (c < 0)
                return;
            for (const auto n : r->chains[(std::size_t) c].nodes)
                if (auto& x = d.nodes[(std::size_t) n]; x.generator && x.channel.instrument == InstrumentKind::sampler)
                {
                    const auto old = juce::File (lynx::utf8text::toJuce (x.channel.samplePath)).getFileNameWithoutExtension().toStdString();
                    if (r->chains[(std::size_t) c].name == old || r->chains[(std::size_t) c].name == x.channel.name)
                        r->chains[(std::size_t) c].name = stem;
                    if (x.channel.name == old || x.channel.name.empty())
                        x.channel.name = stem;
                    x.channel.samplePath = path;
                    break;
                }
            rack::compile (d);
        });
    }

    // what to put on an empty pad: a sample (a Sampler, as Live's pad Simpler), the Synth, a rack, a plugin, an empty chain
    void showPadAddMenu (int key)
    {
        juce::PopupMenu menu;
        juce::Component::SafePointer<RackView> safe (&owner);
        menu.addSectionHeader (keyText (key));
        menu.addItem (tr ("Load sample..."), [this, key] { chooseSample (key); });
        menu.addSeparator();
        auto generator = [] (InstrumentKind kind, const juce::String& name) {
            PatchNode n;
            n.generator = true;
            n.channel.instrument = kind;
            n.channel.name = name.toStdString();
            return n;
        };
        menu.addItem (tr ("Synth"), [this, key, generator] { addPadDevice (key, tr ("Synth"), generator (InstrumentKind::synth, tr ("Synth"))); });
        // round 190sy (Discord 10.net: "I can add them to the Drum Rack via drag and drop, but not in the Drum Rack menu"):
        // LYNX's drum synths, in the Channel rack's order (Kick, Snare, Hat, Clap)
        juce::PopupMenu drums;
        for (const auto kind : { InstrumentKind::kick, InstrumentKind::snare, InstrumentKind::hat, InstrumentKind::clap })
        {
            const auto name = tr (lynxdrums::drumName (kind));
            drums.addItem (name, [this, key, generator, kind, name] { addPadDevice (key, name, generator (kind, name)); });
        }
        menu.addSubMenu (tr ("Drums"), drums);
        menu.addItem (tr ("Instrument Rack"), [this, key, generator] {
            auto n = generator (InstrumentKind::patcher, tr ("Instrument Rack"));
            n.channel.patcher = rack::makeRack (RackDoc::Kind::instrument);
            addPadDevice (key, tr ("Instrument Rack"), n);
        });
        menu.addItem (tr ("Drum Rack"), [this, key, generator] {
            auto n = generator (InstrumentKind::patcher, tr ("Drum Rack"));
            n.channel.patcher = rack::makeDrumRack();
            addPadDevice (key, tr ("Drum Rack"), n);
        });
        juce::PopupMenu plugins;
        addPluginItems (plugins, engine, true, [safe, key] (PluginRef ref) {
            if (safe == nullptr)
                return;
            PatchNode n;
            n.generator = true;
            n.channel.instrument = InstrumentKind::plugin;
            n.channel.name = ref.name;
            n.channel.plugin = ref;
            safe->impl->addPadDevice (key, str (ref.name), n);
        }, &owner);
        menu.addSubMenu (tr ("Plugin instruments"), plugins);
        menu.addSeparator();
        menu.addItem (tr ("Empty chain"), [this, key] {
            emptyPadKey = -1;
            edit ([key] (PatcherDoc& d) { rack::addPad (d, key, tr ("Chain").toStdString()); });
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&owner).withMousePosition());
    }

    // `node` on pad `key`: a new pad chain, or in place of the pad's instrument (the chain takes its name, as Live's does)
    void addPadDevice (int key, const juce::String& name, PatchNode node)
    {
        emptyPadKey = -1;
        edit ([key, name = name.toStdString(), node] (PatcherDoc& d) {
            auto* r = rack::rackOf (d);
            if (r == nullptr || ! r->drum)
                return;
            const auto c = rack::padChain (*r, key);
            if (c < 0)
            {
                rack::addPad (d, key, name, node);
                return;
            }
            const auto list = r->chains[(std::size_t) c].nodes;
            for (int i = 0; i < (int) list.size(); ++i)
                if (const auto& x = d.nodes[(std::size_t) list[(std::size_t) i]]; x.generator && x.channel.instrument != InstrumentKind::vfx)
                {
                    rack::removeDevice (d, c, i);
                    break;
                }
            rack::addDevice (d, c, node);
            r = rack::rackOf (d);
            r->chains[(std::size_t) c].name = name;
            r->selectedChain = c;
        });
    }

    // a sample on pad `key`: a Sampler playing it whole (release 0: one-shot, Live's default pad Simpler [DATA])
    void loadSampleOnPad (int key, const juce::File& file)
    {
        if (const auto* r = rack(); r != nullptr && rack::padChain (*r, key) < 0)
            if (auto def = defaultPad()) // (a default pad saved: its devices and settings, playing this sample)
            {
                emptyPadKey = -1;
                return edit ([key, pad = std::move (*def), path = file.getFullPathName().toStdString()] (PatcherDoc& d) {
                    if (const auto c = rack::copyPad (pad, 0, d, key, path); c >= 0)
                        rack::rackOf (d)->selectedChain = c;
                });
            }
        PatchNode n;
        n.generator = true;
        n.channel.instrument = InstrumentKind::sampler;
        n.channel.name = file.getFileNameWithoutExtension().toStdString();
        n.channel.samplePath = file.getFullPathName().toStdString();
        n.channel.sampler.release = 0.0f;
        addPadDevice (key, file.getFileNameWithoutExtension(), n);
    }

    void chooseSample (int key)
    {
        chooser = lynx::ui::makeFileChooser (tr ("Load sample..."), juce::File(), lynx::sampleFileWildcard());
        juce::Component::SafePointer<RackView> safe (&owner);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, key] (const juce::FileChooser& fc) {
            if (safe != nullptr && fc.getResult().existsAsFile())
                safe->impl->loadSampleOnPad (key, fc.getResult());
        });
    }

    // samples dropped on the pad view (from the pad they land on up, one pad each) or on the devices of the selected pad
    bool dropSamples (const juce::StringArray& files, juce::Point<int> p)
    {
        const auto* r = rack();
        if (r == nullptr || ! r->drum)
            return false;
        auto key = padAt (*r, p);
        if (key < 0 && (devices.contains (p) || chains.contains (p)))
            key = selectedPadKey (*r);
        if (key < 0)
            key = firstFreeKey (*r);
        for (const auto& f : files)
            if (const juce::File file (f); SampleLibrary::isSampleFile (file) && key < rack::drumPadCount)
                loadSampleOnPad (key++, file);
        return true;
    }

    // a device's own editor: a nested rack opens as a rack; anything else as in the Patcher (plugin window, built-in editor)
    void openDevice (int n)
    {
        if (n < 0 || n >= (int) shown.nodes.size())
            return;
        const auto& node = shown.nodes[(std::size_t) n];
        if (rack::isRack (node.effect) || rack::isRack (node.channel))
        {
            const auto generator = node.generator;
            RackLocator inner = [outer = locate, n, generator] (Song& song) -> PatcherDoc* {
                auto* d = outer ? outer (song) : nullptr;
                if (d == nullptr || n >= (int) d->nodes.size())
                    return nullptr;
                auto& x = d->nodes[(std::size_t) n];
                return generator ? (rack::isRack (x.channel) ? &x.channel.patcher : nullptr) : (rack::isRack (x.effect) ? &x.effect.patcher : nullptr);
            };
            auto view = std::make_unique<RackView> (engine, inner, std::nullopt, key + "-" + juce::String (n), true, nullptr);
            view->setSize (720, 230);
            if (auto* w = openToolWindow (std::move (view), nodeName (n), key + "-rack-" + juce::String (n)))
                w->setResizable (true, false);
            return;
        }
        if (openNode)
            openNode (n);
    }
};

RackView::RackView (AudioEngine& engine, RackLocator locate, std::optional<AutomationTarget> automation, juce::String key, bool ownHeader,
                    std::function<void (int)> openNode)
    : impl (std::make_unique<Impl> (*this, engine, std::move (locate), std::move (automation), std::move (key), ownHeader, std::move (openNode)))
{
    impl->refresh();
    setWantsKeyboardFocus (true); // (a Drum Rack's pad shortcuts; taken only by a click on a pad)
    setMouseClickGrabsKeyboardFocus (false);
    startTimerHz (30);
}

RackView::~RackView() = default;

void RackView::mapSpots (std::vector<mapmode::Spot>& out) { impl->mapSpots (out); }

juce::PopupMenu RackView::variationMenuForCheck (int variation) { return impl->variationMenu (variation); }

void RackView::setMapStripForSnapshot (bool shown)
{
    impl->stripForSnapshot = shown;
    repaint();
}

void RackView::learnVariationCommandForCheck (RemoteAction command) { impl->startLearn (command); }

bool RackView::isLearningForCheck() const
{
    impl->watchLearn();
    return impl->learning.has_value();
}

bool RackView::extractForCheck (int chain, int padKey, std::optional<ChannelDef>& channel, std::optional<EffectSlot>& slot)
{
    impl->refresh();
    return impl->extractPayload (chain, padKey, channel, slot);
}

bool RackView::keyPressed (const juce::KeyPress& key) { return impl->padKey (key); }

int RackView::autoSelectForSnapshot (const std::array<std::uint64_t, 2>& keys)
{
    impl->keysForCheck = keys;
    impl->refresh();
    impl->watchAutoSelect();
    impl->keysForCheck.reset();
    const auto* r = impl->rack();
    return r != nullptr ? r->selectedChain : -1;
}

void RackView::clickForSnapshot (juce::Point<int> at)
{
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (source, at.toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                              this, this, now, at.toFloat(), now, 1, false);
    mouseDown (e);
    mouseUp (e.withNewPosition (at.toFloat()));
}

juce::Rectangle<int> RackView::autoSelectButtonForSnapshot() const
{
    const auto* r = impl->rack();
    return r != nullptr ? impl->autoSelectButton (*r) : juce::Rectangle<int>();
}

void RackView::padLitForSnapshot (int key)
{
    if (key >= 0 && key < 128)
    {
        impl->soundingShown[(std::size_t) (key >> 6)] |= std::uint64_t (1) << (key & 63);
        impl->litUntil[(std::size_t) key] = juce::Time::getMillisecondCounterHiRes() + 60000.0;
    }
    repaint();
}

juce::PopupMenu RackView::padMenuForSnapshot (int key)
{
    const auto* r = impl->rack();
    return r != nullptr ? impl->padMenu (key, rack::padChain (*r, key)) : juce::PopupMenu();
}

juce::PopupMenu RackView::ioMenuForSnapshot (int chain, int column) { return impl->ioMenu (chain, column); }

int RackView::preferredWidth (int height) const { return impl->width (height); }
int RackView::minimumWidth (int height) const { return impl->width (height, true); }
void RackView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! impl->wheel (e.getPosition(), std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY))
        juce::Component::mouseWheelMove (e, w);
}

std::unique_ptr<juce::Component> RackView::makeTitleAccessory()
{
    struct Accessory final : juce::Component, public juce::TooltipClient
    {
        juce::TextButton rand { "Rand" }, map { "Map" };
        // Live's look (round 190jn, CL-21): Live's rack title bar has R (randomise, a round well) and M (map, a square
        // well, lit while mapping) at 13 px on a 16 px pitch (live-session.png "H..." rack 1271..1299)
        static bool live() { return theme::livelook::active(); }
        juce::Rectangle<float> wellOf (int k) const { return { (float) getWidth() - 16.0f * (float) (2 - k), (float) (getHeight() - 13) / 2.0f, 13.0f, 13.0f }; }
        void resized() override
        {
            rand.setVisible (! live());
            map.setVisible (! live());
            auto a = getLocalBounds();
            map.setBounds (a.removeFromRight (30));
            a.removeFromRight (2);
            rand.setBounds (a.removeFromRight (34));
        }
        void paint (juce::Graphics& g) override
        {
            if (! live())
                return;
            namespace ll = theme::livelook;
            g.setFont (theme::font (theme::px (9.0f), true));
            g.setColour (ll::drawWell (g, wellOf (0), false));
            g.drawText ("R", wellOf (0), juce::Justification::centred, false);
            const auto m = wellOf (1);
            const bool lit = map.getToggleState();
            // round 190nc: lit in Live's Map green #00DA48 in a #111111 rim (190my l8 x 312..324 y 809..821)
            g.setColour (lit ? liveMapWellRim : ll::wellRim);
            g.fillRoundedRectangle (m, 2.0f);
            g.setColour (lit ? liveMapWell : ll::well);
            g.fillRoundedRectangle (m.reduced (1.0f), 1.5f);
            g.setColour (lit ? ll::ink : ll::text);
            g.drawText ("M", m, juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! live() || ! getLocalBounds().contains (e.getPosition()))
                return;
            if (wellOf (0).expanded (1.0f).contains (e.position) && rand.onClick != nullptr)
                rand.onClick();
            else if (wellOf (1).expanded (1.0f).contains (e.position) && map.onClick != nullptr)
            {
                map.setToggleState (! map.getToggleState(), juce::dontSendNotification);
                map.onClick();
            }
            repaint();
        }
        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative().toFloat();
            return live() ? (wellOf (0).contains (p) ? rand.getTooltip() : wellOf (1).contains (p) ? map.getTooltip() : juce::String()) : juce::String();
        }
    };
    auto a = std::make_unique<Accessory>();
    a->addAndMakeVisible (a->rand);
    a->addAndMakeVisible (a->map);
    a->map.setClickingTogglesState (true);
    juce::Component::SafePointer<RackView> safe (this);
    a->rand.setTooltip (impl->rand.getTooltip());
    a->map.setTooltip (impl->map.getTooltip());
    a->rand.onClick = [safe] {
        if (safe != nullptr)
            safe->impl->rand.onClick();
    };
    a->map.onClick = [safe, m = &a->map] {
        if (safe != nullptr)
            safe->setMapMode (m->getToggleState());
    };
    // (round 190nc: Map mode can end from elsewhere — another rack mapping, a check: the M follows it)
    impl->syncAccessory = [button = &a->map, owner = juce::Component::SafePointer<juce::Component> (a.get())] (bool on) {
        if (owner == nullptr)
            return;
        button->setToggleState (on, juce::dontSendNotification);
        owner->repaint();
    };
    return a;
}

namespace
{
// Map mode in a title bar that isn't the rack's own (the Device View card, decision R2): the mapping list as a pop-up
// next to the rack, drawn and handled by the rack view itself
struct MapListPopup final : juce::Component, private juce::Timer
{
    juce::Component::SafePointer<RackView> view;
    std::function<void (juce::Graphics&, juce::Rectangle<int>)> paintList;
    std::function<void (const juce::MouseEvent&, juce::Rectangle<int>, int)> mouse; // (0 down, 1 drag, 2 up)
    MapListPopup()
    {
        setSize (mapListWidth, 220);
        startTimerHz (15);
    }
    void paint (juce::Graphics& g) override
    {
        if (view != nullptr)
            paintList (g, getLocalBounds());
    }
    void mouseDown (const juce::MouseEvent& e) override { if (view != nullptr) mouse (e, getLocalBounds(), 0); }
    void mouseDrag (const juce::MouseEvent& e) override { if (view != nullptr) mouse (e, getLocalBounds(), 1); }
    void mouseUp (const juce::MouseEvent& e) override { if (view != nullptr) mouse (e, getLocalBounds(), 2); }
    void timerCallback() override { repaint(); }
};
} // namespace

void RackView::setPowerSwitch (std::function<bool()> isOn, std::function<void()> toggle)
{
    impl->isOn = std::move (isOn);
    impl->toggleOn = std::move (toggle);
    repaint();
}

namespace
{
std::function<juce::Component*()> mappingsHostFn;   // round 190nc: rackcards::setMappingsHost
juce::Component::SafePointer<RackView> mappingRack; // the Device View rack in Map mode (one at a time, as Live)

// Round 190nc (DL-95): Live's Macro Mappings list over the Browser (its place in Live, 190mv mm6), drawn and handled by
// the rack view; it follows the host's size and goes with Map mode
struct MappingsPanel final : juce::Component, private juce::ComponentListener
{
    juce::Component::SafePointer<juce::Component> host;
    std::function<void (juce::Graphics&, juce::Rectangle<int>)> paintList;
    std::function<void (const juce::MouseEvent&, juce::Rectangle<int>, int)> mouse; // (0 down, 1 drag, 2 up)
    explicit MappingsPanel (juce::Component& h) : host (&h)
    {
        setTitle (tr ("Macro Mappings"));
        h.addAndMakeVisible (*this);
        toFront (false);
        h.addComponentListener (this);
        setBounds (h.getLocalBounds());
    }
    ~MappingsPanel() override
    {
        if (host != nullptr)
        {
            host->removeComponentListener (this);
            host->removeChildComponent (this);
        }
    }
    void componentMovedOrResized (juce::Component& c, bool, bool) override { setBounds (c.getLocalBounds()); }
    void paint (juce::Graphics& g) override { paintList (g, getLocalBounds()); }
    void mouseDown (const juce::MouseEvent& e) override { mouse (e, getLocalBounds(), 0); }
    void mouseDrag (const juce::MouseEvent& e) override { mouse (e, getLocalBounds(), 1); }
    void mouseUp (const juce::MouseEvent& e) override { mouse (e, getLocalBounds(), 2); }
};
} // namespace

void RackView::setMapMode (bool on)
{
    if (on && ! impl->ownHeader && mappingRack != nullptr && mappingRack.getComponent() != this) // (one rack maps at a time)
        mappingRack->setMapMode (false);
    mapping = on;
    impl->map.setToggleState (on, juce::dontSendNotification);
    if (impl->syncAccessory)
        impl->syncAccessory (on);
    impl->picked.reset();
    impl->mappingsPanel.reset();
    if (! impl->ownHeader)
        mappingRack = on ? this : nullptr;
    resized();
    repaint();
    if (! on || impl->ownHeader)
        return;
    juce::Component::SafePointer<RackView> safe (this);
    auto paintList = [safe] (juce::Graphics& g, juce::Rectangle<int> area) {
        if (safe == nullptr || safe->impl->rack() == nullptr)
            return;
        const auto saved = safe->impl->mapList;
        safe->impl->mapList = area;
        safe->impl->paintMapList (g, *safe->impl->rack());
        safe->impl->mapList = saved;
    };
    auto mouse = [safe] (const juce::MouseEvent& e, juce::Rectangle<int> area, int phase) {
        if (safe == nullptr || safe->impl->rack() == nullptr)
            return;
        auto& impl = *safe->impl;
        const auto saved = impl.mapList;
        impl.mapList = area;
        impl.dragStart = phase == 0 ? e.getPosition() : impl.dragStart;
        if (phase == 0)
        {
            impl.drag = Impl::Drag::none;
            impl.mapListDown (e, *impl.rack());
        }
        else if (phase == 1)
            impl.mouseDrag (e);
        else
            impl.mouseUp (e);
        impl.mapList = saved;
    };
    // Live's look: the list in the Browser's place (round 190nc), else beside the rack (decision R2)
    if (auto* host = impl->inlineLook() && mappingsHostFn ? mappingsHostFn() : nullptr; host != nullptr)
    {
        auto panel = std::make_unique<MappingsPanel> (*host);
        panel->paintList = paintList;
        panel->mouse = mouse;
        impl->mappingsPanel = std::move (panel);
        return;
    }
    if (isShowing())
    {
        auto popup = std::make_unique<MapListPopup>();
        popup->view = this;
        popup->paintList = paintList;
        popup->mouse = mouse;
        juce::CallOutBox::launchAsynchronously (std::move (popup), getScreenBounds().withWidth (40), nullptr);
    }
}

bool RackView::showsDevicesInline() const { return impl->inlineShown(); }
int RackView::titleBarWidth() const
{
    const auto* r = impl->rack();
    return r != nullptr && impl->inlineShown() ? impl->ownPartWidth (*r) : 0;
}
bool RackView::hitTest (int x, int y)
{
    if (const auto top = impl->ownTop(); top > 0 && y < top && x < titleBarWidth())
        return false;
    return juce::Component::hitTest (x, y);
}
ui::Hint RackView::hintAt (juce::Point<int> p)
{
    auto& in = *impl;
    const auto* r = in.rack();
    if (r == nullptr || ! in.inlineLook())
        return {};
    if (mapping && in.macros.contains (p))
        for (int m = 0; m < r->shownMacros; ++m)
            if (in.mapButton (m).contains (p))
                return { tr ("Map: click a device parameter first, then this button to give it to this macro. Its range is set in the Macro Mappings list"),
                         {}, false, true };
    for (const auto& c : in.inlineCards)
    {
        if (! c.box.contains (p))
            continue;
        const auto name = in.nodeName (c.node);
        if (Impl::inlineLed (c).expanded (2).contains (p))
            return { tr ("Device on / off"), name, false, false };
        if (! c.folded && Impl::inlineWindow (c).contains (p))
            return { tr ("Show or hide the window"), name, false, false };
        for (int k = 0; k < (int) c.params.size(); ++k)
            if (Impl::inlineKnob (c, k).contains (p))
            {
                const auto param = c.params[(std::size_t) k];
                const auto& node = in.shown.nodes[(std::size_t) c.node];
                const auto label = str (effectInfo (node.effect.kind).params[(std::size_t) param].name);
                if (mapping)
                    return { tr ("Click to pick this parameter, then press a macro's Map button"), label, false, false };
                if (const auto m = rack::macroOf (*r, in.paramMapping (c.node, param)); m >= 0)
                    return { tr ("Driven by {0}", { in.macroName (m) }), label + ": " + in.nodeValueText (c.node, param), false, false };
                return { label, in.nodeValueText (c.node, param), false, false };
            }
        return { tr ("Click: select. Double-click the title: fold / unfold. Right-click: its menu"), name, false, true };
    }
    return {};
}
int RackView::inlineDeviceCountForCheck() const { return (int) impl->inlineCards.size(); }
juce::PopupMenu RackView::chainMenuForCheck (int chain)
{
    impl->refresh();
    return impl->chainMenu (chain);
}
juce::PopupMenu RackView::zoneMenuForCheck (int chain)
{
    impl->refresh();
    return impl->zoneMenu (chain);
}
void RackView::padCopyForCheck (int fromKey, int toKey) { impl->edit ([fromKey, toKey] (PatcherDoc& d) { rack::copyPadOnto (d, fromKey, toKey); }); }
juce::Rectangle<int> RackView::inlineDeviceBoundsForCheck (int device) const
{
    return device >= 0 && device < (int) impl->inlineCards.size() ? impl->inlineCards[(std::size_t) device].box : juce::Rectangle<int>();
}
juce::Rectangle<int> RackView::inlineKnobBoundsForCheck (int device, int knob) const
{
    if (device < 0 || device >= (int) impl->inlineCards.size())
        return {};
    const auto& c = impl->inlineCards[(std::size_t) device];
    return knob >= 0 && knob < (int) c.params.size() ? Impl::inlineKnob (c, knob) : juce::Rectangle<int>();
}
void RackView::toggleInlineFoldForCheck (int device)
{
    if (device >= 0 && device < (int) impl->inlineCards.size())
        impl->toggleFold (impl->inlineCards[(std::size_t) device].node);
}
juce::Rectangle<int> RackView::mapButtonBoundsForCheck (int macro) const { return impl->mapButton (macro); }
juce::Component* RackView::mappingsListForCheck() const { return impl->mappingsPanel.get(); }

void RackView::paint (juce::Graphics& g) { impl->paint (g); }
void RackView::resized() { impl->place(); }
void RackView::mouseDown (const juce::MouseEvent& e) { impl->mouseDown (e); }
void RackView::mouseDrag (const juce::MouseEvent& e) { impl->mouseDrag (e); }
void RackView::mouseUp (const juce::MouseEvent& e) { impl->mouseUp (e); }
void RackView::mouseDoubleClick (const juce::MouseEvent& e) { impl->mouseDoubleClick (e); }
void RackView::mouseMove (const juce::MouseEvent&) {}

juce::Rectangle<int> RackView::padBounds (int key) const
{
    const auto* r = impl->rack();
    return r != nullptr && r->drum && ! impl->pads.isEmpty() ? impl->padRect (*r, key) : juce::Rectangle<int>();
}

int RackView::padKeyAt (juce::Point<int> p) const
{
    const auto* r = impl->rack();
    return r != nullptr && r->drum && ! impl->pads.isEmpty() ? impl->padAt (*r, p) : -1;
}

bool RackView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if ((impl->drum() && SampleLibrary::isSampleFile (juce::File (f))) || juce::File (f).hasFileExtension ("fst;adv;adg"))
            return true;
    return false;
}

void RackView::filesDropped (const juce::StringArray& files, int x, int y)
{
    impl->dropMarkerX = -1;
    if (files.size() == 1 && juce::File (files[0]).hasFileExtension ("fst;adv;adg")) // (round 190hr: a preset into a chain)
    {
        impl->dropFile (juce::File (files[0]), { x, y });
        return;
    }
    if (impl->drum())
        impl->dropSamples (files, { x, y });
}

bool RackView::isInterestedInDragSource (const SourceDetails& details)
{
    if (impl->rack() == nullptr || details.sourceComponent == this) // (round 190yz: its own chain dragged out and back)
        return false;
    // (issue #526, round 190zx: a sample from the Browser onto a Drum Rack, as a sample from the file manager: the pad
    // under the mouse, else the selected / first free one; it said "Drop an instrument or sample here" but took only files)
    const auto file = BrowserComponent::isBrowserDrag (details) ? BrowserComponent::draggedFile (details) : juce::File();
    return BrowserComponent::isEffectDrag (details) || BrowserComponent::isGeneratorDrag (details)
           || (file.hasFileExtension ("fst;adv;adg")) || (impl->drum() && SampleLibrary::isSampleFile (file));
}

void RackView::itemDragMove (const SourceDetails& details)
{
    const auto* r = impl->rack();
    int x = -1;
    if (r != nullptr && impl->devices.contains (details.localPosition))
    {
        const auto at = impl->dropPositionAt (*r, details.localPosition);
        const auto n = (int) impl->shownDevices (*r).size();
        x = (at < 0 ? impl->deviceBox (n) : impl->deviceBox (at)).getX() - 2;
    }
    if (x != impl->dropMarkerX)
    {
        impl->dropMarkerX = x;
        repaint();
    }
}

void RackView::itemDragExit (const SourceDetails&)
{
    impl->dropMarkerX = -1;
    repaint();
}

void RackView::itemDropped (const SourceDetails& details)
{
    impl->dropMarkerX = -1;
    repaint();
    const auto p = details.localPosition;
    if (BrowserComponent::isEffectDrag (details))
    {
        if (auto fx = BrowserComponent::draggedEffect (details))
        {
            PatchNode n;
            n.effect = std::move (*fx);
            impl->dropNode (std::move (n), p);
        }
        return;
    }
    if (BrowserComponent::isGeneratorDrag (details))
    {
        if (auto c = BrowserComponent::draggedGenerator (details))
        {
            PatchNode n;
            n.generator = true;
            n.channel = std::move (*c);
            impl->dropNode (std::move (n), p);
        }
        return;
    }
    const auto file = BrowserComponent::draggedFile (details);
    if (impl->drum() && SampleLibrary::isSampleFile (file)) // (issue #526)
    {
        impl->dropSamples ({ file.getFullPathName() }, p);
        return;
    }
    impl->dropFile (file, p);
}

bool RackView::dropNodeForCheck (PatchNode node, juce::Point<int> at) { return impl->dropNode (std::move (node), at); }
void RackView::timerCallback()
{
    // round 190yz: a map mode switched on / off shows / hides the variation strip; a command's MIDI learn waits
    if (impl->commandable() && impl->engine.getMapMode() != impl->stripMode)
    {
        impl->stripMode = impl->engine.getMapMode();
        repaint();
    }
    impl->watchLearn();
    impl->stepGlide();
    impl->refresh();
    impl->watchSounding(); // round 190lr (DL-94)
    impl->watchAutoSelect(); // round 190mr (DL-92)
}

// ---------------------------------------------------------------------------------------------------------------

namespace RackWindows
{
namespace
{
RackLocator slotLocator (int track, int slot)
{
    return [track, slot] (Song& song) -> PatcherDoc* {
        if (track < 0 || track >= (int) song.mixer.size() || slot < 0 || slot >= (int) song.mixer[(std::size_t) track].effects.size())
            return nullptr;
        auto& fx = song.mixer[(std::size_t) track].effects[(std::size_t) slot];
        return rack::isRack (fx) ? &fx.patcher : nullptr;
    };
}

RackLocator channelLocator (int channel)
{
    return [channel] (Song& song) -> PatcherDoc* {
        if (channel < 0 || channel >= (int) song.channels.size())
            return nullptr;
        auto& c = song.channels[(std::size_t) channel];
        return rack::isRack (c) ? &c.patcher : nullptr;
    };
}

juce::String channelKey (int channel) { return "rack-ch-" + juce::String (channel); }

// round 190sy: racks dock like the other plugin windows (LYNX_RACKS_DOCK=0 keeps the old floating window, A/B)
bool racksDock()
{
    static const bool on = juce::SystemStats::getEnvironmentVariable ("LYNX_RACKS_DOCK", "1") != "0";
    return on;
}

void open (std::unique_ptr<RackView> view, const juce::String& title, const juce::String& key)
{
    const auto w = std::max (420, view->preferredWidth (210));
    view->setSize (w, 232);
    auto* raw = view.get();
    if (auto* window = openToolWindow (std::move (view), title, key, false, ! racksDock()))
    {
        window->setResizable (true, false);
        juce::Component::SafePointer<juce::DocumentWindow> safe (window);
        raw->onPreferredWidthChanged = [safe, raw] {
            if (safe != nullptr)
                safe->setSize (std::max (420, raw->preferredWidth (raw->getHeight())), safe->getHeight());
        };
        // Round 190sy (Discord 10.net, "drum rack and instrument rack open in extra window (kind of detached)"): a rack is
        // a generator's or an insert's plugin window, so it docks in the workspace as FL's plugin windows and LYNX's
        // other editors do (round 190ev), instead of a window of its own above the main window. FL's "Detach all new
        // plugins", LYNX_DOCKED_PLUGINS=0 or a floating panel it was opened from keep it a floating window.
        if (racksDock())
            dockOrKeepAbove (*window, true);
    }
}
} // namespace

std::unique_ptr<RackView> makeSlotView (AudioEngine& engine, int track, int slot, bool ownHeader)
{
    AutomationTarget t;
    t.kind = AutomationTargetKind::effectParam;
    t.index = track;
    t.slot = slot;
    auto view = std::make_unique<RackView> (engine, slotLocator (track, slot), t, "rack-fx-" + juce::String (track) + "-" + juce::String (slot), ownHeader,
                                            [&engine, track, slot] (int n) { PatcherWindows::openNodeEditor (engine, false, track, slot, n); });
    auto slotOf = [&engine, track, slot] () -> const EffectSlot* {
        const auto& song = engine.getSong();
        return track >= 0 && track < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) track].effects.size()
                   ? &song.mixer[(std::size_t) track].effects[(std::size_t) slot]
                   : nullptr;
    };
    view->setPowerSwitch ([slotOf] { const auto* s = slotOf(); return s != nullptr && s->enabled; },
                          [&engine, track, slot] {
                              engine.editSong ([track, slot] (Song& song) {
                                  if (track >= 0 && track < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) track].effects.size())
                                      song.mixer[(std::size_t) track].effects[(std::size_t) slot].enabled = ! song.mixer[(std::size_t) track].effects[(std::size_t) slot].enabled;
                              });
                          });
    return view;
}

std::unique_ptr<RackView> makeChannelView (AudioEngine& engine, int channel, bool ownHeader)
{
    AutomationTarget t;
    t.kind = AutomationTargetKind::channelParam;
    t.index = channel;
    auto view = std::make_unique<RackView> (engine, channelLocator (channel), t, channelKey (channel), ownHeader,
                                            [&engine, channel] (int n) { PatcherWindows::openNodeEditor (engine, true, channel, 0, n); });
    view->setPowerSwitch ([&engine, channel] {
                              const auto& song = engine.getSong();
                              return channel >= 0 && channel < (int) song.channels.size() && ! song.channels[(std::size_t) channel].muted;
                          },
                          [&engine, channel] {
                              engine.editSong ([channel] (Song& song) {
                                  if (channel >= 0 && channel < (int) song.channels.size())
                                      song.channels[(std::size_t) channel].muted = ! song.channels[(std::size_t) channel].muted;
                              });
                          });
    return view;
}

void openSlot (AudioEngine& engine, int track, int slot)
{
    const auto& song = engine.getSong();
    const auto name = track >= 0 && track < (int) song.mixer.size() ? str (song.mixer[(std::size_t) track].name) : juce::String();
    open (makeSlotView (engine, track, slot, true), tr ("Audio Effect Rack") + (name.isNotEmpty() ? " - " + name : juce::String()),
          "rack-fx-" + juce::String (track) + "-" + juce::String (slot));
}

void openChannel (AudioEngine& engine, int channel)
{
    const auto& song = engine.getSong();
    const auto name = channel >= 0 && channel < (int) song.channels.size() ? str (song.channels[(std::size_t) channel].name) : juce::String();
    const auto drumRack = channel >= 0 && channel < (int) song.channels.size() && rack::isDrumRack (song.channels[(std::size_t) channel]);
    open (makeChannelView (engine, channel, true), name.isNotEmpty() ? name : drumRack ? tr ("Drum Rack") : tr ("Instrument Rack"), channelKey (channel));
}

bool isChannelOpen (int channel) { return findToolWindow (channelKey (channel)) != nullptr; }

void closeChannel (int channel)
{
    if (auto* w = findToolWindow (channelKey (channel)))
        delete w;
}

bool isLivePreset (const juce::File& file) { return file.hasFileExtension ("adv;adg"); }

// --- round 190yz: a mapped variation command ------------------------------------------------------------------------------
namespace
{
// A launch with the rack's LYNX glide (decision D6) driven from a mapping: the macros move over glideMs, stepped by the
// message loop at ~30 Hz as the rack's view steps its own (one undo step at the end). A newer launch on the same rack
// ends the older glide.
std::map<std::tuple<int, int, int>, std::uint64_t>& glideRuns()
{
    static std::map<std::tuple<int, int, int>, std::uint64_t> runs;
    return runs;
}
std::tuple<int, int, int> glideKey (const AutomationTarget& t) { return { (int) t.kind, t.index, t.slot }; }

struct RemoteGlide
{
    AutomationTarget rack;
    std::array<float, rackMacroCount> from {}, to {};
    std::array<bool, rackMacroCount> moves {};
    double start = 0.0, length = 0.0;
    int variation = -1;
    std::uint64_t run = 0;
};

void stepRemoteGlide (AudioEngine* engine, RemoteGlide g)
{
    if (glideRuns()[glideKey (g.rack)] != g.run)
        return; // (a newer launch took over)
    const auto t = std::clamp ((juce::Time::getMillisecondCounterHiRes() - g.start) / std::max (1.0, g.length), 0.0, 1.0);
    engine->editSong ([g, t] (Song& song) {
        auto* d = rack::rackAt (song, g.rack);
        if (d == nullptr || rack::rackOf (*d) == nullptr)
            return;
        for (int m = 0; m < rackMacroCount; ++m)
            if (g.moves[(std::size_t) m])
                rack::setMacro (*d, m, g.from[(std::size_t) m] + (g.to[(std::size_t) m] - g.from[(std::size_t) m]) * (float) t);
        if (t >= 1.0 && g.variation < (int) rack::rackOf (*d)->variations.size())
        {
            rack::rackOf (*d)->selectedVariation = g.variation;
            rack::rackOf (*d)->latestVariation.value = g.variation;
        }
    }, t >= 1.0);
    if (t < 1.0)
        juce::Timer::callAfterDelay (33, [engine, g] { stepRemoteGlide (engine, g); });
}

void launchMapped (AudioEngine& engine, const AutomationTarget& target, int v)
{
    const auto* doc = rack::rackAt (engine.getSong(), target);
    const auto* r = doc != nullptr ? rack::rackOf (*doc) : nullptr;
    if (r == nullptr || v < 0 || v >= (int) r->variations.size())
        return;
    auto& run = glideRuns()[glideKey (target)];
    ++run; // (an instant launch ends a glide too)
    if (r->glideMs <= 0.0f) // (Live: the macros jump; one undo step, as a click on ▶)
    {
        engine.editSong ([target, v] (Song& song) {
            if (auto* d = rack::rackAt (song, target))
                rack::launchVariation (*d, v);
        });
        return;
    }
    RemoteGlide g;
    g.rack = target;
    const auto& x = r->variations[(std::size_t) v];
    for (int m = 0; m < rackMacroCount; ++m)
    {
        g.from[(std::size_t) m] = r->macros[(std::size_t) m].value;
        g.to[(std::size_t) m] = x.values[(std::size_t) m];
        g.moves[(std::size_t) m] = x.has[(std::size_t) m] && ! r->macros[(std::size_t) m].excludeFromVariations;
    }
    g.start = juce::Time::getMillisecondCounterHiRes();
    g.length = r->glideMs;
    g.variation = v;
    g.run = run;
    stepRemoteGlide (&engine, g);
}
} // namespace

void runVariationCommand (AudioEngine& engine, const AutomationTarget& target, rack::VariationCommand command, int value)
{
    const auto* doc = rack::rackAt (engine.getSong(), target);
    if (doc == nullptr || rack::rackOf (*doc) == nullptr)
        return;
    using C = rack::VariationCommand;
    if (command == C::launch || command == C::latest)
    {
        auto copy = *doc; // (which one: read only)
        launchMapped (engine, target, rack::variationCommand (copy, command, value));
        return;
    }
    // Up / Down / Select move the highlight only (no undo step, as a click on a row); New stores one (an undo step)
    engine.editSong ([target, command, value] (Song& song) {
        if (auto* d = rack::rackAt (song, target))
            rack::variationCommand (*d, command, value);
    }, command == C::store);
}

std::optional<ChannelDef> instrumentFromLivePreset (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        error = tr ("Could not read {0}", { file.getFullPathName() });
        return std::nullopt;
    }
    const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
    std::string why;
    if (auto p = importLiveInstrumentPreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize()), livePresetImportOptions (file), &why))
    {
        if (p->channel.name.empty())
            p->channel.name = file.getFileNameWithoutExtension().toStdString();
        return std::move (p->channel);
    }
    error = tr ("LYNX SHARE can't build an instrument from this preset. Try another preset.");
    return std::nullopt;
}

void saveLivePreset (AudioEngine& engine, RackLocator locate, const juce::String& name)
{
    static std::unique_ptr<juce::FileChooser> chooser; // (one save dialog at a time)
    const auto folder = platform::settingsFile ("Presets").getChildFile ("Racks");
    folder.createDirectory();
    const auto stem = juce::File::createLegalFileName (name.isNotEmpty() ? name : juce::String ("Rack"));
    chooser = lynx::ui::makeFileChooser (tr ("Save as Live rack preset (.adg)..."), folder.getChildFile (stem + ".adg"), "*.adg");
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                             [&engine, locate, name] (const juce::FileChooser& c) {
        auto file = c.getResult();
        if (file == juce::File())
            return;
        if (! file.hasFileExtension ("adg"))
            file = file.withFileExtension ("adg");
        engine.capturePluginStates(); // (the plugins' current settings go into the preset)
        auto& song = const_cast<Song&> (engine.getSong());
        const auto* doc = locate ? locate (song) : nullptr;
        if (doc == nullptr)
            return;
        AlsExportOptions options;
        options.creator = "LYNX SHARE";
        auto& host = engine.getPluginHost();
        options.pluginRecord = [&host] (const PluginRef& ref, bool instrument) { return host.flWrapperRecord (ref, instrument); };
        const auto result = exportLiveRackPreset (*doc, name.toStdString(), options);
        if (result.bytes.empty() || ! safewrite::replaceWithData (file, result.bytes.data(), result.bytes.size()))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save as Live rack preset (.adg)..."),
                                                    tr ("The rack preset could not be written"));
            return;
        }
        if (! result.notes.empty())
        {
            juce::StringArray lines;
            for (std::size_t i = 0; i < std::min<std::size_t> (result.notes.size(), 8); ++i)
                lines.add (lynx::utf8text::toJuce (result.notes[i]));
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Save as Live rack preset (.adg)..."),
                                                    tr ("Saved. Left out (Live has no such device):") + "\n" + lines.joinIntoString ("\n"));
        }
        else
            ui::postHint ({ tr ("Saved {0}", { file.getFileName() }), {} }, 3000);
    });
}
} // namespace RackWindows

namespace rackcards
{
namespace
{
class RackCard final : public DetailCard
{
public:
    explicit RackCard (std::unique_ptr<RackView> v) : view (std::move (v))
    {
        addAndMakeVisible (*view);
        accessory = view->makeTitleAccessory();
        view->onPreferredWidthChanged = [this] {
            if (onPreferredWidthChanged)
                onPreferredWidthChanged();
        };
    }
    // as wide as the rack wants, but not past the chain's right edge (so its title bar's Rand / Map stay in view): the
    // devices pane gives way first and scrolls
    int preferredWidth (int bodyHeight) const override
    {
        const auto wanted = view->preferredWidth (bodyHeight);
        if (view->showsDevicesInline()) // (round 190nc: Live's rack is as wide as its devices; the Device View scrolls)
            return wanted + 4;
        return widthLimit > 0 ? std::max (std::min (wanted, widthLimit), view->minimumWidth (bodyHeight)) : wanted;
    }
    int titleBarWidth() const override
    {
        const auto w = view->titleBarWidth();
        return w > 0 ? w + 2 : 0; // (the body sits 2 px in)
    }
    juce::Component* titleAccessory() override { return accessory.get(); }
    int titleAccessoryWidth() const override { return theme::livelook::active() ? 32 : RackView::titleAccessoryWidth; }
    void resized() override { view->setBounds (getLocalBounds()); }

private:
    std::unique_ptr<RackView> view;
    std::unique_ptr<juce::Component> accessory;
};
} // namespace

void setMappingsHost (std::function<juce::Component*()> host) { mappingsHostFn = std::move (host); }

void install()
{
    DetailView::effectCardFactory = [] (AudioEngine& engine, int insert, int slot, const EffectSlot& fx) -> std::unique_ptr<DetailCard> {
        if (! rack::isRack (fx))
            return nullptr;
        return std::make_unique<RackCard> (RackWindows::makeSlotView (engine, insert, slot, false));
    };
    DetailView::instrumentCardFactory = [] (AudioEngine& engine, int channel, const ChannelDef& c) -> std::unique_ptr<DetailCard> {
        if (! rack::isRack (c))
            return nullptr;
        return std::make_unique<RackCard> (RackWindows::makeChannelView (engine, channel, false));
    };
}
} // namespace rackcards
} // namespace lynx
