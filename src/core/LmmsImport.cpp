#include "core/LmmsImport.h"
#include "core/SafeLimits.h"

// Round 190tx (issue #362): LMMS .mmp / .mmpz import. Clean-room reader, format notes in docs/analise/REA_rodada190tx.md
// (written from LMMS's own demo projects, projects made for the round and their `lmms render` output; the meaning of a
// few attributes was checked against LMMS's public sources, no code taken).

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <utility>

#include "core/DynamicsSuite.h"
#include "core/Effects.h"
#include "core/FlCurve.h"
#include "core/FlpExport.h"
#include "core/Inflate.h"
#include "core/LynxDrums.h"
#include "core/MissingFiles.h"
#include "core/SoundFont.h"
#include "core/TempoMarkers.h"
#include "core/ThreeOsc.h"
#include "core/XmlLite.h"

namespace lynx
{
namespace
{
using xml::Element;

std::string lower (std::string s)
{
    std::transform (s.begin(), s.end(), s.begin(), [] (unsigned char c) { return (char) std::tolower (c); });
    return s;
}

bool endsWith (const std::string& s, const std::string& tail)
{
    return s.size() >= tail.size() && s.compare (s.size() - tail.size(), tail.size(), tail) == 0;
}

double numberOf (const std::string& s, double fallback) noexcept
{
    if (s.empty())
        return fallback;
    char* end = nullptr;
    const auto v = std::strtod (s.c_str(), &end);
    return end != s.c_str() && std::isfinite (v) ? v : fallback;
}

// A number of the file as a whole one (round 192d). A damaged file can hold any number, which int cannot; far past every value LMMS
// writes it stays at 2^24, so that the sums made of it fit too. The same whole number as before for everything smaller.
double bounded (double v) noexcept { return std::clamp (v, -16777216.0, 16777216.0); }
int wholeOf (const std::string& s, double fallback) noexcept { return (int) bounded (numberOf (s, fallback)); }
int iround (double v) noexcept { return std::isfinite (v) ? (int) std::lround (bounded (v)) : 0; }

std::string joinFolder (const std::string& folder, const std::string& relative)
{
    if (folder.empty())
        return relative;
    const auto last = folder.back();
    return (last == '/' || last == '\\') ? folder + relative : folder + "/" + relative;
}

bool isAbsolutePath (const std::string& p)
{
    return ! p.empty() && (p.front() == '/' || p.front() == '\\' || (p.size() > 2 && p[1] == ':' && (p[2] == '/' || p[2] == '\\')));
}

// Qt rich text (the project notes) as plain text: tags dropped, <p> / <br> as line breaks, the five entities decoded
std::string plainText (const std::string& html)
{
    std::string out;
    bool inTag = false, inStyle = false;
    std::string tag;
    for (std::size_t i = 0; i < html.size(); ++i)
    {
        const auto c = html[i];
        if (inTag)
        {
            if (c == '>')
            {
                inTag = false;
                const auto t = lower (tag);
                if (t.rfind ("style", 0) == 0)
                    inStyle = true;
                else if (t.rfind ("/style", 0) == 0)
                    inStyle = false;
                else if ((t.rfind ("/p", 0) == 0 || t.rfind ("br", 0) == 0) && ! out.empty() && out.back() != '\n')
                    out += '\n';
                tag.clear();
            }
            else
                tag += c;
            continue;
        }
        if (c == '<')
        {
            inTag = true;
            continue;
        }
        if (! inStyle)
            out += c;
    }
    out = xml::Document::decode (out);
    while (! out.empty() && (out.back() == '\n' || out.back() == ' '))
        out.pop_back();
    const auto first = out.find_first_not_of (" \n");
    return first == std::string::npos ? std::string() : out.substr (first);
}

// The names LMMS's instruments and effects are saved under → the names its users know
std::string instrumentTitle (const std::string& n)
{
    static const std::map<std::string, std::string> names {
        { "tripleoscillator", "TripleOscillator" }, { "audiofileprocessor", "AudioFileProcessor" }, { "kicker", "Kicker" },
        { "sf2player", "Sf2 Player" }, { "vestige", "VeSTige" }, { "lb302", "LB302" }, { "zynaddsubfx", "ZynAddSubFX" },
        { "bitinvader", "BitInvader" }, { "sid", "SID" }, { "papu", "FreeBoy" }, { "freeboy", "FreeBoy" }, { "organic", "Organic" },
        { "vibedstrings", "Vibed" }, { "monstro", "Monstro" }, { "nes", "Nescaline" }, { "opulenz", "OpulenZ" }, { "watsyn", "Watsyn" },
        { "xpressive", "Xpressive" }, { "malletsstk", "Mallets" }, { "patman", "PatMan" }, { "gigplayer", "GIG Player" },
        { "carlarack", "Carla Rack" }, { "carlapatchbay", "Carla Patchbay" }, { "lv2instrument", "LV2 instrument" }, { "slicert", "SlicerT" },
        { "sfxr", "sfxr" }, { "tap", "TAP" }
    };
    const auto it = names.find (n);
    return it != names.end() ? it->second : n;
}

std::string effectTitle (const Element& effect)
{
    static const std::map<std::string, std::string> names {
        { "amplifier", "Amplifier" }, { "bassbooster", "BassBooster" }, { "bitcrush", "Bitcrush" }, { "crossovereq", "Crossover Equalizer" },
        { "delay", "Delay" }, { "dualfilter", "Dual Filter" }, { "dynamicsprocessor", "Dynamics Processor" }, { "eq", "Equalizer" },
        { "flanger", "Flanger" }, { "multitapecho", "Multitap Echo" }, { "peakcontrollereffect", "Peak Controller" },
        { "reverbsc", "ReverbSC" }, { "spectrumanalyzer", "Spectrum Analyzer" }, { "stereoenhancer", "StereoEnhancer" },
        { "stereomatrix", "Stereo Matrix" }, { "waveshaper", "Waveshaper" }, { "compressor", "Compressor" }, { "lomm", "LOMM" },
        { "granularpitchshifter", "Granular Pitch Shifter" }, { "dispersion", "Dispersion" }, { "tapedelay", "Tape delay" }
    };
    const auto n = effect.attr ("name");
    if (n == "ladspaeffect" || n == "lv2effect")
    {
        std::string file, plugin, uri;
        for (const auto& a : effect.path ("key").children ("attribute"))
        {
            if (a.attr ("name") == "file")
                file = a.attr ("value");
            else if (a.attr ("name") == "plugin")
                plugin = a.attr ("value");
            else if (a.attr ("name") == "uri")
                uri = a.attr ("value");
        }
        for (const auto* ext : { ".so", ".dll" })
            if (endsWith (file, ext))
                file.resize (file.size() - std::strlen (ext));
        if (n == "lv2effect")
            return "LV2 " + (uri.empty() ? std::string ("effect") : uri);
        return "LADSPA " + (plugin.empty() ? std::string ("effect") : plugin) + (file.empty() ? std::string() : " (" + file + ")");
    }
    const auto it = names.find (n);
    return it != names.end() ? it->second : n;
}

enum class Law
{
    trackVolume, // percent (0…200) → the channel's Levels adjustment volume (0…1 = 0…200 %, FL's travel)
    pan,         // −100…100 → 0…1
    fader,       // linear gain → fader position
    masterVolume, // percent → the Master's fader
    tempo,       // BPM
    pitchCents   // cents → the channel's pitch knob (±48 semitones)
};

struct Target
{
    AutomationTarget target;
    Law law = Law::fader;
    std::string name;
    double scale = 1.0; // trackVolume: the instrument's own level factor (3x Osc's mix, AFP's amplification) on top
};

struct Imp
{
    const LmmsImportOptions& options;
    FlpImportReport* report = nullptr;
    LmmsImportSummary info;
    Song song;
    bool v13 = false;          // 1.3 file (integer version)
    int fileVersion = 0;
    int timeNum = 4, timeDen = 4;
    std::map<std::string, Target> targets;       // a model's id → what it drives
    std::map<std::string, std::string> unmapped; // a model's id → what it is (automation of it is reported)
    std::map<std::string, std::string> resolved; // saved sample path → the file found ("" = missing)
    std::set<std::pair<std::string, std::string>> missingUsers;
    std::map<std::string, double> secondsOf;
    std::map<std::string, int> patternOfContent;  // notes of a clip, as a key → LYNX pattern (identical clips share one)
    std::map<std::string, int> audioChannelOf;     // file | insert | track → audio clip channel
    std::vector<int> channelInsertOfTrack;

    explicit Imp (const LmmsImportOptions& o) : options (o), report (o.common.report) {}

    void note (std::map<std::string, int> FlpImportReport::* list, const std::string& what)
    {
        if (report != nullptr)
            ++(report->*list)[what];
    }

    std::int64_t ticks (double lmmsTicks) const noexcept { return (std::int64_t) std::llround (std::clamp (lmmsTicks, -1.0e12, 1.0e12) * lmms::tickScale); }
    std::int64_t barTicksLmms() const noexcept { return std::max<std::int64_t> (1, (std::int64_t) lmms::ticksPerQuarter * 4 * timeNum / std::max (1, timeDen)); }

    // A model's value: the attribute, or (an automated / controlled model) the child element of that name with its
    // value; the child's id is remembered for the automation clips that name it.
    double model (const Element& parent, const char* name, double fallback, const Target* target = nullptr, const std::string& what = {})
    {
        if (! parent)
            return fallback;
        if (parent.hasAttr (name))
            return numberOf (parent.attr (name), fallback);
        if (const auto child = parent.child (name))
        {
            const auto id = child.attr ("id");
            if (! id.empty())
            {
                if (target != nullptr)
                    targets[id] = *target;
                else if (! unmapped.count (id))
                    unmapped[id] = what.empty() ? std::string (name) : what;
            }
            return numberOf (child.attr ("value"), fallback);
        }
        return fallback;
    }

    int wholeModel (const Element& parent, const char* name, double fallback, const Target* target = nullptr, const std::string& what = {})
    {
        return (int) bounded (model (parent, name, fallback, target, what));
    }

    // ids of the models nobody maps, everywhere under `e` (so their automation is named in the report)
    void collectUnmapped (const Element& e, const std::string& owner)
    {
        for (const auto& c : e.children())
        {
            if (c.hasAttr ("id") && c.hasAttr ("value") && ! targets.count (c.attr ("id")) && ! unmapped.count (c.attr ("id")))
                unmapped[c.attr ("id")] = owner + " " + std::string (c.name());
            collectUnmapped (c, owner);
        }
    }

    // ---- samples ----------------------------------------------------------------------------------------------------
    std::string resolveSample (const std::string& saved, const std::string& user)
    {
        if (saved.empty())
            return {};
        if (const auto it = resolved.find (saved); it != resolved.end())
        {
            if (it->second.empty() && report != nullptr && missingUsers.insert ({ saved, user }).second)
                addMissingFile (report->missingFiles, saved, user);
            return it->second;
        }
        // 1.3's prefixes: factorysample: (LMMS's samples folder), userprojects: / usersample: (the user's working folder)
        std::string rel = saved;
        bool factory = false, userOnly = false;
        for (const auto* p : { "factorysample:", "factorysamples:" })
            if (rel.rfind (p, 0) == 0)
                rel = rel.substr (std::strlen (p)), factory = true;
        for (const auto* p : { "usersample:", "usersamples:", "userprojects:", "userpresets:" })
            if (rel.rfind (p, 0) == 0)
            {
                const std::string sub = std::string (p) == "usersample:" || std::string (p) == "usersamples:" ? "samples/" : std::string (p) == "userprojects:" ? "projects/" : "presets/";
                rel = sub + rel.substr (std::strlen (p)), userOnly = true;
            }
        std::replace (rel.begin(), rel.end(), '\\', '/');
        std::vector<std::pair<std::string, bool>> candidates; // (path, relocated)
        if (const auto it = options.common.relocations.find (saved); it != options.common.relocations.end())
            candidates.push_back ({ it->second, false });
        if (isAbsolutePath (rel))
            candidates.push_back ({ rel, false });
        else
        {
            if (! factory && ! userOnly && ! options.common.projectFolder.empty())
                candidates.push_back ({ joinFolder (options.common.projectFolder, rel), false });
            if (! userOnly)
                for (const auto& root : options.dataRoots)
                    candidates.push_back ({ joinFolder (joinFolder (root, "samples"), rel), false });
            for (const auto& root : options.userRoots)
            {
                candidates.push_back ({ joinFolder (root, rel), false });
                if (! userOnly)
                    candidates.push_back ({ joinFolder (joinFolder (root, "samples"), rel), false });
            }
        }
        if (! options.common.projectFolder.empty())
            candidates.push_back ({ joinFolder (options.common.projectFolder, pathFileName (rel)), true });
        std::string found;
        if (options.common.fileExists)
            for (const auto& [c, relocated] : candidates)
                if (options.common.fileExists (c))
                {
                    if (report != nullptr && relocated)
                    {
                        ++report->relocatedSamples;
                        report->relocatedFiles.push_back ({ saved, c });
                    }
                    found = c;
                    break;
                }
        resolved[saved] = found;
        if (found.empty() && report != nullptr)
        {
            ++report->missingSamples;
            missingUsers.insert ({ saved, user });
            addMissingFile (report->missingFiles, saved, user);
        }
        return found;
    }

    double secondsOfSample (const std::string& path)
    {
        if (path.empty() || ! options.common.sampleSeconds)
            return 0.0;
        if (const auto it = secondsOf.find (path); it != secondsOf.end())
            return it->second;
        return secondsOf[path] = options.common.sampleSeconds (path);
    }

    // ---- mixer ------------------------------------------------------------------------------------------------------
    int insertCount = 0; // LMMS mixer channels 1…n are inserts 1…n
    std::vector<std::pair<int, std::vector<std::pair<int, float>>>> pendingSends;
    Element songElement;

    void readMixer (const Element& mixer, double masterPercent, const Target* masterTarget)
    {
        (void) masterTarget;
        std::vector<Element> chans;
        if (mixer)
        {
            chans = mixer.children (v13 ? "mixerchannel" : "fxchannel");
            if (chans.empty())
                chans = mixer.children (v13 ? "fxchannel" : "mixerchannel");
        }
        // the channels that carry sound: the ones a track plays into and every channel they send to (LMMS before 1.1
        // saved its 64 fixed channels: the unused ones are left out)
        std::set<int> used { 0 };
        std::function<void (const Element&)> scan = [&] (const Element& e) {
            for (const auto& c : e.children())
            {
                if (c.name() == "instrumenttrack" || c.name() == "sampletrack")
                    for (const auto* a : { "fxch", "mixch" })
                        if (c.hasAttr (a) || c.child (a))
                            used.insert (std::max (0, wholeModel (c, a, 0.0)));
                scan (c);
            }
        };
        scan (songElement);
        std::map<int, Element> byNum;
        for (const auto& c : chans)
            byNum[wholeOf (c.attr ("num"), 0.0)] = c;
        for (bool grew = true; grew;)
        {
            grew = false;
            for (const auto from : std::vector<int> (used.begin(), used.end()))
                if (const auto it = byNum.find (from); it != byNum.end())
                    for (const auto& s : it->second.children ("send"))
                        grew = used.insert (wholeOf (s.attr ("channel"), 0.0)).second || grew;
        }
        int highest = 0;
        for (const auto& c : chans)
            if (const auto num = wholeOf (c.attr ("num"), 0.0); used.count (num))
                highest = std::max (highest, num);
        if (highest + 1 > maxMixerTracks)
        {
            note (&FlpImportReport::notReproduced, "Mixer channels past LYNX's insert limit (played through the Master)");
            highest = maxMixerTracks - 1;
        }
        song.mixer = Song::defaultMixer (highest);
        insertCount = highest;
        for (int k = 1; k <= highest; ++k)
            song.mixer[(std::size_t) k].name = "Insert " + std::to_string (k);
        bool masterSeen = false;
        for (const auto& c : chans)
        {
            const auto num = wholeOf (c.attr ("num"), 0.0);
            if (num < 0 || num > highest)
                continue;
            auto& m = song.mixer[(std::size_t) num];
            const auto name = c.attr ("name");
            if (! name.empty())
                m.name = name;
            Target vt { { AutomationTargetKind::mixerVolume, num, 0, 0 }, Law::fader, "Volume" };
            auto gain = model (c, "volume", 1.0, &vt);
            if (num == 0)
            {
                masterSeen = true;
                gain *= masterPercent / 100.0;
            }
            if (gain > maxFaderGain * 1.0001)
                note (&FlpImportReport::approximated, "Mixer volume above +5.6 dB (LYNX's fader top)");
            m.volume = faderPosition ((float) std::clamp (gain, 0.0, (double) maxFaderGain));
            m.muted = model (c, "muted", 0.0) > 0.5;
            if (model (c, "soloed", 0.0) > 0.5)
                note (&FlpImportReport::notReproduced, "Mixer channel solo");
            if (num > 0)
            {
                std::vector<std::pair<int, float>> sends;
                for (const auto& s : c.children ("send"))
                {
                    Target st { { AutomationTargetKind::mixerSend, num, wholeOf (s.attr ("channel"), 0.0), 0 }, Law::fader, "Send" };
                    sends.push_back ({ wholeOf (s.attr ("channel"), 0.0), (float) model (s, "amount", 1.0, &st) });
                }
                pendingSends.push_back ({ num, std::move (sends) });
            }
            readEffects (c.child ("fxchain"), num, m.name);
        }
        if (! masterSeen && std::abs (masterPercent - 100.0) > 1.0e-6)
            song.mixer[0].volume = faderPosition ((float) std::clamp (masterPercent / 100.0, 0.0, (double) maxFaderGain));
    }

    void routeMixer()
    {
        for (auto& [num, sends] : pendingSends)
        {
            auto& m = song.mixer[(std::size_t) num];
            m.toMaster = false;
            m.sends.clear();
            for (const auto& [to, amount] : sends)
            {
                const auto level = std::clamp (amount, 0.0f, maxFaderGain);
                if (amount > maxFaderGain * 1.0001f)
                    note (&FlpImportReport::approximated, "Mixer send above +5.6 dB (LYNX's send top)");
                if (to == 0)
                {
                    m.toMaster = true;
                    m.masterLevel = level;
                }
                else if (to > 0 && to <= insertCount && to != num && song.canRoute (num, to))
                    m.sends.push_back ({ to, level });
                else
                    note (&FlpImportReport::approximated, "Mixer send to a missing or looping channel (left out)");
            }
        }
    }

    // ---- effects ----------------------------------------------------------------------------------------------------
    void readEffects (const Element& chain, int insert, const std::string& owner)
    {
        if (! chain)
            return;
        const auto chainOn = model (chain, "enabled", 1.0) > 0.5;
        auto& m = song.mixer[(std::size_t) insert];
        for (const auto& e : chain.children ("effect"))
        {
            const auto title = effectTitle (e);
            collectUnmapped (e, title);
            if (! chainOn)
            {
                note (&FlpImportReport::notReproduced, "Effects of a switched-off effect chain: " + title + " (left out)");
                continue;
            }
            if ((int) m.effects.size() >= maxEffectSlots)
            {
                note (&FlpImportReport::droppedEffects, "LMMS " + title + " (past LYNX's slots of an insert)");
                continue;
            }
            preGainDb = 0.0;
            auto slot = effectSlot (e, title, owner);
            if (! slot)
                continue;
            if (preGainDb != 0.0 && (int) m.effects.size() + 1 < maxEffectSlots) // (round 190zz-b: a boost too, for a linear effect)
            {
                auto pre = makeEffectSlot (EffectKind::utility);
                pre.params[0] = (float) std::clamp ((preGainDb + 24.0) / 48.0, 1.0e-4, 1.0);
                pre.params[1] = 0.5f;
                pre.params[2] = pre.params[5] = 0.75f; // (the matrix's 1 and 0: (v + 2) / 4)
                pre.params[3] = pre.params[4] = 0.5f;
                pre.title = "Input gain";
                pre.enabled = model (e, "on", 1.0) > 0.5;
                m.effects.push_back (std::move (pre));
            }
            slot->enabled = model (e, "on", 1.0) > 0.5;
            const auto wet = model (e, "wet", 1.0);
            slot->mix = (float) std::clamp (wet, 0.0, 1.0);
            if (wet < 0.0 || wet > 1.0)
                note (&FlpImportReport::approximated, "Effect wet/dry outside 0…100 % (LYNX's slot mix)");
            m.effects.push_back (std::move (*slot));
        }
    }

    double preGainDb = 0.0; // effectSlot: a gain cut to put on a Utility in front of the slot it returns (0 = none)

    // ---- round 190zz-b (audit G-lmms b3400d: "LADSPA effects (caps / calf / cmt) dropped"): the LADSPA effects LMMS's demo
    // songs use most, on LYNX natives. LMMS saves a LADSPA effect's control ports as <port{p}{i}>: p = the processor (0, or 1
    // for the right channel of a mono plugin on a stereo track), i = the plugin's LADSPA port index; the value in a "data"
    // attribute or a <data value> child (an automatable port). Counts in LMMS 1.2.2's 42 bundled projects: calf Reverb 44,
    // caps Plate2x2 39, cmt freeverb3 21, cmt amp_stereo / amp_mono 19. The others stay dropped, each named in the report.
    static double ladspaPort (const Element& controls, int processor, int index, double fallback)
    {
        if (! controls)
            return fallback;
        const auto tag = "port" + std::to_string (processor) + std::to_string (index);
        if (controls.hasAttr (tag))
            return numberOf (controls.attr (tag), fallback);
        const auto port = controls.child (tag);
        if (! port)
            return fallback;
        if (port.hasAttr ("data"))
            return numberOf (port.attr ("data"), fallback);
        if (const auto data = port.child ("data"); data && data.hasAttr ("value"))
            return numberOf (data.attr ("value"), fallback);
        return fallback;
    }

    std::optional<EffectSlot> ladspaSlot (const Element& e, const std::string& title)
    {
        const auto c = e.child ("ladspacontrols");
        const auto is = [&title] (const char* plugin, const char* library) {
            return title.rfind (std::string ("LADSPA ") + plugin + " (", 0) == 0 && title.find (library) != std::string::npos;
        };
        const auto unity = [] (EffectSlot& slot) { // a Utility at 0 dB with the plain matrix
            slot.params[0] = 0.5f, slot.params[1] = 0.5f;
            slot.params[2] = slot.params[5] = 0.75f;
            slot.params[3] = slot.params[4] = 0.5f;
        };
        // cmt's Simple Amplifier (amp_mono 1067 / amp_stereo 1068): port 0 = the gain, linear. A mono one on a stereo track
        // runs twice (port0 / port1 of each side) → LYNX's Utility: the louder side as its gain, the other through the matrix
        if (is ("amp_mono", "cmt") || is ("amp_stereo", "cmt"))
        {
            const auto left = std::max (0.0, ladspaPort (c, 0, 0, 1.0));
            const auto right = is ("amp_mono", "cmt") ? std::max (0.0, ladspaPort (c, 1, 0, left)) : left;
            const auto louder = std::max (left, right);
            auto slot = makeEffectSlot (EffectKind::utility);
            unity (slot);
            const auto db = louder > 1.0e-6 ? 20.0 * std::log10 (louder) : -24.0;
            slot.params[0] = (float) std::clamp ((db + 24.0) / 48.0, 0.0, 1.0);
            if (louder > 1.0e-6)
            {
                slot.params[2] = (float) std::clamp ((left / louder + 2.0) / 4.0, 0.0, 1.0);
                slot.params[5] = (float) std::clamp ((right / louder + 2.0) / 4.0, 0.0, 1.0);
            }
            slot.title = "Amplifier";
            note (db < -24.0 || db > 24.0 ? &FlpImportReport::partialEffects : &FlpImportReport::converted,
                  db < -24.0 || db > 24.0 ? "LADSPA amp (cmt; a gain past 24 dB, cut to the Utility's range)" : "LADSPA amp (cmt) (as LYNX's Utility)");
            return slot;
        }
        // Jezar's Freeverb (cmt freeverb3, 1123): ports 4 freeze, 5 room size, 6 damping, 7 wet, 8 dry, 9 width; Freeverb's own
        // scaling (room × 0.28 + 0.7, damping × 0.4, wet × 3, dry × 2). LYNX's Reverb is that network (its room, damping and
        // width the same; Mix and Dry plain gains): the wet × 3 and dry × 2 as its Mix and Dry, scaled into 0…1, the rest of
        // the level on a Utility in front (a reverb is linear)
        const auto reverbSlot = [this] (double room, double damping, double width, double wetGain, double dryGain, double predelayMs, const char* what,
                                        bool approximated) {
            auto slot = makeEffectSlot (EffectKind::reverb);
            const auto scale = std::max ({ 1.0, wetGain, dryGain });
            slot.params[0] = (float) std::clamp (room, 0.0, 1.0);
            slot.params[1] = (float) std::clamp (damping, 0.0, 1.0);
            slot.params[2] = (float) std::clamp (width, 0.0, 1.0);
            slot.params[3] = (float) std::clamp (wetGain / scale, 0.0, 1.0);
            slot.params[4] = (float) std::clamp (dryGain / scale, 0.0, 1.0);
            slot.params[5] = 0.0f, slot.params[6] = 1.0f; // (no low / high cut)
            slot.params[7] = (float) std::clamp (predelayMs / 1000.0, 0.0, 1.0);
            slot.title = "Reverb";
            if (scale > 1.0)
                preGainDb = std::min (24.0, 20.0 * std::log10 (scale));
            note (approximated ? &FlpImportReport::approximated : &FlpImportReport::converted, std::string (what));
            return slot;
        };
        if (is ("freeverb3", "cmt"))
        {
            if (ladspaPort (c, 0, 4, 0.0) > 0.5)
                note (&FlpImportReport::notReproduced, "LADSPA freeverb3's Freeze mode (the reverb plays on its input)");
            return reverbSlot (ladspaPort (c, 0, 5, 0.5), ladspaPort (c, 0, 6, 0.5), ladspaPort (c, 0, 9, 0.5), 3.0 * ladspaPort (c, 0, 7, 0.33),
                               2.0 * ladspaPort (c, 0, 8, 0.5), 0.0, "LADSPA freeverb3 (cmt) (as LYNX's Reverb, the same Freeverb network)", false);
        }
        // Freeverb's decay for a reverb time: its combs average 1378 samples at 44.1 kHz (31.2 ms), so a time T (60 dB)
        // needs a feedback g = 10^(−3 · 0.0312 / T); room = (g − 0.7) / 0.28
        const auto roomFor = [] (double seconds) {
            const auto g = std::pow (10.0, -3.0 * 0.0312 / std::max (0.05, seconds));
            return std::clamp ((g - 0.7) / 0.28, 0.0, 1.0);
        };
        // caps Plate2x2 / Plate (Dattorro's plate; ports 2 bandwidth, 3 tail 0…0.749, 4 damping, 5 blend = the wet share):
        // tail → room, damping → damping, blend → the wet / dry balance (an approximation: another network)
        if (is ("Plate2x2", "caps") || is ("Plate", "caps"))
        {
            const auto tail = ladspaPort (c, 0, 3, 0.6), blend = std::clamp (ladspaPort (c, 0, 5, 0.25), 0.0, 1.0);
            return reverbSlot (std::clamp (tail / 0.749, 0.0, 1.0), std::clamp (ladspaPort (c, 0, 4, 0.25), 0.0, 1.0), 1.0, 3.0 * blend, 1.0 - blend, 0.0,
                               "LADSPA Plate2x2 (caps) (approximated by LYNX's Reverb: another reverb network)", true);
        }
        // calf Reverb (ports 7 decay time s, 8 high-frequency damping Hz, 9 room size, 10 diffusion, 11 wet amount, 12 dry, 13
        // pre-delay ms; 14 / 15 bass / treble cut): decay → room, damping from the damping frequency, amount → the wet level
        if (is ("Reverb", "calf"))
        {
            const auto hf = std::clamp (ladspaPort (c, 0, 8, 5000.0), 2000.0, 20000.0);
            return reverbSlot (roomFor (ladspaPort (c, 0, 7, 1.5)), std::clamp ((20000.0 - hf) / 18000.0, 0.0, 1.0), 1.0, ladspaPort (c, 0, 11, 0.25),
                               ladspaPort (c, 0, 12, 1.0), std::clamp (ladspaPort (c, 0, 13, 0.0), 0.0, 1000.0),
                               "LADSPA Reverb (calf) (approximated by LYNX's Reverb: another reverb network)", true);
        }
        // ---- round 191h-B (audit G-lmms b3400d, the next by use in LMMS 1.2.2's 42 bundled projects: caps Eq 50, sc4 20,
        // VintageDelay 15, singlePara 14, tap_stereo_echo 33)
        // caps Eq (mono; ports 1…10 = the 31 Hz … 16 kHz band gains, −48…+24 dB) / Eq2x2 (stereo; ports 2…11): parallel
        // octave band-passes, fitted with LYNX's Parametric EQ (7 bands, cuts below −18 dB as cut filters; lmms::capsEqOnParametricEq)
        if (is ("Eq", "caps") || is ("Eq2x2", "caps"))
        {
            const auto first = is ("Eq2x2", "caps") ? 2 : 1;
            std::array<double, 10> left {}, right {};
            for (int i = 0; i < 10; ++i)
            {
                left[(std::size_t) i] = std::clamp (ladspaPort (c, 0, first + i, 0.0), -48.0, 24.0);
                right[(std::size_t) i] = std::clamp (ladspaPort (c, 1, first + i, left[(std::size_t) i]), -48.0, 24.0);
            }
            auto slot = makeEffectSlot (EffectKind::parametricEq);
            double rms = 0.0, worst = 0.0;
            slot.params = lmms::capsEqOnParametricEq (left, &rms, &worst);
            slot.title = "Parametric EQ";
            note (&FlpImportReport::approximated, "LADSPA Eq (caps) (approximated by LYNX's Parametric EQ: ten octave bands fitted with seven)");
            if (left != right)
                note (&FlpImportReport::approximated, "LADSPA Eq (caps) with other band gains on the right channel (the left channel's used for both)");
            return slot;
        }
        // swh singlePara (ports 0 gain dB, 1 frequency Hz, 2 bandwidth in octaves): the cookbook's peaking biquad with the
        // bandwidth form, alpha = sin w · sinh (ln 2 / 2 · bw · w / sin w) — LYNX's Parametric EQ peak band is the same biquad
        // with alpha = sin w / (2Q), so Q = 1 / (2 sinh (ln 2 / 2 · bw · w / sin w)) at 44.1 kHz is exact there
        if (is ("singlePara", "single_para"))
        {
            const auto db = ladspaPort (c, 0, 0, 0.0), f = std::clamp (ladspaPort (c, 0, 1, 440.0), 20.0, 19845.0);
            const auto bw = std::clamp (ladspaPort (c, 0, 2, 1.0), 0.0001, 4.0);
            constexpr double pi = 3.14159265358979323846;
            const auto w = 2.0 * pi * f / 44100.0;
            const auto q = 1.0 / (2.0 * std::sinh (std::log (2.0) / 2.0 * bw * w / std::sin (w)));
            auto slot = makeEffectSlot (EffectKind::parametricEq);
            for (int b = 0; b < peq::bands; ++b)
                slot.params[(std::size_t) peq::param (b, 0)] = peq::typeValue (peq::BandType::off);
            slot.params[(std::size_t) peq::param (0, 0)] = peq::typeValue (peq::BandType::peak);
            slot.params[(std::size_t) peq::param (0, 1)] = peq::hzValue (f);
            slot.params[(std::size_t) peq::param (0, 2)] = peq::gainValue (db);
            slot.params[(std::size_t) peq::param (0, 3)] = peq::qValue (q);
            slot.params[(std::size_t) peq::outputParam] = peq::gainValue (0.0);
            slot.title = "Parametric EQ";
            const auto exact = std::abs (db) <= 18.0 && q >= 0.1 && q <= 18.0 && ladspaPort (c, 1, 0, db) == db && ladspaPort (c, 1, 1, f) == f
                               && ladspaPort (c, 1, 2, bw) == bw;
            note (exact ? &FlpImportReport::converted : &FlpImportReport::approximated,
                  exact ? "LADSPA singlePara (swh) (as a peak band of LYNX's Parametric EQ, the same biquad)"
                        : "LADSPA singlePara (swh) (a gain past ±18 dB, a width past the band's Q, or other settings on the right: approximated)");
            return slot;
        }
        // swh SC4 (ports 0 RMS / peak 0…1, 1 attack ms, 2 release ms, 3 threshold dB, 4 ratio, 5 knee radius dB, 6 makeup
        // dB): LYNX's Crest, Clean style (it follows the peak; SC4's RMS share is not reproduced), the knee's width = 2 · radius
        if (is ("sc4", "sc4_1882"))
        {
            using namespace dyn::crest;
            auto slot = makeEffectSlot (EffectKind::crestCompressor);
            auto& p = slot.params;
            p[revision] = 0.0f; // (the fitted laws, as the .als Compressor map)
            p[style] = styleValue (Style::clean);
            p[voicing] = 0.0f;
            const auto lin = [] (double v, double lo, double hi) { return (float) std::clamp ((v - lo) / (hi - lo), 0.0, 1.0); };
            p[threshold] = lin (ladspaPort (c, 0, 3, 0.0), -60.0, 0.0);
            p[ratio] = ratioValue (std::clamp (ladspaPort (c, 0, 4, 1.0), 1.0, 20.0));
            p[knee] = lin (2.0 * std::clamp (ladspaPort (c, 0, 5, 3.25), 1.0, 10.0), 0.0, 72.0);
            p[attack] = attackValue (std::clamp (ladspaPort (c, 0, 1, 101.5), 1.5, 400.0));
            p[release] = releaseValue (std::clamp (ladspaPort (c, 0, 2, 401.0), 2.0, 800.0));
            p[range] = 1.0f;
            p[output] = lin (std::clamp (ladspaPort (c, 0, 6, 0.0), 0.0, 24.0), -36.0, 36.0);
            p[mix] = 1.0f;
            p[dryGain] = 0.0f;
            slot.title = "Crest";
            note (&FlpImportReport::approximated, "LADSPA sc4 (swh) (approximated by LYNX's Crest compressor, Clean style)");
            return slot;
        }
        // Delays on LYNX's Delay (tempo divisions 1/16 … 1 bar, feedback × 0.95, the echo added at Mix, ping-pong,
        // feedback damping): the division nearest the time at the song's tempo
        const auto delaySlot = [this] (double seconds, double feedback, double wet, bool pingPong, double damping, const char* what) {
            auto slot = makeEffectSlot (EffectKind::delay);
            const auto beats = seconds * std::max (10.0, song.bpm) / 60.0;
            constexpr double divisions[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 }; // (Effects.cpp delayDivisions)
            int index = 0;
            for (int i = 1; i < 8; ++i)
                if (std::abs (std::log (divisions[i] / std::max (beats, 1.0e-3))) < std::abs (std::log (divisions[index] / std::max (beats, 1.0e-3))))
                    index = i;
            slot.params[0] = ((float) index + 0.5f) / 8.0f;
            slot.params[1] = (float) std::clamp (feedback / 0.95, 0.0, 1.0);
            slot.params[2] = (float) std::clamp (wet, 0.0, 1.0);
            slot.params[3] = pingPong ? 1.0f : 0.0f;
            slot.params[4] = (float) std::clamp (damping, 0.0, 1.0);
            slot.title = "Delay";
            note (&FlpImportReport::approximated, std::string (what));
            return slot;
        };
        // calf VintageDelay (ports 4 bpm, 5 subdivide, 6 / 7 time L / R in subdivisions, 8 feedback, 9 amount 0…4, 10 mix
        // mode (0 stereo, 1 ping-pong, 2 L then R, 3 R then L), 11 medium (plain, tape, old tape), 12 dry, 13 width):
        // the left time = 60 / bpm / subdivide · time L seconds
        if (is ("VintageDelay", "calf"))
        {
            const auto bpm = std::clamp (ladspaPort (c, 0, 4, 120.0), 30.0, 300.0), subdivide = std::clamp (ladspaPort (c, 0, 5, 4.0), 1.0, 16.0);
            const auto seconds = 60.0 / bpm / subdivide * std::clamp (ladspaPort (c, 0, 6, 3.0), 1.0, 16.0);
            const auto medium = (int) std::lround (ladspaPort (c, 0, 11, 1.0));
            return delaySlot (seconds, std::clamp (ladspaPort (c, 0, 8, 0.5), 0.0, 1.0), ladspaPort (c, 0, 9, 0.25),
                              (int) std::lround (ladspaPort (c, 0, 10, 1.0)) == 1, medium <= 0 ? 0.0 : medium == 1 ? 0.3 : 0.6,
                              "LADSPA VintageDelay (calf) (approximated by LYNX's Delay: the nearest tempo division, one time for both sides)");
        }
        // TAP Stereo Echo (ports 0 / 2 L / R delay ms, 1 / 3 feedback %, 4 / 5 echo level dB, 6 dry level dB, 7 cross mode)
        if (is ("tap_stereo_echo", "tap_echo"))
        {
            const auto level = std::clamp (ladspaPort (c, 0, 4, 0.0), -70.0, 10.0);
            return delaySlot (std::clamp (ladspaPort (c, 0, 0, 100.0), 0.0, 2000.0) / 1000.0, std::clamp (ladspaPort (c, 0, 1, 0.0), 0.0, 100.0) / 100.0,
                              std::pow (10.0, level / 20.0), ladspaPort (c, 0, 7, 0.0) > 0.5, 0.0,
                              "LADSPA tap_stereo_echo (TAP) (approximated by LYNX's Delay: the nearest tempo division, one time for both sides)");
        }
        // cmt's delay lines (delay_* / fbdelay_*: ports 0 delay (LMMS saves it in ms), 1 dry / wet balance, 4 feedback on the
        // fb ones): out = (1 − balance) · in + balance · echo → LYNX's Delay at Mix balance / (1 − balance) after a Utility of
        // (1 − balance) in front (exact levels up to a balance of 0.5)
        if ((title.rfind ("LADSPA delay_", 0) == 0 || title.rfind ("LADSPA fbdelay_", 0) == 0) && title.find ("cmt") != std::string::npos)
        {
            const auto balance = std::clamp (ladspaPort (c, 0, 1, 0.5), 0.0, 1.0);
            const auto feedback = title.rfind ("LADSPA fbdelay_", 0) == 0 ? std::clamp (ladspaPort (c, 0, 4, 0.0), -1.0, 1.0) : 0.0;
            auto slot = delaySlot (std::max (0.0, ladspaPort (c, 0, 0, 500.0)) / 1000.0, std::abs (feedback), balance < 1.0 ? balance / (1.0 - balance) : 1.0,
                                   false, 0.0, "LADSPA delay (cmt) (approximated by LYNX's Delay: the nearest tempo division)");
            if (balance > 0.0 && balance < 1.0)
                preGainDb = std::max (-24.0, 20.0 * std::log10 (1.0 - balance));
            return slot;
        }
        // calf Compressor (ports 5 input level, 10 threshold (a gain), 11 ratio, 12 / 13 attack / release ms, 14 makeup (a
        // gain), 15 knee (a gain), 16 detection (0 RMS, 1 peak)): LYNX's Crest, Clean style
        if (is ("Compressor", "calf"))
        {
            using namespace dyn::crest;
            const auto dbOf = [] (double gain) { return 20.0 * std::log10 (std::max (gain, 1.0e-6)); };
            const auto lin = [] (double v, double lo, double hi) { return (float) std::clamp ((v - lo) / (hi - lo), 0.0, 1.0); };
            auto slot = makeEffectSlot (EffectKind::crestCompressor);
            auto& p = slot.params;
            p[revision] = 0.0f;
            p[style] = styleValue (Style::clean);
            p[voicing] = 0.0f;
            p[threshold] = lin (dbOf (ladspaPort (c, 0, 10, 0.125)), -60.0, 0.0);
            p[ratio] = ratioValue (std::clamp (ladspaPort (c, 0, 11, 2.0), 1.0, 20.0));
            p[attack] = attackValue (ladspaPort (c, 0, 12, 20.0));
            p[release] = releaseValue (ladspaPort (c, 0, 13, 250.0));
            p[knee] = lin (dbOf (ladspaPort (c, 0, 15, 2.828427125)), 0.0, 72.0);
            p[input] = lin (dbOf (ladspaPort (c, 0, 5, 1.0)), -36.0, 36.0);
            p[output] = lin (dbOf (ladspaPort (c, 0, 14, 2.0)), -36.0, 36.0);
            p[range] = 1.0f;
            p[mix] = 1.0f;
            p[dryGain] = 0.0f;
            slot.title = "Crest";
            note (&FlpImportReport::approximated, "LADSPA Compressor (calf) (approximated by LYNX's Crest compressor, Clean style)");
            return slot;
        }
        return std::nullopt;
    }

    std::optional<EffectSlot> effectSlot (const Element& e, const std::string& title, const std::string& owner)
    {
        (void) owner;
        const auto name = e.attr ("name");
        if (name == "amplifier" || name == "stereomatrix")
        {
            // LYNX's Utility: gain (±24 dB), balance, then the matrix ll, rl, lr, rr (−2…2)
            double ll = 1.0, rl = 0.0, lr = 0.0, rr = 1.0;
            if (name == "amplifier")
            {
                const auto c = e.child ("AmplifierControls");
                const auto vol = model (c, "volume", 100.0) / 100.0, pan = model (c, "pan", 0.0) / 100.0;
                const auto left = model (c, "left", 100.0) / 100.0, right = model (c, "right", 100.0) / 100.0;
                // LMMS's linear balance: the far side falls to 0, the near side stays at 1
                ll = vol * left * (pan > 0.0 ? 1.0 - pan : 1.0);
                rr = vol * right * (pan < 0.0 ? 1.0 + pan : 1.0);
            }
            else
            {
                const auto c = e.child ("stereomatrixcontrols");
                ll = model (c, "l-l", 1.0), lr = model (c, "l-r", 0.0), rl = model (c, "r-l", 0.0), rr = model (c, "r-r", 1.0);
            }
            auto slot = makeEffectSlot (EffectKind::utility);
            auto& p = slot.params;
            const auto lin = [] (double v) { return (float) std::clamp ((v + 2.0) / 4.0, 0.0, 1.0); };
            p[0] = 0.5f; // 0 dB
            p[1] = 0.5f;
            p[2] = lin (ll), p[3] = lin (rl), p[4] = lin (lr), p[5] = lin (rr);
            if (std::max ({ std::abs (ll), std::abs (rl), std::abs (lr), std::abs (rr) }) > 2.0)
                note (&FlpImportReport::partialEffects, "LMMS " + title + " (a gain above +6 dB, cut at the Utility's matrix limit)");
            else
                note (&FlpImportReport::converted, "LMMS " + title + " (as LYNX's Utility)");
            slot.title = title;
            return slot;
        }
        if (name == "ladspaeffect" && title.find ("fastLookaheadLimiter") != std::string::npos)
        {
            // Steve Harris's Fast Lookahead Limiter (LADSPA 1913, in LMMS's own bundle): port 0 input gain (dB, ±20),
            // port 1 limit (dB, −20…0), port 2 release (LMMS saves it in ms) → LYNX's Limiter (gain 0…+24 dB, ceiling
            // −12…0 dB, release 10…1000 ms); a cut of the input gain goes on a Utility in front of it
            const auto c = e.child ("ladspacontrols");
            const auto port = [&] (const char* tag, double fallback) {
                if (! c)
                    return fallback;
                if (c.hasAttr (tag))
                    return numberOf (c.attr (tag), fallback);
                return c.child (tag) ? numberOf (c.child (tag).attr ("data"), fallback) : fallback;
            };
            const auto gain = port ("port00", 0.0), limit = port ("port01", 0.0), releaseMs = port ("port02", 507.0);
            auto slot = makeEffectSlot (EffectKind::limiter);
            slot.params[0] = (float) std::clamp ((limit + 12.0) / 12.0, 0.0, 1.0);
            slot.params[1] = (float) std::clamp (gain / 24.0, 0.0, 1.0);
            slot.params[2] = (float) std::clamp (std::log (std::clamp (releaseMs, 10.0, 1000.0) / 10.0) / std::log (100.0), 0.0, 1.0);
            slot.title = "Limiter";
            if (gain < -1.0e-6)
                preGainDb = std::max (-24.0, gain);
            if (limit < -12.0 || gain > 24.0 || gain < -24.0)
                note (&FlpImportReport::partialEffects, "LADSPA fastLookaheadLimiter (a limit under -12 dB or a gain past 24 dB, cut to LYNX's Limiter range)");
            else
                note (&FlpImportReport::converted, "LADSPA fastLookaheadLimiter (as LYNX's Limiter)");
            return slot;
        }
        if (name == "ladspaeffect")
            if (auto slot = ladspaSlot (e, title))
                return slot;
        if (name == "vsteffect")
        {
            const auto c = e.child ("vsteffectcontrols");
            const auto path = c ? c.attr ("plugin") : std::string();
            if (path.empty())
            {
                note (&FlpImportReport::droppedEffects, "LMMS VST effect without a plugin file");
                return std::nullopt;
            }
            EffectSlot slot;
            slot.kind = EffectKind::plugin;
            slot.plugin.foreign.format = ForeignPlugin::Format::vst2;
            slot.plugin.foreign.path = path;
            auto stem = pathFileName (path);
            if (const auto dot = stem.rfind ('.'); dot != std::string::npos)
                stem.resize (dot);
            slot.plugin.foreign.name = stem;
            slot.plugin.name = stem;
            slot.title = stem;
            note (&FlpImportReport::notReproduced, "VST effect state (" + stem + " opens with its own defaults)");
            return slot;
        }
        if (name == "spectrumanalyzer")
        {
            note (&FlpImportReport::notReproduced, "LMMS Spectrum Analyzer (no sound: left out)");
            return std::nullopt;
        }
        if (name == "peakcontrollereffect")
        {
            note (&FlpImportReport::notReproduced, "LMMS Peak Controller (its links: left out)");
            return std::nullopt;
        }
        note (&FlpImportReport::droppedEffects, "LMMS " + title);
        return std::nullopt;
    }

    // ---- instruments -------------------------------------------------------------------------------------------------
    // the track's sound shaping (eldata): the volume envelope as FL's 17-value envelope record (the 3x Osc snapshot and
    // the Sampler's FL volume envelope take the same record), the filter
    struct Shaping
    {
        bool volumeEnv = false;
        double pdel = 0.0, att = 0.0, hold = 0.5, dec = 0.5, sus = 0.5, rel = 0.1, amt = 0.0;
        bool cutEnv = false, resEnv = false, lfo = false;
        double cutAmt = 0.0, catt = 0.0, chold = 0.5, cdec = 0.5, csus = 0.5, crel = 0.1;
        bool filter = false;
        int ftype = 0;
        double fcut = 14000.0, fres = 0.5;
        // the step-note length LMMS 1.2 gives a note without one: the volume envelope's predelay + attack + hold + decay
        double pahdSeconds() const noexcept
        {
            return lmms::envelopeSeconds (pdel) + lmms::envelopeSeconds (att) + lmms::envelopeSeconds (hold) + lmms::envelopeSeconds (dec * (1.0 - sus));
        }
    };

    Shaping shapingOf (const Element& track)
    {
        Shaping s;
        const auto el = track.child ("eldata");
        if (! el)
            return s;
        const auto sustainOf = [this] (const Element& e) {
            if (e.hasAttr ("sustain") || e.child ("sustain"))
                return model (e, "sustain", 0.5);
            return 1.0 - model (e, "sus", 0.5); // (LMMS before 0.4: the sustain knob was reversed)
        };
        if (const auto v = el.child ("elvol"))
        {
            s.amt = model (v, "amt", 0.0);
            s.volumeEnv = std::floor (s.amt * 1000.0) != 0.0;
            s.pdel = model (v, "pdel", 0.0), s.att = model (v, "att", 0.0), s.hold = model (v, "hold", 0.5);
            s.dec = model (v, "dec", 0.5), s.sus = sustainOf (v), s.rel = model (v, "rel", 0.1);
            s.lfo = s.lfo || std::abs (model (v, "lamt", 0.0)) > 1.0e-6;
        }
        if (const auto c = el.child ("elcut"))
        {
            s.cutAmt = model (c, "amt", 0.0);
            s.cutEnv = std::abs (s.cutAmt) > 1.0e-6;
            s.catt = model (c, "att", 0.0), s.chold = model (c, "hold", 0.5), s.cdec = model (c, "dec", 0.5);
            s.csus = sustainOf (c), s.crel = model (c, "rel", 0.1);
            s.lfo = s.lfo || std::abs (model (c, "lamt", 0.0)) > 1.0e-6;
        }
        if (const auto r = el.child ("elres"))
        {
            s.resEnv = std::abs (model (r, "amt", 0.0)) > 1.0e-6;
            s.lfo = s.lfo || std::abs (model (r, "lamt", 0.0)) > 1.0e-6;
        }
        s.filter = model (el, "fwet", 0.0) > 0.5;
        s.ftype = wholeModel (el, "ftype", 0.0);
        s.fcut = model (el, "fcut", 14000.0);
        s.fres = model (el, "fres", 0.5);
        return s;
    }

    // FL's envelope record (flags, on, delay, attack, hold, decay, sustain 0…128, release, amount, LFO delay / attack /
    // amount / speed / shape, three tensions) for LMMS's linear PAHDSR. `volume`: the record of the volume target.
    static std::array<std::int32_t, 17> flRecord (bool volume, bool on, double pdel, double att, double hold, double decSeconds, double sus,
                                                  double rel, int amount)
    {
        std::array<std::int32_t, 17> r { volume ? 4 : 0, on ? 1 : 0, 100, 20000, 20000, 30000, 50, 20000, 0, 100, 20000, 0, 32950, 0, 0, 0, 0 };
        if (! on)
            return r;
        r[2] = flpexport::envelopeTimeValue (lmms::envelopeSeconds (pdel));
        r[3] = flpexport::envelopeTimeValue (lmms::envelopeSeconds (att));
        r[4] = flpexport::envelopeTimeValue (lmms::envelopeSeconds (hold));
        r[5] = flpexport::envelopeTimeValue (decSeconds);
        // LMMS squares the volume envelope's level before it scales the sound (its sustain s plays at s²; `lmms render`:
        // sustain 0.6 sits 8.8 dB under the peak, round 190tx test t2): FL's sustain gets s²
        r[6] = std::clamp (iround ((volume ? sus * sus : sus) * 128.0), 0, 128);
        r[7] = flpexport::envelopeTimeValue (lmms::envelopeSeconds (rel));
        r[8] = amount;
        return r;
    }

    // LMMS's filter types → FL's channel filter (1 low-pass, 2 band-pass, 3 high-pass, 4 band-stop: the biquads);
    // 0 when LYNX has nothing close (all-pass, the formant filters)
    int flFilterType (int t, bool& exact)
    {
        exact = t == 0 || t == 1 || t == 2 || t == 3 || t == 4;
        switch (t)
        {
            case 0: case 6: case 7: case 8: case 11: case 15: case 16: case 21: return 1;
            case 2: case 3: case 9: case 12: case 17: return 2;
            case 1: case 10: case 13: case 18: return 3;
            case 4: case 19: return 4;
            default: return 0;
        }
    }

    // FL's channel filter cutoff of Mod X for a biquad (REA_rodada4 §3, the .flp export's filterHz) and its inverse
    static double biquadHz (double x) { return ((std::pow (51.0, std::clamp (x, 0.0, 1.0)) - 1.0) * 0.0596 + 0.02) * 44100.0 / 6.283185307179586; }
    static int modXFor (double hz)
    {
        double lo = 0.0, hi = 1.0;
        for (int i = 0; i < 40; ++i)
        {
            const auto mid = 0.5 * (lo + hi);
            (biquadHz (mid) < hz ? lo : hi) = mid;
        }
        return std::clamp (iround (0.5 * (lo + hi) * 256.0), 0, 256);
    }
    // the biquads' Q = (51^(0.625·r) − 1)·0.4 + 0.1, r = Mod Y / 256
    static int modYFor (double q)
    {
        if (q <= 0.1)
            return 0;
        const auto r = std::log ((q - 0.1) / 0.4 + 1.0) / std::log (51.0) / 0.625;
        return std::clamp (iround (r * 256.0), 0, 256);
    }

    void shapingReport (const Shaping& s, const std::string& kind)
    {
        if (s.volumeEnv && std::abs (s.amt - 1.0) > 1.0e-3)
            note (&FlpImportReport::approximated, kind + ": volume envelope with a modulation amount other than 100 %");
        if (s.resEnv)
            note (&FlpImportReport::notReproduced, kind + ": resonance envelope");
        if (s.lfo)
            note (&FlpImportReport::notReproduced, kind + ": envelope LFOs");
    }

    void tripleOscillator (const Element& o, const Shaping& sh, ChannelDef& c, double& levelGain)
    {
        auto state = flpexport::defaultThreeOscState();
        if (state.empty() || ! threeOscStateUsable (state))
        {
            note (&FlpImportReport::notReproduced, "LMMS TripleOscillator (3x Osc unavailable: an empty Sampler)");
            return;
        }
        // LMMS's waves: sine, triangle, saw, square, Moog saw, exponential, white noise, user wave; 3x Osc's shapes:
        // sine 0, triangle 1, square 2, saw 3, rounded saw 4, noise 5, custom 6
        static constexpr int shapes[] = { 0, 1, 3, 2, 3, 4, 5, 6 };
        double vol[3] {};
        bool approx = false, custom = false;
        for (int k = 0; k < 3; ++k)
        {
            const auto s = std::to_string (k);
            vol[k] = std::max (0.0, model (o, ("vol" + s).c_str(), 33.0)) / 100.0;
            const auto wave = std::clamp (wholeModel (o, ("wavetype" + s).c_str(), 0.0), 0, 7);
            approx = approx || wave == 4 || wave == 5;
            int shape = shapes[wave];
            if (wave == 7)
            {
                const auto path = resolveSample (o.attr ("userwavefile" + s), c.name + " (TripleOscillator user wave)");
                if (! path.empty() && c.samplePath.empty())
                    c.samplePath = path, custom = true;
                else
                    shape = 3, approx = true;
            }
            const auto coarse = wholeModel (o, ("coarse" + s).c_str(), 0.0);
            const auto fineL = model (o, ("finel" + s).c_str(), 0.0), fineR = model (o, ("finer" + s).c_str(), 0.0);
            const auto stereoPhase = model (o, ("stphdetun" + s).c_str(), 0.0);
            // FL's left oscillator plays coarse + fine, the right one adds the stereo detune; LMMS's right channel starts
            // its phase stphdetun° behind the left one (FL: the right phase p / 128 cycle ahead)
            auto stp = -stereoPhase / 360.0 * 128.0;
            stp = std::fmod (stp, 128.0);
            if (stp < -64.0)
                stp += 128.0;
            if (stp > 64.0)
                stp -= 128.0;
            const auto det = fineR - fineL;
            approx = approx || std::abs (det) > 50.0 || std::abs (coarse) > 24;
            threeOscSetParam (state, 7 * k + 0, iround (model (o, ("pan" + s).c_str(), 0.0) / 100.0 * 64.0));
            threeOscSetParam (state, 7 * k + 1, shape);
            threeOscSetParam (state, 7 * k + 2, coarse);
            threeOscSetParam (state, 7 * k + 3, iround (fineL));
            threeOscSetParam (state, 7 * k + 4, iround (stp));
            threeOscSetParam (state, 7 * k + 5, iround (det));
        }
        // LMMS's modulation: osc 1 with osc 2 (modalgo1), osc 2 with osc 3 (modalgo2): 0 PM, 1 AM, 2 mix, 3 sync, 4 FM.
        // Under PM, sync and FM the modulating oscillator is not heard (only its effect on the other), so its level is
        // left out; osc 1 · (osc 2 + osc 3) (AM at the top) keeps osc 1 alone
        const auto algo1 = wholeModel (o, "modalgo1", 2.0), algo2 = wholeModel (o, "modalgo2", 2.0);
        if (algo1 != 2)
            vol[1] = vol[2] = 0.0;
        else if (algo2 != 2 && algo2 != 1)
            vol[2] = 0.0;
        // the levels: FL's mix knobs share one unit between the oscillators (osc 3 g3, osc 2 (1 − g3)·m2, osc 1 the rest);
        // LMMS's are absolute: the shares are LMMS's proportions and their sum goes to the channel level
        const auto total = vol[0] + vol[1] + vol[2];
        const auto am = algo1 == 2 && algo2 == 1;
        if (am)
        {
            // FL's AM: osc 3 modulates the amplitude of osc 1 + 2 at depth g3; LMMS's osc 2 · osc 3 at full depth
            threeOscSetParam (state, 24, 1);
            threeOscSetParam (state, 13, 128);
            const auto t = vol[0] + vol[1];
            threeOscSetParam (state, 6, t > 0.0 ? iround (128.0 * vol[1] / t) : 0);
            levelGain *= t;
            note (&FlpImportReport::approximated, "LMMS TripleOscillator: amplitude modulation (3x Osc's osc 3 AM)");
        }
        else
        {
            threeOscSetParam (state, 13, total > 0.0 ? iround (128.0 * vol[2] / total) : 0);
            threeOscSetParam (state, 6, vol[0] + vol[1] > 0.0 ? iround (128.0 * vol[1] / (vol[0] + vol[1])) : 0);
            levelGain *= total;
            if (algo1 != 2 || algo2 != 2)
                note (&FlpImportReport::approximated, "LMMS TripleOscillator: phase / amplitude / sync / frequency modulation (the carrier plays without it)");
        }
        threeOscSetParam (state, 20, 0); // LMMS starts every note at its phase offset: no random phase
        if (approx)
            note (&FlpImportReport::approximated, "LMMS TripleOscillator: Moog saw, exponential or missing user wave, wide detune");
        // the track's sound shaping → 3x Osc's channel snapshot (0x60: five records of 17 values, cutoff 0x15c, res 0x160,
        // type 0x168 after it)
        if (state.size() >= 0x60 + 0x16c)
        {
            auto put = [&state] (std::size_t at, std::int32_t v) { std::memcpy (state.data() + at, &v, 4); };
            if (sh.volumeEnv)
            {
                const auto r = flRecord (true, true, sh.pdel, sh.att, sh.hold, lmms::envelopeSeconds (sh.dec * (1.0 - sh.sus)), sh.sus, sh.rel, 0);
                std::memcpy (state.data() + 0x60 + 0x44, r.data(), sizeof (r));
            }
            if (sh.filter)
            {
                bool exact = true;
                const auto type = flFilterType (sh.ftype, exact);
                if (type > 0)
                {
                    put (0x60 + 0x168, type);
                    put (0x60 + 0x15c, modXFor (sh.fcut));
                    put (0x60 + 0x160, modYFor (sh.fres));
                    if (! exact)
                        note (&FlpImportReport::approximated, "LMMS filter type played by 3x Osc's nearest biquad");
                    if (sh.cutEnv)
                    {
                        // LMMS's cutoff envelope adds amount · |amount| · 6000 Hz at its top (lmms::cutoffPeakHz): Mod X's
                        // record gets the distance from the cutoff's Mod X to that frequency's (FL's amount: 128 = the whole
                        // Mod X range)
                        const auto from = modXFor (sh.fcut), to = modXFor (lmms::cutoffPeakHz (sh.fcut, sh.cutAmt));
                        const auto r = flRecord (false, true, 0.0, sh.catt, sh.chold, lmms::envelopeSeconds (sh.cdec * (1.0 - sh.csus)), sh.csus, sh.crel,
                                                 std::clamp (iround ((to - from) / 2.0), -128, 128));
                        std::memcpy (state.data() + 0x60 + 2 * 0x44, r.data(), sizeof (r));
                        note (&FlpImportReport::approximated, "LMMS TripleOscillator: cutoff envelope (3x Osc's Mod X envelope)");
                    }
                }
                else
                    note (&FlpImportReport::notReproduced, "LMMS filter type without a LYNX counterpart (all-pass / formant: left out)");
            }
            else if (sh.cutEnv)
                note (&FlpImportReport::notReproduced, "LMMS cutoff envelope with the filter off");
        }
        shapingReport (sh, "LMMS TripleOscillator");
        c.instrument = InstrumentKind::threeosc;
        c.pluginState = std::move (state);
        c.modelParams = { 96.0f };
        if (! custom)
            c.samplePath.clear();
        note (&FlpImportReport::converted, "LMMS TripleOscillator (as 3x Osc)");
    }

    // AudioFileProcessor → the Sampler (FL's velocity law, so a note's volume plays as on the other channels)
    double afpOneShotSeconds = 0.0;
    void audioFileProcessor (const Element& a, const Shaping& sh, ChannelDef& c, double& levelGain, int baseNote, bool& stepFull)
    {
        c.instrument = InstrumentKind::sampler;
        auto& s = c.sampler;
        s.flVelocityLaw = true;
        const auto src = a.attr ("src");
        if (src.empty())
        {
            if (! a.attr ("sampledata").empty())
                note (&FlpImportReport::notReproduced, "LMMS AudioFileProcessor with a sample stored in the project (left out)");
        }
        else if (endsWith (lower (src), ".ds"))
            note (&FlpImportReport::notReproduced, "LMMS DrumSynth patch (.ds) as a sample (not rendered: the channel is silent)");
        else
            c.samplePath = resolveSample (src, c.name);
        const auto sframe = std::clamp (model (a, "sframe", 0.0), 0.0, 1.0), eframe = std::clamp (model (a, "eframe", 1.0), 0.0, 1.0);
        s.reverse = model (a, "reversed", 0.0) > 0.5;
        s.regionStart = (float) std::min (sframe, eframe);
        s.regionEnd = (float) std::max (sframe, eframe);
        if (s.regionEnd <= s.regionStart)
            s.regionStart = 0.0f, s.regionEnd = 1.0f;
        const auto amp = std::max (0.0, model (a, "amp", 100.0)) / 100.0;
        // the amplification: the Sampler's Gain knob up to ±24 dB, the rest on the channel level
        if (amp <= 0.0)
            levelGain = 0.0;
        else
        {
            const auto db = 20.0 * std::log10 (amp);
            s.gainDb = (float) std::clamp (db, -24.0, 24.0);
            if (db > 24.0)
                levelGain *= std::pow (10.0, (db - 24.0) / 20.0);
        }
        const auto loop = wholeModel (a, "looped", 0.0);
        if (loop > 0)
        {
            const auto lframe = std::clamp (model (a, "lframe", 0.0), 0.0, 1.0);
            const auto frames = c.samplePath.empty() || ! options.common.sampleFrames ? 0 : options.common.sampleFrames (c.samplePath);
            if (frames > 0)
            {
                s.useLoopPoints = true;
                s.loopStart = (std::int64_t) std::llround (std::max (lframe, (double) s.regionStart) * (double) (frames - 1));
                s.loopEnd = (std::int64_t) std::llround ((double) s.regionEnd * (double) (frames - 1));
                if (s.loopEnd <= s.loopStart)
                    s.loopStart = s.loopEnd = -1;
            }
            if (loop == 2)
                note (&FlpImportReport::approximated, "LMMS AudioFileProcessor ping-pong loop (plays forward)");
            if (frames <= 0)
                note (&FlpImportReport::notReproduced, "LMMS AudioFileProcessor loop (the sample's length is not known)");
        }
        if (model (a, "stutter", 0.0) > 0.5)
            note (&FlpImportReport::notReproduced, "LMMS AudioFileProcessor: continue the sample across notes (stutter)");
        // AFP plays the sample at its own pitch on the track's base note: LMMS key `base` = MIDI 69 → the Sampler's root
        // C5 (60) is 9 semitones below
        (void) baseNote;
        s.pitch = -9.0f;
        // the volume envelope: FL's record (the Sampler runs FL's envelope with its delay, hold and stepping) or, off, a
        // note that ends at its note-off with LMMS's short fade (128 frames)
        if (sh.volumeEnv)
        {
            const auto r = flRecord (true, true, sh.pdel, sh.att, sh.hold, lmms::envelopeSeconds (sh.dec * (1.0 - sh.sus)), sh.sus, sh.rel, 0);
            s.flVolumeEnvelope.assign (r.begin(), r.end());
            s.flVolumeEnvelope.push_back (96);
        }
        else
            s.release = 128.0f / 44100.0f;
        if (sh.filter)
        {
            bool exact = true;
            const auto type = flFilterType (sh.ftype, exact);
            if (type > 0)
            {
                s.filterType = type - 1; // LYNX's 0 LP, 1 BP, 2 HP, 3 BS
                s.cutoff = (float) std::clamp (sh.fcut, 20.0, 20000.0);
                const auto q = std::max (0.05, sh.fres);
                s.resonance = (float) std::clamp ((2.0 - 1.0 / q) / 1.9, 0.0, 1.0);
                if (! exact)
                    note (&FlpImportReport::approximated, "LMMS filter type played by the Sampler's nearest filter");
                if (sh.cutEnv)
                {
                    // (LYNX's octaves: from the cutoff to LMMS's top, lmms::cutoffPeakHz)
                    s.filterEnv.amount = (float) std::log2 (lmms::cutoffPeakHz (sh.fcut, sh.cutAmt) / std::clamp (sh.fcut, 20.0, 20000.0));
                    s.filterEnv.attack = (float) lmms::envelopeSeconds (sh.catt);
                    s.filterEnv.hold = (float) lmms::envelopeSeconds (sh.chold);
                    s.filterEnv.decay = (float) lmms::envelopeSeconds (sh.cdec * (1.0 - sh.csus));
                    s.filterEnv.sustain = (float) sh.csus;
                    s.filterEnv.release = (float) lmms::envelopeSeconds (sh.crel);
                    note (&FlpImportReport::approximated, "LMMS AudioFileProcessor: cutoff envelope");
                }
            }
            else
                note (&FlpImportReport::notReproduced, "LMMS filter type without a LYNX counterpart (all-pass / formant: left out)");
        }
        shapingReport (sh, "LMMS AudioFileProcessor");
        // a step note (no length) plays the sample to its end in 1.3; in 1.2 for the envelope's PAHD time
        stepFull = v13 && fileVersion >= 27;
        afpOneShotSeconds = secondsOfSample (c.samplePath) * std::max (0.0, (double) (s.regionEnd - s.regionStart));
        if (! c.samplePath.empty())
            note (&FlpImportReport::converted, "LMMS AudioFileProcessor (as the Sampler)");
    }

    void kicker (const Element& k, ChannelDef& c, double& levelGain, std::vector<int>& keys, int baseNote)
    {
        c.instrument = InstrumentKind::kick;
        const auto start = model (k, "startfreq", 150.0), end = model (k, "endfreq", 40.0);
        const auto lengthMs = model (k, "decay", 440.0), env = std::max (0.01, model (k, "env", 0.163)), slope = std::max (0.001, model (k, "slope", 0.06));
        const auto startNote = model (k, "startnote", 1.0) > 0.5, endNote = model (k, "endnote", 0.0) > 0.5;
        // "start / end from note": the frequency of the channel's most used key (LYNX's Kick has one pitch)
        double noteHz = 0.0;
        if (startNote || endNote)
        {
            std::map<int, int> count;
            for (const auto key : keys)
                ++count[key];
            int best = baseNote, most = -1;
            for (const auto& [key, n] : count)
                if (n > most)
                    best = key, most = n;
            noteHz = 440.0 * std::pow (2.0, (best - baseNote) / 12.0);
            if (count.size() > 1)
                note (&FlpImportReport::approximated, "LMMS Kicker \"from note\" with several keys (LYNX's Kick plays one pitch)");
        }
        const auto maxHz = startNote ? noteHz : start, minHz = endNote ? noteHz : end;
        // LMMS's sweep f = end + (start − end)(1 − (t / L)^slope) and level 1 − (t / L)^env; LYNX's Kick falls 60 dB in its
        // decay times, exponentially. Round 191h-B (audit G-lmms 4e2063): its max / min / freq decay and amp decay fitted to
        // LMMS's curves over the first 400 ms (lmms::kickerOnKick; LMMS 1.2.2's 58 bundled Kickers: the sweep 658 → 125 cents
        // RMS, the level 6.9 → 3.7 dB RMS against round 190tx's match where LMMS's curves have fallen 20 dB)
        const auto fit = lmms::kickerOnKick (maxHz, minHz, lengthMs, env, slope, startNote && endNote);
        lynxdrums::setValue (c, lynxdrums::param::maxFreq, (float) fit.maxHz);
        lynxdrums::setValue (c, lynxdrums::param::minFreq, (float) fit.minHz);
        lynxdrums::setValue (c, lynxdrums::param::pitchDecay, (float) fit.pitchDecayMs);
        lynxdrums::setValue (c, lynxdrums::param::ampDecay, (float) fit.ampDecayMs);
        note (&FlpImportReport::approximated, "LMMS Kicker's power-law sweep and level (LYNX Kick's exponential ones fitted over the first 400 ms)");
        // LMMS's Kicker runs its sine through a soft clipper (Distortion 0.8 by default): 3 dB below LYNX's clean sweep at
        // the same settings (`lmms render` vs LYNX, round 190tx test t6)
        lynxdrums::setValue (c, lynxdrums::param::level, 70.0f);
        (void) levelGain;
        if (model (k, "dist", 0.8) > 1.0 || model (k, "distend", 0.8) > 1.0 || model (k, "noise", 0.0) > 0.0 || model (k, "click", 0.4) > 0.0)
            note (&FlpImportReport::approximated, "LMMS Kicker: distortion, noise and click (LYNX's Kick: a clean sweep)");
        note (&FlpImportReport::converted, "LMMS Kicker (as LYNX Kick)");
    }

    void sf2Player (const Element& p, ChannelDef& c)
    {
        const auto path = resolveSample (p.attr ("src"), c.name + " (Sf2 Player)");
        const auto name = c.name;
        const auto bank = wholeModel (p, "bank", 0.0), patch = wholeModel (p, "patch", 0.0);
        auto made = sf::makeChannel (path, std::max (0, bank), std::clamp (patch, 0, 127));
        made.name = name;
        made.volume = c.volume;
        made.pan = c.pan;
        made.mixerTrack = c.mixerTrack;
        made.muted = c.muted;
        made.misc = c.misc;
        c = std::move (made);
        if (model (p, "reverbOn", 0.0) > 0.5 || model (p, "chorusOn", 0.0) > 0.5)
            note (&FlpImportReport::notReproduced, "LMMS Sf2 Player reverb / chorus");
        if (std::abs (model (p, "gain", 1.0) - 1.0) > 1.0e-3)
            note (&FlpImportReport::approximated, "LMMS Sf2 Player gain");
        note (&FlpImportReport::converted, "LMMS Sf2 Player (as LYNX Soundfont)");
    }

    void vestige (const Element& v, ChannelDef& c)
    {
        const auto path = v ? v.attr ("plugin") : std::string();
        if (path.empty())
        {
            note (&FlpImportReport::notReproduced, "LMMS VeSTige without a plugin (an empty Sampler)");
            return;
        }
        auto stem = pathFileName (path);
        if (const auto dot = stem.rfind ('.'); dot != std::string::npos)
            stem.resize (dot);
        c.instrument = InstrumentKind::plugin;
        c.plugin.foreign.format = ForeignPlugin::Format::vst2;
        c.plugin.foreign.path = path;
        c.plugin.foreign.name = stem;
        c.plugin.name = stem;
        note (&FlpImportReport::notReproduced, "VST instrument state (" + stem + " opens with its own defaults)");
    }

    // ---- notes and patterns -------------------------------------------------------------------------------------------
    struct ChannelInfo
    {
        int index = -1;
        int baseNote = 57;
        int keyShift = 0;      // the track's pitch knob, whole semitones (into the keys)
        float cents = 0.0f;    // and the rest (the notes' fine pitch)
        bool flLaw = true;     // velocity under FL's Init.Vol law (else linear)
        bool afp = false, stepFull = false;
        double stepSeconds = 0.0; // a step note's length in seconds (0: one step)
        int stackOctaves = 1;     // LMMS's chord stacking with its "octave" chord: the note on this many octaves
    };

    std::vector<Note> notesOf (const Element& clip, const ChannelInfo& ch, std::int64_t clipLen, bool& detune)
    {
        std::vector<Note> out;
        for (const auto& n : clip.children ("note"))
        {
            Note x;
            x.channel = ch.index;
            x.start = ticks (std::max (0.0, numberOf (n.attr ("pos"), 0.0)));
            const auto len = numberOf (n.attr ("len"), 48.0);
            const auto step = len <= 0.0 || n.attr ("type") == "1";
            if (step)
            {
                // a step note: 1.2 plays it for the volume envelope's predelay + attack + hold + decay, 1.3's
                // AudioFileProcessor to the sample's end (the seconds at the song's start tempo)
                const auto seconds = ch.stepSeconds;
                x.length = seconds > 0.0 ? std::max<std::int64_t> (1, (std::int64_t) std::llround (seconds * song.bpm / 60.0 * ppq)) : ticksPerStep;
            }
            else
                x.length = std::max<std::int64_t> (1, ticks (len));
            const auto key = lmms::midiKey (wholeOf (n.attr ("key"), 57.0), ch.baseNote) + ch.keyShift;
            x.key = std::clamp (key, 0, 127);
            const auto vol = std::max (0.0, numberOf (n.attr ("vol"), 100.0));
            x.velocity = ch.flLaw ? lmms::flLawVelocity (vol) : (float) std::clamp (vol / 100.0, 0.0, 1.0);
            x.pan = (float) std::clamp (numberOf (n.attr ("pan"), 0.0) / 100.0, -1.0, 1.0);
            x.finePitch = ch.cents;
            detune = detune || (bool) n.child ("detuning");
            if (clipLen > 0 && x.start >= clipLen)
                continue; // (past the clip's end: LMMS never plays it)
            out.push_back (x);
            // the "octave" chord of LMMS's chord stacking: the same note on the octaves above, up to its range
            for (int o = 1; o < ch.stackOctaves && x.key + 12 * o <= 127; ++o)
            {
                auto up = x;
                up.key = x.key + 12 * o;
                out.push_back (up);
            }
        }
        return out;
    }

    std::string contentKey (const std::vector<Note>& notes, std::int64_t length)
    {
        std::string k = std::to_string (length) + "|";
        for (const auto& n : notes)
            k += std::to_string (n.channel) + "," + std::to_string (n.start) + "," + std::to_string (n.length) + "," + std::to_string (n.key) + ","
                 + std::to_string ((int) std::lround (n.velocity * 10000.0f)) + "," + std::to_string ((int) std::lround (n.pan * 1000.0f)) + ";";
        return k;
    }

    int patternFor (std::vector<Note> notes, std::int64_t length, const std::string& name)
    {
        std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
        const auto key = contentKey (notes, length);
        if (const auto it = patternOfContent.find (key); it != patternOfContent.end())
            return it->second;
        Pattern p;
        p.name = name;
        p.lengthTicks = length;
        for (auto& n : notes)
            p.notes.push_back (n);
        p.sortNotes();
        song.patterns.push_back (std::move (p));
        const auto index = (int) song.patterns.size() - 1;
        patternOfContent[key] = index;
        return index;
    }

    // ---- tracks -------------------------------------------------------------------------------------------------------
    // the channel of an instrument track (Song Editor or Beat/Bassline); `row` = its Playlist row (−1: a B/B channel)
    ChannelInfo instrumentChannel (const Element& track, const Element& it, int row)
    {
        ChannelInfo ch;
        ChannelDef c;
        c.name = track.attr ("name");
        if (c.name.empty())
            c.name = "Instrument " + std::to_string (song.channels.size() + 1);
        const auto index = (int) song.channels.size();
        const auto mixAttr = it.hasAttr ("mixch") || it.child ("mixch") ? "mixch" : "fxch";
        auto mix = wholeModel (it, mixAttr, 0.0);
        if (mix < 0 || mix > insertCount)
        {
            note (&FlpImportReport::approximated, "Instrument track on a missing mixer channel (plays to the Master)");
            mix = 0;
        }
        Target volT { { AutomationTargetKind::channelAdjust, index, 0, leveladjust::volume }, Law::trackVolume, "Volume" };
        Target panT { { AutomationTargetKind::channelPan, index, 0, 0 }, Law::pan, "Panning" };
        Target pitchT { { AutomationTargetKind::channelParam, index, 0, channelPitchParam }, Law::pitchCents, "Pitch" };
        auto levelGain = std::max (0.0, model (it, "vol", 100.0, &volT)) / 100.0;
        const auto trackGain = levelGain;
        c.pan = (float) std::clamp (model (it, "pan", 0.0, &panT) / 100.0, -1.0, 1.0);
        const auto pitch = model (it, "pitch", 0.0, &pitchT);
        ch.baseNote = wholeModel (it, "basenote", v13 && fileVersion >= 20 ? 69.0 : 57.0, nullptr, c.name + " base note");
        ch.keyShift = iround (pitch / 100.0);
        ch.cents = (float) (pitch - 100.0 * ch.keyShift);
        if (model (it, "usemasterpitch", 1.0) < 0.5 && std::abs (song.masterPitch) > 1.0e-3)
            note (&FlpImportReport::approximated, "Instrument track that ignores the master pitch (LYNX shifts every channel)");
        c.muted = model (track, "muted", 0.0) > 0.5;
        if (model (track, "solo", 0.0) > 0.5)
            note (&FlpImportReport::notReproduced, "Track solo");
        ch.index = index;

        // the instrument
        const auto ins = it.child ("instrument");
        const auto insName = ins ? ins.attr ("name") : std::string();
        const auto body = ins ? ins.child (insName) : Element();
        const auto sh = shapingOf (it);
        // the keys this track plays (Kicker's "from note"), from every clip of the track
        std::vector<int> keys;
        for (const auto* clipTag : { "pattern", "midiclip" })
            for (const auto& clip : track.children (clipTag))
                for (const auto& n : clip.children ("note"))
                    keys.push_back (wholeOf (n.attr ("key"), 57.0) + ch.keyShift);
        c.instrument = InstrumentKind::sampler; // the placeholder: an empty Sampler
        if (insName == "tripleoscillator" && body)
        {
            tripleOscillator (body, sh, c, levelGain);
            if (c.instrument == InstrumentKind::threeosc)
            {
                // 3x Osc sounds key k an octave above MIDI's k (its C5 = MIDI 60 plays 523 Hz) and at half LMMS's level
                // (one oscillator at 100 %: −6.0 dB; `lmms render` vs LYNX, round 190tx test t1)
                ch.keyShift -= 12;
                levelGain *= 2.0;
            }
        }
        else if (insName == "audiofileprocessor" && body)
        {
            audioFileProcessor (body, sh, c, levelGain, ch.baseNote, ch.stepFull);
            ch.afp = true;
        }
        else if (insName == "kicker" && body)
        {
            kicker (body, c, levelGain, keys, ch.baseNote);
            ch.flLaw = false;
        }
        else if (insName == "sf2player" && body)
        {
            sf2Player (body, c);
            ch.flLaw = false;
        }
        else if (insName == "vestige")
        {
            vestige (body, c);
            ch.flLaw = false;
            // LMMS before 1.3's note-range change sent a VST key k as MIDI k: an octave under the other instruments
            // (1.3's upgrade moves the base note, not these notes, so the project sounds as it did)
            if (! (v13 && fileVersion >= 20))
                ch.keyShift -= 12;
        }
        else
        {
            note (&FlpImportReport::notReproduced, "LMMS " + instrumentTitle (insName.empty() ? std::string ("instrument") : insName)
                                                       + " (no LYNX counterpart: an empty Sampler channel in its place)");
            c.name += " (" + instrumentTitle (insName) + ")";
        }
        // the arpeggiator → the channel's arpeggiator: direction (up, down, up and down, down and up, random), range in
        // octaves, step time (ms at the song's tempo), gate; its "octave" chord arpeggiates the held notes
        if (const auto arp = it.child ("arpeggiator"); model (arp, "arp-enabled", 0.0) > 0.5)
        {
            static constexpr int directions[] = { 1, 2, 3, 3, 4 };
            const auto dir = std::clamp (wholeModel (arp, "arpdir", 0.0), 0, 4);
            c.arp.direction = directions[dir];
            const auto range = wholeModel (arp, "arprange", 1.0);
            c.arp.range = std::clamp (range, 1, 4);
            c.arp.stepBeats = (float) std::clamp (model (arp, "arptime", 200.0) / 1000.0 * song.bpm / 60.0, 1.0 / 192.0, 4.0);
            c.arp.gate = (float) std::clamp (model (arp, "arpgate", 100.0) / 100.0, 0.05, 128.0 / 48.0);
            note (&FlpImportReport::converted, "LMMS arpeggiator (the channel's arpeggiator)");
            if (dir == 3 || range > 4 || wholeModel (arp, "arp", 0.0) != 0 || wholeModel (arp, "arpmode", 0.0) != 0
                || model (arp, "syncmode", 0.0) > 0.5)
                note (&FlpImportReport::approximated, "LMMS arpeggiator: down-and-up, a range past 4 octaves, a chord, free / sync mode or tempo-synced time");
        }
        if (const auto chord = it.child ("chordcreator"); model (chord, "chord-enabled", 0.0) > 0.5)
        {
            if (wholeModel (chord, "chord", 0.0) == 0)
                ch.stackOctaves = std::clamp (wholeModel (chord, "chordrange", 1.0), 1, 9);
            else
                note (&FlpImportReport::notReproduced, "LMMS chord stacking with a chord (only its octave stacking is converted)");
        }
        if (body)
            collectUnmapped (body, "LMMS " + instrumentTitle (insName));
        collectUnmapped (it, c.name);

        // a step note's length: AudioFileProcessor in 1.3 the whole sample, else the envelope's PAHD time (1.2)
        ch.stepSeconds = ch.afp && ch.stepFull && afpOneShotSeconds > 0.0 ? afpOneShotSeconds : sh.pahdSeconds();
        if (c.instrument == InstrumentKind::sampler && c.sampler.flVolumeEnvelope.empty() && ch.afp)
            c.sampler.release = (float) (128.0 / 44100.0);

        // the level: up to unity on the channel volume, above it on the Levels adjustment (to 1200 %); an automation clip
        // of the track volume keeps the instrument's own factor
        if (trackGain > 0.0)
            for (auto& [id, t] : targets)
                if (t.law == Law::trackVolume && t.target.index == index)
                    t.scale = levelGain / trackGain;
        c.volume = 1.0f;
        c.misc.levels.volume = lmms::levelMultiplier (levelGain);
        if (levelGain > 12.0)
            note (&FlpImportReport::approximated, "Track volume above +21.6 dB (LYNX's channel levels)");

        // its own effects: an insert of its own in front of its mixer channel
        const auto chain = it.child ("fxchain");
        bool effects = false;
        if (chain && model (chain, "enabled", 1.0) > 0.5)
            effects = ! chain.children ("effect").empty();
        else if (chain && ! chain.children ("effect").empty())
            note (&FlpImportReport::notReproduced, "Effects of a switched-off instrument effect chain (left out)");
        if (effects && (int) song.mixer.size() < maxMixerTracks)
        {
            MixerTrack m;
            m.name = c.name;
            song.mixer.push_back (std::move (m));
            const auto own = (int) song.mixer.size() - 1;
            if (mix > 0)
            {
                song.mixer[(std::size_t) own].toMaster = false;
                song.mixer[(std::size_t) own].sends.push_back ({ mix, 1.0f });
            }
            readEffects (chain, own, c.name);
            c.mixerTrack = own;
        }
        else
            c.mixerTrack = mix;
        if (row >= 0)
        {
            auto& r = song.playlistTracks[(std::size_t) row];
            r.mode = PlaylistTrackMode::instrument;
            r.channel = index;
            r.mixerTrack = c.mixerTrack > 0 ? c.mixerTrack : -1;
        }
        song.channels.push_back (std::move (c));
        ++info.channels;
        return ch;
    }

    void readInstrumentTrack (const Element& track, int row)
    {
        const auto it = track.child ("instrumenttrack");
        if (! it)
            return;
        ++info.instrumentTracks;
        const auto ch = instrumentChannel (track, it, row);
        bool detune = false;
        for (const auto* clipTag : { "pattern", "midiclip" })
            for (const auto& clip : track.children (clipTag))
            {
                const auto pos = numberOf (clip.attr ("pos"), 0.0);
                if (pos < 0.0)
                    continue;
                auto lenLmms = numberOf (clip.attr ("len"), 0.0);
                if (lenLmms <= 0.0)
                    lenLmms = (double) barTicksLmms();
                const auto len = ticks (lenLmms);
                auto notes = notesOf (clip, ch, len, detune);
                if (notes.empty() && clip.children ("note").empty() && model (clip, "muted", 0.0) < 0.5)
                    continue; // (an empty clip: nothing to place)
                Clip c;
                c.kind = ClipKind::pattern;
                const auto name = clip.attr ("name").empty() ? track.attr ("name") : clip.attr ("name");
                c.pattern = patternFor (std::move (notes), len, name);
                c.track = row;
                c.start = ticks (pos);
                c.length = len;
                c.muted = model (clip, "muted", 0.0) > 0.5;
                song.playlist.push_back (c);
                ++info.clips;
            }
        if (detune)
            note (&FlpImportReport::notReproduced, "Note pitch bends (detuning curves)");
    }

    // the Beat/Bassline editor (Pattern editor): its tracks' channels, and one pattern per Beat/Bassline track
    std::vector<int> bbPattern;        // B/B index → LYNX pattern (−1 = empty)
    std::vector<std::int64_t> bbLength; // B/B index → length in LYNX ticks
    bool bbRead = false;

    void readBeatContainer (const Element& container, const std::vector<std::string>& bbNames)
    {
        bbRead = true;
        const auto count = bbNames.size();
        bbPattern.assign (count, -1);
        bbLength.assign (count, ticks ((double) barTicksLmms()));
        std::vector<std::vector<Note>> notes (count);
        std::vector<std::int64_t> lengthLmms (count, barTicksLmms());
        bool detune = false;
        for (const auto& t : container.children ("track"))
        {
            const auto type = wholeOf (t.attr ("type"), 0.0);
            if (type != 0)
            {
                if (type == 5 || type == 6)
                    note (&FlpImportReport::notReproduced, "Automation inside the Beat/Bassline editor");
                else
                    note (&FlpImportReport::notReproduced, "A Beat/Bassline editor track that is not an instrument track");
                continue;
            }
            const auto it = t.child ("instrumenttrack");
            if (! it)
                continue;
            const auto ch = instrumentChannel (t, it, -1);
            ++info.instrumentTracks;
            // the k-th clip of the track (in the file's order) is its part of Beat/Bassline k
            std::vector<Element> clips = t.children ("pattern");
            if (clips.empty())
                clips = t.children ("midiclip");
            for (std::size_t k = 0; k < clips.size() && k < count; ++k)
            {
                const auto& clip = clips[k];
                auto len = (std::int64_t) std::clamp (numberOf (clip.attr ("len"), 0.0), -1.0e12, 1.0e12);
                lengthLmms[k] = std::max (lengthLmms[k], len);
                if (model (clip, "muted", 0.0) > 0.5)
                    continue;
                for (auto& n : notesOf (clip, ch, 0, detune))
                    notes[k].push_back (n);
            }
        }
        if (detune)
            note (&FlpImportReport::notReproduced, "Note pitch bends (detuning curves)");
        const auto bar = barTicksLmms();
        for (std::size_t k = 0; k < count; ++k)
        {
            // LMMS's length of a Beat/Bassline: its longest clip, in whole bars
            const auto bars = std::max<std::int64_t> (1, (lengthLmms[k] + bar - 1) / bar);
            bbLength[k] = ticks ((double) (bars * bar));
            if (notes[k].empty())
                continue;
            bbPattern[k] = patternFor (std::move (notes[k]), bbLength[k], bbNames[k]);
        }
    }

    void readBeatTrack (const Element& track, int row, int bbIndex)
    {
        ++info.patternTracks;
        if (bbIndex < 0 || bbIndex >= (int) bbPattern.size())
            return;
        const auto pattern = bbPattern[(std::size_t) bbIndex];
        const auto length = bbLength[(std::size_t) bbIndex];
        if (model (track, "muted", 0.0) > 0.5)
            song.playlistTracks[(std::size_t) row].muted = true;
        if (pattern < 0 || length <= 0)
            return;
        for (const auto* clipTag : { "bbtco", "patternclip" })
            for (const auto& clip : track.children (clipTag))
            {
                const auto pos = numberOf (clip.attr ("pos"), 0.0);
                auto len = ticks (std::clamp (numberOf (clip.attr ("len"), 0.0), 0.0, 1.0e12));
                if (pos < 0.0 || len <= 0)
                    continue;
                // round 190wx (G-3): a B/B clip's length came from the file unchecked; len = 1e12 pushed about 1e10
                // playlist clips until the RAM ran out. 4096 repeats per clip (about 1000 bars of a 1-bar B/B)
                if (len / length > 4096)
                {
                    len = length * 4096;
                    note (&FlpImportReport::approximated, "Beat/Bassline clip longer than 4096 repeats (shortened)");
                }
                const auto muted = model (clip, "muted", 0.0) > 0.5;
                // the Beat/Bassline repeats over the clip at its own length
                for (std::int64_t at = 0; at < len; at += length)
                {
                    if (song.playlist.size() >= saferead::maxImportedClips)
                    {
                        note (&FlpImportReport::notReproduced, "Playlist clips past 1,000,000 (left out)");
                        return;
                    }
                    Clip c;
                    c.kind = ClipKind::pattern;
                    c.pattern = pattern;
                    c.track = row;
                    c.start = ticks (pos) + at;
                    c.length = std::min (length, len - at);
                    c.muted = muted;
                    song.playlist.push_back (c);
                    ++info.clips;
                }
            }
    }

    void readSampleTrack (const Element& track, int row)
    {
        ++info.sampleTracks;
        const auto st = track.child ("sampletrack");
        const auto mixAttr = st && (st.hasAttr ("mixch") || st.child ("mixch")) ? "mixch" : "fxch";
        auto mix = st ? wholeModel (st, mixAttr, 0.0) : 0;
        if (mix < 0 || mix > insertCount)
            mix = 0;
        const auto name = track.attr ("name");
        // the track's level and pan on its audio clip channels (one per file); effects on an insert of its own
        auto gain = st ? std::max (0.0, model (st, "vol", 100.0)) / 100.0 : 1.0;
        const auto pan = st ? std::clamp (model (st, "pan", 0.0) / 100.0, -1.0, 1.0) : 0.0;
        if (st)
        {
            collectUnmapped (st, name);
            if (st.child ("vol") && st.child ("vol").hasAttr ("id"))
                unmapped[st.child ("vol").attr ("id")] = name + " volume (a sample track's)";
        }
        int insert = mix;
        const auto chain = st ? st.child ("fxchain") : Element();
        if (chain && model (chain, "enabled", 1.0) > 0.5 && ! chain.children ("effect").empty() && (int) song.mixer.size() < maxMixerTracks)
        {
            MixerTrack m;
            m.name = name;
            song.mixer.push_back (std::move (m));
            insert = (int) song.mixer.size() - 1;
            if (mix > 0)
            {
                song.mixer[(std::size_t) insert].toMaster = false;
                song.mixer[(std::size_t) insert].sends.push_back ({ mix, 1.0f });
            }
            readEffects (chain, insert, name);
        }
        auto& r = song.playlistTracks[(std::size_t) row];
        r.mode = PlaylistTrackMode::audio;
        r.mixerTrack = insert > 0 ? insert : -1;
        if (model (track, "muted", 0.0) > 0.5)
            r.muted = true;
        for (const auto* clipTag : { "sampletco", "sampleclip" })
            for (const auto& clip : track.children (clipTag))
            {
                const auto pos = numberOf (clip.attr ("pos"), 0.0);
                const auto len = ticks (std::max (0.0, numberOf (clip.attr ("len"), 0.0)));
                if (pos < 0.0 || len <= 0)
                    continue;
                const auto src = clip.attr ("src");
                if (src.empty())
                {
                    note (&FlpImportReport::notReproduced, "Sample clip with its audio stored in the project (left out)");
                    continue;
                }
                const auto path = resolveSample (src, "Audio clip: " + (name.empty() ? pathFileName (src) : name));
                const auto key = src + "|" + std::to_string (insert) + "|" + std::to_string (row);
                int channel = -1;
                if (const auto it = audioChannelOf.find (key); it != audioChannelOf.end())
                    channel = it->second;
                else
                {
                    ChannelDef c;
                    auto stem = pathFileName (src);
                    if (const auto dot = stem.rfind ('.'); dot != std::string::npos)
                        stem.resize (dot);
                    c.name = stem;
                    c.instrument = InstrumentKind::audioClip;
                    c.samplePath = path;
                    // FL's audio clip unity at 78 %; the track's level above it goes on the Levels adjustment
                    c.volume = audioClipUnityVolume;
                    c.misc.levels.volume = lmms::levelMultiplier (gain);
                    c.pan = (float) pan;
                    c.mixerTrack = insert;
                    c.sampler.declickMode = audioClipDeclickMode;
                    c.muted = model (track, "muted", 0.0) > 0.5;
                    song.channels.push_back (std::move (c));
                    channel = (int) song.channels.size() - 1;
                    audioChannelOf[key] = channel;
                    ++info.channels;
                }
                Clip c;
                c.kind = ClipKind::audio;
                c.channel = channel;
                c.track = row;
                c.start = ticks (pos);
                c.length = len;
                // 1.3's "off": the clip's start in the sample (ticks, ≤ 0 = the sample began before the clip)
                const auto off = numberOf (clip.attr ("off"), 0.0);
                if (off < 0.0)
                    c.offset = ticks (-off);
                else if (off > 0.0)
                {
                    c.start += ticks (off);
                    c.length = std::max<std::int64_t> (0, c.length - ticks (off));
                }
                c.muted = model (clip, "muted", 0.0) > 0.5;
                c.reversed = model (clip, "reversed", 0.0) > 0.5;
                if (c.length > 0)
                {
                    song.playlist.push_back (c);
                    ++info.clips;
                }
            }
        (void) gain;
    }

    // ---- automation -----------------------------------------------------------------------------------------------------
    float mapValue (const Target& t, double v) const
    {
        switch (t.law)
        {
            case Law::trackVolume: return lmms::levelMultiplier (std::max (0.0, v) / 100.0 * t.scale) * 0.5f;
            case Law::pan: return (float) std::clamp ((v / 100.0 + 1.0) * 0.5, 0.0, 1.0);
            case Law::fader: return faderPosition ((float) std::clamp (v, 0.0, (double) maxFaderGain));
            case Law::masterVolume: return faderPosition ((float) std::clamp (v / 100.0, 0.0, (double) maxFaderGain));
            case Law::tempo: return std::clamp (valueFromTempo (v), 0.0f, 1.0f);
            case Law::pitchCents: return (float) std::clamp ((v / 100.0 + 48.0) / 96.0, 0.0, 1.0);
        }
        return 0.0f;
    }

    struct TempoPoint
    {
        std::int64_t tick;
        double bpm;
        bool glide;
    };
    std::vector<TempoPoint> tempoPoints;
    int tempoRow = -1;

    void readAutomationTrack (const Element& track, int row)
    {
        ++info.automationTracks;
        if (row >= 0 && model (track, "muted", 0.0) > 0.5)
            song.playlistTracks[(std::size_t) row].muted = true;
        for (const auto* clipTag : { "automationpattern", "automationclip" })
            for (const auto& clip : track.children (clipTag))
                readAutomationClip (clip, row);
    }

    void readAutomationClip (const Element& clip, int row)
    {
        const auto pos = std::max (0.0, numberOf (clip.attr ("pos"), 0.0));
        const auto prog = wholeOf (clip.attr ("prog"), 0.0); // 0 discrete, 1 linear, 2 cubic Hermite
        const auto muted = numberOf (clip.attr ("mute"), 0.0) > 0.5 || numberOf (clip.attr ("muted"), 0.0) > 0.5;
        struct Raw
        {
            double t, in, out;
        };
        std::vector<Raw> raw;
        for (const auto& p : clip.children ("time"))
        {
            const auto in = numberOf (p.attr ("value"), 0.0);
            raw.push_back ({ std::max (0.0, numberOf (p.attr ("pos"), 0.0)), in, numberOf (p.attr ("outValue"), in) });
        }
        std::stable_sort (raw.begin(), raw.end(), [] (const Raw& a, const Raw& b) { return a.t < b.t; });
        const auto objects = clip.children ("object");
        if (raw.empty() || objects.empty())
            return; // (LMMS plays nothing from a clip without points or targets)
        auto lenLmms = numberOf (clip.attr ("len"), 0.0);
        if (lenLmms <= 0.0)
            lenLmms = std::max (raw.back().t, (double) barTicksLmms());
        for (const auto& o : objects)
        {
            const auto id = o.attr ("id");
            const auto it = targets.find (id);
            if (it == targets.end())
            {
                const auto u = unmapped.find (id);
                note (&FlpImportReport::notReproduced, u != unmapped.end() ? "Automation of " + u->second : std::string ("Automation of a control LYNX could not find"));
                continue;
            }
            const auto& t = it->second;
            if (t.law == Law::tempo)
            {
                // the tempo: LYNX's tempo markers (one tempo clip for the song)
                for (std::size_t i = 0; i < raw.size(); ++i)
                {
                    tempoPoints.push_back ({ ticks (pos + raw[i].t), raw[i].in, prog != 0 });
                    if (std::abs (raw[i].out - raw[i].in) > 1.0e-9)
                        tempoPoints.push_back ({ ticks (pos + raw[i].t), raw[i].out, prog != 0 });
                }
                if (tempoRow < 0)
                    tempoRow = row;
                continue;
            }
            Automation a;
            a.name = clip.attr ("name").empty() ? t.name : clip.attr ("name");
            a.target = t.target;
            // LMMS ramps linearly in the control's own units (a volume in percent); where LYNX's value is not linear in them
            // (the volume laws) a ramp gets points in between, so it falls the way LMMS's does (every 1/16 beat, at most 64)
            const auto curved = prog == 1 && (t.law == Law::trackVolume || t.law == Law::fader || t.law == Law::masterVolume);
            for (std::size_t i = 0; i < raw.size(); ++i)
            {
                const auto& r = raw[i];
                AutomationPoint p;
                p.tick = ticks (r.t);
                p.value = mapValue (t, r.in);
                p.mode = (std::uint8_t) (prog == 0 ? flcurve::hold : prog == 2 ? flcurve::smooth : flcurve::singleCurve);
                a.points.push_back (p);
                if (std::abs (r.out - r.in) > 1.0e-9)
                {
                    auto q = p;
                    q.value = mapValue (t, r.out);
                    a.points.push_back (q);
                }
                if (curved && i + 1 < raw.size() && std::abs (raw[i + 1].in - r.out) > 1.0e-9)
                {
                    const auto span = raw[i + 1].t - r.t;
                    const auto steps = std::clamp ((int) std::ceil (span / 3.0), 1, 64); // (3 LMMS ticks = 1/16 beat)
                    for (int k = 1; k < steps; ++k)
                    {
                        const auto f = (double) k / steps;
                        auto m = p;
                        m.tick = ticks (r.t + span * f);
                        m.value = mapValue (t, r.out + (raw[i + 1].in - r.out) * f);
                        a.points.push_back (m);
                    }
                }
            }
            if (prog == 2)
                note (&FlpImportReport::approximated, "Automation clips with cubic progression (LYNX's Smooth curve)");
            a.muted = muted;
            song.automations.push_back (std::move (a));
            ++info.automations;
            const auto index = (int) song.automations.size() - 1;
            auto r = row;
            if (r < 0)
            {
                PlaylistTrack extra;
                extra.name = song.automations.back().name;
                song.playlistTracks.push_back (extra);
                r = (int) song.playlistTracks.size() - 1;
            }
            Clip c;
            c.kind = ClipKind::automation;
            c.automation = index;
            c.track = r;
            c.start = ticks (pos);
            c.length = std::max<std::int64_t> (1, ticks (lenLmms));
            c.muted = muted;
            song.playlist.push_back (c);
            ++info.clips;
        }
    }

    void finishTempo()
    {
        if (tempoPoints.empty())
            return;
        std::stable_sort (tempoPoints.begin(), tempoPoints.end(), [] (const TempoPoint& a, const TempoPoint& b) { return a.tick < b.tick; });
        bool clamped = false;
        for (std::size_t i = 0; i < tempoPoints.size(); ++i)
        {
            const auto& p = tempoPoints[i];
            clamped = clamped || p.bpm < minTempo || p.bpm > maxTempo;
            tempomarkers::add (song, p.tick, std::clamp (p.bpm, minTempo, maxTempo), i > 0 && tempoPoints[i - 1].glide);
        }
        if (auto* clip = tempomarkers::clipOf (song, tempomarkers::automationIndex (song)))
        {
            if (tempoRow < 0)
            {
                PlaylistTrack r;
                r.name = "Tempo";
                song.playlistTracks.push_back (r);
                tempoRow = (int) song.playlistTracks.size() - 1;
            }
            clip->track = tempoRow;
        }
        if (clamped)
            note (&FlpImportReport::approximated, "Tempo outside LYNX's 10 … 522 BPM (clamped)");
    }
};
} // namespace

// ---------------------------------------------------------------------------------------------------------------------
namespace lmms
{
int midiKey (int key, int baseNote) noexcept { return key - baseNote + 69; }

float flLawVelocity (double percent) noexcept
{
    const auto g = std::max (0.0, percent) / 100.0;
    if (g <= 0.0)
        return 0.0f;
    // (11^(1.28 v) − 1) / 10 = g
    return (float) std::clamp (std::log (10.0 * g + 1.0) / (1.28 * std::log (11.0)), 0.0, 1.0);
}

float levelMultiplier (double gain) noexcept
{
    if (! (gain > 0.0))
        return 0.0f;
    if (std::abs (gain - 1.0) < 1.0e-9)
        return 1.0f;
    return (float) std::clamp (std::log (10.0 * gain + 1.0) / std::log (11.0), 0.0, 2.0);
}

double envelopeSeconds (double knob) noexcept { return 5.0 * std::abs (knob) * knob; }

double cutoffPeakHz (double cutoff, double amount) noexcept
{
    return std::clamp (cutoff + 6000.0 * amount * std::abs (amount), 20.0, 20000.0);
}

// ---- round 191h-B (audit G-lmms b3400d): caps Eq. Its law, re-stated: ten band-passes at 31.25 Hz · 2^i (i = 0…9, the ones
// under Nyquist), Q 1.414, each H_i(z) = 2a (1 − z⁻²) / (1 − 2c z⁻¹ + 2b z⁻²) with b = (Q − θ/2) / (2Q + θ), a = (½ − b) / 2,
// c = (½ + b) cos θ (θ = 2π f / fs), run in parallel; the output is Σ trim_i · gain_i · H_i. The trims keep the sum flat with
// every band at 0 dB: LYNX's own values, solved here (each trim scaled until the sum is 1 at its band's centre).
namespace
{
std::complex<double> capsEqBand (int i, double sr, double hz) noexcept
{
    constexpr double pi = 3.14159265358979323846, q = 1.414;
    const auto centre = 31.25 * std::pow (2.0, i);
    if (centre >= sr * 0.5)
        return 0.0;
    const auto theta = 2.0 * pi * centre / sr;
    const auto b = (q - theta * 0.5) / (2.0 * q + theta), a = (0.5 - b) / 2.0, c = (0.5 + b) * std::cos (theta);
    const auto w = 2.0 * pi * std::clamp (hz, 1.0, sr * 0.499) / sr;
    const auto z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    return 2.0 * a * (1.0 - z2) / (1.0 - 2.0 * c * z1 + 2.0 * b * z2);
}
const std::array<double, 10>& capsEqTrims() noexcept
{
    static const std::array<double, 10> trims = [] {
        std::array<double, 10> t;
        t.fill (2.0 / 3.0);
        for (int pass = 0; pass < 200; ++pass)
            for (int k = 0; k < 10; ++k)
            {
                std::complex<double> sum = 0.0;
                for (int i = 0; i < 10; ++i)
                    sum += t[(std::size_t) i] * capsEqBand (i, 44100.0, 31.25 * std::pow (2.0, k));
                t[(std::size_t) k] /= std::max (1.0e-6, std::abs (sum));
            }
        return t;
    }();
    return trims;
}
} // namespace

double capsEqResponseDb (const std::array<double, 10>& bandDb, double sampleRate, double hz) noexcept
{
    const auto& trims = capsEqTrims();
    std::complex<double> sum = 0.0;
    for (int i = 0; i < 10; ++i)
        sum += trims[(std::size_t) i] * std::pow (10.0, bandDb[(std::size_t) i] / 20.0) * capsEqBand (i, sampleRate, hz);
    return 20.0 * std::log10 (std::max (std::abs (sum), 1.0e-9));
}

EffectParams capsEqOnParametricEq (const std::array<double, 10>& bandDb, double* rmsDb, double* maxDb)
{
    constexpr double sr = 44100.0, floorDb = -30.0;
    constexpr int points = 37; // 31.25 Hz … 16 kHz, quarter octaves
    std::array<double, points> hz {}, target {};
    for (int k = 0; k < points; ++k)
    {
        hz[(std::size_t) k] = 31.25 * std::pow (2.0, 9.0 * k / (points - 1));
        target[(std::size_t) k] = std::max (floorDb, capsEqResponseDb (bandDb, sr, hz[(std::size_t) k]));
    }
    auto params = makeEffectSlot (EffectKind::parametricEq).params;
    for (int b = 0; b < peq::bands; ++b)
        params[(std::size_t) peq::param (b, 0)] = peq::typeValue (peq::BandType::off);
    // each band's curve on the grid, alone (one band on, output 0 dB)
    using Curve = std::array<double, points>;
    const auto curveOf = [&hz] (const EffectParams& p, int band) {
        auto one = p;
        for (int b = 0; b < peq::bands; ++b)
            if (b != band)
                one[(std::size_t) peq::param (b, 0)] = peq::typeValue (peq::BandType::off);
        one[(std::size_t) peq::outputParam] = peq::gainValue (0.0);
        Curve c {};
        for (int k = 0; k < points; ++k)
            c[(std::size_t) k] = peq::responseDb (one, sr, hz[(std::size_t) k]);
        return c;
    };
    std::array<Curve, peq::bands> curves {};
    auto output = 0.0;
    const auto errorOf = [&] (int band, const Curve& candidate, double out, double* worst = nullptr) {
        auto e = 0.0, m = 0.0;
        for (int k = 0; k < points; ++k)
        {
            auto model = out;
            for (int b = 0; b < peq::bands; ++b)
                model += b == band ? candidate[(std::size_t) k] : curves[(std::size_t) b][(std::size_t) k];
            const auto d = std::max (floorDb, model) - target[(std::size_t) k];
            e += d * d;
            m = std::max (m, std::abs (d));
        }
        if (worst != nullptr)
            *worst = m;
        return e;
    };
    // the broadband level: the output (−18…+18 dB)
    {
        auto mean = 0.0;
        for (auto t : target)
            mean += t;
        output = std::clamp (mean / points, -18.0, 18.0);
        params[(std::size_t) peq::outputParam] = peq::gainValue (output);
        output = peq::gainDb (params[(std::size_t) peq::outputParam]);
    }
    const auto set = [] (EffectParams& p, int band, peq::BandType type, double f, double db, double q, int stages) {
        p[(std::size_t) peq::param (band, 0)] = peq::typeValue (type);
        p[(std::size_t) peq::param (band, 1)] = peq::hzValue (f);
        p[(std::size_t) peq::param (band, 2)] = peq::gainValue (db);
        p[(std::size_t) peq::param (band, 3)] = peq::qValue (q);
        p[(std::size_t) peq::slopeParam + (std::size_t) band] = peq::slopeValue (stages);
    };
    // greedy: each band where it lowers the error most (a peak at a grid point with the residual there as its gain, three
    // widths; a low / high cut of 1…4 stages; a low / high shelf with the residual at its end)
    auto best = errorOf (-1, {}, output);
    for (int band = 0; band < peq::bands; ++band)
    {
        Curve residual {};
        for (int k = 0; k < points; ++k)
        {
            auto model = output;
            for (int b = 0; b < band; ++b)
                model += curves[(std::size_t) b][(std::size_t) k];
            residual[(std::size_t) k] = target[(std::size_t) k] - model;
        }
        auto bestHere = best;
        EffectParams chosen = params;
        Curve chosenCurve {};
        const auto tryOne = [&] (peq::BandType type, double f, double db, double q, int stages) {
            auto p = params;
            set (p, band, type, f, std::clamp (db, -18.0, 18.0), q, stages);
            const auto c = curveOf (p, band);
            const auto e = errorOf (band, c, output);
            if (e < bestHere - 1.0e-9)
                bestHere = e, chosen = p, chosenCurve = c;
        };
        for (int k = 0; k < points; ++k)
        {
            const auto f = hz[(std::size_t) k], r = residual[(std::size_t) k];
            if (std::abs (r) > 0.25)
                for (const auto q : { 0.7, 1.4, 2.8 })
                    tryOne (peq::BandType::peak, f, r, q, 1);
            if (k < points / 2 && residual.front() < -3.0)
                for (int stages = 1; stages <= 4; ++stages)
                    tryOne (peq::BandType::lowCut, f, 0.0, 0.7071, stages);
            if (k > points / 2 && residual.back() < -3.0)
                for (int stages = 1; stages <= 4; ++stages)
                    tryOne (peq::BandType::highCut, f, 0.0, 0.7071, stages);
            if (k > 0 && k < points / 2)
                tryOne (peq::BandType::lowShelf, f, residual.front(), 0.7071, 1);
            if (k > points / 2 && k < points - 1)
                tryOne (peq::BandType::highShelf, f, residual.back(), 0.7071, 1);
        }
        if (bestHere >= best - 1.0e-6)
            break; // (nothing left to gain)
        params = chosen, curves[(std::size_t) band] = chosenCurve, best = bestHere;
    }
    // refinement: each band's frequency, gain and width (and the output) nudged while the error falls
    for (int pass = 0; pass < 8; ++pass)
    {
        auto moved = false;
        for (int band = 0; band < peq::bands; ++band)
        {
            const auto type = peq::type (params[(std::size_t) peq::param (band, 0)]);
            if (type == peq::BandType::off)
                continue;
            for (int field = 1; field <= 3; ++field)
                for (const auto step : { -1.0, 1.0 })
                {
                    auto p = params;
                    auto& v = p[(std::size_t) peq::param (band, field)];
                    const auto delta = field == 1 ? 1.0 / 60.0 : field == 2 ? 0.5 / 36.0 : 0.25 * std::log (2.0) / std::log (180.0);
                    v = (float) std::clamp (v + step * delta, 0.0, 1.0);
                    const auto c = curveOf (p, band);
                    const auto e = errorOf (band, c, output);
                    if (e < best - 1.0e-9)
                        params = p, curves[(std::size_t) band] = c, best = e, moved = true;
                }
        }
        for (const auto step : { -0.5, 0.5 })
        {
            const auto out = std::clamp (output + step, -18.0, 18.0);
            const auto e = errorOf (-1, {}, out);
            if (e < best - 1.0e-9)
                output = out, best = e, moved = true;
        }
        if (! moved)
            break;
    }
    params[(std::size_t) peq::outputParam] = peq::gainValue (output);
    auto worst = 0.0;
    best = errorOf (-1, {}, output, &worst);
    if (rmsDb != nullptr)
        *rmsDb = std::sqrt (best / points);
    if (maxDb != nullptr)
        *maxDb = worst;
    return params;
}

KickerFit kickerOnKick (double startHz, double endHz, double lengthMs, double env, double slope, bool onePitch)
{
    constexpr int points = 400; // 0 … 399 ms
    const auto lengthS = std::max (1.0e-3, lengthMs / 1000.0);
    env = std::max (0.01, env), slope = std::max (0.001, slope);
    std::array<double, points> f {}, g {};
    for (int i = 0; i < points; ++i)
    {
        const auto x = std::min (1.0, i * 1.0e-3 / lengthS);
        f[(std::size_t) i] = onePitch ? startHz : endHz + (startHz - endHz) * (1.0 - std::pow (x, slope));
        g[(std::size_t) i] = 1.0 - std::pow (x, env);
    }
    const auto k = std::log (1000.0);
    const auto sweepError = [&] (double mx, double mn, double tpMs) {
        auto sum = 0.0, weight = 0.0;
        for (int i = 0; i < points; ++i)
            if (i * 1.0e-3 < lengthS && g[(std::size_t) i] > 1.0e-3)
            {
                const auto y = mn + (mx - mn) * std::exp (-k * i * 1.0e-3 / (tpMs / 1000.0));
                const auto c = 1200.0 * std::log2 (std::max (y, 1.0) / std::max (f[(std::size_t) i], 1.0));
                sum += g[(std::size_t) i] * c * c, weight += g[(std::size_t) i];
            }
        return weight > 0.0 ? std::sqrt (sum / weight) : 0.0;
    };
    const auto levelError = [&] (double taMs) {
        auto sum = 0.0;
        for (int i = 0; i < points; ++i)
        {
            const auto y = std::exp (-k * i * 1.0e-3 / (taMs / 1000.0));
            const auto d = 20.0 * std::log10 (std::max (y, 1.0e-3)) - 20.0 * std::log10 (std::max (g[(std::size_t) i], 1.0e-3));
            sum += d * d;
        }
        return std::sqrt (sum / points);
    };
    // coordinate descent in log units, the step halved when nothing moves
    const auto descend = [] (std::vector<double> x, const std::vector<double>& lo, const std::vector<double>& hi, const auto& cost) {
        auto best = cost (x);
        for (auto step = 0.5; step > 0.002;)
        {
            auto moved = false;
            for (std::size_t i = 0; i < x.size(); ++i)
                for (const auto d : { -step, step })
                {
                    auto y = x;
                    y[i] = std::clamp (y[i] + d, lo[i], hi[i]);
                    const auto c = cost (y);
                    if (c < best - 1.0e-12)
                        x = y, best = c, moved = true;
                }
            if (! moved)
                step *= 0.5;
        }
        return x;
    };
    KickerFit r;
    // round 190tx's mapping (the start)
    const auto sweep20 = lengthMs * std::pow (0.9, 1.0 / slope), amp20 = lengthMs * std::pow (0.9, 1.0 / env);
    const auto mx0 = std::clamp (std::max (startHz, endHz), 30.0, 1000.0), mn0 = std::clamp (std::min (startHz, endHz), 20.0, 400.0);
    const auto tp0 = std::clamp (3.0 * sweep20, 5.0, 1000.0), ta0 = std::clamp (std::min (3.0 * amp20, lengthMs), 20.0, 4000.0);
    r.maxHz = onePitch ? std::clamp (startHz, 30.0, 1000.0) : mx0, r.minHz = onePitch ? std::clamp (startHz, 20.0, 400.0) : mn0, r.pitchDecayMs = tp0;
    if (! onePitch)
    {
        r.sweepCentsBefore = sweepError (mx0, mn0, tp0);
        const auto x = descend ({ std::log (mx0), std::log (mn0), std::log (tp0) }, { std::log (30.0), std::log (20.0), std::log (5.0) },
                                { std::log (1000.0), std::log (400.0), std::log (1000.0) },
                                [&] (const std::vector<double>& v) { return v[1] <= v[0] ? sweepError (std::exp (v[0]), std::exp (v[1]), std::exp (v[2])) : 1.0e9; });
        // (clamped again: exp (log (1000)) may land a hair past LYNX Kick's range)
        r.maxHz = std::clamp (std::exp (x[0]), 30.0, 1000.0), r.minHz = std::clamp (std::exp (x[1]), 20.0, std::min (400.0, r.maxHz));
        r.pitchDecayMs = std::clamp (std::exp (x[2]), 5.0, 1000.0);
        r.sweepCents = sweepError (r.maxHz, r.minHz, r.pitchDecayMs);
    }
    r.levelDbBefore = levelError (ta0);
    r.ampDecayMs = std::clamp (std::exp (descend ({ std::log (ta0) }, { std::log (20.0) }, { std::log (4000.0) },
                                                  [&] (const std::vector<double>& v) { return levelError (std::exp (v[0])); })[0]), 20.0, 4000.0);
    r.levelDb = levelError (r.ampDecayMs);
    return r;
}
} // namespace lmms

bool isLmmsFileName (const std::string& name)
{
    const auto n = lower (name);
    return endsWith (n, ".mmp") || endsWith (n, ".mmpz");
}

const char* lmmsExtensions() noexcept { return "mmp;mmpz"; }
const char* lmmsWildcards() noexcept { return "*.mmp;*.mmpz"; }

std::optional<std::string> lmmsProjectXml (const std::uint8_t* data, std::size_t size, std::string* error)
{
    const auto fail = [error] (const char* why) {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    if (data == nullptr || size < 8)
        return fail ("not an LMMS project (too short)");
    std::size_t i = 0;
    if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        i = 3;
    while (i < size && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r' || data[i] == '\n'))
        ++i;
    if (i < size && data[i] == '<')
        return std::string (reinterpret_cast<const char*> (data), size);
    // .mmpz: the XML's length (big-endian u32), then a zlib stream (Qt's qCompress)
    const auto expected = ((std::uint32_t) data[0] << 24) | ((std::uint32_t) data[1] << 16) | ((std::uint32_t) data[2] << 8) | data[3];
    if (data[4] != 0x78)
        return fail ("not an LMMS project");
    if (expected > (256u << 20))
        return fail ("the project is larger than 256 MB");
    auto inflated = inflateZlib (data + 4, size - 4, false, std::max<std::size_t> (expected, 1) + 16);
    if (! inflated || inflated->empty())
        return fail ("a damaged LMMS project (its compressed data does not unpack)");
    std::string text (inflated->begin(), inflated->end());
    if (text.find ('<') == std::string::npos)
        return fail ("not an LMMS project");
    return text;
}

std::string lmmsCreatorVersion (const std::uint8_t* data, std::size_t size)
{
    const auto text = lmmsProjectXml (data, size);
    if (! text)
        return {};
    // the root's attributes only: no need to parse the whole document
    for (const auto* root : { "<lmms-project", "<multimedia-project" })
        if (const auto at = text->find (root); at != std::string::npos)
        {
            const auto end = text->find ('>', at);
            const auto head = text->substr (at, end == std::string::npos ? std::string::npos : end - at);
            const auto v = head.find ("creatorversion=\"");
            if (v == std::string::npos)
                return "LMMS";
            const auto close = head.find ('"', v + 16);
            return close == std::string::npos ? std::string ("LMMS") : head.substr (v + 16, close - v - 16);
        }
    return {};
}

std::vector<FlpPluginUse> lmmsForeignPlugins (const std::vector<std::uint8_t>& fileBytes)
{
    std::vector<FlpPluginUse> out;
    const auto text = lmmsProjectXml (fileBytes.data(), fileBytes.size());
    xml::Document doc;
    if (! text || ! doc.parse (*text))
        return out;
    std::function<void (const Element&)> walk = [&] (const Element& e) {
        for (const auto& c : e.children())
        {
            const auto n = c.name();
            if ((n == "vestige" || n == "vsteffectcontrols") && ! c.attr ("plugin").empty())
            {
                FlpPluginUse u;
                u.plugin.format = ForeignPlugin::Format::vst2;
                u.plugin.path = c.attr ("plugin");
                auto stem = pathFileName (u.plugin.path);
                if (const auto dot = stem.rfind ('.'); dot != std::string::npos)
                    stem.resize (dot);
                u.plugin.name = stem;
                u.instrument = n == "vestige";
                out.push_back (u);
            }
            walk (c);
        }
    };
    walk (doc.root());
    return out;
}

std::optional<Song> importLmms (const std::vector<std::uint8_t>& fileBytes, const LmmsImportOptions& options, std::string* error,
                                LmmsImportSummary* summary)
{
    const auto fail = [error] (const std::string& why) -> std::optional<Song> {
        if (error != nullptr)
            *error = why;
        return std::nullopt;
    };
    std::string why;
    auto text = lmmsProjectXml (fileBytes.data(), fileBytes.size(), &why);
    if (! text)
        return fail (why);
    xml::Document doc;
    if (! doc.parse (std::move (*text), &why))
        return fail ("a damaged LMMS project (" + why + ")");
    const auto root = doc.root();
    const auto rootName = std::string (root.name());
    if (rootName != "lmms-project" && rootName != "multimedia-project")
        return fail ("not an LMMS project");
    const auto type = root.attr ("type");
    if (! type.empty() && type != "song")
        return fail (type == "instrumenttracksettings" ? "an LMMS instrument preset, not a project" : "an LMMS " + type + " file, not a project");
    const auto songEl = root.child ("song");
    if (! songEl)
        return fail ("an LMMS project without a song");

    Imp imp (options);
    auto& song = imp.song;
    const auto version = root.attr ("version");
    imp.v13 = ! version.empty() && version.find ('.') == std::string::npos;
    imp.fileVersion = imp.v13 ? wholeOf (version, 0.0) : 0;
    imp.info.creatorVersion = root.attr ("creatorversion");
    imp.info.fileVersion = imp.fileVersion;
    song.channels.clear();
    song.patterns.clear();
    song.playlist.clear();
    song.playlistTracks.clear();
    song.automations.clear();
    song.mode = PlayMode::song;
    song.arrangements = { Arrangement { "Arrangement", {}, 0, 0, {} } };

    // the head: tempo, meter, master volume and pitch (an automated one is a child element with an id)
    const auto head = root.child ("head");
    Target tempoT { { AutomationTargetKind::tempo, 0, 0, 0 }, Law::tempo, "Tempo" };
    Target masterT { { AutomationTargetKind::mixerVolume, 0, 0, 0 }, Law::masterVolume, "Master volume" };
    const auto bpm = imp.model (head, "bpm", 140.0, &tempoT);
    song.bpm = std::clamp (bpm, minTempo, maxTempo);
    if (bpm < minTempo || bpm > maxTempo)
        imp.note (&FlpImportReport::approximated, "Tempo outside LYNX's 10 … 522 BPM (clamped)");
    imp.timeNum = std::clamp (imp.wholeModel (head, "timesig_numerator", 4.0, nullptr, "Time signature"), 1, 32);
    imp.timeDen = (int) std::clamp (imp.model (head, "timesig_denominator", 4.0, nullptr, "Time signature"), 1.0, 64.0); // (190wx: no UB cast)
    if (meterUnit (imp.timeDen) != imp.timeDen)
        imp.note (&FlpImportReport::approximated, "Time signature denominator LYNX does not have (the nearest one)");
    imp.timeDen = meterUnit (imp.timeDen);
    song.beatsPerBar = imp.timeNum;
    song.beatUnit = imp.timeDen;
    const auto masterPercent = imp.model (head, "mastervol", 100.0, &masterT);
    const auto masterPitch = imp.model (head, "masterpitch", 0.0, nullptr, "Master pitch");
    song.masterPitch = (float) std::clamp (masterPitch * 100.0, -1200.0, 1200.0);

    // the mixer first (the tracks route to its channels)
    auto mixer = songEl.child ("mixer");
    if (! mixer)
        mixer = songEl.child ("fxmixer");
    imp.songElement = songEl;
    imp.readMixer (mixer, masterPercent, &masterT);
    // the master's fader carries the master volume: its automation is the Master fader's
    if (head && head.child ("mastervol") && head.child ("mastervol").hasAttr ("id"))
        imp.targets[head.child ("mastervol").attr ("id")] = masterT;

    // the Song Editor's tracks, in order: one Playlist row each
    const auto container = songEl.child ("trackcontainer");
    std::vector<Element> tracks = container ? container.children ("track") : std::vector<Element> {};
    // 1.2's global automation track (the song's own hidden track, type 6) sits beside the track container
    std::vector<Element> globalTracks;
    for (const auto& t : songEl.children ("track"))
        globalTracks.push_back (t);
    imp.info.tracks = (int) tracks.size();
    std::vector<int> rowOf (tracks.size(), -1);
    std::vector<std::string> bbNames;
    Element beatContainer;
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        const auto& t = tracks[i];
        PlaylistTrack r;
        r.name = t.attr ("name");
        song.playlistTracks.push_back (r);
        rowOf[i] = (int) song.playlistTracks.size() - 1;
        if (wholeOf (t.attr ("type"), 0.0) == 1)
        {
            bbNames.push_back (t.attr ("name").empty() ? "Beat/Bassline " + std::to_string (bbNames.size()) : t.attr ("name"));
            if (! beatContainer)
                for (const auto* tag : { "bbtrack", "patterntrack" })
                    if (const auto bb = t.child (tag); bb && ! beatContainer)
                        beatContainer = bb.child ("trackcontainer");
        }
    }
    if (beatContainer)
        imp.readBeatContainer (beatContainer, bbNames);
    int bbIndex = 0;
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        const auto& t = tracks[i];
        switch (wholeOf (t.attr ("type"), 0.0))
        {
            case 0: imp.readInstrumentTrack (t, rowOf[i]); break;
            case 1: imp.readBeatTrack (t, rowOf[i], bbIndex++); break;
            case 2: imp.readSampleTrack (t, rowOf[i]); break;
            case 5:
            case 6: break; // (after every target is known)
            default: imp.note (&FlpImportReport::notReproduced, "LMMS track of an unknown kind (type " + t.attr ("type") + ")"); break;
        }
    }
    imp.routeMixer();
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        const auto type = wholeOf (tracks[i].attr ("type"), 0.0);
        if (type == 5 || type == 6)
            imp.readAutomationTrack (tracks[i], rowOf[i]);
    }
    for (const auto& t : globalTracks)
        imp.readAutomationTrack (t, -1);
    imp.finishTempo();

    // controllers (LFOs, MIDI, peak controllers) driving controls
    if (const auto ctl = songEl.child ("controllers"); ctl && ! ctl.children().empty())
        imp.note (&FlpImportReport::notReproduced, "LMMS controllers (LFO / MIDI / peak controller links)");

    // the project notes → the project info's comments
    if (const auto notes = songEl.child ("projectnotes"))
    {
        const auto plain = plainText (notes.text());
        if (! plain.empty() && plain != "Put down your project notes here.")
            song.info.comments = plain;
    }
    // the loop points (timeline): LYNX's looped section when LMMS has the loop on
    if (const auto tl = songEl.child ("timeline"))
    {
        const auto on = numberOf (tl.attr ("lpstate"), 0.0) > 0.5;
        const auto a = imp.ticks (numberOf (tl.attr ("lp0pos"), 0.0)), b = imp.ticks (numberOf (tl.attr ("lp1pos"), 0.0));
        if (on && b > a)
            song.loopStart = a, song.loopEnd = b;
    }

    // rows left without anything (an automation track whose clips were all left out keeps its row: the order stays)
    {
        auto& clips = song.playlist.edit();
        std::stable_sort (clips.begin(), clips.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    }
    if (song.patterns.empty())
    {
        Pattern first;
        first.name = "Pattern 1";
        song.patterns.push_back (std::move (first));
    }
    song.currentPattern = 0;
    imp.info.patterns = (int) song.patterns.size();
    for (const auto& p : song.patterns)
        imp.info.notes += (int) p.notes.size();
    imp.info.inserts = (int) song.mixer.size() - 1;
    if (summary != nullptr)
        *summary = imp.info;
    return std::move (imp.song);
}
} // namespace lynx
