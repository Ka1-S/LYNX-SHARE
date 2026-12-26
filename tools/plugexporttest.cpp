// plugexporttest <plugin.vst3 | plugin.clap | plugin.lv2 (Linux, rounds 190ov and 190pk)> <report.txt> [editor picture prefix]
// Loads LYNX's exported plugins the way a host does (round 180b, docs/PLUGIN_EXPORT.md) and checks, with no window on screen:
// the scan, the sound against the same engine run directly in this process (null test), automation, the state (a new
// instance sounds the same; the state opens as a .lynx project), the editor, memory per instance and CPU.
// Exit 0 = every check passed.

#include <atomic>
#include <thread>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <set>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <clap/clap.h>

#include "core/Effects.h"
#include "core/LynxBanks.h"
#include "core/ModelParams.h"
#include "core/RackRenderer.h"
#include "engine/ClapFormat.h"
#include "engine/ProjectFile.h"
#include "plugin/ExportProcessor.h"

#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
#endif

using namespace lynx;
using lynx::plugexport::Entry;

namespace
{
constexpr double rate = 48000.0;
constexpr int block = 512, blocks = 200;

juce::String report;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    report << (ok ? "PASS " : "FAIL ") << what << "\n";
    failures += ok ? 0 : 1;
}

double memoryMb()
{
   #if JUCE_WINDOWS
    PROCESS_MEMORY_COUNTERS c {};
    GetProcessMemoryInfo (GetCurrentProcess(), &c, sizeof (c));
    return (double) c.WorkingSetSize / 1048576.0;
   #else
    const auto fields = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
    return fields[1].getDoubleValue() * 4096.0 / 1048576.0;
   #endif
}

struct Audio
{
    std::vector<float> l, r;
    double peak() const
    {
        double p = 0.0;
        for (auto v : l) p = std::max (p, (double) std::abs (v));
        for (auto v : r) p = std::max (p, (double) std::abs (v));
        return p;
    }
    // the first sample where the two differ by more than `tolerance` (-1 = none)
    long firstDifference (const Audio& o, double tolerance = 1.0e-5) const
    {
        for (std::size_t i = 0; i < std::min (l.size(), o.l.size()); ++i)
            if (std::abs (l[i] - o.l[i]) > tolerance || std::abs (r[i] - o.r[i]) > tolerance)
                return (long) i;
        return -1;
    }
    // round 190sh: FNV-1a over the samples' bits, so two builds of the plugins can be compared render for render (the
    // report's "fingerprint" lines: the same plugin file renders the same bytes run after run)
    juce::String fingerprint() const
    {
        std::uint64_t h = 1469598103934665603ull;
        for (const auto* channel : { &l, &r })
            for (const auto v : *channel)
            {
                std::uint32_t bits;
                std::memcpy (&bits, &v, sizeof bits);
                for (int b = 0; b < 4; ++b)
                    h = (h ^ ((bits >> (8 * b)) & 0xffu)) * 1099511628211ull;
            }
        return juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 16);
    }
    double difference (const Audio& o) const
    {
        double p = l.size() == o.l.size() ? 0.0 : 1e9;
        for (std::size_t i = 0; i < std::min (l.size(), o.l.size()); ++i)
            p = std::max ({ p, (double) std::abs (l[i] - o.l[i]), (double) std::abs (r[i] - o.r[i]) });
        return p;
    }
};

// test input: a decaying noise / sine mix (deterministic)
void fillInput (float* l, float* r, int n, int start)
{
    Noise noise;
    noise.state = 0x1234567u + (std::uint32_t) start;
    for (int i = 0; i < n; ++i)
    {
        const auto t = (double) (start + i) / rate;
        const auto v = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 440.0 * t) + 0.1f * noise.next();
        l[i] = v;
        r[i] = 0.7f * v;
    }
}

juce::MidiBuffer notesFor (int b)
{
    juce::MidiBuffer m;
    if (b == 2) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 100);
    if (b == 2) m.addEvent (juce::MidiMessage::noteOn (1, 67, 0.6f), 300);
    if (b == 100) m.addEvent (juce::MidiMessage::noteOff (1, 60), 50);
    if (b == 100) m.addEvent (juce::MidiMessage::noteOff (1, 67), 50);
    return m;
}

Audio render (juce::AudioProcessor& p, bool instrument, double* seconds = nullptr)
{
    Audio out;
    p.setPlayConfigDetails (instrument ? 0 : 2, 2, rate, block);
    p.prepareToPlay (rate, block);
    juce::AudioBuffer<float> buffer (2, block);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int b = 0; b < blocks; ++b)
    {
        buffer.clear();
        if (! instrument)
            fillInput (buffer.getWritePointer (0), buffer.getWritePointer (1), block, b * block);
        auto midi = instrument ? notesFor (b) : juce::MidiBuffer();
        p.processBlock (buffer, midi);
        out.l.insert (out.l.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + block);
        out.r.insert (out.r.end(), buffer.getReadPointer (1), buffer.getReadPointer (1) + block);
    }
    if (seconds != nullptr)
        *seconds = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    p.releaseResources();
    return out;
}

// Round 188b: an effect with its side-chain bus switched on (stereo), the side fed with `side` × a square wave; the main
// input as in render(). Empty: the host couldn't switch the bus on.
Audio renderWithSide (juce::AudioProcessor& p, float side)
{
    Audio out;
    auto layout = p.getBusesLayout();
    if (layout.inputBuses.size() < 2)
        return out;
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    if (! p.setBusesLayout (layout))
        return out;
    p.setRateAndBufferSizeDetails (rate, block);
    p.prepareToPlay (rate, block);
    const auto channels = juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    juce::AudioBuffer<float> buffer (channels, block);
    for (int b = 0; b < blocks; ++b)
    {
        buffer.clear();
        fillInput (buffer.getWritePointer (0), buffer.getWritePointer (1), block, b * block);
        for (int c = 2; c < juce::jmin (4, channels); ++c)
            for (int i = 0; i < block; ++i)
                buffer.setSample (c, i, side * (i % 64 < 32 ? 1.0f : -1.0f));
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        out.l.insert (out.l.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + block);
        out.r.insert (out.r.end(), buffer.getReadPointer (1), buffer.getReadPointer (1) + block);
    }
    p.releaseResources();
    // (back to the main buses only, as render() expects)
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::disabled();
    p.setBusesLayout (layout);
    return out;
}

// The same engine with no plugin between: the effect itself / a rack with the channel
Audio directEffect (EffectKind kind, const EffectParams& params)
{
    const juce::ScopedNoDenormals noDenormals; // (as the plugin's processBlock: denormals flushed)
    Audio out;
    // the slot the plugin itself starts with, its engine revision included (EffectSlot::engineRev: Corrode's sinc read from
    // 18 and Timeprism's deferred frames from 32 failed the null test against an engine without one, 191o)
    auto effect = makeEffect (makeEffectSlot (kind));
    effect->prepare (rate);
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    for (int b = 0; b < blocks; ++b)
    {
        fillInput (l.data(), r.data(), block, b * block);
        effect->setSongPosition (0.0);
        effect->setPlaying (false);
        effect->process (l.data(), r.data(), block, params, 120.0);
        out.l.insert (out.l.end(), l.begin(), l.end());
        out.r.insert (out.r.end(), r.begin(), r.end());
    }
    return out;
}

Audio directInstrument (const Entry& entry)
{
    Audio out;
    auto song = Song::makeDefault();
    song.channels.clear();
    song.mixer.resize (2);
    song.mixer[0].effects.clear();
    song.mixer[1].effects.clear();
    // the plugin's own starting channel (round 190pq): Tetra and Braid have no preset bank, and dereferencing the empty
    // banks::defaultChannel copied a ChannelDef from garbage (CI plugins run 44975814572: std::length_error in the CLAP)
    auto channel = plugexport::instrumentChannel (entry);
    channel.mixerTrack = 0;
    song.channels.push_back (std::move (channel));
    auto state = RackState::build (song, nullptr, rate);
    auto renderer = std::make_unique<RackRenderer>();
    renderer->prepare (rate, block);
    LiveEventQueue queue;
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    for (int b = 0; b < blocks; ++b)
    {
        auto done = 0;
        const auto upTo = [&] (int end) {
            if (end > done)
                renderer->process (state.get(), false, 0.0, end - done, l.data() + done, r.data() + done, &queue);
            done = std::max (done, end);
        };
        for (const auto m : notesFor (b))
        {
            upTo (m.samplePosition);
            const auto message = m.getMessage();
            NoteEvent e;
            e.channel = 0;
            e.key = message.getNoteNumber();
            e.type = message.isNoteOn() ? NoteEvent::Type::on : NoteEvent::Type::off;
            e.velocity = message.isNoteOn() ? message.getFloatVelocity() : 0.0f;
            queue.push (e);
        }
        upTo (block);
        out.l.insert (out.l.end(), l.begin(), l.end());
        out.r.insert (out.r.end(), r.begin(), r.end());
    }
    return out;
}

void writeEditorPicture (const Entry& entry, const juce::String& prefix)
{
    std::unique_ptr<juce::AudioProcessor> p (plugexport::makeProcessor (entry));
    {
        juce::MemoryBlock state; // (in-process: a VST3 host sees it inside JUCE's own chunk)
        p->getStateInformation (state);
        juce::String parseError;
        check (ProjectFile::fromJson (juce::String::createStringFromData (state.getData(), (int) state.getSize()), parseError).has_value(),
               "the state opens as a .lynx project " + parseError);
    }
    const auto before = memoryMb();
    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorIfNeeded());
    check (editor != nullptr && editor->getWidth() > 100 && editor->getHeight() > 50,
           juce::String ("in-process editor of ") + entry.name + " " + juce::String (editor != nullptr ? editor->getWidth() : 0) + "x" + juce::String (editor != nullptr ? editor->getHeight() : 0));
    report << "  editor open adds " << juce::String (memoryMb() - before, 1) << " MB\n";
    if (editor == nullptr)
        return;
    juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
    {
        juce::Graphics g (image);
        editor->paintEntireComponent (g, false);
    }
    const juce::File file (prefix + juce::String (entry.name).removeCharacters (" ") + ".png");
    file.deleteFile();
    juce::PNGImageFormat png;
    if (auto stream = file.createOutputStream())
        png.writeImageToStream (image, *stream);
    p->editorBeingDeleted (editor.get());
    editor.reset();
}

} // namespace
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#else
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // (juce_events' native code)
#endif
namespace
{
// Lets the message loop (and a CLAP plugin's timer) run for a while
void pump (int ms, const std::function<void()>& tick = {})
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
    {
       #if JUCE_MAC
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.005, false); // (JUCE's messages come through the main run loop)
       #else
        while (juce::detail::dispatchNextMessageOnSystemQueue (true)) {}
        juce::Thread::sleep (5);
       #endif
        if (tick)
            tick();
    }
}

// Counts what a host would take as an edit: parameter changes coming from the plugin
struct EditCounter final : juce::AudioProcessorParameter::Listener
{
    std::atomic<int> changes { 0 };
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool) override { ++changes; }
};

// A loaded state (a project being opened) is not an edit: the host must get no parameter changes from it, at once or
// later from the editor's sync (round 180b: FL Studio asked to save a project it had only opened)
void stateLoadIsSilent (juce::AudioPluginFormat& format, const juce::PluginDescription& description, const juce::MemoryBlock& state)
{
    juce::String error;
    auto third = format.createInstanceFromDescription (description, rate, block, error);
    if (third == nullptr)
        return;
    third->prepareToPlay (rate, block);
    EditCounter counter;
    for (auto* p : third->getParameters())
        p->addListener (&counter);
    third->setStateInformation (state.getData(), (int) state.getSize());
    // (JUCE's VST3 host re-reads every value inside setStateInformation and tells its own listeners: that is the host
    // updating its view, not an edit from the plugin, whose wrapper sends none while a state loads; what comes later is)
    report << "  host refreshed " << counter.changes.exchange (0) << " values inside the state load\n";
    pump (300);
    const auto afterLoad = counter.changes.load();
    std::unique_ptr<juce::AudioProcessorEditor> editor (third->createEditorIfNeeded());
    pump (600);
    const auto withEditor = counter.changes.load() - afterLoad;
    editor.reset();
    for (auto* p : third->getParameters())
        p->removeListener (&counter);
    check (afterLoad == 0 && withEditor == 0, "a loaded state sends the host no edits: " + juce::String (afterLoad)
                                                  + " at load, " + juce::String (withEditor) + " with the editor open");
}

// ---- latency of a restored state (round 191o)
// The same state as LYNX 0.1.34 saved it: slots of engine revision 3 (some effects have another latency there: Timeprism
// 4096 samples, 5120 from revision 32). The number is replaced in place, in the plain JSON (CLAP) or inside the base64
// runs JUCE's VST3 / LV2 hosts wrap it in.
constexpr int oldRevision = 3;

int replaceRevision (juce::MemoryBlock& block)
{
    static const std::string key = "\"engineRev\":";
    auto* data = static_cast<char*> (block.getData());
    const auto size = block.getSize();
    int found = 0;
    for (std::size_t i = 0; i + key.size() < size; ++i)
        if (std::memcmp (data + i, key.data(), key.size()) == 0)
        {
            auto from = i + key.size(), to = from;
            while (to < size && data[to] == ' ')
                ++to;
            while (to < size && juce::CharacterFunctions::isDigit (data[to]))
                ++to;
            if (to == from)
                continue;
            std::memset (data + from, ' ', to - from);
            data[to - 1] = (char) ('0' + oldRevision);
            ++found;
        }
    return found;
}

juce::MemoryBlock asOldRevision (const juce::MemoryBlock& state, int& found)
{
    auto out = state;
    found = replaceRevision (out);
    if (found > 0)
        return out;
    // JUCE's base64: "<bytes>.<characters>"
    std::string text (static_cast<const char*> (state.getData()), state.getSize());
    const auto isCode = [] (char c) { return juce::CharacterFunctions::isLetterOrDigit (c) || c == '+' || c == '.'; };
    for (std::size_t i = 0; i < text.size();)
    {
        if (! isCode (text[i]))
        {
            ++i;
            continue;
        }
        auto end = i;
        while (end < text.size() && isCode (text[end]))
            ++end;
        if (end - i > 64)
        {
            const auto run = juce::String (text.substr (i, end - i));
            juce::MemoryBlock inner;
            if (inner.fromBase64Encoding (run))
                if (const auto n = replaceRevision (inner); n > 0)
                    if (const auto coded = inner.toBase64Encoding().toStdString(); coded.size() == end - i)
                    {
                        text.replace (i, end - i, coded);
                        found += n;
                    }
        }
        i = end;
    }
    return { text.data(), text.size() };
}

// ---- a latency that changes while the plugin plays (round 192a)
// The first of the effect's settings that gives its engine another latency, found on the engine itself
struct LatencyMove
{
    int param = -1;
    float value = 0.0f;
    int before = 0, after = 0;
};
LatencyMove latencyMoveOf (const Entry& entry)
{
    static std::map<const Entry*, LatencyMove> known;
    if (const auto it = known.find (&entry); it != known.end())
        return it->second;
    LatencyMove found;
    if (! entry.instrument)
    {
        const juce::ScopedNoDenormals noDenormals;
        const auto latencyWith = [&entry] (const EffectParams& params) {
            auto effect = makeEffect (makeEffectSlot (entry.effect));
            effect->prepare (rate);
            std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
            for (int b = 0; b < 8; ++b)
            {
                fillInput (l.data(), r.data(), block, b * block);
                effect->process (l.data(), r.data(), block, params, 120.0);
            }
            return effect->latencySamples();
        };
        // (the values the plugin itself has: a stepped setting takes only its steps)
        std::unique_ptr<juce::AudioProcessor> p (plugexport::makeProcessor (entry));
        const auto defaults = makeEffectSlot (entry.effect).params;
        found.before = latencyWith (defaults);
        for (int i = 0; found.param < 0 && i < p->getParameters().size(); ++i)
            for (const auto v : { 0.0f, 1.0f, 0.5f, 0.25f, 0.75f })
            {
                auto params = defaults;
                p->getParameters()[i]->setValue (v);
                params[(std::size_t) i] = p->getParameters()[i]->getValue();
                if (const auto latency = latencyWith (params); latency != found.before)
                {
                    found = { i, params[(std::size_t) i], found.before, latency };
                    break;
                }
            }
    }
    return known[&entry] = found;
}

// The same for the CLAP, with a host of our own that sees what LYNX's CLAP host ignores: parameter events the plugin
// sends out and host_state.mark_dirty ("project modified")
struct RawClapHost
{
    static inline std::atomic<int> dirty { 0 }, flushes { 0 }, restarts { 0 }, latencyInActivate { 0 }, latencyElsewhere { 0 };
    static inline std::atomic<bool> activating { false }, callback { false };
    static inline bool noTimers = false; // (round 192a: a Linux host without timer support: nothing runs JUCE's timers)
    static inline clap_id timer = CLAP_INVALID_ID;
    clap_host_t host {};
    clap_host_params_t params { [] (const clap_host_t*, clap_param_rescan_flags) {}, [] (const clap_host_t*, clap_id, clap_param_clear_flags) {},
                                [] (const clap_host_t*) { ++flushes; } };
    clap_host_state_t state { [] (const clap_host_t*) { ++dirty; } };
    clap_host_latency_t latency { [] (const clap_host_t*) { ++(activating ? latencyInActivate : latencyElsewhere); } };
    clap_host_timer_support_t timers { [] (const clap_host_t*, uint32_t, clap_id* id) { *id = timer = 1; return true; },
                                       [] (const clap_host_t*, clap_id) { timer = CLAP_INVALID_ID; return true; } };
    RawClapHost()
    {
        host.clap_version = CLAP_VERSION;
        host.host_data = this;
        host.name = "plugexporttest";
        host.vendor = "LYNX";
        host.url = "";
        host.version = "1";
        host.get_extension = [] (const clap_host_t* h, const char* id) -> const void* {
            auto* self = static_cast<RawClapHost*> (h->host_data);
            if (std::strcmp (id, CLAP_EXT_PARAMS) == 0) return &self->params;
            if (std::strcmp (id, CLAP_EXT_STATE) == 0) return &self->state;
            if (std::strcmp (id, CLAP_EXT_LATENCY) == 0) return &self->latency;
            if (std::strcmp (id, CLAP_EXT_TIMER_SUPPORT) == 0 && ! noTimers) return &self->timers;
            return nullptr;
        };
        host.request_restart = [] (const clap_host_t*) { ++restarts; };
        host.request_process = [] (const clap_host_t*) {};
        host.request_callback = [] (const clap_host_t*) { callback = true; };
    }
};

// Round 192a: a setting that brings another latency, moved while a CLAP plays: the plugin asks for one restart, says the
// number while it is activated, and is content with it afterwards. On Linux in a host that runs no timers for it.
void clapLiveLatency (const clap_plugin_entry_t* clapEntry, const Entry& entry)
{
    const auto move = latencyMoveOf (entry);
    if (move.param < 0)
        return;
    RawClapHost::noTimers = true;
    const juce::ScopeGuard back { [] { RawClapHost::noTimers = false; } };
    RawClapHost host;
    const auto* factory = static_cast<const clap_plugin_factory_t*> (clapEntry->get_factory (CLAP_PLUGIN_FACTORY_ID));
    const auto* plugin = factory != nullptr ? factory->create_plugin (factory, &host.host, entry.clapId) : nullptr;
    if (plugin == nullptr || ! plugin->init (plugin))
        return check (false, "CLAP instance for the live latency");
    const auto* latency = static_cast<const clap_plugin_latency_t*> (plugin->get_extension (plugin, CLAP_EXT_LATENCY));
    const auto activate = [&] {
        RawClapHost::activating = true;
        const auto ok = plugin->activate (plugin, rate, 1, (uint32_t) block) && plugin->start_processing (plugin);
        RawClapHost::activating = false;
        return ok;
    };
    struct Events
    {
        clap_event_param_value_t value {};
        bool any = false;
    } events;
    events.value.header.size = sizeof (events.value);
    events.value.header.type = CLAP_EVENT_PARAM_VALUE;
    events.value.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    events.value.param_id = (clap_id) move.param;
    events.value.note_id = events.value.port_index = events.value.channel = events.value.key = -1;
    clap_input_events_t in { &events, [] (const clap_input_events_t* e) -> uint32_t { return static_cast<Events*> (e->ctx)->any ? 1u : 0u; },
                             [] (const clap_input_events_t* e, uint32_t) -> const clap_event_header_t* { return &static_cast<Events*> (e->ctx)->value.header; } };
    clap_output_events_t out { nullptr, [] (const clap_output_events_t*, const clap_event_header_t*) { return true; } };
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block), quiet ((std::size_t) block);
    // (at the pace of a playing song: how long the number has to stay the same is a matter of time)
    const auto play = [&] (int ms) {
        for (int b = 0; b * block * 1000 < ms * (int) rate; ++b)
        {
            fillInput (l.data(), r.data(), block, b * block);
            float* main[] { l.data(), r.data() };
            float* side[] { quiet.data(), quiet.data() };
            clap_audio_buffer_t ins[2] {}, outs[1] {};
            ins[0].data32 = outs[0].data32 = main;
            ins[1].data32 = side;
            ins[0].channel_count = ins[1].channel_count = outs[0].channel_count = 2;
            clap_process_t p {};
            p.frames_count = (uint32_t) block;
            p.audio_inputs = ins;
            p.audio_inputs_count = 2;
            p.audio_outputs = outs;
            p.audio_outputs_count = 1;
            p.in_events = &in;
            p.out_events = &out;
            plugin->process (plugin, &p);
            events.any = false;
            if (RawClapHost::callback.exchange (false))
                plugin->on_main_thread (plugin);
           #if JUCE_WINDOWS || JUCE_MAC
            pump (10); // (every host there has a message loop, and the plugin's own timer runs by it)
           #else
            juce::Thread::sleep (10);
           #endif
        }
    };
    RawClapHost::callback = false;
    auto ok = activate();
    play (600);
    RawClapHost::restarts = 0;
    RawClapHost::latencyInActivate = 0;
    RawClapHost::latencyElsewhere = 0;
    const auto before = (int) latency->get (plugin);
    events.value.value = (double) move.value;
    events.any = true;
    play (800);
    const auto restarts = RawClapHost::restarts.load();
    plugin->stop_processing (plugin);
    plugin->deactivate (plugin);
    ok = activate() && ok;
    const auto after = (int) latency->get (plugin), inside = RawClapHost::latencyInActivate.load();
    play (800);
    check (ok && before == move.before && restarts == 1 && after == move.after && inside == 1 && RawClapHost::restarts == 1 && RawClapHost::latencyElsewhere == 0,
           "CLAP latency " + juce::String (before) + " -> " + juce::String (after) + " by a setting moved while it plays (the engine: " + juce::String (move.before) + " -> "
               + juce::String (move.after) + "): restart asked " + juce::String (restarts) + ", changed() while activating " + juce::String (inside) + ", asked again afterwards "
               + juce::String (RawClapHost::restarts - restarts) + ", changed() elsewhere " + juce::String (RawClapHost::latencyElsewhere.load()));
    plugin->stop_processing (plugin);
    plugin->deactivate (plugin);
    plugin->destroy (plugin);
}

void clapStateLoadIsSilent (const juce::File& file, const Entry& entry)
{
    std::fprintf (stderr, "plugexporttest: CLAP state in a plain host: %s\n", entry.name); // (the report is written at the end; this says where a crash was)
    std::fflush (stderr);
    // a state with moved parameters, from the same engine in this process
    std::unique_ptr<juce::AudioProcessor> source (plugexport::makeProcessor (entry));
    for (auto* p : source->getParameters())
        p->setValueNotifyingHost (std::fmod (p->getDefaultValue() + 0.37f, 1.0f));
    juce::MemoryBlock saved;
    source->getStateInformation (saved);

    juce::DynamicLibrary library;
    auto binary = file; // (macOS: the executable inside the .clap bundle; clap_entry.init still gets the bundle)
    if (file.isDirectory())
        if (const auto inside = file.getChildFile ("Contents/MacOS").getChildFile (file.getFileNameWithoutExtension()); inside.existsAsFile())
            binary = inside;
    if (! library.open (binary.getFullPathName()))
        return check (false, "CLAP opens in a plain host");
    const auto* clapEntry = static_cast<const clap_plugin_entry_t*> (library.getFunction ("clap_entry"));
    if (clapEntry == nullptr || ! clapEntry->init (file.getFullPathName().toRawUTF8()))
        return check (false, "CLAP entry in a plain host");
    {
        RawClapHost host;
        const auto* factory = static_cast<const clap_plugin_factory_t*> (clapEntry->get_factory (CLAP_PLUGIN_FACTORY_ID));
        const auto* plugin = factory != nullptr ? factory->create_plugin (factory, &host.host, entry.clapId) : nullptr;
        if (plugin == nullptr || ! plugin->init (plugin))
            check (false, "CLAP instance in a plain host");
        else
        {
            const auto* state = static_cast<const clap_plugin_state_t*> (plugin->get_extension (plugin, CLAP_EXT_STATE));
            const auto* params = static_cast<const clap_plugin_params_t*> (plugin->get_extension (plugin, CLAP_EXT_PARAMS));
            const auto* gui = static_cast<const clap_plugin_gui_t*> (plugin->get_extension (plugin, CLAP_EXT_GUI));
            const auto* timer = static_cast<const clap_plugin_timer_support_t*> (plugin->get_extension (plugin, CLAP_EXT_TIMER_SUPPORT));
            int sentOut = 0;
            clap_input_events_t none { nullptr, [] (const clap_input_events_t*) -> uint32_t { return 0; },
                                       [] (const clap_input_events_t*, uint32_t) -> const clap_event_header_t* { return nullptr; } };
            clap_output_events_t out { &sentOut, [] (const clap_output_events_t* o, const clap_event_header_t*) { ++*static_cast<int*> (o->ctx); return true; } };
            auto tick = [&] {
                if (timer != nullptr && RawClapHost::timer != CLAP_INVALID_ID)
                    timer->on_timer (plugin, RawClapHost::timer);
                if (params != nullptr)
                    params->flush (plugin, &none, &out);
            };
            struct Reader { const juce::MemoryBlock* data; std::size_t at = 0; } reader { &saved };
            clap_istream_t in { &reader, [] (const clap_istream_t* s, void* buffer, uint64_t size) -> int64_t {
                auto* r = static_cast<Reader*> (s->ctx);
                const auto n = std::min<std::size_t> ((std::size_t) size, r->data->getSize() - r->at);
                std::memcpy (buffer, static_cast<const char*> (r->data->getData()) + r->at, n);
                r->at += n;
                return (int64_t) n;
            } };
            RawClapHost::dirty = 0;
            const auto loaded = state != nullptr && state->load (plugin, &in);
            check (loaded, "CLAP state loads in a plain host");
            pump (300, tick);
            const auto atLoad = RawClapHost::dirty.load() + sentOut;
            int withEditor = 0;
           #if JUCE_WINDOWS
            const char* api = CLAP_WINDOW_API_WIN32;
           #else
            const char* api = CLAP_WINDOW_API_X11;
           #endif
            if (gui != nullptr && gui->create (plugin, api, false))
            {
                const auto before = RawClapHost::dirty.load() + sentOut;
                pump (600, tick);
                withEditor = RawClapHost::dirty.load() + sentOut - before;
                gui->destroy (plugin);
            }
            check (atLoad == 0 && withEditor == 0, "a loaded CLAP state marks nothing dirty and sends no parameter events: "
                                                       + juce::String (atLoad) + " at load, " + juce::String (withEditor) + " with the editor open");
            // round 191o: the latency may change only while the plugin is being activated (clap/ext/latency.h): a state that
            // brings another latency into an active plugin asks for a restart, and says so in the next activate
            const auto* latency = static_cast<const clap_plugin_latency_t*> (plugin->get_extension (plugin, CLAP_EXT_LATENCY));
            if (state != nullptr && latency != nullptr)
            {
                std::unique_ptr<juce::AudioProcessor> defaults (plugexport::makeProcessor (entry));
                juce::MemoryBlock fresh;
                defaults->getStateInformation (fresh);
                int found = 0;
                const auto old = asOldRevision (fresh, found);
                const auto load = [&] (const juce::MemoryBlock& s) {
                    Reader from { &s };
                    auto stream = in;
                    stream.ctx = &from;
                    return state->load (plugin, &stream);
                };
                const auto activate = [&] {
                    RawClapHost::activating = true;
                    const auto ok = plugin->activate (plugin, rate, 1, (uint32_t) block);
                    RawClapHost::activating = false;
                    return ok ? (int) latency->get (plugin) : -1;
                };
                const auto clear = [] { RawClapHost::restarts = 0; RawClapHost::latencyInActivate = 0; RawClapHost::latencyElsewhere = 0; };
                clear();
                auto ok = load (old);
                const auto before = activate();
                plugin->deactivate (plugin);
                ok = load (fresh) && ok;
                const auto now = activate();
                const auto inactive = RawClapHost::restarts.load() + RawClapHost::latencyElsewhere.load();
                clear();
                ok = load (fresh) && ok;
                const auto unchanged = RawClapHost::restarts.load() + RawClapHost::latencyElsewhere.load();
                clear();
                ok = load (old) && ok;
                const auto restarts = RawClapHost::restarts.load(), outside = RawClapHost::latencyElsewhere.load();
                plugin->deactivate (plugin);
                const auto after = activate();
                const auto inside = RawClapHost::latencyInActivate.load();
                plugin->deactivate (plugin);
                const auto expected = before != now ? 1 : 0;
                check (ok && found > 0 && after == before && inactive == 0 && unchanged == 0 && outside == 0 && restarts == expected && inside == expected,
                       "CLAP latency " + juce::String (now) + " -> " + juce::String (before) + " by a state: restart asked " + juce::String (restarts)
                           + ", changed() while activating " + juce::String (inside) + ", elsewhere " + juce::String (outside) + " (expected " + juce::String (expected) + ", "
                           + juce::String (expected) + ", 0), same or inactive " + juce::String (unchanged + inactive) + ", after the restart " + juce::String (after));
            }
            plugin->destroy (plugin);
        }
    }
    clapLiveLatency (clapEntry, entry);
    clapEntry->deinit();
}

void playBlocks (juce::AudioProcessor& p, bool instrument, int count)
{
    juce::AudioBuffer<float> buffer (2, block);
    for (int b = 0; b < count; ++b)
    {
        buffer.clear();
        if (! instrument)
            fillInput (buffer.getWritePointer (0), buffer.getWritePointer (1), block, b * block);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
    }
}

// A state restored into an instance that is already prepared and playing reports the latency of the engine it restored, as
// an instance that got the state before it was prepared does
void restoredLatency (juce::AudioPluginFormat& format, const juce::PluginDescription& description, const Entry& entry, const juce::MemoryBlock& state)
{
    int found = 0;
    const auto old = asOldRevision (state, found);
    check (found > 0, "the state names an engine revision (" + juce::String (found) + ")");
    juce::String error;
    const auto prepared = [&] (const juce::MemoryBlock* before) {
        auto p = format.createInstanceFromDescription (description, rate, block, error);
        if (p == nullptr)
            return p;
        if (before != nullptr)
            p->setStateInformation (before->getData(), (int) before->getSize());
        p->setPlayConfigDetails (entry.instrument ? 0 : 2, 2, rate, block);
        p->prepareToPlay (rate, block);
        playBlocks (*p, entry.instrument, 4);
        pump (60);
        return p;
    };
    const auto latencyOf = [&] (const juce::MemoryBlock& s) {
        auto p = prepared (&s);
        return p != nullptr ? p->getLatencySamples() : -1;
    };
    const auto now = latencyOf (state), before = latencyOf (old);
    // (and the engine run directly with the same slot, after it played: the number itself is right)
    const auto direct = [&] (int revision) {
        if (entry.instrument)
            return 0;
        auto slot = makeEffectSlot (entry.effect);
        slot.engineRev = revision;
        auto p = prepared (&state); // (played: JUCE's LV2 host learns the values a state brought from the plugin's next blocks)
        if (p == nullptr)
            return -1;
        const auto named = (int) effectInfo (entry.effect).params.size();
        for (int i = 0; i < named; ++i)
            for (auto* q : p->getParameters())
                if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*> (q);
                    format.getName() == "LV2" ? hosted != nullptr && hosted->getParameterID().endsWith (":p" + juce::String (i)) : q->getParameterIndex() == i)
                    slot.params[(std::size_t) i] = q->getValue();
        auto effect = makeEffect (slot);
        effect->prepare (rate);
        std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
        for (int b = 0; b < 4; ++b)
        {
            fillInput (l.data(), r.data(), block, b * block);
            effect->process (l.data(), r.data(), block, slot.params, 120.0);
        }
        return effect->latencySamples();
    };
    const auto current = entry.instrument ? 0 : makeEffectSlot (entry.effect).engineRev;
    const auto directNow = direct (current), directOld = direct (oldRevision);
    check (now == directNow && before == directOld, "the latency of a state loaded before playing is the engine's: " + juce::String (now) + " / " + juce::String (directNow)
                                                        + ", 0.1.34's " + juce::String (before) + " / " + juce::String (directOld));
    auto live = prepared (nullptr);
    if (live == nullptr)
        return check (false, "instance for the latency check " + error);
    const auto restore = [&] (const juce::MemoryBlock& s) {
        live->setStateInformation (s.getData(), (int) s.getSize());
        playBlocks (*live, entry.instrument, 4);
        pump (120); // (VST3: the host is told on the message thread; CLAP: it restarts the plugin there)
        playBlocks (*live, entry.instrument, 4);
        return live->getLatencySamples();
    };
    const auto toOld = restore (old), toNew = restore (state);
    check (toOld == before && toNew == now, "a state restored while playing reports its own latency: 0.1.34's " + juce::String (toOld) + " (expected "
                                                + juce::String (before) + "), new " + juce::String (toNew) + " (expected " + juce::String (now) + ")");
    live->releaseResources();

    // the processor itself, the state coming on another thread: the right latency, and the host told only when it changed
    struct Told final : juce::AudioProcessorListener
    {
        std::atomic<int> latency { 0 };
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { latency += d.latencyChanged ? 1 : 0; }
    } told;
    std::unique_ptr<juce::AudioProcessor> own (plugexport::makeProcessor (entry));
    juce::MemoryBlock plain;
    own->getStateInformation (plain);
    int unused = 0;
    const auto plainOld = asOldRevision (plain, unused);
    // (its default state: what each of the two states has when it is loaded before prepareToPlay)
    const auto latencyFrom = [&] (const juce::MemoryBlock& s) {
        std::unique_ptr<juce::AudioProcessor> p (plugexport::makeProcessor (entry));
        p->setStateInformation (s.getData(), (int) s.getSize());
        p->prepareToPlay (rate, block);
        return p->getLatencySamples();
    };
    const auto ownNow = latencyFrom (plain), ownOld = latencyFrom (plainOld);
    own->prepareToPlay (rate, block);
    own->addListener (&told);
    const auto load = [&] (const juce::MemoryBlock& s) {
        told.latency = 0;
        std::thread ([&] { own->setStateInformation (s.getData(), (int) s.getSize()); }).join();
        return told.latency.load();
    };
    const auto same = load (plain), changed = load (plainOld);
    const auto latencyOld = own->getLatencySamples();
    const auto again = load (plainOld);
    own->removeListener (&told);
    check (same == 0 && again == 0 && changed == (ownOld != ownNow ? 1 : 0) && latencyOld == ownOld,
           "a state from another thread: latency " + juce::String (latencyOld) + " (expected " + juce::String (ownOld) + "), host told " + juce::String (changed)
               + " times, " + juce::String (same + again) + " when nothing changed");
}

// Round 192a: a setting that brings another latency, moved by the host while the plugin plays: the host has the new number
// soon after, once, and the old one when the setting goes back
void liveLatency (juce::AudioPluginFormat& format, const juce::PluginDescription& description, const Entry& entry)
{
    const auto move = latencyMoveOf (entry);
    if (move.param < 0)
    {
        report << "  no setting changes its latency\n";
        return;
    }
    juce::String error;
    auto p = format.createInstanceFromDescription (description, rate, block, error);
    if (p == nullptr)
        return check (false, "instance for the live latency " + error);
    juce::AudioProcessorParameter* setting = nullptr;
    for (auto* q : p->getParameters())
        if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*> (q);
            format.getName() == "LV2" ? hosted != nullptr && hosted->getParameterID().endsWith (":p" + juce::String (move.param)) : q->getParameterIndex() == move.param)
            setting = q;
    if (setting == nullptr)
        return check (false, "the setting of the live latency is there");
    struct Told final : juce::AudioProcessorListener
    {
        std::atomic<int> times { 0 };
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override { times += d.latencyChanged ? 1 : 0; }
    } told;
    p->setPlayConfigDetails (2, 2, rate, block);
    p->prepareToPlay (rate, block);
    const auto playFor = [&p] (int ms) {
        for (const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; juce::Time::getMillisecondCounter() < end;)
        {
            playBlocks (*p, false, 1);
            pump (10);
        }
    };
    playFor (700);
    const auto first = p->getLatencySamples();
    p->addListener (&told);
    const auto was = setting->getValue();
    setting->setValue (move.value);
    playFor (1200);
    const auto moved = p->getLatencySamples(), times = told.times.exchange (0);
    setting->setValue (was);
    playFor (1200);
    const auto back = p->getLatencySamples(), timesBack = told.times.load();
    p->removeListener (&told);
    p->releaseResources();
    check (first == move.before && moved == move.after && back == move.before && times == 1 && timesBack == 1,
           "'" + setting->getName (40) + "' moved while it plays: latency " + juce::String (first) + " -> " + juce::String (moved) + " -> " + juce::String (back)
               + " (the engine: " + juce::String (move.before) + " -> " + juce::String (move.after) + "), the host told " + juce::String (times) + " and " + juce::String (timesBack) + " times");
}

const Entry* entryNamed (const juce::String& name)
{
    for (const auto& e : plugexport::catalog)
        if (name == e.name)
            return &e;
    return nullptr;
}

// Round 191o: a host may delete the last of LYNX's plugins (JUCE shuts down inside it) and open one again. Its editor's
// kept text goes with JUCE (ui/TextCache.h): the second editor must paint what the first did. Called before main starts JUCE
// for good, so that JUCE does shut down in between; the editor runs in this process, where its picture can be read
void reopenedEditorPaintsTheSame (const Entry& entry)
{
    const auto painted = [&entry] {
        juce::ScopedJuceInitialiser_GUI gui;
        std::unique_ptr<juce::AudioProcessor> p (plugexport::makeProcessor (entry));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorIfNeeded());
        if (editor == nullptr)
            return juce::Image();
        juce::Image image (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            editor->paintEntireComponent (g, false);
        }
        return image;
    };
    const auto first = painted(), second = painted();
    auto different = first.isValid() && first.getBounds() == second.getBounds() ? 0 : -1;
    std::set<juce::uint32> colours;
    if (different == 0)
    {
        const juce::Image::BitmapData a (first, juce::Image::BitmapData::readOnly), b (second, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < a.height; ++y)
            for (int x = 0; x < a.width; ++x)
            {
                different += a.getPixelColour (x, y) != b.getPixelColour (x, y) ? 1 : 0;
                colours.insert (a.getPixelColour (x, y).getARGB());
            }
    }
    check (different == 0 && colours.size() > 50, juce::String (entry.name) + "'s editor paints the same after JUCE shut down and started again: "
                                                      + juce::String (different) + " pixels differ, " + juce::String ((int) colours.size()) + " colours");
}

void testPlugin (juce::AudioPluginFormat& format, const juce::PluginDescription& description, const juce::String& picturePrefix)
{
    std::fprintf (stderr, "plugexporttest: %s (%s)\n", description.name.toRawUTF8(), format.getName().toRawUTF8());
    std::fflush (stderr);
    const auto* entry = entryNamed (description.name);
    check (entry != nullptr, "known name: " + description.name);
    if (entry == nullptr)
        return;
    report << "--- " << description.name << " (" << format.getName() << ", " << (description.isInstrument ? "instrument" : "effect") << ")\n";
    check (description.isInstrument == entry->instrument, "scan says instrument or effect correctly");

    juce::String error;
    const auto base = memoryMb();
    auto make = [&] { return format.createInstanceFromDescription (description, rate, block, error); };
    auto instance = make();
    check (instance != nullptr, "instance " + error);
    if (instance == nullptr)
        return;
    report << "  first instance: +" << juce::String (memoryMb() - base, 1) << " MB\n";
    // the effect engine's parameter i in the host's list. JUCE's LV2 host lists the plugin's lv2:Parameter properties in
    // an order of its own and adds the lv2:enabled port as "Bypass": there it is the one whose id ends in ":p<i>" (the
    // plugin's parameter id, round 190pk); the VST3 and CLAP hosts keep the plugin's order
    const auto lv2 = format.getName() == "LV2";
    auto engineParameter = [&] (int i) -> juce::AudioProcessorParameter*
    {
        const auto& all = instance->getParameters();
        if (lv2)
        {
            for (auto* p : all)
                if (auto* hosted = dynamic_cast<juce::HostedAudioProcessorParameter*> (p))
                    if (hosted->getParameterID().endsWith (":p" + juce::String (i)))
                        return p;
            return nullptr;
        }
        return juce::isPositiveAndBelow (i, all.size()) ? all[i] : nullptr;
    };
    check (instance->getParameters().size() > 0, "parameters: " + juce::String (instance->getParameters().size()));

    double seconds = 0.0;
    const auto sound = render (*instance, entry->instrument, &seconds);
    report << "  " << blocks << " blocks of " << block << ": " << juce::String (100.0 * seconds / (blocks * block / rate), 2) << " % of real time\n";
    check (sound.peak() > 1.0e-3, "makes sound, peak " + juce::String (sound.peak(), 4));
    report << "  fingerprint defaults " << sound.fingerprint() << "\n";

    auto direct = entry->instrument ? directInstrument (*entry) : directEffect (entry->effect, makeEffectSlot (entry->effect).params);
    const auto nulled = sound.difference (direct);
    check (nulled < 1.0e-5, "null test at the defaults: peak difference " + juce::String (nulled, 8));

    // round 188b: the side-chain bus. Switched on and silent, nothing changes (at the defaults no effect listens to it)
    if (! entry->instrument)
    {
        const auto withSide = renderWithSide (*instance, 0.0f);
        if (withSide.l.empty())
            report << "  side-chain bus: this host can't switch it on\n";
        else
            check (withSide.difference (sound) < 1.0e-5, "side-chain bus on and silent: peak difference " + juce::String (withSide.difference (sound), 8));
        if (entry->effect == EffectKind::crestCompressor && ! withSide.l.empty())
        {
            // its external side chain on: a loud side signal compresses the main input
            const auto& names = effectInfo (entry->effect).params;
            for (int i = 0; i < (int) names.size(); ++i)
                if (auto* p = engineParameter (i); p != nullptr && juce::String::fromUTF8 (names[(std::size_t) i].name) == "External SC")
                    p->setValue (1.0f);
            const auto quiet = renderWithSide (*instance, 0.0f), loud = renderWithSide (*instance, 0.9f);
            const auto energy = [] (const Audio& a) { double e = 0.0; for (auto v : a.l) e += (double) v * v; return e; };
            check (energy (loud) < 0.7 * energy (quiet), "external side chain through the bus compresses: " + juce::String (energy (loud) / juce::jmax (1.0e-12, energy (quiet)), 3));
            for (int i = 0; i < (int) names.size(); ++i)
                if (auto* p = engineParameter (i); p != nullptr && juce::String::fromUTF8 (names[(std::size_t) i].name) == "External SC")
                    p->setValue (0.0f);
        }
    }

    auto& parameters = instance->getParameters();
    if (! entry->instrument)
    {
        // every named parameter moved through the host, against the same values on the engine run directly. Facet EQ's
        // defaults are flat (its output is its input), so this is the null test that says something.
        auto params = makeEffectSlot (entry->effect).params;
        const auto named = (int) effectInfo (entry->effect).params.size();
        int found = 0;
        for (int i = 0; i < named; ++i)
            if (auto* p = engineParameter (i))
            {
                const auto v = 0.5f + 0.45f * (float) std::sin ((double) i * 0.7);
                p->setValue (v);
                params[(std::size_t) i] = p->getValue();
                ++found;
            }
        check (found == juce::jmin (named, parameters.size()), "the host lists the engine's parameters: " + juce::String (found) + " of " + juce::String (named));
        const auto wet = render (*instance, false);
        report << "  fingerprint moved " << wet.fingerprint() << "\n";
        const auto d = wet.difference (direct = directEffect (entry->effect, params));
        check (d < 1.0e-5, "null test with " + juce::String (named) + " parameters moved by the host: peak difference " + juce::String (d, 8)
                               + (d < 1.0e-5 ? juce::String() : ", first at sample " + juce::String (wet.firstDifference (direct))));
        check (wet.difference (sound) > 1.0e-3, "those settings change the sound, difference " + juce::String (wet.difference (sound), 5));
    }
    else
    {
        // the engine's first continuous parameter after its first one (VST3 / CLAP: the host's parameter 1, as before). JUCE's
        // LV2 host lists them in an order of its own: there it is found by its id (round 190pq: its parameter 1 was Fourfold's
        // stepped "A On" switch, which a move of 0.3 leaves as it was)
        juce::AudioProcessorParameter* moved = nullptr;
        if (const auto* table = modelparams::tableOf (entry->synth); table != nullptr && table->params != nullptr)
            for (std::size_t k = 1; moved == nullptr && k < table->params->size(); ++k)
                if (const auto& e = (*table->params)[k]; ! (e.stepped && e.high > e.low && e.high - e.low <= 4096.0f)) // (the plugin's rule for a discrete parameter)
                    moved = lv2 ? engineParameter (e.index) : engineParameter ((int) k);
        check (moved != nullptr, "the host lists a continuous parameter of the engine");
        if (moved != nullptr)
        {
            const auto was = moved->getValue();
            moved->setValue (was < 0.5f ? was + 0.3f : was - 0.3f);
            report << "  moved '" << moved->getName (64) << "' " << was << " -> " << moved->getValue() << "\n";
            const auto changed = render (*instance, true);
            report << "  fingerprint moved " << changed.fingerprint() << "\n";
            check (changed.difference (sound) > 1.0e-3, "the moved parameter changes the sound, difference " + juce::String (changed.difference (sound), 5));
        }
    }

    // state: a new instance of what we just heard sounds the same
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    report << "  state: " << (int) state.getSize() << " bytes\n";
    auto second = make();
    check (second != nullptr, "second instance");
    if (second != nullptr)
    {
        second->setStateInformation (state.getData(), (int) state.getSize());
        const auto first = render (*instance, entry->instrument), restored = render (*second, entry->instrument);
        report << "  fingerprint restored " << restored.fingerprint() << "\n";
        const auto d = restored.difference (first);
        check (d < 1.0e-3, "state restores the sound: peak difference " + juce::String (d, 8)
                               + (d < 1.0e-3 ? juce::String() : ", first at sample " + juce::String (restored.firstDifference (first, 1.0e-3))));
    }
    stateLoadIsSilent (format, description, state);
    restoredLatency (format, description, *entry, state);
    liveLatency (format, description, *entry);

    // round 190pq: every parameter moved (as a host's randomizer does), the state loaded into a new instance saves back
    // byte for byte (clap-validator's state-reproducibility-binary failed on Fourfold and Wavecoil: values written back
    // through their range moved by a float step)
    if (auto third = make())
    {
        for (int i = 0; i < parameters.size(); ++i)
            parameters[i]->setValue (0.5f + 0.49f * (float) std::sin ((double) i * 1.37 + 0.3));
        juce::MemoryBlock saved, again;
        instance->getStateInformation (saved);
        third->setStateInformation (saved.getData(), (int) saved.getSize());
        third->getStateInformation (again);
        auto at = -1;
        for (size_t i = 0; at < 0 && i < juce::jmin (again.getSize(), saved.getSize()); ++i)
            if (again[i] != saved[i])
                at = (int) i;
        if (at < 0 && again.getSize() != saved.getSize())
            at = (int) juce::jmin (again.getSize(), saved.getSize());
        check (at < 0, "a loaded state saves back byte for byte with " + juce::String (parameters.size()) + " parameters moved"
                           + (at < 0 ? juce::String() : ": " + juce::String ((int) again.getSize()) + " vs " + juce::String ((int) saved.getSize())
                                                            + " bytes, first difference at byte " + juce::String (at)));
    }
    else
        check (false, "third instance");

    // hosted editor object (never put on the screen)
    if (auto* editor = instance->createEditorIfNeeded())
    {
        check (editor->getWidth() > 100, "hosted editor created, " + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()));
        delete editor;
    }
    else
        check (false, "hosted editor created");

    const auto oneMore = memoryMb();
    std::vector<std::unique_ptr<juce::AudioPluginInstance>> many;
    for (int i = 0; i < 8; ++i)
        many.push_back (make());
    report << "  8 more instances: +" << juce::String ((memoryMb() - oneMore) / 8.0, 1) << " MB each\n";
    many.clear();
    instance.reset();

    // round 191o: every instance is gone, so the plugin's own JUCE has shut down; opened again, its editor comes again
    if (auto again = make())
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (again->createEditorIfNeeded());
        check (editor != nullptr && editor->getWidth() > 100, "opened again after its last instance closed: editor " + juce::String (editor != nullptr ? editor->getWidth() : 0)
                                                                  + "x" + juce::String (editor != nullptr ? editor->getHeight() : 0));
    }
    else
        check (false, "opened again after its last instance closed " + error);

    if (picturePrefix.isNotEmpty())
        writeEditorPicture (*entry, picturePrefix);
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
        return 2;
    const juce::File plugin (juce::String::fromUTF8 (argv[1]));
    for (const auto& e : plugexport::catalog) // (the plugin's own editor; the CLAP file holds them all: its first two)
        if (plugin.getFileNameWithoutExtension() == e.name || (plugin.hasFileExtension ("clap") && std::distance (&*std::begin (plugexport::catalog), &e) < 2))
            reopenedEditorPaintsTheSame (e);
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String picturePrefix = argc > 3 ? juce::String::fromUTF8 (argv[3]) : juce::String();

    juce::VST3PluginFormat vst3;
    ClapPluginFormat clap;
    juce::AudioPluginFormat* chosen = &vst3;
    if (plugin.hasFileExtension ("clap"))
        chosen = &clap;
   #if JUCE_PLUGINHOST_LV2 && JUCE_LINUX
    juce::LV2PluginFormat lv2; // (round 190ov: a bundle folder; JUCE's LV2 host loads it with lilv)
    if (plugin.hasFileExtension ("lv2"))
        chosen = &lv2;
   #endif
    juce::AudioPluginFormat& format = *chosen;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, plugin.getFullPathName());
    report << "plugin " << plugin.getFileName() << ": " << found.size() << " found\n";
    check (found.size() > 0, "scan finds plugins");
    for (auto* d : found)
        testPlugin (format, *d, picturePrefix);
    if (plugin.hasFileExtension ("clap"))
        for (auto* d : found)
            if (const auto* entry = entryNamed (d->name))
                clapStateLoadIsSilent (plugin, *entry);

    report << "result=" << (failures == 0 ? "OK" : "FAIL (" + juce::String (failures) + ")") << "\n";
    juce::File (juce::String::fromUTF8 (argv[2])).replaceWithText (report);
    std::fputs (report.toRawUTF8(), stdout);
    return failures == 0 ? 0 : 1;
}
