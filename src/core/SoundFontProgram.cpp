#include "core/SoundFontProgram.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

#include "core/SoundFont.h"

namespace lynx::msimport::sf2
{
namespace
{
constexpr std::size_t kMaxFile = (std::size_t) 1 << 30; // 1 GB: LYNX's SoundFont player holds the whole file too

std::vector<std::uint8_t> readAll (const std::string& path, const Access& access)
{
    if (! access.read)
        return {};
    if (access.size && access.size (path) > kMaxFile)
        return {};
    return access.read (path, kMaxFile);
}

std::string label (const sf::PresetInfo& p)
{
    char head[16];
    std::snprintf (head, sizeof (head), "%03d:%03d ", std::clamp (p.bank, 0, 999), std::clamp (p.program, 0, 999));
    return head + p.name;
}

void note (Report& report, const std::string& text, int count)
{
    if (count > 0)
        report.skipped.push_back (text + " (" + std::to_string (count) + (count == 1 ? " zone)" : " zones)"));
}
} // namespace

double secondsOfTimecents (double timecents) { return std::pow (2.0, timecents / 1200.0); }

double hertzOfCents (double cents) { return 8.176 * std::pow (2.0, cents / 1200.0); }

double resonanceValue (double centibels)
{
    // DirectWave runs two biquads in series: each takes half the peak's dB. A 2-pole low-pass of quality Q peaks at
    // Q / √(1 − 1/(4Q²)) (Q > 0.7071): for a peak L, Q² = (L² + √(L⁴ − L²)) / 2 (0 dB: Q = 0.7071, no peak)
    const auto l = std::pow (10.0, std::clamp (centibels, 0.0, 960.0) / 10.0 / 40.0);
    const auto q = std::sqrt ((l * l + std::sqrt (std::max (0.0, l * l * l * l - l * l))) / 2.0);
    return std::clamp (1.01 - 0.70710677 / std::max (q, 0.70710677), 0.0, 1.0);
}

std::vector<std::string> presetNames (const std::string& path, const Access& access)
{
    const auto bytes = readAll (path, access);
    const auto info = sf::scanFont (bytes);
    std::vector<std::string> out;
    if (! info.valid)
        return out;
    for (const auto& p : info.presets)
        out.push_back (label (p));
    return out;
}

std::optional<Program> readPreset (const std::string& path, const Access& access, int index, Report& report)
{
    report.format = "SoundFont";
    const auto bytes = readAll (path, access);
    if (bytes.empty())
    {
        report.error = "The file could not be read (or is larger than 1 GB).";
        return std::nullopt;
    }
    const auto info = sf::scanFont (bytes);
    std::string why;
    const auto font = info.valid ? sf::parseFont (bytes, &why) : nullptr;
    if (font == nullptr || info.presets.empty())
    {
        report.error = "This is not a SoundFont LYNX SHARE can read" + (why.empty() ? std::string (".") : " (" + why + ").");
        return std::nullopt;
    }
    report.instruments = (int) info.presets.size();
    report.instrument = std::clamp (index, 0, report.instruments - 1);
    const auto& wanted = info.presets[(std::size_t) report.instrument];
    const sf::Preset* preset = nullptr;
    for (const auto& p : font->presets)
        if (p.bank == wanted.bank && p.program == wanted.program)
        {
            preset = &p;
            break;
        }
    if (preset == nullptr || preset->regions.empty())
    {
        report.error = "The preset has no zone with a sample.";
        return std::nullopt;
    }

    Program program;
    program.name = preset->name.empty() ? wanted.name : preset->name;
    report.name = program.name;
    // one WAV per sample range (the regions of a preset share samples: velocity layers, key splits of one recording)
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> written;
    int delayHold = 0, keyScaled = 0, modLfo = 0, sends = 0, n = 0;
    const auto& samples = font->samples;
    for (const auto& r : preset->regions)
    {
        if (r.end <= r.start || r.end > samples.size())
            continue;
        Zone z;
        z.name = program.name + " " + std::to_string (++n);
        z.lowKey = r.loKey; z.highKey = r.hiKey; z.lowVel = r.loVel; z.highVel = r.hiVel;
        z.root = std::clamp (r.rootKey, 0, 127);
        z.coarse = r.transpose;
        z.fine = r.tune;
        z.keyTrack = std::clamp (r.keyTrack, 0, 1200);
        z.gainDb = -0.04 * r.attenuation; // (EMU's 0.4 scaling of centibels, as LYNX's SoundFont player)
        z.pan = std::clamp (2.0 * r.pan, -1.0, 1.0);
        z.exclusiveGroup = (int) std::min<std::uint32_t> (r.exclusiveClass, 255);
        // (the loader keeps TinySoundFont's region end, one past the sample's own end: SoundFont's end is exclusive)
        const auto frames = (std::int64_t) (r.end - r.start) - (r.end - r.start > 1 ? 1 : 0);
        z.frames = frames;
        z.channels = 1;
        z.bits = 16;
        z.rate = (double) r.sampleRate;
        if (r.loop != sf::LoopMode::none && r.loopEnd > r.loopStart)
        {
            z.loopMode = r.loop == sf::LoopMode::continuous ? 2 : 3;
            z.loopStart = (std::int64_t) r.loopStart - (std::int64_t) r.start;
            z.loopEnd = (std::int64_t) r.loopEnd - (std::int64_t) r.start;
        }
        // the volume envelope (sustain: a gain)
        z.attack = r.ampEnv.attack;
        z.decay = r.ampEnv.decay;
        z.sustain = std::clamp ((double) r.ampEnv.sustain, 0.0, 1.0);
        z.release = r.ampEnv.release;
        if (r.ampEnv.delay > 0.002f || r.ampEnv.hold > 0.002f || r.modEnv.delay > 0.002f || r.modEnv.hold > 0.002f)
            ++delayHold;
        if (r.ampEnv.keynumToHold != 0.0f || r.ampEnv.keynumToDecay != 0.0f)
            ++keyScaled;
        // the filter: a low-pass when it is under SoundFont's open value (13 500 cents ≈ 19.9 kHz) or something moves it
        const bool filterMoves = r.modEnvToFilterFc != 0;
        if (r.filterFc < 13500 || filterMoves)
        {
            z.filterType = 1;
            z.filterHz = hertzOfCents (std::clamp (r.filterFc, 1500, 13500));
            z.filterRes = resonanceValue (r.filterQ);
        }
        // the modulation envelope (sustain: a level)
        if (r.modEnvToFilterFc != 0 || r.modEnvToPitch != 0)
        {
            z.modAttack = r.modEnv.attack;
            z.modDecay = r.modEnv.decay;
            z.modSustain = std::clamp ((double) r.modEnv.sustain, 0.0, 1.0);
            z.modRelease = r.modEnv.release;
            z.modToCutoff = std::clamp (r.modEnvToFilterFc, -12700, 12700);
            z.modToPitch = std::clamp (r.modEnvToPitch, -1200, 1200);
        }
        if (r.vibLfoToPitch != 0)
        {
            z.lfoHz = hertzOfCents (r.freqVibLfo);
            z.lfoToPitch = std::clamp (r.vibLfoToPitch, -1200, 1200);
            z.lfoFade = std::max (0.0f, r.delayVibLfo);
        }
        if (r.modLfoToPitch != 0 || r.modLfoToFilterFc != 0 || r.modLfoToVolume != 0)
            ++modLfo;
        if (r.reverbSend > 0.0f || r.chorusSend > 0.0f)
            ++sends;
        // the audio: frames start … end of the font's samples
        const auto key = std::make_pair (r.start, r.end);
        if (const auto it = written.find (key); it != written.end())
        {
            const auto& first = program.zones[(std::size_t) it->second];
            z.path = first.path;
            if (z.path.empty())
                z.wav = first.wav;
        }
        else
        {
            const auto loopA = z.loopMode != 0 ? z.loopStart : -1, loopB = z.loopMode != 0 ? z.loopEnd : -1;
            z.wav = wavFile ((const std::uint8_t*) (samples.data() + r.start), (std::size_t) frames * 2, 1, 16, z.rate, loopA, loopB, z.root);
            if (z.wav.empty())
                continue;
            if (access.saveWav)
            {
                z.path = access.saveWav (z.wav, program.name + " " + std::to_string (r.start));
                z.wav.clear();
                z.wav.shrink_to_fit();
                if (z.path.empty())
                    continue;
            }
            written[key] = (int) program.zones.size();
        }
        program.zones.push_back (std::move (z));
    }
    if (program.zones.empty())
    {
        report.error = "The preset has no zone with a sample.";
        return std::nullopt;
    }
    note (report, "Volume / modulation envelope delay and hold", delayHold);
    note (report, "Key number to hold / decay", keyScaled);
    note (report, "Modulation LFO", modLfo);
    note (report, "Reverb and chorus sends", sends);
    report.skipped.push_back ("SoundFont modulators (velocity to filter cutoff, custom modulators): DirectWave's own velocity and mod wheel routes play instead");
    return program;
}
} // namespace lynx::msimport::sf2
