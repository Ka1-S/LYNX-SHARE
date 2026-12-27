// LYNX's plugins as CLAP (round 180b): one module holds every entry of plugin/ExportCatalog.h. JUCE 8 has no CLAP client,
// so this is the small bridge from the CLAP ABI (third_party/clap, MIT) to a juce::AudioProcessor. 32-bit float audio.

#include <atomic>
#include "engine/SafeText.h"
#include <cstring>
#include <initializer_list>
#include <memory>
#include <vector>

#include <clap/clap.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/ExportProcessor.h"

#if JUCE_LINUX || JUCE_BSD
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // juce_Messaging_linux.cpp
#endif

namespace lynx::plugexport
{
namespace
{
// The host owns the message loop. Windows: JUCE's hidden window is pumped by it. Linux: a host timer dispatches JUCE's queue.
struct JuceRuntime
{
    juce::ScopedJuceInitialiser_GUI gui;
};

class ClapPlugin final : private juce::AudioProcessorListener
{
public:
    ClapPlugin (const clap_host_t* h, const Entry& e, const clap_plugin_descriptor_t* descriptor) : host (h), entry (e)
    {
        plugin.desc = descriptor;
        plugin.plugin_data = this;
        plugin.init = [] (const clap_plugin_t* p) { return self (p)->init(); };
        plugin.destroy = [] (const clap_plugin_t* p) { delete self (p); };
        plugin.activate = [] (const clap_plugin_t* p, double rate, std::uint32_t, std::uint32_t maxFrames) {
            auto* s = self (p);
            if (s->entry.instrument)
                s->processor->setPlayConfigDetails (0, 2, rate, (int) maxFrames);
            else
            {
                // main in / out and the side-chain bus, always stereo here (round 188b): an unconnected port plays silence
                auto layout = s->processor->getBusesLayout();
                for (auto& bus : layout.inputBuses)
                    bus = juce::AudioChannelSet::stereo();
                s->processor->setBusesLayout (layout);
                s->processor->setRateAndBufferSizeDetails (rate, (int) maxFrames);
            }
            s->side.setSize (2, (int) maxFrames);
            s->activating = true;
            s->processor->prepareToPlay (rate, (int) maxFrames);
            s->activating = false;
            s->active = true;
            s->midi.ensureSize (4096);
            // (the one place where a CLAP's latency may change, clap/ext/latency.h)
            if (const auto latency = s->processor->getLatencySamples(); latency != s->toldLatency)
            {
                s->toldLatency = latency;
                if (s->hostLatency != nullptr)
                    s->hostLatency->changed (s->host);
            }
            return true;
        };
        plugin.deactivate = [] (const clap_plugin_t* p) {
            self (p)->active = false;
            self (p)->processor->releaseResources();
        };
        plugin.start_processing = [] (const clap_plugin_t*) { return true; };
        plugin.stop_processing = [] (const clap_plugin_t*) {};
        plugin.reset = [] (const clap_plugin_t* p) { self (p)->processor->reset(); };
        plugin.process = [] (const clap_plugin_t* p, const clap_process_t* process) { return self (p)->process (*process); };
        plugin.get_extension = [] (const clap_plugin_t* p, const char* id) { return self (p)->extension (id); };
        plugin.on_main_thread = [] (const clap_plugin_t* p) {
            self (p)->callbackAsked = false;
            if (auto* l = self (p)->liveLatency)
                l->tellLatency(); // (audioProcessorChanged asks for the restart)
        };
    }

    ~ClapPlugin() override
    {
        destroyGui();
        if (processor != nullptr)
            processor->removeListener (this);
        processor.reset();
        if (timerId != CLAP_INVALID_ID && hostTimer != nullptr)
            hostTimer->unregister_timer (host, timerId);
        runtime.reset();
    }

    clap_plugin_t plugin {};

private:
    static ClapPlugin* self (const clap_plugin_t* p) { return static_cast<ClapPlugin*> (p->plugin_data); }

    bool init()
    {
        runtime = std::make_unique<JuceRuntime>();
        processor.reset (makeProcessor (entry));
        liveLatency = dynamic_cast<LiveLatency*> (processor.get());
        processor->addListener (this);
        parameters = processor->getParameters();
        pending = std::make_unique<std::atomic<bool>[]> ((std::size_t) parameters.size());
        hostParams = static_cast<const clap_host_params_t*> (host->get_extension (host, CLAP_EXT_PARAMS));
        hostLatency = static_cast<const clap_host_latency_t*> (host->get_extension (host, CLAP_EXT_LATENCY));
        hostState = static_cast<const clap_host_state_t*> (host->get_extension (host, CLAP_EXT_STATE));
        hostTimer = static_cast<const clap_host_timer_support_t*> (host->get_extension (host, CLAP_EXT_TIMER_SUPPORT));
       #if JUCE_LINUX || JUCE_BSD
        if (hostTimer != nullptr && hostTimer->register_timer != nullptr)
            hostTimer->register_timer (host, 16, &timerId);
        timersRun = timerId != CLAP_INVALID_ID;
       #endif
        return true;
    }

    // ---- processor -> host
    void audioProcessorParameterChanged (juce::AudioProcessor*, int index, float) override
    {
        if (loadingState)
            return;
        if (index >= 0 && index < parameters.size())
            pending[(std::size_t) index].store (true, std::memory_order_release);
        if (hostParams != nullptr && hostParams->request_flush != nullptr)
            hostParams->request_flush (host); // (any thread)
        if (hostState != nullptr && juce::MessageManager::existsAndIsCurrentThread())
            hostState->mark_dirty (host);
    }

    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        // round 191o: an active plugin may not change its latency: the host is asked for a restart (any thread may), and the
        // next activate says so. Inactive or being activated: activate reads it.
        if (details.latencyChanged && active && ! activating && processor->getLatencySamples() != toldLatency)
            host->request_restart (host);
    }

    void sendPending (const clap_output_events_t* out)
    {
        if (out == nullptr)
            return;
        for (int i = 0; i < parameters.size(); ++i)
            if (pending[(std::size_t) i].exchange (false, std::memory_order_acq_rel))
            {
                clap_event_param_value_t e {};
                e.header.size = sizeof (e);
                e.header.type = CLAP_EVENT_PARAM_VALUE;
                e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
                e.param_id = (clap_id) i;
                e.note_id = -1;
                e.port_index = -1;
                e.channel = -1;
                e.key = -1;
                e.value = parameters[i]->getValue();
                out->try_push (out, &e.header);
            }
    }

    void takeEvent (const clap_event_header_t& header)
    {
        if (header.space_id != CLAP_CORE_EVENT_SPACE_ID)
            return;
        const auto at = (int) header.time;
        switch (header.type)
        {
            case CLAP_EVENT_PARAM_VALUE:
            {
                const auto& e = reinterpret_cast<const clap_event_param_value_t&> (header);
                if ((int) e.param_id < parameters.size())
                    parameters[(int) e.param_id]->setValue ((float) juce::jlimit (0.0, 1.0, e.value));
                break;
            }
            case CLAP_EVENT_NOTE_ON:
            {
                const auto& e = reinterpret_cast<const clap_event_note_t&> (header);
                midi.addEvent (juce::MidiMessage::noteOn (juce::jlimit (1, 16, e.channel + 1), e.key, (float) e.velocity), at);
                break;
            }
            case CLAP_EVENT_NOTE_OFF:
            case CLAP_EVENT_NOTE_CHOKE:
            {
                const auto& e = reinterpret_cast<const clap_event_note_t&> (header);
                midi.addEvent (juce::MidiMessage::noteOff (juce::jlimit (1, 16, e.channel + 1), e.key, (float) e.velocity), at);
                break;
            }
            case CLAP_EVENT_MIDI:
            {
                const auto& e = reinterpret_cast<const clap_event_midi_t&> (header);
                midi.addEvent (e.data, 3, at);
                break;
            }
            default:
                break;
        }
    }

    clap_process_status process (const clap_process_t& p)
    {
        const auto frames = (int) p.frames_count;
        if (p.audio_outputs_count == 0 || p.audio_outputs[0].data32 == nullptr || p.audio_outputs[0].channel_count < 2)
            return CLAP_PROCESS_ERROR;

        midi.clear();
        if (p.in_events != nullptr)
            for (std::uint32_t i = 0, n = p.in_events->size (p.in_events); i < n; ++i)
                if (const auto* header = p.in_events->get (p.in_events, i))
                    takeEvent (*header);
        sendPending (p.out_events);

        auto* const* outs = p.audio_outputs[0].data32;
        if (! entry.instrument && p.audio_inputs_count > 0 && p.audio_inputs[0].data32 != nullptr)
            for (std::uint32_t c = 0; c < 2; ++c)
            {
                const auto* in = p.audio_inputs[0].data32[juce::jmin (c, p.audio_inputs[0].channel_count - 1)];
                if (in != outs[c])
                    std::memcpy (outs[c], in, sizeof (float) * (std::size_t) frames);
            }
        else
            for (std::uint32_t c = 0; c < 2; ++c)
                std::memset (outs[c], 0, sizeof (float) * (std::size_t) frames);

        position.transport = p.transport;
        processor->setPlayHead (&position);
        if (! entry.instrument && processor->getTotalNumInputChannels() > 2 && frames <= side.getNumSamples())
        {
            // the side-chain port (round 188b): a copy, the host's input buffers stay untouched
            const auto has = p.audio_inputs_count > 1 && p.audio_inputs[1].data32 != nullptr && p.audio_inputs[1].channel_count > 0;
            for (int c = 0; c < 2; ++c)
            {
                if (has)
                    std::memcpy (side.getWritePointer (c), p.audio_inputs[1].data32[juce::jmin ((std::uint32_t) c, p.audio_inputs[1].channel_count - 1)],
                                 sizeof (float) * (std::size_t) frames);
                else
                    side.clear (c, 0, frames);
            }
            float* channels[] { outs[0], outs[1], side.getWritePointer (0), side.getWritePointer (1) };
            juce::AudioBuffer<float> buffer (channels, 4, frames);
            processor->processBlock (buffer, midi);
        }
        else
        {
            juce::AudioBuffer<float> buffer (outs, 2, frames);
            processor->processBlock (buffer, midi);
        }
        // round 192a: the latency moved with a setting. The processor's own timer sees it; in a Linux host without timer
        // support nothing runs that, so the main thread is asked for (any thread may), once at a time
        if (! timersRun && liveLatency != nullptr && liveLatency->latencyMoved() && ! callbackAsked.exchange (true))
            host->request_callback (host);
        return entry.instrument ? CLAP_PROCESS_CONTINUE : CLAP_PROCESS_CONTINUE_IF_NOT_QUIET;
    }

    struct PlayHead final : juce::AudioPlayHead
    {
        const clap_event_transport_t* transport = nullptr;

        juce::Optional<PositionInfo> getPosition() const override
        {
            if (transport == nullptr)
                return {};
            PositionInfo info;
            if ((transport->flags & CLAP_TRANSPORT_HAS_TEMPO) != 0)
                info.setBpm (transport->tempo);
            if ((transport->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE) != 0)
                info.setPpqPosition ((double) transport->song_pos_beats / (double) CLAP_BEATTIME_FACTOR);
            info.setIsPlaying ((transport->flags & CLAP_TRANSPORT_IS_PLAYING) != 0);
            return info;
        }
    };

    // ---- extensions
    const void* extension (const char* id)
    {
        static const clap_plugin_audio_ports_t audioPorts {
            // an effect: Input (main) and Sidechain (round 188b) in, Output out; an instrument: Output only
            [] (const clap_plugin_t* p, bool isInput) -> std::uint32_t { return ! isInput ? 1u : self (p)->entry.instrument ? 0u : 2u; },
            [] (const clap_plugin_t* p, std::uint32_t index, bool isInput, clap_audio_port_info_t* info) {
                if (index >= (! isInput ? 1u : self (p)->entry.instrument ? 0u : 2u))
                    return false;
                std::memset (info, 0, sizeof (*info));
                const auto sidechain = isInput && index == 1;
                info->id = sidechain ? 2 : isInput ? 0 : 1;
                std::strncpy (info->name, sidechain ? "Sidechain" : isInput ? "Input" : "Output", sizeof (info->name) - 1);
                info->flags = sidechain ? 0u : CLAP_AUDIO_PORT_IS_MAIN;
                info->channel_count = 2;
                info->port_type = CLAP_PORT_STEREO;
                info->in_place_pair = CLAP_INVALID_ID;
                return true;
            }
        };
        static const clap_plugin_note_ports_t notePorts {
            [] (const clap_plugin_t* p, bool isInput) -> std::uint32_t { return isInput && self (p)->entry.instrument ? 1u : 0u; },
            [] (const clap_plugin_t* p, std::uint32_t index, bool isInput, clap_note_port_info_t* info) {
                if (index != 0 || ! isInput || ! self (p)->entry.instrument)
                    return false;
                std::memset (info, 0, sizeof (*info));
                info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
                info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
                std::strncpy (info->name, "Notes", sizeof (info->name) - 1);
                return true;
            }
        };
        static const clap_plugin_params_t paramsExt {
            [] (const clap_plugin_t* p) -> std::uint32_t { return (std::uint32_t) self (p)->parameters.size(); },
            [] (const clap_plugin_t* p, std::uint32_t index, clap_param_info_t* info) {
                auto* s = self (p);
                if ((int) index >= s->parameters.size())
                    return false;
                const auto* param = s->parameters[(int) index];
                std::memset (info, 0, sizeof (*info));
                info->id = index;
                info->flags = CLAP_PARAM_IS_AUTOMATABLE;
                param->getName ((int) sizeof (info->name) - 1).copyToUTF8 (info->name, sizeof (info->name));
                info->min_value = 0.0;
                info->max_value = 1.0;
                info->default_value = param->getDefaultValue();
                return true;
            },
            [] (const clap_plugin_t* p, clap_id id, double* value) {
                auto* s = self (p);
                if ((int) id >= s->parameters.size())
                    return false;
                *value = s->parameters[(int) id]->getValue();
                return true;
            },
            [] (const clap_plugin_t* p, clap_id id, double value, char* out, std::uint32_t size) {
                auto* s = self (p);
                if ((int) id >= s->parameters.size())
                    return false;
                s->parameters[(int) id]->getText ((float) value, (int) size - 1).copyToUTF8 (out, size);
                return true;
            },
            [] (const clap_plugin_t* p, clap_id id, const char* text, double* value) {
                auto* s = self (p);
                if ((int) id >= s->parameters.size())
                    return false;
                *value = s->parameters[(int) id]->getValueForText (lynx::utf8text::toJuce (text));
                return true;
            },
            [] (const clap_plugin_t* p, const clap_input_events_t* in, const clap_output_events_t* out) {
                auto* s = self (p);
                if (in != nullptr)
                    for (std::uint32_t i = 0, n = in->size (in); i < n; ++i)
                        if (const auto* header = in->get (in, i); header != nullptr && header->type == CLAP_EVENT_PARAM_VALUE)
                            s->takeEvent (*header);
                s->sendPending (out);
            }
        };
        static const clap_plugin_latency_t latency {
            [] (const clap_plugin_t* p) -> std::uint32_t { return (std::uint32_t) self (p)->processor->getLatencySamples(); }
        };
        static const clap_plugin_state_t state {
            [] (const clap_plugin_t* p, const clap_ostream_t* stream) {
                juce::MemoryBlock block;
                self (p)->processor->getStateInformation (block);
                auto* data = static_cast<const char*> (block.getData());
                for (std::size_t done = 0; done < block.getSize();)
                {
                    const auto n = stream->write (stream, data + done, block.getSize() - done);
                    if (n <= 0)
                        return false;
                    done += (std::size_t) n;
                }
                return true;
            },
            [] (const clap_plugin_t* p, const clap_istream_t* stream) {
                juce::MemoryOutputStream all;
                char chunk[4096];
                for (;;)
                {
                    const auto n = stream->read (stream, chunk, sizeof (chunk));
                    if (n < 0)
                        return false;
                    if (n == 0)
                        break;
                    all.write (chunk, (std::size_t) n);
                }
                auto* s = self (p);
                // (a loaded state is not an edit: no parameter events and no "project modified" for the host, which
                // reads the new values through the rescan below; FL Studio asked to save a project it had only opened)
                s->loadingState = true;
                const auto loaded = loadState (*s->processor, all.getData(), (int) all.getDataSize());
                s->loadingState = false;
                if (! loaded)
                    return false;
                if (s->hostParams != nullptr) // (CLAP: the values changed, the host must read them again)
                    s->hostParams->rescan (s->host, CLAP_PARAM_RESCAN_VALUES);
                return true;
            }
        };
        static const clap_plugin_gui_t gui {
            [] (const clap_plugin_t*, const char* api, bool floating) { return ! floating && std::strcmp (api, nativeApi()) == 0; },
            [] (const clap_plugin_t*, const char** api, bool* floating) { *api = nativeApi(); *floating = false; return true; },
            [] (const clap_plugin_t* p, const char* api, bool floating) {
                if (floating || std::strcmp (api, nativeApi()) != 0)
                    return false;
                self (p)->editor.reset (self (p)->processor->createEditorIfNeeded());
                return self (p)->editor != nullptr;
            },
            [] (const clap_plugin_t* p) { self (p)->destroyGui(); },
            [] (const clap_plugin_t*, double) { return false; },
            [] (const clap_plugin_t* p, std::uint32_t* w, std::uint32_t* h) {
                auto* s = self (p);
                if (s->editor == nullptr)
                    return false;
                *w = (std::uint32_t) s->editor->getWidth();
                *h = (std::uint32_t) s->editor->getHeight();
                return true;
            },
            [] (const clap_plugin_t*) { return false; },
            [] (const clap_plugin_t*, clap_gui_resize_hints_t*) { return false; },
            [] (const clap_plugin_t*, std::uint32_t*, std::uint32_t*) { return true; },
            [] (const clap_plugin_t* p, std::uint32_t w, std::uint32_t h) {
                auto* s = self (p);
                if (s->editor != nullptr)
                    s->editor->setSize ((int) w, (int) h);
                return s->editor != nullptr;
            },
            [] (const clap_plugin_t* p, const clap_window_t* window) {
                auto* s = self (p);
                if (s->editor == nullptr)
                    return false;
                s->editor->setOpaque (true);
               #if JUCE_WINDOWS
                s->editor->addToDesktop (0, window->win32);
               #elif JUCE_MAC
                s->editor->addToDesktop (0, window->cocoa); // (the host's NSView)
               #else
                s->editor->addToDesktop (0, reinterpret_cast<void*> (window->x11));
               #endif
                s->editor->setVisible (true);
                return true;
            },
            [] (const clap_plugin_t*, const clap_window_t*) { return false; },
            [] (const clap_plugin_t*, const char*) {},
            [] (const clap_plugin_t* p) { if (auto* e = self (p)->editor.get()) e->setVisible (true); return true; },
            [] (const clap_plugin_t* p) { if (auto* e = self (p)->editor.get()) e->setVisible (false); return true; }
        };
        static const clap_plugin_timer_support_t timer {
            [] (const clap_plugin_t*, clap_id) {
               #if JUCE_LINUX || JUCE_BSD
                for (int i = 0; i < 16 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++i) {}
               #endif
            }
        };

        if (std::strcmp (id, CLAP_EXT_AUDIO_PORTS) == 0) return &audioPorts;
        if (std::strcmp (id, CLAP_EXT_NOTE_PORTS) == 0) return &notePorts;
        if (std::strcmp (id, CLAP_EXT_PARAMS) == 0) return &paramsExt;
        if (std::strcmp (id, CLAP_EXT_LATENCY) == 0) return &latency;
        if (std::strcmp (id, CLAP_EXT_STATE) == 0) return &state;
        if (std::strcmp (id, CLAP_EXT_GUI) == 0) return &gui;
        if (std::strcmp (id, CLAP_EXT_TIMER_SUPPORT) == 0) return &timer;
        return nullptr;
    }

    static const char* nativeApi()
    {
       #if JUCE_WINDOWS
        return CLAP_WINDOW_API_WIN32;
       #elif JUCE_MAC
        return CLAP_WINDOW_API_COCOA;
       #else
        return CLAP_WINDOW_API_X11;
       #endif
    }

    void destroyGui()
    {
        if (editor != nullptr)
        {
            processor->editorBeingDeleted (editor.get());
            editor.reset();
        }
    }

    const clap_host_t* host;
    const Entry& entry;
    std::unique_ptr<JuceRuntime> runtime;
    std::unique_ptr<juce::AudioProcessor> processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::Array<juce::AudioProcessorParameter*> parameters;
    std::unique_ptr<std::atomic<bool>[]> pending;
    const clap_host_params_t* hostParams = nullptr;
    const clap_host_latency_t* hostLatency = nullptr;
    const clap_host_state_t* hostState = nullptr;
    std::atomic<bool> active { false }, activating { false };
    LiveLatency* liveLatency = nullptr;   // (the processor's own side, round 192a)
    std::atomic<bool> callbackAsked { false };
    bool timersRun = true;
    std::atomic<int> toldLatency { 0 }; // (what the host last read or was told)
    bool loadingState = false; // (main thread: state load in progress)
    const clap_host_timer_support_t* hostTimer = nullptr;
    clap_id timerId = CLAP_INVALID_ID;
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> side; // the side-chain port's copy (activate sizes it)
    PlayHead position;
};

// What a host files the plugin under (clap/plugin-features.h): the main kind, then what it does, then "stereo"
const char* const* featuresOf (const Entry& e)
{
    using F = std::initializer_list<const char*>;
    static std::vector<std::vector<const char*>> lists; // (built once, in catalog order, by descriptorOf)
    const auto make = [] (F what) {
        std::vector<const char*> list { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT };
        list.insert (list.end(), what);
        list.push_back (CLAP_PLUGIN_FEATURE_STEREO);
        list.push_back (nullptr);
        return list;
    };
    std::vector<const char*> list;
    if (e.instrument)
        list = { CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, nullptr };
    else
        switch (e.effect)
        {
            case EffectKind::facetEq: list = make ({ CLAP_PLUGIN_FEATURE_EQUALIZER }); break;
            case EffectKind::aether: list = make ({ CLAP_PLUGIN_FEATURE_EQUALIZER, CLAP_PLUGIN_FEATURE_DISTORTION }); break;
            case EffectKind::apexLimiter: list = make ({ CLAP_PLUGIN_FEATURE_LIMITER, CLAP_PLUGIN_FEATURE_MASTERING }); break;
            case EffectKind::crestCompressor:
            case EffectKind::prismMultiband:
            case EffectKind::glowLeveler: list = make ({ CLAP_PLUGIN_FEATURE_COMPRESSOR }); break;
            case EffectKind::sentryGate: list = make ({ CLAP_PLUGIN_FEATURE_GATE, CLAP_PLUGIN_FEATURE_EXPANDER }); break;
            case EffectKind::hushDeEsser: list = make ({ CLAP_PLUGIN_FEATURE_DEESSER }); break;
            case EffectKind::ridgeStrip:
            case EffectKind::kilnChannel:
            case EffectKind::fretChannel:
            case EffectKind::shellChannel: list = make ({ CLAP_PLUGIN_FEATURE_MIXING, CLAP_PLUGIN_FEATURE_EQUALIZER, CLAP_PLUGIN_FEATURE_COMPRESSOR }); break;
            case EffectKind::ember: list = make ({ CLAP_PLUGIN_FEATURE_DISTORTION }); break;
            case EffectKind::epochVerb:
            case EffectKind::atrium:
            case EffectKind::foilPlate:
            case EffectKind::nebula:
            case EffectKind::halo: list = make ({ CLAP_PLUGIN_FEATURE_REVERB }); break;
            case EffectKind::horizon: list = make ({ CLAP_PLUGIN_FEATURE_REVERB, CLAP_PLUGIN_FEATURE_DELAY }); break;
            case EffectKind::echoform:
            case EffectKind::spiralEcho: list = make ({ CLAP_PLUGIN_FEATURE_DELAY }); break;
            case EffectKind::latticeMod: list = make ({ CLAP_PLUGIN_FEATURE_DELAY, CLAP_PLUGIN_FEATURE_CHORUS }); break;
            case EffectKind::orbit: list = make ({ CLAP_PLUGIN_FEATURE_CHORUS, CLAP_PLUGIN_FEATURE_FLANGER }); break;
            case EffectKind::lynxTune: list = make ({ CLAP_PLUGIN_FEATURE_PITCH_CORRECTION }); break;
            case EffectKind::voiceShift: list = make ({ CLAP_PLUGIN_FEATURE_PITCH_SHIFTER }); break;
            case EffectKind::geminiDoubler: list = make ({ CLAP_PLUGIN_FEATURE_CHORUS }); break; // (a doubler: no own feature)
            case EffectKind::quellDenoiser: list = make ({ CLAP_PLUGIN_FEATURE_RESTORATION }); break;
            // round 190ov
            case EffectKind::strikeShaper: list = make ({ CLAP_PLUGIN_FEATURE_TRANSIENT_SHAPER }); break;
            case EffectKind::anvilBus: list = make ({ CLAP_PLUGIN_FEATURE_DISTORTION, CLAP_PLUGIN_FEATURE_COMPRESSOR, CLAP_PLUGIN_FEATURE_MIXING }); break;
            case EffectKind::corrode: list = make ({ CLAP_PLUGIN_FEATURE_DISTORTION, CLAP_PLUGIN_FEATURE_DELAY }); break;
            case EffectKind::soundboard: list = make ({ CLAP_PLUGIN_FEATURE_FILTER }); break;
            case EffectKind::platter: list = make ({ CLAP_PLUGIN_FEATURE_DISTORTION }); break;
            case EffectKind::timeprism: list = make ({ CLAP_PLUGIN_FEATURE_DELAY, CLAP_PLUGIN_FEATURE_GLITCH }); break;
            case EffectKind::harmonia: list = make ({ CLAP_PLUGIN_FEATURE_FILTER }); break;
            case EffectKind::diptych: list = make ({ CLAP_PLUGIN_FEATURE_CHORUS }); break; // round 190vk
            default: list = make ({}); break;
        }
    lists.push_back (std::move (list));
    return lists.back().data();
}

const clap_plugin_descriptor_t* descriptorOf (std::size_t index)
{
    static const auto all = [] {
        std::vector<clap_plugin_descriptor_t> list;
        for (const auto& e : catalog)
        {
            clap_plugin_descriptor_t d {};
            d.clap_version = CLAP_VERSION_INIT;
            d.id = e.clapId;
            d.name = e.name;
            d.vendor = "Ka1-S";
            d.url = "https://lynx-share.com";
            d.manual_url = "";
            d.support_url = "";
            d.version = LYNX_EXPORT_VERSION;
            d.description = "LYNX SHARE plugin";
            d.features = featuresOf (e);
            list.push_back (d);
        }
        return list;
    }();
    return &all[index];
}

const clap_plugin_factory_t factory {
    [] (const clap_plugin_factory_t*) -> std::uint32_t { return (std::uint32_t) catalog.size(); },
    [] (const clap_plugin_factory_t*, std::uint32_t index) -> const clap_plugin_descriptor_t* {
        return index < catalog.size() ? descriptorOf (index) : nullptr;
    },
    [] (const clap_plugin_factory_t*, const clap_host_t* host, const char* id) -> const clap_plugin_t* {
        for (std::size_t i = 0; i < catalog.size(); ++i)
            if (std::strcmp (id, catalog[i].clapId) == 0)
            {
                return &(new ClapPlugin (host, catalog[i], descriptorOf (i)))->plugin;
            }
        return nullptr;
    }
};
} // namespace
} // namespace lynx::plugexport

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry {
    CLAP_VERSION_INIT,
    [] (const char*) { return true; },
    [] {},
    [] (const char* id) -> const void* {
        return std::strcmp (id, CLAP_PLUGIN_FACTORY_ID) == 0 ? &lynx::plugexport::factory : nullptr;
    }
};
