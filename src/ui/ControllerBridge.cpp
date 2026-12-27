#include "ui/ControllerBridge.h"

#include <algorithm>
#include <cmath>

#include "core/ChannelLoops.h"
#include "core/ClipLauncher.h"
#include "core/ClipOps.h"
#include "core/Fpc.h"
#include "core/ModelParams.h"
#include "core/Performance.h"
#include "core/ProjectContents.h"
#include "core/RackOps.h"
#include "core/RowGrid.h"
#include "core/TransportEdit.h"
#include "core/UndoNames.h"
#include "core/VideoTrack.h" // videotrack::ticksForSeconds
#include "engine/ClapFormat.h"
#include "ui/ChannelRackComponent.h"
#include "ui/ClipGridComponent.h"
#include "ui/EditorTools.h"

namespace lynx
{
using controller::Command;
using controller::Param;
using controller::Switch;

ControllerBridge::ControllerBridge (AudioEngine& e, Window w) : engine (e), window (std::move (w)) {}

// --- values ---------------------------------------------------------------------------------------------------------
float ControllerBridge::value (const AutomationTarget& t) const
{
    for (auto it = pending.rbegin(); it != pending.rend(); ++it)
        if (it->first == t)
            return it->second; // (set earlier in this batch)
    if (t.kind == AutomationTargetKind::channelParam)
        if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (t.index).get()))
        {
            const auto& params = plugin->getInstance().getParameters();
            return juce::isPositiveAndBelow (t.param, params.size()) ? params[t.param]->getValue() : 0.0f;
        }
    return juce::jlimit (0.0f, 1.0f, engine.getSong().targetValue (t));
}

void ControllerBridge::set (const AutomationTarget& t, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    const auto it = std::find_if (pending.begin(), pending.end(), [&] (const auto& p) { return p.first == t; });
    if (it != pending.end())
        it->second = v;
    else
        pending.push_back ({ t, v });
    if (batch == 0)
        flush();
}

void ControllerBridge::flush()
{
    if (pending.empty())
        return;
    for (const auto& [target, v] : pending)
        engine.noteTweaked (target); // (Last tweaked, automation recording: as a linked controller's move)
    engine.applyTargetValues (pending);
    pending.clear();
}

void ControllerBridge::beginBatch() { ++batch; }

void ControllerBridge::endBatch()
{
    if (batch > 0 && --batch == 0)
        flush();
}

// --- transport --------------------------------------------------------------------------------------------------------
void ControllerBridge::command (Command c)
{
    if (! engine.getControllers().firstPress (c)) // (round 193a: the same button, by Machine Control and by a note or controller)
        return;
    flush(); // (an action reads the song)
    const auto& transport = engine.getTransport();
    auto run = [this] (const char* action) {
        if (window.runAction)
            window.runAction (action);
    };
    auto bar = [this] (bool forward) {
        // to the previous / next bar line (from inside a bar, back goes to its start)
        const auto ticks = (double) engine.getSong().barTicks();
        const auto at = engine.getTransport().positionTicks.load() / ticks;
        const auto target = forward ? std::floor (at + 1e-6) + 1.0 : std::ceil (at - 1e-6) - 1.0;
        engine.seek (juce::jmax (0.0, target) * ticks);
    };
    switch (c)
    {
        case Command::play: run (transport.playing.load() ? "transport.pause" : "transport.playStop"); break;
        case Command::stop:
            if (busy())
                run ("transport.playStop"); // stops and goes back to where playback started
            else
                engine.seek (0.0);
            break;
        case Command::record: run ("transport.record"); break;
        case Command::loop: run ("transport.toggleMode"); break;
        case Command::metronome: run ("transport.metronome"); break;
        case Command::tapTempo:
            if (const auto bpm = taps.tap (juce::Time::getMillisecondCounterHiRes()))
                if (std::abs (*bpm - engine.getSong().bpm) > 1e-9)
                    engine.editSong ([b = *bpm] (Song& s) { clipops::followTempo (s, b); });
            break;
        case Command::rewind: bar (false); break;
        case Command::forward: bar (true); break;
        case Command::undo: run ("edit.undo"); break;
        case Command::previousPattern: run ("pattern.previous"); break;
        case Command::nextPattern: run ("pattern.next"); break;
        case Command::stopAllClips: engine.launcherCommand ({ launcher::Command::Type::stopAll }); break;
        case Command::sessionRecord: engine.toggleSessionRecord (juce::jmax (0, window.selectedScene ? window.selectedScene() : 0)); break;
        case Command::count: break;
    }
}

bool ControllerBridge::lit (Command c) const
{
    const auto& transport = engine.getTransport();
    switch (c)
    {
        case Command::play: return transport.playing.load();
        case Command::stop: return ! transport.playing.load();
        case Command::record: return transport.recording.load();
        case Command::loop: return engine.getSong().mode == PlayMode::pattern;
        case Command::metronome: return transport.metronome.load();
        case Command::sessionRecord: return engine.isSessionRecording();
        default: return false;
    }
}

void ControllerBridge::jog (int steps)
{
    engine.seek (juce::jmax (0.0, engine.getTransport().positionTicks.load() + (double) steps * ppq));
}

bool ControllerBridge::busy() const { return engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn(); }

void ControllerBridge::locate (double seconds)
{
    flush();
    const auto ticks = videotrack::ticksForSeconds (engine.getSong(), juce::jmax (0.0, seconds)); // (with the tempo's automation)
    if (std::isfinite (ticks) && std::abs (ticks - engine.getTransport().positionTicks.load()) >= 1.0) // (already there: nothing, whoever repeats it)
        engine.seek (ticks);
}

// --- mixer ------------------------------------------------------------------------------------------------------------
int ControllerBridge::mixerTracks() const { return (int) engine.getSong().mixer.size(); }
int ControllerBridge::selectedMixerTrack() const { return window.selectedMixerTrack ? window.selectedMixerTrack() : -1; }

void ControllerBridge::selectMixerTrack (int track)
{
    if (window.selectMixerTrack && track >= 0 && track < mixerTracks())
        window.selectMixerTrack (track);
}

std::string ControllerBridge::mixerName (int track) const { return projectcontents::insertName (engine.getSong(), track); }

float ControllerBridge::mixerValue (int track, Param p) const
{
    return value ({ p == Param::volume ? AutomationTargetKind::mixerVolume : AutomationTargetKind::mixerPan, track, 0, 0 });
}

void ControllerBridge::setMixerValue (int track, Param p, float v)
{
    if (track >= 0 && track < mixerTracks())
        set ({ p == Param::volume ? AutomationTargetKind::mixerVolume : AutomationTargetKind::mixerPan, track, 0, 0 }, v);
}

bool ControllerBridge::mixerSwitch (int track, Switch s) const
{
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size())
        return false;
    switch (s)
    {
        case Switch::mute: return song.mixer[(std::size_t) track].muted;
        case Switch::solo: return song.mixer[(std::size_t) track].solo;
        case Switch::arm: return engine.isInsertArmed (track);
    }
    return false;
}

void ControllerBridge::setMixerSwitch (int track, Switch s, bool on)
{
    if (track < 0 || track >= mixerTracks())
        return;
    flush();
    switch (s)
    {
        case Switch::mute: engine.editSong ([track, on] (Song& song) { song.mixer[(std::size_t) track].muted = on; }); break;
        case Switch::solo: engine.editSong ([track, on] (Song& song) { song.mixer[(std::size_t) track].solo = on; }); break;
        case Switch::arm:
            if (! on || ! engine.getSong().mixer[(std::size_t) track].recordSafe) // (a record-safe insert is not armed)
                engine.setInsertArmed (track, on);
            break;
    }
}

// --- Channel Rack -----------------------------------------------------------------------------------------------------
int ControllerBridge::channels() const { return (int) engine.getSong().channels.size(); }
int ControllerBridge::selectedChannel() const { return engine.getSelectedChannel(); }

void ControllerBridge::selectChannel (int channel)
{
    if (channel >= 0 && channel < channels())
        engine.setSelectedChannel (channel);
}

std::string ControllerBridge::channelName (int channel) const
{
    const auto& song = engine.getSong();
    return channel >= 0 && channel < (int) song.channels.size() ? song.channels[(std::size_t) channel].name : std::string();
}

float ControllerBridge::channelValue (int channel, Param p) const
{
    return value ({ p == Param::volume ? AutomationTargetKind::channelVolume : AutomationTargetKind::channelPan, channel, 0, 0 });
}

void ControllerBridge::setChannelValue (int channel, Param p, float v)
{
    if (channel >= 0 && channel < channels())
        set ({ p == Param::volume ? AutomationTargetKind::channelVolume : AutomationTargetKind::channelPan, channel, 0, 0 }, v);
}

bool ControllerBridge::channelMuted (int channel) const
{
    const auto& song = engine.getSong();
    return channel >= 0 && channel < (int) song.channels.size() && song.channels[(std::size_t) channel].muted;
}

void ControllerBridge::setChannelMuted (int channel, bool muted)
{
    if (channel < 0 || channel >= channels())
        return;
    flush();
    engine.editSong ([channel, muted] (Song& song) { song.channels[(std::size_t) channel].muted = muted; });
}

// --- the focused plugin: the selected channel's instrument ---------------------------------------------------------------
std::string ControllerBridge::pluginName() const
{
    const auto channel = engine.getSelectedChannel();
    if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
        return plugin->getInstance().getName().toStdString();
    return channelName (channel);
}

namespace
{
// Round 190jg (clap.remote-controls): a CLAP plugin's own pages of 8 knobs put its parameters in the controller's
// order (page 1 on knobs 1-8, page 2 on 9-16 ...; an empty knob of a page stays empty), as Bitwig maps them. Empty for
// other plugins and CLAP plugins without pages: then the plugin's parameter order, as before.
std::vector<int> knobOrder (juce::AudioPluginInstance& plugin)
{
    std::vector<int> order;
    for (const auto& page : clapRemoteControls (plugin))
        order.insert (order.end(), page.params.begin(), page.params.end());
    return order;
}
} // namespace

int ControllerBridge::pluginParams() const
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= (int) song.channels.size())
        return 0;
    if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
    {
        if (const auto order = knobOrder (plugin->getInstance()); ! order.empty())
            return (int) order.size();
        return plugin->getInstance().getParameters().size();
    }
    if (const auto* table = modelparams::tableOf (song.channels[(std::size_t) channel].instrument); table != nullptr && table->params != nullptr)
        return (int) table->params->size();
    return 0;
}

AutomationTarget ControllerBridge::paramTarget (int index) const
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (index < 0 || index >= pluginParams())
        return {};
    if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
    {
        if (const auto order = knobOrder (plugin->getInstance()); ! order.empty())
            return order[(std::size_t) index] >= 0 ? AutomationTarget { AutomationTargetKind::channelParam, channel, 0, order[(std::size_t) index] }
                                                  : AutomationTarget {};
        return { AutomationTargetKind::channelParam, channel, 0, index };
    }
    const auto* table = modelparams::tableOf (song.channels[(std::size_t) channel].instrument);
    return { AutomationTargetKind::channelParam, channel, 0, (*table->params)[(std::size_t) index].index };
}

std::string ControllerBridge::pluginParamName (int index) const
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (index < 0 || index >= pluginParams())
        return {};
    if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
    {
        const auto t = paramTarget (index);
        const auto& params = plugin->getInstance().getParameters();
        return t.kind == AutomationTargetKind::none || t.param >= params.size() ? std::string() : params[t.param]->getName (32).toStdString();
    }
    return (*modelparams::tableOf (song.channels[(std::size_t) channel].instrument)->params)[(std::size_t) index].name;
}

float ControllerBridge::pluginParam (int index) const
{
    const auto t = paramTarget (index);
    return t.kind == AutomationTargetKind::none ? 0.0f : value (t);
}

void ControllerBridge::setPluginParam (int index, float v)
{
    if (const auto t = paramTarget (index); t.kind != AutomationTargetKind::none)
        set (t, v);
}

// --- pads -------------------------------------------------------------------------------------------------------------
void ControllerBridge::playNote (int key, float velocity, bool on)
{
    // as a key of the typing keyboard or a note from a device without a profile: into the selected channels
    engine.injectMidiInput (on ? juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, key), juce::jlimit (1.0f / 127.0f, 1.0f, velocity))
                               : juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, key)));
}

int ControllerBridge::steps() const { return (int) juce::jmax<std::int64_t> (1, engine.getSong().barTicks() / ticksPerStep); }

bool ControllerBridge::step (int index) const
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();
    if (song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size() || channel < 0 || channel >= (int) song.channels.size())
        return false;
    return song.activePattern().hasStep (channel, index);
}

void ControllerBridge::setStep (int index, bool on)
{
    if (index < 0 || index >= steps() || step (index) == on)
        return;
    const auto channel = engine.getSelectedChannel();
    if (channel < 0 || channel >= channels())
        return;
    flush();
    engine.editSong ([channel, index] (Song& song) {
        if (song.currentPattern >= 0 && song.currentPattern < (int) song.patterns.size())
            song.activePattern().toggleStep (channel, index);
    });
}

// --- the clip grid (round 193a) -------------------------------------------------------------------------------------------
int ControllerBridge::clipTracks() const { return launcher::maxTracks; }

int ControllerBridge::clipScenes() const
{
    const auto& grid = engine.getSong().clipGrid;
    return juce::jmax (8, grid ? (int) grid->scenes.size() : 0); // (a recording into a row below the last scene makes it)
}

controller::ClipState ControllerBridge::clipState (int track, int scene) const
{
    using controller::ClipState;
    if (! juce::isPositiveAndBelow (track, launcher::maxTracks))
        return ClipState::empty;
    if (const auto* state = engine.launcherState())
    {
        const auto& view = state->tracks[(std::size_t) track];
        if (view.recording.load (std::memory_order_relaxed) == scene)
            return ClipState::recording;
        const auto playing = view.playing.load (std::memory_order_relaxed) == scene;
        if (view.pending.load (std::memory_order_relaxed) == scene || view.recordPending.load (std::memory_order_relaxed) == scene
            || (playing && view.stopping.load (std::memory_order_relaxed)))
            return ClipState::waiting;
        if (playing)
            return ClipState::playing;
    }
    const auto& grid = engine.getSong().clipGrid;
    return grid && launcher::clipAt (*grid, track, scene) != nullptr ? ClipState::filled : ClipState::empty;
}

bool ControllerBridge::clipTrackPlays (int track) const
{
    const auto* state = engine.launcherState();
    return state != nullptr && juce::isPositiveAndBelow (track, launcher::maxTracks)
           && state->tracks[(std::size_t) track].playing.load (std::memory_order_relaxed) >= 0;
}

void ControllerBridge::launchClip (int track, int scene, bool pressed)
{
    using Type = launcher::Command::Type;
    if (! pressed)
    {
        engine.launcherCommand ({ Type::release, track, scene });
        return;
    }
    flush();
    // as a click on the slot's button (ClipGridComponent::mouseDown)
    if (const auto* state = engine.launcherState(); state != nullptr && juce::isPositiveAndBelow (track, launcher::maxTracks))
    {
        const auto& view = state->tracks[(std::size_t) track];
        const auto recording = view.recording.load (std::memory_order_relaxed);
        if ((recording >= 0 ? recording : view.recordPending.load (std::memory_order_relaxed)) == scene)
        {
            engine.endSlotRecording (track, true);
            return;
        }
    }
    const auto& grid = engine.getSong().clipGrid;
    if (grid && launcher::clipAt (*grid, track, scene) != nullptr)
        engine.launcherCommand ({ Type::launch, track, scene });
    else if (engine.isGridTrackArmed (track))
        engine.recordSlot (track, scene);
    else if (const auto members = clipGridGroupSlotMembers (engine.getSong(), track, scene); ! members.empty())
        for (const auto m : members)
            engine.launcherCommand ({ Type::launch, m, scene });
    else
        engine.launcherCommand ({ Type::stopTrack, track });
}

void ControllerBridge::stopClipTrack (int track) { engine.launcherCommand ({ launcher::Command::Type::stopTrack, track }); }

void ControllerBridge::launchScene (int scene)
{
    flush();
    if (const auto& grid = engine.getSong().clipGrid; grid && scene < (int) grid->scenes.size())
        engine.launcherCommand ({ launcher::Command::Type::launchScene, 0, scene });
}

bool ControllerBridge::linkedByHand (int cc, int channel) const
{
    for (const auto& link : linksWithGlobal (engine.getSong().midiLinks, engine.getGlobalLinks()))
        if (link.cc == cc && (link.channel < 0 || link.channel == channel))
            return true;
    return false;
}

// --- a device with a pad grid of its own logic: the Akai Fire (round 193a, issue #380, core/FirePads.h) ------------------
bool ControllerBridge::noteLinkedByHand (int note, int) const { return engine.isNoteLinked (note); }

std::uint64_t ControllerBridge::place() const
{
    return ((std::uint64_t) engine.getProjectCount() << 32) | (std::uint32_t) engine.getSong().currentPattern;
}

ControllerBridge::PadRow ControllerBridge::padRow (int channel, int firstStep) const
{
    PadRow row;
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size() || song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size())
        return row;
    const auto& c = song.channels[(std::size_t) channel];
    const auto& p = song.activePattern();
    const auto unit = rowgrid::stepTicks (c);
    const auto length = p.effectiveLength (song.meter());
    row.kind = showsNotePreview (p, channel, unit) ? PadRow::Kind::notes : PadRow::Kind::steps;
    row.steps = (int) std::max<std::int64_t> (1, (length + unit - 1) / unit);
    row.grows = p.setLength() == 0;
    if (c.colour != 0)
        row.colour = c.colour;
    if (p.loopOn)
        if (const auto loop = channelloops::loopLength (p, channel, channelloops::effectiveSetting (p, channel, unit), length, song.meter(), unit);
            loop > 0 && loop < length)
            row.loop = (int) (loop / unit);
    // (the steps the window shows, a repeat showing the step it repeats)
    for (const auto& n : p.notes)
        if (n.channel == channel && ! n.muted)
        {
            const auto step = (int) (n.start / unit);
            for (int i = 0; i < (int) row.on.size(); ++i)
            {
                auto shown = firstStep + i;
                if (row.loop > 0 && shown >= row.loop && shown < row.steps)
                    shown %= row.loop;
                if (shown == step)
                    row.on[(std::size_t) i] = true;
            }
        }
    const auto& transport = engine.getTransport();
    if (transport.playing.load())
        if (const auto tick = transportedit::patternPlayhead (song, song.currentPattern, transport.positionTicks.load() + engine.playheadAdvanceTicks(), -1.0,
                                                              engine.patternPassTicks());
            tick >= 0.0)
            row.playing = (int) (tick / unit);
    return row;
}

void ControllerBridge::setPadStep (int channel, int step, bool on)
{
    // (never a row that holds a melody, whoever asks)
    if (step < 0 || channel < 0 || padRow (channel, step).kind != PadRow::Kind::steps || padRow (channel, step).on[0] == on)
        return;
    flush();
    // as a click in the Channel Rack ("Mute removed steps" counts here too)
    engine.editSong (undonames::Action::stepEdit, [channel, step, mute = ChannelRackComponent::muteRemovedSteps] (Song& song) {
        song.activePattern().toggleStep (channel, step, mute, rowgrid::stepTicks (song.channels[(std::size_t) channel]));
    });
}

void ControllerBridge::turnStep (int channel, int step, StepValue what, float change)
{
    if (padRow (channel, step).kind != PadRow::Kind::steps)
        return;
    flush();
    // one undo step per turn of the knob, not one per tick
    const auto time = juce::Time::getMillisecondCounterHiRes();
    const auto where = std::tuple (place(), channel, step, what);
    const auto another = where != std::exchange (turned, where) || time - std::exchange (turnedAt, time) > 1000.0;
    engine.editSong (undonames::Action::stepEdit, [=] (Song& song) {
        const auto tick = (std::int64_t) step * rowgrid::stepTicks (song.channels[(std::size_t) channel]);
        for (auto& n : song.activePattern().notes)
            if (n.channel == channel && n.start == tick)
                switch (what)
                {
                    case StepValue::velocity: n.velocity = juce::jlimit (0.0f, 1.0f, n.velocity + change); break;
                    case StepValue::pan: n.pan = juce::jlimit (-1.0f, 1.0f, n.pan + 2.0f * change); break;
                    case StepValue::modX: n.modX = juce::jlimit (0.0f, 1.0f, n.modX + change); break;
                    case StepValue::modY: n.modY = juce::jlimit (0.0f, 1.0f, n.modY + change); break;
                }
    }, another);
}

void ControllerBridge::loopRow (int channel, int steps)
{
    flush();
    if (window.loopChannel)
        window.loopChannel (channel, steps > 0 ? steps : ChannelLoop::dontLoop);
}

void ControllerBridge::burnLoop (int channel)
{
    if (padRow (channel, 0).kind != PadRow::Kind::steps || padRow (channel, 0).loop == 0)
        return;
    flush();
    engine.editSong ([channel] (Song& s) { channelloops::burnChannel (s.activePattern(), channel, s.meter(), rowgrid::stepTicks (s, channel)); });
}

void ControllerBridge::soloChannel (int channel)
{
    flush();
    if (window.soloChannel)
        window.soloChannel (channel);
}

void ControllerBridge::routeChannel (int channel, int change)
{
    if (channel < 0 || channel >= channels() || mixerTracks() == 0)
        return;
    const auto was = engine.getSong().channels[(std::size_t) channel].mixerTrack;
    const auto track = juce::jlimit (0, mixerTracks() - 1, was + change);
    if (track == was)
        return;
    flush();
    engine.editSong ([channel, track] (Song& song) { song.channels[(std::size_t) channel].mixerTrack = track; });
}

namespace
{
AutomationTarget toneTarget (controller::Surface::Tone what, int index)
{
    using Tone = controller::Surface::Tone;
    switch (what)
    {
        case Tone::modX: return { AutomationTargetKind::channelAdjust, index, 0, 3 };
        case Tone::modY: return { AutomationTargetKind::channelAdjust, index, 0, 4 };
        case Tone::low: return { AutomationTargetKind::mixerEq, index, 0, fltarget::eqParam (0, 0) };
        case Tone::high: return { AutomationTargetKind::mixerEq, index, 0, fltarget::eqParam (0, 2) };
    }
    return {};
}
} // namespace

float ControllerBridge::tone (Tone what, int index) const { return value (toneTarget (what, index)); }
void ControllerBridge::setTone (Tone what, int index, float v) { set (toneTarget (what, index), v); }

int ControllerBridge::drumNote (int pad) const
{
    if (! drumKeysKnown)
    {
        drumKeysKnown = true;
        drumKeys.clear();
        const auto& song = engine.getSong();
        const auto channel = engine.getSelectedChannel();
        if (channel >= 0 && channel < (int) song.channels.size())
        {
            const auto& c = song.channels[(std::size_t) channel];
            if (c.instrument == InstrumentKind::fpc)
            {
                if (const auto kit = fpc::read (c.pluginState))
                    for (const auto& k : kit->pads)
                        drumKeys.push_back (k.note);
            }
            else
            {
                // the slicers play their slices from C5 (key 60) up; others get an octave and a third from C3
                const auto slices = c.instrument == InstrumentKind::slicex || c.instrument == InstrumentKind::fruityslicer;
                for (int i = 0; i < (slices ? 64 : 16); ++i)
                    drumKeys.push_back ((slices ? 60 : 36) + i);
            }
        }
    }
    return juce::isPositiveAndBelow (pad, (int) drumKeys.size()) ? drumKeys[(std::size_t) pad] : -1;
}

void ControllerBridge::playChannel (int channel, float velocity, bool on)
{
    if (channel >= 0 && channel < channels())
        engine.sendLiveNote (channel, Note {}.key, velocity, on, true);
}

void ControllerBridge::extra (Extra e)
{
    flush();
    auto run = [this] (const char* action) {
        if (window.runAction)
            window.runAction (action);
    };
    switch (e)
    {
        case Extra::waitForInput: run ("record.waitForInput"); break;
        case Extra::countIn: run ("record.countIn"); break;
        case Extra::loopRecord: run ("record.loop"); break;
        case Extra::snap: run ("snap.toggle"); break;
        case Extra::previousWindow: case Extra::nextWindow:
            if (window.stepWindow)
                window.stepWindow (e == Extra::nextWindow ? 1 : -1);
            break;
        case Extra::browser:
            if (window.toggleBrowser)
                window.toggleBrowser();
            break;
    }
}

bool ControllerBridge::extraOn (Extra e) const
{
    switch (e)
    {
        case Extra::waitForInput: return engine.getRecordOptions().waitForInput;
        case Extra::countIn: return engine.getRecordOptions().countInBars > 0;
        case Extra::loopRecord: return engine.getRecordOptions().loopRecord;
        case Extra::snap: return EditorGlobals::get().getGridOption() != grid::noneOption;
        case Extra::previousWindow: case Extra::nextWindow: return false;
        case Extra::browser: return window.browserShown && window.browserShown();
    }
    return false;
}

ControllerBridge::Clips ControllerBridge::clips() const
{
    if (window.clipGridShown && window.clipGridShown())
        return Clips::grid;
    const auto& song = engine.getSong();
    return song.performanceMode && song.mode == PlayMode::song && song.performanceZoneEnd() > 0 ? Clips::playlist : Clips::none;
}

void ControllerBridge::sayNoClips()
{
    if (window.sayHint)
        window.sayHint (tr ("PERFORM: no clips on the screen. Its pads play the clip grid of the Clip-launch layout, or the Playlist in Performance mode"));
}

int ControllerBridge::listTracks() const { return perf::maxTracks; }

int ControllerBridge::listClipStarts (int track, std::int64_t* starts, int most) const
{
    if (! zoneKnown)
    {
        zoneKnown = true;
        zone = perf::zoneClips (engine.getSong());
    }
    return perf::trackZoneClips (engine.getSong(), zone, track, starts, most);
}

namespace { constexpr int mostListClips = 256; }

int ControllerBridge::listClips (int track) const
{
    std::int64_t starts[mostListClips];
    return listClipStarts (track, starts, mostListClips);
}

controller::ClipState ControllerBridge::listClip (int track, int column) const
{
    using controller::ClipState;
    std::int64_t starts[mostListClips];
    if (column < 0 || column >= listClipStarts (track, starts, mostListClips) || ! juce::isPositiveAndBelow (track, perf::maxTracks))
        return ClipState::empty;
    const auto& view = engine.performanceState().tracks[(std::size_t) track];
    if (view.pending.load (std::memory_order_relaxed) == starts[column])
        return ClipState::waiting;
    return view.playing.load (std::memory_order_relaxed) == starts[column] ? ClipState::playing : ClipState::filled;
}

void ControllerBridge::playListClip (int track, int column, bool pressed, bool wholeColumn)
{
    std::int64_t starts[mostListClips];
    if (column < 0 || column >= listClipStarts (track, starts, mostListClips))
        return;
    flush();
    perf::Command c;
    c.type = pressed ? perf::Command::Type::press : perf::Command::Type::release;
    c.track = track;
    c.clipStart = starts[column];
    c.column = column;
    c.scope = wholeColumn ? perf::Command::Scope::column : perf::Command::Scope::track;
    engine.performanceCommand (c);
}

void ControllerBridge::stopListTrack (int track)
{
    perf::Command c;
    c.type = perf::Command::Type::stopTrack;
    c.track = track;
    engine.performanceCommand (c);
}
} // namespace lynx
