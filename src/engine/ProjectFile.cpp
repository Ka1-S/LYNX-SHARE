#include "engine/ProjectFile.h"
#include "core/FlpExport.h"
#include "core/NoteFinePitch.h"

#include <cstring>
#include "engine/SafeText.h"
#include "engine/SafeJson.h" // round 190wx: depth-checked JSON (G-1)
#include "ui/I18n.h"
#include "engine/SafeWrite.h"
#include "core/Utf8Clean.h" // (round 190wc, audit B4-1)
#include "core/AutomationModes.h" // round 190pa (P21)
#include "core/Sections.h"
#include "core/ChordLane.h"
#include "core/EditorScale.h"
#include "core/ClipEnvelope.h"
#include "core/WarpModes.h"
#include "core/LiveInput.h"
#include "core/FlCurve.h"
#include "core/Preferences.h"

#include "core/ClipLauncher.h"
#include "core/Groove.h"
#include "core/MissingFiles.h"
#include "core/PatternBlocks.h"
#include "core/SessionIds.h"

#include "core/MeterGrid.h"
#include "core/MixerOps.h"
#include "core/PlaylistOps.h"
#include "core/NoteEdit.h" // round 190jf: normalizeFolders
#include "core/NoteRepeat.h" // issue #208
#include "core/NoteConditions.h" // round 190pm
#include "core/ItemNotes.h" // round 190tj (issue #358)

#include <algorithm>
#include <map>
#include <tuple>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <iomanip>
#include <locale>
#include <sstream>

#include "core/EditorPolish.h"
#include "core/Effects.h"
#include "core/Rack.h"
#include "core/FruityBasicFx.h"
#include "core/PluginSubstitutes.h"
#include "core/ProjectKey.h"
#include "core/ProjectSafety.h"
#include "core/CrashReport.h" // round 190wx: repairUtf8
#include "core/RemotePlugins.h"
#include "core/RowGrid.h" // round 190y6 (issue #451)
#include "core/SessionOps.h"
#include "core/Surround.h"
#include "engine/Text.h"

namespace lynx::ProjectFile
{
namespace
{
// Remote project documents retain model precision; ordinary saved files keep their compact numbers.
thread_local bool exactNumbers = false;
double projectNumber (float value, float scale)
{
    return exactNumbers ? (double) value : juce::roundToInt (value * scale) / (double) scale;
}
juce::String projectFloatString (float value, int decimals)
{
    if (! exactNumbers) return juce::String (value, decimals);
    std::ostringstream text;
    text.imbue (std::locale::classic());
    text << std::setprecision (std::numeric_limits<float>::max_digits10) << std::defaultfloat << value;
    return juce::String (text.str());
}

// cutoff/pitch envelopes: [amount, attack, hold, decay, sustain, release(, shape)]; only the active ones
void writeEnvelopes (juce::DynamicObject& o, const ModEnvelope& filter, const ModEnvelope& pitch)
{
    for (auto [name, env] : { std::pair { "filterEnv", &filter }, { "pitchEnv", &pitch } })
        if (env->amount != 0.0f)
        {
            juce::Array<juce::var> values { env->amount, env->attack, env->hold, env->decay, env->sustain, env->release };
            if (env->shape != 0)
                values.add (env->shape);
            o.setProperty (name, values);
        }
}

void readEnvelopes (const juce::var& o, ModEnvelope& filter, ModEnvelope& pitch)
{
    for (auto [name, env, limit] : { std::tuple { "filterEnv", &filter, 10.0f }, { "pitchEnv", &pitch, 48.0f } })
        if (const auto& e = o[name]; e.isArray() && (e.size() == 6 || e.size() == 7))
        {
            const auto shape = e.size() == 7 ? juce::jlimit (0, 1, (int) e[6]) : 0;
            auto time = [&] (int i) { return juce::jlimit (0.0f, shape == 1 ? 50.0f : 20.0f, (float) (double) e[i]); };
            *env = { juce::jlimit (-limit, limit, (float) (double) e[0]), time (1), time (2), time (3),
                     juce::jlimit (0.0f, 1.0f, (float) (double) e[4]), time (5), shape };
        }
}

// channel LFOs: only the active ones, [target, amount, period, synced, shape, delay, fade-in]
void writeLfos (juce::DynamicObject& o, const std::array<ChannelLfo, lfoTargets>& lfo)
{
    juce::Array<juce::var> list;

    for (int i = 0; i < lfoTargets; ++i)
        if (const auto& l = lfo[(std::size_t) i]; l.amount != 0.0f)
        {
            juce::Array<juce::var> values { i, l.amount, l.period, l.sync, l.shape, l.delay, l.attack, l.global };
            if (l.secondsTiming)
                values.add (true);
            list.add (values);
        }

    if (! list.isEmpty())
        o.setProperty ("lfo", list);
}

void readLfos (const juce::var& o, std::array<ChannelLfo, lfoTargets>& lfo)
{
    if (auto* list = o["lfo"].getArray())
        for (const auto& e : *list)
            if (e.isArray() && e.size() >= 7)
                if (const auto i = (int) e[0]; i >= 0 && i < lfoTargets)
                    lfo[(std::size_t) i] = { juce::jlimit (-48.0f, 48.0f, (float) (double) e[1]), juce::jlimit (0.005f, 64.0f, (float) (double) e[2]),
                                             (bool) e[3], juce::jlimit (0, 2, (int) e[4]), juce::jlimit (0.0f, 64.0f, (float) (double) e[5]),
                                             juce::jlimit (0.0f, 64.0f, (float) (double) e[6]), e.size() >= 8 && (bool) e[7],
                                             e.size() >= 9 && (bool) e[8] };
}

const char* instrumentId (InstrumentKind k)
{
    switch (k)
    {
        case InstrumentKind::kick: return "kick";
        case InstrumentKind::snare: return "snare";
        case InstrumentKind::hat: return "hat";
        case InstrumentKind::clap: return "clap";
        case InstrumentKind::synth: return "synth";
        case InstrumentKind::sampler: return "sampler";
        case InstrumentKind::audioClip: return "audioClip";
        case InstrumentKind::plugin: return "plugin";
        case InstrumentKind::controller: return "controller";
        case InstrumentKind::sakura: return "sakura";
        case InstrumentKind::drumpad: return "drumpad";
        case InstrumentKind::boobass: return "boobass";
        case InstrumentKind::drumsynth: return "drumsynth";
        case InstrumentKind::harmless: return "harmless";
        case InstrumentKind::sytrus: return "sytrus";
        case InstrumentKind::harmor: return "harmor";
        case InstrumentKind::gms: return "gms";
        case InstrumentKind::morphine: return "morphine";
        case InstrumentKind::ogun: return "ogun";
        case InstrumentKind::minisynth: return "minisynth";
        case InstrumentKind::dx10: return "dx10";
        case InstrumentKind::kepler: return "kepler";
        case InstrumentKind::poizone: return "poizone";
        case InstrumentKind::fruitkick: return "fruitkick";
        case InstrumentKind::bassdrum: return "bassdrum";
        case InstrumentKind::toxic: return "toxic";
        case InstrumentKind::threeosc: return "threeosc";
        case InstrumentKind::autogun: return "autogun";
        case InstrumentKind::transistorbass: return "transistorbass";
        case InstrumentKind::simsynth: return "simsynth";
        case InstrumentKind::wasp: return "wasp";
        case InstrumentKind::plucked: return "plucked";
        case InstrumentKind::beepmap: return "beepmap";
        case InstrumentKind::sawer: return "sawer";
        case InstrumentKind::flkeys: return "flkeys";
        case InstrumentKind::granulizer: return "granulizer";
        case InstrumentKind::drumaxx: return "drumaxx";
        case InstrumentKind::slayer: return "slayer";
        case InstrumentKind::fruitydance: return "fruitydance";
        case InstrumentKind::directwave: return "directwave";
        case InstrumentKind::midiOut: return "midiOut";
        case InstrumentKind::patcher: return "patcher";
        case InstrumentKind::soundfont: return "soundfont";
        case InstrumentKind::layer: return "layer";
        case InstrumentKind::dashboard: return "dashboard";
        case InstrumentKind::voltage: return "voltage";
        case InstrumentKind::vfx: return "vfx";
        case InstrumentKind::videoplayer: return "videoplayer";
        case InstrumentKind::keplerExo: return "keplerexo";
        case InstrumentKind::wavetraveller: return "wavetraveller";
        case InstrumentKind::fruityslicer: return "fruityslicer";
        case InstrumentKind::slicex: return "slicex";
        case InstrumentKind::fpc: return "fpc";
        case InstrumentKind::pocketSuperSaw: return "pocketsupersaw";
        case InstrumentKind::tetra: return "tetra";
        case InstrumentKind::helix: return "helix";
        case InstrumentKind::braid: return "braid"; // round 190ko
        case InstrumentKind::lynxModel: return "lynxmodel"; // round 190ni
    }
    return "synth";
}

InstrumentKind instrumentFromId (const juce::String& id)
{
    for (auto k : { InstrumentKind::kick, InstrumentKind::snare, InstrumentKind::hat, InstrumentKind::clap,
                    InstrumentKind::synth, InstrumentKind::sampler, InstrumentKind::audioClip,
                    InstrumentKind::plugin, InstrumentKind::controller, InstrumentKind::sakura, InstrumentKind::drumpad, InstrumentKind::boobass,
                    InstrumentKind::drumsynth, InstrumentKind::harmless, InstrumentKind::sytrus, InstrumentKind::harmor,
                    InstrumentKind::gms, InstrumentKind::morphine, InstrumentKind::ogun, InstrumentKind::minisynth, InstrumentKind::dx10, InstrumentKind::kepler, InstrumentKind::poizone,
                    InstrumentKind::fruitkick, InstrumentKind::bassdrum, InstrumentKind::toxic,
                    InstrumentKind::threeosc, InstrumentKind::autogun, InstrumentKind::transistorbass,
                    InstrumentKind::simsynth, InstrumentKind::wasp, InstrumentKind::plucked, InstrumentKind::beepmap, InstrumentKind::sawer, InstrumentKind::flkeys,
                    InstrumentKind::granulizer, InstrumentKind::drumaxx, InstrumentKind::slayer, InstrumentKind::fruitydance, InstrumentKind::directwave, InstrumentKind::midiOut, InstrumentKind::patcher, InstrumentKind::soundfont, InstrumentKind::layer, InstrumentKind::dashboard, InstrumentKind::voltage, InstrumentKind::vfx, InstrumentKind::videoplayer, InstrumentKind::keplerExo, InstrumentKind::wavetraveller, InstrumentKind::fruityslicer, InstrumentKind::slicex, InstrumentKind::fpc, InstrumentKind::pocketSuperSaw, InstrumentKind::tetra, InstrumentKind::helix, InstrumentKind::braid, InstrumentKind::lynxModel })
        if (id == instrumentId (k))
            return k;

    return InstrumentKind::synth;
}

// (round 190wc, audit B4-1: every text the project writes is valid UTF-8, a bad piece U+FFFD; core/Utf8Clean.h)
juce::String str (const std::string& s)
{
    if (utf8clean::isValid (s))
        return lynx::utf8text::toJuce (s);
    const auto clean = utf8clean::valid (s);
    return lynx::utf8text::toJuce (clean);
}

const char* effectId (EffectKind k)
{
    switch (k)
    {
        case EffectKind::eq: return "eq";
        case EffectKind::compressor: return "compressor";
        case EffectKind::delay: return "delay";
        case EffectKind::reverb: return "reverb";
        case EffectKind::plugin: return "plugin";
        case EffectKind::limiter: return "limiter";
        case EffectKind::filter: return "filter";
        case EffectKind::distortion: return "distortion";
        case EffectKind::chorus: return "chorus";
        case EffectKind::parametricEq: return "peq";
        case EffectKind::utility: return "utility";
        case EffectKind::volumeGate: return "volumeGate";
        case EffectKind::peakController: return "peakController";
        case EffectKind::pitchShift: return "pitchShift";
        case EffectKind::freqShift: return "freqShift";
        case EffectKind::parallel: return "parallel";
        case EffectKind::patcher: return "patcher";
        case EffectKind::lofi: return "lofi";
        case EffectKind::effector: return "effector";
        case EffectKind::crossover: return "crossover";
        case EffectKind::rhythmGain: return "rhythmGain";
        case EffectKind::autoPan: return "autoPan";
        case EffectKind::vocoder: return "vocoder";
        case EffectKind::pitchCorrect: return "pitchCorrect";
        case EffectKind::squeeze: return "squeeze";
        case EffectKind::vintagePhaser: return "vintagePhaser";
        case EffectKind::vocodex: return "vocodex";
        case EffectKind::maximus: return "maximus";
        case EffectKind::fruityLimiter: return "fruityLimiter";
        case EffectKind::fruityCompressor: return "fruityCompressor";
        case EffectKind::fruityWaveShaper: return "fruityWaveShaper";
        case EffectKind::fruitySoftClipper: return "fruitySoftClipper";
        case EffectKind::fruityPanOMatic: return "fruityPanOMatic";
        case EffectKind::fruityBalance: return "fruityBalance";
        case EffectKind::fruityBloodOverdrive: return "fruityBloodOverdrive";
        case EffectKind::reeverb2: return "reeverb2";
        case EffectKind::reeverb1: return "reeverb1";
        case EffectKind::fruityDelay2: return "fruityDelay2";
        case EffectKind::fruityDelay3: return "fruityDelay3";
        case EffectKind::stereoShaper: return "stereoShaper";
        case EffectKind::stereoEnhancer: return "stereoEnhancer";
        case EffectKind::transientProcessor: return "transientProcessor";
        case EffectKind::spreader: return "spreader";
        case EffectKind::fruityChorus: return "fruityChorus";
        case EffectKind::hyperChorus: return "hyperChorus";
        case EffectKind::vintageChorus: return "vintageChorus";
        case EffectKind::grossBeat: return "grossBeat";
        case EffectKind::fruityDelayBank: return "fruityDelayBank";
        case EffectKind::fruityMultiband: return "fruityMultiband";
        case EffectKind::fruityFastDist: return "fruityFastDist";
        case EffectKind::fruityFlangus: return "fruityFlangus";
        case EffectKind::fruityFlanger: return "fruityFlanger";
        case EffectKind::luxeVerb: return "luxeVerb";
        case EffectKind::convolver: return "convolver";
        case EffectKind::equo: return "equo";
        case EffectKind::flPitchShifter: return "flPitchShifter";
        case EffectKind::frequencySplitter: return "frequencySplitter";
        case EffectKind::fruityFastLP: return "fruityFastLP";
        case EffectKind::fruityFreeFilter: return "fruityFreeFilter";
        case EffectKind::fruityFilter: return "fruityFilter";
        case EffectKind::hardcore: return "hardcore";
        case EffectKind::distructor: return "distructor";
        case EffectKind::multibandDelay: return "multibandDelay";
        case EffectKind::lovePhilter: return "lovePhilter";
        case EffectKind::newtone: return "newtone";
        case EffectKind::newtime: return "newtime";
        case EffectKind::facetEq: return "facetEq";
        case EffectKind::apexLimiter: return "apexLimiter";
        case EffectKind::ridgeStrip: return "ridgeStrip";
        case EffectKind::glowLeveler: return "glowLeveler";
        case EffectKind::hushDeEsser: return "hushDeEsser";
        case EffectKind::aether: return "aether";
        case EffectKind::ember: return "ember";
        case EffectKind::kilnChannel: return "kilnChannel";
        case EffectKind::fretChannel: return "fretChannel";
        case EffectKind::shellChannel: return "shellChannel";
        case EffectKind::pocketDistortion: return "pocketDistortion";
        case EffectKind::pocketLimiterClassic: return "pocketLimiterClassic";
        case EffectKind::pocketLimiter: return "pocketLimiter";
        case EffectKind::pocketLeveller: return "pocketLeveller";
        case EffectKind::pocketGate: return "pocketGate";
        case EffectKind::pocketTranceDelay: return "pocketTranceDelay";
        case EffectKind::pocketTapeDelay: return "pocketTapeDelay";
        case EffectKind::pocketMultiFx: return "pocketMultiFx";
        case EffectKind::strikeShaper: return "strikeShaper";
        case EffectKind::pocketAutoduck: return "pocketAutoduck";
        case EffectKind::pocketChorus: return "pocketChorus";
        case EffectKind::pocketSpacer: return "pocketSpacer";
        case EffectKind::pocketStereoizer: return "pocketStereoizer";
        case EffectKind::pocketWowFlutter: return "pocketWowFlutter";
        case EffectKind::pocketPhaser: return "pocketPhaser";
        case EffectKind::pocketFlanger: return "pocketFlanger";
        case EffectKind::pocketTremolo: return "pocketTremolo";
        case EffectKind::pocketWaveshaper: return "pocketWaveshaper";
        case EffectKind::pocketCompressor: return "pocketCompressor";
        case EffectKind::pocketSpreader: return "pocketSpreader";
        case EffectKind::pocketComb: return "pocketComb";
        case EffectKind::pocketMultiband: return "pocketMultiband";
        case EffectKind::pocketTapeStop: return "pocketTapeStop";
        case EffectKind::pocketEq: return "pocketEq"; // round 190dw
        case EffectKind::pocketGraphicEq: return "pocketGraphicEq"; // round 190dw
        case EffectKind::pocketFilter: return "pocketFilter"; // round 190dw
        case EffectKind::pocketReverbClassic: return "pocketReverbClassic"; // round 190dw
        case EffectKind::pocketReverb2: return "pocketReverb2"; // round 190dw
        case EffectKind::pocketReverb: return "pocketReverb"; // round 190dw
        case EffectKind::rackMixer: return "rackMixer";
        case EffectKind::edison: return "edison";
        case EffectKind::anvilBus: return "anvilBus";
        case EffectKind::corrode: return "corrode"; // round 190kk
        case EffectKind::soundboard: return "soundboard"; // round 190kk
        case EffectKind::platter: return "platter"; // round 190kk
        case EffectKind::timeprism: return "timeprism"; // round 190ko
        case EffectKind::harmonia: return "harmonia"; // round 190ko
        case EffectKind::diptych: return "diptych"; // round 190vk
        case EffectKind::surroundPanner: return "surroundPanner"; // round 190ya (issue #289)
        case EffectKind::lynxTune: return "lynxTune";
        case EffectKind::fruityPhaser: return "fruityPhaser";
        case EffectKind::epochVerb: return "epochVerb";
        case EffectKind::atrium: return "atrium";
        case EffectKind::foilPlate: return "foilPlate";
        case EffectKind::nebula: return "nebula";
        case EffectKind::halo: return "halo";
        case EffectKind::horizon: return "horizon";
        case EffectKind::echoform: return "echoform";
        case EffectKind::spiralEcho: return "spiralEcho";
        case EffectKind::orbit: return "orbit";
        case EffectKind::latticeMod: return "latticeMod";
        case EffectKind::fruitySend: return "fruitySend";
        case EffectKind::crestCompressor: return "crestCompressor";
        case EffectKind::prismMultiband: return "prismMultiband";
        case EffectKind::sentryGate: return "sentryGate";
        case EffectKind::quellDenoiser: return "quellDenoiser";
        case EffectKind::geminiDoubler: return "geminiDoubler";
        case EffectKind::formulaController: return "formulaController";
        case EffectKind::voiceShift: return "voiceShift";
        case EffectKind::emphasizer: return "emphasizer";
        case EffectKind::flEmphasis: return "flEmphasis";
        case EffectKind::flFrequencyShifter: return "flFrequencyShifter";
        case EffectKind::flLowLifter: return "flLowLifter";
        case EffectKind::flPhaseInverter: return "flPhaseInverter";
        case EffectKind::flCenter: return "flCenter";
        case EffectKind::flBassBoost: return "flBassBoost";
        case EffectKind::fl7BandEq: return "fl7BandEq";
        case EffectKind::flDelay1: return "flDelay1";
        case EffectKind::hardwareInsert: return "hardwareInsert";
        case EffectKind::fruityMute2: return "fruityMute2";
        case EffectKind::bigClock: return "bigClock";
        case EffectKind::tuner: return "tuner";
        case EffectKind::htmlNotebook: return "htmlNotebook";
        case EffectKind::scratcher: return "fruityScratcher";
        case EffectKind::transmitter: return "transmitter";
        case EffectKind::flTransporter: return "flTransporter";
        case EffectKind::waveCandy: return "waveCandy";
        case EffectKind::visualizer: return "visualizer";
        case EffectKind::xyController: return "xyController";
        case EffectKind::xyzController: return "xyzController";
        case EffectKind::controlSurface: return "controlSurface";
    }
    return "eq";
}

juce::var pluginToVar (const PluginRef& p)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("id", str (p.id));
    o->setProperty ("name", str (p.name));
    o->setProperty ("state", str (p.state));
    // an .flp plugin reference not resolved here (kept by a LYNX substitute): every field, the state byte for byte
    if (p.foreign.format != ForeignPlugin::Format::none)
        o->setProperty ("foreign", str (foreignToText (p.foreign)));
    if (p.fixedBuffers)
        o->setProperty ("fixedBuffers", true);
    if (p.separateProcess)
        o->setProperty ("separateProcess", true);
    if (! p.threaded)
        o->setProperty ("threaded", false);
    if (p.maxSizeBuffers)
        o->setProperty ("maxSizeBuffers", true);
    if (! p.allowSmartDisable)
        o->setProperty ("allowSmartDisable", false);
    if (p.hostMaxBuffer)
        o->setProperty ("hostMaxBuffer", true);
    if (p.midiInPort >= 0)
        o->setProperty ("midiInPort", p.midiInPort);
    if (p.midiOutPort >= 0)
        o->setProperty ("midiOutPort", p.midiOutPort);
    if (! p.notifyRender)
        o->setProperty ("notifyRender", false);
    if (! p.recordOwnNotes) // (round 190ks)
        o->setProperty ("recordOwnNotes", false);
    if (p.latencyOverrideMs >= 0.0f)
        o->setProperty ("latencyMs", p.latencyOverrideMs);
    // the round-151 wrapper options, when not FL's defaults
    if (! p.releaseVelocity)
        o->setProperty ("releaseVelocity", false);
    if (p.sendBendRange)
        o->setProperty ("sendBendRange", true);
    if (p.bendRange != 12)
        o->setProperty ("bendRange", p.bendRange);
    if (p.modXAftertouch)
        o->setProperty ("modXAftertouch", true);
    if (p.mpe) // issue #108
        o->setProperty ("mpe", true);
    if (! p.allNotesOffOnStop)
        o->setProperty ("allNotesOffOnStop", false);
    if (! p.resetOnFlush)
        o->setProperty ("resetOnFlush", false);
    if (! p.sendLoopPosition)
        o->setProperty ("sendLoopPosition", false);
    if (p.allowHostKeys)
        o->setProperty ("allowHostKeys", true);
    if (p.hostKeysFirst)
        o->setProperty ("hostKeysFirst", true);
    if (! p.dpiAware) // FL's wrapper Settings › GUI (round 190oh)
        o->setProperty ("dpiAware", false);
    if (p.scaleEditorDimensions)
        o->setProperty ("scaleEditorDimensions", true);
    if (p.bitSize != 0)
        o->setProperty ("bitSize", p.bitSize);
    if (! p.processInactive)
        o->setProperty ("processInactive", false);
    // Processing › Connections (round 188d): [offset, active] per output / input, up to the last one that is not the
    // default
    for (const auto& [key, source] : { std::pair { "outputs", &p.outputs }, std::pair { "inputs", &p.inputs } })
    {
        auto routes = *source;
        while (! routes.empty() && routes.back() == PluginOutputRoute {})
            routes.pop_back();
        if (routes.empty())
            continue;
        juce::Array<juce::var> list;
        for (const auto& r : routes)
            list.add (juce::Array<juce::var> { r.offset, (int) r.active });
        o->setProperty (key, list);
    }
    if (p.detached) // issue #116 (saved only when not the default)
        o->setProperty ("detached", true);
    // Online Sessions P5-A1 (round 190ai): a plugin the session's host plays for everyone, and its parameter values
    if (p.playedBy != 0)
        o->setProperty ("playedBy", (juce::int64) p.playedBy);
    if (! p.values.empty())
    {
        juce::Array<juce::var> values; // [index, value, index, value, ...]
        for (const auto& [index, value] : p.values)
        {
            values.add (index);
            values.add ((double) value);
        }
        o->setProperty ("values", values);
    }
    if (p.pinned) // round 190ao (saved only when on)
        o->setProperty ("pinnedOnTop", true);
    if (p.velocityMode != 0) // round 190ao (saved only when the plugin has its own velocity setting)
    {
        o->setProperty ("velocityMode", p.velocityMode);
        o->setProperty ("fixedVelocity", p.fixedVelocity);
    }
    return juce::var (o.release());
}

PluginRef pluginFromVar (const juce::var& v)
{
    PluginRef p;
    p.id = v["id"].toString().toStdString();
    p.name = v["name"].toString().toStdString();
    p.state = v["state"].toString().toStdString();
    if (v.hasProperty ("foreign") && ! foreignFromText (v["foreign"].toString().toStdString(), p.foreign))
        p.foreign = {};
    p.fixedBuffers = (bool) v.getProperty ("fixedBuffers", false);
    p.separateProcess = (bool) v.getProperty ("separateProcess", false);
    p.detached = (bool) v.getProperty ("detached", false);
    p.pinned = (bool) v.getProperty ("pinnedOnTop", false);
    p.velocityMode = prefs::clampPluginVelocityMode ((int) v.getProperty ("velocityMode", 0));
    p.fixedVelocity = prefs::clampFixedVelocity ((int) v.getProperty ("fixedVelocity", prefs::defaultFixedVelocity));
    p.threaded = (bool) v.getProperty ("threaded", true);
    p.maxSizeBuffers = (bool) v.getProperty ("maxSizeBuffers", false);
    p.allowSmartDisable = (bool) v.getProperty ("allowSmartDisable", true);
    p.hostMaxBuffer = (bool) v.getProperty ("hostMaxBuffer", false);
    p.midiInPort = juce::jlimit (-1, 255, (int) v.getProperty ("midiInPort", -1));
    p.midiOutPort = juce::jlimit (-1, 255, (int) v.getProperty ("midiOutPort", -1));
    p.notifyRender = (bool) v.getProperty ("notifyRender", true);
    p.recordOwnNotes = (bool) v.getProperty ("recordOwnNotes", true); // (round 190ks)
    p.latencyOverrideMs = v.hasProperty ("latencyMs") ? juce::jlimit (0.0f, 2000.0f, (float) (double) v["latencyMs"]) : -1.0f;
    p.releaseVelocity = (bool) v.getProperty ("releaseVelocity", true);
    p.sendBendRange = (bool) v.getProperty ("sendBendRange", false);
    p.bendRange = juce::jlimit (1, 48, (int) v.getProperty ("bendRange", 12));
    p.modXAftertouch = (bool) v.getProperty ("modXAftertouch", false);
    p.mpe = (bool) v.getProperty ("mpe", false);
    p.allNotesOffOnStop = (bool) v.getProperty ("allNotesOffOnStop", true);
    p.resetOnFlush = (bool) v.getProperty ("resetOnFlush", true);
    p.sendLoopPosition = (bool) v.getProperty ("sendLoopPosition", true);
    p.allowHostKeys = (bool) v.getProperty ("allowHostKeys", false);
    p.hostKeysFirst = (bool) v.getProperty ("hostKeysFirst", false);
    p.dpiAware = (bool) v.getProperty ("dpiAware", true);
    p.scaleEditorDimensions = (bool) v.getProperty ("scaleEditorDimensions", false);
    p.bitSize = (int) v.getProperty ("bitSize", 0);
    if (p.bitSize != 32 && p.bitSize != 64)
        p.bitSize = 0;
    p.playedBy = (std::uint32_t) juce::jlimit<juce::int64> (0, 0xffffffffLL, (juce::int64) v.getProperty ("playedBy", 0));
    if (const auto* values = v["values"].getArray())
    {
        for (int i = 0; i + 1 < values->size() && p.values.size() < remoteplug::maxParams; i += 2)
            p.values.push_back ({ (int) (*values)[i], (float) (double) (*values)[i + 1] });
        remoteplug::cleanValues (p);
    }
    p.processInactive = (bool) v.getProperty ("processInactive", true);
    for (const auto& [key, target] : { std::pair { "outputs", &p.outputs }, std::pair { "inputs", &p.inputs } })
        if (const auto* list = v[key].getArray())
            for (const auto& r : *list)
                if (target->size() < 256)
                    target->push_back ({ juce::jlimit (-999, 999, (int) r[0]), (std::int8_t) (r.size() > 1 ? juce::jlimit (-1, 1, (int) r[1]) : -1) });
    return p;
}

std::optional<EffectKind> effectFromId (const juce::String& id);

juce::var channelToVar (const ChannelDef& c);
ChannelDef channelFromVar (const juce::var& c, const Song& song);
juce::var effectToVar (const EffectSlot& slot);
std::optional<EffectSlot> effectFromVar (const juce::var& e);

// The FL plugin an imported generator / effect came from (round 171e, Export to FL Studio): {plugin, state, print}
juce::var flOriginToVar (const FlOrigin& origin)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("plugin", str (origin.plugin));
    if (! origin.state.empty())
        o->setProperty ("state", juce::Base64::toBase64 (origin.state.data(), origin.state.size()));
    o->setProperty ("print", juce::String::toHexString ((juce::int64) origin.fingerprint));
    if (origin.trialSaved) // (issue #282: FL's trial mark of the plugin)
        o->setProperty ("trial", true);
    return juce::var (o.release());
}

// The Live device an imported effect came from (round 190xe, .als export): {device (gzip + base64 of its XML), print}
juce::var liveOriginToVar (const LiveOrigin& origin)
{
    auto o = std::make_unique<juce::DynamicObject>();
    juce::MemoryOutputStream packed;
    {
        juce::GZIPCompressorOutputStream zip (packed, 9);
        zip.write (origin.xml().data(), origin.xml().size());
    }
    o->setProperty ("device", juce::Base64::toBase64 (packed.getData(), packed.getDataSize()));
    o->setProperty ("print", juce::String::toHexString ((juce::int64) origin.fingerprint));
    return juce::var (o.release());
}

LiveOrigin liveOriginFromVar (const juce::var& v)
{
    LiveOrigin origin;
    if (! v.isObject())
        return origin;
    juce::MemoryOutputStream packed;
    if (! juce::Base64::convertFromBase64 (packed, v["device"].toString()) || packed.getDataSize() == 0)
        return origin;
    juce::MemoryInputStream in (packed.getData(), packed.getDataSize(), false);
    juce::GZIPDecompressorInputStream unzip (&in, false, juce::GZIPDecompressorInputStream::zlibFormat); // (as liveOriginToVar writes it)
    juce::MemoryOutputStream xml;
    xml.writeFromInputStream (unzip, 64 * 1024 * 1024);
    origin.device = std::make_shared<const std::string> ((const char*) xml.getData(), xml.getDataSize());
    origin.fingerprint = (std::uint64_t) v["print"].toString().getHexValue64();
    return origin;
}

FlOrigin flOriginFromVar (const juce::var& v)
{
    FlOrigin origin;
    if (! v.isObject())
        return origin;
    origin.plugin = v["plugin"].toString().toStdString();
    if (const auto encoded = v["state"].toString(); encoded.isNotEmpty())
    {
        juce::MemoryOutputStream raw;
        if (juce::Base64::convertFromBase64 (raw, encoded))
            origin.state.assign ((const std::uint8_t*) raw.getData(), (const std::uint8_t*) raw.getData() + raw.getDataSize());
    }
    origin.fingerprint = (std::uint64_t) v["print"].toString().getHexValue64();
    origin.trialSaved = (bool) v.getProperty ("trial", false);
    return origin;
}


// A Patcher in rack mode (round 183c, core/Rack.h): the RackDoc. The Patcher's nodes (the rack's devices and chain
// mixers) and its compiled cables are saved as usual, so older versions open it as a plain Patcher; on load the cables
// are built again from the RackDoc. A plain Patcher writes nothing here (its file is unchanged).
juce::var rackToVar (const RackDoc& r)
{
    auto o = std::make_unique<juce::DynamicObject>();
    auto ints = [] (std::initializer_list<int> list) {
        juce::Array<juce::var> a;
        for (const auto x : list)
            a.add (x);
        return a;
    };
    auto zone = [&] (const RackZone& z) { return ints ({ z.lo, z.hi, z.fadeLo, z.fadeHi }); };
    o->setProperty ("kind", (int) r.kind);
    if (! r.name.empty())
        o->setProperty ("name", str (r.name));
    juce::Array<juce::var> chains, returns;
    for (const auto* list : { &r.chains, &r.returns })
    for (const auto& c : *list)
    {
        auto v = std::make_unique<juce::DynamicObject>();
        v->setProperty ("name", str (c.name));
        if (c.colour >= 0)
            v->setProperty ("colour", c.colour);
        v->setProperty ("active", c.active);
        if (c.solo)
            v->setProperty ("solo", true);
        v->setProperty ("volume", (double) c.volume);
        v->setProperty ("pan", (double) c.pan);
        v->setProperty ("key", zone (c.key));
        v->setProperty ("velocity", zone (c.velocity));
        v->setProperty ("select", zone (c.select));
        juce::Array<juce::var> nodes;
        for (const auto n : c.nodes)
            nodes.add (n);
        v->setProperty ("nodes", nodes);
        v->setProperty ("mixer", c.mixer);
        if (c.gate >= 0)
            v->setProperty ("gate", c.gate);
        if (r.drum && list == &r.chains) // a Drum Rack pad (round 190ec): [receive, play, choke, audio to] and its sends
        {
            v->setProperty ("pad", ints ({ c.receive, c.play, c.choke, c.audioTo }));
            juce::Array<juce::var> sends; // [level, on] per return chain
            for (const auto& x : c.sends)
                sends.add (juce::Array<juce::var> { (double) x.level, x.on });
            if (! sends.isEmpty())
                v->setProperty ("sends", sends);
        }
        (list == &r.chains ? chains : returns).add (juce::var (v.release()));
    }
    o->setProperty ("chains", chains);
    if (r.drum) // (round 190ec; a LYNX without Drum Racks reads an Instrument Rack: kind 1, its pads key-split)
    {
        o->setProperty ("drum", true);
        if (! returns.isEmpty())
            o->setProperty ("returns", returns);
        o->setProperty ("drumView", juce::Array<juce::var> { r.showPads, r.showIO, r.showSends, r.showReturns, r.padScroll });
    }
    juce::Array<juce::var> macros;
    for (const auto& m : r.macros)
    {
        auto v = std::make_unique<juce::DynamicObject>();
        if (! m.name.empty())
            v->setProperty ("name", str (m.name));
        if (m.colour >= 0)
            v->setProperty ("colour", m.colour);
        v->setProperty ("value", (double) m.value);
        if (m.defaultValue >= 0.0f)
            v->setProperty ("default", (double) m.defaultValue);
        if (m.excludeFromRandom)
            v->setProperty ("noRandom", true);
        if (m.excludeFromVariations)
            v->setProperty ("noVariations", true);
        juce::Array<juce::var> maps; // [target, node, chain, param, min, max]
        for (const auto& x : m.mappings)
            maps.add (juce::Array<juce::var> { (int) x.target, x.node, x.chain, x.param, (double) x.min, (double) x.max });
        if (! maps.isEmpty())
            v->setProperty ("maps", maps);
        macros.add (juce::var (v.release()));
    }
    o->setProperty ("macros", macros);
    o->setProperty ("shown", r.shownMacros);
    o->setProperty ("selector", (double) r.selector);
    if (r.selectorFiltersCtrl)
        o->setProperty ("selectorFiltersCtrl", true);
    juce::Array<juce::var> variations;
    for (const auto& x : r.variations)
    {
        auto v = std::make_unique<juce::DynamicObject>();
        v->setProperty ("name", str (x.name));
        juce::Array<juce::var> values; // −1 = no value for that macro
        for (int k = 0; k < rackMacroCount; ++k)
            values.add (x.has[(std::size_t) k] ? (double) x.values[(std::size_t) k] : -1.0);
        v->setProperty ("values", values);
        variations.add (juce::var (v.release()));
    }
    if (! variations.isEmpty())
        o->setProperty ("variations", variations);
    o->setProperty ("selectedVariation", r.selectedVariation);
    if (r.morphOn || r.morphA >= 0 || r.morphB >= 0 || r.morph != 0.0f || r.glideMs != 0.0f)
        o->setProperty ("morph", juce::Array<juce::var> { r.morphOn, r.morphA, r.morphB, (double) r.morph, (double) r.glideMs });
    if (! r.children.empty())
    {
        juce::Array<juce::var> children;
        for (const auto c : r.children)
            children.add (c);
        o->setProperty ("children", children);
    }
    o->setProperty ("view", juce::Array<juce::var> { r.showMacros, r.showChains, r.showDevices, r.showVariations, r.zoneEditor, r.selectedChain, r.autoSelect });
    return juce::var (o.release());
}

RackDoc rackFromVar (const juce::var& v, int nodeCount)
{
    RackDoc r;
    r.kind = (RackDoc::Kind) juce::jlimit (0, 2, (int) v.getProperty ("kind", 0));
    r.name = v.getProperty ("name", "").toString().toStdString();
    const auto node = [nodeCount] (const juce::var& x) { const auto n = (int) x; return n >= 0 && n < nodeCount ? n : -1; };
    const auto zone = [] (const juce::var& a, RackZone fallback) {
        if (! a.isArray() || a.size() != 4)
            return fallback;
        RackZone z;
        z.lo = juce::jlimit (0, 127, (int) a[0]);
        z.hi = juce::jlimit (z.lo, 127, (int) a[1]);
        z.fadeLo = juce::jlimit (z.lo, z.hi, (int) a[2]);
        z.fadeHi = juce::jlimit (z.fadeLo, z.hi, (int) a[3]);
        return z;
    };
    r.drum = (bool) v.getProperty ("drum", false) && r.kind == RackDoc::Kind::instrument;
    const auto readChains = [&] (const juce::var& list, std::vector<RackChain>& into, bool pads) {
        if (auto* chains = list.getArray())
        for (const auto& c : *chains)
        {
            RackChain chain;
            chain.name = c.getProperty ("name", "").toString().toStdString();
            chain.colour = (int) c.getProperty ("colour", -1);
            chain.active = (bool) c.getProperty ("active", true);
            chain.solo = (bool) c.getProperty ("solo", false);
            chain.volume = juce::jlimit (0.0f, 2.0f, (float) (double) c.getProperty ("volume", 1.0));
            chain.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) c.getProperty ("pan", 0.0));
            chain.key = zone (c["key"], RackZone {});
            chain.velocity = zone (c["velocity"], RackZone { 1, 127, 1, 127 });
            chain.select = zone (c["select"], RackZone { 0, 0, 0, 0 });
            if (auto* nodes = c["nodes"].getArray())
                for (const auto& n : *nodes)
                    if (const auto k = node (n); k >= 0)
                        chain.nodes.push_back (k);
            chain.mixer = node (c.getProperty ("mixer", -1));
            chain.gate = node (c.getProperty ("gate", -1));
            if (pads && r.drum)
            {
                if (const auto& pad = c["pad"]; pad.isArray() && pad.size() >= 4)
                {
                    chain.receive = juce::jlimit (-1, 127, (int) pad[0]);
                    chain.play = juce::jlimit (0, 127, (int) pad[1]);
                    chain.choke = juce::jlimit (0, rack::drumChokeGroups, (int) pad[2]);
                    chain.audioTo = juce::jmax (-1, (int) pad[3]);
                }
                if (auto* sends = c["sends"].getArray())
                    for (const auto& x : *sends)
                        if (x.isArray() && x.size() >= 2)
                            chain.sends.push_back ({ juce::jlimit (0.0f, 1.0f, (float) (double) x[0]), (bool) x[1] });
            }
            else if (! pads)
                chain.receive = -1;
            into.push_back (std::move (chain));
        }
    };
    readChains (v["chains"], r.chains, true);
    if (r.drum)
    {
        readChains (v["returns"], r.returns, false);
        for (auto& c : r.chains)
        {
            c.sends.resize (r.returns.size());
            if (c.audioTo >= (int) r.returns.size())
                c.audioTo = -1;
        }
        if (const auto& view = v["drumView"]; view.isArray() && view.size() >= 5)
        {
            r.showPads = (bool) view[0];
            r.showIO = (bool) view[1];
            r.showSends = (bool) view[2];
            r.showReturns = (bool) view[3];
            r.padScroll = juce::jlimit (0, rack::drumPadRows - 4, (int) view[4]);
        }
    }
    if (auto* macros = v["macros"].getArray())
        for (int k = 0; k < juce::jmin (rackMacroCount, macros->size()); ++k)
        {
            const auto& m = (*macros)[k];
            auto& macro = r.macros[(std::size_t) k];
            macro.name = m.getProperty ("name", "").toString().toStdString();
            macro.colour = (int) m.getProperty ("colour", -1);
            macro.value = juce::jlimit (0.0f, 127.0f, (float) (double) m.getProperty ("value", 0.0));
            macro.defaultValue = juce::jlimit (-1.0f, 127.0f, (float) (double) m.getProperty ("default", -1.0));
            macro.excludeFromRandom = (bool) m.getProperty ("noRandom", false);
            macro.excludeFromVariations = (bool) m.getProperty ("noVariations", false);
            if (auto* maps = m["maps"].getArray())
                for (const auto& x : *maps)
                    if (x.isArray() && x.size() >= 6)
                    {
                        RackMapping mapping;
                        mapping.target = (RackMapping::Target) juce::jlimit (0, 3, (int) x[0]);
                        mapping.node = node (x[1]);
                        mapping.chain = juce::jlimit (-1, (int) r.chains.size() - 1, (int) x[2]);
                        mapping.param = juce::jmax (0, (int) x[3]);
                        mapping.min = juce::jlimit (0.0f, 1.0f, (float) (double) x[4]);
                        mapping.max = juce::jlimit (0.0f, 1.0f, (float) (double) x[5]);
                        if (mapping.target != RackMapping::Target::param || mapping.node >= 0)
                            macro.mappings.push_back (mapping);
                    }
        }
    r.shownMacros = juce::jlimit (1, rackMacroCount, (int) v.getProperty ("shown", 8));
    r.selector = juce::jlimit (0.0f, 127.0f, (float) (double) v.getProperty ("selector", 0.0));
    r.selectorFiltersCtrl = (bool) v.getProperty ("selectorFiltersCtrl", false);
    if (auto* variations = v["variations"].getArray())
        for (const auto& x : *variations)
        {
            RackVariation variation;
            variation.name = x.getProperty ("name", "").toString().toStdString();
            if (auto* values = x["values"].getArray())
                for (int k = 0; k < juce::jmin (rackMacroCount, values->size()); ++k)
                {
                    const auto value = (float) (double) (*values)[k];
                    variation.has[(std::size_t) k] = value >= 0.0f;
                    variation.values[(std::size_t) k] = value >= 0.0f ? juce::jlimit (0.0f, 127.0f, value) : -1.0f;
                }
            r.variations.push_back (std::move (variation));
        }
    const auto variationIndex = [&r] (const juce::var& x) { const auto k = (int) x; return k >= 0 && k < (int) r.variations.size() ? k : -1; };
    r.selectedVariation = variationIndex (v.getProperty ("selectedVariation", -1));
    if (const auto& m = v["morph"]; m.isArray() && m.size() >= 5)
    {
        r.morphOn = (bool) m[0];
        r.morphA = variationIndex (m[1]);
        r.morphB = variationIndex (m[2]);
        r.morph = juce::jlimit (0.0f, 1.0f, (float) (double) m[3]);
        r.glideMs = juce::jlimit (0.0f, 60000.0f, (float) (double) m[4]);
    }
    if (auto* children = v["children"].getArray())
        for (const auto& c : *children)
            r.children.push_back (juce::jlimit (0, 4095, (int) c));
    if (const auto& view = v["view"]; view.isArray() && view.size() >= 7)
    {
        r.showMacros = (bool) view[0];
        r.showChains = (bool) view[1];
        r.showDevices = (bool) view[2];
        r.showVariations = (bool) view[3];
        r.zoneEditor = juce::jlimit (-1, 2, (int) view[4]);
        r.selectedChain = juce::jlimit (0, juce::jmax (0, rack::chainSlots (r) - 1), (int) view[5]);
        r.autoSelect = (bool) view[6];
    }
    return r;
}

// FL's Patcher graph (REA_rodada141): nodes (an effect or a channel each, nested Patchers too), cables, the host
// nodes' places and the extra outputs' inserts
juce::var patcherToVar (const PatcherDoc& doc)
{
    auto o = std::make_unique<juce::DynamicObject>();
    juce::Array<juce::var> nodes;
    for (const auto& n : doc.nodes)
    {
        auto v = std::make_unique<juce::DynamicObject>();
        if (n.generator)
            v->setProperty ("channel", channelToVar (n.channel));
        else
            v->setProperty ("effect", effectToVar (n.effect));
        if (! n.label.empty())
            v->setProperty ("label", str (n.label));
        v->setProperty ("x", projectNumber (n.x, 10.0f));
        v->setProperty ("y", projectNumber (n.y, 10.0f));
        if (! n.busHeads.empty())
        {
            juce::Array<juce::var> heads;
            for (const auto& h : n.busHeads)
            {
                auto hv = std::make_unique<juce::DynamicObject>();
                hv->setProperty ("bus", h.bus);
                hv->setProperty ("gain", h.gain);
                if (h.head)
                    hv->setProperty ("head", effectToVar (*h.head));
                heads.add (juce::var (hv.release()));
            }
            v->setProperty ("busHeads", heads);
        }
        // the activated parameter ports (round 171b)
        auto list = [] (const std::vector<int>& from) {
            juce::Array<juce::var> a;
            for (const auto p : from)
                a.add (p);
            return a;
        };
        if (! n.paramIns.empty())
            v->setProperty ("paramIns", list (n.paramIns));
        if (! n.paramOuts.empty())
            v->setProperty ("paramOuts", list (n.paramOuts));
        nodes.add (juce::var (v.release()));
    }
    o->setProperty ("nodes", nodes);
    juce::Array<juce::var> wires;
    for (const auto& w : doc.wires)
    {
        // [kind (0 audio, 1 MIDI, 2 control), from, from port, to, to port, gain, on, curve…]
        juce::Array<juce::var> wire { (int) w.kind, w.from, w.fromPort, w.to, w.toPort, w.gain, w.enabled };
        for (const auto v : w.curve)
            wire.add (projectNumber (v, 10000.0f));
        wires.add (wire);
    }
    o->setProperty ("wires", wires);
    o->setProperty ("io", juce::Array<juce::var> { doc.inputX, doc.inputY, doc.outputX, doc.outputY });
    if (! doc.published.empty()) // [node, parameter, name, curve…] per Patcher parameter
    {
        juce::Array<juce::var> published;
        for (const auto& p : doc.published)
        {
            juce::Array<juce::var> entry { p.node, p.param, str (p.name) };
            for (const auto v : p.curve)
                entry.add (projectNumber (v, 10000.0f));
            published.add (entry);
        }
        o->setProperty ("published", published);
    }
    if (! doc.outputTracks.empty())
    {
        juce::Array<juce::var> tracks;
        for (const auto t : doc.outputTracks)
            tracks.add (t);
        o->setProperty ("outputTracks", tracks);
    }
    // the I/O nodes' activated MIDI pins (round 162)
    auto ports = [] (const std::vector<int>& v) {
        juce::Array<juce::var> a;
        for (const auto p : v)
            a.add (p);
        return a;
    };
    if (! doc.fromMidiPorts.empty())
        o->setProperty ("fromMidiPorts", ports (doc.fromMidiPorts));
    if (! doc.toMidiPorts.empty())
        o->setProperty ("toMidiPorts", ports (doc.toMidiPorts));
    if (doc.fromNotesHidden)
        o->setProperty ("fromNotesHidden", true);
    if (! doc.surface.empty()) // the Surface tab (round 151): [kind, name, value, value Y, x, y(, size: round 164)]
    {
        juce::Array<juce::var> controls;
        for (const auto& c : doc.surface)
        {
            juce::Array<juce::var> control { (int) c.kind, str (c.name), c.value, c.valueY, c.x, c.y };
            if (c.size != 1.0f || c.midi != SurfaceControl::Midi::none)
                control.add (c.size);
            if (c.midi != SurfaceControl::Midi::none) // a Dashboard control's MIDI (round 165): type, number, low, high
            {
                control.add ((int) c.midi);
                control.add (c.midiNumber);
                control.add (c.midiLow);
                control.add (c.midiHigh);
            }
            controls.add (control);
        }
        o->setProperty ("surface", controls);
        o->setProperty ("surfaceAt", juce::Array<juce::var> { doc.surfaceX, doc.surfaceY });
    }
    if (doc.isRack()) // (round 183c)
        o->setProperty ("rack", rackToVar (doc.rack.front()));
    return juce::var (o.release());
}

PatcherDoc patcherFromVar (const juce::var& v, const Song& song)
{
    PatcherDoc doc;
    if (auto* nodes = v["nodes"].getArray())
        for (const auto& n : *nodes)
        {
            PatchNode node;
            if (n.hasProperty ("channel"))
            {
                node.generator = true;
                node.channel = channelFromVar (n["channel"], song);
            }
            else if (auto fx = effectFromVar (n["effect"]))
                node.effect = std::move (*fx);
            else
                node.effect = makeEffectSlot (EffectKind::utility); // an effect from a future version: a pass-through
            node.label = n.getProperty ("label", "").toString().toStdString();
            node.x = (float) (double) n.getProperty ("x", 0.0);
            node.y = (float) (double) n.getProperty ("y", 0.0);
            if (auto* heads = n["busHeads"].getArray())
                for (const auto& h : *heads)
                {
                    PatchNode::BusHead head;
                    head.bus = juce::jlimit (1, 64, (int) h.getProperty ("bus", 1));
                    head.gain = juce::jlimit (0.0f, 16.0f, (float) (double) h.getProperty ("gain", 1.0));
                    if (h.hasProperty ("head"))
                        head.head = effectFromVar (h["head"]);
                    node.busHeads.push_back (std::move (head));
                }
            auto readParams = [] (const juce::var& a, std::vector<int>& out) {
                if (auto* list = a.getArray())
                    for (const auto& p : *list)
                        if (const auto x = (int) p; x >= 0 && x < patchParamOutputBase
                                                     && std::find (out.begin(), out.end(), x) == out.end())
                            out.insert (std::upper_bound (out.begin(), out.end(), x), x);
            };
            readParams (n["paramIns"], node.paramIns);
            readParams (n["paramOuts"], node.paramOuts);
            doc.nodes.push_back (std::move (node));
        }
    const auto count = (int) doc.nodes.size();
    if (auto* wires = v["wires"].getArray())
        for (const auto& w : *wires)
            if (w.isArray() && w.size() >= 7)
            {
                PatchWire wire;
                wire.kind = (PatchWire::Kind) juce::jlimit (0, 2, (int) w[0]);
                wire.from = juce::jlimit (patchSurface, count - 1, (int) w[1]); // (the Surface node, round 151)
                wire.fromPort = juce::jmax (0, (int) w[2]);
                wire.to = juce::jlimit (patchToHost, count - 1, (int) w[3]);
                wire.toPort = juce::jmax (0, (int) w[4]);
                wire.gain = juce::jlimit (-16.0f, 16.0f, (float) (double) w[5]);
                wire.enabled = (bool) w[6];
                for (int k = 7; k < w.size(); ++k)
                    wire.curve.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) w[k]));
                if (wire.from != patchToHost && wire.to != patchFromHost && (wire.from != patchSurface || wire.kind == PatchWire::Kind::control))
                    doc.wires.push_back (std::move (wire));
            }
    if (const auto& io = v["io"]; io.isArray() && io.size() == 4)
    {
        doc.inputX = (float) (double) io[0];
        doc.inputY = (float) (double) io[1];
        doc.outputX = (float) (double) io[2];
        doc.outputY = (float) (double) io[3];
    }
    if (auto* published = v["published"].getArray())
        for (const auto& p : *published)
            if (p.isArray() && p.size() >= 3)
            {
                PatchParam param;
                param.node = juce::jlimit (-1, count - 1, (int) p[0]);
                param.param = juce::jmax (0, (int) p[1]);
                param.name = p[2].toString().toStdString();
                for (int k = 3; k < p.size(); ++k)
                    param.curve.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) p[k]));
                doc.published.push_back (std::move (param));
            }
    if (auto* tracks = v["outputTracks"].getArray())
        for (const auto& t : *tracks)
            doc.outputTracks.push_back (juce::jlimit (-1, maxMixerTracks - 1, (int) t));
    auto readPorts = [] (const juce::var& a, std::vector<int>& out) {
        if (auto* list = a.getArray())
            for (const auto& p : *list)
                if (const auto port = (int) p; port >= 0 && port < patchMidiPorts && std::find (out.begin(), out.end(), port) == out.end())
                    out.push_back (port);
        std::sort (out.begin(), out.end());
    };
    readPorts (v["fromMidiPorts"], doc.fromMidiPorts);
    readPorts (v["toMidiPorts"], doc.toMidiPorts);
    doc.fromNotesHidden = (bool) v.getProperty ("fromNotesHidden", false);
    if (auto* controls = v["surface"].getArray())
        for (const auto& c : *controls)
            if (c.isArray() && c.size() >= 6)
            {
                SurfaceControl s;
                s.kind = (SurfaceControl::Kind) juce::jlimit (0, 4, (int) c[0]);
                s.name = c[1].toString().toStdString();
                s.value = juce::jlimit (0.0f, 1.0f, (float) (double) c[2]);
                s.valueY = juce::jlimit (0.0f, 1.0f, (float) (double) c[3]);
                s.x = (float) (double) c[4];
                s.y = (float) (double) c[5];
                if (c.size() >= 7)
                    s.size = juce::jlimit (0.5f, 3.0f, (float) (double) c[6]);
                if (c.size() >= 11)
                {
                    const auto type = (int) c[7];
                    if (type == 0 || type == 1 || type == 2 || type == 3 || type == 5)
                    {
                        s.midi = (SurfaceControl::Midi) type;
                        s.midiNumber = juce::jlimit (0, 16383, (int) c[8]);
                        s.midiLow = juce::jlimit (0, 16383, (int) c[9]);
                        s.midiHigh = juce::jlimit (0, 16383, (int) c[10]);
                    }
                }
                doc.surface.push_back (std::move (s));
            }
    if (const auto& at = v["surfaceAt"]; at.isArray() && at.size() == 2)
    {
        doc.surfaceX = (float) (double) at[0];
        doc.surfaceY = (float) (double) at[1];
    }
    // a Surface cable whose control is gone
    std::erase_if (doc.wires, [&doc] (const PatchWire& w) { return w.from == patchSurface && w.fromPort >= doc.surfaceOutputs(); });
    if (v.hasProperty ("rack")) // rack mode (round 183c): its cables, Surface and published parameters come from the RackDoc
    {
        doc.rack.push_back (rackFromVar (v["rack"], (int) doc.nodes.size()));
        rack::compile (doc);
    }
    return doc;
}

namespace
{
// Round 167a: Fruity Send's "Send to" is normalised over 0..500 inserts since round 166d; older LYNX versions read it
// over 0..127. A file stores every "Send to" value of a slot (its parameter, its A/B other side, the automation clips
// and event lanes that move it) over 0..127 when all of them target an insert up to 127 — older versions then read the
// same insert — and over today's span only when one of them needs more. "sendSpan" says which, on the slot and on each
// automation / lane of it.
double rounded4 (float v) { return projectNumber (v, 10000.0f); }

// value [1] of every [tick, value, ...] entry, written over `span`
void rewriteSendValues (juce::var& list, int span)
{
    if (auto* entries = list.getArray())
        for (auto& entry : *entries)
            if (auto* e = entry.getArray(); e != nullptr && e->size() >= 2)
                e->set (1, rounded4 (flbasic::sendTrackValueInSpan ((float) (double) (*e)[1], span)));
}

// the event lanes of a pattern that toJson writes, in its order
std::vector<const PatternEvents*> savedLanes (const Pattern& p)
{
    std::vector<const PatternEvents*> lanes;
    for (const auto& lane : p.events)
        if (! lane.events.empty() && lane.target.kind != AutomationTargetKind::none)
            lanes.push_back (&lane);
    return lanes;
}

void storeSendSpans (const Song& song, juce::DynamicObject& root)
{
    auto* mixer = root.getProperty ("mixer").getArray();
    auto* automations = root.getProperty ("automations").getArray();
    auto* patterns = root.getProperty ("patterns").getArray();
    if (mixer == nullptr)
        return;
    for (int t = 0; t < (int) song.mixer.size() && t < mixer->size(); ++t)
    {
        auto* effects = (*mixer)[t]["effects"].getArray();
        for (int s = 0; effects != nullptr && s < (int) song.mixer[(std::size_t) t].effects.size() && s < effects->size(); ++s)
        {
            const auto& slot = song.mixer[(std::size_t) t].effects[(std::size_t) s];
            if (slot.kind != EffectKind::fruitySend)
                continue;
            const AutomationTarget target { AutomationTargetKind::effectParam, t, s, 3 };
            const auto span = flbasic::saveSendSpanOf (song, t, s);

            auto* fx = (*effects)[s].getDynamicObject();
            if (fx == nullptr)
                continue;
            fx->setProperty ("sendSpan", span);
            if (span == maxMixerTracks - 1)
                continue;
            if (auto* params = fx->getProperty ("params").getArray(); params != nullptr && params->size() > 3)
                params->set (3, rounded4 (flbasic::sendTrackValueInSpan (slot.params[3], span)));
            if (auto* other = fx->getProperty ("abOther").getArray(); other != nullptr && other->size() > 3 && slot.abOther.size() > 3)
                other->set (3, rounded4 (flbasic::sendTrackValueInSpan (slot.abOther[3], span)));
            for (int i = 0; automations != nullptr && i < (int) song.automations.size() && i < automations->size(); ++i)
                if (song.automations[(std::size_t) i].target == target)
                    if (auto* o = (*automations)[i].getDynamicObject())
                    {
                        o->setProperty ("sendSpan", span);
                        auto points = o->getProperty ("points");
                        rewriteSendValues (points, span);
                    }
            for (int pi = 0; patterns != nullptr && pi < (int) song.patterns.size() && pi < patterns->size(); ++pi)
            {
                const auto lanes = savedLanes (song.patterns[(std::size_t) pi]);
                auto* saved = (*patterns)[pi]["events"].getArray();
                for (int li = 0; saved != nullptr && li < (int) lanes.size() && li < saved->size(); ++li)
                    if (lanes[(std::size_t) li]->target == target)
                        if (auto* o = (*saved)[li].getDynamicObject())
                        {
                            o->setProperty ("sendSpan", span);
                            auto events = o->getProperty ("events");
                            rewriteSendValues (events, span);
                        }
            }
        }
    }
}

// Loading: the automations and lanes of a Send's "Send to" come back to today's span. Their own "sendSpan" when they
// have one; written by 0.1.21 (none of their own), the slot's; older files: 0..127.
void readSendSpans (Song& song, const juce::var& root)
{
    const auto spanOf = [&] (const AutomationTarget& t, const juce::var& holder) {
        if (holder.hasProperty ("sendSpan"))
            return (int) holder["sendSpan"];
        const auto fx = root["mixer"][t.index]["effects"][t.slot];
        return (int) fx.getProperty ("sendSpan", flbasic::legacySendSpan);
    };
    if (auto* automations = root["automations"].getArray())
        for (int i = 0; i < (int) song.automations.size() && i < automations->size(); ++i)
        {
            auto& a = song.automations[(std::size_t) i];
            if (flbasic::sendToTargetOf (song, a.target) == nullptr)
                continue;
            const auto span = spanOf (a.target, (*automations)[i]);
            for (auto& pt : a.points)
                pt.value = flbasic::rescaleSendTrackValue (pt.value, span);
        }
    if (auto* patterns = root["patterns"].getArray())
        for (int pi = 0; pi < (int) song.patterns.size() && pi < patterns->size(); ++pi)
        {
            auto& p = song.patterns[(std::size_t) pi];
            const auto* saved = (*patterns)[pi]["events"].getArray();
            if (saved == nullptr)
                continue;
            // the lanes kept at load, in file order (see the loader: a target and at least one event)
            int li = 0;
            for (auto& lane : p.events)
            {
                while (li < saved->size())
                {
                    const auto& l = (*saved)[li];
                    const auto& t = l["target"];
                    const auto* ev = l["events"].getArray();
                    if (t.isArray() && t.size() == 4 && ev != nullptr && ! ev->isEmpty())
                        break;
                    ++li;
                }
                if (li >= saved->size())
                    break;
                if (flbasic::sendToTargetOf (song, lane.target) != nullptr)
                {
                    const auto span = spanOf (lane.target, (*saved)[li]);
                    for (auto& e : lane.events)
                        e.value = flbasic::rescaleSendTrackValue (e.value, span);
                }
                ++li;
            }
        }
}
} // namespace

juce::var effectToVar (const EffectSlot& slot)
{
    auto e = std::make_unique<juce::DynamicObject>();
    e->setProperty ("kind", effectId (slot.kind));
    e->setProperty ("on", slot.enabled);
    juce::Array<juce::var> params;
    // the named parameters and the hidden ones after them that hold a value (issue #67: the Parametric EQ's FL law,
    // processing and band mask live past its 36 named ones); each value reads back as the same float (FL's raw values,
    // the hardware insert's round trip over 65536 steps)
    const auto used = savedEffectParamCount (slot);
    for (std::size_t i = 0; i < used && i < slot.params.size(); ++i)
        params.add (savedEffectParamValue (slot.params[i]));
    e->setProperty ("params", params);
    if (slot.kind == EffectKind::fruitySend) // the span "Send to" is normalised over (round 166d: 500 inserts)
        e->setProperty ("sendSpan", maxMixerTracks - 1);

    if (slot.mix < 1.0f)
        e->setProperty ("mix", projectNumber (slot.mix, 10000.0f));
    if (! slot.smartDisable)
        e->setProperty ("smartDisable", false);
    if (slot.engineRev != 0)
        e->setProperty ("engineRev", slot.engineRev); // (absent = 0: a project from before round 190kz)
    if (slot.row >= 0) // the mixer row (FL's slot places, round 170b); absent = right after the previous effect
        e->setProperty ("row", slot.row);
    if (slot.look != 0) // part of a Master look (round 189k)
        e->setProperty ("look", (int) slot.look);
    if (slot.displayView != 0) // the editor display's second view (round 190jd)
        e->setProperty ("displayView", (int) slot.displayView);
    if (slot.lockState) // FL's slot lock state (round 190ld)
        e->setProperty ("lockState", true);
    if (slot.ara) // round 190oq (issue #243): ARA on the insert
        e->setProperty ("ara", true);
    if (slot.goal != 0) // a one-knob effect (round 190bu): the goal and where its knob stands
    {
        e->setProperty ("goal", (int) slot.goal);
        e->setProperty ("goalAmount", projectNumber (slot.goalAmount, 10000.0f));
    }
    if (slot.sidechain >= 0)
        e->setProperty ("sidechain", slot.sidechain);
    if (slot.sidechain2 >= 0)
        e->setProperty ("sidechain2", slot.sidechain2);
    if (slot.sideTap != EffectSlot::SideTap::postMixer) // round 190zu-C: Live's Pre FX / Post FX sidechain tap (else FL's)
        e->setProperty ("sideTap", slot.sideTap == EffectSlot::SideTap::preFx ? "preFx" : "postFx");
    if (slot.sideMono) // round 190zu-C: the sidechain summed to mono
        e->setProperty ("sideMono", true);
    if (slot.sendTracks[0] > 0) // a Transmitter's transient / sustain sends (round 167b)
        e->setProperty ("sendTransient", slot.sendTracks[0]);
    if (slot.sendTracks[1] > 0)
        e->setProperty ("sendSustain", slot.sendTracks[1]);
    if (! slot.state.empty()) // FL's raw state of an exact effect (Vocodex), base64
        e->setProperty ("state", juce::Base64::toBase64 (slot.state.data(), slot.state.size()));
    if (! slot.samplePath.empty()) // Newtone / Newtime source sample
        e->setProperty ("sample", str (slot.samplePath));
    if (! slot.flOrigin.empty()) // the FL effect it was imported from (round 171e)
        e->setProperty ("flOrigin", flOriginToVar (slot.flOrigin));
    if (! slot.liveOrigin.empty()) // the Live device it was imported from (round 190xe)
        e->setProperty ("liveOrigin", liveOriginToVar (slot.liveOrigin));
    if (! slot.presetName.empty()) // the editor's preset name and A/B compare (round 129)
        e->setProperty ("preset", str (slot.presetName));
    if (! slot.title.empty()) // (round 190tc: FL's own name for the slot, its "Plugin name" box)
        e->setProperty ("title", str (slot.title));
    if (! slot.abOther.empty())
    {
        juce::Array<juce::var> other;
        for (const auto v : slot.abOther)
            other.add (savedEffectParamValue (v));
        e->setProperty ("abOther", other);
        if (slot.abShowingB)
            e->setProperty ("abB", true);
    }

    if (slot.kind == EffectKind::plugin)
        e->setProperty ("plugin", pluginToVar (slot.plugin));
    else if (slot.kind == EffectKind::grossBeat && slot.plugin.midiInPort >= 0) // round 190ee: FL's wrapper MIDI port
        e->setProperty ("midiInPort", slot.plugin.midiInPort);
    else if (slot.isSubstitute()) // a LYNX substitute: the original plugin travels with it, unchanged
        e->setProperty ("substituteFor", pluginToVar (slot.substituteFor));

    if (slot.kind == EffectKind::patcher || slot.kind == EffectKind::controlSurface) // (a Control Surface's controls: round 164)
        e->setProperty ("patcher", patcherToVar (slot.patcher));

    if (slot.kind == EffectKind::parallel) // container branches, each with its own chain
    {
        juce::Array<juce::var> branches;
        for (const auto& b : slot.branches)
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("gain", b.gain);
            juce::Array<juce::var> chain;
            for (const auto& child : b.chain)
                chain.add (effectToVar (child));
            o->setProperty ("chain", chain);
            branches.add (juce::var (o.release()));
        }
        e->setProperty ("branches", branches);
        if (! slot.links.empty())
        {
            juce::Array<juce::var> links;
            for (const auto& link : slot.links)
            {
                auto o = std::make_unique<juce::DynamicObject>();
                o->setProperty ("branch", link.branch);
                o->setProperty ("source", link.source);
                o->setProperty ("target", link.target);
                o->setProperty ("param", link.param);
                juce::Array<juce::var> curve;
                for (auto v : link.curve)
                    curve.add (v);
                o->setProperty ("curve", curve);
                links.add (juce::var (o.release()));
            }
            e->setProperty ("links", links);
        }
    }
    return juce::var (e.release());
}

std::optional<EffectSlot> effectFromVar (const juce::var& e)
{
    const auto kind = effectFromId (e["kind"].toString());
    if (! kind)
        return std::nullopt;

    // start from the effect's defaults: parameters missing from the file (parameter added to the
    // effect later) stay at their default instead of 0
    auto slot = *kind == EffectKind::plugin ? EffectSlot {} : makeEffectSlot (*kind);
    slot.kind = *kind;
    slot.enabled = (bool) e.getProperty ("on", true);
    slot.mix = juce::jlimit (0.0f, 1.0f, (float) (double) e.getProperty ("mix", 1.0));
    slot.smartDisable = (bool) e.getProperty ("smartDisable", true);
    slot.engineRev = juce::jlimit (0, 64, (int) e.getProperty ("engineRev", 0));
    slot.row = juce::jlimit (-1, maxEffectSlots - 1, (int) e.getProperty ("row", -1));
    slot.look = (std::uint8_t) juce::jlimit (0, 255, (int) e.getProperty ("look", 0));
    slot.displayView = (std::uint8_t) juce::jlimit (0, 255, (int) e.getProperty ("displayView", 0)); // (round 190mk: Multiband's SPEED)
    slot.lockState = (bool) e.getProperty ("lockState", false);
    slot.ara = (bool) e.getProperty ("ara", false);
    slot.goal = (std::uint8_t) juce::jlimit (0, 255, (int) e.getProperty ("goal", 0));
    slot.goalAmount = juce::jlimit (0.0f, 1.0f, (float) (double) e.getProperty ("goalAmount", 0.5));

    if (auto* params = e["params"].getArray())
    {
        for (int i = 0; i < params->size() && i < maxEffectParams; ++i)
            slot.params[(std::size_t) i] = juce::jlimit (0.0f, 1.0f, (float) (double) (*params)[i]);
        upgradeLoadedEffectParams (slot, (std::size_t) params->size()); // engines that changed since the file was saved
    }
    const auto sendSpan = *kind == EffectKind::fruitySend ? (int) e.getProperty ("sendSpan", flbasic::legacySendSpan) : 0;
    if (sendSpan > 0) // saved over 0..127 before round 166d: the same insert over today's span
        slot.params[3] = flbasic::rescaleSendTrackValue (slot.params[3], sendSpan);

    slot.plugin = pluginFromVar (e["plugin"]);
    if (*kind == EffectKind::grossBeat) // round 190ee
        slot.plugin.midiInPort = juce::jlimit (-1, 255, (int) e.getProperty ("midiInPort", -1));
    if (*kind != EffectKind::plugin && e.hasProperty ("substituteFor"))
        slot.substituteFor = pluginFromVar (e["substituteFor"]);
    slot.sidechain = juce::jlimit (-1, maxMixerTracks - 1, (int) e.getProperty ("sidechain", -1));
    slot.sidechain2 = juce::jlimit (-1, maxMixerTracks - 1, (int) e.getProperty ("sidechain2", -1));
    if (const auto tap = e.getProperty ("sideTap", "").toString(); tap.isNotEmpty()) // (round 190zu-C)
        slot.sideTap = tap == "preFx" ? EffectSlot::SideTap::preFx : tap == "postFx" ? EffectSlot::SideTap::postFx : EffectSlot::SideTap::postMixer;
    slot.sideMono = (bool) e.getProperty ("sideMono", false);
    slot.sendTracks[0] = juce::jlimit (0, maxMixerTracks - 1, (int) e.getProperty ("sendTransient", 0));
    slot.sendTracks[1] = juce::jlimit (0, maxMixerTracks - 1, (int) e.getProperty ("sendSustain", 0));
    slot.samplePath = e.getProperty ("sample", "").toString().toStdString();
    slot.presetName = e.getProperty ("preset", "").toString().toStdString();
    slot.title = e.getProperty ("title", "").toString().toStdString();
    if (auto* other = e["abOther"].getArray())
    {
        for (int i = 0; i < other->size() && i < maxEffectParams; ++i)
            slot.abOther.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) (*other)[i]));
        if (sendSpan > 0 && slot.abOther.size() > 3)
            slot.abOther[3] = flbasic::rescaleSendTrackValue (slot.abOther[3], sendSpan);
        slot.abShowingB = (bool) e.getProperty ("abB", false);
    }
    if (e.hasProperty ("state"))
    {
        juce::MemoryOutputStream raw;
        if (juce::Base64::convertFromBase64 (raw, e["state"].toString()))
            slot.state.assign ((const std::uint8_t*) raw.getData(), (const std::uint8_t*) raw.getData() + raw.getDataSize());
    }
    if (e.hasProperty ("flOrigin"))
        slot.flOrigin = flOriginFromVar (e["flOrigin"]);
    if (e.hasProperty ("liveOrigin"))
        slot.liveOrigin = liveOriginFromVar (e["liveOrigin"]);

    if (auto* branches = e["branches"].getArray())
        for (const auto& b : *branches)
        {
            EffectBranch branch;
            branch.gain = juce::jlimit (0.0f, 4.0f, (float) (double) b.getProperty ("gain", 1.0));
            if (auto* chain = b["chain"].getArray())
                for (const auto& child : *chain)
                    if (auto c = effectFromVar (child))
                        branch.chain.push_back (std::move (*c)); // containers can be nested
            slot.branches.push_back (std::move (branch));
        }
    if ((*kind == EffectKind::patcher || *kind == EffectKind::controlSurface) && e.hasProperty ("patcher"))
        slot.patcher = patcherFromVar (e["patcher"], Song {});
    if (auto* links = e["links"].getArray())
        for (const auto& l : *links)
        {
            EffectLink link;
            link.branch = (int) l.getProperty ("branch", 0);
            link.source = (int) l.getProperty ("source", 0);
            link.target = (int) l.getProperty ("target", 0);
            link.param = juce::jlimit (0, maxEffectParams - 1, (int) l.getProperty ("param", 0));
            if (auto* curve = l["curve"].getArray())
                for (const auto& v : *curve)
                    link.curve.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) v));
            if (link.branch >= 0 && link.branch < (int) slot.branches.size() && link.curve.size() >= 2)
                slot.links.push_back (std::move (link));
        }
    return slot;
}

std::optional<EffectKind> effectFromId (const juce::String& id)
{
    for (auto k : { EffectKind::eq, EffectKind::compressor, EffectKind::delay, EffectKind::reverb, EffectKind::plugin,
                    EffectKind::limiter, EffectKind::filter, EffectKind::distortion, EffectKind::chorus, EffectKind::parametricEq, EffectKind::utility, EffectKind::volumeGate, EffectKind::peakController, EffectKind::pitchShift, EffectKind::freqShift, EffectKind::parallel, EffectKind::lofi, EffectKind::effector, EffectKind::crossover, EffectKind::rhythmGain, EffectKind::autoPan, EffectKind::vocoder, EffectKind::pitchCorrect, EffectKind::squeeze, EffectKind::vintagePhaser, EffectKind::vocodex, EffectKind::maximus, EffectKind::fruityLimiter, EffectKind::fruityCompressor, EffectKind::fruityWaveShaper, EffectKind::fruitySoftClipper, EffectKind::reeverb2, EffectKind::reeverb1, EffectKind::fruityDelay2, EffectKind::fruityDelay3,
                    EffectKind::stereoShaper, EffectKind::stereoEnhancer, EffectKind::transientProcessor, EffectKind::spreader,
                    EffectKind::fruityChorus, EffectKind::hyperChorus, EffectKind::vintageChorus, EffectKind::fruityPanOMatic, EffectKind::fruityBalance, EffectKind::fruityBloodOverdrive, EffectKind::grossBeat,
                    EffectKind::fruityChorus, EffectKind::hyperChorus, EffectKind::vintageChorus,
                    EffectKind::fruityDelayBank, EffectKind::fruityMultiband,
                    EffectKind::fruityFastDist, EffectKind::fruityFlangus, EffectKind::fruityFlanger, EffectKind::luxeVerb, EffectKind::convolver,
                    EffectKind::equo, EffectKind::flPitchShifter,
                    EffectKind::frequencySplitter,
                    EffectKind::fruityFastLP, EffectKind::fruityFreeFilter, EffectKind::fruityFilter, EffectKind::hardcore, EffectKind::distructor, EffectKind::multibandDelay,
                    EffectKind::lovePhilter,
                    EffectKind::newtone, EffectKind::newtime, EffectKind::facetEq, EffectKind::apexLimiter,
                    EffectKind::ridgeStrip, EffectKind::glowLeveler, EffectKind::hushDeEsser, EffectKind::aether, EffectKind::ember, EffectKind::lynxTune, EffectKind::fruityPhaser,
                    EffectKind::epochVerb, EffectKind::atrium, EffectKind::foilPlate, EffectKind::nebula, EffectKind::halo, EffectKind::horizon,
                    EffectKind::echoform, EffectKind::spiralEcho, EffectKind::orbit, EffectKind::latticeMod,
                    EffectKind::fruitySend,
                    EffectKind::crestCompressor, EffectKind::prismMultiband, EffectKind::sentryGate,
                    EffectKind::quellDenoiser, EffectKind::geminiDoubler, EffectKind::formulaController, EffectKind::voiceShift, EffectKind::patcher, EffectKind::emphasizer, EffectKind::flFrequencyShifter, EffectKind::flLowLifter, EffectKind::waveCandy, EffectKind::visualizer,
                    EffectKind::flPhaseInverter, EffectKind::flCenter, EffectKind::flBassBoost, EffectKind::fl7BandEq, EffectKind::flDelay1,
                    EffectKind::pocketDistortion, EffectKind::pocketLimiterClassic, EffectKind::pocketLimiter, EffectKind::pocketLeveller,
                    EffectKind::pocketGate, EffectKind::pocketTranceDelay, EffectKind::pocketTapeDelay, EffectKind::pocketMultiFx,
                    EffectKind::pocketAutoduck, EffectKind::pocketChorus, EffectKind::pocketSpacer, EffectKind::pocketStereoizer,
                    EffectKind::pocketWowFlutter, EffectKind::pocketPhaser, EffectKind::pocketFlanger, EffectKind::pocketTremolo,
                    EffectKind::pocketWaveshaper, EffectKind::pocketCompressor, EffectKind::pocketSpreader,
                    EffectKind::pocketComb, // round 190by
                    EffectKind::pocketMultiband, // round 190by
                    EffectKind::pocketTapeStop, // round 190by
                    EffectKind::pocketEq, EffectKind::pocketGraphicEq, EffectKind::pocketFilter, EffectKind::pocketReverbClassic,
                    EffectKind::pocketReverb2, EffectKind::pocketReverb, // round 190dw
                    EffectKind::xyController, EffectKind::xyzController, EffectKind::controlSurface, EffectKind::hardwareInsert,
                    EffectKind::fruityMute2, EffectKind::bigClock, EffectKind::tuner, EffectKind::htmlNotebook,
                    EffectKind::scratcher, EffectKind::transmitter, EffectKind::flEmphasis, EffectKind::flTransporter,
                    EffectKind::kilnChannel, EffectKind::fretChannel, EffectKind::shellChannel, EffectKind::strikeShaper, EffectKind::rackMixer,
                    EffectKind::edison, EffectKind::anvilBus, EffectKind::corrode, EffectKind::soundboard, EffectKind::platter, EffectKind::timeprism, EffectKind::harmonia,
                    EffectKind::diptych, EffectKind::surroundPanner })
        if (id == effectId (k))
            return k;

    return std::nullopt; // effect from a future version: ignored
}

const char* targetKindName (AutomationTargetKind k)
{
    switch (k)
    {
        case AutomationTargetKind::channelVolume: return "channelVolume";
        case AutomationTargetKind::channelPan: return "channelPan";
        case AutomationTargetKind::channelParam: return "channelParam";
        case AutomationTargetKind::mixerVolume: return "mixerVolume";
        case AutomationTargetKind::mixerPan: return "mixerPan";
        case AutomationTargetKind::effectParam: return "effectParam";
        case AutomationTargetKind::tempo: return "tempo";
        case AutomationTargetKind::effectMix: return "effectMix";
        case AutomationTargetKind::mixerSend: return "mixerSend";
        case AutomationTargetKind::vcaLevel: return "vcaLevel";
        case AutomationTargetKind::channelAdjust: return "channelAdjust";
        case AutomationTargetKind::crossfader: return "crossfader";
        case AutomationTargetKind::modulatorMacro: return "modulatorMacro"; // (round 190ox)
        case AutomationTargetKind::mixerStereo: return "mixerStereo";       // (round 190zc)
        case AutomationTargetKind::effectEnabled: return "effectEnabled";   // (round 190zh)
        case AutomationTargetKind::mixerEq: return "mixerEq";               // (round 190zh)
        case AutomationTargetKind::masterPitch: return "masterPitch";       // (round 190zh)
        case AutomationTargetKind::swing: return "swing";                   // (round 190zh)
        case AutomationTargetKind::none: break;
    }
    return "none";
}

AutomationTargetKind targetKindFromName (const juce::String& name)
{
    for (auto k : { AutomationTargetKind::channelVolume, AutomationTargetKind::channelPan, AutomationTargetKind::channelParam,
                    AutomationTargetKind::mixerVolume, AutomationTargetKind::mixerPan, AutomationTargetKind::effectParam,
                    AutomationTargetKind::tempo, AutomationTargetKind::effectMix, AutomationTargetKind::mixerSend,
                    AutomationTargetKind::vcaLevel, AutomationTargetKind::channelAdjust, AutomationTargetKind::crossfader,
                    AutomationTargetKind::modulatorMacro, AutomationTargetKind::mixerStereo, AutomationTargetKind::effectEnabled,
                    AutomationTargetKind::mixerEq, AutomationTargetKind::masterPitch, AutomationTargetKind::swing })
        if (name == targetKindName (k))
            return k;

    return AutomationTargetKind::none;
}
// Online Sessions (round 168a): uids as 16 hex digits, stand-ins as small objects
juce::var uidVar (std::uint64_t uid) { return str (uids::toHex (uid)); }
std::uint64_t uidFrom (const juce::var& v) { return uids::fromHex (v.toString().toStdString()); }

// A saved automation point's curve mode (round 190bw): the fourth element when present; without it a bent segment
// comes from a project saved before FL's curve modes and keeps LYNX's older law, a straight one is a Single curve.
std::uint8_t savedPointMode (const juce::var& pt)
{
    if (pt.size() >= 4)
        return (std::uint8_t) juce::jlimit (0, (int) flcurve::modeCount - 1, (int) pt[3]);
    return pt.size() >= 3 && (double) pt[2] != 0.0 ? AutomationPoint::legacyCurve : (std::uint8_t) 0;
}

juce::var standInsToVar (const std::vector<StandIn>& list)
{
    juce::Array<juce::var> out;
    for (const auto& s : list)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        if (s.pattern != 0)
            o->setProperty ("pattern", uidVar (s.pattern));
        if (s.loop)
            o->setProperty ("loop", true);
        o->setProperty ("path", str (s.path));
        o->setProperty ("hash", str (s.sourceHash));
        o->setProperty ("length", (juce::int64) s.lengthTicks);
        if (! s.plugin.empty())
            o->setProperty ("plugin", str (s.plugin));
        if (! s.by.empty())
            o->setProperty ("by", str (s.by));
        out.add (juce::var (o.release()));
    }
    return out;
}

std::vector<StandIn> standInsFromVar (const juce::var& v)
{
    std::vector<StandIn> out;
    if (auto* list = v.getArray())
        for (const auto& o : *list)
        {
            StandIn s;
            s.pattern = o.hasProperty ("pattern") ? uidFrom (o["pattern"]) : 0;
            s.loop = (bool) o.getProperty ("loop", false);
            s.path = o["path"].toString().toStdString();
            s.sourceHash = o["hash"].toString().toStdString();
            s.lengthTicks = juce::jmax<juce::int64> (0, (juce::int64) o.getProperty ("length", 0));
            s.plugin = o["plugin"].toString().toStdString();
            s.by = o["by"].toString().toStdString();
            if (! s.path.empty())
                out.push_back (std::move (s));
        }
    return out;
}

// FL's legacy Pattern Blocks (round 170f): [[pattern, start], ...]; a muted block (issue #127, round 190ht) has a third
// element, 1 (older versions skip it)
juce::var blocksToVar (const std::vector<PatternBlock>& list)
{
    juce::Array<juce::var> out;
    for (const auto& b : list)
        out.add (b.muted ? juce::Array<juce::var> { b.pattern, (juce::int64) b.start, 1 } : juce::Array<juce::var> { b.pattern, (juce::int64) b.start });
    return out;
}

std::vector<PatternBlock> blocksFromVar (const juce::var& v, const Song& song)
{
    std::vector<PatternBlock> out;
    if (auto* list = v.getArray())
        for (const auto& b : *list)
            if (b.isArray() && (b.size() == 2 || b.size() == 3))
                out.push_back ({ (int) b[0], (std::int64_t) (juce::int64) b[1], b.size() == 3 && (int) b[2] != 0 });
    patternblocks::normalize (out, (int) song.patterns.size());
    return out;
}

// Round 190gi: audio clip envelopes. Song-level "clipEnvelopes" (only the used ones, renumbered by clipenv::usedOrder);
// a clip refers to its entry at index 25 of its array. Points as the automation clips' ([tick, value, tension] or
// [tick, value, tension, mode]).
juce::var curvePointsToVar (const std::vector<AutomationPoint>& list)
{
    juce::Array<juce::var> points;
    for (const auto& pt : list)
    {
        juce::Array<juce::var> p { (juce::int64) pt.tick, projectNumber (pt.value, 10000.0f) };
        if (pt.mode == AutomationPoint::legacyCurve || (pt.mode == 0 && pt.tension == 0.0f))
            p.add (projectNumber (pt.tension, 1000.0f));
        else
        {
            p.add ((double) pt.tension);
            p.add ((int) pt.mode);
        }
        points.add (p);
    }
    return points;
}

std::vector<AutomationPoint> curvePointsFromVar (const juce::var& v)
{
    std::vector<AutomationPoint> out;
    if (auto* points = v.getArray())
        for (const auto& pt : *points)
            if (pt.isArray() && pt.size() >= 2)
                out.push_back ({ (std::int64_t) (juce::int64) pt[0], juce::jlimit (0.0f, 1.0f, (float) (double) pt[1]),
                                 pt.size() >= 3 ? juce::jlimit (-1.0f, 1.0f, (float) (double) pt[2]) : 0.0f, savedPointMode (pt) });
    std::stable_sort (out.begin(), out.end(), [] (const AutomationPoint& x, const AutomationPoint& y) { return x.tick < y.tick; });
    return out;
}

juce::var clipEnvelopesToVar (const Song& song, const std::vector<int>& remap, int count)
{
    std::vector<const ClipEnvelope*> used ((std::size_t) count, nullptr);
    for (std::size_t i = 0; i < remap.size(); ++i)
        if (remap[i] >= 0 && remap[i] < count)
            used[(std::size_t) remap[i]] = &song.clipEnvelopes[i];
    juce::Array<juce::var> out;
    for (const auto* e : used)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        if (e != nullptr)
        {
            if (! e->volume.empty())
                o->setProperty ("volume", curvePointsToVar (e->volume));
            if (! e->pan.empty())
                o->setProperty ("pan", curvePointsToVar (e->pan));
            if (e->shown != 0)
                o->setProperty ("shown", (int) e->shown);
        }
        out.add (juce::var (o.release()));
    }
    return out;
}

std::vector<ClipEnvelope> clipEnvelopesFromVar (const juce::var& v)
{
    std::vector<ClipEnvelope> out;
    if (auto* list = v.getArray())
        for (const auto& o : *list)
        {
            ClipEnvelope e;
            e.volume = curvePointsFromVar (o["volume"]);
            e.pan = curvePointsFromVar (o["pan"]);
            e.shown = (std::uint8_t) juce::jlimit (0, 2, (int) o["shown"]);
            out.push_back (std::move (e));
        }
    return out;
}

// `envelopes` (the save's clipenv::usedOrder): a clip's envelope index as saved; null = no envelopes written
juce::var clipsToVar (const std::vector<Clip>& list, const std::vector<int>* envelopes = nullptr)
{
    juce::Array<juce::var> clips;

    // [pattern, track, start, length, offset, kind (0 pattern, 1 audio, 2 automation), channel or automation]
    for (const auto& c : list)
    {
        juce::Array<juce::var> clip { c.pattern, c.track, (juce::int64) c.start, (juce::int64) c.length,
                                      (juce::int64) c.offset, (int) c.kind,
                                      c.kind == ClipKind::automation ? c.automation : c.channel };

        // [.., fade-in, fade-out, gain, muted, sub-tick offset, pan, pitch, reversed, stretch] up to the last value that
        // is not the default (round 167k: FL 2026's clip pitch and clip reverse, keys 7/8/9; 167l: the clip stretch)
        const auto fraction = projectNumber (c.offsetFraction, 10000.0f);
        const auto pan = projectNumber (c.pan, 1000.0f);
        const auto pitch = projectNumber (c.pitch, 1000.0f);
        const auto stretch = exactNumbers ? c.stretch : std::round (c.stretch * 1.0e6) / 1.0e6;
        const auto envelope = envelopes != nullptr && c.kind == ClipKind::audio && c.envelope >= 0 && c.envelope < (int) envelopes->size()
                                  ? (*envelopes)[(std::size_t) c.envelope] : -1;
        const int used = c.ghostsHidden ? 17 : envelope >= 0 ? 16 : c.groove != 0 ? 15 : c.followKey || c.keyShift != 0 ? 14 : c.fadeCurve != 0 ? 13 : c.linearFades != 0 || c.flFadeFlags != 0 ? 12 : c.fadeInTension != 0.0f || c.fadeOutTension != 0.0f ? 11 : c.uid != 0 ? 10 : stretch != 1.0 ? 9 : c.reversed ? 8 : pitch != 0.0 ? 7 : pan != 0.0 ? 6 : fraction != 0.0 ? 5 : c.muted ? 4
                       : (c.fadeIn > 0 || c.fadeOut > 0 || c.gain != 1.0f) ? 3 : 0;
        if (used > 0)
        {
            clip.add ((juce::int64) c.fadeIn);
            clip.add ((juce::int64) c.fadeOut);
            // (round 166e: the gain handle reaches −96 dB, so the value keeps 6 significant digits)
            clip.add ([g = (double) c.gain] {
                if (exactNumbers) return g;
                if (g <= 0.0)
                    return 0.0;
                const auto scale = std::pow (10.0, 5.0 - std::floor (std::log10 (g)));
                return std::round (g * scale) / scale;
            }());
            if (used >= 4)
                clip.add (c.muted);
            if (used >= 5)
                clip.add (fraction);
            if (used >= 6)
                clip.add (pan);
            if (used >= 7)
                clip.add (pitch);
            if (used >= 8)
                clip.add (c.reversed);
            if (used >= 9)
                clip.add (stretch);
            if (used >= 10)
                clip.add (uidVar (c.uid)); // Online Sessions (round 168a)
            if (used >= 11)
            {
                clip.add ((double) c.fadeInTension); // FL's fade curves, for the export (round 180d)
                clip.add ((double) c.fadeOutTension);
            }
            if (used >= 12)
            {
                clip.add ((int) c.linearFades); // straight fades: FL's shape 1, or a clip from before round 180d
                clip.add ((juce::int64) c.flFadeFlags);
            }
            if (used >= 13)
                clip.add ((int) c.fadeCurve); // comp crossfades (round 177c): index 21, after round 180d's fade fields
            if (used >= 14)
            {
                clip.add (c.followKey); // follows the project key, and the part of the pitch that is the key's (round 190ds)
                clip.add ((int) c.keyShift);
            }
            if (used >= 15)
                clip.add ((juce::int64) c.groove); // a Playlist pattern clip's groove (round 190fm): index 24
            if (used >= 16)
                clip.add (envelope); // an audio clip's envelopes (round 190gi): index 25, into "clipEnvelopes"
            if (used >= 17)
                clip.add (true); // FL's "Show ghost notes" switched off (round 190tc): index 26 (an older LYNX skips it)
        }

        clips.add (clip);
    }

    return clips;
}

// Needs channels, patterns and automations already loaded to validate the indices.
// `sourceIndex` (round 190tj): each clip read, its index in the saved list (clips that are not valid are skipped)
std::vector<Clip> clipsFromVar (const juce::var& v, const Song& song, std::vector<int>* sourceIndex = nullptr)
{
    std::vector<Clip> out;
    int saved = -1;
    const auto keep = [&out, &saved, sourceIndex] (const Clip& clip) {
        out.push_back (clip);
        if (sourceIndex != nullptr)
            sourceIndex->push_back (saved);
    };

    if (auto* clips = v.getArray())
        for (const auto& c : *clips)
        {
            ++saved;
            if (! c.isArray() || c.size() < 5)
                continue;

            Clip clip;
            clip.pattern = (int) c[0];
            clip.track = juce::jmax (0, (int) c[1]);
            clip.start = juce::jmax<juce::int64> (0, (juce::int64) c[2]);
            clip.length = (juce::int64) c[3];
            clip.offset = juce::jmax<juce::int64> (0, (juce::int64) c[4]);

            if (c.size() >= 10)
            {
                clip.fadeIn = juce::jmax<juce::int64> (0, (juce::int64) c[7]);
                clip.fadeOut = juce::jmax<juce::int64> (0, (juce::int64) c[8]);
                clip.gain = juce::jlimit (0.0f, 63.1f, (float) (double) c[9]); // FL: +36 dB
                clip.muted = c.size() >= 11 && (bool) c[10];
                clip.offsetFraction = c.size() >= 12 ? juce::jlimit (-0.5f, 0.5f, (float) (double) c[11]) : 0.0f;
                clip.pan = c.size() >= 13 ? juce::jlimit (-1.0f, 1.0f, (float) (double) c[12]) : 0.0f;
                clip.pitch = c.size() >= 14 ? juce::jlimit (-48.0f, 48.0f, (float) (double) c[13]) : 0.0f; // (±48: Live's Transpose, round 190hr)
                clip.reversed = c.size() >= 15 && (bool) c[14];
                clip.stretch = c.size() >= 16 ? juce::jlimit (0.01, 100.0, (double) c[15]) : 1.0;
                clip.uid = c.size() >= 17 ? uidFrom (c[16]) : 0;
                clip.fadeInTension = c.size() >= 19 ? (float) (double) c[17] : 0.0f;
                clip.fadeOutTension = c.size() >= 19 ? (float) (double) c[18] : 0.0f;
                clip.linearFades = c.size() >= 20 ? (std::uint8_t) ((int) c[19] & 3) : (std::uint8_t) 0;
                clip.flFadeFlags = c.size() >= 21 ? (std::uint32_t) (juce::int64) c[20] : 0u;
                clip.fadeCurve = c.size() >= 22 ? (std::uint8_t) juce::jlimit (0, 3, (int) c[21]) : 0;
                clip.followKey = c.size() >= 24 && (bool) c[22];
                clip.keyShift = c.size() >= 24 ? (std::int8_t) juce::jlimit (-12, 12, (int) c[23]) : (std::int8_t) 0;
                clip.groove = c.size() >= 25 ? (std::uint32_t) juce::jmax<juce::int64> (0, (juce::int64) c[24]) : 0u; // (round 190fm)
                if (const auto e = c.size() >= 26 ? (int) c[25] : -1; e >= 0 && e < (int) song.clipEnvelopes.size()) // (round 190gi)
                    clip.envelope = e;
                clip.ghostsHidden = c.size() >= 27 && (bool) c[26]; // (round 190tc)
            }

            if (c.size() >= 7 && (int) c[5] == 2)
            {
                clip.kind = ClipKind::automation;
                clip.automation = (int) c[6];

                if (clip.automation >= 0 && clip.automation < (int) song.automations.size() && clip.length > 0)
                    keep (clip);
            }
            else if (c.size() >= 7 && (int) c[5] == 1) // [.., kind, channel]; old files have only 5 fields
            {
                clip.kind = ClipKind::audio;
                clip.channel = (int) c[6];

                if (clip.channel >= 0 && clip.channel < (int) song.channels.size() && clip.length > 0)
                    keep (clip);
            }
            else if (clip.pattern >= 0 && clip.pattern < (int) song.patterns.size() && clip.length > 0)
                keep (clip);
        }

    return out;
}

// Round 190tj (issue #358, core/ItemNotes.h): a clip list's notes, [[clip, text]...] by the clips' indices in the list as
// saved next to it ("playlistClipNotes"); a list without notes writes nothing
juce::var clipNotesToVar (const Song& song, const std::vector<Clip>& list)
{
    juce::Array<juce::var> rows;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (const auto& text = itemnotes::clipNote (song, list[i]); ! text.empty())
            rows.add (juce::Array<juce::var> { (int) i, str (text) });
    return rows.isEmpty() ? juce::var() : juce::var (rows);
}

// ... and back: each clip read gets its own entry of Song::clipNotes (`sourceIndex` from clipsFromVar)
void clipNotesFromVar (const juce::var& v, Song& song, std::vector<Clip>& clips, const std::vector<int>& sourceIndex)
{
    auto* rows = v.getArray();
    if (rows == nullptr || rows->isEmpty())
        return;
    std::map<int, std::string> texts;
    for (const auto& r : *rows)
        if (r.isArray() && r.size() >= 2 && r[1].isString())
            if (auto text = r[1].toString().toStdString(); ! text.empty())
                texts[(int) r[0]] = std::move (text);
    for (std::size_t k = 0; k < clips.size() && k < sourceIndex.size(); ++k)
        if (auto it = texts.find (sourceIndex[k]); it != texts.end() && song.clipNotes.size() < 0xffff)
        {
            song.clipNotes.push_back (it->second);
            clips[k].note = (std::uint16_t) song.clipNotes.size();
        }
}

// The clip grid (round 181a). One object per clip: its settings, and the Clip in the form the Playlist's clips are saved in.
juce::var clipGridToVar (const ClipGrid& grid, const std::vector<int>* envelopes = nullptr)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("quant", (int) grid.globalQuant);
    if (grid.backOnStop)
        root->setProperty ("backOnStop", true);
    if (! grid.followActions)
        root->setProperty ("followActions", false);
    // round 190dr: the Session mixer's sections (only when not the defaults: older projects read the defaults)
    if (grid.mixerView != SessionMixerView {})
    {
        const auto& m = grid.mixerView;
        juce::Array<juce::var> view { m.shown, m.io, m.sends, m.volume, m.trackOptions, m.returns, m.crossfader }; // (round 190kc: + returns, crossfader)
        root->setProperty ("mixerView", view);
    }
    if (grid.cue != SessionCue {}) // round 190nc (DL-110): the Main strip's Solo/Cue switch, Cue Out and Cue Volume
    {
        auto c = std::make_unique<juce::DynamicObject>();
        c->setProperty ("mode", grid.cue.cueMode);
        c->setProperty ("out", grid.cue.out);
        c->setProperty ("outMode", (int) grid.cue.outMode);
        c->setProperty ("volume", grid.cue.volume);
        root->setProperty ("cue", juce::var (c.release()));
    }
    juce::Array<juce::var> scenes;
    for (const auto& scene : grid.scenes)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        if (! scene.name.empty())
            o->setProperty ("name", str (scene.name));
        if (scene.colour != 0)
            o->setProperty ("colour", (juce::int64) scene.colour);
        if (scene.tempo > 0.0)
            o->setProperty ("tempo", scene.tempo);
        if (scene.beatsPerBar > 0)
            o->setProperty ("beatsPerBar", scene.beatsPerBar);
        if (scene.beatsPerBar > 0 && scene.beatUnit != 4) // (round 190em)
            o->setProperty ("beatUnit", scene.beatUnit);
        if (scene.follow != ClipFollow {}) // (round 190lr: the scene's follow action, as a clip's)
        {
            const auto& f = scene.follow;
            juce::Array<juce::var> follow { f.enabled, (int) f.a, (int) f.b, f.chanceA, f.chanceB, f.jumpA, f.jumpB, f.linked, f.iterations, (juce::int64) f.ticks };
            o->setProperty ("follow", follow);
        }
        scenes.add (juce::var (o.release()));
    }
    root->setProperty ("scenes", scenes);
    juce::Array<juce::var> clips;
    for (const auto& clip : grid.clips)
    {
        if (clip.gridSlot < 0 || clip.gridSlot >= (int) grid.slots.size())
            continue;
        const auto& slot = grid.slots[(std::size_t) clip.gridSlot];
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("scene", slot.scene);
        if (! slot.name.empty())
            o->setProperty ("name", str (slot.name));
        if (slot.colour != 0)
            o->setProperty ("colour", (juce::int64) slot.colour);
        if (slot.mode != LaunchMode::trigger)
            o->setProperty ("mode", (int) slot.mode);
        if (slot.quant != LaunchQuant::global)
            o->setProperty ("quant", (int) slot.quant);
        if (slot.legato)
            o->setProperty ("legato", true);
        if (! slot.loop)
            o->setProperty ("loop", false);
        if (slot.noStop)
            o->setProperty ("noStop", true);
        if (slot.blankName) // (round 190em)
            o->setProperty ("blankName", true);
        if (! slot.active) // (round 190im: a deactivated clip)
            o->setProperty ("inactive", true);
        if (slot.groove != 0)
            o->setProperty ("groove", (juce::int64) slot.groove);
        if (slot.startMarker != 0) // (round 190hr: Live's Start marker inside the loop)
            o->setProperty ("startMarker", (juce::int64) slot.startMarker);
        if (slot.ownScale || ! slot.scaleOn) // (round 190hr: the clip's own scale)
        {
            juce::Array<juce::var> scale { slot.ownScale, slot.scaleOn, (int) slot.scaleRoot, (int) slot.scaleIndex };
            o->setProperty ("clipScale", scale);
        }
        if (slot.follow != ClipFollow {})
        {
            const auto& f = slot.follow;
            juce::Array<juce::var> follow { f.enabled, (int) f.a, (int) f.b, f.chanceA, f.chanceB, f.jumpA, f.jumpB, f.linked, f.iterations, (juce::int64) f.ticks };
            o->setProperty ("follow", follow);
        }
        o->setProperty ("clip", clipsToVar ({ clip }, envelopes));
        clips.add (juce::var (o.release()));
    }
    root->setProperty ("clips", clips);
    return juce::var (root.release());
}

std::optional<ClipGrid> clipGridFromVar (const juce::var& v, const Song& song)
{
    if (! v.isObject())
        return std::nullopt;
    ClipGrid grid;
    grid.globalQuant = (LaunchQuant) juce::jlimit (1, (int) LaunchQuant::thirtySecond, (int) v.getProperty ("quant", (int) LaunchQuant::bar));
    grid.backOnStop = (bool) v.getProperty ("backOnStop", false);
    grid.followActions = (bool) v.getProperty ("followActions", true);
    if (const auto* view = v["mixerView"].getArray(); view != nullptr && view->size() >= 5)
    {
        grid.mixerView = { (bool) (*view)[0], (bool) (*view)[1], (bool) (*view)[2], (bool) (*view)[3], (bool) (*view)[4] };
        if (view->size() >= 7) // (round 190kc)
        {
            grid.mixerView.returns = (bool) (*view)[5];
            grid.mixerView.crossfader = (bool) (*view)[6];
        }
    }
    if (const auto& c = v["cue"]; c.isObject()) // round 190nc
    {
        grid.cue.cueMode = (bool) c.getProperty ("mode", false);
        grid.cue.out = juce::jlimit (outputDefault, 255, (int) c.getProperty ("out", outputDefault));
        grid.cue.outMode = (OutputMode) juce::jlimit (0, (int) OutputMode::monoRight, (int) c.getProperty ("outMode", 0));
        grid.cue.volume = juce::jlimit (0.0f, 1.0f, (float) c.getProperty ("volume", 0.85));
    }
    if (const auto* scenes = v["scenes"].getArray())
        for (const auto& o : *scenes)
        {
            ClipGridScene scene;
            scene.name = o["name"].toString().toStdString();
            scene.colour = (std::uint32_t) (juce::int64) o.getProperty ("colour", 0);
            scene.tempo = (double) o.getProperty ("tempo", 0.0);
            scene.beatsPerBar = (int) o.getProperty ("beatsPerBar", 0);
            scene.beatUnit = scene.beatsPerBar > 0 ? session::sceneBeatUnit ((int) o.getProperty ("beatUnit", 4)) : 4;
            if (const auto f = o["follow"]; f.isArray() && f.size() >= 10) // (round 190lr)
            {
                const auto kind = [] (const juce::var& k) { return (FollowKind) juce::jlimit (0, (int) FollowKind::jump, (int) k); };
                scene.follow = { (bool) f[0], kind (f[1]), kind (f[2]), (int) f[3], (int) f[4], (int) f[5], (int) f[6], (bool) f[7], juce::jmax (1, (int) f[8]), juce::jmax<juce::int64> (1, (juce::int64) f[9]) };
            }
            grid.scenes.push_back (std::move (scene));
        }
    if (const auto* clips = v["clips"].getArray())
        for (const auto& o : *clips)
        {
            auto read = clipsFromVar (o["clip"], song);
            if (read.size() != 1 || (int) grid.slots.size() >= launcher::maxSlots)
                continue;
            ClipGridSlot slot;
            slot.scene = juce::jlimit (0, launcher::maxScenes - 1, (int) o["scene"]);
            slot.name = o["name"].toString().toStdString();
            slot.colour = (std::uint32_t) (juce::int64) o.getProperty ("colour", 0);
            slot.mode = (LaunchMode) juce::jlimit (0, (int) LaunchMode::repeat, (int) o.getProperty ("mode", 0));
            slot.quant = (LaunchQuant) juce::jlimit (0, (int) LaunchQuant::thirtySecond, (int) o.getProperty ("quant", 0));
            slot.legato = (bool) o.getProperty ("legato", false);
            slot.loop = (bool) o.getProperty ("loop", true);
            slot.noStop = (bool) o.getProperty ("noStop", false);
            slot.blankName = (bool) o.getProperty ("blankName", false);
            slot.active = ! (bool) o.getProperty ("inactive", false);
            slot.groove = (std::uint32_t) (juce::int64) o.getProperty ("groove", 0);
            slot.startMarker = juce::jmax<juce::int64> (0, (juce::int64) o.getProperty ("startMarker", 0));
            if (const auto sc = o["clipScale"]; sc.isArray() && sc.size() >= 4)
            {
                slot.ownScale = (bool) sc[0];
                slot.scaleOn = (bool) sc[1];
                slot.scaleRoot = (std::int8_t) juce::jlimit (0, 11, (int) sc[2]);
                slot.scaleIndex = (std::int16_t) juce::jmax (0, (int) sc[3]);
            }
            if (const auto f = o["follow"]; f.isArray() && f.size() >= 10)
            {
                const auto kind = [] (const juce::var& k) { return (FollowKind) juce::jlimit (0, (int) FollowKind::jump, (int) k); };
                slot.follow = { (bool) f[0], kind (f[1]), kind (f[2]), (int) f[3], (int) f[4], (int) f[5], (int) f[6], (bool) f[7], juce::jmax (1, (int) f[8]), juce::jmax<juce::int64> (1, (juce::int64) f[9]) };
            }
            auto& clip = read[0];
            clip.start = 0;
            clip.gridSlot = (std::int16_t) grid.slots.size();
            while ((int) grid.scenes.size() <= slot.scene)
                grid.scenes.emplace_back();
            grid.slots.push_back (std::move (slot));
            grid.clips.push_back (clip);
        }
    if (grid.scenes.empty())
        grid.scenes.emplace_back();
    return grid;
}

// The groove pool (round 190bv): only in a project that has one.
juce::var groovePoolToVar (const GroovePool& pool)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("amount", pool.amount);
    juce::Array<juce::var> grooves;
    for (const auto& g : pool.grooves)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("id", (juce::int64) g.id);
        o->setProperty ("name", str (g.name));
        o->setProperty ("base", (int) g.base);
        o->setProperty ("quantize", g.quantize);
        o->setProperty ("timing", g.timing);
        o->setProperty ("random", g.random);
        o->setProperty ("velocity", g.velocity);
        o->setProperty ("length", (juce::int64) g.length);
        juce::Array<juce::var> points; // tick, velocity, tick, velocity…
        for (const auto& p : g.points)
        {
            points.add ((juce::int64) p.tick);
            points.add (p.velocity);
        }
        o->setProperty ("points", points);
        grooves.add (juce::var (o.release()));
    }
    root->setProperty ("grooves", grooves);
    return juce::var (root.release());
}

GroovePool groovePoolFromVar (const juce::var& v)
{
    GroovePool pool;
    if (! v.isObject())
        return pool;
    pool.amount = juce::jlimit (0.0f, groove::maxAmount, (float) (double) v.getProperty ("amount", 1.0));
    if (const auto* grooves = v["grooves"].getArray())
        for (const auto& o : *grooves)
        {
            Groove g;
            g.id = (std::uint32_t) (juce::int64) o.getProperty ("id", 0);
            if (g.id == 0 || groove::find (pool, g.id) != nullptr)
                continue;
            g.name = o["name"].toString().toStdString();
            g.base = (GrooveBase) juce::jlimit (0, (int) GrooveBase::thirtySecond, (int) o.getProperty ("base", (int) GrooveBase::sixteenth));
            g.quantize = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("quantize", 0.0));
            g.timing = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("timing", 1.0));
            g.random = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("random", 0.0));
            g.velocity = juce::jlimit (-1.0f, 1.0f, (float) (double) o.getProperty ("velocity", 0.0));
            g.length = juce::jmax<juce::int64> (groove::baseTicks (g.base), (juce::int64) o.getProperty ("length", 4 * ppq));
            if (const auto* points = o["points"].getArray())
                for (int i = 0; i + 1 < points->size(); i += 2)
                    g.points.push_back ({ juce::jlimit<juce::int64> (0, g.length - 1, (juce::int64) (*points)[i]),
                                          juce::jlimit (0.0f, 1.0f, (float) (double) (*points)[i + 1]) });
            std::stable_sort (g.points.begin(), g.points.end(), [] (const GroovePoint& a, const GroovePoint& b) { return a.tick < b.tick; });
            pool.grooves.push_back (std::move (g));
        }
    return pool;
}

juce::var channelToVar (const ChannelDef& c)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("name", str (c.name));
    o->setProperty ("instrument", instrumentId (c.instrument));
    o->setProperty ("volume", c.volume);
    o->setProperty ("pan", c.pan);
    o->setProperty ("muted", c.muted);
    if (c.ghostHidden)
        o->setProperty ("ghostHidden", true);
    if (c.zipped) // round 190mk (DE-38): FL's zipped channel
        o->setProperty ("zipped", true);
    if (c.soloLock)
        o->setProperty ("soloLock", true);

    if (! c.samplePath.empty())
        o->setProperty ("sample", str (c.samplePath));

    if (! c.controllerState.empty())
        o->setProperty ("controllerState", juce::Base64::toBase64 (c.controllerState.data(), c.controllerState.size()));
    if (! c.pluginState.empty())
        o->setProperty ("pluginState", juce::Base64::toBase64 (c.pluginState.data(), c.pluginState.size()));
    if (c.engineRev != 0)
        o->setProperty ("engineRev", c.engineRev); // (absent = 0: a project from before round natives190kj)
    if (! c.modelParams.empty())
    {
        juce::StringArray values;
        for (auto v : c.modelParams)
            values.add (projectFloatString (v, 7));
        o->setProperty ("modelParams", values.joinIntoString (" "));
    }

    if (! c.zones.empty()) // [file, root, min key, max key, min velocity, max velocity, tune, gain]
    {
        juce::Array<juce::var> zones;
        for (const auto& z : c.zones)
            zones.add (juce::Array<juce::var> { str (z.path), z.rootKey, z.lowKey, z.highKey, z.lowVelocity, z.highVelocity, z.tune, z.gain,
                                                (juce::int64) z.loopStart, (juce::int64) z.loopEnd, z.loopMode });
        o->setProperty ("zones", zones);
    }

    o->setProperty ("mixer", c.mixerTrack);
    if (c.maxPolyphony > 0)
        o->setProperty ("maxPolyphony", c.maxPolyphony);

    if (c.colour != 0)
        o->setProperty ("colour", juce::String::toHexString ((juce::int64) (c.colour & 0xFFFFFF)).paddedLeft ('0', 6));
    if (c.group >= 0)
        o->setProperty ("group", c.group);
    if (c.swingMix != 1.0f)
        o->setProperty ("swingMix", c.swingMix);
    if (! c.keyLabels.empty())
    {
        auto* labels = new juce::DynamicObject();
        for (const auto& [key, label] : c.keyLabels)
            labels->setProperty (juce::String (key), str (label));
        o->setProperty ("keyLabels", juce::var (labels));
    }
    if (c.arp.enabled())
    {
        o->setProperty ("arp", juce::Array<juce::var> { c.arp.direction, c.arp.range, c.arp.stepBeats, c.arp.gate, c.arp.repeat });
        // FL's chord / slide / repeat (REA round 146b)
        juce::Array<juce::var> chord;
        for (auto i : c.arp.chord)
            chord.add (i);
        auto fl = std::make_unique<juce::DynamicObject>();
        fl->setProperty ("chord", chord);
        fl->setProperty ("chordSustain", c.arp.chordSustain);
        fl->setProperty ("slide", c.arp.slide);
        fl->setProperty ("octaveRepeat", c.arp.octaveRepeat);
        o->setProperty ("arpFl", juce::var (fl.release()));
    }
    // FL's Misc tab (REA round 146b): only what differs from the defaults
    if (! (c.misc == ChannelMisc {}))
    {
        const auto& m = c.misc;
        auto misc = std::make_unique<juce::DynamicObject>();
        misc->setProperty ("shift", m.shiftBeats);
        misc->setProperty ("gate", m.gateBeats);
        misc->setProperty ("fullPorta", m.fullPorta);
        if (m.mono) // Polyphony › Mono / Porta / Slide (round 168l)
            misc->setProperty ("mono", true);
        if (m.porta)
            misc->setProperty ("porta", true);
        if (m.portaBeats != ChannelMisc {}.portaBeats)
            misc->setProperty ("portaTime", m.portaBeats);
        misc->setProperty ("echo", juce::Array<juce::var> { m.echo.feedback, m.echo.pan, m.echo.pitch, m.echo.modX, m.echo.modY, m.echo.echoes,
                                                            m.echo.timeBeats, m.echo.pingPong, m.echo.fat });
        misc->setProperty ("velocityTracking", juce::Array<juce::var> { m.velocity.mid, m.velocity.pan, m.velocity.modX, m.velocity.modY });
        misc->setProperty ("keyTracking", juce::Array<juce::var> { m.key.mid, m.key.pan, m.key.modX, m.key.modY });
        if (m.velocity.flmPan != 0.0f) // (round 191k-A: FLM's velocity -> pan law; only when set)
            misc->setProperty ("velocityTrackingFlm", juce::Array<juce::var> { m.velocity.flmPan, m.velocity.flmMid });
        misc->setProperty ("pitchRange", m.pitchRange);
        misc->setProperty ("mainPitch", m.mainPitch);
        misc->setProperty ("rootNote", m.rootNote);
        misc->setProperty ("addToKey", m.addToKey);
        if (m.fineTune != 0.0f)
            misc->setProperty ("fineTune", m.fineTune);
        if (! m.levels.neutral()) // FL's Levels adjustment (round 190dz): pan, volume multiplier, Mod X, Mod Y
            misc->setProperty ("levels", juce::Array<juce::var> { m.levels.pan, m.levels.volume, m.levels.modX, m.levels.modY });
        o->setProperty ("misc", juce::var (misc.release()));
    }
    if (c.cutGroup != 0 || c.cutBy != 0)
        o->setProperty ("cut", juce::Array<juce::var> { c.cutGroup, c.cutBy });
    if (c.cutOthersOnly) // round 190fe
        o->setProperty ("cutOthersOnly", true);
    if (c.cutAtNoteEnd)
        o->setProperty ("cutAtNoteEnd", true);
    // FL's key region and Layer channels (round 164)
    if (c.hasKeyRegion())
        o->setProperty ("keyRegion", juce::Array<juce::var> { c.keyLow, c.keyHigh });
    if (! c.receiveFrom.empty()) // FL's "Receive notes from" (round 165f-rack)
        o->setProperty ("receiveFrom", juce::Array<juce::var> { str (c.receiveFrom), c.receiveMidiChannel });
    if (c.icon != 0) // FL's channel icon index (round 168j)
        o->setProperty ("icon", c.icon);
    if (c.editorScale != 0) // the settings window's Scaling (round 190he)
        o->setProperty ("editorScale", c.editorScale);
    if (c.followChords != 0) // round 190pf: the channel's notes follow the Chord lane (absent = off, as every project before)
        o->setProperty ("followChords", (int) c.followChords);
    if (c.stepTicks != 0) // round 190y6 (issue #451): the row's own step length in the Channel rack (absent = FL's 1/16)
        o->setProperty ("stepTicks", c.stepTicks);
    if (c.mp3Gapless) // round 190yw: the channel's MP3 sample plays gapless (absent = FL's timing, as every project before)
        o->setProperty ("mp3Gapless", true);
        if (c.flWrapperFlags >= 0)
            o->setProperty ("flWrapperFlags", c.flWrapperFlags);
        if (c.smartDisable) // (round 190ok: FL's generator smart disable; absent = off, as every project before it)
            o->setProperty ("smartDisable", true);
    if (! c.flOrigin.empty()) // the FL generator it was imported from (round 171e)
        o->setProperty ("flOrigin", flOriginToVar (c.flOrigin));
    if (! c.liveOrigin.empty()) // the Live instrument it was imported from (round 190xe)
        o->setProperty ("liveOrigin", liveOriginToVar (c.liveOrigin));
    if (c.loopStarterPattern >= 0) // FL's Loop Starter (round 168b): [pattern, slot, category, locked]
        o->setProperty ("loopStarter", juce::Array<juce::var> { c.loopStarterPattern, str (c.loopStarterSlot), str (c.loopStarterCategory), c.loopStarterLocked });
    if (c.simplePad.index >= 0) // round 190fo: a Simple Sampler track's pad: [index, mode, tone, release, group, colour]
        o->setProperty ("simplePad", juce::Array<juce::var> { c.simplePad.index, (int) c.simplePad.mode, c.simplePad.tone, c.simplePad.release,
                                                             c.simplePad.group, c.simplePad.colour });
    if (c.instrument == InstrumentKind::layer)
    {
        auto l = std::make_unique<juce::DynamicObject>();
        juce::Array<juce::var> kids;
        for (const auto k : c.layer.children)
            kids.add (k);
        l->setProperty ("children", kids);
        l->setProperty ("random", c.layer.random);
        l->setProperty ("crossfade", c.layer.crossfade);
        l->setProperty ("sequential", c.layer.sequential);
        l->setProperty ("fade", c.layer.fade);
        o->setProperty ("layer", juce::var (l.release()));
    }

    if (! (c.synth == SynthSettings {}))
    {
        auto synth = std::make_unique<juce::DynamicObject>();
        juce::Array<juce::var> oscs;

        for (const auto& osc : c.synth.osc)
            oscs.add (juce::Array<juce::var> { (int) osc.wave, osc.octave, osc.detune, osc.level, osc.semitones, osc.pan });

        synth->setProperty ("osc", oscs);
        if (std::any_of (c.synth.spectrum.begin(), c.synth.spectrum.end(), [] (float a) { return a != 0.0f; }))
        {
            juce::StringArray amplitudes, phases;
            for (int h = 0; h < SynthSettings::spectrumSize; ++h)
            {
                amplitudes.add (projectFloatString (c.synth.spectrum[(std::size_t) h], 6));
                phases.add (projectFloatString (c.synth.spectrumPhase[(std::size_t) h], 6));
            }
            synth->setProperty ("spectrum", amplitudes.joinIntoString (" "));
            synth->setProperty ("spectrumPhase", phases.joinIntoString (" "));
            if (std::any_of (c.synth.spectrumDecay.begin(), c.synth.spectrumDecay.end(), [] (float t) { return t != 0.0f; }))
            {
                juce::StringArray decays;
                for (auto t : c.synth.spectrumDecay)
                    decays.add (projectFloatString (t, 4));
                synth->setProperty ("spectrumDecay", decays.joinIntoString (" "));
                if (std::any_of (c.synth.spectrumTarget.begin(), c.synth.spectrumTarget.end(), [] (float a) { return a != 0.0f; }))
                {
                    juce::StringArray targets;
                    for (auto a : c.synth.spectrumTarget)
                        targets.add (projectFloatString (a, 6));
                    synth->setProperty ("spectrumTarget", targets.joinIntoString (" "));
                }
            }
        }
        synth->setProperty ("adsr", juce::Array<juce::var> { c.synth.attack, c.synth.decay, c.synth.sustain, c.synth.release });
        synth->setProperty ("filter", juce::Array<juce::var> { c.synth.cutoff, c.synth.resonance, c.synth.filterType });
        if (c.synth.ladder)
            synth->setProperty ("ladder", true);
        if (c.synth.chorus > 0)
            synth->setProperty ("chorus", c.synth.chorus);
        if (c.synth.stereoTremolo > 0.0f)
            synth->setProperty ("stereoTremolo", c.synth.stereoTremolo);
        if (c.synth.vibratoCents > 0.0f)
            synth->setProperty ("vibratoCents", c.synth.vibratoCents);
        if (c.synth.mono)
            synth->setProperty ("mono", true);
        if (c.synth.porta)
            synth->setProperty ("porta", true);
        if (c.synth.portaBeats != SynthSettings {}.portaBeats)
            synth->setProperty ("portaTime", c.synth.portaBeats);
        if (c.synth.am)
            synth->setProperty ("am", true);
        if (c.synth.ring)
            synth->setProperty ("ring", true);
        if (c.synth.keyTrack != 0.0f)
            synth->setProperty ("keyTrack", c.synth.keyTrack);
        if (c.synth.bandGain != std::array<float, 3> { 1.0f, 1.0f, 1.0f })
            synth->setProperty ("bands", juce::String (c.synth.bandGain[0]) + " " + juce::String (c.synth.bandGain[1]) + " " + juce::String (c.synth.bandGain[2]));
        if (c.synth.sweep > 0.0f)
        {
            synth->setProperty ("sweep", c.synth.sweep);
            synth->setProperty ("sweepTime", c.synth.sweepTime);
        }
        if (c.synth.fm > 0.0f)
            synth->setProperty ("fm", juce::Array<juce::var> { c.synth.fm, c.synth.fmDecay, c.synth.fmSustain });

        writeEnvelopes (*synth, c.synth.filterEnv, c.synth.pitchEnv);
        writeLfos (*synth, c.synth.lfo);
        if (c.synth.flVoiceOn) // (round 191v: FL's voice page; absent = off, as every project before)
        {
            juce::Array<juce::var> fl;
            for (auto v : c.synth.flVoice)
                fl.add ((int) v);
            synth->setProperty ("flVoice", fl);
        }
        o->setProperty ("synthSettings", juce::var (synth.release()));
    }

    if (! (c.sampler == SamplerSettings {}))
    {
        auto sampler = std::make_unique<juce::DynamicObject>();
        sampler->setProperty ("pitch", c.sampler.pitch);
        sampler->setProperty ("attack", c.sampler.attack);
        sampler->setProperty ("decay", c.sampler.decay);
        sampler->setProperty ("sustain", c.sampler.sustain);
        sampler->setProperty ("release", c.sampler.release);
        sampler->setProperty ("stretchBeats", c.sampler.stretchBeats);
        sampler->setProperty ("keepPitch", c.sampler.keepPitch);
        if (c.sampler.stretchMethod != StretchMethod::general)
            sampler->setProperty ("stretchMethod", (int) c.sampler.stretchMethod);
        if (c.sampler.flStretchMode != 0)
            sampler->setProperty ("flStretchMode", c.sampler.flStretchMode);
        if (c.sampler.flStretchPitch != 0)
            sampler->setProperty ("flStretchPitch", c.sampler.flStretchPitch);
        if (c.sampler.loopKeyRoot >= 0) // round 190ds: the audio's key (core/KeyFollow.h)
            sampler->setProperty ("loopKey", juce::Array<juce::var> { c.sampler.loopKeyRoot, c.sampler.loopKeyMinor ? 1 : 0, (int) c.sampler.loopKeySource });
        if (c.sampler.stretchPitch != 0.0f)
            sampler->setProperty ("stretchPitch", c.sampler.stretchPitch);
        if (c.sampler.warpModes != WarpModeSettings {}) // round 190fm: the warp mode's own settings, only when changed
        {
            juce::Array<juce::var> list;
            for (const auto v : warpmodes::toList (c.sampler.warpModes))
                list.add (v);
            if (c.sampler.warpModes.complexTransients) // (round 190yt: the twelfth number, only when on)
                list.add (1.0);
            sampler->setProperty ("warpModes", list);
        }
        if (! c.sampler.warp.empty()) // warp markers (round 175a, M1): [seconds, beats] pairs
        {
            juce::Array<juce::var> warp;
            for (const auto& w : c.sampler.warp)
                warp.add (juce::Array<juce::var> { w.seconds, w.beats });
            sampler->setProperty ("warp", warp);
        }
        sampler->setProperty ("region", juce::Array<juce::var> { c.sampler.regionStart, c.sampler.regionEnd });
        if (c.sampler.startOffset > 0.0f)
            sampler->setProperty ("startOffset", c.sampler.startOffset);

        if (! c.sampler.slices.empty())
        {
            juce::Array<juce::var> slices;
            for (auto v : c.sampler.slices)
                slices.add (projectNumber (v, 100000.0f));
            sampler->setProperty ("slices", slices);
        }
        sampler->setProperty ("reverse", c.sampler.reverse);
        sampler->setProperty ("cut", c.sampler.cut);
        if (c.sampler.porta)
            sampler->setProperty ("porta", true);
        if (c.sampler.portaBeats != SamplerSettings {}.portaBeats)
            sampler->setProperty ("portaTime", c.sampler.portaBeats);
        sampler->setProperty ("filter", juce::Array<juce::var> { c.sampler.cutoff, c.sampler.resonance, c.sampler.filterType });
        if (c.sampler.gainDb != 0.0f)
            sampler->setProperty ("gainDb", c.sampler.gainDb);
        // FL's precomputed effects, loop flag and declicking mode (round 167h)
        if (const auto& p = c.sampler.precompute; p.any())
        {
            auto pre = std::make_unique<juce::DynamicObject>();
            for (auto [name, on] : { std::pair { "removeDc", p.removeDc }, { "normalize", p.normalize }, { "reversePolarity", p.reversePolarity },
                                     { "fadeStereo", p.fadeStereo }, { "swapStereo", p.swapStereo }, { "pingPong", p.pingPong } })
                if (on)
                    pre->setProperty (name, true);
            for (auto [name, v] : { std::pair { "fadeIn", p.fadeIn }, { "fadeOut", p.fadeOut }, { "crossfade", p.crossfade }, { "trim", p.trim } })
                if (v != 0)
                    pre->setProperty (name, v);
            // the legacy effects (round 167l), only when not FL's default
            const SamplePrecompute none;
            for (auto [name, v, d] : { std::tuple { "boost", p.boost, none.boost }, { "eq", p.eq, none.eq }, { "ringMix", p.ringMix, none.ringMix },
                                       { "ringFreq", p.ringFreq, none.ringFreq }, { "stereoDelay", p.stereoDelay, none.stereoDelay },
                                       { "cutoff", p.cutoff, none.cutoff }, { "resonance", p.resonance, none.resonance },
                                       { "reverb", p.reverb, none.reverb }, { "reverbType", p.reverbType, none.reverbType }, { "pogo", p.pogo, none.pogo } })
                if (v != d)
                    pre->setProperty (name, v);
            if (p.clip)
                pre->setProperty ("clip", true);
            sampler->setProperty ("precomputed", juce::var (pre.release()));
        }
        if (! c.sampler.useLoopPoints)
            sampler->setProperty ("useLoopPoints", false);
        if (c.sampler.flVelocityLaw)
            sampler->setProperty ("flVelocityLaw", true);
        if (c.sampler.liveVelVol >= 0.0f) // round 190xx
            sampler->setProperty ("liveVelVol", (double) c.sampler.liveVelVol);
        if (c.sampler.clipNoteLegacy) // round 190lq: an audio clip channel's notes on LYNX's pre-0.1.30 law
            sampler->setProperty ("clipNoteLegacy", true);
        if (c.sampler.declickMode != 0)
            sampler->setProperty ("declickMode", c.sampler.declickMode);
        // round 190dh (FL's Sampler page): MUL, the loop knobs' points and the Content options, each only when set
        if (c.sampler.stretchMul != 0)
            sampler->setProperty ("stretchMul", c.sampler.stretchMul);
        if (c.sampler.hasLoopOverride())
        {
            sampler->setProperty ("loopStart", (juce::int64) c.sampler.loopStart);
            sampler->setProperty ("loopEnd", (juce::int64) c.sampler.loopEnd);
        }
        if (c.sampler.keepOnDisk)
            sampler->setProperty ("keepOnDisk", true);
        if (c.sampler.resampleOnLoad)
            sampler->setProperty ("resample", true);
        if (! c.sampler.loadRegions)
            sampler->setProperty ("loadRegions", false);
        if (c.sampler.loadSliceMarkers)
            sampler->setProperty ("loadSliceMarkers", true);
        if (! c.sampler.flVolumeEnvelope.empty())
        {
            juce::Array<juce::var> env;
            for (auto v : c.sampler.flVolumeEnvelope)
                env.add ((int) v);
            sampler->setProperty ("flVolumeEnvelope", env);
        }
        if (! c.sampler.flmPad.empty())
        {
            juce::Array<juce::var> pad;
            for (auto v : c.sampler.flmPad)
                pad.add ((double) v);
            sampler->setProperty ("flmPad", pad);
        }
        if (! c.sampler.flChannel.empty())
        {
            juce::Array<juce::var> fl;
            for (auto v : c.sampler.flChannel)
                fl.add ((int) v);
            sampler->setProperty ("flChannel", fl);
            if (c.sampler.flVoiceLynxLevels)
                sampler->setProperty ("flVoiceLynxLevels", true); // (round 191v; absent = false: FL's own levels)
        }
        writeEnvelopes (*sampler, c.sampler.filterEnv, c.sampler.pitchEnv);
        writeLfos (*sampler, c.sampler.lfo);
        o->setProperty ("samplerSettings", juce::var (sampler.release()));
    }

    if (c.instrument == InstrumentKind::plugin)
        o->setProperty ("plugin", pluginToVar (c.plugin));
    if (c.instrument == InstrumentKind::patcher || c.instrument == InstrumentKind::dashboard) // (a Dashboard's controls: round 164)
        o->setProperty ("patcher", patcherToVar (c.patcher));
    if (c.uid != 0)
        o->setProperty ("uid", uidVar (c.uid));
    if (! c.standIns.empty())
        o->setProperty ("standIns", standInsToVar (c.standIns));
    if (c.ara.active()) // round 190kx: edited in an ARA plugin (only then: every other file is what it was)
        o->setProperty ("ara", juce::Array<juce::var> { str (c.ara.pluginId), str (c.ara.pluginName) });
    if (! c.polyEdit.empty() && c.instrument == InstrumentKind::audioClip) // round 190lk: notes edited in the polyphonic editor
        o->setProperty ("polyEdit", juce::Base64::toBase64 (c.polyEdit.data(), c.polyEdit.size()));
    // Freeze (round 190ay): written only while frozen, so every other project's file is what it was
    if (c.freeze.on())
    {
        auto f = std::make_unique<juce::DynamicObject>();
        f->setProperty ("stems", standInsToVar (c.freeze.stems));
        f->setProperty ("source", str (c.freeze.source));
        // a track freeze (round 190ff) goes under a key of its own: a LYNX SHARE from before it would play its stems
        // through the insert's effects a second time; not knowing the key, it plays the channel live instead
        if (c.freeze.insert != 0)
            f->setProperty ("insert", c.freeze.insert);
        // stems holding the channel's volume / pan (round 190rp): a key of their own too, so a LYNX SHARE from before
        // plays the channel live instead of applying the levels a second time
        const bool levels = c.freeze.insert == 0 && c.freeze.levels;
        o->setProperty (c.freeze.insert != 0 ? "trackFreeze" : levels ? "levelsFreeze" : "freeze", juce::var (f.release()));
    }
    if (c.deactivated) // round 190op (P4): written only when on
        o->setProperty ("deactivated", true);
    if (c.velocityFx.on) // round 191k-7: Live's Velocity as the channel's note-effect slot (absent = none, every project before)
    {
        const auto& v = c.velocityFx;
        auto f = std::make_unique<juce::DynamicObject>();
        if (! v.enabled)
            f->setProperty ("off", true);
        f->setProperty ("drive", v.drive);
        f->setProperty ("compand", v.compand);
        f->setProperty ("random", v.random);
        f->setProperty ("outHi", v.outHi);
        f->setProperty ("outLow", v.outLow);
        f->setProperty ("range", v.range);
        f->setProperty ("lowest", v.lowest);
        f->setProperty ("mode", v.mode);
        f->setProperty ("operation", v.operation);
        o->setProperty ("velocityFx", juce::var (f.release()));
    }

    return juce::var (o.release());
}

ChannelDef channelFromVar (const juce::var& c, const Song& song)
{
    ChannelDef def;
    def.name = c["name"].toString().toStdString();
    def.instrument = instrumentFromId (c["instrument"].toString());
    def.volume = juce::jlimit (0.0f, 1.0f, (float) c.getProperty ("volume", 0.8));
    def.pan = juce::jlimit (-1.0f, 1.0f, (float) c.getProperty ("pan", 0.0));
    def.muted = (bool) c.getProperty ("muted", false);
    def.ghostHidden = (bool) c.getProperty ("ghostHidden", false);
    def.zipped = (bool) c.getProperty ("zipped", false);
    def.soloLock = (bool) c.getProperty ("soloLock", false);
    def.samplePath = c["sample"].toString().toStdString();

    {
        const auto values = juce::StringArray::fromTokens (c.getProperty ("modelParams", "").toString(), " ", "");
        for (int k = 0; k < values.size() && k < 8192; ++k) // (DrumSynth Live: 4562)
            def.modelParams.push_back (values[k].getFloatValue());
    }
    def.engineRev = (int) c.getProperty ("engineRev", 0);
    if (const auto encoded = c["pluginState"].toString(); encoded.isNotEmpty())
    {
        juce::MemoryOutputStream decoded;
        if (juce::Base64::convertFromBase64 (decoded, encoded))
        {
            const auto* bytes = static_cast<const std::uint8_t*> (decoded.getData());
            def.pluginState.assign (bytes, bytes + decoded.getDataSize());
        }
    }
    if (const auto encoded = c["controllerState"].toString(); encoded.isNotEmpty())
    {
        juce::MemoryOutputStream decoded;
        if (juce::Base64::convertFromBase64 (decoded, encoded))
        {
            const auto* bytes = static_cast<const std::uint8_t*> (decoded.getData());
            def.controllerState.assign (bytes, bytes + decoded.getDataSize());
        }
    }

    if (auto* zones = c["zones"].getArray())
        for (const auto& z : *zones)
            if (z.isArray() && z.size() >= 8)
            {
                def.zones.push_back ({ z[0].toString().toStdString(), juce::jlimit (0, 127, (int) z[1]), juce::jlimit (0, 127, (int) z[2]),
                                       juce::jlimit (0, 127, (int) z[3]), juce::jlimit (0, 127, (int) z[4]), juce::jlimit (0, 127, (int) z[5]),
                                       juce::jlimit (-48.0f, 48.0f, (float) (double) z[6]), juce::jlimit (0.0f, 4.0f, (float) (double) z[7]) });

                if (z.size() >= 11) // loop
                {
                    def.zones.back().loopStart = juce::jmax<juce::int64> (0, (juce::int64) z[8]);
                    def.zones.back().loopEnd = juce::jmax<juce::int64> (0, (juce::int64) z[9]);
                    def.zones.back().loopMode = juce::jlimit (0, 2, (int) z[10]);
                }
            }
    def.mixerTrack = juce::jlimit (0, maxMixerTracks - 1, (int) c.getProperty ("mixer", 0));
    def.maxPolyphony = juce::jlimit (0, 128, (int) c.getProperty ("maxPolyphony", 0));
    def.plugin = pluginFromVar (c["plugin"]);

    if (c.hasProperty ("colour"))
        def.colour = 0xFF000000u | (std::uint32_t) c["colour"].toString().getHexValue32();
    if (const int group = c.getProperty ("group", -1); group >= 0 && group < (int) song.channelGroups.size())
        def.group = group;

    def.swingMix = juce::jlimit (0.0f, 1.0f, (float) (double) c.getProperty ("swingMix", 1.0));
    if (auto* labels = c.getProperty ("keyLabels", {}).getDynamicObject())
        for (const auto& p : labels->getProperties())
        {
            const auto key = p.name.toString().getIntValue();
            const auto label = p.value.toString().trim();
            if (key >= 0 && key < 128 && label.isNotEmpty())
                def.keyLabels[key] = label.toStdString();
        }

    if (const auto& arp = c["arp"]; arp.isArray() && arp.size() == 5)
    {
        def.arp.direction = juce::jlimit (0, 5, (int) arp[0]);
        def.arp.range = juce::jlimit (1, 4, (int) arp[1]);
        def.arp.stepBeats = juce::jlimit (1.0f / 192.0f, 4.0f, (float) (double) arp[2]);
        def.arp.gate = juce::jlimit (0.05f, 128.0f / 48.0f, (float) (double) arp[3]);
        def.arp.repeat = juce::jlimit (1, 16, (int) arp[4]);
        if (const auto& fl = c["arpFl"]; fl.isObject())
        {
            if (const auto* chord = fl["chord"].getArray())
                for (const auto& i : *chord)
                    def.arp.chord.push_back (juce::jlimit (-48, 48, (int) i));
            def.arp.chordSustain = (bool) fl.getProperty ("chordSustain", true);
            def.arp.slide = (bool) fl.getProperty ("slide", false);
            def.arp.octaveRepeat = juce::jlimit (0, 16, (int) fl.getProperty ("octaveRepeat", 1));
        }
    }
    def.icon = juce::jlimit (0, 0xFFFF, (int) c.getProperty ("icon", 0));
    if (const auto scale = (int) c.getProperty ("editorScale", 0); scale > 0) // (0 / missing = Host, LYNX's default size)
        def.editorScale = editorscale::storedFor (scale);
    def.flWrapperFlags = (int) c.getProperty ("flWrapperFlags", -1);
    def.smartDisable = (bool) c.getProperty ("smartDisable", false); // (round 190ok)
    def.followChords = (std::uint8_t) juce::jlimit (0, 2, (int) c.getProperty ("followChords", 0)); // (round 190pf)
    // round 190y6 (issue #451): the row's step length; a value LYNX cannot use reads as FL's step
    if (const auto ticks = (int) c.getProperty ("stepTicks", 0); ticks >= rowgrid::minTicks && ticks <= rowgrid::maxTicks && ticks != ticksPerStep)
        def.stepTicks = ticks;
    def.mp3Gapless = (bool) c.getProperty ("mp3Gapless", false); // (round 190yw)
    if (c.hasProperty ("flOrigin"))
        def.flOrigin = flOriginFromVar (c["flOrigin"]);
    if (c.hasProperty ("liveOrigin"))
        def.liveOrigin = liveOriginFromVar (c["liveOrigin"]);
    if (const auto& from = c["receiveFrom"]; from.isArray() && from.size() >= 2)
    {
        def.receiveFrom = from[0].toString().toStdString();
        def.receiveMidiChannel = juce::jlimit (0, 16, (int) from[1]);
    }
    if (const auto& sp = c["simplePad"]; sp.isArray() && sp.size() >= 6 && (int) sp[0] >= 0) // round 190fo
    {
        def.simplePad.index = juce::jlimit (0, 15, (int) sp[0]);
        def.simplePad.mode = (std::uint8_t) juce::jlimit (0, 2, (int) sp[1]);
        def.simplePad.tone = juce::jlimit (-1.0f, 1.0f, (float) (double) sp[2]);
        def.simplePad.release = juce::jlimit (0.0f, 4.0f, (float) (double) sp[3]);
        def.simplePad.group = juce::jlimit (0, 4, (int) sp[4]);
        def.simplePad.colour = juce::jlimit (0, 8, (int) sp[5]);
    }
    if (const auto& ls = c["loopStarter"]; ls.isArray() && ls.size() >= 4 && (int) ls[0] >= 0)
    {
        def.loopStarterPattern = (int) ls[0];
        def.loopStarterSlot = ls[1].toString().toStdString();
        def.loopStarterCategory = ls[2].toString().toStdString();
        def.loopStarterLocked = (bool) ls[3];
    }
    if (const auto& region = c["keyRegion"]; region.isArray() && region.size() >= 2)
    {
        def.keyLow = juce::jlimit (0, 127, (int) region[0]);
        def.keyHigh = juce::jlimit (def.keyLow, 127, (int) region[1]);
    }
    if (const auto& l = c["layer"]; l.isObject())
    {
        if (const auto* kids = l["children"].getArray())
            for (const auto& k : *kids)
                if ((int) k >= 0)
                    def.layer.children.push_back ((int) k);
        def.layer.random = (bool) l.getProperty ("random", false);
        def.layer.crossfade = (bool) l.getProperty ("crossfade", false);
        def.layer.sequential = (bool) l.getProperty ("sequential", false);
        def.layer.fade = juce::jlimit (0.0f, 1.0f, (float) (double) l.getProperty ("fade", 0.0));
    }
    if (const auto& misc = c["misc"]; misc.isObject())
    {
        auto& m = def.misc;
        m.shiftBeats = juce::jlimit (0.0f, 1.0f, (float) (double) misc.getProperty ("shift", 0.0));
        m.gateBeats = juce::jlimit (0.0f, 4.0f, (float) (double) misc.getProperty ("gate", 0.0));
        m.fullPorta = (bool) misc.getProperty ("fullPorta", true);
        m.mono = (bool) misc.getProperty ("mono", false);
        m.porta = (bool) misc.getProperty ("porta", false);
        m.portaBeats = juce::jlimit (0.0f, 8.0f, (float) (double) misc.getProperty ("portaTime", (double) ChannelMisc {}.portaBeats));
        if (const auto& e = misc["echo"]; e.isArray() && e.size() >= 9)
        {
            m.echo.feedback = juce::jlimit (0.0f, 2.0f, (float) (double) e[0]);
            m.echo.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) e[1]);
            m.echo.pitch = juce::jlimit (-4800.0f, 4800.0f, (float) (double) e[2]);
            m.echo.modX = juce::jlimit (-1.0f, 1.0f, (float) (double) e[3]);
            m.echo.modY = juce::jlimit (-1.0f, 1.0f, (float) (double) e[4]);
            m.echo.echoes = juce::jlimit (0, 16, (int) e[5]);
            m.echo.timeBeats = juce::jlimit (1.0f / 192.0f, 16.0f, (float) (double) e[6]);
            m.echo.pingPong = (bool) e[7];
            m.echo.fat = (bool) e[8];
        }
        auto tracking = [] (const juce::var& t, NoteTracking& to) {
            if (! t.isArray() || t.size() < 4)
                return;
            to.mid = juce::jlimit (0, 131, (int) t[0]);
            to.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) t[1]);
            to.modX = juce::jlimit (-1.0f, 1.0f, (float) (double) t[2]);
            to.modY = juce::jlimit (-1.0f, 1.0f, (float) (double) t[3]);
        };
        tracking (misc["velocityTracking"], m.velocity);
        tracking (misc["keyTracking"], m.key);
        if (const auto& f = misc["velocityTrackingFlm"]; f.isArray() && f.size() >= 2) // (round 191k-A)
        {
            m.velocity.flmPan = juce::jlimit (-2.0f, 2.0f, (float) (double) f[0]);
            m.velocity.flmMid = juce::jlimit (0.0f, 1.0f, (float) (double) f[1]);
        }
        m.pitchRange = juce::jlimit (0, 48, (int) misc.getProperty ("pitchRange", 2));
        m.mainPitch = (bool) misc.getProperty ("mainPitch", true);
        m.rootNote = juce::jlimit (0, 127, (int) misc.getProperty ("rootNote", 60));
        m.addToKey = (bool) misc.getProperty ("addToKey", false);
        m.fineTune = juce::jlimit (-100.0f, 100.0f, (float) (double) misc.getProperty ("fineTune", 0.0));
        if (const auto& l = misc["levels"]; l.isArray() && l.size() >= 4)
        {
            m.levels.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) l[0]);
            m.levels.volume = juce::jlimit (0.0f, 2.0f, (float) (double) l[1]);
            m.levels.modX = juce::jlimit (-1.0f, 1.0f, (float) (double) l[2]);
            m.levels.modY = juce::jlimit (-1.0f, 1.0f, (float) (double) l[3]);
        }
    }

    if (const auto& cut = c["cut"]; cut.isArray() && cut.size() == 2)
    {
        def.cutGroup = (int) cut[0];
        def.cutBy = (int) cut[1];
    }
    def.cutOthersOnly = (bool) c.getProperty ("cutOthersOnly", false); // round 190fe
    def.cutAtNoteEnd = (bool) c.getProperty ("cutAtNoteEnd", false);

    if (const auto& s = c["synthSettings"]; s.isObject())
    {
        if (auto* oscs = s["osc"].getArray())
            for (int i = 0; i < oscs->size() && i < 3; ++i)
                if (const auto& o = (*oscs)[i]; o.isArray() && o.size() >= 4)
                {
                    auto& osc = def.synth.osc[(std::size_t) i];
                    osc = { (Waveform) juce::jlimit (0, 5, (int) o[0]), juce::jlimit (-3, 3, (int) o[1]),
                            juce::jlimit (-100.0f, 100.0f, (float) (double) o[2]), juce::jlimit (0.0f, 4.0f, (float) (double) o[3]) }; // > 1: Harmor with volume above 0 dB

                    if (o.size() >= 6) // semitones and pan (since the 3x Osc import)
                    {
                        osc.semitones = juce::jlimit (-11, 11, (int) o[4]);
                        osc.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) o[5]);
                    }
                }

        if (const auto& a = s["adsr"]; a.isArray() && a.size() == 4)
        {
            def.synth.attack = juce::jlimit (0.0f, 10.0f, (float) (double) a[0]);
            def.synth.decay = juce::jlimit (0.0f, 10.0f, (float) (double) a[1]);
            def.synth.sustain = juce::jlimit (0.0f, 1.0f, (float) (double) a[2]);
            def.synth.release = juce::jlimit (0.0f, 10.0f, (float) (double) a[3]);
        }

        if (const auto& f = s["filter"]; f.isArray() && f.size() >= 2)
        {
            def.synth.cutoff = juce::jlimit (20.0f, 20000.0f, (float) (double) f[0]);
            def.synth.resonance = juce::jlimit (0.0f, 1.0f, (float) (double) f[1]);
            def.synth.filterType = f.size() >= 3 ? juce::jlimit (0, 3, (int) f[2]) : 0;
            def.synth.ladder = (bool) s.getProperty ("ladder", false);
            def.synth.chorus = juce::jlimit (0, 3, (int) s.getProperty ("chorus", 0));
            def.synth.stereoTremolo = juce::jlimit (0.0f, 1.0f, (float) (double) s.getProperty ("stereoTremolo", 0.0));
            def.synth.vibratoCents = juce::jlimit (0.0f, 100.0f, (float) (double) s.getProperty ("vibratoCents", 0.0));
        }

        def.synth.mono = (bool) s.getProperty ("mono", false);
        def.synth.porta = (bool) s.getProperty ("porta", false);
        def.synth.portaBeats = juce::jlimit (0.0f, 8.0f, (float) (double) s.getProperty ("portaTime", (double) SynthSettings {}.portaBeats));
        def.synth.am = (bool) s.getProperty ("am", false);
        def.synth.ring = (bool) s.getProperty ("ring", false);
        for (const auto& [key, target] : { std::pair { "spectrum", &def.synth.spectrum }, std::pair { "spectrumPhase", &def.synth.spectrumPhase } })
        {
            const auto values = juce::StringArray::fromTokens (s.getProperty (key, "").toString(), " ", "");
            for (int h = 0; h < values.size() && h < SynthSettings::spectrumSize; ++h)
                (*target)[(std::size_t) h] = juce::jlimit (-16.0f, 16.0f, values[h].getFloatValue());
        }
        {
            const auto values = juce::StringArray::fromTokens (s.getProperty ("spectrumDecay", "").toString(), " ", "");
            for (int h = 0; h < values.size() && h < SynthSettings::spectrumSize; ++h)
                def.synth.spectrumDecay[(std::size_t) h] = juce::jlimit (0.0f, 60.0f, values[h].getFloatValue());
            const auto targets = juce::StringArray::fromTokens (s.getProperty ("spectrumTarget", "").toString(), " ", "");
            for (int h = 0; h < targets.size() && h < SynthSettings::spectrumSize; ++h)
                def.synth.spectrumTarget[(std::size_t) h] = juce::jlimit (0.0f, 16.0f, targets[h].getFloatValue());
        }
        def.synth.keyTrack = juce::jlimit (-2.0f, 2.0f, (float) (double) s.getProperty ("keyTrack", 0.0));
        if (const auto bands = juce::StringArray::fromTokens (s.getProperty ("bands", "").toString(), " ", ""); bands.size() == 3)
            for (int b = 0; b < 3; ++b)
                def.synth.bandGain[(std::size_t) b] = juce::jlimit (0.0f, 4.0f, bands[b].getFloatValue());
        def.synth.sweep = juce::jlimit (0.0f, 200.0f, (float) (double) s.getProperty ("sweep", 0.0));
        def.synth.sweepTime = juce::jlimit (0.0005f, 30.0f, (float) (double) s.getProperty ("sweepTime", 0.1));
        if (const auto* fm = s.getProperty ("fm", {}).getArray(); fm != nullptr && fm->size() >= 3)
        {
            def.synth.fm = juce::jlimit (0.0f, 16.0f, (float) (double) (*fm)[0]);
            def.synth.fmDecay = juce::jlimit (0.0f, 30.0f, (float) (double) (*fm)[1]);
            def.synth.fmSustain = juce::jlimit (0.0f, 1.0f, (float) (double) (*fm)[2]);
        }

        readEnvelopes (s, def.synth.filterEnv, def.synth.pitchEnv);
        readLfos (s, def.synth.lfo);
        if (auto* fl = s["flVoice"].getArray(); fl != nullptr && fl->size() == (int) def.synth.flVoice.size())
        {
            def.synth.flVoiceOn = true;
            for (int i = 0; i < fl->size(); ++i)
                def.synth.flVoice[(std::size_t) i] = (std::int32_t) (int) (*fl)[i];
        }
    }

    if (const auto& s = c["samplerSettings"]; s.isObject())
    {
        def.sampler.pitch = juce::jlimit (-24.0f, 24.0f, (float) (double) s.getProperty ("pitch", 0.0));
        def.sampler.attack = juce::jlimit (0.0f, 2.0f, (float) (double) s.getProperty ("attack", 0.0));
        def.sampler.release = juce::jlimit (0.0f, 4.0f, (float) (double) s.getProperty ("release", 0.0));
        def.sampler.decay = juce::jlimit (0.0f, 10.0f, (float) (double) s.getProperty ("decay", 0.0));
        def.sampler.sustain = juce::jlimit (0.0f, 1.0f, (float) (double) s.getProperty ("sustain", 1.0));
        def.sampler.stretchBeats = juce::jmax (0.0f, (float) (double) s.getProperty ("stretchBeats", 0.0));
        def.sampler.keepPitch = (bool) s.getProperty ("keepPitch", false);
        def.sampler.stretchMethod = (StretchMethod) juce::jlimit (0, stretchMethodCount - 1, (int) s.getProperty ("stretchMethod", 0));
        def.sampler.flStretchMode = (int) s.getProperty ("flStretchMode", 0);
        def.sampler.flStretchPitch = (int) s.getProperty ("flStretchPitch", 0);
        if (const auto& k = s.getProperty ("loopKey", {}); k.isArray() && k.size() >= 3)
        {
            def.sampler.loopKeyRoot = juce::jlimit (0, 11, (int) k[0]);
            def.sampler.loopKeyMinor = (int) k[1] != 0;
            def.sampler.loopKeySource = (std::uint8_t) juce::jlimit (0, 3, (int) k[2]);
        }
        def.sampler.stretchPitch = juce::jlimit (-48.0f, 48.0f, (float) (double) s.getProperty ("stretchPitch", 0.0));
        if (const auto& m = s.getProperty ("warpModes", {}); m.isArray()) // round 190fm
            def.sampler.warpModes = warpmodes::fromList (*m.getArray(), (std::size_t) m.size());
        const auto warpVar = s.getProperty ("warp", {});
        if (const auto* warp = warpVar.getArray())
            for (const auto& w : *warp)
                if (const auto* pair = w.getArray(); pair != nullptr && pair->size() >= 2)
                    def.sampler.warp.push_back ({ (double) (*pair)[0], (double) (*pair)[1] });

        if (auto* slices = s["slices"].getArray())
            for (const auto& v : *slices)
                def.sampler.slices.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) v));

        if (const auto& region = s["region"]; region.isArray() && region.size() == 2)
        {
            def.sampler.regionStart = juce::jlimit (0.0f, 1.0f, (float) (double) region[0]);
            def.sampler.regionEnd = juce::jlimit (0.0f, 1.0f, (float) (double) region[1]);
        }
        def.sampler.startOffset = juce::jlimit (0.0f, 1.0f, (float) (double) s.getProperty ("startOffset", 0.0));
        def.sampler.reverse = (bool) s.getProperty ("reverse", false);
        def.sampler.cut = (bool) s.getProperty ("cut", false);
        def.sampler.porta = (bool) s.getProperty ("porta", false);
        def.sampler.portaBeats = juce::jlimit (0.0f, 8.0f, (float) (double) s.getProperty ("portaTime", (double) SamplerSettings {}.portaBeats));
        def.sampler.gainDb = juce::jlimit (-24.0f, 24.0f, (float) (double) s.getProperty ("gainDb", 0.0));
        if (const auto& pre = s["precomputed"]; pre.isObject())
        {
            auto& p = def.sampler.precompute;
            p.removeDc = (bool) pre.getProperty ("removeDc", false);
            p.normalize = (bool) pre.getProperty ("normalize", false);
            p.reversePolarity = (bool) pre.getProperty ("reversePolarity", false);
            p.fadeStereo = (bool) pre.getProperty ("fadeStereo", false);
            p.swapStereo = (bool) pre.getProperty ("swapStereo", false);
            p.pingPong = (bool) pre.getProperty ("pingPong", false);
            p.fadeIn = juce::jlimit (0, 1024, (int) pre.getProperty ("fadeIn", 0));
            p.fadeOut = juce::jlimit (0, 1024, (int) pre.getProperty ("fadeOut", 0));
            p.crossfade = juce::jlimit (0, 2048, (int) pre.getProperty ("crossfade", 0));
            p.trim = juce::jlimit (0, 32768, (int) pre.getProperty ("trim", 0));
            p.boost = juce::jlimit (0, 256, (int) pre.getProperty ("boost", 0));
            p.eq = juce::jlimit (0, 256, (int) pre.getProperty ("eq", 128));
            p.ringMix = juce::jlimit (0, 256, (int) pre.getProperty ("ringMix", 0));
            p.ringFreq = juce::jlimit (0, 256, (int) pre.getProperty ("ringFreq", 128));
            p.stereoDelay = juce::jlimit (0, 4096, (int) pre.getProperty ("stereoDelay", 2048));
            p.cutoff = juce::jlimit (16, 1024, (int) pre.getProperty ("cutoff", 1024));
            p.resonance = juce::jlimit (0, 640, (int) pre.getProperty ("resonance", 0));
            p.reverb = juce::jlimit (0, 256, (int) pre.getProperty ("reverb", 0));
            p.reverbType = (int) pre.getProperty ("reverbType", 1) == 0 ? 0 : 1;
            p.pogo = juce::jlimit (0, 512, (int) pre.getProperty ("pogo", 256));
            p.clip = (bool) pre.getProperty ("clip", false);
        }
        def.sampler.useLoopPoints = (bool) s.getProperty ("useLoopPoints", true);
        def.sampler.flVelocityLaw = (bool) s.getProperty ("flVelocityLaw", false);
        def.sampler.liveVelVol = s.hasProperty ("liveVelVol") ? juce::jlimit (0.0f, 1.0f, (float) (double) s.getProperty ("liveVelVol", -1.0)) : -1.0f;
        def.sampler.clipNoteLegacy = (bool) s.getProperty ("clipNoteLegacy", false);
        def.sampler.declickMode = juce::jlimit (0, 5, (int) s.getProperty ("declickMode", 0));
        def.sampler.stretchMul = juce::jlimit (-20000, 20000, (int) s.getProperty ("stretchMul", 0));
        if (s.hasProperty ("loopStart") && s.hasProperty ("loopEnd"))
        {
            const auto a = (juce::int64) s.getProperty ("loopStart", -1), b = (juce::int64) s.getProperty ("loopEnd", -1);
            if (a >= 0 && b >= a)
                def.sampler.loopStart = a, def.sampler.loopEnd = b;
        }
        def.sampler.keepOnDisk = (bool) s.getProperty ("keepOnDisk", false);
        def.sampler.resampleOnLoad = (bool) s.getProperty ("resample", false);
        def.sampler.loadRegions = (bool) s.getProperty ("loadRegions", true);
        def.sampler.loadSliceMarkers = (bool) s.getProperty ("loadSliceMarkers", false);

        if (auto* env = s["flVolumeEnvelope"].getArray(); env != nullptr && env->size() == 18)
            for (const auto& v : *env)
                def.sampler.flVolumeEnvelope.push_back ((std::int32_t) (int) v);

        if (auto* pad = s["flmPad"].getArray(); pad != nullptr && pad->size() == 7)
            for (const auto& v : *pad)
                def.sampler.flmPad.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) v));

        if (auto* fl = s["flChannel"].getArray(); fl != nullptr && (fl->size() == 89 || fl->size() == 90))
            for (const auto& v : *fl)
                def.sampler.flChannel.push_back ((std::int32_t) (int) v);
        def.sampler.flVoiceLynxLevels = ! def.sampler.flChannel.empty() && (bool) s.getProperty ("flVoiceLynxLevels", false);

        if (const auto& filter = s["filter"]; filter.isArray() && filter.size() >= 2)
        {
            def.sampler.cutoff = juce::jlimit (20.0f, 20000.0f, (float) (double) filter[0]);
            def.sampler.resonance = juce::jlimit (0.0f, 1.0f, (float) (double) filter[1]);
            def.sampler.filterType = filter.size() >= 3 ? juce::jlimit (0, 3, (int) filter[2]) : 0;
        }

        readEnvelopes (s, def.sampler.filterEnv, def.sampler.pitchEnv);
        readLfos (s, def.sampler.lfo);
    }

    if ((def.instrument == InstrumentKind::patcher || def.instrument == InstrumentKind::dashboard) && c.hasProperty ("patcher"))
        def.patcher = patcherFromVar (c["patcher"], song);
    def.uid = uidFrom (c.getProperty ("uid", {}));
    def.standIns = standInsFromVar (c["standIns"]);
    if (const auto& ara = c["ara"]; ara.isArray() && ara.size() >= 2 && def.instrument == InstrumentKind::audioClip) // (round 190kx)
        def.ara = { ara[0].toString().toStdString(), ara[1].toString().toStdString() };
    if (const auto encoded = c["polyEdit"].toString(); encoded.isNotEmpty() && def.instrument == InstrumentKind::audioClip) // (round 190lk)
    {
        juce::MemoryOutputStream decoded;
        if (juce::Base64::convertFromBase64 (decoded, encoded))
        {
            const auto* bytes = static_cast<const std::uint8_t*> (decoded.getData());
            def.polyEdit.assign (bytes, bytes + decoded.getDataSize());
        }
    }
    for (const auto* key : { "freeze", "trackFreeze", "levelsFreeze" })
        if (const auto& f = c[key]; f.isObject())
        {
            def.freeze.stems = standInsFromVar (f["stems"]);
            def.freeze.source = f["source"].toString().toStdString();
            def.freeze.insert = juce::String (key) == "trackFreeze" ? (int) f.getProperty ("insert", -1) : 0;
            def.freeze.levels = juce::String (key) == "levelsFreeze";
        }
    def.deactivated = (bool) c.getProperty ("deactivated", false); // round 190op (P4)
    if (const auto& f = c["velocityFx"]; f.isObject()) // round 191k-7
    {
        auto& v = def.velocityFx;
        v.on = true;
        v.enabled = ! (bool) f.getProperty ("off", false);
        v.drive = juce::jlimit (-1.0f, 1.0f, (float) f.getProperty ("drive", 0.0));
        v.compand = juce::jlimit (-1.0f, 1.0f, (float) f.getProperty ("compand", 0.0));
        v.random = juce::jlimit (0.0f, 64.0f, (float) f.getProperty ("random", 0.0));
        v.outHi = juce::jlimit (1, 127, (int) f.getProperty ("outHi", 127));
        v.outLow = juce::jlimit (1, 127, (int) f.getProperty ("outLow", 1));
        v.range = juce::jlimit (0, 127, (int) f.getProperty ("range", 127));
        v.lowest = juce::jlimit (0, 127, (int) f.getProperty ("lowest", 1));
        v.mode = juce::jlimit (0, 2, (int) f.getProperty ("mode", 0));
        v.operation = juce::jlimit (0, 2, (int) f.getProperty ("operation", 0));
    }
    // projects saved before round 168l: an FL engine's (or another generator's) Mono / Porta, imported from FL, was
    // only in the LYNX Synth's settings (the Mono box came from FL's Mono flag or a Max of 1; a Max of 1 is not Mono)
    if (const auto& misc = c["misc"]; def.instrument != InstrumentKind::synth && ! misc.hasProperty ("mono") && ! misc.hasProperty ("porta"))
    {
        def.misc.mono = def.synth.mono && def.maxPolyphony != 1;
        def.misc.porta = def.instrument == InstrumentKind::sampler ? def.sampler.porta : def.synth.porta;
        def.misc.portaBeats = def.instrument == InstrumentKind::sampler ? def.sampler.portaBeats : def.synth.portaBeats;
    }
    flpexport::fillThreeOscState (def); // (issue #544: saved without a state by 0.1.34 and older; it sounds the same)
    return def;
}

} // namespace

juce::var mixerTrackToVar (const MixerTrack& t)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty ("name", str (t.name));
    o->setProperty ("volume", t.volume);
    o->setProperty ("pan", t.pan);
    o->setProperty ("muted", t.muted);
    o->setProperty ("solo", t.solo);
    if (t.cue)
        o->setProperty ("cue", true); // round 190nc (DL-110)
    if (! t.soloSources)
        o->setProperty ("soloSources", false);
    if (t.lockState)
        o->setProperty ("lockState", true);
    if (! t.threaded)
        o->setProperty ("threaded", false);
    if (t.separator)
        o->setProperty ("separator", true);
    if (t.folded)
        o->setProperty ("folded", true);
    if (t.spacerAfter) // issue #503 (round 190yv): a visual spacer right of the strip, written only when there is one
        o->setProperty ("spacerAfter", true);
    if (t.deactivated) // round 190op (P4)
        o->setProperty ("deactivated", true);
    if (! t.effectsOn) // round 190to (item 96): FL's per-insert effects switch, written only when off
        o->setProperty ("effectsOn", false);
    if (t.dock != MixerDock::middle)
        o->setProperty ("dock", t.dock == MixerDock::left ? "left" : "right");

    if (! t.toMaster)
        o->setProperty ("toMaster", false);
    if (t.masterLevel != 1.0f)
        o->setProperty ("masterLevel", projectNumber (t.masterLevel, 10000.0f));
    if (t.colour != 0)
        o->setProperty ("colour", juce::String::toHexString ((juce::int64) (t.colour & 0xFFFFFF)).paddedLeft ('0', 6));
    if (t.stereo != 0.0f)
        o->setProperty ("stereo", projectNumber (t.stereo, 1000.0f));
    if (t.invertPhase)
        o->setProperty ("invertPhase", true);
    if (t.swapChannels)
        o->setProperty ("swap", true);
    if (t.inputChannel >= 0) // external audio input: device channel (0-based), stereo pair or mono
    {
        o->setProperty ("input", t.inputChannel);
        if (! t.inputStereo)
            o->setProperty ("inputMono", true);
    }
    if (monitorKeyWritten (t.monitor)) // (no key = "Auto": LYNX's default before round 190ev)
        o->setProperty ("monitor", (int) t.monitor);
    if (t.recordSafe)
        o->setProperty ("recordSafe", true);
    // round 190kc: Live's return tracks and Crossfade Assign
    if (t.liveReturn)
        o->setProperty ("liveReturn", true);
    if (t.current) // (round 190mv: FL's Current track)
        o->setProperty ("current", true);
    if (t.returnPre)
        o->setProperty ("returnPre", true);
    if (! t.returnSendsOn.empty())
    {
        juce::Array<juce::var> on;
        for (const auto target : t.returnSendsOn)
            on.add (target);
        o->setProperty ("returnSendsOn", on);
    }
    if (t.crossfade != CrossfadeAssign::none)
        o->setProperty ("crossfade", t.crossfade == CrossfadeAssign::a ? "A" : "B");
    if (! t.recordTo.empty())
        o->setProperty ("recordTo", str (t.recordTo));
    if (t.recordSource != RecordSource::postEq) // round 168x: FL's "Record" position (Post EQ, FL's default, not written)
        o->setProperty ("recordSource", (int) t.recordSource);
    if (t.recordDryToo)
        o->setProperty ("recordDryToo", true);
    if (t.latencyMs != 0.0f) // FL's manual track latency, ms (REA round 165f-mixer)
        o->setProperty ("latencyMs", projectNumber (t.latencyMs, 1000.0f));
    if (t.latencyBypass != LatencyBypass::never)
        o->setProperty ("latencyBypass", t.latencyBypass == LatencyBypass::always ? "always" : "whenIdle");
    if (! t.compensateMasterLatency)
        o->setProperty ("compensateMaster", false);
    if (t.icon != 0) // FL's mixer track icon index (round 168j)
        o->setProperty ("icon", t.icon);
    if (t.outputChannel != outputDefault) // hardware output target (REA round 156): -1 = none, else device channel
    {
        o->setProperty ("output", t.outputChannel);
        if (t.outputMode != OutputMode::stereo)
            o->setProperty ("outputMode", t.outputMode == OutputMode::monoSum ? "mono" : t.outputMode == OutputMode::monoLeft ? "left" : "right");
    }
    if (t.masterChannel >= 0) // issue #289 (round 190ya): the route to the Master lands on Master channel k (+ the mode)
    {
        o->setProperty ("masterChannel", t.masterChannel);
        o->setProperty ("masterMode", t.masterMode == OutputMode::stereo ? "stereo" : t.masterMode == OutputMode::monoLeft ? "left" : t.masterMode == OutputMode::monoRight ? "right" : "mono");
    }
    if (! (t.eq == TrackEq {})) // [gains dB, frequencies Hz, widths 0..1] of the 3 bands
        o->setProperty ("eq", juce::Array<juce::var> { t.eq.gainDb[0], t.eq.gainDb[1], t.eq.gainDb[2], t.eq.hz[0], t.eq.hz[1], t.eq.hz[2],
                                                       t.eq.width[0], t.eq.width[1], t.eq.width[2] });
    if (t.eq.bypassed)
        o->setProperty ("eqBypassed", true);

    if (! t.sends.empty())
    {
        juce::Array<juce::var> sends;

        for (const auto& send : t.sends)
            sends.add (juce::Array<juce::var> { send.target, projectNumber (send.level, 10000.0f) });

        o->setProperty ("sends", sends);
        // LYNX's pre-fader sends (round 190aq): their targets, written only when one is used. A version from before
        // ignores the list and plays those sends post-fader (its loader takes "sends" entries of two values only).
        juce::Array<juce::var> pre;
        for (const auto& send : t.sends)
            if (send.pre)
                pre.add (send.target);
        if (! pre.isEmpty())
            o->setProperty ("preSends", pre);
    }
    if (! t.lostSends.empty()) // round 186c: [name, level] of each send to a deleted insert
    {
        juce::Array<juce::var> lost;
        for (const auto& l : t.lostSends)
            lost.add (juce::Array<juce::var> { str (l.to), projectNumber (l.level, 10000.0f) });
        o->setProperty ("lostSends", lost);
    }

    juce::Array<juce::var> effects;

    for (const auto& slot : t.effects)
        effects.add (effectToVar (slot));

    if (! effects.isEmpty())
        o->setProperty ("effects", effects);
    if (t.splitPan) // round 190zp-B (287434): Live's Split Stereo Pan Mode, written only when on
        o->setProperty ("splitPan", juce::Array<juce::var> { projectNumber (t.panLeft, 10000.0f), projectNumber (t.panRight, 10000.0f) });
    if (t.slotRows > 0) // the effect slot rows shown, when not FL's 10 (PR #260, round 190qf; FL 2026.2)
        o->setProperty ("slotRows", juce::jlimit (1, maxEffectSlots, t.slotRows));
    if (t.chainBlend < 1.0f) // the Simple workflow's Blend (round 190bu)
        o->setProperty ("chainBlend", projectNumber (t.chainBlend, 10000.0f));
    if (! t.chainPreset.empty())
        o->setProperty ("chainPreset", str (t.chainPreset));
    if (! t.smartControls.empty()) // (round 190ke: the Simple Controls tab's own mapping)
        o->setProperty ("smartControls", str (t.smartControls));
    if (! t.standIns.empty())
        o->setProperty ("standIns", standInsToVar (t.standIns));
    if (! t.notes.empty()) // round 190tj (issue #358): the insert's notes (the Notes window)
        o->setProperty ("notes", str (t.notes));

    return juce::var (o.release());
}

MixerTrack mixerTrackFromVar (const juce::var& t)
{
    MixerTrack track;
    track.name = t["name"].toString().toStdString();
    track.volume = juce::jlimit (0.0f, 1.0f, (float) t.getProperty ("volume", unityFader));
    track.pan = juce::jlimit (-1.0f, 1.0f, (float) t.getProperty ("pan", 0.0));
    track.muted = (bool) t.getProperty ("muted", false);
    track.solo = (bool) t.getProperty ("solo", false);
    track.cue = (bool) t.getProperty ("cue", false);
    track.soloSources = (bool) t.getProperty ("soloSources", true);
    track.lockState = (bool) t.getProperty ("lockState", false);
    track.threaded = (bool) t.getProperty ("threaded", true);
    track.separator = (bool) t.getProperty ("separator", false);
    track.folded = (bool) t.getProperty ("folded", false);
    track.spacerAfter = (bool) t.getProperty ("spacerAfter", false); // issue #503 (round 190yv)
    track.deactivated = (bool) t.getProperty ("deactivated", false); // round 190op (P4)
    track.effectsOn = (bool) t.getProperty ("effectsOn", true);       // round 190to (item 96)
    track.dock = t["dock"].toString() == "left" ? MixerDock::left : t["dock"].toString() == "right" ? MixerDock::right : MixerDock::middle;
    track.toMaster = (bool) t.getProperty ("toMaster", true);
    track.masterLevel = juce::jlimit (0.0f, maxFaderGain, (float) (double) t.getProperty ("masterLevel", 1.0));
    track.stereo = juce::jlimit (-1.0f, 1.0f, (float) (double) t.getProperty ("stereo", 0.0));

    if (t.hasProperty ("colour"))
        track.colour = 0xFF000000u | (std::uint32_t) t["colour"].toString().getHexValue32();
    track.invertPhase = (bool) t.getProperty ("invertPhase", false);
    track.swapChannels = (bool) t.getProperty ("swap", false);
    track.inputChannel = juce::jlimit (-1, 255, (int) t.getProperty ("input", -1));
    track.inputStereo = ! (bool) t.getProperty ("inputMono", false);
    track.monitor = monitorFromKey ((int) t.getProperty ("monitor", 0), t.hasProperty ("monitor"));
    track.recordSafe = (bool) t.getProperty ("recordSafe", false);
    track.liveReturn = (bool) t.getProperty ("liveReturn", false); // (round 190kc)
    track.current = (bool) t.getProperty ("current", false); // (round 190mv)
    track.returnPre = (bool) t.getProperty ("returnPre", false);
    if (const auto* on = t["returnSendsOn"].getArray())
        for (const auto& target : *on)
            if ((int) target > 0 && (int) target < maxMixerTracks)
                track.returnSendsOn.push_back ((int) target);
    if (const auto side = t.getProperty ("crossfade", "").toString(); side == "A" || side == "B")
        track.crossfade = side == "A" ? CrossfadeAssign::a : CrossfadeAssign::b;
    track.recordTo = t.getProperty ("recordTo", "").toString().toStdString();
    track.recordSource = (RecordSource) juce::jlimit (0, 5, (int) t.getProperty ("recordSource", (int) RecordSource::postEq));
    track.recordDryToo = (bool) t.getProperty ("recordDryToo", false);
    track.latencyMs = juce::jlimit (-maxTrackLatencyMs, maxTrackLatencyMs, (float) (double) t.getProperty ("latencyMs", 0.0));
    if (const auto bypass = t["latencyBypass"].toString(); bypass == "always")
        track.latencyBypass = LatencyBypass::always;
    else if (bypass == "whenIdle")
        track.latencyBypass = LatencyBypass::whenRecordingOrStopped;
    track.compensateMasterLatency = (bool) t.getProperty ("compensateMaster", true);
    track.icon = juce::jlimit (0, 0xFFFF, (int) t.getProperty ("icon", 0));
    track.chainBlend = juce::jlimit (0.0f, 1.0f, (float) (double) t.getProperty ("chainBlend", 1.0));
    if (const auto* split = t["splitPan"].getArray(); split != nullptr && split->size() >= 2) // round 190zp-B (287434)
    {
        track.splitPan = true;
        track.panLeft = juce::jlimit (-1.0f, 1.0f, (float) (double) (*split)[0]);
        track.panRight = juce::jlimit (-1.0f, 1.0f, (float) (double) (*split)[1]);
    }
    if (const auto rows = (int) t.getProperty ("slotRows", 0); rows > 0 && rows != flEffectSlots) // (PR #260, round 190qf)
        track.slotRows = juce::jmin (rows, maxEffectSlots);
    track.chainPreset = t.getProperty ("chainPreset", "").toString().toStdString();
    track.smartControls = t.getProperty ("smartControls", "").toString().toStdString();
    track.outputChannel = juce::jlimit (outputDefault, 255, (int) t.getProperty ("output", outputDefault));
    if (const auto mode = t["outputMode"].toString(); mode == "mono")
        track.outputMode = OutputMode::monoSum;
    else if (mode == "left")
        track.outputMode = OutputMode::monoLeft;
    else if (mode == "right")
        track.outputMode = OutputMode::monoRight;
    track.masterChannel = juce::jlimit (-1, 11, (int) t.getProperty ("masterChannel", -1)); // (issue #289, round 190ya)
    if (const auto mode = t["masterMode"].toString(); mode == "stereo")
        track.masterMode = OutputMode::stereo;
    else if (mode == "left")
        track.masterMode = OutputMode::monoLeft;
    else if (mode == "right")
        track.masterMode = OutputMode::monoRight;

    if (const auto& eq = t["eq"]; eq.isArray() && eq.size() == 9)
        for (std::size_t b = 0; b < 3; ++b)
        {
            track.eq.gainDb[b] = juce::jlimit (-18.0f, 18.0f, (float) (double) eq[(int) b]);
            track.eq.hz[b] = juce::jlimit (10.0f, 16000.0f, (float) (double) eq[(int) b + 3]);
            track.eq.width[b] = juce::jlimit (0.0f, 1.0f, (float) (double) eq[(int) b + 6]);
        }
    track.eq.bypassed = (bool) t.getProperty ("eqBypassed", false);

    if (auto* sends = t["sends"].getArray())
        for (const auto& send : *sends)
            if (send.isArray() && send.size() == 2)
                track.sends.push_back ({ (int) send[0], juce::jlimit (0.0f, maxFaderGain, (float) (double) send[1]) });
    if (auto* pre = t["preSends"].getArray())
        for (const auto& target : *pre)
            for (auto& send : track.sends)
                if (send.target == (int) target)
                    send.pre = true;
    if (auto* lost = t["lostSends"].getArray())
        for (const auto& l : *lost)
            if (l.isArray() && l.size() == 2)
                track.lostSends.push_back ({ l[0].toString().toStdString(), juce::jlimit (0.0f, maxFaderGain, (float) (double) l[1]) });

    if (auto* effects = t["effects"].getArray())
        for (const auto& e : *effects)
        {
            if ((int) track.effects.size() >= maxEffectSlots)
                continue;
            if (auto slot = effectFromVar (e))
                track.effects.push_back (std::move (*slot));
        }
    track.standIns = standInsFromVar (t["standIns"]);
    track.notes = t["notes"].toString().toStdString(); // (round 190tj)

    return track;
}

// Round 190wv: the tempo can move while the song plays (a tempo automation, a pattern's Tempo events): Song::tempoRev matters
static bool tempoMovesIn (const Song& song)
{
    for (const auto& a : song.automations)
        if (a.target.kind == AutomationTargetKind::tempo)
            return true;
    for (const auto& p : song.patterns)
        for (const auto& lane : p.events)
            if (lane.target.kind == AutomationTargetKind::tempo && ! lane.events.empty())
                return true;
    return false;
}

juce::String toJson (const Song& song, bool stampVersion)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("format", "lynx-project");
    root->setProperty ("version", currentVersion);
    if (stampVersion)
        root->setProperty ("savedBy", JUCE_APPLICATION_VERSION_STRING); // the build that wrote it (round 177d, pain point 37)
    root->setProperty ("beatsLaw190gx", true); // round 190gx: channels without a Beats law of their own use the Measured one
    root->setProperty ("warpLaw190ik", true); // round 190ik: channels without laws of their own use PitchAware Beats and the new engines
    root->setProperty ("clipNotes190lq", true); // round 190lq: audio clip channels without "clipNoteLegacy" play notes on FL's law
    root->setProperty ("bpm", song.bpm);
    root->setProperty ("beatsPerBar", song.beatsPerBar);
    if (song.beatUnit != 4) // (round 190fg: the meter's denominator; older files read n/4)
        root->setProperty ("beatUnit", meterUnit (song.beatUnit));
    if (song.flAutomationPpq > 0) // (round 190tk: FL's automation timing, an imported FL project's PPQ; older files: LYNX's)
        root->setProperty ("flAutomationPpq", song.flAutomationPpq);
    if (song.tempoRev > 0 && tempoMovesIn (song)) // (round 190wv: a moving tempo held per FL tick; older files: per audio block)
        root->setProperty ("tempoRev", song.tempoRev);

    if (song.swing > 0.0f)
        root->setProperty ("swing", projectNumber (song.swing, 1000.0f));
    if (song.swingEighths) // (issue #479, round 190yt: only when on, so every other file stays as it was)
        root->setProperty ("swingEighths", true);
    if (song.chanceSeed != 0)
        root->setProperty ("chanceSeed", (juce::int64) song.chanceSeed);
    if (! song.channelGroups.empty())
    {
        juce::Array<juce::var> groups;
        for (const auto& name : song.channelGroups)
            groups.add (str (name));
        root->setProperty ("channelGroups", groups);
    }
    if (song.masterPitch != 0.0f)
        root->setProperty ("masterPitch", (double) song.masterPitch);
    if (song.mainVolume != unityFader) // (round 190oa, DF-21)
        root->setProperty ("mainVolume", (double) song.mainVolume);
    if (song.masterLook.id != 0) // the Finish dock's Master look (round 189k)
    {
        const auto& l = song.masterLook;
        root->setProperty ("masterLook", juce::String (l.id) + " " + projectFloatString (l.intensity, 4) + " " + projectFloatString (l.tone[0], 2) + " "
                                             + projectFloatString (l.tone[1], 2) + " " + projectFloatString (l.tone[2], 2) + " "
                                             + projectFloatString (l.inputDb, 2));
    }
    if (song.substitutesBypassed)
        root->setProperty ("substitutesBypassed", true);
    // round 190kc: Live's crossfader (only when not the defaults)
    if (song.crossfader != 0.0f)
        root->setProperty ("crossfader", (double) song.crossfader);
    if (song.crossfadeCurve != 2)
        root->setProperty ("crossfadeCurve", song.crossfadeCurve);
    if (song.cleanMixer)
        root->setProperty ("cleanMixer", true);
    if (song.performanceMode)
        root->setProperty ("performanceMode", true);
    if (song.autoCrossfades)
        root->setProperty ("autoCrossfades", true);
    if (song.linkTracksToMixer) // round 190gz (issue #170): LYNX's "Link Playlist tracks to mixer tracks"
        root->setProperty ("linkTracksToMixer", true);
    if (! song.tracker.isDefault()) // round 190nw: the tracker editor's view settings (only when changed)
    {
        auto* t = new juce::DynamicObject();
        t->setProperty ("rowsPerBeat", song.tracker.rowsPerBeat);
        t->setProperty ("pan", song.tracker.showPan);
        t->setProperty ("delay", song.tracker.showDelay);
        t->setProperty ("fx", song.tracker.showFx);
        juce::Array<juce::var> groups;
        for (const auto& g : song.tracker.groups)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", str (g.name));
            juce::Array<juce::var> channels;
            for (auto uid : g.channels)
                channels.add (uidVar (uid));
            o->setProperty ("channels", channels);
            groups.add (juce::var (o));
        }
        if (! groups.isEmpty())
            t->setProperty ("groups", groups);
        root->setProperty ("tracker", juce::var (t));
    }
    if (song.compCrossfadeMs != Song::defaultCompCrossfadeMs)
        root->setProperty ("compCrossfadeMs", (double) song.compCrossfadeMs);
    if (song.playTruncatedNotes)
        root->setProperty ("playTruncatedNotes", true);
    if (song.muteRunsEffects)
        root->setProperty ("muteRunsEffects", true);
    if (song.slideNoteProps)
        root->setProperty ("slideNoteProps", true); // (issue #236)
    if (song.exportMarkers)
        root->setProperty ("exportMarkers", true); // (round 190pr)
    if (song.patternClipTakeover)
        root->setProperty ("patternClipTakeover", true);
    if (song.mutedInsertsSkip)
        root->setProperty ("mutedInsertsSkip", true);
    if (song.fastDeclick)
        root->setProperty ("fastDeclick", true);
    if (song.panLawDb != 0) // round 190zu-C: a dB pan law after FL's two
        root->setProperty ("panLawDb", juce::String (std::array<const char*, 5> { "", "-3", "-4.5", "-6", "0" }[std::min<std::size_t> (song.panLawDb, 4)]));
    if (song.panTriangular)
        root->setProperty ("panLaw", "triangular");
    if (song.masterChannels != 2) // (issue #289, round 190ya: absent = stereo, as every project before)
        root->setProperty ("masterChannels", song.masterChannels);
    if (song.masterFoldDown)
        root->setProperty ("masterFoldDown", true);
    if (song.flPluginLevels) // (round 190ad: absent = LYNX's own law, as every project saved before)
        root->setProperty ("pluginLevels", "fl");
    if (song.flTrialSaved) // (round 190qt: from an FL trial save; absent = registered / LYNX's own, older readers ignore it)
        root->setProperty ("flTrialSaved", true);
    // FL's mixer › Plugin delay compensation, Time settings, Piano Roll scale highlighting, data folder (round 168j)
    if (! song.autoPdc)
        root->setProperty ("autoPdc", false);
    if (! song.compensateAutomations)
        root->setProperty ("compensateAutomations", false);
    if (song.compensateMixerLevels) // round 190hq: LYNX's fader / route automation compensation (absent = before 190hq: off)
        root->setProperty ("mixerLevelPdc190hq", true);
    if (song.timeSignatureMode)
        root->setProperty ("timeSettings", "signature");
    if (song.scaleHighlight != Song::ScaleHighlight {})
        root->setProperty ("scaleHighlight", juce::Array<juce::var> { song.scaleHighlight.scale, song.scaleHighlight.root });
    if (! song.dataFolder.empty())
        root->setProperty ("dataFolder", str (song.dataFolder));
    if (! song.keyboardChords.empty()) // round 190ds: the Chord pad's chord set, [root, quality, octave, [extensions]]
    {
        juce::Array<juce::var> chords;
        for (const auto& k : song.keyboardChords)
        {
            juce::Array<juce::var> ext;
            for (auto e : k.extensions)
                ext.add (e);
            chords.add (juce::Array<juce::var> { k.root, k.quality, k.octave, ext });
        }
        root->setProperty ("keyboardChords", chords);
    }
    if (! song.midiGenerate.isDefault()) // round 190fm: the MIDI Tools generators' settings (core/MidiGenerateOptions.h)
        root->setProperty ("midiGenerate", str (midigen::encode (song.midiGenerate)));
    if (! song.info.empty())
    {
        auto info = std::make_unique<juce::DynamicObject>();
        auto set = [&info] (const char* key, const std::string& value) {
            if (! value.empty())
                info->setProperty (key, str (value));
        };
        set ("title", song.info.title);
        set ("author", song.info.author);
        set ("genre", song.info.genre);
        set ("url", song.info.url);
        set ("comments", song.info.comments);
        if (song.info.showOnOpen)
            info->setProperty ("showOnOpen", true);
        if (song.info.created > 0.0)
            info->setProperty ("created", song.info.created);
        if (song.info.workSeconds > 0.0)
            info->setProperty ("workSeconds", song.info.workSeconds);
        root->setProperty ("info", juce::var (info.release()));
    }
    root->setProperty ("currentPattern", song.currentPattern);

    juce::Array<juce::var> channels;

    for (const auto& c : song.channels)
        channels.add (channelToVar (c));

    root->setProperty ("channels", channels);

    juce::Array<juce::var> patterns;

    for (const auto& p : song.patterns)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("name", str (p.name));
        if (p.uid != 0)
            o->setProperty ("uid", uidVar (p.uid));

        if (p.lengthTicks > 0)
            o->setProperty ("length", (juce::int64) p.lengthTicks);
        // round 190uf: a draft length (a clip drawn to write into, core/Song.h): kept as it is, so the project reopens the
        // same; the copy for 0.1.32 gives a written draft the automatic length it plays as (engine/ProjectDowngrade.cpp)
        if (p.draftLength && p.lengthTicks > 0)
            o->setProperty ("draftLength", true);

        if (p.colour != 0)
            o->setProperty ("colour", juce::String::toHexString ((juce::int64) (p.colour & 0xFFFFFF)).paddedLeft ('0', 6));

        // the Channel Rack's looping (round 165f-rack): on, type, and the loop points [channel, setting]
        if (p.loopOn)
            o->setProperty ("loopOn", true);
        if (p.trackClip) // round 190ne: a track clip (core/TrackClips.h); an older LYNX lists it as an ordinary pattern
            o->setProperty ("trackClip", true);
        if (! p.loopStarterGenre.empty()) // FL's Loop Starter genre (round 168b)
            o->setProperty ("loopStarterGenre", str (p.loopStarterGenre));
        if (p.loopMode != RackLoopMode::steps)
            o->setProperty ("loopMode", (int) p.loopMode);
        if (! p.channelLoops.empty())
        {
            juce::Array<juce::var> loops;
            for (const auto& l : p.channelLoops)
                loops.add (juce::Array<juce::var> { l.channel, l.setting });
            o->setProperty ("channelLoops", loops);
        }

        // the Piano roll's pattern markers (round 168g): [tick, name, numerator, denominator(, action)] like the Playlist's
        if (! p.markers.empty())
        {
            juce::Array<juce::var> markers;
            for (const auto& m : p.markers)
            {
                juce::Array<juce::var> one { (juce::int64) m.tick, str (m.name), m.numerator, m.denominator };
                if (m.action != 0)
                    one.add (m.action);
                markers.add (one);
            }
            o->setProperty ("markers", markers);
            if (metergrid::changes (p.markers) && ! p.projectBars) // issue #504 (round 193d): automatic length in its own bars
                o->setProperty ("ownBars", true);
            // round 190nu (core/KeyRegions.h): the Key/Scale markers' keys, [marker index, root, scale], beside the list
            // (a marker array longer than 5 is skipped whole by older releases; this way they keep the named marker)
            juce::Array<juce::var> keys;
            for (int i = 0; i < (int) p.markers.size(); ++i)
                if (const auto& m = p.markers[(std::size_t) i]; m.action == Marker::keyScale)
                    keys.add (juce::Array<juce::var> { i, m.keyRoot, m.keyFlScale });
            if (! keys.isEmpty())
                o->setProperty ("markerKeys", keys);
        }

        juce::Array<juce::var> notes, held;

        for (const auto& n : p.notes)
        {
            juce::Array<juce::var> note { (juce::int64) n.start, (juce::int64) n.length, n.channel, n.key,
                                          projectNumber (n.velocity, 1000.0f) };

            // [.., pan, fine pitch, muted] only when not default
            // [.., release, mod X, mod Y (, colour)]
            // [.., colour, group, chance, velocity range, chance group, play one] (round 187c)
            // [.., chance group, play one, curves] (issue #108, MPE stage 2: core/NoteCurves.h): the note's pitch / timbre /
            // pressure curves, each a flat [tick, value, tick, value, ...] list (ticks from the note's start), only with curves
            // [.., curves, repeat] (issue #208: FL's note repeat; the curves slot is null without curves)
            // [.., repeat, ratchets, ratchet velocity, condition, cycle, cycle mask] (round 190pm, research190oe P19; only with
            // ratchets or a Condition: the repeat slot is then written, 0 without one)
            const auto extended = n.ratchets != 0 || n.ratchetVelocity != 0.0f || n.condition != 0 || n.cycle != 0 || n.cycleMask != 0;
            const auto repeated = n.repeat != 0 || extended;
            const auto curved = n.curves.has();
            const auto chanced = n.hasChance() || (exactNumbers && n.chanceOne) || curved || repeated;
            const auto extra = n.release != 0.5f || n.modX != 0.5f || n.modY != 0.5f || n.colour != 0 || n.group != 0 || chanced;
            if (n.pan != 0.0f || n.finePitch != 0.0f || n.muted || n.slide || n.porta || extra)
            {
                note.add (projectNumber (n.pan, 1000.0f));
                note.add (projectNumber (n.finePitch, 10.0f));
                note.add (n.muted);
                note.add (n.slide);
                if (n.porta || extra)
                    note.add (n.porta);
                if (extra)
                    for (auto v : { n.release, n.modX, n.modY })
                        note.add (projectNumber (v, 1000.0f));
                if (n.colour != 0 || n.group != 0 || chanced)
                    note.add (n.colour);
                if (n.group != 0 || chanced)
                    note.add (n.group); // [.., colour, group]
                if (chanced)
                {
                    note.add (projectNumber (n.chance, 10000.0f));
                    note.add (projectNumber (n.velocityRange, 10000.0f));
                    note.add (n.chanceGroup);
                    note.add (n.chanceOne);
                }
                if (curved)
                {
                    juce::Array<juce::var> lanes;
                    for (int lane = 0; lane < noteCurveLaneCount; ++lane)
                    {
                        juce::Array<juce::var> points;
                        for (const auto& q : n.curves->lane ((NoteCurveLane) lane))
                        {
                            points.add (projectNumber (q.tick, 100.0f));
                            points.add (projectNumber (q.value, lane == (int) NoteCurveLane::pitch ? 100.0f : 10000.0f));
                        }
                        lanes.add (points);
                    }
                    note.add (lanes);
                }
                else if (repeated)
                    note.add (juce::var());
                if (repeated)
                    note.add (n.repeat);
                if (extended)
                {
                    note.add (n.ratchets);
                    note.add (projectNumber (n.ratchetVelocity, 1000.0f));
                    note.add ((int) n.condition);
                    note.add ((int) n.cycle);
                    note.add ((int) n.cycleMask);
                }
            }

            if (n.held) // (round 190oz: FL's held step notes, by their place in "notes")
                held.add (notes.size());
            notes.add (note);
        }

        o->setProperty ("notes", notes);
        if (! held.isEmpty())
            o->setProperty ("heldNotes", held);

        // round 190ow (DE-123): FL's steps / notes of the automation clip rows, [start, length, automation, key, velocity
        // (, muted)]; absent = none, as older files (an older LYNX does not read the key)
        if (! p.autoNotes.empty())
        {
            juce::Array<juce::var> autoNotes;
            for (const auto& n : p.autoNotes)
            {
                juce::Array<juce::var> note { (juce::int64) n.start, (juce::int64) n.length, n.channel, n.key, projectNumber (n.velocity, 1000.0f) };
                if (n.muted)
                    note.add (true);
                autoNotes.add (note);
            }
            o->setProperty ("autoNotes", autoNotes);
        }

        // event editor lanes: [kind, index, slot, param] + [[tick, value], ...]
        juce::Array<juce::var> lanes;
        for (const auto& lane : p.events)
        {
            if (lane.events.empty() || lane.target.kind == AutomationTargetKind::none)
                continue;

            auto l = std::make_unique<juce::DynamicObject>();
            l->setProperty ("target", juce::Array<juce::var> { targetKindName (lane.target.kind), lane.target.index, lane.target.slot, lane.target.param });
            juce::Array<juce::var> events;
            for (const auto& e : lane.events)
                events.add (juce::Array<juce::var> { (juce::int64) e.tick, projectNumber (e.value, 10000.0f) });
            l->setProperty ("events", events);
            lanes.add (juce::var (l.release()));
        }
        if (! lanes.isEmpty())
            o->setProperty ("events", lanes);

        patterns.add (juce::var (o.release()));
    }

    root->setProperty ("patterns", patterns);

    juce::Array<juce::var> automations;

    for (const auto& a : song.automations)
    {
        auto o = std::make_unique<juce::DynamicObject>();
        o->setProperty ("name", str (a.name));
        if (a.uid != 0)
            o->setProperty ("uid", uidVar (a.uid));
        o->setProperty ("target", juce::Array<juce::var> { targetKindName (a.target.kind), a.target.index, a.target.slot, a.target.param });
        juce::Array<juce::var> points;

        // [tick, value, tension] is a straight segment or an older project's bend (LYNX's own law); a fourth element is
        // FL's curve mode of the segment (round 190bw), with the tension then kept whole for the .flp round trip
        for (const auto& pt : a.points)
        {
            juce::Array<juce::var> p { (juce::int64) pt.tick, projectNumber (pt.value, 10000.0f) };
            if (pt.mode == AutomationPoint::legacyCurve || (pt.mode == 0 && pt.tension == 0.0f))
                p.add (projectNumber (pt.tension, 1000.0f));
            else
            {
                p.add ((double) pt.tension);
                p.add ((int) pt.mode);
            }
            points.add (p);
        }

        o->setProperty ("points", points);
        if (! a.links.empty()) // round 190gw: FL's target links, each with its mapping formula
        {
            juce::Array<juce::var> links;
            for (const auto& l : a.links)
            {
                juce::Array<juce::var> link { targetKindName (l.target.kind), l.target.index, l.target.slot, l.target.param, str (l.formula) };
                if (! l.scale.empty()) // round 190ov: the control's own scale (FL imports), a sixth element only when there is one
                {
                    juce::Array<juce::var> scale;
                    for (auto v : l.scale)
                        scale.add ((double) v);
                    link.add (scale);
                }
                links.add (link);
            }
            o->setProperty ("links", links);
        }
        if (a.tempoMarkers) // round 190hq: the Playlist ruler's tempo markers (core/TempoMarkers.h)
            o->setProperty ("tempoMarkers", true);
        if (a.isLive())
        {
            o->setProperty ("source", juce::Array<juce::var> { a.source.track, a.source.slot, a.source.output, a.source.channel });
            juce::Array<juce::var> curve;
            for (auto v : a.curve)
                curve.add (projectNumber (v, 10000.0f));
            o->setProperty ("curve", curve);
            if (a.recordLive) // "Record automation" (round 190cs)
                o->setProperty ("recordLive", true);
        }
        if (a.colour != 0) // round 190ig: the clip's colour (FL: its channel's); absent = none, as older files
            o->setProperty ("colour", (juce::int64) a.colour);
        if (a.rackSlot >= 0) // round 190oo (PAT-7): its row in the Channel rack; absent = after the channels, as older files
            o->setProperty ("rackSlot", a.rackSlot);
        if (a.rangeMin != 0.0f || a.rangeMax != 1.0f || a.pointsMin != 0.0f || a.pointsMax != 1.0f) // round 190ow: FL's MIN / MAX
            o->setProperty ("range", juce::Array<juce::var> { projectNumber (a.rangeMin, 1.0e6f), projectNumber (a.rangeMax, 1.0e6f),
                                                              projectNumber (a.pointsMin, 1.0e6f), projectNumber (a.pointsMax, 1.0e6f) });
        if (a.muted) // round 190ow: the rack row's mute light
            o->setProperty ("muted", true);
        if (const auto& l = a.lfo; ! l.isDefault()) // round 177b: FL's clip LFO
        {
            juce::Array<juce::var> amp;
            for (const auto& pt : l.amp)
            {
                juce::Array<juce::var> p { (juce::int64) pt.tick, (double) pt.value, (double) pt.tension };
                if (pt.mode != AutomationPoint::legacyCurve && ! (pt.mode == 0 && pt.tension == 0.0f))
                    p.add ((int) pt.mode);
                amp.add (p);
            }
            o->setProperty ("lfo", juce::Array<juce::var> { l.on, l.level, l.add, l.flags, l.speed, l.tension, l.skew, l.pulseWidth,
                                                            (juce::int64) l.phase, (double) l.range, amp });
            if (l.fl.present)
            {
                juce::Array<juce::var> fl { l.fl.mainFlags, l.fl.mainEnabled };
                for (const auto v : l.fl.mainLoop)
                    fl.add (v);
                for (const auto v : l.fl.adsr)
                    fl.add (v);
                for (const auto v : l.fl.lfoLoop)
                    fl.add (v);
                // the FL records of the LFO's points, while they still match `amp`
                fl.add (l.amp == l.fl.rawAmp ? juce::Base64::toBase64 (l.fl.rawPoints.data(), l.fl.rawPoints.size()) : juce::String());
                o->setProperty ("lfoFl", fl);
            }
        }
        automations.add (juce::var (o.release()));
    }

    if (! automations.isEmpty())
        root->setProperty ("automations", automations);

    // round 177b: LYNX's modulators. Round 190ox (stage 2): the LFOs stay in "modulators" as before; the other kinds go
    // in "modulators190ox", which older releases do not read (they would play them as LFOs), each with "at", its place
    // in the list (then the LFOs carry theirs too). A hosted plugin route adds its base as a sixth value.
    if (! song.modulators.empty())
    {
        juce::Array<juce::var> mods, more;
        const auto mixed = std::any_of (song.modulators.begin(), song.modulators.end(), [] (const Modulator& m) { return m.kind != ModKind::lfo; });
        const auto targetArray = [] (const AutomationTarget& t) { return juce::Array<juce::var> { targetKindName (t.kind), t.index, t.slot, t.param }; };
        for (int i = 0; i < (int) song.modulators.size(); ++i)
        {
            const auto& m = song.modulators[(std::size_t) i];
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("name", str (m.name));
            o->setProperty ("shape", (int) m.shape);
            o->setProperty ("sync", m.sync);
            o->setProperty ("beats", m.beats);
            o->setProperty ("hz", m.hz);
            o->setProperty ("phase", (double) m.phase);
            o->setProperty ("unipolar", m.unipolar);
            o->setProperty ("seed", (juce::int64) m.seed);
            juce::Array<juce::var> routes;
            for (const auto& r : m.routes)
            {
                juce::Array<juce::var> route { targetKindName (r.target.kind), r.target.index, r.target.slot, r.target.param, (double) r.depth };
                if (r.base >= 0.0f)
                    route.add ((double) r.base);
                routes.add (route);
            }
            o->setProperty ("routes", routes);
            if (mixed)
                o->setProperty ("at", i);
            if (m.host.kind != AutomationTargetKind::none)
                o->setProperty ("host", targetArray (m.host));
            if (m.kind == ModKind::lfo)
            {
                mods.add (juce::var (o.release()));
                continue;
            }
            o->setProperty ("kind", (int) m.kind);
            if (m.input.kind != AutomationTargetKind::none)
                o->setProperty ("input", targetArray (m.input));
            o->setProperty ("attack", (double) m.attack);
            o->setProperty ("decay", (double) m.decay);
            o->setProperty ("sustain", (double) m.sustain);
            o->setProperty ("release", (double) m.release);
            o->setProperty ("gain", (double) m.gain);
            juce::Array<juce::var> steps;
            for (const auto v : m.steps)
                steps.add ((double) v);
            o->setProperty ("steps", steps);
            o->setProperty ("glide", (double) m.glide);
            o->setProperty ("smooth", (double) m.smooth);
            o->setProperty ("macro", (double) m.macro);
            more.add (juce::var (o.release()));
        }
        if (! mods.isEmpty())
            root->setProperty ("modulators", mods);
        if (! more.isEmpty())
            root->setProperty ("modulators190ox", more);
    }
    if (song.soundfontModBaseReal) // round 190he: Soundfont knobs' modulation centres on the knob (absent = before 190he)
    {
        root->setProperty ("sfModBase190he", true);
    }

    if (! song.vcas.empty()) // VCA faders (round 177a)
    {
        juce::Array<juce::var> vcas;
        for (const auto& v : song.vcas)
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("name", str (v.name));
            if (v.colour != 0)
                o->setProperty ("colour", juce::String::toHexString ((juce::int64) (v.colour & 0xFFFFFF)).paddedLeft ('0', 6));
            o->setProperty ("level", (double) v.level);
            if (v.muted)
                o->setProperty ("muted", true);
            juce::Array<juce::var> members;
            for (const auto m : v.members)
                members.add (m);
            o->setProperty ("members", members);
            if (v.parent >= 0)
                o->setProperty ("parent", v.parent);
            vcas.add (juce::var (o.release()));
        }
        root->setProperty ("vcas", vcas);
    }

    if (! song.mixSnapshots.empty()) // round 190hp (core/MixSnapshots.h): the Mixer menu's Mix snapshots
    {
        // {"current", "previous", "list": [{"name", "inserts": [[track, volume, pan, stereo, muted, toMaster,
        // masterLevel, [[target, level, pre]...]]...]}]}, the numbers at the mixer's own precision
        juce::Array<juce::var> list;
        for (const auto& snap : song.mixSnapshots)
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("name", str (snap.name));
            juce::Array<juce::var> inserts;
            for (const auto& e : snap.inserts)
            {
                juce::Array<juce::var> sends;
                for (const auto& send : e.sends)
                    sends.add (juce::Array<juce::var> { send.target, projectNumber (send.level, 10000.0f), send.pre });
                inserts.add (juce::Array<juce::var> { e.track, e.volume, e.pan, projectNumber (e.stereo, 1000.0f), e.muted, e.toMaster,
                                                      projectNumber (e.masterLevel, 10000.0f), sends });
            }
            o->setProperty ("inserts", inserts);
            list.add (juce::var (o.release()));
        }
        auto snaps = std::make_unique<juce::DynamicObject>();
        snaps->setProperty ("current", song.mixSnapshotCurrent);
        snaps->setProperty ("previous", song.mixSnapshotPrevious);
        snaps->setProperty ("list", list);
        root->setProperty ("mixSnapshots", juce::var (snaps.release()));
    }

    if (! song.midiLinks.empty())
    {
        juce::Array<juce::var> links, settings, noteLinks;
        // a link's Remote control settings (round 190bt): "midiLinkSettings", beside the plain list (older versions read
        // "midiLinks" as before and skip it); only the links that have any
        const auto settingsOf = [] (const MidiLink& l, juce::DynamicObject& o) {
            if (l.port >= 0)
                o.setProperty ("port", l.port);
            if (! l.formula.empty())
                o.setProperty ("formula", str (l.formula));
            if (l.smooth)
                o.setProperty ("smooth", true);
            if (l.smoothing != 469)
                o.setProperty ("smoothing", l.smoothing);
            if (l.omni)
                o.setProperty ("omni", true);
            if (l.mode != 0) // FL's link Mode (round 190cs)
                o.setProperty ("mode", l.mode);
            if (l.encoding != 0) // round 190zb (LYNX extra): a 14-bit pair or an endless encoder
                o.setProperty ("encoding", l.encoding);
            if (l.min != 0.0f || l.max != 1.0f) // the mapping range (round 190ef, Live's Min / Max)
            {
                o.setProperty ("min", l.min);
                o.setProperty ("max", l.max);
            }
        };

        for (const auto& l : song.midiLinks)
        {
            if (isNoteLink (l.cc))
            {
                // round 190cs: links to keys go to their own list, which older versions skip (in "midiLinks" they would
                // read as controller links)
                auto o = std::make_unique<juce::DynamicObject>();
                o->setProperty ("note", l.cc - linkNoteBase);
                o->setProperty ("channel", l.channel);
                o->setProperty ("target", juce::Array<juce::var> { targetKindName (l.target.kind), l.target.index, l.target.slot, l.target.param });
                settingsOf (l, *o);
                noteLinks.add (juce::var (o.release()));
                continue;
            }
            if (l.hasSettings())
            {
                auto o = std::make_unique<juce::DynamicObject>();
                o->setProperty ("link", links.size());
                settingsOf (l, *o);
                settings.add (juce::var (o.release()));
            }
            links.add (juce::Array<juce::var> { l.cc, l.channel, targetKindName (l.target.kind), l.target.index, l.target.slot, l.target.param });
        }

        if (! links.isEmpty())
            root->setProperty ("midiLinks", links);
        if (! settings.isEmpty())
            root->setProperty ("midiLinkSettings", settings);
        if (! noteLinks.isEmpty())
            root->setProperty ("midiNoteLinks", noteLinks);
    }

    if (! song.remoteMappings.empty()) // round 190ef: key mappings, MIDI mappings of slots / scenes / transport
    {
        juce::Array<juce::var> list;
        for (const auto& m : song.remoteMappings)
        {
            auto o = std::make_unique<juce::DynamicObject>();
            if (m.source == RemoteMapping::Source::key)
                o->setProperty ("key", m.key);
            else
            {
                o->setProperty ("number", m.number);
                o->setProperty ("channel", m.channel);
                if (m.port >= 0)
                    o->setProperty ("port", m.port);
            }
            o->setProperty ("action", (int) m.action);
            if (m.action == RemoteAction::parameter || isRackCommand (m.action)) // (round 190yz: a rack command's rack)
                o->setProperty ("target", juce::Array<juce::var> { targetKindName (m.target.kind), m.target.index, m.target.slot, m.target.param });
            if (m.track >= 0)
                o->setProperty ("track", m.track);
            if (m.scene >= 0)
                o->setProperty ("scene", m.scene);
            if (m.min != 0.0f || m.max != 1.0f)
            {
                o->setProperty ("min", m.min);
                o->setProperty ("max", m.max);
            }
            list.add (juce::var (o.release()));
        }
        root->setProperty ("remoteMappings", list);
    }

    if (! song.initialValues.empty()) // FL's initialized controls (REA round 146)
    {
        juce::Array<juce::var> values;
        for (const auto& v : song.initialValues)
            values.add (juce::Array<juce::var> { targetKindName (v.target.kind), v.target.index, v.target.slot, v.target.param, v.value });
        root->setProperty ("initialValues", values);
    }

    // video tracks and the project's video settings (round 174d, core/VideoTrack.h)
    if (! song.videoTracks.empty() || ! (song.video == VideoSettings {}))
    {
        auto* v = new juce::DynamicObject();
        v->setProperty ("rate", str (vtime::rateId (song.video.rate)));
        v->setProperty ("startTimecode", song.video.startTimecode);
        v->setProperty ("rateFromVideo", song.video.rateFromVideo);
        v->setProperty ("timecodeRuler", song.video.showTimecodeRuler);
        v->setProperty ("burnIn", song.video.burnIn);
        juce::Array<juce::var> tracks;
        for (const auto& t : song.videoTracks)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("name", str (t.name));
            if (t.muted)
                o->setProperty ("muted", true);
            if (t.height > 0)
                o->setProperty ("height", t.height);
            if (t.colour != 0)
                o->setProperty ("colour", (int) (t.colour & 0xFFFFFF));
            juce::Array<juce::var> clips;
            for (const auto& c : t.clips)
            {
                auto* k = new juce::DynamicObject();
                k->setProperty ("path", str (c.path));
                k->setProperty ("start", c.start);
                k->setProperty ("offset", c.offset);
                k->setProperty ("length", c.length);
                k->setProperty ("duration", c.duration);
                k->setProperty ("uid", uidVar (c.uid));
                clips.add (juce::var (k));
            }
            o->setProperty ("clips", clips);
            tracks.add (juce::var (o));
        }
        v->setProperty ("tracks", tracks);
        root->setProperty ("video", juce::var (v));
    }

    // the ADR session (round 174d, core/Adr.h)
    if (! (song.adr == AdrSession {}))
    {
        const auto& a = song.adr;
        auto* o = new juce::DynamicObject();
        auto* st = new juce::DynamicObject();
        st->setProperty ("preRoll", a.settings.preRoll);
        st->setProperty ("postRoll", a.settings.postRoll);
        st->setProperty ("beeps", a.settings.beeps);
        st->setProperty ("beepFrequency", a.settings.beepFrequency);
        st->setProperty ("streamer", a.settings.streamer);
        st->setProperty ("streamerLength", a.settings.streamerLength);
        st->setProperty ("streamerColour", (int) (a.settings.streamerColour & 0xFFFFFF));
        st->setProperty ("punch", a.settings.punch);
        st->setProperty ("cycle", a.settings.cycle);
        st->setProperty ("guideInsert", a.settings.guideInsert);
        st->setProperty ("headphoneOutput", a.settings.headphoneOutput);
        st->setProperty ("recordInsert", a.settings.recordInsert);
        st->setProperty ("takeTrack", a.settings.takeTrack);
        o->setProperty ("settings", juce::var (st));
        o->setProperty ("current", a.current);
        juce::Array<juce::var> cues;
        for (const auto& c : a.cues)
        {
            auto* k = new juce::DynamicObject();
            k->setProperty ("id", str (c.id));
            k->setProperty ("in", c.in);
            k->setProperty ("out", c.out);
            k->setProperty ("character", str (c.character));
            k->setProperty ("line", str (c.line));
            k->setProperty ("notes", str (c.notes));
            k->setProperty ("status", str (adr::statusName (c.status)));
            k->setProperty ("selected", c.selected);
            juce::Array<juce::var> takes;
            for (const auto& t : c.takes)
            {
                auto* tk = new juce::DynamicObject();
                tk->setProperty ("number", t.number);
                tk->setProperty ("name", str (t.name));
                tk->setProperty ("clip", uidVar (t.clip));
                tk->setProperty ("rating", t.rating);
                tk->setProperty ("circled", t.circled);
                tk->setProperty ("note", str (t.note));
                tk->setProperty ("aligned", t.aligned);
                takes.add (juce::var (tk));
            }
            k->setProperty ("takes", takes);
            juce::Array<juce::var> comp;
            for (const auto& p : c.comp)
                comp.add (juce::Array<juce::var> { p.from, p.to, p.take });
            k->setProperty ("comp", comp);
            juce::Array<juce::var> compClips;
            for (const auto u : c.compClips)
                compClips.add (uidVar (u));
            k->setProperty ("compClips", compClips);
            cues.add (juce::var (k));
        }
        o->setProperty ("cues", cues);
        root->setProperty ("adr", juce::var (o));
    }

    // audio clip envelopes (round 190gi): only in a project whose clips use one (others are byte-identical)
    int envelopeCount = 0;
    const auto envelopeRemap = clipenv::usedOrder (song, &envelopeCount);
    const auto* envelopes = envelopeCount > 0 ? &envelopeRemap : nullptr;
    if (envelopes != nullptr)
        root->setProperty ("clipEnvelopes", clipEnvelopesToVar (song, envelopeRemap, envelopeCount));
    root->setProperty ("playlist", clipsToVar (song.playlist, envelopes));
    if (auto notes = clipNotesToVar (song, song.playlist); ! notes.isVoid()) // round 190tj (issue #358): the clips' notes
        root->setProperty ("playlistClipNotes", notes);
    if (! song.araDocuments.empty()) // round 190kx: the ARA plugins' documents (only in a project that uses one)
    {
        juce::Array<juce::var> docs;
        for (const auto& d : song.araDocuments)
            docs.add (juce::Array<juce::var> { str (d.pluginId), str (d.archive), str (d.archiveId) });
        root->setProperty ("araDocuments", docs);
    }
    root->setProperty ("clipFadesPerClip", true); // round 180d: a project without it has linear clip fades
    if (song.clipGrid) // the Clip-launch workflow's grid (round 181a): only in a project that has one
        root->setProperty ("clipGrid", clipGridToVar (*song.clipGrid, envelopes));
    if (song.grooves != GroovePool {}) // the groove pool (round 190bv)
        root->setProperty ("grooves", groovePoolToVar (song.grooves));
    if (song.patternBlocksOn)
        root->setProperty ("patternBlocks", true);
    if (! song.blocks.empty())
        root->setProperty ("blocks", blocksToVar (song.blocks));

    {
        juce::Array<juce::var> tracks;

        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& t = song.playlistTracks[i]; ! t.name.empty() || t.muted)
                tracks.add (juce::Array<juce::var> { (int) i, str (t.name), t.muted });

        if (! tracks.isEmpty())
            root->setProperty ("playlistTracks", tracks);

        // row heights in a separate list, so older versions still read the names and mutes
        juce::Array<juce::var> heights;

        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].height > 0)
                heights.add (juce::Array<juce::var> { (int) i, song.playlistTracks[i].height });

        if (! heights.isEmpty())
            root->setProperty ("playlistTrackHeights", heights);
        // round 190gw: the default row (FL's 48; projects saved before have none and keep 38)
        root->setProperty ("playlistRowHeight", song.playlistRowHeight);

        juce::Array<juce::var> colours; // [index, 0xRRGGBB]

        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].colour != 0)
                colours.add (juce::Array<juce::var> { (int) i, (int) (song.playlistTracks[i].colour & 0xFFFFFF) });

        if (! colours.isEmpty())
            root->setProperty ("playlistTrackColours", colours);

        // track groups: [index, grouped, collapsed] for the tracks that have either (older versions ignore it)
        juce::Array<juce::var> groups;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].grouped || song.playlistTracks[i].collapsed)
                groups.add (juce::Array<juce::var> { (int) i, song.playlistTracks[i].grouped ? 1 : 0, song.playlistTracks[i].collapsed ? 1 : 0 });

        if (! groups.isEmpty())
            root->setProperty ("playlistTrackGroups", groups);

        // round 190jf (B17): nested folders, [index, nest] for the grouped tracks deeper than one level. Kept apart from
        // the rows above so a LYNX before 0.1.30 still reads the groups (one level deep)
        juce::Array<juce::var> nests;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].grouped && song.playlistTracks[i].nest > 0)
                nests.add (juce::Array<juce::var> { (int) i, song.playlistTracks[i].nest });

        if (! nests.isEmpty())
            root->setProperty ("playlistTrackNest", nests);

        // comp tracks (round 177c): their indexes; a project without any has no such property
        juce::Array<juce::var> compTracks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].compTrack)
                compTracks.add ((int) i);

        if (! compTracks.isEmpty())
            root->setProperty ("playlistCompTracks", compTracks);

        // imported take lanes (round qafix190kq): their indexes; a project without any has no such property
        juce::Array<juce::var> takeLanes;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].takeLane)
                takeLanes.add ((int) i);

        if (! takeLanes.isEmpty())
            root->setProperty ("playlistTakeLanes", takeLanes);

        // FL's track locks (round 168f): [index, lock to content 0/1, locked height (px; <= 0 = not locked)]
        juce::Array<juce::var> locks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& t = song.playlistTracks[i]; t.lockedToContent || t.lockedHeight != -1)
                locks.add (juce::Array<juce::var> { (int) i, t.lockedToContent ? 1 : 0, t.lockedHeight });

        if (! locks.isEmpty())
            root->setProperty ("playlistTrackLocks", locks);

        // FL's solo lock on a Playlist track's mute switch (round 190ld): the locked tracks' indices
        juce::Array<juce::var> soloLocks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].soloLock)
                soloLocks.add ((int) i);
        if (! soloLocks.isEmpty())
            root->setProperty ("playlistTrackSoloLocks", soloLocks);

        // "Clips own their notes" (round 190ne, core/TrackClips.h): the indices of the tracks with the switch on
        juce::Array<juce::var> ownClips;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].ownClips)
                ownClips.add ((int) i);
        if (! ownClips.isEmpty())
            root->setProperty ("playlistOwnClips", ownClips);

        // automation lanes (round 177b): [track, folded 0/1, [automation, height], ...]
        juce::Array<juce::var> lanes;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& t = song.playlistTracks[i]; ! t.lanes.empty())
            {
                juce::Array<juce::var> row { (int) i, t.lanesFolded ? 1 : 0 };
                for (const auto& l : t.lanes)
                    row.add (juce::Array<juce::var> { l.automation, l.height });
                lanes.add (row);
            }
        if (! lanes.isEmpty())
            root->setProperty ("playlistTrackLanes", lanes);

        // track modes (round 146a): [index, "audio" | "instrument", mixer track, channel]
        juce::Array<juce::var> modes;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& t = song.playlistTracks[i]; t.mode != PlaylistTrackMode::unassigned)
                modes.add (juce::Array<juce::var> { (int) i, t.mode == PlaylistTrackMode::audio ? "audio" : "instrument", t.mixerTrack, t.channel });

        if (! modes.isEmpty())
            root->setProperty ("playlistTrackModes", modes);

        // Performance settings (round 165m): [index, press, motion, trigger sync, queue, tolerant, position sync] (FL's
        // numbers) for the tracks off FL's defaults
        juce::Array<juce::var> performance;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& p = song.playlistTracks[i].performance; ! p.isDefault())
                performance.add (juce::Array<juce::var> { (int) i, (int) p.press, (int) p.motion, (int) p.triggerSync, p.queue ? 1 : 0,
                                                          p.tolerant ? 1 : 0, (int) p.positionSync });
        if (! performance.isEmpty())
            root->setProperty ("playlistTrackPerformance", performance);

        // FL's playlist track icons (round 168j): [index, FL icon index]
        juce::Array<juce::var> icons;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].icon != 0)
                icons.add (juce::Array<juce::var> { (int) i, song.playlistTracks[i].icon });
        if (! icons.isEmpty())
            root->setProperty ("playlistTrackIcons", icons);

        // folded tracks (round 190cg): the indices
        juce::Array<juce::var> foldedTracks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].folded)
                foldedTracks.add ((int) i);
        if (! foldedTracks.isEmpty())
            root->setProperty ("playlistTracksFolded", foldedTracks);

        // hidden tracks (round 190op, P4): the indices; a project without any has no such property
        juce::Array<juce::var> hiddenTracks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].hidden)
                hiddenTracks.add ((int) i);
        if (! hiddenTracks.isEmpty())
            root->setProperty ("playlistTracksHidden", hiddenTracks);

        // pinned tracks (round 190so, issue #293; core/PinnedTracks.h): the indices; a project without any has no such property
        juce::Array<juce::var> pinnedTracks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].pinned)
                pinnedTracks.add ((int) i);
        if (! pinnedTracks.isEmpty())
            root->setProperty ("playlistTracksPinned", pinnedTracks);

        // Live's linked tracks (round 190zp-B, audit 611380; core/LinkTracks.h): [[track, link group]...]; a project without
        // any link has no such property (byte-identical to before)
        juce::Array<juce::var> trackLinks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].linkGroup > 0)
                trackLinks.add (juce::Array<juce::var> { (int) i, song.playlistTracks[i].linkGroup });
        if (! trackLinks.isEmpty())
            root->setProperty ("playlistTrackLinks", trackLinks);

        // visual spacers (issue #503, round 190yr; core/TrackSpacers.h): the tracks with a band under them; a project without
        // any has no such property
        juce::Array<juce::var> spacerTracks;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (song.playlistTracks[i].spacerBelow)
                spacerTracks.add ((int) i);
        if (! spacerTracks.isEmpty())
            root->setProperty ("playlistTrackSpacers", spacerTracks);

        // track notes (round 190tj, issue #358; the Notes window): [[track, text]...]; a project without any has no such property
        juce::Array<juce::var> trackNotes;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (! song.playlistTracks[i].notes.empty())
                trackNotes.add (juce::Array<juce::var> { (int) i, str (song.playlistTracks[i].notes) });
        if (! trackNotes.isEmpty())
            root->setProperty ("playlistTrackNotes", trackNotes);

        // track versions (round 190pe, P20; core/TrackVersions.h): per track with versions {track, active, arrangement,
        // versions: [{name, clips, lanes [[automation, height]...], chain [effects]}]}; the active one holds only its name
        // (its content is the track's). A project without any has no such property; older LYNX skips it (the track then
        // keeps its active version)
        juce::Array<juce::var> versionRows;
        for (std::size_t i = 0; i < song.playlistTracks.size(); ++i)
            if (const auto& t = song.playlistTracks[i]; ! t.versions.empty())
            {
                auto row = std::make_unique<juce::DynamicObject>();
                row->setProperty ("track", (int) i);
                row->setProperty ("active", t.activeVersion);
                row->setProperty ("arrangement", t.versionArrangement);
                juce::Array<juce::var> list;
                for (std::size_t v = 0; v < t.versions.size(); ++v)
                {
                    const auto& version = t.versions[v];
                    auto o = std::make_unique<juce::DynamicObject>();
                    o->setProperty ("name", str (version.name));
                    if ((int) v != t.activeVersion)
                    {
                        o->setProperty ("clips", clipsToVar (version.clips, envelopes));
                        if (auto notes = clipNotesToVar (song, version.clips); ! notes.isVoid()) // (round 190tj)
                            o->setProperty ("playlistClipNotes", notes);
                        if (! version.lanes.empty())
                        {
                            juce::Array<juce::var> lanes;
                            for (const auto& l : version.lanes)
                                lanes.add (juce::Array<juce::var> { l.automation, l.height });
                            o->setProperty ("lanes", lanes);
                        }
                        if (version.hasChain)
                        {
                            juce::Array<juce::var> chain;
                            for (const auto& slot : version.chain)
                                chain.add (effectToVar (slot));
                            o->setProperty ("chain", chain);
                        }
                    }
                    list.add (juce::var (o.release()));
                }
                row->setProperty ("versions", list);
                versionRows.add (juce::var (row.release()));
            }
        if (! versionRows.isEmpty())
            root->setProperty ("playlistTrackVersions", versionRows);
    }

    const auto anyMarkers = std::any_of (song.arrangements.begin(), song.arrangements.end(),
                                         [] (const Arrangement& a) { return ! a.markers.empty() || ! a.blocks.empty() || ! a.sections.empty() || ! a.chords.empty(); });

    if (song.arrangements.size() > 1 || anyMarkers)
    {
        juce::Array<juce::var> arrangements;

        for (std::size_t i = 0; i < song.arrangements.size(); ++i)
        {
            const auto& a = song.arrangements[i];
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("name", str (a.name));

            if ((int) i != song.currentArrangement) // the current one is in "playlist"
            {
                o->setProperty ("clips", clipsToVar (a.clips, envelopes));
                if (auto notes = clipNotesToVar (song, a.clips); ! notes.isVoid()) // (round 190tj)
                    o->setProperty ("playlistClipNotes", notes);
                if (! a.blocks.empty())
                    o->setProperty ("blocks", blocksToVar (a.blocks));

                if (a.loopEnd > a.loopStart)
                    o->setProperty ("loop", juce::Array<juce::var> { (juce::int64) a.loopStart, (juce::int64) a.loopEnd });
            }

            // markers: [tick, name, numerator, denominator] (numerator 0 = plain marker)
            if (! a.markers.empty())
            {
                juce::Array<juce::var> markers;
                for (const auto& m : a.markers)
                {
                    juce::Array<juce::var> one { (juce::int64) m.tick, str (m.name), m.numerator, m.denominator };
                    if (m.action != 0) // FL's marker action (Start / Stop recording...)
                        one.add (m.action);
                    markers.add (one);
                }
                o->setProperty ("markers", markers);
                // round 190tj (issue #358): the markers' notes apart, [[marker, text]...] (an older LYNX reads the markers
                // as before: it takes only markers of 4 or 5 values)
                juce::Array<juce::var> notes;
                for (std::size_t m = 0; m < a.markers.size(); ++m)
                    if (! a.markers[m].notes.empty())
                        notes.add (juce::Array<juce::var> { (int) m, str (a.markers[m].notes) });
                if (! notes.isEmpty())
                    o->setProperty ("markerNotes", notes);
                // round 190ti: the Playlist's key markers keep their keys as the patterns' do (round 190nu's "markerKeys")
                juce::Array<juce::var> keys;
                for (int i = 0; i < (int) a.markers.size(); ++i)
                    if (const auto& m = a.markers[(std::size_t) i]; m.action == Marker::keyScale)
                        keys.add (juce::Array<juce::var> { i, m.keyRoot, m.keyFlScale });
                if (! keys.isEmpty())
                    o->setProperty ("markerKeys", keys);
                // round 193c (#404): the marker sections whose tick is off in the Export window's list, by place (-1: before
                // the first marker)
                juce::Array<juce::var> off;
                if (a.startNotExported)
                    off.add (-1);
                for (int i = 0; i < (int) a.markers.size(); ++i)
                    if (a.markers[(std::size_t) i].notExported)
                        off.add (i);
                if (! off.isEmpty())
                    o->setProperty ("markersNotExported", off);
            }

            // round 190ol: the Sections lane, [start, length, name, colour, uid] (colour 0 = automatic); older LYNX skips it
            if (! a.sections.empty())
            {
                juce::Array<juce::var> list;
                for (const auto& sec : a.sections)
                    list.add (juce::Array<juce::var> { (juce::int64) sec.start, (juce::int64) sec.length, str (sec.name), (juce::int64) sec.colour,
                                                       (juce::int64) sec.uid });
                o->setProperty ("sections", list);
                juce::Array<juce::var> off; // (round 193c, #404: as the markers')
                for (int i = 0; i < (int) a.sections.size(); ++i)
                    if (a.sections[(std::size_t) i].notExported)
                        off.add (i);
                if (! off.isEmpty())
                    o->setProperty ("sectionsNotExported", off);
            }

            // round 190pf: the Chord lane, [start, length, root, quality, [extensions], bass, uid] (bass -1 = the root);
            // older LYNX skips it
            if (! a.chords.empty())
            {
                juce::Array<juce::var> list;
                for (const auto& c : a.chords)
                {
                    juce::Array<juce::var> ext;
                    for (const auto e : c.extensions)
                        ext.add (e);
                    list.add (juce::Array<juce::var> { (juce::int64) c.start, (juce::int64) c.length, c.root, c.quality, ext, c.bass, (juce::int64) c.uid });
                }
                o->setProperty ("chords", list);
            }

            arrangements.add (juce::var (o.release()));
        }

        root->setProperty ("arrangements", arrangements);
        root->setProperty ("currentArrangement", song.currentArrangement);
    }

    juce::Array<juce::var> mixer;

    for (const auto& t : song.mixer)
        mixer.add (mixerTrackToVar (t));

    root->setProperty ("mixer", mixer);
    if (! exactNumbers)
        storeSendSpans (song, *root); // round 167a: "Send to" over 0..127 when it fits (older LYNX versions)
    root->setProperty ("mode", song.mode == PlayMode::song ? "song" : "pattern");

    if (song.hasLoop())
        root->setProperty ("loop", juce::Array<juce::var> { (juce::int64) song.loopStart, (juce::int64) song.loopEnd });
    if (song.loopOff) // round 190cg: the loop switch (only when off: older versions loop the range, as before)
        root->setProperty ("loopOff", true);
    // round 190pa (P14): the range on chosen tracks, {from, to, tracks[, lane]}; none written without one
    {
        const auto rangeVar = [] (const TrackRange& r) {
            auto* range = new juce::DynamicObject();
            range->setProperty ("from", (juce::int64) r.from);
            range->setProperty ("to", (juce::int64) r.to);
            juce::Array<juce::var> tracks;
            for (const auto t : r.tracks)
                tracks.add (t);
            range->setProperty ("tracks", tracks);
            if (r.laneAutomation >= 0)
                range->setProperty ("lane", r.laneAutomation);
            return juce::var (range);
        };
        if (! song.trackRange.empty())
            root->setProperty ("trackRange", rangeVar (song.trackRange));
        // round 190y2 (issue #426): the other ranges of the set, the same form; none written without them
        juce::Array<juce::var> more;
        for (const auto& r : song.moreRanges)
            if (! r.empty())
                more.add (rangeVar (r));
        if (! more.isEmpty() && ! song.trackRange.empty())
            root->setProperty ("moreRanges", more);
    }
    // round 190pa (P21): the automation write mode, only when not Read (FL's Record automation)
    if (song.automationWriteMode != 0)
        root->setProperty ("automationWriteMode", juce::String (automodes::idOf (automodes::fromInt (song.automationWriteMode))));
    if (song.tempoViewHigh > song.tempoViewLow) // round 190cg: the tempo lane's shown range (BPM)
        root->setProperty ("tempoView", juce::Array<juce::var> { song.tempoViewLow, song.tempoViewHigh });

    // Online Sessions (round 168a): the lineage, the uid counter, the arrangements' uids (the arrangements list itself
    // is only written when there is more than one) and who works on the project
    if (! song.projectId.empty())
        root->setProperty ("projectId", str (song.projectId));
    if (song.nextUid != 0)
        root->setProperty ("nextUid", uidVar (song.nextUid));
    {
        juce::Array<juce::var> ids;
        for (const auto& a : song.arrangements)
            ids.add (uidVar (a.uid));
        if (std::any_of (song.arrangements.begin(), song.arrangements.end(), [] (const Arrangement& a) { return a.uid != 0; }))
            root->setProperty ("arrangementUids", ids);
    }
    if (! song.session.empty())
    {
        auto block = std::make_unique<juce::DynamicObject>();
        block->setProperty ("me", (int) song.session.me);
        juce::Array<juce::var> people;
        for (const auto& p : song.session.participants)
        {
            auto o = std::make_unique<juce::DynamicObject>();
            o->setProperty ("tag", (int) p.tag);
            o->setProperty ("name", str (p.name));
            o->setProperty ("colour", juce::String::toHexString ((juce::int64) (p.colour & 0xFFFFFF)).paddedLeft ('0', 6));
            if (p.insertCount > 0)
                o->setProperty ("inserts", juce::Array<juce::var> { p.insertFirst, p.insertCount });
            if (p.rowCount > 0)
                o->setProperty ("rows", juce::Array<juce::var> { p.rowFirst, p.rowCount });
            if (p.keepFull)
                o->setProperty ("keepFull", true);
            people.add (juce::var (o.release()));
        }
        block->setProperty ("participants", people);
        root->setProperty ("session", juce::var (block.release()));
    }
    return juce::JSON::toString (juce::var (root.release()), false, exactNumbers ? 17 : 15);
}

juce::String toJsonExact (const Song& song)
{
    const juce::ScopedValueSetter<bool> precision (exactNumbers, true);
    return toJson (song);
}

namespace
{
std::optional<Song> fromJsonImpl (const juce::String& json, juce::String& error, juce::String* savedBy, WindowLayout* layout);
}

std::optional<Song> fromJson (const juce::String& json, juce::String& error, juce::String* savedBy)
{
    return fromJsonImpl (json, error, savedBy, nullptr);
}

namespace
{
std::optional<Song> fromJsonImpl (const juce::String& json, juce::String& error, juce::String* savedBy, WindowLayout* layout)
{
    juce::var root;
    const auto parsed = lynx::safejson::parse (json, root);

    if (parsed.failed())
    {
        error = utf8 ("invalid JSON: ") + parsed.getErrorMessage();
        return std::nullopt;
    }
    if (layout != nullptr) // round 190mr (DF-141)
        *layout = windowLayoutOf (root);

    // "daw-project" = projects saved before the project was named LYNX
    if (root["format"].toString() != "lynx-project" && root["format"].toString() != "daw-project")
    {
        error = utf8 ("not a project from this DAW");
        return std::nullopt;
    }

    if ((int) root["version"] > currentVersion)
    {
        error = utf8 ("project saved by a newer version of LYNX SHARE");
        return std::nullopt;
    }
    if (savedBy != nullptr)
        *savedBy = root["savedBy"].toString();

    Song song;
    song.bpm = juce::jlimit (10.0, 999.0, (double) root.getProperty ("bpm", 130.0));
    song.beatsPerBar = juce::jlimit (1, 32, (int) root.getProperty ("beatsPerBar", 4));
    song.beatUnit = meterUnit ((int) root.getProperty ("beatUnit", 4));
    song.flAutomationPpq = juce::jlimit (0, 960, (int) root.getProperty ("flAutomationPpq", 0)); // (round 190tk)
    song.swing = juce::jlimit (0.0f, 1.0f, (float) (double) root.getProperty ("swing", 0.0));
    song.swingEighths = (bool) root.getProperty ("swingEighths", false); // (issue #479)
    song.chanceSeed = (std::uint32_t) (juce::int64) root.getProperty ("chanceSeed", 0);
    if (auto* groups = root["channelGroups"].getArray())
        for (const auto& name : *groups)
            song.channelGroups.push_back (name.toString().toStdString());
    song.masterPitch = juce::jlimit (-1200.0f, 1200.0f, (float) (double) root.getProperty ("masterPitch", 0.0));
    song.mainVolume = juce::jlimit (0.0f, 1.0f, (float) (double) root.getProperty ("mainVolume", (double) unityFader));
    {
        const auto t = juce::StringArray::fromTokens (root.getProperty ("masterLook", "").toString(), " ", "");
        song.masterLook = {};
        if (t.size() == 6)
        {
            auto& l = song.masterLook;
            l.id = juce::jlimit (0, 255, t[0].getIntValue());
            l.intensity = juce::jlimit (0.0f, 1.0f, t[1].getFloatValue());
            for (int i = 0; i < 3; ++i)
                l.tone[(std::size_t) i] = juce::jlimit (-6.0f, 6.0f, t[2 + i].getFloatValue());
            l.inputDb = juce::jlimit (-18.0f, 18.0f, t[5].getFloatValue());
        }
    }
    song.substitutesBypassed = (bool) root.getProperty ("substitutesBypassed", false);
    song.crossfader = juce::jlimit (-1.0f, 1.0f, (float) (double) root.getProperty ("crossfader", 0.0)); // (round 190kc)
    song.crossfadeCurve = juce::jlimit (0, 6, (int) root.getProperty ("crossfadeCurve", 2));
    song.cleanMixer = (bool) root.getProperty ("cleanMixer", false);
    song.performanceMode = (bool) root.getProperty ("performanceMode", false);
    song.autoCrossfades = (bool) root.getProperty ("autoCrossfades", false);
    song.linkTracksToMixer = (bool) root.getProperty ("linkTracksToMixer", false); // (round 190gz; older projects: off)
    if (const auto* t = root["tracker"].getDynamicObject()) // (round 190nw; older projects: the defaults)
    {
        song.tracker.rowsPerBeat = juce::jlimit (TrackerSettings::minRowsPerBeat, TrackerSettings::maxRowsPerBeat, (int) t->getProperty ("rowsPerBeat"));
        song.tracker.showPan = (bool) t->getProperty ("pan");
        song.tracker.showDelay = t->hasProperty ("delay") ? (bool) t->getProperty ("delay") : true;
        song.tracker.showFx = t->hasProperty ("fx") ? (bool) t->getProperty ("fx") : true;
        if (const auto* groups = t->getProperty ("groups").getArray())
            for (const auto& g : *groups)
            {
                TrackerGroup group;
                group.name = g["name"].toString().toStdString();
                if (const auto* channels = g["channels"].getArray())
                    for (const auto& c : *channels)
                        if (const auto uid = uidFrom (c); uid != 0)
                            group.channels.push_back (uid);
                if (group.channels.size() >= 2)
                    song.tracker.groups.push_back (std::move (group));
            }
    }
    song.compCrossfadeMs = juce::jlimit (0.0f, 100.0f, (float) (double) root.getProperty ("compCrossfadeMs", (double) Song::defaultCompCrossfadeMs));
    song.playTruncatedNotes = (bool) root.getProperty ("playTruncatedNotes", false);
    song.muteRunsEffects = (bool) root.getProperty ("muteRunsEffects", false); // (round 190y; older projects: off)
    song.slideNoteProps = (bool) root.getProperty ("slideNoteProps", false);   // (issue #236; older projects: off)
    song.exportMarkers = (bool) root.getProperty ("exportMarkers", false); // (round 190pr; older projects: off)
    song.patternClipTakeover = (bool) root.getProperty ("patternClipTakeover", false); // (issue #158; older projects: off)
    song.mutedInsertsSkip = (bool) root.getProperty ("mutedInsertsSkip", false); // (LYNX option, round 190y)
    song.fastDeclick = (bool) root.getProperty ("fastDeclick", false);
    song.panTriangular = root.getProperty ("panLaw", "circular").toString() == "triangular";
    if (const auto law = root.getProperty ("panLawDb", "").toString(); law.isNotEmpty()) // (round 190zu-C)
        song.panLawDb = law == "-3" ? 1 : law == "-4.5" ? 2 : law == "-6" ? 3 : law == "0" ? 4 : 0;
    song.masterChannels = surround::layoutOf ((int) root.getProperty ("masterChannels", 2)); // (issue #289, round 190ya)
    song.masterFoldDown = (bool) root.getProperty ("masterFoldDown", false);
    song.flPluginLevels = root.getProperty ("pluginLevels", "lynx").toString() == "fl";
    song.flTrialSaved = (bool) root.getProperty ("flTrialSaved", false); // (round 190qt)
    song.autoPdc = (bool) root.getProperty ("autoPdc", true);
    song.compensateAutomations = (bool) root.getProperty ("compensateAutomations", true);
    song.compensateMixerLevels = root.hasProperty ("mixerLevelPdc190hq"); // (round 190hq; a project from before: off, as it played)
    song.timeSignatureMode = root.getProperty ("timeSettings", "division").toString() == "signature";
    if (const auto& sh = root["scaleHighlight"]; sh.isArray() && sh.size() >= 2)
        song.scaleHighlight = { juce::jlimit (-3, 255, (int) sh[0]), juce::jlimit (0, 11, (int) sh[1]) };
    song.dataFolder = root.getProperty ("dataFolder", {}).toString().toStdString();
    song.keyboardChords.clear();
    if (const auto* chords = root.getProperty ("keyboardChords", {}).getArray())
        for (const auto& c : *chords)
            if (c.isArray() && c.size() >= 3)
            {
                KeyboardChord k;
                k.root = juce::jlimit (0, 11, (int) c[0]);
                k.quality = juce::jlimit (0, 5, (int) c[1]);
                k.octave = juce::jlimit (0, 9, (int) c[2]);
                if (c.size() >= 4)
                    if (const auto* ext = c[3].getArray())
                        for (const auto& e : *ext)
                            k.extensions.push_back (juce::jlimit (1, 35, (int) e));
                if (song.keyboardChords.size() < 24)
                    song.keyboardChords.push_back (std::move (k));
            }
    // round 190fm: a project saved without it (every older one) gets the defaults
    song.midiGenerate = root.hasProperty ("midiGenerate") ? midigen::decode (root.getProperty ("midiGenerate", {}).toString().toStdString()) : midigen::Settings {};
    if (const auto info = root.getProperty ("info", {}); info.isObject())
    {
        auto get = [&info] (const char* key) { return info.getProperty (key, {}).toString().toStdString(); };
        song.info.title = get ("title");
        song.info.author = get ("author");
        song.info.genre = get ("genre");
        song.info.url = get ("url");
        song.info.comments = get ("comments");
        song.info.showOnOpen = (bool) info.getProperty ("showOnOpen", false);
        song.info.created = std::max (0.0, (double) info.getProperty ("created", 0.0));
        song.info.workSeconds = std::max (0.0, (double) info.getProperty ("workSeconds", 0.0));
    }
    song.currentPattern = (int) root.getProperty ("currentPattern", 0);

    if (auto* channels = root["channels"].getArray())
        for (const auto& c : *channels)
            song.channels.push_back (channelFromVar (c, song));
    // projects imported from FL before round 167j kept the triangular law only in their Sampler channels' snapshot
    if (! root.hasProperty ("panLaw"))
        for (const auto& c : song.channels)
            if (c.sampler.flChannel.size() == 90 && c.sampler.flChannel[89] == 2)
                song.panTriangular = true;

    if (auto* patterns = root["patterns"].getArray())
        for (const auto& p : *patterns)
        {
            Pattern pattern;
            pattern.name = p["name"].toString().toStdString();
            pattern.uid = uidFrom (p.getProperty ("uid", {}));
            // (round 190wx: a damaged length, negative or about 9e18, is no length; 1e12 ticks is about 30 years)
            pattern.lengthTicks = juce::jlimit<juce::int64> (0, 1000000000000LL, (juce::int64) p.getProperty ("length", 0));

            if (p.hasProperty ("colour"))
                pattern.colour = 0xFF000000u | (std::uint32_t) p["colour"].toString().getHexValue32();

            pattern.loopOn = (bool) p.getProperty ("loopOn", false);
            pattern.trackClip = (bool) p.getProperty ("trackClip", false); // (round 190ne)
            pattern.draftLength = pattern.lengthTicks > 0 && (bool) p.getProperty ("draftLength", false); // (round 190uf)
            pattern.loopStarterGenre = p.getProperty ("loopStarterGenre", "").toString().toStdString();
            pattern.loopMode = (RackLoopMode) juce::jlimit (1, 3, (int) p.getProperty ("loopMode", 1));
            if (auto* loops = p["channelLoops"].getArray())
                for (const auto& l : *loops)
                    if (l.isArray() && l.size() >= 2 && (int) l[0] >= 0)
                        pattern.channelLoops.push_back ({ (int) l[0], juce::jmax (-3, (int) l[1]) });

            if (auto* markers = p["markers"].getArray())
                for (const auto& m : *markers)
                    if (m.isArray() && (m.size() == 4 || m.size() == 5))
                        pattern.markers.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) m[0]), m[1].toString().toStdString(),
                                                     juce::jlimit (0, 32, (int) m[2]), juce::jlimit (1, 32, (int) m[3]),
                                                     m.size() == 5 ? juce::jlimit (0, 255, (int) m[4]) : 0 });
            if (auto* keys = p["markerKeys"].getArray()) // (round 190nu)
                for (const auto& k : *keys)
                    if (k.isArray() && k.size() >= 3 && (int) k[0] >= 0 && (int) k[0] < (int) pattern.markers.size())
                    {
                        auto& m = pattern.markers[(std::size_t) (int) k[0]];
                        if (m.action != Marker::keyScale)
                            continue;
                        m.keyRoot = juce::jlimit (0, 11, (int) k[1]);
                        const auto scale = (int) k[2];
                        m.keyFlScale = projectkey::validFlScale (scale) || scale == -1 ? scale : -2;
                    }
            std::stable_sort (pattern.markers.begin(), pattern.markers.end(), [] (const Marker& x, const Marker& y) { return x.tick < y.tick; });
            pattern.projectBars = metergrid::changes (pattern.markers) && ! (bool) p.getProperty ("ownBars", false); // (round 193d)

            std::vector<int> heldAt; // (round 190oz: FL's held step notes, by their place in "notes")
            if (const auto* h = p["heldNotes"].getArray())
                for (const auto& v : *h)
                    heldAt.push_back ((int) v);
            std::sort (heldAt.begin(), heldAt.end());
            int noteAt = -1;
            if (auto* notes = p["notes"].getArray())
                for (const auto& n : *notes)
                {
                    ++noteAt;
                    if (! n.isArray() || n.size() < 5)
                        continue;

                    Note note;
                    note.start = (juce::int64) n[0];
                    note.length = juce::jmax<juce::int64> (1, (juce::int64) n[1]);
                    note.channel = (int) n[2];
                    note.key = juce::jlimit (0, 127, (int) n[3]);
                    note.velocity = juce::jlimit (0.0f, 1.0f, (float) (double) n[4]);

                    if (n.size() >= 8)
                    {
                        note.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) n[5]);
                        note.finePitch = finepitch::clampCents ((float) (double) n[6]); // (±1200 since round 191z)
                        note.muted = (bool) n[7];
                        note.slide = n.size() >= 9 && (bool) n[8];
                        note.porta = n.size() >= 10 && (bool) n[9];

                        if (n.size() >= 13)
                        {
                            note.release = juce::jlimit (0.0f, 1.0f, (float) (double) n[10]);
                            note.modX = juce::jlimit (0.0f, 1.0f, (float) (double) n[11]);
                            note.modY = juce::jlimit (0.0f, 1.0f, (float) (double) n[12]);
                        }
                        if (n.size() >= 14)
                            note.colour = juce::jlimit (0, noteColourCount - 1, (int) n[13]);
                        if (n.size() >= 15)
                            note.group = juce::jmax (0, (int) n[14]);
                        if (n.size() >= 19)
                        {
                            note.chance = juce::jlimit (0.0f, 1.0f, (float) (double) n[15]);
                            note.velocityRange = juce::jlimit (-1.0f, 1.0f, (float) (double) n[16]);
                            note.chanceGroup = juce::jmax (0, (int) n[17]);
                            note.chanceOne = (bool) n[18];
                        }
                        if (n.size() >= 20) // (issue #108: the note's MPE curves)
                            if (const auto* lanes = n[19].getArray())
                            {
                                NoteCurves curves;
                                for (int lane = 0; lane < juce::jmin (noteCurveLaneCount, lanes->size()); ++lane)
                                    if (const auto* points = (*lanes)[lane].getArray())
                                        for (int i = 0; i + 1 < points->size() && (std::size_t) (i / 2) < notecurves::maxPoints; i += 2)
                                            curves.lanes[(std::size_t) lane].push_back ({ (float) (double) (*points)[i], (float) (double) (*points)[i + 1] });
                                note.curves = std::move (curves);
                            }
                        if (n.size() >= 21) // (issue #208: FL's note repeat)
                            note.repeat = juce::jlimit (0, noterepeat::rateCount, (int) n[20]);
                        if (n.size() >= 26) // (round 190pm: ratchets and the Condition)
                        {
                            note.ratchets = juce::jlimit (0, noterepeat::maxRatchets, (int) n[21]);
                            note.ratchetVelocity = juce::jlimit (-1.0f, 1.0f, (float) (double) n[22]);
                            note.condition = (std::uint8_t) juce::jlimit (0, (int) notecondition::count - 1, (int) n[23]);
                            note.cycle = (std::uint8_t) juce::jlimit (0, noteconditions::maxCycle, (int) n[24]);
                            note.cycleMask = (std::uint16_t) juce::jlimit (0, 65535, (int) n[25]);
                        }
                    }

                    note.held = std::binary_search (heldAt.begin(), heldAt.end(), noteAt);
                    if (note.channel >= 0 && note.channel < (int) song.channels.size())
                        pattern.notes.push_back (note);
                }

            if (auto* autoNotes = p["autoNotes"].getArray()) // (round 190ow; the automation index is checked once they are read)
                for (const auto& n : *autoNotes)
                    if (n.isArray() && n.size() >= 5 && (int) n[2] >= 0)
                    {
                        Note note;
                        note.start = juce::jmax<juce::int64> (0, (juce::int64) n[0]);
                        note.length = juce::jmax<juce::int64> (0, (juce::int64) n[1]); // (0: FL's step of no length)
                        note.channel = (int) n[2];
                        note.key = juce::jlimit (0, 127, (int) n[3]);
                        note.velocity = juce::jlimit (0.0f, 1.0f, (float) (double) n[4]);
                        note.muted = n.size() >= 6 && (bool) n[5];
                        pattern.autoNotes.push_back (note);
                    }

            pattern.sortNotes();

            if (auto* lanes = p["events"].getArray())
                for (const auto& l : *lanes)
                {
                    PatternEvents lane;
                    if (const auto& t = l["target"]; t.isArray() && t.size() == 4)
                        lane.target = { targetKindFromName (t[0].toString()), (int) t[1], (int) t[2], (int) t[3] };
                    if (auto* events = l["events"].getArray())
                        for (const auto& e : *events)
                            if (e.isArray() && e.size() >= 2)
                                lane.events.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) e[0]), juce::jlimit (0.0f, 1.0f, (float) (double) e[1]) });
                    std::stable_sort (lane.events.begin(), lane.events.end(), [] (const PatternEvent& a, const PatternEvent& b) { return a.tick < b.tick; });
                    if (lane.target.kind != AutomationTargetKind::none && ! lane.events.empty())
                        pattern.events.push_back (std::move (lane));
                }

            song.patterns.push_back (std::move (pattern));
        }

    if (song.patterns.empty())
        song.patterns.emplace_back().name = "Pattern 1";

    if (auto* automations = root["automations"].getArray())
        for (const auto& a : *automations)
        {
            Automation automation;
            automation.name = a["name"].toString().toStdString();
            automation.uid = uidFrom (a.getProperty ("uid", {}));

            if (const auto& t = a["target"]; t.isArray() && t.size() == 4)
                automation.target = { targetKindFromName (t[0].toString()), (int) t[1], (int) t[2], (int) t[3] };

            if (auto* points = a["points"].getArray())
                for (const auto& pt : *points)
                    if (pt.isArray() && pt.size() >= 2)
                        automation.points.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) pt[0]),
                                                       juce::jlimit (0.0f, 1.0f, (float) (double) pt[1]),
                                                       pt.size() >= 3 ? juce::jlimit (-1.0f, 1.0f, (float) (double) pt[2]) : 0.0f,
                                                       savedPointMode (pt) });

            if (const auto& source = a["source"]; source.isArray() && source.size() >= 3)
                automation.source = { (int) source[0], (int) source[1], (int) source[2], source.size() >= 4 ? (int) source[3] : -1 };
            automation.recordLive = (bool) a["recordLive"];
            automation.colour = (std::uint32_t) (juce::int64) a.getProperty ("colour", 0);
            automation.rackSlot = juce::jmax (-1, (int) a.getProperty ("rackSlot", -1)); // (round 190oo, PAT-7)
            if (const auto& r = a["range"]; r.isArray() && r.size() >= 4) // (round 190ow)
            {
                automation.rangeMin = juce::jlimit (0.0f, 1.0f, (float) (double) r[0]);
                automation.rangeMax = juce::jlimit (0.0f, 1.0f, (float) (double) r[1]);
                automation.pointsMin = juce::jlimit (0.0f, 1.0f, (float) (double) r[2]);
                automation.pointsMax = juce::jlimit (0.0f, 1.0f, (float) (double) r[3]);
            }
            automation.muted = (bool) a.getProperty ("muted", false); // (round 190ow)
            automation.tempoMarkers = (bool) a["tempoMarkers"] && automation.target.kind == AutomationTargetKind::tempo; // (round 190hq)
            if (auto* links = a["links"].getArray()) // round 190gw
                for (const auto& l : *links)
                    if (l.isArray() && l.size() >= 5)
                    {
                        Automation::Link link { { targetKindFromName (l[0].toString()), (int) l[1], (int) l[2], (int) l[3] }, l[4].toString().toStdString(), {} };
                        if (l.size() >= 6) // round 190ov: the control's own scale
                            if (auto* scale = l[5].getArray(); scale != nullptr && scale->size() >= 2)
                                for (const auto& v : *scale)
                                    link.scale.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) v));
                        automation.links.push_back (std::move (link));
                    }
            if (! automation.links.empty())
                automation.target = automation.links.front().target;
            if (auto* curve = a["curve"].getArray())
                for (const auto& v : *curve)
                    automation.curve.push_back (juce::jlimit (0.0f, 1.0f, (float) (double) v));

            std::stable_sort (automation.points.begin(), automation.points.end(),
                              [] (const AutomationPoint& x, const AutomationPoint& y) { return x.tick < y.tick; });
            if (const auto& l = a["lfo"]; l.isArray() && l.size() >= 11) // round 177b: FL's clip LFO
            {
                auto& lfo = automation.lfo;
                lfo.on = (bool) l[0];
                lfo.level = juce::jlimit (-128, 128, (int) l[1]);
                lfo.add = (bool) l[2];
                lfo.flags = (int) l[3];
                lfo.speed = juce::jlimit (512, 65536, (int) l[4]);
                lfo.tension = juce::jlimit (-128, 128, (int) l[5]);
                lfo.skew = juce::jlimit (-128, 128, (int) l[6]);
                lfo.pulseWidth = juce::jlimit (-112, 112, (int) l[7]);
                lfo.phase = (std::uint32_t) (juce::int64) l[8];
                lfo.range = juce::jlimit (0.0f, 1.0f, (float) (double) l[9]);
                lfo.amp.clear();
                if (auto* amp = l[10].getArray())
                    for (const auto& pt : *amp)
                        if (pt.isArray() && pt.size() >= 3)
                            lfo.amp.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) pt[0]), juce::jlimit (0.0f, 1.0f, (float) (double) pt[1]),
                                                 juce::jlimit (-1.0f, 1.0f, (float) (double) pt[2]), savedPointMode (pt) });
                if (lfo.amp.empty())
                    lfo.amp.push_back ({ 0, 1.0f, 0.0f });
                if (const auto& f = a["lfoFl"]; f.isArray() && f.size() >= 13)
                {
                    lfo.fl.present = true;
                    lfo.fl.mainFlags = (int) f[0];
                    lfo.fl.mainEnabled = (int) f[1];
                    for (int k = 0; k < 3; ++k)
                        lfo.fl.mainLoop[(std::size_t) k] = (int) f[2 + k];
                    for (int k = 0; k < 4; ++k)
                        lfo.fl.adsr[(std::size_t) k] = (int) f[5 + k];
                    for (int k = 0; k < 3; ++k)
                        lfo.fl.lfoLoop[(std::size_t) k] = (int) f[9 + k];
                    juce::MemoryOutputStream raw;
                    if (f[12].toString().isNotEmpty() && juce::Base64::convertFromBase64 (raw, f[12].toString()))
                    {
                        lfo.fl.rawPoints.assign ((const std::uint8_t*) raw.getData(), (const std::uint8_t*) raw.getData() + raw.getDataSize());
                        lfo.fl.rawAmp = lfo.amp;
                    }
                }
            }
            song.automations.push_back (std::move (automation));
        }

    for (auto& p : song.patterns) // round 190ow: an automation clip row's notes need their automation
        p.autoNotes.erase (std::remove_if (p.autoNotes.begin(), p.autoNotes.end(),
                                           [&song] (const Note& n) { return n.channel >= (int) song.automations.size(); }),
                           p.autoNotes.end());

    song.clipEnvelopes = clipEnvelopesFromVar (root["clipEnvelopes"]); // (round 190gi; before every clip list)
    song.araDocuments.clear(); // round 190kx
    if (const auto* docs = root["araDocuments"].getArray())
        for (const auto& d : *docs)
            if (d.isArray() && d.size() >= 2)
                song.araDocuments.push_back ({ d[0].toString().toStdString(), d[1].toString().toStdString(),
                                               d.size() >= 3 ? d[2].toString().toStdString() : std::string() });
    {
        std::vector<int> saved;
        auto clips = clipsFromVar (root["playlist"], song, &saved);
        clipNotesFromVar (root["playlistClipNotes"], song, clips, saved); // (round 190tj)
        song.playlist = std::move (clips);
    }
    // saved before FL's S curve for clip fades (round 180d): those clips keep the straight fades the mix was made with
    const bool oldClipFades = ! root.hasProperty ("clipFadesPerClip");
    const auto keepOldClipFades = [oldClipFades] (std::vector<Clip>& clips)
    {
        if (oldClipFades)
            for (auto& clip : clips)
                clip.linearFades = (std::uint8_t) ((clip.fadeIn > 0 ? 1 : 0) | (clip.fadeOut > 0 ? 2 : 0));
    };
    keepOldClipFades (song.playlist.edit());
    song.clipGrid = clipGridFromVar (root["clipGrid"], song);
    song.grooves = groovePoolFromVar (root["grooves"]);
    if (song.clipGrid) // (a clip never points at a groove the pool does not have)
        for (auto& slot : song.clipGrid->slots)
            if (slot.groove != 0 && groove::find (song.grooves, slot.groove) == nullptr)
                slot.groove = 0;
    song.forEachClipList ([&song] (std::vector<Clip>& clips) { // (round 190fm: the Playlist's clips; a grid clip's is its slot's)
        for (auto& c : clips)
            if (c.groove != 0 && (c.gridSlot >= 0 || c.kind != ClipKind::pattern || groove::find (song.grooves, c.groove) == nullptr))
                c.groove = 0;
    });
    song.patternBlocksOn = (bool) root.getProperty ("patternBlocks", false);
    song.blocks = blocksFromVar (root["blocks"], song);

    if (auto* vcas = root["vcas"].getArray())
        for (const auto& v : *vcas)
        {
            Vca vca;
            vca.name = v["name"].toString().toStdString();
            if (v.hasProperty ("colour"))
                vca.colour = 0xFF000000u | (std::uint32_t) v["colour"].toString().getHexValue32();
            vca.level = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("level", (double) unityFader));
            vca.muted = (bool) v.getProperty ("muted", false);
            if (auto* members = v["members"].getArray())
                for (const auto& m : *members)
                    if ((int) m > 0 && (int) m < maxMixerTracks)
                        vca.members.push_back ((int) m);
            std::sort (vca.members.begin(), vca.members.end());
            vca.members.erase (std::unique (vca.members.begin(), vca.members.end()), vca.members.end());
            vca.parent = (int) v.getProperty ("parent", -1);
            song.vcas.push_back (std::move (vca));
        }
    if (const auto& snaps = root["mixSnapshots"]; snaps.isObject()) // round 190hp
    {
        if (auto* list = snaps["list"].getArray())
            for (const auto& item : *list)
            {
                if ((int) song.mixSnapshots.size() >= maxMixSnapshots)
                    break;
                MixSnapshot snap;
                snap.name = item["name"].toString().toStdString();
                if (auto* inserts = item["inserts"].getArray())
                    for (const auto& v : *inserts)
                    {
                        const auto* a = v.getArray();
                        if (a == nullptr || a->size() < 8)
                            continue;
                        MixSnapshot::Insert e;
                        e.track = (int) (*a)[0];
                        if (e.track < 0 || e.track >= maxMixerTracks)
                            continue;
                        e.volume = juce::jlimit (0.0f, 1.0f, (float) (double) (*a)[1]);
                        e.pan = juce::jlimit (-1.0f, 1.0f, (float) (double) (*a)[2]);
                        e.stereo = juce::jlimit (-1.0f, 1.0f, (float) (double) (*a)[3]);
                        e.muted = (bool) (*a)[4];
                        e.toMaster = (bool) (*a)[5];
                        e.masterLevel = juce::jlimit (0.0f, maxFaderGain, (float) (double) (*a)[6]);
                        if (auto* sends = (*a)[7].getArray())
                            for (const auto& sv : *sends)
                                if (const auto* x = sv.getArray(); x != nullptr && x->size() >= 2 && (int) (*x)[0] > 0 && (int) (*x)[0] < maxMixerTracks)
                                {
                                    MixerSend send { (int) (*x)[0], juce::jlimit (0.0f, maxFaderGain, (float) (double) (*x)[1]) };
                                    send.pre = x->size() >= 3 && (bool) (*x)[2];
                                    e.sends.push_back (send);
                                }
                        snap.inserts.push_back (std::move (e));
                    }
                song.mixSnapshots.push_back (std::move (snap));
            }
        const auto n = (int) song.mixSnapshots.size();
        const auto index = [n] (const juce::var& v) { const auto i = (int) v; return i >= 0 && i < n ? i : -1; };
        song.mixSnapshotCurrent = index (snaps.getProperty ("current", -1));
        song.mixSnapshotPrevious = index (snaps.getProperty ("previous", -1));
    }
    for (auto& v : song.vcas)
        if (v.parent < -1 || v.parent >= (int) song.vcas.size() || &song.vcas[(std::size_t) std::max (0, v.parent)] == &v)
            v.parent = -1;

    if (auto* links = root["midiLinks"].getArray())
        for (const auto& l : *links)
            if (l.isArray() && l.size() == 6)
                song.midiLinks.push_back ({ juce::jlimit (0, 127, (int) l[0]), juce::jlimit (-1, 15, (int) l[1]),
                                            { targetKindFromName (l[2].toString()), (int) l[3], (int) l[4], (int) l[5] } });
            else
                song.midiLinks.push_back ({ -1, -1, {} }); // (keeps the places "midiLinkSettings" counts; dropped below)

    const auto readSettings = [] (const juce::var& o, MidiLink& l) {
        if (o.hasProperty ("port"))
            l.port = juce::jlimit (-1, 255, (int) o["port"]);
        l.formula = o["formula"].toString().toStdString();
        l.smooth = (bool) o["smooth"];
        if (o.hasProperty ("smoothing"))
            l.smoothing = juce::jlimit (-1024, 1024, (int) o["smoothing"]);
        l.omni = (bool) o["omni"];
        l.mode = juce::jlimit (0, 4, (int) o["mode"]); // (round 190cs)
        l.encoding = juce::jlimit (0, 4, (int) o["encoding"]); // (round 190zb: 14-bit / endless, core/MidiLearnDetect.h)
        if (o.hasProperty ("min") || o.hasProperty ("max")) // (round 190ef)
        {
            l.min = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("min", 0.0));
            l.max = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("max", 1.0));
        }
    };
    if (auto* settings = root["midiLinkSettings"].getArray()) // round 190bt
        for (const auto& o : *settings)
        {
            const auto i = o.isObject() && o.hasProperty ("link") ? (int) o["link"] : -1;
            if (i < 0 || i >= (int) song.midiLinks.size())
                continue;
            readSettings (o, song.midiLinks[(std::size_t) i]);
        }
    if (auto* notes = root["midiNoteLinks"].getArray()) // round 190cs: links to keys
        for (const auto& o : *notes)
        {
            const auto* target = o["target"].getArray();
            if (! o.isObject() || target == nullptr || target->size() != 4)
                continue;
            MidiLink l { linkNoteBase + juce::jlimit (0, 127, (int) o["note"]), juce::jlimit (-1, 15, (int) o["channel"]),
                         { targetKindFromName ((*target)[0].toString()), (int) (*target)[1], (int) (*target)[2], (int) (*target)[3] } };
            readSettings (o, l);
            song.midiLinks.push_back (std::move (l));
        }
    song.midiLinks.erase (std::remove_if (song.midiLinks.begin(), song.midiLinks.end(), [] (const MidiLink& l) { return l.cc < 0; }),
                          song.midiLinks.end());

    if (auto* mappings = root["remoteMappings"].getArray()) // round 190ef
        for (const auto& o : *mappings)
        {
            if (! o.isObject())
                continue;
            RemoteMapping m;
            const auto action = (int) o.getProperty ("action", -1);
            if (action < 0 || action > (int) RemoteAction::rackVariationNew) // (round 190kc: + the crossfader and relative strip; gap190og: + overdub, loop, punch; 190yz: + the rack variation commands)
                continue; // (an action a newer version added)
            m.action = (RemoteAction) action;
            if (o.hasProperty ("key"))
            {
                m.source = RemoteMapping::Source::key;
                m.key = (int) o["key"];
            }
            else
            {
                m.number = (int) o.getProperty ("number", -1);
                m.channel = juce::jlimit (-1, 15, (int) o.getProperty ("channel", -1));
                m.port = juce::jlimit (-1, 255, (int) o.getProperty ("port", -1));
                if (! (m.number >= 0 && m.number < 128) && ! isNoteLink (m.number))
                    continue;
            }
            if (const auto* target = o["target"].getArray(); target != nullptr && target->size() == 4)
                m.target = { targetKindFromName ((*target)[0].toString()), (int) (*target)[1], (int) (*target)[2], (int) (*target)[3] };
            m.track = (int) o.getProperty ("track", -1);
            m.scene = (int) o.getProperty ("scene", -1);
            m.min = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("min", 0.0));
            m.max = juce::jlimit (0.0f, 1.0f, (float) (double) o.getProperty ("max", 1.0));
            if ((m.source == RemoteMapping::Source::key && m.key == 0)
                || ((m.action == RemoteAction::parameter || isRackCommand (m.action)) && m.target.kind == AutomationTargetKind::none))
                continue;
            song.remoteMappings.push_back (m);
        }

    if (auto* values = root["initialValues"].getArray())
        for (const auto& v : *values)
            if (v.isArray() && v.size() == 5)
                song.setInitialValue ({ targetKindFromName (v[0].toString()), (int) v[1], (int) v[2], (int) v[3] }, (float) (double) v[4]);

    if (const auto& v = root["video"]; v.isObject())
    {
        if (const auto r = vtime::rateFromId (v["rate"].toString().toStdString()))
            song.video.rate = *r;
        song.video.startTimecode = juce::jlimit (0.0, 86400.0, (double) v.getProperty ("startTimecode", 0.0));
        song.video.rateFromVideo = (bool) v.getProperty ("rateFromVideo", true);
        song.video.showTimecodeRuler = (bool) v.getProperty ("timecodeRuler", true);
        song.video.burnIn = (bool) v.getProperty ("burnIn", false);
        if (auto* tracks = v["tracks"].getArray())
            for (const auto& t : *tracks)
            {
                if (! t.isObject() || song.videoTracks.size() >= 64)
                    continue;
                VideoTrack track;
                track.name = t["name"].toString().toStdString();
                track.muted = (bool) t.getProperty ("muted", false);
                track.height = juce::jlimit (0, 2000, (int) t.getProperty ("height", 0));
                if (const int c = (int) t.getProperty ("colour", 0); c != 0)
                    track.colour = 0xFF000000u | ((std::uint32_t) c & 0xFFFFFFu);
                if (auto* clips = t["clips"].getArray())
                    for (const auto& k : *clips)
                    {
                        if (! k.isObject())
                            continue;
                        VideoClip c;
                        c.path = k["path"].toString().toStdString();
                        c.start = juce::jmax (0.0, (double) k.getProperty ("start", 0.0));
                        c.offset = juce::jmax (0.0, (double) k.getProperty ("offset", 0.0));
                        c.length = juce::jmax (0.001, (double) k.getProperty ("length", 1.0));
                        c.duration = juce::jmax (0.0, (double) k.getProperty ("duration", 0.0));
                        c.uid = uids::fromHex (k["uid"].toString().toStdString());
                        if (! c.path.empty())
                            track.clips.push_back (c);
                    }
                std::stable_sort (track.clips.begin(), track.clips.end(), [] (const VideoClip& a, const VideoClip& b) { return a.start < b.start; });
                song.videoTracks.push_back (std::move (track));
            }
    }

    if (const auto& a = root["adr"]; a.isObject())
    {
        auto& d = song.adr;
        if (const auto& st = a["settings"]; st.isObject())
        {
            d.settings.preRoll = juce::jlimit (0.0, 30.0, (double) st.getProperty ("preRoll", 3.0));
            d.settings.postRoll = juce::jlimit (0.0, 30.0, (double) st.getProperty ("postRoll", 1.0));
            d.settings.beeps = (bool) st.getProperty ("beeps", true);
            d.settings.beepFrequency = juce::jlimit (100.0, 8000.0, (double) st.getProperty ("beepFrequency", 1000.0));
            d.settings.streamer = (bool) st.getProperty ("streamer", true);
            d.settings.streamerLength = juce::jlimit (0.25, 10.0, (double) st.getProperty ("streamerLength", 2.0));
            d.settings.streamerColour = 0xFF000000u | ((std::uint32_t) (int) st.getProperty ("streamerColour", 0xFFFFFF) & 0xFFFFFFu);
            d.settings.punch = (bool) st.getProperty ("punch", true);
            d.settings.cycle = (bool) st.getProperty ("cycle", false);
            d.settings.guideInsert = (int) st.getProperty ("guideInsert", -1);
            d.settings.headphoneOutput = (int) st.getProperty ("headphoneOutput", -1);
            d.settings.recordInsert = (int) st.getProperty ("recordInsert", -1);
            d.settings.takeTrack = (int) st.getProperty ("takeTrack", -1);
        }
        if (auto* cues = a["cues"].getArray())
            for (const auto& k : *cues)
            {
                if (! k.isObject() || d.cues.size() >= 10000)
                    continue;
                AdrCue c;
                c.id = k["id"].toString().toStdString();
                c.in = juce::jmax (0.0, (double) k.getProperty ("in", 0.0));
                c.out = juce::jmax (c.in, (double) k.getProperty ("out", c.in + 2.0));
                c.character = k["character"].toString().toStdString();
                c.line = k["line"].toString().toStdString();
                c.notes = k["notes"].toString().toStdString();
                c.status = adr::statusFromName (k["status"].toString().toStdString()).value_or (AdrCue::Status::todo);
                c.selected = (int) k.getProperty ("selected", 0);
                if (auto* takes = k["takes"].getArray())
                    for (const auto& t : *takes)
                        if (t.isObject())
                        {
                            AdrTake take;
                            take.number = juce::jmax (1, (int) t.getProperty ("number", 1));
                            take.name = t["name"].toString().toStdString();
                            take.clip = uids::fromHex (t["clip"].toString().toStdString());
                            take.rating = juce::jlimit (0, 5, (int) t.getProperty ("rating", 0));
                            take.circled = (bool) t.getProperty ("circled", false);
                            take.note = t["note"].toString().toStdString();
                            take.aligned = (bool) t.getProperty ("aligned", false);
                            c.takes.push_back (take);
                        }
                if (auto* comp = k["comp"].getArray())
                    for (const auto& p : *comp)
                        if (p.isArray() && p.size() == 3)
                            c.comp.push_back ({ (double) p[0], (double) p[1], (int) p[2] });
                if (auto* cc = k["compClips"].getArray())
                    for (const auto& u : *cc)
                        c.compClips.push_back (uids::fromHex (u.toString().toStdString()));
                d.cues.push_back (std::move (c));
            }
        d.current = juce::jlimit (0, juce::jmax (0, (int) d.cues.size() - 1), (int) a.getProperty ("current", 0));
    }

    if (auto* tracks = root["playlistTracks"].getArray())
        for (const auto& t : *tracks)
            if (t.isArray() && t.size() == 3 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];

                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);

                song.playlistTracks[index] = { t[1].toString().toStdString(), (bool) t[2] };
            }

    // round 190gw: FL's 48 px default row for new projects; a project saved before has no key and keeps LYNX's old 38
    song.playlistRowHeight = juce::jlimit (polish::minTrackHeight, polish::maxTrackHeight,
                                           (int) root.getProperty ("playlistRowHeight", Song::legacyRowHeight));
    if (auto* heights = root["playlistTrackHeights"].getArray())
        for (const auto& t : *heights)
            if (t.isArray() && t.size() == 2 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];

                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);

                song.playlistTracks[index].height = juce::jlimit (0, polish::maxTrackHeight, (int) t[1]); // (FL's tallest row, round 190ft)
            }

    if (auto* colours = root["playlistTrackColours"].getArray())
        for (const auto& t : *colours)
            if (t.isArray() && t.size() == 2 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];

                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);

                song.playlistTracks[index].colour = 0xFF000000u | ((std::uint32_t) (int) t[1] & 0xFFFFFFu);
            }

    if (auto* groups = root["playlistTrackGroups"].getArray())
        for (const auto& t : *groups)
            if (t.isArray() && t.size() == 3 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];

                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);

                song.playlistTracks[index].grouped = index > 0 && (int) t[1] != 0;
                song.playlistTracks[index].collapsed = (int) t[2] != 0;
            }

    if (auto* nests = root["playlistTrackNest"].getArray()) // round 190jf (B17)
    {
        for (const auto& t : *nests)
            if (t.isArray() && t.size() >= 2 && (int) t[0] > 0 && (int) t[0] < (int) song.playlistTracks.size())
                if (auto& track = song.playlistTracks[(std::size_t) (int) t[0]]; track.grouped)
                    track.nest = juce::jlimit (0, 64, (int) t[1]);
        noteedit::normalizeFolders (song);
    }

    if (auto* takeLanes = root["playlistTakeLanes"].getArray()) // (round qafix190kq)
        for (const auto& t : *takeLanes)
            if ((int) t >= 0 && (int) t < (int) song.playlistTracks.size())
                song.playlistTracks[(std::size_t) (int) t].takeLane = true;

    if (auto* compTracks = root["playlistCompTracks"].getArray())
        for (const auto& t : *compTracks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].compTrack = true;
            }

    song.soundfontModBaseReal = root.hasProperty ("sfModBase190he"); // (round 190he; a project from before: 0.5, as then)
    {
        // round 177b: LYNX's modulators; round 190ox: the other kinds from "modulators190ox", each at its place ("at")
        std::vector<std::pair<int, Modulator>> read;
        const auto targetOf = [] (const juce::var& t) {
            AutomationTarget out;
            if (t.isArray() && t.size() >= 4)
                out = { targetKindFromName (t[0].toString()), (int) t[1], (int) t[2], (int) t[3] };
            return out;
        };
        const auto readList = [&] (const juce::var& list, bool stage2) {
            if (auto* mods = list.getArray())
                for (const auto& v : *mods)
                {
                    Modulator m;
                    m.name = v["name"].toString().toStdString();
                    m.shape = (ModShape) juce::jlimit (0, (int) ModShape::smoothRandom, (int) v.getProperty ("shape", 0));
                    m.sync = (bool) v.getProperty ("sync", true);
                    m.beats = juce::jlimit (1.0 / 64.0, 1024.0, (double) v.getProperty ("beats", 4.0));
                    m.hz = juce::jlimit (0.001, 100.0, (double) v.getProperty ("hz", 1.0));
                    m.phase = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("phase", 0.0));
                    m.unipolar = (bool) v.getProperty ("unipolar", false);
                    m.seed = (std::uint32_t) (juce::int64) v.getProperty ("seed", 1);
                    if (auto* routes = v["routes"].getArray())
                        for (const auto& r : *routes)
                            if (r.isArray() && r.size() >= 5)
                            {
                                ModRoute route { { targetKindFromName (r[0].toString()), (int) r[1], (int) r[2], (int) r[3] },
                                                 juce::jlimit (-1.0f, 1.0f, (float) (double) r[4]) };
                                if (r.size() >= 6)
                                    route.base = juce::jlimit (0.0f, 1.0f, (float) (double) r[5]);
                                m.routes.push_back (route);
                            }
                    m.host = targetOf (v["host"]);
                    if (stage2)
                    {
                        const auto kind = (int) v.getProperty ("kind", 0);
                        if (kind <= 0 || kind >= modKindCount)
                            continue; // (a kind from a newer release: left out)
                        m.kind = (ModKind) kind;
                        m.input = targetOf (v["input"]);
                        m.attack = juce::jlimit (0.0f, 10000.0f, (float) (double) v.getProperty ("attack", 10.0));
                        m.decay = juce::jlimit (0.0f, 20000.0f, (float) (double) v.getProperty ("decay", 300.0));
                        m.sustain = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("sustain", 0.6));
                        m.release = juce::jlimit (0.0f, 20000.0f, (float) (double) v.getProperty ("release", 250.0));
                        m.gain = juce::jlimit (-48.0f, 48.0f, (float) (double) v.getProperty ("gain", 0.0));
                        if (auto* steps = v["steps"].getArray())
                            for (const auto& x : *steps)
                                if (m.steps.size() < 32)
                                    m.steps.push_back (juce::jlimit (-1.0f, 1.0f, (float) (double) x));
                        m.glide = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("glide", 0.0));
                        m.smooth = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("smooth", 0.0));
                        m.macro = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("macro", 0.0));
                    }
                    const auto at = v.hasProperty ("at") ? (int) v["at"] : (int) read.size();
                    read.emplace_back (at, std::move (m));
                }
        };
        readList (root["modulators"], false);
        readList (root["modulators190ox"], true);
        std::stable_sort (read.begin(), read.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
        for (auto& r : read)
            song.modulators.push_back (std::move (r.second));
    }

    if (auto* lanes = root["playlistTrackLanes"].getArray()) // round 177b (after the automations: indices checked)
        for (const auto& t : *lanes)
            if (t.isArray() && t.size() >= 2 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                auto& track = song.playlistTracks[index];
                track.lanesFolded = (int) t[1] != 0;
                for (int k = 2; k < t.size(); ++k)
                    if (const auto& l = t[k]; l.isArray() && l.size() >= 1 && (int) l[0] >= 0 && (int) l[0] < (int) song.automations.size())
                        track.lanes.push_back ({ (int) l[0], l.size() >= 2 ? juce::jlimit (0, 2000, (int) l[1]) : 0 });
            }

    if (auto* versionRows = root["playlistTrackVersions"].getArray()) // round 190pe (after the automations and the clips' sources)
        for (const auto& row : *versionRows)
        {
            const auto index = (int) row["track"];
            auto* list = row["versions"].getArray();
            if (index < 0 || index >= 500 || list == nullptr || list->size() < 2)
                continue;
            if (song.playlistTracks.size() <= (std::size_t) index)
                song.playlistTracks.resize ((std::size_t) index + 1);
            auto& track = song.playlistTracks[(std::size_t) index];
            track.versions.clear();
            track.activeVersion = juce::jlimit (0, list->size() - 1, (int) row["active"]);
            track.versionArrangement = juce::jmax (0, (int) row["arrangement"]);
            for (int v = 0; v < list->size(); ++v)
            {
                const auto& o = (*list)[v];
                TrackVersion version;
                version.name = o["name"].toString().toStdString();
                if (v != track.activeVersion)
                {
                    std::vector<int> saved;
                    version.clips = clipsFromVar (o["clips"], song, &saved);
                    clipNotesFromVar (o["playlistClipNotes"], song, version.clips, saved); // (round 190tj)
                    for (auto& c : version.clips)
                        c.track = index;
                    if (auto* lanes = o["lanes"].getArray())
                        for (const auto& l : *lanes)
                            if (l.isArray() && l.size() >= 1 && (int) l[0] >= 0 && (int) l[0] < (int) song.automations.size())
                                version.lanes.push_back ({ (int) l[0], l.size() >= 2 ? juce::jlimit (0, 2000, (int) l[1]) : 0 });
                    if (auto* chain = o["chain"].getArray())
                    {
                        version.hasChain = true;
                        for (const auto& e : *chain)
                            if (auto slot = effectFromVar (e))
                                version.chain.push_back (std::move (*slot));
                    }
                }
                track.versions.push_back (std::move (version));
            }
        }

    if (auto* locks = root["playlistTrackLocks"].getArray())
        for (const auto& t : *locks)
            if (t.isArray() && t.size() >= 3 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].lockedToContent = (int) t[1] != 0;
                song.playlistTracks[index].lockedHeight = juce::jlimit (-1000, 1000, (int) t[2]);
            }

    if (auto* ownClips = root["playlistOwnClips"].getArray()) // round 190ne
        for (const auto& t : *ownClips)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].ownClips = true;
            }

    if (auto* soloLocks = root["playlistTrackSoloLocks"].getArray()) // round 190ld
        for (const auto& t : *soloLocks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].soloLock = true;
            }

    if (auto* performance = root["playlistTrackPerformance"].getArray())
        for (const auto& t : *performance)
            if (t.isArray() && t.size() >= 7 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                auto& p = song.playlistTracks[index].performance;
                p.press = (TrackPerformance::Press) juce::jlimit (0, 3, (int) t[1]);
                p.motion = (TrackPerformance::Motion) juce::jlimit (0, 6, (int) t[2]);
                p.triggerSync = (TrackPerformance::Sync) juce::jlimit (0, 6, (int) t[3]);
                p.queue = (int) t[4] != 0;
                p.tolerant = (int) t[5] != 0;
                p.positionSync = (TrackPerformance::Sync) juce::jlimit (0, 6, (int) t[6]);
            }

    if (auto* icons = root["playlistTrackIcons"].getArray())
        for (const auto& t : *icons)
            if (t.isArray() && t.size() >= 2 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].icon = juce::jlimit (0, 0xFFFF, (int) t[1]);
            }

    if (auto* foldedTracks = root["playlistTracksFolded"].getArray())
        for (const auto& t : *foldedTracks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].folded = true;
            }

    if (auto* hiddenTracks = root["playlistTracksHidden"].getArray()) // round 190op (P4)
        for (const auto& t : *hiddenTracks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].hidden = true;
            }

    if (auto* pinnedTracks = root["playlistTracksPinned"].getArray()) // round 190so (issue #293)
        for (const auto& t : *pinnedTracks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].pinned = true;
            }

    if (auto* trackLinks = root["playlistTrackLinks"].getArray()) // round 190zp-B (audit 611380: Live's Link Tracks)
        for (const auto& t : *trackLinks)
            if (t.isArray() && t.size() >= 2 && (int) t[0] >= 0 && (int) t[0] < 500 && (int) t[1] > 0)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].linkGroup = juce::jlimit (1, 500, (int) t[1]);
            }

    if (auto* spacerTracks = root["playlistTrackSpacers"].getArray()) // issue #503 (round 190yr)
        for (const auto& t : *spacerTracks)
            if ((int) t >= 0 && (int) t < 500)
            {
                const auto index = (std::size_t) (int) t;
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].spacerBelow = true;
            }

    if (auto* trackNotes = root["playlistTrackNotes"].getArray()) // round 190tj (issue #358): [[track, text]...]
        for (const auto& t : *trackNotes)
            if (t.isArray() && t.size() >= 2 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);
                song.playlistTracks[index].notes = t[1].toString().toStdString();
            }

    if (auto* arrangements = root["arrangements"].getArray(); arrangements != nullptr && ! arrangements->isEmpty())
    {
        song.arrangements.clear();

        for (const auto& a : *arrangements)
        {
            Arrangement arrangement;
            arrangement.name = a["name"].toString().toStdString();
            {
                std::vector<int> saved;
                auto clips = clipsFromVar (a["clips"], song, &saved);
                clipNotesFromVar (a["playlistClipNotes"], song, clips, saved); // (round 190tj)
                arrangement.clips = std::move (clips);
            }
            keepOldClipFades (arrangement.clips.edit());
            for (auto& c : arrangement.clips) // (round 190fm: a clip never points at a groove the pool does not have)
                if (c.groove != 0 && (c.kind != ClipKind::pattern || groove::find (song.grooves, c.groove) == nullptr))
                    c.groove = 0;
            arrangement.blocks = blocksFromVar (a["blocks"], song);

            if (const auto& loop = a["loop"]; loop.isArray() && loop.size() == 2)
            {
                arrangement.loopStart = juce::jmax<juce::int64> (0, (juce::int64) loop[0]);
                arrangement.loopEnd = juce::jmax<juce::int64> (arrangement.loopStart, (juce::int64) loop[1]);
            }

            std::map<int, std::size_t> markerRead; // (round 190tj: a marker's place as saved → as read)
            if (auto* markers = a["markers"].getArray())
                for (int k = 0; k < markers->size(); ++k)
                    if (const auto& m = (*markers)[k]; m.isArray() && (m.size() == 4 || m.size() == 5))
                    {
                        markerRead[k] = arrangement.markers.size();
                        arrangement.markers.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) m[0]), m[1].toString().toStdString(),
                                                         juce::jlimit (0, 32, (int) m[2]), juce::jlimit (1, 32, (int) m[3]),
                                                         m.size() == 5 ? juce::jlimit (0, 255, (int) m[4]) : 0 });
                    }
            if (auto* notes = a["markerNotes"].getArray()) // round 190tj (issue #358): by the markers' places as saved (before the sort)
                for (const auto& n : *notes)
                    if (auto it = n.isArray() && n.size() >= 2 ? markerRead.find ((int) n[0]) : markerRead.end(); it != markerRead.end())
                        arrangement.markers[it->second].notes = n[1].toString().toStdString();
            if (auto* keys = a["markerKeys"].getArray()) // (round 190ti: the Playlist's key markers; before the sort)
                for (const auto& k : *keys)
                    if (auto it = k.isArray() && k.size() >= 3 ? markerRead.find ((int) k[0]) : markerRead.end(); it != markerRead.end())
                    {
                        auto& m = arrangement.markers[it->second]; // (rollup step 25: by the place as saved, as 190tj's notes)
                        if (m.action != Marker::keyScale)
                            continue;
                        m.keyRoot = juce::jlimit (0, 11, (int) k[1]);
                        const auto scale = (int) k[2];
                        m.keyFlScale = projectkey::validFlScale (scale) || scale == -1 ? scale : -2;
                    }

            if (auto* off = a["markersNotExported"].getArray()) // (round 193c, #404; before the sort)
                for (const auto& k : *off)
                {
                    if ((int) k == -1)
                        arrangement.startNotExported = true;
                    else if (auto it = markerRead.find ((int) k); it != markerRead.end())
                        arrangement.markers[it->second].notExported = true;
                }

            std::stable_sort (arrangement.markers.begin(), arrangement.markers.end(), [] (const Marker& x, const Marker& y) { return x.tick < y.tick; });
            if (auto* list = a["sections"].getArray()) // (round 190ol: the Sections lane)
            {
                const auto* off = a["sectionsNotExported"].getArray(); // (round 193c, #404)
                for (const auto& v : *list)
                    if (v.isArray() && v.size() >= 3)
                    {
                        arrangement.sections.push_back ({ juce::jmax<juce::int64> (0, (juce::int64) v[0]), juce::jmax<juce::int64> (0, (juce::int64) v[1]),
                                                          v[2].toString().toStdString(), v.size() >= 4 ? (std::uint32_t) (juce::int64) v[3] : 0u,
                                                          v.size() >= 5 ? (std::uint64_t) juce::jmax<juce::int64> (0, (juce::int64) v[4]) : 0u });
                        arrangement.sections.back().notExported = off != nullptr && off->contains ((int) (&v - list->begin()));
                    }
                sections::normalize (arrangement.sections);
            }
            if (auto* list = a["chords"].getArray()) // (round 190pf: the Chord lane)
            {
                for (const auto& v : *list)
                    if (v.isArray() && v.size() >= 4)
                    {
                        SongChord c;
                        c.start = juce::jmax<juce::int64> (0, (juce::int64) v[0]);
                        c.length = juce::jmax<juce::int64> (0, (juce::int64) v[1]);
                        c.root = (int) v[2];
                        c.quality = juce::jlimit (0, 6, (int) v[3]);
                        if (v.size() >= 5)
                            if (auto* ext = v[4].getArray())
                                for (const auto& e : *ext)
                                    if ((int) e > 0 && (int) e < 36)
                                        c.extensions.push_back ((int) e);
                        c.bass = v.size() >= 6 ? (int) v[5] : -1;
                        c.uid = v.size() >= 7 ? (std::uint64_t) juce::jmax<juce::int64> (0, (juce::int64) v[6]) : 0u;
                        arrangement.chords.push_back (c);
                    }
                chordlane::normalize (arrangement.chords);
            }
            song.arrangements.push_back (std::move (arrangement));
        }

        song.currentArrangement = juce::jlimit (0, (int) song.arrangements.size() - 1, (int) root.getProperty ("currentArrangement", 0));
        song.arrangements[(std::size_t) song.currentArrangement].clips.clear();
        song.arrangements[(std::size_t) song.currentArrangement].blocks.clear();
    }

    for (auto& t : song.playlistTracks) // round 190pe: a track's versions belong to an arrangement the project has
        if (t.versionArrangement >= (int) song.arrangements.size())
            t.versionArrangement = 0;

    song.mode = root["mode"].toString() == "song" ? PlayMode::song : PlayMode::pattern;

    if (const auto& loop = root["loop"]; loop.isArray() && loop.size() == 2)
    {
        song.loopStart = juce::jmax<juce::int64> (0, (juce::int64) loop[0]);
        song.loopEnd = juce::jmax<juce::int64> (song.loopStart, (juce::int64) loop[1]);
    }
    song.loopOff = (bool) root.getProperty ("loopOff", false);
    const auto readRange = [] (const juce::var& range) {
        TrackRange r;
        r.from = juce::jmax<juce::int64> (0, (juce::int64) range.getProperty ("from", 0));
        r.to = juce::jmax<juce::int64> (r.from, (juce::int64) range.getProperty ("to", 0));
        if (const auto* tracks = range["tracks"].getArray())
            for (const auto& t : *tracks)
                if ((int) t >= 0 && (int) t < 500)
                    r.tracks.push_back ((int) t);
        std::sort (r.tracks.begin(), r.tracks.end());
        r.tracks.erase (std::unique (r.tracks.begin(), r.tracks.end()), r.tracks.end());
        r.laneAutomation = (int) range.getProperty ("lane", -1);
        if (r.laneAutomation < -1)
            r.laneAutomation = -1;
        return r;
    };
    if (const auto& range = root["trackRange"]; range.isObject()) // round 190pa (P14)
        if (const auto r = readRange (range); ! r.empty())
            song.trackRange = r;
    if (const auto* more = root["moreRanges"].getArray(); more != nullptr && ! song.trackRange.empty()) // round 190y2 (#426)
        for (const auto& range : *more)
            if (range.isObject())
                if (const auto r = readRange (range); ! r.empty())
                    song.moreRanges.push_back (r);
    song.automationWriteMode = (int) automodes::fromId (root.getProperty ("automationWriteMode", "read").toString().toStdString()); // round 190pa (P21)
    if (const auto& view = root["tempoView"]; view.isArray() && view.size() == 2 && (double) view[1] > (double) view[0])
    {
        song.tempoViewLow = juce::jlimit (minTempo, maxTempo, (double) view[0]);
        song.tempoViewHigh = juce::jlimit (song.tempoViewLow + 1.0, maxTempo, (double) view[1]);
    }

    if (auto* mixer = root["mixer"].getArray())
        for (const auto& t : *mixer)
        {
            if ((int) song.mixer.size() >= maxMixerTracks)
                break;

            auto track = mixerTrackFromVar (t);
            song.mixer.push_back (std::move (track));
        }

    if (song.mixer.empty()) // projects from before the mixer existed
        song.mixer = Song::defaultMixer();

    // a channel routed past the saved mixer's last insert (round 162): the inserts up to it exist, so it is not mixed
    // into the last one
    for (const auto& c : song.channels)
        if (c.mixerTrack >= (int) song.mixer.size())
            mixerops::ensureInsert (song, c.mixerTrack);
    mixerops::keepCurrentLast (song); // (round 190mv: FL's Current track stays the last one)

    // track modes (round 146a), after the mixer: an audio track's insert is checked against it (issue #122: read
    // before it, every audio track fell back to Unassigned on reopen)
    if (auto* modes = root["playlistTrackModes"].getArray())
        for (const auto& t : *modes)
            if (t.isArray() && t.size() == 4 && (int) t[0] >= 0 && (int) t[0] < 500)
            {
                const auto index = (std::size_t) (int) t[0];
                const auto mixer = (int) t[2], channel = (int) t[3];
                const auto audio = t[1].toString() == "audio";
                if (audio ? (mixer <= 0 || mixer >= (int) song.mixer.size()) : (channel < 0 || channel >= (int) song.channels.size()))
                    continue;

                if (song.playlistTracks.size() <= index)
                    song.playlistTracks.resize (index + 1);

                auto& track = song.playlistTracks[index];
                track.mode = audio ? PlaylistTrackMode::audio : PlaylistTrackMode::instrument;
                track.mixerTrack = mixer > 0 && mixer < (int) song.mixer.size() ? mixer : -1;
                track.channel = audio ? -1 : channel;
            }

    // audio clips that point at a Sampler channel (a file dropped on an audio clip channel's row made one before round
    // 190ax; hand-written projects): the clip showed its waveform and played nothing
    audioclips::repairChannels (song);

    // sends to tracks that don't exist are discarded
    for (auto& t : song.mixer)
        t.sends.erase (std::remove_if (t.sends.begin(), t.sends.end(),
                                       [n = (int) song.mixer.size()] (const MixerSend& s) { return s.target <= 0 || s.target >= n; }),
                       t.sends.end());

    readSendSpans (song, root); // round 167a: automations / lanes of Fruity Send's "Send to"
    song.currentPattern = juce::jlimit (0, (int) song.patterns.size() - 1, song.currentPattern);

    // Online Sessions (round 168a)
    song.projectId = root["projectId"].toString().toStdString();
    song.nextUid = uidFrom (root.getProperty ("nextUid", {}));
    if (auto* ids = root["arrangementUids"].getArray(); ids != nullptr && ids->size() == (int) song.arrangements.size())
        for (int i = 0; i < ids->size(); ++i)
            song.arrangements[(std::size_t) i].uid = uidFrom ((*ids)[i]);
    if (const auto& block = root["session"]; block.isObject())
    {
        song.session.me = (std::uint32_t) juce::jlimit (1, 0xFFFFFF, (int) block.getProperty ("me", 1));
        if (auto* people = block["participants"].getArray())
            for (const auto& o : *people)
            {
                if ((int) song.session.participants.size() >= session::maxParticipants)
                    break;
                SessionParticipant p;
                p.tag = (std::uint32_t) juce::jlimit (1, 0xFFFFFF, (int) o.getProperty ("tag", 1));
                p.name = o["name"].toString().toStdString();
                p.colour = 0xFF000000u | (std::uint32_t) o["colour"].toString().getHexValue32();
                if (const auto& r = o["inserts"]; r.isArray() && r.size() == 2)
                    p.insertFirst = juce::jlimit (0, maxMixerTracks, (int) r[0]), p.insertCount = juce::jlimit (0, maxMixerTracks, (int) r[1]);
                if (const auto& r = o["rows"]; r.isArray() && r.size() == 2)
                    p.rowFirst = juce::jmax (0, (int) r[0]), p.rowCount = juce::jlimit (0, 100000, (int) r[1]);
                p.keepFull = (bool) o.getProperty ("keepFull", false);
                if (song.session.find (p.tag) == nullptr)
                    song.session.participants.push_back (std::move (p));
            }
    }
    // Round 190gx: a project saved before Beats' Measured law keeps the Classic one (it sounds as it did); the mark is
    // written by every save since
    if (! (bool) root.getProperty ("beatsLaw190gx", false))
        for (auto& c : song.channels)
            c.sampler.warpModes.beatsLaw = WarpModeSettings::beatsLawClassic;
    // Round 190ik: a project saved before the pitch-aware Beats detector and the Texture / Complex Pro engines keeps the laws
    // it was made with (Beats Measured stays Measured, Texture and Complex Pro the Classic engines)
    if (! (bool) root.getProperty ("warpLaw190ik", false))
        for (auto& c : song.channels)
        {
            auto& w = c.sampler.warpModes;
            w.beatsLaw = std::min (w.beatsLaw, WarpModeSettings::beatsLawMeasured);
            w.warpLaw = WarpModeSettings::warpLawClassic;
        }
    // Round 190lq (issue #204): a project saved before FL's law for the notes of an audio clip channel (no
    // "clipNotes190lq" mark) keeps LYNX's earlier one on its audio clip channels: each note cut at its end, every key at
    // the clip's own pitch (core/Song.h SamplerSettings::clipNoteLegacy)
    if (! (bool) root.getProperty ("clipNotes190lq", false))
        for (auto& c : song.channels)
            if (c.instrument == InstrumentKind::audioClip)
                c.sampler.clipNoteLegacy = true;
    // Round 190wv (W4 E-tempoMap): a file with a moving tempo and no "tempoRev" (saved before 0.1.35) holds it per audio
    // block as it did; one whose tempo never moves has nothing to hear either way and gets FL's per-tick law (the key is
    // written only with a moving tempo, so a song without one saves as before). Round 190xg: 2 = FL's tempo clip reading
    // too (Song::tempoRev); a file saved with 1 keeps 1, one without a moving tempo gets the newest.
    song.tempoRev = root.hasProperty ("tempoRev") ? juce::jlimit (0, Song::newestTempoRev, (int) root.getProperty ("tempoRev", Song::newestTempoRev)) : (tempoMovesIn (song) ? 0 : Song::newestTempoRev);
    return song;
}
} // namespace

juce::String withWindowLayout (const juce::String& json, const WindowLayout& layout)
{
    const auto end = json.lastIndexOfChar ('}');
    if ((layout.text.isEmpty() && layout.places.isVoid() && layout.clipLaunchView < 0) || end < 0)
        return json;
    juce::String add;
    if (layout.text.isNotEmpty())
        add << ",\n  \"windowLayout\": " << juce::JSON::toString (juce::var (juce::Array<juce::var> { layout.style, layout.text }), true);
    if (! layout.places.isVoid()) // (round 190oa, DF-130)
        add << ",\n  \"windowPlaces\": " << juce::JSON::toString (layout.places, true);
    if (layout.clipLaunchView >= 0 && layout.clipLaunchView <= 2) // (round 190xw)
        add << ",\n  \"clipLaunchView\": \"" << (layout.clipLaunchView == 1 ? "session" : layout.clipLaunchView == 2 ? "arrangement" : "both") << "\"";
    return json.substring (0, end).trimEnd() + add + "\n" + json.substring (end);
}

WindowLayout windowLayoutOf (const juce::var& root)
{
    WindowLayout layout;
    if (const auto& v = root["windowLayout"]; v.isArray() && v.size() == 2)
    {
        layout.style = (int) v[0];
        layout.text = v[1].toString();
    }
    layout.places = root["windowPlaces"]; // (round 190oa, DF-130)
    if (const auto view = root["clipLaunchView"].toString(); view.isNotEmpty()) // (round 190xw)
        layout.clipLaunchView = view == "session" ? 1 : view == "arrangement" ? 2 : view == "both" ? 0 : -1;
    return layout;
}

bool save (const Song& song, const juce::File& file, juce::String& error)
{
    return save (song, file, error, WindowLayout {});
}

bool readsBackAs (const juce::File& file, const juce::String& text)
{
    // (safewrite::writeText without a line-feed conversion writes the string's UTF-8 bytes as they are)
    const auto* bytes = text.toRawUTF8();
    const auto size = std::strlen (bytes);
    juce::MemoryBlock written;
    return file.loadFileAsData (written) && written.getSize() == size && (size == 0 || std::memcmp (written.getData(), bytes, size) == 0);
}

bool save (const Song& song, const juce::File& file, juce::String& error, const WindowLayout& layout)
{
    // Write to a temp file and swap, so a mid-write error doesn't destroy the previous project. Round 190rm: through
    // engine/SafeWrite.h, which checks the write before the swap (JUCE's replaceWithText swapped a truncated file over
    // the project on a full disk: the project was lost, then the read-back below said so)
    const auto json = withWindowLayout (toJson (song), layout);

    if (juce::String why; ! safewrite::writeText (file, json, why, false, false, nullptr))
    {
        error = tr ("Not saved: {0}. Your project file was not changed.", { tr (why) });
        return false;
    }

    // a save that "worked" on a full disk, a sync folder or a failing drive must not look like a save (D#92, round 180a).
    // Round 190xd (audit W6 J-saveSafety, 190we B4-1): the bytes on disk against the bytes written. Comparing the file
    // read back as text failed for every good save of a project whose text held a lone UTF-16 surrogate (an imported FL
    // comment): decoding the file again changed that character, so the save said "could not be read back" after the
    // file had already replaced the old one.
    if (! readsBackAs (file, json))
    {
        error = tr ("The saved file could not be read back correctly: {0}", { file.getFullPathName() });
        return false;
    }

    return true;
}

juce::File withProjectExtension (const juce::File& file)
{
    return file.getSiblingFile (lynx::utf8text::toJuce (safety::withProjectExtension (file.getFileName().toStdString(), extension)));
}

std::optional<Song> load (const juce::File& file, juce::String& error, juce::String* savedBy)
{
    return load (file, error, savedBy, nullptr);
}

namespace
{
FileLooks& fileLooksHook()
{
    static FileLooks looks;
    return looks;
}
} // namespace
void setFileLooks (FileLooks looks) { fileLooksHook() = std::move (looks); } // (round 193c, Q45)

std::optional<Song> load (const juce::File& file, juce::String& error, juce::String* savedBy, WindowLayout* layout)
{
    if (! file.existsAsFile())
    {
        error = utf8 ("file not found");
        return std::nullopt;
    }

    // round 190wx: no LYNX project is near 1 GB (its samples are files beside it); a file that is, or that asks for more
    // memory than there is while it is read, is refused as damaged instead of ending LYNX
    if (file.getSize() > (1ll << 30))
    {
        error = juce::String (saferead::damaged ("larger than 1 GB").c_str());
        return std::nullopt;
    }
    std::optional<Song> song;
    try
    {
        song = fromJsonImpl (file.loadFileAsString(), error, savedBy, layout);
    }
    catch (const std::bad_alloc&)
    {
        error = juce::String (saferead::damaged ("it asks for more memory than any project needs").c_str());
        return std::nullopt;
    }

    // samples saved relative to the project (a package) or moved along with it are found next to it (REA round 118)
    if (song)
    {
        const auto plain = [] (const std::string& path) {
            return juce::File::isAbsolutePath (lynx::utf8text::toJuce (path)) && juce::File (lynx::utf8text::toJuce (path)).existsAsFile();
        };
        const auto& looks = fileLooksHook();
        safety::resolveProjectSamples (*song, file.getParentDirectory().getFullPathName().toStdString(),
                                       songFileExists (*song, looks ? looks (safety::referencedSamples (*song), true) : std::function<bool (const std::string&)> (plain), true)); // (a film or a sound without an answer stays where the project says)
    }

    return song;
}

juce::String mixerTrackStateToJson (const MixerTrack& track)
{
    // the track's own settings and effects; routing, audio input, mute and solo belong to the project
    auto state = track;
    state.sends.clear();
    state.lostSends.clear();
    state.toMaster = true;
    state.masterLevel = 1.0f;
    state.inputChannel = -1;
    state.outputChannel = outputDefault;
    state.outputMode = OutputMode::stereo;
    state.masterChannel = -1; // (round 190ya)
    state.masterMode = OutputMode::monoSum;
    state.monitor = InputMonitor::automatic;
    state.muted = state.solo = false;
    state.standIns.clear(); // (renders of this project's parts)
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("format", "lynx-mixer-track");
    root->setProperty ("version", 1);
    root->setProperty ("track", mixerTrackToVar (state));
    return juce::JSON::toString (juce::var (root.release()));
}

std::optional<MixerTrack> mixerTrackStateFromJson (const juce::String& json, juce::String& error)
{
    const auto root = lynx::safejson::parse (json);
    if (root["format"].toString() != "lynx-mixer-track" || ! root["track"].isObject())
    {
        error = utf8 ("not a LYNX SHARE mixer track state");
        return std::nullopt;
    }
    return mixerTrackFromVar (root["track"]);
}

void applyMixerTrackState (MixerTrack& target, const MixerTrack& state, bool takeName)
{
    // FL's "Open mixer track state": the effects and the track's settings; the routing stays
    if (takeName && ! state.name.empty())
        target.name = state.name;
    if (takeName || state.colour != 0)
        target.colour = state.colour;
    target.volume = state.volume;
    target.pan = state.pan;
    target.stereo = state.stereo;
    target.invertPhase = state.invertPhase;
    target.swapChannels = state.swapChannels;
    target.eq = state.eq;
    target.threaded = state.threaded;
    target.effects = state.effects;
    target.chainBlend = state.chainBlend; // (round 190bu: a state is the whole chain, its Blend and its preset name too)
    target.chainPreset = state.chainPreset;
    target.smartControls = state.smartControls; // (round 190ke)
}

// Round 190jf (B22): one channel / effect slot as the project stores it, for a LYNX device inside a DAWproject file
// (core/DawProject.h's nativeInstrumentState / nativeEffectState): LYNX → DAWproject → LYNX keeps every field
std::vector<std::uint8_t> channelStateBytes (const ChannelDef& channel)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "lynx-channel");
    root->setProperty ("channel", channelToVar (channel));
    const auto json = juce::JSON::toString (juce::var (root), true).toStdString();
    return std::vector<std::uint8_t> (json.begin(), json.end());
}

std::optional<ChannelDef> channelFromStateBytes (const std::vector<std::uint8_t>& bytes)
{
    const auto root = lynx::safejson::parse (juce::String::fromUTF8 ((const char*) bytes.data(), (int) bytes.size()));
    if (root["format"].toString() != "lynx-channel" || ! root["channel"].isObject())
        return std::nullopt;
    return channelFromVar (root["channel"], Song {});
}

std::vector<std::uint8_t> effectStateBytes (const EffectSlot& slot)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("format", "lynx-effect");
    root->setProperty ("effect", effectToVar (slot));
    const auto json = juce::JSON::toString (juce::var (root), true).toStdString();
    return std::vector<std::uint8_t> (json.begin(), json.end());
}

std::optional<EffectSlot> effectFromStateBytes (const std::vector<std::uint8_t>& bytes)
{
    const auto root = lynx::safejson::parse (juce::String::fromUTF8 ((const char*) bytes.data(), (int) bytes.size()));
    if (root["format"].toString() != "lynx-effect" || ! root["effect"].isObject())
        return std::nullopt;
    return effectFromVar (root["effect"]);
}
} // namespace lynx::ProjectFile
