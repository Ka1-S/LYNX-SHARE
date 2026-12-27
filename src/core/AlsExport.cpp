#include "core/Sections.h"
#include "core/Utf8Path.h"
#include "core/AlsExport.h"
#include "core/TrackVersions.h"
#include "core/MixerOps.h"
#include "core/NoteConditions.h"
#include "core/ClipEnvelope.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <utility>

#include "core/AlsDevices.h"
#include "core/Braid.h"
#include "core/FmSynth.h"
#include "core/AlsImport.h"
#include "core/AlsSkeleton.h"
#include "core/ChannelLoops.h" // round 190y6 (issue #451)
#include "core/ClipLauncher.h"
#include "core/Comping.h"
#include "core/Effects.h"
#include "core/FlWrapper.h"
#include "core/Groove.h"
#include "core/WavetableSynth.h"
#include "core/Gzip.h"
#include "core/Inflate.h"
#include "core/LiveFader.h"
#include "core/LiveScales.h"
#include "core/OggVorbis.h"
#include "core/Patcher.h"
#include "core/Rack.h"
#include "core/TimeStretch.h"
#include "core/XmlLite.h"

// Evidence tags as in docs/analise/ALS_FORMAT.md. [LIVE] = checked by opening the result in Live 12.4.

namespace lynx
{
namespace
{
// ---------------------------------------------------------------------------------------------------------------
// A small mutable XML tree for writing

struct Node
{
    std::string name;
    std::vector<std::pair<std::string, std::string>> attrs;
    std::string text;
    std::vector<Node> kids;

    Node* child (std::string_view n)
    {
        for (auto& k : kids)
            if (k.name == n)
                return &k;
        return nullptr;
    }
    Node* at (std::string_view path)
    {
        Node* e = this;
        while (e != nullptr && ! path.empty())
        {
            const auto slash = path.find ('/');
            e = e->child (path.substr (0, slash));
            path = slash == std::string_view::npos ? std::string_view {} : path.substr (slash + 1);
        }
        return e;
    }
    void set (std::string_view key, std::string value)
    {
        for (auto& a : attrs)
            if (a.first == key)
            {
                a.second = std::move (value);
                return;
            }
        attrs.emplace_back (std::string (key), std::move (value));
    }
    std::string get (std::string_view key) const
    {
        for (const auto& a : attrs)
            if (a.first == key)
                return a.second;
        return {};
    }
    bool has (std::string_view key) const
    {
        return std::any_of (attrs.begin(), attrs.end(), [key] (const auto& a) { return a.first == key; });
    }
    // The "Value" of the member at `path` (false when the skeleton has no such member)
    bool value (std::string_view path, std::string v)
    {
        if (auto* e = at (path))
        {
            e->set ("Value", std::move (v));
            return true;
        }
        return false;
    }
    Node& add (Node n)
    {
        kids.push_back (std::move (n));
        return kids.back();
    }
};

Node fromElement (const xml::Element& e)
{
    Node n;
    n.name = std::string (e.name());
    n.attrs = e.attributes();
    n.text = e.text();
    for (const auto& c : e.children())
        n.kids.push_back (fromElement (c));
    return n;
}

void write (const Node& n, std::string& out, int depth)
{
    out.append ((std::size_t) depth, '\t');
    out += '<';
    out += n.name;
    for (const auto& [k, v] : n.attrs)
    {
        out += ' ';
        out += k;
        out += "=\"";
        out += xml::escape (v);
        out += '"';
    }
    if (n.kids.empty() && n.text.empty())
    {
        out += " />\n";
        return;
    }
    out += '>';
    if (! n.text.empty())
        out += xml::escape (n.text);
    if (! n.kids.empty())
    {
        out += '\n';
        for (const auto& k : n.kids)
            write (k, out, depth + 1);
        out.append ((std::size_t) depth, '\t');
    }
    out += "</";
    out += n.name;
    out += ">\n";
}

std::string num (double v)
{
    if (std::abs (v) < 1e-12)
        return "0";
   #if defined (__APPLE__)
    // Floating-point std::to_chars needs macOS 13.3 and LYNX targets 11.0: shortest precision that reads back exactly.
    for (int precision = 15;; ++precision)
    {
        std::ostringstream text;
        text.imbue (std::locale::classic());
        text << std::setprecision (precision) << v;
        std::istringstream back (text.str());
        back.imbue (std::locale::classic());
        double read = 0.0;
        back >> read;
        if (read == v || precision == 17)
            return text.str();
    }
   #else
    char buf[64];
    const auto r = std::to_chars (buf, buf + sizeof buf, v);
    return std::string (buf, r.ptr);
   #endif
}
std::string num (std::int64_t v) { return std::to_string (v); }
std::string num (int v) { return std::to_string (v); }
std::string boolean (bool b) { return b ? "true" : "false"; }

// The project key as Live's scale (round 190o) [LIVE 12.4 save: ScaleInformation { Root, Name = the scale chooser's
// index } beside the set's InKey and each MIDI clip's IsInKey; Live 11: a clip's ScaleInformation { RootNote, Name as
// text }]. A project with no key, or with a scale Live has none like, is written with Scale Mode off (C Major).
void writeLiveScale (Node& owner, const std::optional<projectkey::Key>& key, std::string_view inKeyMember)
{
    const auto index = key ? livescales::indexFor (*key) : -1;
    auto* info = owner.child ("ScaleInformation");
    owner.value (inKeyMember, boolean (index >= 0 && info != nullptr)); // (the Live 12 skeleton's set has Scale Mode on)
    if (index < 0 || info == nullptr)
        return;
    if (! info->value ("Root", num (key->root)))
        info->value ("RootNote", num (key->root));
    if (auto* name = info->child ("Name"))
    {
        const auto old = name->get ("Value");
        const auto numeric = ! old.empty() && std::all_of (old.begin(), old.end(), [] (char ch) { return ch >= '0' && ch <= '9'; });
        name->set ("Value", numeric ? num (index) : std::string (livescales::scales()[(std::size_t) index].name));
    }
}
void writeLiveScale (Node& owner, const Song& song, std::string_view inKeyMember) { writeLiveScale (owner, projectkey::get (song), inKeyMember); }

// ---------------------------------------------------------------------------------------------------------------
// Skeletons (core/AlsSkeleton.h): one map of element kind → element per version, decoded once

struct Skeletons
{
    std::map<std::string, Node> kinds;
    const Node& operator[] (const std::string& k) const
    {
        static const Node none;
        const auto it = kinds.find (k);
        return it != kinds.end() ? it->second : none;
    }
};

const Skeletons& skeletons (AlsVersion v)
{
    static Skeletons cache[2];
    static std::once_flag once[2];
    const auto i = v == AlsVersion::live11 ? 1 : 0;
    std::call_once (once[i], [i] {
        const auto* data = i == 1 ? alsskeleton::live11 : alsskeleton::live12;
        const auto size = i == 1 ? sizeof (alsskeleton::live11) : sizeof (alsskeleton::live12);
        const auto raw = i == 1 ? alsskeleton::live11Size : alsskeleton::live12Size;
        const auto text = inflateZlib (data, size, false, raw + 16);
        if (! text)
            return;
        xml::Document doc;
        if (! doc.parse (std::string (text->begin(), text->end())))
            return;
        for (const auto& kind : doc.root().children ("Kind"))
            if (const auto inner = kind.children(); ! inner.empty())
                cache[i].kinds[kind.attr ("name")] = fromElement (inner.front());
    });
    return cache[i];
}

// ---------------------------------------------------------------------------------------------------------------

constexpr double minGain = 0.0003162277571; // −70 dB: Live's fader floor [DATA]
constexpr double maxGain = 1.99526238;      // +6 dB [DATA]
constexpr double beforeSong = -63072000.0;  // [DATA]

double beats (std::int64_t ticks) { return (double) ticks / (double) ppq; }

int warpModeOf (const SamplerSettings& s)
{
    if (! s.keepPitch)
        return 3; // Re-Pitch
    switch (s.stretchMethod)
    {
        case StretchMethod::transients:
        case StretchMethod::beats: return 0;      // Beats
        case StretchMethod::mono:
        case StretchMethod::tones: return 1;      // Tones
        case StretchMethod::texture: return 2;    // Texture
        default: return s.warpModes.complexPro ? 6 : 4; // Complex (Complex Pro when it came from one, round 190fm)
    }
}

// What one Live track stands for
struct LiveTrack
{
    enum class Kind { midi, audio, group, ret } kind = Kind::midi;
    std::string name;
    std::uint32_t colour = 0;
    int insert = 0;   // the LYNX mixer insert whose fader / effects / sends the track carries (0: none of its own)
    int channel = -1; // midi: the channel
    int row = -1;     // audio: the Playlist track
    int group = -1;   // index of its group track in the list (-1: none)
    int bus = -1;     // the insert its own insert routes into (a group), -1: none
    bool ownsInsert = true; // carries its insert's sends and effects (false: a member of a shared insert's group)
    double gain = 1.0;
    float pan = 0.0f;
    bool muted = false, solo = false;
};

// ---------------------------------------------------------------------------------------------------------------
// Rack presets (.adg, round 190hr): the set form of a rack (Branches/<Kind>Branch with their devices, as a track holds it)
// rewritten into Live's preset form [DATA: every .adg of Live 12.4's Core Library; SCHEMA 12402 lines 2-10, 241-252,
// 1860-1872, 2760-2766, 2915-2927, 4611-4623]: GroupDevicePreset{OverwriteProtectionNumber, Device (the rack with an
// empty Branches / ReturnBranches), PresetRef, BranchPresets, ReturnBranchPresets}; each chain a <Kind>BranchPreset
// {Name, IsSoloed, DevicePresets, MixerPreset, BranchSelectorRange, SessionViewBranchWidth, DocumentColorIndex,
// AutoColored, AutoColorScheme, SourceContext[, ZoneSettings]}; each device an AbletonDevicePreset (a nested rack a
// GroupDevicePreset). Live's own presets write 3077 as OverwriteProtectionNumber and every pointee / target Id as 0.
constexpr const char* presetProtection = "3077";

Node scalar (std::string name, std::string value)
{
    Node n;
    n.name = std::move (name);
    n.set ("Value", std::move (value));
    return n;
}

Node named (std::string name)
{
    Node n;
    n.name = std::move (name);
    return n;
}

bool isRackTag (const std::string& tag)
{
    return tag == "AudioEffectGroupDevice" || tag == "InstrumentGroupDevice" || tag == "MidiEffectGroupDevice" || tag == "DrumGroupDevice";
}

void zeroIds (Node& e)
{
    const auto target = e.name == "Pointee" || (e.name.size() > 6 && e.name.compare (e.name.size() - 6, 6, "Target") == 0)
                        || e.name.rfind ("ControllerTargets.", 0) == 0;
    if (target && e.has ("Id"))
        e.set ("Id", "0");
    for (auto& k : e.kids)
        zeroIds (k);
}

Node devicePreset (Node device, int id);

Node branchPreset (Node& b, int id)
{
    const auto drum = b.name == "DrumBranch";
    // (a Drum Rack's return chain, ReturnBranch in a set, is an AudioEffectBranchPreset in a preset [DATA])
    Node p = named ((b.name == "ReturnBranch" ? std::string ("AudioEffectBranch") : b.name) + "Preset");
    p.set ("Id", std::to_string (id));
    std::string name;
    if (auto* n = b.at ("Name/UserName"))
        name = n->get ("Value");
    if (name.empty())
        if (auto* n = b.at ("Name/EffectiveName"))
            name = n->get ("Value");
    p.add (scalar ("Name", name));
    p.add (scalar ("IsSoloed", b.child ("IsSoloed") != nullptr ? b.child ("IsSoloed")->get ("Value") : "false"));
    Node presets = named ("DevicePresets");
    for (const auto* chain : { "DeviceChain/AudioToAudioDeviceChain/Devices", "DeviceChain/MidiToAudioDeviceChain/Devices",
                               "DeviceChain/MidiToMidiDeviceChain/Devices" })
        if (auto* devices = b.at (chain))
            for (auto& d : devices->kids)
                presets.add (devicePreset (std::move (d), (int) presets.kids.size()));
    p.add (std::move (presets));
    Node mixer = named ("MixerPreset");
    if (auto* m = b.child ("MixerDevice"))
    {
        Node inner = std::move (*m);
        inner.name = b.name == "MidiEffectBranch" ? "MidiBranchMixerDevice" : "AudioBranchMixerDevice";
        inner.attrs.clear();
        inner.set ("Id", "0");
        Node wrap = named ("AbletonDevicePreset");
        wrap.set ("Id", "0");
        wrap.add (scalar ("OverwriteProtectionNumber", presetProtection));
        Node device = named ("Device");
        device.add (std::move (inner));
        wrap.add (std::move (device));
        wrap.add (named ("PresetRef"));
        mixer.add (std::move (wrap));
    }
    p.add (std::move (mixer));
    if (auto* range = b.child ("BranchSelectorRange"))
        p.add (*range);
    const auto value = [&b] (const char* member, const char* fallback) {
        const auto* e = b.child (member);
        return e != nullptr && e->has ("Value") ? e->get ("Value") : std::string (fallback);
    };
    p.add (scalar ("SessionViewBranchWidth", value ("SessionViewBranchWidth", "55")));
    p.add (scalar ("DocumentColorIndex", value ("Color", "0")));
    p.add (scalar ("AutoColored", value ("AutoColored", "true")));
    p.add (scalar ("AutoColorScheme", value ("AutoColorScheme", "0")));
    p.add (named ("SourceContext"));
    if (drum)
    {
        Node zones = named ("ZoneSettings");
        if (auto* info = b.child ("BranchInfo"))
            for (const auto* member : { "ReceivingNote", "SendingNote", "ChokeGroup" })
                if (auto* x = info->child (member))
                    zones.add (*x);
        p.add (std::move (zones));
    }
    else if (auto* zones = b.child ("ZoneSettings"))
        p.add (*zones);
    return p;
}

Node rackPreset (Node device)
{
    Node p = named ("GroupDevicePreset");
    p.add (scalar ("OverwriteProtectionNumber", presetProtection));
    Node branches = named ("BranchPresets"), returns = named ("ReturnBranchPresets");
    if (auto* list = device.child ("Branches"))
    {
        for (auto& b : list->kids)
            branches.add (branchPreset (b, (int) branches.kids.size()));
        list->kids.clear();
    }
    if (auto* list = device.child ("ReturnBranches"))
    {
        for (auto& b : list->kids)
            returns.add (branchPreset (b, (int) returns.kids.size()));
        list->kids.clear();
    }
    device.set ("Id", "0");
    Node holder = named ("Device");
    holder.add (std::move (device));
    p.add (std::move (holder));
    p.add (named ("PresetRef"));
    p.add (std::move (branches));
    p.add (std::move (returns));
    return p;
}

Node devicePreset (Node device, int id)
{
    Node p = isRackTag (device.name) ? rackPreset (std::move (device)) : named ("AbletonDevicePreset");
    if (p.name == "AbletonDevicePreset")
    {
        device.set ("Id", "0");
        p.add (scalar ("OverwriteProtectionNumber", presetProtection));
        Node holder = named ("Device");
        holder.add (std::move (device));
        p.add (std::move (holder));
        p.add (named ("PresetRef"));
    }
    p.set ("Id", std::to_string (id));
    return p;
}

struct Exporter
{
    const Song& song;
    const AlsExportOptions& options;
    const Skeletons& sk;
    AlsExportResult& result;
    bool live11 = false;
    std::set<std::string> noted;
    int sceneCount = 1; // the set's scenes: the clip grid's rows (round 181c), else one
    std::set<int> audioLaneRows; // (round 190xe) Playlist rows written as take lanes of their track
    std::map<std::pair<int, int>, int> liveDeviceAt; // (round 190xe) (insert, slot) → its written-back device's place on the track
    // (round 190yw, audit G-alsExport b27041) (insert, slot) → the place on the track of a LYNX rack written as Live's rack:
    // its macros (the slot's parameters 0…15, 0..1 = Live's 0…127, as the import reads them) keep their envelopes
    std::map<std::pair<int, int>, int> rackDeviceAt;
    std::vector<int> exportReturns; // round 190kc: the inserts written as return tracks, in order
    std::map<int, int> trackIdOfInsert; // round 190zu-C: insert → the Id of the Live track that carries it (side-chain sources)

    void note (const std::string& what)
    {
        if (noted.insert (what).second)
            result.notes.push_back (what);
    }

    std::string mainName() const { return live11 ? "MasterTrack" : "MainTrack"; }
    std::string mainOut() const { return live11 ? "AudioOut/Master" : "AudioOut/Main"; }

    // ---- plugin devices
    bool pluginDevice (const PluginRef& ref, bool instrument, bool on, Node& out)
    {
        ForeignPlugin f = ref.foreign;
        if (f.format == ForeignPlugin::Format::none && options.pluginRecord)
            if (auto record = options.pluginRecord (ref, instrument))
            {
                f = std::move (*record);
                if (! ref.name.empty())
                    f.name = ref.name;
            }
        if (f.format == ForeignPlugin::Format::vst3)
        {
            out = sk["PluginDeviceVst3"];
            std::vector<std::uint8_t> component, controller;
            if (! f.state.empty() && ! splitFlVst3State (f.state, component, controller))
                note ("Plugin state not carried over: " + f.name);
            const auto fields = alsVst3Fields (f.classId);
            for (auto* info : { out.at ("PluginDesc/Vst3PluginInfo"), out.at ("PluginDesc/Vst3PluginInfo/Preset/Vst3Preset") })
            {
                if (info == nullptr)
                    continue;
                for (int k = 0; k < 4; ++k)
                    info->value ("Uid/Fields." + std::to_string (k), num (fields[(std::size_t) k]));
                info->value ("DeviceType", instrument ? "1" : "2");
                info->value ("Name", f.name);
            }
            if (auto* preset = out.at ("PluginDesc/Vst3PluginInfo/Preset/Vst3Preset"))
            {
                if (auto* p = preset->child ("ProcessorState"))
                    p->text = alsHexEncode (component);
                if (auto* c = preset->child ("ControllerState"))
                    c->text = alsHexEncode (controller);
            }
        }
        else if (f.format == ForeignPlugin::Format::vst2)
        {
            out = sk["PluginDeviceVst2"];
            auto* info = out.at ("PluginDesc/VstPluginInfo");
            if (info == nullptr)
                return false;
            info->value ("Path", f.path);
            info->value ("PlugName", f.name);
            info->value ("UniqueId", num ((std::int64_t) f.vst2Id));
            info->value ("Category", instrument ? "2" : "1");
            if (auto* preset = info->at ("Preset/VstPreset"))
            {
                preset->value ("UniqueId", num ((std::int64_t) f.vst2Id));
                FlVst2State st;
                if (! f.state.empty() && parseFlVst2State (f.state, st))
                {
                    if (! st.chunk.empty())
                    {
                        preset->value ("Type", num ((std::int64_t) 0x46426368)); // 'FBCh' [LIVE]
                        if (auto* b = preset->child ("Buffer"))
                            b->text = alsHexEncode (st.chunk);
                    }
                    else
                        note ("Plugin settings without a chunk not carried over: " + f.name);
                    preset->value ("ProgramNumber", num (st.currentProgram));
                }
            }
        }
        else
            return false;
        out.value ("On/Manual", boolean (on));
        // the plugin's MPE Mode (round 190hy): the device's own MpeEnabled, which the import reads (the preset copy stays
        // the skeleton's 0, as in every save seen)
        out.value ("MpeEnabled", boolean (ref.mpe));
        return true;
    }


    // ---- racks (round 183c, REA_rodada183c): a LYNX rack as Live's Audio Effect / Instrument / MIDI Effect Rack, with
    // its chains, zones, chain mixers, macros, variations and the macro mappings onto what Live gets (plugins, nested
    // racks, chain volume / pan, the selector). LYNX's built-in effects in a chain are listed, as on a track.

    // A macro mapping on a parameter element: Live's KeyMidi (channel 16, the macro) before its Manual, and the range in
    // the parameter's own units [DATA]
    void addMapping (Node& parameter, int macro, double min, double max)
    {
        Node key = sk["MacroKeyMidi"];
        key.value ("NoteOrController", num (macro));
        auto at = std::find_if (parameter.kids.begin(), parameter.kids.end(), [] (const Node& k) { return k.name == "Manual"; });
        parameter.kids.insert (at, std::move (key));
        if (auto* range = parameter.child ("MidiControllerRange"))
        {
            range->value ("Min", num (min));
            range->value ("Max", num (max));
        }
    }

    // ---- Drum Racks (round 190ec, ALS_FORMAT.md §7): a pad's BranchInfo, its sends and Audio To, the return chains, and
    // a LYNX Sampler on a pad as Live's Simpler
    bool rackPresetMode = false; // (round 190hr: writing an .adg)
    std::string drumTarget {}; // "AudioOut/Track.<track Id>/DeviceIn.<device Id>" of the Drum Rack about to be written (top level)
    static constexpr const char* sendFloor = "0.0003162277571"; // (Live's −70 dB send floor = −inf [DATA])

    void drumBranch (Node& b, const RackDoc& r, const RackChain& chain, const std::string& selfTarget)
    {
        // ReceivingNote = 128 − the key (0 = all notes), SendingNote = the key played, ChokeGroup 0 / 1…16 [DATA]
        b.value ("BranchInfo/ReceivingNote", num (chain.receive < 0 ? 0 : 128 - std::clamp (chain.receive, 0, 127)));
        b.value ("BranchInfo/SendingNote", num (std::clamp (chain.play, 0, 127)));
        b.value ("BranchInfo/ChokeGroup", num (std::clamp (chain.choke, 0, rack::drumChokeGroups)));
        if (auto* infos = b.at ("MixerDevice/SendInfos"))
            for (int k = 0; k < (int) r.returns.size(); ++k)
            {
                Node x = sk["AudioBranchSendInfo"];
                if (x.name.empty())
                    break;
                const auto send = k < (int) chain.sends.size() ? chain.sends[(std::size_t) k] : RackSend {};
                x.set ("Id", num (k));
                x.value ("Send/Manual", send.level > 0.0003163f ? num ((double) std::min (send.level, 1.0f)) : std::string (sendFloor));
                x.value ("EnabledByUser", boolean (send.on));
                x.value ("Index", num (k));
                infos->add (std::move (x));
            }
        std::string target = "AudioOut/None";
        if (chain.audioTo >= 0 && chain.audioTo < (int) r.returns.size())
        {
            if (! selfTarget.empty())
                target = selfTarget + ".R" + std::to_string (chain.audioTo) + ",ChainIn";
            else
                note ("Drum rack pad playing into a return chain inside another rack: exported to the rack's output (" + chain.name + ")");
        }
        b.value ("MixerDevice/RoutingHelper/Routable/Target", target);
    }

    void drumReturns (const PatcherDoc& doc, const RackDoc& r, Node& out)
    {
        auto* list = out.child ("ReturnBranches");
        if (list == nullptr)
            return;
        for (int k = 0; k < (int) r.returns.size(); ++k)
        {
            const auto& ret = r.returns[(std::size_t) k];
            Node b = sk["ReturnBranch"];
            if (b.name.empty())
                return note ("Drum rack return chains not exported (no skeleton)");
            b.set ("Id", num (k));
            b.value ("Name/EffectiveName", rack::returnLabel (r, k)); // ("a Mix Bus": Live's shown name, the letter first)
            b.value ("Name/UserName", ret.name);
            b.value ("IsSoloed", boolean (ret.solo));
            b.value ("MixerDevice/Speaker/Manual", boolean (ret.active));
            b.value ("MixerDevice/Volume/Manual", num (std::clamp ((double) ret.volume, minGain, maxGain)));
            b.value ("MixerDevice/Panorama/Manual", num ((double) ret.pan));
            b.value ("MixerDevice/RoutingHelper/Routable/Target", "AudioOut/None");
            if (auto* infos = b.at ("MixerDevice/SendInfos")) // (a return chain's own sends: there, switched off [DATA])
                for (int j = 0; j < (int) r.returns.size(); ++j)
                {
                    Node x = sk["AudioBranchSendInfo"];
                    x.set ("Id", num (j));
                    x.value ("Send/Manual", sendFloor);
                    x.value ("EnabledByUser", "false");
                    x.value ("Index", num (j));
                    infos->add (std::move (x));
                }
            if (auto* devices = b.at ("DeviceChain/AudioToAudioDeviceChain/Devices"))
                for (const auto n : ret.nodes)
                {
                    if (n < 0 || n >= (int) doc.nodes.size())
                        continue;
                    const auto& node = doc.nodes[(std::size_t) n];
                    Node d;
                    bool made = false;
                    if (! node.generator && liveOriginDevice (node.effect, ret.name, d))
                        made = true;
                    else if (! node.generator && node.effect.kind == EffectKind::plugin)
                        made = pluginDevice (node.effect.plugin, false, node.effect.enabled, d);
                    else if (! node.generator && rack::isRack (node.effect))
                        made = rackDevice (node.effect.patcher, node.effect.enabled, node.label, d, 1);
                    if (! made)
                    {
                        note ("Rack device not exported (LYNX built-in or not VST2 / VST3): " + patcher::nodeName (node) + " in " + ret.name);
                        continue;
                    }
                    d.set ("Id", num ((int) devices->kids.size()));
                    devices->add (std::move (d));
                }
            list->add (std::move (b));
        }
    }

    // A Helix channel → Live's Wavetable (round 190ja): the import backwards — Helix keeps Wavetable's units, so every value
    // goes out as it is; the tables go out as the Live table that maps onto each (Live's own content), and their LYNX
    // names in the device's info text so LYNX reads them back exactly [MODEL]
    bool helixDevice (const ChannelDef& ch, Node& out)
    {
        out = sk["InstrumentVector"];
        if (out.name.empty())
            return false;
        const auto s = helixState (ch);
        const auto& names = alsdev::helixLiveNames();
        for (int i = 0; i < wt::paramCount && i < (int) names.size(); ++i)
            if (auto* e = out.at (names[(std::size_t) i]))
            {
                auto* target = e->child ("Manual") != nullptr ? e->child ("Manual") : e;
                const auto old = target->get ("Value");
                const auto v = s[(std::size_t) i];
                target->set ("Value", old == "true" || old == "false" ? std::string (v > 0.5 ? "true" : "false")
                                                                    : (e->child ("Manual") != nullptr ? num (v) : num ((int) std::lround (v))));
            }
        const auto mode1 = (int) std::lround (s[(std::size_t) (wt::oscBase (0) + wt::osc::effectMode)]);
        const auto mode2 = (int) std::lround (s[(std::size_t) (wt::oscBase (1) + wt::osc::effectMode)]);
        if (auto* mc = out.at ("ModulationConnections"))
        {
            int row = 0;
            for (auto& r : mc->kids)
            {
                if (row >= wt::targetCount)
                    break;
                r.value ("TargetName", wt::targetName (row, mode1, mode2));
                for (int k = 0; k < wt::sourceCount; ++k)
                    r.value ("ModulationAmounts." + std::to_string (k), num (s[(std::size_t) wt::matrixIndex (row, k)]));
                ++row;
            }
        }
        // the wheel's range is the channel's (Pitch ← Pitch Bend: 1 = 48 semitones)
        if (auto* mc = out.at ("ModulationConnections"); mc != nullptr && (int) mc->kids.size() > wt::tgt::pitch)
            mc->kids[(std::size_t) wt::tgt::pitch].value ("ModulationAmounts." + std::to_string (wt::src::pitchBend),
                                                         num (std::clamp (ch.misc.pitchRange, 0, 48) / 48.0));
        std::string tables;
        for (int k = 0; k < 2; ++k)
        {
            const auto t = (int) std::lround (s[(std::size_t) wt::tableBase + (std::size_t) k]);
            out.value ("SpriteName" + std::to_string (k + 1), wt::liveTableFor (t));
            tables += (k ? " | " : "") + std::string (wt::tableName (t));
        }
        out.value ("Annotation", "LYNX Helix tables: " + tables);
        out.value ("UserName", "");
        return true;
    }

    // A LYNX Sampler on a pad → Live's Simpler [DATA: Live's default pad Simpler; the import's laws backwards
    // (core/AlsDevices.cpp applySimpler)]: One-Shot when it plays the whole sample (release 0), else Classic with its
    // envelope; Volume (dB), Pan, Transpose, Reverse; one sample part per zone (or the sample, its region in frames)
    bool simplerDevice (const ChannelDef& ch, Node& out)
    {
        out = sk["OriginalSimpler"];
        Node partSkeleton = sk["MultiSamplePart"];
        if (out.name.empty() || partSkeleton.name.empty() || (ch.samplePath.empty() && ch.zones.empty()))
            return false;
        // round 190sa (Q6): Live 12.4.16 crashed (EXCEPTION_ACCESS_VIOLATION) opening any set with LYNX's pad Simpler:
        // the skeleton's lists are empty, and with them the Simpler's three slots Live always fills (its default
        // Simpler.adv: the pitch envelope, the filter, the LFO). They are in the skeleton now (tools/als_skeleton_add.py);
        // (a Live 11 set takes Live 12's: the Live 11 skeleton has none; Live 12 opens it). Without them no Simpler: the
        // pad stays empty, listed, rather than a set Live can't open
        for (const auto& [slot, kind] : { std::pair<const char*, const char*> { "Pitch/Envelope/Slot/Value", "SimplerPitchEnvelope" },
                                          { "Filter/Slot/Value", "SimplerFilter" }, { "Lfo/Slot/Value", "SimplerLfo" } })
            if (auto* v = out.at (slot); v != nullptr && v->kids.empty())
            {
                Node filled = sk[kind].name.empty() ? skeletons (AlsVersion::live12)[kind] : sk[kind];
                if (filled.name.empty())
                {
                    note ("Drum rack pad: Simpler not exported (this Live version's set has no Simpler skeleton): " + ch.name);
                    return false;
                }
                v->add (std::move (filled));
            }
        const auto& s = ch.sampler;
        out.value ("On/Manual", "true");
        out.value ("UserName", "");
        const auto oneShot = s.release <= 0.0f;
        out.value ("Globals/PlaybackMode", oneShot ? "1" : "0");
        out.value ("VolumeAndPan/OneShotEnvelope/SustainMode/Manual", "0");
        out.value ("VolumeAndPan/Envelope/AttackTime/Manual", num (std::max (0.1, s.attack * 1000.0)));
        out.value ("VolumeAndPan/Envelope/DecayTime/Manual", num (s.decay > 0.0f ? s.decay * 1000.0 : 600.0));
        out.value ("VolumeAndPan/Envelope/SustainLevel/Manual", num (s.decay > 0.0f ? (double) s.sustain : 1.0));
        out.value ("VolumeAndPan/Envelope/ReleaseTime/Manual", num (std::max (1.0, s.release * 1000.0)));
        out.value ("VolumeAndPan/Volume/Manual", num (std::clamp ((double) s.gainDb, -36.0, 36.0)));
        out.value ("VolumeAndPan/Panorama/Manual", num (std::clamp ((double) ch.pan, -1.0, 1.0)));
        const auto semis = std::round ((double) s.pitch);
        out.value ("Pitch/TransposeKey/Manual", num (semis));
        out.value ("Pitch/TransposeFine/Manual", num (std::round (((double) s.pitch - semis) * 100.0)));
        out.value ("Player/Reverse/Manual", boolean (s.reverse));
        auto* parts = out.at ("Player/MultiSampleMap/SampleParts");
        if (parts == nullptr)
            return false;
        auto addPart = [&] (const SampleZone& z, float from, float to) {
            Node part = partSkeleton;
            part.set ("Id", num ((int) parts->kids.size()));
            const auto stem = upath::toUtf8 (upath::fromUtf8 (z.path).stem());
            part.value ("Name", stem);
            part.value ("KeyRange/Min", num (z.lowKey));
            part.value ("KeyRange/Max", num (z.highKey));
            part.value ("KeyRange/CrossfadeMin", num (z.lowKey));
            part.value ("KeyRange/CrossfadeMax", num (z.highKey));
            part.value ("VelocityRange/Min", num (std::max (1, z.lowVelocity)));
            part.value ("VelocityRange/Max", num (z.highVelocity));
            part.value ("VelocityRange/CrossfadeMin", num (std::max (1, z.lowVelocity)));
            part.value ("VelocityRange/CrossfadeMax", num (z.highVelocity));
            part.value ("RootKey", num (z.rootKey));
            part.value ("Detune", num (std::round (z.tune * 100.0)));
            part.value ("Volume", num ((double) z.gain));
            part.value ("Panorama", "0");
            double frames = 0.0, rate = 0.0;
            const auto known = options.sampleFormat && options.sampleFormat (z.path, frames, rate) && frames > 0.0 && rate > 0.0;
            if (! known && (from > 0.0f || to < 1.0f))
                note ("Drum rack pad: sample region not exported (sample length unknown): " + ch.name);
            const auto start = known ? std::floor ((double) from * frames) : 0.0;
            const auto end = known ? std::max (start + 1.0, std::floor ((double) to * frames) - 1.0) : 0.0;
            part.value ("SampleStart", num (start));
            part.value ("SampleEnd", num (end));
            // round 190sa (Q6): Live 12.4.16 crashed (EXCEPTION_ACCESS_VIOLATION) loading a pad Simpler whose sample part
            // had no time signature: Live always writes one (4/4 at 0, as in its own sets' pads and in an AudioClip)
            if (auto* sigs = part.at ("SampleWarpProperties/TimeSignature/TimeSignatures"); sigs != nullptr && sigs->kids.empty())
            {
                Node sig;
                sig.name = "RemoteableTimeSignature";
                sig.set ("Id", "0");
                for (const auto& [member, v] : { std::pair<const char*, const char*> { "Numerator", "4" }, { "Denominator", "4" }, { "Time", "0" } })
                {
                    Node m;
                    m.name = member;
                    m.set ("Value", v);
                    sig.add (std::move (m));
                }
                sigs->add (std::move (sig));
            }
            for (const auto* loop : { "SustainLoop", "ReleaseLoop" })
            {
                part.value (std::string (loop) + "/Start", num (start));
                part.value (std::string (loop) + "/End", num (end));
            }
            part.value ("SustainLoop/Mode", z.loopMode != 0 && z.loopEnd > z.loopStart ? "1" : "0");
            if (z.loopMode != 0 && z.loopEnd > z.loopStart)
            {
                part.value ("SustainLoop/Start", num ((double) z.loopStart));
                part.value ("SustainLoop/End", num ((double) z.loopEnd));
            }
            if (auto* ref = part.at ("SampleRef/FileRef"))
            {
                bool relative = false;
                const auto path = options.samplePath ? options.samplePath (z.path, relative) : z.path;
                ref->value ("RelativePathType", relative ? "1" : "0");
                ref->value ("RelativePath", relative ? path : std::string());
                ref->value ("Path", relative ? std::string() : path);
                ref->value ("Type", "1");
                ref->value ("LivePackName", "");
                ref->value ("LivePackId", "");
                ref->value ("OriginalFileSize", "0");
                ref->value ("OriginalCrc", "0");
            }
            if (auto* sref = part.child ("SampleRef"))
            {
                sref->value ("LastModDate", "0");
                sref->value ("DefaultDuration", num (known ? frames : 0.0));
                sref->value ("DefaultSampleRate", num (known ? rate : 0.0));
            }
            part.value ("SampleWarpProperties/IsWarped", "false");
            parts->add (std::move (part));
        };
        if (ch.zones.empty())
        {
            SampleZone z;
            z.path = ch.samplePath;
            addPart (z, s.regionStart, s.regionEnd);
        }
        else
            for (const auto& z : ch.zones)
                addPart (z, 0.0f, 1.0f);
        return ! parts->kids.empty();
    }

    bool rackDevice (const PatcherDoc& doc, bool on, const std::string& label, Node& out, int depth = 0)
    {
        const auto* r = rack::rackOf (doc);
        if (r == nullptr || depth > 8)
            return false;
        const auto kind = r->kind;
        const auto drum = r->drum && kind == RackDoc::Kind::instrument; // (round 190ec: Live's Drum Rack)
        const auto selfTarget = std::exchange (drumTarget, std::string()); // (this rack's own "Audio To" prefix; nested racks: none)
        const std::string tag = drum ? "DrumGroupDevice" : kind == RackDoc::Kind::instrument ? "InstrumentGroupDevice" : kind == RackDoc::Kind::midiEffect ? "MidiEffectGroupDevice" : "AudioEffectGroupDevice";
        const std::string branchTag = drum ? "DrumBranch" : kind == RackDoc::Kind::instrument ? "InstrumentBranch" : kind == RackDoc::Kind::midiEffect ? "MidiEffectBranch" : "AudioEffectBranch";
        const std::string chainPath = kind == RackDoc::Kind::instrument ? "DeviceChain/MidiToAudioDeviceChain/Devices"
                                      : kind == RackDoc::Kind::midiEffect ? "DeviceChain/MidiToMidiDeviceChain/Devices"
                                                                         : "DeviceChain/AudioToAudioDeviceChain/Devices";
        out = sk[tag];
        if (out.name.empty())
            return false;
        out.value ("On/Manual", boolean (on));
        out.value ("UserName", ! r->name.empty() ? r->name : label);
        // where each node went: its device element, to put the macro mappings on
        std::map<int, std::pair<int, int>> placeOf; // node → (chain, device index)
        auto* branches = out.child ("Branches");
        for (int c = 0; c < (int) r->chains.size(); ++c)
        {
            const auto& chain = r->chains[(std::size_t) c];
            Node b = sk[branchTag];
            b.set ("Id", num (c));
            b.value ("Name/EffectiveName", chain.name);
            b.value ("Name/UserName", chain.name);
            b.value ("IsSoloed", boolean (chain.solo));
            b.value ("IsSelected", boolean (c == r->selectedChain));
            b.value ("MixerDevice/Speaker/Manual", boolean (chain.active));
            b.value ("MixerDevice/Volume/Manual", num (std::clamp ((double) chain.volume, minGain, maxGain)));
            b.value ("MixerDevice/Panorama/Manual", num ((double) chain.pan));
            auto zone = [&b] (const std::string& path, const RackZone& z) {
                b.value (path + "/Min", num (z.lo));
                b.value (path + "/Max", num (z.hi));
                b.value (path + "/CrossfadeMin", num (z.fadeLo));
                b.value (path + "/CrossfadeMax", num (z.fadeHi));
            };
            zone ("BranchSelectorRange", chain.select);
            zone ("ZoneSettings/KeyRange", chain.key);
            zone ("ZoneSettings/VelocityRange", chain.velocity);
            if (drum)
                drumBranch (b, *r, chain, selfTarget);
            if (auto* devices = b.at (chainPath))
                for (const auto n : chain.nodes)
                {
                    if (n < 0 || n >= (int) doc.nodes.size())
                        continue;
                    const auto& node = doc.nodes[(std::size_t) n];
                    Node d;
                    bool made = false;
                    if (rackPresetMode && ((node.generator && node.channel.instrument == InstrumentKind::plugin) || (! node.generator && node.effect.kind == EffectKind::plugin)))
                    {
                        // [LIVE, round 190hr] Live 12.4.16 closed ("A serious program error") on each LYNX-written .adg
                        // holding a VST3 plugin device (kHs Gain, no saved state), while the same racks without it, nested
                        // racks, Instrument / MIDI Effect / Drum Racks loaded: plugins stay out of rack presets until a
                        // plugin with a state Live saved is checked
                        note ("Plugin left out of the Live rack preset (Live 12.4 closes on it): " + patcher::nodeName (node));
                        continue;
                    }
                    if (! node.generator && liveOriginDevice (node.effect, chain.name, d))
                        made = true;
                    else if (node.generator && node.channel.instrument == InstrumentKind::plugin)
                        made = pluginDevice (node.channel.plugin, true, true, d);
                    else if (drum && node.generator && node.channel.instrument == InstrumentKind::sampler) // (round 190ec)
                        made = simplerDevice (node.channel, d);
                    else if (node.generator && rack::isRack (node.channel))
                        made = rackDevice (node.channel.patcher, true, node.label, d, depth + 1);
                    else if (! node.generator && node.effect.kind == EffectKind::plugin)
                        made = pluginDevice (node.effect.plugin, false, node.effect.enabled, d);
                    else if (! node.generator && rack::isRack (node.effect))
                        made = rackDevice (node.effect.patcher, node.effect.enabled, node.label, d, depth + 1);
                    if (! made)
                    {
                        note ("Rack device not exported (LYNX built-in or not VST2 / VST3): " + patcher::nodeName (node) + " in " + chain.name);
                        continue;
                    }
                    d.set ("Id", num ((int) devices->kids.size()));
                    placeOf[n] = { c, (int) devices->kids.size() };
                    devices->add (std::move (d));
                }
            if (branches != nullptr)
                branches->add (std::move (b));
        }
        if (drum)
            drumReturns (doc, *r, out);
        for (int k = 0; k < rackMacroCount; ++k)
        {
            const auto n = std::to_string (k);
            const auto& m = r->macros[(std::size_t) k];
            out.value ("MacroControls." + n + "/Manual", num ((double) m.value));
            out.value ("MacroDisplayNames." + n, m.name.empty() ? "Macro " + std::to_string (k + 1) : m.name);
            out.value ("MacroDefaults." + n, num (m.defaultValue < 0.0f ? -1.0 : (double) m.defaultValue));
            out.value ("ExcludeMacroFromRandomization." + n, boolean (m.excludeFromRandom));
            out.value ("ExcludeMacroFromSnapshots." + n, boolean (m.excludeFromVariations));
        }
        out.value ("NumVisibleMacroControls", num (r->shownMacros));
        out.value ("ChainSelector/Manual", num ((double) r->selector));
        out.value ("ChainSelectorFilterMidiCtrl", boolean (r->selectorFiltersCtrl));
        out.value ("IsAutoSelectEnabled", boolean (r->autoSelect));
        out.value ("AreMacroControlsVisible", boolean (r->showMacros));
        out.value ("IsBranchesListVisible", boolean (r->showChains));
        out.value ("AreDevicesVisible", boolean (r->showDevices));
        out.value ("IsRangesEditorVisible", boolean (r->zoneEditor >= 0));
        out.value ("AreMacroVariationsControlsVisible", boolean (r->showVariations));
        if (drum) // the Drum Rack's views [DATA member names]
        {
            out.value ("ArePadsVisible", boolean (r->showPads));
            out.value ("IsMidiSectionVisible", boolean (r->showIO));
            out.value ("AreSendsVisible", boolean (r->showSends));
            out.value ("IsReturnBranchesListVisible", boolean (r->showReturns));
            out.value ("PadScrollPosition", num (std::clamp (r->padScroll, 0, rack::drumPadRows - 4)));
        }
        if (auto* snapshots = out.at ("MacroVariations/MacroSnapshots"))
            for (int i = 0; i < (int) r->variations.size(); ++i)
            {
                const auto& v = r->variations[(std::size_t) i];
                Node s = sk["MacroSnapshot"];
                s.set ("Id", num (i));
                s.value ("SnapshotName", v.name);
                for (int k = 0; k < rackMacroCount; ++k)
                {
                    const auto has = v.has[(std::size_t) k];
                    s.value ("MacroValues." + std::to_string (k), num (has ? (double) v.values[(std::size_t) k] : -1.0));
                    s.value ("MacroHasValue." + std::to_string (k), boolean (has));
                }
                snapshots->add (std::move (s));
            }
        // the mappings
        for (int k = 0; k < rackMacroCount; ++k)
            for (const auto& x : r->macros[(std::size_t) k].mappings)
            {
                Node* parameter = nullptr;
                double lo = x.min, hi = x.max;
                switch (x.target)
                {
                    case RackMapping::Target::selector:
                        parameter = out.child ("ChainSelector");
                        lo *= 127.0, hi *= 127.0;
                        break;
                    case RackMapping::Target::chainVolume:
                    case RackMapping::Target::chainPan:
                        if (branches != nullptr && x.chain >= 0 && x.chain < (int) branches->kids.size())
                            parameter = branches->kids[(std::size_t) x.chain].at (x.target == RackMapping::Target::chainVolume ? "MixerDevice/Volume" : "MixerDevice/Panorama");
                        if (x.target == RackMapping::Target::chainVolume)
                            lo = rack::volumeGain (x.min), hi = rack::volumeGain (x.max);
                        else
                            lo = x.min * 2.0 - 1.0, hi = x.max * 2.0 - 1.0;
                        break;
                    case RackMapping::Target::param:
                    {
                        const auto place = placeOf.find (x.node);
                        if (place == placeOf.end() || branches == nullptr)
                            break;
                        auto* devices = branches->kids[(std::size_t) place->second.first].at (chainPath);
                        if (devices == nullptr)
                            break;
                        auto& device = devices->kids[(std::size_t) place->second.second];
                        if (device.name == "AudioEffectGroupDevice" || device.name == "InstrumentGroupDevice" || device.name == "MidiEffectGroupDevice")
                        {
                            if (x.param < rackMacroCount)
                                parameter = device.child ("MacroControls." + std::to_string (x.param));
                            lo *= 127.0, hi *= 127.0;
                        }
                        else if (device.name == "PluginDevice" && device.at ("PluginDesc/VstPluginInfo") != nullptr)
                        {
                            // a VST2 parameter (Live keeps 0..1 and the parameter's index as its id [DATA]); VST3 ids are not
                            // LYNX's indices: listed
                            if (auto* list = device.child ("ParameterList"))
                            {
                                Node p = sk["PluginFloatParameter"];
                                p.set ("Id", num ((int) list->kids.size()));
                                p.value ("ParameterName", "");
                                p.value ("ParameterId", num (x.param));
                                p.value ("VisualIndex", num ((int) list->kids.size()));
                                p.value ("ParameterValue/Manual", num (rack::mappedValue (x, r->macros[(std::size_t) k].value)));
                                if (auto* lastUser = p.child ("LastUserRange"))
                                {
                                    lastUser->value ("First", "Invalid");
                                    lastUser->value ("Last", "Invalid");
                                }
                                list->add (std::move (p));
                                parameter = list->kids.back().child ("ParameterValue");
                            }
                        }
                        else
                            note ("Macro mapping not exported (a VST3 parameter): " + patcher::nodeName (doc.nodes[(std::size_t) x.node]));
                        break;
                    }
                }
                if (parameter != nullptr)
                    addMapping (*parameter, k, lo, hi);
            }
        return true;
    }

    // ---- tracks
    Node trackNode (const LiveTrack& t, int trackId, int returns, const std::vector<int>& groupIds)
    {
        const char* kind = t.kind == LiveTrack::Kind::midi ? "MidiTrack" : t.kind == LiveTrack::Kind::audio ? "AudioTrack"
                         : t.kind == LiveTrack::Kind::group                                   ? "GroupTrack"
                                                                                              : "ReturnTrack";
        Node n = sk[kind];
        n.set ("Id", num (trackId));
        n.value ("Name/EffectiveName", t.name);
        n.value ("Name/UserName", t.name);
        n.value ("Color", num (std::max (0, alsColourIndex (t.colour))));
        n.value ("TrackGroupId", num (t.group >= 0 ? groupIds[(std::size_t) t.group] : -1));
        // a group's audio input as Live saves it. The Live 11 group template (from a public 11.0.12 set) carries an input
        // routed to a track path of that set ("p46251/p41230/p36996"): Live 12.4 crashes loading it ("invalid map<K, T>
        // key", round 175a: every Live 11 export with a group track) [LIVE, DATA: Live 11.3 / 12 groups]
        if (auto* in = n.at ("DeviceChain/AudioInputRouting"); in != nullptr && t.kind == LiveTrack::Kind::group)
        {
            in->value ("Target", "AudioIn/External/S0");
            in->value ("UpperDisplayString", "Ext. In");
            in->value ("LowerDisplayString", "1/2");
        }
        if (auto* out = n.at ("DeviceChain/AudioOutputRouting"))
        {
            // an insert that feeds only other inserts (FL's "Master" send off): no output, its sends carry it
            const auto noOutput = t.group < 0 && t.insert > 0 && t.kind != LiveTrack::Kind::ret && ! song.mixer[(std::size_t) t.insert].toMaster;
            out->value ("Target", t.group >= 0 ? "AudioOut/GroupTrack" : noOutput ? "AudioOut/None" : mainOut());
            out->value ("UpperDisplayString", t.group >= 0 ? "Group" : noOutput ? "No Output" : "Master");
            out->value ("LowerDisplayString", "");
        }
        if (auto* mixer = n.at ("DeviceChain/Mixer"))
        {
            mixer->value ("Volume/Manual", num (std::clamp (t.gain, minGain, maxGain)));
            mixer->value ("Pan/Manual", num ((double) std::clamp (t.pan, -1.0f, 1.0f)));
            // round 190zp-B (287434): Live's Split Stereo Pan Mode (PanMode 1, SplitStereoPanL / R; see AlsImport.cpp)
            if (t.insert > 0 && t.insert < (int) song.mixer.size() && t.ownsInsert && song.mixer[(std::size_t) t.insert].splitPan)
            {
                const auto& m = song.mixer[(std::size_t) t.insert];
                mixer->value ("PanMode", num (1));
                mixer->value ("SplitStereoPanL/Manual", num ((double) std::clamp (m.panLeft, -1.0f, 1.0f)));
                mixer->value ("SplitStereoPanR/Manual", num ((double) std::clamp (m.panRight, -1.0f, 1.0f)));
            }
            mixer->value ("Speaker/Manual", boolean (! t.muted));
            mixer->value ("SoloSink", boolean (t.solo));
            // round 190kc: Live's Crossfade Assign (0 A, 1 none, 2 B)
            if (t.insert > 0 && t.insert < (int) song.mixer.size() && t.ownsInsert)
                mixer->value ("CrossFadeState/Manual", num ((int) song.mixer[(std::size_t) t.insert].crossfade));
            if (auto* sends = mixer->child ("Sends"))
            {
                sends->kids.clear();
                for (int r = 0; r < returns; ++r)
                {
                    Node h = sk["TrackSendHolder"];
                    h.set ("Id", num (r));
                    h.value ("Send/Manual", num (minGain));
                    // a return track's sends to the returns are off, as Live saves them [LIVE: its default set and
                    // demo sets; round 182b], unless switched on (round 190kc: MixerTrack::returnSendsOn)
                    if (t.kind == LiveTrack::Kind::ret)
                    {
                        const auto& on = song.mixer[(std::size_t) t.insert].returnSendsOn;
                        const auto target = r < (int) exportReturns.size() ? exportReturns[(std::size_t) r] : -1;
                        h.value ("EnabledByUser", std::find (on.begin(), on.end(), target) != on.end() ? "true" : "false");
                    }
                    sends->add (std::move (h));
                }
            }
        }
        // a group track: one GroupTrackSlot per scene in its own Slots list, and NO freeze clip slots (Live 11.0–12.2
        // save it empty; "List of group track freeze sequencer slots not empty" otherwise) [LIVE, DATA]
        if (auto* groupSlots = n.child ("Slots"); groupSlots != nullptr && ! groupSlots->kids.empty())
        {
            const Node slot = groupSlots->kids.front();
            groupSlots->kids.clear();
            for (int s = 0; s < sceneCount; ++s)
            {
                Node one = slot;
                one.set ("Id", num (s));
                groupSlots->add (std::move (one));
            }
        }
        // one clip slot per scene, in the main and the freeze sequencer [LIVE: §9 rule 6]
        for (const auto* seq : { "DeviceChain/MainSequencer/ClipSlotList", "DeviceChain/FreezeSequencer/ClipSlotList" })
            if (auto* slots = n.at (seq))
            {
                slots->kids.clear();
                // group and return tracks keep no clip slots of their own: Live saves a return track's freeze list
                // empty too, and Live 12.4 crashed (access violation) loading a set whose return had one [LIVE,
                // round 182b: Thief / Africa's Calling / Mic Check Ready exports]
                if (t.kind == LiveTrack::Kind::group || t.kind == LiveTrack::Kind::ret)
                    continue;
                for (int s = 0; s < sceneCount; ++s)
                {
                    Node slot = sk["ClipSlot"];
                    slot.set ("Id", num (s));
                    slots->add (std::move (slot));
                }
            }
        return n;
    }

    void setSend (Node& track, int returnIndex, double level)
    {
        if (auto* sends = track.at ("DeviceChain/Mixer/Sends"); sends != nullptr && returnIndex < (int) sends->kids.size())
            sends->kids[(std::size_t) returnIndex].value ("Send/Manual", num (std::clamp (level, minGain, maxGain)));
    }

    void addDevice (Node& track, Node device)
    {
        if (auto* devices = track.at ("DeviceChain/DeviceChain/Devices"))
        {
            device.set ("Id", num ((int) devices->kids.size()));
            devices->add (std::move (device));
        }
    }

    // Round 190xe (G-alsExport): an effect an .als import translated goes back as the Live device it came from
    // (EffectSlot::liveOrigin) — as it was when unchanged; otherwise the changed settings are mapped back through the
    // translator's laws (alsdev::ParamLink, inverted numerically over the parameter's own range). False: no origin.
    // The Live value of `link`'s parameter that the translator's law turns into LYNX value `target`: a scan of the
    // parameter's own range (MidiControllerRange [DATA]), narrowed round the best point (the laws are monotonic in pieces)
    static bool liveValueFor (const alsdev::ParamLink& link, const xml::Element& device, double target, double& out)
    {
        const auto range = device.path (link.live + "/MidiControllerRange");
        const auto now = device.number (link.live + "/Manual", 0.0);
        auto lo = range ? range.number ("Min", now) : now - 10.0 * std::max (1.0, std::abs (now));
        auto hi = range ? range.number ("Max", now) : now + 10.0 * std::max (1.0, std::abs (now));
        if (! (hi > lo) || ! link.value)
            return false;
        const auto err = [&] (double x) { return std::abs ((double) link.value (x) - target); };
        auto best = lo;
        for (int pass = 0; pass < 4; ++pass)
        {
            const auto step = (hi - lo) / 256.0;
            for (int k = 0; k <= 256; ++k)
                if (const auto x = lo + step * k; err (x) < err (best))
                    best = x;
            lo = std::max (lo, best - step);
            hi = std::min (hi, best + step);
        }
        out = best;
        return true;
    }

    // (round 190xe) an instrument an .als import translated whose engine still is the translation's: Live's device goes back
    static bool liveInstrument (const ChannelDef& ch)
    {
        return ! ch.liveOrigin.empty() && (ch.instrument == InstrumentKind::tetra || ch.instrument == InstrumentKind::braid);
    }

    // Round 191h-A (G-alsExport 874f25): an edited Operator (Tetra) / Meld (Braid) goes back as Live's device with the
    // edited values written into it — exact, since both keep Live's units (alsdev::instrumentValueLinks: the state index and
    // the element). False: a changed value has no element (Meld's modulation matrix, a LYNX-only value, the wheel's range):
    // those stay as imported and the caller says so.
    bool liveInstrumentEdits (const xml::Element& origin, const ChannelDef& ch, Node& device)
    {
        ChannelDef imported;
        alsdev::Notes ignored;
        const auto ok = ch.instrument == InstrumentKind::tetra ? alsdev::operatorToTetra (origin, imported, ignored) : alsdev::meldToBraid (origin, imported, ignored);
        if (! ok || imported.instrument != ch.instrument)
            return false;
        std::set<int> written;
        for (const auto& link : alsdev::instrumentValueLinks (origin))
        {
            if (link.index < 0 || (std::size_t) link.index >= ch.modelParams.size() || (std::size_t) link.index >= imported.modelParams.size())
                continue;
            const auto now = ch.modelParams[(std::size_t) link.index];
            written.insert (link.index);
            if (now == imported.modelParams[(std::size_t) link.index])
                continue;
            auto* element = device.at (link.path);
            if (element == nullptr)
                continue;
            auto* target = element->child ("Manual") != nullptr ? element->child ("Manual") : element;
            const auto old = target->get ("Value");
            target->set ("Value", old == "true" || old == "false" ? boolean (now >= 0.5f) : num ((double) now));
        }
        auto pitchRange = ch.misc.pitchRange == imported.misc.pitchRange;
        if (! pitchRange && ch.instrument == InstrumentKind::tetra) // Operator's own wheel range (semitones, as the import reads it)
            if (auto* range = device.at ("Globals/PitchBendRange"); range != nullptr && range->child ("Manual") != nullptr)
            {
                range->child ("Manual")->set ("Value", num ((double) ch.misc.pitchRange));
                pitchRange = true;
            }
        bool rest = ch.modelParams.size() != imported.modelParams.size() || ! pitchRange;
        for (std::size_t i = 0; ! rest && i < ch.modelParams.size(); ++i)
            rest = written.count ((int) i) == 0 && ch.modelParams[i] != imported.modelParams[i];
        return ! rest;
    }

    bool liveOriginDevice (const EffectSlot& fx, const std::string& where, Node& out)
    {
        if (fx.liveOrigin.empty())
            return false;
        xml::Document doc;
        if (! doc.parse (fx.liveOrigin.xml()) || ! doc.root())
            return false;
        const auto device = doc.root();
        out = fromElement (device);
        out.value ("On/Manual", boolean (fx.enabled));
        // round 190zu-C: the side-chain input names its source by this set's track Id and Live's tap point (Pre FX / Post FX
        // / Post Mixer, EffectSlot::sideTap); the device as imported named the old set's Id
        if (auto* target = out.at ("SideChain/RoutedInput/Routable/Target"); target != nullptr && fx.sidechain > 0)
            if (const auto id = trackIdOfInsert.find (fx.sidechain); id != trackIdOfInsert.end())
            {
                target->set ("Value", "AudioIn/Track." + std::to_string (id->second) + "/" + alsdev::liveSideTapName ((std::uint8_t) fx.sideTap));
                if (auto* lower = out.at ("SideChain/RoutedInput/Routable/LowerDisplayString"))
                    lower->set ("Value", alsdev::liveSideTapText ((std::uint8_t) fx.sideTap));
            }
        if (! fx.title.empty())
            out.value ("UserName", fx.title);
        ++result.liveDevicesWritten;
        if (liveOriginFingerprint (fx) == fx.liveOrigin.fingerprint)
            return true;
        alsdev::Context context;
        context.bpm = song.bpm;
        if (fx.kind == EffectKind::utility)
            context.utilityWide = fx.params[6]; // (round 192f)
        const auto t = alsdev::effectFromLiveDevice (device, context);
        if (! t || t->slot.kind != fx.kind || fx.kind == EffectKind::patcher)
        {
            note ("Changes made in LYNX to a device imported from Live are not exported (it goes back as imported): " + where);
            return true;
        }
        bool unmapped = false, inexact = false;
        for (std::size_t i = 0; i < fx.params.size(); ++i)
        {
            if (std::abs (fx.params[i] - t->slot.params[i]) < 1.0e-6f)
                continue;
            const auto link = std::find_if (t->links.begin(), t->links.end(), [i] (const alsdev::ParamLink& l) { return l.param == (int) i && (bool) l.value; });
            auto* manualNode = link != t->links.end() ? out.at (link->live + "/Manual") : nullptr;
            if (manualNode == nullptr)
            {
                unmapped = true;
                continue;
            }
            double best = 0.0;
            if (! liveValueFor (*link, device, (double) fx.params[i], best))
            {
                inexact = true;
                continue;
            }
            const auto manualValue = manualNode->get ("Value");
            const auto isBool = manualValue == "true" || manualValue == "false";
            if (isBool)
                best = best >= 0.5 ? 1.0 : 0.0;
            // round 191h-A (G-alsExport 874f25): only where the inverse is exact — Live's value read back through the import's
            // law gives LYNX's value (within a 1/2000 of the control's travel); else the device keeps its imported value
            if (std::abs ((double) link->value (best) - (double) fx.params[i]) > 5.0e-4)
            {
                inexact = true;
                continue;
            }
            manualNode->set ("Value", isBool ? boolean (best >= 0.5) : num (best));
        }
        if (unmapped)
            note ("Settings changed in LYNX that have no counterpart in Live's " + t->from + " are not exported: " + where);
        if (inexact)
            note ("Settings changed in LYNX that Live's " + t->from + " cannot hold exactly are not exported (it keeps them as imported): " + where);
        return true;
    }

    void insertEffects (Node& track, int insert)
    {
        if (insert < 0 || insert >= (int) song.mixer.size())
            return;
        // round 190bu: a Live track has no dry/wet for its whole device chain
        if (const auto& m = song.mixer[(std::size_t) insert]; m.chainBlend < 1.0f && ! m.effects.empty())
            note ("The effect chain's Blend is not exported (the devices play at full): " + m.name);
        for (std::size_t slotIndex = 0; slotIndex < song.mixer[(std::size_t) insert].effects.size(); ++slotIndex)
        {
            const auto& fx = song.mixer[(std::size_t) insert].effects[slotIndex];
            if (Node d; liveOriginDevice (fx, song.mixer[(std::size_t) insert].name, d))
            {
                if (const auto* devices = track.at ("DeviceChain/DeviceChain/Devices"))
                    liveDeviceAt[{ insert, (int) slotIndex }] = (int) devices->kids.size();
                addDevice (track, std::move (d));
                continue;
            }
            if (fx.kind == EffectKind::plugin)
            {
                Node d;
                if (pluginDevice (fx.plugin, false, fx.enabled, d))
                {
                    if (! fx.title.empty()) // (round 190vt, QW-L1: the slot's own name = Live's Rename Device)
                        d.value ("UserName", fx.title);
                    addDevice (track, std::move (d));
                    continue;
                }
            }
            if (rack::isRack (fx)) // (round 183c)
            {
                Node d;
                if (rackDevice (fx.patcher, fx.enabled, {}, d))
                {
                    if (! fx.title.empty()) // (round 190vt)
                        d.value ("UserName", fx.title);
                    if (const auto* devices = track.at ("DeviceChain/DeviceChain/Devices")) // (round 190yw)
                        rackDeviceAt[{ insert, (int) slotIndex }] = (int) devices->kids.size();
                    addDevice (track, std::move (d));
                    continue;
                }
            }
            note ((fx.kind == EffectKind::plugin ? "Plugin not exported (not VST2 or VST3, or not found): " : "Effect not exported (LYNX built-in): ")
                  + (fx.plugin.name.empty() ? std::string (effectInfo (fx.kind).name) : fx.plugin.name) + " on " + song.mixer[(std::size_t) insert].name);
        }
    }

    // ---- grooves (round 190fm) [SCHEMA 2742-2759: GroovePool{LomId, Grooves, DefaultGrooveId (Live 12)}, Groove Id=…
    // {LomId, Name, Clip, Grid, QuantizationAmount, TimingAmount, RandomAmount, VelocityAmount, Annotation, Selection,
    // SourceContext}; DATA: the shipped Live 12 sets and a Live 11.0.12 set save the same members, SourceContext empty
    // for a groove that came from no file]. Live's Groove Id = the groove's index in LYNX's pool.
    std::string liveGrooveId (std::uint32_t id) const
    {
        const auto& list = song.grooves.grooves;
        for (std::size_t i = 0; i < list.size(); ++i)
            if (id != 0 && list[i].id == id)
                return num ((int) i);
        return "-1";
    }
    void setClipGroove (Node& clip, std::uint32_t id) { clip.value ("GrooveSettings/GrooveId", liveGrooveId (id)); }

    static Node member (const char* name, std::string value)
    {
        Node n;
        n.name = name;
        n.set ("Value", std::move (value));
        return n;
    }

    // One groove: its template as a looping MIDI clip (one note per point, Velocity = the accent), Grid = the base
    Node grooveNode (const Groove& g, int index)
    {
        Pattern p;
        p.name = g.name;
        for (const auto& point : g.points)
        {
            Note n;
            n.channel = 0;
            n.key = 60;
            n.start = point.tick;
            n.length = ppq / 16;
            n.velocity = point.velocity;
            n.release = 64.0f / 127.0f;
            p.notes.push_back (n);
        }
        Node clip = midiClip (p, 0, 0, g.length, 0, false, 0);
        clip.value ("Loop/LoopOn", "true");
        Node value;
        value.name = "Value";
        value.add (std::move (clip));
        Node holder;
        holder.name = "Clip";
        holder.add (std::move (value));

        Node out;
        out.name = "Groove";
        out.set ("Id", num (index));
        out.add (member ("LomId", "0"));
        out.add (member ("Name", g.name));
        out.add (std::move (holder));
        out.add (member ("Grid", num ((int) g.base)));
        const auto percent = [] (float v) { return num (std::round ((double) v * 1.0e6) / 1.0e4); };
        out.add (member ("QuantizationAmount", percent (g.quantize)));
        out.add (member ("TimingAmount", percent (g.timing)));
        out.add (member ("RandomAmount", percent (g.random)));
        out.add (member ("VelocityAmount", percent (g.velocity)));
        out.add (member ("Annotation", ""));
        out.add (member ("Selection", "false"));
        Node source;
        source.name = "SourceContext";
        out.add (std::move (source));
        return out;
    }

    // The set's pool and the main track's GlobalGrooveAmount (percent; LYNX's pool amount 0…1.3)
    void groovePool (Node& set, Node* main)
    {
        if (main != nullptr)
            main->value ("DeviceChain/Mixer/GlobalGrooveAmount/Manual", num (std::round ((double) song.grooves.amount * 1.0e6) / 1.0e4));
        auto* pool = set.child ("GroovePool");
        if (pool == nullptr)
        {
            if (! song.grooves.grooves.empty())
                note ("Groove Pool not exported (no pool in this Live version's set)");
            return;
        }
        if (auto* list = pool->child ("Grooves"))
        {
            list->kids.clear();
            for (std::size_t i = 0; i < song.grooves.grooves.size(); ++i)
                list->add (grooveNode (song.grooves.grooves[i], (int) i));
        }
        pool->value ("DefaultGrooveId", "-1"); // (Live 12 only; LYNX has no default groove for new clips)
        if (! song.grooves.grooves.empty())
            note ("Grooves: Live plays them by its own groove law, which may sound slightly different from LYNX's");
    }

    // ---- clips
    // `keepOutside` (round 190ug, an Arrangement clip): the pattern's notes outside the clip's window go along, hidden, and
    // the clip's Loop shows the window over them (LoopStart = the window's start in the pattern), as Live keeps a trimmed
    // clip's notes and as the import reads a one-shot clip back. Only for a clip inside its pattern (no looping past it).
    Node midiClip (const Pattern& p, int channel, std::int64_t start, std::int64_t length, std::int64_t offset, bool muted, int id,
                   bool keepOutside = false)
    {
        Node c = sk["MidiClip"];
        c.set ("Id", num (id));
        c.set ("Time", num (beats (start)));
        keepOutside = keepOutside && offset >= 0 && offset + length <= p.effectiveLength (song.meter());
        const auto origin = keepOutside ? offset : std::int64_t { 0 }; // (the content time of pattern tick `offset`)
        const auto len = beats (length);
        c.value ("CurrentStart", num (beats (start)));
        c.value ("CurrentEnd", num (beats (start + length)));
        c.value ("Name", p.name);
        c.value ("Color", num (std::max (0, alsColourIndex (p.colour))));
        c.value ("Disabled", boolean (muted));
        writeLiveScale (c, song, "IsInKey");
        if (auto* loop = c.child ("Loop"))
        {
            loop->value ("LoopStart", num (beats (origin)));
            loop->value ("LoopEnd", num (beats (origin) + len));
            loop->value ("StartRelative", "0");
            loop->value ("LoopOn", "false");
            loop->value ("OutMarker", num (beats (origin) + len));
            loop->value ("HiddenLoopStart", num (beats (origin)));
            loop->value ("HiddenLoopEnd", num (beats (origin) + len));
        }
        // round 190pm (P19): Live 12 has no ratchets: they go as their strikes, notes of their own (Chance and Velocity
        // Deviation stay on each); a Condition has no Live field (the note plays on every pass), listed once a set
        int ratcheted = 0;
        const auto clipNotes = noteconditions::withRatchetsAsNotes (p.notes, &ratcheted);
        std::map<int, std::vector<const Note*>> byKey;
        auto conditioned = false;
        for (const auto& n : clipNotes)
            if (n.channel == channel && (keepOutside || (n.start >= offset && n.start < offset + length)))
            {
                byKey[n.key].push_back (&n);
                conditioned = conditioned || n.hasCondition();
            }
        if (ratcheted > 0)
            note ("Notes with ratchets are written as their strikes, notes of their own (Live has no ratchets)");
        if (conditioned)
            note ("Notes with a Condition (first pass, fill, cycle) play on every pass in Live (it has no note conditions)");
        auto* keyTracks = c.at ("Notes/KeyTracks");
        int noteId = 1, kt = 0;
        // Live 12's probability groups (round 187c): each group's notes by NoteId [LIVE 12.4 save: NoteProbabilityGroup
        // { GroupType 0 = Play All / 1 = Play One, Notes/NoteId, Probability, GroupId }]
        struct ChanceGroup
        {
            bool playOne = false;
            float chance = 1.0f;
            std::vector<int> ids;
        };
        std::map<int, ChanceGroup> chanceGroups;
        std::vector<std::pair<int, NoteCurvesRef>> expression; // (NoteId, the note's curves as exported)
        if (keyTracks != nullptr)
        {
            keyTracks->kids.clear();
            for (const auto& [key, notes] : byKey)
            {
                Node track = sk["KeyTrack"];
                track.set ("Id", num (kt++));
                track.value ("MidiKey", num (key));
                auto* list = track.child ("Notes");
                if (list == nullptr)
                    continue;
                list->kids.clear();
                for (const auto* n : notes)
                {
                    Node e;
                    e.name = "MidiNoteEvent";
                    e.set ("Time", num (beats (n->start - offset + origin))); // (keepOutside: the pattern's own time)
                    e.set ("Duration", num (beats (keepOutside ? n->length : std::min (n->length, offset + length - n->start))));
                    e.set ("Velocity", num (std::clamp ((double) n->velocity * 127.0, 1.0, 127.0)));
                    // Live 11 writes every attribute; Live 12 leaves out the default ones (same order) [DATA]
                    // the note's Velocity Range and Chance (round 187c)
                    const auto deviation = std::round (std::clamp ((double) n->velocityRange * 127.0, -127.0, 127.0) * 1.0e4) / 1.0e4;
                    if (live11 || deviation != 0.0)
                        e.set ("VelocityDeviation", num (deviation));
                    e.set ("OffVelocity", num (std::clamp ((double) n->release * 127.0, 0.0, 127.0)));
                    if (live11 || n->chance < 1.0f)
                        e.set ("Probability", num (std::clamp ((double) n->chance, 0.0, 1.0)));
                    if (live11 || n->muted)
                        e.set ("IsEnabled", n->muted ? "false" : "true");
                    if (n->chanceGroup > 0 && ! live11)
                    {
                        auto& g = chanceGroups[n->chanceGroup];
                        g.playOne = n->chanceOne;
                        g.chance = n->chance;
                        g.ids.push_back (noteId);
                    }
                    if (n->curves.has())
                    {
                        // (a note cut by the clip's end keeps the part that sounds)
                        auto curves = ! keepOutside && n->start + n->length > offset + length ? notecurves::slice (n->curves, 0.0, (double) (offset + length - n->start))
                                                                            : n->curves;
                        // Live has no fine pitch per note: a pitch bend carries it (without one it stays unexported, as before)
                        if (n->finePitch != 0.0f && curves.has() && ! curves->lane (NoteCurveLane::pitch).empty())
                        {
                            for (auto& point : curves.edit().lane (NoteCurveLane::pitch))
                                point.value += n->finePitch;
                            curves.tidy();
                        }
                        if (curves.has())
                            expression.emplace_back (noteId, std::move (curves));
                    }
                    e.set ("NoteId", num (noteId++));
                    list->add (std::move (e));
                }
                keyTracks->add (std::move (track));
            }
        }
        c.value ("Notes/NoteIdGenerator/NextId", num (noteId));
        writePerNoteExpression (c, expression);
        if (auto* groups = c.at ("Notes/NoteProbabilityGroups"); groups != nullptr && ! chanceGroups.empty())
        {
            int index = 0;
            for (const auto& [id, g] : chanceGroups)
            {
                if (g.ids.size() < 2)
                    continue; // (a group cut down to one note by the clip's span plays as that note)
                Node group;
                group.name = "NoteProbabilityGroup";
                group.set ("Id", num (index++));
                Node type;
                type.name = "GroupType";
                type.set ("Value", g.playOne ? "1" : "0");
                group.add (std::move (type));
                Node ids;
                ids.name = "Notes";
                for (auto noteIdOf : g.ids)
                {
                    Node one;
                    one.name = "NoteId";
                    one.set ("NoteId", num (noteIdOf));
                    ids.add (std::move (one));
                }
                group.add (std::move (ids));
                Node probability;
                probability.name = "Probability";
                probability.set ("Value", num (std::clamp ((double) g.chance, 0.0, 1.0)));
                group.add (std::move (probability));
                Node groupId;
                groupId.name = "GroupId";
                groupId.set ("Value", num (index));
                group.add (std::move (groupId));
                groups->add (std::move (group));
            }
            c.value ("Notes/ProbabilityGroupIdGenerator/NextId", num (index + 1));
        }
        return c;
    }

    // The notes' expression (MPE stage 2, round 190hy; the import's perNoteCurvesOf has the format and its evidence): a
    // PerNoteEventList per lane that has points, linear points only (no CurveControl). Clips without any keep the
    // skeleton's empty store, as Live writes it.
    void writePerNoteExpression (Node& clip, const std::vector<std::pair<int, NoteCurvesRef>>& expression)
    {
        auto* lists = clip.at ("Notes/PerNoteEventStore/EventLists");
        if (lists == nullptr || expression.empty())
            return;
        lists->kids.clear();
        int listId = 0;
        for (const auto& [id, curves] : expression)
            for (const auto lane : { NoteCurveLane::pitch, NoteCurveLane::timbre, NoteCurveLane::pressure })
            {
                const auto& points = curves->lane (lane);
                if (points.empty())
                    continue;
                Node list;
                list.name = "PerNoteEventList";
                list.set ("Id", num (listId++));
                list.set ("NoteId", num (id));
                list.set ("CC", lane == NoteCurveLane::pitch ? "-2" : lane == NoteCurveLane::timbre ? "74" : "-1");
                Node events;
                events.name = "Events";
                for (const auto& point : points)
                {
                    const auto x = (double) point.value;
                    // pitch: 8191.5 / 48 per semitone; slide: the inverse of core/Mpe.h's timbre law, unrounded
                    const auto value = lane == NoteCurveLane::pitch ? std::clamp (x * 8191.5 / (double) notecurves::maxPitchCents, -8191.5, 8191.5)
                                       : lane == NoteCurveLane::timbre ? std::clamp (x >= 0.5 ? 64.0 + (x - 0.5) * 126.0 : x * 128.0, 0.0, 127.0)
                                                                       : std::clamp (x * 127.0, 0.0, 127.0);
                    Node event;
                    event.name = "PerNoteEvent";
                    event.set ("TimeOffset", num (std::max (0.0, (double) point.tick / (double) ppq)));
                    event.set ("Value", num (value));
                    events.add (std::move (event));
                }
                list.add (std::move (events));
                lists->add (std::move (list));
            }
    }

    // Round 190sa (Q6, Live's Patience in Live 12.4): a clip on a muted Playlist track doesn't play in LYNX (nor in FL);
    // Live has no muted lane of a track, so it goes in as a deactivated clip (Live's Disabled: shown, silent). Before,
    // Patience's take lanes (imported as muted rows under their track) played over the main lane in Live.
    bool onMutedRow (const Clip& clip) const noexcept
    {
        return song.isTrackMuted (clip.track); // (as Song's automation playback asks)
    }

    // Round 190xe (G-alsExport, take lanes 26 → 0 in 190ww): a Playlist row that is a take lane (core/Comping.h: a lane of a
    // comp group, or a lane an .als import made under its track) and the row it is a lane of (the nearest row above that
    // is none), with its place among that row's lanes. Live 12 keeps them as the track's TakeLanes [DATA, LIVE 12.4.16:
    // 190ug's s9-takelanes-live.als]: TakeLanes/TakeLanes/TakeLane{LomId, Height, IsContentSelectedInDocument,
    // ClipAutomation/Events (the lane's clips, as arrangement clips), Name, Annotation, Audition,
    // ArrangementClipsListWrapper}, AreTakeLanesFolded; each clip's TakeId = its lane's number (1 …).
    struct LaneOf
    {
        int parent = -1, index = -1;
    };
    LaneOf laneOf (int row) const
    {
        if (row < 0 || row >= (int) song.playlistTracks.size() || ! comp::isTakeLane (song, row))
            return {};
        int parent = row - 1;
        while (parent >= 0 && comp::isTakeLane (song, parent))
            --parent;
        if (parent < 0)
            return {};
        return { parent, row - parent - 1 };
    }
    void addTakeLane (Node& track, int laneRow, std::vector<Node> clips)
    {
        auto* lanes = track.at ("TakeLanes/TakeLanes");
        if (lanes == nullptr)
            return;
        Node lane = named ("TakeLane");
        lane.set ("Id", num ((int) lanes->kids.size()));
        lane.add (scalar ("LomId", "0"));
        lane.add (scalar ("Height", "51"));
        lane.add (scalar ("IsContentSelectedInDocument", "false"));
        Node automation = named ("ClipAutomation");
        Node events = named ("Events");
        const auto take = (int) lanes->kids.size() + 1;
        for (auto& c : clips)
        {
            c.value ("TakeId", num (take));
            events.add (std::move (c));
        }
        automation.add (std::move (events));
        lane.add (std::move (automation));
        const auto& row = song.playlistTracks[(std::size_t) laneRow];
        lane.add (scalar ("Name", row.name.empty() ? "Take " + std::to_string (take) : row.name));
        lane.add (scalar ("Annotation", ""));
        lane.add (scalar ("Audition", "false"));
        Node wrapper = named ("ArrangementClipsListWrapper");
        wrapper.set ("LomId", "0");
        lane.add (std::move (wrapper));
        lanes->add (std::move (lane));
        ++result.takeLanesWritten;
    }
    // every lane of Playlist row `parent`, in order (empty ones too: Live numbers its lanes), each with its clips
    void addTakeLanes (Node& track, int parent, const std::function<std::vector<Node> (int row)>& clipsOf)
    {
        const auto timeOf = [] (const Node& c) {
            double x = 0.0;
            std::istringstream in (c.get ("Time")); // (num()'s text, read in the classic locale; libc++ has no from_chars for double)
            in.imbue (std::locale::classic());
            in >> x;
            return x;
        };
        for (int r = parent + 1; r < (int) song.playlistTracks.size() && laneOf (r).parent == parent; ++r)
        {
            auto clips = clipsOf (r);
            std::stable_sort (clips.begin(), clips.end(), [&timeOf] (const Node& a, const Node& b) { return timeOf (a) < timeOf (b); });
            addTakeLane (track, r, std::move (clips));
        }
        if (auto* folded = track.at ("TakeLanes/AreTakeLanesFolded"); folded != nullptr && parent < (int) song.playlistTracks.size())
            folded->set ("Value", boolean (song.playlistTracks[(std::size_t) parent].collapsed));
    }

    // Round 190sa (Q6, LYNX's .als opened in Live 12.4.16): Live keeps a track's arrangement clips in time order, one at a
    // time. On load it deletes every clip written after a later-starting one ("Repair Track: Delete clip because of wrong
    // clip order") and cuts a clip where the next one starts ("Resize end of clip ... partly overlapped"); its log is the
    // only place that says so. LYNX wrote a track's clips in Playlist order, so Live's Patience came back without main-lane
    // clips (Coffee Lead 128-160, Mello 128-192, Rose Bass 160-224...). Now the clips go in time order (Live's Ids are
    // only labels); a deactivated clip (muted, or on a muted Playlist track: Live 12's take lanes, imported as muted rows
    // under their track) that would overlap another clip is left out instead of cutting a playing one, and what Live
    // still cuts or drops (clips of one channel playing at once from several Playlist rows) is listed.
    void tidyArrangement (Node& events, const std::string& trackName)
    {
        if (events.kids.size() < 2)
            return;
        const auto valueOf = [] (const Node& c, std::string_view what) {
            for (const auto& k : c.kids)
                if (k.name == what)
                    return k.get ("Value");
            return std::string();
        };
        const auto numberOf = [&valueOf] (const Node& c, std::string_view what) {
            double x = 0.0;
            std::istringstream in (valueOf (c, what)); // (num()'s text, read in the classic locale)
            in.imbue (std::locale::classic());
            in >> x;
            return x;
        };
        const auto disabled = [&valueOf] (const Node& c) { return valueOf (c, "Disabled") == "true"; };
        std::stable_sort (events.kids.begin(), events.kids.end(), [&numberOf] (const Node& a, const Node& b) {
            return numberOf (a, "CurrentStart") < numberOf (b, "CurrentStart");
        });
        constexpr double eps = 1.0e-9;
        // the playing clips' spans, then the deactivated clips that fit around them (in time order, none overlapping)
        std::vector<std::pair<double, double>> playing;
        for (auto& c : events.kids)
            if (! disabled (c))
                playing.emplace_back (numberOf (c, "CurrentStart"), numberOf (c, "CurrentEnd"));
        const auto overlaps = [eps] (const std::vector<std::pair<double, double>>& spans, double a, double b) {
            return std::any_of (spans.begin(), spans.end(), [=] (const auto& s) { return a < s.second - eps && s.first < b - eps; });
        };
        std::vector<Node> kept;
        std::vector<std::pair<double, double>> taken = playing;
        int leftOut = 0;
        for (auto& c : events.kids)
        {
            const auto a = numberOf (c, "CurrentStart"), b = numberOf (c, "CurrentEnd");
            if (disabled (c))
            {
                if (overlaps (taken, a, b))
                {
                    ++leftOut;
                    continue;
                }
                taken.emplace_back (a, b);
            }
            kept.push_back (std::move (c));
        }
        events.kids = std::move (kept);
        if (leftOut > 0)
            note ("Muted clips that overlap other clips on one Live track left out (Live plays one clip at a time per track; they "
                  "don't play): " + std::to_string (leftOut) + " on " + trackName);
        int cut = 0, dropped = 0;
        for (std::size_t i = 1; i < events.kids.size(); ++i)
        {
            const auto prevStart = numberOf (events.kids[i - 1], "CurrentStart"), prevEnd = numberOf (events.kids[i - 1], "CurrentEnd");
            const auto start = numberOf (events.kids[i], "CurrentStart");
            if (std::abs (start - prevStart) <= eps)
                ++dropped;
            else if (start < prevEnd - eps)
                ++cut;
        }
        if (cut > 0)
            note ("Clips that overlap on one Live track: Live cuts each where the next starts (" + std::to_string (cut) + " on " + trackName + ")");
        if (dropped > 0)
            note ("Clips that start together on one Live track: Live keeps one of them (" + std::to_string (dropped) + " left out by Live on "
                  + trackName + ")");
    }

    Node audioClip (const Clip& clip, int id, bool muted)
    {
        Node c = sk["AudioClip"];
        const auto& ch = song.channels[(std::size_t) clip.channel];
        c.set ("Id", num (id));
        c.set ("Time", num (beats (clip.start)));
        c.value ("CurrentStart", num (beats (clip.start)));
        c.value ("CurrentEnd", num (beats (clip.end())));
        c.value ("Name", ch.name);
        c.value ("Disabled", boolean (muted));
        const auto mode = warpModeOf (ch.sampler);
        c.value ("IsWarped", "true");
        c.value ("WarpMode", num (mode));
        { // the warp mode's own settings (round 190fm; ALS_FORMAT §21): the skeleton holds Live's defaults
            const auto& w = ch.sampler.warpModes;
            c.value ("GranularityTones", num ((double) w.tonesGrain));
            c.value ("GranularityTexture", num ((double) w.textureGrain));
            c.value ("FluctuationTexture", num ((double) w.textureFlux));
            c.value ("TransientResolution", num ((int) w.beatsPreserve));
            c.value ("TransientLoopMode", num ((int) w.beatsLoop));
            c.value ("TransientEnvelope", num ((double) w.beatsEnvelope));
            c.value ("ComplexProFormants", num ((double) w.proFormants));
            c.value ("ComplexProEnvelope", num ((double) w.proEnvelope));
        }
        // a Beats (or, round 190ik, Complex Pro / Texture) channel's offline transposition (stretchPitch) is the clip's
        // transpose in Live
        const auto baked = (mode == 0 || mode == 2 || mode == 6) && ch.sampler.keepPitch && ch.sampler.bakesPitch() && ch.sampler.stretchBeats > 0.0f
                               ? (double) ch.sampler.stretchPitch
                               : 0.0;
        const auto pitch = mode == 3 ? 0.0 : std::clamp ((double) clip.pitch + baked, -48.0, 48.0);
        const auto coarse = std::round (pitch);
        c.value ("PitchCoarse", num (coarse));
        c.value ("PitchFine", num ((pitch - coarse) * 100.0));
        c.value ("SampleVolume", num ((double) clip.gain));
        // content beats ↔ sample seconds: one rate, the clip's stretch [import: stretch = beats per second · 60 / bpm]
        const auto seconds = options.sampleSeconds ? options.sampleSeconds (ch.samplePath) : 0.0;
        const auto spanSeconds = seconds > 0.0 ? seconds : 1.0;
        // a channel stretched to a length in beats (an imported warped clip, FL's stretch): its beats per file second
        const auto beatsPerSecond = (ch.sampler.keepPitch && ch.sampler.stretchBeats > 0.0f && seconds > 0.0 ? (double) ch.sampler.stretchBeats / seconds
                                                                                                             : song.bpm / 60.0)
                                    * clip.stretch;
        // the markers: the file's start and end, and in between the channel's warp markers when they bend the tempo
        // (round 175a, M1), each at its content beat (the file spans stretchBeats · the clip's stretch)
        std::vector<std::pair<double, double>> points { { 0.0, 0.0 }, { spanSeconds, spanSeconds * beatsPerSecond } };
        if (ch.sampler.keepPitch && ch.sampler.stretchBeats > 0.0f && seconds > 0.0
            && ! warpStretchMap (ch.sampler.warp, seconds * 1000.0, 1000.0, (double) ch.sampler.stretchBeats * 1000.0).empty())
        {
            StretchMap beatsOf;
            for (const auto& w : ch.sampler.warp)
                if (beatsOf.empty() || (w.seconds > beatsOf.back().first + 1e-9 && w.beats > beatsOf.back().second + 1e-9))
                    beatsOf.push_back ({ w.seconds, w.beats });
            const auto b0 = stretchMapOutput (beatsOf, 0.0), b1 = stretchMapOutput (beatsOf, seconds);
            const auto scale = (double) ch.sampler.stretchBeats * clip.stretch / (b1 - b0);
            points = { { 0.0, 0.0 } };
            for (const auto& [sec, beat] : beatsOf)
                if (sec > 1e-6 && sec < seconds - 1e-6)
                    points.push_back ({ sec, (beat - b0) * scale });
            points.push_back ({ seconds, (b1 - b0) * scale });
        }
        if (auto* markers = c.child ("WarpMarkers"))
        {
            markers->kids.clear();
            for (std::size_t k = 0; k < points.size(); ++k)
            {
                Node m;
                m.name = "WarpMarker";
                m.set ("Id", num ((int) k));
                m.set ("SecTime", num (points[k].first));
                m.set ("BeatTime", num (points[k].second));
                markers->add (std::move (m));
            }
        }
        const auto from = beats (clip.offset) + (double) clip.offsetFraction / ppq;
        const auto to = from + beats (clip.length);
        if (auto* loop = c.child ("Loop"))
        {
            loop->value ("LoopStart", num (from));
            loop->value ("LoopEnd", num (to));
            loop->value ("StartRelative", "0");
            loop->value ("LoopOn", "false");
            loop->value ("OutMarker", num (to));
            loop->value ("HiddenLoopStart", num (from));
            loop->value ("HiddenLoopEnd", num (to));
        }
        c.value ("Fades/FadeInLength", num (beats (clip.fadeIn)));
        c.value ("Fades/FadeOutLength", num (beats (clip.fadeOut)));
        if (auto* ref = c.at ("SampleRef/FileRef"))
        {
            bool relative = false;
            const auto path = options.samplePath ? options.samplePath (ch.samplePath, relative) : ch.samplePath;
            ref->value ("RelativePathType", relative ? "1" : "0");
            ref->value ("RelativePath", relative ? path : std::string());
            ref->value ("Path", relative ? std::string() : path);
            ref->value ("Type", "1");
            ref->value ("LivePackName", "");
            ref->value ("LivePackId", "");
            ref->value ("OriginalFileSize", "0");
            ref->value ("OriginalCrc", "0");
        }
        if (auto* sref = c.child ("SampleRef"))
        {
            sref->value ("LastModDate", "0");
            sref->value ("DefaultDuration", "0");
            sref->value ("DefaultSampleRate", "0");
        }
        if (clip.reversed)
            note ("Reversed audio clips are exported forwards");
        clipEnvelopes (c, clip);
        return c;
    }

    // Round 190gi: the clip's own envelopes → Live's clip envelopes, in clip beats: volume → the track's Clip Gain
    // (MainSequencer/VolumeModulationTarget), pan → the Mixer's Track Panning modulation (Mixer/Pan/ModulationTarget),
    // values on Live's measured laws (clipenv::toLive; an exported audio clip is always warped, so Live plays them, round
    // 190gx). The targets' ids exist only after the renumbering: the PointeeId holds a
    // placeholder that run() replaces per track (clipEnvelopeTargets).
    void clipEnvelopes (Node& c, const Clip& clip)
    {
        const auto* e = clipenv::activeOf (song, clip);
        auto* list = c.at ("Envelopes/Envelopes");
        if (e == nullptr)
            return;
        if (list == nullptr)
        {
            auto* envelopes = c.child ("Envelopes");
            if (envelopes == nullptr)
                return;
            Node inner;
            inner.name = "Envelopes";
            envelopes->add (std::move (inner));
            list = envelopes->child ("Envelopes");
        }
        int id = (int) list->kids.size();
        bool curved = false;
        for (const auto lane : { clipenv::volumeLane, clipenv::panLane })
        {
            const auto& points = clipenv::laneOf (*e, lane);
            if (clipenv::flat (points, clipenv::neutralOf (lane)))
                continue;
            // the events: each point, and a curved segment (FL's curve modes, a tension) sampled at 8 steps; round 190gx:
            // a volume segment is also cut until Live's straight line in its own value (its Clip Gain law, measured in
            // 190gu) keeps LYNX's gain curve within 0.05 dB
            std::vector<std::pair<double, double>> events;
            for (std::size_t k = 0; k < points.size(); ++k)
            {
                events.push_back ({ beats (points[k].tick), clipenv::toLive (lane, points[k].value) });
                if (k + 1 >= points.size() || points[k + 1].tick <= points[k].tick)
                    continue;
                const auto curvedSegment = points[k].mode != 0 || points[k].tension != 0.0f;
                if (! curvedSegment && (lane != clipenv::volumeLane || points[k + 1].value == points[k].value))
                    continue;
                curved = curved || curvedSegment;
                const auto t0 = (double) points[k].tick, t1 = (double) points[k + 1].tick;
                const auto v0 = points[k].value, v1 = points[k + 1].value;
                const auto valueAt = [&] (double t) { return t <= t0 ? v0 : t >= t1 ? v1 : automationCurveAt (points, t); };
                const int pieces = curvedSegment ? 8 : 1;
                for (int j = 0; j < pieces; ++j)
                {
                    const auto a = t0 + (t1 - t0) * j / pieces, b = t0 + (t1 - t0) * (j + 1) / pieces;
                    const auto add = [&] (double t, double live) {
                        if (t < t1)
                            events.push_back ({ t / (double) ppq, live });
                    };
                    if (lane == clipenv::volumeLane)
                        clipenv::subdivide (
                            a, b, valueAt, [] (float v) { return clipenv::volumeToLive (v); }, [] (double l) { return clipenv::liveDb (l); },
                            [] (float v) { return clipenv::laneDb (v); }, add);
                    else
                        add (b, clipenv::toLive (lane, valueAt (b)));
                }
            }
            Node env;
            env.name = "ClipEnvelope";
            env.set ("Id", num (id++));
            Node target;
            target.name = "EnvelopeTarget";
            Node pointee;
            pointee.name = "PointeeId";
            pointee.set ("Value", lane == clipenv::volumeLane ? clipVolumePlaceholder : clipPanPlaceholder);
            target.add (std::move (pointee));
            env.add (std::move (target));
            Node automation;
            automation.name = "Automation";
            Node list2;
            list2.name = "Events";
            int eventId = 0;
            auto add = [&] (double t, double v) {
                Node ev;
                ev.name = "FloatEvent";
                ev.set ("Id", num (eventId++));
                ev.set ("Time", num (t));
                ev.set ("Value", num (v));
                list2.add (std::move (ev));
            };
            add (beforeSong, events.front().second); // (Live's envelopes open with the "before the song" event [DATA])
            for (const auto& [t, v] : events)
                add (t, v);
            automation.add (std::move (list2));
            Node view;
            view.name = "AutomationTransformViewState";
            Node pending;
            pending.name = "IsTransformPending";
            pending.set ("Value", "false");
            view.add (std::move (pending));
            Node transforms;
            transforms.name = "TimeAndValueTransforms";
            view.add (std::move (transforms));
            automation.add (std::move (view));
            env.add (std::move (automation));
            Node loopSlot;
            loopSlot.name = "LoopSlot";
            Node value;
            value.name = "Value";
            loopSlot.add (std::move (value));
            env.add (std::move (loopSlot));
            Node scroller;
            scroller.name = "ScrollerTimePreserver";
            for (const auto* edge : { "LeftTime", "RightTime" })
            {
                Node t;
                t.name = edge;
                t.set ("Value", "0");
                scroller.add (std::move (t));
            }
            env.add (std::move (scroller));
            list->add (std::move (env));
        }
        if (curved)
            note ("Clip envelope curves are written as straight segments (8 per curved segment)");
    }
    // Round 190ug: a grid MIDI clip's pattern events on its own track's mixer (volume, pan, a send to a return) → the
    // Session clip's clip envelopes, absolute automation of those controls while the clip plays [LIVE 12.4: the round's
    // probe set s1 saved by Live]; the import turns them back into the pattern's events. An event holds its value until the
    // next one, so each change is written as Live writes a jump: the value before, then the new one, at the same time.
    // The targets' ids exist only after the renumbering (placeholders, clipEnvelopeTargets). Lanes on other targets
    // (devices, plugins, other tracks) are listed.
    void gridEventEnvelopes (Node& c, const Pattern& p, std::int64_t offset, std::int64_t length, const LiveTrack& track,
                             const std::map<int, int>& returnOf)
    {
        auto* list = c.at ("Envelopes/Envelopes");
        if (p.events.empty())
            return;
        if (list == nullptr)
        {
            auto* envelopes = c.child ("Envelopes");
            if (envelopes == nullptr)
                return;
            Node inner;
            inner.name = "Envelopes";
            envelopes->add (std::move (inner));
            list = envelopes->child ("Envelopes");
        }
        int id = (int) list->kids.size();
        for (const auto& lane : p.events)
        {
            if (lane.events.empty())
                continue;
            const auto& t = lane.target;
            std::string pointee;
            std::function<double (float)> map;
            if (track.ownsInsert && t.index == track.insert && t.kind == AutomationTargetKind::mixerVolume)
            {
                pointee = mixerVolumePlaceholder;
                map = [] (float v) { return std::clamp ((double) faderGain (v), minGain, maxGain); };
            }
            else if (track.ownsInsert && t.index == track.insert && t.kind == AutomationTargetKind::mixerPan)
            {
                pointee = mixerPanPlaceholder;
                map = [] (float v) { return (double) v * 2.0 - 1.0; };
            }
            else if (const auto r = returnOf.find (t.slot); track.ownsInsert && t.index == track.insert && t.kind == AutomationTargetKind::mixerSend
                                                             && r != returnOf.end() && t.slot != t.index)
            {
                pointee = sendPlaceholder + std::to_string (r->second);
                map = [] (float v) { return std::clamp ((double) faderGain (v), minGain, 1.0); };
            }
            // round 190xp (audit 0.1.35 G-alsExport): a parameter of an effect on the track's own insert that goes back
            // as its Live device (190xe's EffectSlot::liveOrigin) → that device parameter's clip envelope, LYNX's values
            // mapped through the translator's law as the arrangement envelopes are; the device's place on the track is
            // only known once the track's devices are written (placeholder, clipEnvelopeTargets)
            else if (track.ownsInsert && t.index == track.insert && t.kind == AutomationTargetKind::effectParam && t.index >= 0
                     && t.index < (int) song.mixer.size() && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
            {
                const auto& fx = song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot];
                auto parsed = std::make_shared<xml::Document>();
                if (! fx.liveOrigin.empty() && parsed->parse (fx.liveOrigin.xml()) && parsed->root())
                {
                    alsdev::Context context;
                    context.bpm = song.bpm;
                    if (fx.kind == EffectKind::utility)
                        context.utilityWide = fx.params[6]; // (round 192f)
                    if (const auto tr = alsdev::effectFromLiveDevice (parsed->root(), context))
                        if (const auto link = std::find_if (tr->links.begin(), tr->links.end(),
                                                            [&] (const alsdev::ParamLink& l) { return l.param == t.param && (bool) l.value; });
                            link != tr->links.end())
                        {
                            pointee = devicePlaceholder + std::to_string (t.index) + ":" + std::to_string (t.slot) + ":" + link->live;
                            map = [parsed, l = *link] (float v) {
                                double x = 0.0;
                                liveValueFor (l, parsed->root(), (double) v, x);
                                return x;
                            };
                        }
                }
            }
            // round 190yw (audit G-alsExport b27041): a macro of a LYNX rack on the track's own insert that goes back as
            // Live's rack (rackDevice): the macro's clip envelope (Patience's Session clips move 228 macros), 0..1 → 0…127
            if (pointee.empty() && track.ownsInsert && t.index == track.insert && t.kind == AutomationTargetKind::effectParam
                && t.param >= 0 && t.param < rackMacroCount && t.index >= 0 && t.index < (int) song.mixer.size() && t.slot >= 0
                && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size()
                && rack::isRack (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot]))
            {
                pointee = devicePlaceholder + std::to_string (t.index) + ":" + std::to_string (t.slot) + ":MacroControls." + std::to_string (t.param);
                map = [] (float v) { return std::clamp ((double) v, 0.0, 1.0) * 127.0; };
            }
            if (pointee.empty())
            {
                note ("Pattern events on a device or another track's control are not written into Live's Session clips: " + p.name);
                continue;
            }
            std::vector<std::pair<double, double>> events;
            float before = lane.valueAt ((double) offset);
            events.push_back ({ 0.0, map (before) });
            for (const auto& e : lane.events)
            {
                if (e.tick <= offset || e.tick >= offset + length)
                    continue;
                const auto at = beats (e.tick - offset);
                if (e.value != before)
                    events.push_back ({ at, map (before) });
                events.push_back ({ at, map (e.value) });
                before = e.value;
            }
            Node env;
            env.name = "ClipEnvelope";
            env.set ("Id", num (id++));
            Node target;
            target.name = "EnvelopeTarget";
            Node pid;
            pid.name = "PointeeId";
            pid.set ("Value", pointee);
            target.add (std::move (pid));
            env.add (std::move (target));
            Node automation;
            automation.name = "Automation";
            Node evs;
            evs.name = "Events";
            int eventId = 0;
            for (const auto& [at, v] : events)
            {
                Node ev;
                ev.name = "FloatEvent";
                ev.set ("Id", num (eventId++));
                ev.set ("Time", num (at));
                ev.set ("Value", num (v));
                evs.add (std::move (ev));
            }
            automation.add (std::move (evs));
            Node view;
            view.name = "AutomationTransformViewState";
            Node pending;
            pending.name = "IsTransformPending";
            pending.set ("Value", "false");
            view.add (std::move (pending));
            Node transforms;
            transforms.name = "TimeAndValueTransforms";
            view.add (std::move (transforms));
            automation.add (std::move (view));
            env.add (std::move (automation));
            Node loopSlot;
            loopSlot.name = "LoopSlot";
            Node loopValue;
            loopValue.name = "Value";
            loopSlot.add (std::move (loopValue));
            env.add (std::move (loopSlot));
            Node scroller;
            scroller.name = "ScrollerTimePreserver";
            for (const char* k : { "LeftTime", "RightTime" })
            {
                Node x;
                x.name = k;
                x.set ("Value", "0");
                scroller.add (std::move (x));
            }
            env.add (std::move (scroller));
            list->add (std::move (env));
        }
    }
    static constexpr const char* mixerVolumePlaceholder = "@lynx-mixer-volume";
    static constexpr const char* mixerPanPlaceholder = "@lynx-mixer-pan";
    static constexpr const char* sendPlaceholder = "@lynx-send-";
    static constexpr const char* clipVolumePlaceholder = "@lynx-clip-volume";
    static constexpr const char* clipPanPlaceholder = "@lynx-clip-pan";
    static constexpr const char* devicePlaceholder = "@lynx-device-"; // (round 190xp) + "<insert>:<slot>:<the parameter's path>"

    // after the renumbering: each track's clip envelope placeholders → its own targets' ids
    void clipEnvelopeTargets (Node& track)
    {
        const auto* vol = track.at ("DeviceChain/MainSequencer/VolumeModulationTarget");
        const auto* pan = track.at ("DeviceChain/Mixer/Pan/ModulationTarget");
        const auto volId = vol != nullptr ? vol->get ("Id") : std::string(), panId = pan != nullptr ? pan->get ("Id") : std::string();
        // (round 190ug) a grid MIDI clip's mixer envelopes: the Mixer's own automation targets
        const auto* mixVol = track.at ("DeviceChain/Mixer/Volume/AutomationTarget");
        const auto* mixPan = track.at ("DeviceChain/Mixer/Pan/AutomationTarget");
        auto* sends = track.at ("DeviceChain/Mixer/Sends");
        auto* devices = track.at ("DeviceChain/DeviceChain/Devices");
        std::function<void (Node&)> walk = [&] (Node& n) {
            if (n.name == "PointeeId")
            {
                const auto v = n.get ("Value");
                if (v == clipVolumePlaceholder)
                    n.set ("Value", volId);
                else if (v == clipPanPlaceholder)
                    n.set ("Value", panId);
                else if (v == mixerVolumePlaceholder && mixVol != nullptr)
                    n.set ("Value", mixVol->get ("Id"));
                else if (v == mixerPanPlaceholder && mixPan != nullptr)
                    n.set ("Value", mixPan->get ("Id"));
                else if (v.rfind (sendPlaceholder, 0) == 0 && sends != nullptr)
                {
                    const auto k = std::atoi (v.c_str() + std::strlen (sendPlaceholder));
                    if (k >= 0 && k < (int) sends->kids.size())
                        if (const auto* at = sends->kids[(std::size_t) k].at ("Send/AutomationTarget"))
                            n.set ("Value", at->get ("Id"));
                }
                else if (v.rfind (devicePlaceholder, 0) == 0 && devices != nullptr) // (round 190xp)
                {
                    int insert = -1, slot = -1, used = 0;
                    if (std::sscanf (v.c_str() + std::strlen (devicePlaceholder), "%d:%d:%n", &insert, &slot, &used) == 2 && used > 0)
                    {
                        // (round 190yw: a rack's macro, MacroControls.<k>, on the rack written back by rackDevice)
                        int place = -1;
                        if (const auto d = liveDeviceAt.find ({ insert, slot }); d != liveDeviceAt.end())
                            place = d->second;
                        else if (const auto r = rackDeviceAt.find ({ insert, slot }); r != rackDeviceAt.end())
                            place = r->second;
                        if (place >= 0 && place < (int) devices->kids.size())
                            if (const auto* at = devices->kids[(std::size_t) place].at (
                                    v.substr (std::strlen (devicePlaceholder) + (std::size_t) used) + "/AutomationTarget"))
                                n.set ("Value", at->get ("Id"));
                    }
                }
            }
            for (auto& k : n.kids)
                walk (k);
        };
        walk (track);
        // (round 190xp) a device envelope whose device did not go back as a Live device: dropped, and listed
        std::function<void (Node&)> drop = [&] (Node& n) {
            if (n.name == "Envelopes")
                for (auto k = n.kids.begin(); k != n.kids.end();)
                    if (const auto* id = k->at ("EnvelopeTarget/PointeeId"); k->name == "ClipEnvelope" && id != nullptr && id->get ("Value").rfind (devicePlaceholder, 0) == 0)
                    {
                        note ("A clip envelope of a device that is not written back as a Live device is not exported");
                        k = n.kids.erase (k);
                    }
                    else
                        ++k;
            for (auto& k : n.kids)
                drop (k);
        };
        drop (track);
    }

    // ---- the clip grid → Session view (round 181c). Launch numbers as read in Live 12's Clip View [LIVE: REA_rodada181a.md]
    void sessionSettings (Node& c, const ClipGridSlot& slot, double contentStart, double contentEnd)
    {
        if (! slot.name.empty())
            c.value ("Name", slot.name);
        if (slot.colour != 0)
            c.value ("Color", num (std::max (0, alsColourIndex (slot.colour))));
        c.value ("LaunchMode", num ((int) slot.mode));
        c.value ("LaunchQuantisation", num ((int) slot.quant));
        c.value ("Legato", boolean (slot.legato));
        if (auto* loop = c.child ("Loop"))
        {
            loop->value ("LoopStart", num (contentStart));
            loop->value ("LoopEnd", num (contentEnd));
            // round 190hr: the Start marker inside the loop (Live's StartRelative, beats from LoopStart)
            loop->value ("StartRelative", slot.loop ? num (launcher::startLead (slot, (std::int64_t) std::llround ((contentEnd - contentStart) * ppq)) / ppq) : std::string ("0"));
            loop->value ("LoopOn", boolean (slot.loop));
            loop->value ("OutMarker", num (contentEnd));
        }
        const auto& f = slot.follow;
        c.value ("FollowAction/FollowTime", num (beats (f.ticks)));
        c.value ("FollowAction/IsLinked", boolean (f.linked));
        c.value ("FollowAction/LoopIterations", num (f.iterations));
        c.value ("FollowAction/FollowActionA", num ((int) f.a));
        c.value ("FollowAction/FollowActionB", num ((int) f.b));
        c.value ("FollowAction/FollowChanceA", num (f.chanceA));
        c.value ("FollowAction/FollowChanceB", num (f.chanceB));
        c.value ("FollowAction/JumpIndexA", num (f.jumpA + 1)); // Live's jump number is 1-based [LIVE, 181c]
        c.value ("FollowAction/JumpIndexB", num (f.jumpB + 1));
        c.value ("FollowAction/FollowActionEnabled", boolean (f.enabled));
        // round 190hr: a MIDI clip's own scale (Live's Clip Scale: ScaleInformation + IsInKey per clip)
        if (c.child ("ScaleInformation") != nullptr && (slot.ownScale || ! slot.scaleOn))
            writeLiveScale (c, projectkey::clipKey (slot, song), "IsInKey");
    }

    // The slot node of `scene` in a track's main clip slot list (nullptr past the list)
    Node* sessionSlot (Node& track, int scene)
    {
        auto* slots = track.at ("DeviceChain/MainSequencer/ClipSlotList");
        return slots != nullptr && scene >= 0 && scene < (int) slots->kids.size() ? &slots->kids[(std::size_t) scene] : nullptr;
    }

    // Puts a session clip in a slot; false when the slot already holds one (two LYNX clips met in one Live slot)
    bool putSessionClip (Node& track, int scene, Node clip)
    {
        auto* slot = sessionSlot (track, scene);
        auto* value = slot != nullptr ? slot->at ("ClipSlot/Value") : nullptr;
        if (value == nullptr || ! value->kids.empty())
            return false;
        value->add (std::move (clip));
        return true;
    }

    // ---- automation
    // `eventName` "EnumEvent": whole-number values at exact times, the first event already the "before the song" one
    void addEnvelope (Node& owner, const std::string& pointee, const std::vector<std::pair<double, double>>& events, int& envelopeId,
                      const char* eventName = "FloatEvent")
    {
        auto* list = owner.at ("AutomationEnvelopes/Envelopes");
        if (list == nullptr || events.empty() || pointee.empty())
            return;
        Node env = sk["AutomationEnvelope"];
        env.set ("Id", num (envelopeId++));
        env.value ("EnvelopeTarget/PointeeId", pointee);
        if (auto* ev = env.at ("Automation/Events"))
        {
            ev->kids.clear();
            int id = 0;
            const auto enums = std::string (eventName) == "EnumEvent";
            auto add = [&] (double t, double v) {
                Node e;
                e.name = eventName;
                e.set ("Id", num (id++));
                e.set ("Time", num (t));
                e.set ("Value", enums ? num ((int) std::lround (v)) : num (v));
                ev->add (std::move (e));
            };
            // Live's own envelopes open with the "before the song" event; a point at the very start is that event [DATA]
            add (beforeSong, events.front().second);
            for (std::size_t i = events.front().first <= 0.0 ? 1 : 0; i < events.size(); ++i)
                add (events[i].first, events[i].second);
        }
        list->add (std::move (env));
    }

    // ---------------------------------------------------------------------------------------------------------------
    // (round 190hr) one rack as a Live rack preset (.adg)
    bool runRackPreset (const PatcherDoc& doc, const std::string& name)
    {
        live11 = sk.kinds.count ("Root") > 0 && sk["Root"].get ("MinorVersion").rfind ("11.", 0) == 0;
        const auto* r = rack::rackOf (doc);
        if (r == nullptr)
            return false;
        // a Drum Rack pad playing into a return chain: Live's presets route it relative to the rack [DATA: Drums Gritty.adg
        // "AudioOut/RELATIVE/DeviceIn.PARENT.R0,ChainIn"]
        drumTarget = r->drum ? "AudioOut/RELATIVE/DeviceIn.PARENT" : "";
        rackPresetMode = true;
        Node device;
        if (! rackDevice (doc, true, name, device))
            return false;
        zeroIds (device);
        Node root = sk["Root"];
        root.set ("Creator", options.creator);
        if (! live11) // (as Live 12.4 writes its presets [DATA]; checked loading in Live 12.4.16 [LIVE])
        {
            root.set ("MinorVersion", "12.0_12402");
            root.set ("SchemaChangeCount", "1");
        }
        root.kids.clear();
        root.add (rackPreset (std::move (device)));
        result.xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        write (root, result.xml, 0);
        const auto* data = reinterpret_cast<const std::uint8_t*> (result.xml.data());
        result.bytes = gzip::compressStored (data, result.xml.size());
        return true;
    }

    // ---------------------------------------------------------------------------------------------------------------
    void run()
    {
        live11 = sk.kinds.count ("Root") > 0 && sk["Root"].get ("MinorVersion").rfind ("11.", 0) == 0;
        Node root = sk["Root"];
        root.set ("Creator", options.creator);
        Node set = sk["LiveSet"];

        // which channels play notes (in any pattern placed on the Playlist, or the current pattern for a pattern-mode song)
        std::vector<const Clip*> patternClips, audioClips, automationClips;
        for (const auto& c : song.playlist)
        {
            if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
                patternClips.push_back (&c);
            else if (c.kind == ClipKind::audio && c.channel >= 0 && c.channel < (int) song.channels.size())
                audioClips.push_back (&c);
            else if (c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size())
            {
                // (round 190sa) Live's envelopes have no mute: an automation clip that doesn't play (muted, or on a muted
                // Playlist track) is left out, and said
                if (c.muted || onMutedRow (c))
                    note ("Automation clip not exported (muted, or on a muted Playlist track: it doesn't play): " + song.automations[(std::size_t) c.automation].name);
                else
                    automationClips.push_back (&c);
            }
            else if (c.kind != ClipKind::pattern && c.kind != ClipKind::audio && c.kind != ClipKind::automation)
                note ("Playlist clips of this kind are not exported (video, pattern blocks...)");
        }
        // the clip grid → Session view (round 181c): one Live scene per grid row
        std::vector<const Clip*> gridPatternClips, gridAudioClips;
        const ClipGrid* grid = song.clipGrid ? &*song.clipGrid : nullptr;
        if (grid != nullptr)
            for (const auto& c : grid->clips)
            {
                if (c.length <= 0 || c.gridSlot < 0 || c.gridSlot >= (int) grid->slots.size())
                    continue;
                if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
                    gridPatternClips.push_back (&c);
                else if (c.kind == ClipKind::audio && c.channel >= 0 && c.channel < (int) song.channels.size())
                    gridAudioClips.push_back (&c);
            }
        const auto session = ! gridPatternClips.empty() || ! gridAudioClips.empty();
        if (session)
            sceneCount = std::clamp ((int) grid->scenes.size(), 1, launcher::maxScenes);

        Clip patternModeClip;
        if (patternClips.empty() && audioClips.empty() && ! session && ! song.patterns.empty())
        {
            const auto cur = std::clamp (song.currentPattern, 0, (int) song.patterns.size() - 1);
            patternModeClip.pattern = cur;
            patternModeClip.length = std::max<std::int64_t> (song.patterns[(std::size_t) cur].setLength(), song.barTicks()); // (round 190uf: setLength)
            patternClips.push_back (&patternModeClip);
            note ("The song had no Playlist clips: the current pattern is exported at the start");
        }
        std::vector<bool> plays (song.channels.size(), false);
        for (const auto* c : gridPatternClips)
            for (const auto& n : song.patterns[(std::size_t) c->pattern].notes)
                if (n.channel >= 0 && n.channel < (int) plays.size())
                    plays[(std::size_t) n.channel] = true;
        for (const auto* c : patternClips)
            for (const auto& n : song.patterns[(std::size_t) c->pattern].notes)
                if (n.channel >= 0 && n.channel < (int) plays.size())
                    plays[(std::size_t) n.channel] = true;

        // the Live tracks
        std::vector<LiveTrack> tracks;
        std::map<int, int> perInsert; // insert → how many tracks use it
        for (std::size_t i = 0; i < song.channels.size(); ++i)
        {
            const auto& ch = song.channels[i];
            if (ch.instrument == InstrumentKind::audioClip)
                continue;
            // (a plugin or an Instrument Rack (round 183c) is a device of its own: its track goes out even with no notes)
            const auto plugin = ch.instrument == InstrumentKind::plugin || rack::isRack (ch);
            const auto native = ch.instrument == InstrumentKind::helix // (a LYNX engine with a Live twin, round 190ja)
                                || liveInstrument (ch);                     // (round 190xe: Live's own Operator / Meld back)
            if (! plays[i] && ! plugin && ! native)
                continue;
            LiveTrack t;
            t.kind = LiveTrack::Kind::midi;
            t.name = ch.name;
            t.colour = ch.colour;
            t.channel = (int) i;
            t.insert = std::clamp (ch.mixerTrack, 0, (int) song.mixer.size() - 1);
            // (a hosted plugin in a project with FL's levels plays √2 over the curve, round 190ad)
            t.gain = channelGain (ch.volume) * (plugin && song.flPluginLevels ? 1.41421356f : 1.0f) * levelAdjustGain (ch.misc.levels.volume);
            t.pan = adjustedPan (ch.pan, ch.misc.levels.pan); // (with the Misc tab's Levels adjustment, round 190dz)
            tracks.push_back (t);
            if (! plugin && ! native && ch.instrument != InstrumentKind::plugin)
                note ("Instrument not exported (LYNX built-in, notes kept): " + ch.name);
        }
        std::map<int, std::vector<const Clip*>> rows;
        for (const auto* c : audioClips)
            rows[c->track].push_back (c);
        for (const auto* c : gridAudioClips)
            rows[c->track].push_back (c);
        // (round 190xe) an audio take lane goes into its track's TakeLanes, not a track of its own
        for (auto it = rows.begin(); it != rows.end();)
        {
            const auto lane = laneOf (it->first);
            if (lane.parent >= 0 && rows.count (lane.parent) > 0)
            {
                audioLaneRows.insert (it->first);
                it = rows.erase (it);
            }
            else
                ++it;
        }
        for (const auto& [row, clips] : rows)
        {
            LiveTrack t;
            t.kind = LiveTrack::Kind::audio;
            t.row = row;
            t.name = row < (int) song.playlistTracks.size() && ! song.playlistTracks[(std::size_t) row].name.empty()
                         ? song.playlistTracks[(std::size_t) row].name
                         : song.channels[(std::size_t) clips.front()->channel].name;
            t.colour = row < (int) song.playlistTracks.size() ? song.playlistTracks[(std::size_t) row].colour : 0;
            const auto& ch = song.channels[(std::size_t) clips.front()->channel];
            t.insert = std::clamp (ch.mixerTrack, 0, (int) song.mixer.size() - 1);
            // a Playlist audio clip plays at unity at FL's default channel volume [Instruments.cpp audioClipUnity]
            t.gain = channelGain (ch.volume) / channelGain (10000.0f / 12800.0f) * levelAdjustGain (ch.misc.levels.volume);
            t.pan = adjustedPan (ch.pan, ch.misc.levels.pan); // (with the Misc tab's Levels adjustment, round 190dz)
            tracks.push_back (t);
            for (const auto* c : clips)
                if (song.channels[(std::size_t) c->channel].mixerTrack != ch.mixerTrack)
                    note ("Audio clips of one Playlist track on different mixer inserts: the first insert is used (" + t.name + ")");
        }
        for (const auto& t : tracks)
            if (t.insert > 0)
                ++perInsert[t.insert];

        // buses: an insert with no track of its own that other inserts route into (their only output, no Master)
        // becomes a group track, as Live's own groups import (AlsImport: the members' inserts feed the group's insert)
        auto busOf = [&] (int m) -> int {
            if (m <= 0 || m >= (int) song.mixer.size())
                return -1;
            const auto& mx = song.mixer[(std::size_t) m];
            if (mx.toMaster || mx.sends.empty())
                return -1;
            // (round 190kc: besides its route, sends to Live return tracks or at -inf, as an imported set's tracks have)
            for (std::size_t k = 1; k < mx.sends.size(); ++k)
                if (const auto to = mx.sends[k].target;
                    mx.sends[k].level > 0.0f && ! (to > 0 && to < (int) song.mixer.size() && song.mixer[(std::size_t) to].liveReturn))
                    return -1;
            const auto target = mx.sends.front().target;
            // (round 190sa: a track Live sends to its returns only, "No Output", has no route: its first send, to a
            // return at -inf, made that return a group of it; a2-sends: the Reverb return came back as a group of s1 / s2,
            // and s1's send automation was dropped)
            if (mx.sends.front().level <= 0.0f || (target > 0 && target < (int) song.mixer.size() && song.mixer[(std::size_t) target].liveReturn))
                return -1;
            return target > 0 && target < (int) song.mixer.size() && target != m && perInsert.count (target) == 0 ? target : -1;
        };

        // returns: the other inserts with no track of their own that inserts send to
        std::set<int> sendTargets;
        for (std::size_t m = 1; m < song.mixer.size(); ++m)
            for (const auto& s : song.mixer[m].sends)
                if (s.target != busOf ((int) m))
                    sendTargets.insert (s.target);
        for (std::size_t m = 1; m < song.mixer.size(); ++m) // (round 190kc: Live's return tracks, sent to or not)
            if (song.mixer[m].liveReturn)
                sendTargets.insert ((int) m);
        std::set<int> buses;
        for (std::size_t m = 1; m < song.mixer.size(); ++m)
            if (const auto b = busOf ((int) m); b > 0)
                buses.insert (b);
        std::vector<int> returnInsert;
        std::map<int, int> returnOf; // insert → return index
        for (const auto target : sendTargets)
            if (target > 0 && target < (int) song.mixer.size() && perInsert.count (target) == 0 && ! buses.count (target))
            {
                returnOf[target] = (int) returnInsert.size();
                returnInsert.push_back (target);
            }

        // groups: an insert shared by several tracks (the tracks keep the channel's own level), and buses; a group
        // routed into a bus nests in that bus's group. Items in order of first appearance, then listed depth-first:
        // Live lists a group's tracks right after it.
        std::vector<LiveTrack> items;
        std::vector<int> parentOf;   // per item: the insert of its group (-1: top level)
        std::map<int, int> groupItem; // group insert → item
        std::function<void (int, int)> ensureGroup = [&] (int insert, int depth) {
            if (groupItem.count (insert) || depth > 16)
                return;
            const auto parent = busOf (insert);
            if (parent > 0)
                ensureGroup (parent, depth + 1);
            const auto& m = song.mixer[(std::size_t) insert];
            LiveTrack g;
            g.kind = LiveTrack::Kind::group;
            g.name = m.name;
            g.colour = m.colour;
            g.insert = insert;
            g.bus = parent;
            g.gain = faderGain (m.volume);
            g.pan = m.pan;
            g.muted = m.muted;
            g.solo = m.solo;
            groupItem[insert] = (int) items.size();
            items.push_back (g);
            parentOf.push_back (parent > 0 && groupItem.count (parent) ? parent : -1);
        };
        for (const auto& t0 : tracks)
        {
            auto t = t0;
            const auto shared = t.insert > 0 && perInsert[t.insert] > 1;
            int parent = -1;
            if (shared)
            {
                ensureGroup (t.insert, 0);
                parent = t.insert;
                t.ownsInsert = false;
            }
            else if (t.insert > 0)
            {
                // the insert folds into the track: its fader multiplies, its pan adds, its state is the track's
                const auto& m = song.mixer[(std::size_t) t.insert];
                t.gain *= faderGain (m.volume);
                t.pan = std::clamp (t.pan + m.pan, -1.0f, 1.0f);
                t.muted = m.muted;
                t.solo = m.solo;
                t.bus = busOf (t.insert);
                if (t.bus > 0)
                {
                    ensureGroup (t.bus, 0);
                    parent = t.bus;
                }
            }
            items.push_back (t);
            parentOf.push_back (parent);
        }
        std::vector<LiveTrack> ordered;
        {
            std::vector<int> newIndex (items.size(), -1);
            std::function<void (std::size_t, int)> emit = [&] (std::size_t i, int groupIndex) {
                newIndex[i] = (int) ordered.size();
                ordered.push_back (items[i]);
                ordered.back().group = groupIndex;
                if (items[i].kind == LiveTrack::Kind::group)
                {
                    const auto self = newIndex[i];
                    for (std::size_t j = 0; j < items.size(); ++j)
                        if (parentOf[j] == items[i].insert && newIndex[j] < 0 && j != i)
                            emit (j, self);
                }
            };
            for (std::size_t i = 0; i < items.size(); ++i)
                if (parentOf[i] < 0 && newIndex[i] < 0)
                    emit (i, -1);
        }
        for (const auto r : returnInsert)
        {
            const auto& m = song.mixer[(std::size_t) r];
            LiveTrack t;
            t.kind = LiveTrack::Kind::ret;
            t.name = m.name;
            t.colour = m.colour;
            t.insert = r;
            t.gain = faderGain (m.volume);
            t.pan = m.pan;
            t.muted = m.muted;
            t.solo = m.solo;
            ordered.push_back (t);
        }
        for (std::size_t m = 1; m < song.mixer.size(); ++m)
            if (perInsert.count ((int) m) == 0 && ! returnOf.count ((int) m) && ! buses.count ((int) m) && ! song.mixer[m].effects.empty())
                note ("Mixer insert with effects but no channel not exported: " + song.mixer[m].name);

        // round 190op (P4): Live has no deactivated tracks (its Track Activator is a mute): a deactivated unit is written with
        // its Activator off, so the set sounds as LYNX plays it, its devices and their states kept
        for (auto& t : ordered)
            if ((t.insert > 0 && t.insert < (int) song.mixer.size() && song.mixer[(std::size_t) t.insert].deactivated)
                || (t.channel >= 0 && t.channel < (int) song.channels.size() && song.channels[(std::size_t) t.channel].deactivated))
            {
                t.muted = true;
                note ("Deactivated tracks written with their Track Activator off (Live has no deactivated tracks; the devices are kept)");
            }

        // nodes
        const auto returns = (int) returnInsert.size();
        exportReturns = returnInsert;
        std::vector<int> trackIds (ordered.size());
        for (std::size_t i = 0; i < ordered.size(); ++i)
            trackIds[i] = 8 + (int) i;
        trackIdOfInsert.clear();
        for (std::size_t i = 0; i < ordered.size(); ++i)
            if (ordered[i].insert > 0 && ordered[i].ownsInsert)
                trackIdOfInsert.emplace (ordered[i].insert, trackIds[i]);
        std::vector<Node> nodes;
        int clipId = 0;
        for (std::size_t i = 0; i < ordered.size(); ++i)
        {
            const auto& t = ordered[i];
            Node n = trackNode (t, trackIds[i], returns, trackIds);
            // sends of the insert this track carries (a member of a group: the group carries them)
            if (t.insert > 0 && t.ownsInsert)
                for (const auto& s : song.mixer[(std::size_t) t.insert].sends)
                {
                    if (s.target == t.bus)
                        continue; // the route into its group
                    if (const auto it = returnOf.find (s.target); it != returnOf.end())
                        setSend (n, it->second, s.level);
                    else
                        note ("Mixer routing between inserts not exported (only sends to return-style inserts): " + song.mixer[(std::size_t) t.insert].name);
                }

            if (t.kind == LiveTrack::Kind::midi)
            {
                const auto& ch = song.channels[(std::size_t) t.channel];
                if (ch.instrument == InstrumentKind::plugin)
                {
                    Node d;
                    if (pluginDevice (ch.plugin, true, true, d))
                        addDevice (n, std::move (d));
                    else
                        note ("Plugin not exported (not VST2 or VST3, or not found): " + ch.name);
                }
                else if (ch.instrument == InstrumentKind::helix) // (round 190ja: Helix → Wavetable)
                {
                    Node d;
                    if (helixDevice (ch, d))
                    {
                        addDevice (n, std::move (d));
                        // (round 190mi) Helix+'s values are LYNX's own: Live's Wavetable has no place for them
                        const auto st = helixState (ch);
                        bool plus = st[(std::size_t) wt::extBase] >= 0.5;
                        bool used = false;
                        for (int i = wt::extBase + 1; plus && i < wt::stateSize && ! used; ++i)
                            used = (float) st[(std::size_t) i] != (float) wt::defaults()[(std::size_t) i] // (the channel keeps floats)
                                   && i != wt::ext3Base + wt::ext3::sampleClean; // (190mt: new channels read their sample band-limited: no feature)
                        if (used)
                            note ("Helix+ settings (second warps, noise, unison stack, extra filters, macros, drawn LFOs, effects) are LYNX-only "
                                  "and not in the Live set: "
                                  + ch.name);
                    }
                    else
                        note ("Helix not exported (this Live version's set has no Wavetable skeleton): " + ch.name);
                }
                else if (liveInstrument (ch)) // (round 190xe: the Operator / Meld it was imported from)
                {
                    xml::Document doc;
                    if (doc.parse (ch.liveOrigin.xml()) && doc.root())
                    {
                        auto device = fromElement (doc.root());
                        if (liveOriginFingerprint (ch) != ch.liveOrigin.fingerprint && ! liveInstrumentEdits (doc.root(), ch, device))
                            note ("Changes made in LYNX to an instrument imported from Live are not exported (Live's device goes back as imported): " + ch.name);
                        addDevice (n, std::move (device));
                        ++result.liveDevicesWritten;
                    }
                }
                else if (rack::isRack (ch)) // (round 183c: an Instrument Rack)
                {
                    Node d;
                    // (round 190ec) a Drum Rack's chains route into its return chains by this track's and device's Ids [DATA]
                    const auto* devs = n.at ("DeviceChain/DeviceChain/Devices");
                    drumTarget = "AudioOut/Track." + std::to_string (trackIds[i]) + "/DeviceIn." + std::to_string (devs != nullptr ? devs->kids.size() : 0);
                    if (rackDevice (ch.patcher, true, {}, d))
                        addDevice (n, std::move (d));
                }
                std::map<int, std::vector<Node>> midiLanes; // (round 190xe) lane row → its clips of this channel
                if (auto* events = n.at ("DeviceChain/MainSequencer/ClipTimeable/ArrangerAutomation/Events"))
                    for (const auto* c : patternClips)
                    {
                        const auto& p = song.patterns[(std::size_t) c->pattern];
                        const auto has = std::any_of (p.notes.begin(), p.notes.end(), [&] (const Note& x) {
                            return x.channel == t.channel && x.start >= c->offset && x.start < c->offset + c->length;
                        });
                        if (has && laneOf (c->track).parent >= 0)
                        {
                            midiLanes[c->track].push_back (midiClip (p, t.channel, c->start, c->length, c->offset, c->muted, clipId++, true));
                            setClipGroove (midiLanes[c->track].back(), c->groove);
                            continue;
                        }
                        if (has)
                        {
                            events->add (midiClip (p, t.channel, c->start, c->length, c->offset, c->muted || onMutedRow (*c), clipId++, true));
                            setClipGroove (events->kids.back(), c->groove); // (round 190fm)
                        }
                    }
                for (const auto* c : gridPatternClips)
                {
                    const auto& p = song.patterns[(std::size_t) c->pattern];
                    const auto has = std::any_of (p.notes.begin(), p.notes.end(), [&] (const Note& x) {
                        return x.channel == t.channel && x.start >= c->offset && x.start < c->offset + c->length;
                    });
                    if (! has)
                        continue;
                    const auto& slot = grid->slots[(std::size_t) c->gridSlot];
                    Node clip = midiClip (p, t.channel, 0, c->length, c->offset, c->muted, clipId++);
                    sessionSettings (clip, slot, 0.0, beats (c->length));
                    setClipGroove (clip, slot.groove); // (round 190fm)
                    gridEventEnvelopes (clip, p, c->offset, c->length, t, returnOf); // (round 190ug)
                    if (! putSessionClip (n, slot.scene, std::move (clip)))
                        note ("Grid clips of one channel in the same scene: only the first is exported (" + ch.name + ")");
                }
                std::set<int> parents;
                for (const auto& [row, clips] : midiLanes)
                    parents.insert (laneOf (row).parent);
                if (parents.size() > 1)
                    note ("Take lanes of one channel under several Playlist tracks: all are written as lanes of its Live track (" + t.name + ")");
                for (const auto parent : parents)
                    addTakeLanes (n, parent, [&midiLanes] (int row) {
                        auto it = midiLanes.find (row);
                        return it != midiLanes.end() ? std::move (it->second) : std::vector<Node> {};
                    });
            }
            else if (t.kind == LiveTrack::Kind::audio)
            {
                if (auto* events = n.at ("DeviceChain/MainSequencer/Sample/ArrangerAutomation/Events"))
                    for (const auto* c : audioClips)
                        if (c->track == t.row)
                            events->add (audioClip (*c, clipId++, c->muted || onMutedRow (*c)));
                // (round 190xe) its take lanes
                if (std::any_of (audioLaneRows.begin(), audioLaneRows.end(), [&] (int r) { return laneOf (r).parent == t.row; }))
                    addTakeLanes (n, t.row, [&] (int row) {
                        std::vector<Node> clips;
                        if (audioLaneRows.count (row) > 0)
                            for (const auto* c : audioClips)
                                if (c->track == row)
                                    clips.push_back (audioClip (*c, clipId++, c->muted));
                        return clips;
                    });
                for (const auto* c : gridAudioClips)
                    if (c->track == t.row)
                    {
                        const auto& slot = grid->slots[(std::size_t) c->gridSlot];
                        Node clip = audioClip (*c, clipId++, c->muted); // (a grid clip: its track is the grid's)
                        const auto from = beats (c->offset) + (double) c->offsetFraction / ppq;
                        sessionSettings (clip, slot, from, from + beats (c->length));
                        putSessionClip (n, slot.scene, std::move (clip));
                    }
            }
            // round 190sa: the track's arrangement clips in Live's order (see tidyArrangement)
            for (const char* path : { "DeviceChain/MainSequencer/ClipTimeable/ArrangerAutomation/Events", "DeviceChain/MainSequencer/Sample/ArrangerAutomation/Events" })
                if (auto* events = n.at (path))
                    tidyArrangement (*events, t.name);
            // an empty slot without its stop button: the Playlist track's (an instrument track's channel, or the row
            // of the channel's first grid clip)
            if (session && (t.kind == LiveTrack::Kind::midi || t.kind == LiveTrack::Kind::audio))
            {
                auto row = t.kind == LiveTrack::Kind::audio ? t.row : -1;
                for (std::size_t r = 0; row < 0 && r < song.playlistTracks.size(); ++r)
                    if (song.playlistTracks[r].mode == PlaylistTrackMode::instrument && song.playlistTracks[r].channel == t.channel)
                        row = (int) r;
                for (const auto* c : gridPatternClips)
                {
                    if (row >= 0)
                        break;
                    for (const auto& x : song.patterns[(std::size_t) c->pattern].notes)
                        if (x.channel == t.channel)
                        {
                            row = c->track;
                            break;
                        }
                }
                for (int sc = 0; row >= 0 && sc < sceneCount; ++sc)
                    if (auto* slot = sessionSlot (n, sc); slot != nullptr && ! launcher::hasStopButton (*grid, row, sc))
                        if (const auto* v = slot->at ("ClipSlot/Value"); v != nullptr && v->kids.empty())
                            slot->value ("HasStop", "false");
            }
            if (t.ownsInsert)
                insertEffects (n, t.insert);
            nodes.push_back (std::move (n));
        }

        // main track: tempo, time signature, master fader and effects
        auto* main = set.child (mainName());
        if (main != nullptr)
        {
            // round 190xe [LIVE 12.4.16]: an empty EffectiveName showed as "-3 Main"; Live saves "Main" ("Master" in Live 11)
            if (main->at ("Name/EffectiveName") != nullptr)
                main->value ("Name/EffectiveName", live11 ? "Master" : "Main");
            main->value ("DeviceChain/Mixer/Tempo/Manual", num (song.bpm));
            // round 190kc: Live's crossfader position and curve
            main->value ("DeviceChain/Mixer/CrossFade/Manual", num ((double) std::clamp (song.crossfader, -1.0f, 1.0f)));
            set.value ("CrossfadeCurve", num (std::clamp (song.crossfadeCurve, 0, 6)));
            // the signature at the song start: a signature marker there, else the project's n/4 (round 190cg)
            int startNum = song.beatsPerBar, startDen = meterUnit (song.beatUnit); // (round 190fg: the song meter's own denominator)
            for (const auto& m : song.markers())
                if (m.isSignature() && m.tick <= 0)
                {
                    startNum = m.numerator;
                    startDen = m.denominator;
                }
            main->value ("DeviceChain/Mixer/TimeSignature/Manual", num (alsTimeSignatureCode (startNum, startDen)));
            if (song.tempoViewHigh > song.tempoViewLow) // the tempo envelope's shown range [DATA]
            {
                main->value ("DeviceChain/Mixer/TempoAutomationViewBottom", num (song.tempoViewLow));
                main->value ("DeviceChain/Mixer/TempoAutomationViewTop", num (song.tempoViewHigh));
            }
            if (! song.mixer.empty())
            {
                main->value ("DeviceChain/Mixer/Volume/Manual", num (std::clamp ((double) faderGain (song.mixer[0].volume), minGain, maxGain)));
                main->value ("DeviceChain/Mixer/Pan/Manual", num ((double) song.mixer[0].pan));
                if (auto* devices = main->at ("DeviceChain/DeviceChain/Devices"))
                    devices->kids.clear();
                insertEffects (*main, 0);
            }
            if (auto* envs = main->at ("AutomationEnvelopes/Envelopes"))
                envs->kids.clear();
        }
        if (auto* list = set.child ("Tracks"))
        {
            list->kids.clear();
            for (auto& n : nodes)
                list->add (std::move (n));
        }
        groovePool (set, main); // (round 190fm)
        if (auto* pre = set.child ("SendsPre"))
        {
            pre->kids.clear();
            for (int r = 0; r < returns; ++r)
            {
                Node b;
                b.name = "SendPreBool";
                b.set ("Id", num (r));
                // LYNX's pre-fader sends (round 190aq): Live's switch is per return, so a return is "Pre" when every
                // send into it is pre-fader (a mix of both stays "Post", noted below)
                const auto target = returnInsert[(std::size_t) r];
                int preSends = 0, postSends = 0;
                for (std::size_t m = 1; m < song.mixer.size(); ++m)
                    for (const auto& s : song.mixer[m].sends)
                        if (s.target == target && returnOf.count (s.target) != 0 && s.target != busOf ((int) m))
                            (s.pre ? preSends : postSends)++;
                if (song.mixer[(std::size_t) target].liveReturn) // (round 190kc: a return's own Pre / Post toggle)
                    preSends = song.mixer[(std::size_t) target].returnPre ? 1 : 0, postSends = preSends == 0 ? 1 : 0;
                if (preSends > 0 && postSends > 0)
                    note ("Pre-fader sends: Live switches Pre / Post per return track, so the sends to " + song.mixer[(std::size_t) target].name
                          + " are all exported post-fader");
                b.set ("Value", preSends > 0 && postSends == 0 ? "true" : "false");
                pre->add (std::move (b));
            }
        }
        if (auto* scenes = set.child ("Scenes"))
        {
            scenes->kids.clear();
            for (int i = 0; i < sceneCount; ++i)
            {
                Node s = sk["Scene"];
                s.set ("Id", num (i));
                if (session && i < (int) grid->scenes.size())
                {
                    const auto& g = grid->scenes[(std::size_t) i];
                    s.value ("Name", g.name);
                    s.value ("Color", g.colour != 0 ? num (std::max (0, alsColourIndex (g.colour))) : std::string ("-1"));
                    if (g.tempo > 0.0)
                    {
                        s.value ("Tempo", num (g.tempo));
                        s.value ("IsTempoEnabled", "true");
                    }
                    if (g.beatsPerBar > 0)
                    {
                        s.value ("TimeSignatureId", num (alsTimeSignatureCode (g.beatsPerBar, g.beatUnit)));
                        s.value ("IsTimeSignatureEnabled", "true");
                    }
                    if (s.child ("FollowAction") != nullptr) // round 190lr (DL-14): the scene's follow action, as a clip's
                    {
                        const auto& f = g.follow;
                        s.value ("FollowAction/FollowTime", num (beats (f.ticks)));
                        s.value ("FollowAction/IsLinked", boolean (f.linked));
                        s.value ("FollowAction/LoopIterations", num (f.iterations));
                        s.value ("FollowAction/FollowActionA", num ((int) f.a));
                        s.value ("FollowAction/FollowActionB", num ((int) f.b));
                        s.value ("FollowAction/FollowChanceA", num (f.chanceA));
                        s.value ("FollowAction/FollowChanceB", num (f.chanceB));
                        s.value ("FollowAction/JumpIndexA", num (f.jumpA + 1));
                        s.value ("FollowAction/JumpIndexB", num (f.jumpB + 1));
                        s.value ("FollowAction/FollowActionEnabled", boolean (f.enabled));
                    }
                }
                scenes->add (std::move (s));
            }
        }
        // the set-wide quantisation has no Global entry: Live's number is the clip number − 1 [LIVE: 9 = 1/8]
        if (session && grid->globalQuant != LaunchQuant::global)
            set.value ("GlobalQuantisation", num ((int) grid->globalQuant - 1));
        // round 190kc: the Session mixer's sections (LiveSet/ViewStates)
        if (session)
        {
            const auto& v = grid->mixerView;
            for (const auto& [name, on] : { std::pair<const char*, bool> { "MixerInSession", v.shown }, { "SessionIO", v.io }, { "SessionSends", v.sends },
                                            { "SessionReturns", v.returns }, { "SessionVolume", v.volume }, { "SessionTrackOptions", v.trackOptions },
                                            { "SessionCrossFade", v.crossfader } })
                set.value (std::string ("ViewStates/") + name, on ? "1" : "0");
        }
        if (auto* locs = set.at ("Locators/Locators"))
        {
            locs->kids.clear();
            int id = 0;
            // (round 190ol: Live has no Sections lane: a locator at each section's start, named after it)
            for (const auto& m : sections::markersWithSections (song.markers(), song.sections()))
            {
                if (m.action != Marker::none || m.numerator > 0)
                    continue;
                Node l = sk["Locator"];
                l.set ("Id", num (id++));
                l.value ("Time", num (beats (m.tick)));
                l.value ("Name", m.name);
                locs->add (std::move (l));
            }
        }
        writeLiveScale (set, song, "InKey");
        if (auto* tr = set.child ("Transport"))
        {
            // (round 190cg: the range goes over with the Loop switch off too, as Live keeps its brace)
            const auto loop = song.loopEnd > song.loopStart;
            tr->value ("LoopOn", boolean (song.loopPlays()));
            if (loop)
            {
                tr->value ("LoopStart", num (beats (song.loopStart)));
                tr->value ("LoopLength", num (beats (song.loopEnd - song.loopStart)));
            }
        }

        // ids: every pointee unique, then the envelopes, then NextPointeeId above them all [§9 rules 2–4]
        int next = 1000;
        std::function<void (Node&)> renumber = [&] (Node& e) {
            const auto target = e.name == "Pointee" || (e.name.size() > 6 && e.name.compare (e.name.size() - 6, 6, "Target") == 0)
                                || e.name.rfind ("ControllerTargets.", 0) == 0;
            if (target && e.has ("Id"))
                e.set ("Id", num (next++));
            for (auto& k : e.kids)
                renumber (k);
        };
        renumber (set);
        if (auto* tracks = set.child ("Tracks")) // (round 190gi)
            for (auto& t : tracks->kids)
                clipEnvelopeTargets (t);

        // automation: mixer volume / pan of a track's insert, the Master, tempo
        int envelopeId = 0;
        std::map<std::string, std::pair<Node*, std::vector<std::pair<double, double>>>> envelopes; // pointee → owner, events
        auto* trackList = set.child ("Tracks");
        auto ownerOf = [&] (int insert) -> Node* {
            if (insert == 0)
                return main;
            for (std::size_t i = 0; i < ordered.size(); ++i)
                if (ordered[i].insert == insert && ordered[i].ownsInsert)
                    return &trackList->kids[i];
            return nullptr;
        };
        for (const auto* c : automationClips)
        {
            const auto& a = song.automations[(std::size_t) c->automation];
            Node* owner = nullptr;
            std::string path;
            int sendIndex = -1;
            bool gain = false;
            std::function<double (float)> map;
            const Node* direct = nullptr; // (round 190xe) a written-back Live device's parameter
            switch (a.target.kind)
            {
                // round 190xe: a parameter of an effect written back as its Live device (EffectSlot::liveOrigin): the
                // device's own parameter, LYNX's values mapped back through the translator's law
                case AutomationTargetKind::effectParam:
                    // round 190yw (audit G-alsExport b27041): a macro of a LYNX rack written back as Live's rack: the
                    // macro's own envelope (0..1 → 0…127, the import's law turned round)
                    if (const auto at = rackDeviceAt.find ({ a.target.index, a.target.slot });
                        at != rackDeviceAt.end() && a.target.param >= 0 && a.target.param < rackMacroCount)
                    {
                        if (auto* o = ownerOf (a.target.index))
                            if (auto* devices = o->at ("DeviceChain/DeviceChain/Devices"); devices != nullptr && at->second < (int) devices->kids.size())
                                if ((direct = devices->kids[(std::size_t) at->second].at ("MacroControls." + std::to_string (a.target.param) + "/AutomationTarget")) != nullptr)
                                {
                                    owner = o;
                                    map = [] (float v) { return std::clamp ((double) v, 0.0, 1.0) * 127.0; };
                                }
                        break;
                    }
                    if (const auto at = liveDeviceAt.find ({ a.target.index, a.target.slot }); at != liveDeviceAt.end())
                        if (auto* o = ownerOf (a.target.index))
                            if (auto* devices = o->at ("DeviceChain/DeviceChain/Devices"); devices != nullptr && at->second < (int) devices->kids.size())
                            {
                                const auto& fx = song.mixer[(std::size_t) a.target.index].effects[(std::size_t) a.target.slot];
                                auto parsed = std::make_shared<xml::Document>();
                                if (! parsed->parse (fx.liveOrigin.xml()))
                                    break;
                                alsdev::Context context;
                                context.bpm = song.bpm;
                                if (fx.kind == EffectKind::utility)
                                    context.utilityWide = fx.params[6]; // (round 192f)
                                const auto tr = alsdev::effectFromLiveDevice (parsed->root(), context);
                                if (! tr)
                                    break;
                                const auto link = std::find_if (tr->links.begin(), tr->links.end(), [&] (const alsdev::ParamLink& l) { return l.param == a.target.param && (bool) l.value; });
                                if (link == tr->links.end())
                                    break;
                                direct = devices->kids[(std::size_t) at->second].at (link->live + "/AutomationTarget");
                                if (direct == nullptr)
                                    break;
                                owner = o;
                                std::map<float, double> cache;
                                map = [parsed, l = *link, cache] (float v) mutable {
                                    if (const auto c = cache.find (v); c != cache.end())
                                        return c->second;
                                    double x = 0.0;
                                    liveValueFor (l, parsed->root(), (double) v, x);
                                    cache[v] = x;
                                    return x;
                                };
                            }
                    break;
                // round 191h-A (G-alsExport b27041): a parameter of an instrument written back as its Live device (an
                // Operator's on Tetra, a Meld's on Braid: liveInstrument) — the device parameter's own envelope, the value
                // in Live's units (both engines keep them: low + v · span, the import's law turned round). The convention
                // (PointeeId = the parameter's AutomationTarget Id) is the one Live's own saves use for instrument
                // parameters (Patience's Meld, Drift and Simpler envelopes [DATA])
                case AutomationTargetKind::channelParam:
                    if (a.target.index >= 0 && a.target.index < (int) song.channels.size() && liveInstrument (song.channels[(std::size_t) a.target.index]))
                    {
                        const auto& ch = song.channels[(std::size_t) a.target.index];
                        Node* trackNode = nullptr;
                        for (std::size_t i = 0; i < ordered.size() && trackNode == nullptr; ++i)
                            if (ordered[i].kind == LiveTrack::Kind::midi && ordered[i].channel == a.target.index && i < trackList->kids.size())
                                trackNode = &trackList->kids[i];
                        auto* devices = trackNode != nullptr ? trackNode->at ("DeviceChain/DeviceChain/Devices") : nullptr;
                        const auto tag = ch.instrument == InstrumentKind::tetra ? "Operator" : "InstrumentMeld";
                        Node* deviceNode = nullptr;
                        for (std::size_t k = 0; devices != nullptr && k < devices->kids.size() && deviceNode == nullptr; ++k)
                            if (devices->kids[k].name == tag)
                                deviceNode = &devices->kids[k];
                        if (deviceNode == nullptr)
                            break;
                        std::string element;
                        if (ch.instrument == InstrumentKind::braid)
                            element = a.target.param >= 0 && a.target.param < braid::paramCount ? braid::liveName (a.target.param) : std::string();
                        else if (xml::Document origin; origin.parse (ch.liveOrigin.xml()) && origin.root())
                            for (const auto& link : alsdev::instrumentValueLinks (origin.root()))
                                if (link.index == a.target.param)
                                    element = link.path;
                        const auto& table = ch.instrument == InstrumentKind::tetra ? tetraEngineParams() : braidEngineParams();
                        const auto* ep = findEngineParam (table, a.target.param);
                        if (element.empty() || ep == nullptr || (direct = deviceNode->at (element + "/AutomationTarget")) == nullptr)
                            break;
                        owner = trackNode;
                        map = [lo = (double) ep->low, span = (double) (ep->high - ep->low)] (float v) { return lo + std::clamp ((double) v, 0.0, 1.0) * span; };
                    }
                    break;
                case AutomationTargetKind::tempo:
                    owner = main;
                    path = "DeviceChain/Mixer/Tempo/AutomationTarget";
                    map = [] (float v) { return tempoFromValue (v); };
                    break;
                case AutomationTargetKind::mixerVolume:
                    owner = ownerOf (a.target.index);
                    path = "DeviceChain/Mixer/Volume/AutomationTarget";
                    map = [] (float v) { return std::clamp ((double) faderGain (v), minGain, maxGain); };
                    gain = true;
                    break;
                case AutomationTargetKind::mixerPan:
                    owner = ownerOf (a.target.index);
                    path = "DeviceChain/Mixer/Pan/AutomationTarget";
                    map = [] (float v) { return (double) v * 2.0 - 1.0; };
                    break;
                // round als190ka: a send to an insert that became a return track: that return's send knob (Live's
                // send tops out at 0 dB [DATA: MidiControllerRange Max 1])
                case AutomationTargetKind::mixerSend:
                    if (const auto r = returnOf.find (a.target.slot); r != returnOf.end() && a.target.index != a.target.slot)
                    {
                        owner = ownerOf (a.target.index);
                        sendIndex = r->second;
                        map = [] (float v) { return std::clamp ((double) faderGain (v), minGain, 1.0); };
                        gain = true;
                    }
                    break;
                case AutomationTargetKind::crossfader: // (round 190kc: Main's CrossFade, -1..1)
                    owner = main;
                    path = "DeviceChain/Mixer/CrossFade/AutomationTarget";
                    map = [] (float v) { return (double) v * 2.0 - 1.0; };
                    break;
                default: break;
            }
            if (owner == nullptr)
            {
                note ("Automation not exported: " + a.name);
                continue;
            }
            const Node* t = direct;
            if (direct != nullptr)
                ;
            else if (sendIndex >= 0)
            {
                if (auto* sends = owner->at ("DeviceChain/Mixer/Sends"); sends != nullptr && sendIndex < (int) sends->kids.size())
                    t = sends->kids[(std::size_t) sendIndex].at ("Send/AutomationTarget");
            }
            else
                t = owner->at (path);
            if (t == nullptr)
                continue;
            auto& slot = envelopes[t->get ("Id")];
            slot.first = owner;
            // round als190ka: LYNX's curve (bends, FL's curve modes, its straight fader travel) as Live's straight
            // pieces: each segment is cut until what Live plays between two events (straight along its fader for the
            // gains, core/LiveFader.h) stays within 0.1 dB (gains) or 0.3 % of the range of LYNX's curve
            const auto& pts = a.points;
            const auto valueAt = [&pts] (double tick) { return (double) automationCurveAt (pts, tick); };
            double lo = 1.0e300, hi = -1.0e300;
            for (const auto& p : pts)
                lo = std::min (lo, map (p.value)), hi = std::max (hi, map (p.value));
            const auto span = std::max (1.0e-9, hi - lo);
            const auto off = [gain, span] (double truth, double straight) {
                if (gain)
                {
                    const auto db = [] (double g) { return g > 1.0e-3 ? 20.0 * std::log10 (g) : -60.0; };
                    return std::abs (db (truth) - db (straight)) / 0.1;
                }
                return std::abs (truth - straight) / (0.003 * span);
            };
            const auto send = sendIndex >= 0;
            // what Live plays between two of its events: straight along its fader's travel for the gains
            // (core/LiveFader.h), straight in the value otherwise
            const auto liveBetween = [gain, send] (double l0, double l1, double q) {
                if (! gain)
                    return l0 + (l1 - l0) * q;
                const auto p0 = livefader::positionOfGain (l0, send), p1 = livefader::positionOfGain (l1, send);
                return livefader::gainAt (p0 + (p1 - p0) * q, send);
            };
            std::function<void (double, double, int)> piece = [&] (double t0, double t1, int depth) {
                const auto l0 = map ((float) valueAt (t0)), l1 = map ((float) valueAt (t1));
                double worst = 0.0;
                for (const auto q : { 0.25, 0.5, 0.75 })
                    worst = std::max (worst, off (map ((float) valueAt (t0 + (t1 - t0) * q)), liveBetween (l0, l1, q)));
                if (depth < 7 && worst > 1.0)
                {
                    piece (t0, 0.5 * (t0 + t1), depth + 1);
                    piece (0.5 * (t0 + t1), t1, depth + 1);
                    return;
                }
                slot.second.push_back ({ beats (c->start) + t1 / (double) ppq, l1 });
            };
            for (std::size_t k = 0; k < pts.size(); ++k)
            {
                // the point itself (a jump: two points at one tick keep their order)
                slot.second.push_back ({ beats (c->start + pts[k].tick), map (pts[k].value) });
                if (k + 1 < pts.size() && pts[k + 1].tick > pts[k].tick)
                {
                    const auto t0 = (double) pts[k].tick, t1 = (double) pts[k + 1].tick;
                    // the inner pieces only: the next point is written as itself
                    const auto before = slot.second.size();
                    piece (t0, t1, 0);
                    if (slot.second.size() > before)
                        slot.second.pop_back();
                }
            }
        }
        for (auto& [pointee, entry] : envelopes)
        {
            std::stable_sort (entry.second.begin(), entry.second.end(), [] (const auto& x, const auto& y) { return x.first < y.first; });
            addEnvelope (*entry.first, pointee, entry.second, envelopeId);
        }
        // time signature changes along the Arrangement (round 190cg): the main track's envelope of signature codes, the
        // first event "before the song" [DATA: the stored sets' own envelope], one event per signature marker after it
        if (main != nullptr)
            if (const auto* target = main->at ("DeviceChain/Mixer/TimeSignature/AutomationTarget"); target != nullptr && target->has ("Id"))
            {
                int num = song.beatsPerBar, den = meterUnit (song.beatUnit);
                std::vector<std::pair<double, double>> changes;
                for (const auto& m : song.markers())
                {
                    if (! m.isSignature())
                        continue;
                    if (m.tick <= 0)
                    {
                        num = m.numerator;
                        den = m.denominator;
                    }
                    else
                        changes.push_back ({ beats (m.tick), (double) alsTimeSignatureCode (m.numerator, m.denominator) });
                }
                if (! changes.empty())
                {
                    changes.insert (changes.begin(), { beforeSong, (double) alsTimeSignatureCode (num, den) });
                    addEnvelope (*main, target->get ("Id"), changes, envelopeId, "EnumEvent");
                }
            }

        int maxId = next;
        std::function<void (const Node&)> scan = [&] (const Node& e) {
            if (e.has ("Id"))
            {
                const auto v = e.get ("Id");
                int x = 0;
                if (std::from_chars (v.data(), v.data() + v.size(), x).ec == std::errc())
                    maxId = std::max (maxId, x);
            }
            for (const auto& k : e.kids)
                scan (k);
        };
        scan (set);
        set.value ("NextPointeeId", num (maxId + 10));

        // round 190xe [LIVE 12.4.16]: a Live device written back as it came (liveOriginDevice) may be a class the 12.0
        // skeleton's schema does not know: Live refused the set ("Unknown class 'AutoFilter2' encountered"). Such a set
        // says 12.4's schema, as 190ug's probe sets did (12.0_12402, SchemaChangeCount 1: Live 12.4.16 opened them)
        if (result.liveDevicesWritten > 0 && ! live11)
        {
            root.set ("MinorVersion", "12.0_12402");
            root.set ("SchemaChangeCount", "1");
        }
        root.kids.clear();
        root.add (std::move (set));
        result.xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        write (root, result.xml, 0);
        const auto* data = reinterpret_cast<const std::uint8_t*> (result.xml.data());
        result.bytes = gzip::compressStored (data, result.xml.size());
    }
};
} // namespace

AlsExportResult exportAls (const Song& input, const AlsExportOptions& options)
{
    AlsExportResult result;
    const auto& sk = skeletons (options.version);
    if (sk.kinds.empty())
    {
        result.notes.push_back ("internal error: the set skeletons could not be read");
        return result;
    }
    // track versions (round 190pe, a LYNX extra): Live has none; each track goes over as the version it plays
    std::optional<Song> stripped;
    if (trackversions::any (input))
    {
        stripped = input;
        const auto n = trackversions::keepActiveOnly (*stripped);
        result.notes.push_back ("Track versions: " + std::to_string (n) + " version(s) that are not active left out (each track is written as the version it plays)");
    }
    // round 190to (item 96): FL's per-insert effects switch. Live has no switch for a track's whole device chain (only each
    // device's own On), so an insert whose effects are switched off is written with every device off: the set sounds as
    // LYNX plays it, the devices' own switches are not kept
    if (mixerops::anyEffectsSwitchedOff (stripped ? *stripped : input))
    {
        if (! stripped)
            stripped = input;
        const auto off = mixerops::foldEffectsSwitch (*stripped);
        result.notes.push_back ("Effects switched off on " + std::to_string (off.size()) + " insert(s): written with every device off (Live has no switch for a track's whole device chain)");
    }
    // round 190y6 (issue #451): the Channel rack's loops (FL's loop points, and the rows with a step length of their own
    // that count them in their steps) play their repeats; Live's MIDI clips have one loop for all their notes, so the
    // repeats are written out as notes, as LYNX plays them (channelloops::expandSong, the engine's own expansion)
    if (const auto looping = std::count_if (input.patterns.begin(), input.patterns.end(), [] (const Pattern& p) { return p.loopOn; }); looping > 0)
    {
        if (! stripped)
            stripped = input;
        channelloops::expandSong (*stripped);
        result.notes.push_back ("Channel rack loops: " + std::to_string (looping) + " pattern(s) with looping channels written out as notes (a Live clip has one loop for all its notes)");
    }
    const auto& song = stripped ? *stripped : input;
    Exporter e { song, options, sk, result, false, {} };
    e.run();
    return result;
}
AlsExportResult exportLiveRackPreset (const PatcherDoc& rack, const std::string& name, const AlsExportOptions& options)
{
    AlsExportResult result;
    const auto& sk = skeletons (options.version);
    if (sk.kinds.empty())
    {
        result.notes.push_back ("internal error: the set skeletons could not be read");
        return result;
    }
    static const Song empty;
    Exporter e { empty, options, sk, result, false, {} };
    if (! e.runRackPreset (rack, name))
    {
        result.bytes.clear();
        if (result.notes.empty())
            result.notes.push_back ("not a rack");
    }
    return result;
}

std::string alsElementXml (const xml::Element& element)
{
    std::string out;
    if (element)
        write (fromElement (element), out, 0);
    return out;
}

std::uint64_t liveOriginFingerprint (const EffectSlot& slot)
{
    // FNV-1a over what the translator set: the kind, the parameters, the slot mix, a rack's devices (their kinds and
    // parameters, recursively); not the on switch, the name or the place (the export writes those anyway)
    std::uint64_t h = 1469598103934665603ull;
    const auto mixIn = [&h] (const void* data, std::size_t size) {
        const auto* b = static_cast<const std::uint8_t*> (data);
        for (std::size_t i = 0; i < size; ++i)
            h = (h ^ b[i]) * 1099511628211ull;
    };
    std::function<void (const EffectSlot&)> add = [&] (const EffectSlot& s) {
        const auto kind = (int) s.kind;
        mixIn (&kind, sizeof (kind));
        mixIn (s.params.data(), sizeof (float) * s.params.size());
        mixIn (&s.mix, sizeof (s.mix));
        for (const auto& n : s.patcher.nodes)
            if (! n.generator)
                add (n.effect);
    };
    add (slot);
    return h;
}

std::uint64_t liveOriginFingerprint (const ChannelDef& channel)
{
    // (round 190xe) FNV-1a over what the instrument translators set: the engine, its state, the wheel's range
    std::uint64_t h = 1469598103934665603ull;
    const auto mixIn = [&h] (const void* data, std::size_t size) {
        const auto* b = static_cast<const std::uint8_t*> (data);
        for (std::size_t i = 0; i < size; ++i)
            h = (h ^ b[i]) * 1099511628211ull;
    };
    const auto kind = (int) channel.instrument;
    mixIn (&kind, sizeof (kind));
    mixIn (channel.modelParams.data(), sizeof (float) * channel.modelParams.size());
    mixIn (channel.pluginState.data(), channel.pluginState.size());
    mixIn (&channel.misc.pitchRange, sizeof (channel.misc.pitchRange));
    return h;
}

bool alsSampleNeedsWav (const std::string& extension, const std::uint8_t* head, std::size_t size)
{
    std::string ext;
    for (const auto c : extension)
        if (c != '.')
            ext += (char) std::tolower ((unsigned char) c);
    const auto starts = [&] (const char* magic, std::size_t at) {
        const auto n = std::char_traits<char>::length (magic);
        return size >= at + n && std::equal (magic, magic + n, head + at);
    };
    const auto ogg = starts ("OggS", 0);
    const auto riffWave = (starts ("RIFF", 0) || starts ("RF64", 0)) && starts ("WAVE", 8);
    if (ext == "wav" || ext == "wave")
        return ! riffWave || oggvorbis::isOggWav (head, size); // raw Ogg, Ogg-in-WAV or anything else named .wav
    if (ext == "ogg")
        return ! ogg && riffWave; // a WAV file named .ogg
    if (ext == "aif" || ext == "aiff" || ext == "flac" || ext == "mp3")
        return ogg || riffWave; // the content is not what the name says
    return true; // WavPack (.wv) and every other type LYNX decodes
}
} // namespace lynx
