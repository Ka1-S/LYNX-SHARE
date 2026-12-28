#include "core/Crossfader.h"
#include "core/RackRenderer.h"
#include "core/DeltaListen.h"
#include "core/SampleFiles.h" // (round 190yw: samplePlayKey)
#include "core/ClipFollow.h"
#include "core/ClipOps.h" // (round 190yj: seamlessContinuation)
#include "core/FlCurve.h" // (round 190tk: flat automation segments)
#include "core/SongWrap.h" // (round 190us: the plugins' transport in an empty song)
#include "core/NativeData.h"
#include "core/NativeKeys.h"
#include "core/Vocodex.h"
#include "core/SytrusEngine.h"
#include "core/Harmor.h"
#include "core/TrackStates.h"
#include "core/NoteChance.h"
#include "core/LynxVerbs.h"
#include "core/PolyEdit.h"
#include "core/StretchDefer.h" // round 190un
#include "core/Dropouts.h"
#include "core/HostTimelineScope.h"
#include "core/Rack.h"
#include "core/SessionMixer.h"
#include "core/MixerOps.h"
#include "core/FlSettings.h"

#include "core/FpcInstrument.h"
#include "core/FruitySlicer.h"
#include "core/SlicexInstrument.h"
#include "core/TempoMap.h"
#include "core/ModelParams.h"
#include "core/SynthParams.h"
#include "core/FlmDwSampler.h"
#include "core/FlmSlicer.h"
#include "core/SamplePrecompute.h"
#include "core/SharedRender.h"
#include "core/ThreeOsc.h" // round 190fe
#include "core/VelocityFx.h" // round 191k-7
#include "core/TimeStretch.h"
#include "core/MetronomeVoice.h"

#include "core/ChannelLoops.h"
#include "core/PatternBlocks.h"

#include "core/ControlSurface.h"
#include "core/VoltageController.h"
#include "core/FlSynths.h"
#include "core/HardwareInsert.h"
#include "core/Layer.h"
#include "core/RackOps.h"
#include "core/HostSlide.h"
#include "core/Vfx.h"
#include "core/FacetEq.h"
#include "core/GoalKnobs.h"
#include "core/MidiControls.h"
#include "core/MidiOut.h"
#include "core/Patcher.h"
#include "core/LatencyTransport.h"
#include "core/Surround.h"

#include <optional>
#include "core/LoadTrace.h"
#include "core/DynamicsSuite.h"
#include "core/MixSuite.h"
#include "core/VoiceTools.h"

#include "core/WorkerPool.h"
#include "core/Denormals.h"
#include "core/FlKeys.h"
#include "core/FlVoiceProcessor.h"
#include "core/DirectWave.h"
#include "core/SoundFont.h"
#include "core/NewtoneFx.h"
#include "core/EdisonFx.h"
#include "core/Dvs.h"
#include "core/Scratcher.h"

#include <algorithm>
#include <bit>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <tuple>
#include <mutex>
#include <thread>

namespace lynx
{
// round 190zj (D7): RackRenderer::transportSerial's source, shared by every renderer (render-ahead hands instruments over)
std::atomic<std::uint64_t> RackRenderer::nextTransportSerial { 0 };
namespace tempofollow
{
namespace
{
std::atomic<bool> on { true };
}
bool enabled() noexcept { return on.load (std::memory_order_relaxed); }
void setEnabled (bool yes) noexcept { on.store (yes, std::memory_order_relaxed); }
} // namespace tempofollow

namespace
{
// a hosted plugin is created again when its processing options change (fixed blocks, own process) or the options it
// gets at creation (HostedOptions: the wrapper's MIDI and reset options, which did nothing until a reload otherwise)
bool samePluginProcessing (const PluginRef& a, const PluginRef& b) noexcept
{
    return a.fixedBuffers == b.fixedBuffers && a.separateProcess == b.separateProcess && a.maxSizeBuffers == b.maxSizeBuffers
           && a.hostMaxBuffer == b.hostMaxBuffer && a.bitSize == b.bitSize && a.releaseVelocity == b.releaseVelocity
           && a.sendBendRange == b.sendBendRange && a.bendRange == b.bendRange && a.modXAftertouch == b.modXAftertouch
           && a.allNotesOffOnStop == b.allNotesOffOnStop && a.resetOnFlush == b.resetOnFlush && a.sendLoopPosition == b.sendLoopPosition
           && a.mpe == b.mpe && a.dpiAware == b.dpiAware; // (FL: "DPI aware (requires reloading the plugin)", round 190oh)
}

// A hosted plugin's settings live in its running instance: the song only holds what was saved, and the instance is
// given that once, when it is created. So the running instance stays with its own channel / slot whatever the song
// says (an edit, an undo back to an older save: the instance tag is the same), but a channel / slot that merely sits
// where another one was (a channel replaced) keeps the plugin running there only when it was saved with the same settings.
// Another project (AudioEngine::setSong) never comes here with an old instance: it starts its own (round 192a; rounds 190az
// to 191o it kept one that was saved with the same settings, with the knobs moved since).
template <typename T>
bool sameHostedPlugin (const T& before, const T& now) noexcept
{
    return before.instance.id == now.instance.id || before.plugin.state == now.plugin.state;
}

// Silent instrument: plugin channel that could not be loaded.
class SilentInstrument final : public Instrument
{
public:
    void prepare (double) noexcept override {}
    void noteOn (int, float) noexcept override {}
    void noteOff (int) noexcept override {}
    void allNotesOff() noexcept override {}
    void render (float*, float*, int, float, float) noexcept override {}
    std::uint8_t transportNeeds() const noexcept override { return transportNone; } // (round 190zj: reads no transport call)
};

// FL Keys: the data FL builds from a wavetable's files, shared by every channel that plays the same wavetable
// (Grand Piano holds 40 MB of 16-bit samples)
std::shared_ptr<const flkeys::Wavetable> flKeysWavetable (const ChannelDef& channel, const RackState::SampleProvider& samples)
{
    // round 190sn: LYNX's own wavetable (core/NativeKeys.h), by the name the state holds; one per process
    if (nativedata::isOwn (channel.samplePath))
    {
        const auto st = flkeys::parseState (channel.pluginState);
        if (! st || ! nativekeys::hasOwn (st->wavetable))
            return nullptr;
        static std::mutex ownLock;
        static std::map<std::string, std::shared_ptr<const flkeys::Wavetable>> own;
        std::lock_guard<std::mutex> guard (ownLock);
        auto& w = own[st->wavetable];
        if (w == nullptr)
        {
            flkeys::FlKeysTable table;
            std::vector<flkeys::FileSamples> files;
            if (nativekeys::build (st->wavetable, table, files))
                w = flkeys::buildWavetable (table, files);
        }
        return w;
    }
    const auto table = flkeys::FlKeysTable::decode (channel.modelParams);
    if (! table || ! samples || table->files.size() != channel.zones.size())
        return nullptr;
    std::string key;
    for (const auto& z : channel.zones)
        key += z.path + '\n';
    for (auto v : channel.modelParams)
        key += std::to_string (v) + ' ';
    static std::mutex lock;
    static std::map<std::string, std::weak_ptr<const flkeys::Wavetable>> cache;
    {
        std::lock_guard<std::mutex> guard (lock);
        if (auto found = cache[key].lock())
            return found;
    }
    std::vector<flkeys::FileSamples> files;
    for (std::size_t i = 0; i < channel.zones.size(); ++i)
    {
        const auto sample = samples (channel.zones[i].path);
        if (sample == nullptr || sample->frames() == 0)
            return nullptr;
        files.push_back (flkeys::toFileSamples (*sample, table->files[i].scale));
    }
    auto built = flkeys::buildWavetable (*table, files);
    std::lock_guard<std::mutex> guard (lock);
    cache[key] = built;
    return built;
}

// Effect that does nothing: missing plugin slot.
class BypassEffect final : public Effect
{
public:
    void prepare (double) noexcept override {}
    void reset() noexcept override {}
    void process (float*, float*, int, const EffectParams&, double) noexcept override {}
};
} // namespace

LiveLevels::LiveLevels (const Song& song)
    : mixerVolume (song.mixer.size()), mixerPan (song.mixer.size()), mixerStereo (song.mixer.size()),
      channelVolume (song.channels.size()), channelPan (song.channels.size()), vcaLevel (song.vcas.size())
{
    store (song);
}

bool LiveLevels::matches (const Song& song) const noexcept
{
    return mixerVolume.size() == song.mixer.size() && channelVolume.size() == song.channels.size() && vcaLevel.size() == song.vcas.size();
}

void LiveLevels::store (const Song& song) noexcept
{
    if (! matches (song))
        return;
    for (std::size_t t = 0; t < song.mixer.size(); ++t)
    {
        mixerVolume[t].store (song.mixer[t].volume, std::memory_order_relaxed);
        mixerPan[t].store (song.mixer[t].pan, std::memory_order_relaxed);
        mixerStereo[t].store (song.mixer[t].stereo, std::memory_order_relaxed);
    }
    for (std::size_t c = 0; c < song.channels.size(); ++c)
    {
        channelVolume[c].store (song.channels[c].volume, std::memory_order_relaxed);
        channelPan[c].store (song.channels[c].pan, std::memory_order_relaxed);
    }
    for (std::size_t v = 0; v < song.vcas.size(); ++v)
        vcaLevel[v].store (song.vcas[v].level, std::memory_order_relaxed);
    crossfader.store (song.crossfader, std::memory_order_relaxed);
}

std::unique_ptr<const RackState> RackState::build (Song song,
                                                   const RackState* previous,
                                                   double sampleRate,
                                                   const SampleProvider& samples)
{
    Factories factories;
    factories.samples = samples;
    return build (std::move (song), previous, sampleRate, factories);
}

namespace
{
// The sample a sampler-like channel plays (buildInstrument; round 190un: also the live engine's deferred stretch renders,
// off the message thread): the file, its polyphonic edits, its precomputed effects, its stretch to `bpm`
std::shared_ptr<const SampleData> playedSampleOf (const ChannelDef& channel, double bpm, const RackState::Factories& factories,
                                                 std::vector<std::shared_ptr<const SampleData>>* keep = nullptr)
{
    const auto& samples = factories.samples;
    const auto kind = channel.instrument;
    std::shared_ptr<const SampleData> sample;
    // round 190yw (G-audioDecode:6.0): the name the sample is loaded and cached by — the file, or its gapless MP3 decode
    // (ChannelDef::mp3Gapless, core/SampleFiles.h samplePlayKey); the file itself for every channel without the flag
    // (no copy of the path for a channel without the flag: this runs for every sample channel the Channel rack draws)
    std::string gaplessKey;
    const std::string& samplePath = channel.mp3Gapless ? (gaplessKey = samplePlayKey (channel.samplePath, true)) : channel.samplePath;

    if ((kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip || kind == InstrumentKind::granulizer
         || kind == InstrumentKind::wavetraveller || kind == InstrumentKind::fruityslicer) && samples
        && ! samplePath.empty())
        sample = samples (samplePath);
    // round 192b: a deferred stretch keeps its source too. The library holds samples weakly: without this the file was
    // gone when the message thread built the channel from the finished stretch, and was opened and read there again
    if (keep != nullptr && sample != nullptr)
        keep->push_back (sample);

    // round 190lk (core/PolyEdit.h): an audio clip whose notes were edited in the polyphonic editor plays the edited
    // render of its sample (made once per edit state, cached; a channel without edits takes none of this)
    const auto polyKey = kind == InstrumentKind::audioClip && sample != nullptr ? polyedit::stateKey (channel.polyEdit) : std::string();
    if (! polyKey.empty())
        sample = polyedit::renderedFor (samplePath, sample, channel.polyEdit);

    // FL's Sampler › Precomputed effects (REA_rodada167h §2): the played region, processed once
    // Audio clips too (round 167k, FL render r167k/fl/clip/p_*: an audio clip channel's Normalize, Reverse polarity,
    // Fade in / out play in FL); a clip plays the whole file, so the region stays whole there
    const auto clip = kind == InstrumentKind::audioClip;
    auto spanSettings = channel.sampler;
    if (clip)
        spanSettings.regionStart = 0.0f, spanSettings.regionEnd = 1.0f;
    const auto precomputes = sample != nullptr
                             && ((kind == InstrumentKind::sampler && precompute::needed (channel.sampler))
                                 || (clip && channel.sampler.precompute.any()));
    auto precomputed = false;

    // pitch-preserving stretch: the sample comes already stretched to the current tempo
    if (sample != nullptr && kind != InstrumentKind::granulizer && kind != InstrumentKind::wavetraveller
        && kind != InstrumentKind::fruityslicer && channel.sampler.keepPitch && channel.sampler.stretchBeats > 0.0f
        && (factories.stretchedSamples || factories.stretchedSpans)
        && sample->frames() > 0)
    {
        const auto target = channel.sampler.stretchBeats * 60.0 / std::max (1.0, bpm);
        if (precomputes && channel.sampler.warp.empty())
        {
            // FL stretches what plays: the region after its precomputed effects and Trim, not the whole file (round 180d:
            // Thief's Importer Ride, 1.30 s of file faded out to 0.38 s, plays 2x slower in FL at TIME 367). The span is cut
            // first and only it is stretched, so the stretcher's smear of the silence around it is not kept by the trim.
            if (std::shared_ptr<const SampleData> span = precompute::apply (*sample, spanSettings); span != nullptr && span->frames() > 0)
            {
                const auto ratio = target / ((double) span->frames() / span->sampleRate);
                auto stretched = factories.stretchedSpans
                                     ? factories.stretchedSpans (samplePath, precompute::variantKey (spanSettings, clip) + polyKey, span, ratio,
                                                                 channel.sampler.stretchMethod, channel.sampler.stretchPitch, stretchOptionsOf (channel.sampler, channel.engineRev))
                                     : std::shared_ptr<const SampleData> (timeStretchSpan (*span, ratio, channel.sampler.stretchMethod,
                                                                                           channel.sampler.stretchPitch, stretchOptionsOf (channel.sampler, channel.engineRev)));
                if (keep != nullptr && stretched != nullptr)
                    keep->push_back (stretched);
                sample = stretched != nullptr ? std::move (stretched) : std::move (span);
                precomputed = true;
            }
        }
        else if (factories.stretchedSamples)
        {
            // the whole file (no precomputed effects; or a warp map, whose markers are in the file's frames)
            const auto ratio = target / ((double) precompute::stretchedFrames (sample, channel.sampler, clip) / sample->sampleRate);
            const auto map = warpStretchMap (channel.sampler.warp, (double) sample->frames(), sample->sampleRate,
                                             (double) std::llround ((double) sample->frames() * ratio));
            // round 190lk: the polyphonic editor's render (not the file) is what stretches (a warp map's clip plays the
            // file's stretch without the note edits: the span cache takes no warp map)
            if (! polyKey.empty() && channel.sampler.warp.empty() && factories.stretchedSpans)
            {
                if (auto stretched = factories.stretchedSpans (samplePath, polyKey, sample, ratio, channel.sampler.stretchMethod,
                                                               channel.sampler.stretchPitch, stretchOptionsOf (channel.sampler, channel.engineRev)))
                {
                    if (keep != nullptr)
                        keep->push_back (stretched);
                    sample = std::move (stretched);
                }
            }
            else if (auto stretched = factories.stretchedSamples (samplePath, ratio, channel.sampler.stretchMethod, channel.sampler.stretchPitch, map,
                                                         stretchOptionsOf (channel.sampler, channel.engineRev)))
            {
                if (keep != nullptr)
                    keep->push_back (stretched);
                sample = std::move (stretched);
            }
        }
    }

    if (precomputes && ! precomputed)
        if (auto processed = sharedrender::of (sample, "precomputed " + precompute::variantKey (spanSettings, clip),
                                               [&]() -> std::shared_ptr<const SampleData> { return precompute::apply (*sample, spanSettings); })) // (round 192b: shared)
            sample = std::move (processed);
    if (keep != nullptr && sample != nullptr)
        keep->push_back (sample);
    return sample;
}

// A channel's instrument, built new (UI thread)
// deferKeyShift (round 165i): the pitch shifters of a keep-pitch sampler are made later by the caller, all channels at
// once in parallel (Thief: 29 such channels × 8 shifters took most of the 860 ms of rack_instruments, one by one)
std::shared_ptr<Instrument> buildInstrument (const ChannelDef& channel, double sampleRate, double bpm, const RackState::Factories& factories,
                                             std::vector<Instrument*>* deferKeyShift = nullptr)
{
    const auto& samples = factories.samples;
    const auto kind = channel.instrument;

    if (kind == InstrumentKind::plugin)
    {
        std::shared_ptr<Instrument> instrument;

        if (factories.pluginInstruments && ! channel.plugin.id.empty())
            instrument = factories.pluginInstruments (channel.plugin, sampleRate);
        if (instrument != nullptr)
            instrument->configure (channel, bpm); // (its outputs' routes, wrapper Processing › Connections, round 188d)

        return instrument != nullptr ? instrument : std::make_shared<SilentInstrument>();
    }

    // FL Keys: its wavetable built from the channel's files
    if (kind == InstrumentKind::flkeys)
    {
        std::shared_ptr<Instrument> instrument = flkeys::makeFlKeysInstrument (flKeysWavetable (channel, samples));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    // DirectWave (REA_rodada72): the zones' samples as the plugin holds them
    if (kind == InstrumentKind::directwave)
    {
        const auto formats = dw::decodeFormats (channel.modelParams);
        std::vector<std::shared_ptr<const dw::ZoneSamples>> zs;
        for (std::size_t z = 0; z < channel.zones.size(); ++z)
        {
            std::shared_ptr<const dw::ZoneSamples> s;
            if (samples && ! channel.zones[z].path.empty())
                if (const auto data = samples (channel.zones[z].path))
                    s = dw::zoneSamplesShared (channel.zones[z].path, data, z < formats.size() && formats[z]); // (round qafix190kq: shared between rack builds)
            zs.push_back (std::move (s));
        }
        std::shared_ptr<Instrument> instrument = dw::makeDirectWaveInstrument (std::move (zs));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    // LYNX Soundfont (REA_rodada158): the font is loaded on a background thread and shared by the channels playing it
    if (kind == InstrumentKind::soundfont)
    {
        std::shared_ptr<Instrument> instrument = sf::makeInstrument (channel.samplePath.empty() ? nullptr : sf::FontLibrary::instance().get (channel.samplePath));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    // Slicex (round 190l): FL's engine on the two decks' samples (deck A = the channel's sample, deck B = its one zone)
    if (kind == InstrumentKind::slicex)
    {
        std::shared_ptr<const SampleData> a, b;
        if (samples && ! channel.samplePath.empty())
            a = samples (channel.samplePath);
        if (samples && ! slicex::deckBPath (channel).empty())
            b = samples (slicex::deckBPath (channel));
        std::shared_ptr<Instrument> instrument = makeSlicexInstrument (std::move (a), std::move (b));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        instrument->settleNew();
        return instrument;
    }

    // FPC (round 190q): a zoned sampler per pad, as the channel-per-pad import builds them (no settleNew(), like those)
    if (kind == InstrumentKind::fpc)
    {
        const loadtrace::Scope timing ("rack_zoned");
        std::shared_ptr<Instrument> instrument = makeFpcInstrument (channel, samples);
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    // FL Studio Mobile's Slicer (round 190de, core/FlmSlicer.h): FLM's slices of the decoded sample, FLM's voice
    if (kind == InstrumentKind::sampler && flmslicer::isChannel (channel))
    {
        std::shared_ptr<Instrument> instrument = flmslicer::makeInstrument (samples && ! channel.samplePath.empty() ? samples (channel.samplePath) : nullptr);
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        instrument->settleNew();
        return instrument;
    }

    // FL Studio Mobile's DW Sampler (round 190de, core/FlmDwSampler.h): FLM's own voice on the channel's zones
    if (kind == InstrumentKind::sampler && flmdw::isChannel (channel))
    {
        std::vector<flmdw::EngineZone> zones;
        for (const auto& z : channel.zones)
            zones.push_back ({ z, true, samples && ! z.path.empty() ? samples (z.path) : nullptr });
        std::shared_ptr<Instrument> instrument = flmdw::makeInstrument (std::move (zones));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    // multi-sample sampler: one zone per sample (DirectWave, FPC layers...)
    if (kind == InstrumentKind::sampler && ! channel.zones.empty())
    {
        const loadtrace::Scope timing ("rack_zoned");
        std::vector<LoadedZone> zones;

        for (const auto& z : channel.zones)
            zones.push_back ({ z, samples ? samples (z.path) : nullptr });

        std::shared_ptr<Instrument> instrument = makeZonedSampler (std::move (zones));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        return instrument;
    }

    std::shared_ptr<const SampleData> sample = playedSampleOf (channel, bpm, factories);

    // Fruity Slicer (round 180c): FL's edits to the sample (reverse, declick, fades), then the sampler on the slices
    if (kind == InstrumentKind::fruityslicer)
    {
        if (const auto state = fslicer::parse (channel.pluginState); state && sample != nullptr)
            sample = sharedrender::of (sample, "slicer " + std::string (channel.pluginState.begin(), channel.pluginState.end()),
                                       [&]() -> std::shared_ptr<const SampleData> { return fslicer::prepare (*sample, *state); }); // (round 192b: shared)
        // (the instrument takes its slices, key table and voice from the channel's state, at every configure)
        std::shared_ptr<Instrument> instrument = makeInstrument (kind, std::move (sample));
        instrument->prepare (sampleRate);
        instrument->configure (channel, bpm);
        instrument->settleNew();
        return instrument;
    }

    const loadtrace::Scope timing ("rack_instruments");
    std::shared_ptr<Instrument> instrument = makeInstrument (kind, std::move (sample));
    instrument->prepare (sampleRate);
    instrument->configure (channel, bpm);
    instrument->settleNew();
    if ((kind == InstrumentKind::sampler || kind == InstrumentKind::audioClip) && channel.sampler.keepPitch)
    {
        if (deferKeyShift != nullptr)
            deferKeyShift->push_back (instrument.get());
        else
            instrument->prepareKeyShift (sampleRate); // transpositions keep the length (rounds 162, 163)
    }
    return instrument;
}

// A slot's effect, built new (UI thread)
std::shared_ptr<Effect> buildEffect (const EffectSlot& slot, double sampleRate, const RackState::Factories& factories)
{
    const auto kind = slot.kind;
    std::shared_ptr<Effect> effect;

    if (kind == EffectKind::plugin)
    {
        if (factories.pluginEffects && ! slot.plugin.id.empty())
            effect = factories.pluginEffects (slot.plugin, sampleRate);

        if (effect == nullptr)
            effect = std::make_shared<BypassEffect>();
    }
    else if ((kind == EffectKind::newtone || kind == EffectKind::newtime))
    {
        // Newtone / Newtime: their source sample (loaded off the audio thread), REA_rodada73
        // (Newtone: its note edits rendered by LYNX's engine, REA_rodada95)
        effect = newtonefx::make (factories.samples && ! slot.samplePath.empty() ? factories.samples (slot.samplePath) : nullptr,
                                  slot.state);
        effect->prepare (sampleRate);
    }
    else if (kind == EffectKind::edison)
    {
        // Edison (round 190cd): the slot's own audio, found again by the slot's instance (core/EdisonFx.h)
        effect = edisonfx::make (slot, sampleRate, factories.samples);
    }
    else if (kind == EffectKind::scratcher)
    {
        // Fruity Scratcher: its turntable's sample, loaded off the audio thread (REA_rodada165g-flscratch165)
        effect = scratcher::make (factories.samples && ! slot.samplePath.empty() ? factories.samples (slot.samplePath) : nullptr);
        effect->prepare (sampleRate);
        // its DVS position table (REA_rodada167c §1), built here so the audio thread finds it ready
        dvs::warm (scratcher::timecodeOf (slot.params[scratcher::timecodeType]), true);
    }
    else
    {
        const loadtrace::Scope timing ("rack_builtin_fx"); // (round 112: what the open spends on LYNX's own effects)
        effect = makeEffect (slot);
        effect->prepare (sampleRate);
    }

    return effect;
}

// Issue #134: hosted plugins are prepared when they are made, for the rate they are made at. A Patcher built again
// for another sample rate (the audio device changed) keeps the running nodes of its old graph, and LYNX's own units
// follow the new rate, but a hosted plugin kept that way went on running at the old one (out of tune, its delays and
// envelopes off). A Patcher that holds one, nested ones included, is built from nothing at a new rate.
bool hostsPlugins (const PatcherDoc& doc) noexcept
{
    for (const auto& n : doc.nodes)
        if (n.generator ? n.channel.instrument == InstrumentKind::plugin
                              || (n.channel.instrument == InstrumentKind::patcher && hostsPlugins (n.channel.patcher))
                        : n.effect.kind == EffectKind::plugin || (n.effect.kind == EffectKind::patcher && hostsPlugins (n.effect.patcher)))
            return true;
    return false;
}

// round 190ap: a plugin the build must create anew (RackState::Factories::rebuildPlugin), alone or inside a Patcher
bool rebuilds (const RackState::Factories& factories, const PluginRef& ref) { return factories.rebuildPlugin && factories.rebuildPlugin (ref); }
bool rebuildsInside (const RackState::Factories& factories, const PatcherDoc& doc)
{
    if (! factories.rebuildPlugin)
        return false;
    for (const auto& n : doc.nodes)
        if (n.generator ? (n.channel.instrument == InstrumentKind::plugin && rebuilds (factories, n.channel.plugin))
                              || (n.channel.instrument == InstrumentKind::patcher && rebuildsInside (factories, n.channel.patcher))
                        : (n.effect.kind == EffectKind::plugin && rebuilds (factories, n.effect.plugin))
                              || (n.effect.kind == EffectKind::patcher && rebuildsInside (factories, n.effect.patcher)))
            return true;
    return false;
}

// What a Patcher builds its nodes with: the same builders as the rack's channels and slots
patcher::Factories patcherFactories (double sampleRate, double bpm, const RackState::Factories& factories)
{
    patcher::Factories f;
    f.effect = [sampleRate, bpm, factories] (const EffectSlot& slot) -> std::shared_ptr<Effect> {
        if (slot.kind == EffectKind::patcher)
        {
            std::shared_ptr<Effect> e = patcher::makeEffect (slot, sampleRate, patcherFactories (sampleRate, bpm, factories));
            e->prepare (sampleRate);
            return e;
        }
        return buildEffect (slot, sampleRate, factories);
    };
    f.instrument = [sampleRate, bpm, factories] (const ChannelDef& channel) -> std::shared_ptr<Instrument> {
        if (channel.instrument == InstrumentKind::patcher)
        {
            std::shared_ptr<Instrument> i = patcher::makeInstrument (channel, sampleRate, patcherFactories (sampleRate, bpm, factories));
            i->configure (channel, bpm);
            return i;
        }
        return buildInstrument (channel, sampleRate, bpm, factories);
    };
    return f;
}

// round 192b (RackState::MadeAhead): a unit that is to be new in this build and was made before it; none: it is made now
RackState::MadeAhead::Channel takeAhead (const RackState::Factories& factories, const ChannelDef& channel, double sampleRate, double bpm)
{
    auto* ahead = factories.ahead;
    if (ahead == nullptr || ahead->sampleRate != sampleRate || ahead->bpm != bpm || ! factories.freshInstances.contains (channel.instance.id))
        return {};
    const auto it = ahead->channels.find (channel.instance.id);
    return it != ahead->channels.end() ? std::exchange (it->second, {}) : RackState::MadeAhead::Channel {};
}
std::shared_ptr<Effect> takeAhead (const RackState::Factories& factories, const EffectSlot& slot, double sampleRate, double bpm)
{
    auto* ahead = factories.ahead;
    if (ahead == nullptr || ahead->sampleRate != sampleRate || ahead->bpm != bpm || ! factories.freshInstances.contains (slot.instance.id))
        return {};
    const auto it = ahead->effects.find (slot.instance.id);
    return it != ahead->effects.end() ? std::exchange (it->second, {}) : nullptr;
}

// an audio clip channel that resamples but has a clip of its own pitch (FL 2026's keys 7/8): it needs the shifters
bool clipShiftWanted (const Song& song, std::size_t channel)
{
    if (channel >= song.channels.size() || song.channels[channel].instrument != InstrumentKind::audioClip
        || song.channels[channel].sampler.keepPitch)
        return false;
    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::audio && c.channel == (int) channel && c.pitch != 0.0f)
            return true;
    return false;
}
// Round 190zu (an edit's snapshot cost: the test above walked the whole Playlist once per channel, three times per build):
// the channels with a pitched audio clip, from one walk; clipShiftWanted (song, channel, pitched) = clipShiftWanted (song, channel)
std::vector<char> pitchedClipChannels (const Song& song)
{
    std::vector<char> out (song.channels.size(), 0);
    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::audio && c.channel >= 0 && (std::size_t) c.channel < out.size() && c.pitch != 0.0f)
            out[(std::size_t) c.channel] = 1;
    return out;
}
bool clipShiftWanted (const Song& song, std::size_t channel, const std::vector<char>& pitched)
{
    if (channel >= song.channels.size() || song.channels[channel].instrument != InstrumentKind::audioClip
        || song.channels[channel].sampler.keepPitch)
        return false;
    return channel < pitched.size() && pitched[channel] != 0;
}

// Round 190gn (A1, memory): how many voices of channel `c` can sound at once — a bound for the pitch shifters it can
// use (at most 8, ShifterStock). Every note of the channel the song can play (each pattern clip's notes along the clip,
// repeated or not; muted clips, tracks and notes too, as they can be switched on while playing; each pattern looped on
// its own, as in pattern mode; the notes of a Layer that has the channel as a child; the channel's echo repeats; with a
// VFX note processor in the song, all 8) lasts
// at most `voiceSeconds` (the instrument's longestVoiceSeconds: its sample played once to the end), an audio clip of
// the channel at most its length and the end declick; counted with a quarter beat of slack each side (time shift,
// swing; plus the channel's Time › Shift) at the fastest tempo of the song. The most of these intervals that overlap is the bound; a channel whose notes
// can come from elsewhere (an arpeggiator) or whose voices have no end (loops, zones: +inf) keeps all 8. What a live
// keyboard adds comes from the stock's live reserve.
// The song as the analysis reads it (once per build): Pattern Blocks expanded to their clips, and the fastest tempo
struct VoicePlan
{
    std::optional<Song> expanded; // (empty: the song itself)
    double ticksPerSecond = 0.0; // at the fastest tempo; 0 = unknown (a pattern's own tempo lane)
    // (round perfgate190id) each pattern's notes by channel: (channel, note index) sorted, for the played song's
    // patterns and, when Pattern Blocks expanded it, the song's own. Each keep-pitch channel then reads only its own
    // notes instead of every note of every clip's pattern (Exoplanet: 99 of an edit snapshot's 161 ms)
    std::vector<std::vector<std::pair<int, std::uint32_t>>> playedNotes, songNotes;
};

std::vector<std::vector<std::pair<int, std::uint32_t>>> notesByChannel (const std::vector<Pattern>& patterns)
{
    std::vector<std::vector<std::pair<int, std::uint32_t>>> index (patterns.size());
    for (std::size_t p = 0; p < patterns.size(); ++p)
    {
        auto& list = index[p];
        const auto& notes = patterns[p].notes;
        list.resize (notes.size());
        // (round 190vf: a pattern of one channel — most of them — is in order already; the sort ran anyway, and Live's
        // Patience keeps its one-shot clips' hidden notes since 0.1.34: 49,027 notes, +80 % per edit snapshot. The pairs
        // are unique, so skipping the sort of a list already in order gives the same list.)
        bool inOrder = true;
        for (std::size_t k = 0; k < notes.size(); ++k)
        {
            list[k] = { notes[k].channel, (std::uint32_t) k };
            inOrder = inOrder && (k == 0 || list[k - 1].first <= list[k].first);
        }
        if (! inOrder)
            std::sort (list.begin(), list.end());
    }
    return index;
}

VoicePlan voicePlan (const Song& song)
{
    VoicePlan plan;
    if (patternblocks::active (song))
        patternblocks::expandSong (plan.expanded.emplace (song));
    auto bpm = std::max (1.0, song.bpm);
    if (tempomap::active (song))
    {
        if (song.mode != PlayMode::song)
            return plan;
        static_assert (ppq % 16 == 0);
        bpm = tempomap::fastestTempo (song, bpm, std::max<std::int64_t> (ppq, song.songLength()), ppq / 16); // (round 192f: at the same 16ths of a beat)
        bpm *= 1.01;
    }
    plan.ticksPerSecond = bpm * ppq / 60.0;
    plan.songNotes = notesByChannel (song.patterns);
    if (plan.expanded)
        plan.playedNotes = notesByChannel (plan.expanded->patterns);
    return plan;
}

int voicesAtOnce (const Song& song, const VoicePlan& plan, std::size_t c, double voiceSeconds)
{
    constexpr int all = 8;
    if (c >= song.channels.size() || ! std::isfinite (voiceSeconds) || song.channels[c].arp.enabled() || plan.ticksPerSecond <= 0.0)
        return all;
    const auto& channel = song.channels[c];
    const auto ticksPerSecond = plan.ticksPerSecond;
    // (+ the channel's Time › Shift, which moves every note later)
    const auto slack = (double) ppq / 4.0 + std::max (0.0, (double) song.channels[c].misc.shiftBeats * ppq);
    const auto voiceTicks = voiceSeconds * ticksPerSecond;

    // VFX note processors send notes to other channels by port (core/Vfx.h): not followed here, 8
    for (const auto& other : song.channels)
        if (other.instrument == InstrumentKind::vfx)
            return all;

    // the channels whose notes play this one: itself, and every Layer (in turn) that has it as a child
    std::vector<char> plays (song.channels.size(), 0);
    plays[c] = 1;
    for (bool grew = true; grew;)
    {
        grew = false;
        for (std::size_t l = 0; l < song.channels.size(); ++l)
            if (! plays[l] && song.channels[l].instrument == InstrumentKind::layer)
                for (const auto child : song.channels[l].layer.children)
                    if (child >= 0 && (std::size_t) child < plays.size() && plays[(std::size_t) child])
                    {
                        if (song.channels[l].arp.enabled())
                            return all;
                        plays[l] = 1, grew = true;
                        break;
                    }
    }
    const auto ofChannel = [&plays] (const Note& n) { return n.channel >= 0 && (std::size_t) n.channel < plays.size() && plays[(std::size_t) n.channel] && ! n.slide; };
    const auto echo = channel.misc.echo.enabled() ? std::clamp (channel.misc.echo.echoes, 0, 64) * (channel.misc.echo.fat ? 2 : 1) : 0;
    const auto echoTicks = (double) channel.misc.echo.timeBeats * ppq;

    std::vector<std::pair<double, int>> edges; // (tick, +1 start / −1 end) of one timeline
    auto best = 0;
    const auto addVoice = [&] (double start, double ticks) {
        edges.push_back ({ start - slack, +1 });
        edges.push_back ({ start + ticks + slack, -1 });
    };
    const auto addNote = [&] (double start) {
        addVoice (start, voiceTicks);
        for (int k = 1; k <= echo; ++k)
            addVoice (start + (double) (channel.misc.echo.fat ? (k + 1) / 2 : k) * echoTicks, voiceTicks);
    };
    const auto count = [&] {
        std::sort (edges.begin(), edges.end()); // (an end at the same tick as a start comes first)
        auto now = 0;
        for (const auto& e : edges)
            best = std::max (best, now += e.second);
        edges.clear();
    };

    // the notes of the channels in `plays`, of pattern `p` (through the plan's index: the order differs from the
    // pattern's, which the sort of the edges makes irrelevant)
    std::vector<int> players;
    for (std::size_t k = 0; k < plays.size(); ++k)
        if (plays[k])
            players.push_back ((int) k);
    const auto forNotes = [&players] (const std::vector<std::pair<int, std::uint32_t>>& byChannel, const Pattern& pattern, auto&& fn) {
        for (const auto ch : players)
            for (auto it = std::lower_bound (byChannel.begin(), byChannel.end(), std::pair<int, std::uint32_t> { ch, 0u });
                 it != byChannel.end() && it->first == ch; ++it)
                fn (pattern.notes[it->second]);
    };

    // the song: pattern clips (with their repeats), audio clips of the channel
    const Song& played = plan.expanded ? *plan.expanded : song;
    const auto& playedNotes = plan.expanded ? plan.playedNotes : plan.songNotes;
    for (const auto& clip : played.playlist)
    {
        if (clip.kind == ClipKind::audio && clip.channel >= 0 && (std::size_t) clip.channel < plays.size() && plays[(std::size_t) clip.channel])
            addVoice ((double) clip.start, (double) clip.length + 0.3 * ticksPerSecond);
        if (clip.kind != ClipKind::pattern || clip.pattern < 0 || clip.pattern >= (int) played.patterns.size() || clip.length <= 0)
            continue;
        const auto& pattern = played.patterns[(std::size_t) clip.pattern];
        const auto period = std::max<std::int64_t> (1, pattern.effectiveLength (played.meter()));
        const auto lastPass = (clip.offset + clip.length - 1) / period;
        forNotes (playedNotes[(std::size_t) clip.pattern], pattern, [&] (const Note& n) {
            if (! ofChannel (n))
                return;
            for (std::int64_t pass = 0; pass <= lastPass; ++pass)
            {
                const auto at = n.start + pass * period;
                if (pass > 0 && n.start >= period)
                    break;
                if (at >= clip.offset && at < clip.offset + clip.length)
                    addNote ((double) (clip.start + at - clip.offset));
            }
        });
    }
    count();

    // pattern mode: each pattern on its own, looping
    for (std::size_t p = 0; p < song.patterns.size(); ++p)
    {
        const auto& pattern = song.patterns[p];
        const auto period = (double) std::max<std::int64_t> (1, pattern.effectiveLength (song.meter()));
        const auto loops = std::max (2.0, std::ceil ((voiceTicks + 2.0 * slack) / period) + 1.0);
        auto any = false;
        forNotes (plan.songNotes[p], pattern, [&] (const Note& n) {
            if (ofChannel (n))
            {
                any = true;
                for (double k = 0.0; k < loops; ++k)
                    addNote ((double) n.start + k * period);
            }
        });
        if (any)
            count();
        if (best >= all)
            break;
    }

    // (not capped by the channel's Max polyphony: a note past it releases the oldest one, which still sounds)
    return std::clamp (best, 0, all);
}

// The keep-pitch samplers' shifters, in parallel: each instrument only touches its own pool, and each shifter's
// set-up is deterministic (a fixed seed and a silent priming run), so the result is the same as one by one
void prepareKeyShifts (const std::vector<Instrument*>& list, double sampleRate)
{
    if (list.empty())
        return;
    const loadtrace::Scope timing ("rack_keyshift");
    const auto threads = (std::size_t) std::clamp ((int) std::thread::hardware_concurrency() - 1, 1, 6);
    const char* off = std::getenv ("LYNX_PARALLEL_KEYSHIFT"); // "0": one by one (A/B and the null test)
    if (list.size() < 2 || threads < 2 || (off != nullptr && off[0] == '0'))
    {
        for (auto* i : list)
            i->prepareKeyShift (sampleRate);
        return;
    }
    std::atomic<std::size_t> next { 0 };
    const auto mode = FloatMode::current(); // the helpers round and flush like this thread
    auto work = [&] {
        mode.applyHere();
        for (auto k = next.fetch_add (1); k < list.size(); k = next.fetch_add (1))
            list[k]->prepareKeyShift (sampleRate);
    };
    std::vector<std::thread> helpers;
    for (std::size_t t = 1; t < std::min (threads, list.size()); ++t)
    {
        try
        {
            helpers.emplace_back (work);
        }
        catch (...) // no thread: the others (and this one) do the rest
        {
            break;
        }
    }
    work();
    for (auto& h : helpers)
        h.join();
}

// Round 168s (issue #32): for each item of `now`, the index of the item of `before` it was (its instance tag), or the
// same position when the item that was there is gone from `now`; −1 = a new item. Each old item goes to one new item
// only (the first with its tag: a copy that kept the tag gets a new instance). Only indexes below `usable` are given.
template <typename T>
std::vector<long> matchByInstance (const std::vector<T>& now, const std::vector<T>* before, std::size_t usable)
{
    std::vector<long> origin (now.size(), -1);
    if (before == nullptr)
        return origin;
    usable = std::min (usable, before->size());
    // round 190zu (an edit's snapshot cost, perf gate edit_instr): the common edit keeps every item where it was — the same
    // tags in the same order, each tag once — and then each item is the one at its own index (what the maps below give
    // for that case), found without building them
    if (usable == now.size() && usable > 0)
    {
        auto same = true;
        for (std::size_t k = 0; k < usable && same; ++k)
            same = now[k].instance.id == (*before)[k].instance.id;
        if (same)
        {
            std::vector<std::uint64_t> ids (usable);
            for (std::size_t k = 0; k < usable; ++k)
                ids[k] = now[k].instance.id;
            std::sort (ids.begin(), ids.end());
            if (std::adjacent_find (ids.begin(), ids.end()) == ids.end())
            {
                for (std::size_t k = 0; k < usable; ++k)
                    origin[k] = (long) k;
                return origin;
            }
        }
    }
    std::map<std::uint64_t, std::size_t> wasAt;
    for (std::size_t k = 0; k < usable; ++k)
        wasAt.emplace ((*before)[k].instance.id, k);
    std::map<std::uint64_t, int> stillThere;
    for (const auto& item : now)
        ++stillThere[item.instance.id];
    std::vector<bool> taken (usable, false);

    for (std::size_t i = 0; i < now.size(); ++i)
        if (const auto it = wasAt.find (now[i].instance.id); it != wasAt.end() && ! taken[it->second])
        {
            origin[i] = (long) it->second;
            taken[it->second] = true;
        }

    for (std::size_t i = 0; i < now.size() && i < usable; ++i)
        if (origin[i] < 0 && ! taken[i] && stillThere.count ((*before)[i].instance.id) == 0)
        {
            origin[i] = (long) i;
            taken[i] = true;
        }
    return origin;
}

} // namespace

ClipAudio renderClipAudio (const Song& song, std::size_t clipIndex, double sampleRate, const RackState::Factories& factories)
{
    ClipAudio out;
    out.sampleRate = sampleRate;
    if (clipIndex >= song.playlist.size())
        return out;
    const auto& clip = song.playlist[clipIndex];
    if (clip.kind != ClipKind::audio || clip.length <= 0 || clip.channel < 0 || clip.channel >= (int) song.channels.size())
        return out;
    const auto channel = (std::size_t) clip.channel;
    const auto& def = song.channels[channel];
    if (def.instrument != InstrumentKind::audioClip && def.instrument != InstrumentKind::sampler)
        return out;
    auto instrument = buildInstrument (def, sampleRate, song.bpm, factories);
    if (instrument == nullptr)
        return out;
    if (clipShiftWanted (song, channel))
    {
        instrument->setClipShift (true);
        instrument->prepareKeyShift (sampleRate);
    }

    // the note the Scheduler plays for the clip (Scheduler.cpp, audio clips), without its gain, pan, fades and declick
    // (fadeShape bits 5 / 6: no declicker at either edge)
    const auto secondsPerTick = 60.0 / (std::max (song.bpm, 1.0) * ppq);
    const auto key = audioClipKey (clipIndex);
    if (clip.pitch != 0.0f)
        instrument->setNextClipPitch (clip.pitch);
    if (clip.stretch != 1.0)
        instrument->setNextClipStretch ((float) clip.stretch);
    instrument->setNextClipFades (0.0f, (float) ((double) clip.length * secondsPerTick), 0.0f, 0.0f,
                                  (std::uint16_t) ((clip.reversed ? 4 : 0) | 32 | 64), 0.0f, 0.0f);
    instrument->noteOnAt (key, 1.0f, std::max (0.0, ((double) clip.offset + (double) clip.offsetFraction) * secondsPerTick));

    const auto frames = (std::size_t) std::ceil ((double) clip.length * secondsPerTick * sampleRate);
    out.left.assign (frames, 0.0f);
    out.right.assign (frames, 0.0f);
    constexpr std::size_t block = 512;
    for (std::size_t at = 0; at < frames; at += block)
        instrument->render (out.left.data() + at, out.right.data() + at, (int) std::min (block, frames - at), 1.0f, 1.0f);
    instrument->noteOff (key);

    // an audio clip voice plays its file at unity at FL's default channel volume (Instruments.cpp audioClipUnity):
    // undo that so the file holds the clip's audio as it is
    if (def.instrument == InstrumentKind::audioClip)
    {
        const auto unity = channelGain (audioClipUnityVolume);
        for (std::size_t i = 0; i < frames; ++i)
        {
            out.left[i] *= unity;
            out.right[i] *= unity;
        }
    }
    return out;
}

ClipAudio renderAudition (const ChannelDef& channel, const std::vector<int>& keys, double noteSeconds, double tailSeconds, double bpm,
                          double sampleRate, const RackState::Factories& factories, float peak)
{
    ClipAudio out;
    out.sampleRate = sampleRate;
    if (keys.empty() || noteSeconds <= 0.0 || sampleRate <= 0.0)
        return out;
    auto instrument = buildInstrument (channel, sampleRate, bpm, factories);
    if (instrument == nullptr)
        return out;
    const auto noteFrames = (std::size_t) (noteSeconds * sampleRate);
    const auto frames = noteFrames * keys.size() + (std::size_t) (std::max (0.0, tailSeconds) * sampleRate);
    out.left.assign (frames, 0.0f);
    out.right.assign (frames, 0.0f);
    const auto gain = channelGain (channel.volume);
    constexpr std::size_t block = 256;
    std::size_t note = 0;
    int held = -1;
    for (std::size_t at = 0; at < frames; at += block)
    {
        // (notes change on block edges: an audition needs no sample-exact timing)
        while (note <= keys.size() && at >= note * noteFrames)
        {
            if (held >= 0)
                instrument->noteOff (held);
            held = note < keys.size() ? keys[note] : -1;
            if (held >= 0)
                instrument->noteOn (held, 0.8f);
            ++note;
        }
        instrument->render (out.left.data() + at, out.right.data() + at, (int) std::min (block, frames - at), gain, gain);
    }
    instrument->allNotesOff();

    float top = 0.0f;
    for (std::size_t i = 0; i < frames; ++i)
    {
        if (! std::isfinite (out.left[i]) || ! std::isfinite (out.right[i]))
            out.left[i] = out.right[i] = 0.0f;
        top = std::max (top, std::max (std::abs (out.left[i]), std::abs (out.right[i])));
    }
    if (top < 1.0e-5f) // nothing sounded (an engine whose data files are not on this computer)
    {
        out.left.clear();
        out.right.clear();
        return out;
    }
    if (peak > 0.0f)
    {
        const auto scale = peak / top;
        for (std::size_t i = 0; i < frames; ++i)
        {
            out.left[i] *= scale;
            out.right[i] *= scale;
        }
    }
    // a short fade at the end: a long release is cut without a click
    const auto fade = std::min (frames, (std::size_t) (0.02 * sampleRate));
    for (std::size_t i = 0; i < fade; ++i)
    {
        const auto g = (float) i / (float) fade;
        out.left[frames - 1 - i] *= g;
        out.right[frames - 1 - i] *= g;
    }
    return out;
}

// Round 190ao: the build keeps a hosted plugin's instance while the slot's plugin id is the same; an id no plugin has
// makes it build that one again.
namespace
{
constexpr const char* forgottenPluginId = "\x01reload";
}

bool forgetHostedPlugin (RackState& shape, int channel)
{
    if (channel < 0 || channel >= (int) shape.song.channels.size() || shape.song.channels[(std::size_t) channel].instrument != InstrumentKind::plugin)
        return false;
    shape.song.channels[(std::size_t) channel].plugin.id = forgottenPluginId;
    return true;
}

bool forgetHostedPlugin (RackState& shape, int track, int slot)
{
    if (track < 0 || track >= (int) shape.song.mixer.size() || slot < 0 || slot >= (int) shape.song.mixer[(std::size_t) track].effects.size()
        || shape.song.mixer[(std::size_t) track].effects[(std::size_t) slot].kind != EffectKind::plugin)
        return false;
    shape.song.mixer[(std::size_t) track].effects[(std::size_t) slot].plugin.id = forgottenPluginId;
    return true;
}

bool RackState::worksOnSample (const ChannelDef& channel) noexcept
{
    return (channel.instrument == InstrumentKind::sampler || channel.instrument == InstrumentKind::audioClip)
           && ((channel.sampler.keepPitch && channel.sampler.stretchBeats > 0.0f) || precompute::needed (channel.sampler) || channel.sampler.precompute.any());
}

void RackState::makeAhead (MadeAhead& into, const ChannelDef& channel, const Factories& factories)
{
    MadeAhead::Channel made;
    if (channel.instrument == InstrumentKind::patcher)
        made.unit = patcher::makeInstrument (channel, into.sampleRate, patcherFactories (into.sampleRate, into.bpm, factories), nullptr);
    else
    {
        std::vector<Instrument*> shifts;
        made.unit = buildInstrument (channel, into.sampleRate, into.bpm, factories, &shifts);
        made.keyShift = ! shifts.empty();
    }
    into.channels.insert_or_assign (channel.instance.id, std::move (made));
}

void RackState::makeAhead (MadeAhead& into, const EffectSlot& slot, const Factories& factories)
{
    std::shared_ptr<Effect> made;
    if (slot.kind == EffectKind::patcher)
    {
        made = patcher::makeEffect (slot, into.sampleRate, patcherFactories (into.sampleRate, into.bpm, factories), nullptr);
        made->prepare (into.sampleRate);
    }
    else
        made = buildEffect (slot, into.sampleRate, factories);
    into.effects.insert_or_assign (slot.instance.id, std::move (made));
}

std::unique_ptr<const RackState> RackState::build (Song songIn,
                                                   const RackState* previous,
                                                   double sampleRate,
                                                   const Factories& factories)
{
    // (round 190sz: the song is read through its const view: the engine's copy shares its copy-on-write lists with the
    // song, and a read through a non-const view would copy them; the few writes go through `writable`)
    Song& writable = songIn;
    const Song& song = songIn;
    const auto& samples = factories.samples;
    // round 190op (P4): deactivated channels and inserts are never built (the app's engine passes its projection
    // already; the export plugin and the tools come through here). Nothing changes for a song without any.
    if (deactivate::anyMarked (song))
        deactivate::project (writable, deactivate::effective (song));

    auto state = std::make_unique<RackState>();
    state->live = std::make_shared<LiveLevels> (song);
    state->instruments.reserve (song.channels.size());
    std::vector<Instrument*> keyShiftLater; // new instruments only: none is visible to the audio thread yet

    // which previous channel each channel was (round 168s, issue #32): by its instance tag, so inserting, removing or
    // moving channels keeps every other channel's running instrument (voices, loops, a plugin's live state); by position
    // only when the channel there is gone from the song (another project loaded over it, the old behaviour)
    // round 190zu: the channels with a pitched audio clip, now and in the previous snapshot (made on first use)
    const auto pitchedNow = pitchedClipChannels (song);
    std::optional<std::vector<char>> pitchedPrevious;
    const auto pitchedBefore = [&pitchedPrevious, previous]() -> const std::vector<char>& {
        if (! pitchedPrevious)
            pitchedPrevious = pitchedClipChannels (previous->song);
        return *pitchedPrevious;
    };
    auto channelOrigin = matchByInstance (song.channels.vec(), previous != nullptr ? &previous->song.channels.vec() : nullptr,
                                         previous != nullptr ? previous->instruments.size() : 0);
    for (std::size_t i = 0; i < channelOrigin.size(); ++i)
        if (factories.freshInstances.contains (song.channels[i].instance.id)) channelOrigin[i] = -1;
    {
        static std::atomic<std::uint64_t> serials { 1 };
        state->serial = serials.fetch_add (1, std::memory_order_relaxed);
        state->builtFrom = previous != nullptr ? previous->serial : 0;
        state->project = previous != nullptr ? previous->project : 0;
        state->playlistMutes = playlistMuteSignature (song); // (issue #446, round 190wc)
        state->channelFrom.assign (channelOrigin.begin(), channelOrigin.end());
        for (std::size_t c = 0; c < channelOrigin.size(); ++c)
            state->channelsMoved = state->channelsMoved || channelOrigin[c] != (long) c;
        state->channelsMoved = state->channelsMoved || (previous != nullptr && previous->song.channels.size() != channelOrigin.size());
    }
    // issue #493 (round 190xm): which of the previous snapshot's audio clips each one is (core/ClipFollow.h)
    if (previous != nullptr)
    {
        auto step = std::make_shared<clipfollow::Step>();
        step->from = previous->serial;
        // (round 190zq, item 2: the previous channels' numbers here, when channels were put in, removed or moved)
        std::vector<int> channelNow;
        if (state->channelsMoved)
        {
            channelNow.assign (previous->song.channels.size(), -1);
            for (std::size_t c = 0; c < channelOrigin.size(); ++c)
                if (const auto f = channelOrigin[c]; f >= 0 && (std::size_t) f < channelNow.size())
                    channelNow[(std::size_t) f] = (int) c;
        }
        if (! song.playlist.sharesWith (previous->song.playlist))
            if (auto m = clipfollow::match (previous->song.playlist.vec(), song.playlist.vec(), state->channelsMoved ? &channelNow : nullptr); m.moved)
                step->match = std::move (m);
        if (previous->clipStep != nullptr && previous->clipStep->depth < clipfollow::Step::maxDepth)
        {
            step->before = previous->clipStep;
            step->depth = previous->clipStep->depth + 1;
        }
        state->clipStep = std::move (step);
    }

    for (std::size_t i = 0; i < song.channels.size(); ++i)
    {
        const auto& channel = song.channels[i];
        const auto kind = channel.instrument;
        const auto p = channelOrigin[i] >= 0 ? (std::size_t) channelOrigin[i] : std::numeric_limits<std::size_t>::max();
        auto deferred = false; // (round 190un)

        // round 190kx: an audio clip channel edited in an ARA plugin plays through that plugin (the ARA host keeps one
        // instance per channel: asking again returns the same instance)
        if (kind == InstrumentKind::audioClip && channel.ara.active())
        {
            std::shared_ptr<Instrument> unit;
            if (factories.araInstrument)
                unit = factories.araInstrument (channel, sampleRate);
            else if (factories.liveInstrument)
                unit = factories.liveInstrument (channel, sampleRate);
            if (unit != nullptr)
            {
                state->instruments.push_back (std::move (unit));
                continue;
            }
        }

        if (previous != nullptr && p < previous->song.channels.size() && p < previous->instruments.size()
            && previous->song.channels[p].instrument == kind && kind != InstrumentKind::patcher
            // round 191o: another engine revision, another engine (a project opened over another one, matched by position:
            // it played with the revision of the one before it, not its own); a hosted plugin has none of LYNX's
            && (kind == InstrumentKind::plugin || previous->song.channels[p].engineRev == channel.engineRev)
            && previous->song.channels[p].ara == channel.ara // (round 190kx: into / out of an ARA plugin: another instrument)
            && ((kind != InstrumentKind::granulizer && kind != InstrumentKind::wavetraveller)
                || previous->song.channels[p].samplePath == channel.samplePath)
            && (kind != InstrumentKind::fruityslicer
                || (previous->song.channels[p].samplePath == channel.samplePath
                    && previous->song.channels[p].pluginState == channel.pluginState))
            && (kind != InstrumentKind::slicex // (its state is taken live; its samples are the instrument's)
                || (previous->song.channels[p].samplePath == channel.samplePath && previous->song.channels[p].zones == channel.zones
                    && previous->sampleRate == sampleRate))
            && (kind != InstrumentKind::soundfont
                || (previous->song.channels[p].samplePath == channel.samplePath && previous->sampleRate == sampleRate))
            && (kind != InstrumentKind::fpc // (the kit and its files: a new instrument)
                || (previous->song.channels[p].zones == channel.zones && previous->song.channels[p].pluginState == channel.pluginState
                    && previous->sampleRate == sampleRate))
            && (kind != InstrumentKind::directwave
                || (previous->song.channels[p].zones == channel.zones && previous->song.channels[p].modelParams == channel.modelParams
                    && previous->song.channels[p].pluginState == channel.pluginState && previous->sampleRate == sampleRate))
            && ((kind != InstrumentKind::sampler && kind != InstrumentKind::audioClip && kind != InstrumentKind::flkeys)
                || (previous->song.channels[p].samplePath == channel.samplePath && previous->song.channels[p].zones == channel.zones
                    && previous->song.channels[p].polyEdit == channel.polyEdit // (round 190lk: other note edits, another render)
                    && previous->song.channels[p].modelParams == channel.modelParams
                    && (previous->song.channels[p].sampler.keepPitch == channel.sampler.keepPitch
                        // (round 190un: keep pitch turned on — Auto-warp, a stretch mode chosen — may keep it while its
                        // first stretch renders, below)
                        || (channel.sampler.keepPitch && factories.deferStretch && stretchDeferrable (previous->song.channels[p], channel)))
                    && clipShiftWanted (previous->song, p, pitchedBefore()) == clipShiftWanted (song, i, pitchedNow)
                    // FL's precomputed effects (round 167h): the sample is processed when the channel is built
                    && previous->song.channels[p].sampler.precompute == channel.sampler.precompute
                    && previous->song.channels[p].sampler.useLoopPoints == channel.sampler.useLoopPoints
                    && (! precompute::needed (channel.sampler)
                        || (previous->song.channels[p].sampler.regionStart == channel.sampler.regionStart
                            && previous->song.channels[p].sampler.regionEnd == channel.sampler.regionEnd
                            && previous->song.channels[p].sampler.reverse == channel.sampler.reverse
                            && precompute::needed (previous->song.channels[p].sampler)))
                    && (! channel.sampler.keepPitch
                        || (! previous->stale (p) // (round 190un: a kept instrument plays an older stretch than its channel says)
                            && previous->song.channels[p].sampler.keepPitch
                            && previous->song.channels[p].sampler.stretchBeats == channel.sampler.stretchBeats
                            && previous->song.channels[p].sampler.stretchMethod == channel.sampler.stretchMethod
                            && previous->song.channels[p].sampler.stretchPitch == channel.sampler.stretchPitch
                            && previous->song.channels[p].sampler.warp == channel.sampler.warp
                            && previous->song.channels[p].sampler.warpModes == channel.sampler.warpModes
                            && previous->song.bpm == song.bpm)
                        // round 190un (issue #381): only its stretch differs (a new tempo, other markers or mode) and its
                        // render is not ready: the instrument stays and plays its old stretch at the new length while the
                        // live engine renders the new one off the message thread (it then builds the channel again)
                        || (factories.deferStretch && stretchDeferrable (previous->song.channels[p], channel)
                            && (deferred = factories.deferStretch (channel, song.bpm))))))
            && (kind != InstrumentKind::plugin
                || (previous->song.channels[p].plugin.id == channel.plugin.id && previous->sampleRate == sampleRate
                    && samePluginProcessing (previous->song.channels[p].plugin, channel.plugin) && ! rebuilds (factories, channel.plugin)
                    && sameHostedPlugin (previous->song.channels[p], channel))))
        {
            state->instruments.push_back (previous->instruments[p]);
            state->instruments.back()->configure (channel, song.bpm); // (a Slicer takes its slices from its state: issue #160)
            if (deferred)
            {
                // the length the kept instrument's stretch was rendered for (a channel kept twice: the first one's), and
                // the speed that makes it last what the channel lasts now
                const auto& before = previous->song.channels[p];
                auto played = previous->stale (p) && p < previous->playedStretchSeconds.size()
                                  ? previous->playedStretchSeconds[p]
                                  : (double) before.sampler.stretchBeats * 60.0 / std::max (1.0, previous->song.bpm);
                // (one that did not keep its pitch plays its file at its own speed now: what it stretches lasts its seconds)
                if (! previous->stale (p) && ! before.sampler.keepPitch)
                {
                    const auto file = factories.samples ? factories.samples (channel.samplePath) : nullptr;
                    played = file != nullptr && file->sampleRate > 0.0
                                 ? (double) precompute::stretchedFrames (file, before.sampler, kind == InstrumentKind::audioClip) / file->sampleRate
                                 : 0.0;
                }
                const auto wanted = (double) channel.sampler.stretchBeats * 60.0 / std::max (1.0, song.bpm);
                state->staleStretch.resize (song.channels.size(), 0);
                state->staleSpeed.resize (song.channels.size(), 1.0);
                state->playedStretchSeconds.resize (song.channels.size(), 0.0);
                state->staleStretch[i] = 1;
                state->playedStretchSeconds[i] = played;
                state->staleSpeed[i] = played > 0.0 && wanted > 0.0 ? std::clamp (played / wanted, 0.05, 20.0) : 1.0;
            }
            continue;
        }

        // round 190jb: an export renders with the live engine's running plugin (or the Patcher that hosts plugins)
        if (factories.liveInstrument && (kind == InstrumentKind::plugin || kind == InstrumentKind::patcher))
            if (auto lent = factories.liveInstrument (channel, sampleRate); lent != nullptr)
            {
                state->instruments.push_back (std::move (lent));
                state->instruments.back()->configure (channel, song.bpm);
                continue;
            }

        // FL's Patcher as a generator (REA_rodada141): same structure keeps the running graph (it takes the values)
        if (kind == InstrumentKind::patcher)
        {
            if (auto made = takeAhead (factories, channel, sampleRate, song.bpm); made.unit != nullptr) // (round 192b)
            {
                state->instruments.push_back (std::move (made.unit));
                state->instruments.back()->configure (channel, song.bpm);
                continue;
            }
            const auto* old = previous != nullptr && p < previous->instruments.size() ? previous->instruments[p].get() : nullptr;
            if (old != nullptr && previous->song.channels[p].instrument == kind && previous->sampleRate == sampleRate
                && patcher::sameStructure (previous->song.channels[p].patcher, channel.patcher) && ! rebuildsInside (factories, channel.patcher)
                // a node's latency moved since its delay compensation was planned: build it again (issue #113)
                && (patcher::graphOf (previous->instruments[p].get()) == nullptr
                    || ! patcher::graphOf (previous->instruments[p].get())->latencyStale (&channel.patcher)))
            {
                state->instruments.push_back (previous->instruments[p]);
                state->instruments.back()->configure (channel, song.bpm);
                continue;
            }
            const auto* kept = (old != nullptr && previous->sampleRate != sampleRate && hostsPlugins (channel.patcher)) || rebuildsInside (factories, channel.patcher)
                                   ? nullptr
                                   : old;
            state->instruments.push_back (patcher::makeInstrument (channel, sampleRate, patcherFactories (sampleRate, song.bpm, factories), kept));
            state->instruments.back()->configure (channel, song.bpm);
            continue;
        }

        if (auto made = takeAhead (factories, channel, sampleRate, song.bpm); made.unit != nullptr) // (round 192b)
        {
            state->instruments.push_back (std::move (made.unit));
            state->instruments.back()->configure (channel, song.bpm);
            if (made.keyShift)
                keyShiftLater.push_back (state->instruments.back().get());
        }
        else
            state->instruments.push_back (buildInstrument (channel, sampleRate, song.bpm, factories, &keyShiftLater));
        // round 190un (issue #381): built anew where the previous build played another stretch of the same file (a new
        // tempo, other markers): its clips in progress start again in it (RackRenderer: the old one's voices go with it)
        if (previous != nullptr && p < previous->song.channels.size() && p < previous->instruments.size()
            && stretchDeferrable (previous->song.channels[p], channel) && stretchdefer::resumeEnabled())
        {
            state->restretched.resize (song.channels.size(), 0);
            state->restretched[i] = 1;
        }
        // FL 2026's clip pitch (round 167k): a channel with a pitched clip gets its pitch shifters even when it resamples
        if (clipShiftWanted (song, i, pitchedNow) && state->instruments.back() != nullptr)
        {
            state->instruments.back()->setClipShift (true);
            keyShiftLater.push_back (state->instruments.back().get());
        }
    }
    // Options › Project › "Fast declick for cut groups" (REA round 167h §3)
    for (auto& instrument : state->instruments)
        if (instrument != nullptr)
        {
            instrument->setFastDeclick (song.fastDeclick);
            instrument->setPanTriangular (song.panTriangular);
            instrument->setFlWrapperVelocity (song.flPluginLevels);
        }
    // round 190gn (A1): the shifters each keep-pitch channel's voices can use at once are made now; any further one (a
    // live keyboard, an edit) comes from the rack's stock, refilled off the audio thread
    {
        const loadtrace::Scope timing ("rack_shifter_plan");
        const auto offline = offlineRendering() || renderInProgress();
        state->shifterStock = previous != nullptr && previous->shifterStock != nullptr && previous->sampleRate == sampleRate
                                      && previous->shifterStock->offline() == (offline && ! shifterstock::strict())
                                  ? previous->shifterStock
                                  : std::make_shared<ShifterStock> (sampleRate, offline);
        auto& stock = *state->shifterStock;
        std::array<int, ShifterStock::kinds> reserve {};
        std::array<bool, ShifterStock::kinds> used {};
        std::optional<VoicePlan> plan; // (made for the first keep-pitch channel)
        for (std::size_t i = 0; i < song.channels.size() && i < state->instruments.size(); ++i)
        {
            auto* instrument = state->instruments[i].get();
            const auto& channel = song.channels[i];
            const auto fresh = std::find (keyShiftLater.begin(), keyShiftLater.end(), instrument) != keyShiftLater.end();
            const auto shifts = (channel.instrument == InstrumentKind::sampler || channel.instrument == InstrumentKind::audioClip)
                                && (channel.sampler.keepPitch || clipShiftWanted (song, i, pitchedNow));
            if (instrument == nullptr || ! shifts || ! shifterstock::planned())
                continue;
            const auto kind = ShifterStock::kindOf (channel.sampler.stretchMethod);
            if (! plan)
                plan = voicePlan (song);
            const auto need = voicesAtOnce (song, *plan, i, instrument->longestVoiceSeconds());
            if (fresh)
                instrument->useShifterStock (state->shifterStock, need);
            else // (a running instrument: what the song now wants beyond what it holds waits in the stock)
                reserve[(std::size_t) kind] += std::max (0, need - instrument->pitchShiftersHeld());
            used[(std::size_t) kind] = true;
        }
        // + a live reserve (a chord) for each kind in use: a keyboard played into a keep-pitch channel
        for (int k = 0; k < ShifterStock::kinds; ++k)
            stock.setReserve (k, used[(std::size_t) k] ? ShifterStock::liveReserve + reserve[(std::size_t) k] : 0);
    }
    prepareKeyShifts (keyShiftLater, sampleRate);
    state->shifterStock->topUp();
    shifterstock::enlist (state->shifterStock);

    state->effects.resize (song.mixer.size());

    // which previous slot each effect slot was (round 168s, issue #32): by its instance tag, so moving an effect up /
    // down its insert (or to another insert) keeps its running effect — a hosted plugin keeps every setting made since
    // the project was saved; by position only when the slot there is gone (the old behaviour)
    std::vector<std::vector<std::pair<long, long>>> slotOrigin (song.mixer.size());
    {
        std::map<std::uint64_t, std::pair<std::size_t, std::size_t>> wasAt;
        std::map<std::uint64_t, int> stillThere;
        std::map<std::pair<std::size_t, std::size_t>, bool> taken;
        const auto usable = [previous] (std::size_t t) {
            return previous == nullptr || t >= previous->song.mixer.size() || t >= previous->effects.size()
                       ? std::size_t { 0 }
                       : std::min (previous->song.mixer[t].effects.size(), previous->effects[t].size());
        };
        if (previous != nullptr)
            for (std::size_t t = 0; t < previous->song.mixer.size(); ++t)
                for (std::size_t i = 0; i < usable (t); ++i)
                    wasAt.emplace (previous->song.mixer[t].effects[i].instance.id, std::make_pair (t, i));
        for (const auto& track : song.mixer)
            for (const auto& slot : track.effects)
                ++stillThere[slot.instance.id];
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
        {
            const auto& slots = song.mixer[t].effects;
            slotOrigin[t].assign (slots.size(), { -1, -1 });
            for (std::size_t i = 0; i < slots.size(); ++i)
                if (const auto it = wasAt.find (slots[i].instance.id); it != wasAt.end() && ! taken[it->second])
                {
                    slotOrigin[t][i] = { (long) it->second.first, (long) it->second.second };
                    taken[it->second] = true;
                }
        }
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (std::size_t i = 0; i < song.mixer[t].effects.size() && i < usable (t); ++i)
                if (slotOrigin[t][i].first < 0 && ! taken[{ t, i }] && stillThere.count (previous->song.mixer[t].effects[i].instance.id) == 0)
                {
                    slotOrigin[t][i] = { (long) t, (long) i };
                    taken[{ t, i }] = true;
                }
    }

    for (std::size_t t = 0; t < song.mixer.size(); ++t)
    {
        const auto& slots = song.mixer[t].effects;

        for (std::size_t i = 0; i < slots.size() && i < (std::size_t) maxEffectSlots; ++i)
        {
            if (factories.freshInstances.contains (slots[i].instance.id)) slotOrigin[t][i] = { -1, -1 };
            const auto kind = slots[i].kind;
            const auto none = std::numeric_limits<std::size_t>::max();
            const auto pt = slotOrigin[t][i].first >= 0 ? (std::size_t) slotOrigin[t][i].first : none;
            const auto pi = slotOrigin[t][i].second >= 0 ? (std::size_t) slotOrigin[t][i].second : none;

            if (previous != nullptr && pt < previous->song.mixer.size() && pt < previous->effects.size()
                && pi < previous->song.mixer[pt].effects.size() && pi < previous->effects[pt].size()
                && previous->song.mixer[pt].effects[pi].kind == kind && kind != EffectKind::patcher
                // (round 192f: one whose memory is too short for this rate is made again)
                && (previous->effects[pt][pi] == nullptr || previous->effects[pt][pi]->holdsRate (sampleRate))
                // (round 191o: as the channels above: the slot's own engine revision, a hosted plugin whatever it says)
                && (kind == EffectKind::plugin || previous->song.mixer[pt].effects[pi].engineRev == slots[i].engineRev)
                && (kind != EffectKind::parallel || sameContainer (previous->song.mixer[pt].effects[pi], slots[i])) // children are built in
                // (Edison keeps running when its audio gets a new file: the audio is already in it, round 190cd)
                && (previous->song.mixer[pt].effects[pi].samplePath == slots[i].samplePath || kind == EffectKind::edison)
                // round 144: Facet EQ's buffers are sized by its linear-phase resolution: a new one, a new instance
                && (kind != EffectKind::facetEq
                    || facet::resolution (previous->song.mixer[pt].effects[pi].params[(std::size_t) facet::resolutionParam])
                           == facet::resolution (slots[i].params[(std::size_t) facet::resolutionParam]))
                // round 190nr: Atrium's dense late tank is allocated only for the slots that run it: a new instance when that differs
                && (kind != EffectKind::atrium || verbs::atriumDense (previous->song.mixer[pt].effects[pi].params) == verbs::atriumDense (slots[i].params))
                && (kind != EffectKind::plugin
                    || (previous->song.mixer[pt].effects[pi].plugin.id == slots[i].plugin.id && previous->sampleRate == sampleRate
                        && samePluginProcessing (previous->song.mixer[pt].effects[pi].plugin, slots[i].plugin) && ! rebuilds (factories, slots[i].plugin)
                        && sameHostedPlugin (previous->song.mixer[pt].effects[pi], slots[i])))
                && (previous->song.mixer[pt].effects[pi].state == slots[i].state
                    || (previous->sampleRate == sampleRate && previous->effects[pt][pi] != nullptr && previous->effects[pt][pi]->acceptState (slots[i].state))))
            {
                if (kind == EffectKind::edison && previous->song.mixer[pt].effects[pi].samplePath != slots[i].samplePath)
                    edisonfx::followPath (slots[i], factories.samples); // (a relocated or undone file)
                state->effects[t].push_back (previous->effects[pt][pi]);
                continue;
            }

            // round 190jb: an export renders with the live engine's running plugin (or the Patcher that hosts plugins)
            if (factories.liveEffect && (kind == EffectKind::plugin || kind == EffectKind::patcher))
                if (auto lent = factories.liveEffect (slots[i], sampleRate); lent != nullptr)
                {
                    state->effects[t].push_back (std::move (lent));
                    continue;
                }

            if (auto made = takeAhead (factories, slots[i], sampleRate, song.bpm); made != nullptr) // (round 192b)
            {
                state->effects[t].push_back (std::move (made));
                continue;
            }

            // FL's Patcher (REA_rodada141): same structure keeps the running graph (it takes the values)
            if (kind == EffectKind::patcher)
            {
                const auto* old = previous != nullptr && pt < previous->effects.size() && pi < previous->effects[pt].size()
                                          && pi < previous->song.mixer[pt].effects.size() && previous->song.mixer[pt].effects[pi].kind == kind
                                      ? previous->effects[pt][pi].get()
                                      : nullptr;
                if (old != nullptr && previous->sampleRate == sampleRate
                    && patcher::sameStructure (previous->song.mixer[pt].effects[pi].patcher, slots[i].patcher) && ! rebuildsInside (factories, slots[i].patcher)
                    && patcher::acceptValues (previous->effects[pt][pi].get(), slots[i]))
                {
                    state->effects[t].push_back (previous->effects[pt][pi]);
                    continue;
                }
                const auto* kept = (old != nullptr && previous->sampleRate != sampleRate && hostsPlugins (slots[i].patcher)) || rebuildsInside (factories, slots[i].patcher)
                                       ? nullptr
                                       : old;
                std::shared_ptr<Effect> effect = patcher::makeEffect (slots[i], sampleRate, patcherFactories (sampleRate, song.bpm, factories), kept);
                effect->prepare (sampleRate);
                state->effects[t].push_back (std::move (effect));
                continue;
            }

            state->effects[t].push_back (buildEffect (slots[i], sampleRate, factories));
        }
    }

    // round 190zk (audit M-pdcReplan 31f7b4, issue #427): which previous insert each insert is (its runtime tag), and which
    // previous slot each slot is (as made above): buildPdc and the renderer keep an insert's lines and state by these
    {
        const auto trackOrigin = matchByInstance (song.mixer.vec(), previous != nullptr ? &previous->song.mixer.vec() : nullptr,
                                                  previous != nullptr ? previous->song.mixer.size() : 0);
        state->trackFrom.assign (trackOrigin.begin(), trackOrigin.end());
        state->slotFrom.assign (song.mixer.size(), {});
        for (std::size_t t = 0; t < song.mixer.size() && t < slotOrigin.size(); ++t)
            for (const auto& [pt, pi] : slotOrigin[t])
                state->slotFrom[t].emplace_back ((int) pt, (int) pi);
        if (previous != nullptr)
        {
            state->tracksMoved = previous->song.mixer.size() != trackOrigin.size();
            for (std::size_t t = 0; t < trackOrigin.size(); ++t)
                state->tracksMoved = state->tracksMoved || trackOrigin[t] != (long) t;
            for (std::size_t t = 0; t < state->slotFrom.size(); ++t)
                for (std::size_t i = 0; i < state->slotFrom[t].size(); ++i)
                    state->tracksMoved = state->tracksMoved || state->slotFrom[t][i] != std::pair { (int) t, (int) i };
        }
    }

    // Issue #109: a hosted plugin's side input is on only while its slot has a sidechain source (the same test as
    // setSidechain below); a running plugin keeps its instance and state
    for (std::size_t t = 0; t < state->effects.size() && t < song.mixer.size(); ++t)
        for (std::size_t i = 0; i < state->effects[t].size() && i < song.mixer[t].effects.size(); ++i)
            if (song.mixer[t].effects[i].kind == EffectKind::plugin && state->effects[t][i] != nullptr)
            {
                const auto source = song.mixer[t].effects[i].sidechain;
                // (round 189j: with its Connections set, input 2 is fed unless inactive — its own input by default)
                const auto connections = lynx::slotConnections (song, (int) t, song.mixer[t].effects[i]);
                state->effects[t][i]->setConnections (connections);
                state->effects[t][i]->setSideInputActive ((source >= 0 && source != (int) t && source < (int) song.mixer.size())
                                                          || (connections.routed && connections.sideSource != -2));
            }

    // FL's Channel Rack looping (round 165f-rack): the looping channels' repeats are written out as notes here, so
    // playback, the Playlist's pattern clips and export all play them without any cost on the audio thread
    // FL's legacy Pattern Blocks (round 170f): plain pattern clips from here on (playback, export, song length)
    patternblocks::expandSong (writable);
    channelloops::expandSong (writable);
    state->song = std::move (writable);
    const auto tailStarted = std::chrono::steady_clock::now();

    // scheduling: notes sorted by start (order among notes on the same tick is preserved). Rollup 0.1.32 step 1: a pattern
    // already in that order (the editors keep it: Pattern::sortNotes) is left as it is — the same order a stable sort gives,
    // without moving every note; round 190pm's ratchet / Condition fields made a Note 104 bytes (88 before), and the moves
    // cost Live's Patience +13 % instructions per edit snapshot
    const auto byStart = [] (const Note& a, const Note& b) { return a.start < b.start; };
    for (auto& p : state->song.patterns)
        if (const auto& notes = std::as_const (p.notes); ! std::is_sorted (notes.begin(), notes.end(), byStart)) // (round 190sz: a
            std::stable_sort (p.notes.begin(), p.notes.end(), byStart); // read through a non-const view would copy a shared list)
    state->schedule = makeScheduleIndex (state->song);
    state->performanceZone = perf::zoneClips (state->song);
    if (factories.clipLauncher != nullptr && state->song.clipGrid)
    {
        state->clipLauncher = factories.clipLauncher;
        state->gridIndex = launcher::makeIndex (*state->song.clipGrid);
    }
    state->launchers = ! state->performanceZone.empty() || state->clipLauncher != nullptr;
    state->sampleRate = sampleRate;
    state->builtOffline = offlineRendering();
    state->buildMidiRoutes();
    state->buildAutomationTables (previous);
    {
        const loadtrace::Scope timing ("pdc");
        state->lowLatencyTracks = factories.lowLatencyTracks; // (round 190aq; empty in exports)
        state->pdcCurrentSource = factories.currentSource; // (round 190my)
        state->movePdcLines = factories.movePdcLines; // (round 190qh)
        state->buildPdc (previous);
        state->deltaUnits = factories.deltaUnits; // (round 190zs, #524: the live engine's Delta listen; empty in exports)
        state->buildDelta (previous);
    }
    state->buildMixerGraph();

    const auto& channels = state->song.channels;
    state->cutTargets.assign (channels.size(), {});
    state->arpeggiators.assign (channels.size(), nullptr);

    for (std::size_t c = 0; c < channels.size(); ++c)
        if (channels[c].arp.enabled())
            state->arpeggiators[c] = previous != nullptr && channelOrigin[c] >= 0 && (std::size_t) channelOrigin[c] < previous->arpeggiators.size()
                                             && previous->arpeggiators[(std::size_t) channelOrigin[c]] != nullptr
                                         ? previous->arpeggiators[(std::size_t) channelOrigin[c]]
                                         : std::make_shared<Arpeggiator>();

    state->echoes.assign (channels.size(), nullptr);
    for (std::size_t c = 0; c < channels.size(); ++c)
        if (channels[c].misc.echo.enabled())
            state->echoes[c] = previous != nullptr && channelOrigin[c] >= 0 && (std::size_t) channelOrigin[c] < previous->echoes.size()
                                       && previous->echoes[(std::size_t) channelOrigin[c]] != nullptr
                                   ? previous->echoes[(std::size_t) channelOrigin[c]]
                                   : std::make_shared<channelmisc::NoteEcho>();

    // FL's cut groups cut its Sampler / audio clip channels (REA_rodada167h) but not its plugin generators: Kepler
    // keeps sounding when its group cuts it (REA_rodada165g-flbeta165k §3), and so do the 26 FL generators of
    // REA_rodada170i3 §2 (FL's renders with and without "cut itself" are the same; Ogun's tail in 169l's project).
    // Nor its wrapped third-party plugins (issue #143, REA_rodada190x): Surge XT (VST3) renders the same in FL with
    // and without "cut itself" — the group FL's default template gives every new channel (0x84 = 0x10001) — while
    // LYNX's choke, landing after the note on at the same sample, ended every note as it started: silent channels.
    // Round 191g (ChannelDef::engineRev 28; 191g-B's B-Patcher:2.0 finding): a Patcher is one of FL's plugin generators,
    // so its group does not cut it either (FL's "Patcher (generator)" render test: the default group 0x10001 left on, a
    // new note cut the old Sytrus voice's release, a ~415-sample residual per note change, -50.2 dB; uncut -89.6 dB).
    const auto flCutsIt = [] (InstrumentKind k, int rev) {
        if (k == InstrumentKind::patcher && rev >= 28)
            return false;
        switch (k)
        {
            case InstrumentKind::sakura: case InstrumentKind::drumpad: case InstrumentKind::boobass:
            case InstrumentKind::drumsynth: case InstrumentKind::harmless: case InstrumentKind::sytrus:
            case InstrumentKind::harmor: case InstrumentKind::gms: case InstrumentKind::morphine:
            case InstrumentKind::ogun: case InstrumentKind::minisynth: case InstrumentKind::dx10:
            case InstrumentKind::kepler: case InstrumentKind::keplerExo: case InstrumentKind::poizone:
            case InstrumentKind::fruitkick: case InstrumentKind::bassdrum: case InstrumentKind::toxic:
            case InstrumentKind::threeosc: case InstrumentKind::autogun: case InstrumentKind::transistorbass:
            case InstrumentKind::simsynth: case InstrumentKind::plucked: case InstrumentKind::beepmap:
            case InstrumentKind::sawer: case InstrumentKind::flkeys: case InstrumentKind::granulizer:
            case InstrumentKind::drumaxx: case InstrumentKind::slayer: case InstrumentKind::directwave:
            case InstrumentKind::wavetraveller: case InstrumentKind::slicex:
            case InstrumentKind::fpc: // (its pads have their own cut groups, inside)
            case InstrumentKind::plugin:
                return false;
            default:
                return true;
        }
    };
    for (std::size_t c = 0; c < channels.size(); ++c)
        if (channels[c].cutGroup > 0)
            for (std::size_t d = 0; d < channels.size(); ++d)
                if (channels[d].cutBy == channels[c].cutGroup && flCutsIt (channels[d].instrument, channels[d].engineRev)
                    && ! (d == c && channels[c].cutOthersOnly)) // (round 190fe: FLM's groups spare the pad that plays)
                {
                    state->cutTargets[c].push_back ((int) d);
                    state->hasCutGroups = true;
                }
    state->hasLayers = std::any_of (channels.begin(), channels.end(), [] (const ChannelDef& c) {
        return c.instrument == InstrumentKind::layer && ! c.layer.children.empty();
    });
    state->hasVelocityFx = std::any_of (channels.begin(), channels.end(), [] (const ChannelDef& c) { return velfx::active (c.velocityFx); });
    const auto audible = state->song.soloAudible();
    state->mixerAudible.assign (audible.begin(), audible.end());
    state->applyVcas();
    state->buildSlotPlans(); // (round 190gp: last, from the song as it now is)
    state->buildUnitSplit(); // (round 190zu-A: the automation's law; after the bindings and the routes)
    loadtrace::add ("rack_schedule_graph", loadtrace::msSince (tailStarted));
    return state;
}

void RackState::applyVcas()
{
    // VCA faders (round 177a): a muted VCA silences its members; the chains let the audio thread multiply the gains
    vcaChains.clear();
    if (song.vcas.empty())
        return;
    vcaChains.assign (song.mixer.size(), {});
    for (int t = 1; t < (int) song.mixer.size(); ++t)
    {
        vcaChains[(std::size_t) t] = mixerops::vcasOf (song, t);
        if (mixerops::vcaMuted (song, t) && (std::size_t) t < mixerAudible.size())
            mixerAudible[(std::size_t) t] = 0;
    }
}

void RackState::buildMixerGraph()
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    mixerOrder = song.mixerOrder();
    currentTrack = mixerops::currentTrack (song); // (round 190mv: FL's Current track runs inside its source's processing)
    if (currentTrack > 0)
        mixerOrder.erase (std::remove (mixerOrder.begin(), mixerOrder.end(), currentTrack), mixerOrder.end());
    const auto audible = song.soloAudible();
    mixerAudible.assign (audible.begin(), audible.end());
    applyVcas();

    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    mixerInputs.assign ((std::size_t) tracks, {});
    // issue #289 (round 190ya): the N-channel Master's layout and the routes into its channels (none in a stereo song)
    masterChannels = surround::layoutOf (song.masterChannels);
    bedInputs.clear();
    masterBusFirst = song.mixer.empty() || song.mixer[0].outputChannel == outputDefault ? 0 : song.mixer[0].outputChannel;
    sendTaps.clear();
    slotTap.assign ((std::size_t) tracks, {});
    preTap.assign ((std::size_t) tracks, -1);
    std::vector<int> depth ((std::size_t) tracks, 0);

    // the hosted effects' Connections (round 189j): an input 1 taken from another insert orders it like a sidechain
    slotConnections.assign ((std::size_t) tracks, {});
    for (int t = 1; t < tracks; ++t)
    {
        const auto& effects = song.mixer[(std::size_t) t].effects;
        for (std::size_t i = 0; i < effects.size(); ++i)
            if (auto c = lynx::slotConnections (song, t, effects[i]); c.routed)
            {
                slotConnections[(std::size_t) t].resize (effects.size());
                slotConnections[(std::size_t) t][i] = c;
            }
    }
    auto sourceOf = [this, tracks] (int t, std::size_t i, bool side) {
        const auto& list = slotConnections[(std::size_t) t];
        const auto source = i < list.size() ? (side ? list[i].sideSource : list[i].mainSource) : -1;
        return source > 0 && source < tracks && source != t ? source : -1;
    };

    // who listens to each track via sidechain (the source goes in an earlier layer)
    std::vector<std::vector<int>> sidechainListeners ((std::size_t) tracks);
    for (int t = 1; t < tracks; ++t)
    {
        const auto& effects = song.mixer[(std::size_t) t].effects;
        for (std::size_t i = 0; i < effects.size(); ++i)
            for (const auto source : { effects[i].sidechain, effects[i].sidechain2, sourceOf (t, i, false), sourceOf (t, i, true) })
                if (source > 0 && source < tracks && source != t)
                    sidechainListeners[(std::size_t) source].push_back (t);
    }

    for (auto t : mixerOrder) // sources before destinations: the depth is already computed
    {
        const auto& track = song.mixer[(std::size_t) t];

        for (const auto listener : sidechainListeners[(std::size_t) t])
            depth[(std::size_t) listener] = std::max (depth[(std::size_t) listener], depth[(std::size_t) t] + 1);

        // a route whose level knob is automated (issue #12)
        auto routeAuto = [this, t] (int to) {
            for (const auto& r : routeAutos)
                if (r.from == t && r.to == to)
                    return r.slot;
            return -1;
        };

        if (track.toMaster)
        {
            const MixerInput in { t, 0, track.masterLevel, -1, routeAuto (0) };
            if (const auto bed = masterBedRoute (track, masterChannels); bed.first >= 0) // (issue #289, round 190ya)
                bedInputs.push_back ({ in, bed.first, bed.second });
            else
                mixerInputs[0].push_back (in);
        }

        for (std::size_t k = 0; k < track.sends.size(); ++k)
        {
            const auto& send = track.sends[k];
            const auto automation = send.target > 0 ? routeAuto (send.target) : -1;

            // (a send at 0 is left out, unless an automation brings it up)
            if (send.target > 0 && send.target < tracks && send.target != t && (send.level > 0.0f || automation >= 0))
            {
                // a pre-fader send (round 190aq) pulls the insert's pre-fader tap, made on its first such send
                auto tap = -1;
                if (send.pre)
                {
                    if (preTap[(std::size_t) t] < 0 && (int) sendTaps.size() < maxSendTaps)
                    {
                        preTap[(std::size_t) t] = (int) sendTaps.size();
                        sendTaps.push_back ({ t, -1, 0 });
                    }
                    tap = preTap[(std::size_t) t];
                }
                mixerInputs[(std::size_t) send.target].push_back ({ t, (int) k + 1, send.level, tap, automation, tap >= 0 });
                depth[(std::size_t) send.target] = std::max (depth[(std::size_t) send.target], depth[(std::size_t) t] + 1);
            }
        }

        // Fruity Send slots: their own signal, delay lines after the sends' (PdcPlan::sendDelay)
        const auto taps = fruitySendsOf (song, t);
        for (std::size_t j = 0; j < taps.size(); ++j)
        {
            const auto slot = taps[j].slot, target = taps[j].target;
            if ((int) sendTaps.size() >= maxSendTaps)
                break;
            if ((std::size_t) t >= slotTap.size())
                slotTap.resize ((std::size_t) t + 1);
            // (two entries per slot: its outputs 0 and 1, the Transmitter's transient / sustain sends)
            const auto key = (std::size_t) slot * maxSlotSends + (std::size_t) taps[j].output;
            if (key >= slotTap[(std::size_t) t].size())
                slotTap[(std::size_t) t].resize (key + 1, -1);
            slotTap[(std::size_t) t][key] = (int) sendTaps.size();
            if (target == 0 && (std::size_t) slot < track.effects.size() && track.effects[(std::size_t) slot].kind == EffectKind::surroundPanner)
                // issue #289 (round 190ya): a Surround Panner's output k feeds Master channel k (its feed is on both sides)
                bedInputs.push_back ({ { t, (int) (1 + track.sends.size() + j), 1.0f, (int) sendTaps.size() }, taps[j].output, OutputMode::monoLeft });
            else
                mixerInputs[(std::size_t) target].push_back ({ t, (int) (1 + track.sends.size() + j), 1.0f, (int) sendTaps.size() });
            sendTaps.push_back ({ t, slot, target });
            depth[(std::size_t) target] = std::max (depth[(std::size_t) target], depth[(std::size_t) t] + 1);
        }
    }

    buildSideTaps(); // (round 190zu-C: after the sends' taps, so an old song's tap numbers stay as they were)

    mixerLayers.clear();

    for (auto t : mixerOrder)
    {
        const auto d = (std::size_t) depth[(std::size_t) t];

        if (mixerLayers.size() <= d)
            mixerLayers.resize (d + 1);

        mixerLayers[d].push_back (t);
    }

    // splitting across threads costs a few microseconds per block; only worth it with plugins or many channels
    const auto plugins = std::count_if (song.channels.begin(), song.channels.end(),
                                        [] (const ChannelDef& c) { return c.instrument == InstrumentKind::plugin; });
    auto pluginEffects = 0;
    for (const auto& t : song.mixer)
        pluginEffects += (int) std::count_if (t.effects.begin(), t.effects.end(), [] (const EffectSlot& e) { return e.kind == EffectKind::plugin; });

    parallel = plugins + pluginEffects >= 2 || song.channels.size() >= 24;

    // plugins whose "Allow threaded processing" is off pin their channel / insert to the audio thread
    threadedChannels.clear();
    audioThreadChannels.clear();
    for (int c = 0; c < (int) song.channels.size(); ++c)
    {
        const auto& ch = song.channels[(std::size_t) c];
        // (and a generator Patcher holding a Hardware Insert, round 165c: the device-output buses are not shared between threads)
        const auto pinned = (ch.instrument == InstrumentKind::plugin && ! ch.plugin.threaded)
                            || (ch.instrument == InstrumentKind::patcher && patcher::usesHardwareIo (ch.patcher));
        (pinned ? audioThreadChannels : threadedChannels).push_back (c);
    }
    threadedLayers.assign (mixerLayers.size(), {});
    audioThreadLayers.assign (mixerLayers.size(), {});
    for (std::size_t d = 0; d < mixerLayers.size(); ++d)
        for (const auto t : mixerLayers[d])
        {
            const auto& effects = song.mixer[(std::size_t) t].effects;
            // (and the hardware inserts, round 164d: the device-output buses they write are not shared between threads)
            const auto pinned = ! song.mixer[(std::size_t) t].threaded || std::any_of (effects.begin(), effects.end(),
                                             [] (const EffectSlot& e) {
                                                 return (e.kind == EffectKind::plugin && ! e.plugin.threaded) || e.kind == EffectKind::hardwareInsert
                                                        || (e.kind == EffectKind::patcher && patcher::usesHardwareIo (e.patcher)); // (round 165c)
                                             });
            (pinned ? audioThreadLayers : threadedLayers)[d].push_back (t);
        }

    buildTaskGraph (depth);
}

void RackState::buildTaskGraph (const std::vector<int>& depth)
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    graphChannels = std::min<int> ((int) song.channels.size(), RackRenderer::maxChannels);
    trackChannels.assign ((std::size_t) tracks, {});
    for (int c = 0; c < graphChannels; ++c)
        trackChannels[(std::size_t) std::clamp (song.channels[(std::size_t) c].mixerTrack, 0, tracks - 1)].push_back (c);

    graphOk = false;
    graphIndegree.clear();
    graphNextStart.clear();
    graphNext.clear();
    graphRoots.clear();

    const auto pinned = ! audioThreadChannels.empty()
                     || std::any_of (audioThreadLayers.begin(), audioThreadLayers.end(), [] (const std::vector<int>& l) { return ! l.empty(); });
    if (pinned || currentTrack > 0) // (round 190mv: with FL's Current track, the layers run the mixer)
        return;

    const auto tasks = graphChannels + tracks - 1;
    const auto trackTask = [this] (int t) { return graphChannels + t - 1; };
    std::vector<std::vector<int>> next ((std::size_t) tasks);
    auto ok = true;
    auto edge = [&] (int from, int to) {
        // the layers run a source in an earlier layer than its destination; a cycle breaks that (the layered path
        // then reads the source before it ran): keep the layers for such a mixer
        if (depth[(std::size_t) to] <= depth[(std::size_t) from])
            ok = false;
        next[(std::size_t) trackTask (from)].push_back (trackTask (to));
    };

    for (int c = 0; c < graphChannels; ++c)
        if (const auto t = std::clamp (song.channels[(std::size_t) c].mixerTrack, 0, tracks - 1); t > 0)
            next[(std::size_t) c].push_back (trackTask (t));
    for (int t = 1; t < tracks; ++t)
    {
        for (const auto& in : mixerInputs[(std::size_t) t])
            if (in.source > 0 && in.source < tracks && in.source != t)
                edge (in.source, t);
        const auto& effects = song.mixer[(std::size_t) t].effects;
        const auto& connections = slotConnections[(std::size_t) t];
        for (std::size_t i = 0; i < effects.size(); ++i)
            for (const auto source : { effects[i].sidechain, effects[i].sidechain2, i < connections.size() ? connections[i].mainSource : -1,
                                       i < connections.size() ? connections[i].sideSource : -1 })
                if (source > 0 && source < tracks && source != t)
                    edge (source, t);
    }
    if (! ok)
        return;

    graphIndegree.assign ((std::size_t) tasks, 0);
    graphNextStart.assign ((std::size_t) tasks + 1, 0);
    for (int i = 0; i < tasks; ++i)
    {
        auto& n = next[(std::size_t) i];
        std::sort (n.begin(), n.end());
        n.erase (std::unique (n.begin(), n.end()), n.end());
        graphNextStart[(std::size_t) i + 1] = graphNextStart[(std::size_t) i] + (int) n.size();
        for (const auto j : n)
        {
            graphNext.push_back (j);
            ++graphIndegree[(std::size_t) j];
        }
    }
    // the channels first (they are most of the work and every insert waits for some of them), then the inserts
    // nothing feeds
    for (int i = 0; i < tasks; ++i)
        if (graphIndegree[(std::size_t) i] == 0)
            graphRoots.push_back (i);
    // serial chains (round 190gq): an insert whose only successor is an insert fed by nothing else runs that insert
    // itself. Only insert → insert links: a channel fused with its insert made the graph run depth-first, so the other
    // channels (the roots, most of the work) started later (measured: Exoplanet's overruns doubled)
    graphFused.assign ((std::size_t) tasks, -1);
    graphFusedCount = 0;
    if (std::getenv ("LYNX_CHAINS") == nullptr || std::atoi (std::getenv ("LYNX_CHAINS")) != 0)
        for (int i = graphChannels; i < tasks; ++i)
            if (graphNextStart[(std::size_t) i + 1] - graphNextStart[(std::size_t) i] == 1)
                if (const auto j = graphNext[(std::size_t) graphNextStart[(std::size_t) i]]; graphIndegree[(std::size_t) j] == 1)
                {
                    graphFused[(std::size_t) i] = j;
                    ++graphFusedCount;
                }
    graphOk = true;
}

namespace
{
// Every unit's latency in the order of RackState::latencies (instruments, then each insert's slots); `take (value)`
// returns false to stop early (round 190of: shared by currentLatencies and latenciesDiffer)
template <typename Take>
void eachLatency (const RackState& state, Take&& take)
{
    // a hosted plugin's latency set by hand in its wrapper settings (round 149) replaces what it reports
    auto manual = [&state] (const PluginRef& ref, int reported) {
        return ref.latencyOverrideMs >= 0.0f ? (int) std::lround (ref.latencyOverrideMs * 0.001 * state.sampleRate) : reported;
    };
    const auto& song = state.song;
    for (std::size_t c = 0; c < state.instruments.size(); ++c)
    {
        const auto reported = state.instruments[c]->latencySamples();
        if (! take (c < song.channels.size() && song.channels[c].instrument == InstrumentKind::plugin ? manual (song.channels[c].plugin, reported) : reported))
            return;
    }

    for (std::size_t t = 0; t < state.effects.size(); ++t)
        for (std::size_t s = 0; s < state.effects[t].size(); ++s)
        {
            if (lowlatency::bypassed (state.lowLatencySlots, (int) t, (int) s)) // (round 190aq: bypassed, nothing to compensate)
            {
                if (! take (0))
                    return;
                continue;
            }
            const auto reported = state.effects[t][s]->latencySamples();
            const auto* slot = t < song.mixer.size() && s < song.mixer[t].effects.size() ? &song.mixer[t].effects[s] : nullptr;
            if (! take (slot != nullptr && slot->kind == EffectKind::plugin ? manual (slot->plugin, reported) : reported))
                return;
        }
}
} // namespace

std::vector<int> RackState::currentLatencies() const
{
    std::vector<int> out;
    eachLatency (*this, [&out] (int latency) {
        out.push_back (latency);
        return true;
    });
    return out;
}

bool RackState::latenciesDiffer (const std::vector<int>& known) const
{
    std::size_t at = 0;
    auto differ = false;
    eachLatency (*this, [&] (int latency) {
        differ = at >= known.size() || known[at] != latency;
        ++at;
        return ! differ;
    });
    return differ || at != known.size();
}

void RackState::buildDelta (const RackState* previous)
{
    deltaSlots.clear();
    deltaStages.clear();
    if (deltaUnits.empty())
        return;
    // the plan's latency of each slot (as buildPdc counted it: the wrapper's override, a low-latency bypass as 0)
    std::size_t at = instruments.size();
    for (std::size_t t = 0; t < effects.size(); ++t)
        for (std::size_t s = 0; s < effects[t].size(); ++s, ++at)
        {
            const auto* unit = effects[t][s].get();
            if (unit == nullptr || s >= (std::size_t) maxEffectSlots
                || std::find (deltaUnits.begin(), deltaUnits.end(), unit) == deltaUnits.end())
                continue;
            const auto latency = at < latencies.size() ? std::max (0, latencies[at]) : 0;
            if (deltaSlots.empty())
            {
                deltaSlots.assign (effects.size(), 0);
                deltaStages.assign (effects.size() * (std::size_t) maxEffectSlots, nullptr);
            }
            deltaSlots[t] = (lowlatency::SlotMask) (deltaSlots[t] | (std::uint32_t { 1 } << s));
            // the same unit with the same latency keeps its stage (and the input it holds): no click on an unrelated edit
            std::shared_ptr<DeltaStage> kept;
            if (previous != nullptr)
                for (const auto& stage : previous->deltaStages)
                    if (stage != nullptr && stage->unit == unit && stage->latency == latency)
                        kept = stage;
            if (kept == nullptr)
            {
                kept = std::make_shared<DeltaStage>();
                kept->unit = unit;
                kept->latency = latency;
                if (latency > 0)
                    kept->delay = std::make_shared<DelayLine> (latency);
            }
            deltaStages[t * (std::size_t) maxEffectSlots + s] = std::move (kept);
        }
}

void RackState::buildPdc (const RackState* previous)
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    // "Low latency while recording" (round 190aq): on the engine's live inserts, the active slots with a latency are
    // bypassed; the plan below is made without them
    lowLatencySlots.clear();
    lowLatencySaved.clear();
    if (! lowLatencyTracks.empty())
    {
        const auto all = currentLatencies(); // (no slot bypassed yet: the real latencies)
        std::vector<lowlatency::SlotMask> masks (effects.size(), 0);
        std::vector<std::vector<int>> saved (effects.size());
        auto next = all.begin() + (std::ptrdiff_t) instruments.size();
        auto any = false;
        for (std::size_t t = 0; t < effects.size(); ++t)
        {
            saved[t].assign (effects[t].size(), 0);
            for (std::size_t s = 0; s < effects[t].size(); ++s)
            {
                const auto latency = *next++;
                if (t < lowLatencyTracks.size() && lowLatencyTracks[t] != 0 && s < (std::size_t) maxEffectSlots && latency > 0 && t < song.mixer.size()
                    && s < song.mixer[t].effects.size() && song.slotActive (song.mixer[t], song.mixer[t].effects[s]))
                {
                    masks[t] = (lowlatency::SlotMask) (masks[t] | (std::uint32_t { 1 } << s));
                    saved[t][s] = latency;
                    any = true;
                }
            }
        }
        if (any)
        {
            lowLatencySlots = std::move (masks);
            lowLatencySaved = std::move (saved);
        }
    }

    latencies = currentLatencies();
    if (pdcbench::off.load (std::memory_order_relaxed)) // (round 190yk: perfbench --nopdc)
        std::fill (latencies.begin(), latencies.end(), 0);

    std::vector<int> channelLatency (latencies.begin(), latencies.begin() + (std::ptrdiff_t) instruments.size());
    std::vector<std::vector<int>> slotLatency (effects.size());
    auto next = latencies.begin() + (std::ptrdiff_t) instruments.size();

    for (std::size_t t = 0; t < effects.size(); ++t) // (round 191f: each insert's list made at its size, not grown slot by slot)
    {
        slotLatency[t].assign (next, next + (std::ptrdiff_t) effects[t].size());
        next += (std::ptrdiff_t) effects[t].size();
    }

    pdc = computePdc (song, channelLatency, slotLatency, sampleRate, pdcCurrentSource);

    // reuses lines of the same length: editing the song must not click the audio
    // Round 190qh (D2-MX9, FL: a switched-off slot's latency leaves the PDC at once): a live edit that changes an edge's
    // delay (a slot switched off or on, a plugin's new latency) moves the edge's line to the new delay with a short
    // crossfade (DelayLine's second constructor, switchFadeSamples) instead of starting a new one from silence, which
    // cut the audio for the new delay's length. Only for the same edge (`same`) and in the live engine (movePdcLines): a
    // first build and every build of an export or a render make their lines as before.
    const auto fade = switchFadeSamples (sampleRate);
    const auto live = previous != nullptr && movePdcLines;
    auto line = [live, fade] (int length, const std::shared_ptr<DelayLine>* old, bool same = true) -> std::shared_ptr<DelayLine> {
        const auto* before = old != nullptr ? old->get() : nullptr;
        if (before != nullptr && length > 0 && before->length() == length)
        {
            (*old)->dropPrevious(); // (a move it made is long over: the line before it can go)
            return *old;
        }
        if (! live || ! same)
            return length > 0 ? std::make_shared<DelayLine> (length) : nullptr;
        if (length <= 0) // no delay any more: the old one fades out (nothing to do once a line already passes the audio)
            return before == nullptr || (before->length() == 0 && before->settled()) ? nullptr
                                                                                      : std::make_shared<DelayLine> (0, *old, before->length(), fade);
        return std::make_shared<DelayLine> (length, before != nullptr ? *old : nullptr, before != nullptr ? before->length() : 0, fade);
    };
    // (round 190qh) the edges of the snapshot before are the same edges here: the same channel, the same insert with the
    // same routes. Round 190zk (audit M-pdcReplan 31f7b4, issue #427): found by identity (channelFrom, trackFrom), not by
    // number: a channel or an insert put in, removed or moved before them leaves every other unit's lines as they are (by
    // number, every later unit's line was made anew, from silence, or another unit's line of the same length was taken)
    const auto* was = previous != nullptr ? &previous->song : nullptr;
    auto trackWas = [&] (int t) -> int {
        return was != nullptr && t >= 0 && (std::size_t) t < trackFrom.size() ? trackFrom[(std::size_t) t] : -1;
    };
    auto channelWas = [&] (std::size_t c) -> int {
        return was != nullptr && c < channelFrom.size() && channelFrom[c] >= 0 && (std::size_t) channelFrom[c] < was->channels.size()
                   ? channelFrom[c]
                   : -1;
    };
    // (an insert number as the snapshot before had it: an insert's own number there; a number outside the mixer as it is)
    auto numberWas = [&] (int t) -> int { return t >= 0 && (std::size_t) t < trackFrom.size() ? trackFrom[(std::size_t) t] : t; };
    auto sameChannel = [&] (std::size_t c) {
        const auto p = channelWas (c);
        return p >= 0 && c < song.channels.size() && was->channels[(std::size_t) p].uid == song.channels[c].uid
               && was->channels[(std::size_t) p].mixerTrack == numberWas (song.channels[c].mixerTrack);
    };
    auto sameTrack = [&] (std::size_t t) {
        const auto p = trackWas ((int) t);
        if (p < 0 || (std::size_t) p >= was->mixer.size() || t >= song.mixer.size())
            return false;
        const auto& a = was->mixer[(std::size_t) p];
        const auto& b = song.mixer[t];
        if (a.name != b.name || a.toMaster != b.toMaster || a.sends.size() != b.sends.size())
            return false;
        for (std::size_t i = 0; i < a.sends.size(); ++i)
            if (a.sends[i].target != numberWas (b.sends[i].target))
                return false;
        return true;
    };

    // round 190bu: the inserts with a chain Blend under 100 % get their dry path, as late as their active slots make
    // the chain (the slots' own latencies, whatever the PDC setting: both paths are inside the insert)
    chainBlends.assign (song.mixer.size(), nullptr);
    for (std::size_t t = 0; t < song.mixer.size() && t < slotLatency.size(); ++t)
    {
        const auto& track = song.mixer[t];
        // round 190dg: a one-knob slot's table is made here, on this thread, not first by the renderer's glide
        for (const auto& slot : track.effects)
            if (slot.goal != 0)
                goals::defaultAmount (slot.goal);
        const auto pt = trackWas ((int) t); // (round 190zk: the insert it was)
        const auto* before = pt >= 0 && (std::size_t) pt < previous->chainBlends.size() ? previous->chainBlends[(std::size_t) pt].get() : nullptr;
        // (a first build — an export, a render, a test — starts at its Blend; a live one from where the audio was: no
        // stage before = 100 %)
        const auto lastWet = before != nullptr ? before->lastWet.load (std::memory_order_relaxed)
                             : previous == nullptr ? std::clamp (track.chainBlend, 0.0f, 1.0f) : 1.0f;
        // (at 100 % no stage, unless the audio is still on its way back from a lower Blend: one more chunk ramps it up)
        if (track.effects.empty() || (track.chainBlend >= 1.0f && lastWet >= 1.0f))
            continue;
        int latency = 0;
        for (std::size_t s = 0; s < track.effects.size() && s < slotLatency[t].size(); ++s)
            if (song.slotActive (track, track.effects[s]) && track.effects[s].mix > 0.0f)
                latency += std::max (0, slotLatency[t][s]);
        if (before != nullptr && before->latency == latency)
        {
            chainBlends[t] = previous->chainBlends[(std::size_t) pt];
            continue;
        }
        auto stage = std::make_shared<ChainBlendStage>();
        stage->latency = latency;
        stage->lastWet.store (lastWet, std::memory_order_relaxed);
        stage->warmup = previous != nullptr ? latency : 0;
        if (latency > 0)
            stage->delay = std::make_shared<DelayLine> (latency);
        chainBlends[t] = std::move (stage);
    }

    channelDelays.resize (pdc.channelDelay.size());

    for (std::size_t c = 0; c < pdc.channelDelay.size(); ++c)
        channelDelays[c] = line (pdc.channelDelay[c],
                                 channelWas (c) >= 0 && (std::size_t) channelWas (c) < previous->channelDelays.size()
                                     ? &previous->channelDelays[(std::size_t) channelWas (c)]
                                     : nullptr,
                                 sameChannel (c));

    sendDelays.resize (pdc.sendDelay.size());

    for (std::size_t t = 0; t < pdc.sendDelay.size(); ++t)
    {
        sendDelays[t].resize (pdc.sendDelay[t].size());

        for (std::size_t k = 0; k < pdc.sendDelay[t].size(); ++k)
        {
            const std::shared_ptr<DelayLine>* old = nullptr;
            const auto pt = trackWas ((int) t); // (round 190zk: the insert it was)

            if (pt >= 0 && (std::size_t) pt < previous->sendDelays.size() && k < previous->sendDelays[(std::size_t) pt].size())
                old = &previous->sendDelays[(std::size_t) pt][k];

            sendDelays[t][k] = line (pdc.sendDelay[t][k], old,
                                     old != nullptr && sameTrack (t) && previous->sendDelays[(std::size_t) pt].size() == pdc.sendDelay[t].size());
        }
    }

    // round 190hq (B13): the slots' side inputs, delayed to their own input's lateness
    sideLines.assign (pdc.sideDelay.size(), {});
    for (std::size_t t = 0; t < pdc.sideDelay.size(); ++t)
    {
        sideLines[t].resize (pdc.sideDelay[t].size());
        for (std::size_t s = 0; s < pdc.sideDelay[t].size(); ++s)
            for (std::size_t k = 0; k < 4; ++k)
            {
                const auto length = pdc.sideDelay[t][s][k];
                if (length <= 0)
                    continue;
                const RackState::SideLine* old = nullptr;
                // (round 190zk: the slot it was, by identity)
                const auto from = previous != nullptr && t < slotFrom.size() && s < slotFrom[t].size() ? slotFrom[t][s] : std::pair { -1, -1 };
                const auto pt = (std::size_t) from.first, ps = (std::size_t) from.second;
                if (from.first >= 0 && from.second >= 0 && pt < previous->sideLines.size() && ps < previous->sideLines[pt].size())
                    old = previous->sideLines[pt][ps][k].get();
                if (old != nullptr && old->delay != nullptr && old->delay->length() == length)
                    sideLines[t][s][k] = previous->sideLines[pt][ps][k];
                else
                {
                    auto line = std::make_shared<SideLine>();
                    line->delay = std::make_shared<DelayLine> (length);
                    sideLines[t][s][k] = std::move (line);
                }
            }
    }

    // issue #289 (round 190ya): Master channels 3… skip the Master's effects: held back by their latency, one line per pair
    bedDelays.clear();
    masterChannels = surround::layoutOf (song.masterChannels); // (set again by buildMixerGraph, which runs after this)
    if (masterChannels > 2 && ! song.mixer.empty())
    {
        const auto chain = insertEffectsLatency (pdc, song, 0, sampleRate);
        for (int pair = 0; pair < (masterChannels - 2) / 2; ++pair)
        {
            const std::shared_ptr<DelayLine>* old = previous != nullptr && previous->masterChannels == masterChannels
                                                            && (std::size_t) pair < previous->bedDelays.size()
                                                        ? &previous->bedDelays[(std::size_t) pair]
                                                        : nullptr;
            bedDelays.push_back (line (chain, old));
        }
    }

    // inserts with a hardware output target: aligned with the Master's output (which waits for the longest path)
    hwRoutes.clear();
    for (std::size_t t = 1; t < song.mixer.size() && t < (std::size_t) maxMixerTracks; ++t)
    {
        const auto& track = song.mixer[t];
        if (track.outputChannel < 0 || track.outputChannel >= HardwareOutput::maxChannels)
            continue;
        // FL (FUN_010ffca0): only with "Compensate for master latency" on and the track not bypassed
        const auto compensated = track.compensateMasterLatency && track.latencyBypass != LatencyBypass::always;
        const auto length = compensated && t < pdc.outLat.size() ? std::max (0, pdc.total - pdc.outLat[t]) : 0;
        const std::shared_ptr<DelayLine>* old = nullptr;
        if (previous != nullptr)
            for (const auto& r : previous->hwRoutes)
                if (r.track == trackWas ((int) t) && r.track >= 0 && ! r.cue) // (round 190qh: not the same track's Cue route, whose line is its own; round 190zk: the insert it was)
                    old = &r.delay;
        hwRoutes.push_back ({ (int) t, track.outputChannel, track.outputMode, line (length, old, sameTrack (t)) });
    }
    // round 190nc (DL-110, Live's Cue mode): each cued track's output also to the Cue Out, lined up with Main (the routes
    // exist only while the Cue Out is separate from the Main Out; channels the device lacks are dropped by the callback)
    if (sessionmixer::cueActive (song, HardwareOutput::maxChannels))
    {
        const auto& cue = sessionmixer::cueOf (song);
        for (std::size_t t = 1; t < song.mixer.size() && t < (std::size_t) maxMixerTracks; ++t)
        {
            if (! song.mixer[t].cue)
                continue;
            const auto length = t < pdc.outLat.size() ? std::max (0, pdc.total - pdc.outLat[t]) : 0;
            const std::shared_ptr<DelayLine>* old = nullptr;
            if (previous != nullptr)
                for (const auto& r : previous->hwRoutes)
                    if (r.track == trackWas ((int) t) && r.track >= 0 && r.cue) // (round 190zk: the insert it was)
                        old = &r.delay;
            hwRoutes.push_back ({ (int) t, cue.out, cue.outMode, line (length, old, sameTrack (t)), true });
        }
    }

    bypassWhenIdle.assign (song.mixer.size(), 0);
    anyBypassWhenIdle = false;
    for (std::size_t t = 1; t < song.mixer.size(); ++t)
        if (song.mixer[t].latencyBypass == LatencyBypass::whenRecordingOrStopped)
            anyBypassWhenIdle = bypassWhenIdle[t] = 1;
}

void RackState::buildMidiRoutes()
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    const auto count = song.channels.size();
    midiTargets.assign (count, {});
    midiSources.assign (count, {});
    midiOutChannel.assign (count, -1);
    vfxChannels.clear();
    portEventChannels.clear();
    dashboardChannels.clear();
    mapNoteColour.assign (count, 0);
    vfxPort.assign (count, -1);
    hasMidiRoutes = false;
    midiOutTargets.assign (count, {});
    hasMidiOutputs = false;
    hardwareMidiPort.assign (count, -1);
    hardwareMidiChannels.clear();
    for (std::size_t c = 0; c < count && c < (std::size_t) RackRenderer::maxChannels; ++c) // (round 190jl)
        if (song.channels[c].instrument == InstrumentKind::plugin && song.channels[c].plugin.midiOutPort >= 0)
        {
            hardwareMidiPort[c] = std::min (song.channels[c].plugin.midiOutPort, 255);
            hardwareMidiChannels.push_back ((int) c);
        }
    for (std::size_t c = 0; c < count; ++c)
        if (song.channels[c].instrument == InstrumentKind::plugin && song.channels[c].plugin.midiOutPort >= 0)
            for (std::size_t t = 0; t < count; ++t)
                if (t != c && song.channels[t].instrument == InstrumentKind::plugin
                    && song.channels[t].plugin.midiInPort == song.channels[c].plugin.midiOutPort)
                {
                    midiOutTargets[c].push_back ((int) t);
                    hasMidiOutputs = true;
                }
    midiRoutesOut.assign (count, {});
    midiRoutesIn.assign (count, {});
    effectMidiRoutes.assign (count, {});
    hasEffectMidiRoutes = false;

    // the Patchers that take MIDI ports through their "From LYNX" pins (round 162)
    std::vector<std::vector<int>> channelPorts (count);
    for (std::size_t t = 0; t < count; ++t)
        if (song.channels[t].instrument == InstrumentKind::patcher)
            channelPorts[t] = patcher::midiInputPorts (song.channels[t].patcher);
    struct SlotPorts
    {
        int track, slot;
        std::vector<int> ports;
    };
    std::vector<SlotPorts> slotPorts;
    for (std::size_t t = 0; t < song.mixer.size(); ++t)
        for (std::size_t k = 0; k < song.mixer[t].effects.size(); ++k)
            if (const auto& fx = song.mixer[t].effects[k]; fx.kind == EffectKind::patcher)
            {
                if (auto ports = patcher::midiInputPorts (fx.patcher); ! ports.empty())
                    slotPorts.push_back ({ (int) t, (int) k, std::move (ports) });
            }
            else if (const auto port = effectMidiInPort (fx); port >= 0) // round 190ee: Gross Beat, Pitcher
                slotPorts.push_back ({ (int) t, (int) k, { port } });

    // source c sends on `port` with MIDI channel `midiChannel`: the plugins whose input port it is, the Patchers that
    // take that port
    // (a Patcher that takes the port may pass it on to "To LYNX" MIDI ports: those are sent on too, a few levels deep)
    bool portOnly = false; // (the routes sent next carry only what goes out on the port: a Patcher's VFX outputs)
    std::function<void (std::size_t, int, int, int)> send = [&] (std::size_t c, int port, int midiChannel, int depth) {
        auto passOn = [&] (const PatcherDoc& doc) {
            if (depth < 4)
                for (const auto& r : patcher::midiOutputsOf (doc, patchMidiPortPin (port)))
                    if (r.port != port)
                        send (c, r.port, r.midiChannel >= 0 ? r.midiChannel : midiChannel, depth + 1);
        };
        if (midiOutChannel[c] < 0)
            midiOutChannel[c] = midiChannel;
        for (std::size_t t = 0; t < count; ++t)
        {
            if (t == c)
                continue;
            const auto plugin = song.channels[t].instrument == InstrumentKind::plugin && song.channels[t].plugin.midiInPort == port;
            const auto patch = std::find (channelPorts[t].begin(), channelPorts[t].end(), port) != channelPorts[t].end();
            if (! plugin && ! patch)
                continue;
            if (std::any_of (midiRoutesOut[c].begin(), midiRoutesOut[c].end(), [&] (const MidiRoute& r) {
                    return r.other == (int) t && r.port == port && r.midiChannel == midiChannel;
                }))
                continue;
            midiRoutesOut[c].push_back ({ (int) t, port, midiChannel, portOnly });
            midiRoutesIn[t].push_back ({ (int) c, port, midiChannel, portOnly });
            if (std::find (midiSources[t].begin(), midiSources[t].end(), (int) c) == midiSources[t].end())
                midiSources[t].push_back ((int) c);
            if (plugin && ! portOnly && std::find (midiTargets[c].begin(), midiTargets[c].end(), (int) t) == midiTargets[c].end())
                midiTargets[c].push_back ((int) t); // (controls and program changes: the plugins)
            hasMidiRoutes = true;
            if (patch)
                passOn (song.channels[t].patcher);
        }
        for (const auto& s : slotPorts)
            if (std::find (s.ports.begin(), s.ports.end(), port) != s.ports.end()
                && std::none_of (effectMidiRoutes[c].begin(), effectMidiRoutes[c].end(), [&] (const EffectMidiRoute& r) {
                       return r.track == s.track && r.slot == s.slot && r.port == port && r.midiChannel == midiChannel;
                   }))
            {
                effectMidiRoutes[c].push_back ({ s.track, s.slot, port, midiChannel, portOnly });
                hasEffectMidiRoutes = true;
                if (const auto& fx = song.mixer[(std::size_t) s.track].effects[(std::size_t) s.slot]; fx.kind == EffectKind::patcher)
                    passOn (fx.patcher);
            }
    };

    for (std::size_t c = 0; c < count; ++c)
    {
        // a generator Patcher's "MIDI port N" outputs (REA_rodada141): its notes reach the plugins on those ports, as a
        // MIDI Out on MIDI channel 1 would send them (or on the channel of a MIDI Out node on the way, round 162)
        if (song.channels[c].instrument == InstrumentKind::patcher)
        {
            // a standalone MIDI Effect Rack (round 183c, decision R1): what its chains play goes to its children only
            if (const auto* rk = rack::rackOf (song.channels[c].patcher); rk != nullptr && rk->kind == RackDoc::Kind::midiEffect)
            {
                if (! rk->children.empty() && ! patcher::vfxHostPorts (song.channels[c].patcher).empty())
                    portEventChannels.push_back ((int) c);
                continue;
            }
            for (const auto& r : patcher::midiOutputsOf (song.channels[c].patcher, 0))
                send (c, r.port, std::max (0, r.midiChannel), 0);
            // its VFX nodes' outputs cabled to "To LYNX" MIDI ports (round 165c): what they play goes out there
            if (const auto ports = patcher::vfxHostPorts (song.channels[c].patcher); ! ports.empty())
            {
                portEventChannels.push_back ((int) c);
                portOnly = true;
                for (const auto port : ports)
                    send (c, port, 0, 0);
                portOnly = false;
            }
            continue;
        }
        if (song.channels[c].instrument == InstrumentKind::vfx) // a VFX channel: output k on port + k (round 164b)
        {
            if (const auto vs = vfx::readState (song.channels[c].pluginState))
            {
                vfxChannels.push_back ((int) c);
                vfxPort[c] = vs->port;
                for (int k = 0; k < vfx::outputCount (vs->kind) && vs->port + k < patchMidiPorts; ++k)
                    send (c, vs->port + k, 0, 0);
            }
            continue;
        }
        if (song.channels[c].instrument == InstrumentKind::dashboard) // its notes and controls' MIDI (round 165)
        {
            const auto settings = surface::dashboardMidi (song.channels[c].pluginState);
            midiOutChannel[c] = settings.channel;
            dashboardChannels.push_back ((int) c);
            send (c, settings.port, settings.channel, 0);
            continue;
        }
        if (song.channels[c].instrument != InstrumentKind::midiOut)
            continue;
        // its knobs' MIDI (round 167i) goes out like a Dashboard's
        const auto settings = midiout::stateOf (song.channels[c].pluginState);
        midiOutChannel[c] = settings.channel;
        mapNoteColour[c] = settings.mapNoteColour ? 1 : 0;
        dashboardChannels.push_back ((int) c);
        send (c, settings.port, settings.channel, 0);
        if (c < (std::size_t) RackRenderer::maxChannels) // the hardware outputs on its port (round 190jl)
        {
            hardwareMidiPort[c] = std::clamp (settings.port, 0, 255);
            hardwareMidiChannels.push_back ((int) c);
        }
    }
}

// round 190ow (details DE-123, core/RackAutomation.h): FL's triggered automation clips. A step / note on an automation
// clip row starts the clip from its beginning and plays it while the note is held (FL's manual: "Triggering"); the clip
// then holds the value it reached. In Song mode each pattern clip of the Playlist plays its pattern's steps / notes
// where its notes play (the clip's offset and its passes when it loops); a note the clip's end cuts plays on to its own
// end, as FL does (round 190ow's FL /R probes p13_cut, p15_cutnote).
static std::int64_t triggerLength (const Automation& a, const Note& n) noexcept
{
    return n.length > 0 ? n.length : a.length(); // (FL's step of no length: the clip once, to its last point)
}

void RackState::buildTriggerClips (int count)
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    triggerClips.clear();
    triggered.clear();
    patternTriggers = false;
    for (const auto& p : song.patterns)
        patternTriggers = patternTriggers || ! p.autoNotes.empty();
    if (! patternTriggers)
        return;
    triggerClips.assign ((std::size_t) count, {});
    triggered.assign ((std::size_t) count, 0);
    for (const auto& p : song.patterns)
        for (const auto& n : p.autoNotes)
            if (n.channel >= 0 && n.channel < count && ! n.muted)
                triggered[(std::size_t) n.channel] = 1;
    const auto meter = song.meter();
    const auto zoneEnd = song.performanceZoneEnd();
    for (const auto& c : song.playlist)
    {
        if (c.kind != ClipKind::pattern || c.pattern < 0 || c.pattern >= (int) song.patterns.size() || c.length <= 0 || c.muted
            || song.isTrackMuted (c.track) || c.start < zoneEnd)
            continue;
        const auto& pattern = song.patterns[(std::size_t) c.pattern];
        if (pattern.autoNotes.empty())
            continue;
        const auto passes = clipPasses (c, pattern.effectiveLength (meter));
        for (auto k = passes.first; k <= passes.last; ++k)
            for (const auto& n : pattern.autoNotes)
            {
                if (n.muted || n.channel < 0 || n.channel >= count || (passes.loops && n.start >= passes.length))
                    continue;
                const auto at = c.start - c.offset + (passes.loops ? k * passes.length : 0) + n.start;
                if (at < c.start || at >= c.end())
                    continue;
                Clip t;
                t.kind = ClipKind::automation;
                t.automation = n.channel;
                t.start = at;
                // (not cut at the pattern clip's end: FL plays the note on, FL 2026 /R probes p13_cut / p15_cutnote)
                t.length = std::max<std::int64_t> (1, triggerLength (song.automations[(std::size_t) n.channel], n));
                triggerClips[(std::size_t) n.channel].push_back (t);
            }
    }
    for (auto& clips : triggerClips)
        std::stable_sort (clips.begin(), clips.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
}

void RackState::buildAutomationTables (const RackState* previous)
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    const auto& automations = song.automations;
    const auto count = std::min<int> ((int) automations.size(), maxAutomations);

    automationClips.assign ((std::size_t) count, {});
    zoneAutomations.assign ((std::size_t) count, 0);
    // round 190zq: which automations have their points in tick order (the renderer's halving search, playAutomation)
    // round 190zu (an edit's snapshot cost): a list still shared with the previous snapshot's is the same points: its flag
    automationSorted.assign ((std::size_t) count, 0);
    for (int a = 0; a < count; ++a)
    {
        const auto& points = automations[(std::size_t) a].points;
        if (previous != nullptr && (std::size_t) a < previous->automationSorted.size() && (std::size_t) a < previous->song.automations.size()
            && points.sharesWith (previous->song.automations[(std::size_t) a].points))
        {
            automationSorted[(std::size_t) a] = previous->automationSorted[(std::size_t) a];
            continue;
        }
        automationSorted[(std::size_t) a] = std::is_sorted (points.begin(), points.end(),
                                                            [] (const AutomationPoint& x, const AutomationPoint& y) { return x.tick < y.tick; }) ? 1 : 0;
    }
    const auto zoneEnd = song.performanceZoneEnd();

    for (int i = 0; i < (int) song.playlist.size(); ++i)
    {
        const auto& c = song.playlist[(std::size_t) i];

        if (c.kind == ClipKind::automation && c.automation >= 0 && c.automation < count && c.length > 0 && ! c.muted && ! song.isTrackMuted (c.track))
        {
            if (c.start < zoneEnd) // Performance mode: plays only when launched
                zoneAutomations[(std::size_t) c.automation] = 1;
            else
                automationClips[(std::size_t) c.automation].push_back (i);
        }
    }

    for (auto& clips : automationClips)
        std::sort (clips.begin(), clips.end(),
                   [this, &song] (int a, int b) { return song.playlist[(std::size_t) a].start < song.playlist[(std::size_t) b].start; });

    // round 190ow (DE-123): the clips the automation clip rows' steps / notes start, and FL's mute light of a clip
    buildTriggerClips (count);
    for (int a = 0; a < count; ++a)
        if (automations[(std::size_t) a].muted)
        {
            automationClips[(std::size_t) a].clear();
            if ((std::size_t) a < triggerClips.size())
                triggerClips[(std::size_t) a].clear();
            if ((std::size_t) a < triggered.size())
                triggered[(std::size_t) a] = 0;
        }

    // round 177b: the lanes of unmuted tracks; a lane automation's own clips (if any) don't play as clips
    laneAutomations.clear();
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        for (const auto& lane : song.playlistTracks[(std::size_t) t].lanes)
            if (lane.automation >= 0 && lane.automation < count && ! song.isTrackMuted (t)
                && ! automations[(std::size_t) lane.automation].points.empty())
            {
                automationClips[(std::size_t) lane.automation].clear();
                if ((std::size_t) lane.automation < triggerClips.size()) // (round 190ow)
                    triggerClips[(std::size_t) lane.automation].clear(), triggered[(std::size_t) lane.automation] = 0;
                laneAutomations.push_back ({ lane.automation, {} });
            }
    for (auto& lane : laneAutomations)
        for (int a = 0; a < count; ++a)
            if (a != lane.automation && ! automationClips[(std::size_t) a].empty()
                && automations[(std::size_t) a].target == automations[(std::size_t) lane.automation].target)
                lane.clipPeers.push_back (a);

    liveAutomations.clear();
    for (int a = 0; a < count; ++a)
        if (automations[(std::size_t) a].isLive())
            liveAutomations.push_back (a);

    channelVolumeAuto.assign (song.channels.size(), -1);
    channelPitchAuto.assign (song.channels.size(), -1);
    channelPanAuto.assign (song.channels.size(), -1);
    channelAdjustAuto.assign (song.channels.size(), { -1, -1 });
    channelModAuto.assign (song.channels.size(), { -1, -1 });
    mixerVolumeAuto.assign (song.mixer.size(), -1);
    mixerPanAuto.assign (song.mixer.size(), -1);
    mixerStereoAuto.assign (song.mixer.size(), -1); // (round 190zc)
    vcaLevelAuto.assign (song.vcas.size(), -1);
    effectParamAuto.assign (song.mixer.size(), {});
    slotAutoBound.assign (song.mixer.size(), 0); // (round 190zu)
    effectMixAuto.assign (song.mixer.size(), {});
    effectEnabledAuto.assign (song.mixer.size(), {}); // (round 190zh)
    {
        std::array<int, fltarget::eqParams> noEq;
        noEq.fill (-1);
        mixerEqAuto.assign (song.mixer.size(), noEq);
        mixerEqBound.assign (song.mixer.size(), 0);
    }

    for (std::size_t t = 0; t < song.mixer.size(); ++t)
    {
        std::array<int, maxEffectParams> none;
        none.fill (-1);
        effectParamAuto[t].assign (song.mixer[t].effects.size(), none);
        effectMixAuto[t].assign (song.mixer[t].effects.size(), -1);
        // (effectEnabledAuto[t] stays empty until a switch is bound on that track: every reader tests its size; round
        // 190zu, an edit's snapshot cost)
    }

    pluginParams.clear();
    routeAutos.clear();
    modFeeds.assign (song.modulators.size(), {}); // (round 190ox: before the binds, which note a Macro's automation)
    followedTracks.clear();
    modStateful = false;
    hasAutomation = false;
    tempoAutomation = -1;
    crossfaderAutomation = -1;
    masterPitchAutomation = -1; // (round 190zh)
    swingAutomation = -1;

    // binds automation slot `a` (an automation, or a pattern event lane after them) to its target
    const auto bind = [this, &song] (int a, const AutomationTarget& t) {
        const auto channelOk = t.index >= 0 && t.index < (int) song.channels.size();
        const auto trackOk = t.index >= 0 && t.index < (int) song.mixer.size();
        auto used = true;

        switch (t.kind)
        {
            case AutomationTargetKind::channelVolume: if (channelOk) channelVolumeAuto[(std::size_t) t.index] = a; else used = false; break;
            case AutomationTargetKind::channelPan: if (channelOk) channelPanAuto[(std::size_t) t.index] = a; else used = false; break;
            case AutomationTargetKind::channelAdjust: // (pan and volume move live; Mod X / Y offsets from revision 17, issue #502)
                if (channelOk && (t.param == leveladjust::pan || t.param == leveladjust::volume))
                    channelAdjustAuto[(std::size_t) t.index][(std::size_t) t.param] = a;
                else if (channelOk && (t.param == leveladjust::modX || t.param == leveladjust::modY)
                         && song.channels[(std::size_t) t.index].engineRev >= 17)
                    channelModAuto[(std::size_t) t.index][t.param == leveladjust::modX ? 0u : 1u] = a;
                else
                    used = false;
                break;
            case AutomationTargetKind::mixerVolume: if (trackOk) mixerVolumeAuto[(std::size_t) t.index] = a; else used = false; break;
            case AutomationTargetKind::mixerPan: if (trackOk) mixerPanAuto[(std::size_t) t.index] = a; else used = false; break;
            case AutomationTargetKind::mixerStereo: if (trackOk) mixerStereoAuto[(std::size_t) t.index] = a; else used = false; break; // (round 190zc)

            case AutomationTargetKind::channelParam:
                // round 190py: FL's PITCH knob of any channel (the rack hands it to the instrument as its channel pitch)
                if (channelOk && t.param == channelPitchParam)
                {
                    channelPitchAuto[(std::size_t) t.index] = a;
                    break;
                }
                // VST plugins and the exact engines that take FL's parameter automation (FL Slayer: REA_rodada79)
                if (channelOk && (song.channels[(std::size_t) t.index].instrument == InstrumentKind::plugin
                                  || song.channels[(std::size_t) t.index].instrument == InstrumentKind::patcher // (its published parameters)
                                  || song.channels[(std::size_t) t.index].instrument == InstrumentKind::slayer
                                  || song.channels[(std::size_t) t.index].instrument == InstrumentKind::soundfont // (LYNX Soundfont's knobs)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::midiOut
                                      && (midictl::isMidiParam (t.param) || (t.param >= 0 && t.param <= midiout::controlCount)))
                                  // a recorded / drawn pitch bend plays on any instrument (issue #12)
                                  || midictl::isPitchBend (t.param)
                                  // an Envelope Controller's global Mod X / Y (round 164f)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::controller
                                      && (t.param == envelopeControllerModXParam || t.param == envelopeControllerModYParam))
                                  // a Dashboard's outputs, the Voltage Controller's offsets / scales (round 165)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::dashboard && t.param >= 0
                                      && t.param < surface::maxOutputs)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::voltage && t.param >= 0
                                      && t.param < voltage::paramCount)
                                  // BooBass's Bass / Mid / Treble: FL's parameters 0 / 1 / 2 (round 190y9; an .flp's clips on them)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::boobass && t.param >= 0 && t.param < 3)
                                  // the Sampler's knobs (issue #12)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::sampler && t.param >= 0
                                      && t.param < samplerparam::count)
                                  // the knobs of an FL engine kept in the channel's state (round 168n)
                                  || modelparams::find (song.channels[(std::size_t) t.index].instrument, t.param) != nullptr
                                  // Sytrus' main page (round 190pi: master level / LFO / pitch, Mod X / Y)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::sytrus && sytrus::automatable (t.param))
                                  // ... and its operator volumes / filter values (round 190zf; engine revision 20 on)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::sytrus
                                      && song.channels[(std::size_t) t.index].engineRev >= 20 && sytrus::isLiveFlParam (t.param))
                                  // Harmor's filter frequencies and Mod X / Y / Z (round 190pr; engine revision 3 on)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::harmor
                                      && song.channels[(std::size_t) t.index].engineRev >= 3 && harmor::automatable (t.param))
                                  // LYNX Synth's knobs (issue #152, round 190he)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::synth && synthparam::valid (t.param))
                                  // FL Studio Mobile's DW Sampler: its own 34 values (round 190de)
                                  || (flmdw::isChannel (song.channels[(std::size_t) t.index]) && t.param >= flmdw::automationBase
                                      && t.param < flmdw::automationBase + flmdw::paramCount)
                                  || (flmslicer::isChannel (song.channels[(std::size_t) t.index]) && t.param >= flmslicer::automationBase
                                      && t.param < flmslicer::automationBase + flmslicer::paramCount)
                                  // FL Studio Mobile's 3x Osc: FLM's own values of its parameters (an imported .flm's lanes, round 190fe)
                                  || (threeOscIsFlm (song.channels[(std::size_t) t.index]) && t.param > threeosc::flmParamBase
                                      && threeosc::isFlmTarget (t.param - threeosc::flmParamBase))
                                  // a desktop 3x Osc: FL's own parameter numbers (round 190py; engine revision 4 on)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::threeosc
                                      && song.channels[(std::size_t) t.index].engineRev >= 4
                                      && ! threeOscIsFlm (song.channels[(std::size_t) t.index]) && threeosc::isFlTarget (t.param))
                                  // FL Studio Mobile's GMSynth: its own 75 values P[k] (an imported .flm's lanes, round 190de)
                                  || (song.channels[(std::size_t) t.index].instrument == InstrumentKind::gms
                                      && song.channels[(std::size_t) t.index].modelParams.size() == 1
                                      && song.channels[(std::size_t) t.index].modelParams[0] == 1.0f && t.param >= 0 && t.param < 75)))
                    pluginParams.push_back ({ a, t.index, 0, 0, t.param });
                else
                    used = false;
                break;

            case AutomationTargetKind::effectParam:
            {
                const auto slotOk = trackOk && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size();

                if (! slotOk)
                    used = false;
                else if (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].kind == EffectKind::plugin
                         || song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].kind == EffectKind::patcher) // (its published parameters)
                    pluginParams.push_back ({ a, -1, t.index, t.slot, t.param });
                else if (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].isSubstitute())
                    used = false; // the missing plugin's parameters: kept for when it is back, they don't drive the substitute
                else if (t.param >= 0 && t.param < maxEffectParams)
                {
                    effectParamAuto[(std::size_t) t.index][(std::size_t) t.slot][(std::size_t) t.param] = a;
                    slotAutoBound[(std::size_t) t.index] = 1;
                }
                else
                    used = false;
                break;
            }

            case AutomationTargetKind::effectMix:
                if (trackOk && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
                {
                    effectMixAuto[(std::size_t) t.index][(std::size_t) t.slot] = a;
                    slotAutoBound[(std::size_t) t.index] = 1;
                }
                else
                    used = false;
                break;

            case AutomationTargetKind::tempo: tempoAutomation = a; break;
            case AutomationTargetKind::crossfader: crossfaderAutomation = a; break; // (round 190kc)
            // round 190zh (a324c5): FL's slot switch, track EQ, master pitch and main swing
            case AutomationTargetKind::effectEnabled:
                if (trackOk && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
                {
                    if (auto& row = effectEnabledAuto[(std::size_t) t.index]; row.size() < song.mixer[(std::size_t) t.index].effects.size())
                        row.assign (song.mixer[(std::size_t) t.index].effects.size(), -1);
                    effectEnabledAuto[(std::size_t) t.index][(std::size_t) t.slot] = a;
                    slotAutoBound[(std::size_t) t.index] = 1;
                }
                else
                    used = false;
                break;
            case AutomationTargetKind::mixerEq:
                if (trackOk && fltarget::eqValid (t.param))
                {
                    mixerEqAuto[(std::size_t) t.index][(std::size_t) t.param] = a;
                    mixerEqBound[(std::size_t) t.index] = 1;
                }
                else
                    used = false;
                break;
            case AutomationTargetKind::masterPitch: masterPitchAutomation = a; break;
            case AutomationTargetKind::swing: swingAutomation = a; break;
            case AutomationTargetKind::modulatorMacro: // (round 190ox: a Macro modulator's knob, read by updateModulators)
                if (t.index >= 0 && t.index < (int) modFeeds.size() && song.modulators[(std::size_t) t.index].kind == ModKind::macro)
                    modFeeds[(std::size_t) t.index].macroSlot = a;
                else
                    used = false;
                break;
            case AutomationTargetKind::vcaLevel:
                if (t.index >= 0 && t.index < (int) song.vcas.size())
                    vcaLevelAuto[(std::size_t) t.index] = a;
                else
                    used = false;
                break;
            case AutomationTargetKind::mixerSend:
                if (trackOk && song.routes (t.index, t.slot))
                {
                    // the last one of the same route wins (as the loop's order makes it for the other targets)
                    auto it = std::find_if (routeAutos.begin(), routeAutos.end(), [&t] (const RouteAuto& r) { return r.from == t.index && r.to == t.slot; });
                    if (it == routeAutos.end())
                        routeAutos.push_back ({ t.index, t.slot, a });
                    else
                        it->slot = a;
                }
                else
                    used = false;
                break;
            case AutomationTargetKind::none: used = false; break;
        }

        hasAutomation = hasAutomation || used;
    };
    hasAutomation = song.automationChunks; // (round 190ff: a render song standing in for one with automation)

    // issue #97: the automations with clips on one target share a slot, the clip that plays decides (automationValueAt)
    automationGroups.assign ((std::size_t) count, {});
    automationFollowers.assign ((std::size_t) count, 0);
    const auto playsClips = [&] (int a) {
        const auto& automation = automations[(std::size_t) a];
        return driven (a) && ! automation.isLive() && zoneAutomations[(std::size_t) a] == 0
               && automation.target.kind != AutomationTargetKind::none && automation.links.empty(); // (190gw: links bind below)
    };
    // (round 190zu, an edit's snapshot cost: each automation's test once, not once per pair)
    std::vector<char> plays ((std::size_t) count, 0);
    for (int a = 0; a < count; ++a)
        plays[(std::size_t) a] = playsClips (a) ? 1 : 0;
    for (int a = count - 1; a > 0; --a)
    {
        if (automationFollowers[(std::size_t) a] != 0 || plays[(std::size_t) a] == 0)
            continue;
        auto& group = automationGroups[(std::size_t) a];
        for (int b = 0; b < a; ++b)
            if (plays[(std::size_t) b] != 0 && automations[(std::size_t) b].target == automations[(std::size_t) a].target)
            {
                group.push_back (b);
                automationFollowers[(std::size_t) b] = 1;
            }
        if (! group.empty())
            group.push_back (a);
    }

    // round 190ow: where a triggered automation's value goes (Pattern mode writes it there; Song mode scans the group)
    triggerSlot.assign ((std::size_t) count, -1);
    if (! triggerClips.empty() || patternTriggers)
        for (int a = 0; a < count; ++a)
        {
            triggerSlot[(std::size_t) a] = a;
            if (automationFollowers[(std::size_t) a] != 0)
                for (int holder = a + 1; holder < count; ++holder)
                    if (std::find (automationGroups[(std::size_t) holder].begin(), automationGroups[(std::size_t) holder].end(), a)
                        != automationGroups[(std::size_t) holder].end())
                    {
                        triggerSlot[(std::size_t) a] = holder;
                        break;
                    }
        }

    // a lane takes the value of its peers' group: a follower computes none, the automation that holds the slot does
    for (auto& lane : laneAutomations)
        for (auto& peer : lane.clipPeers)
            if (automationFollowers[(std::size_t) peer] != 0)
                for (int a = 0; a < count; ++a)
                    if (std::find (automationGroups[(std::size_t) a].begin(), automationGroups[(std::size_t) a].end(), peer)
                        != automationGroups[(std::size_t) a].end())
                    {
                        lane.clipSlots.push_back ({ peer, a });
                        break;
                    }
    // round 190ov: the targets of target links (FL's clips linked to several controls), each with every clip that drives
    // it — the links on it and the automations of that one target. A target with more than one plays as one slot (below);
    // those automations of one target bind nothing themselves.
    struct SharedTarget
    {
        AutomationTarget target;
        std::vector<std::pair<int, int>> members; // (automation, link; −1 = the automation's own target)
    };
    std::vector<SharedTarget> linkTargets;
    for (int a = 0; a < count; ++a)
        if (const auto& automation = automations[(std::size_t) a]; ! automation.links.empty() && ! automation.isLive())
            for (int l = 0; l < (int) automation.links.size(); ++l)
            {
                const auto& t = automation.links[(std::size_t) l].target;
                auto it = std::find_if (linkTargets.begin(), linkTargets.end(), [&t] (const SharedTarget& s) { return s.target == t; });
                if (it == linkTargets.end())
                    it = linkTargets.insert (linkTargets.end(), SharedTarget { t, {} });
                it->members.push_back ({ a, l });
            }
    for (auto& shared : linkTargets)
    {
        if (shared.target.kind == AutomationTargetKind::none)
            continue;
        for (int b = 0; b < count; ++b)
            if (playsClips (b) && automations[(std::size_t) b].target == shared.target)
            {
                shared.members.push_back ({ b, -1 });
                automationFollowers[(std::size_t) b] = 1;
                automationGroups[(std::size_t) b].clear();
            }
        std::sort (shared.members.begin(), shared.members.end()); // (ascending: the lowest automation keeps a tie)
    }

    // otherwise the last automation of the same target wins (a live controller link, Performance mode clips)
    for (int a = 0; a < count; ++a)
    {
        if (automationFollowers[(std::size_t) a] != 0
            || (! driven (a) && ! automations[(std::size_t) a].isLive() && zoneAutomations[(std::size_t) a] == 0)
            || ! automations[(std::size_t) a].links.empty()) // (round 190gw: through its link slots, below)
            continue;

        bind (a, automations[(std::size_t) a].target);
    }
    // a lane binds its target last: it carries the clips of the same target where they play (render)
    for (const auto& lane : laneAutomations)
        bind (lane.automation, automations[(std::size_t) lane.automation].target);

    // pattern events (event editor): slots after the automations; they win over automation clips of the same
    // target. The tempo is not driven by pattern events.
    eventLanes.clear();
    patternClips.assign (song.patterns.size(), {});

    for (int i = 0; i < (int) song.playlist.size(); ++i)
    {
        const auto& c = song.playlist[(std::size_t) i];
        if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size() && c.length > 0 && ! c.muted
            && ! song.isTrackMuted (c.track))
            patternClips[(std::size_t) c.pattern].push_back (i);
    }

    for (auto& clips : patternClips)
        std::sort (clips.begin(), clips.end(),
                   [this, &song] (int a, int b) { return song.playlist[(std::size_t) a].start < song.playlist[(std::size_t) b].start; });

    auto slot = count;

    for (int p = 0; p < (int) song.patterns.size(); ++p)
        for (int l = 0; l < (int) song.patterns[(std::size_t) p].events.size(); ++l)
        {
            const auto& lane = song.patterns[(std::size_t) p].events[(std::size_t) l];

            if (lane.events.empty() || lane.target.kind == AutomationTargetKind::tempo || slot >= maxAutomations)
                continue;

            eventLanes.push_back ({ p, l, slot, -1 });
            bind (slot++, lane.target);
        }
    // round 190om: lanes of several patterns on one target (the last one is bound to it): grouped, the bound slot first
    sharedLanes.clear();
    {
        std::map<std::tuple<int, int, int, int>, std::vector<int>> byTarget;
        for (int i = (int) eventLanes.size() - 1; i >= 0; --i)
        {
            const auto& t = song.patterns[(std::size_t) eventLanes[(std::size_t) i].pattern].events[(std::size_t) eventLanes[(std::size_t) i].lane].target;
            byTarget[{ (int) t.kind, t.index, t.slot, t.param }].push_back (i);
        }
        for (auto& [target, group] : byTarget)
        {
            if (group.size() < 2)
                continue;
            for (const auto k : group)
                eventLanes[(std::size_t) k].shared = eventLanes[(std::size_t) group.front()].slot;
            sharedLanes.push_back (std::move (group));
        }
    }

    // round 190gw: the target links of an automation clip with several (FL's "Crossfade with" clip): one slot each;
    // round 190ov: one per target, shared with the other clips that drive it (linkTargets above)
    linkSlots.clear();
    for (const auto& shared : linkTargets)
    {
        if (slot >= maxAutomations)
            break;
        const auto& [first, firstLink] = shared.members.front();
        LinkSlot made;
        made.slot = slot;
        if (shared.members.size() == 1)
        {
            const auto& link = automations[(std::size_t) first].links[(std::size_t) firstLink];
            made.automation = first;
            made.formula = linkformula::Formula::compile (link.formula);
            made.scale = link.scale;
        }
        else
        {
            made.automation = -1;
            for (const auto& [a, l] : shared.members)
            {
                LinkMember member;
                member.automation = a;
                member.link = l;
                if (l >= 0)
                {
                    const auto& link = automations[(std::size_t) a].links[(std::size_t) l];
                    member.formula = linkformula::Formula::compile (link.formula);
                    member.scale = link.scale;
                }
                made.members.push_back (std::move (member));
            }
        }
        linkSlots.push_back (std::move (made));
        bind (slot++, shared.target);
    }

    // round 177b: modulators, after everything else (a modulated target follows its automation or its own value)
    modRoutes.clear();
    const auto boundSlot = [this, &song] (const AutomationTarget& t) {
        const auto channelOk = t.index >= 0 && t.index < (int) song.channels.size();
        const auto trackOk = t.index >= 0 && t.index < (int) song.mixer.size();
        switch (t.kind)
        {
            case AutomationTargetKind::channelVolume: return channelOk ? channelVolumeAuto[(std::size_t) t.index] : -1;
            case AutomationTargetKind::channelPan: return channelOk ? channelPanAuto[(std::size_t) t.index] : -1;
            case AutomationTargetKind::channelAdjust:
                if (channelOk && (t.param == leveladjust::modX || t.param == leveladjust::modY)) // (issue #502)
                    return channelModAuto[(std::size_t) t.index][t.param == leveladjust::modX ? 0u : 1u];
                return channelOk && (t.param == leveladjust::pan || t.param == leveladjust::volume)
                           ? channelAdjustAuto[(std::size_t) t.index][(std::size_t) t.param]
                           : -1;
            case AutomationTargetKind::mixerVolume: return trackOk ? mixerVolumeAuto[(std::size_t) t.index] : -1;
            case AutomationTargetKind::mixerPan: return trackOk ? mixerPanAuto[(std::size_t) t.index] : -1;
            case AutomationTargetKind::mixerStereo: return trackOk ? mixerStereoAuto[(std::size_t) t.index] : -1; // (round 190zc)
            case AutomationTargetKind::effectParam:
                return trackOk && t.slot >= 0 && t.slot < (int) effectParamAuto[(std::size_t) t.index].size() && t.param >= 0 && t.param < maxEffectParams
                           ? effectParamAuto[(std::size_t) t.index][(std::size_t) t.slot][(std::size_t) t.param]
                           : -1;
            case AutomationTargetKind::effectMix:
                return trackOk && t.slot >= 0 && t.slot < (int) effectMixAuto[(std::size_t) t.index].size() ? effectMixAuto[(std::size_t) t.index][(std::size_t) t.slot] : -1;
            case AutomationTargetKind::effectEnabled: // (round 190zh)
                return trackOk && t.slot >= 0 && t.slot < (int) effectEnabledAuto[(std::size_t) t.index].size() ? effectEnabledAuto[(std::size_t) t.index][(std::size_t) t.slot] : -1;
            case AutomationTargetKind::mixerEq:
                return trackOk && fltarget::eqValid (t.param) ? mixerEqAuto[(std::size_t) t.index][(std::size_t) t.param] : -1;
            case AutomationTargetKind::masterPitch: return masterPitchAutomation;
            case AutomationTargetKind::swing: return swingAutomation;
            case AutomationTargetKind::mixerSend:
                for (const auto& r : routeAutos)
                    if (r.from == t.index && r.to == t.slot)
                        return r.slot;
                return -1;
            case AutomationTargetKind::channelParam:
            {
                if (t.param == channelPitchParam) // (round 190py)
                    return channelOk ? channelPitchAuto[(std::size_t) t.index] : -1;
                auto found = -1;
                for (const auto& p : pluginParams)
                    if (p.channel == t.index && p.param == t.param)
                        found = p.automation;
                return found;
            }
            case AutomationTargetKind::tempo:
            case AutomationTargetKind::crossfader:
            case AutomationTargetKind::modulatorMacro:
            case AutomationTargetKind::none: break;
        }
        return -1;
    };
    // round 190ox: a hosted plugin's parameter is bound in pluginParams (an effect slot's too)
    const auto hostedSlot = [this, &song] (const AutomationTarget& t) {
        auto found = -1;
        for (const auto& p : pluginParams)
            if (t.kind == AutomationTargetKind::channelParam ? (p.channel == t.index && p.param == t.param)
                                                             : (p.channel < 0 && p.track == t.index && p.slot == t.slot && p.param == t.param))
                found = p.automation;
        return found;
    };
    for (int m = 0; m < (int) song.modulators.size(); ++m)
        for (const auto& route : song.modulators[(std::size_t) m].routes)
        {
            if (slot >= maxAutomations || route.depth == 0.0f || ! Modulator::canModulate (song, route.target))
                continue;
            const auto hosted = Modulator::isHostedTarget (song, route.target);
            const auto source = hosted ? hostedSlot (route.target) : boundSlot (route.target);
            if (hosted)
            {
                if (source < 0 && route.base < 0.0f)
                    continue; // (no base known: the plugin keeps its own value)
                // the modulated value is the one the plugin gets: the automation's own binding sends nothing any more
                // (its slot still computes the base), so the two never take turns within a block
                const auto& t = route.target;
                pluginParams.erase (std::remove_if (pluginParams.begin(), pluginParams.end(),
                                                    [&t] (const PluginParamBinding& p) {
                                                        return t.kind == AutomationTargetKind::channelParam
                                                                   ? (p.channel == t.index && p.param == t.param)
                                                                   : (p.channel < 0 && p.track == t.index && p.slot == t.slot && p.param == t.param);
                                                    }),
                                    pluginParams.end());
            }
            const auto base = hosted ? std::clamp (route.base, 0.0f, 1.0f) : std::clamp (song.modulationBase (route.target), 0.0f, 1.0f);
            modRoutes.push_back ({ slot, source, base, m, route.depth, hosted });
            bind (slot++, route.target);
        }
    // round 190ox: what feeds each routed modulator (resolved here, so the audio thread only reads)
    for (const auto& r : modRoutes)
    {
        const auto& mod = song.modulators[(std::size_t) r.modulator];
        auto& feed = modFeeds[(std::size_t) r.modulator];
        const auto hostChannel = mod.host.kind == AutomationTargetKind::channelVolume && mod.host.index >= 0 && mod.host.index < (int) song.channels.size()
                                     ? mod.host.index : -1;
        switch (mod.kind)
        {
            case ModKind::follower:
            {
                auto t = -1;
                if (mod.input.kind == AutomationTargetKind::mixerVolume)
                    t = mod.input.index;
                else if (mod.host.kind == AutomationTargetKind::mixerVolume)
                    t = mod.host.index;
                else if (hostChannel >= 0)
                    t = song.channels[(std::size_t) hostChannel].mixerTrack;
                if (t >= 0 && t < (int) song.mixer.size() && t < maxMixerTracks)
                {
                    feed.track = t;
                    if (followedTracks.size() < song.mixer.size())
                        followedTracks.assign (song.mixer.size(), 0);
                    followedTracks[(std::size_t) t] = 1;
                }
                modStateful = true;
                break;
            }
            case ModKind::envelope:
            case ModKind::keytrack:
            case ModKind::velocity:
            {
                const auto c = mod.input.kind == AutomationTargetKind::channelVolume ? mod.input.index : hostChannel;
                feed.channel = c >= 0 && c < (int) song.channels.size() ? c : -1;
                modStateful = true;
                break;
            }
            case ModKind::lfo:
            case ModKind::steps:
            case ModKind::random:
            case ModKind::macro: break;
        }
    }

    // the tempo can move while playing: tempo automation or FL's pattern Tempo events (issue #86)
    tempoMap = tempoAutomation >= 0 || tempomap::hasTempoEvents (song);
    tempoClipIndex.clear();
    if (tempoMap) // (round 190xz: every tempoRev: the block's own tempo reads it too, RackRenderer::process)
        for (const auto* c : tempomap::tempoClips (song))
            tempoClipIndex.push_back ((int) (c - song.playlist.vec().data()));

    buildFlChangeTicks (count); // (round 190tk)
}

// Round 190tk: the FL ticks where a value may change (RackState::flChangeTicks). FL tick k holds the clip that plays at
// its start read at its end (RackRenderer::updateAutomation), so the value changes from tick k − 1 to k only when the
// clip starts or ends there, or when the stretch read between the two ticks' ends crosses a part of the clip that moves:
// a segment between two points of different values (or a Smooth one, which can bend between equal values), a jump, or
// anything under the clip's LFO. A range is padded by a tick on each side (rounding: extra cuts cost a little, a missed
// one would hold a value too long). Every playing clip of every automation counts, bound or not, and the triggered ones.
void RackState::buildFlChangeTicks (int count)
{
    flTick = flAutomationTicksOf (song);
    flPpq = flTick > 0.0 ? (int) std::lround ((double) ppq / flTick) : 0;
    flChangeTicks.clear();
    if (flTick <= 0.0)
        return;
    const auto T = flTick;
    const auto& automations = song.automations;
    std::vector<std::pair<std::int64_t, std::int64_t>> ranges;
    const auto tickAtOrAfter = [T] (double songTick) { return (std::int64_t) std::ceil (songTick / T - 1.0e-9); };
    const auto clipRanges = [&] (const Automation& a, const Clip& c) {
        const auto start = (double) c.start, end = (double) c.end(), offset = (double) c.offset;
        const auto k0 = tickAtOrAfter (start), kEnd = tickAtOrAfter (end);
        ranges.push_back ({ k0 - 1, k0 + 1 });
        ranges.push_back ({ kEnd - 1, kEnd + 1 });
        if (a.lfo.on)
        {
            ranges.push_back ({ k0 - 1, kEnd + 1 });
            return;
        }
        const auto& points = a.points;
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            const auto& p = points[i];
            const auto& q = points[i + 1];
            if (p.value == q.value && p.mode != flcurve::smooth)
                continue; // (a flat segment)
            // (a Hold segment keeps its first value and jumps at its end: only that point counts)
            const auto from = std::max (start, (double) (p.mode == flcurve::hold ? q.tick : p.tick) + start - offset);
            const auto to = std::min (end, (double) q.tick + start - offset);
            if (to < start || from > end)
                continue;
            ranges.push_back ({ std::max (k0 - 1, (std::int64_t) std::floor (from / T) - 1), std::min (kEnd + 1, (std::int64_t) std::ceil (to / T) + 1) });
        }
    };
    for (int a = 0; a < count && (std::size_t) a < automationClips.size(); ++a)
    {
        const auto& automation = automations[(std::size_t) a];
        // (round 190wr: a render copy's automation whose target was taken away cuts as in the song: Automation::cutsOnly)
        if (automation.isLive() || (automation.target.kind == AutomationTargetKind::none && automation.links.empty() && ! automation.cutsOnly))
            continue;
        for (const auto i : automationClips[(std::size_t) a])
            clipRanges (automation, song.playlist[(std::size_t) i]);
        if ((std::size_t) a < triggerClips.size())
            for (const auto& c : triggerClips[(std::size_t) a])
                clipRanges (automation, c);
    }
    std::sort (ranges.begin(), ranges.end());
    for (const auto& r : ranges)
    {
        if (! flChangeTicks.empty() && r.first <= flChangeTicks.back().second + 1)
            flChangeTicks.back().second = std::max (flChangeTicks.back().second, r.second);
        else
            flChangeTicks.push_back (r);
    }
}

void RackState::slotsOfTarget (const Song& song, const AutomationTarget& target, std::vector<int>& out)
{
    out.clear();
    if (target.kind == AutomationTargetKind::none)
        return;
    const auto count = std::min<int> ((int) song.automations.size(), maxAutomations);
    for (int a = 0; a < count; ++a)
        if (song.automations[(std::size_t) a].target == target)
            out.push_back (a);

    auto slot = count;
    for (const auto& pattern : song.patterns)
        for (const auto& lane : pattern.events)
        {
            if (lane.events.empty() || lane.target.kind == AutomationTargetKind::tempo || slot >= maxAutomations)
                continue;
            if (lane.target == target)
                out.push_back (slot);
            ++slot;
        }
}

namespace
{
// a level as the UI last set it (RackState::live, round 171c); the snapshot's own value without one. (Round 190sp: always
// inlined, as GCC did on its own before this file grew: once out of line it cost a call per track and block.)
[[gnu::always_inline]] inline float liveLevel (const RackState& state, std::vector<std::atomic<float>> LiveLevels::*values, int index, float fallback) noexcept
{
    if (state.live == nullptr || index < 0)
        return fallback;
    const auto& v = (*state.live).*values;
    return (std::size_t) index < v.size() ? v[(std::size_t) index].load (std::memory_order_relaxed) : fallback;
}
} // namespace

// Round 190zp-B (287434): each input side placed on its own (constant power, 50L / 50R = the input as it is): the left input
// at `left` goes cos / sin of (left + 1) * pi/4 to the outputs, the right input likewise at `right`. Live's own law is not
// measured (its trial cannot export a render); this one keeps the level of a side moved to the centre at -3 dB per output.
MixerMatrix splitPanMatrix (float left, float right) noexcept
{
    constexpr double quarterPi = 0.78539816339744830962;
    // (the ends exact: 50L / 50R leave a side where it is, bit for bit)
    const auto place = [] (float at, float& toLeft, float& toRight) {
        at = std::clamp (at, -1.0f, 1.0f);
        if (at == -1.0f)
            toLeft = 1.0f, toRight = 0.0f;
        else if (at == 1.0f)
            toLeft = 0.0f, toRight = 1.0f;
        else
        {
            const auto angle = ((double) at + 1.0) * quarterPi;
            toLeft = (float) std::cos (angle);
            toRight = (float) std::sin (angle);
        }
    };
    MixerMatrix m;
    place (left, m.ll, m.lr);  // left input -> left / right output
    place (right, m.rl, m.rr); // right input -> left / right output
    return m;
}

MixerMatrix mixerMatrix (const MixerTrack& track, float volume, float pan, bool triangular) noexcept
{
    return mixerMatrix (track, volume, pan, triangular, track.stereo);
}

void panLawGains (int dbLaw, float p, float& left, float& right) noexcept
{
    const auto a = (double) (std::clamp (p, -1.0f, 1.0f) + 1.0f) * 0.5; // 0 = hard left, 1 = hard right
    const auto b = 1.0 - a;                                                // (each side from its own distance: symmetric, exact ends)
    constexpr double halfPi = 1.5707963267948966;
    switch (dbLaw)
    {
        case 1: left = (float) std::sin (b * halfPi), right = (float) std::sin (a * halfPi); break;
        case 2: left = (float) std::sqrt (std::sin (b * halfPi) * b), right = (float) std::sqrt (std::sin (a * halfPi) * a); break;
        case 3: left = (float) b, right = (float) a; break;
        default: left = (float) std::min (1.0, 2.0 * b), right = (float) std::min (1.0, 2.0 * a); break;
    }
}

MixerMatrix mixerMatrix (const MixerTrack& track, float volume, float pan, bool triangular, float stereo, int dbLaw) noexcept
{
    // FL keeps the fader as an int (12800 = 0 dB), the pan ±6400 and the separation ±64; LYNX keeps them /16000,
    // /6400 and /64. Float arithmetic as FL's, the circular kernel in x87 extended precision (flvp::panLaw).
    const auto x = std::clamp (volume, 0.0f, 1.0f) * 1.25f;
    const auto p = std::clamp (pan, -1.0f, 1.0f);
    const auto sep = std::clamp (stereo, -1.0f, 1.0f);
    MixerMatrix m;
    if (track.splitPan) // round 190zp-B (287434): Live's Split Stereo Pan Mode, the only path that reads it (off: unchanged)
    {
        m = splitPanMatrix (track.panLeft, track.panRight);
        auto g = x == 0.0f ? 0.0f : x == 1.0f ? 1.0f : (float) ((std::exp ((double) (x * 2.3978953f)) - 1.0) * (double) 0.1f);
        if (track.invertPhase)
            g = -g;
        m = { m.ll * g, m.rl * g, m.lr * g, m.rr * g };
        if (track.swapChannels)
            m = { m.lr, m.rr, m.ll, m.rl };
        return m;
    }
    if (x == 1.0f && p == 0.0f && sep == 0.0f && dbLaw == 0) // FL's fast path: exactly unity
    {
        m.ll = m.rr = track.invertPhase ? -1.0f : 1.0f;
        m.rl = m.lr = 0.0f;
    }
    else if (x == 0.0f)
        m = { 0.0f, 0.0f, 0.0f, 0.0f };
    else
    {
        constexpr float ln11 = 2.3978953f, sqrt2 = 1.4142135f, sin45 = 0.70710677f;
        auto g = x == 1.0f ? 1.0f : (float) ((std::exp ((double) (x * ln11)) - 1.0) * (double) 0.1f);
        if (track.invertPhase)
            g = -g;
        float gl, gr;
        if (dbLaw != 0) // round 190zu-C: a dB law (pure gains, no fold)
        {
            panLawGains (dbLaw, p, gl, gr);
            gl *= g;
            gr *= g;
        }
        else if (triangular) // FUN_006a39c0: the louder side keeps the level
        {
            const auto v = g * sqrt2 * sin45;
            if (std::signbit (p))
                gl = v, gr = (p + 1.0f) * v;
            else
                gr = v, gl = (1.0f - p) * v;
        }
        else
            flvp::panLaw (p, g * sqrt2, gl, gr);
        float fl = 0.0f, fr = 0.0f; // the share of each side that folds into the other
        if (p != 0.0f && dbLaw == 0)
        {
            if (p < 0.0f)
                fl = 1.0f - gr / g;
            else
                fr = 1.0f - gl / g;
        }
        if (sep != 0.0f)
        {
            // narrowing (5^s − 1)/4 (up to mono), widening linear (−1: side ×2)
            const auto s = sep < 0.0f ? sep : (float) (std::exp ((double) sep * std::log (5.0)) - 1.0) * 0.25f;
            fl = std::min (fl + s, 1.0f);
            fr = std::min (fr + s, 1.0f);
        }
        m.rl = gl * fl * 0.5f;
        m.ll = gl * (1.0f - fl * 0.5f);
        m.lr = gr * fr * 0.5f;
        m.rr = gr * (1.0f - fr * 0.5f);
    }
    if (track.swapChannels) // the outputs trade places
        m = { m.lr, m.rr, m.ll, m.rl };
    return m;
}

namespace
{
// The matrix over a block, each coefficient gliding toward its target by at most 0.001 per sample (FL's fader / pan
// glide, REA_rodada85 §3; the folded terms glide the same way). `from` = the previous block's matrix (NaN: none).
// The output may be the input. Returns the matrix reached.
MixerMatrix applyMatrix (const float* inL, const float* inR, float* outL, float* outR, int n, MixerMatrix from,
                         const MixerMatrix& to) noexcept
{
    if (std::isnan (from.ll))
        from = to;
    constexpr float step = 0.001f;
    auto toward = [] (float g, float target) { return target > g ? std::min (target, g + step) : std::max (target, g - step); };
    auto m = from;
    int i = 0;
    for (; i < n && ! (m == to); ++i)
    {
        m = { toward (m.ll, to.ll), toward (m.rl, to.rl), toward (m.lr, to.lr), toward (m.rr, to.rr) };
        const auto a = inL[i], b = inR[i];
        outL[i] = m.ll * a + m.rl * b;
        outR[i] = m.rr * b + m.lr * a;
    }
    if (i < n)
    {
        if (m.rl == 0.0f && m.lr == 0.0f) // no fold: two gains (the common case)
            for (int k = i; k < n; ++k)
            {
                outL[k] = inL[k] * m.ll;
                outR[k] = inR[k] * m.rr;
            }
        else
            for (int k = i; k < n; ++k)
            {
                const auto a = inL[k], b = inR[k];
                outL[k] = m.ll * a + m.rl * b;
                outR[k] = m.rr * b + m.lr * a;
            }
    }
    return m;
}
} // namespace

namespace
{
// Constant-power pan: at center both sides are 1 (0 dB).
void panGains (float pan, float gain, float& left, float& right) noexcept
{
    const auto angle = (pan + 1.0f) * 0.25f * 3.14159265f;
    left = gain * std::cos (angle) * 1.41421356f;
    right = gain * std::sin (angle) * 1.41421356f;
}

// A hosted plugin channel in a project with FL's levels (Song::flPluginLevels, REA_rodada190ad.md): Fruity Wrapper's
// output gains are the host's ComputeLRVol of (the channel's pan, 2 × its volume curve) — FL's pan kernel (circular
// cos/sin, or the project's triangular law: the louder side keeps v/√2, the other falls linearly), so the centre is
// √2 × the curve and the side panned to 2 ×. The wrapper gets the pan as an integer, −64…64 (FL's renders: a channel
// pan of 1.5 / 64 and 2.5 / 64 play as 1 / 64 and 2 / 64, 0.4 / 64 as the centre), so the pan moves in steps of 1 / 64.
void flWrapperGains (float pan, float gain, bool triangular, float& left, float& right) noexcept
{
    const auto p = std::trunc (std::clamp (pan, -1.0f, 1.0f) * 64.0f) / 64.0f;
    const auto vol = gain * 2.0f;
    if (triangular)
    {
        const auto v = vol * 0.70710677f;
        if (std::signbit (p))
            left = v, right = (p + 1.0f) * v;
        else
            right = v, left = (1.0f - p) * v;
    }
    else
        flvp::panLaw (p, vol, left, right);
}

float peakOf (const float* data, int n) noexcept
{
    float peak = 0.0f;
    int i = 0;
#if defined(LYNX_X86)
    // round 190ge: four lanes at a time. The scalar form below stayed one serial chain of maxss on every compiler (it
    // runs for each insert and meter, every block). The same peak: a maximum is exact in any order, and a NaN is
    // skipped in both forms (max (NaN, m) keeps m, as `a > peak` is false for a NaN)
    if (n >= 8)
    {
        const auto mask = _mm_castsi128_ps (_mm_set1_epi32 (0x7fffffff));
        auto m0 = _mm_setzero_ps(), m1 = _mm_setzero_ps();
        for (; i + 8 <= n; i += 8)
        {
            m0 = _mm_max_ps (_mm_and_ps (_mm_loadu_ps (data + i), mask), m0);
            m1 = _mm_max_ps (_mm_and_ps (_mm_loadu_ps (data + i + 4), mask), m1);
        }
        alignas (16) float lanes[4];
        _mm_store_ps (lanes, _mm_max_ps (m0, m1));
        for (const auto a : lanes)
            peak = a > peak ? a : peak;
    }
#endif
    for (; i < n; ++i)
    {
        const auto a = std::abs (data[i]);
        peak = a > peak ? a : peak; // form the compiler vectorizes
    }

    return peak;
}

// Round 190lr (DL-108): the block's sum of squares, for the Session mixer's RMS bars (only while they show); four
// partial sums the compiler can keep in lanes
float squaresOf (const float* data, int n) noexcept
{
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    int i = 0;
    for (; i + 4 <= n; i += 4)
    {
        s0 += data[i] * data[i];
        s1 += data[i + 1] * data[i + 1];
        s2 += data[i + 2] * data[i + 2];
        s3 += data[i + 3] * data[i + 3];
    }
    for (; i < n; ++i)
        s0 += data[i] * data[i];
    const auto sum = (s0 + s1) + (s2 + s3);
    return std::isfinite (sum) ? sum : 0.0f;
}

// Round 190qh (D2-MX3): the block's sum of L·R, for the Mixer's correlation bars (only while they show)
float productsOf (const float* l, const float* r, int n) noexcept
{
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    int i = 0;
    for (; i + 4 <= n; i += 4)
    {
        s0 += l[i] * r[i];
        s1 += l[i + 1] * r[i + 1];
        s2 += l[i + 2] * r[i + 2];
        s3 += l[i + 3] * r[i + 3];
    }
    for (; i < n; ++i)
        s0 += l[i] * r[i];
    const auto sum = (s0 + s1) + (s2 + s3);
    return std::isfinite (sum) ? sum : 0.0f;
}

void meterPower (MeterBank* meters, int track, const float* l, const float* r, int n) noexcept
{
    if (meters != nullptr && meters->powerWanted.load (std::memory_order_relaxed))
        meters->accumulatePower (track, squaresOf (l, n), squaresOf (r, n), n);
    if (meters != nullptr && meters->correlationWanted.load (std::memory_order_relaxed))
        meters->accumulateCorrelation (track, productsOf (l, r, n), squaresOf (l, n), squaresOf (r, n));
}

// No NaN / inf in the block? Round 190ge: four lanes at a time. (The form before 190ge, x · 0 summed — 0 for every finite
// x — was one serial chain of scalar float additions on every compiler: the order of a float sum may not change. It ran
// after every effect slot, every block.) Round 190sp: x − x in SSE lanes, two sums, 8 samples a turn (below).
bool finiteBlock (const float* l, const float* r, int n) noexcept
{
    int k = 0;
    auto bad = false;
#if defined(LYNX_X86)
    {
        // round 190sp (the instrument guard of round 190sm made this run once per channel and block, besides once per
        // effect): x - x is exactly 0 for every finite x and NaN for an inf or a NaN, and a NaN stays in a sum, so two
        // running sums say it with a subtraction and an addition per vector (was: and, compare, or), 8 samples a turn
        auto accL = _mm_setzero_ps(), accR = _mm_setzero_ps();
        for (; k + 8 <= n; k += 8)
        {
            const auto a0 = _mm_loadu_ps (l + k), a1 = _mm_loadu_ps (l + k + 4);
            const auto b0 = _mm_loadu_ps (r + k), b1 = _mm_loadu_ps (r + k + 4);
            accL = _mm_add_ps (accL, _mm_add_ps (_mm_sub_ps (a0, a0), _mm_sub_ps (a1, a1)));
            accR = _mm_add_ps (accR, _mm_add_ps (_mm_sub_ps (b0, b0), _mm_sub_ps (b1, b1)));
        }
        for (; k + 4 <= n; k += 4)
        {
            const auto a = _mm_loadu_ps (l + k), b = _mm_loadu_ps (r + k);
            accL = _mm_add_ps (accL, _mm_sub_ps (a, a));
            accR = _mm_add_ps (accR, _mm_sub_ps (b, b));
        }
        const auto acc = _mm_add_ps (accL, accR);
        bad = _mm_movemask_ps (_mm_cmpunord_ps (acc, acc)) != 0;
    }
#endif
    for (; k < n; ++k)
        bad = bad || ! std::isfinite (l[k]) || ! std::isfinite (r[k]);
    return ! bad;
}

std::atomic<std::uint64_t> nonFiniteBlocks { 0 };
std::atomic<std::uint64_t> nonFiniteInstrumentBlocksCount { 0 }; // (round 190sm)

// Round 190wv: every sample +0.0f (all bits zero: not −0.0, not a denormal)
// (in chunks of 16, so that a block of sound — the usual case while playing — stops at its first chunk)
static bool allBitsZero (const float* l, const float* r, int n) noexcept
{
    for (int from = 0; from < n; from += 16)
    {
        std::uint32_t any = 0;
        for (int i = from, to = std::min (n, from + 16); i < to; ++i)
        {
            std::uint32_t a, b;
            std::memcpy (&a, l + i, sizeof a);
            std::memcpy (&b, r + i, sizeof b);
            any |= a | b;
        }
        if (any != 0)
            return false;
    }
    return true;
}

// Any sample above `level`? Stops at the first: with sound (the common case) it costs almost nothing.
bool anyAbove (const float* l, const float* r, int n, float level) noexcept
{
    // in blocks of 32: the inner loop vectorizes; silent chunks (the ones that scan everything) stay cheap
    int i = 0;

#if defined(LYNX_X86)
    // round 190ge: explicitly four lanes at a time (the loop below stayed scalar on every compiler); the same answer:
    // true as soon as a 32-sample chunk holds a sample above `level` (a NaN is never above it, in both forms)
    {
        const auto mask = _mm_castsi128_ps (_mm_set1_epi32 (0x7fffffff));
        const auto threshold = _mm_set1_ps (level);
        for (; i + 32 <= n; i += 32)
        {
            auto m = _mm_setzero_ps();
            for (int k = i; k < i + 32; k += 4)
                m = _mm_max_ps (_mm_max_ps (_mm_and_ps (_mm_loadu_ps (l + k), mask), _mm_and_ps (_mm_loadu_ps (r + k), mask)), m);
            if (_mm_movemask_ps (_mm_cmpgt_ps (m, threshold)) != 0)
                return true;
        }
        // round 190y8: the rest four at a time as well (blocks cut at events leave up to 31 samples: the scalar loop
        // below was a tenth of runEffects' own time in Thief at 64-sample blocks)
        auto m = _mm_setzero_ps();
        for (; i + 4 <= n; i += 4)
            m = _mm_max_ps (_mm_max_ps (_mm_and_ps (_mm_loadu_ps (l + i), mask), _mm_and_ps (_mm_loadu_ps (r + i), mask)), m);
        if (_mm_movemask_ps (_mm_cmpgt_ps (m, threshold)) != 0)
            return true;
    }
#endif
    for (; i + 32 <= n; i += 32)
    {
        float m = 0.0f;

        for (int k = i; k < i + 32; ++k)
        {
            const auto a = std::abs (l[k]), b = std::abs (r[k]);
            m = a > m ? a : m;
            m = b > m ? b : m;
        }

        if (m > level)
            return true;
    }

    for (; i < n; ++i)
        if (std::abs (l[i]) > level || std::abs (r[i]) > level)
            return true;

    return false;
}
} // namespace

namespace
{
// A Patcher-style container bakes its children (kinds, states, parameters, routing) in when it is built, so it can be
// reused only if all of that is unchanged. (It used to be rebuilt on every edit: its children's tails and delay lines
// restarted, and a fresh linear-phase child reporting its latency only after the first block made the engine re-plan
// PDC and rebuild it again, over and over — REA round 87.)
bool sameSlotSetup (const EffectSlot& a, const EffectSlot& b);

bool sameBranches (const EffectSlot& a, const EffectSlot& b)
{
    if (a.branches.size() != b.branches.size() || a.links.size() != b.links.size())
        return false;
    for (std::size_t i = 0; i < a.branches.size(); ++i)
    {
        const auto& x = a.branches[i];
        const auto& y = b.branches[i];
        if (x.gain != y.gain || x.chain.size() != y.chain.size())
            return false;
        for (std::size_t k = 0; k < x.chain.size(); ++k)
            if (! sameSlotSetup (x.chain[k], y.chain[k]))
                return false;
    }
    for (std::size_t i = 0; i < a.links.size(); ++i)
    {
        const auto& x = a.links[i];
        const auto& y = b.links[i];
        if (x.branch != y.branch || x.source != y.source || x.target != y.target || x.param != y.param || x.curve != y.curve)
            return false;
    }
    return true;
}

bool sameSlotSetup (const EffectSlot& a, const EffectSlot& b)
{
    return a.kind == b.kind && (a.kind == EffectKind::plugin || a.engineRev == b.engineRev) // (round 191o)
           && a.enabled == b.enabled && a.params == b.params && a.mix == b.mix && a.plugin.id == b.plugin.id
           && a.sidechain == b.sidechain && a.sidechain2 == b.sidechain2 && a.sendTracks == b.sendTracks && a.state == b.state && a.samplePath == b.samplePath
           && sameBranches (a, b);
}
} // namespace

bool sameContainer (const EffectSlot& a, const EffectSlot& b) { return sameBranches (a, b); }

namespace
{
std::uint64_t nowNs() noexcept
{
#if defined(__linux__)
    // diagnostics on a busy machine: LYNX_PROFILE_CPU=1 measures each unit in its thread's CPU time (renderwav)
    static const bool threadCpu = std::getenv ("LYNX_PROFILE_CPU") != nullptr;
    if (threadCpu)
    {
        timespec ts {};
        clock_gettime (CLOCK_THREAD_CPUTIME_ID, &ts);
        return (std::uint64_t) ts.tv_sec * 1000000000ull + (std::uint64_t) ts.tv_nsec;
    }
#endif
    return (std::uint64_t) std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Adds the time since `start` to `slot` when profiling (start = 0: profiling was off when the unit began)
struct UnitTimer
{
    // `blockSlowest` / `unit` (round 190gg): the block's slowest call, for the dropout log (core/Dropouts.h)
    // (rollup 0.1.28: only the live renderer reports it; the part rendered ahead (190gq) runs outside the callback, so
    // its calls are no cause of a late callback)
    UnitTimer (bool on, std::atomic<std::uint64_t>& s, std::atomic<std::uint64_t>* m = nullptr, std::atomic<std::uint64_t>* blockSlowest = nullptr,
               std::uint32_t unitId = 0) noexcept
        : slot (s), longest (m), slowest (blockSlowest), unit (unitId), start (on ? nowNs() : 0) {}
    ~UnitTimer()
    {
        if (start == 0)
            return;
        const auto used = nowNs() - start;
        slot.fetch_add (used, std::memory_order_relaxed);
        if (longest != nullptr)
        {
            auto current = longest->load (std::memory_order_relaxed);
            while (used > current && ! longest->compare_exchange_weak (current, used, std::memory_order_relaxed))
            {
            }
        }
        if (slowest != nullptr)
            dropouts::raiseSlowest (*slowest, used, unit);
    }
    std::atomic<std::uint64_t>& slot;
    std::atomic<std::uint64_t>* longest;
    std::atomic<std::uint64_t>* slowest;
    std::uint32_t unit;
    std::uint64_t start;
};
} // namespace

void RackRenderer::resetUnitTimes() noexcept
{
    for (auto& t : units->channelNs)
        t.store (0, std::memory_order_relaxed);
    for (auto& t : units->effectNs)
        t.store (0, std::memory_order_relaxed);
    for (auto& t : units->channelMaxNs)
        t.store (0, std::memory_order_relaxed);
    for (auto& t : units->effectMaxNs)
        t.store (0, std::memory_order_relaxed);
    units->processNs.store (0, std::memory_order_relaxed);
    units->processedSamples.store (0, std::memory_order_relaxed);
}

void RackRenderer::prepare (double sr, int maxBlockSize)
{
    lowLatencySkipped.assign ((std::size_t) maxMixerTracks * maxEffectSlots, 0);
    goalGlideAmount.resize ((std::size_t) maxMixerTracks * maxEffectSlots);
    goalGlideEffect.resize ((std::size_t) maxMixerTracks * maxEffectSlots);
    smartDisable.resize ((std::size_t) maxMixerTracks * maxEffectSlots);
    slotFades.resize ((std::size_t) maxMixerTracks * maxEffectSlots); // (round 190qh)
    forgetLevels();
    switchFade = switchFadeSamples (sr);
    trackEqs.assign ((std::size_t) maxMixerTracks, {});
    { // (round 190zk: moveTracks' copies)
        auto scratch = std::make_unique<TrackMoveScratch>();
        scratch->eqs.resize (trackEqs.size());
        scratch->smart.resize (smartDisable.size());
        scratch->fades.resize (slotFades.size());
        scratch->glide.resize (goalGlideAmount.size());
        scratch->glideEffect.resize (goalGlideEffect.size());
        scratch->lowLatency.resize (lowLatencySkipped.size());
        moveScratch = std::move (scratch);
    }
    { // (round 190zq: moveChannelState's copies)
        auto scratch = std::make_unique<ChannelMoveScratch>();
        scratch->layerPick.resize ((std::size_t) maxChannels * 128);
        channelMoveScratch = std::move (scratch);
    }
    tapBuffers.assign ((std::size_t) RackState::maxSendTaps * 2 * chunkCapacity, 0.0f);
    sampleRate = sr;
    blockCapacity = std::max (64, maxBlockSize);
    {
        // (round 190gn: as many channels / inserts as reserved, the state last played or the minimum; a mixer buffer
        // holds one chunk, the most process() mixes at once)
        const std::scoped_lock l (bufferLock);
        auto channels = std::max (reservedChannels.load(), minBufferChannels);
        auto tracks = std::max (reservedTracks.load(), minBufferTracks);
        if (lastState != nullptr)
        {
            channels = std::max (channels, (int) std::min<std::size_t> (lastState->instruments.size(), (std::size_t) maxChannels));
            tracks = std::max (tracks, (int) std::min<std::size_t> (lastState->song.mixer.size(), (std::size_t) maxMixerTracks));
        }
        const auto frames = std::min (blockCapacity, chunkCapacity);
        reservedChannels.store (channels);
        reservedTracks.store (tracks);
        preparedFrames.store (frames);
        bufferExchange.collectGarbage();
        bufferExchange.publish (makeBuffers (channels, tracks, frames));
        // (issue #236's note properties: every channel's back to "none yet", as the full tables were made afresh here)
        for (auto& block : ownedProps)
            if (block != nullptr)
                *block = {};
        ensureProps (channels);
    }
    // (round 190gp: the lazy-zero flags of the inserts and the shared silent block a reader of an unwritten insert gets)
    for (auto& slot : trackUnwritten.v)
        slot.fill (0);
    // round 190kz: the units' plugin parameter bindings (built on the audio thread for each state: no allocation there)
    unitParamStart.assign ((std::size_t) maxChannels + maxMixerTracks + 1, 0);
    unitParams.assign (4096, 0);
    unitParamsState = nullptr;
    // round 190lv: the live controllers' two rounds (built with the bindings, same rule)
    liveInA.assign ((std::size_t) graphCapacity, 0);
    liveSourceStart.assign ((std::size_t) graphCapacity + 1, 0);
    liveSources.assign ((std::size_t) RackState::maxAutomations, 0);
    liveRootsA.assign ((std::size_t) graphCapacity, 0);
    liveRootsB.assign ((std::size_t) graphCapacity, 0);
    livePendingB.assign ((std::size_t) graphCapacity, 0);
    zeroBlock.assign ((std::size_t) blockCapacity, 0.0f);
    hwScratch.assign (2 * (std::size_t) blockCapacity, 0.0f);
    bedBuffers.assign ((std::size_t) (surround::maxChannels - 2 + 2) * (std::size_t) blockCapacity, 0.0f); // (round 190ya)
    bedGainSet = false;
    layerPick.assign ((std::size_t) maxChannels * 128, (std::int16_t) -1);
    voiceOrderScratch.assign ((std::size_t) maxChannels, {});
    heldScratch.assign ((std::size_t) maxChannels, {});
    polyLayers.assign ((std::size_t) maxChannels, {});
    polyScratch.assign ((std::size_t) maxChannels, {});

    if (lastState != nullptr)
    {
        for (std::size_t c = 0; c < lastState->instruments.size(); ++c)
            if (! foreignChannel ((int) c))
                lastState->instruments[c]->prepare (sr);

        for (std::size_t t = 0; t < lastState->effects.size(); ++t)
            if (! foreignTrack ((int) t))
                for (auto& effect : lastState->effects[t])
                    effect->prepare (sr);
    }
}

float* RackRenderer::rawTrackBuffer (int track, int channel) noexcept
{
    return buffers->mix.data() + ((std::size_t) track * 2 + (std::size_t) channel) * (std::size_t) buffers->frames + (std::size_t) pieceOffset.get();
}

std::unique_ptr<const RackRenderer::Buffers> RackRenderer::makeBuffers (int channels, int tracks, int frames)
{
    auto b = std::make_unique<Buffers>();
    b->channels = std::clamp (channels, 1, maxChannels);
    b->tracks = std::clamp (tracks, 1, maxMixerTracks);
    b->frames = std::clamp (frames, 1, chunkCapacity);
    b->channel.assign ((std::size_t) b->channels * 2 * chunkCapacity, 0.0f);
    b->scratch.assign ((std::size_t) b->tracks * 2 * chunkCapacity, 0.0f);
    b->mix.assign ((std::size_t) b->tracks * 2 * (std::size_t) b->frames, 0.0f);
    return b;
}

// Round 190ql (perf 8): the note-property blocks of channels 0 … channels − 1 that are missing are made (each published
// before it can be looked up: release here, acquire in propsOf), and the mirror (the render-ahead's renderer) gets the
// same. Blocks stay until the renderer goes away. Caller holds bufferLock.
void RackRenderer::ensureProps (int channels)
{
    channels = std::clamp (channels, 0, maxChannels);
    if (channels > propsCount.load (std::memory_order_relaxed))
    {
        if (ownedProps.size() < (std::size_t) channels)
            ownedProps.resize ((std::size_t) channels);
        for (auto c = (std::size_t) propsCount.load (std::memory_order_relaxed); c < (std::size_t) channels; ++c)
        {
            if (ownedProps[c] == nullptr)
                ownedProps[c] = std::make_unique<ChannelProps>();
            channelProps[c].store (ownedProps[c].get(), std::memory_order_release);
        }
        propsCount.store (channels, std::memory_order_release);
    }
    if (propsMirror != nullptr)
    {
        const std::scoped_lock l (propsMirror->bufferLock);
        propsMirror->ensureProps (channels);
    }
}

void RackRenderer::setPropsMirror (RackRenderer* mirror)
{
    const std::scoped_lock l (bufferLock);
    propsMirror = mirror;
    if (mirror != nullptr)
        ensureProps (propsCount.load());
}

namespace
{
// what a state's blocks index the buffers by (process: channels < min (instruments, channels, maxChannels); inserts
// < max (1, mixer size), at most maxMixerTracks)
std::pair<int, int> bufferNeeds (const RackState& state) noexcept
{
    const auto channels = (int) std::min ({ state.instruments.size(), state.song.channels.size(), (std::size_t) RackRenderer::maxChannels });
    const auto tracks = std::clamp ((int) state.song.mixer.size(), 1, maxMixerTracks);
    return { std::max (1, channels), tracks };
}
} // namespace

void RackRenderer::reserveFor (const RackState& state)
{
    const auto [channels, tracks] = bufferNeeds (state);
    const std::scoped_lock l (bufferLock);
    reserving.store (true);
    bufferExchange.collectGarbage();
    if (channels <= reservedChannels.load() && tracks <= reservedTracks.load())
        return;
    const auto up = [] (int n, int limit) { return std::min (limit, (n + 31) / 32 * 32); };
    reservedChannels.store (std::max (reservedChannels.load(), up (channels, maxChannels)));
    reservedTracks.store (std::max (reservedTracks.load(), up (tracks, maxMixerTracks)));
    ensureProps (reservedChannels.load()); // (round 190ql: before the state that uses them is published)
    if (preparedFrames.load() > 0) // (not prepared yet: prepare() makes them at this size)
        bufferExchange.publish (makeBuffers (reservedChannels.load(), reservedTracks.load(), preparedFrames.load()));
}

bool RackRenderer::buffersFor (const RackState& state) noexcept
{
    const auto [channels, tracks] = bufferNeeds (state);
    buffers = bufferExchange.acquire();
    const auto fits = [&] { return buffers != nullptr && buffers->channels >= channels && buffers->tracks >= tracks; };
    if (fits())
        return true;
    if (reserving.load (std::memory_order_relaxed)) // (never: reserveFor ran before the state was published)
        return false;
    // a renderer without reserveFor (offline, tools, tests): grown here, on the rendering thread
    try
    {
        const std::scoped_lock l (bufferLock);
        reservedChannels.store (std::max (reservedChannels.load(), channels));
        reservedTracks.store (std::max (reservedTracks.load(), tracks));
        ensureProps (reservedChannels.load());
        bufferExchange.collectGarbage();
        bufferExchange.publish (makeBuffers (reservedChannels.load(), reservedTracks.load(), std::max (1, preparedFrames.load())));
    }
    catch (...)
    {
        return false;
    }
    buffers = bufferExchange.acquire();
    return fits();
}

float* RackRenderer::trackBuffer (int track, int channel) noexcept
{
    if (trackZeros (track)) // (round 190gp: the zeros of a buffer nobody wrote this chunk, stored now)
    {
        trackUnwritten[(std::size_t) track] = 0;
        std::memset (rawTrackBuffer (track, 0), 0, sizeof (float) * (std::size_t) trackSamples);
        std::memset (rawTrackBuffer (track, 1), 0, sizeof (float) * (std::size_t) trackSamples);
    }
    return rawTrackBuffer (track, channel);
}

const float* RackRenderer::trackInput (int track, int channel) noexcept
{
    return trackZeros (track) ? zeroBlock.data() : rawTrackBuffer (track, channel);
}

float* RackRenderer::tapBuffer (int tap, int side) noexcept
{
    return tapBuffers.data() + ((std::size_t) tap * 2 + (std::size_t) side) * chunkCapacity + (std::size_t) pieceOffset.get();
}

// the channel's PITCH knob as it plays now (cents, with the root / stretch shift configure() gave the engine): its
// automation when it has one (round 190py), the knob otherwise
// (round 190zu-A: inlined into its two callers, as into renderChannel alone before)
[[gnu::always_inline]] inline float RackRenderer::channelKnobCents (const RackState& state, int channel) const noexcept
{
    const auto& c = state.song.channels[(std::size_t) channel];
    if (state.hasAutomation && (std::size_t) channel < state.channelPitchAuto.size() && state.channelPitchAuto[(std::size_t) channel] >= 0)
    {
        const auto v = automationValues[(std::size_t) state.channelPitchAuto[(std::size_t) channel]];
        if (! std::isnan (v))
            return (channelPitchShift (c) + channelPitchSemitones (c, v)) * 100.0f;
    }
    return c.sampler.pitch * 100.0f;
}

float RackRenderer::automated (int automation, float base) const noexcept
{
    if (automation < 0)
        return base;

    const auto v = automationValues[(std::size_t) automation];
    return std::isnan (v) ? base : v;
}

// Round 190tk (FL's automation timing; docs/analise/REA_rodada190tk.md). Measurement switches: LYNX_AUTOTIME = off: LYNX's
// own timing for every song; = <ppq>: FL's timing on ticks of that PPQ for every song; unset: the song's flAutomationPpq.
// LYNX_AUTOTIME_CUTS = all: a piece ends at every FL tick; = 0: at none (the value of the FL tick each piece starts in,
// for the whole piece); unset: where a value may change (RackState::flChangeTicks) — the same samples as "all".
// LYNX_AUTOTIME_CLOCK = nearest: FL's tick of a sample by the nearest-sample rule only (round 190tk's prototype), not the
// exact running sum (RackRenderer::FlTickClock).
double RackRenderer::flAutomationTicks (const Song& song) noexcept
{
    return flAutomationTicksOf (song);
}

double flAutomationTicksOf (const Song& song) noexcept
{
    static const int forced = [] {
        const char* e = std::getenv ("LYNX_AUTOTIME");
        if (e == nullptr || *e == 0)
            return -1;
        return std::string (e) == "off" ? 0 : std::max (0, std::atoi (e));
    }();
    const auto p = forced >= 0 ? forced : song.flAutomationPpq;
    return p > 0 ? (double) ppq / (double) p : 0.0;
}

int RackRenderer::flAutomationCuts() noexcept
{
    static const int mode = [] {
        const char* e = std::getenv ("LYNX_AUTOTIME_CUTS");
        if (e == nullptr || *e == 0)
            return 1;
        return std::string (e) == "all" ? 2 : std::atoi (e) != 0 ? 1 : 0;
    }();
    return mode;
}

// The FL tick a sample whose song position is `tick` belongs to: FL's tick k starts at the sample nearest k ticks
double RackRenderer::flTickOf (double tick, double tps, double flT) noexcept
{
    return std::floor ((tick + 0.5 * tps) / flT + 1.0e-9);
}


std::int64_t RackRenderer::FlTickClock::start (std::int64_t j) noexcept
{
    if (j <= 0)
        return 0;
    if (j <= last - (std::int64_t) starts.size()) // (further back than the ring keeps: sum again from the origin)
        last = -1;
    while (last < j)
    {
        acc = ++last == 0 ? 0.0 : acc + spt;
        starts[(std::size_t) (last % (std::int64_t) starts.size())] = std::llrint (acc);
    }
    return starts[(std::size_t) (j % (std::int64_t) starts.size())];
}

std::int64_t RackRenderer::FlTickClock::tickAt (std::int64_t pos) noexcept
{
    auto j = std::max<std::int64_t> (0, (std::int64_t) std::floor ((double) pos / spt));
    while (start (j + 1) <= pos)
        ++j;
    while (j > 0 && start (j) > pos)
        --j;
    return origin + j;
}

std::int64_t RackRenderer::flTickOfPiece (const RackState& state, double tick, std::int64_t gridPos, double tps) noexcept
{
    if (flClock.exact && gridPos >= 0)
        return flClock.tickAt (gridPos);
    return (std::int64_t) flTickOf (tick, tps, state.flTick);
}

int RackRenderer::samplesToFlTickAt (const RackState& state, double tick, std::int64_t gridPos, double tps, std::int64_t to) noexcept
{
    if (flClock.exact && gridPos >= 0)
    {
        const auto s = to >= flClock.origin ? flClock.start (to - flClock.origin) - gridPos : 1;
        return (int) std::clamp<std::int64_t> (s, 1, 1000000000);
    }
    const auto s = std::ceil (((double) to * state.flTick - tick) / tps - 0.5 - 1.0e-9);
    return s >= 1.0e9 ? 1000000000 : std::max (1, (int) s);
}

// Whether grid sample `gridPos` (song position `tick`) is the first sample of an FL tick a piece is cut at (mode 2: any,
// mode 1: one where a value may change)
bool RackRenderer::flCutStartsAt (const RackState& state, double tick, std::int64_t gridPos, double tps, int mode) noexcept
{
    const auto k = flTickOfPiece (state, tick, gridPos, tps);
    const auto first = flClock.exact && gridPos >= 0 ? k >= flClock.origin && flClock.start (k - flClock.origin) == gridPos
                                                     : (std::int64_t) flTickOf (tick - tps, tps, state.flTick) < k;
    if (! first)
        return false;
    if (mode == 2)
        return true;
    const auto& changes = state.flChangeTicks;
    const auto it = std::lower_bound (changes.begin(), changes.end(), k,
                                      [] (const std::pair<std::int64_t, std::int64_t>& r, std::int64_t v) { return r.second < v; });
    return it != changes.end() && it->first <= k;
}

// Inside FL's change ranges a piece is not cut at 128 samples, only at FL's ticks and the export blocks (FL's own blocks
// are its ticks): the values move per FL tick there anyway, and the 128 cuts would only add pieces (Thief: +3.5 %
// instructions with them, +0.8 % without). LYNX_AUTOTIME_GRID=128 keeps them (measurements).
bool RackRenderer::flTicksGrid() noexcept
{
    static const bool on = [] { const char* e = std::getenv ("LYNX_AUTOTIME_GRID"); return e == nullptr || std::string (e) != "128"; }();
    return on;
}

// whether the FL tick of a position is inside RackState::flChangeTicks
bool RackRenderer::flInRange (const RackState& state, double tick, std::int64_t gridPos, double tps) noexcept
{
    const auto k = flTickOfPiece (state, tick, gridPos, tps);
    const auto& changes = state.flChangeTicks;
    const auto it = std::lower_bound (changes.begin(), changes.end(), k,
                                      [] (const std::pair<std::int64_t, std::int64_t>& r, std::int64_t v) { return r.second < v; });
    return it != changes.end() && it->first <= k;
}

// How many samples from a piece's start to the first sample of the FL tick it is cut at: FL's next tick (mode 2), or
// (mode 1) the next one where a value may change (RackState::flChangeTicks): the same boundaries, fewer of them
int RackRenderer::samplesToFlCut (const RackState& state, double tick, std::int64_t gridPos, double tps, int mode) noexcept
{
    const auto k = flTickOfPiece (state, tick, gridPos, tps) + 1;
    auto c = k;
    if (mode != 2)
    {
        const auto& changes = state.flChangeTicks;
        const auto it = std::lower_bound (changes.begin(), changes.end(), k,
                                          [] (const std::pair<std::int64_t, std::int64_t>& r, std::int64_t v) { return r.second < v; });
        if (it == changes.end())
            return 1000000000;
        c = std::max (k, it->first);
    }
    return samplesToFlTickAt (state, tick, gridPos, tps, c);
}

namespace
{
// Value of an automation slot at a song position, as FL plays it (FL renders, issue #97, REA_rodada177b.md): where clips
// of the target play, the one that started last (same start: the lowest automation); between clips, the end of the clip
// that ended last, whichever automation it belongs to; before the first clip, NaN: the control's own value. Depends only
// on position, so playing from any point (or exporting) gives the same result.
// round 190ov: a link's value through its scale (Automation::Link::scaled)
float linkScaled (const std::vector<float>& scale, float v) noexcept
{
    v = std::clamp (v, 0.0f, 1.0f);
    if (scale.size() < 2)
        return v;
    const auto x = v * (float) (scale.size() - 1);
    const auto i = std::min ((std::size_t) x, scale.size() - 2);
    const auto f = x - (float) i;
    return std::clamp (scale[i] + (scale[i + 1] - scale[i]) * f, 0.0f, 1.0f);
}

// round 190ov: the value of a target several clips drive (RackState::LinkSlot::members), as automationValueAt picks the
// clip of a group, then through that clip's link (1:1 for an automation of that one target)
float linkGroupValueAt (const RackState& state, const RackState::LinkSlot& link, double tick, double evalTick = -1.0) noexcept
{
    const auto& song = state.song;
    const Clip* playing = nullptr;
    const Clip* ended = nullptr;
    const RackState::LinkMember* playingMember = nullptr;
    const RackState::LinkMember* endedMember = nullptr;
    for (const auto& member : link.members)
        for (const auto i : state.automationClips[(std::size_t) member.automation]) // sorted by start
        {
            const auto& c = song.playlist[(std::size_t) i];
            if (tick < (double) c.start)
                break;
            if (tick < (double) c.end())
            {
                if (playing == nullptr || c.start > playing->start)
                    playing = &c, playingMember = &member;
            }
            else if (ended == nullptr || c.end() > ended->end() || (c.end() == ended->end() && c.start > ended->start))
                ended = &c, endedMember = &member;
        }
    const auto through = [] (const RackState::LinkMember& m, float v) noexcept {
        return m.link < 0 ? v : linkScaled (m.scale, m.formula.map (v));
    };
    if (playing != nullptr)
    {
        // (round 190tk: FL's timing reads the playing clip one tick on, at most at its end)
        const auto at = evalTick >= 0.0 ? std::min (evalTick, (double) playing->end()) : tick;
        return through (*playingMember, song.automations[(std::size_t) playingMember->automation].playAt (at - (double) playing->start + (double) playing->offset, at));
    }
    if (ended != nullptr)
        return through (*endedMember, song.automations[(std::size_t) endedMember->automation].playAt ((double) (ended->length + ended->offset), (double) ended->end()));
    return std::numeric_limits<float>::quiet_NaN();
}

// evalTick >= 0 (round 190tk, FL's automation timing): the clip that plays at `tick` is read at evalTick (FL's clip cursor
// moves one tick before the value is read), at most at its end
// Round 190zq (automation pieces): automationCurveAt finds a point's segment by walking the points from the first, at every
// piece of every automation (the automation perfbench: ~20 instructions / sample, a 256-point clip walked half way each
// time). For an automation whose points are in tick order (RackState::automationSorted, checked when the snapshot is
// built) the segment is found by halving: the same segment (the first point after `tick`), then the same arithmetic.
float curveAtSorted (const std::vector<AutomationPoint>& points, double tick) noexcept
{
    if (points.empty())
        return 0.5f;
    if (tick <= (double) points.front().tick)
        return points.front().value;
    const auto it = std::upper_bound (points.begin() + 1, points.end(), tick,
                                      [] (double t, const AutomationPoint& p) { return t < (double) p.tick; });
    if (it == points.end())
        return points.back().value;
    const auto i = (std::size_t) (it - points.begin());
    const auto& a = points[i - 1];
    const auto& b = points[i];
    const auto span = (double) std::max<std::int64_t> (1, b.tick - a.tick);
    const auto x = (tick - (double) a.tick) / span;
    if (a.mode == AutomationPoint::legacyCurve || (a.mode == 0 && a.tension == 0.0f))
    {
        auto t = (float) x;
        if (a.tension != 0.0f)
            t = std::pow (t, std::pow (2.0f, a.tension * 3.0f));
        return a.value + (b.value - a.value) * t;
    }
    return (float) ((double) a.value + ((double) b.value - (double) a.value) * automationSegmentShape (points, i - 1, x));
}

// Automation::playAt, with the halving search where the points are in order
float playAutomation (const RackState& state, int automation, double tick, double songTick) noexcept
{
    const auto& a = state.song.automations[(std::size_t) automation];
    if ((std::size_t) automation >= state.automationSorted.size() || state.automationSorted[(std::size_t) automation] == 0)
        return a.playAt (tick, songTick);
    const auto value = curveAtSorted (a.points, tick);
    const auto v = a.lfo.on ? a.lfo.apply (value, tick, songTick) : value;
    return a.reranged() ? a.rerange (v) : v;
}

float automationValueAt (const RackState& state, int slot, double tick, double evalTick = -1.0) noexcept
{
    const auto& song = state.song;
    const auto& group = state.automationGroups[(std::size_t) slot];
    const Clip* playing = nullptr;
    const Clip* ended = nullptr;
    int playingAutomation = -1, endedAutomation = -1;

    const auto visit = [&] (const Clip& c, int a) {
        if (tick < (double) c.end())
        {
            if (playing == nullptr || c.start > playing->start)
                playing = &c, playingAutomation = a;
        }
        else if (ended == nullptr || c.end() > ended->end() || (c.end() == ended->end() && c.start > ended->start))
            ended = &c, endedAutomation = a;
    };
    const auto scan = [&] (int a) {
        for (const auto i : state.automationClips[(std::size_t) a]) // sorted by start
        {
            const auto& c = song.playlist[(std::size_t) i];
            if (tick < (double) c.start)
                break;
            visit (c, a);
        }
        // round 190ow (DE-123): the clips its steps / notes start play by the same rule (the one started last wins)
        if ((std::size_t) a < state.triggerClips.size())
            for (const auto& c : state.triggerClips[(std::size_t) a]) // sorted by start
            {
                if (tick < (double) c.start)
                    break;
                visit (c, a);
            }
    };

    if (group.empty())
        scan (slot);
    else
        for (const auto a : group) // ascending: the lowest automation keeps a tie
            scan (a);

    if (playing != nullptr)
    {
        const auto at = evalTick >= 0.0 ? std::min (evalTick, (double) playing->end()) : tick;
        return playAutomation (state, playingAutomation, at - (double) playing->start + (double) playing->offset, at); // (+ its LFO: round 177b)
    }
    if (ended != nullptr)
        return playAutomation (state, endedAutomation, (double) (ended->length + ended->offset), (double) ended->end());
    return std::numeric_limits<float>::quiet_NaN();
}
} // namespace

void RackRenderer::setOverriddenSlots (const std::vector<int>& slots) noexcept
{
    std::array<std::uint32_t, RackState::maxAutomations / 32> bits {};
    for (const auto s : slots)
        if (s >= 0 && s < RackState::maxAutomations)
            bits[(std::size_t) s / 32] |= 1u << ((unsigned) s % 32);
    for (std::size_t i = 0; i < bits.size(); ++i)
        overridden[i].store (bits[i], std::memory_order_relaxed);
    anyOverridden.store (! slots.empty(), std::memory_order_release);
}

void RackRenderer::setReleasedSlots (const std::vector<int>& slots) noexcept
{
    std::array<std::uint32_t, RackState::maxAutomations / 32> bits {};
    for (const auto s : slots)
        if (s >= 0 && s < RackState::maxAutomations)
            bits[(std::size_t) s / 32] |= 1u << ((unsigned) s % 32);
    for (std::size_t i = 0; i < bits.size(); ++i)
        released[i].store (bits[i], std::memory_order_relaxed);
    anyReleased.store (! slots.empty(), std::memory_order_release);
}

void RackRenderer::clearOverriddenValues() noexcept
{
    const auto touched = anyOverridden.load (std::memory_order_acquire), moved = anyReleased.load (std::memory_order_acquire);
    if (! touched && ! moved)
        return;
    for (std::size_t w = 0; w < overridden.size(); ++w)
        if (auto bits = (touched ? overridden[w].load (std::memory_order_relaxed) : 0u) | (moved ? released[w].load (std::memory_order_relaxed) : 0u); bits != 0)
            for (unsigned b = 0; b < 32; ++b)
                if ((bits & (1u << b)) != 0)
                    automationValues[w * 32 + b] = std::numeric_limits<float>::quiet_NaN(); // the control's own value
}

// Round 190gh (B7): where the song is for its automation and tempo: within the song (the transport wraps at its end),
// except while it plays on past its end (a real-time bounce, a linear recording: PlayFlags::linear), where the
// values hold as the song ended them — as an export's tail does — instead of starting over from the song's start.
namespace
{
double linearSongTick (bool linear, double startTick, double length) noexcept
{
    if (linear)
        return std::max (0.0, startTick);
    return std::fmod (std::max (0.0, startTick), length);
}
} // namespace

float RackRenderer::automationValueForCheck (int slot) const noexcept
{
    return slot >= 0 && slot < RackState::maxAutomations ? automationValues.v[0][(std::size_t) slot] : std::numeric_limits<float>::quiet_NaN();
}

void RackRenderer::updateAutomation (const RackState& state, double startTick) noexcept
{
    const auto& song = state.song;

    // controllers (live sources): the effect's output at the end of the previous block, in any mode
    for (const auto a : state.liveAutomations)
    {
        const auto& automation = song.automations[(std::size_t) a];
        const auto& src = automation.source;
        if (src.channel >= 0 ? foreignChannel (src.channel) : foreignTrack (src.track))
            continue; // (render-ahead: that unit's renderer works it out; what it drives is that renderer's too)
        // (round 190lv: a batched block's piece >= 1 holds a placeholder here, the source writes the value into the piece's
        // slot right after it rendered the piece before: runGraphRound / processBatched)
        // (round 190qz: a source that has sent nothing yet leaves the target its own value — NaN — as FL's controllers do)
        if (src.channel >= 0)
        {
            if (src.channel < (int) state.instruments.size() && state.instruments[(std::size_t) src.channel] != nullptr)
            {
                const auto& source = *state.instruments[(std::size_t) src.channel];
                automationValues[(std::size_t) a] = deferLive ? 0.0f
                                                    : source.controlSent (src.output) ? automation.mapLive (source.controlOutput (src.output))
                                                                                      : std::numeric_limits<float>::quiet_NaN();
            }
        }
        else if (src.track < (int) state.effects.size() && src.slot >= 0 && src.slot < (int) state.effects[(std::size_t) src.track].size()
            && state.effects[(std::size_t) src.track][(std::size_t) src.slot] != nullptr)
        {
            const auto& source = *state.effects[(std::size_t) src.track][(std::size_t) src.slot];
            automationValues[(std::size_t) a] = deferLive ? 0.0f
                                                : source.controlSent (src.output) ? automation.mapLive (source.controlOutput (src.output))
                                                                                  : std::numeric_limits<float>::quiet_NaN();
        }
    }
    if (deferLive)
        pieces[(std::size_t) pieceSlot()].liveDeferred = true;

    // pattern events: in pattern mode the current pattern's (looped); in song mode those of the pattern clip
    // that covers the position. Elsewhere the value holds.
    if (! state.eventLanes.empty())
    {
        if (song.mode != PlayMode::song)
        {
            const auto current = song.currentPattern;

            if (current >= 0 && current < (int) song.patterns.size())
            {
                const auto& pattern = song.patterns[(std::size_t) current];
                const auto length = playedPatternLength (song);
                const auto t = std::fmod (std::max (0.0, startTick), length);

                for (const auto& lane : state.eventLanes)
                    if (lane.pattern == current)
                        automationValues[(std::size_t) (lane.shared >= 0 ? lane.shared : lane.slot)] = pattern.events[(std::size_t) lane.lane].valueAt (t);
            }
        }
        else
        {
            const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
            const auto tick = linearSongTick (playFlags.linear, startTick, length);

            // inside a clip of the pattern: its events; after one: the value it ended with; before the first:
            // no value (the target's own). Depends only on the position, like automation clips.
            // (the lane's value and the start of its pattern's clip that gave it; −∞ before the first)
            const auto laneValue = [&] (const RackState::EventLane& lane, double& from) noexcept {
                const auto& events = song.patterns[(std::size_t) lane.pattern].events[(std::size_t) lane.lane];
                auto value = std::numeric_limits<float>::quiet_NaN();
                from = -std::numeric_limits<double>::infinity();

                for (auto i : state.patternClips[(std::size_t) lane.pattern]) // sorted by start
                {
                    const auto& c = song.playlist[(std::size_t) i];

                    if (tick < (double) c.start)
                        break;

                    // a stretched clip loops its pattern (LYNX extra stretchedClipsLoop, issue #25), its events too
                    const auto period = (std::size_t) lane.pattern < state.schedule.patternLength.size() ? state.schedule.patternLength[(std::size_t) lane.pattern] : 0;
                    value = events.valueAt (patternTickInClip (c, tick < (double) c.end() ? tick : (double) c.end() - 1.0, period));
                    from = (double) c.start;
                }
                return value;
            };
            for (const auto& lane : state.eventLanes)
                if (lane.shared < 0)
                {
                    double from = 0.0;
                    automationValues[(std::size_t) lane.slot] = laneValue (lane, from);
                }
            // round 190om: a target several patterns' lanes drive takes the value of the pattern whose clip started last
            for (const auto& group : state.sharedLanes)
            {
                auto best = -std::numeric_limits<double>::infinity();
                auto value = std::numeric_limits<float>::quiet_NaN();
                for (const auto k : group) // (the bound lane first: it wins a tie, as it did alone)
                {
                    double from = 0.0;
                    const auto v = laneValue (state.eventLanes[(std::size_t) k], from);
                    if (from > best)
                        best = from, value = v;
                }
                automationValues[(std::size_t) state.eventLanes[(std::size_t) group.front()].shared] = value;
            }

            // round 190mx (GitHub #198, Live's clip envelopes): a pattern clip the clip grid plays drives its pattern's
            // events at its own position (position 0 at anchor + k·length on the launcher's clock), as Session Record
            // writes them; the grid's clip takes the track over, so it wins over the Playlist's value
            if (state.clipLauncher != nullptr && song.clipGrid && state.clipLauncher->anyPlaying.load (std::memory_order_relaxed))
            {
                const auto& rt = *state.clipLauncher;
                const auto& grid = *song.clipGrid;
                for (const auto& c : grid.clips)
                {
                    if (c.kind != ClipKind::pattern || c.length <= 0 || c.pattern < 0 || c.pattern >= (int) song.patterns.size()
                        || song.patterns[(std::size_t) c.pattern].events.empty() || c.track < 0 || c.track >= launcher::maxTracks
                        || c.gridSlot < 0 || c.gridSlot >= (int) grid.slots.size())
                        continue;
                    const auto& view = rt.tracks[(std::size_t) c.track];
                    if (view.playing.load (std::memory_order_relaxed) != grid.slots[(std::size_t) c.gridSlot].scene)
                        continue;
                    auto at = std::fmod (rt.clock - view.anchor.load (std::memory_order_relaxed), (double) c.length);
                    if (at < 0.0)
                        at += (double) c.length;
                    const auto local = (double) c.offset + at;
                    for (const auto& lane : state.eventLanes)
                        if (lane.pattern == c.pattern)
                            automationValues[(std::size_t) (lane.shared >= 0 ? lane.shared : lane.slot)] = song.patterns[(std::size_t) c.pattern].events[(std::size_t) lane.lane].valueAt (local);
                }
            }
        }
    }

    // in pattern mode the Playlist does not play: values stay as they were
    if (song.mode != PlayMode::song)
    {
        // round 190ow (DE-123): except the automation clips the current pattern's steps / notes start (FL plays them in
        // Pattern mode as in Song mode)
        const auto triggered = state.patternTriggers && updatePatternTriggers (state, startTick);
        compensateTick = -1.0;
        clearOverriddenValues();
        if (triggered)
        {
            applyOrDeferParams (state, 0, true);
            return;
        }
        // only the plugin parameters driven by pattern events and by live controllers (links: FL's work in any mode,
        // round 165)
        if (! state.eventLanes.empty() || ! state.liveAutomations.empty())
            applyOrDeferParams (state, std::min<int> ((int) song.automations.size(), RackState::maxAutomations), true);
        return;
    }

    const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
    const auto tick = linearSongTick (playFlags.linear, startTick, length);
    // round 190tk (FL's automation timing, prototype): the FL tick this piece is in; the clip that plays at its start is
    // read at its end, and the value holds for the whole tick (process() cuts the pieces at FL's ticks)
    auto selectTick = tick, evalTick = -1.0;
    if (const auto flT = state.flTick; flT > 0.0)
    {
        const auto k = (double) flTickOfPiece (state, tick, timedGridPos, ticksPerSample (bpm, sampleRate));
        selectTick = k * flT;
        evalTick = (k + 1.0) * flT;
    }

    for (std::size_t a = 0; a < state.automationClips.size(); ++a)
        if (state.positional ((int) a) && state.automationFollowers[a] == 0) // (round 190ow: triggered clips too)
            automationValues[a] = automationValueAt (state, (int) a, selectTick, evalTick);
    // round 190gw: an automation's target links take its value through their formulas (NaN: the targets' own values);
    // round 190ov: then their scales, and a target several clips drive takes the one that plays
    for (const auto& link : state.linkSlots)
    {
        if (! link.members.empty())
        {
            automationValues[(std::size_t) link.slot] = linkGroupValueAt (state, link, selectTick, evalTick);
            continue;
        }
        const auto v = automationValues[(std::size_t) link.automation];
        automationValues[(std::size_t) link.slot] = std::isnan (v) ? v : linkScaled (link.scale, link.formula.map (v));
    }

    // automation lanes (round 177b): the lane's curve in song time, except where a clip of the same target plays
    for (const auto& lane : state.laneAutomations)
    {
        auto value = std::numeric_limits<float>::quiet_NaN();
        for (const auto peer : lane.clipPeers)
            for (const auto i : state.automationClips[(std::size_t) peer])
                if (const auto& c = song.playlist[(std::size_t) i]; tick >= (double) c.start && tick < (double) c.end())
                {
                    auto slot = peer;
                    for (const auto& held : lane.clipSlots) // (a follower of a group: the slot holder has the value)
                        if (held.first == peer)
                            slot = held.second;
                    value = automationValues[(std::size_t) slot];
                    break;
                }
        automationValues[(std::size_t) lane.automation] = std::isnan (value) ? song.automations[(std::size_t) lane.automation].valueAt (tick) : value;
    }

    // Performance mode: the launched automation clips (the last block's passes) drive their automation
    if (perfRunning)
        for (int i = 0; i < perfPlayer.virtualCount(); ++i)
        {
            const auto& v = perfPlayer.virtualClip (i).clip;
            if (v.kind != ClipKind::automation || v.automation < 0 || v.automation >= (int) song.automations.size()
                || v.automation >= RackState::maxAutomations)
                continue;
            const auto local = std::clamp (perfClock - (double) v.start, 0.0, (double) v.length);
            automationValues[(std::size_t) v.automation] = song.automations[(std::size_t) v.automation].playAt (local + (double) v.offset, perfClock);
        }

    compensateTick = tick;
    compensateTicksPerSample = song.autoPdc && song.compensateAutomations && ! perfRunning && ! state.pdc.slotInput.empty() && state.sampleRate > 0.0
                                   ? bpm / 60.0 * (double) ppq / state.sampleRate
                                   : 0.0;
    clearOverriddenValues();
    applyOrDeferParams (state, 0, false);
}

namespace
{
// round 190zu-A: an automation lane's value at a song position, as updateAutomation works it out (a clip of the lane's
// target that plays there wins, its value as that clip's slot has it; else the lane's own curve)
float laneValueAt (const RackState& state, const RackState::LanePlay& lane, double tick) noexcept
{
    const auto& song = state.song;
    for (const auto peer : lane.clipPeers)
        for (const auto i : state.automationClips[(std::size_t) peer])
            if (const auto& c = song.playlist[(std::size_t) i]; tick >= (double) c.start && tick < (double) c.end())
            {
                auto slot = peer;
                for (const auto& held : lane.clipSlots)
                    if (held.first == peer)
                        slot = held.second;
                const auto value = automationValueAt (state, slot, tick);
                return std::isnan (value) ? song.automations[(std::size_t) lane.automation].valueAt (tick) : value;
            }
    return song.automations[(std::size_t) lane.automation].valueAt (tick);
}
} // namespace

// Round 190zu-A (RackState::unitSplit): the grid points inside a piece (every 128 samples counted from where playback
// started, as the whole-mix pieces of the old law begin) and each moving slot's value there, worked out as updateAutomation
// works it out for a piece that starts there (its song position a hair on, the clip that plays, a control the user holds
// or let go of: its own value). The units read them in their sub-ranges (writeSubValues). Serial part, allocation-free.
void RackRenderer::planSubPoints (const RackState& state, std::int64_t pos, int n, double base, int done, double tps) noexcept
{
    subCount = 0;
    subPos = pos;
    subPiece = true;
    ++splitPieces;
    if (state.splitSlots.empty())
        return;
    constexpr int grid = 128;
    const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
    const auto touched = anyOverridden.load (std::memory_order_acquire), moved = anyReleased.load (std::memory_order_acquire);
    for (auto g = pos - pos % grid + grid; g < pos + n && subCount < maxSubPoints; g += grid)
    {
        const auto at = (int) (g - pos);
        const auto startTick = base + (double) (done + at) * tps; // (the old law's piece there started at this tick)
        const auto tick = linearSongTick (playFlags.linear, startTick + 1.0e-6, length);
        auto* v = subValues.data() + (std::size_t) (subCount + 1) * RackState::maxAutomations; // (row 0: the piece's own)
        for (const auto a : state.splitSlots)
        {
            const RackState::LanePlay* lane = nullptr; // (a Playlist automation lane's, round 177b)
            for (const auto& l : state.laneAutomations)
                if (l.automation == a)
                    lane = &l;
            auto value = lane == nullptr ? automationValueAt (state, a, tick) : laneValueAt (state, *lane, tick);
            if ((touched || moved)
                && (((touched ? overridden[(std::size_t) a / 32].load (std::memory_order_relaxed) : 0u)
                     | (moved ? released[(std::size_t) a / 32].load (std::memory_order_relaxed) : 0u))
                    & (1u << ((unsigned) a % 32))) != 0)
                value = std::numeric_limits<float>::quiet_NaN(); // (clearOverriddenValues: the control's own value)
            v[(std::size_t) a] = value;
        }
        subAt[(std::size_t) subCount] = at;
        subTick[(std::size_t) subCount] = startTick;
        subSongTick[(std::size_t) subCount] = tick;
        ++subCount;
    }
    subPointsTotal += (std::uint64_t) subCount;
}

// after the piece's units: the values of its last point stay (a piece that goes on from it, in the next block, keeps
// them), for every moving slot (a unit that did not render this piece — asleep, idle, the other renderer's — too)
void RackRenderer::commitSubPoints (const RackState& state) noexcept
{
    writeSubValues (state.splitSlots, subCount);
    compensateTick = subSongTick[(std::size_t) subCount - 1];
    // (an instrument keeps the knobs it was given: a channel that rested this piece — renderChannel returned before its
    // points — gets the last point's now, as each piece's own start gave it them before)
    for (std::size_t c = 0; c < state.splitChannelBindings.size() && c < (std::size_t) maxChannels; ++c)
        if (! state.splitChannelBindings[c].empty() && channelSilent[c] != 0)
            for (const auto k : state.splitChannelBindings[c])
                applyPluginParam (state, (std::size_t) k, 0, false);
    subCount = 0;
}

// (the values the piece starts with: updateAutomation's, or those it went on with)
void RackRenderer::keepSubStart (const RackState& state) noexcept
{
    auto* v = subValues.data();
    for (const auto a : state.splitSlots)
        v[(std::size_t) a] = automationValues[(std::size_t) a];
}

// Round 190kz: in a batched block's serial part (processBatched) the bindings are applied later, by each unit for its
// piece; elsewhere now, as before
// (round 192e: longer than the pattern while the Piano roll's time selection plays on past its end, core/PatternRange.h)
double RackRenderer::playedPatternLength (const Song& song) const noexcept
{
    return (double) patternrange::period (song, patternrange::unpack (playFlags.patternRange));
}

// Round 190ow (DE-123): Pattern mode plays the current pattern in a loop, and its steps / notes on the automation clip rows
// start their clips as in Song mode: at position t of the pass, the note started last at or before t (else the last one
// of the pass before, from the second pass on) plays its clip from its start; before the first one the target keeps its
// own value. False when the current pattern has none (the values stay as they were).
bool RackRenderer::updatePatternTriggers (const RackState& state, double startTick) noexcept
{
    const auto& song = state.song;
    const auto current = song.currentPattern;
    if (current < 0 || current >= (int) song.patterns.size() || song.patterns[(std::size_t) current].autoNotes.empty())
        return false;
    const auto& pattern = song.patterns[(std::size_t) current];
    const auto length = playedPatternLength (song);
    const auto position = std::max (0.0, startTick);
    const auto t = std::fmod (position, length);
    const auto count = std::min<int> ((int) song.automations.size(), RackState::maxAutomations);
    bool any = false;
    for (int a = 0; a < count; ++a)
    {
        const auto slot = (std::size_t) a < state.triggerSlot.size() ? state.triggerSlot[(std::size_t) a] : -1;
        const auto& automation = song.automations[(std::size_t) a];
        if (slot < 0 || automation.muted)
            continue;
        const Note* last = nullptr;     // started last at or before t
        const Note* previous = nullptr; // the pass's last one (for the start of the next pass)
        for (const auto& n : pattern.autoNotes)
        {
            if (n.channel != a || n.muted)
                continue;
            if ((double) n.start <= t)
                last = &n;
            previous = &n;
        }
        if (last == nullptr && previous == nullptr)
            continue;
        any = true;
        double since = 0.0;
        const Note* playing = last;
        if (playing != nullptr)
            since = t - (double) playing->start;
        else if (position >= length) // (the first pass has nothing before its first note)
        {
            playing = previous;
            since = t + length - (double) playing->start;
        }
        if (playing == nullptr)
        {
            automationValues[(std::size_t) slot] = std::numeric_limits<float>::quiet_NaN();
            continue;
        }
        const auto held = (double) std::max<std::int64_t> (1, triggerLength (automation, *playing));
        automationValues[(std::size_t) slot] = automation.playAt (std::min (since, held), position);
    }
    return any;
}

void RackRenderer::applyOrDeferParams (const RackState& state, int firstSlot, bool andLive) noexcept
{
    if (! deferParams)
    {
        applyPluginParams (state, firstSlot, andLive);
        return;
    }
    auto& piece = pieces[(std::size_t) pieceSlot()];
    piece.params = true;
    piece.paramsFirst = firstSlot;
    piece.paramsLive = andLive;
}

void RackRenderer::updateModulators (const RackState& state, double tick, int numSamples) noexcept
{
    const auto& song = state.song;
    const auto beats = std::max (0.0, tick) / (double) ppq;
    const auto seconds = sampleRate > 0.0 ? numSamples / sampleRate : 0.0;

    // round 190ox: the stateful sources move once per chunk (control rate), each modulator once however many targets
    // it drives; a source with jumps (steps, random, macro, the last note) is smoothed over ~5 ms so nothing clicks
    if (state.modStateful)
    {
        int last = -1;
        for (const auto& r : state.modRoutes)
        {
            if (r.modulator == last || r.modulator < 0 || r.modulator >= (int) song.modulators.size() || r.modulator >= maxStatefulModulators)
                continue;
            last = r.modulator;
            const auto& m = song.modulators[(std::size_t) r.modulator];
            const auto& feed = state.modFeeds[(std::size_t) r.modulator];
            auto& st = modStates[(std::size_t) r.modulator];
            switch (m.kind)
            {
                case ModKind::follower:
                    modenv::follow (m, st, feed.track >= 0 ? followPeak[(std::size_t) feed.track] : 0.0f, seconds);
                    break;
                case ModKind::envelope:
                {
                    const auto c = feed.channel;
                    const auto struck = c >= 0 && c < maxChannels ? notesStruck[(std::size_t) c] : st.notesSeen;
                    auto gate = false;
                    if (c >= 0 && c < maxChannels)
                        for (const auto word : heldNotes[(std::size_t) c])
                            gate = gate || word != 0;
                    const auto trigger = st.primed && struck != st.notesSeen;
                    st.notesSeen = struck;
                    st.primed = true;
                    modenv::envelope (m, st, gate || trigger, trigger, seconds);
                    break;
                }
                case ModKind::keytrack:
                case ModKind::velocity:
                    if (feed.channel >= 0 && feed.channel < maxChannels && notesStruck[(std::size_t) feed.channel] != 0)
                    {
                        st.lastKey = (float) lastNoteKey[(std::size_t) feed.channel];
                        st.lastVelocity = lastNoteVelocity[(std::size_t) feed.channel];
                    }
                    break;
                case ModKind::lfo:
                case ModKind::steps:
                case ModKind::random:
                case ModKind::macro: break;
            }
        }
    }

    int lastMod = -1;
    float value = 0.0f;
    for (const auto& r : state.modRoutes)
    {
        if (r.modulator < 0 || r.modulator >= (int) song.modulators.size())
            continue;
        const auto& m = song.modulators[(std::size_t) r.modulator];
        if (r.modulator != lastMod) // (a modulator's routes are next to each other: its output once)
        {
            lastMod = r.modulator;
            const auto cycles = m.sync ? beats / std::max (1.0e-3, m.beats) : modSeconds * std::max (0.0, m.hz);
            if (m.kind == ModKind::lfo)
                value = m.output (cycles); // (stage 1's modulators exactly as before)
            else
            {
                auto* st = r.modulator < maxStatefulModulators ? &modStates[(std::size_t) r.modulator] : nullptr;
                auto y = 0.0f;
                auto smoothed = false;
                switch (m.kind)
                {
                    case ModKind::steps:
                    case ModKind::random: y = m.stepOutput (cycles); smoothed = m.kind == ModKind::random ? m.smooth <= 0.0f : m.glide <= 0.0f; break;
                    case ModKind::macro:
                    {
                        const auto slot = (std::size_t) r.modulator < state.modFeeds.size() ? state.modFeeds[(std::size_t) r.modulator].macroSlot : -1;
                        const auto automated = slot >= 0 ? automationValues[(std::size_t) slot] : std::numeric_limits<float>::quiet_NaN();
                        const auto v = std::isnan (automated) ? m.macro : automated;
                        y = m.unipolar ? v : v * 2.0f - 1.0f;
                        smoothed = true;
                        break;
                    }
                    case ModKind::follower:
                    case ModKind::envelope:
                    {
                        const auto level = st != nullptr ? st->level : 0.0f; // 0..1
                        y = m.unipolar ? level : level * 2.0f - 1.0f;
                        break;
                    }
                    case ModKind::keytrack:
                        y = st != nullptr ? std::clamp ((st->lastKey - 60.0f) / 60.0f, -1.0f, 1.0f) : 0.0f; // (C5 = 0, ±5 octaves)
                        if (m.unipolar)
                            y = (y + 1.0f) * 0.5f;
                        smoothed = true;
                        break;
                    case ModKind::velocity:
                    {
                        const auto v = st != nullptr ? std::clamp (st->lastVelocity, 0.0f, 1.0f) : 0.0f;
                        y = m.unipolar ? v : v * 2.0f - 1.0f;
                        smoothed = true;
                        break;
                    }
                    case ModKind::lfo: break;
                }
                if (smoothed && st != nullptr)
                {
                    constexpr double tauMs = 5.0;
                    const auto a = (float) (1.0 - std::exp (-seconds * 1000.0 / tauMs));
                    st->smoothed = std::isnan (st->smoothed) || ! st->primedSmooth ? y : st->smoothed + (y - st->smoothed) * a;
                    st->primedSmooth = true;
                    y = st->smoothed;
                }
                value = y;
            }
        }
        const auto source = r.source >= 0 ? automationValues[(std::size_t) r.source] : std::numeric_limits<float>::quiet_NaN();
        const auto base = std::isnan (source) ? r.base : source;
        automationValues[(std::size_t) r.slot] = std::clamp (base + r.depth * value, 0.0f, 1.0f);
    }
    if (sampleRate > 0.0)
        modSeconds += numSamples / sampleRate;
}

float RackRenderer::compensatedAutomation (const RackState& state, int automation, int track, int slot, float current) const noexcept
{
    if (compensateTicksPerSample <= 0.0 || compensateTick < 0.0 || automation < 0 || std::isnan (current)
        || (std::size_t) track >= state.pdc.slotInput.size() || (std::size_t) slot >= state.pdc.slotInput[(std::size_t) track].size()
        || ! state.positional (automation)
        || automation >= RackState::maxAutomations || std::isnan (automationValues[(std::size_t) automation]))
        return current;
    const auto lag = state.pdc.slotInput[(std::size_t) track][(std::size_t) slot];
    if (lag <= 0)
        return current;
    // (round 190zu-A: inside a unit's sub-range, the song position of its grid point)
    const auto earlier = automationValueAt (state, automation, std::max (0.0, compensationTick() - lag * compensateTicksPerSample));
    return std::isnan (earlier) ? current : earlier;
}

float RackRenderer::automatedLevel (const RackState& state, int automation, float base, int track) const noexcept
{
    const auto current = automated (automation, base);
    if (! state.song.compensateMixerLevels || compensateTicksPerSample <= 0.0 || compensateTick < 0.0 || automation < 0
        || automation >= RackState::maxAutomations || ! state.positional (automation) || std::isnan (automationValues[(std::size_t) automation])
        || (std::size_t) track >= state.pdc.levelLag.size())
        return current;
    const auto lag = state.pdc.levelLag[(std::size_t) track];
    if (lag <= 0)
        return current;
    // (round 190zu-A: inside a unit's sub-range, the song position of its grid point)
    const auto earlier = automationValueAt (state, automation, std::max (0.0, compensationTick() - lag * compensateTicksPerSample));
    return std::isnan (earlier) ? current : earlier;
}

void RackRenderer::applyPluginParams (const RackState& state, int firstSlot, bool andLive) noexcept
{
    for (std::size_t k = 0; k < state.pluginParams.size(); ++k)
        applyPluginParam (state, k, firstSlot, andLive);
}

// one binding of applyPluginParams (round 190kz: processBatched applies each unit's own inside its task)
void RackRenderer::applyPluginParam (const RackState& state, std::size_t index, int firstSlot, bool andLive) noexcept
{
    const auto& b = state.pluginParams[index];
    if (b.automation < firstSlot
        && ! (andLive && (std::size_t) b.automation < state.song.automations.size() && state.song.automations[(std::size_t) b.automation].isLive()))
        return;

    const auto v = automationValues[(std::size_t) b.automation];

    if (std::isnan (v) || (b.channel >= 0 ? foreignChannel (b.channel) : foreignTrack (b.track)))
        return;

    if (b.channel >= 0)
    {
        const auto kind = (std::size_t) b.channel < state.song.channels.size() ? state.song.channels[(std::size_t) b.channel].instrument
                                                                                : InstrumentKind::plugin;
        if (midictl::isPitchBend (b.param) && kind != InstrumentKind::plugin && kind != InstrumentKind::midiOut
            && b.channel < (int) state.instruments.size() && b.channel < maxChannels)
        {
            // LYNX's own instruments: the bend as the controller's wheel plays it (applyLiveControl), when it changes
            if (! automatedBendReset)
            {
                automatedBend.fill (std::numeric_limits<float>::quiet_NaN());
                automatedBendReset = true;
            }
            auto& last = automatedBend[(std::size_t) b.channel];
            if (! (last == v) && state.instruments[(std::size_t) b.channel] != nullptr)
            {
                last = v;
                NoteEvent e;
                e.type = NoteEvent::Type::control;
                e.channel = b.channel;
                e.key = NoteEvent::controlPitchBend;
                e.velocity = std::clamp (v, 0.0f, 1.0f) * 2.0f - 1.0f;
                applyLiveControl (state, e);
            }
            return;
        }
        if (b.channel < (int) state.instruments.size())
            state.instruments[(std::size_t) b.channel]->setParameter (b.param, v);
        // a MIDI Out's controls reach the plugins on its port
        if ((std::size_t) b.channel < state.midiTargets.size() && midictl::isMidiParam (b.param)) // (a Dashboard's outputs stay its own)
            for (const auto t : state.midiTargets[(std::size_t) b.channel])
                if (t < (int) state.instruments.size())
                    state.instruments[(std::size_t) t]->setParameter (b.param, v);
    }
    else if (b.track < (int) state.effects.size() && b.slot < (int) state.effects[(std::size_t) b.track].size())
    {
        state.effects[(std::size_t) b.track][(std::size_t) b.slot]->setParameter (b.param, compensatedAutomation (state, b.automation, b.track, b.slot, v));
    }
}

void RackRenderer::queueTimedParts (const RackState& state, double startTick, int numSamples, bool continuing) noexcept
{
    // (rows 1… are planSubPoints'; row 0, the piece's own, is automationValues now — the values each part starts from:
    // the change queue's `previous`)
    const auto keepGrid = timedGridPos;
    keepSubStart (state); // (row 0 kept: the parts below write theirs, then it is put back)
    for (int part = 0; part <= subCount; ++part)
    {
        const auto from = part == 0 ? 0 : subAt[(std::size_t) part - 1];
        const auto to = part < subCount ? subAt[(std::size_t) part] : numSamples;
        if (part > 0)
            writeSubValues (state.splitSlots, part);
        timedGridPos = subPos + from;
        queueTimedPluginParams (state, part == 0 ? startTick : subTick[(std::size_t) part - 1], to - from, part == 0 && continuing, from);
    }
    writeSubValues (state.splitSlots, 0);
    timedGridPos = keepGrid;
}

void RackRenderer::queueTimedPluginParams (const RackState& state, double startTick, int numSamples, bool continuing, int offsetBase) noexcept
{
    const auto& song = state.song;
    if (! sampleAccurateAutomation() || timedGridPos < 0 || ! chunkPlaying || song.mode != PlayMode::song || perfRunning
        || state.pluginParams.empty() || numSamples < 2 || chunkTps <= 0.0)
        return;
    const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
    const auto tps = chunkTps;

    for (const auto& b : state.pluginParams)
    {
        const auto a = b.automation;
        if (a < 0 || a >= RackState::maxAutomations || midictl::isMidiParam (b.param) || std::isnan (automationValues[(std::size_t) a]))
            continue;
        // the sources whose value follows the song position: an automation clip, or a lane without clips over it
        const auto clip = state.positional (a) && state.automationFollowers[(std::size_t) a] == 0;
        const RackState::LanePlay* lane = nullptr;
        if (! clip)
            for (const auto& l : state.laneAutomations)
                if (l.automation == a && l.clipPeers.empty())
                    lane = &l;
        if (! clip && lane == nullptr)
            continue;
        if (clip && state.flTick > 0.0) // (round 190tk: FL's timing holds a clip's value for a whole FL tick, and a piece
            continue;                   // ends where it changes: the piece's value is the plugin's)

        Instrument* instrument = nullptr;
        Effect* effect = nullptr;
        auto lagTicks = 0.0;
        if (b.channel >= 0)
        {
            if (foreignChannel (b.channel) || b.channel >= (int) state.instruments.size() || state.instruments[(std::size_t) b.channel] == nullptr)
                continue;
            instrument = state.instruments[(std::size_t) b.channel].get();
            if (! instrument->takesTimedParameters())
                continue;
        }
        else
        {
            if (foreignTrack (b.track) || b.track < 0 || b.track >= (int) state.effects.size() || b.slot < 0
                || b.slot >= (int) state.effects[(std::size_t) b.track].size() || state.effects[(std::size_t) b.track][(std::size_t) b.slot] == nullptr)
                continue;
            effect = state.effects[(std::size_t) b.track][(std::size_t) b.slot].get();
            if (! effect->takesTimedParameters())
                continue;
            // (PDC of automation, compensatedAutomation: the value from as many samples earlier as the slot is delayed)
            if (clip && compensateTicksPerSample > 0.0 && (std::size_t) b.track < state.pdc.slotInput.size()
                && (std::size_t) b.slot < state.pdc.slotInput[(std::size_t) b.track].size())
                lagTicks = std::max (0, state.pdc.slotInput[(std::size_t) b.track][(std::size_t) b.slot]) * compensateTicksPerSample;
        }

        const auto valueAt = [&] (int sample) noexcept {
            const auto tick = linearSongTick (playFlags.linear, startTick + sample * tps + 1.0e-6, length);
            if (lane != nullptr)
                return song.automations[(std::size_t) a].valueAt (tick);
            const auto v = automationValueAt (state, a, std::max (0.0, tick - lagTicks));
            return std::isnan (v) ? automationValues[(std::size_t) a] : v;
        };
        const auto send = [&] (int offset, float v) noexcept {
            if (instrument != nullptr)
                instrument->setParameterAt (b.param, v, offsetBase + offset);
            else
                effect->setParameterAt (b.param, v, offsetBase + offset);
        };

        // the value the plugin has: the chunk's own (applyPluginParams), or the last one sent in the piece's first part
        auto previous = continuing ? timedLast[(std::size_t) a] : automationValues[(std::size_t) a];
        if (std::isnan (previous))
            previous = automationValues[(std::size_t) a];
        // checkpoints: the export grid's timedStep samples, then the chunk's end (only a jump is placed before it)
        auto from = continuing ? -1 : 0; // (the last sample whose value the plugin has)
        const auto firstGrid = (int) ((timedStep - (timedGridPos % timedStep)) % timedStep);
        for (auto k = firstGrid == 0 && ! continuing ? timedStep : firstGrid;; k += timedStep)
        {
            const auto atEnd = k >= numSamples;
            const auto at = atEnd ? numSamples : k;
            const auto v = valueAt (at);
            if (v != previous)
            {
                // a jump: half way the value is still the old or already the new one. Its sample: the first that has
                // the new side's value (a bisection between the last checkpoint and this one)
                const auto lo0 = std::max (from, 0);
                const auto mid = valueAt ((lo0 + at) / 2);
                const auto jump = at - lo0 > 1 && (mid == previous || mid == v);
                if (jump)
                {
                    auto lo = from, hi = at; // value(lo) is the old one, value(hi) the new one
                    while (hi - lo > 1)
                    {
                        const auto m = lo + (hi - lo) / 2;
                        (std::abs (valueAt (m) - previous) < std::abs (valueAt (m) - v) ? lo : hi) = m;
                    }
                    if (hi < numSamples && hi > 0)
                    {
                        const auto there = valueAt (hi);
                        send (hi, there);
                        previous = there;
                    }
                }
                if (! atEnd && v != previous) // (a ramp: its value at the checkpoint)
                {
                    send (at, v);
                    previous = v;
                }
            }
            if (atEnd)
                break;
            from = at;
        }
        timedLast[(std::size_t) a] = previous;
    }
}

void RackRenderer::followMutesNow (const RackState& state, double startTick, double tps, bool wrap, const TrackMask* skipTracks) noexcept
{
    struct Context
    {
        const RackRenderer* self;
        const RackState* state;
    } context { this, &state };
    const auto sounding = [] (void* c, int channel, int key) -> int {
        const auto& x = *static_cast<const Context*> (c);
        if (channel < 0 || (std::size_t) channel >= x.state->instruments.size() || x.state->instruments[(std::size_t) channel] == nullptr
            || x.self->foreignChannel (channel))
            return -1; // (render-ahead: the other renderer's channel follows there)
        return x.state->instruments[(std::size_t) channel]->clipSounding (key) ? 1 : 0;
    };
    if (followPlaylistMutes (state.song, startTick, tps, events, &state.schedule, wrap, sounding, &context, skipTracks) > 0)
        events.sortByOffset();
}

void RackRenderer::deliverToEffects (const RackState& state, const NoteEvent& e) noexcept
{
    if (e.channel < 0 || (std::size_t) e.channel >= state.effectMidiRoutes.size()
        || (e.type != NoteEvent::Type::on && e.type != NoteEvent::Type::off && e.type != NoteEvent::Type::voiceProp) || e.port == -2)
        return;
    if (e.type == NoteEvent::Type::on && state.song.channels[(std::size_t) e.channel].muted)
        return;
    for (const auto& route : state.effectMidiRoutes[(std::size_t) e.channel])
    {
        if ((std::size_t) route.track >= state.effects.size() || (std::size_t) route.slot >= state.effects[(std::size_t) route.track].size()
            || foreignTrack (route.track))
            continue;
        if ((e.port >= 0 && route.port != e.port) || (e.port < 0 && route.portOnly))
            continue;
        if (auto* graph = patcher::graphOf (state.effects[(std::size_t) route.track][(std::size_t) route.slot].get()))
        {
            if (e.type == NoteEvent::Type::voiceProp) // (a VFX channel's voice property, round 165c: at once)
            {
                graph->voicePropertyPort (route.port, e.key, e.prop, e.velocity, e.port >= 0 ? (int) e.colour : route.midiChannel);
                continue;
            }
            // at the note's sample in the chunk the slot renders next (round 164f; it was the chunk's start); a slot
            // that is off renders nothing and gets nothing
            const auto& slot = state.song.mixer[(std::size_t) route.track].effects[(std::size_t) route.slot];
            if (! state.song.slotActive (state.song.mixer[(std::size_t) route.track], slot))
                continue;
            if (e.type == NoteEvent::Type::on)
            {
                graph->queueNoteOnPort (route.port, e.key, e.velocity, route.midiChannel, e.sampleOffset);
                // a note wakes a smart-disabled slot: the instruments inside play it (a silent insert is their usual place)
                if (const auto key = (std::size_t) route.track * maxEffectSlots + (std::size_t) route.slot; key < smartDisable.size())
                    smartDisable[key].silentSamples = 0;
            }
            else
                graph->queueNoteOffPort (route.port, e.key, route.midiChannel, e.sampleOffset);
        }
        else if (e.type != NoteEvent::Type::voiceProp && ! route.portOnly) // round 190ee: Gross Beat, Pitcher
        {
            const auto& slot = state.song.mixer[(std::size_t) route.track].effects[(std::size_t) route.slot];
            if (! state.song.slotActive (state.song.mixer[(std::size_t) route.track], slot))
                continue;
            const auto midiChannel = e.port >= 0 ? (int) (e.colour & 15) : route.midiChannel;
            const auto velocity = e.type == NoteEvent::Type::on ? std::clamp ((int) std::lround (e.velocity * 127.0f), 1, 127) : 0;
            if (auto* fx = state.effects[(std::size_t) route.track][(std::size_t) route.slot].get())
                fx->midiNote (e.key & 127, velocity, midiChannel);
            if (e.type == NoteEvent::Type::on)
                if (const auto key = (std::size_t) route.track * maxEffectSlots + (std::size_t) route.slot; key < smartDisable.size())
                    smartDisable[key].silentSamples = 0;
        }
    }
}

float* RackRenderer::channelBuffer (int channel, int side) noexcept
{
    return buffers->channel.data() + ((std::size_t) channel * 2 + (std::size_t) side) * chunkCapacity + (std::size_t) pieceOffset.get();
}

float* RackRenderer::trackScratch (int track, int side) noexcept
{
    return buffers->scratch.data() + ((std::size_t) track * 2 + (std::size_t) side) * chunkCapacity;
}

// A whole channel over the chunk: notes at the exact sample (only its own events), volume/pan and the
// PDC delay. Each channel only touches its own instrument and buffer: it can run in parallel.
channelpoly::Mode RackRenderer::polyMode (const ChannelDef& c, const Instrument& instrument) const noexcept
{
    channelpoly::Mode m;
    // (the LYNX Synth plays its own Mono / Porta, the Sampler its own Porta: the layer leaves those to them)
    m.mono = c.instrument != InstrumentKind::synth && channelMono (c);
    m.porta = channelPortamento (c);
    m.portaBeats = channelPortamentoBeats (c);
    m.arpeggiator = c.arp.direction != 0;
    m.echo = c.misc.echo.feedback > 0.0f;
    m.slides = instrument.followsSlides();
    m.glidesIn = instrument.followsChannelPorta();
    m.voiceLife = c.engineRev >= 17; // (round 190yt: FL's Mono follows the voice, channelpoly::Mode::voiceLife)
    return m;
}

void RackRenderer::clearPolyLayers() noexcept
{
    for (auto& layer : polyLayers)
        layer.clear();
}

namespace
{
constexpr double flTickTicks = ppq / 96.0; // one tick of FL's default PPQ, in song ticks
} // namespace

// FL's native generators: the host steps their voices' pitch for a slide note (round 190jv, REA_rodada190jv §3). LYNX's
// own generators (the drum and synth kinds, Tetra, Helix), FL Studio Mobile's SuperSaw and hosted plugins keep the glide.
bool RackRenderer::stepsSlides (InstrumentKind k) noexcept
{
    switch (k)
    {
        case InstrumentKind::sampler: case InstrumentKind::sakura: case InstrumentKind::drumpad: case InstrumentKind::boobass:
        case InstrumentKind::drumsynth: case InstrumentKind::harmless: case InstrumentKind::sytrus: case InstrumentKind::harmor:
        case InstrumentKind::gms: case InstrumentKind::morphine: case InstrumentKind::ogun: case InstrumentKind::minisynth:
        case InstrumentKind::dx10: case InstrumentKind::kepler: case InstrumentKind::poizone: case InstrumentKind::fruitkick:
        case InstrumentKind::bassdrum: case InstrumentKind::toxic: case InstrumentKind::threeosc: case InstrumentKind::autogun:
        case InstrumentKind::transistorbass: case InstrumentKind::simsynth: case InstrumentKind::plucked: case InstrumentKind::beepmap:
        case InstrumentKind::sawer: case InstrumentKind::flkeys: case InstrumentKind::granulizer: case InstrumentKind::drumaxx:
        case InstrumentKind::slayer: case InstrumentKind::directwave: case InstrumentKind::patcher: case InstrumentKind::soundfont:
        case InstrumentKind::keplerExo: case InstrumentKind::wavetraveller: case InstrumentKind::fruityslicer: case InstrumentKind::slicex:
        case InstrumentKind::fpc:
            return true;
        default:
            return false;
    }
}

// Issue #236 (round 190od, Song::slideNoteProps): FL's slide note moves every sounding note of its channel toward its own
// velocity, pan and Mod X / Y (FL manual: "During slides all note properties move toward those set in the slide note";
// FL 2026's renders, docs/analise/REA_rodada190od.md): from where each note is now to the slide note's values in n + 1
// equal steps, one per FL tick, the first a sample after the slide's start and the last at its end — the law round
// 190hg measured for the pitch. The voices take the steps as voice properties (Instrument::voiceProperty); an engine
// without them keeps its level, as before.
void RackRenderer::startPropSlide (int channel, const NoteEvent& slide, int flTicks, bool flLaw, const NoteMask* only) noexcept
{
    auto* block = channel >= 0 ? propsOf ((std::size_t) channel) : nullptr;
    if (block == nullptr)
        return;
    auto& p = block->slide;
    p.count = 0;
    p.steps = std::max (0, flTicks);
    p.flLaw = flLaw;
    p.to = { std::clamp (slide.velocity, 0.0f, 1.0f), std::clamp (slide.pan, -1.0f, 1.0f), std::clamp (slide.modX, 0.0f, 1.0f),
             std::clamp (slide.modY, 0.0f, 1.0f) };
    const auto& held = only != nullptr ? *only : heldNotes[(std::size_t) channel];
    const auto* props = block->notes.data();
    bool moves = false;
    for (int key = 0; key < 128 && p.count < PropSlide::maxKeys; ++key)
        if ((held[(std::size_t) (key >> 6)] >> (key & 63)) & 1u)
        {
            const auto& now = props[key];
            p.keys[(std::size_t) p.count] = (std::uint8_t) key;
            p.from[(std::size_t) p.count] = now;
            ++p.count;
            moves = moves || now.velocity != p.to.velocity || now.pan != p.to.pan || now.modX != p.to.modX || now.modY != p.to.modY;
        }
    if (! moves) // (nothing differs: the slide moves the pitch only, as before)
        p.count = 0;
}

void RackRenderer::stepPropSlide (Instrument& instrument, int channel, int step) noexcept
{
    auto* block = channel >= 0 ? propsOf ((std::size_t) channel) : nullptr;
    if (block == nullptr)
        return;
    auto& p = block->slide;
    if (p.count <= 0 || step < 0)
        return;
    const auto last = step >= p.steps;
    const auto f = last ? 1.0f : (float) (step + 1) / (float) (p.steps + 1);
    auto* props = block->notes.data();
    for (int k = 0; k < p.count; ++k)
    {
        const auto key = (int) p.keys[(std::size_t) k];
        const auto& a = p.from[(std::size_t) k];
        const auto& b = p.to;
        const auto at = [f] (float x, float y) { return x + (y - x) * f; };
        NoteProps now { at (a.velocity, b.velocity), at (a.pan, b.pan), at (a.modX, b.modX), at (a.modY, b.modY) };
        if (p.flLaw && a.velocity != b.velocity)
        {
            // FL's host moves Final.Vol in a straight line (FL 2026's renders: half way through a fade the level is
            // the mean of the two levels), i.e. linear in FL's volume law (11^(1.28·v) − 1) / 10, not in velocity
            const auto vol = [] (float v) { return (std::pow (11.0f, 1.28f * std::clamp (v, 0.0f, 1.0f)) - 1.0f) * 0.1f; };
            const auto g = at (vol (a.velocity), vol (b.velocity));
            now.velocity = last ? b.velocity : std::clamp (std::log (10.0f * g + 1.0f) / (1.28f * std::log (11.0f)), 0.0f, 1.0f);
        }
        auto& was = props[key];
        now.cents = was.cents, now.colour = was.colour;
        if (now.velocity != was.velocity)
            instrument.voiceProperty (key, (int) vfx::Prop::velocity, now.velocity);
        if (now.pan != was.pan)
            instrument.voiceProperty (key, (int) vfx::Prop::pan, now.pan);
        if (now.modX != was.modX)
            instrument.voiceProperty (key, (int) vfx::Prop::modX, now.modX);
        if (now.modY != was.modY)
            instrument.voiceProperty (key, (int) vfx::Prop::modY, now.modY);
        was = now;
    }
    if (last)
        p.count = 0;
}

// Round 190yt (190yp's owner decision D3): while the live engine sleeps stopped (sleepNow(): never while playing, an
// export or a tool's render), one of LYNX's native instruments whose output has stayed below −120 dBFS for a second,
// with no key held on its channel, sleeps until a note or the transport wakes it. Its tail (Morphine, Ogun, LYNX
// Model, Sakura, Autogun…: decaying, never exact zero before the engine's own cut) is not heard: −120 dB is under any
// output's noise. Hosted plugins, Patchers (they sleep by themselves) and the channels that make no sound are left out.
bool RackRenderer::quietEligible (InstrumentKind kind) noexcept
{
    switch (kind)
    {
        case InstrumentKind::plugin:
        case InstrumentKind::patcher:
        case InstrumentKind::controller:
        case InstrumentKind::midiOut:
        case InstrumentKind::layer:
        case InstrumentKind::dashboard:
        case InstrumentKind::voltage:
        case InstrumentKind::vfx:
        case InstrumentKind::videoplayer:
            return false;
        default:
            return true;
    }
}

// (each channel's count belongs to the snapshot it was made in: a new one — an edit, a moved channel — counts again)
bool RackRenderer::quietAsleep (const RackState& state, int channel, InstrumentKind kind) const noexcept
{
    const auto at = (std::size_t) channel;
    return quietSleepOn() && sleepNow() && at < stoppedQuiet.size() && quietEligible (kind) && stoppedQuietSerial[at] == state.serial
           && stoppedQuiet[at] >= (std::int64_t) sampleRate && (heldNotes[at][0] | heldNotes[at][1]) == 0;
}

void RackRenderer::countQuiet (const RackState& state, int channel, InstrumentKind kind, const float* l, const float* r, int n, bool keepAwake) noexcept
{
    const auto at = (std::size_t) channel;
    if (at >= stoppedQuiet.size())
        return;
    auto& quiet = stoppedQuiet[at];
    if (stoppedQuietSerial[at] != state.serial)
    {
        stoppedQuietSerial[at] = state.serial;
        quiet = 0;
    }
    if (! sleepNow() || keepAwake || ! quietSleepOn() || ! quietEligible (kind) || (heldNotes[at][0] | heldNotes[at][1]) != 0)
    {
        quiet = 0;
        return;
    }
    constexpr float floor = 1.0e-6f; // −120 dBFS
    float peak = 0.0f;
    for (int k = 0; k < n; ++k)
        peak = std::max (peak, std::max (std::abs (l[k]), std::abs (r[k])));
    quiet = peak < floor ? std::min<std::int64_t> (quiet + n, std::int64_t { 1 } << 40) : 0;
}

// Round 190zu-A (RackState::unitSplit): grid point `row` of a channel whose levels move inside the piece: its moving
// slots take the point's values, and its levels (renderChannel's arithmetic, as at a chunk's start), the Levels
// adjustment's Mod X / Y, its instrument's knobs and its pitch knob follow them. Returns the levels the render goes on with.
RackRenderer::ChannelGains RackRenderer::channelPoint (const RackState& state, int i, Instrument& instrument, const std::vector<int>& moving, int row) noexcept
{
    writeSubValues (moving, row);
    const ScopedSubTick at (subSongTick[(std::size_t) row - 1]);
    const auto& c = state.song.channels[(std::size_t) i];
    const auto automation = state.hasAutomation;
    const auto knobVolume = liveLevel (state, &LiveLevels::channelVolume, i, c.volume);
    const auto knobPan = liveLevel (state, &LiveLevels::channelPan, i, c.pan);
    auto volume = channelGain (automation ? automated (state.channelVolumeAuto[(std::size_t) i], knobVolume) : knobVolume);
    auto pan = automation ? automated (state.channelPanAuto[(std::size_t) i], (knobPan + 1.0f) * 0.5f) * 2.0f - 1.0f : knobPan;
    if (const auto& adjust = c.misc.levels; automation || adjust.pan != 0.0f || adjust.volume != 1.0f)
    {
        const auto bound = automation && (std::size_t) i < state.channelAdjustAuto.size();
        const auto multiplier = bound ? automated (state.channelAdjustAuto[(std::size_t) i][leveladjust::volume], adjust.volume * 0.5f) * 2.0f : adjust.volume;
        const auto offset = bound ? automated (state.channelAdjustAuto[(std::size_t) i][leveladjust::pan], (adjust.pan + 1.0f) * 0.5f) * 2.0f - 1.0f
                                  : adjust.pan;
        if (multiplier != 1.0f)
            volume *= levelAdjustGain (multiplier);
        if (offset != 0.0f)
            pan = adjustedPan (pan, offset);
    }
    ChannelGains g { volume, pan, 0.0f, 0.0f };
    if (c.instrument == InstrumentKind::plugin && state.song.flPluginLevels)
        flWrapperGains (pan, volume, state.song.panTriangular, g.gl, g.gr);
    else
        panGains (pan, volume, g.gl, g.gr);
    instrument.setChannelLevels (pan, volume);
    if (automation && (std::size_t) i < state.channelModAuto.size())
        if (const auto& mod = state.channelModAuto[(std::size_t) i]; mod[0] >= 0 || mod[1] >= 0)
            instrument.setLevelModOffsets (automated (mod[0], (c.misc.levels.modX + 1.0f) * 0.5f) * 2.0f - 1.0f,
                                           automated (mod[1], (c.misc.levels.modY + 1.0f) * 0.5f) * 2.0f - 1.0f);
    if ((std::size_t) i < state.splitChannelBindings.size()) // (its knobs, as updateAutomation sets them)
        for (const auto k : state.splitChannelBindings[(std::size_t) i])
            applyPluginParam (state, (std::size_t) k, 0, false);
    if ((std::size_t) i < state.channelPitchAuto.size() && state.channelPitchAuto[(std::size_t) i] >= 0) // (its pitch knob)
        instrument.setChannelPitchNow (channelKnobCents (state, i),
                                       c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (state) : 0.0f) + instrument.wheelCents());
    return g;
}

void RackRenderer::renderChannel (const RackState& state, int i, int n) noexcept
{
    if (subCount > 0 && (std::size_t) i < state.splitChannelAutos.size() && ! state.splitChannelAutos[(std::size_t) i].empty()) [[unlikely]]
        renderChannelT<true> (state, i, n);
    else
        renderChannelT<false> (state, i, n);
}

template <bool Parts>
void RackRenderer::renderChannelT (const RackState& state, int i, int n) noexcept
{
    if (foreignChannel (i)) // (render-ahead: the other renderer renders it; the boundary brings it here)
    {
        releasingKeys[(std::size_t) i] = {}; // (round 190oa: its tail isn't heard here)
        instrumentVoices[(std::size_t) i] = 1; // (issue #496: the other renderer counts its voices)
        importChannel (i, n);
        return;
    }
    const auto& c = state.song.channels[(std::size_t) i];
    const auto automation = state.hasAutomation;
    const auto knobVolume = liveLevel (state, &LiveLevels::channelVolume, i, c.volume);
    const auto knobPan = liveLevel (state, &LiveLevels::channelPan, i, c.pan);
    // (round 190zu-A: the same arithmetic again at each grid point of a channel whose levels move: channelPoint)
    auto volume = channelGain (automation ? automated (state.channelVolumeAuto[(std::size_t) i], knobVolume) : knobVolume);
    auto pan = automation ? automated (state.channelPanAuto[(std::size_t) i], (knobPan + 1.0f) * 0.5f) * 2.0f - 1.0f : knobPan;
    // FL's Levels adjustment (round 190dz, REA_rodada3 §2 FUN_00fe9d20 / FUN_00fe9bf0): gain f(volume)·f(multiplier),
    // pan + offset. Neutral (every project before it) costs one comparison and changes nothing.
    if (const auto& adjust = c.misc.levels; automation || adjust.pan != 0.0f || adjust.volume != 1.0f)
    {
        const auto bound = automation && (std::size_t) i < state.channelAdjustAuto.size();
        const auto multiplier = bound ? automated (state.channelAdjustAuto[(std::size_t) i][leveladjust::volume], adjust.volume * 0.5f) * 2.0f : adjust.volume;
        const auto offset = bound ? automated (state.channelAdjustAuto[(std::size_t) i][leveladjust::pan], (adjust.pan + 1.0f) * 0.5f) * 2.0f - 1.0f
                                  : adjust.pan;
        if (multiplier != 1.0f)
            volume *= levelAdjustGain (multiplier);
        if (offset != 0.0f)
            pan = adjustedPan (pan, offset);
    }
    float gl = 0.0f, gr = 0.0f;
    if (c.instrument == InstrumentKind::plugin && state.song.flPluginLevels)
        flWrapperGains (pan, volume, state.song.panTriangular, gl, gr);
    else
        panGains (pan, volume, gl, gr);

    auto* l = channelBuffer (i, 0);
    auto* r = channelBuffer (i, 1);

    auto& instrument = *state.instruments[(std::size_t) i];
    // the transport calls the engine reads (round 190zj, 190zf's D7 b: Instrument::transportCalls; the others are skipped)
    // (and not again while stopped and unchanged, once the engine has them: Instrument::transportRepeats, transportSerial)
    if (const auto use = instrument.transportCalls(); use != Instrument::transportNone && ! instrument.transportRepeats (transportSerial))
    {
        // (round 190hq: while the tempo can move, the tempo this chunk plays at; tempo-synced Resample samples follow it)
        const auto songTempo = state.tempoMap || tempoOverride > 0.0 || playSpeed != 1.0 ? bpm : 0.0;
        // (round 190y8: an imported .flp's PPQ, else FL's default 96)
        const auto songPpq = state.song.flAutomationPpq > 0 ? state.song.flAutomationPpq : 96;
        if ((use & Instrument::transportAsOne) != 0)
            instrument.setTransport (songTempo, chunkPlaying, songPpq, chunkTick);
        else
        {
            if ((use & Instrument::transportTempo) != 0)
                instrument.setSongTempo (songTempo);
            if ((use & Instrument::transportPlaying) != 0)
                instrument.setSongPlaying (chunkPlaying, songPpq);
            if ((use & Instrument::transportPosition) != 0)
                instrument.setSongPosition (chunkTick);
        }
    }
    instrument.beginChunk (n); // (extra outputs: a generator Patcher's, REA_rodada141)
    instrument.setChannelLevels (pan, volume); // (FPC's pads pan around the channel's pan, round 190q)
    // audio clip envelopes (round 190gi): this snapshot's table, every block while the song has one (and once more when it
    // has none left, so no instrument keeps a table that is going away); a song without any skips the call
    if (! state.song.clipEnvelopes.empty() || clipEnvTableShown)
        instrument.setClipEnvelopes (state.song.clipEnvelopes.empty() ? nullptr : &state.song.clipEnvelopes, chunkTps);
    // issue #14: the channel's pitch as it is now (a hosted plugin bends to it; native engines took it at note on)
    // (round 167a: the native generators move their sounding notes with it, as FL's do)
    // (round 173d: + the controller's pitch wheel, which FL's generators follow through the channel's pitch)
    instrument.setChannelPitchNow (channelKnobCents (state, i), c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (state) : 0.0f) + instrument.wheelCents());
    // issue #502 (round 190yt, revision 17 on): the Levels adjustment's Mod X / Y offsets as their clips have them now (an
    // offset without a clip keeps its saved value); bound only then, so every other channel skips this
    if (automation && (std::size_t) i < state.channelModAuto.size())
        if (const auto& mod = state.channelModAuto[(std::size_t) i]; mod[0] >= 0 || mod[1] >= 0)
            instrument.setLevelModOffsets (automated (mod[0], (c.misc.levels.modX + 1.0f) * 0.5f) * 2.0f - 1.0f,
                                           automated (mod[1], (c.misc.levels.modY + 1.0f) * 0.5f) * 2.0f - 1.0f);
    if (c.instrument == InstrumentKind::patcher) // its Hardware Insert nodes: this chunk's device buses (round 165c)
    {
        instrument.setHardwareIo (liveInput, hwOut != nullptr && hwOut->active.load (std::memory_order_relaxed) ? hwOut : nullptr, liveInputOffset);
        instrument.setStoppedSleep (sleepNow()); // (round 190ts: before idle() is asked below)
    }

    // idle channel, no notes in this chunk and no PDC: nothing to do (neither clear nor sum into the mixer)
    // (round 190yp, M-idle: while the live engine sleeps stopped, a PDC line that took only exact +0 samples for its whole
    // ring holds nothing but silence: the channel stays out while its instrument is idle, as one without a line; the
    // ring keeps its zeros, so what comes out later is the same. Not while playing or rendering: there the idle
    // instrument still renders, and its free-running state is part of the sound.)
    const auto* line = (std::size_t) i < state.channelDelays.size() ? state.channelDelays[(std::size_t) i].get() : nullptr;
    const auto lineEmpty = line != nullptr && sleepNow() && delayZerosLine[(std::size_t) i] == line && line->settled()
                           && delayZeros[(std::size_t) i] >= line->ringLength();
    const auto hasDelay = line != nullptr && ! line->passesThrough() && ! lineEmpty; // (round 190qh: a line moved to no delay)
    // (round 190yp, M-idle: while the live engine sleeps stopped (sleepNow(): never playing, an export or a tool), an
    // arpeggiator / echo delay at rest — nothing held, sounding or pending — adds nothing to a chunk without the channel's
    // notes, so the channel stays out while its instrument is idle, as one without them. Not while playing or rendering:
    // there the idle instrument still renders, and its free-running state (an LFO's phase) is part of the sound.)
    const auto stoppedRest = sleepNow();
    const auto busy = [stoppedRest] (const auto* unit) { return unit != nullptr && ! (stoppedRest && unit->resting()); };
    const auto hasArp = ((std::size_t) i < state.arpeggiators.size() && busy (state.arpeggiators[(std::size_t) i].get()))
                        || ((std::size_t) i < state.echoes.size() && busy (state.echoes[(std::size_t) i].get()));
    const auto* sources = state.hasMidiRoutes && (std::size_t) i < state.midiSources.size() && ! state.midiSources[(std::size_t) i].empty()
                              ? &state.midiSources[(std::size_t) i] : nullptr;
    const auto routed = [sources] (int channel) {
        return sources != nullptr && std::find (sources->begin(), sources->end(), channel) != sources->end();
    };
    // (round 190yp: the notes first — an instrument asked idle() then skips this chunk for sure if it says yes: Sytrus
    // replays a skipped chunk's time at the next beginChunk)
    if (! hasDelay && ! hasArp
        && std::none_of (events.begin(), events.end(), [&] (const NoteEvent& e) { return e.channel == i || routed (e.channel); })
        && (instrument.idle() || (sleepNow() && quietAsleep (state, i, c.instrument)))) // (190zh: playing, no call)
    {
        channelSilent[(std::size_t) i] = 1;
        releasingKeys[(std::size_t) i] = {}; // (round 190oa: no tail left)
        instrumentVoices[(std::size_t) i] = 1;  // (issue #496: none)
        instrument.restedLastChunk = true; // (round 190zj: Instrument::transportRepeats)
        return;
    }
    channelSilent[(std::size_t) i] = 0;
    instrument.restedLastChunk = false;
    const UnitTimer timer (profiling.load (std::memory_order_relaxed), units->channelNs[(std::size_t) i], &units->channelMaxNs[(std::size_t) i],
                           (countsAudio ? &units->blockSlowest : nullptr), dropouts::channelUnit (i));
    std::memset (l, 0, sizeof (float) * (std::size_t) n);
    std::memset (r, 0, sizeof (float) * (std::size_t) n);
    int position = 0;
    // the render calls up to `end`, split on the ticks of a stepped slide note (round 190jv): an engine moves a voice's
    // pitch between two calls, so each step lands on its tick, and the first one a sample after the slide's start
    auto& ticks = slideTicks[(std::size_t) i];
    auto* noteBlock = propsOf ((std::size_t) i); // (round 190ql: null = none, as past the old tables' end)
    auto* props = noteBlock != nullptr ? &noteBlock->slide : nullptr;
    // round 190zu-A (RackState::unitSplit): a channel whose levels move inside the piece renders up to each grid point,
    // then takes that point's values (channelPoint; before a note on the same sample, as a piece starting there did)
    const auto* const moving = Parts ? &state.splitChannelAutos[(std::size_t) i] : nullptr;
    int reached = 0; // (the grid points passed)
    const auto renderUntil = [&] (int end) noexcept {
        while (true)
        {
            // the next tick of the pitch slide and of the note properties' slide (issue #236; round 190pi: each on its
            // own schedule — the same ticks when one slide note moves both)
            const auto tickAt = [&] (double start, int k) {
                return k == 0 ? (start - chunkStartTick) / chunkTps + 1.0 : (start + k * flTickTicks - chunkStartTick) / chunkTps;
            };
            const auto pitchAt = ticks.k <= ticks.n && ticks.n > 0 ? tickAt (ticks.start, ticks.k) : HUGE_VAL;
            const auto propAt = props != nullptr && props->count > 0 && props->k <= props->steps && props->steps > 0
                                    ? tickAt (props->start, props->k) : HUGE_VAL;
            // (round 190zu-A: and the next grid point, a hair before it: one on `end` is taken before what comes there)
            const auto pointAt = Parts && reached < subCount ? (double) subAt[(std::size_t) reached] - 0.5 : HUGE_VAL;
            const auto at = Parts ? std::min (std::min (pitchAt, propAt), pointAt) : std::min (pitchAt, propAt);
            if (! std::isfinite (at) || at >= (double) end)
                break;
            const auto split = (int) std::lround (at);
            if (split > position && (split < end || (Parts && pointAt == at)))
            {
                instrument.render (l + position, r + position, split - position, gl, gr);
                position = split;
            }
            if (pitchAt == at)
                ++ticks.k;
            if (propAt == at)
                stepPropSlide (instrument, i, props->k++);
            if constexpr (Parts)
                if (pointAt == at)
                {
                    const auto g = channelPoint (state, i, instrument, *moving, ++reached);
                    volume = g.volume, pan = g.pan, gl = g.gl, gr = g.gr;
                }
        }
        if (end > position)
        {
            instrument.render (l + position, r + position, end - position, gl, gr);
            position = end;
        }
    };

    // arpeggiator: the channel's notes become the arpeggio sequence
    const NoteEvent* list = events.begin();
    int listCount = events.size();

    if ((std::size_t) i < state.arpeggiators.size() && state.arpeggiators[(std::size_t) i] != nullptr)
    {
        auto& arp = *state.arpeggiators[(std::size_t) i];
        int inCount = 0;

        for (const auto& e : events)
            if (e.channel == i && inCount < Arpeggiator::maxEvents)
                arp.input[(std::size_t) inCount++] = e;

        int outCount = 0;
        arp.flSlideLaw = state.song.slideNoteProps; // (round 190pi)
        arp.process (i, arp.input.data(), inCount, chunkStartTick, chunkTps, n, c.arp, arp.output.data(), outCount);
        for (int k = 0; k < outCount; ++k) // (the arpeggio's notes are its own: no scheduled note's identity, round 190ej)
            arp.output[(std::size_t) k].noteId = 0;
        // FL cuts an arpeggio note at its gate even on a sample that plays out (REA round 146b [EXEC: FL's renders of
        // its Sampler render test]): the arpeggio is one voice, so its "off" stops the channel's sound (not with the
        // echo delay, whose echoes keep ringing)
        if (! c.misc.echo.enabled())
            for (int k = 0; k < outCount; ++k)
                if (arp.output[(std::size_t) k].type == NoteEvent::Type::off)
                    arp.output[(std::size_t) k].type = NoteEvent::Type::choke;
        list = arp.output.data();
        listCount = outCount;
    }

    // FL's echo delay (Misc tab): the channel's notes (after the arpeggio) and their echoes
    const float* gains = nullptr;
    if ((std::size_t) i < state.echoes.size() && state.echoes[(std::size_t) i] != nullptr)
    {
        auto& echo = *state.echoes[(std::size_t) i];
        int inCount = 0;
        for (int k = 0; k < listCount; ++k)
            if (list[k].channel == i && inCount < channelmisc::NoteEcho::maxEvents)
                echo.input[(std::size_t) inCount++] = list[k];
        int outCount = 0;
        echo.process (i, echo.input.data(), inCount, chunkStartTick, chunkTps, n, c.misc.echo, echo.output.data(), echo.outputGains.data(), outCount);
        list = echo.output.data();
        listCount = outCount;
        gains = echo.outputGains.data();
    }
    const auto tracking = c.misc.key.pan != 0.0f || c.misc.velocity.pan != 0.0f;
    const auto modTracking = c.misc.key.modX != 0.0f || c.misc.key.modY != 0.0f || c.misc.velocity.modX != 0.0f || c.misc.velocity.modY != 0.0f;
    // FL's Add to key (round 149): the root note moves the notes of instruments that are not samplers
    const auto keyShift = c.misc.addToKey && c.instrument != InstrumentKind::sampler ? 60 - c.misc.rootNote : 0;

    auto sourceSet = false;
    for (int index = 0; index < listCount; ++index)
    {
        auto shifted = list[index];
        if (keyShift != 0 && shifted.channel == i)
            shifted.key = std::clamp (shifted.key + keyShift, 0, 127);
        const auto& e = shifted;

        if (e.channel != i)
        {
            // a note of a MIDI Out channel on this plugin's MIDI input port, with that MIDI Out's MIDI channel
            if (sources == nullptr || ! routed (e.channel)
                || (e.type != NoteEvent::Type::on && e.type != NoteEvent::Type::off && e.type != NoteEvent::Type::voiceProp))
                continue;
            if (e.port == -2) // (a VFX channel's own note: its processor's output goes out instead)
                continue;
            if (e.sampleOffset > position)
                renderUntil (e.sampleOffset);
            // (each route from that channel: its port and MIDI channel, round 162)
            for (const auto& route : state.midiRoutesIn[(std::size_t) i])
            {
                if (route.other != e.channel || (e.port >= 0 && route.port != e.port) || (e.port < 0 && route.portOnly))
                    continue;
                // (a VFX channel's voice keeps its colour as the MIDI channel; so does a MIDI Out's note with "Map note
                // color to MIDI channel", round 167i)
                const auto midiChannel = e.port >= 0 || ((std::size_t) e.channel < state.mapNoteColour.size() && state.mapNoteColour[(std::size_t) e.channel] != 0)
                                             ? (int) (e.colour & 15)
                                             : route.midiChannel;
                if (e.type == NoteEvent::Type::voiceProp) // (round 165c: outside a Patcher too)
                    instrument.voicePropertyPort (route.port, e.key, e.prop, e.velocity, midiChannel);
                else if (e.type == NoteEvent::Type::on)
                {
                    if (! c.muted && ! state.song.channels[(std::size_t) e.channel].muted)
                    {
                        if (e.port >= 0)
                        {
                            instrument.setNextNoteExpression (e.pan, e.cents, e.porta);
                            instrument.setNextNoteModulation (e.modX, e.modY);
                            instrument.setNextNoteColour (e.colour);
                        }
                        instrument.noteOnPort (route.port, e.key, e.velocity, midiChannel);
                    }
                }
                else
                {
                    if (e.port >= 0)
                        instrument.setNextNoteRelease (e.release);
                    instrument.noteOffPort (route.port, e.key, midiChannel);
                }
            }
            continue;
        }
        if (e.port < 0 && e.type == NoteEvent::Type::voiceProp && e.expression)
        {
            // MPE stage 2 (issue #108, core/NoteCurves.h): a song note's pitch / timbre / pressure curve moving while it
            // sounds, as a played MPE note's (the live queue): the channel's tuning on top of its own cents
            if (e.sampleOffset > position)
                renderUntil (e.sampleOffset);
            if (! c.muted)
                instrument.noteExpression (e.key, e.prop, e.velocity,
                                           c.misc.fineTune + instrument.wheelCents()
                                               + (c.misc.mainPitch && c.instrument != InstrumentKind::audioClip ? masterPitchNow (state) : 0.0f));
            continue;
        }
        if (e.port >= 0 || e.type == NoteEvent::Type::voiceProp) // (what this channel sends out on a port is for the others)
            continue;

        if (e.sampleOffset > position)
            renderUntil (e.sampleOffset);
        // (round 190jl: a live note routed through the channel's note path keeps its MIDI input, so a MIDI Out does
        // not send it back to that device)
        if (e.source != 0 || sourceSet)
        {
            instrument.setNoteSource (e.source);
            sourceSet = e.source != 0;
        }

        auto& held = heldNotes[(std::size_t) i];
        const auto bit = std::uint64_t { 1 } << (e.key & 63);
        if (e.type == NoteEvent::Type::on)
        {
            if (e.key >= 0 && e.key < 128)
            {
                held[(std::size_t) (e.key >> 6)] |= bit;
                struckNotes[(std::size_t) i][(std::size_t) (e.key >> 6)] |= bit;
                if (state.modStateful) // (round 190ox: an envelope / keytrack / velocity modulator's notes)
                    noteStruck (i, e.key, e.velocity);
            }
            // FL's key region (round 164): the channel plays only the notes inside it (audio clips: the key is the clip)
            const auto inRegion = c.instrument == InstrumentKind::audioClip || c.inKeyRegion (list[index].key);
            if (! c.muted && inRegion)
            {
                // (an audio clip follows its fine tune, not the main pitch: LYNX never moved clips with it)
                const auto noteCents = e.cents + c.misc.fineTune + instrument.wheelCents()
                                       + (c.misc.mainPitch && c.instrument != InstrumentKind::audioClip ? masterPitchNow (state) : 0.0f);
                // FL's channel Mono / Porta (round 168l): a Mono note over a held one moves the sounding voice instead
                auto mode = polyMode (c, instrument);
                const auto glideSamples = (float) (channelpoly::glideBeats (mode.portaBeats) * ppq / std::max (1.0e-9, chunkTps.get()));
                auto& poly = polyLayers[(std::size_t) i];
                if (mode.mono && mode.voiceLife)
                    mode.alive = instrument.keySounding (poly.soundingKey (e.colour));
                // (an echo delay's repeats are FL's generated voices: they don't enter the Mono list)
                const auto on = e.echo ? channelpoly::On {} : poly.noteOn (mode, e.key, noteCents, e.porta, e.colour);
                if (on.release >= 0)
                {
                    instrument.noteOff (on.release);
                    voiceOrders[(std::size_t) i].noteOff (on.release);
                }
                if (! on.start)
                {
                    if (on.slide)
                        instrument.slideTo (e.key, noteCents, glideSamples);
                    continue;
                }
                // Max polyphony: the oldest note is released first
                if (const auto limit = voiceLimitFor (c.maxPolyphony, channelMono (c)); limit > 0)
                    if (const auto victim = voiceOrders[(std::size_t) i].noteOn (e.key, limit); victim >= 0)
                        instrument.noteOff (victim);
                const auto pan = tracking ? channelmisc::trackedPan (c.misc, e.key, e.velocity, e.pan, c.engineRev) : e.pan;
                // (porta: the voice starts at the group's last note and glides to its own pitch, HostSlide::anchor)
                instrument.setNextNoteExpression (pan, noteCents + (on.glide ? on.glideFrom : 0.0f), e.porta);
                HostSlide::pendingGlide() = { on.glide ? on.glideFrom : 0.0f, on.glide ? glideSamples : 0.0f, false };
                {
                    const auto [modX, modY] = modTracking ? channelmisc::trackedModulation (c.misc, e.key, e.velocity, e.modX, e.modY)
                                                          : std::pair<float, float> { e.modX, e.modY };
                    instrument.setNextNoteModulation (modX, modY);
                }
                instrument.setNextNoteColour (e.colour);

                if (e.clipPitch != 0.0f)
                    instrument.setNextClipPitch (e.clipPitch);
                if (e.clipStretch != 1.0f)
                    instrument.setNextClipStretch (e.clipStretch);
                if (e.fadeIn > 0.0f || e.fadeOut > 0.0f || e.fadeShape != 0)
                    instrument.setNextClipFades (e.clipElapsed, e.clipRemaining, e.fadeIn, e.fadeOut, e.fadeShape, e.fadeInTension, e.fadeOutTension);
                if (e.clipEnvelope >= 0) // (round 190gi)
                    instrument.setNextClipEnvelope (e.clipEnvelope, e.clipEnvTick);

                // an echo's volume: the instrument scales the voice, else (engines without it) the velocity
                auto velocity = e.velocity;
                const auto gain = e.gain * (gains != nullptr ? gains[index] : 1.0f);
                if (gain != 1.0f && ! instrument.setNextNoteGain (gain))
                    velocity *= gain;
                instrument.setNextNoteFinePitch (e.cents); // (issue #63: a hosted plugin's key and VST3 tuning)
                instrument.setNextNoteId (e.noteId);     // (round 190ej: the voice is this note's)
                if (e.key >= 0 && e.key < 128 && noteBlock != nullptr) // (issue #236: what a slide moves from)
                {
                    const auto [modX, modY] = modTracking ? channelmisc::trackedModulation (c.misc, e.key, e.velocity, e.modX, e.modY)
                                                          : std::pair<float, float> { e.modX, e.modY };
                    noteBlock->notes[(std::size_t) e.key] = { velocity, pan, modX, modY, e.cents, e.colour };
                }
                instrument.noteOnAt (e.key, velocity, e.startSeconds);
                instrument.setNextNoteId (0);
                HostSlide::pendingGlide() = {};
            }
        }
        else if (e.type == NoteEvent::Type::slide)
        {
            // FL's native generators: the slide moves in steps on FL's ticks (round 190jv, core/HostSlide.h Steps)
            const auto flTicks = stepsSlides (c.instrument) ? (int) std::lround ((double) e.slideSamples * chunkTps / flTickTicks) : 0;
            const auto ticksBefore = ticks; // (round 190pi: a slide that moves nothing leaves them)
            if (flTicks > 0)
            {
                HostSlide::pendingSteps() = { flTicks, (float) (flTickTicks / chunkTps / std::max (1.0, (double) e.slideSamples)) };
                ticks = { chunkStartTick + (double) e.sampleOffset * chunkTps, 0, flTicks };
            }
            // (the controller's pitch wheel as in a note's own cents: the slide let go of it, issue #547)
            const auto slideCents = e.cents + c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (state) : 0.0f) + instrument.wheelCents();
            // FL's slide note (round 190pi, REA_rodada190pi §2): it moves the held notes of its own colour only, each by the
            // interval from the highest of them to its key (HostSlide::pendingShift) — not every voice to its key; with
            // none of its colour held it moves nothing. One held key of its colour and nothing else: the plain slide
            NoteMask group {};
            bool plain = true, none = false;
            if (state.song.slideNoteProps && ! e.arpGlide && ! channelMono (c) && noteBlock != nullptr)
            {
                const auto& keys = heldNotes[(std::size_t) i];
                const auto* props = noteBlock->notes.data();
                int top = -1, inGroup = 0, all = 0;
                for (int k = 0; k < 128; ++k)
                    if ((keys[(std::size_t) (k >> 6)] >> (k & 63)) & 1u)
                    {
                        ++all;
                        if (props[k].colour == e.colour)
                            group[(std::size_t) (k >> 6)] |= std::uint64_t { 1 } << (k & 63), ++inGroup, top = k;
                    }
                none = all > 0 && inGroup == 0;
                plain = all == 0 || (inGroup == 1 && all == 1);
                if (! plain && ! none)
                {
                    auto& shift = HostSlide::pendingShift();
                    shift = { true, 100.0f * (float) (e.key - top) + e.cents - props[top].cents, group };
                }
            }
            if (! none)
                instrument.slideTo (e.key, slideCents, e.slideSamples);
            HostSlide::pendingShift() = {};
            HostSlide::pendingSteps() = {};
            if (none)
            {
                ticks = ticksBefore; // (FL 2026 [EXEC]: a slide note of a colour no held note has moves nothing)
                continue;
            }
            // issue #236 (round 190od): FL's slide note moves the sounding notes' velocity, pan and Mod X / Y to its own
            // as well, in the same n + 1 steps on FL's ticks (every engine: the property steps are the host's)
            // (an arpeggiator's own Slide step glides the pitch only, round 190pi)
            if (state.song.slideNoteProps && ! c.muted && ! e.arpGlide)
            {
                const auto n = std::max (0, (int) std::lround ((double) e.slideSamples * chunkTps / flTickTicks));
                startPropSlide (i, e, n, stepsSlides (c.instrument), plain ? nullptr : &group);
                if (noteBlock != nullptr && noteBlock->slide.count > 0)
                {
                    auto& p = noteBlock->slide;
                    p.start = chunkStartTick + (double) e.sampleOffset * chunkTps; // (its own ticks, round 190pi)
                    p.k = 0;
                    if (n == 0) // (shorter than a tick: at once)
                        stepPropSlide (instrument, i, 0);
                }
            }
        }
        else if (e.type == NoteEvent::Type::choke)
        {
            instrument.cut(); // short fade, like FL's "cut"
            if (noteBlock != nullptr)
                noteBlock->slide.count = 0; // (issue #236)
            held = {};
            voiceOrders[(std::size_t) i].clear();
            polyLayers[(std::size_t) i].clear();
        }
        else
        {
            instrument.setNextNoteRelease (e.release);
            // a Mono channel (round 168l): the voice ends with the last held note, else it glides back to the newest
            const auto mode = polyMode (c, instrument);
            const auto off = e.echo ? channelpoly::Off { e.key } : polyLayers[(std::size_t) i].noteOff (mode, e.key, e.colour);
            if (off.slide)
                instrument.slideTo (off.key, off.cents,
                                    (float) (channelpoly::glideBeats (mode.portaBeats) * ppq / std::max (1.0e-9, chunkTps.get())));
            if (off.release >= 0)
            {
                // FL ends the note's own voice (round 190ej); a Mono channel's shared voice ends with its last note
                instrument.setNextNoteOffId (mode.mono ? 0u : e.noteId);
                instrument.noteOff (off.release);
                instrument.setNextNoteOffId (0);
                voiceOrders[(std::size_t) i].noteOff (off.release);
            }
            if (e.key >= 0 && e.key < 128)
                held[(std::size_t) (e.key >> 6)] &= ~bit;
        }
    }

    if (sourceSet)
        instrument.setNoteSource (0);
    renderUntil (n);

    // round 190sm: an instrument that output NaN / inf (an unstable engine state: FL Slayer's bank on arm64 before its
    // rounding fix, a broken sample) is muted for this block and its voices cut, as the effect slots' guard does, so the
    // values never reach the mixer track, its effects or the master (a track without effects had no guard at all)
    if (! finiteBlock (l, r, n))
    {
        std::memset (l, 0, sizeof (float) * (std::size_t) n);
        std::memset (r, 0, sizeof (float) * (std::size_t) n);
        instrument.cut();
        nonFiniteInstrumentBlocksCount.fetch_add (1, std::memory_order_relaxed);
    }

    if (sleepNow()) [[unlikely]]
        countQuiet (state, i, c.instrument, l, r, n, hasDelay || hasArp); // (round 190yt, 190yp's D3)
    else if ((std::size_t) i < stoppedQuiet.size()) // (round 190zh: countQuiet's answer while playing, without the call)
    {
        stoppedQuietSerial[(std::size_t) i] = state.serial;
        stoppedQuiet[(std::size_t) i] = 0;
    }

    // round 190oa (DF-29): released voices count until the channel's tail has died away (−100 dB); looked at only
    // while there are some
    // issue #496 (round 190xm): an instrument that counts its own voices says how many it mixes (FL's POLY counts its
    // voice pool: a voice from its note on until its release has ended)
    const auto own = instrument.voicesSounding();
    instrumentVoices[(std::size_t) i] = (std::int16_t) (own >= 0 ? std::min (own, 30000) + 1 : 0);
    if (auto& releasing = releasingKeys[(std::size_t) i]; own >= 0)
        releasing = {};
    else if ((releasing[0] | releasing[1]) != 0)
    {
        const auto quiet = [n] (const float* x) {
            float peak = 0.0f;
            for (int k = 0; k < n; ++k)
                peak = std::max (peak, std::abs (x[k]));
            return peak < 1.0e-5f;
        };
        if (instrument.idle() || (quiet (l) && quiet (r)))
            releasing = {};
    }

    // PDC: this channel arrives before the track's others; delay until aligned
    if ((std::size_t) i < state.channelDelays.size() && state.channelDelays[(std::size_t) i] != nullptr)
    {
        auto* line = state.channelDelays[(std::size_t) i].get();
        // (round 190yp: the exact +0 run going in, counted only while the stopped engine sleeps, see the idle test above)
        auto& zeros = delayZeros[(std::size_t) i];
        if (delayZerosLine[(std::size_t) i] != line)
            delayZerosLine[(std::size_t) i] = line, zeros = 0;
        if (sleepNow())
        {
            auto plusZero = true;
            for (int k = 0; k < n && plusZero; ++k)
                plusZero = std::bit_cast<std::uint32_t> (l[k]) == 0u && std::bit_cast<std::uint32_t> (r[k]) == 0u;
            zeros = plusZero ? std::min (zeros + n, 1 << 30) : 0;
        }
        else
            zeros = 0;
        line->process (l, r, n);
    }
}

// Round 190zh (a324c5): the insert's EQ as its clips have it this block (FL 0x1FD0…, fltarget: FL's raw values and
// readings); a quantity without a clip, or before its clip's first point, keeps the track's own value. Unbound: the track's
// EQ itself (no copy)
const TrackEq& RackRenderer::trackEqNow (const RackState& state, const MixerTrack& track, int t) noexcept
{
    if (! state.hasAutomation || (std::size_t) t >= state.mixerEqBound.size() || state.mixerEqBound[(std::size_t) t] == 0)
        return track.eq;
    auto& scratch = trackEqs[(std::size_t) t].clipped; // (the caller checked t; each insert's own, no copy per block when unbound)
    scratch = track.eq;
    const auto& slots = state.mixerEqAuto[(std::size_t) t];
    for (int k = 0; k < fltarget::eqParams; ++k)
    {
        const auto v = automated (slots[(std::size_t) k], std::numeric_limits<float>::quiet_NaN());
        if (std::isnan (v))
            continue;
        const auto band = (std::size_t) (k % 3);
        (k / 3 == 0 ? scratch.gainDb[band] : k / 3 == 1 ? scratch.hz[band] : scratch.width[band]) = fltarget::eqFromValue (k, v);
    }
    return scratch;
}

// The insert's EQ may run this block: its own settings, or a clip on one of them (round 190zh: conservative, so a clip that
// brings a band in is never skipped by the idle-insert shortcuts)
bool RackRenderer::trackEqMayRun (const RackState& state, const MixerTrack& track, int t) noexcept
{
    return track.eq.active()
           || (! track.eq.bypassed && (std::size_t) t < state.mixerEqBound.size() && state.mixerEqBound[(std::size_t) t] != 0);
}

void RackRenderer::applyTrackEq (const RackState& state, const MixerTrack& track, int t, bool bypassed, float* l, float* r, int n) noexcept
{
    if ((std::size_t) t >= trackEqs.size())
        return;

    auto& eq = trackEqs[(std::size_t) t];
    const auto& wanted = trackEqNow (state, track, t);

    if (bypassed || ! wanted.active()) // clean mixer (round 163): no built-in processing, the samples pass untouched
    {
        if (eq.running)
            eq = {}; // off: reset the filters so they don't come back with a stale tail
        return;
    }

    if (! eq.running || ! (eq.settings == wanted))
    {
        // new coefficients, keeping the filter state (no click when adjusting)
        const auto& s = wanted;
        eq.bands[0].shelf (sampleRate, std::min ((double) s.hz[0], sampleRate * 0.45), s.gainDb[0], false, TrackEq::shelfSlope (s.width[0]));
        eq.bands[1].peaking (sampleRate, std::min ((double) s.hz[1], sampleRate * 0.45), TrackEq::peakQ (s.width[1]), s.gainDb[1]);
        eq.bands[2].shelf (sampleRate, std::min ((double) s.hz[2], sampleRate * 0.45), s.gainDb[2], true, TrackEq::shelfSlope (s.width[2]));

        for (std::size_t b = 0; b < 3; ++b)
            if (s.gainDb[b] == 0.0f)
                eq.bands[b].reset();

        eq.settings = s;
        eq.running = true;
    }

    for (std::size_t b = 0; b < 3; ++b)
    {
        if (eq.settings.gainDb[b] == 0.0f)
            continue; // band at 0 dB: not processed (like FL)

        eq.bands[b].processBlock (l, r, n);
    }
}

// effects whose controlOutput() an editor shows live
static bool hasLiveMeters (EffectKind kind) noexcept
{
    // round 129: the voice tools (Quell's reduction meter was never published) and the basic compressor's meters
    return mixsuite::isSuiteKind (kind) || dyn::isDynKind (kind) || kind == EffectKind::lynxTune || kind == EffectKind::facetEq
           || kind == EffectKind::apexLimiter || voicetools::isVoiceKind (kind) || kind == EffectKind::compressor
           || kind == EffectKind::echoform // round 135w: Echoform's output meter
           || kind == EffectKind::autoPan || kind == EffectKind::voiceShift // round 135: the pan position, the shifter's notes
           || kind == EffectKind::hardwareInsert // round 164d: send / return levels, the ping
           || kind == EffectKind::xyController || kind == EffectKind::xyzController // round 164: the pad's target and outputs
           || kind == EffectKind::peakController // issue #66: its display's Peak + LFO, Peak and LFO lines
           || kind == EffectKind::grossBeat // round 190ih: its playback locator and the playing / queued slots
           || kind == EffectKind::vocoder // round 190ld: Fruity Vocoder's live band levels (only while its editor shows them)
           || kind == EffectKind::fruityMultiband // round 190mf: Fruity Multiband Compressor's band meters (the same)
           || kind == EffectKind::maximus // round 190oa: Maximus' Monitor band levels (the same)
           || kind == EffectKind::pitchCorrect; // round 190oa: Pitcher's input / output pitch strips
}

// Round 190wv (W4 P14): LYNX_PLAY_SLEEP=off: no play sleep (A/B); =all: every kind that sleeps stopped (nativebench --wake
// finds the kinds whose wake is bit for bit; playSleepKind's list)
static int playSleepMode() noexcept
{
    static const int mode = [] {
        const char* e = std::getenv ("LYNX_PLAY_SLEEP");
        const std::string v = e != nullptr ? e : "";
        return v == "off" || v == "0" ? 0 : v == "all" ? 2 : 1;
    }();
    return mode;
}

bool RackRenderer::playSleepEnabled() noexcept
{
    return playSleepMode() != 0;
}

// The kinds whose settled state is all zeros, so that skipping them in exact silence changes no bit of what they play
// next: nativebench --wake (a programme, 12 s of silence, the programme again; each kind with its default and two
// random settings) gave the same output with and without play sleep, and they did sleep. Not listed: kinds whose
// silence keeps time (LFOs, tempo-synced or free-running modulation, envelope followers that keep decaying below what
// reaches the output, noise generators) and the ones that never settle to exact zeros in that time.
// (round 190wv, nativebench --wake 5 at 48 kHz / 512: 153 kinds × 5 settings; these four slept in every setting and
// woke bit for bit. Utility and Parametric EQ slept in some settings only; the others never reached exact zeros in
// 12 s — anti-denormal offsets, float tails that keep moving, modulation — so they are not listed)
constexpr EffectKind playSleepKinds[] = { EffectKind::eq, EffectKind::limiter, EffectKind::filter, EffectKind::distortion };

bool playSleepKind (EffectKind kind) noexcept
{
    if (playSleepMode() == 2)
        return true;
    static const auto table = [] {
        std::array<bool, (std::size_t) lastEffectKind + 1> t {};
        for (const auto k : playSleepKinds)
            t[(std::size_t) k] = true;
        return t;
    }();
    return (std::size_t) kind < table.size() && table[(std::size_t) kind];
}

RackState::SlotPlan RackState::planSlot (const RackState& state, int track, std::size_t i) noexcept
{
    SlotPlan p;
    const auto& slot = state.song.mixer[(std::size_t) track].effects[i];
    p.kind = slot.kind;
    p.active = state.song.slotActive (state.song.mixer[(std::size_t) track], slot); // (round 190to: and the insert's effects switch)
    p.mix = slot.mix;
    p.hasMixAuto = (std::size_t) track < state.effectMixAuto.size() && i < state.effectMixAuto[(std::size_t) track].size();
    p.mixAuto = p.hasMixAuto ? state.effectMixAuto[(std::size_t) track][i] : -1;
    // round 190zh: a clip on the slot's switch (FL 0x1F00) decides `active` each block; the rest of slotActive stays
    p.enabledAuto = (std::size_t) track < state.effectEnabledAuto.size() && i < state.effectEnabledAuto[(std::size_t) track].size()
                        ? state.effectEnabledAuto[(std::size_t) track][i]
                        : -1;
    // (Song::slotActive with the slot's own switch on)
    p.activeIfOn = state.song.mixer[(std::size_t) track].effectsOn && ! (state.song.substitutesBypassed && slot.isSubstitute());
    p.isPlugin = slot.kind == EffectKind::plugin;
    p.routed = p.isPlugin && (std::size_t) track < state.slotConnections.size() && i < state.slotConnections[(std::size_t) track].size()
               && state.slotConnections[(std::size_t) track][i].routed;
    p.longHold = p.isPlugin || slot.kind == EffectKind::patcher;
    p.liveMeters = hasLiveMeters (slot.kind);
    p.sends = slot.kind == EffectKind::fruitySend || slot.kind == EffectKind::patcher || slot.kind == EffectKind::transmitter
              || slot.kind == EffectKind::flTransporter || slot.kind == EffectKind::equo || slot.kind == EffectKind::surroundPanner || p.routed;
    // smart disable (runEffects; FL's global switch is read there, live):
    // (not Gross Beat: its buffer must keep recording the silence it may play back later, as in FL)
    // (nor Newtone / Newtime: in slave mode they play their sample whatever the input)
    // (nor a slot whose "Smart disable" is off, or a plugin that does not allow it — FL's per-plugin options, REA round 139)
    // (nor a hosted effect whose input 1 comes from another insert: its own input says nothing; round 189j)
    p.smartEligible = slot.smartDisable && ! (p.isPlugin && ! slot.plugin.allowSmartDisable)
                      && ! (p.routed && state.slotConnections[(std::size_t) track][i].mainSource > 0)
                      && slot.kind != EffectKind::grossBeat && slot.kind != EffectKind::newtone
                      && slot.kind != EffectKind::newtime
                      && slot.kind != EffectKind::scratcher // (nor the Scratcher: its turntable plays whatever the input)
                      && slot.kind != EffectKind::edison // (nor Edison: it records silence and plays whatever the input, round 190cd)
                      && slot.kind != EffectKind::hardwareInsert // (nor the hardware insert: outboard gear has its own tails and noise)
                      && ! (slot.kind == EffectKind::patcher && patcher::usesHardwareIo (slot.patcher)) // (nor a Patcher holding one, round 165c)
                      // (nor a controller: its outputs move whatever the sound — a silent insert is their usual place; round 164)
                      && slot.kind != EffectKind::formulaController
                      && slot.kind != EffectKind::xyController && slot.kind != EffectKind::xyzController
                      && slot.kind != EffectKind::controlSurface
                      && slot.kind != EffectKind::peakController // (issue #66: its LFO runs and its peak falls in silence, as FL's)
                      // round 164c: a visual plugin keeps recording silence (its display falls, the video export stays in time)
                      && slot.kind != EffectKind::waveCandy && slot.kind != EffectKind::visualizer
                      && slot.kind != EffectKind::tuner // (round 165g: the tuner's display follows the signal into silence)
                      // (round 166f: nor Facet EQ playing its comparative target — the sidechain plays while this track is silent)
                      && ! (slot.kind == EffectKind::facetEq && facet::listensToTarget (slot.params));
    // round 190gp: a built-in's declared tail (Effect::tailSamples) may end its smart-disable hold early; not with a
    // side input (what it hears there moves its state while its own input is silent)
    // (round 190jg: a hosted plugin too, when it declares its tail — CLAP's clap.tail, PluginEffect::tailSamples)
    p.tailHold = (! p.longHold || p.isPlugin) && slot.sidechain < 0 && slot.sidechain2 < 0;
    // round 190ts: sleep while stopped (RackRenderer::setStoppedSleep): LYNX's own devices only, whatever the slot's
    // "Smart disable" says (the sound is the same: their silence is known), with the kinds smart disable leaves out still
    // out, no side input and no Patcher (its graph sleeps by itself, Graph::setStoppedSleep); never a hosted plugin
    p.stoppedSleep = ! p.isPlugin && slot.kind != EffectKind::patcher && slot.sidechain < 0 && slot.sidechain2 < 0
                     && slot.kind != EffectKind::grossBeat && slot.kind != EffectKind::newtone && slot.kind != EffectKind::newtime
                     && slot.kind != EffectKind::scratcher && slot.kind != EffectKind::edison && slot.kind != EffectKind::hardwareInsert
                     && slot.kind != EffectKind::formulaController && slot.kind != EffectKind::xyController
                     && slot.kind != EffectKind::xyzController && slot.kind != EffectKind::controlSurface
                     && slot.kind != EffectKind::peakController && slot.kind != EffectKind::waveCandy
                     && slot.kind != EffectKind::visualizer && slot.kind != EffectKind::tuner
                     && ! (slot.kind == EffectKind::facetEq && facet::listensToTarget (slot.params));
    p.idleBlocks = slot.kind == EffectKind::newtone || slot.kind == EffectKind::newtime;
    p.used = (int) std::min (slot.params.size(), effectInfo (slot.kind).params.size());
    // round 190pt: a Vocodex with liveControls has FL's 20 controls as hidden parameters that automation moves
    if (slot.kind == EffectKind::vocodex && slot.params[(std::size_t) vocodex::liveControls] >= 0.5f)
        p.used = vocodex::paramCount;
    p.firstAutomated = p.used;
    if ((std::size_t) track < state.effectParamAuto.size() && i < state.effectParamAuto[(std::size_t) track].size())
    {
        const auto& autos = state.effectParamAuto[(std::size_t) track][i];
        if ((std::size_t) track < state.slotAutoBound.size() && state.slotAutoBound[(std::size_t) track] == 0)
            p.firstAutomated = p.endAutomated = p.used; // (round 190zu: no slot parameter of the track is bound: what the scans below find)
        else
        {
            p.firstAutomated = 0;
            while (p.firstAutomated < p.used && autos[(std::size_t) p.firstAutomated] < 0)
                ++p.firstAutomated;
            p.endAutomated = p.used;
            while (p.endAutomated > p.firstAutomated && autos[(std::size_t) p.endAutomated - 1] < 0)
                --p.endAutomated;
        }
    }
    // round 190wv (W4 P14): may sleep while playing (RackRenderer::runEffects): a built-in that may sleep stopped, with a
    // declared tail and no side input, of a kind whose settled state is all zeros (playSleepKind: checked bit for bit by
    // nativebench --wake), sending nowhere, with nothing automated (a parameter moved in silence moves its smoothing)
    p.playSleep = p.stoppedSleep && p.tailHold && ! p.sends && ! p.liveMeters && p.firstAutomated >= p.used && p.mixAuto < 0 && p.enabledAuto < 0
                  && playSleepKind (slot.kind);
    return p;
}

void RackState::buildSlotPlans()
{
    const Song& song = this->song; // (round 190sz: reads only; the lists may be shared with the engine's song)
    slotPlans.assign (effects.size(), {});
    for (std::size_t t = 0; t < effects.size() && t < song.mixer.size(); ++t)
    {
        const auto count = std::min (effects[t].size(), song.mixer[t].effects.size());
        slotPlans[t].reserve (count);
        for (std::size_t i = 0; i < count; ++i)
            slotPlans[t].push_back (planSlot (*this, (int) t, i));
    }
}

// ---- Round 190zu-A (190zq's owner decision 1): the automated values move inside the units they drive -------------------
std::atomic<bool>& unitSplitEnabled() noexcept
{
    static std::atomic<bool> on { [] { const char* e = std::getenv ("LYNX_UNIT_SPLIT"); return e == nullptr || std::atoi (e) != 0; }() };
    return on;
}

namespace
{
// a slot whose parameters, mix or switch may move inside it: it is called once per sub-range with nothing outside its
// own input and output read at the piece's offsets (no side input, no taps it sends into, no device buses, no Patcher,
// which takes its parameters on its own paths). Round 191a: a hosted plugin is (its parameters set at each grid point,
// its timed changes per sub-range: RackRenderer::queueTimedParts); one routed to / from other inserts is refused by
// buildUnitSplit (RackState::slotConnections)
bool splittableSlot (const EffectSlot& slot) noexcept
{
    switch (slot.kind)
    {
        case EffectKind::patcher: case EffectKind::hardwareInsert: case EffectKind::fruitySend:
        case EffectKind::transmitter: case EffectKind::flTransporter: case EffectKind::equo: case EffectKind::surroundPanner:
        case EffectKind::parallel:
            return false;
        default:
            return slot.sidechain < 0 && slot.sidechain2 < 0 && ! slot.isSubstitute();
    }
}

// a channel parameter whose value may move inside the channel's own render (renderChannel's grid points): LYNX's own
// instruments' knobs, a hosted plugin's parameters (round 191a: set at each point; its timed changes per sub-range) and the
// channel's pitch knob. Not a Patcher (its own sample-accurate paths), nor
// a pitch bend or a MIDI control (they reach the controller's wheel, a port, other channels), nor the instruments that
// drive other channels (MIDI Out, Layer, the controllers)
bool splittableChannelParam (const Song& song, int channel, int param) noexcept
{
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    if (param == channelPitchParam)
        return true;
    if (midictl::isMidiParam (param) || midictl::isPitchBend (param))
        return false;
    switch (song.channels[(std::size_t) channel].instrument)
    {
        case InstrumentKind::patcher: case InstrumentKind::midiOut: case InstrumentKind::layer:
        case InstrumentKind::controller: case InstrumentKind::dashboard: case InstrumentKind::voltage:
            return false;
        default:
            return true;
    }
}

// round 191a: a binding of a hosted effect slot's parameter (pluginParams, channel < 0) that may move inside the slot
bool splittableSlotBinding (const Song& song, int track, int slot) noexcept
{
    return track >= 0 && track < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) track].effects.size()
           && song.mixer[(std::size_t) track].effects[(std::size_t) slot].kind == EffectKind::plugin
           && splittableSlot (song.mixer[(std::size_t) track].effects[(std::size_t) slot]);
}

bool slotsAtLeast (const EffectSlot& slot, int rev) noexcept;
bool docAtLeast (const PatcherDoc& doc, int rev) noexcept
{
    for (const auto& node : doc.nodes)
        if (! slotsAtLeast (node.effect, rev) || node.channel.engineRev < rev || ! docAtLeast (node.channel.patcher, rev))
            return false;
    return true;
}
bool slotsAtLeast (const EffectSlot& slot, int rev) noexcept
{
    if (slot.engineRev < rev)
        return false;
    for (const auto& b : slot.branches)
        for (const auto& inner : b.chain)
            if (! slotsAtLeast (inner, rev))
                return false;
    return docAtLeast (slot.patcher, rev);
}
} // namespace

// Whether a song plays its automation by RackState::unitSplit's law. Only LYNX's own timing (an FL project keeps FL's
// per-tick law of the whole project), only units at revision 23 or later (the older ones keep their sound), and only what
// the law covers: clips on channel levels, insert levels / EQ / routes and native effect slots, and the tempo (its own
// stretches). Anything else that moves values (plugin or instrument parameters, controllers, modulators, links, lanes,
// pattern events and their triggered clips, the crossfader, master pitch, swing, VCAs, launchers, a surround Master)
// keeps the whole-mix grid. A pure function of the song, so a stem or a stand-in can carry the answer of its song.
bool unitSplitSong (const Song& song) noexcept
{
    if (song.automationChunks) // (a render song standing in for one that plays the grid: it plays it too)
        return false;
    if (! unitSplitEnabled().load (std::memory_order_relaxed) || flAutomationTicksOf (song) > 0.0 || song.masterChannels > 2
        || ! song.modulators.empty() || (song.clipGrid && ! song.clipGrid->clips.empty()) || ! perf::zoneClips (song).empty())
        return false;
    constexpr int rev = 23;
    // (an audio clip channel does not decide: its voices play their file the same samples however a block is cut — the
    // tests' cut-invariant song — and LYNX itself makes them at revision 14, the clip edges a stand-in, a frozen track
    // and its Flatten need, core/StandIns.cpp standInChannel. Some other unit at 23 must say the song is new.)
    auto newUnit = false;
    for (const auto& c : song.channels)
    {
        if (! docAtLeast (c.patcher, rev))
            return false;
        if (c.instrument == InstrumentKind::audioClip)
            continue;
        if (c.engineRev < rev)
            return false;
        newUnit = true;
    }
    for (const auto& t : song.mixer)
        for (const auto& s : t.effects)
        {
            if (! slotsAtLeast (s, rev))
                return false;
            newUnit = true;
        }
    if (! newUnit)
        return false;
    const auto slotOk = [&song] (const AutomationTarget& t) {
        return t.index >= 0 && t.index < (int) song.mixer.size() && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size()
               && splittableSlot (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot]);
    };
    const auto targetOk = [&] (const AutomationTarget& t) {
        switch (t.kind)
        {
            case AutomationTargetKind::none: case AutomationTargetKind::channelVolume: case AutomationTargetKind::channelPan:
            case AutomationTargetKind::channelAdjust: case AutomationTargetKind::mixerVolume: case AutomationTargetKind::mixerPan:
            case AutomationTargetKind::mixerStereo: case AutomationTargetKind::mixerEq: case AutomationTargetKind::mixerSend:
            case AutomationTargetKind::tempo:
                return true;
            case AutomationTargetKind::effectParam: case AutomationTargetKind::effectMix: case AutomationTargetKind::effectEnabled:
                return slotOk (t);
            case AutomationTargetKind::channelParam:
                return splittableChannelParam (song, t.index, t.param);
            default:
                return false;
        }
    };
    // (pattern events change their values only where a piece is cut anyway, so they need no grid; the automation clips
    // their steps and notes start in Pattern mode do — those keep it)
    for (const auto& p : song.patterns)
    {
        if (! p.autoNotes.empty())
            return false;
        for (const auto& lane : p.events)
            if (! lane.events.empty() && ! targetOk (lane.target))
                return false;
    }
    for (const auto& a : song.automations)
    {
        if (a.target.kind == AutomationTargetKind::none)
            continue;
        if (a.isLive() || ! a.links.empty() || ! targetOk (a.target))
            return false;
    }
    return true;
}

// The units' moving slots (RackState::unitSplit): only an automation that plays clips (its value moves with the song
// position) and holds its slot (not a follower of a group) moves; any other bound value stands still while playing.
void RackState::buildUnitSplit()
{
    const Song& song = this->song; // (round 190zu: reads only, through the const view: no copy of a shared list)
    unitSplit = false;
    splitSlots.clear();
    splitChannelBindings.clear();
    splitChannelAutos.clear();
    splitTrackAutos.clear();
    splitSlotAutos.clear();
    splitSlotBindings.clear();
    splitHosted = false;
    if (! hasAutomation || flTick > 0.0 || launchers || ! unitSplitSong (song))
        return;
    // (what unitSplitSong refused cannot be bound; these are the renderer's own lists of it, checked again)
    if (! linkSlots.empty() || ! liveAutomations.empty() || ! modRoutes.empty() || patternTriggers
        || crossfaderAutomation >= 0 || masterPitchAutomation >= 0 || swingAutomation >= 0 || masterChannels > 2 || ! bedInputs.empty()
        || std::any_of (vcaLevelAuto.begin(), vcaLevelAuto.end(), [] (int a) { return a >= 0; })
        || std::any_of (pluginParams.begin(), pluginParams.end(),
                        [&song] (const PluginParamBinding& b) {
                            return b.channel < 0 ? ! splittableSlotBinding (song, b.track, b.slot) : ! splittableChannelParam (song, b.channel, b.param);
                        }))
        return;
    // (a Playlist automation lane's value moves with the song too: its curve, or a clip of its target where one plays)
    std::vector<char> isLane ((std::size_t) maxAutomations, 0);
    for (const auto& lane : laneAutomations)
        if (lane.automation >= 0 && lane.automation < maxAutomations)
            isLane[(std::size_t) lane.automation] = 1;
    const auto moving = [this, &isLane] (int a) {
        return a >= 0 && a < (int) automationClips.size()
               && ((positional (a) && (std::size_t) a < automationFollowers.size() && automationFollowers[(std::size_t) a] == 0)
                   || isLane[(std::size_t) a] != 0);
    };
    std::vector<int> owner ((std::size_t) maxAutomations, -1);
    auto ok = true;
    // (round 190zu, an edit's snapshot cost: most candidates are unbound (-1); that test inline, the rest out of line)
    const auto ownMoving = [&] (int a, int unit, std::vector<int>& list) {
        if (! moving (a))
            return;
        if (owner[(std::size_t) a] >= 0 && owner[(std::size_t) a] != unit)
            ok = false; // (one slot read by two units: each would move it in its own task)
        owner[(std::size_t) a] = unit;
        if (std::find (list.begin(), list.end(), a) == list.end())
            list.push_back (a);
    };
    const auto own = [&ownMoving] (int a, int unit, std::vector<int>& list) {
        if (a >= 0)
            ownMoving (a, unit, list);
    };
    const auto channels = song.channels.size();
    const auto tracks = song.mixer.size();
    splitChannelAutos.assign (channels, {});
    splitChannelBindings.assign (channels, {});
    for (std::size_t k = 0; k < pluginParams.size(); ++k) // (its instrument's knobs: RackRenderer::applyPluginParam at each point)
        if (const auto& b = pluginParams[k]; b.channel >= 0 && (std::size_t) b.channel < channels && moving (b.automation))
        {
            splitChannelBindings[(std::size_t) b.channel].push_back ((int) k);
            if (song.channels[(std::size_t) b.channel].instrument == InstrumentKind::plugin)
                splitHosted = true; // (round 191a)
        }
    for (std::size_t c = 0; c < channels; ++c)
    {
        auto& list = splitChannelAutos[c];
        const auto unit = (int) c;
        for (const auto k : splitChannelBindings[c])
            own (pluginParams[(std::size_t) k].automation, unit, list);
        if (c < channelPitchAuto.size())
            own (channelPitchAuto[c], unit, list);
        if (c < channelVolumeAuto.size())
            own (channelVolumeAuto[c], unit, list);
        if (c < channelPanAuto.size())
            own (channelPanAuto[c], unit, list);
        if (c < channelAdjustAuto.size())
            for (const auto a : channelAdjustAuto[c])
                own (a, unit, list);
        if (c < channelModAuto.size())
            for (const auto a : channelModAuto[c])
                own (a, unit, list);
    }
    splitTrackAutos.assign (tracks, {});
    splitSlotAutos.assign (tracks, {});
    for (std::size_t t = 0; t < tracks; ++t)
    {
        auto& list = splitTrackAutos[t];
        const auto unit = (1 << 20) + (int) t;
        if (t < mixerVolumeAuto.size())
            own (mixerVolumeAuto[t], unit, list);
        if (t < mixerPanAuto.size())
            own (mixerPanAuto[t], unit, list);
        if (t < mixerStereoAuto.size())
            own (mixerStereoAuto[t], unit, list);
        if (t < mixerEqAuto.size())
            for (const auto a : mixerEqAuto[t])
                own (a, unit, list);
        if (t < mixerInputs.size())
            for (const auto& in : mixerInputs[t])
                own (in.automation, unit, list);
        const auto slots = song.mixer[t].effects.size();
        splitSlotAutos[t].assign (slots, {});
        // (round 190zu, an edit's snapshot cost: a track none of whose slots has a bound parameter, mix or switch has
        // nothing to own below: its slots' lists stay empty, as the scan of every parameter found)
        if (t >= slotAutoBound.size() || slotAutoBound[t] == 0)
            continue;
        for (std::size_t s = 0; s < slots; ++s)
        {
            auto& slotList = splitSlotAutos[t][s];
            const auto slotUnit = (1 << 21) + (int) (t * (std::size_t) maxEffectSlots + s);
            if (t < effectParamAuto.size() && s < effectParamAuto[t].size())
                for (const auto a : effectParamAuto[t][s])
                    own (a, slotUnit, slotList);
            if (t < effectMixAuto.size() && s < effectMixAuto[t].size())
                own (effectMixAuto[t][s], slotUnit, slotList);
            if (t < effectEnabledAuto.size() && s < effectEnabledAuto[t].size())
                own (effectEnabledAuto[t][s], slotUnit, slotList);
            if (! slotList.empty() && ! splittableSlot (song.mixer[t].effects[s]))
                ok = false;
        }
    }
    // round 191a: a hosted effect slot's moving parameters (pluginParams, not slotAutoBound's native rows): owned by the
    // slot, set at each of its grid points (runEffects); a slot routed to / from other inserts reads or feeds them at the
    // piece's offsets: the old grid for the song. (One pass over the bindings, after the tracks: an edit's snapshot cost.)
    for (std::size_t k = 0; k < pluginParams.size() && ok; ++k)
        if (const auto& b = pluginParams[k]; b.channel < 0 && moving (b.automation))
        {
            const auto t = (std::size_t) b.track, s = (std::size_t) b.slot;
            if (b.track < 0 || t >= tracks || b.slot < 0 || s >= splitSlotAutos[t].size())
            {
                ok = false;
                break;
            }
            if (splitSlotBindings.size() < tracks)
                splitSlotBindings.resize (tracks);
            if (splitSlotBindings[t].size() < splitSlotAutos[t].size())
                splitSlotBindings[t].resize (splitSlotAutos[t].size());
            splitSlotBindings[t][s].push_back ((int) k);
            own (b.automation, (1 << 21) + (int) (t * (std::size_t) maxEffectSlots + s), splitSlotAutos[t][s]);
            if (! splittableSlot (song.mixer[t].effects[s]) || (t < slotConnections.size() && s < slotConnections[t].size() && slotConnections[t][s].routed))
                ok = false;
            splitHosted = true;
        }
    if (! ok)
    {
        splitChannelBindings.clear();
        splitChannelAutos.clear();
        splitTrackAutos.clear();
        splitSlotAutos.clear();
        splitSlotBindings.clear();
        splitHosted = false;
        return;
    }
    for (int a = 0; a < maxAutomations; ++a)
        if (owner[(std::size_t) a] >= 0)
            splitSlots.push_back (a);
    unitSplit = true;
}

// Round 190zu-C (EffectSlot::sideTap / sideMono, E-routing dfa6c9): Live's sidechain tap points. An insert a slot's
// sidechain listens to at its input (Pre FX) or after its slots (Post FX) gets a tap of that point (sendTaps, slot −2 /
// −3); the slot reads it instead of the insert's output (FL's tap). No slot with a tap: nothing is made (old songs keep
// their taps and their sound).
void RackState::buildSideTaps()
{
    // (round 190zu: read through the const view: the snapshot's lists are shared with the engine's song, and a read through
    // a non-const view copied the whole mixer at every edit's snapshot, CowVector::makeOwn)
    const Song& song = this->song;
    sidePreFxTap.clear();
    sidePostFxTap.clear();
    sideMono.clear();
    const auto tracks = (int) song.mixer.size();
    for (int t = 1; t < tracks; ++t)
        for (std::size_t i = 0; i < song.mixer[(std::size_t) t].effects.size(); ++i)
        {
            const auto& slot = song.mixer[(std::size_t) t].effects[i];
            if (slot.sideMono && slot.sidechain >= 0)
            {
                if (sideMono.size() < (std::size_t) tracks)
                    sideMono.resize ((std::size_t) tracks);
                auto& list = sideMono[(std::size_t) t];
                if (list.size() <= i)
                    list.resize (i + 1);
                list[i] = std::make_shared<std::array<float, 2 * SideLine::capacity>>();
            }
            const auto source = slot.sidechain;
            if (slot.sideTap == EffectSlot::SideTap::postMixer || source <= 0 || source >= tracks || source == t)
                continue;
            if (sidePreFxTap.empty())
            {
                sidePreFxTap.assign ((std::size_t) tracks, -1);
                sidePostFxTap.assign ((std::size_t) tracks, -1);
            }
            const auto post = slot.sideTap == EffectSlot::SideTap::postFx;
            auto& tap = (post ? sidePostFxTap : sidePreFxTap)[(std::size_t) source];
            if (tap < 0 && (int) sendTaps.size() < maxSendTaps)
            {
                tap = (int) sendTaps.size();
                sendTaps.push_back ({ source, post ? -3 : -2, 0 });
            }
        }
}

float* RackState::sideMonoBuffer (int track, int slot) const noexcept
{
    if ((std::size_t) track >= sideMono.size() || (std::size_t) slot >= sideMono[(std::size_t) track].size())
        return nullptr;
    auto* b = sideMono[(std::size_t) track][(std::size_t) slot].get();
    return b != nullptr ? b->data() : nullptr; // (the slot's own buffer: only this slot's renderer writes it)
}

int RackState::sideTapOf (const EffectSlot& slot) const noexcept
{
    if (slot.sideTap == EffectSlot::SideTap::postMixer || slot.sidechain < 0 || (std::size_t) slot.sidechain >= sidePreFxTap.size())
        return -1;
    return (slot.sideTap == EffectSlot::SideTap::postFx ? sidePostFxTap : sidePreFxTap)[(std::size_t) slot.sidechain];
}

void RackRenderer::writeSideTap (const RackState& state, int t, bool postFx, bool silent, const float* l, const float* r, int n) noexcept
{
    const auto& taps = postFx ? state.sidePostFxTap : state.sidePreFxTap;
    const auto tap = (std::size_t) t < taps.size() ? taps[(std::size_t) t] : -1;
    if (tap < 0 || tap >= RackState::maxSendTaps || silent || trackZeros (t))
        return; // (not written: tapActive stays 0, the listeners hear silence)
    std::memcpy (tapBuffer (tap, 0), l, sizeof (float) * (std::size_t) n);
    std::memcpy (tapBuffer (tap, 1), r, sizeof (float) * (std::size_t) n);
    tapActive[(std::size_t) tap] = 1;
}

std::pair<const float*, const float*> monoSidechain (const float* l, const float* r, float* out, int n) noexcept
{
    if (l == nullptr || r == nullptr)
        return { l, r };
    n = std::min (n, RackState::SideLine::capacity);
    for (int i = 0; i < n; ++i)
        out[i] = 0.5f * (l[i] + r[i]);
    return { out, out };
}

std::pair<const float*, const float*> RackRenderer::sideInput (const RackState& state, int track, int index, int k, int source,
                                                              bool sounding, int n, const float* fromL, const float* fromR) noexcept
{
    const RackState::SideLine* line = nullptr;
    if ((std::size_t) track < state.sideLines.size() && (std::size_t) index < state.sideLines[(std::size_t) track].size())
        line = state.sideLines[(std::size_t) track][(std::size_t) index][(std::size_t) k].get();
    // FL's "When recording or not playing" source: no compensation now (as its routes)
    if (line != nullptr && pdcBypassNow && (std::size_t) source < state.bypassWhenIdle.size() && state.bypassWhenIdle[(std::size_t) source] != 0)
        line = nullptr;
    const auto* inL = fromL != nullptr ? fromL : trackInput (source, 0); // (round 190zu-C: a Pre FX / Post FX tap)
    const auto* inR = fromR != nullptr ? fromR : trackInput (source, 1);
    if (line == nullptr || line->delay == nullptr)
        return sounding ? std::pair { inL, inR } : std::pair<const float*, const float*> { nullptr, nullptr };
    // round 190hq (B13): the source, as late as the slot's own input. A silent source still drains what the line holds.
    auto& delay = *line->delay;
    if (! sounding && delay.silent())
        return { nullptr, nullptr };
    n = std::min (n, RackState::SideLine::capacity);
    auto* out = const_cast<float*> (line->out.data()); // (the slot's own buffer: only this slot's renderer writes it)
    auto* outR = out + RackState::SideLine::capacity;
    std::memset (out, 0, sizeof (float) * (std::size_t) n);
    std::memset (outR, 0, sizeof (float) * (std::size_t) n);
    delay.mixInto (sounding ? inL : nullptr, sounding ? inR : nullptr, 1.0f, out, outR, n);
    return { out, outR };
}

void RackRenderer::setSidechain (const RackState& state, const EffectSlot& slot, Effect& effect, int track, int index, int n) noexcept
{
    // the source was already processed in this pass (earlier layer); silent = no signal in the detector
    for (const auto second : { false, true })
    {
        const auto source = second ? slot.sidechain2 : slot.sidechain;
        if (source < 0 || source == track || source >= (int) state.song.mixer.size())
            continue;
        // round 190zu-C: a Pre FX / Post FX tap of the source (Live's), else its output (FL's); mono when asked
        const auto tap = second ? -1 : state.sideTapOf (slot);
        const auto tapped = tap >= 0 && tap < RackState::maxSendTaps;
        const auto active = tapped ? tapActive[(std::size_t) tap] != 0
                                   : (std::size_t) source < trackActive.size() && trackActive[(std::size_t) source] != 0;
        auto [left, right] = sideInput (state, track, index, second ? 1 : 0, source, active, n, tapped ? tapBuffer (tap, 0) : nullptr,
                                        tapped ? tapBuffer (tap, 1) : nullptr);
        if (! second && slot.sideMono)
            if (auto* mono = state.sideMonoBuffer (track, index))
                std::tie (left, right) = monoSidechain (left, right, mono, n);
        if (second)
            effect.setSidechain2 (left, right);
        else
            effect.setSidechain (left, right);
    }
}

void RackRenderer::connect (const RackState& state, const SlotConnections& c, Effect& effect, int track, int index, const float* l, const float* r,
                            int n) noexcept
{
    // a hosted effect's Connections (round 189j [EXEC FL 2026]): input 1 from the insert its index picks (processed
    // earlier, like a sidechain source; silent when it is), input 2 the slot's own input when no source feeds it
    auto sounding = [&] (int source) {
        return source > 0 && source != track && source < (int) state.song.mixer.size() && (std::size_t) source < trackActive.size()
               && trackActive[(std::size_t) source] != 0;
    };
    auto valid = [&] (int source) { return source > 0 && source != track && source < (int) state.song.mixer.size(); };
    if (c.mainSource == -2)
        effect.setMainInput (nullptr, nullptr);
    else if (c.mainSource > 0)
    {
        const auto [ml, mr] = valid (c.mainSource) ? sideInput (state, track, index, 2, c.mainSource, sounding (c.mainSource), n)
                                                   : std::pair<const float*, const float*> { nullptr, nullptr };
        effect.setMainInput (ml, mr);
    }
    if (c.sideSource == -1)
        effect.setSidechain (l, r);
    else if (c.sideSource == -2)
        effect.setSidechain (nullptr, nullptr);
    else // (its index, when no side input source is picked: setSidechain fed the slot's own one, if any)
    {
        const auto [sl, sr] = valid (c.sideSource) ? sideInput (state, track, index, 3, c.sideSource, sounding (c.sideSource), n)
                                                   : std::pair<const float*, const float*> { nullptr, nullptr };
        effect.setSidechain (sl, sr);
    }
}

// Round 190zq (190zj's Q1, EffectSlot::engineRev 23): FL's mixer calls an effect once per tick of the project's PPQ
// (REA_rodada190tk §1: the whole project renders in sub-blocks cut at every tick, whatever the buffer). An FL effect whose
// output depends on where its calls end — Fruity Squeeze leaves a (near-)silent call untouched (REA_rodada29 §2), so its
// filter's ring stops at the first tick after the input ends — gets its calls cut at FL's ticks inside each piece, in an
// imported FL project (Song::flAutomationPpq), while the song plays. Every other slot, and these below revision 23, are
// called as before. (FL's tick k starts at the sample nearest k ticks: the same rule as the pieces' prototype clock.)
static bool flTickCallKind (EffectKind kind) noexcept
{
    return kind == EffectKind::squeeze;
}

// Round 191a (E-determinism 242d6c, EffectSlot::engineRev 24): FL effects whose render followed LYNX's host block size
// (FL's render tests at host blocks 64 / 256 / 512 / 1024 differed), called per FL tick too from revision 24 where FL's
// /R renders of their render tests got closer at every block and none further: Transporter (block spread -41.7 ->
// -54.9 dB; vs FL -17.92 -> -18.00 dB ESR after gain at 256 / 1024) and EQUO (-56.2 -> -58.0 dB; -22.20 -> -22.21).
// Measured and left out: Fast LP / Filter (0.02 dB further from FL at 64), PanOMatic (0.01 dB at 256), Gross Beat (far
// worse: its slots follow the host's calls), Scratcher (no change). LAB: LYNX_FLTICK_KINDS=<comma list of EffectKind
// numbers> replaces the list (the A/B against FL's renders that picked it).
static bool flTickCallKind24 (EffectKind kind) noexcept
{
    static const std::vector<int> lab = [] {
        std::vector<int> v;
        if (const char* e = std::getenv ("LYNX_FLTICK_KINDS"))
            for (const char* p = e; *p != 0;)
            {
                v.push_back (std::atoi (p));
                while (*p != 0 && *p != ',')
                    ++p;
                if (*p == ',')
                    ++p;
            }
        return v;
    }();
    static const bool labSet = std::getenv ("LYNX_FLTICK_KINDS") != nullptr;
    if (labSet)
        return std::find (lab.begin(), lab.end(), (int) kind) != lab.end();
    return kind == EffectKind::flTransporter || kind == EffectKind::equo;
}
static bool flTickCalls (const EffectSlot& slot) noexcept
{
    return (slot.engineRev >= 23 && flTickCallKind (slot.kind)) || (slot.engineRev >= 24 && flTickCallKind24 (slot.kind));
}

void RackRenderer::runGoalSlot (const RackState& state, const EffectSlot& slot, Effect& effect, std::size_t key, float* l, float* r, int n,
                                const EffectParams& params, double bpm) noexcept
{
    if (slot.goal == 0 && state.flTick > 0.0 && flTickCalls (slot) && chunkPlaying && chunkTps > 0.0)
    {
        const double tick = chunkTick, tps = chunkTps;
        auto k = (std::int64_t) flTickOf (tick, tps, state.flTick) + 1; // (the next tick after the piece's first sample's)
        // round 191k-A (Song::flRenderEnd): the FL tick at the music's end of an FL project's whole-song render
        const auto endK = state.song.flRenderEnd > 0 ? std::llround ((double) state.song.flRenderEnd / state.flTick) : (std::int64_t) -1;
        for (int at = 0; at < n;)
        {
            const auto kk = k++;
            const auto cut = samplesToFlTickAt (state, tick, -1, tps, kk);
            const auto end = std::min (n, cut);
            if (end <= at)
                continue;
            effect.process (l + at, r + at, end - at, params, bpm);
            at = end;
            if (kk == endK && end == cut) // (FL's render stops the transport there: between this call and the next)
                effect.flRenderEnd();
        }
        return;
    }
    if (slot.goal == 0 || key >= goalGlideAmount.size())
    {
        effect.process (l, r, n, params, bpm);
        return;
    }
    // round 190dg: a one-knob slot whose knob moved since the last block, on the same effect: the knob glides from where
    // it was to where it is now over this block, in short steps (every parameter the knob drives follows it; the rest
    // are the slot's as they are)
    const auto from = goalGlideAmount[key];
    const bool same = goalGlideEffect[key] == &effect;
    goalGlideEffect[key] = &effect;
    if (! same || ! std::isfinite (from) || from == slot.goalAmount || ! goals::active (slot))
    {
        goalGlideAmount[key] = slot.goalAmount;
        effect.process (l, r, n, params, bpm);
        return;
    }
    // (at most the whole range in fullTurnSeconds: a jump becomes a glide over the next blocks)
    const auto most = (float) (n / (fullTurnSeconds * sampleRate));
    const auto to = std::abs (slot.goalAmount - from) <= most ? slot.goalAmount : from + std::copysign (most, slot.goalAmount - from);
    goalGlideAmount[key] = to;
    auto moving = params; // (a copy on the stack, no allocation)
    for (int at = 0; at < n; at += goalGlideStep)
    {
        const auto m = std::min (goalGlideStep, n - at);
        goals::writeParams (slot.goal, from + (to - from) * (float) (at + m) / (float) n, moving);
        effect.process (l + at, r + at, m, moving, bpm);
    }
}

bool RackRenderer::movingSlotsIn (const RackState& state, int track) const noexcept
{
    if ((std::size_t) track >= state.splitSlotAutos.size())
        return false;
    const auto& slots = state.splitSlotAutos[(std::size_t) track];
    return std::any_of (slots.begin(), slots.end(), [] (const std::vector<int>& autos) { return ! autos.empty(); });
}

void RackRenderer::runEffects (const RackState& state, int track, int n) noexcept
{
    if (subCount > 0 && movingSlotsIn (state, track)) [[unlikely]]
        runEffectsT<true> (state, track, n);
    else
        runEffectsT<false> (state, track, n);
}

template <bool Parts>
void RackRenderer::runEffectsT (const RackState& state, int track, int n) noexcept
{
    if (track >= (int) state.effects.size())
        return;

    const auto& slots = state.song.mixer[(std::size_t) track].effects;
    const auto& effects = state.effects[(std::size_t) track];

    // (round 190gp: the insert's zeros, when nothing came in, are stored only once a slot runs: trackBuffer)
    auto* l = rawTrackBuffer (track, 0);
    auto* r = rawTrackBuffer (track, 1);
    int audible = -1; // -1 = not measured yet; an effect's output is the next one's input
    // round 190za (perf): -2 = an effect ran and its output, still in l / r, is measured when something asks (the next
    // slot's smart disable, play sleep's zeros, a waiting slot's silence count): with every slot awake and playing, nothing
    // does, and the scan after every effect of every block was ~0.3 % of the automation perfbench. Nothing writes l / r
    // between an effect and those questions, so each answer is the one the scan right after the effect gave.
    const auto measured = [&] {
        if (audible == -2)
            audible = anyAbove (l, r, n, silenceLevel) ? 1 : 0;
        return audible;
    };
    const auto chunkSleeps = stoppedSleep.load (std::memory_order_relaxed) && ! chunkPlaying; // (round 190ts: stopped, the live engine)
    // round 190bu: the chain's Blend (nullptr at 100 %): the insert's input is kept before the first slot
    static_assert (chunkCapacity <= RackState::ChainBlendStage::capacity);
    auto* blend = (std::size_t) track < state.chainBlends.size() ? state.chainBlends[(std::size_t) track].get() : nullptr;
    if (blend != nullptr)
    {
        (void) trackBuffer (track, 0);
        std::memcpy (blend->dry.data(), l, sizeof (float) * (std::size_t) n);
        std::memcpy (blend->dry.data() + RackState::ChainBlendStage::capacity, r, sizeof (float) * (std::size_t) n);
    }
    const auto timing = times->enabled.load (std::memory_order_relaxed);
    auto timed = [this, timing, &n] (std::size_t key, auto&& run) { // (n: round 190zu-A's sub-range, below)
        if (! timing || key >= times->effectNs.size())
        {
            run();
            return;
        }
        const auto before = ProcessTimes::now();
        run();
        times->addCall (false, key, ProcessTimes::now() - before, audioNsOf (n)); // (round 190of: + longest call, spikes)
    };

    // round 190gp: the slots' plan (RackState::SlotPlan), made with the snapshot; worked out here only for a state that
    // has none
    const auto* plans = (std::size_t) track < state.slotPlans.size() ? &state.slotPlans[(std::size_t) track] : nullptr;
    // issue #356 (round 190te, core/LatencyTransport.h): with the LYNX extra on, each slot is told the song position of
    // its own audio: its lag in the PDC plan (automatic PDC), else the latency of the active slots before it here
    const bool shiftTransport = latencyTransport;
    const auto autoPdc = state.song.autoPdc;
    const auto* slotLags = shiftTransport && autoPdc && (std::size_t) track < state.pdc.slotInput.size() ? &state.pdc.slotInput[(std::size_t) track] : nullptr;
    int chainBefore = 0;
    // round 190y8: read once a block, not once per slot (the analyser's tapped slot, FL's global Smart disable switch;
    // the insert's buffer is stored once, by the first slot that runs: trackBuffer)
    const auto tappedKey = times->analyzer.key.load (std::memory_order_relaxed);
    const auto smartGlobal = flsettings::options().smartDisable.load (std::memory_order_relaxed);
    bool stored = false;
    const struct LateBack
    {
        bool on;
        ~LateBack()
        {
            if (on)
                setHostLatencyShift (0);
        }
    } lateBack { shiftTransport };
    // Round 190zu-A (RackState::unitSplit): a slot whose parameters, mix or switch move inside this piece runs once per
    // sub-range — up to the first grid point with the piece's values, then from each point with that point's — and `l`,
    // `r`, `n` and the slot's song position are the sub-range's while it does (its input measured again in each:
    // `audible`); any other slot runs once, as before. The loop's body below is the slot's work unchanged; a `continue`
    // in it ends that sub-range. (Parts = false, a piece without grid points in this insert's slots: the loop as it was.)
    double partTick = chunkTick;
    float* const wholeL = l;
    float* const wholeR = r;
    const int wholeN = n;
    const double wholeTick = partTick;
    const std::vector<int>* moving = nullptr;
    const auto enterPart = [&] (int part, int parts) __attribute__ ((always_inline)) {
        const auto from = part == 0 ? 0 : subAt[(std::size_t) part - 1];
        const auto to = part + 1 < parts ? subAt[(std::size_t) part] : wholeN;
        l = wholeL + from;
        r = wholeR + from;
        n = to - from;
        audible = -1;
        writeSubValues (*moving, part);
        subSongTickNow() = part == 0 ? -1.0 : subSongTick[(std::size_t) part - 1];
        partTick = part == 0 ? wholeTick : subTick[(std::size_t) part - 1];
    };
    const auto leaveParts = [&] () __attribute__ ((always_inline)) {
        if (hostBlockOffset() != 0) // (round 191a: a hosted slot's sub-ranges moved it)
            setHostBlockOffset (0);
        l = wholeL;
        r = wholeR;
        n = wholeN;
        partTick = wholeTick;
        audible = -1;
        subSongTickNow() = -1.0;
        return false;
    };
    for (std::size_t i = 0; i < effects.size() && i < slots.size(); ++i)
    for (int part = 0, parts = Parts && (moving = state.splitAutosOfSlot (track, i)) != nullptr ? subCount + 1 : 1;
         part < parts || (Parts && parts > 1 && leaveParts()); ++part)
    {
        if constexpr (Parts)
            if (parts > 1)
            {
                enterPart (part, parts);
                // round 191a: a hosted plugin's moving parameters take the point's values (as the old law's piece there
                // set them at its start), and its play head and timed changes count from the sub-range's first sample
                if (part > 0)
                    if (const auto* hosted = state.splitBindingsOfSlot (track, i); hosted != nullptr) [[unlikely]]
                    {
                        setHostBlockOffset ((int) (l - wholeL));
                        for (const auto k : *hosted)
                            applyPluginParam (state, (std::size_t) k, 0, false);
                    }
            }
        // round 190y8: the slot and its effect once (each use of effects[i] / slots[i] was a reload after every call)
        auto* const fx = effects[i].get();
        const EffectSlot& slot = slots[i];
        // (round 190y8: the plan by reference; worked out into `own` only for a state without plans)
        RackState::SlotPlan own;
        const auto& plan = plans != nullptr && i < plans->size() ? (*plans)[i] : (own = RackState::planSlot (state, track, i));
        // round 190zh (a324c5): a clip on the slot's switch (FL 0x1F00) turns it on / off as FL's setter does (fltarget::slotOn);
        // without one, the plan's value as before
        const auto active = plan.enabledAuto >= 0 && state.hasAutomation
                                ? plan.activeIfOn && fltarget::slotOn (automated (plan.enabledAuto, slot.enabled ? 1.0f : 0.0f))
                                : plan.active;
        int late = 0; // (samples: what this slot's play head goes back by)
        if (shiftTransport)
        {
            late = latencytransport::slotLate (autoPdc, slotLags != nullptr && i < slotLags->size() ? (*slotLags)[i] : 0, chainBefore);
            if (! autoPdc && active)
                chainBefore += std::max (0, fx->latencySamples());
            setHostLatencyShift (late);
        }
        // LYNX's own effects that follow the song (Gross Beat, Effector…): the same position, never below the song's start
        const auto slotTick = late > 0 ? std::max (0.0, partTick - (double) late * chunkTps) : partTick;
        // slot dry/wet (automatable)
        const auto wet = state.hasAutomation && plan.hasMixAuto ? std::clamp (automated (plan.mixAuto, plan.mix), 0.0f, 1.0f) : plan.mix;

        auto clearMeters = [this, track, i] {
            if (const auto due = (std::size_t) track * maxEffectSlots + i; due < meterDue.size())
                meterDue[due] = 0; // (round 190zh: the zeros are the block's last word for this slot)
            const auto at = ((std::size_t) track * maxEffectSlots + i) * ProcessTimes::meterOutputs;
            if (at + ProcessTimes::meterOutputs <= times->effectMeters.size())
                for (int o = 0; o < ProcessTimes::meterOutputs; ++o)
                    times->effectMeters[at + (std::size_t) o].store (0.0f, std::memory_order_relaxed);
        };

        // round 190qh (D2-MX9): a slot switched on or off while playing crossfades instead of stepping (SlotFade)
        auto* fade = (std::size_t) track * maxEffectSlots + i < slotFades.size() ? &slotFades[(std::size_t) track * maxEffectSlots + i] : nullptr;
        auto fading = false;
        if (fade != nullptr)
        {
            const auto target = active ? 1.0f : 0.0f;
            if (fade->effect != fx)
                *fade = { fx, target, target, 0 };
            if (fade->target != target)
            {
                fade->target = target;
                // (switched on from off: its first `latency` samples are not its input's yet)
                fade->hold = target > 0.0f && fade->gain <= 0.0f ? std::max (0, fx->latencySamples()) : 0;
                // round 190zk (190zh decision 1): a switch an automation clip made steps at once with the LYNX extra
                // "mixer.automatedSlotFade" off, as FL's setter does (on, the default: the crossfade above)
                if (plan.enabledAuto >= 0 && state.hasAutomation && ! automatedSlotFade().load (std::memory_order_relaxed))
                {
                    fade->gain = target;
                    fade->hold = 0;
                }
            }
            // (not the hardware insert: its dry path is inside it, see `partial`; nor a slot the Mix knob keeps silent)
            fading = (fade->gain != target || fade->hold > 0) && wet > 0.0f && slot.kind != EffectKind::hardwareInsert;
            if (! fading)
            {
                fade->gain = target;
                fade->hold = 0;
            }
        }

        if ((! active && ! fading) || wet <= 0.0f)
        {
            if (plan.liveMeters)
                clearMeters();
            deltalisten::silenceUnchanged (state, track, (int) i, l, r, n); // (round 190zs, #524: it changes nothing)
            continue;
        }

        // "Low latency while recording" (round 190aq): a latency-adding slot on a live insert's path is skipped; when
        // it comes back it starts from a reset state
        if (const auto at = (std::size_t) track * maxEffectSlots + i; at < lowLatencySkipped.size())
        {
            if (lowlatency::bypassed (state.lowLatencySlots, track, (int) i))
            {
                lowLatencySkipped[at] = 1;
                if (plan.liveMeters)
                    clearMeters();
                continue;
            }
            if (lowLatencySkipped[at] != 0)
            {
                lowLatencySkipped[at] = 0;
                fx->reset();
            }
        }

        // round 190yd (row 421): Newtone / Newtime add their sample to the input and nothing else; a block where they would
        // add nothing (stopped, no sample, its sample over) is skipped, the input passing as it is (bit-identical). Not while
        // its slave switch is automated (the block's value is worked out below), its slot fades, or a preview overrides it
        if (plan.idleBlocks && ! fading && ! (state.hasAutomation && plan.firstAutomated == 0)
            && ! (overrideParams != nullptr && track == overrideTrack && (int) i == overrideSlot))
        {
            effects[i]->setSongPosition (slotTick);
            effects[i]->setPlaying (chunkPlaying);
            if (effects[i]->idleBlock (n, slots[i].params, bpm))
            {
                if (plan.liveMeters)
                    clearMeters();
                continue;
            }
        }

        // smart disable (like FL): an effect with silent input and output is skipped (plugins
        // after 4 s; built-ins after 1 s, which is well beyond their tail)
        const auto key = (std::size_t) track * maxEffectSlots + i;
        const auto isPlugin = plan.isPlugin;
        const auto* connections = plan.routed ? &state.slotConnections[(std::size_t) track][i] : nullptr; // (round 189j: a hosted effect's routed Connections)
        const auto smartHold = (int) (sampleRate * (plan.longHold ? 4.0 : 1.0)); // (a Patcher may hold plugins)

        // (not the slots RackState::planSlot lists, made with the snapshot; round 190gp — nor anything while FL's
        // Settings › Audio › CPU › "Smart disable" is off: the global switch, round 190bx)
        const auto smartOn = key < smartDisable.size() && plan.smartEligible && smartGlobal;
        // round 190ts: stopped, LYNX's own devices sleep by the same rule (their declared tail, else 4 s of silence), unless
        // an editor is open on the slot; the count starts at the stop (stopSerial)
        const auto sleepOn = chunkSleeps && plan.stoppedSleep && ! smartOn && key < smartDisable.size()
                             && times->editorsOpen[std::min (key, times->editorsOpen.size() - 1)].load (std::memory_order_relaxed) == 0;
        // round 190wv (W4 P14): playing (or stopped with stopped sleep off), a built-in whose state has settled to exact
        // zeros sleeps: in and out every bit zero for its declared tail (at least 1,024 samples). Its next output is then
        // what running it would give, bit for bit (nativebench --wake checks each kind), so an export plays the same
        const auto playSleepOn = plan.playSleep && ! smartOn && ! sleepOn && playSleepEnabled() && key < smartDisable.size()
                                 && times->editorsOpen[std::min (key, times->editorsOpen.size() - 1)].load (std::memory_order_relaxed) == 0;
        auto zeroIn = false;
        if (playSleepOn)
        {
            auto& sd = smartDisable[key];
            if (sd.effect != effects[i].get())
                sd = { effects[i].get(), 0, 0, stopSerial };
            zeroIn = trackZeros (track) || allBitsZero (l, r, n);
            if (! zeroIn)
                sd.zeroSamples = 0;
            else if (const auto tail = effects[i]->tailSamples(); tail >= 0 && sd.zeroSamples >= std::max (tail, 1024))
            {
                playSleepSkips.fetch_add (1, std::memory_order_relaxed);
                markSlept (key); // (round 190zk)
                continue; // (its output: the zeros it has as input)
            }
        }
        if (smartOn || sleepOn)
        {
            auto& sd = smartDisable[key];

            if (sd.effect != fx)
                sd = { fx, 0, 0, stopSerial };
            if (sleepOn && sd.stop != stopSerial)
            {
                sd.stop = stopSerial;
                sd.silentSamples = 0;
            }
            const auto hold = sleepOn ? (int) (sampleRate * 4.0) : smartHold;

            if (audible == -2)
                measured();
            else if (audible < 0)
                audible = ! trackZeros (track) && anyAbove (l, r, n, silenceLevel) ? 1 : 0;

            // round 190gp: a built-in whose declared tail is shorter than the hold is taken out once it has settled
            // (round 190kr: asked only when it can decide: past the hold the slot is out whatever its tail, and an audible
            // input keeps it on. silent ≥ min (hold, t) ⇔ silent ≥ hold or silent ≥ t; the call was a cache miss on the
            // effect object of every waiting slot at every block)
            auto pastTail = [&] {
                const auto tail = (plan.tailHold || sleepOn) && declaredTails() ? fx->tailSamples() : -1;
                return tail >= 0 && sd.silentSamples >= std::max (tail, 1);
            };
            if (audible == 1)
                sd.silentSamples = 0;
            // (at least one silent block runs: its output is measured, and one the effect makes audible keeps it on)
            else if (sd.silentSamples >= hold || pastTail())
            {
                if (plan.liveMeters)
                    clearMeters();
                markSlept (key); // (round 190zk)
                continue;
            }
            else
                sd.silentSamples += n;
        }

        if (! stored) // (round 190gp: this slot runs: the insert's zeros are stored, if it has only those)
        {
            (void) trackBuffer (track, 0);
            stored = true;
        }

        // the editor's spectrum analyser listens to this slot: its input
        const auto tapped = tappedKey == (int) key;
        if (tapped)
        {
            auto& tap = times->analyzer;
            const auto w = tap.written.load (std::memory_order_relaxed);
            for (int k = 0; k < n; ++k)
                tap.pre[(std::size_t) ((w + (std::uint32_t) k) & (ProcessTimes::AnalyzerTap::size - 1))].store (0.5f * (l[k] + r[k]), std::memory_order_relaxed);
            // round 166f: and its sidechain (Facet EQ draws its comparative target)
            const auto source = slot.sidechain;
            const bool side = source >= 0 && source != track && source < (int) state.song.mixer.size();
            const bool sounding = side && (std::size_t) source < trackActive.size() && trackActive[(std::size_t) source] != 0;
            const auto* sl = sounding ? trackInput (source, 0) : nullptr;
            const auto* sr = sounding ? trackInput (source, 1) : nullptr;
            for (int k = 0; k < n; ++k)
                tap.side[(std::size_t) ((w + (std::uint32_t) k) & (ProcessTimes::AnalyzerTap::size - 1))].store (sl != nullptr ? 0.5f * (sl[k] + sr[k]) : 0.0f, std::memory_order_relaxed);
            tap.sideOn.store (side, std::memory_order_relaxed);
        }

        // round 190zs (#524): a slot listened to as its delta keeps its input (core/DeltaListen.h)
        auto* const delta = deltalisten::stageFor (state, track, (int) i);
        if (delta != nullptr)
            deltalisten::keepInput (*delta, l, r, n);

        // dry/wet: keep the dry signal to mix later
        // (not the hardware insert: its dry path is delayed by its round trip inside it, so the slot's mix scales its own
        // dry/wet instead — round 164d)
        const auto partial = (wet < 0.999f || fading) && slot.kind != EffectKind::hardwareInsert;

        if (partial)
        {
            std::memcpy (trackScratch (track, 0), l, sizeof (float) * (std::size_t) n);
            std::memcpy (trackScratch (track, 1), r, sizeof (float) * (std::size_t) n);
        }

        const UnitTimer timer (profiling.load (std::memory_order_relaxed), units->effectNs[std::min (key, units->effectNs.size() - 1)],
                               &units->effectMaxNs[std::min (key, units->effectNs.size() - 1)], (countsAudio ? &units->blockSlowest : nullptr),
                               dropouts::effectUnit (std::min (key, units->effectNs.size() - 1)));

        // the hardware insert (round 164d): this piece's device input and output buses (none during an export)
        if (slot.kind == EffectKind::hardwareInsert || slot.kind == EffectKind::patcher) // (a Patcher hands them to its nodes, round 165c)
            fx->setHardwareIo (liveInput, hwOut != nullptr && hwOut->active.load (std::memory_order_relaxed) ? hwOut : nullptr, liveInputOffset);
        if (slot.kind == EffectKind::patcher) // (round 190ts: stopped, its graph may sleep — not while an editor is open on it)
            fx->setStoppedSleep (sleepNow() && times->editorsOpen[std::min (key, times->editorsOpen.size() - 1)].load (std::memory_order_relaxed) == 0);

        // Fruity Send / Patcher / Transmitter / Transporter: what it sends goes to its own buffer, pulled by the destination insert
        // (processed later)
        if (plan.sends)
        {
            for (int o = 0; o < maxSlotSends; ++o)
            {
                const auto key = i * (std::size_t) maxSlotSends + (std::size_t) o;
                const auto tap = (std::size_t) track < state.slotTap.size() && key < state.slotTap[(std::size_t) track].size()
                                     ? state.slotTap[(std::size_t) track][key]
                                     : -1;
                if (tap >= 0 && tap < RackState::maxSendTaps)
                {
                    std::memset (tapBuffer (tap, 0), 0, sizeof (float) * (std::size_t) n);
                    std::memset (tapBuffer (tap, 1), 0, sizeof (float) * (std::size_t) n);
                    fx->setExtraOutput (o, tapBuffer (tap, 0), tapBuffer (tap, 1));
                    tapActive[(std::size_t) tap] = 1;
                }
                else
                    fx->setExtraOutput (o, nullptr, nullptr);
            }
        }

        // round 190gp: whether an editor shows the slot's live meters (Apex Limiter's loudness meter runs only then)
        if (plan.liveMeters && key < times->metersWanted.size())
            fx->setMetersShown (times->metersWanted[key].load (std::memory_order_relaxed) > 0);

        // round 170c: the slot's input peak for an editor's level meter (only while an editor asks)
        const bool levels = key < times->levelWanted.size() && times->levelWanted[key].load (std::memory_order_relaxed) > 0;
        if (levels)
        {
            auto& in = times->slotLevels[key * 2];
            const auto pl = peakOf (l, n), pr = peakOf (r, n);
            in.store (std::max (in.load (std::memory_order_relaxed), std::max (pl, pr)), std::memory_order_relaxed);
            auto& il = times->slotInputSides[key * 2];
            auto& ir = times->slotInputSides[key * 2 + 1];
            il.store (std::max (il.load (std::memory_order_relaxed), pl), std::memory_order_relaxed);
            ir.store (std::max (ir.load (std::memory_order_relaxed), pr), std::memory_order_relaxed);
        }

        if (slot.kind == EffectKind::hardwareInsert && wet < 0.999f)
        {
            auto params = slot.params; // copy without allocation
            if (state.hasAutomation)
            {
                const auto& autos = state.effectParamAuto[(std::size_t) track][i];
                const auto used = std::min (params.size(), effectInfo (slot.kind).params.size());
                for (std::size_t p = 0; p < used; ++p)
                    params[p] = automated (autos[p], params[p]);
            }
            params[(std::size_t) hwinsert::dryWet] *= wet;
            timed (key, [&] { fx->process (l, r, n, params, bpm); });
        }
        else if (state.hasAutomation && ! isPlugin)
        {
            // round 190ge: only the automated parameters are worked out, into a copy only when there is one. Most slots of
            // a song with automation have none, and the copy (768 bytes) and a lookup per parameter, at every block,
            // were most of this function's own time in a big project (an unautomated parameter keeps its value either way)
            // (round 190gp: the first automated one comes from the slot's plan)
            const auto& autos = state.effectParamAuto[(std::size_t) track][i];
            const auto used = (std::size_t) plan.used;
            const auto firstAutomated = (std::size_t) plan.firstAutomated;
            EffectParams automatedParams; // (filled only when used)
            if (firstAutomated < used)
            {
                automatedParams = slot.params;
                // (round 190zh: up to the last automated one, from the plan; the parameters after it keep their values)
                for (std::size_t p = firstAutomated, end = std::min (used, (std::size_t) plan.endAutomated); p < end; ++p)
                    if (autos[p] >= 0)
                        automatedParams[p] = compensatedAutomation (state, autos[p], track, (int) i, automated (autos[p], automatedParams[p]));
            }
            const auto& params = firstAutomated < used ? automatedParams : slot.params;

            fx->setSongPosition (slotTick);
            fx->setPlaying (chunkPlaying);
            fx->setHeldNotes (heldNotes.data(), maxChannels);
            if (slot.sidechain >= 0 || slot.sidechain2 >= 0) // (round 190y8: no call for a slot without one)
                setSidechain (state, slot, *fx, track, (int) i, n);
            if (connections != nullptr)
                connect (state, *connections, *fx, track, (int) i, l, r, n);
            timed (key, [&] { // (round 191a: the plain call inline — runGoalSlot's own first test, without the call per slot)
                if (slot.goal == 0 && ! (state.flTick > 0.0 && flTickCalls (slot)))
                    fx->process (l, r, n, params, bpm);
                else
                    runGoalSlot (state, slot, *fx, key, l, r, n, params, bpm);
            });
        }
        else
        {
            fx->setSongPosition (slotTick);
            fx->setPlaying (chunkPlaying);
            fx->setHeldNotes (heldNotes.data(), maxChannels);
            if (slot.sidechain >= 0 || slot.sidechain2 >= 0) // (round 190y8: no call for a slot without one)
                setSidechain (state, slot, *fx, track, (int) i, n);
            if (connections != nullptr)
                connect (state, *connections, *fx, track, (int) i, l, r, n);
            const auto& shown = overrideParams != nullptr && track == overrideTrack && (int) i == overrideSlot ? *overrideParams : slot.params;
            timed (key, [&] { // (round 191a: the plain call inline — runGoalSlot's own first test, without the call per slot)
                if (slot.goal == 0 && ! (state.flTick > 0.0 && flTickCalls (slot)))
                    fx->process (l, r, n, shown, bpm);
                else
                    runGoalSlot (state, slot, *fx, key, l, r, n, shown, bpm);
            });
        }

        // an effect that output NaN / inf (an unstable setting): this block of it is muted and its state reset, so the
        // broken values never reach the rest of the mix (they would stay in every filter and feedback path after it)
        if (! finiteBlock (l, r, n))
        {
            std::memset (l, 0, sizeof (float) * (std::size_t) n);
            std::memset (r, 0, sizeof (float) * (std::size_t) n);
            fx->reset();
            nonFiniteBlocks.fetch_add (1, std::memory_order_relaxed);
        }

        if (partial && fading) // round 190qh: the switch's crossfade, a step of 1 / switchFade per sample
        {
            const auto* dl = trackScratch (track, 0);
            const auto* dr = trackScratch (track, 1);
            const auto target = active ? 1.0f : 0.0f;
            const auto step = 1.0f / (float) std::max (1, switchFade);
            auto g = fade->gain;
            auto hold = fade->hold;
            for (int k = 0; k < n; ++k)
            {
                if (hold > 0)
                    --hold;
                else
                    g = target > g ? std::min (target, g + step) : std::max (target, g - step);
                const auto w = wet * g;
                l[k] = dl[k] + (l[k] - dl[k]) * w;
                r[k] = dr[k] + (r[k] - dr[k]) * w;
            }
            fade->gain = g;
            fade->hold = hold;
        }
        else if (partial)
        {
            const auto* dl = trackScratch (track, 0);
            const auto* dr = trackScratch (track, 1);

            for (int k = 0; k < n; ++k)
            {
                l[k] = dl[k] + (l[k] - dl[k]) * wet;
                r[k] = dr[k] + (r[k] - dr[k]) * wet;
            }
        }

        if (delta != nullptr) // round 190zs (#524): only what the slot changed
            deltalisten::subtractInput (*delta, l, r, n);

        if (levels) // round 170c: and its output peak
        {
            auto& out = times->slotLevels[key * 2 + 1];
            const auto pl = peakOf (l, n), pr = peakOf (r, n);
            out.store (std::max (out.load (std::memory_order_relaxed), std::max (pl, pr)), std::memory_order_relaxed);
            auto& ol = times->slotOutputSides[key * 2];
            auto& orr = times->slotOutputSides[key * 2 + 1];
            ol.store (std::max (ol.load (std::memory_order_relaxed), pl), std::memory_order_relaxed);
            orr.store (std::max (orr.load (std::memory_order_relaxed), pr), std::memory_order_relaxed);
        }

        // ... and its output
        if (tapped)
        {
            auto& tap = times->analyzer;
            const auto w = tap.written.load (std::memory_order_relaxed);
            for (int k = 0; k < n; ++k)
                tap.post[(std::size_t) ((w + (std::uint32_t) k) & (ProcessTimes::AnalyzerTap::size - 1))].store (0.5f * (l[k] + r[k]), std::memory_order_relaxed);
            tap.sampleRate.store (sampleRate, std::memory_order_relaxed);
            tap.written.store (w + (std::uint32_t) n, std::memory_order_release);
        }

        // live meters for the editor (the mixing suite's gain reduction, LYNX Tune's pitch, Facet EQ's dynamic gains)
        // round 190zh (perf item 4): inside process() they are published once, when the block ends (publishEffectMeters):
        // what a reader sees after a block is the same, without 14 calls per slot for every piece of it
        if (plan.liveMeters && key < (std::size_t) maxMixerTracks * maxEffectSlots)
        {
            if (deferMeters)
            {
                meterDue[key] = 1;
                trackMeterDue[(std::size_t) track] = 1;
            }
            else
            {
                meterDue[key] = 0; // (stored now: an earlier piece's mark is spent)
                for (int o = 0; o < ProcessTimes::meterOutputs; ++o)
                    times->effectMeters[key * ProcessTimes::meterOutputs + (std::size_t) o].store (fx->controlOutput (o), std::memory_order_relaxed);
            }
        }

        // the effect changed the signal: measure again (it is the next slot's input)
        audible = -2; // (round 190za: measured when asked, above)
        if (playSleepOn) // (round 190wv: zeros in and out count towards play sleep; any other bit starts again)
        {
            auto& sd = smartDisable[key];
            sd.zeroSamples = zeroIn && measured() == 0 && allBitsZero (l, r, n) ? sd.zeroSamples + n : 0;
        }

        // tail (reverb, delay): keep processing (round 190za: a count already at 0 stays so without the scan)
        if (key < smartDisable.size() && smartDisable[key].silentSamples != 0 && measured() == 1)
            smartDisable[key].silentSamples = 0;
    }

    // round 190bu: the chain's Blend: the kept input, as late as the chain, mixed with the chain's output
    if (blend != nullptr)
    {
        auto* dl = blend->dry.data();
        auto* dr = blend->dry.data() + RackState::ChainBlendStage::capacity;
        if (blend->delay != nullptr)
            blend->delay->process (dl, dr, n);
        const auto wet = std::clamp (state.song.mixer[(std::size_t) track].chainBlend, 0.0f, 1.0f);
        const auto from = blend->lastWet.load (std::memory_order_relaxed);
        // round 190dg: a moved Blend ramps (a step of a dry / wet mix clicks), at most the whole range in
        // fullTurnSeconds, and only once a new stage's dry path is filled
        auto to = from;
        if (blend->warmup > 0)
            blend->warmup -= n;
        else
            to = from + std::clamp (wet - from, -(float) (n / (fullTurnSeconds * sampleRate)), (float) (n / (fullTurnSeconds * sampleRate)));
        if (from == to || n <= 0)
            for (int k = 0; k < n; ++k)
            {
                l[k] = dl[k] + (l[k] - dl[k]) * to;
                r[k] = dr[k] + (r[k] - dr[k]) * to;
            }
        else
        {
            const auto step = (to - from) / (float) n;
            for (int k = 0; k < n; ++k)
            {
                const auto w = from + step * (float) (k + 1);
                l[k] = dl[k] + (l[k] - dl[k]) * w;
                r[k] = dr[k] + (r[k] - dr[k]) * w;
            }
            blend->lastWet.store (std::abs (to - wet) < 1.0e-6f ? wet : to, std::memory_order_relaxed);
        }
    }
}

std::uint64_t RackRenderer::nonFiniteEffectBlocks() noexcept
{
    return nonFiniteBlocks.load (std::memory_order_relaxed);
}

std::uint64_t RackRenderer::nonFiniteInstrumentBlocks() noexcept
{
    return nonFiniteInstrumentBlocksCount.load (std::memory_order_relaxed);
}

namespace
{
// round 190wv: the tempo clips of a snapshot (RackState::tempoClipIndex) as tempomap::tempoAtIn reads a playlist
struct TempoClipsView
{
    const std::vector<Clip>* playlist;
    const std::vector<int>* index;
    struct It
    {
        const std::vector<Clip>* playlist;
        const int* p;
        const Clip& operator*() const noexcept { return (*playlist)[(std::size_t) *p]; }
        It& operator++() noexcept { ++p; return *this; }
        bool operator!= (const It& o) const noexcept { return p != o.p; }
    };
    It begin() const noexcept { return { playlist, index->data() }; }
    It end() const noexcept { return { playlist, index->data() + index->size() }; }
};
} // namespace

// Round 190wv (W4 E-tempoMap; Song::tempoRev 1): FL holds a moving tempo over each tick of the project's PPQ, at the
// tempo of the tick's start, whatever the audio block (W4: FL's render of a 90 → 180 BPM ramp matches that law within
// 0.49 samples; a tempo held per 512-sample block landed up to 98 samples later after 32 beats). The block is cut into
// stretches of one tempo: FL tick j (the FL timing's PPQ, RackState::flTick; LYNX's own projects FL's default 96) plays
// at tempoAt (j × T); a tick ending inside a sample hands over there, the next tick starting at its exact position. Runs
// of ticks of one tempo are one stretch. Audio thread, allocation-free.
void RackRenderer::planTempoSegments (const RackState& state, double startTick, int numSamples) noexcept
{
    const auto T = state.flTick > 0.0 ? state.flTick : (double) ppq / 96.0;
    const auto songMode = state.song.mode == PlayMode::song;
    const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
    const auto pass = songMode ? 0.0 : playedPatternLength (state.song);
    const TempoClipsView clips { &state.song.playlist.vec(), &state.tempoClipIndex };
    const auto tempoAtTick = [&] (double t) {
        const auto x = songMode ? linearSongTick (playFlags.linear, t, length) : std::max (0.0, t);
        return (songMode && ! state.tempoClipIndex.empty() ? tempomap::tempoAtIn (state.song, clips, x) : tempomap::tempoAt (state.song, x, pass)) * playSpeed;
    };
    auto j = std::floor (startTick / T + 1.0e-9); // (the FL tick the block starts in)
    const auto firstBpm = std::max (1.0, tempoAtTick (j * T));
    tempoSeg[0] = { 0, startTick, firstBpm, ticksPerSample (firstBpm, sampleRate) };
    tempoSegs = 1;
    for (;;)
    {
        const auto& g = tempoSeg[(std::size_t) tempoSegs - 1];
        // tick j ends at sample `exact` (a fraction: FL's time runs on between samples); the first sample at or past it
        // plays in tick j + 1, already (next − exact) samples into it
        const auto end = (j + 1.0) * T;
        const auto exact = (double) g.offset + (end - g.tick) / g.tps;
        const auto next = std::max (g.offset + 1, (int) std::ceil (exact - 1.0e-9));
        if (next >= numSamples)
            break;
        j += 1.0;
        const auto nextBpm = std::max (1.0, tempoAtTick (j * T));
        if (nextBpm == g.bpm)
            continue; // (the same tempo: the stretch goes on, its positions as they were)
        if (tempoSegs == maxTempoSegs) // (very short ticks: the last stretch's tempo to the block's end)
            break;
        const auto nextTps = ticksPerSample (nextBpm, sampleRate);
        tempoSeg[(std::size_t) tempoSegs++] = { next, end + ((double) next - exact) * nextTps, nextBpm, nextTps };
    }
    const auto& last = tempoSeg[(std::size_t) tempoSegs - 1];
    tempoEndTick = last.tick + (double) (numSamples - last.offset) * last.tps;
}

void RackRenderer::process (const RackState* state,
                            bool playing,
                            double startTick,
                            int numSamples,
                            float* left,
                            float* right,
                            LiveEventQueue* live,
                            MeterBank* meters,
                            LiveEventQueue* moreLive) noexcept
{
    const ScopedFlushDenormals noDenormals;
    const ScopedHostTimeline timelineScope (ownTimeline); // (round 190gq: a renderer ahead of the song has its own play head)
    const UnitTimer timer (countsAudio && profiling.load (std::memory_order_relaxed), units->processNs);
    times->processCalls.store (++processCount, std::memory_order_relaxed); // (round 190zk: the slots' sleep marks)
    if (! playFlagsGiven) // (round 192a: once, before anything uses them)
        playFlags = liveInput != nullptr ? liveInput->playFlags() : LiveInput::PlayFlags {};
    if (countsAudio && profiling.load (std::memory_order_relaxed))
        units->processedSamples.fetch_add ((std::uint64_t) std::max (0, numSamples), std::memory_order_relaxed);
    std::memset (left, 0, sizeof (float) * (std::size_t) numSamples);
    std::memset (right, 0, sizeof (float) * (std::size_t) numSamples);
    events.clear();
    splitChunk = 0;
    if (splitBlock != nullptr && split != nullptr && split->exports)
        splitBlock->chunks = 0;

    if (state == nullptr || blockCapacity == 0)
        return;
    if (! buffersFor (*state))
    {
        // (round 191o: this state was taken but not played: the one played before may be freed from here on, and prepare()
        // reads lastState. Never with reserveFor, which the engine and the plugins call before they publish)
        if (state != lastState)
            forgetState();
        return;
    }

    const auto timing = times->enabled.load (std::memory_order_relaxed);
    const auto wallStart = timing ? ProcessTimes::now() : 0;

    // A snapshot built before the device opened may have another rate. The instruments'
    // prepare() does not allocate, so it can run here.
    if (state != lastState && state->sampleRate != sampleRate)
    {
        for (std::size_t c = 0; c < state->instruments.size(); ++c)
            if (! foreignChannel ((int) c))
                state->instruments[c]->prepareInPlace (sampleRate);

        for (std::size_t t = 0; t < state->effects.size(); ++t)
            if (! foreignTrack ((int) t))
                for (auto& effect : state->effects[t])
                    effect->prepareInPlace (sampleRate);
    }
    // round 190wv (W4 P7): an export's render mode, switched on after this snapshot was built (armRenderModeSwitch; the
    // render's own thread, before its first block: prepare() may allocate there)
    else if (state != lastState && state->builtOffline != offlineRendering() && renderModeSwitch.load (std::memory_order_relaxed))
    {
        // (the engines whose render mode W4 measured closer to FL's /R render: Sytrus −39 → −87 dB, Ogun +1.5 → −79,
        // Granulizer −31.5 → −83; Autogun is Ogun's engine. Wave Traveller's and Slicex's render modes are not closer to
        // FL yet (−31.2 → −26.5, −80.4 → −75.3 dB): they keep playing as heard, and nothing else is re-prepared here)
        for (std::size_t c = 0; c < state->instruments.size() && c < state->song.channels.size(); ++c)
        {
            const auto& def = state->song.channels[c];
            const auto kind = def.instrument;
            if (! foreignChannel ((int) c) && def.engineRev >= renderSwitchRev && state->instruments[c] != nullptr
                && (kind == InstrumentKind::sytrus || kind == InstrumentKind::ogun || kind == InstrumentKind::autogun
                    || kind == InstrumentKind::granulizer))
                state->instruments[c]->prepare (sampleRate);
        }
    }

    // round 192a: another project was opened: nothing the renderer keeps of the last one's channels, inserts, slots and
    // automations goes on (its insert EQs' filters, level glides, held notes, automated values)
    const auto anotherProject = state != lastState && lastState != nullptr && state->project != lastProject;
    if (anotherProject)
        for (auto& slot : automationValues.v)
            slot.fill (std::numeric_limits<float>::quiet_NaN());
    // channels inserted, removed or moved (round 168s): their held keys and voice order go with them
    if (state != lastState && lastState != nullptr && (anotherProject || (state->builtFrom == lastSerial && state->channelsMoved))
        && voiceOrderScratch.size() == (std::size_t) maxChannels && heldScratch.size() == (std::size_t) maxChannels)
    {
        for (std::size_t c = 0; c < (std::size_t) maxChannels; ++c)
        {
            voiceOrderScratch[c] = voiceOrders[c];
            heldScratch[c] = heldNotes[c];
            if (c < polyLayers.size() && c < polyScratch.size())
                polyScratch[c] = polyLayers[c];
        }
        for (std::size_t c = 0; c < (std::size_t) maxChannels; ++c)
        {
            const auto from = ! anotherProject && c < state->channelFrom.size() ? state->channelFrom[c] : -1;
            voiceOrders[c] = from >= 0 && from < maxChannels ? voiceOrderScratch[(std::size_t) from] : VoiceOrder {};
            heldNotes[c] = from >= 0 && from < maxChannels ? heldScratch[(std::size_t) from] : NoteMask {};
            if (c < polyLayers.size() && c < polyScratch.size()) // (round 168l's mono / porta layers move too)
                polyLayers[c] = from >= 0 && (std::size_t) from < polyScratch.size() ? polyScratch[(std::size_t) from] : channelpoly::Layer {};
        }
        if (anotherProject)
            scheduledNotes->clear();
        else
            scheduledNotes->moveChannels (state->channelFrom); // (round 169d)
        moveChannelState (*state, anotherProject); // (round 190zq: the rest of each channel's state; before: a slide in progress stopped)
    }
    // round 190zk (audit M-pdcReplan 31f7b4, issue #427): inserts or slots put in, removed or moved: their state goes with them
    if (anotherProject || (state != lastState && lastState != nullptr && state->builtFrom == lastSerial && state->tracksMoved))
        moveTracks (*state, anotherProject);
    // issue #493 (round 190xm, core/ClipFollow.h): the Playlist's audio clips were cut, trimmed, deleted or moved in the
    // list: the voices of this renderer's channels take their clips' keys now (a gone clip's voice ends here)
    if (state != lastState && lastState != nullptr && state->clipStep != nullptr && clipfollow::enabled().load (std::memory_order_relaxed))
    {
        // (the steps since the snapshot this renderer played last, oldest first; none when it is not among them)
        std::array<const clipfollow::Step*, clipfollow::Step::maxDepth> path {};
        int steps = 0;
        for (const auto* s = state->clipStep.get(); s != nullptr && steps < (int) path.size(); s = s->before.get())
        {
            path[(std::size_t) steps++] = s;
            if (s->from == lastSerial)
                break;
        }
        auto moved = false;
        if (steps > 0 && path[(std::size_t) steps - 1]->from == lastSerial)
            for (int k = steps - 1; k >= 0; --k)
                if (const auto& m = path[(std::size_t) k]->match; m.moved)
                {
                    const auto clips = (int) m.to.size();
                    for (std::size_t c = 0; c < state->instruments.size(); ++c)
                        if (! foreignChannel ((int) c) && state->instruments[c] != nullptr)
                            state->instruments[c]->moveClipKeys (m.to.data(), clips);
                    moved = true;
                }
        followClips = moved && playing && wasPlaying;
        if (followClips)
        {
            // round 190yj (190xx's item 4 for the rollup): a clip cut short behind the play head whose right piece continues it with
            // no seam (clipops::seamlessContinuation, FL's Slice) hands its sounding voice to that piece: the mute follow and
            // followClipsAt then find the piece sounding (no restart) and the left piece's "off" finds no voice: it plays on as in FL
            const auto& playlist = state->song.playlist.vec();
            for (std::size_t i = 0; i < playlist.size(); ++i)
            {
                const auto& clip = playlist[i];
                if (clip.kind != ClipKind::audio || (double) clip.end() > startTick || clip.channel < 0
                    || (std::size_t) clip.channel >= state->instruments.size() || state->instruments[(std::size_t) clip.channel] == nullptr
                    || foreignChannel (clip.channel))
                    continue;
                auto& instrument = *state->instruments[(std::size_t) clip.channel];
                if (instrument.clipKeySounding (audioClipKey (i)) != 1)
                    continue;
                if (const auto j = clipops::seamlessContinuation (playlist, i); j >= 0 && (double) playlist[(std::size_t) j].start <= startTick
                    && startTick < (double) playlist[(std::size_t) j].end() && instrument.clipKeySounding (audioClipKey ((std::size_t) j)) == 0)
                    instrument.handOverClipKey (audioClipKey (i), audioClipKey ((std::size_t) j));
            }
        }
    }
    const auto newSnapshot = state != lastState; // (round 190un)
    lastState = state; // so prepare() knows which instruments to reconfigure
    lastChannelCount = state->song.channels.size();
    lastSerial = state->serial;
    lastProject = state->project;

    // Stopping, or jumping to another position (seek/rewind), releases held notes:
    // their "off" events will no longer happen.
    const auto jumped = playing && wasPlaying && std::abs (startTick - expectedTick) > 1.0;

    if ((wasPlaying && ! playing) || (playing && ! wasPlaying))
    {
        // the arpeggiators / echoes ran on the live clock while stopped (round 149): they restart on the song's
        liveRoutedCount = 0;
        resetNoteTools (*state);
    }

    // a start, a stop or a jump: every note was released (or none sounds yet)
    if (playing != wasPlaying || jumped)
        scheduledNotes->clear();

    if ((wasPlaying && ! playing) || jumped)
    {
        for (std::size_t c = 0; c < state->instruments.size(); ++c)
            if (! foreignChannel ((int) c))
            {
                if (jumped)
                    state->instruments[c]->allNotesOff();
                else
                    state->instruments[c]->transportStopped(); // (a hosted plugin: FL's "Send All Notes Off when playback stops")
            }
        heldNotes.fill ({});
        clearPolyLayers();
        resetNoteTools (*state);
    }

    // round 191k-7: the Velocity slots' Random streams start again with playback (a render plays the same notes each time)
    if (playing && ! wasPlaying && state->hasVelocityFx)
        for (std::size_t c = 0; c < velocityRng.size(); ++c)
            velocityRng[c] = velfx::seedFor (state->song.chanceSeed, (int) c);

    // FL resets its generators when playback starts: a MIDI Out sends its bank, patch and controls again
    // (REA_rodada167i §1.4)
    if (playing && ! wasPlaying)
        for (std::size_t c = 0; c < state->song.channels.size() && c < state->instruments.size(); ++c)
            if (state->song.channels[c].instrument == InstrumentKind::midiOut && state->instruments[c] != nullptr && ! foreignChannel ((int) c))
                state->instruments[c]->transportStarted();

    // started playing or jumped: audio clips in progress must start mid-way
    resumeAudio = playing && (! wasPlaying || jumped);
    // round 190un (issue #381): a channel built anew from its new stretch while its clips play: they start again here (a
    // start or a jump resumes every clip already)
    if (newSnapshot && ! state->restretched.empty())
        resumeRestretched = playing && wasPlaying && ! jumped;
    // issue #446 (round 190wc): a Playlist track muted, un-muted or soloed (or a clip muted) while the song plays is heard at
    // once: the audio clips in progress stop or go on from here (the notes the scheduler plays already follow; a start or a
    // jump resumes every clip anyway). Until 0.1.34 a muted clip played on to its end, an un-muted one waited for its next start.
    if (state->playlistMutes != playedMutes)
    {
        followMutes = followMutes || (playing && wasPlaying && ! jumped);
        playedMutes = state->playlistMutes;
    }
    // FL's "Play truncated notes on transport": at the start of playback, and after the user moves the position while
    // playing (FL's set-position FUN_011e7a10 → FUN_011e78a0 → FUN_011e7470 with its catch-up flag set, round 167k),
    // the notes already sounding there play. The loop's wrap is not a set-position and chases nothing.
    const auto userJump = jumped && userJumpSerial != seenUserJumpSerial;
    seenUserJumpSerial = userJumpSerial;
    chaseNotes = playing && (! wasPlaying || userJump) && playTruncatedOnTransport;
    // FL's "Reset plugins on transport" (FUN_011e7a10 → FUN_011c8a40 mode 2 → FUN_012b5210, every registered plugin's
    // reset, generators included): the effects' tails and buffers are cleared and the plugin generators stop when
    // playback starts or jumps (round 167k: instruments too, hosted plugins with their wrapper's reset option)
    if (resetPluginsOnTransport && playing && (! wasPlaying || jumped))
    {
        for (std::size_t t = 0; t < state->effects.size(); ++t)
            if (! foreignTrack ((int) t))
                for (auto& effect : state->effects[t])
                    if (effect != nullptr)
                        effect->transportReset();
        for (std::size_t c = 0; c < state->instruments.size(); ++c)
            if (state->instruments[c] != nullptr && ! foreignChannel ((int) c))
                state->instruments[c]->transportReset();
    }
    wasPlaying = playing;
    // tempo automation: the tempo holds for the whole block (evaluated at its start)
    ownBpm = state->song.bpm;

    // and FL's pattern Tempo events (issue #86, core/TempoMap.h): in song mode with the tempo clips, in pattern mode the
    // current pattern's. A tempo the user is dragging over its automation holds (as before).
    // (round 190gl: evaluated under an override too: the Link session proposes the song's own tempo to its peers)
    // (round 190hq: a launched scene's tempo holds the tempo map, as Live's scene tempo overrides its tempo automation)
    const auto mapInCharge = state->tempoMap && ! state->song.sceneTempoHold && ! (state->tempoAutomation >= 0 && isSlotOverridden (state->tempoAutomation));
    if (mapInCharge)
    {
        const auto songMode = state->song.mode == PlayMode::song;
        const auto length = (double) std::max<std::int64_t> (1, state->schedule.songLength);
        // round 190xz (audit P8): over the snapshot's tempo clips only (tempomap::tempoAtIn over tempomap::tempoClips is
        // tempoAt); tempoAt read every playlist clip at every block: ~10,000 instructions a block in Thief (1,495 clips)
        const auto at = songMode ? linearSongTick (playFlags.linear, startTick, length) : std::max (0.0, startTick);
        ownBpm = songMode ? tempomap::tempoAtIn (state->song, TempoClipsView { &state->song.playlist.vec(), &state->tempoClipIndex }, at)
                          : tempomap::tempoAt (state->song, at, playedPatternLength (state->song));
    }
    bpm = (tempoOverride > 0.0 ? tempoOverride : ownBpm) * playSpeed; // (round 190mp: FL's Half speed)
    // round 190wv (W4 E-tempoMap): from Song::tempoRev 1 the moving tempo holds over each FL tick, not over the block
    // (planTempoSegments); the stretches of the block then each play at their own tempo below
    tempoSegs = 0;
    if (mapInCharge && playing && tempoOverride <= 0.0 && state->song.tempoRev >= 1 && numSamples > 0)
        planTempoSegments (*state, startTick, numSamples);
    if (tempoSegs > 0)
        bpm = tempoSeg[0].bpm;
    std::optional<ScopedTickFrame> tickFrame; // (the block's pieces start between samples of tick / tps's grid)
    if (tempoSegs > 0) [[unlikely]]
        tickFrame.emplace (true);
    // issue #187 (round 190ik): warped samples follow the playing tempo (automation, Tempo events, a dragged or Link
    // tempo); at the song's own fixed tempo the ratio is exactly 1 and nothing changes
    const auto followTempo = [&] {
    if (tempofollow::enabled())
    {
        const auto moves = state->tempoMap || tempoOverride > 0.0 || playSpeed != 1.0;
        const auto ratio = bpm / std::max (1.0, state->song.bpm);
        // (round 190rf, ThreadSanitizer: this renderer's own channels only. With render-ahead two renderers run, and each set
        // every instrument's ratio at its own place in the song: a live and an ahead tempo in turns on the same voices)
        // (round 190un, issue #381: an instrument kept while its new stretch renders reads its old one at the speed that
        // fits the channel's length now; as a moving tempo, its new voices keep their pitch through their shifters)
        if (state->staleStretch.empty()) // (every snapshot but those few: the loop as it was)
        {
            for (std::size_t c = 0; c < state->instruments.size(); ++c)
                if (state->instruments[c] != nullptr && ! foreignChannel ((int) c))
                    state->instruments[c]->setTempoRatio (ratio, moves);
        }
        else
            for (std::size_t c = 0; c < state->instruments.size(); ++c)
                if (state->instruments[c] != nullptr && ! foreignChannel ((int) c))
                {
                    if (state->stale (c) && c < state->staleSpeed.size())
                        state->instruments[c]->setTempoRatio (ratio * state->staleSpeed[c], true);
                    else
                        state->instruments[c]->setTempoRatio (ratio, moves);
                }
    }
    };
    followTempo();

    const auto tps = ticksPerSample (bpm, sampleRate);
    expectedTick = tempoSegs > 0 ? tempoEndTick : startTick + numSamples * tps;

    auto playedLive = false; // (round 192b: something played live in this block: a note, a bend, a controller)
    for (auto* queue : { live, moreLive })
    {
        if (queue == nullptr)
            continue;

        NoteEvent e;

        while (queue->pop (e))
        {
            if (e.type == NoteEvent::Type::choke && e.channel == stopSoundChannel) // FL's Stop sound (round 170h2)
            {
                for (std::size_t t = 0; t < state->effects.size(); ++t)
                    if (! foreignTrack ((int) t))
                        for (auto& effect : state->effects[t])
                            if (effect != nullptr)
                                effect->transportReset(); // native effects: reset(); plugins: their wrapper's reset option
                continue;
            }
            if (e.type == NoteEvent::Type::choke && e.channel == cleanStartChannel) // (round 192a)
            {
                if (e.velocity == cleanStartFresh)
                    cleanStartOfFresh (*state);
                else if (e.velocity != cleanStartAsk)
                    cleanStart (*state, e.velocity == cleanStartEmpty);
                cleanKey = e.key;
                continue;
            }
            playedLive = playedLive || (e.type != NoteEvent::Type::choke && e.type != NoteEvent::Type::off); // (round 192b)
            if (e.type == NoteEvent::Type::choke && e.channel < 0) // panic: every channel stops sounding
            {
                for (std::size_t c = 0; c < state->instruments.size(); ++c)
                    if (state->instruments[c] != nullptr && ! foreignChannel ((int) c))
                        state->instruments[c]->panic();
                heldNotes.fill ({});
                for (auto& order : voiceOrders)
                    order.clear();
                clearPolyLayers();
                continue;
            }

            if (e.channel < 0 || e.channel >= (int) state->instruments.size() || foreignChannel (e.channel))
                continue; // (render-ahead routes a channel's live notes to the renderer that renders it)

            if (e.type == NoteEvent::Type::control)
            {
                applyLiveControl (*state, e);
                continue;
            }
            // Freeze (round 190ay): a frozen channel plays its rendered audio as a clip. A key played on it (the typing
            // keyboard, a MIDI input, a preview) has no instrument to play, and must not stop or restart that audio
            if ((e.type == NoteEvent::Type::on || e.type == NoteEvent::Type::off) && (std::size_t) e.channel < state->song.channels.size()
                && state->song.channels[(std::size_t) e.channel].freeze.on())
                continue;

            auto& instrument = *state->instruments[(std::size_t) e.channel];
            // (round 190jl: a MIDI Out channel keeps a MIDI input's own notes from going back to that device)
            struct SourceScope
            {
                Instrument& instrument;
                bool set;
                ~SourceScope()
                {
                    if (set)
                        instrument.setNoteSource (0);
                }
            } sourceScope { instrument, e.source != 0 };
            if (e.source != 0)
                instrument.setNoteSource (e.source);

            // Round 190ey (live check 190ew PL-3): a Playlist audio clip previewed through its channel, so through the
            // channel's mixer insert as FL plays it: its key is a clip key (above the MIDI range, which nothing played live
            // uses) and it carries the clip's note as the Scheduler makes it (core audioClipNote)
            if (e.key >= audioClipKeyBase && (e.type == NoteEvent::Type::on || e.type == NoteEvent::Type::off))
            {
                if (e.type == NoteEvent::Type::off)
                {
                    instrument.noteOff (e.key);
                    continue;
                }
                const auto* c = (std::size_t) e.channel < state->song.channels.size() ? &state->song.channels[(std::size_t) e.channel] : nullptr;
                const auto cents = e.cents + (c != nullptr ? c->misc.fineTune : 0.0f) + instrument.wheelCents();
                instrument.setNextNoteExpression (e.pan, cents, false);
                instrument.setNextNoteModulation (e.modX, e.modY);
                if (e.clipPitch != 0.0f)
                    instrument.setNextClipPitch (e.clipPitch);
                if (e.clipStretch != 1.0f)
                    instrument.setNextClipStretch (e.clipStretch);
                if (e.fadeIn > 0.0f || e.fadeOut > 0.0f || e.fadeShape != 0)
                    instrument.setNextClipFades (e.clipElapsed, e.clipRemaining, e.fadeIn, e.fadeOut, e.fadeShape, e.fadeInTension, e.fadeOutTension);
                if (e.clipEnvelope >= 0) // (round 190gi)
                    instrument.setNextClipEnvelope (e.clipEnvelope, e.clipEnvTick);
                auto velocity = e.velocity;
                if (e.gain != 1.0f && ! instrument.setNextNoteGain (e.gain))
                    velocity *= e.gain;
                instrument.noteOnAt (e.key, velocity, e.startSeconds);
                continue;
            }

            if (e.type == NoteEvent::Type::voiceProp) // issue #108: a played MPE note's bend / timbre / pressure
            {
                auto base = instrument.wheelCents();
                if ((std::size_t) e.channel < state->song.channels.size())
                {
                    const auto& c = state->song.channels[(std::size_t) e.channel];
                    base += c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (*state) : 0.0f);
                }
                instrument.noteExpression (e.key, e.prop, e.velocity, base);
                continue;
            }

            auto& held = heldNotes[(std::size_t) std::min (e.channel, maxChannels - 1)];
            const auto bit = std::uint64_t { 1 } << (e.key & 63);
            const auto inRange = e.key >= 0 && e.key < 128;
            // played on a MIDI Out channel: the plugins on its port get the note with its MIDI channel
            if (state->hasMidiRoutes && (std::size_t) e.channel < state->midiRoutesOut.size()
                && ((std::size_t) e.channel >= state->vfxPort.size() || state->vfxPort[(std::size_t) e.channel] < 0))
                for (const auto& route : state->midiRoutesOut[(std::size_t) e.channel])
                    if (! route.portOnly && route.other < (int) state->instruments.size() && state->instruments[(std::size_t) route.other] != nullptr)
                    {
                        auto& target = *state->instruments[(std::size_t) route.other];
                        const auto midiChannel = state->mapNoteColour[(std::size_t) e.channel] != 0 ? (int) (e.colour & 15) : route.midiChannel;
                        if (e.type == NoteEvent::Type::on)
                            target.noteOnPort (route.port, e.key, e.velocity, midiChannel);
                        else if (e.type == NoteEvent::Type::off)
                            target.noteOffPort (route.port, e.key, midiChannel);
                    }
            // and the mixer-slot Patchers on its port (round 162)
            // (notes that go through the channel's note path reach them in processChunk)
            if (state->hasEffectMidiRoutes && ! routesLiveNotes (*state, e.channel))
                deliverToEffects (*state, e);
            // the channel's arpeggiator / echo delay / tracking play it (in processChunk's first chunk)
            if ((e.type == NoteEvent::Type::on || e.type == NoteEvent::Type::off) && routesLiveNotes (*state, e.channel))
            {
                if (liveRoutedCount < (int) liveRouted.size())
                {
                    e.sampleOffset = 0;
                    liveRouted[(std::size_t) liveRoutedCount++] = e;
                }
                continue;
            }
            auto& order = voiceOrders[(std::size_t) std::min (e.channel, maxChannels - 1)];
            if (e.type == NoteEvent::Type::on && (std::size_t) e.channel < state->song.channels.size()
                && ! state->song.channels[(std::size_t) e.channel].inKeyRegion (e.key))
                continue; // outside the channel's key region (round 164)
            const auto& def = state->song.channels;
            auto& poly = polyLayers[(std::size_t) std::min (e.channel, maxChannels - 1)];
            if (e.type == NoteEvent::Type::on)
            {
                if (inRange)
                {
                    held[(std::size_t) (e.key >> 6)] |= bit;
                    struckNotes[(std::size_t) std::min (e.channel, maxChannels - 1)][(std::size_t) (e.key >> 6)] |= bit;
                    if (state->modStateful) // (round 190ox)
                        noteStruck (e.channel, e.key, e.velocity);
                }
                if ((std::size_t) e.channel >= def.size())
                {
                    instrument.noteOn (e.key, e.velocity);
                    continue;
                }
                const auto& c = def[(std::size_t) e.channel];
                // a played note is tuned like the song's notes: Misc › Fine tune and the main pitch (round 162, issue
                // #9: the fine tune did nothing to the keys played live)
                // (issue #108: an MPE note starts at its own bend, with its timbre and pressure as Mod X / Mod Y)
                const auto cents = c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (*state) : 0.0f) + instrument.wheelCents()
                                   + (e.expression ? e.cents : 0.0f);
                // FL's channel Mono / Porta (round 168l), as for the song's notes
                auto mode = polyMode (c, instrument);
                const auto glideSamples = (float) (channelpoly::glideBeats (mode.portaBeats) * ppq / std::max (1.0e-9, tps));
                if (mode.mono && mode.voiceLife)
                    mode.alive = instrument.keySounding (poly.soundingKey (e.colour));
                const auto on = poly.noteOn (mode, e.key, cents, false, e.colour);
                if (on.release >= 0)
                {
                    order.noteOff (on.release);
                    instrument.noteOff (on.release);
                }
                if (! on.start)
                {
                    if (on.slide)
                        instrument.slideTo (e.key, cents, glideSamples);
                    continue;
                }
                if (const auto limit = voiceLimitFor (c.maxPolyphony, channelMono (c)); limit > 0)
                    if (const auto victim = order.noteOn (e.key, limit); victim >= 0)
                        instrument.noteOff (victim);
                if (const auto from = on.glide ? on.glideFrom : 0.0f; cents != 0.0f || from != 0.0f)
                    instrument.setNextNoteExpression (0.0f, cents + from, false);
                HostSlide::pendingGlide() = { on.glide ? on.glideFrom : 0.0f, on.glide ? glideSamples : 0.0f, false };
                if (e.expression)
                {
                    instrument.setNextNoteModulation (e.modX, e.modY);
                    instrument.setNextNoteFinePitch (e.cents);
                }
                if (auto* block = e.channel >= 0 ? propsOf ((std::size_t) e.channel) : nullptr; e.key >= 0 && e.key < 128 && block != nullptr) // (issue #236)
                    block->notes[(std::size_t) e.key] = { e.velocity, 0.0f, e.expression ? e.modX : 0.5f, e.expression ? e.modY : 0.5f };
                instrument.noteOn (e.key, e.velocity);
                HostSlide::pendingGlide() = {};
            }
            else
            {
                if (inRange)
                    held[(std::size_t) (e.key >> 6)] &= ~bit;
                if ((std::size_t) e.channel >= def.size())
                {
                    order.noteOff (e.key);
                    instrument.noteOff (e.key);
                    continue;
                }
                const auto mode = polyMode (def[(std::size_t) e.channel], instrument);
                const auto off = poly.noteOff (mode, e.key, e.colour);
                if (off.slide)
                    instrument.slideTo (off.key, off.cents, (float) (channelpoly::glideBeats (mode.portaBeats) * ppq / std::max (1.0e-9, tps)));
                if (off.release >= 0)
                {
                    order.noteOff (off.release);
                    instrument.noteOff (off.release);
                }
            }
        }
    }

    if (startWaits.load (std::memory_order_acquire)) [[unlikely]] // (round 192b: waitForStart)
    {
        justCut = justCut || ! std::exchange (waitSeen, true);
        if (! playing && ! playedLive)
        {
            if (cleanKey != 0)
            {
                publishOwnSounding (*state);
                cleanDone.store (std::exchange (cleanKey, 0), std::memory_order_release);
            }
            return;
        }
        startWaits.store (false, std::memory_order_release);
        waitSeen = false;
    }
    else if (waitSeen) [[unlikely]] // (a start that did not come about)
        waitSeen = false;
    ran.store (ran.load (std::memory_order_relaxed) + 1, std::memory_order_release);

    // round 190zu-A (RackState::unitSplit): while playing a song of that law, the block is cut as one without automation
    // is, and the moving values change inside their units (planSubPoints) on the same grid the pieces below follow
    const auto splitLaw = playing && tps > 0.0 && state->unitSplit && ! perfRunning && ! launchersRunning && runningLauncher == nullptr;
    // (Pattern mode plays no Playlist clip: its values move only with its pattern events, where a piece is cut anyway)
    const auto splitPoints = splitLaw && state->song.mode == PlayMode::song;
    // (and stopped, where the song position and so its values stand still, its blocks are not cut for them either)
    const auto splitIdle = ! playing && state->unitSplit;
    // Blocks larger than the mixer buffers are done in pieces. With automation, small
    // pieces so values move smoothly.
    const auto chunk = std::min (blockCapacity, state->hasAutomation && ! splitLaw && ! splitIdle ? 128 : chunkCapacity);
    // (round 190gh, B7: while playing with automation, the pieces are those an export makes — blocks of 512 from the
    // start, cut in pieces of 128 and where a pattern event falls — whatever the audio device's block size; a piece the
    // block's end cuts goes on in the next block with the automation values it began with)
    constexpr int piece = 128, exportBlock = 512;
    const auto grid = playing && tps > 0.0 && state->hasAutomation && ! splitLaw && chunk >= std::min (piece, blockCapacity);
    const auto flT = grid ? state->flTick : 0.0; // (round 190tk)
    const auto flCuts = flT > 0.0 ? flAutomationCuts() : 0;
    if (! playing || tps <= 0.0)
        gridNextTick = -1.0;
    else if (gridNextTick < 0.0 || std::abs (startTick - gridNextTick) > 1.0e-3)
    {
        gridSample = pieceStart = 0; // started, or jumped (a seek, the loop)
        // (round 190tk: FL's tick clock starts here, exact when the start is on an FL tick and the tempo stands still)
        flClock.exact = false;
        flClock.last = -1;
        static const bool nearestOnly = [] { const char* e = std::getenv ("LYNX_AUTOTIME_CLOCK"); return e != nullptr && std::string (e) == "nearest"; }();
        if (const auto t = state->flTick; t > 0.0 && state->flPpq > 0 && ! state->tempoMap && playSpeed == 1.0 && tempoOverride <= 0.0 && ! nearestOnly)
        {
            const auto o = startTick / t;
            if (std::abs (o - std::round (o)) < 1.0e-6)
            {
                flClock.exact = true;
                flClock.origin = (std::int64_t) std::llround (o);
                flClock.bpm = bpm;
                flClock.spt = sampleRate * 60.0 / (bpm * (double) state->flPpq); // (FL: sample rate × 60 / (tempo × PPQ))
            }
        }
    }
    if (flClock.exact && flClock.bpm != bpm) // (the tempo moved without a tempo map: the nearest-sample rule from here)
        flClock.exact = false;

    // round 190kz (sched): the same pieces with one task-graph round for the whole block, where that is exact
    const auto batch = tempoSegs <= 1 && ! splitLaw && batchable (*state, numSamples); // (round 190wv: one tempo for the block)
    const auto batched = batch && planPieces (*state, playing, startTick, numSamples, tps, chunk, grid);
    // (round 190lv: a refused plan is counted, and the block then plays piece by piece below — before, it was not rendered
    // at all: a block of more than maxPieces pieces came out as whatever the output buffers held)
    if (batch && ! batched && pieceCount == -1) // (more than maxPieces: pattern events close together)
        ++batchRefused[(std::size_t) BatchRefusal::manyPieces];
    else if (batch && ! batched && pieceCount == -2) // (round 190lv: a later piece goes on without its live values)
        ++batchRefused[(std::size_t) BatchRefusal::liveControllers];
    // round 190wv: the piece loop compiled twice, without tempo stretches (every block but a moving tempoRev 1 tempo's: the
    // loop as it was, instruction for instruction — the plugin quality gate measured +2.8 instr/sample at 128 on every
    // instrument when one loop served both) and with them
    const auto pieceLoop = [&]<bool Stretches>() {
    [[maybe_unused]] int seg = 0;
    for (int done = 0; done < numSamples;)
    {
        auto n = std::min (chunk, numSamples - done);
        auto continuing = false;
        const auto pos = gridSample + done;
        // round 190wv: the stretch of the block's tempo this piece is in (no stretches: the block's own tempo); the song
        // position at sample d of the block is base + d * ptps, and a piece ends where the tempo moves on
        auto ptps = tps;
        auto base = startTick;
        [[maybe_unused]] auto segEnd = numSamples;
        if constexpr (Stretches)
        {
            while (seg + 1 < tempoSegs && tempoSeg[(std::size_t) seg + 1].offset <= done)
                ++seg;
            const auto& g = tempoSeg[(std::size_t) seg];
            ptps = g.tps;
            base = g.tick - g.offset * ptps;
            segEnd = seg + 1 < tempoSegs ? tempoSeg[(std::size_t) seg + 1].offset : numSamples;
            if (bpm != g.bpm)
            {
                bpm = g.bpm;
                followTempo();
            }
        }
        if (grid)
        {
            const auto blockEnd = (pos / exportBlock + 1) * exportBlock;
            // (round 190tk: with FL's timing, a piece that starts in an FL change range runs to the next FL cut, not 128 samples)
            const auto pieceLength = [&] (std::int64_t from) {
                return flCuts != 0 && flTicksGrid() && flInRange (*state, base + (double) (done - (pos - from)) * ptps, from, ptps) ? exportBlock : piece;
            };
            auto pieceEnd = std::min<std::int64_t> (pieceStart + pieceLength (pieceStart), blockEnd);
            if (pos >= pieceEnd)
            {
                pieceStart = pos;
                pieceEnd = std::min<std::int64_t> (pos + pieceLength (pos), blockEnd);
            }
            continuing = pos > pieceStart;
            // (round 190tk: a block that starts on the first sample of an FL tick where a value changes starts a piece)
            if (continuing && flCuts != 0 && flCutStartsAt (*state, base + done * ptps, pos, ptps, flCuts))
            {
                pieceStart = pos;
                pieceEnd = std::min<std::int64_t> (pos + pieceLength (pos), blockEnd);
                continuing = false;
            }
            n = (int) std::min<std::int64_t> (std::min (blockCapacity, numSamples - done), pieceEnd - pos);
        }
        else if (splitLaw) // (round 190zu-A: a piece starting inside a grid cell goes on with the values the cell began with)
        {
            pieceStart = std::max (pieceStart, pos - pos % piece); // (the cell: where the old law's piece would have begun)
            continuing = pos > pieceStart;
        }
        if constexpr (Stretches)
            n = std::min (n, segEnd - done);

        // pattern events take effect at their own sample, as in FL (REA_rodada85 §3): a chunk ends where one falls
        auto atEvent = false;
        if (playing && ! state->eventLanes.empty() && ptps > 0.0)
        {
            const auto ahead = ticksToNextEvent (*state, base + done * ptps);
            if (ahead < (double) n * ptps)
            {
                n = std::max (1, (int) std::ceil (ahead / ptps - 1.0e-9));
                atEvent = true;
            }
        }
        // round 190tk (FL's automation timing): a piece ends at FL's next tick, where FL hands the next value
        if (flCuts != 0)
            if (const auto b = samplesToFlCut (*state, base + done * ptps, grid ? pos : -1, ptps, flCuts); b < n)
            {
                n = b;
                atEvent = true;
            }
        liveInputOffset = done;
        if (! state->hardwareMidiChannels.empty()) // (round 190jl)
            hardwareMidiBeforeChunk (*state);
        timedGridPos = grid ? pos : -1; // (round 190jg: sample-accurate automation keeps to the export's grid)
        const auto ownNotes = ownAnyOn || ownWantedAny.load (std::memory_order_acquire); // (round 190ks)
        if (ownNotes)
            ownNotesBeforeChunk (*state);
        deferMeters = done + n < numSamples; // (round 190zh: the block's last piece stores its meters at once)
        if (splitPoints)
            planSubPoints (*state, pos, n, base, done, ptps);
        processChunk (*state, playing, base + done * ptps, n, left + done, right + done, meters, continuing);
        if (subCount > 0)
            commitSubPoints (*state);
        if (! state->hardwareMidiChannels.empty())
            hardwareMidiAfterChunk (*state, n);
        if (ownNotes)
            ownNotesAfterChunk (*state, n);
        resumeAudio = false;
        resumeRestretched = false;
        followMutes = false;
        chaseNotes = false;
        done += n;
        if ((grid || splitLaw) && atEvent)
            pieceStart = pos + n; // (the next piece starts at the event, as in an export)
    }
    };
    deferMeters = true; // (round 190zh: the effects' live meters once per block: the last piece's at once, the rest at the end)
    if (batched)
        processBatched (*state, playing, numSamples, left, right, meters);
    else if (tempoSegs > 1) [[unlikely]] // (one stretch: the block's own tempo and start, the loop as it was)
        pieceLoop.template operator()<true>();
    else
        pieceLoop.template operator()<false>();
    deferMeters = false;
    publishEffectMeters (*state);
    if (playing && tps > 0.0)
    {
        gridSample += numSamples;
        gridNextTick = tempoSegs > 0 ? tempoEndTick : startTick + numSamples * tps;
    }
    // round 190wv: a block whose tempo moved tick by tick reports its averaged tempo, so the transport moving on with it
    // (n × its ticks per sample) lands where the block's last stretch ended
    if (tempoSegs > 0)
        bpm = (tempoEndTick - startTick) / (double) numSamples * 60.0 * sampleRate / (double) ppq;
    if (cleanKey != 0) [[unlikely]] // (round 192a)
    {
        publishOwnSounding (*state);
        cleanDone.store (std::exchange (cleanKey, 0), std::memory_order_release);
    }
    publishSoundingKeys ((int) state->song.channels.size());

    if (timing)
    {
        times->wallNs.fetch_add (ProcessTimes::now() - wallStart, std::memory_order_relaxed);
        if (countsAudio)
            times->audioNs.fetch_add ((std::uint64_t) ((double) numSamples / sampleRate * 1.0e9), std::memory_order_relaxed);
    }
}

// ---- Hardware MIDI outputs (round 190jl) ----------------------------------------------------------------------------

void RackRenderer::setHardwareMidiPorts (const std::array<std::uint64_t, 4>& ports) noexcept
{
    for (std::size_t w = 0; w < ports.size(); ++w)
        hwPorts[w].store (ports[w], std::memory_order_relaxed);
    hwPortsAny.store ((ports[0] | ports[1] | ports[2] | ports[3]) != 0, std::memory_order_release);
}

int RackRenderer::takeHardwareMidi (HardwareMidiEvent* out, int max) noexcept
{
    const auto count = std::min (max, hwMidiCount);
    std::copy (hwMidi.begin(), hwMidi.begin() + count, out);
    hwMidiCount = 0;
    return count;
}

void RackRenderer::addHardwareMidi (int sample, int port, const std::uint8_t* bytes, int size, int source) noexcept
{
    if (hwMidiCount >= hardwareMidiCapacity || port < 0 || port > 255 || size < 1 || size > 3)
        return; // (nobody took the last blocks: dropped, never allocated)
    auto& m = hwMidi[(std::size_t) hwMidiCount++];
    m.sample = sample;
    m.port = (std::uint8_t) port;
    m.size = (std::uint8_t) size;
    m.source = (std::uint8_t) std::clamp (source, 0, 255);
    m.bytes = { bytes[0], size > 1 ? bytes[1] : std::uint8_t { 0 }, size > 2 ? bytes[2] : std::uint8_t { 0 } };
}

// ---- The plugins' own notes, for a take (GitHub #198, round 190ks) ---------------------------------------------------

void RackRenderer::setOwnNoteChannels (const std::array<std::uint64_t, ownNoteWords>& channels) noexcept
{
    auto any = false;
    for (std::size_t w = 0; w < channels.size(); ++w)
    {
        ownWanted[w].store (channels[w], std::memory_order_relaxed);
        any = any || channels[w] != 0;
    }
    ownWantedAny.store (any, std::memory_order_release);
}

int RackRenderer::takeOwnNotes (OwnNoteEvent* out, int max) noexcept
{
    const auto count = std::min (max, ownEventCount);
    std::copy (ownEvents.begin(), ownEvents.begin() + count, out);
    ownEventCount = 0;
    return count;
}

// Before a chunk: each marked channel's capture is on (asked every chunk: an instrument made again starts off); a channel
// no longer marked is switched off once
void RackRenderer::ownNotesBeforeChunk (const RackState& state) noexcept
{
    const auto count = std::min<std::size_t> (state.instruments.size(), (std::size_t) maxChannels);
    auto anyOn = false;
    for (std::size_t w = 0; w < (std::size_t) ownNoteWords; ++w)
    {
        const auto wanted = ownWanted[w].load (std::memory_order_relaxed);
        auto bits = wanted | ownOn[w];
        std::uint64_t on = 0;
        while (bits != 0)
        {
            const auto b = (std::size_t) std::countr_zero (bits);
            bits &= bits - 1;
            const auto c = w * 64 + b;
            if (c >= count || state.instruments[c] == nullptr)
                continue;
            const auto want = (wanted >> b & 1u) != 0 && ! foreignChannel ((int) c);
            if (want || (ownOn[w] >> b & 1u) != 0)
                state.instruments[c]->setRecordOwnNotes (want);
            if (want)
                on |= std::uint64_t { 1 } << b;
        }
        ownOn[w] = on;
        anyOn = anyOn || on != 0;
    }
    ownAnyOn = anyOn;
}

// After a chunk: the notes each capture kept, at their sample in the process() block, in time order
void RackRenderer::ownNotesAfterChunk (const RackState& state, int n) noexcept
{
    const auto first = ownEventCount;
    const auto count = std::min<std::size_t> (state.instruments.size(), (std::size_t) maxChannels);
    for (std::size_t w = 0; w < (std::size_t) ownNoteWords; ++w)
        for (auto bits = ownOn[w]; bits != 0; bits &= bits - 1)
        {
            const auto c = w * 64 + (std::size_t) std::countr_zero (bits);
            if (c >= count || state.instruments[c] == nullptr)
                continue;
            const auto taken = state.instruments[c]->takeOwnNotes (ownScratch.data(), (int) ownScratch.size());
            for (int k = 0; k < taken && ownEventCount < ownNoteCapacity; ++k)
            {
                const auto& o = ownScratch[(std::size_t) k];
                auto& e = ownEvents[(std::size_t) ownEventCount++];
                e.sample = liveInputOffset + std::clamp (o.sample, 0, std::max (0, n - 1));
                e.channel = (std::int32_t) c;
                e.key = o.key;
                e.midiChannel = o.midiChannel;
                e.velocity = o.velocity;
            }
        }
    for (int i = first + 1; i < ownEventCount; ++i) // (stable insertion sort: a few notes)
    {
        const auto m = ownEvents[(std::size_t) i];
        auto j = i;
        while (j > first && ownEvents[(std::size_t) j - 1].sample > m.sample)
        {
            ownEvents[(std::size_t) j] = ownEvents[(std::size_t) j - 1];
            --j;
        }
        ownEvents[(std::size_t) j] = m;
    }
}

// Before a chunk: the capture of each MIDI Out channel / plugin whose port an output device has is on (bit 0); a
// capture switched off this chunk is still taken once after it (bit 1: the notes it ended)
void RackRenderer::hardwareMidiBeforeChunk (const RackState& state) noexcept
{
    const auto any = hwPortsAny.load (std::memory_order_acquire);
    for (const auto c : state.hardwareMidiChannels)
    {
        if (c < 0 || c >= maxChannels || (std::size_t) c >= state.instruments.size() || state.instruments[(std::size_t) c] == nullptr)
            continue;
        auto& flags = hwMidiOn[(std::size_t) c];
        const auto on = any && ! foreignChannel (c) && hardwareMidiPort (state.hardwareMidiPort[(std::size_t) c]);
        if (on || (flags & 1) != 0)
            state.instruments[(std::size_t) c]->setHardwareMidi (on);
        flags = (char) ((on ? 1 : 0) | (on || (flags & 1) != 0 ? 2 : 0));
    }
}

// After a chunk: what each capture kept, at its sample in the chunk, in time order
void RackRenderer::hardwareMidiAfterChunk (const RackState& state, int n) noexcept
{
    const auto first = hwMidiCount;
    for (const auto c : state.hardwareMidiChannels)
    {
        if (c < 0 || c >= maxChannels || (hwMidiOn[(std::size_t) c] & 2) == 0 || (std::size_t) c >= state.instruments.size()
            || state.instruments[(std::size_t) c] == nullptr)
            continue;
        const auto count = state.instruments[(std::size_t) c]->takeHardwareMidi (hwMidiScratch.data(), (int) hwMidiScratch.size());
        for (int k = 0; k < count; ++k)
        {
            const auto& h = hwMidiScratch[(std::size_t) k];
            addHardwareMidi (liveInputOffset + std::clamp (h.sample, 0, std::max (0, n - 1)), state.hardwareMidiPort[(std::size_t) c], h.bytes.data(), h.size,
                             h.source);
        }
    }
    // (stable: each channel's own order stays; a few events, insertion sort)
    for (int i = first + 1; i < hwMidiCount; ++i)
    {
        const auto m = hwMidi[(std::size_t) i];
        auto j = i;
        while (j > first && hwMidi[(std::size_t) j - 1].sample > m.sample)
        {
            hwMidi[(std::size_t) j] = hwMidi[(std::size_t) j - 1];
            --j;
        }
        hwMidi[(std::size_t) j] = m;
    }
}

// Round 190zh (perf item 4): the live meters of the slots that ran in this block (runEffects marked them, meterDue), as
// each effect's controlOutput() stands after its last piece — what runEffects stored after every piece before, the last
// store winning. A slot skipped after it ran has cleared its meters and its mark (clearMeters).
void RackRenderer::publishEffectMeters (const RackState& state) noexcept
{
    const auto tracks = std::min (state.effects.size(), trackMeterDue.size());
    for (std::size_t t = 0; t < tracks; ++t)
    {
        if (trackMeterDue[t] == 0)
            continue;
        trackMeterDue[t] = 0;
        const auto& effects = state.effects[t];
        for (std::size_t i = 0; i < effects.size() && i < (std::size_t) maxEffectSlots; ++i)
        {
            const auto key = t * maxEffectSlots + i;
            if (meterDue[key] == 0)
                continue;
            meterDue[key] = 0;
            if (const auto* fx = effects[i].get())
                for (int o = 0; o < ProcessTimes::meterOutputs; ++o)
                    times->effectMeters[key * ProcessTimes::meterOutputs + (std::size_t) o].store (fx->controlOutput (o), std::memory_order_relaxed);
        }
    }
}

namespace
{
// Round 192a: LYNX's own instruments that make sound by themselves. Not hosted plugins (ARA and a Patcher that holds one too:
// its nodes are cut, its plugins get Stop sound), nor the kinds that only send notes, values or MIDI, or follow the transport
bool ownSound (const ChannelDef& channel) noexcept
{
    switch (channel.instrument)
    {
        case InstrumentKind::plugin: case InstrumentKind::controller: case InstrumentKind::wasp: case InstrumentKind::fruitydance:
        case InstrumentKind::midiOut: case InstrumentKind::layer: case InstrumentKind::dashboard: case InstrumentKind::voltage:
        case InstrumentKind::vfx: case InstrumentKind::videoplayer:
            return false;
        case InstrumentKind::patcher:
            return ! hostsPlugins (channel.patcher);
        case InstrumentKind::audioClip:
            return ! channel.ara.active();
        default:
            return true;
    }
}
} // namespace

bool RackRenderer::renewable (const ChannelDef& c) noexcept
{
    switch (c.instrument)
    {
        case InstrumentKind::plugin:
        case InstrumentKind::layer: // (no sound of their own from here on)
        case InstrumentKind::dashboard:
        case InstrumentKind::midiOut:
        case InstrumentKind::vfx:
        case InstrumentKind::videoplayer: return false;
        case InstrumentKind::patcher:
            return std::all_of (c.patcher.nodes.begin(), c.patcher.nodes.end(), [] (const auto& n) { return n.generator ? renewable (n.channel) : renewable (n.effect); });
        default: return true;
    }
}

bool RackRenderer::renewable (const EffectSlot& s) noexcept
{
    switch (s.kind)
    {
        case EffectKind::plugin:
        case EffectKind::hardwareInsert:
        case EffectKind::edison:
        case EffectKind::xyController: // (no sound of their own from here on)
        case EffectKind::xyzController:
        case EffectKind::controlSurface:
        case EffectKind::waveCandy:
        case EffectKind::visualizer:
        case EffectKind::bigClock:
        case EffectKind::tuner:
        case EffectKind::htmlNotebook: return false;
        case EffectKind::patcher:
            return std::all_of (s.patcher.nodes.begin(), s.patcher.nodes.end(), [] (const auto& n) { return n.generator ? renewable (n.channel) : renewable (n.effect); });
        case EffectKind::parallel:
            return std::all_of (s.branches.begin(), s.branches.end(), [] (const EffectBranch& b) {
                return std::all_of (b.chain.begin(), b.chain.end(), [] (const EffectSlot& e) { return renewable (e); });
            });
        default: return true;
    }
}

void RackRenderer::cleanStart (const RackState& state, bool empty) noexcept
{
    const auto& song = state.song;
    for (std::size_t c = 0; c < state.instruments.size() && c < song.channels.size() && c < (std::size_t) maxChannels; ++c)
    {
        if (foreignChannel ((int) c))
            continue;
        if (empty)
        {
            if (c < state.arpeggiators.size() && state.arpeggiators[c] != nullptr)
                state.arpeggiators[c]->reset();
            if (c < state.echoes.size() && state.echoes[c] != nullptr)
                state.echoes[c]->reset();
            continue;
        }
        if (state.instruments[c] == nullptr || song.channels[c].instrument == InstrumentKind::plugin)
            continue;
        state.instruments[c]->cut();
        heldNotes[c] = {};
        voiceOrders[c].clear();
    }
    if (! empty)
        return;
    for (std::size_t t = 0; t < state.effects.size() && t < song.mixer.size(); ++t)
    {
        if (foreignTrack ((int) t))
            continue;
        const auto& slots = song.mixer[t].effects;
        for (std::size_t s = 0; s < state.effects[t].size(); ++s)
            if (auto& effect = state.effects[t][s]; effect != nullptr && (s >= slots.size() || slots[s].kind != EffectKind::plugin))
                effect->transportReset();
    }
    emptyLines (state);
}

// the inserts' own equalizers and every delay line of the rack
void RackRenderer::emptyLines (const RackState& state) noexcept
{
    for (std::size_t t = 0; t < state.effects.size() && t < trackEqs.size(); ++t)
        if (! foreignTrack ((int) t))
            for (auto& band : trackEqs[t].bands)
                band.reset();
    const auto clear = [] (const std::shared_ptr<DelayLine>& line) {
        if (line != nullptr)
            line->clear();
    };
    for (const auto& line : state.channelDelays)
        clear (line);
    for (const auto& track : state.sendDelays)
        for (const auto& line : track)
            clear (line);
    for (const auto& track : state.sideLines)
        for (const auto& slot : track)
            for (const auto& side : slot)
                if (side != nullptr)
                    clear (side->delay);
    for (const auto& stage : state.chainBlends)
        if (stage != nullptr)
            clear (stage->delay);
    for (const auto& route : state.hwRoutes)
        clear (route.delay);
    for (const auto& stage : state.deltaStages)
        if (stage != nullptr)
            clear (stage->delay);
    for (const auto& line : state.bedDelays)
        clear (line);
}

void RackRenderer::cleanStartOfFresh (const RackState& state) noexcept
{
    const auto& song = state.song;
    for (std::size_t c = 0; c < state.instruments.size() && c < song.channels.size() && c < (std::size_t) maxChannels; ++c)
    {
        if (foreignChannel ((int) c))
            continue;
        if (state.instruments[c] != nullptr && ! renewable (song.channels[c]))
            state.instruments[c]->panic();
        if (c < state.arpeggiators.size() && state.arpeggiators[c] != nullptr)
            state.arpeggiators[c]->reset();
        if (c < state.echoes.size() && state.echoes[c] != nullptr)
            state.echoes[c]->reset();
        heldNotes[c] = {};
        voiceOrders[c].clear();
    }
    clearPolyLayers();
    for (std::size_t t = 0; t < state.effects.size() && t < song.mixer.size(); ++t)
    {
        if (foreignTrack ((int) t))
            continue;
        const auto& slots = song.mixer[t].effects;
        for (std::size_t s = 0; s < state.effects[t].size(); ++s)
            if (auto& effect = state.effects[t][s]; effect != nullptr && (s >= slots.size() || ! renewable (slots[s])))
                effect->transportReset();
    }
    emptyLines (state);
    forgetLevels();
}

void RackRenderer::forgetLevels() noexcept
{
    constexpr auto none = std::numeric_limits<float>::quiet_NaN();
    lastPreGain.fill (none);
    lastTrackGain.fill ({ none, 0.0f, 0.0f, 0.0f });
    lastTapGain.fill ({ none, 0.0f, 0.0f, 0.0f });
    lastMeterGain.fill ({ none, 0.0f, 0.0f, 0.0f });
    for (auto& slot : automationValues.v) // (round 190kz: every piece's slot)
        slot.fill (none);
    std::fill (goalGlideAmount.begin(), goalGlideAmount.end(), none);
    std::fill (goalGlideEffect.begin(), goalGlideEffect.end(), nullptr);
    std::fill (smartDisable.begin(), smartDisable.end(), SmartDisableState {});
    std::fill (slotFades.begin(), slotFades.end(), SlotFade {});
    bedGainSet = false;
}

void RackRenderer::publishOwnSounding (const RackState& state) noexcept
{
    ChannelMask m {};
    for (std::size_t c = 0; c < state.instruments.size() && c < state.song.channels.size() && c < (std::size_t) maxChannels; ++c)
        if (state.instruments[c] != nullptr && ! foreignChannel ((int) c) && ownSound (state.song.channels[c]) && ! state.instruments[c]->idle())
            m[c / 64] |= std::uint64_t { 1 } << (c % 64);
    for (std::size_t w = 0; w < m.size(); ++w)
        cleanSounding[w].store (m[w], std::memory_order_relaxed);
}

void RackRenderer::publishSoundingKeys (int channels) noexcept
{
    channels = std::clamp (channels, 0, maxChannels);
    const auto top = std::max (channels, publishedTop);
    publishedTop = 0;
    const auto bits = [] (const NoteMask& m) { return std::popcount (m[0]) + std::popcount (m[1]); };
    int voices = 0; // (round 190oa, DF-29)
    for (int i = 0; i < top; ++i)
    {
        auto& was = publishedNotes[(std::size_t) i];
        NoteMask now {};
        if (i < channels)
        {
            const auto& held = heldNotes[(std::size_t) i];
            auto& struck = struckNotes[(std::size_t) i];
            now = { held[0] | struck[0], held[1] | struck[1] };
            if ((struck[0] | struck[1]) != 0) // round 190ih: a note started in this block (the rack's activity light)
                strikes[(std::size_t) i].store (strikes[(std::size_t) i].load (std::memory_order_relaxed) + 1u, std::memory_order_relaxed);
            struck = {};
        }
        auto& releasing = releasingKeys[(std::size_t) i];
        if (now != was) // the keys let go of this block start releasing (issue #496: a key struck again is held, not both)
            releasing = { (releasing[0] | (was[0] & ~now[0])) & ~now[0], (releasing[1] | (was[1] & ~now[1])) & ~now[1] };
        auto& own = instrumentVoices[(std::size_t) i];
        if (i >= channels)
            releasing = {}, own = 0;
        // issue #496: the instrument's own count when it keeps one (its voices, released ones until their end), else
        // the keys held and the keys still releasing
        voices += own > 0 ? own - 1 : bits (now) + bits (releasing);
        if (now[0] != 0 || now[1] != 0 || releasing[0] != 0 || releasing[1] != 0 || own > 1)
            publishedTop = i + 1;
        own = 0; // (read once: a channel not rendered in the next block counts its keys)
        if (now == was)
            continue;
        was = now;
        sounding[(std::size_t) i][0].store (now[0], std::memory_order_relaxed);
        sounding[(std::size_t) i][1].store (now[1], std::memory_order_relaxed);
    }
    voicesNow.store (voices, std::memory_order_relaxed);
}

void RackRenderer::followClipsNow (const RackState& state, double startTick, double tps) noexcept
{
    struct Context
    {
        const RackRenderer* self;
        const RackState* state;
    } context { this, &state };
    const auto sounding = [] (void* c, int channel, int key) -> int {
        const auto& x = *static_cast<const Context*> (c);
        if (channel < 0 || (std::size_t) channel >= x.state->instruments.size() || x.state->instruments[(std::size_t) channel] == nullptr
            || x.self->foreignChannel (channel))
            return -1; // (render-ahead: the other renderer's channel follows there)
        for (const auto& e : x.self->events) // (started or ended in this block already by the song's scheduler)
            if (e.channel == channel && e.key == key)
                return -1;
        return x.state->instruments[(std::size_t) channel]->clipKeySounding (key);
    };
    const auto wrap = ! playFlags.linear;
    if (followClipsAt (state.song, startTick, tps, events, state.schedule.songLength, wrap, sounding, &context) > 0)
        events.sortByOffset();
}

double RackRenderer::ticksToNextEvent (const RackState& state, double tick) const noexcept
{
    const auto& song = state.song;
    auto best = std::numeric_limits<double>::infinity();
    // first event tick of `events` strictly after `t` (events sorted by tick)
    auto after = [] (const PatternEvents& events, double t) {
        auto it = std::upper_bound (events.events.begin(), events.events.end(), t,
                                    [] (double x, const PatternEvent& e) { return x < (double) e.tick; });
        return it == events.events.end() ? std::numeric_limits<double>::infinity() : (double) it->tick;
    };

    if (song.mode != PlayMode::song)
    {
        const auto current = song.currentPattern;
        if (current < 0 || current >= (int) song.patterns.size())
            return best;
        const auto& pattern = song.patterns[(std::size_t) current];
        const auto length = playedPatternLength (song);
        const auto t = std::fmod (std::max (0.0, tick), length);
        for (const auto& lane : state.eventLanes)
            if (lane.pattern == current)
            {
                const auto& events = pattern.events[(std::size_t) lane.lane];
                best = std::min (best, after (events, t) - t);
                if (! events.events.empty()) // the loop restarts at the first event's value
                    best = std::min (best, length - t);
            }
        return best;
    }

    const auto length = (double) std::max<std::int64_t> (1, state.schedule.songLength);
    const auto t = std::fmod (std::max (0.0, tick), length);

    for (const auto& lane : state.eventLanes)
    {
        const auto& events = song.patterns[(std::size_t) lane.pattern].events[(std::size_t) lane.lane];
        for (auto i : state.patternClips[(std::size_t) lane.pattern])
        {
            const auto& c = song.playlist[(std::size_t) i];
            if ((double) c.end() <= t)
                continue;
            if ((double) c.start > t)
            {
                best = std::min (best, (double) c.start - t);
                break;
            }
            const auto period = (std::size_t) lane.pattern < state.schedule.patternLength.size() ? state.schedule.patternLength[(std::size_t) lane.pattern] : 0;
            const auto local = patternTickInClip (c, t, period);
            auto ahead = after (events, local) - local;
            if (stretchedClipsLoop() && period > 0 && c.offset + c.length > period) // the next pass restarts at the first event's value
                ahead = std::min (ahead, (double) period - local);
            best = std::min (best, std::min (t + ahead, (double) c.end()) - t);
        }
    }
    return best;
}

void RackRenderer::applyLiveControl (const RackState& state, const NoteEvent& e) noexcept
{
    // a controller's pitch wheel, mod wheel (CC 1), other CCs and channel pressure played into a channel (round 162,
    // issue #9): hosted plugins (and the SoundFont player) get the MIDI message; LYNX's own instruments bend by the
    // channel's pitch range (FL's Misc › Pitch range, default ±2 semitones) and take the CCs they know
    // A Layer makes no sound: what is played into it goes to its children, as its notes do (issue #141: the sustain
    // pedal, the wheels and the other controllers stopped at the Layer)
    if (const auto& channels = state.song.channels; (std::size_t) e.channel < channels.size() && channels[(std::size_t) e.channel].instrument == InstrumentKind::layer)
    {
        for (const auto c : channels[(std::size_t) e.channel].layer.children)
            if (c >= 0 && c < (int) channels.size() && c < (int) state.instruments.size() && c != e.channel
                && channels[(std::size_t) c].instrument != InstrumentKind::layer)
            {
                auto child = e;
                child.channel = c;
                applyLiveControl (state, child);
            }
        return;
    }
    auto* instrument = state.instruments[(std::size_t) e.channel].get();
    if (instrument == nullptr)
        return;

    std::uint8_t m[3] {};
    auto size = 3;
    const auto value = std::isfinite (e.velocity) ? e.velocity : 0.0f;
    if (e.key == NoteEvent::controlPitchBend)
    {
        const auto v = (int) std::clamp (std::lround ((double) (value + 1.0f) * 8192.0), 0L, 16383L);
        m[0] = 0xE0, m[1] = (std::uint8_t) (v & 127), m[2] = (std::uint8_t) (v >> 7);
    }
    else if (e.key == NoteEvent::controlPressure)
    {
        m[0] = 0xD0, m[1] = (std::uint8_t) std::clamp (std::lround (value * 127.0f), 0L, 127L);
        size = 2;
    }
    else if (e.key == NoteEvent::controlProgram) // (round 165c: a VFX Sequencer selects its sequence, plugins their preset)
    {
        m[0] = 0xC0, m[1] = (std::uint8_t) std::clamp (std::lround (value * 127.0f), 0L, 127L);
        size = 2;
    }
    else if (e.key >= 0 && e.key < 128)
        m[0] = 0xB0, m[1] = (std::uint8_t) e.key, m[2] = (std::uint8_t) std::clamp (std::lround (value * 127.0f), 0L, 127L);
    else
        return;

    if (e.source != 0) // (round 190jl: a MIDI Out channel does not send a device's own knobs back to it)
        instrument->setNoteSource (e.source);
    instrument->midiMessage (m, size);
    if (e.source != 0)
        instrument->setNoteSource (0);
    if (e.key == NoteEvent::controlPitchBend)
    {
        const auto range = (std::size_t) e.channel < state.song.channels.size() ? state.song.channels[(std::size_t) e.channel].misc.pitchRange : 2;
        instrument->pitchBend (std::clamp (value, -1.0f, 1.0f) * (float) std::max (0, range));
        // (round 173d: an FL-native engine follows the wheel through the channel's pitch; tell it now, so that a note
        // started before the next chunk anchors the same pitch it is tuned to)
        if (const auto& ch = state.song.channels; (std::size_t) e.channel < ch.size())
        {
            const auto& c = ch[(std::size_t) e.channel];
            instrument->setChannelPitchNow (channelKnobCents (state, e.channel), c.misc.fineTune + (c.misc.mainPitch ? masterPitchNow (state) : 0.0f) + instrument->wheelCents());
        }
    }
    else if (e.key < 128)
        instrument->controlChange (e.key, std::clamp (value, 0.0f, 1.0f));

    // a MIDI Out channel: the plugins on its port get it on its MIDI channel
    if (state.hasMidiRoutes && (std::size_t) e.channel < state.midiTargets.size())
        for (const auto t : state.midiTargets[(std::size_t) e.channel])
            if (t >= 0 && t < (int) state.instruments.size() && state.instruments[(std::size_t) t] != nullptr)
            {
                std::uint8_t routed[3] { (std::uint8_t) ((m[0] & 0xF0) | (state.midiOutChannel[(std::size_t) e.channel] & 15)), m[1], m[2] };
                state.instruments[(std::size_t) t]->midiMessage (routed, size);
            }
}

void RackRenderer::expandLayers (const RackState& state) noexcept
{
    const auto& channels = state.song.channels;
    const auto count = events.size();
    auto added = false;
    for (int i = 0; i < count; ++i)
    {
        const auto e = events[i];
        if (e.channel < 0 || e.channel >= (int) channels.size() || e.channel >= maxChannels)
            continue;
        const auto& l = channels[(std::size_t) e.channel];
        if (l.instrument != InstrumentKind::layer || l.layer.children.empty())
            continue;
        const auto key = std::clamp (e.key, 0, 127);
        auto* picked = layerPick.empty() ? nullptr : &layerPick[(std::size_t) e.channel * 128 + (std::size_t) key];
        auto child = e;
        child.pan = std::clamp (e.pan + l.pan, -1.0f, 1.0f);
        child.cents = e.cents + layer::pitchCents (l);
        const auto one = l.layer.random || l.layer.sequential;

        if (e.type == NoteEvent::Type::on)
        {
            if (l.muted)
                continue;
            std::array<layer::Pick, 64> picks;
            const auto n = layer::pick (l, channels, key, layerRandom, layerTurn[(std::size_t) e.channel], picks.data(), (int) picks.size());
            if (one && picked != nullptr)
                *picked = (std::int16_t) (n > 0 ? picks[0].child : -1);
            const auto level = layer::levelGain (l);
            for (int k = 0; k < n; ++k)
            {
                child.channel = picks[(std::size_t) k].child;
                child.gain = e.gain * level * picks[(std::size_t) k].gain;
                events.add (child);
                added = true;
            }
        }
        else if (e.type == NoteEvent::Type::off && one)
        {
            if (picked != nullptr && *picked >= 0)
            {
                child.channel = *picked;
                *picked = -1;
                events.add (child);
                added = true;
            }
        }
        else if (e.type == NoteEvent::Type::off || e.type == NoteEvent::Type::slide || e.type == NoteEvent::Type::choke)
            for (const auto c : l.layer.children)
                if (c >= 0 && c < (int) channels.size() && c != e.channel && channels[(std::size_t) c].instrument != InstrumentKind::layer)
                {
                    child.channel = c;
                    events.add (child);
                    added = true;
                }
    }
    if (added)
        events.sortByOffset();
}

bool RackRenderer::routesLiveNotes (const RackState& state, int channel) const noexcept
{
    const auto c = (std::size_t) channel;
    if (channel < 0 || c >= state.song.channels.size())
        return false;
    if (state.song.channels[c].instrument == InstrumentKind::layer) // (its children play the note: round 164)
        return true;
    const auto& misc = state.song.channels[c].misc;
    return (c < state.arpeggiators.size() && state.arpeggiators[c] != nullptr) || (c < state.echoes.size() && state.echoes[c] != nullptr)
           || misc.key.pan != 0.0f || misc.velocity.pan != 0.0f
           || (misc.addToKey && misc.rootNote != 60 && state.song.channels[c].instrument != InstrumentKind::sampler)
           || (c < state.vfxPort.size() && state.vfxPort[c] >= 0) // (a VFX channel's processor takes them in the chunk)
           || velfx::active (state.song.channels[c].velocityFx); // (round 191k-7: its Velocity slot changes them there)
}

void RackRenderer::applyVelocityFx (const RackState& state) noexcept
{
    const auto& channels = state.song.channels;
    int kept = 0;
    for (int i = 0; i < events.size(); ++i)
    {
        auto e = events[i];
        if ((e.type == NoteEvent::Type::on || e.type == NoteEvent::Type::off) && e.channel >= 0 && (std::size_t) e.channel < channels.size()
            && e.key >= 0 && e.key < 128 && e.port < 0)
        {
            const auto& c = channels[(std::size_t) e.channel];
            if (velfx::active (c.velocityFx) && c.instrument != InstrumentKind::audioClip)
            {
                auto& rng = velocityRng[(std::size_t) std::min (e.channel, maxChannels - 1)];
                if (e.type == NoteEvent::Type::on && velfx::mapsNoteOn (c.velocityFx) && ! velfx::map (c.velocityFx, e.velocity, rng))
                    continue; // Gate
                if (e.type == NoteEvent::Type::off && velfx::mapsRelease (c.velocityFx))
                    velfx::map (c.velocityFx, e.release, rng, true);
            }
        }
        events.at (kept++) = e;
    }
    events.resize (kept);
}

void RackRenderer::runVfxChannels (const RackState& state, bool playing, int numSamples) noexcept
{
    vfx::Transport transport;
    transport.sampleRate = sampleRate;
    transport.bpm = chunkTps * sampleRate * 60.0 / (double) ppq; // (the tempo at this chunk)
    transport.ticks = chunkStartTick; // (stopped: the live clock, as the arpeggiator)
    transport.playing = playing;
    for (const auto c : state.vfxChannels)
    {
        if ((std::size_t) c >= state.instruments.size() || state.instruments[(std::size_t) c] == nullptr || foreignChannel (c))
            continue;
        auto* processor = state.instruments[(std::size_t) c]->noteProcessor();
        if (processor == nullptr)
            continue;
        vfxIn->clear();
        vfxOut->clear();
        const auto count = events.size();
        for (int k = 0; k < count; ++k)
        {
            auto& e = events.at (k);
            if (e.channel != c || e.port != -1)
                continue;
            if (e.type == NoteEvent::Type::on || e.type == NoteEvent::Type::off)
            {
                vfx::Event in;
                in.type = e.type == NoteEvent::Type::on ? vfx::Event::Type::on : vfx::Event::Type::off;
                in.offset = e.sampleOffset;
                in.voice.key = e.key;
                in.voice.velocity = e.velocity;
                in.voice.pan = e.pan;
                in.voice.cents = e.cents;
                in.voice.modX = e.modX;
                in.voice.modY = e.modY;
                in.voice.release = e.release;
                in.voice.colour = e.colour & 15;
                in.voice.porta = e.porta;
                in.id = vfx::inputId (e.key, in.voice.colour);
                vfxIn->add (in);
            }
            e.port = -2; // (taken by the processor)
        }
        processor->process (vfxIn->size() > 0 ? &(*vfxIn)[0] : nullptr, vfxIn->size(), numSamples, transport, *vfxOut);
        const auto port = state.vfxPort[(std::size_t) c];
        for (int k = 0; k < vfxOut->size(); ++k)
        {
            const auto& o = (*vfxOut)[k];
            if (o.type == vfx::Event::Type::program) // (a VFX Sequencer passing a program change on: the plugins on its port)
            {
                if ((std::size_t) c < state.midiTargets.size())
                    for (const auto t : state.midiTargets[(std::size_t) c])
                        if (t >= 0 && t < (int) state.instruments.size() && state.instruments[(std::size_t) t] != nullptr)
                        {
                            const std::uint8_t m[2] { 0xC0, (std::uint8_t) std::clamp ((int) o.value, 0, 127) };
                            state.instruments[(std::size_t) t]->midiMessage (m, 2);
                        }
                continue;
            }
            if (port + o.output >= patchMidiPorts)
                continue;
            NoteEvent e;
            e.type = o.type == vfx::Event::Type::on ? NoteEvent::Type::on : o.type == vfx::Event::Type::off ? NoteEvent::Type::off : NoteEvent::Type::voiceProp;
            e.prop = (std::uint8_t) o.prop;
            if (e.type == NoteEvent::Type::voiceProp) // (round 165c: the voice's property over time, on its port too)
            {
                e.velocity = o.value;
                e.channel = c;
                e.sampleOffset = std::clamp (o.offset, 0, std::max (0, numSamples - 1));
                e.key = o.voice.key;
                e.colour = (std::int8_t) (o.voice.colour & 15);
                e.port = (std::int16_t) (port + o.output);
                events.add (e);
                continue;
            }
            e.channel = c;
            e.sampleOffset = std::clamp (o.offset, 0, std::max (0, numSamples - 1));
            e.key = o.voice.key;
            e.velocity = o.voice.velocity;
            e.pan = o.voice.pan;
            e.cents = o.voice.cents;
            e.modX = o.voice.modX;
            e.modY = o.voice.modY;
            e.release = o.voice.release;
            e.colour = (std::int8_t) (o.voice.colour & 15);
            e.porta = o.voice.porta;
            e.port = (std::int16_t) (port + o.output);
            events.add (e);
        }
    }
    events.sortByOffset();
}

namespace
{
// Round 190ge: a chunk with almost nothing to do runs on the audio thread alone (see processChunk). The previous chunk's
// wall time on this thread (one renderer per audio thread; only a heuristic: the samples are the same either way)
thread_local std::uint64_t lastChunkNs = ~std::uint64_t (0);
constexpr std::uint64_t lightChunkNs = 60000; // 60 µs (about 1 % of a 256-sample block at 44.1 kHz)
// A7 (round 190gq): below this much work a chunk runs on the calling thread alone (190ge measured the hand-offs of 3
// workers at 64 samples at ~110 µs of CPU per block in a light project), a mixer layer below layerSerialNs too, and the
// channel pass hands out clusters of about clusterWorkNs
constexpr std::uint64_t serialWorkNs = 150000, layerSerialNs = 30000, clusterWorkNs = 20000;
constexpr double parallelShare = 0.6; // (round 190gq, REA 190hc: a snapshot that guessed "serial" goes parallel past this)
// LYNX_A7=0: the round 190ge dispatch (A/B measurements with one build, as LYNX_TASKGRAPH)
bool adaptiveThreads() noexcept
{
    static const bool on = [] { const char* e = std::getenv ("LYNX_A7"); return e == nullptr || std::atoi (e) != 0; }();
    return on;
}
} // namespace

void RackRenderer::processChunk (const RackState& state, bool playing, double startTick, int numSamples,
                                 float* left, float* right, MeterBank* meters, bool continuing) noexcept
{
    const auto chunkStartNs = workers != nullptr ? ProcessTimes::now() : 0;
    chunkPrelude (state, playing, startTick, numSamples, continuing);
    if (subCount > 0) // (round 190zu-A)
        keepSubStart (state);
    auto* const pool = chunkSchedule (state, numSamples, events.size());
    chunkUnits (state, playing, numSamples, meters);
    chunkMaster (state, numSamples, left, right, meters, pool, chunkStartNs);
}

// (round 190kz: processChunk's parts, in its order; processBatched runs them piece by piece around one round)
void RackRenderer::chunkPrelude (const RackState& state, bool playing, double startTick, int numSamples, bool continuing) noexcept
{
    chunkTick = startTick;
    chunkPlaying = playing;
    // round 190zj (D7): a new transport serial when what renderChannel hands the instruments changes (playing: every
    // chunk); unique across renderers (one counter), so an instrument rendered by either compares serials only
    {
        const auto songTempo = state.tempoMap || tempoOverride > 0.0 || playSpeed != 1.0 ? bpm : 0.0;
        const auto songPpq = state.song.flAutomationPpq > 0 ? state.song.flAutomationPpq : 96;
        if (playing || ! (startTick == transportAt) || songTempo != transportTempo || songPpq != transportPpq)
        {
            transportAt = startTick, transportTempo = songTempo, transportPpq = songPpq;
            transportSerial = nextTransportSerial.fetch_add (1, std::memory_order_relaxed) + 1;
        }
    }
    if (const auto sleeping = sleepNow(); sleeping != sleptLast) // (round 190ts: a stop starts the slots' stopped-sleep counts again)
    {
        stopSerial += sleeping ? 1u : 0u;
        sleptLast = sleeping;
    }
    latencyTransport = playing && latencytransport::enabled(); // (issue #356; stopped: nothing to shift)
    const auto playedBefore = releaseWasPlaying; // (issue #356: this renderer's own last chunk played)
    // FL: playback starting puts every control the user moved back under its automation (issue #125)
    if (playing && ! releaseWasPlaying && anyReleased.load (std::memory_order_relaxed) && ! keepReleasedOnPlay.load (std::memory_order_relaxed))
    {
        for (auto& w : released)
            w.store (0, std::memory_order_relaxed);
        anyReleased.store (false, std::memory_order_relaxed);
    }
    releaseWasPlaying = playing;
    updatePdcBypass (state, playing);
    const auto& song = state.song;
    const auto tracks = std::max<int> (1, (int) song.mixer.size());

    if (! state.modRoutes.empty()) // round 177b (before the automation applies the plugin-side parameters)
        updateModulators (state, playing ? startTick : liveTick, numSamples);
    // (a hair later: a chunk that starts on a pattern event's sample takes its value; round 190gh: a piece that goes on
    // from the previous block keeps the values it began with, as in an export)
    if (state.hasAutomation && ! continuing)
        updateAutomation (state, startTick + 1.0e-6);

    chunkTps = ticksPerSample (bpm, sampleRate);
    // (round 190gi: renderChannel hands the clip envelope table on while the song has one, and once after it is gone)
    clipEnvTableShown = clipEnvTableWas;
    clipEnvTableWas = ! song.clipEnvelopes.empty();
    chunkStartTick = playing ? startTick : liveTick; // stopped: live notes' arpeggios run on their own clock
    if (! playing)
        liveTick += numSamples * chunkTps;

    // hosted plugins read the transport from here (PluginHost's play head)
    {
        auto& timeline = hostTimeline();
        // (round 190us: live playback tells them how its transport runs: on past the song's end with nothing arranged
        // — round 190uq —, in the Clip-launch layout, while recording linearly or bouncing; an export as always)
        HostRun run;
        if (liveInput != nullptr && song.mode == PlayMode::song)
        {
            run.live = true;
            run.noLoopRegion = playFlags.throughRegion;
            run.runsOn = playFlags.linear || (! song.loopPlays() && ! songwrap::arranged (song));
        }
        else if (liveInput != nullptr)
            run.range = patternrange::unpack (playFlags.patternRange); // (round 192e: the Piano roll's time selection)
        const auto position = hostPositionTick (song, startTick, state.schedule.songLength, run);
        // (issue #356: the position went back since this renderer's playback started, a wrap; HostTimeline::tickLate. Not
        // the timeline's own "playing": another renderer, an export's, may have left it set)
        timeline.passedWrap.store (playing && playedBefore
                                       && (timeline.passedWrap.load (std::memory_order_relaxed) || position < timeline.tick.load (std::memory_order_relaxed)),
                                   std::memory_order_relaxed);
        timeline.tick.store (position, std::memory_order_relaxed);
        const auto wrap = playing ? hostPositionWrap (song, state.schedule.songLength, run) : HostPositionWrap {}; // (issue #199)
        timeline.wrapAt.store (wrap.at, std::memory_order_relaxed);
        timeline.wrapTo.store (wrap.to, std::memory_order_relaxed);
        timeline.bpm.store (bpm, std::memory_order_relaxed);
        timeline.sampleRate.store (sampleRate, std::memory_order_relaxed);
        timeline.beatsPerBar.store (std::max (1, song.beatsPerBar), std::memory_order_relaxed);
        timeline.beatUnit.store (meterUnit (song.beatUnit), std::memory_order_relaxed);
        timeline.playing.store (playing, std::memory_order_relaxed);
        timeline.looping.store (hostLooping (song, run), std::memory_order_relaxed);
        timeline.loopStart.store ((double) (run.range.active() ? run.range.from : song.loopStart), std::memory_order_relaxed);
        timeline.loopEnd.store ((double) (run.range.active() ? run.range.to : song.loopEnd), std::memory_order_relaxed);
        timeline.ticksPerSample.store (playing ? chunkTps : 0.0, std::memory_order_relaxed);
        timeline.chunk.fetch_add (1, std::memory_order_relaxed);
    }
    // round 190jg: the automation's changes inside this chunk for hosted CLAP / VST3 plugins (after the chunk count moved:
    // they belong to the blocks of this chunk)
    if (state.hasAutomation && playing)
    {
        // (round 191a: a piece of RackState::unitSplit's law with a hosted plugin's value moving: its changes on the export's
        // grid per sub-range — also with no point inside the piece, where the old law's piece was the cell itself)
        if (subPiece && state.splitHosted) [[unlikely]]
            queueTimedParts (state, startTick, numSamples, continuing);
        else
            queueTimedPluginParams (state, startTick, numSamples, continuing);
    }
    subPiece = false;

    // every insert's buffer starts the chunk as zeros (round 190gp: marked, not stored: trackBuffer stores them when the
    // insert is first written or worked on; an insert nobody feeds, whose effects are smart-disabled, never is)
    trackSamples = numSamples;
    std::memset (trackUnwritten.data(), 1, (std::size_t) std::min (tracks, (int) trackUnwritten.size()));

    events.clear();

    const auto songPlaying = playing && song.mode == PlayMode::song;
    // round 190pm (P19): Fill for the notes' Conditions — live playback only (renders and exports play with it off)
    const auto fill = liveInput != nullptr && chance::fillSwitch().load (std::memory_order_relaxed);
    // The launchers: Performance mode's clips (round 165m) and the clip grid (round 181a). Without either, this is the
    // one test a block makes for them, the one Performance mode always made.
    if (songPlaying && (state.launchers || launchersRunning))
    {
        launchersRunning = true;
        const auto tps = ticksPerSample (bpm, sampleRate);
        const auto wrap = ! playFlags.linear;
        if (state.clipLauncher != nullptr)
        {
            if (runningLauncher == nullptr)
                state.clipLauncher->clock = startTick;
            runningLauncher = state.clipLauncher;
            launcher::playBlock (*state.clipLauncher, song, *song.clipGrid, state.gridIndex, startTick, numSamples, tps, events, resumeAudio,
                                 &state.schedule, wrap, chaseNotes, *scheduledNotes, fill);
            if (followMutes && ! resumeAudio) // (issue #446: the Playlist's clips around the launched ones)
                followMutesNow (state, startTick, tps, wrap, &state.clipLauncher->player.taken());
            if (resumeRestretched && ! resumeAudio) // (round 190un: a channel built anew from its new stretch while its clips play)
                launcher::resumeAudio (*state.clipLauncher, song, state.restretched, state.clipLauncher->clock - numSamples * tps, startTick, numSamples,
                                       tps, events, &state.schedule, wrap);
        }
        else
        {
            if (runningLauncher != nullptr)
            {
                runningLauncher->player.stopAll (runningLauncher);
                runningLauncher = nullptr;
            }
            scheduleSong (song, startTick, numSamples, tps, events, resumeAudio, &state.schedule, wrap, chaseNotes, fill);
            if (resumeRestretched && ! resumeAudio) // (round 190un)
                scheduleResumedAudio (song, state.restretched, startTick, numSamples, tps, events, &state.schedule, wrap);
            if (followMutes && ! resumeAudio) // (issue #446)
                followMutesNow (state, startTick, tps, wrap, nullptr);
        }
        // Performance mode (round 165m): the launched clips, on the Player's steady clock (the transport's ticks from
        // where playback started, never wrapping with the song loop)
        if (! state.performanceZone.empty() || perfRunning)
        {
            if (! perfRunning)
                perfClock = startTick;
            perfRunning = true;
            perfPlayer.process (song, state.performanceZone, perfLive, perfClock, startTick, numSamples * tps, true);
            schedulePerformance (song, perfPlayer, perfClock, numSamples, tps, events, &state.schedule, fill);
            perfClock += numSamples * tps;
        }
        else if (perfLive != nullptr)
        {
            perf::Command c;
            while (perfLive->commands.pop (c)) {} // nothing launches without a zone
        }
    }
    else
    {
        if (songPlaying)
        {
            const auto wrap = ! playFlags.linear;
            scheduleSong (song, startTick, numSamples, ticksPerSample (bpm, sampleRate), events, resumeAudio, &state.schedule, wrap, chaseNotes, fill);
            if (resumeRestretched && ! resumeAudio) // (round 190un: a channel built anew from its new stretch while its clips play)
                scheduleResumedAudio (song, state.restretched, startTick, numSamples, ticksPerSample (bpm, sampleRate), events, &state.schedule, wrap);
            if (followMutes && ! resumeAudio) // (issue #446)
                followMutesNow (state, startTick, ticksPerSample (bpm, sampleRate), wrap, nullptr);
        }
        if (launchersRunning || (perfLive != nullptr && perfLive->anyPlaying.load (std::memory_order_relaxed)))
        {
            perfPlayer.process (song, state.performanceZone, perfLive, perfClock, startTick, 0.0, false);
            perfRunning = false;
            launchersRunning = false;
            if (runningLauncher != nullptr)
            {
                if (song.clipGrid)
                    runningLauncher->player.recordStop (*song.clipGrid, state.gridIndex, runningLauncher);
                runningLauncher->player.stopAll (runningLauncher, song.clipGrid && song.clipGrid->backOnStop);
                runningLauncher = nullptr;
            }
        }
        else if (perfLive != nullptr)
        {
            perf::Command c;
            while (perfLive->commands.pop (c)) {} // nothing launches while stopped or in Pattern mode
        }
    }

    if (! songPlaying && playing && ! song.patterns.empty())
    {
        const auto patternIndex = std::clamp (song.currentPattern, 0, (int) song.patterns.size() - 1);
        const auto& pattern = song.patterns[(std::size_t) patternIndex];
        schedulePatternLoop (pattern, patternrange::period (song, patternrange::unpack (playFlags.patternRange)), startTick, numSamples,
                             ticksPerSample (bpm, sampleRate), events, scheduledSwing (song.swing, song.swingEighths), &song.channels.vec(), chaseNotes,
                             playFlags.patternOrigin, song.chanceSeed, fill);
    }

    // issue #493 (round 190xm): after an edit of the Playlist's audio clips, the clips in progress no voice plays go on
    // and the voices of clips cut short behind the play head end
    if (followClips)
    {
        followClips = false;
        if (songPlaying && ! resumeAudio && ! state.launchers && ! launchersRunning)
            followClipsNow (state, startTick, ticksPerSample (bpm, sampleRate));
    }

    // each started note ends where it was going to, whatever was edited meanwhile (FL, round 169d)
    if (playing)
        scheduledNotes->process (events, numSamples, ticksPerSample (bpm, sampleRate));

    // FL's wrapper "Output port" (round 149): the notes a plugin sent out in the previous chunk play the plugins on
    // that port, at this chunk's start
    if (state.hasMidiOutputs)
    {
        std::array<Instrument::MidiOutNote, 128> notes;
        for (std::size_t c = 0; c < state.midiOutTargets.size() && c < state.instruments.size(); ++c)
        {
            if (state.midiOutTargets[c].empty() || foreignChannel ((int) c))
                continue;
            const auto count = state.instruments[c]->takeMidiOutput (notes.data(), (int) notes.size());
            for (int k = 0; k < count; ++k)
                for (const auto t : state.midiOutTargets[c])
                {
                    NoteEvent e;
                    e.type = notes[(std::size_t) k].velocity > 0.0f ? NoteEvent::Type::on : NoteEvent::Type::off;
                    e.channel = t;
                    e.key = notes[(std::size_t) k].key;
                    e.velocity = notes[(std::size_t) k].velocity;
                    e.sampleOffset = 0;
                    events.add (e);
                }
        }
        events.sortByOffset();
    }

    // generator Patchers' VFX nodes cabled to "To LYNX" MIDI ports (round 165c): what they played in the previous
    // chunk goes out on those ports at this chunk's start (as a VFX channel's outputs do)
    if (! state.portEventChannels.empty())
    {
        std::array<Instrument::PortEvent, 128> sent;
        auto added = false;
        for (const auto c : state.portEventChannels)
        {
            if ((std::size_t) c >= state.instruments.size() || state.instruments[(std::size_t) c] == nullptr || foreignChannel (c))
                continue;
            const auto count = state.instruments[(std::size_t) c]->takePortEvents (sent.data(), (int) sent.size());
            for (int k = 0; k < count; ++k)
            {
                const auto& p = sent[(std::size_t) k];
                NoteEvent e;
                e.type = p.prop >= 0 ? NoteEvent::Type::voiceProp : p.value > 0.0f ? NoteEvent::Type::on : NoteEvent::Type::off;
                e.channel = c;
                e.key = p.key;
                e.velocity = p.value;
                e.prop = (std::uint8_t) std::max (0, p.prop);
                e.pan = p.pan;
                e.cents = p.cents;
                e.modX = p.modX;
                e.modY = p.modY;
                e.release = p.release;
                e.colour = (std::int8_t) (p.channel & 15);
                e.port = (std::int16_t) p.port;
                // a standalone MIDI Effect Rack (round 183c): its children play the notes, as a Layer's do
                if (const auto* rk = (std::size_t) c < state.song.channels.size() ? rack::rackOf (state.song.channels[(std::size_t) c].patcher) : nullptr;
                    rk != nullptr && rk->kind == RackDoc::Kind::midiEffect)
                {
                    for (const auto child : rk->children)
                        if (const auto* childRack = child >= 0 && child < (int) state.song.channels.size() ? rack::rackOf (state.song.channels[(std::size_t) child].patcher) : nullptr;
                            child >= 0 && child < (int) state.song.channels.size() && child != c
                            && (childRack == nullptr || childRack->kind != RackDoc::Kind::midiEffect)) // (no MIDI rack to MIDI rack loops)
                        {
                            auto toChild = e;
                            toChild.channel = child;
                            toChild.port = -1;
                            events.add (toChild);
                            added = true;
                        }
                    continue;
                }
                events.add (e);
                added = true;
            }
        }
        if (added)
            events.sortByOffset();
    }

    // Dashboards (round 165, FL's Dashboard): the MIDI their controls and patch send reaches the plugins on their port
    for (const auto c : state.dashboardChannels)
    {
        if ((std::size_t) c >= state.instruments.size() || state.instruments[(std::size_t) c] == nullptr || foreignChannel (c))
            continue;
        std::array<std::uint32_t, midiout::maxResetMessages + 8> sent; // (a MIDI Out's reset: every active control at once)
        const auto count = state.instruments[(std::size_t) c]->takeMidiMessages (sent.data(), (int) sent.size());
        // round 190jl: a MIDI Out's knobs, patch, bank, pan / volume / pitch to the hardware outputs on its port too
        if (count > 0 && c < maxChannels && (hwMidiOn[(std::size_t) c] & 1) != 0 && (std::size_t) c < state.hardwareMidiPort.size())
            for (int k = 0; k < count; ++k)
            {
                const auto m = sent[(std::size_t) k];
                const std::uint8_t bytes[3] { (std::uint8_t) (m & 0xff), (std::uint8_t) ((m >> 8) & 127), (std::uint8_t) ((m >> 16) & 127) };
                addHardwareMidi (liveInputOffset, state.hardwareMidiPort[(std::size_t) c], bytes, (bytes[0] & 0xE0) == 0xC0 ? 2 : 3, 0);
            }
        if (count <= 0 || (std::size_t) c >= state.midiTargets.size())
            continue;
        for (int k = 0; k < count; ++k)
        {
            const auto m = sent[(std::size_t) k];
            const std::uint8_t bytes[3] { (std::uint8_t) (m & 0xff), (std::uint8_t) ((m >> 8) & 127), (std::uint8_t) ((m >> 16) & 127) };
            const auto size = (bytes[0] & 0xE0) == 0xC0 ? 2 : 3; // (program change, channel pressure: one data byte)
            for (const auto t : state.midiTargets[(std::size_t) c])
                if (t >= 0 && t < (int) state.instruments.size() && state.instruments[(std::size_t) t] != nullptr)
                    state.instruments[(std::size_t) t]->midiMessage (bytes, size);
        }
    }

    // live-played notes routed through their channel's note path (round 149)
    if (liveRoutedCount > 0)
    {
        for (int k = 0; k < liveRoutedCount; ++k)
            events.add (liveRouted[(std::size_t) k]);
        liveRoutedCount = 0;
        events.sortByOffset();
    }

    // round 191k-7: the Velocity slots change their channels' notes (the song's, the pattern's and the live ones routed above)
    if (state.hasVelocityFx)
        applyVelocityFx (state);

    // Layer channels play their children (round 164)
    if (state.hasLayers)
        expandLayers (state);
    // VFX channels (round 164b): their processors turn their notes into what they send on their ports
    if (! state.vfxChannels.empty())
        runVfxChannels (state, playing, numSamples);

    // cut groups: each note of a channel "cuts" the channels linked to it, at the same sample
    if (state.hasCutGroups)
    {
        const auto count = events.size();

        for (int i = 0; i < count; ++i)
        {
            const auto e = events[i];

            if (e.channel < 0 || e.channel >= (int) state.cutTargets.size())
                continue;
            // (round 190fe: an FL Studio Mobile pad of a lane that holds its notes cuts at the note's end as well)
            if (e.type != NoteEvent::Type::on
                && ! (e.type == NoteEvent::Type::off && (std::size_t) e.channel < song.channels.size() && song.channels[(std::size_t) e.channel].cutAtNoteEnd))
                continue;

            for (auto target : state.cutTargets[(std::size_t) e.channel])
            {
                NoteEvent choke;
                choke.type = NoteEvent::Type::choke;
                choke.channel = target;
                choke.sampleOffset = e.sampleOffset;
                events.add (choke);
            }
        }

        events.sortByOffset();
    }

    // MIDI to the mixer-slot Patchers that take a MIDI port (round 162): at its sample (round 164f)
    if (state.hasEffectMidiRoutes)
        for (int k = 0; k < events.size(); ++k)
            deliverToEffects (state, events[k]);
}

WorkerPool* RackRenderer::chunkSchedule (const RackState& state, int numSamples, int eventCount) noexcept
{
    const auto& song = state.song;
    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    // Round 190ge: no note or event in this chunk, no live input, and the last one took under 60 µs (an idle project:
    // the channels idle, the effects smart-disabled): the workers stay asleep. Waking them per chunk cost an idle
    // project with 3 workers ~15 % of a core at 64 samples, ten times the work itself. Serial and parallel give the
    // same samples (the task graph and the layers only change who computes what); the next note runs in parallel.
    auto* const pool = workers;
    if (pool != nullptr && eventCount == 0 && lastChunkNs < lightChunkNs && (liveInput == nullptr || liveInput->numChannels == 0))
        workers = nullptr;
    // A7 (round 190gq): the same when the work the chunk's units did last time comes to less than handing it out costs
    // (waking the workers, their spinning, the last one's wait), and nothing starts in this chunk: a chunk where notes
    // or events start can start voices the last one did not have (measured: Exoplanet's bursts after a quiet chunk ran
    // past their block when this rule took them too). The units' times are measured whenever workers are there, serial
    // or not, so the next chunk decides on fresh numbers.
    // Round 190gq (REA 190hc action 1): whether the work goes to the workers at all is measured too. The snapshot's
    // guess (2+ hosted plugins or 24+ channels) left a set of LYNX's own devices (Live's "Patience", 15 tracks) on one
    // thread at 104-110 % of its deadline with every worker idle: a chunk whose units' work last time would fill most of
    // its real time runs in parallel whatever its plugin and channel counts.
    measureUnits = pool != nullptr && adaptiveThreads();
    parallelChunk = state.parallel;
    if (adaptiveThreads() && workers != nullptr)
    {
        std::uint64_t work = 0;
        const auto channelCount = std::min<int> ({ (int) state.instruments.size(), (int) song.channels.size(), maxChannels });
        for (int c = 0; c < channelCount; ++c)
            work += channelCostNs[(std::size_t) c];
        for (int t = 1; t < tracks && t < maxMixerTracks; ++t)
            work += trackCostNs[(std::size_t) t];
        // (the snapshot's guess, with A7's serial rule below; or, whatever the counts, when the chunk's measured work
        // would take more than parallelShare of its real time on one thread: parallelism pays only near the deadline —
        // measured: Patience at 64 samples, 53 % of a core in small units, cost more CPU and more overruns in parallel)
        const auto chunkNs = sampleRate > 0.0 ? 1.0e9 * numSamples / sampleRate : 0.0;
        parallelChunk = state.parallel || (double) work >= parallelShare * chunkNs;
        lastWorkShareValue = chunkNs > 0.0 ? (double) work / chunkNs : 0.0;
        if (eventCount == 0 && work < serialWorkNs && (liveInput == nullptr || liveInput->numChannels == 0))
            workers = nullptr;
        // round 190kr: as many workers woken as the work needs (WorkerPool::Tuning::helpPercent): ~1 ms of Thief's work in a
        // 2.9 ms chunk woke all five
        if (const auto help = WorkerPool::tuning().helpPercent.load (std::memory_order_relaxed); help > 0 && chunkNs > 0.0)
            pool->setWakeLimit (std::clamp ((int) std::ceil ((double) work / (help * 0.01 * chunkNs)) - 1, 0, pool->workers()));
        else
            pool->setWakeLimit (-1);
    }
    return pool;
}

void RackRenderer::chunkUnits (const RackState& state, bool playing, int numSamples, MeterBank* meters) noexcept
{
    const auto& song = state.song;
    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    // 1) channels, each with its own notes at the exact sample (in parallel when worth it)
    const auto channels = std::min<int> ({ (int) state.instruments.size(), (int) song.channels.size(), maxChannels });
    auto channel = [this, &state, numSamples] (int c) {
        const ScopedHostTimeline timelineScope (ownTimeline); // (a worker runs it: round 190gq)
        const auto timed = times->enabled.load (std::memory_order_relaxed) && c < ProcessTimes::channels;
        if (! timed && ! measureUnits)
        {
            renderChannel (state, c, numSamples);
            return;
        }
        const auto before = ProcessTimes::now();
        renderChannel (state, c, numSamples);
        const auto spent = ProcessTimes::now() - before;
        if (timed)
            times->addCall (true, (std::size_t) c, spent, audioNsOf (numSamples));
        if (measureUnits)
            channelCostNs[(std::size_t) c] = (std::uint32_t) std::min<std::uint64_t> (spent, 0xffffffffu);
    };

    // the task graph (round 165i): channels and inserts by readiness; else the channel pass, then the inserts by layers
    // FL's Settings › Audio › CPU (round 190bx): "Multithreaded generator processing" and "Multithreaded mixer
    // processing". With either off that half runs on the audio thread alone (the layers then: the task graph mixes both).
    const auto threadGenerators = flsettings::options().multithreadGenerators.load (std::memory_order_relaxed);
    const auto threadMixer = flsettings::options().multithreadMixer.load (std::memory_order_relaxed);
    if (! (threadGenerators && threadMixer) || ! runTaskGraph (state, playing, channels, numSamples, meters))
    {
        if (workers != nullptr && parallelChunk && threadGenerators && state.audioThreadChannels.empty())
        {
            // A7: neighbouring light channels go out together, a cluster about worth one hand-off
            auto clusters = 0;
            const auto target = adaptiveThreads() ? clusterWorkNs : 0;
            std::uint64_t sum = target;
            for (int c = 0; c < channels; ++c)
            {
                if (sum >= target)
                {
                    clusterStart[(std::size_t) clusters++] = (std::int16_t) c;
                    sum = 0;
                }
                sum += channelCostNs[(std::size_t) c];
            }
            clusterStart[(std::size_t) clusters] = (std::int16_t) channels;
            auto cluster = [this, &channel] (int k) {
                for (int c = clusterStart[(std::size_t) k]; c < clusterStart[(std::size_t) k + 1]; ++c)
                    channel (c);
            };
            workers->parallelFor (clusters, cluster);
        }
        else if (workers != nullptr && parallelChunk && threadGenerators)
        {
            // "Allow threaded processing" off: those channels on this thread, the rest in parallel
            auto threaded = [&state, &channel, channels] (int i) {
                if (const auto c = state.threadedChannels[(std::size_t) i]; c < channels)
                    channel (c);
            };
            workers->parallelFor ((int) state.threadedChannels.size(), threaded);
            for (const auto c : state.audioThreadChannels)
                if (c < channels)
                    channel (c);
        }
        else
            for (int c = 0; c < channels; ++c)
                channel (c);

        for (int c = 0; c < channels; ++c)
        {
            if (channelSilent[(std::size_t) c])
                continue;
            const auto t = std::clamp (song.channels[(std::size_t) c].mixerTrack, 0, tracks - 1);
            auto* dl = trackBuffer (t, 0);
            auto* dr = trackBuffer (t, 1);
            const auto* sl = channelBuffer (c, 0);
            const auto* sr = channelBuffer (c, 1);

            for (int k = 0; k < numSamples; ++k)
            {
                dl[k] += sl[k];
                dr[k] += sr[k];
            }

            // extra outputs to other inserts (a generator Patcher's, REA_rodada141) (render-ahead: only the renderer that
            // rendered the channel reads them; its targets are on its side, core/RenderAhead.h)
            if ((std::size_t) c < state.instruments.size() && state.instruments[(std::size_t) c] != nullptr && ! foreignChannel (c))
            {
                const auto& instrument = *state.instruments[(std::size_t) c];
                for (int k = 0; k < instrument.auxOutputCount(); ++k)
                {
                    const auto target = instrument.auxOutputTrack (k);
                    const auto* al = instrument.auxOutputData (k, 0);
                    const auto* ar = instrument.auxOutputData (k, 1);
                    if (target < 0 || target >= tracks || al == nullptr || ar == nullptr)
                        continue;
                    auto* tl = trackBuffer (target, 0);
                    auto* tr = trackBuffer (target, 1);
                    for (int x = 0; x < numSamples; ++x)
                    {
                        tl[x] += al[x];
                        tr[x] += ar[x];
                    }
                }
            }
        }

        if (liveInput != nullptr && liveInput->numChannels > 0)
            mixLiveInput (state, playing, numSamples);
        mixMetronome (state, metronomeTarget (state), numSamples);
        mixSideInput (state, sideTrack, numSamples);

        // 2) inserts by layers: within a layer nothing depends on anything else; each track pulls the
        //    outputs of the tracks that send to it (without writing into others' buffers)
        trackActive.fill (0);
        tapActive.fill (0);

        for (std::size_t d = 0; d < state.mixerLayers.size(); ++d)
        {
            const auto split = d < state.audioThreadLayers.size() && ! state.audioThreadLayers[d].empty();
            const auto& layer = split ? state.threadedLayers[d] : state.mixerLayers[d];
            auto track = [this, &state, &layer, numSamples, meters] (int i) {
                const ScopedHostTimeline timelineScope (ownTimeline);
                const auto t = layer[(std::size_t) i];
                if (! measureUnits)
                {
                    processTrack (state, t, numSamples, meters);
                    return;
                }
                const auto before = ProcessTimes::now();
                processTrack (state, t, numSamples, meters);
                if (t >= 0 && t < maxMixerTracks)
                    trackCostNs[(std::size_t) t] = (std::uint32_t) std::min<std::uint64_t> (ProcessTimes::now() - before, 0xffffffffu);
            };
            // A7: a layer whose inserts did less work last time than a hand-off costs runs here
            std::uint64_t layerWork = 0;
            for (const auto t : layer)
                if (t >= 0 && t < maxMixerTracks)
                    layerWork += trackCostNs[(std::size_t) t];

            if (workers != nullptr && parallelChunk && threadMixer && layer.size() > 1 && (layerWork >= layerSerialNs || ! adaptiveThreads()))
                workers->parallelFor ((int) layer.size(), track);
            else
                for (int i = 0; i < (int) layer.size(); ++i)
                    track (i);

            if (split) // inserts with a plugin whose "Allow threaded processing" is off
                for (const auto t : state.audioThreadLayers[d])
                    processTrack (state, t, numSamples, meters);
        }
    }

}

void RackRenderer::chunkMaster (const RackState& state, int numSamples, float* left, float* right, MeterBank* meters, WorkerPool* pool,
                                std::uint64_t chunkStartNs) noexcept
{
    const auto& song = state.song;
    workers = pool;

    // render-ahead (round 190gq): what the live part takes from this one goes out now; the Master is the live part's
    if (split != nullptr)
    {
        if (split->exports && splitBlock != nullptr)
            exportSplit (numSamples);
        ++splitChunk;
        if (foreignTrack (0))
        {
            if (workers != nullptr)
                lastChunkNs = ProcessTimes::now() - chunkStartNs;
            return;
        }
    }

    // 3) Master: inputs, effects, fader. Without a configured mixer, it stays at 0 dB.
    if (renderTaps != nullptr) // round 190gj: what the Master holds before its routes (its own channels)
        copyToRenderTap (0, trackBuffer (0, 0), trackBuffer (0, 1), numSamples);
    pullInputs (state, 0, numSamples);
    if (state.masterChannels > 2 || ! state.bedInputs.empty()) // (issue #289, round 190ya: the N-channel Master)
        pullBedInputs (state, numSamples);
    // round 190to (FL 2026 live check, raw a09: the Master has FL's "Arm disk recording" too, "Record to: <project>_<date>_Master.wav"):
    // the Master's recording taps, at the same "Record" positions as an insert's (processTrack)
    const auto masterTaps = liveInput != nullptr ? liveInput->tappedPoints (0) : 0u;
    auto tapMaster = [&] (RecordSource point, const float* l, const float* r) {
        if ((masterTaps & (1u << (unsigned) point)) != 0)
            liveInput->tap (0, point, l, r, liveInputOffset, numSamples);
    };
    tapMaster (RecordSource::externalAndMixer, trackBuffer (0, 0), trackBuffer (0, 1));
    if (meters != nullptr)
        meters->rollingLog.push (RollingAudioLog::Position::preEffects, trackBuffer (0, 0), trackBuffer (0, 1), numSamples);
    runEffects (state, 0, numSamples);
    tapMaster (RecordSource::postEffects, trackBuffer (0, 0), trackBuffer (0, 1));

    // round 190zu-A: the Master's levels moving inside the piece (RackState::unitSplit): its EQ, record tap and fader per
    // sub-range, each with its grid point's values
    const auto* moving = movingOfTrack (state, 0);
    if (! song.mixer.empty())
    {
        if (moving != nullptr && ! state.mixerEqBound.empty() && state.mixerEqBound[0] != 0)
        {
            auto* const ml = trackBuffer (0, 0);
            auto* const mr = trackBuffer (0, 1);
            forSubRanges (*moving, numSamples, [&] (int from, int m) { applyTrackEq (state, song.mixer[0], 0, song.cleanMixer, ml + from, mr + from, m); });
        }
        else
            applyTrackEq (state, song.mixer[0], 0, song.cleanMixer, trackBuffer (0, 0), trackBuffer (0, 1), numSamples);
    }
    tapMaster (RecordSource::postEq, trackBuffer (0, 0), trackBuffer (0, 1));
    if (meters != nullptr)
        meters->rollingLog.push (RollingAudioLog::Position::postEffects, trackBuffer (0, 0), trackBuffer (0, 1), numSamples);

    MixerMatrix target; // without a mixer: unity
    std::optional<MixerMatrix> mutedLevel; // issue #144: a muted Master's meter shows its level without the mute (FL)
    auto bedGain = 1.0f; // (round 190ya) Master channels 3…: the fader alone (no pan or separation), the mute

    MixerMatrix level; // (round 190zu-A: the fader, pan and separation without the mute)
    const auto levels = [&] () __attribute__ ((always_inline)) {
    if (! song.mixer.empty())
    {
        const auto& master = song.mixer[0];
        const auto fader = liveLevel (state, &LiveLevels::mixerVolume, 0, master.volume);
        const auto knob = liveLevel (state, &LiveLevels::mixerPan, 0, master.pan);
        const auto volume = state.hasAutomation ? automatedLevel (state, state.mixerVolumeAuto[0], fader, 0) : fader;
        const auto pan = state.hasAutomation ? automatedLevel (state, state.mixerPanAuto[0], (knob + 1.0f) * 0.5f, 0) * 2.0f - 1.0f : knob;
        const auto separation = liveLevel (state, &LiveLevels::mixerStereo, 0, master.stereo);
        // round 190zc (a324c5): the separation's automation (FL 0x1FC2); unbound, the knob's value as it was, bit for bit
        const auto stereo = state.hasAutomation && ! state.mixerStereoAuto.empty() && state.mixerStereoAuto[0] >= 0
                                ? automatedLevel (state, state.mixerStereoAuto[0], (separation + 1.0f) * 0.5f, 0) * 2.0f - 1.0f
                                : separation;
        level = memoMatrix (0, master, volume, pan, song.panTriangular, stereo, song.panLawDb); // (round 190zu-C: the dB law; round 191a: memo)
        target = master.muted ? MixerMatrix { 0.0f, 0.0f, 0.0f, 0.0f } : level;
        if (state.masterChannels > 2)
            bedGain = master.muted ? 0.0f : mixerMatrix (master, volume, 0.0f, song.panTriangular, 0.0f).ll;
    }
    };
    levels();
    if (! song.mixer.empty())
    {
        const auto& master = song.mixer[0];
        if (master.muted && meters != nullptr && ! song.mutedInsertsSkip)
            mutedLevel = level;
        // (round 190to) the Master's "Post level and panning" tap: the fader, pan and separation without the mute
        if ((masterTaps & (1u << (unsigned) RecordSource::postLevel)) != 0)
            if (const auto dest = liveInput->tapDestination (0, RecordSource::postLevel, liveInputOffset, numSamples); dest.first != nullptr)
            {
                if (moving != nullptr)
                {
                    auto* const ml = trackBuffer (0, 0);
                    auto* const mr = trackBuffer (0, 1);
                    forSubRanges (*moving, numSamples, [&] (int from, int m) {
                        levels();
                        (void) applyMatrix (ml + from, mr + from, dest.first + from, dest.second + from, m, level, level);
                    });
                    writeSubValues (*moving, 0); // (the piece's own for the meter below)
                    levels();
                }
                else
                    (void) applyMatrix (trackBuffer (0, 0), trackBuffer (0, 1), dest.first, dest.second, numSamples, level, level);
            }
    }

    if (mutedLevel) // (read before the buffers are scaled; nothing is written)
    {
        const auto& m = *mutedLevel;
        const auto* a = trackBuffer (0, 0);
        const auto* b = trackBuffer (0, 1);
        float pl = 0.0f, pr = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            pl = std::max (pl, std::abs (m.ll * a[i] + m.rl * b[i]));
            pr = std::max (pr, std::abs (m.rr * b[i] + m.lr * a[i]));
        }
        meters->accumulate (0, pl, pr);
    }

    if (moving != nullptr) // (round 190zu-A: each sub-range ramps on from where the last one left the gains)
    {
        auto* const ml = trackBuffer (0, 0);
        auto* const mr = trackBuffer (0, 1);
        forSubRanges (*moving, numSamples, [&] (int from, int m) {
            levels();
            lastTrackGain[0] = applyMatrix (ml + from, mr + from, left + from, right + from, m, lastTrackGain[0], target);
        });
    }
    else
        lastTrackGain[0] = applyMatrix (trackBuffer (0, 0), trackBuffer (0, 1), left, right, numSamples, lastTrackGain[0], target);
    // issue #289 (round 190ya): the Master's channels 3… to the device, or folded into its pair; the panels get the fold-down
    std::pair<const float*, const float*> folded { left, right };
    if (state.masterChannels > 2)
        folded = runMasterBed (state, bedGain, left, right, numSamples, meters);
    tapMaster (RecordSource::postTrack, left, right); // (round 190to: what leaves the Master)

    if (meters != nullptr)
    {
        meters->accumulate (0, peakOf (left, numSamples), peakOf (right, numSamples));
        meterPower (meters, 0, left, right, numSamples);
        meters->capture.push (0, folded.first, folded.second, numSamples); // (round 190ya: stereo taps take the fold-down)
        meters->logTap.push (0, folded.first, folded.second, numSamples);
        meters->loudness.push (folded.first, folded.second, numSamples, sampleRate); // (round 190am: one atomic load while it is off)
        meters->scope.push (folded.first, folded.second, numSamples); // (round 190y1: the phase panel; one atomic load while it is off)
        if (chunkPlaying)
            meters->bounceTap.push (0, folded.first, folded.second, numSamples);
    }

    // FL's Current track on the Master (round 190mv: REA 190mv R, the Master selected — or the Current track itself — is its
    // source): what leaves the Master, after its meter
    if (state.currentTrack > 0 && currentSource.load (std::memory_order_relaxed) == 0)
        runCurrentTrack (state, left, right, numSamples, meters);

    if (hwOut != nullptr && ! state.hwRoutes.empty() && hwOut->active.load (std::memory_order_relaxed))
        mixHardwareOutputs (state, numSamples);
    if (workers != nullptr)
        lastChunkNs = ProcessTimes::now() - chunkStartNs;
}

// Issue #289 (round 190ya): Master channel c's buffer (0, 1: the Master's own pair; 2…: bedBuffers), for this chunk
float* RackRenderer::bedBuffer (int channel) noexcept
{
    if (channel < 2)
        return trackBuffer (0, channel);
    if (channel >= surround::maxChannels)
        return nullptr;
    return bedBuffers.data() + (std::size_t) (channel - 2) * (std::size_t) blockCapacity;
}

// 3a) the routes into the Master's channels (MixerTrack::masterChannel, a Surround Panner's sends), with the same PDC
//     lines, levels and automation as pullInputs gives the Master's own routes; channels 3… start from silence
void RackRenderer::pullBedInputs (const RackState& state, int n) noexcept
{
    for (int c = 2; c < state.masterChannels; ++c)
        std::memset (bedBuffer (c), 0, sizeof (float) * (std::size_t) n);
    auto* scratchL = bedBuffers.data() + (std::size_t) (surround::maxChannels - 2) * (std::size_t) blockCapacity;
    auto* scratchR = hwScratch.data();

    for (const auto& bed : state.bedInputs)
    {
        const auto& in = bed.in;
        const auto tap = in.tap >= 0 && in.tap < RackState::maxSendTaps ? in.tap : -1;
        const auto routeAutomation = in.automation >= 0 ? automatedLevel (state, in.automation, std::numeric_limits<float>::quiet_NaN(), in.source)
                                                        : std::numeric_limits<float>::quiet_NaN();
        const auto level = std::isnan (routeAutomation) ? in.level : faderGain (routeAutomation);
        const auto active = tap >= 0 ? tapActive[(std::size_t) tap] != 0 : trackActive[(std::size_t) in.source] == 1;
        const auto& delays = state.sendDelays[(std::size_t) in.source];
        auto* delay = (std::size_t) in.delay < delays.size() ? delays[(std::size_t) in.delay].get() : nullptr;
        if (pdcBypassNow && (tap < 0 || in.pre) && state.bypassWhenIdle[(std::size_t) in.source] != 0)
            delay = nullptr;
        const auto* sl = tap >= 0 ? tapBuffer (tap, 0) : trackInput (in.source, 0);
        const auto* sr = tap >= 0 ? tapBuffer (tap, 1) : trackInput (in.source, 1);

        if (delay != nullptr)
        {
            std::memset (scratchL, 0, sizeof (float) * (std::size_t) n);
            std::memset (scratchR, 0, sizeof (float) * (std::size_t) n);
            delay->mixInto (active ? sl : nullptr, active ? sr : nullptr, level, scratchL, scratchR, n);
        }
        else if (! active)
            continue;
        else
            for (int i = 0; i < n; ++i)
            {
                scratchL[i] = sl[i] * level;
                scratchR[i] = sr[i] * level;
            }
        const auto count = bed.mode == OutputMode::stereo ? 2 : 1;
        if (bed.channel < 0 || bed.channel + count > state.masterChannels)
            continue;
        addToOutput (scratchL, scratchR, bed.mode, bedBuffer (bed.channel), count > 1 ? bedBuffer (bed.channel + 1) : nullptr, n);
    }
}

// 3c) the Master's channels 3… after its fader (see the header)
std::pair<const float*, const float*> RackRenderer::runMasterBed (const RackState& state, float gain, float* left, float* right, int n,
                                                                  MeterBank* meters) noexcept
{
    const auto channels = std::min (state.masterChannels, (int) surround::maxChannels);
    std::array<float*, surround::maxChannels - 2> extra {};
    for (int c = 2; c < channels; ++c)
        extra[(std::size_t) c - 2] = bedBuffer (c);

    // the Master chain's latency (its effects run on channels 1-2 only)
    for (std::size_t p = 0; p < state.bedDelays.size() && 2 * p + 1 < (std::size_t) channels - 2; ++p)
        if (auto* d = state.bedDelays[p].get())
            d->process (extra[2 * p], extra[2 * p + 1], n);

    // the fader's gain, ramped from the last block's
    const auto from = bedGainSet ? lastBedGain : gain;
    lastBedGain = gain;
    bedGainSet = true;
    for (int c = 0; c < channels - 2; ++c)
    {
        auto* x = extra[(std::size_t) c];
        if (from == gain)
        {
            if (gain != 1.0f)
                for (int i = 0; i < n; ++i)
                    x[i] *= gain;
        }
        else
        {
            const auto step = (gain - from) / (float) std::max (1, n);
            for (int i = 0; i < n; ++i)
                x[i] *= from + step * (float) (i + 1);
        }
    }

    if (meters != nullptr)
    {
        std::array<float, surround::maxChannels> peaks {};
        peaks[0] = peakOf (left, n);
        peaks[1] = peakOf (right, n);
        for (int c = 2; c < channels; ++c)
            peaks[(std::size_t) c] = peakOf (extra[(std::size_t) c - 2], n);
        meters->accumulateBed (channels, peaks.data());
    }

    const auto spread = hwOut != nullptr && hwOut->active.load (std::memory_order_relaxed) && ! hwOut->masterFold.load (std::memory_order_relaxed)
                        && state.masterBusFirst >= 0;
    if (! spread)
    {
        surround::foldInto (channels, extra.data(), left, right, n);
        return { left, right };
    }
    for (int c = 2; c < channels; ++c)
        if (auto* bus = hwOut->bus (state.masterBusFirst + c, liveInputOffset, n))
        {
            const auto* x = extra[(std::size_t) c - 2];
            for (int i = 0; i < n; ++i)
                bus[i] += x[i];
        }
    if (meters == nullptr)
        return { left, right };
    // the stereo fold-down for the loudness and phase panels (what a stereo export of the mix holds)
    auto* fl = bedBuffers.data() + (std::size_t) (surround::maxChannels - 2) * (std::size_t) blockCapacity;
    auto* fr = hwScratch.data();
    std::memcpy (fl, left, sizeof (float) * (std::size_t) n);
    std::memcpy (fr, right, sizeof (float) * (std::size_t) n);
    surround::foldInto (channels, extra.data(), fl, fr, n);
    return { fl, fr };
}

// 4) inserts with a hardware output target: their post-fader output (the same signal the Master gets) into the
//    device-channel buses, delayed like the Master's path
void RackRenderer::mixHardwareOutputs (const RackState& state, int n) noexcept
{
    auto* sl = hwScratch.data();
    auto* sr = hwScratch.data() + blockCapacity;

    for (const auto& route : state.hwRoutes)
    {
        const auto t = route.track;
        if (t <= 0 || t >= maxMixerTracks)
            continue;

        const float* l = trackActive[(std::size_t) t] ? trackInput (t, 0) : nullptr;
        const float* r = trackActive[(std::size_t) t] ? trackInput (t, 1) : nullptr;
        const auto bypassed = pdcBypassNow && (std::size_t) t < state.bypassWhenIdle.size() && state.bypassWhenIdle[(std::size_t) t] != 0;

        if (route.delay != nullptr && ! bypassed)
        {
            if (l != nullptr)
            {
                std::copy (l, l + n, sl);
                std::copy (r, r + n, sr);
            }
            else
            {
                std::fill (sl, sl + n, 0.0f);
                std::fill (sr, sr + n, 0.0f);
            }
            route.delay->process (sl, sr, n);
            l = sl;
            r = sr;
        }

        if (l == nullptr)
            continue;
        if (route.cue) // round 190nc: the Cue Volume
            if (const auto g = hwOut->cueGain.load (std::memory_order_relaxed); g != 1.0f)
            {
                for (int i = 0; i < n; ++i) // (in place when the delay already wrote them)
                {
                    sl[i] = l[i] * g;
                    sr[i] = r[i] * g;
                }
                l = sl;
                r = sr;
            }

        const auto [first, count] = outputChannelsOf (route.channel, route.mode);
        auto* a = hwOut->bus (first, liveInputOffset, n);
        auto* b = count > 1 ? hwOut->bus (first + 1, liveInputOffset, n) : nullptr;
        addToOutput (l, r, route.mode, a, b, n);
    }
}

void RackRenderer::mixLiveInput (const RackState& state, bool playing, int n) noexcept
{
    const auto recording = liveInput->recording.load (std::memory_order_relaxed);

    // the Master too (FL's slot panel has its audio input selector; REA round 143): it plays whenever its
    // monitoring is not off (it has no record arm)
    for (int t = 0; t < (int) state.song.mixer.size() && t < maxMixerTracks; ++t)
        mixLiveInputTrack (state, t, recording, playing, n);
}

void RackRenderer::mixLiveInputTrack (const RackState& state, int t, bool recording, bool playing, int n) noexcept
{
    if (t >= (int) state.song.mixer.size() || t >= maxMixerTracks)
        return;
    const auto& track = state.song.mixer[(std::size_t) t];
    const auto [first, count] = inputChannelsOf (track, liveInput->numChannels);

    if (count == 0)
        return;

    const auto* a = liveInput->channel (first, liveInputOffset);
    const auto* b = count > 1 ? liveInput->channel (first + 1, liveInputOffset) : a;

    if (a == nullptr || b == nullptr)
        return;

    liveInput->meters.accumulate (t, peakOf (a, n), peakOf (b, n));

    if (t == 0 ? track.monitor == InputMonitor::off
               : ! inputMonitored (track.monitor, liveInput->armed[(std::size_t) t].load (std::memory_order_relaxed), playing, recording))
        return;
    // issue #468 (round 191m): the loop guard heard the output come back on the input (core/LoopGuard.h): held, as with
    // monitoring off
    if (liveInput->monitorHeld.load (std::memory_order_relaxed))
        return;
    if (first >= 0 && first + count <= 64)
        liveInput->monitoredMask.fetch_or (((count > 1 ? 3ull : 1ull) << first), std::memory_order_relaxed);

    auto* dl = trackBuffer (t, 0);
    auto* dr = trackBuffer (t, 1);

    for (int i = 0; i < n; ++i)
    {
        dl[i] += a[i];
        dr[i] += b[i];
    }
}

void RackRenderer::sumChannelsInto (const RackState& state, int t, int channels, int n) noexcept
{
    if ((std::size_t) t >= state.trackChannels.size())
        return;
    float* dl = nullptr;
    float* dr = nullptr;
    for (const auto c : state.trackChannels[(std::size_t) t])
    {
        if (c >= channels || channelSilent[(std::size_t) c])
            continue;
        if (dl == nullptr) // (round 190gp: the insert's buffer only once a channel sounds into it)
        {
            dl = trackBuffer (t, 0);
            dr = trackBuffer (t, 1);
        }
        const auto* sl = channelBuffer (c, 0);
        const auto* sr = channelBuffer (c, 1);
        for (int k = 0; k < n; ++k)
        {
            dl[k] += sl[k];
            dr[k] += sr[k];
        }
    }
}

// FL's FUN_012c19f0: "When recording or not playing" bypasses while the transport is stopped or recording. Back to
// compensated, those tracks' lines are emptied: they start from silence instead of replaying what they held.
void RackRenderer::updatePdcBypass (const RackState& state, bool playing) noexcept
{
    const auto recording = liveInput != nullptr && liveInput->recording.load (std::memory_order_relaxed);
    pdcBypassNow = state.anyBypassWhenIdle && (! playing || recording);

    if (pdcBypassBefore && ! pdcBypassNow)
    {
        for (std::size_t t = 0; t < state.bypassWhenIdle.size() && t < state.sendDelays.size(); ++t)
            if (state.bypassWhenIdle[t] != 0)
            {
                const auto& sends = state.song.mixer[t].sends;
                const auto plain = std::min (state.sendDelays[t].size(), 1 + sends.size()); // not the Fruity Send taps
                for (std::size_t k = 0; k < plain; ++k)
                    // (render-ahead: a line is run, so emptied, by the renderer of the insert it arrives at)
                    if (state.sendDelays[t][k] != nullptr && ! foreignTrack (k == 0 ? 0 : sends[k - 1].target))
                        state.sendDelays[t][k]->clear();
            }
        for (const auto& route : state.hwRoutes)
            if (route.delay != nullptr && (std::size_t) route.track < state.bypassWhenIdle.size() && state.bypassWhenIdle[(std::size_t) route.track] != 0
                && ! foreignTrack (route.track))
                route.delay->clear();
        // round 190hq: the side inputs from such a source (run by the listening insert's renderer)
        for (std::size_t t = 0; t < state.sideLines.size() && t < state.song.mixer.size(); ++t)
        {
            if (foreignTrack ((int) t))
                continue;
            const auto& slots = state.song.mixer[t].effects;
            for (std::size_t s = 0; s < state.sideLines[t].size() && s < slots.size(); ++s)
            {
                // (no allocation here: the Connections as the state holds them)
                const auto* c = t < state.slotConnections.size() && s < state.slotConnections[t].size() && state.slotConnections[t][s].routed
                                    ? &state.slotConnections[t][s]
                                    : nullptr;
                const std::array<int, 4> sources { slots[s].sidechain, slots[s].sidechain2, c != nullptr ? c->mainSource : -1, c != nullptr ? c->sideSource : -1 };
                for (std::size_t k = 0; k < 4; ++k)
                    if (const auto& line = state.sideLines[t][s][k]; line != nullptr && line->delay != nullptr && sources[k] > 0
                        && (std::size_t) sources[k] < state.bypassWhenIdle.size() && state.bypassWhenIdle[(std::size_t) sources[k]] != 0)
                        line->delay->clear();
            }
        }
    }
    pdcBypassBefore = pdcBypassNow;
}

bool RackRenderer::runTaskGraph (const RackState& state, bool playing, int channels, int n, MeterBank* meters) noexcept
{
    // LYNX_TASKGRAPH=0: the layers only (A/B measurements)
    static const bool enabled = [] { const char* e = std::getenv ("LYNX_TASKGRAPH"); return e == nullptr || std::atoi (e) != 0; }();
    if (! enabled || ! state.graphOk || workers == nullptr || ! parallelChunk || state.graphChannels != channels)
        return false;
    const auto tracks = std::max<int> (1, (int) state.song.mixer.size());
    const auto tasks = channels + tracks - 1;
    if (tasks <= 0 || tasks > graphCapacity || (int) state.graphIndegree.size() != tasks)
        return false;
    // extra outputs of an instrument (a generator Patcher's) go to inserts known only now: the layers then
    for (int c = 0; c < channels; ++c)
        if (state.instruments[(std::size_t) c] != nullptr && state.instruments[(std::size_t) c]->auxOutputCount() > 0)
            return false;

    trackActive.fill (0);
    tapActive.fill (0);
    const auto live = liveInput != nullptr && liveInput->numChannels > 0;
    const auto recording = live && liveInput->recording.load (std::memory_order_relaxed);

    for (int i = 0; i < tasks; ++i)
    {
        graphPending[(std::size_t) i].store (state.graphIndegree[(std::size_t) i], std::memory_order_relaxed);
        graphSlots[(std::size_t) i].store (0, std::memory_order_relaxed);
    }
    auto pushed = 0;
    for (const auto r : state.graphRoots)
        graphSlots[(std::size_t) pushed++].store (r + 1, std::memory_order_relaxed);
    graphPushed.store (pushed, std::memory_order_release); // (the pool publishes its work after this: seq_cst)

    const auto timing = times->enabled.load (std::memory_order_relaxed);
    // round 190kb: the wait for a position's task (WorkerPool::Tuning::waitMode): 0 spin with a yield every 1024
    // pauses (before), 1 bounded spin then sleep until notified, 2 bounded spin then hand the position over — the thread
    // that pushes its task runs it at once itself (no wake-up on the critical path) and this one goes back to the pool
    constexpr int handedOver = -1;
    const auto waitMode = WorkerPool::tuning().waitMode.load (std::memory_order_relaxed);
    const auto handOffSpin = std::chrono::microseconds (WorkerPool::tuning().waitSpinMicros.load (std::memory_order_relaxed));
    auto task = [&] (int position) {
        const ScopedHostTimeline timelineScope (ownTimeline);
        int id = 0;
        auto& slot = graphSlots[(std::size_t) position];
        if (waitMode == 2)
        {
            if ((id = slot.load (std::memory_order_acquire)) == 0)
            {
                const auto start = std::chrono::steady_clock::now();
                auto handed = false;
                for (int spins = 0; (id = slot.load (std::memory_order_acquire)) == 0; ++spins)
                {
                    WorkerPool::relax();
                    if ((spins & 63) == 63 && std::chrono::steady_clock::now() - start > handOffSpin)
                    {
                        auto expected = 0;
                        if (slot.compare_exchange_strong (expected, handedOver, std::memory_order_acq_rel))
                        {
                            handed = true;
                            break;
                        }
                        id = expected; // (its task came at that moment)
                        break;
                    }
                }
                workers->noteWait ((std::uint64_t) std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now() - start).count(), handed);
                if (handed)
                    return;
            }
        }
        else
            // (round 190kb: mode 1, a bounded spin, then sleep until the task pushed into this position wakes it)
            workers->await (position, [&] { return (id = slot.load (std::memory_order_acquire)) != 0; });
        --id;
        // the tasks of handed-over positions this thread runs (pushed by it); more than fit: run in place, recursively
        std::array<int, 32> taken;
        int takenCount = 0;
        auto chain = [&] (int first, auto& self) -> void {
            auto at = first;
        for (;;) // (a serial chain runs here link after link: round 190gq)
        {
        const auto before = timing || measureUnits ? ProcessTimes::now() : 0; // (A7: every task's time, for the next chunk's choice)
        if (at < channels)
        {
            renderChannel (state, at, n);
            const auto spent = ProcessTimes::now() - before;
            if (timing && at < ProcessTimes::channels)
                times->addCall (true, (std::size_t) at, spent, audioNsOf (n));
            if (measureUnits)
                channelCostNs[(std::size_t) at] = (std::uint32_t) std::min<std::uint64_t> (spent, 0xffffffffu);
        }
        else
        {
            const auto t = at - channels + 1;
            sumChannelsInto (state, t, channels, n);
            if (live)
                mixLiveInputTrack (state, t, recording, playing, n);
            mixMetronome (state, t, n);
            mixSideInput (state, t, n);
            processTrack (state, t, n, meters);
            if (measureUnits && t < maxMixerTracks)
                trackCostNs[(std::size_t) t] = (std::uint32_t) std::min<std::uint64_t> (ProcessTimes::now() - before, 0xffffffffu);
        }
        const auto fused = (std::size_t) at < state.graphFused.size() ? state.graphFused[(std::size_t) at] : -1;
        if (fused < 0)
            break;
        at = fused;
        }
        for (auto k = state.graphNextStart[(std::size_t) at]; k < state.graphNextStart[(std::size_t) at + 1]; ++k)
        {
            const auto j = state.graphNext[(std::size_t) k];
            if (graphPending[(std::size_t) j].fetch_sub (1, std::memory_order_acq_rel) == 1)
            {
                const auto pos = graphPushed.fetch_add (1, std::memory_order_acq_rel);
                auto expected = 0;
                if (graphSlots[(std::size_t) pos].compare_exchange_strong (expected, j + 1, std::memory_order_acq_rel))
                    workers->notify (pos);
                else if (takenCount < (int) taken.size()) // (its thread handed the position over: this one runs it)
                    taken[(std::size_t) takenCount++] = j;
                else
                    self (j, self);
            }
        }
        };
        chain (id, chain);
        while (takenCount > 0)
            chain (taken[(std::size_t) --takenCount], chain);
    };
    workers->parallelFor (tasks - state.graphFusedCount, task);

    // the Master's own channels and input (its effects run after, as before)
    sumChannelsInto (state, 0, channels, n);
    if (live)
        mixLiveInputTrack (state, 0, recording, playing, n);
    mixMetronome (state, 0, n);
    return true;
}

// ---- Round 190kz (sched): one task-graph round per device callback ----------------------------------------------------
// A block the loop in process() cuts in pieces (with automation: pieces of 128 on the export's grid of 512, and wherever
// a pattern event falls) ran one worker-pool round per piece: at a device block of 480, about four wake-ups, spins and
// waits for the last task per block, half of the audio CPU on Windows. A batched block runs
//   1. every piece's serial part (chunkPrelude: the automation's values, the transport, the notes and events), in order,
//      each into its own slot of the per-chunk state (PieceValue / PieceArray / PieceEvents, pieceTimelines);
//   2. ONE round of the task graph in which each channel and insert renders its pieces one after another, piece k with
//      slot k's state and its own plugin parameter bindings for that piece (applyUnitParams: what updateAutomation's
//      applyPluginParams did for that unit at that piece), into its buffers at the piece's offset;
//   3. the Master's pieces, in order (chunkMaster), and the last piece's state becomes the renderer's again.
// Every unit gets exactly the calls it got piece by piece before — the same sizes, values and order, its inputs' same
// samples — so the output is the same bit for bit; only what runs at the same time changes (as with the task graph
// itself). It is used only where nothing a piece's serial part does depends on the previous piece's units, or reaches
// a unit outside its own task (batchable): no MIDI a unit sends to the next chunk (wrapper output ports, VFX, Dashboards,
// hardware MIDI, mixer-slot MIDI routes), no live controllers (they read a unit's output), no effect that follows the
// Channel rack's held notes, no sample-accurate plugin parameters, no launchers, no render-ahead split, no PDC "when
// recording or not playing" switch, no generator extra outputs, no binding that reaches another unit; at most maxPieces
// pieces and one mixer buffer of samples. Anything else plays piece by piece as before.
// LYNX_POOL="rounds=chunk" (or rounds=0): one round per piece, as before (A/B); "rounds=block" (1, the default): batched.
namespace
{
bool taskGraphEnabled() noexcept
{
    static const bool enabled = [] { const char* e = std::getenv ("LYNX_TASKGRAPH"); return e == nullptr || std::atoi (e) != 0; }();
    return enabled;
}

void copyTimeline (const HostTimeline& from, HostTimeline& to) noexcept
{
    constexpr auto r = std::memory_order_relaxed;
    to.tick.store (from.tick.load (r), r);
    to.loopStart.store (from.loopStart.load (r), r);
    to.loopEnd.store (from.loopEnd.load (r), r);
    to.looping.store (from.looping.load (r), r);
    to.bpm.store (from.bpm.load (r), r);
    to.sampleRate.store (from.sampleRate.load (r), r);
    to.playing.store (from.playing.load (r), r);
    to.beatsPerBar.store (from.beatsPerBar.load (r), r);
    to.beatUnit.store (from.beatUnit.load (r), r);
    to.ticksPerSample.store (from.ticksPerSample.load (r), r);
    to.wrapAt.store (from.wrapAt.load (r), r);
    to.wrapTo.store (from.wrapTo.load (r), r);
    to.passedWrap.store (from.passedWrap.load (r), r);
    to.dueNs.store (from.dueNs.load (r), r);
    to.chunk.store (from.chunk.load (r), r);
}
} // namespace

bool RackRenderer::buildUnitParams (const RackState& state) noexcept
{
    const auto& song = state.song;
    const auto channels = std::min<int> ({ (int) state.instruments.size(), (int) song.channels.size(), maxChannels });
    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    const auto units = (std::size_t) maxChannels + maxMixerTracks;
    unitParamsBend = unitParamsTimed = unitParamsHeld = false;
    if (unitParamStart.size() < units + 1 || state.pluginParams.size() > unitParams.size())
        return false;
    // each binding's unit, as applyPluginParam reaches it: -1 = it sets nothing, -2 = it reaches another unit (or one
    // that is not rendered as a task): not batched
    auto unitOf = [&] (const RackState::PluginParamBinding& b) noexcept -> int {
        if (b.channel >= 0)
        {
            const auto c = (std::size_t) b.channel;
            if (c < state.midiTargets.size() && midictl::isMidiParam (b.param) && ! state.midiTargets[c].empty())
                return -2; // (a MIDI Out's controls reach the plugins on its port)
            const auto kind = c < song.channels.size() ? song.channels[c].instrument : InstrumentKind::plugin;
            if (midictl::isPitchBend (b.param) && kind != InstrumentKind::plugin && kind != InstrumentKind::midiOut
                && b.channel < (int) state.instruments.size() && b.channel < maxChannels)
            {
                // (applyLiveControl: a Layer's children, a MIDI Out's port)
                if (kind == InstrumentKind::layer || (state.hasMidiRoutes && c < state.midiTargets.size() && ! state.midiTargets[c].empty()))
                    return -2;
                unitParamsBend = true;
                return b.channel < channels ? b.channel : -2;
            }
            if (b.channel >= (int) state.instruments.size())
                return -1;
            if (const auto* instrument = state.instruments[c].get(); instrument != nullptr && instrument->takesTimedParameters())
                unitParamsTimed = true;
            return b.channel < channels ? b.channel : -2;
        }
        if (b.track < 0)
            return -2;
        if (b.track >= (int) state.effects.size() || b.slot < 0 || b.slot >= (int) state.effects[(std::size_t) b.track].size())
            return b.slot < 0 ? -2 : -1;
        if (const auto* effect = state.effects[(std::size_t) b.track][(std::size_t) b.slot].get(); effect != nullptr && effect->takesTimedParameters())
            unitParamsTimed = true;
        return b.track < tracks && b.track < maxMixerTracks ? maxChannels + b.track : -2;
    };
    std::fill (unitParamStart.begin(), unitParamStart.begin() + (std::ptrdiff_t) units + 1, 0);
    for (const auto& b : state.pluginParams)
    {
        const auto u = unitOf (b);
        if (u == -2)
            return false;
        if (u >= 0)
            ++unitParamStart[(std::size_t) u + 1];
    }
    for (std::size_t u = 0; u < units; ++u)
        unitParamStart[u + 1] += unitParamStart[u];
    // (a second pass, in the bindings' order: each unit keeps applyPluginParams' order; unitParamStart[u] moves on to its
    // end as it fills, then back)
    for (std::size_t k = 0; k < state.pluginParams.size(); ++k)
        if (const auto u = unitOf (state.pluginParams[k]); u >= 0)
            unitParams[(std::size_t) unitParamStart[(std::size_t) u]++] = (int) k;
    for (std::size_t u = units; u > 0; --u)
        unitParamStart[u] = unitParamStart[u - 1];
    unitParamStart[0] = 0;
    // the effects that follow the Channel rack's held notes read every channel's at their piece: not batched — a slot
    // whose settings read them, or one that can and has automated parameters (its settings may turn that on mid-block)
    for (std::size_t t = 0; t < state.effects.size() && t < song.mixer.size(); ++t)
        for (std::size_t s = 0; s < state.effects[t].size() && s < song.mixer[t].effects.size(); ++s)
        {
            const auto* effect = state.effects[t][s].get();
            if (effect == nullptr || ! effect->followsHeldNotes())
                continue;
            auto automated = false;
            if (t < state.effectParamAuto.size() && s < state.effectParamAuto[t].size())
                for (const auto a : state.effectParamAuto[t][s])
                    automated = automated || a >= 0;
            for (const auto& b : state.pluginParams)
                automated = automated || (b.channel < 0 && b.track == (int) t && b.slot == (int) s);
            if (automated || effect->followsHeldNotesWith (song.mixer[t].effects[s].params))
                unitParamsHeld = true;
        }
    return true;
}

void RackRenderer::applyUnitParams (const RackState& state, int unit, const Piece& piece) noexcept
{
    if (! piece.params || unit < 0 || (std::size_t) unit + 1 >= unitParamStart.size())
        return;
    for (auto k = unitParamStart[(std::size_t) unit]; k < unitParamStart[(std::size_t) unit + 1]; ++k)
        applyPluginParam (state, (std::size_t) unitParams[(std::size_t) k], piece.paramsFirst, piece.paramsLive);
}

// Round 190lv (sched2): can this state's live controllers be batched (two rounds per block, processBatched)? In the
// per-piece path piece k+1's updateAutomation reads each controller's output after every unit rendered piece k. Batched,
// the source writes it into piece k+1's slot right after it rendered piece k, in round A; round B and the Master read it
// later. That is the same value read at the same point of the source's own calls. It is exact only when nothing else
// reads or writes the slot in a later piece's serial part (the placeholder must stay unseen), and when a round-A unit reads
// only the live values of its own source or of one upstream of it (any other source's pieces can run after the unit's).
// Anything else: piece by piece.
bool RackRenderer::buildLivePlan (const RackState& state) noexcept
{
    const auto& song = state.song;
    const auto channels = std::min<int> ({ (int) state.instruments.size(), (int) song.channels.size(), maxChannels });
    const auto tracks = std::max<int> (1, (int) song.mixer.size());
    const auto tasks = channels + tracks - 1;
    const auto no = [this] (const char* why) noexcept {
        livePlanWhy = why;
        return false;
    };
    if (state.liveAutomations.empty() || tasks <= 0 || tasks > graphCapacity || (int) liveInA.size() < tasks
        || (int) liveSourceStart.size() < tasks + 1 || state.liveAutomations.size() > liveSources.size()
        || (int) state.graphNextStart.size() < tasks + 1 || (int) state.graphFused.size() < tasks)
        return no ("no graph");
    std::array<char, RackState::maxAutomations> live {};
    for (const auto a : state.liveAutomations)
    {
        if (a < 0 || a >= RackState::maxAutomations || (std::size_t) a >= song.automations.size())
            return no ("automation index");
        live[(std::size_t) a] = 1;
    }
    const auto isLive = [&live] (int slot) noexcept { return slot >= 0 && slot < RackState::maxAutomations && live[(std::size_t) slot] != 0; };

    // a slot a later piece's serial part reads or writes besides the live loop: clips, Performance zone, lanes, links,
    // modulators, pattern events; the tempo, VCAs, the crossfader (their readers are not one unit)
    for (const auto a : state.liveAutomations)
    {
        if (state.positional (a)
            || ((std::size_t) a < state.zoneAutomations.size() && state.zoneAutomations[(std::size_t) a] != 0)
            || a == state.tempoAutomation || a == state.crossfaderAutomation)
            return no ("clips, zone, tempo or crossfader on a live automation");
        if (std::find (state.vcaLevelAuto.begin(), state.vcaLevelAuto.end(), a) != state.vcaLevelAuto.end())
            return no ("a live VCA level");
    }
    for (const auto& lane : state.laneAutomations)
    {
        if (isLive (lane.automation))
            return no ("a live automation's lane");
        for (const auto peer : lane.clipPeers)
            if (isLive (peer))
                return no ("a live lane peer");
        for (const auto& held : lane.clipSlots)
            if (isLive (held.first) || isLive (held.second))
                return no ("a live lane peer");
    }
    for (const auto& link : state.linkSlots)
        if (isLive (link.automation) || isLive (link.slot))
            return no ("a link on a live slot");
    for (const auto& r : state.modRoutes)
        if (isLive (r.source) || isLive (r.slot))
            return no ("a modulator on a live slot");
    for (const auto& lane : state.eventLanes)
        if (isLive (lane.slot))
            return no ("pattern events on a live slot");

    const auto trackTask = [channels] (int t) noexcept { return channels + t - 1; };
    // the sources: a channel's controller instrument or an insert's effect (not the Master: it runs after the rounds)
    std::fill (liveInA.begin(), liveInA.begin() + tasks, 0);
    std::fill (liveSourceStart.begin(), liveSourceStart.begin() + tasks + 1, 0);
    const auto sourceOf = [&] (int a) noexcept -> int {
        const auto& src = song.automations[(std::size_t) a].source;
        if (src.channel >= 0)
            return src.channel < channels && state.instruments[(std::size_t) src.channel] != nullptr ? src.channel : -1;
        if (src.track <= 0 || src.track >= tracks || src.track >= maxMixerTracks || (std::size_t) src.track >= state.effects.size()
            || src.slot < 0 || (std::size_t) src.slot >= state.effects[(std::size_t) src.track].size()
            || state.effects[(std::size_t) src.track][(std::size_t) src.slot] == nullptr)
            return -1;
        return trackTask (src.track);
    };
    for (const auto a : state.liveAutomations)
    {
        const auto node = sourceOf (a);
        if (node < 0)
            return no ("a source that is not a task (the Master, an empty slot, a channel past the graph)");
        liveInA[(std::size_t) node] = 1;
        ++liveSourceStart[(std::size_t) node + 1];
    }
    for (int i = 0; i < tasks; ++i)
        liveSourceStart[(std::size_t) i + 1] += liveSourceStart[(std::size_t) i];
    for (const auto a : state.liveAutomations) // (in liveAutomations' order per source; the cursor moves to its end, then back)
        liveSources[(std::size_t) liveSourceStart[(std::size_t) sourceOf (a)]++] = a;
    for (int i = tasks; i > 0; --i)
        liveSourceStart[(std::size_t) i] = liveSourceStart[(std::size_t) i - 1];
    liveSourceStart[0] = 0;

    // round A: every unit that reaches a source (the upstream closure: its units wait only for each other)
    for (auto changed = true; changed;)
    {
        changed = false;
        for (int i = 0; i < tasks; ++i)
            if (liveInA[(std::size_t) i] == 0)
                for (auto k = state.graphNextStart[(std::size_t) i]; k < state.graphNextStart[(std::size_t) i + 1]; ++k)
                    if (liveInA[(std::size_t) state.graphNext[(std::size_t) k]] != 0)
                    {
                        liveInA[(std::size_t) i] = 1;
                        changed = true;
                        break;
                    }
    }
    // the units that read a live value (automated / automatedLevel / applyPluginParam): a channel's volume, pan and
    // levels adjustment; an insert's fader, pan, effect parameters and mix, the routes into it; plugin bindings. Round B
    // reads them after round A. A round-A unit reads them right: its own (it writes piece k+1's value after its piece k,
    // then works on piece k+1) and an upstream source's (that one rendered every piece before the unit starts); any
    // other source may not have written the value yet.
    std::array<char, graphCapacity> seen {};
    std::array<int, graphCapacity> stack {};
    const auto reaches = [&] (int from, int to) noexcept {
        std::fill (seen.begin(), seen.begin() + tasks, 0);
        int depth = 0;
        stack[(std::size_t) depth++] = from;
        seen[(std::size_t) from] = 1;
        while (depth > 0)
        {
            const auto at = stack[(std::size_t) --depth];
            if (at == to)
                return true;
            for (auto k = state.graphNextStart[(std::size_t) at]; k < state.graphNextStart[(std::size_t) at + 1]; ++k)
                if (const auto j = state.graphNext[(std::size_t) k]; seen[(std::size_t) j] == 0)
                {
                    seen[(std::size_t) j] = 1;
                    stack[(std::size_t) depth++] = j;
                }
        }
        return false;
    };
    const auto readOk = [&] (int node, int a) noexcept {
        if (! isLive (a) || liveInA[(std::size_t) node] == 0)
            return true;
        const auto source = sourceOf (a);
        return source == node || reaches (source, node);
    };
    const auto lateRead = [&] (int node) noexcept {
        return no (node < channels ? "a round-A channel reads a live value its source may not have written yet"
                                   : "a round-A insert reads a live value its source may not have written yet");
    };
    for (int c = 0; c < channels; ++c)
    {
        const auto at = (std::size_t) c;
        if ((at < state.channelVolumeAuto.size() && ! readOk (c, state.channelVolumeAuto[at]))
            || (at < state.channelPanAuto.size() && ! readOk (c, state.channelPanAuto[at]))
            || (at < state.channelPitchAuto.size() && ! readOk (c, state.channelPitchAuto[at]))
            || (at < state.channelAdjustAuto.size() && (! readOk (c, state.channelAdjustAuto[at][0]) || ! readOk (c, state.channelAdjustAuto[at][1])))
            || (at < state.channelModAuto.size() && (! readOk (c, state.channelModAuto[at][0]) || ! readOk (c, state.channelModAuto[at][1])))
            || ! readOk (c, state.masterPitchAutomation)) // (round 190zh: every channel reads the master pitch)
            return lateRead (c);
    }
    for (int t = 1; t < tracks; ++t)
    {
        const auto at = (std::size_t) t;
        const auto node = trackTask (t);
        auto ok = (at >= state.mixerVolumeAuto.size() || readOk (node, state.mixerVolumeAuto[at]))
                  && (at >= state.mixerPanAuto.size() || readOk (node, state.mixerPanAuto[at]))
                  && (at >= state.mixerStereoAuto.size() || readOk (node, state.mixerStereoAuto[at])); // (round 190zc)
        if (at < state.effectParamAuto.size())
            for (const auto& slot : state.effectParamAuto[at])
                for (const auto a : slot)
                    ok = ok && readOk (node, a);
        if (at < state.effectMixAuto.size())
            for (const auto a : state.effectMixAuto[at])
                ok = ok && readOk (node, a);
        if (at < state.effectEnabledAuto.size()) // (round 190zh)
            for (const auto a : state.effectEnabledAuto[at])
                ok = ok && readOk (node, a);
        if (at < state.mixerEqAuto.size() && state.mixerEqBound[at] != 0)
            for (const auto a : state.mixerEqAuto[at])
                ok = ok && readOk (node, a);
        if (at < state.mixerInputs.size())
            for (const auto& in : state.mixerInputs[at])
                ok = ok && readOk (node, in.automation);
        if (! ok)
            return lateRead (node);
    }
    for (const auto& b : state.pluginParams)
    {
        if (! isLive (b.automation))
            continue;
        if (b.channel >= 0)
        {
            if (midictl::isPitchBend (b.param)) // (applyLiveControl's bend: kept piece by piece)
                return no ("a live pitch bend");
            if (b.channel < channels && ! readOk (b.channel, b.automation))
                return lateRead (b.channel);
        }
        else if (b.track > 0 && b.track < tracks && ! readOk (trackTask (b.track), b.automation))
            return lateRead (trackTask (b.track));
    }

    // the rounds' roots, pending counts and positions (round B's units count only their round-B predecessors; a fused
    // chain from round A into round B starts round B)
    liveRootCountA = liveRootCountB = liveCountA = liveCountB = 0;
    for (int i = 0; i < tasks; ++i)
        livePendingB[(std::size_t) i] = state.graphIndegree[(std::size_t) i];
    for (int i = 0; i < tasks; ++i)
        if (liveInA[(std::size_t) i] != 0)
            for (auto k = state.graphNextStart[(std::size_t) i]; k < state.graphNextStart[(std::size_t) i + 1]; ++k)
                if (const auto j = state.graphNext[(std::size_t) k]; liveInA[(std::size_t) j] == 0)
                    --livePendingB[(std::size_t) j];
    for (int i = 0; i < tasks; ++i)
    {
        const auto inA = liveInA[(std::size_t) i] != 0;
        const auto fused = state.graphFused[(std::size_t) i];
        const auto fusedSameRound = fused >= 0 && (liveInA[(std::size_t) fused] != 0) == inA;
        if (inA)
        {
            if (state.graphIndegree[(std::size_t) i] == 0)
                liveRootsA[(std::size_t) liveRootCountA++] = i;
            liveCountA += fusedSameRound ? 0 : 1;
        }
        else
        {
            if (livePendingB[(std::size_t) i] == 0)
                liveRootsB[(std::size_t) liveRootCountB++] = i;
            liveCountB += fusedSameRound ? 0 : 1;
        }
    }
    // (each position is one unit handed out: the nodes of the round minus those run inline by their fused predecessor)
    livePlanWhy = liveCountA > 0 ? "" : "no round A";
    return liveCountA > 0;
}

// a controller's value for piece `slot`, as that piece's updateAutomation would have read it (unless the control's own
// value plays there: clearOverriddenValues left NaN)
void RackRenderer::writeLiveValue (const RackState& state, int automation, int slot) noexcept
{
    auto& value = automationValues.v[(std::size_t) slot][(std::size_t) automation];
    if (std::isnan (value))
        return;
    const auto& a = state.song.automations[(std::size_t) automation];
    const auto& src = a.source;
    // (round 190qz: nothing sent yet = NaN, the target's own value)
    if (src.channel >= 0)
    {
        const auto& source = *state.instruments[(std::size_t) src.channel];
        value = source.controlSent (src.output) ? a.mapLive (source.controlOutput (src.output)) : std::numeric_limits<float>::quiet_NaN();
    }
    else
    {
        const auto& source = *state.effects[(std::size_t) src.track][(std::size_t) src.slot];
        value = source.controlSent (src.output) ? a.mapLive (source.controlOutput (src.output)) : std::numeric_limits<float>::quiet_NaN();
    }
}

bool RackRenderer::batchable (const RackState& state, int numSamples) noexcept
{
    const auto refuse = [this] (BatchRefusal why) noexcept {
        ++batchRefused[(std::size_t) why];
        return false;
    };
    liveBatch = false;
    if (WorkerPool::tuning().blockRounds.load (std::memory_order_relaxed) == 0)
        return refuse (BatchRefusal::switchedOff);
    if (workers == nullptr || workers->workers() == 0 || split != nullptr || ownTimeline != nullptr || buffers == nullptr || ! taskGraphEnabled() || ! state.graphOk)
        return refuse (BatchRefusal::noGraph);
    if (! flsettings::options().multithreadGenerators.load (std::memory_order_relaxed) || ! flsettings::options().multithreadMixer.load (std::memory_order_relaxed))
        return refuse (BatchRefusal::noGraph);
    if (numSamples > chunkCapacity || numSamples > buffers->frames || numSamples > (int) zeroBlock.size())
        return refuse (BatchRefusal::bigBlock);
    if (! state.liveAutomations.empty() && WorkerPool::tuning().liveRounds.load (std::memory_order_relaxed) == 0)
        return refuse (BatchRefusal::liveControllers); // (round 190lv: LYNX_POOL live=0, piece by piece as before)
    if (state.hasMidiOutputs || ! state.portEventChannels.empty() || ! state.dashboardChannels.empty() || ! state.vfxChannels.empty()
        || state.hasEffectMidiRoutes || ! state.hardwareMidiChannels.empty())
        return refuse (BatchRefusal::midiBetweenUnits);
    // (rollup 0.1.30 step 9: a take records a plugin's own notes per chunk (round 190ks, GitHub #198): ownNotesBefore /
    // AfterChunk run in process()'s per-piece loop only)
    if (ownAnyOn || ownWantedAny.load (std::memory_order_acquire))
        return refuse (BatchRefusal::midiBetweenUnits);
    if (state.anyBypassWhenIdle)
        return refuse (BatchRefusal::other);
    if (state.launchers || launchersRunning || runningLauncher != nullptr || ! state.performanceZone.empty() || perfRunning
        || (perfLive != nullptr && perfLive->anyPlaying.load (std::memory_order_relaxed)))
        return refuse (BatchRefusal::launchers);
    const auto channels = std::min<int> ({ (int) state.instruments.size(), (int) state.song.channels.size(), maxChannels });
    const auto tracks = std::max<int> (1, (int) state.song.mixer.size());
    const auto tasks = channels + tracks - 1;
    if (state.graphChannels != channels || tasks <= 0 || tasks > graphCapacity || (int) state.graphIndegree.size() != tasks)
        return refuse (BatchRefusal::noGraph);
    for (int c = 0; c < channels; ++c) // (runTaskGraph's check: a generator's extra outputs go to inserts known only now)
        if (state.instruments[(std::size_t) c] != nullptr && state.instruments[(std::size_t) c]->auxOutputCount() > 0)
            return refuse (BatchRefusal::noGraph);
    if (&state != unitParamsState || state.serial != unitParamsSerial)
    {
        unitParamsOk = buildUnitParams (state);
        livePlanOk = unitParamsOk && ! state.liveAutomations.empty() && buildLivePlan (state); // (round 190lv)
        unitParamsState = &state;
        unitParamsSerial = state.serial;
    }
    if (! unitParamsOk)
        return refuse (BatchRefusal::bindings);
    if (unitParamsHeld)
        return refuse (BatchRefusal::heldNotes);
    // (an editor previewing a slot's settings: they are not the slot's own, which buildUnitParams judged)
    if (overrideParams != nullptr && overrideTrack >= 0 && (std::size_t) overrideTrack < state.effects.size() && overrideSlot >= 0
        && (std::size_t) overrideSlot < state.effects[(std::size_t) overrideTrack].size()
        && state.effects[(std::size_t) overrideTrack][(std::size_t) overrideSlot] != nullptr
        && state.effects[(std::size_t) overrideTrack][(std::size_t) overrideSlot]->followsHeldNotes())
        return refuse (BatchRefusal::heldNotes);
    if (unitParamsTimed && sampleAccurateAutomation())
        return refuse (BatchRefusal::timedParams);
    // round 190lv: live controllers, in two rounds where buildLivePlan proved that exact
    if (! state.liveAutomations.empty())
    {
        if (! livePlanOk)
            return refuse (BatchRefusal::liveControllers);
        liveBatch = true;
    }
    return true;
}

bool RackRenderer::planPieces (const RackState& state, bool playing, double startTick, int numSamples, double tps, int chunk, bool grid) noexcept
{
    // (process()'s loop, without rendering: the same pieces, the same moves of pieceStart; undone when not batched)
    constexpr int piece = 128, exportBlock = 512;
    const auto flT = grid ? state.flTick : 0.0; // (round 190tk)
    const auto flCuts = flT > 0.0 ? flAutomationCuts() : 0;
    const auto pieceStartBefore = pieceStart;
    pieceCount = 0;
    for (int done = 0; done < numSamples;)
    {
        if (pieceCount == maxPieces)
        {
            pieceStart = pieceStartBefore;
            pieceCount = -1; // (counted as a refusal by process())
            return false;
        }
        auto n = std::min (chunk, numSamples - done);
        auto continuing = false;
        const auto pos = gridSample + done;
        if (grid)
        {
            const auto blockEnd = (pos / exportBlock + 1) * exportBlock;
            // (round 190tk: with FL's timing, a piece that starts in an FL change range runs to the next FL cut, not 128 samples)
            const auto pieceLength = [&] (std::int64_t from) {
                return flCuts != 0 && flTicksGrid() && flInRange (state, startTick + (double) (done - (pos - from)) * tps, from, tps) ? exportBlock : piece;
            };
            auto pieceEnd = std::min<std::int64_t> (pieceStart + pieceLength (pieceStart), blockEnd);
            if (pos >= pieceEnd)
            {
                pieceStart = pos;
                pieceEnd = std::min<std::int64_t> (pos + pieceLength (pos), blockEnd);
            }
            continuing = pos > pieceStart;
            // (round 190tk: a block that starts on the first sample of an FL tick where a value changes starts a piece)
            if (continuing && flCuts != 0 && flCutStartsAt (state, startTick + done * tps, pos, tps, flCuts))
            {
                pieceStart = pos;
                pieceEnd = std::min<std::int64_t> (pos + pieceLength (pos), blockEnd);
                continuing = false;
            }
            n = (int) std::min<std::int64_t> (std::min (blockCapacity, numSamples - done), pieceEnd - pos);
        }
        auto atEvent = false;
        if (playing && ! state.eventLanes.empty() && tps > 0.0)
        {
            const auto ahead = ticksToNextEvent (state, startTick + done * tps);
            if (ahead < (double) n * tps)
            {
                n = std::max (1, (int) std::ceil (ahead / tps - 1.0e-9));
                atEvent = true;
            }
        }
        if (flCuts != 0) // (round 190tk: as process())
            if (const auto b = samplesToFlCut (state, startTick + done * tps, grid ? pos : -1, tps, flCuts); b < n)
            {
                n = b;
                atEvent = true;
            }
        auto& p = pieces[(std::size_t) pieceCount++];
        p = Piece {};
        p.samples = n;
        p.offset = done;
        p.startTick = startTick + done * tps;
        p.continuing = continuing;
        p.gridPos = grid ? pos : -1;
        done += n;
        if (grid && atEvent)
            pieceStart = pos + n;
    }
    if (pieceCount < 2) // (one piece: one round either way)
    {
        pieceStart = pieceStartBefore;
        pieceCount = 0;
        return false;
    }
    // (round 190lv: with live controllers a block costs two rounds: two pieces cost no more piece by piece, where A7 can
    // still keep a light piece on this thread — measured at 256 samples, 1.26 rounds per block against 1.59)
    if (liveBatch && pieceCount < 3)
    {
        pieceStart = pieceStartBefore;
        pieceCount = 0;
        return false;
    }
    // (round 190lv: a later piece that goes on from the one before skips updateAutomation, it would keep the placeholder)
    if (liveBatch)
        for (int k = 1; k < pieceCount; ++k)
            if (pieces[(std::size_t) k].continuing)
            {
                pieceStart = pieceStartBefore;
                pieceCount = -2; // (counted as a refusal by process())
                return false;
            }
    return true;
}

void RackRenderer::carryPieceState (int from, int to) noexcept
{
    trackUnwritten.carry (from, to);
    trackSamples.carry (from, to);
    automationValues.carry (from, to);
    trackActive.carry (from, to);
    tapActive.carry (from, to);
    channelSilent.carry (from, to);
    chunkStartTick.carry (from, to);
    chunkTps.carry (from, to);
    clipEnvTableShown.carry (from, to);
    liveInputOffset.carry (from, to);
    chunkTick.carry (from, to);
    chunkPlaying.carry (from, to);
    transportAt.carry (from, to); // (round 190zj)
    transportTempo.carry (from, to);
    transportPpq.carry (from, to);
    transportSerial.carry (from, to);
    latencyTransport.carry (from, to);
    pdcBypassNow.carry (from, to);
    compensateTick.carry (from, to);
    compensateTicksPerSample.carry (from, to);
}

void RackRenderer::processBatched (const RackState& state, bool playing, int numSamples, float* left, float* right, MeterBank* meters) noexcept
{
    const auto chunkStartNs = ProcessTimes::now();
    auto& shared = hostTimeline(); // (this thread's play head: the shared one, batchable wants no own one)
    ++batchedBlocks;

    // 1) the pieces' serial parts, in order, each in its slot
    int eventCount = 0;
    for (int k = 0; k < pieceCount; ++k)
    {
        auto& piece = pieces[(std::size_t) k];
        const ScopedPiece slot (k);
        if (k > 0)
            carryPieceState (k - 1, k);
        copyTimeline (k == 0 ? shared : pieceTimelines[(std::size_t) k - 1], pieceTimelines[(std::size_t) k]);
        const ScopedHostTimeline timelineScope (&pieceTimelines[(std::size_t) k]);
        pieceOffset = piece.offset;
        liveInputOffset = piece.offset;
        timedGridPos = piece.gridPos;
        deferParams = true;
        deferLive = liveBatch && k > 0;
        chunkPrelude (state, playing, piece.startTick, piece.samples, piece.continuing);
        deferLive = false;
        deferParams = false;
        eventCount += events.size();
        piece.live = liveInput != nullptr && liveInput->numChannels > 0;
        piece.recording = piece.live && liveInput->recording.load (std::memory_order_relaxed);
        resumeAudio = false;
        resumeRestretched = false;
        followMutes = false;
        chaseNotes = false;
    }

    // 2) the units: A7's choice for the block (its pieces' average size, all their events), then one round, or each
    // piece on this thread as before
    auto* const pool = chunkSchedule (state, std::max (1, numSamples / pieceCount), eventCount);
    auto* const chosen = workers;
    if (unitParamsBend && ! automatedBendReset) // (applyPluginParam's first bend, made here: tasks run it at once)
    {
        automatedBend.fill (std::numeric_limits<float>::quiet_NaN());
        automatedBendReset = true;
    }
    const auto channels = std::min<int> ({ (int) state.instruments.size(), (int) state.song.channels.size(), maxChannels });
    if (runBatchedGraph (state, playing, channels, meters))
    {
        ++batchedRounds;
        if (liveBatch)
            ++batchedLiveRounds;
        for (int k = 0; k < pieceCount; ++k)
        {
            const auto& piece = pieces[(std::size_t) k];
            const ScopedPiece slot (k);
            const ScopedHostTimeline timelineScope (&pieceTimelines[(std::size_t) k]);
            applyUnitParams (state, maxChannels, piece); // (the Master's own bindings)
            // (runTaskGraph's end: the Master's own channels and input)
            sumChannelsInto (state, 0, channels, piece.samples);
            if (piece.live)
                mixLiveInputTrack (state, 0, piece.recording, playing, piece.samples);
            mixMetronome (state, 0, piece.samples);
            chunkMaster (state, piece.samples, left + piece.offset, right + piece.offset, meters, pool, chunkStartNs);
        }
    }
    else
        for (int k = 0; k < pieceCount; ++k)
        {
            const auto& piece = pieces[(std::size_t) k];
            const ScopedPiece slot (k);
            const ScopedHostTimeline timelineScope (&pieceTimelines[(std::size_t) k]);
            if (piece.params)
                applyPluginParams (state, piece.paramsFirst, piece.paramsLive);
            workers = chosen;
            chunkUnits (state, playing, piece.samples, meters);
            chunkMaster (state, piece.samples, left + piece.offset, right + piece.offset, meters, pool, chunkStartNs);
            // (round 190lv: the controllers' values after this piece, read as the next piece's updateAutomation read them)
            if (liveBatch && k + 1 < pieceCount && pieces[(std::size_t) k + 1].liveDeferred)
                for (const auto a : state.liveAutomations)
                    writeLiveValue (state, a, k + 1);
        }
    workers = pool;

    // 3) the last piece's state is the renderer's (slot 0) again, as after the last chunk of the loop
    carryPieceState (pieceCount - 1, 0);
    pieceOffset.v[0] = 0;
    {
        const auto& last = events.more[(std::size_t) pieceCount - 2];
        events.first.clear();
        for (const auto& e : last)
            events.first.add (e);
    }
    copyTimeline (pieceTimelines[(std::size_t) pieceCount - 1], shared);
    // (A7's light-chunk rule compares one chunk's time)
    lastChunkNs = (ProcessTimes::now() - chunkStartNs) / (std::uint64_t) pieceCount;
}

bool RackRenderer::runBatchedGraph (const RackState& state, bool playing, int channels, MeterBank* meters) noexcept
{
    // (runTaskGraph's conditions; batchable checked the rest for the whole block)
    if (workers == nullptr || ! parallelChunk)
        return false;

    for (int k = 0; k < pieceCount; ++k)
    {
        const ScopedPiece slot (k);
        trackActive.fill (0);
        tapActive.fill (0);
    }
    if (! liveBatch)
        return runGraphRound (state, playing, channels, meters, 0);
    // round 190lv: the controllers' sources and what feeds them, then the rest (each unit still renders all its pieces
    // after every unit it depends on: the graph's order, cut in two)
    runGraphRound (state, playing, channels, meters, 1);
    if (liveCountB > 0)
        runGraphRound (state, playing, channels, meters, 2);
    return true;
}

// one round of the batched task graph: round 0 = every unit, 1 = round A of a live block (liveInA), 2 = its round B
bool RackRenderer::runGraphRound (const RackState& state, bool playing, int channels, MeterBank* meters, int round) noexcept
{
    const auto tracks = std::max<int> (1, (int) state.song.mixer.size());
    const auto tasks = channels + tracks - 1;
    const auto liveA = round == 1;
    for (int i = 0; i < tasks; ++i)
    {
        graphPending[(std::size_t) i].store (round == 2 ? livePendingB[(std::size_t) i] : state.graphIndegree[(std::size_t) i], std::memory_order_relaxed);
        graphSlots[(std::size_t) i].store (0, std::memory_order_relaxed);
    }
    auto pushed = 0;
    if (round == 0)
        for (const auto r : state.graphRoots)
            graphSlots[(std::size_t) pushed++].store (r + 1, std::memory_order_relaxed);
    else
        for (int k = 0, n = round == 1 ? liveRootCountA : liveRootCountB; k < n; ++k)
            graphSlots[(std::size_t) pushed++].store ((round == 1 ? liveRootsA : liveRootsB)[(std::size_t) k] + 1, std::memory_order_relaxed);
    graphPushed.store (pushed, std::memory_order_release);

    const auto timing = times->enabled.load (std::memory_order_relaxed);
    constexpr int handedOver = -1;
    const auto waitMode = WorkerPool::tuning().waitMode.load (std::memory_order_relaxed);
    const auto handOffSpin = std::chrono::microseconds (WorkerPool::tuning().waitSpinMicros.load (std::memory_order_relaxed));
    const auto count = (std::uint64_t) pieceCount;
    auto roundSamples = 0; // (round 190of: the audio all the pieces of a unit cover, for the monitor's spikes)
    for (int k = 0; k < pieceCount; ++k)
        roundSamples += pieces[(std::size_t) k].samples;
    auto task = [&] (int position) {
        int id = 0;
        auto& slot = graphSlots[(std::size_t) position];
        if (waitMode == 2)
        {
            if ((id = slot.load (std::memory_order_acquire)) == 0)
            {
                const auto start = std::chrono::steady_clock::now();
                auto handed = false;
                for (int spins = 0; (id = slot.load (std::memory_order_acquire)) == 0; ++spins)
                {
                    WorkerPool::relax();
                    if ((spins & 63) == 63 && std::chrono::steady_clock::now() - start > handOffSpin)
                    {
                        auto expected = 0;
                        if (slot.compare_exchange_strong (expected, handedOver, std::memory_order_acq_rel))
                        {
                            handed = true;
                            break;
                        }
                        id = expected;
                        break;
                    }
                }
                workers->noteWait ((std::uint64_t) std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now() - start).count(), handed);
                if (handed)
                    return;
            }
        }
        else
            workers->await (position, [&] { return (id = slot.load (std::memory_order_acquire)) != 0; });
        --id;
        std::array<int, 32> taken;
        int takenCount = 0;
        auto chain = [&] (int first, auto& self) -> void {
            auto at = first;
            for (;;)
            {
                const auto before = timing || measureUnits ? ProcessTimes::now() : 0;
                // the unit's pieces, one after another: piece k with slot k's state, its own bindings for that piece
                for (int k = 0; k < pieceCount; ++k)
                {
                    const auto& piece = pieces[(std::size_t) k];
                    const ScopedPiece pieceScope (k);
                    const ScopedHostTimeline timelineScope (&pieceTimelines[(std::size_t) k]);
                    const auto n = piece.samples;
                    if (at < channels)
                    {
                        applyUnitParams (state, at, piece);
                        renderChannel (state, at, n);
                    }
                    else
                    {
                        const auto t = at - channels + 1;
                        applyUnitParams (state, maxChannels + t, piece);
                        sumChannelsInto (state, t, channels, n);
                        if (piece.live)
                            mixLiveInputTrack (state, t, piece.recording, playing, n);
                        mixMetronome (state, t, n);
                        mixSideInput (state, t, n);
                        processTrack (state, t, n, meters);
                    }
                    // (round 190lv: a controller's source: its values for the next piece, as that piece's
                    // updateAutomation read them after this one)
                    if (liveA && k + 1 < pieceCount && pieces[(std::size_t) k + 1].liveDeferred)
                        for (auto s = liveSourceStart[(std::size_t) at]; s < liveSourceStart[(std::size_t) at + 1]; ++s)
                            writeLiveValue (state, liveSources[(std::size_t) s], k + 1);
                }
                const auto spent = ProcessTimes::now() - before;
                // (A7 keeps one chunk's cost: the pieces' average)
                if (at < channels)
                {
                    if (timing && at < ProcessTimes::channels)
                        times->addCall (true, (std::size_t) at, spent, audioNsOf (roundSamples));
                    if (measureUnits)
                        channelCostNs[(std::size_t) at] = (std::uint32_t) std::min<std::uint64_t> (spent / count, 0xffffffffu);
                }
                else if (const auto t = at - channels + 1; measureUnits && t < maxMixerTracks)
                    trackCostNs[(std::size_t) t] = (std::uint32_t) std::min<std::uint64_t> (spent / count, 0xffffffffu);
                const auto fused = (std::size_t) at < state.graphFused.size() ? state.graphFused[(std::size_t) at] : -1;
                if (fused < 0 || (liveA && liveInA[(std::size_t) fused] == 0)) // (round A: a chain into round B is cut there)
                    break;
                at = fused;
            }
            for (auto k = state.graphNextStart[(std::size_t) at]; k < state.graphNextStart[(std::size_t) at + 1]; ++k)
            {
                const auto j = state.graphNext[(std::size_t) k];
                if (liveA && liveInA[(std::size_t) j] == 0) // (round B's: its pending count left out round A's units)
                    continue;
                if (graphPending[(std::size_t) j].fetch_sub (1, std::memory_order_acq_rel) == 1)
                {
                    const auto pos = graphPushed.fetch_add (1, std::memory_order_acq_rel);
                    auto expected = 0;
                    if (graphSlots[(std::size_t) pos].compare_exchange_strong (expected, j + 1, std::memory_order_acq_rel))
                        workers->notify (pos);
                    else if (takenCount < (int) taken.size())
                        taken[(std::size_t) takenCount++] = j;
                    else
                        self (j, self);
                }
            }
        };
        chain (id, chain);
        while (takenCount > 0)
            chain (taken[(std::size_t) --takenCount], chain);
    };
    workers->parallelFor (round == 0 ? tasks - state.graphFusedCount : round == 1 ? liveCountA : liveCountB, task);
    return true;
}

int RackRenderer::metronomeTarget (const RackState& state) const noexcept
{
    return metronome::targetTrack (clickTrack, std::min ((int) state.song.mixer.size(), maxMixerTracks));
}

// the metronome's click into its track's input (round 165z-a2); `track` is the one being filled, the click goes in
// only when it is the metronome's
void RackRenderer::mixMetronome (const RackState& state, int track, int n) noexcept
{
    if (clickLeft == nullptr || state.song.mixer.empty() || track != metronomeTarget (state))
        return;
    auto* dl = trackBuffer (track, 0);
    auto* dr = trackBuffer (track, 1);
    const auto* a = clickLeft + liveInputOffset;
    const auto* b = clickRight + liveInputOffset;
    for (int i = 0; i < n; ++i)
    {
        dl[i] += a[i];
        dr[i] += b[i];
    }
}

// round 188b: a plugin's side-chain bus into its side track's input (setSideInput); `track` is the one being filled
void RackRenderer::mixSideInput (const RackState& state, int track, int n) noexcept
{
    if (sideLeft == nullptr || track <= 0 || track != sideTrack || track >= std::min ((int) state.song.mixer.size(), maxMixerTracks))
        return;
    auto* dl = trackBuffer (track, 0);
    auto* dr = trackBuffer (track, 1);
    const auto* a = sideLeft + liveInputOffset;
    const auto* b = sideRight + liveInputOffset;
    for (int i = 0; i < n; ++i)
    {
        dl[i] += a[i];
        dr[i] += b[i];
    }
}

void RackRenderer::copyToRenderTap (int t, const float* l, const float* r, int n) noexcept
{
    if (! renderTaps->wants (t) || liveInputOffset < 0 || liveInputOffset + n > renderTaps->capacity)
        return;
    std::memcpy (renderTaps->left (t) + liveInputOffset, l, sizeof (float) * (std::size_t) n);
    std::memcpy (renderTaps->right (t) + liveInputOffset, r, sizeof (float) * (std::size_t) n);
}

void RackRenderer::pullInputs (const RackState& state, int t, int n) noexcept
{
    if (movingOfTrack (state, t) != nullptr) [[unlikely]]
        pullInputsT<true> (state, t, n);
    else
        pullInputsT<false> (state, t, n);
}

template <bool Parts>
void RackRenderer::pullInputsT (const RackState& state, int t, int n) noexcept
{
    if ((std::size_t) t >= state.mixerInputs.size())
        return;

    float* dl = nullptr; // (round 190gp: the insert's buffer only once something comes in)
    float* dr = nullptr;
    auto target = [&] {
        if (dl == nullptr)
        {
            dl = trackBuffer (t, 0);
            dr = trackBuffer (t, 1);
        }
    };

    const auto* const moving = Parts ? movingOfTrack (state, t) : nullptr; // (round 190zu-A)
    for (const auto& in : state.mixerInputs[(std::size_t) t])
    {
        const auto tap = in.tap >= 0 && in.tap < RackState::maxSendTaps ? in.tap : -1;
        // (round 190ge: a source whose block came out all zeros, trackActive 2, adds nothing: its zeros would not change
        // a sum that starts from +0, and its PDC line drains as if it had been fed them)
        const auto active = tap >= 0 ? tapActive[(std::size_t) tap] != 0 : trackActive[(std::size_t) in.source] == 1;
        const auto& delays = state.sendDelays[(std::size_t) in.source];
        auto* delay = (std::size_t) in.delay < delays.size() ? delays[(std::size_t) in.delay].get() : nullptr;
        if (pdcBypassNow && (tap < 0 || in.pre) && state.bypassWhenIdle[(std::size_t) in.source] != 0)
            delay = nullptr; // FL's "When recording or not playing": no compensation now
        const auto* sl = tap >= 0 ? tapBuffer (tap, 0) : trackInput (in.source, 0);
        const auto* sr = tap >= 0 ? tapBuffer (tap, 1) : trackInput (in.source, 1);

        // samples [from, from + m) of the route (the whole piece, or round 190zu-A's sub-range of a moving level)
        const auto mix = [&] (int from, int m) __attribute__ ((always_inline)) {
            // an automated route level (fader curve, like the knob)
            // (round 190hq: taken as late as the source's audio, Song::compensateMixerLevels)
            const auto routeAutomation = in.automation >= 0 ? automatedLevel (state, in.automation, std::numeric_limits<float>::quiet_NaN(), in.source)
                                                            : std::numeric_limits<float>::quiet_NaN();
            const auto level = std::isnan (routeAutomation) ? in.level : faderGain (routeAutomation);

            if (delay != nullptr)
            {
                // PDC: this edge is shorter than the slowest one arriving here. A silent source
                // still drains the tail that was in the line.
                target();
                delay->mixInto (active ? sl + from : nullptr, active ? sr + from : nullptr, level, dl + from, dr + from, m);
                return;
            }

            if (! active)
                return;
            target();

            auto* const ol = dl + from;
            auto* const orr = dr + from;
            const auto* const il = sl + from;
            const auto* const ir = sr + from;
            for (int i = 0; i < m; ++i)
            {
                ol[i] += il[i] * level;
                orr[i] += ir[i] * level;
            }
        };
        if constexpr (Parts)
            if (in.automation >= 0 && std::find (moving->begin(), moving->end(), in.automation) != moving->end())
            {
                forSubRanges (*moving, n, mix);
                continue;
            }
        mix (0, n);
    }
}

namespace
{
// (round 190sp: always inlined, see liveLevel)
[[gnu::always_inline]] inline bool isSilentBlock (const float* l, const float* r, int n) noexcept
{
    int i = 0;
#if defined(LYNX_X86)
    // round 190ge: four lanes at a time (each idle insert scans its whole block); != 0 is true for a NaN, as below
    {
        const auto zero = _mm_setzero_ps();
        for (; i + 4 <= n; i += 4)
            if (_mm_movemask_ps (_mm_or_ps (_mm_cmpneq_ps (_mm_loadu_ps (l + i), zero), _mm_cmpneq_ps (_mm_loadu_ps (r + i), zero))) != 0)
                return false;
    }
#endif
    for (; i < n; ++i)
        if (l[i] != 0.0f || r[i] != 0.0f)
            return false;
    return true;
}

// Issue #144: a silenced insert (its mute, a solo elsewhere, a muted VCA) still shows its level, as in FL. Its effects
// run for that only when nothing else can hear them: no slot reaches outside the insert (hardware I/O, controllers that
// move other controls, sends into other inserts are cut below), so what comes out of LYNX stays the same.
bool canMeterSilenced (const MixerTrack& track) noexcept
{
    for (const auto& slot : track.effects)
        switch (slot.kind)
        {
            case EffectKind::hardwareInsert:
            case EffectKind::formulaController:
            case EffectKind::xyController:
            case EffectKind::xyzController:
            case EffectKind::controlSurface:
            case EffectKind::peakController:
                return false;
            case EffectKind::patcher:
                if (patcher::usesHardwareIo (slot.patcher))
                    return false;
                break;
            default:
                break;
        }
    return true;
}
} // namespace

// Issue #144 (FL: a muted insert's meter keeps moving): the silenced insert's effects, EQ and fader without the mute,
// into its meter. The insert stays inactive, so its routes (Master, sends) carry nothing. `cutEffectSends` (projects
// from before round 190y): the sends its effects make (Fruity Send, Patcher, Transmitter...) are cut again and only
// effects that stay inside the insert run (canMeterSilenced). Without it (Song::muteRunsEffects, FL): they are heard.
void RackRenderer::runSilencedTrack (const RackState& state, int t, int n, const MixerMatrix& level, MeterBank* meters, bool cutEffectSends) noexcept
{
    const auto& track = state.song.mixer[(std::size_t) t];
    auto* l = trackBuffer (t, 0);
    auto* r = trackBuffer (t, 1);
    auto& last = lastMeterGain[(std::size_t) t];
    if (meters == nullptr && track.effects.empty()) // (nothing to run, nobody looks)
        return;
    if (track.effects.empty() && (state.song.cleanMixer || ! trackEqMayRun (state, track, t)) && isSilentBlock (l, r, n))
    {
        last = level;
        return;
    }

    runEffects (state, t, n);
    if (cutEffectSends && (std::size_t) t < state.slotTap.size())
        for (const auto tap : state.slotTap[(std::size_t) t])
            if (tap >= 0 && tap < RackState::maxSendTaps)
                tapActive[(std::size_t) tap] = 0;
    applyTrackEq (state, track, t, state.song.cleanMixer, l, r, n);
    if (meters == nullptr)
        return;
    last = applyMatrix (l, r, l, r, n, std::isnan (last.ll) ? level : last, level);
    meters->accumulate (t, peakOf (l, n), peakOf (r, n));
    meterPower (meters, t, l, r, n);
}

void RackRenderer::processTrack (const RackState& state, int t, int n, MeterBank* meters) noexcept
{
    if (movingOfTrack (state, t) != nullptr) [[unlikely]]
        processTrackT<true> (state, t, n, meters);
    else
        processTrackT<false> (state, t, n, meters);
}

template <bool Parts>
void RackRenderer::processTrackT (const RackState& state, int t, int n, MeterBank* meters) noexcept
{
    // round 190ox: an envelope follower's insert: its level after the fader (silence unless set below)
    const auto followed = (std::size_t) t < state.followedTracks.size() && state.followedTracks[(std::size_t) t] != 0 && t < maxMixerTracks;
    if (followed)
        followPeak[(std::size_t) t] = 0.0f;
    if (foreignTrack (t)) // (render-ahead: the other renderer runs it, and its inputs; the boundary brings its output here)
    {
        importTrack (state, t, n);
        return;
    }
    const auto& track = state.song.mixer[(std::size_t) t];
    pullInputsT<Parts> (state, t, n);

    // recording taps on this insert (round 168x, issue #41): FL's "Record" positions after the input
    const auto taps = liveInput != nullptr && t > 0 ? liveInput->tappedPoints (t) : 0u;
    auto tap = [&] (RecordSource point, const float* l, const float* r) {
        if ((taps & (1u << (unsigned) point)) != 0)
        {
            (void) trackBuffer (t, 0); // (round 190gp: its zeros stored, if it has only those)
            liveInput->tap (t, point, l, r, liveInputOffset, n);
        }
    };

    const auto silent = track.muted || ! state.mixerAudible[(std::size_t) t];
    // issue #144: a silenced insert keeps its meter (FL): metered without being heard, while the meters are on
    // (the LYNX option "Muted inserts don't process": the old cheap way, no effects, no meter)
    const auto skip = silent && state.song.mutedInsertsSkip;
    const auto meterSilenced = ! skip && silent && meters != nullptr && canMeterSilenced (track);
    // FL (round 190y renders): a muted insert keeps running its effects, live and in exports; only its routes are cut
    const auto runSilenced = ! skip && silent && state.song.muteRunsEffects;

    // target matrix; the ramp from the previous block avoids clicks on mute and fader
    MixerMatrix target { 0.0f, 0.0f, 0.0f, 0.0f };
    MixerMatrix level { 0.0f, 0.0f, 0.0f, 0.0f }; // the same without the mute (the "Post level and panning" tap)

    const auto levels = [&] () __attribute__ ((always_inline)) { // (round 190zu-A: again for each sub-range of a moving fader, pan or separation)
    if (! silent || meterSilenced || runSilenced || (taps & (1u << (unsigned) RecordSource::postLevel)) != 0)
    {
        const auto fader = liveLevel (state, &LiveLevels::mixerVolume, t, track.volume);
        const auto knob = liveLevel (state, &LiveLevels::mixerPan, t, track.pan);
        const auto volume = state.hasAutomation ? automatedLevel (state, state.mixerVolumeAuto[(std::size_t) t], fader, t) : fader;
        const auto pan = state.hasAutomation ? automatedLevel (state, state.mixerPanAuto[(std::size_t) t], (knob + 1.0f) * 0.5f, t) * 2.0f - 1.0f : knob;
        const auto separation = liveLevel (state, &LiveLevels::mixerStereo, t, track.stereo);
        const auto stereo = state.hasAutomation && (std::size_t) t < state.mixerStereoAuto.size() && state.mixerStereoAuto[(std::size_t) t] >= 0 // (round 190zc)
                                ? automatedLevel (state, state.mixerStereoAuto[(std::size_t) t], (separation + 1.0f) * 0.5f, t) * 2.0f - 1.0f
                                : separation;
        level = memoMatrix (t, track, volume, pan, state.song.panTriangular, stereo, state.song.panLawDb); // (round 190zu-C: the dB law; round 191a: memo)
        if ((std::size_t) t < state.vcaChains.size() && ! state.vcaChains[(std::size_t) t].empty()) // VCA faders (round 177a)
        {
            auto g = 1.0f;
            for (const auto v : state.vcaChains[(std::size_t) t])
            {
                const auto position = liveLevel (state, &LiveLevels::vcaLevel, v, state.song.vcas[(std::size_t) v].level);
                const auto automatedPosition = state.hasAutomation && (std::size_t) v < state.vcaLevelAuto.size()
                                                   ? automatedLevel (state, state.vcaLevelAuto[(std::size_t) v], position, t)
                                                   : position;
                g *= faderGain (automatedPosition);
            }
            level.ll *= g;
            level.lr *= g;
            level.rl *= g;
            level.rr *= g;
        }
        if (track.crossfade != CrossfadeAssign::none) // round 190kc: Live's crossfader, at the gain stage (a VCA)
        {
            auto position = state.live != nullptr ? state.live->crossfader.load (std::memory_order_relaxed) : state.song.crossfader;
            if (state.hasAutomation && state.crossfaderAutomation >= 0)
                position = crossfader::positionOf (automatedLevel (state, state.crossfaderAutomation, crossfader::valueOf (position), t));
            const auto g = crossfader::gain (state.song.crossfadeCurve, track.crossfade, position);
            level.ll *= g;
            level.lr *= g;
            level.rl *= g;
            level.rr *= g;
        }
        if (! silent)
            target = level;
    }
    };
    levels();

    auto& last = lastTrackGain[(std::size_t) t];
    const auto from = std::isnan (last.ll) ? target : last;
    constexpr MixerMatrix zero { 0.0f, 0.0f, 0.0f, 0.0f };

    // round 190gp: an insert nothing came into holds zeros it has not stored (trackZeros): what only reads them knows
    // they are zeros, and they are stored (trackBuffer) only before something works on them
    auto* l = rawTrackBuffer (t, 0);
    auto* r = rawTrackBuffer (t, 1);
    auto store = [&] { (void) trackBuffer (t, 0); };

    // pre-fader sends (round 190aq): the insert's signal before its fader goes to its tap, with the mute as a ramp
    const auto preTap = (std::size_t) t < state.preTap.size() ? state.preTap[(std::size_t) t] : -1;
    auto& lastPre = lastPreGain[(std::size_t) t];
    const auto preTarget = silent ? 0.0f : 1.0f;
    const auto preFading = preTap >= 0 && ! std::isnan (lastPre) && lastPre > 0.0f; // (still heard: its mute ramps out)

    if (silent && from == zero && taps == 0 && ! preFading) // (a muted insert being recorded still runs its effects for the take)
    {
        if (runSilenced)
            runSilencedTrack (state, t, n, level, meters, false);
        else if (meterSilenced)
            runSilencedTrack (state, t, n, level, meters, true);
        else
            lastMeterGain[(std::size_t) t] = { std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 0.0f };
        lastPre = preTarget;
        if (meters != nullptr)
            meters->capture.pushSilence (t, n);
        return; // stays inactive: nobody pulls anything from it
    }
    lastMeterGain[(std::size_t) t] = { std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 0.0f };

    tap (RecordSource::externalAndMixer, l, r);
    writeSideTap (state, t, false, silent, l, r, n); // (round 190zu-C: Live's Pre FX sidechain tap)

    // an idle insert (round 166d, up to 500 of them): no effects, no built-in EQ and nothing came in this block. Its
    // output is silence whatever the fader does, so it stays inactive and the tracks it feeds skip it (the same
    // samples: adding zeros changes nothing; a tap stays silent too)
    // round 190zu-A: an insert whose levels move inside the piece (RackState::unitSplit): its EQ, record tap and fader run
    // once per sub-range, each with its grid point's values (levels() again)
    const auto* const moving = Parts ? movingOfTrack (state, t) : nullptr;
    if (track.effects.empty() && (state.song.cleanMixer || ! trackEqMayRun (state, track, t)) && (trackZeros (t) || isSilentBlock (l, r, n)))
    {
        if (t < (int) trackEqs.size() && trackEqs[(std::size_t) t].running)
            trackEqs[(std::size_t) t] = {};
        if (moving != nullptr) // (the levels at the piece's end, as its last sub-range would leave them)
        {
            writeSubValues (*moving, subCount);
            const ScopedSubTick at (subSongTick[(std::size_t) subCount - 1]);
            levels();
        }
        last = target;
        lastPre = preTarget;
        if (meters != nullptr)
            meters->capture.pushSilence (t, n);
        return;
    }

    runEffects (state, t, n);
    tap (RecordSource::postEffects, l, r);
    writeSideTap (state, t, true, silent, l, r, n); // (round 190zu-C: Live's Post FX sidechain tap)
    if (! state.song.cleanMixer && trackEqMayRun (state, track, t))
        store();
    if (moving != nullptr && (std::size_t) t < state.mixerEqBound.size() && state.mixerEqBound[(std::size_t) t] != 0)
        forSubRanges (*moving, n, [&] (int from, int m) { applyTrackEq (state, track, t, state.song.cleanMixer, l + from, r + from, m); });
    else
        applyTrackEq (state, track, t, state.song.cleanMixer, l, r, n);
    tap (RecordSource::postEq, l, r);
    if ((taps & (1u << (unsigned) RecordSource::postLevel)) != 0)
        if (const auto dest = liveInput->tapDestination (t, RecordSource::postLevel, liveInputOffset, n); dest.first != nullptr)
        {
            store();
            // the fader, pan and separation without the mute, with their own ramp
            auto& lastLevel = lastTapGain[(std::size_t) t];
            const auto fromLevel = std::isnan (lastLevel.ll) ? level : lastLevel;
            if (moving != nullptr)
            {
                lastLevel = fromLevel;
                forSubRanges (*moving, n, [&] (int from, int m) {
                    levels();
                    lastLevel = applyMatrix (l + from, r + from, dest.first + from, dest.second + from, m, lastLevel, level);
                });
                writeSubValues (*moving, 0); // (the piece's own for what follows)
                levels();
            }
            else
                lastLevel = applyMatrix (l, r, dest.first, dest.second, n, fromLevel, level);
        }
    if (preTap >= 0 && preTap < RackState::maxSendTaps)
    {
        auto g = std::isnan (lastPre) ? preTarget : lastPre;
        if (g > 0.0f || preTarget > 0.0f)
        {
            store();
            auto* pl = tapBuffer (preTap, 0);
            auto* pr = tapBuffer (preTap, 1);
            constexpr float step = 0.001f; // (the fader ramp's step, applyMatrix)
            for (int i = 0; i < n; ++i)
            {
                g = preTarget > g ? std::min (preTarget, g + step) : std::max (preTarget, g - step);
                pl[i] = l[i] * g;
                pr[i] = r[i] * g;
            }
            tapActive[(std::size_t) preTap] = 1;
        }
        lastPre = g;
    }
    else
        lastPre = preTarget;
    // round 190ge: an insert whose effects left only zeros (smart-disabled after the stop, a gate closed...): its fader
    // on silence, with no ramp running and gains that cannot flip a zero's sign, would write the same zeros back, so it
    // is not run; and the inserts it feeds skip it (trackActive 2). An idle project's mixer used to scale, delay and
    // sum blocks of zeros on every insert with effects (most of its CPU once the effects were smart-disabled)
    const auto silentOut = trackZeros (t) || isSilentBlock (l, r, n);
    if (moving != nullptr) // (round 190zu-A: the fader per sub-range, each ramping on from where the last one left it)
    {
        last = from;
        forSubRanges (*moving, n, [&] (int at, int m) {
            levels();
            if (silentOut && last == target && target.rl == 0.0f && target.lr == 0.0f && ! std::signbit (target.ll) && ! std::signbit (target.rr))
                last = target;
            else
            {
                store();
                last = applyMatrix (l + at, r + at, l + at, r + at, m, last, target);
            }
        });
    }
    else if (silentOut && from == target && target.rl == 0.0f && target.lr == 0.0f && ! std::signbit (target.ll) && ! std::signbit (target.rr))
        last = target;
    else
    {
        store();
        last = applyMatrix (l, r, l, r, n, from, target);
    }
    tap (RecordSource::postTrack, l, r);
    if (followed && ! trackZeros (t))
        followPeak[(std::size_t) t] = std::max (peakOf (l, n), peakOf (r, n));

    trackActive[(std::size_t) t] = silentOut ? 2 : 1;
    // round 190gj: the single-pass stems' tap (what this insert sends on). Rollup 0.1.28: through trackInput, as 190gp's
    // readers do: a silent insert may end here with zeros it never stored (trackZeros), its buffer then still holding
    // an older block
    if (renderTaps != nullptr)
        copyToRenderTap (t, trackInput (t, 0), trackInput (t, 1), n);

    if (meters != nullptr)
    {
        if (trackZeros (t)) // (round 190gp: its zeros, never stored: the readers read them as zeros)
        {
            meters->accumulate (t, 0.0f, 0.0f);
            meters->capture.push (t, trackInput (t, 0), trackInput (t, 1), n);
        }
        else
        {
            meters->accumulate (t, peakOf (l, n), peakOf (r, n));
            meterPower (meters, t, l, r, n);
            meters->capture.push (t, l, r, n);
        }
    }

    // FL's Current (C) track (round 190mv, DF-82; capture 190mv A1): the selected track's output, after its own meter,
    // goes through the Current track's effects and EQ before the tracks it feeds pull it
    if (state.currentTrack > 0 && t == currentSource.load (std::memory_order_relaxed) && t != state.currentTrack)
    {
        auto* cl = trackBuffer (t, 0);
        auto* cr = trackBuffer (t, 1);
        runCurrentTrack (state, cl, cr, n, meters);
        trackActive[(std::size_t) t] = isSilentBlock (cl, cr, n) ? 2 : 1;
    }
}

void RackRenderer::runCurrentTrack (const RackState& state, float* l, float* r, int n, MeterBank* meters) noexcept
{
    const auto c = state.currentTrack;
    if (c <= 0 || c >= (int) state.song.mixer.size() || foreignTrack (c))
        return;
    const auto& track = state.song.mixer[(std::size_t) c];
    if (track.effects.empty() && (state.song.cleanMixer || ! trackEqMayRun (state, track, c)))
    {
        if (meters != nullptr) // (nothing on it: its meter shows the selected track's output)
        {
            meters->accumulate (c, peakOf (l, n), peakOf (r, n));
            meterPower (meters, c, l, r, n);
        }
        return;
    }
    auto* cl = trackBuffer (c, 0);
    auto* cr = trackBuffer (c, 1);
    std::memcpy (cl, l, sizeof (float) * (std::size_t) n);
    std::memcpy (cr, r, sizeof (float) * (std::size_t) n);
    runEffects (state, c, n);
    applyTrackEq (state, track, c, state.song.cleanMixer, cl, cr, n);
    std::memcpy (l, cl, sizeof (float) * (std::size_t) n);
    std::memcpy (r, cr, sizeof (float) * (std::size_t) n);
    if (meters != nullptr)
    {
        meters->accumulate (c, peakOf (cl, n), peakOf (cr, n));
        meterPower (meters, c, cl, cr, n);
    }
}
// ---- render-ahead (round 190gq, core/RenderAhead.h) ----------------------------------------------------------------

void RackRenderer::resetNoteTools (const RackState& state) noexcept
{
    for (std::size_t c = 0; c < state.arpeggiators.size(); ++c)
        if (state.arpeggiators[c] != nullptr && ! foreignChannel ((int) c))
            state.arpeggiators[c]->reset();
    for (std::size_t c = 0; c < state.echoes.size(); ++c)
        if (state.echoes[c] != nullptr && ! foreignChannel ((int) c))
            state.echoes[c]->reset();
}

int RackRenderer::splitRow() noexcept
{
    if (splitBlock == nullptr || splitChunk >= SplitBlock::maxChunks || splitChunk >= splitBlock->chunks
        || splitBlock->chunkOffset[(std::size_t) splitChunk] != liveInputOffset)
        return -1;
    return splitChunk;
}

void RackRenderer::exportSplit (int n) noexcept
{
    auto& b = *splitBlock;
    if (splitChunk < SplitBlock::maxChunks)
    {
        b.chunkOffset[(std::size_t) splitChunk] = liveInputOffset;
        b.chunks = splitChunk + 1;
    }
    const auto row = std::min (splitChunk, SplitBlock::maxChunks - 1);
    for (int s = 0; s < split->slots; ++s)
    {
        const auto u = split->slotUnit[(std::size_t) s];
        std::uint8_t flag = 0;
        const float* l = nullptr;
        const float* r = nullptr;
        switch (split->slotKind[(std::size_t) s])
        {
            case Split::Kind::channel:
                flag = (std::uint8_t) channelSilent[(std::size_t) u];
                if (flag == 0)
                    l = channelBuffer (u, 0), r = channelBuffer (u, 1);
                break;
            case Split::Kind::track:
                flag = (std::uint8_t) trackActive[(std::size_t) u];
                if (flag != 0)
                    l = trackBuffer (u, 0), r = trackBuffer (u, 1);
                break;
            case Split::Kind::tap:
                flag = (std::uint8_t) tapActive[(std::size_t) u];
                if (flag != 0)
                    l = tapBuffer (u, 0), r = tapBuffer (u, 1);
                break;
        }
        b.flags[(std::size_t) row * Split::maxSlots + (std::size_t) s] = flag;
        // (the samples are always written, zeros for a silent unit: a chunk that does not line up reads them as they are)
        auto* dl = b.audio + ((std::size_t) s * 2) * (std::size_t) b.stride + (std::size_t) liveInputOffset;
        auto* dr = dl + b.stride;
        if (l != nullptr)
        {
            std::memcpy (dl, l, sizeof (float) * (std::size_t) n);
            std::memcpy (dr, r, sizeof (float) * (std::size_t) n);
        }
        else
        {
            std::memset (dl, 0, sizeof (float) * (std::size_t) n);
            std::memset (dr, 0, sizeof (float) * (std::size_t) n);
        }
    }
}

void RackRenderer::importChannel (int c, int n) noexcept
{
    const auto slot = split->channelSlot[(std::size_t) c];
    if (split->exports || slot < 0 || splitBlock == nullptr)
    {
        channelSilent[(std::size_t) c] = 1;
        return;
    }
    const auto row = splitRow();
    if (row < 0)
        ++splitMismatches;
    const auto flag = row >= 0 ? splitBlock->flags[(std::size_t) row * Split::maxSlots + (std::size_t) slot] : (std::uint8_t) 0;
    channelSilent[(std::size_t) c] = (char) flag;
    if (flag != 0)
        return;
    const auto* sl = splitBlock->audio + ((std::size_t) slot * 2) * (std::size_t) splitBlock->stride + (std::size_t) liveInputOffset;
    std::memcpy (channelBuffer (c, 0), sl, sizeof (float) * (std::size_t) n);
    std::memcpy (channelBuffer (c, 1), sl + splitBlock->stride, sizeof (float) * (std::size_t) n);
}

void RackRenderer::importTrack (const RackState& state, int t, int n) noexcept
{
    const auto row = split->exports || splitBlock == nullptr ? -2 : splitRow();
    if (row == -1)
        ++splitMismatches;
    auto take = [&] (int slot, float* l, float* r) -> std::uint8_t {
        if (slot < 0 || row == -2)
            return 0;
        const auto flag = row >= 0 ? splitBlock->flags[(std::size_t) row * Split::maxSlots + (std::size_t) slot] : (std::uint8_t) 1;
        if (flag != 0)
        {
            const auto* sl = splitBlock->audio + ((std::size_t) slot * 2) * (std::size_t) splitBlock->stride + (std::size_t) liveInputOffset;
            std::memcpy (l, sl, sizeof (float) * (std::size_t) n);
            std::memcpy (r, sl + splitBlock->stride, sizeof (float) * (std::size_t) n);
        }
        return flag;
    };
    trackActive[(std::size_t) t] = (char) take (split->trackSlot[(std::size_t) t], trackBuffer (t, 0), trackBuffer (t, 1));
    // its send taps (Fruity Send and the other slot sends, the pre-fader send)
    if ((std::size_t) t < state.slotTap.size())
        for (const auto tap : state.slotTap[(std::size_t) t])
            if (tap >= 0 && tap < RackState::maxSendTaps)
                tapActive[(std::size_t) tap] = (char) take (split->tapSlot[(std::size_t) tap], tapBuffer (tap, 0), tapBuffer (tap, 1));
    if (const auto pre = (std::size_t) t < state.preTap.size() ? state.preTap[(std::size_t) t] : -1; pre >= 0 && pre < RackState::maxSendTaps)
        tapActive[(std::size_t) pre] = (char) take (split->tapSlot[(std::size_t) pre], tapBuffer (pre, 0), tapBuffer (pre, 1));
    for (const auto* taps : { &state.sidePreFxTap, &state.sidePostFxTap }) // (round 190zu-C: its Pre FX / Post FX sidechain taps)
        if (const auto tap = (std::size_t) t < taps->size() ? (*taps)[(std::size_t) t] : -1; tap >= 0 && tap < RackState::maxSendTaps)
            tapActive[(std::size_t) tap] = (char) take (split->tapSlot[(std::size_t) tap], tapBuffer (tap, 0), tapBuffer (tap, 1));
}

void RackRenderer::shareTimesWith (RackRenderer& other) noexcept
{
    units = other.units;
    times = other.times;
    countsAudio = false;
}

void RackRenderer::adoptGlobals (const RackRenderer& from) noexcept
{
    bpm = from.bpm;
    wasPlaying = from.wasPlaying;
    expectedTick = from.expectedTick;
    resumeAudio = from.resumeAudio;
    resumeRestretched = from.resumeRestretched;
    followMutes = from.followMutes;
    playedMutes = from.playedMutes;
    chaseNotes = from.chaseNotes;
    playTruncatedOnTransport = from.playTruncatedOnTransport;
    resetPluginsOnTransport = from.resetPluginsOnTransport;
    userJumpSerial = from.userJumpSerial;
    seenUserJumpSerial = from.seenUserJumpSerial;
    lastState = from.lastState;
    lastChannelCount = from.lastChannelCount;
    lastSerial = from.lastSerial;
    lastProject = from.lastProject;
    automationValues = from.automationValues;
    automatedBend = from.automatedBend;
    automatedBendReset = from.automatedBendReset;
    for (std::size_t w = 0; w < overridden.size(); ++w)
    {
        overridden[w].store (from.overridden[w].load (std::memory_order_relaxed), std::memory_order_relaxed);
        released[w].store (from.released[w].load (std::memory_order_relaxed), std::memory_order_relaxed);
    }
    anyOverridden.store (from.anyOverridden.load (std::memory_order_relaxed), std::memory_order_relaxed);
    anyReleased.store (from.anyReleased.load (std::memory_order_relaxed), std::memory_order_relaxed);
    keepReleasedOnPlay.store (from.keepReleasedOnPlay.load (std::memory_order_relaxed), std::memory_order_relaxed);
    releaseWasPlaying = from.releaseWasPlaying;
    modSeconds = from.modSeconds;
    compensateTick = from.compensateTick;
    compensateTicksPerSample = from.compensateTicksPerSample;
    chunkStartTick = from.chunkStartTick;
    chunkTps = from.chunkTps;
    liveTick = from.liveTick;
    layerTurn = from.layerTurn;
    layerRandom = from.layerRandom;
    chunkTick = from.chunkTick;
    chunkPlaying = from.chunkPlaying;
    transportAt = from.transportAt; // (round 190zj)
    transportTempo = from.transportTempo;
    transportPpq = from.transportPpq;
    transportSerial = from.transportSerial;
    latencyTransport = from.latencyTransport;
    pdcBypassNow = from.pdcBypassNow;
    pdcBypassBefore = from.pdcBypassBefore;
    *scheduledNotes = *from.scheduledNotes;
    liveRoutedCount = 0;
    // Round 190jb: the automation's grid (round 190gh: pieces of 128 inside blocks of 512 counted from where playback
    // started). Without it the part rendered ahead took it as a jump when it engaged in the middle of a song (its load
    // probe under load) and started a grid of its own there: an automated fader then moved at other samples than in the
    // export (the rare export_parity miss "first apart at 3.56 s", -70 dBFS, in 190hn / 190ip)
    gridSample = from.gridSample;
    pieceStart = from.pieceStart;
    gridNextTick = from.gridNextTick;
    flClock = from.flClock; // (round 190tk: FL's tick clock goes on from the same origin)
}

void RackRenderer::adoptAutomationValues (const RackRenderer& from, const int* automations, int count) noexcept
{
    if (automations == nullptr)
    {
        automationValues = from.automationValues;
        return;
    }
    for (int i = 0; i < count; ++i)
        if (const auto a = automations[i]; a >= 0 && a < RackState::maxAutomations)
            automationValues[(std::size_t) a] = from.automationValues[(std::size_t) a];
}

void RackRenderer::adoptUnits (const RackRenderer& from, const char* channels, const char* tracks) noexcept
{
    // issue #399 (round 190vd): the notes the other renderer started on these channels end here now
    if (channels != nullptr)
        scheduledNotes->adoptChannels (*from.scheduledNotes, channels, maxChannels);
    if (channels != nullptr)
        for (std::size_t c = 0; c < (std::size_t) maxChannels; ++c)
        {
            if (channels[c] == 0)
                continue;
            heldNotes[c] = from.heldNotes[c];
            struckNotes[c] = from.struckNotes[c];
            voiceOrders[c] = from.voiceOrders[c];
            automatedBend[c] = from.automatedBend[c];
            layerTurn[c] = from.layerTurn[c];
            if (c < polyLayers.size() && c < from.polyLayers.size())
                polyLayers[c] = from.polyLayers[c];
            slideTicks[c] = from.slideTicks[c]; // (issue #236: a slide in progress goes on where the channel renders now)
            if (auto* mine = propsOf (c), * theirs = from.propsOf (c); mine != nullptr && theirs != nullptr)
                *mine = *theirs; // (the slide in progress and the keys' properties)
            if ((c + 1) * 128 <= layerPick.size() && (c + 1) * 128 <= from.layerPick.size())
                std::copy (from.layerPick.begin() + (std::ptrdiff_t) (c * 128), from.layerPick.begin() + (std::ptrdiff_t) ((c + 1) * 128),
                           layerPick.begin() + (std::ptrdiff_t) (c * 128));
        }
    if (tracks != nullptr)
        for (std::size_t t = 0; t < (std::size_t) maxMixerTracks; ++t)
        {
            if (tracks[t] == 0)
                continue;
            lastTrackGain[t] = from.lastTrackGain[t];
            lastTapGain[t] = from.lastTapGain[t];
            lastMeterGain[t] = from.lastMeterGain[t];
            lastPreGain[t] = from.lastPreGain[t];
            if (t < trackEqs.size() && t < from.trackEqs.size())
                trackEqs[t] = from.trackEqs[t];
            for (std::size_t s = 0; s < (std::size_t) maxEffectSlots; ++s)
            {
                const auto key = t * maxEffectSlots + s;
                if (key < smartDisable.size() && key < from.smartDisable.size())
                    smartDisable[key] = from.smartDisable[key];
                if (key < slotFades.size() && key < from.slotFades.size())
                    slotFades[key] = from.slotFades[key];
                if (key < goalGlideAmount.size() && key < from.goalGlideAmount.size())
                    goalGlideAmount[key] = from.goalGlideAmount[key];
                if (key < goalGlideEffect.size() && key < from.goalGlideEffect.size())
                    goalGlideEffect[key] = from.goalGlideEffect[key];
                if (key < lowLatencySkipped.size() && key < from.lowLatencySkipped.size())
                    lowLatencySkipped[key] = from.lowLatencySkipped[key];
            }
        }
}

// Round 190zq (item 2): channels put in, removed or moved (RackState::channelFrom, by identity): the per-channel state the
// renderer keeps by number goes with its channel; a new channel starts as prepare() leaves one. Before, a channel put in
// before others left every later channel another one's automated bend, layer turn / picks, slide, struck-note values
// (the modulators' Key / Velocity) and PDC zero run (perfbench big200 --editswap N:channel changed the output).
void RackRenderer::moveChannelState (const RackState& state, bool anotherProject) noexcept
{
    auto* m = channelMoveScratch.get();
    if (m == nullptr || m->layerPick.size() != layerPick.size())
        return;
    const auto& from = state.channelFrom;
    const auto origin = [&] (std::size_t c) -> std::size_t {
        const auto f = ! anotherProject && c < from.size() ? from[c] : -1;
        return f >= 0 && f < maxChannels ? (std::size_t) f : std::numeric_limits<std::size_t>::max();
    };
    // (the channels either snapshot has: the rest hold their prepare() state on both sides)
    std::size_t count = std::min<std::size_t> (std::max (from.size(), lastState != nullptr ? lastChannelCount : 0), (std::size_t) maxChannels);
    for (std::size_t c = 0; c < count; ++c)
        if (const auto f = origin (c); f != std::numeric_limits<std::size_t>::max())
            count = std::max (count, f + 1);
    count = std::min (count, (std::size_t) maxChannels);
    std::copy_n (automatedBend.begin(), count, m->bend.begin());
    std::copy_n (layerTurn.begin(), count, m->layerTurn.begin());
    std::copy_n (slideTicks.begin(), count, m->slide.begin());
    std::copy_n (notesStruck.begin(), count, m->notesStruck.begin());
    std::copy_n (lastNoteKey.begin(), count, m->noteKey.begin());
    std::copy_n (lastNoteVelocity.begin(), count, m->noteVelocity.begin());
    std::copy_n (releasingKeys.begin(), count, m->releasing.begin());
    std::copy_n (struckNotes.begin(), count, m->struck.begin());
    std::copy_n (instrumentVoices.begin(), count, m->voices.begin());
    std::copy_n (delayZeros.begin(), count, m->zeros.begin());
    std::copy_n (delayZerosLine.begin(), count, m->zerosLine.begin());
    std::copy_n (stoppedQuiet.begin(), count, m->quiet.begin());
    std::copy_n (stoppedQuietSerial.begin(), count, m->quietSerial.begin());
    std::copy_n (hwMidiOn.begin(), count, m->hwMidi.begin());
    std::copy_n (layerPick.begin(), count * 128, m->layerPick.begin());
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    for (std::size_t c = 0; c < count; ++c)
    {
        const auto f = origin (c);
        const auto kept = f < count;
        automatedBend[c] = kept ? m->bend[f] : nan; // (a new channel: nothing sent yet)
        layerTurn[c] = kept ? m->layerTurn[f] : 0;
        slideTicks[c] = kept ? m->slide[f] : SlideTicks {};
        notesStruck[c] = kept ? m->notesStruck[f] : 0u;
        lastNoteKey[c] = kept ? m->noteKey[f] : std::uint8_t { 0 };
        lastNoteVelocity[c] = kept ? m->noteVelocity[f] : 0.0f;
        releasingKeys[c] = kept ? m->releasing[f] : NoteMask {};
        struckNotes[c] = kept ? m->struck[f] : NoteMask {};
        instrumentVoices[c] = kept ? m->voices[f] : std::int16_t { 0 };
        delayZeros[c] = kept ? m->zeros[f] : 0;
        delayZerosLine[c] = kept ? m->zerosLine[f] : nullptr;
        stoppedQuiet[c] = kept ? m->quiet[f] : 0;
        stoppedQuietSerial[c] = kept ? m->quietSerial[f] : 0u;
        hwMidiOn[c] = kept ? m->hwMidi[f] : char { 0 };
        if (kept)
            std::copy_n (m->layerPick.begin() + (std::ptrdiff_t) (f * 128), 128, layerPick.begin() + (std::ptrdiff_t) (c * 128));
        else
            std::fill_n (layerPick.begin() + (std::ptrdiff_t) (c * 128), 128, (std::int16_t) -1);
    }
    // the keys' properties and the slide in progress (issue #236): the blocks are permuted among the channels that have one
    // (0 … propsCount − 1; ensureProps only adds blocks past it), a new channel gets a left-over block, emptied
    const auto props = std::min<std::size_t> ((std::size_t) propsCount.load (std::memory_order_acquire), (std::size_t) maxChannels);
    for (std::size_t c = 0; c < props; ++c)
    {
        m->props[c] = channelProps[c].load (std::memory_order_relaxed);
        m->propsTaken[c] = 0;
    }
    for (std::size_t c = 0; c < props; ++c)
    {
        const auto f = origin (c);
        m->propsNew[c] = f < props && m->propsTaken[f] == 0 ? m->props[f] : nullptr;
        if (m->propsNew[c] != nullptr)
            m->propsTaken[f] = 1;
    }
    std::size_t spare = 0;
    for (std::size_t c = 0; c < props; ++c)
        if (m->propsNew[c] == nullptr)
        {
            while (spare < props && m->propsTaken[spare] != 0)
                ++spare;
            if (spare >= props) // (cannot happen: as many blocks as channels)
            {
                m->propsNew[c] = m->props[c];
                continue;
            }
            m->propsTaken[spare] = 1;
            m->propsNew[c] = m->props[spare];
            *m->propsNew[c] = {};
        }
    for (std::size_t c = 0; c < props; ++c) // (never null on the way: each store hands a whole block)
        channelProps[c].store (m->propsNew[c], std::memory_order_release);
}

void RackRenderer::moveTracks (const RackState& state, bool anotherProject) noexcept
{
    auto* m = moveScratch.get();
    if (m == nullptr || m->eqs.size() != trackEqs.size() || m->smart.size() != smartDisable.size() || m->fades.size() != slotFades.size()
        || m->glide.size() != goalGlideAmount.size() || m->glideEffect.size() != goalGlideEffect.size() || m->lowLatency.size() != lowLatencySkipped.size())
        return;
    m->trackGain = lastTrackGain;
    m->tapGain = lastTapGain;
    m->meterGain = lastMeterGain;
    m->preGain = lastPreGain;
    std::copy (trackEqs.begin(), trackEqs.end(), m->eqs.begin());
    std::copy (smartDisable.begin(), smartDisable.end(), m->smart.begin());
    std::copy (slotFades.begin(), slotFades.end(), m->fades.begin());
    std::copy (goalGlideAmount.begin(), goalGlideAmount.end(), m->glide.begin());
    std::copy (goalGlideEffect.begin(), goalGlideEffect.end(), m->glideEffect.begin());
    std::copy (lowLatencySkipped.begin(), lowLatencySkipped.end(), m->lowLatency.begin());
    // (a new insert or slot starts as prepare() leaves one)
    const MixerMatrix none { std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 0.0f };
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    for (std::size_t t = 0; t < (std::size_t) maxMixerTracks; ++t)
    {
        const auto from = ! anotherProject && t < state.trackFrom.size() ? state.trackFrom[t] : -1;
        const auto was = from >= 0 && from < maxMixerTracks ? (std::size_t) from : std::numeric_limits<std::size_t>::max();
        const auto kept = was < (std::size_t) maxMixerTracks;
        lastTrackGain[t] = kept ? m->trackGain[was] : none;
        lastTapGain[t] = kept ? m->tapGain[was] : none;
        lastMeterGain[t] = kept ? m->meterGain[was] : none;
        lastPreGain[t] = kept ? m->preGain[was] : nan;
        if (t < trackEqs.size())
            trackEqs[t] = kept && was < m->eqs.size() ? m->eqs[was] : TrackEqState {};
        for (std::size_t s = 0; s < (std::size_t) maxEffectSlots; ++s)
        {
            const auto key = t * (std::size_t) maxEffectSlots + s;
            const auto slot = ! anotherProject && t < state.slotFrom.size() && s < state.slotFrom[t].size() ? state.slotFrom[t][s] : std::pair { -1, -1 };
            const auto old = slot.first >= 0 && slot.first < maxMixerTracks && slot.second >= 0 && slot.second < maxEffectSlots
                                 ? (std::size_t) slot.first * (std::size_t) maxEffectSlots + (std::size_t) slot.second
                                 : std::numeric_limits<std::size_t>::max();
            if (key < smartDisable.size())
                smartDisable[key] = old < m->smart.size() ? m->smart[old] : SmartDisableState {};
            if (key < slotFades.size())
                slotFades[key] = old < m->fades.size() ? m->fades[old] : SlotFade {};
            if (key < goalGlideAmount.size())
                goalGlideAmount[key] = old < m->glide.size() ? m->glide[old] : nan;
            if (key < goalGlideEffect.size())
                goalGlideEffect[key] = old < m->glideEffect.size() ? m->glideEffect[old] : nullptr;
            if (key < lowLatencySkipped.size())
                lowLatencySkipped[key] = old < m->lowLatency.size() ? m->lowLatency[old] : (char) 0;
        }
    }
}

void RackRenderer::silenceChannels (const RackState& state, const char* channels) noexcept
{
    scheduledNotes->forgetChannels (channels, maxChannels); // (round 190vd: their notes were ended here)
    for (std::size_t c = 0; c < state.instruments.size() && c < (std::size_t) maxChannels; ++c)
    {
        if (channels[c] == 0 || foreignChannel ((int) c))
            continue;
        if (state.instruments[c] != nullptr)
            state.instruments[c]->allNotesOff();
        heldNotes[c] = {};
        struckNotes[c] = {};
        voiceOrders[c].clear();
        if (c < polyLayers.size())
            polyLayers[c].clear();
        if (auto* block = propsOf (c))
            block->slide.count = 0; // (issue #236)
        if ((c + 1) * 128 <= layerPick.size())
            std::fill (layerPick.begin() + (std::ptrdiff_t) (c * 128), layerPick.begin() + (std::ptrdiff_t) ((c + 1) * 128), (std::int16_t) -1);
        if (c < state.arpeggiators.size() && state.arpeggiators[c] != nullptr)
            state.arpeggiators[c]->reset();
        if (c < state.echoes.size() && state.echoes[c] != nullptr)
            state.echoes[c]->reset();
    }
    // issue #493 (round 190xm): the transport goes on (render-ahead dropped its blocks: a drop the window did not foresee,
    // no jump): the audio clips in progress on these channels start again where it is, as after an edit of the clips
    // (before, they stayed silent until the next Stop / Play or jump)
    followClips = true;
}

// --- round 190un (issue #381): the live engine's deferred stretch renders (core/StretchDefer.h) ------------------------------

std::shared_ptr<const SampleData> playedSample (const ChannelDef& channel, double bpm, const RackState::Factories& factories,
                                               std::vector<std::shared_ptr<const SampleData>>* keep)
{
    return playedSampleOf (channel, bpm, factories, keep);
}

std::string stretchRequestKey (const ChannelDef& channel, double bpm)
{
    const auto& s = channel.sampler;
    std::string key = channel.samplePath;
    char text[48];
    const auto add = [&] (double v) {
        std::snprintf (text, sizeof text, "|%.17g", v);
        key += text;
    };
    add ((double) channel.instrument);
    add (bpm);
    add ((double) s.stretchBeats);
    add ((double) s.stretchMethod);
    add ((double) s.stretchPitch);
    add ((double) s.warp.size());
    for (const auto& w : s.warp)
    {
        add (w.seconds);
        add (w.beats);
    }
    key += stretchOptionsKey (stretchOptionsOf (s), s.stretchMethod);
    // (the warp modes' every setting, not only those stretchOptionsKey keeps: a key a little too fine only costs a render)
    const auto& m = s.warpModes;
    for (const auto v : { (double) m.warpLaw, (double) m.beatsLaw, (double) m.beatsPreserve, (double) m.beatsLoop, (double) m.beatsEnvelope,
                          (double) m.tonesGrain, (double) m.textureGrain, (double) m.textureFlux, (double) m.complexPro, (double) m.proFormants,
                          (double) m.proEnvelope })
        add (v);
    auto span = s;
    if (channel.instrument == InstrumentKind::audioClip)
        span.regionStart = 0.0f, span.regionEnd = 1.0f;
    key += "|" + precompute::variantKey (span, channel.instrument == InstrumentKind::audioClip);
    if (channel.instrument == InstrumentKind::audioClip)
        key += "|" + polyedit::stateKey (channel.polyEdit);
    return key;
}

bool stretchDeferrable (const ChannelDef& before, const ChannelDef& now) noexcept
{
    const auto sampleLike = [] (const ChannelDef& c) {
        return (c.instrument == InstrumentKind::sampler || c.instrument == InstrumentKind::audioClip) && c.zones.empty() && ! c.samplePath.empty()
               && ! flmslicer::isChannel (c) && ! flmdw::isChannel (c);
    };
    // (before: its own stretch, or none — keep pitch turned on by Auto-warp or a stretch mode; now: a stretch to render)
    return sampleLike (before) && sampleLike (now) && now.sampler.keepPitch && now.sampler.stretchBeats > 0.0f
           && (! before.sampler.keepPitch || before.sampler.stretchBeats > 0.0f) && before.instrument == now.instrument
           && before.samplePath == now.samplePath;
}
} // namespace lynx
