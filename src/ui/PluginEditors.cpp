#include "ui/WindowHints.h"
#include "engine/SafeText.h"
#include "ui/ModRing.h"
#include "ui/FlMods.h" // (issue #393: FL's Ctrl role, ⌘ on a Mac, as the texts say)
#include "engine/SafeWrite.h" // (rollup 0.1.32 step 6: Gross Beat's .fnv save, ui/GrossBeatEditor.inc)
#include "ui/SlotWatch.h"
#include "ui/WindowPlaces.h"
#include "ui/FrameTicker.h"
#include "ui/PatcherEditor.h"
#include "ui/ControllerEditors.h"
#include "ui/Controllers164.h"
#include "ui/NewtoneEditor.h"
#include "ui/PolyEditor.h"
#include <set>

#include "ui/AudioEditor.h"
#include "ui/AudioEditorTools.h"
#include "ui/ToolWindow.h"
#include "ui/VisualEditors.h"
#include "ui/FlExtraEditors.h"
#include "ui/PluginEditors.h"
#include "ui/BaseDiag.h"
#include "core/EditorScale.h"
#include "core/EditorLimit.h"
#include "core/LuxeVerb.h"
#include "core/PresetCycle.h"
#include "core/ShownEffectSlot.h"

#include <cstring>
#include <map>
#include <unordered_map>
#include <array>
#include <optional>

#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/Transmitter.h"
#include "core/TransporterFl.h"
#include "core/FruityShapers.h"
#include "core/FlCurve.h"
#include "core/GrossBeat.h"
#include "core/FruityVocoder.h"
#include "core/GrossBeatLocator.h"
#include "core/LynxTune.h"
#include "core/MaximusFx.h"
#include "core/MixSuite.h"
#include "core/EchoSuite.h"
#include "core/VoiceTools.h"
#include "core/ParametricEqFl.h"
#include "core/VocalPitch.h"
#include "core/FruityBasicFx.h"
#include "core/FruityDynamics.h"
#include "core/DynamicsHistory.h"
#include "core/PluginLayout.h"
#include "core/StateParams.h"
#include "core/ConvolverFx.h"
#include "core/EquoFx.h"
#include "core/MultibandDelayFx.h"
#include "core/Vocodex.h"
#include "core/LovePhilter.h"
#include "core/HardwareInsert.h"
#include "core/Diptych.h"
#include "core/Surround.h" // round 190ya
#include "core/DistructorFx.h" // round 190zz-A: the module bar and peak meters (ui/DistructorEditor.inc)
#include "core/ChoiceText.h" // round 190zz-A: one text per choice (190zv O5)
#include "ui/I18nEntry.h"
#include "engine/Text.h"
#include "ui/DynamicsDisplays.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Motion.h"
#include "ui/MotionOverlay.h"
#include "core/PresetMix.h"
#include "ui/Icons.h"
#include "ui/FacetEqEditor.h"
#include "ui/ProEditors.h"
#include "ui/ParametricEqEditor.h"
#include "core/EffectPresets.h"
#include "ui/PluginHeader.h"
#include "ui/PluginSkin.h"
#include "ui/ImageReadback.h" // (round 190zy-A: the base picture)
#include "ui/PaintAB.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"
#include "ui/CaptionRoom.h" // round 190zp-a
#include "ui/TextCache.h"
#include "ui/WindowOwner.h"
#include "ui/FileChoosers.h"
#include "engine/FlStudio.h"
#include "platform/Paths.h"

#include "core/PeakShapes.h"
#include "core/DynamicsSuite.h" // (round 190zj: Prism's EQ Three face)
#include "ui/DesignDisplays.inc" // round 168r: the graphs of the designed editors

namespace lynx
{
namespace
{
bool demoDisplays = false; // --plugui: live displays show a synthetic signal

using plugui::Item;
using plugui::LayoutItem;

constexpr float headerHeight = 26.0f; // the presets bar (not scaled with the body)

bool hasStyle (const LayoutItem& item, std::uint32_t flag) noexcept
{
    return (item.style & flag) != 0;
}

// a row of tabs drawn as a column (taller than wide: Maximus' band selector)
// round 190zj: a Prism Multiband slot the .als import made from Live's EQ Three (its face: plugui::eqThreeLayout)
bool eqThreeFaceOf (const EffectSlot& fx) noexcept
{
    return fx.kind == EffectKind::prismMultiband && fx.params.size() > (std::size_t) dyn::prism::eqThreeFace
           && fx.params[(std::size_t) dyn::prism::eqThreeFace] >= 0.5f;
}

bool isVertical (const LayoutItem& item) noexcept
{
    return item.type == Item::tabs && item.h > item.w * 1.2f;
}

// --- the editor ----------------------------------------------------------------------------------

// round 190ih: what Gross Beat's editor paints while its live parts move (--uiperf), and the measurement switches
// (LYNX_GB_DIAG, also set by --uiperf's A/B steps: 1 no live repaints, 64 JUCE's software renderer for the window,
// bits 8-15 the live display's frames per second). The trail, an opaque editor, the cells alone and the locator alone
// were measured the same way and changed nothing (details190ih/HANDOFF.md); only the frame rate did.
struct GbPaintStats
{
    long count = 0;
    double pixels = 0.0, ms = 0.0;
};
inline GbPaintStats& gbPaintStats()
{
    static GbPaintStats stats;
    return stats;
}
inline int& gbDiagMask()
{
    static int mask = juce::SystemStats::getEnvironmentVariable ("LYNX_GB_DIAG", "0").getIntValue();
    return mask;
}
inline int gbDiag() { return gbDiagMask(); }
struct PaintCount
{
    PaintCount (bool on, juce::Graphics& g) : active (on)
    {
        if (active)
        {
            const auto clip = g.getClipBounds();
            gbPaintStats().pixels += (double) clip.getWidth() * (double) clip.getHeight();
            start = juce::Time::getMillisecondCounterHiRes();
        }
    }
    ~PaintCount()
    {
        if (active)
        {
            ++gbPaintStats().count;
            gbPaintStats().ms += juce::Time::getMillisecondCounterHiRes() - start;
        }
    }
    bool active;
    double start = 0.0;
};

class NativeEffectEditor final : public juce::Component,
                                 public ui::HintSource,
                                 public modring::TargetSource,
                                 private juce::ChangeListener,
                                 private juce::Timer
{
public:
    // `node` (round 165c): the editor of an effect node inside a Patcher instead of a mixer slot — `node.locate` finds its
    // slot in the song, `node.running` its running instance (the live meters); no presets bar, no automation targets
    struct NodeTarget
    {
        std::function<EffectSlot* (Song&)> locate;
        std::function<std::shared_ptr<Effect>()> running;
        juce::String name;
    };

    NativeEffectEditor (AudioEngine& e, int t, int s, float initialScale, int initialPage, NodeTarget nodeTarget = {})
        : engine (e),
          track (t),
          slot (s),
          node (std::move (nodeTarget))
    {
        if (const auto* fx = current())
        {
            kind = fx->kind;
            layout = &plugui::layoutFor (kind);
            if (kind == EffectKind::ember) // round 165: this window only opens for the Classic voicing — its one-screen
            {                              // panel, not the 1110-unit multiband page around it
                static const auto classic = [] { auto l = plugui::layoutFor (EffectKind::ember); l.height = 380; return l; }(); // (tp172d: 760 × 380)
                layout = &classic;
            }
            if (kind == EffectKind::maximus) // Soundgoodizer runs on the Maximus engine: its own page
                if (const auto blob = maximusfx::unpack (fx->state); blob && blob->build == hlfx::MaximusBuild::soundgoodizer)
                    layout = &plugui::soundgoodizerLayout();
            if (eqThreeFaceOf (*fx)) // round 190zj: a Prism Multiband slot imported from Live's EQ Three shows Live's face
                layout = &plugui::eqThreeLayout();
            if (isSoundgoodizerApprox (*fx)) // without FL's preset files: the same page drives the approximation
            {
                sgApprox = true;
                layout = &plugui::soundgoodizerLayout();
            }
        }

        accent = skin::accentFor (sgApprox ? EffectKind::maximus : kind);
        familyAccent = accent;
        if (skin::artForEffect (kind) != skin::Art::none && ! sgApprox) // round 170j: its own art (Themed)
        {
            artLayer = std::make_unique<skin::ArtLayer>();
            addAndMakeVisible (*artLayer);
            artLayer->setArt (skin::artForEffect (kind), [this] { return editorStyle() == skin::Style::themed; });
        }
        if (kind == EffectKind::ember || kind == EffectKind::kilnChannel) // round 165: the Classic voicing's VU shows the output level, as the reference's
            vuMode = 2;
        anim.onFrame = [this] { repaint(); };
        page = initialPage;
        if (kind == EffectKind::equo && initialPage == 0)
            page = 3; // bank 1, volume (FL opens EQUO on its first bank)
        if (kind == EffectKind::luxeVerb && initialPage == 0) // round tp172b: open on the engine in use
            if (const auto* fx = current())
                page = fx->params[(std::size_t) luxeVerbSpaceFirst] >= 0.5f ? 1 : 0;
        if (kind == EffectKind::maximus && stateBacked() && initialPage == 0)
            if (const auto* fx = current())
                page = maximusfx::selectedBand (fx->state); // FL reopens Maximus on the band selected when it was saved
        engine.addChangeListener (this);
        const auto& l = activeLayout();
        for (const auto& item : l.items) // live meters and graphs (mixing suite, LYNX Tune's pitch, round 108's dynamics): 30 Hz
            if (item.type == Item::display && item.display != nullptr
                && (std::strcmp (item.display, "grmeter") == 0 || std::strcmp (item.display, "grleds") == 0 || std::strcmp (item.display, "vumeter") == 0 || std::strcmp (item.display, "iometer") == 0 || std::strcmp (item.display, "outmeter") == 0 || std::strcmp (item.display, "limitpill") == 0 || std::strcmp (item.display, "gcmeter") == 0
                    || std::strcmp (item.display, "diptychlines") == 0 || std::strcmp (item.display, "compander") == 0 // (round 190vk)
                    || std::strcmp (item.display, "pitchgraph") == 0 || std::strcmp (item.display, "panpos") == 0 || std::strcmp (item.display, "hwping") == 0
                    || std::strcmp (item.display, "pitchtrace") == 0 || std::strcmp (item.display, "pitchring") == 0 || std::strcmp (item.display, "tssenvelope") == 0
                    || std::strcmp (item.display, "pitchin") == 0 // (round 190oa, DP-81: Pitcher's input / output pitch)
                    || dynui::isLive (item.display) || designui::isLive (item.display)))
            {
                liveDisplays = true;
                break;
            }
        for (const auto& item : l.items) // round 170c: a level meter well shows the slot's live input / output peaks
            if (item.type == Item::display && item.display != nullptr && levelDisplay (item.display))
                levelMeter = true;
        for (const auto& item : l.items) // round 190jd: FL's scrolling Limiter display / Maximus Monitor (the same levels)
            if (item.type == Item::display && monitorDisplay (item.display))
                monitorShown = levelMeter = true;
        levelTrail.fill ({ -60.0f, -60.0f });
        if (levelMeter && ! node.locate)
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->levelWanted.size())
                times->levelWanted[levelKey()].fetch_add (1, std::memory_order_relaxed);
        if ((kind == EffectKind::vocoder || kind == EffectKind::fruityMultiband || kind == EffectKind::maximus) && ! node.locate) // round 190ld (DP-32) / 190mf (DP-29) / 190oa (DP-27): live band levels
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->metersWanted.size())
                times->metersWanted[levelKey()].fetch_add (1, std::memory_order_relaxed);
        if (! node.locate && track >= 0) // round 190ts: the slot stays awake while stopped (its live displays move)
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->editorsOpen.size())
                times->editorsOpen[levelKey()].fetch_add (1, std::memory_order_relaxed);
        if (! node.locate)
            startTimerHz (30); // live displays, and the controls following their automation (cheap while nothing moves)
        else if (liveDisplays || kind == EffectKind::grossBeat) // (round 190ih: Gross Beat's locator, in a Patcher too)
            startTimerHz (30);
        if (kind == EffectKind::grossBeat) // (round 190mf: FL's Ctrl+A / Ctrl+D / Ctrl+I / Del on the envelope's points)
            setWantsKeyboardFocus (true);
        // round 170k2: never narrower than its header needs to show the whole name (the body keeps its scale)
        setSize (juce::jmax ((int) std::ceil ((float) l.width * initialScale), minimumWidth()),
                 (int) std::ceil ((float) l.height * initialScale + headerHeight + footerHeight()));
    }

    bool keyPressed (const juce::KeyPress& k) override { return kind == EffectKind::grossBeat && gbKey (k); } // (round 190mf)

    ~NativeEffectEditor() override
    {
        stopTimer();
        if (! node.locate && track >= 0) // (round 190ts)
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->editorsOpen.size())
                times->editorsOpen[levelKey()].fetch_sub (1, std::memory_order_relaxed);
        if (levelMeter && ! node.locate)
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->levelWanted.size())
                times->levelWanted[levelKey()].fetch_sub (1, std::memory_order_relaxed);
        if ((kind == EffectKind::vocoder || kind == EffectKind::fruityMultiband || kind == EffectKind::maximus) && ! node.locate)
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->metersWanted.size())
                times->metersWanted[levelKey()].fetch_sub (1, std::memory_order_relaxed);
        engine.removeChangeListener (this);
        gbCloseTool(); // (round 190mf: a Gross Beat envelope tool window works on this editor)
        ui::hideValueTip();
    }

    // the design size (for the window's aspect ratio)
    juce::Point<int> designSize() const { return { activeLayout().width, activeLayout().height }; }
    // round 190in (design190ia FW-8, owner rule "names stay"): an editor that follows an FL plugin is titled with FL's
    // name ("Fruity Delay 3", not LYNX's "Delay"; "Fruity Stereo Shaper", not "Utility"); LYNX's own engines keep theirs
    juce::String headerName() const
    {
        if (layout == &plugui::soundgoodizerLayout())
            return "Soundgoodizer";
        if (layout != nullptr && layout->fl != nullptr && *layout->fl != 0)
            return utf8 (layout->fl);
        // a LYNX engine standing in for an FL plugin of an imported project (Fruity Limiter → LYNX's Limiter engine,
        // Fruity Stereo Shaper → Utility...): the FL plugin's name, as FL shows it
        if (const auto* fx = stored(); fx != nullptr && fx->kind != EffectKind::plugin && ! fx->flOrigin.plugin.empty())
            return utf8 (fx->flOrigin.plugin.c_str());
        return utf8 (effectInfo (kind).name);
    }

    // round 170k2: the narrowest window whose header still shows the plugin's whole name (the bar at its narrowest)
    int minimumWidth() const
    {
        // round 190in (FW-9): the fixed slot grid takes the same room at any width of its kind (compact below 520 px)
        const auto need = skin::titleMinWidth (headerName(), headerHeight);
        const auto fixed = [] (float w) { return w - pluginheader::headerSlots ({ 0.0f, 0.0f, w, headerHeight }, w).title.getWidth(); };
        const auto compact = need + fixed (pluginheader::compactBelow - 1.0f);
        return juce::roundToInt (std::ceil (compact < pluginheader::compactBelow ? compact
                                                                                 : juce::jmax (pluginheader::compactBelow, need + fixed (pluginheader::compactBelow + 400.0f))));
    }

    // The slot as shown: while the song plays, its automated parameters at their automation's value (issue #11 comment 4:
    // Parametric EQ 2's handles, Fruity Filter's knobs... move with the automation, as in FL). Edits always go through
    // setParams, so they change the Song's values.
    const EffectSlot* current() const
    {
        const auto* fx = stored();
        return node.locate ? fx : shownSlot.get (engine.getAutomationDisplay(), fx, track, slot, juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown());
    }

    // the slot in the Song (or the Patcher node)
    const EffectSlot* stored() const
    {
        if (node.locate)
        {
            const auto* fx = cowRead ([&] { return node.locate (const_cast<Song&> (engine.getSong())); });
            return fx != nullptr && (layout == nullptr || fx->kind == kind) ? fx : nullptr;
        }
        const auto& mixer = engine.getSong().mixer;

        if (track < 0 || track >= (int) mixer.size() || slot < 0 || slot >= (int) mixer[(std::size_t) track].effects.size())
            return nullptr;

        const auto& fx = mixer[(std::size_t) track].effects[(std::size_t) slot];
        return layout == nullptr || fx.kind == kind ? &fx : nullptr;
    }

    // --- geometry ----------------------------------------------------------------------------------

    const plugui::Layout& activeLayout() const
    {
        static const plugui::Layout empty { "", 360, 120, {} };
        return layout != nullptr ? *layout : empty;
    }

    float scale() const
    {
        const auto& l = activeLayout();
        return juce::jmax (0.25f, juce::jmin ((float) getWidth() / (float) l.width, ((float) getHeight() - headerHeight - footerHeight()) / (float) l.height));
    }

    // LYNX's own engines show a one-line description of the control under the mouse at the bottom (the reference
    // reverbs' description line, round 129)
    bool hasHelpLine() const
    {
        return layout != nullptr && layout != &plugui::soundgoodizerLayout()
               && (std::find (plugui::ownLayoutKinds().begin(), plugui::ownLayoutKinds().end(), kind) != plugui::ownLayoutKinds().end()
                   || kind == EffectKind::lynxTune); // round 135: LYNX Tune's panel too
    }
    float footerHeight() const { return hasHelpLine() ? 20.0f : 0.0f; }

    void paintHelpLine (juce::Graphics& g)
    {
        using namespace theme;
        const auto area = juce::Rectangle<float> (0.0f, (float) getHeight() - footerHeight(), (float) getWidth(), footerHeight());
        g.setColour (colour::bg0.withAlpha (0.55f));
        g.fillRect (area);
        juce::String text;
        if (hoverItem >= 0 && hoverItem < (int) activeLayout().items.size())
        {
            const auto& item = activeLayout().items[(std::size_t) hoverItem];
            if (const auto p = paramOf (item); p >= 0)
            {
                // round 190rb: plugui::paramName, not effectInfo().params[p]: a state-backed control (Maximus' bands, the
                // band tables...) and a hidden parameter with a control have indices past the plain parameters, and
                // reading the vector there crashed the editor's paint (crash report ef495e29, 0.1.31)
                const auto* name = plugui::paramName (kind, p);
                const auto what = pluginheader::describe (kind, name);
                text = (item.label != nullptr && *item.label != 0 ? tr (item.label) : utf8 (name))
                       + (what.isNotEmpty() ? juce::String::fromUTF8 (" \xe2\x80\x94 ") + what : juce::String());
            }
        }
        // round 135: nothing under the mouse -> what the current mode is (the reference's summary of the algorithm)
        if (text.isEmpty())
            if (const auto* fx = current())
                text = pluginheader::modeLine (kind, fx->params, engine.getSong().bpm);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::small));
        lynx::textcache::drawFittedText (g, text, area.reduced (10.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    }

    // round 135: the MIX caption of a LYNX engine toggles the mix lock (the reference reverbs: click the MIX label)
    bool isMixItem (const LayoutItem& item) const
    {
        const auto p = paramOf (item);
        return (item.type == Item::knob || (item.type == Item::vslider && ! hasStyle (item, plugui::captionLeft))) && p >= 0 && hasHelpLine()
               && item.label != nullptr && ! hasStyle (item, plugui::noCaption) && juce::String (plugui::paramName (kind, p)) == "Mix";
    }
    juce::Rectangle<float> captionArea (const LayoutItem& item) const
    {
        const auto r = rectOf (item);
        const auto s = scale();
        if (item.type == Item::vslider)
            return r.withTop (r.getBottom() - 13.0f * s);
        if (hasStyle (item, plugui::captionAbove))
            return r.withHeight (14.0f * s);
        const auto circle = knobCircle (item);
        return r.withTop (circle.getBottom()).withHeight (13.0f * s);
    }

    juce::Rectangle<float> rectOf (const LayoutItem& item) const
    {
        const auto s = scale();
        return { item.x * s, headerHeight + item.y * s, item.w * s, item.h * s };
    }

    // round tp172c: the art drawn now — Ridge Strip's 4K voicing has its own (dark) console look
    skin::Art artNow() const
    {
        const auto art = skin::artForEffect (kind);
        if (art == skin::Art::luxe) // round tp172b4: the Space page has the Pro-R role's own look
            return page == 1 ? skin::Art::luxeSpace : art;
        if (art != skin::Art::ridge) return art;
        const auto* fx = current();
        if (fx == nullptr) return art;
        const auto on = [&] (const char* name) {
            const auto i = plugui::paramIndex (kind, name);
            return i >= 0 && i < (int) fx->params.size() && fx->params[(std::size_t) i] >= 0.5f;
        };
        return on ("4K voicing") && ! on ("Modern voicing") && ! on ("Vocal strip") ? skin::Art::ridge4k : art;
    }

    bool visible (const LayoutItem& item) const
    {
        if (paintShownSet) // (round 190zy-A: inside paint(), read once for all its items)
        {
            const auto& items = activeLayout().items;
            if (const auto k = &item - items.data(); k >= 0 && k < (std::ptrdiff_t) paintShown.size() && &items[(std::size_t) k] == &item)
                return paintShown[(std::size_t) k] != 0;
        }
        const auto* fx = current();
        return fx != nullptr && plugui::isShown (kind, item, page, fx->params, &fx->state.vec());
    }

    // the destination-insert menus: Fruity Send's "Send to", the Transporter's loop send (round 167n)
    bool isSendTarget (int p) const
    {
        return (kind == EffectKind::fruitySend && p == 3) || (kind == EffectKind::flTransporter && p == transporter::sendParam);
    }

    // wide option menus of LYNX's own panels get step arrows at both ends (round 114)
    bool hasStepArrows (const LayoutItem& item) const
    {
        return item.type == Item::menu && item.w >= 110.0f && ! hasStyle (item, plugui::plainMenu) && kind != EffectKind::parametricEq && kind != EffectKind::fruitySend && kind != EffectKind::hardwareInsert
               && kind != EffectKind::flTransporter
               && std::find (plugui::ownLayoutKinds().begin(), plugui::ownLayoutKinds().end(), kind) != plugui::ownLayoutKinds().end();
    }

    // the knob's circle inside its cell (the caption takes the rest)
    juce::Rectangle<float> knobCircle (const LayoutItem& item) const
    {
        auto r = rectOf (item);
        const auto s = scale();
        if (hasStyle (item, plugui::valueAbove))
            r.removeFromTop (16.0f * s);
        if (hasStyle (item, plugui::captionAbove))
        {
            r.removeFromTop (14.0f * s);
            r.removeFromBottom (13.0f * s);
        }
        else if (! hasStyle (item, plugui::noCaption))
            r.removeFromBottom ((hasStyle (item, plugui::showValue) || hasStyle (item, plugui::hoverValue) ? 26.0f : 14.0f) * s);
        const auto d = juce::jmin (r.getWidth(), r.getHeight());
        return r.withSizeKeepingCentre (d, d).withY (r.getY());
    }

    // round 190ox: drag-to-assign finds the knob under the pointer
    std::optional<AutomationTarget> modTargetAt (juce::Point<int> local) override
    {
        const auto index = itemAt (local.toFloat());
        if (index < 0)
            return std::nullopt;
        const auto& item = activeLayout().items[(std::size_t) index];
        if (item.type != Item::knob && item.type != Item::vslider && item.type != Item::hslider)
            return std::nullopt;
        return specFor (item).target;
    }

    int itemAt (juce::Point<float> p) const
    {
        const auto& items = activeLayout().items;

        for (int i = (int) items.size(); --i >= 0;)
        {
            const auto& item = items[(std::size_t) i];
            if (! visible (item) || item.type == Item::section || item.type == Item::label)
                continue;
            if (item.type == Item::display && rectOf (item).contains (p)
                && (plugui::displayTakesMouse (item.display) // round 168x: the list lives in PluginLayout (Maximus' curve added)
                    || isBars (item) || isRhythmEdit (item) || isRhythmPatterns (item)
                    || isGbAny (item) // round 168m: Gross Beat's editor parts
                    || (kind == EffectKind::grossBeat && isGbItem (item, "gbjog") && gbState().options[7] != 0) // (round 190oa: the scratch dial)
                    || (limiterViewItem (item) && (limiterViewPartAt (item, p) >= 0 || limiterGraphShown())))) // round 190jd: the Limiter's view switch (190ld: and its graph, click = pause)
                return i;
            if (item.type == Item::display || (item.param == nullptr && ! hasStyle (item, plugui::pageTabs)))
                continue;
            if (rectOf (item).contains (p))
                return i;
        }
        return -1;
    }

    int paramOf (const LayoutItem& item) const { return item.param != nullptr ? plugui::paramIndex (kind, item.param) : -1; }

    // --- values --------------------------------------------------------------------------------------

    // Controls stored in the slot's state (core/StateParams.h: Maximus' bands, Delay Bank's banks, band tables...)
    // edit those bytes instead of EffectSlot::params
    // the header's undo / A-B / preset bar (round 129): every editor whose setting is its parameters
    // (round 190zj: Distructor keeps its bar: its module controls live in the state, which the bar's undo and A / B keep too)
    bool usesBar() const
    {
        return ! node.locate && (! stateBacked() || kind == EffectKind::distructor) && layout != &plugui::soundgoodizerLayout() && layout != nullptr;
    }

    // an edit of this editor's slot (a mixer slot or a Patcher node's)
    void editSlot (std::function<void (EffectSlot&)> change)
    {
        if (node.locate)
        {
            engine.editSong ([l = node.locate, change = std::move (change)] (Song& song) {
                if (auto* fx = l (song))
                    change (*fx);
            });
            return;
        }
        engine.editSong ([t = track, sl = slot, change = std::move (change)] (Song& song) {
            if (t >= 0 && t < (int) song.mixer.size() && sl >= 0 && sl < (int) song.mixer[(std::size_t) t].effects.size())
                change (song.mixer[(std::size_t) t].effects[(std::size_t) sl]);
        });
    }

    bool stateBacked() const { return plugui::usesStateParams (kind) && layout != &plugui::soundgoodizerLayout(); }
    bool isStateParam (int param) const { return stateBacked() && plugui::stateIndex (kind, param) >= 0; }
    const stateparams::Table& stateTable() const { return *stateparams::tableFor (kind); }

    float valueOf (int param) const
    {
        const auto* fx = current();
        if (isStateParam (param))
            return fx != nullptr ? plugui::stateValue01 (kind, param, fx->state) : 0.0f;
        if (fx != nullptr && kind == EffectKind::utility && (param == utilstage::width || param == utilstage::bassHz)) // round 190yz
            return utilstage::knobOf (fx->params[(std::size_t) param], utilityDefault (param));
        return fx != nullptr && param >= 0 && param < maxEffectParams ? fx->params[(std::size_t) param] : 0.0f;
    }

    // round 190yz: the knob position of Live Utility's controls at their defaults (100 %, 120 Hz; off)
    static float utilityDefault (int param)
    {
        return param == utilstage::width ? utilstage::widthDefaultKnob : param == utilstage::bassHz ? utilstage::bassDefaultKnob() : 0.0f;
    }

    // round 190kl (issue #197): the Peak Controller's LYNX extra LFO shape shown on FL's Shape menu (0 = FL's shape)
    int peakExtraShape (int param, const EffectSlot& fx) const
    {
        if (kind != EffectKind::peakController || param != plugui::paramIndex (kind, "LFO shape"))
            return 0;
        return peakshapes::idOf (fx.params[(std::size_t) peakshapes::extraShapeParam]);
    }

    // Round 193d: what the user sets with a switch, a list, a step or a slot button is the last tweaked parameter, as a
    // dragged knob's is (a preset, undo and A / B store the whole slot: they report nothing)
    void reportMoved (int param) const
    {
        // (named parameters only: automation doesn't move the hidden ones, RackRenderer's planSlot, so a recorded one would play nothing)
        if (param >= 0 && param < (int) effectInfo (kind).params.size() && ! isStateParam (param) && ! node.locate && current() != nullptr)
            ui::reportTweak (AutomationTarget { AutomationTargetKind::effectParam, track, slot, param });
    }
    void setValue (int param, float value)
    {
        storeValue (param, value);
        reportMoved (param);
    }
    void storeValue (int param, float value)
    {
        if (isStateParam (param))
        {
            const auto* fx = current();
            if (fx == nullptr)
                return;
            const auto s = plugui::stateIndex (kind, param);
            const auto raw = plugui::stateRaw (kind, param, value);
            if (stateTable().get (fx->state, s) == raw)
                return;
            auto bytes = stateTable().with (fx->state, s, raw);
            if (bytes == fx->state.vec())
                return; // (round 190zj: a control this state cannot take, e.g. a Distructor module that is not there)
            if (usesBar())
                bar.willEdit();
            editSlot ([bytes = std::move (bytes)] (EffectSlot& target) { target.state = bytes; });
            return;
        }
        if (current() == nullptr || param < 0 || param >= maxEffectParams)
            return;
        if (kind == EffectKind::echoform) // round 135w: Filter link moves the low and high cut together
            if (const auto edits = echosuite::echoform::linkedEdit (current()->params, param, value); edits.size() > 1)
            {
                storeParams (edits);
                return;
            }
        if (kind == EffectKind::glowLeveler) // round 165x: AUTO MAKEUP's reference point and its make-up kept when off
            if (const auto edits = mixsuite::glow::linkedEdit (current()->params, param, value); edits.size() > 1)
            {
                storeParams (edits);
                return;
            }
        if (kind == EffectKind::ridgeStrip) // round 190le: the 32C voicing and the console voicings exclude each other
            if (const auto edits = mixsuite::ridge::linkedEdit (current()->params, param, value); edits.size() > 1)
            {
                storeParams (edits);
                return;
            }
        if (kind == EffectKind::ember) // round 165: the Classic voicing's Auto moves Output with Drive
            if (const auto edits = mixsuite::ember::linkedEdit (current()->params, param, value); edits.size() > 1)
            {
                storeParams (edits);
                return;
            }
        if (kind == EffectKind::peakController && current()->params[(std::size_t) peakshapes::extraShapeParam] != 0.0f
            && param == plugui::paramIndex (kind, "LFO shape")) // round 190kl: stepping FL's Shape leaves LYNX's extra shape
        {
            storeParams ({ { param, value }, { peakshapes::extraShapeParam, 0.0f } });
            return;
        }
        if (layout == &plugui::eqThreeLayout()) // round 190zj: Live's EQ Three face (its kill keys and slope move other controls)
        {
            storeParams (dyn::prism::eqThreeEdit (current()->params, param, juce::jlimit (0.0f, 1.0f, value)));
            if (param == dyn::prism::eqThreeFace && value < 0.5f && track >= 0 && node.locate == nullptr)
                NativeEffectWindows::switchEmberEditor (engine, track, slot, false); // (Prism's own page)
            return;
        }
        if (usesBar())
            bar.willEdit();
        if (kind == EffectKind::utility && (param == utilstage::width || param == utilstage::bassHz)) // round 190yz: 1 + the knob
        {
            editSlot ([param, v = utilstage::storedOf (value)] (EffectSlot& target) { target.params[(std::size_t) param] = v; });
            return;
        }
        editSlot ([param, v = juce::jlimit (0.0f, 1.0f, value)] (EffectSlot& target) { target.params[(std::size_t) param] = v; });
        // round tp172d: "Advanced" (the Voicing off) swaps this Classic panel for Ember's multiband page
        if (kind == EffectKind::ember && param == (int) mixsuite::ember::voicing && value < 0.5f && track >= 0 && node.locate == nullptr)
            NativeEffectWindows::switchEmberEditor (engine, track, slot, false);
    }

    // Round 190ye (ledger C-nativeEditorKit 2067f5): a knob's read-out in its column. Whole when it fits (never squeezed:
    // issue #379); else its short form, without the part in brackets ("1/8 dot. (375 ms)" -> "1/8 dot."). The hint bar keeps the
    // whole value.
    static juce::String shortReadout (const juce::String& full, const juce::Font& f, float width)
    {
        if (lynx::textcache::stringWidth (f, full) <= width || ! full.contains (" ("))
            return full;
        return full.upToFirstOccurrenceOf (" (", false, false).trimEnd();
    }

    juce::String valueText (int param, float value) const
    {
        const auto* fx = current();
        if (fx == nullptr || param < 0)
            return {};
        if (isStateParam (param))
            return utf8 (stateTable().text (fx->state, plugui::stateIndex (kind, param), plugui::stateRaw (kind, param, value)).c_str());
        if (isSendTarget (param))
            return flbasic::sendTrack (value) > 0 ? insertName (flbasic::sendTrack (value)) : tr ("None");
        if (kind == EffectKind::hardwareInsert && (param == hwinsert::output || param == hwinsert::input))
            return hwChannelText (param == hwinsert::output, fx->params);
        return utf8 (formatEffectParam (kind, param, value, engine.getSong().bpm, fx->params).c_str());
    }

    // the hardware insert's output / input as the device names it ("Out 3 - Out 4", "In 2"; "None")
    juce::String hwChannelText (bool out, const EffectParams& p) const
    {
        const auto channel = hwinsert::channelOf (p[out ? hwinsert::output : hwinsert::input]);
        if (channel < 0)
            return tr ("None");
        if (out)
        {
            const auto mode = hwinsert::outputModeOf (p);
            const auto names = engine.getOutputChannelNames();
            auto text = lynx::utf8text::toJuce (outputTargetName (channel, mode, names, false));
            return text.replace ("(mono)", tr ("(mono)")).replace ("(missing)", tr ("(missing)"));
        }
        const auto stereo = p[hwinsert::inputStereo] >= 0.5f;
        const auto names = engine.getInputChannelNames();
        return lynx::utf8text::toJuce (inputSourceName (channel, stereo, names));
    }

    // the hardware insert's channel menus: the device's pairs, then every channel alone (as the mixer lists them)
    void showHwChannelMenu (bool out, juce::Rectangle<float> r)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        juce::PopupMenu menu;
        const auto chosen = hwinsert::channelOf (fx->params[out ? hwinsert::output : hwinsert::input]);
        const auto apply = [this] (std::vector<std::pair<int, float>> changes) {
            setParams (changes);
            engine.openHardwareInsertIo(); // (the device opens the channels: no trip to Audio settings)
        };
        if (out)
        {
            const auto mono = fx->params[hwinsert::outputMono] >= 0.5f;
            menu.addItem (tr ("None"), true, chosen < 0, [apply] { apply ({ { hwinsert::output, 0.0f } }); });
            const auto names = engine.getOutputChannelNames();
            if (names.empty())
                menu.addItem (tr ("No audio device is open"), false, false, [] {});
            for (const auto& t : outputTargets (names))
            {
                const auto isMono = t.mode != OutputMode::stereo;
                const auto busy = t.channel < 2 && engine.getSong().mixer[0].outputChannel == outputDefault; // the Master's own pair
                auto name = lynx::utf8text::toJuce (t.name) + (isMono ? " " + tr ("(mono)") : juce::String());
                if (busy)
                    name += "  " + tr ("(the Master plays here)");
                menu.addItem (name, true, chosen == t.channel && mono == isMono,
                              [apply, t, isMono] { apply ({ { hwinsert::output, hwinsert::channelValue (t.channel) }, { hwinsert::outputMono, isMono ? 1.0f : 0.0f } }); });
            }
        }
        else
        {
            const auto stereo = fx->params[hwinsert::inputStereo] >= 0.5f;
            menu.addItem (tr ("None"), true, chosen < 0, [apply] { apply ({ { hwinsert::input, 0.0f } }); });
            const auto names = engine.getInputChannelNames();
            if (names.empty())
                menu.addItem (tr ("Open the audio input"), true, false, [this] {
                    if (const auto result = engine.openAudioInput(); result.issue != AudioEngine::InputIssue::none)
                        ui::flashValueTip (*this, getLocalBounds().withHeight (40), tr ("No audio input could be opened (Options > Audio settings)"));
                    repaint();
                });
            for (const auto& source : inputSources (names))
                menu.addItem (lynx::utf8text::toJuce (source.name), true, chosen == source.channel && stereo == source.stereo,
                              [apply, source] { apply ({ { hwinsert::input, hwinsert::channelValue (source.channel) }, { hwinsert::inputStereo, source.stereo ? 1.0f : 0.0f } }); });
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
    }

    // an insert's name as the mixer shows it
    juce::String insertName (int t) const
    {
        const auto& mixer = engine.getSong().mixer;
        const auto name = t > 0 && t < (int) mixer.size() ? lynx::utf8text::toJuce (mixer[(std::size_t) t].name) : juce::String();
        return name.isNotEmpty() ? name : tr ("Insert {0}", { juce::String (t) });
    }

    juce::String trackName() const
    {
        if (node.locate)
            return node.name;
        const auto& mixer = engine.getSong().mixer;
        if (track == 0)
            return tr ("Master");
        const auto name = track < (int) mixer.size() ? lynx::utf8text::toJuce (mixer[(std::size_t) track].name) : juce::String();
        return name.isNotEmpty() ? name : tr ("Insert {0}", { juce::String (track) });
    }

    ui::ValueSpec specFor (const LayoutItem& item) const
    {
        ui::ValueSpec spec;
        const auto param = paramOf (item);
        const auto& info = effectInfo (kind);

        if (isStateParam (param))
        {
            // not automatable (the values live in the state): drag, wheel, reset and type-in only
            const auto& p = stateTable().params[(std::size_t) plugui::stateIndex (kind, param)];
            spec.name = trackName() + " - " + utf8 (info.name) + " - " + utf8 (p.name.c_str());
            spec.defaultValue = p.maximum > p.minimum ? (double) (p.defaultValue - p.minimum) / (double) (p.maximum - p.minimum) : 0.0;
            spec.pixelsForRange = item.type == Item::hslider ? juce::jmax (60.0, (double) rectOf (item).getWidth())
                                  : item.type == Item::vslider ? juce::jmax (60.0, (double) rectOf (item).getHeight())
                                                               : 180.0;
            if (item.steps > 0)
                spec.interval = 1.0 / item.steps;
            else if (p.maximum - p.minimum <= 16)
                spec.interval = 1.0 / juce::jmax (1, p.maximum - p.minimum);
            spec.toText = [this, param] (double v) { return valueText (param, (float) v); };
            spec.fromText = ui::inverseOf (spec.toText, 0.0, 1.0);
            return spec;
        }

        if (kind == EffectKind::utility && param >= (int) info.params.size()) // round 190yz: Live Utility's controls (hidden)
            if (const auto* hidden = hiddenEffectParamName (kind, param))
            {
                spec.name = trackName() + " - " + utf8 (info.name) + " - " + utf8 (hidden);
                spec.defaultValue = utilityDefault (param);
                spec.pixelsForRange = 180.0;
                if (param < utilstage::width)
                    spec.interval = 1.0;
                spec.toText = [this, param] (double v) { return valueText (param, (float) v); };
                spec.fromText = ui::inverseOf (spec.toText, 0.0, 1.0);
                return spec;
            }
        if (param < 0 || param >= (int) info.params.size())
            return spec;

        spec.name = trackName() + " - " + utf8 (info.name) + " - " + utf8 (info.params[(std::size_t) param].name);
        spec.defaultValue = info.params[(std::size_t) param].defaultValue;
        spec.pixelsForRange = item.type == Item::hslider ? juce::jmax (60.0, (double) rectOf (item).getWidth())
                              : item.type == Item::vslider ? juce::jmax (60.0, (double) rectOf (item).getHeight())
                                                           : 180.0;
        if (item.steps > 0)
            spec.interval = 1.0 / item.steps;
        spec.toText = [this, param] (double v) { return valueText (param, (float) v); };
        spec.fromText = ui::inverseOf (spec.toText, 0.0, 1.0);
        if (! node.locate)
            spec.target = AutomationTarget { AutomationTargetKind::effectParam, track, slot, param };
        return spec;
    }

    // --- painting ------------------------------------------------------------------------------------

    // this editor's style (round 126: one per plugin, alternating; Settings may force one)
    int styleKey() const { return skin::styleKey (kind, layout == &plugui::soundgoodizerLayout()); }
    skin::Style editorStyle() const { return skin::styleFor (kind, layout == &plugui::soundgoodizerLayout()); }

    // round 170j: the art's moving part (Nebula's twinkling stars) lives in the free strip right of the last menu
    juce::Rectangle<float> artStage() const
    {
        const LayoutItem* last = nullptr;
        for (const auto& item : activeLayout().items)
            if (item.type == Item::menu && (last == nullptr || item.y >= last->y))
                last = &item;
        if (last == nullptr)
            return {};
        const auto r = rectOf (*last);
        return { r.getRight() + 16.0f, r.getY() - 4.0f, juce::jmax (0.0f, (float) getWidth() - r.getRight() - 28.0f), r.getHeight() + 8.0f };
    }

    void resized() override
    {
        if (artLayer == nullptr)
            return;
        artLayer->setBounds (getLocalBounds());
        artLayer->setStage (artStage());
        artLayer->toFront (false);
    }

    void paint (juce::Graphics& g) override
    {
        const PaintCount counted (kind == EffectKind::grossBeat, g);
        ++paintSerial; // (round 190zy-A: roomyCaption reads which items show once per paint)
        using namespace theme;
        const skin::StyleScope styleScope (editorStyle(), artNow());
        accent = editorStyle() == skin::Style::themed ? skin::artAccent (artNow()) : familyAccent.get();
        const auto* fx = current();
        // round 190zy-A: which items show, read once for this paint (visible() was asked per item, per neighbour of a
        // caption and per section ordinal: O(items²) condition look-ups a paint)
        const ShownForPaint shownForPaint (*this, fx);
        // round 190zy-A: the canvas and the sections from the base picture (paintBase), else drawn as before
        const auto based = fx != nullptr && paintBase (g, *fx);
        if (! based && probeItem < 0) // (round 191t: a probe paints its one item alone)
            skin::canvas (g, getLocalBounds().toFloat(), accent);

        if (fx == nullptr)
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::body));
            g.drawText (tr ("The effect was removed from this slot."), getLocalBounds(), juce::Justification::centred);
            return;
        }

        // round 190ih: Gross Beat's live parts (the locator, the playing cells) repaint small areas 30 times a second
        // while the song plays: only the items they touch are drawn then (its 72 slot thumbnails are not cheap)
        const auto cull = artLayer != nullptr || kind == EffectKind::grossBeat;
        if (! based && probeItem < 0 && (! cull || g.clipRegionIntersects (headerArea().getSmallestIntegerContainer()))) // (round 190zy-A: else in the base)
            paintHeader (g, *fx);

        const auto& items = activeLayout().items;
        const juce::ScopedValueSetter<bool> wellsSkipped (wellsInBase, based); // (paintDisplay leaves the base's wells out)
        for (int i = 0; i < (int) items.size(); ++i)
            if ((probeItem < 0 || i == probeItem) && visible (items[(std::size_t) i]) && ! (based && items[(std::size_t) i].type == Item::section && inBase (i, *fx))
                && (! cull || g.clipRegionIntersects (rectOf (items[(std::size_t) i]).expanded (40.0f, 24.0f).getSmallestIntegerContainer())))
            {
                // round 170j: a partial repaint of the art draws only what it touches; round 170c: a control another mode bypasses is drawn dimmed
                const auto idle = plugui::isIdle (kind, items[(std::size_t) i], fx->params);
                if (idle) g.beginTransparencyLayer (0.35f);
                skin::setOnDarkFill (onDarkFill (i)); // round tp172d
                paintItem (g, items[(std::size_t) i], i, *fx);
                skin::setOnDarkFill (false);
                if (idle) g.endTransparencyLayer();
            }
        if (probeItem < 0 && hasHelpLine())
            paintHelpLine (g);
    }

    // --- round 190zy-A: the paint's shown items and the static base picture ------------------------------------------
    struct ShownForPaint
    {
        ShownForPaint (NativeEffectEditor& e, const EffectSlot* fx) : editor (e), was (e.paintShownSet)
        {
            const auto& items = e.activeLayout().items;
            e.paintShown.assign (items.size(), 0);
            if (fx != nullptr)
                for (std::size_t k = 0; k < items.size(); ++k)
                    e.paintShown[k] = plugui::isShown (e.kind, items[k], e.page, fx->params, &fx->state.vec()) ? 1 : 0;
            e.paintShownSet = true;
        }
        ~ShownForPaint() { editor.paintShownSet = was; } // (a paint inside a paint: the base check)
        NativeEffectEditor& editor;
        const bool was;
    };
    std::vector<char> paintShown;
    bool paintShownSet = false;
    skin::EditorCacheUse editorCacheUse; // (round 190zy-A: the skin's pictures emptied a while after the last editor closes)

public:
    // Round 190zy-A: the editor's static base: the canvas, the header, the shown sections with their titles and the
    // displays' wells, drawn as paint() draws them, kept in a picture (drawn at the editor's place in its window) and copied
    // in at each paint (the sections' glass alone was up to half of a themed editor's paint). Made again when the size,
    // style, accent, page, language, palette, the shown sections / displays or the header's own pixels change (at the 2nd
    // paint with the same key: a first frame and a resize drag are drawn straight). The picture moves the sections and
    // wells ahead of the controls listed before them, so it is used only after a whole paint with it gave the same pixels
    // as one without it (samePaints, once per layout key); at the display's scale 1 (a copy, no resampling), not on macOS
    // (CoreGraphics, as the Pro editors' paint shortcuts). baseCache = false: drawn as before (--editorshots' base check).
    // (Linux only: on Windows JUCE 8 makes a juce::Image a Direct2D bitmap AND a software copy, and the window paints
    // at the display's scale where the picture is not used anyway; CI's Windows build measured +12-16 MB private per
    // open editor on the integrated head: round 190zy-A keeps the pictures off there and on macOS)
   #if JUCE_LINUX
    static inline bool baseCache = true;
   #else
    static inline bool baseCache = false;
   #endif
    bool usesBasePicture() const { return baseUsable && baseImage.isValid(); }
    bool runPendingBaseCheck() // (the harnesses: the check a window's loop runs between frames, without its other messages)
    {
        if (! baseCheckPending)
            return false;
        runDeferredBaseCheck();
        return true;
    }

private:
    juce::Image baseImage;
    std::vector<std::int64_t> baseKey, baseCandidate;
    bool baseUsable = false, headerBarInBase = false, wellsInBase = false;
    // The header is in the base too (it shows no live value; its hover, preset name, A / B and LED change only with a
    // gesture or an edit, which repaint it whole): its own pixels (its rows and 40 below, where its glows end), drawn alone,
    // are compared whenever a paint covers it; another picture of it is a new generation, and the base is made again
    juce::Image headerShot;
    std::uint64_t headerGen = 0;
    std::uint64_t headerGeneration (juce::Graphics& g, const EffectSlot& fx)
    {
        const auto rows = headerArea().withTrimmedBottom (-40.0f).getSmallestIntegerContainer().getIntersection (getLocalBounds());
        // (read when the paint reaches the header's own rows: whatever changes it repaints them; a live display's repaint
        // under the header, 30 times a second, does not pay for it)
        if (rows.isEmpty() || (headerShot.isValid() && ! g.getClipBounds().contains (headerArea().getSmallestIntegerContainer())))
            return headerGen;
        juce::Image shot (juce::Image::ARGB, rows.getWidth(), rows.getHeight(), true);
        {
            juce::Graphics hg (shot);
            paintHeader (hg, fx);
        }
        const auto same = [] (const juce::Image& a, const juce::Image& b) {
            if (! a.isValid() || ! b.isValid() || a.getBounds() != b.getBounds())
                return false;
            const juce::Image::BitmapData pa (a, juce::Image::BitmapData::readOnly), pb (b, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < pa.height; ++y)
                if (std::memcmp (pa.getLinePointer (y), pb.getLinePointer (y), (std::size_t) (pa.width * pa.pixelStride)) != 0)
                    return false;
            return true;
        };
        if (! same (shot, headerShot))
        {
            headerShot = shot;
            ++headerGen;
        }
        return headerGen;
    }

    bool paintBase (juce::Graphics& g, const EffectSlot& fx)
    {
        if (baseMode == 1 || probeItem >= 0 || ! baseCache || ! ui::paintCache() || getWidth() <= 0 || getHeight() <= 0 || g.getInternalContext().getPhysicalPixelScaleFactor() != 1.0f)
            return false;
        if (baseMode == 2) // (the base check's paint with the picture just made)
        {
            if (usesBasePicture())
                g.drawImageAt (baseImage, 0, 0);
            return usesBasePicture();
        }
        const auto& items = activeLayout().items;
        // (where this lies in its window: the base is drawn there, as the window's paint draws it)
        const auto off = baseOffset();
        if (off.x < 0 || off.y < 0 || off.x > getWidth() || off.y > getHeight())
            return false;
        auto key = baseLayoutKey (fx, off);
        if (key == baseCheckedKey && ! baseCheckedSame) // (the whole-paint check refused this layout: drawn as before)
            return false;
        // (a first paint with this layout is drawn straight: the header's picture is only read from the second on)
        const auto layoutSeen = baseCandidate.size() == key.size() + 1 && std::equal (key.begin(), key.begin() + 14, baseCandidate.begin())
                                && std::equal (key.begin() + 14, key.end(), baseCandidate.begin() + 15);
        key.insert (key.begin() + 14, layoutSeen || usesBasePicture() ? (std::int64_t) headerGeneration (g, fx) : (std::int64_t) -1);
        if (layoutSeen && baseCandidate[14] == -1)
            baseCandidate[14] = key[14];
        if (key != baseKey)
        {
            // (made at the second paint in a row with the same key: the first frame of an editor, and each frame of a
            // resize drag, is drawn straight, without the picture's extra work)
            if (key != baseCandidate)
            {
                baseCandidate = std::move (key);
                baseImage = {};
                baseUsable = false;
                return false;
            }
            baseKey = std::move (key);
            baseImage = {};
            // (round 190zy, lead: Gemini Doubler draws its fader's track past the fader's own rectangle, over a section's rim
            // in one state (every parameter at 0: 224 px up to 86 levels in the base check); the overlap rule cannot see the
            // track, so its editor keeps the straight paint)
            if (baseDroppedLayout != &activeLayout()) // (round 191t: the elements drawn in their turn, per layout)
            {
                baseDropped.assign (items.size(), 0);
                baseDroppedLayout = &activeLayout();
            }
            // (round 191t: no rule on controls that merely touch a section ahead of the check: RC-3's own rule never refused,
            // its diagnostics helper returns false, and the whole-paint check with the base check's five states finds no
            // difference there; Surround Panner's knobs touching their sections' rims by 2 px would cost two sections a paint)
            baseUsable = kind != EffectKind::geminiDoubler; // (and then the whole-paint check below)
            if (! baseUsable) // (remembered as refused: later paints of this layout skip the key's header picture)
            {
                baseCheckedKey = baseKey;
                baseCheckedKey.erase (baseCheckedKey.begin() + 14);
                baseCheckedSame = false;
            }
            if (baseUsable)
            {
                auto layoutKey = baseKey;
                layoutKey.erase (layoutKey.begin() + 14); // (the header's generation)
                if (layoutKey != baseCheckedKey)
                {
                    // RC-4 191x (perf): the one-time check of a new layout (the picture, the probe of the items' spills,
                    // the whole paint without and with the picture) runs off the frame, from the message loop just after
                    // it, as an idle job: this frame is drawn straight, as the first one was, and the frames after the
                    // check use the picture (the editor's second frame was its costliest: +8-27 % over RC-3 with 191t's
                    // probe in it)
                    baseImage = {};
                    baseUsable = false;
                    deferBaseCheck();
                }
                else
                {
                    makeBasePicture (off, fx);
                    if (! baseCheckedSame)
                    {
                        baseImage = {};
                        baseUsable = false;
                    }
                }
            }
        }
        if (! usesBasePicture())
            return false;
        g.drawImageAt (baseImage, 0, 0);
        return true;
    }
    // where the editor lies in its top-level window (the base picture is drawn there, as the window's paint draws it)
    juce::Point<int> baseOffset() const
    {
        const auto* top = getTopLevelComponent();
        return top != nullptr && top != this ? top->getLocalPoint (this, juce::Point<int>()) : juce::Point<int>();
    }
    // the base picture's key without the header's generation (paintBase inserts that at index 14): the size, style, accent,
    // page, language, palette, place in the window, the base elements with their idle state and which items show
    std::vector<std::int64_t> baseLayoutKey (const EffectSlot& fx, juce::Point<int> off) const
    {
        const auto& items = activeLayout().items;
        std::vector<std::int64_t> key { getWidth(), getHeight(), (std::int64_t) accent.getARGB(), (std::int64_t) editorStyle(), (std::int64_t) artNow(),
                                        fx.enabled ? 1 : 0, page, (std::int64_t) (std::intptr_t) &activeLayout(), (std::int64_t) theme::paletteStampNow(),
                                        skin::reducedEffects() ? 1 : 0, lynx::i18n::current().hashCode64(), ui::pictureLossCount(), off.x, off.y };
        for (int i = 0; i < (int) items.size(); ++i)
            if (baseElement (i, fx))
            {
                key.push_back (i);
                key.push_back (plugui::isIdle (kind, items[(std::size_t) i], fx.params) ? 1 : 0);
            }
        // (and which other items show: one that appears ahead of a section, e.g. Gemini's fader when its switch is off,
        // changes the order the base takes over, so the whole-paint check runs again)
        std::int64_t shownBits = 0;
        for (int i = 0; i < (int) items.size(); ++i)
        {
            shownBits = shownBits * 3 + (visible (items[(std::size_t) i]) ? 1 : 0);
            if ((i & 31) == 31)
            {
                key.push_back (shownBits);
                shownBits = 0;
            }
        }
        key.push_back (shownBits);
        return key;
    }
    // the base picture, drawn at the editor's place in its window, as on screen (gradients round by device coordinates)
    void makeBasePicture (juce::Point<int> off, const EffectSlot& fx)
    {
        const auto& items = activeLayout().items;
        juce::Image image (juce::Image::ARGB, off.x + getWidth(), off.y + getHeight(), true);
        {
            juce::Graphics ig (image);
            ig.setOrigin (off);
            skin::canvas (ig, getLocalBounds().toFloat(), accent);
            paintHeader (ig, fx); // (in paint()'s order: the header, then the items)
            for (int i = 0; i < (int) items.size(); ++i)
                if (inBase (i, fx))
                    paintBaseElement (ig, i, fx);
        }
        baseImage = off.isOrigin() ? image : image.getClippedImage ({ off.x, off.y, getWidth(), getHeight() });
    }
    // RC-4 191x: the check of a new layout, posted once to the message loop (it runs after the frame that found it)
    bool baseCheckPending = false, baseCheckPosted = false;
    void deferBaseCheck()
    {
        if (LYNX_BASE_DIAG_ON())
            std::fprintf (stderr, "BASE_DIAG native kind %d: check deferred (posted %d)\n", (int) kind, (int) baseCheckPosted);
        baseCheckPending = true;
        if (baseCheckPosted)
            return;
        baseCheckPosted = true;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<NativeEffectEditor> (this)] {
            if (safe != nullptr)
                safe->runDeferredBaseCheck();
        });
    }
    void runDeferredBaseCheck()
    {
        baseCheckPosted = false;
        if (! baseCheckPending)
        {
            if (LYNX_BASE_DIAG_ON())
                std::fprintf (stderr, "BASE_DIAG native kind %d: deferred check: nothing pending\n", (int) kind);
            return;
        }
        baseCheckPending = false;
        const auto* fxp = current();
        if (fxp == nullptr || baseKey.size() < 15 || ! baseCache || ! ui::paintCache() || getWidth() <= 0 || getHeight() <= 0)
        {
            if (LYNX_BASE_DIAG_ON())
                std::fprintf (stderr, "BASE_DIAG native kind %d: deferred check: no slot / key / cache / size\n", (int) kind);
            return;
        }
        const auto& fx = *fxp;
        // (in paint()'s scope: the style, the accent and the shown items, as the frame that asked for it had them)
        const skin::StyleScope styleScope (editorStyle(), artNow());
        accent = editorStyle() == skin::Style::themed ? skin::artAccent (artNow()) : familyAccent.get();
        const ShownForPaint shownForPaint (*this, fxp);
        const auto off = baseOffset();
        auto layoutKey = baseKey;
        layoutKey.erase (layoutKey.begin() + 14); // (the header's generation)
        // (what changed since that frame, e.g. a resize, a page or a parameter that shows or hides a section: its next
        // frames set the key up again; a layout already checked keeps its verdict)
        if (layoutKey != baseLayoutKey (fx, off) || layoutKey == baseCheckedKey)
        {
            if (LYNX_BASE_DIAG_ON())
            {
                const auto now = baseLayoutKey (fx, off);
                juce::String at;
                for (std::size_t i = 0; i < juce::jmin (now.size(), layoutKey.size()); ++i)
                    if (now[i] != layoutKey[i])
                        at << (int) i << ":" << juce::String ((juce::int64) layoutKey[i]) << "->" << juce::String ((juce::int64) now[i]) << " ";
                std::fprintf (stderr, "BASE_DIAG native kind %d: deferred check %s (sizes %d / %d; %s)\n", (int) kind,
                              layoutKey == baseCheckedKey ? "already checked" : "stale", (int) layoutKey.size(), (int) now.size(), at.toRawUTF8());
            }
            return;
        }
        baseCheckedKey = std::move (layoutKey);
        baseUsable = true;
        // The whole paint with the picture must be the paint without it (what paint() leaves to the items after
        // the header and a section, e.g. a font, is part of it): checked once per layout, size, style and set of
        // shown sections (not again for a new picture of the header), else the editor draws as before.
        // Round 191t: where the two differ, the latest base element there (a well or a section something listed
        // ahead of it draws onto: LYNX Tune's lit page tab glowing over its pitch display) leaves the picture and is
        // drawn in its turn, as without the picture, and the check runs again (up to 3 times); nothing to leave:
        // refused, as before.
        // (round 191t: what reaches past its own rectangle onto a later base element; probed before the picture is made,
        // as the probe paints without it, so the picture is made once)
        dropBaseSpills (fx);
        makeBasePicture (off, fx);
        juce::Rectangle<int> differs;
        auto paysOff = true;
        baseCheckedSame = samePaints (off, &differs, &paysOff);
        for (int round = 0; round < 3 && ! baseCheckedSame && dropBaseElementAt (differs, fx); ++round)
        {
            makeBasePicture (off, fx);
            baseCheckedSame = samePaints (off, &differs, &paysOff);
        }
        // (with elements drawn in their turn, the picture must still make the paint cheaper: Surround
        // Panner's two sections under its controls cost more as a picture plus their own paint)
        if (baseCheckedSame && ! paysOff && std::find (baseDropped.begin(), baseDropped.end(), (char) 1) != baseDropped.end())
        {
            if (LYNX_BASE_DIAG_ON())
                std::fprintf (stderr, "BASE_DIAG native kind %d: refused, the picture does not make the paint cheaper\n", (int) kind);
            baseCheckedSame = false;
        }
        if (LYNX_BASE_DIAG_ON())
            std::fprintf (stderr, "BASE_DIAG native kind %d: deferred check ran: %s\n", (int) kind, baseCheckedSame ? "picture used" : "refused");
        if (! baseCheckedSame)
        {
            baseImage = {};
            baseUsable = false;
        }
    }
    // element `i` drawn in its turn, and with it every later base element it meets (else that one, in the picture, would lie
    // under it where the paint without the picture draws it over)
    void dropBaseElement (int i, const EffectSlot& fx)
    {
        const auto& items = activeLayout().items;
        if (i < 0 || i >= (int) baseDropped.size() || baseDropped[(std::size_t) i] != 0)
            return;
        baseDropped[(std::size_t) i] = 1;
        for (int j = i + 1; j < (int) items.size(); ++j)
            if (inBase (j, fx) && rectOf (items[(std::size_t) j]).intersects (rectOf (items[(std::size_t) i]).expanded (2.0f)))
                dropBaseElement (j, fx);
    }
    // (the whole-paint check found `differs`, in its picture's pixels) the latest base element there leaves the picture;
    // false when none is there
    bool dropBaseElementAt (juce::Rectangle<int> differs, const EffectSlot& fx)
    {
        const auto* top = getTopLevelComponent();
        const auto off = top != nullptr && top != this ? top->getLocalPoint (this, juce::Point<int>()) : juce::Point<int>();
        const auto local = differs.translated (-off.x, -off.y).toFloat();
        const auto& items = activeLayout().items;
        for (int i = (int) items.size(); --i >= 0;)
            if (inBase (i, fx) && rectOf (items[(std::size_t) i]).expanded (6.0f).intersects (local))
            {
                if (LYNX_BASE_DIAG_ON())
                    std::fprintf (stderr, "BASE_DIAG native kind %d: element %d '%s' drawn in its turn (the paints differ in %s)\n", (int) kind, i,
                                  items[(std::size_t) i].label ? items[(std::size_t) i].label : "", differs.toString().toRawUTF8());
                dropBaseElement (i, fx);
                return true;
            }
        return false;
    }
    // Round 191t: the whole-paint check leaves the displays' content out (it moves with each paint), so a display (or
    // control) whose paint reaches past its own rectangle onto a base element listed after it (LYNX Tune's correction ring:
    // its bloom over the boxed section below it, which the paint without the picture draws over the bloom) is found by
    // painting each such item alone: a base element its painted pixels meet is drawn in its turn. True when one was.
    bool dropBaseSpills (const EffectSlot& fx)
    {
        const auto& items = activeLayout().items;
        int lastBase = -1;
        for (int i = 0; i < (int) items.size(); ++i)
            if (inBase (i, fx))
                lastBase = i;
        bool dropped = false;
        for (int k = 0; k < lastBase; ++k)
        {
            const auto& item = items[(std::size_t) k];
            if (item.type == Item::section || ! visible (item)) // (a display whose well is in the picture: its content is not)
                continue;
            const auto own = rectOf (item);
            // (RC-4 191x, perf: the probe's box lies inside its area, so an item whose area meets no later base element
            // has nothing to drop: not painted at all; the same verdicts, without the paint)
            const auto area = probeArea (own);
            auto meets = false;
            for (int j = k + 1; j < (int) items.size() && ! meets; ++j)
                meets = inBase (j, fx) && rectOf (items[(std::size_t) j]).intersects (area.toFloat());
            if (! meets)
                continue;
            const auto box = paintedBox (k, own);
            if (box.isEmpty() || own.expanded (1.0f).contains (box))
                continue;
            for (int j = k + 1; j < (int) items.size(); ++j)
                if (inBase (j, fx) && rectOf (items[(std::size_t) j]).intersects (box))
                {
                    if (LYNX_BASE_DIAG_ON())
                        std::fprintf (stderr, "BASE_DIAG native kind %d: item %d '%s' paints %s, past its own %s onto element %d: drawn in its turn\n", (int) kind, k,
                                      item.label ? item.label : (item.display ? item.display : ""), box.toString().toRawUTF8(), own.toString().toRawUTF8(), j);
                    dropBaseElement (j, fx);
                    dropped = true;
                }
        }
        return dropped;
    }
    // where the probe looks for what item `k` (rectangle `own`) paints: a margin around it, inside the editor
    juce::Rectangle<int> probeArea (juce::Rectangle<float> own) const
    {
        const auto margin = juce::jmax (48.0f, 0.6f * juce::jmax (own.getWidth(), own.getHeight()));
        return own.expanded (margin).getSmallestIntegerContainer().getIntersection (getLocalBounds());
    }
    // the box of what item `k` paints alone, looked for within a margin around its rectangle `own`
    juce::Rectangle<float> paintedBox (int k, juce::Rectangle<float> own)
    {
        const auto area = probeArea (own);
        if (area.isEmpty())
            return {};
        juce::Image image (juce::Image::ARGB, area.getWidth(), area.getHeight(), true);
        {
            juce::Graphics pg (image);
            pg.setOrigin (-area.getPosition());
            const juce::ScopedValueSetter<int> probe (probeItem, k);
            paint (pg);
        }
        const juce::Image::BitmapData d (image, juce::Image::BitmapData::readOnly);
        const auto lit = [&d] (int x, int y) { return reinterpret_cast<const juce::PixelARGB*> (d.getLinePointer (y) + x * d.pixelStride)->getAlpha() != 0; };
        // (RC-4 191x, perf: the caller asks only whether the box stays inside `own` grown by 1 px, so the pixels wholly
        // inside that are read only when one outside it is lit; then the whole box, as before)
        {
            const auto inner = own.expanded (1.0f).translated ((float) -area.getX(), (float) -area.getY());
            const auto ix0 = juce::jmax (0, (int) std::ceil (inner.getX())), iy0 = juce::jmax (0, (int) std::ceil (inner.getY()));
            const auto ix1 = juce::jmin (d.width, (int) std::floor (inner.getRight())), iy1 = juce::jmin (d.height, (int) std::floor (inner.getBottom()));
            auto outside = false;
            for (int y = 0; y < d.height && ! outside; ++y)
            {
                const auto rowInside = y >= iy0 && y < iy1 && ix0 < ix1;
                for (int x = 0; x < d.width; ++x)
                {
                    if (rowInside && x == ix0)
                        x = ix1;
                    if (x < d.width && lit (x, y))
                    {
                        outside = true;
                        break;
                    }
                }
            }
            if (! outside) // (nothing lit past `own`: an empty box or one inside it, both "nothing to drop" for the caller)
                return {};
        }
        int x0 = d.width, y0 = d.height, x1 = -1, y1 = -1;
        for (int y = 0; y < d.height; ++y)
        {
            const auto* row = d.getLinePointer (y);
            for (int x = 0; x < d.width; ++x)
                if (reinterpret_cast<const juce::PixelARGB*> (row + x * d.pixelStride)->getAlpha() != 0)
                {
                    x0 = juce::jmin (x0, x);
                    x1 = juce::jmax (x1, x);
                    y0 = juce::jmin (y0, y);
                    y1 = juce::jmax (y1, y);
                }
        }
        if (x1 < 0)
            return {};
        return juce::Rectangle<int> (x0, y0, x1 - x0 + 1, y1 - y0 + 1).translated (area.getX(), area.getY()).toFloat();
    }
    int probeItem = -1; // (round 191t: paint() draws this item alone: paintedBox)
    std::vector<char> baseDropped; // (round 191t: the base elements drawn in their turn, for baseDroppedLayout)
    const void* baseDroppedLayout = nullptr;
    static bool LYNX_BASE_DIAG_ON()
    {
        static const bool on = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG", {}) == "1";
        return on;
    }
    // the pictures go when the editor is hidden or minimised (made again at its 2nd paint; the check's verdict stays)
    void releaseBasePicture()
    {
        if (baseImage.isNull() && headerShot.isNull())
            return;
        baseImage = {};
        headerShot = {};
        baseKey.clear();
        baseCandidate.clear();
        baseUsable = false;
        baseCheckPending = false; // (RC-4 191x: a posted check finds nothing to do)
    }
    int baseMode = 0; // (1: paint() without the picture, 2: with the one made, as it is: samePaints)
    std::vector<std::int64_t> baseCheckedKey;
    bool baseCheckedSame = false;
    // the editor's own paint (not its children) without and with the base picture, at its place in its window: the same?
    bool samePaints (juce::Point<int> off, juce::Rectangle<int>* differs = nullptr, bool* paysOff = nullptr)
    {
        const auto render = [this, off] (int mode) {
            juce::Image image (juce::Image::ARGB, off.x + getWidth(), off.y + getHeight(), true);
            {
                juce::Graphics vg (image);
                vg.setOrigin (off);
                vg.reduceClipRegion (getLocalBounds()); // (as the window's paint clips it)
                const juce::ScopedValueSetter<int> using_ (baseMode, mode);
                paint (vg);
            }
            return image;
        };
        const skin::ScopedStretchPicturesFrozen frozen; // (round 191t: both paints draw each stretched sprite the same way)
        const basediag::PaintCost cost;
        const auto without = render (1);
        const auto withoutCost = cost.now();
        const auto with = render (2);
        if (paysOff != nullptr)
        {
            auto withCost = cost.now() - withoutCost;
            // (and what a whole paint with the picture adds: the header drawn alone for its generation, headerGeneration)
            const auto rows = headerArea().withTrimmedBottom (-40.0f).getSmallestIntegerContainer().getIntersection (getLocalBounds());
            if (const auto* fx = current(); fx != nullptr && ! rows.isEmpty())
            {
                const auto before = cost.now();
                juce::Image shot (juce::Image::ARGB, rows.getWidth(), rows.getHeight(), true);
                {
                    juce::Graphics hg (shot);
                    paintHeader (hg, *fx);
                }
                withCost += cost.now() - before;
            }
            *paysOff = withCost < withoutCost;
        }
        const juce::Image::BitmapData a (without, juce::Image::BitmapData::readOnly), b (with, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < a.height; ++y)
            if (std::memcmp (a.getLinePointer (y), b.getLinePointer (y), (std::size_t) (a.width * a.pixelStride)) != 0)
            {
                basediag::dump ("native-" + juce::String ((int) kind), without, with); // (round 191t: LYNX_BASE_DIAG_DIR)
                if (differs != nullptr)
                    *differs = basediag::differingBox (a, b, y);
                return baseDiag (-1, y);
            }
        return true;
    }

    // the displays drawn on a well (paintDisplay's first layer); round 137: the fader scale is bare text beside its fader;
    // tp172b4: the decay EQ lies on the field; round 190zj: Vocodex's gender icons lie on the panel, as FL draws them
    static bool displayWell (const juce::String& id)
    {
        return id != "faderscale" && id != "decayeq" && id != "pitchport" && id != "mbspeed" && id != "vxgender"
               && id != "distrbar"; // (round 190zz-A: Distructor's module bar is its own panel)
    }
    // round 190zy-A: a shown display whose well goes into the base picture (not one drawn dimmed: its well is inside the
    // item's transparency layer)
    bool baseWell (const LayoutItem& item, const EffectSlot& fx) const
    {
        return item.type == Item::display && displayWell (item.display != nullptr ? item.display : "") && ! plugui::isIdle (kind, item, fx.params);
    }
    // a shown section, or a display's well, that the base picture may take (round 191t: inBase, unless drawn in its turn)
    bool baseElement (int i, const EffectSlot& fx) const
    {
        const auto& item = activeLayout().items[(std::size_t) i];
        return visible (item) && (item.type == Item::section || baseWell (item, fx));
    }
    bool inBase (int i, const EffectSlot& fx) const
    {
        return baseElement (i, fx) && ! (i < (int) baseDropped.size() && baseDropped[(std::size_t) i] != 0 && baseDroppedLayout == &activeLayout());
    }
    bool inBase (const LayoutItem& item, const EffectSlot& fx) const // (paintDisplay's item: its index in the layout)
    {
        const auto& items = activeLayout().items;
        if (items.empty() || &item < items.data() || &item >= items.data() + items.size())
            return false;
        return inBase ((int) (&item - items.data()), fx);
    }
    // base element `i` drawn as paint() draws it: a section whole, a display's well alone
    void paintBaseElement (juce::Graphics& g, int i, const EffectSlot& fx)
    {
        const auto& item = activeLayout().items[(std::size_t) i];
        if (item.type == Item::section)
        {
            const auto idle = plugui::isIdle (kind, item, fx.params);
            if (idle) g.beginTransparencyLayer (0.35f);
            paintItem (g, item, i, fx);
            if (idle) g.endTransparencyLayer();
            return;
        }
        skin::setOnDarkFill (onDarkFill (i));
        skin::well (g, rectOf (item), theme::radius::md * scale(), fx.enabled ? accent : juce::Colours::transparentBlack);
        skin::setOnDarkFill (false);
    }

    bool baseDiag (int section, int item) const // (LYNX_BASE_DIAG=1: why an editor draws without its base picture; false)
    {
        static const bool on = juce::SystemStats::getEnvironmentVariable ("LYNX_BASE_DIAG", {}) == "1";
        if (on && section < 0)
            std::fprintf (stderr, "BASE_DIAG native kind %d: the paint with the base differs from the paint without it, row %d\n", (int) kind, item);
        else if (on)
        {
            const auto& items = activeLayout().items;
            std::fprintf (stderr, "BASE_DIAG native kind %d section %d '%s' %s, item %d '%s' %s\n", (int) kind, section, items[(std::size_t) section].label ? items[(std::size_t) section].label : "",
                          rectOf (items[(std::size_t) section]).toString().toRawUTF8(), item, item >= 0 && items[(std::size_t) item].label ? items[(std::size_t) item].label : "",
                          item >= 0 ? rectOf (items[(std::size_t) item]).toString().toRawUTF8() : "header");
        }
        return false;
    }

public:
    juce::Rectangle<float> headerArea() const { return { 0.0f, 0.0f, (float) getWidth(), headerHeight }; }
    // round 190in (design190ia FW-9): the header's slots come from the one grid every native editor shares
    pluginheader::HeaderSlots slots() const { return pluginheader::headerSlots (headerArea(), titleRoom); }
    // round 192c: in a narrow window the preset box leaves the name, the "Sidechain from" picker and the place their room.
    // Measured when the header is painted (a new size is painted too), not at each mouse move, which asks for slots() as well
    float titleRoom = 0.0f;
    float titleWant() const
    {
        if (headerArea().getWidth() >= pluginheader::compactBelow)
            return 0.0f;
        const auto where = plugui::hostedElsewhere ? 0.0f : lynx::textcache::stringWidth (theme::font (theme::type::small), "(" + trackName() + ")") + 10.0f;
        return skin::titleFullWidth (headerName(), headerHeight) + (showsSidechain() ? 132.0f : 0.0f) + where;
    }
    juce::Rectangle<float> menuButton() const { return slots().menu; }
    juce::Rectangle<float> nextButton() const { return slots().next; }
    juce::Rectangle<float> prevButton() const { return slots().prev; }
    juce::Rectangle<float> presetBox() const { return slots().preset; }

    // the header's first layers: the bar, the options arrow, LYNX's mark and the bypass LED (its glow reaches a few
    // pixels under the header: round 190zy-A puts these into the base picture, under the sections, as paint() orders them)
    void paintHeaderStart (juce::Graphics& g, const EffectSlot& fx)
    {
        using namespace theme;
        titleRoom = titleWant();
        const auto grid = slots();
        skin::headerBar (g, headerArea(), accent);
        // options menu (FL's arrow at the left of the plugin's title)
        drawArrow (g, grid.menu, 0.0f, hoverHeader == 1 ? accent : colour::textSecondary);
        // LYNX's mark, bypass LED, name, where it is
        if (! grid.logo.isEmpty())
            skin::brandMark (g, grid.logo);
        skin::powerLed (g, grid.led, pluginheader::ledDiameter, fx.enabled);
    }

    void paintHeader (juce::Graphics& g, const EffectSlot& fx)
    {
        using namespace theme;
        const auto area = headerArea();
        titleRoom = titleWant();
        const auto grid = slots();
        if (! headerBarInBase) // (round 190zy-A: else the base picture has these four, drawn right after the canvas as here)
            paintHeaderStart (g, fx);
        const auto name = headerName();
        auto text = grid.title;
        if (usesBar())
            bar.placeInGrid (area, true, titleRoom);
        const auto nameWidth = skin::titleText (g, text.withHeight (area.getHeight()), name, accent);
        text.removeFromLeft (nameWidth);
        // round 177b: the "Sidechain from" picker at the right end of the title space (when it fits; round 190in: the
        // editor's own extras sit left of the undo slot)
        sidechainChip = {};
        if (showsSidechain())
            if (constexpr float w = 118.0f; text.getWidth() >= w + 14.0f)
            {
                sidechainChip = { text.getRight() - w, grid.preset.getY(), w, grid.preset.getHeight() };
                text.setRight (sidechainChip.getX() - 4.0f);
                paintSidechainChip (g, fx);
            }
        g.setFont (font (type::small));
        g.setColour (colour::textSecondary);
        // where it is: only when it fits whole (round 170k2: no "(I…" stub beside the name)
        if (const auto where = "(" + trackName() + ")"; ! plugui::hostedElsewhere && lynx::textcache::stringWidth (g.getCurrentFont(), where) <= text.getWidth() - 9.0f)
            g.drawText (where, text.withTrimmedLeft (8.0f), juce::Justification::centredLeft, false);

        if (usesBar())
        {
            bar.paint (g, accent);
            return;
        }

        // round 190in (FW-9): an editor whose setting is not its parameters keeps the undo / A-B slots, disabled
        pluginheader::paintDisabledSlots (g, grid);
        // presets: name, previous, next
        const auto box = grid.preset;
        skin::valuePlate (g, box, radius::md);
        if (hoverHeader == 2)
        {
            g.setColour (accent.withAlpha (0.5f));
            g.drawRoundedRectangle (box.reduced (0.5f), radius::md, 1.0f);
        }
        // (round 190tn: the slot's own preset name, which the project keeps; FL's wrapper reads "Presets" with none loaded)
        const auto shownPreset = fx.presetName.empty() ? presetName : utf8 (fx.presetName.c_str());
        g.setColour (shownPreset.isNotEmpty() ? colour::textPrimary : colour::textSecondary);
        ui::drawFittingText (g, shownPreset.isNotEmpty() ? shownPreset : bar.presetLabel(), box.reduced (8.0f, 0.0f), juce::Justification::centredRight,
                             font (type::small, shownPreset.isNotEmpty()), 8.0f, 0.0f);
        drawArrow (g, grid.prev, juce::MathConstants<float>::pi, hoverHeader == 3 ? accent : colour::textSecondary);
        drawArrow (g, grid.next, 0.0f, hoverHeader == 4 ? accent : colour::textSecondary);
    }

    // round 177b: a mixer slot's effect with a side input shows its "Sidechain from" picker in the header
    bool showsSidechain() const { return ! node.locate && pluginheader::takesSidechain (engine, track, slot); }
    void paintSidechainChip (juce::Graphics& g, const EffectSlot& fx)
    {
        using namespace theme;
        const auto box = sidechainChip;
        const auto source = pluginheader::sidechainSourceText (engine.getSong(), fx);
        skin::valuePlate (g, box, radius::md);
        if (hoverHeader == 6 || source.isNotEmpty())
        {
            g.setColour (accent.withAlpha (hoverHeader == 6 ? 0.7f : 0.45f));
            g.drawRoundedRectangle (box.reduced (0.5f), radius::md, 1.0f);
        }
        const auto modulator = kind == EffectKind::vocoder || kind == EffectKind::vocodex;
        const auto text = (modulator ? tr ("Modulator") : tr ("SC")) + ": " + (source.isNotEmpty() ? source : tr ("None"));
        g.setColour (source.isNotEmpty() ? colour::textPrimary : colour::textSecondary);
        ui::drawFittingText (g, text, box.reduced (7.0f, 0.0f).withTrimmedRight (9.0f), juce::Justification::centredLeft,
                             font (type::small, source.isNotEmpty()), 8.0f, 0.0f);
        drawArrow (g, { box.getRight() - 14.0f, box.getY(), 10.0f, box.getHeight() }, juce::MathConstants<float>::halfPi,
                   hoverHeader == 6 ? accent : colour::textSecondary);
    }
    juce::Rectangle<float> sidechainChip; // where the header drew it (empty: not shown)

    static void drawArrow (juce::Graphics& g, juce::Rectangle<float> r, float angle, juce::Colour c)
    {
        juce::Path p;
        p.addTriangle (-3.0f, -5.0f, -3.0f, 5.0f, 4.0f, 0.0f);
        p.applyTransform (juce::AffineTransform::rotation (angle).translated (r.getCentreX(), r.getCentreY()));
        g.setColour (c);
        g.fillPath (p);
    }

    juce::Colour arcColour (const EffectSlot& fx, int colourIndex = -1) const
    {
        if (! fx.enabled)
            return theme::colour::textDisabled;
        return colourIndex >= 0 ? peqview::bandColour (colourIndex) : accent;
    }

    void caption (juce::Graphics& g, const LayoutItem& item, juce::Rectangle<float> r, juce::Justification j = juce::Justification::centred)
    {
        using namespace theme;
        if (item.label == nullptr || *item.label == 0)
            return;
        const auto locked = isMixItem (item) && pluginheader::isMixLocked (kind);
        if (locked) // round 135: the locked MIX caption is boxed in the accent colour
        {
            const auto w = juce::jmin (r.getWidth(), lynx::textcache::stringWidth (font (juce::jmax (8.0f, 9.5f * scale()), true), caps (tr (item.label))) + 10.0f);
            g.setColour (accent.withAlpha (0.25f));
            g.fillRoundedRectangle (r.withSizeKeepingCentre (w, r.getHeight()), 3.0f);
            g.setColour (accent);
            g.drawRoundedRectangle (r.withSizeKeepingCentre (w, r.getHeight()), 3.0f, 1.0f);
        }
        g.setColour (locked ? theme::colour::textPrimary : hasStyle (item, plugui::dim) ? colour::textDisabled : skin::captionColour());
        // tp172d (look slice): a printed scale word with a unit ("20 Hz", "-24 dB") keeps its case
        auto text = tr (item.label);
        const auto printedUnit = hasStyle (item, plugui::dim) && text.containsAnyOf ("0123456789");
        const auto look = [&] (const juce::String& t) { return skin::lowerCaptions() ? t.toLowerCase() : printedUnit ? t : caps (t); };
        auto shown = look (text);
        const auto captionFont = font (juce::jmax (8.0f, 9.5f * scale() * skin::captionScale()), true);
        auto box = r.expanded (0.0f, (skin::captionScale() - 1.0f) * 6.0f * scale());
        if (! locked) // round 190zp-a (text-fit): a caption too long for its box at the 7 px floor takes the free room beside it
        {
            box = roomyCaption (item, box, j, captionFont.withHeight (7.0f), shown);
            // ... and when even that is not enough, the language's short form of the caption ("@knob caption: Feedback")
            if (textcache::stringWidth (captionFont.withHeight (7.0f), shown) > box.getWidth())
                if (const auto brief = ui::captionroom::shortForm (item.label); brief.isNotEmpty())
                    shown = look (brief);
        }
        ui::drawFittingText (g, shown, box, j, captionFont, 7.0f); // (round 165: fit, no "..."; tp172d: themed size)
    }

    // round 190zp-a: `box` widened into the free room beside `item` (ui/CaptionRoom.h) when `text` in `floorFont` does not fit
    juce::Rectangle<float> roomyCaption (const LayoutItem& item, juce::Rectangle<float> box, juce::Justification j, const juce::Font& floorFont,
                                         const juce::String& text) const
    {
        if (textcache::stringWidth (floorFont, text) <= box.getWidth())
            return box;
        const auto s = scale();
        const auto& items = activeLayout().items;
        // round 190zy-A: the room depends on the layout, the size and which items show; it is kept per caption box until
        // one of them changes. Which items show is read once per paint (paintSerial), not once per neighbour and caption
        if (roomPaint != paintSerial || roomShown.size() != items.size())
        {
            roomPaint = paintSerial;
            std::vector<bool> shown (items.size());
            for (std::size_t k = 0; k < items.size(); ++k)
                shown[k] = visible (items[k]);
            const auto geometry = std::make_tuple (&activeLayout(), getWidth(), getHeight(), s, headerHeight, lynx::i18n::current());
            if (shown != roomShown || geometry != roomGeometry)
            {
                roomShown = std::move (shown);
                roomGeometry = geometry;
                roomBoxes.clear();
            }
        }
        const RoomKey key { (int) (&item - items.data()), box.getX(), box.getY(), box.getWidth(), box.getHeight(), j.getFlags() };
        if (const auto known = roomBoxes.find (key); known != roomBoxes.end())
            return known->second;
        const auto room = ui::captionroom::widen (box, rectOf (item), getLocalBounds().toFloat(), 36.0f, 3.0f * s, j, [&] (auto&& visit) { // (36 px: inside the cull margin of paint())
            for (std::size_t k = 0; k < items.size(); ++k)
                if (const auto& other = items[k]; &other != &item && roomShown[k])
                    visit (other.type == Item::section ? rectOf (other) : captionExtent (other), other.type == Item::section);
        });
        roomBoxes.emplace (key, room);
        return room;
    }
    // (round 190zy-A: roomyCaption's memory; paintSerial counts paint() calls)
    using RoomKey = std::tuple<int, float, float, float, float, int>;
    mutable std::map<RoomKey, juce::Rectangle<float>> roomBoxes;
    mutable std::vector<bool> roomShown;
    mutable std::tuple<const plugui::Layout*, int, int, float, float, juce::String> roomGeometry { nullptr, 0, 0, 0.0f, 0.0f, {} };
    mutable std::uint64_t roomPaint = 0;
    std::uint64_t paintSerial = 0;

    // round 190zp-a: where an item's own caption may already reach (a fader's caption is 18 units wider on each side, a
    // caption-above knob's 10, a knob with captionW that wide): a neighbour's caption that grows stops halfway to it
    // (ru Vintage Phaser: "МАКС.ВРУЧНУЮ" ran into "FEEDBACK")
    juce::Rectangle<float> captionExtent (const LayoutItem& item) const
    {
        const auto r = rectOf (item);
        const auto s = scale();
        if (item.label == nullptr || *item.label == 0 || hasStyle (item, plugui::noCaption))
            return r;
        auto box = r;
        if (item.type == Item::vslider && ! hasStyle (item, plugui::captionLeft))
            box = r.expanded (18.0f * s, 0.0f);
        else if (item.type == Item::knob && hasStyle (item, plugui::captionAbove))
            box = r.expanded (10.0f * s, 0.0f);
        else if (item.type == Item::knob && item.captionW * s > r.getWidth())
            box = r.withSizeKeepingCentre (item.captionW * s, r.getHeight());
        // (only as far as its text needs, at the captions' size: a short caption leaves the room to its neighbours)
        const auto need = textcache::stringWidth (theme::font (juce::jmax (8.0f, 9.5f * s), true), theme::caps (tr (item.label)));
        return need <= r.getWidth() ? r : r.withSizeKeepingCentre (juce::jmin (box.getWidth(), need), r.getHeight());
    }

    // round tp172d: does item `index` sit on a top-level section the theme fills dark (the last one under its centre)?
    bool onDarkFill (int index) const
    {
        const auto& items = activeLayout().items;
        const auto& it = items[(std::size_t) index];
        if (it.type == Item::section)
            return false;
        const juce::Point<float> c { it.x + it.w * 0.5f, it.y + it.h * 0.5f };
        int ordinal = 0, under = -1;
        for (int k = 0; k < (int) items.size(); ++k)
        {
            const auto& s = items[(std::size_t) k];
            if (s.type != Item::section || hasStyle (s, plugui::raised) || ! visible (s))
                continue;
            if (juce::Rectangle<float> (s.x, s.y, s.w, s.h).contains (c))
                under = ordinal;
            ++ordinal;
        }
        return skin::sectionFillIsDark (under);
    }

    // --- round 190ld: Fruity Delay 3's Time / Feedback details (DP-39, DP-40, DP-41) ---------------------------------

    // the Time knob while TEMPO SYNC is on (FL: step dots around it, no value arc, and the Set ▸ menu of note values)
    bool delay3SyncedTime (const LayoutItem& item) const
    {
        if (kind != EffectKind::fruityDelay3 || item.type != Item::knob || item.param == nullptr || std::strcmp (item.param, "Time") != 0)
            return false;
        return valueOf (plugui::paramIndex (kind, "Tempo sync")) >= 0.5f;
    }

    // FL 2026 (capture 190ld B2, fl-delay3-feedback-a..p): the Feedback LEVEL ring keeps its colour up to ~93.8 % and
    // blends linearly to orange (255,168,48) at 100 % (the knob's end; no red inside its range). Res: FL's manual — the
    // ring goes from its colour through orange to red above 75 % (not captured: the same blend, orange half-way).
    // LYNX keeps its own ring colour (the theme's accent) as the start of the blend.
    void delay3KnobLook (const LayoutItem& item, float value, skin::KnobLook& look, bool synced) const
    {
        static const juce::Colour orange { 255, 168, 48 };
        if (synced)
            look.noArc = true;
        auto warn = juce::Colour();
        if (std::strcmp (item.param, "Feedback") == 0 && value > 0.9375f)
            warn = look.accent.interpolatedWith (orange, juce::jlimit (0.0f, 1.0f, (value - 0.9375f) / 0.0625f));
        else if (std::strcmp (item.param, "Resonance") == 0 && value > 0.75f)
        {
            const auto t = juce::jlimit (0.0f, 1.0f, (value - 0.75f) / 0.25f);
            warn = t < 0.5f ? look.accent.interpolatedWith (orange, t * 2.0f) : orange.interpolatedWith (theme::colour::meterClip, t * 2.0f - 1.0f);
        }
        if (warn.getAlpha() > 0)
            look.accent = look.ring = warn;
    }

    // FL 2026 (capture 190ld B2, fl-delay3-time-sync vs -nosync): with TEMPO SYNC on, 15 small dots evenly spaced
    // around the Time knob over its whole travel (darker marks on FL's panel; LYNX: its caption colour, faint)
    void paintDelay3StepDots (juce::Graphics& g, juce::Rectangle<float> circle, bool enabled) const
    {
        const auto s = scale();
        const auto c = circle.getCentre();
        const auto rad = circle.getWidth() * 0.5f + 3.5f * s;
        const auto d = juce::jmax (1.6f, 2.2f * s);
        g.setColour (skin::captionColour().withAlpha (enabled ? 0.5f : 0.25f));
        constexpr int dots = 15;
        for (int i = 0; i < dots; ++i)
        {
            const auto a = juce::MathConstants<float>::pi * (-0.75f + 1.5f * (float) i / (float) (dots - 1));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c + juce::Point<float> (std::sin (a), -std::cos (a)) * rad));
        }
    }

    // FL's Time knob menu with TEMPO SYNC on: "Set ▸" (2nd item, after Reset) with the musical values, in FL's order
    // (capture 190ld F05set, fl-delay3-time-set-submenu). Synced Time = 1/48 step … 16 steps (raw 1…768, FL's manual):
    // a step (1/16 note) = 48.
    void showDelay3TimeMenu (int param, const ui::ValueSpec& spec)
    {
        delay3TimeMenu (param, spec).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    juce::PopupMenu delay3TimeMenu (int param, const ui::ValueSpec& spec)
    {
        struct NoteValue { const char* note; int kind; int raw; }; // kind 0 plain, 1 dotted, 2 triplet
        static const NoteValue values[] { { "1/64", 0, 12 }, { "1/32", 0, 24 }, { "1/16", 0, 48 }, { "1/8", 0, 96 }, { "1/4", 0, 192 },
                                          { "1/2", 0, 384 }, { "1/16", 1, 72 }, { "1/8", 1, 144 }, { "1/4", 1, 288 }, { "1/2", 1, 576 },
                                          { "1/16", 2, 32 }, { "1/8", 2, 64 }, { "1/4", 2, 128 }, { "1/2", 2, 256 } };
        juce::PopupMenu set;
        for (const auto& v : values)
            set.addItem (v.kind == 0 ? juce::String (v.note) : tr (v.kind == 1 ? "{0} dotted" : "{0} triplet", { juce::String (v.note) }),
                         [this, param, raw = v.raw] { setValue (param, (float) (raw - 1) / 767.0f); });
        juce::PopupMenu standard;
        ui::addValueItems (standard, *this, &engine, spec, valueOf (param), [this, param] (double x) { setValue (param, (float) x); });
        juce::PopupMenu menu;
        if (spec.name.isNotEmpty())
            menu.addSectionHeader (spec.name + ": " + spec.text (valueOf (param)));
        bool placed = false;
        for (juce::PopupMenu::MenuItemIterator it (standard); it.next();)
        {
            menu.addItem (it.getItem());
            if (! placed && ! it.getItem().isSectionHeader && ! it.getItem().isSeparator) // after Reset
            {
                menu.addSubMenu (tr ("Set"), set);
                placed = true;
            }
        }
        return menu;
    }

public:
    // round 190ld (--details190ldshot): the synced Time knob's menu, the Vocoder's published band columns, the Limiter's
    // graph fed with a synthetic level history and paused
    juce::PopupMenu delay3TimeMenuForSnapshot()
    {
        for (const auto& item : activeLayout().items)
            if (delay3SyncedTime (item))
                return delay3TimeMenu (paramOf (item), specFor (item));
        return {};
    }
    void setVocoderBandsForSnapshot (const std::array<std::uint32_t, 8>& packed)
    {
        vocBandsSeen = packed;
        repaint();
    }
    // round 190lx (--details190lxshot): Transient Processor's trace fed a beat of synthetic hits (each boosted by the
    // processing, then cut a little on its tail), optionally with the hover panel shown
    bool transientTraceForSnapshot (bool hovered)
    {
        if (kind != EffectKind::transientProcessor || ! monitorShown)
            return false;
        for (int k = 0; k < 420; ++k)
        {
            const auto phase = k % 36;
            const auto in = k < 120 ? 0.0f : 0.08f + 0.5f * std::exp (-(float) phase * 0.25f);
            const auto boost = phase < 3 ? 2.2f : phase < 12 ? 0.8f : 1.0f;
            monitorStep (in, in * boost, 1000.0 / 87.0, true);
        }
        for (int i = 0; hovered && i < (int) activeLayout().items.size(); ++i)
            if (tpTraceItem (activeLayout().items[(std::size_t) i]))
                hoverItem = i;
        repaint();
        return true;
    }
    bool pauseLimiterForSnapshot (int steps)
    {
        if (! monitorShown)
            return false;
        for (int k = 0; k < steps; ++k)
        {
            const auto in = 0.35f + 0.3f * std::abs (std::sin ((float) k * 0.11f)) + (k % 9 == 0 ? 0.4f : 0.0f);
            monitorStep (in, juce::jmin (in, 0.7f), 1000.0 / 30.0, true);
        }
        monitorPaused = true;
        repaint();
        return true;
    }
public: // (the class stays public from here, as before)

    void paintItem (juce::Graphics& g, const LayoutItem& item, int index, const EffectSlot& fx)
    {
        using namespace theme;
        const auto r = rectOf (item);
        const auto s = scale();
        const auto param = paramOf (item);
        const auto value = valueOf (param);
        const auto hot = index == hoverItem || index == dragItem;
        const auto glow = index == dragItem ? 1.0f : anim.level (index);

        switch (item.type)
        {
            case Item::section:
            {
                {
                    int ordinal = 0; // round tp172d: the section's place among the top-level ones (a theme's own fills)
                    const auto& items = activeLayout().items;
                    for (int k = 0; k < index && k < (int) items.size(); ++k)
                        if (items[(std::size_t) k].type == Item::section && ! hasStyle (items[(std::size_t) k], plugui::raised) && visible (items[(std::size_t) k]))
                            ++ordinal;
                    skin::setSectionOrdinal (hasStyle (item, plugui::raised) ? -1 : ordinal);
                }
                skin::section (g, r, radius::lg * s, hasStyle (item, plugui::raised), fx.enabled ? accent : juce::Colours::transparentBlack);
                skin::setSectionOrdinal (-1);
                if (item.label != nullptr && *item.label != 0 && ! hasStyle (item, plugui::boxed))
                    skin::sectionTitle (g, r.withHeight (16.0f * s).translated (0.0f, 1.0f * s), caps (tr (item.label)), accent, juce::jmax (8.0f, 10.0f * s));
                break;
            }

            case Item::label:
                if (hasStyle (item, plugui::bigCaption) && item.label != nullptr) // round tp172d (slice 8): a hardware strip's big
                {                                                                    // caption, or (big) the model name plate
                    const auto heavy = hasStyle (item, plugui::big);
                    auto f = juce::Font (font (r.getHeight() * (heavy ? 0.92f : 0.62f), heavy));
                    if (heavy)
                    {
                        f.setHorizontalScale (0.82f); // a condensed, stencil-like plate
                        f.setExtraKerningFactor (0.04f);
                        g.setFont (f);
                        g.setColour (juce::Colours::white.withAlpha (0.35f)); // the engraving's lit lower edge
                        g.drawText (caps (tr (item.label)), r.translated (0.0f, 1.0f * s), juce::Justification::centred, false);
                        g.setColour (juce::Colour (0xff2c2d2f).withAlpha (fx.enabled ? 1.0f : 0.6f));
                        g.drawText (caps (tr (item.label)), r, juce::Justification::centred, false);
                        break;
                    }
                    g.setColour (skin::captionColour().withAlpha (fx.enabled ? 0.92f : 0.5f));
                    ui::drawFittingText (g, caps (tr (item.label)), r, juce::Justification::centredRight, f, 7.0f);
                    break;
                }
                if (hasStyle (item, plugui::wordmark) && item.label != nullptr) // round tp172d: a wide-spaced title in two tones
                {
                    const auto text = juce::String (item.label);
                    const auto first = text.upToFirstOccurrenceOf ("|", false, false), second = text.fromFirstOccurrenceOf ("|", false, false);
                    auto f = juce::Font (font (r.getHeight() * 0.78f, false));
                    f.setExtraKerningFactor (0.55f);
                    const auto gap = r.getHeight() * 0.35f;
                    const auto w1 = lynx::textcache::stringWidth (f, first), w2 = lynx::textcache::stringWidth (f, second);
                    auto x = r.getCentreX() - (w1 + gap + w2) * 0.5f;
                    g.setFont (f);
                    g.setColour (skin::captionColour().withAlpha (0.42f));
                    g.drawText (first, juce::Rectangle<float> (x, r.getY(), w1 + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
                    g.setColour (skin::captionColour());
                    g.drawText (second, juce::Rectangle<float> (x + w1 + gap, r.getY(), w2 + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
                    break;
                }
                if (hasStyle (item, plugui::dim) && ! hasStyle (item, plugui::boxed) && item.h > 30.0f && item.label != nullptr)
                {
                    // the plugin's name, big and readable (FL's logos are not reproduced; round 168q2)
                    g.setColour (skin::captionScale() > 1.0f ? skin::captionColour() : colour::textSecondary); // (tp172d: a themed panel's type)
                    if (skin::titleRules()) // round tp172d (look slice): the name centred between two rules (a hardware title bar)
                    {
                        juce::Font f (font (r.getHeight() * 0.62f, true));
                        f.setExtraKerningFactor (0.12f);
                        const auto tw = juce::jmin (r.getWidth() * 0.7f, lynx::textcache::stringWidth (f, item.label));
                        g.setFont (f);
                        g.drawText (item.label, r, juce::Justification::centred, false);
                        const auto gap = 8.0f * s, y = r.getCentreY() - 1.0f * s;
                        g.fillRect (juce::Rectangle<float> (r.getX(), y, juce::jmax (0.0f, (r.getWidth() - tw) * 0.5f - gap), 2.0f * s));
                        g.fillRect (juce::Rectangle<float> (r.getCentreX() + tw * 0.5f + gap, y, juce::jmax (0.0f, (r.getWidth() - tw) * 0.5f - gap), 2.0f * s));
                        break;
                    }
                    ui::drawFittingText (g, item.label, r, hasStyle (item, plugui::alignLeft) ? juce::Justification::centredLeft : juce::Justification::centredRight,
                                         font (r.getHeight() * 0.62f, true), r.getHeight() * 0.25f, 0.0f); // (smaller, never "Wav...")
                    break;
                }
                if (hasStyle (item, plugui::boxed))
                    skin::section (g, r, radius::sm * s, true);
                caption (g, item, r, hasStyle (item, plugui::captionLeft | plugui::alignLeft) ? juce::Justification::centredLeft : juce::Justification::centred);
                break;

            case Item::value:
                if (hasStyle (item, plugui::boxed) && skin::ledReadouts()) // round tp172d: a red LED read-out
                {
                    ledReadout (g, r, valueText (param, value), s, fx.enabled);
                    break;
                }
                if (hasStyle (item, plugui::boxed)) // a read-out plate (FL's value boxes)
                    skin::valuePlate (g, r, radius::sm * s);
                g.setColour (hot ? accent : (fx.enabled ? (skin::captionScale() > 1.0f ? skin::valueColour (false) : colour::textPrimary) : colour::textDisabled));
                g.setFont (hasStyle (item, plugui::big) ? font (juce::jmax (12.0f, 19.0f * s)) // round tp172b4: a big read-out (LuxeVerb's Space time)
                                                       : font (juce::jmax (8.0f, 11.0f * s * juce::jmin (1.25f, skin::captionScale())), skin::captionScale() > 1.0f));
                {
                    // round 190zp-a (text-fit gate: EQUO's "10.2…", Atrium's "8.00 k…"): a read-out takes a smaller size down
                    // to 7 px, then the free room beside it, before any "…" (a boxed one keeps to its plate)
                    const auto text = valueText (param, value);
                    const auto j = hasStyle (item, plugui::alignLeft) ? juce::Justification::centredLeft : juce::Justification::centred;
                    const auto valueFont = g.getCurrentFont();
                    const auto box = hasStyle (item, plugui::boxed) ? r : roomyCaption (item, r, j, valueFont.withHeight (7.0f), text);
                    ui::drawFittingText (g, text, box, j, valueFont, juce::jmin (valueFont.getHeight(), 7.0f));
                }
                break;

            case Item::knob:
            {
                const auto circle = knobCircle (item);
                skin::KnobLook look;
                look.value = value;
                look.bipolar = hasStyle (item, plugui::bipolar);
                look.accent = item.colour >= 0 ? peqview::bandColour (item.colour) : accent;
                if (kind == EffectKind::distructor && item.colour >= 0)
                    look.ring = look.accent; // round 190zv: the module kind's colour in the Themed style too (its art lights rings in `ring`)
                look.hover = glow;
                look.active = index == dragItem;
                look.enabled = fx.enabled;
                look.capTint = skin::capTintFor (item.param);
                const auto syncDots = delay3SyncedTime (item);
                if (kind == EffectKind::fruityDelay3)
                    delay3KnobLook (item, value, look, syncDots);
                skin::knob (g, circle, look);
                if (param >= 0 && ! node.locate) // round 190ox: the modulation rings of this knob
                    modring::drawFor (g, circle, value, AutomationTarget { AutomationTargetKind::effectParam, track, slot, param }, look.accent);
                if (syncDots)
                    paintDelay3StepDots (g, circle, fx.enabled);
                auto below = r.withTop (circle.getBottom() + 1.0f * s);
                if (hasStyle (item, plugui::valueAbove))
                {
                    const auto box = r.withHeight (13.0f * s).reduced (juce::jmax (0.0f, (r.getWidth() - 40.0f * s) * 0.5f), 0.0f);
                    skin::valuePlate (g, box, radius::sm);
                    g.setColour (hot ? colour::textPrimary : colour::textSecondary);
                    g.setFont (font (juce::jmax (8.0f, 9.0f * s)));
                    lynx::textcache::drawFittedText (g, valueText (param, value), box.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                }
                if (hasStyle (item, plugui::captionAbove))
                {
                    caption (g, item, r.withHeight (13.0f * s).expanded (10.0f * s, 0.0f));
                    if (! hasStyle (item, plugui::showValue)) // round tp172d: the value only while dragged (its tip), as PanMan does
                        break;
                    g.setColour (hot ? look.accent.brighter (0.3f) : skin::valueColour (false));
                    g.setFont (font (juce::jmax (8.0f, 10.5f * s * skin::captionScale()), skin::captionScale() > 1.0f));
                    {
                        const auto box = below.withHeight (13.0f * s * skin::captionScale()).expanded (10.0f * s, 0.0f);
                        lynx::textcache::drawFittedText (g, shortReadout (valueText (param, value), g.getCurrentFont(), box.getWidth()), box.toNearestInt(), juce::Justification::centred, 1, 1.0f); // (round 190ye)
                    }
                }
                else if (hasStyle (item, plugui::hoverValue)) // round tp172b5: the caption, the value under it on hover / drag
                {
                    caption (g, item, below.withHeight (12.0f * s));
                    if (hot || index == dragItem)
                    {
                        g.setColour (hot ? look.accent.brighter (0.3f) : skin::valueColour (true));
                        g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
                        g.drawFittedText (valueText (param, value), below.withTrimmedTop (12.0f * s).withHeight (13.0f * s).expanded (12.0f * s, 0.0f).toNearestInt(),
                                          juce::Justification::centred, 1, 1.0f);
                    }
                }
                else if (! hasStyle (item, plugui::noCaption))
                {
                    // round 190yo (ledger B-LYNXTune aacac3, B-Filter 41bdc4, B-Platter / Pocket grids): a knob given the room
                    // beside it (captionW) writes its caption and value across it, whole
                    const auto wide = item.captionW * s > below.getWidth() ? below.withSizeKeepingCentre (item.captionW * s, below.getHeight()) : below;
                    caption (g, item, wide.withHeight (12.0f * s));
                    if (hasStyle (item, plugui::showValue))
                    {
                        g.setColour (hot ? look.accent.brighter (0.3f) : skin::valueColour (false));
                        g.setFont (font (juce::jmax (8.0f, 10.5f * s * skin::captionScale()), skin::captionScale() > 1.0f));
                        // round 190ye (ledger C-nativeEditorKit 2067f5, "1/8 dot...." / "+0.0 ..."): the read-out is the only place
                        // the value shows, so it takes the gap beside the knob (its short form when that is not enough)
                        auto box = below.withTrimmedTop (12.0f * s).withHeight (13.0f * s * skin::captionScale()).expanded (10.0f * s, 0.0f);
                        if (wide.getWidth() > box.getWidth())
                            box = box.withSizeKeepingCentre (wide.getWidth(), box.getHeight());
                        g.drawFittedText (shortReadout (valueText (param, value), g.getCurrentFont(), box.getWidth()), box.toNearestInt(),
                                          juce::Justification::centred, 1, 1.0f);
                    }
                }
                break;
            }

            case Item::hslider:
            case Item::vslider:
            {
                const auto vertical = item.type == Item::vslider;
                auto area = r;
                if (item.label != nullptr && ! hasStyle (item, plugui::noCaption))
                {
                    if (hasStyle (item, plugui::captionLeft))
                        caption (g, item, area.removeFromLeft (area.getWidth() * 0.4f), juce::Justification::centredLeft);
                    else if (vertical)
                        caption (g, item, area.removeFromBottom (13.0f * s).expanded (18.0f * s, 0.0f));
                    else
                        caption (g, item, area.removeFromBottom (12.0f * s));
                }
                const auto thick = juce::jmax (3.0f, 4.0f * s);
                const auto trackRect = vertical ? area.withSizeKeepingCentre (thick, area.getHeight() - 10.0f * s)
                                                : area.withSizeKeepingCentre (area.getWidth() - 8.0f * s, thick);
                skin::slider (g, trackRect, value, vertical, hasStyle (item, plugui::bipolar), item.colour >= 0 ? peqview::bandColour (item.colour) : accent,
                              hot, fx.enabled, vertical ? juce::jmin (area.getWidth(), 20.0f * s) : juce::jmin (area.getHeight(), 16.0f * s), 9.0f * s);
                break;
            }

            case Item::radio:
            {
                const auto labels = plugui::optionLabels (item);
                const auto chosen = plugui::optionAt (item, value);
                const auto texts = optionTexts (item);
                if (item.columns > 0) // a grid of named cells (Gross Beat's slots)
                {
                    const auto cellAccent = item.colour >= 0 ? colour::info : accent;
                    g.setFont (font (juce::jmax (8.0f, 10.0f * s)));
                    for (int o = 0; o < (int) texts.size(); ++o)
                    {
                        const auto cell = gridCell (item, o, (int) texts.size()).reduced (0.5f);
                        g.setColour (o == chosen ? cellAccent.withAlpha (0.22f) : ((o / item.columns) % 2 == 0 ? colour::bg0 : colour::bg1));
                        g.fillRect (cell);
                        if (o == chosen)
                        {
                            g.setColour (fx.enabled ? cellAccent : colour::textSecondary);
                            g.drawRect (cell, 1.0f);
                        }
                        g.setColour (o == chosen ? colour::textPrimary : colour::textSecondary);
                        if (! drawWaveGlyph (g, cell.reduced (cell.getWidth() * 0.25f, cell.getHeight() * 0.28f), lynx::utf8text::toJuce (labels[(std::size_t) o])))
                            ui::drawFittingText (g, texts[(std::size_t) o], cell.reduced (2.0f, 0.0f), juce::Justification::centred, // round 190yz
                                                 g.getCurrentFont(), juce::jmax (7.0f, 7.5f * s)); // (B-GrossBeat 3754e8: FL's rule, the font shrinks before any "…")
                    }
                    break;
                }
                const auto rowH = r.getHeight() / (float) juce::jmax (1, (int) labels.size());
                if (skin::hwKeys()) // round tp172d: a column of square keys, each with its caption (the originals' mode keys)
                {
                    for (int o = 0; o < (int) labels.size(); ++o)
                    {
                        const auto row = juce::Rectangle<float> (r.getX(), r.getY() + rowH * (float) o, r.getWidth(), rowH);
                        const auto k = juce::jmin (rowH * 0.7f, 24.0f * s);
                        skin::hwKey (g, juce::Rectangle<float> (k, k).withCentre ({ row.getX() + k * 0.5f + 2.0f * s, row.getCentreY() }), o == chosen && fx.enabled, hot);
                        g.setColour (skin::captionColour());
                        ui::drawFittingText (g, caps (texts[(std::size_t) o]), row.withTrimmedLeft (k + 10.0f * s), juce::Justification::centredLeft,
                                             font (juce::jmax (8.0f, 11.0f * s * skin::captionScale()), true), 7.0f);
                    }
                    break;
                }
                for (int o = 0; o < (int) labels.size(); ++o)
                {
                    const auto row = juce::Rectangle<float> (r.getX(), r.getY() + rowH * (float) o, r.getWidth(), rowH);
                    const auto dot = juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ row.getX() + 5.0f * s, row.getCentreY() });
                    if (o == chosen && fx.enabled)
                    {
                        g.setColour (accent.withAlpha (0.3f));
                        g.fillEllipse (dot.expanded (2.5f * s));
                    }
                    g.setColour (o == chosen ? (fx.enabled ? accent : colour::textSecondary) : juce::Colour (0xff0b0c0f));
                    g.fillEllipse (dot);
                    if (o != chosen)
                    {
                        g.setColour (colour::borderStrong);
                        g.drawEllipse (dot, 1.0f);
                    }
                    g.setColour (o == chosen ? colour::textPrimary : (hot ? colour::textSecondary : colour::textDisabled));
                    // (round 190zp-a, text-fit gate: Effector's "Squ…": 7 px, then the free room to its right, before any "…")
                    const auto optionFont = font (juce::jmax (8.0f, 9.5f * s));
                    const auto text = row.withTrimmedLeft (12.0f * s);
                    ui::drawFittingText (g, texts[(std::size_t) o],
                                         roomyCaption (item, text, juce::Justification::centredLeft, optionFont.withHeight (7.0f), texts[(std::size_t) o]),
                                         juce::Justification::centredLeft, optionFont, 7.0f);
                }
                break;
            }

            case Item::tabs:
            {
                const auto labels = plugui::optionLabels (item);
                const auto texts = optionTexts (item);
                const auto chosen = hasStyle (item, plugui::pageTabs) ? (item.steps > 0 ? (page / item.steps) % juce::jmax (1, (int) labels.size()) : page)
                                                                      : plugui::optionAt (item, value);
                const auto vertical = isVertical (item);
                const auto count = (float) juce::jmax (1, (int) labels.size());
                const auto w = vertical ? r.getWidth() : r.getWidth() / count;
                const auto h = vertical ? r.getHeight() / count : r.getHeight();
                if (hasStyle (item, plugui::batToggle) && texts.size() >= 2) // round tp172d (slice 8): COMPRESS / LIMIT — a bat toggle,
                {                                                             // option 0 above (lever up), option 1 under; the chosen word lit
                    const auto line = juce::jmin (13.0f * s, r.getHeight() * 0.2f);
                    const auto f = font (juce::jmax (8.0f, 10.5f * s * skin::captionScale()), true);
                    for (int o = 0; o < 2; ++o)
                    {
                        const auto band = o == 0 ? r.withHeight (line) : r.withTop (r.getBottom() - line);
                        g.setColour (o == chosen && fx.enabled ? accent : skin::captionColour());
                        ui::drawFittingText (g, caps (texts[(std::size_t) o]), band.expanded (14.0f * s, 0.0f), juce::Justification::centred, f, 7.0f);
                    }
                    const auto body = r.withTrimmedTop (line).withTrimmedBottom (line);
                    skin::batToggle (g, juce::Rectangle<float> (body.getHeight() * 0.36f, body.getHeight() * 0.36f).withCentre (body.getCentre()), chosen == 0, hot, fx.enabled);
                    break;
                }
                if (hasStyle (item, plugui::rotarySelector) && ! texts.empty()) // round tp172d (slice 8): VU DISPLAY — a black pointer
                {                                                                  // knob, its options printed round it, the chosen one lit
                    const auto line = 12.0f * s;
                    const auto knobArea = selectorKnobArea (item);
                    const auto f = font (juce::jmax (8.0f, 10.0f * s * skin::captionScale()), true);
                    const auto n = (int) texts.size();
                    for (int o = 0; o < n; ++o)
                    {
                        const auto a = selectorAngle (o, n);
                        const auto q = knobArea.getCentre() + juce::Point<float> { std::sin (a), -std::cos (a) } * (knobArea.getWidth() * 0.5f + 9.0f * s);
                        auto band = juce::Rectangle<float> (r.getWidth() * 0.5f, line).withCentre (q);
                        auto j = juce::Justification::centred;
                        if (std::sin (a) < -0.3f) { band = band.withRightX (q.x + 8.0f * s); j = juce::Justification::centredRight; }
                        if (std::sin (a) > 0.3f) { band = band.withX (q.x - 8.0f * s); j = juce::Justification::centredLeft; }
                        band = band.translated (0.0f, std::abs (std::sin (a)) > 0.3f ? -line * 0.9f : -2.0f * s);
                        g.setColour (o == chosen && fx.enabled ? accent : skin::captionColour());
                        ui::drawFittingText (g, caps (texts[(std::size_t) o]), band, j, f, 7.0f);
                    }
                    skin::selectorKnob (g, knobArea, selectorAngle (juce::jmax (0, chosen), n), hot, fx.enabled);
                    break;
                }
                if (skin::goldKeys() && ! vertical) // round tp172d (slice 8): the opto leveler's strip — gold keys side by side
                {
                    for (int o = 0; o < (int) labels.size(); ++o)
                    {
                        const auto cell = juce::Rectangle<float> (r.getX() + w * (float) o, r.getY(), w, h).reduced (1.5f * s, 0.0f);
                        const auto lit = o == chosen && fx.enabled;
                        skin::goldKey (g, cell, lit, hot);
                        g.setColour (juce::Colour (0xff23211a));
                        g.setFont (font (juce::jmax (7.0f, juce::jmin (h * 0.58f, 11.0f * s)), false));
                        g.drawFittedText (texts[(std::size_t) o].toUpperCase() == texts[(std::size_t) o] || texts[(std::size_t) o].containsAnyOf ("0123456789") ? texts[(std::size_t) o] : caps (texts[(std::size_t) o]),
                                          cell.toNearestInt(), juce::Justification::centred, 1, 1.0f); // ("50Hz" as printed, "OFF" in caps)
                    }
                    break;
                }
                if (skin::hwKeys() && ! vertical) // round tp172d: a row of square keys joined by a line (or wide keys for words)
                {
                    bool letters = true; // A / E / N / T / P: square keys; words: wide keys
                    for (const auto& t : texts) letters = letters && t.length() <= 2;
                    // round tp172d (look slice): PanMan's direction keys — "<", "<  >", ">" draw as vector arrows on
                    // square amber-lit keys, side by side (no joining line); a short word among them ("8") shares the style
                    bool arrows = false;
                    for (const auto& t : labels) arrows = arrows || t == "<  >";
                    if (arrows)
                    {
                        const auto amber = juce::Colour (0xffe8a632);
                        const auto side = juce::jmin (w - 6.0f * s, h);
                        for (int o = 0; o < (int) labels.size(); ++o)
                        {
                            const auto cell = juce::Rectangle<float> (side, side).withCentre ({ r.getX() + w * ((float) o + 0.5f), r.getCentreY() });
                            const auto lit = o == chosen && fx.enabled;
                            skin::hwKey (g, cell, lit, hot, amber);
                            const juce::String raw (labels[(std::size_t) o]);
                            const auto ink = lit ? juce::Colour (0xff2a1a04) : juce::Colours::white.withAlpha (0.9f);
                            const auto tri = side * 0.22f;
                            auto arrow = [&] (juce::Point<float> c, bool left)
                            {
                                juce::Path p;
                                const auto d = left ? -1.0f : 1.0f;
                                p.addTriangle (c.x + d * tri, c.y, c.x - d * tri * 0.75f, c.y - tri, c.x - d * tri * 0.75f, c.y + tri);
                                g.fillPath (p);
                            };
                            g.setColour (ink);
                            const auto c = cell.getCentre();
                            if (raw == "<")
                                arrow (c, true);
                            else if (raw == ">")
                                arrow (c, false);
                            else if (raw == "<  >")
                            {
                                arrow (c.translated (-tri * 0.95f, 0.0f), true);
                                arrow (c.translated (tri * 0.95f, 0.0f), false);
                            }
                            else
                            {
                                g.setFont (font (juce::jmax (8.0f, side * 0.42f), true));
                                g.drawText (caps (texts[(std::size_t) o]), cell.toNearestInt(), juce::Justification::centred, false);
                            }
                        }
                        break;
                    }
                    const auto key = juce::jmin (w * 0.62f, h);
                    if (letters)
                    {
                        g.setColour (skin::captionColour().withAlpha (0.8f));
                        g.fillRect (juce::Rectangle<float> (r.getX() + w * 0.5f, r.getCentreY() - 1.0f * s, w * (count - 1.0f), 2.0f * s));
                    }
                    for (int o = 0; o < (int) labels.size(); ++o)
                    {
                        const auto centre = juce::Point<float> (r.getX() + w * ((float) o + 0.5f), r.getCentreY());
                        const auto cell = letters ? juce::Rectangle<float> (key, key).withCentre (centre)
                                                  : juce::Rectangle<float> (w - 4.0f * s, h).withCentre (centre);
                        skin::hwKey (g, cell, o == chosen && fx.enabled, hot);
                        if (hasStyle (item, plugui::compactKeys)) // round tp172d (slice 8): LYNX's extras on a hardware face — small,
                        {                                          // muted until hovered, the chosen key lit
                            if (o != chosen && ! hot)
                            {
                                g.setColour (juce::Colour (0xffc8cbce).withAlpha (0.55f)); // (a veil of the light faceplate it sits on)
                                g.fillRoundedRectangle (cell, 2.0f * s);
                            }
                            g.setColour (o == chosen && fx.enabled ? juce::Colours::white : juce::Colours::white.withAlpha (hot ? 0.95f : 0.75f));
                            g.setFont (font (juce::jmax (7.0f, juce::jmin (h * 0.58f, 8.5f * s)), true));
                            lynx::textcache::drawFittedText (g, caps (texts[(std::size_t) o]), cell.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                            continue;
                        }
                        g.setColour (juce::Colours::black.withAlpha (0.5f));
                        g.setFont (font (letters ? juce::jmax (8.0f, key * 0.46f) : juce::jmax (7.0f, juce::jmin (h * 0.5f, 10.0f * s)), true));
                        g.drawText (caps (texts[(std::size_t) o]), cell.translated (0.0f, 1.0f).toNearestInt(), juce::Justification::centred, false);
                        g.setColour (juce::Colours::white);
                        g.drawText (caps (texts[(std::size_t) o]), cell.toNearestInt(), juce::Justification::centred, false);
                    }
                    break;
                }
                skin::valuePlate (g, r, radius::md);
                // (round 192b: in a low row the 1 px above and below gives way to the text, and the text has at most 85 % of its
                // button's height: the Vocoder's MIX stood out above and below)
                const auto tabFont = font (juce::jmax (8.0f, 10.0f * s), true);
                const auto gap = juce::jlimit (0.0f, 1.0f, (h - tabFont.getHeight() / 0.85f) * 0.5f);
                for (int o = 0; o < (int) labels.size(); ++o)
                {
                    const auto cell = (vertical ? juce::Rectangle<float> (r.getX(), r.getY() + h * (float) o, w, h)
                                                : juce::Rectangle<float> (r.getX() + w * (float) o, r.getY(), w, h)).reduced (1.0f, gap);
                    if (vertical) // a band selector (Maximus): the band's colour on the left edge
                    {
                        g.setColour (peqview::bandColour (o).withAlpha (o == chosen ? 1.0f : 0.45f));
                        g.fillRect (cell.withWidth (juce::jmax (2.0f, 3.0f * s)));
                    }
                    const auto litFill = vertical ? peqview::bandColour (o) : (fx.enabled ? accent : colour::textSecondary);
                    if (o == chosen)
                        skin::button (g, vertical ? cell.withTrimmedLeft (juce::jmax (2.0f, 3.0f * s)) : cell, true, false, litFill, radius::sm);
                    g.setColour (o != chosen ? colour::textSecondary
                                             : skin::litText (litFill));
                    // (round 190zp-a, text-fit gate: Horizon's "DOT…" / "TRIP…": the 7 px floor before any "…"; then the language's
                    // short form, "@knob caption: <English>", as for the captions: the Vocoder's "MODULATOR" in its third of 96)
                    auto tabText = caps (texts[(std::size_t) o]);
                    if (textcache::stringWidth (font (7.0f, true), tabText) > cell.getWidth())
                        if (const auto brief = ui::captionroom::shortForm (labels[(std::size_t) o].c_str()); brief.isNotEmpty())
                            tabText = caps (brief);
                    ui::drawFittingText (g, tabText, cell, juce::Justification::centred,
                                         tabFont.withHeight (juce::jmin (tabFont.getHeight(), juce::jmax (7.0f, cell.getHeight() * 0.85f))), 7.0f);
                }
                break;
            }

            case Item::toggle:
            {
                const auto on = (value >= 0.5f) != hasStyle (item, plugui::inverted) && ! hasStyle (item, plugui::momentary);
                // round 190zv: Distructor's switches light in their module kind's colour (FL's per-kind modules)
                const auto accent = kind == EffectKind::distructor && item.colour >= 0 ? peqview::bandColour (item.colour) : this->accent;
                if (kind == EffectKind::distructor && item.colour >= 0 && ! hasStyle (item, plugui::boxed)) // CENTER / SMOOTH: FL's
                {                                                                                          // round light, lit in that colour
                    const auto d = juce::jmin (r.getHeight() * 0.62f, 12.0f * s);
                    const auto led = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + 9.0f * s, r.getCentreY() });
                    g.setColour (juce::Colours::black.withAlpha (0.6f));
                    g.fillEllipse (led.expanded (1.5f * s));
                    const auto c = on && fx.enabled ? accent : accent.withSaturation (0.25f).darker (0.75f);
                    g.setGradientFill (juce::ColourGradient (c.brighter (0.4f), led.getX(), led.getY(), c.darker (0.3f), led.getRight(), led.getBottom(), false));
                    g.fillEllipse (led);
                    g.setColour (on && fx.enabled ? colour::textPrimary : colour::textSecondary);
                    if (item.label != nullptr)
                        ui::drawFittingText (g, caps (tr (item.label)), r.withTrimmedLeft (21.0f * s), juce::Justification::centredLeft, font (juce::jmax (8.0f, 9.5f * s), true), 7.0f);
                    break;
                }
                if (hasStyle (item, plugui::batToggle)) // round tp172d (slice 8): AUTO MAKEUP — a bat toggle, the caption above
                {                                        // (lit while on, lever up), OFF under it (lit while off)
                    const auto f = font (juce::jmax (8.0f, 10.5f * s * skin::captionScale()), true);
                    const auto line = juce::jmin (13.0f * s, r.getHeight() * 0.16f);
                    const auto top = r.withHeight (line * 2.0f);
                    g.setColour (on && fx.enabled ? accent : skin::captionColour());
                    if (item.label != nullptr)
                    {
                        g.setFont (f);
                        g.drawFittedText (caps (tr (item.label)), top.expanded (14.0f * s, 0.0f).toNearestInt(), juce::Justification::centredBottom, 2, 1.0f);
                    }
                    g.setColour (! on && fx.enabled ? accent : skin::captionColour());
                    ui::drawFittingText (g, caps (tr ("Off")), r.withTop (r.getBottom() - line), juce::Justification::centred, f, 7.0f);
                    const auto body = r.withTrimmedTop (line * 2.0f).withTrimmedBottom (line);
                    skin::batToggle (g, juce::Rectangle<float> (body.getHeight() * 0.38f, body.getHeight() * 0.38f).withCentre (body.getCentre()), on, hot, fx.enabled);
                    break;
                }
                if (hasStyle (item, plugui::boxed) || hasStyle (item, plugui::momentary)) // a small lit button with its letter (FL's T / L buttons)
                {
                    if (on)
                    {
                        const auto c = fx.enabled ? accent : colour::textSecondary;
                        g.setColour (c.withAlpha (0.3f));
                        g.fillRoundedRectangle (r.expanded (1.5f), radius::sm + 1.5f);
                        g.setGradientFill (juce::ColourGradient (c.brighter (0.2f), 0.0f, r.getY(), c.darker (0.15f), 0.0f, r.getBottom(), false));
                        g.fillRoundedRectangle (r, radius::sm);
                    }
                    else
                        skin::button (g, r, false, hot, accent, radius::sm);
                    g.setColour (on ? colour::onAccent : colour::textSecondary);
                    if (item.label != nullptr)
                        ui::drawFittingText (g, caps (tr (item.label)), r, juce::Justification::centred, font (juce::jmax (8.0f, r.getHeight() * 0.8f), true), 6.5f);
                    break;
                }
                if (skin::hwKeys() && hasStyle (item, plugui::captionAbove)) // round tp172d (look slice): Little AlterBoy's LINK —
                {                                                               // a small square key joined to its neighbours by a line, the caption under it
                    const auto k = juce::jmin (r.getHeight() * 0.5f, 22.0f * s);
                    const auto key = juce::Rectangle<float> (k, k).withCentre ({ r.getCentreX(), r.getY() + k * 0.5f + 2.0f * s });
                    g.setColour (juce::Colours::black.withAlpha (0.75f));
                    g.fillRect (juce::Rectangle<float> (r.getX(), key.getCentreY() - 1.0f * s, r.getWidth(), 2.0f * s));
                    skin::hwKey (g, key, on && fx.enabled, hot);
                    g.setColour (skin::captionColour().getAlpha() > 0 ? skin::captionColour() : colour::textPrimary);
                    if (item.label != nullptr)
                        ui::drawFittingText (g, caps (tr (item.label)), r.withTop (key.getBottom() + 3.0f * s), juce::Justification::centredTop,
                                             font (juce::jmax (8.0f, 10.0f * s * skin::captionScale()), true), 7.0f);
                    break;
                }
                if (skin::hwKeys()) // round tp172d: a square key (lit when on), its caption beside it
                {
                    const auto k = juce::jmin (r.getHeight(), 26.0f * s);
                    const auto key = juce::Rectangle<float> (k * 1.3f, k).withCentre ({ r.getX() + k * 0.65f, r.getCentreY() });
                    skin::hwKey (g, key, on && fx.enabled, hot);
                    g.setColour (on ? juce::Colours::white : juce::Colours::white.withAlpha (0.7f));
                    g.setFont (font (juce::jmax (7.0f, k * 0.4f), true));
                    lynx::textcache::drawFittedText (g, on ? tr ("ON") : tr ("OFF"), key.toNearestInt(), juce::Justification::centred, 1, 1.0f);
                    g.setColour (skin::captionColour().getAlpha() > 0 ? skin::captionColour() : colour::textPrimary);
                    if (item.label != nullptr)
                        ui::drawFittingText (g, caps (tr (item.label)), r.withTrimmedLeft (k * 1.3f + 6.0f * s), juce::Justification::centredLeft,
                                             font (juce::jmax (8.0f, 10.5f * s * skin::captionScale()), true), 7.0f);
                    break;
                }
                const auto box = juce::Rectangle<float> (16.0f * s, 9.0f * s).withCentre ({ r.getX() + 9.0f * s, r.getCentreY() });
                skin::switchPill (g, box, on, accent, fx.enabled);
                auto text = r.withTrimmedLeft (21.0f * s);
                const auto offLabel = skin::offLabelColour(); // round tp172c: a theme's own (readable on its panels)
                g.setColour (on ? (offLabel.isTransparent() || offLabel.getPerceivedBrightness() > 0.5f ? colour::textPrimary
                                                                                                          : offLabel.darker (0.6f)) // a light panel: lit = darker
                                 : (! offLabel.isTransparent() ? (hot ? offLabel.brighter (0.3f) : offLabel)
                                                                    : (hot ? colour::textSecondary : colour::textDisabled)));
                if (item.label != nullptr) // (round 190zp-a, text-fit gate: Edison's / Newtone's long switch names take the room to their right)
                {
                    const auto label = caps (tr (item.label));
                    const auto labelFont = font (juce::jmax (8.0f, 9.5f * s), true);
                    ui::drawFittingText (g, label, roomyCaption (item, text, juce::Justification::centredLeft, labelFont.withHeight (7.0f), label),
                                         juce::Justification::centredLeft, labelFont, 7.0f);
                }
                break;
            }

            case Item::stepper:
            {
                auto box = r;
                if (item.label != nullptr && ! hasStyle (item, plugui::noCaption))
                    caption (g, item, box.removeFromTop (12.0f * s));
                skin::valuePlate (g, box, radius::sm);
                if (hot)
                {
                    g.setColour (accent.withAlpha (0.5f));
                    g.drawRoundedRectangle (box.reduced (0.5f), radius::sm, 1.0f);
                }
                auto arrows = box.removeFromRight (juce::jmin (12.0f * s, box.getWidth() * 0.4f));
                g.setColour (colour::textSecondary);
                drawSmallArrow (g, arrows.removeFromTop (arrows.getHeight() * 0.5f), true);
                drawSmallArrow (g, arrows, false);
                g.setColour (colour::textPrimary);
                // (Love Philter's type box: FL's short names; the hint and the list keep the long ones; round 190zp-a: 7 px
                // before any "…")
                ui::drawFittingText (g, kind == EffectKind::lovePhilter && juce::String (item.param).endsWith (" type")
                                            ? juce::String (philter::typeShortName (juce::roundToInt (value * 11.0f)))
                                            : valueText (param, value),
                                     box, juce::Justification::centred, font (juce::jmax (8.0f, 11.0f * s), true), 7.0f);
                break;
            }

            case Item::display:
                paintDisplay (g, item, r, fx);
                if (limiterViewItem (item)) // round 190jd: the view switch in the display's corner
                    paintLimiterViewSwitch (g, item, fx);
                break;

            case Item::menu:
            {
                if (kind == EffectKind::flTransporter && param == transporter::sendParam) // the loops' send (round 167n)
                {
                    const auto target = flbasic::sendTrack (value);
                    g.setColour ((target > 0 ? accent : colour::accentMuted).withAlpha (hot ? 1.0f : 0.85f));
                    g.fillRoundedRectangle (r, radius::sm * s);
                    g.setColour (target > 0 ? colour::onAccent : colour::textSecondary);
                    // (round 190zp-a, text-fit gate: "Send to …" read as a cut text; LYNX's "..." for a choice still to make, and
                    // the 7 px floor before any "…" for a long insert name)
                    ui::drawFittingText (g, target > 0 ? tr ("Send to {0}", { juce::String (target) + "  " + insertName (target) }) : tr ("Send to") + "...",
                                         r.reduced (4.0f * s, 0.0f), juce::Justification::centred, font (juce::jmax (8.0f, 10.0f * s), true), 7.0f);
                    break;
                }
                if (kind == EffectKind::fruitySend) // the destination insert (FL's tinted box; "…" = none)
                {
                    const auto target = flbasic::sendTrack (value);
                    g.setColour ((target > 0 ? accent : colour::accentMuted).withAlpha (hot ? 1.0f : 0.85f));
                    g.fillRoundedRectangle (r, radius::sm * s);
                    g.setColour (target > 0 ? colour::onAccent : colour::textSecondary);
                    g.setFont (font (juce::jmax (8.0f, 9.0f * s), true));
                    if (target > 0)
                        g.drawFittedText (insertName (target), r.reduced (2.0f * s, 0.0f).toNearestInt(), juce::Justification::centred, 2, 1.0f);
                    else // (round 190zp-a: FL's "…" for none drawn as its three dots, not as a text the text-fit gate reads as cut)
                        for (int d = -1; d <= 1; ++d)
                        {
                            const auto dot = juce::jmax (1.5f, 1.6f * s);
                            g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre (r.getCentre().translated ((float) d * dot * 2.2f, dot)));
                        }
                    break;
                }
                const auto chosen = plugui::optionAt (item, value);
                if (hasStyle (item, plugui::plainMenu)) // round tp172d: the value as plain text (a click opens the menu)
                {
                    const auto labels = plugui::optionLabels (item);
                    auto t = chosen < (int) labels.size() ? optionText (item, labels, chosen) : valueText (param, value);
                    if (skin::lowerCaptions())
                        t = t.toLowerCase();
                    g.setColour (skin::captionColour().withAlpha (hot ? 0.85f : 0.55f));
                    {
                        const auto menuFont = font (juce::jmax (9.0f, r.getHeight() * 0.62f), false); // (round 190zp-a: 7 px, then room, before "…")
                        ui::drawFittingText (g, t, roomyCaption (item, r, juce::Justification::centredLeft, menuFont.withHeight (7.0f), t),
                                             juce::Justification::centredLeft, menuFont, 7.0f);
                    }
                    if (hot)
                        g.fillRect (juce::Rectangle<float> (r.getX(), r.getBottom() - 2.0f * s, juce::jmin (r.getWidth(), lynx::textcache::stringWidth (g.getCurrentFont(), t)), 1.0f * s));
                    break;
                }
                if (skin::ledReadouts() && hasStepArrows (item)) // round tp172d: EchoBoy's style display — a red LED window, step arrows left
                {
                    const auto labels = plugui::optionLabels (item);
                    const auto arrows = r.withWidth (14.0f * s);
                    for (const auto up : { true, false })
                    {
                        const auto half = up ? arrows.withTrimmedBottom (arrows.getHeight() * 0.5f) : arrows.withTrimmedTop (arrows.getHeight() * 0.5f);
                        skin::hwKey (g, half.reduced (1.0f * s), false, half.contains (mouseAt));
                        g.setColour (juce::Colours::white.withAlpha (0.85f));
                        drawSmallArrow (g, half.reduced (3.0f * s), up);
                    }
                    ledReadout (g, r.withTrimmedLeft (16.0f * s), chosen < (int) labels.size() ? optionText (item, labels, chosen) : valueText (param, value),
                                s, fx.enabled, juce::Justification::centredLeft);
                    break;
                }
                const auto off = chosen == 0 && kind == EffectKind::parametricEq;
                const auto tintedText = kind == EffectKind::distructor && item.colour >= 0; // round 190zv: FL's per-kind module text
                if (item.colour >= 0 && ! tintedText)
                {
                    const auto c = peqview::bandColour (item.colour);
                    g.setColour ((fx.enabled && ! off ? c : c.withSaturation (0.0f).darker (0.6f)).withAlpha (hot ? 1.0f : 0.85f));
                    g.fillRoundedRectangle (r, radius::sm * s);
                }
                else
                    skin::selector (g, r, hot, radius::md * s);
                g.setColour (colour::bg0);
                if (kind == EffectKind::parametricEq)
                    drawBandShape (g, r.reduced (2.0f * s, 4.0f * s), chosen);
                else
                {
                    // round 114: readable mode names (light on the control, bigger), arrows to step on wide menus
                    const auto labels = plugui::optionLabels (item);
                    auto textArea = r;
                    if (hasStepArrows (item))
                    {
                        const auto edge = 18.0f * s;
                        for (const auto left : { true, false })
                        {
                            const auto a = left ? r.withWidth (edge) : r.withLeft (r.getRight() - edge);
                            const auto c0 = a.getCentre();
                            juce::Path tri;
                            const auto h = 4.0f * s;
                            if (left) tri.addTriangle (c0.x + h * 0.7f, c0.y - h, c0.x + h * 0.7f, c0.y + h, c0.x - h * 0.7f, c0.y);
                            else tri.addTriangle (c0.x - h * 0.7f, c0.y - h, c0.x - h * 0.7f, c0.y + h, c0.x + h * 0.7f, c0.y);
                            g.setColour (a.contains (mouseAt) ? colour::textPrimary : colour::textSecondary);
                            g.fillPath (tri);
                        }
                        textArea = r.reduced (edge, 0.0f);
                    }
                    g.setColour (tintedText && fx.enabled ? peqview::bandColour (item.colour) : colour::textPrimary);
                    // (round 190zp-a, text-fit gate: the choice shown in a menu box takes the 7 px floor before any "…")
                    const auto menuFont = font (juce::jmax (9.0f, juce::jmin (12.0f * s, r.getHeight() * 0.55f)), true);
                    const auto show = [&] (const juce::String& t, juce::Rectangle<float> area) {
                        ui::drawFittingText (g, t, area, juce::Justification::centred, menuFont, 7.0f);
                    };
                    if (kind == EffectKind::lynxTune && param == lynxtune::scale && fx.params[lynxtune::moreScales] >= 0.25f)
                        show (tr (fx.params[lynxtune::moreScales] >= 0.75f ? "Diminished" : "Whole tone"), textArea);
                    else if (const auto extra = peakExtraShape (param, fx); extra != 0) // round 190kl: LYNX's extra LFO shape
                        show (tr (peakshapes::name (extra)), textArea);
                    else if (kind == EffectKind::hardwareInsert) // the device's channel names (round 164d)
                        show (valueText (param, value), textArea.reduced (4.0f * s, 0.0f));
                    else if (chosen < (int) labels.size() && kind == EffectKind::soundboard) // round 190zv: the list's own translation, as
                        show (optionTexts (item)[(std::size_t) chosen], textArea); // its menu shows
                    else if (chosen < (int) labels.size() && tintedText && item.y < 30.0f) // round 190zv: FL writes the module kind in capitals
                        show (caps (optionText (item, labels, chosen)), textArea); // (round 190zz-A: the choice's own translation)
                    else if (chosen < (int) labels.size())
                        show (optionText (item, labels, chosen), textArea);
                }
                break;
            }
        }
    }

    // round tp172d (slice 8): a rotary selector's knob (the lower part of its box, under the top option's word) and the
    // angle of option k of n (spread over ±75 degrees round the top)
    juce::Rectangle<float> selectorKnobArea (const LayoutItem& item) const
    {
        const auto r = rectOf (item);
        const auto d = juce::jmin (r.getWidth() * 0.44f, r.getHeight() - 26.0f * scale());
        return juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX(), r.getBottom() - d * 0.5f - 2.0f * scale() });
    }
    static float selectorAngle (int k, int n)
    {
        if (n <= 1) return 0.0f;
        const auto span = juce::degreesToRadians (150.0f);
        return -span * 0.5f + span * (float) k / (float) (n - 1);
    }

    // round tp172d (look slice): a red LED read-out (EchoBoy's time, tempo and style displays): a black window, a faint
    // ghost of unlit segments, the text in lit red
    static void ledReadout (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float s, bool enabled, juce::Justification j = juce::Justification::centred)
    {
        g.setColour (juce::Colour (0xff050505));
        g.fillRoundedRectangle (r, 2.0f * s);
        g.setColour (juce::Colour (0xff2a0a08));
        g.fillRoundedRectangle (r.reduced (2.0f * s), 1.5f * s);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f * s, 1.0f);
        juce::Font f (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jmax (8.0f, r.getHeight() * 0.62f), juce::Font::bold));
        g.setFont (f);
        const auto area = r.reduced (5.0f * s, 0.0f).toNearestInt();
        g.setColour (juce::Colour (0xffff3020).withAlpha (enabled ? 1.0f : 0.45f));
        lynx::textcache::drawFittedText (g, text, area, j, 1, 1.0f);
    }

    // a small drawing of an EQ band's response (peak, shelves, cuts, band-pass, notch)
    static void drawBandShape (juce::Graphics& g, juce::Rectangle<float> r, int type)
    {
        juce::Path p;
        const auto x0 = r.getX(), x1 = r.getRight(), xm = r.getCentreX(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY();
        switch (type)
        {
            case 1: p.startNewSubPath (x0, ym); p.quadraticTo (xm, y0 - (y1 - y0) * 0.3f, x1, ym); break;            // peak
            case 2: p.startNewSubPath (x0, y0); p.lineTo (xm - 2, y0); p.lineTo (xm + 2, ym); p.lineTo (x1, ym); break; // low shelf
            case 3: p.startNewSubPath (x0, ym); p.lineTo (xm - 2, ym); p.lineTo (xm + 2, y0); p.lineTo (x1, y0); break; // high shelf
            case 4: p.startNewSubPath (x0 + 2, y1); p.quadraticTo (xm - 1, y0, x1, y0); break;                          // low cut
            case 5: p.startNewSubPath (x0, y0); p.quadraticTo (xm + 1, y0, x1 - 2, y1); break;                          // high cut
            case 6: p.startNewSubPath (x0, y1); p.quadraticTo (xm, y0 - (y1 - y0) * 0.6f, x1, y1); break;                // band-pass
            case 7: p.startNewSubPath (x0, y0); p.quadraticTo (xm, y1 + (y1 - y0) * 0.6f, x1, y0); break;                // notch
            default: p.startNewSubPath (x0, ym); p.lineTo (x1, ym); break;                                             // off
        }
        g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // a small drawing of an LFO / oscillator wave named in English (false: not a wave name)
    static bool drawWaveGlyph (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        if (name != "Sine" && name != "Triangle" && name != "Square" && name != "Saw")
            return false;
        juce::Path p;
        constexpr int n = 32;
        for (int i = 0; i <= n; ++i)
        {
            const auto t = (float) i / (float) n;
            const auto y = name == "Sine" ? std::sin (t * juce::MathConstants<float>::twoPi)
                           : name == "Triangle" ? (t < 0.25f ? 4.0f * t : (t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f))
                           : name == "Square" ? (t < 0.5f ? 1.0f : -1.0f)
                                              : 2.0f * t - 1.0f;
            const juce::Point<float> pt { r.getX() + r.getWidth() * t, r.getCentreY() - r.getHeight() * 0.5f * y };
            if (i == 0)
                p.startNewSubPath (pt);
            else
                p.lineTo (pt);
        }
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return true;
    }

    static void drawSmallArrow (juce::Graphics& g, juce::Rectangle<float> r, bool up)
    {
        const auto c = r.getCentre();
        const auto w = juce::jmin (r.getWidth(), r.getHeight() * 2.0f) * 0.32f;
        juce::Path p;
        if (up)
            p.addTriangle (c.x - w, c.y + w * 0.5f, c.x + w, c.y + w * 0.5f, c.x, c.y - w * 0.5f);
        else
            p.addTriangle (c.x - w, c.y - w * 0.5f, c.x + w, c.y - w * 0.5f, c.x, c.y + w * 0.5f);
        g.fillPath (p);
    }

    // --- displays (graphs drawn from the parameters; FL's live analysers are not reproduced) -------------

    float param01 (const char* name) const { return valueOf (plugui::paramIndex (kind, name)); }

    // LYNX Tune's live display: the read-out on the left (note, cents, Hz, target, correction meter), the last 8 s of
    // sung (white) and corrected (accent) pitch on the right over the key's note lines
    void paintPitchDisplay (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx, bool readout = true)
    {
        using namespace theme;
        const auto s = scale();
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        auto noteText = [] (int n) { return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1); };

        std::vector<PitchPoint> history = pitchHistory;
        if (demoDisplays && history.empty()) // a sung phrase with vibrato and scoops, corrected toward the scale
            for (std::size_t i = 0; i < pitchHistoryLength; ++i)
            {
                const auto t = (float) i / 30.0f;
                const auto phrase = std::fmod (t, 2.7f);
                const auto base = t < 2.7f ? 64.0f : t < 5.4f ? 67.0f : 69.0f;
                const auto sung = phrase < 0.15f ? 0.0f : base - 0.6f * std::exp (-phrase * 5.0f) + 0.35f * std::sin (t * 20.0f) * juce::jmin (1.0f, phrase) + 0.18f;
                const auto shift = sung > 0.0f ? (base - sung) * (1.0f - std::exp (-phrase * 12.0f)) : 0.0f;
                history.push_back ({ sung, sung > 0.0f ? base : 0.0f, shift });
            }

        const auto last = history.empty() ? PitchPoint { 0.0f, 0.0f, 0.0f } : history.back();
        [[maybe_unused]] const auto voiced = last.sung > 0.5f;
        [[maybe_unused]] const auto ref = lynxtune::referenceHz (fx.params[(std::size_t) lynxtune::reference]);

        if (readout)
        {
            // --- read-out
            auto left = r.removeFromLeft (juce::jmin (176.0f * s, r.getWidth() * 0.34f)).reduced (8.0f * s, 6.0f * s);
            const auto noteArea = left.removeFromTop (left.getHeight() * 0.42f);
            g.setFont (font (juce::jmax (12.0f, 34.0f * s), true));
            g.setColour (voiced ? colour::textPrimary : colour::textDisabled);
            const auto nearest = (int) std::lround (last.sung);
            g.drawText (voiced ? noteText (nearest) : juce::String ("--"), noteArea.withTrimmedRight (noteArea.getWidth() * 0.4f), juce::Justification::centredLeft);
            g.setFont (font (juce::jmax (8.0f, 12.0f * s)));
            g.setColour (colour::textSecondary);
            if (voiced)
            {
                const auto cents = (int) std::lround ((last.sung - (float) nearest) * 100.0f);
                const auto hzNow = ref * std::exp2 ((last.sung - 69.0f) / 12.0f);
                const auto side = noteArea.withTrimmedLeft (noteArea.getWidth() * 0.6f);
                g.drawText ((cents > 0 ? "+" : "") + juce::String (cents) + " c", side.withHeight (side.getHeight() * 0.5f), juce::Justification::bottomLeft);
                g.drawText (juce::String (hzNow, 1) + " Hz", side.withTrimmedTop (side.getHeight() * 0.5f), juce::Justification::topLeft);
            }
            auto row = [&] (const juce::String& caption, const juce::String& value, juce::Colour c) {
                auto line = left.removeFromTop (juce::jmax (12.0f, 18.0f * s));
                g.setColour (colour::textDisabled);
                g.setFont (font (juce::jmax (7.0f, 10.0f * s), true));
                g.drawText (caption, line, juce::Justification::centredLeft);
                g.setColour (c);
                g.setFont (font (juce::jmax (8.0f, 12.0f * s), true));
                g.drawText (value, line, juce::Justification::centredRight);
            };
            row (caps (tr ("Target")), voiced && last.target > 0.5f ? noteText ((int) std::lround (last.target)) : juce::String ("--"), accent);
            const auto corrCents = (int) std::lround (last.shift * 100.0f);
            row (caps (tr ("Correction")), voiced ? (corrCents > 0 ? "+" : "") + juce::String (corrCents) + " c" : juce::String ("--"), colour::textPrimary);
            // the correction meter: ±100 cents from the centre
            auto bar = left.removeFromTop (juce::jmax (6.0f, 9.0f * s)).reduced (0.0f, 1.0f);
            skin::valuePlate (g, bar, radius::sm);
            g.setColour (colour::gridBar);
            g.drawVerticalLine ((int) bar.getCentreX(), bar.getY() - 2.0f, bar.getBottom() + 2.0f);
            if (voiced)
            {
                const auto amount = juce::jlimit (-1.0f, 1.0f, last.shift);
                const auto x0 = bar.getCentreX(), x1 = bar.getCentreX() + bar.getWidth() * 0.5f * amount;
                g.setColour ((fx.enabled ? accent : colour::textDisabled).withAlpha (0.9f));
                g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (x0, x1), bar.getY(), std::abs (x1 - x0) + 1.0f, bar.getHeight()), radius::sm);
            }

        }

        // --- graph
        auto graph = r.reduced (6.0f * s, 6.0f * s);
        skin::well (g, graph, radius::md * s, fx.enabled ? accent : juce::Colours::transparentBlack);
        // vertical range: ±7 semitones around the recent pitch (follows the voice)
        float centre = 0.0f;
        int count = 0;
        for (auto i = history.size() > 60 ? history.size() - 60 : 0; i < history.size(); ++i)
            if (history[i].sung > 0.5f) { centre += history[i].sung; ++count; }
        centre = count > 0 ? std::round (centre / (float) count) : (displayCentre > 0.0f ? displayCentre : 60.0f);
        displayCentre = displayCentre <= 0.0f ? centre : displayCentre + 0.15f * (centre - displayCentre);
        const auto span = 7.5f;
        auto yFor = [&] (float note) { return graph.getCentreY() - (note - displayCentre) / span * graph.getHeight() * 0.5f; };
        // note lanes: the scale's notes brighter, C labelled
        const auto mask = vocal::scaleMask ((vocal::Scale) lynxtune::scaleIndex (fx.params[(std::size_t) lynxtune::scale]),
                                            lynxtune::keyIndex (fx.params[(std::size_t) lynxtune::key]), 0xfff);
        g.saveState();
        g.reduceClipRegion (graph.toNearestInt());
        g.setFont (font (juce::jmax (7.0f, 9.0f * s)));
        for (int n = (int) std::floor (displayCentre - span) - 1; n <= (int) std::ceil (displayCentre + span) + 1; ++n)
        {
            const auto inScale = ((mask >> (((n % 12) + 12) % 12)) & 1) != 0;
            const auto on = fx.params[(std::size_t) (lynxtune::noteC + ((n % 12) + 12) % 12)] >= 0.5f;
            const auto y = yFor ((float) n);
            g.setColour (inScale && on ? colour::gridBar : colour::gridStep);
            g.drawHorizontalLine ((int) y, graph.getX(), graph.getRight());
            if (inScale && on)
            {
                g.setColour (colour::textDisabled);
                g.drawText (noteText (n), juce::Rectangle<float> (graph.getX() + 3.0f, y - 7.0f, 30.0f * s, 12.0f), juce::Justification::centredLeft);
            }
        }
        // the curves, newest on the right
        const auto stepX = graph.getWidth() / (float) (pitchHistoryLength - 1);
        const auto x0 = graph.getRight() - stepX * (float) (history.size() - 1);
        for (int which = 0; which < 2; ++which)
        {
            juce::Path p;
            bool open = false;
            for (std::size_t i = 0; i < history.size(); ++i)
            {
                const auto& h = history[i];
                if (h.sung <= 0.5f) { open = false; continue; }
                const auto x = x0 + stepX * (float) i;
                const auto y = yFor (which == 0 ? h.sung : h.sung + h.shift);
                if (! open) p.startNewSubPath (x, y);
                else p.lineTo (x, y);
                open = true;
            }
            if (which == 0)
            {
                g.setColour (colour::textSecondary.withAlpha (0.8f));
                g.strokePath (p, juce::PathStrokeType (1.2f * s));
            }
            else
            {
                skin::glowStroke (g, p, fx.enabled ? accent : colour::textDisabled, 2.0f * s, fx.enabled ? 1.0f : 0.0f);
                // round 126: the newest corrected pitch as a lit bead
                if (fx.enabled && ! history.empty() && history.back().sung > 0.5f)
                {
                    const juce::Point<float> head { x0 + stepX * (float) (history.size() - 1), yFor (history.back().sung + history.back().shift) };
                    skin::bloom (g, head, 14.0f * s, accent, 0.6f);
                    g.setColour (juce::Colours::white);
                    g.fillEllipse (juce::Rectangle<float> (5.0f * s, 5.0f * s).withCentre (head));
                }
            }
        }
        g.restoreState();
        if (history.empty() || std::none_of (history.begin(), history.end(), [] (const PitchPoint& h) { return h.sung > 0.5f; }))
        {
            g.setColour (colour::textDisabled);
            g.setFont (font (juce::jmax (8.0f, 12.0f * s)));
            g.drawText (tr ("Play a voice or an instrument through the insert to see its pitch"), graph, juce::Justification::centred, true);
        }
        // legend
        g.setFont (font (juce::jmax (7.0f, 9.0f * s)));
        g.setColour (colour::textSecondary);
        g.drawText (tr ("input"), graph.removeFromTop (14.0f * s).removeFromRight (120.0f * s).withTrimmedRight (6.0f), juce::Justification::centredLeft);
        g.setColour (accent);
        g.drawText (tr ("corrected"), graph.withHeight (14.0f * s).withY (graph.getY() - 14.0f * s).removeFromRight (64.0f * s), juce::Justification::centredLeft);
    }

    // LYNX Tune's correction meter (round 120, the centre of the auto-mode workflow): a ring of segments from −100 to
    // +100 cents lit from the top toward the correction being applied, the target note's name in the middle and the
    // sung pitch's offset under it
    void paintPitchRing (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        PitchPoint last { 0.0f, 0.0f, 0.0f };
        if (tuneHold)
            last = holdPoint; // HOLD: the read-out frozen where it was clicked (round 128)
        else if (! pitchHistory.empty())
            last = pitchHistory.back();
        else if (demoDisplays)
            last = { 63.62f, 64.0f, 0.38f };
        const auto voiced = last.sung > 0.5f;
        const auto side = juce::jmin (r.getWidth(), r.getHeight());
        auto dial = r.withSizeKeepingCentre (side, side).reduced (4.0f * s);
        const auto c = dial.getCentre();
        const auto outer = dial.getWidth() * 0.5f, inner = outer * 0.74f;
        // round 126: the ring is the hero of the editor: a bloom of the accent behind it (stronger with the
        // correction), a deep bezel, a lit glass face
        const auto voicedCorr = voiced ? juce::jmin (1.0f, std::abs (last.shift)) : 0.0f;
        if (fx.enabled)
            skin::bloom (g, c, outer * 1.55f, accent, 0.5f + 0.3f * voicedCorr);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (dial.expanded (3.0f).translated (0.0f, 2.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3e48), c.x, dial.getY() - 3.0f, juce::Colour (0xff111216), c.x, dial.getBottom() + 3.0f, false));
        g.fillEllipse (dial.expanded (3.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050608), 0.0f, dial.getY(), juce::Colour (0xff121319), 0.0f, dial.getBottom(), false));
        g.fillEllipse (dial);
        if (fx.enabled && ! skin::reducedEffects())
        {
            juce::ColourGradient face (accent.withAlpha (0.10f + 0.12f * voicedCorr), c.x, c.y, accent.withAlpha (0.0f), c.x + inner, c.y, true);
            g.setGradientFill (face);
            g.fillEllipse (juce::Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (c));
        }
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (dial.reduced (0.5f), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawEllipse (juce::Rectangle<float> (inner * 2.0f - 6.0f, inner * 2.0f - 6.0f).withCentre (c), 1.0f);
        // 50 segments over 300° (−100 … +100 c), the top = 0
        constexpr int segments = 50;
        const auto sweep = juce::MathConstants<float>::pi * 5.0f / 3.0f;
        const auto corr = juce::jlimit (-1.0f, 1.0f, voiced ? last.shift : 0.0f);
        for (int k = 0; k < segments; ++k)
        {
            const auto u = ((float) k + 0.5f) / (float) segments * 2.0f - 1.0f; // −1 … +1
            const auto a = u * sweep * 0.5f;
            const auto lit = voiced && ((corr > 0.0f && u > 0.0f && u <= corr) || (corr < 0.0f && u < 0.0f && u >= corr));
            juce::Path seg;
            const auto w = sweep / (float) segments * 0.35f;
            seg.addCentredArc (c.x, c.y, (outer + inner) * 0.5f, (outer + inner) * 0.5f, 0.0f, a - w, a + w, true);
            const auto tipSeg = lit && std::abs (u) + 1.0f / (float) segments > std::abs (corr);
            if (lit && fx.enabled && ! skin::reducedEffects()) // a lit segment glows
            {
                g.setColour (accent.withAlpha (0.16f));
                g.strokePath (seg, juce::PathStrokeType ((outer - inner) * 1.5f));
                g.setColour (accent.withAlpha (0.3f));
                g.strokePath (seg, juce::PathStrokeType ((outer - inner) * 1.05f));
            }
            // lit: brighter toward the tip of the correction (the tip white-hot); unlit: dim glass LEDs
            const auto litColour = accent.interpolatedWith (juce::Colours::white, tipSeg ? 0.55f : 0.12f * std::abs (u));
            g.setColour (lit ? (fx.enabled ? litColour : colour::textDisabled) : juce::Colour (0xff22252c));
            g.strokePath (seg, juce::PathStrokeType ((outer - inner) * 0.8f));

        }
        g.setColour (colour::gridBar);
        g.drawLine (c.x, c.y - outer, c.x, c.y - inner, 1.5f);
        // scale marks
        g.setFont (font (juce::jmax (7.0f, 9.0f * s)));
        g.setColour (colour::textDisabled);
        for (const int m : { -100, -50, 0, 50, 100 })
        {
            const auto a = (float) m / 100.0f * sweep * 0.5f;
            const auto rr = outer + 9.0f * s;
            const juce::Point<float> pt { c.x + rr * std::sin (a), c.y - rr * std::cos (a) };
            g.drawText ((m > 0 ? "+" : "") + juce::String (m), juce::Rectangle<float> (28.0f * s, 12.0f * s).withCentre (pt), juce::Justification::centred);
        }
        // the note and the offset
        const auto target = (int) std::lround (last.target);
        g.setFont (font (juce::jmax (14.0f, inner * 0.66f), true));
        {
            const auto noteBox = juce::Rectangle<float> (inner * 1.6f, inner * 0.8f).withCentre (c.translated (0.0f, -inner * 0.08f));
            const auto noteName = voiced && last.target > 0.5f ? juce::String (names[((target % 12) + 12) % 12]) : juce::String ("--");
            if (voiced && fx.enabled && ! skin::reducedEffects()) // the note glows
            {
                g.setColour (accent.withAlpha (0.2f));
                for (const auto& o : { juce::Point<float> { -2.0f, 0.0f }, { 2.0f, 0.0f }, { 0.0f, -2.0f }, { 0.0f, 2.0f } })
                    g.drawText (noteName, noteBox.translated (o.x, o.y), juce::Justification::centred);
            }
            g.setColour (voiced ? (fx.enabled ? accent.interpolatedWith (juce::Colours::white, 0.3f) : colour::textSecondary) : colour::textDisabled);
            g.drawText (noteName, noteBox, juce::Justification::centred);
        }
        g.setFont (font (juce::jmax (8.0f, 11.0f * s)));
        g.setColour (colour::textSecondary);
        if (voiced)
        {
            const auto cents = (int) std::lround ((last.sung - (float) target) * 100.0f);
            g.drawText ((cents > 0 ? "+" : "") + juce::String (cents) + " c  " + juce::String (target / 12 - 1),
                        juce::Rectangle<float> (inner * 1.4f, 16.0f * s).withCentre (c.translated (0.0f, inner * 0.5f)), juce::Justification::centred);
        }
        else
            g.drawText (tr ("no pitch"), juce::Rectangle<float> (inner * 1.4f, 16.0f * s).withCentre (c.translated (0.0f, inner * 0.5f)), juce::Justification::centred);
        // HOLD (round 128): click the meter to freeze its read-out
        g.setFont (font (juce::jmax (7.0f, 9.0f * s), true));
        g.setColour (tuneHold ? accent : colour::textDisabled);
        g.drawText (tr ("HOLD"), juce::Rectangle<float> (inner, 12.0f * s).withCentre (c.translated (0.0f, inner * 0.78f)), juce::Justification::centred);
    }

    // --- LYNX Tune's keyboard (round 128; round 147: the Waves Tune Real-Time role's keyboard) ----------------------
    // A key edits its note name in every octave (the reference's Group Octaves, always on here): in BYPASS mode it
    // switches "pass uncorrected" (still a target, no correction), in REMOVE mode a click cycles the note's status like
    // the reference's — legal → illegal (to the nearest legal note) → illegal, pitch up → illegal, pitch down → legal.
    // LATCH off = the edit lasts only while the key is held (live use). Round 147: the view's navigation (− / + = fewer
    // / more octaves, ◀ / ▶ = scroll), the range bar over the keys (click or drag near a boundary: the notes outside
    // the range pass uncorrected), the range presets and Reset scale.
    int tuneFirstOctave = 2, tuneShownOctaves = 4; // the view: C2 … B5 by default (the editor's own, not saved)
    int tuneRangeDrag = -1;                       // 0 = the low boundary, 1 = the high one
    int tuneSendFlash = 0;                        // round 150: Send lit for a few repaints after a click
    enum TuneButton { tbBypass, tbRemove, tbReset, tbRange0, tbZoomOut = tbRange0 + lynxtune::rangePresets, tbZoomIn, tbLeft, tbRight, tbLatch,
                      tbSend, tbReceive, tbGroup, tbCount }; // round 150: Send / Receive; round 152: Group octaves
    juce::Rectangle<float> tuneKeysStrip (juce::Rectangle<float> r) const { return r.withHeight (22.0f * scale()); }
    juce::Rectangle<float> tuneKeysBed (juce::Rectangle<float> r) const { return r.withTrimmedTop (36.0f * scale()).reduced (2.0f * scale(), 2.0f * scale()); }
    juce::Rectangle<float> tuneRangeBar (juce::Rectangle<float> r) const
    {
        const auto s = scale();
        const auto bed = tuneKeysBed (r);
        return { bed.getX(), bed.getY() - 10.0f * s, bed.getWidth(), 8.0f * s };
    }
    juce::Rectangle<float> tuneModeButton (juce::Rectangle<float> r, int which) const
    {
        const auto s = scale();
        const auto strip = tuneKeysStrip (r).reduced (2.0f * s, 2.0f * s);
        auto at = [&] (float x, float w) { return juce::Rectangle<float> (strip.getX() + x * s, strip.getY(), w * s, strip.getHeight()); };
        // round 152: narrower buttons so Group octaves fits left of LATCH
        if (which == tbBypass) return at (0.0f, 58.0f);
        if (which == tbRemove) return at (62.0f, 58.0f);
        if (which == tbReset) return at (124.0f, 44.0f);
        if (which == tbSend) return at (172.0f, 40.0f);    // round 150
        if (which == tbReceive) return at (216.0f, 50.0f);
        if (which >= tbRange0 && which < tbZoomOut) return at (270.0f + 42.0f * (float) (which - tbRange0), 40.0f);
        if (which >= tbZoomOut && which <= tbRight) return at (568.0f + 22.0f * (float) (which - tbZoomOut), 20.0f);
        if (which == tbGroup) return at (658.0f, 46.0f); // round 152
        return strip.withLeft (strip.getRight() - 62.0f * s); // LATCH
    }
    int tuneVisibleWhites() const { return 7 * tuneShownOctaves; }
    int tuneFirstNote() const { return 12 * (tuneFirstOctave + 1); } // MIDI note of the first C shown (C4 = 60)
    float tuneNoteX (juce::Rectangle<float> bed, int note) const     // the left edge of a note's white key column
    {
        static const int whiteOf[12] { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
        const auto rel = note - tuneFirstNote();
        const auto oct = (int) std::floor ((double) rel / 12.0);
        const auto w = 7 * oct + whiteOf[((rel % 12) + 12) % 12];
        return bed.getX() + bed.getWidth() * (float) w / (float) tuneVisibleWhites();
    }
    // the MIDI note of the key under p, −1 = none
    int tuneKeyAt (juce::Rectangle<float> r, juce::Point<float> p) const
    {
        const auto bed = tuneKeysBed (r);
        if (! bed.contains (p))
            return -1;
        static const int whitePc[7] { 0, 2, 4, 5, 7, 9, 11 };
        const auto n = tuneVisibleWhites();
        const auto ww = bed.getWidth() / (float) n;
        if (p.y < bed.getY() + bed.getHeight() * 0.6f) // black keys first (on top)
            for (int w = 0; w < n; ++w)
            {
                const auto pc = whitePc[w % 7];
                if (pc == 4 || pc == 11)
                    continue;
                const auto bx = bed.getX() + ww * (float) (w + 1) - ww * 0.3f;
                if (p.x >= bx && p.x < bx + ww * 0.6f)
                    return tuneFirstNote() + 12 * (w / 7) + pc + 1;
            }
        const auto w = juce::jlimit (0, n - 1, (int) ((p.x - bed.getX()) / ww));
        return tuneFirstNote() + 12 * (w / 7) + whitePc[w % 7];
    }
    // the note under x in the range bar (the nearest white-key column), clamped to the view
    int tuneNoteAtX (juce::Rectangle<float> r, float x) const
    {
        const auto bed = tuneKeysBed (r);
        static const int whitePc[7] { 0, 2, 4, 5, 7, 9, 11 };
        const auto n = tuneVisibleWhites();
        const auto w = juce::jlimit (0, n - 1, (int) ((x - bed.getX()) / (bed.getWidth() / (float) n)));
        return tuneFirstNote() + 12 * (w / 7) + whitePc[w % 7];
    }
    void paintTuneKeys (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const auto& p = fx.params;
        const auto sc = (vocal::Scale) lynxtune::effectiveScale (p[lynxtune::scale], p[lynxtune::moreScales]);
        const auto inScale = vocal::scaleMask (sc, lynxtune::keyIndex (p[lynxtune::key]), 0xfff);
        const auto lowNote = lynxtune::rangeNote (p[lynxtune::rangeLow]), highNote = lynxtune::rangeNote (p[lynxtune::rangeHigh]);
        // the strip: modes, Reset scale, the range presets, the view's navigation, latch
        for (int b = 0; b < tbCount; ++b)
        {
            const auto br = tuneModeButton (r, b);
            bool lit = false;
            juce::String name;
            if (b == tbBypass) { lit = ! tuneRemove; name = tr ("Bypass"); }
            else if (b == tbRemove) { lit = tuneRemove; name = tr ("Remove"); }
            else if (b == tbReset) name = tr ("Reset");
            else if (b == tbSend) { lit = tuneSendFlash > 0; name = tr ("Send"); }
            else if (b == tbReceive) { lit = p[lynxtune::receiveScale] >= 0.5f; name = tr ("Receive"); }
            else if (b == tbGroup) { lit = lynxtune::groupOctavesOn (p.data()); name = tr ("Group"); }
            else if (b >= tbRange0 && b < tbZoomOut)
            {
                const auto [lo, hi] = lynxtune::rangePresetNotes (b - tbRange0);
                lit = lo == lowNote && hi == highNote;
                name = tr (lynxtune::rangePresetName (b - tbRange0));
            }
            else if (b == tbZoomOut) name = "-";
            else if (b == tbZoomIn) name = "+";
            else if (b == tbLeft) name = "<";
            else if (b == tbRight) name = ">";
            else { lit = tuneLatch; name = tr ("Latch"); }
            skin::button (g, br, lit, br.contains (mouseAt), b == tbBypass ? juce::Colour (0xffe0a040) : accent, radius::sm * s);
            g.setColour (lit ? skin::litText (b == tbBypass ? juce::Colour (0xffe0a040) : accent) : colour::textSecondary);
            g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
            g.drawText (name, br, juce::Justification::centred);
        }
        // the range bar: the notes inside the range lit, the two boundaries as handles
        const auto bed = tuneKeysBed (r);
        {
            const auto rb = tuneRangeBar (r);
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (rb, 2.0f * s);
            const auto x0 = juce::jlimit (rb.getX(), rb.getRight(), tuneNoteX (bed, lowNote));
            const auto x1 = juce::jlimit (rb.getX(), rb.getRight(), tuneNoteX (bed, highNote + 1));
            if (x1 > x0)
            {
                g.setColour (accent.withAlpha (fx.enabled ? 0.55f : 0.25f));
                g.fillRoundedRectangle (juce::Rectangle<float> (x0, rb.getY(), x1 - x0, rb.getHeight()), 2.0f * s);
            }
            g.setColour (colour::textPrimary);
            for (const auto x : { x0, x1 })
                if (x > rb.getX() && x < rb.getRight())
                    g.fillRect (juce::Rectangle<float> (3.0f * s, rb.getHeight() + 4.0f * s).withCentre ({ x, rb.getCentreY() }));
        }
        // keys
        const auto n = tuneVisibleWhites();
        const auto ww = bed.getWidth() / (float) n;
        static const int whitePc[7] { 0, 2, 4, 5, 7, 9, 11 };
        const auto sungNote = pitchHistory.empty() || pitchHistory.back().sung < 0.5f ? -1 : (int) std::lround (pitchHistory.back().target);
        // round 152: each key's status in effect (its own when Group octaves is off)
        const auto mask = tuneMask (p);
        auto status = [&] (int note) { return lynxtune::noteStatus (p.data(), note, mask); };
        auto legalNote = [&] (int note) { const auto st = status (note); return st == lynxtune::KeyStatus::legal || st == lynxtune::KeyStatus::bypass; };
        auto keyColour = [&] (int note, bool black) {
            const auto bypassed = status (note) == lynxtune::KeyStatus::bypass;
            auto c = black ? juce::Colour (0xff1c1e24) : juce::Colour (0xffd9dbe0);
            if (! legalNote (note))
                c = black ? juce::Colour (0xff101114) : juce::Colour (0xff5a5d66); // removed / not in the scale
            else if (bypassed)
                c = black ? juce::Colour (0xff6b4d16) : juce::Colour (0xffe6be6e);
            if (note < lowNote || note > highNote) // outside the range: passes uncorrected
                c = c.interpolatedWith (colour::bg0, 0.55f);
            return c;
        };
        auto mark = [&] (juce::Rectangle<float> k, int note) {
            const auto pc = note % 12;
            const auto inRange = note >= lowNote && note <= highNote;
            const auto st = status (note);
            const bool own = ! lynxtune::groupOctavesOn (p.data()) && lynxtune::keyOverride (p.data(), note) != lynxtune::KeyStatus::follow;
            if (legalNote (note) && fx.enabled && inRange) // a target: the accent line at the key's top
            {
                g.setColour (st == lynxtune::KeyStatus::bypass ? juce::Colour (0xffe0a040) : accent);
                g.fillRect (k.withHeight (3.0f * s));
            }
            if (own) // round 152: a key with its own status (Group octaves off): an outline
            {
                g.setColour (accent.withAlpha (0.8f));
                g.drawRoundedRectangle (k.reduced (1.0f * s), 2.0f * s, 1.2f * s);
            }
            if (! legalNote (note))
            {
                const auto dir = st == lynxtune::KeyStatus::removedUp ? lynxtune::NoteDir::up
                                 : (st == lynxtune::KeyStatus::removedDown ? lynxtune::NoteDir::down : lynxtune::NoteDir::nearest);
                const auto x = juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ k.getCentreX(), k.getY() + 10.0f * s });
                g.setColour (accent.withAlpha (0.9f));
                if (dir != lynxtune::NoteDir::nearest) // illegal, pitch up / down: an arrow
                {
                    juce::Path a;
                    const auto up = dir == lynxtune::NoteDir::up;
                    a.addTriangle (x.getX(), up ? x.getBottom() : x.getY(), x.getRight(), up ? x.getBottom() : x.getY(), x.getCentreX(), up ? x.getY() : x.getBottom());
                    g.fillPath (a);
                }
                else if (((inScale >> pc) & 1u) != 0 || own) // removed by hand: a cross
                {
                    g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.5f * s);
                    g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.5f * s);
                }
            }
            if (note == sungNote && fx.enabled)
            {
                g.setColour (accent.withAlpha (0.55f));
                g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ k.getCentreX(), k.getBottom() - 9.0f * s }));
            }
        };
        for (int w = 0; w < n; ++w)
        {
            const auto note = tuneFirstNote() + 12 * (w / 7) + whitePc[w % 7];
            const auto k = juce::Rectangle<float> (bed.getX() + ww * (float) w, bed.getY(), ww - 1.0f, bed.getHeight());
            g.setColour (keyColour (note, false));
            g.fillRoundedRectangle (k, 2.0f * s);
            mark (k, note);
            if (note % 12 == 0)
            {
                g.setColour (juce::Colour (0xff3a3d45));
                g.setFont (font (juce::jmax (7.0f, 9.0f * s)));
                g.drawText ("C" + juce::String (note / 12 - 1), k.withTrimmedBottom (2.0f * s).withTop (k.getBottom() - 14.0f * s), juce::Justification::centred);
            }
        }
        for (int w = 0; w < n; ++w)
        {
            const auto pc = whitePc[w % 7];
            if (pc == 4 || pc == 11)
                continue;
            const auto note = tuneFirstNote() + 12 * (w / 7) + pc + 1;
            const auto k = juce::Rectangle<float> (bed.getX() + ww * (float) (w + 1) - ww * 0.3f, bed.getY(), ww * 0.6f, bed.getHeight() * 0.6f);
            g.setColour (keyColour (note, true));
            g.fillRoundedRectangle (k, 2.0f * s);
            mark (k, note);
        }
    }
    void tuneSetRangeAt (juce::Rectangle<float> r, float x, bool pickNearer)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        const auto note = tuneNoteAtX (r, x);
        const auto lo = lynxtune::rangeNote (fx->params[lynxtune::rangeLow]), hi = lynxtune::rangeNote (fx->params[lynxtune::rangeHigh]);
        if (pickNearer)
            tuneRangeDrag = std::abs (note - lo) <= std::abs (note - hi) ? 0 : 1;
        if (tuneRangeDrag == 0)
            setParams ({ { lynxtune::rangeLow, lynxtune::rangeNoteValue (juce::jmin (note, hi)) } });
        else if (tuneRangeDrag == 1)
            setParams ({ { lynxtune::rangeHigh, lynxtune::rangeNoteValue (juce::jmax (note, lo)) } });
        const auto shown = tuneRangeDrag == 0 ? lynxtune::rangeLow : lynxtune::rangeHigh;
        ui::showValueTip (*this, tuneRangeBar (r).toNearestInt(), tr ("Range") + " " + juce::String (lynxtune::paramText (shown, current()->params[(std::size_t) shown])));
    }
    // round 152: the pitch classes that are targets (the scale on the key, minus the notes switched off)
    static std::uint16_t tuneMask (const EffectParams& p)
    {
        std::uint16_t notes = 0;
        for (int k = 0; k < 12; ++k)
            if (p[(std::size_t) (lynxtune::noteC + k)] >= 0.5f) notes = (std::uint16_t) (notes | (1u << k));
        const auto sc = (vocal::Scale) lynxtune::effectiveScale (p[lynxtune::scale], p[lynxtune::moreScales]);
        return (std::uint16_t) (vocal::scaleMask (sc, lynxtune::keyIndex (p[lynxtune::key]), notes) & notes);
    }
    void tuneKeyClick (juce::Rectangle<float> r, juce::Point<float> at)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        for (int b = 0; b < tbCount; ++b)
            if (tuneModeButton (r, b).contains (at))
            {
                if (b == tbLatch)
                    tuneLatch = ! tuneLatch;
                else if (b == tbSend) // round 150: this scale to every other LYNX Tune with Receive on
                {
                    if (! node.locate) // (round 191ad: a Patcher node has no mixer slot to send from)
                        engine.editSong ([t = track, sl = slot] (Song& song) { lynxtune::sendScaleToAll (song, t, sl); });
                    tuneSendFlash = 8;
                }
                else if (b == tbReceive) // on: take the scale sent last now, and the ones sent later
                {
                    const bool nowOn = fx->params[lynxtune::receiveScale] < 0.5f;
                    std::vector<std::pair<int, float>> c { { lynxtune::receiveScale, nowOn ? 1.0f : 0.0f } };
                    lynxtune::SharedScale sh;
                    if (nowOn && lynxtune::publishedScale (sh))
                        for (std::size_t i = 0; i < sh.values.size(); ++i)
                            c.push_back ({ lynxtune::sharedScaleList()[i], sh.values[i] });
                    setParams (c);
                }
                else if (b == tbBypass || b == tbRemove)
                    tuneRemove = b == tbRemove;
                else if (b == tbGroup) // round 152: Group octaves on / off (the keys' own statuses are kept)
                    setParams ({ { lynxtune::groupOctaves, lynxtune::groupOctavesOn (fx->params.data()) ? 0.0f : 1.0f } });
                else if (b == tbReset) // every note of the scale legal again, nothing bypassed, no direction
                {
                    std::vector<std::pair<int, float>> c;
                    for (int k = 0; k < lynxtune::keyMapParams; ++k) // round 152: and no key of its own
                        c.push_back ({ lynxtune::keyMap1 + k, 0.0f });
                    for (int k = 0; k < 12; ++k)
                    {
                        c.push_back ({ lynxtune::noteC + k, 1.0f });
                        c.push_back ({ lynxtune::bypassC + k, 0.0f });
                        c.push_back ({ lynxtune::noteDirC + k, 0.0f });
                    }
                    setParams (c);
                }
                else if (b >= tbRange0 && b < tbZoomOut)
                {
                    // a range preset: the keyboard's range, and the detector's input type that covers it
                    const auto k = b - tbRange0;
                    const auto [lo, hi] = lynxtune::rangePresetNotes (k);
                    std::vector<std::pair<int, float>> c { { lynxtune::rangeLow, lynxtune::rangeNoteValue (lo) }, { lynxtune::rangeHigh, lynxtune::rangeNoteValue (hi) } };
                    static constexpr float inputType[lynxtune::rangePresets] { 2.0f / 3.0f, 2.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f, 0.0f, 0.0f, -1.0f };
                    if (inputType[k] >= 0.0f)
                        c.push_back ({ lynxtune::range, inputType[k] });
                    setParams (c);
                }
                else if (b == tbZoomOut) tuneShownOctaves = juce::jmin (7, tuneShownOctaves + 1);
                else if (b == tbZoomIn) tuneShownOctaves = juce::jmax (2, tuneShownOctaves - 1);
                else if (b == tbLeft) tuneFirstOctave = juce::jmax (0, tuneFirstOctave - 1);
                else if (b == tbRight) tuneFirstOctave = juce::jmin (9 - tuneShownOctaves, tuneFirstOctave + 1);
                tuneFirstOctave = juce::jlimit (0, juce::jmax (0, 9 - tuneShownOctaves), tuneFirstOctave);
                repaint();
                return;
            }
        if (tuneRangeBar (r).expanded (0.0f, 2.0f * scale()).contains (at))
        {
            tuneSetRangeAt (r, at.x, true);
            return;
        }
        const auto note = tuneKeyAt (r, at);
        if (note < 0)
            return;
        if (! lynxtune::groupOctavesOn (fx->params.data())) // round 152: Group octaves off — this key alone
        {
            auto copy = fx->params;
            const auto st = lynxtune::noteStatus (copy.data(), note, tuneMask (copy));
            const auto next = tuneRemove ? lynxtune::nextRemoveStatus (st)
                                         : (st == lynxtune::KeyStatus::bypass ? lynxtune::KeyStatus::legal : lynxtune::KeyStatus::bypass);
            const auto mp = lynxtune::keyMap1 + juce::jlimit (0, lynxtune::keyMapParams - 1, (note - lynxtune::keyMapFirst) / lynxtune::keyMapPerParam);
            tuneHeldMap = tuneLatch ? -1 : mp;
            tuneHeldMapValue = copy[(std::size_t) mp];
            lynxtune::setKeyOverride (copy.data(), note, next);
            setParams ({ { mp, copy[(std::size_t) mp] } });
            return;
        }
        const auto pc = note % 12;
        const auto onP = lynxtune::noteC + pc, byP = lynxtune::bypassC + pc, dirP = lynxtune::noteDirC + pc;
        const auto on = fx->params[(std::size_t) onP] >= 0.5f, by = fx->params[(std::size_t) byP] >= 0.5f;
        const auto dir = lynxtune::noteDir (fx->params[(std::size_t) dirP]);
        tuneHeld = tuneLatch ? -1 : pc;
        tuneHeldValues = { fx->params[(std::size_t) onP], fx->params[(std::size_t) byP] };
        tuneHeldDir = fx->params[(std::size_t) dirP];
        if (tuneRemove)
        {
            // the reference's status cycle: legal → illegal → illegal, pitch up → illegal, pitch down → legal (a note
            // outside the scale stays illegal: only its direction cycles)
            const auto sc = (vocal::Scale) lynxtune::effectiveScale (fx->params[lynxtune::scale], fx->params[lynxtune::moreScales]);
            const bool scaleNote = ((vocal::scaleMask (sc, lynxtune::keyIndex (fx->params[lynxtune::key]), 0xfff) >> pc) & 1u) != 0;
            const auto nextDir = dir == lynxtune::NoteDir::nearest ? 0.5f : (dir == lynxtune::NoteDir::up ? 1.0f : 0.0f);
            if (scaleNote && on)
                setParams ({ { onP, 0.0f }, { byP, 0.0f }, { dirP, 0.0f } });
            else if (scaleNote && dir == lynxtune::NoteDir::down)
                setParams ({ { onP, 1.0f }, { byP, 0.0f }, { dirP, 0.0f } });
            else
                setParams ({ { onP, on ? 1.0f : 0.0f }, { byP, 0.0f }, { dirP, nextDir } });
        }
        else
            setParams ({ { onP, 1.0f }, { byP, by && on ? 0.0f : 1.0f }, { dirP, 0.0f } });
    }
    void tuneKeyRelease()
    {
        if (tuneRangeDrag >= 0)
        {
            tuneRangeDrag = -1;
            ui::hideValueTip();
        }
        if (tuneHeldMap >= 0) // round 152
        {
            setParams ({ { tuneHeldMap, tuneHeldMapValue } });
            tuneHeldMap = -1;
        }
        if (tuneHeld < 0)
            return;
        setParams ({ { lynxtune::noteC + tuneHeld, tuneHeldValues.first }, { lynxtune::bypassC + tuneHeld, tuneHeldValues.second },
                     { lynxtune::noteDirC + tuneHeld, tuneHeldDir } });
        tuneHeld = -1;
    }
    juce::String tuneKeysHint (juce::Rectangle<float> r, juce::Point<float> at) const
    {
        for (int b = 0; b < tbCount; ++b)
            if (tuneModeButton (r, b).contains (at))
            {
                if (b == tbBypass) return tr ("Bypass mode: a key switches its note between corrected and passed as sung");
                if (b == tbRemove) return tr ("Remove mode: a key cycles its note: legal, illegal (to the nearest note), illegal pitch up, illegal pitch down");
                if (b == tbReset) return tr ("Reset scale: every note of the scale legal again, nothing bypassed");
                if (b == tbSend) return tr ("Send: copy this key, scale and keyboard to every other LYNX Tune whose Receive is on");
                if (b == tbReceive) return tr ("Receive: take the scale another LYNX Tune sends (switching it on takes the last one sent)");
                if (b == tbGroup) return tr ("Group octaves: on = a key edits its note in every octave; off = each key keeps its own status");
                if (b >= tbRange0 && b < tbZoomOut) return tr ("Range preset: notes sung outside the range pass uncorrected (Generic: the whole keyboard)");
                if (b == tbZoomOut || b == tbZoomIn) return tr ("Keyboard view: show more / fewer octaves");
                if (b == tbLeft || b == tbRight) return tr ("Keyboard view: scroll down / up an octave");
                return tr ("Latch: off = a key's edit lasts only while it is held");
            }
        if (tuneRangeBar (r).expanded (0.0f, 2.0f * scale()).contains (at))
            return tr ("Range: drag a boundary; notes sung outside it pass uncorrected");
        if (current() != nullptr && ! lynxtune::groupOctavesOn (current()->params.data())) // round 152
            return tuneRemove ? tr ("Click a key: change the status of this key only") : tr ("Click a key: bypass / correct this key only");
        return tuneRemove ? tr ("Click a key: change that note's status in every octave") : tr ("Click a key: bypass / correct that note in every octave");
    }
    // the hardware insert's round-trip read-out (round 164d): the delay in samples and ms, then what the ping says or what
    // is missing for the insert to work
    void paintHwPing (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        g.setColour (colour::bg0);
        g.fillRoundedRectangle (r, radius::sm * s);
        auto area = r.reduced (8.0f * s, 6.0f * s);
        const auto samples = hwinsert::roundTripOf (fx.params[hwinsert::roundTrip]);
        const auto rate = engine.getTransport().sampleRate.load();
        g.setColour (samples > 0 ? colour::textPrimary : colour::textSecondary);
        g.setFont (font (juce::jmax (12.0f, 22.0f * s), true));
        g.drawText (juce::String (samples) + " " + tr ("smp"), area.removeFromTop (28.0f * s), juce::Justification::centred, false);
        g.setColour (colour::textSecondary);
        g.setFont (font (juce::jmax (8.0f, 11.0f * s)));
        g.drawText (rate > 0.0 ? juce::String (1000.0 * samples / rate, 2) + " ms" : juce::String(), area.removeFromTop (16.0f * s), juce::Justification::centred, false);

        // the state (newest first): the ping running or its outcome, then what the routing lacks
        const auto ping = liveMeter (hwinsert::pingState);
        const auto flags = juce::roundToInt (liveMeter (hwinsert::status) * 16.0f);
        const auto outCh = hwinsert::channelOf (fx.params[hwinsert::output]), inCh = hwinsert::channelOf (fx.params[hwinsert::input]);
        juce::String text;
        auto warn = false;
        if (engine.getTransport().sampleRate.load() <= 0.0 || engine.getOutputChannelNames().empty())
            text = tr ("No audio device is open"), warn = true;
        else if (outCh < 0 || inCh < 0)
            text = tr ("Choose the output and the input your gear is wired to"), warn = true;
        else if ((flags & 2) != 0)
            text = tr ("The output is not open on this device"), warn = true;
        else if ((flags & 4) != 0)
            text = tr ("The input is not open on this device"), warn = true;
        else if (ping > 0.2f && ping < 0.3f)
            text = tr ("Pinging...");
        else if (ping > 0.6f && ping < 0.7f)
            text = tr ("Ping failed: no click came back (check the cable and the return level)"), warn = true;
        else if (ping > 0.7f && ping < 0.8f)
            text = tr ("Ping failed: clicks were missing"), warn = true;
        else if (ping > 0.8f)
            text = tr ("Ping failed: the round trip was not stable"), warn = true;
        else if (samples == 0)
            text = tr ("Not measured yet: press Ping"), warn = true;
        else if (const auto measured = hwinsert::measuredSetup (fx); ! measured.empty() && measured != engine.currentSetupKey())
            text = tr ("Measured for another audio setup (the device or the buffer size changed): press Ping"), warn = true; // round 165c
        else if (ping > 0.4f && ping < 0.6f)
            text = tr ("Measured: delay compensated");
        else
            text = tr ("Delay compensated (PDC)");
        g.setColour (warn ? juce::Colour (0xffe5a03b) : colour::textSecondary);
        g.setFont (font (juce::jmax (8.0f, 10.0f * s)));
        g.drawFittedText (text, area.toNearestInt(), juce::Justification::centred, 3, 1.0f);
    }

    // shows a ping's result once (AudioEngine makes it the slot's delay: undoable, saved with the project)
    void hwPingTick()
    {
        const auto serial = juce::roundToInt (liveMeter (hwinsert::pingSerial) * 1024.0f);
        if (hwSerial < 0)
        {
            hwSerial = serial;
            return;
        }
        if (serial == hwSerial)
            return;
        hwSerial = serial;
        if (std::abs (liveMeter (hwinsert::pingState) - 0.5f) < 0.01f)
        {
            // (the engine applies the result to the slot, with the device setup it belongs to: round 165c)
            const auto samples = hwinsert::roundTripOf (liveMeter (hwinsert::pingSamples));
            for (const auto& item : activeLayout().items)
                if (item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "hwping") == 0)
                    ui::flashValueTip (*this, rectOf (item).toNearestInt(), tr ("Round trip: {0} samples", { juce::String (samples) }));
        }
        repaint();
    }
    int hwSerial = -1; // the last ping result seen (−1: not read yet)

    void paintAutoKey (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace theme;
        const auto s = scale();
        skin::button (g, r, autoKeyFlash > 0, r.contains (mouseAt), accent, radius::sm * s);
        g.setColour (colour::textPrimary);
        g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
        g.drawText (tr ("Auto Key"), r, juce::Justification::centred);
    }
    // LEARN (round 135): while LYNX Tune's "Learn scale" is on, every pitch class held on its MIDI channel joins the
    // custom scale (switching learning on starts a new scale)
    void learnScaleFromMidi()
    {
        const auto* fx = current();
        if (fx == nullptr || fx->kind != EffectKind::lynxTune)
            return;
        const bool on = fx->params[(std::size_t) lynxtune::learnMidi] >= 0.5f;
        if (! on)
        {
            learning = false;
            return;
        }
        if (! learning)
        {
            learning = true;
            learned = 0;
        }
        const auto held = (unsigned) std::lround (liveMeter (5) * 4096.0f) & 0xfffu;
        if ((held & ~learned) == 0)
            return;
        learned |= held;
        std::vector<std::pair<int, float>> changes { { lynxtune::scale, (float) (int) vocal::Scale::custom / (float) (vocal::scaleCount - 1) },
                                                     { lynxtune::moreScales, 0.0f } };
        for (int pc = 0; pc < 12; ++pc)
        {
            changes.push_back ({ lynxtune::noteC + pc, ((learned >> pc) & 1u) != 0 ? 1.0f : 0.0f });
            changes.push_back ({ lynxtune::bypassC + pc, 0.0f });
        }
        setParams (changes);
    }
    bool learning = false;
    unsigned learned = 0;

    // AUTO KEY: the key and major / minor scale of what was sung while the editor was open (time per pitch class)
    void autoKey (juce::Rectangle<float> r)
    {
        double total = 0.0;
        for (const auto x : keyHistogram)
            total += x;
        if (total < 30.0) // about a second of voiced singing
        {
            ui::flashValueTip (*this, r.toNearestInt(), tr ("Play the vocal for a few seconds first"));
            return;
        }
        const auto [k, mode] = vocal::detectKey (keyHistogram);
        if (k < 0)
            return;
        std::vector<std::pair<int, float>> changes { { lynxtune::key, (float) k / 11.0f },
                                                     { lynxtune::scale, (float) (int) mode / (float) (vocal::scaleCount - 1) },
                                                     { lynxtune::moreScales, 0.0f } };
        for (int pc = 0; pc < 12; ++pc)
        {
            changes.push_back ({ lynxtune::noteC + pc, 1.0f });
            changes.push_back ({ lynxtune::bypassC + pc, 0.0f });
        }
        setParams (changes);
        autoKeyFlash = 20;
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        ui::flashValueTip (*this, r.toNearestInt(), juce::String (names[k]) + " " + tr (mode == vocal::Scale::major ? "Major" : "Minor"));
    }

    // the live meter `output` of this slot's effect (published by the audio thread; 0 when not playing)
    float liveMeter (int output) const
    {
        if (node.running)
        {
            const auto fx = node.running();
            return fx != nullptr ? fx->controlOutput (output) : 0.0f;
        }
        const auto* times = engine.getProcessTimes();
        const auto key = (std::size_t) (track * maxEffectSlots + slot) * ProcessTimes::meterOutputs + (std::size_t) juce::jlimit (0, ProcessTimes::meterOutputs - 1, output);
        return times != nullptr && key < times->effectMeters.size() ? times->effectMeters[key].load (std::memory_order_relaxed) : 0.0f;
    }

    // the captions of a radio's options (Gross Beat: the slot names saved in the state)
    // round 190zz-A (190zv O5): the text of choice o, the same on the menu button and in its list (core/ChoiceText.h: the
    // choice in its parameter's context "@Resolution: High", else its place in the list's translation, else the word)
    static std::optional<std::string> tableText (const std::string& key)
    {
        // (an entry that keeps the English text, e.g. "Classic|Vintage", counts: the list's names stay as they are)
        if (const auto t = lynx::trEntry (lynx::utf8text::toJuce (key)))
            return t->toStdString();
        return std::nullopt;
    }
    juce::String optionText (const LayoutItem& item, const std::vector<std::string>& labels, int o) const
    {
        if (o < 0 || o >= (int) labels.size())
            return {};
        return lynx::utf8text::toJuce (lynx::choicetext::shown (tableText, item.param != nullptr ? item.param : "", item.options != nullptr ? item.options : "",
                                                                labels, (std::size_t) o));
    }

    std::vector<juce::String> optionTexts (const LayoutItem& item) const
    {
        std::vector<juce::String> out;
        const auto labels = plugui::optionLabels (item);
        // round 190zz-A (190zv O5): each choice as the menu button shows it (optionText: its context key, else its place in
        // the list's translation "Mono|Stereo|Ping pong|Off", else the word alone)
        const std::string list = item.options != nullptr ? item.options : "";
        const auto listText = tableText (list); // (looked up once for every choice)
        const auto find = [&] (const std::string& key) { return key == list ? listText : tableText (key); };
        for (std::size_t o = 0; o < labels.size(); ++o)
            out.push_back (lynx::utf8text::toJuce (lynx::choicetext::shown (find, item.param != nullptr ? item.param : "", list, labels, o)));
        if (kind == EffectKind::grossBeat && item.columns > 0)
            if (const auto* fx = current())
            {
                const auto names = grossbeat::slotNames (fx->state, std::strcmp (item.param, "Volume slot") == 0);
                for (std::size_t i = 0; i < names.size() && i < out.size(); ++i)
                    if (! names[i].empty())
                        out[i] = lynx::utf8text::toJuce (names[i]);
            }
        return out;
    }

    // the cell of option `o` in a radio grid
    juce::Rectangle<float> gridCell (const LayoutItem& item, int o, int count) const
    {
        const auto r = rectOf (item);
        const auto rows = (count + item.columns - 1) / item.columns;
        const auto w = r.getWidth() / (float) item.columns, h = r.getHeight() / (float) juce::jmax (1, rows);
        return { r.getX() + w * (float) (o % item.columns), r.getY() + h * (float) (o / item.columns), w, h };
    }

    // --- round 167b: the Transmitter's envelope view and its transient / sustain sends (REA_rodada167b §1, §3)
    std::shared_ptr<Effect> runningEffect() const
    {
        if (node.running)
            return node.running();
        return engine.getEffect (track, slot);
    }

    // FL's envelope view: the last columns of the detector, newest on the right. Per column: the output's peak (grey,
    // mirrored around the middle), the transient envelope e (accent) and the sustain envelope 1 − e (light line).
    void paintTransmitterEnvelope (juce::Graphics& g, juce::Rectangle<float> area, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const auto running = runningEffect();
        const auto* view = transmitter::envelopeOf (running.get());
        const auto columns = juce::jmax (8, (int) area.getWidth());
        std::vector<transmitter::EnvelopeColumn> shown ((std::size_t) columns);
        if (view != nullptr)
        {
            const auto written = view->written.load (std::memory_order_acquire);
            const auto have = (int) juce::jmin<std::uint32_t> (written, (std::uint32_t) juce::jmin (columns, (int) transmitter::EnvelopeView::size - 1));
            for (int k = 0; k < have; ++k)
                shown[(std::size_t) (columns - have + k)] = view->columns[(written - (std::uint32_t) have + (std::uint32_t) k) % transmitter::EnvelopeView::size];
        }
        else if (demoDisplays) // a drum loop's envelopes, for the snapshots
            for (int k = 0; k < columns; ++k)
            {
                const auto t = std::fmod ((float) k / 46.0f, 1.0f);
                const auto e = std::exp (-t * 9.0f);
                shown[(std::size_t) k] = { 0.15f + 0.75f * std::exp (-t * 4.0f), e, 1.0f - e };
            }
        const auto x0 = area.getX(), w = area.getWidth() / (float) columns;
        const auto mid = area.getCentreY(), half = area.getHeight() * 0.5f;
        // the output, as a mirrored peak outline
        juce::Path wave;
        for (int k = 0; k < columns; ++k)
        {
            const auto y = mid - half * juce::jlimit (0.0f, 1.0f, shown[(std::size_t) k].output);
            if (k == 0) wave.startNewSubPath (x0, y); else wave.lineTo (x0 + w * (float) k, y);
        }
        for (int k = columns - 1; k >= 0; --k)
            wave.lineTo (x0 + w * (float) k, mid + half * juce::jlimit (0.0f, 1.0f, shown[(std::size_t) k].output));
        wave.closeSubPath();
        g.setColour (colour::textDisabled.withAlpha (fx.enabled ? 0.45f : 0.25f));
        g.fillPath (wave);
        auto line = [&] (float transmitter::EnvelopeColumn::* field, juce::Colour c) {
            juce::Path p;
            for (int k = 0; k < columns; ++k)
            {
                const auto y = area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, shown[(std::size_t) k].*field);
                if (k == 0) p.startNewSubPath (x0, y); else p.lineTo (x0 + w * (float) k, y);
            }
            skin::glowStroke (g, p, c, juce::jmax (1.2f, 1.6f * s), fx.enabled ? 1.0f : 0.0f);
        };
        line (&transmitter::EnvelopeColumn::sustain, (fx.enabled ? colour::textSecondary : colour::textDisabled).withAlpha (0.8f));
        line (&transmitter::EnvelopeColumn::transient, fx.enabled ? accent : colour::textDisabled);
        // the legend
        g.setFont (font (juce::jmax (7.0f, 9.0f * s), true));
        auto legend = area.reduced (4.0f * s, 2.0f * s).removeFromTop (12.0f * s);
        g.setColour (fx.enabled ? accent : colour::textDisabled);
        g.drawText (caps (tr ("Transient")), legend.removeFromLeft (80.0f * s), juce::Justification::centredLeft);
        g.setColour (colour::textSecondary);
        g.drawText (caps (tr ("Sustain")), legend.removeFromLeft (80.0f * s), juce::Justification::centredLeft);
    }

    // the send box of a part: FL's "send to mixer track" menu (… = not sent)
    void paintTransmitterSend (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx, int part)
    {
        using namespace theme;
        const auto s = scale();
        const auto target = fx.sendTracks[(std::size_t) part];
        g.setColour (target > 0 ? accent : colour::accentMuted);
        g.fillRoundedRectangle (r, radius::sm * s);
        g.setColour (target > 0 ? colour::onAccent : colour::textSecondary);
        // (round 190zp-a: "Send to..." as the Transporter's: the "…" read as a cut text; 7 px before a long insert name is cut)
        const auto text = target > 0 ? tr ("Send to {0}", { juce::String (target) + "  " + insertName (target) }) : tr ("Send to") + "...";
        ui::drawFittingText (g, text, r.reduced (4.0f * s, 0.0f), juce::Justification::centred, font (juce::jmax (8.0f, 10.0f * s), true), 7.0f);
    }

    void showTransmitterSendMenu (int part, juce::Rectangle<float> r)
    {
        const auto* fx = current();
        if (fx == nullptr || node.locate) // (a Patcher node has no insert to send from)
            return;
        juce::PopupMenu menu;
        const auto chosen = fx->sendTracks[(std::size_t) part];
        auto choose = [this, part] (int t) {
            editSlot ([part, t] (EffectSlot& e) {
                e.sendTracks[(std::size_t) part] = t;
                if (e.kind == EffectKind::equo) // (EQUO keeps its send track in its state too, as FL saves it)
                    equofx::setSendInsert (e.state.edit(), t);
            });
        };
        const auto& mixer = engine.getSong().mixer;
        if (fx->kind == EffectKind::equo) // FL's EQUO send box: (none) and the tracks this insert routes to (round 173d3)
        {
            menu.addItem ("(" + tr ("none") + ")", true, chosen <= 0, [choose] { choose (0); });
            for (int t = 1; t < (int) mixer.size(); ++t)
                if (t != track && (engine.getSong().routes (track, t) || t == chosen))
                    menu.addItem (insertName (t), true, t == chosen, [choose, t] { choose (t); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
            return;
        }
        menu.addItem (tr ("None"), true, chosen <= 0, [choose] { choose (0); });
        for (int t = 1; t < (int) mixer.size(); ++t)
            if (t != track)
                menu.addItem (juce::String (t) + "  " + insertName (t), engine.getSong().canRoute (track, t) || t == chosen, t == chosen, [choose, t] { choose (t); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
    }

    // round tp172b4: the Space engine's decay-rate EQ, the reference reverb's main display: the decay rate (100 % =
    // the SPACE time) from 20 Hz to 20 kHz on a log grid, shaped by the low and high decay multipliers past their
    // frequencies; percent on the left, hertz along the bottom
    void paintDecayEq (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        namespace sp = luxeverb::sp;
        const auto s = scale();
        const auto at = [&] (int i) { return valueOf (luxeVerbSpaceFirst + i); };
        const auto plot = r.withTrimmedLeft (44.0f * s).withTrimmedRight (14.0f * s).withTrimmedTop (22.0f * s).withTrimmedBottom (20.0f * s);
        const auto lo = std::log (20.0), hi = std::log (20000.0);
        const auto xOf = [&] (double hz) { return plot.getX() + plot.getWidth() * (float) ((std::log (hz) - lo) / (hi - lo)); };
        constexpr float topOct = 1.5f, bottomOct = -3.4f; // log2 of the rate: 283 % … 9.5 %
        const auto yOf = [&] (double rate) {
            const auto o = (float) std::log2 (juce::jmax (1.0e-3, rate));
            return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (topOct - o) / (topOct - bottomOct));
        };
        const auto blue = skin::artAccent2 (skin::art());
        g.setFont (font (juce::jmax (8.0f, 10.5f * s)));
        // the frequency grid (1-2-5 marks a decade, the labelled ones brighter)
        for (double dec = 10.0; dec <= 10000.0; dec *= 10.0)
            for (int m = 1; m <= 9; ++m)
            {
                const auto hz = dec * m;
                if (hz < 20.0 || hz > 20000.0) continue;
                const auto x = xOf (hz);
                const auto major = m == 1 || m == 2 || m == 5;
                g.setColour (juce::Colours::white.withAlpha (major ? 0.05f : 0.022f));
                g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
                if (major)
                {
                    g.setColour (colour::textDisabled);
                    g.drawText (hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + "k" : juce::String ((int) hz),
                                juce::Rectangle<float> (x - 20.0f * s, plot.getBottom() + 3.0f * s, 40.0f * s, 14.0f * s), juce::Justification::centred, false);
                }
            }
        // the rate grid: an octave a line, labelled on the left
        for (int o = 1; o >= -3; --o)
        {
            const auto y = yOf (std::pow (2.0, o));
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (blue.withAlpha (0.85f));
            g.drawText (juce::String ((int) std::lround (100.0 * std::pow (2.0, o))) + "%", juce::Rectangle<float> (r.getX() + 2.0f * s, y - 7.0f * s, 38.0f * s, 14.0f * s),
                        juce::Justification::centredLeft, false);
        }
        g.setColour (blue);
        g.setFont (font (juce::jmax (8.0f, 11.0f * s)));
        g.drawText (tr ("Decay EQ"), juce::Rectangle<float> (r.getX() + 2.0f * s, r.getY() + 2.0f * s, 200.0f * s, 16.0f * s), juce::Justification::centredLeft, false);
        // the curve: the rate, times a smooth shelf to the low multiplier under the low frequency and to the high one over
        // the high frequency (half an octave of transition)
        const auto rate = sp::rateOf (at (sp::rate));
        const auto lowMult = sp::multOf (at (sp::lowMult)), highMult = sp::multOf (at (sp::highMult));
        const auto lowHz = sp::lowHz (at (sp::lowFreq)), highHz = sp::highHz (at (sp::highFreq));
        const auto shelf = [] (double hz, double corner, double mult, bool below) {
            const auto o = std::log2 (hz / corner) * (below ? -1.0 : 1.0);
            const auto w = 1.0 / (1.0 + std::exp (-o * 4.0));
            return std::pow (mult, w);
        };
        juce::Path curve;
        const auto steps = juce::jmax (64, (int) (plot.getWidth() / (3.0f * s)));
        for (int i = 0; i <= steps; ++i)
        {
            const auto hz = std::exp (lo + (hi - lo) * (double) i / (double) steps);
            const auto y = yOf (rate * shelf (hz, lowHz, lowMult, true) * shelf (hz, highHz, highMult, false));
            const auto x = plot.getX() + plot.getWidth() * (float) i / (float) steps;
            if (i == 0) curve.startNewSubPath (x, y);
            else curve.lineTo (x, y);
        }
        auto fill = curve;
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        const auto line = fx.enabled ? blue : colour::textDisabled;
        g.setGradientFill (juce::ColourGradient (line.withAlpha (0.10f), 0.0f, plot.getY(), line.withAlpha (0.0f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (line);
        g.strokePath (curve, juce::PathStrokeType (juce::jmax (1.2f, 1.5f * s)));
        // the two corner frequencies, as handles on the curve
        for (const auto hz : { lowHz, highHz })
        {
            const auto x = xOf (hz);
            const auto y = yOf (rate * shelf (hz, lowHz, lowMult, true) * shelf (hz, highHz, highMult, false));
            g.setColour (line.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (14.0f * s, 14.0f * s).withCentre ({ x, y }));
            g.setColour (line);
            g.drawEllipse (juce::Rectangle<float> (9.0f * s, 9.0f * s).withCentre ({ x, y }), 1.4f);
        }
    }

    void paintDisplay (juce::Graphics& g, const LayoutItem& item, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const juce::String id (item.display != nullptr ? item.display : "");
        if (id == "distrbar") // round 190zz-A: Distructor's module bar (its own panel) and meters (in the well)
        {
            paintDistrBar (g, item, r, fx);
            return;
        }
        if (displayWell (id) && ! (wellsInBase && inBase (item, fx))) // (round 190zy-A: else the base picture has it)
            skin::well (g, r, radius::md * s, fx.enabled ? accent : juce::Colours::transparentBlack);
        if (baseMode != 0) // (round 190zy-A: samePaints compares the base's part only: a display's content moves with each
            return;        // paint, e.g. the VU needle's inertia, and is drawn over its own well the same way in both)
        const auto curveColour = fx.enabled ? accent : colour::textDisabled;
        const auto inner = r.reduced (6.0f * s);
        if (id == "distrmeter")
        {
            paintDistrMeter (g, item, r, fx);
            return;
        }
        if (dynui::paint (g, id, r, s, fx, [this] (int k) { return liveMeter (k); }, dynHistory)) // the dynamics suite
            return;
        if (designui::paint (g, id, r, s, fx, accent, designHistory, demoDisplays, item.param)) // round 168r
            return;
        if (id == "tssenvelope")
        {
            paintTransmitterEnvelope (g, inner, fx);
            return;
        }
        if (id == "pitchport") // round 190ez: Pitcher's bottom line, FL's "MIDI Input Port Number: ..." ("..." = none)
        {
            const auto port = effectMidiInPort (fx);
            const juce::Font f (theme::font (juce::jmax (8.0f, 11.0f * scale())));
            const auto caption = tr ("MIDI Input Port Number:");
            const auto w = lynx::textcache::stringWidth (f, caption) + 6.0f * scale();
            g.setFont (f);
            g.setColour (theme::colour::textSecondary);
            g.drawText (caption, r.withWidth (w).toNearestInt(), juce::Justification::centredLeft, false);
            g.setFont (theme::font (juce::jmax (8.0f, 11.0f * scale()), true));
            g.setColour (fx.enabled ? theme::colour::textPrimary : theme::colour::textDisabled);
            g.drawText (port >= 0 ? juce::String (port) : juce::String ("..."), r.withTrimmedLeft (w).toNearestInt(), juce::Justification::centredLeft, false);
            return;
        }
        if (id == "equosend") // FL's send track box: "---" (none) or the insert's number, with its up / down marks
        {
            const auto t = fx.sendTracks[0];
            g.setColour (theme::colour::bg0.withAlpha (0.35f));
            g.fillRect (r);
            g.setColour (t > 0 ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.setFont (theme::font (juce::jmax (8.0f, 10.0f * scale())));
            g.drawText (t > 0 ? juce::String (t) : juce::String ("---"), r.withTrimmedRight (9.0f * scale()).toNearestInt(), juce::Justification::centredRight, false);
            const auto ar = r.removeFromRight (9.0f * scale()).reduced (1.5f * scale(), r.getHeight() * 0.22f);
            juce::Path up, down;
            up.addTriangle (ar.getX(), ar.getCentreY() - 1.0f, ar.getRight(), ar.getCentreY() - 1.0f, ar.getCentreX(), ar.getY());
            down.addTriangle (ar.getX(), ar.getCentreY() + 1.0f, ar.getRight(), ar.getCentreY() + 1.0f, ar.getCentreX(), ar.getBottom());
            g.fillPath (up);
            g.fillPath (down);
            return;
        }
        if (id == "tsssend0" || id == "tsssend1")
        {
            paintTransmitterSend (g, r, fx, id == "tsssend0" ? 0 : 1);
            return;
        }

        auto grid = [&] (int columns, int rows) {
            g.setColour (colour::gridBeat);
            for (int i = 1; i < columns; ++i)
                g.drawVerticalLine ((int) (inner.getX() + inner.getWidth() * (float) i / (float) columns), inner.getY(), inner.getBottom());
            for (int i = 1; i < rows; ++i)
                g.drawHorizontalLine ((int) (inner.getY() + inner.getHeight() * (float) i / (float) rows), inner.getX(), inner.getRight());
        };

        auto strokeCurve = [&] (const std::function<float (float)>& f, juce::Rectangle<float> area, bool fillBelow) {
            juce::Path p;
            const auto steps = juce::jmax (16, (int) area.getWidth() / 2);
            for (int i = 0; i <= steps; ++i)
            {
                const auto x = (float) i / (float) steps;
                const auto y = juce::jlimit (0.0f, 1.0f, f (x));
                const juce::Point<float> pt { area.getX() + area.getWidth() * x, area.getBottom() - area.getHeight() * y };
                if (i == 0)
                    p.startNewSubPath (pt);
                else
                    p.lineTo (pt);
            }
            if (fillBelow)
            {
                auto fill = p;
                fill.lineTo (area.getRight(), area.getBottom());
                fill.lineTo (area.getX(), area.getBottom());
                fill.closeSubPath();
                g.setGradientFill (juce::ColourGradient (curveColour.withAlpha (0.28f), 0.0f, area.getY(), curveColour.withAlpha (0.02f), 0.0f, area.getBottom(), false));
                g.fillPath (fill);
            }
            skin::glowStroke (g, p, curveColour, juce::jmax (1.5f, 2.0f * s), fx.enabled ? 1.0f : 0.0f);
        };

        if (id == "limiter" && kind == EffectKind::fruityLimiter && fx.displayView == 0)
        {
            // FL's analysis display (round 190jd, live check 190iw Q7, q7-fl-limiter-playing-sheet.png): no grid, the
            // ceiling (white) and the compressor threshold (cyan) as still lines on FL's level axis, the history
            // scrolling right to left while the song plays. The ceiling knob is the axis itself (law3, 0..+12 dB).
            const auto yAt = [&] (float v01) { return std::round (inner.getBottom() - inner.getHeight() * juce::jlimit (0.0f, 1.0f, v01)); };
            // round 190oa (DP-24 / DP-25, capture 190oa C1): the graph right of FL's toolbar; its toggles and speed
            const auto graph = limGraph (item);
            paintMonitor (g, graph, false, fx.enabled, limShowIn, limShowEnv);
            if (limShowMarkers) // FL's "Show level markers" (on by default)
            {
                const auto thresholdLevel = (float) ((std::pow (7.0, (double) param01 ("Comp. threshold")) - 1.0) / 6.0); // law7
                g.setColour (juce::Colour (0xff268396).withMultipliedAlpha (fx.enabled ? 1.0f : 0.4f));
                g.fillRect (graph.getX(), yAt (dynhistory::axis (thresholdLevel)), graph.getWidth(), 1.0f);
                g.setColour (juce::Colour (0xffb8c0bf).withMultipliedAlpha (fx.enabled ? 1.0f : 0.4f));
                g.fillRect (graph.getX(), yAt (param01 ("Ceiling")), graph.getWidth(), 1.0f);
            }
            paintLimiterTools (g, item, fx.enabled);
            if (monitorPaused)
                paintPauseCaption (g, graph.withTrimmedRight (96.0f * s)); // (left of the GRAPH | CURVE switch)
            // round 190mf (DP-26, capture 190mf A2 fl-limiter-knee-held.png): while the KNEE knob is held, FL draws the
            // compressor's static transfer at the display's bottom-left in teal: 1:1 on the level axis up to the
            // threshold, then the ratio's slope, the knee rounding the corner; ~1.19 display heights wide, its last ~8 px
            // fading; over the live graph while playing; gone on release
            if (dragItem >= 0 && dragItem < (int) activeLayout().items.size() && activeLayout().items[(std::size_t) dragItem].param != nullptr
                && std::strcmp (activeLayout().items[(std::size_t) dragItem].param, "Knee") == 0)
            {
                const auto unclampedAxis = [] (float level) { return level > 0.0f ? (float) (std::log (1.0 + 2.0 * (double) level) / std::log (3.0) / 2.0) : 0.0f; };
                const auto h = inner.getHeight(), width = 1.19f * h, fade = 8.0f * s;
                const auto teal = juce::Colour (38, 155, 180).withMultipliedAlpha (fx.enabled ? 1.0f : 0.4f);
                juce::Point<float> last { inner.getX(), inner.getBottom() };
                for (float level = 1.0e-4f; level < 64.0f; level *= 1.03f)
                {
                    const auto dx = unclampedAxis (level) * h;
                    if (dx > width)
                        break;
                    const auto out = fldyn::limiterCompTransfer (fx.params, level);
                    const juce::Point<float> p { inner.getX() + dx, inner.getBottom() - juce::jlimit (0.0f, 1.0f, unclampedAxis (out)) * h };
                    if (p.x - last.x >= 0.5f)
                    {
                        g.setColour (teal.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, (width - dx) / fade)));
                        g.drawLine ({ last, p }, juce::jmax (1.2f, 1.5f * s));
                        last = p;
                    }
                }
            }
        }
        else if (id == "limiter" || id == "compressor" || id == "dynamics")
        {
            // static transfer curve: input level (x, −60…0 dB) to output level (y)
            grid (6, 4);
            const auto threshold01 = id == "limiter" ? param01 ("Ceiling") : param01 (id == "compressor" ? "Threshold" : "Comp. threshold");
            const auto ratio01 = id == "limiter" ? 1.0f : param01 ("Ratio");
            const auto t = juce::jlimit (0.05f, 1.0f, threshold01);
            const auto ratio = 1.0f + ratio01 * 19.0f;
            strokeCurve ([t, ratio] (float x) { return x <= t ? x : t + (x - t) / ratio; }, inner, true);
            g.setColour (colour::gridBar);
            g.drawHorizontalLine ((int) (inner.getBottom() - inner.getHeight() * t), inner.getX(), inner.getRight());
            // round 170c (the "shell" audit: FL's display is live, this one was a still picture): the signal's
            // input → output peaks of the last ~1.5 s as a fading trail of dots on the curve's axes (−60 … 0 dB)
            if (! node.locate)
                for (int k = 0; k < (int) levelTrail.size(); ++k)
                {
                    const auto& [inDb, outDb] = levelTrail[(std::size_t) ((levelTrailAt + k) % (int) levelTrail.size())];
                    if (inDb <= -59.5f) continue;
                    const auto x = juce::jlimit (0.0f, 1.0f, (inDb + 60.0f) / 60.0f), y = juce::jlimit (0.0f, 1.0f, (outDb + 60.0f) / 60.0f);
                    const auto age = (float) (k + 1) / (float) levelTrail.size(); // 1 = newest
                    const auto d = (k == (int) levelTrail.size() - 1 ? 7.0f : 3.0f) * s;
                    g.setColour ((k == (int) levelTrail.size() - 1 ? colour::textPrimary : curveColour).withAlpha (0.15f + 0.85f * age * age));
                    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ inner.getX() + inner.getWidth() * x, inner.getBottom() - inner.getHeight() * y }));
                }
        }
        else if (id == "shaper") // the feedback saturation: drive from the level, knee and symmetry
        {
            grid (4, 4);
            const auto drive = 1.0f + 5.0f * param01 (item.param != nullptr ? item.param : "Distortion");
            const auto knee = 0.5f + 3.0f * param01 ("Hardness");
            const auto bias = (param01 ("Symmetry") - 0.5f) * 0.6f;
            strokeCurve ([drive, knee, bias] (float x) {
                const auto u = (x * 2.0f - 1.0f) * drive + bias;
                const auto y = u / std::pow (1.0f + std::pow (std::abs (u), knee * 2.0f), 1.0f / (knee * 2.0f));
                return 0.5f + 0.5f * y;
            }, inner, false);
        }
        else if (id == "multiband" && mbPeakDisplay())
        {
            paintMbHistory (g, inner, fx.enabled); // round 190mk (DP-30): FL's scrolling peak display
            return;
        }
        else if (id == "mbspeed")
        {
            paintMbSpeed (g, r, fx.enabled);
            return;
        }
        else if (id == "multiband")
        {
            // the three bands between the crossovers
            grid (8, 4);
            const auto low = param01 ("Low crossover"), high = param01 ("High crossover");
            const juce::Colour bandColours[] = { peqview::bandColour (0), peqview::bandColour (2), peqview::bandColour (5) };
            const float edges[] = { 0.0f, juce::jlimit (0.05f, 0.95f, low), juce::jlimit (0.05f, 0.95f, juce::jmax (low + 0.02f, high)), 1.0f };
            for (int b = 0; b < 3; ++b)
            {
                const auto band = juce::Rectangle<float> (inner.getX() + inner.getWidth() * edges[b], inner.getY() + inner.getHeight() * 0.35f,
                                                          inner.getWidth() * (edges[b + 1] - edges[b]), inner.getHeight() * 0.65f);
                g.setColour (bandColours[b].withAlpha (fx.enabled ? 0.18f : 0.06f));
                g.fillRect (band);
                g.setColour (bandColours[b].withAlpha (fx.enabled ? 0.9f : 0.3f));
                g.drawHorizontalLine ((int) band.getY(), band.getX(), band.getRight());
            }
        }
        else if (id == "decayeq") // round tp172b4: LuxeVerb's Space engine — the decay time across the spectrum
        {
            paintDecayEq (g, r, fx);
            return;
        }
        else if (tpTraceDisplay (item.display)) // round 190lx (DP-31): FL's time-graph of the input / output peaks
        {
            paintTpTrace (g, inner, fx.enabled, hoverItem >= 0 && hoverItem < (int) activeLayout().items.size() && tpTraceItem (activeLayout().items[(std::size_t) hoverItem]));
            return;
        }
        else if (id == "envelope") // decay shape of a reverb / delay tail
        {
            grid (8, 4);
            const auto decay = 0.15f + param01 (item.param != nullptr ? item.param : "Decay") * 3.0f;
            strokeCurve ([decay] (float x) { return std::exp (-x * 4.0f / decay) * 0.9f; }, inner, true);
        }
        else if (id == "meter" && mbBandOf (item) >= 0) // round 190mf (DP-29): FL's band meters
        {
            paintMbBandMeter (g, r, mbBandOf (item), fx.enabled);
            return;
        }
        else if (id == "meter") // level meter well: the slot's live input and output peaks (round 170c; before: an empty grid)
        {
            g.setColour (colour::gridBeat);
            for (int i = 1; i < 12; ++i)
                g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / 12.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
            const auto to01 = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f); };
            const auto vertical = r.getHeight() >= r.getWidth();
            auto area = r.reduced (3.0f);
            const auto gap = 2.0f;
            for (int k = 0; k < 2; ++k)
            {
                const auto bar = vertical ? juce::Rectangle<float> (area.getX() + (area.getWidth() + gap) * 0.5f * (float) k, area.getY(), (area.getWidth() - gap) * 0.5f, area.getHeight())
                                          : juce::Rectangle<float> (area.getX(), area.getY() + (area.getHeight() + gap) * 0.5f * (float) k, area.getWidth(), (area.getHeight() - gap) * 0.5f);
                skin::meter (g, bar, to01 (levelDb[(std::size_t) k]), to01 (levelHoldDb[(std::size_t) k]), vertical);
            }
        }
        else if (id == "clip") // hard / soft clipping at the threshold
        {
            grid (4, 4);
            const auto t = juce::jlimit (0.02f, 1.0f, param01 (item.param != nullptr ? item.param : "Threshold"));
            const auto soft = param01 ("Type") >= 0.5f;
            const auto pre = 1.0f + 30.0f * param01 ("Pre amp") * param01 ("Pre amp");
            const auto post = 0.25f + 0.75f * param01 ("Post gain");
            strokeCurve ([t, soft, pre, post] (float x) {
                const auto u = x * pre;
                return post * (soft ? t * std::tanh (u / t) : juce::jmin (u, t));
            }, inner, false);
        }
        else if (id == "softclip") // linear up to the threshold, then a soft knee into the ceiling
        {
            grid (4, 4);
            const auto t = juce::jlimit (0.05f, 0.98f, 0.3f + 0.7f * param01 ("Threshold"));
            const auto post = 0.4f + 0.6f * param01 ("Post");
            strokeCurve ([t, post] (float x) {
                const auto y = x <= t ? x : t + (1.0f - t) * std::tanh ((x - t) / (1.0f - t));
                return y * post;
            }, inner, false);
        }
        else if (id == "sgamount" || id == "sgpresets")
        {
            paintSoundgoodizer (g, id, r, fx);
            return;
        }
        else if (id == "geminipan") // Gemini Doubler: where the voices and the direct signal sit (half circle, gain = radius)
        {
            using namespace voicetools::gemini;
            const auto c = juce::Point<float> (inner.getCentreX(), inner.getBottom() - 4.0f * s);
            const auto radius = juce::jmin (inner.getWidth() * 0.5f, inner.getHeight()) - 8.0f * s;
            g.setColour (colour::gridBeat);
            for (int k = 1; k <= 3; ++k)
            {
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, radius * (float) k / 3.0f, radius * (float) k / 3.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                g.strokePath (arc, juce::PathStrokeType (1.0f));
            }
            for (const auto deg : { -45.0f, 45.0f })
            {
                const auto a = juce::degreesToRadians (deg);
                g.drawLine (c.x, c.y, c.x + radius * std::sin (a), c.y - radius * std::cos (a), 1.0f);
            }
            // gain −48 … 0 dB → radius 0 … 1; the dot's angle is its pan (±45° = the hard sides)
            auto dot = [&] (float pan01, float gain01, bool active, juce::Colour col, const juce::String& text) {
                const auto a = juce::degreesToRadians ((float) panDegrees (pan01)); // ±45° = the diagonals
                const auto rr = radius * juce::jlimit (0.05f, 1.0f, gain01);
                const auto pt = juce::Point<float> (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
                g.setColour (active ? col : colour::textDisabled);
                g.fillEllipse (juce::Rectangle<float> (14.0f * s, 14.0f * s).withCentre (pt));
                g.setColour (colour::bg0);
                g.setFont (font (9.0f * s, true));
                g.drawText (text, juce::Rectangle<float> (14.0f * s, 14.0f * s).withCentre (pt), juce::Justification::centred, false);
            };
            dot (param01 ("Direct pan"), param01 ("Direct gain"), param01 ("Direct") >= 0.5f, colour::textPrimary, "D");
            dot (param01 ("V1 pan"), param01 ("V1 gain"), param01 ("V1 on") >= 0.5f, curveColour, "1");
            dot (param01 ("V2 pan"), param01 ("V2 gain"), param01 ("V2 on") >= 0.5f, curveColour.withRotatedHue (0.12f), "2");
            // round 135w: voices 3 and 4 (shown when on)
            if (param01 ("V3 on") >= 0.5f)
                dot (param01 ("V3 pan"), param01 ("V3 gain"), true, curveColour.withRotatedHue (0.24f), "3");
            if (param01 ("V4 on") >= 0.5f)
                dot (param01 ("V4 pan"), param01 ("V4 gain"), true, curveColour.withRotatedHue (0.36f), "4");
        }
        else if (id == "geminimap") // Gemini Doubler: each voice's delay (across, 0 … 100 ms) against its detune (up, ±100 c)
        {
            grid (5, 4);
            g.setColour (colour::gridBar);
            g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight());
            g.setColour (colour::textSecondary);
            g.setFont (font (8.5f * s));
            for (int k = 0; k <= 5; ++k)
                g.drawText (juce::String (k * 20), juce::Rectangle<float> (inner.getX() + inner.getWidth() * (float) k / 5.0f - 12.0f * s, inner.getBottom() - 11.0f * s, 24.0f * s, 10.0f * s),
                            juce::Justification::centred, false);
            // round 137: the detune scale up the left side (+100 / 0 / −100 cents)
            static const std::pair<float, const char*> centsMarks[] { { 0.0f, "+100" }, { 0.5f, "0" }, { 1.0f, "-100" } };
            for (const auto& [frac, text] : centsMarks)
                g.drawText (text, juce::Rectangle<float> (inner.getX() + 1.0f * s, inner.getY() + inner.getHeight() * frac - (frac > 0.9f ? 22.0f : frac > 0.1f ? 5.0f : 0.0f) * s, 30.0f * s, 10.0f * s),
                            juce::Justification::centredLeft, false);
            for (int k = 0; k < 4; ++k) // round 135w: four voices (3 and 4 only when on)
            {
                const juce::String pre = "V" + juce::String (k + 1) + " ";
                if (k >= 2 && param01 ((pre + "on").toRawUTF8()) < 0.5f)
                    continue;
                const auto x = inner.getX() + inner.getWidth() * param01 ((pre + "delay").toRawUTF8());
                const auto y = inner.getBottom() - inner.getHeight() * param01 ((pre + "detune").toRawUTF8());
                const auto col = curveColour.withRotatedHue (0.12f * (float) k);
                g.setColour ((param01 ((pre + "on").toRawUTF8()) >= 0.5f ? col : colour::textDisabled));
                // the LFO's reach on the pitch as a bar through the dot
                const auto depth = std::abs (param01 ((pre + "depth").toRawUTF8()) - 0.5f) * 2.0f * inner.getHeight();
                if (depth > 1.0f)
                    g.fillRect (juce::Rectangle<float> (3.0f * s, depth).withCentre ({ x, y }));
                g.fillEllipse (juce::Rectangle<float> (12.0f * s, 12.0f * s).withCentre ({ x, y }));
            }
        }
        else if (id == "geminieq") // Gemini Doubler: the voices' low / high shelves
        {
            using namespace voicetools::gemini;
            grid (4, 4);
            const bool lo = param01 ("Low shelf") >= 0.5f, hi = param01 ("High shelf") >= 0.5f;
            // round 165w: the law's range over the height (measured: −88 … +12 dB; round 124's: −30 … +12) and its shapes
            const bool measured = param01 ("EQ law") >= 0.5f;
            const auto floorDb = measured ? -88.0 : -30.0, spanDb = measured ? 100.0 : 42.0;
            const auto lg = lo ? shelfDb (param01 ("Low gain"), measured) : 0.0, hg = hi ? shelfDb (param01 ("High gain"), measured) : 0.0;
            const auto lf = freqHz (param01 ("Low freq")), hf = freqHz (param01 ("High freq"));
            strokeCurve ([=] (float x) {
                const auto f = 20.0 * std::pow (1000.0, (double) x);
                const auto db = shelfResponseDb (f, lf, lg, false, measured) + shelfResponseDb (f, hf, hg, true, measured);
                return (float) std::clamp ((db - floorDb) / spanDb, 0.0, 1.0);
            }, inner, true);
            // round 137: the L / H markers (drag: frequency / gain; double-click: on / off) and the frequency labels
            g.setFont (font (8.5f * s));
            g.setColour (colour::textSecondary);
            static const std::pair<double, const char*> freqMarks[] { { 62.0, "62" }, { 250.0, "250" }, { 1000.0, "1K" }, { 4000.0, "4K" } };
            for (const auto& [hz, text] : freqMarks)
            {
                const auto x = inner.getX() + inner.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0));
                g.drawText (text, juce::Rectangle<float> (x - 12.0f * s, inner.getBottom() - 11.0f * s, 24.0f * s, 10.0f * s), juce::Justification::centred, false);
            }
            const auto zero = inner.getBottom() - inner.getHeight() * (float) (-floorDb / spanDb);
            g.drawText ("0", juce::Rectangle<float> (inner.getX() + 1.0f * s, zero - 5.0f * s, 14.0f * s, 10.0f * s), juce::Justification::centredLeft, false);
            for (const auto& h : geminiHandles (item))
            {
                const bool isLow = h.on == lowOn, onNow = valueOf (h.on) >= 0.5f;
                const auto box = juce::Rectangle<float> (14.0f * s, 14.0f * s).withCentre (h.at);
                g.setColour (onNow ? curveColour : colour::textDisabled);
                g.fillEllipse (box);
                g.setColour (colour::bg0);
                g.setFont (font (9.0f * s, true));
                g.drawText (isLow ? "L" : "H", box, juce::Justification::centred, false);
            }
        }
        else if (id == "xy") // a pad: `param` across, `param2` up (drag the point)
        {
            grid (4, 4);
            const auto x = inner.getX() + inner.getWidth() * param01 (item.param);
            const auto y = inner.getBottom() - inner.getHeight() * param01 (item.param2);
            g.setColour (curveColour);
            g.drawEllipse (juce::Rectangle<float> (10.0f * s, 10.0f * s).withCentre ({ x, y }), juce::jmax (1.5f, 2.0f * s));
        }
        else if (id == "voices") // the chorus voices spread across the stereo field (a static picture)
        {
            g.setColour (colour::gridBeat);
            g.drawVerticalLine ((int) inner.getCentreX(), inner.getY(), inner.getBottom());
            const auto spread = 0.2f + 0.8f * param01 ("Movement");
            for (int i = 0; i < 8; ++i)
            {
                const auto t = (float) i / 7.0f;
                const auto x = inner.getCentreX() + (t - 0.5f) * inner.getWidth() * spread;
                g.setColour (curveColour.withAlpha (0.35f + 0.5f * (1.0f - std::abs (t - 0.5f))));
                g.fillRoundedRectangle (juce::Rectangle<float> (3.0f * s, inner.getHeight() * (0.3f + 0.4f * std::abs (std::sin ((float) i * 1.7f)))).withCentre ({ x, inner.getCentreY() }), 1.5f);
            }
        }
        else if (id == "panpad") // pan (x) and volume (y) as a crosshair
        {
            grid (6, 6);
            const auto x = inner.getX() + inner.getWidth() * param01 ("Pan");
            const auto y = inner.getBottom() - inner.getHeight() * param01 ("Volume");
            g.setColour (curveColour);
            g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
            g.drawHorizontalLine ((int) y, inner.getX(), inner.getRight());
            g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ x, y }));
        }
        else if (id == "waveshaper") // round 165: FL's point editor (the map: input across, level up)
        {
            grid (8, 8);
            g.setColour (colour::gridBar);
            g.drawLine ({ inner.getBottomLeft(), inner.getTopRight() }, 1.0f); // the identity, for reference
            const auto ws = wsState();
            const auto& table = wsTable (ws.points, wsUnipolar());
            strokeCurve ([&table, uni = wsUnipolar()] (float x) { return flshape::waveShaperLevelAt (table, uni, x); }, inner, false);
            const auto times = flshape::waveShaperTimes (ws.points);
            // tension handles (hollow, between the points), then the points
            for (std::size_t i = 1; i < ws.points.size(); ++i)
                if (const auto h = wsHandlePos (inner, ws, times, (int) i); h.x > -1.0f)
                {
                    const auto hot = (int) i == wsHoverHandle || (int) i == wsTension;
                    g.setColour (hot ? colour::textPrimary : curveColour.withAlpha (0.85f));
                    g.drawEllipse (juce::Rectangle<float> (8.0f * s, 8.0f * s).withCentre (h), juce::jmax (1.0f, 1.3f * s));
                }
            for (std::size_t i = 0; i < ws.points.size(); ++i)
            {
                const auto at = wsPos (inner, times[i], ws.points[i].y);
                const auto hot = (int) i == wsHoverPoint || (int) i == wsPoint;
                g.setColour (colour::bg0);
                g.fillEllipse (juce::Rectangle<float> (11.0f * s, 11.0f * s).withCentre (at));
                g.setColour (hot ? colour::textPrimary : curveColour);
                g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre (at));
            }
        }
        else if (id == "room") // nested walls: the room size and the decay
        {
            const auto size = 0.25f + 0.7f * param01 (item.param != nullptr ? item.param : "Room size");
            const auto c = inner.getCentre();
            for (int i = 0; i < 6; ++i)
            {
                const auto k = size * (1.0f - 0.14f * (float) i);
                const auto box = juce::Rectangle<float> (inner.getWidth() * k, inner.getHeight() * k * 0.8f).withCentre (c);
                g.setColour (curveColour.withAlpha (0.75f - 0.11f * (float) i));
                g.drawRoundedRectangle (box, 4.0f * s, juce::jmax (1.0f, 1.5f * s));
            }
        }
        else if (id == "maxcurve") // Maximus: the selected band's compression curve, edited with FL's gestures (round 168x)
            paintMaximusCurve (g, inner, fx);
        else if (id == "lpcurve" || id == "cvcurve" || id == "vxcurve") // Love Philter's articulators, Convolver's EQ, Vocodex's maps (round 173d3)
            paintPhilterCurve (g, inner, fx);
        else if (id == "vxmapsel") // Vocodex: the map shown (round 173d3)
            paintVxMapSelector (g, r);
        else if (id == "maxbands") // Maximus: the three bands over 20 Hz…20 kHz with their crossovers and the low cut
        {
            const auto raw = [&] (int p) { return maximusfx::stateParam (fx.state, p).value_or (maximusfx::stateParams()[(std::size_t) p].defaultValue); };
            const auto xOf = [&] (double hz) { return inner.getX() + inner.getWidth() * (float) (std::log (juce::jlimit (20.0, 20000.0, hz) / 20.0) / std::log (1000.0)); };
            auto lo = 30.0 * std::pow (533.33, raw (0) / 65536.0), hi = 30.0 * std::pow (533.33, raw (2) / 65536.0);
            if (lo > hi)
                std::swap (lo, hi);
            const float edges[4] { inner.getX(), xOf (lo), xOf (hi), inner.getRight() };
            static const char* names[3] { "Low", "Mid", "High" };
            for (int b = 0; b < 3; ++b)
            {
                const auto mode = raw (7 + 13 * b);
                const auto area = juce::Rectangle<float> (edges[b], inner.getY(), edges[b + 1] - edges[b], inner.getHeight());
                const auto c = peqview::bandColour (b);
                g.setColour (c.withAlpha (! fx.enabled || mode >= 2 ? 0.05f : (b == page ? 0.24f : 0.12f)));
                g.fillRect (area);
                g.setColour (b == page ? colour::textPrimary : colour::textSecondary);
                g.setFont (font (juce::jmax (8.0f, 10.0f * s), true));
                g.drawFittedText (caps (tr (names[b])) + (mode == 2 ? " · " + tr ("Muted") : mode == 3 ? " · " + tr ("Off") : juce::String()),
                                  area.reduced (2.0f * s).withHeight (14.0f * s).toNearestInt(), juce::Justification::centred, 1, 1.0f);
            }
            g.setColour (colour::textSecondary);
            for (int k = 1; k <= 2; ++k)
                g.drawVerticalLine ((int) edges[k], inner.getY(), inner.getBottom());
            if (raw (6) >= 0) // low cut
            {
                const auto x = xOf (5.0 * std::pow (16.0, raw (6) / 65536.0));
                g.setColour (accent.withAlpha (0.6f));
                g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
            }
            g.setColour (colour::textDisabled);
            g.setFont (font (juce::jmax (8.0f, 9.0f * s)));
            for (const auto hz : { 100.0, 1000.0, 10000.0 })
                g.drawText (hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + "k" : juce::String ((int) hz),
                            juce::Rectangle<float> (30.0f * s, 12.0f * s).withCentre ({ xOf (hz), inner.getBottom() - 6.0f * s }).toNearestInt(),
                            juce::Justification::centred, false);
            // FL's Monitor graph (round 190jd, live check 190iw Q7, q7-fl-maximus-playing-sheet.png): the blue 0 dB line
            // (2 px) and, while the song plays, the history scrolling right to left over the bands
            paintMonitor (g, inner, true, fx.enabled);
            g.setColour (juce::Colour (0xff5b98c9).withMultipliedAlpha (fx.enabled ? 1.0f : 0.4f));
            g.fillRect (inner.getX(), std::round (inner.getBottom() - inner.getHeight() * dynhistory::axis (1.0f)) - 1.0f, inner.getWidth(), juce::jmax (2.0f, 2.0f * s));
            if (monitorPaused) // (round 190oa, DP-27: FL's click on the Monitor pauses it)
                paintPauseCaption (g, inner);
        }
        else if (id == "pitchin" || id == "pitchout") // round 190oa (DP-81, capture 190oa C11): Pitcher's pitch strips
        {
            const auto cls = (node.locate ? 0.0f : liveMeter (id == "pitchin" ? 0 : 1)) - 1.0f; // (published + 1: 0 = none)
            const auto noteW = 33.0f * s, buttonW = 30.0f * s; // (the note buttons: 30 px every 33)
            g.setColour (colour::bg0);
            g.fillRect (r);
            g.setColour (colour::textDisabled);
            for (int n = 0; n <= 12; ++n)
                g.fillRect (r.getX() + noteW * (float) n + (n < 12 ? buttonW * 0.5f : -1.5f * s), r.getY(), juce::jmax (1.0f, s), r.getHeight());
            const auto x = cls >= 0.0f ? r.getX() + buttonW * 0.5f + noteW * juce::jlimit (0.0f, 11.99f, cls) : r.getX();
            g.setColour (juce::Colour (0xffe0352f).withMultipliedAlpha (fx.enabled ? 1.0f : 0.5f));
            g.fillRect (juce::Rectangle<float> (3.0f * s, r.getHeight() + 2.0f * s).withCentre ({ x + 1.5f * s, r.getCentreY() }));
        }
        else if (id == "maxspeed") // round 190oa (DP-27): FL's "Monitor scrolling speed" slider (left slow, right fast)
        {
            const auto t = r.reduced (2.0f * s, 0.0f);
            g.setColour (juce::Colour (0xff1c2124));
            g.fillRoundedRectangle (t, 2.0f * s);
            g.setColour (juce::Colour (0xff4a5258));
            g.fillRect (juce::Rectangle<float> (t.getWidth() - 6.0f * s, 1.0f * s).withCentre (t.getCentre()));
            g.setColour (juce::Colour (0xffb5bcc0));
            g.fillRect (juce::Rectangle<float> (5.0f * s, t.getHeight()).withCentre ({ t.getX() + 3.0f * s + maxSpeed * (t.getWidth() - 6.0f * s), t.getCentreY() }));
        }
        else if (id == "eq")
        {
            paintEq (g, r, fx);
            return;
        }
        else if (id == "grossbeat" || id.startsWith ("gb"))
        {
            paintGrossBeat (g, id, r, fx, item);
            return;
        }
        else if (id == "eqinfo") // the selected band, or how to use the graph
        {
            g.setColour (colour::bg1);
            g.fillRect (r);
            g.setFont (font (juce::jmax (9.0f, 11.0f * s)));
            if (eqSelected >= 0)
            {
                g.setColour (peqview::bandColour (eqSelected));
                g.drawFittedText (peqview::bandText (fx.params, eqSelected), r.reduced (4.0f * s, 0.0f).toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
            }
            else
            {
                g.setColour (colour::textSecondary);
                g.drawFittedText (tr ("Drag a handle (frequency and gain); mouse wheel = Q; right-click = type and key; double-click = 0 dB; Alt+click = reset; Ctrl = fine; Shift+click = solo while held (drag up / down: width)"),
                                  r.reduced (4.0f * s, 0.0f).toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
            }
            return;
        }
        else if (id == "filter")
        {
            grid (8, 4);
            const auto cutoff = param01 ("Cutoff");
            const auto reso = param01 ("Resonance");
            strokeCurve ([cutoff, reso] (float x) {
                const auto d = (x - cutoff) * 8.0f;
                const auto bump = reso * 0.35f * std::exp (-d * d);
                return 0.6f + bump - (x > cutoff ? (x - cutoff) * 2.2f : 0.0f);
            }, inner, true);
        }
        else if (id == "pitchgraph") // LYNX Tune: detected pitch, target, correction and the scrolling pitch graph
        {
            paintPitchDisplay (g, r, fx);
            return;
        }
        else if (id == "pitchtrace") // LYNX Tune (round 120): the scrolling pitch graph alone
        {
            paintPitchDisplay (g, r, fx, false);
            return;
        }
        else if (id == "pitchring") // LYNX Tune (round 120): the correction meter
        {
            paintPitchRing (g, r, fx);
            return;
        }
        else if (id == "tunekeys") // LYNX Tune (round 128): the keyboard with BYPASS / REMOVE and LATCH
        {
            paintTuneKeys (g, r, fx);
            return;
        }
        else if (id == "tuneautokey") // LYNX Tune (round 128): AUTO KEY
        {
            paintAutoKey (g, r);
            return;
        }
        else if (id == "hwping") // the hardware insert (round 164d): the round trip, the ping's state, what is missing
        {
            paintHwPing (g, r, fx);
            return;
        }
        else if (id == "grleds") // round 165: a ladder of reduction LEDs (Ridge Strip: the console's 3 / 6 / 10 / 14 / 20 dB)
        {
            const auto db = juce::jlimit (0.0f, 1.0f, liveMeter (item.steps)) * 30.0f;
            auto area = r.reduced (1.0f * s);
            const auto caption = area.removeFromBottom (14.0f * s);
            static const int steps[] { 20, 14, 10, 6, 3 };
            const auto h = area.getHeight() / 5.0f;
            g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
            for (int k = 0; k < 5; ++k)
            {
                const auto cell = juce::Rectangle<float> (area.getX(), area.getY() + h * (float) k, area.getWidth(), h);
                // round tp172c: the LED keeps to the ladder's width (a tall ladder kept growing it over its numbers)
                const auto d = juce::jmin (cell.getHeight() * 0.5f, cell.getWidth() * 0.34f);
                const auto led = juce::Rectangle<float> (d, d).withCentre ({ cell.getX() + 2.0f * s + d * 0.5f, cell.getCentreY() });
                const bool lit = fx.enabled && db >= (float) steps[k] - 0.05f;
                g.setColour (lit ? accent : colour::gridBeat);
                g.fillEllipse (led);
                if (lit)
                {
                    g.setColour (accent.withAlpha (0.35f));
                    g.drawEllipse (led.expanded (1.5f * s), 1.0f * s);
                }
                g.setColour (colour::textSecondary);
                g.drawText (juce::String (steps[k]), cell.withTrimmedLeft (led.getRight() - cell.getX() + 2.0f * s), juce::Justification::centredLeft, false);
            }
            if (item.label != nullptr && *item.label != 0)
            {
                g.setColour (colour::textSecondary);
                g.drawText (caps (tr (item.label)), caption, juce::Justification::centred, false);
            }
            return;
        }
        else if (id == "grmeter") // live gain reduction of the mixing suite (0..30 dB, from the right like a VU's GR)
        {
            const auto amount = juce::jlimit (0.0f, 1.0f, liveMeter (item.steps));
            const auto bar = r.reduced (1.5f * s);
            if (bar.getHeight() > 2.0f * bar.getWidth()) // a tall meter (Quell): the reduction grows downwards, 0 dB at the top
            {
                if (editorStyle() == skin::Style::themed && kind == EffectKind::quellDenoiser)
                {
                    // round tp172d: the reference's meter — a dark recessed well, a thin soft light bar, the scale
                    // printed on both sides, the held reduction in a small orange read-out
                    const auto box = bar.withTrimmedBottom (22.0f * s);
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3035), box.getX(), box.getY(), juce::Colour (0xff15171a), box.getX(), box.getBottom(), false));
                    g.fillRoundedRectangle (box, 6.0f * s);
                    g.setColour (juce::Colours::black.withAlpha (0.6f));
                    g.drawRoundedRectangle (box, 6.0f * s, 1.2f);
                    const auto well = box.reduced (box.getWidth() * 0.36f, 12.0f * s);
                    g.setColour (juce::Colour (0xff050607));
                    g.fillRoundedRectangle (well.expanded (3.0f * s), 3.0f * s);
                    g.setFont (font (juce::jmax (6.5f, 8.0f * s)));
                    for (int db = 0; db <= 30; db += 6)
                    {
                        const auto y = well.getY() + well.getHeight() * (float) db / 30.0f;
                        g.setColour (juce::Colour (0xffb9bec4));
                        g.drawHorizontalLine ((int) y, box.getX() + 4.0f * s, well.getX() - 6.0f * s);
                        g.drawHorizontalLine ((int) y, well.getRight() + 6.0f * s, box.getRight() - 4.0f * s);
                        g.drawText (juce::String (-db), juce::Rectangle<float> (box.getX() + 2.0f * s, y - 10.0f * s, well.getX() - box.getX() - 8.0f * s, 9.0f * s), juce::Justification::centredRight, false);
                        g.drawText (juce::String (-db), juce::Rectangle<float> (well.getRight() + 6.0f * s, y - 10.0f * s, box.getRight() - well.getRight() - 8.0f * s, 9.0f * s), juce::Justification::centredLeft, false);
                    }
                    const auto fill = well.reduced (well.getWidth() * 0.25f, 0.0f).withHeight (well.getHeight() * amount);
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8ecef).withAlpha (fx.enabled ? 0.75f : 0.3f), fill.getX(), 0.0f, juce::Colour (0xff8a9096).withAlpha (fx.enabled ? 0.6f : 0.25f), fill.getRight(), 0.0f, false));
                    g.fillRect (fill);
                    grHold = juce::jmax (grHold, amount);
                    const auto readout = juce::Rectangle<float> (bar.getCentreX() - 22.0f * s, bar.getBottom() - 18.0f * s, 44.0f * s, 16.0f * s);
                    g.setColour (juce::Colour (0xff070809));
                    g.fillRoundedRectangle (readout, 3.0f * s);
                    g.setColour (skin::valueColour (false));
                    g.drawText (grHold > 0.0005f ? juce::String (-grHold * 30.0f, 1) : juce::String ("0.0"), readout, juce::Justification::centred, false);
                    return;
                }
                const auto well = bar.reduced (0.0f, 4.0f * s).withTrimmedBottom (14.0f * s);
                g.setColour (colour::gridBeat);
                g.setFont (font (8.5f * s));
                for (int db = 0; db <= 30; db += 6)
                {
                    const auto y = well.getY() + well.getHeight() * (float) db / 30.0f;
                    g.setColour (colour::gridBeat);
                    g.drawHorizontalLine ((int) y, well.getX(), well.getRight());
                    g.setColour (colour::textSecondary);
                    g.drawText (juce::String (-db), juce::Rectangle<float> (well.getX(), y - 10.0f * s, 22.0f * s, 10.0f * s), juce::Justification::centredLeft, false);
                }
                g.setColour ((fx.enabled ? accent : colour::textDisabled).withAlpha (0.85f));
                g.fillRoundedRectangle (well.withTrimmedLeft (well.getWidth() * 0.35f).withHeight (well.getHeight() * amount), radius::sm);
                // round 137: the read-out holds the deepest reduction (the reference's peak box; click the meter = reset)
                grHold = juce::jmax (grHold, amount);
                g.setColour (colour::textSecondary);
                g.drawText ((grHold > 0.0005f ? juce::String (-grHold * 30.0f, 1) : juce::String ("0.0")) + " dB", bar.withTop (bar.getBottom() - 14.0f * s), juce::Justification::centred, false);
                return;
            }
            g.setColour (colour::gridBeat);
            for (int db = 3; db < 30; db += 3)
                g.drawVerticalLine ((int) (bar.getRight() - bar.getWidth() * (float) db / 30.0f), bar.getY(), bar.getBottom());
            g.setColour ((fx.enabled ? accent : colour::textDisabled).withAlpha (0.85f));
            g.fillRoundedRectangle (bar.withLeft (bar.getRight() - bar.getWidth() * amount), radius::sm);
            if (item.label != nullptr && *item.label != 0)
            {
                g.setColour (colour::textSecondary);
                g.setFont (font (juce::jmax (7.0f, juce::jmin (10.0f * s, bar.getHeight() * 0.95f)), true));
                g.drawText (caps (tr (item.label)) + "  " + juce::String (amount * 30.0f, 1) + " dB", bar.reduced (3.0f * s, 0.0f),
                            juce::Justification::centredLeft, false);
            }
            return;
        }
        else if (id == "faderscale") // round 137: a 0 … 100 scale beside a tall fader (the reference prints it on both sides)
        {
            auto area = r.withTrimmedBottom (13.0f * s);
            const auto top = area.getY() + 5.0f * s, bottom = area.getBottom() - 5.0f * s;
            g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
            for (int k = 0; k <= 100; k += 10)
            {
                const auto y = bottom - (bottom - top) * (float) k / 100.0f;
                const auto right = item.steps == 1; // round tp172d: the scale on the fader's right side, mirrored
                g.setColour (colour::gridBeat);
                if (right) g.drawHorizontalLine ((int) y, area.getX(), area.getX() + 6.0f * s);
                else g.drawHorizontalLine ((int) y, area.getRight() - 6.0f * s, area.getRight());
                g.setColour (skin::captionColour().getAlpha() > 0 && editorStyle() == skin::Style::themed ? skin::captionColour().withAlpha (0.75f) : colour::textSecondary);
                g.drawText (juce::String (k), juce::Rectangle<float> (right ? area.getX() + 8.0f * s : area.getX(), y - 5.0f * s, area.getWidth() - 8.0f * s, 10.0f * s),
                            right ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
            }
            return;
        }
        else if (id == "surroundradar") // round 190ya (issue #289): the Surround Panner's ring, its speakers and the source
        {
            namespace sp = surround::panner;
            const auto channels = sp::layoutChannels (fx.params[(std::size_t) sp::layout]);
            const auto azimuth = sp::azimuthDegrees (fx.params[(std::size_t) sp::azimuth]);
            const auto spread = juce::jlimit (0.0f, 1.0f, fx.params[(std::size_t) sp::spread]);
            std::array<float, surround::maxChannels> gains {};
            surround::vbapGains (channels, azimuth, spread, gains);
            const auto area = r.reduced (6.0f * s);
            const auto side = juce::jmin (area.getWidth(), area.getHeight());
            const auto circle = juce::Rectangle<float> (side, side).withCentre (area.getCentre()).reduced (14.0f * s);
            const auto c = circle.getCentre();
            const auto radius = circle.getWidth() * 0.5f;
            const auto at = [&] (float degrees, float k) {
                const auto a = juce::degreesToRadians (degrees);
                return juce::Point<float> (c.x + radius * k * std::sin (a), c.y - radius * k * std::cos (a));
            };
            g.setColour (colour::bg0);
            g.fillEllipse (circle);
            g.setColour (colour::gridBar);
            g.drawEllipse (circle, 1.0f);
            g.drawEllipse (circle.reduced (radius * 0.5f), 1.0f);
            g.drawLine (c.x, circle.getY(), c.x, circle.getBottom(), 1.0f);
            g.drawLine (circle.getX(), c.y, circle.getRight(), c.y, 1.0f);
            // the speakers: lit by the gain they get now
            const auto ring = surround::ringOf (channels);
            g.setFont (font (juce::jmax (7.5f, 9.0f * s), true));
            for (int i = 0; i < ring.count; ++i)
            {
                const auto k = ring.channel[(std::size_t) i];
                const auto p = at (ring.azimuth[(std::size_t) i], 1.0f);
                const auto lit = juce::jlimit (0.0f, 1.0f, gains[(std::size_t) k]);
                g.setColour (colour::bg4.interpolatedWith (accent, lit));
                g.fillEllipse (juce::Rectangle<float> (11.0f * s, 11.0f * s).withCentre (p));
                g.setColour (lit > 0.05f ? colour::textPrimary : colour::textSecondary);
                const auto label = at (ring.azimuth[(std::size_t) i], 1.0f + 15.0f * s / radius);
                g.drawText (surround::channelLabel (channels, k), juce::Rectangle<float> (30.0f * s, 12.0f * s).withCentre (label), juce::Justification::centred, false);
            }
            // the source: nearer the centre as it spreads
            const auto src = at (azimuth, 1.0f - 0.7f * spread);
            g.setColour (colour::textSecondary.withAlpha (0.5f));
            g.drawLine (c.x, c.y, src.x, src.y, 1.0f);
            g.setColour (fx.enabled ? accent : colour::textDisabled);
            g.fillEllipse (juce::Rectangle<float> (13.0f * s, 13.0f * s).withCentre (src));
            g.setColour (colour::textPrimary);
            g.drawEllipse (juce::Rectangle<float> (13.0f * s, 13.0f * s).withCentre (src), 1.0f);
            return;
        }
        else if (id == "panpos") // round 135: where the panner has the sound now (the rhythmic panners' L … C … R strip)
        {
            const auto at = juce::jlimit (0.0f, 1.0f, liveMeter (1));
            constexpr int segments = 29;
            const auto area = r.reduced (2.0f * s);
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (area, 3.0f * s);
            const auto w = area.getWidth() / (float) segments;
            for (int k = 0; k < segments; ++k)
            {
                const auto centre = ((float) k + 0.5f) / (float) segments;
                const auto d = std::abs (centre - at) * (float) segments;
                const auto glow = juce::jlimit (0.0f, 1.0f, 1.0f - d / 2.5f);
                const auto cell = juce::Rectangle<float> (area.getX() + w * (float) k, area.getY(), w, area.getHeight()).reduced (1.0f * s, 3.0f * s);
                g.setColour (accent.withAlpha (0.10f + 0.90f * glow * glow));
                g.fillRoundedRectangle (cell, 1.5f * s);
            }
            g.setColour (colour::textSecondary.withAlpha (0.5f));
            g.drawVerticalLine ((int) area.getCentreX(), area.getY(), area.getBottom());
            return;
        }
        else if (id == "iometer") // round 129: input and output peak meters with peak holds and read-outs (−48 … 0 dBFS)
        {
            // the originals' level meters (SSL E-Channel's IN / OUT meter, RComp's input and output, Doubler's output)
            const auto fracOf = [] (float linear) { return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (juce::jmax (1e-6f, linear)) + 48.0f) / 48.0f); };
            const auto base = item.steps > 0 ? item.steps : 2; // round 135w: the engine's meter outputs (LYNX Tune: 3 / 4)
            const auto only = item.colour; // round tp172c7: 0 / 1 = the input or the output bar alone (Kiln's side columns)
            if (only != 1) ioMeters[0].update (fracOf (liveMeter (base)), 0.02f);
            if (only != 0) ioMeters[1].update (fracOf (liveMeter (base + 1)), 0.02f);
            ioClip = ioClip || liveMeter (base + 1) >= 0.999f; // round 135w: the clip lamp (Doubler's), click to reset
            const auto labelH = 13.0f * s, readH = 13.0f * s;
            auto area = r.reduced (2.0f * s);
            const auto top = area.removeFromTop (labelH), bottom = area.removeFromBottom (readH);
            const auto scaleW = 18.0f * s;
            auto bars = area.withTrimmedLeft (scaleW);
            g.setFont (font (juce::jmax (7.0f, 8.0f * s)));
            for (int db = 0; db >= -48; db -= 12)
            {
                const auto y = bars.getY() + bars.getHeight() * (float) -db / 48.0f;
                g.setColour (colour::gridBeat);
                g.drawHorizontalLine ((int) y, bars.getX(), bars.getRight());
                g.setColour (colour::textSecondary);
                g.drawText (juce::String (db), juce::Rectangle<float> (area.getX(), y - 6.0f * s, scaleW - 2.0f * s, 12.0f * s), juce::Justification::centredRight, false);
            }
            const auto w = bars.getWidth() / (only == 0 || only == 1 ? 1.0f : 2.0f);
            const char* names[] = { TR_NOOP ("In"), TR_NOOP ("Out") };
            if (kind == EffectKind::hardwareInsert) // round 164d: what goes to the gear and what comes back
                names[0] = TR_NOOP ("Send"), names[1] = TR_NOOP ("Return");
            for (int k = (only == 1 ? 1 : 0); k < (only == 0 ? 1 : 2); ++k)
            {
                const auto bar = juce::Rectangle<float> (bars.getX() + w * (float) (only == 1 ? 0 : k), bars.getY(), w, bars.getHeight()).reduced (3.0f * s, 0.0f);
                skin::meter (g, bar, ioMeters[(std::size_t) k].level, ioMeters[(std::size_t) k].peak, true);
                const auto column = juce::Rectangle<float> (bar.getX() - 4.0f * s, 0.0f, bar.getWidth() + 8.0f * s, 0.0f);
                g.setColour (colour::textSecondary);
                g.setFont (font (juce::jmax (7.0f, 8.5f * s), true));
                if (k == 1 && ioClip) // round 135w: the output clipped since the last click
                {
                    g.setColour (colour::meterClip);
                    g.fillRoundedRectangle (column.withY (top.getY()).withHeight (labelH).reduced (4.0f * s, 1.0f * s), radius::sm);
                    g.setColour (colour::textPrimary);
                }
                g.drawText (caps (tr (names[k])), column.withY (top.getY()).withHeight (labelH), juce::Justification::centred, false);
                const auto peakDb = ioMeters[(std::size_t) k].peak * 48.0f - 48.0f;
                g.setColour (peakDb > -0.1f ? colour::meterClip : colour::textPrimary);
                g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
                g.drawText (ioMeters[(std::size_t) k].peak > 0.001f ? juce::String (peakDb, 1) : juce::String ("-inf"),
                            column.withY (bottom.getY()).withHeight (readH), juce::Justification::centred, false);
            }
            return;
        }
        else if (id == "diptychlines") // round 190vk (issue #398): Diptych's two lines, swept by one LFO in opposite phase
        {
            namespace d = diptych;
            const auto& m = d::modes[d::modeOf (fx.params[(std::size_t) d::mode])];
            auto phase = juce::jlimit (0.0f, 1.0f, liveMeter (7));
            if (demoDisplays && phase == 0.0f)
                phase = 0.3f;
            const auto area = r.reduced (8.0f * s, 6.0f * s);
            const auto plot = area.withTrimmedTop (14.0f * s).withTrimmedBottom (4.0f * s);
            // each line's delay about the common base, on a scale where the deepest mode fills the height
            const auto& deepest = d::modes[d::modeCount - 1];
            const auto extent = d::offsetMs (deepest) + 0.5 * deepest.sweepMs;
            const auto offset = d::offsetMs (m) / extent, depth = 0.5 * m.sweepMs / extent;
            g.setColour (colour::gridBar);
            g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
            const auto tri = [] (double ph) { ph -= std::floor (ph); return ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph; };
            const juce::Colour lineColour[2] { curveColour, fx.enabled ? colour::info : colour::textDisabled };
            constexpr int points = 160;
            for (int line = 0; line < 2; ++line)
            {
                juce::Path path;
                for (int i = 0; i <= points; ++i)
                {
                    const auto t = 2.0 * (double) i / points; // two LFO cycles
                    const auto y = (line == 0 ? 1.0 : -1.0) * (offset + tri (t) * depth);
                    const juce::Point<float> pt { plot.getX() + plot.getWidth() * (float) i / (float) points, plot.getCentreY() - plot.getHeight() * 0.45f * (float) y };
                    if (i == 0) path.startNewSubPath (pt); else path.lineTo (pt);
                }
                skin::glowStroke (g, path, lineColour[line], juce::jmax (1.5f, 2.0f * s), fx.enabled ? 1.0f : 0.0f);
            }
            // now: the LFO's place in the first cycle, a dot on each line
            const auto x = plot.getX() + plot.getWidth() * 0.5f * phase;
            g.setColour (colour::textSecondary.withAlpha (0.5f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            for (int line = 0; line < 2; ++line)
            {
                const auto y = plot.getCentreY() - plot.getHeight() * 0.45f * (float) ((line == 0 ? 1.0 : -1.0) * (offset + tri (phase) * depth));
                g.setColour (lineColour[line]);
                g.fillEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre ({ x, y }));
            }
            g.setFont (font (juce::jmax (8.0f, 9.5f * s), true));
            g.setColour (colour::textSecondary);
            g.drawText (caps (tr ("Mode")) + " " + juce::String (m.name) + "   " + juce::String (m.rateHz, 2) + " Hz   "
                            + juce::String (m.baseMs - d::offsetMs (m) - 0.5 * m.sweepMs, 2) + juce::String::fromUTF8 (" \xe2\x80\x93 ") // round 190yz: a range dash (the "…" read as cut text)
                            + juce::String (m.baseMs + d::offsetMs (m) + 0.5 * m.sweepMs, 2) + " ms",
                        area.withHeight (13.0f * s), juce::Justification::topLeft, false);
            g.setColour (lineColour[0]);
            g.drawText (tr ("Line A"), area.withHeight (13.0f * s).withTrimmedRight (52.0f * s), juce::Justification::topRight, false);
            g.setColour (lineColour[1]);
            g.drawText (tr ("Line B"), area.withHeight (13.0f * s), juce::Justification::topRight, false);
            return;
        }
        else if (id == "compander") // round 190vk (issue #398): Diptych's compander gain now and the level at the BBD's charge limit
        {
            auto gainDb = liveMeter (5), line = liveMeter (6);
            if (demoDisplays && gainDb == 0.0f && line == 0.0f)
                gainDb = 4.5f, line = 0.62f;
            compHold = std::abs (gainDb) > std::abs (compHold) ? gainDb : compHold + 0.2f * (gainDb - compHold);
            lineHold = juce::jmax (line, lineHold * 0.92f);
            const auto labelH = 13.0f * s, readH = 13.0f * s;
            auto area = r.reduced (4.0f * s);
            const auto top = area.removeFromTop (labelH), bottom = area.removeFromBottom (readH);
            const auto half = area.getWidth() * 0.5f;
            g.setFont (font (juce::jmax (7.0f, 8.5f * s), true));
            g.setColour (colour::textSecondary);
            g.drawText (caps (tr ("Gain")), top.withWidth (half), juce::Justification::centred, false);
            g.drawText (caps (tr ("Line")), top.withTrimmedLeft (half), juce::Justification::centred, false);
            // the compressor's gain, ±24 dB about the centre (the expander mirrors it)
            const auto gainWell = area.withWidth (half).reduced (half * 0.28f, 0.0f);
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (gainWell, radius::sm);
            g.setFont (font (juce::jmax (6.5f, 7.5f * s)));
            for (const auto db : { 24, 12, 0, -12, -24 })
            {
                const auto y = gainWell.getCentreY() - gainWell.getHeight() * 0.5f * (float) db / 24.0f;
                g.setColour (db == 0 ? colour::textSecondary.withAlpha (0.6f) : colour::gridBeat);
                g.drawHorizontalLine ((int) y, gainWell.getX(), gainWell.getRight());
                g.setColour (colour::textDisabled);
                g.drawText (juce::String (db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (area.getX(), y - 5.0f * s, gainWell.getX() - area.getX() - 2.0f * s, 10.0f * s),
                            juce::Justification::centredRight, false);
            }
            const auto shown = juce::jlimit (-24.0f, 24.0f, compHold);
            const auto y0 = gainWell.getCentreY(), y1 = y0 - gainWell.getHeight() * 0.5f * shown / 24.0f;
            g.setColour ((fx.enabled ? accent : colour::textDisabled).withAlpha (0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (gainWell.getX() + 2.0f * s, juce::jmin (y0, y1), gainWell.getWidth() - 4.0f * s, juce::jmax (1.5f * s, std::abs (y1 - y0))), radius::sm);
            // the line's level against its charge limit (1 = the knee); past it the BBD saturates (the "dirty" side)
            const auto lineWell = area.withTrimmedLeft (half).reduced (half * 0.28f, 0.0f);
            g.setColour (colour::bg0);
            g.fillRoundedRectangle (lineWell, radius::sm);
            const auto lineY = [&lineWell] (float v) { return lineWell.getBottom() - lineWell.getHeight() * juce::jlimit (0.0f, 1.0f, v / 2.0f); };
            const auto level = juce::jlimit (0.0f, 2.0f, lineHold);
            const auto hot = colour::meterClip;
            g.setColour ((fx.enabled ? (level > 1.0f ? hot : accent) : colour::textDisabled).withAlpha (0.85f));
            g.fillRoundedRectangle (lineWell.withTop (lineY (level)).reduced (2.0f * s, 0.0f), radius::sm);
            g.setColour (hot.withAlpha (0.7f));
            g.drawHorizontalLine ((int) lineY (1.0f), lineWell.getX(), lineWell.getRight());
            g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
            g.setColour (colour::textPrimary);
            g.drawText (juce::String (compHold >= 0.0f ? "+" : "") + juce::String (compHold, 1), bottom.withWidth (half), juce::Justification::centred, false);
            g.setColour (level > 1.0f ? hot : colour::textPrimary);
            g.drawText (level > 0.001f ? juce::String (20.0f * std::log10 (juce::jmax (1.0e-4f, level)), 1) : juce::String ("-inf"), bottom.withTrimmedLeft (half),
                        juce::Justification::centred, false);
            return;
        }
        else if (id == "gcmeter") // round 152: RComp's bipolar gain-change meter (+6 … 0 … −12, deeper reductions compressed)
        {
            // the engine's control output 5 = the block's signed gain change in dB (negative = reduction, positive = the
            // upward expansion below 1 : 1); the bar grows from the 0 dB line, the read-out holds the largest change
            const auto change = liveMeter (5);
            gcLevel = std::abs (change) > std::abs (gcLevel) ? change : gcLevel + 0.25f * (change - gcLevel);
            if (std::abs (change) > std::abs (gcHold))
                gcHold = change;
            static constexpr float dbs[] { 9.0f, 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -12.0f, -24.0f, -30.0f };
            static constexpr float fracs[] { 0.0f, 0.08f, 0.20f, 0.38f, 0.53f, 0.66f, 0.80f, 0.94f, 1.0f };
            const auto fracOf = [] (float db)
            {
                db = juce::jlimit (-30.0f, 9.0f, db);
                for (int k = 0; k + 1 < 9; ++k)
                    if (db >= dbs[k + 1])
                        return fracs[k] + (fracs[k + 1] - fracs[k]) * (dbs[k] - db) / (dbs[k] - dbs[k + 1]);
                return 1.0f;
            };
            const auto readH = 14.0f * s;
            auto area = r.reduced (2.0f * s);
            const auto bottom = area.removeFromBottom (readH);
            g.setColour (colour::bg3);
            g.fillRoundedRectangle (area, radius::sm * s);
            const auto scaleW = 20.0f * s;
            const auto well = area.withTrimmedLeft (scaleW).reduced (3.0f * s, 4.0f * s);
            g.setFont (font (juce::jmax (7.0f, 8.0f * s)));
            for (const auto db : { 6, 3, 0, -3, -6, -12, -24 })
            {
                const auto y = well.getY() + well.getHeight() * fracOf ((float) db);
                g.setColour (db == 0 ? colour::textSecondary.withAlpha (0.6f) : colour::gridBeat);
                g.drawHorizontalLine ((int) y, well.getX(), well.getRight());
                g.setColour (colour::textSecondary);
                g.drawText (juce::String (db), juce::Rectangle<float> (area.getX(), y - 5.0f * s, scaleW - 2.0f * s, 10.0f * s), juce::Justification::centredRight, false);
            }
            const auto y0 = well.getY() + well.getHeight() * fracOf (0.0f), y1 = well.getY() + well.getHeight() * fracOf (gcLevel);
            g.setColour ((fx.enabled ? accent : colour::textDisabled).withAlpha (gcLevel > 0.0f ? 0.55f : 0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (well.getX() + well.getWidth() * 0.2f, std::min (y0, y1), well.getWidth() * 0.6f, std::abs (y1 - y0)), radius::sm);
            g.setColour (colour::textPrimary);
            g.setFont (font (juce::jmax (7.0f, 9.0f * s)));
            g.drawText (std::abs (gcHold) > 0.05f ? juce::String (gcHold, 1) : juce::String ("0.0"), bottom, juce::Justification::centred, false);
            return;
        }
        else if (id == "limitpill") // round 135w: the output limiter's activity pill (RComp's), lit while it limits
        {
            const auto active = liveMeter (4) > 0.001f;
            g.setColour (active ? juce::Colour (0xffe5383b) : colour::bg3);
            g.fillRoundedRectangle (r.reduced (1.0f * s), r.getHeight() * 0.5f);
            return;
        }
        else if (id == "outmeter") // round 135w: an output peak meter with a clip lamp and the highest peak (click: reset)
        {
            // H-Delay's output meter (0 … −48 dB) and peak lamp, DeEsser's output meter (−30 … 0, `steps` = 30)
            const auto range = (float) (item.steps > 0 ? item.steps : 48);
            const auto peakNow = liveMeter (3);
            const auto fracOf = [range] (float linear) { return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (juce::jmax (1e-6f, linear)) + range) / range); };
            outMeter.update (fracOf (peakNow), 0.02f);
            outMax = juce::jmax (outMax, peakNow);
            outClip = outClip || peakNow >= 0.999f;
            const auto lampH = 10.0f * s, readH = 13.0f * s;
            auto area = r.reduced (2.0f * s);
            const auto lamp = area.removeFromTop (lampH).withSizeKeepingCentre (juce::jmin (area.getWidth(), 16.0f * s), lampH - 2.0f * s);
            area.removeFromTop (2.0f * s);
            const auto bottom = area.removeFromBottom (readH);
            g.setColour (outClip ? colour::meterClip : colour::bg3); // (round 190zp-a: the one clip red, theme::colour::meterClip)
            g.fillRoundedRectangle (lamp, radius::sm);
            const auto scaleW = juce::jmin (16.0f * s, area.getWidth() * 0.45f);
            auto bar = area.withTrimmedLeft (scaleW).reduced (2.0f * s, 0.0f);
            g.setFont (font (juce::jmax (6.5f, 7.5f * s)));
            const int stepDb = range > 36.0f ? 12 : 6;
            for (int db = 0; db >= -(int) range; db -= stepDb)
            {
                const auto y = bar.getY() + bar.getHeight() * (float) -db / range;
                g.setColour (colour::gridBeat);
                g.drawHorizontalLine ((int) y, bar.getX(), bar.getRight());
                g.setColour (colour::textSecondary);
                g.drawText (juce::String (db), juce::Rectangle<float> (area.getX(), y - 5.0f * s, scaleW - 1.0f * s, 10.0f * s), juce::Justification::centredRight, false);
            }
            skin::meter (g, bar, outMeter.level, outMeter.peak, true);
            const auto maxDb = 20.0f * std::log10 (juce::jmax (1e-6f, outMax));
            g.setColour (maxDb > -0.1f ? colour::meterClip : colour::textPrimary);
            g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
            g.drawText (outMax > 1e-5f ? juce::String (maxDb, 1) : juce::String ("-inf"), bottom, juce::Justification::centred, false);
            return;
        }
        else if (id == "taptempo") // round 129: a tap pad (H-Delay's TAP): tap twice or more to set the delay time
        {
            const auto lit = juce::Time::getMillisecondCounter() - lastTap < 150;
            if (skin::ledReadouts()) // round tp172d: EchoBoy's TAP TEMPO — a square key and the tempo on a red LED read-out
            {
                const auto key = r.withWidth (r.getHeight());
                skin::hwKey (g, key, lit, false);
                auto bpm = tapBpm;
                if (bpm <= 0.0)
                {
                    const auto timeParam = plugui::paramIndex (kind, item.param);
                    const auto t = timeParam >= 0 ? valueText (timeParam, fx.params[(std::size_t) timeParam]) : juce::String();
                    const auto ms = t.endsWith (" ms") ? t.getDoubleValue() : t.endsWith (" s") ? t.getDoubleValue() * 1000.0 : 0.0;
                    bpm = ms > 0.0 ? 60000.0 / ms : 0.0;
                }
                ledReadout (g, r.withTrimmedLeft (key.getWidth() + 4.0f * s).reduced (0.0f, r.getHeight() * 0.18f),
                            bpm > 0.0 ? juce::String (bpm, 1) + " bpm" : juce::String ("--- bpm"), s, fx.enabled);
                return;
            }
            skin::button (g, r, lit, false, accent, radius::sm * s);
            g.setColour (lit ? skin::litText (accent) : colour::textSecondary);
            g.setFont (font (juce::jmax (7.0f, 10.0f * s), true));
            g.drawText (tapBpm > 0.0 ? caps (tr ("Tap")) + "  " + juce::String (tapBpm, 1) : caps (tr ("Tap")), r, juce::Justification::centred, false);
            return;
        }
        else if (id == "vumeter") // round 114: an analog-style VU needle showing the gain reduction (the optical leveler)
        {
            // gain reduction (needle down from 0 VU) or the output level (0 VU = −18 dBFS), like the reference's selector
            // round 129: input / gain reduction / output, like the reference's VU DISPLAY selector (round 165x: the "VU display" parameter)
            syncVuMode();
            const auto level = liveMeter (vuMode == 1 ? 2 : 3);
            const auto target = vuMode != 0 ? -juce::jlimit (-3.0f, 30.0f, -(20.0f * std::log10 (juce::jmax (1e-6f, level)) + 18.0f))
                                            : -juce::jlimit (0.0f, 1.0f, liveMeter (item.steps)) * 30.0f;
            vuNeedle += (-target - vuNeedle) * 0.35f; // a meter's inertia (~300 ms at the 30 Hz refresh)
            auto face = r.reduced (2.0f * s);
            if (skin::vuBezel()) // round tp172d (look slice): a chrome bezel round the meter window
            {
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.fillRoundedRectangle (r.translated (0.0f, 2.0f * s), 10.0f * s);
                const auto dark = skin::vuBezelDark(); // (slice 8: an opto leveler's gunmetal frame)
                g.setGradientFill (juce::ColourGradient (juce::Colour (dark ? 0xff5a5c60 : 0xffe6e8ea), 0.0f, r.getY(), juce::Colour (dark ? 0xff1c1d1f : 0xff4a4c50), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, 10.0f * s);
                g.setGradientFill (juce::ColourGradient (juce::Colour (dark ? 0xff202124 : 0xff2e3034), 0.0f, r.getY(), juce::Colour (dark ? 0xff4b4d51 : 0xffb8babe), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r.reduced (4.0f * s), 8.0f * s);
                g.setColour (juce::Colour (0xff101010));
                g.fillRoundedRectangle (r.reduced (6.0f * s), 7.0f * s);
                face = r.reduced (9.0f * s);
            }
            g.setColour (juce::Colour (0xffd9cfb4).withAlpha (fx.enabled ? 1.0f : 0.5f));
            g.fillRoundedRectangle (face, radius::lg * s);
            if (kind == EffectKind::kilnChannel) // round tp172c7: the console's lamp-lit amber face, warmer in the middle
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6c66a).withAlpha (fx.enabled ? 1.0f : 0.5f), face.getCentreX(), face.getCentreY(),
                                                         juce::Colour (0xffb8822e).withAlpha (fx.enabled ? 1.0f : 0.5f), face.getX(), face.getY(), true));
                g.fillRoundedRectangle (face, radius::lg * s);
            }
            g.setColour (colour::bg0);
            g.drawRoundedRectangle (face, radius::lg * s, 2.0f * s);
            const juce::Point<float> pivot { face.getCentreX(), face.getBottom() + face.getHeight() * 0.18f };
            const auto radiusV = face.getHeight() * 0.92f;
            const auto fracOf = [] (float db) { // the VU scale: −20 … +3 on a linear-voltage law
                const auto lo = std::pow (10.0f, -1.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
                return juce::jlimit (0.0f, 1.0f, (std::pow (10.0f, db / 20.0f) - lo) / (hi - lo));
            };
            const auto angleOf = [&] (float db) { return juce::MathConstants<float>::pi * (-0.27f + 0.54f * fracOf (db)); };
            g.setFont (font (juce::jmax (7.0f, 9.0f * s), true));
            for (const auto db : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
            {
                const auto a = angleOf (db);
                const juce::Point<float> dir { std::sin (a), -std::cos (a) };
                g.setColour (db > 0.0f ? juce::Colour (0xffb3261e) : juce::Colour (0xff2a2622));
                g.drawLine ({ pivot + dir * (radiusV * 0.86f), pivot + dir * (radiusV * 0.95f) }, 1.4f * s);
                if (db == -20.0f || db == -10.0f || db == -5.0f || db == -3.0f || db == 0.0f || db == 3.0f)
                    g.drawText (db > 0.0f ? "+" + juce::String ((int) db) : juce::String ((int) db),
                                juce::Rectangle<float> (24.0f * s, 12.0f * s).withCentre (pivot + dir * (radiusV * 1.04f)).toNearestInt(), juce::Justification::centred, false);
            }
            g.setColour (juce::Colour (0xffb3261e).withAlpha (0.8f));
            juce::Path redArc;
            redArc.addCentredArc (pivot.x, pivot.y, radiusV * 0.9f, radiusV * 0.9f, 0.0f, angleOf (0.0f), angleOf (3.0f), true);
            g.strokePath (redArc, juce::PathStrokeType (3.0f * s));
            g.setColour (juce::Colour (0xff2a2622));
            g.setFont (font (juce::jmax (8.0f, 11.0f * s), true));
            g.drawText ("VU", face.withTop (face.getY() + face.getHeight() * 0.5f).withHeight (16.0f * s).toNearestInt(), juce::Justification::centred, false);
            g.setFont (font (juce::jmax (7.0f, 8.5f * s)));
            g.drawText ((vuMode == 2 ? tr ("Output") : vuMode == 1 ? tr ("Input") : tr ("Gain reduction")) + "  " + juce::String (-vuNeedle, 1) + (vuMode != 0 ? " VU" : " dB"), face.withTop (face.getBottom() - 16.0f * s).toNearestInt(), juce::Justification::centred, false);
            // the needle
            const auto a = angleOf (-vuNeedle);
            const juce::Point<float> dir { std::sin (a), -std::cos (a) };
            g.saveState();
            g.reduceClipRegion (face.toNearestInt());
            g.setColour (juce::Colour (0xff141210));
            g.drawLine ({ pivot + dir * (radiusV * 0.25f), pivot + dir * (radiusV * 0.97f) }, 1.6f * s);
            g.restoreState();
            return;
        }
        else if (id == "ridgeeq") // the strip's EQ + filters (20 Hz .. 20 kHz, ±20 dB)
        {
            grid (10, 4);
            const auto params = fx.params;
            strokeCurve ([&params] (float x) {
                const auto hz = 20.0 * std::pow (1000.0, (double) x);
                return 0.5f + (float) mixsuite::ridge::responseDb (params, 48000.0, hz) / 40.0f;
            }, inner, false);
        }
        else if (id == "ridgecomp") // compressor's static curve (−60 .. 0 dB in and out)
        {
            grid (6, 4);
            const auto params = fx.params;
            strokeCurve ([&params] (float x) {
                return 1.0f + (float) mixsuite::ridge::compressorCurveDb (params, (double) (x - 1.0f) * 60.0) / 60.0f;
            }, inner, true);
        }
        else if (id == "hushband") // the detector's filter (high-pass or band) at the frequency, 1 .. 20 kHz
        {
            grid (8, 4);
            const auto f0 = mixsuite::hush::hpHz (param01 ("Frequency"), param01 ("Range law") >= 0.5f && param01 ("Voicing") < 0.5f); // round 165x
            const auto band = param01 ("Band detector") >= 0.5f;
            strokeCurve ([f0, band] (float x) {
                const auto u = 1000.0 * std::pow (20.0, (double) x) / f0;
                const auto u2 = u * u;
                const auto mag = band ? (u / 1.4) / std::sqrt ((1.0 - u2) * (1.0 - u2) + u2 / (1.4 * 1.4))
                                      : u2 / std::sqrt ((1.0 - u2) * (1.0 - u2) + 2.0 * u2);
                return 0.9f + (float) (20.0 * std::log10 (std::max (1e-6, mag))) / 40.0f;
            }, inner, true);
        }
        else if (id == "embercurve") // the style's transfer curve at the drive (x = ±1: the peaks of a −12 dBFS sine)
        {
            grid (4, 4);
            const auto style = mixsuite::ember::styleOf (param01 ("Style"));
            const auto drive = 0.25f * (float) std::pow (10.0, mixsuite::ember::driveDb (param01 ("Drive")) / 20.0);
            const auto norm = 1.0f / juce::jmax (0.05f, std::abs (mixsuite::ember::shape (style, drive)));
            strokeCurve ([style, drive, norm] (float x) {
                return 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, mixsuite::ember::shape (style, (x * 2.0f - 1.0f) * drive) * norm);
            }, inner, false);
        }
        else if (id == "echotrain" || id == "lattice") // the echoes / taps on a time axis: left up, right down
        {
            grid (8, 2);
            const auto params = fx.params;
            const auto bpm = engine.getSong().bpm > 1.0 ? engine.getSong().bpm : 120.0;
            struct Tick { double ms; double level; bool right; };
            std::vector<Tick> ticks;
            double window = 50.0;
            if (id == "echotrain")
            {
                using namespace echosuite::echoform;
                const auto st = styleOf (params[style]);
                auto tL = sideMs (params, false, bpm), tR = sideMs (params, true, bpm);
                if (st == Style::single || st == Style::quad)
                    tR = tL;
                else if (st == Style::ratio)
                    tR = tL * (0.01 + 0.99 * (double) params[ratio]);
                const auto gain = juce::jlimit (0.0, 1.0, feedbackGain (params[feedback]));
                window = juce::jmax (50.0, 4.5 * juce::jmax (tL, tR));
                if (params[rhythm] >= 0.5f) // round 137: the Rhythm pattern, three passes of it (left and right alike)
                {
                    double slot0 = 0.0;
                    const auto taps = rhythmTaps (params, bpm, &slot0);
                    const auto length = rhythmLengthMs (params, bpm);
                    window = 3.0 * length * 1.02;
                    auto level = 1.0;
                    for (int pass = 0; pass < 3; ++pass, level *= gain)
                        for (int c = 0; c < 2; ++c)
                        {
                            if (pass > 0)
                                ticks.push_back ({ length * pass, slot0 * level, c == 1 });
                            for (const auto& t : taps)
                                ticks.push_back ({ length * pass + t.ms, t.level * level, c == 1 });
                        }
                }
                else if (st == Style::pingPong)
                {
                    auto t = tL, level = 1.0;
                    for (int k = 0; k < 24 && t <= window; ++k)
                    {
                        ticks.push_back ({ t, level, (k % 2) == 1 });
                        t += (k % 2) == 0 ? tR : tL;
                        level *= params[pairs] >= 0.5f ? ((k % 2) == 1 ? gain : 1.0) : std::sqrt (gain); // round 119: pairs
                    }
                }
                else
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto t = c == 0 ? tL : tR;
                        auto level = 1.0;
                        for (int k = 1; k <= 24 && t > 0.0 && t * k <= window; ++k, level *= gain)
                        {
                            if (st == Style::quad)
                                for (int q = 1; q < 4; ++q)
                                    ticks.push_back ({ t * (k - 1 + q / 4.0), 0.5 * level, c == 1 });
                            ticks.push_back ({ t * k, st == Style::quad ? 0.5 * level : level, c == 1 });
                        }
                    }
            }
            else
            {
                using namespace echosuite::lattice;
                const auto n = tapCount (params[taps]);
                double longest = 1.0;
                for (int k = 0; k < n; ++k)
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto t = tapMs (params, k, n, c == 1);
                        longest = juce::jmax (longest, t);
                        ticks.push_back ({ t, std::abs (tapLevel (params, k, n)) * std::sqrt ((double) n), c == 1 });
                    }
                window = longest * 1.15;
            }
            const auto mid = inner.getCentreY();
            g.setColour (colour::gridBar);
            g.drawHorizontalLine ((int) mid, inner.getX(), inner.getRight());
            g.setColour (curveColour);
            for (const auto& t : ticks)
            {
                if (t.level < 0.01)
                    continue;
                const auto x = inner.getX() + inner.getWidth() * (float) (t.ms / window);
                const auto h = inner.getHeight() * 0.48f * (float) juce::jlimit (0.0, 1.0, t.level);
                g.fillRect (juce::Rectangle<float> (x - 1.0f * s, t.right ? mid : mid - h, juce::jmax (1.5f, 2.0f * s), h));
            }
            g.setColour (colour::textDisabled);
            g.setFont (font (juce::jmax (8.0f, 9.0f * s), true));
            g.drawText (juce::String (window >= 1000.0 ? juce::String (window / 1000.0, 2) + " s" : juce::String ((int) window) + " ms"),
                        inner.reduced (2.0f * s), juce::Justification::bottomRight);            if (id == "echotrain") // round 137: the delay read-out (H-Delay's central display): the note and its tempo, or the ms
            {
                using namespace echosuite::echoform;
                const auto kindL = syncKind (params[syncL]);
                juce::String text;
                if (kindL == 0)
                    text = juce::String (juce::roundToInt (sideMs (params, false, bpm))) + " ms";
                else
                    text = juce::String (formatEffectParam (EffectKind::echoform, noteL, params[noteL], bpm)) + (kindL == 2 ? " D" : kindL == 3 ? " T" : "")
                           + "  " + juce::String (tempoFor (params, bpm), 1) + " BPM";
                g.setColour (colour::textSecondary);
                g.drawText (text, inner.reduced (2.0f * s), juce::Justification::topRight);
            }
        }
        else if (paintFxDisplay (g, id, item, inner, fx))
        {
        }
        else // a plain well with the plugin's name (FL's scopes / animations are not reproduced)
        {
            g.setColour (colour::bg2);
            g.setFont (font (juce::jmax (10.0f, juce::jmin (28.0f, r.getHeight() * 0.22f)), true));
            lynx::textcache::drawFittedText (g, caps (utf8 (effectInfo (kind).name)), r.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }

        if (item.label != nullptr && *item.label != 0)
        {
            g.setColour (colour::textDisabled);
            g.setFont (font (juce::jmax (8.0f, 9.0f * s), true));
            g.drawText (caps (tr (item.label)), inner.withHeight (12.0f * s), juce::Justification::topLeft);
        }
    }

#include "ui/PluginEditorsFx.inc"

#include "ui/GrossBeatEditor.inc"
#include "ui/MaximusCurveEditor.inc"
#include "ui/LovePhilterEditor.inc"
#include "ui/DistructorEditor.inc"

    // --- the parametric EQ's graph (FL's Parametric EQ 2 arrangement) -----------------------------------

    static constexpr double eqRange = 18.0; // FL's graph spans ±18 dB

    // rows above the graph (octaves, band names), frequencies under it, dB scale at its right
    juce::Rectangle<float> eqGraph (juce::Rectangle<float> r) const
    {
        const auto s = scale();
        return r.withTrimmedTop (29.0f * s).withTrimmedBottom (16.0f * s).withTrimmedRight (22.0f * s);
    }

    void paintEq (juce::Graphics& g, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        const auto graph = eqGraph (r);
        g.setFont (font (juce::jmax (7.5f, 9.0f * s), true));

        // octave marks (C1…C9) and the usual band names, on plates like FL's
        const auto octaveRow = juce::Rectangle<float> (graph.getX(), r.getY() + 1.0f * s, graph.getWidth(), 11.0f * s);
        for (int o = 1; o <= 9; ++o)
        {
            const auto x = peqview::xForHz (graph, 32.703 * std::pow (2.0, o - 1));
            const auto next = peqview::xForHz (graph, 32.703 * std::pow (2.0, o));
            const auto plate = juce::Rectangle<float> (x, octaveRow.getY(), juce::jmin (next, graph.getRight()) - x - 1.0f, octaveRow.getHeight());
            g.setColour (colour::bg2);
            g.fillRect (plate);
            g.setColour (colour::textDisabled);
            g.drawText ("C" + juce::String (o), plate.withTrimmedLeft (2.0f), juce::Justification::centredLeft, false);
        }
        struct Range { double lo, hi; const char* name; };
        static const Range ranges[] = { { 20, 60, TR_NOOP ("Sub") }, { 60, 250, TR_NOOP ("Bass") }, { 250, 500, TR_NOOP ("Low mid") },
                                        { 500, 2000, TR_NOOP ("Mid") }, { 2000, 4000, TR_NOOP ("High mid") }, { 4000, 6000, TR_NOOP ("Prs") },
                                        { 6000, 20000, TR_NOOP ("Treble") } };
        for (const auto& range : ranges)
        {
            const auto x0 = peqview::xForHz (graph, range.lo), x1 = peqview::xForHz (graph, range.hi);
            const auto plate = juce::Rectangle<float> (x0, r.getY() + 15.0f * s, x1 - x0 - 1.0f, 11.0f * s);
            g.setColour (colour::bg3);
            g.fillRect (plate);
            g.setColour (colour::textSecondary);
            lynx::textcache::drawFittedText (g, caps (tr (range.name)), plate.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }

        drawParametricEqCurve (g, graph, fx.params, juce::jmax (8000.0, engine.getTransport().sampleRate.load()), fx.enabled, eqSelected, eqRange, false,
                               node.locate ? nullptr : &eqAnalyser); // round 166f: FL's spectrum and heatmap

        // frequencies under the graph, dB at its right
        g.setColour (colour::textDisabled);
        for (auto [hz, text] : { std::pair { 20.0, "20" }, { 50.0, "50" }, { 100.0, "100" }, { 200.0, "200" }, { 500.0, "500" },
                                 { 1000.0, "1k" }, { 2000.0, "2k" }, { 5000.0, "5k" }, { 10000.0, "10k" } })
            g.drawText (text, juce::Rectangle<float> (peqview::xForHz (graph, hz) + 2.0f, graph.getBottom() + 2.0f * s, 40.0f * s, 11.0f * s),
                        juce::Justification::centredLeft, false);
        for (int db = -18; db <= 18; db += 6)
            g.drawText ((db > 0 ? "+" : "") + juce::String (db),
                        juce::Rectangle<float> (graph.getRight() + 1.0f, peqview::yForDb (graph, db, eqRange) - 6.0f * s, 21.0f * s, 12.0f * s),
                        juce::Justification::centredRight, false);

        // the band handles
        for (int b = 0; b < peq::bands; ++b)
        {
            if (peq::type (fx.params[(std::size_t) peq::param (b, 0)]) == peq::BandType::off)
                continue;
            const auto centre = peqview::handlePosition (graph, fx.params, b, eqRange);
            const auto d = juce::jmax (12.0f, 16.0f * s);
            const auto h = juce::Rectangle<float> (d, d).withCentre (centre);
            const auto c = peqview::bandColour (b);
            if (b == eqSelected)
            {
                g.setColour (c.withAlpha (0.25f));
                g.fillEllipse (h.expanded (4.0f));
            }
            g.setColour (colour::bg0.withAlpha (0.7f));
            g.fillEllipse (h);
            g.setColour (c.withAlpha (fx.enabled ? 1.0f : 0.4f));
            g.drawEllipse (h.reduced (1.0f), juce::jmax (1.5f, 2.0f * s));
            g.setFont (font (juce::jmax (8.0f, 9.5f * s), true));
            g.drawText (juce::String (b + 1), h, juce::Justification::centred);
        }
    }

    void setParams (const std::vector<std::pair<int, float>>& changes)
    {
        // (one control, or a pick that stores two of which one moves: LYNX Tune's Scale and its list of more scales)
        auto moved = changes;
        if (const auto* fx = current(); fx != nullptr && changes.size() > 1)
            moved.erase (std::remove_if (moved.begin(), moved.end(), [fx] (const std::pair<int, float>& c) {
                return c.first < 0 || c.first >= maxEffectParams || juce::jlimit (0.0f, 1.0f, c.second) == fx->params[(std::size_t) c.first];
            }), moved.end());
        storeParams (changes);
        if (moved.size() == 1)
            reportMoved (moved.front().first);
    }
    void storeParams (const std::vector<std::pair<int, float>>& changes)
    {
        if (current() == nullptr)
            return;
        if (usesBar())
            bar.willEdit();
        editSlot ([changes] (EffectSlot& target) {
            for (auto [p, v] : changes)
                if (p >= 0 && p < maxEffectParams)
                    target.params[(std::size_t) p] = juce::jlimit (0.0f, 1.0f, v);
        });
    }

    bool eqMouseDown (const juce::MouseEvent& e, const LayoutItem& item)
    {
        const auto* fx = current();
        const auto graph = eqGraph (rectOf (item));
        const auto band = peqview::bandAt (graph, fx->params, e.position, eqRange);
        eqSelected = band;
        repaint();
        if (band < 0 && e.mods.isPopupMenu() && ! node.locate) // round 166f: the display (FL's Options › Histogram / Heatmap)
        {
            juce::PopupMenu menu;
            peqview::addDisplayItems (menu, [safe = juce::Component::SafePointer<juce::Component> (this)] {
                if (safe != nullptr) safe->repaint();
            });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return true;
        }
        if (band < 0)
        {
            // round 190kn (DP-20), FL's manual (Parametric EQ 2): "(Left-Click) outside the Bands to adjust the main level
            // control": a vertical drag (Ctrl fine, Alt+click resets it)
            if (e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && fx->kind == EffectKind::parametricEq)
            {
                if (e.mods.isAltDown())
                {
                    setParams ({ { peq::outputParam, makeEffectSlot (fx->kind).params[(std::size_t) peq::outputParam] } });
                    return true;
                }
                eqSelected = eqMainLevel;
                eqDownPos = e.position;
                eqDownWidth = fx->params[(std::size_t) peq::outputParam];
                eqFine = flmods::ctrl (e.mods);
                eqWidthDrag = 0;
                eqDragging = true;
                ui::showValueTip (*this, juce::Rectangle<int> (6, 6).withCentre (e.getPosition()), mainLevelText());
            }
            return true;
        }
        if (e.mods.isPopupMenu())
        {
            peqview::showBandMenu (*this, fx->params, band, [this] (std::vector<std::pair<int, float>> changes) { setParams (changes); });
            return true;
        }
        // round 190ih (PLAN R9), FL's manual (Parametric EQ 2, Band Token): "Alt+Click a Band to reset a Band"
        if (e.mods.isAltDown())
        {
            setParams (peqview::bandReset (fx->params, band));
            return true;
        }
        eqDragOffset = peqview::handlePosition (graph, fx->params, band, eqRange) - e.position;
        eqDownPos = e.position;
        eqDownWidth = fx->params[(std::size_t) peq::param (band, 3)];
        eqFine = flmods::ctrl (e.mods); // "Ctrl+Click a Band to make fine adjustments"
        // "Shift+Click and move mouse left/right on Bands" (or the middle button) = bandwidth; with "Solo on Shift"
        // (FL's option, on: owner decision PL5) Shift+click "will momentarily solo the Band" and vertical moves set the
        // bandwidth "while in this mode"
        eqWidthDrag = 0;
        if (e.mods.isMiddleButtonDown())
            eqWidthDrag = 1;
        else if (e.mods.isShiftDown())
        {
            eqWidthDrag = peqview::displaySettings().soloOnShift ? 2 : 1;
            if (eqWidthDrag == 2)
            {
                peq::setSoloBand (runningEffect().get(), band);
                eqSoloing = true;
                repaint();
            }
        }
        eqDragging = true;
        return true;
    }

    static constexpr int eqMainLevel = -2; // (eqSelected while the main level is dragged outside the bands)
    juce::String mainLevelText() const
    {
        const auto* fx = current();
        if (fx == nullptr)
            return {};
        return tr ("Main level") + ": "
               + lynx::utf8text::toJuce (formatEffectParam (fx->kind, peq::outputParam, fx->params[(std::size_t) peq::outputParam], engine.getSong().bpm, fx->params));
    }

    void eqMouseDrag (const juce::MouseEvent& e)
    {
        const auto* fx = current();
        if (fx != nullptr && eqSelected == eqMainLevel && dragItem >= 0)
        {
            const auto moved = (eqDownPos.y - e.position.y) * 0.004f * (eqFine ? 0.2f : 1.0f);
            setParams ({ { peq::outputParam, juce::jlimit (0.0f, 1.0f, eqDownWidth + moved) } });
            ui::showValueTip (*this, juce::Rectangle<int> (6, 6).withCentre (e.getPosition()), mainLevelText());
            return;
        }
        if (fx == nullptr || eqSelected < 0 || dragItem < 0)
            return;
        const auto graph = eqGraph (rectOf (activeLayout().items[(std::size_t) dragItem]));
        const auto scale = eqFine ? 0.2f : 1.0f;
        if (eqWidthDrag > 0) // the bandwidth: right (or up while soloing) = wider
        {
            const auto moved = (eqWidthDrag == 1 ? e.position.x - eqDownPos.x : eqDownPos.y - e.position.y) * 0.004f * scale;
            const auto wider = peq::flLaw (fx->params) ? moved : -moved; // (FL's width grows with the value, LYNX's Q shrinks)
            setParams ({ { peq::param (eqSelected, 3), eqDownWidth + wider } });
            // (round 190sz: the slot read again after the edit: the one before may be the undo history's copy now)
            if (const auto* now = current())
                ui::showValueTip (*this, juce::Rectangle<int> (6, 6).withCentre (e.getPosition()), peqview::bandText (now->params, eqSelected));
            return;
        }
        const auto p = eqDownPos + (e.position - eqDownPos) * scale + eqDragOffset;
        std::vector<std::pair<int, float>> changes { { peq::param (eqSelected, 1), peq::hzValue (peqview::hzForX (graph, p.x)) } };
        if (peqview::hasGain (fx->params, eqSelected))
            changes.push_back ({ peq::param (eqSelected, 2), peq::gainValue (peqview::dbForY (graph, p.y, eqRange)) });
        setParams (changes);
        if (const auto* now = current()) // (round 190sz: read again after the edit)
            ui::showValueTip (*this, juce::Rectangle<int> (6, 6).withCentre (e.getPosition()), peqview::bandText (now->params, eqSelected));
    }

    // --- Soundgoodizer: Amount and the preset A–D live in the slot's state ---------------------------------

    std::optional<maximusfx::Blob> soundgoodizerBlob() const
    {
        const auto* fx = current();
        return fx != nullptr ? maximusfx::unpack (fx->state) : std::nullopt;
    }

    // the approximation keeps the plugin's own state (version, preset, amount); edits rebuild its chain
    std::optional<maximusfx::SoundgoodizerState> soundgoodizerApproxState() const
    {
        const auto* fx = current();
        return fx != nullptr && sgApprox ? maximusfx::parseSoundgoodizer (fx->state) : std::nullopt;
    }

    void writeSoundgoodizerApprox (int preset, int amount)
    {
        editSlot ([rebuilt = soundgoodizerApproxSlot (preset, amount)] (EffectSlot& fx) { // (round 191ad: a Patcher node's too)
            fx.branches = rebuilt.branches;
            fx.state = rebuilt.state;
        });
    }

    float soundgoodizerAmount() const
    {
        if (sgApprox)
        {
            const auto sg = soundgoodizerApproxState();
            return sg ? (float) sg->amount / 1000.0f : 0.6f;
        }
        const auto blob = soundgoodizerBlob();
        return blob && blob->mix >= 0 ? (float) blob->mix / 1000.0f : 0.6f;
    }

    void writeSoundgoodizer (const maximusfx::Blob& blob)
    {
        editSlot ([bytes = maximusfx::pack (blob)] (EffectSlot& fx) { fx.state = bytes; }); // (round 191ad: a Patcher node's too)
    }

    void setSoundgoodizerAmount (float v)
    {
        if (sgApprox)
        {
            if (const auto sg = soundgoodizerApproxState())
                writeSoundgoodizerApprox (sg->preset, juce::roundToInt (v * 1000.0f));
            return;
        }
        if (auto blob = soundgoodizerBlob())
        {
            blob->mix = juce::roundToInt (v * 1000.0f);
            writeSoundgoodizer (*blob);
        }
    }

    const std::vector<std::uint8_t>& soundgoodizerPresetBytes (int preset)
    {
        auto& bytes = sgPresets[(std::size_t) preset];
        if (bytes.empty())
        {
            const auto roots = findFlStudioRoots();
            juce::MemoryBlock data;
            if (! roots.factoryData.empty()
                && juce::File (lynx::utf8text::toJuce (roots.factoryData))
                       .getChildFile ("Plugins/Fruity/Effects/Soundgoodizer/Data/Presets")
                       .getChildFile (maximusfx::soundgoodizerPresetFile (preset))
                       .loadFileAsData (data))
            {
                const auto* b = static_cast<const std::uint8_t*> (data.getData());
                bytes.assign (b, b + data.getSize());
            }
        }
        return bytes;
    }

    int soundgoodizerPreset()
    {
        if (sgApprox)
        {
            const auto sg = soundgoodizerApproxState();
            return sg ? sg->preset : -1;
        }
        const auto blob = soundgoodizerBlob();
        for (int p = 0; blob && p < 4; ++p)
            if (const auto& bytes = soundgoodizerPresetBytes (p); ! bytes.empty() && bytes == blob->state)
                return p;
        return -1;
    }

    void setSoundgoodizerPreset (int preset)
    {
        if (sgApprox)
        {
            if (const auto sg = soundgoodizerApproxState())
                writeSoundgoodizerApprox (preset, sg->amount);
            return;
        }
        auto blob = soundgoodizerBlob();
        const auto& bytes = soundgoodizerPresetBytes (preset);
        if (! blob || bytes.empty())
            return;
        blob->state = bytes;
        writeSoundgoodizer (*blob);
    }

    void paintSoundgoodizer (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, const EffectSlot& fx)
    {
        using namespace theme;
        const auto s = scale();
        if (id == "sgamount")
        {
            const auto amount = soundgoodizerAmount();
            drawKnob (g, r, amount, false, fx.enabled ? accent : colour::textDisabled, sgDragging);
            const auto body = r.reduced (r.getWidth() * 0.16f);
            g.setGradientFill (juce::ColourGradient (colour::bg6, body.getCentreX(), body.getY(), colour::bg4, body.getCentreX(), body.getBottom(), false));
            g.fillEllipse (body);
            g.setColour (colour::borderStrong);
            g.drawEllipse (body, 1.0f);
            g.setColour (colour::textPrimary);
            g.setFont (font (juce::jmax (10.0f, 18.0f * s), true));
            g.drawText (juce::String (amount * 100.0f, 0) + "%", body, juce::Justification::centred, false);
            return;
        }
        const auto chosen = soundgoodizerPreset();
        for (int p = 0; p < 4; ++p)
        {
            const auto cell = juce::Rectangle<float> (r.getX() + r.getWidth() * (float) p / 4.0f, r.getY(), r.getWidth() / 4.0f, r.getHeight());
            const auto led = juce::Rectangle<float> (8.0f * s, 8.0f * s).withCentre ({ cell.getCentreX(), cell.getY() + 8.0f * s });
            g.setColour (p == chosen ? (fx.enabled ? accent : colour::textSecondary) : colour::ledOff);
            g.fillEllipse (led);
            g.setColour (p == chosen ? colour::textPrimary : colour::textSecondary);
            g.setFont (font (juce::jmax (10.0f, 20.0f * s), true));
            g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + p)), cell.withTrimmedTop (16.0f * s), juce::Justification::centred, false);
        }
    }

    // a pad sets two parameters at once
    // --- round 137: Gemini Doubler's graphs are editable (the reference: "Gain, Pan, Delay and Detune can be controlled
    // using the graphs"): drag a voice on the pan / gain half circle or on the delay / detune map, drag the EQ's L / H
    // markers (frequency across, gain up), double-click a marker = that shelf on / off
    static bool isGeminiGraph (const LayoutItem& item)
    {
        return item.type == Item::display && item.display != nullptr
               && (std::strcmp (item.display, "geminipan") == 0 || std::strcmp (item.display, "geminimap") == 0 || std::strcmp (item.display, "geminieq") == 0);
    }
    // the handles of a graph: (parameter across / around, parameter up / out, position on screen)
    struct GeminiHandle { int px = -1, py = -1, on = -1; juce::Point<float> at; };
    std::vector<GeminiHandle> geminiHandles (const LayoutItem& item) const
    {
        using namespace voicetools::gemini;
        std::vector<GeminiHandle> out;
        const auto s = scale();
        const auto inner = rectOf (item).reduced (6.0f * s);
        const juce::String id (item.display);
        if (id == "geminipan")
        {
            const auto c = juce::Point<float> (inner.getCentreX(), inner.getBottom() - 4.0f * s);
            const auto radius = juce::jmin (inner.getWidth() * 0.5f, inner.getHeight()) - 8.0f * s;
            auto add = [&] (int panP, int gainP, int onP) {
                const auto a = juce::degreesToRadians ((float) panDegrees (valueOf (panP)));
                const auto rr = radius * juce::jlimit (0.05f, 1.0f, valueOf (gainP));
                out.push_back ({ panP, gainP, onP, { c.x + rr * std::sin (a), c.y - rr * std::cos (a) } });
            };
            add (directPan, directGain, directOn);
            for (int v = 0; v < voices; ++v)
                if (v < 2 || valueOf (voiceParam (v, vOn)) >= 0.5f)
                    add (voiceParam (v, vPan), voiceParam (v, vGain), voiceParam (v, vOn));
        }
        else if (id == "geminimap")
        {
            for (int v = 0; v < voices; ++v)
                if (v < 2 || valueOf (voiceParam (v, vOn)) >= 0.5f)
                    out.push_back ({ voiceParam (v, vDelay), voiceParam (v, vDetune), voiceParam (v, vOn),
                                     { inner.getX() + inner.getWidth() * valueOf (voiceParam (v, vDelay)),
                                       inner.getBottom() - inner.getHeight() * valueOf (voiceParam (v, vDetune)) } });
        }
        else
        {
            auto add = [&] (int freqP, int gainP, int onP) {
                const auto hz = freqHz (valueOf (freqP));
                const auto x = (float) (std::log (juce::jlimit (20.0, 20000.0, hz) / 20.0) / std::log (1000.0));
                const bool measured = valueOf (eqLaw) >= 0.5f; // round 165w: the height is the gain's own scale
                const auto y = valueOf (onP) >= 0.5f ? valueOf (gainP) : shelfValue (0.0, measured);
                out.push_back ({ freqP, gainP, onP, { inner.getX() + inner.getWidth() * x, inner.getBottom() - inner.getHeight() * y } });
            };
            add (lowFreq, lowGain, lowOn);
            add (highFreq, highGain, highOn);
        }
        return out;
    }
    int geminiNearest (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto handles = geminiHandles (item);
        int best = -1;
        auto bestD = 18.0f * scale();
        for (int k = 0; k < (int) handles.size(); ++k)
            if (const auto d = handles[(std::size_t) k].at.getDistanceFrom (p); d < bestD)
                best = k, bestD = d;
        return best;
    }
    void geminiMouse (const juce::MouseEvent& e, const LayoutItem& item)
    {
        using namespace voicetools::gemini;
        const auto handles = geminiHandles (item);
        if (geminiHandle < 0 || geminiHandle >= (int) handles.size())
            return;
        const auto& h = handles[(std::size_t) geminiHandle];
        const auto s = scale();
        const auto inner = rectOf (item).reduced (6.0f * s);
        const juce::String id (item.display);
        float x = 0.0f, y = 0.0f;
        if (id == "geminipan")
        {
            const auto c = juce::Point<float> (inner.getCentreX(), inner.getBottom() - 4.0f * s);
            const auto radius = juce::jmax (1.0f, juce::jmin (inner.getWidth() * 0.5f, inner.getHeight()) - 8.0f * s);
            const auto deg = juce::jlimit (-45.0f, 45.0f, juce::radiansToDegrees (std::atan2 (e.position.x - c.x, juce::jmax (0.001f, c.y - e.position.y))));
            x = (deg + 45.0f) / 90.0f;
            y = juce::jlimit (0.0f, 1.0f, e.position.getDistanceFrom (c) / radius);
        }
        else if (id == "geminimap")
        {
            x = juce::jlimit (0.0f, 1.0f, (e.position.x - inner.getX()) / juce::jmax (1.0f, inner.getWidth()));
            y = juce::jlimit (0.0f, 1.0f, (inner.getBottom() - e.position.y) / juce::jmax (1.0f, inner.getHeight()));
        }
        else
        {
            const auto fx = juce::jlimit (0.0f, 1.0f, (e.position.x - inner.getX()) / juce::jmax (1.0f, inner.getWidth()));
            x = freqValue (20.0 * std::pow (1000.0, (double) fx));
            y = juce::jlimit (0.0f, 1.0f, (inner.getBottom() - e.position.y) / juce::jmax (1.0f, inner.getHeight()));
        }
        std::vector<std::pair<int, float>> changes { { h.px, x }, { h.py, y } };
        if (id == "geminieq" && valueOf (h.on) < 0.5f) // dragging a marker turns its shelf on
            changes.push_back ({ h.on, 1.0f });
        setParams (changes);
        ui::showValueTip (*this, rectOf (item).toNearestInt(), valueText (h.px, x) + " / " + valueText (h.py, y));
    }
    int geminiHandle = -1;
    float grHold = 0.0f; // round 137: the tall reduction meter's held value
    float gcLevel = 0.0f, gcHold = 0.0f; // round 152: the bipolar gain-change meter (dB, signed) and its held change
    bool geminiDragging = false;

    void xyMouse (const juce::MouseEvent& e, const LayoutItem& item)
    {
        const auto inner = rectOf (item).reduced (6.0f * scale());
        const auto px = plugui::paramIndex (kind, item.param), py = plugui::paramIndex (kind, item.param2);
        const auto x = juce::jlimit (0.0f, 1.0f, (e.position.x - inner.getX()) / inner.getWidth());
        const auto y = juce::jlimit (0.0f, 1.0f, (inner.getBottom() - e.position.y) / inner.getHeight());
        setParams ({ { px, x }, { py, y } });
        ui::showValueTip (*this, rectOf (item).toNearestInt(), valueText (px, x) + " / " + valueText (py, y));
    }

    // --- Fruity WaveShaper's curve (round 165: FL's point editor) ---------------------------------------
    // FL's gestures: right-click adds a point (hold and drag to place it), left-drag moves one (Shift keeps its
    // level, Ctrl its position), Alt+click or right-click › Delete removes it, the hollow handle between two points
    // bends the segment (Ctrl: fine; right-click: straight again); right-click a point for its shape and value.
    static bool isWaveShaperGraph (const LayoutItem& item) { return item.type == Item::display && juce::String (item.display) == "waveshaper"; }

    bool wsUnipolar() const { return valueOf (plugui::paramIndex (kind, "Unipolar")) >= 0.5f; }

    flshape::WaveShaperState wsState() const
    {
        const auto* fx = current();
        if (fx == nullptr)
            return flshape::waveShaperForEditing ({});
        auto s = flshape::waveShaperForEditing (fx->state, fx->params.data());
        if (wsDragState)
            s.points = wsDragPoints; // shown at once while the edit travels to the engine
        return s;
    }

    const std::vector<std::int16_t>& wsTable (const std::vector<flshape::WsPoint>& points, bool unipolar) const
    {
        // the curve as the engine shapes it (one table per change of the points)
        auto same = wsCacheUni == unipolar && wsCachePoints.size() == points.size();
        for (std::size_t i = 0; same && i < points.size(); ++i)
            same = wsCachePoints[i].dt == points[i].dt && wsCachePoints[i].y == points[i].y && wsCachePoints[i].tension == points[i].tension
                   && wsCachePoints[i].mode == points[i].mode;
        if (! same || wsCacheTable.empty())
        {
            wsCachePoints = points;
            wsCacheUni = unipolar;
            wsCacheTable = flshape::shaperTable (points, unipolar);
        }
        return wsCacheTable;
    }

    juce::Rectangle<float> wsArea (const LayoutItem& item) const { return rectOf (item).reduced (6.0f * scale()); }

    static juce::Point<float> wsPos (juce::Rectangle<float> area, float x, float y)
    {
        return { area.getX() + area.getWidth() * x, area.getBottom() - area.getHeight() * y };
    }

    // the tension handle of the segment that ends at point i (x < 0: none — a hold, or too narrow to grab)
    juce::Point<float> wsHandlePos (juce::Rectangle<float> area, const flshape::WaveShaperState& ws, const std::vector<float>& times, int i) const
    {
        if (i < 1 || i >= (int) ws.points.size() || ws.points[(std::size_t) i].mode == 2)
            return { -2.0f, -2.0f };
        const auto x0 = times[(std::size_t) i - 1], x1 = times[(std::size_t) i];
        if ((x1 - x0) * area.getWidth() < 16.0f * scale())
            return { -2.0f, -2.0f };
        const auto xm = 0.5f * (x0 + x1);
        return wsPos (area, xm, flshape::waveShaperLevelAt (wsTable (ws.points, wsUnipolar()), wsUnipolar(), xm));
    }

    int wsPointAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto ws = wsState();
        const auto times = flshape::waveShaperTimes (ws.points);
        const auto area = wsArea (item);
        int best = -1;
        auto bestD = 8.0f * scale();
        for (std::size_t i = 0; i < ws.points.size(); ++i)
            if (const auto d = wsPos (area, times[i], ws.points[i].y).getDistanceFrom (p); d <= bestD)
                best = (int) i, bestD = d;
        return best;
    }

    int wsHandleAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto ws = wsState();
        const auto times = flshape::waveShaperTimes (ws.points);
        const auto area = wsArea (item);
        for (int i = 1; i < (int) ws.points.size(); ++i)
            if (const auto h = wsHandlePos (area, ws, times, i); h.x > -1.0f && h.getDistanceFrom (p) <= 7.0f * scale())
                return i;
        return -1;
    }

    juce::Point<float> wsMouseValue (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto area = wsArea (item);
        return { juce::jlimit (0.0f, 1.0f, (p.x - area.getX()) / juce::jmax (1.0f, area.getWidth())),
                 juce::jlimit (0.0f, 1.0f, (area.getBottom() - p.y) / juce::jmax (1.0f, area.getHeight())) };
    }

    void wsWrite (std::vector<flshape::WsPoint> points)
    {
        const auto* fx = current();
        if (fx == nullptr)
            return;
        auto s = flshape::waveShaperForEditing (fx->state, fx->params.data());
        s.points = std::move (points);
        s.unipolar = wsUnipolar();
        if (usesBar())
            bar.willEdit();
        editSlot ([bytes = flshape::writeWaveShaper (s, fx->state)] (EffectSlot& target) { target.state = bytes; }); // (round 191ad: a Patcher node's too)
        repaint();
    }

    juce::String wsValueText (float y) const
    {
        // the level as FL's hint shows it: percent of the map (bipolar 0…100 %, unipolar −100…100 %)
        return wsUnipolar() ? juce::String (juce::roundToInt ((y * 2.0f - 1.0f) * 100.0f)) + "%" : juce::String (juce::roundToInt (y * 100.0f)) + "%";
    }

    void wsShowTip (const LayoutItem& item, float x, float y)
    {
        ui::showValueTip (*this, rectOf (item).toNearestInt(), tr ("In") + " " + juce::String (juce::roundToInt (x * 100.0f)) + "%  " + tr ("Out") + " " + wsValueText (y));
    }

    // mouse down on the graph; true = a drag follows
    bool wsMouseDown (const juce::MouseEvent& e, const LayoutItem& item)
    {
        auto points = wsState().points;
        const auto point = wsPointAt (item, e.position);
        const auto handle = point < 0 ? wsHandleAt (item, e.position) : -1;
        const auto v = wsMouseValue (item, e.position);
        wsDownMods = e.mods;

        if (e.mods.isPopupMenu())
        {
            if (point >= 0)
                wsPointMenu (point);
            else if (handle >= 0) // straight again
            {
                points[(std::size_t) handle].tension = 0.0f;
                wsWrite (points);
            }
            else // FL: a new point at the mouse, dragged while the button is held
            {
                wsPoint = flshape::addWaveShaperPoint (points, v.x, v.y);
                wsDragPoints = points;
                wsDragState = true;
                wsWrite (points);
                wsShowTip (item, v.x, v.y);
                return true;
            }
            return false;
        }
        if (point >= 0 && e.mods.isAltDown()) // FL: Alt+click deletes
        {
            if (flshape::removeWaveShaperPoint (points, point))
                wsWrite (points);
            return false;
        }
        if (point >= 0)
        {
            wsPoint = point;
            wsDragPoints = points;
            wsDragState = true;
            const auto t = flshape::waveShaperTimes (points);
            wsShowTip (item, t[(std::size_t) point], points[(std::size_t) point].y);
            return true;
        }
        if (handle >= 0)
        {
            // which way the tension bends this segment: the handle follows the mouse up and down
            wsTension = handle;
            wsTensionStart = points[(std::size_t) handle].tension;
            auto bent = points;
            bent[(std::size_t) handle].tension = juce::jlimit (-1.0f, 1.0f, wsTensionStart + (wsTensionStart > 0.8f ? -0.1f : 0.1f));
            const auto times = flshape::waveShaperTimes (points);
            const auto xm = 0.5f * (times[(std::size_t) handle - 1] + times[(std::size_t) handle]);
            const auto uni = wsUnipolar();
            const auto a = flshape::waveShaperLevelAt (flshape::shaperTable (points, uni), uni, xm);
            const auto b = flshape::waveShaperLevelAt (flshape::shaperTable (bent, uni), uni, xm);
            const auto up = (b - a) * (bent[(std::size_t) handle].tension - wsTensionStart);
            wsTensionSign = up < 0.0f ? -1.0f : 1.0f;
            wsDragPoints = points;
            wsDragState = true;
            return true;
        }
        return false;
    }

    void wsMouseDrag (const juce::MouseEvent& e, const LayoutItem& item)
    {
        if (! wsDragState)
            return;
        auto points = wsDragPoints;
        if (wsTension >= 0 && wsTension < (int) points.size())
        {
            const auto dy = -(float) e.getDistanceFromDragStartY() / ((flmods::ctrl (e.mods) ? 600.0f : 150.0f) * scale());
            points[(std::size_t) wsTension].tension = juce::jlimit (-1.0f, 1.0f, wsTensionStart + wsTensionSign * dy);
            ui::showValueTip (*this, rectOf (item).toNearestInt(), tr ("Tension") + " " + juce::String (juce::roundToInt (points[(std::size_t) wsTension].tension * 100.0f)) + "%");
        }
        else if (wsPoint >= 0 && wsPoint < (int) points.size())
        {
            const auto t = flshape::waveShaperTimes (points);
            auto v = wsMouseValue (item, e.position);
            // FL: Shift keeps the level, Ctrl keeps the position
            if (e.mods.isShiftDown() && ! wsDownMods.isShiftDown())
                v.y = points[(std::size_t) wsPoint].y;
            if (flmods::ctrl (e.mods))
                v.x = t[(std::size_t) wsPoint];
            flshape::moveWaveShaperPoint (points, wsPoint, v.x, v.y);
            const auto moved = flshape::waveShaperTimes (points);
            wsShowTip (item, moved[(std::size_t) wsPoint], points[(std::size_t) wsPoint].y);
        }
        else
            return;
        wsDragPoints = points;
        wsWrite (points);
    }

    void wsMouseUp()
    {
        wsDragState = false;
        wsPoint = wsTension = -1;
        ui::hideValueTip();
        repaint();
    }

    void wsPointMenu (int point)
    {
        const auto ws = wsState();
        if (point < 0 || point >= (int) ws.points.size())
            return;
        const auto& p = ws.points[(std::size_t) point];
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Out") + " " + wsValueText (p.y));
        const auto inner = point > 0 && point + 1 < (int) ws.points.size();
        menu.addItem (tr ("Delete"), inner, false, [this, point] {
            auto pts = wsState().points;
            if (flshape::removeWaveShaperPoint (pts, point))
                wsWrite (pts);
        });
        if (point > 0) // the shape of the segment that ends here (FL's modes)
        {
            menu.addSectionHeader (tr ("Mode"));
            for (const auto& m : flshape::waveShaperModes())
                menu.addItem (tr (m.name), true, p.mode == m.mode, [this, point, mode = m.mode] {
                    auto pts = wsState().points;
                    if (point < (int) pts.size())
                    {
                        pts[(std::size_t) point].mode = mode;
                        wsWrite (pts);
                    }
                });
        }
        menu.addSeparator();
        menu.addItem (tr ("Copy value"), [y = p.y] { wsCopiedValue = y; });
        menu.addItem (tr ("Paste value"), wsCopiedValue >= 0.0f, false, [this, point] {
            auto pts = wsState().points;
            if (point < (int) pts.size())
            {
                pts[(std::size_t) point].y = wsCopiedValue;
                wsWrite (pts);
            }
        });
        menu.addItem (tr ("Type in value..."), [this, point] { wsTypeValue (point); });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    void wsTypeValue (int point)
    {
        const auto ws = wsState();
        if (point < 0 || point >= (int) ws.points.size())
            return;
        const auto uni = wsUnipolar();
        const auto y = ws.points[(std::size_t) point].y;
        auto* window = new juce::AlertWindow (tr ("Point value"), uni ? tr ("Percent (-100 to 100)") : tr ("Percent (0 to 100)"), juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("value", juce::String (uni ? (y * 2.0f - 1.0f) * 100.0f : y * 100.0f, 1));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<NativeEffectEditor> self (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([self, window, point, uni] (int result) {
                                     if (result != 1 || self == nullptr)
                                         return;
                                     const auto typed = window->getTextEditorContents ("value").getFloatValue() / 100.0f;
                                     auto pts = self->wsState().points;
                                     if (point < (int) pts.size())
                                     {
                                         pts[(std::size_t) point].y = juce::jlimit (0.0f, 1.0f, uni ? (typed + 1.0f) * 0.5f : typed);
                                         self->wsWrite (pts);
                                     }
                                 }),
                                 true);
    }

    juce::String wsHint (const LayoutItem& item, juce::Point<float> p) const
    {
        if (wsPointAt (item, p) >= 0)
            return tr ("Point: [LMB] drag moves ([Shift] keeps the level, [Ctrl] the position)  [Alt][LMB] delete  [RMB] shape, value, delete");
        if (wsHandleAt (item, p) >= 0)
            return tr ("Tension: [LMB] drag up / down bends the segment ([Ctrl] fine)  [RMB] straight");
        return tr ("Shaping curve: [RMB] add a point (hold and drag to place it)  [LMB] drag a point  [Alt][LMB] delete a point");
    }

    int wsPoint = -1, wsTension = -1, wsHoverPoint = -1, wsHoverHandle = -1;
    float wsTensionStart = 0.0f, wsTensionSign = 1.0f;
    bool wsDragState = false;
    std::vector<flshape::WsPoint> wsDragPoints;
    juce::ModifierKeys wsDownMods;
    mutable std::vector<flshape::WsPoint> wsCachePoints;
    mutable std::vector<std::int16_t> wsCacheTable;
    mutable bool wsCacheUni = false;
    static inline float wsCopiedValue = -1.0f;

    // --- mouse -----------------------------------------------------------------------------------------

    int headerItemAt (juce::Point<float> p) const
    {
        if (! headerArea().contains (p))
            return 0;
        if (menuButton().expanded (2.0f).contains (p))
            return 1;
        if (pluginheader::ledHitArea (slots()).contains (p)) // (issue #317: the power LED)
            return 7;
        if (! sidechainChip.isEmpty() && sidechainChip.contains (p))
            return 6;
        if (usesBar())
            return bar.contains (p) ? 5 : 0;
        if (presetBox().contains (p))
            return 2;
        if (prevButton().contains (p))
            return 3;
        if (nextButton().contains (p))
            return 4;
        return 0;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        const auto h = headerItemAt (p);
        const auto i = h == 0 ? itemAt (p) : -1;
        if (i >= 0 && (hasStepArrows (activeLayout().items[(std::size_t) i]) || isRhythmEdit (activeLayout().items[(std::size_t) i])))
        {
            mouseAt = p; // the menu's arrows light under the mouse
            repaint();
        }
        if (usesBar() && bar.hover (p))
            repaint();
        if (h != hoverHeader || i != hoverItem)
        {
            hoverHeader = h;
            hoverItem = i;
            anim.setHot (i);
            repaint();
        }
        if (kind == EffectKind::grossBeat && i >= 0 && gbMouseMove (activeLayout().items[(std::size_t) i], p)) // round 168m
            return;
        if (kind == EffectKind::maximus && mxMouseMove (i >= 0 ? activeLayout().items[(std::size_t) i] : LayoutItem {}, p)) // round 168x
            return;
        if (kind == EffectKind::distructor && dmMouseMove (i >= 0 ? activeLayout().items[(std::size_t) i] : LayoutItem {}, p)) // round 190zz-A
            return;
        if ((kind == EffectKind::lovePhilter || kind == EffectKind::convolver || kind == EffectKind::vocodex) && lpMouseMove (i >= 0 ? activeLayout().items[(std::size_t) i] : LayoutItem {}, p)) // round 173d3
            return;
        if (i >= 0 && isWaveShaperGraph (activeLayout().items[(std::size_t) i])) // round 165: points and handles light up
        {
            const auto& item = activeLayout().items[(std::size_t) i];
            const auto point = wsPointAt (item, p), handle = point < 0 ? wsHandleAt (item, p) : -1;
            if (point != wsHoverPoint || handle != wsHoverHandle)
            {
                wsHoverPoint = point;
                wsHoverHandle = handle;
                repaint();
            }
            setMouseCursor (point >= 0 ? juce::MouseCursor::DraggingHandCursor
                                       : handle >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::CrosshairCursor);
            return;
        }
        if (wsHoverPoint >= 0 || wsHoverHandle >= 0)
        {
            wsHoverPoint = wsHoverHandle = -1;
            repaint();
        }
        setMouseCursor (i >= 0 || h > 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        bar.hoverExit();
        hoverHeader = 0;
        hoverItem = -1;
        anim.setHot (-1);
        mouseAt = { -1.0f, -1.0f };
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (kind == EffectKind::fruityLimiter) // (round 190mf, DP-26: the knee curve shows while KNEE is held)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] { if (safe != nullptr) safe->repaint(); });
        if (current() == nullptr)
            return;

        if (const auto h = headerItemAt (e.position); h > 0)
        {
            if (h == 6)
            {
                pluginheader::showSidechainPicker (engine, track, slot, this, sidechainChip.getSmallestIntegerContainer());
                return;
            }
            if (h == 7 && ! e.mods.isPopupMenu()) // issue #317: the power LED turns the effect off / on, as the Mixer slot's
            {
                if (node.locate) // (a Patcher node's effect: on / off only)
                    editSlot ([] (EffectSlot& fx) { fx.enabled = ! fx.enabled; });
                else
                    pluginheader::clickLed (engine, track, slot, e.mods);
                return;
            }
            if (h == 5)
            {
                const auto fl = barFlPresets();
                bar.click (bar.partAt (e.position), *this, &fl);
                return;
            }
            if (h == 1 || e.mods.isPopupMenu())
                showOptionsMenu (false);
            else if (h == 2)
                showPresetList(); // (round 190tn: FL's presets, then LYNX's bank)
            else
                stepAllPresets (h == 3 ? -1 : 1);
            return;
        }

        const auto index = itemAt (e.position);
        if (index < 0)
            return;
        bar.beginGesture();

        const auto& item = activeLayout().items[(std::size_t) index];
        const auto r = rectOf (item);
        // round 190ox: a modulator armed in the Modulators panel: a drag on a knob sets that modulator's depth on it
        if (item.type == Item::knob && modring::armed() >= 0 && ! e.mods.isPopupMenu())
            if (const auto target = specFor (item).target; target && modring::beginDepthDrag (*target))
            {
                modDepthAnchor = e.position.y;
                dragItem = index;
                return;
            }

        if (kind == EffectKind::grossBeat && gbMouseDown (e, item, index)) // round 168m: the envelope editor and slot settings
            return;
        if (kind == EffectKind::distructor && distrMouseDown (e, item)) // round 190zz-A: the module bar
            return;
        if (isVocBands (item) && e.mods.isLeftButtonDown()) // round 190oa (DP-33): FL's band levels drawn with the mouse
        {
            vocDragging = true;
            dragItem = index;
            vocDrag (item, e.position, true);
            return;
        }
        // round 190oa (DP-44, capture 190oa C6): FL's right-click on one of Love Philter's eight unit switches shows that
        // unit (its page), with no menu and no solo
        if (kind == EffectKind::lovePhilter && e.mods.isPopupMenu() && item.type == Item::toggle && item.param != nullptr)
            for (int u = 0; u < 8; ++u)
                if (juce::String (item.param) == "Unit " + juce::String (u + 1) + " on") // (core/PluginLayout168r.inc philterName)
                {
                    page = page - page % 8 + u;
                    hoverItem = -1;
                    repaint();
                    return;
                }

        // round 190jd: Fruity Limiter's display switch (FL's scrolling graph by default; LYNX's transfer curve as a second view)
        if (! e.mods.isPopupMenu() && limiterViewItem (item))
            if (const auto part = limiterViewPartAt (item, e.position); part >= 0)
            {
                setLimiterView (part);
                return;
            }
        if (tpTraceItem (item) && ! e.mods.isPopupMenu()) // round 190lx (DP-31): the hover panel's switches and speed slider
            if (const auto part = tpPartAt (item, e.position); part >= 0)
            {
                if (part == 3)
                {
                    tpSpeedDragging = true;
                    dragItem = index;
                    tpSetSpeedAt (item, e.position.y);
                }
                else
                    (part == 0 ? tpShowIn : part == 1 ? tpShowOut : tpShowProc) ^= true;
                repaint (r.getSmallestIntegerContainer());
                return;
            }
        if (mbSpeedItem (item) && ! e.mods.isPopupMenu()) // round 190mk (DP-30): FL's SPEED slider
        {
            mbSpeedDragging = true;
            dragItem = index;
            mbSetSpeedAt (item, e.position.x);
            return;
        }
        if (limiterViewItem (item) && limiterGraphShown() && ! e.mods.isPopupMenu()) // round 190oa (DP-24 / DP-25): FL's toolbar
            if (const auto part = limPartAt (item, e.position); part >= 0)
            {
                if (part == 0)
                    limOptionsMenu (item);
                else if (part == 4)
                {
                    limSpeedDragging = true;
                    dragItem = index;
                    limSetSpeedAt (item, e.position.y);
                }
                else
                    (part == 1 ? limShowIn : part == 2 ? limShowEnv : limShowMarkers) ^= true;
                repaint (r.getSmallestIntegerContainer());
                return;
            }
        if (kind == EffectKind::maximus && item.type == Item::display && item.display != nullptr && ! e.mods.isPopupMenu()) // round 190oa (DP-27)
        {
            if (std::strcmp (item.display, "maxspeed") == 0)
            {
                maxSpeedDragging = true;
                dragItem = index;
                const auto t = r.reduced (2.0f * scale(), 0.0f);
                maxSpeed = juce::jlimit (0.0f, 1.0f, (e.position.x - t.getX()) / juce::jmax (1.0f, t.getWidth()));
                repaint (r.getSmallestIntegerContainer());
                return;
            }
            if (std::strcmp (item.display, "maxbands") == 0) // FL: "Clicking on the display area will Pause the display"
            {
                monitorPaused = ! monitorPaused;
                repaint (r.getSmallestIntegerContainer());
                return;
            }
        }
        if (limiterViewItem (item) || tpTraceItem (item)) // round 190ld (DP-25): FL's "Click on the display to Pause" (again: it scrolls on)
        {
            if (! e.mods.isPopupMenu())
            {
                monitorPaused = ! monitorPaused;
                repaint (r.getSmallestIntegerContainer());
            }
            return;
        }

        if (! e.mods.isPopupMenu() && isMixItem (item) && captionArea (item).contains (e.position))
        {
            pluginheader::toggleMixLock (kind);
            repaint();
            return;
        }

        if (hasStyle (item, plugui::pageTabs))
        {
            const auto n = juce::jmax (1, (int) plugui::optionLabels (item).size());
            const auto along = isVertical (item) ? (e.position.y - r.getY()) / r.getHeight() : (e.position.x - r.getX()) / r.getWidth();
            const auto o = juce::jlimit (0, n - 1, (int) (along * (float) n));
            if (item.steps > 0) // one digit of the page (EQUO: target ×1, bank ×3)
                page += (o - (page / item.steps) % n) * item.steps;
            else
                page = o;
            if (const auto p = paramOf (item); p >= 0) // round tp172b: page tabs that also choose a value (LuxeVerb's engine)
                setValue (p, n > 1 ? (float) o / (float) (n - 1) : 0.0f);
            hoverItem = -1;
            repaint();
            return;
        }

        if (isWaveShaperGraph (item)) // round 165: FL's point editor
        {
            if (wsMouseDown (e, item))
                dragItem = index;
            return;
        }
        if (isMaximusCurve (item)) // round 168x: FL's envelope editor on Maximus' In/Out graph (issue #40)
        {
            if (mxMouseDown (e, item))
                dragItem = index;
            return;
        }
        if (isPhilterCurve (item)) // round 173d3: Love Philter's articulator editor
        {
            if (lpMouseDown (e, item))
                dragItem = index;
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "vxmapsel") // round 173d3: Vocodex's map dropdown
        {
            vxMapMenu (rectOf (item));
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "pitchport") // round 190ez: drag up / down = port
        {
            if (! e.mods.isPopupMenu() && current() != nullptr)
            {
                portDragStart = effectMidiInPort (*current());
                portDragY = e.position.y;
                dragItem = index;
            }
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "equosend") // round 173d3: EQUO's send box
        {
            showTransmitterSendMenu (0, rectOf (item));
            return;
        }
        if (item.type == Item::display && (juce::String (item.display) == "tsssend0" || juce::String (item.display) == "tsssend1"))
        {
            showTransmitterSendMenu (juce::String (item.display) == "tsssend0" ? 0 : 1, rectOf (item));
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "tunekeys")
        {
            tuneKeyClick (rectOf (item), e.position);
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "tuneautokey")
        {
            autoKey (rectOf (item));
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "pitchring") // HOLD
        {
            tuneHold = ! tuneHold;
            if (tuneHold && ! pitchHistory.empty())
                holdPoint = pitchHistory.back();
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "vumeter") // the VU's selector: gain reduction / output / input
        {
            setVuMode ((vuMode + 1) % 3);
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "iometer") // round 135w: reset the peaks and the clip lamp
        {
            ioMeters = {};
            ioClip = false;
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "gcmeter") // round 152: reset the held change
        {
            gcHold = 0.0f;
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "grmeter") // round 137: reset the held reduction
        {
            grHold = 0.0f;
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "outmeter") // round 135w: reset the peak and the clip lamp
        {
            outMax = 0.0f;
            outClip = false;
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "taptempo") // round 129: the tap pad
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (now - lastTap > 2000)
                tapIntervals.clear();
            else
            {
                tapIntervals.push_back ((double) (now - lastTap));
                if (tapIntervals.size() > 4)
                    tapIntervals.erase (tapIntervals.begin());
                double sum = 0.0;
                for (const auto t : tapIntervals) sum += t;
                const auto msAvg = sum / (double) tapIntervals.size();
                tapBpm = 60000.0 / msAvg;
                const auto timeParam = plugui::paramIndex (kind, item.param), syncParam = plugui::paramIndex (kind, item.param2);
                std::vector<std::pair<int, float>> changes;
                if (const auto sync = presets::valueFromText (kind, syncParam, "ms"); sync && syncParam >= 0)
                    changes.push_back ({ syncParam, *sync });
                if (const auto t = presets::valueFromText (kind, timeParam, juce::String (msAvg, 1).toStdString() + " ms"); t && timeParam >= 0)
                    changes.push_back ({ timeParam, *t });
                bar.beginGesture();
                setParams (changes);
            }
            lastTap = now;
            repaint();
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "sgpresets")
        {
            const auto r = rectOf (item);
            setSoundgoodizerPreset (juce::jlimit (0, 3, (int) ((e.position.x - r.getX()) / r.getWidth() * 4.0f)));
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "sgamount")
        {
            dragItem = index;
            sgDragging = true;
            sgStart = soundgoodizerAmount();
            ui::showValueTip (*this, rectOf (item).toNearestInt(), juce::String (sgStart * 100.0f, 0) + "%");
            return;
        }
        if (item.type == Item::display && (juce::String (item.display) == "prismbands" || juce::String (item.display) == "emberbands"))
        {
            // band displays (round 108): drag a crossover line, or click a band to edit it (its page)
            const auto* fx = current();
            if (const auto p = dynui::crossoverNear (*fx, r, e.position.x, 6.0f * scale()); p >= 0)
            {
                dragItem = index;
                crossoverDrag = p;
                return;
            }
            if (! activeLayout().pages.empty())
            {
                page = juce::jlimit (0, (int) activeLayout().pages.size() - 1, dynui::bandAt (*fx, r, e.position.x));
                repaint();
            }
            return;
        }
        if (isGeminiGraph (item)) // round 137
        {
            geminiHandle = geminiNearest (item, e.position);
            if (geminiHandle >= 0)
            {
                dragItem = index;
                geminiDragging = true;
                bar.beginGesture();
            }
            return;
        }
        if (item.type == Item::display && juce::String (item.display) == "xy")
        {
            dragItem = index;
            xyDragging = true;
            xyMouse (e, item);
            return;
        }
        if (isRhythmPatterns (item)) // round 144: the rhythm editor's pattern menu
        {
            rhythmPatternsMenu (item);
            return;
        }
        if (isRhythmEdit (item))
        {
            if (e.mods.isPopupMenu())
            {
                rhythmPatternsMenu (item);
                return;
            }
            dragItem = index;
            rhythmMouse (e, item, true);
            return;
        }
        if (isBars (item))
        {
            dragItem = index;
            barsDragging = true;
            barsMouse (e, item, true);
            return;
        }
        if (item.type == Item::display) // the EQ graph
        {
            if (eqMouseDown (e, item) && eqDragging)
                dragItem = index;
            return;
        }

        const auto param = paramOf (item);
        if (param < 0)
            return;

        const auto spec = specFor (item);

        if (item.type == Item::menu && ! ui::isResetClick (e))
        {
            if (kind == EffectKind::parametricEq && item.colour >= 0)
            {
                eqSelected = item.colour;
                repaint();
                peqview::showBandMenu (*this, current()->params, item.colour, [this] (std::vector<std::pair<int, float>> changes) { setParams (changes); });
                return;
            }
            if (kind == EffectKind::hardwareInsert && (param == hwinsert::output || param == hwinsert::input))
            {
                showHwChannelMenu (param == hwinsert::output, r);
                return;
            }
            if (isSendTarget (param)) // FL's list: no destination, then every other insert by name (+ Transporter's send, round 167n)
            {
                juce::PopupMenu menu;
                const auto chosen = flbasic::sendTrack (valueOf (param));
                menu.addItem (tr ("None"), true, chosen <= 0, [this, param] { setValue (param, 0.0f); });
                const auto& mixer = engine.getSong().mixer;
                for (int t = 1; t < (int) mixer.size(); ++t)
                    if (t != track)
                        menu.addItem (juce::String (t) + "  " + insertName (t), engine.getSong().canRoute (track, t) || t == chosen, t == chosen,
                                      [this, param, t] { setValue (param, flbasic::sendTrackValue (t)); });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
                return;
            }
            if (kind == EffectKind::peakController && param == plugui::paramIndex (kind, "LFO shape")) // round 190kl (issue #197)
            {
                // FL's five shapes first (the default; FL projects stay exact), then LYNX's extra shapes
                const auto* fx = current();
                const auto extra = fx != nullptr ? peakshapes::idOf (fx->params[(std::size_t) peakshapes::extraShapeParam]) : 0;
                juce::PopupMenu menu;
                const auto labels = plugui::optionLabels (item);
                const auto chosen = plugui::optionAt (item, valueOf (param));
                // each item with a picture of its shape, as FL's own menu has (drawn by LYNX: one period); the picture
                // takes the place of the tick, so the shape playing is drawn in the editor's accent colour
                const auto icon = [this] (std::function<double (double)> f, bool playing) {
                    juce::Path path;
                    for (int i = 0; i <= 64; ++i)
                    {
                        const auto x = (double) i / 64.0;
                        const auto pt = juce::Point<float> ((float) (x * 24.0), (float) (2.0 + (1.0 - juce::jlimit (0.0, 1.0, f (x))) * 12.0));
                        if (i == 0)
                            path.startNewSubPath (pt);
                        else
                            path.lineTo (pt);
                    }
                    auto d = std::make_unique<juce::DrawablePath>();
                    d->setPath (path);
                    d->setFill (juce::FillType (juce::Colours::transparentBlack));
                    d->setStrokeFill (juce::FillType (playing ? accent : theme::colour::textPrimary));
                    d->setStrokeType (juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    return d;
                };
                const std::function<double (double)> flShapes[5] {
                    [] (double x) { return 0.5 + 0.5 * std::sin (juce::MathConstants<double>::twoPi * x); },
                    [] (double x) { return 1.0 - std::abs (2.0 * x - 1.0); },
                    [] (double x) { return x < 0.5 ? 1.0 : 0.0; },
                    [] (double x) { return x; },
                    [] (double x) { static const double v[4] { 0.3, 0.9, 0.1, 0.6 }; return v[juce::jlimit (0, 3, (int) (x * 4.0))]; } };
                for (int o = 0; o < (int) labels.size(); ++o)
                {
                    juce::PopupMenu::Item entry (optionTexts (item)[(std::size_t) o]);
                    entry.setTicked (extra == 0 && o == chosen);
                    if (o < 5)
                        entry.setImage (icon (flShapes[o], extra == 0 && o == chosen));
                    entry.setAction ([this, param, v = plugui::optionValue (item, o)] { setParams ({ { param, v }, { peakshapes::extraShapeParam, 0.0f } }); });
                    menu.addItem (std::move (entry));
                }
                menu.addSectionHeader (tr ("LYNX shapes"));
                for (int id = 1; id <= peakshapes::count; ++id)
                {
                    juce::PopupMenu::Item entry (tr (peakshapes::name (id)));
                    entry.setTicked (extra == id);
                    entry.setImage (icon ([id] (double x) { return peakshapes::wave (id, x, 7u); }, extra == id));
                    entry.setAction ([this, id] { setParams ({ { peakshapes::extraShapeParam, peakshapes::valueOf (id) } }); });
                    menu.addItem (std::move (entry));
                }
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
                return;
            }
            if (kind == EffectKind::lynxTune && param == lynxtune::scale) // round 128: + whole tone, diminished
            {
                const auto* fx = current();
                const auto more = fx != nullptr ? juce::roundToInt (fx->params[lynxtune::moreScales] * 2.0f) : 0;
                juce::PopupMenu menu;
                const auto labels = plugui::optionLabels (item);
                const auto chosen = plugui::optionAt (item, valueOf (param));
                for (int o = 0; o < (int) labels.size(); ++o)
                    menu.addItem (optionTexts (item)[(std::size_t) o], true, more == 0 && o == chosen,
                                  [this, param, v = plugui::optionValue (item, o)] { setParams ({ { param, v }, { lynxtune::moreScales, 0.0f } }); });
                menu.addSeparator();
                menu.addItem (tr ("Whole tone"), true, more == 1, [this] { setParams ({ { lynxtune::moreScales, 0.5f } }); });
                menu.addItem (tr ("Diminished"), true, more == 2, [this] { setParams ({ { lynxtune::moreScales, 1.0f } }); });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
                return;
            }
            const auto labels = plugui::optionLabels (item);
            const auto chosen = plugui::optionAt (item, valueOf (param));
            // round 114: wide mode menus step with the arrows at their ends (the reference reverbs' ◀ ▶), the middle opens the list
            if (hasStepArrows (item) && ! labels.empty())
            {
                const auto edge = 18.0f * scale();
                const auto dir = e.position.x < r.getX() + edge ? -1 : e.position.x > r.getRight() - edge ? 1 : 0;
                if (dir != 0)
                {
                    const auto n = (int) labels.size();
                    const auto next = (chosen + dir + n) % n;
                    setValue (param, plugui::optionValue (item, next));
                    ui::flashValueTip (*this, r.toNearestInt(), optionTexts (item)[(std::size_t) next]);
                    return;
                }
            }
            juce::PopupMenu menu;
            for (int o = 0; o < (int) labels.size(); ++o)
                if (kind == EffectKind::distructor && labels[(std::size_t) o].size() > 1 && labels[(std::size_t) o][0] == '-')
                    menu.addSectionHeader (lynx::utf8text::toJuce (labels[(std::size_t) o].substr (1))); // round 190zj: the cabinet list's headings
                else
                    menu.addItem (optionTexts (item)[(std::size_t) o], true, o == chosen,
                                  [this, param, v = plugui::optionValue (item, o)] { setValue (param, v); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())));
            return;
        }

        if (e.mods.isPopupMenu() && listedStepper (item)) // round 170c (#14): its values, then the parameter items
        {
            showStepperMenu (item, true);
            return;
        }
        if (e.mods.isPopupMenu() && delay3SyncedTime (item)) // round 190ld (DP-39): FL's Set ▸ note values
        {
            showDelay3TimeMenu (param, spec);
            return;
        }
        if (e.mods.isPopupMenu())
        {
            ui::showValueMenu (*this, &engine, spec, valueOf (param), [this, param] (double v) { setValue (param, (float) v); });
            return;
        }

        if (ui::isResetClick (e))
        {
            setValue (param, (float) spec.defaultValue);
            ui::flashValueTip (*this, r.toNearestInt(), spec.text (spec.defaultValue));
            return;
        }

        switch (item.type)
        {
            case Item::radio:
            case Item::tabs:
            {
                const auto n = juce::jmax (1, (int) plugui::optionLabels (item).size());
                auto o = item.type == Item::radio || isVertical (item) ? (int) ((e.position.y - r.getY()) / r.getHeight() * (float) n)
                                                  : (int) ((e.position.x - r.getX()) / r.getWidth() * (float) n);
                if (hasStyle (item, plugui::batToggle) && n == 2) // round tp172d (slice 8): a click flips the bat toggle
                    o = plugui::optionAt (item, valueOf (param)) == 0 ? 1 : 0;
                if (hasStyle (item, plugui::rotarySelector)) // ... and turns the selector to the printed option nearest the click
                {
                    const auto c = selectorKnobArea (item).getCentre();
                    const auto a = std::atan2 (e.position.x - c.x, c.y - e.position.y);
                    auto best = 1e9f;
                    for (int k = 0; k < n; ++k)
                        if (const auto d = std::abs (a - selectorAngle (k, n)); d < best)
                            best = d, o = k;
                }
                if (item.type == Item::radio && item.columns > 0)
                    for (int k = 0; k < n; ++k)
                        if (gridCell (item, k, n).contains (e.position))
                            o = k;
                setValue (param, plugui::optionValue (item, juce::jlimit (0, n - 1, o)));
                return;
            }
            case Item::toggle:
                if (kind == EffectKind::vocoder && item.param != nullptr && std::strcmp (item.param, "Hold") == 0)
                {
                    // round 190ld (DP-32): FL's HOLD is momentary (capture 190ld B4, fl-vocoder-hold-pressed / -normal):
                    // the band levels freeze while it is held down and move again on release
                    vocHoldParam = param;
                    setValue (param, 1.0f);
                    return;
                }
                setValue (param, valueOf (param) >= 0.5f ? 0.0f : 1.0f);
                return;
            case Item::stepper:
                // round 170c (#14): the arrows' halves split at the value box's centre (the caption above it moved the
                // split down before), and a small stepper's arrows get a 10 px hit area
                if (const auto arrow = stepperArrowAt (item, e.position); arrow != 0)
                {
                    stepStepper (item, arrow);
                    return;
                }
                stepperDragIndex = listedStepper (item) ? stepperIndex (item, valueOf (param)) : -1;
                stepperMoved = false;
                break;
            case Item::hslider:
            case Item::vslider:
            case Item::knob:
            case Item::value:
            case Item::menu:
            case Item::section:
            case Item::label:
            case Item::display:
                break;
        }

        dragItem = index;
        drag.begin (e, valueOf (param));
        ui::showValueTip (*this, r.toNearestInt(), spec.text (valueOf (param)));
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (modring::depthDragging()) // (round 190ox)
        {
            modring::dragDepth (modDepthAnchor - e.position.y, flmods::ctrl (e.mods) || e.mods.isShiftDown());
            repaint();
            return;
        }
        if (tpSpeedDragging && dragItem >= 0 && dragItem < (int) activeLayout().items.size()) // round 190lx (DP-31)
        {
            tpSetSpeedAt (activeLayout().items[(std::size_t) dragItem], e.position.y);
            return;
        }
        if (vocDragging && dragItem >= 0 && dragItem < (int) activeLayout().items.size()) // round 190oa (DP-33)
        {
            vocDrag (activeLayout().items[(std::size_t) dragItem], e.position, false);
            return;
        }
        if (limSpeedDragging && dragItem >= 0 && dragItem < (int) activeLayout().items.size()) // round 190oa (DP-25)
        {
            limSetSpeedAt (activeLayout().items[(std::size_t) dragItem], e.position.y);
            return;
        }
        if (maxSpeedDragging && dragItem >= 0 && dragItem < (int) activeLayout().items.size()) // round 190oa (DP-27)
        {
            const auto r = rectOf (activeLayout().items[(std::size_t) dragItem]);
            const auto t = r.reduced (2.0f * scale(), 0.0f);
            maxSpeed = juce::jlimit (0.0f, 1.0f, (e.position.x - t.getX()) / juce::jmax (1.0f, t.getWidth()));
            repaint (r.getSmallestIntegerContainer());
            return;
        }
        if (mbSpeedDragging && dragItem >= 0 && dragItem < (int) activeLayout().items.size()) // round 190mk (DP-30)
        {
            mbSetSpeedAt (activeLayout().items[(std::size_t) dragItem], e.position.x);
            return;
        }
        if (mxDragging && dragItem >= 0) // round 168x: Maximus' curve
        {
            mxMouseDrag (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (lpDragging && dragItem >= 0) // round 173d3: Love Philter's articulator curve
        {
            lpMouseDrag (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (wsDragState && dragItem >= 0) // round 165: the WaveShaper's curve
        {
            wsMouseDrag (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (gbDragging && dragItem >= 0) // round 168m: Gross Beat's envelope
        {
            gbEnvelopeDrag (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (gbScratching) // round 190oa (DP-8): the scratch dial
        {
            gbScratchDrag (e);
            return;
        }
        if (portDragStart >= -1 && dragItem >= 0) // round 190ez: Pitcher's MIDI port, one number per 11 px (FL: 33 px up
        {                                         // took "..." to 2, live FL check 190ew)
            const auto port = juce::jlimit (-1, 255, portDragStart + (int) std::floor ((portDragY - e.position.y) / 11.0f));
            if (current() != nullptr && port != effectMidiInPort (*current()))
                editSlot ([port] (EffectSlot& target) { setEffectMidiInPort (target, port); });
            return;
        }
        if (crossoverDrag >= 0 && dragItem >= 0)
        {
            const auto r = rectOf (activeLayout().items[(std::size_t) dragItem]);
            const auto v = dynui::crossoverValueAt (*current(), r, e.position.x);
            setValue (crossoverDrag, v);
            ui::showValueTip (*this, r.toNearestInt(), valueText (crossoverDrag, v));
            return;
        }
        if (eqDragging)
        {
            eqMouseDrag (e);
            return;
        }
        if (sgDragging && dragItem >= 0)
        {
            const auto v = juce::jlimit (0.0f, 1.0f, sgStart - (float) e.getDistanceFromDragStartY() / (flmods::ctrl (e.mods) ? 800.0f : 200.0f));
            setSoundgoodizerAmount (v);
            ui::showValueTip (*this, rectOf (activeLayout().items[(std::size_t) dragItem]).toNearestInt(), juce::String (v * 100.0f, 0) + "%");
            return;
        }
        if (xyDragging && dragItem >= 0)
        {
            xyMouse (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (geminiDragging && dragItem >= 0) // round 137
        {
            geminiMouse (e, activeLayout().items[(std::size_t) dragItem]);
            return;
        }
        if (barsDragging && dragItem >= 0)
        {
            barsMouse (e, activeLayout().items[(std::size_t) dragItem], false);
            return;
        }
        if (rhythmDrag >= 0 && dragItem >= 0) // round 144
        {
            rhythmMouse (e, activeLayout().items[(std::size_t) dragItem], false);
            return;
        }
        if (tuneRangeDrag >= 0) // round 147: LYNX Tune's range boundary
        {
            for (const auto& it : activeLayout().items)
                if (it.type == Item::display && juce::String (it.display) == "tunekeys")
                    tuneSetRangeAt (rectOf (it), e.position.x, false);
            return;
        }
        if (dragItem < 0 || ! drag.isActive())
            return;
        const auto& item = activeLayout().items[(std::size_t) dragItem];
        const auto param = paramOf (item);
        const auto spec = specFor (item);
        if (listedStepper (item) && stepperDragIndex >= 0) // round 170c (#14): one value per stepperDragPixels
        {
            stepperMoved = stepperMoved || std::abs (e.getDistanceFromDragStartY()) >= 3;
            const auto v = stepperValue (item, stepperDragIndex + (int) std::trunc (-(float) e.getDistanceFromDragStartY() / stepperDragPixels));
            setValue (param, v);
            ui::showValueTip (*this, rectOf (item).toNearestInt(), spec.text (v));
            return;
        }
        auto v = drag.update (e, spec);
        if (item.type == Item::hslider) // horizontal sliders follow the mouse sideways too
        {
            const auto r = rectOf (item);
            v = juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX() - 4.0f * scale()) / juce::jmax (1.0f, r.getWidth() - 8.0f * scale())));
            if (flmods::ctrl (e.mods))
                v = drag.update (e, spec);
        }
        setValue (param, (float) v);
        ui::showValueTip (*this, rectOf (item).toNearestInt(), spec.text (v));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (modring::depthDragging()) // (round 190ox)
        {
            modring::endDepthDrag();
            dragItem = -1;
            repaint();
            return;
        }
        if (kind == EffectKind::fruityLimiter) // (round 190mf, DP-26: the knee curve goes with the release)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] { if (safe != nullptr) safe->repaint(); });
        tpSpeedDragging = false;
        limSpeedDragging = maxSpeedDragging = vocDragging = false; // (round 190oa)
        vocLastColumn = -1;
        if (std::exchange (mbSpeedDragging, false)) // round 190mk (DP-30)
        {
            dragItem = -1;
            mbCommitSpeed();
            return;
        }
        if (kind == EffectKind::fruityMultiband && mbCrossoverHeld()) // (round 190mk: the peak display comes back on release)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (this)] { if (safe != nullptr) safe->repaint(); });
        if (vocHoldParam >= 0) // round 190ld: the momentary HOLD lets go
        {
            setValue (std::exchange (vocHoldParam, -1), 0.0f);
            return;
        }
        eqDragging = false;
        if (eqSelected == eqMainLevel)
            eqSelected = -1;
        if (eqSoloing) // round 190ih: the momentary band solo ends with the click
        {
            eqSoloing = false;
            peq::setSoloBand (runningEffect().get(), -1);
            repaint();
        }
        if (portDragStart >= -1) // round 190ez
        {
            portDragStart = -2;
            dragItem = -1;
        }
        if (wsDragState) // round 165
        {
            wsMouseUp();
            dragItem = -1;
        }
        if (mxDragging) // round 168x
        {
            mxMouseUp();
            dragItem = -1;
        }
        if (lpDragging) // round 173d3
        {
            lpMouseUp();
            dragItem = -1;
        }
        if (gbDragging) // round 168m
        {
            gbEnvelopeUp();
            dragItem = -1;
        }
        if (gbScratching) // round 190oa (DP-8): released, the dial springs back
        {
            gbScratchUp();
            dragItem = -1;
        }
        tuneKeyRelease(); // LYNX Tune's keyboard without LATCH: the edit lasts while the key is held
        if (crossoverDrag >= 0)
        {
            crossoverDrag = -1;
            dragItem = -1;
            ui::hideValueTip();
        }
        if (geminiDragging) // round 137
        {
            geminiDragging = false;
            geminiHandle = -1;
            dragItem = -1;
            ui::hideValueTip();
        }
        if (rhythmDrag >= 0 || (dragItem >= 0 && isRhythmEdit (activeLayout().items[(std::size_t) dragItem]))) // round 144
        {
            rhythmDrag = -1;
            dragItem = -1;
            ui::hideValueTip();
            repaint();
        }
        if (xyDragging || sgDragging || barsDragging)
        {
            xyDragging = sgDragging = barsDragging = false;
            dragItem = -1;
            ui::hideValueTip();
        }
        if (dragItem >= 0)
        {
            drag.end();
            // round 170c (issue #14: "Oversampling: Off" could not be changed): a click on a stepper's value (no drag)
            // lists its values, as FL's value selectors do; the arrows step, a drag or the wheel moves it
            stepperDragIndex = -1;
            if (const auto& item = activeLayout().items[(std::size_t) dragItem];
                listedStepper (item) && ! stepperMoved && ! e.mods.isPopupMenu())
            {
                dragItem = -1;
                ui::hideValueTip();
                ++stepperMenusShown;
                showStepperMenu (item, false);
                repaint();
                return;
            }
            dragItem = -1;
            ui::hideValueTip();
            repaint();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto index = itemAt (e.position);
        if (index < 0)
            return;
        const auto& item = activeLayout().items[(std::size_t) index];
        if (isRhythmEdit (item)) // round 144: add / remove a tap
        {
            rhythmDoubleClick (e, item);
            return;
        }
        if (isRhythmPatterns (item) || isWaveShaperGraph (item) || isGbAny (item) || isMaximusCurve (item) || isPhilterCurve (item))
            return;
        if (isGeminiGraph (item)) // round 137: an EQ marker = its shelf on / off
        {
            if (juce::String (item.display) == "geminieq")
                if (const auto k = geminiNearest (item, e.position); k >= 0)
                {
                    const auto h = geminiHandles (item)[(std::size_t) k];
                    setParams ({ { h.on, valueOf (h.on) >= 0.5f ? 0.0f : 1.0f } });
                }
            return;
        }
        if (item.type == Item::display) // EQ graph: the band under the mouse back to 0 dB
        {
            if (const auto* fx = current(); fx != nullptr)
                if (const auto b = peqview::bandAt (eqGraph (rectOf (item)), fx->params, e.position, eqRange); b >= 0)
                    setParams ({ { peq::param (b, 2), 0.5f } });
            return;
        }
        if (item.type == Item::radio || item.type == Item::tabs || item.type == Item::toggle || item.type == Item::menu || paramOf (item) < 0)
            return;
        const auto spec = specFor (item);
        setValue (paramOf (item), (float) spec.defaultValue);
    }

    // --- steppers (round 170c, issue #14: "Oversampling: Off" could not be changed on a Mac) --------------------
    // A stepper with a short list of values (its `steps` = the last value's index, 1…64) works like FL's value selectors:
    // the arrows step one value, a click on the value lists them all (a menu; the right-click menu lists them too, above
    // the usual parameter items), a vertical drag moves one value per stepperDragPixels, the wheel one value per notch and a
    // trackpad one value per stepperTrackpadDelta of accumulated scroll (a Mac trackpad sends many tiny smooth deltas).
    static constexpr float stepperDragPixels = 10.0f, stepperTrackpadDelta = 0.12f;
    static bool listedStepper (const LayoutItem& item) noexcept { return item.type == Item::stepper && item.steps > 0 && item.steps <= 64; }

    juce::Rectangle<float> stepperBox (const LayoutItem& item) const
    {
        auto box = rectOf (item);
        if (item.label != nullptr && ! hasStyle (item, plugui::noCaption))
            box.removeFromTop (12.0f * scale());
        return box;
    }

    juce::Rectangle<float> stepperArrows (const LayoutItem& item) const
    {
        auto box = stepperBox (item);
        return box.removeFromRight (juce::jmin (12.0f * scale(), box.getWidth() * 0.4f));
    }

    // the arrows' hit area: at least 10 px wide (the drawn arrows of a small stepper are narrower), never the whole box
    int stepperArrowAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto box = stepperBox (item);
        const auto drawn = stepperArrows (item);
        const auto hit = box.withLeft (juce::jmax (box.getX() + box.getWidth() * 0.5f, juce::jmin (drawn.getX(), box.getRight() - 10.0f * scale())));
        if (! hit.contains (p))
            return 0;
        return p.y < box.getCentreY() ? 1 : -1;
    }

    float stepperValue (const LayoutItem& item, int index) const { return juce::jlimit (0.0f, 1.0f, (float) index / (float) item.steps); }
    int stepperIndex (const LayoutItem& item, float value) const { return juce::jlimit (0, item.steps, juce::roundToInt (value * (float) item.steps)); }

    void stepStepper (const LayoutItem& item, int delta)
    {
        const auto param = paramOf (item);
        if (param < 0 || delta == 0)
            return;
        const auto step = item.steps > 0 ? 1.0f / (float) item.steps : 0.01f;
        const auto v = listedStepper (item) ? stepperValue (item, stepperIndex (item, valueOf (param)) + delta)
                                            : juce::jlimit (0.0f, 1.0f, valueOf (param) + (float) delta * step);
        storeValue (param, v);
        ui::reportTweak (specFor (item));
        ui::flashValueTip (*this, rectOf (item).toNearestInt(), valueText (param, valueOf (param)));
    }

    // every value of a listed stepper, the current one ticked (FL's value selectors list theirs)
    juce::PopupMenu stepperMenu (const LayoutItem& item)
    {
        juce::PopupMenu menu;
        const auto param = paramOf (item);
        if (param < 0 || ! listedStepper (item))
            return menu;
        const auto now = stepperIndex (item, valueOf (param));
        for (int k = 0; k <= item.steps; ++k)
            menu.addItem (valueText (param, stepperValue (item, k)), true, k == now,
                          [safe = juce::Component::SafePointer<NativeEffectEditor> (this), param, v = stepperValue (item, k)] {
                              if (safe != nullptr)
                                  safe->setValue (param, v);
                          });
        return menu;
    }

    void showStepperMenu (const LayoutItem& item, bool withParameterItems)
    {
        auto menu = stepperMenu (item);
        if (menu.getNumItems() == 0)
            return;
        const auto param = paramOf (item);
        const auto spec = specFor (item);
        if (withParameterItems)
        {
            menu.addSeparator();
            ui::addValueItems (menu, *this, &engine, spec, valueOf (param), [safe = juce::Component::SafePointer<NativeEffectEditor> (this), param] (double v) {
                if (safe != nullptr)
                    safe->setValue (param, (float) v);
            });
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (stepperBox (item).toNearestInt())));
    }

public:
    // Round 170c (#14): every stepper of the current page driven by synthetic input — a click on each arrow, a click on
    // the value (its menu), a drag up and down, wheel notches, trackpad scrolls. One line per stepper: OK / FAIL and why.
    // Round 190rb: the help line under every control of every page with a parameter (hover, paint): one line per
    // control whose parameter index lies past the plain parameters (a state-backed control or a hidden parameter with a
    // control, the indices that crashed the paint in 0.1.31), "<name>: OK <text>" or "FAIL ...", then "checked N"
    juce::String helpLineSelfTest()
    {
        juce::String report;
        if (! hasHelpLine())
            return report;
        if (getWidth() <= 0 || getHeight() <= 0)
            setSize (juce::jmax (200, activeLayout().width), juce::jmax (150, activeLayout().height + (int) (headerHeight + footerHeight())));
        juce::Image image (juce::Image::ARGB, getWidth(), getHeight(), true);
        juce::Graphics g (image);
        const auto plain = (int) effectInfo (kind).params.size();
        int checked = 0;
        const auto& items = activeLayout().items;
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto p = paramOf (items[i]);
            if (p < 0)
                continue;
            hoverItem = (int) i;
            paintHelpLine (g);
            ++checked;
            if (p >= plain)
            {
                const auto* name = plugui::paramName (kind, p);
                report << juce::String (effectInfo (kind).name) << " / " << (items[i].param != nullptr ? items[i].param : "?") << ": "
                       << (name != nullptr && *name != 0 ? "OK" : "FAIL no name") << "\n";
            }
        }
        hoverItem = -1;
        report << juce::String (effectInfo (kind).name) << " checked " << checked << "\n";
        return report;
    }

    juce::String stepperSelfTest()
    {
        juce::String report;
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto& items = activeLayout().items;
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto& item = items[i];
            if (item.type != Item::stepper || ! visible (item))
                continue;
            const auto param = paramOf (item);
            juce::String line = juce::String (effectInfo (kind).name) + " / " + (item.param != nullptr ? item.param : "?") + " (steps " + juce::String (item.steps) + "): ";
            if (param < 0)
            {
                report << line << "FAIL no parameter\n";
                continue;
            }
            // a control kept in FL's state (Maximus, Vocodex...) is editable only once the slot has FL's state
            if (isStateParam (param) && current() != nullptr && ! stateTable().get (current()->state, plugui::stateIndex (kind, param)))
            {
                report << line << "SKIP state-backed, the slot has no FL state\n";
                continue;
            }
            juce::StringArray fails;
            const auto now = juce::Time::getCurrentTime();
            auto event = [&] (juce::Point<float> p, juce::ModifierKeys mods, std::optional<juce::Point<float>> down = {}) {
                return juce::MouseEvent (source, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, down.value_or (p), now, 1, false);
            };
            const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            // (a state parameter's edit reaches the slot through the engine's message queue)
            auto settle = [this] { engine.dispatchPendingMessages(); };
            auto set = [&] (float v) { setValue (param, v); settle(); };
            auto click = [&] (juce::Point<float> p) {
                mouseDown (event (p, left));
                mouseUp (event (p, juce::ModifierKeys()));
                juce::PopupMenu::dismissAllActiveMenus();
                settle();
            };
            const auto box = stepperBox (item);
            const auto arrows = stepperArrows (item);
            const auto upAt = juce::Point<float> (arrows.getCentreX(), box.getY() + box.getHeight() * 0.25f);
            const auto downAt = juce::Point<float> (arrows.getCentreX(), box.getY() + box.getHeight() * 0.75f);
            const auto body = juce::Point<float> (box.getX() + juce::jmax (2.0f, (arrows.getX() - box.getX()) * 0.5f), box.getCentreY());
            const auto start = valueOf (param);
            const auto low = 0.0f;

            // arrows: from the lowest value, up then down
            set (low);
            click (upAt);
            const auto afterUp = valueOf (param);
            if (! (afterUp > low))
                fails.add ("up arrow");
            click (downAt);
            if (std::abs (valueOf (param) - low) > 1.0e-4f)
                fails.add ("down arrow (" + valueText (param, low) + " -> " + valueText (param, afterUp) + " -> " + valueText (param, valueOf (param))
                           + ", raw " + juce::String (afterUp, 4) + " / " + juce::String (valueOf (param), 4) + ")");

            if (listedStepper (item))
            {
                // the value's menu: every value, choosing the last one sets it
                auto menu = stepperMenu (item);
                if (menu.getNumItems() != item.steps + 1)
                    fails.add ("menu has " + juce::String (menu.getNumItems()) + " items");
                std::function<void()> last;
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                    last = it.getItem().action;
                if (last)
                    last();
                settle();
                if (std::abs (valueOf (param) - 1.0f) > 1.0e-4f)
                    fails.add ("menu choice");
                // a click on the value opens it (and changes nothing by itself)
                set (low);
                stepperMenusShown = 0;
                click (body);
                if (stepperMenusShown != 1)
                    fails.add ("click on the value shows no menu");
                if (std::abs (valueOf (param) - low) > 1.0e-4f)
                    fails.add ("click on the value changed it");

                // drag up three values, then back down
                set (low);
                mouseDown (event (body, left));
                mouseDrag (event (body.translated (0.0f, -3.4f * stepperDragPixels), left, body));
                settle();
                const auto dragged = stepperIndex (item, valueOf (param));
                mouseDrag (event (body, left, body));
                mouseUp (event (body, juce::ModifierKeys(), body));
                juce::PopupMenu::dismissAllActiveMenus();
                settle();
                if (dragged != juce::jmin (3, item.steps))
                    fails.add ("drag up gave value " + juce::String (dragged));
                if (stepperIndex (item, valueOf (param)) != 0)
                    fails.add ("drag back");

                // a wheel notch up, then a trackpad scroll (many small smooth deltas) up
                set (low);
                juce::MouseWheelDetails notch { 0.0f, 0.15f, false, false, false };
                mouseWheelMove (event (body, juce::ModifierKeys()), notch);
                settle();
                if (stepperIndex (item, valueOf (param)) != 1)
                    fails.add ("wheel notch gave value " + juce::String (stepperIndex (item, valueOf (param))));
                set (low);
                stepperWheel = 0.0f;
                juce::MouseWheelDetails pad { 0.0f, 0.02f, false, true, false };
                for (int k = 0; k < 7; ++k)
                {
                    mouseWheelMove (event (body, juce::ModifierKeys()), pad);
                    settle();
                }
                if (stepperIndex (item, valueOf (param)) != 1)
                    fails.add ("trackpad scroll gave value " + juce::String (stepperIndex (item, valueOf (param))));
            }
            set (start);
            report << line << (fails.isEmpty() ? juce::String ("OK") : "FAIL " + fails.joinIntoString (", ")) << "\n";
        }
        return report;
    }

private:
    int stepperMenusShown = 0;     // (the self-test counts the menus a click opens)
    float stepperWheel = 0.0f;     // a trackpad's accumulated scroll over a listed stepper
    int stepperDragIndex = -1;     // the value a drag started from (-1 = no stepper drag)
    int portDragStart = -2;        // round 190ez: Pitcher's MIDI port when its drag started (-2 = no drag)
    float portDragY = 0.0f;
    bool stepperMoved = false;     // that drag moved (then its mouse-up opens no menu)

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto index = itemAt (e.position);
        if (index < 0)
            return;
        const auto& item = activeLayout().items[(std::size_t) index];
        if (kind == EffectKind::grossBeat && isGbItem (item, "gbjog")) // round 190oa (DP-8): the scratch dial
        {
            if (! ui::wheelTurnsKnobs (e)) // (issue #457, round 190wc: Settings › "Mouse wheel on knobs and faders")
                return juce::Component::mouseWheelMove (e, wheel);
            gbScratchWheel (wheel);
            return;
        }
        if (isWaveShaperGraph (item) || isGbAny (item) || isMaximusCurve (item) || isPhilterCurve (item))
            return;
        if (item.type == Item::display && juce::String (item.display) == "tssenvelope") // FL's envelope view speed
        {
            if (auto* view = const_cast<transmitter::EnvelopeView*> (transmitter::envelopeOf (runningEffect().get())))
            {
                const auto speed = juce::jlimit (0, 100, view->speed.load() + (wheel.deltaY > 0 ? 2 : -2));
                view->speed.store (speed);
                view->columnLength.store (transmitter::columnSamples (juce::jmax (1.0, engine.getTransport().sampleRate.load()), speed));
                repaint();
            }
            return;
        }
        if (item.type == Item::display) // EQ graph: Q / bandwidth of the band under the mouse (or the selected one)
        {
            const auto* fx = current();
            if (fx == nullptr)
                return;
            auto b = peqview::bandAt (eqGraph (rectOf (item)), fx->params, e.position, eqRange);
            if (b < 0)
                b = eqSelected;
            if (b < 0)
                return;
            if (! ui::wheelTurnsKnobs (e)) // (issue #457, round 190wc: the band's width is a knob too)
                return juce::Component::mouseWheelMove (e, wheel);
            eqSelected = b;
            const auto q = fx->params[(std::size_t) peq::param (b, 3)];
            // wheel up = narrower; FL's width grows the other way
            const auto step = peq::flLaw (fx->params) ? -wheel.deltaY * 0.15f : wheel.deltaY * 0.15f;
            setParams ({ { peq::param (b, 3), q + step } });
            return;
        }
        const auto param = paramOf (item);
        if (param < 0)
            return;
        auto spec = specFor (item);
        if (item.type == Item::radio || item.type == Item::tabs)
        {
            const auto n = (int) plugui::optionLabels (item).size();
            const auto o = plugui::optionAt (item, valueOf (param)) + (wheel.deltaY > 0 ? (item.type == Item::radio ? -1 : 1) : (item.type == Item::radio ? 1 : -1));
            setValue (param, plugui::optionValue (item, juce::jlimit (0, n - 1, o)));
            return;
        }
        if (listedStepper (item)) // round 170c (#14): one value per notch; a trackpad's small deltas add up to one
        {
            const auto delta = std::abs (wheel.deltaY) >= std::abs (wheel.deltaX) ? wheel.deltaY : -wheel.deltaX;
            if (delta == 0.0f || ui::wheelScrolling() || ! ui::wheelGestureTakes (e, wheel))
                return;
            const auto sign = wheel.isReversed ? -1.0f : 1.0f;
            if (! wheel.isSmooth)
            {
                stepStepper (item, delta * sign > 0.0f ? 1 : -1);
                return;
            }
            stepperWheel += delta * sign;
            if (std::abs (stepperWheel) >= stepperTrackpadDelta)
            {
                stepStepper (item, stepperWheel > 0.0f ? 1 : -1);
                stepperWheel = 0.0f;
            }
            return;
        }
        if (item.type == Item::stepper && item.steps > 1000 && wheel.deltaY != 0.0f) // a fine count (the hardware insert's delay in samples): one per notch, Shift ×10
        {
            const auto step = (e.mods.isShiftDown() ? 10.0f : 1.0f) / (float) item.steps;
            setValue (param, juce::jlimit (0.0f, 1.0f, valueOf (param) + (wheel.deltaY > 0.0f ? step : -step)));
            ui::flashValueTip (*this, rectOf (item).toNearestInt(), valueText (param, valueOf (param)));
            return;
        }
        if (const auto v = ui::wheelValue (valueOf (param), e, wheel, spec))
        {
            setValue (param, (float) *v);
            ui::flashValueTip (*this, rectOf (item).toNearestInt(), spec.text (*v));
        }
    }

    ui::Hint hintAt (juce::Point<int> position) override
    {
        const auto p = position.toFloat();
        switch (headerItemAt (p))
        {
            case 1: return { tr ("Options: presets, reset, bypass"), {}, false, true };
            case 2: return { tr ("Presets: click for the list, arrows step through it"), presetName, false, true };
            case 3: return { tr ("Previous preset"), {}, false, false };
            case 4: return { tr ("Next preset"), {}, false, false };
            case 5: return { bar.hintFor (bar.partAt (p)), bar.presetLabel(), false, true };
            case 6: return { tr ("Sidechain input: the insert this effect listens to. Picking one routes it here at level 0; it keeps its own outputs  [LMB] choose"),
                             {}, false, true };
            case 7: return { pluginheader::ledHint(), {}, false, false };
            default: break;
        }
        if (kind == EffectKind::hardcore) // round 190yz (B-Hardcore 40d519): an empty pedal box says how to fill it
            if (const auto* fx = current())
                for (int box = 0; box < 5; ++box)
                {
                    const auto x0 = 22.0f + 147.0f * (float) box; // (PluginLayoutFx.inc hardcoreLayout: the box's cell)
                    LayoutItem cell;
                    cell.x = x0, cell.y = 150.0f, cell.w = 130.0f, cell.h = 300.0f; // (the cell and the pedal menu under it)
                    const auto pedal = plugui::paramIndex (kind, ("Box " + std::to_string (box + 1) + " pedal").c_str());
                    if (pedal >= 0 && pedal < (int) fx->params.size() && fx->params[(std::size_t) pedal] < 0.5f / 11.0f
                        && rectOf (cell).contains (p) && itemAt (p) < 0)
                        return { tr ("Empty pedal slot: choose a pedal in the menu under it"), {}, false, false };
                }
        const auto index = itemAt (p);
        if (index < 0)
            return {};
        const auto& item = activeLayout().items[(std::size_t) index];
        if (const auto band = mbBandOf (item); band >= 0) // round 190mf (DP-29): FL's "Low 39% (-8.3dB)"
        {
            static const char* const names[] { TR_NOOP ("Low"), TR_NOOP ("Mid"), TR_NOOP ("High") };
            const auto level = juce::jmax (mbShown[(std::size_t) band][0], mbShown[(std::size_t) band][1]);
            return { tr (names[band]) + " " + juce::String (juce::roundToInt (level * 100.0f)) + "% ("
                         + (level > 1.0e-5f ? juce::String (juce::Decibels::gainToDecibels (level), 1) : juce::String ("-inf")) + "dB)",
                     {}, false, false };
        }
        if (mbSpeedItem (item)) // round 190mk (DP-30): FL's SPEED
            return { tr ("Speed of the peak display: [LMB] drag  (far left: off, only the crossover graph)"),
                     mbSpeed() <= 0.0f ? tr ("Off") : juce::String (juce::roundToInt (mbSpeed() * 100.0f)) + "%", false, false };
        if (limiterViewItem (item) && limiterViewPartAt (item, p) >= 0) // round 190jd
            return { tr ("Display: FL's scrolling graph or LYNX's transfer curve  [LMB] switch (kept for this effect)"),
                     limiterViewPartAt (item, p) == 0 ? tr ("GRAPH") : tr ("CURVE"), false, false };
        if (tpTraceItem (item)) // round 190lx (DP-31)
            return { tr ("Transient Processor: input peaks (green), output peaks (purple), the transient processing (red; above the middle line a boost, below a cut)  [LMB] pause / resume"),
                     monitorPaused ? tr ("Paused") : juce::String(), false, false };
        if (limiterViewItem (item) && limiterGraphShown()) // round 190oa (DP-24 / DP-25): FL's toolbar hints
            switch (limPartAt (item, p))
            {
                case 0: return { tr ("Options"), {}, false, true };
                case 1: return { tr ("Show input peaks"), limShowIn ? tr ("On") : tr ("Off"), false, false };
                case 2: return { tr ("Show analysis & gain envelopes"), limShowEnv ? tr ("On") : tr ("Off"), false, false };
                case 3: return { tr ("Show level markers"), limShowMarkers ? tr ("On") : tr ("Off"), false, false };
                case 4: return { tr ("Scrolling speed"), juce::String (juce::roundToInt (speedFactor (limSpeed) * 100.0)) + "%", false, false };
                default: break;
            }
        if (isVocBands (item)) // round 190oa (DP-33): FL's hint
            return { vocHint (item, p), {}, false, false };
        if (kind == EffectKind::maximus && item.type == Item::display && juce::String (item.display) == "maxspeed") // round 190oa (DP-27)
            return { tr ("Monitor scrolling speed"), juce::String (juce::roundToInt (speedFactor (maxSpeed) * 100.0)) + "%", false, false };
        if (kind == EffectKind::maximus && item.type == Item::display && juce::String (item.display) == "maxbands")
            return { tr ("Monitor: the selected band's level going in and out  [LMB] pause / resume"), monitorPaused ? "II " + tr ("PAUSE") : juce::String(), false, false };
        if (limiterViewItem (item)) // round 190ld (DP-25)
            return { tr ("Analysis display  [LMB] pause / resume"), monitorPaused ? "II " + tr ("PAUSE") : juce::String(), false, false };
        if (item.type == Item::display && juce::String (item.display) == "sgamount")
            return { tr ("Amount: drag up or down (Ctrl: fine)"), juce::String (soundgoodizerAmount() * 100.0f, 0) + "%", false, false };
        if (item.type == Item::display && juce::String (item.display) == "sgpresets")
            return { sgApprox ? tr ("Soundgoodizer preset A to D (approximated: FL Studio's preset files were not found)")
                              : tr ("Soundgoodizer preset A to D (read from your FL installation)"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "vumeter")
            return { tr ("VU meter: click to show the gain reduction, the output or the input level"), vuMode == 2 ? tr ("Output") : vuMode == 1 ? tr ("Input") : tr ("Gain reduction"), false, false };
        if (item.type == Item::display && juce::String (item.display) == "taptempo")
            return { tr ("Tap tempo: click in time (two taps or more) to set the delay"), tapBpm > 0.0 ? juce::String (tapBpm, 1) + " BPM" : juce::String(), false, false };
        if (item.type == Item::display && juce::String (item.display) == "iometer")
            return { tr ("Input and output level (peak, dBFS); the numbers hold the highest peak; OUT turns red when the output clips; click to reset"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "gcmeter")
            return { tr ("Gain change (dB): down = reduction, up = the expansion's boost below 1:1; the number holds the largest change; click to reset"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "limitpill")
            return { tr ("Output limiter: lit while it keeps the output under 0 dBFS"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "outmeter")
            return { tr ("Output level (peak, dBFS): the lamp lights when the output clips, the number holds the highest peak; click to reset"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "xy")
            return { tr ("Drag the point: both values at once"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "tunekeys") // round 147
            return { tuneKeysHint (rectOf (item), p), {}, false, false };
        if (isRhythmEdit (item)) // round 144
            return { tr ("Rhythm taps: drag up / down = level, sideways = time; double-click = add or remove a tap; right-click = patterns"), {}, false, false };
        if (isRhythmPatterns (item))
            return { tr ("Load a tap pattern (LYNX SHARE's own), or go back to even spacing"), {}, false, false };
        if (isWaveShaperGraph (item)) // round 165
            return { wsHint (item, p), {}, false, true };
        if (isMaximusCurve (item)) // round 168x
            return { mxHint (item, p), {}, false, true };
        if (isPhilterCurve (item)) // round 173d3
            return { lpHint (item, p), {}, false, true };
        if (isDistrBar (item)) // round 190zz-A
            return { dmHint (item, p), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "pitchport") // round 190ez
            return { tr ("MIDI input port number: drag up / down (\"...\" = none). The MIDI Out channels on this port play Pitcher's MIDI mode and Harmonize"), {}, false, false };
        if (item.type == Item::display && juce::String (item.display) == "equosend") // round 173d3: FL's hint
            return { tr ("Send track number"), current() != nullptr && current()->sendTracks[0] > 0 ? insertName (current()->sendTracks[0]) : juce::String ("---"), false, false };
        if (isGbAny (item) || (kind == EffectKind::grossBeat && isGbItem (item, "gbjog"))) // round 168m (190oa: the dial, automatable)
            return { gbHint (item, p), isGbItem (item, "gbjog") && gbScratching ? gbScratchText() : juce::String(), isGbItem (item, "gbjog"),
                     ! isGbItem (item, "gbjog") };
        if (item.type == Item::display)
            return { tr ("Drag a handle (frequency and gain); mouse wheel = Q; right-click = type and key; double-click = 0 dB; Alt+click = reset; Ctrl = fine; Shift+click = solo while held (drag up / down: width)")
                         + "  " + tr ("Outside the bands: drag up or down = the main level (Alt+click: reset)"), // (round 190kn, DP-20)
                     {}, false, true };
        if (hasStyle (item, plugui::pageTabs))
            return { tr ("Page: switch the controls shown"), {}, false, false };
        if (isMixItem (item) && captionArea (item).contains (p))
            return { tr ("MIX label: click to keep the Mix while presets change (mix lock)"), pluginheader::isMixLocked (kind) ? tr ("locked") : tr ("unlocked"), false, false };
        const auto spec = specFor (item);
        if (const auto* fx = current(); fx != nullptr && plugui::isIdle (kind, item, fx->params)) // round 170c
            return { juce::String (spec.name) + ": " + tr ("no effect with the current mode (another engine is in use)"), spec.text (valueOf (paramOf (item))), false, false };
        if (item.type == Item::stepper && item.steps > 0 && item.steps <= 64) // round 170c (issue #14)
            return { juce::String (spec.name) + ": " + tr ("arrows step, click for the list, drag or mouse wheel to change"), spec.text (valueOf (paramOf (item))), false, false };
        return ui::valueHint (spec, valueOf (paramOf (item)));
    }

    // --- presets ---------------------------------------------------------------------------------------

    juce::Array<juce::File> presetFiles() const
    {
        juce::Array<juce::File> all;
        const auto roots = findFlStudioRoots();
        if (roots.data.empty() || layout == &plugui::soundgoodizerLayout()) // Soundgoodizer: its presets A–D are on the page
            return all;
        // FL's list and order (round 167o, FLEngine 0x12b6c70 / 0x662a40): FL's folder and the user's merged, a
        // folder's own presets before its subfolders, numbers as numbers
        for (const auto& plugin : flPluginsForEffect (kind))
            for (const auto& p : presetcycle::listPresets (presetcycle::pluginPresetFolders (roots, false, plugin)))
                all.add (juce::File (lynx::utf8text::toJuce (p.path)));
        return all;
    }

    void loadPreset (const juce::File& f)
    {
        juce::MemoryBlock data;
        if (! f.loadFileAsData (data))
            return;
        const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
        auto fx = effectFromFlPreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize()), engine.getSong().bpm, natives::flDataReader (flStudioAccess()));
        if (! fx || fx->kind != kind)
            return;
        presetName = f.getFileNameWithoutExtension();
        presetIsOwn = false;
        if (usesBar())
        {
            bar.beginGesture();
            bar.willEdit();
        }
        fx->presetName = presetName.toStdString(); // (round 190tn: every native keeps its preset's name, saved with the project)
        // round 190ih: FL's Presets › Hybridize: a random half of the published settings come from the preset
        const auto hybrid = presetmix::hybridizeMode() && current() != nullptr;
        const auto published = (int) effectInfo (kind).params.size();
        const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt();
        editSlot ([fx = *fx, hybrid, published, seed] (EffectSlot& target) { // (round 191ad: a Patcher node's too)
            const auto enabled = target.enabled;
            const auto mix = target.mix;
            const auto before = target.params;
            target = fx;
            target.enabled = enabled;
            target.mix = mix;
            if (hybrid)
                target.params = presetmix::hybridize (before, fx.params, published, seed);
        });
        repaint();
    }

    // round 190ih (PLAN R8 part, owner decision PL4): FL's Presets › Randomize — random values for the published
    // parameters, one undo step
    void randomizeParams()
    {
        if (current() == nullptr)
            return;
        presetName = {};
        if (usesBar())
        {
            bar.beginGesture();
            bar.willEdit();
        }
        const auto published = (int) effectInfo (kind).params.size();
        const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt();
        editSlot ([published, seed] (EffectSlot& target) {
            presetmix::randomize (target.params, published, seed);
            target.presetName.clear();
        });
        repaint();
    }

    void stepPreset (int delta)
    {
        const auto files = presetFiles();
        if (files.isEmpty())
            return;
        auto at = -1;
        for (int i = 0; i < files.size(); ++i)
            if (files[i].getFileNameWithoutExtension() == presetName)
                at = i;
        at = presetcycle::step (at, delta, files.size());
        loadPreset (files[at]);
        ui::postHint ({ presetName, juce::String (presetcycle::positionText (at, files.size())) }, 2500); // FL's "n / N"
    }

    // FL's factory presets of this plugin, in folders (the header's preset menu)
    void addFlPresets (juce::PopupMenu& presets)
    {
        const auto files = presetFiles();
        std::map<juce::String, juce::PopupMenu> folders;
        for (const auto& f : files)
            folders[f.getParentDirectory().getFileName()].addItem (f.getFileNameWithoutExtension(), true, f.getFileNameWithoutExtension() == presetName,
                                                                   [this, f] {
                                                                       engine.nameNextStep (undonames::Action::presetSelect); // (FL: "select preset")
                                                                       loadPreset (f);
                                                                   });
        if (folders.size() == 1)
            presets = folders.begin()->second;
        else
            for (auto& [name, menu] : folders)
                presets.addSubMenu (name, menu);
    }

    // --- round 190tn (issue #363): the preset box of the editors without the preset bar (the effects whose settings live in
    // their state: Maximus, EQUO, Love Philter, Delay Bank, Multiband Delay, Convolver, Vocodex): one list as FL's wrapper,
    // FL's presets first (when FL Studio is installed), then LYNX's own bank; ◀ ▶ run through it and wrap

    // FL's wrapper list ends with Randomize and Hybridize (live check 12-01; the ▸ menu's Presets submenu has them too)
    // FL's presets for the preset bar (round 168r: ◀ ▶ also run through FL's presets beside LYNX's bank; round 190tn: an FL
    // native's run through FL's first)
    pluginheader::PresetBar::FlPresets barFlPresets()
    {
        const auto flFiles = presetFiles();
        return {
            [this] (juce::PopupMenu& m) { addFlPresets (m); }, [this] (int delta) { stepPreset (delta); }, [this] { return presetName; },
            [flFiles] { return flFiles.size(); },
            [this, flFiles] {
                const auto* fx = current();
                for (int i = 0; i < flFiles.size(); ++i)
                    if (flFiles[i].getFileNameWithoutExtension() == presetName && fx != nullptr && fx->presetName == presetName.toStdString())
                        return i;
                return -1;
            },
            [this, flFiles] (int i) {
                if (i >= 0 && i < flFiles.size())
                {
                    loadPreset (flFiles[i]);
                    if (! bar.flNative()) // (an FL native's bar shows the position in the whole list: round 190tn)
                        ui::postHint ({ presetName, juce::String (presetcycle::positionText (i, flFiles.size())) }, 2500);
                }
            },
            [this] (juce::PopupMenu& m) { addWrapperActions (m); } };
    }

    void addWrapperActions (juce::PopupMenu& m)
    {
        m.addItem (tr ("Randomize"), [this] { randomizeParams(); });
        m.addItem (tr ("Hybridize"), true, presetmix::hybridizeMode(), [] { presetmix::hybridizeMode() = ! presetmix::hybridizeMode(); });
    }

    void loadOwnPreset (int index)
    {
        const auto& bank = presets::factory (kind);
        const auto* fx = current();
        if (fx == nullptr || index < 0 || index >= (int) bank.size())
            return;
        const auto& preset = bank[(std::size_t) index];
        const auto params = presets::apply (kind, preset, engine.getSong().bpm, nullptr, &fx->params);
        presetName = utf8 (preset.name.c_str());
        presetIsOwn = true;
        editSlot ([params, state = preset.state, name = preset.name] (EffectSlot& target) {
            target.params = params;
            if (! state.empty())
                target.state = state;
            target.presetName = name;
        });
        repaint();
    }

    int presetCount() { return presetFiles().size() + (int) presets::factory (kind).size(); }

    void stepAllPresets (int delta)
    {
        const auto files = presetFiles();
        const auto& bank = presets::factory (kind);
        const auto count = files.size() + (int) bank.size();
        const auto* fx = current();
        if (count == 0 || fx == nullptr)
            return;
        const auto name = fx->presetName.empty() ? presetName : utf8 (fx->presetName.c_str());
        auto at = -1;
        for (int i = 0; i < files.size() && at < 0 && ! presetIsOwn; ++i)
            if (files[i].getFileNameWithoutExtension() == name)
                at = i;
        for (int i = 0; i < (int) bank.size() && at < 0; ++i)
            if (utf8 (bank[(std::size_t) i].name.c_str()) == name)
                at = files.size() + i;
        at = presetcycle::step (at, delta, count);
        engine.nameNextStep (undonames::Action::presetStep); // (FL: "next/previous preset")
        if (at < files.size())
            loadPreset (files[at]);
        else
            loadOwnPreset (at - files.size());
        ui::postHint ({ presetName, juce::String (presetcycle::positionText (at, count)) }, 2500); // FL's "<n> / <N>"
    }

    void showPresetList()
    {
        juce::PopupMenu menu;
        addFlPresets (menu);
        const auto& bank = presets::factory (kind);
        const auto* fx = current();
        if (! bank.empty())
        {
            if (menu.getNumItems() > 0)
                menu.addSectionHeader ("LYNX"); // (the brand: not translated)
            for (int i = 0; i < (int) bank.size(); ++i)
            {
                const auto& p = bank[(std::size_t) i];
                menu.addItem (utf8 (p.name.c_str()), true, presetIsOwn && fx != nullptr && fx->presetName == p.name, [this, i] {
                    engine.nameNextStep (undonames::Action::presetSelect); // (FL: "select preset")
                    loadOwnPreset (i);
                });
            }
        }
        if (menu.getNumItems() == 0)
            menu.addItem (tr ("No FL presets found for this plugin"), false, false, [] {});
        menu.addSeparator();
        addWrapperActions (menu);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (presetBox().toNearestInt())));
    }

public:
    // the list and ◀ ▶ for the checks (round 190tn, --round190tntest): the menu the preset box opens, a step, the box's text
    juce::PopupMenu presetMenuForCheck()
    {
        if (usesBar())
        {
            juce::PopupMenu m;
            bar.presetMenuForCheck (m, *this, barFlPresets());
            return m;
        }
        juce::PopupMenu menu;
        addFlPresets (menu);
        const auto& bank = presets::factory (kind);
        if (! bank.empty() && menu.getNumItems() > 0)
            menu.addSectionHeader ("LYNX");
        for (int i = 0; i < (int) bank.size(); ++i)
            menu.addItem (utf8 (bank[(std::size_t) i].name.c_str()), [this, i] {
                engine.nameNextStep (undonames::Action::presetSelect);
                loadOwnPreset (i);
            });
        menu.addSeparator();
        addWrapperActions (menu);
        return menu;
    }
    void stepPresetForCheck (int delta)
    {
        if (usesBar())
        {
            const auto fl = barFlPresets();
            bar.click (delta < 0 ? pluginheader::Part::prev : pluginheader::Part::next, *this, &fl);
        }
        else
            stepAllPresets (delta);
    }
    juce::String presetTextForCheck()
    {
        if (usesBar())
            return bar.presetLabel();
        const auto* fx = current();
        const auto shown = fx == nullptr || fx->presetName.empty() ? presetName : utf8 (fx->presetName.c_str());
        return shown.isNotEmpty() ? shown : bar.presetLabel();
    }

    void showOptionsMenu (bool presetsOnly)
    {
        juce::PopupMenu presets;
        const auto files = presetFiles();
        std::map<juce::String, juce::PopupMenu> folders;
        const auto roots = findFlStudioRoots();
        for (const auto& f : files)
        {
            const auto folder = f.getParentDirectory().getFileName();
            auto& menu = folders[folder];
            menu.addItem (f.getFileNameWithoutExtension(), true, f.getFileNameWithoutExtension() == presetName, [this, f] { loadPreset (f); });
        }
        if (folders.size() == 1)
            presets = folders.begin()->second;
        else
            for (auto& [name, menu] : folders)
                presets.addSubMenu (name, menu);

        if (presetsOnly)
        {
            if (presets.getNumItems() == 0)
                presets.addItem (tr ("No FL presets found for this plugin"), false, false, [] {});
            presets.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (presetBox().toNearestInt())));
            return;
        }

        juce::PopupMenu menu;
        // round 190ih: FL's Presets submenu also holds Randomize and Hybridize (FL manual, Plugin wrapper › Presets)
        if (presets.getNumItems() > 0)
            presets.addSeparator();
        presets.addItem (tr ("Randomize"), [this] { randomizeParams(); });
        presets.addItem (tr ("Hybridize"), true, presetmix::hybridizeMode(), [] { presetmix::hybridizeMode() = ! presetmix::hybridizeMode(); }); // (one mode with the hosted plugins' wrapper)
        menu.addSubMenu (tr ("Presets"), presets);
        if (showsSidechain()) // round 177b
        {
            juce::PopupMenu side;
            pluginheader::addSidechainPicker (side, engine, track, slot);
            menu.addSubMenu (kind == EffectKind::vocoder || kind == EffectKind::vocodex ? tr ("Modulator from") : tr ("Sidechain from"), side);
        }
        skin::addStyleMenu (menu, styleKey(), [safe = juce::Component::SafePointer<NativeEffectEditor> (this)] {
            if (safe != nullptr) safe->repaint();
        });
        menu.addItem (tr ("Reset to defaults"), [this] {
            const auto& info = effectInfo (kind);
            presetName = {};
            if (usesBar())
            {
                bar.beginGesture();
                bar.willEdit();
            }
            auto bytes = current() != nullptr ? current()->state.vec() : std::vector<std::uint8_t> {};
            if (stateBacked())
            {
                const auto& table = stateTable();
                for (int p = 0; p < (int) table.params.size(); ++p)
                    if (kind != EffectKind::distructor || p % distructor::stateControlsPerModule != 0) // (round 190zj: the modules stay)
                        bytes = table.with (bytes, p, table.params[(std::size_t) p].defaultValue);
            }
            editSlot ([info, bytes, state = stateBacked()] (EffectSlot& fx) { // (round 191ad: a Patcher node's too)
                for (std::size_t i = 0; i < info.params.size() && i < fx.params.size(); ++i)
                    fx.params[i] = info.params[i].defaultValue;
                fx.presetName.clear();
                if (state)
                    fx.state = bytes;
            });
        });
        // round 190in (FW-9): in a narrow window A→B is here too (its header slot is small)
        if (usesBar() && slots().compact)
            menu.addItem (bar.hintFor (pluginheader::Part::copy), [this] { bar.click (pluginheader::Part::copy, *this); });
        // switches that FL keeps out of the panel (in its own menus): on / off here
        if (! activeLayout().menuSwitches.empty())
        {
            menu.addSeparator();
            for (const auto* name : activeLayout().menuSwitches)
                if (const auto p = plugui::paramIndex (kind, name); p >= 0)
                {
                    const auto on = valueOf (p) >= 0.5f;
                    menu.addItem (utf8 (name), true, on, [this, p, on] { setValue (p, on ? 0.0f : 1.0f); });
                }
            menu.addSeparator();
        }
        const auto* fx = current();
        // (round 190ez: the MIDI input port of the effects that take notes left this menu, as FL 2026's wrapper menu
        // has none: Pitcher sets it in its own panel's bottom line, Gross Beat in its Options menu, live FL check 190ew)
        menu.addItem (tr ("Bypass"), true, fx != nullptr && ! fx->enabled, [this] {
            editSlot ([] (EffectSlot& target) { target.enabled = ! target.enabled; });
            if (! node.locate)
                ui::reportTweak (AutomationTarget { AutomationTargetKind::effectEnabled, track, slot, 0 });
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (menuButton().toNearestInt())));
    }

    // None, Port 0 … 31 (the plugin wrapper menu's list; a port set higher, e.g. by an FL project, is listed too)
    juce::PopupMenu midiPortMenu()
    {
        const auto* fx = current();
        const auto now = fx != nullptr ? effectMidiInPort (*fx) : -1;
        juce::PopupMenu ports;
        auto set = [this] (int port) { editSlot ([port] (EffectSlot& target) { setEffectMidiInPort (target, port); }); };
        ports.addItem (tr ("None"), true, now < 0, [set] { set (-1); });
        for (int port = 0; port < 32; ++port)
            ports.addItem (tr ("Port {0}", { juce::String (port) }), true, now == port, [set, port] { set (port); });
        if (now >= 32)
            ports.addItem (tr ("Port {0}", { juce::String (now) }), true, true, [] {});
        return ports;
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }

public:
    // round 190mf: --details190mfshot (Fruity Multiband's band meters with fixed levels; Fruity Limiter's KNEE held)
    bool multibandMetersForShot()
    {
        if (kind != EffectKind::fruityMultiband)
            return false;
        const float levels[3][3] { { 0.62f, 0.55f, 0.35f }, { 0.39f, 0.41f, 0.12f }, { 0.2f, 0.18f, 0.0f } };
        for (int b = 0; b < 3; ++b)
            for (int k = 0; k < 3; ++k)
            {
                mbShown[(std::size_t) b][(std::size_t) k] = levels[b][k];
                mbPeak[(std::size_t) b][(std::size_t) k] = juce::jmin (1.0f, levels[b][k] * 1.15f);
            }
        repaint();
        return true;
    }
    bool kneeHeldForShot (bool held)
    {
        dragItem = -1;
        const auto& items = activeLayout().items;
        for (std::size_t i = 0; held && i < items.size(); ++i)
            if (items[i].param != nullptr && std::strcmp (items[i].param, "Knee") == 0)
                dragItem = (int) i;
        repaint();
        return ! held || dragItem >= 0;
    }
    // round 166f: the analyser part of the timer, for off-screen pictures (--eq166fshot)
    bool isGrossBeat() const noexcept { return kind == EffectKind::grossBeat; } // (round 190ih diagnostics)
    void tickDisplaysForSnapshot()
    {
        if (kind == EffectKind::grossBeat) // round 190ih: the locator and slot states from the published meters
            gbLiveTick();
        // round 190jd: the scrolling Limiter display / Maximus Monitor as while playing (--parityshot with
        // LYNX_PARITYSHOT_DEMO=1; the idle pictures stay idle, as FL's originals)
        if (monitorShown && juce::SystemStats::getEnvironmentVariable ("LYNX_PARITYSHOT_DEMO", {}) == "1")
            if (auto* times = engine.getProcessTimes(); times != nullptr && levelKey() < times->levelWanted.size())
            {
                const auto in = times->slotLevels[levelKey() * 2].exchange (0.0f, std::memory_order_relaxed);
                const auto out = times->slotLevels[levelKey() * 2 + 1].exchange (0.0f, std::memory_order_relaxed);
                monitorStep (in, out, 1000.0 / 30.0, true);
                monitorPainted = monitor.pushed();
            }
        if (kind == EffectKind::parametricEq && ! node.locate)
            for (const auto& item : activeLayout().items)
                if (item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "eq") == 0)
                    eqAnalyser.update (engine, track, slot, true, eqGraph (rectOf (item)));
    }

private:
    void timerCallback() override
    {
        if (! isShowing()) // a hidden editor costs nothing (round 190zy-A: nor keeps its base picture)
        {
            if (LYNX_BASE_DIAG_ON() && ! (baseImage.isNull() && headerShot.isNull()))
                std::fprintf (stderr, "BASE_DIAG native kind %d: hidden, pictures released\n", (int) kind);
            releaseBasePicture();
            return;
        }
        if (artLayer != nullptr && ! artLayer->animating() && isMouseOver (true)) // round 190zp: the art moves under the pointer
            artLayer->kick();
        if (! node.locate && shownSlot.changed (engine.getAutomationDisplay(), track, slot)) // the controls follow their automation
            repaint();
        if (levelMeter && ! node.locate) // the dynamics curves' live trail (the wells themselves: levelFrame)
        {
            levelTrail[(std::size_t) levelTrailAt] = { levelDb[0], levelDb[1] };
            levelTrailAt = (levelTrailAt + 1) % (int) levelTrail.size();
        }
        if (kind == EffectKind::parametricEq && ! node.locate) // round 166f: the spectrum / heatmap of the EQ's output
            for (const auto& item : activeLayout().items)
                if (item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "eq") == 0)
                {
                    const auto graph = eqGraph (rectOf (item));
                    if (eqAnalyser.update (engine, track, slot, isMouseOver (true) || hasKeyboardFocus (true), graph))
                        repaint (graph.getSmallestIntegerContainer().expanded (2));
                }
        if (kind == EffectKind::grossBeat) // round 190ih: the playback locator and the playing / queued slots
            gbLiveTick();
        repaintMonitor(); // round 190jd: FL's scrolling Limiter display / Maximus Monitor (new columns only)
        if (kind == EffectKind::vocoder && ! node.locate) // round 190ld (DP-32): the bands move with the signal
            vocoderBandsTick();
        if (kind == EffectKind::fruityMultiband && ! node.locate) // round 190mf (DP-29): the band meters
            mbMetersTick();
        if (kind == EffectKind::distructor) // round 190zz-A: the peak meters (only the strips that move)
            dmMetersTick();
        if (! liveDisplays) return;
        learnScaleFromMidi();
        if (kind == EffectKind::hardwareInsert)
            hwPingTick();
        if (kind == EffectKind::transmitter) // the envelope view scrolls while columns arrive
        {
            const auto* view = transmitter::envelopeOf (runningEffect().get());
            const auto written = view != nullptr ? view->written.load (std::memory_order_relaxed) : 0u;
            if (written != envelopeSeen)
            {
                envelopeSeen = written;
                for (const auto& item : activeLayout().items)
                    if (item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "tssenvelope") == 0 && visible (item))
                        repaint (rectOf (item).getSmallestIntegerContainer());
            }
            return;
        }
        // an idle display (silent track: meters unchanged for longer than the longest history) is not redrawn
        float meters = 0.0f;
        for (int k = 0; k < 6; ++k) meters += liveMeter (k) * (float) (k + 1);
        quietFrames = std::abs (meters - lastMeters) > 1e-6f ? 0 : quietFrames + 1;
        lastMeters = meters;
        if (quietFrames > 300 && ! demoDisplays) return;
        bool history = false;
        for (const auto& item : activeLayout().items)
        {
            if (item.type == Item::display && item.display != nullptr && (std::strcmp (item.display, "pitchgraph") == 0 || std::strcmp (item.display, "pitchtrace") == 0
                                                                       || (std::strcmp (item.display, "pitchring") == 0 && ! pitchTraced())) && visible (item))
            {
                if (std::strcmp (item.display, "pitchring") == 0 || std::strcmp (item.display, "pitchtrace") == 0)
                {
                    // round 128: what is sung, for AUTO KEY (time per pitch class, fading over ~30 s)
                    for (auto& x : keyHistogram)
                        x *= 0.999;
                    if (const auto sungNote = liveMeter (0) * 127.0f; sungNote > 0.5f)
                        keyHistogram[(std::size_t) (((int) std::lround (sungNote) % 12 + 12) % 12)] += 1.0;
                    if (autoKeyFlash > 0)
                        --autoKeyFlash;
                    if (tuneSendFlash > 0 && --tuneSendFlash == 0) // round 150
                        repaint();
                }
                // LYNX Tune's pitch history (30 points a second)
                pitchHistory.push_back ({ liveMeter (0) * 127.0f, liveMeter (1) * 127.0f, (liveMeter (2) - 0.5f) * 4.0f });
                if (pitchHistory.size() > pitchHistoryLength)
                    pitchHistory.erase (pitchHistory.begin(), pitchHistory.begin() + (std::ptrdiff_t) (pitchHistory.size() - pitchHistoryLength));
                repaint (rectOf (item).getSmallestIntegerContainer());
            }
            if (item.type == Item::display && item.display != nullptr && (std::strcmp (item.display, "grmeter") == 0 || std::strcmp (item.display, "grleds") == 0 || std::strcmp (item.display, "vumeter") == 0 || std::strcmp (item.display, "iometer") == 0 || std::strcmp (item.display, "outmeter") == 0 || std::strcmp (item.display, "limitpill") == 0 || std::strcmp (item.display, "gcmeter") == 0 || std::strcmp (item.display, "pitchring") == 0 || std::strcmp (item.display, "diptychlines") == 0 || std::strcmp (item.display, "compander") == 0 || dynui::isLive (item.display)) && visible (item))
            {
                history = history || std::strcmp (item.display, "grhistory") == 0;
                repaint (rectOf (item).getSmallestIntegerContainer());
            }
        }
        if (history)
            dynHistory.push (liveMeter (0), liveMeter (2), liveMeter (3));
        for (const auto& item : activeLayout().items) // round 168r: the Peak Controller's outputs scroll
            if (item.type == Item::display && designui::isLive (item.display) && visible (item))
            {
                // round 190kl (issue #197): by the clock, not one column per timer call (calls are dropped while a
                // knob is dragged, which slowed the scrolling down); redrawn only when a column was added
                if (designHistory.advance (juce::Time::getMillisecondCounterHiRes(), { liveMeter (0), liveMeter (1), liveMeter (2) }) > 0)
                    repaint (rectOf (item).getSmallestIntegerContainer());
                break;
            }
    }

    designui::History designHistory; // round 168r: the Peak Controller's outputs (peakmeter)
    std::uint32_t envelopeSeen = 0; // the Transmitter's envelope columns already drawn
    AudioEngine& engine;
    int track, slot;
    NodeTarget node;
    EffectKind kind = EffectKind::eq;
    const plugui::Layout* layout = nullptr;
    int page = 0;
    int hoverItem = -1, hoverHeader = 0, dragItem = -1;
    float modDepthAnchor = 0.0f; // (round 190ox: an armed modulator's depth drag)
    juce::Colour accent { skin::colour::crimson }; // the plugin family's accent (ui/PluginSkin.h); the art's when Themed
    theme::LiveColour familyAccent { skin::colour::crimson }; // (issue #454, round 190wm: crimson follows a live accent change)
    std::unique_ptr<skin::ArtLayer> artLayer; // round 170j: the art's moving part
    skin::Animator anim;                            // hover fades (runs only while something moves)
    int quietFrames = 1000; // frames since the live meters last moved (the displays start at rest)
    float lastMeters = 0.0f;
    bool liveDisplays = false;            // the layout has live meters / graphs (redrawn by the timer)
    // round 170c: the "meter" wells' live levels (dBFS: input, output), their holds and the slot's key
    bool levelMeter = false;
    std::array<float, 2> levelDb { -60.0f, -60.0f }, levelHoldDb { -60.0f, -60.0f };
    std::array<double, 2> levelHoldMs { 0.0, 0.0 };
    std::array<std::pair<float, float>, 45> levelTrail {};
    int levelTrailAt = 0;
    double levelFrameMs = 0.0;
    // round 170c: the level meter wells (input / output peaks, held 1 s, falling 24 dB/s); round 174e: at the display's
    // refresh (they were on the 30 Hz timer), only the wells
    bool levelFrame (double nowMs)
    {
        if (! levelMeter || node.locate)
            return false;
        auto* times = engine.getProcessTimes();
        if (times == nullptr || levelKey() >= times->levelWanted.size())
            return false;
        const auto elapsed = levelFrameMs > 0.0 ? juce::jlimit (0.0, 250.0, nowMs - levelFrameMs) : 1000.0 / 30.0;
        levelFrameMs = nowMs;
        const auto fall = (float) (24.0 * elapsed / 1000.0);
        bool moved = false;
        std::array<float, 2> peaks {};
        for (int k = 0; k < 2; ++k)
        {
            const auto peak = times->slotLevels[levelKey() * 2 + (std::size_t) k].exchange (0.0f, std::memory_order_relaxed);
            peaks[(std::size_t) k] = peak;
            const auto db = juce::jlimit (-60.0f, 6.0f, juce::Decibels::gainToDecibels (peak, -100.0f));
            auto& shown = levelDb[(std::size_t) k];
            auto& hold = levelHoldDb[(std::size_t) k];
            const auto before = shown, holdBefore = hold;
            shown = db >= shown ? db : juce::jmax (db, shown - fall);
            if (db >= hold)
            {
                hold = db;
                levelHoldMs[(std::size_t) k] = 1000.0;
            }
            else if ((levelHoldMs[(std::size_t) k] -= elapsed) < 0.0)
                hold = juce::jmax (shown, hold - fall);
            moved = moved || std::abs (shown - before) > 0.01f || std::abs (hold - holdBefore) > 0.01f;
        }
        if (monitorShown) // round 190jd: the scrolling display takes the peaks; it moves only while playing and shown
        {
            // round 190oa (DP-27, capture 190oa C2): Maximus' Monitor shows the selected band (LOW / MID / HIGH / MASTER)
            const auto band = juce::jlimit (0, 3, page);
            const auto in = kind == EffectKind::maximus ? liveMeter (2 * band) : peaks[0], out = kind == EffectKind::maximus ? liveMeter (2 * band + 1) : peaks[1];
            monitorStep (in, out, kind == EffectKind::transientProcessor ? elapsed * tpSpeedFactor()
                                  : kind == EffectKind::fruityMultiband    ? elapsed * mbSpeedFactor() // (round 190mk, DP-30)
                                  : kind == EffectKind::fruityLimiter      ? elapsed * speedFactor (limSpeed) // (round 190oa, DP-25)
                                  : kind == EffectKind::maximus            ? elapsed * speedFactor (maxSpeed) // (round 190oa, DP-27)
                                                                           : elapsed,
                         engine.getTransport().playing.load (std::memory_order_relaxed) && isShowing());
        }
        if (moved)
            for (const auto& item : activeLayout().items)
                if (item.type == Item::display && item.display != nullptr && levelDisplay (item.display) && ! monitorDisplay (item.display) && visible (item))
                    repaint (rectOf (item).getSmallestIntegerContainer().expanded (2));
        return moved;
    }

    // Round 190jd (owner: add, never remove): Fruity Limiter's display shows FL's scrolling analysis graph by default and
    // LYNX's transfer curve (grid, curve, level trail) as a second view, picked with a two-part switch in the display's
    // top-right corner ("GRAPH | CURVE") and kept per slot (EffectSlot::displayView, saved in .lynx).
    bool limiterViewItem (const LayoutItem& item) const
    {
        return kind == EffectKind::fruityLimiter && item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "limiter") == 0;
    }
    juce::Rectangle<float> limiterViewSwitch (const LayoutItem& item) const
    {
        const auto s = scale();
        const auto inner = rectOf (item).reduced (6.0f * s);
        return { inner.getRight() - 92.0f * s, inner.getY() + 3.0f * s, 89.0f * s, 14.0f * s };
    }
    // 0 = the GRAPH half, 1 = the CURVE half, -1 = outside the switch
    int limiterViewPartAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto r = limiterViewSwitch (item);
        if (! r.contains (p))
            return -1;
        return p.x < r.getCentreX() ? 0 : 1;
    }
    void setLimiterView (int view)
    {
        const auto* fx = current();
        if (fx == nullptr || fx->displayView == (std::uint8_t) view)
            return;
        editSlot ([v = (std::uint8_t) view] (EffectSlot& target) { target.displayView = v; });
        repaint();
    }
    // --- Fruity Multiband Compressor's peak display (round 190mk, DP-30; capture 190mf A3 films/mbc, fl-mbc-playing.png) ---
    // FL's manual: SPEED "Controls the scroll rate of the peak/filter cutoff display"; at 0 "the peak display will be turned
    // off and only the filter cutoff graph will be displayed"; touching a crossover knob "the display will change to show
    // the cutoff graph". Captured: the history scrolls LEFT while the song plays, ~51 px/s at the default SPEED (the
    // slider about halfway), a pink-red fill (249,48,96) with a violet peak edge (240,128,255) on (85,91,94) with a
    // (63,70,73) grid. Here: the fill = the output's peak, the violet part = the input above it (what the bands took off),
    // linear amplitude (FL's peaks of a mastered song reach ~90 % of the height). The slider is kept per slot in
    // EffectSlot::displayView (0 = FL's default, else 1 + the slider x 254; editor only, the audio never reads it); the
    // slot's levels are measured only while the editor shows (levelWanted), as the Limiter's display.
    static constexpr float mbDefaultSpeed = 0.5f;
    static constexpr double mbPixelsPerSecondAtFull = 102.0; // (51 px/s at the default, as captured)
    bool mbSpeedDragging = false;
    float mbSpeedLive = -1.0f; // the slider while it is dragged (written to the slot on release: one change)
    float mbSpeed() const
    {
        if (mbSpeedLive >= 0.0f)
            return mbSpeedLive;
        const auto* fx = current();
        return fx == nullptr || fx->displayView == 0 ? mbDefaultSpeed : (float) (fx->displayView - 1) / 254.0f;
    }
    double mbSpeedFactor() const { return mbSpeed() * mbPixelsPerSecondAtFull / dynhistory::flPixelsPerSecond; }
    bool mbCrossoverHeld() const
    {
        if (dragItem < 0 || dragItem >= (int) activeLayout().items.size() || activeLayout().items[(std::size_t) dragItem].param == nullptr)
            return false;
        return juce::String (activeLayout().items[(std::size_t) dragItem].param).endsWith ("crossover");
    }
    bool mbPeakDisplay() const { return kind == EffectKind::fruityMultiband && mbSpeed() > 0.0f && ! mbCrossoverHeld(); }
    void paintMbHistory (juce::Graphics& g, juce::Rectangle<float> area, bool enabled) const
    {
        const auto dim = [enabled] (juce::Colour c) { return enabled ? c : c.withMultipliedAlpha (0.35f); };
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.getSmallestIntegerContainer());
        g.setColour (dim (juce::Colour (85, 91, 94)));
        g.fillRect (area);
        g.setColour (dim (juce::Colour (63, 70, 73)));
        for (int i = 1; i < 12; ++i)
            g.fillRect (std::round (area.getX() + area.getWidth() * (float) i / 12.0f), area.getY(), 1.0f, area.getHeight());
        for (int i = 1; i < 6; ++i)
            g.fillRect (area.getX(), std::round (area.getY() + area.getHeight() * (float) i / 6.0f), area.getWidth(), 1.0f);
        const auto n = monitor.size();
        if (n == 0)
            return;
        const auto colW = juce::jmax (0.5f, scale());
        const auto yOf = [&] (float level) { return area.getBottom() - area.getHeight() * juce::jlimit (0.0f, 1.0f, level); };
        juce::RectangleList<float> fills, edges;
        const auto columns = juce::jmin (n, (int) std::ceil (area.getWidth() / colW));
        for (int a = 0; a < columns; ++a)
        {
            const auto& c = monitor.at (a);
            const auto x1 = area.getRight() - (float) a * colW, x0 = juce::jmax (area.getX(), x1 - colW);
            const auto top = juce::jmax (c.in, c.out);
            if (top <= 1.0e-4f)
                continue;
            const auto yOut = yOf (juce::jmin (c.out, top)), yIn = yOf (top);
            fills.addWithoutMerging ({ x0, yOut, x1 - x0, area.getBottom() - yOut });
            if (yIn < yOut - 0.25f)
                edges.addWithoutMerging ({ x0, yIn, x1 - x0, yOut - yIn });
        }
        g.setColour (dim (juce::Colour (249, 48, 96)));
        g.fillRectList (fills);
        g.setColour (dim (juce::Colour (240, 128, 255)));
        g.fillRectList (edges);
    }
    // FL: "SPEED" at the left, the slider's groove and a small grey thumb to its right
    juce::Rectangle<float> mbSpeedGroove (juce::Rectangle<float> r) const { return r.withTrimmedLeft (54.0f * scale()).reduced (4.0f * scale(), 0.0f); }
    void paintMbSpeed (juce::Graphics& g, juce::Rectangle<float> r, bool enabled) const
    {
        const auto s = scale();
        g.setColour ((enabled ? theme::colour::textSecondary : theme::colour::textDisabled));
        g.setFont (theme::font (juce::jmax (7.0f, 9.0f * s)));
        g.drawText (tr ("Speed").toUpperCase(), r.withWidth (54.0f * s).toNearestInt(), juce::Justification::centredRight, false);
        const auto groove = mbSpeedGroove (r);
        g.setColour (juce::Colour (0xff1c1f22));
        g.fillRect (groove.withSizeKeepingCentre (groove.getWidth(), juce::jmax (2.0f, 2.0f * s)));
        const auto x = groove.getX() + groove.getWidth() * mbSpeed();
        g.setColour (juce::Colour (0xffb5bcc0).withMultipliedAlpha (enabled ? 1.0f : 0.5f));
        g.fillRect (juce::Rectangle<float> (7.0f * s, juce::jmin (r.getHeight(), 10.0f * s)).withCentre ({ x, r.getCentreY() }));
    }
    bool mbSpeedItem (const LayoutItem& item) const
    {
        return kind == EffectKind::fruityMultiband && item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "mbspeed") == 0;
    }
    void mbSetSpeedAt (const LayoutItem& item, float x)
    {
        const auto groove = mbSpeedGroove (rectOf (item));
        mbSpeedLive = juce::jlimit (0.0f, 1.0f, (x - groove.getX()) / juce::jmax (1.0f, groove.getWidth()));
        repaint();
    }
    void mbCommitSpeed()
    {
        if (mbSpeedLive < 0.0f)
            return;
        const auto v = (std::uint8_t) (1 + juce::roundToInt (mbSpeedLive * 254.0f));
        mbSpeedLive = -1.0f;
        if (const auto* fx = current(); fx != nullptr && fx->displayView != v)
            editSlot ([v] (EffectSlot& target) { target.displayView = v; });
        repaint();
    }
public:
    // (--details190mkshot: the peak display with a fixed history, and the slider at `speed`)
    bool multibandHistoryForShot (float speed)
    {
        if (kind != EffectKind::fruityMultiband)
            return false;
        mbSpeedLive = speed;
        monitor.clear();
        for (int i = 0; i < 260; ++i)
        {
            const auto beat = std::fmod ((float) i, 26.0f) / 26.0f;
            const auto in = juce::jlimit (0.0f, 1.0f, 0.28f + 0.6f * std::exp (-beat * 7.0f) + 0.06f * std::sin ((float) i * 0.9f));
            monitor.feed (in, in > 0.55f ? 0.55f + (in - 0.55f) * 0.35f : in);
            monitor.advance (dynhistory::columnMs);
        }
        repaint();
        return mbPeakDisplay();
    }
private:
    // --- Fruity Multiband Compressor's band meters (round 190mf, DP-29; capture 190mf A3 fl-mbc-band-meters.png) -------
    // Each band panel ends with FL's meters: "IN", two 4 px green bars (the band's left / right level after its
    // crossover), and "C", one 4 px red bar growing up from the bottom (the compressor's gain reduction), with short
    // amber peak ticks. The engine measures them only while this editor shows (ProcessTimes::metersWanted).
    std::array<std::array<float, 3>, 3> mbShown {}, mbPeak {};
    int mbBandOf (const LayoutItem& item) const
    {
        if (kind != EffectKind::fruityMultiband || item.type != Item::display || item.display == nullptr || std::strcmp (item.display, "meter") != 0 || item.x < 280.0f)
            return -1;
        return juce::jlimit (0, 2, (int) std::lround ((item.x - 427.0f) / 172.0f));
    }
    void mbMetersTick()
    {
        for (const auto& item : activeLayout().items)
            if (const auto band = mbBandOf (item); band >= 0)
            {
                auto& shown = mbShown[(std::size_t) band];
                auto& peak = mbPeak[(std::size_t) band];
                const auto before = shown;
                for (int k = 0; k < 3; ++k)
                {
                    auto v = liveMeter (band * 3 + k);
                    if (k == 2)
                        v = juce::jlimit (0.0f, 1.0f, 1.0f - v); // (the reduction)
                    v = juce::jlimit (0.0f, 1.0f, v);
                    // FL-like ballistics: up at once, down ~ -1/8 of the height per 30 Hz tick; the peak ticks fall slower
                    shown[(std::size_t) k] = v >= shown[(std::size_t) k] ? v : juce::jmax (v, shown[(std::size_t) k] - 0.06f);
                    peak[(std::size_t) k] = v >= peak[(std::size_t) k] ? v : juce::jmax (v, peak[(std::size_t) k] - 0.01f);
                }
                if (std::abs (before[0] - shown[0]) + std::abs (before[1] - shown[1]) + std::abs (before[2] - shown[2]) > 1.0e-3f || peak != before)
                    repaint (rectOf (item).getSmallestIntegerContainer().expanded (1));
            }
    }
    void paintMbBandMeter (juce::Graphics& g, juce::Rectangle<float> r, int band, bool enabled) const
    {
        const auto s = scale();
        const auto u = juce::jmax (1.0f, s);
        g.setColour (juce::Colour (29, 38, 43));
        g.fillRect (r);
        const auto label = r.removeFromBottom (11.0f * s);
        const auto wells = r.reduced (2.0f * s, 2.0f * s);
        const auto inWell = wells.withWidth (10.0f * s), cWell = wells.withLeft (wells.getRight() - 6.0f * s);
        g.setColour (juce::Colour (59, 67, 73));
        g.fillRect (inWell);
        g.fillRect (cWell);
        const auto& v = mbShown[(std::size_t) band];
        const auto& pk = mbPeak[(std::size_t) band];
        const auto alpha = enabled ? 1.0f : 0.4f;
        const auto to01 = [] (float level) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level, -60.0f) + 60.0f) / 66.0f); };
        for (int c = 0; c < 2; ++c) // IN: left / right
        {
            const auto bar = juce::Rectangle<float> (inWell.getX() + (1.0f + 4.5f * (float) c) * s, inWell.getY(), 4.0f * s, inWell.getHeight());
            const auto h = to01 (v[(std::size_t) c]) * bar.getHeight();
            g.setColour (juce::Colour (177, 220, 74).withMultipliedAlpha (alpha));
            g.fillRect (bar.withTop (bar.getBottom() - h));
            if (pk[(std::size_t) c] > 1.0e-4f)
            {
                g.setColour (juce::Colour (255, 186, 60).withMultipliedAlpha (alpha));
                g.fillRect (bar.withHeight (u).withY (bar.getBottom() - to01 (pk[(std::size_t) c]) * bar.getHeight()));
            }
        }
        { // C: the reduction (linear), from the bottom
            const auto bar = cWell.reduced (1.0f * s, 0.0f);
            g.setColour (juce::Colour (158, 51, 33).withMultipliedAlpha (alpha));
            g.fillRect (bar.withTop (bar.getBottom() - v[2] * bar.getHeight()));
            if (pk[2] > 1.0e-4f)
            {
                g.setColour (juce::Colour (255, 186, 60).withMultipliedAlpha (alpha));
                g.fillRect (bar.withHeight (u).withY (bar.getBottom() - pk[2] * bar.getHeight()));
            }
        }
        g.setColour (theme::colour::textSecondary.withMultipliedAlpha (alpha));
        g.setFont (theme::font (juce::jmax (6.5f, 7.5f * s)));
        g.drawText ("IN", label.withWidth (inWell.getRight() - label.getX() + 2.0f * s), juce::Justification::centred, false);
        g.drawText ("C", label.withLeft (cWell.getX() - 2.0f * s), juce::Justification::centred, false);
    }

    void paintLimiterViewSwitch (juce::Graphics& g, const LayoutItem& item, const EffectSlot& fx) const
    {
        const auto s = scale();
        const auto r = limiterViewSwitch (item);
        const auto f = theme::font (juce::jmax (7.0f, 8.5f * s), true);
        g.setFont (f);
        for (int part = 0; part < 2; ++part)
        {
            const auto half = part == 0 ? r.withWidth (r.getWidth() * 0.5f) : r.withTrimmedLeft (r.getWidth() * 0.5f);
            const auto on = (int) fx.displayView == part;
            g.setColour (on ? accent.withAlpha (fx.enabled ? 0.85f : 0.4f) : theme::colour::bg0.withAlpha (0.55f));
            g.fillRect (half.reduced (0.5f * s, 0.0f));
            g.setColour (on ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.drawText (part == 0 ? tr ("GRAPH") : tr ("CURVE"), half.toNearestInt(), juce::Justification::centred, false);
        }
        g.setColour (theme::colour::borderStrong.withAlpha (0.8f));
        g.drawRect (r, juce::jmax (1.0f, std::floor (s)));
    }

    // FL's scrolling dynamics displays (round 190jd, live check 190iw Q7; core/DynamicsHistory.h): Fruity Limiter's
    // analysis display and Maximus' Monitor graph. Fed at the levels' frame rate; repainted by the 30 Hz timer.
    bool monitorShown = false;
    dynhistory::History monitor;
    long long monitorPainted = 0;
    bool monitorDisplay (const char* id) const
    {
        return id != nullptr && ((kind == EffectKind::fruityLimiter && std::strcmp (id, "limiter") == 0) || std::strcmp (id, "maxbands") == 0
                                 || tpTraceDisplay (id) || (kind == EffectKind::fruityMultiband && std::strcmp (id, "multiband") == 0));
    }
    // round 190lx (DP-31): Transient Processor's lower trace (FL manual "Visualization Controls")
    bool tpTraceDisplay (const char* id) const { return kind == EffectKind::transientProcessor && id != nullptr && std::strcmp (id, "envelope") == 0; }
    bool tpTraceItem (const LayoutItem& item) const { return item.type == Item::display && tpTraceDisplay (item.display); }
    bool monitorPaused = false; // round 190ld (DP-25): the Limiter's graph paused by a click (round 190oa: Maximus' Monitor too)
    // round 190oa (DP-24 / DP-25, capture 190oa C1): FL's toolbar at the left of the Limiter's graph — Options ▾, "Show input
    // peaks", "Show analysis & gain envelopes", "Show level markers", then the "Scrolling speed" slider (up = faster)
    bool limShowIn = true, limShowEnv = true, limShowMarkers = true, limSpeedDragging = false;
    float limSpeed = 0.5f;
    // round 190oa (DP-27, capture 190oa C2): Maximus' "Monitor scrolling speed" (left slow, right fast)
    float maxSpeed = 0.5f;
    bool maxSpeedDragging = false;
    static double speedFactor (float v) { return std::pow (4.0, ((double) v - 0.5) * 2.0); } // (0.5 = the default speed)
    juce::Rectangle<float> limGraph (const LayoutItem& item) const { return rectOf (item).reduced (6.0f * scale()).withTrimmedLeft (18.0f * scale()); }
    juce::Rectangle<float> limPanel (const LayoutItem& item) const
    {
        const auto inner = rectOf (item).reduced (6.0f * scale());
        return inner.withWidth (16.0f * scale());
    }
    juce::Rectangle<float> limPart (const LayoutItem& item, int i) const // 0 options, 1 input, 2 envelopes, 3 markers
    {
        const auto p = limPanel (item);
        const auto s = scale();
        return { p.getX(), p.getY() + (2.0f + 14.0f * (float) i) * s, p.getWidth(), 12.0f * s };
    }
    juce::Rectangle<float> limSlider (const LayoutItem& item) const
    {
        const auto p = limPanel (item);
        return p.withTrimmedTop (62.0f * scale()).reduced (3.0f * scale(), 4.0f * scale());
    }
    int limPartAt (const LayoutItem& item, juce::Point<float> p) const // 0..3 the parts, 4 the slider, -1 none
    {
        for (int i = 0; i < 4; ++i)
            if (limPart (item, i).contains (p))
                return i;
        return limSlider (item).expanded (2.0f * scale()).contains (p) ? 4 : -1;
    }
    void limSetSpeedAt (const LayoutItem& item, float y)
    {
        const auto t = limSlider (item);
        limSpeed = juce::jlimit (0.0f, 1.0f, (t.getBottom() - y) / juce::jmax (1.0f, t.getHeight()));
        repaint (rectOf (item).getSmallestIntegerContainer());
    }
    void limOptionsMenu (const LayoutItem& item)
    {
        juce::PopupMenu m;
        m.addItem (tr ("Show input peaks"), true, limShowIn, [this] { limShowIn = ! limShowIn; repaint(); });
        m.addItem (tr ("Show analysis & gain envelopes"), true, limShowEnv, [this] { limShowEnv = ! limShowEnv; repaint(); });
        m.addItem (tr ("Show level markers"), true, limShowMarkers, [this] { limShowMarkers = ! limShowMarkers; repaint(); });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (limPart (item, 0).getSmallestIntegerContainer())));
    }
    void paintLimiterTools (juce::Graphics& g, const LayoutItem& item, bool enabled) const
    {
        const auto s = scale();
        const auto dim = [enabled] (juce::Colour c, bool on) { return c.withMultipliedAlpha ((enabled ? 1.0f : 0.5f) * (on ? 1.0f : 0.35f)); };
        g.setColour (juce::Colour (0xff1c2124));
        g.fillRect (limPanel (item));
        const auto c0 = limPart (item, 0).getCentre(), c1 = limPart (item, 1).getCentre(), c2 = limPart (item, 2).getCentre(), c3 = limPart (item, 3).getCentre();
        juce::Path tri;
        tri.addTriangle (c0.x - 3.5f * s, c0.y - 2.0f * s, c0.x + 3.5f * s, c0.y - 2.0f * s, c0.x, c0.y + 2.5f * s);
        g.setColour (dim (theme::colour::textSecondary, true));
        g.fillPath (tri);
        g.setColour (dim (juce::Colour (0xff836bb2), limShowIn)); // input peaks: a purple bar
        g.fillRect (juce::Rectangle<float> (2.0f * s, 9.0f * s).withCentre (c1));
        g.setColour (dim (juce::Colour (0xff6fbf3a), limShowEnv)); // analysis (green ring) and gain (white slash) envelopes
        g.drawEllipse (juce::Rectangle<float> (6.0f * s, 6.0f * s).withCentre (c2.translated (-2.0f * s, 0.0f)), 1.3f * s);
        g.setColour (dim (juce::Colours::white, limShowEnv));
        g.drawLine (c2.x + 0.5f * s, c2.y + 3.0f * s, c2.x + 4.5f * s, c2.y - 3.0f * s, 1.3f * s);
        g.setColour (dim (limShowMarkers ? juce::Colour (0xff836bb2) : theme::colour::textSecondary, true)); // level markers: "="
        g.fillRect (juce::Rectangle<float> (8.0f * s, 1.5f * s).withCentre (c3.translated (0.0f, -2.0f * s)));
        g.fillRect (juce::Rectangle<float> (8.0f * s, 1.5f * s).withCentre (c3.translated (0.0f, 2.0f * s)));
        const auto t = limSlider (item);
        g.setColour (juce::Colour (0xff4a5258));
        g.fillRect (juce::Rectangle<float> (1.0f * s, t.getHeight()).withCentre (t.getCentre()));
        g.setColour (juce::Colour (0xffb5bcc0));
        g.fillRect (juce::Rectangle<float> (t.getWidth(), 4.0f * s).withCentre ({ t.getCentreX(), t.getBottom() - limSpeed * t.getHeight() }));
    }
    // FL's "II PAUSE" caption (capture 190oa C1 / C2: white, top-right of the paused display)
    void paintPauseCaption (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        g.setColour (juce::Colours::white);
        g.setFont (theme::font (juce::jmax (8.0f, 10.0f * scale()), true));
        g.drawText ("II " + tr ("PAUSE"), area.reduced (6.0f * scale(), 4.0f * scale()).toNearestInt(), juce::Justification::topRight, false);
    }
    bool limiterGraphShown() const
    {
        const auto* fx = current();
        return kind == EffectKind::fruityLimiter && fx != nullptr && fx->displayView == 0;
    }
    void monitorStep (float inPeak, float outPeak, double elapsedMs, bool playing)
    {
        if (monitorPaused)
            return;
        monitor.feed (inPeak, outPeak);
        if (playing)
            monitor.advance (elapsedMs);
    }
    void repaintMonitor()
    {
        if (! monitorShown || monitor.pushed() == monitorPainted)
            return;
        monitorPainted = monitor.pushed();
        for (const auto& item : activeLayout().items)
            if (item.type == Item::display && monitorDisplay (item.display) && visible (item))
                repaint (rectOf (item).getSmallestIntegerContainer());
    }
    // the history over `area`: newest column at the right edge, one column per pixel at 100 %; the input as a light fill,
    // its part above the output in purple, the gain (output / input) as a line on the same axis (1 = the 0 dB line)
    void paintMonitor (juce::Graphics& g, juce::Rectangle<float> area, bool maximusLook, bool enabled, bool showIn = true, bool showGain = true) const
    {
        const auto n = monitor.size();
        if (n == 0)
            return;
        const auto colW = juce::jmax (0.5f, scale());
        const auto dim = [enabled] (juce::Colour c) { return enabled ? c : c.withMultipliedAlpha (0.35f); };
        const auto yOf = [&] (float level) { return area.getBottom() - area.getHeight() * dynhistory::axis (level); };
        juce::RectangleList<float> fills, purples;
        juce::Path gain;
        bool started = false;
        const auto columns = juce::jmin (n, (int) std::ceil (area.getWidth() / colW));
        for (int a = columns - 1; a >= 0; --a) // oldest first (the line runs left to right)
        {
            const auto& c = monitor.at (a);
            const auto x1 = area.getRight() - (float) a * colW, x0 = juce::jmax (area.getX(), x1 - colW);
            if (c.in > 1.0e-4f)
            {
                const auto yIn = yOf (c.in), yOut = yOf (juce::jmin (c.out, c.in));
                fills.addWithoutMerging ({ x0, yOut, x1 - x0, area.getBottom() - yOut });
                if (yIn < yOut - 0.25f)
                    purples.addWithoutMerging ({ x0, yIn, x1 - x0, yOut - yIn });
            }
            if (! c.started) // (FL's line starts with the first sound)
                continue;
            const auto gy = juce::jlimit (area.getY(), area.getBottom() - 1.0f, yOf (c.gain));
            if (! started)
                gain.startNewSubPath (x0, gy);
            else
                gain.lineTo (x0, gy);
            gain.lineTo (x1, gy);
            started = true;
        }
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.getSmallestIntegerContainer());
        // FL's colours, measured in the captures (Limiter / Maximus)
        g.setColour (dim (juce::Colour (maximusLook ? 0xffadbfb0 : 0xffd5ead7)));
        g.fillRectList (fills);
        g.setColour (dim (juce::Colour (maximusLook ? 0xff6e5d94 : 0xff836bb2)));
        if (showIn) // (round 190oa: FL's "Show input peaks")
            g.fillRectList (purples);
        if (started && showGain) // (round 190oa: FL's "Show analysis & gain envelopes")
        {
            g.setColour (dim (juce::Colour (maximusLook ? 0xffd6e3e6 : 0xffd5ffff)));
            g.strokePath (gain, juce::PathStrokeType (juce::jmax (1.0f, colW)));
        }
    }
    // Round 190lx (DP-31, FL manual Transient Processor "Visualization Controls"; capture 190lx A6 fl-tp-editor.png,
    // fl-tp-hover-controls.png, films/tpgraph): the lower trace scrolls right to left while the song plays (~83 px/s at
    // FL's default speed) on a (38,47,49) ground with faint quarter lines (42,53,55): the input peaks (green) and the output
    // peaks (purple, (83,75,110)) rise from the bottom, grey (117,124,110) where they overlap, and the transient processing
    // alone is a 2 px red (192,47,9) line about the middle (zero) line: above = a boost, below = a cut, flat = none. It is
    // the output over the input without the GAIN knob (the plugin's out gain, 10^((x - 0.5) * 0.9)). On hover, FL's panel
    // at the left: the I / O / S traces' switches and the scroll-speed slider.
    bool tpShowIn = true, tpShowOut = true, tpShowProc = true, tpSpeedDragging = false;
    float tpSpeed = 0.5f; // the slider, 0..1 (0.5 = FL's default speed)
    double tpSpeedFactor() const { return (83.0 / dynhistory::flPixelsPerSecond) * std::pow (4.0, ((double) tpSpeed - 0.5) * 2.0); }
    juce::Rectangle<float> tpPanel (juce::Rectangle<float> area) const
    {
        const auto s = scale();
        return { area.getX() + 2.0f * s, area.getY() + 4.0f * s, 22.0f * s, 92.0f * s };
    }
    juce::Rectangle<float> tpSwitch (juce::Rectangle<float> area, int i) const
    {
        const auto p = tpPanel (area);
        const auto s = scale();
        return juce::Rectangle<float> (p.getWidth(), 12.0f * s).withCentre ({ p.getCentreX(), p.getY() + (8.0f + 13.0f * (float) i) * s });
    }
    juce::Rectangle<float> tpSlider (juce::Rectangle<float> area) const
    {
        const auto p = tpPanel (area);
        return p.withTrimmedTop (44.0f * scale()).reduced (3.0f * scale(), 3.0f * scale());
    }
    juce::Rectangle<float> tpTraceArea (const LayoutItem& item) const { return rectOf (item).reduced (6.0f * scale()); } // (the paint's inner area)

    void paintTpTrace (juce::Graphics& g, juce::Rectangle<float> area, bool enabled, bool hovered) const
    {
        const auto dim = [enabled] (juce::Colour c) { return enabled ? c : c.withMultipliedAlpha (0.35f); };
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (area.getSmallestIntegerContainer());
        g.setColour (juce::Colour (tpTraceBackground));
        g.fillRect (area);
        g.setColour (juce::Colour (tpTraceGrid));
        for (int q = 1; q < 4; ++q)
            g.fillRect (area.getX(), std::round (area.getY() + area.getHeight() * (float) q / 4.0f), area.getWidth(), 1.0f);
        const auto midY = std::round (area.getCentreY());
        const auto n = monitor.size();
        if (n > 0)
        {
            const auto colW = juce::jmax (0.5f, scale());
            const auto yOf = [&] (float level) { return area.getBottom() - area.getHeight() * dynhistory::axis (level); };
            const auto outGain = (float) std::pow (10.0, ((double) param01 ("Gain") - 0.5) * 0.9);
            juce::RectangleList<float> greens, purples, greys;
            juce::Path process;
            bool started = false;
            const auto columns = juce::jmin (n, (int) std::ceil (area.getWidth() / colW));
            for (int a = columns - 1; a >= 0; --a)
            {
                const auto& c = monitor.at (a);
                const auto x1 = area.getRight() - (float) a * colW, x0 = juce::jmax (area.getX(), x1 - colW);
                const auto yIn = tpShowIn ? yOf (c.in) : area.getBottom(), yOut = tpShowOut ? yOf (c.out) : area.getBottom();
                const auto both = tpShowIn && tpShowOut;
                const auto yLow = both ? juce::jmax (yIn, yOut) : area.getBottom(), yHigh = juce::jmin (yIn, yOut);
                if (both && yLow < area.getBottom())
                    greys.addWithoutMerging ({ x0, yLow, x1 - x0, area.getBottom() - yLow });
                if (yHigh < yLow - 0.25f)
                    (yIn < yOut ? greens : purples).addWithoutMerging ({ x0, yHigh, x1 - x0, yLow - yHigh });
                if (! c.started || ! tpShowProc)
                    continue;
                const auto db = juce::jlimit (-tpTraceRangeDb, tpTraceRangeDb, juce::Decibels::gainToDecibels (c.gain / outGain, -100.0f));
                const auto py = juce::jlimit (area.getY(), area.getBottom() - 1.0f, midY - db / tpTraceRangeDb * area.getHeight() * 0.5f);
                if (! started)
                    process.startNewSubPath (x0, py);
                else
                    process.lineTo (x0, py);
                process.lineTo (x1, py);
                started = true;
            }
            g.setColour (dim (juce::Colour (tpTraceGrey)));
            g.fillRectList (greys);
            g.setColour (dim (juce::Colour (tpTraceGreen)));
            g.fillRectList (greens);
            g.setColour (dim (juce::Colour (tpTracePurple)));
            g.fillRectList (purples);
            if (started)
            {
                // (FL's line runs flat from the left edge to the first sound)
                process.startNewSubPath (area.getX(), midY);
                g.setColour (dim (juce::Colour (tpTraceRed)));
                g.strokePath (process, juce::PathStrokeType (juce::jmax (2.0f, 2.0f * scale())));
            }
        }
        if (! (n > 0 && monitor.at (0).started) && tpShowProc) // nothing sounded yet: FL's flat line
        {
            g.setColour (dim (juce::Colour (tpTraceRed)));
            g.fillRect (area.getX(), midY - std::round (scale()), area.getWidth(), juce::jmax (2.0f, std::round (2.0f * scale())));
        }
        if (monitorPaused)
        {
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::caption));
            g.drawText (tr ("Paused"), area.reduced (6.0f, 4.0f).toNearestInt(), juce::Justification::topRight, false);
        }
        if (! hovered)
            return;
        // FL's hover panel: I (a green bar), O (a purple ring), S (a red slash), then the speed slider
        const auto s = scale();
        const auto panel = tpPanel (area);
        g.setColour (juce::Colour (0xe6282c30));
        g.fillRoundedRectangle (panel, 3.0f * s);
        const auto lit = [] (bool on, std::uint32_t c) { return juce::Colour (c).withMultipliedAlpha (on ? 1.0f : 0.3f); };
        auto r0 = tpSwitch (area, 0), r1 = tpSwitch (area, 1), r2 = tpSwitch (area, 2);
        g.setColour (lit (tpShowIn, tpTraceGreen));
        g.fillRect (juce::Rectangle<float> (2.0f * s, 10.0f * s).withCentre (r0.getCentre()));
        g.setColour (lit (tpShowOut, tpTracePurple));
        g.drawEllipse (juce::Rectangle<float> (7.0f * s, 7.0f * s).withCentre (r1.getCentre()), 1.6f * s);
        g.setColour (lit (tpShowProc, tpTraceRed));
        g.drawLine (juce::Line<float> (r2.getCentre().translated (-3.0f * s, 3.5f * s), r2.getCentre().translated (2.5f * s, -3.5f * s)), 1.8f * s);
        const auto track = tpSlider (area);
        g.setColour (juce::Colour (0xff1c1f22));
        g.fillRoundedRectangle (track, 2.0f * s);
        g.setColour (juce::Colour (0xff4a5258));
        g.fillRect (juce::Rectangle<float> (1.0f * s, track.getHeight() - 8.0f * s).withCentre (track.getCentre()));
        const auto thumbY = track.getBottom() - 4.0f * s - tpSpeed * (track.getHeight() - 8.0f * s);
        g.setColour (juce::Colour (0xffb5bcc0));
        g.fillRect (juce::Rectangle<float> (track.getWidth() - 2.0f * s, 6.0f * s).withCentre ({ track.getCentreX(), thumbY }));
    }
    // the hover panel's parts at p (0..2: the I / O / S switches, 3: the speed slider; -1: none)
    int tpPartAt (const LayoutItem& item, juce::Point<float> p) const
    {
        const auto area = tpTraceArea (item);
        for (int i = 0; i < 3; ++i)
            if (tpSwitch (area, i).contains (p))
                return i;
        return tpSlider (area).expanded (2.0f * scale()).contains (p) ? 3 : -1;
    }
    void tpSetSpeedAt (const LayoutItem& item, float y)
    {
        const auto track = tpSlider (tpTraceArea (item));
        tpSpeed = juce::jlimit (0.0f, 1.0f, (track.getBottom() - 4.0f * scale() - y) / juce::jmax (1.0f, track.getHeight() - 8.0f * scale()));
        repaint (rectOf (item).getSmallestIntegerContainer());
    }
    static constexpr std::uint32_t tpTraceBackground = 0xff262f31, tpTraceGrid = 0xff2a3537, tpTraceGrey = 0xff757c6e, tpTraceGreen = 0xff6fbf3a,
                                   tpTracePurple = 0xff534b6e, tpTraceRed = 0xffc02f09;
    static constexpr float tpTraceRangeDb = 12.0f; // (the red line's ± range over half the height)
    static bool levelDisplay (const char* id)
    {
        return std::strcmp (id, "meter") == 0 || std::strcmp (id, "limiter") == 0 || std::strcmp (id, "compressor") == 0 || std::strcmp (id, "dynamics") == 0;
    }
    std::size_t levelKey() const { return (std::size_t) juce::jmax (0, track) * (std::size_t) maxEffectSlots + (std::size_t) juce::jmax (0, slot); }
    mutable ShownEffectSlot shownSlot;    // the slot with its automation's values (current())
    ui::ValueDrag drag;
    ui::FrameTicker levelFrames { *this, [this] (double ms) { return levelFrame (ms); } };
    juce::String presetName;
    bool presetIsOwn = false; // (round 190tn: the name shown is one of LYNX's bank, not an FL file of the same name)
    pluginheader::PresetBar bar { engine, track, slot }; // undo / redo, A / B, presets (round 129)
    peqview::Analyser eqAnalyser; // round 166f: Parametric EQ 2's spectrum and heatmap
    int eqSelected = -1;
    bool eqDragging = false, xyDragging = false, sgDragging = false;
    struct PitchPoint { float sung, target, shift; }; // MIDI note numbers (0 = none) and the applied correction in semitones
    static constexpr std::size_t pitchHistoryLength = 240; // 8 s
    std::vector<PitchPoint> pitchHistory;
    // LYNX Tune (round 128): HOLD, the keyboard's mode / latch, AUTO KEY's histogram
    bool tuneHold = false, tuneRemove = true, tuneLatch = true;
    int tuneHeldMap = -1;          // round 152: the key-map parameter held while the key is down (latch off)
    float tuneHeldMapValue = 0.0f;
    PitchPoint holdPoint { 0.0f, 0.0f, 0.0f };
    int tuneHeld = -1, autoKeyFlash = 0;
    std::pair<float, float> tuneHeldValues { 1.0f, 0.0f };
    float tuneHeldDir = 0.0f; // round 147
    std::array<double, 12> keyHistogram {};
    // is the scrolling pitch trace on the current page? (it then feeds the history; else the ring does)
    bool pitchTraced() const
    {
        for (const auto& item : activeLayout().items)
            if (item.type == Item::display && item.display != nullptr && std::strcmp (item.display, "pitchtrace") == 0 && visible (item))
                return true;
        return false;
    }
    float displayCentre = 0.0f;
    float sgStart = 0.0f;
    std::array<std::vector<std::uint8_t>, 4> sgPresets {}; // the installation's preset files A–D (read on demand)
    bool sgApprox = false; // a Soundgoodizer approximation container (no FL preset files) shown on the Soundgoodizer page
    juce::Point<float> eqDragOffset;
    // round 190ih (R9): FL's band-token gestures — the click's place and the band's width then, Ctrl fine, the width
    // drag (0 none, 1 Shift / middle button left-right, 2 Shift with "Solo on Shift": up-down), a held solo
    juce::Point<float> eqDownPos;
    float eqDownWidth = 0.0f;
    bool eqFine = false, eqSoloing = false;
    int eqWidthDrag = 0;
    dynui::History dynHistory; // the dynamics suite's scrolling gain-reduction graph
    int crossoverDrag = -1;    // the crossover parameter being dragged on a band display
    float vuNeedle = 0.0f;     // the VU display's needle (dB below 0 VU, with inertia)
    std::array<skin::Ballistics, 2> ioMeters {};
    bool ioClip = false;         // the "iometer" display's clip lamp (round 135w)
    float compHold = 0.0f, lineHold = 0.0f; // Diptych's "compander" display (round 190vk): the shown gain and line level
    skin::Ballistics outMeter;   // the "outmeter" display (round 135w): level, highest peak since the last click, clip lamp
    float outMax = 0.0f;
    bool outClip = false;
    juce::uint32 lastTap = 0;          // the tap pad (round 129)
    std::vector<double> tapIntervals;
    double tapBpm = 0.0; // the "iometer" display: input and output (round 129)
    int vuMode = 0;            // what the VU shows: 0 gain reduction, 1 input level, 2 output level (0 VU = −18 dBFS)
    // round 165x: Glow keeps the VU display as a parameter (saved with the project, translated from the reference's state)
    void syncVuMode()
    {
        if (kind == EffectKind::glowLeveler)
            if (const auto* fx = current(); fx != nullptr && fx->params.size() > (std::size_t) mixsuite::glow::vuDisplay)
                vuMode = mixsuite::glow::vuModeOf (fx->params[(std::size_t) mixsuite::glow::vuDisplay]);
    }
    void setVuMode (int mode)
    {
        vuMode = mode;
        if (kind == EffectKind::glowLeveler && current() != nullptr)
            setParams ({ { mixsuite::glow::vuDisplay, mode == 1 ? 0.5f : mode == 2 ? 1.0f : 0.0f } });
    }
    juce::Point<float> mouseAt { -1.0f, -1.0f };
};

// --- the window ------------------------------------------------------------------------------------

class NativeEffectWindow final : public juce::DocumentWindow
{
public:
    NativeEffectWindow (AudioEngine& engine, int track, int slot, const juce::String& title)
        : DocumentWindow (title, theme::colour::bg1, DocumentWindow::closeButton | DocumentWindow::minimiseButton, windowhints::addToDesktopNow),
          gone (engine, track, slot, [this] { closeButtonPressed(); })
    {
        // (round 190wv, W4 item 1: made off the desktop; dockOrKeepAbove docks it, or puts it on the desktop when it does
        // not dock, without a top-level window made and made again for each editor first)
        setUsingNativeTitleBar (true);
        auto* editor = new NativeEffectEditor (engine, track, slot, 1.25f, 0);
        const auto design = editor->designSize();
        designWidth = design.x;
        designHeight = design.y;
        fixedHeight = editor->getHeight() - (int) std::ceil ((float) design.y * 1.25f); // (header and footer)
        setContentOwned (editor, true);
        setResizable (true, false);
        // keep FL's proportions while resizing (the presets bar has a fixed height)
        if (auto* c = getConstrainer())
        {
            c->setMinimumSize (juce::jmax (design.x / 2, editor->minimumWidth()), design.y / 2); // round 170k2: the name fits
            c->setMaximumSize (design.x * 3, design.y * 3 + 200);
        }
        centreWithSize (getWidth(), getHeight());
        // (Ember's Classic panel and the three-band EQ's face are other windows than their Pro editors, with other sizes)
        windowplaces::belongsToSlot (*this, engine, track, slot, ProEditorWindows::handles (engine.getSong().mixer[(std::size_t) track].effects[(std::size_t) slot].kind) ? "Classic" : "");
        windowhints::prepare (*this, windowplaces::slotKey (track, slot)); // (round 190xm, issue #487: on the desktop, placed and sized before it is shown)
        markLinkedWindow (*this, -1, track); // FL's Auto select linked modules (round 187a)
        dockOrKeepAbove (*this, true); // FL's docked plugin window (round 190ev)
        skin::playOpenAnimation (*editor, editor->editorStyle()); // round 126: fade / scale in
    }

    ~NativeEffectWindow() override { editorlimit::forget (this); }

    void closeButtonPressed() override;

    // FL's plugin menu › Scaling (round 190he, core/EditorScale.h): 100 % … 400 % of the plugin's design size; LYNX opens
    // it at 125 %. A right-click on the docked window's title bar (LYNX's own bar) shows it; the edge still sizes it freely.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && e.eventComponent == this && ! isUsingNativeTitleBar() && e.y < getTitleBarHeight())
        {
            juce::PopupMenu sizes;
            const auto* content = getContentComponent();
            const auto now = content != nullptr ? editorscale::percentForWidth (content->getWidth(), (int) std::ceil (designWidth * 1.25)) : 0;
            // FL's items (System left out: LYNX's interface already follows the display's scale); Host = LYNX's 125 %
            sizes.addItem (tr ("Host"), true, false, [safe = juce::Component::SafePointer<NativeEffectWindow> (this)] {
                if (safe != nullptr)
                    safe->setScalePercent (editorscale::defaultPercent);
            });
            for (const auto percent : editorscale::menuPercents)
                sizes.addItem (juce::String (percent) + "%", true, percent == now, [safe = juce::Component::SafePointer<NativeEffectWindow> (this), percent] {
                    if (safe != nullptr)
                        safe->setScalePercent (percent);
                });
            juce::PopupMenu menu;
            menu.addSubMenu (tr ("Scaling"), sizes);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }
        juce::DocumentWindow::mouseDown (e);
    }

    void setScalePercent (int percent)
    {
        const auto f = (double) percent / 100.0;
        setContentComponentSize (juce::roundToInt (designWidth * f), juce::roundToInt (designHeight * f) + fixedHeight);
    }

    void activeWindowStatusChanged() override
    {
        DocumentWindow::activeWindowStatusChanged();
        if (isActiveWindow())
            editorlimit::touch (this);
    }

private:
    ui::SlotGoneWatcher gone;
    int designWidth = 1, designHeight = 1, fixedHeight = 0;
};

std::map<std::pair<int, int>, std::unique_ptr<NativeEffectWindow>>& windows()
{
    static std::map<std::pair<int, int>, std::unique_ptr<NativeEffectWindow>> open;
    return open;
}

void NativeEffectWindow::closeButtonPressed()
{
    for (auto& [key, window] : windows())
        if (window.get() == this)
        {
            juce::MessageManager::callAsync ([k = key] { windows().erase (k); });
            return;
        }
}
} // namespace

void setNativeEditorDemo (bool on)
{
    demoDisplays = on;
}

void setNativeEditorBasePicture (bool on)
{
    NativeEffectEditor::baseCache = on;
}

int nativeEditorsUsingBasePicture (juce::Component& c)
{
    auto n = dynamic_cast<NativeEffectEditor*> (&c) != nullptr && dynamic_cast<NativeEffectEditor*> (&c)->usesBasePicture() ? 1 : 0;
    for (auto* child : c.getChildren())
        n += nativeEditorsUsingBasePicture (*child);
    return n;
}

int runNativeEditorBaseChecks (juce::Component& c)
{
    auto n = 0;
    if (auto* editor = dynamic_cast<NativeEffectEditor*> (&c); editor != nullptr && editor->runPendingBaseCheck())
        ++n;
    for (auto* child : c.getChildren())
        n += runNativeEditorBaseChecks (*child);
    return n;
}

juce::Point<int> nativeEditorMinimumSize (juce::Component& editor)
{
    // as NativeEffectWindow's constrainer (the editor there is made at 1.25, its design size is the layout's)
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr) return {};
    const auto design = native->designSize();
    return { juce::jmax (design.x / 2, native->minimumWidth()), design.y / 2 };
}

void setGrossBeatDiagnostics (int mask)
{
    gbDiagMask() = mask;
   #if JUCE_WINDOWS
    if ((mask & 64) == 0) // (back on Direct2D)
        for (int i = 0; i < juce::ComponentPeer::getNumPeers(); ++i)
            if (auto* peer = juce::ComponentPeer::getPeer (i); peer != nullptr && peer->getAvailableRenderingEngines().size() > 1
                                                               && peer->getCurrentRenderingEngine() == 0
                                                               && dynamic_cast<juce::DocumentWindow*> (&peer->getComponent()) != nullptr
                                                               && ! peer->getComponent().getProperties().contains ("lynxGdi"))
            {
                std::function<bool (juce::Component&)> hasGb = [&] (juce::Component& c) {
                    if (auto* e = dynamic_cast<NativeEffectEditor*> (&c); e != nullptr && e->isGrossBeat())
                        return true;
                    for (auto* child : c.getChildren())
                        if (hasGb (*child))
                            return true;
                    return false;
                };
                if (hasGb (peer->getComponent()))
                    peer->setCurrentRenderingEngine (1);
            }
   #endif
}

juce::String grossBeatPaintStats (bool reset)
{
    auto& st = gbPaintStats();
    juce::String text;
    if (st.count > 0)
        text << "Gross Beat editor paints: " << st.count << ", " << juce::String (st.pixels / 1.0e6, 2) << " Mpx, "
             << juce::String (st.ms, 1) << " ms on the message thread";
    if (reset)
        st = {};
    return text;
}

juce::PopupMenu delay3TimeMenuForSnapshot (juce::Component& editor)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr ? native->delay3TimeMenuForSnapshot() : juce::PopupMenu();
}

bool setVocoderBandsForSnapshot (juce::Component& editor, const std::array<std::uint32_t, 8>& packed)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr) return false;
    native->setVocoderBandsForSnapshot (packed);
    return true;
}

bool transientTraceForSnapshot (juce::Component& editor, bool hovered)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr && native->transientTraceForSnapshot (hovered);
}

bool pauseLimiterForSnapshot (juce::Component& editor, int steps)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr && native->pauseLimiterForSnapshot (steps);
}

bool showGrossBeatEnvelopeForSnapshot (juce::Component& editor, int envelopeKind)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr) return false;
    native->gbEditKind = juce::jlimit (0, 1, envelopeKind);
    native->repaint();
    return true;
}

bool multibandHistoryForSnapshot (juce::Component& editor, float speed)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr && native->multibandHistoryForShot (speed);
}

bool multibandMetersForSnapshot (juce::Component& editor)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr && native->multibandMetersForShot();
}

bool limiterKneeHeldForSnapshot (juce::Component& editor, bool held)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr && native->kneeHeldForShot (held);
}

bool grossBeatEditForSnapshot (juce::Component& editor, int what)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr)
        return false;
    const auto slot = native->gbState().slots[(std::size_t) native->gbSlotIndex()];
    switch (what)
    {
        case 1: native->gbWritePoints (grossbeat::prepareForSmoothEditing (slot)); break;
        case 2:
            native->gbSelected = { 1, 2 };
            native->gbClipboardCommand (1);
            native->gbClipboardCommand (2);
            break;
        case 4: // FL's "Basic 4" time slot as captured (190mk A1): 0 / 1.5 beats -1.5 / 3 beats 0 / 3.5 beats -0.75 / end -0.75
            native->gbWritePoints ({ { 0.0, 1.0f, 0.0f, 2 }, { 1.5, 0.8125f, 0.0f, 2 }, { 3.0, 1.0f, 0.0f, 2 }, { 3.5, 0.90625f, 0.0f, 2 }, { 4.0, 0.90625f, 0.0f, 2 } });
            break;
        case 3:
            NativeEffectEditor::gbBackgroundGradient = true;
            NativeEffectEditor::gbInvertGrid = false;
            break;
        default:
            NativeEffectEditor::gbBackgroundGradient = false;
            NativeEffectEditor::gbInvertGrid = true;
            break;
    }
    native->repaint();
    return true;
}

bool grossBeatToolsForSnapshot (juce::Component& editor, bool step, bool slide, bool frozen, juce::PopupMenu* optionsMenu)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr) return false;
    native->gbStepEdit = step;
    native->gbSlide = slide;
    native->gbFrozen = frozen;
    if (optionsMenu != nullptr)
        *optionsMenu = native->gbBuildOptionsMenu();
    native->repaint();
    return true;
}

// round 190tn (issue #363): the preset box of a native effect's editor, for --round190tntest
juce::PopupMenu nativePresetMenuForCheck (juce::Component& editor)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr ? native->presetMenuForCheck() : juce::PopupMenu();
}

void nativePresetStepForCheck (juce::Component& editor, int delta)
{
    if (auto* native = dynamic_cast<NativeEffectEditor*> (&editor))
        native->stepPresetForCheck (delta);
}

juce::String nativePresetTextForCheck (juce::Component& editor)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    return native != nullptr ? native->presetTextForCheck() : juce::String();
}

bool tickNativeEffectEditor (juce::Component& editor)
{
    auto* native = dynamic_cast<NativeEffectEditor*> (&editor);
    if (native == nullptr) return false;
    native->tickDisplaysForSnapshot();
    return true;
}

std::unique_ptr<juce::Component> makeNativeEffectEditor (AudioEngine& engine, int track, int slot, float scale, int page)
{
    return std::make_unique<NativeEffectEditor> (engine, track, slot, scale, page);
}

juce::String stepperSelfTest (AudioEngine& engine, int track, int slot, int pages)
{
    juce::String report;
    for (int page = 0; page < juce::jmax (1, pages); ++page)
    {
        NativeEffectEditor editor (engine, track, slot, 1.0f, page);
        report << editor.stepperSelfTest();
    }
    return report;
}

juce::String helpLineSelfTest (AudioEngine& engine, int track, int slot, int pages)
{
    juce::String report;
    for (int page = 0; page < juce::jmax (1, pages); ++page)
    {
        NativeEffectEditor editor (engine, track, slot, 1.0f, page);
        report << editor.helpLineSelfTest();
    }
    return report;
}

std::unique_ptr<juce::Component> makeNodeEffectEditor (AudioEngine& engine, std::function<EffectSlot* (Song&)> locate,
                                                       std::function<std::shared_ptr<Effect>()> running, const juce::String& name, float scale)
{
    return std::make_unique<NativeEffectEditor> (engine, -1, -1, scale, 0, NativeEffectEditor::NodeTarget { std::move (locate), std::move (running), name });
}

namespace NativeEffectWindows
{
bool canOpen (EffectKind kind)
{
    return kind != EffectKind::plugin && kind != EffectKind::parallel;
}

bool canOpen (const EffectSlot& slot)
{
    return canOpen (slot.kind) || isSoundgoodizerApprox (slot);
}

void open (AudioEngine& engine, int track, int slot)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size() || slot < 0 || slot >= (int) mixer[(std::size_t) track].effects.size())
        return;

    const auto& fxSlot = mixer[(std::size_t) track].effects[(std::size_t) slot];
    const auto kind = fxSlot.kind;
    if (kind == EffectKind::patcher) // its node graph editor (REA_rodada141)
    {
        PatcherWindows::openSlot (engine, track, slot);
        return;
    }
    if (VisualWindows::handles (kind)) // Wave Candy / Visualizer: displays fed by the slot's tap (round 164c)
    {
        VisualWindows::open (engine, track, slot);
        return;
    }
    if (FlExtraWindows::handles (kind)) // Big Clock, Tuner, HTML NoteBook (round 165g)
    {
        FlExtraWindows::open (engine, track, slot);
        return;
    }
    if (! canOpen (fxSlot))
        return;
    if (kind == EffectKind::formulaController) // the formula, its knobs and a monitor (REA round 133)
    {
        FormulaControllerWindows::open (engine, track, slot);
        return;
    }
    if (Controller164Windows::handles (kind)) // the X-Y / X-Y-Z pad, the Control Surface's panel (round 164)
    {
        Controller164Windows::open (engine, track, slot);
        return;
    }
    if (kind == EffectKind::edison) // the audio editor as the slot's plugin window (round 190cd)
    {
        openEdisonSlot (engine, track, slot);
        return;
    }
    if (NewtoneWindows::handles (kind)) // load a sample, edit its notes / warp markers, hear it (round 142)
    {
        NewtoneWindows::open (engine, track, slot);
        return;
    }
    // (the Parametric EQ opens here, in its layout editor: ParametricEqWindows::open forwards to this function, so
    // forwarding back to it was an endless loop — every way of opening the Parametric EQ froze LYNX; round 157a)
    if (kind == EffectKind::facetEq) // its own editor (analyser, nodes, dynamics; REA round 103)
    {
        FacetEqWindows::open (engine, track, slot);
        return;
    }
    // round 136: Ember in its Classic voicing opens the layout editor (the Classic controls); the Pro editor is Ember's own
    const bool emberClassic = kind == EffectKind::ember && fxSlot.params.size() > (std::size_t) mixsuite::ember::voicing
                              && fxSlot.params[(std::size_t) mixsuite::ember::voicing] > 0.5f;
    if (ProEditorWindows::handles (kind) && ! emberClassic && ! eqThreeFaceOf (fxSlot)) // display-first editors of the dynamics / saturation engines (REA round 114)
    {
        ProEditorWindows::open (engine, track, slot);
        return;
    }

    auto& open = windows();
    const auto key = std::make_pair (track, slot);

    if (auto it = open.find (key); it != open.end())
    {
        if (it->second->getContentComponent() != nullptr && static_cast<NativeEffectEditor*> (it->second->getContentComponent())->current() != nullptr)
        {
            it->second->toFront (true);
            editorlimit::touch (it->second.get());
            return;
        }
        open.erase (it); // the slot now holds another effect
    }

    const auto name = track == 0 ? tr ("Master") : lynx::utf8text::toJuce (mixer[(std::size_t) track].name);
    // round 190in (FW-8): the FL name of an editor that follows an FL plugin, as its header shows it
    const auto* flName = plugui::hasFlLayout (kind) ? plugui::layoutFor (kind).fl : nullptr;
    const auto* shown = isSoundgoodizerApprox (fxSlot) ? "Soundgoodizer"
                        : flName != nullptr && *flName != 0 ? flName
                        : fxSlot.kind != EffectKind::plugin && ! fxSlot.flOrigin.plugin.empty() ? fxSlot.flOrigin.plugin.c_str() // (an FL import's stand-in)
                                                                                                 : effectInfo (kind).name;
    const auto title = utf8 (shown) + " - " + (name.isNotEmpty() ? name : tr ("Insert {0}", { juce::String (track) })) + " ("
                       + tr ("slot {0}", { juce::String (slot + 1) }) + ")";
    open[key] = std::make_unique<NativeEffectWindow> (engine, track, slot, title);
    // FL's "Limit the number of open plugin editors" (round 189o, core/EditorLimit.h): LYNX's own effect windows count too
    auto* window = open[key].get();
    windowplaces::tag (*window, windowplaces::slotKey (track, slot)); // (round 190oa, DF-130: its place kept with the project)
    editorlimit::opened (window, [window] {
        editorlimit::forget (window);
        juce::MessageManager::callAsync ([window] {
            auto& all = windows();
            for (auto it = all.begin(); it != all.end(); ++it)
                if (it->second.get() == window)
                {
                    all.erase (it);
                    return;
                }
        });
    });
}

void switchEmberEditor (AudioEngine& engine, int track, int slot, bool classic)
{
    juce::MessageManager::callAsync ([&engine, track, slot, classic]
    {
        if (classic)
        {
            ProEditorWindows::close (track, slot);
            open (engine, track, slot);
        }
        else
        {
            windows().erase ({ track, slot });
            ProEditorWindows::open (engine, track, slot);
        }
    });
}

void closeAll()
{
    windows().clear();
    FormulaControllerWindows::closeAll();
    Controller164Windows::closeAll();
    NewtoneWindows::closeAll();
    PolyEditorWindows::closeAll(); // (round 190lk)
    VisualWindows::closeAll();
    FlExtraWindows::closeAll();
    FacetEqWindows::closeAll();
    ProEditorWindows::closeAll();
}
} // namespace NativeEffectWindows

void windowplaces::belongsToSlot (juce::Component& window, AudioEngine& engine, int track, int slot, const juce::String& page)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || slot < 0 || track >= (int) mixer.size() || slot >= (int) mixer[(std::size_t) track].effects.size())
        return;
    const auto name = lynx::utf8text::toJuce (effectInfo (mixer[(std::size_t) track].effects[(std::size_t) slot].kind).name);
    belongsTo (window, page.isEmpty() ? name : name + " " + page);
}
} // namespace lynx
