#include "ui/ImageReadback.h" // round 190wv
#include "engine/SafeText.h"
#include "ui/MenuCustomUi.h" // round 190tr (#300)
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "core/SelectionRename.h"
#include "engine/SafeWrite.h"
#include "core/FlSettings.h"
#include <unordered_map>
#include "ui/Motion.h"
#include "ui/ReusedPaths.h" // round 190vf (QUEUE-0.1.34 #16)
#include "core/RackLayout.h"
#include "core/StepPreview.h" // issue #536 (round 191k-B): a step turned on plays its channel
#include "core/RackFilter.h"
#include "ui/FlMods.h"
#include "ui/EditorTools.h"
#include "core/FruityDance.h"
#include "core/VideoPlayer.h"
#include "ui/ColourPicker.h"
#include "ui/FileChoosers.h"
#include "ui/TrackIcons.h"
#include "core/TrackIcons.h"
#include "ui/PatcherEditor.h"
#include "ui/UiTrace.h"
#include "ui/TextCache.h"
#include "ui/ChannelRackComponent.h"

#include <limits>
#include "ui/Notices.h" // round 190qx
#include "core/NoteRepeat.h"
#include "ui/PaintAB.h"
#include "ui/ImageCaches.h"
#include "ui/PluginOffTag.h"
#include "ui/ShotShowing.h" // (round 190y7: hiddenBehindOpaque)
#include "ui/SpeechDialog.h"
#include "core/Patcherize.h"
#include "ui/QuickPick.h"
#include "core/ControlSurface.h"
#include "core/VoltageController.h"

#include "core/MixerOps.h"
#include "core/PlaylistOps.h"

#include "ui/AutomationUi.h"
#include "core/NoteNames.h"
#include "core/NoteTools.h"
#include "core/NoteEdit.h"
#include "core/FlSynths.h"
#include "core/MidiControls.h"
#include "ui/ToolWindow.h"
#include "ui/DialogFrame.h"
#include "ui/LoopStarterWindow.h"
#include "core/Rack.h"
#include "core/Slicer.h"
#include "ui/ChannelSettings.h"

#include "engine/Text.h"
#include "engine/ProjectFile.h"
#include "platform/OsClipboardFiles.h" // (issue #366, round 190tp)
#include "platform/Paths.h"
#include "ui/Dialogs.h"
#include "ui/HintBar.h"
#include "ui/ExportDialog.h"
#include "core/StandIns.h"
#include "ui/I18n.h"
#include "ui/SamplerImportUi.h"
#include "ui/LiveRemoteUi.h"
#include "ui/BrowserComponent.h"
#include "ui/WorkflowExtras.h"
#include "engine/MidiFileIo.h"

#include "ui/PluginWindow.h"
#include "ui/Theme.h"
#include "ui/AudioEditor.h"
#include "ui/AutoSamplerDialog.h"
#include "core/RackOps.h"
#include "core/Layer.h" // round 190vt (QW-F5)
#include "core/TransportEdit.h"
#include "core/ChannelBurn.h"
#include "core/ChannelLoops.h"
#include "core/RowGrid.h" // issue #451 (round 190y6)
#include "core/SoundFont.h"
#include "core/Vfx.h"
#include "core/CrossPaste.h"   // issue #232 stage 2 (round 190nz)
#include "core/LayoutStyle.h"
#include "core/TrackStates.h" // round 190op (P4)
#include "ui/WindowClipboard.h"
#include "ui/SoundFontEditor.h"
#include "ui/AnalyseSample.h" // round 190vj
#include "ui/SlicePreview.h" // round 190zk-C
#include "ui/SmartJob.h"      // round 190wr (audit W2 X3)

namespace lynx
{
namespace
{
void sliceChannelToDrumRack (AudioEngine& engine, int channel); // (round 190ec, below)

// round 190yo: an FL import's FLEX channel still playing the synth preset the import chose in its place
bool playsFlexStandIn (const ChannelDef& c) noexcept { return c.instrument == InstrumentKind::synth && c.flOrigin.plugin == "FLEX"; }

// English name (used for new channel names stored in the song)
juce::String instrumentName (InstrumentKind k)
{
    switch (k)
    {
        case InstrumentKind::kick: return "Kick";
        case InstrumentKind::snare: return "Snare";
        case InstrumentKind::hat: return "Hat";
        case InstrumentKind::clap: return "Clap";
        case InstrumentKind::synth: return "Synth";
        case InstrumentKind::sampler: return "Sampler";
        case InstrumentKind::audioClip: return "Audio clip";
        case InstrumentKind::plugin: return "Plugin";
        case InstrumentKind::controller: return "Controller";
        case InstrumentKind::sakura: return "Sakura";
        case InstrumentKind::drumpad: return "Drumpad";
        case InstrumentKind::boobass: return "BooBass";
        case InstrumentKind::drumsynth: return "DrumSynth Live";
        case InstrumentKind::harmless: return "Harmless";
        case InstrumentKind::sytrus: return "Sytrus";
        case InstrumentKind::harmor: return "Harmor";
        case InstrumentKind::gms: return "GMS";
        case InstrumentKind::morphine: return "Morphine";
        case InstrumentKind::ogun: return "Ogun";
        case InstrumentKind::minisynth: return "MiniSynth";
        case InstrumentKind::dx10: return "Fruity DX10";
        case InstrumentKind::kepler: return "Kepler";
        case InstrumentKind::keplerExo: return "Kepler Exo";
        case InstrumentKind::poizone: return "PoiZone";
        case InstrumentKind::fruitkick: return "Fruit Kick";
        case InstrumentKind::bassdrum: return "BassDrum";
        case InstrumentKind::toxic: return "Toxic Biohazard";
        case InstrumentKind::threeosc: return "3x Osc";
        case InstrumentKind::autogun: return "Autogun";
        case InstrumentKind::transistorbass: return "Transistor Bass";
        case InstrumentKind::simsynth: return "SimSynth";
        case InstrumentKind::wasp: return "Wasp";
        case InstrumentKind::plucked: return "Plucked!";
        case InstrumentKind::beepmap: return "BeepMap";
        case InstrumentKind::sawer: return "Sawer";
        case InstrumentKind::flkeys: return "FL Keys";
        case InstrumentKind::granulizer: return "Fruity Granulizer";
        case InstrumentKind::drumaxx: return "Drumaxx";
        case InstrumentKind::slayer: return "FL Slayer";
        case InstrumentKind::fruitydance: return "Fruity Dance";
        case InstrumentKind::directwave: return "DirectWave";
        case InstrumentKind::midiOut: return "MIDI Out";
        case InstrumentKind::patcher: return "Patcher";
        case InstrumentKind::soundfont: return "LYNX Soundfont";
        case InstrumentKind::layer: return "Layer";
        case InstrumentKind::dashboard: return "Dashboard";
        case InstrumentKind::voltage: return "Voltage Controller";
        case InstrumentKind::vfx: return "VFX";
        case InstrumentKind::videoplayer: return "Fruity Video Player";
        case InstrumentKind::wavetraveller: return "Wave Traveller";
        case InstrumentKind::fruityslicer: return "Fruity Slicer";
        case InstrumentKind::slicex: return "Slicex";
        case InstrumentKind::fpc: return "FPC";
        case InstrumentKind::pocketSuperSaw: return "Pocket SuperSaw";
        case InstrumentKind::tetra: return "Tetra";
        case InstrumentKind::helix: return "Helix";
        case InstrumentKind::braid: return "Braid";
        case InstrumentKind::lynxModel: return "LYNX Model";
    }
    return "?";
}

// name shown in menus (translated)
juce::String instrumentLabel (InstrumentKind k)
{
    switch (k)
    {
        case InstrumentKind::kick: return tr ("Kick");
        case InstrumentKind::snare: return tr ("Snare");
        case InstrumentKind::hat: return tr ("Hat");
        case InstrumentKind::clap: return tr ("Clap");
        case InstrumentKind::synth: return tr ("Synth");
        case InstrumentKind::sampler: return tr ("Sampler");
        case InstrumentKind::audioClip: return tr ("Audio clip");
        case InstrumentKind::controller: return tr ("Envelope Controller");
        case InstrumentKind::midiOut: return tr ("MIDI Out");
        case InstrumentKind::layer: return tr ("Layer");
        case InstrumentKind::dashboard: return "Dashboard";
        case InstrumentKind::voltage: return "Voltage Controller";
        default: return instrumentName (k);
    }
}

void setStep (Pattern& p, int channel, int step, bool on, bool muteRemoved = false, int unit = ticksPerStep)
{
    if (p.hasStep (channel, step, unit) != on)
        p.toggleStep (channel, step, muteRemoved, unit);
}

juce::String channelName (const Song& song, int row)
{
    return row >= 0 && row < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) row].name) : juce::String();
}
} // namespace

bool ChannelRackComponent::keepEditorsOpen = false;
bool ChannelRackComponent::selectFirstChannelWithNotes = false;
bool ChannelRackComponent::autoSelectLinked = true;
bool ChannelRackComponent::muteRemovedSteps = false;
bool ChannelRackComponent::nameAlignLeft = false;

ChannelRackComponent::ChannelRackComponent (AudioEngine& e)
    : engine (e)
{
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    // paints every pixel (paint() starts with an opaque fillAll): the panel behind it is no longer filled under it on every
    // frame (round 190ms, perf: the window frame's fill under the rack was ~2.5 M instructions a whole frame on JUCE's
    // software renderer). Linux only: on Direct2D the frame's clip then becomes a rectangle list (a geometry layer), and
    // the rack's frame got 2-9 % slower (round 190ms, Windows --paintbench); macOS was not measured.
   #if JUCE_LINUX || JUCE_BSD
    setOpaque (true);
   #endif
    engine.addChangeListener (this);
    engine.getLevelsBroadcaster().addChangeListener (this);
    previews.setSender ([this] (int channel, int key, float velocity, bool on) { engine.sendLiveNote (channel, key, velocity, on); });
    updateSize();
    showingTimer = std::make_unique<ui::TimerWhileShowing> (*this, static_cast<juce::Timer&> (*this), 30); // (stopped while hidden; round 174f)
}

ChannelRackComponent::~ChannelRackComponent()
{
    previews.releaseAll();
    engine.getLevelsBroadcaster().removeChangeListener (this);
    engine.removeChangeListener (this);
}

void ChannelRackComponent::moved()
{
    // the viewport scrolled the rack sideways: the controls column follows the visible left edge
    const auto x = juce::jmax (0, -getX());

    if (x != stickyX)
    {
        stickyX = x;
        repaint();
        syncA11yRows(); // (round 190zg-b: only with a screen reader)
    }
}

void ChannelRackComponent::visibilityChanged()
{
    if (! isShowing())
        previews.releaseAll(); // hidden mid-gesture: nothing keeps sounding
}

int ChannelRackComponent::numSteps() const
{
    const auto& song = engine.getSong();

    if (song.patterns.empty())
        return 16;

    const auto& p = song.activePattern();
    const auto steps = (int) (p.effectiveLength (song.meter()) / ticksPerStep);
    // issue #279 (round 190qr): FL shows the pattern's own steps, one bar of the time signature when it is empty (3/4:
    // 12, 7/8: 14; FL 2026 shots 279-fl-rack-*.png); LYNX showed at least 16
    return juce::jlimit (1, 512, steps);
}

int ChannelRackComponent::stepGroup() const
{
    return juce::jmax (1, 16 / meterUnit (engine.getSong().beatUnit));
}

juce::Colour ChannelRackComponent::stepOffAt (int step) const
{
    return theme::stepOff (step, stepGroup());
}

PreviewSpan ChannelRackComponent::previewSpan() const
{
    auto visible = 0;
    if (const auto* holder = getParentComponent())
        visible = holder->getWidth() - gridLeft() - 8 - sideColumnsWidth();
    // (at least 8 steps wide: a rack squeezed narrower than that scrolls its miniatures too)
    return notePreviewSpan (numSteps() * stepWidth, juce::jmax (visible, 8 * stepWidth), stickyX, completePreview.load (std::memory_order_relaxed));
}

int ChannelRackComponent::shownSteps() const
{
    return juce::jmin (512, numSteps() + ghostSteps);
}

bool ChannelRackComponent::isShown (int row) const
{
    return rackfilter::shows (engine.getSong(), row, filterGroup);
}

int ChannelRackComponent::visibleIndex (int row) const
{
    if (filterGroup == rackfilter::all)
        return row;

    int index = 0;
    for (int r = 0; r < row && r < (int) engine.getSong().channels.size(); ++r)
        index += isShown (r) ? 1 : 0;
    return index + juce::jmax (0, row - (int) engine.getSong().channels.size());
}

int ChannelRackComponent::shownCount() const
{
    return visibleIndex ((int) engine.getSong().channels.size());
}

// round 190ld (DE-37): FL's Page Up / Page Down step the filter groups in the menu's order (All, Unsorted, Audio clips,
// then the project's groups), wrapping round
void ChannelRackComponent::stepFilterGroup (int direction)
{
    const auto& song = engine.getSong();
    std::vector<int> order { rackfilter::all, rackfilter::unsorted, rackfilter::audioClips };
    for (int g = 0; g < (int) song.channelGroups.size(); ++g)
        if (! rackfilter::isBuiltinName (song.channelGroups[(std::size_t) g]))
            order.push_back (g);
    const auto at = std::find (order.begin(), order.end(), filterGroup);
    const auto i = at == order.end() ? 0 : (int) (at - order.begin());
    const auto n = (int) order.size();
    setFilterGroup (order[(std::size_t) (((i + (direction < 0 ? -1 : 1)) % n + n) % n)]);
}

void ChannelRackComponent::setFilterGroup (int group)
{
    group = rackfilter::clamp (engine.getSong(), group);

    if (group == filterGroup)
        return;

    filterGroup = group;
    // round 190rz (FL 2026, checked live): switching to a group leaves the channels it hides unselected
    selectRows (engine.getSelectedChannels(), engine.getSelectedChannel());
    updateSize();
    repaint();

    if (onFilterChanged)
        onFilterChanged();
}

juce::String ChannelRackComponent::filterName() const
{
    const auto& groups = engine.getSong().channelGroups;
    if (filterGroup == rackfilter::audioClips)
        return tr ("Audio");
    if (filterGroup == rackfilter::unsorted)
        return tr ("Unsorted");
    return filterGroup >= 0 && filterGroup < (int) groups.size() ? lynx::utf8text::toJuce (rackfilter::shownName (groups[(std::size_t) filterGroup])) : tr ("All");
}

void ChannelRackComponent::showFilterMenu (juce::Component* target)
{
    const auto& song = engine.getSong();
    juce::PopupMenu menu;
    menu.addItem (tr ("All"), true, filterGroup == rackfilter::all, [this] { setFilterGroup (rackfilter::all); });
    // FL 2026's list (round 190oq, issue #246; REA_rodada190oq §3): "All", a line, then the groups A–Z — its built-in
    // "Audio" (the audio clip channels) and "Unsorted" (the channels in no group) among them, as LYNX's two views
    // (round 168t: offered for every project), then the project's own groups
    struct Entry
    {
        juce::String name;
        int filter;
    };
    std::vector<Entry> entries { { tr ("Audio"), rackfilter::audioClips }, { tr ("Unsorted"), rackfilter::unsorted } };
    for (int g = 0; g < (int) song.channelGroups.size(); ++g)
        if (! rackfilter::isBuiltinName (song.channelGroups[(std::size_t) g])) // (FL's own "Audio" / "Unsorted": the views above)
            entries.push_back ({ lynx::utf8text::toJuce (rackfilter::shownName (song.channelGroups[(std::size_t) g])), g });
    std::stable_sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    menu.addSeparator();
    for (const auto& e : entries)
        menu.addItem (e.name, true, filterGroup == e.filter, [this, f = e.filter] { setFilterGroup (f); });

    menu.addSeparator();
    menu.addItem (tr ("Group selected...") + menuKey ("rack.groupSelected", "Alt+G"), [this] { groupSelected(); });
    {
        juce::PopupMenu move;
        move.addItem (tr ("(no group)"), [this] { moveSelectedToGroup (-1); });
        for (int g = 0; g < (int) song.channelGroups.size(); ++g)
            move.addItem (lynx::utf8text::toJuce (song.channelGroups[(std::size_t) g]), [this, g] { moveSelectedToGroup (g); });
        menu.addSubMenu (tr ("Move selected channels to"), move, ! engine.getSelectedChannels().empty());
    }
    menu.addItem (tr ("Rename this group..."), filterGroup >= 0, false, [this] {
        const auto group = filterGroup;
        auto* window = new juce::AlertWindow (tr ("Filter group name"), {}, juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("name", filterName());
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this, group, window] (int result) {
                                     const auto name = window->getTextEditorContents ("name").trim().toStdString();
                                     if (result != 1 || name.empty())
                                         return;
                                     engine.editSong ([group, name] (Song& s) {
                                         if (group < (int) s.channelGroups.size())
                                             s.channelGroups[(std::size_t) group] = name;
                                     });
                                     if (onFilterChanged)
                                         onFilterChanged();
                                 }),
                                 true);
    });
    menu.addItem (tr ("Delete this group (keeps its channels)"), filterGroup >= 0, false, [this] {
        const auto group = filterGroup;
        setFilterGroup (-1);
        engine.editSong ([group] (Song& s) {
            if (group >= (int) s.channelGroups.size())
                return;
            s.channelGroups.erase (s.channelGroups.begin() + group);
            for (auto& c : s.channels)
                c.group = c.group == group ? -1 : c.group > group ? c.group - 1 : c.group;
        });
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target));
}

void ChannelRackComponent::moveSelectedToGroup (int group)
{
    engine.editSong ([group, rows = engine.getSelectedChannels()] (Song& s) {
        for (auto r : rows)
            if (r >= 0 && r < (int) s.channels.size())
                s.channels[(std::size_t) r].group = group >= 0 && group < (int) s.channelGroups.size() ? group : -1;
    });
    updateSize();
    repaint();
}

void ChannelRackComponent::transposeSelected()
{
    if (engine.getSelectedChannels().empty())
        return;
    showTransposeDialog ([safe = juce::Component::SafePointer<ChannelRackComponent> (this)] (int semitones) {
        if (safe != nullptr)
            safe->engine.editSong ([rows = safe->engine.getSelectedChannels(), semitones] (Song& s) {
                if (! rows.empty())
                    transposePatterns (s, { s.currentPattern }, rows, semitones);
            });
    });
}

void ChannelRackComponent::groupSelected()
{
    // FL: Alt+G asks for the "Filter group name"; the selected channels move into the new group, which is shown
    auto* window = new juce::AlertWindow (tr ("Filter group name"), {}, juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", tr ("Group {0}", { juce::String ((int) engine.getSong().channelGroups.size() + 1) }));
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result) {
                                 const auto name = window->getTextEditorContents ("name").trim().toStdString();
                                 if (result != 1 || name.empty())
                                     return;
                                 const auto group = (int) engine.getSong().channelGroups.size();
                                 engine.editSong ([name, rows = engine.getSelectedChannels()] (Song& s) {
                                     s.channelGroups.push_back (name);
                                     for (auto r : rows)
                                         if (r >= 0 && r < (int) s.channels.size())
                                             s.channels[(std::size_t) r].group = (int) s.channelGroups.size() - 1;
                                 });
                                 setFilterGroup (group);
                             }),
                             true);
}

void ChannelRackComponent::updateSize()
{
    refreshZipLayout(); // (round 190mk: zipped channels' strips)
    refreshAutomationRows(); // (round 190oo, PAT-7: the automation clip rows, after the strips they keep whole)
    const auto rows = shownCount() + 1; // +1 = "add channel" row
    // FL's ghost steps: when the rack is wider than the pattern, the free width shows faint steps after its end;
    // clicking one adds a step there and makes the pattern longer (issue #11)
    ghostSteps = 0;
    const auto loopColumn = sideColumnsWidth(); // (FL's advanced looping controls at the right; round 190y6: the step-length column)
    if (const auto* holder = getParentComponent())
        ghostSteps = juce::jmax (0, (holder->getWidth() - gridLeft() - 8 - loopColumn) / stepWidth - numSteps());
    setSize (gridLeft() + shownSteps() * stepWidth + 8 + loopColumn,
             (zipLayout.top.empty() ? rows * rowHeight : zipLayout.total) + (int) autoRows.size() * rowHeight + 8 + (graphRow() >= 0 ? laneHeight : 0));
    syncA11yRows(); // (round 190zg-b: only with a screen reader)
}

// --- FL's Channel button width (round 190mk, DE-39) ---------------------------------------------------------------------
void ChannelRackComponent::setButtonWidth (int percent)
{
    buttonWidthPercent = percent <= 0 ? 0 : juce::jlimit (minButtonPercent, maxButtonPercent, percent); // (190zg-b: the splitter's range)
    if (buttonWidthPercent > 0)
        nameWidth = widthForPercent (buttonWidthPercent);
    else // Size to fit: the longest name with the button's margins, between 100 % and 400 %
    {
        const auto font = theme::font (theme::type::body);
        float widest = 0.0f;
        for (const auto& c : engine.getSong().channels)
            widest = juce::jmax (widest, juce::GlyphArrangement::getStringWidth (font, lynx::utf8text::toJuce (c.name)));
        nameWidth = juce::jlimit (widthForPercent (100), widthForPercent (400), (int) std::ceil (widest) + 34);
    }
    updateSize();
    repaint();
}

// --- FL's zipped channels (round 190mk, DE-38; capture 190mf A4, core/RackZip.h) ----------------------------------------

void ChannelRackComponent::refreshZipLayout()
{
    const auto& channels = engine.getSong().channels;
    if (std::none_of (channels.begin(), channels.end(), [] (const ChannelDef& c) { return c.zipped; }))
    {
        zipLayout = {}; // (no zipped channel: FL's fixed rows, the code paths as before)
        return;
    }
    std::vector<bool> zipped, shown;
    zipped.reserve (channels.size());
    shown.reserve (channels.size());
    for (int r = 0; r < (int) channels.size(); ++r)
    {
        zipped.push_back (channels[(std::size_t) r].zipped);
        shown.push_back (isShown (r));
    }
    zipLayout = rackzip::layout (zipped, shown, rowHeight);
}

juce::Rectangle<int> ChannelRackComponent::zipBar (int row) const
{
    if (! isZipped (row))
        return {};
    const auto slot = zipLayout.slot[(std::size_t) row];
    const auto top = rowY (row), height = rowHeight / 2;
    return { stickyX + nameLeft() + slot * (nameWidth + rackzip::barGap), top + (height - rackzip::barHeight) / 2, nameWidth, rackzip::barHeight };
}

int ChannelRackComponent::zipBarAt (int row, int x) const
{
    if (! isZipped (row))
        return -1;
    return rackzip::barAt (zipLayout, zipLayout.first[(std::size_t) row], x, stickyX + nameLeft(), nameWidth);
}

bool ChannelRackComponent::zipStripForSnapshot (int row, juce::Rectangle<int>& strip) const
{
    if (! isZipped (row))
        return false;
    strip = { 0, rowY (row), getWidth(), rowHeight / 2 };
    return true;
}

void ChannelRackComponent::paintZipStrips (juce::Graphics& g)
{
    const auto& song = engine.getSong();
    const auto clip = g.getClipBounds();
    for (int row = 0; row < (int) song.channels.size(); ++row)
    {
        if (! isZipped (row) || ! isShown (row))
            continue;
        const auto bar = zipBar (row);
        if (! bar.intersects (clip.expanded (0, 1)))
            continue;
        const auto& c = song.channels[(std::size_t) row];
        // FL: the bar in the channel's colour, darker at the bottom (its channel buttons' colour when none is set)
        const auto top = c.colour != 0 ? c.colour : (std::uint32_t) theme::colour::bg5.getARGB();
        const auto r = bar.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (top), r.getX(), r.getY(), juce::Colour (rackzip::barBottom (top)), r.getX(), r.getBottom(), false));
        g.fillRect (r);
        if (hoverArea == Area::zipped && hoverRow == row)
        {
            g.setColour (theme::colour::textPrimary.withAlpha (0.6f));
            g.drawRect (r.expanded (1.0f), 1.0f);
        }
    }
}

void ChannelRackComponent::zipSelected()
{
    const auto rows = engine.getSelectedChannels();
    if (rows.empty())
        return;
    engine.editSong ([rows] (Song& s) {
        for (const auto r : rows)
            if (r >= 0 && r < (int) s.channels.size())
                s.channels[(std::size_t) r].zipped = true;
    });
    updateSize();
    repaint();
}

void ChannelRackComponent::unzipAll()
{
    const auto& channels = engine.getSong().channels;
    if (std::none_of (channels.begin(), channels.end(), [] (const ChannelDef& c) { return c.zipped; }))
        return;
    engine.editSong ([] (Song& s) {
        for (auto& c : s.channels)
            c.zipped = false;
    });
    updateSize();
    repaint();
}

void ChannelRackComponent::unzip (int row)
{
    if (row < 0 || row >= (int) engine.getSong().channels.size() || ! engine.getSong().channels[(std::size_t) row].zipped)
        return;
    engine.editSong ([row] (Song& s) { s.channels[(std::size_t) row].zipped = false; });
    updateSize();
    repaint();
}

int ChannelRackComponent::graphRow() const
{
    if (paintGraphRow != -2) // (round 190sz: inside paint())
        return paintGraphRow;
    const auto count = (int) engine.getSong().channels.size();
    const auto row = graphLanes && count > 0 ? juce::jlimit (0, count - 1, engine.getSelectedChannel()) : -1;
    return row >= 0 && isShown (row) && ! isZipped (row) ? row : -1;
}

int ChannelRackComponent::rowY (int row) const
{
    const auto base = baseRowY (row);
    if (autoBefore.empty() || row < 0) // (round 190oo: no automation clip rows, the rows as before)
        return base;
    return base + autoBefore[(std::size_t) juce::jmin (row, (int) autoBefore.size() - 1)] * rowHeight;
}

int ChannelRackComponent::baseRowY (int row) const
{
    const auto lane = graphRow();
    const auto offset = lane >= 0 && row > lane ? laneHeight : 0;
    if (const auto count = (int) zipLayout.top.size() - 1; count >= 0 && row >= 0) // (round 190mk: zipped strips)
        return (row <= count ? zipLayout.top[(std::size_t) row] : zipLayout.top[(std::size_t) count] + (row - count) * rowHeight) + offset;
    return 4 + visibleIndex (row) * rowHeight + offset;
}

int ChannelRackComponent::rowAtY (int y) const
{
    if (y < 4)
        return -1;

    // round 190oo (PAT-7): the automation clip rows above y move it up a row each; on one, the channel row under it
    // answers (the drags and drops that look for a channel; areaAt finds the automation row itself first)
    if (! autoRows.empty())
    {
        int above = 0;
        for (int i = 0; i < (int) autoRows.size(); ++i)
        {
            const auto top = automationRowTop (i);
            if (y >= top + rowHeight)
                ++above;
            else
            {
                if (y >= top)
                    return autoRows[(std::size_t) i].gap;
                break;
            }
        }
        y -= above * rowHeight;
    }

    if (const auto lane = graphRow(); lane >= 0)
    {
        const auto laneTop = baseRowY (lane) + rowHeight;
        if (y >= laneTop && y < laneTop + laneHeight)
            return lane;
        if (y >= laneTop + laneHeight)
            y -= laneHeight;
    }

    if (! zipLayout.top.empty()) // (round 190mk: zipped strips; a strip answers with its first row)
        return rackzip::rowAt (zipLayout, y, rowHeight);

    const auto index = (y - 4) / rowHeight;

    if (filterGroup == rackfilter::all)
        return index;

    // the index-th shown row (the "add channel" row after the last one)
    const auto count = (int) engine.getSong().channels.size();
    int seen = 0;
    for (int r = 0; r < count; ++r)
        if (isShown (r) && seen++ == index)
            return r;
    return count + (index - seen);
}

juce::Rectangle<int> ChannelRackComponent::laneBounds() const
{
    const auto lane = graphRow();
    return lane < 0 ? juce::Rectangle<int>() : juce::Rectangle<int> (0, rowY (lane) + rowHeight, getWidth(), laneHeight);
}

juce::Rectangle<int> ChannelRackComponent::rowBounds (int row) const
{
    return { 0, rowY (row), getWidth(), rowHeight };
}

juce::Rectangle<int> ChannelRackComponent::stepBounds (int row, int step) const
{
    // FL's step keycaps (round 190io, FM-11): 15 x 20 at an 18 px pitch (FL: 13 x 20 at 16; a bit wider for the mouse)
    return { gridLeft() + step * stepWidth + 1, rowY (row) + 5, stepWidth - 3, rowHeight - 10 };
}

// --- channel looping (FL 20.5+, round 165f-rack) ------------------------------------------------------

int ChannelRackComponent::loopStepsOf (int row) const
{
    const auto& song = engine.getSong();
    if (song.patterns.empty() || row < 0 || row >= (int) song.channels.size())
        return 0;
    const auto& p = song.activePattern();
    if (! p.loopOn)
        return 0;
    const auto length = p.effectiveLength (song.meter());
    const auto unit = rowgrid::stepTicks (song.channels[(std::size_t) row]); // (round 190y6: the row's own steps)
    const auto loop = channelloops::loopLength (p, row, channelloops::effectiveSetting (p, row, unit), length, song.meter(), unit);
    return loop > 0 && loop < length ? (int) (loop / unit) : 0;
}

// --- a row's own step length (issue #451, round 190y6; core/RowGrid.h) ---------------------------------------------------

int ChannelRackComponent::rowUnit (int row) const
{
    return rowgrid::stepTicks (engine.getSong(), row);
}

int ChannelRackComponent::rowStepAt (int row, int x) const
{
    const auto unit = rowUnit (row);
    const auto dx = (std::int64_t) (x - gridLeft());
    if (dx < 0)
        return -1;
    return unit == ticksPerStep ? (int) (dx / stepWidth) : (int) (dx * ticksPerStep / ((std::int64_t) stepWidth * unit));
}

int ChannelRackComponent::gridStepAt (int row, int x) const
{
    auto step = rowStepAt (row, x);
    if (const auto loop = loopStepsOf (row); loop > 0 && step >= loop && step < rowPatternSteps (row))
        step %= loop; // a loop repeat edits the step it repeats
    return step;
}

int ChannelRackComponent::rowPatternSteps (int row) const
{
    const auto unit = rowUnit (row);
    if (unit == ticksPerStep)
        return numSteps();
    const auto ticks = (std::int64_t) numSteps() * ticksPerStep;
    return (int) std::max<std::int64_t> (1, (ticks + unit - 1) / unit); // (a step that starts before the end plays)
}

int ChannelRackComponent::rowShownSteps (int row) const
{
    const auto unit = rowUnit (row);
    if (unit == ticksPerStep)
        return shownSteps();
    const auto ticks = (std::int64_t) shownSteps() * ticksPerStep;
    return (int) std::max<std::int64_t> (1, (ticks + unit - 1) / unit);
}

juce::Rectangle<int> ChannelRackComponent::rowStepBounds (int row, int step) const
{
    const auto unit = rowUnit (row);
    if (unit == ticksPerStep)
        return stepBounds (row, step);
    // the cell spans the step's real duration at the rack's 18 px per 1/16; the gap between cells narrows on fine rates
    const auto edge = [unit] (int k) { return (int) ((std::int64_t) k * unit * stepWidth / ticksPerStep); };
    const auto x0 = edge (step), w = edge (step + 1) - x0;
    const auto gap = w >= 12 ? 3 : w >= 6 ? 2 : 1;
    return { gridLeft() + x0 + 1, rowY (row) + 5, juce::jmax (1, w - gap), rowHeight - 10 };
}

void ChannelRackComponent::paintRateRow (juce::Graphics& g, int row, const Pattern& pattern, bool selected, juce::Colour stepOn, juce::Rectangle<int> clip)
{
    using namespace theme::colour;
    const auto unit = rowUnit (row);
    const auto real = rowPatternSteps (row), shown = rowShownSteps (row);
    const auto patternEnd = (std::int64_t) numSteps() * ticksPerStep;
    const auto loopSteps = loopStepsOf (row);
    // which of the row's cells hold a step (a note on its start, lit) or any other note (a note inside it), one pass
    std::vector<std::uint8_t> cells ((std::size_t) shown, 0);
    for (const auto& n : pattern.notes)
        if (n.channel == row && ! n.muted && n.start >= 0)
            if (const auto k = n.start / unit; k < shown)
                cells[(std::size_t) k] = (std::uint8_t) (cells[(std::size_t) k] | (n.start % unit == 0 ? 1 : 2));
    const auto playing = playheadTicks >= 0.0 && playheadTicks < (double) patternEnd ? (int) (playheadTicks / unit) : -1;
    for (int step = 0; step < shown; ++step)
    {
        const auto r = rowStepBounds (row, step);
        if (r.getRight() < clip.getX())
            continue;
        if (r.getX() > clip.getRight())
            break;
        const auto onGrid = (cells[(std::size_t) step] & 1) != 0, any = cells[(std::size_t) step] != 0;
        const auto hoverHere = hoverArea == Area::grid && hoverRow == row && hoverStep == step && paintMode == PaintMode::none;
        // the off colour of the 1/16 the step starts on: the beat groups stay where FL's rows have them
        const auto off = stepOffAt ((int) ((std::int64_t) step * unit / ticksPerStep));
        if (loopSteps > 0 && step >= loopSteps && step < real)
        {
            // the loop's repeats, faint, as on FL's rows
            const auto source = step % loopSteps;
            const auto repeated = cells[(std::size_t) source] != 0;
            theme::fillRoundRect (g, r.toFloat(), keycapRadius, (repeated ? stepOn : off).withMultipliedAlpha (hoverHere ? 0.75f : repeated ? 0.45f : 0.3f));
            if (repeated && source == (playing >= 0 ? playing % loopSteps : -1) && step == playing)
                paintStepHit (g, r.toFloat());
            if (any)
            {
                g.setColour (textDisabled);
                ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (1.5f), keycapRadius, 1.0f);
            }
            continue;
        }
        const auto ghost = step >= real && ! any;
        const auto fill = any ? (onGrid ? stepOn : stepNote) : off;
        if (ghost)
        {
            theme::fillRoundRect (g, r.toFloat(), keycapRadius, fill.withMultipliedAlpha (hoverHere ? 0.9f : 0.35f));
            g.setColour (fill.brighter (0.25f).withMultipliedAlpha (0.55f));
            ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
        }
        else
            paintKeycap (g, r, hoverHere ? fill.brighter (any ? 0.15f : 0.35f) : fill, any);
        if (any && step == playing && step < real)
            paintStepHit (g, r.toFloat());
        if (hoverHere)
        {
            g.setColour (textSecondary.withAlpha (0.7f));
            ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
        }
    }
    (void) selected;
    if (loopSteps > 0) // the loop point, at its real time
    {
        const auto x = gridLeft() + (int) ((std::int64_t) loopSteps * unit * stepWidth / ticksPerStep);
        g.setColour (accent.withAlpha (theme::alpha::strong));
        g.fillRect (x - 2, rowY (row) + 3, 2, rowHeight - 6);
    }
}

bool ChannelRackComponent::rateColumnShown() const
{
    if (! rowgrid::offered())
        return false;
    return advancedLoopShown() || rowgrid::anyOwnRate (engine.getSong());
}

int ChannelRackComponent::sideColumnsWidth() const
{
    return (advancedLoopShown() ? loopColumnWidth : 0) + (rateColumnShown() ? rateColumnWidth : 0);
}

juce::Rectangle<int> ChannelRackComponent::rateBoxBounds (int row) const
{
    // left of the loop column (FL's), or at the right edge when that is not shown; it stays there while the steps scroll
    auto right = getWidth();
    if (const auto* holder = getParentComponent())
        right = juce::jmin (getWidth(), stickyX + holder->getWidth());
    if (advancedLoopShown())
        right -= loopColumnWidth;
    return { right - rateColumnWidth + 3, rowY (row) + 5, rateColumnWidth - 8, rowHeight - 10 };
}

void ChannelRackComponent::paintRateColumn (juce::Graphics& g)
{
    using namespace theme::colour;
    const auto& song = engine.getSong();
    const auto first = rateBoxBounds (0);
    g.setColour (bg2);
    g.fillRect (first.getX() - 3, 0, rateColumnWidth, getHeight());
    g.setColour (border);
    g.fillRect (first.getX() - 4, 0, 1, getHeight());
    g.setFont (theme::font (theme::type::caption, true));
    for (int row = 0; row < (int) song.channels.size(); ++row)
    {
        if (! isShown (row) || isZipped (row) || song.channels[(std::size_t) row].instrument == InstrumentKind::audioClip)
            continue;
        const auto box = rateBoxBounds (row);
        const auto unit = rowUnit (row);
        const auto own = unit != ticksPerStep;
        const auto hovered = hoverArea == Area::rate && hoverRow == row;
        theme::fillRoundRect (g, box.toFloat(), theme::radius::sm, hovered ? bg4 : bg0);
        if (own)
        {
            g.setColour (accent.withAlpha (hovered ? 0.9f : 0.6f));
            ui::paths::drawRoundedRectangle (g, box.toFloat().reduced (0.5f), theme::radius::sm, 1.0f);
        }
        g.setColour (own ? textPrimary : textDisabled); // (FL's 1/16, quiet; a length of its own, bright)
        textcache::drawText (g, juce::String (rowgrid::rateName (unit)), box, juce::Justification::centred, true);
    }
    g.setFont (theme::font (theme::type::body));
}

juce::PopupMenu ChannelRackComponent::rateMenu (int row)
{
    juce::PopupMenu menu;
    const auto current = rowUnit (row);
    const char* groups[] = { TR_NOOP ("Straight"), TR_NOOP ("Triplets"), TR_NOOP ("Dotted"), TR_NOOP ("Quintuplets (5 in the time of 4)") };
    int group = -1;
    for (const auto& r : rowgrid::rates())
    {
        if (r.group != group)
        {
            group = r.group;
            menu.addSectionHeader (tr (groups[group]));
        }
        const auto ticks = r.ticks;
        const auto text = ticks == ticksPerStep ? juce::String (r.name) + " - " + tr ("FL's step") : juce::String (r.name);
        menu.addItem (text, true, ticks == current, [this, row, ticks] { setRowRate (row, ticks); });
    }
    return menu;
}

void ChannelRackComponent::showRateMenu (int row)
{
    const auto& song = engine.getSong();
    if (row < 0 || row >= (int) song.channels.size())
        return;
    juce::PopupMenu menu;
    ui::addItemHeader (menu, tr ("Step length"), channelName (song, row), {});
    const auto rates = rateMenu (row);
    for (juce::PopupMenu::MenuItemIterator it (rates); it.next();)
        menu.addItem (it.getItem());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (rateBoxBounds (row))));
}

void ChannelRackComponent::setRowRate (int row, int ticks)
{
    if (row < 0 || row >= (int) engine.getSong().channels.size() || rowUnit (row) == ticks)
        return;
    // (every selected row when the row is one of them, as the channel menu's other settings)
    auto rows = engine.getSelectedChannels();
    if (std::find (rows.begin(), rows.end(), row) == rows.end())
        rows = { row };
    engine.editSong ([rows, ticks] (Song& s) {
        for (auto r : rows)
            rowgrid::setRate (s, r, ticks);
    });
    updateSize();
    repaint();
}

bool ChannelRackComponent::advancedLoopShown() const
{
    const auto& song = engine.getSong();
    if (song.patterns.empty())
        return false;
    const auto& p = song.activePattern();
    return p.loopOn && p.loopMode == RackLoopMode::advanced;
}

juce::Rectangle<int> ChannelRackComponent::loopBoxBounds (int row) const
{
    // the right edge of what the viewport shows (the column stays there while the steps scroll, like the controls)
    auto right = getWidth();
    if (const auto* holder = getParentComponent())
        right = juce::jmin (getWidth(), stickyX + holder->getWidth());
    return { right - loopColumnWidth + 3, rowY (row) + 5, loopColumnWidth - 8, rowHeight - 10 };
}

void ChannelRackComponent::paintLoopColumn (juce::Graphics& g)
{
    using namespace theme::colour;
    const auto& song = engine.getSong();
    const auto& p = song.activePattern();
    const auto first = loopBoxBounds (0);
    g.setColour (bg2);
    g.fillRect (first.getX() - 3, 0, loopColumnWidth, getHeight());
    g.setColour (border);
    g.fillRect (first.getX() - 4, 0, 1, getHeight());
    g.setFont (theme::font (theme::type::caption, true));
    for (int row = 0; row < (int) song.channels.size(); ++row)
    {
        if (! isShown (row) || isZipped (row) || song.channels[(std::size_t) row].instrument == InstrumentKind::audioClip)
            continue;
        const auto box = loopBoxBounds (row);
        const auto setting = channelloops::effectiveSetting (p, row, rowUnit (row));
        const auto hovered = (hoverArea == Area::loop && hoverRow == row) || loopDragRow == row;
        theme::fillRoundRect (g, box.toFloat(), theme::radius::sm, hovered ? bg4 : bg0);
        if (setting != ChannelLoop::dontLoop)
        {
            g.setColour (accent.withAlpha (hovered ? 0.9f : 0.6f));
            ui::paths::drawRoundedRectangle (g, box.toFloat().reduced (0.5f), theme::radius::sm, 1.0f);
        }
        g.setColour (setting == ChannelLoop::dontLoop ? textDisabled : textPrimary);
        const auto text = setting > 0 ? juce::String (setting) : setting == ChannelLoop::dontLoop ? juce::String ("...")
                        : tr (channelloops::settingText (setting).c_str());
        textcache::drawText (g, text, box, juce::Justification::centred, true);
    }
    g.setFont (theme::font (theme::type::body));
}

void ChannelRackComponent::setLoopPoint (int row, int setting)
{
    if (row < 0 || row >= (int) engine.getSong().channels.size())
        return;
    engine.editSong ([row, setting] (Song& s) {
        auto& p = s.activePattern();
        auto value = setting;
        // FL's "Set to next beat / bar": a fixed loop point, the steps to the boundary after the channel's last note
        if (setting == 1000 + ChannelLoop::nextBeat || setting == 1000 + ChannelLoop::nextBar)
            value = channelloops::nextBoundarySteps (p, row, setting - 1000, s.meter(), rowgrid::stepTicks (s, row));
        channelloops::setSetting (p, row, value);
        // (FL switches the looping on, advanced, when a loop point is set from a channel)
        if (! p.loopOn && value != ChannelLoop::dontLoop)
        {
            p.loopOn = true;
            p.loopMode = RackLoopMode::advanced;
        }
    });
    updateSize();
    repaint();
}

void ChannelRackComponent::showLoopPointMenu (int row)
{
    const auto& song = engine.getSong();
    if (row < 0 || row >= (int) song.channels.size())
        return;
    const auto& p = song.activePattern();
    const auto setting = channelloops::effectiveSetting (p, row, rowUnit (row));
    juce::PopupMenu menu;
    ui::addItemHeader (menu, tr ("Loop point"), channelName (song, row), {});
    menu.addItem (tr ("Don't loop"), true, setting == ChannelLoop::dontLoop, [this, row] { setLoopPoint (row, ChannelLoop::dontLoop); });
    menu.addSeparator();
    menu.addItem (tr ("Step") + " - " + tr ("loop at the next step"), true, setting == ChannelLoop::nextStep, [this, row] { setLoopPoint (row, ChannelLoop::nextStep); });
    menu.addItem (tr ("Beat") + " - " + tr ("loop at the next beat"), true, setting == ChannelLoop::nextBeat, [this, row] { setLoopPoint (row, ChannelLoop::nextBeat); });
    menu.addItem (tr ("Bar") + " - " + tr ("loop at the next bar"), true, setting == ChannelLoop::nextBar, [this, row] { setLoopPoint (row, ChannelLoop::nextBar); });
    menu.addSeparator();
    menu.addItem (tr ("Set to next beat"), [this, row] { setLoopPoint (row, 1000 + ChannelLoop::nextBeat); });
    menu.addItem (tr ("Set to next bar"), [this, row] { setLoopPoint (row, 1000 + ChannelLoop::nextBar); });
    if (setting > 0)
        menu.addItem (tr ("Every {0} steps", { juce::String (setting) }), false, true, [] {});
    menu.addSectionHeader (tr ("Tools"));
    menu.addItem (tr ("Burn to pattern"), loopStepsOf (row) > 0, false, [this, row] {
        engine.editSong ([row] (Song& s) { channelloops::burnChannel (s.activePattern(), row, s.meter(), rowgrid::stepTicks (s, row)); });
        repaint();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (loopBoxBounds (row))));
}

bool ChannelRackComponent::isLoopingOn() const
{
    const auto& song = engine.getSong();
    return ! song.patterns.empty() && song.activePattern().loopOn;
}

void ChannelRackComponent::toggleLooping()
{
    engine.editSong ([] (Song& s) {
        auto& p = s.activePattern();
        p.loopOn = ! p.loopOn;
    });
    updateSize();
    repaint();
    if (onFilterChanged)
        onFilterChanged(); // (the title bar's Loop button)
}

void ChannelRackComponent::burnLoops (bool selectedOnly)
{
    const auto rows = engine.getSelectedChannels();
    engine.editSong ([rows, selectedOnly] (Song& s) {
        auto& p = s.activePattern();
        if (selectedOnly)
        {
            for (auto r : rows)
                channelloops::burnChannel (p, r, s.meter(), rowgrid::stepTicks (s, r));
        }
        else
            channelloops::burnChannels (p, {}, s.meter(), rowgrid::units (s));
    });
    repaint();
}

void ChannelRackComponent::showLoopMenu (juce::Component* target)
{
    const auto& song = engine.getSong();
    if (song.patterns.empty())
        return;
    const auto& p = song.activePattern();
    juce::PopupMenu menu;
    menu.addItem (tr ("Looping on"), true, p.loopOn, [this] { toggleLooping(); });
    menu.addSectionHeader (tr ("Loop type"));
    const std::pair<RackLoopMode, const char*> types[] = { { RackLoopMode::steps, TR_NOOP ("Loop step channels") },
                                                           { RackLoopMode::all, TR_NOOP ("Loop all channels") },
                                                           { RackLoopMode::advanced, TR_NOOP ("Advanced looping") } };
    for (const auto& [mode, name] : types)
        menu.addItem (tr (name), true, p.loopMode == mode, [this, mode = mode] {
            engine.editSong ([mode] (Song& s) {
                auto& q = s.activePattern();
                q.loopMode = mode;
                q.loopOn = true; // (FL: picking a type switches the looping on)
            });
            updateSize();
            repaint();
            if (onFilterChanged)
                onFilterChanged();
        });
    menu.addSectionHeader (tr ("Burn to pattern"));
    const auto looping = ! channelloops::loopingChannels (p, song.meter(), rowgrid::units (song)).empty();
    menu.addItem (tr ("Burn selected channels"), looping, false, [this] { burnLoops (true); });
    menu.addItem (tr ("Burn all looping channels"), looping, false, [this] { burnLoops (false); });
    auto options = juce::PopupMenu::Options();
    if (target != nullptr)
        options = options.withTargetComponent (target);
    menu.showMenuAsync (options);
}

void ChannelRackComponent::burnMidi (int channel, bool toNewPattern)
{
    const auto& song = engine.getSong();
    if (song.patterns.empty() || channel < 0 || channel >= (int) song.channels.size())
        return;
    if (channelburn::playedNotes (song, song.currentPattern, channel).empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Nothing to burn"),
                                                tr ("The selected channel doesn't contain any notes to burn."));
        return;
    }
    const auto baked = channelburn::whatBurns (song, song.currentPattern, channel);
    auto run = [this, channel, toNewPattern] (channelburn::Reset reset) {
        engine.editSong ([channel, toNewPattern, reset] (Song& s) { channelburn::burnMidi (s, channel, toNewPattern, reset); });
        updateSize();
        repaint();
    };
    if (! (baked.arpeggiator || baked.echo || baked.swing || baked.time))
    {
        run ({});
        return;
    }
    // FL's "Reset after burning to MIDI": what the burn wrote into the notes is switched off, or it would play twice
    struct ResetDialog final : juce::AlertWindow
    {
        explicit ResetDialog (const channelburn::Baked& baked)
            : juce::AlertWindow (tr ("Reset after burning to MIDI"), tr ("Select what you want to reset:"), juce::MessageBoxIconType::QuestionIcon)
        {
            const std::pair<const char*, bool> items[] = { { TR_NOOP ("Arpeggiator"), baked.arpeggiator }, { TR_NOOP ("Echo delay"), baked.echo },
                                                           { TR_NOOP ("Swing mix"), baked.swing }, { TR_NOOP ("Time (shift and gate)"), baked.time } };
            for (std::size_t i = 0; i < toggles.size(); ++i)
            {
                toggles[i].setButtonText (tr (items[i].first));
                toggles[i].setToggleState (items[i].second, juce::dontSendNotification);
                toggles[i].setEnabled (items[i].second);
                toggles[i].setSize (300, 24);
                addCustomComponent (&toggles[i]);
            }
            addButton (tr ("Burn"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        }
        channelburn::Reset reset() const
        {
            return { toggles[0].getToggleState(), toggles[1].getToggleState(), toggles[2].getToggleState(), toggles[3].getToggleState() };
        }
        std::array<juce::ToggleButton, 4> toggles;
    };
    auto* w = new ResetDialog (baked);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, run] (int result) {
        if (result == 1)
            run (w->reset());
    }), true);
}

ChannelRackComponent::Area ChannelRackComponent::areaAt (int x, int y, int& row) const
{
    const auto channels = (int) engine.getSong().channels.size();
    const auto rackX = x;

    if (const auto top = pinnedAddRowTop(); top >= 0 && y >= top) // round 192c: the add row at the view's lower edge
        y += rowY (channels) - top;

    if (x < stickyX + gridLeft()) // the controls column (painted at the visible left edge)
        x -= stickyX;

    // round 190oo (PAT-7): an automation clip row (FL's automation clip channel): its button, or the rest of the row
    if (const auto automationRow = autoRows.empty() ? -1 : automationRowAt (y); automationRow >= 0)
    {
        row = autoRows[(std::size_t) automationRow].automation;
        // (round 190ow: FL's row is a channel's: mute light, MIN / MAX knobs, the glyph, the button, selector, steps)
        if (x < muteWidth)
            return Area::autoMute;
        if (x < muteWidth + knobWidth)
            return Area::autoMin;
        if (x < muteWidth + 2 * knobWidth)
            return Area::autoMax;
        if (x < nameLeft())
            return Area::autoRow;
        if (x < selectLeft())
            return Area::autoName;
        if (x < gridLeft())
            return Area::autoSelect;
        const auto step = (x - gridLeft()) / stepWidth;
        return step >= 0 && step < shownSteps() && ! pianoRollView ? Area::autoStep : Area::autoRow;
    }

    row = rowAtY (y);

    if (row < 0 || row > channels)
        return Area::none;

    if (isZipped (row)) // round 190mk (DE-38): a zipped strip; on a bar, that bar's channel
    {
        if (const auto bar = zipBarAt (row, rackX); bar >= 0)
        {
            row = bar;
            return Area::zipped;
        }
        return Area::none;
    }

    if (laneBounds().contains (x, y))
        return x < gridLeft() ? Area::laneLevels : Area::lane;

    if (row == channels) // only the "+ add channel" box opens the menu (issue #116: as FL's + button)
        return racklayout::addChannelBox (nameLeft(), nameWidth, rowY (row), rowHeight).contains (x, y) ? Area::addRow : Area::none;

    if (advancedLoopShown() && x >= loopBoxBounds (row).getX() - 3) // the column covers the steps under it
        return loopBoxBounds (row).expanded (2, 3).contains (x, y) ? Area::loop : Area::none;
    if (rateColumnShown() && x >= rateBoxBounds (row).getX() - 3) // (round 190y6: the step-length column, left of it)
        return rateBoxBounds (row).expanded (2, 3).contains (x, y) && engine.getSong().channels[(std::size_t) row].instrument != InstrumentKind::audioClip
                   ? Area::rate : Area::none;

    if (x < muteWidth)
        return Area::mute;
    if (x < muteWidth + knobWidth)
        return Area::pan;
    if (x < muteWidth + 2 * knobWidth)
        return Area::volume;
    if (x < nameLeft())
        return Area::route;
    if (x < selectLeft())
        return Area::name;
    if (x < gridLeft())
        return Area::select;

    return Area::grid;
}

bool ChannelRackComponent::cellHasNote (int channel, int step) const
{
    const auto& song = engine.getSong();
    const auto& p = song.activePattern();
    const auto from = (std::int64_t) step * ticksPerStep;
    const auto to = from + ticksPerStep;

    for (const auto& n : p.notes) // (a muted note leaves its step looking off, as in FL: round 169f, FL session)
        if (n.channel == channel && n.start >= from && n.start < to && ! n.muted)
            return true;

    return false;
}

bool ChannelRackComponent::channelHitsNow (int row) const
{
    if (playheadStep < 0 || playheadStep >= numSteps())
        return false;
    const auto& song = engine.getSong();
    const auto& p = song.activePattern();
    const auto loopSteps = loopStepsOf (row);
    if (const auto unit = rowUnit (row); unit != ticksPerStep) // (round 190y6: the row's own step that plays now)
    {
        auto step = playheadTicks >= 0.0 ? (int) (playheadTicks / unit) : playheadStep * ticksPerStep / unit;
        if (loopSteps > 0 && step >= loopSteps)
            step %= loopSteps;
        const auto from = (std::int64_t) step * unit;
        return std::any_of (p.notes.begin(), p.notes.end(),
                            [&] (const Note& n) { return n.channel == row && ! n.muted && n.start >= from && n.start < from + unit; });
    }
    const auto step = loopSteps > 0 && playheadStep >= loopSteps ? playheadStep % loopSteps : playheadStep;
    return p.hasStep (row, step) || cellHasNote (row, step);
}

// Eight idle step keycaps (two groups of four, `a` then `b`) on the row's own background `bg`, from one opaque cached
// tile (round 190io): an opaque tile is copied, not blended, by the software renderer, so a row of idle steps costs about
// what the old flat tiles did although twice as many rows show steps now (the audio clip channels, FM-12). Drawn straight
// where the scale is not whole.
static void drawIdleStepStrip (juce::Graphics& g, juce::Rectangle<int> firstCell, int pitch, juce::Colour a, juce::Colour b, juce::Colour bg)
{
    const auto bounds = firstCell.withWidth (7 * pitch + firstCell.getWidth());
    if (! g.clipRegionIntersects (bounds))
        return;
    const auto paintInto = [&] (juce::Graphics& k, bool withBackground) {
        if (withBackground)
        {
            k.setColour (bg);
            k.fillRect (juce::Rectangle<int> (bounds.getWidth(), bounds.getHeight()));
        }
        for (int i = 0; i < 8; ++i)
            theme::drawKeycap (k, juce::Rectangle<int> (i * pitch, 0, firstCell.getWidth(), firstCell.getHeight()), i < 4 ? a : b, false);
    };
    const auto s = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto scale = (int) std::round (s);
    if (! ui::paintCache() || scale < 1 || scale > 3 || std::abs (s - (float) scale) > 1.0e-4f || ! bg.isOpaque())
    {
        juce::Graphics::ScopedSaveState state (g);
        g.setOrigin (bounds.getPosition());
        paintInto (g, false);
        return;
    }
    static std::unordered_map<std::uint64_t, juce::Image> cache;
    static const bool registered = ui::registerImageCache ([] { cache.clear(); }); (void) registered;
    static int lossSeen = ui::pictureLossCount(); // (round 190wv: strips drawn without readback, lost with their device)
    if (const auto lost = ui::pictureLossCount(); lost != lossSeen)
    {
        cache.clear();
        lossSeen = lost;
    }
    std::uint64_t key = 0xcbf29ce484222325ull;
    for (const std::uint64_t v : { (std::uint64_t) a.getARGB(), (std::uint64_t) b.getARGB(), (std::uint64_t) bg.getARGB(), (std::uint64_t) pitch,
                                   (std::uint64_t) firstCell.getWidth(), (std::uint64_t) firstCell.getHeight(), (std::uint64_t) scale,
                                   (std::uint64_t) theme::colour::bg0.getARGB(), (std::uint64_t) theme::colour::borderStrong.getARGB() })
        key = (key ^ v) * 0x100000001b3ull;
    auto it = cache.find (key);
    if (it == cache.end())
    {
        if (cache.size() > 200)
            cache.clear();
        juce::Image image (juce::Image::RGB, bounds.getWidth() * scale, bounds.getHeight() * scale, false,
                          #if JUCE_WINDOWS
                           juce::NativeImageType()
                          #else
                           juce::SoftwareImageType()
                          #endif
                          );
        {
            const ui::ScopedNoImageReadback noReadback (image); // (round 190wv: only ever drawn to a window: no GPU readback)
            juce::Graphics ig (image);
            ig.addTransform (juce::AffineTransform::scale ((float) scale));
            paintInto (ig, true);
        }
        it = cache.emplace (key, std::move (image)).first;
    }
    g.setColour (juce::Colours::black); // (an image is drawn with the current colour's alpha as its opacity)
    if (scale == 1)
        g.drawImageAt (it->second, bounds.getX(), bounds.getY());
    else
        g.drawImage (it->second, bounds.toFloat(), juce::RectanglePlacement::stretchToFit);
}

void ChannelRackComponent::paintStepHit (juce::Graphics& g, juce::Rectangle<float> r)
{
    theme::fillRoundRect (g, r, keycapRadius, juce::Colours::white.withAlpha (0.55f));
    g.setColour (theme::colour::playhead);
    ui::paths::drawRoundedRectangle (g, r.reduced (0.75f), keycapRadius, 1.5f);
}

// FL's raised step keycap (round 190io, design190ia FM-11; FL: a light top edge, a dark bottom edge and the dark LED slot
// a quarter down): the body in the step's colour, a 1 px highlight on top, a 1 px shade at the bottom and the 1 px slot
// line, which turns light on a lit step. Plain rectangles, so a playhead frame costs what the flat tiles did.
void ChannelRackComponent::paintKeycap (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill, bool lit)
{
    theme::drawKeycap (g, r, fill, lit);
}

// Round 192c: FL keeps its rack's "+" and "Playing step" lights in view (its fixed bottom panel); here they are the row under
// the last channel. While that row is below what the viewport shows, it stands at the view's lower edge instead, over the
// channel there; scrolled to the end it is in its own place. The top of that row, or -1 while the row is in view as it is.
int ChannelRackComponent::pinnedAddRowTop() const
{
    const auto* holder = getParentComponent();
    if (holder == nullptr || holder->getHeight() < 3 * rowHeight) // (a rack that low keeps its channels' room)
        return -1;
    const auto top = holder->getHeight() - getY() - rowHeight;
    return top >= 0 && top < rowY ((int) engine.getSong().channels.size()) ? top : -1;
}

void ChannelRackComponent::paint (juce::Graphics& g)
{
    const uitrace::Scope trace ("ChannelRackComponent paint", true, g.getClipBounds());
    if (const auto top = pinnedAddRowTop(); top >= 0)
    {
        const juce::Rectangle<int> pinned (0, top, getWidth(), rowHeight);
        if (g.clipRegionIntersects (pinned))
        {
            const auto own = rowY ((int) engine.getSong().channels.size());
            {
                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (pinned);
                g.setOrigin (0, top - own);
                paintRows (g); // (clipped to the row: the same picture as in its own place)
            }
            // its upper edge; while a file for a new channel is dragged over the rack, the line that marks where it goes
            const auto dropped = fileDropRow == newChannelDrop;
            g.setColour (dropped ? theme::colour::accent : theme::colour::border);
            g.fillRect (dropped ? juce::Rectangle<int> (stickyX + nameLeft(), top, nameWidth, 2) : pinned.withHeight (1));
            g.excludeClipRegion (pinned); // (the rows behind it are not painted)
        }
        if (g.isClipEmpty())
            return;
    }
    paintRows (g);
}

void ChannelRackComponent::paintRows (juce::Graphics& g)
{
    const juce::ScopedValueSetter<int> graphOnce (paintGraphRow, graphRow()); // (round 190sz: read once per paint)
    using namespace theme::colour;
    g.fillAll (bg2);

    const auto& song = engine.getSong();

    if (song.patterns.empty())
        return;

    const auto& pattern = song.activePattern();
    const auto steps = shownSteps(), realSteps = numSteps();
    const auto clip = g.getClipBounds();
    const auto primary = engine.getSelectedChannel();
    const auto& selection = engine.getSelectedChannels();
    const auto palette = theme::currentPalette();
    const auto column = playheadColumn.load (std::memory_order_relaxed) && playheadStep >= 0 && playheadStep < steps;
    g.setFont (theme::font (theme::type::body));
    // round 190gr: which (channel, step) cells hold a Piano Roll note, from one pass over the pattern's notes (cellHasNote
    // walks every note of the pattern for each cell: rows x steps x notes per frame)
    const auto channelCount = (int) song.channels.size();
    const auto noteCells = ui::paintCache();
    if (noteCells)
    {
        noteCellBits.assign ((std::size_t) channelCount * (std::size_t) juce::jmax (0, steps), 0);
        for (const auto& n : pattern.notes)
            if (! n.muted && n.channel >= 0 && n.channel < channelCount && n.start >= 0)
                if (const auto step = n.start / ticksPerStep; step < steps)
                    noteCellBits[(std::size_t) n.channel * (std::size_t) steps + (std::size_t) step] = 1;
    }
    const auto hasNote = [&] (int channel, int step) {
        if (! noteCells)
            return cellHasNote (channel, step);
        return step >= 0 && step < steps && noteCellBits[(std::size_t) channel * (std::size_t) steps + (std::size_t) step] != 0;
    };

    for (int row = 0; row < (int) song.channels.size(); ++row)
    {
        if (isZipped (row)) // (round 190mk: drawn as a bar in its strip, paintZipStrips)
            continue;
        const auto y = rowY (row);

        if (! isShown (row) || y > clip.getBottom() || y + rowHeight < clip.getY())
            continue;

        const auto& channel = song.channels[(std::size_t) row];
        const auto selected = ! autoOnly && std::binary_search (selection.begin(), selection.end(), row); // (190ow: autoOnly)
        const auto litOn = stepsChannelColour.load (std::memory_order_relaxed) && channel.colour != 0
                               ? juce::Colour (themes::litStepColour (channel.colour, palette))
                               : theme::colour::stepOn;

        if (selected) // selected rows are subtly lifted
        {
            g.setColour (bg3);
            g.fillRect (0, y + 1, getWidth(), rowHeight - 2);
        }

        if (column) // LYNX: the playing column, soft, under the step buttons (their colours and groups stay readable)
        {
            g.setColour (playhead.withAlpha (0.2f));
            g.fillRect (gridLeft() + playheadStep * stepWidth - 1, y, stepWidth, rowHeight);
        }

        // (round 190io, FM-12: an audio clip channel shows its steps as every channel does; FL's manual: "If desired,
        // Audio Clips can be triggered from the Step Sequencer or the Piano roll")

        const auto loopSteps = loopStepsOf (row); // the row loops: the repeats after its loop point are ghost steps
        const auto stepOn = litOn; // (the channel's lit-step colour, or the theme's)
        const auto unit = rowgrid::stepTicks (channel); // (round 190y6, issue #451: a row with its own step length)

        if (showsNotePreview (pattern, row, pianoRollView, unit)) // piano-roll notes: a miniature instead of the step buttons
        {
            paintNotePreview (g, row, pattern, channel.colour);
            const auto span = previewSpan();
            const auto stepX = [&] (int step) { return gridLeft() + span.x + (int) ((std::int64_t) span.width * step / realSteps); };
            if (loopSteps > 0) // (at its real time: a row's own steps are not FL's)
            {
                g.setColour (accent.withAlpha (theme::alpha::strong));
                g.fillRect (gridLeft() + span.x + (int) ((std::int64_t) span.width * loopSteps * unit / ((std::int64_t) realSteps * ticksPerStep)) - 2,
                            y + 3, 2, rowHeight - 6);
            }
            if (span.fitted && playheadStep >= 0 && playheadStep < realSteps) // (the playing column is elsewhere: a line here)
            {
                g.setColour (playhead.withAlpha (0.8f));
                g.fillRect (stepX (playheadStep), y + 4, juce::jmax (2, span.width / realSteps), rowHeight - 8);
            }
            continue;
        }

        if (unit != ticksPerStep) // (round 190y6: its cells at their real duration, drawn one by one)
        {
            paintRateRow (g, row, pattern, selected, stepOn, clip);
            continue;
        }

        // round 190io: the idle keycaps (and the faint steps past the pattern's end) come eight at a time from one tile;
        // the steps that differ (lit, hovered, playing, loop repeats) are drawn over them one by one below
        const auto idleLimit = loopSteps > 0 ? juce::jmin (loopSteps, realSteps) : realSteps;
        const auto stripsFit = stepGroup() >= 4; // (a strip is two 4-step halves of one colour each; x/8, x/16: step by step)
        const auto stripKind = [&] (int step) { // 1: a keycap strip covers it, 2: a ghost strip, 0: drawn alone
            const auto start = step / 8 * 8;
            return ! stripsFit ? 0 : start + 8 <= idleLimit ? 1 : start >= realSteps && start + 8 <= steps ? 2 : 0;
        };
        // (the strip under the playing column is drawn cell by cell: the column's soft tint shows between its steps)
        const auto columnStrip = column ? playheadStep / 8 * 8 : -1;
        for (int start = 0; start + 8 <= steps; start += 8)
            if (const auto kind = stripKind (start); kind != 0 && start != columnStrip)
            {
                const auto first = stepBounds (row, start);
                if (first.getX() + 8 * stepWidth < clip.getX() || first.getX() > clip.getRight())
                    continue;
                if (kind == 1)
                    drawIdleStepStrip (g, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), selected ? bg3 : bg2);
                else
                    theme::drawStepStripOver (g, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), true, selected ? bg3 : bg2);
            }

        for (int step = 0; step < steps; ++step)
        {
            const auto r = stepBounds (row, step);

            if (r.getRight() < clip.getX() || r.getX() > clip.getRight())
                continue;

            auto onGrid = pattern.hasStep (row, step);
            auto any = onGrid || hasNote (row, step);

            const auto hoverStepHere = hoverArea == Area::grid && hoverRow == row && hoverStep == step && paintMode == PaintMode::none;
            if (! any && ! hoverStepHere && stripKind (step) != 0 && step / 8 * 8 != columnStrip) // (drawn by its strip)
                continue;
            if (loopSteps > 0 && step >= loopSteps && step < realSteps)
            {
                // FL's loop ghosts: what the loop repeats here, faint; a step of its own past the loop point doesn't play
                const auto source = step % loopSteps;
                const auto repeated = pattern.hasStep (row, source) || hasNote (row, source);
                auto fill = repeated ? stepOn : stepOffAt (step);
                theme::fillRoundRect (g, r.toFloat(), keycapRadius, fill.withMultipliedAlpha (hoverStepHere ? 0.75f : repeated ? 0.45f : 0.3f));
                if (repeated && step == playheadStep) // the repeat plays: lit as a hit (below)
                    paintStepHit (g, r.toFloat());
                if (any)
                {
                    g.setColour (textDisabled);
                    ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (1.5f), keycapRadius, 1.0f);
                }
                if (hoverStepHere)
                {
                    g.setColour (textSecondary.withAlpha (0.7f));
                    ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
                }
                continue;
            }
            const auto ghost = step >= realSteps && ! any; // after the pattern's end: faint until clicked
            auto fill = any ? (onGrid ? stepOn : stepNote) : stepOffAt (step);
            if (ghost) // a faint outlined cell, filled while hovered
            {
                theme::fillRoundRect (g, r.toFloat(), keycapRadius, fill.withMultipliedAlpha (hoverStepHere ? 0.9f : 0.35f));
                g.setColour (fill.brighter (0.25f).withMultipliedAlpha (0.55f));
                ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
            }
            else
                paintKeycap (g, r, hoverStepHere ? fill.brighter (any ? 0.15f : 0.35f) : fill, any);

            // FL lights the step as the playhead hits it (its LED turns red, round 170a [SHOT]): a step that plays now glows
            if (any && step == playheadStep && step < realSteps)
                paintStepHit (g, r.toFloat());

            if (hoverStepHere)
            {
                g.setColour (textSecondary.withAlpha (0.7f));
                ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
            }
        }

        if (loopSteps > 0) // the loop point
        {
            g.setColour (accent.withAlpha (theme::alpha::strong));
            g.fillRect (gridLeft() + loopSteps * stepWidth - 2, y + 3, 2, rowHeight - 6);
        }
    }

    if (! autoRows.empty()) // round 190oo (PAT-7): the automation clip rows' steps
        paintAutomationSteps (g, clip);

    paintLane (g);
    const auto addY = rowY ((int) song.channels.size());
    g.setColour (theme::colour::textSecondary); // (round 190oo PAT-14: an informative hint, 7:1; was textDisabled 2.9:1)
    g.setFont (theme::font (theme::type::small));
    textcache::drawText (g, tr ("or drop an audio file here"), gridLeft() + 4, addY + positionStripHeight, 400, rowHeight - positionStripHeight,
                         juce::Justification::centredLeft);

    const auto stepsPerBar = (int) std::max<std::int64_t> (1, song.barTicks() / ticksPerStep);
    // FL's "Playing step" strip (PosLEDPanel, REA round 170a §2): a slim LED row under the steps, beat groups
    // alternating, the playing step lit — in Pattern mode and whenever the shown pattern plays in Song mode
    for (int step = 0; step < realSteps; ++step)
    {
        const auto cell = juce::Rectangle<float> ((float) (gridLeft() + step * stepWidth) + 1.0f, (float) addY + 2.0f, (float) stepWidth - 4.0f,
                                                  (float) positionStripHeight - 3.0f);
        if (cell.getRight() < (float) clip.getX() || cell.getX() > (float) clip.getRight())
            continue;
        theme::fillRoundRect (g, cell, 1.5f, step == playheadStep ? playhead : stepOffAt (step).brighter (0.12f));
        // LYNX: each bar's first step marked (finding the bars on 32 / 64-step patterns)
        if (playheadColumn.load (std::memory_order_relaxed) && step % stepsPerBar == 0 && step != playheadStep)
        {
            g.setColour (accent.withAlpha (theme::alpha::bold));
            g.fillRect (cell.withHeight (2.0f));
        }
    }

    // the controls column stays put while the steps scroll sideways (FL's rack keeps the channel buttons in
    // view): the viewport moves the whole rack, so the column is painted again at the visible left edge
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (stickyX, 0, gridLeft(), getHeight());
        g.setOrigin (stickyX, 0);
        g.setColour (bg2);
        g.fillRect (0, 0, gridLeft(), getHeight());
        const auto column = g.getClipBounds();

        for (int row = 0; row < (int) song.channels.size(); ++row)
        {
            if (isZipped (row)) // (round 190mk)
                continue;
            const auto y = rowY (row);

            if (! isShown (row) || y > column.getBottom() || y + rowHeight < column.getY())
                continue;

            const auto& channel = song.channels[(std::size_t) row];
            const auto selected = ! autoOnly && std::binary_search (selection.begin(), selection.end(), row); // (round 190ow)
            // (round 190qw: the Soft look's slimmer plate, 20 px in FL's 30 px row)
            const auto nameArea = juce::Rectangle<float> ((float) nameLeft(), (float) y + (theme::soft() ? 5.0f : 3.0f), (float) nameWidth,
                                                          (float) rowHeight - (theme::soft() ? 10.0f : 6.0f));

            if (selected) // selected rows are subtly lifted
            {
                g.setColour (bg3);
                g.fillRect (0, y + 1, getWidth(), rowHeight - 2);
            }

            const auto hovered = [this, row] (Area a) { return hoverRow == row && hoverArea == a; };
            // round 190ge: a playhead step repaints the selector column only (the selectors flash with the hits): the mute
            // LED, knobs, route box and name, all left of it, are drawn only when the repainted area reaches them
            if (column.getX() < selectLeft() || ! ui::paintSavings())
            {
                const auto led = juce::Rectangle<float> (9.0f, (float) y + rowHeight / 2.0f - 4.5f, 9.0f, 9.0f);
                g.setColour (theme::muteLed (channel.muted));
                ui::paths::fillEllipse (g, led);

                if (hovered (Area::mute)) // hover ring
                {
                    g.setColour (textSecondary.withAlpha (0.8f));
                    ui::paths::drawEllipse (g, led.expanded (2.5f), 1.0f);
                }

                const auto touched = knobDrag != Area::none && knobRow == row;
                // (while the song plays an automated knob shows its automation's value, issue #12)
                const auto& automated = engine.getAutomationDisplay();
                theme::drawKnob (g, controlBounds (Area::pan, row).toFloat().reduced (1.0f, 2.0f),
                                 automated.shown ({ AutomationTargetKind::channelPan, row }, (channel.pan + 1.0f) / 2.0f), true,
                                 touched && knobDrag == Area::pan ? accent : info, hovered (Area::pan) || (touched && knobDrag == Area::pan));
                theme::drawKnob (g, controlBounds (Area::volume, row).toFloat().reduced (1.0f, 2.0f),
                                 automated.shown ({ AutomationTargetKind::channelVolume, row }, channel.volume), false,
                                 touched && knobDrag == Area::volume ? accent : knobArc, hovered (Area::volume) || (touched && knobDrag == Area::volume));

                // small box with the mixer insert ("---" = straight to Master, as FL 2026 shows it; round 190rs G-04)
                const auto routeArea = controlBounds (Area::route, row).toFloat();
                g.setColour (theme::drawDigitDisplay (g, routeArea, hovered (Area::route) || (touched && knobDrag == Area::route),
                                                      channel.mixerTrack <= 0));
                g.setFont (theme::font (theme::type::caption, true));
                textcache::drawText (g, channel.mixerTrack > 0 ? juce::String (channel.mixerTrack) : juce::String ("---"), routeArea.toNearestInt(),
                            juce::Justification::centred);
                g.setFont (theme::font (theme::type::body));

                // name button: filled with the channel colour as FL's (round 190io, design190ia FM-10: FL's Synth Bass
                // #11479C, Grv Kick #892019), its brightness held where white text reads (0.42-0.58), a slight top-down
                // gradient (+6 % / -6 %); FL's grey #485156 for a channel without a colour; muted = greyed and darker
                // round 190qw (the Soft look, queue item 67): 0.1.29's plate instead, dark and tinted with the colour, the
                // colour in a strip at its left
                if (theme::soft())
                {
                    auto plate = hovered (Area::name) ? bg5 : bg4;
                    const auto own = channel.colour != 0 ? theme::tame (juce::Colour (channel.colour)) : bg6.brighter (0.2f);
                    if (channel.colour != 0)
                        plate = plate.interpolatedWith (own, row == primary ? 0.42f : 0.32f);
                    if (channel.muted)
                        plate = plate.interpolatedWith (bg2, 0.5f);
                    theme::fillRoundRect (g, nameArea, theme::radius::sm, plate);
                    theme::fillRoundRect (g, nameArea.withWidth (3.0f).reduced (0.0f, 3.0f).translated (3.0f, 0.0f), 1.5f,
                                          channel.muted ? own.withMultipliedAlpha (0.5f) : own);
                }
                else
                {
                    auto fill = theme::colourFill (channel.colour != 0 ? juce::Colour (channel.colour) : theme::colour::defaultTrack, 0.42f, 0.58f);
                    if (channel.muted)
                        fill = fill.withMultipliedSaturation (0.45f).withMultipliedBrightness (0.7f);
                    if (hovered (Area::name))
                        fill = fill.brighter (0.12f);
                    theme::fillPlate (g, nameArea, theme::radius::sm, fill.withMultipliedBrightness (1.06f), fill.withMultipliedBrightness (0.94f));
                }

                if (row == primary) // the focused channel: a light outline (the selector beside it shows the selection)
                {
                    g.setColour (textPrimary);
                    ui::paths::drawRoundedRectangle (g, nameArea.reduced (0.75f), theme::radius::sm, 1.5f);
                }

                const auto locked = ! channel.receiveFrom.empty();
                if (locked) // FL's lock icon: the channel receives the notes of one MIDI input ("Receive notes from")
                {
                    const auto lockBox = juce::Rectangle<float> (nameArea.getRight() - 15.0f, nameArea.getCentreY() - 6.0f, 9.0f, 11.0f);
                    g.setColour (warning);
                    juce::Path shackle;
                    shackle.addCentredArc (lockBox.getCentreX(), lockBox.getY() + 4.0f, 2.8f, 3.2f, 0.0f, -juce::MathConstants<float>::halfPi,
                                           juce::MathConstants<float>::halfPi, true);
                    g.strokePath (shackle, juce::PathStrokeType (1.4f));
                    ui::paths::fillRoundedRectangle (g, lockBox.withTrimmedTop (4.5f), 1.5f);
                }
                // Online Sessions (round 168a): the plugin is not installed here, its stand-in render plays (an amber tag)
                auto badgeWidth = 0.0f;
                if (engine.playsStandIn (row))
                {
                    badgeWidth = 16.0f;
                    juce::Graphics::ScopedSaveState keepFont (g);
                    const auto tag = juce::Rectangle<float> (nameArea.getRight() - (locked ? 34.0f : 18.0f), nameArea.getCentreY() - 6.5f, 14.0f, 13.0f);
                    theme::fillRoundRect (g, tag, 3.0f, warning.withAlpha (0.85f));
                    g.setColour (bg1);
                    g.setFont (theme::font (theme::px (10.0f), true));
                    g.drawText ("R", tag, juce::Justification::centred, false);
                }
                // round 190yo (ledger A-FLEX:9.0:6f4c39): an FL import's FLEX channel plays a LYNX synth preset in its place
                // (FLEX's sound packs are never opened): the stand-in's amber tag, "S" (synth)
                else if (playsFlexStandIn (channel))
                {
                    badgeWidth = 16.0f;
                    juce::Graphics::ScopedSaveState keepFont (g);
                    const auto tag = juce::Rectangle<float> (nameArea.getRight() - (locked ? 34.0f : 18.0f), nameArea.getCentreY() - 6.5f, 14.0f, 13.0f);
                    theme::fillRoundRect (g, tag, 3.0f, warning.withAlpha (0.85f));
                    g.setColour (bg1);
                    g.setFont (theme::font (theme::px (10.0f), true));
                    g.drawText ("S", tag, juce::Justification::centred, false);
                }
                // round 190ap: opened without third-party plugins, this channel's plugin is still off (a grey power tag);
                // round 190op (P4): a deactivated channel has the same tag and a dimmed plate
                else if (engine.channelPluginOff (row) || engine.channelDeactivated (row))
                {
                    if (engine.channelDeactivated (row))
                        theme::fillRoundRect (g, nameArea, theme::radius::md, bg1.withAlpha (0.45f));
                    badgeWidth = 16.0f;
                    juce::Graphics::ScopedSaveState keepFont (g);
                    ui::drawPluginOffTag (g, juce::Rectangle<float> (nameArea.getRight() - (locked ? 34.0f : 18.0f), nameArea.getCentreY() - 6.5f, 14.0f, 13.0f));
                }
                // Freeze (round 190ay): a frozen channel plays its rendered audio, its instrument is unloaded — a snowflake
                // tag (amber when the audio is out of date or missing) and a dimmed name
                const auto frozen = channel.freeze.on();
                if (frozen)
                {
                    const auto attention = engine.frozenAudioMissing (row) || engine.freezeOutOfDate (row);
                    const auto tag = juce::Rectangle<float> (nameArea.getRight() - (locked ? 34.0f : 18.0f) - badgeWidth, nameArea.getCentreY() - 6.5f, 14.0f, 13.0f);
                    badgeWidth += 16.0f;
                    theme::fillRoundRect (g, nameArea, theme::radius::md, bg1.withAlpha (0.35f)); // the plate, dimmed
                    theme::drawFrozenTag (g, tag, (attention ? warning : info).withAlpha (0.85f), bg1);
                }
                // the channel's icon (round 168h) at the button's right edge, where FL draws it (round 190io, FM-10: FL's
                // audio clip glyph sits 6 px from the right), left of the lock / tags
                const auto rightUsed = (locked ? 18.0f : 0.0f) + badgeWidth;
                auto iconWidth = 0.0f;
                if (const auto icon = trackicons::iconFor (channel.icon); icon != trackicons::Icon::none)
                {
                    iconWidth = 18.0f;
                    ui::drawTrackIcon (g, icon, juce::Rectangle<float> (nameArea.getRight() - 6.0f - rightUsed - 14.0f, nameArea.getCentreY() - 7.0f, 14.0f, 14.0f),
                                       (theme::soft() ? textSecondary : onAccent).withAlpha (channel.muted ? 0.45f : 0.85f));
                }
                // white on the colour (FL), the name's middle dropped when it is too long ("Titey..m #2", FM-14), centred in
                // the room left of the icon and tags as FL centres it (round 190jp: "Synth Bass" on the button's centre line,
                // "Titey Tom" between the left edge and the icon)
                g.setColour ((theme::soft() ? textPrimary : onAccent).withAlpha (channel.muted ? 0.5f : frozen ? 0.7f : 0.92f));
                g.setFont (theme::font (theme::type::body + (theme::soft() ? 0.0f : 1.0f))); // (Soft: the body size, as 0.1.29)
                // FL's Channel rack menu › Options › Channel name alignment › Left (round 190kd): the name from the left edge,
                // as LYNX drew it before 190jp
                const auto left = nameAlignLeft || theme::soft(); // (round 190qw: the Soft look's names start after the strip)
                const auto rightTrim = rightUsed + iconWidth > 0.0f ? rightUsed + iconWidth + 4.0f : left ? 5.0f : 6.0f;
                auto leftTrim = theme::soft() ? 11.0f : left ? 7.0f : 6.0f;
                // round 190rs (G-06, FL 2026 pairs/92b): a channel linked to an instrument track carries a mark left of its
                // name, as FL's (LYNX's own keyboard glyph); an icon of the channel's own wins (it shows at the right)
                if (iconWidth == 0.0f && linkedToInstrumentTrack (row))
                {
                    // (drawn only where the repaint reaches it: a playhead column leaves this static mark alone)
                    if (const auto mark = juce::Rectangle<float> (nameArea.getX() + leftTrim, nameArea.getCentreY() - 6.0f, 12.0f, 12.0f);
                        g.clipRegionIntersects (mark.getSmallestIntegerContainer()))
                        ui::drawTrackIconCached (g, trackicons::Icon::keyboard, mark, (theme::soft() ? textSecondary : onAccent).withAlpha (channel.muted ? 0.45f : 0.85f));
                    leftTrim += 15.0f;
                }
                const auto textArea = nameArea.withTrimmedLeft (leftTrim).withTrimmedRight (rightTrim);
                textcache::drawText (g, theme::fitMiddle (lynx::utf8text::toJuce (channel.name), g.getCurrentFont(), textArea.getWidth()), textArea,
                                     left ? juce::Justification::centredLeft : juce::Justification::centred, false);
                g.setFont (theme::font (theme::type::body));
            }

            // selector: FL's tall slot (round 190io, design190ia FM-13: 12 x 27 with a 2 px outline when selected), here
            // 10 x 24 in the inset colour with a hairline, outlined 2 px in the accent while its channel is selected
            const auto slot = juce::Rectangle<float> ((float) selectLeft() + 1.0f, (float) y + 3.0f, (float) selectWidth - 2.0f, (float) rowHeight - 6.0f);
            // (two filled plates, the rim and the well, from the rounded-rectangle tiles: no stroked path per row)
            theme::fillRoundRect (g, slot, 2.0f, selected ? (hovered (Area::select) ? accentHover : accent) : hovered (Area::select) ? textDisabled : border);
            theme::fillRoundRect (g, slot.reduced (selected ? 2.0f : 1.0f), selected ? 1.0f : 1.5f, bg1);
            const auto pill = slot.reduced (selected ? 3.0f : 2.0f);
            // FL flashes the channel's selector as its note plays (round 170a [SHOT]): the "sound lighting up when it hits"
            // round 190ih: and with every note the channel plays (typing keyboard, MIDI, Piano roll, off-grid notes), bright
            // at note-on, dimmer while held, fading out after the release (FL capture, details190if); orange for a
            // channel locked to a controller ("Receive notes from"; FL's manual: "Orange for locked Channels")
            const auto lit = row < (int) activityLights.size() ? activityLights[(std::size_t) row].level : 0.0f;
            const auto hit = ! channel.muted && channelHitsNow (row);
            if (hit || (! channel.muted && lit > 0.0f))
            {
                const auto top = selected ? 0.75f : 0.9f;
                const auto colour = ! channel.receiveFrom.empty() ? warning : juce::Colours::white;
                theme::fillRoundRect (g, pill, 1.5f, colour.withAlpha (juce::jmax (hit ? top : 0.0f, lit * top)));
            }
        }

        if (! autoRows.empty()) // round 190oo (PAT-7): the automation clip rows' controls and buttons
            paintAutomationButtons (g, column);

        paintLane (g);
        {
            const auto box = racklayout::addChannelBox (nameLeft(), nameWidth, addY, rowHeight);
            const auto addArea = juce::Rectangle<float> ((float) box.x, (float) box.y, (float) box.width, (float) box.height);
            if (g.clipRegionIntersects (addArea.getSmallestIntegerContainer().expanded (1)) || ! ui::paintSavings()) // (round 190ge: a playhead frame repaints the steps only)
            {
                const float dash[] = { 3.0f, 3.0f };
                juce::Path outline, dashed;
                outline.addRoundedRectangle (addArea.reduced (0.5f), theme::radius::md);
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dash, 2);
                const auto addHovered = hoverArea == Area::addRow;
                g.setColour (addHovered ? textSecondary : borderStrong);
                g.fillPath (dashed);
                g.setColour (addHovered ? textPrimary : textSecondary);
                g.setFont (theme::font (theme::type::small));
                textcache::drawText (g, tr ("+ add channel"), addArea.toNearestInt(), juce::Justification::centred);
            }
        }

        if (stickyX > 0) // steps pass under the column: a hairline marks its edge
        {
            g.setColour (border);
            g.fillRect (gridLeft() - 1, 0, 1, getHeight());
        }
    }

    if (! zipLayout.top.empty())
        paintZipStrips (g);

    if (advancedLoopShown())
        paintLoopColumn (g);
    if (rateColumnShown()) // (round 190y6, issue #451)
        paintRateColumn (g);

    if (fileDropRow == newChannelDrop || (fileDropRow >= 0 && fileDropRow < (int) song.channels.size() && isShown (fileDropRow)))
        paintFileDropTarget (g);
}

// --- FL's automation clip channels (round 190oo, design review 2 PAT-7; core/RackAutomation.h) ------------------------
// FL lists every automation clip as a channel of the rack (Thief: "Volume Duck", "GROSS..w Bass", "CRASH REVERB" between
// YELP and "Riser..Metal", design190ia shots/ref/fl-channelrack.png). Here they are rows of their own between the channel
// rows: the channel rows keep their indices, so the selection, the filter groups, the Piano roll's channel, the mixer
// routing and the steps never see them.

void ChannelRackComponent::refreshAutomationRows()
{
    autoRows.clear();
    autoBefore.clear();
    const auto& song = engine.getSong();
    if (song.automations.empty() || ! rackauto::shownUnder (song, filterGroup))
    {
        autoSelected.clear(), autoOnly = false; // (round 190ow)
        return;
    }
    autoRows = rackauto::rows (song);
    if (autoRows.empty())
    {
        autoSelected.clear(), autoOnly = false;
        return;
    }
    // a row inside a zipped strip (round 190mk) goes right below the strip: the strip stays whole
    if (! zipLayout.first.empty())
    {
        const auto count = (int) song.channels.size();
        for (auto& r : autoRows)
            while (r.gap < count && r.gap < (int) zipLayout.first.size() && zipLayout.first[(std::size_t) r.gap] != r.gap)
                ++r.gap;
        std::stable_sort (autoRows.begin(), autoRows.end(), [] (const rackauto::Row& a, const rackauto::Row& b) { return a.gap < b.gap; });
    }
    autoBefore = rackauto::rowsBefore (song, autoRows);
    // (round 190ow: the selection keeps the rows still shown)
    autoSelected.erase (std::remove_if (autoSelected.begin(), autoSelected.end(), [this] (int a) {
                            return std::none_of (autoRows.begin(), autoRows.end(), [a] (const rackauto::Row& r) { return r.automation == a; });
                        }),
                        autoSelected.end());
    if (autoSelected.empty())
        autoOnly = false;
}

int ChannelRackComponent::automationRowTop (int i) const
{
    // the channel rows above its gap (the graph lane and the zipped strips included) and the automation rows before it
    return baseRowY (autoRows[(std::size_t) i].gap) + i * rowHeight;
}

int ChannelRackComponent::automationRowAt (int y) const
{
    for (int i = 0; i < (int) autoRows.size(); ++i)
    {
        const auto top = automationRowTop (i);
        if (y < top)
            return -1; // (top to bottom: the others are lower)
        if (y < top + rowHeight)
            return i;
    }
    return -1;
}

juce::Rectangle<int> ChannelRackComponent::automationRowBounds (int automation) const
{
    for (int i = 0; i < (int) autoRows.size(); ++i)
        if (autoRows[(std::size_t) i].automation == automation)
            return { 0, automationRowTop (i), getWidth(), rowHeight };
    return {};
}

// FL draws an automation clip channel's steps as any channel's (idle: LYNX does not start a clip from steps, the triggered
// playback of details DE-123); the piano roll overview leaves the row empty (a clip has no notes)
void ChannelRackComponent::paintAutomationSteps (juce::Graphics& g, juce::Rectangle<int> clip)
{
    using namespace theme::colour;
    const auto steps = shownSteps(), realSteps = numSteps();
    const auto& song = engine.getSong();
    const auto& pattern = song.activePattern();
    // round 190pb: whole strips only (no step drawn one by one: a ghost step's outline is a stroked path), a whole display
    // scale, the software renderer's exact copies: the row's strips are drawn once into a picture, as they would be into
    // the frame (each strip a tile blitted on the background), and the picture is copied into every automation row that
    // shows only idle strips (rollup 0.1.31 step 7: since round 190ow a row can have steps of its own, a selection lift, a
    // hovered step and playhead hits: such a row is drawn strip by strip below)
    const juce::Image* shared = nullptr;
    const auto s = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto scale = (int) std::round (s);
    const auto w = steps * stepWidth, h = rowHeight - 10;
    const auto stripsFit = stepGroup() >= 4; // (issue #279: x/8, x/16 alternate every 2 / 1 steps: drawn step by step)
    if (stripsFit && ! pianoRollView && ui::paintCache() && realSteps % 8 == 0 && steps % 8 == 0 && steps > 0 && scale >= 1 && scale <= 3
        && std::abs (s - (float) scale) <= 1.0e-4f && bg2.isOpaque() && steps * stepWidth * scale <= 16384
        && dynamic_cast<juce::LowLevelGraphicsSoftwareRenderer*> (&g.getInternalContext()) != nullptr)
    {
        auto key = textcache::detail::mixHash (0x243f6a8885a308d3ull, (std::uint64_t) steps);
        for (const std::uint64_t v : { (std::uint64_t) realSteps, (std::uint64_t) scale, (std::uint64_t) theme::paletteStampNow(), (std::uint64_t) bg2.getARGB() })
            key = textcache::detail::mixHash (key, v);
        for (int start = 0; start < steps; start += 4)
            key = textcache::detail::mixHash (key, (std::uint64_t) stepOffAt (start).getARGB());
        auto& picture = autoStepsPicture;
        if (picture.key != key || ! picture.image.isValid())
        {
            picture.key = key;
            picture.image = juce::Image (juce::Image::RGB, w * scale, h * scale, false, juce::SoftwareImageType());
            juce::Graphics ig (picture.image);
            ig.addTransform (juce::AffineTransform::scale ((float) scale));
            ig.setColour (bg2); // (the rack's background, paint()'s fillAll, under and between the strips)
            ig.fillRect (0, 0, w, h);
            for (int start = 0; start < steps; start += 8)
            {
                const auto first = juce::Rectangle<int> (start * stepWidth + 1, 0, stepWidth - 3, h); // (stepBounds, at the picture's origin)
                if (start + 8 <= realSteps)
                    drawIdleStepStrip (ig, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), bg2);
                else
                    theme::drawStepStripOver (ig, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), true, bg2);
            }
        }
        shared = &picture.image;
    }
    bool lastFromPicture = false;
    for (int i = 0; i < (int) autoRows.size(); ++i)
    {
        const auto y = automationRowTop (i);
        if (y > clip.getBottom() || y + rowHeight < clip.getY())
            continue;
        const auto a = autoRows[(std::size_t) i].automation;
        const auto selected = automationSelected (a);
        if (selected) // (round 190ow: a selected row is lifted as a channel's)
        {
            g.setColour (bg3);
            g.fillRect (0, y + 1, getWidth(), rowHeight - 2);
        }
        if (pianoRollView) // the piano roll overview: the notes as bars (FL's preview of the row's notes)
        {
            const auto span = (double) juce::jmax (1, steps) * ticksPerStep;
            g.setColour (stepNote.withAlpha (0.85f));
            for (const auto& n : pattern.autoNotes)
                if (n.channel == a && ! n.muted && (double) n.start < span)
                {
                    const auto x0 = gridLeft() + (float) ((double) n.start / span * steps * stepWidth);
                    const auto len = n.length > 0 ? (double) n.length : (double) ticksPerStep;
                    const auto nw = juce::jmax (3.0f, (float) (len / span * steps * stepWidth) - 1.0f);
                    g.fillRect (juce::Rectangle<float> (x0, (float) y + rowHeight / 2.0f - 2.0f, nw, 4.0f));
                }
            continue;
        }
        const auto hoveredRow = hoverArea == Area::autoStep && hoverRow == a;
        if (shared != nullptr && ! selected && ! hoveredRow
            && std::none_of (pattern.autoNotes.begin(), pattern.autoNotes.end(), [a] (const auto& n) { return n.channel == a; }))
        {
            g.setColour (juce::Colours::black); // (an image is drawn with the current colour's alpha as its opacity)
            if (scale == 1)
                g.drawImageAt (*shared, gridLeft(), y + 5);
            else
                g.drawImage (*shared, juce::Rectangle<float> ((float) gridLeft(), (float) y + 5.0f, (float) w, (float) h), juce::RectanglePlacement::stretchToFit);
            lastFromPicture = true;
            continue;
        }
        lastFromPicture = false;
        for (int start = 0; start < steps; start += 8)
        {
            const auto first = juce::Rectangle<int> (gridLeft() + start * stepWidth + 1, y + 5, stepWidth - 3, rowHeight - 10); // (stepBounds)
            if (first.getX() + 8 * stepWidth < clip.getX() || first.getX() > clip.getRight())
                continue;
            if (stripsFit && start + 8 <= realSteps)
                drawIdleStepStrip (g, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), bg2);
            else if (stripsFit && start >= realSteps && start + 8 <= steps)
                theme::drawStepStripOver (g, first, stepWidth, stepOffAt (start), stepOffAt (start + 4), true, bg2);
            else
                for (int step = start; step < juce::jmin (start + 8, steps); ++step)
                {
                    const auto r = first.withX (gridLeft() + step * stepWidth + 1);
                    const auto fill = stepOffAt (step);
                    if (step < realSteps)
                    {
                        paintKeycap (g, r, fill, false);
                        continue;
                    }
                    theme::fillRoundRect (g, r.toFloat(), keycapRadius, fill.withMultipliedAlpha (0.35f)); // (a ghost step)
                    g.setColour (fill.brighter (0.25f).withMultipliedAlpha (0.55f));
                    ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
                }
        }
        // round 190ow (DE-123): the steps that start the clip, lit as a channel's (a note longer than a step in the
        // Piano roll's colour), the one under the mouse outlined, a step the playhead plays lit as a hit
        const auto muted = a >= 0 && a < (int) song.automations.size() && song.automations[(std::size_t) a].muted;
        for (const auto& n : pattern.autoNotes)
        {
            if (n.channel != a || n.muted || n.start < 0)
                continue;
            const auto step = (int) (n.start / ticksPerStep);
            if (step >= steps)
                continue;
            const auto r = juce::Rectangle<int> (gridLeft() + step * stepWidth + 1, y + 5, stepWidth - 3, rowHeight - 10);
            if (r.getRight() < clip.getX() || r.getX() > clip.getRight())
                continue;
            const auto onGrid = n.start % ticksPerStep == 0 && (n.length == 0 || n.length == ticksPerStep);
            const auto fill = onGrid ? stepOn : stepNote; // (a muted row keeps its steps lit, as FL draws it: fl-s1-rack.png)
            if (step >= realSteps)
                theme::fillRoundRect (g, r.toFloat(), keycapRadius, fill.withMultipliedAlpha (0.9f));
            else
                paintKeycap (g, r, hoverArea == Area::autoStep && hoverRow == a && hoverStep == step ? fill.brighter (0.15f) : fill, true);
            if (! muted && step == playheadStep && step < realSteps)
                paintStepHit (g, r.toFloat());
        }
        if (hoveredRow && hoverStep >= 0 && hoverStep < steps && paintMode == PaintMode::none)
        {
            const auto r = juce::Rectangle<int> (gridLeft() + hoverStep * stepWidth + 1, y + 5, stepWidth - 3, rowHeight - 10);
            g.setColour (textSecondary.withAlpha (0.7f));
            ui::paths::drawRoundedRectangle (g, r.toFloat().reduced (0.5f), keycapRadius, 1.0f);
        }
    }
    if (lastFromPicture && realSteps < steps) // (the colour the last ghost strip leaves set, as before)
        g.setColour (stepOffAt (steps - 8));
}

// FL's automation clip rows' controls column (round 190pb: each row from its cached picture where the scale is whole)
void ChannelRackComponent::paintAutomationButtons (juce::Graphics& g, juce::Rectangle<int> column)
{
    using namespace theme::colour;
    const auto& song = engine.getSong();
    const auto s = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto scale = (int) std::round (s);
    const auto pictures = ui::paintCache() && scale >= 1 && scale <= 3 && std::abs (s - (float) scale) <= 1.0e-4f && bg2.isOpaque();
    // (the left part of a row is skipped by a playhead frame that only repaints the steps, as the channel rows' is)
    const auto leftPart = column.getX() < selectLeft() || ! ui::paintSavings();
    if (autoRowPictures.size() != autoRows.size())
        autoRowPictures.assign (autoRows.size(), {});
    std::uint64_t common = 0;
    if (pictures)
    {
        // what every row's picture shares: the layout, the palette and the name's font
        const auto font = theme::font (theme::type::body + 1.0f);
        common = 0x9e3779b97f4a7c15ull;
        for (const std::uint64_t v : { (std::uint64_t) scale, (std::uint64_t) theme::paletteStampNow(), (std::uint64_t) nameLeft(), (std::uint64_t) nameWidth,
                                       (std::uint64_t) selectLeft(), (std::uint64_t) gridLeft(), (std::uint64_t) (showMixerSelectors ? 1 : 0),
                                       (std::uint64_t) (nameAlignLeft ? 1 : 0), (std::uint64_t) bg2.getARGB(), (std::uint64_t) bg1.getARGB(),
                                       (std::uint64_t) border.getARGB(), (std::uint64_t) textSecondary.getARGB(), (std::uint64_t) onAccent.getARGB(),
                                       (std::uint64_t) knobArc.getARGB(),
                                       (std::uint64_t) font.getTypefaceName().hashCode64(), (std::uint64_t) font.getTypefaceStyle().hashCode64(),
                                       (std::uint64_t) juce::roundToInt (font.getHeight() * 1000.0f), (std::uint64_t) juce::roundToInt (font.getHorizontalScale() * 1000.0f),
                                       (std::uint64_t) juce::roundToInt (font.getExtraKerningFactor() * 1000.0f), (std::uint64_t) (ui::paintSavings() ? 1 : 0) })
            common = textcache::detail::mixHash (common, v);
    }
    bool drewLeft = false;
    for (int i = 0; i < (int) autoRows.size(); ++i)
    {
        const auto a = autoRows[(std::size_t) i].automation;
        const auto y = automationRowTop (i);
        if (a < 0 || a >= (int) song.automations.size() || y > column.getBottom() || y + rowHeight < column.getY())
            continue;
        if (! pictures)
        {
            if (leftPart)
            {
                paintAutomationButton (g, a, y, true, true);
                drewLeft = true;
            }
            paintAutomationSlot (g, a, y);
            continue;
        }
        // rollup 0.1.31 step 7: the picture also shows round 190ow's live knobs (the clip's range, hover / drag); the mute
        // light, the curve glyph, the name and the selector (selected / hovered / lit by the playhead) are drawn over it
        const auto& automation = song.automations[(std::size_t) a];
        const auto knobState = [&] (Area which) { return (hoverArea == which && hoverRow == a) || (knobDrag == which && knobRow == a); };
        const auto bits = [] (float v) { std::uint32_t u = 0; std::memcpy (&u, &v, sizeof u); return (std::uint64_t) u; };
        auto key = textcache::detail::mixHash (common, (std::uint64_t) automation.colour);
        for (const std::uint64_t v : { (std::uint64_t) (hoverArea == Area::autoName && hoverRow == a ? 1 : 0),
                                       bits (automation.rangeMin), bits (automation.rangeMax),
                                       (std::uint64_t) (knobState (Area::autoMin) ? 1 : 0), (std::uint64_t) (knobState (Area::autoMax) ? 1 : 0) })
            key = textcache::detail::mixHash (key, v);
        key = textcache::detail::mixHash (key, (std::uint64_t) (automation.name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (automation.name)).hashCode64());
        auto& picture = autoRowPictures[(std::size_t) i];
        if (picture.key != key || ! picture.image.isValid())
        {
            picture.key = key;
            picture.image = juce::Image (juce::Image::RGB, gridLeft() * scale, rowHeight * scale, false,
                                        #if JUCE_WINDOWS
                                         juce::NativeImageType()
                                        #else
                                         juce::SoftwareImageType()
                                        #endif
                                         );
            juce::Graphics ig (picture.image);
            ig.addTransform (juce::AffineTransform::scale ((float) scale));
            ig.setColour (bg2); // (the column's background, as paint() fills it under the rows)
            ig.fillRect (0, 0, gridLeft(), rowHeight);
            ig.setFont (g.getCurrentFont());
            paintAutomationButton (ig, a, 0, false, true);
        }
        g.setColour (juce::Colours::black); // (an image is drawn with the current colour's alpha as its opacity)
        if (scale == 1)
            g.drawImageAt (picture.image, 0, y);
        else
            g.drawImage (picture.image, juce::Rectangle<float> (0.0f, (float) y, (float) gridLeft(), (float) rowHeight), juce::RectanglePlacement::stretchToFit);
        if (leftPart)
            paintAutomationButton (g, a, y, true, false);
        drewLeft = drewLeft || leftPart;
        paintAutomationSlot (g, a, y);
    }
    if (drewLeft) // (the font a drawn row leaves, as before)
        g.setFont (theme::font (theme::type::body));
}

// FL's row (fl-channelrack.png rows y 834-894): the mute light (round 190ow: working), the two knobs (FL's MIN / MAX of the
// clip, round 190ow: its range), the curve glyph where the mixer track box is, the button in the clip's colour (FL's grey
// #485156 without one) with the name in white and no icon; the selector's slot is paintAutomationSlot's
void ChannelRackComponent::paintAutomationButton (juce::Graphics& g, int a, int y, bool curves, bool rest)
{
    using namespace theme::colour;
    const auto& automation = engine.getSong().automations[(std::size_t) a];
    // (the parts do not overlap: drawn in two passes, the pixels of one)
    if (curves)
    {
        g.setColour (theme::muteLed (automation.muted)); // (round 190ow: FL's mute light, working)
        ui::paths::fillEllipse (g, juce::Rectangle<float> (9.0f, (float) y + rowHeight / 2.0f - 4.5f, 9.0f, 9.0f));
    }

    if (rest) // round 190ow: FL's MIN / MAX of the clip (its channel's pan / volume knobs)
    {
        const auto knob = [y] (int left) { return juce::Rectangle<float> ((float) left, (float) y, (float) knobWidth, (float) rowHeight).reduced (1.0f, 2.0f); };
        const auto knobHover = [&] (Area which) { return (hoverArea == which && hoverRow == a) || (knobDrag == which && knobRow == a); };
        theme::drawKnob (g, knob (muteWidth), automation.rangeMin, false, knobArc, knobHover (Area::autoMin));
        theme::drawKnob (g, knob (muteWidth + knobWidth), automation.rangeMax, false, knobArc, knobHover (Area::autoMax));
    }

    if (curves && showMixerSelectors) // FL's curve glyph: two small rings joined by a rising line
    {
        const auto box = juce::Rectangle<float> ((float) (muteWidth + 2 * knobWidth + 1), (float) y + 7.0f, (float) routeWidth - 3.0f, (float) rowHeight - 14.0f);
        const auto centre = box.getCentre();
        const juce::Point<float> low (centre.x - 5.0f, centre.y + 3.5f), high (centre.x + 5.0f, centre.y - 3.5f);
        const auto along = (high - low) / low.getDistanceFrom (high) * 2.0f;
        g.setColour (textSecondary.withAlpha (0.75f));
        ui::paths::drawEllipse (g, juce::Rectangle<float> (4.0f, 4.0f).withCentre (low), 1.0f);
        ui::paths::drawEllipse (g, juce::Rectangle<float> (4.0f, 4.0f).withCentre (high), 1.0f);
        ui::paths::drawLine (g, juce::Line<float> (low + along, high - along), 1.0f);
    }
    // (round 190qw: the Soft look's slimmer plate, 20 px in FL's 30 px row)
    const auto nameArea = juce::Rectangle<float> ((float) nameLeft(), (float) y + (theme::soft() ? 5.0f : 3.0f), (float) nameWidth,
                                                  (float) rowHeight - (theme::soft() ? 10.0f : 6.0f));
    if (rest && theme::soft()) // (round 190qw: the Soft look's plate, as the channels' above it)
    {
        const auto own = automation.colour != 0 ? theme::tame (juce::Colour (automation.colour)) : bg6.brighter (0.2f);
        auto plate = hoverArea == Area::autoName && hoverRow == a ? bg5 : bg4;
        if (automation.colour != 0)
            plate = plate.interpolatedWith (own, 0.32f);
        theme::fillRoundRect (g, nameArea, theme::radius::sm, plate);
        theme::fillRoundRect (g, nameArea.withWidth (3.0f).reduced (0.0f, 3.0f).translated (3.0f, 0.0f), 1.5f, own);
    }
    else if (rest)
    {
        auto fill = theme::colourFill (automation.colour != 0 ? juce::Colour (automation.colour) : juce::Colour (0xff485156), 0.42f, 0.58f);
        if (hoverArea == Area::autoName && hoverRow == a)
            fill = fill.brighter (0.12f);
        theme::fillPlate (g, nameArea, theme::radius::sm, fill.withMultipliedBrightness (1.06f), fill.withMultipliedBrightness (0.94f));
    }
    if (! curves) // (the name with the straight parts: a name squeezed to fit is drawn as paths, which depend on where they are drawn)
        return;
    const auto soft = theme::soft(); // (round 190qw: the Soft look's names, as the channels')
    g.setColour ((soft ? textPrimary : onAccent).withAlpha (0.92f));
    g.setFont (theme::font (theme::type::body + (soft ? 0.0f : 1.0f)));
    const auto left = nameAlignLeft || soft;
    const auto textArea = nameArea.withTrimmedLeft (soft ? 11.0f : left ? 7.0f : 6.0f).withTrimmedRight (left ? 5.0f : 6.0f);
    const auto name = automation.name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (automation.name);
    textcache::drawText (g, theme::fitMiddle (name, g.getCurrentFont(), textArea.getWidth()), textArea,
                         left ? juce::Justification::centredLeft : juce::Justification::centred, false);
    g.setFont (theme::font (theme::type::body));
}

// the selector, outlined in the accent while the row is selected (round 190ow), lit while its clip plays from a step; drawn
// straight (it changes with the playhead), over the row's picture
void ChannelRackComponent::paintAutomationSlot (juce::Graphics& g, int a, int y)
{
    using namespace theme::colour;
    const auto& song = engine.getSong();
    const auto& automation = song.automations[(std::size_t) a];
    const auto selected = automationSelected (a);
    const auto hoveredSelect = hoverArea == Area::autoSelect && hoverRow == a;
    const auto slot = juce::Rectangle<float> ((float) selectLeft() + 1.0f, (float) y + 3.0f, (float) selectWidth - 2.0f, (float) rowHeight - 6.0f);
    theme::fillRoundRect (g, slot, 2.0f, selected ? (hoveredSelect ? accentHover : accent) : hoveredSelect ? textDisabled : border);
    theme::fillRoundRect (g, slot.reduced (selected ? 2.0f : 1.0f), selected ? 1.0f : 1.5f, bg1);
    if (! automation.muted && playheadStep >= 0 && playheadStep < numSteps() && song.activePattern().hasAutoStep (a, playheadStep))
        theme::fillRoundRect (g, slot.reduced (selected ? 3.0f : 2.0f), 1.5f, juce::Colours::white.withAlpha (selected ? 0.75f : 0.9f));
}

// Right-click on an automation clip row: what LYNX already does with a clip (the Playlist's automation clip items)
void ChannelRackComponent::showAutomationMenu (int automation)
{
    const auto& song = engine.getSong();
    if (automation < 0 || automation >= (int) song.automations.size())
        return;
    const auto& a = song.automations[(std::size_t) automation];
    const auto gap = rackauto::gapOf (song, a);
    const auto count = (int) song.channels.size();
    juce::PopupMenu menu;
    menu.addSectionHeader (a.name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (a.name));
    menu.addItem (tr ("Edit points..."), [this, automation] { openAutomationEditor (engine, automation); });
    menu.addItem (tr ("Rename and color..."), [this, automation] {
        const auto& s = engine.getSong();
        if (automation >= (int) s.automations.size())
            return;
        const auto& clip = s.automations[(std::size_t) automation];
        showNameAndColourDialog (tr ("Rename automation clip"), lynx::utf8text::toJuce (clip.name), clip.colour,
                                 [this, automation] (const juce::String& name, std::uint32_t colour) {
                                     engine.editSong ([automation, text = name.toStdString(), colour] (Song& edited) {
                                         if (automation < (int) edited.automations.size())
                                         {
                                             edited.automations[(std::size_t) automation].name = text;
                                             edited.automations[(std::size_t) automation].colour = colour;
                                         }
                                     });
                                 });
    });
    menu.addItem (tr ("Mute"), true, a.muted, [this, automation] { toggleAutomationMute (automation); }); // (round 190ow)
    menu.addSeparator();
    menu.addItem (tr ("Move up"), gap > 0, false, [this, automation] { engine.editSong ([automation] (Song& s) { rackauto::moveRow (s, automation, -1); }); });
    menu.addItem (tr ("Move down"), gap < count, false, [this, automation] { engine.editSong ([automation] (Song& s) { rackauto::moveRow (s, automation, 1); }); });
    menu.addSeparator();
    menu.addItem (tr ("Delete automation (all of its clips)"), [this, automation] {
        engine.editSong ([automation] (Song& s) { s.removeAutomation (automation); });
    });
    // round 190yv (a11yKeyboard 4d044a): from the keyboard (Shift+F10 / Menu key) at the row, not the mouse
    menu.showMenuAsync (ui::menukey::place (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition()));
}

// The miniature of a channel's piano-roll notes across its step area (FL shows one once a channel has notes
// that steps can't show); the notes keep their time and length, pitch maps onto the row's height.
void ChannelRackComponent::paintNotePreview (juce::Graphics& g, int row, const Pattern& pattern, std::uint32_t channelColour)
{
    using namespace theme::colour;
    const auto steps = numSteps();
    // (the whole pattern in the visible width when it is longer than the rack shows: FL's complete preview)
    const auto place = previewSpan();
    const auto area = juce::Rectangle<float> ((float) (gridLeft() + place.x) + 1.0f, (float) rowY (row) + 4.0f, (float) place.width - 3.0f,
                                              (float) rowHeight - 8.0f);
    const auto beatWidth = (float) place.width * 4.0f / (float) steps;
    const auto hoveredHere = hoverArea == Area::grid && hoverRow == row;
    theme::fillRoundRect (g, area, theme::radius::sm, hoveredHere ? bg4 : bg1);

    for (int beat = 4; beat < steps; beat += 4) // beat lines, bars a little stronger (bars only once beats crowd)
    {
        if (beat % 16 != 0 && beatWidth < 8.0f)
            continue;
        g.setColour (beat % 16 == 0 ? border.brighter (0.2f) : border);
        g.fillRect (area.getX() + beatWidth * (float) (beat / 4) - 1.5f, area.getY() + 2.0f, 1.0f, area.getHeight() - 4.0f);
    }

    const auto [low, high] = channelKeyRange (pattern, row);
    const auto span = juce::jmax (high - low, 6); // a single key sits mid-row, not on an edge
    const auto lowKey = low - (span - (high - low)) / 2;
    const auto inner = area.reduced (1.0f, 3.0f);
    const auto noteHeight = juce::jlimit (3.0f, 5.0f, inner.getHeight() / (float) (span + 1));
    const auto ticks = (float) (steps * ticksPerStep);
    const auto tint = channelColour != 0 ? theme::tame (juce::Colour (channelColour)).brighter (0.6f) : stepNote;

    // a looping row (round 165f-rack): the notes before the loop point, then their repeats faint; a note of its own past
    // the loop point doesn't play (dim)
    const auto loopTicks = (std::int64_t) loopStepsOf (row) * ticksPerStep;
    const auto patternTicks = (std::int64_t) steps * ticksPerStep;
    for (const auto& n : pattern.notes)
    {
        if (n.channel != row)
            continue;

        const auto pastLoop = loopTicks > 0 && n.start >= loopTicks;
        const auto repeats = loopTicks > 0 && ! pastLoop ? (int) ((patternTicks - n.start + loopTicks - 1) / loopTicks) : 1;
        for (int k = 0; k < repeats; ++k)
        {
            const auto start = n.start + k * loopTicks;
            const auto x = inner.getX() + inner.getWidth() * (float) start / ticks;
            if (x > inner.getRight())
                break;
            const auto w = juce::jmax (2.0f, inner.getWidth() * (float) n.length / ticks - 1.0f);
            const auto y = inner.getBottom() - noteHeight - (inner.getHeight() - noteHeight) * (float) (n.key - lowKey) / (float) span;
            g.setColour (n.muted || pastLoop ? textDisabled.withAlpha (pastLoop ? 0.5f : 1.0f) : k > 0 ? tint.withAlpha (0.4f) : tint);
            g.fillRect (juce::Rectangle<float> (x, y, juce::jmin (w, inner.getRight() - x), noteHeight));
        }
    }

    // round 190mk (DE-33, capture 190mk A2.3; FL's option "Show a mute button on the piano roll preview", on): a round
    // mute button in the preview's middle while it is hovered; a muted channel's preview dims and keeps the crossed icon
    const auto muted = row >= 0 && row < (int) engine.getSong().channels.size() && engine.getSong().channels[(std::size_t) row].muted;
    if (muted)
    {
        g.setColour (bg1.withAlpha (0.55f));
        g.fillRect (area);
    }
    if (previewMuteButton && (hoveredHere || muted))
    {
        const auto b = previewMuteBounds (row).toFloat();
        const auto hot = hoveredHere && b.contains (getMouseXYRelative().toFloat());
        g.setColour (hot ? bg5 : bg3);
        ui::paths::fillEllipse (g, b);
        g.setColour (border);
        ui::paths::drawEllipse (g, b.reduced (0.5f), 1.0f);
        // a speaker: box and cone, then sound waves (on) or a cross (muted)
        const auto c = b.getCentre();
        const auto u = b.getWidth() / 18.0f;
        juce::Path speaker;
        speaker.startNewSubPath (c.x - 5.0f * u, c.y - 2.0f * u);
        speaker.lineTo (c.x - 2.5f * u, c.y - 2.0f * u);
        speaker.lineTo (c.x + 0.5f * u, c.y - 5.0f * u);
        speaker.lineTo (c.x + 0.5f * u, c.y + 5.0f * u);
        speaker.lineTo (c.x - 2.5f * u, c.y + 2.0f * u);
        speaker.lineTo (c.x - 5.0f * u, c.y + 2.0f * u);
        speaker.closeSubPath();
        g.setColour (muted ? textSecondary : textPrimary);
        g.fillPath (speaker);
        if (muted)
        {
            g.drawLine (c.x + 2.0f * u, c.y - 2.5f * u, c.x + 5.5f * u, c.y + 2.5f * u, 1.2f * u);
            g.drawLine (c.x + 2.0f * u, c.y + 2.5f * u, c.x + 5.5f * u, c.y - 2.5f * u, 1.2f * u);
        }
        else
        {
            juce::Path wave;
            wave.addCentredArc (c.x + 0.5f * u, c.y, 3.5f * u, 3.5f * u, 0.0f, 0.6f, 2.55f, true);
            g.strokePath (wave, juce::PathStrokeType (1.1f * u));
        }
    }
}

juce::Rectangle<int> ChannelRackComponent::previewMuteBounds (int row) const
{
    const auto place = previewSpan();
    const auto centre = juce::Point<int> (gridLeft() + place.x + place.width / 2, rowY (row) + rowHeight / 2);
    return juce::Rectangle<int> (18, 18).withCentre (centre);
}

// --- the control contract for the knobs and the route box ----------------------------------------

bool ChannelRackComponent::linkedToInstrumentTrack (int row) const
{
    if (instrumentTrackLinksStamp != engine.getSongStamp())
    {
        const auto& song = engine.getSong();
        instrumentTrackLinksStamp = engine.getSongStamp();
        instrumentTrackLinks.assign (song.channels.size(), 0);
        for (const auto& track : song.playlistTracks)
            if (track.mode == PlaylistTrackMode::instrument && track.channel >= 0 && track.channel < (int) instrumentTrackLinks.size())
                instrumentTrackLinks[(std::size_t) track.channel] = 1;
    }
    return row >= 0 && row < (int) instrumentTrackLinks.size() && instrumentTrackLinks[(std::size_t) row] != 0;
}

ui::ValueSpec ChannelRackComponent::specFor (Area area, int row) const
{
    if (area == Area::autoMin || area == Area::autoMax) // round 190ow: FL's MIN / MAX of an automation clip (`row` = it)
    {
        const auto& song = engine.getSong();
        const auto clip = row >= 0 && row < (int) song.automations.size() && ! song.automations[(std::size_t) row].name.empty()
                              ? lynx::utf8text::toJuce (song.automations[(std::size_t) row].name)
                              : tr ("Automation clip");
        return ui::percentSpec (clip + " - " + (area == Area::autoMin ? tr ("Minimum") : tr ("Maximum")), area == Area::autoMin ? 0.0 : 1.0);
    }
    const auto name = channelName (engine.getSong(), row);

    if (area == Area::pan)
    {
        auto spec = ui::panSpec (name + " - " + tr ("Pan"));
        spec.target = AutomationTarget { AutomationTargetKind::channelPan, row };
        return spec;
    }

    if (area == Area::volume)
    {
        auto spec = ui::percentSpec (name + " - " + tr ("Volume"), 0.78);
        spec.target = AutomationTarget { AutomationTargetKind::channelVolume, row };
        spec.flWheelStep = 0.03; // (round 190td, capture F3: FL's channel volume knob, 3 % a notch, Ctrl 2 %, Shift 6 %)
        spec.flWheelFine = 2.0 / 3.0;
        return spec;
    }

    // route box: the mixer insert, as a number
    ui::ValueSpec spec;
    spec.name = name + " - " + tr ("Target mixer track");
    spec.maximum = maxMixerTracks - 1; // every insert, like FL (round 162: the inserts past the mixer's last one are added)
    spec.interval = 1.0;
    // round 190rs (G-04, queue item 92): the insert's name after its number, so the hint says where the sound goes
    spec.toText = [this] (double v) {
        if (v < 0.5)
            return tr ("Master");
        const auto t = juce::roundToInt (v);
        const auto& mixer = engine.getSong().mixer;
        const auto own = t < (int) mixer.size() ? juce::String (juce::CharPointer_UTF8 (mixer[(std::size_t) t].name.c_str())).trim() : juce::String();
        const auto number = tr ("Insert {0}", { juce::String (t) });
        return own.isEmpty() || own == "Insert " + juce::String (t) || own == number ? number : tr ("Insert {0} · {1}", { juce::String (t), own });
    };
    spec.fromText = [] (const juce::String& t) -> std::optional<double> {
        if (t.trim().startsWithIgnoreCase ("m"))
            return 0.0;
        const auto digits = t.retainCharacters ("0123456789");
        return digits.isEmpty() ? std::nullopt : std::optional<double> (digits.getDoubleValue());
    };
    spec.flWheelStop = (double) mixerops::lastInsert (engine.getSong()); // (round 190tv: FL's Alt+wheel stops at the last insert)
    return ui::digitWheel (spec); // FL's channel rack mixer-track digiwheel (round 168s; its drag and wheel: round 190tv)
}

double ChannelRackComponent::valueOf (Area area, int row) const
{
    if (area == Area::autoMin || area == Area::autoMax) // (round 190ow)
    {
        const auto& song = engine.getSong();
        if (row < 0 || row >= (int) song.automations.size())
            return 0.0;
        return area == Area::autoMin ? song.automations[(std::size_t) row].rangeMin : song.automations[(std::size_t) row].rangeMax;
    }
    const auto& c = engine.getSong().channels[(std::size_t) row];
    return area == Area::pan ? c.pan : area == Area::volume ? c.volume : (double) c.mixerTrack;
}

void ChannelRackComponent::setValue (Area area, int row, double value)
{
    if (area == Area::autoMin || area == Area::autoMax) // (round 190ow: the clip re-ranges, its points stay)
    {
        if (row >= 0 && row < (int) engine.getSong().automations.size())
            engine.editLevels ([row, min = area == Area::autoMin, v = juce::jlimit (0.0f, 1.0f, (float) value)] (Song& s) {
                auto& a = s.automations[(std::size_t) row];
                (min ? a.rangeMin : a.rangeMax) = v;
            });
        return;
    }
    if (row < 0 || row >= (int) engine.getSong().channels.size())
        return;

    // issue #390 (round 190ut): during a drag of a selected channel's knob the other selected channels follow, each by the
    // same amount (the Mixer's faders of a multi-selection move the same way)
    std::vector<std::pair<int, float>> group;
    if (knobDrag == area && knobRow == row && ! knobGroup.empty())
    {
        const auto spec = specFor (area, row);
        knobGroup.follow (value, spec.minimum, spec.maximum, [&group] (int c, double v) { group.push_back ({ c, (float) v }); });
    }
    if (area == Area::pan)
        engine.editLevels ([row, v = (float) value, group] (Song& s) {
            s.channels[(std::size_t) row].pan = v;
            for (const auto& [c, gv] : group)
                if (c < (int) s.channels.size())
                    s.channels[(std::size_t) c].pan = gv;
        });
    else if (area == Area::volume)
        engine.editLevels ([row, v = (float) value, group] (Song& s) {
            s.channels[(std::size_t) row].volume = v;
            for (const auto& [c, gv] : group)
                if (c < (int) s.channels.size())
                    s.channels[(std::size_t) c].volume = gv;
        });
    else if (area == Area::route)
    {
        const auto track = juce::roundToInt (value);
        if (track != engine.getSong().channels[(std::size_t) row].mixerTrack)
            engine.editSong ([row, track] (Song& s) { mixerops::routeChannel (s, row, track); });
    }
}

juce::Rectangle<int> ChannelRackComponent::controlBounds (Area area, int row) const
{
    if (area == Area::autoMin || area == Area::autoMax) // (round 190ow: `row` = the automation)
    {
        const auto r = automationRowBounds (row);
        return { area == Area::autoMin ? muteWidth : muteWidth + knobWidth, r.getY(), knobWidth, rowHeight };
    }
    const auto y = rowY (row);

    switch (area)
    {
        case Area::pan: return { muteWidth, y, knobWidth, rowHeight };
        case Area::volume: return { muteWidth + knobWidth, y, knobWidth, rowHeight };
        case Area::route: return showMixerSelectors ? juce::Rectangle<int> { muteWidth + 2 * knobWidth + 1, y + 7, routeWidth - 3, rowHeight - 14 } : juce::Rectangle<int>();
        case Area::lane:
        {
            const auto lane = laneBounds();
            const auto step = juce::jmax (0, hoverStep);
            return { gridLeft() + step * stepWidth, lane.getY() + 6, stepWidth, lane.getHeight() - 12 };
        }
        default: return {};
    }
}

// Round 191p (a user's video on 0.1.34): two knobs of a row as painted, i.e. where the controls column is once the rack is
// scrolled sideways (the playing step pages a narrow one along). The repaints of a drag and of automation left stickyX
// out, so there the knob stood still until the mouse was released, while its value went on
juce::Rectangle<int> ChannelRackComponent::knobsBounds (Area first, Area second, int row) const
{
    return controlBounds (first, row).getUnion (controlBounds (second, row)).expanded (2).translated (stickyX, 0);
}

void ChannelRackComponent::showTip (Area area, int row, bool transient)
{
    if (area == Area::autoMin || area == Area::autoMax ? row < 0 || row >= (int) engine.getSong().automations.size()
                                                       : row < 0 || row >= (int) engine.getSong().channels.size())
        return;

    const auto spec = specFor (area, row);
    const auto text = spec.text (valueOf (area, row));
    ui::postHint (ui::valueHint (spec, valueOf (area, row), ui::valueGestures()));

    const auto bounds = area == Area::lane ? controlBounds (area, row) : controlBounds (area, row).translated (stickyX, 0);

    if (transient)
        ui::flashValueTip (*this, bounds, text);
    else
        ui::showValueTip (*this, bounds, text);
}

void ChannelRackComponent::setHover (Area area, int row, int step)
{
    if (area == hoverArea && row == hoverRow && step == hoverStep)
        return;

    auto dirty = [this] (Area a, int r) {
        if (a == Area::lane || a == Area::laneLevels)
            repaint (laneBounds());
        else if (a == Area::addRow)
        {
            const auto top = pinnedAddRowTop();
            const auto own = rowBounds ((int) engine.getSong().channels.size());
            repaint (top >= 0 ? own.withY (top) : own);
        }
        else if (isAutomationArea (a)) // (round 190oo: `r` is an automation)
            repaint (automationRowBounds (r));
        else if (r >= 0)
            repaint (rowBounds (r));
    };

    dirty (hoverArea, hoverRow);
    hoverArea = area;
    hoverRow = row;
    hoverStep = step;
    dirty (hoverArea, hoverRow);
}

void ChannelRackComponent::mouseMove (const juce::MouseEvent& e)
{
    int row = 0;
    const auto area = areaAt (e.x, e.y, row);
    // (round 190y6: on a row with its own step length, the step of its own grid)
    const auto step = area == Area::grid ? rowStepAt (row, e.x) : area == Area::lane || area == Area::autoStep ? (e.x - gridLeft()) / stepWidth : -1;
    setHover (area, row, step >= 0 && step < (area == Area::grid ? rowShownSteps (row) : area == Area::autoStep ? shownSteps() : numSteps()) ? step : -1);
    // round 190tb (capture C1): FL's pointers over the rack — the pointing hand on the channel button, the mute LED and the
    // "+" row, the up-down arrow on the mixer track number (drag it to route); the knobs, steps and selectors keep the arrow
    if (! nameDragged && ! autoNameDragged)
        setMouseCursor (area == Area::name || area == Area::mute || area == Area::addRow || area == Area::autoName || area == Area::autoMute
                            ? juce::MouseCursor::PointingHandCursor
                        : area == Area::route ? juce::MouseCursor::UpDownResizeCursor
                                              : juce::MouseCursor::NormalCursor);
}

void ChannelRackComponent::mouseExit (const juce::MouseEvent&)
{
    setHover (Area::none, -1, -1);
}

void ChannelRackComponent::setSwingMixOfSelected (int channel)
{
    const auto& song = engine.getSong();

    if (channel < 0 || channel >= (int) song.channels.size())
        return;

    auto spec = ui::percentSpec (channelName (song, channel) + " - " + tr ("Swing mix"), 1.0);
    const auto rows = engine.getSelectedChannels();
    ui::typeValue (*this, spec, song.channels[(std::size_t) channel].swingMix, [this, rows, channel] (double v) {
        engine.editSong ([rows, channel, v] (Song& s) {
            auto targets = rows;
            if (std::find (targets.begin(), targets.end(), channel) == targets.end())
                targets = { channel };
            for (auto r : targets)
                if (r >= 0 && r < (int) s.channels.size())
                    s.channels[(std::size_t) r].swingMix = (float) v;
        });
    });
}

// --- selection -----------------------------------------------------------------------------------

void ChannelRackComponent::selectRows (std::vector<int> rows, int primary)
{
    // (round 190ow: a channel selection ends an automation row's own; a Ctrl / right click adds to it, clickSelector)
    if (! keepAutoSelection)
        autoSelected.clear();
    autoOnly = false;
    // round 190rz (FL 2026, checked live): with a group filter on, the rack selects only the channels it shows — select
    // all, a Shift range, a drag over the selectors and Up / Down never reach a hidden channel, so Alt+Del, Ctrl+L or a
    // fill can't act on channels the user can't see
    rackfilter::keepShown (engine.getSong(), filterGroup, rows, primary);
    engine.setChannelSelection (std::move (rows), primary);
    repaint();
}

// --- round 190ow (PAT-7 rest, DE-123): the automation clip rows' selection, steps, mute light ------------------------
// FL selects an automation clip channel as any channel: a click on its selector selects it alone, Ctrl+click (or a
// right click) adds or removes it; the selected rows move with Alt+Up / Alt+Down and go with Delete.

void ChannelRackComponent::clickAutomationSelector (int automation, const juce::ModifierKeys& mods)
{
    if (flmods::ctrl (mods) || flmods::popup (mods) || mods.isShiftDown())
    {
        if (const auto it = std::lower_bound (autoSelected.begin(), autoSelected.end(), automation);
            it != autoSelected.end() && *it == automation)
            autoSelected.erase (it);
        else
            autoSelected.insert (it, automation);
        if (autoSelected.empty())
            autoOnly = false;
    }
    else
    {
        autoSelected = { automation };
        autoOnly = true;
    }
    repaint();
}

void ChannelRackComponent::clickAutomationSelectorForSnapshot (int automation, bool add)
{
    clickAutomationSelector (automation, add ? juce::ModifierKeys (juce::ModifierKeys::ctrlModifier | juce::ModifierKeys::commandModifier) : juce::ModifierKeys());
}

// the selected rows one channel row up / down (each passes the channel next to it); false when one is at the end
bool ChannelRackComponent::moveSelectedAutomations (int delta)
{
    const auto& song = engine.getSong();
    const auto count = (int) song.channels.size();
    for (const auto a : autoSelected)
    {
        if (a < 0 || a >= (int) song.automations.size())
            return false;
        const auto gap = rackauto::gapOf (song, song.automations[(std::size_t) a]);
        if ((delta < 0 && gap <= 0) || (delta > 0 && gap >= count))
            return false;
    }
    engine.editSong ([rows = autoSelected, delta] (Song& s) {
        for (const auto a : rows)
            rackauto::moveRow (s, a, delta);
    });
    updateSize();
    repaint();
    return true;
}

void ChannelRackComponent::deleteSelectedAutomations()
{
    if (autoSelected.empty())
        return;
    engine.editSong ([rows = autoSelected] (Song& s) {
        for (auto it = rows.rbegin(); it != rows.rend(); ++it) // (from the last: the indices before stay)
            s.removeAutomation (*it);
    });
    autoSelected.clear();
    autoOnly = false;
    updateSize();
    repaint();
}

void ChannelRackComponent::toggleAutomationMute (int automation)
{
    if (automation >= 0 && automation < (int) engine.getSong().automations.size())
        engine.editSong ([automation] (Song& s) { s.automations[(std::size_t) automation].muted = ! s.automations[(std::size_t) automation].muted; });
}

// a drag over an automation row's steps paints that row only (FL's drag along a channel's steps)
void ChannelRackComponent::applyAutoPaint (const juce::MouseEvent& e)
{
    const auto a = autoPaintRow;
    const auto step = (e.x - gridLeft()) / stepWidth;
    if (a < 0 || a >= (int) engine.getSong().automations.size() || step < 0 || step >= shownSteps() || e.x < stickyX + gridLeft()
        || step == lastPaintedStep)
        return;
    lastPaintedStep = step;
    const auto on = paintMode == PaintMode::add;
    engine.editSong ([a, step, on] (Song& s) {
        auto& p = s.activePattern();
        if (p.hasAutoStep (a, step) != on)
            p.toggleAutoStep (a, step);
        if (on) // (a ghost step: the pattern's set length grows, as a channel's step makes it)
            p.lengthTicks = lengthWithStep (p.lengthTicks, step, ticksPerStep, s.barTicks());
    });
}

void ChannelRackComponent::clickSelector (int row, const juce::ModifierKeys& mods)
{
    ChannelSelection selection;
    selection.rows = engine.getSelectedChannels();
    selection.anchor = selectionAnchor;

    const auto adds = flmods::ctrl (mods) || flmods::popup (mods);
    if (adds && autoOnly) // (round 190ow: the channels were shown as not selected; this one joins the automation rows)
        selection.selectOnly (row);
    else if (mods.isShiftDown())
        selection.extendTo (row);
    else if (adds)
        selection.toggle (row);
    else
        selection.selectOnly (row);

    selectionAnchor = selection.anchor;
    const auto primary = selection.contains (row) ? row : selection.rows.front();
    keepAutoSelection = adds; // (round 190ow)
    selectRows (selection.rows, primary);
    keepAutoSelection = false;
}

void ChannelRackComponent::selectRelative (int delta, bool extend)
{
    const auto count = (int) engine.getSong().channels.size();

    if (count == 0)
        return;

    auto row = juce::jlimit (0, count - 1, engine.getSelectedChannel() + delta);
    // round 190rz: Up / Down step over the channels a group filter hides (FL: the rack moves between the shown rows)
    while (! isShown (row) && row + (delta < 0 ? -1 : 1) >= 0 && row + (delta < 0 ? -1 : 1) < count)
        row += delta < 0 ? -1 : 1;
    if (! isShown (row))
        return;

    if (extend)
    {
        ChannelSelection selection;
        selection.anchor = selectionAnchor;
        selection.extendTo (row);
        selectRows (selection.rows, row);
    }
    else
    {
        selectionAnchor = row;
        selectRows ({ row }, row);
    }
    revealRow (row); // (round 192c: the keys walked out of the view)
}

void ChannelRackComponent::selectAll()
{
    ChannelSelection selection;
    selection.selectAll ((int) engine.getSong().channels.size());
    selectRows (selection.rows, engine.getSelectedChannel());
}

bool ChannelRackComponent::moveSelected (int delta)
{
    if (autoOnly && ! autoSelected.empty()) // round 190ow: the selected automation clip rows
        return moveSelectedAutomations (delta);
    auto rows = engine.getSelectedChannels();
    const auto primary = engine.getSelectedChannel();
    const auto primaryIndex = (int) (std::find (rows.begin(), rows.end(), primary) - rows.begin());
    bool moved = false;
    std::vector<int> after;

    // round 190oo (PAT-7): FL moves channels past an automation clip channel as past any channel: an automation clip row
    // right next to the selected block goes to its other side, the channels keep their rows (core/RackAutomation.h)
    if (! autoRows.empty())
        if (const auto pass = rackauto::passFor (engine.getSong(), rows, delta); pass.first >= 0)
        {
            engine.editSong ([pass] (Song& s) {
                if (pass.first < (int) s.automations.size())
                    s.automations[(std::size_t) pass.first].rackSlot = pass.second;
            });
            updateSize();
            repaint();
            return true;
        }

    engine.editSongStructural ([&] (Song& s) {
        after = rows;
        moved = moveChannels (s, after, delta);
    });

    if (! moved)
        return false;

    const auto newPrimary = primaryIndex < (int) after.size() ? after[(std::size_t) primaryIndex] : after.front();
    openEditorRow = -1;
    selectionAnchor = juce::jlimit (0, (int) engine.getSong().channels.size() - 1, selectionAnchor + delta);
    selectRows (after, newPrimary);
    revealRow (newPrimary); // (round 192c: the keys, and a drag at the view's edge)
    return true;
}

void ChannelRackComponent::cloneSelected()
{
    auto rows = engine.getSelectedChannels();
    std::vector<int> clones;

    engine.editSong (undonames::Action::channelClone, [&] (Song& s) { // (round 190td: FL's "clone channel(s)")
        // from the bottom up, so earlier clones don't shift the rows still to clone
        for (auto it = rows.rbegin(); it != rows.rend(); ++it)
            cloneChannel (s, *it);
    });

    // each clone sits right below its original: original i (sorted) ends at rows[i] + i, its clone one below
    for (std::size_t i = 0; i < rows.size(); ++i)
        clones.push_back (rows[i] + (int) i + 1);

    if (! clones.empty())
    {
        selectRows (clones, clones.front());
        revealRow (clones.front());
    }
}

void ChannelRackComponent::deleteSelected()
{
    // round 190ow: the selected automation clip rows go too (FL deletes the selected channels, automation clips included)
    // round 190rw (Q1): automation rows and channels together are one undo step (they were two)
    const AudioEngine::UndoGesture deleteStarts (engine, AudioEngine::UndoGesture::begin);
    const struct DeleteEnds
    {
        AudioEngine& e;
        ~DeleteEnds() { const AudioEngine::UndoGesture ends (e, AudioEngine::UndoGesture::end); }
    } deleteEnds { engine };
    const auto onlyAutomations = autoOnly;
    deleteSelectedAutomations();
    if (onlyAutomations)
        return;
    const auto rows = engine.getSelectedChannels();
    const auto count = (int) engine.getSong().channels.size();

    if (rows.empty() || (int) rows.size() >= count) // at least one channel stays
        return;

    for (auto r : rows)
        closeEditor (r);

    engine.backupBeforeEdit (false); // round 190yw: FL's backup first (a deletion: FUN_01004a60 -> FUN_011ff450 (2))
    engine.editSong ([rows] (Song& s) { removeChannels (s, rows); });
    openEditorRow = -1;
    const auto row = juce::jlimit (0, juce::jmax (0, (int) engine.getSong().channels.size() - 1), rows.front());
    selectRows ({ row }, row);
}

void ChannelRackComponent::sendSelectedToInserts()
{
    const auto rows = engine.getSelectedChannels();
    engine.editSong ([rows] (Song& s) { sendChannelsToFreeInserts (s, rows); });
}

void ChannelRackComponent::toggleMute (int channel)
{
    if (channel >= 0 && channel < (int) engine.getSong().channels.size())
        engine.editSong ([channel] (Song& s) { s.channels[(std::size_t) channel].muted = ! s.channels[(std::size_t) channel].muted; });
}

void ChannelRackComponent::toggleSoloLock (int channel)
{
    if (channel >= 0 && channel < (int) engine.getSong().channels.size())
        engine.editSong ([channel] (Song& s) { s.channels[(std::size_t) channel].soloLock = ! s.channels[(std::size_t) channel].soloLock; });
}

void ChannelRackComponent::solo (int row)
{
    if (row < 0 || row >= (int) engine.getSong().channels.size())
        return;

    // only this channel plays (the channels with "Lock active/mute state" keep theirs); repeating on the soloed channel
    // unmutes them (FL's channel solo, REA_rodada167l §5)
    // (round 190bx: FL's General › "Restore previous state after solo" — the un-solo then puts back the mute switches
    // from before the solo; core/FlSettings.h)
    engine.editSong ([row] (Song& s) {
        noteedit::soloChannel (s, row, &flsettings::channelSoloMemory(), flsettings::options().restoreStateAfterSolo.load());
    });
}

// --- channel editors ---------------------------------------------------------------------------

bool ChannelRackComponent::isEditorOpen (int channel)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return false;

    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::plugin)
    {
        if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
            return PluginWindows::isOpen (plugin->getInstance());
        return false;
    }

    return isChannelSettingsOpen (channel);
}

void ChannelRackComponent::closeEditor (int channel)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return;

    if (engine.getSong().channels[(std::size_t) channel].instrument == InstrumentKind::plugin)
    {
        if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
            PluginWindows::close (plugin->getInstance());
    }
    else
        closeChannelSettings (channel);
}

// --- Freeze (round 190ay) -----------------------------------------------------------------------------------------------

ui::Hint ChannelRackComponent::getChannelHintForSnapshot (int channel)
{
    return hintAt ({ stickyX + nameLeft() + nameWidth / 2, rowY (channel) + rowHeight / 2 });
}

juce::String ChannelRackComponent::frozenHint (int channel)
{
    if (engine.frozenAudioMissing (channel))
        return tr ("Frozen, but its audio files are missing: the instrument plays instead.  [RMB] Re-freeze or Unfreeze");
    if (engine.freezeOutOfDate (channel))
        return tr ("Frozen, out of date (changed since the freeze): the old audio plays.  [RMB] Re-freeze"); // (round 190bj: shorter, the action fits the bar)
    return tr ("Frozen: its rendered audio plays and its instrument is unloaded (no CPU, no RAM).  [RMB] Unfreeze to edit");
}

bool ChannelRackComponent::refuseFrozenEdit (int channel)
{
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size() || ! song.channels[(std::size_t) channel].freeze.on())
        return false;
    ui::postNotice ({ tr ("{0} is frozen: Unfreeze to edit ([RMB] on the channel, Unfreeze)", { channelName (song, channel) }), {} }, 3000);
    return true;
}

void ChannelRackComponent::freezeChannels (std::vector<std::uint64_t> uids)
{
    // round 190bj (QA: "Freeze selected channels" stopped at the first channel that can't be frozen with "Can't freeze
    // this channel", not saying which): with several, the ones that can't are named with their reason and the others
    // are frozen, as the selection's Unfreeze treats each channel on its own
    if (uids.size() > 1)
    {
        const auto& song = engine.getSong();
        juce::StringArray refused;
        std::vector<std::uint64_t> go;
        for (const auto uid : uids)
        {
            const auto it = std::find_if (song.channels.begin(), song.channels.end(), [uid] (const ChannelDef& c) { return c.uid == uid && uid != 0; });
            if (it == song.channels.end())
                continue;
            if (const auto why = freezeRefusal (engine, (int) (it - song.channels.begin())); why.isNotEmpty())
                refused.add (lynx::utf8text::toJuce (it->name) + ": " + why);
            else
                go.push_back (uid);
        }
        if (! refused.isEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Some selected channels can't be frozen: see why below"),
                                                    refused.joinIntoString ("\n\n")
                                                        + (go.empty() ? juce::String() : "\n\n" + tr ("The other selected channels are frozen.")));
        uids = std::move (go);
    }
    while (! uids.empty())
    {
        const auto uid = uids.front();
        uids.erase (uids.begin());
        const auto& channels = engine.getSong().channels;
        const auto it = std::find_if (channels.begin(), channels.end(), [uid] (const ChannelDef& c) { return c.uid == uid && uid != 0; });
        if (it == channels.end())
            continue;
        const auto channel = (int) (it - channels.begin());
        if (openEditorRow == channel) // (freezeChannel closes the channel's windows)
            openEditorRow = -1;
        freezeChannel (engine, channel, [safe = juce::Component::SafePointer<ChannelRackComponent> (this), uids] (bool ok) {
            if (safe == nullptr)
                return;
            safe->repaint();
            if (ok && ! uids.empty()) // (a refusal or Cancel stops the rest)
                safe->freezeChannels (uids);
        });
        return;
    }
}

void ChannelRackComponent::toggleEditor (int channel, bool keepOthers)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return;
    if (refuseFrozenEdit (channel)) // (its instrument is not loaded: there is nothing to show or change)
        return;

    const auto kind = engine.getSong().channels[(std::size_t) channel].instrument;

    if (kind == InstrumentKind::patcher) // its node graph editor (REA_rodada141)
    {
        if (PatcherWindows::isChannelOpen (channel))
            PatcherWindows::closeChannel (channel);
        else
            PatcherWindows::openChannel (engine, channel);
        return;
    }
    // built-in drums and audio clips have no instrument page: as in FL, the click opens their channel window anyway
    // (header + Misc tab — levels, polyphony, cut groups, arpeggiator), as the hint says; it only selected (round 165q)

    if (isEditorOpen (channel))
    {
        closeEditor (channel);
        if (openEditorRow == channel)
            openEditorRow = -1;
        return;
    }

    if (! keepOthers && ! keepEditorsOpen && openEditorRow != channel)
        closeEditor (openEditorRow);

    if (kind == InstrumentKind::plugin)
        openPluginWindow (channel);
    else
        openChannelSettings (engine, channel);

    openEditorRow = channel;
}

// --- step graph lanes (docs/WORKFLOW_FL.md P2, C4) --------------------------------------------------

juce::Rectangle<int> ChannelRackComponent::levelButtonBounds (int tab) const
{
    const auto lane = laneBounds();
    const auto width = (gridLeft() - 24) / 3;
    return { 12 + (tab % 3) * width, lane.getY() + 6 + (tab / 3) * 22, width - 4, 19 };
}

void ChannelRackComponent::paintLane (juce::Graphics& g)
{
    using namespace theme::colour;
    const auto lane = laneBounds();

    if (lane.isEmpty() || ! g.getClipBounds().intersects (lane))
        return;

    const auto& song = engine.getSong();
    const auto& pattern = song.activePattern();
    const auto channel = graphRow();
    const auto level = (notetools::Level) graphLevel;

    g.setColour (bg0);
    g.fillRect (lane);
    g.setColour (border);
    g.drawHorizontalLine (lane.getY(), 0.0f, (float) getWidth());
    g.drawHorizontalLine (lane.getBottom() - 1, 0.0f, (float) getWidth());

    // FL's nine lanes in FL's order (issue #208); like FL, a narrow tab takes the shorter name
    for (int tab = 0; tab < notetools::stepLevelCount; ++tab)
    {
        const auto l = (int) notetools::stepLevel (tab);
        const auto r = levelButtonBounds (tab).toFloat();
        theme::fillRoundRect (g, r, theme::radius::sm, l == graphLevel ? accent : bg4);
        g.setColour (l == graphLevel ? onAccent : textSecondary);
        const auto font = theme::font (theme::type::caption, l == graphLevel);
        g.setFont (font);
        auto name = tr (notetools::stepLevelName (tab, 2));
        for (int size = 1; size >= 0 && juce::GlyphArrangement::getStringWidth (font, name) > r.getWidth() - 6.0f; --size)
            name = tr (notetools::stepLevelName (tab, size));
        textcache::drawFittedText (g, name, r.toNearestInt(), juce::Justification::centred, 1, 1.0f);
    }

    g.setColour (textDisabled);
    g.setFont (theme::font (theme::type::caption));
    textcache::drawFittedText (g, tr ("Drag: set  ·  Ctrl+drag: scale all  ·  Right-drag: ramp  ·  Alt+click: reset"),
                      juce::Rectangle<int> (12, lane.getBottom() - 20, gridLeft() - 24, 16), juce::Justification::centredLeft, 1, 1.0f);

    const auto top = (float) lane.getY() + 6.0f, bottom = (float) lane.getBottom() - 6.0f;
    const auto bipolar = notetools::graphIsBipolar (graphLevel);
    const auto base = bipolar ? (top + bottom) * 0.5f : bottom;

    if (level == notetools::Level::notePitch) // FL's piano-roll rows: the black keys darker, the C rows named
    {
        const auto [lo, hi] = pitchLaneKeys();
        const auto rowH = (bottom - top) / (float) (hi - lo + 1);
        for (int key = lo; key <= hi; ++key)
        {
            const auto y = bottom - (float) (key - lo + 1) * rowH;
            if (juce::MidiMessage::isMidiNoteBlack (key))
            {
                g.setColour (bg1);
                g.fillRect (juce::Rectangle<float> ((float) gridLeft(), y, (float) (numSteps() * stepWidth), rowH));
            }
            if (key % 12 == 0 && rowH * 3.0f >= 9.0f)
            {
                g.setColour (textDisabled);
                g.setFont (theme::font (theme::type::caption));
                textcache::drawText (g, juce::String (notetools::levelText (level, (float) key / 127.0f)),
                                     juce::Rectangle<int> (gridLeft() + 2, (int) (y + rowH - 10.0f), 28, 10), juce::Justification::bottomLeft);
            }
        }
    }

    for (int step = 0; step < numSteps(); ++step)
    {
        const auto x = (float) (gridLeft() + step * stepWidth + 1);
        const auto w = (float) stepWidth - 3.0f;

        if (step % 4 == 0 && step > 0)
        {
            g.setColour (step % 16 == 0 ? gridBar : gridBeat);
            g.drawVerticalLine ((int) x - 2, top, bottom);
        }

        if (hoverArea == Area::lane && hoverStep == step)
        {
            g.setColour (bg3);
            g.fillRect (juce::Rectangle<float> (x, top, w, bottom - top));
        }

        const auto notes = notesInStep (pattern, channel, step);

        if (notes.empty())
        {
            g.setColour (stepOffAt (step));
            g.fillRect (x + w * 0.5f - 1.0f, base - 1.0f, 2.0f, 2.0f);
            continue;
        }

        const auto& first = pattern.notes[(std::size_t) notes.front()];
        if (level == notetools::Level::notePitch) // FL: a block at the step's key, named
        {
            const auto [lo, hi] = pitchLaneKeys();
            const auto rowH = (bottom - top) / (float) (hi - lo + 1);
            const auto block = juce::Rectangle<float> (x + 1.0f, bottom - (float) (first.key - lo + 1) * rowH, w - 2.0f, juce::jmax (3.0f, rowH));
            g.setColour (info.withAlpha (0.85f));
            ui::paths::fillRoundedRectangle (g, block, 1.5f);
            if (block.getHeight() >= 9.0f && block.getWidth() >= 14.0f)
            {
                g.setColour (bg0);
                g.setFont (theme::font (theme::type::caption));
                textcache::drawFittedText (g, juce::String (notetools::levelText (level, (float) first.key / 127.0f)), block.toNearestInt(),
                                           juce::Justification::centred, 1, 1.0f);
            }
            continue;
        }
        if (level == notetools::Level::repeat) // FL: a block at the rate's height, a line for each extra strike in a step
        {
            if (first.repeat <= 7)
                continue; // (no second strike inside a step: FL draws nothing)
            const auto rowH = (bottom - top) / 8.0f;
            const auto block = juce::Rectangle<float> (x + 1.0f, bottom - (float) (first.repeat - 6) * rowH, w - 2.0f, rowH);
            g.setColour (info.withAlpha (0.85f));
            ui::paths::fillRoundedRectangle (g, block, 1.5f);
            const auto strikes = noterepeat::strikeCount (first, ticksPerStep);
            g.setColour (bg0.withAlpha (0.55f));
            for (int k = 1; k < strikes; ++k)
                g.fillRect (block.getX() + 3.0f, block.getY() + block.getHeight() * (float) k / (float) strikes - 0.5f, block.getWidth() - 6.0f, 1.0f);
            continue;
        }
        const auto v = notetools::levelValue (first, level);
        const auto y = bottom - v * (bottom - top);
        g.setColour ((graphLevel == (int) notetools::Level::velocity ? accent : info).withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (x + 2.0f, juce::jmin (y, base), w - 4.0f, juce::jmax (2.0f, std::abs (base - y))));
        g.setColour (textPrimary);
        g.fillRect (x + 1.0f, y - 1.0f, w - 2.0f, 2.0f);
    }

    if (bipolar)
    {
        g.setColour (gridBar);
        g.drawHorizontalLine ((int) base, (float) gridLeft(), (float) getWidth());
    }
}

// FL's Note pitch lane is a small piano roll (issue #208, FL 2026 shot fl-note): the keys from a little below the
// channel's lowest step to a little above its highest (two octaves at least), each step a block at its key
std::pair<int, int> ChannelRackComponent::pitchLaneKeys() const
{
    const auto& pattern = engine.getSong().activePattern();
    const auto channel = graphRow();
    int lo = 127, hi = 0;
    for (const auto& n : pattern.notes)
        if (n.channel == channel)
            lo = juce::jmin (lo, n.key), hi = juce::jmax (hi, n.key);
    if (lo > hi)
        lo = hi = 60;
    const auto middle = (lo + hi) / 2;
    lo = juce::jmin (lo - 2, middle - 12);
    hi = juce::jmax (hi + 2, middle + 12);
    if (lo < 0)
        hi -= lo, lo = 0;
    if (hi > 127)
        lo = juce::jmax (0, lo - (hi - 127)), hi = 127;
    return { lo, hi };
}

float ChannelRackComponent::laneValueAt (int y) const
{
    const auto lane = laneBounds();
    const auto top = (float) lane.getY() + 6.0f, bottom = (float) lane.getBottom() - 6.0f;
    const auto t = juce::jlimit (0.0f, 1.0f, (bottom - (float) y) / juce::jmax (1.0f, bottom - top));
    const auto level = (notetools::Level) graphLevel;
    if (level == notetools::Level::notePitch) // (the key row under the mouse)
    {
        const auto [lo, hi] = pitchLaneKeys();
        return (float) juce::jlimit (0, 127, lo + (int) std::floor (t * (float) (hi - lo + 1))) / 127.0f;
    }
    if (level == notetools::Level::repeat) // FL's lane: 1/16 (one strike a step) at the bottom .. 1/64 triplet at the top
    {
        const auto index = juce::jlimit (7, noterepeat::rateCount, 7 + (int) std::floor (t * 8.0f));
        return index <= 7 ? 0.0f : (float) index / (float) noterepeat::rateCount;
    }
    return t;
}

juce::Point<int> ChannelRackComponent::laneSpotForSnapshot (int step, float value) const
{
    const auto lane = laneBounds();
    const auto top = (float) lane.getY() + 6.0f, bottom = (float) lane.getBottom() - 6.0f;
    return { gridLeft() + step * stepWidth + stepWidth / 2, juce::roundToInt (bottom - value * (bottom - top)) };
}

void ChannelRackComponent::setLaneValue (int step, float value)
{
    const auto channel = graphRow();
    const auto level = (notetools::Level) graphLevel;
    engine.editSong (undonames::Action::stepEdit, [channel, step, value, level] (Song& s) {
        auto& p = s.activePattern();
        for (auto i : notesInStep (p, channel, step))
            notetools::setLevelValue (p.notes[(std::size_t) i], level, value);
        if (level == notetools::Level::shift) // (Shift moves the notes inside their step)
            p.sortNotes();
    });
}

void ChannelRackComponent::applyLane (const juce::MouseEvent& e)
{
    const auto steps = numSteps();
    const auto step = juce::jlimit (0, steps - 1, (e.x - gridLeft()) / stepWidth);
    const auto value = laneValueAt (e.y);

    if (laneScaleBase >= 0.0f) // round 190lx (DE-31): Ctrl scales every column (bipolar lanes about their centre)
    {
        const auto level = graphLevel;
        const auto centre = notetools::graphIsBipolar (level) ? 0.5f : 0.0f;
        const auto from = laneScaleBase - centre, to = value - centre;
        const auto k = std::abs (from) > 1.0e-4f ? to / from : 0.0f;
        const auto offset = std::abs (from) > 1.0e-4f ? 0.0f : to - from; // (a column at the centre: they move with it)
        engine.editSong ([=, items = laneScaleFrom] (Song& s) {
            auto& p = s.activePattern();
            for (const auto& [i, v0] : items)
                if (i < p.notes.size())
                    notetools::setGraphValue (p.notes[i], level, centre + (v0 - centre) * k + offset, ticksPerStep);
        });
        return;
    }

    if (e.mods.isRightButtonDown()) // a straight ramp from the press to here
    {
        const auto from = juce::jmin (laneDownStep, step), to = juce::jmax (laneDownStep, step);
        const auto channel = graphRow();
        const auto level = (notetools::Level) graphLevel;
        const auto v0 = laneDownStep <= step ? laneDownValue : value, v1 = laneDownStep <= step ? value : laneDownValue;
        engine.editSong ([=] (Song& s) {
            auto& p = s.activePattern();
            for (int st = from; st <= to; ++st)
            {
                const auto t = to > from ? (float) (st - from) / (float) (to - from) : 0.0f;
                for (auto i : notesInStep (p, channel, st))
                    notetools::setLevelValue (p.notes[(std::size_t) i], level, v0 + (v1 - v0) * t);
            }
            if (level == notetools::Level::shift)
                p.sortNotes();
        });
        return;
    }

    setLaneValue (step, value);
}

void ChannelRackComponent::setPianoRollView (bool on)
{
    if (pianoRollView == on)
        return;
    pianoRollView = on;
    repaint();

    if (onFilterChanged) // the title's switches follow
        onFilterChanged();
}

void ChannelRackComponent::toggleGraphLanes()
{
    graphLanes = ! graphLanes;
    updateSize();
    repaint();

    if (onFilterChanged) // the title's graph switch follows
        onFilterChanged();
}

// --- fills, rotation and organisation ------------------------------------------------------------

void ChannelRackComponent::rotateSelected (int steps)
{
    const auto rows = engine.getSelectedChannels();
    engine.editSong ([rows, steps] (Song& s) {
        auto& p = s.activePattern();
        const auto length = patternSteps (s, p);
        for (auto r : rows) // (round 190y6: a row with its own step length rotates on its own grid)
        {
            const auto unit = rowgrid::stepTicks (s, r);
            rotateSteps (p, r, steps, (int) (((std::int64_t) length * ticksPerStep + unit - 1) / unit), unit);
        }
    });
}

void ChannelRackComponent::copySelected()
{
    const auto& song = engine.getSong();
    stepClipboard = copyChannelSteps (song.activePattern(), engine.getSelectedChannels(), (int) song.channels.size());
    if (windowclip::enabled() && ! stepClipboard.empty()) // (issue #232, round 190nz: and to another LYNX SHARE window)
    {
        crossclipboard::Payload copy;
        copy.kind = crossclipboard::Kind::steps;
        copy.steps = stepClipboard;
        windowclip::publish (std::move (copy));
    }
    osclip::noteOwnCopy(); // (issue #366, round 190tp)
}

void ChannelRackComponent::copyChannels()
{
    const auto rows = engine.getSelectedChannels();
    if (rows.empty())
        return;
    auto fragment = crosspaste::channelsFragment (engine.getSong(), rows);
    auto sorted = rows;
    std::sort (sorted.begin(), sorted.end());
    sorted.erase (std::unique (sorted.begin(), sorted.end()), sorted.end());
    for (std::size_t i = 0; i < sorted.size() && i < fragment.channels.size(); ++i)
        windowclip::captureChannel (engine, sorted[i], fragment.channels[i]); // (the plugins' settings as they are now)
    copiedChannels = fragment;
    crossclipboard::Payload copy;
    copy.kind = crossclipboard::Kind::channels;
    copy.fragment = std::move (fragment);
    windowclip::publish (std::move (copy));
    ui::postHint ({ copiedChannels.channels.size() > 1 ? tr ("Copied {0} channels", { juce::String ((int) copiedChannels.channels.size()) })
                                                       : tr ("Copied the channel") },
                  2000);
}

bool ChannelRackComponent::canPasteChannels()
{
    return ! copiedChannels.channels.empty() || windowclip::hasIncoming (crossclipboard::Kind::channels);
}

void ChannelRackComponent::pasteChannels()
{
    const auto incoming = windowclip::incoming (crossclipboard::Kind::channels);
    const auto& fragment = incoming ? incoming->fragment : copiedChannels;
    if (fragment.channels.empty())
        return;
    const auto rows = engine.getSelectedChannels();
    const auto at = rows.empty() ? (int) engine.getSong().channels.size() : *std::max_element (rows.begin(), rows.end()) + 1;
    std::vector<int> added;
    engine.editSong ([&] (Song& s) { added = crosspaste::importChannels (s, fragment, at); });
    if (! added.empty())
    {
        selectRows (added, added.front());
        revealRow (added.front());
    }
    if (incoming)
        ui::postHint ({ windowclip::pastedFrom (*incoming) }, 2500);
}

void ChannelRackComponent::cutSelected()
{
    copySelected();
    const auto rows = engine.getSelectedChannels();
    const auto& song = engine.getSong();
    auto copy = song.activePattern();
    if (clearChannelSteps (copy, rows)) // (nothing to cut: no undo step)
        engine.editSong ([rows] (Song& s) { clearChannelSteps (s.activePattern(), rows); });
}

void ChannelRackComponent::pasteSelected()
{
    // issue #232 (round 190nz): steps copied in another LYNX SHARE window
    if (auto incoming = windowclip::incoming (crossclipboard::Kind::steps); incoming && ! incoming->steps.empty())
        stepClipboard = std::move (incoming->steps);
    if (stepClipboard.empty() || engine.getSelectedChannels().empty())
        return;
    engine.editSong ([rows = engine.getSelectedChannels(), clip = stepClipboard] (Song& s) {
        pasteChannelSteps (s.activePattern(), clip, rows, (int) s.channels.size());
    });
}

void ChannelRackComponent::fillSelected (int every)
{
    const auto rows = engine.getSelectedChannels();
    engine.editSong ([rows, every] (Song& s) {
        auto& p = s.activePattern();
        const auto length = patternSteps (s, p);
        for (auto r : rows)
            if (r < (int) s.channels.size()) // (audio clip channels too: they show their steps, round 190io)
            {
                const auto unit = rowgrid::stepTicks (s, r); // (round 190y6: on the row's own grid)
                fillEverySteps (p, r, every, (int) (((std::int64_t) length * ticksPerStep + unit - 1) / unit), 0, unit);
            }
    });
}

void ChannelRackComponent::sortChannels (ChannelSort by)
{
    engine.editSong ([by] (Song& s) { permuteChannels (s, channelSortOrder (s, by)); });
    openEditorRow = -1;
    selectRows ({ 0 }, 0);
}

void ChannelRackComponent::selectUnused()
{
    const auto unused = unusedChannels (engine.getSong());

    if (unused.empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Select unused channels"),
                                                tr ("Every channel is used by a pattern or a Playlist clip."));
        return;
    }

    selectRows (unused, unused.front());
}

int ChannelRackComponent::createLayerWithSelected()
{
    auto selected = engine.getSelectedChannels();
    selected.erase (std::remove_if (selected.begin(), selected.end(), [this] (int c) { return c < 0 || c >= (int) engine.getSong().channels.size(); }), selected.end());
    if (selected.empty())
        return -1;
    ChannelDef c;
    c.name = "Layer";
    c.instrument = InstrumentKind::layer;
    if (filterGroup >= 0) // (a new channel joins the group shown, as addChannel)
        c.group = filterGroup;
    const auto at = *std::max_element (selected.begin(), selected.end()) + 1;
    int index = -1;
    engine.editSong ([&] (Song& s) {
        c.mixerTrack = newChannelInsert (s, layoutstyle::current());
        index = insertChannel (s, at, c); // (the selected channels all sit before it: their indices stay)
        layer::setChildren (s, index, selected);
    });
    selectionAnchor = index;
    selectRows ({ index }, index);
    revealRow (index);
    return index;
}

int ChannelRackComponent::addChannel (ChannelDef c, bool openEditor, int insert)
{
    int index = 0;
    if (filterGroup >= 0 && c.group < 0) // a new channel joins the group shown (FL)
        c.group = filterGroup;
    // round 190ok (D2): Settings › Audio › "Smart disable for new instrument plugins" (LYNX extra; FL's default: off)
    if (c.instrument == InstrumentKind::plugin && flsettings::options().smartDisableNewPlugins.load())
        c.setSmartDisable (true);
    // (round 190rs D-3: no insert asked for = where a channel added to the rack goes in this layout, the Master in Pattern)
    if (! engine.editSongOrCancel ([&] (Song& s) { index = addChannelRouted (s, c, insert >= 0 ? insert : newChannelInsert (s, layoutstyle::current())); }))
        return -1; // (round 192a: the user did not want to wait for the plugin)
    selectionAnchor = index;
    selectRows ({ index }, index);
    revealRow (index); // (round 192c: the "+" is in view now while the end of the list is not)

    if (openEditor && c.instrument == InstrumentKind::plugin)
    {
        openPluginWindow (index);
        openEditorRow = index;
    }
    else if (openEditor && natives::instrumentEngine (c.instrument) != nullptr) // an FL engine: its editor (round 142)
        openChannelSettings (engine, index);

    return index;
}

bool ChannelRackComponent::loadSampleIntoSelected (const juce::File& file)
{
    const auto row = engine.getSelectedChannel();
    const auto& song = engine.getSong();

    if (row < 0 || row >= (int) song.channels.size() || ! SampleLibrary::isSampleFile (file))
        return false;

    const auto kind = song.channels[(std::size_t) row].instrument;

    // only channels that play a sample (or the built-in drums, which become samplers) take a file
    if (kind != InstrumentKind::sampler && kind != InstrumentKind::kick && kind != InstrumentKind::snare && kind != InstrumentKind::hat
        && kind != InstrumentKind::clap && kind != InstrumentKind::granulizer && kind != InstrumentKind::wavetraveller)
        return false;

    assignSample (row, file);
    return true;
}

namespace
{
// Euclidean fill: pulses spread evenly over a length, rotated; previewed live on the pattern.
class EuclideanPanel final : public juce::Component
{
public:
    EuclideanPanel (AudioEngine& e, int c) : engine (e), channel (c)
    {
        const auto& song = engine.getSong();
        patternIndex = song.currentPattern;
        originals = song.patterns[(std::size_t) patternIndex].notes;
        steps = patternSteps (song, song.patterns[(std::size_t) patternIndex]);
        unit = rowgrid::stepTicks (song, channel); // (round 190y6: a row with its own step length fills its own grid)
        steps = (int) (((std::int64_t) steps * ticksPerStep + unit - 1) / unit);

        auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& name, double lo, double hi, double v) {
            l.setText (name, juce::dontSendNotification);
            addAndMakeVisible (l);
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 20);
            s.setRange (lo, hi, 1.0);
            s.setValue (v, juce::dontSendNotification);
            s.onValueChange = [this] { preview(); };
            addAndMakeVisible (s);
        };
        setup (pulses, pulsesLabel, tr ("Pulses"), 0, 32, 5);
        setup (length, lengthLabel, tr ("Length (steps)"), 1, 32, 16);
        setup (rotation, rotationLabel, tr ("Rotation"), -16, 16, 0);
        title.setText (tr ("Euclidean fill: {0}", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) }), juce::dontSendNotification);
        ui::dialog::styleTitle (title); // (round 190oo, WG-6: the one dialog title row, centred, 44 px)
        addAndMakeVisible (title);

        for (auto* b : { &accept, &cancel })
            addAndMakeVisible (b);
        ui::dialog::styleButton (accept, true); // (WG-6: Cancel | Accept, the one accent button at the far right)
        accept.onClick = [this] {
            restore();
            const auto rhythm = current();
            engine.editSong ([this, rhythm] (Song& s) { setStepRhythm (s.patterns[(std::size_t) patternIndex], channel, rhythm, steps, unit); });
            done = true;
            closeToolWindowOf (*this);
        };
        cancel.onClick = [this] { closeToolWindowOf (*this); };
        setSize (380, 330 + titleGrowth);
        preview();
    }

    ~EuclideanPanel() override
    {
        if (! done)
            restore();
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintFrame (g, getLocalBounds().toFloat(), ui::dialog::Kind::window); // (round 190oo, WG-6)
        // the rhythm as a ring of steps, the first step at the top
        const auto rhythm = current();
        const auto ring = juce::Rectangle<float> (0, (float) (150 + titleGrowth), (float) getWidth(), 120).withSizeKeepingCentre (110, 110);
        const auto n = (int) rhythm.size();

        for (int i = 0; i < n; ++i)
        {
            const auto angle = juce::MathConstants<float>::twoPi * (float) i / (float) n;
            const auto centre = ring.getCentre() + juce::Point<float> (std::sin (angle), -std::cos (angle)) * 50.0f;
            const auto dot = juce::Rectangle<float> (12, 12).withCentre (centre);
            g.setColour (rhythm[(std::size_t) i] ? theme::colour::stepOn : theme::colour::stepOff);
            ui::paths::fillEllipse (g, dot);
            if (i == 0)
            {
                g.setColour (theme::colour::textPrimary);
                ui::paths::drawEllipse (g, dot.expanded (2.0f), 1.0f);
            }
        }
    }

    void resized() override
    {
        title.setBounds (ui::dialog::titleRow (getLocalBounds()));
        auto area = ui::dialog::bodyOf (getLocalBounds()).reduced (12, 10);
        for (auto [s, l] : { std::pair { &pulses, &pulsesLabel }, std::pair { &length, &lengthLabel }, std::pair { &rotation, &rotationLabel } })
        {
            auto row = area.removeFromTop (30);
            l->setBounds (row.removeFromLeft (120));
            s->setBounds (row);
        }
        auto buttons = area.removeFromBottom (28);
        accept.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        cancel.setBounds (buttons.removeFromRight (90));
    }

private:
    std::vector<bool> current() const
    {
        return euclideanRhythm ((int) pulses.getValue(), (int) length.getValue(), (int) rotation.getValue());
    }

    void restore()
    {
        if (patternIndex < (int) engine.getSong().patterns.size())
            engine.editSong ([this] (Song& s) { s.patterns[(std::size_t) patternIndex].notes = originals; }, false);
    }

    void preview()
    {
        const auto rhythm = current();
        if (patternIndex < (int) engine.getSong().patterns.size())
            engine.editSong ([this, rhythm] (Song& s) {
                auto& p = s.patterns[(std::size_t) patternIndex];
                p.notes = originals;
                setStepRhythm (p, channel, rhythm, steps, unit);
            }, false);
        repaint();
    }

    // the title row (WG-6): the rows start 15 px lower than under the old 24 px title line
    static constexpr int titleGrowth = ui::dialog::titleRowHeight + 1 + 10 - 40;

    AudioEngine& engine;
    int channel, patternIndex = 0, steps = 16, unit = ticksPerStep;
    std::vector<Note> originals;
    bool done = false;
    juce::Label title, pulsesLabel, lengthLabel, rotationLabel;
    juce::Slider pulses, length, rotation;
    juce::TextButton accept { tr ("Accept") }, cancel { tr ("Cancel") };
};
} // namespace

std::unique_ptr<juce::Component> ChannelRackComponent::makeEuclideanPanel (int channel)
{
    return std::make_unique<EuclideanPanel> (engine, juce::jlimit (0, juce::jmax (0, (int) engine.getSong().channels.size() - 1), channel));
}

void ChannelRackComponent::showEuclideanFill (int channel)
{
    if (channel >= 0 && channel < (int) engine.getSong().channels.size())
        openToolWindow (makeEuclideanPanel (channel), tr ("Euclidean fill"), "euclidean");
}

// --- mouse -------------------------------------------------------------------------------------

void ChannelRackComponent::mouseDown (const juce::MouseEvent& e)
{
    const AudioEngine::UndoGesture undoGesture (engine, AudioEngine::UndoGesture::begin); // (round 190jv: one undo step per gesture)
    // round 190rw: the press's own edits are done when it returns: from then on a song change is someone else's
    dragAbandoned = false;
    const struct ArmWatch
    {
        ChannelRackComponent& r;
        ~ArmWatch()
        {
            r.dragWatch.arm (r.engine);
            r.dragRowsPrint = r.rowsPrint();
        }
    } armWatch { *this };
    int row = 0;
    const auto area = areaAt (e.x, e.y, row);
    const auto& song = engine.getSong();

    switch (area)
    {
        case Area::none:
            return;

        case Area::autoName: // round 190oo (PAT-7): FL's automation clip channel; its button opens the clip
        case Area::autoRow:
            if (flmods::popup (e.mods))
                showAutomationMenu (row);
            else if (area == Area::autoName && e.mods.isLeftButtonDown())
            {
                // round 190ow: the button selects the row (as a channel's does) and opens the clip on release; a drag moves it
                if (! automationSelected (row) || autoSelected.size() > 1)
                    clickAutomationSelector (row, {});
                autoNameDown = row;
                autoNameDragged = false;
                nameDragY = e.position.y;
            }
            return;

        case Area::autoMute: // round 190ow: FL's mute light of the automation clip channel
            if (! flmods::popup (e.mods))
                toggleAutomationMute (row);
            return;

        case Area::autoSelect: // round 190ow: the row in the rack's selection
            clickAutomationSelector (row, e.mods);
            return;

        case Area::autoMin: // round 190ow: FL's MIN / MAX knobs
        case Area::autoMax:
        {
            const auto spec = specFor (area, row);
            if (flmods::popup (e.mods))
            {
                juce::PopupMenu menu;
                menu.addSectionHeader (spec.name + ": " + spec.text (valueOf (area, row)));
                ui::addValueItems (menu, *this, &engine, spec, valueOf (area, row), [this, area, row] (double v) { setValue (area, row, v); });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
                return;
            }
            if (ui::isResetClick (e))
            {
                setValue (area, row, spec.defaultValue);
                showTip (area, row, true);
                return;
            }
            knobDrag = area;
            knobRow = row;
            drag.begin (e, valueOf (area, row));
            showTip (area, row, false);
            repaint();
            return;
        }

        case Area::autoStep: // round 190ow (DE-123): a step that starts the clip
        {
            const auto step = (e.x - gridLeft()) / stepWidth;
            const auto& pattern = song.activePattern();
            if (e.mods.isRightButtonDown())
                paintMode = PaintMode::remove;
            else
                paintMode = pattern.hasAutoStep (row, step) && ! flsettings::options().bothButtonsSteps.load() ? PaintMode::remove : PaintMode::add;
            autoPaintRow = row;
            lastPaintedRow = lastPaintedStep = -1;
            applyAutoPaint (e);
            return;
        }

        case Area::zipped: // round 190mk (FL's manual: "Right-Click the button of a zipped Channel to unzip it")
            if (flmods::popup (e.mods))
                unzip (row);
            else
            {
                selectionAnchor = row;
                selectRows ({ row }, row);
            }
            return;

        case Area::addRow:
            showAddChannelMenu();
            return;

        case Area::rate: // round 190y6 (issue #451): the row's step length, a menu on either button
            showRateMenu (row);
            return;

        case Area::loop: // the advanced looping control: drag sets the loop point in steps, right-click its menu
        {
            if (flmods::popup (e.mods))
            {
                showLoopPointMenu (row);
                return;
            }
            const auto& p = song.activePattern();
            const auto setting = channelloops::effectiveSetting (p, row, rowUnit (row));
            const auto steps = loopStepsOf (row);
            loopDragRow = row;
            loopDragStart = setting > 0 ? setting : steps > 0 ? steps : rowPatternSteps (row);
            loopDragY = e.position.y;
            repaint();
            return;
        }

        case Area::laneLevels:
            for (int tab = 0; tab < notetools::stepLevelCount; ++tab)
                if (levelButtonBounds (tab).contains (e.getPosition().translated (-stickyX, 0)))
                {
                    graphLevel = (int) notetools::stepLevel (tab);
                    repaint();
                }
            return;

        case Area::lane:
        {
            const auto step = juce::jlimit (0, numSteps() - 1, (e.x - gridLeft()) / stepWidth);

            if (e.mods.isAltDown() || e.mods.isMiddleButtonDown())
            {
                setLaneValue (step, notetools::graphDefault (graphLevel));
                return;
            }

            laneDownStep = step;
            laneDownValue = laneValueAt (e.y);
            laneScaleFrom.clear();
            laneScaleBase = -1.0f;
            if (e.mods.isCommandDown() && e.mods.isLeftButtonDown()) // round 190lx (DE-31)
            {
                const auto& p = engine.getSong().activePattern();
                const auto level = graphLevel;
                for (int st = 0; st < numSteps(); ++st)
                    for (auto i : notesInStep (p, graphRow(), st))
                    {
                        const auto v = notetools::graphValue (p.notes[(std::size_t) i], level, ticksPerStep);
                        if (st == step && laneScaleBase < 0.0f)
                            laneScaleBase = v;
                        laneScaleFrom.push_back ({ (std::size_t) i, v });
                    }
                if (laneScaleBase < 0.0f) // (an empty column: nothing to scale from)
                    laneScaleFrom.clear();
                else
                    return; // (the drag scales)
            }
            applyLane (e);
            return;
        }

        case Area::mute:
            if (flmods::popup (e.mods))
            {
                // round 190zx (FL 2026 capture fl-rack-ledmenu: the mute switch's right-click is a menu, "Solo" and "Lock
                // active/mute state" first; Ctrl+click still solos at once, Shift+click still locks)
                juce::PopupMenu menu;
                menu.addItem (tr ("Solo") + "\t" + tr ("Ctrl+click"), [this, row] {
                    if (row < (int) engine.getSong().channels.size())
                        solo (row);
                });
                const auto locked = engine.getSong().channels[(std::size_t) row].soloLock;
                menu.addItem (tr ("Lock active/mute state") + "\t" + tr ("Shift+click"), true, locked, [this, row] {
                    if (row < (int) engine.getSong().channels.size())
                        toggleSoloLock (row);
                });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            }
            else if (flmods::ctrl (e.mods))
                solo (row);
            else if (e.mods.isShiftDown()) // round 190ih (DE-11), FL's manual: "Lock state - (Shift+Click) a Mute icon"
                toggleSoloLock (row);
            else if (e.mods.isAltDown()) // round 190mv (DE-12): FL's Alt+click = the solo within the channel's filter group
                engine.editSong ([row] (Song& s) { noteedit::soloChannelInGroup (s, row); });
            else if (actsOnSelection (row, rackgroup::Control::muteSwitch, false))
            {
                // issue #390 (round 190ut, LYNX extra "rack.selectionControls"): every selected channel takes the clicked one's
                // new state (FL mutes the clicked channel only, raw/c08)
                engine.editSong ([selected = engine.getSelectedChannels(), mute = ! engine.getSong().channels[(std::size_t) row].muted] (Song& s) {
                    for (const auto c : selected)
                        if (c >= 0 && c < (int) s.channels.size())
                            s.channels[(std::size_t) c].muted = mute;
                });
            }
            else
                toggleMute (row);
            return;

        case Area::pan:
        case Area::volume:
        case Area::route:
        {
            const auto spec = specFor (area, row);

            if (flmods::popup (e.mods))
            {
                juce::PopupMenu menu;
                menu.addSectionHeader (spec.name + ": " + spec.text (valueOf (area, row)));
                ui::addValueItems (menu, *this, &engine, spec, valueOf (area, row), [this, area, row] (double v) { setValue (area, row, v); });

                if (area == Area::route)
                {
                    menu.addSeparator();
                    menu.addItem (tr ("Next free insert"), [this, row] {
                        engine.editSong ([row] (Song& s) { s.channels[(std::size_t) row].mixerTrack = s.claimFreeInsert(); });
                    });
                    menu.addItem (tr ("Route to free mixer track") + menuKey ("rack.sendToInserts", "Ctrl+L"), [this] { sendSelectedToInserts(); });

                    if (onOpenMixerInsert)
                        menu.addItem (tr ("Show this insert in the Mixer"), [this, row] {
                            if (row < (int) engine.getSong().channels.size())
                                onOpenMixerInsert (engine.getSong().channels[(std::size_t) row].mixerTrack);
                        });
                }

                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
                return;
            }

            // issue #390 (round 190ut, LYNX extras, core/RackGroup.h): on a channel of a multi-selection, Shift+drag (on by
            // default) or, with "rack.selectionControls", the plain drag and the reset click move every selected channel's knob
            const auto group = area != Area::route && actsOnSelection (row, rackgroup::Control::knob, e.mods.isShiftDown());
            if (ui::isResetClick (e))
            {
                if (group && rackgroup::plainGestures())
                    for (const auto c : engine.getSelectedChannels())
                        setValue (area, c, specFor (area, c).defaultValue);
                else
                    setValue (area, row, spec.defaultValue);
                showTip (area, row, true);
                return;
            }

            knobDrag = area;
            knobRow = row;
            knobGroup.clear();
            knobGroup.grabbed = valueOf (area, row);
            if (group)
                for (const auto c : engine.getSelectedChannels())
                    if (c != row && c >= 0 && c < (int) song.channels.size())
                        knobGroup.others.push_back ({ c, valueOf (area, c) });
            drag.begin (e, valueOf (area, row));
            showTip (area, row, false);
            repaint();
            return;
        }

        case Area::name:
            // round 190tb (capture C2): FL's middle-click on the channel button opens "Rename, color and icon" for it
            if (e.mods.isMiddleButtonDown() && ! e.mods.isLeftButtonDown() && ! e.mods.isRightButtonDown())
            {
                selectRows ({ row }, row);
                rename (row);
                return;
            }
            if (flmods::popup (e.mods))
            {
                if (! std::binary_search (engine.getSelectedChannels().begin(), engine.getSelectedChannels().end(), row))
                    clickSelector (row, {});
                else
                    selectRows (engine.getSelectedChannels(), row);
                showChannelMenu (row);
                return;
            }

            if (e.mods.isShiftDown())
            {
                clickSelector (row, e.mods);
                return;
            }

            if (! std::binary_search (engine.getSelectedChannels().begin(), engine.getSelectedChannels().end(), row)
                || engine.getSelectedChannels().size() > 1)
            {
                selectionAnchor = row;
                selectRows ({ row }, row);
            }

            if (flmods::ctrl (e.mods)) // audition without opening anything
            {
                previews.press (row, 60, 0.8f); // stops on release
                return;
            }

            // the editor opens on release, unless the button is dragged (that reorders the channels)
            nameDownRow = row;
            nameDragged = false;
            nameDownAlt = e.mods.isAltDown();
            nameDragY = e.position.y;
            return;

        case Area::select:
            clickSelector (row, e.mods);

            if (flmods::popup (e.mods)) // right-drag adds the rows it crosses
            {
                selectDownRow = row;
                selectDragAdds = true;
                selectDragBase = engine.getSelectedChannels();
            }
            else if (! e.mods.isShiftDown() && ! flmods::ctrl (e.mods)) // left-drag selects a range
            {
                selectDownRow = row;
                selectDragAdds = false;
            }
            return;

        case Area::grid:
        {
            const auto step = gridStepAt (row, e.x); // (a loop repeat edits the step it repeats; round 190y6: the row's own grid)
            const auto unit = rowUnit (row);
            const auto& pattern = song.activePattern();

            // Freeze (round 190ay): a frozen channel's steps cannot be edited; the miniature still opens the Piano Roll (read-only)
            if (! showsNotePreview (pattern, row, pianoRollView, unit) && refuseFrozenEdit (row))
                return;
            if (showsNotePreview (pattern, row, pianoRollView, unit)) // the miniature opens the Piano Roll (steps would break the melody)
            {
                // round 190mk (DE-33, FL's manual "Channel Rack › Piano roll preview"): "Left-click the preview to show/hide
                // the Piano roll window"; "Right-Click to open the Piano roll centered on the notes clicked"
                if (previewMuteButton && ! flmods::popup (e.mods) && previewMuteBounds (row).contains (e.getPosition()))
                {
                    toggleMute (row); // (FL: the preview's mute button; the preview stays)
                    repaint (rowBounds (row));
                    return;
                }
                const auto wasPrimary = engine.getSelectedChannel() == row;
                selectionAnchor = row;
                selectRows ({ row }, row);
                if (flmods::popup (e.mods))
                {
                    const auto span = previewSpan();
                    const auto at = juce::jlimit (0.0, 1.0, (double) (e.x - gridLeft() - span.x) / (double) juce::jmax (1, span.width));
                    if (onPreviewRightClick)
                        onPreviewRightClick (row, at * (double) numSteps() * (double) ticksPerStep);
                }
                else if (onPreviewClick)
                    onPreviewClick (wasPrimary ? row : -1); // (-1: another channel's preview: show its notes, never hide)
                else if (onOpenPianoRoll)
                    onOpenPianoRoll();
                return;
            }

            // FL's General › Input › "Use both mouse buttons in step sequencer" (round 190mr, DE-16 / owner E2; off as in FL,
            // capture 190mr A1.1): on, the left button only switches steps on, the right one off; off, the left toggles
            if (e.mods.isRightButtonDown())
                paintMode = PaintMode::remove;
            else
                paintMode = pattern.hasStep (row, step, unit) && ! flsettings::options().bothButtonsSteps.load() ? PaintMode::remove : PaintMode::add;

            lastPaintedRow = lastPaintedStep = -1;
            applyPaint (e);
            return;
        }
    }
}

// round 190rw (Q1, ui/DragSongWatch.h) ------------------------------------------------------------------------------
std::uint64_t ChannelRackComponent::rowsPrint() const
{
    const auto& song = engine.getSong();
    std::uint64_t h = 1469598103934665603ull;
    const auto mix = [&h] (std::uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
    };
    mix ((std::uint64_t) (std::int64_t) song.currentPattern);
    mix (song.channels.size());
    for (const auto& c : song.channels)
        mix (c.uid);
    mix (song.automations.size());
    for (const auto& a : song.automations)
        mix (a.uid);
    return h;
}

void ChannelRackComponent::endDragState()
{
    previews.releaseAll();
    if (nameDragged || autoNameDragged)
        setMouseCursor (juce::MouseCursor::NormalCursor);
    autoNameDown = -1;
    autoNameDragged = false;
    autoPaintRow = -1;
    nameDownRow = -1;
    nameDragged = false;
    loopDragRow = -1;
    selectDownRow = -1;
    selectDragBase.clear();
    ui::hideValueTip();
    paintMode = PaintMode::none;
    laneDownStep = -1;
    laneScaleBase = -1.0f;
    laneScaleFrom.clear();
    knobDrag = Area::none;
    drag.end();
    repaint();
}

bool ChannelRackComponent::dragSurvivesSwap()
{
    if (! dragWatch.foreign (engine))
        return true;
    if (rowsPrint() != dragRowsPrint) // other channels / automation rows / pattern under the held rows
    {
        endDragState();
        dragWatch.disarm();
        dragAbandoned = true;
        return false;
    }
    dragWatch.mark (engine);
    return true;
}

void ChannelRackComponent::mouseDrag (const juce::MouseEvent& e)
{
    // round 190rw: the song changed under the drag (not by it): go on only with the same rows
    if (dragAbandoned || ! dragSurvivesSwap())
        return;
    const struct MarkWatch
    {
        ChannelRackComponent& r;
        ~MarkWatch()
        {
            if (! r.dragAbandoned && r.dragWatch.foreign (r.engine))
            {
                r.dragWatch.mark (r.engine);
                r.dragRowsPrint = r.rowsPrint();
            }
        }
    } markWatch { *this };
    if (loopDragRow >= 0)
    {
        const auto steps = juce::jlimit (1, rowPatternSteps (loopDragRow), loopDragStart + juce::roundToInt ((loopDragY - e.position.y) / 6.0f));
        const auto& p = engine.getSong().activePattern();
        if (channelloops::storedSetting (p, loopDragRow) != steps)
            setLoopPoint (loopDragRow, steps);
        return;
    }

    if (knobDrag != Area::none && drag.isActive())
    {
        setValue (knobDrag, knobRow, drag.update (e, specFor (knobDrag, knobRow)));
        showTip (knobDrag, knobRow, false);
        return;
    }

    if (laneDownStep >= 0)
    {
        applyLane (e);
        hoverStep = juce::jlimit (0, numSteps() - 1, (e.x - gridLeft()) / stepWidth);
        hoverArea = Area::lane;
        const auto v = laneValueAt (e.y);
        const auto bipolar = notetools::graphIsBipolar (graphLevel);
        const auto shown = juce::roundToInt ((bipolar ? v * 2.0f - 1.0f : v) * 100.0f);
        // Note pitch, Shift and Repeat show FL's own values (a key, the part of a step, the repeat rate: issue #208)
        const auto own = notetools::levelText ((notetools::Level) graphLevel, v);
        auto ownText = tr (lynx::utf8text::toJuce (own)); // ("No repeat"; FL's rate names keep their notation)
        for (const char* word : { TR_NOOP ("dotted"), TR_NOOP ("triplet"), TR_NOOP ("Beat"), TR_NOOP ("Half step"), TR_NOOP ("Quarter step") })
            ownText = ownText.replace (word, tr (word));
        ownText = ownText.replace ("(Step)", "(" + tr ("Step") + ")");
        const auto valueText = ! own.empty() ? ownText : (bipolar && shown > 0 ? "+" : "") + juce::String (shown) + "%";
        const auto levelText = tr (notetools::levelName ((notetools::Level) graphLevel));
        ui::showValueTip (*this, controlBounds (Area::lane, graphRow()), levelText + ": " + valueText);
        ui::Hint live;
        live.text = channelName (engine.getSong(), graphRow()) + " - " + levelText;
        live.value = valueText;
        ui::postHint (live);
        repaint (laneBounds());
        return;
    }

    if (autoPaintRow >= 0) // round 190ow: painting an automation row's steps
    {
        if (paintMode != PaintMode::none)
            applyAutoPaint (e);
        return;
    }

    if (autoNameDown >= 0) // round 190ow: an automation row's button dragged: the row moves past the channel rows it crosses
    {
        if (! autoNameDragged && std::abs (e.position.y - nameDragY) < 4.0f)
            return;
        autoNameDragged = true;
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        const auto& song = engine.getSong();
        if (autoNameDown >= (int) song.automations.size())
            return;
        const auto count = (int) song.channels.size();
        const auto top = automationRowBounds (autoNameDown).getY();
        const auto rowsAway = (int) std::floor ((e.position.y - (float) top) / (float) rowHeight + 0.5f);
        if (rowsAway == 0)
            return;
        const auto gap = rackauto::gapOf (song, song.automations[(std::size_t) autoNameDown]);
        const auto to = juce::jlimit (0, count, gap + (rowsAway < 0 ? -1 : 1));
        if (to != gap)
        {
            engine.editSong ([a = autoNameDown, rowsAway] (Song& s) { rackauto::moveRow (s, a, rowsAway); });
            updateSize();
            repaint();
        }
        return;
    }

    if (nameDownRow >= 0)
    {
        if (! nameDragged && std::abs (e.position.y - nameDragY) < 4.0f)
            return;

        nameDragged = true;
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        const auto count = (int) engine.getSong().channels.size();
        const auto target = juce::jlimit (0, count - 1, rowAtY (e.y));

        // move the selection one row at a time until the grabbed channel is under the mouse (round 190oo: passing an
        // automation clip row is a step too)
        for (int guard = 0; guard < count + (int) autoRows.size() && engine.getSelectedChannel() != target; ++guard)
            if (! moveSelected (target < engine.getSelectedChannel() ? -1 : 1))
                break;
        return;
    }

    if (selectDownRow >= 0)
    {
        const auto count = (int) engine.getSong().channels.size();
        const auto row = juce::jlimit (0, juce::jmax (0, count - 1), rowAtY (e.y));
        std::vector<int> rows;

        for (int r = juce::jmin (selectDownRow, row); r <= juce::jmax (selectDownRow, row); ++r)
            rows.push_back (r);

        if (selectDragAdds)
        {
            rows.insert (rows.end(), selectDragBase.begin(), selectDragBase.end());
            std::sort (rows.begin(), rows.end());
            rows.erase (std::unique (rows.begin(), rows.end()), rows.end());
        }
        else
            selectionAnchor = selectDownRow;

        if (rows != engine.getSelectedChannels())
        {
            selectRows (rows, row);
            revealRow (row); // (round 192c: a drag at the view's edge goes on)
        }
        return;
    }

    if (paintMode != PaintMode::none)
        applyPaint (e);
}

void ChannelRackComponent::mouseUp (const juce::MouseEvent& e)
{
    const AudioEngine::UndoGesture undoGesture (engine, AudioEngine::UndoGesture::end); // (closes when mouseUp returns)
    previews.releaseAll(); // the audition (Ctrl+click) and the steps' previews stop with the button
    // round 190rw: a drag the song changed under (see mouseDrag) ends here with no write
    if (dragAbandoned || ! dragSurvivesSwap())
    {
        dragAbandoned = false;
        dragWatch.disarm();
        return;
    }
    dragWatch.disarm();

    if (nameDownRow >= 0 && ! nameDragged && e.mouseWasClicked())
        toggleEditor (nameDownRow, nameDownAlt);

    if (nameDragged || autoNameDragged)
        setMouseCursor (juce::MouseCursor::NormalCursor);

    // round 190ow: an automation row's button opens its clip on release (as the Playlist's double-click does)
    if (autoNameDown >= 0 && ! autoNameDragged && e.mouseWasClicked() && autoNameDown < (int) engine.getSong().automations.size())
        openAutomationEditor (engine, autoNameDown);
    autoNameDown = -1;
    autoNameDragged = false;
    autoPaintRow = -1;

    nameDownRow = -1;
    nameDragged = false;
    if (loopDragRow >= 0)
    {
        loopDragRow = -1;
        repaint();
    }
    selectDownRow = -1;
    selectDragBase.clear();
    ui::hideValueTip();
    ui::clearPostedHint();
    // round 192b: the step under the mouse lights up again when the drawing ends (it does not while drawing)
    if (std::exchange (paintMode, PaintMode::none) != PaintMode::none && hoverRow >= 0)
    {
        if (hoverArea == Area::grid)
            repaint (rowBounds (hoverRow));
        else if (hoverArea == Area::autoStep)
            repaint (automationRowBounds (hoverRow));
    }
    laneDownStep = -1;
    if (laneScaleBase >= 0.0f && graphLevel == notetools::graphShift) // (rollup step 11: a Ctrl-scaled Shift moved notes in their
        engine.editSong ([] (Song& s) { s.activePattern().sortNotes(); }); //  steps; sorted once the drag ends, as round 190ma's lane does)
    laneScaleBase = -1.0f; // (round 190lx)
    laneScaleFrom.clear();

    if (knobDrag != Area::none)
        repaint();

    knobDrag = Area::none;
    knobGroup.clear();
    drag.end();
}

juce::Point<int> ChannelRackComponent::muteSwitchForTests (int row) const { return { muteWidth / 2, rowY (row) + rowHeight / 2 }; }
juce::Point<int> ChannelRackComponent::panKnobForTests (int row) const { return controlBounds (Area::pan, row).getCentre(); }
juce::Point<int> ChannelRackComponent::volumeKnobForTests (int row) const { return controlBounds (Area::volume, row).getCentre(); }

bool ChannelRackComponent::actsOnSelection (int row, rackgroup::Control control, bool shift) const
{
    return rackgroup::acts (engine.getSelectedChannels(), row, control, shift);
}

void ChannelRackComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    int row = 0;
    const auto area = areaAt (e.x, e.y, row);

    if (area == Area::pan || area == Area::volume || area == Area::autoMin || area == Area::autoMax) // (190ow: MIN / MAX)
    {
        setValue (area, row, specFor (area, row).defaultValue);
        showTip (area, row, true);
    }
    else if (area == Area::route)
    {
        if (onOpenMixerInsert)
            onOpenMixerInsert (engine.getSong().channels[(std::size_t) row].mixerTrack);
        else
            engine.editSong ([row] (Song& s) { s.channels[(std::size_t) row].mixerTrack = s.claimFreeInsert(); });
    }
    else if (area == Area::loop && ! flmods::popup (e.mods))
        setLoopPoint (row, ChannelLoop::nextBar);
    else if (area == Area::select && ! flmods::popup (e.mods))
        selectAll();
    // a double-click on a channel's name is two clicks, as in FL: its window opens and closes again (FL 2026, checked
    // round 165q F7). It no longer opens the Piano Roll — the hint promised that, but FL's channel button does not.
}

void ChannelRackComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    int row = 0;
    const auto area = areaAt (e.x, e.y, row);

    if ((area == Area::pan || area == Area::volume || area == Area::route) && ui::wheelTurnsKnobs (e)) // (#302: else it scrolls)
    {
        if (const auto v = ui::wheelValue (valueOf (area, row), e, wheel, specFor (area, row)))
        {
            setValue (area, row, *v);
            showTip (area, row, true);
        }
        return;
    }

    if (area == Area::loop) // the loop point, a step at a time
    {
        const auto& song = engine.getSong();
        const auto& p = song.activePattern();
        const auto setting = channelloops::effectiveSetting (p, row, rowUnit (row));
        const auto steps = setting > 0 ? setting : loopStepsOf (row) > 0 ? loopStepsOf (row) : rowPatternSteps (row);
        const auto delta = (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX) > 0.0f ? 1 : -1;
        setLoopPoint (row, juce::jlimit (1, rowPatternSteps (row), steps + delta));
        return;
    }

    if (area == Area::rate) // round 190y6: the step length, one rate at a time (up: longer)
    {
        const auto delta = (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX) > 0.0f ? 1 : -1;
        setRowRate (row, rowgrid::nextRate (rowUnit (row), delta));
        return;
    }

    if ((area == Area::name || area == Area::select) && e.mods.isShiftDown()) // Shift+wheel moves the channel
    {
        const auto delta = (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX) > 0.0f ? -1 : 1;
        selectRows ({ row }, row);
        moveSelected (delta);
        return;
    }

    juce::Component::mouseWheelMove (e, wheel); // scroll the viewport
}

ui::Hint ChannelRackComponent::hintAt (juce::Point<int> p)
{
    int row = 0;
    const auto area = areaAt (p.x, p.y, row);
    const auto& song = engine.getSong();
    ui::Hint h;

    if (isAutomationArea (area)) // round 190oo (PAT-7): FL's automation clip channel
    {
        if (row >= 0 && row < (int) song.automations.size())
        {
            const auto& a = song.automations[(std::size_t) row];
            const auto name = a.name.empty() ? tr ("Automation clip") : lynx::utf8text::toJuce (a.name);
            if (area == Area::autoMin || area == Area::autoMax) // round 190ow: FL's MIN / MAX knobs
                return ui::valueHint (specFor (area, row), valueOf (area, row), ui::valueGestures());
            if (area == Area::autoMute)
                h.text = name + " - " + tr ("Mute the automation clip: it drives nothing while muted");
            else if (area == Area::autoSelect)
                h.text = name + " - " + tr ("Select the automation clip row: [LMB] alone  [Ctrl+LMB] add");
            else if (area == Area::autoStep)
                h.text = name + " - " + tr ("Steps start the automation clip: [LMB] set or clear  [drag] paint");
            else
                h.text = name + " - " + tr ("Automation clip: [LMB] open it  [RMB] menu");
            h.value = a.muted ? tr ("Muted") : tr ("Automation clip"); // (FL names the channel's type on the right)
            h.hasMenu = area != Area::autoStep;
        }
        return h;
    }

    if (row >= 0 && row < (int) song.channels.size() && (area == Area::pan || area == Area::volume || area == Area::route))
    {
        const auto active = knobDrag != Area::none && drag.isActive();
        const auto shownArea = active ? knobDrag : area;
        const auto shownRow = active ? knobRow : row;
        auto gestures = shownArea == Area::route ? tr ("[LMB] drag or [Wheel] routes  [2xLMB] show in the Mixer  [RMB] menu (next free insert)")
                                                 : ui::valueGestures();
        // issue #390 (round 190ut, LYNX extras): a knob of a channel of a multi-selection says what moves the others
        if (shownArea != Area::route && actsOnSelection (shownRow, rackgroup::Control::knob, true))
            gestures << "  " << (rackgroup::plainGestures() ? tr ("(every selected channel follows)") : tr ("[Shift][LMB] drag: every selected channel"));
        h = ui::valueHint (specFor (shownArea, shownRow), valueOf (shownArea, shownRow), gestures);
        return h;
    }

    const auto name = channelName (song, row);

    switch (area)
    {
        case Area::mute:
            h.text = name + " - " + tr ("Click: mute.  Ctrl+click: solo.  Right-click: Solo / Lock menu.  Alt+click: solo within its filter group.  Shift+click: lock the mute state");
            if (actsOnSelection (row, rackgroup::Control::muteSwitch, false)) // issue #390 (round 190ut, LYNX extra)
                h.text << "  " << tr ("(every selected channel follows)");
            break;
        case Area::name:
            h.text = name + " - " + tr ("[LMB] open/close the editor  [Alt]+[LMB] keep others open  [Ctrl]+[LMB] audition  [LMB] drag up/down reorders  [RMB] channel menu");
            // sample channels: where the pitch is (round 163, "getting to the sample pitching")
            if (row >= 0 && row < (int) song.channels.size()
                && (song.channels[(std::size_t) row].instrument == InstrumentKind::sampler || song.channels[(std::size_t) row].instrument == InstrumentKind::audioClip))
                h.text << "  " << tr ("(pitch: [RMB] › Pitch...)");
            if (row >= 0 && row < (int) song.channels.size() && ! song.channels[(std::size_t) row].receiveFrom.empty())
                h.text << "  " << tr ("(locked: receives the notes of {0})", { lynx::utf8text::toJuce (song.channels[(std::size_t) row].receiveFrom) });
            if (engine.playsStandIn (row))
                h.text = name + " - " + tr ("Stand-in: its plugin is not installed on this PC, a render of this part plays (the plugin's settings are kept)");
            else if (row >= 0 && row < (int) song.channels.size() && playsFlexStandIn (song.channels[(std::size_t) row])) // round 190yo
                h.text = name + " - " + tr ("FLEX stand-in: FLEX's sound packs are not opened in LYNX SHARE, a LYNX synth preset chosen by the FLEX preset's name plays (the FLEX settings go back with an export to FL Studio)");
            else if (engine.channelPluginOff (row)) // round 190ap
                h.text = name + " - " + tr ("Plugin switched off: the project was opened without third-party plugins (its settings are kept; File › Switch plugins back on...)");
            if (engine.channelDeactivated (row)) // round 190op (P4)
                h.text = name + " - " + tr ("Deactivated: its instrument is unloaded and it is silent (its settings are kept; [RMB] › Reactivate)");
            // Freeze (round 190ay): what a frozen channel is, and what to do when its audio needs attention
            if (row >= 0 && row < (int) song.channels.size() && song.channels[(std::size_t) row].freeze.on())
                h.text = name + " - " + frozenHint (row);
            h.hasMenu = true;
            // FL's hint bar names what the channel is ("Audio Clip", the plugin's name) on the right (REA round 143b)
            if (row >= 0 && row < (int) song.channels.size())
            {
                const auto& c = song.channels[(std::size_t) row];
                h.value = c.instrument == InstrumentKind::plugin && ! c.plugin.name.empty() ? lynx::utf8text::toJuce (c.plugin.name)
                                                                                             : instrumentLabel (c.instrument);
            }
            break;
        case Area::select:
            h.text = name + " - " + tr ("Select: [LMB] one  [Ctrl]+[LMB] or [RMB] add/remove  [Shift]+[LMB] range  [LMB] drag range  [RMB] drag adds  [2xLMB] all  [Alt]+[Up]/[Down] moves the selection");
            break;
        case Area::grid:
            if (! song.patterns.empty() && showsNotePreview (song.activePattern(), row, pianoRollView, rowUnit (row)))
                h.text = name + " - " + (previewMuteButton && previewMuteBounds (row).contains (p) ? tr ("Mute / unmute the channel")
                                                                                                     : tr ("Piano roll preview: [LMB] show / hide the Piano Roll  [RMB] open it centered on the notes clicked"));
            else
                h.text = name + " - " + (hoverStep >= rowPatternSteps (row) ? tr ("After the pattern's end: [LMB] adds a step and makes the pattern longer")
                                         : loopStepsOf (row) > 0 && hoverStep >= loopStepsOf (row)
                                             ? tr ("Loop repeat (after the loop point): [LMB] edits the step it repeats")
                                             : tr ("Steps: [LMB] drag draws (starting on a lit step erases)  [RMB] drag erases"));
            // and the step's position as bar:step:tick, like FL's hint bar
            if (hoverStep >= 0)
            {
                h.value = juce::String (stepPositionText ((std::int64_t) hoverStep * rowUnit (row), song.meter()));
                if (ownRateRow (row)) // (round 190y6: which step of its own length)
                    h.value += "  " + juce::String (rowgrid::rateName (rowUnit (row))) + " #" + juce::String (hoverStep + 1);
            }
            break;
        case Area::addRow:
            h.text = tr ("Add a channel (or drop audio files on the rack)");
            break;
        case Area::zipped: // round 190mk: FL's hint is the channel's name, its type on the right
            h.text = name + " - " + trKeys ("Zipped channel: [RMB] unzip  ({0} unzips all)", { ui::keytext::action ("rack.unzipAll") });
            if (row >= 0 && row < (int) song.channels.size())
            {
                const auto& c = song.channels[(std::size_t) row];
                h.value = c.instrument == InstrumentKind::plugin && ! c.plugin.name.empty() ? lynx::utf8text::toJuce (c.plugin.name)
                                                                                             : instrumentLabel (c.instrument);
            }
            break;
        case Area::loop:
            h.text = name + " - " + tr ("Loop point: [LMB] drag or [Wheel] sets it in steps  [2xLMB] next bar  [RMB] Don't loop / Step / Beat / Bar, Burn to pattern");
            h.hasMenu = true;
            if (row >= 0 && row < (int) song.channels.size() && ! song.patterns.empty())
            {
                const auto setting = channelloops::effectiveSetting (song.activePattern(), row, rowUnit (row));
                h.value = setting == ChannelLoop::dontLoop ? tr ("Don't loop") : setting > 0 ? tr ("Every {0} steps", { juce::String (setting) })
                                                                                            : tr (channelloops::settingText (setting).c_str());
            }
            break;
        case Area::rate: // round 190y6 (issue #451)
            h.text = name + " - " + tr ("Step length of this row (LYNX extra): [LMB] / [RMB] choose  [Wheel] longer / shorter. The loop point counts these steps");
            h.hasMenu = true;
            if (row >= 0 && row < (int) song.channels.size())
                h.value = juce::String (rowgrid::rateName (rowUnit (row)));
            break;
        case Area::laneLevels:
            h.text = trKeys ("Graph lane: choose what the bars edit ({0} hides the lane)", { ui::keytext::action ("rack.graphEditor") });
            break;
        case Area::lane:
            h.text = name + " - " + tr ("Graph lane: drag sets the steps, Ctrl+drag scales them all, right-drag draws a ramp, Alt+click resets");
            break;
        default:
            break;
    }

    return h;
}

void ChannelRackComponent::applyPaint (const juce::MouseEvent& e)
{
    const auto& song = engine.getSong();
    if (const auto top = pinnedAddRowTop(); top >= 0 && e.y >= top) // (round 192c: not onto the channels behind the add row)
        return;
    const auto row = rowAtY (e.y);
    // (the side columns cover the steps under them: FL's loop column, LYNX's step-length column left of it)
    const auto sideLeft = rateColumnShown() ? rateBoxBounds (0).getX() : advancedLoopShown() ? loopBoxBounds (0).getX() : std::numeric_limits<int>::max();
    if (laneBounds().contains (e.getPosition()) || e.x >= sideLeft - 3)
        return;
    if (! autoRows.empty() && automationRowAt (e.y) >= 0) // (round 190oo: an automation clip row has no steps to draw)
        return;
    if (row < 0 || row >= (int) song.channels.size())
        return;
    const auto step = gridStepAt (row, e.x); // (a loop repeat edits the step it repeats; round 190y6: the row's own grid)
    const auto unit = rowUnit (row);

    if (step < 0 || step >= rowShownSteps (row) || e.x < stickyX + gridLeft()
        || showsNotePreview (song.activePattern(), row, pianoRollView, unit)) // drag-paint skips note rows
        return;

    if (row == lastPaintedRow && step == lastPaintedStep)
        return;

    lastPaintedRow = row;
    lastPaintedStep = step;
    const auto on = paintMode == PaintMode::add;

    // FL: setting a step is silent, stopped or playing (issue #11; Ctrl+click on the channel button auditions it).
    // Issue #536 (round 191k-B, LYNX extra "rack.stepPreview", on; core/StepPreview.h): a step this click or drag turns on
    // plays its channel once while the song is stopped, a new step's pitch and velocity (Note's defaults), through the
    // channel's mixer track; it is one of the rack's previews, so it stops when the mouse button is released
    if (steppreview::shouldPreview (steppreview::enabled(), on, song.activePattern().hasStep (row, step, unit), engine.getTransport().playing.load()))
        previews.press (row, Note {}.key, Note {}.velocity);
    // FL names the undo step "step seq edit" (round 190td, capture C2)
    engine.editSong (undonames::Action::stepEdit, [row, step, on, unit, mute = muteRemovedSteps] (Song& s) {
        auto& p = s.activePattern();
        setStep (p, row, step, on, mute, unit);
        // a ghost step of a pattern with a set length: the length grows to the bar holding it (automatic lengths
        // follow the notes by themselves)
        if (on)
            p.lengthTicks = lengthWithStep (p.lengthTicks, step, unit, s.barTicks());
    });
}

// --- menus -------------------------------------------------------------------------------------

// Round 190in (details190if R8): the channel's items of FL's wrapper ▸ menu in the channel and plugin windows, done the
// way this rack's own channel menu does them
void ChannelRackComponent::fillWindowMenu (int channel, wrappermenu::Spec& spec)
{
    if (channel < 0 || channel >= (int) engine.getSong().channels.size())
        return;
    const juce::Component::SafePointer<ChannelRackComponent> safe (this);
    spec.pianoRoll = [safe, channel] {
        if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
            return;
        safe->selectionAnchor = channel;
        safe->selectRows ({ channel }, channel);
        if (safe->onOpenPianoRoll)
            safe->onOpenPianoRoll();
    };
    spec.replace = [safe, channel] (juce::PopupMenu& m) {
        if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size())
            m = safe->replaceMenu (channel);
    };
    if (engine.getSong().channels.size() > 1)
        spec.remove = [safe, channel] {
            if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size() || safe->engine.getSong().channels.size() < 2)
                return;
            safe->closeEditor (channel);
            safe->engine.editSong ([channel] (Song& s) { s.removeChannel (channel); });
            safe->openEditorRow = -1;
        };
    spec.rename = [safe, channel] {
        if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size())
            safe->rename (channel);
    };
    // FL's Channel column (round 190ld, DF-118): "Save channel state as..." writes the channel as the project stores it
    // (ProjectFile::channelStateBytes, LYNX's .lynxchannel); "Browse channel states" opens one into this channel (its
    // mixer track stays). FL's own .fst states are read by the Browser.
    spec.saveChannelState = [safe, channel] {
        if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size())
            safe->saveChannelState (channel);
    };
    spec.browseChannelStates = [safe, channel] {
        if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size())
            safe->openChannelState (channel);
    };
    spec.changeColour = [safe, channel] (juce::PopupMenu& m) {
        if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
            return;
        m = ui::colourMenu (safe->engine.getSong().channels[(std::size_t) channel].colour, [safe, channel] (std::uint32_t colour) {
                if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size()) // (issue #201: every selected channel)
                    safe->engine.editSong ([targets = selrename::targets (channel, safe->engine.getSelectedChannels()), colour] (Song& s) {
                        selrename::colourChannels (s, targets, colour);
                    });
            }, juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1));
    };
    spec.randomColour = [safe, channel] {
        if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
            return;
        const auto& palette = lynxPalette();
        const auto colour = palette[(std::size_t) juce::Random::getSystemRandom().nextInt ((int) palette.size())];
        safe->engine.editSong ([targets = selrename::targets (channel, safe->engine.getSelectedChannels()), colour] (Song& s) {
            selrename::colourChannels (s, targets, colour); // (issue #201)
        });
    };
    spec.changeIcon = [safe, channel] {
        if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
            return;
        ui::showTrackIconPicker (juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1),
                                 safe->engine.getSong().channels[(std::size_t) channel].icon, [safe, channel] (int icon) {
                                     if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size())
                                         safe->engine.editSong ([channel, icon] (Song& s) { s.channels[(std::size_t) channel].icon = icon; });
                                 });
    };
}

// Replace › lists exactly what Insert › and "+" list (issue #18: one source, quickpick::addGeneratorMenu); the channel
// keeps its place, notes, insert, levels and colour (FL; core replaceGenerator). (Round 190in: also the wrapper menu's.)
juce::PopupMenu ChannelRackComponent::replaceMenu (int channel)
{
    const auto& c = engine.getSong().channels[(std::size_t) channel];
    juce::PopupMenu instruments;
    quickpick::addGeneratorMenu (instruments, engine, [this, channel] (ChannelDef generator) {
        if (channel >= (int) engine.getSong().channels.size())
            return;
        closeEditor (channel);
        const auto kind = generator.instrument;
        if (! engine.editSongOrCancel ([channel, &generator] (Song& s) { replaceGenerator (s, channel, std::move (generator)); }))
            return; // (round 192a: the user did not want to wait: the channel keeps its instrument)
        selectionAnchor = channel;
        selectRows ({ channel }, channel);
        openNewGenerator (channel, kind);
    }, [this, channel] { chooseSample (channel); }, &c, this);
    return instruments;
}

juce::PopupMenu ChannelRackComponent::buildChannelMenu (int channel)
{
    const auto& c = engine.getSong().channels[(std::size_t) channel];
    auto instruments = replaceMenu (channel);

    // FL's layout (REA round 104): two columns, the channel on the left (editors, name and colour, sample,
    // insert / replace / clone / delete) and its steps on the right (clipboard, fills, rotation); LYNX's own
    // items (settings windows, arpeggiator, organisation) follow in their place
    juce::PopupMenu menu;
    ui::addItemHeader (menu, tr ("Channel"), lynx::utf8text::toJuce (c.name), c.colour != 0 ? juce::Colour (c.colour) : juce::Colour());
    const auto selected = (int) engine.getSelectedChannels().size();
    const auto count = (int) engine.getSong().channels.size();

    menu.addItem (tr ("Piano Roll") + menuKey ("panel.pianoRoll", "F7"), [this] {
        if (onOpenPianoRoll)
            onOpenPianoRoll();
    });
    // round 190ob (LYNX's own, beside FL's Piano roll: the other view of the same notes): the Tracker on this channel's
    // track (the channel is selected first when it is not, so it has a track even without notes)
    menu.addItem (tr ("Edit in tracker") + (actionKeyText ? actionKeyText ("view.tracker") : juce::String()), [this, channel] {
        if (channel >= (int) engine.getSong().channels.size())
            return;
        const auto& selected = engine.getSelectedChannels();
        if (std::find (selected.begin(), selected.end(), channel) == selected.end())
        {
            selectionAnchor = channel;
            selectRows ({ channel }, channel);
        }
        if (onOpenTracker)
            onOpenTracker (channel);
    });
    menu.addItem (tr ("Graph editor") + menuKey ("rack.graphEditor", "Ctrl+K"), true, graphLanes, [this] { toggleGraphLanes(); });
    menu.addSeparator();
    menu.addItem (theme::mnemonic (tr ("Rename, color and icon..."), 'R') + menuKey ("rack.rename", "F2"), [this, channel] { rename (channel); }); // (FL's text, round 190ng)
    menu.addSubMenu (tr ("Change color"), ui::colourMenu (c.colour, [this, channel] (std::uint32_t colour) {
                         if (channel < (int) engine.getSong().channels.size())
                             engine.editSong ([channel, colour] (Song& s) { s.channels[(std::size_t) channel].colour = colour; });
                     }, juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1)));
    menu.addItem (tr ("Random color"), [this, channel] {
        const auto& palette = lynxPalette();
        const auto colour = palette[(std::size_t) juce::Random::getSystemRandom().nextInt ((int) palette.size())];
        engine.editSong ([channel, colour] (Song& s) { s.channels[(std::size_t) channel].colour = colour; });
    });
    // FL's "Change icon" (SetPlugIconMenuClick, REA round 168h); LYNX's own icon set
    menu.addItem (tr ("Change icon..."), [this, channel] {
        if (channel >= (int) engine.getSong().channels.size())
            return;
        ui::showTrackIconPicker (juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1), engine.getSong().channels[(std::size_t) channel].icon, [this, channel] (int icon) {
            if (channel < (int) engine.getSong().channels.size())
                engine.editSong ([channel, icon] (Song& s) { s.channels[(std::size_t) channel].icon = icon; });
        });
    });
    // FL's "Lock active/mute state" (the mute switch's menu, round 167l): soloing another channel leaves this one alone
    menu.addItem (tr ("Lock active/mute state") + "\t" + tr ("Shift+click"), true, c.soloLock, [this, channel] { toggleSoloLock (channel); });
    menu.addSeparator();
    menu.addItem (theme::mnemonic (tr ("Load sample..."), 'L'), c.instrument != InstrumentKind::audioClip, false, [this, channel] { chooseSample (channel); });
    // round 190vj (LYNX's own, 0.1.34 block C): the channel's sample in the Analyse sample panel (tempo, key, Use in project)
    if (! c.samplePath.empty())
        menu.addItem (tr ("Analyze sample..."), juce::File (lynx::utf8text::toJuce (c.samplePath)).existsAsFile(), false, [this, path = c.samplePath] {
            analysesample::open (engine, { juce::File (lynx::utf8text::toJuce (path)), -1, {} });
        });
    {
        // "Cut itself": a new note cuts the channel's own sounding note (its cut group and "cut by" are its own)
        // (issue #68: the same state as the sample panel's checkbox and the Misc page's "Cut self")
        const auto cutsItself = channelCutsItself (c);
        menu.addItem (theme::mnemonic (tr ("Cut itself"), 't'), true, cutsItself, [this, channel, cutsItself] {
            engine.editSong ([channel, cutsItself] (Song& s) {
                if (channel < (int) s.channels.size())
                    setChannelCutsItself (s.channels[(std::size_t) channel], channel, ! cutsItself);
            });
        });
    }
    menu.addSeparator();
    {
        juce::PopupMenu insert;
        addInstrumentItems (insert, channel);
        menu.addSubMenu (theme::mnemonic (tr ("Insert"), 'I'), insert);
    }
    menu.addSubMenu (tr ("Replace"), instruments);
    // FL's Patcherize (round 165m): the channel's instrument into a new Patcher, same sound
    menu.addItem (tr ("Patcherize"), selected <= 1 && patcherize::canPatcherizeChannel (engine.getSong(), channel), false, [this, channel] {
        engine.capturePluginStates(); // (the plugin's current settings go with it)
        closeEditor (channel);
        engine.editSong ([channel] (Song& s) { patcherize::patcherizeChannel (s, channel); });
    });
    // Freeze (round 190ay; LYNX's own, FL has none): the channel's sound rendered to audio that plays in its place while
    // its instrument / plugin is unloaded; the clicked channel, or every selected one when it is among them
    {
        const auto& song = engine.getSong();
        std::vector<std::uint64_t> targets;
        const auto& rows = engine.getSelectedChannels();
        if (selected > 1 && std::binary_search (rows.begin(), rows.end(), channel))
        {
            for (const auto r : rows)
                if (r >= 0 && r < count && song.channels[(std::size_t) r].freeze.on() == c.freeze.on())
                    targets.push_back (song.channels[(std::size_t) r].uid);
        }
        else
            targets.push_back (c.uid);
        const auto several = targets.size() > 1;
        if (! c.freeze.on())
            menu.addItem (several ? tr ("Freeze selected channels") : trc ("@channel: Freeze"), [this, targets] { freezeChannels (targets); });
        else
        {
            menu.addItem (several ? tr ("Unfreeze selected channels") : tr ("Unfreeze"), [this, targets] {
                for (const auto uid : targets)
                {
                    const auto& channels = engine.getSong().channels;
                    const auto it = std::find_if (channels.begin(), channels.end(), [uid] (const ChannelDef& d) { return d.uid == uid && uid != 0; });
                    if (it != channels.end())
                        unfreezeChannel (engine, (int) (it - channels.begin()));
                }
                repaint();
            });
            menu.addItem (several ? tr ("Re-freeze selected channels") : tr ("Re-freeze"), [this, targets] { freezeChannels (targets); });
        }
    }
    // round 190op (P4, LYNX extra; owner decision O-3): Deactivate unloads the instrument with nothing rendered (Freeze
    // renders); the clicked channel, or every selected one when it is among them
    if (layoutstyle::current() != layoutstyle::Style::pattern || trackstates::patternMenus() || c.deactivated)
    {
        std::vector<int> targets;
        const auto& rows = engine.getSelectedChannels();
        if (selected > 1 && std::binary_search (rows.begin(), rows.end(), channel))
        {
            for (const auto r : rows)
                if (r >= 0 && r < count && engine.getSong().channels[(std::size_t) r].deactivated == c.deactivated)
                    targets.push_back (r);
        }
        else
            targets.push_back (channel);
        const auto off = c.deactivated;
        // (issue #429, round 190wm: one name, the tick shows the state; audit 190wd C5)
        menu.addItem (targets.size() > 1 ? tr ("Deactivate selected channels") : tr ("Deactivate"), true, off,
                      [this, targets, off] {
                          engine.setDeactivated (targets, {}, ! off);
                          repaint();
                      });
    }
    // FL's Loop Starter channel menu (round 168b): Replace sample, Generate steps, Locked, One-shot category
    loopstarterui::addChannelMenu (menu, engine, channel);
    menu.addItem (selected > 1 ? theme::mnemonic (tr ("Clone {0} channels", { juce::String (selected) }), 'C') : theme::mnemonic (tr ("Clone"), 'C') + menuKey ("rack.clone", "Alt+C"), [this] { cloneSelected(); });
    // issue #232 stage 2 (round 190nz, LYNX extra): the channels themselves, also to another LYNX SHARE window
    menu.addItem (selected > 1 ? tr ("Copy {0} channels", { juce::String (selected) }) : tr ("Copy channel"), [this] { copyChannels(); });
    menu.addItem (tr ("Paste channels"), canPasteChannels(), false, [this] { pasteChannels(); });

    if (selected > 1)
        menu.addItem (theme::mnemonic (tr ("Delete {0} channels", { juce::String (selected) }), 'D') + menuKey ("rack.deleteSelected", "Alt+Del"), selected < count, false, [this] { deleteSelected(); });
    else
        menu.addItem (theme::mnemonic (tr ("Delete..."), 'D') + menuKey ("rack.deleteSelected", "Alt+Del"), count > 1, false, [this, channel] {
            // round 190xt (audit C-channelRack A04; FL 2026 on screen, ux035b_190xt/shots/fl-channel-delete-confirm.png):
            // FL asks first — "Confirm", "The selected channel is about to be deleted.", Remember my choice, Ok / Cancel
            const auto remove = [safe = juce::Component::SafePointer<ChannelRackComponent> (this), channel] {
                if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
                    return;
                safe->closeEditor (channel);
                safe->engine.editSong ([channel] (Song& s) { s.removeChannel (channel); });
                safe->openEditorRow = -1;
            };
            if (! messages::shown ("DeleteChannel"))
                return remove();
            FlMessage box { tr ("Confirm"), tr ("The selected channel is about to be deleted."), { tr ("OK"), tr ("Cancel") }, true };
            box.icon = juce::MessageBoxIconType::WarningIcon; // (FL's "!")
            showFlMessage (box, [remove] (int button, bool remember) {
                if (button != 1)
                    return;
                if (remember)
                    messages::setShown ("DeleteChannel", false);
                remove();
            });
        });

    // FL's "Assign to new instrument track" after a line, the last item of the left column (LineAssignInstrTrackMenu,
    // round 190dx; ChannelMenuPopup FUN_011f4450: "Unassign from instrument track" while the channel has one; enabled
    // only for a generator that can have one)
    menu.addSeparator();
    if (const auto& song = engine.getSong(); trackmodes::instrumentTracksOf (song, channel).empty())
        menu.addItem (theme::mnemonic (tr ("Assign to new instrument track"), 'A'), trackmodes::canBeInstrumentTrack (song, channel), false, [this, channel] {
            int track = -1;
            engine.editSong ([channel, &track] (Song& s) { track = trackmodes::assignToNewInstrumentTrack (s, channel); });
            if (track < 0)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Can't create new instrument track"),
                                                        tr ("There are no available mixer tracks."));
        });
    else
        menu.addItem (theme::mnemonic (tr ("Unassign from instrument track"), 'U'), [this, channel] {
            engine.editSong ([channel] (Song& s) { trackmodes::unassignFromInstrumentTracks (s, channel); });
        });

    // LYNX: the channel's settings windows and its arpeggiator
    menu.addSeparator();
    if (c.instrument == InstrumentKind::sampler)
    {
        menu.addItem (tr ("Sampler settings (pitch, envelope, reverse)..."),
                      [this, channel] { openChannelSettings (engine, channel); });
        menu.addItem (tr ("Pitch... (semitones, cents, keep length)"), ! c.samplePath.empty() || ! c.zones.empty(), false,
                      [this, channel] { showSamplePitchDialog (engine, channel); });
        menu.addItem (tr ("Edit the sample in the audio editor..."), ! c.samplePath.empty(), false, [this, channel] { openAudioEditorForChannel (engine, channel); });

        if (c.sampler.slices.empty())
            menu.addItem (tr ("Slice sample (slicer): one slice per key and a pattern with the loop"), [this, channel] { sliceChannel (channel); });
        else
            menu.addItem (tr ("Undo slices ({0})", { juce::String ((int) c.sampler.slices.size()) }), [this, channel] {
                engine.editSong ([channel] (Song& s) { s.channels[(std::size_t) channel].sampler.slices.clear(); });
            });
        // Live's Simpler › Slice to Drum Rack (round 190ec): the channel becomes a Drum Rack, one pad per slice from C1
        menu.addItem (tr ("Slice to Drum Rack"), ! c.samplePath.empty() && c.zones.empty(), false, [this, channel] { sliceChannelToDrumRack (engine, channel); });
    }
    else if (c.instrument == InstrumentKind::audioClip)
        menu.addItem (tr ("Pitch... (semitones, cents, keep length)"), ! c.samplePath.empty(), false,
                      [this, channel] { showSamplePitchDialog (engine, channel); });
    else if (c.instrument == InstrumentKind::synth)
        menu.addItem (tr ("Synth settings (oscillators, envelope, filter)..."), [this, channel] { openChannelSettings (engine, channel); });
    else if (hasChannelSettings (c.instrument))
        menu.addItem (tr ("Channel settings..."), [this, channel] { openChannelSettings (engine, channel); });
    // FL's wrench tab of the channel window, for every channel (REA round 143b)
    menu.addItem (tr ("Miscellaneous functions (polyphony, cut groups, arpeggiator)..."), [this, channel] { openMisc (channel); });
    // round 191k-7 (B-LiveMidiVelocity): Live's Velocity MIDI effect as the channel's Velocity slot (shown on the wrench tab)
    if (c.instrument != InstrumentKind::audioClip)
        menu.addItem (tr ("Velocity (MIDI effect)"), true, c.velocityFx.on, [this, channel, on = c.velocityFx.on] {
            engine.editSong ([channel, on] (Song& s) {
                if (channel < (int) s.channels.size())
                {
                    s.channels[(std::size_t) channel].velocityFx = {};
                    s.channels[(std::size_t) channel].velocityFx.on = ! on;
                }
            });
            if (! on)
                openMisc (channel);
        });
    if (c.instrument == InstrumentKind::patcher) // its published parameters (round 171b)
        addPatcherParameterItems (menu, engine, c.patcher, { AutomationTargetKind::channelParam, channel, 0, 0 });

    if (c.instrument == InstrumentKind::plugin)
    {
        menu.addItem (tr ("Open plugin editor"), [this, channel] { openPluginWindow (channel); });
        // round 190ao: only while the plugin is down (it crashed, or its separate process died)
        if (engine.hostedPluginDown ({ channel, -1, -1 }))
            menu.addItem (tr ("Reload crashed plugin"), [this, channel] { PluginWindows::reload (engine, { { channel, -1, -1 } }); });

        auto* live = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get());
        menu.addSubMenu (tr ("Processing"), pluginProcessingMenu (engine, c.plugin, live != nullptr ? &live->getInstance() : nullptr,
                                                                [channel] (Song& song) -> PluginRef* {
                                                                    if (channel >= (int) song.channels.size())
                                                                        return nullptr;
                                                                    return &song.channels[(std::size_t) channel].plugin;
                                                                }));

        if (live != nullptr)
            addPluginParameterItems (menu, engine, live->getInstance(), { AutomationTargetKind::channelParam, channel, 0, 0 });
    }
    {
        // channel arpeggiator
        const auto arp = c.arp;
        auto set = [this, channel] (std::function<void (ArpSettings&)> change) {
            engine.editSong ([channel, change] (Song& s) { change (s.channels[(std::size_t) channel].arp); });
        };
        juce::PopupMenu arpMenu;
        const char* directions[] = { TR_NOOP ("Off"), TR_NOOP ("Up"), TR_NOOP ("Down"), TR_NOOP ("Up and down"), TR_NOOP ("Random") };

        for (int d = 0; d < 5; ++d)
            arpMenu.addItem (tr (directions[d]), true, arp.direction == d, [set, d] { set ([d] (ArpSettings& a) { a.direction = d; }); });

        arpMenu.addSeparator();
        juce::PopupMenu range, speed, gate, repeat;

        for (int o = 1; o <= 4; ++o)
            range.addItem (o == 1 ? tr ("1 octave") : tr ("{0} octaves", { juce::String (o) }), true, arp.range == o, [set, o] { set ([o] (ArpSettings& a) { a.range = o; }); });

        const std::pair<const char*, float> speeds[] = { { "1/4", 1.0f }, { "1/8", 0.5f }, { TR_NOOP ("1/8 triplet"), 1.0f / 3.0f },
                                                          { "1/16", 0.25f }, { TR_NOOP ("1/16 triplet"), 1.0f / 6.0f }, { "1/32", 0.125f } };
        for (const auto& [name, beats] : speeds)
            speed.addItem (tr (name), true, std::abs (arp.stepBeats - beats) < 1e-4f, [set, b = beats] { set ([b] (ArpSettings& a) { a.stepBeats = b; }); });

        for (int g : { 25, 50, 75, 100 })
            gate.addItem (juce::String (g) + "%", true, std::abs (arp.gate - g / 100.0f) < 1e-4f, [set, g] { set ([g] (ArpSettings& a) { a.gate = g / 100.0f; }); });

        for (int n : { 1, 2, 3, 4 })
            repeat.addItem (juce::String (n) + "x", true, arp.repeat == n, [set, n] { set ([n] (ArpSettings& a) { a.repeat = n; }); });

        arpMenu.addSubMenu (tr ("Range"), range);
        arpMenu.addSubMenu (tr ("Speed"), speed);
        arpMenu.addSubMenu (tr ("Gate"), gate);
        arpMenu.addSubMenu (tr ("Repeat"), repeat);
        menu.addSubMenu (arp.enabled() ? tr ("Arpeggiator (on)") : tr ("Arpeggiator"), arpMenu);
    }

    // --- second column: the channel's steps in the current pattern ---
    menu.addColumnBreak();
    // FL's Cut / Copy / Paste (REA round 170a §1): the selected channels' steps and notes, as Ctrl+X / C / V
    {
        const auto& song = engine.getSong();
        const auto& selection = engine.getSelectedChannels();
        const auto& notes = song.activePattern().notes;
        const auto hasNotes = std::any_of (notes.begin(), notes.end(), [&selection] (const Note& n) {
            return std::binary_search (selection.begin(), selection.end(), n.channel);
        });
        menu.addItem (theme::mnemonic (tr ("Cut"), 't') + menuKey ("rack.cut", "Ctrl+X"), hasNotes, false, [this] { cutSelected(); });
        menu.addItem (theme::mnemonic (tr ("Copy"), 'o') + menuKey ("rack.copy", "Ctrl+C"), hasNotes, false, [this] { copySelected(); });
        menu.addItem (theme::mnemonic (tr ("Paste"), 'p') + menuKey ("rack.paste", "Ctrl+V"), ! stepClipboard.empty() || windowclip::hasIncoming (crossclipboard::Kind::steps), false,
                      [this] { pasteSelected(); });
    }
    menu.addSeparator();
    menu.addItem (theme::mnemonic (tr ("Fill each 2 steps"), '2'), [this] { fillSelected (2); });
    menu.addItem (theme::mnemonic (tr ("Fill each 4 steps"), '4'), [this] { fillSelected (4); });
    menu.addItem (theme::mnemonic (tr ("Fill each 8 steps"), '8'), [this] { fillSelected (8); });
    menu.addItem (theme::mnemonic (tr ("Advanced fill..."), 'f'), [this, channel] { showEuclideanFill (channel); });
    menu.addSeparator();
    menu.addItem (tr ("Rotate left") + menuKey ("rack.rotateLeft", "Ctrl+Shift+Left"), [this] { rotateSelected (-1); });
    menu.addItem (tr ("Rotate right") + menuKey ("rack.rotateRight", "Ctrl+Shift+Right"), [this] { rotateSelected (1); });
    menu.addSeparator();
    {
        // FL's "Receive notes from" (round 165f-rack): a MIDI input device (any or one MIDI channel) plays only this channel
        juce::PopupMenu receive;
        receive.addItem (theme::mnemonic (tr ("Unlock"), 'u'), ! c.receiveFrom.empty(), false, [this, channel] {
            engine.editSong ([channel] (Song& s) {
                s.channels[(std::size_t) channel].receiveFrom.clear();
                s.channels[(std::size_t) channel].receiveMidiChannel = 0;
            });
        });
        receive.addSeparator();
        auto lockTo = [this, channel] (std::string device, int midiChannel) {
            engine.editSong ([channel, device, midiChannel] (Song& s) {
                // one device + MIDI channel plays one channel: another channel that had it lets go
                for (auto& other : s.channels)
                    if (other.receiveFrom == device && other.receiveMidiChannel == midiChannel)
                        other.receiveFrom.clear();
                s.channels[(std::size_t) channel].receiveFrom = device;
                s.channels[(std::size_t) channel].receiveMidiChannel = midiChannel;
            });
        };
        const auto devices = engine.getMidiInputNames(); // (issue #474: the raw MIDI ports too)
        for (const auto& d : devices)
        {
            const auto name = d.toStdString();
            juce::PopupMenu channels;
            channels.addItem (tr ("Any MIDI channel"), true, c.receiveFrom == name && c.receiveMidiChannel == 0, [lockTo, name] { lockTo (name, 0); });
            for (int m = 1; m <= 16; ++m)
                channels.addItem (tr ("MIDI channel {0}", { juce::String (m) }), true, c.receiveFrom == name && c.receiveMidiChannel == m,
                                  [lockTo, name, m] { lockTo (name, m); });
            receive.addSubMenu (d, channels, true, nullptr, c.receiveFrom == name);
        }
        // a device of the project that is not connected now stays listed
        if (! c.receiveFrom.empty() && ! devices.contains (lynx::utf8text::toJuce (c.receiveFrom)))
            receive.addItem (lynx::utf8text::toJuce (c.receiveFrom) + " (" + tr ("not connected") + ")", false, true, [] {});
        if (devices.isEmpty() && c.receiveFrom.empty())
            receive.addItem (tr ("No MIDI input device"), false, false, [] {});
        menu.addSubMenu (theme::mnemonic (c.receiveFrom.empty() ? tr ("Receive notes from") : tr ("Receive notes from") + " (" + tr ("locked") + ")", 'n'), receive);
    }
    {
        // FL's "Burn MIDI to" (round 165f-rack): what the channel plays (loops, swing, time, arpeggiator, echo) as notes
        juce::PopupMenu burn;
        burn.addItem (theme::mnemonic (tr ("Current pattern"), 'c'), [this, channel] { burnMidi (channel, false); });
        burn.addItem (theme::mnemonic (tr ("New pattern"), 'n'), [this, channel] { burnMidi (channel, true); });
        menu.addSubMenu (tr ("Burn MIDI to"), burn);
        // its loop point in this pattern (FL's advanced looping control menu)
        const auto& song = engine.getSong();
        const auto& p = song.activePattern();
        const auto setting = channelloops::effectiveSetting (p, channel, rowUnit (channel));
        juce::PopupMenu loop;
        loop.addItem (tr ("Don't loop"), true, setting == ChannelLoop::dontLoop && p.loopOn, [this, channel] { setLoopPoint (channel, ChannelLoop::dontLoop); });
        loop.addItem (tr ("Step"), true, p.loopOn && setting == ChannelLoop::nextStep, [this, channel] { setLoopPoint (channel, ChannelLoop::nextStep); });
        loop.addItem (tr ("Beat"), true, p.loopOn && setting == ChannelLoop::nextBeat, [this, channel] { setLoopPoint (channel, ChannelLoop::nextBeat); });
        loop.addItem (tr ("Bar"), true, p.loopOn && setting == ChannelLoop::nextBar, [this, channel] { setLoopPoint (channel, ChannelLoop::nextBar); });
        loop.addSeparator();
        loop.addItem (tr ("Set to next beat"), [this, channel] { setLoopPoint (channel, 1000 + ChannelLoop::nextBeat); });
        loop.addItem (tr ("Set to next bar"), [this, channel] { setLoopPoint (channel, 1000 + ChannelLoop::nextBar); });
        loop.addSeparator();
        loop.addItem (tr ("Burn to pattern"), loopStepsOf (channel) > 0, false, [this, channel] {
            engine.editSong ([channel] (Song& s) { channelloops::burnChannel (s.activePattern(), channel, s.meter(), rowgrid::stepTicks (s, channel)); });
            repaint();
        });
        menu.addSubMenu (setting > 0 && p.loopOn ? tr ("Loop point ({0} steps)", { juce::String (setting) }) : tr ("Loop point"), loop);
        // round 190y6 (issue #451, a LYNX extra): the row's step length (polyrhythm); its loop point counts these steps
        if (rowgrid::offered() && c.instrument != InstrumentKind::audioClip)
            menu.addSubMenu (tr ("Step length ({0})", { juce::String (rowgrid::rateName (rowUnit (channel))) }), rateMenu (channel));
    }
    // FL's "Create DirectWave instrument..." (round 165f-rack): the instrument sampled key by key into a Sampler channel
    menu.addItem (tr ("Create sampled instrument..."), c.instrument != InstrumentKind::audioClip && c.instrument != InstrumentKind::controller,
                  false, [this, channel] { showAutoSamplerDialog (engine, channel); });
    menu.addSeparator();
    menu.addItem (tr ("Swing mix ({0})...", { juce::String (juce::roundToInt (c.swingMix * 100.0f)) + "%" }),
                  [this, channel] { setSwingMixOfSelected (channel); });
    menu.addItem (tr ("Clear notes in this pattern"), [this, channel] {
        engine.editSong ([channel] (Song& s) {
            auto& notes = s.activePattern().notes;
            notes.erase (std::remove_if (notes.begin(), notes.end(), [channel] (const Note& n) { return n.channel == channel; }),
                         notes.end());
        });
    });

    // organisation (acts on the selection; FL keeps these in the rack's options menu)
    menu.addSeparator();
    menu.addItem (tr ("Move up") + menuKey ("rack.moveUp", "Alt+Up"), engine.getSelectedChannels().front() > 0, false, [this] { moveSelected (-1); });
    menu.addItem (tr ("Move down") + menuKey ("rack.moveDown", "Alt+Down"), engine.getSelectedChannels().back() < count - 1, false, [this] { moveSelected (1); });
    menu.addItem (tr ("Route to free mixer track") + menuKey ("rack.sendToInserts", "Ctrl+L"), [this] { sendSelectedToInserts(); });
    {
        juce::PopupMenu sort;
        sort.addItem (tr ("By name"), [this] { sortChannels (ChannelSort::name); });
        sort.addItem (tr ("By color"), [this] { sortChannels (ChannelSort::colour); });
        sort.addItem (tr ("By mixer insert"), [this] { sortChannels (ChannelSort::insert); });
        sort.addItem (tr ("By type"), [this] { sortChannels (ChannelSort::type); });
        menu.addSubMenu (tr ("Sort channels"), sort);
    }
    menu.addItem (tr ("Select unused channels"), [this] { selectUnused(); });
    menu.addItem (theme::mnemonic (tr ("Group selected..."), 'G') + menuKey ("rack.groupSelected", "Alt+G"), [this] { groupSelected(); });
    menu.addItem (tr ("Transpose selected..."), [this] { transposeSelected(); }); // (round 190ri, FL's Channel rack menu item)
    return menu;
}

void ChannelRackComponent::showChannelMenu (int channel)
{
    auto menu = buildChannelMenu (channel);
    menuui::apply (menu, "Channel Rack channel"); // round 190tr (#300): the user's menu (Customize › Menus)
    // round 190yv (a11yKeyboard 4d044a): from the keyboard (Shift+F10 / Menu key) at the channel button, not the mouse
    menu.showMenuAsync (ui::menukey::place (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition()));
}

// round 190zg-b (K-a11yKeyboard 8571de): the selected channel's menu (the one its button's right-click opens) for the command
// palette
juce::PopupMenu ChannelRackComponent::contextMenuForPalette (juce::String& title)
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    title = {};
    if (channel < 0 || channel >= (int) song.channels.size())
        return {};
    title = tr ("Channel: {0}", { lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) });
    auto menu = buildChannelMenu (channel);
    menuui::apply (menu, "Channel Rack channel");
    return menu;
}

bool ChannelRackComponent::openContextMenuFromKeyboard()
{
    // round 190yv (a11yKeyboard 4d044a): the selection's menu, as a right-click on its button opens it. A selected
    // automation clip row alone (autoOnly) first, else the primary selected channel
    const auto& song = engine.getSong();
    if (autoOnly && ! autoSelected.empty() && autoSelected.front() < (int) song.automations.size())
    {
        const auto automation = autoSelected.front();
        const ui::menukey::ScopedAnchor anchor (ui::menukey::anchorFor (*this, automationRowBounds (automation).withX (stickyX + nameLeft()).withWidth (nameWidth)));
        showAutomationMenu (automation);
        return true;
    }
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    const auto button = juce::Rectangle<int> (stickyX + nameLeft(), rowY (channel), nameWidth, rowHeight);
    const ui::menukey::ScopedAnchor anchor (ui::menukey::anchorFor (*this, button));
    showChannelMenu (channel);
    return true;
}

juce::String flEngineName (const natives::InstrumentEngine& e)
{
    const auto name = lynx::utf8text::toJuce (e.name);
    if (! natives::available (e, flStudioAccess()))
    {
        if (const auto why = natives::needsText (e.kind); ! why.empty()) // (round 190rh: what is missing, not only that it is)
            return tr (why.c_str(), { name });
        return tr ("{0} (requires FL Studio)", { name });
    }
    return e.beta ? tr ("{0} (beta)", { name }) : name;
}

void ChannelRackComponent::openNewGenerator (int row, InstrumentKind kind)
{
    switch (kind)
    {
        case InstrumentKind::kick: case InstrumentKind::snare: case InstrumentKind::hat: case InstrumentKind::clap:
        case InstrumentKind::synth: case InstrumentKind::sampler: case InstrumentKind::audioClip:
            return; // (LYNX's drums and synth: no window, as before)
        case InstrumentKind::plugin:
            openPluginWindow (row); // the plugin opens when added
            openEditorRow = row;
            return;
        case InstrumentKind::patcher:
            PatcherWindows::openChannel (engine, row);
            return;
        default:
            openChannelSettings (engine, row);
            return;
    }
}

void ChannelRackComponent::addInstrumentItems (juce::PopupMenu& menu, int insertAt)
{
    // a new channel at the end (insertAt < 0) or at a row; the list is the one Replace › shows (issue #18)
    quickpick::addGeneratorMenu (menu, engine, [this, insertAt] (ChannelDef c) { addGeneratorChannel (std::move (c), insertAt); },
                                 [this, insertAt] { chooseSample (-1, insertAt); }, nullptr, this);
}

void ChannelRackComponent::addGeneratorChannel (ChannelDef c, int insertAt)
{
    int index = 0;
    if (filterGroup >= 0 && c.group < 0)
        c.group = filterGroup;
    const auto kind = c.instrument;
    if (! engine.editSongOrCancel ([&] (Song& s) {
        c.mixerTrack = newChannelInsert (s, layoutstyle::current()); // (round 190rs D-3: the Master in the Pattern layout, as FL)
        index = insertAt < 0 ? (s.channels.push_back (c), (int) s.channels.size() - 1) : insertChannel (s, insertAt, c);
    }))
        return; // (round 192a: the user did not want to wait for the plugin)
    selectionAnchor = index;
    selectRows ({ index }, index);
    revealRow (index);
    openNewGenerator (index, kind);
    if (onGeneratorAdded) // (round 191u f1)
        onGeneratorAdded();
}

void ChannelRackComponent::showAddChannelMenu (int insertAt)
{
    juce::PopupMenu menu;
    // FL's renamed plugins first (issue #11): "1_Synth" renamed in the Browser's Plugin database is added by typing 1
    std::vector<quickpick::Pick> picks;
    if (insertAt < 0)
        picks = quickpick::renamedGenerators (engine, [safe = juce::Component::SafePointer<ChannelRackComponent> (this)] (ChannelDef c) {
            if (safe != nullptr)
                safe->addChannel (std::move (c), true);
        });
    quickpick::addPicks (menu, picks);
    // the generators under FL's Plugin database categories and the user's folders (rounds 166f, 170b: addGeneratorMenu)
    addInstrumentItems (menu, insertAt);
    quickpick::addFolderViewItems (menu, engine); // FL: Categories / Simple / Tree at the bottom
    quickpick::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), std::move (picks));
}

juce::File ChannelRackComponent::channelStateFolder()
{
    return platform::documentsFolder().getChildFile ("LYNX/Channel states");
}

void ChannelRackComponent::saveChannelState (int channel)
{
    const auto& c = engine.getSong().channels[(std::size_t) channel];
    const auto folder = channelStateFolder();
    folder.createDirectory();
    const auto name = juce::File::createLegalFileName (lynx::utf8text::toJuce (c.name)).trim();
    fileChooser = lynx::ui::makeFileChooser (tr ("Save channel state as..."), folder.getChildFile ((name.isEmpty() ? juce::String ("Channel") : name) + ".lynxchannel"),
                                             "*.lynxchannel");
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                              | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this, channel] (const juce::FileChooser& chooser) {
                                 auto file = chooser.getResult();
                                 if (file == juce::File() || channel >= (int) engine.getSong().channels.size())
                                     return;
                                 file = file.withFileExtension ("lynxchannel");
                                 const auto bytes = ProjectFile::channelStateBytes (engine.getSong().channels[(std::size_t) channel]);
                                 if (! safewrite::replaceWithData (file, bytes.data(), bytes.size()))
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save channel state as..."),
                                                                             tr ("Could not write {0}", { file.getFullPathName() }));
                             });
}

void ChannelRackComponent::openChannelState (int channel)
{
    fileChooser = lynx::ui::makeFileChooser (tr ("Browse channel states"), channelStateFolder(), "*.lynxchannel");
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this, channel] (const juce::FileChooser& chooser) {
                                 juce::MemoryBlock data;
                                 if (! chooser.getResult().loadFileAsData (data) || channel >= (int) engine.getSong().channels.size())
                                     return;
                                 const auto* p = static_cast<const std::uint8_t*> (data.getData());
                                 auto loaded = ProjectFile::channelFromStateBytes (std::vector<std::uint8_t> (p, p + data.getSize()));
                                 if (! loaded)
                                 {
                                     juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Browse channel states"),
                                                                             tr ("This file is not a channel state LYNX SHARE can read."));
                                     return;
                                 }
                                 closeEditor (channel);
                                 engine.editSongStructural ([channel, def = *loaded] (Song& s) mutable {
                                     if (channel >= (int) s.channels.size())
                                         return;
                                     auto& old = s.channels[(std::size_t) channel];
                                     def.mixerTrack = old.mixerTrack; // (the channel keeps its place in the mix and its filter group)
                                     def.group = old.group;
                                     old = std::move (def);
                                 });
                             });
}

void ChannelRackComponent::chooseSample (int channel, int insertAt)
{
    fileChooser = lynx::ui::makeFileChooser (tr ("Choose sample"), juce::File(), engine.getSampleLibrary().wildcard());
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, channel, insertAt] (const juce::FileChooser& chooser) {
                                  if (! chooser.getResult().existsAsFile())
                                      return;
                                  if (channel >= 0 || insertAt < 0)
                                  {
                                      assignSample (channel, chooser.getResult());
                                      return;
                                  }
                                  // Insert › Sampler (choose file)...: a new sampler channel at the row
                                  if (engine.getSampleLibrary().load (chooser.getResult().getFullPathName()) == nullptr)
                                      return assignSample (channel, chooser.getResult()); // (its "could not read" message)
                                  ChannelDef c;
                                  c.instrument = InstrumentKind::sampler;
                                  c.samplePath = chooser.getResult().getFullPathName().toStdString();
                                  c.name = chooser.getResult().getFileNameWithoutExtension().toStdString();
                                  if (filterGroup >= 0)
                                      c.group = filterGroup;
                                  int index = 0;
                                  engine.editSong ([&] (Song& s) {
                                      c.mixerTrack = newChannelInsert (s, layoutstyle::current()); // (round 190rs D-3)
                                      index = insertChannel (s, std::min (insertAt, (int) s.channels.size()), c);
                                  });
                                  selectionAnchor = index;
                                  selectRows ({ index }, index);
                                  revealRow (index);
                              });
}

void ChannelRackComponent::assignSample (int channel, const juce::File& file)
{
    // FL's .speech files open the Speech properties first, like FL's channel load does (round 168b); the file it
    // returns (the edited copy, or this one) goes into the channel
    if (file.hasFileExtension ("speech"))
    {
        speechui::editThenLoad (engine, file, [safe = juce::Component::SafePointer<ChannelRackComponent> (this), channel] (const juce::File& f) {
            if (safe != nullptr)
                safe->assignSampleNow (channel, f);
        });
        return;
    }
    assignSampleNow (channel, file);
}

void ChannelRackComponent::assignSampleNow (int channel, const juce::File& file)
{
    if (engine.getSampleLibrary().load (file.getFullPathName()) == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Sample"),
                                                tr ("Could not read {0}", { file.getFileName() }));
        return;
    }

    const auto path = file.getFullPathName().toStdString();
    const auto name = file.getFileNameWithoutExtension().toStdString();

    engine.editSong ([channel, path, name] (Song& s) {
        const auto isNew = channel < 0 || channel >= (int) s.channels.size();
        const auto freeInsert = isNew ? newChannelInsert (s, layoutstyle::current()) : 0; // (round 190rs D-3)
        auto& c = isNew ? s.channels.emplace_back() : s.channels[(std::size_t) channel];

        if (isNew)
            c.mixerTrack = freeInsert;
        // (an audio clip channel stays one: as a Sampler its Playlist clips went silent, round 190ax)
        audioclips::loadSampleInto (c, path, name, flsettings::options().autoNameChannels.load());
    });

    if (channel < 0)
        engine.setSelectedChannel ((int) engine.getSong().channels.size() - 1);
}

void ChannelRackComponent::openPluginWindow (int channel)
{
    // Online Sessions P5-A1: a plugin the session's host plays for this channel opens its parameter editor
    if (channel >= 0 && channel < (int) engine.getSong().channels.size()
        && liveui::showHostedEditor ({ { live::Kind::channel, engine.getSong().channels[(std::size_t) channel].uid, 0 }, -1 }))
        return;
    auto instrument = engine.getChannelInstrument (channel);

    if (auto* plugin = dynamic_cast<PluginInstrument*> (instrument.get()))
    {
        // round 190ao: the same channel's window again, after a reload (the channel is found again by its instance tag:
        // channels may have moved since)
        auto reopen = [safe = juce::Component::SafePointer<ChannelRackComponent> (this), tag = engine.getSong().channels[(std::size_t) channel].instance.id] {
            if (safe == nullptr)
                return;
            const auto& channels = safe->engine.getSong().channels;
            for (std::size_t i = 0; i < channels.size(); ++i)
                if (channels[i].instance.id == tag && channels[i].instrument == InstrumentKind::plugin)
                {
                    if (safe->engine.hostedPluginDown ({ (int) i, -1, -1 }))
                        PluginWindows::reload (safe->engine, { { (int) i, -1, -1 } });
                    if (! safe->engine.hostedPluginDown ({ (int) i, -1, -1 }))
                        safe->openPluginWindow ((int) i);
                    return;
                }
        };
        // crashed inside a call (not called again: its window would call into it), or its separate process died:
        // "Reload" starts it again without reopening the project
        if (engine.hostedPluginDown ({ channel, -1, -1 }))
        {
            PluginWindows::promptReload (engine, { channel, -1, -1 }, [safe = juce::Component::SafePointer<ChannelRackComponent> (this), channel] {
                if (safe != nullptr)
                    safe->openPluginWindow (channel);
            });
            return;
        }
        PluginWindows::WrapperContext context { &engine, [channel] (Song& song) -> PluginRef* {
                                                    return channel < (int) song.channels.size() ? &song.channels[(std::size_t) channel].plugin : nullptr;
                                                }, true, -1, -1, {}, {} };
        context.reload = reopen;
        context.down = [weak = std::weak_ptr<Instrument> (instrument)] {
            const auto held = weak.lock();
            auto* p = dynamic_cast<PluginInstrument*> (held.get());
            return p != nullptr && p->hasCrashed();
        };
        PluginWindows::open (instrument, plugin->getInstance(),
                             lynx::utf8text::toJuce (engine.getSong().channels[(std::size_t) channel].name), std::move (context));
        return;
    }

    // round 190qx: a notice, not a box to click away (the plugin's name in it)
    const auto& channels = engine.getSong().channels;
    ui::pluginNotLoaded (juce::isPositiveAndBelow (channel, (int) channels.size()) ? lynx::utf8text::toJuce (channels[(std::size_t) channel].plugin.name) : juce::String());
}

// The channel's Misc page (FL's "Miscellaneous functions"). Round 191y: a hosted plugin that runs shows it as the third
// tab of its own window, as FL's wrapper does; any other channel (and a plugin that is missing or down) in the channel
// window's Misc tab.
void ChannelRackComponent::openMisc (int channel)
{
    const auto& channels = engine.getSong().channels;
    if (juce::isPositiveAndBelow (channel, (int) channels.size()) && channels[(std::size_t) channel].instrument == InstrumentKind::plugin
        && ! engine.hostedPluginDown ({ channel, -1, -1 }))
        if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
        {
            openPluginWindow (channel);
            if (PluginWindows::showWindowPage (plugin->getInstance(), 2))
                return;
        }
    openChannelMisc (engine, channel);
}

void ChannelRackComponent::rename (int channel)
{
    const auto& c = engine.getSong().channels[(std::size_t) channel];
    // issue #201 (round 190ll, core/SelectionRename.h): a new colour goes to every selected channel (the name to this one)
    const auto targets = selrename::targets (channel, engine.getSelectedChannels());
    // issue #220 (round 190ng): FL's "Rename, color and icon" sets the channel's icon in the same window
    showNameColourIconDialog (tr ("Rename channel"), lynx::utf8text::toJuce (c.name), c.colour, c.icon,
                              [this, channel, targets, oldName = c.name, oldColour = c.colour, oldIcon = c.icon] (const juce::String& name, std::uint32_t colour, int icon) {
                                  if (channel < (int) engine.getSong().channels.size())
                                      engine.editSong ([channel, targets, icon, oldIcon, r = selrename::Result { oldName, name.toStdString(), oldColour, colour }] (Song& s) {
                                          selrename::applyToChannels (s, channel, targets, r);
                                          if (icon >= 0 && icon != oldIcon && channel < (int) s.channels.size())
                                              s.channels[(std::size_t) channel].icon = icon;
                                      });
                              });
}

namespace
{
// Live's "Slice to Drum Rack" (round 190ec): Simpler in Slicing mode → a Drum Rack on the same track, one pad per slice
// (Live's Default slicing facts: gated, choke group 1), no clip. LYNX: the Sampler channel's own slices if it has them,
// else its transients (a .speech sample: its words), inside its played region; the channel keeps its name, insert,
// levels and colour.
void sliceChannelToDrumRack (AudioEngine& engine, int channel)
{
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size())
        return;
    const auto& c = song.channels[(std::size_t) channel];
    const auto sample = engine.getSampleLibrary().load (lynx::utf8text::toJuce (c.samplePath));
    if (sample == nullptr || sample->frames() == 0)
        return;
    auto starts = std::make_shared<std::vector<float>> (c.sampler.slices);
    const auto detect = starts->empty();
    if (detect && juce::File (lynx::utf8text::toJuce (c.samplePath)).hasFileExtension ("speech") && ! sample->markerStarts.empty())
        for (const auto start : sample->markerStarts)
            starts->push_back ((float) ((double) start / (double) sample->frames()));
    // round 190wr (audit W2 X3): the transients on a worker behind a progress window; the rack goes to the channel when
    // it still plays the same sample. Round 190zk-C: the transients are shown first (ui/SlicePreview: live sensitivity)
    const auto make = [&engine, channel, path = c.samplePath] (std::shared_ptr<std::vector<float>> found) {
                         const auto& now = engine.getSong();
                         if (channel >= (int) now.channels.size() || now.channels[(std::size_t) channel].samplePath != path)
                             return;
                         const auto& ch = now.channels[(std::size_t) channel];
                         const auto from = std::clamp (ch.sampler.regionStart, 0.0f, 1.0f), to = std::clamp (ch.sampler.regionEnd, from, 1.0f);
                         const auto slices = rack::slicesInRegion (*found, from, to);
                         const auto stem = juce::File (lynx::utf8text::toJuce (path)).getFileNameWithoutExtension().toStdString();
                         auto drum = rack::sliceToDrumRack (path, slices, stem.empty() ? ch.name : stem, rack::SliceTemplate::gated, to);
                         engine.editSong ([channel, patcher = std::move (drum.patcher)] (Song& s) {
                             if (channel >= (int) s.channels.size())
                                 return;
                             auto& c2 = s.channels[(std::size_t) channel];
                             c2.instrument = InstrumentKind::patcher;
                             c2.patcher = patcher;
                             c2.sampler.slices.clear();
                         });
                     };
    if (detect && starts->empty())
    {
        ui::SlicePreviewRequest request;
        request.title = tr ("Slice to Drum Rack");
        request.sample = sample;
        request.maxSlices = rack::maxSlicePads;
        request.regionStart = c.sampler.regionStart;
        request.regionEnd = c.sampler.regionEnd;
        request.commit = [make] (std::vector<float> slices) { make (std::make_shared<std::vector<float>> (std::move (slices))); };
        ui::showSlicePreview (engine, std::move (request));
        return;
    }
    make (starts);
}
} // namespace

void ChannelRackComponent::sliceChannel (int channel)
{
    const auto& song = engine.getSong();
    const auto& c = song.channels[(std::size_t) channel];
    const auto sample = engine.getSampleLibrary().load (lynx::utf8text::toJuce (c.samplePath));

    if (sample == nullptr || sample->frames() == 0)
        return;

    // a spoken .speech sample is cut at its words (FL hands its words to the slicer as a Zero-X grid; round 168b)
    auto found = std::make_shared<std::vector<float>>();
    const auto speech = juce::File (lynx::utf8text::toJuce (c.samplePath)).hasFileExtension ("speech") && ! sample->markerStarts.empty();
    if (speech)
        for (const auto start : sample->markerStarts)
            found->push_back ((float) ((double) start / (double) sample->frames()));
    // round 190wr (audit W2 X3): the transients on a worker behind a progress window. Round 190zk-C: they are shown
    // first (ui/SlicePreview: live sensitivity, OK makes the slices); a .speech sample keeps its words
    const auto make = [safe = juce::Component::SafePointer<ChannelRackComponent> (this), channel, sample, path = c.samplePath] (const std::vector<float>& slices) {
        if (safe != nullptr && channel < (int) safe->engine.getSong().channels.size()
            && safe->engine.getSong().channels[(std::size_t) channel].samplePath == path)
            safe->sliceChannelAt (channel, *sample, slices);
    };
    if (speech)
    {
        make (*found);
        return;
    }
    ui::SlicePreviewRequest request;
    request.title = tr ("Slice");
    request.sample = sample;
    request.regionStart = c.sampler.regionStart;
    request.regionEnd = c.sampler.regionEnd;
    request.commit = [make] (std::vector<float> slices) { make (slices); };
    ui::showSlicePreview (engine, std::move (request));
}

void ChannelRackComponent::sliceChannelAt (int channel, const SampleData& sampleData, const std::vector<float>& slices)
{
    const auto& song = engine.getSong();
    const auto& c = song.channels[(std::size_t) channel];
    const auto* sample = &sampleData;
    const auto seconds = (double) sample->frames() / sample->sampleRate;
    const auto ticksPerSecond = song.bpm * ppq / 60.0;
    const auto name = c.name + " (slices)";

    engine.editSong ([&] (Song& s) {
        s.channels[(std::size_t) channel].sampler.slices = slices;

        // pattern that plays the slices in their original order and timing (at the project BPM)
        auto& p = s.patterns.emplace_back();
        p.name = name;

        for (std::size_t i = 0; i < slices.size(); ++i)
        {
            const auto start = slices[i] * seconds;
            const auto end = i + 1 < slices.size() ? slices[i + 1] * seconds : seconds;
            Note n;
            n.start = (std::int64_t) std::llround (start * ticksPerSecond);
            n.length = std::max<std::int64_t> (1, (std::int64_t) std::llround ((end - start) * ticksPerSecond));
            n.key = 60 + (int) i;
            n.channel = channel;
            p.notes.push_back (n);
        }

        p.sortNotes();
        s.currentPattern = (int) s.patterns.size() - 1;
    });
}

bool ChannelRackComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (SampleLibrary::isSampleFile (juce::File (f)) || juce::File (f).hasFileExtension ("sf2;sf3;sfz")
            || isSamplerInstrumentFile (juce::File (f)) // (.dwp / .dwb / .gig / .nki: round 190ii)
            || workflowextras::isMidiFile (f))          // (a .mid from Finder or a plugin's MIDI drag)
            return true;

    return false;
}

void ChannelRackComponent::fileDragEnter (const juce::StringArray& files, int x, int y)
{
    fileDragMove (files, x, y);
}

void ChannelRackComponent::fileDragMove (const juce::StringArray&, int x, int y)
{
    // FL 2026 (seen in round 190qj, shots/fl/fl-rack-drag-*.png): a file dragged over a channel outlines that channel's
    // name button (the drop goes into it); below the channels a line under the last one marks where a new channel goes
    int row = 0;
    const auto area = areaAt (x, y, row);
    const auto channels = (int) engine.getSong().channels.size();
    const auto onRow = ! (area == Area::none || area == Area::addRow || isAutomationArea (area)) && row >= 0 && row < channels;
    const auto shown = onRow ? row : newChannelDrop; // (the same targets as filesDropped)
    if (shown == fileDropRow)
        return;
    fileDropRow = shown;
    repaint(); // (a drag move is rare: the old and the new mark)
}

void ChannelRackComponent::fileDragExit (const juce::StringArray&)
{
    if (fileDropRow == noDrop)
        return;
    fileDropRow = noDrop;
    repaint();
}

// The drop mark (FL's): the target channel's name button outlined, or a line under the last channel for a new one
void ChannelRackComponent::paintFileDropTarget (juce::Graphics& g)
{
    using namespace theme::colour;
    g.setColour (accent);
    if (fileDropRow == newChannelDrop)
    {
        const auto y = (float) rowY ((int) engine.getSong().channels.size()) - 1.0f;
        g.fillRect (juce::Rectangle<float> ((float) (stickyX + nameLeft()), y - 1.0f, (float) nameWidth, 2.0f));
        return;
    }
    const auto name = juce::Rectangle<float> ((float) (stickyX + nameLeft()), (float) rowY (fileDropRow) + 3.0f, (float) nameWidth,
                                              (float) rowHeight - 6.0f);
    ui::paths::drawRoundedRectangle (g, name.reduced (0.5f), theme::radius::sm, 1.5f);
}

// A MIDI file dropped on a channel's row (FL 2026, seen in round 190qj): FL's "Import MIDI data" window for an import into
// that channel (which tracks / MIDI channels, Blend with existing data, Realign events, Import time signatures, Import
// zero velocity notes), the same window and import as the Piano roll's "Import .mid into this channel..."; with Shift
// held FL imports at once with the window's last choices. Dropped below the channels: FL's full window (new channels,
// File › Import › MIDI file).
void ChannelRackComponent::importMidiOnChannel (int channel, const juce::File& file, bool withWindow)
{
    if (channel < 0)
    {
        if (onImportMidiFile)
            onImportMidiFile (file);
        return;
    }
    const auto& song = engine.getSong();
    if (song.patterns.empty() || channel >= (int) song.channels.size())
        return;
    if (refuseFrozenEdit (channel)) // (a frozen channel plays its rendered audio: notes would not be heard)
        return;

    juce::String error;
    const auto parsed = MidiFileIo::parseFile (file, error);
    if (! parsed)
    {
        ui::postNotice ({ tr ("{0} could not be read: {1}", { file.getFileName(), error }), {} }, 4000);
        return;
    }
    const auto midi = *parsed;
    juce::Component::SafePointer<ChannelRackComponent> safe (this);
    const auto import = [safe, channel, midi, name = file.getFileName()] (const midiimport::Options& options) {
        if (safe == nullptr || channel >= (int) safe->engine.getSong().channels.size())
            return;
        if (midiimport::groups (midi, options).empty()) // (a file with no notes leaves no undo step)
        {
            ui::postNotice ({ tr ("{0} has no notes", { name }), {} }, 4000);
            return;
        }
        std::string err;
        std::vector<int> added;
        safe->engine.editSong ([&] (Song& s) { added = midiimport::importIntoChannel (s, channel, midi, options, err); });
        if (! added.empty())
            safe->engine.setSelectedChannel (channel);
    };
    if (! withWindow)
    {
        import (channelMidiImportOptions());
        return;
    }
    showMidiImportDialog (file.getFileName(), midi, channelMidiImportOptions(), true, [import] (const midiimport::Options& o) {
        channelMidiImportOptions() = o; // (FL keeps the window's choices)
        import (o);
    });
}

bool ChannelRackComponent::pasteSystemFiles()
{
    const auto files = osclip::filesToPaste (! stepClipboard.empty() || windowclip::hasIncoming (crossclipboard::Kind::steps),
                                             [this] (const juce::String& f) { return isInterestedInFileDrag ({ f }); });
    if (files.isEmpty())
        return false;
    pastingFiles = true;
    filesDropped (files, -1, -1); // (no row there: new channels, as a drop below the channels)
    pastingFiles = false;
    return true;
}

void ChannelRackComponent::filesDropped (const juce::StringArray& files, int x, int y)
{
    // round 190rw (Q1): several files dropped at once are one undo step, not one per file
    const AudioEngine::UndoGesture dropStarts (engine, AudioEngine::UndoGesture::begin);
    const struct DropEnds
    {
        AudioEngine& e;
        ~DropEnds() { const AudioEngine::UndoGesture ends (e, AudioEngine::UndoGesture::end); }
    } dropEnds { engine };
    if (fileDropRow != noDrop) // (the drag's mark goes with the drop, even if no exit arrives)
    {
        fileDropRow = noDrop;
        repaint();
    }
    int row = 0;
    const auto area = pastingFiles ? Area::none : areaAt (x, y, row);
    auto target = (area == Area::none || area == Area::addRow || isAutomationArea (area)) ? -1 : row; // (190oo: no channel)
    // round 190oa (DF-101, capture 190oa B1): FL opens a new sample channel's window as it drops, unless Alt is held
    const auto channelsBefore = engine.getSong().channels.size();
    const auto altHeld = juce::ModifierKeys::getCurrentModifiersRealtime().isAltDown();
    const struct OpenAfter
    {
        ChannelRackComponent& rack;
        std::size_t before;
        bool alt;
        ~OpenAfter()
        {
            const auto now = rack.engine.getSong().channels.size();
            const auto last = (int) now - 1;
            if (now > before)
                rack.revealRow (last); // (round 192c: dropped on the add row while the end of the list is out of view)
            if (alt || now <= before || ! rack.isShowing())
                return;
            if (const auto kind = rack.engine.getSong().channels.back().instrument; kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip)
                openChannelSettings (rack.engine, last);
        }
    } openAfter { *this, channelsBefore, altHeld };

    bool midiDone = false;
    for (const auto& f : files)
    {
        const juce::File file (f);

        if (workflowextras::isMidiFile (f))
        {
            // a MIDI file (FL): FL's import window for the channel it was dropped on (Shift: at once), or below the channels
            // FL's full window (new channels). The first one only: several would replace each other.
            if (! midiDone)
                importMidiOnChannel (target, file, ! (shiftDropForTests || juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown()));
            midiDone = true;
            target = -1;
            continue;
        }
        if (file.hasFileExtension ("sf2;sf3") && target >= 0 && target < (int) engine.getSong().channels.size()
            && engine.getSong().channels[(std::size_t) target].instrument == InstrumentKind::directwave)
        {
            // a SoundFont on a DirectWave channel (round 190sx, issue #149): one of its presets as the channel's program
            openSamplerInstrumentFile (engine, file, target);
            target = -1;
            continue;
        }
        if (file.hasFileExtension ("sf2;sf3;sfz"))
        {
            // a SoundFont: into the LYNX Soundfont channel it was dropped on, else a new channel
            openSoundFontFile (engine, file, target);
            target = -1;
            continue;
        }
        if (isSamplerInstrumentFile (file))
        {
            // another sampler's instrument (round 190ii, issue #149): into the DirectWave channel it was dropped on, else
            // a new DirectWave channel
            openSamplerInstrumentFile (engine, file, target);
            target = -1;
            continue;
        }
        if (! SampleLibrary::isSampleFile (file)) // (FL's WavPack pack samples too: round 165q)
            continue;

        assignSample (target, file);
        target = -1; // the remaining files become new channels
    }
}

void ChannelRackComponent::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    // a level drag (AudioEngine::editLevels, round 171c) changed only levels: repaint just the knobs that moved. Round
    // 173f (discussion #10): every mouse move of a Mixer fader resized and repainted the whole rack, which moved nothing
    const auto& channels = engine.getSong().channels;
    if (source == &engine.getLevelsBroadcaster() && shownLevels.size() == channels.size())
    {
        for (std::size_t i = 0; i < channels.size(); ++i)
            if (const std::array<float, 2> now { channels[i].volume, channels[i].pan }; now != shownLevels[i])
            {
                shownLevels[i] = now;
                repaint (knobsBounds (Area::pan, Area::volume, (int) i));
            }
        // round 191p: the MIN / MAX knobs of an automation clip's row are turned through editLevels too
        const auto& automations = engine.getSong().automations;
        for (std::size_t i = 0; i < juce::jmin (automations.size(), shownRanges.size()); ++i)
            if (const std::array<float, 2> now { automations[i].rangeMin, automations[i].rangeMax }; now != shownRanges[i])
            {
                shownRanges[i] = now;
                repaint (knobsBounds (Area::autoMin, Area::autoMax, (int) i));
            }
        return;
    }
    shownLevels.resize (channels.size());
    for (std::size_t i = 0; i < channels.size(); ++i)
        shownLevels[i] = { channels[i].volume, channels[i].pan };
    shownRanges.clear();
    for (const auto& a : engine.getSong().automations)
        shownRanges.push_back ({ a.rangeMin, a.rangeMax });
    updateSize();
    keepSelectedClearOfAddRow();
    repaint();
}

juce::Rectangle<int> ChannelRackComponent::selectorBounds (int row) const
{
    // the whole selector slot (round 190io's tall slot, y + 3 … rowHeight - 6, whose lit pill reaches y + 5: rollup 0.1.30,
    // round 190iy; 190ih's bounds were the slim pill's, so a fading light left its top and bottom rows lit), 1 px around
    return { stickyX + selectLeft(), rowY (row) + 2, selectWidth, rowHeight - 4 };
}

// round 190ih (PLAN R4, DC-8 / DE-6): one step of every channel's activity light; only the selectors whose shade
// changed repaint, so a rack where nothing sounds costs one counter read per channel and no paint; true while a light
// still changes (activity::resting). Round 190xz (audit
// row 294): on the rack's frames (ui/FrameTicker.h, at most ~30 steps a second), not the 30 Hz timer: a new note wakes
// them on the next frame, and a rack covered by other panels presents nothing (its 30 Hz timer kept its docked window presenting ~7 frames a second
// under the maximised Playlist)
bool ChannelRackComponent::updateActivityLights (double elapsedMs)
{
    const auto& song = engine.getSong();
    const auto count = (int) song.channels.size();
    if ((int) activityLights.size() != count)
        activityLights.resize ((std::size_t) count);
    const auto fade = ui::motion::enabled();
    auto moving = false;
    // (round 190y7: the lights go on stepping under a maximised panel's opaque frame, unpainted: with docking off each
    // change made that panel paint the selector again; the rack is painted whole when it shows again)
    const auto covered = ui::hiddenBehindOpaque (*this);
    for (int row = 0; row < count; ++row)
    {
        auto& light = activityLights[(std::size_t) row];
        const auto before = activity::shade (light.level);
        const auto keys = engine.soundingKeys (row);
        const auto sounding = (keys[0] | keys[1]) != 0;
        activity::step (light, engine.noteStrikes (row), sounding, fade, elapsedMs);
        if (activity::shade (light.level) != before && ! covered && isShown (row))
            repaint (selectorBounds (row));
        moving = moving || ! activity::resting (light, sounding, fade);
    }
    return moving;
}

// a light would change at the next step (a new note, a note sounding, a light still lit): cheap, the timer asks it
bool ChannelRackComponent::activityLightsWantFrames() const
{
    const auto count = juce::jmin ((int) activityLights.size(), (int) engine.getSong().channels.size());
    if (count != (int) engine.getSong().channels.size())
        return true;
    const auto fade = ui::motion::enabled();
    for (int row = 0; row < count; ++row)
    {
        const auto keys = engine.soundingKeys (row);
        if (activity::wantsStep (activityLights[(std::size_t) row], engine.noteStrikes (row), (keys[0] | keys[1]) != 0, fade))
            return true;
    }
    return false;
}

void ChannelRackComponent::timerCallback()
{
    // (round 190xz: the lights step on the rack's frames; a note wakes them at once, not at the idle poll's 20 Hz)
    if (! frames.isAttached() && isShowing() && activityLightsWantFrames() && ! nativechild::coveredBySiblingWindows (*this))
        frames.wake();

    // the channels' volume / pan knobs follow their automation (issue #12): only the automated knobs repaint
    if (const auto& shown = engine.getAutomationDisplay(); shown.getGeneration() != shownAutomation)
    {
        shownAutomation = shown.getGeneration();
        std::vector<int> rows;
        for (const auto& t : shown.automatedTargets())
            if (t.kind == AutomationTargetKind::channelVolume || t.kind == AutomationTargetKind::channelPan)
                rows.push_back (t.index);
        if (isShowing())
            for (const auto list : { &rows, &automatedRows })
                for (const auto r : *list)
                    if (r >= 0 && r < (int) engine.getSong().channels.size())
                        repaint (knobsBounds (Area::pan, Area::volume, r));
        automatedRows = std::move (rows);
    }
    followSelectedOnPlayback(); // (round 190zg-b, rack-0117; one flag read while off)
}

void ChannelRackComponent::followSelectedOnPlayback()
{
    if (! focusOnPlayback || ! engine.getTransport().playing.load())
    {
        focusShownFor = -2;
        return;
    }
    const auto& selected = engine.getSelectedChannels();
    const auto first = selected.empty() ? engine.getSelectedChannel() : *std::min_element (selected.begin(), selected.end());
    if (first == focusShownFor)
        return;
    focusShownFor = first;
    revealRow (first);
}

// Round 192c: a channel selected elsewhere (the Piano roll, the Mixer, a script) that is in the view, but behind the add row at
// its lower edge, moves up from under it. Not during a press in the rack: the rows stay under the mouse
void ChannelRackComponent::keepSelectedClearOfAddRow()
{
    const auto row = engine.getSelectedChannel();
    if (row == clearedFor)
        return;
    clearedFor = row;
    const auto pinned = pinnedAddRowTop();
    if (pinned >= 0 && validChannel (row) && isShown (row) && ! isMouseButtonDown() && rowY (row) + rowHeight > pinned && rowY (row) < pinned + rowHeight)
        revealRow (row);
}

bool ChannelRackComponent::revealRow (int row)
{
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    if (viewport == nullptr || ! validChannel (row) || ! isShown (row))
        return false;
    constexpr int margin = 8; // (FL: about 8 px around the row)
    if (getHeight() < rowY (row) + rowHeight) // (a channel added just now)
        updateSize();
    const auto top = rowY (row) - margin;
    // round 192c: the add row at the view's lower edge covers what is behind it
    const auto bottom = rowY (row) + rowHeight + margin + (pinnedAddRowTop() >= 0 ? rowHeight : 0);
    const auto view = viewport->getViewArea();
    auto y = view.getY();
    if (top < view.getY())
        y = juce::jmax (0, top);
    else if (bottom > view.getBottom())
        y = bottom - view.getHeight();
    if (y == view.getY())
        return false;
    viewport->setViewPosition (view.getX(), y);
    return true;
}

bool ChannelRackComponent::playheadFrame (double nowMs)
{
    // the activity lights first (round 190xz): per second of display time since their last step (a gap longer than a
    // few frames is the ticker waking from rest, or a covered panel showing again: one 30 Hz tick, so a new note's flash
    // is not faded away by the time the lights rested). At most about 30 steps a second, on the display's frames: at the
    // display's rate a rack full of playing channels presented 2-3x the frames (8 x Surge XT on Windows: 37 -> 81 frames
    // a second, +6 % of a core) for a fade the eye does not tell from the 30 Hz one
    // (round 190y4, P1: on the readouts' frames when those are paced, ui/FrameTicker.h: the same presents as the other
    // readouts, 36 a second on a 144 Hz display, 30 on 60 / 120 Hz)
    const auto gap = nowMs - lastLightsMs;
    if (ui::FrameTicker::readoutPaced() ? ui::FrameTicker::readoutFrame()
                                         : lastLightsMs <= 0.0 || gap < 0.0 || gap >= activity::tickMs - 2.0) // (2 ms: the frames' own jitter)
    {
        const auto lightsElapsed = lastLightsMs > 0.0 && gap >= 0.0 && gap <= 100.0 ? gap : activity::tickMs;
        lastLightsMs = nowMs;
        lightsMoving = updateActivityLights (lightsElapsed);
    }

    auto& transport = engine.getTransport();
    auto step = -1;
    const auto playing = transport.playing.load();

    // the playhead shows whenever the shown pattern plays: Pattern mode, or a clip of it in Song mode (Busy Works
    // Beats' video, round 170a: in Song mode the rack showed none), as the Piano Roll's (transportedit::patternPlayhead)
    // (round 190y7: nor under a maximised panel's opaque frame, ui/ShotShowing.h: with docking off its step columns made
    // the panel in front paint them again ~25 times a second; the step shows again at once when the rack does)
    if (playing && isShowing() && ! ui::hiddenBehindOpaque (*this))
    {
        const auto& song = engine.getSong();
        // (between two audio blocks it moves on at the song's tempo, round 174e: the step lights when it is heard)
        const auto tick = transportedit::patternPlayhead (song, song.currentPattern, transport.positionTicks.load() + engine.playheadAdvanceTicks(),
                                                          -1.0, engine.patternPassTicks());
        if (tick >= 0.0)
            step = (int) (tick / ticksPerStep);
        playheadTicks = tick;
    }
    else
        playheadTicks = -1.0;

    // round 190y6 (issue #451): the rows with a step length of their own light their own cells, which start between FL's
    // steps: when one of them moves on, those rows are repainted (nothing to do while no row has its own length)
    {
        const auto& song = engine.getSong();
        std::uint64_t key = 0;
        if (playheadTicks >= 0.0)
            for (std::size_t c = 0; c < song.channels.size(); ++c)
                if (const auto unit = rowgrid::stepTicks (song.channels[c]); unit != ticksPerStep)
                    key = key * 1099511628211ull + (std::uint64_t) (playheadTicks / unit) + 1;
        if (key != rateCellsKey)
        {
            rateCellsKey = key;
            for (int c = 0; c < (int) song.channels.size(); ++c)
                if (rowUnit (c) != ticksPerStep && isShown (c))
                    repaint (juce::Rectangle<int> (gridLeft(), rowY (c), getWidth() - gridLeft(), rowHeight));
        }
    }

    if (step != playheadStep && ui::FrameTicker::readoutFrame()) // (round 190y4: the step shows on the readouts' frames)
    {
        // (fitted miniatures draw their own playhead line, at the pattern's scale)
        const auto span = previewSpan();
        const auto total = numSteps();
        auto dirty = [this, span, total] (int s) {
            if (s < 0)
                return;
            repaint (gridLeft() + s * stepWidth - 1, 0, stepWidth + 1, getHeight());
            if (span.fitted && s < total)
                repaint (gridLeft() + span.x + (int) ((std::int64_t) span.width * s / total) - 1, 0, juce::jmax (2, span.width / total) + 3, getHeight());
        };
        dirty (playheadStep);
        playheadStep = step;
        dirty (playheadStep);
        repaint (stickyX + selectLeft(), 0, selectWidth, getHeight()); // the selectors flash with the hits
        followPlayhead();
        return true;
    }
    return playing || lightsMoving;
}

void ChannelRackComponent::followPlayhead()
{
    // Follow (issue #12): a pattern longer than the view pages along with the playing step, as the Playlist does
    if (playheadStep < 0 || ! EditorGlobals::get().isFollowingView (EditorGlobals::FollowView::channelRack))
        return;
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    if (viewport == nullptr)
        return;
    const auto view = viewport->getViewArea();
    const auto stepsLeft = view.getX() + gridLeft(); // (the controls column stays on the left of the view)
    const auto x = gridLeft() + playheadStep * stepWidth;
    if (x >= stepsLeft && x + stepWidth <= view.getRight())
        return;
    const auto maxX = juce::jmax (0, getWidth() - view.getWidth());
    viewport->setViewPosition (juce::jlimit (0, maxX, x - gridLeft()), view.getY());
}

bool ChannelRackComponent::isInterestedInDragSource (const SourceDetails& details)
{
    std::string path;
    int bank = 0, program = 0;
    return BrowserComponent::isBrowserDrag (details) || BrowserComponent::isGeneratorDrag (details)
           || parseSoundFontDrag (details.description.toString(), path, bank, program);
}

void ChannelRackComponent::itemDropped (const SourceDetails& details)
{
    // a generator dragged from the Browser's Plugin database (round 162): below the channels a new channel with it, onto a
    // channel it replaces that channel's instrument (FL, audit round 165z-a: insert, notes and levels stay); window open
    if (BrowserComponent::isGeneratorDrag (details))
    {
        if (auto c = BrowserComponent::draggedGenerator (details))
        {
            int row = 0;
            const auto area = areaAt (details.localPosition.x, details.localPosition.y, row);
            if (area != Area::none && area != Area::addRow && ! isAutomationArea (area) && row >= 0
                && row < (int) engine.getSong().channels.size())
            {
                closeEditor (row);
                const auto kind = c->instrument;
                if (! engine.editSongOrCancel ([row, &c] (Song& s) { replaceGenerator (s, row, std::move (*c)); }))
                    return; // (round 192a: the user did not want to wait: the channel keeps its instrument)
                selectionAnchor = row;
                selectRows ({ row }, row);
                if (kind == InstrumentKind::plugin)
                {
                    openPluginWindow (row);
                    openEditorRow = row;
                }
                else if (natives::instrumentEngine (kind) != nullptr)
                    openChannelSettings (engine, row);
            }
            else
                addChannel (std::move (*c), true);
        }
        return;
    }

    // a preset dragged from a LYNX Soundfont list: onto a LYNX Soundfont channel it loads there, else a new channel
    std::string path;
    int bank = 0, program = 0;
    if (parseSoundFontDrag (details.description.toString(), path, bank, program))
    {
        int row = 0;
        const auto area = areaAt (details.localPosition.x, details.localPosition.y, row);
        const auto& song = engine.getSong();
        if (area != Area::none && area != Area::addRow && ! isAutomationArea (area) && row >= 0
            && row < (int) song.channels.size() && song.channels[(std::size_t) row].instrument == InstrumentKind::soundfont)
            loadSoundFontInto (engine, row, path, bank, program);
        else
        {
            addSoundFontChannel (engine, path, bank, program);
            revealRow ((int) engine.getSong().channels.size() - 1); // (round 192c)
        }
        return;
    }
    if (const auto file = BrowserComponent::draggedFile (details); file.existsAsFile())
        filesDropped ({ file.getFullPathName() }, details.localPosition.x, details.localPosition.y);
}

#include "ui/RackAccessibility190zg.inc" // round 190zg-b (K-a11yScreenReader d5a8e4)
} // namespace lynx
