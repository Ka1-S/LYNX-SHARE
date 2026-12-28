#include "core/SampleFiles.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "ui/OpenLink.h" // round 190xr: links in offline mode
#include "engine/SafeText.h"
#include "ui/MenuCustomUi.h" // round 190tr (#300)
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "core/SlotAltClick.h" // (issue #320, round 190sr)
#include "core/MeterScale.h"
#include "engine/SafeWrite.h"
#include "ui/CleanVoiceMenu.h"
#include "ui/FlMods.h"
#include "platform/Paths.h"
#include "ui/ColourPicker.h"
#include "ui/FileChoosers.h"
#include "ui/ImageReadback.h"
#include "engine/Mp3Format.h"
#include "ui/MixerComponent.h"
#include "ui/ProjectViewState.h"
#include "ui/SlotCopyDrag.h" // round 190ua (issue #370)
#include "ui/NotesPanel.h" // round 190tj: "Notes..."
#include "ui/Notices.h" // round 190qx
#include "ui/AraMenu.h"
#include "core/SelectionRename.h"
#include "ui/InlineTypeIn.h"
#include "core/MixSnapshots.h"
#include "ui/PluginOffTag.h"
#include "ui/SlotWatch.h"
#include "ui/RemoteControl.h"
#include "core/AlsImport.h"
#include "core/ValueMath.h"
#include "ui/UiTrace.h"
#include "ui/TextCache.h"
#include "ui/ImageCaches.h"
#include "ui/PaintAB.h"

#include "core/Patcherize.h"
#include "core/TrackSpacers.h" // round 190yv (issue #503: the Mixer's visual spacers)
#include "core/Rack.h"
#include "core/FlpImport.h"
#include "engine/FlStudio.h"
#include "core/FlEffects.h"
#include "core/ProjectContents.h"
#include "core/FruityVocoder.h"
#include "core/LiveInput.h"
#include "core/HardwareOutput.h"
#include "core/MixerOps.h"
#include "core/SecondClick.h"
#include "ui/PluginHeader.h"
#include "core/ProjectSafety.h"
#include "core/Templates.h"
#include "core/RackOps.h"
#include "ui/AutomationUi.h"
#include "core/MasterScope.h" // round 190y1
#include "ui/BrowserComponent.h"
#include "ui/ExportDialog.h"

#include <cmath>
#include <limits>
#include <complex>

#include "core/Biquad.h"
#include "core/Effects.h"
#include "core/GoalKnobs.h"
#include "engine/Text.h"
#include "engine/ProjectFile.h"
#include <numeric>
#include "ui/FacetEqEditor.h"
#include "ui/ParametricEqEditor.h"
#include "ui/PluginEditors.h"
#include "ui/PluginLoadingWindow.h"
#include "ui/PluginWindow.h"
#include "ui/PluginPresetMenu.h"
#include "ui/WrapperMenu.h"
#include "ui/ChannelSettings.h"
#include "core/PluginHelp.h"
#include "ui/HintBar.h"
#include "core/StandIns.h"
#include "ui/I18n.h"
#include "ui/LiveRemoteUi.h"
#include "core/LynxTune.h"
#include "core/VocalPitch.h"
#include "ui/Icons.h"
#include "ui/ValueControl.h"
#include "ui/Theme.h"
#include "ui/LabelFont.h"
#include "ui/AudioEditor.h"
#include "ui/Dialogs.h"
#include "ui/QuickPick.h"
#include "ui/QuickAddPalette.h"
#include "ui/ToolWindow.h"
#include "ui/TrackIcons.h"
#include "core/TrackIcons.h"
#include "core/DetailChain.h"
#include "core/MiddleEllipsis.h"
#include "core/MixerRouteArrow.h"
#include "core/StripInserts.h"
#include "core/LayoutStyle.h"
#include "core/TrackStates.h" // round 190op (P4)
#include "core/TakeRecording.h" // round 190ub (issue #371): armedRecordsNothing
#include "ui/WindowClipboard.h" // issue #232 stage 2 (round 190nz)
#include "core/Surround.h" // round 190ya (issue #289)

namespace lynx
{
// round 190zg-b (K-consistency ea7f32): "\t" + the live key map's key of a Mixer action for a menu row ("" when unbound),
// so a remap shows in the track menu (it read FL's default keys)
static juce::String mixerKey (const char* actionId)
{
    const auto key = ui::keytext::action (actionId);
    return key.isEmpty() ? juce::String() : "\t" + key;
}

namespace
{
// strip layout, top to bottom: header (arm, number, icon, a horizontal name), the vertical name column (not in
// Extra large; low in the strip in the alt layouts), knobs (pan, stereo), mute/solo, meters + fader, the dB read-out,
// then the routing lane (send switch, send knob, wires). The rows follow FL's Mixer layout (MixerStrips::rows()).
constexpr int switchHeight = 16;
constexpr int sendKnobHeight = 26;
constexpr int wiresHeight = 14;
constexpr int laneHeight = switchHeight + sendKnobHeight + wiresHeight + 4;
constexpr int masterScaleWidth = 17; // the dB numbers beside the master meter (round 162, issue #9)

// FL's track latency menu and the track's latency in the PDC plan (defined with the latency menu below; round 190tm: the
// strip's clock icon opens it)
double trackLatencyMs (const AudioEngine& engine, int t);
juce::PopupMenu trackLatencyMenu (AudioEngine& engine, int t);

// round 190tm / 190to: FL's "Enable effect slots / view editors" plug (a strip's icon row and the Current column)
void paintPlugIcon (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour ink)
{
    const auto cx = b.getCentreX(), top = b.getY() + 1.0f;
    g.setColour (ink);
    g.fillRoundedRectangle (cx - 4.0f, top, 8.0f, 6.0f, 3.0f); // the plug's dome
    g.fillRect (cx - 3.0f, top + 5.0f, 6.0f, 2.0f);            // its collar
    g.fillRect (cx - 2.0f, top + 7.0f, 1.0f, 2.5f);            // the prongs
    g.fillRect (cx + 1.0f, top + 7.0f, 1.0f, 2.5f);
    g.fillRect (cx - 0.5f, top + 6.5f, 1.0f, 4.5f);            // the arrow down
    juce::Path head;
    head.addTriangle (cx - 2.5f, top + 10.0f, cx + 2.5f, top + 10.0f, cx, top + 12.5f);
    g.fillPath (head);
}

// FL's locked state (Shift+click on a mute switch or a slot LED): an open padlock in the current colour in the LED's
// place (round 190kn; FL 2026, details190kn raw/f05: a 10 x 5 body under a shackle open on the left, 13 px tall)
void paintLockedLed (juce::Graphics& g, juce::Rectangle<float> m)
{
    const auto u = m.getWidth() / 12.0f;
    const auto body = juce::Rectangle<float> (m.getX() + 1.0f * u, m.getY() + 6.5f * u, 10.0f * u, 5.0f * u);
    g.fillRect (body.toNearestInt());
    juce::Path shackle;
    shackle.startNewSubPath (body.getX() + 2.0f * u, body.getY() - 1.5f * u);
    shackle.lineTo (body.getX() + 2.0f * u, body.getY() - 4.0f * u);
    shackle.quadraticTo (body.getX() + 2.0f * u, m.getY() - 1.0f * u, body.getCentreX() + 0.5f * u, m.getY() - 1.0f * u);
    shackle.quadraticTo (body.getRight() - 2.0f * u, m.getY() - 1.0f * u, body.getRight() - 2.0f * u, body.getY() - 4.0f * u);
    shackle.lineTo (body.getRight() - 2.0f * u, body.getY());
    g.strokePath (shackle, juce::PathStrokeType (juce::jmax (1.0f, 1.2f * u)));
}

// Fader 0..1 -> dB, with 0.8 = 0 dB (as in FL).
juce::String faderToDb (float volume)
{
    if (volume <= 0.0001f)
        return juce::String::fromUTF8 ("-\xe2\x88\x9e");

    const auto db = juce::Decibels::gainToDecibels (faderGain (volume));
    return (db > 0 ? "+" : "") + juce::String (db, 1);
}

// Meter level 0..1: FL's normal law in the Pattern layout (round 190mf), a -60..+6 dB axis in the other layouts, FL's
// "Alternate meter scale" when it is on (round 190lx, DF-61).
float meterPosition (float gain)
{
    return meterscale::position (gain, meterscale::current());
}

// Stereo separation: -1 = widest, 0 = normal, +1 = mono (MixerTrack::stereo).
ui::ValueSpec stereoSpec (const juce::String& name)
{
    ui::ValueSpec spec;
    spec.name = name;
    spec.minimum = -1.0;
    spec.maximum = 1.0;
    spec.defaultValue = 0.0;
    spec.toText = [] (double v) {
        const auto percent = juce::roundToInt (std::abs (v) * 100.0);
        if (percent == 0)
            return tr ("Normal width");
        if (v > 0.0 && percent >= 100)
            return tr ("Mono");
        return v < 0.0 ? tr ("{0}% wider", { juce::String (percent) }) : tr ("{0}% narrower", { juce::String (percent) });
    };
    spec.fromText = [] (const juce::String& t) -> std::optional<double> {
        const auto lower = t.toLowerCase().trim();
        if (lower.startsWith ("mono"))
            return 1.0;
        if (lower.startsWith ("n") && ! lower.containsAnyOf ("0123456789"))
            return 0.0;
        const auto digits = lower.initialSectionContainingOnly ("+-0123456789.,").replaceCharacter (',', '.');
        if (digits.isEmpty() || digits.containsOnly ("+-."))
            return std::nullopt;
        auto v = digits.getDoubleValue() / 100.0;
        if (lower.contains ("wid") || lower.contains ("larg")) // "50% wider" / "50% mais largo"
            v = -std::abs (v);
        return v;
    };
    return spec;
}

// Online Sessions (round 168a): the amber "R" of an insert whose stand-in render plays
void drawStandInTag (juce::Graphics& g, juce::Rectangle<float> tag)
{
    theme::fillRoundRect (g, tag, 3.0f, theme::colour::warning.withAlpha (0.85f));
    g.setColour (theme::colour::bg1);
    g.setFont (theme::font (theme::px (9.0f), true));
    g.drawText ("R", tag, juce::Justification::centred, false);
}

ui::ValueSpec sendSpec (const juce::String& name)
{
    // FL's send knob: the fader curve (0 dB at 80 %, +5.6 dB at the top); the value is the knob position
    auto spec = ui::faderSpec (name, unityFader);
    spec.pixelsForRange = 120.0;
    return spec;
}

// Round 190qh (D2-MX7): a level's colour with the theme's own meter thresholds
juce::Colour meterZoneColour (float gain) noexcept
{
    using namespace theme;
    const auto db = juce::Decibels::gainToDecibels (gain, -100.0f);
    return db >= colour::meterRedDb ? colour::meterClip : db >= colour::meterYellowDb ? colour::meterMid : colour::meterLow;
}

// Round 190rd (perf 9, the peak values on by default): a peak value's text from a small opaque picture of the glyphs on
// the box's flat inside, made once per text, colour, font and box size, then only copied into place. Only with JUCE's
// software renderer at a physical scale of 1, and only when the glyphs keep clear of the box's rounded corners: there a
// copy of the picture's rows is the same pixels as the glyphs drawn on the box (PixelRGB and PixelARGB blend over an
// opaque pixel alike, and an opaque RGB row is copied). Anything else (another renderer, a scale, glyphs reaching a
// corner, LYNX_PAINT_CACHE=0): drawn straight, as before. `draw` draws the text in the box it is given.
void drawTextStamped (juce::Graphics& g, juce::Rectangle<int> box, float corner, juce::Colour background, juce::Colour ink, std::uint64_t textKey,
                      const std::function<void (juce::Graphics&, juce::Rectangle<int>)>& draw)
{
    if (box.isEmpty() || ! g.clipRegionIntersects (box))
        return;
    if (! ui::paintCache() || ! background.isOpaque() || g.getInternalContext().getPhysicalPixelScaleFactor() != 1.0f
        || dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) == nullptr)
    {
        draw (g, box);
        return;
    }
    struct Stamp
    {
        juce::Image image; // (null: the glyphs reach a corner, drawn straight)
        juce::Point<int> at;
    };
    static std::unordered_map<std::uint64_t, Stamp> cache;
    static const bool registered = ui::registerImageCache ([] { cache.clear(); }); (void) registered;
    const auto mix = [] (std::uint64_t h, std::uint64_t v) { return (h ^ v) * 0x100000001b3ull; };
    const auto& font = g.getCurrentFont();
    auto key = mix (mix (mix (mix (0x84caa73b6a09e667ull, textKey), (std::uint64_t) box.getWidth()), (std::uint64_t) box.getHeight()), (std::uint64_t) ink.getARGB());
    key = mix (mix (mix (mix (key, (std::uint64_t) background.getARGB()), (std::uint64_t) std::llround (corner * 8.0f)),
                    (std::uint64_t) std::llround (font.getHeight() * 1000.0f)), (std::uint64_t) (font.getTypefaceName() + "|" + font.getTypefaceStyle()).hashCode64());
    auto it = cache.find (key);
    if (it == cache.end())
    {
        if (cache.size() > 512) // (a long session's values: start again rather than grow)
            cache.clear();
        Stamp stamp;
        // where the glyphs fall: drawn alone into a clear picture of the box
        juce::Image probe (juce::Image::ARGB, box.getWidth(), box.getHeight(), true, juce::SoftwareImageType());
        {
            juce::Graphics pg (probe);
            pg.setFont (font);
            draw (pg, box.withZeroOrigin());
        }
        juce::Rectangle<int> footprint;
        {
            const juce::Image::BitmapData data (probe, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < data.height; ++y)
                for (int x = 0; x < data.width; ++x)
                    if (data.getPixelColour (x, y).getAlpha() != 0)
                        footprint = footprint.isEmpty() ? juce::Rectangle<int> (x, y, 1, 1) : footprint.getUnion ({ x, y, 1, 1 });
        }
        // the corners' squares (the rounded edge's blended pixels lie inside them)
        const auto c = (int) std::ceil (corner) + 1;
        const auto w = box.getWidth(), h = box.getHeight();
        const juce::Rectangle<int> corners[] { { 0, 0, c, c }, { w - c, 0, c, c }, { 0, h - c, c, c }, { w - c, h - c, c, c } };
        if (! footprint.isEmpty() && std::none_of (std::begin (corners), std::end (corners), [&footprint] (juce::Rectangle<int> k) { return k.intersects (footprint); }))
        {
            juce::Image image (juce::Image::RGB, footprint.getWidth(), footprint.getHeight(), false, juce::SoftwareImageType());
            {
                juce::Graphics ig (image);
                ig.setColour (background);
                ig.fillAll();
                ig.setOrigin (-footprint.getPosition());
                ig.setFont (font);
                draw (ig, box.withZeroOrigin());
            }
            stamp.image = std::move (image);
            stamp.at = footprint.getPosition();
        }
        it = cache.emplace (key, std::move (stamp)).first;
    }
    if (it->second.image.isNull())
    {
        draw (g, box);
        return;
    }
    g.setColour (juce::Colours::black); // (an image is drawn with the current colour's alpha as its opacity)
    g.drawImageAt (it->second.image, box.getX() + it->second.at.x, box.getY() + it->second.at.y);
    g.setColour (ink); // (the colour the text leaves set)
}

// Round 190rx (0.1.32 Q1): a route the user asks for that would make a loop is said, not dropped in silence. The arrow
// is not drawn under such a track for the selected one, but the selection's other tracks, the arrow's Ctrl / Shift
// clicks and Track routing's items reach them; they changed nothing and left an empty "Edit" undo step. Returns how
// many of the routes from `from` into `to` are refused, and how many could change at all (`asked`).
struct LoopCheck
{
    int refused = 0, asked = 0;
    bool nothingToDo() const noexcept { return refused > 0 && refused == asked; }
};

LoopCheck explainLoopingRoutes (const Song& song, const std::vector<int>& from, const std::vector<int>& to)
{
    LoopCheck check;
    for (const auto f : from)
        for (const auto t : to)
            if (f > 0 && f < (int) song.mixer.size() && t > 0 && t < (int) song.mixer.size() && f != t && ! song.routes (f, t))
                ++check.asked;
    const auto loops = mixerops::loopingRoutes (song, from, to);
    check.refused = (int) loops.size();
    if (loops.empty())
        return check;
    const auto name = [&song] (int t) {
        const auto own = lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name).trim();
        const auto insert = tr ("Insert {0}", { juce::String (t) });
        return own.isEmpty() || own == insert ? insert : insert + " (" + own + ")";
    };
    ui::Notice notice;
    notice.kind = ui::Notice::Kind::problem;
    notice.id = "mixer.routeLoop";
    notice.text = tr ("{0} can't be routed to {1}: that would make a loop", { name (loops.front().first), name (loops.front().second) });
    notice.detail = tr ("The sound of {0} already reaches {1}.", { name (loops.front().second), name (loops.front().first) });
    if (loops.size() > 1)
        notice.detail += " " + (loops.size() == 2 ? tr ("1 more route would make a loop too.") : tr ("{0} more routes would make a loop too.", { juce::String ((int) loops.size() - 1) })); // (round 190xt: no "(s)")
    ui::notify (notice);
    return check;
}
} // namespace

// The Mixer strips' picture (round 174e2): JUCE's buffered-to-image cache for the visible part of the strips (they are
// as wide as all the inserts), plus the meter levels drawn over it and the meters' own repaints leaving it valid
class MixerStrips::MeterCache final : public juce::CachedComponentImage
{
public:
    explicit MeterCache (MixerStrips& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        auto visible = owner.getLocalBounds();
        if (auto* parent = owner.getParentComponent())
            visible = visible.getIntersection (owner.getLocalArea (parent, parent->getLocalBounds()));
        if (visible.isEmpty())
            return;
        const auto imageSize = (visible.withZeroOrigin().toFloat() * scale).getSmallestIntegerContainer();

        // (round 190bm) a window drawn without the GPU gets a software picture; a picture lost with its graphics
        // device is painted again; no picture at all (no memory): straight to the window
        const auto software = ui::windowDrawnByCpu (owner);
        const auto losses = ui::pictureLossCount();
        if (visible != shown || image.isNull() || image.getBounds() != imageSize || software != softwareImage || losses != lossesSeen)
        {
            if (image.isNull() || image.getBounds() != imageSize || software != softwareImage)
                image = ui::makePicture (imageSize.getWidth(), imageSize.getHeight(), software);
            softwareImage = software;
            lossesSeen = losses;
            shown = visible;
            valid.clear();
        }
        ui::notePicture ("Mixer", image, scale, softwareImage, owner, noted);
        if (image.isNull())
        {
            owner.paintEntireComponent (g, false);
            return;
        }

        if (! valid.containsRectangle (visible))
        {
            const ui::ScopedNoImageReadback noReadback (image); // (the picture is normally only drawn to the window)
            juce::Graphics imageGraphics (image);
            auto& context = imageGraphics.getInternalContext();
            context.addTransform (juce::AffineTransform::translation ((float) -visible.getX(), (float) -visible.getY()).scaled (scale));
            for (const auto& r : valid)
                context.excludeClipRectangle (r);
            context.clipToRectangle (visible);
            ++owner.pictureRefills;
            owner.cachePainting = true;
            owner.paintEntireComponent (imageGraphics, true);
            owner.cachePainting = false;
        }
        valid = visible;

        g.setColour (juce::Colours::black);
        g.drawImageTransformed (image,
                                juce::AffineTransform::scale ((float) visible.getWidth() / (float) imageSize.getWidth(),
                                                              (float) visible.getHeight() / (float) imageSize.getHeight())
                                    .translated ((float) visible.getX(), (float) visible.getY()),
                                false);
        owner.paintMeterLevels (g);
        if (ui::pictureLostMeanwhile (lossesSeen, lossRetries))
            owner.repaint();
    }

    bool invalidateAll() override // (JUCE's repaint() of the whole component comes here, not to invalidate())
    {
        if (! owner.meterRepaintOnly)
        {
            ++owner.pictureInvalidations;
            valid.clear();
        }
        return true;
    }
    bool invalidate (const juce::Rectangle<int>& area) override
    {
        if (! owner.meterRepaintOnly)
        {
            ++owner.pictureInvalidations;
            valid.subtract (area);
        }
        return true;
    }
    void releaseResources() override { image = {}; }

private:
    MixerStrips& owner;
    juce::Image image;
    juce::Rectangle<int> shown; // the visible part the picture holds
    juce::RectangleList<int> valid;
    bool softwareImage = false; // the picture is a software image (the window is drawn without the GPU)
    int lossesSeen = 0;         // ui::pictureLossCount() when the picture was last known good
    int lossRetries = 0;
    juce::String noted; // ui::notePicture's memory
};

MixerStrips::MixerStrips (AudioEngine& e)
    : engine (e)
{
    if (const auto* v = std::getenv ("LYNX_MIXER_CACHE"); v == nullptr || juce::String (v) != "0")
    {
        setCachedComponentImage (new MeterCache (*this)); // (owned by the component)
        meterCacheOn = true;
    }
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    engine.addChangeListener (this);
    engine.getLevelsBroadcaster().addChangeListener (this);
    updateSize();
    // (the meters and the automated faders move at the display's refresh: `frames`, round 174e)
}

MixerStrips::~MixerStrips()
{
    engine.getLevelsBroadcaster().removeChangeListener (this);
    engine.removeChangeListener (this);
}

void MixerStrips::setVisibleHeight (int height)
{
    visibleHeight = juce::jmax (300, height);
    updateSize();
}

void MixerStrips::updateSize()
{
    const auto tracks = (int) engine.getSong().mixer.size();
    layoutStrips();
    setSize (contentWidth, visibleHeight);
    levels.resize ((std::size_t) juce::jmax (1, tracks) * 2);
    syncA11yStrips(); // (round 190zg-b: only with a screen reader)
}

void MixerStrips::layoutStrips()
{
    const auto& song = engine.getSong();
    const auto tracks = (int) song.mixer.size();
    stripXs.assign ((std::size_t) tracks + 1, 0);
    // "Show only used inserts" (round 163): unused inserts take no room, except those brought back with "+" (so a new
    // insert shows; selecting another strip doesn't move the strips under the mouse)
    hidden.assign ((std::size_t) tracks + 1, false);
    if (showUsedOnly)
    {
        // round 190am: the selected inserts stay, and stay after the selection moves on (no strip jumps under the mouse)
        revealed.insert (selected);
        revealed.insert (selection.begin(), selection.end());
        hidden = mixerops::hiddenUnusedInserts (song, revealed);
    }
    // folded groups (round 177a): nothing is computed unless a group is folded
    foldShow.clear();
    tabOf.clear();
    foldHead.assign ((std::size_t) tracks + 1, false);
    for (int t = 1; t < tracks; ++t)
        if (song.mixer[(std::size_t) t].separator || (t + 1 < tracks && song.mixer[(std::size_t) t + 1].separator))
        {
            // the first strip of a group that can fold carries the chevron (a separator sets groups off)
            const auto group = mixerops::groupOf (song, t);
            if (! group.empty() && group.front() == t && mixerops::canFold (song, t))
                foldHead[(std::size_t) t] = true;
        }
    if (std::any_of (song.mixer.begin() + std::min<std::ptrdiff_t> (1, (std::ptrdiff_t) song.mixer.size()), song.mixer.end(),
                     [] (const MixerTrack& m) { return m.folded; }))
    {
        foldShow = mixerops::foldView (song);
        tabOf.assign ((std::size_t) tracks, -1);
        for (int t = 1; t < tracks; ++t)
        {
            if (foldShow[(std::size_t) t] == mixerops::FoldShow::hidden)
                hidden[(std::size_t) t] = true;
            if (foldShow[(std::size_t) t] == mixerops::FoldShow::tab)
                for (const auto m : mixerops::groupOf (song, t))
                    tabOf[(std::size_t) m] = t;
        }
        for (int t = 1; t < tracks; ++t) // a folded summing group: its bus strip carries the chevron (to unfold it)
            if (foldHead[(std::size_t) t] && hidden[(std::size_t) t] && song.mixer[(std::size_t) t].folded)
                if (const auto bus = mixerops::groupBus (song, mixerops::groupOf (song, t)); bus > 0)
                    foldHead[(std::size_t) bus] = true;
    }
    if (const auto c = mixerops::currentTrack (song); c > 0) // round 190mv: FL's Current track has its own strip
        hidden[(std::size_t) c] = true;
    dockGaps.clear();
    separatorLines.clear();
    spacerBands.clear(); // (issue #503, round 190yv)
    const auto spaced = spacersShown() && spacers::mixer::any (song);
    layoutSpaced = spaced;
    vcaXs.clear();
    loudnessX = hiddenX;
    phaseX = hiddenX; // (round 190y1)
    bedX = hiddenX; // (round 190ya)
    currentX = hiddenX;

    int x = 4;
    bool any = false, afterMaster = false;
    for (auto dock : { MixerDock::left, MixerDock::middle, MixerDock::right })
    {
        const auto d = (int) dock;
        blockStart[d] = x;
        bool first = true;
        for (int t = 0; t < tracks; ++t)
        {
            const auto& track = song.mixer[(std::size_t) t];
            if (track.dock != dock)
                continue;
            if (hidden[(std::size_t) t])
            {
                stripXs[(std::size_t) t] = hiddenX;
                continue;
            }
            if (any && first && dock == MixerDock::right)
            {
                // the gap between two blocks belongs to the pinned block: the right block's is before its strips,
                // the left block's after them (below)
                dockGaps.push_back ({ x + dockGap / 2 - 2, dock });
                x += dockGap;
            }
            else if (! first && track.separator && t > 0)
            {
                separatorLines.push_back ({ x + separatorGap / 2 - 3, dock });
                x += separatorGap;
            }
            else if (afterMaster)
                x += 8;
            if (t == 0) // FL's Current track: the leftmost strip, left of the Master (round 190mv, DF-82)
            {
                currentX = x;
                x += stripWidthOf (currentStrip) + 4;
            }
            if (t == 0 && ! song.vcas.empty()) // the VCA strips: their own block left of the Master (round 177a)
            {
                for (std::size_t i = 0; i < song.vcas.size(); ++i)
                {
                    vcaXs.push_back (x);
                    x += spec().stripWidth;
                }
                x += 8;
            }
            stripXs[(std::size_t) t] = x;
            x += stripWidthOf (t);
            if (t == 0 && loudnessOn()) // the loudness panel: right of the Master, in its dock (round 190am)
            {
                loudnessX = x;
                x += loudnessWidth;
            }
            if (t == 0 && showPhase) // the phase panel next (round 190y1)
            {
                phaseX = x;
                x += phaseWidth;
            }
            if (t == 0 && surround::layoutOf (song.masterChannels) > 2) // the N-channel Master's channels (round 190ya)
            {
                bedX = x;
                bedChannels = surround::layoutOf (song.masterChannels);
                x += bedWidthFor (bedChannels);
            }
            if (spaced && track.spacerAfter) // issue #503 (round 190yv): the visual spacer's band right of the strip
            {
                spacerBands.push_back ({ x, dock });
                x += spacers::mixer::gapWidth;
            }
            any = true;
            first = false;
            afterMaster = t == 0;
        }
        if (dock == MixerDock::middle) // the "+" button ends the middle block
        {
            if (afterMaster)
                x += 8;
            stripXs[(std::size_t) tracks] = x;
            x += spec().stripWidth;
            afterMaster = false;
            any = true;
        }
        blockEnd[d] = x;
        if (dock == MixerDock::left && ! first) // the left block carries its gap to the middle
        {
            dockGaps.push_back ({ x + dockGap / 2 - 2, dock });
            x += dockGap;
            blockEnd[d] = x;
            afterMaster = false;
        }
    }
    contentWidth = x + 8;
}

// Issue #503 (round 190yv): the Pattern layout's Mixer only (the Simple and Clip-launch layouts line strips up with their
// tracks), and the extra on
bool MixerStrips::spacersShown() const noexcept
{
    return spacers::mixer::enabled && layoutstyle::current() == layoutstyle::Style::pattern;
}

MixerDock MixerStrips::dockOf (int track) const noexcept
{
    const auto& mixer = engine.getSong().mixer;
    return track >= 0 && track < (int) mixer.size() ? mixer[(std::size_t) track].dock : MixerDock::middle;
}

int MixerStrips::pinOffset (MixerDock dock) const noexcept
{
    auto* parent = getParentComponent();
    if (parent == nullptr || dock == MixerDock::middle)
        return 0;
    const auto scroll = juce::jmax (0, -getX());
    const auto visible = parent->getWidth();
    if (dock == MixerDock::left)
        return blockEnd[0] > blockStart[0] ? juce::jmin (scroll, juce::jmax (0, contentWidth - blockEnd[0])) : 0;
    return blockEnd[2] > blockStart[2] ? juce::jmin (0, scroll + visible - contentWidth) : 0;
}

int MixerStrips::stripX (int track) const noexcept
{
    if (track == currentStrip) // (round 190mv: the Current track's strip, in the Master's dock)
        return currentX == hiddenX ? hiddenX : currentX + pinOffset (dockOf (0));
    if (track <= -2) // a VCA strip (vcaStrip): it follows the Master's dock
    {
        const auto i = (std::size_t) (-2 - track);
        return i < vcaXs.size() ? vcaXs[i] + pinOffset (dockOf (0)) : hiddenX;
    }
    if (track >= 0 && track < (int) stripXs.size())
        return stripXs[(std::size_t) track] + pinOffset (dockOf (track));
    return track == 0 ? 4 : 4 + spec().masterWidth + 8 + (track - 1) * spec().stripWidth;
}

bool MixerStrips::isInterestedInDragSource (const SourceDetails& details)
{
    if (BrowserComponent::isEffectDrag (details) || BrowserComponent::isGeneratorDrag (details))
        return true;
    if (! BrowserComponent::isBrowserDrag (details))
        return false;
    // (asked on every mouse move of the drag: the answer for the dragged file is kept)
    static juce::File lastFile;
    static bool lastAnswer = false;
    if (const auto file = BrowserComponent::draggedFile (details); file != lastFile)
    {
        lastFile = file;
        lastAnswer = mixerpresets::isMixerPreset (file);
    }
    return lastAnswer;
}

void MixerStrips::itemDragMove (const SourceDetails& details)
{
    const auto t = trackAt (details.localPosition.x);
    const auto tracks = (int) engine.getSong().mixer.size();
    // a plugin lands on a track; a mixer preset on a track, or on "+" / the empty space (a new track: "+" is marked)
    const auto preset = BrowserComponent::isBrowserDrag (details);
    setDropHover (t >= 0 && t < tracks ? t : preset ? tracks : -1);
}

void MixerStrips::setDropHover (int track)
{
    if (track == dropHover)
        return;
    const auto area = [this] (int t) {
        return t < 0 ? juce::Rectangle<int>() : juce::Rectangle<int> (stripX (t), 0, stripWidthOf (t), getHeight()).expanded (2, 0);
    };
    repaint (area (dropHover));
    dropHover = track;
    repaint (area (dropHover));
}

void MixerStrips::paintOverChildren (juce::Graphics& g)
{
    paintKeyRing (g); // (round 190zg-b, C-mixer f869ab)
    if (dropHover < 0)
        return;
    const auto box = juce::Rectangle<int> (stripX (dropHover), 0, stripWidthOf (dropHover), getHeight()).toFloat().reduced (1.0f);
    g.setColour (theme::colour::accent.withAlpha (theme::alpha::faint));
    g.fillRoundedRectangle (box, theme::radius::sm);
    g.setColour (theme::colour::accent);
    g.drawRoundedRectangle (box.reduced (0.5f), theme::radius::sm, 1.5f);
}

void MixerStrips::itemDropped (const SourceDetails& details)
{
    setDropHover (-1);
    const auto t = trackAt (details.localPosition.x);
    const auto tracks = (int) engine.getSong().mixer.size();
    // FL's mixer preset dropped from the Browser (WhatsNew): onto a track it loads there, onto the empty mixer space
    // (or "+") it makes a new track
    if (BrowserComponent::isBrowserDrag (details))
    {
        const auto file = BrowserComponent::draggedFile (details);
        if (! mixerpresets::isMixerPreset (file))
            return;
        if (t >= 0 && t < tracks)
            mixerpresets::loadOnTracks (engine, { t }, file);
        else if (const auto added = mixerpresets::insertTrack (engine, tracks, file); added > 0)
        {
            revealed.insert (added);
            updateSize();
            selectTrack (added);
        }
        return;
    }
    if (t < 0 || t >= tracks)
        return;
    if (auto fx = BrowserComponent::draggedEffect (details); fx && onEffectDropped != nullptr)
        onEffectDropped (t, std::move (*fx));
    else if (auto c = BrowserComponent::draggedGenerator (details); c && onInstrumentDropped != nullptr)
        onInstrumentDropped (t, std::move (*c));
}

std::pair<int, int> MixerStrips::slotDropAt (juce::Point<int> local) const
{
    // FL 2026 (live 12-02): anywhere on a strip, in every layout (Extra large's slot names too): the first free slot
    const auto t = trackAt (local.x);
    return { t >= 0 && t < (int) engine.getSong().mixer.size() ? t : -1, -1 };
}

void MixerStrips::slotDropped (const slotdrag::Payload& payload, juce::Point<int> local)
{
    const auto t = slotDropAt (local).first;
    if (t < 0)
        return;
    const auto done = slotdrag::apply (payload, t, -1);
    if (done.index < 0)
        return;
    selectTrack (t); // (FL selects the insert the copy went to)
    if (onSlotCopied != nullptr && ! payload.wholeTrack)
        onSlotCopied (t, done.index);
    repaint();
}

int MixerStrips::trackAt (int x) const noexcept
{
    const auto tracks = (int) engine.getSong().mixer.size();

    // the pinned blocks lie over the scrolled middle: they are hit first
    for (auto dock : { MixerDock::left, MixerDock::right, MixerDock::middle })
        for (int t = 0; t <= tracks; ++t) // t == tracks = "+" button
            if (dockOf (t) == dock && x >= stripX (t) && x < stripX (t) + stripWidthOf (t))
                return t;

    return -1;
}

int MixerStrips::laneTop() const noexcept
{
    return getHeight() - laneHeight;
}

const mixerlayout::Spec& MixerStrips::spec() noexcept
{
    static mixerlayout::Layout cachedFor = (mixerlayout::Layout) -1;
    static mixerlayout::Spec cached;
    if (cachedFor != layout)
    {
        cached = mixerlayout::specOf (layout);
        cachedFor = layout;
    }
    return cached;
}

void MixerStrips::setLayout (mixerlayout::Layout newLayout)
{
    if (newLayout == layout)
        return;
    layout = newLayout;
    updateSize();
    repaint();
    if (onLayoutChanged)
        onLayoutChanged();
}

MixerStrips::Rows MixerStrips::rows() const noexcept
{
    const auto& sp = spec();
    const auto compact = mixerlayout::isCompact (layout);
    Rows r;
    r.header = sp.verticalName ? 38 : 54;
    // the vertical name column takes what the fader can spare (FL's runs the strip's upper part). Round 190ye (ledger
    // C-mixer 12da05, X3: "In..t 1", "M..ter", "V..als" at the default docked size): FL 2026 on screen (190ye raw/f08) keeps
    // the names whole down to its Mixer's least height, where its name column is ~60 px and the fader is what shrinks; so
    // the column never goes under 64 px here (LYNX's labels are a size up from FL's 10 px glyphs) and the fader gives way
    // Below 420 px (FL's Mixer never gets that low) the column gives back up to 24 px, down to the old 40 at 360 px, so
    // the fader keeps its room and its dB read-out never runs into the icon row
    r.nameHeight = sp.verticalName ? juce::jlimit (64, 110, (getHeight() - 300) / 2) - juce::jlimit (0, 24, (420 - getHeight()) * 24 / 60) : 0;
    r.knobsHeight = ! sp.stereoKnob ? sp.knobSize + 8 : sp.stackedKnobs ? sp.knobSize + (sp.knobSize - 6) + 10 : 32;
    r.buttonsHeight = compact ? 32 : 20; // compact: mute above solo
    r.readoutHeight = sp.dbReadout ? 16 : 0;

    auto y = r.header;
    if (showStripInserts && stripinserts::shownIn (layout)) // issue #154 part 2 (round 190io): the effects list under the band
    {
        r.insertsTop = y + 2;
        r.insertsHeight = stripinserts::height (stripinserts::rowsFor (getHeight()));
        y += r.insertsHeight + 2;
    }
    if (sp.verticalName && ! sp.nameLow)
    {
        r.nameTop = y;
        y += r.nameHeight;
    }
    r.knobsTop = y;
    r.buttonsTop = r.knobsTop + r.knobsHeight;
    r.faderTop = r.buttonsTop + r.buttonsHeight + 6;

    // round 190tm (issue #361, FL 2026 live check 12-01): FL's icon row above the route arrow, in every layout: "Enable effect
    // slots / view editors", "Track latency", "Arm disk recording" (the arm moved here from the header, FL's place)
    r.iconsTop = laneTop() - arrowRowHeight - 2 - iconRows * iconPitch;
    r.clockTop = r.iconsTop + iconPitch;
    r.armY = r.iconsTop + 2 * iconPitch + (iconPitch - 13) / 2;
    auto bottom = r.iconsTop - r.readoutHeight - 4; // (round 190io: FL's route arrow at the strip's foot)
    if (flInsertList()) // FL's Extra large (round 190jd): the used slots' names under the fader, above the icon row
    {
        // round 190to (FL 2026 live check, raw a12 / a12m): FL splits the icon row here: "Track latency" and "Arm disk
        // recording" right under the fader, the plug ("Enable effect slots") under the slots' names, above the route arrow
        r.iconsTop = laneTop() - arrowRowHeight - 2 - iconPitch;
        r.insertsHeight = stripinserts::height (stripinserts::flExtraLarge, stripinserts::rowsFor (getHeight()));
        r.insertsTop = r.iconsTop - r.insertsHeight;
        r.clockTop = r.insertsTop - 2 * iconPitch;
        r.armY = r.clockTop + iconPitch + (iconPitch - 13) / 2;
        bottom = r.clockTop - r.readoutHeight - 4;
    }
    // round 190qh: the correlation bar and the peak value box (LYNX extras, off by default) under the dB read-out
    if (const auto extras = extrasHeight(); extras > 0)
    {
        bottom -= extras;
        r.extrasTop = bottom + r.readoutHeight + 2;
    }
    if (sp.verticalName && sp.nameLow)
    {
        // the alt layouts: the name runs up from the strip's bottom; the dB read-out stays under the fader, above the
        // name (rel 0.1.23: the read-out was drawn over the name's top)
        r.nameTop = bottom + r.readoutHeight - r.nameHeight;
        bottom = r.nameTop - 4 - r.readoutHeight;
    }
    r.faderBottom = juce::jmax (r.faderTop + 40, bottom);
    return r;
}

juce::Rectangle<int> MixerStrips::foldArea (int t) const
{
    // the chevron on a group's first strip (round 177a), left of the icon (round 190qw: it was drawn over the record-arm dot
    // left of the number)
    return { stripX (t) + 1, rows().iconY, 12, 16 };
}

float MixerStrips::tabLevel (int t) const noexcept
{
    float level = 0.0f;
    for (std::size_t m = 0; m < tabOf.size(); ++m)
        if (tabOf[m] == t)
            for (std::size_t ch = 0; ch < 2; ++ch)
                if (const auto i = m * 2 + ch; i < levels.size())
                    level = juce::jmax (level, levels[i].level);
    return level;
}

void MixerStrips::paintFoldTab (juce::Graphics& g, int t)
{
    // a folded group without a bus (round 177a): a slim tab in the group's colour with its name, how many inserts it
    // holds and the loudest member's level; a click unfolds it. The members are never hidden without a trace.
    using namespace theme;
    const auto& song = engine.getSong();
    const auto& head = song.mixer[(std::size_t) t];
    const auto x = stripX (t);
    const auto area = juce::Rectangle<int> (x, 2, foldTabWidth - 2, laneTop() - 2).toFloat();
    const auto hoveredTab = hoverTrack == t;
    auto plate = hoveredTab ? colour::bg3 : colour::bg2;
    if (head.colour != 0)
        plate = plate.interpolatedWith (tame (juce::Colour (head.colour)), 0.3f);
    theme::fillRoundRect (g, area, radius::md, plate);
    if (head.colour != 0)
        theme::fillRoundRect (g, area.withHeight (3.0f).reduced (3.0f, 0.0f), 1.5f, tame (juce::Colour (head.colour)));
    g.setColour (hoveredTab ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (area.reduced (0.5f), radius::md, 1.0f);
    icons::draw (g, Icon::chevronDown, juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ area.getCentreX(), 12.0f }).transformedBy (
                                           juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, area.getCentreX(), 12.0f)),
                 hoveredTab ? colour::textPrimary : colour::textSecondary);

    const auto members = (int) mixerops::groupOf (song, t).size();
    g.setColour (colour::textSecondary);
    g.setFont (font (theme::px (9.0f), true));
    textcache::drawText (g, juce::String (members), (int) area.getX(), 22, (int) area.getWidth(), 12, juce::Justification::centred);

    // the loudest member's level: one thin bar along the fader rows
    const auto rail = faderRail (t);
    const auto bar = juce::Rectangle<float> (area.getRight() - 6.0f, (float) rail.getY(), 3.0f, (float) rail.getHeight());
    theme::fillRoundRect (g, bar, 1.0f, colour::bg0);
    if (! cachePainting) // (cached: drawn over the picture, paintMeterLevels)
        paintFoldTabLevel (g, t);

    // the group's name, bottom to top
    const auto name = lynx::utf8text::toJuce (head.name);
    const auto column = juce::Rectangle<int> ((int) area.getX() + 1, 40, (int) area.getWidth() - 8, juce::jmax (20, rail.getY() - 46));
    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) column.getCentreX(), (float) column.getCentreY()));
    g.setColour (colour::textPrimary.withAlpha (0.9f));
    g.setFont (font (type::small, false));
    textcache::drawFittedText (g, name, juce::Rectangle<int> (column.getHeight(), column.getWidth()).withCentre (column.getCentre()),
                               juce::Justification::centredLeft, 1, 1.0f);
}

void MixerStrips::paintFoldTabLevel (juce::Graphics& g, int t) const
{
    using namespace theme;
    const auto rail = faderRail (t);
    const auto bar = juce::Rectangle<float> ((float) (stripX (t) + foldTabWidth - 2) - 6.0f, (float) rail.getY(), 3.0f, (float) rail.getHeight());
    const auto level = tabLevel (t);
    g.setColour (level >= 1.0f ? colour::meterClip : level >= 0.5f ? colour::meterMid : colour::meterLow);
    g.fillRect (bar.withTop (bar.getBottom() - meterPosition (level) * bar.getHeight()));
}

// --- VCA strips (round 177a slice 3; REA_rodada177a §3) ---------------------------------------------------------------
// A VCA strip carries no audio: its fader scales its members' faders, its mute mutes them, its solo solos them. It has
// no slots, pan, EQ or routing; a dashed outline and the "VCA" label set it apart from an insert.

int MixerStrips::vcaAt (int x) const noexcept
{
    for (int i = 0; i < (int) vcaXs.size(); ++i)
        if (const auto left = stripX (vcaStrip (i)); x >= left && x < left + spec().stripWidth)
            return i;
    return -1;
}

MixerStrips::Part MixerStrips::vcaPartAt (int i, juce::Point<int> p) const
{
    const auto v = vcaStrip (i);
    if (headerArea (v).contains (p) || nameArea (v).contains (p))
        return Part::header;
    if (muteArea (v).contains (p))
        return Part::mute;
    if (soloArea (v).contains (p))
        return Part::solo;
    if (meterArea (v).contains (p))
        return Part::meter;
    if (faderRail (v).expanded (0, 6).contains (p))
        return Part::fader;
    return Part::body;
}

float MixerStrips::vcaMeter (int i, int channel) const noexcept
{
    const auto& song = engine.getSong();
    float level = 0.0f;
    if (i < 0 || i >= (int) song.vcas.size())
        return level;
    for (const auto m : mixerops::vcaReach (song, i))
        if (const auto index = (std::size_t) m * 2 + (std::size_t) channel; index < levels.size())
            level = juce::jmax (level, levels[index].level);
    return level;
}

float MixerStrips::vcaShownLevel (int i) const noexcept
{
    const auto& vcas = engine.getSong().vcas;
    if (i < 0 || i >= (int) vcas.size())
        return unityFader;
    return engine.getAutomationDisplay().shown (AutomationTarget { AutomationTargetKind::vcaLevel, i }, vcas[(std::size_t) i].level);
}

ui::ValueSpec MixerStrips::vcaSpec (int i) const
{
    const auto& vcas = engine.getSong().vcas;
    const auto name = i >= 0 && i < (int) vcas.size() ? lynx::utf8text::toJuce (vcas[(std::size_t) i].name) : juce::String();
    auto spec = ui::faderSpec (name + " - " + tr ("VCA level"), unityFader);
    spec.pixelsForRange = juce::jmax (60, faderRail (vcaStrip (i)).getHeight());
    spec.target = AutomationTarget { AutomationTargetKind::vcaLevel, i };
    return spec;
}

void MixerStrips::setVcaLevel (int i, double value)
{
    if (i < 0 || i >= (int) engine.getSong().vcas.size())
        return;
    // like an insert's fader: only the live levels move during a drag (the gain path reads them lock-free)
    engine.editLevels ([i, v = juce::jlimit (0.0f, 1.0f, (float) value)] (Song& s) {
        if (i < (int) s.vcas.size())
            s.vcas[(std::size_t) i].level = v;
    });
}

void MixerStrips::repaintVca (int i)
{
    if (i < 0 || i >= (int) vcaXs.size())
        return;
    repaint (stripX (vcaStrip (i)) - 2, 0, spec().stripWidth + 4, laneTop());
    // the members' ticks (the level that plays) move with it
    for (const auto m : mixerops::vcaReach (engine.getSong(), i))
        if (m > 0 && m < (int) stripXs.size() && ! isHidden (m))
        {
            const auto fader = faderArea (m);
            repaint (stripX (m), fader.getY() - 9, stripWidthOf (m), fader.getHeight() + 18);
        }
}

void MixerStrips::soloVca (int i)
{
    const auto reach = mixerops::vcaReach (engine.getSong(), i);
    if (! reach.empty())
        engine.editSong ([reach] (Song& s) { mixerops::soloSelected (s, reach, false); });
}

juce::String MixerStrips::vcaNote (int track) const
{
    const auto& song = engine.getSong();
    if (song.vcas.empty() || track <= 0 || track >= (int) song.mixer.size())
        return {};
    const auto chain = mixerops::vcasOf (song, track);
    if (chain.empty())
        return {};
    juce::StringArray parts;
    for (const auto v : chain)
    {
        const auto& vca = song.vcas[(std::size_t) v];
        parts.add ("VCA '" + lynx::utf8text::toJuce (vca.name) + "' " + faderToDb (vca.level) + " dB" + (vca.muted ? " (" + tr ("Muted") + ")" : juce::String()));
    }
    const auto playing = faderPosition (faderGain (song.mixer[(std::size_t) track].volume) * mixerops::vcaGain (song, track));
    return "(" + parts.joinIntoString (", ") + juce::String::fromUTF8 (" \xe2\x86\x92 ") + faderToDb (playing) + " dB)";
}

ui::Hint MixerStrips::vcaHint (int i, juce::Point<int> p) const
{
    ui::Hint h;
    const auto& song = engine.getSong();
    if (i < 0 || i >= (int) song.vcas.size())
        return h;
    const auto& vca = song.vcas[(std::size_t) i];
    const auto name = lynx::utf8text::toJuce (vca.name);
    const auto part = dragVca >= 0 ? Part::fader : vcaPartAt (i, p);
    switch (part)
    {
        case Part::fader:
            return ui::valueHint (vcaSpec (i), vcaShownLevel (i), ui::valueGestures());
        case Part::mute: h.text = name + " - " + tr ("Click: mute the VCA's members.  Right-click or Ctrl+click: solo"); break;
        case Part::solo: h.text = name + " - " + tr ("Solo the VCA's members"); break;
        case Part::meter: h.text = name + " - " + tr ("The loudest member's level"); break;
        default:
            h.text = name + " - " + tr ("VCA fader: moves the level of its {0} inserts (they keep their own faders)  [LMB] selects them  [RMB] VCA menu",
                                        { juce::String ((int) vca.members.size()) });
            h.hasMenu = true;
            break;
    }
    return h;
}

void MixerStrips::vcaMouseDown (const juce::MouseEvent& e, int i)
{
    const auto& song = engine.getSong();
    if (i >= (int) song.vcas.size())
        return;
    const auto v = vcaStrip (i);
    const auto part = vcaPartAt (i, e.getPosition());

    if (part == Part::mute && (flmods::popup (e.mods) || flmods::ctrl (e.mods)))
    {
        soloVca (i);
        return;
    }
    if (flmods::popup (e.mods))
    {
        showVcaMenu (i);
        return;
    }
    switch (part)
    {
        case Part::mute:
            engine.editSong ([i] (Song& s) {
                if (i < (int) s.vcas.size())
                    s.vcas[(std::size_t) i].muted = ! s.vcas[(std::size_t) i].muted;
            });
            return;
        case Part::solo:
            soloVca (i);
            return;
        case Part::fader:
        {
            if (ui::isResetClick (e))
            {
                setVcaLevel (i, unityFader);
                return;
            }
            const auto start = song.vcas[(std::size_t) i].level;
            if (! flmods::ctrl (e.mods)) // a press on the rail steps the fader towards the mouse (as an insert's)
            {
                const auto rail = faderRail (v);
                if (std::abs ((float) e.y - ((float) rail.getBottom() - start * (float) rail.getHeight())) > 9.0f)
                {
                    pressRail (v, e.y);
                    return;
                }
            }
            dragVca = i;
            drag.begin (e, start);
            ui::showValueTip (*this, faderRail (v), vcaSpec (i).text (start));
            return;
        }
        default:
        {
            // the header or the body selects the members (so the insert menu's VCA items act on them)
            std::vector<int> members;
            for (const auto m : song.vcas[(std::size_t) i].members)
                if (m > 0 && m < (int) song.mixer.size())
                    members.push_back (m);
            if (! members.empty())
                setSelection (members, members.front());
            return;
        }
    }
}

void MixerStrips::showVcaMenu (int i)
{
    const auto& song = engine.getSong();
    if (i < 0 || i >= (int) song.vcas.size())
        return;
    const auto& vca = song.vcas[(std::size_t) i];
    juce::PopupMenu menu;
    auto rename = [this, i] {
        if (i >= (int) engine.getSong().vcas.size())
            return;
        const auto& item = engine.getSong().vcas[(std::size_t) i];
        showNameAndColourDialog (tr ("Rename VCA"), lynx::utf8text::toJuce (item.name), item.colour,
                                 [this, i] (const juce::String& name, std::uint32_t colour) {
                                     engine.editSong ([i, n = name.trim().toStdString(), colour] (Song& s) {
                                         if (i >= (int) s.vcas.size())
                                             return;
                                         if (! n.empty())
                                             s.vcas[(std::size_t) i].name = n;
                                         s.vcas[(std::size_t) i].colour = colour;
                                     });
                                 });
    };
    ui::addItemHeader (menu, tr ("VCA"), lynx::utf8text::toJuce (vca.name), vca.colour != 0 ? juce::Colour (vca.colour) : juce::Colour(), rename);
    menu.addItem (tr ("Rename and color..."), rename);

    // the selected inserts (not the Master) join or leave this VCA
    std::vector<int> picked;
    for (const auto m : selection)
        if (m > 0 && m < (int) song.mixer.size())
            picked.push_back (m);
    const auto in = [&vca] (int m) { return std::binary_search (vca.members.begin(), vca.members.end(), m); };
    menu.addItem (tr ("Assign selected inserts"), ! picked.empty() && ! std::all_of (picked.begin(), picked.end(), in), false, [this, picked, i] {
        engine.editSong ([picked, i] (Song& s) { mixerops::assignToVca (s, picked, i); });
    });
    menu.addItem (tr ("Remove selected inserts"), std::any_of (picked.begin(), picked.end(), in), false, [this, picked, i] {
        engine.editSong ([picked, i] (Song& s) { mixerops::removeFromVca (s, picked, i); });
    });

    // nesting: this VCA follows another one (never one that already follows it)
    juce::PopupMenu follow;
    follow.addItem (tr ("None"), true, vca.parent < 0, [this, i] {
        engine.editSong ([i] (Song& s) {
            if (i < (int) s.vcas.size())
                s.vcas[(std::size_t) i].parent = -1;
        });
    });
    for (int other = 0; other < (int) song.vcas.size(); ++other)
    {
        if (other == i)
            continue;
        bool loops = false; // `other` follows `i` (directly or through others)
        for (int up = other, guard = 0; up >= 0 && up < (int) song.vcas.size() && guard <= (int) song.vcas.size(); up = song.vcas[(std::size_t) up].parent, ++guard)
            if (up == i)
            {
                loops = true;
                break;
            }
        follow.addItem (lynx::utf8text::toJuce (song.vcas[(std::size_t) other].name), ! loops, vca.parent == other, [this, i, other] {
            engine.editSong ([i, other] (Song& s) {
                if (i < (int) s.vcas.size() && other < (int) s.vcas.size())
                    s.vcas[(std::size_t) i].parent = other;
            });
        });
    }
    menu.addSubMenu (tr ("Follow VCA"), follow, song.vcas.size() > 1);
    menu.addSeparator();
    menu.addItem (tr ("Merge VCA into members"), ! vca.members.empty(), false, [this, i] {
        engine.editSong ([i] (Song& s) { mixerops::mergeVcaIntoMembers (s, i); });
    });
    menu.addItem (tr ("Delete VCA"), [this, i] {
        engine.editSong ([i] (Song& s) { mixerops::deleteVca (s, i); });
        updateSize();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void MixerStrips::paintVcaMeter (juce::Graphics& g, int i) const
{
    using namespace theme;
    const auto& sp = spec();
    const auto meters = meterArea (vcaStrip (i));
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto bar = juce::Rectangle<int> (meters.getX() + ch * (sp.meterWidth + 2), meters.getY(), sp.meterWidth, meters.getHeight());
        const auto level = vcaMeter (i, ch);
        const auto h = (int) (meterPosition (level) * (float) bar.getHeight());
        g.setColour ((level >= 1.0f ? colour::meterClip : level >= 0.5f ? colour::meterMid : colour::meterLow).withAlpha (0.8f));
        g.fillRect (bar.withTop (bar.getBottom() - h));
    }
}

// --- FL's Current (C) track (round 190mv, DF-82) ---------------------------------------------------------------------
// FL (capture 190mr A4, fl-mixer-current.png): the leftmost strip, "Current" in grey at the top, a tall dB meter with its
// scale inside (3, 0, 3 … down), no fader, pan, slots or send; selected: a green outline round the meter, the name white
// and a green down arrow at the foot. Its meter shows the selected track's output after the Current track's effects
// (capture 190mv A1: with Fruity Balance at -inf on C, the selected insert's meter still moved and the Master's was silent).

bool MixerStrips::onCurrentStrip (juce::Point<int> p) const noexcept
{
    const auto x = stripX (currentStrip);
    return currentX != hiddenX && p.x >= x && p.x < x + stripWidthOf (currentStrip) - spec().gap && p.y < laneTop();
}

juce::Rectangle<int> MixerStrips::currentMeter() const noexcept
{
    if (currentX == hiddenX)
        return {};
    const auto w = stripWidthOf (currentStrip) - spec().gap;
    const auto boxWidth = juce::jmin (w - 8, 2 * spec().meterWidth + 2 + 12);
    const auto top = rows().header + 10;
    const auto bottom = juce::jmax (top + 40, faderArea (0).getBottom());
    return { stripX (currentStrip) + (w - boxWidth) / 2, top, boxWidth, bottom - top };
}

void MixerStrips::paintCurrentMeter (juce::Graphics& g) const
{
    const auto& song = engine.getSong();
    const auto c = mixerops::currentTrack (song);
    // (before its first click the strip shows what it would take in: the selected track's output)
    const auto shown = c > 0 ? c : juce::jmax (0, selected);
    const auto box = currentMeter().reduced (2);
    const auto half = (box.getWidth() - 2) / 2;
    for (int ch = 0; ch < 2; ++ch)
        paintMeterLevel (g, shown, ch, juce::Rectangle<int> (box.getX() + ch * (half + 2), box.getY(), half, box.getHeight()));
}

void MixerStrips::paintCurrentStrip (juce::Graphics& g)
{
    using namespace theme;
    if (currentX == hiddenX)
        return;
    const auto x = stripX (currentStrip);
    const auto w = stripWidthOf (currentStrip) - spec().gap;
    if (! g.clipRegionIntersects ({ x, 0, w, laneTop() }))
        return;
    const auto& song = engine.getSong();
    const auto c = mixerops::currentTrack (song);
    const auto isSelected = c > 0 && selected == c;
    const auto strip = juce::Rectangle<int> (x, 2, w, laneTop() - 2).toFloat();
    theme::fillRoundRect (g, strip, radius::md, hoverTrack == currentStrip ? colour::bg3 : colour::bg2);
    // the header with the name, as an insert's (grey; white while selected)
    g.setColour (isSelected ? colour::textPrimary : colour::textSecondary);
    g.setFont (font (mixerlayout::isCompact (layout) ? 9.5f : type::small));
    textcache::drawFittedText (g, tr ("Current"), juce::Rectangle<int> (x + 3, 6, w - 6, 16), juce::Justification::centredLeft, 1, 1.0f);
    // the meter: a dark box, its dB scale inside
    const auto meter = currentMeter();
    theme::fillRoundRect (g, meter.toFloat(), 2.0f, colour::bg0);
    g.setFont (font (theme::px (8.0f)));
    g.setColour (colour::textSecondary); // (round 190qw, design190oj PAT-12: textDisabled read faint at 8 px)
    for (int db = 3; db >= -39; db -= 3)
    {
        const auto y = (float) meter.getBottom() - meterPosition (juce::Decibels::decibelsToGain ((float) db)) * (float) meter.getHeight();
        if (y < (float) meter.getY() + 4.0f || y > (float) meter.getBottom() - 4.0f)
            continue;
        textcache::drawText (g, juce::String (std::abs (db)), juce::Rectangle<int> (meter.getX(), (int) y - 5, meter.getWidth(), 10), juce::Justification::centred);
    }
    if (! cachePainting) // (cached: drawn over the picture, paintMeterLevels)
        paintCurrentMeter (g);
    // round 190to (FL 2026 raw a02 / a12): the icon row's plug, dim (FL draws it so, with or without effects on C), and the
    // Current track's arm (not in Extra large)
    paintPlugIcon (g, currentPlugIcon().toFloat(), colour::textDisabled.withAlpha (0.55f));
    if (const auto arm = currentArmArea(); ! arm.isEmpty())
    {
        const auto armed = c > 0 && engine.isInsertArmed (c);
        const auto r = arm.toFloat().reduced (2.0f);
        g.setColour (armed ? colour::record : colour::bg0);
        g.fillEllipse (r);
        g.setColour (armed ? colour::record.brighter (0.3f) : colour::borderStrong);
        g.drawEllipse (r, 1.0f);
    }
    if (isSelected)
    {
        g.setColour (colour::ledOn);
        g.drawRect (meter.expanded (1), 1);
        // the green arrow at the foot (FL: the selected track's output goes on from here)
        const auto foot = juce::Rectangle<float> ((float) x, (float) laneTop() - 22.0f, (float) w, 14.0f);
        juce::Path arrow;
        const auto cx = foot.getCentreX(), cy = foot.getCentreY();
        arrow.addTriangle (cx - 5.0f, cy - 1.0f, cx + 5.0f, cy - 1.0f, cx, cy + 5.0f);
        arrow.addRectangle (cx - 2.0f, cy - 6.0f, 4.0f, 5.0f);
        g.fillPath (arrow);
    }
}

int MixerStrips::selectCurrent()
{
    // the first click makes the song's Current track (an edit outside the undo history: nothing is heard differently
    // until an effect goes on it)
    auto c = mixerops::currentTrack (engine.getSong());
    if (c <= 0)
    {
        engine.editSong ([] (Song& s) { mixerops::addCurrentTrack (s); }, false);
        c = mixerops::currentTrack (engine.getSong());
        updateSize();
    }
    if (c > 0)
        selectTrack (c);
    return c;
}

juce::Rectangle<int> MixerStrips::currentPlugIcon() const noexcept
{
    if (currentX == hiddenX)
        return {};
    const auto w = stripWidthOf (currentStrip) - spec().gap;
    return { stripX (currentStrip) + (w - 14) / 2, effectSlotsIcon (0).getY(), 14, 14 };
}

juce::Rectangle<int> MixerStrips::currentArmArea() const noexcept
{
    if (currentX == hiddenX || flInsertList()) // (FL's Extra large: the Current column has the plug only, raw a12)
        return {};
    const auto w = stripWidthOf (currentStrip) - spec().gap;
    return { stripX (currentStrip) + (w - 13) / 2, armArea (0).getY(), 13, 13 };
}

void MixerStrips::currentMouseDown (const juce::MouseEvent& e)
{
    // round 190to: the Current column's arm (FL: arms the Current track and selects it, raw a10)
    if (const auto arm = currentArmArea(); ! arm.isEmpty() && arm.expanded (1).contains (e.getPosition()))
    {
        if (const auto c = selectCurrent(); c > 0)
        {
            if (flmods::popup (e.mods))
                mixerinput::chooseRecordTo (engine, c);
            else
                mixerinput::toggleArm (engine, c, this);
        }
        repaint();
        return;
    }
    if (const auto c = selectCurrent(); c > 0 && flmods::popup (e.mods))
        showMenu (c); // FL: "Mixer track (Current)"
}

ui::Hint MixerStrips::currentHint() const
{
    ui::Hint h;
    h.text = tr ("Current - the selected track's output goes through this track's effects and EQ, its meter shows the result  [LMB] select: its effect slots  [RMB] menu");
    h.hasMenu = true;
    return h;
}

void MixerStrips::publishCurrentSource()
{
    // FL (REA 190mv R, SelectMixerTrack): the Current track takes the selected track's output — the Master's when the
    // Master or the Current track itself is selected
    const auto& song = engine.getSong();
    engine.setCurrentTrackSource (mixerops::isCurrentTrack (song, selected) ? 0 : juce::jmax (0, selected));
}

void MixerStrips::paintVcaStrip (juce::Graphics& g, int i)
{
    using namespace theme;
    const auto& song = engine.getSong();
    if (i < 0 || i >= (int) song.vcas.size())
        return;
    const auto& vca = song.vcas[(std::size_t) i];
    const auto v = vcaStrip (i);
    const auto x = stripX (v);
    const auto& sp = spec();
    const auto w = sp.stripWidth;
    if (! g.clipRegionIntersects ({ x, 0, w, laneTop() }))
        return;
    const auto plateWidth = w - sp.gap;
    const auto compactLayout = mixerlayout::isCompact (layout);
    const auto strip = juce::Rectangle<int> (x, 2, plateWidth, laneTop() - 2).toFloat();
    const auto hovered = [this, v] (Part p) { return hoverTrack == v && hoverPart == p; };
    const auto colourOf = vca.colour != 0 ? tame (juce::Colour (vca.colour)) : colour::info;

    auto plate = hoverTrack == v ? colour::bg3 : colour::bg2;
    plate = plate.interpolatedWith (colourOf, 0.12f);
    theme::fillRoundRect (g, strip, radius::md, plate);
    theme::fillRoundRect (g, strip.withHeight (3.0f).reduced (6.0f, 0.0f), 1.5f, colourOf);
    {
        // a dashed outline: this strip carries no audio
        juce::Path outline;
        outline.addRoundedRectangle (strip.reduced (0.5f), radius::md);
        juce::Path dashed;
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (colourOf.withAlpha (0.55f));
        g.fillPath (dashed);
    }

    // header: "VCA" where an insert shows its number, the member count under it, the name as on an insert
    g.setColour (colour::textSecondary);
    g.setFont (font (compactLayout ? 9.5f : type::caption, true));
    textcache::drawFittedText (g, "VCA", juce::Rectangle<int> (x, 4, plateWidth, 13), juce::Justification::centred, 1, 1.0f);
    g.setFont (font (theme::px (9.0f)));
    textcache::drawFittedText (g, juce::String::fromUTF8 ("\xc3\x97") + juce::String ((int) vca.members.size()), iconArea (v),
                               juce::Justification::centred, 1, 1.0f);

    const auto name = lynx::utf8text::toJuce (vca.name);
    g.setColour (vca.muted ? colour::textDisabled : colour::textPrimary.withAlpha (0.9f));
    g.setFont (font (compactLayout ? 10.0f : type::small));
    if (const auto box = nameArea (v); ! sp.verticalName)
        textcache::drawFittedText (g, name, box, juce::Justification::centred, 1, 1.0f);
    else
    {
        const auto column = box.reduced (2, 4);
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) column.getCentreX(), (float) column.getCentreY()));
        const auto rotated = juce::Rectangle<int> (column.getHeight(), column.getWidth()).withCentre (column.getCentre());
        textcache::drawFittedText (g, name, rotated, juce::Justification::centredLeft, 1, 1.0f);
    }

    // mute (the members) and solo (the members)
    {
        const auto led = compactLayout ? 10.0f : 12.0f;
        const auto m = muteArea (v).toFloat().withSizeKeepingCentre (led, led);
        g.setColour (muteLed (vca.muted));
        g.fillEllipse (m);
        if (! vca.muted || hovered (Part::mute))
        {
            g.setColour (hovered (Part::mute) ? colour::textSecondary : colour::ledOn.withAlpha (0.25f));
            g.drawEllipse (m.expanded (2.0f), 1.0f);
        }
        const auto reach = mixerops::vcaReach (song, i);
        const auto soloed = ! reach.empty() && std::all_of (reach.begin(), reach.end(), [&song] (int t) {
            return t > 0 && t < (int) song.mixer.size() && song.mixer[(std::size_t) t].solo;
        });
        const auto s = soloArea (v).toFloat().reduced (2.0f);
        theme::fillRoundRect (g, s, radius::sm, soloed ? colour::accent : hovered (Part::solo) ? colour::bg5 : colour::bg0);
        g.setColour (soloed ? colour::onAccent : hovered (Part::solo) ? colour::textPrimary : colour::textSecondary);
        g.setFont (font (type::caption, true));
        textcache::drawText (g, "S", s.toNearestInt(), juce::Justification::centred);
    }

    // the loudest member's meter and the VCA's fader
    const auto area = faderArea (v);
    const auto meters = meterArea (v);
    const auto fader = faderRail (v);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto bar = juce::Rectangle<int> (meters.getX() + ch * (sp.meterWidth + 2), meters.getY(), sp.meterWidth, meters.getHeight());
        theme::fillRoundRect (g, bar.toFloat(), 1.5f, colour::bg0);
    }
    if (! cachePainting) // (cached: drawn over the picture, paintMeterLevels)
        paintVcaMeter (g, i);
    const auto railX = (float) fader.getCentreX();
    const auto level = vcaShownLevel (i);
    const auto capY = (float) fader.getBottom() - level * (float) fader.getHeight();
    theme::fillRoundRect (g, { railX - 2.0f, (float) fader.getY(), 4.0f, (float) fader.getHeight() }, 2.0f, colour::bg0);
    theme::fillRoundRect (g, { railX - 2.0f, capY, 4.0f, juce::jmax (0.0f, (float) fader.getBottom() - capY) }, 2.0f, colourOf.withAlpha (vca.muted ? 0.35f : 0.8f));
    const auto unityY = (float) fader.getBottom() - unityFader * (float) fader.getHeight();
    g.setColour (colour::textDisabled);
    g.drawHorizontalLine ((int) unityY, (float) fader.getX(), railX - 5.0f);
    g.drawHorizontalLine ((int) unityY, railX + 5.0f, (float) fader.getRight());
    const auto capActive = hovered (Part::fader) || dragVca == i;
    const auto capWidth = juce::jmin ((float) fader.getWidth() + 2.0f, 26.0f);
    const auto cap = juce::Rectangle<float> (capWidth, 12.0f).withCentre ({ railX, capY });
    theme::fillRoundRect (g, cap.translated (0.0f, 1.5f), radius::sm, juce::Colours::black.withAlpha (0.35f));
    theme::fillRoundRect (g, cap, radius::sm, capActive ? juce::Colour (0xffffffff) : juce::Colour (0xffd4d7dd));
    g.setColour (colourOf);
    g.fillRect (cap.withSizeKeepingCentre (capWidth - 8.0f, 2.0f));
    if (sp.dbReadout)
    {
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, faderToDb (level) + " dB", juce::Rectangle<int> (x, area.getBottom() + 3, plateWidth, 14), juce::Justification::centred, 1, 1.0f);
    }
}

juce::Rectangle<int> MixerStrips::headerArea (int t) const
{
    return { stripX (t), 0, stripWidthOf (t) - spec().gap, rows().header };
}

juce::Rectangle<int> MixerStrips::nameArea (int t) const
{
    const auto r = rows();
    const auto w = stripWidthOf (t) - spec().gap;
    if (r.nameHeight <= 0) // Extra large: the name row of the header
        return { stripX (t) + 3, 38, w - 6, 14 };
    // the name runs up the strip's left part; the right part shows the meters (as FL's)
    const auto nameWidth = mixerlayout::isCompact (layout) ? w : juce::jmax (14, w - 2 * spec().meterWidth - 8);
    return { stripX (t), r.nameTop, nameWidth, r.nameHeight };
}

juce::String MixerStrips::nameShownForSnapshot (int t) const
{
    const auto& song = engine.getSong();
    if (t < 0 || t >= (int) song.mixer.size())
        return {};
    const auto f = theme::labelFont (mixerlayout::isCompact (layout) ? 10.0f : theme::type::body, false);
    const auto name = lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name);
    const auto box = nameArea (t);
    const auto room = spec().verticalName ? (float) box.reduced (2, 4).getHeight() : (float) box.getWidth();
    return theme::fitMiddle (name, f, room);
}

bool MixerStrips::linkedToAudioTrack (const Song& song, int t) const
{
    if (audioTrackLinksStamp != engine.getSongStamp())
    {
        audioTrackLinksStamp = engine.getSongStamp();
        audioTrackLinks.assign (song.mixer.size(), 0);
        for (const auto& track : song.playlistTracks)
            if (track.mode == PlaylistTrackMode::audio && track.mixerTrack > 0 && track.mixerTrack < (int) audioTrackLinks.size())
                audioTrackLinks[(std::size_t) track.mixerTrack] = 1;
    }
    return t > 0 && t < (int) audioTrackLinks.size() && audioTrackLinks[(std::size_t) t] != 0;
}

juce::Rectangle<int> MixerStrips::iconArea (int t) const
{
    const auto w = stripWidthOf (t) - spec().gap;
    const auto size = juce::jmin (16, w - 2);
    return { stripX (t) + (w - size) / 2, rows().iconY, size, size };
}

juce::Rectangle<int> MixerStrips::armArea (int t) const
{
    const auto r = rows();
    if (r.armY >= 0)
    {
        const auto w = stripWidthOf (t) - spec().gap;
        return { stripX (t) + (w - 13) / 2, r.armY, 13, 13 };
    }
    return { stripX (t) + 4, 4, 13, 13 };
}

juce::Rectangle<int> MixerStrips::effectSlotsIcon (int t) const
{
    const auto w = stripWidthOf (t) - spec().gap;
    return { stripX (t) + (w - 14) / 2, rows().iconsTop + (iconPitch - 14) / 2, 14, 14 };
}

juce::Rectangle<int> MixerStrips::latencyIcon (int t) const
{
    return effectSlotsIcon (t).withY (rows().clockTop + (iconPitch - 14) / 2); // (round 190to: its own row, Extra large)
}

juce::Rectangle<int> MixerStrips::inputArea (int t) const
{
    // a thin level bar under the header (inserts with an input source)
    return { stripX (t) + 3, rows().header - 3, stripWidthOf (t) - spec().gap - 6, 3 };
}

juce::Rectangle<int> MixerStrips::panArea (int t) const
{
    const auto r = rows();
    const auto& sp = spec();
    const auto w = stripWidthOf (t) - sp.gap;
    if (! sp.stereoKnob)
        return { stripX (t), r.knobsTop, w, r.knobsHeight };
    if (sp.stackedKnobs)
        return { stripX (t), r.knobsTop, w, sp.knobSize + 4 };
    return { stripX (t), r.knobsTop, w / 2, r.knobsHeight };
}

juce::Rectangle<int> MixerStrips::stereoArea (int t) const
{
    const auto r = rows();
    const auto& sp = spec();
    const auto w = stripWidthOf (t) - sp.gap;
    if (! sp.stereoKnob)
        return {};
    if (sp.stackedKnobs)
        return { stripX (t), r.knobsTop + sp.knobSize + 4, w, r.knobsHeight - sp.knobSize - 4 };
    return { stripX (t) + w / 2, r.knobsTop, w - w / 2, r.knobsHeight };
}

// Round 190lr (DF-80, capture fl-strip-phase-swap.png): FL draws "Reverse polarity" (an up and a down arrowhead) and
// "Swap left and right" (a left and a right arrowhead) left of the stereo separation knob, stacked, grey (#B1B7BB) and
// light blue (#7CCFFE) when on; a click toggles them. Only where the strip leaves room beside the knob.
juce::Rectangle<int> MixerStrips::invertIcon (int t) const
{
    const auto a = stereoArea (t);
    const auto& sp = spec();
    const auto knob = sp.stackedKnobs ? sp.knobSize - 6 : 22;
    const auto room = (a.getWidth() - knob) / 2;
    if (a.isEmpty() || room < 9 || a.getHeight() < 22)
        return {};
    const auto w = juce::jmin (12, room - 1);
    return { a.getX() + (room - w) / 2, a.getCentreY() - 11, w, 10 };
}

juce::Rectangle<int> MixerStrips::swapIcon (int t) const
{
    const auto i = invertIcon (t);
    return i.isEmpty() ? i : i.translated (0, 12);
}

juce::Rectangle<int> MixerStrips::muteArea (int t) const
{
    const auto r = rows();
    const auto w = stripWidthOf (t) - spec().gap;
    if (mixerlayout::isCompact (layout))
        return { stripX (t), r.buttonsTop, w, 16 };
    if (t == 0)
        return { stripX (t) + 4, r.buttonsTop, 24, r.buttonsHeight };
    return { stripX (t) + 2, r.buttonsTop, w / 2 - 2, r.buttonsHeight };
}

juce::Rectangle<int> MixerStrips::soloArea (int t) const
{
    const auto r = rows();
    const auto w = stripWidthOf (t) - spec().gap;
    if (mixerlayout::isCompact (layout))
        return { stripX (t) + (w - 16) / 2, r.buttonsTop + 16, 16, 16 };
    return { stripX (t) + w - juce::jmin (24, w / 2), r.buttonsTop, juce::jmin (24, w / 2), r.buttonsHeight };
}

juce::Rectangle<int> MixerStrips::faderArea (int t) const
{
    const auto r = rows();
    const auto inset = mixerlayout::isCompact (layout) ? 1 : 5;
    return { stripX (t) + inset, r.faderTop, stripWidthOf (t) - spec().gap - 2 * inset, r.faderBottom - r.faderTop };
}

juce::Rectangle<int> MixerStrips::meterArea (int t) const
{
    return faderArea (t).withWidth (spec().meterWidth * 2 + 2);
}

// Round 190qh (D2-MX3, D2-VF5): under the dB read-out, as wide as the strip's plate (the meters alone are too narrow for
// a number), the correlation bar first, then the peak value box
juce::Rectangle<int> MixerStrips::correlationArea (int t) const
{
    if (! showCorrelation)
        return {};
    const auto r = rows();
    const auto fader = faderArea (t);
    return { fader.getX(), r.extrasTop + 1, fader.getWidth(), correlationRowHeight - 2 };
}

juce::Rectangle<int> MixerStrips::peakValueArea (int t) const
{
    if (! showPeakValues)
        return {};
    const auto r = rows();
    const auto fader = faderArea (t);
    return { fader.getX(), r.extrasTop + (showCorrelation ? correlationRowHeight : 0), fader.getWidth(), peakRowHeight - 1 };
}

juce::Rectangle<int> MixerStrips::grArea (int t) const
{
    // in the gap between the meters and the fader (compact layouts have none: over the right meter's edge)
    const auto meters = meterArea (t);
    return mixerlayout::isCompact (layout) ? meters.withTrimmedLeft (meters.getWidth() - 2) : meters.withX (meters.getRight() + 1).withWidth (3);
}

float MixerStrips::gainReduction (int t) const
{
    const auto& mixer = engine.getSong().mixer;
    if (t <= 0 || t >= (int) mixer.size())
        return -1.0f;
    const auto* times = engine.getProcessTimes();
    auto gr = -1.0f;
    const auto& slots = mixer[(std::size_t) t].effects;
    for (int s = 0; s < (int) slots.size() && s < maxEffectSlots; ++s)
    {
        if (! slots[(std::size_t) s].enabled || ! mixerops::reportsGainReduction (slots[(std::size_t) s].kind))
            continue;
        const auto key = (std::size_t) (t * maxEffectSlots + s) * ProcessTimes::meterOutputs;
        const auto v = times != nullptr && key < times->effectMeters.size() ? times->effectMeters[key].load (std::memory_order_relaxed) : 0.0f;
        gr = juce::jmax (gr, juce::jlimit (0.0f, 1.0f, v));
    }
    return gr;
}

juce::Rectangle<int> MixerStrips::faderRail (int t) const
{
    return faderArea (t).withTrimmedLeft (spec().meterWidth * 2 + (mixerlayout::isCompact (layout) ? 3 : 6) + (t == 0 ? masterScaleWidth : 0));
}

juce::Rectangle<int> MixerStrips::routeArea (int t) const
{
    const auto inset = mixerlayout::isCompact (layout) ? 1 : 5;
    return { stripX (t) + inset, laneTop() + 2, stripWidthOf (t) - spec().gap - 2 * inset, switchHeight };
}

juce::Rectangle<int> MixerStrips::arrowArea (int t) const
{
    return { stripX (t), laneTop() - arrowRowHeight - 2, stripWidthOf (t) - spec().gap, arrowRowHeight };
}

juce::Rectangle<int> MixerStrips::insertsArea (int t) const
{
    const auto r = rows();
    if (r.insertsHeight <= 0 || t < 0 || t >= (int) engine.getSong().mixer.size() || isFoldTab (t))
        return {};
    return { stripX (t) + 2, r.insertsTop, stripWidthOf (t) - spec().gap - 4, r.insertsHeight - 4 };
}

// --- issue #154 part 2 (round 190io): the strip's insert effects list (the linked track headers' list, round 190ht) ----
void MixerStrips::setShowStripInserts (bool on)
{
    showStripInserts = on;
    insertsScroll.clear();
    hoverInsertItem = -1;
    updateSize();
    repaint();
}

int MixerStrips::insertsFirst (int t) const
{
    const auto found = insertsScroll.find (t);
    const auto effects = (int) engine.getSong().mixer[(std::size_t) t].effects.size();
    const auto geo = insertsGeometry();
    return stripinserts::clampFirst (geo, found == insertsScroll.end() ? 0 : found->second, effects, stripinserts::rowsThatFit (geo, insertsArea (t).getHeight()));
}

int MixerStrips::insertsItemAt (int t, juce::Point<int> p) const
{
    const auto box = insertsArea (t);
    if (! box.contains (p))
        return -1;
    const auto effects = (int) engine.getSong().mixer[(std::size_t) t].effects.size();
    const auto geo = insertsGeometry();
    return stripinserts::itemAt (geo, effects, insertsFirst (t), stripinserts::rowsThatFit (geo, box.getHeight()), p.y - box.getY());
}

// round 192a2: "Loading <plugin>..." for the row at `p` whose plugin still loads in its own process, else ""
juce::String MixerStrips::loadingInsertAt (int t, juce::Point<int> p) const
{
    const auto item = insertsItemAt (t, p);
    return item >= 0 && item != trackinserts::addRow ? ui::loadingOr (engine, { -1, t, item }) : juce::String();
}

juce::String MixerStrips::quickTipAt (juce::Point<int> p, juce::Rectangle<int>& target) const
{
    const auto t = trackAt (p.x);
    const auto tip = t >= 0 && t < (int) engine.getSong().mixer.size() ? loadingInsertAt (t, p) : juce::String();
    if (tip.isNotEmpty())
    {
        const auto box = insertsArea (t);
        const auto rowHeight = insertsGeometry().rowHeight;
        target = { box.getX(), box.getY() + (p.y - box.getY()) / rowHeight * rowHeight, box.getWidth(), rowHeight };
    }
    return tip;
}

void MixerStrips::paintStripInserts (juce::Graphics& g, int t)
{
    using namespace theme;
    if (flInsertList())
        return paintFlInsertList (g, t);
    const auto box = insertsArea (t);
    const auto& fx = engine.getSong().mixer[(std::size_t) t].effects;
    const auto effects = (int) fx.size();
    const auto rows = trackinserts::rowsThatFit (box.getHeight());
    const auto first = insertsFirst (t);
    const auto hoveredHere = hoverTrack == t && hoverPart == Part::inserts;
    const auto led = juce::jmin (trackinserts::ledWidth, box.getWidth() / 3);

    // a recessed well, as the Mixer's slot list; one row per effect in chain order, then "+" while a slot is free
    theme::fillRoundRect (g, box.toFloat().expanded (1.0f, 2.0f), radius::sm, colour::bg0.withAlpha (0.7f));
    g.setFont (font (theme::px (10.0f)));
    for (int r = 0; r < rows; ++r)
    {
        const auto item = first + r;
        if (item > effects || (item == effects && effects >= maxEffectSlots))
            break;
        const auto row = juce::Rectangle<int> (box.getX(), box.getY() + r * trackinserts::rowHeight, box.getWidth(), trackinserts::rowHeight);
        const auto isAdd = item == effects;
        const auto under = hoveredHere && hoverInsertItem == (isAdd ? trackinserts::addRow : item);
        const auto dragged = insertsDragging && insertsPressTrack == t && insertsPressItem == item;
        if (under || dragged)
            theme::fillRoundRect (g, row.toFloat().reduced (0.0f, 0.5f), 2.0f, colour::bg5.withAlpha (dragged ? 0.9f : 0.6f));
        if (isAdd)
        {
            g.setColour (under ? colour::textPrimary : colour::textSecondary.withAlpha (0.8f));
            textcache::drawText (g, "+", row.withWidth (led), juce::Justification::centred, false);
            textcache::drawText (g, tr ("Add"), row.withTrimmedLeft (led + 1), juce::Justification::centredLeft, true);
            continue;
        }
        const auto& slot = fx[(std::size_t) item];
        // the on/off dot (the Mixer slot's LED): filled while on, a ring while bypassed
        const auto dot = row.withWidth (led).toFloat().withSizeKeepingCentre (6.0f, 6.0f);
        const auto dotHot = under && hoverInsertLed;
        if (slot.enabled)
        {
            g.setColour (dotHot ? colour::accentHover : colour::accent);
            g.fillEllipse (dot);
        }
        else
        {
            g.setColour (dotHot ? colour::textPrimary : colour::textSecondary.withAlpha (0.7f));
            g.drawEllipse (dot.reduced (0.5f), 1.0f);
        }
        // (round 190to: the names dim while the insert's effects switch is off; the dots keep each slot's own switch, as FL's LEDs)
        const auto playing = slot.enabled && engine.getSong().mixer[(std::size_t) t].effectsOn;
        g.setColour (playing ? colour::textPrimary : colour::textSecondary.withAlpha (0.6f));
        // (round 192a2: the name also while its plugin loads, "Loading..." has no room here; the hint and the tip say it)
        textcache::drawText (g, quickpick::slotName (engine, slot), row.withTrimmedLeft (led + 1).withTrimmedRight (2), juce::Justification::centredLeft, true);
    }
    // more rows than fit: a thin scroll mark at the right edge
    if (const auto items = trackinserts::itemCount (effects); items > rows)
    {
        const auto h = juce::jmax (4.0f, (float) box.getHeight() * (float) rows / (float) items);
        const auto y = (float) box.getY() + ((float) box.getHeight() - h) * (float) first / (float) juce::jmax (1, items - rows);
        theme::fillRoundRect (g, juce::Rectangle<float> ((float) box.getRight() - 2.0f, y, 2.0f, h), 1.0f, colour::textSecondary.withAlpha (0.5f));
    }
    // a drag in progress: where the effect lands
    if (insertsDragging && insertsDropTrack == t && insertsDropAt >= 0)
    {
        const auto y = box.getY() + (insertsDropAt - first) * trackinserts::rowHeight;
        if (y >= box.getY() - 1 && y <= box.getBottom() + 1)
        {
            g.setColour (colour::accent);
            g.fillRect (box.getX() + 1, juce::jlimit (box.getY(), box.getBottom() - 2, y - 1), box.getWidth() - 2, 2);
        }
    }
}

// FL's Extra large list (round 190jd, live check 190iw Q6; q6-fl-mixer-extralarge-fxlist-zoom2.png): one 23 px cell per
// used slot in slot order, a little darker than the strip, the name cut in the middle in FL's light grey-blue; empty
// cells below (fainter, 1 px lines between them); no bypass dots, icons or "add" row. Hover / drag as the LYNX view.
void MixerStrips::paintFlInsertList (juce::Graphics& g, int t)
{
    using namespace theme;
    const auto geo = stripinserts::flExtraLarge;
    const auto box = insertsArea (t);
    const auto& fx = engine.getSong().mixer[(std::size_t) t].effects;
    const auto effects = (int) fx.size();
    const auto rows = stripinserts::rowsThatFit (geo, box.getHeight());
    const auto first = insertsFirst (t);
    const auto hoveredHere = hoverTrack == t && hoverPart == Part::inserts;
    const auto f = font (theme::px (11.0f));
    g.setFont (f);
    // FL: empty cells (53,37,36) on a (56,40,39) strip with lighter 1 px lines; used cells (47,31,30). Round 190to (FL 2026
    // live check, raw a12i / a12j): a slot that doesn't play — switched off itself, or every slot of an insert whose effects
    // switch is off — has no darker cell and its name dims
    const auto insertOn = engine.getSong().mixer[(std::size_t) t].effectsOn;
    for (int r = 0; r < rows; ++r)
    {
        const auto item = first + r;
        const auto row = juce::Rectangle<int> (box.getX() - 1, box.getY() + r * geo.rowHeight, box.getWidth() + 2, geo.rowHeight);
        const auto used = item < effects;
        const auto playing = used && insertOn && fx[(std::size_t) item].enabled;
        g.setColour (juce::Colours::black.withAlpha (playing ? 0.17f : 0.06f));
        g.fillRect (row.withTrimmedTop (1));
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRect (row.withHeight (1));
        if (! used)
            continue;
        const auto under = hoveredHere && hoverInsertItem == item;
        const auto dragged = insertsDragging && insertsPressTrack == t && insertsPressItem == item;
        if (under || dragged)
        {
            g.setColour (colour::bg5.withAlpha (dragged ? 0.9f : 0.6f));
            g.fillRect (row.withTrimmedTop (1));
        }
        const auto& slot = fx[(std::size_t) item];
        const auto text = row.withTrimmedLeft (4).withTrimmedRight (2);
        g.setColour (juce::Colour (0xffc6d3d9).withAlpha (playing ? 1.0f : 0.5f)); // (FL's text; a bypassed one dims, no mark)
        const auto shownName = ui::loadingOr (engine, { -1, t, item }, quickpick::slotName (engine, slot), f, (float) text.getWidth(), ui::NarrowPlace::showsName); // (round 192a2)
        textcache::drawText (g, theme::fitMiddle (shownName, f, (float) text.getWidth()), text, juce::Justification::centredLeft, false);
    }
    if (const auto items = stripinserts::itemCount (geo, effects); items > rows)
    {
        const auto h = juce::jmax (4.0f, (float) box.getHeight() * (float) rows / (float) items);
        const auto y = (float) box.getY() + ((float) box.getHeight() - h) * (float) first / (float) juce::jmax (1, items - rows);
        theme::fillRoundRect (g, juce::Rectangle<float> ((float) box.getRight() - 2.0f, y, 2.0f, h), 1.0f, colour::textSecondary.withAlpha (0.5f));
    }
    if (insertsDragging && insertsDropTrack == t && insertsDropAt >= 0)
    {
        const auto y = box.getY() + (insertsDropAt - first) * geo.rowHeight;
        if (y >= box.getY() - 1 && y <= box.getBottom() + 1)
        {
            g.setColour (colour::accent);
            g.fillRect (box.getX() + 1, juce::jlimit (box.getY(), box.getBottom() - 2, y - 1), box.getWidth() - 2, 2);
        }
    }
}

EffectsPanel& MixerStrips::insertActions (int insert)
{
    if (insertActionsPanel == nullptr)
    {
        insertActionsPanel = std::make_unique<EffectsPanel> (engine); // never shown: the Mixer slot's own code
        insertActionsPanel->setMenuTarget (this);
    }
    insertActionsPanel->setTrack (insert);
    return *insertActionsPanel;
}

bool MixerStrips::insertsMouseDown (const juce::MouseEvent& e, int t)
{
    if (! insertsArea (t).contains (e.getPosition()))
        return false;
    const auto item = insertsItemAt (t, e.getPosition());
    insertsPressTrack = insertsPressItem = insertsDropTrack = insertsDropAt = -1;
    insertsDragging = false;
    const auto& fx = engine.getSong().mixer[(std::size_t) t].effects;
    if (flmods::popup (e.mods))
    {
        // the Mixer slot's own menu; on "+" or below the list, the slot's add menu
        auto& actions = insertActions (t);
        if (item >= 0)
            actions.showSlotMenuFor (item);
        else if (fx.size() < (std::size_t) maxEffectSlots)
            actions.showAddMenuFor (trackinserts::nextFreeRow (fx));
        return true;
    }
    if (e.getNumberOfClicks() > 1)
        return true; // (a double click opens nothing twice)
    insertsPressTrack = t;
    insertsPressItem = item;
    return true;
}

bool MixerStrips::insertsMouseDrag (const juce::MouseEvent& e)
{
    if (insertsPressTrack < 0)
        return false;
    if (insertsPressItem >= 0 && (insertsDragging || e.getDistanceFromDragStart() > 4))
    {
        // drag an effect: up / down in its list reorders it, onto another strip's list moves it there (Ctrl: a copy)
        insertsDragging = true;
        const auto over = trackAt (juce::jlimit (0, getWidth() - 1, e.x));
        const auto box = over >= 0 ? insertsArea (over) : juce::Rectangle<int>();
        const auto geo = insertsGeometry();
        if (! box.isEmpty() && e.y >= box.getY() - geo.rowHeight && e.y < box.getBottom() + geo.rowHeight)
        {
            const auto effects = (int) engine.getSong().mixer[(std::size_t) over].effects.size();
            insertsDropTrack = over;
            insertsDropAt = over == insertsPressTrack
                                ? stripinserts::dropPosition (geo, effects, insertsFirst (over), stripinserts::rowsThatFit (geo, box.getHeight()), e.y - box.getY())
                                : effects;
        }
        else
            insertsDropTrack = insertsDropAt = -1;
        repaint (0, rows().insertsTop - 3, getWidth(), rows().insertsHeight + 4);
    }
    return true;
}

bool MixerStrips::insertsMouseUp (const juce::MouseEvent& e)
{
    if (insertsPressTrack < 0)
        return false;
    const auto insert = insertsPressTrack, item = insertsPressItem, dropTrack = insertsDropTrack, dropAt = insertsDropAt;
    const auto dragged = insertsDragging;
    insertsPressTrack = insertsPressItem = insertsDropTrack = insertsDropAt = -1;
    insertsDragging = false;
    if (insert < 0 || insert >= (int) engine.getSong().mixer.size())
        return true;
    const auto copy = flmods::ctrl (e.mods);
    const auto full = [] { ui::postHint ({ tr ("This insert has no free slot ({0} effects)", { juce::String (maxEffectSlots) }), {} }, 3000); };
    if (dragged)
    {
        const auto target = item >= 0 ? dropTrack : -1; // (outside a list: nothing changes)
        if (target >= 0 && target != insert)
        {
            auto moved = -1;
            engine.editSongStructural ([insert, item, target, copy, &moved] (Song& s) { moved = detailchain::moveEffectToInsert (s, insert, item, target, copy); });
            if (moved < 0)
                full();
        }
        else if (target == insert && copy)
        {
            if (engine.getSong().mixer[(std::size_t) insert].effects.size() >= (std::size_t) maxEffectSlots)
                full();
            else
                std::ignore = engine.editSongOrCancel ([insert, item, dropAt] (Song& s) { detailchain::duplicateEffect (s, insert, item, dropAt); });
        }
        else if (target == insert)
            engine.editSongStructural ([insert, item, dropAt] (Song& s) { detailchain::moveEffectBefore (s, insert, item, dropAt); });
        repaint();
        return true;
    }
    if (item == trackinserts::addRow)
    {
        insertActions (insert).showAddMenuFor (trackinserts::nextFreeRow (engine.getSong().mixer[(std::size_t) insert].effects));
        return true;
    }
    if (item < 0)
        return true;
    if (insertsGeometry().dots && e.getMouseDownX() < insertsArea (insert).getX() + juce::jmin (trackinserts::ledWidth, insertsArea (insert).getWidth() / 3) + 1)
    {
        // the dot: the effect on / off (the Mixer slot LED's edit)
        engine.editSong ([insert, item] (Song& s) {
            auto& fx = s.mixer[(std::size_t) insert].effects;
            if (item < (int) fx.size())
                fx[(std::size_t) item].enabled = ! fx[(std::size_t) item].enabled;
        });
        return true;
    }
    insertActions (insert).toggleSlotEditor (item); // the name: its window (as a click on a Mixer slot)
    return true;
}

bool MixerStrips::insertsWheel (const juce::MouseEvent& e, float deltaY)
{
    const auto t = trackAt (e.x);
    if (t < 0 || deltaY == 0.0f)
        return false;
    const auto box = insertsArea (t);
    if (! box.contains (e.getPosition()))
        return false;
    const auto effects = (int) engine.getSong().mixer[(std::size_t) t].effects.size();
    const auto geo = insertsGeometry();
    const auto rows = stripinserts::rowsThatFit (geo, box.getHeight());
    if (stripinserts::itemCount (geo, effects) <= rows)
        return false; // everything shows: the wheel scrolls the Mixer as usual
    insertsScroll[t] = stripinserts::clampFirst (geo, insertsFirst (t) + (deltaY > 0 ? -1 : 1), effects, rows);
    repaint (box.expanded (2));
    return true;
}

juce::Rectangle<int> MixerStrips::sendArea (int t) const
{
    return { stripX (t), laneTop() + 2 + switchHeight, stripWidthOf (t) - spec().gap, sendKnobHeight };
}

juce::Point<int> MixerStrips::wheelScrollPointForPerf (juce::Point<int> preferred, juce::Rectangle<int> within) const
{
    const auto tracks = (int) engine.getSong().mixer.size();
    within = within.getIntersection (getLocalBounds());
    auto scrolls = [this, tracks, within] (juce::Point<int> p) {
        const auto t = trackAt (p.x);
        return t >= 0 && t < tracks && within.contains (p) && partAt (t, p) == Part::body && ! insertsArea (t).contains (p);
    };
    // the same row first (outwards from the preferred x), then rows above and below
    for (int dy = 0; dy < getHeight(); dy += 4)
        for (const auto y : { preferred.y + dy, preferred.y - dy })
            for (int dx = 0; dx < 600; dx += 2)
                for (const auto x : { preferred.x + dx, preferred.x - dx })
                    if (scrolls ({ x, y }))
                        return { x, y };
    return preferred;
}

MixerStrips::Part MixerStrips::partAt (int t, juce::Point<int> p) const
{
    const auto& song = engine.getSong();

    if (t == (int) song.mixer.size())
        return Part::add;

    if (t < 0 || t > (int) song.mixer.size())
        return Part::none;

    const auto sending = selected > 0 && t != selected && selected < (int) song.mixer.size();

    if (isFoldTab (t))
        return Part::tab;
    if (t > 0 && t < (int) foldHead.size() && foldHead[(std::size_t) t] && foldArea (t).contains (p))
        return Part::fold;

    if (t >= 0 && armArea (t).expanded (1).contains (p)) // (round 190to: the Master's too, FL 2026 raw a09)
        return Part::arm;
    if (effectSlotsIcon (t).expanded (1).contains (p)) // (round 190tm, #361)
        return Part::effectSlots;
    if (latencyIcon (t).expanded (1).contains (p))
        return Part::latency;

    if (t > 0 && t < (int) engine.getSong().mixer.size() && engine.getSong().mixer[(std::size_t) t].inputChannel >= 0
        && inputArea (t).expanded (0, 2).contains (p))
        return Part::input;
    if (insertsArea (t).contains (p))
        return Part::inserts;
    if (headerArea (t).contains (p) || nameArea (t).contains (p))
        return Part::header;
    // FL's route arrow (round 190io): the Send switch from the selected track, as the "→ n" pill
    if (sending && arrowArea (t).contains (p) && (song.routes (selected, t) || song.canRoute (selected, t)))
        return Part::route;
    if (panArea (t).contains (p))
        return Part::pan;
    if (invertIcon (t).expanded (1).contains (p)) // (round 190lr, DF-80)
        return Part::invert;
    if (swapIcon (t).expanded (1).contains (p))
        return Part::swap;
    if (stereoArea (t).contains (p))
        return Part::stereo;
    if (muteArea (t).contains (p))
        return Part::mute;
    if (t > 0 && soloArea (t).contains (p))
        return Part::solo;
    if (sending && routeArea (t).contains (p) && (song.routes (selected, t) || song.canRoute (selected, t)))
        return Part::route;
    if (sending && sendArea (t).contains (p) && song.routes (selected, t))
        return Part::send;
    if (meterArea (t).contains (p))
        return Part::meter;
    if (faderRail (t).expanded (0, 6).contains (p))
        return Part::fader;

    return Part::body;
}

juce::Rectangle<int> MixerStrips::tipArea (Part part, int t) const
{
    switch (part)
    {
        case Part::pan: return panArea (t);
        case Part::stereo: return stereoArea (t);
        case Part::send: return sendArea (t);
        case Part::route: return routeArea (t);
        case Part::fader:
        {
            const auto rail = faderRail (t);
            const auto& mixer = engine.getSong().mixer;
            const auto v = t >= 0 && t < (int) mixer.size() ? shownVolume (t) : 0.0f;
            const auto capY = rail.getBottom() - (int) (v * (float) rail.getHeight());
            return { rail.getX(), capY - 6, rail.getWidth(), 12 };
        }
        default: return {};
    }
}

void MixerStrips::showTip (Part part, int t, bool transient)
{
    if (t < 0 || t >= (int) engine.getSong().mixer.size())
        return;

    const auto spec = specFor (part, t);
    const auto text = spec.text (valueOf (part, t));
    ui::postHint (ui::valueHint (spec, valueOf (part, t), ui::valueGestures()));

    if (transient)
        ui::flashValueTip (*this, tipArea (part, t), text);
    else
        ui::showValueTip (*this, tipArea (part, t), text);
}

void MixerStrips::setHover (Part part, int t)
{
    if (part == hoverPart && t == hoverTrack)
        return;

    auto dirty = [this] (int track) {
        if (track >= 0 || track <= -2) // (≤ -2: a VCA strip)
            repaint (stripX (track) - 2, 0, stripWidthOf (track) + 4, getHeight());
    };

    dirty (hoverTrack);
    hoverPart = part;
    hoverTrack = t;
    dirty (hoverTrack);
}

void MixerStrips::mouseMove (const juce::MouseEvent& e)
{
    if (onCurrentStrip (e.getPosition()))
    {
        setHover (Part::body, currentStrip);
        return;
    }
    if (const auto i = vcaAt (e.x); i >= 0)
    {
        setHover (vcaPartAt (i, e.getPosition()), vcaStrip (i));
        return;
    }
    if (const auto over = loudnessOn() && loudnessResetArea().contains (e.getPosition()); over != loudnessResetHovered)
    {
        loudnessResetHovered = over;
        repaint (loudnessResetArea().expanded (2));
    }
    if (const auto over = showPhase && phaseButtonArea().contains (e.getPosition()); over != phaseButtonHovered) // (round 190y1)
    {
        phaseButtonHovered = over;
        repaint (phaseButtonArea().expanded (2));
    }
    const auto t = trackAt (e.x);
    const auto part = t >= 0 ? partAt (t, e.getPosition()) : Part::none;
    // issue #154 part 2: the effect row (and its dot) under the mouse
    const auto item = part == Part::inserts ? insertsItemAt (t, e.getPosition()) : -1;
    const auto led = item >= 0 && insertsGeometry().dots && e.x < insertsArea (t).getX() + juce::jmin (trackinserts::ledWidth, insertsArea (t).getWidth() / 3) + 1;
    if (item != hoverInsertItem || led != hoverInsertLed)
    {
        hoverInsertItem = item;
        hoverInsertLed = led;
        if (part == Part::inserts && hoverPart == part && hoverTrack == t)
            repaint (insertsArea (t).expanded (2));
    }
    setHover (part, t);
    // round 190tb (capture D1): FL's pointers on a strip — the pointing hand on the fader, the mute / solo switch and the small
    // switches (polarity, swap, arm); the name, the knobs, the meter and the routing row keep the arrow
    setMouseCursor (part == Part::fader || part == Part::mute || part == Part::solo || part == Part::invert || part == Part::swap
                            || part == Part::arm || part == Part::fold || part == Part::effectSlots || part == Part::latency
                        ? juce::MouseCursor::PointingHandCursor
                        : juce::MouseCursor::NormalCursor);
}

void MixerStrips::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (loudnessResetHovered, false))
        repaint (loudnessResetArea().expanded (2));
    setHover (Part::none, -1);
}

void MixerStrips::paint (juce::Graphics& g)
{
    const uitrace::Scope trace ("MixerStrips paint", true, g.getClipBounds());
    using namespace theme;
    const auto& song = engine.getSong();
    const auto tracks = (int) song.mixer.size();
    const auto clip = g.getClipBounds();
    // round 173f: a frame of the meters' timer repaints only the meter rectangles, but the clip's bounds span every strip
    // between them, so each strip's parts are drawn only where the frame's region (not its bounds) reaches them
    const auto needs = [&g] (juce::Rectangle<int> area) { return g.clipRegionIntersects (area.expanded (3)); };
    g.fillAll (colour::areas::mixer()); // (issue #422: the Mixer's deeper well; its lit top edge below)
    if (layoutSpaced != (spacersShown() && spacers::mixer::any (song))) // (issue #503: the extra or the layout switched)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MixerStrips> (this)] {
            if (safe != nullptr)
            {
                safe->updateSize();
                safe->repaint();
            }
        });
    if (colour::areas::tones && clip.getY() <= 0)
    {
        g.setColour (colour::areas::mixerEdge());
        g.fillRect (0, 0, getWidth(), 1);
    }

    // the routing lane runs under all strips
    g.setColour (colour::bg0.withAlpha (0.55f));
    g.fillRect (0, laneTop() + switchHeight + sendKnobHeight + 2, getWidth(), wiresHeight + 2);

    // FL's separators (a line on the left of the track) and the gaps between the dock blocks (round 146a), drawn
    // per block so the pinned left / right blocks cover the scrolled middle (round 149)
    auto paintDividers = [&] (MixerDock dock) {
        const auto shift = pinOffset (dock);
        g.setColour (colour::borderStrong);
        for (auto [lx, d] : separatorLines)
            if (d == dock)
                theme::fillRoundRect (g, { (float) (lx + shift), 8.0f, 2.0f, (float) laneTop() - 14.0f }, 1.0f, colour::borderStrong);
        g.setColour (colour::bg0);
        for (auto [gx, d] : dockGaps)
            if (d == dock)
                g.fillRect (gx + shift - 3, 0, 6, getHeight());
        // issue #503 (round 190yv): each visual spacer, the Playlist's band turned upright (the darkest tone, a line at each
        // edge), down to the routing lane (its wires run on under it)
        for (auto [bx, d] : spacerBands)
            if (d == dock)
            {
                const juce::Rectangle<int> band (bx + shift, 0, spacers::mixer::gapWidth, laneTop());
                g.setColour (colour::bg0);
                g.fillRect (band);
                g.setColour (colour::border);
                g.fillRect (band.withWidth (1));
                g.fillRect (band.withLeft (band.getRight() - 1));
            }
    };

    for (auto pass : { MixerDock::middle, MixerDock::left, MixerDock::right })
    {
    if (pass == MixerDock::middle)
    {
        // "+" button
        if (tracks < maxMixerTracks)
        {
            const auto add = juce::Rectangle<int> (stripX (tracks), 2, spec().stripWidth - spec().gap, 60).toFloat();
            const auto addHovered = hoverPart == Part::add;
            theme::fillRoundRect (g, add, radius::md, addHovered ? colour::bg4 : colour::bg2);
            g.setColour (addHovered ? colour::borderStrong : colour::border);
            g.drawRoundedRectangle (add.reduced (0.5f), radius::md, 1.0f);
            icons::draw (g, Icon::plus, add.withSizeKeepingCentre (22.0f, 22.0f), addHovered ? colour::textPrimary : colour::textSecondary);
        }
    }
    else if (const auto shift = pinOffset (pass); shift != 0) // a pinned block hides what scrolls under it
    {
        const auto d = (int) pass;
        g.setColour (colour::bg1);
        g.fillRect (blockStart[d] + shift, 0, blockEnd[d] - blockStart[d], laneTop());
        g.setColour (colour::bg0.withAlpha (0.55f));
        g.fillRect (blockStart[d] + shift, laneTop(), blockEnd[d] - blockStart[d], getHeight() - laneTop());
    }

    for (int t = 0; t < tracks; ++t)
    {
        if (song.mixer[(std::size_t) t].dock != pass || isHidden (t))
            continue;

        const auto x = stripX (t);
        const auto w = stripWidthOf (t);

        if (x > clip.getRight() || x + w < clip.getX())
            continue;

        if (isFoldTab (t))
        {
            paintFoldTab (g, t);
            continue;
        }

        const auto& track = song.mixer[(std::size_t) t];
        const auto& sp = spec();
        const auto plateWidth = w - sp.gap;
        const auto compactLayout = mixerlayout::isCompact (layout);
        const auto strip = juce::Rectangle<int> (x, 2, plateWidth, laneTop() - 2);
        const auto isSelected = t == selected;
        const auto inSelection = std::binary_search (selection.begin(), selection.end(), t);
        const auto stripHovered = hoverTrack == t;
        const auto hovered = [this, t] (Part p) { return hoverTrack == t && hoverPart == p; };
        const auto dragging = [this, t] (Part p) { return dragTrack == t && dragPart == p; };

        // the strip is tinted with the insert's colour (FL tints whole strips, so groups read at a glance);
        // kept dark so meters, knobs and text keep their contrast
        auto plate = isSelected || inSelection ? colour::bg4 : (t == 0 ? colour::bg3 : stripHovered ? colour::bg3 : colour::bg2);
        if (track.colour != 0)
            plate = plate.interpolatedWith (tame (juce::Colour (track.colour)), isSelected ? 0.26f : 0.2f);
        theme::fillRoundRect (g, strip.toFloat(), radius::md, plate);

        // FL's header band (round 190io, design190ia FM-30): the top 36 px filled with the insert's colour (FL: #8C1F1C on
        // insert 1), held at a brightness where its marks read; FL's grey for an insert without a colour. Rounded on top.
        const auto band = colourFill (track.colour != 0 ? juce::Colour (track.colour) : theme::colour::defaultTrack, 0.45f, 0.6f)
                              .withMultipliedAlpha (track.muted ? 0.55f : 1.0f);
        const auto bandArea = juce::Rectangle<float> ((float) x, 2.0f, (float) plateWidth, (float) rows().header - 2.0f);
        if (needs (bandArea.getSmallestIntegerContainer()))
            fillPlate (g, bandArea, radius::md, band, band, true);
        // the band's marks: FL's dark number (the colour × 0.3) where it reads, else white; the icon in a light tint
        const auto bandInk = [&band] {
            const auto dark = juce::Colour ((juce::uint8) (band.getRed() * 0.3f), (juce::uint8) (band.getGreen() * 0.3f), (juce::uint8) (band.getBlue() * 0.3f));
            return contrast (dark, band) >= 3.0f ? dark : juce::Colours::white.withAlpha (0.92f);
        }();

        if (inSelection && ! isSelected)
        {
            g.setColour (colour::accent.withAlpha (theme::alpha::fill));
            g.drawRoundedRectangle (strip.toFloat().reduced (0.5f), radius::md, 1.0f);
        }

        if (isSelected)
        {
            g.setColour (colour::accent.withAlpha (theme::alpha::line));
            g.drawRoundedRectangle (strip.toFloat().reduced (0.5f), radius::md, 1.0f);
            theme::fillRoundRect (g, strip.toFloat().withHeight (3.0f).reduced (6.0f, 0.0f), 1.5f, colour::accent);
        }

        if (headerDragged && headerDragTrack == t)
        {
            g.setColour (colour::accent);
            g.drawRoundedRectangle (strip.toFloat().reduced (0.5f), radius::md, 1.5f);
        }

        // round 190tm (issue #361, FL 2026 live check 12-01): FL's icon row at the strip's foot. "Enable effect slots / view
        // editors": a plug, lit (FL's orange) while the insert's effects play, grey when they are switched off, dim on an
        // insert without effects; "Track latency": a clock, lit while the track has a latency. Plain shapes, no text.
        if (needs (effectSlotsIcon (t).getUnion (latencyIcon (t))))
        {
            const auto hasFx = ! track.effects.empty();
            const auto fxOn = hasFx && track.effectsOn; // (round 190to: FL's per-insert switch; the slots keep their own)
            const auto plugHot = hovered (Part::effectSlots) && hoverTrack == t;
            auto ink = fxOn ? colour::warning : hasFx ? colour::textSecondary : colour::textDisabled.withAlpha (0.55f);
            if (plugHot)
                ink = ink.brighter (0.35f);
            const auto b = effectSlotsIcon (t).toFloat();
            paintPlugIcon (g, b, ink);
            if (plugHot)
            {
                g.setColour (colour::textSecondary.withAlpha (0.6f));
                g.drawRoundedRectangle (b.expanded (1.5f), 3.0f, 1.0f);
            }
            const auto latent = std::abs (trackLatencyMs (engine, t)) >= 0.005 || track.latencyMs != 0.0f;
            const auto clockHot = hovered (Part::latency) && hoverTrack == t;
            auto clockInk = latent ? colour::warning : colour::textSecondary;
            if (clockHot)
                clockInk = clockInk.brighter (0.35f);
            const auto c = latencyIcon (t).toFloat().reduced (2.0f);
            g.setColour (clockInk);
            g.drawEllipse (c, 1.2f);
            const auto m = c.getCentre();
            g.fillRect (m.x - 0.6f, c.getY() + 2.5f, 1.2f, m.y - c.getY() - 2.0f); // the hour hand, up
            g.fillRect (m.x - 0.1f, m.y - 0.6f, c.getWidth() * 0.3f, 1.2f);        // the minute hand, right
        }

        // record arm: the input recording goes through this insert (round 190tm: in FL's icon row, under the clock; round
        // 190to: the Master has it too, FL 2026 raw a09)
        if (t >= 0 && needs (armArea (t).getUnion (inputArea (t))))
        {
            const auto armed = engine.isInsertArmed (t);
            const auto r = armArea (t).toFloat().reduced (2.0f);
            g.setColour (armed ? colour::record : hovered (Part::arm) ? colour::bg5 : colour::bg0);
            g.fillEllipse (r);
            g.setColour (armed ? colour::record.brighter (0.3f) : hovered (Part::arm) ? colour::textSecondary : colour::borderStrong);
            g.drawEllipse (r, 1.0f);
            if (track.recordSafe) // record safe: a slash through the arm button
            {
                g.setColour (colour::textDisabled);
                g.drawLine (r.getX() + 1.0f, r.getBottom() - 1.0f, r.getRight() - 1.0f, r.getY() + 1.0f, 1.2f);
            }

            // the input level (inserts with an audio input source)
            if (t > 0 && track.inputChannel >= 0 && (std::size_t) t < inputLevels.size())
            {
                const auto bar = inputArea (t).toFloat();
                theme::fillRoundRect (g, bar, 1.0f, colour::bg0);
                const auto level = inputLevels[(std::size_t) t];
                const auto fill = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (level, -60.0f) + 60.0f) / 60.0f);
                theme::fillRoundRect (g, bar.withWidth (bar.getWidth() * fill), 1.0f, level >= 0.99f ? colour::record : colour::meterLow);
            }
        }

        // header: number and effect count on one line, the icon under them (FL's place), then the name: on the
        // header's last row (Extra large) or up a column of the strip (round 168h)
        if (needs (juce::Rectangle<int> (x, 0, plateWidth, 18).getUnion (iconArea (t))))
        {
        g.setColour (bandInk);
        g.setFont (font (compactLayout ? 10.0f : type::body, true));
        {
            // round 190qw: centred on the band, moved right just enough to clear the record-arm dot where the centred number
            // would touch it (two-digit numbers on the narrow strips: "20" was drawn over the dot)
            const auto number = t == 0 ? juce::String ("M") : juce::String (t);
            auto box = juce::Rectangle<int> (x, 4, plateWidth, 14);
            const auto textWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), number));
            auto justification = juce::Justification (juce::Justification::centred);
            if (const auto arm = armArea (t); t > 0 && rows().armY < 0 && x + (plateWidth - textWidth) / 2 < arm.getRight() + 2)
            {
                // (and clear of the effects dot narrow strips draw at the band's right; a number that still doesn't fit narrows)
                const auto rightLimit = x + plateWidth - (! track.effects.empty() && sp.fxBadge && plateWidth < 56 ? 8 : 1);
                box = juce::Rectangle<int> (arm.getRight() + 2, 4, textWidth + 2, 14).getIntersection (juce::Rectangle<int>::leftTopRightBottom (x, 4, rightLimit, 18));
                justification = juce::Justification::centredLeft;
            }
            textcache::drawFittedText (g, number, box, justification, 1, 1.0f);
        }

        if (t < (int) foldHead.size() && foldHead[(std::size_t) t]) // round 177a: fold / unfold the group
        {
            const auto folded = mixerops::isFolded (song, t);
            const auto box = foldArea (t).toFloat();
            const auto c = box.getCentre();
            icons::draw (g, Icon::chevronDown,
                         juce::Rectangle<float> (10.0f, 10.0f).withCentre (c).transformedBy (
                             juce::AffineTransform::rotation ((folded ? -1.0f : 1.0f) * juce::MathConstants<float>::halfPi, c.x, c.y)),
                         hovered (Part::fold) ? colour::textPrimary : colour::textSecondary);
        }

        // round 190rs (G-06, FL 2026 pairs/16): an insert linked to a Playlist audio track and without an icon of its own
        // shows LYNX's waveform glyph there, as FL marks the link
        {
            const auto ink = [&] {
                return track.muted ? bandInk.withAlpha (0.5f)
                                   : (track.colour != 0 ? juce::Colour (track.colour) : band).withMultipliedSaturation (0.45f).withBrightness (1.0f);
            };
            if (const auto own = trackicons::iconFor (track.icon); own != trackicons::Icon::none)
                ui::drawTrackIcon (g, own, iconArea (t).toFloat(), ink());
            // (coordinator 11-26, option b: static marks are left out of repaints that don't reach them, e.g. the meters')
            else if (g.clipRegionIntersects (iconArea (t)) && linkedToAudioTrack (song, t))
                ui::drawTrackIconCached (g, trackicons::Icon::audio, iconArea (t).toFloat(), ink()); // (from the picture cache)
        }

        if (! track.effects.empty() && sp.fxBadge)
        {
            const auto on = mixerops::effectsPlaying (song, t); // (round 190to: and the insert's effects switch)
            g.setColour (bandInk.withAlpha (on ? 1.0f : 0.5f)); // (on the band: its ink)
            g.setFont (font (theme::px (9.0f), true));
            if (plateWidth >= 56)
                textcache::drawText (g, "FX" + juce::String ((int) track.effects.size()), x + plateWidth - 26, 4, 23, 13, juce::Justification::centredRight);
            else // narrow strips: a dot at the number's right
                g.fillEllipse ((float) (x + plateWidth) - 7.0f, 8.0f, 4.0f, 4.0f);
        }
        }

        if (needs (nameArea (t).withX (x).withWidth (plateWidth)))
        {
        // FL's name in a light tint of the insert's colour ("KICK" red-pink on the red group; round 190io, FM-31), white
        // where the tint would read below 4.5:1, one size up (FL's 10 px glyphs)
        {
            const auto tint = track.colour != 0 ? lightTint (juce::Colour (track.colour), plate, colour::textPrimary) : colour::textPrimary;
            g.setColour (track.muted ? colour::textDisabled : hovered (Part::header) ? tint.brighter (0.2f) : tint.withAlpha (0.95f));
        }
        g.setFont (labelFont (compactLayout ? 10.0f : type::body, isSelected)); // (round 190je: condensed with FL-style labels on)
        // Online Sessions (round 168a): a plugin of this insert is not installed here, its stand-in render plays (an
        // amber R before the name)
        const auto standIn = engine.insertPlaysStandIn (t);
        // round 190ap: opened without third-party plugins, a plugin of this insert is still off (a grey power tag)
        const auto pluginOff = ! standIn && (engine.insertPluginOff (t) || engine.insertDeactivated (t)); // (round 190op: deactivated too)
        const auto name = lynx::utf8text::toJuce (track.name);
        if (const auto box = nameArea (t); ! sp.verticalName)
        {
            const auto room = box.withTrimmedLeft (standIn || pluginOff ? 16 : 0);
            // (round 190wt, audit W3: "In..t 1" at the default size: a name too wide takes the condensed face first,
            // at the same size; theme::labelFontToFit)
            g.setFont (labelFontToFit (name, compactLayout ? 10.0f : type::body, isSelected, (float) room.getWidth()));
            // (issue #379, round 190ul: FL's middle ellipsis at the box's own width, the glyphs no longer squeezed to 70 %)
            textcache::drawFittedText (g, fitMiddle (name, g.getCurrentFont(), (float) room.getWidth()), room, juce::Justification::centred, 1, 1.0f);
            if (standIn)
                drawStandInTag (g, { (float) box.getX() + 1.0f, (float) box.getY() + 0.5f, 13.0f, 13.0f });
            else if (pluginOff)
                ui::drawPluginOffTag (g, { (float) box.getX() + 1.0f, (float) box.getY() + 0.5f, 13.0f, 13.0f });
        }
        else
        {
            // the name reads bottom to top, as FL's narrow strips do
            auto column = box.reduced (2, 4);
            if (standIn)
            {
                drawStandInTag (g, juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ (float) column.getCentreX(), (float) column.getBottom() - 6.5f }));
                column.removeFromBottom (16);
            }
            else if (pluginOff)
            {
                ui::drawPluginOffTag (g, juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ (float) column.getCentreX(), (float) column.getBottom() - 6.5f }));
                column.removeFromBottom (16);
            }
            juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, (float) column.getCentreX(), (float) column.getCentreY()));
            const auto rotated = juce::Rectangle<int> (column.getHeight(), column.getWidth()).withCentre (column.getCentre());
            g.setFont (labelFontToFit (name, compactLayout ? 10.0f : type::body, isSelected, (float) rotated.getWidth())); // (round 190wt)
            // FL's middle ellipsis ("CUTLAY..idated)", FM-14) at the column's length (issue #379, round 190ul: no longer
            // squeezed to 80 % first)
            textcache::drawFittedText (g, fitMiddle (name, g.getCurrentFont(), (float) rotated.getWidth()), rotated, juce::Justification::centredLeft, 1, 1.0f); // (laid out once: round 173f)
        }

        // FL's narrow strips show the level beside the name too: two thin bars (Wide layouts)
        if (const auto bars = nameBars (t); ! bars.isEmpty())
        {
            theme::fillRoundRect (g, bars.toFloat(), 2.0f, colour::bg0.withAlpha (0.8f));
            if (! cachePainting) // (cached: drawn over the picture, paintMeterLevels)
                paintNameBars (g, t);
        }
        }

        // compensated latency (PDC) on the Master
        if (t == 0 && engine.getLatencySamples() > 0 && ! compactLayout && needs (soloArea (t).withX (x).withWidth (w)))
        {
            const auto ms = 1000.0 * engine.getLatencySamples() / juce::jmax (1.0, engine.getTransport().sampleRate.load());
            g.setColour (colour::textSecondary);
            g.setFont (font (theme::px (10.0f)));
            // (round 190oo PAT-11: when "PDC 13.8 ms" does not fit the spot, "13.8 ms" — the hint names it — instead of
            // a squeezed "PDC 13.8 ..."; the Master has no solo: its spot)
            const auto spot = soloArea (t).withX (x + 30).withWidth (w - 36);
            const auto value = juce::String (ms, 1) + " ms";
            const auto full = "PDC " + value;
            const auto fits = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), full) <= (float) spot.getWidth();
            textcache::drawFittedText (g, fits ? full : value, spot, juce::Justification::centredLeft, 1, 1.0f);
        }

        // pan and stereo separation
        const auto knob = (float) sp.knobSize;
        const auto stereoKnob = sp.stackedKnobs ? knob - 6.0f : 22.0f;
        if (needs (panArea (t).getUnion (stereoArea (t))))
        {
        drawKnob (g, panArea (t).toFloat().withSizeKeepingCentre (knob, knob),
                  engine.getAutomationDisplay().shown (AutomationTarget { AutomationTargetKind::mixerPan, t }, (track.pan + 1.0f) * 0.5f), true,
                  dragging (Part::pan) ? colour::accent : colour::info, hovered (Part::pan) || dragging (Part::pan));
        if (sp.stereoKnob)
            drawKnob (g, stereoArea (t).toFloat().withSizeKeepingCentre (stereoKnob, stereoKnob), // (round 192b: its automation, as the pan's)
                      engine.getAutomationDisplay().shown (AutomationTarget { AutomationTargetKind::mixerStereo, t }, (track.stereo + 1.0f) * 0.5f), true,
                      dragging (Part::stereo) ? colour::accent : colour::knobArc, hovered (Part::stereo) || dragging (Part::stereo));
        // round 190lr (DF-80): FL's polarity and swap icons
        if (const auto inv = invertIcon (t); ! inv.isEmpty())
        {
            const auto ink = [] (bool on, bool over) { return on ? juce::Colour (0xff7ccffe) : juce::Colour (0xffb1b7bb).withAlpha (over ? 1.0f : 0.85f); };
            const auto a = inv.toFloat();
            juce::Path p;
            p.addTriangle (a.getCentreX() - 3.5f, a.getY() + 4.0f, a.getCentreX() + 3.5f, a.getY() + 4.0f, a.getCentreX(), a.getY());
            p.addTriangle (a.getCentreX() - 3.5f, a.getBottom() - 4.0f, a.getCentreX() + 3.5f, a.getBottom() - 4.0f, a.getCentreX(), a.getBottom());
            g.setColour (ink (track.invertPhase, hovered (Part::invert)));
            g.fillPath (p);
            const auto b = swapIcon (t).toFloat();
            juce::Path q;
            q.addTriangle (b.getX() + 1.0f, b.getCentreY(), b.getCentreX() - 1.0f, b.getY() + 1.0f, b.getCentreX() - 1.0f, b.getBottom() - 1.0f);
            q.addTriangle (b.getRight() - 1.0f, b.getCentreY(), b.getCentreX() + 1.0f, b.getY() + 1.0f, b.getCentreX() + 1.0f, b.getBottom() - 1.0f);
            g.setColour (ink (track.swapChannels, hovered (Part::swap)));
            g.fillPath (q);
        }
        }

        // mute and solo
        if (needs (muteArea (t).getUnion (soloArea (t))))
        {
            const auto led = compactLayout ? 10.0f : 12.0f;
            const auto m = muteArea (t).toFloat().withSizeKeepingCentre (led, led);
            g.setColour (muteLed (track.muted));
            if (track.lockState)
                paintLockedLed (g, m); // round 190kn: FL's locked state (Shift+click), an open padlock in the LED's colour
            else
                g.fillEllipse (m);
            if (! track.lockState && (! track.muted || hovered (Part::mute)))
            {
                g.setColour (hovered (Part::mute) ? colour::textSecondary : colour::ledOn.withAlpha (0.25f));
                g.drawEllipse (m.expanded (2.0f), 1.0f);
            }

            if (t > 0)
            {
                const auto s = soloArea (t).toFloat().reduced (2.0f);
                theme::fillRoundRect (g, s, radius::sm, track.solo ? colour::accent : hovered (Part::solo) ? colour::bg5 : colour::bg0);
                g.setColour (track.solo ? colour::onAccent : hovered (Part::solo) ? colour::textPrimary : colour::textSecondary);
                g.setFont (font (type::caption, true));
                textcache::drawText (g, "S", s.toNearestInt(), juce::Justification::centred);
            }
        }

        // meters + fader
        {
            const auto area = faderArea (t);
            const auto meters = meterArea (t);
            const auto fader = faderRail (t);

            for (int ch = 0; ch < 2; ++ch)
            {
                const auto bar = juce::Rectangle<int> (meters.getX() + ch * (sp.meterWidth + 2), meters.getY(), sp.meterWidth, meters.getHeight());
                theme::fillRoundRect (g, bar.toFloat(), 1.5f, colour::bg0);
                if (! cachePainting && ! meterWaveforms) // (cached: the levels are drawn over the picture, paintMeterLevels)
                    paintMeterLevel (g, t, ch, bar);
            }
            if (! cachePainting && meterWaveforms) // round 190lr (DF-60): FL's Waveforms view instead of the two bars
                paintMeterWave (g, t, meters.withWidth (2 * sp.meterWidth + 2));
            // round 190qh: the correlation bar and the peak value box. Round 190rd: with their values in the cached picture
            // too (not drawn over it every frame); a shown value that changes repaints its box in the picture (advanceExtras)
            if (showCorrelation)
                paintCorrelation (g, t);
            if (showPeakValues)
                paintPeakValue (g, t);

            if (hovered (Part::meter))
            {
                g.setColour (colour::textSecondary.withAlpha (0.5f));
                g.drawRect (meters.expanded (1), 1);
            }

            // round 177d: gain reduction of the strip's own dynamics, hanging down from the top (deeper = more)
            if (const auto gr = gainReduction (t); gr >= 0.0f)
            {
                const auto bar = grArea (t);
                g.setColour (colour::bg0.withAlpha (0.6f));
                g.fillRect (bar);
                g.setColour (colour::meterMid);
                g.fillRect (bar.withHeight (juce::roundToInt (gr * (float) bar.getHeight())));
            }

            // the master's dB scale (FL prints it beside the master meter): as many values as fit without overlapping
            if (t == 0)
            {
                const auto scaleFont = font (theme::px (9.0f));
                const auto textHeight = 10.0f;
                const auto left = (float) meters.getRight() + 1.0f;
                g.setFont (scaleFont);

                for (auto db : lynx::meters::scaleMarks ((float) meters.getHeight(), textHeight + 1.0f))
                {
                    const auto y = (float) meters.getBottom() - lynx::meters::scalePosition ((float) db) * (float) meters.getHeight();
                    g.setColour (db == 0 ? colour::textPrimary : colour::textSecondary);
                    g.fillRect (juce::Rectangle<float> (left, y - 0.5f, 2.0f, 1.0f));
                    const auto box = juce::Rectangle<float> (left + 2.0f, y - textHeight * 0.5f, (float) masterScaleWidth - 2.0f, textHeight)
                                         .withY (juce::jlimit ((float) meters.getY(), (float) meters.getBottom() - textHeight, y - textHeight * 0.5f));
                    textcache::drawText (g, (db > 0 ? "+" : "") + juce::String (db), box, juce::Justification::centredRight, false);
                }
            }

            // fader track and 0 dB mark
            const auto railX = (float) fader.getCentreX();
            const auto volume = shownVolume (t); // (its automation's value while it plays: the fader moves, issue #12)
            const auto capY = (float) fader.getBottom() - volume * (float) fader.getHeight();
            theme::fillRoundRect (g, { railX - 2.0f, (float) fader.getY(), 4.0f, (float) fader.getHeight() }, 2.0f, colour::bg0);
            theme::fillRoundRect (g, { railX - 2.0f, capY, 4.0f, juce::jmax (0.0f, (float) fader.getBottom() - capY) }, 2.0f, colour::bg6.brighter (0.15f).withAlpha (track.muted ? 0.4f : 1.0f));
            const auto unityY = (float) fader.getBottom() - unityFader * (float) fader.getHeight();
            g.setColour (colour::textDisabled);
            g.drawHorizontalLine ((int) unityY, (float) fader.getX(), railX - 5.0f);
            g.drawHorizontalLine ((int) unityY, railX + 5.0f, (float) fader.getRight());

            const auto capActive = hovered (Part::fader) || dragging (Part::fader);
            const auto capWidth = juce::jmin ((float) fader.getWidth() + 2.0f, 26.0f);
            const auto cap = juce::Rectangle<float> (capWidth, 12.0f).withCentre ({ railX, capY });
            theme::fillRoundRect (g, cap.translated (0.0f, 1.5f), radius::sm, juce::Colours::black.withAlpha (0.35f));
            // same cap as the LookAndFeel's linear faders
            // FL's fader colours (manual, Mixer › Level faders: "Grey (Default), Green (Selected), Orange (Armed for
            // recording)"; details190if fl-fader-selected-green.png): LYNX's green LED colour and its warning orange
            {
                const auto armedCap = t > 0 && engine.isInsertArmed (t);
                auto capColour = armedCap ? colour::warning : isSelected ? colour::ledOn : juce::Colour (0xffd4d7dd);
                theme::fillRoundRect (g, cap, radius::sm, capActive ? (armedCap || isSelected ? capColour.brighter (0.25f) : juce::Colour (0xffffffff)) : capColour);
            }
            g.setColour ((dragging (Part::fader) ? colour::accent : colour::bg0).withAlpha (0.8f));
            g.fillRect (cap.withSizeKeepingCentre (capWidth - 8.0f, 1.5f));

            // a VCA member (round 177a): a tick where the level that plays sits (the fader times its VCAs)
            if (t > 0 && ! song.vcas.empty())
                if (const auto gain = mixerops::vcaGain (song, t); gain != 1.0f)
                {
                    const auto playing = faderPosition (faderGain (volume) * gain);
                    const auto tickY = (float) fader.getBottom() - playing * (float) fader.getHeight();
                    g.setColour (colour::info);
                    g.fillRect (juce::Rectangle<float> (railX - 7.0f, tickY - 1.0f, 14.0f, 2.0f));
                }

            g.setColour (colour::textSecondary);
            g.setFont (font (type::caption));
            if (sp.dbReadout)
                textcache::drawFittedText (g, faderToDb (volume) + " dB", juce::Rectangle<int> (x, area.getBottom() + 3, plateWidth, 14), juce::Justification::centred, 1, 1.0f);

            // a hardware output target (REA round 156, optional): a small badge at the fader's top right
            if (const auto text = mixeroutput::badge (engine, t); text.isNotEmpty()) // (round 190ya: also the Master channel)
            {
                const auto badgeLeft = (float) meterArea (t).getRight() + 3.0f + (t == 0 ? (float) masterScaleWidth : 0.0f);
                const auto badge = juce::Rectangle<float> (badgeLeft, (float) area.getY(), (float) (x + w - 6) - badgeLeft, 12.0f);
                theme::fillRoundRect (g, badge, 3.0f, colour::bg0.withAlpha (0.85f));
                g.setColour (text.endsWith ("?") ? colour::textDisabled : colour::info);
                g.setFont (font (theme::px (9.0f), true));
                textcache::drawFittedText (g, text, badge.toNearestInt(), juce::Justification::centred, 1, 1.0f);
            }
        }

        // FL's route arrow at the strip's foot (round 190io, design190ia FM-32; FL manual › Routing Iconography): the
        // selected track's downward arrow, a hollow up-arrow where it can send, lit where it sends, greyed where it would
        // loop; the small "Send in use" arrow above it on a track others send into
        if (const auto foot = arrowArea (t); needs (foot))
        {
            const auto state = routearrow::of (song, selected, t);
            const auto c = foot.toFloat().getCentre();
            const auto w = compactLayout ? 9.0f : 11.0f, h = compactLayout ? 7.0f : 8.0f;
            const auto top = (float) foot.getY() + 5.0f;
            juce::Path arrow;
            if (state == routearrow::State::out)
                arrow.addTriangle (c.x - w * 0.5f, top, c.x + w * 0.5f, top, c.x, top + h);
            else
                arrow.addTriangle (c.x - w * 0.5f, top + h, c.x + w * 0.5f, top + h, c.x, top);
            const auto hot = hovered (Part::route);
            switch (state)
            {
                case routearrow::State::out: g.setColour (colour::ledOn); g.fillPath (arrow); break;
                case routearrow::State::routed: g.setColour (hot ? colour::accentHover : colour::accent); g.fillPath (arrow); break;
                case routearrow::State::available:
                    g.setColour (hot ? colour::textPrimary : colour::textSecondary.withAlpha (0.75f));
                    g.strokePath (arrow, juce::PathStrokeType (1.0f, juce::PathStrokeType::mitered));
                    break;
                case routearrow::State::blocked:
                    g.setColour (colour::textDisabled.withAlpha (0.45f));
                    g.strokePath (arrow, juce::PathStrokeType (1.0f, juce::PathStrokeType::mitered));
                    break;
                case routearrow::State::none: break;
            }
            if (state != routearrow::State::none && routearrow::receives (song, t)) // "Send in use"
            {
                juce::Path small;
                small.addTriangle (c.x - 3.0f, top - 1.5f, c.x + 3.0f, top - 1.5f, c.x, top - 4.5f);
                g.setColour (colour::textSecondary);
                g.fillPath (small);
            }
        }

        // issue #154 part 2 (round 190io): the insert's effects under the band, while the view is on
        if (const auto list = insertsArea (t); ! list.isEmpty() && needs (list))
            paintStripInserts (g, t);

        // round 186c's option: the selected insert's sends to deleted inserts, as a greyed dashed chip in its own (empty)
        // route-switch place: the deleted insert's name (or how many); the insert menu's "Disconnected links" acts on them
        if (t == selected && t > 0 && ! song.mixer[(std::size_t) t].lostSends.empty() && needs (routeArea (t)))
        {
            const auto& lost = song.mixer[(std::size_t) t].lostSends;
            const auto r = routeArea (t).toFloat().reduced (0.5f);
            juce::Path outline, dashed;
            outline.addRoundedRectangle (r, radius::sm);
            const float dashes[] = { 2.5f, 2.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (colour::textDisabled);
            g.fillPath (dashed);
            g.setFont (font (theme::px (10.0f)));
            textcache::drawFittedText (g, juce::String::fromUTF8 ("\xc3\x97 ") + (lost.size() == 1 ? lynx::utf8text::toJuce (lost[0].to) : juce::String ((int) lost.size())),
                                       r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 1.0f);
        }

        // routing lane: send switch from the selected insert to this one, and its level knob
        if (selected > 0 && t != selected && selected < tracks && needs (routeArea (t).getUnion (sendArea (t))))
        {
            const auto r = routeArea (t).toFloat();
            const auto on = song.routes (selected, t);
            const auto possible = on || song.canRoute (selected, t);
            const auto feedsSelected = t > 0 && song.routes (t, selected);

            if (possible)
            {
                theme::fillRoundRect (g, r, radius::sm, on ? colour::accent : hovered (Part::route) ? colour::bg5 : colour::bg0);
                if (hovered (Part::route))
                {
                    g.setColour (on ? colour::accentHover : colour::textSecondary);
                    g.drawRoundedRectangle (r.reduced (0.5f), radius::sm, 1.0f);
                }
                g.setColour (on ? colour::onAccent : colour::textSecondary);
                g.setFont (font (theme::px (10.0f), on));
                textcache::drawText (g, (compactLayout ? juce::String() : juce::String::fromUTF8 ("\xe2\x86\x92 ")) + (t == 0 ? juce::String ("M") : juce::String (t)), r.toNearestInt(),
                            juce::Justification::centred);

                // the route's level knob (FL's route knob), on the routes to inserts and to Master
                if (on)
                    drawKnob (g, sendArea (t).toFloat().withSizeKeepingCentre (compactLayout ? 16.0f : 22.0f, compactLayout ? 16.0f : 22.0f),
                              engine.getAutomationDisplay().shown (AutomationTarget { AutomationTargetKind::mixerSend, selected, t },
                                                                   faderPosition (song.routeLevel (selected, t))),
                              false,
                              dragging (Part::send) ? colour::accent : colour::accentHover, hovered (Part::send) || dragging (Part::send));
                // a pre-fader send (LYNX's switch, round 190aq) is marked beside its knob
                if (on && t > 0 && song.sendPre (selected, t))
                {
                    // (its whole text, ending at the knob's left edge: the strip's margin is narrower than "PRE")
                    const auto area = sendArea (t);
                    const auto mark = compactLayout ? juce::String ("P") : tr ("PRE");
                    g.setColour (colour::accentHover);
                    g.setFont (font (theme::px (8.0f), true));
                    const auto width = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), mark) + 2;
                    const auto knobLeft = area.getCentreX() - (compactLayout ? 8 : 11);
                    textcache::drawText (g, mark, juce::Rectangle<int> (knobLeft - width - 1, area.getY(), width, area.getHeight()),
                                         juce::Justification::centredRight, false);
                }
            }
            else if (feedsSelected) // this insert sends into the selected one
            {
                theme::fillRoundRect (g, r, radius::sm, colour::info.withAlpha (0.18f));
                g.setColour (colour::info);
                g.setFont (font (theme::px (10.0f), true));
                textcache::drawText (g, (compactLayout ? juce::String() : juce::String::fromUTF8 ("\xe2\x86\x92 ")) + juce::String (selected), r.toNearestInt(), juce::Justification::centred);
            }
        }
    }
    if (pass == dockOf (0))
    {
        paintCurrentStrip (g); // (round 190mv)
        for (int i = 0; i < (int) vcaXs.size(); ++i)
            paintVcaStrip (g, i);
        if (loudnessOn() && g.clipRegionIntersects (loudnessArea().expanded (3)))
        {
            paintLoudnessPanel (g);
            if (! cachePainting) // (cached: drawn over the picture, paintMeterLevels)
                paintLoudnessValues (g);
        }
        if (showPhase && g.clipRegionIntersects (phaseArea().expanded (3))) // (round 190y1, the same way)
        {
            paintPhasePanel (g);
            if (! cachePainting)
                paintPhaseValues (g);
        }
        if (bedX != hiddenX && g.clipRegionIntersects (bedArea().expanded (3))) // (round 190ya, the same way)
        {
            paintBedPanel (g);
            if (! cachePainting)
                paintBedValues (g);
        }
    }
    paintDividers (pass);
    }

    paintRouting (g);
}

// Wires in the lane under the strips: from the selected insert to where it sends (accent), and from the
// inserts that feed it (blue). The Master output is drawn dimmer.
void MixerStrips::paintRouting (juce::Graphics& g)
{
    using namespace theme;
    const auto& song = engine.getSong();
    const auto tracks = (int) song.mixer.size();

    if (selected <= 0 || selected >= tracks)
        return;

    const auto top = (float) (laneTop() + switchHeight + sendKnobHeight + 3);
    const auto bottom = top + (float) wiresHeight - 2.0f;
    const auto centre = [this] (int t) { return (float) stripX (t) + (float) (stripWidthOf (t) - 4) * 0.5f; };

    auto wire = [&] (int from, int to, juce::Colour c, float thickness) {
        const auto x0 = centre (from), x1 = centre (to);
        juce::Path p;
        p.startNewSubPath (x0, top);
        p.cubicTo (x0, bottom + 2.0f, x1, bottom + 2.0f, x1, top);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (x1 - 2.5f, top - 2.5f, 5.0f, 5.0f);
    };

    const auto& from = song.mixer[(std::size_t) selected];

    for (int t = 1; t < tracks; ++t)
        if (t != selected && song.routes (t, selected))
            wire (t, selected, colour::info.withAlpha (0.85f), 1.5f);

    if (from.toMaster)
        wire (selected, 0, colour::accent.withAlpha (theme::alpha::half), 1.0f);

    for (const auto& send : from.sends)
        if (send.target > 0 && send.target < tracks)
            wire (selected, send.target, colour::accent.withAlpha (theme::alpha::half + (1.0f - theme::alpha::half) * juce::jlimit (0.0f, 1.0f, send.level)), 1.8f);

    g.setColour (colour::accent);
    g.fillEllipse (centre (selected) - 3.0f, top - 3.0f, 6.0f, 6.0f);
}

void MixerStrips::mouseDown (const juce::MouseEvent& e)
{
    if (keyRing) // (round 190zg-b, C-mixer f869ab: a click hides the keyboard's focus ring)
    {
        keyRing = false;
        repaint();
    }
    if (onCurrentStrip (e.getPosition())) // round 190mv: FL's Current track
    {
        currentMouseDown (e);
        return;
    }
    if (const auto i = vcaAt (e.x); i >= 0)
    {
        vcaMouseDown (e, i);
        return;
    }
    if (loudnessOn() && loudnessArea().contains (e.getPosition())) // round 190am: Reset, or the panel's menu
    {
        if (flmods::popup (e.mods))
            showLoudnessMenu();
        else if (loudnessResetArea().contains (e.getPosition()))
            resetLoudness();
        return;
    }
    if (bedX != hiddenX && bedArea().contains (e.getPosition())) // round 190ya: the Master channels' menu
    {
        showBedMenu();
        return;
    }
    if (showPhase && phaseArea().contains (e.getPosition())) // round 190y1: the goniometer button, or the panel's menu
    {
        if (flmods::popup (e.mods))
            showPhaseMenu();
        else if (phaseButtonArea().contains (e.getPosition()))
        {
            setPhaseGoniometer (! phaseGoniometer);
            if (mixeroptions::changed) // (kept in ui-options.txt)
                mixeroptions::changed();
        }
        return;
    }

    const auto t = trackAt (e.x);

    if (t < 0)
        return;

    const auto part = partAt (t, e.getPosition());
    headerDragTrack = -1;
    headerDragged = false;

    // FL's track label: "Can be Middle-clicked ... to rename the track or recolor it" (round 190kn)
    if (part == Part::header && e.mods.isMiddleButtonDown())
    {
        selectTrack (t);
        runMenuItem (tr ("Rename, color and icon..."));
        return;
    }

    if (part == Part::inserts && insertsMouseDown (e, t)) // issue #154 part 2 (round 190io)
        return;

    // round 190ta (the 0.1.33 REA gap-hunt; FL 25.1's change log #19572 "Middle-click on the '+' buttons in the mixer
    // shows the 'Add multiple' window", FL's Help/WhatsNew.htm): the "+" menu's Add multiple...
    if (part == Part::add && e.mods.isMiddleButtonDown())
    {
        if (mixerops::roomForInserts (engine.getSong()) > 0)
            askInsertMultiple (juce::jmax (1, (int) engine.getSong().mixer.size()), true);
        return;
    }

    if (part == Part::add && flmods::popup (e.mods))
    {
        // FL's "+" menu (round 166d [SHOT]): Add one / Add multiple...
        juce::PopupMenu menu;
        const auto count = (int) engine.getSong().mixer.size();
        const auto room = mixerops::roomForInserts (engine.getSong()) > 0;
        menu.addItem (tr ("Add one"), room, false, [this, count] {
            engine.editSong ([count] (Song& s) { mixerops::insertTracks (s, juce::jmax (1, count), 1); });
            revealed.insert (juce::jmax (1, count));
            updateSize();
            selectTrack (juce::jmax (1, count));
        });
        menu.addItem (tr ("Add multiple..."), room, false, [this, count] { askInsertMultiple (juce::jmax (1, count), true); });
        // FL's third item (Tag -1, round 190fl): the number of inserts to have, the new ones at the end. Round 190gw: FL 2026
        // shows it only on THIS "+" (the one after the last strip): AddMixerTracksMenuBeforePopup 0x12a87d0 sets the
        // item's Visible (TQuickMenuItem.Visible's setter 0x840720) to "the menu was not opened from the toolbar's
        // AddTrackAfterSelectedBtn" — LYNX has no such toolbar button, and FL's track / options menus never had the item
        menu.addItem (tr ("Increase number of tracks to..."), room, false, [this] { askInsertCount(); });
        // FL's "Add from state" (REA round 167q: AddMixerTracksMenu, FUN_012a87d0 / FUN_012a83b0)
        juce::PopupMenu fromState;
        for (const auto& f : mixerpresets::all())
            fromState.addItem (f.getFileNameWithoutExtension(), room, false, [this, count, f] {
                if (const auto added = mixerpresets::insertTrack (engine, juce::jmax (1, count), f); added > 0)
                {
                    revealed.insert (added);
                    updateSize();
                    selectTrack (added);
                }
            });
        menu.addSubMenu (tr ("Add from state"), fromState, room && fromState.getNumItems() > 0);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }

    if (part == Part::add)
    {
        if (showUsedOnly) // the first unused insert (hidden) comes back before a new one is added
            if (const auto free = engine.getSong().nextFreeInsert(); free > 0 && isHidden (free))
            {
                revealed.insert (free);
                updateSize();
                selectTrack (free);
                return;
            }
        auto added = (int) engine.getSong().mixer.size();
        engine.editSong ([] (Song& s) {
            if (s.mixer.empty())
                s.mixer = Song::defaultMixer (0);

            if ((int) s.mixer.size() >= maxMixerTracks)
                return;
            auto& track = s.mixer.emplace_back();
            track.name = "Insert " + std::to_string (s.mixer.size() - 1);
            mixerops::giveNewTrackSlots (track); // (FL 2026.2's "Number of effect slots on new mixer tracks", round 190qf)
        });
        if (added < (int) engine.getSong().mixer.size())
        {
            // (round 190mv: with FL's Current track, the new insert took its place and it moved one on)
            if (const auto c = mixerops::currentTrack (engine.getSong()); c > 0)
                added = c - 1;
            revealed.insert (added); // shown even while unused
            updateSize();
            selectTrack (added);
        }
        return;
    }

    if ((part == Part::fold || part == Part::tab) && ! flmods::popup (e.mods))
    {
        // round 177a: fold / unfold the group; Alt: every group (to the state this one takes)
        const auto all = e.mods.isAltDown();
        engine.editSong ([t, all] (Song& s) {
            const auto folded = mixerops::toggleFold (s, t);
            if (all)
                mixerops::foldAll (s, folded);
        });
        updateSize();
        repaint();
        return;
    }

    if (part == Part::arm)
    {
        if (flmods::popup (e.mods)) // FL: "Record <insert> to" (round 167a); the input box keeps the input menu
            mixerinput::chooseRecordTo (engine, t);
        else
        {
            mixerinput::toggleArm (engine, t, this);
            // round 190qh (D2-MX12, a LYNX extra): on a strip of a multi-selection, the other selected inserts follow
            if (const auto armed = engine.isInsertArmed (t); selection.size() > 1 && std::binary_search (selection.begin(), selection.end(), t))
                for (const auto other : selection)
                    if (other > 0 && other != t && other < (int) engine.getSong().mixer.size() && engine.isInsertArmed (other) != armed)
                        engine.setInsertArmed (other, armed);
        }
        repaint();
        return;
    }

    if (part == Part::input)
    {
        mixerinput::showMenu (engine, t, this);
        return;
    }

    // round 190tm (issue #361, FL 2026 live check 12-01): FL's "Enable effect slots / view editors": a click switches the
    // insert's effects off or on (the Effects panel's FX switch, the same state and undo step), a right-click opens or
    // closes their editors; "Track latency": FL's latency menu (either button)
    if (part == Part::effectSlots)
    {
        if (flmods::popup (e.mods))
            insertActions (t).toggleAllWindows();
        else if (! engine.getSong().mixer[(std::size_t) t].effects.empty()) // (FL: a click on an empty insert's plug does nothing, 190to a07)
        {
            // round 190to (item 96): FL's per-insert flag (one undo step, FL's "enable/disable effect plugins"); each slot
            // keeps its own switch
            const auto on = ! mixerops::effectsOn (engine.getSong(), t);
            engine.editSong (undonames::Action::effectsSwitch, [t, on] (Song& song) { mixerops::setEffectsOn (song, t, on); });
        }
        repaint();
        return;
    }
    if (part == Part::latency)
    {
        trackLatencyMenu (engine, t).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (latencyIcon (t))));
        return;
    }

    // round 190qh (D2-MX2, Pro Tools' Alt+C as a gesture): Alt+click on a meter (or a peak value box) clears every meter
    if ((part == Part::meter || peakValueArea (t).contains (e.getPosition())) && e.mods.isAltDown() && ! flmods::popup (e.mods)
        && ! flmods::ctrl (e.mods))
    {
        resetAllMeters();
        ui::postHint ({ tr ("Every meter's clip light and peak hold cleared"), {}, false, false }, 2000);
        return;
    }
    if (peakValueArea (t).contains (e.getPosition()) && ! flmods::popup (e.mods)) // round 190qh (D2-VF5): a click resets it
    {
        if ((std::size_t) t < peakHeld.size())
            peakHeld[(std::size_t) t] = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            if (const auto i = (std::size_t) t * 2 + (std::size_t) ch; i < levels.size())
                levels[i].resetClip();
        repaint (meterArea (t).expanded (2).getUnion (peakValueArea (t)));
        return;
    }
    if (part == Part::meter && ! flmods::popup (e.mods)) // clears the clip latch and the peak hold, and selects (as FL)
    {
        for (int ch = 0; ch < 2; ++ch)
            if (const auto i = (std::size_t) t * 2 + (std::size_t) ch; i < levels.size())
                levels[i].resetClip();
        repaint (meterArea (t).expanded (2));
    }

    if (part == Part::route && flmods::popup (e.mods))
    {
        showSendMenu (t);
        return;
    }

    if (part == Part::send)
    {
        const auto from = selected;
        if (flmods::popup (e.mods))
        {
            juce::PopupMenu menu;
            const auto spec = specFor (Part::send, t);
            menu.addSectionHeader (spec.name + ": " + spec.text (valueOf (Part::send, t)));
            ui::addValueItems (menu, *this, &engine, spec, valueOf (Part::send, t), [this, t] (double v) { setValue (Part::send, t, v); });
            menu.addSeparator();
            addPreFaderItem (menu, from, t);
            menu.addItem (t == 0 ? tr ("Remove the route to Master") : tr ("Remove this send"),
                          [this, from, t] { engine.editSong ([from, t] (Song& s) { s.setRoute (from, t, false); }); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }

        if (ui::isResetClick (e))
        {
            setValue (Part::send, t, unityFader); // 0 dB
            showTip (Part::send, t, true);
            return;
        }

        dragPart = Part::send;
        dragTrack = t;
        drag.begin (e, valueOf (Part::send, t));
        showTip (Part::send, t, false);
        return;
    }

    // FL's mute switch (manual "Mixer › Mute Switch", round 190kn): Ctrl+right-click = Unmute All, Alt+click = solo the
    // track with every track routed to and from it, Shift+click = Lock/Unlock State
    if (part == Part::mute && e.mods.isRightButtonDown() && flmods::ctrl (e.mods))
    {
        engine.editSong ([] (Song& s) { mixerops::unmuteAll (s); });
        ui::postHint ({ tr ("Un-mute all: every mixer track unmuted and every solo cleared (locked tracks keep their state)") /* round 190xt: FL's spelling, one in LYNX */, {}, false, false }, 3000);
        return;
    }
    if (part == Part::mute && e.mods.isAltDown() && ! flmods::popup (e.mods) && t > 0)
    {
        engine.editSong ([t] (Song& s) { mixerops::soloSelected (s, { t }, true); });
        return;
    }
    if (part == Part::mute && e.mods.isShiftDown() && ! flmods::popup (e.mods))
    {
        engine.editSong ([t] (Song& s) { mixerops::toggleLockState (s, t); });
        const auto locked = t < (int) engine.getSong().mixer.size() && engine.getSong().mixer[(std::size_t) t].lockState;
        ui::postHint ({ locked ? tr ("State locked: a solo elsewhere doesn't silence this track (Shift+click again to unlock)")
                               : tr ("State unlocked"), {}, false, false }, 3000);
        repaint (muteArea (t).expanded (3));
        return;
    }
    if (part == Part::mute && (flmods::popup (e.mods) || flmods::ctrl (e.mods))) // solo on the same LED
    {
        soloExclusive (t);
        return;
    }

    if (part == Part::route)
    {
        // the selection is the send source: don't change it. FL (round 170b, REA FUN_012aa110): the arrow acts on every
        // selected track; Ctrl = route to this track only, Shift = sidechain, Ctrl+Shift = sidechain only.
        const auto from = selected;
        const auto sources = selection;
        using K = mixerops::RouteKind;
        if (flmods::ctrl (e.mods) || e.mods.isShiftDown())
        {
            routeSelection (t, flmods::ctrl (e.mods) ? (e.mods.isShiftDown() ? K::sidechainOnly : K::routeOnly) : K::sidechain);
            return;
        }
        const auto on = engine.getSong().routes (from, t);
        if (! on && t > 0 && explainLoopingRoutes (engine.getSong(), sources, { t }).nothingToDo())
            return;
        engine.editSong ([sources, t, on] (Song& s) { mixerops::switchSelectedRoute (s, sources, t, ! on); });

        if (! on && engine.getSong().routes (from, t)) // just enabled (at 0 dB): dragging adjusts the level, like the route knob
        {
            dragPart = Part::send;
            dragTrack = t;
            drag.begin (e, unityFader);
        }
        return;
    }

    if ((part == Part::body || part == Part::header || part == Part::meter) && ! flmods::popup (e.mods) && flmods::ctrl (e.mods) && t > 0)
    {
        // FL (round 170b, REA FUN_012c5800 / FUN_012c5f60): Ctrl+click (and drag across the strips) selects the tracks
        // from here to the mouse, alone; Ctrl+Shift adds them to the selection, or removes them when the click starts
        // on a selected track
        selectAnchor = t;
        selectAdding = ! e.mods.isShiftDown() || ! std::binary_search (selection.begin(), selection.end(), t);
        selectBase.clear();
        if (e.mods.isShiftDown())
            selectBase = selection;
        // LYNX extra (issue #163, owner 2026-11-14; FL has no Ctrl+click toggle): with Ctrl alone the press waits; a drag
        // onto another strip does FL's range from here, a release on this strip adds / removes it
        ctrlClickPending = ! e.mods.isShiftDown();
        if (! ctrlClickPending)
            dragSelectTo (t);
        return;
    }

    if ((part == Part::body || part == Part::header || part == Part::meter) && ! flmods::popup (e.mods) && e.mods.isShiftDown() && t > 0)
    {
        auto s = selection;
        {
            s.clear();
            for (int i = juce::jmin (selected, t); i <= juce::jmax (selected, t); ++i)
                s.push_back (i);
        }

        setSelection (s, std::find (s.begin(), s.end(), t) != s.end() ? t : s.front());
        return;
    }

    // a plain click on a track outside the selection selects only it; inside, the group stays
    if (! std::binary_search (selection.begin(), selection.end(), t))
        setSelection ({ t }, t);
    else if (selected != t)
        setSelection (selection, t);

    if (part == Part::pan || part == Part::fader || part == Part::stereo)
    {
        if (flmods::popup (e.mods))
        {
            ui::showValueMenu (*this, &engine, specFor (part, t), valueOf (part, t),
                               [this, part, t] (double v) { setValue (part, t, v); });
            return;
        }

        if (ui::isResetClick (e))
        {
            setValue (part, t, specFor (part, t).defaultValue);
            showTip (part, t, true);
            return;
        }
    }

    if (flmods::popup (e.mods))
    {
        showMenu (t);
        return;
    }

    const auto& track = engine.getSong().mixer[(std::size_t) t];
    // round 190qh (D2-MX12, a LYNX extra like the faders and pans that already move together): a switch clicked on a
    // strip of a multi-selection sets every selected strip to the clicked one's new state
    const auto group = selection.size() > 1 && std::binary_search (selection.begin(), selection.end(), t) ? selection : std::vector<int> { t };
    auto setAll = [this, &group] (bool MixerTrack::*field, bool on, bool inserts) {
        engine.editSong ([&group, field, on, inserts] (Song& s) {
            for (const auto g : group)
                if (g >= (inserts ? 1 : 0) && g < (int) s.mixer.size())
                    s.mixer[(std::size_t) g].*field = on;
        });
        if (onSwitchesChanged)
            onSwitchesChanged();
    };

    switch (part)
    {
        case Part::mute:
            setAll (&MixerTrack::muted, ! track.muted, false);
            return;

        case Part::invert: // round 190lr (DF-80)
            setAll (&MixerTrack::invertPhase, ! track.invertPhase, false);
            return;

        case Part::swap:
            setAll (&MixerTrack::swapChannels, ! track.swapChannels, false);
            return;

        case Part::solo:
            setAll (&MixerTrack::solo, ! track.solo, true);
            return;

        case Part::header:
            if (t > 0)
                headerDragTrack = t; // dragging sideways reorders
            return;

        case Part::stereo:
            dragPart = part;
            dragTrack = t;
            dragStartValue = track.stereo;
            drag.begin (e, dragStartValue);
            groupStart.clear();
            showTip (part, t, false);
            return;

        case Part::pan:
        case Part::fader:
            dragPart = part;
            dragTrack = t;
            dragStartValue = part == Part::pan ? track.pan : track.volume;

            groupStart.clear();
            groupGrab = dragStartValue;
            if (selection.size() > 1) // the selected strips follow, keeping their offsets
                for (auto s : selection)
                    if (s != t && s < (int) engine.getSong().mixer.size())
                        groupStart.push_back ({ s, part == Part::pan ? engine.getSong().mixer[(std::size_t) s].pan
                                                                      : engine.getSong().mixer[(std::size_t) s].volume });

            if (part == Part::fader && ! flmods::ctrl (e.mods)) // a press on the rail steps the fader towards the mouse
            {
                const auto area = faderRail (t);
                const auto capY = area.getBottom() - track.volume * (float) area.getHeight();

                if (std::abs ((float) e.y - capY) > 9.0f)
                {
                    pressRail (t, e.y);
                    showTip (part, t, false);
                    return;
                }
            }

            drag.begin (e, dragStartValue);
            showTip (part, t, false);
            return;

        case Part::arm:
        case Part::effectSlots:
        case Part::latency:
        case Part::route:
        case Part::send:
        case Part::meter:
        case Part::body:
        case Part::none:
        case Part::add:
            return;
    }
}

void MixerStrips::dragSelectTo (int t)
{
    const auto count = (int) engine.getSong().mixer.size();
    if (selectAnchor < 1 || count < 2)
        return;
    t = juce::jlimit (1, count - 1, t);
    std::set<int> s (selectBase.begin(), selectBase.end());
    for (int i = juce::jmin (selectAnchor, t); i <= juce::jmax (selectAnchor, t); ++i)
    {
        if (isHidden (i) && i != t && i != selectAnchor)
            continue;
        if (selectAdding)
            s.insert (i);
        else
            s.erase (i);
    }
    if (s.empty())
        s.insert (t);
    // the track under the mouse becomes the current one (FL); when removing, a track that stays selected
    auto primary = t;
    if (! s.count (primary))
        primary = s.count (selected) ? selected : *s.rbegin();
    setSelection ({ s.begin(), s.end() }, primary);
}

void MixerStrips::pressRail (int strip, int mouseY)
{
    railStrip = strip;
    railMouseY = mouseY;
    railPressMs = juce::Time::getMillisecondCounterHiRes();
    stepRailOnce();
    railSteps = 1;
    railRepeat.startTimer (16); // (a poll: the steps themselves follow the time since the press)
}

float MixerStrips::railTarget (int strip) const
{
    const auto rail = faderRail (strip);
    return juce::jlimit (0.0f, 1.0f, (float) (rail.getBottom() - railMouseY) / (float) rail.getHeight());
}

void MixerStrips::stepHeldRail()
{
    if (! railRepeat.isTimerRunning()) // (a direct call, as the offscreen check makes: one step)
    {
        stepRailOnce();
        return;
    }
    // the repeat stops as soon as the button is up, even before the release reaches us
    if (! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
    {
        railRepeat.stopTimer();
        return;
    }
    const auto due = faderRailStepsForHold ((int) (juce::Time::getMillisecondCounterHiRes() - railPressMs));
    for (int guard = 0; railSteps < due && guard < 64; ++guard, ++railSteps)
        stepRailOnce();
}

void MixerStrips::stepRailOnce()
{
    const auto& song = engine.getSong();
    if (railStrip <= vcaStrip (0))
    {
        const auto i = -2 - railStrip;
        if (i < (int) song.vcas.size())
        {
            setVcaLevel (i, faderRailStepTowards (song.vcas[(std::size_t) i].level, railTarget (railStrip)));
            ui::showValueTip (*this, faderRail (railStrip), vcaSpec (i).text (vcaShownLevel (i)));
        }
    }
    else if (railStrip >= 0 && railStrip < (int) song.mixer.size())
    {
        setValue (Part::fader, railStrip, faderRailStepTowards (song.mixer[(std::size_t) railStrip].volume, railTarget (railStrip)));
        showTip (Part::fader, railStrip, false);
    }
}

void MixerStrips::mouseDrag (const juce::MouseEvent& e)
{
    if (insertsMouseDrag (e)) // issue #154 part 2: an effect dragged in / between the strips' lists
        return;
    if (railStrip != railNone) // the cap goes on towards where the mouse is now
    {
        railMouseY = e.y;
        return;
    }

    if (selectAnchor > 0)
    {
        if (const auto t = trackAt (juce::jlimit (0, getWidth() - 1, e.x)); t >= 0 && ! (ctrlClickPending && t == selectAnchor))
        {
            ctrlClickPending = false;
            dragSelectTo (t);
        }
        return;
    }

    if (headerDragTrack > 0)
    {
        if (! headerDragged && std::abs (e.getDistanceFromDragStartX()) < 6)
            return;

        headerDragged = true;
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        const auto count = (int) engine.getSong().mixer.size();
        const auto target = trackAt (e.x);
        if (target < 1 || target >= count)
            return;

        for (int guard = 0; guard < count && selected != target; ++guard)
            if (! moveSelected (target < selected ? -1 : 1))
                break;

        headerDragTrack = selected;
        repaint();
        return;
    }

    if (dragVca >= 0)
    {
        setVcaLevel (dragVca, drag.update (e, vcaSpec (dragVca)));
        ui::showValueTip (*this, faderRail (vcaStrip (dragVca)), vcaSpec (dragVca).text (vcaShownLevel (dragVca)));
        return;
    }

    if (dragPart == Part::none)
        return;

    const auto t = dragTrack;

    setValue (dragPart, t, drag.update (e, specFor (dragPart, t)));
    showTip (dragPart, t, false);
}

ui::ValueSpec MixerStrips::specFor (Part part, int t) const
{
    const auto& song = engine.getSong();
    const auto nameOf = [&song] (int track) {
        return track >= 0 && track < (int) song.mixer.size() ? lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name) : juce::String();
    };
    const auto name = nameOf (t);

    if (part == Part::pan)
    {
        auto spec = ui::panSpec (name + " - " + tr ("Pan"));
        spec.pixelsForRange = 150.0;
        spec.target = AutomationTarget { AutomationTargetKind::mixerPan, t };
        return spec;
    }

    if (part == Part::stereo)
    {
        // round 190zc (C-automation a324c5): automatable, as FL's knob (FL 0x1FC2); its menu has the automation items
        auto spec = stereoSpec (name + " - " + tr ("Stereo separation"));
        spec.target = AutomationTarget { AutomationTargetKind::mixerStereo, t };
        return spec;
    }

    if (part == Part::send)
    {
        auto spec = sendSpec (nameOf (selected) + juce::String::fromUTF8 (" \xe2\x86\x92 ") + name + " - "
                              + (t == 0 ? tr ("Level to Master") : engine.getSong().sendPre (selected, t) ? tr ("Send level (pre-fader)") : tr ("Send level")));
        spec.target = AutomationTarget { AutomationTargetKind::mixerSend, selected, t }; // automatable (issue #12)
        return spec;
    }

    auto spec = ui::faderSpec (name + " - " + tr ("Volume"), unityFader);
    spec.pixelsForRange = juce::jmax (60, faderRail (juce::jmax (0, t)).getHeight());
    spec.target = AutomationTarget { AutomationTargetKind::mixerVolume, t };
    return spec;
}

double MixerStrips::valueOf (Part part, int t) const
{
    const auto& song = engine.getSong();
    const auto& track = song.mixer[(std::size_t) t];

    if (part == Part::send)
    {
        return faderPosition (song.routeLevel (selected, t));
    }

    return part == Part::pan ? track.pan : part == Part::stereo ? track.stereo : track.volume;
}

void MixerStrips::setValue (Part part, int t, double value)
{
    if (t < 0 || t >= (int) engine.getSong().mixer.size())
        return;

    if (part == Part::send)
    {
        const auto from = selected;
        engine.editSong ([from, t, v = faderGain ((float) value)] (Song& s) { s.setRouteLevel (from, t, v); });
        return;
    }

    if (part == Part::stereo)
    {
        engine.editLevels ([t, v = (float) value] (Song& s) { s.mixer[(std::size_t) t].stereo = v; });
        return;
    }

    // during a drag of a selected strip, the other selected strips move by the same amount
    const auto delta = (float) value - groupGrab;
    const auto group = dragTrack == t && dragPart == part ? groupStart : std::vector<std::pair<int, float>> {};

    if (part == Part::pan)
        engine.editLevels ([t, v = (float) value, group, delta] (Song& s) {
            s.mixer[(std::size_t) t].pan = v;
            for (auto [other, start] : group)
                if (other < (int) s.mixer.size())
                    s.mixer[(std::size_t) other].pan = juce::jlimit (-1.0f, 1.0f, start + delta);
        });
    else if (part == Part::fader)
        engine.editLevels ([t, v = (float) value, group, delta] (Song& s) {
            s.mixer[(std::size_t) t].volume = v;
            for (auto [other, start] : group)
                if (other < (int) s.mixer.size())
                    s.mixer[(std::size_t) other].volume = juce::jlimit (0.0f, 1.0f, start + delta);
        });
}

void MixerStrips::setSelection (std::vector<int> tracks, int primary)
{
    const auto count = (int) engine.getSong().mixer.size();
    tracks.erase (std::remove_if (tracks.begin(), tracks.end(), [count] (int t) { return t < 0 || t >= count; }), tracks.end());
    primary = juce::jlimit (0, juce::jmax (0, count - 1), primary);
    tracks.push_back (primary);
    std::sort (tracks.begin(), tracks.end());
    tracks.erase (std::unique (tracks.begin(), tracks.end()), tracks.end());
    selection = tracks;
    const auto changed = primary != selected;
    selected = primary;
    keepSelectionShown();
    repaint();
    publishCurrentSource();

    if (changed && onSelectionChanged)
        onSelectionChanged (selected);
}

bool MixerStrips::moveSelected (int delta)
{
    auto moved = selection;
    bool ok = false;
    engine.editSongStructural ([&] (Song& s) { ok = mixerops::moveTracks (s, moved, delta); });

    if (ok)
        setSelection (moved, juce::jlimit (1, (int) engine.getSong().mixer.size() - 1, selected + (delta < 0 ? -1 : 1)));

    return ok;
}

// FL's "Delete" on the selected mixer tracks (round 186c; REA FUN_012a5b60, FL 2026 checked by hand): an error while
// audio is being recorded; "Delete tracks|This will |delete| %d selected mixer track(s). Are you sure?" (Yes / No and
// "Remember my choice": a remembered Yes skips it, No is never remembered; Settings › General › Manage messages shows
// it again); then, when a Playlist audio / instrument track is linked to one of them, "Playlist tracks" with "Delete
// tracks and channels" / "Unlink tracks and channels" / "Cancel" (nothing remembered). One undo step.
void MixerStrips::deleteTracks (std::vector<int> tracks)
{
    const auto count = (int) engine.getSong().mixer.size();
    // (round 190my: FL's Current track can't be deleted — its Delete is greyed, Del passes it by)
    tracks.erase (std::remove_if (tracks.begin(), tracks.end(), [count, &song = engine.getSong()] (int t) {
                      return t < 1 || t >= count || mixerops::isCurrentTrack (song, t);
                  }), tracks.end());
    if (tracks.empty())
        return;

    if (engine.isRecording() && ! engine.getArmedInserts().empty())
    {
        showFlMessage ({ tr ("Error"), tr ("It isn't possible to delete mixer tracks during audio recording."), { tr ("OK") }, false }, nullptr);
        return;
    }

    juce::Component::SafePointer<MixerStrips> safe (this);
    auto run = [safe, tracks] (mixerops::LinkedPlaylistTracks linked) {
        if (safe == nullptr)
            return;
        int deleted = 0;
        safe->engine.backupBeforeEdit (false); // round 190yw: FL's backup first (FUN_012a5b60 -> FUN_011ff450)
        safe->engine.editSongStructural ([&tracks, linked, &deleted] (Song& s) { deleted = mixerops::deleteTracks (s, tracks, linked, MixerStrips::keepLostLinks); });
        // issue #221 (round 190ng): with only the used inserts shown, the blank insert that takes a deleted one's number
        // stays hidden (it looked as if Del did nothing) and the selection goes to a shown insert
        safe->revealed = mixerops::revealedAfterDelete (safe->revealed, tracks);
        const auto first = mixerops::selectionAfterDelete (safe->engine.getSong(), safe->revealed, *std::min_element (tracks.begin(), tracks.end()),
                                                          MixerStrips::showUsedOnly);
        safe->setSelection ({ first }, first);
        ui::postHint ({ deleted == 1 ? tr ("Deleted 1 mixer track") : tr ("Deleted {0} mixer tracks", { juce::String (deleted) }), {}, false, false }, 3000);
    };
    auto confirmed = [safe, tracks, run] {
        if (safe == nullptr)
            return;
        if (mixerops::playlistTracksLinkedTo (safe->engine.getSong(), tracks).empty())
        {
            run (mixerops::LinkedPlaylistTracks::unlink);
            return;
        }
        showFlMessage ({ tr ("Playlist tracks"),
                         tr ("One or more mixer tracks that will be deleted are connected to instrument/audio tracks.") + "\n"
                             + tr ("Do you want to unlink the tracks and channels or delete them?"),
                         { tr ("Delete tracks and channels"), tr ("Unlink tracks and channels"), tr ("Cancel") }, false },
                       [run] (int button, bool) {
                           if (button == 1)
                               run (mixerops::LinkedPlaylistTracks::deleteToo);
                           else if (button == 2)
                               run (mixerops::LinkedPlaylistTracks::unlink);
                       });
    };

    if (! messages::shown ("DeleteMixerTrack"))
    {
        confirmed();
        return;
    }
    // (FL marks "delete" in its accent colour: the |bars| of its own string)
    showFlMessage ({ tr ("Delete tracks"), tr ("This will |delete| {0} selected mixer track(s). Are you sure?", { juce::String ((int) tracks.size()) }),
                     { tr ("Yes"), tr ("No") }, true },
                   [confirmed] (int button, bool remember) {
                       if (button != 1)
                           return;
                       if (remember)
                           messages::setShown ("DeleteMixerTrack", false);
                       confirmed();
                   });
}

// FL's Mixer menu › "Trim unused tracks" (round 190jv; REA FUN_012a6920 → FUN_012a65c0 / FUN_0127bcc0, removal by
// FUN_012a5280 with flags 0x11, docs/analise/REA_rodada190jv.md): "Remove unused tracks|Select the mixer track types to be
// removed." with two exclusive choices ("Unlinked tracks only" ticked) and OK / Cancel; then, when at least one track
// would go, "Remove unused tracks|This will |delete| %d unused mixer track(s). Are you sure?" (Yes / No and Remember my
// choice: FL's message 0x33 "TrimUnusedMixerTracks", File/Data). With none FL does nothing (LYNX: a hint). FL refuses the
// whole trim while a plugin has "side routing"; LYNX renumbers those references, so it never refuses (MixerOps.h).
void MixerStrips::trimUnusedTracks()
{
    juce::Component::SafePointer<MixerStrips> safe (this);
    FlMessage ask { tr ("Remove unused tracks"), tr ("Select the mixer track types to be removed."), { tr ("OK"), tr ("Cancel") }, false };
    ask.options = { tr ("Unlinked tracks only"), tr ("Unlinked and non-empty tracks") };
    ask.icon = juce::MessageBoxIconType::WarningIcon;
    showFlOptions (ask, [safe] (int button, int option) {
        if (safe == nullptr || button != 1)
            return;
        const auto mode = option == 1 ? mixerops::TrimUnused::unlinkedAndNonEmpty : mixerops::TrimUnused::unlinkedOnly;
        const auto count = (int) mixerops::unusedTracks (safe->engine.getSong(), mode).size();
        if (count == 0)
        {
            ui::postHint ({ tr ("No unused mixer tracks"), {}, false, false }, 3000);
            return;
        }
        auto run = [safe, mode] {
            if (safe == nullptr)
                return;
            int removed = 0;
            safe->engine.backupBeforeEdit (true); // round 190yw: FL's backup first (a risky edit, REA_rodada190jv step 6)
            safe->engine.editSongStructural ([&removed, mode] (Song& s) { removed = mixerops::trimUnusedTracks (s, mode); });
            safe->revealed.clear(); // (their numbers moved)
            // FL keeps the selected number, the last track when it is past the end now (FUN_0128fa20)
            const auto at = juce::jlimit (0, (int) safe->engine.getSong().mixer.size() - 1, safe->selected);
            safe->setSelection ({ at }, at);
            ui::postHint ({ removed == 1 ? tr ("Removed 1 unused insert") : tr ("Removed {0} unused inserts", { juce::String (removed) }), {}, false, false }, 3000);
        };
        if (! messages::shown ("TrimUnusedMixerTracks"))
        {
            run();
            return;
        }
        showFlMessage ({ tr ("Remove unused tracks"), tr ("This will |delete| {0} unused mixer track(s). Are you sure?", { juce::String (count) }),
                         { tr ("Yes"), tr ("No") }, true },
                       [run] (int button, bool remember) {
                           if (button != 1)
                               return;
                           if (remember)
                               messages::setShown ("TrimUnusedMixerTracks", false);
                           run();
                       });
    });
}

void MixerStrips::linkSelectedChannels (bool startingHere)
{
    const auto channels = engine.getSelectedChannels();
    if (startingHere && channels.size() < 2) // (issue #357: FL's item is greyed with one channel and its key does nothing)
        return;
    engine.editSong ([channels, t = selected, startingHere] (Song& s) { mixerops::linkChannels (s, channels, t, startingHere); });
}

void MixerStrips::selectLinkedChannels()
{
    const auto channels = mixerops::channelsOn (engine.getSong(), selected);

    if (! channels.empty())
        engine.setChannelSelection (channels, channels.front());
}

void MixerStrips::soloExclusive (int t)
{
    if (t <= 0)
        return;

    // solo only this track; again on the only soloed track clears the solo
    engine.editSong ([t] (Song& s) {
        const auto alone = s.mixer[(std::size_t) t].solo
                           && std::none_of (s.mixer.begin() + 1, s.mixer.end(), [&] (const MixerTrack& m) { return &m != &s.mixer[(std::size_t) t] && m.solo; });
        for (std::size_t i = 1; i < s.mixer.size(); ++i)
            s.mixer[i].solo = ! alone && (int) i == t;
    });
}

void MixerStrips::routeSelection (int t, mixerops::RouteKind kind)
{
    using K = mixerops::RouteKind;
    int linked = 0;
    if (t > 0 && explainLoopingRoutes (engine.getSong(), selection, { t }).nothingToDo())
        return;
    engine.editSong ([sources = selection, t, kind, &linked] (Song& s) {
        mixerops::routeSelectedTo (s, sources, t, kind);
        if (t >= 0 && t < (int) s.mixer.size())
            for (const auto& fx : s.mixer[(std::size_t) t].effects)
                linked += std::find (sources.begin(), sources.end(), fx.sidechain) != sources.end() ? 1 : 0;
    });
    if ((kind == K::sidechain || kind == K::sidechainOnly) && t > 0 && linked == 0)
        // (round 170h: in the hint bar, not a box — FL says nothing here; adding the compressor links it)
        ui::postHint ({ tr ("Sidechain") + ": " + tr ("The link was made; add a compressor to this insert to use it."), {} }, 6000);
}

// LYNX's pre-fader switch of a send (round 190aq; FL's sends are post-fader, the default): a ticked item in the send
// knob's and the route arrow's menus. The route to Master has none.
void MixerStrips::addPreFaderItem (juce::PopupMenu& menu, int from, int t)
{
    const auto& song = engine.getSong();
    if (t <= 0 || from <= 0 || ! song.routes (from, t))
        return;
    const auto pre = song.sendPre (from, t);
    menu.addItem (tr ("Pre-fader send (not moved by this track's fader)"), true, pre,
                  [this, from, t, pre] { engine.editSong ([from, t, pre] (Song& s) { s.setSendPre (from, t, ! pre); }); });
}

void MixerStrips::showSendMenu (int t)
{
    if (selected <= 0 || selected == t)
        return;
    buildSendMenu (t).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

juce::PopupMenu MixerStrips::buildSendMenu (int t)
{
    const auto& song = engine.getSong();
    const auto from = selected;

    const auto fromName = lynx::utf8text::toJuce (song.mixer[(std::size_t) from].name);
    juce::PopupMenu menu;
    const auto sources = (int) std::count_if (selection.begin(), selection.end(), [t] (int x) { return x > 0 && x != t; });
    menu.addSectionHeader ((sources > 1 ? tr ("{0} selected tracks", { juce::String (sources) }) : fromName)
                           + juce::String::fromUTF8 (" \xe2\x86\x92 ") + lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name));
    // FL's route arrow menu (round 168s, issue #32 [SHOT] r168s c_f10): route / route only / sidechain / sidechain only
    const auto on = song.routes (from, t);
    const auto can = on || song.canRoute (from, t);
    using K = mixerops::RouteKind;
    // FL (round 170b, REA FUN_012aca70): every item acts on all the selected tracks, not only the current one
    auto route = [this, t] (K kind) { routeSelection (t, kind); };
    menu.addItem (tr ("Route to this track"), can && ! on, false, [route] { route (K::route); });
    menu.addItem (tr ("Route to this track only"), can, false, [route] { route (K::routeOnly); });
    menu.addSeparator();
    menu.addItem (tr ("Sidechain to this track"), t > 0 && can, false, [route] { route (K::sidechain); });
    menu.addItem (tr ("Sidechain to this track only"), t > 0 && can, false, [route] { route (K::sidechainOnly); });
    if (on)
    {
        menu.addSeparator();
        addPreFaderItem (menu, from, t);
        menu.addItem (t == 0 ? tr ("Remove the route to Master") : tr ("Remove this send"),
                      [this, from, t] { engine.editSong ([from, t] (Song& s) { s.setRoute (from, t, false); }); });
    }
    return menu;
}

void MixerStrips::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // issue #254 (round 190ou): a notch of the horizontal wheel (a tilt wheel, a second wheel) scrolls the strips one
    // insert sideways, as in FL 2026 (Thief: three notches, three inserts), wherever the mouse is over them
    if (! flmods::ctrl (e.mods) && ! e.mods.isAltDown())
        if (const auto w = flmods::normalisedWheel (wheel); gesture::horizontalWheelNotch (w.deltaX, w.deltaY, w.isSmooth, e.mods.isShiftDown()) != 0)
        {
            const auto notch = gesture::horizontalWheelNotch (w.deltaX, w.deltaY, w.isSmooth, false);
            if (auto* view = findParentComponentOfClass<juce::Viewport>())
            {
                const auto room = juce::jmax (0, getWidth() - view->getViewWidth());
                view->setViewPosition (juce::jlimit (0, room, view->getViewPositionX() + notch * spec().stripWidth), view->getViewPositionY());
            }
            return;
        }

    if (const auto i = vcaAt (e.x); i >= 0 && ! ui::wheelScrolling() && ui::wheelTurnsKnobs (e) && vcaPartAt (i, e.getPosition()) == Part::fader)
    {
        if (const auto v = ui::wheelValue (engine.getSong().vcas[(std::size_t) i].level, e, wheel, vcaSpec (i)))
        {
            setVcaLevel (i, *v);
            ui::flashValueTip (*this, faderRail (vcaStrip (i)), vcaSpec (i).text (*v));
        }
        return;
    }

    if (! e.mods.isShiftDown() && insertsWheel (e, wheel.deltaY)) // issue #154 part 2: a long effects list scrolls
        return;

    const auto t = trackAt (e.x);

    if (t > 0 && t < (int) engine.getSong().mixer.size() && e.mods.isShiftDown())
        if (const auto part = partAt (t, e.getPosition()); part == Part::body || part == Part::header)
        {
            if (! std::binary_search (selection.begin(), selection.end(), t))
                setSelection ({ t }, t);
            moveSelected ((wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX) > 0.0f ? -1 : 1);
            return;
        }

    // (a spin that is scrolling the strips goes on scrolling over the faders and knobs, round 169c)
    // (issue #302, round 190sr: and only when the wheel may turn knobs; else it scrolls the strips)
    if (t >= 0 && t < (int) engine.getSong().mixer.size() && ! ui::wheelScrolling() && ui::wheelTurnsKnobs (e))
        if (const auto part = partAt (t, e.getPosition()); part == Part::pan || part == Part::fader || part == Part::stereo || part == Part::send)
        {
            if (const auto v = ui::wheelValue (valueOf (part, t), e, wheel, specFor (part, t)))
            {
                setValue (part, t, *v);
                showTip (part, t, true);
            }
            return;
        }

    ui::noteWheelScroll(); // the wheel scrolls the strips (the viewport)
    juce::Component::mouseWheelMove (e, wheel);
}

ui::Hint MixerStrips::hintAt (juce::Point<int> p)
{
    if (dragVca >= 0)
        return vcaHint (dragVca, p);
    if (onCurrentStrip (p) && dragPart == Part::none) // (round 190mv)
    {
        if (const auto arm = currentArmArea(); ! arm.isEmpty() && arm.expanded (1).contains (p)) // (round 190to)
        {
            ui::Hint h;
            const auto c = mixerops::currentTrack (engine.getSong());
            h.text = tr ("Current") + " - " + mixerinput::armHint (engine, c > 0 ? c : -1);
            h.hasMenu = true;
            return h;
        }
        return currentHint();
    }
    if (const auto i = vcaAt (p.x); i >= 0 && dragPart == Part::none)
        return vcaHint (i, p);
    if (showPhase && dragPart == Part::none && phaseArea().contains (p)) // round 190y1
    {
        ui::Hint h;
        h.hasMenu = true;
        h.text = phaseButtonArea().contains (p)
                     ? tr ("Show or hide the goniometer")
                     : tr ("Stereo correlation of the Master: +1 = mono, 0 = wide or unrelated, -1 = out of phase (it cancels in mono). "
                           "Goniometer: a vertical line is mono, a horizontal one out of phase.");
        h.value = tr ("Correlation") + " " + phaseShownText;
        return h;
    }
    if (loudnessOn() && dragPart == Part::none && loudnessArea().contains (p))
    {
        ui::Hint h;
        h.hasMenu = true;
        if (loudnessResetArea().contains (p))
            h.text = tr ("Start the loudness measurement again");
        else
        {
            h.text = tr ("Loudness of the Master: S = short-term (3 s), I = integrated since the last reset (LUFS), TP = true peak (dBTP)");
            // round 190xv (pro audit C34): the momentary loudness and the loudness range too (shown as rows when they fit)
            h.text << "  " << tr ("M = momentary (400 ms, LUFS), LRA = loudness range (LU)");
            h.value = "M " + juce::String (formatLoudness (loudnessShown.momentary)) + "  S " + juce::String (formatLoudness (loudnessShown.shortTerm))
                      + "  I " + juce::String (formatLoudness (loudnessShown.integrated)) + "  LRA " + juce::String (formatLoudness (loudnessShown.range))
                      + "  TP " + juce::String (formatLoudness (loudnessShown.truePeak));
        }
        return h;
    }
    const auto active = dragPart == Part::pan || dragPart == Part::fader || dragPart == Part::stereo || dragPart == Part::send;
    const auto t = active ? dragTrack : trackAt (p.x);
    const auto& song = engine.getSong();
    ui::Hint h;

    if (t < 0 || t >= (int) song.mixer.size())
    {
        if (t == (int) song.mixer.size())
            h.text = tr ("Add a mixer insert");
        return h;
    }

    const auto part = active ? dragPart : partAt (t, p);
    const auto name = lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name);
    const auto gesture = ui::valueGestures();

    // round 190qh: the peak value box and the correlation bar (LYNX extras)
    if (! active && peakValueArea (t).contains (p))
    {
        h.text = name + " - " + tr ("Highest peak since the last reset  [LMB] reset  [Alt]+[LMB] reset every meter");
        return h;
    }
    if (! active && correlationArea (t).expanded (0, 1).contains (p))
    {
        h.text = name + " - " + tr ("Stereo correlation: +1 = mono, 0 = wide, below 0 = out of phase (mono playback loses sound)");
        h.value = juce::String (shownCorrelation (t), 2);
        return h;
    }

    // the channels that play into this insert (FL shows them by the insert; LYNX in the hint)
    auto feeds = [&song, t, tracks = (int) song.mixer.size()] {
        juce::StringArray names;
        for (const auto& c : song.channels)
            if (juce::jlimit (0, tracks - 1, c.mixerTrack) == t)
                names.add (lynx::utf8text::toJuce (c.name));
        if (names.isEmpty())
            return juce::String();
        const auto shown = names.size() > 6 ? names[0] + ", " + names[1] + ", " + names[2] + " +" + juce::String (names.size() - 3)
                                            : names.joinIntoString (", ");
        return "   " + tr ("Channels: {0}", { shown });
    };
    // FL's "Track latency compensation" label (REA round 165f-mixer): the manual latency and the bypass, when set
    auto latency = [&song, t] {
        const auto& track = song.mixer[(std::size_t) t];
        juce::String text;
        if (track.latencyMs != 0.0f)
            text << "   " << tr ("Track latency: {0}", { (track.latencyMs > 0.0f ? "+" : "") + juce::String (track.latencyMs, 2) + " ms" });
        if (track.latencyBypass == LatencyBypass::always)
            text << "   " << tr ("Bypass track latency compensation") << ": " << tr ("Always");
        else if (track.latencyBypass == LatencyBypass::whenRecordingOrStopped)
            text << "   " << tr ("Bypass track latency compensation") << ": " << tr ("When recording or not playing");
        return text;
    };

    switch (part)
    {
        case Part::fader:
            if (const auto note = vcaNote (t); note.isNotEmpty())
            {
                h = ui::valueHint (specFor (part, t), valueOf (part, t), gesture);
                h.text << "   " << note;
                return h;
            }
            return ui::valueHint (specFor (part, t), valueOf (part, t), gesture);
        case Part::pan:
        case Part::stereo:
        case Part::send:
            return ui::valueHint (specFor (part, t), valueOf (part, t), gesture);
        case Part::mute:
            h.text = name + " - " + tr ("Click: mute.  Right-click or Ctrl+click: solo.  Alt+click: solo with its routes.  Shift+click: lock the state.  Ctrl+right-click: unmute all");
            if (song.mixer[(std::size_t) t].lockState)
                h.value = tr ("State locked");
            break;
        case Part::arm: h.text = name + " - " + mixerinput::armHint (engine, t); h.hasMenu = true; break;
        case Part::effectSlots: // (round 190tm, #361: FL's hint and its value)
        {
            const auto& fx = song.mixer[(std::size_t) t].effects;
            h.text = name + " - " + tr ("Enable effect slots / view editors");
            h.hasMenu = true;
            if (! fx.empty())
                h.value = mixerops::effectsOn (song, t) ? tr ("On") : tr ("Off");
            break;
        }
        case Part::latency:
        {
            h.text = name + " - " + tr ("Track latency");
            h.hasMenu = true;
            if (const auto ms = trackLatencyMs (engine, t); std::abs (ms) >= 0.005)
                h.value = juce::String (ms, 2) + " ms";
            break;
        }
        case Part::input: h.text = name + " - " + tr ("Input level of this insert's audio input  [LMB] choose the input"); h.hasMenu = true; break;
        case Part::solo: h.text = name + " - " + tr ("Solo"); break;
        case Part::invert: h.text = name + " - " + tr ("Reverse polarity"); h.value = song.mixer[(std::size_t) t].invertPhase ? tr ("On") : tr ("Off"); break;
        case Part::swap: h.text = name + " - " + tr ("Swap left and right"); h.value = song.mixer[(std::size_t) t].swapChannels ? tr ("On") : tr ("Off"); break;
        case Part::meter:
        {
            h.text = name + " - " + tr ("Peak meter (left/right) with peak hold  [LMB] selects the track and clears the clip light  [Alt]+[LMB] clears every meter");
            // FL: "hovering your cursor over most peak meters will show the value at the pointer position" (round 190kn)
            const auto m = meterArea (t);
            const auto pos = juce::jlimit (0.0f, 1.0f, (float) (m.getBottom() - p.y) / (float) juce::jmax (1, m.getHeight()));
            const auto db = meterscale::dbAtPosition (pos, meterscale::current()); // (FL's format, as its output meter: "-7.19dB 0.44")
            h.value = juce::String (db, 2) + " dB  " + juce::String (juce::Decibels::decibelsToGain (db), 2);
            break;
        }
        case Part::route: h.text = name + " - " + tr ("Route the selected inserts to this one (drag after enabling: level). Ctrl+click: this track only, Shift: sidechain, Ctrl+Shift: sidechain only, right-click: menu"); h.hasMenu = true; break;
        case Part::add: h.text = tr ("Add a mixer insert"); break;
        case Part::inserts: // issue #154 part 2 (round 190io); FL's Extra large list has no dots (round 190jd)
            if (const auto loading = loadingInsertAt (t, p); loading.isNotEmpty()) // (round 192a2)
                h.text = loading;
            else
                h.text = name + " - " + (flInsertList() ? tr ("Insert effects: [LMB] opens one  drag: reorder or onto another strip, [Ctrl] copies  [RMB] slot menu  [Wheel] scrolls") : tr ("Insert effects: [LMB] opens one  [LMB] on its dot: bypass  drag: reorder or onto another strip, [Ctrl] copies  [RMB] slot menu  [Wheel] scrolls"));
            h.hasMenu = true;
            break;
        case Part::fold:
            h.text = name + " - " + (mixerops::isFolded (song, t) ? tr ("Unfold this group  [Alt]+[LMB] all groups")
                                                                : tr ("Fold this group to its bus strip, or to a slim tab  [Alt]+[LMB] all groups"));
            break;
        case Part::tab:
            h.text = tr ("Folded group: {0} ({1} inserts)  [LMB] unfold", { name, juce::String ((int) mixerops::groupOf (song, t).size()) });
            break;
        case Part::header:
            h.text = name + " - " + tr ("[LMB] selects  [Ctrl]+[LMB] or [Ctrl]+[Shift]+[LMB] adds or removes  [Ctrl] drag across: range  [LMB] drag sideways reorders  [RMB] insert menu") + feeds() + latency();
            h.hasMenu = true;
            if (engine.insertPlaysStandIn (t))
                h.text = name + " - " + tr ("Stand-in: a plugin of this insert is not installed on this PC, a render of its sound plays (the plugins' settings are kept)");
            else if (engine.insertPluginOff (t)) // round 190ap
                h.text = name + " - " + tr ("A plugin of this insert is switched off: the project was opened without third-party plugins (its settings are kept; File › Switch plugins back on...)");
            if (engine.insertDeactivated (t)) // round 190op (P4)
                h.text = name + " - " + tr ("Deactivated: its effects are unloaded and it carries silence (its settings are kept; [RMB] › Reactivate)");
            break;
        case Part::body:
        case Part::none:
            h.text = name + " - " + trKeys ("Click selects the insert (Ctrl+click or Ctrl+Shift+click: add or remove, Ctrl+drag across: range), right-click opens its menu; {0}/{1} moves the selection", { ui::keytext::action ("mixer.moveLeft"), ui::keytext::action ("mixer.moveRight") }) + feeds() + latency();
            h.hasMenu = true;
            break;
    }

    return h;
}

void MixerStrips::mouseUp (const juce::MouseEvent& e)
{
    if (insertsMouseUp (e)) // issue #154 part 2
        return;
    railRepeat.stopTimer();
    railStrip = railNone;

    if (headerDragged)
        setMouseCursor (juce::MouseCursor::NormalCursor);

    if (dragPart != Part::none || headerDragged || dragVca >= 0)
        repaint();
    dragVca = -1;

    if (ctrlClickPending && selectAnchor > 0)
    {
        // the LYNX Ctrl+click toggle (the last selected track stays: the mixer always has one)
        auto s = selection;
        const auto t = selectAnchor;
        if (const auto it = std::lower_bound (s.begin(), s.end(), t); it != s.end() && *it == t)
        {
            if (s.size() > 1)
                s.erase (it);
        }
        else
            s.insert (std::lower_bound (s.begin(), s.end(), t), t);
        const auto primary = std::binary_search (s.begin(), s.end(), t) ? t : (std::binary_search (s.begin(), s.end(), selected) ? selected : s.back());
        setSelection (s, primary);
    }
    ctrlClickPending = false;
    headerDragTrack = -1;
    headerDragged = false;
    selectAnchor = -1;
    selectBase.clear();
    dragPart = Part::none;
    dragTrack = -1;
    drag.end();
    ui::hideValueTip();
    ui::clearPostedHint();
}

void MixerStrips::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto i = vcaAt (e.x); i >= 0)
    {
        if (vcaPartAt (i, e.getPosition()) == Part::fader)
            setVcaLevel (i, unityFader);
        return;
    }

    const auto t = trackAt (e.x);

    if (t < 0 || t >= (int) engine.getSong().mixer.size())
        return;

    const auto part = partAt (t, e.getPosition());

    if (part == Part::fader || part == Part::pan || part == Part::stereo || part == Part::send)
    {
        setValue (part, t, specFor (part, t).defaultValue);
        showTip (part, t, true);
    }
}

void MixerStrips::keepSelectionShown()
{
    if (! showUsedOnly)
        return;
    const auto wasHidden = std::any_of (selection.begin(), selection.end(), [this] (int t) { return revealed.count (t) == 0 && isHidden (t); })
                           || (revealed.count (selected) == 0 && isHidden (selected));
    if (wasHidden) // (selected from the Channel Rack, a menu or the keyboard: its strip comes back)
        updateSize();
}

// #225 (round 190nq): the previous / next shown mixer track (FL's Left / Right), for MixerComponent::selectTrack
int MixerStrips::neighbourOf (int delta) const
{
    const auto count = (int) engine.getSong().mixer.size();
    return mixerops::neighbourTrack (count, selected, delta, [this] (int t) { return showUsedOnly && revealed.count (t) == 0 && isHidden (t); });
}

void MixerStrips::selectTrack (int track)
{
    selected = juce::jlimit (0, juce::jmax (0, (int) engine.getSong().mixer.size() - 1), track);
    selection = { selected };
    keepSelectionShown();
    repaint();
    publishCurrentSource();

    if (onSelectionChanged)
        onSelectionChanged (selected);
}

namespace
{
// The 3 knobs of each band of the track's built-in EQ (gain, frequency, width).
class TrackEqEditor final : public juce::Component
{
public:
    TrackEqEditor (AudioEngine& e, int t)
        : engine (e),
          track (t)
    {
        const juce::String bands[] = { tr ("Low"), tr ("Mid"), tr ("High") };
        const auto& eq = engine.getSong().mixer[(std::size_t) track].eq;

        for (int b = 0; b < 3; ++b)
        {
            titles[(std::size_t) b].setText (bands[b], juce::dontSendNotification);
            titles[(std::size_t) b].setJustificationType (juce::Justification::centred);
            addAndMakeVisible (titles[(std::size_t) b]);

            auto& gain = knobs[(std::size_t) b][0];
            setup (gain, -18.0, 18.0, 0.1, " dB", eq.gainDb[(std::size_t) b]);
            gain.setDoubleClickReturnValue (true, 0.0);

            auto& hz = knobs[(std::size_t) b][1];
            setup (hz, 10.0, 16000.0, 1.0, " Hz", eq.hz[(std::size_t) b]);
            hz.setSkewFactorFromMidPoint (1000.0);

            auto& width = knobs[(std::size_t) b][2];
            setup (width, 0.0, 1.0, 0.01, "", eq.width[(std::size_t) b]);
            width.setTooltip (b == 1 ? tr ("Peak width (Q)") : tr ("Shelf slope"));
        }

        setSize (3 * 90, 3 * 74 + 24);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto header = area.removeFromTop (20);

        for (int b = 0; b < 3; ++b)
        {
            titles[(std::size_t) b].setBounds (header.removeFromLeft (90));
            auto column = area.removeFromLeft (90);

            for (auto& k : knobs[(std::size_t) b])
                k.setBounds (column.removeFromTop (74));
        }
    }

private:
    void setup (juce::Slider& s, double lo, double hi, double step, const char* suffix, float value)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        s.setRange (lo, hi, step);
        s.setTextValueSuffix (suffix);
        s.setValue (value, juce::dontSendNotification);
        s.onValueChange = [this] { apply(); };
        addAndMakeVisible (s);
    }

    void apply()
    {
        TrackEq eq;

        for (std::size_t b = 0; b < 3; ++b)
        {
            eq.gainDb[b] = (float) knobs[b][0].getValue();
            eq.hz[b] = (float) knobs[b][1].getValue();
            eq.width[b] = (float) knobs[b][2].getValue();
        }

        engine.editSong ([t = track, eq] (Song& s) {
            if (t < (int) s.mixer.size())
                s.mixer[(std::size_t) t].eq = eq;
        });
    }

    AudioEngine& engine;
    int track;
    std::array<juce::Label, 3> titles;
    std::array<std::array<juce::Slider, 3>, 3> knobs; // [band][gain, frequency, width]
};
} // namespace

void MixerStrips::showTrackEq (int t)
{
    auto editor = std::make_unique<TrackEqEditor> (engine, t);
    juce::CallOutBox::launchAsynchronously (std::move (editor), getScreenBounds().withSize (10, 10).translated (getMouseXYRelative().x, getMouseXYRelative().y), nullptr);
}

namespace
{
juce::File mixerStatesFolder()
{
    return lynx::platform::documentsFolder().getChildFile ("LYNX/Mixer states");
}

std::unique_ptr<juce::FileChooser>& mixerStateChooser()
{
    static std::unique_ptr<juce::FileChooser> chooser;
    return chooser;
}

// --- FL's track latency menu (REA round 165f-mixer: DelayMenu, FUN_012ae090 / FUN_012ad520 / FUN_012acd30) ---------

double sampleRateOf (const AudioEngine& engine)
{
    return juce::jmax (1.0, engine.getTransport().sampleRate.load());
}

// The track's latency in the current PDC plan (its output: inputs + effects + manual), in ms
double trackLatencyMs (const AudioEngine& engine, int t)
{
    const auto& plan = engine.getPdcPlan();
    return t >= 0 && t < (int) plan.outLat.size() ? 1000.0 * plan.outLat[(std::size_t) t] / sampleRateOf (engine) : 0.0;
}

// FL's label: "(none)" or "<ms> ms / <samples> smp" of the manual latency
juce::String manualLatencyText (const AudioEngine& engine, const MixerTrack& track)
{
    if (track.latencyMs == 0.0f)
        return tr ("(none)");
    const auto samples = manualLatencySamples (track, sampleRateOf (engine));
    return (track.latencyMs > 0.0f ? "+" : "") + juce::String (track.latencyMs, 2) + " ms / " + (samples > 0 ? "+" : "") + juce::String (samples) + " smp";
}

void setTrackLatency (AudioEngine& engine, int t, double ms)
{
    if (t < 0 || t >= (int) engine.getSong().mixer.size() || ! std::isfinite (ms))
        return;
    const auto v = (float) juce::jlimit ((double) -maxTrackLatencyMs, (double) maxTrackLatencyMs, ms);
    engine.editSong ([t, v] (Song& s) { s.mixer[(std::size_t) t].latencyMs = v; });
}

// "Set in ms / samples / beats": FL's input box, the value in that unit (FUN_012ad520)
void askTrackLatency (AudioEngine& engine, int t, int unit)
{
    const auto& track = engine.getSong().mixer[(std::size_t) t];
    const auto rate = sampleRateOf (engine);
    const auto bpm = juce::jmax (1.0, engine.getSong().bpm);
    const juce::String units[] = { tr ("Latency (ms)"), tr ("Latency (samples)"), tr ("Latency (beats)") };
    const auto value = unit == 0 ? juce::String (track.latencyMs, 2)
                     : unit == 1 ? juce::String (manualLatencySamples (track, rate))
                                 : juce::String (track.latencyMs * bpm / 60000.0, 6);
    auto* w = new juce::AlertWindow (tr ("Track latency"),
                                     tr ("Positive: the other tracks wait for this one (it plays earlier). Negative: this track is delayed."),
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("v", value, units[juce::jlimit (0, 2, unit)]);
    w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &engine, t, unit, rate, bpm] (int result) {
        if (result != 1)
            return;
        const auto text = w->getTextEditorContents ("v").trim().replaceCharacter (',', '.');
        if (! text.containsAnyOf ("0123456789"))
            return;
        const auto v = text.getDoubleValue();
        setTrackLatency (engine, t, unit == 0 ? v : unit == 1 ? v * 1000.0 / rate : v * 60000.0 / bpm);
    }), true);
}

juce::PopupMenu trackLatencyMenu (AudioEngine& engine, int t)
{
    const auto& song = engine.getSong();
    const auto& track = song.mixer[(std::size_t) t];
    juce::PopupMenu menu;
    // FL's hint "^Track latency": "<x>ms (auto) <y>ms (manual)"
    // auto = the plan's latency without the manual part, in samples (no ms rounding left over when no plugin has any)
    const auto total = trackLatencyMs (engine, t);
    const auto rate = sampleRateOf (engine);
    const auto autoMs = total - 1000.0 * lynx::manualLatencySamples (track, rate) / rate;
    menu.addSectionHeader (tr ("Latency {0} ms (auto {1} ms, manual {2} ms)",
                               { juce::String (total, 2), juce::String (std::abs (autoMs) < 0.005 ? 0.0 : autoMs, 2), juce::String (track.latencyMs, 2) }));
    menu.addItem (tr ("Reset"), track.latencyMs != 0.0f, false, [&engine, t] { setTrackLatency (engine, t, 0.0); });
    menu.addItem (tr ("Set in ms..."), [&engine, t] { askTrackLatency (engine, t, 0); });
    menu.addItem (tr ("Set in samples..."), [&engine, t] { askTrackLatency (engine, t, 1); });
    menu.addItem (tr ("Set in beats..."), [&engine, t] { askTrackLatency (engine, t, 2); });
    {
        // FL's "Set from": the tracks whose latency is not zero; this track's total becomes theirs (FUN_012acd30)
        juce::PopupMenu from;
        for (int o = 0; o < (int) song.mixer.size(); ++o)
        {
            const auto ms = trackLatencyMs (engine, o);
            if (o == t || std::abs (ms) < 0.005)
                continue;
            const auto name = o == 0 ? tr ("Master") : juce::String (o) + " " + lynx::utf8text::toJuce (song.mixer[(std::size_t) o].name);
            from.addItem (name + "  (" + juce::String (ms, 2) + " ms)", [&engine, t, o] {
                const auto manual = (double) engine.getSong().mixer[(std::size_t) t].latencyMs + trackLatencyMs (engine, o) - trackLatencyMs (engine, t);
                if (manual < 0.0)
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Track latency"),
                                                            tr ("The delay introduced by this mixer track is higher than the delay introduced by the source "
                                                                "mixer track. Set a make-up latency on the source track instead."));
                else
                    setTrackLatency (engine, t, manual);
            });
        }
        menu.addSubMenu (tr ("Set from"), from, from.getNumItems() > 0);
    }
    menu.addSeparator();
    menu.addItem (tr ("Compensate for master latency"), track.outputChannel >= 0, track.compensateMasterLatency, [&engine, t] {
        engine.editSong ([t] (Song& s) { s.mixer[(std::size_t) t].compensateMasterLatency = ! s.mixer[(std::size_t) t].compensateMasterLatency; });
    });
    if (t > 0)
    {
        menu.addSectionHeader (tr ("Bypass track latency compensation"));
        const std::pair<const char*, LatencyBypass> modes[] = { { TR_NOOP ("Never"), LatencyBypass::never },
                                                                 { TR_NOOP ("Always"), LatencyBypass::always },
                                                                 { TR_NOOP ("When recording or not playing"), LatencyBypass::whenRecordingOrStopped } };
        for (const auto& [label, mode] : modes)
            menu.addItem (tr (label), true, track.latencyBypass == mode, [&engine, t, mode = mode] {
                engine.editSong ([t, mode] (Song& s) { s.mixer[(std::size_t) t].latencyBypass = mode; });
            });
    }
    return menu;
}
} // namespace

bool loadMixerTrackState (AudioEngine& engine, int track, const juce::File& file, bool asNewInsert)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size())
        return false;
    if (asNewInsert)
        return mixerpresets::insertTrack (engine, juce::jmax (1, track + 1), file) > 0;
    return mixerpresets::loadOnTracks (engine, { track }, file);
}

namespace mixerpresets
{
juce::Array<juce::File> folders()
{
    // FL's browser folder 0x3f8 (REA round 167q, FUN_009db5b0): "Presets\Mixer presets" of the user data folder and
    // "Data\Patches\Mixer presets" of the installation
    const auto fl = findFlStudio();
    juce::Array<juce::File> out;
    if (fl.userData.isDirectory())
        out.add (fl.userData.getChildFile ("Presets").getChildFile ("Mixer presets"));
    if (fl.installDir.isDirectory())
        out.add (fl.installDir.getChildFile ("Data").getChildFile ("Patches").getChildFile ("Mixer presets"));
    out.add (mixerStatesFolder());
    out.removeIf ([] (const juce::File& f) { return ! f.isDirectory(); });
    return out;
}

juce::Array<juce::File> all()
{
    juce::Array<juce::File> files;
    for (const auto& folder : folders())
        for (const auto& f : folder.findChildFiles (juce::File::findFiles, true, juce::String ("*.fst;*") + ProjectFile::mixerTrackStateExtension))
            files.add (f);
    std::stable_sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) {
        return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0;
    });
    return files;
}

static std::vector<std::uint8_t> bytesOf (const juce::File& file)
{
    juce::MemoryBlock data;
    if (file.getSize() > 64 * 1024 * 1024 || ! file.loadFileAsData (data))
        return {};
    const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
    return { bytes, bytes + data.getSize() };
}

bool isMixerPreset (const juce::File& file)
{
    if (file.hasFileExtension (ProjectFile::mixerTrackStateExtension))
        return true;
    if (! file.hasFileExtension ("fst"))
        return false;
    for (auto p = file.getParentDirectory(); p != juce::File() && p.getParentDirectory() != p; p = p.getParentDirectory())
        if (p.getFileName().equalsIgnoreCase ("Mixer presets"))
            return true;
    const auto bytes = bytesOf (file);
    return flp::looksLikeMixerPreset (bytes);
}

std::optional<MixerTrack> read (const juce::File& file)
{
    if (file.hasFileExtension ("fst"))
    {
        FlpImportOptions options;
        options.roots = findFlStudioRoots();
        options.fileExists = [] (const std::string& path) { return platform::localFile (path).existsAsFile(); };
        options.readFile = [] (const std::string& path) { return bytesOf (platform::localFile (path)); };
        return mixerTrackFromFlPreset (bytesOf (file), options);
    }
    juce::String error;
    auto state = ProjectFile::mixerTrackStateFromJson (file.loadFileAsString(), error);
    if (state && state->name.empty())
        state->name = file.getFileNameWithoutExtension().toStdString();
    return state;
}

bool loadOnTracks (AudioEngine& engine, const std::vector<int>& tracks, const juce::File& file)
{
    const auto state = read (file);
    if (! state)
        return false;
    // FL's mixer presets restore the track's name and colour (WhatsNew); LYNX's states keep the track's own
    const auto takeName = file.hasFileExtension ("fst") && ! state->name.empty();
    bool any = false;
    engine.editSongBesideLoads ([&] (Song& s) {
        for (const auto t : tracks)
            if (t >= 0 && t < (int) s.mixer.size())
            {
                ProjectFile::applyMixerTrackState (s.mixer[(std::size_t) t], *state, takeName);
                any = true;
            }
    });
    return any;
}

int insertTrack (AudioEngine& engine, int at, const juce::File& file)
{
    auto state = read (file);
    if (! state)
        return -1;
    if (state->name.empty())
        state->name = file.getFileNameWithoutExtension().toStdString();
    at = juce::jlimit (1, (int) engine.getSong().mixer.size(), at);
    bool ok = false;
    engine.editSongBesideLoads ([&] (Song& s) {
        ok = mixerops::insertTrack (s, at);
        if (ok)
            ProjectFile::applyMixerTrackState (s.mixer[(std::size_t) at], *state, true);
    });
    return ok ? at : -1;
}
} // namespace mixerpresets

// issue #232 stage 2 (round 190nz): Copy / Paste mixer track state (the File submenu), within one window and between
// LYNX SHARE windows (ui/WindowClipboard.h); this window's own copy until another window copies something newer
static std::vector<MixerTrack>& copiedTrackStates()
{
    static std::vector<MixerTrack> states;
    return states;
}

// round 190qt: the copied states came from a project of an FL trial save (Song::flTrialSaved); a paste passes it on
static bool& copiedTrackStatesTrial()
{
    static bool trial = false;
    return trial;
}

static void copyTrackStates (AudioEngine& engine, std::vector<int> tracks)
{
    std::sort (tracks.begin(), tracks.end());
    std::vector<MixerTrack> states;
    const auto& song = engine.getSong();
    for (const auto t : tracks)
        if (t >= 0 && t < (int) song.mixer.size())
        {
            auto state = song.mixer[(std::size_t) t];
            windowclip::captureMixerTrack (engine, t, state);
            states.push_back (std::move (state));
        }
    if (states.empty())
        return;
    copiedTrackStates() = states;
    copiedTrackStatesTrial() = song.flTrialSaved;
    crossclipboard::Payload copy;
    copy.kind = crossclipboard::Kind::mixerTracks;
    copy.mixerTracks = std::move (states);
    copy.flTrialSaved = song.flTrialSaved;
    windowclip::publish (std::move (copy));
}

static bool canPasteTrackStates()
{
    return ! copiedTrackStates().empty() || windowclip::hasIncoming (crossclipboard::Kind::mixerTracks);
}

// One state: every target gets it. Several: the first target and the tracks after it get them in order (or the selected
// tracks, when as many are selected).
static void pasteTrackStates (AudioEngine& engine, std::vector<int> targets)
{
    const auto incoming = windowclip::incoming (crossclipboard::Kind::mixerTracks);
    const auto& states = incoming ? incoming->mixerTracks : copiedTrackStates();
    const bool trial = incoming ? incoming->flTrialSaved : copiedTrackStatesTrial();
    std::sort (targets.begin(), targets.end());
    if (states.empty() || targets.empty())
        return;
    engine.editSongBesideLoads ([&] (Song& s) {
        if (trial) // (round 190qt: content from an FL trial save keeps the mark, never the reverse)
            s.flTrialSaved = true;
        const auto count = (int) s.mixer.size();
        for (std::size_t i = 0; i < (states.size() == 1 ? targets.size() : states.size()); ++i)
        {
            const auto t = states.size() == 1 ? targets[i] : targets.size() == states.size() ? targets[i] : targets.front() + (int) i;
            if (t >= 0 && t < count)
                ProjectFile::applyMixerTrackState (s.mixer[(std::size_t) t], states[states.size() == 1 ? 0 : i], true);
        }
    });
    if (incoming)
        ui::postHint ({ windowclip::pastedFrom (*incoming) }, 2500);
}

bool saveMixerTrackState (AudioEngine& engine, int track, const juce::File& file)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size())
        return false;
    engine.capturePluginStates(); // the plugins' current settings go into the state
    file.getParentDirectory().createDirectory();
    return safewrite::replaceWithText (file, ProjectFile::mixerTrackStateToJson (engine.getSong().mixer[(std::size_t) track]));
}

// FL's "Auto-create audio clip" (round 167a [SHOT s28–s37]): the rendered files go on the Playlist, one undo step
void placeRenderedTracks (AudioEngine& engine, const std::vector<juce::File>& files, const exportopts::Options& options)
{
    std::vector<mixerops::RenderedFile> list;
    juce::AudioFormatManager formats;
    registerAudioFormats (formats); // (round 190ri: MP3 too; with JUCE's basic formats an .mp3 render was never placed)
    for (const auto& f : files)
        if (std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f)); reader != nullptr)
            list.push_back ({ f.getFullPathName().toStdString(), (double) reader->lengthInSamples, reader->sampleRate });
    if (list.empty())
        return;
    // FL: a song render goes on the Playlist from where it was rendered; a pattern render is only a clip to place
    const auto onPlaylist = options.range != exportopts::Range::pattern;
    const auto& song = engine.getSong();
    const auto start = options.range == exportopts::Range::selection && exportopts::hasSelection (song) ? song.loopStart : 0;
    engine.editSong ([list, onPlaylist, start] (Song& s) { mixerops::placeRenderedFiles (s, list, onPlaylist, start); });
    if (mixeroptions::pickAudioClip)
        mixeroptions::pickAudioClip ((int) engine.getSong().channels.size() - 1);
}

std::unique_ptr<juce::AlertWindow> MixerStrips::makeInsertMultipleBox (bool adding)
{
    auto window = std::make_unique<juce::AlertWindow> (adding ? tr ("Add multiple") : tr ("Insert multiple"),
                                                      adding ? tr ("Enter the number of mixer tracks to add") : tr ("Number of tracks to add"),
                                                      juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("count", adding ? "10" : "1");
    if (auto* field = window->getTextEditor ("count"))
        field->setInputRestrictions (4, "0123456789");
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    return window;
}

void MixerStrips::askInsertMultiple (int at, bool adding)
{
    // FL 2026 (round 190gw; live check 190gu B4, shots reafl/fl-mixer-insert-multiple-*.png; FLEngine
    // InsertMixerTrackMenuItemClick 0x129c990 and AddOneMixerTrackMenuClick 0x12a8bb0 Tag -2): the track menu's
    // "Insert multiple..." asks "Number of tracks to add" (1, selected) and refuses anything outside 1 to the room left
    // ("Please enter a number between 1 and N.", N = 500 - inserts: 377 on a 123-insert project); the new tracks go before
    // the track and are all selected. The "+" menu's "Add multiple..." asks "Enter the number of mixer tracks to add" (10)
    // and refuses more than the room ("You can add a maximum of N tracks."). Nothing is added after an error.
    auto* window = makeInsertMultipleBox (adding).release();
    juce::Component::SafePointer<MixerStrips> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, at, adding, window] (int result) {
                                 if (safe == nullptr || result != 1)
                                     return;
                                 const auto n = window->getTextEditorContents ("count").getIntValue();
                                 const auto& song = safe->engine.getSong();
                                 const auto room = mixerops::roomForInserts (song);
                                 if (const auto check = mixerops::checkInsertMultiple (song, n, adding); check != mixerops::InsertCheck::ok)
                                 {
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Error"),
                                                                             check == mixerops::InsertCheck::outOfRange
                                                                                 ? tr ("Please enter a number between 1 and {0}.", { juce::String (room) })
                                                                                 : tr ("You can add a maximum of {0} tracks.", { juce::String (room) }));
                                     return;
                                 }
                                 if (n <= 0)
                                     return;
                                 const auto first = juce::jlimit (1, (int) song.mixer.size(), at);
                                 int added = 0;
                                 safe->engine.editSong ([first, n, &added] (Song& s) { added = mixerops::insertTracks (s, first, n); });
                                 std::vector<int> made;
                                 for (int i = 0; i < added; ++i)
                                 {
                                     safe->revealed.insert (first + i); // shown even while unused
                                     made.push_back (first + i);
                                 }
                                 safe->updateSize();
                                 if (! made.empty())
                                     safe->setSelection (made, first); // (FL: the new tracks, all selected)
                             }),
                             true);
    if (auto* field = window->getTextEditor ("count"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }
}

// FL's "Increase number of tracks to..." (AddOneMixerTrackMenuClick 0x12a8bb0, Tag -1; round 190fl): the box starts at
// the number of inserts; FL refuses a number below it or above 500 with "Track count must be between N and 500."
void MixerStrips::askInsertCount()
{
    const auto now = mixerops::insertCount (engine.getSong());
    auto* window = new juce::AlertWindow (tr ("Increase number of tracks to..."), tr ("Enter the number of mixer tracks"), juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("count", juce::String (now));
    if (auto* field = window->getTextEditor ("count"))
        field->setInputRestrictions (4, "0123456789");
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MixerStrips> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result) {
                                 if (safe == nullptr || result != 1)
                                     return;
                                 const auto wanted = window->getTextEditorContents ("count").getIntValue();
                                 const auto& song = safe->engine.getSong();
                                 if (! mixerops::validInsertCount (song, wanted))
                                 {
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Error"),
                                                                             tr ("Track count must be between {0} and {1}.",
                                                                                 { juce::String (mixerops::insertCount (song)), juce::String (maxMixerTracks - 1) }));
                                     return;
                                 }
                                 const auto first = (int) song.mixer.size();
                                 int added = 0;
                                 safe->engine.editSong ([wanted, &added] (Song& s) { added = mixerops::increaseInsertsTo (s, wanted); });
                                 for (int i = 0; i < added; ++i)
                                     safe->revealed.insert (first + i); // shown even while unused
                                 safe->updateSize();
                             }),
                             true);
    if (auto* field = window->getTextEditor ("count"))
    {
        field->grabKeyboardFocus();
        field->selectAll();
    }
}

void MixerStrips::showMenu (int t)
{
    auto menu = buildMenu (t);
    menuui::apply (menu, "Mixer insert"); // round 190tr (#300): the user's menu (Customize › Menus)
    menu.showMenuAsync (ui::menukey::place (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition())); // (190yv: at the strip from the keys)
}

bool MixerStrips::openMenuForSelected()
{
    const auto t = getSelectedTrack();
    showKeyRing(); // (round 190zg-b, C-mixer f869ab: the menu's strip has the ring)
    const ui::menukey::ScopedAnchor anchor (ui::menukey::anchorFor (*this, { stripX (t), 0, stripWidthOf (t), getHeight() }));
    showMenu (t);
    return true;
}

juce::PopupMenu MixerStrips::menuForPalette (juce::String& title)
{
    const auto t = getSelectedTrack();
    const auto& song = engine.getSong();
    title = juce::isPositiveAndBelow (t, (int) song.mixer.size()) ? tr ("Mixer: {0}", { lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name) }) : juce::String();
    auto menu = buildMenu (t);
    menuui::apply (menu, "Mixer insert"); // (the user's menu, as showMenu)
    return menu;
}

bool MixerStrips::runMenuItem (const juce::String& caption)
{
    auto menu = buildMenu (getSelectedTrack());
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
    {
        const auto& item = it.getItem();
        if (item.isEnabled && item.action != nullptr && item.subMenu == nullptr
            && item.text.upToFirstOccurrenceOf ("\t", false, false).trim() == caption)
        {
            const auto action = item.action; // (the menu goes away first)
            menu = {};
            action();
            return true;
        }
    }
    return false;
}

juce::PopupMenu MixerStrips::buildMenu (int t)
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    juce::PopupMenu menu;
    if (t < 0 || t >= (int) song.mixer.size())
        return menu;
    // the tracks the "selected track(s)" items act on: the selection when the clicked track is in it
    const auto targets = std::find (selection.begin(), selection.end(), t) != selection.end() ? selection : std::vector<int> { t };
    const auto trackName = lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name);
    // FL's Current track (round 190my, DF-82; capture 190my A1): its menu is an insert's with what can't apply to it
    // greyed — Assign to new Audio track(s), Track routing, Compensate for master latency, Auto color group, Delete and
    // the Insert items; its title is "Mixer track (Current)"
    const auto isCurrent = mixerops::isCurrentTrack (song, t);

    // issue #201 (round 190ll, core/SelectionRename.h): FL's "Set the selected Mixer Track name, color & icon" — with
    // several selected, the colour goes to all of them and the name to the unnamed ones
    auto rename = [this, t, targets] {
        if (t >= (int) engine.getSong().mixer.size())
            return;
        const auto& track = engine.getSong().mixer[(std::size_t) t];
        // issue #220 (round 190ng): FL's "Rename, color and icon": the icon in the same window (FL: every selected track)
        showNameColourIconDialog (tr ("Rename track"), lynx::utf8text::toJuce (track.name), track.colour, track.icon,
                                  [this, t, targets, oldName = track.name, oldColour = track.colour, oldIcon = track.icon] (const juce::String& name, std::uint32_t colour, int icon) {
                                      if (t < (int) engine.getSong().mixer.size())
                                          engine.editSong ([t, targets, icon, oldIcon, r = selrename::Result { oldName, name.trim().toStdString(), oldColour, colour }] (Song& s) {
                                              selrename::applyToMixer (s, t, targets, r);
                                              if (icon >= 0 && icon != oldIcon)
                                                  for (const auto x : targets)
                                                      if (x >= 0 && x < (int) s.mixer.size())
                                                          s.mixer[(std::size_t) x].icon = icon;
                                          });
                                  });
    };

    // the title band in the insert's colour (FL tints the whole menu); a double-click on it renames (issue #12)
    // FL: "Mixer tracks (N selected)" when the menu acts on several tracks
    const auto several = targets.size() > 1;
    ui::addItemHeader (menu, several ? juce::String() : t == 0 ? tr ("Master") : isCurrent ? tr ("Mixer track (Current)") : tr ("Mixer track {0}", { juce::String (t) }),
                       several ? tr ("Mixer tracks ({0} selected)", { juce::String ((int) targets.size()) }) : trackName,
                       song.mixer[(std::size_t) t].colour != 0 ? juce::Colour (song.mixer[(std::size_t) t].colour) : juce::Colour(), rename);

    // FL's first section: name and colour (REA_rodada115)
    menu.addItem (tr ("Rename, color and icon...") + mixerKey ("mixer.rename"), rename); // (FL's text; round 190ng: the dialog sets the icon too)
    menu.addItem (tr ("Change color..."), [this, t, targets] { // (FL: the colour selector at once)
        const auto current = engine.getSong().mixer[(std::size_t) t].colour;
        const auto mouse = juce::Desktop::getMousePosition();
        const auto set = [this, t, targets] (std::uint32_t colour) { // (issue #201: every selected track)
            if (t < (int) engine.getSong().mixer.size())
                engine.editSong ([targets, colour] (Song& s) { selrename::colourMixer (s, targets, colour); });
        };
        ui::showColourPickerPopup ({ mouse.x, mouse.y, 1, 1 }, tr ("Change color..."), current != 0 ? juce::Colour (current) : juce::Colour (lynxPalette()[0]), {},
                                   [set] (juce::Colour c) { set (c.getARGB()); }, {}, [set] { set (0); });
    });
    menu.addItem (tr ("Random color"), [this, targets] {
        const auto& palette = lynxPalette();
        const auto colour = palette[(std::size_t) juce::Random::getSystemRandom().nextInt ((int) palette.size())];
        engine.editSong ([targets, colour] (Song& s) { selrename::colourMixer (s, targets, colour); }); // (issue #201)
    });
    // FL's "Gradient color..." (SetGradientColorMenuClick, REA_rodada177a §5): greyed below two selected tracks; the
    // Gradient editor starts from the first and the last selected track's colours
    menu.addItem (tr ("Gradient color..."), targets.size() > 1, false, [this, targets] {
        auto sorted = targets;
        std::sort (sorted.begin(), sorted.end());
        const auto& mixer = engine.getSong().mixer;
        const auto colourOf = [&mixer] (int track) {
            const auto c = track >= 0 && track < (int) mixer.size() ? mixer[(std::size_t) track].colour : 0u;
            return c != 0 ? juce::Colour (c) : juce::Colour (lynxPalette()[0]);
        };
        showGradientColourDialog (colourOf (sorted.front()), colourOf (sorted.back()), (int) sorted.size(),
                                  [this, sorted] (juce::Colour first, juce::Colour last) {
                                      engine.editSong ([sorted, a = first.getARGB(), b = last.getARGB()] (Song& s) {
                                          mixerops::gradientColour (s, sorted, a, b);
                                      });
                                  });
    });
    // FL's "Change icon..." (SetIconMenuClick, REA round 168h: every selected track gets it); LYNX's own icon set
    menu.addItem (tr ("Change icon..."), [this, t, targets = std::find (selection.begin(), selection.end(), t) != selection.end() ? selection : std::vector<int> { t }] {
        ui::showTrackIconPicker (juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1), engine.getSong().mixer[(std::size_t) t].icon, [this, targets] (int icon) {
            engine.editSong ([targets, icon] (Song& s) {
                for (auto track : targets)
                    if (track >= 0 && track < (int) s.mixer.size())
                        s.mixer[(std::size_t) track].icon = icon;
            });
        });
    });
    // FL's "Assign to new Audio track(s)" / "Unassign from Audio track(s)" (AssignAudiotrackMenuClick, REA_rodada177a §6)
    {
        const auto linked = [&song] (int insert) {
            return std::any_of (song.playlistTracks.begin(), song.playlistTracks.end(), [insert] (const PlaylistTrack& pt) {
                return pt.mode == PlaylistTrackMode::audio && pt.mixerTrack == insert;
            });
        };
        const auto anyLinked = std::any_of (targets.begin(), targets.end(), [&] (int x) { return x > 0 && linked (x); });
        const auto anyFree = std::any_of (targets.begin(), targets.end(), [&] (int x) { return x > 0 && ! linked (x); });
        menu.addItem (tr ("Assign to new Audio track(s)"), anyFree && ! isCurrent, false,
                      [this, targets] { engine.editSong ([targets] (Song& s) { mixerops::assignNewAudioTracks (s, targets); }); });
        menu.addItem (tr ("Unassign from Audio track(s)"), anyLinked, false,
                      [this, targets] { engine.editSong ([targets] (Song& s) { mixerops::unassignAudioTracks (s, targets); }); });
    }
    // round 190op (P4, LYNX extra; owner decision O-3): Deactivate unloads the insert's effects (and what plays only into
    // it); it carries silence, its routing stays. Every selected track with it; the Master and the Current track never
    if (const auto off = song.mixer[(std::size_t) t].deactivated;
        t > 0 && ! isCurrent && (layoutstyle::current() != layoutstyle::Style::pattern || trackstates::patternMenus() || off))
        // (issue #429, round 190wm: one name, the tick shows the state; audit 190wd C5)
        menu.addItem (several ? tr ("Deactivate selected tracks") : tr ("Deactivate"), true, off, [this, targets, off] {
            engine.setDeactivated ({}, targets, ! off);
            repaint();
        });
    menu.addSeparator();

    // FL's "File" submenu (REA round 167q, TFXForm's FileMenu): open/save a state, Browse states and the "States" list
    // of FL's mixer presets (FL's own .fst and the user's) and LYNX's .lynxtrack states, loaded onto every selected
    // track (FUN_012a7440)
    {
        const auto targets = std::find (selection.begin(), selection.end(), t) != selection.end() ? selection : std::vector<int> { t };
        juce::PopupMenu file;
        file.addItem (tr ("Open mixer track state..."), [this, targets] {
            auto& chooser = mixerStateChooser();
            const auto start = mixerpresets::folders().isEmpty() ? mixerStatesFolder() : mixerpresets::folders()[0];
            chooser = lynx::ui::makeFileChooser (tr ("Open mixer track state"), start,
                                                           juce::String ("*.fst;*") + ProjectFile::mixerTrackStateExtension);
            juce::Component::SafePointer<MixerStrips> safe (this);
            lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, targets] (const juce::FileChooser& fc) {
                if (safe != nullptr && fc.getResult().existsAsFile() && ! mixerpresets::loadOnTracks (safe->engine, targets, fc.getResult()))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Open mixer track state"),
                                                            tr ("This file is not a mixer track state LYNX SHARE can read."));
            });
        });
        // round 190ua (#370 follow-up, FL 2026 live 12-02): FL's item is also a drag source: dropped on another track (or the
        // Effects panel) it loads this track's state there, "load mixer state" (ui/SlotCopyDrag.h)
        file.addItem (slotdrag::menuItem (tr ("Save mixer track state as...") + mixerKey ("mixer.saveTrackState"), true, [this, t, trackName] {
            auto& chooser = mixerStateChooser();
            const auto name = juce::File::createLegalFileName (trackName.isNotEmpty() ? trackName : tr ("Mixer track {0}", { juce::String (t) }));
            chooser = lynx::ui::makeFileChooser (tr ("Save mixer track state"), mixerStatesFolder().getChildFile (name + ProjectFile::mixerTrackStateExtension),
                                                           juce::String ("*") + ProjectFile::mixerTrackStateExtension);
            juce::Component::SafePointer<MixerStrips> safe (this);
            mixerStatesFolder().createDirectory();
            lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe, t] (const juce::FileChooser& fc) {
                if (safe != nullptr && fc.getResult() != juce::File())
                    saveMixerTrackState (safe->engine, t, fc.getResult().withFileExtension (ProjectFile::mixerTrackStateExtension));
            });
        }, slotdrag::trackPayloadFor (engine, t)));
        // issue #232 stage 2 (round 190nz, LYNX extra): a state through the clipboard, also to another LYNX SHARE window
        // (the effects with their plugins' settings as they are now, level, pan, EQ, name and colour; routing stays)
        file.addSeparator();
        file.addItem (targets.size() > 1 ? tr ("Copy {0} mixer track states", { juce::String ((int) targets.size()) }) : tr ("Copy mixer track state"),
                      [this, targets] { copyTrackStates (engine, targets); });
        file.addItem (tr ("Paste mixer track state"), canPasteTrackStates(), false, [this, targets] { pasteTrackStates (engine, targets); });
        file.addSeparator();
        file.addItem (tr ("Browse states"), [] {
            mixerStatesFolder().createDirectory();
            lynx::openWithSystem (mixerStatesFolder());
        });
        const auto states = mixerpresets::all();
        if (! states.isEmpty())
        {
            file.addSectionHeader (tr ("States"));
            for (const auto& f : states)
                file.addItem (f.getFileNameWithoutExtension(), [this, targets, f] { mixerpresets::loadOnTracks (engine, targets, f); });
        }
        // FL's last item (live 12-02, the issue's picture): the States list as a tree of its folders; LYNX lists them flat
        file.addSeparator();
        file.addItem (tr ("Tree display"), false, true, [] {});
        menu.addSubMenu (tr ("File"), file);
    }
    if (t > 0)
    {
        const auto& mt = song.mixer[(std::size_t) t];
        const auto current = mt.inputChannel >= 0
                                 ? lynx::utf8text::toJuce (inputSourceName (mt.inputChannel, mt.inputStereo, engine.getInputChannelNames()))
                                 : tr ("none");
        menu.addItem (tr ("Audio input: {0}...", { current }), [this, t] { mixerinput::showMenu (engine, t, this); });
    }
    // FL: the audio editor is loaded into the track's first empty slot (round 190cd); a full track gets the editor
    // window as before
    menu.addItem (tr ("Open audio editor") + mixerKey ("mixer.audioEditor"), [this, t] {
        if (const auto at = addEdisonSlot (engine, t); at >= 0)
            openEdisonSlot (engine, t, at);
        else
            openAudioEditor (engine);
    });
    menu.addItem (tr ("Open audio editor and record") + mixerKey ("mixer.audioEditorRecord"), [this, t] {
        // FL arms an Edison set to On play, 5 min, Append off, Slave on (live check 190cq, shot edison190cd-05b)
        if (const auto at = addEdisonSlot (engine, t, true); at >= 0)
            openEdisonSlot (engine, t, at, true);
        else
            openAudioEditorRecording (engine);
    });
    // issue #315 (round 190y1, LYNX extra): Fruity Balance in slot 1 + an automation clip of its Volume, in one step
    menu.addItem (tr ("Create pre-FX volume automation"), ! isCurrent, false, [this, t] { createPreFxVolumeAutomation (engine, t); });
    menu.addSeparator(); // (FL: a line before Reset)
    menu.addItem (tr ("Reset selected track(s) to default"), [this, targets] {
        // FL warns first: the reset removes the plugins (FUN_012a39c0)
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, tr ("Warning"),
                                            tr ("This will reset the selected mixer track(s) and remove all plugins."), tr ("OK"), tr ("Cancel"), nullptr,
                                            juce::ModalCallbackFunction::create ([this, targets] (int r) {
                                                if (r == 1)
                                                {
                                                    engine.backupBeforeEdit (true); // round 190yw: FL's backup first (FUN_012a39c0, a risky edit)
                                                    engine.editSongStructural ([targets] (Song& s) { mixerops::resetToDefault (s, targets); });
                                                }
                                            }));
    });

    // --- FL's "Routing" section -----------------------------------------------------------------------
    menu.addSectionHeader (tr ("Routing"));
    {
        juce::PopupMenu channels;
        channels.addItem (tr ("Route selected channels to this track") + mixerKey ("mixer.linkChannels"), ! isCurrent, false, [this, t] {
            setSelection (selection, t);
            linkSelectedChannels (false);
        });
        // (issue #357, live check 190te: FL greys it unless two or more channels are selected)
        channels.addItem (tr ("Route selected channels starting from this track") + mixerKey ("mixer.linkChannelsFrom"), ! isCurrent && engine.getSelectedChannels().size() > 1,
                          false, [this, t] {
            setSelection (selection, t);
            linkSelectedChannels (true);
        });
        if (channel < (int) song.channels.size())
            channels.addItem (tr ("Route channel \"{0}\" here", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) }), ! isCurrent, false,
                              [this, channel, t] { engine.editSong ([channel, t] (Song& s) { s.channels[(std::size_t) channel].mixerTrack = t; }); });
        menu.addSubMenu (tr ("Channel routing"), channels);
    }
    {
        // FL's Routing submenu (REA round 165f-mixer: FUN_012ac520 / FUN_012ac950): selected tracks ⇄ this track
        std::vector<int> others;
        for (auto x : selection)
            if (x != t)
                others.push_back (x);
        const auto any = ! others.empty();
        juce::PopupMenu routing;
        routing.addSectionHeader (tr ("Selected tracks to this track"));
        using K = mixerops::RouteKind;
        auto selToThis = [this, others, t] (K kind) {
            if (explainLoopingRoutes (engine.getSong(), others, { t }).nothingToDo())
                return;
            engine.editSong ([others, t, kind] (Song& s) { mixerops::routeSelectedTo (s, others, t, kind); });
        };
        auto thisToSel = [this, others, t] (K kind) {
            if (explainLoopingRoutes (engine.getSong(), { t }, others).nothingToDo())
                return;
            engine.editSong ([others, t, kind] (Song& s) { mixerops::routeToSelected (s, t, others, kind); });
        };
        routing.addItem (tr ("Route selected to this track"), any, false, [selToThis] { selToThis (K::route); });
        routing.addItem (tr ("Route selected to this track only"), any, false, [selToThis] { selToThis (K::routeOnly); });
        routing.addItem (tr ("Sidechain selected to this track"), any && t > 0, false, [selToThis] { selToThis (K::sidechain); });
        routing.addItem (tr ("Sidechain selected to this track only"), any && t > 0, false, [selToThis] { selToThis (K::sidechainOnly); });
        routing.addSeparator();
        routing.addItem (tr ("Create submix..."), any && t > 0, false, [this, others, t] {
            const auto& track = engine.getSong().mixer[(std::size_t) t];
            const auto name = mixerops::hasDefaultName (engine.getSong(), t) ? juce::String() : lynx::utf8text::toJuce (track.name);
            showNameAndColourDialog (tr ("Create submix"), name, track.colour, [this, others, t] (const juce::String& n, std::uint32_t colour) {
                if (t < (int) engine.getSong().mixer.size())
                    engine.editSong ([others, t, n = n.trim().toStdString(), colour] (Song& s) {
                        s.mixer[(std::size_t) t].colour = colour;
                        mixerops::createSubmix (s, others, t, n);
                    });
            });
        });
        const auto thisIsInsert = t > 0;
        routing.addSectionHeader (tr ("This track to selected tracks"));
        routing.addItem (tr ("Route this track to selected"), any && thisIsInsert, false, [thisToSel] { thisToSel (K::route); });
        routing.addItem (tr ("Route this track to selected only"), any && thisIsInsert, false, [thisToSel] { thisToSel (K::routeOnly); });
        routing.addItem (tr ("Sidechain this track to selected"), any && thisIsInsert, false, [thisToSel] { thisToSel (K::sidechain); });
        routing.addItem (tr ("Sidechain this track to selected only"), any && thisIsInsert, false, [thisToSel] { thisToSel (K::sidechainOnly); });
        menu.addSubMenu (tr ("Track routing"), routing, any && ! isCurrent);
        // round 186c's option: the sends this insert lost when their insert was deleted (greyed in the routing lane)
        if (t > 0 && ! song.mixer[(std::size_t) t].lostSends.empty())
        {
            juce::PopupMenu lost;
            const auto& lostSends = song.mixer[(std::size_t) t].lostSends;
            for (int i = 0; i < (int) lostSends.size(); ++i)
            {
                juce::PopupMenu one;
                juce::PopupMenu to;
                for (int x = 1; x < (int) song.mixer.size(); ++x)
                    if (x != t)
                        to.addItem (juce::String (x) + ". " + lynx::utf8text::toJuce (song.mixer[(std::size_t) x].name), song.routes (t, x) || song.canRoute (t, x),
                                    false, [this, t, i, x] { engine.editSong ([t, i, x] (Song& s) { mixerops::reconnectLostSend (s, t, i, x); }); });
                one.addSubMenu (tr ("Reconnect to"), to);
                one.addItem (tr ("Remove"), [this, t, i] { engine.editSong ([t, i] (Song& s) { mixerops::removeLostSends (s, t, i); }); });
                lost.addSubMenu (tr ("Send to {0} (deleted)", { lynx::utf8text::toJuce (lostSends[(std::size_t) i].to) }), one);
            }
            lost.addSeparator();
            lost.addItem (tr ("Remove all"), [this, t] { engine.editSong ([t] (Song& s) { mixerops::removeLostSends (s, t); }); });
            menu.addSubMenu (tr ("Disconnected links"), lost);
        }
    }
    {
        juce::PopupMenu select;
        select.addItem (tr ("Channels routed to this track") + mixerKey ("mixer.selectLinkedChannels"), ! mixerops::channelsOn (song, t).empty(), false, [this, t] {
            setSelection (selection, t);
            selectLinkedChannels();
        });
        // FL's second item (SelectLinkedMenuClick 0x129d110, round 190fl): every selected insert's channels and Playlist
        // tracks (audio tracks linked to it, instrument tracks whose channel plays into it); the Playlist shows the first
        {
            const auto channels = mixerops::channelsOn (song, targets);
            const auto tracks = mixerops::playlistTracksOn (song, targets);
            select.addItem (tr ("Channels and playlist tracks routed to this track"), ! channels.empty() || ! tracks.empty(), false,
                            [this, channels, tracks] {
                                if (! channels.empty())
                                    engine.setChannelSelection (channels, channels.front());
                                if (! tracks.empty() && mixeroptions::selectPlaylistTracks)
                                    mixeroptions::selectPlaylistTracks (tracks);
                            });
        }
        select.addSeparator();
        const auto destinations = mixerops::destinationsOf (song, t);
        const auto sources = mixerops::sourcesOf (song, t);
        select.addItem (tr ("Tracks this one is routed to"), ! destinations.empty(), false, [this, t, destinations] { setSelection (destinations, t); });
        select.addItem (tr ("Tracks routed to this one"), ! sources.empty(), false, [this, t, sources] { setSelection (sources, t); });
        select.addSeparator();
        select.addItem (tr ("Group"), t > 0, false, [this, t] {
            auto group = mixerops::groupOf (engine.getSong(), t);
            std::sort (group.begin(), group.end());
            setSelection (group, t);
        });
        select.addItem (tr ("All"), [this, t] {
            std::vector<int> all ((std::size_t) engine.getSong().mixer.size());
            std::iota (all.begin(), all.end(), 0);
            setSelection (all, t);
        });
        menu.addSubMenu (tr ("Select"), select);
    }
    menu.addItem (tr ("Reset selected track(s) routing"), [this, targets] { engine.editSong ([targets] (Song& s) { mixerops::resetRouting (s, targets); }); });
    menu.addItem (tr ("Unroute tracks routed to the selected track(s)"), [this, targets] { engine.editSong ([targets] (Song& s) { mixerops::unrouteInto (s, targets); }); });
    if (selected > 0 && selected != t && (t == 0 || song.canRoute (selected, t) || song.routes (selected, t)))
        menu.addItem (tr ("Send \"{0}\" only to this track", { lynx::utf8text::toJuce (song.mixer[(std::size_t) selected].name) }),
                      [this, from = selected, t] {
                          engine.editSong ([from, t] (Song& s) {
                              s.mixer[(std::size_t) from].sends.clear();
                              s.mixer[(std::size_t) from].toMaster = false;
                              s.setRoute (from, t, true);
                          });
                      });
    menu.addSeparator();
    {
        const auto inserts = [targets] {
            std::vector<int> v;
            for (auto x : targets)
                if (x > 0)
                    v.push_back (x);
            return v;
        }();
        // FL's two solo items (REA_rodada167l §4): the plain one mutes the tracks feeding the soloed ones, the alt one
        // keeps them; the same item again clears the solo
        menu.addItem (tr ("Solo selected track(s)") + "\tS", ! inserts.empty(), false, [this, inserts] {
            engine.editSong ([inserts] (Song& s) { mixerops::soloSelected (s, inserts, false); });
        });
        menu.addItem (tr ("Alt solo selected track(s)") + mixerKey ("mixer.altSoloSelected"), ! inserts.empty(), false, [this, inserts] {
            engine.editSong ([inserts] (Song& s) { mixerops::soloSelected (s, inserts, true); });
        });
        menu.addItem (tr ("Arm selected track(s)"), ! inserts.empty(), false, [this, inserts] {
            for (auto x : inserts)
                if (! engine.isInsertArmed (x))
                    mixerinput::toggleArm (engine, x, this);
        });
        menu.addItem (tr ("Disarm selected track(s)"), ! inserts.empty(), false, [this, inserts] {
            for (auto x : inserts)
                if (engine.isInsertArmed (x))
                    engine.setInsertArmed (x, false);
        });
    }
    menu.addItem (tr ("Compensate for master latency"), song.mixer[(std::size_t) t].outputChannel >= 0 && ! isCurrent, song.mixer[(std::size_t) t].compensateMasterLatency, [this, t] {
        engine.editSong ([t] (Song& s) { s.mixer[(std::size_t) t].compensateMasterLatency = ! s.mixer[(std::size_t) t].compensateMasterLatency; });
    });
    // FL's track latency (the "Track latency compensation" label's menu, REA round 165f-mixer)
    menu.addSubMenu (tr ("Track latency: {0}", { manualLatencyText (engine, song.mixer[(std::size_t) t]) }), trackLatencyMenu (engine, t));

    // --- LYNX's sound items (FL has them on the strip itself) -------------------------------------------
    menu.addSectionHeader (tr ("Sound"));
    {
        const auto& track = song.mixer[(std::size_t) t];
        juce::PopupMenu stereo;
        const std::pair<const char*, float> widths[] = { { TR_NOOP ("Mono"), 1.0f }, { TR_NOOP ("Narrower"), 0.5f }, { TR_NOOP ("Normal"), 0.0f },
                                                          { TR_NOOP ("Wider"), -0.5f }, { TR_NOOP ("Very wide"), -1.0f } };

        for (const auto& [label, value] : widths)
            stereo.addItem (tr (label), true, std::abs (track.stereo - value) < 0.01f,
                            [this, t, v = value] { engine.editSong ([t, v] (Song& s) { s.mixer[(std::size_t) t].stereo = v; }); });

        menu.addSubMenu (tr ("Stereo separation"), stereo);
        if (! song.cleanMixer)
            menu.addItem (tr ("Track EQ..."), [this, t] { showTrackEq (t); });
        menu.addItem (tr ("Invert phase"), true, track.invertPhase, [this, t] {
            engine.editSong ([t] (Song& s) { s.mixer[(std::size_t) t].invertPhase = ! s.mixer[(std::size_t) t].invertPhase; });
        });
        menu.addItem (tr ("Swap left/right"), true, track.swapChannels, [this, t] {
            engine.editSong ([t] (Song& s) { s.mixer[(std::size_t) t].swapChannels = ! s.mixer[(std::size_t) t].swapChannels; });
        });
        if (t > 0)
            menu.addItem (tr ("Render to audio (freeze)..."), [this, t] { bounceInsertToAudio (engine, t); });
        // round 190ch (LYNX's own, not an FL item): the one-click vocal clean-up chain on this insert. Round 190cm: here
        // with LYNX's other sound items, no longer between FL's own "File" and audio input rows
        if (t > 0)
            menu.addSubMenu (tr ("Clean voice"), lynx::ui::cleanVoiceMenu (engine, t));
    }

    // --- FL's "Group" section (REA round 146a) -----------------------------------------------------------
    if (t > 0)
    {
        menu.addSectionHeader (tr ("Group"));
        const auto on = song.mixer[(std::size_t) t].separator;
        // (round 190ta: FL's accelerators, P on Separator (FL 25.2.5 #21576), D on Delete (25.1 #19579); FL's Help/WhatsNew.htm)
        menu.addItem (theme::mnemonic (tr ("Separator"), 'p'), true, on, [this, targets, on] {
            engine.editSong ([targets, on] (Song& s) { mixerops::setSeparator (s, targets, ! on); });
        });
        menu.addItem (tr ("Create group"), [this, targets, t] { engine.editSong ([targets, t] (Song& s) { mixerops::createGroup (s, targets, t); }); });
        menu.addItem (tr ("Auto color group"), song.mixer[(std::size_t) t].colour != 0 && ! isCurrent, false,
                      [this, t] { engine.editSong ([t] (Song& s) { mixerops::autoColorGroup (s, t); }); });
        // LYNX's addition (round 177a): a group folds to its bus strip, or to a slim tab when it has no bus
        const auto canFold = mixerops::canFold (song, t);
        const auto folded = mixerops::isFolded (song, t);
        // (round 190yv, audit K-consistency 5c36e6: #429's one name + tick, not a reworded "Unfold group")
        menu.addItem (tr ("Fold group"), canFold, folded, [this, t] {
            engine.editSong ([t] (Song& s) { mixerops::toggleFold (s, t); });
            updateSize();
        });
        menu.addItem (tr ("Fold all groups"), [this] {
            engine.editSong ([] (Song& s) { mixerops::foldAll (s, true); });
            updateSize();
        });
        menu.addItem (tr ("Unfold all groups"), [this] {
            engine.editSong ([] (Song& s) { mixerops::foldAll (s, false); });
            updateSize();
        });
        // issue #503 (round 190yv, LYNX extra, REAPER's "Visual spacer"; the Playlist track menu's twin): an empty band left or
        // right of the selected strips, a view only (FL's Separator above keeps the groups)
        if (spacersShown())
        {
            juce::PopupMenu spacing;
            const auto edit = [this, targets] (int how) {
                engine.editSong (undonames::Action::insertEdit, [targets, how] (Song& s) {
                    if (how < 0)
                        spacers::mixer::insertLeft (s, targets);
                    else if (how > 0)
                        spacers::mixer::insertRight (s, targets);
                    else
                        spacers::mixer::removeAround (s, targets);
                });
                updateSize();
                repaint();
            };
            spacing.addItem (tr ("Insert spacer left"), spacers::mixer::canInsertLeft (song, targets), false, [edit] { edit (-1); });
            spacing.addItem (tr ("Insert spacer right"), spacers::mixer::canInsertRight (song, targets), false, [edit] { edit (1); });
            spacing.addSeparator();
            spacing.addItem (tr ("Remove spacers"), spacers::mixer::anyAround (song, targets), false, [edit] { edit (0); });
            menu.addSubMenu (tr ("Visual spacer"), spacing);
        }

        // LYNX's addition (round 177a): VCA faders, their strips left of the Master
        std::vector<int> members;
        for (const auto m : targets)
            if (m > 0)
                members.push_back (m);
        juce::PopupMenu vcaMenu;
        vcaMenu.addItem (tr ("New VCA from selected"), [this, members] {
            engine.editSong ([members] (Song& s) { mixerops::createVca (s, members, {}); });
            updateSize();
        });
        juce::PopupMenu assign, remove;
        for (int i = 0; i < (int) song.vcas.size(); ++i)
        {
            const auto& vca = song.vcas[(std::size_t) i];
            const auto in = [&vca] (int m) { return std::binary_search (vca.members.begin(), vca.members.end(), m); };
            const auto all = std::all_of (members.begin(), members.end(), in);
            const auto any = std::any_of (members.begin(), members.end(), in);
            const auto name = lynx::utf8text::toJuce (vca.name);
            assign.addItem (name, ! all, all, [this, members, i] {
                engine.editSong ([members, i] (Song& s) { mixerops::assignToVca (s, members, i); });
            });
            if (any)
                remove.addItem (name, [this, members, i] {
                    engine.editSong ([members, i] (Song& s) { mixerops::removeFromVca (s, members, i); });
                });
        }
        vcaMenu.addSubMenu (tr ("Assign to VCA"), assign, assign.getNumItems() > 0);
        vcaMenu.addSubMenu (tr ("Remove from VCA"), remove, remove.getNumItems() > 0);
        menu.addSubMenu (tr ("VCA"), vcaMenu);
        // issue #289 (round 190ya, LYNX's addition): the 5.1 / 7.1 helper
        menu.addSubMenu (tr ("Surround bed (LYNX)"), mixeroutput::surroundBedMenu (engine, t, members));
    }

    // --- FL's "Layout" section --------------------------------------------------------------------------
    {
        menu.addSectionHeader (tr ("Layout"));
        juce::PopupMenu dockMenu;
        const auto dock = song.mixer[(std::size_t) t].dock;
        const std::pair<const char*, MixerDock> docks[] = { { TR_NOOP ("Left"), MixerDock::left }, { TR_NOOP ("Middle"), MixerDock::middle },
                                                            { TR_NOOP ("Right"), MixerDock::right } };
        for (const auto& [label, d] : docks)
            dockMenu.addItem (tr (label), true, dock == d, [this, targets, d = d] {
                engine.editSong ([targets, d] (Song& s) { mixerops::dockTracks (s, targets, d); });
            });
        menu.addSubMenu (tr ("Dock to"), dockMenu);
    }
    if (t > 0)
    {
        menu.addItem (tr ("Move left") + mixerKey ("mixer.moveLeft"), t > 1, false, [this, t] {
            setSelection ({ t }, t);
            moveSelected (-1);
        });
        menu.addItem (tr ("Move right") + mixerKey ("mixer.moveRight"), t + 1 < (int) song.mixer.size(), false, [this, t] {
            setSelection ({ t }, t);
            moveSelected (1);
        });
        menu.addSeparator();
        menu.addItem (theme::mnemonic (tr ("Delete"), 'D') + mixerKey ("mixer.deleteTracks"), ! isCurrent, false, [this, targets] { deleteTracks (targets); }); // (round 190ta: FL's D)
        const auto room = (int) song.mixer.size() < maxMixerTracks && ! isCurrent;
        menu.addItem (tr ("Insert one"), room, false, [this, t] {
            engine.editSong ([t] (Song& s) { mixerops::insertTrack (s, t); });
            setSelection ({ t }, t);
        });
        menu.addItem (tr ("Insert multiple..."), room, false, [this, t] { askInsertMultiple (t); });
        juce::PopupMenu fromState;
        for (const auto& f : mixerpresets::all())
            fromState.addItem (f.getFileNameWithoutExtension(), room, false, [this, t, f] {
                if (const auto added = mixerpresets::insertTrack (engine, t, f); added > 0)
                    setSelection ({ added }, added);
            });
        menu.addSubMenu (tr ("Insert from state"), fromState, room && fromState.getNumItems() > 0);

        // FL's last section, "CPU" (REA round 134)
        menu.addSectionHeader (tr ("CPU"));
        menu.addItem (tr ("Allow threaded processing"), true, song.mixer[(std::size_t) t].threaded, [this, t] {
            engine.editSong ([t] (Song& s) { s.mixer[(std::size_t) t].threaded = ! s.mixer[(std::size_t) t].threaded; });
        });
    }

    menu.addSectionHeader (tr ("Mixer"));
    {
        // FL's Mixer › Disk recording (REA round 165f-mixer: FUN_012a7a80 / FUN_012a7d80)
        std::vector<int> armed;
        for (int x = 1; x < (int) song.mixer.size(); ++x)
            if (engine.isInsertArmed (x))
                armed.push_back (x);
        juce::PopupMenu disk;
        auto& eng = engine;
        disk.addItem (tr ("Render armed tracks to wave file(s)...") + mixerKey ("mixer.renderArmed"), ! armed.empty(), false, [armed, &eng] {
            if (mixeroptions::renderTracks)
                mixeroptions::renderTracks (armed, [armed, &eng] (const std::vector<juce::File>& files, const exportopts::Options& options) {
                    if (eng.getRecordOptions().unarmAfterRender) // FL's "Auto-unarm" (round 166e)
                        for (auto t : armed)
                            eng.setInsertArmed (t, false);
                    if (eng.getRecordOptions().autoCreateClip) // FL's "Auto-create audio clip" (round 167a)
                        placeRenderedTracks (eng, files, options);
                });
        });
        disk.addItem (tr ("Render selected tracks to wave file(s)...") + mixerKey ("mixer.renderSelected"), ! targets.empty(), false, [targets, &eng] {
            if (mixeroptions::renderTracks) // (FL creates the audio clips here too; the arm states stay: round 190ri)
                mixeroptions::renderTracks (targets, [&eng] (const std::vector<juce::File>& files, const exportopts::Options& options) {
                    if (eng.getRecordOptions().autoCreateClip)
                        placeRenderedTracks (eng, files, options);
                });
        });
        // FL's Disk recording "Options" (round 166e) and LYNX's own disarm after a take (issue #16)
        disk.addSectionHeader (tr ("Options"));
        const auto& ro = engine.getRecordOptions();
        auto setRecord = [&eng] (std::function<void (AudioEngine::RecordOptions&)> change) {
            auto o = eng.getRecordOptions();
            change (o);
            eng.setRecordOptions (o);
            if (mixeroptions::changed)
                mixeroptions::changed();
        };
        disk.addItem (tr ("Auto-unarm (rendering the armed tracks disarms them)"), true, ro.unarmAfterRender,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.unarmAfterRender = ! r.unarmAfterRender; }); });
        disk.addItem (tr ("Auto-create audio clip (the rendered files go on the Playlist)"), true, ro.autoCreateClip,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.autoCreateClip = ! r.autoCreateClip; }); });
        // FL's "Latency compensation" (RecLatCompMenu, checked by default; round 190dx): off, recorded takes are not moved
        // back by the round trip, the fine adjust and the PDC (Options › Audio › Recording)
        // (LYNX caption: the owner's wording, 11-25; FL's name stays in core/FlTrackMenus.h)
        disk.addItem (tr ("Line up recordings with the audio latency"), true, ro.latencyCompensation,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.latencyCompensation = ! r.latencyCompensation; }); });
        // FL 2026's next two (RecAutoNamePLTracksMenu / RecAutoGroupTakesMenu, round 190xr): ticked by default, greyed while
        // "Auto-create audio clip" is off (FUN_0129d440). FL's "Ignore silent takes" and "Apply track level and mute when
        // recording" sit between them in its form but FL 2026 hides both every time the menu opens, so LYNX shows neither.
        disk.addItem (tr ("Auto name playlist tracks"), ro.autoCreateClip, ro.autoNameTracks,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.autoNameTracks = ! r.autoNameTracks; }); });
        disk.addItem (tr ("Group loop recorded takes"), ro.autoCreateClip, ro.groupLoopTakes,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.groupLoopTakes = ! r.groupLoopTakes; }); });
        disk.addItem (tr ("Disarm the inserts when recording stops"), true, ro.disarmOnStop,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.disarmOnStop = ! r.disarmOnStop; }); });
        // LYNX's own (round 190aq): also in the record button's menu
        disk.addItem (tr ("Low latency while recording (bypasses effects that add latency on armed or monitored inserts)"), true, ro.lowLatencyRecording,
                      [setRecord] { setRecord ([] (AudioEngine::RecordOptions& r) { r.lowLatencyRecording = ! r.lowLatencyRecording; }); });
        // FL's "Format" group (round 190bf, fl190be bonus shot): the recorded takes' sample format, radio items (the
        // same setting as Options › Audio › Recording › File format)
        disk.addSectionHeader (tr ("Format"));
        {
            const auto now = eng.getRecordingSettings().format;
            const std::pair<takes::SampleFormat, const char*> formats[] { { takes::SampleFormat::pcm16, TR_NOOP ("16Bit int") },
                                                                          { takes::SampleFormat::pcm24, TR_NOOP ("24Bit int") },
                                                                          { takes::SampleFormat::float32, TR_NOOP ("32Bit float") } };
            for (const auto& [format, name] : formats)
                quickpick::addRadioItem (disk, tr (name), now == format, [&eng, format = format] {
                    auto r = eng.getRecordingSettings();
                    r.format = format;
                    eng.setRecordingSettings (r);
                });
        }
        menu.addSubMenu (tr ("Disk recording"), disk);
        juce::PopupMenu pdc;
        const auto manual = std::count_if (song.mixer.begin(), song.mixer.end(), [] (const MixerTrack& m) { return m.latencyMs != 0.0f; });
        // FL's first item (SetupPDCMenuClick → FUN_012a3880(1, 1), round 190fl): every track's manual latency back to
        // 0 without the warning box; the compensation then comes from the plugins again
        pdc.addItem (tr ("Set for all tracks"), [this] { engine.editSong ([] (Song& s) { mixerops::setPdcForAllTracks (s); }); });
        pdc.addItem (tr ("Reset manual latency on all tracks"), manual > 0, false, [this] {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, tr ("Warning"),
                                                tr ("This will reset manual latency values on all mixer tracks."), tr ("OK"), tr ("Cancel"), nullptr,
                                                juce::ModalCallbackFunction::create ([this] (int r) {
                                                    if (r == 1)
                                                        engine.editSong ([] (Song& s) { mixerops::resetManualLatency (s); });
                                                }));
        });
        // FL's Automatic / Compensate automations (REA round 168j, .flp 0x1D / 0x27; FL's AutoPDCMenuClick toggles it)
        pdc.addItem (tr ("Automatic (compensate the plugins' latencies)"), true, song.autoPdc,
                     [this] { engine.editSong ([] (Song& s) { s.autoPdc = ! s.autoPdc; }); });
        pdc.addItem (tr ("Compensate automations (delay a plugin's automation with its audio)"), true, song.compensateAutomations,
                     [this] { engine.editSong ([] (Song& s) { s.compensateAutomations = ! s.compensateAutomations; }); });
        // round 190hq (LYNX extra, Song::compensateMixerLevels): the faders, pans, route levels and VCA faders too
        pdc.addItem (tr ("Compensate fader and route automations too (LYNX)"), song.compensateAutomations, song.compensateMixerLevels,
                     [this] { engine.editSong ([] (Song& s) { s.compensateMixerLevels = ! s.compensateMixerLevels; }); });
        menu.addSubMenu (tr ("Plugin delay compensation"), pdc);
    }
    {
        // round 190lr (DF-60): FL's View submenu, with its Waveforms switch (Alt+W)
        juce::PopupMenu view;
        view.addItem (tr ("Waveforms") + mixerKey ("mixer.waveforms"), true, meterWaveforms, [this] {
            setMeterWaveforms (! meterWaveforms);
            if (mixeroptions::changed)
                mixeroptions::changed();
        });
        // round 190zp-c (C-mixer fdec81): FL's View item, in FL's place after its list items (capture mv-00-viewmenu.png)
        view.addItem (tr ("Track inspector on left side"), true, MixerComponent::inspectorLeft, [this] {
            MixerComponent::inspectorLeft = ! MixerComponent::inspectorLeft;
            if (auto* mixer = findParentComponentOfClass<MixerComponent>())
                mixer->resized();
            if (mixeroptions::changed)
                mixeroptions::changed();
        });
        // round 190qh: LYNX extras (on by default since rollup 0.1.32), and every meter's clip light at once (also Alt+click
        // on a meter)
        view.addSeparator();
        view.addItem (tr ("Peak values under meters (LYNX)"), true, showPeakValues, [this] {
            setShowPeakValues (! showPeakValues);
            if (mixeroptions::changed)
                mixeroptions::changed();
        });
        view.addItem (tr ("Correlation bars (LYNX)"), true, showCorrelation, [this] {
            setShowCorrelation (! showCorrelation);
            if (mixeroptions::changed)
                mixeroptions::changed();
        });
        view.addItem (tr ("Clear every meter's clip light") + "\t" + tr ("Alt+click a meter"), [this] { resetAllMeters(); });
        menu.addSubMenu (tr ("View"), view);
    }
    menu.addSubMenu (tr ("Mixer layout"), MixerLayoutBox::menu (*this)); // as the title bar's drop-down (issue #52)
    // FL's Options section: after View / Detached and a separator, "Trim unused tracks" (round 190jv, REA FUN_012a6920)
    menu.addSeparator();
    menu.addItem (tr ("Trim unused tracks"), [this] { trimUnusedTracks(); });
    menu.addSeparator();
    mixeroptions::addItems (menu, engine, false);
    addNotesMenuItem (menu, itemnotes::Kind::insert, t); // (round 190tj, issue #358: LYNX's, after FL's items)

    return menu;
}

void MixerStrips::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // only levels moved since the last call (a fader / knob drag, AudioEngine::editLevels; round 171c): repaint just
    // the strips whose fader, pan or separation changed instead of the whole mixer at every mouse move
    const auto& mixer = engine.getSong().mixer;
    if (engine.getPublishCount() == seenPublish && shownLevels.size() == mixer.size())
    {
        const auto& vcas = engine.getSong().vcas;
        if (vcaLevelsShown.size() == vcas.size())
            for (std::size_t i = 0; i < vcas.size(); ++i)
                if (vcas[i].level != vcaLevelsShown[i])
                {
                    vcaLevelsShown[i] = vcas[i].level;
                    repaintVca ((int) i);
                }
        for (std::size_t t = 0; t < mixer.size(); ++t)
        {
            const std::array<float, 3> now { mixer[t].volume, mixer[t].pan, mixer[t].stereo };
            if (now != shownLevels[t])
            {
                // round 173f: just the control that moved (the fader with its cap and dB read-out, or a knob)
                const auto track = (int) t;
                if (now[0] != shownLevels[t][0])
                {
                    const auto fader = faderArea (track);
                    repaint (stripX (track), fader.getY() - 9, stripWidthOf (track), fader.getHeight() + 9 + 20);
                }
                if (now[1] != shownLevels[t][1])
                    repaint (panArea (track).expanded (2));
                if (now[2] != shownLevels[t][2])
                    repaint (stereoArea (track).expanded (2));
                shownLevels[t] = now;
            }
        }
        return;
    }
    seenPublish = engine.getPublishCount();
    // "Mixer groups follow the Playlist" (round 186c): a Playlist group edit regroups the mixer, outside the undo history
    // (an undo of the Playlist edit brings the old groups back through this same path)
    if (followPlaylist && ! followPending)
    {
        if (! mixerops::followsPlaylistGroups (engine.getSong()))
        {
            followPending = true;
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MixerStrips> (this)] {
                if (safe == nullptr)
                    return;
                safe->engine.editSong ([] (Song& s) { mixerops::followPlaylistGroups (s); }, false);
                safe->followPending = false;
            });
        }
    }
    vcaLevelsShown.clear();
    for (const auto& vca : engine.getSong().vcas)
        vcaLevelsShown.push_back (vca.level);
    shownLevels.resize (mixer.size());
    for (std::size_t t = 0; t < mixer.size(); ++t)
        shownLevels[t] = { mixer[t].volume, mixer[t].pan, mixer[t].stereo };

    selected = juce::jlimit (0, juce::jmax (0, (int) engine.getSong().mixer.size() - 1), selected);
    publishCurrentSource(); // (round 190mv: a new project, an edit that moved the tracks)
    const auto count = (int) engine.getSong().mixer.size();
    selection.erase (std::remove_if (selection.begin(), selection.end(), [count] (int t) { return t >= count; }), selection.end());
    if (! std::binary_search (selection.begin(), selection.end(), selected))
        selection = { selected };
    updateSize();
    repaint();
    if (onSwitchesChanged) // (round 190qh: the title bar's S / M chips follow every solo / mute)
        onSwitchesChanged();
}

float MixerStrips::shownVolume (int t) const
{
    const auto& mixer = engine.getSong().mixer;
    const auto base = t >= 0 && t < (int) mixer.size() ? mixer[(std::size_t) t].volume : 0.0f;
    return engine.getAutomationDisplay().shown (AutomationTarget { AutomationTargetKind::mixerVolume, t }, base);
}

void MixerStrips::repaintAutomatedStrips()
{
    // faders, pan and send knobs follow their automation while the song plays (issue #12): only the automated controls
    // repaint, and only when the value they show changed (round 174e: just the fader column or the knob, not the strip)
    const auto& shown = engine.getAutomationDisplay();
    if (shown.getGeneration() == shownAutomation)
        return;
    shownAutomation = shown.getGeneration();

    std::vector<int> strips;
    sendAutomatedStrips.clear();
    for (const auto& t : shown.automatedTargets())
    {
        if (t.kind == AutomationTargetKind::mixerVolume || t.kind == AutomationTargetKind::mixerPan || t.kind == AutomationTargetKind::mixerStereo)
            strips.push_back (t.index);
        else if (t.kind == AutomationTargetKind::mixerSend && t.index == selected)
        {
            strips.push_back (t.slot); // (the route knob sits under the destination)
            sendAutomatedStrips.push_back (t.slot);
        }
        else if (t.kind == AutomationTargetKind::vcaLevel && isShowing())
            repaintVca (t.index);
    }
    std::vector<int> all = strips;
    all.insert (all.end(), automatedStrips.begin(), automatedStrips.end());
    automatedStrips = std::move (strips);
    if (! isShowing())
        return;
    std::sort (all.begin(), all.end());
    all.erase (std::unique (all.begin(), all.end()), all.end());
    const auto& mixer = engine.getSong().mixer;
    const auto count = (int) mixer.size();
    automatedShown.resize (mixer.size(), { -1.0f, -1.0f, -1.0f });
    for (const auto t : all)
    {
        if (t < 0 || t >= count || isHidden (t) || isFoldTab (t)) // (a folded member has no control on screen to move)
            continue;
        const std::array<float, 3> now { shownVolume (t),
                                         shown.shown (AutomationTarget { AutomationTargetKind::mixerPan, t }, (mixer[(std::size_t) t].pan + 1.0f) * 0.5f),
                                         shown.shown (AutomationTarget { AutomationTargetKind::mixerStereo, t }, (mixer[(std::size_t) t].stereo + 1.0f) * 0.5f) };
        auto& was = automatedShown[(std::size_t) t];
        if (now[0] != was[0])
        {
            // round 174e2: the cap's rail when the cap moved by an eighth of a pixel, the dB readout when its text changed
            // (not the strip's whole column: the meters beside it stay in the cached picture)
            const auto rail = faderRail (t);
            const auto pixels = [&rail] (float v) { return juce::roundToInt (v * (float) rail.getHeight() * 8.0f); };
            if (was[0] < 0.0f || pixels (now[0]) != pixels (was[0]))
                repaint (rail.getX() - 3, rail.getY() - 9, rail.getWidth() + 6, rail.getHeight() + 18);
            if (spec().dbReadout && (was[0] < 0.0f || faderToDb (now[0]) != faderToDb (was[0])))
                repaint (stripX (t), faderArea (t).getBottom() + 3, stripWidthOf (t) - spec().gap, 14);
        }
        if (now[1] != was[1])
            repaint (panArea (t).expanded (2));
        if (now[2] != was[2])
            repaint (stereoArea (t).expanded (2)); // (round 192b)
        if (std::find (sendAutomatedStrips.begin(), sendAutomatedStrips.end(), t) != sendAutomatedStrips.end())
            repaint (routeArea (t).expanded (2)); // (a send knob: small; round 174e2: only when a send is automated)
        was = now;
    }
}

namespace
{
// issue #144: a silenced track's meter colours (FL draws them darker and greyer)
juce::Colour silencedMeterColour (juce::Colour c) { return c.withMultipliedSaturation (0.55f).withMultipliedBrightness (0.62f); }
} // namespace

// The two thin level bars beside a vertical name (Wide layouts); empty when the layout has none
juce::Rectangle<int> MixerStrips::nameBars (int t) const
{
    const auto& sp = spec();
    if (! sp.verticalName || sp.nameLow || mixerlayout::isCompact (layout) || t <= 0)
        return {};
    const auto box = nameArea (t);
    const auto plateWidth = stripWidthOf (t) - sp.gap;
    return { box.getRight() + 2, box.getY() + 6, plateWidth - box.getWidth() - 6, box.getHeight() - 12 };
}

void MixerStrips::paintNameBars (juce::Graphics& g, int t) const
{
    using namespace theme;
    const auto bars = nameBars (t);
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto index = (std::size_t) t * 2 + (std::size_t) ch;
        const auto level = index < levels.size() ? levels[index].level : 0.0f;
        const auto bw = (bars.getWidth() - 3) / 2;
        const auto bar = juce::Rectangle<int> (bars.getX() + 1 + ch * (bw + 1), bars.getY() + 1, bw, bars.getHeight() - 2);
        const auto h = (int) (meterPosition (level) * (float) bar.getHeight());
        if (h <= 0)
            continue;
        const auto c = level >= 1.0f ? colour::meterClip : level >= 0.5f ? colour::meterMid : colour::meterLow;
        g.setColour (isSilenced (t) ? silencedMeterColour (c) : c); // (issue #144: dimmed while silenced)
        g.fillRect (bar.withTop (bar.getBottom() - h));
    }
}

// Issue #144: a silenced track (its mute, a solo elsewhere, a muted VCA) keeps its meter, dimmed, as FL draws it
bool MixerStrips::isSilenced (int t) const
{
    const auto& song = engine.getSong();
    if (t < 0 || t >= (int) song.mixer.size())
        return false;
    if (song.mixer[(std::size_t) t].muted)
        return true;
    if (t == 0)
        return false;
    if (mixerops::vcaMuted (song, t))
        return true;
    if (std::none_of (song.mixer.begin(), song.mixer.end(), [] (const MixerTrack& m) { return m.solo; }))
        return false;
    const auto audible = song.soloAudible();
    return (std::size_t) t < audible.size() && ! audible[(std::size_t) t];
}

// --- the loudness panel beside the Master (round 190am, LYNX's own; Mixer menu, off by default) -----------------------
namespace
{
constexpr float loudnessBarTop = 0.0f, loudnessBarBottom = -42.0f; // LUFS at the bar's ends
float loudnessBarPosition (float lufs) noexcept
{
    return juce::jlimit (0.0f, 1.0f, (lufs - loudnessBarBottom) / (loudnessBarTop - loudnessBarBottom));
}
constexpr int loudnessRowsTop = 24, loudnessRowHeight = 16;

// Round 190xv (pro audit C34): the panel's value rows. With room above the faders: M (momentary), S, I, LRA, TP; else
// the three of round 190am (S, I, TP). `which`: 0 M, 1 S, 2 I, 3 LRA, 4 TP.
struct LoudnessRow
{
    const char* caption;
    int which;
};
struct LoudnessRows
{
    std::array<LoudnessRow, 5> rows;
    int count;
    int size() const noexcept { return count; }
    const LoudnessRow& operator[] (size_t i) const noexcept { return rows[i]; }
};
LoudnessRows loudnessRows (int faderTop) noexcept // (no allocation: called from paint)
{
    if (loudnessRowsTop + 5 * loudnessRowHeight + 2 <= faderTop)
        return { { { { "M", 0 }, { "S", 1 }, { "I", 2 }, { "LRA", 3 }, { "TP", 4 } } }, 5 };
    return { { { { "S", 1 }, { "I", 2 }, { "TP", 4 }, { "", 4 }, { "", 4 } } }, 3 };
}
float loudnessValue (const MasterLoudness::Reading& v, int which) noexcept
{
    switch (which)
    {
        case 0: return v.momentary;
        case 1: return v.shortTerm;
        case 2: return v.integrated;
        case 3: return v.range;
        default: return v.truePeak;
    }
}
} // namespace

void MixerStrips::paintCorrelation (juce::Graphics& g, int t) const
{
    using namespace theme;
    const auto area = correlationArea (t);
    if (area.isEmpty())
        return;
    theme::fillRoundRect (g, area.toFloat(), 1.5f, colour::bg0);
    const auto mid = (float) area.getCentreX();
    const auto half = (float) area.getWidth() * 0.5f - 1.0f;
    const auto v = juce::jlimit (-1.0f, 1.0f, shownCorrelation (t));
    if (std::abs (v) >= 0.02f)
    {
        // (+1 mono, 0 wide: the meters' green; below 0, out of phase: their red)
        g.setColour ((v >= 0.0f ? colour::meterLow : colour::meterClip).withAlpha (isSilenced (t) ? 0.45f : 0.9f));
        const auto w = half * std::abs (v);
        g.fillRect (juce::Rectangle<float> (v >= 0.0f ? mid : mid - w, (float) area.getY(), w, (float) area.getHeight()));
    }
    g.setColour (colour::textDisabled);
    g.fillRect (juce::Rectangle<float> (mid - 0.5f, (float) area.getY() - 1.0f, 1.0f, (float) area.getHeight() + 2.0f));
}

void MixerStrips::paintPeakValue (juce::Graphics& g, int t) const
{
    using namespace theme;
    const auto area = peakValueArea (t);
    if (area.isEmpty())
        return;
    theme::fillRoundRect (g, area.toFloat(), 2.0f, colour::bg0);
    const auto peak = heldPeak (t);
    g.setFont (font (theme::px (9.0f), true));
    if (peak <= 1.0e-5f)
    {
        static const auto dash = juce::String::fromUTF8 ("\xe2\x80\x94"); // (nothing yet)
        drawTextStamped (g, area, 2.0f, colour::bg0, colour::textDisabled, (std::uint64_t) dash.hashCode64(), [] (juce::Graphics& k, juce::Rectangle<int> box) {
            k.setColour (colour::textDisabled);
            textcache::drawText (k, dash, box, juce::Justification::centred, false);
        });
        return;
    }
    const auto db = juce::Decibels::gainToDecibels (peak, -100.0f);
    const auto ink = db >= colour::meterRedAt (0.0f) ? colour::meterClip : db >= colour::meterYellowAt (-6.0f) ? colour::meterMid : colour::textSecondary;
    const auto text = (db > 0.05f ? "+" : "") + juce::String (db, 1);
    drawTextStamped (g, area, 2.0f, colour::bg0, ink, (std::uint64_t) text.hashCode64() ^ 0x5be0cd19137e2179ull, [&text, ink] (juce::Graphics& k, juce::Rectangle<int> box) {
        k.setColour (ink);
        textcache::drawFittedText (k, text, box, juce::Justification::centred, 1, 1.0f);
    });
}

void MixerStrips::setShowPeakValues (bool on)
{
    showPeakValues = on;
    peakShown.clear();
    updateSize();
    repaint();
}

void MixerStrips::setShowCorrelation (bool on)
{
    showCorrelation = on;
    engine.getMeters().correlationWanted.store (on, std::memory_order_relaxed);
    correlation.clear();
    correlationShown.clear();
    updateSize();
    repaint();
}

void MixerStrips::setCorrelationForSnapshot (int t, float value)
{
    if (t < 0)
        return;
    if ((std::size_t) t >= correlation.size())
        correlation.resize ((std::size_t) t + 1, 0.0f);
    correlation[(std::size_t) t] = value;
    repaint (correlationArea (t).expanded (1));
}

void MixerStrips::resetAllMeters()
{
    for (auto& m : levels)
        m.resetClip();
    std::fill (peakHeld.begin(), peakHeld.end(), 0.0f);
    peakShown.clear();
    repaint();
}

// The meters' extras each frame (round 190qh): the highest peak per strip (from the frame's peaks, as the bars), and
// the correlation from the tap's sums, smoothed (about 300 ms); only a box whose shown value changes is repainted.
// Round 190rd (perf 9): their values live in the cached picture, so a changed box is repainted there (a repaint of its own,
// not part of the meters' rectangle), and at the extras' own rate (15 Hz; the smoothing still runs every frame). True
// while a changed value waits for its turn (the frames go on until it shows).
bool MixerStrips::advanceExtras (float elapsedMs, bool showing)
{
    const auto tracks = engine.getSong().mixer.size();
    extrasSinceMs += elapsedMs;
    const auto due = extrasSinceMs >= 1000.0f / 15.0f;
    if (due)
        extrasSinceMs = 0.0f;
    auto pending = false;
    if (showCorrelation)
    {
        auto& bank = engine.getMeters();
        bank.correlationWanted.store (true, std::memory_order_relaxed);
        bank.correlationReadMs = juce::Time::getMillisecondCounter();
        correlation.resize (tracks, 0.0f);
        correlationShown.resize (tracks, 0);
        const auto keep = std::exp (-elapsedMs / 300.0f);
        for (std::size_t t = 0; t < tracks; ++t)
        {
            float lr = 0.0f, ll = 0.0f, rr = 0.0f;
            bank.takeCorrelationSums ((int) t, lr, ll, rr);
            // (silence: the bar falls back to the middle; a one-sided signal reads 0, as on a hardware meter)
            const auto now = ll > 1.0e-9f && rr > 1.0e-9f ? juce::jlimit (-1.0f, 1.0f, lr / std::sqrt (ll * rr)) : 0.0f;
            correlation[t] = now + (correlation[t] - now) * keep;
            if (std::abs (correlation[t]) < 1.0e-3f)
                correlation[t] = 0.0f;
            const auto area = correlationArea ((int) t);
            const auto px = juce::roundToInt (correlation[t] * (float) area.getWidth() * 0.5f);
            if (px != correlationShown[t])
            {
                if (! due)
                {
                    pending = true;
                    continue;
                }
                correlationShown[t] = px;
                if (showing && ! isHidden ((int) t) && ! isFoldTab ((int) t))
                    repaint (area.expanded (0, 1));
            }
        }
    }
    if (showPeakValues)
    {
        peakShown.resize (tracks, std::numeric_limits<int>::min());
        for (std::size_t t = 0; t < tracks; ++t)
        {
            const auto peak = t < peakHeld.size() ? peakHeld[t] : 0.0f;
            const auto tenths = peak <= 1.0e-5f ? std::numeric_limits<int>::min() + 1 : juce::roundToInt (10.0f * juce::Decibels::gainToDecibels (peak, -100.0f));
            if (tenths != peakShown[t])
            {
                if (! due)
                {
                    pending = true;
                    continue;
                }
                peakShown[t] = tenths;
                if (showing && ! isHidden ((int) t) && ! isFoldTab ((int) t))
                    repaint (peakValueArea ((int) t));
            }
        }
    }
    return pending;
}

void MixerStrips::unsoloAllOrRestore()
{
    auto result = mixerops::SwitchRestore::nothing;
    auto memory = soloMemory;
    engine.editSong ([&] (Song& s) { result = mixerops::unsoloAllOrRestore (s, memory); });
    soloMemory = memory;
    ui::postHint ({ result == mixerops::SwitchRestore::cleared   ? tr ("Un-solo all: every solo cleared (again: restore them)")
                    : result == mixerops::SwitchRestore::restored ? tr ("Solos restored")
                                                                  : tr ("No solo to clear or restore"), {}, false, false }, 2500);
    if (onSwitchesChanged)
        onSwitchesChanged();
}

void MixerStrips::unmuteAllOrRestore()
{
    auto result = mixerops::SwitchRestore::nothing;
    auto memory = muteMemory;
    engine.editSong ([&] (Song& s) { result = mixerops::unmuteAllOrRestore (s, memory); });
    muteMemory = memory;
    ui::postHint ({ result == mixerops::SwitchRestore::cleared   ? tr ("Un-mute all: every mute cleared, locked tracks kept (again: restore them)")
                    : result == mixerops::SwitchRestore::restored ? tr ("Mutes restored")
                                                                  : tr ("No mute to clear or restore"), {}, false, false }, 2500);
    if (onSwitchesChanged)
        onSwitchesChanged();
}

void MixerStrips::toggleInputMonitoring()
{
    const auto t = juce::jlimit (0, juce::jmax (0, (int) engine.getSong().mixer.size() - 1), selected);
    if (t >= (int) engine.getSong().mixer.size())
        return;
    const auto now = engine.getSong().mixer[(std::size_t) t].monitor;
    const auto it = monitorBefore.find (t);
    const auto next = mixerops::toggledMonitor (engine.getSong(), t, it != monitorBefore.end() ? it->second : InputMonitor::whenArmed);
    if (next == InputMonitor::on)
        monitorBefore[t] = now;
    else
        monitorBefore.erase (t);
    engine.setInsertMonitor (t, next);
    const auto name = lynx::utf8text::toJuce (engine.getSong().mixer[(std::size_t) t].name);
    ui::postHint ({ tr ("Input monitoring"), name + ": " + (next == InputMonitor::on ? tr ("On") : next == InputMonitor::off ? tr ("Off") : next == InputMonitor::automatic ? tr ("Auto (when armed, not while playing back)") : tr ("When armed")), false, false },
                  2500);
    repaint();
}

void MixerStrips::setShowLoudness (bool on)
{
    showLoudness = on;
    applyLoudness();
}

void MixerStrips::setShowLoudnessSimple (bool on)
{
    showLoudnessSimple = on;
    applyLoudness();
}

bool MixerStrips::loudnessOn() noexcept
{
    return layoutstyle::current() == layoutstyle::Style::simple ? showLoudnessSimple : showLoudness;
}

void MixerStrips::applyLoudness()
{
    const auto on = loudnessOn();
    engine.getMeters().loudness.setEnabled (on); // (off: the audio thread measures nothing)
    loudnessShown = {};
    updateSize();
    repaint();
}

void MixerStrips::resetLoudness()
{
    engine.getMeters().loudness.reset();
    loudnessShown = {};
    repaint (loudnessArea());
}

juce::Rectangle<int> MixerStrips::loudnessArea() const noexcept
{
    if (! loudnessOn() || loudnessX == hiddenX)
        return {};
    return { loudnessX + pinOffset (dockOf (0)), 2, loudnessWidth - spec().gap, laneTop() - 2 };
}

juce::Rectangle<int> MixerStrips::loudnessResetArea() const noexcept
{
    const auto area = loudnessArea();
    if (area.isEmpty())
        return {};
    return { area.getX() + 4, rows().faderBottom + 3, area.getWidth() - 8, 15 };
}

juce::Rectangle<int> MixerStrips::loudnessBarArea() const noexcept
{
    const auto area = loudnessArea();
    const auto r = rows();
    return { area.getX() + 6, r.faderTop, 8, r.faderBottom - r.faderTop };
}

void MixerStrips::paintLoudnessPanel (juce::Graphics& g) const
{
    using namespace theme;
    const auto area = loudnessArea();
    theme::fillRoundRect (g, area.toFloat(), radius::md, colour::bg2);
    g.setColour (colour::border);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), radius::md, 1.0f);

    g.setColour (colour::textSecondary);
    g.setFont (font (type::caption, true));
    textcache::drawFittedText (g, "LUFS", juce::Rectangle<int> (area.getX(), 4, area.getWidth(), 13), juce::Justification::centred, 1, 1.0f);

    // the captions of the values (EBU R 128's letters; the hint bar spells them out)
    g.setFont (font (theme::px (9.0f), true));
    const auto shownRows = loudnessRows (rows().faderTop);
    for (int i = 0; i < shownRows.size(); ++i)
        textcache::drawText (g, shownRows[(size_t) i].caption,
                             juce::Rectangle<int> (area.getX() + 5, loudnessRowsTop + i * loudnessRowHeight, shownRows[(size_t) i].which == 3 ? 22 : 14,
                                                   loudnessRowHeight),
                             juce::Justification::centredLeft, false);

    // the short-term bar's well and scale (LUFS, 6 LU apart, as many as fit)
    const auto bar = loudnessBarArea();
    theme::fillRoundRect (g, bar.toFloat(), 1.5f, colour::bg0);
    g.setFont (font (theme::px (9.0f)));
    const auto textHeight = 10.0f;
    auto lastY = -100.0f;
    for (int lufs = 0; lufs >= (int) loudnessBarBottom; lufs -= 6)
    {
        const auto y = (float) bar.getBottom() - loudnessBarPosition ((float) lufs) * (float) bar.getHeight();
        if (y - lastY < textHeight + 1.0f)
            continue;
        lastY = y;
        g.setColour (colour::textSecondary);
        g.fillRect (juce::Rectangle<float> ((float) bar.getRight() + 1.0f, y - 0.5f, 3.0f, 1.0f));
        const auto box = juce::Rectangle<float> ((float) bar.getRight() + 5.0f, y - textHeight * 0.5f, (float) (area.getRight() - bar.getRight()) - 9.0f, textHeight)
                             .withY (juce::jlimit ((float) bar.getY(), (float) bar.getBottom() - textHeight, y - textHeight * 0.5f));
        textcache::drawText (g, juce::String (lufs), box, juce::Justification::centredRight, false);
    }

    // Reset
    const auto reset = loudnessResetArea().toFloat();
    theme::fillRoundRect (g, reset, radius::sm, loudnessResetHovered ? colour::bg5 : colour::bg0);
    g.setColour (loudnessResetHovered ? colour::textPrimary : colour::textSecondary);
    g.setFont (font (type::caption));
    textcache::drawFittedText (g, tr ("Reset"), reset.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 1.0f);
}

void MixerStrips::paintLoudnessValues (juce::Graphics& g) const
{
    using namespace theme;
    const auto area = loudnessArea();
    const auto& v = loudnessShown;
    g.setFont (font (type::small, true));
    const auto shownRows = loudnessRows (rows().faderTop);
    for (int i = 0; i < shownRows.size(); ++i)
    {
        const auto which = shownRows[(size_t) i].which;
        const auto value = loudnessValue (v, which);
        const auto known = MasterLoudness::measured (value);
        // the true peak warns like the peak meters: amber from -1 dBTP, red above 0 dBTP
        const auto peak = which == 4;
        g.setColour (! known ? colour::textDisabled
                             : peak && value > 0.0f ? colour::meterClip : peak && value > -1.0f ? colour::meterMid : colour::textPrimary);
        textcache::drawFittedText (g, juce::String (formatLoudness (value)),
                                   juce::Rectangle<int> (area.getX() + 18, loudnessRowsTop + i * loudnessRowHeight, area.getWidth() - 23, loudnessRowHeight),
                                   juce::Justification::centredRight, 1, 1.0f);
    }

    const auto bar = loudnessBarArea();
    if (MasterLoudness::measured (v.shortTerm))
    {
        const auto h = juce::roundToInt (loudnessBarPosition (v.shortTerm) * (float) bar.getHeight());
        g.setColour (colour::meterLow);
        g.fillRect (bar.withTop (bar.getBottom() - h).reduced (1, 0));
    }
    if (MasterLoudness::measured (v.integrated)) // the integrated loudness: a line across the bar
    {
        const auto y = (float) bar.getBottom() - loudnessBarPosition (v.integrated) * (float) bar.getHeight();
        g.setColour (colour::textPrimary);
        g.fillRect (juce::Rectangle<float> ((float) bar.getX() - 2.0f, y - 1.0f, (float) bar.getWidth() + 4.0f, 2.0f));
    }
}

void MixerStrips::showLoudnessMenu()
{
    juce::PopupMenu menu;
    menu.addItem (tr ("Reset"), [this] { resetLoudness(); });
    menu.addSeparator();
    menu.addItem (tr ("Loudness meter beside the Master (LYNX)"), true, true, [] {
        const auto simple = layoutstyle::current() == layoutstyle::Style::simple; // (round 190y1: the Simple layout's own switch)
        if (simple && mixeroptions::setShowLoudnessSimple)
            mixeroptions::setShowLoudnessSimple (false);
        else if (! simple && mixeroptions::setShowLoudness)
            mixeroptions::setShowLoudness (false);
        if (mixeroptions::changed)
            mixeroptions::changed();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

// --- the phase panel beside the Master (round 190y1, pro audit C35; LYNX's own, Mixer menu, off by default) --------------
namespace
{
juce::String phaseText (float correlation, bool known)
{
    if (! known)
        return juce::String::fromUTF8 ("\xe2\x80\x93"); // (an en dash: nothing heard yet)
    const auto v = juce::roundToInt (correlation * 100.0f);
    return (v > 0 ? "+" : v < 0 ? "-" : "") + juce::String (std::abs (v) / 100) + "." + juce::String (std::abs (v) % 100).paddedLeft ('0', 2);
}
} // namespace

void MixerStrips::setShowPhase (bool on)
{
    showPhase = on;
    phaseCorrelation = phaseEnvelope = 0.0f;
    phaseHeard = false;
    phasePoints.clear();
    phaseShownText = {};
    updateSize();
    repaint();
}

void MixerStrips::setPhaseGoniometer (bool on)
{
    phaseGoniometer = on;
    phasePoints.clear();
    repaint (phaseArea());
}

juce::Rectangle<int> MixerStrips::phaseArea() const noexcept
{
    if (! showPhase || phaseX == hiddenX)
        return {};
    return { phaseX + pinOffset (dockOf (0)), 2, phaseWidth - spec().gap, laneTop() - 2 };
}

juce::Rectangle<int> MixerStrips::phaseButtonArea() const noexcept
{
    const auto area = phaseArea();
    if (area.isEmpty())
        return {};
    return { area.getX() + 4, rows().faderBottom + 3, area.getWidth() - 8, 15 };
}

juce::Rectangle<int> MixerStrips::phaseBarArea() const noexcept
{
    const auto area = phaseArea();
    if (area.isEmpty())
        return {};
    return { area.getX() + 6, rows().faderBottom - 22, area.getWidth() - 12, 6 };
}

juce::Rectangle<int> MixerStrips::phaseScopeArea() const noexcept
{
    const auto area = phaseArea();
    if (area.isEmpty() || ! phaseGoniometer)
        return {};
    const auto top = loudnessRowsTop + loudnessRowHeight + 4, bottom = phaseBarArea().getY() - 6;
    const auto side = juce::jmin (area.getWidth() - 8, bottom - top);
    if (side < 24)
        return {};
    return { area.getCentreX() - side / 2, top + (bottom - top - side) / 2, side, side };
}

void MixerStrips::paintPhasePanel (juce::Graphics& g) const
{
    using namespace theme;
    const auto area = phaseArea();
    theme::fillRoundRect (g, area.toFloat(), radius::md, colour::bg2);
    g.setColour (colour::border);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), radius::md, 1.0f);

    g.setColour (colour::textSecondary);
    g.setFont (font (type::caption, true));
    textcache::drawFittedText (g, tr ("Phase"), juce::Rectangle<int> (area.getX(), 4, area.getWidth(), 13), juce::Justification::centred, 1, 1.0f);

    // the goniometer's well: the mono line (vertical) and the L / R axes (the diagonals), quiet
    if (const auto sq = phaseScopeArea().toFloat(); ! sq.isEmpty())
    {
        theme::fillRoundRect (g, sq, 2.0f, colour::bg0);
        g.setColour (colour::border);
        g.drawLine (sq.getCentreX(), sq.getY() + 2.0f, sq.getCentreX(), sq.getBottom() - 2.0f, 1.0f);
        g.drawLine (sq.getX() + 2.0f, sq.getCentreY(), sq.getRight() - 2.0f, sq.getCentreY(), 1.0f);
        g.setColour (colour::border.withAlpha (0.6f));
        g.drawLine (sq.getX() + 3.0f, sq.getY() + 3.0f, sq.getRight() - 3.0f, sq.getBottom() - 3.0f, 1.0f);
        g.drawLine (sq.getRight() - 3.0f, sq.getY() + 3.0f, sq.getX() + 3.0f, sq.getBottom() - 3.0f, 1.0f);
        g.setColour (colour::textSecondary);
        g.setFont (font (theme::px (9.0f)));
        textcache::drawText (g, "L", juce::Rectangle<int> ((int) sq.getX() + 3, (int) sq.getY() + 2, 8, 10), juce::Justification::centredLeft, false);
        textcache::drawText (g, "R", juce::Rectangle<int> ((int) sq.getRight() - 11, (int) sq.getY() + 2, 8, 10), juce::Justification::centredRight, false);
    }

    // the correlation bar's well and its scale (-1, 0, +1)
    const auto bar = phaseBarArea();
    theme::fillRoundRect (g, bar.toFloat(), 1.5f, colour::bg0);
    g.setColour (colour::textSecondary);
    g.fillRect (juce::Rectangle<float> ((float) bar.getCentreX() - 0.5f, (float) bar.getY() - 2.0f, 1.0f, (float) bar.getHeight() + 4.0f));
    g.setFont (font (theme::px (9.0f)));
    const auto labels = juce::Rectangle<int> (bar.getX() - 2, bar.getBottom() + 2, bar.getWidth() + 4, 10);
    textcache::drawText (g, "-1", labels, juce::Justification::centredLeft, false);
    textcache::drawText (g, "0", labels, juce::Justification::centred, false);
    textcache::drawText (g, "+1", labels, juce::Justification::centredRight, false);

    // the goniometer's button (lit while the goniometer shows)
    const auto button = phaseButtonArea().toFloat();
    theme::fillRoundRect (g, button, radius::sm, phaseButtonHovered ? colour::bg5 : colour::bg0);
    if (phaseGoniometer)
    {
        g.setColour (colour::accent.withAlpha (theme::alpha::line));
        g.drawRoundedRectangle (button.reduced (0.5f), radius::sm, 1.0f);
    }
    // (a small goniometer glyph instead of a word: no text to fit in 14 languages)
    g.setColour (phaseGoniometer || phaseButtonHovered ? colour::textPrimary : colour::textSecondary);
    const auto glyph = juce::Rectangle<float> (9.0f, 9.0f).withCentre (button.getCentre());
    g.drawRect (glyph, 1.0f);
    g.drawLine (glyph.getCentreX(), glyph.getY() + 1.5f, glyph.getCentreX(), glyph.getBottom() - 1.5f, 1.0f);
    g.drawLine (glyph.getX() + 1.5f, glyph.getY() + 1.5f, glyph.getRight() - 1.5f, glyph.getBottom() - 1.5f, 1.0f);
}

void MixerStrips::paintPhaseValues (juce::Graphics& g) const
{
    using namespace theme;
    const auto area = phaseArea();
    const auto known = phaseHeard || phaseCorrelation != 0.0f;
    // the number: red while the Master is out of phase (it would cancel in mono)
    g.setFont (font (type::small, true));
    g.setColour (! known ? colour::textDisabled : phaseCorrelation < -0.05f ? colour::meterClip : colour::textPrimary);
    textcache::drawFittedText (g, phaseShownText.isNotEmpty() ? phaseShownText : phaseText (phaseCorrelation, known),
                               juce::Rectangle<int> (area.getX() + 4, loudnessRowsTop, area.getWidth() - 8, loudnessRowHeight), juce::Justification::centred, 1, 1.0f);

    // the bar: from the middle to the value, green to the right (in phase), red to the left
    const auto bar = phaseBarArea();
    if (const auto w = juce::roundToInt (std::abs (phaseCorrelation) * (float) bar.getWidth() * 0.5f); w > 0)
    {
        g.setColour (phaseCorrelation >= 0.0f ? colour::meterLow : colour::meterClip);
        g.fillRect (phaseCorrelation >= 0.0f ? juce::Rectangle<int> (bar.getCentreX(), bar.getY() + 1, w, bar.getHeight() - 2)
                                             : juce::Rectangle<int> (bar.getCentreX() - w, bar.getY() + 1, w, bar.getHeight() - 2));
    }

    // the goniometer: this frame's points, small and soft
    const auto sq = phaseScopeArea().toFloat().reduced (2.0f);
    if (sq.isEmpty() || phasePoints.empty())
        return;
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (sq.toNearestInt());
    g.setColour (colour::meterLow.withAlpha (0.65f));
    const auto cx = sq.getCentreX(), cy = sq.getCentreY(), half = sq.getWidth() * 0.5f;
    juce::RectangleList<float> dots;
    dots.ensureStorageAllocated ((int) phasePoints.size());
    for (const auto& p : phasePoints)
        dots.addWithoutMerging ({ cx + p.x * half - 0.75f, cy - p.y * half - 0.75f, 1.5f, 1.5f });
    g.fillRectList (dots);
}

void MixerStrips::takePhaseFrames (const float* left, const float* right, int n, double elapsedMs)
{
    auto peak = 0.0f;
    for (int i = 0; i < n; ++i)
        peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
    const auto heard = n > 0 && peak > 1.0e-4f && std::isfinite (peak);
    // the correlation, settled over ~300 ms (as the strips' bars); back to 0 in silence
    const auto now = heard ? scope::correlation (left, right, n) : 0.0f;
    phaseCorrelation = now + (phaseCorrelation - now) * (float) std::exp (-elapsedMs / 300.0);
    if (std::abs (phaseCorrelation) < 1.0e-3f)
        phaseCorrelation = 0.0f;
    // the goniometer's scale follows the level (at once up, over ~1.5 s down), so a quiet mix fills the square too
    phaseEnvelope = heard ? std::max (peak, phaseEnvelope * (float) std::exp (-elapsedMs / 1500.0)) : 0.0f;
    phaseHeard = heard;
    phasePoints.clear();
    if (! heard || ! phaseGoniometer)
        return;
    const auto scale = 1.0f / (1.41421356f * std::max (phaseEnvelope, 0.02f)); // (mid / side reach sqrt 2 x the peak)
    const auto step = std::max (1, n / 192); // (at most ~192 points a frame)
    for (int i = 0; i < n; i += step)
    {
        const auto p = scope::goniometer (left[i], right[i]);
        phasePoints.push_back ({ juce::jlimit (-1.0f, 1.0f, p.x * scale), juce::jlimit (-1.0f, 1.0f, p.y * scale) });
    }
}

void MixerStrips::advancePhase (double elapsedMs, juce::Rectangle<int>& dirty, bool showing)
{
    if (! showing) // (no read: the tap lapses a second later and the audio thread copies nothing)
        return;
    auto& tap = engine.getMeters().scope;
    tap.want (juce::Time::getMillisecondCounter());
    phaseLeft.resize ((std::size_t) MasterScope::readMax);
    phaseRight.resize ((std::size_t) MasterScope::readMax);
    const auto hadPoints = ! phasePoints.empty();
    const auto n = tap.read (phaseLeft.data(), phaseRight.data(), MasterScope::readMax);
    takePhaseFrames (phaseLeft.data(), phaseRight.data(), n, elapsedMs);
    const auto text = phaseText (phaseCorrelation, phaseHeard || phaseCorrelation != 0.0f);
    const auto px = juce::roundToInt (phaseCorrelation * (float) phaseBarArea().getWidth() * 0.5f);
    if (text != phaseShownText || px != phaseShownPx || hadPoints || ! phasePoints.empty())
    {
        phaseShownText = text;
        phaseShownPx = px;
        const auto area = phaseArea();
        dirty = dirty.isEmpty() ? area : dirty.getUnion (area);
    }
}

void MixerStrips::feedPhaseForSnapshot (const float* left, const float* right, int n)
{
    phaseCorrelation = 0.0f;
    phaseEnvelope = 0.0f;
    for (int k = 0; k < 8; ++k) // (as eight frames of the same sound: the smoothing settles)
        takePhaseFrames (left, right, n, 1000.0 / 30.0 * 8.0);
    phaseShownText = phaseText (phaseCorrelation, phaseHeard || phaseCorrelation != 0.0f);
    phaseShownPx = juce::roundToInt (phaseCorrelation * (float) phaseBarArea().getWidth() * 0.5f);
    repaint();
}

// --- the N-channel Master's channels (round 190ya, issue #289) ----------------------------------------------------------
juce::Rectangle<int> MixerStrips::bedArea() const noexcept
{
    if (bedX == hiddenX)
        return {};
    return { bedX + pinOffset (dockOf (0)), 2, bedWidthFor (bedChannels) - spec().gap, laneTop() - 2 };
}

juce::Rectangle<int> MixerStrips::bedWellArea() const noexcept
{
    const auto area = bedArea();
    if (area.isEmpty())
        return {};
    return { area.getX() + 8, loudnessRowsTop, bedChannels * 11 - 2, rows().faderBottom - 30 - loudnessRowsTop };
}

void MixerStrips::paintBedPanel (juce::Graphics& g) const
{
    using namespace theme;
    const auto area = bedArea();
    theme::fillRoundRect (g, area.toFloat(), radius::md, colour::bg2);
    g.setColour (colour::border);
    g.drawRoundedRectangle (area.toFloat().reduced (0.5f), radius::md, 1.0f);
    g.setColour (colour::textSecondary);
    g.setFont (font (type::caption, true));
    textcache::drawFittedText (g, mixeroutput::layoutText (bedChannels), juce::Rectangle<int> (area.getX(), 4, area.getWidth(), 13), juce::Justification::centred, 1, 1.0f);
    const auto wells = bedWellArea();
    g.setFont (font (theme::px (8.5f)));
    for (int k = 0; k < bedChannels; ++k)
    {
        const auto bar = juce::Rectangle<int> (wells.getX() + k * 11, wells.getY(), 9, wells.getHeight());
        theme::fillRoundRect (g, bar.toFloat(), 1.5f, colour::bg0);
        // the labels in two staggered rows, so "LFE" and "Lrs" get two bars' width
        const auto row = k % 2;
        g.setColour (surround::isLfe (bedChannels, k) ? colour::textDisabled : colour::textSecondary);
        textcache::drawText (g, surround::channelLabel (bedChannels, k),
                             juce::Rectangle<int> (bar.getCentreX() - 11, wells.getBottom() + 2 + row * 10, 22, 10), juce::Justification::centred, false);
    }
    if (engine.masterFoldsNow())
    {
        g.setColour (colour::info);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, tr ("Folded to stereo"), juce::Rectangle<int> (area.getX() + 3, wells.getBottom() + 23, area.getWidth() - 6, 40),
                                   juce::Justification::centredTop, 3, 1.0f); // (wraps, never squeezed: round 190ul's rule)
    }
}

void MixerStrips::paintBedValues (juce::Graphics& g) const
{
    using namespace theme;
    const auto wells = bedWellArea();
    for (int k = 0; k < bedChannels && k < (int) bedLevels.size(); ++k)
    {
        const auto& m = bedLevels[(std::size_t) k];
        const auto bar = juce::Rectangle<int> (wells.getX() + k * 11 + 1, wells.getY(), 7, wells.getHeight());
        if (const auto h = (int) (meterPosition (m.level) * (float) bar.getHeight()); h > 0)
        {
            g.setColour (m.level >= 1.0f ? colour::meterClip : m.level >= meters::flTickOrange ? colour::meterMid : colour::meterLow);
            g.fillRect (bar.withTop (bar.getBottom() - h));
        }
        if (m.peak > 0.001f)
        {
            const auto y = bar.getBottom() - (int) (meterPosition (m.peak) * (float) bar.getHeight());
            g.setColour (m.peak >= 1.0f ? colour::meterClip : m.peak >= meters::flTickOrange ? colour::meterMid : colour::meterLow);
            g.fillRect (bar.getX(), juce::jmax (bar.getY(), y - 1), bar.getWidth(), 2);
        }
    }
}

void MixerStrips::showBedMenu()
{
    juce::PopupMenu menu;
    mixeroutput::addMasterChannelsItems (menu, engine);
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void MixerStrips::showPhaseMenu()
{
    juce::PopupMenu menu;
    menu.addItem (tr ("Goniometer"), true, phaseGoniometer, [this] {
        setPhaseGoniometer (! phaseGoniometer);
        if (mixeroptions::changed)
            mixeroptions::changed();
    });
    menu.addSeparator();
    menu.addItem (tr ("Phase meter beside the Master (LYNX)"), true, true, [] {
        if (mixeroptions::setShowPhase)
            mixeroptions::setShowPhase (false);
        if (mixeroptions::changed)
            mixeroptions::changed();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void MixerStrips::setMeterWaveforms (bool on)
{
    meterWaveforms = on;
    waveRing.clear();
    waveFrameMax.clear();
    waveQuiet.clear();
    waveHead = 0;
    waveAccumMs = 0.0;
    repaint();
}

// Round 190lr (DF-60): one row per 1/70 s (FL's scroll, filmed: ~7 px per 100 ms), each the loudest block peak since the
// row before; only the wells that still show sound repaint
void MixerStrips::advanceWaves (double elapsedMs, juce::Rectangle<int>& dirty, bool showing)
{
    const auto count = levels.size();
    if (waveRing.size() != (std::size_t) waveRows * count)
    {
        waveRing.assign ((std::size_t) waveRows * count, 0.0f);
        waveFrameMax.assign (count, 0.0f);
        waveQuiet.assign (count, waveRows);
        waveHead = 0;
    }
    constexpr double rowMs = 1000.0 / 70.0;
    waveAccumMs = juce::jmin (waveAccumMs + elapsedMs, rowMs * 16.0);
    auto rows = 0;
    for (; waveAccumMs >= rowMs; waveAccumMs -= rowMs, ++rows)
    {
        waveHead = (waveHead + 1) % waveRows;
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto v = waveFrameMax[i];
            waveRing[(std::size_t) waveHead * count + i] = v;
            waveQuiet[i] = v > 1.0e-4f ? 0 : juce::jmin (waveRows, waveQuiet[i] + 1);
        }
        std::fill (waveFrameMax.begin(), waveFrameMax.end(), 0.0f);
    }
    if (rows == 0 || ! showing)
        return;
    for (int t = 0; t < (int) count / 2; ++t)
        if ((waveQuiet[(std::size_t) t * 2] < waveRows || waveQuiet[(std::size_t) t * 2 + 1] < waveRows) && ! isHidden (t) && ! isFoldTab (t))
        {
            const auto area = meterArea (t).expanded (1);
            dirty = dirty.isEmpty() ? area : dirty.getUnion (area);
        }
}

void MixerStrips::paintMeterWave (juce::Graphics& g, int t, juce::Rectangle<int> area) const
{
    const auto count = levels.size();
    if (waveRing.size() != (std::size_t) waveRows * count || t < 0 || (std::size_t) t * 2 + 1 >= count)
        return;
    const auto silenced = isSilenced (t);
    const auto tone = [silenced] (juce::Colour c) { return silenced ? silencedMeterColour (c) : c; };
    const auto mid = (float) area.getCentreX();
    const auto half = (float) area.getWidth() * 0.5f;
    for (int y = 0; y < area.getHeight() && y < waveRows; ++y)
    {
        const auto row = (std::size_t) ((waveHead - y + waveRows) % waveRows) * count; // (the newest at the top)
        const auto l = waveRing[row + (std::size_t) t * 2], r = waveRing[row + (std::size_t) t * 2 + 1];
        if (l <= 1.0e-4f && r <= 1.0e-4f)
            continue;
        const auto loud = juce::jmax (l, r);
        g.setColour (tone (theme::colour::meterZonesOwn ? meterZoneColour (loud) // (round 190qh)
                                                        : loud >= 1.0f ? theme::colour::meterClip : loud >= meters::flTickOrange ? theme::colour::meterMid : theme::colour::meterLow));
        const auto wl = half * meterPosition (l), wr = half * meterPosition (r);
        g.fillRect (juce::Rectangle<float> (mid - wl, (float) (area.getY() + y), wl + wr, 1.0f));
    }
}

// One meter's level, peak hold line and clip latch, inside its well (painted with the strip, or over the cached picture)
void MixerStrips::paintMeterLevel (juce::Graphics& g, int t, int ch, juce::Rectangle<int> bar) const
{
    using namespace theme;
    const auto index = (std::size_t) t * 2 + (std::size_t) ch;
    const auto meter = index < levels.size() ? levels[index] : meters::PeakHold {};
    const auto h = (int) (meterPosition (meter.level) * (float) bar.getHeight());
    const auto silenced = (h > 0 || meter.peak > 0.001f) && isSilenced (t);
    const auto tone = [silenced] (juce::Colour c) { return silenced ? silencedMeterColour (c) : c; };
    if (h > 0)
    {
        const auto lit = bar.withTop (bar.getBottom() - h);
        // (vertical: every meter of the same height shares one gradient, so JUCE's Direct2D brush cache hits)
        juce::ColourGradient gradient (tone (colour::meterClip), 0.0f, (float) bar.getY(), tone (colour::meterLow), 0.0f, (float) bar.getBottom(), false);
        // (round 190qh: the theme's own thresholds when set; green blends up to 12 dB under the yellow, as FL's -18 / -6)
        const auto yellowDb = colour::meterYellowAt (-6.0f), redDb = colour::meterRedAt (0.0f);
        gradient.addColour (1.0 - meterPosition (juce::Decibels::decibelsToGain (redDb)), tone (colour::meterClip)); // above 0 dB: clip zone
        gradient.addColour (1.0 - meterPosition (juce::Decibels::decibelsToGain (yellowDb)), tone (colour::meterMid));
        gradient.addColour (1.0 - meterPosition (juce::Decibels::decibelsToGain (yellowDb - 12.0f)), tone (colour::meterLow));
        g.setGradientFill (gradient);
        g.fillRect (lit);
    }

    if (meter.peak > 0.001f) // peak hold line
    {
        const auto peakY = bar.getBottom() - (int) (meterPosition (meter.peak) * (float) bar.getHeight());
        // FL's peak tick is in the meter's own colour (its lime; details190if fl-mixer-meters-strips-3frames.png; round 190io),
        // orange above about -3 dB (live check 190iw Q6, round 190jd)
        g.setColour (tone (colour::meterZonesOwn ? meterZoneColour (meter.peak) // (round 190qh)
                                                 : meter.peak >= 1.0f ? colour::meterClip : meter.peak >= meters::flTickOrange ? colour::meterMid : colour::meterLow));
        g.fillRect (bar.getX(), juce::jmax (bar.getY(), peakY - 1), bar.getWidth(), 2);
    }

    if (meter.clipped) // clip latch: stays until the meter is clicked
    {
        g.setColour (colour::meterClip);
        g.fillRect (bar.withHeight (4));
    }
}

// The levels over the cached picture: every meter the clip reaches, except where a pinned dock block covers a scrolled
// strip (paint() draws the pinned blocks over the middle one)
void MixerStrips::paintMeterLevels (juce::Graphics& g) const
{
    const auto clip = g.getClipBounds();
    const auto& sp = spec();
    std::vector<juce::Rectangle<int>> pinned;
    for (auto dock : { MixerDock::left, MixerDock::right })
        if (const auto shift = pinOffset (dock); shift != 0)
        {
            const auto d = (int) dock;
            pinned.emplace_back (blockStart[d] + shift, 0, blockEnd[d] - blockStart[d], getHeight());
        }
    const auto tracks = (int) engine.getSong().mixer.size();
    for (int t = 0; t < tracks; ++t)
    {
        if (isHidden (t))
            continue;
        if (isFoldTab (t)) // (a folded group's tab: one bar, and no meter of its own)
        {
            const auto rail = faderRail (t);
            if (const juce::Rectangle<int> bar (stripX (t), rail.getY(), foldTabWidth, rail.getHeight()); bar.intersects (clip))
            {
                const juce::Graphics::ScopedSaveState state (g);
                if (dockOf (t) == MixerDock::middle)
                    for (const auto& r : pinned)
                        g.excludeClipRegion (r);
                paintFoldTabLevel (g, t);
            }
            continue;
        }
        const auto meters = meterArea (t);
        const auto bars = nameBars (t);
        const auto meterShown = meters.intersects (clip) && g.clipRegionIntersects (meters);
        const auto barsShown = ! bars.isEmpty() && bars.intersects (clip) && g.clipRegionIntersects (bars);
        // (round 190rd: the correlation bars and peak values are in the picture; a change repaints their box there)
        if (! meterShown && ! barsShown)
            continue;
        // rollup 0.1.32 step 2: one saved state per strip, and only for a strip that a pinned dock block covers part of (the
        // others draw straight: nothing to exclude)
        auto covered = false;
        if (dockOf (t) == MixerDock::middle)
        {
            const auto column = meters.getUnion (bars);
            for (const auto& r : pinned)
                covered = covered || r.intersects (column);
        }
        std::optional<juce::Graphics::ScopedSaveState> state;
        if (covered)
        {
            state.emplace (g);
            for (const auto& r : pinned)
                g.excludeClipRegion (r);
        }
        if (meterShown && meterWaveforms) // round 190lr (DF-60): FL's Waveforms view instead of the two bars
            paintMeterWave (g, t, meters.withWidth (2 * sp.meterWidth + 2));
        else if (meterShown)
            for (int ch = 0; ch < 2; ++ch)
                paintMeterLevel (g, t, ch, juce::Rectangle<int> (meters.getX() + ch * (sp.meterWidth + 2), meters.getY(), sp.meterWidth, meters.getHeight()));
        if (barsShown)
            paintNameBars (g, t);
    }
    if (currentMeter().intersects (clip)) // (round 190mv: the Current track's meter)
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (dockOf (0) == MixerDock::middle)
            for (const auto& r : pinned)
                g.excludeClipRegion (r);
        paintCurrentMeter (g);
    }
    for (int i = 0; i < (int) vcaXs.size(); ++i)
        if (meterArea (vcaStrip (i)).intersects (clip))
        {
            const juce::Graphics::ScopedSaveState state (g);
            if (dockOf (0) == MixerDock::middle) // (the VCA block sits in the Master's dock)
                for (const auto& r : pinned)
                    g.excludeClipRegion (r);
            paintVcaMeter (g, i);
        }
    if (loudnessOn() && loudnessArea().intersects (clip))
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (dockOf (0) == MixerDock::middle)
            for (const auto& r : pinned)
                g.excludeClipRegion (r);
        paintLoudnessValues (g);
    }
    if (showPhase && phaseArea().intersects (clip)) // (round 190y1)
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (dockOf (0) == MixerDock::middle)
            for (const auto& r : pinned)
                g.excludeClipRegion (r);
        paintPhaseValues (g);
    }
    if (bedX != hiddenX && bedWellArea().intersects (clip)) // (round 190ya)
    {
        const juce::Graphics::ScopedSaveState state (g);
        if (dockOf (0) == MixerDock::middle)
            for (const auto& r : pinned)
                g.excludeClipRegion (r);
        paintBedValues (g);
    }
}

bool MixerStrips::liveFrame (double nowMs)
{
    auto& meters = engine.getMeters();
    const auto showing = isShowing();
    repaintAutomatedStrips();
    // round 190wv (W4 P6, M-uiMixer): a view that comes back after more than a second without frames (another tab was
    // maximised, the window hidden) gets the meters as they would be now: the peaks the engine kept meanwhile are the
    // loudest of that whole time, and drawn as new they sent the bars up and down again for ~3 s at the display's rate
    // (the Mixer at 93-142 fps with the transport stopped). They are taken and dropped, and the bars fall for the time
    // that passed (the next frame shows what still sounds).
    const auto gapMs = lastFrameMs > 0.0 ? nowMs - lastFrameMs : 0.0;
    const auto resumed = gapMs > 1000.0;
    const auto elapsed = resumed ? juce::jmin (gapMs, 30000.0) : lastFrameMs > 0.0 ? juce::jlimit (0.0, 250.0, gapMs) : 1000.0 / 30.0;
    lastFrameMs = nowMs;
    const auto& mixer = engine.getSong().mixer;
    inputLevels.resize (mixer.size(), 0.0f);
    auto moving = engine.getTransport().playing.load (std::memory_order_relaxed);

    const auto inputFall = ui::fallFor (0.8f, elapsed);
    for (std::size_t t = 1; t < mixer.size(); ++t)
    {
        auto peak = mixer[t].inputChannel >= 0 ? juce::jmax (engine.takeInputPeak ((int) t, 0), engine.takeInputPeak ((int) t, 1)) : 0.0f;
        if (resumed)
            peak = 0.0f;
        auto level = juce::jmax (peak, inputLevels[t] * inputFall);
        level = level < 1e-4f ? 0.0f : level;
        if (std::abs (level - inputLevels[t]) > 1e-4f)
        {
            moving = true;
            inputLevels[t] = level;
            if (showing)
                repaint (inputArea ((int) t).expanded (1));
        }
    }

    // round 177d: the gain-reduction meters (strips with one of LYNX's own dynamics only; nothing while hidden)
    if (showing)
    {
        grShown.resize (mixer.size(), -1);
        for (int t = 1; t < (int) mixer.size(); ++t)
        {
            const auto gr = gainReduction (t);
            const auto h = gr < 0.0f ? -1 : juce::roundToInt (gr * (float) grArea (t).getHeight());
            if (h != grShown[(std::size_t) t])
            {
                grShown[(std::size_t) t] = h;
                repaint (grArea (t).expanded (1));
            }
            moving = moving || h > 0;
        }
    }

    // every meter row that changed by a pixel goes into one rectangle, repainted once per frame (round 174e2: the A/B
    // against one repaint per meter favoured the single rectangle, within the noise of the machine)
    juce::Rectangle<int> dirty;
    int woken = -1;
    // round 190mv: the Current track's strip shows its own meter, or the selected track's before it exists
    const auto currentShown = [this] {
        const auto c = mixerops::currentTrack (engine.getSong());
        return c > 0 ? c : juce::jmax (0, selected);
    }();
    for (std::size_t i = 0; i < levels.size(); ++i)
    {
        auto& m = levels[i];
        const auto before = m;
        const auto taken = meters.takePeak ((int) (i / 2), (int) (i % 2));
        const auto peak = resumed ? 0.0f : taken;
        m.advanceFl (peak, elapsed);
        if (showPeakValues) // round 190qh (D2-VF5): the strip's highest peak since a reset
        {
            if (peakHeld.size() < levels.size() / 2)
                peakHeld.resize (levels.size() / 2, 0.0f);
            auto& held = peakHeld[i / 2];
            held = juce::jmax (held, std::isfinite (taken) ? taken : 0.0f); // (the highest since a reset, hidden or not)
        } // the bar falls ~39 dB/s (x 0.86 per 1/30 s, PeakHold::advanceFl; FL's own fall speed not measured, round 190yk);
          // FL's 2.6 s peak hold, then an accelerating fall (round 190jd)
        if (meterWaveforms && i < waveFrameMax.size()) // (round 190lr: the frame's peak for the waveform's next row)
            waveFrameMax[i] = juce::jmax (waveFrameMax[i], peak);
        // "Show only used inserts" (round 190am): an insert that receives audio always shows, whatever feeds it
        if (showUsedOnly && taken > 1.0e-4f && i >= 2 && revealed.count ((int) (i / 2)) == 0 && isHidden ((int) (i / 2)))
            woken = (int) (i / 2);
        if (m.level != before.level || m.peak != before.peak)
            moving = true;
        if (! showing)
            continue;

        // only the rows of the meter that changed by a pixel are repainted (round 174e: at the display's rate), and in
        // the Wide layouts the two thin bars beside the name, which follow the same level (round 173f)
        const auto t = (int) (i / 2);
        const auto ch = (int) (i % 2);
        if (t < (int) tabOf.size() && tabOf[(std::size_t) t] > 0 && m.level != before.level) // a folded group's tab
        {
            const auto tab = tabOf[(std::size_t) t];
            const auto rail = faderRail (tab);
            const juce::Rectangle<int> bar (stripX (tab) + foldTabWidth - 10, rail.getY() - 1, 8, rail.getHeight() + 2);
            dirty = dirty.isEmpty() ? bar : dirty.getUnion (bar);
        }
        if (t == currentShown && currentX != hiddenX && (m.level != before.level || m.peak != before.peak))
            dirty = dirty.isEmpty() ? currentMeter().expanded (1) : dirty.getUnion (currentMeter().expanded (1));
        if (isHidden (t) || isFoldTab (t))
            continue;
        const auto area = meterArea (t);
        const auto& sp = spec();
        const auto rows = meters::dirtyRows (before, m, area.getHeight(), [] (float v) { return meterPosition (v); });
        if (! rows.empty())
        {
            const juce::Rectangle<int> bar (area.getX() + ch * (sp.meterWidth + 2) - 1, area.getY() + rows.top - 1, sp.meterWidth + 2,
                                            rows.bottom - rows.top + 2);
            dirty = dirty.isEmpty() ? bar : dirty.getUnion (bar);
            // the thin bars beside the name: only the bar that moved, and (cached) over the picture as well (round 174e2)
            if (const auto bars = nameBars (t); ! bars.isEmpty()
                && (int) (meterPosition (m.level) * 64.0f) != (int) (meterPosition (before.level) * 64.0f))
            {
                const auto bw = (bars.getWidth() - 3) / 2;
                dirty = dirty.getUnion ({ bars.getX() + 1 + ch * (bw + 1) - 1, bars.getY(), bw + 2, bars.getHeight() });
            }
        }
    }

    // the VCA strips' meters show their loudest member (round 177a; nothing to do without a VCA)
    if (const auto count = engine.getSong().vcas.size(); count > 0 && showing)
    {
        vcaMetersShown.resize (count * 2, 0.0f);
        for (int i = 0; i < (int) count; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto level = vcaMeter (i, ch);
                auto& was = vcaMetersShown[(std::size_t) i * 2 + (std::size_t) ch];
                if ((int) (meterPosition (level) * 256.0f) != (int) (meterPosition (was) * 256.0f))
                {
                    const auto area = meterArea (vcaStrip (i)).expanded (1);
                    dirty = dirty.isEmpty() ? area : dirty.getUnion (area);
                }
                was = level;
            }
    }
    if (showPeakValues || showCorrelation) // round 190qh
    {
        moving = advanceExtras ((float) elapsed, showing) || moving;
        moving = moving || std::any_of (correlation.begin(), correlation.end(), [] (float c) { return c != 0.0f; });
    }
    if (meterWaveforms) // round 190lr (DF-60)
    {
        advanceWaves (elapsed, dirty, showing);
        moving = moving || std::any_of (waveQuiet.begin(), waveQuiet.end(), [] (int q) { return q < waveRows; });
    }
    // the loudness panel (round 190am; nothing while it is off): repainted when a shown number or the bar changes
    if (loudnessOn() && showing)
        if (const auto now = meters.loudness.read(); ! (now == loudnessShown))
        {
            const auto same = [] (float a, float b) { return formatLoudness (a) == formatLoudness (b); };
            const auto changed = ! same (now.shortTerm, loudnessShown.shortTerm) || ! same (now.integrated, loudnessShown.integrated)
                                 || ! same (now.truePeak, loudnessShown.truePeak)
                                 // (round 190xv: the momentary and LRA rows, when they are shown)
                                 || (loudnessRows (rows().faderTop).size() == 5
                                     && (! same (now.momentary, loudnessShown.momentary) || ! same (now.range, loudnessShown.range)));
            loudnessShown = now;
            if (changed)
            {
                const auto area = loudnessArea();
                dirty = dirty.isEmpty() ? area : dirty.getUnion (area);
            }
        }
    if (bedX != hiddenX) // round 190ya: the N-channel Master's channels (nothing while the Master is stereo)
    {
        auto changed = false;
        for (int k = 0; k < bedChannels && k < (int) bedLevels.size(); ++k)
        {
            auto& m = bedLevels[(std::size_t) k];
            const auto before = m;
            m.advanceFl (meters.takeBedPeak (k), elapsed);
            changed = changed || (int) (meterPosition (m.level) * 256.0f) != (int) (meterPosition (before.level) * 256.0f)
                      || (int) (meterPosition (m.peak) * 256.0f) != (int) (meterPosition (before.peak) * 256.0f);
            moving = moving || m.level > 0.0f || m.peak > 0.0f;
        }
        if (changed && showing)
            dirty = dirty.isEmpty() ? bedWellArea().expanded (1) : dirty.getUnion (bedWellArea().expanded (1));
        if (const auto fold = engine.masterFoldsNow(); fold != bedFoldShown) // (a device change: the caption's fold line)
        {
            bedFoldShown = fold;
            if (showing)
                repaint (bedArea());
        }
    }
    if (showPhase) // round 190y1: the phase panel (nothing read while it is off or not on screen)
    {
        advancePhase (elapsed, dirty, showing);
        moving = moving || phaseHeard || phaseCorrelation != 0.0f;
    }
    if (! dirty.isEmpty())
    {
        meterRepaintOnly = meterCacheOn; // (the cached picture under the meters stays valid: they are drawn over it)
        repaint (dirty);
        meterRepaintOnly = false;
    }
    if (woken > 0) // (one per frame is enough: the next frame brings the next)
    {
        revealed.insert (woken);
        updateSize();
        repaint();
    }
    return moving;
}

// ---------------------------------------------------------------------------

namespace
{
constexpr int panelHeader = 30;
constexpr int inputRowHeight = 30; // the input row (arm, audio input source) above the slots
constexpr int slotsTop = panelHeader + inputRowHeight;
constexpr int slotHeight = 24;
const EffectKind allEffects[] = { EffectKind::eq,     EffectKind::parametricEq, EffectKind::facetEq, EffectKind::compressor, EffectKind::limiter, EffectKind::apexLimiter,
                                      EffectKind::delay,  EffectKind::reverb,       EffectKind::chorus,     EffectKind::filter,
                                      EffectKind::distortion, EffectKind::utility, EffectKind::volumeGate,
                                      EffectKind::pitchShift, EffectKind::freqShift, EffectKind::lofi, EffectKind::effector, EffectKind::crossover, EffectKind::frequencySplitter, EffectKind::autoPan, EffectKind::vocoder, EffectKind::pitchCorrect,
                                      EffectKind::ridgeStrip, EffectKind::glowLeveler, EffectKind::hushDeEsser, EffectKind::aether, EffectKind::ember, EffectKind::kilnChannel, EffectKind::fretChannel, EffectKind::shellChannel, EffectKind::strikeShaper, EffectKind::anvilBus, EffectKind::corrode, EffectKind::soundboard, EffectKind::platter, EffectKind::timeprism, EffectKind::harmonia, EffectKind::diptych, EffectKind::surroundPanner, // LYNX's mixing suite
                                      EffectKind::lynxTune, // LYNX's own pitch corrector
                                      EffectKind::epochVerb, EffectKind::atrium, EffectKind::foilPlate, EffectKind::nebula, EffectKind::halo, EffectKind::horizon, // LYNX's reverbs
                                      EffectKind::echoform, EffectKind::spiralEcho, EffectKind::orbit, EffectKind::latticeMod, // LYNX's delay / modulation suite
                                      EffectKind::crestCompressor, EffectKind::prismMultiband, EffectKind::sentryGate, // LYNX's dynamics suite
                                      EffectKind::quellDenoiser, EffectKind::geminiDoubler, EffectKind::voiceShift, // LYNX's voice tools
                                      EffectKind::pocketDistortion, EffectKind::pocketLimiterClassic, EffectKind::pocketLimiter, EffectKind::pocketLeveller,
                                      EffectKind::pocketGate, EffectKind::pocketTranceDelay, EffectKind::pocketTapeDelay, EffectKind::pocketMultiFx, // Pocket: FL Studio Mobile's effects (round 188h)
                                      EffectKind::pocketAutoduck, EffectKind::pocketChorus, EffectKind::pocketSpacer, EffectKind::pocketStereoizer, // Pocket (round 189h)
                                      EffectKind::pocketWowFlutter, EffectKind::pocketPhaser, EffectKind::pocketFlanger, EffectKind::pocketTremolo, // Pocket (round 189h)
                                      EffectKind::pocketWaveshaper, EffectKind::pocketCompressor, EffectKind::pocketSpreader, // Pocket (round 189h)
                                      EffectKind::pocketComb, // Pocket (round 190by)
                                      EffectKind::pocketMultiband, // Pocket (round 190by)
                                      EffectKind::pocketTapeStop, // Pocket (round 190by)
                                      EffectKind::pocketEq, EffectKind::pocketGraphicEq, EffectKind::pocketFilter, // Pocket (round 190dw)
                                      EffectKind::pocketReverbClassic, EffectKind::pocketReverb2, EffectKind::pocketReverb, // Pocket (round 190dw)
                                      EffectKind::formulaController, EffectKind::peakController, EffectKind::xyController, EffectKind::xyzController,
                                      EffectKind::controlSurface, // controllers (link their output to any knob)
                                      EffectKind::patcher, // FL's Patcher: a graph of effects / instruments / plugins (REA_rodada141)
                                      EffectKind::hardwareInsert, // outboard gear through device outputs / inputs, pinged round trip (round 164d)
                                      EffectKind::fruityLimiter, EffectKind::fruityCompressor,
                                      EffectKind::fruityWaveShaper, EffectKind::fruitySoftClipper,
                                      EffectKind::reeverb2, EffectKind::reeverb1,
                                      EffectKind::fruityDelay2, EffectKind::fruityDelay3,
                                      EffectKind::stereoShaper, EffectKind::stereoEnhancer, EffectKind::transientProcessor,
                                      EffectKind::spreader, EffectKind::fruityChorus, EffectKind::hyperChorus, EffectKind::vintageChorus,
                                      EffectKind::fruityPanOMatic, EffectKind::fruityBalance, EffectKind::fruityBloodOverdrive, EffectKind::fruitySend,
                                      EffectKind::fruityDelayBank, EffectKind::fruityMultiband,
                                      EffectKind::fruityFastDist, EffectKind::fruityFlangus, EffectKind::fruityFlanger, EffectKind::fruityPhaser, EffectKind::luxeVerb,
                                      EffectKind::fruityFastLP, EffectKind::fruityFreeFilter, EffectKind::fruityFilter,
                                      EffectKind::hardcore,
                                      EffectKind::multibandDelay, EffectKind::emphasizer, EffectKind::flEmphasis, EffectKind::flFrequencyShifter, EffectKind::flLowLifter,
                                      EffectKind::flPhaseInverter, EffectKind::flCenter, EffectKind::flBassBoost, EffectKind::fl7BandEq, EffectKind::flDelay1, // round 165k
                                      EffectKind::waveCandy, EffectKind::visualizer, // visual plugins (round 164c)
                                      EffectKind::fruityMute2, EffectKind::bigClock, EffectKind::tuner, EffectKind::htmlNotebook, // round 165g
                                      EffectKind::scratcher, // round 165g (flscratch165): FL's turntable
                                      EffectKind::transmitter, // round 165g (fltrans165): FL's transient / sustain splitter
                                      EffectKind::flTransporter, // round 167f: FL's transient looper, exact
                                      // FL engines that need more than their parameters (round 142, issue #5): a new one starts from
                                      // the plugin's Default preset of the user's FL installation (core/NativeEngines.h)
                                      EffectKind::maximus, EffectKind::vocodex, EffectKind::equo, EffectKind::distructor, EffectKind::lovePhilter,
                                      EffectKind::grossBeat, EffectKind::convolver, EffectKind::flPitchShifter, EffectKind::vintagePhaser,
                                      EffectKind::squeeze, EffectKind::rhythmGain, EffectKind::newtone, EffectKind::newtime,
                                      EffectKind::edison }; // round 190cd: FL's audio editor as a slot plugin
} // namespace

const std::vector<EffectKind>& addableEffects()
{
    static const std::vector<EffectKind> list (std::begin (allEffects), std::end (allEffects));
    return list;
}

bool isFlEffect (EffectKind kind)
{
    // allEffects lists LYNX's own effects first and FL's from the Formula Controller on (the outboard gear insert is LYNX's)
    const auto& list = addableEffects();
    const auto first = std::find (list.begin(), list.end(), EffectKind::formulaController);
    const auto at = std::find (list.begin(), list.end(), kind);
    return at != list.end() && at >= first && kind != EffectKind::hardwareInsert;
}

bool addableEffectAvailable (EffectKind kind)
{
    const auto* e = natives::effectEngine (kind);
    return e == nullptr || natives::available (*e, flStudioAccess());
}

juce::String addableEffectName (EffectKind kind)
{
    const auto name = lynx::utf8text::toJuce (effectInfo (kind).name);
    // LYNX's own pitch / frequency effects sit next to FL's look-alikes (Pitch Shifter, Frequency Shifter, Pitcher)
    // in the lists: tell them apart (round 162, issue #7 review)
    if (kind == EffectKind::pitchShift || kind == EffectKind::freqShift || kind == EffectKind::pitchCorrect)
        return tr ("{0} (LYNX SHARE)", { name });
    if (const auto* e = natives::effectEngine (kind))
    {
        if (! natives::available (*e, flStudioAccess()))
            return tr ("{0} (requires FL Studio)", { name });
        if (e->beta)
            return tr ("{0} (beta)", { name });
    }
    return name;
}

std::optional<EffectSlot> newAddableEffect (EffectKind kind, double bpm)
{
    return natives::newEffect (kind, flStudioAccess(), bpm);
}

EffectsPanel::EffectsPanel (AudioEngine& e)
    : engine (e)
{
    setComponentID ("mixer.slots"); // (round 190pl: --demo, its slots as cells)
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    engine.addChangeListener (this);
    showingTimer = std::make_unique<ui::TimerWhileShowing> (*this, static_cast<juce::Timer&> (*this), 30); // (stopped while hidden; round 174f)
}

// issue #206 (round 190lw): the second press of a double-click on an empty slot. The first press opened the slot's menu at
// the mouse, so the second one reaches that menu's window: a desktop-wide listener sees it there, closes the menu (no
// item is chosen: the menu is dismissed before the button comes up) and opens the effect search. Any later press ends
// the watch; nothing runs while no slot menu was just opened.
struct EffectsPanel::SecondClickWatch final : public juce::MouseListener
{
    explicit SecondClickWatch (EffectsPanel& p) : panel (p) {}
    ~SecondClickWatch() override { stop(); }

    void start (secondclick::Press press, int slotRow)
    {
        first = press;
        row = slotRow;
        if (! listening)
            juce::Desktop::getInstance().addGlobalMouseListener (this);
        listening = true;
    }
    void stop()
    {
        if (listening)
            juce::Desktop::getInstance().removeGlobalMouseListener (this);
        listening = false;
        first = {};
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.eventComponent == &panel) // (the panel's own presses arm the watch again)
            return;
        const auto at = e.getScreenPosition();
        const auto second = e.mods.isLeftButtonDown()
                            && secondclick::isSecond (first, { at.x, at.y, (std::int64_t) juce::Time::getMillisecondCounter() },
                                                      (std::int64_t) juce::MouseEvent::getDoubleClickTimeout());
        const auto slot = row;
        stop();
        if (! second)
            return;
        juce::PopupMenu::dismissAllActiveMenus();
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EffectsPanel> (&panel), slot] {
            if (safe != nullptr)
                safe->showSlotSearch (slot);
        });
    }

    EffectsPanel& panel;
    secondclick::Press first;
    int row = -1;
    bool listening = false;
};

void EffectsPanel::armSecondClick (const juce::MouseEvent& e, int row)
{
    if (secondClick == nullptr)
        secondClick = std::make_unique<SecondClickWatch> (*this);
    const auto at = e.getScreenPosition();
    secondClick->start ({ at.x, at.y, (std::int64_t) juce::Time::getMillisecondCounter() }, row);
}

void EffectsPanel::disarmSecondClick()
{
    if (secondClick != nullptr)
        secondClick->stop();
}

EffectsPanel::~EffectsPanel()
{
    secondClick.reset();
    engine.removeChangeListener (this);
}

juce::Rectangle<int> EffectsPanel::armBounds() const
{
    return { 8, panelHeader + 2, 24, inputRowHeight - 8 };
}

juce::Rectangle<int> EffectsPanel::inputBoxBounds() const
{
    const auto left = track > 0 ? 38 : 8; // (round 190qw: the Master has no arm button, its box lines up with the slots)
    return { left, panelHeader + 2, getWidth() - 8 - left, inputRowHeight - 8 };
}

void EffectsPanel::groupIntoRack (int slot, bool all)
{
    engine.capturePluginStates(); // (the plugins' current settings go with them)
    const auto t = track;
    const auto moved = all ? patcherize::slotsForAll (engine.getSong(), t) : std::vector<int> { slot };
    // a hosted plugin's automated parameter: its value now (node k is moved slot k), so its macro starts there
    auto values = [this, t, moved] (int node, int param) -> float {
        if (node < 0 || node >= (int) moved.size())
            return -1.0f;
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (t, moved[(std::size_t) node]).get()); p != nullptr && ! p->hasCrashed())
            if (auto& instance = p->getInstance(); param >= 0 && param < instance.getParameters().size())
                return instance.getParameters()[param]->getValue();
        return -1.0f;
    };
    auto trial = engine.getSong();
    const auto at = patcherize::patcherizeSlots (trial, t, slot, all);
    if (at < 0 || ! rack::fromPatcher (trial.mixer[(std::size_t) t].effects[(std::size_t) at].patcher, values))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Group into Audio Effect Rack"),
                                                tr ("These effects can't go into a rack: remove the side-chain, or keep 16 automated parameters or fewer."));
        return;
    }
    int placed = -1;
    engine.editSong ([t, slot, all, values, &placed] (Song& song) {
        placed = patcherize::patcherizeSlots (song, t, slot, all);
        if (placed >= 0)
            rack::fromPatcher (song.mixer[(std::size_t) t].effects[(std::size_t) placed].patcher, values);
    });
    if (placed >= 0)
        selectedSlot = placed;
    repaint();
}

void EffectsPanel::timerCallback()
{
    // the input level of the shown insert (the strips read their own); decays like a meter
    const auto& mixer = engine.getSong().mixer;
    const auto hasInput = track >= 0 && track < (int) mixer.size() && mixer[(std::size_t) track].inputChannel >= 0;
    auto changed = false;

    for (int side = 0; side < 2; ++side)
    {
        const auto peak = hasInput ? engine.peekInputPeak (track, side) : 0.0f;
        const auto level = juce::jmax (peak, inputLevel[(std::size_t) side] * 0.8f);
        changed = changed || std::abs (level - inputLevel[(std::size_t) side]) > 1e-4f;
        inputLevel[(std::size_t) side] = level < 1e-4f ? 0.0f : level;
    }

    if (changed && isShowing())
        repaint (inputBoxBounds());

    // round 190zk (E-smartDisable a24bfd, LYNX extra "mixer.sleepingSlots"): the sleeping slots' LEDs dim
    if (const auto asleep = sleepingSlots(); asleep != asleepShown)
    {
        asleepShown = asleep;
        if (isShowing())
            for (int row = firstRow(), end = juce::jmin (rowCount(), firstRow() + flEffectSlots); row < end; ++row)
                repaint (ledBounds (row).expanded (3));
    }

    // another effect selected (its controls need another height): fold / unfold the EQ, scroll (round 164)
    if (const auto* s = slots(); s != nullptr && isShowing())
    {
        const auto kind = selectedSlot >= 0 && selectedSlot < (int) s->size() ? (int) (*s)[(std::size_t) selectedSlot].kind : -1;
        if (selectedSlot != fittedSlot || kind != fittedKind)
        {
            fittedSlot = selectedSlot;
            fittedKind = kind;
            refit();
        }
    }
}

std::uint32_t EffectsPanel::sleepingSlots() const
{
    const auto* times = mixerops::showSleepingSlots().load (std::memory_order_relaxed) && track >= 0 && track < maxMixerTracks
                            ? engine.getProcessTimes()
                            : nullptr;
    const auto* s = slots();
    if (times == nullptr || s == nullptr)
        return 0;
    std::uint32_t mask = 0;
    for (int i = 0; i < (int) s->size() && i < maxEffectSlots && i < 32; ++i)
        if (times->slotAsleep ((std::size_t) track * maxEffectSlots + (std::size_t) i))
            mask |= 1u << i;
    return mask;
}

void EffectsPanel::setTrack (int t)
{
    if (t != track)
        slotScroll = 0; // (round 190qf: another insert's list starts at its first slot)
    track = t;
    const auto* s = slots();
    selectedSlot = s != nullptr && ! s->empty() ? 0 : -1;
    refit();
    repaint();
}

const std::vector<EffectSlot>* EffectsPanel::slots() const
{
    const auto& mixer = engine.getSong().mixer;
    return track >= 0 && track < (int) mixer.size() ? &mixer[(std::size_t) track].effects.vec() : nullptr;
}

int EffectsPanel::rowOf (int index) const
{
    const auto* s = slots();
    if (s == nullptr || index < 0 || index >= (int) s->size())
        return -1;
    return mixerops::effectRows (*s)[(std::size_t) index];
}

int EffectsPanel::effectIn (int row) const
{
    const auto* s = slots();
    return s == nullptr ? -1 : mixerops::effectAtRow (*s, row);
}

juce::Rectangle<int> EffectsPanel::mixBounds (int slot) const
{
    return slotBounds (slot).withTrimmedRight (20).removeFromRight (24);
}

juce::Rectangle<int> EffectsPanel::ledBounds (int slot) const
{
    return slotBounds (slot).removeFromRight (20);
}

juce::Rectangle<int> EffectsPanel::arrowBounds (int slot) const
{
    return slotBounds (slot).removeFromLeft (18);
}

// --- the insert's built-in EQ and its output (FL's layout under the slots, REA round 104) ---------

namespace
{
constexpr int eqGraphHeight = 84, eqKnobsHeight = 46, outputRowHeight = 30;
constexpr float eqMinHz = 20.0f, eqMaxHz = 20000.0f, eqRangeDb = 18.0f;
const char* const eqBandNames[] = { TR_NOOP ("Low shelf"), TR_NOOP ("Peak"), TR_NOOP ("High shelf") };

juce::Colour eqBandColour (int band)
{
    return band == 0 ? juce::Colour (0xFFE0A33Au) : band == 1 ? juce::Colour (0xFF5FC27Eu) : juce::Colour (0xFF5B9BE6u);
}

// stored 0..1 <-> the band's value
float eqToValue (const TrackEq& eq, int band, int what)
{
    const auto b = (std::size_t) band;
    if (what == 0)
        return (eq.gainDb[b] + eqRangeDb) / (2.0f * eqRangeDb);
    if (what == 1)
        return std::log (eq.hz[b] / 10.0f) / std::log (1600.0f);
    return eq.width[b];
}

void eqFromValue (TrackEq& eq, int band, int what, float v)
{
    const auto b = (std::size_t) band;
    v = juce::jlimit (0.0f, 1.0f, v);
    if (what == 0)
        eq.gainDb[b] = std::round ((v * 2.0f * eqRangeDb - eqRangeDb) * 10.0f) / 10.0f;
    else if (what == 1)
        eq.hz[b] = std::round (10.0f * std::pow (1600.0f, v));
    else
        eq.width[b] = v;
}

// the EQ's response at `hz` (dB), with the filters the mixer runs (RackRenderer::applyTrackEq)
float eqResponseDb (const TrackEq& eq, double hz, double sampleRate)
{
    Biquad bands[3];
    bands[0].shelf (sampleRate, std::min ((double) eq.hz[0], sampleRate * 0.45), eq.gainDb[0], false, TrackEq::shelfSlope (eq.width[0]));
    bands[1].peaking (sampleRate, std::min ((double) eq.hz[1], sampleRate * 0.45), TrackEq::peakQ (eq.width[1]), eq.gainDb[1]);
    bands[2].shelf (sampleRate, std::min ((double) eq.hz[2], sampleRate * 0.45), eq.gainDb[2], true, TrackEq::shelfSlope (eq.width[2]));
    const auto w = juce::MathConstants<double>::twoPi * hz / sampleRate;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    double db = 0.0;
    for (int b = 0; b < 3; ++b)
    {
        if (eq.gainDb[(std::size_t) b] == 0.0f)
            continue; // a band at 0 dB is not processed (like FL)
        const auto& f = bands[b];
        const auto h = (f.b0 + f.b1 * z1 + f.b2 * z2) / (1.0 + f.a1 * z1 + f.a2 * z2);
        db += 20.0 * std::log10 (std::max (1e-9, std::abs (h)));
    }
    return (float) db;
}
} // namespace

constexpr int eqFoldBarHeight = 20;

bool EffectsPanel::eqShown() const
{
    return ! engine.getSong().cleanMixer; // clean mixer (round 163): no built-in EQ to show
}

int EffectsPanel::belowHeight (bool folded) const
{
    if (! eqShown()) // clean mixer: only the output row
        return outputRowHeight + 8;
    return outputRowHeight + eqFoldBarHeight + (folded ? 4 : eqGraphHeight + eqKnobsHeight + 14);
}

int EffectsPanel::bottomTop() const
{
    return getHeight() - belowHeight (eqFolded);
}

juce::Rectangle<int> EffectsPanel::eqFoldBounds() const
{
    if (! eqShown())
        return {};
    return { 8, bottomTop(), getWidth() - 16, eqFoldBarHeight };
}

int EffectsPanel::neededHeight (bool folded) const
{
    // the slots and the selected effect's controls (round 164: its knobs and their names and values too, they were
    // cut by the EQ at medium heights): when they don't fit with the EQ open, it folds; then the panel scrolls
    return selectedEffectBottom() + 6 + belowHeight (folded);
}


void EffectsPanel::fitToView (int w, int h, int scrollBar)
{
    viewWidth = w;
    viewHeight = h;
    scrollBarThickness = scrollBar;
    refit();
}

void EffectsPanel::refit()
{
    syncA11ySlots(); // (round 190zp-c: only with a screen reader)
    if (viewWidth <= 0 || viewHeight <= 0)
        return;
    const auto folded = eqFoldChoice == 2 || (eqFoldChoice == 0 && viewHeight < neededHeight (false));
    const auto need = neededHeight (folded);
    const auto scrolls = viewHeight < need;
    const auto changed = folded != eqFolded;
    eqFolded = folded;
    const juce::Rectangle<int> size (viewWidth - (scrolls ? scrollBarThickness : 0), juce::jmax (viewHeight, need));
    if (getWidth() != size.getWidth() || getHeight() != size.getHeight())
        setSize (size.getWidth(), size.getHeight());
    else if (changed)
        repaint();
}

juce::Rectangle<int> EffectsPanel::eqGraphBounds() const
{
    return { 8, bottomTop() + eqFoldBarHeight, getWidth() - 16 - 3 * 18 - 6, eqGraphHeight };
}

juce::Rectangle<int> EffectsPanel::eqFaderBounds (int band) const
{
    const auto graph = eqGraphBounds();
    return { graph.getRight() + 6 + band * 18, graph.getY(), 16, graph.getHeight() };
}

juce::Rectangle<int> EffectsPanel::eqKnobBounds (int band, int what) const
{
    const auto fader = eqFaderBounds (band);
    return { fader.getCentreX() - 11, eqGraphBounds().getBottom() + 2 + (what - 1) * 22, 22, 22 };
}

juce::Rectangle<int> EffectsPanel::outputBounds() const
{
    return { 34, getHeight() - outputRowHeight - 2, getWidth() - 42, outputRowHeight - 8 };
}

juce::Point<float> EffectsPanel::eqHandle (int band) const
{
    const auto graph = eqGraphBounds().toFloat().reduced (4.0f);
    const auto& eq = engine.getSong().mixer[(std::size_t) track].eq;
    const auto hz = juce::jlimit (eqMinHz, eqMaxHz, eq.hz[(std::size_t) band]);
    const auto x = graph.getX() + graph.getWidth() * std::log (hz / eqMinHz) / std::log (eqMaxHz / eqMinHz);
    const auto y = graph.getCentreY() - graph.getHeight() * 0.5f * eq.gainDb[(std::size_t) band] / eqRangeDb;
    return { x, y };
}

int EffectsPanel::eqControlAt (juce::Point<int> p) const
{
    if (slots() == nullptr || eqFolded || ! eqShown())
        return 0;
    for (int b = 0; b < 3; ++b)
    {
        if (eqFaderBounds (b).contains (p))
            return eqParamBase - b * 3;
        for (int what = 1; what <= 2; ++what)
            if (eqKnobBounds (b, what).contains (p))
                return eqParamBase - b * 3 - what;
    }
    if (eqGraphBounds().contains (p))
    {
        // the nearest handle (by distance in the graph): FL's "Tweak band N"
        int best = 0;
        float bestDistance = 1e9f;
        for (int b = 0; b < 3; ++b)
            if (const auto d = eqHandle (b).getDistanceFrom (p.toFloat()); d < bestDistance)
            {
                bestDistance = d;
                best = b;
            }
        return eqPointBase - best;
    }
    return 0;
}

void EffectsPanel::setEqFromGraph (int band, juce::Point<int> p)
{
    const auto graph = eqGraphBounds().toFloat().reduced (4.0f);
    const auto fx = juce::jlimit (0.0f, 1.0f, (p.x - graph.getX()) / graph.getWidth());
    const auto hz = juce::jlimit (10.0f, 16000.0f, std::round (eqMinHz * std::pow (eqMaxHz / eqMinHz, fx)));
    const auto db = juce::jlimit (-eqRangeDb, eqRangeDb, std::round ((graph.getCentreY() - p.y) / (graph.getHeight() * 0.5f) * eqRangeDb * 10.0f) / 10.0f);
    engine.editSong ([t = track, band, hz, db] (Song& s) {
        if (t < (int) s.mixer.size())
        {
            s.mixer[(std::size_t) t].eq.hz[(std::size_t) band] = hz;
            s.mixer[(std::size_t) t].eq.gainDb[(std::size_t) band] = db;
        }
    });
}

void EffectsPanel::paintEq (juce::Graphics& g)
{
    using namespace theme;
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size())
        return;
    const auto& eq = song.mixer[(std::size_t) track].eq;
    const auto top = bottomTop();
    g.setColour (colour::border);
    g.fillRect (8, top, getWidth() - 16, 1);

    // the title bar: click folds / unfolds the EQ (it folds by itself when the mixer is too short for it)
    if (eqShown())
    {
        const auto bar = eqFoldBounds().toFloat();
        const auto active = eq.active();
        auto chevron = bar.withWidth (14.0f).withSizeKeepingCentre (12.0f, 12.0f);
        {
            juce::Graphics::ScopedSaveState state (g);
            if (eqFolded)
                g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, chevron.getCentreX(), chevron.getCentreY()));
            icons::draw (g, Icon::chevronDown, chevron, colour::textSecondary);
        }
        g.setFont (font (type::small, true));
        g.setColour (colour::textSecondary);
        textcache::drawText (g, tr ("EQ"), bar.withTrimmedLeft (18.0f).toNearestInt(), juce::Justification::centredLeft);
        if (eq.bypassed && eq.hasBoostOrCut()) // round 177d: bypassed, its settings kept
        {
            g.setColour (colour::textDisabled);
            g.setFont (font (type::caption));
            textcache::drawText (g, tr ("bypassed"), bar.withTrimmedLeft (44.0f).toNearestInt(), juce::Justification::centredLeft);
        }
        else if (eqFolded && active) // a folded EQ that still changes the sound says so
        {
            g.setColour (colour::accent);
            g.setFont (font (type::caption));
            textcache::drawText (g, tr ("active"), bar.withTrimmedLeft (44.0f).toNearestInt(), juce::Justification::centredLeft);
        }
    }
    if (! eqFolded && eqShown())
    {
        // the response graph: frequency (log) across, ±18 dB up and down
        const auto graph = eqGraphBounds().toFloat();
        theme::fillRoundRect (g, graph, radius::sm, colour::bg1);
        g.setColour (colour::border);
        g.drawRoundedRectangle (graph.reduced (0.5f), radius::sm, 1.0f);
        const auto inner = graph.reduced (4.0f);
        g.setColour (colour::gridBeat);
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const auto x = inner.getX() + inner.getWidth() * std::log (hz / eqMinHz) / std::log (eqMaxHz / eqMinHz);
            g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
        }
        g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight());

        juce::Path curve;
        const auto sampleRate = juce::jmax (8000.0, engine.getTransport().sampleRate.load());
        for (int i = 0; i <= (int) inner.getWidth(); i += 2)
        {
            const auto hz = eqMinHz * std::pow (eqMaxHz / eqMinHz, (float) i / inner.getWidth());
            const auto db = juce::jlimit (-eqRangeDb, eqRangeDb, eqResponseDb (eq, hz, sampleRate));
            const auto y = inner.getCentreY() - inner.getHeight() * 0.5f * db / eqRangeDb;
            if (i == 0)
                curve.startNewSubPath (inner.getX(), y);
            else
                curve.lineTo (inner.getX() + (float) i, y);
        }
        // (round 190oa, DF-86: FL's curve turns orange, 255,203,106, while a right-drag sets a band's level)
        g.setColour (eqLevelDrag && isEqPoint (dragParam) ? juce::Colour (0xffffcb6a) : eq.active() ? colour::accent : colour::textSecondary.withAlpha (0.6f));
        g.strokePath (curve, juce::PathStrokeType (1.5f));

        for (int b = 0; b < 3; ++b)
        {
            const auto hot = hoverEq == eqPointBase - b || dragParam == eqPointBase - b;
            const auto handle = eqHandle (b);
            g.setColour (eqBandColour (b).withAlpha (hot ? 1.0f : 0.8f));
            g.fillEllipse (juce::Rectangle<float> (hot ? 10.0f : 8.0f, hot ? 10.0f : 8.0f).withCentre (handle));
        }

        // the gain faders (one per band) and the frequency / width knobs under them
        for (int b = 0; b < 3; ++b)
        {
            const auto fader = eqFaderBounds (b).toFloat();
            const auto hot = hoverEq == eqParamBase - b * 3 || dragParam == eqParamBase - b * 3;
            theme::fillRoundRect (g, fader.withSizeKeepingCentre (3.0f, fader.getHeight() - 6.0f), 1.5f, colour::bg0);
            g.setColour (colour::border);
            g.drawHorizontalLine ((int) fader.getCentreY(), fader.getX() + 2.0f, fader.getRight() - 2.0f);
            const auto v = eqToValue (eq, b, 0);
            const auto y = fader.getBottom() - 6.0f - v * (fader.getHeight() - 12.0f);
            theme::fillRoundRect (g, juce::Rectangle<float> (fader.getWidth() - 2.0f, 7.0f).withCentre ({ fader.getCentreX(), y }), 2.0f, hot ? colour::textPrimary : colour::textSecondary);
            g.setColour (eqBandColour (b));
            g.fillRect (juce::Rectangle<float> (fader.getWidth() - 6.0f, 1.5f).withCentre ({ fader.getCentreX(), y }));

            for (int what = 1; what <= 2; ++what)
            {
                const auto code = eqParamBase - b * 3 - what;
                drawKnob (g, eqKnobBounds (b, what).toFloat().reduced (2.0f), eqToValue (eq, b, what), false, eqBandColour (b),
                          hoverEq == code || dragParam == code);
            }
        }

        // the knob captions take the width their (translated) text needs, the title gives way (round 165o)
        const juce::Font captionFont (font (type::caption));
        const auto captionWidth = juce::jlimit (32, 70, (int) std::ceil (juce::jmax (juce::GlyphArrangement::getStringWidth (captionFont, tr ("Freq")),
                                                                                     juce::GlyphArrangement::getStringWidth (captionFont, tr ("Width")))) + 2);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::title));
        textcache::drawText (g, tr ("Equalizer"), 10, eqGraphBounds().getBottom() + 4, eqKnobBounds (0, 1).getX() - 8 - captionWidth, 20,
                             juce::Justification::centredLeft);
        g.setFont (captionFont);
        g.setColour (colour::textDisabled);
        textcache::drawText (g, tr ("Freq"), eqKnobBounds (0, 1).getX() - 2 - captionWidth, eqKnobBounds (0, 1).getY(), captionWidth, 22,
                             juce::Justification::centredRight);
        textcache::drawText (g, tr ("Width"), eqKnobBounds (0, 2).getX() - 2 - captionWidth, eqKnobBounds (0, 2).getY(), captionWidth, 22,
                             juce::Justification::centredRight);
    }

    // the audio output target
    auto box = outputBounds().toFloat();
    g.setColour (colour::border);
    g.fillRect (8, (int) box.getY() - 5, getWidth() - 16, 1);
    icons::draw (g, Icon::exportAudio, juce::Rectangle<float> (10.0f, box.getY(), 18.0f, box.getHeight()).withSizeKeepingCentre (16.0f, 16.0f),
                 colour::textSecondary);
    theme::fillRoundRect (g, box, radius::sm, hoverOutput ? colour::bg4 : colour::bg3);
    g.setColour (hoverOutput ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (box.reduced (0.5f), radius::sm, 1.0f);
    g.setColour (track == 0 ? colour::textPrimary : colour::textSecondary);
    g.setFont (font (type::body));
    textcache::drawText (g, outputName(), box.withTrimmedLeft (8.0f).withTrimmedRight (18.0f).toNearestInt(), juce::Justification::centredLeft, true);
    icons::draw (g, Icon::chevronDown, box.removeFromRight (18.0f).reduced (4.0f).translated (-2.0f, 0.0f), colour::textSecondary);
}

juce::String EffectsPanel::outputName() const
{
    if (track == 0 && const_cast<AudioEngine&> (engine).getDeviceManager().getCurrentAudioDevice() == nullptr)
        return tr ("(no audio device)");
    return mixeroutput::label (engine, track);
}

void EffectsPanel::showOutputMenu()
{
    mixeroutput::showMenu (engine, track, this, localAreaToGlobal (outputBounds()));
}

namespace mixeroptions
{
std::function<void()> changed;
std::function<void (bool)> setShowUsedOnly;
std::function<void (bool)> setShowLoudness;
std::function<void (bool)> setShowLoudnessSimple; // round 190y1
std::function<void (bool)> setShowPhase; // round 190y1
std::function<void (bool)> setShowStripInserts;
std::function<void (bool)> setShowPeakValues, setShowCorrelation; // (rollup 0.1.32 step 2)
std::function<void (std::vector<int>, std::function<void (const std::vector<juce::File>&, const exportopts::Options&)>)> renderTracks;
std::function<void (int)> pickAudioClip;
std::function<void (std::vector<int>)> selectPlaylistTracks;

namespace
{
void notifyChanged()
{
    if (changed)
        changed();
}

void askNumber (const juce::String& title, const juce::String& text, int value, int lo, int hi, std::function<void (int)> done)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("n", juce::String (value));
    w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, lo, hi, done = std::move (done)] (int result) {
        if (result == 1)
            done (juce::jlimit (lo, hi, w->getTextEditorContents ("n").trim().getIntValue()));
    }), true);
}
} // namespace

juce::PopupMenu snapshotsMenu (AudioEngine& engine)
{
    // Round 190hp (slice B16 of the 0.1.28 pain report; LYNX's own, core/MixSnapshots.h): take, recall and compare whole
    // mixes. Each change is one undo step.
    const auto& song = engine.getSong();
    juce::PopupMenu menu;
    const auto count = (int) song.mixSnapshots.size();
    const auto full = count >= maxMixSnapshots;
    menu.addItem (full ? tr ("Take snapshot (at most {0})", { juce::String (maxMixSnapshots) }) : tr ("Take snapshot"), ! full, false, [&engine] {
        int made = -1;
        engine.editSong ([&made] (Song& s) { made = mixsnap::take (s, tr ("Snapshot").toStdString()); });
        if (made >= 0)
            ui::postHint ({ tr ("Mix saved as \"{0}\"", { lynx::utf8text::toJuce (engine.getSong().mixSnapshots[(std::size_t) made].name) }), {}, false, false }, 2500);
    });
    const auto ab = mixsnap::canCompare (song);
    menu.addItem (ab ? tr ("Compare A/B: back to \"{0}\"", { lynx::utf8text::toJuce (song.mixSnapshots[(std::size_t) song.mixSnapshotPrevious].name) })
                     : tr ("Compare A/B"),
                  ab, false, [&engine] { engine.editSong ([] (Song& s) { mixsnap::compareAB (s); }); });
    if (count == 0)
        return menu;
    menu.addSeparator();
    for (int i = 0; i < count; ++i)
    {
        const auto& snap = song.mixSnapshots[(std::size_t) i];
        const auto name = lynx::utf8text::toJuce (snap.name);
        // ticked: the mix is this snapshot now
        const auto now = mixsnap::matches (song, snap);
        juce::PopupMenu one;
        one.addItem (tr ("Recall"), true, false, [&engine, i] { engine.editSong ([i] (Song& s) { mixsnap::recall (s, i); }); });
        one.addItem (tr ("Update to the current mix"), ! now, false, [&engine, i] { engine.editSong ([i] (Song& s) { mixsnap::update (s, i); }); });
        one.addItem (tr ("Rename..."), [&engine, i, name] {
            auto* w = new juce::AlertWindow (tr ("Rename snapshot"), {}, juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", name);
            w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([w, &engine, i] (int result) {
                const auto typed = w->getTextEditorContents ("name").trim().toStdString();
                if (result == 1 && ! typed.empty())
                    engine.editSong ([i, typed] (Song& s) { mixsnap::rename (s, i, typed); });
            }), true);
        });
        one.addSeparator();
        one.addItem (tr ("Delete"), [&engine, i] { engine.editSong ([i] (Song& s) { mixsnap::remove (s, i); }); });
        menu.addSubMenu (name + (i == song.mixSnapshotCurrent ? "  (A)" : i == song.mixSnapshotPrevious ? "  (B)" : ""), one, true, juce::Image(), now);
    }
    return menu;
}

void addItems (juce::PopupMenu& menu, AudioEngine& engine, bool newProjects)
{
    const auto& song = engine.getSong();
    menu.addItem (tr ("Clean mixer: no built-in EQ on the inserts (this project)"), true, song.cleanMixer, [&engine] {
        const auto on = ! engine.getSong().cleanMixer;
        engine.editSong ([on] (Song& s) { s.cleanMixer = on; });
        const auto& mixer = engine.getSong().mixer;
        const auto withEq = std::count_if (mixer.begin(), mixer.end(), [] (const MixerTrack& t) { return t.eq.active(); });
        if (on && withEq > 0) // nothing is lost: switching it off brings the EQ back as it was
            ui::postHint ({ tr ("Clean mixer: the EQ of {0} insert(s) is bypassed and hidden (kept in the project)", { juce::String ((int) withEq) }), {}, false, false }, 5000);
    });
    // LYNX option (round 190y): the old cheap mute; FL keeps a muted insert's effects running (and showing its level)
    menu.addItem (tr ("Muted inserts don't process (LYNX, saves CPU; this project)"), true, song.mutedInsertsSkip, [&engine] {
        const auto on = ! engine.getSong().mutedInsertsSkip;
        engine.editSong ([on] (Song& s) { s.mutedInsertsSkip = on; });
        if (on)
            ui::postHint ({ tr ("Muted inserts skip their effects: a Fruity Send or controller in one goes quiet, its meter stops, and its effects start fresh when unmuted (FL keeps them running)"), {}, false, false }, 6000);
    });
    menu.addItem (tr ("Show only used inserts"), true, MixerStrips::showUsedOnly, [] {
        const auto on = ! MixerStrips::showUsedOnly;
        if (setShowUsedOnly)
            setShowUsedOnly (on);
        else
            MixerStrips::showUsedOnly = on;
        notifyChanged();
    });
    // LYNX's own (issue #154 part 2, round 190io; off = FL's mixer): each strip lists its insert's effects
    menu.addItem (tr ("Insert effects on the strips (LYNX)"), true, MixerStrips::showStripInserts, [] {
        const auto on = ! MixerStrips::showStripInserts;
        if (setShowStripInserts)
            setShowStripInserts (on);
        else
            MixerStrips::showStripInserts = on;
        notifyChanged();
    });
    // LYNX's own (round 190am; off = FL's mixer): the Master's loudness in LUFS and its true peak, beside the Master
    // (round 190y1: in the Simple layout the item is that layout's own switch, on by default)
    menu.addItem (tr ("Loudness meter beside the Master (LYNX)"), true, MixerStrips::loudnessOn(), [] {
        const auto on = ! MixerStrips::loudnessOn();
        if (layoutstyle::current() == layoutstyle::Style::simple)
        {
            if (setShowLoudnessSimple)
                setShowLoudnessSimple (on);
            else
                MixerStrips::showLoudnessSimple = on;
        }
        else if (setShowLoudness)
            setShowLoudness (on);
        else
            MixerStrips::showLoudness = on;
        notifyChanged();
    });
    // LYNX's own (round 190y1, pro audit C35; off = FL's mixer): the Master's stereo correlation and a goniometer
    menu.addItem (tr ("Phase meter beside the Master (LYNX)"), true, MixerStrips::showPhase, [] {
        const auto on = ! MixerStrips::showPhase;
        if (setShowPhase)
            setShowPhase (on);
        else
            MixerStrips::showPhase = on;
        notifyChanged();
    });
    menu.addSubMenu (tr ("Mix snapshots (LYNX)"), snapshotsMenu (engine));
    menu.addItem (tr ("Remove unused inserts at the end"), song.mixer.size() > 1 && ! song.insertInUse ((int) song.mixer.size() - 1), false, [&engine] {
        int removed = 0;
        engine.editSong ([&removed] (Song& s) { removed = mixerops::removeUnusedTrailingInserts (s); });
        ui::postHint ({ removed == 1 ? tr ("Removed 1 unused insert") : tr ("Removed {0} unused inserts", { juce::String (removed) }), {}, false, false }, 3000);
    });
    // LYNX's option (round 186c, pain point 1; off = FL, which drops them): a deleted insert's incoming sends stay greyed
    menu.addItem (tr ("Keep links to deleted inserts, greyed (LYNX)"), true, MixerStrips::keepLostLinks, [] {
        MixerStrips::keepLostLinks = ! MixerStrips::keepLostLinks;
        notifyChanged();
    });
    // LYNX's addition (round 186c, pain point 4; off by default): the mixer's groups mirror the Playlist's track groups
    menu.addItem (tr ("Mixer groups follow the Playlist (LYNX)"), true, MixerStrips::followPlaylist, [&engine] {
        MixerStrips::followPlaylist = ! MixerStrips::followPlaylist;
        if (MixerStrips::followPlaylist)
            engine.editSong ([] (Song& s) { mixerops::followPlaylistGroups (s); });
        notifyChanged();
    });
    menu.addItem (tr ("Arrange inserts like the Playlist"), ! mixerops::playlistOrderInserts (song).empty(), false, [&engine] {
        int moved = 0;
        engine.editSongStructural ([&moved] (Song& s) { moved = mixerops::arrangeLikePlaylist (s); });
        ui::postHint ({ tr ("{0} insert(s) moved to follow the Playlist", { juce::String (moved) }), {}, false, false }, 3000);
    });

    if (! newProjects)
        return;

    auto& d = newProjectDefaults();
    menu.addSectionHeader (tr ("New projects"));
    {
        juce::PopupMenu inserts;
        bool listed = false;
        for (int n : { 0, 1, 2, 4, 8, 12, 16, 24, 32, 48, 64, 100, 125 })
        {
            listed = listed || n == d.inserts;
            inserts.addItem (n == NewProjectDefaults::defaultInserts ? tr ("{0} (default)", { juce::String (n) }) : juce::String (n), true, n == d.inserts, [n] {
                newProjectDefaults().inserts = n;
                notifyChanged();
            });
        }
        inserts.addItem (listed ? tr ("Other...") : tr ("Other ({0})...", { juce::String (d.inserts) }), true, ! listed, [] {
            askNumber (tr ("Inserts in new projects"),
                       tr ("How many mixer inserts a new project starts with (0 to {0}). More are added when you need them.", { juce::String (maxMixerTracks - 1) }),
                       newProjectDefaults().inserts, 0, maxMixerTracks - 1, [] (int n) {
                           newProjectDefaults().inserts = n;
                           notifyChanged();
                       });
        });
        menu.addSubMenu (tr ("Inserts in new projects ({0})", { juce::String (d.inserts) }), inserts);
    }
    {
        juce::PopupMenu chain;
        const std::pair<const char*, MasterChain> chains[] = { { TR_NOOP ("Empty (nothing on the Master)"), MasterChain::empty },
                                                               { TR_NOOP ("Soft clipper only"), MasterChain::clipper },
                                                               { TR_NOOP ("LYNX SHARE default (limiter)"), MasterChain::lynxDefault } };
        for (const auto& [label, c] : chains)
            chain.addItem (tr (label), true, d.master == c, [c = c] {
                newProjectDefaults().master = c;
                notifyChanged();
            });
        menu.addSubMenu (tr ("Master chain in new projects"), chain);
    }
    menu.addItem (tr ("Clean mixer in new projects (no built-in EQ)"), true, d.cleanMixer, [] {
        newProjectDefaults().cleanMixer = ! newProjectDefaults().cleanMixer;
        notifyChanged();
    });
    {
        juce::PopupMenu tracks;
        for (int n : { 4, 8, 16, 24, 32, 64, 100 })
            tracks.addItem (n == 16 ? tr ("{0} (default)", { juce::String (n) }) : juce::String (n), true, n == d.playlistTracks, [n] {
                newProjectDefaults().playlistTracks = n;
                notifyChanged();
            });
        menu.addSubMenu (tr ("Playlist tracks shown ({0})", { juce::String (d.playlistTracks) }), tracks);
    }
    // round 190oo (design review CS O-2, a LYNX extra): Live's new set — a strip on every Clip-launch column
    menu.addItem (tr ("New Clip-launch projects: a mixer track for every track"), true, d.clipLaunchStrips, [] {
        newProjectDefaults().clipLaunchStrips = ! newProjectDefaults().clipLaunchStrips;
        notifyChanged();
    });
}
} // namespace mixeroptions

namespace mixeroutput
{
namespace
{
juce::String modeSuffix (OutputMode mode)
{
    switch (mode)
    {
        case OutputMode::stereo: return {};
        case OutputMode::monoSum: return " " + tr ("(mono)");
        case OutputMode::monoLeft: return " " + tr ("(mono, L)");
        case OutputMode::monoRight: return " " + tr ("(mono, R)");
    }
    return {};
}
} // namespace

bool isCustom (const AudioEngine& engine, int track)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size())
        return false;
    const auto channel = mixer[(std::size_t) track].outputChannel;
    return track == 0 ? channel != outputDefault : channel >= 0;
}

juce::String label (const AudioEngine& engine, int track, bool compact)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size())
        return {};

    const auto& mt = mixer[(std::size_t) track];
    auto channel = mt.outputChannel;
    auto mode = mt.outputMode;
    if (track == 0 && channel == outputDefault)
        channel = 0, mode = OutputMode::stereo;
    if (channel < 0)
        return tr ("(none)");

    const auto names = engine.getOutputChannelNames();
    const auto missing = ! outputAvailable (channel, mode, (int) names.size())
                         || ! engine.isOutputChannelOpen (channel) || (mode == OutputMode::stereo && ! engine.isOutputChannelOpen (channel + 1));

    if (compact) // the strip badge: the channel numbers only
    {
        auto text = juce::String::fromUTF8 ("\xe2\x86\x92 ") + juce::String (channel + 1);
        if (mode == OutputMode::stereo)
            text << "-" << (channel + 2);
        else
            text << (mode == OutputMode::monoLeft ? " L" : mode == OutputMode::monoRight ? " R" : " m");
        return missing ? text + " ?" : text;
    }

    auto nameOf = [&] (int c) {
        return c < (int) names.size() ? lynx::utf8text::toJuce (names[(std::size_t) c]) : tr ("Out {0}", { juce::String (c + 1) });
    };
    auto text = mode == OutputMode::stereo ? nameOf (channel) + " - " + nameOf (channel + 1) : nameOf (channel);
    text += modeSuffix (mode);
    if (missing)
        text += " " + tr ("(missing)");
    return text;
}

void showMenu (AudioEngine& engine, int track, juce::Component* target, juce::Rectangle<int> screenArea)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size())
        return;

    const auto& mt = mixer[(std::size_t) track];
    const auto names = engine.getOutputChannelNames();
    const auto custom = isCustom (engine, track);
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Audio output target"));

    auto set = [&engine, track] (int channel, OutputMode mode) {
        return [&engine, track, channel, mode] { engine.setTrackOutput (track, channel, mode); };
    };

    if (track == 0)
    {
        const auto first = names.size() >= 2 ? lynx::utf8text::toJuce (names[0]) + " - " + lynx::utf8text::toJuce (names[1])
                                             : tr ("first output pair");
        menu.addItem (first + "  " + tr ("(default)"), true, mt.outputChannel == outputDefault, set (outputDefault, OutputMode::stereo));
        menu.addItem (tr ("(none)"), true, mt.outputChannel == outputNone, set (outputNone, OutputMode::stereo));
    }
    else
        menu.addItem (tr ("(none) - through the Master only"), true, ! custom, set (outputDefault, OutputMode::stereo));

    if (custom && (track > 0 || mt.outputChannel >= 0))
        menu.addItem (label (engine, track), true, true, nullptr); // the current target (also when missing)

    // the optional direct outputs: stereo pairs, then every channel alone
    juce::PopupMenu direct;
    direct.addItem (track == 0 ? tr ("Optional: send the Master to other outputs of your audio interface")
                               : tr ("Optional: also send this insert straight to an output of your audio interface, e.g. a mono output"),
                    false, false, nullptr);
    if (names.empty())
        direct.addItem (tr ("No audio device is open"), false, false, nullptr);

    const auto targets = outputTargets (names);
    auto pairsHeader = false, monoHeader = false;
    for (const auto& t : targets)
    {
        const auto name = lynx::utf8text::toJuce (t.name);
        if (t.mode == OutputMode::stereo)
        {
            if (! std::exchange (pairsHeader, true))
                direct.addSectionHeader (tr ("Stereo pair"));
            direct.addItem (name, true, mt.outputChannel == t.channel && mt.outputMode == OutputMode::stereo, set (t.channel, OutputMode::stereo));
            continue;
        }

        if (! std::exchange (monoHeader, true))
            direct.addSectionHeader (tr ("Mono (one output)"));
        const auto here = mt.outputChannel == t.channel && mt.outputMode != OutputMode::stereo;
        juce::PopupMenu modes;
        modes.addItem (tr ("Sum of L + R (mono)"), true, here && mt.outputMode == OutputMode::monoSum, set (t.channel, OutputMode::monoSum));
        modes.addItem (tr ("Left side only"), true, here && mt.outputMode == OutputMode::monoLeft, set (t.channel, OutputMode::monoLeft));
        modes.addItem (tr ("Right side only"), true, here && mt.outputMode == OutputMode::monoRight, set (t.channel, OutputMode::monoRight));
        direct.addSubMenu (name, modes, true, nullptr, here);
    }

    if (! names.empty() && names.size() <= 2)
        direct.addItem (tr ("This audio device has 2 outputs; an interface with more outputs lists all of them here"), false, false, nullptr);

    menu.addSeparator();
    // issue #289 (round 190ya, LYNX extras): the Master's channel layout; an insert's channel of the Master
    if (track == 0)
    {
        juce::PopupMenu layouts;
        addMasterChannelsItems (layouts, engine);
        menu.addSubMenu (tr ("Master channels (LYNX)") + ": " + layoutText (surround::layoutOf (engine.getSong().masterChannels)), layouts);
    }
    else
        menu.addSubMenu (tr ("To Master channel (LYNX)"), masterChannelMenu (engine, track), mt.toMaster, nullptr, mt.masterChannel >= 0);
    menu.addSubMenu (track == 0 ? tr ("Hardware output") : tr ("Send to hardware output (optional)"), direct, true, nullptr, custom && mt.outputChannel >= 0);
    if (custom)
        menu.addItem (track == 0 ? tr ("Back to the default output") : tr ("Back to Master only"), set (outputDefault, OutputMode::stereo));

    menu.addSeparator();
    menu.addItem (tr ("Audio settings..."), [] {
        if (mixerinput::openAudioSettings)
            mixerinput::openAudioSettings();
    });

    auto options = juce::PopupMenu::Options();
    if (target != nullptr)
        options = options.withTargetComponent (target);
    if (! screenArea.isEmpty())
        options = options.withTargetScreenArea (screenArea);
    else if (target != nullptr)
        options = options.withMousePosition();
    menu.showMenuAsync (options);
}

juce::String layoutText (int channels)
{
    return channels <= 2 ? tr ("Stereo") : juce::String (surround::layoutName (channels));
}

juce::String badge (const AudioEngine& engine, int track)
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size())
        return {};
    juce::String text;
    if (isCustom (engine, track))
        text = label (engine, track, true);
    const auto& mt = song.mixer[(std::size_t) track];
    if (const auto bed = masterBedRoute (mt, song.masterChannels); track > 0 && mt.toMaster && bed.first >= 0)
    {
        const auto n = surround::layoutOf (song.masterChannels);
        auto name = juce::String (surround::channelLabel (n, bed.first));
        if (bed.second == OutputMode::stereo)
            name << "-" << surround::channelLabel (n, bed.first + 1);
        text << (text.isEmpty() ? "" : " ") << name; // (the speaker alone: "M LFE" did not fit a strip at 100 %)
    }
    return text;
}

void addMasterChannelsItems (juce::PopupMenu& menu, AudioEngine& engine)
{
    const auto& song = engine.getSong();
    const auto now = surround::layoutOf (song.masterChannels);
    menu.addSectionHeader (tr ("Master channels (LYNX)"));
    for (const auto n : surround::layouts)
    {
        auto text = layoutText (n);
        if (n > 2)
        {
            juce::StringArray names;
            for (int k = 0; k < n; ++k)
                names.add (surround::channelLabel (n, k));
            text << "  (" << names.joinIntoString (" ") << ")";
        }
        menu.addItem (text, true, n == now, [&engine, n] { engine.setMasterChannels (n); });
    }
    menu.addSeparator();
    menu.addItem (tr ("Fold down to stereo for monitoring"), now > 2, song.masterFoldDown, [&engine] { engine.setMasterFoldDown (! engine.getSong().masterFoldDown); });
    if (now > 2 && ! song.masterFoldDown && engine.masterFoldsNow())
        menu.addItem (tr ("Folding to stereo now: the audio device has fewer open outputs"), false, false, nullptr);
    menu.addItem (tr ("Channels 1-2 are the Master's own pair (its effects and EQ); the others pass its fader and go to the next outputs"), false, false, nullptr);
}

juce::PopupMenu masterChannelMenu (AudioEngine& engine, int track)
{
    juce::PopupMenu menu;
    const auto& song = engine.getSong();
    if (track <= 0 || track >= (int) song.mixer.size())
        return menu;
    const auto& mt = song.mixer[(std::size_t) track];
    const auto n = surround::layoutOf (song.masterChannels);
    const auto bed = masterBedRoute (mt, n);
    auto set = [&engine, track] (int channel, OutputMode mode) { return [&engine, track, channel, mode] { engine.setTrackMasterChannel (track, channel, mode); }; };
    menu.addItem (tr ("The Master's pair (default)"), true, bed.first < 0, set (-1, OutputMode::monoSum));
    menu.addSectionHeader (tr ("One channel (mono)"));
    for (int k = 0; k < n; ++k)
    {
        const auto here = bed.first == k && bed.second != OutputMode::stereo;
        const auto name = juce::String (k + 1) + "  " + surround::channelLabel (n, k);
        juce::PopupMenu modes;
        modes.addItem (tr ("Sum of L + R (mono)"), true, here && bed.second == OutputMode::monoSum, set (k, OutputMode::monoSum));
        modes.addItem (tr ("Left side only"), true, here && bed.second == OutputMode::monoLeft, set (k, OutputMode::monoLeft));
        modes.addItem (tr ("Right side only"), true, here && bed.second == OutputMode::monoRight, set (k, OutputMode::monoRight));
        menu.addSubMenu (name, modes, true, nullptr, here);
    }
    if (n > 2)
    {
        menu.addSectionHeader (tr ("Stereo pair"));
        for (int k = 2; k + 1 < n; k += 2)
        {
            const auto name = juce::String (k + 1) + "-" + juce::String (k + 2) + "  " + surround::channelLabel (n, k) + " - " + surround::channelLabel (n, k + 1);
            menu.addItem (name, true, bed.first == k && bed.second == OutputMode::stereo, set (k, OutputMode::stereo));
        }
    }
    else
        menu.addItem (tr ("The Master is stereo: set it to 5.1, 7.1 or 7.1.4 in its output menu for more channels"), false, false, nullptr);
    if (! mt.toMaster)
        menu.addItem (tr ("This insert's route to the Master is off"), false, false, nullptr);
    return menu;
}

juce::PopupMenu surroundBedMenu (AudioEngine& engine, int track, const std::vector<int>& selection)
{
    juce::PopupMenu menu;
    const auto& song = engine.getSong();
    std::vector<int> picked;
    for (const auto t : selection)
        if (t > 0 && t < (int) song.mixer.size())
            picked.push_back (t);
    const auto fromSelection = picked.size() >= 2;
    for (const auto n : { 6, 8, 12 })
    {
        auto inserts = picked;
        if (! fromSelection) // this insert and the ones after it
        {
            inserts.clear();
            for (int t = juce::jmax (1, track); t < (int) song.mixer.size() && (int) inserts.size() < n; ++t)
                inserts.push_back (t);
        }
        const auto used = juce::jmin ((int) inserts.size(), n);
        if (used < 1)
            continue;
        const auto text = tr ("{0} bed: inserts {1} to {2}", { layoutText (n), juce::String (inserts.front()), juce::String (inserts[(std::size_t) used - 1]) });
        menu.addItem (text, used >= 2, false, [&engine, inserts, n] {
            if (const auto count = engine.setupSurroundBed (inserts, n); count > 0)
            {
                ui::Hint h;
                h.text = tr ("{0} inserts now play into the Master's channels 1 to {0} (named, colored, in one VCA)", { juce::String (count) });
                ui::postNotice (h);
            }
        });
    }
    menu.addSeparator();
    menu.addItem (fromSelection ? tr ("Uses the selected inserts, in order") : tr ("Uses this insert and the ones after it; select inserts first to choose them"), false, false, nullptr);
    return menu;
}
} // namespace mixeroutput

// FL 2026.2's effect slots (PR #260 by codewithamoako, round 190qf; FL's video "Coming to FL Studio 2026.2: Mixer
// updates"): the list keeps the height of FL's 10 rows and scrolls when the insert has more (a thin bar on its right);
// the "+" tab centred under it adds one slot and shows it. A row scrolled out of view has empty bounds.
constexpr int slotScrollBarWidth = 6, addTabHeight = 12;

juce::Rectangle<int> EffectsPanel::slotBounds (int slot) const
{
    const auto first = firstRow();
    if (slot < first || slot >= first + flEffectSlots)
        return {};
    return { 8, slotsTop + (slot - first) * slotHeight, getWidth() - 16 - (slotsScroll() ? slotScrollBarWidth + 2 : 0), slotHeight - 3 };
}

int EffectsPanel::rowCount() const
{
    const auto& song = engine.getSong();
    return track >= 0 && track < (int) song.mixer.size() ? mixerops::effectRowCount (song.mixer[(std::size_t) track]) : flEffectSlots;
}

int EffectsPanel::firstRow() const
{
    return juce::jlimit (0, juce::jmax (0, rowCount() - flEffectSlots), slotScroll);
}

juce::Rectangle<int> EffectsPanel::listBounds() const
{
    return { 8, slotsTop, getWidth() - 16, flEffectSlots * slotHeight - 3 };
}

juce::Rectangle<int> EffectsPanel::slotScrollBounds() const
{
    if (! slotsScroll())
        return {};
    return listBounds().removeFromRight (slotScrollBarWidth);
}

juce::Rectangle<int> EffectsPanel::addTabBounds() const
{
    const auto list = listBounds();
    return { list.getCentreX() - 30, list.getBottom() + 2, 60, addTabHeight };
}

int EffectsPanel::slotsBottom() const
{
    return listBounds().getBottom() + 3 + addTabHeight;
}

void EffectsPanel::scrollSlotsTo (int first)
{
    const auto was = firstRow();
    slotScroll = juce::jlimit (0, juce::jmax (0, rowCount() - flEffectSlots), first);
    if (firstRow() != was)
    {
        hoverSlot = -1;
        repaint (listBounds().expanded (2));
    }
}

void EffectsPanel::revealRow (int row)
{
    const auto first = firstRow();
    if (row < first)
        scrollSlotsTo (row);
    else if (row >= first + flEffectSlots)
        scrollSlotsTo (row - flEffectSlots + 1);
}

void EffectsPanel::addSlotRow()
{
    bool added = false;
    engine.editSong ([t = track, &added] (Song& song) { added = mixerops::addEffectRow (song, t); });
    if (added)
        revealRow (rowCount() - 1); // (FL shows the new slot)
    refit();
    repaint();
}

void EffectsPanel::showAddTabMenu()
{
    // LYNX's own (FL 2026.2's notes and video show no way to take a slot away): a right-click on the "+" tab removes the
    // last slot when it is empty
    const auto rows = rowCount();
    juce::PopupMenu menu;
    menu.addItem (tr ("Add slot"), rows < maxEffectSlots, false, [this] { addSlotRow(); });
    menu.addItem (tr ("Remove slot"), rows > 1 && effectIn (rows - 1) < 0, false, [this] {
        engine.editSong ([t = track] (Song& song) { mixerops::removeEffectRow (song, t); });
        scrollSlotsTo (slotScroll);
        refit();
        repaint();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

namespace
{
// parameters shown as knobs: in the rhythmic envelope, only those of the points in use
int shownParams (const EffectSlot& slot)
{
    const auto all = (int) effectInfo (slot.kind).params.size();
    if (slot.kind == EffectKind::rhythmGain)
        return std::min (all, 2 + 3 * (int) std::lround (slot.params[1] * 12.0f));
    if (slot.kind == EffectKind::lynxTune) // the note switches are the keyboard strip above the knobs
        return std::min (all, (int) lynxtune::noteC);
    return all;
}
} // namespace

juce::Rectangle<int> EffectsPanel::knobBounds (int param) const
{
    return knobBoundsIn (param, bottomTop());
}

juce::Rectangle<int> EffectsPanel::knobBoundsIn (int param, int areaBottom) const
{
    auto top = slotsBottom() + 40;
    // many parameters (Effector: 12): 4 columns and shorter rows to fit the height
    int count = 0;
    if (const auto* s = slots(); ! gateSelected() && s != nullptr && selectedSlot >= 0 && selectedSlot < (int) s->size())
        count = shownParams ((*s)[(std::size_t) selectedSlot]);
    const auto columns = count > 9 ? 4 : 3;
    const auto w = (getWidth() - 16) / columns;
    const auto rows = juce::jmax (1, (count + columns - 1) / columns);
    const auto rowHeight = count > 9 ? juce::jlimit (64, 86, (areaBottom - top - 4) / rows) : 86;

    // volume gate: the 32 steps are bars (gateStepsBounds); the knobs are mix/attack/release
    if (gateSelected())
    {
        if (param < 32)
            return {};
        param -= 32;
        top = gateStepsBounds().getBottom() + 22;
    }
    if (vocoderSelected()) // the band levels above the knobs
        top = bandLevelsBounds().getBottom() + 22;
    if (tuneSelected()) // LYNX Tune's note keyboard above the knobs
        top = tuneKeysBounds().getBottom() + 22;

    return { 8 + (param % columns) * w, top + (param / columns) * rowHeight, w, rowHeight - 4 };
}

int EffectsPanel::selectedEffectBottom() const
{
    const auto slotsEnd = slotsBottom();
    auto bottom = slotsEnd + 64; // the effect's title row
    const auto* s = slots();
    if (s == nullptr || selectedSlot < 0 || selectedSlot >= (int) s->size())
        return bottom;
    const auto& slot = (*s)[(std::size_t) selectedSlot];
    if (slot.kind == EffectKind::plugin || isSoundgoodizerApprox (slot))
        return juce::jmax (bottom, pluginButtonBounds().getBottom() + 34 + 40);
    if (slot.kind == EffectKind::parametricEq || slot.kind == EffectKind::facetEq)
        return juce::jmax (bottom, pluginButtonBounds().getBottom() + 10 + 120);
    if (slot.kind == EffectKind::parallel)
        return juce::jmax (bottom, knobBoundsIn (0, 0).getY() - 28 + 20 + 22 * (int) slot.branches.size());
    const auto count = gateSelected() ? 35 : shownParams (slot);
    for (int p = 0; p < count; ++p)
        if (const auto r = knobBoundsIn (p, 0); ! r.isEmpty()) // (tight grids at their shortest rows)
            bottom = juce::jmax (bottom, r.getY() + juce::jlimit (30, 44, r.getHeight() - 30) + 32); // knob, name, value
    return bottom;
}

bool EffectsPanel::gateSelected() const
{
    const auto* s = slots();
    return s != nullptr && selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::volumeGate;
}

juce::Rectangle<int> EffectsPanel::gateStepsBounds() const
{
    return { 10, slotsBottom() + 40, getWidth() - 20, 90 };
}

void EffectsPanel::setGateStep (juce::Point<int> p)
{
    const auto area = gateStepsBounds();
    const auto step = juce::jlimit (0, 31, (int) ((p.x - area.getX()) * 32 / juce::jmax (1, area.getWidth())));
    const auto value = juce::jlimit (0.0f, 1.0f, (float) (area.getBottom() - p.y) / (float) area.getHeight());
    engine.editSong ([t = track, slot = selectedSlot, step, value] (Song& song) {
        song.mixer[(std::size_t) t].effects[(std::size_t) slot].params[(std::size_t) step] = value;
    });
}

bool EffectsPanel::vocoderSelected() const
{
    const auto* s = slots();
    return s != nullptr && selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::vocoder;
}

bool EffectsPanel::tuneSelected() const
{
    const auto* s = slots();
    return s != nullptr && selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::lynxTune;
}

juce::Rectangle<int> EffectsPanel::tuneKeysBounds() const
{
    return { 10, slotsBottom() + 40, getWidth() - 20, 54 };
}

namespace
{
// LYNX Tune's keyboard strip: one octave, white keys in a row, black keys on top (C … B → key rectangles)
juce::Rectangle<float> tuneKeyRect (juce::Rectangle<float> area, int pc)
{
    static constexpr int whiteIndex[12] { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    static constexpr float blackAt[12] { 0, 1.0f, 0, 2.0f, 0, 0, 4.0f, 0, 5.0f, 0, 6.0f, 0 };
    const auto w = area.getWidth() / 7.0f;
    if (whiteIndex[pc] >= 0)
        return { area.getX() + whiteIndex[pc] * w, area.getY(), w, area.getHeight() };
    return { area.getX() + blackAt[pc] * w - w * 0.3f, area.getY(), w * 0.6f, area.getHeight() * 0.58f };
}

int tuneKeyAt (juce::Rectangle<float> area, juce::Point<float> p)
{
    for (int pc = 0; pc < 12; ++pc) // black keys first: they lie on top
        if ((pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10) && tuneKeyRect (area, pc).contains (p))
            return pc;
    for (int pc = 0; pc < 12; ++pc)
        if (tuneKeyRect (area, pc).contains (p))
            return pc;
    return -1;
}
} // namespace

void EffectsPanel::toggleTuneNote (juce::Point<int> p)
{
    const auto pc = tuneKeyAt (tuneKeysBounds().toFloat(), p.toFloat());
    if (pc < 0)
        return;
    engine.editSong ([t = track, slot = selectedSlot, pc] (Song& song) {
        auto& v = song.mixer[(std::size_t) t].effects[(std::size_t) slot].params[(std::size_t) (lynxtune::noteC + pc)];
        v = v >= 0.5f ? 0.0f : 1.0f;
    });
}

juce::Rectangle<int> EffectsPanel::bandLevelsBounds() const
{
    return { 10, slotsBottom() + 40, getWidth() - 20, 70 };
}

namespace
{
// the Fruity Vocoder's state for the slot's current band count (levels kept while the count matches, as FL does)
fvocoder::State vocoderState (const EffectSlot& slot)
{
    auto s = fvocoder::parse (slot.state).value_or (fvocoder::State());
    const auto bands = 4 << std::clamp ((int) std::lround (slot.params[0] * 5.0f), 0, 5);
    if (s.bands != bands)
    {
        s.bands = bands;
        s.levels.fill (1.0f);
    }
    s.order = 1 + std::clamp ((int) std::lround (slot.params[1] * 2.0f), 0, 2);
    s.listen = std::clamp ((int) std::lround (slot.params[2] * 2.0f), 0, 2);
    s.swap = slot.params[3] > 0.5f;
    for (int c = 0; c < fvocoder::controls; ++c)
        s.c[(std::size_t) c] = fvocoder::rawFromKnob (slot.params[(std::size_t) (4 + c)], c, s.c[(std::size_t) c]);
    return s;
}

constexpr float maxBandLevel = 2.0f; // the strip spans 0…2 (1 = unchanged)
} // namespace

void EffectsPanel::setBandLevel (juce::Point<int> p)
{
    const auto* s = slots();
    if (s == nullptr || ! vocoderSelected())
        return;
    const auto st = vocoderState ((*s)[(std::size_t) selectedSlot]);
    const auto area = bandLevelsBounds();
    const auto band = juce::jlimit (0, st.bands - 1, (int) ((p.x - area.getX()) * st.bands / juce::jmax (1, area.getWidth())));
    auto level = juce::jlimit (0.0f, maxBandLevel, maxBandLevel * (float) (area.getBottom() - p.y) / (float) area.getHeight());
    if (std::abs (level - 1.0f) < 0.04f)
        level = 1.0f; // snaps to the unchanged level
    engine.editSong ([t = track, slot = selectedSlot, band, level] (Song& song) {
        auto& fx = song.mixer[(std::size_t) t].effects[(std::size_t) slot];
        auto state = vocoderState (fx);
        state.levels[(std::size_t) band] = level;
        fx.state = fvocoder::serialise (state);
    });
}

void EffectsPanel::showBandLevelMenu()
{
    juce::PopupMenu menu;
    auto apply = [this] (float (*level) (int, int)) {
        engine.editSong ([t = track, slot = selectedSlot, level] (Song& song) {
            auto& fx = song.mixer[(std::size_t) t].effects[(std::size_t) slot];
            auto state = vocoderState (fx);
            for (int k = 0; k < state.bands; ++k)
                state.levels[(std::size_t) k] = level (k, state.bands);
            fx.state = fvocoder::serialise (state);
        });
    };
    menu.addItem (tr ("Reset band levels"), [apply] { apply ([] (int, int) { return 1.0f; }); });
    menu.addItem (tr ("Brighter (tilt up)"), [apply] { apply ([] (int k, int n) { return 0.5f + (float) k / (float) std::max (1, n - 1); }); });
    menu.addItem (tr ("Darker (tilt down)"), [apply] { apply ([] (int k, int n) { return 1.5f - (float) k / (float) std::max (1, n - 1); }); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void EffectsPanel::showGatePatterns()
{
    // ready-made patterns (like Gross Beat's slots): value of step i of 32 (1/8 beat each)
    struct Pattern
    {
        const char* name;
        float (*level) (int);
    };
    static const Pattern patterns[] = {
        { TR_NOOP ("All open"), [] (int) { return 1.0f; } },
        { TR_NOOP ("1/2 beat gate"), [] (int i) { return (i % 4) < 2 ? 1.0f : 0.0f; } },
        { TR_NOOP ("1 beat gate"), [] (int i) { return (i % 8) < 4 ? 1.0f : 0.0f; } },
        { TR_NOOP ("Offbeat"), [] (int i) { return (i % 8) >= 4 ? 1.0f : 0.0f; } },
        { TR_NOOP ("Sidechain (ramp per beat)"), [] (int i) { return std::min (1.0f, 0.15f + (float) (i % 8) / 5.0f); } },
        { TR_NOOP ("Trance gate"), [] (int i) { return (i % 4) == 3 ? 0.0f : (i % 16) >= 12 ? 0.4f : 1.0f; } },
        { TR_NOOP ("Fade-in over the bar"), [] (int i) { return (float) (i + 1) / 32.0f; } },
        { TR_NOOP ("Fade-out over the bar"), [] (int i) { return 1.0f - (float) i / 32.0f; } },
    };

    juce::PopupMenu menu;
    for (const auto& p : patterns)
        menu.addItem (tr (p.name), [this, level = p.level] {
            engine.editSong ([t = track, slot = selectedSlot, level] (Song& song) {
                auto& params = song.mixer[(std::size_t) t].effects[(std::size_t) slot].params;
                for (int i = 0; i < 32; ++i)
                    params[(std::size_t) i] = level (i);
            });
        });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

int EffectsPanel::knobAt (juce::Point<int> p) const
{
    const auto* s = slots();

    if (s == nullptr || selectedSlot < 0 || selectedSlot >= (int) s->size())
        return -1;

    if ((*s)[(std::size_t) selectedSlot].kind == EffectKind::parametricEq || (*s)[(std::size_t) selectedSlot].kind == EffectKind::facetEq)
        return -1; // edited in its own window

    const auto count = shownParams ((*s)[(std::size_t) selectedSlot]);

    for (int i = gateSelected() ? 32 : 0; i < count; ++i)
        if (knobBounds (i).contains (p))
            return i;

    return -1;
}

void EffectsPanel::paint (juce::Graphics& g)
{
    const uitrace::Scope trace ("EffectsPanel paint", true, g.getClipBounds());
    using namespace theme;
    g.fillAll (colour::bg2);
    g.setColour (colour::border);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());

    const auto* s = slots();

    if (s == nullptr)
        return;

    const auto& song = engine.getSong();
    g.setColour (colour::textPrimary);
    g.setFont (font (type::title, true));
    // round 190xt (audit UX-mixer-A03, FL-exact in the Pattern layout): FL titles this panel "Mixer - <track>" and its
    // input box says "(none)" (design190ia/shots/ref/fl-mixer.png: "Mixer - Master", "(none)"); the other layouts keep theirs
    const auto flTitles = layoutstyle::current() == layoutstyle::Style::pattern;
    const auto trackName = lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name);
    textcache::drawText (g, flTitles ? tr ("Mixer - {0}", { trackName }) : tr ("Effects: {0}", { trackName }), 10, 4,
                getWidth() - 70, panelHeader - 8, juce::Justification::centredLeft, true);

    // input row: arm switch (inserts) and the audio input source with its level (the Master has one too, as in FL;
    // REA round 143)
    if (track >= 0 && track < (int) song.mixer.size())
    {
        const auto& mt = song.mixer[(std::size_t) track];
        if (track > 0)
        {
            const auto armed = engine.isInsertArmed (track);
            const auto a = armBounds().toFloat();
            theme::fillRoundRect (g, a, radius::sm, armed ? colour::record.withAlpha (0.25f) : hoverInput == 1 ? colour::bg5 : colour::bg3);
            const auto dot = a.withSizeKeepingCentre (11.0f, 11.0f);
            g.setColour (armed ? colour::record : colour::bg0);
            g.fillEllipse (dot);
            g.setColour (armed ? colour::record.brighter (0.3f) : hoverInput == 1 ? colour::textSecondary : colour::borderStrong);
            g.drawEllipse (dot, 1.0f);
            if (mt.recordSafe)
            {
                g.setColour (colour::textDisabled);
                g.drawLine (dot.getX() + 1.0f, dot.getBottom() - 1.0f, dot.getRight() - 1.0f, dot.getY() + 1.0f, 1.2f);
            }
        }

        auto box = inputBoxBounds().toFloat();
        // round 190ir: armed without an input records nothing (FL arms anyway; at FL's default "Post EQ" the take is the
        // insert's own output, silence when no channel plays into it): the box says so in the record colour. Round 190ub
        // (issue #371): an insert that other inserts route into records their audio too, so only "nothing feeds it" (or
        // "External input only") warns
        const auto armedNoInput = engine.isInsertArmed (track) && takes::armedRecordsNothing (song, track);
        theme::fillRoundRect (g, box, radius::sm, hoverInput == 2 ? colour::bg4 : colour::bg3);
        g.setColour (armedNoInput ? colour::record : hoverInput == 2 ? colour::borderStrong : colour::border);
        g.drawRoundedRectangle (box.reduced (0.5f), radius::sm, 1.0f);

        // the level, as a thin bar along the bottom of the box (left over right)
        if (mt.inputChannel >= 0)
        {
            const auto bar = box.reduced (4.0f, 0.0f).withTop (box.getBottom() - 5.0f).withHeight (3.0f);
            g.setColour (colour::bg0);
            g.fillRect (bar);
            for (int side = 0; side < 2; ++side)
            {
                const auto db = juce::Decibels::gainToDecibels (inputLevel[(std::size_t) side], -60.0f);
                const auto fill = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
                g.setColour (inputLevel[(std::size_t) side] >= 0.99f ? colour::record : colour::meterLow);
                g.fillRect (bar.withHeight (1.5f).translated (0.0f, side * 1.5f).withWidth (bar.getWidth() * fill));
            }
        }

        icons::draw (g, Icon::mic, box.withWidth (18.0f).reduced (2.0f).translated (3.0f, -1.0f), mt.inputChannel >= 0 ? colour::textPrimary : colour::textDisabled);
        const auto names = engine.getInputChannelNames();
        const auto label = mt.inputChannel >= 0 ? lynx::utf8text::toJuce (inputSourceName (mt.inputChannel, mt.inputStereo, names))
                           : armedNoInput         ? tr ("Choose an input to record")
                           : flTitles             ? tr ("(none)") // (round 190xt: FL's word, Pattern layout)
                                                  : tr ("No audio input");
        g.setColour (mt.inputChannel >= 0 ? colour::textPrimary : armedNoInput ? colour::record : colour::textSecondary);
        g.setFont (font (type::body));
        textcache::drawText (g, label, box.withTrimmedLeft (24.0f).withTrimmedRight (18.0f).translated (0.0f, -1.0f).toNearestInt(), juce::Justification::centredLeft, true);
        icons::draw (g, Icon::chevronDown, box.removeFromRight (18.0f).reduced (4.0f).translated (-2.0f, -1.0f), colour::textSecondary);
    }

    // the insert's effects switch
    if (! s->empty())
    {
        const auto on = mixerops::effectsOn (song, track); // (round 190to: FL's per-insert switch)
        const auto r = fxSwitchBounds().toFloat();
        theme::fillRoundRect (g, r, radius::sm, on ? colour::bg5 : colour::bg0);
        g.setColour (muteLed (! on));
        g.fillEllipse (r.withWidth (r.getHeight()).reduced (6.0f).translated (3.0f, 0.0f));
        g.setColour (on ? colour::textPrimary : colour::textDisabled);
        g.setFont (font (type::caption, true));
        textcache::drawText (g, "FX", r.withTrimmedLeft (r.getHeight()).toNearestInt(), juce::Justification::centredLeft);
    }

    g.setFont (font (type::body));

    // the slots, as FL draws them: options arrow, name ("Slot N" when empty), mix knob, LED (rows: FL's slot places, an
    // effect may sit below empty slots, round 170b); the 10 rows in view (FL 2026.2's list scrolls past them, round 190qf)
    for (int row = firstRow(), end = juce::jmin (rowCount(), firstRow() + flEffectSlots); row < end; ++row)
    {
        const auto i = effectIn (row); // the effect shown here, -1 = empty
        const auto r = slotBounds (row);
        const auto filled = i >= 0;
        const auto isSelected = i == selectedSlot && filled;
        const auto slotHovered = row == hoverSlot && dragSlot < 0;
        theme::fillRoundRect (g, r.toFloat(), radius::sm, isSelected ? colour::bg5 : filled ? (slotHovered ? colour::bg4 : colour::bg3) : (slotHovered ? colour::bg3 : colour::bg2.brighter (0.03f)));
        g.setColour (slotHovered ? colour::borderStrong : colour::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), radius::sm, 1.0f);

        if (isSelected)
        {
            theme::fillRoundRect (g, r.toFloat().withWidth (3.0f).reduced (0.0f, 3.0f), 1.5f, colour::accent);
        }

        {
            const auto a = arrowBounds (row).toFloat().withSizeKeepingCentre (5.0f, 8.0f).translated (1.0f, 0.0f);
            juce::Path tri;
            tri.addTriangle (a.getX(), a.getY(), a.getRight(), a.getCentreY(), a.getX(), a.getBottom());
            g.setColour (slotHovered && hoverArrow ? colour::textPrimary : colour::textSecondary.withAlpha (filled ? 1.0f : 0.6f));
            g.fillPath (tri);
        }

        const auto ledArea = ledBounds (row).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
        const auto textArea = r.withTrimmedLeft (20).withTrimmedRight (46);

        if (filled)
        {
            const auto& slot = (*s)[(std::size_t) i];
            // "Low latency while recording" (round 190aq): a slot it bypasses now keeps its LED's place as an amber
            // ring, its name dims and a badge says why; the slot's own on / off state is untouched
            const auto lowLatency = engine.isSlotLowLatencyBypassed (track, i);
            if (lowLatency)
            {
                g.setColour (colour::warning);
                g.drawEllipse (ledArea.reduced (0.75f), 1.5f);
            }
            else
            {
                // (round 190zk: a sleeping slot's LED dims, LYNX extra "mixer.sleepingSlots")
                const auto asleep = slot.enabled && i < 32 && (asleepShown & (1u << i)) != 0;
                g.setColour (asleep ? muteLed (false).withMultipliedAlpha (0.4f) : muteLed (! slot.enabled));
                if (slot.lockState) // round 190ld: FL's slot LED "the same as for the Mixer Track mute LEDs": Shift+click locks
                    paintLockedLed (g, ledArea.expanded (2.0f));
                else
                    g.fillEllipse (ledArea);
            }
            if (slotHovered && hoverLed)
            {
                g.setColour (colour::textSecondary);
                g.drawEllipse (ledArea.expanded (2.0f), 1.0f);
            }
            g.setColour (slot.enabled ? colour::textPrimary : colour::textDisabled);
            // a LYNX substitute shows the plugin it stands in for, with a "LYNX" badge
            const auto substitute = slot.isSubstitute();
            auto name = quickpick::slotName (engine, slot); // (a plugin renamed in the Plugin database: its new name, round 165c)
            if (slot.look != 0) // part of a Master look (round 189k, the Simple workflow's Finish dock)
                name << " " << tr ("(look)");
            if (goals::active (slot)) // a one-knob effect of the Simple workflow's dock (round 190bu): its goal's name too
                name << " (" << (slot.goal == goals::punch ? trc ("@one-knob effect: Punch") : tr (goals::name (slot.goal))) << ")";
            if (slot.sidechain > 0 && slot.sidechain < (int) engine.getSong().mixer.size())
                name << juce::String::fromUTF8 (" \xe2\x86\x90 ") << lynx::utf8text::toJuce (engine.getSong().mixer[(std::size_t) slot.sidechain].name);
            auto text = textArea;
            if (substitute)
            {
                const auto badge = text.removeFromRight (34).withSizeKeepingCentre (32, 14).toFloat();
                const auto playing = engine.getSong().slotActive (slot); // off while the project's substitutes are bypassed
                theme::fillRoundRect (g, badge, 3.0f, colour::info.withAlpha (playing ? 0.25f : 0.12f));
                g.setColour (playing ? colour::info : colour::textDisabled);
                const auto keep = g.getCurrentFont();
                g.setFont (font (type::caption, true));
                textcache::drawText (g, "LYNX", badge, juce::Justification::centred);
                g.setFont (keep);
                g.setColour (slot.enabled ? colour::textPrimary : colour::textDisabled);
            }
            if (lowLatency)
            {
                const auto label = tr ("LOW LAT");
                const auto keep = g.getCurrentFont();
                g.setFont (font (type::caption, true));
                const auto width = juce::jmin (text.getWidth() / 2, juce::jmax (30, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), label) + 8));
                const auto badge = text.removeFromRight (width + 2).withSizeKeepingCentre (width, 14).toFloat();
                theme::fillRoundRect (g, badge, 3.0f, colour::warning.withAlpha (0.22f));
                g.setColour (colour::warning);
                textcache::drawText (g, label, badge, juce::Justification::centred);
                g.setFont (keep);
                g.setColour (colour::textDisabled);
            }
            if (engine.slotDelta (track, i)) // round 190zs (#524): Delta listen, a monitoring switch: a badge says it is on
            {
                const auto keep = g.getCurrentFont();
                g.setFont (font (type::caption, true));
                const auto badge = text.removeFromRight (20).withSizeKeepingCentre (18, 14).toFloat();
                theme::fillRoundRect (g, badge, 3.0f, colour::accent.withAlpha (0.25f));
                g.setColour (colour::accent);
                textcache::drawText (g, juce::String::fromUTF8 ("\xce\x94"), badge, juce::Justification::centred);
                g.setFont (keep);
                g.setColour (slot.enabled ? colour::textPrimary : colour::textDisabled);
            }
            textcache::drawText (g, ui::loadingOr (engine, { -1, track, i }, name, g.getCurrentFont(), (float) text.getWidth(), ui::NarrowPlace::showsName),
                                 text, juce::Justification::centredLeft); // (round 192a2)

            // slot's dry/wet knob
            const auto mixActive = (hoverParam == mixParam && hoverSlot == row) || (dragParam == mixParam && selectedSlot == i);
            drawKnob (g, mixBounds (row).toFloat().withSizeKeepingCentre (18.0f, 18.0f), slot.mix, false,
                      slot.enabled ? (dragParam == mixParam && selectedSlot == i ? colour::accent : colour::info) : colour::textDisabled, mixActive);
        }
        else
        {
            // an empty slot keeps its controls in place (dimmed), as FL shows them
            g.setColour (muteLed (false).withAlpha (0.3f));
            g.fillEllipse (ledArea);
            drawKnob (g, mixBounds (row).toFloat().withSizeKeepingCentre (18.0f, 18.0f), 1.0f, false, colour::textDisabled.withAlpha (0.5f), false);
            g.setColour (slotHovered ? colour::textSecondary : colour::textDisabled);
            g.setFont (juce::Font (font (type::body)).italicised());
            textcache::drawText (g, tr ("Slot {0}", { juce::String (row + 1) }), textArea, juce::Justification::centredLeft);
            g.setFont (font (type::body));
        }
    }

    // FL 2026.2's slot list scroll bar (a thin bar on the right) and the "+" tab under the list (round 190qf; LYNX vectors)
    if (const auto bar = slotScrollBounds(); ! bar.isEmpty())
    {
        const auto rows = rowCount();
        theme::fillRoundRect (g, bar.toFloat(), 3.0f, colour::bg0);
        const auto h = juce::jmax (12.0f, (float) bar.getHeight() * (float) flEffectSlots / (float) rows);
        const auto y = (float) bar.getY() + ((float) bar.getHeight() - h) * (float) firstRow() / (float) juce::jmax (1, rows - flEffectSlots);
        theme::fillRoundRect (g, juce::Rectangle<float> ((float) bar.getX() + 1.0f, y, (float) bar.getWidth() - 2.0f, h), 2.5f,
                              slotScrollDrag ? colour::textSecondary : colour::borderStrong);
    }
    {
        const auto tab = addTabBounds().toFloat();
        const auto canAdd = rowCount() < maxEffectSlots;
        juce::Path shape; // a trapezoid, wide side up, as FL's tab
        shape.startNewSubPath (tab.getX() + 0.5f, tab.getY() + 0.5f);
        shape.lineTo (tab.getRight() - 0.5f, tab.getY() + 0.5f);
        shape.lineTo (tab.getRight() - 6.0f, tab.getBottom() - 0.5f);
        shape.lineTo (tab.getX() + 6.0f, tab.getBottom() - 0.5f);
        shape.closeSubPath();
        const auto tint = ! canAdd ? colour::textDisabled : hoverAddTab ? colour::accent.brighter (0.2f) : colour::textSecondary; // (round 190qw)
        g.setColour (hoverAddTab && canAdd ? colour::accent.withAlpha (theme::alpha::wash) : colour::bg2);
        g.fillPath (shape);
        g.setColour (tint);
        g.strokePath (shape, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
        const auto c = tab.getCentre().translated (0.0f, -0.5f);
        g.fillRect (juce::Rectangle<float> (7.0f, 1.6f).withCentre (c));
        g.fillRect (juce::Rectangle<float> (1.6f, 7.0f).withCentre (c));
    }

    paintEq (g);
    g.reduceClipRegion (0, 0, getWidth(), bottomTop() - 6); // the selected effect's knobs stay above the EQ

    if (dragSlot >= 0 && dropSlot >= 0 && dropSlot != rowOf (dragSlot)) // where the dragged slot lands (FL: swaps with
    {                                                                       // the effect there, or takes the empty slot)
        g.setColour (colour::accent);
        g.drawRoundedRectangle (slotBounds (dropSlot).toFloat().reduced (0.5f), radius::sm, 2.0f);
    }

    if (selectedSlot < 0 || selectedSlot >= (int) s->size())
        return;

    const auto& slot = (*s)[(std::size_t) selectedSlot];

    auto drawButton = [&g] (juce::Rectangle<int> button, const juce::String& text, Icon icon) {
        theme::fillRoundRect (g, button.toFloat(), radius::md, colour::bg4);
        const auto f = juce::Font (font (type::body));
        const auto textWidth = juce::GlyphArrangement::getStringWidth (f, text);
        auto content = button.toFloat().withSizeKeepingCentre (juce::jmin ((float) button.getWidth() - 12.0f, textWidth + 22.0f), (float) button.getHeight());
        icons::draw (g, icon, content.removeFromLeft (16.0f).withSizeKeepingCentre (16.0f, 16.0f), colour::textSecondary);
        content.removeFromLeft (6.0f);
        g.setColour (colour::textPrimary);
        g.setFont (f);
        textcache::drawFittedText (g, text, content.toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    };

    if (slot.kind == EffectKind::plugin)
    {
        const auto button = pluginButtonBounds();
        drawButton (button, tr ("Open plugin interface"), Icon::plugin);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawText (g, quickpick::slotName (engine, slot), button.translated (0, 34), juce::Justification::centred);
        paintSidechainButton (g, slot);
        return;
    }

    if (slot.kind == EffectKind::parametricEq)
    {
        const auto button = pluginButtonBounds();
        drawButton (button, tr ("Open parametric EQ"), Icon::settings);
        const auto curve = juce::Rectangle<int> (button.getX(), button.getBottom() + 10, button.getWidth(), 120).toFloat();
        drawParametricEqCurve (g, curve, slot.params, juce::jmax (8000.0, engine.getTransport().sampleRate.load()), slot.enabled);
        return;
    }

    if (isSoundgoodizerApprox (slot)) // approximated without FL's preset files: its page edits Preset and Amount
    {
        const auto button = pluginButtonBounds();
        drawButton (button, tr ("Open Soundgoodizer"), Icon::settings);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, tr ("Approximation (FL Studio's Soundgoodizer presets were not found on this computer)"),
                          button.translated (0, 34).withHeight (40), juce::Justification::centredTop, 2);
        return;
    }

    if (slot.kind == EffectKind::facetEq)
    {
        const auto button = pluginButtonBounds();
        drawButton (button, tr ("Open Facet EQ"), Icon::settings);
        const auto curve = juce::Rectangle<int> (button.getX(), button.getBottom() + 10, button.getWidth(), 120).toFloat();
        drawFacetEqCurve (g, curve, slot.params, juce::jmax (8000.0, engine.getTransport().sampleRate.load()), slot.enabled);
        return;
    }

    if (slot.kind == EffectKind::parallel) // container: list the branches
    {
        auto y = knobBounds (0).getY() - 28;
        g.setColour (colour::textPrimary);
        g.setFont (font (type::title, true));
        textcache::drawText (g, lynx::utf8text::toJuce (effectInfo (slot.kind).name), 10, y, getWidth() - 20, 20, juce::Justification::centredLeft);
        g.setFont (font (type::small));
        for (std::size_t b = 0; b < slot.branches.size(); ++b)
        {
            y += 22;
            juce::String chain;
            if (slot.branches[b].chain.empty())
                chain = tr ("dry");
            for (std::size_t c = 0; c < slot.branches[b].chain.size(); ++c)
                chain += (c > 0 ? " -> " : "") + lynx::utf8text::toJuce (effectInfo (slot.branches[b].chain[c].kind).name);
            const auto line = tr ("Branch {0} (x{1}): {2}", { juce::String ((int) b + 1), juce::String (slot.branches[b].gain, 2), chain });
            g.setColour (colour::textSecondary);
            textcache::drawText (g, line, 14, y, getWidth() - 28, 20, juce::Justification::centredLeft, true);
        }
        return;
    }

    const auto& info = effectInfo (slot.kind);
    const auto gate = slot.kind == EffectKind::volumeGate;
    const auto vocoder = slot.kind == EffectKind::vocoder;
    g.setColour (colour::textPrimary);
    g.setFont (font (type::title, true));
    const auto tune = slot.kind == EffectKind::lynxTune;
    const auto editorButton = ! gate && ! vocoder && NativeEffectWindows::canOpen (slot.kind);
    const auto titleY = (gate ? gateStepsBounds().getY() : vocoder ? bandLevelsBounds().getY() : tune ? tuneKeysBounds().getY() : knobBounds (0).getY()) - 28;
    const auto scButton = sidechainButtonBounds();
    const auto titleRight = scButton.isEmpty() ? getWidth() - 10 - (editorButton ? editorButtonBounds().getWidth() + 6 : 0) : scButton.getX() - 6;
    textcache::drawText (g, lynx::utf8text::toJuce (info.name), 10, titleY, titleRight - 10, 20, juce::Justification::centredLeft, true);
    if (slot.isSubstitute()) // which missing plugin this stands in for (the project keeps it)
    {
        const auto titleWidth = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), lynx::utf8text::toJuce (info.name));
        g.setColour (colour::info);
        g.setFont (font (type::caption));
        const auto original = lynx::utf8text::toJuce (substituteOriginalName (slot));
        textcache::drawText (g, engine.getSong().substitutesBypassed ? tr ("LYNX SHARE substitute for {0} (bypassed)", { original }) : tr ("LYNX SHARE substitute for {0}", { original }),
                    10 + titleWidth + 10, titleY,
                    juce::jmax (0, titleRight - 20 - titleWidth), 20, juce::Justification::centredLeft, true);
    }

    if (editorButton) // the effect's own window (FL's plugin window)
    {
        const auto b = editorButtonBounds().toFloat();
        const auto hover = getMouseXYRelative().toFloat();
        theme::fillRoundRect (g, b, radius::md, b.contains (hover) ? colour::bg5 : colour::bg4);
        icons::draw (g, Icon::plugin, b.withWidth (22.0f).withSizeKeepingCentre (13.0f, 13.0f).translated (4.0f, 0.0f), colour::textSecondary);
        g.setColour (colour::textPrimary);
        g.setFont (font (type::small));
        textcache::drawFittedText (g, tr ("Editor"), b.withTrimmedLeft (24.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    }
    paintSidechainButton (g, slot);

    if (tune) // the scale's notes on one octave; a note switched off is never a target
    {
        const auto area = tuneKeysBounds().toFloat();
        const auto scaleMask = vocal::scaleMask ((vocal::Scale) lynxtune::scaleIndex (slot.params[lynxtune::scale]), lynxtune::keyIndex (slot.params[lynxtune::key]), 0xfff);
        const auto custom = lynxtune::scaleIndex (slot.params[lynxtune::scale]) == (int) vocal::Scale::custom;
        for (const auto black : { false, true })
            for (int pc = 0; pc < 12; ++pc)
            {
                const auto isBlack = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
                if (isBlack != black)
                    continue;
                const auto r = tuneKeyRect (area, pc).reduced (1.0f);
                const auto on = slot.params[(std::size_t) (lynxtune::noteC + pc)] >= 0.5f;
                const auto inScale = custom || (scaleMask & (1u << pc)) != 0;
                auto fill = isBlack ? colour::bg0 : colour::bg2;
                if (inScale && on)
                    fill = (slot.enabled ? colour::accent : colour::textDisabled).withAlpha (isBlack ? 0.85f : 0.65f);
                theme::fillRoundRect (g, r, 2.0f, fill);
                g.setColour (colour::gridBar);
                g.drawRoundedRectangle (r, 2.0f, 1.0f);
                if (inScale && ! on) // in the scale but switched off
                {
                    g.setColour (colour::textSecondary);
                    g.drawLine (r.getX() + 3.0f, r.getBottom() - 3.0f, r.getRight() - 3.0f, r.getBottom() - 14.0f, 1.2f);
                }
                if (! isBlack)
                {
                    static const char* names[12] { "C", "", "D", "", "E", "F", "", "G", "", "A", "", "B" };
                    g.setColour (inScale && on ? colour::textPrimary : colour::textSecondary);
                    g.setFont (font (type::caption));
                    textcache::drawText (g, names[pc], r.withTrimmedTop (r.getHeight() - 16.0f), juce::Justification::centred);
                }
            }
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, tr ("Target notes: click a key to switch it off or on"), tuneKeysBounds().withY (tuneKeysBounds().getBottom() + 2).withHeight (14),
                          juce::Justification::centredLeft, 1, 1.0f);
    }

    if (vocoder) // the analysis bands' levels, low to high (FL's band level strip)
    {
        const auto st = vocoderState (slot);
        const auto area = bandLevelsBounds().toFloat();
        theme::fillRoundRect (g, area, radius::sm, colour::bg0);
        const auto w = area.getWidth() / (float) st.bands;
        const auto unity = area.getBottom() - area.getHeight() / maxBandLevel;
        for (int k = 0; k < st.bands; ++k)
        {
            const auto h = area.getHeight() * juce::jlimit (0.0f, 1.0f, st.levels[(std::size_t) k] / maxBandLevel);
            g.setColour ((slot.enabled ? colour::accent : colour::textDisabled).withAlpha (k % 2 == 0 ? 1.0f : 0.8f));
            g.fillRect (area.getX() + (float) k * w + (w > 4.0f ? 1.0f : 0.0f), area.getBottom() - h, juce::jmax (1.0f, w - (w > 4.0f ? 2.0f : 0.0f)), h);
        }
        g.setColour (colour::gridBar);
        g.drawHorizontalLine ((int) unity, area.getX(), area.getRight());
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, tr ("Band levels: draw them; right-click = presets"), area.withY (area.getBottom() + 2).withHeight (14).toNearestInt(),
                          juce::Justification::centredLeft, 1, 1.0f);
    }

    if (gate) // 32 steps = 1 bar of 4 beats
    {
        const auto area = gateStepsBounds().toFloat();
        theme::fillRoundRect (g, area, radius::sm, colour::bg0);
        const auto w = area.getWidth() / 32.0f;
        for (int i = 0; i < 32; ++i)
        {
            const auto h = area.getHeight() * juce::jlimit (0.0f, 1.0f, slot.params[(std::size_t) i]);
            g.setColour ((slot.enabled ? colour::accent : colour::textDisabled).withAlpha ((i / 8) % 2 == 0 ? 1.0f : 0.7f));
            g.fillRect (area.getX() + i * w + 1.0f, area.getBottom() - h, w - 2.0f, h);
        }
        g.setColour (colour::gridBar);
        for (int beat = 1; beat < 4; ++beat)
            g.drawVerticalLine ((int) (area.getX() + beat * 8 * w), area.getY(), area.getBottom());
        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        textcache::drawFittedText (g, tr ("1 bar: draw the steps; right-click = patterns"), area.withY (area.getBottom() + 2).withHeight (14).toNearestInt(),
                          juce::Justification::centredLeft, 1, 1.0f);
    }

    for (int p = gate ? 32 : 0; p < shownParams (slot); ++p)
    {
        const auto r = knobBounds (p);
        const auto value = slot.params[(std::size_t) p];
        // 38 px knob; in tight grids (Effector) it shrinks to fit name and value below
        const auto knobHeight = juce::jlimit (30, 44, r.getHeight() - 30);
        drawKnob (g, r.withHeight (knobHeight).toFloat(), value, false, slot.enabled ? colour::knobArc : colour::textDisabled,
                  dragParam == p || (hoverParam == p && hoverSlot < 0));

        g.setColour (colour::textSecondary);
        g.setFont (font (type::caption));
        // (round 190fg: through the translation table, as the generated editor page and the Pocket panels show it)
        textcache::drawFittedText (g, tr (info.params[(std::size_t) p].name), r.getX(), r.getY() + knobHeight + 2, r.getWidth(), 14,
                          juce::Justification::centred, 1, 1.0f);
        g.setColour (colour::textPrimary);
        textcache::drawText (g, lynx::utf8text::toJuce (formatEffectParam (slot.kind, p, value, song.bpm, slot.params)), r.getX(), r.getY() + knobHeight + 16,
                    r.getWidth(), 14, juce::Justification::centred);
    }
}

bool EffectsPanel::refuseFrozenSlots (juce::Point<int> p)
{
    const auto& song = engine.getSong();
    const auto channel = freeze::frozenByInsert (song, track);
    if (channel < 0)
        return false;
    bool inSlots = fxSwitchBounds().contains (p) || sidechainButtonBounds().contains (p) || knobAt (p) >= 0;
    for (int row = 0; row < rowCount() && ! inSlots; ++row)
        inSlots = slotBounds (row).contains (p);
    if (! inSlots)
        return false;
    ui::postNotice ({ tr ("{0} is frozen with its effects: Unfreeze the track to edit them", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) }), {} },
                    3000);
    return true;
}

void EffectsPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto* s = slots();

    if (s == nullptr)
        return;
    if (refuseFrozenSlots (e.getPosition()))
        return;

    if (const auto sc = sidechainButtonBounds(); ! sc.isEmpty() && sc.contains (e.getPosition()))
    {
        pluginheader::showSidechainPicker (engine, track, selectedSlot, this, sc);
        return;
    }

    // FL 2026.2's "+" tab (round 190qf): a click adds a slot; LYNX's right-click menu can also remove an empty last one
    if (addTabBounds().contains (e.getPosition()) && track >= 0)
    {
        if (flmods::popup (e.mods))
            showAddTabMenu();
        else if (e.mods.isLeftButtonDown())
            addSlotRow();
        return;
    }
    // the slot list's scroll bar: a click or a drag puts the thumb under the mouse
    if (const auto bar = slotScrollBounds(); ! bar.isEmpty() && bar.expanded (1, 0).contains (e.getPosition()) && e.mods.isLeftButtonDown())
    {
        slotScrollDrag = true;
        const auto spare = rowCount() - flEffectSlots;
        scrollSlotsTo (juce::roundToInt ((float) spare * (float) (e.y - bar.getY()) / (float) juce::jmax (1, bar.getHeight())));
        repaint (bar.expanded (2));
        return;
    }

    // round 177d (LYNX's own; FL's insert EQ has no bypass): right-click the EQ's title bar to bypass it, its settings kept
    if (eqShown() && eqFoldBounds().contains (e.getPosition()) && flmods::popup (e.mods) && track >= 0 && track < (int) engine.getSong().mixer.size())
    {
        const auto bypassed = engine.getSong().mixer[(std::size_t) track].eq.bypassed;
        juce::PopupMenu menu;
        menu.addItem (tr ("Bypass the EQ (its settings are kept)"), true, bypassed, [this, t = track] {
            engine.editSong ([t] (Song& song) {
                if (t >= 0 && t < (int) song.mixer.size())
                    song.mixer[(std::size_t) t].eq.bypassed = ! song.mixer[(std::size_t) t].eq.bypassed;
            });
            repaint();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
        return;
    }
    if (eqFoldBounds().contains (e.getPosition()) && e.mods.isLeftButtonDown())
    {
        eqFoldChoice = eqFolded ? 1 : 2;
        refit();
        repaint();
        return;
    }

    // the built-in EQ and the output target (bottom section)
    if (outputBounds().contains (e.getPosition()))
    {
        // round 190ta (the 0.1.33 REA gap-hunt; FL 26.1 change log #22015 "Reset input and output selectors on mixer track to
        // (none) on Alt + left-click", FL's Help/WhatsNew.htm): an insert's output goes back to "(none) - through the Master
        // only" (the Master keeps its device output: its "(none)" would silence the song)
        if (e.mods.isAltDown() && e.mods.isLeftButtonDown())
        {
            if (track > 0)
                engine.setTrackOutput (track, outputDefault, OutputMode::stereo);
            repaint();
            return;
        }
        showOutputMenu();
        return;
    }

    if (const auto eqControl = eqControlAt (e.getPosition()); eqControl != 0)
    {
        if (isEqPoint (eqControl))
        {
            dragParam = eqControl;
            // round 190oa (DF-86, capture 190oa A5): FL's right-drag moves the band's level only (its curve orange while
            // it does); the left drag sets frequency and level from the mouse
            eqLevelDrag = e.mods.isRightButtonDown();
            if (eqLevelDrag)
            {
                const auto band = (std::size_t) (eqPointBase - eqControl);
                eqLevelFrom = { e.position.y, engine.getSong().mixer[(std::size_t) track].eq.gainDb[band] };
                repaint (eqGraphBounds());
                return;
            }
            setEqFromGraph (eqPointBase - eqControl, e.getPosition());
            return;
        }
        if (flmods::popup (e.mods))
            ui::showValueMenu (*this, &engine, specFor (eqControl, -1), valueOf (eqControl, -1), [this, eqControl] (double v) { setValue (eqControl, -1, v); });
        else if (ui::isResetClick (e))
            setValue (eqControl, -1, specFor (eqControl, -1).defaultValue);
        else
        {
            dragParam = eqControl;
            drag.begin (e, valueOf (eqControl, -1));
            showTip (eqControl, -1, false);
        }
        return;
    }

    if (track > 0 && armBounds().contains (e.getPosition()))
    {
        if (flmods::popup (e.mods)) // FL: "Record <insert> to" (round 167a)
            mixerinput::chooseRecordTo (engine, track);
        else
            mixerinput::toggleArm (engine, track, this);
        repaint();
        return;
    }

    if (track >= 0 && inputBoxBounds().contains (e.getPosition()))
    {
        if (e.mods.isAltDown() && e.mods.isLeftButtonDown()) // round 190ta: FL 26.1's Alt+click resets the input to (none)
        {
            if (engine.getSong().mixer[(std::size_t) track].inputChannel >= 0)
                engine.setInsertInput (track, -1, true);
            repaint();
            return;
        }
        mixerinput::showMenu (engine, track, this);
        return;
    }

    if (! s->empty() && fxSwitchBounds().contains (e.getPosition()))
    {
        if (flmods::popup (e.mods))
            toggleAllWindows();
        else
        {
            // round 190to (item 96): FL's per-insert effects switch (the strip's plug icon too); the slots keep their own
            const auto on = ! mixerops::effectsOn (engine.getSong(), track);
            engine.editSong (undonames::Action::effectsSwitch, [t = track, on] (Song& song) { mixerops::setEffectsOn (song, t, on); });
        }
        return;
    }

    for (int row = 0; row < rowCount(); ++row)
    {
        const auto r = slotBounds (row);

        if (! r.contains (e.getPosition()))
            continue;

        const auto i = effectIn (row);
        if (i < 0)
        {
            // issue #206 follow-up (round 190qb, LYNX extra): a middle-click goes straight to the effect search, with no
            // plugin menu flashing up first (a double-click's first press opens FL's menu)
            if (e.mods.isMiddleButtonDown() && ! e.mods.isLeftButtonDown() && ! e.mods.isRightButtonDown())
            {
                showSlotSearch (row);
                return;
            }
            // issue #206: a second press soon after, on the menu, is a double-click: the effect search instead
            if (e.mods.isLeftButtonDown() && ! e.mods.isAnyModifierKeyDown())
                armSecondClick (e, row);
            showAddMenu (row); // (FL: the plugin lands in this slot)
            return;
        }

        if (arrowBounds (row).contains (e.getPosition())) // FL's slot options arrow
        {
            selectedSlot = i;
            repaint();
            showSlotMenu (i);
            return;
        }

        // FL 2026 (live check round 190tc, raw/x0c; QUEUE-0.1.33 item 27 asked for Find an effect, FL renames): a middle-click
        // on a filled slot opens FL's in-place "Plugin name" box over it. Issue #572 (round 193b2, LYNX extra; FL does the same
        // with or without Ctrl): with Ctrl held, the effect search, whose pick replaces the slot's effect
        if (e.mods.isMiddleButtonDown() && ! e.mods.isLeftButtonDown() && ! e.mods.isRightButtonDown())
        {
            selectedSlot = i;
            repaint();
            if (flmods::ctrl (e.mods))
                showSlotSearch (row, true);
            else
                renameSlotInPlace (i);
            return;
        }

        selectedSlot = i;
        repaint();

        if (mixBounds (row).contains (e.getPosition()))
        {
            if (flmods::popup (e.mods))
                ui::showValueMenu (*this, &engine, specFor (mixParam, i), valueOf (mixParam, i), [this, i] (double v) { setValue (mixParam, i, v); });
            else if (ui::isResetClick (e))
            {
                setValue (mixParam, i, 1.0);
                showTip (mixParam, i, true);
            }
            else
            {
                dragParam = mixParam;
                dragStart = (*s)[(std::size_t) i].mix;
                drag.begin (e, dragStart);
                showTip (mixParam, i, false);
            }
            return;
        }

        // issue #320 (round 190sr, LYNX extra "mixer.altClickDeletes", off): Alt+click deletes the slot's effect (FL's confirm)
        if (slotaltclick::deletes() && e.mods.isAltDown() && e.mods.isLeftButtonDown() && ! e.mods.isShiftDown() && ! flmods::ctrl (e.mods)
            && ! ledBounds (row).contains (e.getPosition()))
        {
            askDeleteSlot (i);
            return;
        }
        if (flmods::popup (e.mods) || (e.mods.isShiftDown() && ! ledBounds (row).contains (e.getPosition()))) // (FL: Shift+click = the menu)
            showSlotMenu (i);
        else if (ledBounds (row).contains (e.getPosition()) && e.mods.isShiftDown())
            // FL's slot LED: Shift+click = "Lock/Unlock State", as on the track's mute switch (round 190ld)
            engine.editSong ([t = track, i] (Song& song) { mixerops::toggleSlotLock (song, t, i); });
        else if (ledBounds (row).contains (e.getPosition()) && (flmods::ctrl (e.mods) || e.mods.isAltDown()))
            // FL's slot LED: "Solo/Unsolo - (Ctrl+Left-Click), (Alt/Opt+Left-Click)" (round 190kn)
            engine.editSong ([t = track, i] (Song& song) { mixerops::soloSlot (song, t, i); });
        else if (ledBounds (row).contains (e.getPosition())) // LED: bypass
        {
            // round 190qh (D2-MX12, a LYNX extra): with several strips selected (this insert among them), the same slot of
            // every selected insert takes the clicked LED's new state
            auto targets = selectedInserts ? selectedInserts() : std::vector<int> {};
            if (targets.size() < 2 || std::find (targets.begin(), targets.end(), track) == targets.end())
                targets = { track };
            engine.editSong ([t = track, i, row = rowOf (i), targets] (Song& song) {
                auto& clicked = song.mixer[(std::size_t) t].effects[(std::size_t) i];
                clicked.enabled = ! clicked.enabled;
                auto others = targets;
                others.erase (std::remove (others.begin(), others.end(), t), others.end());
                mixerops::setSlotEnabledOn (song, others, row, clicked.enabled); // (the same mixer slot, FL's place)
            });
            ui::reportTweak (AutomationTarget { AutomationTargetKind::effectEnabled, track, i, 0 }); // (round 193d)
        }
        else
            dragSlot = i; // dragging the name moves the effect to another slot (a click shows its window)
        return;
    }

    if (selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::plugin
        && pluginButtonBounds().contains (e.getPosition()))
    {
        openPluginWindow (selectedSlot);
        return;
    }

    if (selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::parametricEq
        && pluginButtonBounds().withHeight (170).contains (e.getPosition()))
    {
        ParametricEqWindows::open (engine, track, selectedSlot);
        return;
    }

    if (selectedSlot >= 0 && selectedSlot < (int) s->size() && isSoundgoodizerApprox ((*s)[(std::size_t) selectedSlot])
        && pluginButtonBounds().contains (e.getPosition()))
    {
        NativeEffectWindows::open (engine, track, selectedSlot);
        return;
    }

    if (selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind == EffectKind::facetEq
        && pluginButtonBounds().withHeight (170).contains (e.getPosition()))
    {
        FacetEqWindows::open (engine, track, selectedSlot);
        return;
    }

    if (selectedSlot >= 0 && selectedSlot < (int) s->size() && (*s)[(std::size_t) selectedSlot].kind != EffectKind::volumeGate
        && ! vocoderSelected() && NativeEffectWindows::canOpen ((*s)[(std::size_t) selectedSlot].kind)
        && editorButtonBounds().contains (e.getPosition()))
    {
        openEditor (selectedSlot);
        return;
    }

    if (vocoderSelected() && bandLevelsBounds().contains (e.getPosition()))
    {
        if (flmods::popup (e.mods))
            showBandLevelMenu();
        else
        {
            dragParam = bandLevelParam;
            setBandLevel (e.getPosition());
        }
        return;
    }

    if (tuneSelected() && tuneKeysBounds().contains (e.getPosition()))
    {
        toggleTuneNote (e.getPosition());
        return;
    }

    if (gateSelected() && gateStepsBounds().contains (e.getPosition()))
    {
        if (flmods::popup (e.mods))
            showGatePatterns();
        else
        {
            dragParam = gateStepParam;
            setGateStep (e.getPosition());
        }
        return;
    }

    dragParam = knobAt (e.getPosition());

    if (dragParam >= 0 && flmods::popup (e.mods))
    {
        const auto p = dragParam;
        ui::showValueMenu (*this, &engine, specFor (p, selectedSlot), valueOf (p, selectedSlot),
                           [this, p, slot = selectedSlot] (double v) { setValue (p, slot, v); });
        dragParam = -1;
        return;
    }

    if (dragParam >= 0 && ui::isResetClick (e))
    {
        setValue (dragParam, selectedSlot, specFor (dragParam, selectedSlot).defaultValue);
        showTip (dragParam, selectedSlot, true);
        dragParam = -1;
        return;
    }

    if (dragParam >= 0)
    {
        dragStart = (*s)[(std::size_t) selectedSlot].params[(std::size_t) dragParam];
        drag.begin (e, dragStart);
        showTip (dragParam, selectedSlot, false);
    }
}

ui::ValueSpec EffectsPanel::specFor (int param, int slot) const
{
    const auto& song = engine.getSong();
    ui::ValueSpec spec;
    spec.pixelsForRange = 150.0;

    if (isEqParam (param)) // the built-in EQ (stored 0..1 here: gain ±18 dB, frequency 10 Hz..16 kHz log, width)
    {
        const auto band = (eqParamBase - param) / 3, what = (eqParamBase - param) % 3;
        const juce::String whatName = what == 0 ? tr ("level") : what == 1 ? tr ("frequency") : tr ("width");
        spec.name = lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name) + " - " + tr ("EQ band {0} ({1})", { juce::String (band + 1), tr (eqBandNames[band]) })
                    + " " + whatName;
        TrackEq defaults;
        spec.defaultValue = eqToValue (defaults, band, what);
        spec.toText = [band, what] (double v) {
            TrackEq eq;
            eqFromValue (eq, band, what, (float) v);
            const auto b = (std::size_t) band;
            return what == 0 ? juce::String (eq.gainDb[b], 1) + " dB"
                   : what == 1 ? (eq.hz[b] >= 1000.0f ? juce::String (eq.hz[b] / 1000.0f, 2) + " kHz" : juce::String ((int) eq.hz[b]) + " Hz")
                               : juce::String (eq.width[b], 2);
        };
        spec.fromText = ui::inverseOf (spec.toText, 0.0, 1.0);
        return spec;
    }

    if (const auto* s = slots(); s == nullptr || slot < 0 || slot >= (int) s->size())
        return spec;

    const auto& fx = (*slots())[(std::size_t) slot];
    const auto& info = effectInfo (fx.kind);
    const auto trackName = lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name);

    if (param == mixParam)
    {
        spec = ui::percentSpec (trackName + " - " + utf8 (info.name) + " - " + tr ("Mix"), 1.0);
        spec.target = AutomationTarget { AutomationTargetKind::effectMix, track, slot };
        return spec;
    }

    if (param < 0 || param >= (int) info.params.size())
        return spec;

    spec.name = trackName + " - " + utf8 (info.name) + " - " + tr (info.params[(std::size_t) param].name); // (as "Mix" above)
    spec.defaultValue = info.params[(std::size_t) param].defaultValue;
    spec.toText = [kind = fx.kind, param, bpm = song.bpm, context = fx.params] (double v) { return utf8 (formatEffectParam (kind, param, (float) v, bpm, context).c_str()); };
    spec.fromText = ui::inverseOf (spec.toText, 0.0, 1.0);
    spec.target = AutomationTarget { AutomationTargetKind::effectParam, track, slot, param };
    return spec;
}

double EffectsPanel::valueOf (int param, int slot) const
{
    if (isEqParam (param))
        return track >= 0 && track < (int) engine.getSong().mixer.size()
                   ? eqToValue (engine.getSong().mixer[(std::size_t) track].eq, (eqParamBase - param) / 3, (eqParamBase - param) % 3)
                   : 0.0;

    const auto* s = slots();

    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return 0.0;

    const auto& fx = (*s)[(std::size_t) slot];
    return param == mixParam ? fx.mix : (param >= 0 && param < (int) fx.params.size() ? fx.params[(std::size_t) param] : 0.0f);
}

void EffectsPanel::setValue (int param, int slot, double value)
{
    if (isEqParam (param))
    {
        engine.editSong ([t = track, band = (eqParamBase - param) / 3, what = (eqParamBase - param) % 3, v = (float) value] (Song& song) {
            if (t < (int) song.mixer.size())
                eqFromValue (song.mixer[(std::size_t) t].eq, band, what, v);
        });
        return;
    }

    const auto* s = slots();

    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;

    if (param == mixParam)
        engine.editSong ([t = track, slot, v = (float) value] (Song& song) { song.mixer[(std::size_t) t].effects[(std::size_t) slot].mix = v; });
    else if (param >= 0)
        engine.editSong ([t = track, slot, param, v = (float) value] (Song& song) {
            song.mixer[(std::size_t) t].effects[(std::size_t) slot].params[(std::size_t) param] = v;
        });
}

int EffectsPanel::mixKnobAt (juce::Point<int> p) const
{
    for (int i = 0; slots() != nullptr && i < (int) slots()->size(); ++i)
        if (mixBounds (rowOf (i)).contains (p))
            return i;

    return -1;
}

void EffectsPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // a spin that is scrolling the mixer goes on scrolling over the EQ, the knobs and the slot names (round 169c)
    if (ui::wheelScrolling())
    {
        ui::noteWheelScroll();
        juce::Component::mouseWheelMove (e, wheel);
        return;
    }

    if (freeze::frozenByInsert (engine.getSong(), track) >= 0 && refuseFrozenSlots (e.getPosition()))
        return;
    if (auto eqControl = eqControlAt (e.getPosition()); eqControl != 0)
    {
        // round 190oa (DF-86, capture 190oa A5: FL's wheel over a band changes its level, ≈ 0.8 dB a notch); Ctrl+wheel
        // keeps LYNX's width
        // (issue #457, round 190wc: only while Settings › "Mouse wheel on knobs and faders" is Always, FL's way; with "Only
        // with Ctrl held" Ctrl+wheel is the width, as in Always, and the plain wheel scrolls the panel)
        if (! ui::wheelTurnsKnobs (e))
        {
            juce::Component::mouseWheelMove (e, wheel);
            return;
        }
        if (isEqPoint (eqControl) && ! flmods::ctrl (e.mods) && wheel.deltaY != 0.0f)
        {
            const auto band = (std::size_t) (eqPointBase - eqControl);
            const auto now = engine.getSong().mixer[(std::size_t) track].eq.gainDb[band];
            const auto db = juce::jlimit (-eqRangeDb, eqRangeDb, std::round ((now + (wheel.deltaY > 0.0f ? 0.8f : -0.8f) * (wheel.isReversed ? -1.0f : 1.0f)) * 10.0f) / 10.0f);
            engine.editSong ([t = track, band, db] (Song& s) {
                if (t < (int) s.mixer.size())
                    s.mixer[(std::size_t) t].eq.gainDb[band] = db;
            });
            showTip (eqParamBase - (int) band * 3, -1, true);
            return;
        }
        if (isEqPoint (eqControl)) // (Ctrl) the band's width
            eqControl = eqParamBase - (eqPointBase - eqControl) * 3 - 2;
        if (const auto v = ui::wheelValue (valueOf (eqControl, -1), e, wheel, specFor (eqControl, -1)))
        {
            setValue (eqControl, -1, *v);
            showTip (eqControl, -1, true);
        }
        return;
    }

    if (const auto slot = mixKnobAt (e.getPosition()); slot >= 0)
    {
        if (const auto v = ui::wheelValue (valueOf (mixParam, slot), e, wheel, specFor (mixParam, slot)))
        {
            setValue (mixParam, slot, *v);
            showTip (mixParam, slot, true);
        }
        return;
    }

    if (const auto p = knobAt (e.getPosition()); p >= 0)
    {
        if (const auto v = ui::wheelValue (valueOf (p, selectedSlot), e, wheel, specFor (p, selectedSlot)))
        {
            setValue (p, selectedSlot, *v);
            showTip (p, selectedSlot, true);
        }
        return;
    }

    // FL 2026.2 (round 190qf): over a slot list longer than its 10 rows the wheel scrolls it, and Shift+wheel moves the
    // effect ("(Shift+Mouse-Wheel) moves effect slots again"). With 10 rows the plain wheel still moves it, as FL 2026.1
    // (to verify with 2026.2).
    if (slotsScroll() && ! e.mods.isShiftDown() && listBounds().contains (e.getPosition()))
    {
        const auto delta = (wheel.isReversed ? -1.0 : 1.0) * (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX);
        if (const auto steps = controls::slotWheelSteps (slotScrollWheel, delta, wheel.isSmooth, wheel.isInertial); steps != 0)
            scrollSlotsTo (firstRow() + (steps > 0 ? -1 : 1) * std::abs (steps));
        return;
    }

    // FL (REA FUN_012ab750): the wheel over a slot moves its effect one slot up or down (into an empty slot too,
    // wrapping around the rows) and the mouse pointer follows it. A trackpad's small steps add up to one move.
    if (const auto slot = slotAt (e.getPosition()); slot >= 0)
    {
        const auto delta = (wheel.isReversed ? -1.0 : 1.0) * (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX);
        if (wheelSlot != slot || juce::Time::getMillisecondCounter() - wheelTime > 400)
            wheelAccumulator = 0.0;
        wheelSlot = slot;
        wheelTime = juce::Time::getMillisecondCounter();
        const auto steps = controls::slotWheelSteps (wheelAccumulator, delta, wheel.isSmooth, wheel.isInertial);
        if (steps == 0)
            return;
        int now = -1;
        engine.editSongStructural ([t = track, slot, steps, &now] (Song& song) { now = mixerops::moveEffectBy (song, t, slot, steps > 0 ? -1 : 1); });
        if (now >= 0)
        {
            selectedSlot = wheelSlot = now;
            revealRow (rowOf (now)); // (round 190qf: a move past the rows in view scrolls the list)
            const auto target = slotBounds (rowOf (now));
            juce::Desktop::getInstance().getMainMouseSource().setScreenPosition (localPointToGlobal (juce::Point<int> (e.x, target.getCentreY())).toFloat());
        }
        repaint();
        return;
    }

    ui::noteWheelScroll();
    juce::Component::mouseWheelMove (e, wheel);
}

// round 192a2: "Loading <plugin>..." for the slot whose name is at `p`, while its plugin loads in its own process, else ""
juce::String EffectsPanel::loadingNameAt (juce::Point<int> p) const
{
    for (int i = 0; i < rowCount(); ++i)
        if (slotBounds (i).contains (p))
            return effectIn (i) >= 0 && ! arrowBounds (i).contains (p) && ! ledBounds (i).contains (p) && ! mixBounds (i).contains (p)
                     ? ui::loadingOr (engine, { -1, track, effectIn (i) }) : juce::String();
    return {};
}

juce::String EffectsPanel::quickTipAt (juce::Point<int> p, juce::Rectangle<int>& target) const
{
    const auto tip = loadingNameAt (p);
    for (int i = 0; tip.isNotEmpty() && i < rowCount(); ++i)
        if (slotBounds (i).contains (p))
            target = slotBounds (i);
    return tip;
}

ui::Hint EffectsPanel::hintAt (juce::Point<int> p)
{
    const auto gesture = ui::valueGestures();

    if (isEqParam (dragParam))
        return ui::valueHint (specFor (dragParam, -1), valueOf (dragParam, -1), gesture);

    if (const auto eqControl = eqControlAt (p); eqControl != 0)
    {
        if (isEqParam (eqControl))
            return ui::valueHint (specFor (eqControl, -1), valueOf (eqControl, -1), gesture);
        ui::Hint h;
        const auto band = eqPointBase - eqControl;
        h.text = tr ("EQ: [LMB] drag the band's frequency and level  [RMB] drag its level  [Wheel] level  [Ctrl][Wheel] width  [2xLMB] back to 0 dB");
        h.value = tr ("Band {0}", { juce::String (band + 1) }) + " - " + tr (eqBandNames[band]);
        return h;
    }

    if (slots() != nullptr && eqFoldBounds().contains (p))
    {
        ui::Hint h;
        h.text = (eqFolded ? tr ("Insert EQ (folded): [LMB] unfold it") : tr ("Insert EQ: [LMB] fold it (it folds by itself when the mixer is short)"))
                 + "  " + tr ("[RMB] bypass");
        return h;
    }

    if (outputBounds().contains (p))
    {
        ui::Hint h;
        h.text = track == 0 ? tr ("Audio output target: the outputs of your audio device the Master plays on  [LMB] choose")
                            : tr ("Audio output target: through the Master by default; optional: also straight to an output of your audio interface (a mono output too)  [LMB] choose");
        h.value = outputName();
        h.hasMenu = true;
        return h;
    }

    if (dragParam == mixParam || (dragParam >= 0 && drag.isActive()))
        return ui::valueHint (specFor (dragParam, dragParam == mixParam ? juce::jmax (0, selectedSlot) : selectedSlot),
                              valueOf (dragParam, dragParam == mixParam ? juce::jmax (0, selectedSlot) : selectedSlot), gesture);

    if (const auto slot = mixKnobAt (p); slot >= 0)
        return ui::valueHint (specFor (mixParam, slot), valueOf (mixParam, slot), gesture);

    if (const auto param = knobAt (p); param >= 0)
        return ui::valueHint (specFor (param, selectedSlot), valueOf (param, selectedSlot), gesture);

    ui::Hint h;
    if (const auto sc = sidechainButtonBounds(); ! sc.isEmpty() && sc.contains (p))
    {
        h.text = tr ("Sidechain input: the insert this effect listens to. Picking one routes it here at level 0; it keeps its own outputs  [LMB] choose");
        h.hasMenu = true;
        return h;
    }
    if (const auto* s = slots(); s != nullptr && selectedSlot >= 0 && selectedSlot < (int) s->size()
                                 && NativeEffectWindows::canOpen ((*s)[(std::size_t) selectedSlot].kind) && editorButtonBounds().contains (p))
    {
        h.text = tr ("Open the effect's window (its full controls, as in FL); clicking the slot's name does the same");
        return h;
    }
    if (track > 0 && armBounds().contains (p))
    {
        h.text = mixerinput::armHint (engine, track);
        h.hasMenu = true;
        return h;
    }
    if (track >= 0 && inputBoxBounds().contains (p))
    {
        h.text = track == 0 ? tr ("Audio input source: the microphone or interface input the Master plays (through its effects)  [LMB] choose")
                            : tr ("Audio input source: the microphone or interface input this insert plays and records  [LMB] choose");
        h.hasMenu = true;
        const auto& mt = engine.getSong().mixer[(std::size_t) track];
        if (mt.inputChannel >= 0)
            h.value = lynx::utf8text::toJuce (inputSourceName (mt.inputChannel, mt.inputStereo, engine.getInputChannelNames()));
        return h;
    }
    if (fxSwitchBounds().contains (p) && slots() != nullptr && ! slots()->empty())
    {
        h.text = tr ("All effects of this insert on/off; right-click opens or closes their plugin windows");
        h.hasMenu = true;
        return h;
    }

    if (addTabBounds().contains (p)) // (round 190qf)
    {
        h.text = rowCount() < maxEffectSlots ? tr ("Add an effect slot (up to {0})", { juce::String (maxEffectSlots) })
                                             : tr ("{0} slots (the most)", { juce::String (maxEffectSlots) });
        h.hasMenu = true;
        return h;
    }
    if (slotScrollBounds().contains (p))
    {
        h.text = tr ("Scroll the effect slots (or the mouse wheel over them; Shift+wheel moves an effect)");
        return h;
    }

    for (int i = 0; i < rowCount(); ++i)
        if (slotBounds (i).contains (p))
        {
            const auto used = effectIn (i) >= 0;
            if (used && engine.isSlotLowLatencyBypassed (track, effectIn (i))) // round 190aq
            {
                const auto ms = 1000.0 * engine.lowLatencyBypassedLatency (track, effectIn (i)) / juce::jmax (1.0, engine.getTransport().sampleRate.load());
                h.text = tr ("Bypassed by \"Low latency while recording\": this effect adds {0} ms of latency and an armed or monitored insert plays through it. It comes back when that insert is disarmed",
                             { juce::String (ms, ms < 10.0 ? 1 : 0) });
                h.hasMenu = true;
                return h;
            }
            // round 190zk (E-smartDisable a24bfd): a sleeping slot says why its LED is dim
            if (used && effectIn (i) < 32 && (asleepShown & (1u << effectIn (i))) != 0 && ledBounds (i).contains (p))
            {
                h.text = tr ("Asleep: its input has been silent for a while, so this effect is left out until sound comes back (Smart disable)");
                h.hasMenu = true;
                return h;
            }
            h.text = used ? (arrowBounds (i).contains (p) ? tr ("Effect slot options: replace, move, delete...")
                             : ledBounds (i).contains (p) ? tr ("Effect on/off: click bypasses.  Ctrl+click or Alt+click: solo this effect (again: all on).  Shift+click: lock its state")
                                                          : tr ("Effect slot: click shows or hides its window (and its knobs below), the LED bypasses, the wheel or a drag moves it up or down, right-click: options, Ctrl+middle-click: search for a replacement"))
                          : tr ("Empty slot: click to add an effect, double-click or middle-click to search for one");
            h.hasMenu = used;
            if (const auto loading = loadingNameAt (p); loading.isNotEmpty()) // (round 192a2)
                h.text = loading;
        }

    return h;
}

void EffectsPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (slotScrollDrag)
    {
        const auto bar = slotScrollBounds();
        const auto spare = rowCount() - flEffectSlots;
        scrollSlotsTo (juce::roundToInt ((float) spare * (float) (e.y - bar.getY()) / (float) juce::jmax (1, bar.getHeight())));
        return;
    }
    if (dragSlot >= 0)
    {
        // issue #370 (round 190ua, LYNX extra "mixer.slotDragCopy", on): out of the panel sideways, the slot's name becomes a
        // copy of the effect with its exact state, dropped on a strip (or back on a slot); FL does nothing there
        if (slotdragcopy::enabled() && e.getDistanceFromDragStart() > 4 && (e.x < 0 || e.x >= getWidth()))
        {
            if (auto payload = slotdrag::payloadFor (engine, track, dragSlot, slotcopy::Mode::exact))
            {
                const auto area = slotBounds (rowOf (dragSlot));
                const auto picture = area.isEmpty() ? juce::Image() : createComponentSnapshot (area, true, 1.0f);
                slotdrag::begin (*payload, picture, e.getMouseDownPosition() - area.getPosition());
            }
            dragSlot = dropSlot = -1;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            repaint();
            return;
        }
        if (e.getDistanceFromDragStart() > 4)
        {
            // past the list's top or bottom edge, the list scrolls one row a step (round 190qf)
            if (e.y < slotsTop && firstRow() > 0)
                scrollSlotsTo (firstRow() - 1);
            else if (e.y >= listBounds().getBottom() && e.y < slotsBottom() + slotHeight && firstRow() + flEffectSlots < rowCount())
                scrollSlotsTo (firstRow() + 1);
            const auto target = juce::jlimit (firstRow(), juce::jmin (rowCount(), firstRow() + flEffectSlots) - 1,
                                              firstRow() + (e.y - slotsTop) / slotHeight); // (empty slots too, as FL)
            if (target != dropSlot)
            {
                dropSlot = target;
                setMouseCursor (juce::MouseCursor::DraggingHandCursor);
                repaint();
            }
        }
        return;
    }

    if (isEqPoint (dragParam))
    {
        if (eqLevelDrag) // (round 190oa, DF-86: FL's right-drag = the level alone, on the graph's dB scale)
        {
            const auto graph = eqGraphBounds().toFloat().reduced (4.0f);
            const auto db = juce::jlimit (-eqRangeDb, eqRangeDb,
                                          std::round ((eqLevelFrom.second + (eqLevelFrom.first - e.position.y) / (graph.getHeight() * 0.5f) * eqRangeDb) * 10.0f) / 10.0f);
            engine.editSong ([t = track, band = eqPointBase - dragParam, db] (Song& s) {
                if (t < (int) s.mixer.size())
                    s.mixer[(std::size_t) t].eq.gainDb[(std::size_t) band] = db;
            });
            return;
        }
        setEqFromGraph (eqPointBase - dragParam, e.getPosition());
        return;
    }

    if (isEqParam (dragParam))
    {
        setValue (dragParam, -1, drag.update (e, specFor (dragParam, -1)));
        showTip (dragParam, -1, false);
        return;
    }

    if (dragParam == gateStepParam)
    {
        setGateStep (e.getPosition());
        return;
    }

    if (dragParam == bandLevelParam)
    {
        setBandLevel (e.getPosition());
        return;
    }

    if (dragParam == mixParam)
    {
        setValue (mixParam, selectedSlot, drag.update (e, specFor (mixParam, selectedSlot)));
        showTip (mixParam, selectedSlot, false);
        return;
    }

    if (dragParam < 0)
        return;

    setValue (dragParam, selectedSlot, drag.update (e, specFor (dragParam, selectedSlot)));
    showTip (dragParam, selectedSlot, false);
}

void EffectsPanel::showTip (int param, int slot, bool transient)
{
    if (isEqParam (param))
    {
        const auto band = (eqParamBase - param) / 3, what = (eqParamBase - param) % 3;
        const auto area = what == 0 ? eqFaderBounds (band) : eqKnobBounds (band, what);
        const auto spec = specFor (param, -1);
        ui::postHint (ui::valueHint (spec, valueOf (param, -1), ui::valueGestures()));
        if (transient)
            ui::flashValueTip (*this, area, spec.text (valueOf (param, -1)));
        else
            ui::showValueTip (*this, area, spec.text (valueOf (param, -1)));
        return;
    }

    const auto* s = slots();

    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;

    const auto area = param == mixParam ? mixBounds (rowOf (slot)) : knobBounds (param).withHeight (juce::jlimit (30, 44, knobBounds (param).getHeight() - 30));
    const auto text = specFor (param, slot).text (valueOf (param, slot));
    ui::postHint (ui::valueHint (specFor (param, slot), valueOf (param, slot), ui::valueGestures()));

    if (transient)
        ui::flashValueTip (*this, area, text);
    else
        ui::showValueTip (*this, area, text);
}

void EffectsPanel::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    auto slot = -1; // (a row)
    auto param = -1;
    auto led = false;

    for (int i = 0; i < rowCount(); ++i)
        if (slotBounds (i).contains (p))
            slot = i;

    if (const auto m = mixKnobAt (p); m >= 0)
    {
        slot = rowOf (m);
        param = mixParam;
    }
    else if (slot < 0)
        param = knobAt (p);
    else
        led = p.x < slotBounds (slot).getX() + 22;

    const auto input = track > 0 && armBounds().contains (p) ? 1 : track >= 0 && inputBoxBounds().contains (p) ? 2 : 0;
    const auto eq = eqControlAt (p);
    const auto output = outputBounds().contains (p);
    auto arrow = false;
    for (int i = 0; i < rowCount(); ++i)
        if (arrowBounds (i).contains (p))
        {
            slot = i;
            arrow = true;
        }
    if (slot >= 0)
        led = ledBounds (slot).contains (p);

    if (const auto sc = sidechainButtonBounds(); sc.contains (p) != hoverSidechain) // round 177b
    {
        hoverSidechain = ! hoverSidechain;
        repaint (sc);
    }
    if (const auto tab = addTabBounds(); tab.contains (p) != hoverAddTab) // (round 190qf)
    {
        hoverAddTab = ! hoverAddTab;
        repaint (tab.expanded (2));
    }

    // round 190tb (capture D1): FL's slot panel shows the pointing hand on a slot (its name, its on / off switch, its ▸) and on
    // the input / output boxes; the mix knobs, the knobs and the EQ keep the arrow
    setMouseCursor ((slot >= 0 && param < 0) || input != 0 || output ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

    if (slot != hoverSlot || param != hoverParam || led != hoverLed || input != hoverInput || eq != hoverEq || output != hoverOutput || arrow != hoverArrow)
    {
        hoverEq = eq;
        hoverOutput = output;
        hoverArrow = arrow;
        hoverInput = input;
        hoverSlot = slot;
        hoverParam = param;
        hoverLed = led;
        repaint();
    }
}

void EffectsPanel::mouseExit (const juce::MouseEvent&)
{
    if (std::exchange (hoverAddTab, false))
        repaint (addTabBounds().expanded (2));
    if (hoverSlot >= 0 || hoverParam != -1 || hoverInput != 0 || hoverEq != 0 || hoverOutput || hoverArrow)
    {
        hoverEq = 0;
        hoverOutput = hoverArrow = false;
        hoverInput = 0;
        hoverSlot = hoverParam = -1;
        hoverLed = false;
        repaint();
    }
}

bool EffectsPanel::eqGestureForSnapshot (int band, int dy, int notches)
{
    const auto at = eqHandle (band);
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    const auto event = [&] (juce::Point<float> p, juce::ModifierKeys mods) {
        return juce::MouseEvent (source, p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, now, at, now, 1, p != at);
    };
    if (notches != 0)
    {
        juce::MouseWheelDetails wheel { 0.0f, notches > 0 ? 0.25f : -0.25f, false, false, false };
        for (int i = 0; i < std::abs (notches); ++i)
            mouseWheelMove (event (at, {}), wheel);
        return false;
    }
    const juce::ModifierKeys right (juce::ModifierKeys::rightButtonModifier);
    mouseDown (event (at, right));
    mouseDrag (event (at.translated (0.0f, (float) -dy), right));
    const auto orange = eqLevelDrag;
    mouseUp (event (at.translated (0.0f, (float) -dy), right));
    return orange;
}

void EffectsPanel::mouseUp (const juce::MouseEvent& e)
{
    if (std::exchange (eqLevelDrag, false)) // (round 190oa: the curve's own colour again)
        repaint (eqGraphBounds());
    if (std::exchange (slotScrollDrag, false))
    {
        repaint (slotScrollBounds().expanded (2));
        return;
    }
    // a click on the slot's name (not a drag, not the second click of a double-click) shows or hides its window (FL)
    if (dragSlot >= 0 && dropSlot < 0 && ! e.mouseWasDraggedSinceMouseDown() && e.getNumberOfClicks() == 1)
    {
        const auto slot = dragSlot;
        dragSlot = -1;
        toggleEditor (slot);
    }

    if (dragSlot >= 0 && dropSlot >= 0 && dropSlot != rowOf (dragSlot))
    {
        bool moved = false;
        engine.editSongStructural ([t = track, from = dragSlot, to = dropSlot, &moved] (Song& song) { moved = mixerops::moveEffectToRow (song, t, from, to); });
        if (moved)
            selectedSlot = effectIn (dropSlot);
    }

    if (dragSlot >= 0)
        setMouseCursor (juce::MouseCursor::NormalCursor);

    dragSlot = dropSlot = -1;
    repaint();
    dragParam = -1;
    drag.end();
    ui::hideValueTip();
    ui::clearPostedHint();
}

void EffectsPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (refuseFrozenSlots (e.getPosition()))
        return;
    if (const auto eqControl = eqControlAt (e.getPosition()); eqControl != 0)
    {
        if (isEqPoint (eqControl)) // the band back to 0 dB
            setValue (eqParamBase - (eqPointBase - eqControl) * 3, -1, specFor (eqParamBase, -1).defaultValue);
        else
            setValue (eqControl, -1, specFor (eqControl, -1).defaultValue);
        return;
    }

    // issue #206: a double-click on an empty slot that reached the panel (no menu came between the clicks)
    if (! e.mods.isAnyModifierKeyDown())
        for (int row = 0; row < rowCount(); ++row)
            if (slotBounds (row).contains (e.getPosition()) && effectIn (row) < 0)
            {
                juce::PopupMenu::dismissAllActiveMenus();
                showSlotSearch (row);
                return;
            }

    for (int i = 0; slots() != nullptr && i < (int) slots()->size(); ++i)
        if (mixBounds (rowOf (i)).contains (e.getPosition()))
        {
            engine.editSong ([t = track, i] (Song& song) { song.mixer[(std::size_t) t].effects[(std::size_t) i].mix = 1.0f; });
            return;
        }
        else if (slotBounds (rowOf (i)).contains (e.getPosition()) && ! arrowBounds (rowOf (i)).contains (e.getPosition()) && ! ledBounds (rowOf (i)).contains (e.getPosition()))
        {
            openEditor (i); // (the first click opened it, round 170b): it stays open and comes to the front
            return;
        }

    const auto p = knobAt (e.getPosition());

    if (p < 0)
        return;

    const auto kind = (*slots())[(std::size_t) selectedSlot].kind;
    const auto value = effectInfo (kind).params[(std::size_t) p].defaultValue;
    engine.editSong ([t = track, slot = selectedSlot, p, value] (Song& song) {
        song.mixer[(std::size_t) t].effects[(std::size_t) slot].params[(std::size_t) p] = value;
    });
}

bool EffectsPanel::isInterestedInDragSource (const SourceDetails& details)
{
    return (BrowserComponent::isBrowserDrag (details) && BrowserComponent::draggedFile (details).hasFileExtension ("fst;adv;adg"))
           || BrowserComponent::isEffectDrag (details) || BrowserComponent::isGeneratorDrag (details);
}

// round 190zp-c (K-feedback 0ec299): the drop target marked while dragging over the effect slots
void EffectsPanel::markDrop (std::optional<juce::Point<int>> at)
{
    auto mark = -2;
    if (at.has_value() && slots() != nullptr)
    {
        mark = -1;
        for (int row = 0; row < rowCount(); ++row)
            if (slotBounds (row).contains (*at))
                mark = row;
    }
    if (mark != dropMark)
    {
        dropMark = mark;
        repaint();
    }
}

void EffectsPanel::itemDragMove (const SourceDetails& details)
{
    // (a generator makes a new channel routed here: no slot to mark)
    markDrop (BrowserComponent::isGeneratorDrag (details) ? std::nullopt : std::optional<juce::Point<int>> (details.localPosition.toInt()));
}

void EffectsPanel::fileDragMove (const juce::StringArray& files, int x, int y)
{
    markDrop (isInterestedInFileDrag (files) ? std::optional<juce::Point<int>> ({ x, y }) : std::nullopt);
}

juce::String EffectsPanel::dropMarkTextForCheck() const
{
    if (dropMark == -2)
        return {};
    if (dropMark < 0)
        return tr ("First free slot");
    return effectIn (dropMark) >= 0 ? tr ("Replace") : tr ("Add here");
}

void EffectsPanel::paintOverChildren (juce::Graphics& g)
{
    if (dropMark == -2)
        return;
    const auto area = dropMark >= 0 ? slotBounds (dropMark) : listBounds();
    if (area.isEmpty())
        return;
    g.setColour (theme::colour::accent);
    g.drawRoundedRectangle (area.toFloat().reduced (1.0f), theme::radius::sm, 2.0f);
    const auto text = dropMarkTextForCheck();
    const auto font = theme::font (theme::type::caption, true);
    const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, text)) + 10;
    const auto tag = juce::Rectangle<int> (area.getRight() - w - 4, area.getY() + 2, w, juce::jmin (16, area.getHeight() - 4));
    g.setColour (theme::colour::accent);
    g.fillRoundedRectangle (tag.toFloat(), theme::radius::sm);
    g.setColour (theme::colour::onAccent);
    g.setFont (font);
    g.drawText (text, tag, juce::Justification::centred, false);
}

void EffectsPanel::itemDropped (const SourceDetails& details)
{
    markDrop (std::nullopt);
    if (BrowserComponent::isGeneratorDrag (details))
    {
        if (auto c = BrowserComponent::draggedGenerator (details); c && onInstrumentDropped != nullptr
                                                                    && track >= 0 && track < (int) engine.getSong().mixer.size())
            onInstrumentDropped (track, std::move (*c));
        return;
    }
    if (BrowserComponent::isEffectDrag (details))
    {
        if (auto fx = BrowserComponent::draggedEffect (details))
            dropEffect (std::move (*fx), details.localPosition);
        return;
    }
    dropPreset (BrowserComponent::draggedFile (details), details.localPosition);
}

bool EffectsPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    // FL presets (.fst) and, round 190fm, Live's device / rack presets the user owns (.adv / .adg, core/AlsImport.h)
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("fst;adv;adg");
}

void EffectsPanel::filesDropped (const juce::StringArray& files, int x, int y)
{
    markDrop (std::nullopt);
    if (! files.isEmpty())
        dropPreset (juce::File (files[0]), { x, y });
}

bool EffectsPanel::dropPreset (const juce::File& file, juce::Point<int> position)
{
    if (freeze::frozenByInsert (engine.getSong(), track) >= 0 && refuseFrozenSlots (position))
        return false;
    juce::MemoryBlock data;

    if (slots() == nullptr || ! file.loadFileAsData (data))
        return false;

    const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
    if (file.hasFileExtension ("adv;adg")) // round 190fm: a Live device or Audio Effect Rack preset → LYNX's own engines
    {
        std::string error;
        if (auto live = importLiveDevicePreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize()), livePresetImportOptions (file), &error))
            return dropEffect (std::move (live->slot), position);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Preset"),
                                                tr ("LYNX SHARE can't build an effect from this preset. Load the plugin itself, then open the preset from its window's preset menu."));
        return false;
    }
    const auto fx = effectFromFlPreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize()), engine.getSong().bpm, natives::flDataReader (flStudioAccess()));

    if (! fx)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Preset"),
                                                tr ("LYNX SHARE can't build an effect from this preset. Load the plugin itself, then open the preset from its window's preset menu."));
        return false;
    }

    return dropEffect (*fx, position);
}

bool EffectsPanel::dropEffect (EffectSlot fx, juce::Point<int> position)
{
    if (freeze::frozenByInsert (engine.getSong(), track) >= 0 && refuseFrozenSlots (position))
        return false;
    if (slots() == nullptr)
        return false;

    auto target = -1, emptyRow = -1;
    for (int row = 0; row < rowCount(); ++row)
        if (slotBounds (row).contains (position))
        {
            target = effectIn (row);
            emptyRow = target < 0 ? row : -1;
        }

    if (target < 0 && (int) slots()->size() >= maxEffectSlots)
        return false;

    int added = -1;
    engine.editSongBesideLoads ([t = track, target, emptyRow, &added, fx = std::move (fx)] (Song& song) {
        auto& effects = song.mixer[(std::size_t) t].effects;
        if (target >= 0 && target < (int) effects.size())
            effects[(std::size_t) target] = fx;
        else if (emptyRow >= 0) // dropped on an empty slot: it lands there (FL)
            added = mixerops::insertEffectAtRow (song, t, fx, emptyRow);
        else
            effects.push_back (fx);
    });
    selectedSlot = target >= 0 ? target : added >= 0 ? added : (int) slots()->size() - 1;
    repaint();
    return true;
}

std::pair<int, int> EffectsPanel::slotDropAt (juce::Point<int> local) const
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size())
        return { -1, -1 };
    for (int row = firstRow(); row < rowCount(); ++row)
        if (slotBounds (row).contains (local))
            return { track, row }; // (an empty slot: there; a filled one: replaced)
    return { track, -1 };
}

void EffectsPanel::slotDropped (const slotdrag::Payload& payload, juce::Point<int> local)
{
    const auto [t, row] = slotDropAt (local);
    if (t < 0)
        return;
    const auto done = slotdrag::apply (payload, t, row);
    if (done.index < 0)
        return;
    if (payload.wholeTrack) // (a mixer track state: onto this panel's track, FL)
    {
        repaint();
        return;
    }
    selectedSlot = done.index;
    openEditor (done.index); // (FL opens the copy's window)
    repaint();
}

juce::Rectangle<int> EffectsPanel::fxSwitchForCheck() const { return fxSwitchBounds(); }

juce::Rectangle<int> EffectsPanel::fxSwitchBounds() const
{
    return { getWidth() - 58, 6, 48, panelHeader - 12 };
}

int EffectsPanel::slotAt (juce::Point<int> p) const
{
    const auto* s = slots();
    for (int i = 0; s != nullptr && i < (int) s->size(); ++i)
        if (const auto row = rowOf (i); slotBounds (row).contains (p) && ! mixBounds (row).contains (p) && ! ledBounds (row).contains (p) && ! arrowBounds (row).contains (p))
            return i;
    return -1;
}

void EffectsPanel::toggleAllWindows()
{
    // opens every plugin effect window of the insert, or closes them all when one is open
    const auto* s = slots();
    if (s == nullptr)
        return;

    bool anyOpen = false;
    for (int i = 0; i < (int) s->size(); ++i)
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (track, i).get()))
            anyOpen = anyOpen || PluginWindows::isOpen (p->getInstance());

    for (int i = 0; i < (int) s->size(); ++i)
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (track, i).get()))
        {
            if (anyOpen)
                PluginWindows::close (p->getInstance());
            else
                openPluginWindow (i);
        }
}

juce::Rectangle<int> EffectsPanel::pluginButtonBounds() const
{
    return { 20, slotsBottom() + 30, getWidth() - 40, 30 };
}

void EffectsPanel::openEditor (int slot)
{
    if (freeze::frozenByInsert (engine.getSong(), track) >= 0) // (round 190ff: its effects are not loaded)
        return;
    const auto* s = slots();
    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;
    const auto kind = (*s)[(std::size_t) slot].kind;
    if (kind == EffectKind::plugin)
        openPluginWindow (slot);
    else if (kind == EffectKind::parametricEq)
        ParametricEqWindows::open (engine, track, slot);
    else if (NativeEffectWindows::canOpen ((*s)[(std::size_t) slot]))
        NativeEffectWindows::open (engine, track, slot);
}

void EffectsPanel::toggleEditor (int slot)
{
    if (freeze::frozenByInsert (engine.getSong(), track) >= 0) // (round 190ff: its effects are not loaded)
        return;
    const auto* s = slots();
    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;
    // FL (REA FUN_012bde10, the slot name button's click): the plugin's editor is shown, or hidden when it shows
    if ((*s)[(std::size_t) slot].kind == EffectKind::plugin)
    {
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (track, slot).get()); p != nullptr && PluginWindows::isOpen (p->getInstance()))
        {
            PluginWindows::close (p->getInstance());
            return;
        }
        if (PluginLoadingWindows::close (engine, { -1, track, slot })) // (round 192a2)
            return;
        openPluginWindow (slot);
        return;
    }
    if (! ui::SlotGoneWatcher::closeWindow (engine, track, slot))
        openEditor (slot);
}

juce::Rectangle<int> EffectsPanel::editorButtonBounds() const
{
    // on the title row of the selected effect's knobs
    return { getWidth() - 96, (tuneSelected() ? tuneKeysBounds().getY() : knobBounds (0).getY()) - 29, 86, 20 };
}

void EffectsPanel::paintSidechainButton (juce::Graphics& g, const EffectSlot& slot)
{
    using namespace theme;
    const auto b = sidechainButtonBounds().toFloat();
    if (b.isEmpty())
        return;
    const auto source = pluginheader::sidechainSourceText (engine.getSong(), slot);
    const auto hover = b.contains (getMouseXYRelative().toFloat());
    theme::fillRoundRect (g, b, radius::md, hover ? colour::bg5 : colour::bg4);
    if (source.isNotEmpty()) // linked: the accent edge, as a lit route
    {
        g.setColour (colour::accent.withAlpha (theme::alpha::strong));
        g.drawRoundedRectangle (b.reduced (0.5f), radius::md, 1.0f);
    }
    icons::draw (g, Icon::link, b.withWidth (22.0f).withSizeKeepingCentre (13.0f, 13.0f).translated (4.0f, 0.0f),
                 source.isNotEmpty() ? colour::accent : colour::textSecondary);
    const auto modulator = slot.kind == EffectKind::vocoder || slot.kind == EffectKind::vocodex;
    const auto text = (modulator ? tr ("Modulator") : tr ("SC")) + ": " + (source.isNotEmpty() ? source : tr ("None"));
    g.setColour (source.isNotEmpty() ? colour::textPrimary : colour::textSecondary);
    g.setFont (font (type::small));
    textcache::drawFittedText (g, text, b.withTrimmedLeft (24.0f).withTrimmedRight (14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    juce::Path tri; // ▾: it opens a list
    const auto a = juce::Point<float> (b.getRight() - 9.0f, b.getCentreY());
    tri.addTriangle (a.x - 3.5f, a.y - 2.0f, a.x + 3.5f, a.y - 2.0f, a.x, a.y + 2.5f);
    g.setColour (colour::textSecondary);
    g.fillPath (tri);
}

int EffectsPanel::titleRowY() const
{
    return (gateSelected() ? gateStepsBounds().getY() : vocoderSelected() ? bandLevelsBounds().getY()
            : tuneSelected() ? tuneKeysBounds().getY() : knobBounds (0).getY()) - 28;
}

juce::Rectangle<int> EffectsPanel::sidechainButtonBounds() const
{
    const auto* s = slots();
    if (s == nullptr || selectedSlot < 0 || selectedSlot >= (int) s->size() || track < 0)
        return {};
    const auto& slot = (*s)[(std::size_t) selectedSlot];
    if (slot.kind == EffectKind::facetEq || slot.kind == EffectKind::parametricEq || slot.kind == EffectKind::parallel
        || isSoundgoodizerApprox (slot)) // (Facet EQ: its own picker on its curve page)
        return {};
    if (! pluginheader::takesSidechain (engine, track, selectedSlot))
        return {};
    if (slot.kind == EffectKind::plugin) // under the plugin's name
    {
        const auto button = pluginButtonBounds();
        return { button.getX(), button.getBottom() + 38, button.getWidth(), 22 };
    }
    const auto editorButton = slot.kind != EffectKind::volumeGate && ! vocoderSelected() && NativeEffectWindows::canOpen (slot.kind);
    const auto right = editorButton ? editorButtonBounds().getX() - 6 : getWidth() - 10;
    const auto width = juce::jmin (130, juce::jmax (0, right - 90));
    return width < 60 ? juce::Rectangle<int>() : juce::Rectangle<int> (right - width, titleRowY(), width, 20);
}

void EffectsPanel::openPluginWindow (int slot)
{
    // round 190oq (issue #243): an ARA insert opens the plugin's editor with the audio clips routed here
    if (aramenu::isAraSlot (engine, track, slot) && aramenu::openInsertEditor (engine, track))
        return;
    // Online Sessions P5-A1: an effect the session's host plays on this insert opens its parameter editor
    if (liveui::showHostedEditor ({ { live::Kind::insert, (std::uint64_t) juce::jmax (0, track), 0 }, slot }))
        return;
    // round 192a2: its plugin still loads in its own process: a window that says so, and the plugin's once it is there
    if (engine.loadingPlugin ({ -1, track, slot }) != nullptr)
    {
        PluginLoadingWindows::open (engine, { -1, track, slot },
                                    [safe = juce::Component::SafePointer<EffectsPanel> (this),
                                     tag = engine.getSong().mixer[(std::size_t) track].effects[(std::size_t) slot].instance.id] {
            if (safe == nullptr || safe->slots() == nullptr)
                return;
            const auto& now = *safe->slots(); // (the insert shown; another one: its slot opens it)
            for (std::size_t i = 0; i < now.size(); ++i)
                if (now[i].instance.id == tag && now[i].kind == EffectKind::plugin)
                    return safe->openPluginWindow ((int) i);
        });
        return;
    }
    auto effect = engine.getEffect (track, slot);

    if (auto* plugin = dynamic_cast<PluginEffect*> (effect.get()))
    {
        // round 190ao: crashed inside a call (not called again: its window would call into it), or its separate process
        // died: "Reload" starts it again without reopening the project
        const AudioEngine::HostedSlot where { -1, track, slot };
        auto reopen = [safe = juce::Component::SafePointer<EffectsPanel> (this), where] {
            if (safe == nullptr || safe->track != where.track)
                return;
            if (safe->engine.hostedPluginDown (where))
                PluginWindows::reload (safe->engine, { where });
            if (! safe->engine.hostedPluginDown (where))
                safe->openPluginWindow (where.slot);
        };
        if (engine.hostedPluginDown (where))
        {
            PluginWindows::promptReload (engine, where, [safe = juce::Component::SafePointer<EffectsPanel> (this), where] {
                if (safe != nullptr && safe->track == where.track)
                    safe->openPluginWindow (where.slot);
            });
            return;
        }
        const auto& s = engine.getSong().mixer[(std::size_t) track].effects[(std::size_t) slot];
        PluginWindows::WrapperContext context { &engine, [t = track, slot] (Song& song) -> PluginRef* {
                                                    if (t >= (int) song.mixer.size() || slot >= (int) song.mixer[(std::size_t) t].effects.size())
                                                        return nullptr;
                                                    return &song.mixer[(std::size_t) t].effects[(std::size_t) slot].plugin;
                                                }, false, track, slot, {}, {} };
        context.reload = reopen;
        context.down = [weak = std::weak_ptr<Effect> (effect)] {
            const auto held = weak.lock();
            auto* p = dynamic_cast<PluginEffect*> (held.get());
            return p != nullptr && p->hasCrashed();
        };
        PluginWindows::open (effect, plugin->getInstance(), quickpick::slotName (engine, s), std::move (context)); // (its Plugin database name, round 165c)
        return;
    }

    // round 190qx: a notice, not a box to click away (the plugin's name in it)
    {
        const auto& song = engine.getSong();
        juce::String name;
        if (juce::isPositiveAndBelow (track, (int) song.mixer.size()) && juce::isPositiveAndBelow (slot, (int) song.mixer[(std::size_t) track].effects.size()))
            name = quickpick::slotName (engine, song.mixer[(std::size_t) track].effects[(std::size_t) slot]);
        ui::pluginNotLoaded (name);
    }
}

void EffectsPanel::showAddMenu (int row)
{
    juce::PopupMenu menu;

    // the effect lands in the clicked empty slot (FL's slot places, round 170b); returns its index, -1 = not added
    auto place = [this, row] (EffectSlot fx) { return placeEffectAtRow (row, std::move (fx)); };
    // round 191u (round 2, item b1; extra menus.lynxCategory): LYNX's own effects first, in a "LYNX SHARE" group
    quickpick::addLynxGroup (menu, engine, std::function<void (EffectSlot)> ([this, place] (EffectSlot fx) {
                                 const auto at = place (std::move (fx));
                                 if (at >= 0 && (*slots())[(std::size_t) at].kind == EffectKind::plugin)
                                     openPluginWindow (at);
                             }));

    // FL's renamed plugins first (issue #11): "1_EQ" renamed in the Browser's Plugin database is added by typing 1
    auto addFx = [this, place] (EffectSlot fx) {
        const auto at = place (std::move (fx));
        if (at >= 0 && (*slots())[(std::size_t) at].kind == EffectKind::plugin)
            openPluginWindow (at);
    };
    auto picks = quickpick::renamedEffects (engine, addFx);
    quickpick::addPicks (menu, picks);
    // round 190qi (LYNX-own, Studio One's "Recent"): the effects picked last, newest first, above FL's categories
    quickpick::addRecentItems (menu, engine, std::function<void (EffectSlot)> (addFx));
    // rounds 166f / 170b (Busy Works: "random order"): every effect under its category heading, A-Z, as FL's slot menu
    // (LYNX SHARE first, then FL's Plugin database categories, the user's own folders among them)
    quickpick::addFolderGroups (menu, engine, std::function<void (EffectSlot)> (addFx));

    // LYNX equivalents of well-known third-party effects, with the same default preset a substitute gets
    juce::PopupMenu equivalents;
    for (const auto& entry : pluginSubstitutes())
        if (! entry.instrument)
            equivalents.addItem (lynx::utf8text::toJuce (entry.product) + juce::String::fromUTF8 (" \xe2\x86\x92 ") + lynx::utf8text::toJuce (effectInfo (entry.effect).name),
                                 [place, entry] { place (makeSubstituteSlot (entry)); });
    if (equivalents.getNumItems() > 0)
        menu.addSubMenu (tr ("LYNX SHARE equivalents"), equivalents);

    juce::PopupMenu plugins;
    addPluginItems (plugins, engine, false, [this, place] (PluginRef ref) {
        EffectSlot slot;
        slot.kind = EffectKind::plugin;
        slot.plugin = ref;
        if (const auto at = place (std::move (slot)); at >= 0)
            openPluginWindow (at);
    }, this);
    menu.addSeparator();
    menu.addSubMenu (tr ("Plugin (VST/VST3/CLAP)"), plugins);
    menu.addSeparator();
    menu.addItem (tr ("Audio editor (record this insert)..."), [this] { openAudioEditorForInsert (engine, track); });
    quickpick::addFolderViewItems (menu, engine); // FL: Categories / Simple / Tree at the bottom

    if (addMenuForSnapshot != nullptr) // (round 191u: the checks read the menu as built, nothing opens)
    {
        *addMenuForSnapshot = menu;
        return;
    }
    quickpick::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (menuOwner()).withMousePosition(), std::move (picks));
}

int EffectsPanel::addEffectToFreeSlot (EffectSlot fx)
{
    for (int row = 0; row < rowCount(); ++row)
        if (effectIn (row) < 0)
        {
            const auto plugin = fx.kind == EffectKind::plugin;
            const auto at = placeEffectAtRow (row, std::move (fx));
            if (at >= 0 && plugin)
                openPluginWindow (at);
            return at;
        }
    return -1;
}

int EffectsPanel::placeEffectAtRow (int row, EffectSlot fx)
{
    // round 190oq (issue #243): an ARA plugin put on an insert that audio clip channels go to edits their clips (REAPER,
    // Logic, Studio One); the slot menu switches it off
    const auto araOn = fx.kind == EffectKind::plugin && ! fx.ara && aramenu::araByDefault (engine, track, fx.plugin);
    fx.ara = fx.ara || araOn;
    int at = -1;
    const auto kept = engine.editSongOrCancel ([t = track, row, &fx, &at] (Song& song) {
        if (t < 0 || t >= (int) song.mixer.size() || (int) song.mixer[(std::size_t) t].effects.size() >= maxEffectSlots)
            return;
        at = mixerops::insertEffectAtRow (song, t, fx, row);
        if (at < 0)
        {
            song.mixer[(std::size_t) t].effects.push_back (std::move (fx));
            at = (int) song.mixer[(std::size_t) t].effects.size() - 1;
        }
        mixerops::linkAddedSidechain (song, t, at); // round 170h: the sole sidechain sender feeds a new compressor
    });
    if (! kept)
        return cancelledAdd;
    if (at < 0)
        return at;
    if (araOn)
        aramenu::hintSlotAra (engine, track, at, true);
    selectedSlot = at;
    if ((*slots())[(std::size_t) at].kind != EffectKind::plugin) // (plugins: their own window, below)
        openEditor (at); // FL opens the effect's window when it is loaded (round 170h, fl-09)
    repaint();
    return at;
}

std::unique_ptr<juce::Component> EffectsPanel::makeSlotSearch (int row, bool replace)
{
    QuickAddTargets targets;
    targets.effectsOnly = true;
    targets.effectsFirst = true;
    targets.effectsTitle = tr ("Effects: into slot {0}", { juce::String (row + 1) });
    if (const auto filled = replace ? effectIn (row) : -1; filled >= 0) // (issue #572: which effect goes)
    {
        targets.replaces = true;
        targets.effectsTitle = tr ("Effects: replace {0} in slot {1}", { quickpick::slotName (engine, (*slots())[(std::size_t) filled]), juce::String (row + 1) });
    }
    targets.addInstrument = [] (ChannelDef) {};
    targets.addEffect = [safe = juce::Component::SafePointer<EffectsPanel> (this), row, replace, t = track] (EffectSlot fx) {
        if (safe == nullptr || safe->track != t)
            return;
        if (const auto filled = replace ? safe->effectIn (row) : -1; filled >= 0) // (issue #572: as the slot menu's Replace)
        {
            safe->replaceSlot (filled, std::move (fx));
            return;
        }
        if (const auto at = safe->placeEffectAtRow (row, std::move (fx)); at >= 0 && (*safe->slots())[(std::size_t) at].kind == EffectKind::plugin)
            safe->openPluginWindow (at);
    };
    return makeQuickAddPalette (engine, std::move (targets));
}

void EffectsPanel::showSlotSearch (int row, bool replace)
{
    disarmSecondClick();
    if (row < 0 || row >= rowCount() || (effectIn (row) >= 0) != replace)
        return; // (the slot was filled, or emptied, meanwhile)
    openToolWindow (makeSlotSearch (row, replace), tr ("Find an effect"), "slotsearch");
}

// FL's slot "Plugin name" box (TNameEditForm 251 x 51 at the slot's top, from 34 px left of the slot row to the panel's right;
// live check round 190tc): prefilled with the name the slot shows, selected; Enter or ✓ names the slot, Esc / ✕ cancel. An
// empty name, or the plugin's own name, gives the slot its plugin's name back. One undo step.
void EffectsPanel::renameSlotInPlace (int slot)
{
    const auto* s = slots();
    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;
    auto fx = (*s)[(std::size_t) slot];
    const auto shown = quickpick::slotName (engine, fx);
    fx.title.clear();
    const auto own = quickpick::slotName (engine, fx);
    const auto row = rowOf (slot);
    const auto area = slotBounds (row);
    const auto topLeft = localPointToGlobal (juce::Point<int> (area.getX() - 34, area.getY()));
    // (rollup 0.1.33 step 26) the name arrives later, from the message loop (the box answers asynchronously): the panel may be
    // gone by then (the Mixer rebuilt, the window closed, another project); a SafePointer, not `this` (macOS CI: the answer of a
    // box whose panel was deleted wrote through a dangling engine and ended the app)
    ui::openInlineTypeIn (shown, tr ("Plugin name"), [self = juce::Component::SafePointer<EffectsPanel> (this), t = track, slot, own] (const juce::String& typed) {
        if (self == nullptr)
            return;
        const auto name = typed.trim();
        self->engine.editSong ([t, slot, title = (name.isEmpty() || name == own) ? std::string() : name.toStdString()] (Song& song) {
            if (t >= 0 && t < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) t].effects.size())
                song.mixer[(std::size_t) t].effects[(std::size_t) slot].title = title;
        });
        self->repaint();
    }, juce::jmax (202, area.getWidth() + 34), getTopLevelComponent(), topLeft);
}

// Replace (the slot's menu; issue #572, round 193b2: the search too): another effect in the slot, one undo step. The whole slot
// is the new effect's: its mix, switch and name are new; automation and links go by the slot, so they stay on it.
void EffectsPanel::replaceSlot (int slot, EffectSlot fx)
{
    if (! engine.editSongOrCancel ([t = track, slot, fx] (Song& song) {
        if (t < (int) song.mixer.size() && slot < (int) song.mixer[(std::size_t) t].effects.size())
            song.mixer[(std::size_t) t].effects[(std::size_t) slot] = fx;
    }))
        return; // (round 192a: the user did not want to wait: the slot keeps its plugin)
    if (slot < (int) slots()->size() && (*slots())[(std::size_t) slot].kind == EffectKind::plugin)
        openPluginWindow (slot);
}

void EffectsPanel::showSlotMenu (int slot)
{
    // the same categories as the empty slot's menu (rounds 166f / 170b)
    juce::PopupMenu replace;
    quickpick::addFolderGroups (replace, engine, std::function<void (EffectSlot)> ([this, slot] (EffectSlot fx) { replaceSlot (slot, std::move (fx)); }));
    quickpick::addFolderViewItems (replace, engine);

    // FL's FX slot ▸ menu (round 190mp, DF-77; capture 190mp A5, fl-mixer-slot-menu.png; hint "FX slot N options"): FL's
    // items in FL's order — Replace ▸, Delete... | Patcherize, Patcherize all | Presets | Spare state | Parameters | CPU |
    // Move up / down | View editor, Rename, color and icon... F2, Change color..., Random color, Change icon... | Scaling ▸,
    // Help. An item a mixer slot can't do in LYNX is greyed, never left out (as ui/WrapperMenu.h). LYNX's own items follow
    // under a line.
    const auto& fx = (*slots())[(std::size_t) slot];
    const auto isPlugin = fx.kind == EffectKind::plugin;
    auto* livePlugin = isPlugin ? dynamic_cast<PluginEffect*> (engine.getEffect (track, slot).get()) : nullptr;
    juce::PopupMenu menu;
    if (extendSlotMenu != nullptr) // (round 183a: the Device View's card adds Fold / Unfold first; the Mixer adds nothing)
        extendSlotMenu (menu, slot);
    menu.addSubMenu (tr ("Replace"), replace);
    menu.addItem (tr ("Delete...") + "\tDel", [this, slot] { askDeleteSlot (slot); });

    // FL's Patcherize / Patcherize all (round 165m): the effect (or the whole chain) into a new Patcher, same sound
    menu.addSeparator();
    menu.addItem (tr ("Patcherize"), patcherize::canPatcherizeSlot (engine.getSong(), track, slot), false, [this, slot] {
        engine.capturePluginStates(); // (the plugins' current settings go with them)
        int placed = -1;
        engine.editSong ([t = track, slot, &placed] (Song& song) { placed = patcherize::patcherizeSlots (song, t, slot, false); });
        if (placed >= 0)
            selectedSlot = placed;
        repaint();
    });
    menu.addItem (tr ("Patcherize all"), patcherize::slotsForAll (engine.getSong(), track).size() > 1, false, [this, slot] {
        engine.capturePluginStates();
        int placed = -1;
        engine.editSong ([t = track, slot, &placed] (Song& song) { placed = patcherize::patcherizeSlots (song, t, slot, true); });
        if (placed >= 0)
            selectedSlot = placed;
        repaint();
    });

    // Presets: FL's presets (Plugin presets\Effects\<plugin>) that map to this effect
    menu.addSectionHeader (tr ("Presets"));
    {
        juce::PopupMenu presets;
        const auto roots = findFlStudioRoots();
        const auto base = juce::File (lynx::utf8text::toJuce (roots.data)).getChildFile ("Patches/Plugin presets/Effects");

        for (const auto& plugin : flPluginsForEffect (fx.kind))
        {
            juce::PopupMenu sub;
            auto files = base.getChildFile (lynx::utf8text::toJuce (plugin)).findChildFiles (juce::File::findFiles, true, "*.fst");
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });

            for (const auto& f : files)
                sub.addItem (f.getFileNameWithoutExtension(), [this, slot, f] {
                    juce::MemoryBlock data;
                    if (! f.loadFileAsData (data))
                        return;
                    const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
                    if (auto loaded = effectFromFlPreset (std::vector<std::uint8_t> (bytes, bytes + data.getSize()), engine.getSong().bpm, natives::flDataReader (flStudioAccess())))
                        engine.editSong ([t = track, slot, loaded = *loaded] (Song& song) {
                            auto& target = song.mixer[(std::size_t) t].effects[(std::size_t) slot];
                            const auto enabled = target.enabled;
                            const auto mix = target.mix;
                            target = loaded;
                            target.enabled = enabled;
                            target.mix = mix;
                        });
                });

            if (sub.getNumItems() > 0)
                presets.addSubMenu (lynx::utf8text::toJuce (plugin), sub);
        }
        menu.addSubMenu (tr ("Presets"), presets, presets.getNumItems() > 0);
    }
    // round 190rz (Q1 part C, FL parity: FL's slot menu has them working): a hosted plugin's Browse presets / Save preset
    // as... as its window's wrapper menu does (ui/PluginWindow.cpp: the plugin's folder of user presets, in the Browser;
    // the "Save preset" name box). A built-in effect keeps them greyed here (its editor's preset bar has them).
    if (isPlugin && livePlugin != nullptr && locateInBrowserHandler())
        menu.addItem (tr ("Browse presets"), [folder = pluginpresetui::folderFor (livePlugin->getInstance().getName())] {
            folder.createDirectory();
            if (locateInBrowserHandler())
                locateInBrowserHandler() (folder);
        });
    else
        menu.addItem (tr ("Browse presets"), false, false, [] {});
    // issue #370 (round 190ua, FL 2026 live 12-02): FL's "Save preset as..." is also a drag source: dropped on a mixer strip
    // (or a slot of the Effects panel) it copies the effect there with its state (ui/SlotCopyDrag.h, core/SlotCopy.h). A
    // click saves a preset: a hosted plugin's (round 190rz) or a built-in effect's (its editor's preset bar, round 129).
    {
        const auto canSave = (isPlugin && livePlugin != nullptr) || (! isPlugin && fx.kind != EffectKind::patcher);
        menu.addItem (slotdrag::menuItem (tr ("Save preset as..."), canSave, [this, slot, isPlugin] {
            if (isPlugin)
                savePluginPresetAs (slot);
            else
                saveNativePresetAs (slot);
        }, slotdrag::payloadFor (engine, track, slot, slotcopy::Mode::flPreset)));
    }
    if (isPlugin)
    {
        // FL's "Add to plugin database (flag as favorite)": LYNX's favourites (the picker's stars), as the wrapper menu
        const auto id = fx.plugin.id;
        auto& host = engine.getPluginHost();
        menu.addItem (tr ("Add to plugin database (flag as favorite)"), ! id.empty(), host.favourites().count (id) > 0, [this, id] {
            auto& h = engine.getPluginHost();
            h.setFavourite (id, h.favourites().count (id) == 0);
        });
    }
    else
        menu.addItem (tr ("Add to plugin database (flag as favorite)"), false, false, [] {});
    menu.addItem (tr ("Display preset name in preset selector"), false, true, [] {});

    // Spare state (FL): LYNX's A/B copy of the settings (the same store as the A/B compare items below)
    const auto spareKey = std::make_pair (track, slot);
    const auto hasSpare = spare.count (spareKey) > 0 && spare[spareKey].kind == fx.kind;
    menu.addSectionHeader (tr ("Spare state"));
    menu.addItem (tr ("Store in spare state"), [this, spareKey, slot] { spare[spareKey] = (*slots())[(std::size_t) slot]; });
    menu.addItem (tr ("Flip with spare state"), hasSpare, false, [this, spareKey, slot] {
        const auto stored = spare[spareKey];
        spare[spareKey] = (*slots())[(std::size_t) slot];
        engine.editSong ([t = track, slot, stored] (Song& song) {
            auto& target = song.mixer[(std::size_t) t].effects[(std::size_t) slot];
            const auto enabled = target.enabled;
            target = stored;
            target.enabled = enabled;
        });
    });

    menu.addSectionHeader (tr ("Parameters"));
    {
        std::vector<AutomationTarget> targets;
        if (livePlugin != nullptr)
            targets = allPluginParameterTargets (livePlugin->getInstance(), { AutomationTargetKind::effectParam, track, slot, 0 });
        menu.addItem (tr ("Link all parameters..."), ! targets.empty(), false, [this, targets] { openRemoteControlSettings (engine, targets, false); });
    }
    // round 190rz: FL's Browse parameters, as the plugin window's (round 190oa): the Browser's Current project › Effects
    // entry of this slot, open on its parameters
    menu.addItem (tr ("Browse parameters"), wrappermenu::browseParametersHandler() != nullptr, false, [t = track, slot] {
        if (wrappermenu::browseParametersHandler())
            wrappermenu::browseParametersHandler() (true, t, slot);
    });
    const auto lastTweaked = automateLastTweakedItem (engine, { AutomationTargetKind::effectParam, track, slot, 0 });
    menu.addItem (lastTweaked.text, lastTweaked.action != nullptr, false, lastTweaked.action);

    // FL's slot menu "CPU" section (REA round 139): Allow threaded processing (plugins), Smart disable
    menu.addSectionHeader (tr ("CPU"));
    menu.addItem (tr ("Allow threaded processing"), isPlugin, isPlugin && fx.plugin.threaded, [this, slot] {
        engine.editSong ([t = track, slot] (Song& song) {
            if (t < (int) song.mixer.size() && slot < (int) song.mixer[(std::size_t) t].effects.size())
                song.mixer[(std::size_t) t].effects[(std::size_t) slot].plugin.threaded = ! song.mixer[(std::size_t) t].effects[(std::size_t) slot].plugin.threaded;
        });
    });
    // FL's per-plugin "Smart disable": skipped while its input and output are silent
    menu.addItem (tr ("Smart disable"), true, fx.smartDisable, [this, slot] {
        engine.editSong ([t = track, slot] (Song& song) {
            if (t < (int) song.mixer.size() && slot < (int) song.mixer[(std::size_t) t].effects.size())
                song.mixer[(std::size_t) t].effects[(std::size_t) slot].smartDisable = ! song.mixer[(std::size_t) t].effects[(std::size_t) slot].smartDisable;
        });
    });
    menu.addSeparator();
    // FL's Move up / Move down (REA FUN_01233de0 / FUN_01235190): one slot, into an empty one too, wrapping around
    auto move = [this, slot] (int delta) {
        int now = -1;
        engine.editSongStructural ([t = track, slot, delta, &now] (Song& song) { now = mixerops::moveEffectBy (song, t, slot, delta); });
        if (now >= 0)
            selectedSlot = now;
        repaint();
    };
    menu.addItem (tr ("Move up"), [move] { move (-1); });
    menu.addItem (tr ("Move down"), [move] { move (1); });
    menu.addSeparator();
    {
        // FL's "View editor": ticked while the effect's window shows (the slot name's click, round 170b)
        const auto shown = livePlugin != nullptr ? PluginWindows::isOpen (livePlugin->getInstance()) : ui::SlotGoneWatcher::isWindowOpen (engine, track, slot);
        menu.addItem (tr ("View editor"), true, shown, [this, slot] { toggleEditor (slot); });
    }
    menu.addItem (tr ("Rename, color and icon...") + mixerKey ("mixer.rename"), false, false, [] {});
    menu.addItem (tr ("Change color..."), false, false, [] {});
    menu.addItem (tr ("Random color"), false, false, [] {});
    menu.addItem (tr ("Change icon..."), false, false, [] {});
    menu.addSeparator();
    menu.addSubMenu (tr ("Scaling"), juce::PopupMenu(), false);
    // round 190rz: FL's Help opens the plugin's manual page: a built-in effect's page of LYNX's wiki (as a channel window's
    // wrapper menu, round 190oa); a hosted plugin has none of LYNX's
    if (! isPlugin)
        menu.addItem (tr ("Help"), [url = pluginhelp::pageFor (effectInfo (fx.kind).name, false)] {
            lynx::openWebLink (lynx::utf8text::toJuce (url));
        });
    else
        menu.addItem (tr ("Help"), false, false, [] {});

    // LYNX's own items
    menu.addSeparator();
    // round 190ce: hot-swap from the Mixer too (the Device View's card has its own item and button)
    if (extendSlotMenu == nullptr && onHotSwapSlot != nullptr)
        menu.addItem (tr ("Hot-swap in the Browser"), [t = track, slot] {
            if (onHotSwapSlot != nullptr)
                onHotSwapSlot (t, slot);
        });
    // round 190zs (issue #524, LYNX extra): Delta listen, a monitoring switch (never saved or exported, core/DeltaListen.h)
    menu.addItem (tr ("Delta: hear only what this effect changes"), true, engine.slotDelta (track, slot), [this, slot] {
        engine.setSlotDelta (track, slot, ! engine.slotDelta (track, slot));
        repaint();
    });
    menu.addItem (tr ("Audio editor (record this insert)..."), [this] { openAudioEditorForInsert (engine, track); });
    // round 190oq (issue #243): an ARA plugin edits the audio clips routed to this mixer track
    aramenu::addSlotItems (menu, engine, track, slot);

    // side inputs: another track's output feeds the compressor's detector, or the vocoder's modulator/carrier. Round
    // 177b: every effect with a side input (plugins with a sidechain bus too) gets the picker, which makes the route
    const auto kind = fx.kind;
    auto sideMenu = [&] (const juce::String& title, bool second) {
        juce::PopupMenu side;
        pluginheader::addSidechainPicker (side, engine, track, slot, second);
        menu.addSubMenu (title, side);
    };
    if (kind == EffectKind::vocoder || kind == EffectKind::vocodex)
    {
        sideMenu (tr ("Modulator from"), false);
        sideMenu (tr ("Carrier from"), true);
    }
    else if (pluginheader::takesSidechain (engine, track, slot))
        sideMenu (tr ("Sidechain from"), false);
    if (kind == EffectKind::newtone || kind == EffectKind::newtime)
    {
        // the sample the plugin plays in slave mode (REA_rodada73): FL's edits are kept in the state but not reproduced
        const auto current = juce::File (lynx::utf8text::toJuce (fx.samplePath));
        juce::PopupMenu source;
        source.addItem (fx.samplePath.empty() ? tr ("No sample") : current.getFileName(), false, false, [] {});
        source.addItem (tr ("Choose a sample..."), [this, slot, current] {
            sampleChooser = lynx::ui::makeFileChooser (tr ("Source sample"), current.existsAsFile() ? current : juce::File(),
                                                                 lynx::sampleFileWildcard());
            lynx::ui::launchChooser (sampleChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                        [this, slot] (const juce::FileChooser& fc) {
                                            const auto file = fc.getResult();
                                            if (file == juce::File())
                                                return;
                                            engine.editSong ([t = track, slot, path = file.getFullPathName().toStdString()] (Song& s) {
                                                if (t < (int) s.mixer.size() && slot < (int) s.mixer[(std::size_t) t].effects.size())
                                                    s.mixer[(std::size_t) t].effects[(std::size_t) slot].samplePath = path;
                                            });
                                        });
        });
        source.addItem (tr ("Remove the sample"), ! fx.samplePath.empty(), false, [this, slot] {
            engine.editSong ([t = track, slot] (Song& s) {
                if (t < (int) s.mixer.size() && slot < (int) s.mixer[(std::size_t) t].effects.size())
                    s.mixer[(std::size_t) t].effects[(std::size_t) slot].samplePath.clear();
            });
        });
        menu.addSubMenu (tr ("Source sample"), source);
    }
    {
        // A/B compare: keep a copy of the settings, then swap between it and the current ones
        juce::PopupMenu ab;
        ab.addItem (tr ("Store the current settings as B"), [this, spareKey, slot] {
            spare[spareKey] = (*slots())[(std::size_t) slot];
        });
        ab.addItem (tr ("Swap with B"), hasSpare, false, [this, spareKey, slot] {
            const auto stored = spare[spareKey];
            spare[spareKey] = (*slots())[(std::size_t) slot];
            engine.editSong ([t = track, slot, stored] (Song& song) {
                auto& target = song.mixer[(std::size_t) t].effects[(std::size_t) slot];
                const auto enabled = target.enabled;
                target = stored;
                target.enabled = enabled;
            });
        });
        ab.addItem (tr ("Forget B"), hasSpare, false, [spareKey] { spare.erase (spareKey); });
        menu.addSubMenu (hasSpare ? tr ("A/B compare (B stored)") : tr ("A/B compare"), ab);
    }
    if (fx.isSubstitute()) // A/B of every substitute of the project at once (round 113)
        menu.addItem (tr ("Bypass all LYNX SHARE substitutes of this project"), true, engine.getSong().substitutesBypassed, [this] {
            engine.editSong ([] (Song& song) { song.substitutesBypassed = ! song.substitutesBypassed; });
            repaint();
        });
    if (isPlugin)
    {
        // round 190ao: only while the plugin is down (it crashed, or its separate process died)
        if (engine.hostedPluginDown ({ -1, track, slot }))
            menu.addItem (tr ("Reload crashed plugin"), [this, t = track, slot] { PluginWindows::reload (engine, { { -1, t, slot } }); });
        menu.addSubMenu (tr ("Processing"), pluginProcessingMenu (engine, fx.plugin, livePlugin != nullptr ? &livePlugin->getInstance() : nullptr,
                                                                [t = track, slot] (Song& song) -> PluginRef* {
                                                                    if (t >= (int) song.mixer.size() || slot >= (int) song.mixer[(std::size_t) t].effects.size())
                                                                        return nullptr;
                                                                    return &song.mixer[(std::size_t) t].effects[(std::size_t) slot].plugin;
                                                                }));
        if (livePlugin != nullptr)
            addPluginParameterItems (menu, engine, livePlugin->getInstance(), { AutomationTargetKind::effectParam, track, slot, 0 });
    }
    if (fx.kind == EffectKind::patcher) // its published parameters (round 171b)
        addPatcherParameterItems (menu, engine, fx.patcher, { AutomationTargetKind::effectParam, track, slot, 0 });

    // round 183c: Live's Group (Ctrl+G): the effect (or the whole chain) into a new Audio Effect Rack, same sound; the
    // automation of the moved effects' parameters drives the rack's macros
    menu.addSeparator();
    menu.addItem (tr ("Group into Audio Effect Rack"), patcherize::canPatcherizeSlot (engine.getSong(), track, slot), false, [this, slot] { groupIntoRack (slot, false); });
    menu.addItem (tr ("Group all into Audio Effect Rack"), patcherize::slotsForAll (engine.getSong(), track).size() > 1, false, [this, slot] { groupIntoRack (slot, true); });
    // Live's Ungroup: a one-chain Audio Effect Rack's devices back into the slots
    if (rack::isRack (fx))
    {
        const auto* r = rack::rackOf (fx.patcher);
        const auto canUngroup = r != nullptr && r->kind == RackDoc::Kind::audioEffect && r->chains.size() == 1;
        menu.addItem (tr ("Ungroup"), canUngroup, false, [this, slot] {
            engine.capturePluginStates();
            int placed = -1;
            engine.editSong ([t = track, slot, &placed] (Song& song) { placed = rack::ungroupSlot (song, t, slot); });
            if (placed >= 0)
                selectedSlot = placed;
            repaint();
        });
    }

    if (slotMenuForSnapshot != nullptr) // (the shot routes: the menu itself, nothing opens)
    {
        *slotMenuForSnapshot = menu;
        return;
    }
    // FL: with the slot's menu open, Delete removes the plugin (issue #11)
    quickpick::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (menuOwner()).withMousePosition(), {},
                         [safe = juce::Component::SafePointer<EffectsPanel> (this), slot] (const juce::KeyPress& key) {
                             if (! key.isKeyCode (juce::KeyPress::deleteKey) || safe == nullptr)
                                 return false;
                             juce::MessageManager::callAsync ([safe, slot] {
                                 if (safe != nullptr)
                                     safe->askDeleteSlot (slot);
                             });
                             return true;
                         });
}

// FL 2026's slot menu "Delete..." (and Del with the menu open) asks first: "Confirm | The selected plugin is about to be
// deleted." with Ok / Cancel and "Remember my choice" (checked live, round 190rx: shots/fl/fl-slot-delete-confirm.png);
// a remembered Ok skips it (Settings › General › Manage messages shows it again). LYNX deleted at once.
void EffectsPanel::askDeleteSlot (int slot)
{
    const auto* s = slots();
    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;
    if (! messages::shown ("DeletePlugin"))
    {
        deleteSlot (slot);
        return;
    }
    FlMessage box { tr ("Confirm"), tr ("The selected plugin is about to be deleted."), { tr ("OK"), tr ("Cancel") }, true };
    box.icon = juce::MessageBoxIconType::WarningIcon; // (FL's "!")
    showFlMessage (box,
                   [safe = juce::Component::SafePointer<EffectsPanel> (this), slot] (int button, bool remember) {
                       if (button != 1 || safe == nullptr)
                           return;
                       if (remember)
                           messages::setShown ("DeletePlugin", false);
                       safe->deleteSlot (slot);
                   });
}

// round 190rz: the slot menu's "Save preset as..." for a hosted plugin — the plugin window's own (PresetBar::saveAs in
// ui/PluginPresetMenu.cpp): a name, then <settings>/Presets/Plugins/<plugin>/<name>.lynxpreset
void EffectsPanel::saveNativePresetAs (int slot)
{
    // round 190ua: the built-in effect's "Save preset" box of its editor's preset bar (the same file, the same name);
    // the bar lives until the next one (its box calls back into it)
    static std::unique_ptr<pluginheader::PresetBar> bar;
    bar = std::make_unique<pluginheader::PresetBar> (engine, track, slot);
    bar->savePreset (*this);
}

void EffectsPanel::savePluginPresetAs (int slot)
{
    auto* effect = dynamic_cast<PluginEffect*> (engine.getEffect (track, slot).get());
    if (effect == nullptr)
        return;
    auto* window = new juce::AlertWindow (tr ("Save preset"), tr ("Name of the preset:"), juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", tr ("My preset"));
    window->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<EffectsPanel> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window, t = track, slot] (int result) {
        const auto name = window->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty() || safe == nullptr)
            return;
        // (looked up again: the slot may have changed while the box was open)
        auto* fx = dynamic_cast<PluginEffect*> (safe->engine.getEffect (t, slot).get());
        if (fx == nullptr)
            return;
        auto& plugin = fx->getInstance();
        const auto file = pluginpresetui::folderFor (plugin.getName()).getChildFile (juce::File::createLegalFileName (name) + pluginpresets::extension);
        juce::String error;
        if (! pluginpresetui::save (plugin, file, name, error))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save preset"), error);
    }), true);
}

void EffectsPanel::deleteSlot (int slot)
{
    const auto* s = slots();
    if (s == nullptr || slot < 0 || slot >= (int) s->size())
        return;
    engine.editSongStructural ([t = track, slot] (Song& song) { mixerops::removeEffectKeepRows (song, t, slot); }); // (FL: the slot stays empty)
    selectedSlot = juce::jmin (slot, (int) slots()->size() - 1);
    repaint();
}

void EffectsPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto* s = slots();

    if (s == nullptr)
        track = 0;
    else if (selectedSlot >= (int) s->size())
        selectedSlot = (int) s->size() - 1;

    refit(); // the clean mixer (round 163) changes the height the panel needs
    repaint();
}

// ---------------------------------------------------------------------------

namespace mixerinput
{
std::function<void()> openAudioSettings;

namespace
{
juce::String issueText (const AudioEngine::RecordingNotice& notice)
{
    using I = AudioEngine::InputIssue;
    switch (notice.issue)
    {
        case I::noDevice: return tr ("No audio device is open. Choose one in Settings > Audio.");
        case I::noInputDevice:
            return tr ("No audio input device was found. Connect a microphone or an audio interface, then choose it as the input device in Settings > Audio.");
        case I::noInputOpen: return tr ("No audio input is open, so nothing can be recorded. Choose an input device in Settings > Audio.");
        case I::armedWithoutInput:
            return tr ("Please select an audio input first: the armed insert has none. Click the input box above the insert's effect slots in the Mixer.");
        case I::insertWithoutInput: return tr ("Insert {0} is armed but has no audio input, so it records nothing.", { juce::String (notice.track) });
        case I::silentTake:
            return tr ("The recording is silent: the audio input sent nothing but silence. Check that the insert's input is the "
                       "channel your microphone or instrument is plugged into (the input box above its effect slots), that the "
                       "interface's input is not muted, and that LYNX SHARE may use the microphone (Windows: Settings > Privacy "
                       "> Microphone; macOS: System Settings > Privacy & Security > Microphone).");
        case I::failed: return tr ("The audio input could not be used: {0}", { notice.detail });
        case I::lowDisk:
            return tr ("The recordings drive is almost full: about {0} minute(s) of recording left. Free some space or choose another project folder.",
                       { notice.detail });
        case I::driveFull:
            return tr ("The recordings drive is full: no audio is being recorded. Free some space or choose another project folder.");
        case I::recordSafe:
            return tr ("Insert {0} is record safe, so it can't be armed. Click its input box and turn \"Record safe\" off first.",
                       { juce::String (notice.track) });
        case I::framesLost:
            return tr ("The disk could not keep up while recording: {0} sample(s) became silence (the timing of the take was kept). "
                       "Record to a faster drive or close other programs that use the disk.", { notice.detail });
        case I::none: break;
    }
    return {};
}

bool aboutTheDevice (AudioEngine::InputIssue issue)
{
    using I = AudioEngine::InputIssue;
    return issue == I::noDevice || issue == I::noInputDevice || issue == I::noInputOpen || issue == I::failed;
}
} // namespace

void explain (const AudioEngine::RecordingNotice& notice)
{
    if (notice.issue == AudioEngine::InputIssue::none)
        return;

    using I = AudioEngine::InputIssue;
    const auto aboutRecording = notice.issue == I::lowDisk || notice.issue == I::driveFull || notice.issue == I::recordSafe || notice.issue == I::framesLost || notice.issue == I::silentTake;
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (aboutRecording ? tr ("Recording") : tr ("Audio input needed"))
                       .withMessage (issueText (notice));

    if (aboutTheDevice (notice.issue) && openAudioSettings)
    {
        options = options.withButton (tr ("Audio settings...")).withButton (tr ("Close"));
        juce::AlertWindow::showAsync (options, [] (int result) {
            if (result == 1 && openAudioSettings)
                openAudioSettings();
        });
    }
    else
        juce::AlertWindow::showAsync (options.withButton (tr ("OK")), nullptr);
}

// Round 157 ([DATA] the 0.1.15 projects of a singer who found that "the effects do nothing" on her voice): her
// microphone was the input of both Insert 1 (with the effects) and the Master. The Master plays its input straight
// away, without any insert's effects, so the dry voice covered the processed one. When an input is chosen and the
// Master plays the same device channel as an insert, LYNX says so and offers to take it off the Master.
void warnDoubleMonitoring (AudioEngine& engine, int track)
{
    const auto& mixer = engine.getSong().mixer;
    if (mixer.empty() || track < 0 || track >= (int) mixer.size())
        return;
    auto channels = [] (const MixerTrack& t) {
        std::pair<int, int> r { t.inputChannel, t.inputChannel + (t.inputStereo ? 1 : 0) };
        return r;
    };
    auto overlaps = [&] (const MixerTrack& a, const MixerTrack& b) {
        if (a.inputChannel < 0 || b.inputChannel < 0)
            return false;
        const auto [a0, a1] = channels (a);
        const auto [b0, b1] = channels (b);
        return a0 <= b1 && b0 <= a1;
    };
    const auto& master = mixer[0];
    if (master.inputChannel < 0 || master.monitor == InputMonitor::off)
        return;
    int insert = -1;
    for (int t = 1; t < (int) mixer.size() && insert < 0; ++t)
        if ((track == 0 || t == track) && overlaps (master, mixer[(std::size_t) t]))
            insert = t;
    if (insert < 0)
        return;
    const auto name = lynx::utf8text::toJuce (mixer[(std::size_t) insert].name);
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (tr ("The same input plays twice"))
                       .withMessage (tr ("This audio input is the input of the Master and of {0}. The Master plays it straight away, without "
                                         "{0}'s effects, so you hear the dry sound on top of the processed one (the effects seem to do nothing).\n\n"
                                         "To hear it through {0}'s effects, take it off the Master.", { name.isNotEmpty() ? name : tr ("Insert {0}", { juce::String (insert) }) }))
                       .withButton (tr ("Take it off the Master"))
                       .withButton (tr ("Keep both"));
    juce::AlertWindow::showAsync (options, [&engine] (int result) {
        if (result == 1)
            engine.setInsertInput (0, -1, true);
    });
}

// FL's question when an external input is chosen on an insert that records more than it (core/LiveInput.h
// asksExternalInputOnly, issue #152): Yes = "External input only", so the take holds the input alone.
// Live check 190ew ISS152-1: only when the insert had no input before (`inputBefore`), in FL's message window with its
// "Remember my choice" box (a remembered Yes switches without asking; Settings › Manage messages shows it again).
void askExternalInputOnly (AudioEngine& engine, int track, int inputBefore)
{
    const auto& mixer = engine.getSong().mixer;
    if (track < 0 || track >= (int) mixer.size())
        return;
    const auto& mt = mixer[(std::size_t) track];
    if (! asksExternalInputOnly (track, inputBefore, mt.inputChannel, mt.recordSource))
        return;
    if (! messages::shown ("RecAutoSwitchExternalInput"))
    {
        engine.setInsertRecordSource (track, RecordSource::externalInput);
        return;
    }
    // (FL marks "External input only" in its accent colour: the |bars| of its own string)
    showFlMessage ({ tr ("External input"), tr ("You've selected an external input. Do you want to switch to |External input only| to avoid recording internal audio on this track?"),
                     { tr ("Yes"), tr ("No") }, true },
                   [&engine, track] (int button, bool remember) {
                       if (button != 1)
                           return;
                       if (remember)
                           messages::setShown ("RecAutoSwitchExternalInput", false);
                       engine.setInsertRecordSource (track, RecordSource::externalInput);
                   });
}

void showMenu (AudioEngine& engine, int track, juce::Component* target, std::function<void()> chosen)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size())
        return;

    // FL: "The input of a mixer track can't be changed while recording." (a take keeps the channels it started with;
    // issue #152)
    if (engine.isRecordingAudioTakes())
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (tr ("Warning"))
                                          .withMessage (tr ("The input of a mixer track can't be changed while recording."))
                                          .withButton (tr ("OK")),
                                      nullptr);
        return;
    }

    // the device input opens on demand (only then does Windows show the microphone as in use)
    if (! engine.hasAudioInput())
        if (const auto result = engine.openAudioInput(); result.issue != AudioEngine::InputIssue::none)
        {
            explain (result);
            return;
        }

    const auto& mt = engine.getSong().mixer[(std::size_t) track];
    const auto names = engine.getInputChannelNames();
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Audio input source"));
    menu.addItem (tr ("(none)"), true, mt.inputChannel < 0, [&engine, track] { engine.setInsertInput (track, -1, true); });

    const auto sources = inputSources (names);
    if (sources.empty())
        menu.addItem (tr ("The audio device has no open input channels"), false, false, nullptr);

    for (const auto& source : sources)
    {
        if (! source.stereo && source.channel == 0 && names.size() > 1)
            menu.addSeparator(); // pairs, then single channels
        const auto ticked = mt.inputChannel == source.channel && mt.inputStereo == source.stereo;
        menu.addItem (lynx::utf8text::toJuce (source.name) + (source.stereo ? "" : "  " + tr ("(mono)")), true, ticked,
                      [&engine, track, source, chosen, before = mt.inputChannel] {
                          engine.setInsertInput (track, source.channel, source.stereo);
                          warnDoubleMonitoring (engine, track);
                          askExternalInputOnly (engine, track, before);
                          if (chosen)
                              chosen();
                      });
    }

    if (track > 0) // FL's "Record" positions (round 168x, issue #41; FL's AudioRecorderRoutingMenu, in its order)
    {
        menu.addSectionHeader (tr ("Record"));
        const std::pair<RecordSource, const char*> points[] = { { RecordSource::externalInput, TR_NOOP ("External input only") },
                                                               { RecordSource::externalAndMixer, TR_NOOP ("External and mixer input") },
                                                               { RecordSource::postEffects, TR_NOOP ("Post effects") },
                                                               { RecordSource::postEq, TR_NOOP ("Post EQ") },
                                                               { RecordSource::postLevel, TR_NOOP ("Post level and panning") },
                                                               { RecordSource::postTrack, TR_NOOP ("Post track") } };
        for (const auto& [point, label] : points)
            menu.addItem (tr (label), true, mt.recordSource == point, [&engine, track, point = point] { engine.setInsertRecordSource (track, point); });
        // LYNX extra: the dry device input as a second take beside a processed one (DI + amp, for re-amping)
        menu.addItem (tr ("Also record the dry input as a second take (LYNX)"), mt.recordSource != RecordSource::externalInput,
                      mt.recordDryToo && mt.recordSource != RecordSource::externalInput,
                      [&engine, track, on = mt.recordDryToo] { engine.setInsertRecordDryToo (track, ! on); });
    }

    menu.addSectionHeader (tr ("Monitor external input"));
    const std::pair<InputMonitor, const char*> modes[] = { { InputMonitor::off, TR_NOOP ("Off") },
                                                          { InputMonitor::whenArmed, TR_NOOP ("When armed") },
                                                          { InputMonitor::automatic, TR_NOOP ("Auto (when armed, not while playing back)") },
                                                          { InputMonitor::on, TR_NOOP ("On") } };
    for (const auto& [mode, label] : modes)
    {
        // the Master has no record arm: its input plays unless monitoring is off
        if (track == 0 && (mode == InputMonitor::whenArmed || mode == InputMonitor::automatic))
            continue;
        const auto ticked = track == 0 ? (mode == InputMonitor::off) == (mt.monitor == InputMonitor::off) : mt.monitor == mode;
        menu.addItem (tr (label), true, ticked, [&engine, track, mode = mode] { engine.setInsertMonitor (track, mode); });
    }

    if (track > 0) // record safe (round 163): the insert can't be armed by accident
    {
        menu.addSeparator();
        menu.addItem (tr ("Record safe (arming locked)"), true, mt.recordSafe,
                      [&engine, track, safe = mt.recordSafe] { engine.setInsertRecordSafe (track, ! safe); });
    }

    menu.addSeparator();
    menu.addItem (tr ("Audio settings (input device)..."), openAudioSettings != nullptr, false, [] {
        if (openAudioSettings)
            openAudioSettings();
    });

    auto options = juce::PopupMenu::Options();
    if (target != nullptr)
        options = options.withTargetComponent (target).withMousePosition();
    menu.showMenuAsync (options);
}

juce::String armHint (const AudioEngine& engine, int track)
{
    auto text = tr ("Record arm: Rec + Play records this insert into a Playlist clip  [RMB] record to a file");
    if (track < 0 || track >= (int) engine.getSong().mixer.size()) // (round 190to: the Master too)
        return text;
    // FL's hint names the position: "Recording: Post EQ" (round 168x; changed in the input box's menu)
    static const char* const points[] { TR_NOOP ("External input only"), TR_NOOP ("External and mixer input"), TR_NOOP ("Post effects"),
                                        TR_NOOP ("Post EQ"), TR_NOOP ("Post level and panning"), TR_NOOP ("Post track") };
    const auto& mt = engine.getSong().mixer[(std::size_t) track];
    text = tr ("Recording: {0}", { tr (points[juce::jlimit (0, 5, (int) mt.recordSource)]) })
           + (mt.recordDryToo && mt.recordSource != RecordSource::externalInput ? " + " + tr ("dry input") : juce::String()) + "  " + text;
    if (mt.recordTo.empty())
        return text;
    const auto file = juce::File (lynx::utf8text::toJuce (engine.getSong().mixer[(std::size_t) track].recordTo));
    return tr ("Record to: {0}", { file.getFileName() }) + "  " + text;
}

void chooseRecordTo (AudioEngine& engine, int track)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size()) // (round 190to: the Master too)
        return;
    if (engine.getSong().mixer[(std::size_t) track].recordSafe)
    {
        AudioEngine::RecordingNotice notice;
        notice.issue = AudioEngine::InputIssue::recordSafe;
        notice.track = track;
        explain (notice);
        return;
    }
    const auto insert = lynx::utf8text::toJuce (mixerops::insertDisplayName (engine.getSong(), track));
    const auto& current = engine.getSong().mixer[(std::size_t) track].recordTo;
    juce::File initial;
    if (! current.empty() && juce::File::isAbsolutePath (lynx::utf8text::toJuce (current)))
        initial = juce::File (lynx::utf8text::toJuce (current));
    else
    {
        // FL's default: Audio\Recorded, "<project title>_YYYY-MM-DD HH-MM-SS_<insert name>"
        auto folder = engine.getRecordingFolder();
        folder.createDirectory();
        const auto now = juce::Time::getCurrentTime();
        const auto name = juce::File::createLegalFileName (lynx::utf8text::toJuce (safety::recordingName (engine.getRecordingStem().toStdString(), now.getYear(), now.getMonth() + 1, now.getDayOfMonth(), now.getHours(),
                                   now.getMinutes(), now.getSeconds(), insert.toStdString())));
        initial = folder.getChildFile (name + ".wav");
    }
    static std::unique_ptr<juce::FileChooser> chooser;
    chooser = lynx::ui::makeFileChooser (tr ("Record {0} to", { insert }), initial, "*.wav");
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [&engine, track] (const juce::FileChooser& fc) {
                              auto file = fc.getResult();
                              if (file == juce::File() || track >= (int) engine.getSong().mixer.size())
                                  return;
                              if (! file.hasFileExtension (".wav"))
                                  file = file.withFileExtension (".wav");
                              engine.editSong ([track, path = file.getFullPathName().toStdString()] (Song& s) {
                                  if (track < (int) s.mixer.size())
                                      s.mixer[(std::size_t) track].recordTo = path;
                              });
                              if (! engine.isInsertArmed (track)) // FL arms it (and the insert gets selected)
                                  toggleArm (engine, track, nullptr);
                          });
}

void toggleArm (AudioEngine& engine, int track, juce::Component* /*target*/)
{
    if (track < 0 || track >= (int) engine.getSong().mixer.size())
        return;

    // FL 2026: arms at once, also without an input source (the recording start reports a missing input)
    switch (armClick (track, engine.isInsertArmed (track)))
    {
        case ArmClick::none: return;
        case ArmClick::disarm: engine.setInsertArmed (track, false); return;
        case ArmClick::arm:
            engine.setInsertArmed (track, true);
            if (const auto notice = engine.takeRecordingNotice(); notice.issue != AudioEngine::InputIssue::none)
                explain (notice);
            return;
    }
}
} // namespace mixerinput

// ---------------------------------------------------------------------------

MixerLayoutBox::MixerLayoutBox (MixerStrips& s)
    : strips (s)
{
    setTooltip (tr ("Mixer layout"));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::PopupMenu MixerLayoutBox::menu (MixerStrips& strips)
{
    juce::PopupMenu m;
    for (int i = 0; i < mixerlayout::layoutCount; ++i)
    {
        const auto l = (mixerlayout::Layout) i;
        m.addItem (tr (juce::String (std::string (mixerlayout::nameOf (l)))), true, MixerStrips::layout == l,
                   [&strips, l] { strips.setLayout (l); });
        if (mixerlayout::separatorAfter (l))
            m.addSeparator();
    }
    return m;
}

void MixerLayoutBox::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto hot = isMouseOverOrDragging();
    auto box = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    theme::fillRoundRect (g, box, radius::sm, hot ? colour::bg4 : colour::bg2);
    g.setColour (hot ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (box.reduced (0.5f), radius::sm, 1.0f);
    // round 170e: the strips icon names what the box is (it showed only "Wide")
    icons::draw (g, Icon::mixer, box.withWidth (24.0f).withSizeKeepingCentre (14.0f, 14.0f), hot ? colour::textPrimary : colour::textSecondary);
    g.setColour (colour::accent);
    g.setFont (font (type::small, true));
    g.drawFittedText (tr (juce::String (std::string (mixerlayout::nameOf (MixerStrips::layout)))), getLocalBounds().reduced (8, 0).withTrimmedLeft (18).withTrimmedRight (14),
                      juce::Justification::centredLeft, 1, 1.0f);
    icons::draw (g, Icon::chevronDown, box.removeFromRight (18.0f).withSizeKeepingCentre (12.0f, 12.0f), hot ? colour::textPrimary : colour::textSecondary);
}

void MixerLayoutBox::mouseDown (const juce::MouseEvent&)
{
    menu (strips).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

bool MixerStrips::canAddTrackAfterSelected() const
{
    const auto& song = engine.getSong();
    return selected > 0 && selected < (int) song.mixer.size() && ! mixerops::isCurrentTrack (song, selected) && mixerops::roomForInserts (song) > 0;
}

bool MixerStrips::addTrackAfterSelected()
{
    if (! canAddTrackAfterSelected())
        return false;
    const auto at = selected + 1;
    auto ok = false;
    engine.editSong ([at, &ok] (Song& s) { ok = mixerops::insertTrack (s, at); });
    if (! ok)
        return false;
    revealed.insert (at); // shown even while unused
    updateSize();
    selectTrack (at);
    return true;
}

void MixerStrips::showAddAfterSelectedMenu (juce::Component* target)
{
    // FL's AddMixerTracksMenu as this button opens it (round 190gw: AddMixerTracksMenuBeforePopup hides "Increase number of
    // tracks to..." here): Add one / Add multiple... / Add from state, each after the selected track
    juce::PopupMenu menu;
    const auto room = canAddTrackAfterSelected();
    const auto at = selected + 1;
    menu.addItem (tr ("Add one"), room, false, [this] { addTrackAfterSelected(); });
    menu.addItem (tr ("Add multiple..."), room, false, [this, at] { askInsertMultiple (at, true); });
    juce::PopupMenu fromState;
    for (const auto& f : mixerpresets::all())
        fromState.addItem (f.getFileNameWithoutExtension(), room, false, [this, at, f] {
            if (const auto added = mixerpresets::insertTrack (engine, at, f); added > 0)
            {
                revealed.insert (added);
                updateSize();
                selectTrack (added);
            }
        });
    menu.addSubMenu (tr ("Add from state"), fromState, room && fromState.getNumItems() > 0);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

MixerSwitchChips::MixerSwitchChips (AudioEngine& e, MixerStrips& s)
    : engine (e),
      strips (s)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<int> MixerSwitchChips::chipBounds (bool solo) const
{
    auto r = getLocalBounds().reduced (2, 4);
    const auto w = (r.getWidth() - 4) / 2;
    return solo ? r.removeFromLeft (w) : r.removeFromRight (w);
}

MixerSwitchChips::Look MixerSwitchChips::lookOf (bool solo) const
{
    const auto& song = engine.getSong();
    if (solo ? mixerops::anySolo (song) : mixerops::anyMute (song))
        return Look::lit;
    return mixerops::canRestore (song, solo ? MixerStrips::soloMemory : MixerStrips::muteMemory) ? Look::restore : Look::hidden;
}

void MixerSwitchChips::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto mouse = getMouseXYRelative();
    for (const auto solo : { true, false })
    {
        const auto look = lookOf (solo);
        if (look == Look::hidden)
            continue;
        const auto chip = chipBounds (solo).toFloat();
        const auto hot = isMouseOver() && chipBounds (solo).contains (mouse);
        if (look == Look::lit) // (S in the strips' solo colour; M in the meters' amber: something is silenced)
        {
            const auto fill = solo ? colour::accent : colour::meterMid;
            theme::fillRoundRect (g, chip, radius::sm, hot ? fill.brighter (0.2f) : fill);
            g.setColour (solo ? colour::onAccent : colour::bg0);
        }
        else // restore: outlined
        {
            theme::fillRoundRect (g, chip, radius::sm, hot ? colour::bg4 : colour::bg2);
            g.setColour (hot ? colour::textPrimary : colour::textSecondary);
            g.drawRoundedRectangle (chip.reduced (0.5f), radius::sm, 1.0f);
        }
        g.setFont (font (type::caption, true));
        textcache::drawText (g, solo ? "S" : "M", chip.toNearestInt(), juce::Justification::centred);
    }
}

juce::String MixerSwitchChips::getTooltip()
{
    const auto solo = getMouseXYRelative().x < getWidth() / 2;
    switch (lookOf (solo))
    {
        case Look::lit: return solo ? tr ("Un-solo all (click again to restore)") : tr ("Un-mute all (click again to restore)");
        case Look::restore: return solo ? tr ("Restore the solos") : tr ("Restore the mutes");
        case Look::hidden: break;
    }
    return {};
}

void MixerSwitchChips::mouseDown (const juce::MouseEvent& e)
{
    for (const auto solo : { true, false })
        if (chipBounds (solo).contains (e.getPosition()) && lookOf (solo) != Look::hidden)
        {
            if (solo)
                strips.unsoloAllOrRestore();
            else
                strips.unmuteAllOrRestore();
            repaint();
            return;
        }
}

MixerComponent::MixerComponent (AudioEngine& e)
    : engine (e),
      strips (e),
      effects (e)
{
    viewport.setViewedComponent (&strips, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    effectsView.setViewedComponent (&effects, false);
    effectsView.setScrollBarsShown (true, false);
    effectsView.setScrollBarThickness (10);
    addAndMakeVisible (effectsView);
    strips.onSelectionChanged = [this] (int track) {
        effects.setTrack (track);
        titleTools.addAfter.setEnabled (strips.canAddTrackAfterSelected()); // (round 190vt)
    };
    // round 190vt (QW-F12): FL's title bar "+" after the track inspector button, before the layout name (live check 190vp)
    titleTools.addAfter.setFlat (true);
    titleTools.addAfter.setTooltip (tr ("Add a new track after the selected track"));
    ui::setQuickTip (titleTools.addAfter, tr ("Add a new track after the selected track"));
    titleTools.addAfter.onClick = [this] {
        strips.addTrackAfterSelected();
        titleTools.addAfter.setEnabled (strips.canAddTrackAfterSelected());
    };
    titleTools.addAfter.onRightClick = [this] { strips.showAddAfterSelectedMenu (&titleTools.addAfter); };
    titleTools.addAfter.setEnabled (strips.canAddTrackAfterSelected());
    strips.onSlotCopied = [this] (int track, int index) { openSlotEditor (track, index); }; // (issue #370: FL opens the copy)
    strips.onEffectDropped = [this] (int track, EffectSlot fx) {
        strips.selectTrack (track);
        effects.setTrack (track);
        auto cancelled = false; // (round 192a)
        if (! addEffectToSelected (std::move (fx), &cancelled))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Plugin database"),
                                                    tr ("The selected insert has no free effect slot."));
        else if (! cancelled) // FL opens the dropped effect's window (round 171c: the Plugin picker's drag is FL's Browser drag)
            openSlotEditor (track, (int) engine.getSong().mixer[(std::size_t) track].effects.size() - 1);
    };
    strips.onInstrumentDropped = [this] (int track, ChannelDef c) {
        selectTrack (track);
        if (onInstrumentDropped != nullptr)
            onInstrumentDropped (track, std::move (c));
    };
    effects.onInstrumentDropped = strips.onInstrumentDropped;
    // round 190qh (D2-MX12): a slot LED acts on the same slot of every selected insert; (D2-MX1) the title bar's chips
    effects.selectedInserts = [this] { return strips.getSelection(); };
    strips.onSwitchesChanged = [safe = juce::Component::SafePointer<MixerSwitchChips> (&switchChips)] {
        if (safe != nullptr)
            safe->repaint();
    };
    if (MixerStrips::showCorrelation) // (a saved option: the tap sums while the bars show)
        engine.getMeters().correlationWanted.store (true, std::memory_order_relaxed);
}

bool MixerComponent::runAction (const std::string& id)
{
    if (id == "mixer.moveLeft" || id == "mixer.moveRight")
    {
        strips.moveSelected (id == "mixer.moveRight" ? 1 : -1);
        strips.showKeyRing(); // (round 190zg-b, C-mixer f869ab)
    }
    else if (id == "mixer.selectPrevious" || id == "mixer.selectNext") // #225 (round 190nq): FL's Left / Right
    {
        selectTrack (strips.neighbourOf (id == "mixer.selectNext" ? 1 : -1));
        strips.showKeyRing(); // (round 190zg-b, C-mixer f869ab)
    }
    else if (id == "mixer.linkChannels")
        strips.linkSelectedChannels (false);
    else if (id == "mixer.linkChannelsFrom")
        strips.linkSelectedChannels (true);
    else if (id == "mixer.selectLinkedChannels")
        strips.selectLinkedChannels();
    else if (id == "mixer.waveforms") // round 190lr (DF-60): FL's Alt+W
    {
        strips.setMeterWaveforms (! MixerStrips::meterWaveforms);
        if (mixeroptions::changed)
            mixeroptions::changed();
    }
    else if (id == "mixer.audioEditor")
        return strips.runMenuItem (tr ("Open audio editor"));
    else if (id == "mixer.audioEditorRecord")
        return strips.runMenuItem (tr ("Open audio editor and record"));
    else if (id == "mixer.saveTrackState") // (round 190rx: FL's Ctrl+Shift+S in the Mixer)
        return strips.runMenuItem (tr ("Save mixer track state as..."));
    else if (id == "mixer.rename") // FL's mixer menu keys (round 167k): the menu's own items
        return strips.runMenuItem (tr ("Rename, color and icon..."));
    else if (id == "mixer.changeIcon") // issue #220 (round 190ng): F3, the icon picker of the selected track(s)
        return strips.runMenuItem (tr ("Change icon..."));
    else if (id == "mixer.soloSelected")
        return strips.runMenuItem (tr ("Solo selected track(s)"));
    else if (id == "mixer.altSoloSelected")
        return strips.runMenuItem (tr ("Alt solo selected track(s)"));
    else if (id == "mixer.renderArmed")
        return strips.runMenuItem (tr ("Render armed tracks to wave file(s)..."));
    else if (id == "mixer.renderSelected")
        return strips.runMenuItem (tr ("Render selected tracks to wave file(s)..."));
    else if (id == "mixer.deleteTracks") // FL's Del: the selected mixer tracks, after its question (round 186c)
        strips.deleteSelectedTracks();
    else if (id == "mixer.deleteEffect") // FL: Delete on the selected effect slot (issue #11)
        effects.deleteSlot (effects.getSelectedSlot());
    else if (id == "mixer.unsoloAll") // round 190qh (D2-MX1)
        strips.unsoloAllOrRestore();
    else if (id == "mixer.unmuteAll")
        strips.unmuteAllOrRestore();
    else if (id == "mixer.inputMonitoring") // round 190qh (D2-MX8)
        strips.toggleInputMonitoring();
    else
        return false;

    return true;
}

bool MixerComponent::loadPresetOnSelection (const juce::File& file)
{
    return mixerpresets::loadOnTracks (engine, strips.getSelection(), file);
}

bool MixerComponent::addEffectToSelected (EffectSlot slot, bool* cancelled)
{
    const auto t = strips.getSelectedTrack();
    bool added = false;
    const auto kept = engine.editSongOrCancel ([t, &slot, &added] (Song& s) {
        if (s.mixer.empty())
            s.mixer = Song::defaultMixer (0);
        if (t < (int) s.mixer.size() && (int) s.mixer[(std::size_t) t].effects.size() < maxEffectSlots)
        {
            s.mixer[(std::size_t) t].effects.push_back (std::move (slot));
            added = true;
        }
    });
    if (cancelled != nullptr)
        *cancelled = ! kept;

    if (added && kept)
    {
        effects.setTrack (t);
        effects.selectSlot ((int) engine.getSong().mixer[(std::size_t) t].effects.size() - 1);
    }

    return added;
}

void MixerComponent::selectFirstTrackWithEffects()
{
    const auto& mixer = engine.getSong().mixer;

    for (int t = 0; t < (int) mixer.size(); ++t)
        if (! mixer[(std::size_t) t].effects.empty())
        {
            strips.selectTrack (t);
            return;
        }
}

// round 190zp-c (K-a11yKeyboard 8571de, extended): the selected slot's menu (the one a click on the slot opens) for the palette
void MixerComponent::moreContextMenusForPalette (std::vector<std::pair<juce::String, juce::PopupMenu>>& menus)
{
    const auto slot = effects.getSelectedSlot();
    if (slot >= 0)
        menus.emplace_back (tr ("Slot {0}", { juce::String (slot + 1) }), slotMenuForSnapshot (slot));
}

// round 190zp-c (C-mixer f869ab): the Mixer's view per project and per user (ui/ProjectViewState.h)
juce::var MixerComponent::viewState() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("selected", strips.getSelectedTrack());
    juce::Array<juce::var> sel;
    for (const auto t : strips.getSelection())
        sel.add (t);
    o->setProperty ("selection", sel);
    o->setProperty ("scrollX", viewport.getViewPositionX());
    o->setProperty ("scrollY", viewport.getViewPositionY());
    return juce::var (o);
}

bool MixerComponent::restoreViewState (const juce::var& state)
{
    if (state.getDynamicObject() == nullptr)
        return false;
    const auto tracks = (int) engine.getSong().mixer.size();
    const auto primary = (int) state["selected"];
    if (primary < 0 || primary >= tracks)
        return false;
    std::vector<int> sel;
    if (const auto* a = state["selection"].getArray())
        for (const auto& v : *a)
            if ((int) v >= 0 && (int) v < tracks)
                sel.push_back ((int) v);
    selectTrack (primary);
    if (sel.size() > 1)
        strips.setSelection (sel, primary);
    viewport.setViewPosition (juce::jmax (0, (int) state["scrollX"]), juce::jmax (0, (int) state["scrollY"]));
    return true;
}

void MixerComponent::rememberViewState (const juce::File& project)
{
    if (project != juce::File())
        projectviews::set (project, "mixer", viewState());
}

void MixerComponent::restoreViewState (const juce::File& project)
{
    if (project != juce::File())
        restoreViewState (projectviews::get (project, "mixer"));
}

void MixerComponent::selectTrack (int track)
{
    strips.selectTrack (track);

    // scroll the strip into view
    const auto t = strips.getSelectedTrack();
    const auto x = strips.stripLeft (t);
    const auto w = strips.widthOf (t);
    const auto view = viewport.getViewArea();

    if (x < view.getX() || x + w > view.getRight())
        viewport.setViewPosition (juce::jmax (0, x - view.getWidth() / 2), 0);
}

void MixerComponent::resized()
{
    auto area = getLocalBounds();
    effectsView.setBounds (inspectorLeft ? area.removeFromLeft (effectsWidth) : area.removeFromRight (effectsWidth));
    effects.fitToView (effectsView.getWidth(), effectsView.getHeight(), effectsView.getScrollBarThickness());
    viewport.setBounds (area);
    strips.setVisibleHeight (area.getHeight() - viewport.getScrollBarThickness());
}
#include "ui/MixerAccessibility190zg.inc" // round 190zg-b (K-a11yScreenReader d5a8e4, C-mixer f869ab)
#include "ui/MixerSlotsAccessibility190zp.inc" // round 190zp-c (K-a11yScreenReader d5a8e4)
} // namespace lynx
