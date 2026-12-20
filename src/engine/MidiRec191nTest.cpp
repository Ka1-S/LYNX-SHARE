// Round 191n (GitHub #538, zeyus on 0.1.34: "when I record a midi track, it should play the sound from that track that
// was armed for recording"). In the Clip-launch layout the user put a plugin instrument on a track, armed it and recorded
// with the transport's Record: the keyboard played the track's instrument, but the take went into the FL pattern (the
// Channel rack) instead of a clip on the armed track, and played back as another sound.
//
// AudioEngine::midiRec191nSelfTest runs that through the live engine (its device callback, the main window's timer step)
// on a stand-in device, the MIDI coming in through the device callback's own path (injectMidiInput):
//  1. Clip-launch, 0.1.34's new project (Kick / Clap / Hat / Snare on Tracks 1-4) and a synth dropped on Track 5,
//     armed in the Session view; Pattern and Song mode;
//  2. Clip-launch, 0.1.35's new set (Live's 1 MIDI / 2 MIDI / 3 Audio / 4 Audio), a synth dropped on "1 MIDI", armed;
//     the arrangement's selection moved to another track before recording (the take still goes to the armed track);
//  3. Simple: the selected instrument track;
//  4. Pattern (FL): the take goes into the current pattern on the selected channel, no clip in Pattern mode (FL-exact).
// Each case checks where the notes went (pattern, channel, the clip and its track) and that the playback sounds through
// the instrument that was heard while recording: muting that channel silences it.
// --round191ntest and --selftest "round191n" (src/Round191nCheck.inc).

#include "engine/AudioEngine.h"
#include "core/LayoutStyle.h"
#include "core/LiveNewSet.h"
#include "core/PluginDrop.h"
#include "core/Templates.h"
#include "core/TrackClips.h"

namespace lynx
{
namespace
{
struct StepDevice final : juce::AudioIODevice
{
    StepDevice() : juce::AudioIODevice ("MIDI record test device", "MIDI record test") {}
    ~StepDevice() override { close(); }

    static constexpr double rate = 48000.0;
    static constexpr int block = 256;

    juce::StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { rate }; }
    juce::Array<int> getAvailableBufferSizes() override { return { block }; }
    int getDefaultBufferSize() override { return block; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger& outs, double, int) override
    {
        outsNow = outs;
        outsNow.setRange (2, juce::jmax (0, outsNow.getHighestBit() - 1), false);
        output.setSize (2, block);
        opened = true;
        return {};
    }
    void close() override
    {
        stop();
        opened = false;
    }
    bool isOpen() override { return opened; }
    void start (juce::AudioIODeviceCallback* cb) override
    {
        if (! opened || cb == nullptr)
            return;
        cb->audioDeviceAboutToStart (this);
        callback = cb;
    }
    void stop() override
    {
        if (auto* old = std::exchange (callback, nullptr))
            old->audioDeviceStopped();
    }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return block; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return outsNow; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

    // one block on the caller's thread; the sum of squares of its left channel
    double step()
    {
        if (callback == nullptr)
            return 0.0;
        output.clear();
        callback->audioDeviceIOCallbackWithContext (nullptr, 0, output.getArrayOfWritePointers(), 2, block, {});
        double sum = 0.0;
        for (int i = 0; i < block; ++i)
            sum += (double) output.getSample (0, i) * output.getSample (0, i);
        return sum;
    }

    juce::BigInteger outsNow;
    juce::AudioBuffer<float> output;
    juce::AudioIODeviceCallback* callback = nullptr;
    bool opened = false;
};

struct StepType final : juce::AudioIODeviceType
{
    StepType() : juce::AudioIODeviceType ("MIDI record test") {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames (bool) const override { return juce::StringArray ("MIDI record test device"); }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (juce::AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }
    juce::AudioIODevice* createDevice (const juce::String& out, const juce::String&) override
    {
        return out == "MIDI record test device" ? new StepDevice() : nullptr;
    }
};

// "the plugin the user dropped": LYNX's own synth, so the check needs no plugin on the machine; --round191ntest with a
// plugin file (the report's Surge XT CLAP) drops that one instead
ChannelDef droppedInstrument;
ChannelDef droppedSynth()
{
    if (droppedInstrument.instrument == InstrumentKind::plugin)
        return droppedInstrument;
    ChannelDef c;
    c.name = "Dropped synth";
    c.instrument = InstrumentKind::synth;
    return c;
}
juce::File droppedPluginFile;
} // namespace

juce::String AudioEngine::midiRec191nSelfTest (const std::function<void (const juce::String&)>& log, const juce::String& pluginPath)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    juce::StringArray errors;
    auto check = [&] (const juce::String& what, bool ok, const juce::String& detail = {}) {
        say ((ok ? "ok   " : "FAIL ") + what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        if (! ok)
            errors.add (what + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
    };
    const auto styleWas = layoutstyle::current();
    struct Restore
    {
        layoutstyle::Style style;
        ~Restore() { layoutstyle::setCurrent (style); }
    } restore { styleWas };

    struct Case
    {
        juce::String name;
        layoutstyle::Style style = layoutstyle::Style::clipLaunch;
        Song song;
        int track = -1;              // the track armed (Clip-launch) / selected (Simple); -1: none (the rack's channel)
        bool arm = true;             // Clip-launch: armed in the Session view (off: only selected)
        int channel = -1;            // the instrument heard while playing (the armed track's)
        int selectAfterArm = -1;     // another channel selected after arming (-1: none): then that one is heard
        int expectTrack = -1;        // the track whose new clip holds the take (-1: FL's take into the current pattern)
    };
    struct Outcome
    {
        juce::String where, error;
        int target = -1;
        int notes = 0, onChannel = 0, inFirstPattern = 0;
        int clipTrack = -1, clipPattern = -1;
        bool clipIsTrackClip = false, songMode = false;
        double rms = 0.0, rmsMuted = 0.0;
    };

    auto run = [&] (const Case& c) {
        Outcome o;
        layoutstyle::setCurrent (c.style);
        AudioEngine live (false);
        live.player.setProcessor (&live.graph);
        live.deviceManager.addAudioDeviceType (std::make_unique<StepType>());
        if (const auto e = live.deviceManager.initialise (0, 2, nullptr, true); e.isNotEmpty())
        {
            o.error = "open the stand-in device: " + e;
            return o;
        }
        live.deviceManager.addAudioCallback (&live);
        if (droppedPluginFile != juce::File())
            live.getPluginHost().addPluginFile (droppedPluginFile);
        auto* device = dynamic_cast<StepDevice*> (live.deviceManager.getCurrentAudioDevice());
        if (device == nullptr)
        {
            o.error = "no stand-in device";
            return o;
        }
        live.setSong (c.song);
        auto pump = [&live] (int times) {
            for (int i = 0; i < times; ++i)
            {
                live.timerCallback();
                juce::Thread::sleep (5);
            }
        };
        pump (droppedPluginFile != juce::File() ? 100 : 20); // (the rack is built and published by the engine's timer)
        if (c.style == layoutstyle::Style::clipLaunch && c.track >= 0 && c.arm)
            live.setGridTrackArmed (c.track, true);
        else if (c.channel >= 0)
            live.setSelectedChannel (c.channel); // (a track's header selects its instrument; Pattern: the rack)
        if (c.selectAfterArm >= 0)
            live.setSelectedChannel (c.selectAfterArm);
        o.target = live.noteRecordTrack();
        auto options = live.getRecordOptions();
        options.recordNotes = true;
        options.recordAudio = false;
        options.recordAutomation = false;
        options.countInBars = 0;
        options.waitForInput = false;
        options.quantise = 0;
        options.preRollBars = options.postRollBars = 0;
        live.setRecordOptions (options);
        live.stop();
        live.rewind();
        live.setRecording (true);
        live.play();
        const int blocksPerTick = (int) (StepDevice::rate / 30.0) / StepDevice::block;
        const auto at = [] (double seconds) { return (int) (seconds * StepDevice::rate) / StepDevice::block; };
        const auto blocks = at (3.0);
        for (int b = 0; b < blocks; ++b)
        {
            if (b == at (0.25))
                for (const auto key : { 60, 64, 67 })
                    live.injectMidiInput (juce::MidiMessage::noteOn (1, key, (juce::uint8) 100));
            if (b == at (0.75))
                for (const auto key : { 60, 64, 67 })
                    live.injectMidiInput (juce::MidiMessage::noteOff (1, key));
            if (b == at (1.25))
                live.injectMidiInput (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100));
            if (b == at (1.75))
                live.injectMidiInput (juce::MidiMessage::noteOff (1, 72));
            device->step();
            if (b % blocksPerTick == blocksPerTick - 1)
                live.timerCallback();
        }
        live.stop();
        pump (3);
        live.setRecording (false);
        pump (3);

        const auto& s = live.getSong();
        if (midiRec191nSongs != nullptr)
            midiRec191nSongs->push_back ({ c.name + (trackTakes ? " | after" : " | before"), s });
        int fullest = -1;
        for (int p = 0; p < (int) s.patterns.size(); ++p)
        {
            const auto n = (int) s.patterns[(std::size_t) p].notes.size();
            o.notes += n;
            if (n > 0 && (fullest < 0 || n > (int) s.patterns[(std::size_t) fullest].notes.size()))
                fullest = p;
            for (const auto& note : s.patterns[(std::size_t) p].notes)
                if (note.channel == c.channel)
                    ++o.onChannel;
        }
        o.inFirstPattern = s.patterns.empty() ? 0 : (int) s.patterns.front().notes.size();
        if (fullest >= 0)
        {
            o.where = "pattern " + juce::String (fullest + 1) + " \"" + juce::String (s.patterns[(std::size_t) fullest].name) + "\"";
            for (const auto& clip : s.playlist)
                if (clip.kind == ClipKind::pattern && clip.pattern == fullest)
                {
                    o.clipTrack = clip.track;
                    o.clipPattern = clip.pattern;
                    o.clipIsTrackClip = s.patterns[(std::size_t) fullest].trackClip;
                    o.where << ", a clip on Track " << (clip.track + 1) << " at tick " << (int) clip.start;
                    break;
                }
            if (o.clipTrack < 0)
                o.where << ", no clip on the Playlist";
            o.where << ", mode " << (s.mode == PlayMode::song ? "Song" : "Pattern");
        }
        o.songMode = s.mode == PlayMode::song;

        // the playback: what sounds, and whether muting the heard instrument silences it
        auto listen = [&] {
            live.stop();
            live.rewind();
            pump (2);
            for (int b = 0; b < at (1.5); ++b) // (the last notes' release and the instrument's own tail die out first)
                device->step();
            live.play();
            double sum = 0.0;
            for (int b = 0; b < at (2.5); ++b)
            {
                sum += device->step();
                if (b % blocksPerTick == blocksPerTick - 1)
                    live.timerCallback();
            }
            live.stop();
            return std::sqrt (sum / (at (2.5) * StepDevice::block));
        };
        o.rms = listen();
        if (c.channel >= 0 && c.channel < (int) s.channels.size())
        {
            live.editSong ([ch = c.channel] (Song& song) { song.channels[(std::size_t) ch].muted = true; });
            pump (3);
            o.rmsMuted = listen();
        }
        live.deviceManager.removeAudioCallback (&live);
        live.deviceManager.closeAudioDevice();
        return o;
    };

    droppedInstrument = {};
    droppedPluginFile = juce::File();
    struct Forget
    {
        ~Forget()
        {
            droppedInstrument = {};
            droppedPluginFile = juce::File();
        }
    } forget;
    if (pluginPath.isNotEmpty())
    {
        const juce::File file (pluginPath);
        AudioEngine probe (false);
        probe.getPluginHost().addPluginFile (file);
        for (const auto& t : probe.getPluginHost().getKnownPlugins().getTypes())
            if (t.isInstrument && juce::File (t.fileOrIdentifier).getFileName() == file.getFileName())
            {
                droppedInstrument.name = t.name.toStdString();
                droppedInstrument.instrument = InstrumentKind::plugin;
                droppedInstrument.plugin.id = t.createIdentifierString().toStdString();
                droppedInstrument.plugin.name = t.name.toStdString();
                break;
            }
        if (droppedInstrument.instrument != InstrumentKind::plugin)
            return "ERROR no instrument in " + file.getFileName();
        droppedPluginFile = file;
        say ("the dropped instrument: " + juce::String (droppedInstrument.plugin.name) + " (" + juce::String (droppedInstrument.plugin.id) + ")");
    }

    std::vector<Case> cases;
    {
        // 1. 0.1.34's new project in the Clip-launch layout (the reporter's version), a synth dropped on Track 5
        for (const auto songMode : { false, true })
        {
            Case c;
            c.name = juce::String ("Clip-launch, 0.1.34 new project, synth on Track 5 armed, ") + (songMode ? "Song" : "Pattern") + " mode";
            c.song = makeNewProject();
            linkClipLaunchStrips (c.song, 4);
            c.song.mode = songMode ? PlayMode::song : PlayMode::pattern;
            const auto r = plugindrop::instrumentOnSessionTrack (c.song, droppedSynth(), 4);
            if (! r.ok() || r.channels.empty())
                return "ERROR the synth was not dropped on Track 5";
            c.track = c.expectTrack = 4;
            c.channel = r.channels.front();
            cases.push_back (std::move (c));
        }
    }
    {
        // 2. 0.1.35's new set (Live's default set), a synth dropped on "1 MIDI", armed
        Case c;
        c.name = "Clip-launch, Live's new set, synth on 1 MIDI armed";
        c.song = makeNewProject();
        livenewset::makeDefaultSet (c.song);
        const auto r = plugindrop::instrumentOnSessionTrack (c.song, droppedSynth(), 0);
        if (! r.ok() || r.channels.empty())
            return "ERROR the synth was not dropped on 1 MIDI";
        c.track = c.expectTrack = 0;
        c.channel = r.channels.front();
        auto moved = c;
        cases.push_back (std::move (c));
        // ... and the selection then moved to "2 MIDI": its instrument is heard, so its track takes the clip
        moved.name = "Clip-launch, Live's new set, 1 MIDI armed, then 2 MIDI selected (heard)";
        moved.selectAfterArm = moved.channel = detailchain::forTrack (moved.song, 1).channel;
        moved.expectTrack = 1;
        cases.push_back (std::move (moved));
        // ... and nothing armed, "2 MIDI" selected (Live records into the selected track)
        Case none;
        none.name = "Clip-launch, Live's new set, nothing armed, 2 MIDI selected";
        none.song = makeNewProject();
        livenewset::makeDefaultSet (none.song);
        none.track = none.expectTrack = 1;
        none.arm = false;
        none.channel = detailchain::forTrack (none.song, 1).channel;
        cases.push_back (std::move (none));
    }
    {
        // 3. Simple: a new project, Track 5 made the synth's instrument track, selected
        Case c;
        c.name = "Simple, synth track selected";
        c.style = layoutstyle::Style::simple;
        c.song = makeNewProject();
        c.song.mode = PlayMode::song;
        const auto ch = trackmodes::addInstrumentTrack (c.song, droppedSynth(), 4);
        if (ch < 0)
            return "ERROR no Simple instrument track";
        c.track = c.expectTrack = 4;
        c.channel = ch;
        cases.push_back (std::move (c));
    }
    {
        // 4. Pattern (FL): the selected channel's notes into the current pattern; Pattern mode places no clip
        Case c;
        c.name = "Pattern layout, synth channel selected, Pattern mode";
        c.style = layoutstyle::Style::pattern;
        c.song = makeNewProject();
        c.song.channels.push_back (droppedSynth());
        c.song.channels.back().mixerTrack = 5;
        c.channel = (int) c.song.channels.size() - 1;
        cases.push_back (std::move (c));
    }

    const auto describe = [] (const Case& c, const Outcome& o) {
        return juce::String (o.notes) + " notes, " + juce::String (o.onChannel) + " on the heard channel " + juce::String (c.channel + 1) + "; "
               + o.where + "; playback RMS " + juce::String (o.rms, 5) + ", with the heard channel muted " + juce::String (o.rmsMuted, 6);
    };
    for (const auto& c : cases)
    {
        say ("-- " + c.name);
        if (c.expectTrack >= 0)
        {
            // 0.1.34's take (the fix off): reproduced, the notes are not in a clip of the armed track
            trackTakes = false;
            const auto before = run (c);
            trackTakes = true;
            if (before.error.isNotEmpty())
                return "ERROR " + before.error;
            say ("   before (0.1.34's take): " + describe (c, before));
            check (c.name + ": reproduced without the fix (the take is not a clip of the track)",
                   before.clipTrack != c.expectTrack || ! before.clipIsTrackClip);
        }
        const auto o = run (c);
        if (o.error.isNotEmpty())
            return "ERROR " + o.error;
        say ("   after: " + describe (c, o));
        check (c.name + ": the track the take goes to is known before Play", o.target == c.expectTrack, juce::String (o.target + 1));
        check (c.name + ": the 4 notes are recorded on the instrument heard while playing", o.notes == 4 && o.onChannel == 4,
               juce::String (o.onChannel) + " of " + juce::String (o.notes));
        if (c.expectTrack >= 0)
        {
            check (c.name + ": the take is a new clip on Track " + juce::String (c.expectTrack + 1), o.clipTrack == c.expectTrack, "clip track " + juce::String (o.clipTrack + 1));
            check (c.name + ": the clip is the track's own (the rack's pattern untouched)", o.clipIsTrackClip && o.inFirstPattern == 0,
                   juce::String (o.inFirstPattern) + " notes in the first pattern");
            check (c.name + ": Song mode", o.songMode);
        }
        else
            check (c.name + ": FL-exact, the take is in the current pattern, no clip, Pattern mode kept", o.inFirstPattern == 4 && o.clipTrack < 0 && ! o.songMode);
        check (c.name + ": the playback sounds", o.rms > 1.0e-3, juce::String (o.rms, 5));
        // (muted: silent; a take on another instrument keeps all of it)
        check (c.name + ": ... through the instrument heard while recording (muted: silent)", o.rmsMuted < o.rms * 0.05, juce::String (o.rmsMuted, 6));
    }
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}
} // namespace lynx
