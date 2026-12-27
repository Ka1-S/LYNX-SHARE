#include "core/SafeLimits.h"
#include "core/StateWords.h"
#include "core/AlsImport.h"
#include "core/LinkTracks.h" // round 190zp-B (611380)
#include "core/AlsExport.h" // (round 190xe: alsElementXml, liveOriginFingerprint)
#include "core/TrackClips.h"
#include "core/ClipEnvelope.h"
#include "core/AlsDevices.h"
#include "core/Braid.h"
#include "core/FmSynth.h"
#include "core/WavetableSynth.h"
#include "core/Effects.h"
#include "core/Rack.h"
#include "core/LayoutStyle.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

#include "core/ClipLauncher.h"
#include "core/DynamicsSuite.h"
#include "core/EventEdit.h"
#include "core/FlWrapper.h"
#include "core/Groove.h"
#include "core/Gzip.h"
#include "core/LiveFader.h"
#include "core/LiveScales.h"
#include "core/MissingFiles.h"
#include "core/SessionOps.h"
#include "core/SessionIds.h"
#include "core/TimeStretch.h"
#include "core/VideoTrack.h"
#include "core/Vfx.h"
#include "core/XmlLite.h"

// Evidence tags as in docs/analise/ALS_FORMAT.md: [DATA] the sets Live 12 ships, [BIN] Live 12.4's member-name table.

namespace lynx
{
namespace
{
using xml::Element;

constexpr double minusInfGain = 0.000316228; // Live's −70 dB fader floor = off [DATA: MidiControllerRange Min]
constexpr double beforeSongTime = -63072000.0; // the automation's "before the song" point [DATA]
constexpr double noteStartSlack = 0.5 / 960.0; // (round 190ug) half a LYNX tick, in beats

// (round 190wx: a time outside ±1e9 beats, about 50 years at 120 BPM, is a damaged value; llround of it was undefined)
std::int64_t ticksOf (double beats) noexcept { return alsTicks (beats); }

int intOf (const std::string& s, int fallback = 0)
{
    char* end = nullptr;
    const auto v = std::strtol (s.c_str(), &end, 10);
    return end != s.c_str() ? (int) v : fallback;
}

double numberAttr (const Element& e, std::string_view a, double fallback = 0.0)
{
    if (! e.hasAttr (a))
        return fallback;
    const auto s = e.attr (a);
    char* end = nullptr;
    const auto v = std::strtod (s.c_str(), &end);
    // round 190wx (W5 hang): "-inf", "nan" or -1e30 from a damaged set are the fallback / ±1e12 (a note at -1e30 looped
    // for ever below, where origin -= 4 no longer changes a number that large)
    return end != s.c_str() && std::isfinite (v) ? std::clamp (v, -1e12, 1e12) : fallback;
}

std::string trackName (const Element& track)
{
    auto n = track.value ("Name/UserName");
    if (n.empty())
        n = track.value ("Name/EffectiveName");
    // Live's auto-numbering marker ("# Drums" → "1 Drums") is shown resolved in EffectiveName
    if (n.find ('#') != std::string::npos)
        if (const auto eff = track.value ("Name/EffectiveName"); ! eff.empty())
            n = eff;
    return n;
}

std::string fileStem (const std::string& path)
{
    auto name = pathFileName (path);
    if (const auto dot = name.find_last_of ('.'); dot != std::string::npos && dot > 0)
        name.resize (dot);
    return name;
}

std::string joinPath (const std::string& folder, const std::string& rel)
{
    if (folder.empty())
        return rel;
    const auto sep = folder.find ('\\') != std::string::npos && folder.find ('/') == std::string::npos ? '\\' : '/';
    auto out = folder;
    if (out.back() != '/' && out.back() != '\\')
        out += sep;
    for (const auto c : rel)
        out += (c == '/' || c == '\\') ? sep : c;
    return out;
}

// A parameter's automation target id ("AutomationTarget Id" under a parameter element) [DATA]
std::string targetId (const Element& parameter) { return parameter.path ("AutomationTarget").attr ("Id"); }

// How an automated value maps to LYNX's 0..1 for its target
enum class ValueMap { fader, send, pan, tempo, plain };

struct Target
{
    AutomationTarget target;
    ValueMap map = ValueMap::plain;
    std::string name;
    // (round 190cf) a parameter of a Live device that became a LYNX effect: Live's own unit → LYNX's 0..1
    std::function<float (double)> law;
};

// (round 190ed) an automated parameter inside a rack, or one of a rack's own macros, kept until the rack has its place
// (an insert's slot or a channel): then a macro of that rack carries the envelope (core/Rack.h macros are the slot's
// automatable parameters 0 … 15)
struct RackAuto
{
    std::string id;         // the parameter's AutomationTarget Id
    std::vector<int> path;  // rack nodes from the rack being read down to the document that holds the target
    int node = -1;          // −1: macro `param` of that document; else the node whose parameter `param` the envelope moves
    int param = 0;
    std::function<float (double)> law; // Live's value → the target's 0..1
    float current = 0.0f;   // the target's 0..1 as imported (a new macro starts there: no change in sound)
    std::string name;
};

struct Ctx
{
    const AlsImportOptions& options;
    FlpImportReport* report;
    Song song;
    std::unordered_map<std::string, Target> targets; // AutomationTarget Id → LYNX target
    std::map<std::string, int> audioChannels;        // resolved sample path (+ stretch mode) → audioClip channel
    int nextRow = 0;
    std::set<std::string> missingSeen;
    // round 190bq (Live's own devices → LYNX's): a track's Id → its insert (a compressor's side-chain input), the key
    // shift of the instrument just read (a Simpler in Slice mode) and of each channel, and whether the instrument
    // being read sits on a drum pad (a pad keeps the sample, tuning, level and pan only)
    std::map<int, int> insertOfTrack;
    int pendingKeyShift = 0;
    std::map<int, int> keyShift;
    bool inDrumPad = false;
    // round 190cf: Live's MIDI effects written into a channel's notes (in the chain's order), and how many leading
    // MIDI effects of the next rack read were already taken by the track's channel (a one-chain Instrument Rack)
    std::map<int, std::vector<alsdev::NoteEffect>> noteEffects;
    int skipLeadingMidi = 0;
    // round 191k-7: the track's Velocity device taken into its channel's Velocity slot (ChannelDef::engineRev 32): where
    // it stood among the effects written into the notes, and its straight line, written into the notes after all when an
    // effect after it changes velocities too (the slot plays after them)
    int velocitySlotAt = -1;
    std::optional<alsdev::NoteEffect> velocitySlotBaked;
    // (round 190kk) the macros of the plain MIDI Effect Rack whose devices are being taken one by one (alsdev::Context)
    const std::array<double, 16>* midiMacros = nullptr;
    std::string signatureTarget; // the main track's TimeSignature AutomationTarget Id (round 190cg)
    // round 190ed: every AutomationTarget Id an arrangement envelope points at; where the rack being read collects its
    // automated parameters; targets on the channel being read (their index is set when the channel is placed)
    std::set<std::string> automated;
    // (round 192f) those envelopes themselves, for the range they move a parameter over; the rack being read
    std::map<std::string, std::vector<Element>> envelopesOf;
    Element rackDevice;
    std::vector<RackAuto>* rackAutos = nullptr;
    std::vector<std::pair<std::string, Target>> channelTargets;
    std::set<std::string> explained; // envelopes already listed with their own reason
    // round 190ug: the clip envelopes of the MIDI clips read (Live's Session automation and clip modulation), turned into
    // their patterns' event lanes once every target is known (after the arrangement envelopes): the pattern, the clip and
    // the passes of its content the pattern holds (pattern beats `at`, clip content [from, to))
    struct EnvelopePass
    {
        double at = 0.0, from = 0.0, to = 0.0;
    };
    struct PendingClipEnvelopes
    {
        int pattern = -1;
        Element clip;
        std::vector<EnvelopePass> passes;
    };
    std::vector<PendingClipEnvelopes> clipEnvelopeLanes;
    Element set; // (round 190ug) the LiveSet element: what an envelope's unknown target is, for the report
    // round 190ed: a Peak Controller linked to a translated effect's parameter (Auto Filter's LFO / envelope follower),
    // placed once its slots are known: the controller's insert and slot (−1 = appended to that insert after every
    // track is read: a side-chain source), the effect's insert and slot
    struct PendingLink
    {
        int sourceInsert = -1, sourceSlot = -1;
        EffectSlot controller;
        int targetTrack = -1, targetSlot = -1, param = 0;
        std::vector<float> curve;
        std::vector<std::string> notes;
        std::string from, what;
    };
    std::vector<PendingLink> pendingLinks;

    // the scale of the first MIDI clip that has Live's clip scale switched on (round 190o)
    std::optional<projectkey::Key> clipKey;
    bool clipKeySeen = false;
    // round 190fm: the set's GroovePool, a Groove's Id attribute → its id in LYNX's pool
    std::map<int, std::uint32_t> grooveIds;
    // round 190gi: the track being read's Clip Gain (MainSequencer/VolumeModulationTarget) and Track Panning modulation
    // (Mixer/Pan/ModulationTarget) ids, the targets of its audio clips' clip envelopes
    std::string clipVolumeTarget, clipPanTarget;
    std::string clipTrackVolumeTarget; // (round als190ka) Mixer/Volume/ModulationTarget, and its fader's position
    double clipTrackFader = 0.85;
    // issue #193 (round als190ka): Live's video clips (an arrangement AudioClip whose file is a video), placed on video
    // tracks once the tempo map is complete (song seconds need the tempo automation): the Live track's insert, the
    // file, the arrangement span in beats, the file's second at the clip's start
    struct PendingVideo
    {
        int insert = 0;
        std::string path, name;
        double startBeats = 0.0, endBeats = 0.0, offsetSeconds = 0.0;
        bool warped = false;
    };
    std::vector<PendingVideo> videos;
    bool inTakeLane = false; // (round als190ka) the clips being read sit on a take lane: no video clip of their own

    explicit Ctx (const AlsImportOptions& o) : options (o), report (o.common.report) {}

    void note (std::map<std::string, int> FlpImportReport::* list, const std::string& what)
    {
        if (report != nullptr)
            ++(report->*list)[what];
    }

    // (round 190fm) a file a device references (Hybrid Reverb's impulse response): the path where it is on this PC, ""
    // when it is not — not reported as a missing sample (the device's own report line says what is left out). Besides
    // the sample places: the "Builtin" folder next to each library root's "Core Library" (Live's own files on a machine
    // with Live installed: RelativePathType 7 [DATA], the user's own install, read at import time only)
    std::string findFile (const Element& sampleRef) const
    {
        const auto fileRef = sampleRef.child ("FileRef");
        const auto& exists = options.common.fileExists;
        if (! fileRef || ! exists)
            return {};
        const auto rel = fileRef.value ("RelativePath");
        const auto saved = fileRef.value ("Path");
        std::vector<std::string> candidates;
        if (const auto it = options.common.relocations.find (saved); it != options.common.relocations.end())
            candidates.push_back (it->second);
        if (! rel.empty())
        {
            candidates.push_back (joinPath (options.common.projectFolder, rel));
            for (const auto& root : options.libraryRoots)
            {
                candidates.push_back (joinPath (root, rel));
                if (const auto cut = root.find_last_of ("/\\"); cut != std::string::npos && root.compare (cut + 1, std::string::npos, "Core Library") == 0)
                    candidates.push_back (joinPath (joinPath (root.substr (0, cut), "Builtin"), rel));
            }
        }
        if (! saved.empty())
            candidates.push_back (saved);
        if (const auto name = pathFileName (saved.empty() ? rel : saved); ! name.empty())
            candidates.push_back (joinPath (options.common.projectFolder, name));
        for (const auto& c : candidates)
            if (! c.empty() && exists (c))
                return c;
        return {};
    }

    // A sample reference → a path that exists on this PC ("" = missing; the saved path is reported)
    std::string resolveSample (const Element& sampleRef, const std::string& user)
    {
        const auto fileRef = sampleRef.child ("FileRef");
        if (! fileRef)
            return {};
        const auto type = wholeOf (fileRef.number ("RelativePathType", 0));
        auto rel = fileRef.value ("RelativePath");
        if (rel.empty()) // Live ≤ 10 style: a list of folder names [model]
            for (const auto& el : fileRef.path ("RelativePath").children ("RelativePathElement"))
                rel += (rel.empty() ? "" : "/") + el.attr ("Dir");
        const auto saved = fileRef.value ("Path");
        const auto& exists = options.common.fileExists;

        std::vector<std::string> candidates;
        if (const auto it = options.common.relocations.find (saved); it != options.common.relocations.end())
            candidates.push_back (it->second);
        if (! rel.empty())
        {
            if (type == 1 || type == 0)
                candidates.push_back (joinPath (options.common.projectFolder, rel));
            for (const auto& root : options.libraryRoots)
                candidates.push_back (joinPath (root, rel));
        }
        if (! saved.empty())
            candidates.push_back (saved);
        // a set moved without its folder structure: the file next to it, or in its Samples folders
        if (const auto name = pathFileName (saved.empty() ? rel : saved); ! name.empty())
            for (const auto* sub : { "", "Samples/Imported", "Samples/Recorded", "Samples/Processed/Consolidate", "Samples/Processed/Crop",
                                     "Samples/Processed/Freeze", "Samples/Processed/Reverse" })
                candidates.push_back (joinPath (options.common.projectFolder, std::string (sub).empty() ? name : std::string (sub) + "/" + name));

        if (exists)
            for (const auto& c : candidates)
                if (! c.empty() && exists (c))
                {
                    if (report != nullptr && c != saved && ! saved.empty() && c != candidates.front())
                    {
                        ++report->relocatedSamples;
                        report->relocatedFiles.push_back ({ saved, c });
                    }
                    return c;
                }

        const auto shown = saved.empty() ? rel : saved;
        if (report != nullptr && ! shown.empty())
        {
            if (missingSeen.insert (shown).second)
                ++report->missingSamples;
            addMissingFile (report->missingFiles, shown, user);
        }
        return {};
    }
};

// ---------------------------------------------------------------------------------------------------------------
// Plugins [BIN: AVstPluginInfo / AVst3PluginInfo / AVst3Preset / AVstPreset members]

std::optional<ForeignPlugin> pluginOf (const Element& device)
{
    const auto desc = device.child ("PluginDesc");
    if (! desc)
        return std::nullopt;
    ForeignPlugin p;
    if (const auto v3 = desc.child ("Vst3PluginInfo"))
    {
        p.format = ForeignPlugin::Format::vst3;
        p.name = v3.value ("Name");
        std::array<std::int32_t, 4> f {};
        for (int k = 0; k < 4; ++k)
            f[(std::size_t) k] = (std::int32_t) std::strtoll (v3.value ("Uid/Fields." + std::to_string (k), "0").c_str(), nullptr, 10);
        p.classId = alsVst3ClassId (f);
        p.hasClassId = f != std::array<std::int32_t, 4> {};
        const auto preset = v3.path ("Preset/Vst3Preset");
        const auto component = alsHexDecode (preset.child ("ProcessorState").text());
        const auto controller = alsHexDecode (preset.child ("ControllerState").text());
        // FL's VST3 record layout (FlWrapper.h splitFlVst3State), which the plugin resolver turns into JUCE's state
        if (! component.empty() || ! controller.empty())
        {
            auto put32 = [&p] (std::uint32_t v) { for (int k = 0; k < 4; ++k) p.state.push_back ((std::uint8_t) (v >> (8 * k))); };
            auto put64 = [&p] (std::uint64_t v) { for (int k = 0; k < 8; ++k) p.state.push_back ((std::uint8_t) (v >> (8 * k))); };
            auto record = [&] (std::uint32_t id, const std::vector<std::uint8_t>& bytes) {
                put32 (id);
                put64 (bytes.size());
                p.state.insert (p.state.end(), bytes.begin(), bytes.end());
            };
            put32 (1);
            std::vector<std::uint8_t> head (64, 0);
            head[0] = 1;
            record (1, head);
            record (3, component);
            record (2, controller);
        }
        return p;
    }
    if (const auto v2 = desc.child ("VstPluginInfo"))
    {
        p.format = ForeignPlugin::Format::vst2;
        p.name = v2.value ("PlugName");
        p.path = v2.value ("Path");
        p.vst2Id = (std::uint32_t) std::strtoll (v2.value ("UniqueId", "0").c_str(), nullptr, 10);
        const auto preset = v2.path ("Preset/VstPreset");
        const auto buffer = alsHexDecode (preset.child ("Buffer").text());
        if (! buffer.empty())
        {
            FlVst2State s;
            s.currentProgram = wholeOf (preset.number ("ProgramNumber", 0));
            const auto params = (std::size_t) std::clamp (preset.number ("ParameterCount", 0), 0.0, 1.0e9);
            // VstPreset/Type is the fxp/fxb four-character code [LIVE: kHs Gain VST2 saved by Live 12.4 = 'FBCh', Buffer
            // = the raw effGetChunk bytes]: 'FBCh' / 'FPCh' → a chunk; 'FxBk' / 'FxCk' → the parameter values
            const auto type = (std::uint32_t) (std::int64_t) std::clamp (preset.number ("Type", 0), -4.0e9, 4.0e9);
            const auto usesChunks = type == 0x46426368u || type == 0x46506368u;
            if (! usesChunks && params > 0 && buffer.size() % 4 == 0 && buffer.size() / 4 == params) // (190yb: no wrap)
            {
                // a plugin without chunks: its parameter values, 32-bit floats [model; TODO-LIVE: the byte order]
                const auto big = preset.number ("ByteOrder", 0) != 0;
                for (std::size_t k = 0; k < params; ++k)
                {
                    std::uint32_t u = 0;
                    for (int b = 0; b < 4; ++b)
                        u |= (std::uint32_t) buffer[k * 4 + (std::size_t) (big ? 3 - b : b)] << (8 * b);
                    float f;
                    std::memcpy (&f, &u, 4);
                    s.params.push_back (f);
                }
            }
            else
            {
                s.flags = 8; // the plugin uses chunks
                s.chunk = buffer;
            }
            p.state = writeFlVst2State (s);
        }
        return p;
    }
    if (const auto au = desc.child ("AuPluginInfo"))
    {
        p.format = ForeignPlugin::Format::other; // macOS Audio Units: kept by name only
        p.name = au.value ("Name");
        return p;
    }
    return std::nullopt;
}

// A plugin device's "MPE Mode" (round 190hy) → PluginRef::mpe [SKELETON, Live 11 / 12: PluginDevice/MpeEnabled
// "true" / "false"; the preset copy (Vst3Preset / VstPreset/MpeEnabled) is an int, 0 in every save seen, read as a fallback]
bool pluginMpeOf (const Element& device)
{
    if (device.child ("MpeEnabled"))
        return device.boolean ("MpeEnabled", false);
    return device.number ("PluginDesc/Vst3PluginInfo/Preset/Vst3Preset/MpeEnabled", 0) != 0
           || device.number ("PluginDesc/VstPluginInfo/Preset/VstPreset/MpeEnabled", 0) != 0;
}

// Live's instrument devices [DATA: the device tags in the shipped sets]
bool isInstrumentDevice (std::string_view tag)
{
    static const std::set<std::string_view> names { "OriginalSimpler", "MultiSampler", "InstrumentGroupDevice", "DrumGroupDevice",
                                                    "Operator", "InstrumentVector", "Drift", "InstrumentMeld", "UltraAnalog", "LoungeLizard",
                                                    "StringStudio", "Collision", "Tension", "InstrumentImpulse", "MxDeviceInstrument",
                                                    "DrumSampler" };
    return names.count (tag) > 0;
}
bool isMidiEffect (std::string_view tag) { return tag.starts_with ("Midi") || tag == "MxDeviceMidiEffect"; }

// A readable name for a native device, for the report ("Eq8" → "EQ Eight" is Live's own naming; the report keeps
// the stored device name so nothing trademarked is invented)
std::string deviceName (const Element& device)
{
    auto n = device.value ("UserName");
    return n.empty() ? std::string (device.name()) : n + " (" + std::string (device.name()) + ")";
}

// The first sample part of a Simpler / Sampler as a zone
std::vector<SampleZone> zonesOf (Ctx& ctx, const Element& device, const std::string& user)
{
    std::vector<SampleZone> zones;
    for (const auto& part : device.path ("Player/MultiSampleMap/SampleParts").children ("MultiSamplePart"))
    {
        SampleZone z;
        z.path = ctx.resolveSample (part.child ("SampleRef"), user);
        if (z.path.empty())
            continue;
        z.rootKey = wholeOf (part.number ("RootKey", 60));
        z.lowKey = wholeOf (part.number ("KeyRange/Min", 0));
        z.highKey = wholeOf (part.number ("KeyRange/Max", 127));
        z.lowVelocity = wholeOf (part.number ("VelocityRange/Min", 1));
        z.highVelocity = wholeOf (part.number ("VelocityRange/Max", 127));
        z.tune = (float) (part.number ("Detune", 0) / 100.0);
        z.gain = (float) part.number ("Volume", 1);
        if (part.number ("SustainLoop/Mode", 0) != 0)
        {
            z.loopStart = wholeOf<std::int64_t> (part.number ("SustainLoop/Start", 0));
            z.loopEnd = wholeOf<std::int64_t> (part.number ("SustainLoop/End", 0));
            z.loopMode = 1;
        }
        zones.push_back (std::move (z));
    }
    return zones;
}

// Simpler's envelope (seconds from Live's ms) [DATA: Envelope/AttackTime … in the device, ms]
void applySimplerEnvelope (const Element& device, SamplerSettings& s)
{
    const auto env = device.child ("VolumeAndPan").child ("Envelope") ? device.path ("VolumeAndPan/Envelope") : device.child ("Envelope");
    if (! env)
        return;
    const auto ms = [&env] (const char* name, double fallback) { return env.number (std::string (name) + "/Manual", fallback) / 1000.0; };
    s.attack = (float) std::clamp (ms ("AttackTime", 0.1), 0.0, 2.0);
    s.decay = (float) std::max (0.0, ms ("DecayTime", 600));
    s.sustain = (float) std::clamp (env.number ("SustainLevel/Manual", 1), 0.0, 1.0);
    s.release = (float) std::clamp (ms ("ReleaseTime", 50), 0.0, 4.0);
}

bool instrumentFrom (Ctx& ctx, const Element& device, ChannelDef& channel, std::vector<DrumPad>* pads, int depth = 0);

// ---------------------------------------------------------------------------------------------------------------
// Racks (round 183c, docs/analise/REA_rodada183c.md §1–5 [DATA]): Live's Audio Effect / Instrument Racks become LYNX
// racks (a Patcher in rack mode, core/Rack.h) with their chains, zones, chain mixers, macros, variations and the macro
// mappings onto the devices LYNX keeps (plugins, nested racks, the chains' volume / pan, the chain selector). Live's own
// devices inside a chain are dropped and listed, as on a track.

// A macro mapping stored on a parameter: KeyMidi on channel 16, NoteOrController = the macro, MidiControllerRange =
// the range in the parameter's own units [DATA]. nullopt = not mapped.
struct LiveMapping
{
    int macro = 0;
    double min = 0.0, max = 1.0;
};
std::optional<LiveMapping> mappingOf (const Element& parameter)
{
    const auto key = parameter.child ("KeyMidi");
    if (! key || wholeOf (key.number ("Channel", -1)) != 16)
        return std::nullopt;
    LiveMapping m;
    m.macro = wholeOf (key.number ("NoteOrController", -1));
    if (m.macro < 0 || m.macro >= rackMacroCount)
        return std::nullopt;
    m.min = parameter.number ("MidiControllerRange/Min", 0.0);
    m.max = parameter.number ("MidiControllerRange/Max", 1.0);
    return m;
}

void mapInto (PatcherDoc& doc, const LiveMapping& m, RackMapping target, float min, float max)
{
    target.min = std::clamp (min, 0.0f, 1.0f);
    target.max = std::clamp (max, 0.0f, 1.0f);
    rack::map (doc, m.macro, target);
}

// The plugin parameters of a PluginDevice that a macro drives (VST2: ParameterId is the parameter's index [model];
// VST3 ids are not indices: listed, not mapped)
void pluginMappings (Ctx& ctx, const Element& device, PatcherDoc& doc, int node)
{
    const auto vst3 = (bool) device.path ("PluginDesc/Vst3PluginInfo");
    for (const auto& p : device.path ("ParameterList").children ("PluginFloatParameter"))
        if (const auto m = mappingOf (p.child ("ParameterValue")))
        {
            if (vst3)
            {
                ctx.note (&FlpImportReport::approximated, "Macro mapping on a VST3 parameter (not kept)");
                continue;
            }
            RackMapping target;
            target.node = node;
            target.param = wholeOf (p.number ("ParameterId", -1));
            if (target.param >= 0)
                mapInto (doc, *m, target, (float) m->min, (float) m->max);
        }
}

// (round 190ed) The envelopes on a plugin's parameters. Live keeps a VST2 parameter as 0..1 [DATA, model] and its
// ParameterId is its index [model], which LYNX's plugin parameters use too. (round 190ek) A VST3's ParameterId is the
// plugin's own ParamID and its envelope holds the parameter's plain value, between the MidiControllerRange Live saves
// for it [MEASURED in a Live 12.4 save, round 190ei: kHs Gain's "Gain" ParamID 1, range 0.0316 … 31.62, envelope points
// 0.2486 … 28.52; "mode" ParamID 414, 0 … 1; 126 unused entries ParameterId −1]. Such a parameter is carried as slot k
// = its place among the device's parameters with an id (FL's VST3 automation slots, core/FlWrapper.h, which the plugin
// host turns into the plugin's own order when it opens it: `vst3Slots` gets the ParamIDs), its value mapped linearly over
// that range (exact for 0 … 1, the usual range; another range is listed as approximate — the plugin's own curve
// between the ends is known only to the plugin). `inRack`: the host does not remap a plugin inside a rack: listed there.
void pluginAutos (Ctx& ctx, const Element& device, const std::string& plugin,
                  const std::function<void (const std::string& id, int param, float current, const std::string& name, std::function<float (double)> law)>& sink,
                  std::vector<std::int32_t>* vst3Slots = nullptr, bool inRack = false)
{
    const auto vst3 = (bool) device.path ("PluginDesc/Vst3PluginInfo");
    int slot = 0;
    for (const auto& p : device.path ("ParameterList").children ("PluginFloatParameter"))
    {
        const auto paramId = wholeOf<std::int64_t> (p.number ("ParameterId", -1));
        const auto mySlot = paramId >= 0 ? slot++ : -1;
        const auto id = targetId (p.child ("ParameterValue"));
        if (id.empty() || ctx.automated.count (id) == 0)
            continue;
        auto name = p.value ("ParameterName");
        if (! vst3)
        {
            if (paramId < 0)
                continue;
            sink (id, (int) paramId, (float) std::clamp (p.number ("ParameterValue/Manual", 0.0), 0.0, 1.0),
                  plugin + " " + (name.empty () ? "#" + std::to_string (paramId) : name), [] (double v) { return (float) std::clamp (v, 0.0, 1.0); });
            continue;
        }
        if (inRack || vst3Slots == nullptr || mySlot < 0)
        {
            ctx.note (&FlpImportReport::notReproduced, "Automation of a VST3 plugin's parameter inside a rack (" + plugin + ": LYNX maps a VST3's own parameter ids on inserts and channels)");
            ctx.explained.insert (id);
            continue;
        }
        const auto lo = p.number ("ParameterValue/MidiControllerRange/Min", 0.0), hi = p.number ("ParameterValue/MidiControllerRange/Max", 1.0);
        const auto span = std::abs (hi - lo) > 1.0e-12 ? hi - lo : 1.0;
        if (std::abs (lo) > 1.0e-6 || std::abs (hi - 1.0) > 1.0e-6)
            ctx.note (&FlpImportReport::approximated, "Automation of a VST3 parameter with its own range (" + plugin + " " + name
                                                          + ": Live's plain values mapped linearly between the range's ends)");
        if ((std::size_t) mySlot >= vst3Slots->size())
            vst3Slots->resize ((std::size_t) mySlot + 1, -1);
        (*vst3Slots)[(std::size_t) mySlot] = (std::int32_t) paramId;
        const auto law = [lo, span] (double v) { return (float) std::clamp ((v - lo) / span, 0.0, 1.0); };
        sink (id, mySlot, law (p.number ("ParameterValue/Manual", lo)), plugin + " " + (name.empty () ? "#" + std::to_string (paramId) : name), law);
    }
    // every parameter with an id keeps its slot (the host gives the slots it does not list the next free ones)
    if (vst3 && vst3Slots != nullptr && ! vst3Slots->empty())
    {
        slot = 0;
        for (const auto& p : device.path ("ParameterList").children ("PluginFloatParameter"))
            if (const auto paramId = wholeOf<std::int64_t> (p.number ("ParameterId", -1)); paramId >= 0)
            {
                if ((std::size_t) slot >= vst3Slots->size())
                    vst3Slots->resize ((std::size_t) slot + 1, -1);
                (*vst3Slots)[(std::size_t) slot++] = (std::int32_t) paramId;
            }
    }
}

// (round 190ek) The automation slots of a VST3 as FL's record 4 (u32 N + N × i32 ParamID) in its state (FL's record
// layout, which pluginOf writes), read by the plugin host to put each automation on the plugin's own parameter
void appendVst3Slots (ForeignPlugin& plugin, const std::vector<std::int32_t>& slots)
{
    if (slots.empty() || plugin.format != ForeignPlugin::Format::vst3 || plugin.state.size() < 4)
        return;
    auto put32 = [&plugin] (std::uint32_t v) { for (int k = 0; k < 4; ++k) plugin.state.push_back ((std::uint8_t) (v >> (8 * k))); };
    put32 (4);
    const auto size = (std::uint64_t) (4 + 4 * slots.size());
    for (int k = 0; k < 8; ++k)
        plugin.state.push_back ((std::uint8_t) (size >> (8 * k)));
    put32 ((std::uint32_t) slots.size());
    for (const auto id : slots)
        put32 ((std::uint32_t) id);
}

// (round 190ed) The macro of rack `doc` that drives a target `path` leads to from `depth`: the target itself when it is
// a macro of `doc`, else a free macro of `doc` (no mapping, no name of its own, not under an envelope itself) mapped
// over the target's whole range and set to the target's value (nothing moves; Rand and variations leave it alone).
// A target in a nested rack goes through a free macro of each rack on the way. −1 when no macro is free.
int bindMacro (PatcherDoc& doc, const std::vector<RackAuto>& all, const RackAuto& a, std::size_t depth)
{
    auto* r = rack::rackOf (doc);
    if (r == nullptr)
        return -1;
    if (depth == a.path.size() && a.node < 0)
        return a.param >= 0 && a.param < rackMacroCount ? a.param : -1;
    RackMapping target;
    auto value = a.current;
    if (depth == a.path.size())
    {
        target.node = a.node;
        target.param = a.param;
    }
    else
    {
        const auto n = a.path[depth];
        if (n < 0 || n >= (int) doc.nodes.size())
            return -1;
        auto& node = doc.nodes[(std::size_t) n];
        auto& inner = node.generator ? node.channel.patcher : node.effect.patcher;
        const auto k = bindMacro (inner, all, a, depth + 1);
        if (k < 0 || rack::rackOf (inner) == nullptr)
            return -1;
        target.node = n;
        target.param = k;
        value = rack::rackOf (inner)->macros[(std::size_t) k].value / 127.0f;
        r = rack::rackOf (doc);
    }
    // a second envelope reaching the same target uses the macro already bound to it
    for (int k = 0; k < rackMacroCount; ++k)
        for (const auto& m : r->macros[(std::size_t) k].mappings)
            if (m.target == RackMapping::Target::param && m.node == target.node && m.param == target.param && m.min == 0.0f && m.max == 1.0f)
                return k;
    std::set<int> reserved;
    for (const auto& other : all)
        if (other.node < 0 && other.path.size() == depth && std::equal (other.path.begin(), other.path.end(), a.path.begin()))
            reserved.insert (other.param);
    for (int k = 0; k < rackMacroCount; ++k)
    {
        auto& m = r->macros[(std::size_t) k];
        if (! m.mappings.empty() || ! m.name.empty() || reserved.count (k) != 0)
            continue;
        target.min = 0.0f;
        target.max = 1.0f;
        if (! rack::map (doc, k, target))
            return -1;
        r = rack::rackOf (doc);
        auto& bound = r->macros[(std::size_t) k];
        bound.name = a.name;
        bound.excludeFromRandom = bound.excludeFromVariations = true;
        while (r->shownMacros <= k && r->shownMacros < rackMacroCount)
            r->shownMacros = rack::moreMacros (r->shownMacros);
        rack::setMacro (doc, k, std::clamp (value, 0.0f, 1.0f) * 127.0f);
        rack::compile (doc);
        return k;
    }
    return -1;
}

// (round 190ed) A rack has its place: each envelope it collected targets the rack's macro that carries it
void placeRackAutos (Ctx& ctx, PatcherDoc& doc, const std::vector<RackAuto>& autos, const std::function<AutomationTarget (int macro)>& at,
                     bool onChannel = false)
{
    for (const auto& a : autos)
    {
        const auto k = bindMacro (doc, autos, a, 0);
        if (k < 0)
        {
            ctx.note (&FlpImportReport::notReproduced, "Automation inside a rack whose macros are all in use (" + a.name + ")");
            ctx.explained.insert (a.id);
            continue;
        }
        if (onChannel)
            ctx.channelTargets.push_back ({ a.id, Target { at (k), ValueMap::plain, a.name, a.law } });
        else
            ctx.targets[a.id] = { at (k), ValueMap::plain, a.name, a.law };
    }
}

bool rackFrom (Ctx& ctx, const Element& device, PatcherDoc& doc, int depth);

// Round 190xe (G-alsExport): the fingerprint of every translated device (EffectSlot::liveOrigin), once the import has
// made all its settings: the export writes a device back as Live saved it while the slot still has this fingerprint
void stampLiveOrigins (PatcherDoc& doc);
void stampLiveOrigins (EffectSlot& fx)
{
    if (! fx.liveOrigin.empty())
        fx.liveOrigin.fingerprint = liveOriginFingerprint (fx);
    stampLiveOrigins (fx.patcher);
}
void stampLiveOrigins (PatcherDoc& doc)
{
    for (auto& n : doc.nodes)
    {
        if (n.generator)
            stampLiveOrigins (n.channel.patcher);
        else
            stampLiveOrigins (n.effect);
    }
}
void stampLiveOrigins (Song& song)
{
    for (auto& m : song.mixer)
        for (auto& fx : m.effects)
            stampLiveOrigins (fx);
    for (auto& c : song.channels)
    {
        stampLiveOrigins (c.patcher);
        if (! c.liveOrigin.empty()) // (the instrument as the import left it: what an export writes back unchanged)
            c.liveOrigin.fingerprint = liveOriginFingerprint (c);
    }
}


// Round 192f: a Utility whose Gain a macro or an envelope moves. The Gain's stored value is then only the last one it had
// (Live's Patience demo: -240 dB under a macro at 127 = 0 dB), so the part beyond the knob's ±24 dB (parameter 6) comes from
// the range the Gain is moved over: none while its loudest point is within ±24 dB; else the knob's top is the loudest point.
// A macro over a range that reaches above +24 dB and is wider than the knob's 48 dB (Live's default: silence … +35 dB)
// cannot be right everywhere: right where the macro stands (automated: at its highest), the top never below 0 dB.
void noteEnvelope (Ctx& ctx, const Element& env)
{
    const auto id = env.path ("EnvelopeTarget/PointeeId").attr ("Value");
    ctx.automated.insert (id);
    ctx.envelopesOf[id].push_back (env);
}

// the lowest and the highest value the envelopes of a parameter give it (false = none; `stored`: what it has outside clips)
bool envelopeRange (const Ctx& ctx, const std::string& id, double stored, double& low, double& high)
{
    const auto it = id.empty() ? ctx.envelopesOf.end() : ctx.envelopesOf.find (id);
    if (it == ctx.envelopesOf.end())
        return false;
    bool any = false;
    const auto take = [&] (double v) {
        low = any ? std::min (low, v) : v;
        high = any ? std::max (high, v) : v;
        any = true;
    };
    for (const auto& env : it->second)
    {
        std::vector<std::pair<double, double>> events; // (time, value; in the set in time order)
        for (const auto& e : env.path ("Automation/Events").children ("FloatEvent"))
            events.emplace_back (numberAttr (e, "Time"), numberAttr (e, "Value"));
        const auto inClip = env.name() == "ClipEnvelope";
        if (events.empty() || (events.size() == 1 && ! inClip)) // (a single point: the parameter keeps its own setting)
            continue;
        for (std::size_t i = 0; i < events.size(); ++i)
            if (i + 1 >= events.size() || events[i + 1].first > 0.0) // (not what only plays before the song)
                take (events[i].second);
        if (inClip)
            take (stored);
    }
    return any;
}

std::optional<float> drivenUtilityWide (const Ctx& ctx, const Element& device)
{
    const auto gain = device.child ("Gain");
    if (device.name() != "StereoGain" || ! gain || device.boolean ("LegacyMode", false))
        return std::nullopt;
    double low = 0.0, high = 0.0;
    const auto automated = envelopeRange (ctx, targetId (gain), gain.number ("Manual", 1.0), low, high);
    const auto macro = ctx.rackDevice ? mappingOf (gain) : std::nullopt;
    if (! automated && ! macro)
        return std::nullopt;
    if (macro)
    {
        const auto a = std::min (macro->min, macro->max), b = std::max (macro->min, macro->max);
        low = automated ? std::min (low, a) : a;
        high = automated ? std::max (high, b) : b;
    }
    if (high <= 0.0)
        return 0.0f;
    const auto dbOf = [] (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); };
    const auto top = dbOf (high);
    if (top >= -24.0 && top <= 24.0)
        return 0.0f;
    const auto wide = std::clamp (top - 24.0, -48.0, 48.0);
    if (top < 0.0 || ! macro || dbOf (low) >= top - 48.0)
        return utilityWideValue (wide);
    // where the macro stands, and what Live plays there [ASSUMED: a macro moves the Gain along its knob's travel, as a
    // clip's modulation does (core/LiveFader.h)]
    const auto control = ctx.rackDevice.child ("MacroControls." + std::to_string (macro->macro));
    auto stands = control.number ("Manual", 0.0);
    if (double from = 0.0, to = 0.0; envelopeRange (ctx, targetId (control), stands, from, to))
        stands = to;
    const auto v = std::clamp (stands / 127.0, 0.0, 1.0);
    const auto q0 = livefader::utilityPosition (macro->min), q1 = livefader::utilityPosition (macro->max);
    const auto live = livefader::utilityGainDb (q0 + (q1 - q0) * v);
    const auto plays = [&] (double rest) {
        const auto knob = [&] (double g) { return g <= 0.0 ? 0.0 : std::clamp ((dbOf (g) - rest) / 48.0 + 0.5, 0.0, 1.0); };
        return rest + (knob (macro->min) + (knob (macro->max) - knob (macro->min)) * v - 0.5) * 48.0;
    };
    if (! std::isfinite (live) || std::abs (plays (0.0) - live) < 0.01)
        return 0.0f;
    auto from = -24.0, to = wide;
    for (int i = 0; i < 40; ++i)
        (plays ((from + to) * 0.5) < live ? from : to) = (from + to) * 0.5;
    return utilityWideValue ((from + to) * 0.5);
}

// One of Live's own audio effects as the LYNX effect in its role, settings translated (round 190bq, core/AlsDevices.h).
// The report lists the pair — under "converted" when the maths is the same, under "kept but approximated" when the
// pair is fitted — and every setting that is clamped, fitted or has no counterpart. False: not a device LYNX maps (or
// its element lacks the parameters): the caller drops and lists it as before.
bool nativeEffectFrom (Ctx& ctx, const Element& d, EffectSlot& slot, std::vector<alsdev::ParamLink>* links = nullptr, std::string* name = nullptr,
                       std::optional<alsdev::Translated::Modulator>* modulator = nullptr)
{
    alsdev::Context context;
    context.bpm = ctx.song.bpm;
    context.findFile = [&ctx] (const Element& ref) { return ctx.findFile (ref); }; // (round 190fm)
    context.utilityWide = drivenUtilityWide (ctx, d); // (round 192f)
    auto t = alsdev::effectFromLiveDevice (d, context);
    if (! t)
        return false;
    // (round 190ed) a modulation from outside the effect (Auto Filter's LFO / envelope follower): the caller places
    // its Peak Controller and link; inside a rack chain no link can be made, so it is listed
    if (t->modulator)
    {
        if (modulator != nullptr)
            *modulator = std::move (t->modulator);
        else
            t->notes.dropped.push_back (t->modulator->what + " on the cutoff inside a rack");
    }
    if (links != nullptr)
        *links = t->links;
    if (name != nullptr)
        *name = t->from;
    if (t->side.on)
    {
        const auto it = t->side.trackId >= 0 ? ctx.insertOfTrack.find (t->side.trackId) : ctx.insertOfTrack.end();
        if (it != ctx.insertOfTrack.end())
        {
            t->slot.sidechain = it->second;
            t->slot.sideTap = (EffectSlot::SideTap) t->side.tap; // (round 190zu-C: Live's Pre FX / Post FX / Post Mixer)
            if (t->side.otherTap)
                t->notes.approximated.push_back ("side-chain input taken after the source track's fader");
        }
        else
        {
            if (t->sideParam >= 0)
                t->slot.params[(std::size_t) t->sideParam] = 0.0f;
            t->notes.dropped.push_back ("side-chain input (its source is not a track of the set; the device hears its own input)");
        }
    }
    const auto pair = t->from + " -> " + t->to;
    if (t->approximate)
        ctx.note (&FlpImportReport::partialEffects, pair + " (settings fitted to LYNX's engine)");
    else
        ctx.note (&FlpImportReport::converted, pair);
    for (const auto& n : t->notes.approximated)
        ctx.note (&FlpImportReport::partialEffects, t->from + ": " + n);
    for (const auto& n : t->notes.dropped)
        ctx.note (&FlpImportReport::partialEffects, t->from + ": " + n + " (not applied)");
    slot = std::move (t->slot);
    // round 190xe (G-alsExport): the device as Live saved it, for the .als export to write it back (its fingerprint is
    // taken once the whole set is read: stampLiveOrigins)
    slot.liveOrigin.device = std::make_shared<const std::string> (alsElementXml (d));
    return true;
}

// A Live member name as words: "FormantShift" → "Formant Shift"
std::string spacedName (std::string_view tag)
{
    std::string out;
    for (std::size_t i = 0; i < tag.size(); ++i)
    {
        const auto c = tag[i];
        const auto upper = c >= 'A' && c <= 'Z';
        const auto prevLower = i > 0 && ((tag[i - 1] >= 'a' && tag[i - 1] <= 'z') || (tag[i - 1] >= '0' && tag[i - 1] <= '9'));
        if (upper && prevLower)
            out += ' ';
        out += c;
    }
    return out;
}

// One device of a rack chain → a Patcher node (−1 = dropped and listed)
int rackDeviceFrom (Ctx& ctx, const Element& d, PatcherDoc& doc, int chain, bool instrumentRack, int depth, bool* native = nullptr,
                    std::set<std::string>* mappedLinks = nullptr)
{
    const auto tag = std::string (d.name());
    PatchNode node;
    if (tag == "PluginDevice")
    {
        const auto p = pluginOf (d);
        if (! p)
            return -1;
        // in an Instrument Rack chain, the chain's instrument: a VST3 Live marks as one (DeviceType 1 [DATA]) or a VST2
        // with no audio input (NumAudioInputs 0 [DATA]), when the chain has none yet
        const auto chainNodes = rack::devices (*rack::rackOf (doc), chain);
        const auto hasInstrument = std::any_of (chainNodes.begin(), chainNodes.end(), [&doc] (int n) { return doc.nodes[(std::size_t) n].generator; });
        const auto asInstrument = instrumentRack && ! hasInstrument
                                  && (wholeOf (d.number ("PluginDesc/Vst3PluginInfo/DeviceType", 0)) == 1
                                      || ((bool) d.path ("PluginDesc/VstPluginInfo") && wholeOf (d.number ("PluginDesc/VstPluginInfo/NumAudioInputs", 2)) == 0));
        if (asInstrument)
        {
            node.generator = true;
            node.channel.instrument = InstrumentKind::plugin;
            node.channel.plugin.name = p->name;
            node.channel.plugin.foreign = *p;
            node.channel.plugin.mpe = pluginMpeOf (d);
            node.channel.name = p->name;
        }
        else
        {
            node.effect.kind = EffectKind::plugin;
            node.effect.enabled = d.boolean ("On/Manual", true);
            node.effect.plugin.name = p->name;
            node.effect.plugin.foreign = *p;
        }
        ctx.note (&FlpImportReport::converted, "Plugin: " + p->name);
        const auto n = rack::addDevice (doc, chain, std::move (node));
        if (n >= 0)
        {
            pluginMappings (ctx, d, doc, n);
            pluginAutos (
                ctx, d, p->name,
                [&ctx, n] (const std::string& id, int param, float current, const std::string& name, std::function<float (double)> law) {
                    if (ctx.rackAutos != nullptr)
                        ctx.rackAutos->push_back ({ id, {}, n, param, std::move (law), current, name });
                },
                nullptr, true);
        }
        return n;
    }
    if ((tag == "AudioEffectGroupDevice" || tag == "InstrumentGroupDevice") && depth < 8)
    {
        auto inner = rack::makeRack (tag == "InstrumentGroupDevice" ? RackDoc::Kind::instrument : RackDoc::Kind::audioEffect);
        // (round 190ed) the inner rack's automated targets: reached from here through this node
        std::vector<RackAuto> innerAutos;
        auto* const outerAutos = std::exchange (ctx.rackAutos, &innerAutos);
        const auto read = rackFrom (ctx, d, inner, depth + 1);
        ctx.rackAutos = outerAutos;
        if (! read)
            return -1;
        if (tag == "InstrumentGroupDevice")
        {
            node.generator = true;
            node.channel.instrument = InstrumentKind::patcher;
            node.channel.name = d.value ("UserName");
            node.channel.patcher = std::move (inner);
        }
        else
        {
            node.effect = makeEffectSlot (EffectKind::patcher);
            node.effect.enabled = d.boolean ("On/Manual", true);
            node.effect.patcher = std::move (inner);
        }
        node.label = d.value ("UserName");
        const auto n = rack::addDevice (doc, chain, std::move (node));
        if (n < 0)
            return -1;
        if (ctx.rackAutos != nullptr)
            for (auto& a : innerAutos)
            {
                a.path.insert (a.path.begin(), n);
                ctx.rackAutos->push_back (std::move (a));
            }
        // the inner rack's macros mapped onto the outer rack's (0…127 → 0..1) [DATA]
        for (int k = 0; k < rackMacroCount; ++k)
            if (const auto m = mappingOf (d.child ("MacroControls." + std::to_string (k))))
            {
                RackMapping target;
                target.node = n;
                target.param = k;
                mapInto (doc, *m, target, (float) (m->min / 127.0), (float) (m->max / 127.0));
            }
        return n;
    }
    if (instrumentRack && isInstrumentDevice (tag))
    {
        ChannelDef channel;
        channel.name = d.value ("UserName");
        if (instrumentFrom (ctx, d, channel, nullptr, depth + 1))
        {
            node.generator = true;
            node.channel = std::move (channel);
            // (round 192f) an instrument's transposition (Electric, Collision) is its channel's key shift (Add to key),
            // which plays on a channel only; what a chain plays is a note device in front of the instrument
            auto& misc = node.channel.misc;
            const auto semitones = misc.addToKey && node.channel.instrument != InstrumentKind::sampler ? 60 - misc.rootNote : 0;
            if (semitones != 0)
                misc.addToKey = false, misc.rootNote = 60;
            const auto n = rack::addDevice (doc, chain, std::move (node));
            if (n >= 0 && semitones != 0)
            {
                auto splitter = vfx::defaultKeyboardSplitter(); // (zone 1: the whole keyboard at full level)
                splitter.zones[0].transpose = semitones;
                vfx::State state;
                state.kind = vfx::Kind::keyboardSplitter;
                state.fl = vfx::writeKeyboardSplitter (splitter);
                PatchNode transpose;
                transpose.generator = true;
                vfx::makeChannel (transpose.channel, state.kind);
                transpose.channel.pluginState = vfx::writeState (state);
                transpose.label = (semitones > 0 ? "Transpose +" : "Transpose ") + std::to_string (semitones);
                if (rack::addDevice (doc, chain, std::move (transpose)) < 0) // (a MIDI effect: placed before the instrument)
                    ctx.note (&FlpImportReport::partialEffects, deviceName (d) + ": transposition in a rack (not applied)");
            }
            return n;
        }
        return -1;
    }
    if (isMidiEffect (tag))
    {
        ctx.note (&FlpImportReport::notReproduced, deviceName (d));
        return -1;
    }
    // (round 190bq) Live's own effects LYNX has an engine for: the LYNX effect in the chain
    std::vector<alsdev::ParamLink> links;
    std::string from;
    if (! isInstrumentDevice (tag) && nativeEffectFrom (ctx, d, node.effect, &links, &from))
    {
        node.label = d.value ("UserName");
        const auto n = rack::addDevice (doc, chain, std::move (node));
        if (n >= 0 && native != nullptr)
            *native = true;
        // (round 190ed) envelopes on its parameters: carried by a macro of the rack once the rack has its place
        if (n >= 0 && ctx.rackAutos != nullptr)
            for (const auto& l : links)
                if (const auto id = targetId (d.path (l.live)); ! id.empty() && ctx.automated.count (id) != 0)
                    ctx.rackAutos->push_back ({ id, {}, n, l.param, l.value, doc.nodes[(std::size_t) n].effect.params[(std::size_t) l.param],
                                                from + " " + spacedName (pathFileName (l.live)) });
        // (round 190cf) the rack's macros drive the LYNX effect's parameters over the range the mapping holds, each
        // end through the parameter's law (between the ends the macro moves LYNX's control in a straight line)
        if (n >= 0)
            for (const auto& l : links)
                if (const auto m = mappingOf (d.path (l.live)))
                {
                    RackMapping target;
                    target.node = n;
                    target.param = l.param;
                    mapInto (doc, *m, target, l.value (m->min), l.value (m->max));
                    if (mappedLinks != nullptr)
                        mappedLinks->insert (l.live);
                }
        if (n >= 0)
            return n;
    }
    ctx.note (&FlpImportReport::droppedEffects, deviceName (d));
    return -1;
}

RackZone zoneOf (const Element& range, RackZone fallback)
{
    if (! range)
        return fallback;
    RackZone z;
    z.lo = std::clamp (wholeOf (range.number ("Min", fallback.lo)), 0, 127);
    z.hi = std::clamp (wholeOf (range.number ("Max", fallback.hi)), z.lo, 127);
    z.fadeLo = std::clamp (wholeOf (range.number ("CrossfadeMin", z.lo)), z.lo, z.hi);
    z.fadeHi = std::clamp (wholeOf (range.number ("CrossfadeMax", z.hi)), z.fadeLo, z.hi);
    return z;
}

// A Drum Rack pad (round 190ec, docs/analise/ALS_FORMAT.md §7): DrumBranch/BranchInfo {ReceivingNote = 128 − the key, 0 = all
// notes; SendingNote = the key played; ChokeGroup 0 none, 1…16} [DATA: the shipped kits, pad names against clip notes],
// the chain's sends (MixerDevice/SendInfos/AudioBranchSendInfo {Index, Send (linear gain, −70 dB floor = off), EnabledByUser})
// and its Audio To (RoutingHelper/Routable/Target "…/DeviceIn.<d>.R<k>,ChainIn" = return chain k; "AudioOut/None" = the
// rack's output) [DATA: Drums Lesson routes all 16 pads into "a Mix Bus" that way]
void drumPadFrom (const Element& branch, RackChain& chain, std::vector<std::vector<std::pair<int, RackSend>>>& sends, std::vector<int>& audioTo)
{
    const auto receiving = wholeOf (branch.number ("BranchInfo/ReceivingNote", 128 - rack::drumFirstPad));
    chain.receive = receiving >= 1 && receiving <= 128 ? 128 - receiving : -1;
    chain.play = std::clamp (wholeOf (branch.number ("BranchInfo/SendingNote", rack::drumPlayNote)), 0, 127);
    chain.choke = std::clamp (wholeOf (branch.number ("BranchInfo/ChokeGroup", 0)), 0, rack::drumChokeGroups);
    std::vector<std::pair<int, RackSend>> mine;
    for (const auto& info : branch.path ("MixerDevice/SendInfos").children ("AudioBranchSendInfo"))
    {
        RackSend x;
        const auto level = info.number ("Send/Manual", 0.0);
        x.level = level > 0.000317 ? (float) std::clamp (level, 0.0, 1.0) : 0.0f; // (Live's floor, −70 dB, is −inf)
        x.on = info.boolean ("EnabledByUser", true);
        mine.emplace_back (wholeOf (info.number ("Index", (double) mine.size())), x);
    }
    sends.push_back (std::move (mine));
    const auto target = branch.value ("MixerDevice/RoutingHelper/Routable/Target");
    int to = -1;
    if (const auto at = target.rfind (".R"); at != std::string::npos && target.find (",ChainIn", at) != std::string::npos)
        to = std::atoi (target.c_str() + at + 2);
    audioTo.push_back (to);
}

void drumReturnsFrom (Ctx& ctx, const Element& device, PatcherDoc& doc, int depth)
{
    for (const auto& branch : device.path ("ReturnBranches").children())
    {
        auto name = branch.value ("Name/UserName");
        if (name.empty()) // (Live's EffectiveName carries the letter it shows, "a Mix Bus": LYNX adds it itself)
        {
            name = branch.value ("Name/EffectiveName");
            const auto* before = rack::rackOf (doc);
            const auto letter = rack::returnLetter (before != nullptr ? (int) before->returns.size() : 0);
            if (name == letter)
                name.clear();
            else if (name.size() > 2 && name.compare (0, 2, letter + " ") == 0)
                name = name.substr (2);
        }
        const auto k = rack::addReturn (doc, name);
        auto* r = rack::rackOf (doc);
        if (k < 0)
            return;
        auto& ret = r->returns[(std::size_t) k];
        ret.active = branch.boolean ("MixerDevice/Speaker/Manual", true);
        ret.solo = branch.boolean ("IsSoloed", false);
        ret.volume = (float) std::clamp (branch.number ("MixerDevice/Volume/Manual", 1.0), 0.0, 2.0);
        ret.pan = (float) std::clamp (branch.number ("MixerDevice/Panorama/Manual", 0.0), -1.0, 1.0);
        const auto slot = (int) r->chains.size() + k;
        for (const auto& d : branch.path ("DeviceChain/AudioToAudioDeviceChain/Devices").children())
            rackDeviceFrom (ctx, d, doc, slot, false, depth, nullptr, nullptr);
        if (mappingOf (branch.path ("MixerDevice/Volume")) || mappingOf (branch.path ("MixerDevice/Panorama")))
            ctx.note (&FlpImportReport::approximated, "Drum rack: a macro on a return chain's volume or pan (not applied)");
    }
}

// Fills a new rack document from a Live rack device (the document comes from rack::makeRack: its first chain is replaced;
// from rack::makeDrumRack for a Drum Rack)
bool rackFrom (Ctx& ctx, const Element& device, PatcherDoc& doc, int depth)
{
    struct Reading // (round 192f: the rack whose devices are being read)
    {
        Ctx& ctx;
        Element outer;
        ~Reading() { ctx.rackDevice = outer; }
    } const reading { ctx, std::exchange (ctx.rackDevice, device) };
    auto* r = rack::rackOf (doc);
    if (r == nullptr)
        return false;
    const auto instrumentRack = r->kind == RackDoc::Kind::instrument;
    std::array<std::vector<std::string>, rackMacroCount> droppedTargets;
    auto skipMidi = std::exchange (ctx.skipLeadingMidi, 0); // (round 190cf) only for the rack this call reads
    // a Drum Rack (round 190ec): its pads' Simplers play their Play note, so a Slice-mode Simpler on a pad must not move
    // the track's notes (the key shift is the track channel's own)
    const auto drum = r->drum;
    const auto keyShiftBefore = ctx.pendingKeyShift;
    std::vector<std::vector<std::pair<int, RackSend>>> drumSends; // [chain] (return index, send)
    std::vector<int> drumAudioTo;
    while (! r->chains.empty())
    {
        rack::removeChain (doc, 0);
        r = rack::rackOf (doc);
    }
    for (const auto& branch : device.path ("Branches").children())
    {
        auto name = branch.value ("Name/UserName");
        if (name.empty())
            name = branch.value ("Name/EffectiveName");
        const auto c = rack::addChain (doc, name.empty() ? "Chain" : name);
        r = rack::rackOf (doc);
        auto& chain = r->chains[(std::size_t) c];
        chain.active = branch.boolean ("MixerDevice/Speaker/Manual", true);
        chain.solo = branch.boolean ("IsSoloed", false);
        chain.volume = (float) std::clamp (branch.number ("MixerDevice/Volume/Manual", 1.0), 0.0, 2.0);
        chain.pan = (float) std::clamp (branch.number ("MixerDevice/Panorama/Manual", 0.0), -1.0, 1.0);
        chain.select = zoneOf (branch.child ("BranchSelectorRange"), RackZone { 0, 0, 0, 0 });
        chain.key = zoneOf (branch.path ("ZoneSettings/KeyRange"), RackZone {});
        chain.velocity = zoneOf (branch.path ("ZoneSettings/VelocityRange"), RackZone { 1, 127, 1, 127 });
        if (drum)
            drumPadFrom (branch, chain, drumSends, drumAudioTo);
        // the chain's devices (Live's chain kinds: AudioToAudio, MidiToAudio, MidiToMidi) [DATA]
        for (const auto* list : { "DeviceChain/AudioToAudioDeviceChain/Devices", "DeviceChain/MidiToAudioDeviceChain/Devices" })
            for (const auto& d : branch.path (list).children())
            {
                // (round 190cf) the leading MIDI effects the track's channel already took (a one-chain Instrument Rack)
                if (skipMidi > 0 && isMidiEffect (d.name()))
                {
                    --skipMidi;
                    continue;
                }
                skipMidi = 0;
                bool native = false;
                std::set<std::string> mappedLinks;
                if (rackDeviceFrom (ctx, d, doc, c, instrumentRack, depth, &native, &mappedLinks) >= 0 && ! native)
                    continue;
                // a dropped device's mapped parameters (for the macro names); on a Live device that became a LYNX effect
                // the macros drive the parameters that have a counterpart (round 190cf), the others are listed
                bool unmapped = false;
                for (const auto& parameter : d.children())
                    if (const auto m = mappingOf (parameter); m && mappedLinks.count (std::string (parameter.name())) == 0)
                    {
                        droppedTargets[(std::size_t) m->macro].push_back (spacedName (parameter.name()));
                        unmapped = true;
                    }
                if (native && unmapped)
                    ctx.note (&FlpImportReport::partialEffects, "Macro mapping onto a setting of a converted Live device that has no LYNX control (not applied)");
            }
        // macros on the chain's volume / pan (Live's linear gain and −1..1 → LYNX's 0..1 controls)
        if (const auto m = mappingOf (branch.path ("MixerDevice/Volume")))
        {
            RackMapping target;
            target.target = RackMapping::Target::chainVolume;
            target.chain = c;
            mapInto (doc, *m, target, rack::volumeValue ((float) m->min), rack::volumeValue ((float) m->max));
        }
        if (const auto m = mappingOf (branch.path ("MixerDevice/Panorama")))
        {
            RackMapping target;
            target.target = RackMapping::Target::chainPan;
            target.chain = c;
            mapInto (doc, *m, target, (float) ((m->min + 1.0) * 0.5), (float) ((m->max + 1.0) * 0.5));
        }
        r = rack::rackOf (doc);
    }
    if (drum) // the return chains, then the chains' sends and Audio To (round 190ec)
    {
        drumReturnsFrom (ctx, device, doc, depth);
        r = rack::rackOf (doc);
        for (int c = 0; c < (int) r->chains.size() && c < (int) drumSends.size(); ++c)
        {
            auto& chain = r->chains[(std::size_t) c];
            chain.sends.assign (r->returns.size(), RackSend {});
            for (const auto& [k, send] : drumSends[(std::size_t) c])
                if (k >= 0 && k < (int) r->returns.size())
                    chain.sends[(std::size_t) k] = send;
            const auto to = drumAudioTo[(std::size_t) c];
            chain.audioTo = to >= 0 && to < (int) r->returns.size() ? to : -1;
        }
        ctx.pendingKeyShift = keyShiftBefore;
        r->showPads = device.boolean ("ArePadsVisible", true);
        r->showIO = device.boolean ("IsMidiSectionVisible", false);
        r->showSends = device.boolean ("AreSendsVisible", false);
        r->showReturns = device.boolean ("IsReturnBranchesListVisible", false);
        r->padScroll = std::clamp (wholeOf (device.number ("PadScrollPosition", rack::drumDefaultScroll)), 0, rack::drumPadRows - 4);
    }
    else if (r->chains.empty())
        rack::addChain (doc);
    r = rack::rackOf (doc);
    for (int k = 0; k < rackMacroCount; ++k)
    {
        const auto n = std::to_string (k);
        auto& m = r->macros[(std::size_t) k];
        m.value = (float) std::clamp (device.number ("MacroControls." + n + "/Manual", 0.0), 0.0, 127.0);
        const auto shown = device.value ("MacroDisplayNames." + n);
        if (shown != "Macro " + std::to_string (k + 1))
            m.name = shown;
        const auto def = device.number ("MacroDefaults." + n, -1.0);
        m.defaultValue = def < 0.0 ? -1.0f : (float) std::min (def, 127.0);
        m.excludeFromRandom = device.boolean ("ExcludeMacroFromRandomization." + n, false);
        m.excludeFromVariations = device.boolean ("ExcludeMacroFromSnapshots." + n, false);
    }
    // Live names a macro that wasn't renamed after its one mapped parameter ("Macro 3" stored, "Formant Shift" shown
    // [SHOT]); when LYNX drops that device, the macro keeps the name Live showed
    for (int k = 0; k < rackMacroCount; ++k)
        if (auto& m = r->macros[(std::size_t) k]; m.name.empty() && m.mappings.empty() && droppedTargets[(std::size_t) k].size() == 1)
            m.name = droppedTargets[(std::size_t) k].front();
    r->shownMacros = std::clamp (wholeOf (device.number ("NumVisibleMacroControls", 8)), 1, rackMacroCount);
    // (round 190ed) the macros an envelope moves (0…127 → the slot's parameter k, 0..1)
    if (ctx.rackAutos != nullptr)
        for (int k = 0; k < rackMacroCount; ++k)
            if (const auto id = targetId (device.child ("MacroControls." + std::to_string (k))); ! id.empty() && ctx.automated.count (id) != 0)
                ctx.rackAutos->push_back ({ id, {}, -1, k, [] (double v) { return (float) std::clamp (v / 127.0, 0.0, 1.0); },
                                            r->macros[(std::size_t) k].value / 127.0f, rack::macroName (*r, k) });
    r->selector = (float) std::clamp (device.number ("ChainSelector/Manual", 0.0), 0.0, 127.0);
    r->selectorFiltersCtrl = device.boolean ("ChainSelectorFilterMidiCtrl", false);
    r->autoSelect = device.boolean ("IsAutoSelectEnabled", false);
    r->showMacros = device.boolean ("AreMacroControlsVisible", true);
    r->showChains = device.boolean ("IsBranchesListVisible", false);
    r->showDevices = device.boolean ("AreDevicesVisible", false);
    // the zone editor: Live keeps only whether it shows [DATA]; an Audio Effect Rack has only the Chain editor, the
    // others open on Key
    if (device.boolean ("IsRangesEditorVisible", false))
        r->zoneEditor = r->kind == RackDoc::Kind::audioEffect ? 2 : 0;
    r->showVariations = device.boolean ("AreMacroVariationsControlsVisible", false);
    for (const auto& snapshot : device.path ("MacroVariations/MacroSnapshots").children ("MacroSnapshot"))
    {
        RackVariation v;
        v.name = snapshot.value ("SnapshotName");
        for (int k = 0; k < rackMacroCount; ++k)
        {
            const auto n = std::to_string (k);
            v.has[(std::size_t) k] = snapshot.boolean ("MacroHasValue." + n, false);
            v.values[(std::size_t) k] = v.has[(std::size_t) k] ? (float) std::clamp (snapshot.number ("MacroValues." + n, 0.0), 0.0, 127.0) : -1.0f;
        }
        r->variations.push_back (std::move (v));
    }
    // the chain selector on a macro (0…127 → 0..1)
    if (const auto m = mappingOf (device.child ("ChainSelector")))
    {
        RackMapping target;
        target.target = RackMapping::Target::selector;
        mapInto (doc, *m, target, (float) (m->min / 127.0), (float) (m->max / 127.0));
    }
    // a mapped parameter follows its macro (Live drives it from the macro; its own stored value may be an old one [DATA:
    // a chain volume stored at 0 dB under a macro that puts it at −9.6 dB])
    for (int k = 0; k < rackMacroCount; ++k)
        if (! rack::rackOf (doc)->macros[(std::size_t) k].mappings.empty())
            rack::setMacro (doc, k, rack::rackOf (doc)->macros[(std::size_t) k].value);
    rack::rackOf (doc)->name = device.value ("UserName");
    rack::compile (doc);
    ctx.note (&FlpImportReport::converted, drum ? "Drum rack" : instrumentRack ? "Instrument rack" : "Audio effect rack");
    return true;
}

// Fills `channel` from a MIDI track's instrument device. Returns false for none.
bool instrumentFrom (Ctx& ctx, const Element& device, ChannelDef& channel, std::vector<DrumPad>* pads, int depth)
{
    const auto tag = std::string (device.name());
    if (tag == "PluginDevice")
    {
        if (const auto p = pluginOf (device))
        {
            channel.instrument = InstrumentKind::plugin;
            channel.plugin.name = p->name;
            channel.plugin.foreign = *p;
            channel.plugin.mpe = pluginMpeOf (device);
            ctx.note (&FlpImportReport::converted, "Plugin: " + p->name);
            // (round 190ed) envelopes on the plugin's parameters (the track's own instrument only)
            if (depth == 0 && ! ctx.inDrumPad)
            {
                std::vector<std::int32_t> slots;
                pluginAutos (
                    ctx, device, p->name,
                    [&ctx] (const std::string& id, int param, float, const std::string& name, std::function<float (double)> law) {
                        ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, param }, ValueMap::plain, name, std::move (law) } });
                    },
                    &slots);
                appendVst3Slots (channel.plugin.foreign, slots); // (round 190ek)
            }
            return true;
        }
        return false;
    }
    if (tag == "OriginalSimpler" || tag == "MultiSampler")
    {
        auto zones = zonesOf (ctx, device, channel.name);
        if (zones.empty())
        {
            ctx.note (&FlpImportReport::unsupported, deviceName (device) + " (sample missing)");
            return false;
        }
        channel.instrument = InstrumentKind::sampler;
        // (round 190bq) a Simpler loops by its own Loop switch in Classic mode (SustainLoop is the Sampler's); a looped
        // sample stays a zone, which holds the loop points
        const auto simpler = tag == "OriginalSimpler" && (bool) device.path ("Globals/PlaybackMode");
        const auto simplerLoop = simpler && wholeOf (device.number ("Globals/PlaybackMode", 0)) == 0
                                 && device.boolean ("Player/LoopModulators/LoopOn/Manual", false);
        if (simpler)
            for (auto& zone : zones)
                zone.loopMode = 0;
        const auto firstPath = zones.front().path;
        const auto& z = zones.front();
        if (! simplerLoop && zones.size() == 1 && z.lowKey == 0 && z.highKey == 127 && z.lowVelocity <= 1 && z.highVelocity == 127 && std::abs (60 - z.rootKey) <= 24)
        {
            channel.samplePath = z.path;
            channel.sampler.pitch = (float) (60 - z.rootKey) + z.tune;
            channel.sampler.gainDb = z.gain > 0.0f ? 20.0f * std::log10 (z.gain) : -24.0f;
        }
        else
        {
            channel.samplePath = z.path;
            channel.zones = std::move (zones);
        }
        applySimplerEnvelope (device, channel.sampler);
        // one-shot (Player/PlaybackMode 1 [DATA name]): the whole sample plays (release 0 = one-shot in LYNX)
        if (wholeOf (device.number ("Globals/PlaybackMode", 0)) == 1)
            channel.sampler.release = 0.0f;
        // (round 190bq) the rest of a Simpler: transpose, volume, pan, filter, envelopes, LFO, voices, glide, one-shot
        // fades, slices, region, loop, warp (core/AlsDevices.h); what LYNX's Sampler lacks goes to the report
        if (simpler)
        {
            alsdev::Notes notes;
            const auto seconds = ctx.options.common.sampleSeconds ? ctx.options.common.sampleSeconds (firstPath) : 0.0;
            const auto r = alsdev::applySimpler (device, channel, ctx.song.bpm, seconds, notes);
            if (r.loop && ! channel.zones.empty())
                for (auto& zone : channel.zones)
                {
                    zone.loopStart = r.loopStart;
                    zone.loopEnd = r.loopEnd;
                    zone.loopMode = 1;
                }
            if (ctx.inDrumPad)
                ctx.note (&FlpImportReport::approximated, "Drum rack pad: Simpler settings other than sample, tuning, level and pan (not applied)");
            else
            {
                ctx.pendingKeyShift = r.keyShift;
                // (round 190ed) envelopes on the filter's frequency (Hz, the same law) and resonance (as the import
                // reads it) move the Sampler's Cutoff / Resonance knobs
                const auto filter = device.path ("Filter/Slot/Value/SimplerFilter");
                if (depth == 0 && device.boolean ("Filter/IsOn/Manual", false) && filter)
                {
                    if (const auto id = targetId (filter.child ("Freq")); ! id.empty() && ctx.automated.count (id) != 0)
                        ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, samplerparam::cutoff }, ValueMap::plain,
                                                                     "Simpler Filter Freq", [] (double hz) { return samplerparam::toValue (samplerparam::cutoff, (float) std::clamp (hz, 20.0, 20000.0)); } } });
                    if (const auto id = targetId (filter.child ("Res")); ! id.empty() && ctx.automated.count (id) != 0)
                        ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, samplerparam::resonance }, ValueMap::plain,
                                                                     "Simpler Filter Res", [] (double r) { return samplerparam::toValue (samplerparam::resonance, (float) std::clamp (r, 0.0, 1.0)); } } });
                }
                for (const auto& n : notes.approximated)
                    ctx.note (&FlpImportReport::approximated, "Simpler: " + n);
                for (const auto& n : notes.dropped)
                    ctx.note (&FlpImportReport::approximated, "Simpler: " + n + " (not applied)");
            }
        }
        ctx.note (&FlpImportReport::converted, tag == "OriginalSimpler" ? "Simpler" : "Sampler");
        return true;
    }
    if (tag == "DrumGroupDevice" && depth < 8 && ! ctx.options.drumPadsAsChannels) // (round 190ec: a LYNX Drum Rack)
    {
        auto doc = rack::makeDrumRack();
        if (rackFrom (ctx, device, doc, depth))
        {
            channel.instrument = InstrumentKind::patcher;
            channel.patcher = std::move (doc);
            return true;
        }
        return false;
    }
    if (tag == "DrumGroupDevice" && pads != nullptr)
    {
        for (const auto& branch : device.path ("Branches").children ("DrumBranch"))
        {
            DrumPad pad;
            pad.name = branch.value ("Name/UserName");
            if (pad.name.empty())
                pad.name = branch.value ("Name/EffectiveName");
            // BranchInfo/ReceivingNote = 128 − the pad's MIDI key [DATA: 92 ↔ C1 (36) in the drum lesson set]
            pad.key = 128 - std::clamp (wholeOf (branch.number ("BranchInfo/ReceivingNote", 92)), -1024, 1024); // (limited: no number of a damaged file leaves int)
            pad.cutGroup = wholeOf (branch.number ("BranchInfo/ChokeGroup", 0));
            pad.cutBy = pad.cutGroup;
            for (const auto& inner : branch.path ("DeviceChain/MidiToAudioDeviceChain/Devices").children())
            {
                ChannelDef sub;
                sub.name = pad.name;
                const auto wasPad = ctx.inDrumPad;
                ctx.inDrumPad = true;
                const auto made = instrumentFrom (ctx, inner, sub, nullptr, depth + 1);
                ctx.inDrumPad = wasPad;
                if (made && sub.instrument == InstrumentKind::sampler)
                {
                    // (round 190bq) the pad's Simpler volume and pan ride on the pad's layers and pan
                    const auto level = std::pow (10.0f, sub.sampler.gainDb / 20.0f);
                    if (sub.zones.empty())
                    {
                        SampleZone z;
                        z.path = sub.samplePath;
                        z.tune = sub.sampler.pitch; // (played at its own pitch on the pad's key)
                        z.gain = level;
                        pad.layers.push_back (z);
                    }
                    else
                    {
                        pad.layers = sub.zones;
                        for (auto& layer : pad.layers)
                        {
                            layer.gain *= level;
                            layer.tune += sub.sampler.pitch;
                        }
                    }
                    pad.pan = sub.pan;
                    break;
                }
            }
            pad.gain = (float) branch.number ("MixerDevice/Volume/Manual", 1);
            pad.pan = (float) std::clamp ((double) pad.pan + branch.number ("MixerDevice/Panorama/Manual", 0), -1.0, 1.0);
            if (! pad.layers.empty())
                pads->push_back (std::move (pad));
        }
        if (pads->empty())
            return false;
        channel.instrument = InstrumentKind::sampler;
        channel.samplePath = pads->front().layers.front().path;
        ctx.note (&FlpImportReport::converted, "Drum rack");
        return true;
    }
    if (tag == "InstrumentGroupDevice" && depth < 8) // (round 183c: a LYNX Instrument Rack)
    {
        auto doc = rack::makeRack (RackDoc::Kind::instrument);
        // (round 190ed) the envelopes inside the rack and on its macros (the track's own instrument only): the channel's
        // macro parameters
        std::vector<RackAuto> autos;
        auto* const saved = std::exchange (ctx.rackAutos, depth == 0 && ! ctx.inDrumPad ? &autos : nullptr);
        const auto read = rackFrom (ctx, device, doc, depth);
        ctx.rackAutos = saved;
        if (read)
        {
            channel.instrument = InstrumentKind::patcher;
            channel.patcher = std::move (doc);
            placeRackAutos (ctx, channel.patcher, autos, [] (int k) { return AutomationTarget { AutomationTargetKind::channelParam, -1, 0, k }; }, true);
            return true;
        }
        return false;
    }
    if (tag == "DrumGroupDevice" && depth < 8)
    {
        // a Drum Rack without pads (nested): its first chain's instrument
        for (const auto& branch : device.path ("Branches").children())
            for (const auto& inner : branch.path ("DeviceChain/MidiToAudioDeviceChain/Devices").children())
                if (isInstrumentDevice (inner.name()) || inner.name() == "PluginDevice")
                    if (instrumentFrom (ctx, inner, channel, nullptr, depth + 1))
                    {
                        ctx.note (&FlpImportReport::approximated, "Instrument rack (first chain)");
                        return true;
                    }
        return false;
    }
    // (round 190hs) Operator: Tetra, LYNX's own FM synth, with Operator's values as they are (core/AlsDevicesFm.cpp)
    if (tag == "Operator")
    {
        alsdev::Notes notes;
        ChannelDef fm = channel;
        if (alsdev::operatorToTetra (device, fm, notes))
        {
            channel = std::move (fm);
            if (depth == 0 && ! ctx.inDrumPad) // (round 190xe: the export writes Live's own device back)
                channel.liveOrigin.device = std::make_shared<const std::string> (alsElementXml (device));
            ctx.note (&FlpImportReport::converted, "Operator -> Tetra (LYNX's FM synth)");
            for (const auto& n : notes.approximated)
                ctx.note (&FlpImportReport::partialEffects, "Operator: " + n);
            for (const auto& n : notes.dropped)
                ctx.note (&FlpImportReport::partialEffects, "Operator: " + n + " (not applied)");
            // round 191h-A (G-alsImport 5f37f9): envelopes on Operator's parameters move Tetra's (Tetra keeps Operator's
            // units: the 0..1 automation value is (v − low) / span, as Meld's on Braid)
            if (depth == 0 && ! ctx.inDrumPad)
                for (const auto& link : alsdev::instrumentValueLinks (device))
                {
                    const auto id = device.path (link.path).path ("AutomationTarget").attr ("Id");
                    if (id.empty() || ctx.automated.count (id) == 0 || link.index < 0 || link.index >= (int) tetraEngineParams().size())
                        continue;
                    const auto& ep = tetraEngineParams()[(std::size_t) link.index];
                    const auto lo = (double) ep.low, span = std::max (1.0e-9, (double) (ep.high - ep.low));
                    ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, link.index }, ValueMap::plain,
                                                                 "Operator " + ep.name,
                                                                 [lo, span] (double v) { return (float) std::clamp ((v - lo) / span, 0.0, 1.0); } } });
                }
            return true;
        }
    }
    // (round 190ja) Wavetable: Helix, LYNX's own wavetable synth, with Wavetable's values as they are; Live's tables map
    // onto LYNX's own (core/AlsDevicesWt.cpp)
    if (tag == "InstrumentVector")
    {
        alsdev::Notes notes;
        ChannelDef wt = channel;
        if (alsdev::wavetableToHelix (device, wt, notes))
        {
            channel = std::move (wt);
            ctx.note (&FlpImportReport::converted, "Wavetable -> Helix (LYNX's wavetable synth)");
            for (const auto& n : notes.approximated)
                ctx.note (&FlpImportReport::partialEffects, "Wavetable: " + n);
            for (const auto& n : notes.dropped)
                ctx.note (&FlpImportReport::partialEffects, "Wavetable: " + n + " (not applied)");
            // round 191h-A (G-alsImport 5f37f9): envelopes on Wavetable's parameters move Helix's (Helix keeps Wavetable's
            // units: (v − low) / span)
            if (depth == 0 && ! ctx.inDrumPad)
            {
                const auto& names = alsdev::helixLiveNames();
                const auto& params = helixEngineParams();
                for (int i = 0; i < (int) names.size() && i < (int) params.size(); ++i)
                {
                    const auto id = device.path (names[(std::size_t) i]).path ("AutomationTarget").attr ("Id");
                    if (id.empty() || ctx.automated.count (id) == 0)
                        continue;
                    const auto& ep = params[(std::size_t) i];
                    const auto lo = (double) ep.low, span = std::max (1.0e-9, (double) (ep.high - ep.low));
                    ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, ep.index }, ValueMap::plain,
                                                                 "Wavetable " + ep.name,
                                                                 [lo, span] (double v) { return (float) std::clamp ((v - lo) / span, 0.0, 1.0); } } });
                }
            }
            return true;
        }
    }
    // (round 190ko) Meld: Braid, LYNX's own two-engine macro synth, with Meld's values as they are (core/AlsDevicesLot6.cpp);
    // envelopes on its parameters move Braid's (Live's units are Braid's: the 0..1 automation value is (v − low) / span)
    if (tag == "InstrumentMeld")
    {
        alsdev::Notes notes;
        ChannelDef meld = channel;
        if (alsdev::meldToBraid (device, meld, notes))
        {
            channel = std::move (meld);
            if (depth == 0 && ! ctx.inDrumPad) // (round 190xe: the export writes Live's own device back)
                channel.liveOrigin.device = std::make_shared<const std::string> (alsElementXml (device));
            ctx.note (&FlpImportReport::converted, "Meld -> Braid (LYNX's two-engine synth)");
            for (const auto& n : notes.approximated)
                ctx.note (&FlpImportReport::partialEffects, "Meld: " + n);
            for (const auto& n : notes.dropped)
                ctx.note (&FlpImportReport::partialEffects, "Meld: " + n + " (not applied)");
            if (depth == 0 && ! ctx.inDrumPad)
                for (const auto& [id, param] : alsdev::braidAutomatable (device))
                {
                    if (ctx.automated.count (id) == 0)
                        continue;
                    const auto& ep = braidEngineParams()[(std::size_t) param];
                    const auto lo = (double) ep.low, span = (double) (ep.high - ep.low);
                    ctx.channelTargets.push_back ({ id, Target { AutomationTarget { AutomationTargetKind::channelParam, -1, 0, param }, ValueMap::plain,
                                                                 "Meld " + ep.name,
                                                                 [lo, span] (double v) { return (float) std::clamp ((v - lo) / span, 0.0, 1.0); } } });
                }
            return true;
        }
    }
    // (round 190ed) Drift: the built-in synth with its oscillators, filter and amp envelope (core/AlsDevices.h); the
    // report lists the pair as fitted and what has no place
    if (tag == "Drift")
    {
        alsdev::Notes notes;
        ChannelDef synth = channel;
        if (alsdev::driftToSynth (device, synth, ctx.song.bpm, notes))
        {
            channel = std::move (synth);
            ctx.note (&FlpImportReport::partialEffects, tag + " -> built-in synth (settings fitted to LYNX's engine)");
            for (const auto& n : notes.approximated)
                ctx.note (&FlpImportReport::partialEffects, tag + ": " + n);
            for (const auto& n : notes.dropped)
                ctx.note (&FlpImportReport::partialEffects, tag + ": " + n + " (not applied)");
            return true;
        }
    }
    // (round 191h-A, G-alsImport fa1194) Analog, Collision (its struck bars), Electric: the nearest LYNX instrument, no
    // engine of their own (core/AlsDevicesLot8.cpp); the report lists the pair as fitted and what has no place
    if (tag == "UltraAnalog" || tag == "Collision" || tag == "LoungeLizard")
    {
        alsdev::Notes notes;
        ChannelDef c = channel;
        const auto from = tag == "UltraAnalog" ? std::string ("Analog") : tag == "Collision" ? std::string ("Collision") : std::string ("Electric");
        const auto ok = tag == "UltraAnalog" ? alsdev::analogToSynth (device, c, ctx.song.bpm, notes)
                        : tag == "Collision"  ? alsdev::collisionToLynxModel (device, c, notes)
                                              : alsdev::electricToLynxModel (device, c, notes);
        if (ok)
        {
            channel = std::move (c);
            ctx.note (&FlpImportReport::partialEffects, from + (channel.instrument == InstrumentKind::lynxModel ? " -> LYNX Model" : " -> built-in synth")
                                                            + " (settings fitted to LYNX's engine)");
            for (const auto& n : notes.approximated)
                ctx.note (&FlpImportReport::partialEffects, from + ": " + n);
            for (const auto& n : notes.dropped)
                ctx.note (&FlpImportReport::partialEffects, from + ": " + n + " (not applied)");
            // (round 192f) the transposition is a fixed value here: say so when the set moves it
            for (const auto* path : { "KeyboardTranspose", "Resonator1/Transpose", "Resonator2/Transpose" })
                if (const auto transpose = device.path (path); transpose && (mappingOf (transpose) || ctx.automated.count (targetId (transpose)) != 0))
                    ctx.note (&FlpImportReport::partialEffects, from + ": a macro or an envelope on its transposition (not applied: the saved value plays)");
            return true;
        }
    }
    // Live's synths: no LYNX equivalent; the channel keeps a built-in synth, as for an unknown FL generator
    ctx.note (&FlpImportReport::unsupported, deviceName (device));
    return false;
}

bool midiEffectFrom (Ctx& ctx, const Element& d, ChannelDef& channel, std::vector<alsdev::NoteEffect>& effects);

// (round 190kk) whether an envelope moves one of the rack's macros (each such envelope is then listed by the caller's
// line, not again as an unknown target)
bool rackMacroAutomated (Ctx& ctx, const Element& rack)
{
    bool any = false;
    for (int k = 0; k < rackMacroCount; ++k)
        if (const auto id = targetId (rack.child ("MacroControls." + std::to_string (k))); ! id.empty() && ctx.automated.count (id) != 0)
        {
            ctx.explained.insert (id);
            any = true;
        }
    return any;
}

// (round 190kk) Live's MIDI Effect Rack in front of the instrument (core/AlsDevices.h midiRackNotes). False = a device
// inside has no counterpart: the caller lists the rack as unsupported, as before (with the device that stopped it).
bool midiRackFrom (Ctx& ctx, const Element& d, ChannelDef& channel, std::vector<alsdev::NoteEffect>& effects)
{
    const auto chains = d.path ("Branches").children().size();
    if (! d.boolean ("On/Manual", true))
    {
        ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack (switched off in the set: its notes pass unchanged)");
        return true;
    }
    if (alsdev::midiRackIsPlain (d))
    {
        // the devices one by one, under the rack's macros; all or nothing (a failed device leaves the earlier ones taken)
        const auto macros = alsdev::rackMacroValues (d);
        const auto outer = std::exchange (ctx.midiMacros, &macros);
        const auto arpBefore = channel.arp;
        const auto effectsBefore = effects.size();
        bool ok = true;
        std::string stopped;
        for (const auto& inner : d.path ("Branches").children().front().path ("DeviceChain/MidiToMidiDeviceChain/Devices").children())
            if (! midiEffectFrom (ctx, inner, channel, effects))
            {
                ok = false;
                stopped = deviceName (inner);
                break;
            }
        ctx.midiMacros = outer;
        if (! ok)
        {
            channel.arp = arpBefore;
            effects.resize (effectsBefore);
            ctx.note (&FlpImportReport::notReproduced, "MIDI Effect Rack: " + stopped + " inside (no LYNX counterpart)");
            return false;
        }
        ctx.note (&FlpImportReport::converted, "MIDI Effect Rack (one chain) -> its devices in front of the instrument");
        if (rackMacroAutomated (ctx, d))
            ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack: macro automation (the devices keep the macros' values in the set)");
        return true;
    }
    if (channel.arp.enabled())
    {
        // behind an arpeggiator the rack's split would see the arpeggiated notes
        ctx.note (&FlpImportReport::notReproduced, "MIDI Effect Rack (" + std::to_string (chains) + " chains) behind an Arpeggiator");
        return false;
    }
    alsdev::Context context;
    context.bpm = ctx.song.bpm;
    context.macros = ctx.midiMacros;
    alsdev::Notes notes;
    std::string stopped;
    auto e = alsdev::midiRackNotes (d, context, notes, stopped);
    if (! e)
    {
        ctx.note (&FlpImportReport::notReproduced, "MIDI Effect Rack (" + std::to_string (chains) + " chains): " + stopped
                                                     + " inside cannot be written into notes");
        return false;
    }
    effects.push_back (std::move (*e));
    ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack (" + std::to_string (chains)
                                                  + " chains): its chains, zones and macro values written into the notes of the track's clips; notes played live are not changed");
    if (rackMacroAutomated (ctx, d))
        ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack: macro automation (the notes keep the macros' values in the set)");
    for (const auto& n : notes.approximated)
        ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack: " + n);
    for (const auto& n : notes.dropped)
        ctx.note (&FlpImportReport::approximated, "MIDI Effect Rack: " + n + " (not applied)");
    return true;
}

// One of Live's MIDI effects in front of a track's instrument (round 190cf, core/AlsDevices.h): the Arpeggiator becomes
// the channel's arpeggiator; Pitch, Velocity, Chord and Note Length are written into the notes of the track's clips
// (LYNX has no live note processor inside a channel for them), in the chain's order. False = no counterpart, or a
// setting that cannot be kept: the caller lists the device as unsupported, as before.
bool midiEffectFrom (Ctx& ctx, const Element& d, ChannelDef& channel, std::vector<alsdev::NoteEffect>& effects)
{
    const auto tag = d.name();
    // (round 190kk) a MIDI Effect Rack: one chain over every note = its devices one by one, as on the track (an
    // Arpeggiator inside becomes the channel's); split / layered chains = the whole rack written into the notes
    if (tag == "MidiEffectGroupDevice")
        return midiRackFrom (ctx, d, channel, effects);
    if (tag != "MidiArpeggiator" && tag != "MidiPitcher" && tag != "MidiVelocity" && tag != "MidiChord" && tag != "MidiNoteLength")
        return false;
    alsdev::Context context;
    context.bpm = ctx.song.bpm;
    context.macros = ctx.midiMacros;
    alsdev::Notes notes;
    std::string name;
    if (tag == "MidiArpeggiator")
    {
        ArpSettings arp;
        if (channel.arp.enabled() || ! alsdev::arpeggiatorToArp (d, context, arp, notes))
            return false;
        name = "Arpeggiator";
        if (! d.boolean ("On/Manual", true))
        {
            ctx.note (&FlpImportReport::approximated, name + " (switched off in the set: left out)");
            return true;
        }
        channel.arp = arp;
        ctx.note (&FlpImportReport::converted, "Arpeggiator -> channel arpeggiator");
    }
    else if (tag == "MidiVelocity" && channel.engineRev >= 32 && ! channel.velocityFx.on && ctx.velocitySlotAt < 0)
    {
        // Round 191k-7 (B-LiveMidiVelocity, ChannelDef::engineRev 32): the channel's Velocity slot plays Live's device
        // live (core/VelocityFx.h): Drive, Compand, Random, Gate and the release velocity as Live's
        alsdev::Notes baked;
        ctx.velocitySlotBaked = alsdev::noteEffectFromLiveDevice (d, context, baked);
        ctx.velocitySlotAt = (int) effects.size();
        const auto mv = [&] (const char* key, double fallback) { return alsdev::liveValue (d, key, fallback, context); };
        auto& v = channel.velocityFx;
        v.on = true;
        v.enabled = d.boolean ("On/Manual", true);
        v.drive = (float) std::clamp (mv ("Drive", 0.0), -1.0, 1.0);
        v.compand = (float) std::clamp (mv ("Compand", 0.0), -1.0, 1.0);
        v.random = (float) std::clamp (mv ("Random", 0.0), 0.0, 64.0);
        v.outHi = std::clamp ((int) std::lround (mv ("MaxOut", 127)), 1, 127);
        v.outLow = std::clamp ((int) std::lround (mv ("MinOut", 1)), 1, 127);
        v.range = std::clamp ((int) std::lround (mv ("Range", 127)), 0, 127);
        v.lowest = std::clamp ((int) std::lround (mv ("Lowest", 1)), 0, 127);
        v.mode = std::clamp ((int) std::lround (mv ("Mode", 0)), 0, 2);
        v.operation = std::clamp ((int) std::lround (mv ("Operation", 0)), 0, 2);
        name = "Velocity";
        ctx.note (&FlpImportReport::converted, v.enabled ? "Velocity (MIDI effect) -> the channel's Velocity slot"
                                                         : "Velocity (MIDI effect, switched off in the set) -> the channel's Velocity slot, off");
        if (channel.arp.enabled() && v.random > 0.0f)
            ctx.note (&FlpImportReport::approximated, "Velocity: Random draws once per held key in front of the arpeggiator (Live: once per arpeggiated note)");
    }
    else
    {
        const auto e = alsdev::noteEffectFromLiveDevice (d, context, notes);
        // behind an arpeggiator only what gives the same notes either way round can be written into the clips
        if (! e || (channel.arp.enabled() && (e->kind == alsdev::NoteEffect::Kind::chord || e->kind == alsdev::NoteEffect::Kind::length)))
            return false;
        name = e->name;
        if (! d.boolean ("On/Manual", true))
        {
            ctx.note (&FlpImportReport::approximated, name + " (switched off in the set: left out)");
            return true;
        }
        effects.push_back (*e);
        ctx.note (&FlpImportReport::approximated, name + " (MIDI effect): written into the notes of the track's clips; notes played live are not changed");
    }
    for (const auto& n : notes.approximated)
        ctx.note (&FlpImportReport::approximated, name + ": " + n);
    for (const auto& n : notes.dropped)
        ctx.note (&FlpImportReport::approximated, name + ": " + n + " (not applied)");
    return true;
}

// (round 190ed) The Peak Controller of a translated effect's modulation (core/AlsDevices.h Translated::Modulator): in
// front of the effect on its insert, or (a side-chain envelope follower) at the end of the source track's insert once
// every track is read; the link is made then (finishLinks)
void placeModulator (Ctx& ctx, const Element& d, MixerTrack& insert, int track, alsdev::Translated::Modulator& mod, std::vector<alsdev::ParamLink>& links,
                     const std::string& from)
{
    // the parameter the link moves keeps no envelope of its own (the link would fight it)
    for (auto it = links.begin(); it != links.end(); ++it)
        if (it->param == mod.param)
        {
            if (const auto id = targetId (d.path (it->live)); ! id.empty() && ctx.automated.count (id) != 0)
            {
                ctx.note (&FlpImportReport::partialEffects, from + ": automation of the cutoff under its " + mod.what + " (the link moves the cutoff; not carried)");
                ctx.explained.insert (id);
            }
            links.erase (it);
            break;
        }
    Ctx::PendingLink link;
    link.controller = std::move (mod.controller);
    link.targetTrack = track;
    link.param = mod.param;
    link.curve = std::move (mod.curve);
    link.notes = std::move (mod.notes);
    link.from = from;
    link.what = mod.what;
    if (mod.sideTrackId >= 0)
        if (const auto it = ctx.insertOfTrack.find (mod.sideTrackId); it != ctx.insertOfTrack.end())
        {
            link.sourceInsert = it->second;
            link.notes.push_back ("envelope follower on the side-chain source: its Peak Controller sits at the end of that track's insert");
            ctx.pendingLinks.push_back (std::move (link));
            return;
        }
    if (mod.sideTrackId >= 0 || mod.sideOther)
        link.notes.push_back ("side-chain input of the envelope follower (its source is not a track of the set; the follower hears the effect's input)");
    if (insert.effects.size() + 2 > (std::size_t) maxEffectSlots)
    {
        ctx.note (&FlpImportReport::partialEffects, from + ": " + mod.what + " on the cutoff (no free effect slot for its Peak Controller) (not applied)");
        return;
    }
    insert.effects.push_back (std::move (link.controller));
    link.sourceInsert = track;
    link.sourceSlot = (int) insert.effects.size() - 1;
    ctx.pendingLinks.push_back (std::move (link));
}

// (round 190ed) Every track is read: the side-chain controllers go to the end of their source inserts and each link is made
void finishLinks (Ctx& ctx)
{
    auto& song = ctx.song;
    for (auto& link : ctx.pendingLinks)
    {
        if (link.targetSlot < 0 || link.sourceInsert < 0 || link.sourceInsert >= (int) song.mixer.size())
            continue;
        if (link.sourceSlot < 0)
        {
            auto& source = song.mixer[(std::size_t) link.sourceInsert];
            if (source.effects.size() >= (std::size_t) maxEffectSlots)
            {
                ctx.note (&FlpImportReport::partialEffects, link.from + ": " + link.what + " on the cutoff (no free effect slot on the side-chain source) (not applied)");
                continue;
            }
            source.effects.push_back (std::move (link.controller));
            link.sourceSlot = (int) source.effects.size() - 1;
        }
        Automation a;
        a.name = song.mixer[(std::size_t) link.targetTrack].name + " " + link.from + " cutoff (" + link.what + ")";
        a.target = { AutomationTargetKind::effectParam, link.targetTrack, link.targetSlot, link.param };
        a.source.track = link.sourceInsert;
        a.source.slot = link.sourceSlot;
        a.source.output = 0; // peak + LFO
        a.curve = link.curve;
        song.automations.push_back (std::move (a));
        ctx.note (&FlpImportReport::partialEffects, link.from + " " + link.what + " -> Peak Controller linked to the Filter's cutoff");
        for (const auto& n : link.notes)
            ctx.note (&FlpImportReport::partialEffects, link.from + ": " + n);
    }
    ctx.pendingLinks.clear();
}

// Audio effects of a track (after its instrument): plugins carried over, the rest listed
// Issue #193 (round als190ka): a device's on / off switch under an envelope [DATA: Device/On{Manual, AutomationTarget},
// BoolEvents]. Live's bypass passes the dry signal, which is LYNX's slot mix at 0: the envelope moves the slot's mix
// between 0 (off) and the slot's own mix (on). A device that is off in the set but switched on by its envelope gets its
// slot switched on (the envelope's first value keeps it silent until then).
void deviceOnTarget (Ctx& ctx, const Element& d, MixerTrack& insert, int slot)
{
    const auto id = targetId (d.child ("On"));
    if (id.empty() || ctx.automated.count (id) == 0 || slot < 0 || slot >= (int) insert.effects.size())
        return;
    auto& fx = insert.effects[(std::size_t) slot];
    fx.enabled = true;
    const auto mix = fx.mix;
    const auto track = (int) (&insert - ctx.song.mixer.data());
    ctx.targets[id] = { AutomationTarget { AutomationTargetKind::effectMix, track, slot, 0 }, ValueMap::plain, deviceName (d) + " On",
                        [mix] (double v) { return v > 0.5 ? mix : 0.0f; } };
}

void effectsFrom (Ctx& ctx, const std::vector<Element>& devices, MixerTrack& insert)
{
    for (const auto& d : devices)
    {
        const auto tag = d.name();
        if (tag == "PluginDevice")
        {
            if (const auto p = pluginOf (d); p && insert.effects.size() < (std::size_t) maxEffectSlots)
            {
                EffectSlot slot;
                slot.kind = EffectKind::plugin;
                slot.enabled = d.boolean ("On/Manual", true);
                slot.plugin.name = p->name;
                slot.plugin.foreign = *p;
                slot.title = d.value ("UserName"); // (round 190vt, QW-L1: Live's Rename Device = the slot's own name)
                insert.effects.push_back (std::move (slot));
                ctx.note (&FlpImportReport::converted, "Plugin: " + p->name);
                // (round 190ed) envelopes on the plugin's parameters
                const auto track = (int) (&insert - ctx.song.mixer.data()), at = (int) insert.effects.size() - 1;
                std::vector<std::int32_t> slots;
                pluginAutos (
                    ctx, d, p->name,
                    [&ctx, track, at] (const std::string& id, int param, float, const std::string& name, std::function<float (double)> law) {
                        ctx.targets[id] = { AutomationTarget { AutomationTargetKind::effectParam, track, at, param }, ValueMap::plain, name, std::move (law) };
                    },
                    &slots);
                appendVst3Slots (insert.effects.back().plugin.foreign, slots); // (round 190ek)
                deviceOnTarget (ctx, d, insert, at);
            }
            continue;
        }
        if (tag == "AudioEffectGroupDevice" && insert.effects.size() < (std::size_t) maxEffectSlots) // (round 183c)
        {
            auto slot = rack::makeRackSlot (RackDoc::Kind::audioEffect);
            slot.enabled = d.boolean ("On/Manual", true);
            // (round 190ed) the envelopes inside the rack and on its macros: the slot's macro parameters
            std::vector<RackAuto> autos;
            auto* const saved = std::exchange (ctx.rackAutos, &autos);
            const auto read = rackFrom (ctx, d, slot.patcher, 0);
            ctx.rackAutos = saved;
            if (read)
            {
                insert.effects.push_back (std::move (slot)); // (a rack's UserName is its rack's name: rackFrom)
                const auto track = (int) (&insert - ctx.song.mixer.data()), at = (int) insert.effects.size() - 1;
                placeRackAutos (ctx, insert.effects.back().patcher, autos, [track, at] (int k) {
                    return AutomationTarget { AutomationTargetKind::effectParam, track, at, k };
                });
                deviceOnTarget (ctx, d, insert, at);
            }
            continue;
        }
        if (isMidiEffect (tag))
        {
            ctx.note (&FlpImportReport::notReproduced, deviceName (d));
            continue;
        }
        // (round 190bq) Live's own effects LYNX has an engine for: the LYNX effect, settings translated
        std::vector<alsdev::ParamLink> links;
        std::string from;
        std::optional<alsdev::Translated::Modulator> modulator;
        if (EffectSlot slot; insert.effects.size() < (std::size_t) maxEffectSlots && nativeEffectFrom (ctx, d, slot, &links, &from, &modulator))
        {
            const auto track = (int) (&insert - ctx.song.mixer.data());
            // (round 190ed) the modulation's Peak Controller: in front of the effect, or at the end of the side-chain
            // source's insert once every track is read; the link drives the parameter the modulation moves, so that
            // parameter's own envelope is not carried as well
            if (modulator)
                placeModulator (ctx, d, insert, track, *modulator, links, from);
            slot.title = d.value ("UserName"); // (round 190vt, QW-L1: Live's Rename Device = the slot's own name)
            insert.effects.push_back (std::move (slot));
            if (modulator && ! ctx.pendingLinks.empty() && ctx.pendingLinks.back().targetSlot == -1)
                ctx.pendingLinks.back().targetSlot = (int) insert.effects.size() - 1;
            // (round 190cf) automation of the device's parameters follows onto the LYNX effect's, by the same laws
            for (auto& l : links)
                if (const auto id = targetId (d.path (l.live)); ! id.empty())
                    ctx.targets[id] = { AutomationTarget { AutomationTargetKind::effectParam, track, (int) insert.effects.size() - 1, l.param },
                                        ValueMap::plain, from + " " + spacedName (pathFileName (l.live)), std::move (l.value) };
            deviceOnTarget (ctx, d, insert, (int) insert.effects.size() - 1);
            continue;
        }
        // (round 190cf) a device LYNX could hold, on an insert whose slots are all taken, is named with that reason
        if (insert.effects.size() >= (std::size_t) maxEffectSlots && alsdev::effectFromLiveDevice (d).has_value())
            ctx.note (&FlpImportReport::droppedEffects, deviceName (d) + " (no free effect slot: an insert holds " + std::to_string (maxEffectSlots) + ")");
        else
            ctx.note (&FlpImportReport::droppedEffects, deviceName (d));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Clips

struct ClipLoop
{
    double start = 0, end = 0;           // clip-content span played first [start, end)
    double loopStart = 0, loopEnd = 0;   // with `on`
    bool on = false;
};

ClipLoop loopOf (const Element& clip)
{
    const auto l = clip.child ("Loop");
    ClipLoop c;
    c.loopStart = l.number ("LoopStart", 0);
    c.loopEnd = l.number ("LoopEnd", 0);
    c.on = l.boolean ("LoopOn", false) && c.loopEnd > c.loopStart;
    c.start = c.loopStart + l.number ("StartRelative", 0);
    c.end = c.on ? c.loopEnd : l.number ("OutMarker", c.loopEnd);
    if (c.end <= c.start)
        c.end = c.start + std::max (0.0, c.loopEnd - c.loopStart);
    return c;
}

// The content ranges a clip of `length` beats plays, as (clip time, content start, content end) passes [DATA: Loop]
struct Pass
{
    double at, from, to;
};
std::vector<Pass> passesOf (const ClipLoop& loop, double length)
{
    std::vector<Pass> passes;
    if (length <= 0)
        return passes;
    double at = 0;
    auto from = loop.start, to = loop.end;
    for (int guard = 0; at < length - 1e-9 && guard < 4096; ++guard)
    {
        const auto take = std::min (to - from, length - at);
        if (take <= 1e-9)
            break;
        passes.push_back ({ at, from, from + take });
        at += take;
        if (! loop.on)
            break;
        from = loop.loopStart;
        to = loop.loopEnd;
    }
    return passes;
}

// A set's or a clip's ScaleInformation as a project key (round 190o) [LIVE 12.4 save: Root 0…11, Name = the index into
// Live's scale chooser; Live 11: RootNote and the name as text]; nullopt when FL's list (which holds the project key)
// has no scale with the same degrees.
std::optional<projectkey::Key> liveScaleOf (const Element& owner)
{
    const auto info = owner.child ("ScaleInformation");
    if (! info)
        return std::nullopt;
    const auto name = info.value ("Name");
    const auto numeric = ! name.empty() && std::all_of (name.begin(), name.end(), [] (char ch) { return ch >= '0' && ch <= '9'; });
    const auto index = numeric ? std::atoi (name.c_str()) : livescales::indexOfName (name);
    return livescales::keyFor (wholeOf (info.number ("Root", info.number ("RootNote", 0))), index);
}

// Live's per-note expression (MPE stage 2, issue #108, round 190hy; core/NoteCurves.h) [DATA: the 5491 lists of Live 12
// Suite's "Patience" demo set]: Notes/PerNoteEventStore/EventLists/PerNoteEventList{@NoteId, @CC}/Events/PerNoteEvent
// {@TimeOffset (beats from the note's start), @Value [, @CurveControl1X/1Y/2X/2Y]}. CC −2 = pitch bend in units of
// 8191.5 / 48 per semitone (−1706.5625 = −10 st, 1194.59375 = +7 st), 74 = slide 0…127, −1 = pressure 0…127.
// The curve controls (Live 12) bend the segment that starts at their event: a cubic Bézier from (0, 0) to (1, 1) in
// that segment's normalised (time, value) space (2227 of the 5491 first events carry them, only 44 last ones: those
// shape nothing and are ignored). LYNX's lanes are linear, so a curved segment is flattened into eight steps.
std::map<int, NoteCurves> perNoteCurvesOf (const Element& clip)
{
    std::map<int, NoteCurves> out;
    for (const auto& list : clip.path ("Notes/PerNoteEventStore/EventLists").children ("PerNoteEventList"))
    {
        const auto cc = wholeOf (numberAttr (list, "CC", 0));
        if (cc != -2 && cc != 74 && cc != -1)
            continue; // (no other CC in the data)
        const auto lane = cc == -2 ? NoteCurveLane::pitch : cc == 74 ? NoteCurveLane::timbre : NoteCurveLane::pressure;
        const auto valueOf = [cc] (double v) {
            if (cc == -2)
                return (float) (v * (double) notecurves::maxPitchCents / 8191.5);
            v = std::clamp (v, 0.0, 127.0);
            // slide: core/Mpe.h's modXOfTimbre law, unrounded (CC 74 at 64 = Mod X 0.5)
            return cc == 74 ? (float) (v >= 64.0 ? 0.5 + (v - 64.0) / 126.0 : v / 128.0) : (float) (v / 127.0);
        };
        struct Event
        {
            double time, value;
            bool curved;
            double x1, y1, x2, y2;
        };
        std::vector<Event> events;
        for (const auto& e : list.path ("Events").children ("PerNoteEvent"))
            // (round als190ka: Live leaves out the controls that are 0.5, so any one of them marks a curve and a missing
            // one is 0.5)
            events.push_back ({ std::max (0.0, numberAttr (e, "TimeOffset")), numberAttr (e, "Value"),
                                e.hasAttr ("CurveControl1X") || e.hasAttr ("CurveControl1Y") || e.hasAttr ("CurveControl2X") || e.hasAttr ("CurveControl2Y"),
                                std::clamp (numberAttr (e, "CurveControl1X", 0.5), 0.0, 1.0), numberAttr (e, "CurveControl1Y", 0.5),
                                std::clamp (numberAttr (e, "CurveControl2X", 0.5), 0.0, 1.0), numberAttr (e, "CurveControl2Y", 0.5) });
        if (events.empty())
            continue;
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.time < b.time; });
        std::vector<NoteCurvePoint> points;
        for (std::size_t i = 0; i < events.size(); ++i)
        {
            const auto& a = events[i];
            points.push_back ({ (float) (a.time * ppq), valueOf (a.value) });
            if (! a.curved || i + 1 >= events.size())
                continue;
            const auto& b = events[i + 1];
            constexpr int steps = 8;
            for (int k = 1; k < steps; ++k)
            {
                const auto s = (double) k / steps, r = 1.0 - s;
                const auto x = 3.0 * r * r * s * a.x1 + 3.0 * r * s * s * a.x2 + s * s * s;
                const auto y = 3.0 * r * r * s * a.y1 + 3.0 * r * s * s * a.y2 + s * s * s;
                points.push_back ({ (float) ((a.time + (b.time - a.time) * x) * ppq), valueOf (a.value + (b.value - a.value) * y) });
            }
        }
        // (a recorded take holds a point every few ms: keep what is needed within the lane's tolerance, as a recording does)
        out[wholeOf (numberAttr (list, "NoteId", -1))].lane (lane) = notecurves::thin (points, notecurves::thinTolerance (lane));
    }
    return out;
}

// `windowOffset` (round 190ug): where the clip's window starts in the pattern (ticks), for a clip that keeps the notes
// outside its window (a one-shot clip: see below); 0 otherwise
int patternFromMidiClip (Ctx& ctx, const Element& clip, int channel, double length, const ClipLoop* loopOverride = nullptr,
                         std::int64_t* windowOffset = nullptr)
{
    if (! ctx.clipKeySeen && clip.boolean ("IsInKey", false))
    {
        ctx.clipKeySeen = true;
        ctx.clipKey = liveScaleOf (clip);
    }
    Pattern p;
    p.name = clip.value ("Name");
    p.colour = alsImportColour (wholeOf (clip.number ("Color", -1)));
    auto passes = passesOf (loopOverride != nullptr ? *loopOverride : loopOf (clip), length);
    // Round 190ug: a one-shot clip (Loop off) keeps the notes outside its window, as Live does (a clip's borders only hide
    // them: Live's own demo set "Patience" holds 22,516 such notes against 12,217 heard in its Arrangement clips [DATA]).
    // The pattern holds all of the clip's notes; the Playlist clip shows the window (Clip::offset), as an FL clip shows a
    // part of its pattern. The pattern starts whole 4-beat bars before the window when notes lie before it, so the
    // window keeps its place on the bar grid (and a groove's phase).
    double origin = passes.empty() ? 0.0 : passes.front().from;
    double contentEnd = passes.empty() ? 0.0 : passes.front().to;
    const auto keepOutside = windowOffset != nullptr && loopOverride == nullptr && passes.size() == 1 && ! loopOf (clip).on;
    if (keepOutside)
    {
        for (const auto& keyTrack : clip.path ("Notes/KeyTracks").children ("KeyTrack"))
            for (const auto& n : keyTrack.path ("Notes").children ("MidiNoteEvent"))
            {
                const auto t = std::max (numberAttr (n, "Time"), -1e9); // (round 190wx: in one step, then exact)
                if (t < origin - noteStartSlack)
                    origin -= 4.0 * std::floor ((origin - noteStartSlack - t) / 4.0);
                while (t < origin - noteStartSlack)
                    origin -= 4.0;
                contentEnd = std::max (contentEnd, t + numberAttr (n, "Duration", 0.25));
            }
        const auto from = passes.front().from;
        passes.front() = { 0.0, origin, contentEnd };
        *windowOffset = ticksOf (from - origin);
    }
    // Live 12's probability groups (round 187c) [LIVE 12.4 save: NoteProbabilityGroup { GroupType 0 = Play All, 1 = Play
    // One; Notes/NoteId; Probability (the group's: its notes keep their own for an ungroup) }]: NoteId → group
    struct ChanceGroup
    {
        int index = 0;
        bool playOne = false;
        double chance = 1.0;
    };
    std::map<int, ChanceGroup> groupOfNote;
    int groupCount = 0;
    for (const auto& g : clip.path ("Notes/NoteProbabilityGroups").children ("NoteProbabilityGroup"))
    {
        const ChanceGroup group { ++groupCount, g.number ("GroupType", 0) == 1, std::clamp (g.number ("Probability", 1), 0.0, 1.0) };
        for (const auto& id : g.path ("Notes").children ("NoteId"))
            groupOfNote[wholeOf (numberAttr (id, "NoteId", -1))] = group;
    }
    const auto curvesOfNote = perNoteCurvesOf (clip);
    // round 191d (B18, robust035_190wx's optional clamps): notes × passes is the work of a looped clip (up to 4096 passes
    // each tried for every note; a damaged loop over a big clip was billions of tries, most adding nothing); a real set
    // stays far below this budget, a damaged one stops at it with the notes read so far
    std::uint64_t passWork = 0;
    constexpr std::uint64_t maxPassWork = 64ull << 20;
    for (const auto& keyTrack : clip.path ("Notes/KeyTracks").children ("KeyTrack"))
    {
        if (passWork > maxPassWork || p.notes.size() >= saferead::maxPatternNotes)
            break;
        const auto key = wholeOf (keyTrack.number ("MidiKey", 60));
        for (const auto& n : keyTrack.path ("Notes").children ("MidiNoteEvent"))
        {
            if ((passWork += passes.size()) > maxPassWork || p.notes.size() >= saferead::maxPatternNotes)
                break;
            const auto t = numberAttr (n, "Time"), d = numberAttr (n, "Duration", 0.25);
            const auto grouped = groupOfNote.find (wholeOf (numberAttr (n, "NoteId", -1)));
            const auto curves = n.hasAttr ("NoteId") ? curvesOfNote.find (wholeOf (numberAttr (n, "NoteId", -1))) : curvesOfNote.end();
            for (std::size_t passIndex = 0; passIndex < passes.size() && p.notes.size() < saferead::maxPatternNotes; ++passIndex)
            {
                const auto& pass = passes[passIndex];
                // (round 190ug) Live's own notes may sit a hair before the start (−0.00000026 beat: 68 notes of "Patience"
                // [DATA]); within half a LYNX tick they start with the pass, as Live plays them
                if (t < pass.from - noteStartSlack || t >= pass.to - noteStartSlack)
                    continue;
                Note note;
                note.channel = channel;
                note.key = std::clamp (key, 0, 127);
                note.start = std::max<std::int64_t> (0, ticksOf (pass.at + t - pass.from));
                note.length = keepOutside ? std::max<std::int64_t> (1, ticksOf (d))
                                          : std::max<std::int64_t> (1, std::min (ticksOf (d), ticksOf (length) - note.start));
                note.velocity = (float) std::clamp (numberAttr (n, "Velocity", 100) / 127.0, 0.0, 1.0);
                note.release = (float) std::clamp (numberAttr (n, "OffVelocity", 64) / 127.0, 0.0, 1.0);
                note.muted = n.hasAttr ("IsEnabled") && n.attr ("IsEnabled") == "false";
                // Live's note Chance and Velocity Range (round 187c; Live 12 leaves out the defaults 1 and 0 [DATA])
                note.chance = (float) std::clamp (numberAttr (n, "Probability", 1), 0.0, 1.0);
                note.velocityRange = (float) std::clamp (numberAttr (n, "VelocityDeviation", 0) / 127.0, -1.0, 1.0);
                if (grouped != groupOfNote.end()) // each pass of a looped clip draws its own groups
                {
                    note.chanceGroup = (int) passIndex * groupCount + grouped->second.index;
                    note.chanceOne = grouped->second.playOne;
                    note.chance = (float) grouped->second.chance;
                }
                // its expression (round 190hy); Live notes have no fine pitch, so the pitch lane is the bend alone
                if (curves != curvesOfNote.end())
                    note.curves = curves->second;
                p.notes.push_back (note);
            }
        }
    }
    p.lengthTicks = keepOutside ? ticksOf (contentEnd - origin) : ticksOf (length);
    p.sortNotes();
    ctx.song.patterns.push_back (std::move (p));
    const auto index = (int) ctx.song.patterns.size() - 1;
    // round 190ug: its clip envelopes become the pattern's event lanes at the end (clipEnvelopeLanes)
    if (! clip.path ("Envelopes/Envelopes").children ("ClipEnvelope").empty())
    {
        Ctx::PendingClipEnvelopes pending;
        pending.pattern = index;
        pending.clip = clip;
        for (const auto& pass : passes)
            pending.passes.push_back ({ pass.at, pass.from, pass.to });
        ctx.clipEnvelopeLanes.push_back (std::move (pending));
    }
    return index;
}

// Live's warp mode → LYNX's warp modes (round 175a, N4): Re-Pitch (3) resamples; Beats (0), Tones (1), Texture (2)
// map to LYNX's modes of the same names, Complex (4) and Complex Pro (6) to Complex [DATA: WarpMode values]
void applyWarpMode (int mode, SamplerSettings& s)
{
    s.keepPitch = mode != 3;
    s.stretchMethod = mode == 0 ? StretchMethod::beats : mode == 1 ? StretchMethod::tones : mode == 2 ? StretchMethod::texture : StretchMethod::complex;
    s.warpModes.complexPro = mode == 6; // (round 190fm: kept, so the export writes Complex Pro back)
}

// A clip's warp-mode settings (round 190fm; ALS_FORMAT §21) [DATA: the members of AudioClip in Live 12.4's schema, the
// defaults in all 642 clips of the shipped sets]. Out-of-range values are clamped to what LYNX keeps.
WarpModeSettings warpModesOf (const Element& clip)
{
    WarpModeSettings w;
    w.beatsPreserve = (std::uint8_t) std::clamp (wholeOf (clip.number ("TransientResolution", WarpModeSettings::preserveTransients)), 0,
                                                 WarpModeSettings::preserveTransients);
    w.beatsLoop = (std::uint8_t) std::clamp (wholeOf (clip.number ("TransientLoopMode", 2)), 0, 2);
    w.beatsEnvelope = (float) std::clamp (clip.number ("TransientEnvelope", 100), 0.0, 100.0);
    w.tonesGrain = (float) std::clamp (clip.number ("GranularityTones", WarpModeSettings::defaultTonesGrain), WarpModeSettings::tonesGrainMin,
                                       WarpModeSettings::tonesGrainMax);
    w.textureGrain = (float) std::clamp (clip.number ("GranularityTexture", WarpModeSettings::defaultTextureGrain), WarpModeSettings::textureGrainMin,
                                         WarpModeSettings::textureGrainMax);
    w.textureFlux = (float) std::clamp (clip.number ("FluctuationTexture", 25), 0.0, 100.0);
    w.proFormants = (float) std::clamp (clip.number ("ComplexProFormants", 100), 0.0, 100.0);
    w.proEnvelope = (float) std::clamp (clip.number ("ComplexProEnvelope", 128), 8.0, 256.0);
    return w;
}

// `stretchBeats` > 0: the channel plays the file stretched offline to that many beats at the song tempo (the warp
// modes' own engines, core/TimeStretch); 0: the clips stretch it in real time (their `stretch`)
int audioChannelFor (Ctx& ctx, const std::string& path, int mixerTrack, int warpMode, bool warped, double stretchBeats = 0.0,
                     double beatsPitch = 0.0, const std::vector<WarpPoint>& warp = {}, const WarpModeSettings& modes = {})
{
    auto key = path + "|" + std::to_string (mixerTrack) + "|" + std::to_string (warped ? warpMode : -1) + "|"
               + std::to_string (std::llround (stretchBeats * 1.0e6)) + "|" + std::to_string (std::llround (beatsPitch * 100.0));
    if (warped && modes != WarpModeSettings {}) // (round 190fm: clips with other warp settings get channels of their own)
        key += "|wm" + std::to_string (modes.beatsPreserve) + "," + std::to_string (modes.beatsLoop) + "," + std::to_string (modes.beatsEnvelope) + ","
               + std::to_string (modes.tonesGrain) + "," + std::to_string (modes.textureGrain) + "," + std::to_string (modes.textureFlux) + ","
               + std::to_string (modes.proFormants) + "," + std::to_string (modes.proEnvelope);
    for (const auto& w : warp) // (clips of one file with different markers need channels of their own)
        key += "|" + std::to_string (std::llround (w.seconds * 1.0e6)) + ":" + std::to_string (std::llround (w.beats * 1.0e6));
    if (const auto it = ctx.audioChannels.find (key); it != ctx.audioChannels.end())
        return it->second;
    ChannelDef c;
    c.name = fileStem (path);
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = path;
    // 0 dB: a Playlist audio clip plays at unity at FL's default channel volume (10000 / 12800; Instruments.cpp
    // audioClipUnity) [measured, round 175a: 1.0 played Live's warped vocal 5.2 dB too loud]
    c.volume = 10000.0f / 12800.0f;
    c.mixerTrack = mixerTrack;
    if (warped)
    {
        const auto complexPro = warpMode == 6;
        c.sampler.warpModes = modes;
        applyWarpMode (warpMode, c.sampler);
        c.sampler.warpModes.complexPro = complexPro;
    }
    c.sampler.stretchBeats = (float) stretchBeats;
    c.sampler.stretchPitch = (float) beatsPitch;
    c.sampler.warp = warp;
    ctx.song.channels.push_back (std::move (c));
    const auto index = (int) ctx.song.channels.size() - 1;
    ctx.audioChannels[key] = index;
    return index;
}

// `out`: the clips go there instead of the Playlist; `loopOverride`: the content played instead of the clip's own Loop
// A track's clip envelope targets (round 190gi), before its audio clips are read
void clipEnvelopeTargets (Ctx& ctx, const Element& track)
{
    ctx.clipVolumeTarget = track.path ("DeviceChain/MainSequencer/VolumeModulationTarget").attr ("Id");
    ctx.clipPanTarget = track.path ("DeviceChain/Mixer/Pan/ModulationTarget").attr ("Id");
    // (round als190ka) the Mixer's Track Volume modulation, and the fader it moves
    ctx.clipTrackVolumeTarget = track.path ("DeviceChain/Mixer/Volume/ModulationTarget").attr ("Id");
    ctx.clipTrackFader = livefader::positionOfGain (track.path ("DeviceChain/Mixer").number ("Volume/Manual", 1.0), false);
}

// An audio clip's clip envelopes (round 190gi): the Clip Gain and Track Panning ones as a new entry of the song's
// table (its index; −1 = none). `contentTicks` maps clip time to LYNX's content ticks. Others are listed.
template <typename ToTicks>
int clipEnvelopeOf (Ctx& ctx, const Element& clip, const ToTicks& contentTicks)
{
    ClipEnvelope e;
    for (const auto& env : clip.path ("Envelopes/Envelopes").children ("ClipEnvelope"))
    {
        const auto pointee = env.path ("EnvelopeTarget/PointeeId").attr ("Value");
        // round als190ka: the Mixer's Track Volume modulation [LIVE 12.4 render, fader at 0 dB: modulation m plays
        // −17·(1 − m) dB, i.e. the fader at (1 + m)/2 of its position]: carried on the clip's volume lane as the gain
        // that difference makes (exact while the fader stays above position 0.4, where the fader is linear in dB)
        const auto trackVolume = ! pointee.empty() && pointee == ctx.clipTrackVolumeTarget;
        const auto lane = ! pointee.empty() && (pointee == ctx.clipVolumeTarget || trackVolume) ? clipenv::volumeLane
                          : ! pointee.empty() && pointee == ctx.clipPanTarget                   ? clipenv::panLane
                                                                                                : (std::uint8_t) 0;
        const auto fader = ctx.clipTrackFader;
        const auto asClipGain = [trackVolume, fader] (double live) {
            if (! trackVolume)
                return live;
            // (round 190xe: m runs −1 … 1 [LIVE 12.4.16, 190ug's s6b steps 1, ½, 0, −½, −1: 0, −8.5, −17.0, −32.9 dB,
            // silence with the fader at 0 dB; 0, −5.5, −14.4, −30.8 dB, silence at −12 dB], the same fader law below 0)
            const auto db = livefader::volumeDb (fader * (1.0 + std::clamp (live, -1.0, 1.0)) * 0.5) - livefader::volumeDb (fader);
            return clipenv::liveValueOfGain (std::isfinite (db) ? std::pow (10.0, db / 20.0) : 0.0);
        };
        if (trackVolume)
        {
            if (! clipenv::laneOf (e, clipenv::volumeLane).empty())
            {
                ctx.note (&FlpImportReport::notReproduced, "Track Volume clip envelope together with a Clip Gain envelope (the Clip Gain one is kept)");
                continue;
            }
            ctx.note (&FlpImportReport::approximated, "Track Volume clip envelope (on the clip's volume; Live's law measured with the fader at 0 dB)");
        }
        if (lane == 0)
        {
            ctx.note (&FlpImportReport::notReproduced, "Clip envelopes of devices and of other mixer controls (left out; Clip Gain, Track Volume and Track Panning are kept)");
            continue;
        }
        std::vector<AutomationPoint> points;
        float before = clipenv::neutralOf (lane);
        bool curves = false;
        std::vector<std::pair<double, double>> events; // (clip beats, Live value)
        struct RawEvent
        {
            double time, value;
        };
        std::vector<RawEvent> raw;
        for (const auto& ev : env.path ("Automation/Events").children())
        {
            curves = curves || ev.hasAttr ("CurveControl1X") || ev.hasAttr ("CurveControl1Y") || ev.hasAttr ("CurveControl2X") || ev.hasAttr ("CurveControl2Y");
            raw.push_back ({ numberAttr (ev, "Time"), numberAttr (ev, "Value") });
        }
        std::stable_sort (raw.begin(), raw.end(), [] (const auto& a, const auto& b) { return a.time < b.time; });
        firstEventBeforeSong (raw, false); // (round 190xe: the first event is the "before the song" one, whatever its time)
        for (const auto& [t, value] : raw)
        {
            const auto live = asClipGain (value);
            if (t < -1.0e6) // the "before the song" event [DATA]
            {
                before = clipenv::fromLive (lane, live);
                continue;
            }
            events.push_back ({ t, live });
        }
        auto addPoint = [&] (double t, float v) {
            AutomationPoint p;
            p.tick = (std::int64_t) std::llround (contentTicks (t));
            p.value = v;
            points.push_back (p);
        };
        for (std::size_t k = 0; k < events.size(); ++k)
        {
            // a Clip Gain ramp: Live goes straight in its own value, so the ramp is cut into pieces that keep Live's gain
            // curve within 0.05 dB (round 190gx; the Track Panning law is the same in both, its ramps stay as they are)
            if (k > 0 && lane == clipenv::volumeLane && events[k].first > events[k - 1].first && events[k].second != events[k - 1].second)
            {
                const auto [t0, l0] = events[k - 1];
                const auto [t1, l1] = events[k];
                clipenv::subdivide (
                    t0, t1, [&] (double t) { return l0 + (l1 - l0) * (t - t0) / (t1 - t0); }, [] (double l) { return (double) clipenv::volumeFromLive (l); },
                    [] (double v) { return clipenv::laneDb ((float) v); }, [] (double l) { return clipenv::liveDb (l); },
                    [&] (double t, double v) {
                        if (t < t1)
                            addPoint (t, (float) v);
                    });
            }
            addPoint (events[k].first, clipenv::fromLive (lane, events[k].second));
        }
        if (points.empty())
        {
            AutomationPoint p;
            p.value = before;
            points.push_back (p);
        }
        if (curves)
            ctx.note (&FlpImportReport::approximated, "Curved clip envelope segments (straight in LYNX)");
        clipenv::laneOf (e, lane) = std::move (points);
    }
    if (! clipenv::active (e))
        return -1;
    ctx.song.clipEnvelopes.push_back (std::move (e));
    return (int) ctx.song.clipEnvelopes.size() - 1;
}

void addAudioClip (Ctx& ctx, const Element& clip, int row, int mixerTrack, double at, double length, const std::string& user,
                   std::vector<Clip>* out = nullptr, const ClipLoop* loopOverride = nullptr)
{
    const auto path = ctx.resolveSample (clip.child ("SampleRef"), "Audio clip: " + user);
    if (path.empty() || length <= 0)
        return;
    if (intOf (clip.value ("GrooveSettings/GrooveId", "-1"), -1) >= 0) // (round 190fm)
        ctx.note (&FlpImportReport::notReproduced, "Groove on an audio clip (LYNX's grooves play on MIDI clips; the clip plays straight)");
    const auto warped = clip.boolean ("IsWarped", true);
    const auto mode = wholeOf (clip.number ("WarpMode", 0));
    const auto bpm = ctx.song.bpm;

    // warp: beats of the clip's content ↔ seconds of the sample, piecewise linear [DATA: WarpMarker SecTime/BeatTime].
    // `rate` is the one between the first and the last marker; a clip stretched offline keeps every segment (round 175a,
    // M1: the channel's warp markers); one stretched in real time plays at `rate`.
    double rate = bpm / 60.0, beatAtZero = 0.0; // beats per sample second; the content beat at sample time 0
    std::vector<std::pair<double, double>> marks;
    if (warped)
    {
        for (const auto& m : clip.path ("WarpMarkers").children ("WarpMarker"))
            marks.push_back ({ numberAttr (m, "SecTime"), numberAttr (m, "BeatTime") });
        std::sort (marks.begin(), marks.end());
        if (marks.size() >= 2 && marks.back().first > marks.front().first + 1e-6 && marks.back().second > marks.front().second)
            rate = (marks.back().second - marks.front().second) / (marks.back().first - marks.front().first);
        if (! marks.empty())
            beatAtZero = marks.front().second - rate * marks.front().first;
    }
    // more than one tempo inside the clip (Live writes one marker past the last real one, so 2 segments can still be one)
    const auto bends = [&] {
        double maxDev = 0;
        for (const auto& [sec, beat] : marks)
            maxDev = std::max (maxDev, std::abs (beatAtZero + rate * sec - beat));
        return marks.size() > 2 && maxDev > 1.0 / 64.0;
    }();
    auto stretch = warped ? std::clamp (rate * 60.0 / bpm, 0.01, 100.0) : 1.0;
    // a warped clip that keeps its pitch, whose file length the set records [DATA: SampleRef DefaultDuration /
    // DefaultSampleRate]: the channel stretches the whole file offline with the clip's warp mode (round 175a, N4:
    // LYNX's Beats engine only runs offline), to the file's length in content beats; the clip then plays it as is
    auto fileFrames = clip.number ("SampleRef/DefaultDuration", 0), fileRate = clip.number ("SampleRef/DefaultSampleRate", 0);
    // (a set without the file's length, as LYNX writes them: markers that bend the tempo still need it; the file's own)
    if (bends && ! (fileFrames > 0 && fileRate > 0) && ctx.options.common.sampleSeconds)
        if (const auto seconds = ctx.options.common.sampleSeconds (path); seconds > 0.0)
        {
            fileFrames = seconds;
            fileRate = 1.0;
        }
    // Beats with a transpose: Live resamples each piece (higher and shorter, still on its beat), so the transposition is
    // rendered offline with the stretch, keyed by the pitch, and the clip itself plays untransposed [LIVE: Beats-up5].
    // Round 190ik: Complex Pro and Texture too — Complex Pro's transposition keeps the formants (Formants / Envelope), a
    // Texture clip's grains are resampled, which only the offline engines do (core/WarpEngines); Live's whole ±48 st range
    // then plays
    const auto transpose = std::clamp (clip.number ("PitchCoarse", 0) + clip.number ("PitchFine", 0) / 100.0, -48.0, 48.0);
    const auto bakePitch = warped && (mode == 0 || mode == 2 || mode == 6) && transpose != 0.0;
    double fileBeats = 0.0, beatsPitch = 0.0;
    std::vector<WarpPoint> warp;
    if (warped && mode != 3 && fileFrames > 0 && fileRate > 0 && (std::abs (stretch - 1.0) > 1.0e-9 || bakePitch || bends))
    {
        stretch = 1.0;
        beatsPitch = bakePitch ? transpose : 0.0;
        if (bends)
        {
            // every segment: the file from its start to its end, in content beats, with the markers kept for the render
            StretchMap beatsOf;
            for (const auto& [sec, beat] : marks)
                if (beatsOf.empty() || (sec > beatsOf.back().first + 1e-9 && beat > beatsOf.back().second + 1e-9))
                    beatsOf.push_back ({ sec, beat });
            beatAtZero = stretchMapOutput (beatsOf, 0.0);
            fileBeats = stretchMapOutput (beatsOf, fileFrames / fileRate) - beatAtZero;
            for (const auto& [sec, beat] : beatsOf)
                warp.push_back ({ sec, beat });
        }
        else
            fileBeats = rate * fileFrames / fileRate;
    }
    else if (bends && ctx.report != nullptr)
        ++ctx.report->partialEffects["Warp markers (one tempo per clip)"]; // stretched in real time: one rate
    // content position (beats, or seconds when not warped) → LYNX playback ticks from the sample's start
    const auto contentTicks = [&] (double v) { return warped ? (v - beatAtZero) * ppq : v * bpm / 60.0 * ppq; };
    const auto modes = warpModesOf (clip);
    // (round 190ik: Complex Pro's Formants / Envelope and Texture's Flux play — core/WarpEngines — so nothing is reported)
    const auto channel = audioChannelFor (ctx, path, mixerTrack, mode, warped, fileBeats, beatsPitch, warp, modes);
    const auto loop = loopOverride != nullptr ? *loopOverride : loopOf (clip);
    // not warped: the loop values are seconds [DATA: IsWarped=false clips]; the clip length is in beats either way
    auto unwarpedLoop = loop;
    if (! warped)
        for (auto* v : { &unwarpedLoop.start, &unwarpedLoop.end, &unwarpedLoop.loopStart, &unwarpedLoop.loopEnd })
            *v *= bpm / 60.0;
    const auto passes = passesOf (warped ? loop : unwarpedLoop, length);
    // issue #193 (round als190ka): a video file on an arrangement audio track is one of Live's video clips: the picture
    // goes onto a LYNX video track with the clip's own trim (where it starts, which second of the file, how long), the
    // sound stays this audio clip on the track's insert (the sample library decodes a video's sound track). Live shows
    // video from the Arrangement only; a Session clip plays its sound only [Live 12 manual, "Working with Video"].
    if (out == nullptr && ! ctx.inTakeLane && videotrack::isVideoPath (path) && ! passes.empty())
    {
        Ctx::PendingVideo v;
        v.insert = mixerTrack;
        v.path = path;
        v.name = user;
        v.startBeats = at;
        v.endBeats = at + passes.front().to - passes.front().from;
        // the file's second at the clip's start: unwarped clips keep their markers in seconds, warped ones in content
        // beats (the warp markers map them back to the file's seconds)
        v.offsetSeconds = std::max (0.0, warped ? (loop.start - beatAtZero) / std::max (1.0e-9, rate) : loop.start);
        v.warped = warped;
        if (passes.size() > 1)
            ctx.note (&FlpImportReport::approximated, "Looped video clip (the picture plays the first pass; the sound loops)");
        ctx.videos.push_back (std::move (v));
    }
    for (const auto& pass : passes)
    {
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = channel;
        c.track = row;
        c.start = ticksOf (at + pass.at);
        c.length = std::max<std::int64_t> (1, ticksOf (pass.to - pass.from));
        const auto off = warped ? contentTicks (pass.from) : pass.from * ppq;
        c.offset = (std::int64_t) std::llround (std::max (0.0, off));
        c.offsetFraction = (float) (std::max (0.0, off) - (double) c.offset);
        c.stretch = stretch;
        c.gain = (float) clip.number ("SampleVolume", 1);
        // Re-Pitch ignores the clip's transpose: the tempo alone sets the pitch [LIVE: +5 st on a Re-Pitch clip renders
        // at the original pitch, 2026-11-06]
        c.pitch = (warped && mode == 3) || beatsPitch != 0.0 ? 0.0f : (float) transpose; // (±48, Live's range; round 190hr)
        c.muted = clip.boolean ("Disabled", false);
        if (&pass == &passes.front())
            c.fadeIn = std::clamp (ticksOf (clip.number ("Fades/FadeInLength", 0)), (std::int64_t) 0, c.length);
        if (&pass == &passes.back())
            c.fadeOut = std::clamp (ticksOf (clip.number ("Fades/FadeOutLength", 0)), (std::int64_t) 0, c.length);
        (out != nullptr ? *out : ctx.song.playlist.edit()).push_back (c);
    }
    // round 190gi: Live's clip envelopes on Clip Gain and Track Panning → the clips' own envelopes (clip beats → the same
    // content ticks as the clips' offsets; Live's values → LYNX's lane values on Live's measured laws). Round 190gx: Live
    // plays an UNWARPED clip at unity whatever its envelopes say [LIVE 190gu: renders g48 e1–e3 0.00 dB; its Clip View has
    // no Envelopes tab then], so those are left out and listed.
    if (! warped)
    {
        if (clip.path ("Envelopes/Envelopes").children ("ClipEnvelope").size() > 0)
            ctx.note (&FlpImportReport::notReproduced, "Clip envelopes of unwarped audio clips (left out: Live does not play them)");
    }
    else if (const auto envelope = clipEnvelopeOf (ctx, clip, contentTicks); envelope >= 0)
    {
        auto& list = out != nullptr ? *out : ctx.song.playlist.edit();
        for (std::size_t k = list.size() - std::min (list.size(), passes.size()); k < list.size(); ++k)
            list[k].envelope = envelope;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Grooves (round 190fm) [SCHEMA: LiveSet/GroovePool{LomId, Grooves, DefaultGrooveId}, Groove Id=…{LomId, Name, Clip,
// Grid, QuantizationAmount, TimingAmount, RandomAmount, VelocityAmount, Annotation, Selection, SourceContext},
// clip GrooveSettings/GrooveId; DATA: the shipped sets, GrooveId = a Groove's Id attribute, −1 none]

// The pool: each Groove → LYNX's pool (core/Groove.h fromGrooveElement: template notes inside its loop → points, Grid →
// base, amounts in percent); the main track's GlobalGrooveAmount (percent) → the pool's amount
void readGroovePool (Ctx& ctx, const Element& set, const Element& mainMixer)
{
    const auto pool = set.child ("GroovePool");
    for (const auto& node : pool.path ("Grooves").children ("Groove"))
    {
        Groove g;
        std::string why;
        if (! groove::fromGrooveElement (node, g, &why))
        {
            ctx.note (&FlpImportReport::notReproduced, "Groove without a usable template (left out): " + node.value ("Name"));
            continue;
        }
        ctx.grooveIds[intOf (node.attr ("Id"), -1)] = groove::add (ctx.song.grooves, std::move (g));
        // LYNX's own law (docs/analise/REA_rodada190bv.md U2) plays the same template. Round 190ug measured its timing against
        // Live 12.4.16's render of two library grooves at a global amount of 80 % on MIDI clips: every note within 0.32 ms
        // (docs/analise/REA_rodada190ug.md §3). The accents (Velocity) are not measured yet
        ctx.note (&FlpImportReport::approximated, "Grooves (timing as Live's, measured; the accents are LYNX's law)");
        if (! node.value ("Annotation").empty())
            ctx.note (&FlpImportReport::notReproduced, "Groove info text (Annotation)");
    }
    if (const auto amount = mainMixer.child ("GlobalGrooveAmount"); amount)
    {
        const auto percent = amount.number ("Manual", 100.0);
        ctx.song.grooves.amount = (float) std::clamp (percent / 100.0, 0.0, (double) groove::maxAmount);
        if (percent > groove::maxAmount * 100.0 + 1e-6)
            ctx.note (&FlpImportReport::approximated, "Global groove amount above 130 % (kept at 130 %)");
    }
    // the pool's default groove for new clips: LYNX has none (groove-023)
    if (const auto def = intOf (pool.value ("DefaultGrooveId", "-1"), -1); def >= 0 && ctx.grooveIds.count (def) != 0)
        ctx.note (&FlpImportReport::notReproduced, "Default groove for new clips (LYNX's new clips start without a groove)");
}

// A clip's GrooveSettings/GrooveId → LYNX's id (0: none, −1 in the set, or not in the pool)
std::uint32_t grooveOfClip (Ctx& ctx, const Element& clip)
{
    const auto id = intOf (clip.value ("GrooveSettings/GrooveId", "-1"), -1);
    if (id < 0)
        return 0;
    const auto it = ctx.grooveIds.find (id);
    if (it == ctx.grooveIds.end())
    {
        ctx.note (&FlpImportReport::notReproduced, "Clip groove that is not in the set's Groove Pool (left out)");
        return 0;
    }
    return it->second;
}

void addMidiClip (Ctx& ctx, const Element& clip, int row, int channel, double at, double length, std::vector<Clip>* out = nullptr,
                  const ClipLoop* loopOverride = nullptr)
{
    if (length <= 0)
        return;
    Clip c;
    c.kind = ClipKind::pattern;
    std::int64_t window = 0; // (round 190ug: a one-shot clip's window inside its pattern)
    c.pattern = patternFromMidiClip (ctx, clip, channel, length, loopOverride, out == nullptr ? &window : nullptr);
    c.offset = window;
    c.track = row;
    c.start = ticksOf (at);
    c.length = ticksOf (length);
    c.muted = clip.boolean ("Disabled", false);
    c.groove = grooveOfClip (ctx, clip); // (round 190fm; on the grid launcher::setClip hands it to the slot)
    (out != nullptr ? *out : ctx.song.playlist.edit()).push_back (c);
}

// A clip's or scene's FollowAction block [DATA: section 5; numbers LIVE: REA_rodada181a.md, read in Live 12's Clip View]
ClipFollow followOf (const Element& f)
{
    ClipFollow c;
    c.enabled = f.boolean ("FollowActionEnabled", false);
    c.a = (FollowKind) std::clamp (wholeOf (f.number ("FollowActionA", 4)), 0, 9);
    c.b = (FollowKind) std::clamp (wholeOf (f.number ("FollowActionB", 0)), 0, 9); // [INFERRED] B uses A's numbers
    c.chanceA = std::clamp ((int) std::lround (f.number ("FollowChanceA", 100)), 0, 100);
    c.chanceB = std::clamp ((int) std::lround (f.number ("FollowChanceB", 0)), 0, 100);
    // the jump target: Live shows the stored number itself, 1-based (5 shows "5", 0 an empty field) [LIVE, 181c];
    // LYNX's jump row counts from 0. [INFERRED] the number counts scenes from the top, not clips of the group
    c.jumpA = std::clamp (plusWithin (wholeOf (f.number ("JumpIndexA", 1)), -1), 0, launcher::maxScenes - 1);
    c.jumpB = std::clamp (plusWithin (wholeOf (f.number ("JumpIndexB", 1)), -1), 0, launcher::maxScenes - 1);
    c.linked = f.boolean ("IsLinked", true);
    c.iterations = std::clamp ((int) std::lround (f.number ("LoopIterations", 1)), 1, 999);
    c.ticks = std::max<std::int64_t> (1, ticksOf (f.number ("FollowTime", 4)));
    return c;
}

// ---------------------------------------------------------------------------------------------------------------
// Automation

// ---- issue #193 (round als190ka): Live's envelopes, point for point -----------------------------------------------
// One breakpoint [DATA: FloatEvent{@Time, @Value [, @CurveControl1X/1Y/2X/2Y]}, BoolEvent / EnumEvent{@Time, @Value}].
struct LiveEvent
{
    double time = 0.0, value = 0.0;
    bool curved = false;
    double x1 = 0.0, y1 = 0.0, x2 = 1.0, y2 = 1.0;
};

// Round 190xe [LIVE 12.4.16 renders of 190ug's s6-modulation / s2-synth, ALS_FORMAT.md §31]: a clip's modulation envelope's
// first event IS its "before the song" event, whatever time it holds (every render with one at 0 was of a modulation
// envelope; arrangement envelopes Live saves keep a point at 0 besides the "before the song" one, and absolute clip
// envelopes starting at 0 were not rendered: those keep the first event as a point). Live plays a clip envelope saved as (0 → 1), (8 → 0) at 0 from the
// clip's start (s6 w0: −17.0 dB, the fader at half its travel, for the whole clip; w5: Track Panning hard right), as a
// line from −63072000 to the next event. So the first event (in time order) moves to −63072000, and a float envelope's
// value at time 0 is that line's (≈ the next event's value; exactly it when the next event sits at 0, as Live saves).
// Bool and enum events hold their value until the next event, so theirs stays.
template <typename Event>
void firstEventBeforeSong (std::vector<Event>& events, bool stepped)
{
    if (events.empty())
        return;
    auto& first = events.front();
    first.time = std::min (first.time, beforeSongTime);
    if (! stepped && events.size() >= 2 && events[1].time > beforeSongTime + 1.0)
    {
        const auto f = std::clamp ((0.0 - beforeSongTime) / (events[1].time - beforeSongTime), 0.0, 1.0);
        first.value += (events[1].value - first.value) * f;
    }
}

std::vector<LiveEvent> eventsOf (const Element& events, bool& stepped, bool firstIsBefore = false)
{
    std::vector<LiveEvent> out;
    stepped = false;
    for (const auto& e : events.children())
    {
        LiveEvent ev;
        ev.time = numberAttr (e, "Time");
        if (e.name() == "FloatEvent")
        {
            ev.value = numberAttr (e, "Value");
            // Live writes only the controls that are not 0.5 [LIVE 12.4 save of the round's probe set: (0.5, 0, 1, 0.5)
            // came back as CurveControl1Y="0" CurveControl2X="1"]: any one of them makes the segment curved
            if (e.hasAttr ("CurveControl1X") || e.hasAttr ("CurveControl1Y") || e.hasAttr ("CurveControl2X") || e.hasAttr ("CurveControl2Y"))
            {
                ev.curved = true;
                ev.x1 = std::clamp (numberAttr (e, "CurveControl1X", 0.5), 0.0, 1.0);
                ev.y1 = numberAttr (e, "CurveControl1Y", 0.5);
                ev.x2 = std::clamp (numberAttr (e, "CurveControl2X", 0.5), 0.0, 1.0);
                ev.y2 = numberAttr (e, "CurveControl2Y", 0.5);
            }
        }
        else if (e.name() == "BoolEvent" || e.name() == "EnumEvent")
        {
            const auto v = e.attr ("Value");
            ev.value = v == "true" ? 1.0 : v == "false" ? 0.0 : numberAttr (e, "Value");
            stepped = true;
        }
        else
            continue;
        out.push_back (ev);
    }
    // in time order; events at one time keep the set's order (Live writes a jump as the value before, then after)
    std::stable_sort (out.begin(), out.end(), [] (const LiveEvent& a, const LiveEvent& b) { return a.time < b.time; });
    if (firstIsBefore)
        firstEventBeforeSong (out, stepped);
    return out;
}

// The fraction 0…1 of the way from `a` to the next event at fraction `f` of the time between them: straight, or the
// cubic Bézier through (0, 0), (x1, y1), (x2, y2), (1, 1) that `a` carries, in the segment's normalised time and value
// [LIVE 12.4 renders, round als190ka: the controls on an event bend the segment that STARTS there]
double segmentShape (const LiveEvent& a, double f) noexcept
{
    if (! a.curved)
        return f;
    // x(s) is monotonic for controls within 0…1: bisection for the s whose x is f
    double lo = 0.0, hi = 1.0;
    for (int k = 0; k < 40; ++k)
    {
        const auto s = 0.5 * (lo + hi), r = 1.0 - s;
        const auto x = 3.0 * r * r * s * a.x1 + 3.0 * r * s * s * a.x2 + s * s * s;
        (x < f ? lo : hi) = s;
    }
    const auto s = 0.5 * (lo + hi), r = 1.0 - s;
    return 3.0 * r * r * s * a.y1 + 3.0 * r * s * s * a.y2 + s * s * s;
}

float mapValue (ValueMap m, double v)
{
    switch (m)
    {
        case ValueMap::fader:
        case ValueMap::send: return faderPosition ((float) std::clamp (v <= minusInfGain * 1.0001 ? 0.0 : v, 0.0, (double) maxFaderGain));
        case ValueMap::pan: return (float) std::clamp ((v + 1.0) * 0.5, 0.0, 1.0);
        case ValueMap::tempo: return std::clamp (valueFromTempo (v), 0.0f, 1.0f);
        case ValueMap::plain: break;
    }
    return (float) std::clamp (v, 0.0, 1.0);
}

// Live moves a parameter in a straight line along its own travel [LIVE 12.4 renders, round als190ka]: for the mixer's
// volume and sends that is the fader's position (core/LiveFader.h), not the gain the set stores and not LYNX's own fader
// travel, so each segment is cut into pieces until LYNX's straight pieces stay within 0.1 dB of Live's curve (above
// −60 dB). Other parameters go straight (or along their bend) in the target's own 0…1, as before; a bent one is cut
// until the pieces stay within 0.3 % of the travel. `valueAt (f)` is the target's value at fraction f of the segment;
// the pieces' ends after the segment's start go to `add (time, value)` in order, the segment's end included.
template <typename ValueAt, typename Add>
void matchSegment (const LiveEvent& a, const LiveEvent& b, const ValueAt& valueAt, bool gain, const Add& add, double f0 = 0.0, double f1 = 1.0,
                   int depth = 0)
{
    const auto v0 = (double) valueAt (f0), v1 = (double) valueAt (f1);
    double off = 0.0;
    for (const auto q : { 0.25, 0.5, 0.75 })
    {
        const auto truth = (double) valueAt (f0 + (f1 - f0) * q), straight = v0 + (v1 - v0) * q;
        if (gain)
        {
            const auto db = [] (double pos) { const auto g = (double) faderGain ((float) pos); return g > 1.0e-3 ? 20.0 * std::log10 (g) : -60.0; };
            off = std::max (off, std::abs (db (truth) - db (straight)) / 0.1);
        }
        else
            off = std::max (off, std::abs (truth - straight) / 0.003);
    }
    if (depth < 7 && off > 1.0)
    {
        const auto fm = 0.5 * (f0 + f1);
        matchSegment (a, b, valueAt, gain, add, f0, fm, depth + 1);
        matchSegment (a, b, valueAt, gain, add, fm, f1, depth + 1);
        return;
    }
    add (a.time + (b.time - a.time) * f1, (float) v1);
}

// A Live envelope's events as the target's 0…1 values in time order (`add (beats, value)`), as LYNX joins them with
// straight pieces: on / off and choices hold until the next event; the mixer's gains follow Live's fader travel and a
// curved segment its bend, cut until the pieces match (matchSegment). Shared by the arrangement envelopes and, since
// round 190ug, the MIDI clips' clip envelopes.
template <typename Add>
void curvePoints (const Target& target, const std::vector<LiveEvent>& events, bool stepped, const Add& add)
{
    if (events.empty())
        return;
    const std::function<float (double)> to = [&target] (double v) {
        return target.law ? std::clamp (target.law (v), 0.0f, 1.0f) : mapValue (target.map, v);
    };
    const auto gain = ! target.law && (target.map == ValueMap::fader || target.map == ValueMap::send);
    add (events.front().time, to (events.front().value));
    for (std::size_t k = 1; k < events.size(); ++k)
    {
        const auto& prev = events[k - 1];
        const auto& next = events[k];
        if (stepped)
        {
            // on / off and choices hold their value until the next event
            if (next.time > prev.time)
                add (next.time, to (prev.value));
            add (next.time, to (next.value));
            continue;
        }
        if (next.time <= prev.time || prev.value == next.value)
            add (next.time, to (next.value));
        else if (gain)
        {
            // along Live's fader travel (a send's fader sits 6 dB lower)
            const auto send = target.map == ValueMap::send;
            const auto p0 = livefader::positionOfGain (prev.value, send), p1 = livefader::positionOfGain (next.value, send);
            matchSegment (
                prev, next, [&] (double f) { return mapValue (target.map, livefader::gainAt (p0 + (p1 - p0) * segmentShape (prev, f), send)); },
                true, add);
        }
        else if (prev.curved)
        {
            const auto v0 = (double) to (prev.value), v1 = (double) to (next.value);
            matchSegment (prev, next, [&] (double f) { return v0 + (v1 - v0) * segmentShape (prev, f); }, false, add);
        }
        else
            add (next.time, to (next.value));
    }
}

void addAutomation (Ctx& ctx, const Element& envelopes, const std::string& owner, int& automationRow)
{
    std::set<std::string> seen;
    for (const auto& env : envelopes.path ("Envelopes").children ("AutomationEnvelope"))
    {
        const auto id = env.path ("EnvelopeTarget/PointeeId").attr ("Value");
        // round 190xe [LIVE 12.4.16 renders of 190ug's s2 sets]: of two envelopes on one parameter Live plays the first
        // (the default set's one-event tempo envelope at 120 BPM before a 120 → 140 ramp added after it: Live stays at 120)
        if (! seen.insert (id).second)
            continue;
        // the time signature and its changes along the Arrangement (round 190cg): EnumEvents holding the signature
        // code, the first one "before the song" [DATA: every stored set has that one event, Value = Manual]; each later
        // one becomes a time signature marker [INFERRED: Time in beats as in every other envelope]
        if (! id.empty() && id == ctx.signatureTarget)
        {
            for (const auto& e : env.path ("Automation/Events").children())
            {
                int num = 4, den = 4;
                const auto time = numberAttr (e, "Time");
                if (e.name() != "EnumEvent" || time <= 0.0 || ! alsTimeSignature (wholeOf (numberAttr (e, "Value")), num, den))
                    continue;
                Marker m;
                m.tick = ticksOf (time);
                m.numerator = num;
                m.denominator = den;
                m.action = Marker::timeSignature;
                ctx.song.addMarker (m);
            }
            continue;
        }
        const auto it = ctx.targets.find (id);
        if (it == ctx.targets.end())
        {
            if (ctx.explained.count (id) == 0)
                ctx.note (&FlpImportReport::notReproduced, "Automation of a device parameter (" + owner + ")");
            continue;
        }
        bool stepped = false;
        auto events = eventsOf (env.path ("Automation/Events"), stepped);
        if (events.empty())
            continue;
        // the "before the song" point: the value at the start
        for (auto& e : events)
            if (e.time <= beforeSongTime + 1.0)
                e.time = 0.0;
        const auto& target = it->second;
        if (events.size() == 1)
        {
            // a single value: Live plays the envelope's value, not the control's own setting (round als190ka: Live's
            // default set holds Tempo Manual 100 under a one-event envelope of 120, and plays at 120). The mixer's
            // controls and the tempo take it as their setting; other parameters keep theirs (as before)
            const auto v = events.front().value;
            const auto& t = target.target;
            const auto track = t.index >= 0 && t.index < (int) ctx.song.mixer.size() ? &ctx.song.mixer[(std::size_t) t.index] : nullptr;
            if (t.kind == AutomationTargetKind::tempo)
                ctx.song.bpm = std::clamp (v, minTempo, maxTempo);
            else if (t.kind == AutomationTargetKind::mixerVolume && track != nullptr && ! target.law)
                track->volume = mapValue (target.map, v);
            else if (t.kind == AutomationTargetKind::mixerPan && track != nullptr && ! target.law)
                track->pan = (float) std::clamp (v, -1.0, 1.0);
            else if (t.kind == AutomationTargetKind::mixerSend && track != nullptr && ! target.law)
                for (auto& send : track->sends)
                    if (send.target == t.slot)
                        send.level = v > minusInfGain * 1.0001 ? (float) std::min (v, (double) maxFaderGain) : 0.0f;
            continue;
        }
        Automation a;
        a.name = owner + " " + target.name;
        a.target = target.target;
        const auto first = std::max (0.0, events.front().time);
        curvePoints (target, events, stepped, [&a, first] (double t, float v) { a.points.push_back ({ ticksOf (std::max (0.0, t) - first), v, 0.0f }); });
        ctx.song.automations.push_back (std::move (a));
        Clip c;
        c.kind = ClipKind::automation;
        c.automation = (int) ctx.song.automations.size() - 1;
        c.track = automationRow++;
        c.start = ticksOf (first);
        c.length = std::max<std::int64_t> (ppq, ctx.song.automations.back().points.back().tick);
        ctx.song.playlist.push_back (c);
    }
}

// Round 190ug: what an envelope target that LYNX has no target for is, for the import report: a modulation target (Live's
// relative clip modulation: arrangement clips and audio parameters), a MIDI controller of the track (pitch bend, CCs)
// or another parameter (a device LYNX does not translate). Read once from the whole set.
std::string clipEnvelopeReason (Ctx& ctx, const std::string& id, std::map<std::string, std::string>& kinds)
{
    if (kinds.empty() && ctx.set)
    {
        kinds[""] = "";
        std::vector<Element> stack { ctx.set };
        while (! stack.empty())
        {
            const auto e = stack.back();
            stack.pop_back();
            const auto name = e.name();
            if (e.hasAttr ("Id"))
            {
                if (name.size() >= 16 && name.substr (name.size() - 16) == "ModulationTarget")
                    kinds[e.attr ("Id")] = "modulation";
                else if (name.rfind ("ControllerTargets.", 0) == 0)
                    kinds[e.attr ("Id")] = "midi";
            }
            for (const auto& k : e.children())
                stack.push_back (k);
        }
    }
    const auto it = kinds.find (id);
    if (it != kinds.end() && it->second == "modulation")
        return "Clip modulation envelopes of MIDI clips (Live's relative clip modulation; LYNX's pattern events set values)";
    if (it != kinds.end() && it->second == "midi")
        return "MIDI controller clip envelopes (pitch bend, controllers)";
    return "Clip envelopes of a device parameter LYNX does not translate";
}

// Round 190xe: what a relative clip modulation (a MIDI clip's envelope on a parameter's ModulationTarget) moves — the
// parameter's AutomationTarget Id, its own value (Manual) and its kind — read once from the whole set
struct ModulatedParam
{
    std::string automationId;
    double base = 0.0;
    bool utilityGain = false; // Utility's (StereoGain) Gain
};

const ModulatedParam* modulatedParamOf (Ctx& ctx, const std::string& modulationId, std::map<std::string, ModulatedParam>& params)
{
    if (params.empty() && ctx.set)
    {
        params[""] = {};
        std::vector<std::pair<Element, std::string>> stack { { ctx.set, std::string() } }; // (element, its parent's name)
        while (! stack.empty())
        {
            const auto [e, parent] = stack.back();
            stack.pop_back();
            if (const auto mod = e.child ("ModulationTarget"); mod && mod.hasAttr ("Id"))
                if (const auto aut = e.child ("AutomationTarget"); aut && aut.hasAttr ("Id"))
                {
                    ModulatedParam m;
                    m.automationId = aut.attr ("Id");
                    m.base = e.number ("Manual", 0.0);
                    m.utilityGain = e.name() == "Gain" && parent == "StereoGain";
                    params[mod.attr ("Id")] = m;
                }
            const std::string name (e.name());
            for (const auto& k : e.children())
                stack.push_back ({ k, name });
        }
    }
    const auto it = params.find (modulationId);
    return it != params.end() && ! it->second.automationId.empty() ? &it->second : nullptr;
}

// Round 190xe: a MIDI clip's relative modulation of its track's Volume or Pan, or of a Utility's Gain → the pattern's
// event lane of that control, as the values Live plays [LIVE 12.4.16 renders of 190ug's s6 / s6b: the Volume
// modulation m (−1 … 1) puts the fader at (1 + m)/2 of its place, as on audio clips (−17.0 dB at m = 0 from 0 dB),
// and Utility's Gain knob the same way along its own travel (core/LiveFader.h)]. Pan: the track's pan plus m
// [ASSUMED beyond a centred pan: 190ug's renders pan from the centre]. The value moves on a 1/32-beat grid (m straight
// between the points); at the end of each pass the control goes back to its own value (Live's modulation ends with the
// clip). False: not a kind LYNX plays (listed by the caller).
bool addModulationLane (Ctx& ctx, Pattern& pattern, const Ctx::PendingClipEnvelopes& pending, const Element& env, const ModulatedParam& mod)
{
    const auto it = ctx.targets.find (mod.automationId);
    if (it == ctx.targets.end())
        return false;
    // the clip's own absolute envelope of the same control holds that lane (the two together stay listed)
    for (const auto& other : pending.clip.path ("Envelopes/Envelopes").children ("ClipEnvelope"))
        if (other.path ("EnvelopeTarget/PointeeId").attr ("Value") == mod.automationId)
            return false;
    const auto& target = it->second;
    std::function<float (double)> valueOf; // m → the target's 0…1
    double neutral = 1.0;                  // the m that leaves the control at its own value
    if (target.target.kind == AutomationTargetKind::mixerVolume && ! target.law && target.map == ValueMap::fader)
    {
        const auto p0 = livefader::positionOfGain (mod.base, false);
        valueOf = [p0] (double m) { return mapValue (ValueMap::fader, livefader::gainAt (p0 * (1.0 + std::clamp (m, -1.0, 1.0)) * 0.5, false)); };
    }
    else if (target.target.kind == AutomationTargetKind::mixerPan && ! target.law)
    {
        const auto base = mod.base;
        valueOf = [base] (double m) { return mapValue (ValueMap::pan, std::clamp (base + m, -1.0, 1.0)); };
        neutral = 0.0;
    }
    else if (mod.utilityGain && target.law)
    {
        const auto q0 = livefader::utilityPosition (mod.base);
        const auto law = target.law;
        valueOf = [q0, law] (double m) { return std::clamp (law (livefader::utilityGainAt (q0 * (1.0 + std::clamp (m, -1.0, 1.0)) * 0.5)), 0.0f, 1.0f); };
    }
    else
        return false;
    bool stepped = false;
    auto events = eventsOf (env.path ("Automation/Events"), stepped, true); // (round 190xe: a modulation envelope's first event is its "before the song" one)
    if (events.empty())
        return false;
    bool curved = false;
    for (auto& e : events)
    {
        e.time = std::max (0.0, e.time);
        curved = curved || e.curved;
    }
    const auto mAt = [&events] (double t) {
        if (t <= events.front().time)
            return events.front().value;
        const auto next = std::upper_bound (events.begin(), events.end(), t, [] (double x, const LiveEvent& p) { return x < p.time; });
        if (next == events.end())
            return events.back().value;
        const auto& a = *(next - 1);
        return next->time <= a.time ? next->value : a.value + (next->value - a.value) * (t - a.time) / (next->time - a.time);
    };
    constexpr std::int64_t step = ppq / 32;
    constexpr float resolution = 1.0f / 512.0f;
    auto& lane = eventedit::laneFor (pattern, target.target);
    const auto own = valueOf (neutral);
    for (const auto& pass : pending.passes)
    {
        const auto t0 = ticksOf (pass.at), t1 = ticksOf (pass.at + (pass.to - pass.from));
        if (t1 <= t0)
            continue;
        float last = -1.0f;
        for (auto t = t0; t < t1; t += step)
        {
            const auto v = valueOf (mAt (pass.from + (double) (t - t0) / ppq));
            if (t == t0 || std::abs (v - last) >= resolution)
            {
                eventedit::setEvent (lane, t, v);
                last = v;
            }
        }
        if (t1 - 1 > t0)
            eventedit::setEvent (lane, t1 - 1, own);
    }
    ctx.note (&FlpImportReport::approximated, "Clip modulation of the track's Volume / Pan or a Utility's Gain in MIDI clips (as the values Live plays, "
                                               "from the control's own setting; its arrangement automation is not added)");
    if (curved)
        ctx.note (&FlpImportReport::approximated, "Curved clip modulation segments (straight in LYNX)");
    return true;
}

// Round 190ug: a MIDI clip's clip envelopes → its pattern's event lanes. A Session clip's envelope is absolute automation
// of a control of its track while the clip plays [DATA: Live 12.4's demo set "Patience": 400+ on rack macros, sends and
// devices of its Session MIDI clips; LIVE 12.4: the round's probe set s1 saved by Live]. LYNX's pattern events are the
// same thing: a lane drives its target while the pattern plays and holds each value until the next event (FL's pattern
// events; Session Record writes moved controls into them since round 190mx). Each pass of the clip content the pattern
// holds gets the envelope from that pass's start (the envelope loops with the clip). The envelope is joined as the
// arrangement's (curvePoints: fader travel, bends) and written as events on a 1/32-beat grid wherever the value moved
// by 1/512 of the travel or more, plus each of its points.
void addClipEnvelopeLanes (Ctx& ctx)
{
    constexpr std::int64_t step = ppq / 32;
    constexpr float resolution = 1.0f / 512.0f;
    std::map<std::string, std::string> kinds;
    std::map<std::string, ModulatedParam> modulated;
    for (const auto& pending : ctx.clipEnvelopeLanes)
    {
        if (pending.pattern < 0 || pending.pattern >= (int) ctx.song.patterns.size())
            continue;
        auto& pattern = ctx.song.patterns[(std::size_t) pending.pattern];
        std::set<std::string> seen;
        for (const auto& env : pending.clip.path ("Envelopes/Envelopes").children ("ClipEnvelope"))
        {
            const auto id = env.path ("EnvelopeTarget/PointeeId").attr ("Value");
            if (! seen.insert (id).second) // (round 190xe: the first envelope of a parameter is the one Live plays)
                continue;
            if (const auto* mod = modulatedParamOf (ctx, id, modulated); mod != nullptr && addModulationLane (ctx, pattern, pending, env, *mod))
                continue;
            const auto it = ctx.targets.find (id);
            if (it == ctx.targets.end() || it->second.target.kind == AutomationTargetKind::none || it->second.target.kind == AutomationTargetKind::tempo)
            {
                if (ctx.explained.count (id) == 0)
                    ctx.note (&FlpImportReport::notReproduced, clipEnvelopeReason (ctx, id, kinds));
                continue;
            }
            bool stepped = false;
            auto events = eventsOf (env.path ("Automation/Events"), stepped);
            for (auto& e : events)
                e.time = std::max (0.0, e.time); // (a "before the song" event: the value at the start)
            if (events.empty())
                continue;
            std::vector<std::pair<double, float>> points; // (clip beats, 0…1)
            curvePoints (it->second, events, stepped, [&points] (double t, float v) { points.push_back ({ t, v }); });
            const auto valueAt = [&points] (double t) {
                if (t <= points.front().first)
                    return points.front().second;
                const auto next = std::upper_bound (points.begin(), points.end(), t, [] (double x, const auto& p) { return x < p.first; });
                if (next == points.end())
                    return points.back().second;
                const auto& b = *next;
                const auto& a = *(next - 1);
                return b.first <= a.first ? b.second : (float) (a.second + (b.second - a.second) * (t - a.first) / (b.first - a.first));
            };
            auto& lane = eventedit::laneFor (pattern, it->second.target);
            for (const auto& pass : pending.passes)
            {
                const auto t0 = ticksOf (pass.at), t1 = ticksOf (pass.at + (pass.to - pass.from));
                if (t1 <= t0 || (t1 - t0) / step > (1 << 20)) // (round 190yb: a clip of more than 32768 beats: damaged)
                    continue;
                const auto contentAt = [&] (std::int64_t tick) { return pass.from + (double) (tick - t0) / ppq; };
                std::vector<std::int64_t> ticks;
                for (auto t = t0; t < t1; t += step)
                    ticks.push_back (t);
                for (const auto& [beat, v] : points)
                    if (beat > pass.from && beat < pass.to)
                        ticks.push_back (t0 + ticksOf (beat - pass.from));
                std::sort (ticks.begin(), ticks.end());
                ticks.erase (std::unique (ticks.begin(), ticks.end()), ticks.end());
                const auto pointTicks = alsPointTicks (points, pass.from, t0); // (sorted; round 192f)
                float last = -1.0f;
                for (const auto t : ticks)
                {
                    if (t >= t1)
                        break;
                    const auto v = valueAt (contentAt (t));
                    const auto onPoint = std::binary_search (pointTicks.begin(), pointTicks.end(), t);
                    if (t == t0 || onPoint || std::abs (v - last) >= resolution)
                    {
                        eventedit::setEvent (lane, t, std::clamp (v, 0.0f, 1.0f));
                        last = v;
                    }
                }
            }
            ctx.note (&FlpImportReport::converted, "Clip envelopes of MIDI clips (the pattern's events, as Live's Session automation)");
        }
        eventedit::removeEmptyLanes (pattern);
    }
}

void registerMixerTargets (Ctx& ctx, const Element& mixer, int insert, const std::string& name)
{
    if (const auto id = targetId (mixer.child ("Volume")); ! id.empty())
        ctx.targets[id] = { AutomationTarget { AutomationTargetKind::mixerVolume, insert, 0, 0 }, ValueMap::fader, "volume", {} };
    if (const auto id = targetId (mixer.child ("Pan")); ! id.empty())
        ctx.targets[id] = { AutomationTarget { AutomationTargetKind::mixerPan, insert, 0, 0 }, ValueMap::pan, "pan", {} };
    // (issue #193) the track's on / off switch: LYNX's mixer mute has no automation, so it is named on its own
    if (const auto id = targetId (mixer.child ("Speaker")); ! id.empty() && ctx.automated.count (id) != 0)
    {
        ctx.note (&FlpImportReport::notReproduced, "Track on / off automation (" + name + ": LYNX's mute is not automated; the track stays as saved)");
        ctx.explained.insert (id);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Session view → the clip grid (round 181c). Each track's ClipSlotList holds one ClipSlot per scene [DATA: section 5];
// launch settings use the numbers read in Live 12's Clip View [LIVE: REA_rodada181a.md]. A grid clip plays one pass of
// what Live loops: a looping clip becomes its loop region with the slot's Loop on, a one-shot its start…end span.
void sessionToGrid (Ctx& ctx, const Element& set, const std::vector<Element>& tracks, const std::vector<int>& rowOf,
                    const std::vector<int>& channelOf, const std::vector<int>& insertOf, const std::vector<Element>& scenes)
{
    auto& song = ctx.song;
    bool any = false;
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        const auto kind = tracks[i].name();
        if (rowOf[i] < 0 || (kind != "MidiTrack" && kind != "AudioTrack"))
            continue;
        const auto list = tracks[i].path ("DeviceChain/MainSequencer/ClipSlotList").children ("ClipSlot");
        for (std::size_t s = 0; s < list.size(); ++s)
        {
            if ((int) s >= launcher::maxScenes)
            {
                ctx.note (&FlpImportReport::notReproduced, "Session scenes past LYNX's grid limit");
                break;
            }
            bool placed = false;
            for (const auto& clip : list[s].path ("ClipSlot/Value").children())
            {
                if (clip.name() != "MidiClip" && clip.name() != "AudioClip")
                    continue;
                const auto own = loopOf (clip);
                auto body = own;
                double lead = 0.0; // round 190hr: the Start marker inside the loop (StartRelative) → ClipGridSlot::startMarker
                if (own.on)
                {
                    body.start = own.loopStart;
                    body.end = own.loopEnd;
                    if (own.start > own.loopStart + 1e-6 && own.start < own.loopEnd - 1e-6)
                        lead = own.start - own.loopStart;
                    else if (std::abs (own.start - own.loopStart) > 1e-6)
                        ctx.note (&FlpImportReport::approximated, "Session clip whose start marker is before its loop (it starts at the loop start)");
                }
                body.on = false; // one pass: the grid's Loop repeats the clip
                auto length = body.end - body.start;
                if (clip.name() == "AudioClip" && ! clip.boolean ("IsWarped", true))
                {
                    length *= song.bpm / 60.0; // an unwarped clip's loop values are seconds [DATA]
                    lead *= song.bpm / 60.0;
                }
                if (length <= 1e-9)
                    continue;
                std::vector<Clip> made;
                if (clip.name() == "MidiClip" && channelOf[i] >= 0)
                    addMidiClip (ctx, clip, rowOf[i], channelOf[i], 0.0, length, &made, &body);
                else if (clip.name() == "AudioClip")
                {
                    clipEnvelopeTargets (ctx, tracks[i]);
                    addAudioClip (ctx, clip, rowOf[i], insertOf[i], 0.0, length, song.mixer[(std::size_t) insertOf[i]].name, &made, &body);
                }
                if (made.empty())
                    continue;
                const auto id = launcher::setClip (song, rowOf[i], (int) s, made.front());
                if (id < 0)
                {
                    ctx.note (&FlpImportReport::notReproduced, "Session clips past LYNX's grid limits");
                    continue;
                }
                auto& slot = song.clipGrid->slots[(std::size_t) id];
                slot.name = clip.value ("Name");
                slot.colour = alsImportColour (wholeOf (clip.number ("Color", -1)));
                slot.mode = (LaunchMode) std::clamp (wholeOf (clip.number ("LaunchMode", 0)), 0, 3);
                slot.quant = (LaunchQuant) std::clamp (wholeOf (clip.number ("LaunchQuantisation", 0)), 0, 14);
                slot.legato = clip.boolean ("Legato", false);
                slot.loop = own.on;
                slot.follow = followOf (clip.child ("FollowAction"));
                if (lead > 1e-9 && made.front().length > 1)
                    slot.startMarker = std::clamp<std::int64_t> ((std::int64_t) std::llround (lead * ppq), 0, made.front().length - 1);
                // round 190hr: the MIDI clip's own scale (ScaleInformation, Scale Mode = IsInKey) where it differs from
                // the project's key
                if (clip.name() == "MidiClip" && clip.child ("ScaleInformation"))
                {
                    slot.scaleOn = clip.boolean ("IsInKey", false);
                    if (const auto mine = liveScaleOf (clip)) // (the same as the project's key: cleared once that is known)
                    {
                        slot.ownScale = true;
                        slot.scaleRoot = (std::int8_t) mine->root;
                        slot.scaleIndex = (std::int16_t) mine->flScale;
                    }
                }
                any = placed = true;
                break; // one clip per slot
            }
            if (! placed && ! list[s].boolean ("HasStop", true))
            {
                launcher::ensureGrid (song);
                launcher::setStopButton (song, rowOf[i], (int) s, false);
            }
        }
    }
    if (! any)
    {
        song.clipGrid.reset(); // only stop buttons, no clip: a set without Session clips adds no grid
        return;
    }
    auto& grid = launcher::ensureGrid (song);
    if (grid.scenes.size() < scenes.size())
        grid.scenes.resize (std::min<std::size_t> (scenes.size(), (std::size_t) launcher::maxScenes));
    for (std::size_t s = 0; s < scenes.size() && s < grid.scenes.size(); ++s)
    {
        auto& sc = grid.scenes[s];
        sc.name = scenes[s].value ("Name");
        sc.colour = alsImportColour (wholeOf (scenes[s].number ("Color", -1)));
        if (scenes[s].boolean ("IsTempoEnabled", false))
            sc.tempo = std::clamp (scenes[s].number ("Tempo", 120), 10.0, 999.0);
        int n = 4, d = 4;
        if (scenes[s].boolean ("IsTimeSignatureEnabled", false) && alsTimeSignature (wholeOf (scenes[s].number ("TimeSignatureId", 201)), n, d))
        {
            sc.beatsPerBar = n;
            sc.beatUnit = session::sceneBeatUnit (d); // (round 190em: the scene keeps its denominator)
        }
        // round 190lr (DL-14): the scene's follow action, read as a clip's
        if (const auto f = scenes[s].child ("FollowAction"))
            sc.follow = followOf (f);
    }
    // the set-wide value has no Global entry: a clip's number is that + 1 [LIVE: 9 = 1/8 = clip 10]
    grid.globalQuant = (LaunchQuant) std::clamp (plusWithin (wholeOf (set.number ("GlobalQuantisation", 4)), 1), 1, 14);
}
} // namespace

// ---------------------------------------------------------------------------------------------------------------

bool alsTimeSignature (int code, int& numerator, int& denominator) noexcept
{
    if (code < 0 || code > 494)
        return false;
    numerator = code % 99 + 1;
    denominator = 1 << (code / 99);
    return true;
}

int alsTimeSignatureCode (int numerator, int denominator) noexcept
{
    int log = 0;
    while ((1 << log) < denominator && log < 4)
        ++log;
    return std::clamp (numerator, 1, 99) - 1 + 99 * log;
}

std::array<std::uint8_t, 16> alsVst3ClassId (const std::array<std::int32_t, 4>& f) noexcept
{
    // COM-compatible FUID memory layout (Windows): l1 little-endian, l2's halves swapped and little-endian, l3 and l4
    // big-endian — the inverse of PluginHost's vst3NormalisedHash grouping
    std::array<std::uint8_t, 16> d {};
    const auto l1 = (std::uint32_t) f[0], l2 = (std::uint32_t) f[1], l3 = (std::uint32_t) f[2], l4 = (std::uint32_t) f[3];
    d[0] = (std::uint8_t) l1; d[1] = (std::uint8_t) (l1 >> 8); d[2] = (std::uint8_t) (l1 >> 16); d[3] = (std::uint8_t) (l1 >> 24);
    d[4] = (std::uint8_t) (l2 >> 16); d[5] = (std::uint8_t) (l2 >> 24); d[6] = (std::uint8_t) l2; d[7] = (std::uint8_t) (l2 >> 8);
    for (int k = 0; k < 4; ++k)
    {
        d[(std::size_t) (8 + k)] = (std::uint8_t) (l3 >> (24 - 8 * k));
        d[(std::size_t) (12 + k)] = (std::uint8_t) (l4 >> (24 - 8 * k));
    }
    return d;
}

std::array<std::int32_t, 4> alsVst3Fields (const std::array<std::uint8_t, 16>& d) noexcept
{
    const auto make = [] (std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t e) { return (a << 24) | (b << 16) | (c << 8) | e; };
    return { (std::int32_t) make (d[3], d[2], d[1], d[0]), (std::int32_t) make (d[5], d[4], d[7], d[6]),
             (std::int32_t) make (d[8], d[9], d[10], d[11]), (std::int32_t) make (d[12], d[13], d[14], d[15]) };
}

std::vector<std::uint8_t> alsHexDecode (const std::string& text)
{
    std::vector<std::uint8_t> out;
    out.reserve (text.size() / 2);
    int hi = -1;
    for (const auto c : text)
    {
        int v;
        if (c >= '0' && c <= '9') v = c - '0';
        else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
        else if (c == ' ' || c == '\t' || c == '\n' || c == '\r') continue;
        else return {};
        if (hi < 0)
            hi = v;
        else
        {
            out.push_back ((std::uint8_t) (hi * 16 + v));
            hi = -1;
        }
    }
    return hi < 0 ? out : std::vector<std::uint8_t> {};
}

std::string alsHexEncode (const std::vector<std::uint8_t>& bytes, std::size_t lineBytes)
{
    static const char* digits = "0123456789ABCDEF";
    std::string out;
    out.reserve (bytes.size() * 2 + bytes.size() / std::max<std::size_t> (1, lineBytes) * 2);
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        if (lineBytes > 0 && i > 0 && i % lineBytes == 0)
            out += '\n';
        out += digits[bytes[i] >> 4];
        out += digits[bytes[i] & 15];
    }
    return out;
}

// LYNX's own 70-colour approximation of a 14 × 5 hue grid (columns: hues, the last one greys; rows: from light to
// dark). Not Live's colour values: only the hue order, so imported tracks keep their colour families.
std::uint32_t alsColour (int index) noexcept
{
    if (index < 0 || index >= 70)
        return 0;
    const auto col = index % 14, row = index / 14;
    static const float light[5] = { 0.72f, 0.60f, 0.48f, 0.38f, 0.28f };
    static const float sat[5] = { 0.75f, 0.85f, 0.70f, 0.55f, 0.45f };
    const auto l = light[row];
    const auto s = col == 13 ? 0.0f : sat[row];
    const auto h = (float) col / 13.0f * 330.0f; // red → magenta
    const auto c = (1.0f - std::abs (2.0f * l - 1.0f)) * s;
    const auto x = c * (1.0f - std::abs (std::fmod (h / 60.0f, 2.0f) - 1.0f));
    const auto m = l - c / 2.0f;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    const auto to8 = [m] (float v) { return (std::uint32_t) std::clamp ((int) std::lround ((v + m) * 255.0f), 0, 255); };
    return 0xFF000000u | (to8 (r) << 16) | (to8 (g) << 8) | to8 (b);
}

// Round 190ig (round 190ia CL-6, owner decision "go with recommended", reversible): Live 12.4's own 70 clip / track
// colours, index 0..69, read from "Ableton Live 12 Trial.exe" 12.4 (the code that fills the palette: `mov dword
// [rax + 0x230 + 4 * i], 0xFFRRGGBB` at file offsets 0x345D026.., indices 60..69 stored right after at +0x460..; the
// 13 colours round 190ia measured on screen in the "Patience" demo set — indices 2, 3, 25, 32..36, 41, 42, 50, 52, 55 —
// match). Used for .als imports while the Clip-launch layout shows; the Pattern and Simple layouts keep alsColour's
// approximation, so their imports are unchanged. Colour values are data, not artwork (round 190ia's note).
// Round 190oo (design review CS O-1, owner decision "Live's measured colour table for .als imports"): every .als import
// takes Live's own colours, in every layout — a set keeps the colours Live showed. Re-checked 11-21 against the
// "Ableton Live 12 Trial.exe" 12.4 on this PC (the same 70 values at the same offsets, s/livecolours.py) and against
// Live's screen (round 190ia's 13 swatches). alsColour stays for old exports' nearest-index lookup.
std::uint32_t alsLiveColour (int index) noexcept
{
    static constexpr std::uint32_t live[70] = {
        0xffff94a6, 0xffffa529, 0xffcc9927, 0xfff7f47c, 0xffbffb00, 0xff1aff2f, 0xff25ffa8, 0xff5cffe8, 0xff8bc5ff, 0xff5480e4, 0xff92a7ff, 0xffd86ce4, 0xffe553a0, 0xffffffff,
        0xffff3636, 0xfff66c03, 0xff99724b, 0xfffff034, 0xff87ff67, 0xff3dc300, 0xff00bfaf, 0xff19e9ff, 0xff10a4ee, 0xff007dc0, 0xff886ce4, 0xffb677c6, 0xffff39d4, 0xffd0d0d0,
        0xffe2675a, 0xffffa374, 0xffd3ad71, 0xffedffae, 0xffd2e498, 0xffbad074, 0xff9bc48d, 0xffd4fde1, 0xffcdf1f8, 0xffb9c1e3, 0xffcdbbe4, 0xffae98e5, 0xffe5dce1, 0xffa9a9a9,
        0xffc6928b, 0xffb78256, 0xff99836a, 0xffbfba69, 0xffa6be00, 0xff7db04d, 0xff88c2ba, 0xff9bb3c4, 0xff85a5c2, 0xff8393cc, 0xffa595b5, 0xffbf9fbe, 0xffbc7196, 0xff7b7b7b,
        0xffaf3333, 0xffa95131, 0xff724f41, 0xffdbc300, 0xff85961f, 0xff539f31, 0xff0a9c8e, 0xff236384, 0xff1a2f96, 0xff2f52a2, 0xff624bad, 0xffa34bad, 0xffcc2e6e, 0xff3c3c3c,
    };
    return index >= 0 && index < 70 ? live[index] : 0;
}

std::uint32_t alsImportColour (int index) noexcept
{
    return alsLiveColour (index); // (round 190oo CS O-1: Live's table in every layout)
}

int alsColourIndex (std::uint32_t argb) noexcept
{
    if (argb == 0)
        return -1;
    for (int i = 0; i < 70; ++i) // (a colour imported with Live's table goes back to its own index)
        if (alsLiveColour (i) == (argb | 0xFF000000u))
            return i;
    auto best = 0;
    auto bestD = 1 << 30;
    for (int i = 0; i < 70; ++i)
    {
        const auto c = alsColour (i);
        const auto dr = (int) ((c >> 16) & 255) - (int) ((argb >> 16) & 255), dg = (int) ((c >> 8) & 255) - (int) ((argb >> 8) & 255),
                   db = (int) (c & 255) - (int) (argb & 255);
        if (const auto d = dr * dr + dg * dg + db * db; d < bestD)
        {
            bestD = d;
            best = i;
        }
    }
    return best;
}

bool isAlsData (const std::uint8_t* data, std::size_t size)
{
    std::string head;
    if (gzip::isGzip (data, size))
    {
        // only the start is needed: inflate a bounded prefix (round 191d, B18: it inflated the whole set, up to 512 MB,
        // for a sniff of 512 bytes)
        const auto all = gzip::decompressPrefix (data, size, 512);
        if (! all)
            return false;
        head.assign (all->begin(), all->begin() + (std::ptrdiff_t) std::min<std::size_t> (all->size(), 512));
    }
    else
        head.assign (data, data + std::min<std::size_t> (size, 512));
    return head.find ("<Ableton") != std::string::npos;
}

namespace
{
bool parseSet (const std::vector<std::uint8_t>& bytes, xml::Document& doc, std::string* error)
{
    std::string text;
    if (gzip::isGzip (bytes.data(), bytes.size()))
    {
        auto raw = gzip::decompress (bytes.data(), bytes.size());
        if (! raw)
        {
            if (error != nullptr)
                *error = "the set is damaged (it could not be decompressed)";
            return false;
        }
        text.assign (raw->begin(), raw->end());
    }
    else
        text.assign (bytes.begin(), bytes.end());
    std::string why;
    if (! doc.parse (std::move (text), &why))
    {
        if (error != nullptr)
            *error = "the set is damaged (" + why + ")";
        return false;
    }
    return true;
}

void collectPlugins (const Element& e, std::vector<FlpPluginUse>& out)
{
    for (const auto& c : e.children())
    {
        if (c.name() == "PluginDevice")
        {
            if (auto p = pluginOf (c))
            {
                const auto desc = c.child ("PluginDesc");
                // VST3 DeviceType 1 = instrument; VST2 Category 2 = kPlugCategSynth [LIVE: 2 / 1 for an effect]
                const auto instrument = wholeOf (desc.number ("Vst3PluginInfo/DeviceType", 0)) == 1 || wholeOf (desc.number ("VstPluginInfo/Category", 0)) == 2;
                out.push_back ({ std::move (*p), instrument });
            }
            continue;
        }
        collectPlugins (c, out);
    }
}
} // namespace

std::optional<Song> importAls (const std::vector<std::uint8_t>& bytes, const AlsImportOptions& options, std::string* error)
{
    xml::Document doc;
    if (! parseSet (bytes, doc, error))
        return std::nullopt;
    return importAlsXml (doc, options, error);
}

namespace
{
// ---- Rack presets (.adg) as a set holds the rack (round 190hr) ---------------------------------------------------
// [DATA, Live 12.4's Core Library: 1,071 .adg, every one] A rack preset keeps its chains apart from the rack device:
// GroupDevicePreset/Device holds the rack element with an EMPTY Branches list, and BranchPresets one
// <Kind>BranchPreset per chain {Name (a plain string), IsSoloed, DevicePresets (AbletonDevicePreset{…, Device} or a
// nested GroupDevicePreset per device), MixerPreset (AbletonDevicePreset{Device: Audio/MidiBranchMixerDevice}),
// BranchSelectorRange, SessionViewBranchWidth, DocumentColorIndex, AutoColored, AutoColorScheme, SourceContext,
// ZoneSettings (Instrument / MIDI: KeyRange + VelocityRange; Drum: ReceivingNote, SendingNote, ChokeGroup)};
// ReturnBranchPresets the Drum Rack's return chains (AudioEffectBranchPreset). [SCHEMA lines 241-252, 1860-1872,
// 2760-2766, 2915-2927, 4611-4623.] The set form (a track's rack) has the chains as Branches/<Kind>Branch{Name{…},
// DeviceChain/<chain kind>/Devices, MixerDevice (the same members as the BranchMixerDevice), ZoneSettings or, on a Drum
// Rack pad, BranchInfo}. rackFrom reads the set form: a preset's rack is rewritten into it first.
void emitXml (const Element& e, std::string& out, std::string_view name = {})
{
    out += '<';
    out += name.empty() ? e.name() : name;
    for (const auto& [k, v] : e.attributes())
        out += ' ' + k + "=\"" + xml::escape (v) + '"';
    const auto kids = e.children();
    const auto text = e.text();
    if (kids.empty() && text.empty())
    {
        out += "/>";
        return;
    }
    out += '>';
    out += xml::escape (text);
    for (const auto& k : kids)
        emitXml (k, out);
    out += "</";
    out += name.empty() ? e.name() : name;
    out += '>';
}

void emitValue (std::string& out, std::string_view name, const std::string& value)
{
    out += '<';
    out += name;
    out += " Value=\"" + xml::escape (value) + "\"/>";
}

void deviceFromPreset (const Element& preset, std::string& out, int depth);

// A chain's devices: each DevicePresets entry's device (a nested rack preset rewritten in turn)
void presetDevices (const Element& branchPreset, std::string& out, int depth)
{
    for (const auto& p : branchPreset.path ("DevicePresets").children())
    {
        if (p.name() == "GroupDevicePreset")
            deviceFromPreset (p, out, depth + 1);
        else if (const auto d = p.path ("Device").children(); ! d.empty())
            emitXml (d.front(), out);
    }
}

void branchFromPreset (const Element& bp, int id, std::string& out, int depth)
{
    auto tag = std::string (bp.name());
    if (tag.size() > 6 && tag.compare (tag.size() - 6, 6, "Preset") == 0)
        tag.resize (tag.size() - 6);
    const auto chainKind = tag == "AudioEffectBranch" ? "AudioToAudioDeviceChain" : tag == "MidiEffectBranch" ? "MidiToMidiDeviceChain" : "MidiToAudioDeviceChain";
    out += "<" + tag + " Id=\"" + std::to_string (id) + "\">";
    const auto name = bp.value ("Name");
    out += "<Name>";
    emitValue (out, "EffectiveName", name);
    emitValue (out, "UserName", name);
    out += "</Name>";
    emitValue (out, "IsSoloed", bp.value ("IsSoloed", "false"));
    out += std::string ("<DeviceChain><") + chainKind + "><Devices>";
    presetDevices (bp, out, depth);
    out += std::string ("</Devices></") + chainKind + "></DeviceChain>";
    if (const auto range = bp.child ("BranchSelectorRange"))
        emitXml (range, out);
    emitValue (out, "Color", bp.value ("DocumentColorIndex", "0"));
    if (const auto mixer = bp.path ("MixerPreset").children(); ! mixer.empty())
        if (const auto device = mixer.front().path ("Device").children(); ! device.empty())
            emitXml (device.front(), out, "MixerDevice");
    if (const auto zones = bp.child ("ZoneSettings"))
        emitXml (zones, out, tag == "DrumBranch" ? "BranchInfo" : "ZoneSettings");
    out += "</" + tag + ">";
}

// The rack element of a GroupDevicePreset with its Branches (and a Drum Rack's ReturnBranches) filled from the presets
void deviceFromPreset (const Element& preset, std::string& out, int depth)
{
    const auto devices = preset.path ("Device").children();
    if (devices.empty())
        return;
    const auto rack = devices.front();
    out += '<';
    out += rack.name();
    for (const auto& [k, v] : rack.attributes())
        out += ' ' + k + "=\"" + xml::escape (v) + '"';
    out += '>';
    for (const auto& k : rack.children())
    {
        const auto name = k.name();
        if (depth < 8 && (name == "Branches" || name == "ReturnBranches") && k.children().empty())
        {
            const auto presets = preset.path (name == "Branches" ? "BranchPresets" : "ReturnBranchPresets").children();
            out += '<';
            out += name;
            out += '>';
            for (int i = 0; i < (int) presets.size(); ++i)
                branchFromPreset (presets[(std::size_t) i], i, out, depth);
            out += "</";
            out += name;
            out += '>';
        }
        else
            emitXml (k, out);
    }
    out += "</";
    out += rack.name();
    out += '>';
}

// The preset's device in the set form: `holder` keeps the rewritten text alive. Invalid for a file that is not a Live
// device or rack preset.
Element presetDevice (const xml::Document& doc, xml::Document& holder, std::string* why)
{
    const auto root = doc.root();
    if (root.name() != "Ableton" || root.child ("LiveSet"))
    {
        if (why != nullptr)
            *why = "not a Live device preset";
        return {};
    }
    // [DATA] an .adv holds the device element right under <Ableton> (or inside AbletonDevicePreset/Device); an .adg
    // holds GroupDevicePreset
    if (const auto group = root.child ("GroupDevicePreset"))
    {
        std::string text;
        deviceFromPreset (group, text, 0);
        if (text.empty() || ! holder.parse (std::move (text), why))
            return {};
        return holder.root();
    }
    const auto preset = root.child ("AbletonDevicePreset");
    const auto devices = preset ? preset.child ("Device").children() : root.children();
    if (devices.empty())
    {
        if (why != nullptr)
            *why = "the preset holds no device";
        return {};
    }
    return devices.front();
}
} // namespace

std::optional<LiveInstrumentPreset> importLiveInstrumentPreset (const std::vector<std::uint8_t>& bytes, const AlsImportOptions& options, std::string* error)
{
    const auto fail = [error] (const std::string& why) -> std::optional<LiveInstrumentPreset> {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    xml::Document doc, holder;
    if (! parseSet (bytes, doc, error))
        return std::nullopt;
    std::string why;
    const auto d = presetDevice (doc, holder, &why);
    if (! d)
        return fail (why.empty() ? "the preset could not be read" : why);
    const auto tag = std::string (d.name());
    if (tag == "MidiEffectGroupDevice" || isMidiEffect (tag))
        return fail ("a MIDI effect preset (LYNX has no live counterpart for Live's MIDI effects yet)");
    if (! isInstrumentDevice (tag) && tag != "InstrumentGroupDevice" && tag != "DrumGroupDevice"
        && ! (tag == "PluginDevice" && wholeOf (d.number ("PluginDesc/Vst3PluginInfo/DeviceType", 0)) == 1)
        && ! (tag == "PluginDevice" && wholeOf (d.number ("PluginDesc/VstPluginInfo/Category", 0)) == 2))
        return fail ("not an instrument preset");
    Ctx ctx (options);
    LiveInstrumentPreset out;
    out.name = d.value ("UserName");
    if (out.name.empty())
        out.name = deviceName (d);
    out.channel.name = out.name;
    if (! instrumentFrom (ctx, d, out.channel, nullptr, 1)) // (depth 1: no track-level automation to collect)
        return fail ("Live's " + deviceName (d) + " has no LYNX counterpart yet");
    out.rack = rack::isRack (out.channel);
    stampLiveOrigins (out.channel.patcher); // (round 190xe)
    return out;
}

std::optional<LiveDevicePreset> importLiveDevicePreset (const std::vector<std::uint8_t>& bytes, const AlsImportOptions& options, std::string* error)
{
    const auto fail = [error] (const std::string& why) -> std::optional<LiveDevicePreset> {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    xml::Document doc, holder;
    if (! parseSet (bytes, doc, error))
        return std::nullopt;
    // [SCHEMA] AbletonDevicePreset {OverwriteProtectionNumber, Device, PresetRef} (.adv); GroupDevicePreset {…, Device,
    // PresetRef, BranchPresets, ReturnBranchPresets} (.adg): the rack's chains are in BranchPresets (round 190hr: the
    // rack is rewritten into a set's form first; before, an .adg opened as a rack without chains)
    std::string why;
    const auto d = presetDevice (doc, holder, &why);
    if (! d)
        return fail (why.empty() ? "the preset could not be read" : why);
    const auto tag = std::string (d.name());
    Ctx ctx (options);
    LiveDevicePreset out;
    out.name = d.value ("UserName");
    if (tag == "AudioEffectGroupDevice")
    {
        out.slot = rack::makeRackSlot (RackDoc::Kind::audioEffect);
        out.slot.enabled = d.boolean ("On/Manual", true);
        if (! rackFrom (ctx, d, out.slot.patcher, 0))
            return fail ("the rack could not be read");
        out.rack = true;
        stampLiveOrigins (out.slot); // (round 190xe)
        return out;
    }
    if (tag == "PluginDevice")
    {
        const auto p = pluginOf (d);
        if (! p)
            return fail ("the plugin could not be read");
        out.slot.kind = EffectKind::plugin;
        out.slot.enabled = d.boolean ("On/Manual", true);
        out.slot.plugin.name = p->name;
        out.slot.plugin.foreign = *p;
        ctx.note (&FlpImportReport::converted, "Plugin: " + p->name);
        stampLiveOrigins (out.slot); // (round 190xe)
        return out;
    }
    if (isInstrumentDevice (tag) || isMidiEffect (tag) || tag == "InstrumentGroupDevice" || tag == "MidiEffectGroupDevice" || tag == "DrumGroupDevice")
        return fail ("an instrument or MIDI preset (only audio effects and Audio Effect Racks open as an insert effect)");
    if (! nativeEffectFrom (ctx, d, out.slot))
    {
        ctx.note (&FlpImportReport::droppedEffects, deviceName (d));
        return fail ("Live's " + deviceName (d) + " has no LYNX counterpart yet");
    }
    if (out.name.empty())
        out.name = deviceName (d);
    stampLiveOrigins (out.slot); // (round 190xe)
    return out;
}

std::vector<FlpPluginUse> alsForeignPlugins (const std::vector<std::uint8_t>& bytes)
{
    std::vector<FlpPluginUse> out;
    xml::Document doc;
    if (parseSet (bytes, doc, nullptr))
        collectPlugins (doc.root(), out);
    return out;
}

std::optional<Song> importAlsXml (const xml::Document& doc, const AlsImportOptions& options, std::string* error)
{
    const auto root = doc.root();
    const auto fail = [error] (const char* why) -> std::optional<Song> {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    if (root.name() != "Ableton" || ! root.child ("LiveSet"))
        return fail ("not a Live set");
    // Live 8 and later write MajorVersion 4 / 5; older sets are not XML at all
    if (const auto major = intOf (root.attr ("MajorVersion"), 0); major < 4)
        return fail ("this Live set version is not supported");

    Ctx ctx (options);
    auto& song = ctx.song;
    song.channels.clear();
    song.patterns.clear();
    song.playlist.clear();
    song.mixer = Song::defaultMixer (0);
    song.mode = PlayMode::song;
    song.arrangements = { Arrangement { "Arrangement", {}, 0, 0, {} } };

    const auto set = root.child ("LiveSet");
    ctx.set = set; // (round 190ug)
    auto main = set.child ("MainTrack"); // Live 12
    if (! main)
        main = set.child ("MasterTrack"); // Live 11 and older [BIN: MasterTrack legacy paths]
    const auto mainMixer = main.path ("DeviceChain/Mixer");
    song.bpm = std::clamp (mainMixer.number ("Tempo/Manual", 120), minTempo, maxTempo);
    if (const auto id = targetId (mainMixer.child ("Tempo")); ! id.empty())
    {
        ctx.targets[id] = { AutomationTarget { AutomationTargetKind::tempo, 0, 0, 0 }, ValueMap::tempo, "tempo", {} };
        // round als190ka: under a tempo envelope Live plays the envelope's value, not Tempo/Manual (Live's own default set
        // holds Manual 100 under a one-event envelope of 120 and plays at 120): the song starts at the envelope's first
        // value, which every unwarped clip's length is worked out with
        for (const auto& env : main.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
            if (env.path ("EnvelopeTarget/PointeeId").attr ("Value") == id)
            {
                bool stepped = false;
                if (const auto events = eventsOf (env.path ("Automation/Events"), stepped); ! events.empty())
                    song.bpm = std::clamp (events.front().value, minTempo, maxTempo);
                break; // (round 190xe: the first envelope of a parameter is the one Live plays)
            }
    }
    ctx.signatureTarget = targetId (mainMixer.child ("TimeSignature"));
    // the tempo envelope's shown range [DATA: Mixer/TempoAutomationViewBottom / Top, 60 and 200 in every stored set]
    if (const auto low = mainMixer.number ("TempoAutomationViewBottom", 0), high = mainMixer.number ("TempoAutomationViewTop", 0); high > low && low > 0)
    {
        song.tempoViewLow = std::clamp (low, minTempo, maxTempo);
        song.tempoViewHigh = std::clamp (high, song.tempoViewLow + 1.0, maxTempo);
    }
    int num = 4, den = 4;
    alsTimeSignature (wholeOf (mainMixer.number ("TimeSignature/Manual", 201)), num, den);
    // the song's meter, any denominator (round 190fg; before, a signature that was not n/4 became a marker at 0)
    if (meterUnit (den) == den && num >= 1 && num <= 32)
    {
        song.beatsPerBar = num;
        song.beatUnit = den;
    }
    else
    {
        Marker m;
        m.tick = 0;
        m.numerator = num;
        m.denominator = den;
        m.action = Marker::timeSignature;
        song.addMarker (m);
    }
    song.mixer[0].volume = mapValue (ValueMap::fader, mainMixer.number ("Volume/Manual", 1));
    song.mixer[0].pan = (float) mainMixer.number ("Pan/Manual", 0);
    registerMixerTargets (ctx, mainMixer, 0, "Main");
    readGroovePool (ctx, set, mainMixer); // (round 190fm)
    // round 190kc: Live's crossfader (Main's CrossFade -1..1, LiveSet/CrossfadeCurve 0..6) and its automation target
    song.crossfader = (float) std::clamp (mainMixer.number ("CrossFade/Manual", 0), -1.0, 1.0);
    song.crossfadeCurve = std::clamp (wholeOf (set.number ("CrossfadeCurve", 2)), 0, 6);
    if (const auto id = targetId (mainMixer.child ("CrossFade")); ! id.empty())
        ctx.targets[id] = { AutomationTarget { AutomationTargetKind::crossfader, 0, 0, 0 }, ValueMap::pan, "Crossfade", {} }; // (-1..1 → 0..1, as a pan)

    // tracks: one insert each (returns too), in order
    const auto tracks = set.child ("Tracks").children();
    // (round 190ed) the parameters an arrangement envelope moves
    for (const auto& owner : { main.child ("AutomationEnvelopes") })
        for (const auto& env : owner.path ("Envelopes").children ("AutomationEnvelope"))
            noteEnvelope (ctx, env);
    for (const auto& t : tracks)
        for (const auto& env : t.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
            noteEnvelope (ctx, env);
    // (round 190ug) and the ones a MIDI clip's clip envelope moves (Session automation): every MidiClip of a track, on the
    // arrangement, in its clip slots and on its take lanes
    for (const auto& t : tracks)
    {
        std::vector<Element> stack { t.child ("DeviceChain").child ("MainSequencer"), t.child ("TakeLanes") };
        while (! stack.empty())
        {
            const auto e = stack.back();
            stack.pop_back();
            if (! e)
                continue;
            if (e.name() == "MidiClip")
            {
                for (const auto& env : e.path ("Envelopes/Envelopes").children ("ClipEnvelope"))
                    noteEnvelope (ctx, env);
                continue;
            }
            for (const auto& k : e.children())
                stack.push_back (k);
        }
    }
    std::vector<int> insertOf (tracks.size(), 0), rowOf (tracks.size(), -1);
    std::vector<std::vector<int>> laneRowsOf (tracks.size()); // (round als190ka) the rows of each track's take lanes
    std::map<std::string, int> groupInsert, groupRow, groupDepth;
    std::vector<int> returns;
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        if ((int) song.mixer.size() >= maxMixerTracks)
            break;
        MixerTrack m;
        m.name = trackName (tracks[i]);
        m.colour = alsImportColour (wholeOf (tracks[i].number ("Color", -1)));
        song.mixer.push_back (std::move (m));
        insertOf[i] = (int) song.mixer.size() - 1;
        const auto kind = tracks[i].name();
        if (kind == "ReturnTrack")
        {
            returns.push_back (insertOf[i]);
            // round 190kc: a Live return track (the Session mixer's return strips and Sends rows). Live keeps the
            // return's letter in its EffectiveName ("B-Delay": a return never renamed) and shows "B Delay" [DATA:
            // Patience, the default set]; LYNX keeps the name without it (the letter follows the return's place)
            auto& r = song.mixer.back();
            r.liveReturn = true;
            if (r.name.size() > 2 && r.name[1] == '-' && r.name[0] >= 'A' && r.name[0] <= 'L' && tracks[i].value ("Name/UserName").empty())
                r.name.erase (0, 2);
        }
        else
        {
            PlaylistTrack row;
            row.name = song.mixer.back().name;
            row.colour = song.mixer.back().colour;
            row.grouped = tracks[i].value ("TrackGroupId", "-1") != "-1";
            // round 190jf (B17): a group inside a group keeps its level (LYNX's nested folders; Live lists a group
            // track before its members)
            {
                const auto parent = groupDepth.find (tracks[i].value ("TrackGroupId", "-1"));
                // (round 191d, B18: a damaged set's chain of groups no longer nests without end: saferead::maxTrackNest)
                const auto depth = row.grouped ? std::min (parent != groupDepth.end() ? parent->second + 1 : 1, saferead::maxTrackNest + 1) : 0;
                row.nest = std::max (0, depth - 1);
                if (kind == "GroupTrack")
                    groupDepth[tracks[i].attr ("Id")] = depth;
            }
            row.mixerTrack = insertOf[i];
            row.mode = kind == "AudioTrack" ? PlaylistTrackMode::audio : PlaylistTrackMode::unassigned;
            song.playlistTracks.push_back (row);
            rowOf[i] = (int) song.playlistTracks.size() - 1;
            if (kind == "GroupTrack")
            {
                groupInsert[tracks[i].attr ("Id")] = insertOf[i];
                song.playlistTracks.back().collapsed = ! tracks[i].boolean ("TrackUnfolded", true);
            }
            // round als190ka (coverage arrangement-0134): Live's take lanes [DATA: TakeLanes/TakeLanes/TakeLane{Name,
            // ClipAutomation/Events}] → LYNX's take lanes (core/Comping.h): muted tracks folded one level under the
            // track, whose own row (Live's main lane, what plays) becomes the comp track. A track inside a group keeps
            // its group; its lanes nest under it (a comp needs a top-level header, so there it is a plain folder).
            else if (const auto lanes = tracks[i].path ("TakeLanes/TakeLanes").children ("TakeLane"); ! lanes.empty())
            {
                const auto depth = row.grouped ? 1 + row.nest : 0;
                song.playlistTracks.back().compTrack = depth == 0;
                for (std::size_t k = 0; k < lanes.size(); ++k)
                {
                    PlaylistTrack lane;
                    lane.name = lanes[k].value ("Name");
                    if (lane.name.empty())
                        lane.name = row.name + " " + std::to_string (k + 1);
                    lane.colour = row.colour;
                    lane.grouped = true;
                    lane.nest = depth;
                    lane.muted = true;
                    lane.takeLane = true; // (round qafix190kq: no clip-grid / Session-mixer column)
                    lane.mixerTrack = row.mixerTrack;
                    lane.mode = row.mode;
                    song.playlistTracks.push_back (lane);
                    laneRowsOf[i].push_back ((int) song.playlistTracks.size() - 1);
                }
            }
        }
    }
    // round 190zp-B (audit 611380): Live 12's Link Tracks. Every track of a Live 12 set carries LinkedTrackGroupId (-1 = not
    // linked [DATA: patience.als, 190ug's s2-arrangement.als, Live 12.0]); tracks with the same id >= 0 are one link (a
    // linked set was not available: Live's trial cannot save), so LYNX links their rows (core/LinkTracks.h). The export
    // keeps writing -1 (the set's LinkedTrackGroups list format is not known).
    {
        std::map<int, std::vector<int>> linked;
        for (std::size_t i = 0; i < tracks.size(); ++i)
            if (const auto id = wholeOf (tracks[i].number ("LinkedTrackGroupId", -1)); id >= 0 && rowOf[i] >= 0)
                linked[id].push_back (rowOf[i]);
        for (const auto& [id, rows] : linked)
            linktracks::link (song, rows);
    }

    // mixer settings and routing
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        if (insertOf[i] == 0)
            continue;
        const auto& t = tracks[i];
        auto& m = song.mixer[(std::size_t) insertOf[i]];
        const auto mixer = t.path ("DeviceChain/Mixer");
        m.volume = mapValue (ValueMap::fader, mixer.number ("Volume/Manual", 1));
        m.pan = (float) std::clamp (mixer.number ("Pan/Manual", 0), -1.0, 1.0);
        // round 190zp-B (287434): Live's Split Stereo Pan Mode [DATA: every Live 12 track's Mixer has PanMode (0 = Stereo in
        // every set read) and SplitStereoPanL / R Manual -1 / 1]; PanMode 1 = Split, the two values as LYNX keeps them
        if (wholeOf (mixer.number ("PanMode", 0)) == 1)
        {
            m.splitPan = true;
            m.panLeft = (float) std::clamp (mixer.number ("SplitStereoPanL/Manual", -1), -1.0, 1.0);
            m.panRight = (float) std::clamp (mixer.number ("SplitStereoPanR/Manual", 1), -1.0, 1.0);
        }
        m.muted = ! mixer.boolean ("Speaker/Manual", true);
        m.solo = mixer.boolean ("SoloSink", false);
        // round 190kc: Live's Crossfade Assign (CrossFadeState 0 A, 1 none, 2 B)
        if (const auto state = wholeOf (mixer.number ("CrossFadeState/Manual", 1)); state == 0 || state == 2)
            m.crossfade = state == 0 ? CrossfadeAssign::a : CrossfadeAssign::b;
        registerMixerTargets (ctx, mixer, insertOf[i], m.name);
        const auto out = t.value ("DeviceChain/AudioOutputRouting/Target", "AudioOut/Main");
        const auto group = t.value ("TrackGroupId", "-1");
        if (out == "AudioOut/GroupTrack" && groupInsert.count (group))
        {
            m.toMaster = false;
            m.sends.push_back ({ groupInsert[group], 1.0f });
        }
        else if (out == "AudioOut/None")
            m.toMaster = false;
        else if (out.rfind ("AudioOut/External", 0) == 0)
            ; // a hardware output: LYNX plays it through the Master (the device's outputs are chosen in LYNX)
        const auto sends = mixer.path ("Sends").children ("TrackSendHolder");
        for (std::size_t k = 0; k < sends.size() && k < returns.size(); ++k)
        {
            if (returns[k] == insertOf[i])
                continue;
            const auto level = sends[k].number ("Send/Manual", 0);
            const auto id = targetId (sends[k].child ("Send"));
            if (! id.empty())
                ctx.targets[id] = { AutomationTarget { AutomationTargetKind::mixerSend, insertOf[i], returns[k], 0 }, ValueMap::send, "send", {} };
            const auto enabled = sends[k].boolean ("EnabledByUser", true);
            if (m.liveReturn && enabled) // (round 190kc: a return's send knob Live shows switched on, at any level)
                m.returnSendsOn.push_back (returns[k]);
            // (round 190kc: a send switched on at -inf stays a send at 0 — Live's knob is there, mappable and automatable,
            // the Patience demo's sends are all at -inf; before, no send was made and its envelope had nothing to move.
            // This holds round als190ka's issue #193 case too — a send at −inf with an envelope (a throw: the send opens
            // for one word, one snare) needs its route at 0; rollup step 6: 190kc's rule covers it, 190ka's envelope law
            // ValueMap::send stays)
            if (enabled)
                m.sends.push_back ({ returns[k], level > minusInfGain * 1.0001 ? (float) std::min (level, (double) maxFaderGain) : 0.0f });
        }
    }

    // Live's Pre / Post toggle of each return (LiveSet/SendsPre, one SendPreBool per return, in order): "Pre" taps every
    // track's send to that return before the track's mixer, which is LYNX's pre-fader send (round 190aq)
    {
        const auto toggles = set.child ("SendsPre").children ("SendPreBool");
        for (std::size_t k = 0; k < toggles.size() && k < returns.size(); ++k)
            if (toggles[k].attr ("Value") == "true")
            {
                song.mixer[(std::size_t) returns[k]].returnPre = true; // (round 190kc: the return's own toggle)
                for (auto& m : song.mixer)
                    for (auto& send : m.sends)
                        if (send.target == returns[k])
                            send.pre = true;
            }
    }

    // channels, devices and arrangement clips
    std::vector<int> channelOf (tracks.size(), -1);
    std::vector<std::vector<DrumPad>> drumPads (tracks.size());
    for (std::size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].hasAttr ("Id"))
            ctx.insertOfTrack[intOf (tracks[i].attr ("Id"), -1)] = insertOf[i];
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        if (insertOf[i] == 0) // (round 190yb: a track past LYNX's mixer limit has no insert and no row: not imported)
            continue;
        const auto& t = tracks[i];
        const auto kind = t.name();
        const auto devices = t.path ("DeviceChain/DeviceChain/Devices").children();
        auto& insert = song.mixer[(std::size_t) insertOf[i]];
        if (kind == "MidiTrack")
        {
            ChannelDef c;
            if (ctx.options.common.channelRev > 0) // (round 191k-7: tests / lab tools, as FlpImport's)
                c.engineRev = ctx.options.common.channelRev;
            c.name = insert.name;
            c.colour = insert.colour;
            c.volume = 1.0f;
            c.mixerTrack = insertOf[i];
            std::size_t firstEffect = 0;
            std::vector<alsdev::NoteEffect> noteEffects; // (round 190cf)
            for (std::size_t d = 0; d < devices.size(); ++d)
            {
                const auto tag = devices[d].name();
                if (isMidiEffect (tag))
                {
                    if (! midiEffectFrom (ctx, devices[d], c, noteEffects) && tag != "MidiEffectGroupDevice") // (190kk: a rack lists its own reason)
                        ctx.note (&FlpImportReport::notReproduced, deviceName (devices[d]));
                    firstEffect = d + 1;
                    continue;
                }
                if (isInstrumentDevice (tag) || tag == "PluginDevice")
                {
                    // (round 190cf) an Instrument Rack with one chain: the MIDI effects at the head of that chain sit in
                    // front of the instrument just as the track's own do
                    ctx.skipLeadingMidi = 0;
                    if (const auto branches = devices[d].path ("Branches").children(); tag == "InstrumentGroupDevice" && branches.size() == 1)
                        for (const auto& inner : branches.front().path ("DeviceChain/MidiToAudioDeviceChain/Devices").children())
                        {
                            if (! isMidiEffect (inner.name()) || ! midiEffectFrom (ctx, inner, c, noteEffects))
                                break;
                            ++ctx.skipLeadingMidi;
                        }
                    ctx.pendingKeyShift = 0;
                    instrumentFrom (ctx, devices[d], c, &drumPads[i]);
                    ctx.skipLeadingMidi = 0;
                    firstEffect = d + 1;
                }
                break;
            }
            song.channels.push_back (std::move (c));
            channelOf[i] = (int) song.channels.size() - 1;
            // (round 190ed) the envelopes on the channel's instrument (a plugin's parameters, an Instrument Rack's macros,
            // a Simpler's filter)
            for (auto& [id, target] : ctx.channelTargets)
            {
                target.target.index = channelOf[i];
                ctx.targets[id] = std::move (target);
            }
            ctx.channelTargets.clear();
            if (ctx.velocitySlotAt >= 0) // (round 191k-7) an effect after the Velocity slot's device changes velocities too
            {
                const auto changesVelocity = [] (const alsdev::NoteEffect& e) {
                    return e.kind == alsdev::NoteEffect::Kind::velocity || e.kind == alsdev::NoteEffect::Kind::rack
                           || (e.kind == alsdev::NoteEffect::Kind::chord
                               && std::any_of (e.chord.begin(), e.chord.end(), [] (const auto& s) { return s.second != 1.0f; }));
                };
                if (ctx.velocitySlotBaked && std::any_of (noteEffects.begin() + std::min<std::ptrdiff_t> (ctx.velocitySlotAt, (std::ptrdiff_t) noteEffects.size()),
                                                          noteEffects.end(), changesVelocity))
                {
                    auto& slot = song.channels[(std::size_t) channelOf[i]].velocityFx;
                    if (slot.enabled)
                        noteEffects.insert (noteEffects.begin() + std::min<std::ptrdiff_t> (ctx.velocitySlotAt, (std::ptrdiff_t) noteEffects.size()),
                                            *ctx.velocitySlotBaked);
                    slot = {};
                    ctx.note (&FlpImportReport::approximated, "Velocity (MIDI effect): a later MIDI effect changes velocities too, so it is written into "
                                                              "the notes of the track's clips (its Drive, Compand and Random are not applied)");
                }
                ctx.velocitySlotAt = -1;
                ctx.velocitySlotBaked.reset();
            }
            if (! noteEffects.empty())
                ctx.noteEffects[channelOf[i]] = std::move (noteEffects);
            if (ctx.pendingKeyShift != 0)
                ctx.keyShift[channelOf[i]] = ctx.pendingKeyShift;
            ctx.pendingKeyShift = 0;
            effectsFrom (ctx, { devices.begin() + (std::ptrdiff_t) firstEffect, devices.end() }, insert);
            song.playlistTracks[(std::size_t) rowOf[i]].mode = PlaylistTrackMode::instrument;
            song.playlistTracks[(std::size_t) rowOf[i]].channel = channelOf[i];
            for (const auto& clip : t.path ("DeviceChain/MainSequencer/ClipTimeable/ArrangerAutomation/Events").children ("MidiClip"))
            {
                const auto start = clip.number ("CurrentStart", numberAttr (clip, "Time"));
                addMidiClip (ctx, clip, rowOf[i], channelOf[i], start, clip.number ("CurrentEnd", start) - start);
            }
        }
        else
        {
            effectsFrom (ctx, devices, insert);
            clipEnvelopeTargets (ctx, t);
            if (kind == "AudioTrack")
                for (const auto& clip : t.path ("DeviceChain/MainSequencer/Sample/ArrangerAutomation/Events").children ("AudioClip"))
                {
                    const auto start = clip.number ("CurrentStart", numberAttr (clip, "Time"));
                    addAudioClip (ctx, clip, rowOf[i], insertOf[i], start, clip.number ("CurrentEnd", start) - start, insert.name);
                }
        }
        // (round als190ka) the take lanes' clips, on their muted rows
        const auto lanes = t.path ("TakeLanes/TakeLanes").children ("TakeLane");
        for (std::size_t k = 0; k < lanes.size() && k < laneRowsOf[i].size(); ++k)
        {
            const auto row = laneRowsOf[i][k];
            auto& laneRow = song.playlistTracks[(std::size_t) row];
            ctx.inTakeLane = true;
            for (const auto& clip : lanes[k].path ("ClipAutomation/Events").children())
            {
                const auto start = clip.number ("CurrentStart", numberAttr (clip, "Time"));
                const auto length = clip.number ("CurrentEnd", start) - start;
                if (clip.name() == "MidiClip" && channelOf[i] >= 0)
                {
                    laneRow.mode = PlaylistTrackMode::instrument;
                    laneRow.channel = channelOf[i];
                    addMidiClip (ctx, clip, row, channelOf[i], start, length);
                }
                else if (clip.name() == "AudioClip" && kind == "AudioTrack")
                    addAudioClip (ctx, clip, row, insertOf[i], start, length, insert.name);
            }
            ctx.inTakeLane = false;
        }
        if (! lanes.empty())
            ctx.note (&FlpImportReport::converted, "Take lanes (muted lanes under their track; the main lane plays)");
    }
    // issue #193 (round als190ka): the Main track's own devices (a mixed set's bus chain: EQ, glue, limiter) go onto
    // LYNX's Master insert with their envelopes; before, they were left out without a word
    effectsFrom (ctx, main.path ("DeviceChain/DeviceChain/Devices").children(), song.mixer[0]);

    finishLinks (ctx); // (round 190ed)

    // Session clips: in the clip grid (round 181c, the default: the user's choice of 2026-11-08), or on the Playlist
    // after the arrangement, one section per scene (an option; the default before)
    const auto scenes = set.child ("Scenes").children ("Scene");
    if (options.sessionOnPlaylist)
    {
        std::int64_t end = 0;
        for (const auto& c : song.playlist)
            end = std::max (end, c.end());
        const auto bar = song.barAt (0).length; // (the song's meter, or the signature marker at 0)
        const auto roundUp = [bar] (std::int64_t t) { return bar > 0 ? (t + bar - 1) / bar * bar : t; };
        auto cursor = roundUp (end);
        for (std::size_t s = 0; s < std::max<std::size_t> (scenes.size(), 1); ++s)
        {
            double longest = 0;
            struct Slot
            {
                std::size_t track;
                Element clip;
            };
            std::vector<Slot> slots;
            for (std::size_t i = 0; i < tracks.size(); ++i)
            {
                const auto list = tracks[i].path ("DeviceChain/MainSequencer/ClipSlotList").children ("ClipSlot");
                if (s >= list.size())
                    continue;
                const auto value = list[s].path ("ClipSlot/Value");
                for (const auto& clip : value.children())
                    if (clip.name() == "MidiClip" || clip.name() == "AudioClip")
                    {
                        slots.push_back ({ i, clip });
                        longest = std::max (longest, clip.number ("CurrentEnd", 0) - clip.number ("CurrentStart", 0));
                    }
            }
            if (slots.empty())
                continue;
            const auto at = (double) cursor / ppq;
            for (const auto& [i, clip] : slots)
            {
                const auto length = clip.number ("CurrentEnd", 0) - clip.number ("CurrentStart", 0);
                if (clip.name() == "MidiClip" && channelOf[i] >= 0)
                    addMidiClip (ctx, clip, rowOf[i], channelOf[i], at, length);
                else if (clip.name() == "AudioClip" && rowOf[i] >= 0)
                {
                    clipEnvelopeTargets (ctx, tracks[i]);
                    addAudioClip (ctx, clip, rowOf[i], insertOf[i], at, length, song.mixer[(std::size_t) insertOf[i]].name);
                }
            }
            Marker m;
            m.tick = cursor;
            m.name = s < scenes.size() ? scenes[s].value ("Name") : std::string();
            if (m.name.empty())
                m.name = "Scene " + std::to_string (s + 1);
            song.addMarker (m);
            cursor = roundUp (cursor + std::max<std::int64_t> (bar, ticksOf (longest)));
            ctx.note (&FlpImportReport::approximated, "Session clips (placed after the arrangement, one section per scene)");
        }
    }
    else
        sessionToGrid (ctx, set, tracks, rowOf, channelOf, insertOf, scenes);

    // (round 190bq) a Simpler in Slice mode: Live's first slice plays on C1, LYNX's on key 60 — its notes move up
    for (const auto& [channel, shift] : ctx.keyShift)
        for (auto& pattern : song.patterns)
            for (auto& n : pattern.notes)
                if (n.channel == channel)
                    n.key = std::clamp (n.key + shift, 0, 127);

    // (round 190cf) Live's MIDI effects that LYNX keeps as notes: each note of the channel through the chain, in order
    for (const auto& [channel, effects] : ctx.noteEffects)
        for (auto& pattern : song.patterns)
        {
            std::vector<Note> made;
            for (const auto& n : pattern.notes)
            {
                if (n.channel != channel)
                {
                    made.push_back (n);
                    continue;
                }
                const auto lengthBeats = (double) n.length / (double) ppq;
                std::vector<alsdev::NoteEdit> edits { { n.key, n.velocity, lengthBeats } };
                for (const auto& effect : effects)
                {
                    std::vector<alsdev::NoteEdit> next;
                    for (const auto& e : edits)
                        for (const auto& o : alsdev::applyNoteEffect (effect, e))
                            next.push_back (o);
                    edits = std::move (next);
                }
                for (const auto& e : edits)
                {
                    auto note = n;
                    note.key = std::clamp (e.key, 0, 127);
                    note.velocity = e.velocity;
                    if (e.lengthBeats != lengthBeats)
                        note.length = std::max<std::int64_t> (1, ticksOf (e.lengthBeats));
                    made.push_back (note);
                }
            }
            pattern.notes = std::move (made);
            pattern.sortNotes();
        }

    // drum racks: one sampler channel per pad (as an FL drum sampler); later channels shift, so from the last one
    for (std::size_t i = tracks.size(); i-- > 0;)
        if (channelOf[i] >= 0 && ! drumPads[i].empty())
            splitDrumChannel (song, channelOf[i], drumPads[i]);

    // locators
    for (const auto& loc : set.path ("Locators/Locators").children ("Locator"))
    {
        Marker m;
        m.tick = ticksOf (std::max (0.0, loc.number ("Time", 0)));
        m.name = loc.value ("Name");
        song.addMarker (m);
    }
    // the arrangement loop
    // (round 190cg: with the Loop switch off the brace keeps its place [DATA: LoopOn false with LoopStart / LoopLength
    // in every stored set]; LYNX keeps the range too, switched off)
    if (const auto tr = set.child ("Transport"); tr.number ("LoopLength", 0) > 0)
    {
        song.loopStart = ticksOf (std::max (0.0, tr.number ("LoopStart", 0)));
        song.loopEnd = song.loopStart + ticksOf (tr.number ("LoopLength", 0));
        song.loopOff = ! tr.boolean ("LoopOn", false);
    }

    // automation (rows under the tracks)
    int automationRow = (int) song.playlistTracks.size();
    addAutomation (ctx, main.child ("AutomationEnvelopes"), "Main", automationRow);
    for (std::size_t i = 0; i < tracks.size(); ++i)
        addAutomation (ctx, tracks[i].child ("AutomationEnvelopes"), song.mixer[(std::size_t) insertOf[i]].name, automationRow);
    addClipEnvelopeLanes (ctx); // (round 190ug: now that every target is known)

    // issue #193 (round als190ka): Live's video clips → one LYNX video track per Live track that holds video, each clip
    // with Live's trim, in song seconds (now that the tempo automation is in place). LYNX's video clips run in real
    // time; a warped video clip at another tempo plays its picture at the file's own speed.
    {
        std::map<int, int> trackOf;
        for (const auto& v : ctx.videos)
        {
            const auto start = song.secondsForTicks (ticksOf (v.startBeats));
            const auto end = song.secondsForTicks (ticksOf (v.endBeats));
            if (end <= start)
                continue;
            auto [it, added] = trackOf.try_emplace (v.insert, (int) song.videoTracks.size());
            if (added)
            {
                VideoTrack t;
                t.name = v.name;
                song.videoTracks.push_back (std::move (t));
            }
            VideoClip c;
            c.path = v.path;
            c.start = start;
            c.offset = v.offsetSeconds;
            c.length = end - start;
            c.uid = uids::next (song);
            auto& clips = song.videoTracks[(std::size_t) it->second].clips;
            clips.push_back (c);
            std::stable_sort (clips.begin(), clips.end(), [] (const VideoClip& a, const VideoClip& b) { return a.start < b.start; });
            if (v.warped)
                ctx.note (&FlpImportReport::approximated, "Warped video clip (the picture plays at the file's own speed)");
            ctx.note (&FlpImportReport::converted, "Video clip (on a video track, trimmed as in Live)");
        }
    }

    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    // round 190ne (core/TrackClips.h): Live's MIDI tracks own their clips, so each MIDI track is an instrument track with
    // "Clips own their notes" on and its clips are track clips: the pattern list stays clean after an import, in every
    // layout (each Live clip is its own pattern, as before)
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (song.playlistTracks[(std::size_t) t].mode == PlaylistTrackMode::instrument)
            trackclips::setOwnClips (song, t, true);
    if (song.patterns.empty())
    {
        Pattern first;
        first.name = "Pattern 1";
        song.patterns.push_back (std::move (first));
    }
    song.currentPattern = 0;
    // Live's Scale Mode → the project key (round 190o): the set's own scale when it is on (Live 12), else the scale of
    // the first clip that has one on (Live 11 has clip scales only). LYNX has one key per project.
    if (set.boolean ("InKey", false))
        projectkey::set (song, liveScaleOf (set));
    else if (ctx.clipKeySeen)
        projectkey::set (song, ctx.clipKey);
    // round 190kc: the Session mixer's sections as the set shows them (LiveSet/ViewStates: MixerInSession, SessionIO,
    // SessionSends, SessionReturns, SessionVolume, SessionTrackOptions, SessionCrossFade) [DATA: every Live 12 set]
    if (song.clipGrid)
        if (const auto views = set.child ("ViewStates"); views)
        {
            auto& v = song.clipGrid->mixerView;
            const auto flag = [&views] (const char* name, bool fallback) { return views.number (std::string (name), fallback ? 1 : 0) != 0; };
            v.shown = flag ("MixerInSession", v.shown);
            v.io = flag ("SessionIO", v.io);
            v.sends = flag ("SessionSends", v.sends);
            v.returns = flag ("SessionReturns", v.returns);
            v.volume = flag ("SessionVolume", v.volume);
            v.trackOptions = flag ("SessionTrackOptions", v.trackOptions);
            v.crossfader = flag ("SessionCrossFade", v.crossfader);
        }
    if (song.clipGrid) // round 190hr: a clip scale equal to the project's key just follows it
        for (auto& slot : song.clipGrid->slots)
            if (slot.ownScale && projectkey::clipScale (slot, song) == projectkey::get (song))
            {
                ClipGridSlot plain;
                plain.ownScale = false;
                slot.ownScale = false;
                slot.scaleRoot = plain.scaleRoot;
                slot.scaleIndex = plain.scaleIndex;
            }
    // round 190xe: each translated device's fingerprint, now that every setting the import makes is in place
    stampLiveOrigins (ctx.song);
    return std::move (ctx.song);
}
} // namespace lynx
