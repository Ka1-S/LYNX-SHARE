#include "core/ExportOptions.h"

#include <set>

#include "core/ActionSearch.h"
#include "core/Utf8Path.h"
#include "core/ExportNaming.h"
#include "core/MarkerPlan.h"
#include "core/Scheduler.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>

#include "core/ChannelLoops.h" // round 190y9
#include "core/MidiControls.h"
#include "core/MixerOps.h"
#include "core/Patcher.h"
#include "core/Fpc.h"
#include "core/PatternBlocks.h"
#include "core/Pdc.h"
#include "core/Preferences.h"
#include "core/SessionIds.h"
#include "core/StandIns.h"

namespace lynx::exportopts
{
const std::vector<int>& mp3Bitrates()
{
    static const std::vector<int> list { 96, 128, 160, 192, 224, 256, 320 };
    return list;
}

const std::vector<int>& oggBitrates()
{
    static const std::vector<int> list { 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 500 };
    return list;
}

const std::vector<int>& aacBitrates()
{
    // Media Foundation's AAC encoder takes exactly these (MF_MT_AUDIO_AVG_BYTES_PER_SECOND 12000 / 16000 / 20000 /
    // 24000); macOS' encoder takes them too, so the window offers the same list everywhere
    static const std::vector<int> list { 96, 128, 160, 192 };
    return list;
}

const std::vector<double>& sampleRates()
{
    // round 190yw (audit G-audioExport:3.0): 22.05 / 32 / 176.4 kHz added in order (the window lists them; settings saved
    // with the old five keep their rate)
    // (round 192f, discussion #577: 352.8 / 384 kHz at the end, for the formats of carriesRate)
    static const std::vector<double> list { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0, 352800.0, 384000.0 };
    return list;
}

bool carriesRate (Format format, double rate) noexcept
{
    return rate <= 192000.0 || format == Format::wav || format == Format::flac || format == Format::aiff;
}

bool carriesRate (const Options& o, double rate)
{
    for (const auto f : formatsOf (o))
        if (! carriesRate (f, rate))
            return false;
    return true;
}

double rateFor (const Options& o, double rate) { return carriesRate (o, rate) ? rate : rate * 0.5; }

int mp3VbrKbps (int q) noexcept
{
    // LAME 3.100's -V table (its usage text / hydrogenaudio's "LAME settings": the average bitrate of typical music)
    static constexpr int table[10] { 245, 225, 190, 175, 165, 130, 115, 100, 85, 65 };
    return q >= 0 && q <= 9 ? table[q] : 0;
}

const char* extension (Format format)
{
    switch (format)
    {
        case Format::mp3: return ".mp3";
        case Format::ogg: return ".ogg";
        case Format::flac: return ".flac";
        case Format::aiff: return ".aif";
        case Format::aac: return ".m4a";
        case Format::wav: break;
    }
    return ".wav";
}

const char* formatName (Format format)
{
    switch (format)
    {
        case Format::mp3: return "MP3";
        case Format::ogg: return "OGG";
        case Format::flac: return "FLAC";
        case Format::aiff: return "AIFF";
        case Format::aac: return "M4A";
        case Format::wav: break;
    }
    return "WAV";
}

namespace
{
// every format, in the order the window lists them (and formatsOf writes the "more" ones)
constexpr Format allFormats[] { Format::wav, Format::mp3, Format::ogg, Format::flac, Format::aiff, Format::aac };
constexpr std::uint32_t allFormatsMask = (1u << formatCount) - 1u;
} // namespace

int fileBits (const Options& o) noexcept
{
    switch (o.format)
    {
        case Format::wav: return o.wavBits;
        case Format::flac: return o.flacBits;
        case Format::aiff: return o.aiffBits;
        case Format::mp3:
        case Format::ogg:
        case Format::aac: break;
    }
    return 16;
}

bool usesDither (const Options& o) noexcept
{
    if (o.dither == DitherMode::none)
        return false;
    if (o.format == Format::wav)
        return o.wavBits == 16 || o.wavBits == 24;
    return o.format == Format::flac || o.format == Format::aiff;
}

double mp3SampleRate (double rate) noexcept
{
    if (rate == 32000.0 || rate == 44100.0 || rate == 48000.0)
        return rate;
    return std::fmod (rate, 11025.0) == 0.0 ? 44100.0 : 48000.0;
}

int aacDecimation (double rate) noexcept
{
    for (int factor = 1; factor <= 16; factor *= 2)
        if (rate == 44100.0 * factor || rate == 48000.0 * factor)
            return factor;
    return 0;
}

double aacSampleRate (double rate) noexcept
{
    const auto factor = aacDecimation (rate);
    return factor > 0 ? rate / factor : 0.0;
}

namespace
{
double besselI0 (double x) noexcept
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 64; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < sum * 1.0e-17)
            break;
    }
    return sum;
}

// one halving: `rate` → rate / 2, the band up to `pass` kept, everything from `stop` up removed before it folds down
std::vector<float> halve (const std::vector<float>& x, double rate, double pass, double stop)
{
    constexpr double attenuation = 95.0; // dB
    const auto beta = 0.1102 * (attenuation - 8.7);
    const auto width = 2.0 * 3.14159265358979323846 * (stop - pass) / rate;
    auto taps = (int) std::ceil ((attenuation - 7.95) / (2.285 * width)) + 1;
    taps |= 1; // odd: a centre tap, zero delay
    const auto half = taps / 2;
    const auto cutoff = (pass + stop) * 0.5 / rate; // cycles per sample
    std::vector<double> h ((std::size_t) half + 1); // h[0] the centre, h[j] = h[-j]
    double sum = 0.0;
    for (int j = 0; j <= half; ++j)
    {
        const auto t = (double) j / half;
        const auto window = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - t * t))) / besselI0 (beta);
        const auto arg = 2.0 * 3.14159265358979323846 * cutoff * j;
        h[(std::size_t) j] = (j == 0 ? 2.0 * cutoff : std::sin (arg) / (3.14159265358979323846 * j)) * window;
        sum += j == 0 ? h[0] : 2.0 * h[(std::size_t) j];
    }
    for (auto& v : h)
        v /= sum; // unity gain at DC

    const auto n = (std::int64_t) x.size();
    std::vector<float> out ((std::size_t) ((n + 1) / 2));
    const auto at = [&x, n] (std::int64_t i) { return i >= 0 && i < n ? (double) x[(std::size_t) i] : 0.0; };
    for (std::int64_t m = 0; m < (std::int64_t) out.size(); ++m)
    {
        const auto c = 2 * m;
        double acc = h[0] * at (c);
        if (c - half >= 0 && c + half < n) // (the inside: no bounds to check)
        {
            const float* p = x.data() + c;
            for (int j = 1; j <= half; ++j)
                acc += h[(std::size_t) j] * ((double) p[-j] + (double) p[j]);
        }
        else
            for (int j = 1; j <= half; ++j)
                acc += h[(std::size_t) j] * (at (c - j) + at (c + j));
        out[(std::size_t) m] = (float) acc;
    }
    return out;
}
} // namespace

std::vector<float> decimate (const std::vector<float>& x, double rate, int factor)
{
    if (factor <= 1 || (factor & (factor - 1)) != 0 || rate <= 0.0)
        return x;
    const auto target = rate / factor;
    const auto pass = std::min (20000.0, 0.45 * target);
    auto y = x;
    for (auto r = rate; r > target * 1.5; r *= 0.5)
    {
        const auto last = r * 0.5 <= target * 1.5;
        // the last stage removes everything from the new Nyquist up; the earlier ones only what would fold into the
        // band the file keeps (0 .. target / 2), so they are short
        const auto stop = last ? target * 0.5 : r * 0.5 - target * 0.5;
        y = halve (y, r, pass, stop);
    }
    return y;
}

namespace
{
template <typename T>
T nearest (const std::vector<T>& list, T value)
{
    auto best = list.front();
    for (auto v : list)
        if (std::abs ((double) v - (double) value) < std::abs ((double) best - (double) value))
            best = v;
    return best;
}

int toInt (const std::map<std::string, std::string>& kv, const char* key, int fallback)
{
    const auto it = kv.find (key);
    if (it == kv.end() || it->second.empty())
        return fallback;
    try
    {
        return std::stoi (it->second);
    }
    catch (...)
    {
        return fallback;
    }
}

double toDouble (const std::map<std::string, std::string>& kv, const char* key, double fallback)
{
    const auto it = kv.find (key);
    if (it == kv.end() || it->second.empty())
        return fallback;
    try
    {
        return std::stod (it->second);
    }
    catch (...)
    {
        return fallback;
    }
}
} // namespace

Options clamped (Options o)
{
    const Options d;
    // (round 190ng: the name template is one line; an empty one is the default "$project")
    o.nameTemplate.erase (std::remove_if (o.nameTemplate.begin(), o.nameTemplate.end(), [] (char c) { return c == '\n' || c == '\r'; }), o.nameTemplate.end());
    if (o.nameTemplate.find_first_not_of (' ') == std::string::npos)
        o.nameTemplate = d.nameTemplate;
    if ((int) o.format < 0 || (int) o.format >= formatCount) o.format = d.format;
    if (o.wavBits != 16 && o.wavBits != 24 && o.wavBits != 32) o.wavBits = d.wavBits;
    if (o.flacBits != 16 && o.flacBits != 24) o.flacBits = d.flacBits;
    if (o.aiffBits != 16 && o.aiffBits != 24) o.aiffBits = d.aiffBits;
    o.flacLevel = std::clamp (o.flacLevel, 0, 8);
    o.mp3Kbps = nearest (mp3Bitrates(), o.mp3Kbps);
    if (o.mp3Vbr < -1 || o.mp3Vbr > 9) o.mp3Vbr = d.mp3Vbr; // (round 190yw)
    o.oggKbps = nearest (oggBitrates(), o.oggKbps);
    o.aacKbps = nearest (aacBitrates(), o.aacKbps);
    o.sampleRate = nearest (sampleRates(), o.sampleRate);
    if ((int) o.dither < 0 || (int) o.dither > (int) DitherMode::psycho) o.dither = d.dither; // (round 190zu-C: + rectangular, psycho)
    if (o.resampling < 1 || o.resampling > 9) o.resampling = d.resampling; // (round 190zb_c)
    if ((int) o.tail < 0 || (int) o.tail > 2) o.tail = d.tail;
    if (! (o.maxTailSeconds >= 0.0)) o.maxTailSeconds = d.maxTailSeconds;
    o.maxTailSeconds = std::min (o.maxTailSeconds, 60.0);
    if (! (o.leadSeconds >= 0.0)) o.leadSeconds = d.leadSeconds; // (issue #508, round 190yr)
    o.leadSeconds = std::min (o.leadSeconds, 60.0);
    if ((int) o.range < 0 || (int) o.range > 2) o.range = d.range;
    o.loops = std::clamp (o.loops, 1, 16);
    if ((int) o.stems < 0 || (int) o.stems > (int) Stems::channelsDry) o.stems = d.stems;
    if ((int) o.channels < 0 || (int) o.channels > (int) Channels::masterChannels) o.channels = d.channels;
    o.moreFormats &= allFormatsMask & ~(1u << (int) o.format);
    o.sampleRate = rateFor (o, o.sampleRate); // (round 192f: 352.8 / 384 kHz for lossless files alone)
    if (o.midiFile < 0 || o.midiFile > 2) o.midiFile = d.midiFile; // (round 190zz-b)
    if (! (o.masterLufs >= -30.0 && o.masterLufs <= -5.0)) o.masterLufs = d.masterLufs;
    return o;
}

std::int64_t leadFrames (const Options& o, double sampleRate) noexcept
{
    return o.leadSeconds > 0.0 && sampleRate > 0.0 ? (std::int64_t) std::llround (std::min (o.leadSeconds, 60.0) * sampleRate) : 0;
}

double lengthInBars (double seconds, double bpm, Meter meter) noexcept
{
    return seconds <= 0.0 || bpm <= 0.0 ? 0.0 : seconds * bpm / 60.0 / ((double) meter.bar() / ppq);
}

std::int64_t estimatedBytes (const Options& o, double seconds) noexcept
{
    if (seconds <= 0.0)
        return 0;
    const auto channels = o.channels == Channels::stereo || o.channels == Channels::hardwareOutputs || o.channels == Channels::masterChannels ? 2.0 : 1.0; // (hardware outputs: at least 2)
    std::int64_t total = 0; // every format the export writes (FL's disk space counts all ticked boxes)
    if (o.midiFile == 1) // (round 190zz-b: MID alone renders no audio; FL's form says "Disk space: 0 B")
        return 0;
    for (const auto f : allFormats)
        if (f == o.format || (o.moreFormats & (1u << (int) f)) != 0)
        switch (f)
        {
            case Format::wav: total += (std::int64_t) (seconds * o.sampleRate * channels * (o.wavBits / 8.0)) + 44; break;
            case Format::flac: total += (std::int64_t) (seconds * o.sampleRate * channels * (o.flacBits / 8.0) * 0.6); break; // ~60 % of PCM
            case Format::mp3: total += (std::int64_t) (seconds * (o.mp3Vbr >= 0 ? mp3VbrKbps (o.mp3Vbr) : o.mp3Kbps) * 1000.0 / 8.0); break; // (VBR: round 190yw)
            case Format::ogg: total += (std::int64_t) (seconds * o.oggKbps * 1000.0 / 8.0); break;
            case Format::aiff: total += (std::int64_t) (seconds * o.sampleRate * channels * (o.aiffBits / 8.0)) + 54; break; // FORM + COMM + SSND headers
            case Format::aac: total += (std::int64_t) (seconds * o.aacKbps * 1000.0 / 8.0); break;
        }
    return total;
}

std::vector<Format> formatsOf (const Options& o)
{
    std::vector<Format> out { o.format };
    for (const auto f : allFormats)
        if (f != o.format && (o.moreFormats & (1u << (int) f)) != 0)
            out.push_back (f);
    return out;
}

std::uint32_t flLastExportedMask (const Options& o) noexcept
{
    if (o.midiFile == 1) // (round 190zz-b: MID alone)
        return flMidiBit;
    std::uint32_t mask = flFormatBit (o.format);
    for (const auto f : allFormats)
        if ((o.moreFormats & (1u << (int) f)) != 0)
            mask |= flFormatBit (f);
    return mask | (o.midiFile == 2 ? flMidiBit : 0u);
}

Options withFlLastExported (Options o, std::uint32_t mask)
{
    if (mask < 8 || mask > 0x3FF) // FL: anything else falls back to WAV
        mask = 8;
    std::vector<Format> chosen;
    for (const auto f : allFormats)
        if (flFormatBit (f) != 0 && (mask & flFormatBit (f)) != 0)
            chosen.push_back (f);
    // round 190zz-b: the MID box (bit 7): alone = the notes only (the audio format stays WAV for next time), with audio
    // boxes = a .mid beside them
    o.midiFile = (mask & flMidiBit) == 0 ? 0 : chosen.empty() ? 1 : 2;
    if (chosen.empty())
        chosen.push_back (Format::wav);
    o.format = chosen.front();
    o.moreFormats = 0;
    for (std::size_t i = 1; i < chosen.size(); ++i)
        o.moreFormats |= 1u << (int) chosen[i];
    return o;
}

Options withSingleFormat (Options o, Format f)
{
    o.format = f;
    o.moreFormats = 0;
    o.midiFile = 0; // (round 190zz-b)
    return o;
}

Options withMidiOnly (Options o)
{
    o.moreFormats = 0;
    o.midiFile = 1;
    return o;
}

const char* fileExtension (const Options& o)
{
    return o.midiFile == 1 ? ".mid" : extension (o.format);
}

std::vector<Note> midiExportNotes (const Song& original)
{
    std::optional<Song> expanded; // Pattern Blocks (round 170f) export as their clips
    if (patternblocks::active (original))
        patternblocks::expandSong (expanded.emplace (original));
    // round 190y9: the Channel rack's loops (FL's loop points, and the rows with a step length of their own) play their
    // repeats; a MIDI file has no such loops, so the repeats are written out as notes, as LYNX plays them
    // (channelloops::expandSong, the engine's own expansion), as the .flp and .als exports do
    if (std::any_of (original.patterns.begin(), original.patterns.end(), [] (const Pattern& p) { return p.loopOn; }))
    {
        if (! expanded)
            expanded.emplace (original);
        channelloops::expandSong (*expanded);
    }
    const Song& song = expanded ? *expanded : original;
    std::vector<Note> out;
    const auto trackMuted = [&song] (int track) {
        return track >= 0 && track < (int) song.playlistTracks.size() && song.playlistTracks[(std::size_t) track].muted;
    };
    if (song.mode == PlayMode::song)
        for (std::size_t clipIndex = 0; clipIndex < song.playlist.size(); ++clipIndex)
        {
            const auto& c = song.playlist[clipIndex];
            if (c.kind != ClipKind::pattern || c.muted || c.length <= 0 || trackMuted (c.track) || c.pattern < 0
                || c.pattern >= (int) song.patterns.size())
                continue;
        {
            // the pattern repeats along a clip longer than it (LYNX extra stretchedClipsLoop, issue #25)
            const auto& pattern = song.patterns[(std::size_t) c.pattern];
            const auto period = std::max<std::int64_t> (1, pattern.effectiveLength (song.meter()));
            const auto repeats = stretchedClipsLoop() && c.offset + c.length > period;
            // FL's pattern clip takeover (issue #158): what plays is what is written
            const auto stopsAt = patternClipStopsAt (song, clipIndex);
            for (auto pass = repeats ? c.offset / period : 0; pass <= (repeats ? (c.offset + c.length - 1) / period : 0); ++pass)
                for (auto n : pattern.notes)
                {
                    if (repeats && n.start >= period)
                        continue;
                    const auto at = n.start + (repeats ? pass * period : 0);
                    if (n.muted || at < c.offset || at >= c.offset + c.length)
                        continue;
                    n.start = c.start + (at - c.offset);
                    if (n.start >= stopsAt)
                        continue;
                    n.length = std::max<std::int64_t> (1, std::min (n.length, c.end() - n.start));
                    out.push_back (n);
                }
        }
        }

    if (out.empty() && (song.mode != PlayMode::song || std::none_of (song.playlist.begin(), song.playlist.end(),
                                                                       [] (const Clip& c) { return c.kind == ClipKind::pattern; })))
        if (song.currentPattern >= 0 && song.currentPattern < (int) song.patterns.size())
            for (const auto& n : song.patterns[(std::size_t) song.currentPattern].notes)
                if (! n.muted)
                    out.push_back (n);

    std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    return out;
}

bool midiExportWrites (const AutomationTarget& t) noexcept
{
    return t.index >= 0
           && (t.kind == AutomationTargetKind::channelVolume || t.kind == AutomationTargetKind::channelPan
               || (t.kind == AutomationTargetKind::channelParam && (midictl::isCc (t.param) || midictl::isPitchBend (t.param))));
}

std::map<int, std::vector<MidiControllerEvent>> midiExportControllers (const Song& song, int patternIndex)
{
    std::map<int, std::vector<MidiControllerEvent>> out;
    // the target's CC / pitch bend and its MIDI channel (0 = the notes' channels); false for targets not written
    const auto controllerOf = [] (const AutomationTarget& t, int& cc, int& midiChannel) {
        if (! midiExportWrites (t))
            return false;
        midiChannel = 0;
        if (t.kind == AutomationTargetKind::channelVolume || t.kind == AutomationTargetKind::channelPan)
            cc = t.kind == AutomationTargetKind::channelVolume ? 7 : 10;
        else if (midictl::isCc (t.param))
            cc = t.param - midictl::ccBase;
        else
        {
            cc = -1;
            midiChannel = t.param - midictl::pitchBendBase + 1;
        }
        return true;
    };
    const auto valueOf = [] (int cc, float v) {
        v = std::clamp (v, 0.0f, 1.0f);
        if (cc < 0)
            return (int) std::lround (v * 16383.0f);
        if (cc == 7 || cc == 10) // (FL's import law turned round: 0…12800 = CC × 100)
            return std::clamp ((int) std::lround (v * 128.0f), 0, 127);
        return (int) std::lround (v * 127.0f);
    };
    std::map<std::tuple<int, int, int>, int> last; // (channel, cc, MIDI channel) → the value written last
    const auto add = [&] (int channel, int cc, int midiChannel, std::int64_t tick, float v) {
        const auto value = valueOf (cc, v);
        auto& at = last.try_emplace ({ channel, cc, midiChannel }, -1).first->second;
        if (at == value)
            return;
        at = value;
        out[channel].push_back ({ std::max<std::int64_t> (0, tick), cc, value, midiChannel });
    };
    // the channel's own volume / pan before anything moves them (FL's defaults are not written)
    std::set<std::pair<int, int>> automated; // (channel, cc)
    const auto noteAutomated = [&] (const AutomationTarget& t) {
        int cc = 0, mc = 0;
        if (controllerOf (t, cc, mc))
            automated.insert ({ t.index, cc });
    };
    const auto arrangement = patternIndex < 0 && song.mode == PlayMode::song
                             && std::any_of (song.playlist.begin(), song.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::pattern && ! c.muted; });
    const auto pattern = patternIndex >= 0 ? patternIndex : song.currentPattern;
    if (arrangement)
    {
        for (const auto& c : song.playlist)
            if (c.kind == ClipKind::automation && ! c.muted && c.automation >= 0 && c.automation < (int) song.automations.size())
                noteAutomated (song.automations[(std::size_t) c.automation].target);
            else if (c.kind == ClipKind::pattern && ! c.muted && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
                for (const auto& lane : song.patterns[(std::size_t) c.pattern].events)
                    noteAutomated (lane.target);
    }
    else if (pattern >= 0 && pattern < (int) song.patterns.size())
        for (const auto& lane : song.patterns[(std::size_t) pattern].events)
            noteAutomated (lane.target);
    const ChannelDef defaults;
    for (int k = 0; k < (int) song.channels.size(); ++k)
    {
        const auto& ch = song.channels[(std::size_t) k];
        if (std::abs (ch.volume - defaults.volume) > 1.0e-4f || automated.count ({ k, 7 }) != 0)
            add (k, 7, 0, 0, ch.volume);
        if (std::abs (ch.pan) > 1.0e-4f || automated.count ({ k, 10 }) != 0)
            add (k, 10, 0, 0, (ch.pan + 1.0f) * 0.5f);
    }
    struct Timed
    {
        std::int64_t tick;
        int channel, cc, midiChannel;
        float value;
    };
    std::vector<Timed> timed;
    const auto lanePart = [&] (const PatternEvents& lane, std::int64_t from, std::int64_t to, std::int64_t at) {
        int cc = 0, mc = 0;
        if (! controllerOf (lane.target, cc, mc) || lane.events.empty() || to <= from)
            return;
        timed.push_back ({ at, lane.target.index, cc, mc, lane.valueAt ((double) from) });
        for (const auto& e : lane.events)
            if (e.tick > from && e.tick < to)
                timed.push_back ({ at + (e.tick - from), lane.target.index, cc, mc, e.value });
    };
    if (arrangement)
    {
        for (const auto& c : song.playlist)
        {
            if (c.muted || c.length <= 0)
                continue;
            if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
                for (const auto& lane : song.patterns[(std::size_t) c.pattern].events)
                    lanePart (lane, c.offset, c.offset + c.length, c.start);
            if (c.kind != ClipKind::automation || c.automation < 0 || c.automation >= (int) song.automations.size())
                continue;
            const auto& a = song.automations[(std::size_t) c.automation];
            int cc = 0, mc = 0;
            if (! controllerOf (a.target, cc, mc))
                continue;
            // every 1/32 note and every point (a jump lands on its tick)
            std::vector<std::int64_t> ticks;
            for (auto t = c.start; t < c.end(); t += ppq / 8)
                ticks.push_back (t);
            for (const auto& p : a.points)
                if (const auto t = c.start + p.tick - c.offset; t > c.start && t < c.end())
                    ticks.push_back (t);
            std::sort (ticks.begin(), ticks.end());
            ticks.erase (std::unique (ticks.begin(), ticks.end()), ticks.end());
            for (const auto t : ticks)
                timed.push_back ({ t, a.target.index, cc, mc, a.playAt ((double) (t - c.start + c.offset), (double) t) });
        }
    }
    else if (pattern >= 0 && pattern < (int) song.patterns.size())
    {
        const auto& p = song.patterns[(std::size_t) pattern];
        for (const auto& lane : p.events)
            lanePart (lane, 0, std::max<std::int64_t> (1, p.effectiveLength (song.meter())), 0);
    }
    std::stable_sort (timed.begin(), timed.end(), [] (const Timed& a, const Timed& b) { return a.tick < b.tick; });
    for (const auto& e : timed)
        add (e.channel, e.cc, e.midiChannel, e.tick, e.value);
    return out;
}

std::string toText (const Options& o)
{
    std::ostringstream s;
    s << "format=" << (int) o.format << "\n"
      << "wavBits=" << o.wavBits << "\n"
      << "flacBits=" << o.flacBits << "\n"
      << "flacLevel=" << o.flacLevel << "\n"
      << "mp3Kbps=" << o.mp3Kbps << "\n";
    if (o.mp3Vbr >= 0) // (round 190yw: only when VBR is on, so constant-bitrate settings write what they wrote before)
        s << "mp3Vbr=" << o.mp3Vbr << "\n";
    s
      << "oggKbps=" << o.oggKbps << "\n"
      << "aiffBits=" << o.aiffBits << "\n"
      << "aacKbps=" << o.aacKbps << "\n"
      << "sampleRate=" << (int) o.sampleRate << "\n"
      << "dither=" << (int) o.dither << "\n"
      << "ditherV=2\n" // (round 190zb_c: the dither default became off; see fromText)
      << (o.resampling != Options {}.resampling ? "resampling=" + std::to_string (o.resampling) + "\n" : std::string())
      << "tail=" << (int) o.tail << "\n"
      << "maxTail=" << o.maxTailSeconds << "\n"
      << (o.leadSeconds > 0.0 ? "leadSilence=" + std::to_string (o.leadSeconds) + "\n" : std::string()) // (issue #508, round 190yr)
      << "range=" << (int) o.range << "\n"
      << "loops=" << o.loops << "\n"
      << "stems=" << (int) o.stems << "\n"
      << "stemsMaster=" << (o.stemsIncludeMaster ? 1 : 0) << "\n"
      << "stemsCurrent=" << (o.stemsIncludeCurrent ? 1 : 0) << "\n" // (round 190vt)
      << "normalize=" << (o.normalize ? 1 : 0) << "\n"
      << "masterEffects=" << (o.masterEffects ? 1 : 0) << "\n"
      << "insertEffects=" << (o.insertEffects ? 1 : 0) << "\n"
      << "trimPdc=" << (o.trimPdc ? 1 : 0) << "\n"
      << "hqAllPlugins=" << (o.hqAllPlugins ? 1 : 0) << "\n"
      << "pluginWarmUp=" << (o.pluginWarmUp ? 1 : 0) << "\n"
      << "showWhenDone=" << (o.showWhenDone ? 1 : 0) << "\n"
      << "disableMaxPolyphony=" << (o.disableMaxPolyphony ? 1 : 0) << "\n"
      << "moreFormats=" << o.moreFormats << "\n"
      << (o.midiFile != 0 ? "midiFile=" + std::to_string (o.midiFile) + "\n" : std::string()) // (round 190zz-b: only when set)
      << "channels=" << (int) o.channels << "\n"
      << "saveTempo=" << (o.saveTempo ? 1 : 0) << "\n"
      << "loopMarkers=" << (o.loopMarkers ? 1 : 0) << "\n"
      << "playlistMarkers=" << (o.playlistMarkers ? 1 : 0) << "\n"
      << "masterLufs=" << o.masterLufs << "\n"
      << "sections=" << (o.sections ? 1 : 0) << "\n"
      << "songSections=" << (o.songSections ? 1 : 0) << "\n"
      << (o.withVideo ? "withVideo=1\n" : "") // (issue #579, round 193c)
      << "nameTemplate=" << o.nameTemplate << "\n" // (issue #215, round 190ng)
      << "nameTemplateV=2\n"; // (issue #483, round 190xm: "$bitdepth" is the number alone; older templates are migrated)
    return s.str();
}

Options fromText (const std::string& text)
{
    const auto kv = prefs::parseKeyValues (text);
    const Options d;
    Options o;
    o.format = (Format) toInt (kv, "format", (int) d.format);
    o.wavBits = toInt (kv, "wavBits", d.wavBits);
    o.flacBits = toInt (kv, "flacBits", d.flacBits);
    o.flacLevel = toInt (kv, "flacLevel", d.flacLevel);
    o.mp3Kbps = toInt (kv, "mp3Kbps", d.mp3Kbps);
    o.mp3Vbr = toInt (kv, "mp3Vbr", d.mp3Vbr); // (round 190yw; absent = constant bitrate, as before)
    o.oggKbps = toInt (kv, "oggKbps", d.oggKbps);
    o.aiffBits = toInt (kv, "aiffBits", d.aiffBits);
    o.aacKbps = toInt (kv, "aacKbps", d.aacKbps);
    o.sampleRate = toDouble (kv, "sampleRate", d.sampleRate);
    o.dither = (DitherMode) toInt (kv, "dither", (int) d.dither);
    // round 190zb_c: before "ditherV", every save wrote the old default (TPDF + noise shaping) whether or not it was
    // chosen: that value reads as the new default (off, FL's); TPDF alone was a choice and stays
    if (kv.find ("ditherV") == kv.end() && o.dither == DitherMode::shaped)
        o.dither = d.dither;
    o.resampling = toInt (kv, "resampling", d.resampling);
    o.tail = (TailMode) toInt (kv, "tail", (int) d.tail);
    o.maxTailSeconds = toDouble (kv, "maxTail", d.maxTailSeconds);
    o.leadSeconds = toDouble (kv, "leadSilence", d.leadSeconds); // (issue #508, round 190yr)
    o.range = (Range) toInt (kv, "range", (int) d.range);
    o.loops = toInt (kv, "loops", d.loops);
    o.stems = (Stems) toInt (kv, "stems", (int) d.stems);
    o.stemsIncludeMaster = toInt (kv, "stemsMaster", d.stemsIncludeMaster ? 1 : 0) != 0;
    o.stemsIncludeCurrent = toInt (kv, "stemsCurrent", d.stemsIncludeCurrent ? 1 : 0) != 0; // (round 190vt)
    o.normalize = toInt (kv, "normalize", d.normalize ? 1 : 0) != 0;
    o.masterEffects = toInt (kv, "masterEffects", d.masterEffects ? 1 : 0) != 0;
    o.insertEffects = toInt (kv, "insertEffects", d.insertEffects ? 1 : 0) != 0;
    o.trimPdc = toInt (kv, "trimPdc", d.trimPdc ? 1 : 0) != 0;
    o.hqAllPlugins = toInt (kv, "hqAllPlugins", d.hqAllPlugins ? 1 : 0) != 0;
    o.pluginWarmUp = toInt (kv, "pluginWarmUp", d.pluginWarmUp ? 1 : 0) != 0;
    o.showWhenDone = toInt (kv, "showWhenDone", d.showWhenDone ? 1 : 0) != 0;
    o.disableMaxPolyphony = toInt (kv, "disableMaxPolyphony", d.disableMaxPolyphony ? 1 : 0) != 0;
    o.moreFormats = (std::uint32_t) std::clamp (toInt (kv, "moreFormats", 0), 0, (int) allFormatsMask);
    o.midiFile = toInt (kv, "midiFile", d.midiFile); // (round 190zz-b)
    o.channels = (Channels) toInt (kv, "channels", (int) d.channels);
    o.saveTempo = toInt (kv, "saveTempo", d.saveTempo ? 1 : 0) != 0;
    o.loopMarkers = toInt (kv, "loopMarkers", d.loopMarkers ? 1 : 0) != 0;
    o.playlistMarkers = toInt (kv, "playlistMarkers", d.playlistMarkers ? 1 : 0) != 0;
    o.masterLufs = toDouble (kv, "masterLufs", d.masterLufs);
    o.sections = toInt (kv, "sections", d.sections ? 1 : 0) != 0;
    o.songSections = toInt (kv, "songSections", d.songSections ? 1 : 0) != 0; // (round 190ol)
    o.withVideo = toInt (kv, "withVideo", d.withVideo ? 1 : 0) != 0; // (issue #579, round 193c)
    if (const auto it = kv.find ("nameTemplate"); it != kv.end() && ! it->second.empty())
        o.nameTemplate = it->second;
    if (kv.find ("nameTemplateV") == kv.end()) // (issue #483: saved before 0.1.35, "$bitdepth" meant "24bit")
        o.nameTemplate = exportnaming::migrateBitDepth483 (o.nameTemplate);
    return clamped (o);
}

bool hasSelection (const Song& song) noexcept
{
    return song.loopEnd > song.loopStart && song.loopStart >= 0;
}

std::vector<std::pair<std::int64_t, std::int64_t>> exportSpans (const Song& song)
{
    auto spans = exportSpansFlActions (song);
    // LYNX extra (issue #304, round 190sv; REAPER's =START / =END): the song range is cut to the markers named so
    const auto from = markers::rangeMarkerStart (song), toMarker = markers::rangeMarkerEnd (song);
    if (from < 0 && toMarker < 0)
        return spans;
    const auto start = std::max<std::int64_t> (from, 0);
    const auto stop = toMarker > start ? toMarker : std::max<std::int64_t> (song.songLength(), start);
    if (stop > song.songLength() && ! spans.empty()) // (=END after the last clip: the render goes on to it)
        spans.back().second = std::max (spans.back().second, stop);
    std::vector<std::pair<std::int64_t, std::int64_t>> cut;
    for (const auto& [a, b] : spans)
        if (std::min (b, stop) > std::max (a, start))
            cut.push_back ({ std::max (a, start), std::min (b, stop) });
    if (cut.empty())
        cut.push_back ({ start, start });
    return cut;
}

std::vector<std::pair<std::int64_t, std::int64_t>> exportSpansFlActions (const Song& song)
{
    const auto end = song.songLength();
    if (! song.exportMarkers || end <= 0)
        return { { 0, std::max<std::int64_t> (end, 0) } };
    const auto plan = makeMarkerPlan (song, false); // (the export leaves the LYNX command markers out, issue #304)
    std::vector<std::pair<std::int64_t, std::int64_t>> spans;
    auto pos = std::clamp<std::int64_t> (plan.start, 0, end); // (the first Start marker; none: bar 1)
    bool jumped = false;
    for (int guard = 0; guard <= MarkerPlan::maxJumps && pos < end; ++guard)
    {
        // the next Marker skip after `pos` — or on it, when a skip landed there: skips chain (Raubana's skips at 30720,
        // 43008 and 49152 each land on the next one; FL's render plays none of those sections). FL's render does not stop
        // at a Marker pause [EXEC: Raubana with its pause at 53760 ticks renders as without it] and cannot follow a marker
        // loop, which jumps back
        const MarkerJump* next = nullptr;
        for (int i = 0; i < plan.count && next == nullptr; ++i)
        {
            const auto& j = plan.jumps[(std::size_t) i];
            if ((j.at > pos || (jumped && j.at == pos)) && j.at < end && j.kind != MarkerJump::Kind::pause && j.to > j.at)
                next = &j;
        }
        if (next == nullptr)
            break;
        if (next->at > pos)
            spans.push_back ({ pos, next->at });
        pos = next->to;
        jumped = true;
    }
    if (pos < end)
        spans.push_back ({ pos, end });
    if (spans.empty())
        spans.push_back ({ 0, 0 });
    return spans;
}

Song makeRenderSong (const Song& original, const Options& o, std::int64_t tailTicks, std::int64_t& musicTicks, std::int64_t& loopTicks)
{
    // FL's legacy Pattern Blocks (round 170f) are rendered as the clips they play as
    std::optional<Song> expanded;
    if (patternblocks::active (original))
        patternblocks::expandSong (expanded.emplace (original));
    const Song& song = expanded ? *expanded : original;
    Song base = song;
    base.auditionLane = base.auditionComp = -1; // an audition is for listening: an export renders what the song plays (round 177c)
    std::int64_t length = 0;

    // round 190pr (Song::exportMarkers): FL's export of the song follows its Start marker and Marker skips
    const auto spans = o.range == Range::song ? exportSpans (song) : std::vector<std::pair<std::int64_t, std::int64_t>> {};
    const auto rangeMarkers = o.range == Range::song && (markers::rangeMarkerStart (song) >= 0 || markers::rangeMarkerEnd (song) >= 0); // (issue #304)
    const auto followsMarkers = spans.size() > 1 || (spans.size() == 1 && spans.front().first > 0) || rangeMarkers;
    if ((o.range == Range::selection && hasSelection (song)) || followsMarkers)
    {
        const auto pieces = followsMarkers ? spans : std::vector<std::pair<std::int64_t, std::int64_t>> { { song.loopStart, song.loopEnd } };
        std::vector<Clip> cropped;
        // by start (the same start: the list's order): clips of a pattern cut at `from` all start there, and the one that
        // started last must stay the later one (FL's pattern clip takeover, issue #158)
        auto ordered = song.playlist;
        std::stable_sort (ordered.begin(), ordered.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });

        std::int64_t at = 0; // where the piece goes in the export
        for (const auto& [from, to] : pieces)
        {
            for (auto clip : ordered)
            {
                if (clip.end() <= from || clip.start >= to || clip.length <= 0)
                    continue;
                if (clip.start < from)
                    clip = splitClip (clip, from);
                if (clip.end() > to)
                    splitClip (clip, to); // keeps the head
                clip.start += at - from;
                cropped.push_back (clip);
            }
            at += to - from;
        }
        const auto from = (std::int64_t) 0, to = at;
        base.playlist = std::move (cropped);
        base.mode = PlayMode::song;
        std::int64_t ignored = 0;
        base = makeExportSong (base, true, 0, ignored);
        length = to - from;

        if (base.playlist.empty()) // nothing in the selection: a silent pass of the right length
        {
            base.patterns.emplace_back().name = "(silence)";
            Clip silent;
            silent.pattern = (int) base.patterns.size() - 1;
            silent.length = length;
            base.playlist.push_back (silent);
        }
    }
    else
        base = makeExportSong (song, o.range == Range::song || (o.range == Range::selection), 0, length);
        base.auditionLane = base.auditionComp = -1; // (made from the song again: the audition stays out)

    length = std::max<std::int64_t> (1, length);
    loopTicks = length;

    // the range repeated: copies of the clips shifted by one pass each
    const auto loops = std::clamp (o.loops, 1, 16);
    if (loops > 1)
    {
        const auto once = base.playlist;
        for (int k = 1; k < loops; ++k)
            for (auto clip : once)
            {
                clip.start += length * k;
                base.playlist.push_back (clip);
            }
    }

    musicTicks = length * loops;
    // (round 191k-A: FL's stop one tick before the end only for the whole song once, as FL's render; makeExportSong set it)
    if (o.range != Range::song || followsMarkers || loops > 1)
        base.flRenderStop = base.flRenderEnd = 0;

    // the tail: an empty pattern after the music (plus a bar of slack, like makeExportSong)
    if (tailTicks > 0)
    {
        base.patterns.emplace_back().name = "(tail)";
        Clip tail;
        tail.pattern = (int) base.patterns.size() - 1;
        tail.start = musicTicks;
        tail.length = tailTicks + base.barTicks();
        base.playlist.push_back (tail);
    }

    if (! o.masterEffects && ! base.mixer.empty())
        base.mixer[0].effects.clear();
    if (! o.insertEffects)
        for (std::size_t t = 1; t < base.mixer.size(); ++t)
            base.mixer[t].effects.clear();

    if (o.disableMaxPolyphony) // FL: every channel's Max polyphony becomes 0 (no limit) for the render
        for (auto& c : base.channels)
            c.maxPolyphony = 0;

    // The rendered song plays straight through: marker loops / skips / pauses and the Start / Loop markers act only while
    // playing live (REA_rodada165f-markers §1.3). Round 190pr (Song::exportMarkers, FL 2026's /R renders of its demos): the
    // Start and skip markers already chose the spans above, so they too are plain markers here
    for (auto& a : base.arrangements)
        for (auto& m : a.markers)
            if (m.action == Marker::markerLoop || m.action == Marker::markerSkip || m.action == Marker::markerPause
                || m.action == Marker::songLoop || m.action == Marker::start)
                m.action = Marker::none;

    base.mode = PlayMode::song;
    base.loopStart = base.loopEnd = 0;
    return base;
}

std::vector<int> stemTracks (const Song& song)
{
    const auto n = (int) song.mixer.size();
    // round 190gh (B7): the inserts extra outputs feed (a multi-output instrument's, a Patcher's, an effect's sends)
    std::set<int> fed;
    for (const auto& c : song.channels)
    {
        if (c.instrument == InstrumentKind::plugin)
            for (const auto& route : c.plugin.outputs)
                if (route.offset != 0 && (route.active != 0 || c.plugin.processInactive))
                    fed.insert (c.mixerTrack + route.offset);
        if (c.instrument == InstrumentKind::fpc)
            if (const auto kit = fpc::read (c.pluginState))
                for (const auto& pad : kit->pads)
                    if (pad.output != 0)
                        fed.insert (c.mixerTrack + pad.output);
        if (c.instrument == InstrumentKind::patcher)
            for (std::size_t k = 0; k < c.patcher.outputTracks.size(); ++k)
                fed.insert (c.patcher.outputTracks[k] >= 0 ? c.patcher.outputTracks[k] : c.mixerTrack + (int) k + 1);
    }
    for (int src = 1; src < n; ++src)
        for (const auto& tap : fruitySendsOf (song, src))
            fed.insert (tap.target);

    std::vector<int> out;
    for (int t = 1; t < n; ++t)
    {
        auto used = fed.count (t) > 0 || std::any_of (song.channels.begin(), song.channels.end(), [t] (const ChannelDef& c) { return c.mixerTrack == t; });
        for (int src = 1; src < n && ! used; ++src)
            used = src != t && song.routes (src, t);
        if (used)
            out.push_back (t);
    }
    return out;
}

std::vector<int> stemTracks (const Song& song, const std::vector<int>& only)
{
    if (only.empty())
        return stemTracks (song);
    std::vector<int> out;
    for (auto t : only)
        if (t > 0 && t < (int) song.mixer.size())
            out.push_back (t);
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

std::vector<int> stemChannels (const Song& original, Range range)
{
    std::optional<Song> expanded; // Pattern Blocks (round 170f) count as their clips
    if (patternblocks::active (original))
        patternblocks::expandSong (expanded.emplace (original));
    const Song& song = expanded ? *expanded : original;
    std::set<int> used;
    auto addPattern = [&] (int p) {
        if (p < 0 || p >= (int) song.patterns.size())
            return;
        for (const auto& n : song.patterns[(std::size_t) p].notes)
            used.insert (n.channel);
    };

    if (range == Range::pattern || song.playlist.empty())
        addPattern (song.currentPattern);
    else
        for (const auto& c : song.playlist)
        {
            if (c.muted || song.isTrackMuted (c.track))
                continue;
            if (c.kind == ClipKind::pattern)
                addPattern (c.pattern);
            else if (c.kind == ClipKind::audio)
                used.insert (c.channel);
        }

    std::vector<int> out;
    for (auto c : used)
        if (c >= 0 && c < (int) song.channels.size() && ! song.channels[(std::size_t) c].muted)
            out.push_back (c);
    return out;
}

Song makeChannelStemSong (const Song& song, int channel, bool dry)
{
    Song out = song;
    for (int c = 0; c < (int) out.channels.size(); ++c)
        if (c != channel)
            out.channels[(std::size_t) c].muted = true;
    if (dry && channel >= 0 && channel < (int) out.channels.size())
    {
        const auto t = out.channels[(std::size_t) channel].mixerTrack;
        if (t > 0 && t < (int) out.mixer.size())
        {
            auto& track = out.mixer[(std::size_t) t];
            track.sends.clear();
            if (! track.toMaster)
            {
                track.toMaster = true;
                track.masterLevel = 1.0f;
            }
        }
    }
    return out;
}

std::string stemFileName (const std::string& base, int number, const std::string& name, const char* ext)
{
    // issue #215 (round 190ng): a name made with "$track" / "$insert" (core/ExportNaming.h) is filled per stem
    if (exportnaming::hasStemWildcard (base))
    {
        exportnaming::Context c;
        c.track = name.empty() ? "Insert " + std::to_string (number) : name;
        return exportnaming::sanitise (exportnaming::substitute (base, c, 1)) + ext; // (the rest was filled before the file dialog)
    }
    std::string clean;
    for (auto ch : name)
        clean += std::string ("<>:\"/\\|?*").find (ch) != std::string::npos || (unsigned char) ch < 32 ? '_' : ch;
    while (! clean.empty() && (clean.back() == ' ' || clean.back() == '.'))
        clean.pop_back();
    return base + " - " + std::to_string (number) + (clean.empty() ? "" : " " + clean) + ext;
}

// --- "Split mixer tracks" in one render (round 190gj) ----------------------------------------------------------------
namespace
{
// a slot that acts outside its insert (moves other controls, plays through hardware): when its insert is heard in one
// render and silenced in the other, what it does differs (RackRenderer's canMeterSilenced list)
bool actsOutside (const EffectSlot& slot) noexcept
{
    switch (slot.kind)
    {
        case EffectKind::hardwareInsert:
        case EffectKind::formulaController:
        case EffectKind::xyController:
        case EffectKind::xyzController:
        case EffectKind::controlSurface:
        case EffectKind::peakController:
            return true;
        case EffectKind::patcher:
            return patcher::usesHardwareIo (slot.patcher);
        default:
            return false;
    }
}

// whoever's audio reaches insert `t`: routes and sends, slot sends (Fruity Send, Transmitter, a hosted effect's routed
// outputs), and the side inputs of its effects (side-chains, Connections)
std::vector<int> sourcesOf (const Song& song, int t)
{
    const auto n = (int) song.mixer.size();
    std::vector<int> out;
    for (int src = 1; src < n; ++src)
    {
        if (src == t)
            continue;
        auto feeds = song.routes (src, t);
        for (const auto& fx : song.mixer[(std::size_t) src].effects)
            for (int o = 0; o < maxSlotSends && ! feeds; ++o)
                feeds = slotSendTarget (fx, o) == t;
        if (! feeds)
            for (const auto& tap : fruitySendsOf (song, src))
                feeds = feeds || tap.target == t;
        if (feeds)
            out.push_back (src);
    }
    for (const auto& fx : song.mixer[(std::size_t) t].effects)
    {
        const auto c = slotConnections (song, t, fx);
        for (const auto source : { fx.sidechain, fx.sidechain2, c.routed ? c.mainSource : -1, c.routed ? c.sideSource : -1 })
            if (source > 0 && source < n && source != t)
                out.push_back (source);
    }
    return out;
}

// every insert whose audio can reach `t` (t itself not included unless a loop brings it back)
std::vector<char> closureOf (const Song& song, int t)
{
    std::vector<char> seen (song.mixer.size(), 0);
    std::vector<int> stack { t };
    while (! stack.empty())
    {
        const auto u = stack.back();
        stack.pop_back();
        for (const auto src : sourcesOf (song, u))
            if (! seen[(std::size_t) src])
            {
                seen[(std::size_t) src] = 1;
                stack.push_back (src);
            }
    }
    return seen;
}

// audible in a render of `song`: its solo state and its VCAs (RackState::mixerAudible)
std::vector<char> audibleIn (const Song& song)
{
    const auto solo = song.soloAudible();
    std::vector<char> out (song.mixer.size(), 1);
    for (std::size_t t = 0; t < out.size() && t < solo.size(); ++t)
        out[t] = solo[t] && (t == 0 || ! mixerops::vcaMuted (song, (int) t)) ? 1 : 0;
    return out;
}

bool onMaster (const AutomationTarget& t) noexcept
{
    return refs::targetsInsert (t) && t.index == 0;
}

bool isRouteToMaster (const AutomationTarget& t, int from) noexcept
{
    return t.kind == AutomationTargetKind::mixerSend && t.index == from && t.slot == 0;
}
} // namespace

StemTap planStemTap (const Song& shared, int track, const std::vector<int>& channelLatency,
                     const std::vector<std::vector<int>>& slotLatency, double sampleRate)
{
    StemTap out;
    auto fail = [&out] (const char* why) {
        out.ok = false;
        out.why = why;
        out.inputs.clear();
        return out;
    };
    const auto n = (int) shared.mixer.size();
    if (track <= 0 || track >= n)
        return fail ("not an insert");
    if (std::any_of (shared.mixer.begin(), shared.mixer.end(), [] (const MixerTrack& m) { return m.solo; }))
        return fail ("a solo in the shared render");
    // the engine plays stand-ins / frozen audio as a projection of the song, made per render
    if (standins::hasAny (shared))
        return fail ("stand-ins or frozen channels");
    if (shared.mixer[(std::size_t) track].muted)
        return fail ("the insert is muted (its own render plays it)");
    // round 190my: FL's Current track renders on the mixer's selected track (each render takes it from there)
    if (std::any_of (shared.mixer.begin(), shared.mixer.end(), [] (const MixerTrack& m) { return m.current && ! m.effects.empty(); }))
        return fail ("the Current track");

    // the stem render takes the Master's events and effects out: its blocks would be cut differently, and what the
    // Master's effects control is not in it (round 190wr: the Master's automation clips no longer count — makeBounceSong
    // keeps the song's automation chunks and FL tick cuts without them, so the two renders cut the same pieces)
    for (const auto& p : shared.patterns)
        for (const auto& lane : p.events)
            if (onMaster (lane.target))
                return fail ("the Master has pattern events");
    for (const auto& m : shared.modulators)
        for (const auto& r : m.routes)
            if (onMaster (r.target))
                return fail ("the Master is modulated");
    for (const auto& fx : shared.mixer[0].effects)
        if (actsOutside (fx))
            return fail ("a controller on the Master");
    for (int u = 0; u < n; ++u)
        for (const auto& tap : fruitySendsOf (shared, u))
            if (tap.target == 0)
                return fail ("a slot sends to the Master");
    if (! fruitySendsOf (shared, 0).empty())
        return fail ("the Master sends");

    const auto stem = makeBounceSong (shared, track);
    const auto heardShared = audibleIn (shared);
    const auto heardStem = audibleIn (stem);

    // controllers on inserts heard in one render and not in the other move their targets differently
    for (int u = 1; u < n; ++u)
        if (heardShared[(std::size_t) u] != heardStem[(std::size_t) u])
            for (const auto& fx : shared.mixer[(std::size_t) u].effects)
                if (actsOutside (fx))
                    return fail ("a controller on an insert the stem render silences");

    // the routes that carry sound into the stem render's Master: each must put out the same as in the shared render —
    // everything that reaches it heard (or silenced) alike, and not the insert's sends (the stem render has none)
    std::vector<char> feedsMaster ((std::size_t) n, 0);
    for (int u = 1; u < n; ++u)
    {
        const auto& m = stem.mixer[(std::size_t) u];
        if (! m.toMaster || m.muted || ! heardStem[(std::size_t) u])
            continue;
        feedsMaster[(std::size_t) u] = 1;
        const auto reach = closureOf (shared, u);
        if (reach[(std::size_t) u])
            return fail ("a loop in the routing");
        if (u != track && reach[(std::size_t) track])
            return fail ("an insert fed by this one also goes to the Master");
        for (int m2 = 1; m2 < n; ++m2)
            if (reach[(std::size_t) m2] && heardShared[(std::size_t) m2] != heardStem[(std::size_t) m2])
            {
                // (typically a side-chain: the stem render solos the insert with what routes into it, not its keys)
                fail ("");
                out.why = "insert " + std::to_string (m2) + " (" + shared.mixer[(std::size_t) m2].name + ") reaches insert " + std::to_string (u)
                          + " (a side-chain or a connection), and the stem's own render silences it";
                return out;
            }
        if (! heardShared[(std::size_t) u])
            return fail ("an input silenced in the shared render");
        for (const auto& a : shared.automations)
            if (isRouteToMaster (a.target, u))
                return fail ("an automated route to the Master");
        for (const auto& p : shared.patterns)
            for (const auto& lane : p.events)
                if (isRouteToMaster (lane.target, u))
                    return fail ("an automated route to the Master");
        for (const auto& m3 : shared.modulators)
            for (const auto& r : m3.routes)
                if (isRouteToMaster (r.target, u))
                    return fail ("a modulated route to the Master");
    }

    const auto planShared = computePdc (shared, channelLatency, slotLatency, sampleRate);
    const auto planStem = computePdc (stem, channelLatency, slotLatency, sampleRate);
    // the Master's own channels: delayed to the Master's alignment, which the stem render may have elsewhere
    for (std::size_t c = 0; c < shared.channels.size(); ++c)
        if (std::clamp (shared.channels[c].mixerTrack, 0, std::max (0, n - 1)) == 0 && c < planShared.channelDelay.size()
            && c < planStem.channelDelay.size() && planShared.channelDelay[c] != planStem.channelDelay[c])
            return fail ("the Master's own channels are compensated differently");
    // VFX Script sees the song end at the render's trimmed music end: the same block in both renders, or not at all
    if (planStem.total != planShared.total
        && std::any_of (shared.channels.begin(), shared.channels.end(), [] (const ChannelDef& c) {
               return c.instrument == InstrumentKind::vfx || c.instrument == InstrumentKind::patcher;
           }))
        return fail ("a VFX channel and another latency");

    for (const auto u : stem.mixerOrder())
        if (u > 0 && u < n && feedsMaster[(std::size_t) u])
        {
            const auto& delays = planStem.sendDelay[(std::size_t) u];
            out.inputs.push_back ({ u, stem.mixer[(std::size_t) u].masterLevel, delays.empty() ? 0 : delays[0] });
        }
    out.latency = planStem.total;
    out.ok = true;
    return out;
}

StemMixer::StemMixer (const StemTap& p) : plan (p)
{
    for (const auto& in : plan.inputs)
        lines.push_back (in.delay > 0 ? std::make_unique<DelayLine> (in.delay) : nullptr);
}

StemMixer::StemMixer (StemMixer&&) noexcept = default;
StemMixer::~StemMixer() = default;

void StemMixer::mix (const float* masterL, const float* masterR, const float* const* tapLeft, const float* const* tapRight, float* outL,
                     float* outR, int n) noexcept
{
    // the stem render's Master input: its channels first (cleared, then summed), then its routes (pullInputs)
    for (int i = 0; i < n; ++i)
    {
        outL[i] = masterL != nullptr ? masterL[i] : 0.0f;
        outR[i] = masterR != nullptr ? masterR[i] : 0.0f;
    }
    for (std::size_t k = 0; k < plan.inputs.size(); ++k)
    {
        const auto level = plan.inputs[k].level;
        const auto* sl = tapLeft[k];
        const auto* sr = tapRight[k];
        if (lines[k] != nullptr)
        {
            lines[k]->mixInto (sl, sr, level, outL, outR, n);
            continue;
        }
        for (int i = 0; i < n; ++i)
        {
            outL[i] += sl[i] * level;
            outR[i] += sr[i] * level;
        }
    }
}

// --- one file per marker section (round 190ap) ----------------------------------------------------------------------
namespace
{
std::string legalName (const std::string& name)
{
    std::string clean;
    for (auto ch : name)
        clean += std::string ("<>:\"/\\|?*").find (ch) != std::string::npos || (unsigned char) ch < 32 ? '_' : ch;
    while (! clean.empty() && (clean.back() == ' ' || clean.back() == '.'))
        clean.pop_back();
    const auto first = clean.find_first_not_of (' ');
    return first == std::string::npos ? std::string() : clean.substr (first);
}

std::string lowerAscii (std::string s)
{
    for (auto& c : s)
        c = (char) std::tolower ((unsigned char) c);
    return s;
}
} // namespace

namespace
{
// a name no file can be called by: nothing, or only spaces and dots (round 193c: such a section is "Section 2", "Marker 3")
bool blankName (const std::string& name) { return name.find_first_not_of (" .") == std::string::npos; }
} // namespace

std::vector<Section> markerSections (const Song& song)
{
    std::vector<Section> out;
    const auto end = song.songLength();
    if (end <= 0)
        return out;
    // the plain markers inside the song, in order, one per place (the first of several at one tick names it)
    std::vector<Section> cuts;
    int index = 0;
    for (const auto& m : song.markers())
    {
        ++index;
        if (m.action != Marker::none || m.isSignature() || m.tick < 0 || m.tick >= end)
            continue;
        cuts.push_back ({ blankName (m.name) ? "Marker " + std::to_string (index) : m.name, m.tick, 0, ! m.notExported });
    }
    std::stable_sort (cuts.begin(), cuts.end(), [] (const Section& a, const Section& b) { return a.start < b.start; });
    cuts.erase (std::unique (cuts.begin(), cuts.end(), [] (const Section& a, const Section& b) { return a.start == b.start; }), cuts.end());
    if (cuts.empty())
        return out;
    if (cuts.front().start > 0)
        out.push_back ({ "Start", 0, cuts.front().start, ! song.startNotExported() });
    for (std::size_t i = 0; i < cuts.size(); ++i)
        out.push_back ({ cuts[i].name, cuts[i].start, i + 1 < cuts.size() ? cuts[i + 1].start : end, cuts[i].exported });
    return out;
}

Song makeSectionSong (const Song& song, const Section& section)
{
    auto copy = song;
    copy.loopStart = section.start;
    copy.loopEnd = section.end;
    return copy;
}

Options sectionOptions (Options o)
{
    o.range = Range::selection;
    o.loops = 1;
    o.sections = false;
    o.songSections = false;
    return o;
}

bool exportsSections (const Song& song, const Options& o)
{
    return (o.sections || o.songSections) && o.range == Range::song && ! o.master && ! allSections (song, o).empty();
}

std::vector<Section> laneSections (const Song& song)
{
    std::vector<Section> out;
    for (const auto& s : song.sections())
        if (s.length > 0)
            out.push_back ({ blankName (s.name) ? "Section " + std::to_string (out.size() + 1) : s.name, s.start, s.end(), ! s.notExported });
    return out;
}

std::vector<Section> allSections (const Song& song, const Options& o)
{
    if (o.songSections)
        return laneSections (song);
    return o.sections ? markerSections (song) : std::vector<Section>();
}

std::vector<Section> exportSections (const Song& song, const Options& o)
{
    auto list = allSections (song, o);
    std::erase_if (list, [] (const Section& s) { return ! s.exported; });
    return list;
}

void tickSections (Song& song, const Options& o, const std::vector<bool>& on)
{
    const auto list = allSections (song, o);
    for (std::size_t i = 0; i < list.size() && i < on.size(); ++i)
    {
        if (o.songSections)
        {
            for (auto& s : song.sections())
                if (s.length > 0 && s.start == list[i].start)
                    s.notExported = ! on[i];
            continue;
        }
        // (several markers at one place are one section: all of them, so it stays when the first one goes)
        auto found = false;
        for (auto& m : song.markers())
            if (m.tick == list[i].start && m.action == Marker::none && ! m.isSignature())
                m.notExported = ! on[i], found = true;
        if (! found) // ("Start": before the first marker)
            song.setStartNotExported (! on[i]);
    }
}

std::vector<std::string> sectionFileNames (const std::string& base, const std::vector<Section>& sections)
{
    std::vector<std::string> names;
    if (! exportnaming::hasSectionWildcard (base))
    {
        for (std::size_t i = 0; i < sections.size(); ++i)
            names.push_back (sectionBaseName (base, (int) i + 1, (int) sections.size(), sections[i].name));
        return names;
    }
    // what Windows and macOS can take for one file: "rain" and "Rain", "\xc3\x84" and "\xc3\xa4", one accent written in two ways
    // (names that differ in an accent alone count as the same too: a number too many does no harm, a lost file does)
    const auto key = [] (const std::string& name) {
        auto k = actionsearch::fold (name);
        for (auto& c : k)
            c = c >= 0x1E00 && c <= 0x1EFF ? (c | 1) : c == 0x386 ? 0x3AC : c >= 0x388 && c <= 0x38A ? c + 37 : c == 0x38C ? 0x3CC : c == 0x38E || c == 0x38F ? c + 63 : c == 0x3C2 ? 0x3C3 : c;
        return k;
    };
    exportnaming::Context c;
    const auto nameOf = [&] (const Section& s, int n) {
        auto part = s.name; // (a name cut at its end by the file name's limit would lose its number)
        if (part.size() > 100)
        {
            auto cut = (std::size_t) 100;
            while (cut > 0 && ((unsigned char) part[cut] & 0xC0) == 0x80) // (not inside a UTF-8 sequence)
                --cut;
            part.resize (cut);
        }
        c.section = part + (n > 1 ? " " + std::to_string (n) : std::string());
        return exportnaming::sanitise (exportnaming::substituteOnly (base, c, "section"));
    };
    std::set<std::u32string> own, taken; // the sections' own names; what is given away
    for (const auto& s : sections)
        own.insert (key (nameOf (s, 1)));
    for (const auto& s : sections)
        for (int n = 1;; ++n) // (a number that makes another section's own name is left out: "Rain 2" is the section called that)
        {
            const auto name = nameOf (s, n);
            const auto k = key (name);
            if ((taken.count (k) != 0 || (n > 1 && own.count (k) != 0)) && n < 10000)
                continue;
            taken.insert (k);
            names.push_back (name);
            break;
        }
    return names;
}

std::string sectionBaseName (const std::string& base, int number, int count, const std::string& name)
{
    char digits[16];
    std::snprintf (digits, sizeof (digits), count >= 100 ? "%03d" : "%02d", number);
    const auto clean = legalName (name);
    return base + " - " + digits + (clean.empty() ? "" : " " + clean);
}

bool includesCurrentStem (const Song& song, const Options& o)
{
    return o.stemsIncludeCurrent && o.stems == Stems::mixerTracks && mixerops::currentTrack (song) > 0;
}

Song currentStemSong (const Song& song, int source)
{
    const auto c = mixerops::currentTrack (song);
    auto out = song;
    if (c <= 0)
        return out;
    // FL (round 190mv): the Master is the source while the Master or the Current track itself is selected
    const auto src = source <= 0 || source == c || source >= (int) song.mixer.size() ? 0 : source;
    auto& chain = out.mixer[(std::size_t) src].effects;
    for (const auto& fx : song.mixer[(std::size_t) c].effects)
        if ((int) chain.size() < maxEffectSlots)
            chain.push_back (fx);
    out.mixer[(std::size_t) c].effects.clear();
    return src > 0 ? makeBounceSong (out, src) : out;
}

int fileCount (const Song& song, const Options& o, const std::vector<int>& onlyTracks)
{
    const auto perRender = (int) formatsOf (o).size();
    const auto parts = [&] (const Song& s, const Options& with) {
        if (with.stems == Stems::none)
            return 1;
        const auto stems = with.stems == Stems::mixerTracks ? (int) stemTracks (s, onlyTracks).size() : (int) stemChannels (s, with.range).size();
        return stems + (with.stemsIncludeMaster ? 1 : 0) + (includesCurrentStem (s, with) ? 1 : 0);
    };
    if (! exportsSections (song, o))
        return parts (song, o) * perRender;
    int files = 0;
    for (const auto& section : exportSections (song, o))
        files += parts (makeSectionSong (song, section), sectionOptions (o));
    return files * perRender;
}

// --- export presets (round 190ap) -------------------------------------------------------------------------------------
std::string cleanPresetName (const std::string& name)
{
    std::string s;
    for (const auto c : name)
        s += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
    const auto trim = [] (std::string& t) {
        const auto first = t.find_first_not_of (' ');
        t = first == std::string::npos ? std::string() : t.substr (first, t.find_last_not_of (' ') - first + 1);
    };
    trim (s);
    // ("[x]" is a block's header in the file)
    while (! s.empty() && s.front() == '[')
        s.erase (s.begin());
    while (! s.empty() && s.back() == ']')
        s.pop_back();
    trim (s);
    if (s.size() > 60)
    {
        auto cut = (std::size_t) 60;
        while (cut > 0 && ((unsigned char) s[cut] & 0xC0) == 0x80)
            --cut;
        s = s.substr (0, cut);
        trim (s);
    }
    return s;
}

std::string presetsToText (const std::vector<Preset>& presets)
{
    std::string text;
    for (const auto& p : presets)
        if (const auto name = cleanPresetName (p.name); ! name.empty())
            text += "[" + name + "]\n" + toText (p.options) + "\n";
    return text;
}

std::vector<Preset> presetsFromText (const std::string& text)
{
    std::vector<Preset> out;
    std::string name, block;
    const auto flush = [&] {
        if (! name.empty())
            out = withPreset (std::move (out), { name, fromText (block) });
        name.clear();
        block.clear();
    };
    std::size_t at = 0;
    while (at <= text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        at = end + 1;
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.size() >= 2 && line.front() == '[' && line.back() == ']')
        {
            flush();
            name = cleanPresetName (line.substr (1, line.size() - 2));
        }
        else if (! name.empty())
            block += line + "\n";
    }
    flush();
    return out;
}

std::vector<Preset> withPreset (std::vector<Preset> presets, Preset preset)
{
    preset.name = cleanPresetName (preset.name);
    if (preset.name.empty())
        return presets;
    // (a preset is a set of choices for any project: the one-off parts of an export do not belong to it)
    preset.options.master = false;
    preset.options = clamped (preset.options);
    presets = withoutPreset (std::move (presets), preset.name);
    presets.push_back (std::move (preset));
    std::stable_sort (presets.begin(), presets.end(), [] (const Preset& a, const Preset& b) {
        const auto la = lowerAscii (a.name), lb = lowerAscii (b.name);
        return la != lb ? la < lb : a.name < b.name;
    });
    return presets;
}

std::vector<Preset> withoutPreset (std::vector<Preset> presets, const std::string& name)
{
    const auto wanted = lowerAscii (cleanPresetName (name));
    presets.erase (std::remove_if (presets.begin(), presets.end(), [&] (const Preset& p) { return lowerAscii (p.name) == wanted; }), presets.end());
    return presets;
}

std::vector<Preset> withPresetRenamed (std::vector<Preset> presets, const std::string& from, const std::string& to)
{
    const auto name = cleanPresetName (to);
    const auto wanted = lowerAscii (cleanPresetName (from));
    const auto it = std::find_if (presets.begin(), presets.end(), [&] (const Preset& p) { return lowerAscii (p.name) == wanted; });
    if (name.empty() || it == presets.end())
        return presets;
    auto renamed = *it;
    renamed.name = name;
    presets.erase (it);
    return withPreset (std::move (presets), std::move (renamed));
}

std::string lastExportToText (const LastExport& last)
{
    std::string file;
    for (const auto c : last.file)
        file += (c == '\n' || c == '\r') ? ' ' : c;
    return "file=" + file + "\n" + toText (last.options);
}

LastExport lastExportFromText (const std::string& text)
{
    LastExport last;
    // (the path is read by hand: it may hold "=" and anything else)
    std::size_t at = 0;
    while (at < text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        at = end + 1;
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.compare (0, 5, "file=") == 0)
        {
            last.file = line.substr (5);
            break;
        }
    }
    last.options = fromText (text);
    last.options.master = false;
    return last;
}

std::string sameAsLastFile (const LastExport& last, const std::string& projectName)
{
    const auto name = legalName (projectName);
    if (last.file.empty() || name.empty())
        return {};
    const auto slash = last.file.find_last_of ("/\\");
    if (slash == std::string::npos)
        return {};
    return last.file.substr (0, slash + 1) + name + fileExtension (last.options); // (round 190zz-b: .mid for MID alone)
}

void applyTail (std::vector<float>& left, std::vector<float>& right, std::int64_t loopFrames, TailMode mode)
{
    const auto frames = (std::int64_t) left.size();
    if (mode == TailMode::leave || loopFrames <= 0 || frames <= loopFrames)
    {
        if (mode != TailMode::leave && loopFrames > 0 && frames < loopFrames) // render ended early: pad to the length
        {
            left.resize ((std::size_t) loopFrames, 0.0f);
            right.resize ((std::size_t) loopFrames, 0.0f);
        }
        return;
    }

    if (mode == TailMode::wrap)
        for (auto i = loopFrames; i < frames; ++i)
        {
            const auto j = (std::size_t) (i % loopFrames);
            left[j] += left[(std::size_t) i];
            if ((std::size_t) i < right.size())
                right[j] += right[(std::size_t) i];
        }

    left.resize ((std::size_t) loopFrames);
    right.resize ((std::size_t) loopFrames);
}

float normalizeGain (float peak) noexcept
{
    return peak > 1.0e-9f ? 1.0f / peak : 1.0f;
}

void toChannels (float* left, const float* right, int n, Channels mode) noexcept
{
    switch (mode)
    {
        case Channels::monoMerged:
            for (int i = 0; i < n; ++i)
                left[i] = 0.5f * (left[i] + right[i]);
            break;
        case Channels::monoRight:
            for (int i = 0; i < n; ++i)
                left[i] = right[i];
            break;
        case Channels::stereo:
        case Channels::hardwareOutputs: // (round 190sw: written by ExportJob's own path; anything else gets the stereo mix)
        case Channels::masterChannels:  // (round 190ya: the same)
        case Channels::monoLeft: break;
    }
}

std::string formatDuration (double seconds)
{
    const auto total = (long long) std::llround (std::max (0.0, seconds));
    const auto h = total / 3600, m = (total / 60) % 60, s = total % 60;
    char text[32];
    if (h > 0)
        std::snprintf (text, sizeof (text), "%lld:%02lld:%02lld", h, m, s);
    else
        std::snprintf (text, sizeof (text), "%lld:%02lld", m, s);
    return text;
}

namespace
{
void put32 (std::vector<std::uint8_t>& b, std::uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        b.push_back ((std::uint8_t) (v >> (8 * i)));
}
void put16 (std::vector<std::uint8_t>& b, std::uint16_t v)
{
    b.push_back ((std::uint8_t) v);
    b.push_back ((std::uint8_t) (v >> 8));
}
void putTag (std::vector<std::uint8_t>& b, const char* tag)
{
    b.insert (b.end(), tag, tag + 4);
}
void putFloat (std::vector<std::uint8_t>& b, float f)
{
    std::uint32_t v = 0;
    std::memcpy (&v, &f, 4);
    put32 (b, v);
}
// a chunk: tag, size, body, pad byte
void chunk (std::vector<std::uint8_t>& out, const char* tag, const std::vector<std::uint8_t>& body)
{
    putTag (out, tag);
    put32 (out, (std::uint32_t) body.size());
    out.insert (out.end(), body.begin(), body.end());
    if ((body.size() & 1) != 0)
        out.push_back (0);
}
} // namespace

WavExtras wavExtras (const Song& song, const Options& o, double sampleRate)
{
    WavExtras x;
    std::int64_t musicTicks = 0, loopTicks = 0;
    const auto copy = makeRenderSong (song, o, 0, musicTicks, loopTicks);
    x.musicFrames = (std::int64_t) std::llround (copy.secondsForTicks (musicTicks) * sampleRate);
    x.leadFrames = leadFrames (o, sampleRate); // (issue #508, round 190yr)
    x.loop = o.loopMarkers;
    x.acid = o.saveTempo;
    x.tempo = (float) song.bpm;
    x.numerator = std::max (1, song.beatsPerBar);
    x.denominator = meterUnit (song.beatUnit); // FL: 16 / steps per beat (round 190fg: the song meter's denominator)
    if (o.playlistMarkers)
    {
        // the range: the selection starts at the loop region (as makeRenderSong cuts it), one pass
        const auto selection = o.range == Range::selection && hasSelection (song);
        const auto start = selection ? song.loopStart : (std::int64_t) 0;
        const auto end = selection ? song.loopEnd : start + loopTicks;
        const auto startSeconds = song.secondsForTicks (start);
        for (const auto& m : song.markers())
            if (m.action == Marker::none && ! m.isSignature() && m.tick >= start && m.tick < end)
                x.markers.push_back ({ x.leadFrames + (std::int64_t) std::llround ((song.secondsForTicks (m.tick) - startSeconds) * sampleRate), m.name });
        std::stable_sort (x.markers.begin(), x.markers.end(), [] (const auto& a, const auto& b) { return a.frame < b.frame; });
    }
    // round 190yw (G-audioExport:6.0): the Project info for the LIST/INFO chunk (ISFT: set by the export, which knows the
    // program's version)
    x.info.title = song.info.title;
    x.info.artist = song.info.author;
    x.info.comment = song.info.comments;
    return x;
}

std::vector<std::uint8_t> wavInfoChunk (const WavExtras::Info& info)
{
    std::vector<std::uint8_t> out;
    if (! info.any())
        return out;
    // LIST "INFO" then one sub-chunk per text: id, size (the text's bytes and its ending 0), the text, a pad byte when the
    // size is odd (RIFF's rule; Microsoft's RIFF spec "INFO list chunk", as ffmpeg / sox / Audacity write it)
    std::vector<std::uint8_t> list;
    putTag (list, "INFO");
    const auto text = [&list] (const char* id, const std::string& value) {
        std::vector<std::uint8_t> b;
        for (const auto c : value)
            if (c != '\0')
                b.push_back ((std::uint8_t) c);
        if (b.empty())
            return;
        b.push_back (0);
        chunk (list, id, b);
    };
    text ("INAM", info.title);
    text ("IART", info.artist);
    text ("ICMT", info.comment);
    text ("ISFT", info.software);
    chunk (out, "LIST", list);
    return out;
}

std::vector<std::uint8_t> wavExtraChunks (const WavExtras& x, double sampleRate, std::int64_t dataFrames)
{
    std::vector<std::uint8_t> out;
    if (x.loop)
    {
        // smpl: manufacturer 0, product 0, sample period (ns), MIDI unity note 60, pitch fraction 0, SMPTE 0 / 0,
        // one loop, no sampler data; the loop: id 0x20000, type 0x400, start 0, end = last frame of the music
        std::vector<std::uint8_t> b;
        put32 (b, 0);
        put32 (b, 0);
        put32 (b, (std::uint32_t) std::llround (1.0e9 / std::max (1.0, sampleRate)));
        put32 (b, 60);
        put32 (b, 0);
        put32 (b, 0);
        put32 (b, 0);
        put32 (b, 1);
        put32 (b, 0);
        put32 (b, 0x20000);
        put32 (b, 0x400);
        put32 (b, (std::uint32_t) std::max<std::int64_t> (0, x.leadFrames)); // (issue #508: after the silence at the start)
        put32 (b, (std::uint32_t) std::max<std::int64_t> (0, x.leadFrames + x.musicFrames - 1));
        put32 (b, 0);
        put32 (b, 0);
        chunk (out, "smpl", b);
    }
    if (x.acid)
    {
        // acid: flags 4, root note 60, 0x80, 0.0, beats, meter (FL writes the numerator first), tempo
        std::vector<std::uint8_t> b;
        put32 (b, 4);
        put16 (b, 60);
        put16 (b, 0x80);
        putFloat (b, 0.0f);
        put32 (b, (std::uint32_t) std::llround ((double) dataFrames * x.tempo / (std::max (1.0, sampleRate) * 60.0)));
        put16 (b, (std::uint16_t) x.numerator);
        put16 (b, (std::uint16_t) x.denominator);
        putFloat (b, x.tempo);
        chunk (out, "acid", b);
    }
    if (! x.markers.empty())
    {
        // cue: ids 0x10000 + index, each at its frame in the "data" chunk
        std::vector<std::uint8_t> cue, adtl, tlst;
        put32 (cue, (std::uint32_t) x.markers.size());
        putTag (adtl, "adtl");
        for (std::size_t i = 0; i < x.markers.size(); ++i)
        {
            const auto id = (std::uint32_t) (0x10000 + i);
            const auto frame = (std::uint32_t) std::max<std::int64_t> (0, x.markers[i].frame);
            put32 (cue, id);
            put32 (cue, frame);
            putTag (cue, "data");
            put32 (cue, 0);
            put32 (cue, 0);
            put32 (cue, frame);
            // labl: the name, or "Marker <index>"
            auto name = x.markers[i].name.empty() ? "Marker " + std::to_string (i) : x.markers[i].name;
            std::vector<std::uint8_t> l;
            put32 (l, id);
            l.insert (l.end(), name.begin(), name.end());
            l.push_back (0);
            chunk (adtl, "labl", l);
        }
        chunk (out, "cue ", cue);
        chunk (out, "LIST", adtl);
        // tlst (FL's trigger list, up to 125 markers): 'cue ', the id − 1 (sic), 1, 0xff, note 60 + index (≤ 131),
        // 0x90, then zeros
        if (x.markers.size() < 0x7e)
        {
            put32 (tlst, (std::uint32_t) x.markers.size());
            for (std::size_t i = 0; i < x.markers.size(); ++i)
            {
                putTag (tlst, "cue ");
                put32 (tlst, (std::uint32_t) (0x10000 + i - 1));
                put32 (tlst, 1);
                tlst.push_back (0xff);
                tlst.push_back ((std::uint8_t) std::min<std::size_t> (0x3c + i, 0x83));
                tlst.push_back (0x90);
                tlst.push_back (0);
                put32 (tlst, 0);
                put32 (tlst, 0);
            }
            chunk (out, "tlst", tlst);
        }
    }
    if (x.info.any()) // (round 190yw: LYNX's LIST/INFO after FL's chunks)
    {
        const auto info = wavInfoChunk (x.info);
        out.insert (out.end(), info.begin(), info.end());
    }
    return out;
}

bool appendWavChunks (const std::string& path, const std::vector<std::uint8_t>& chunks)
{
    if (chunks.empty())
        return true;
    std::fstream f (upath::fromUtf8 (path), std::ios::in | std::ios::out | std::ios::binary);
    if (! f)
        return false;
    char head[12] {};
    f.read (head, 12);
    if (! f || std::memcmp (head, "RIFF", 4) != 0 || std::memcmp (head + 8, "WAVE", 4) != 0)
        return false;
    f.seekg (0, std::ios::end);
    auto size = (std::uint64_t) f.tellg();
    std::vector<std::uint8_t> tail;
    if ((size & 1) != 0) // (the last chunk's pad byte)
        tail.push_back (0);
    tail.insert (tail.end(), chunks.begin(), chunks.end());
    if (size + tail.size() - 8 > 0xffffffffull)
        return false;
    f.seekp ((std::streamoff) size);
    f.write ((const char*) tail.data(), (std::streamsize) tail.size());
    size += tail.size();
    std::uint8_t riff[4];
    for (int i = 0; i < 4; ++i)
        riff[i] = (std::uint8_t) ((size - 8) >> (8 * i));
    f.seekp (4);
    f.write ((const char*) riff, 4);
    return (bool) f;
}

std::int64_t wavDataFrames (const std::string& path)
{
    std::ifstream f (upath::fromUtf8 (path), std::ios::binary);
    char head[12] {};
    f.read (head, 12);
    if (! f || std::memcmp (head, "RIFF", 4) != 0 || std::memcmp (head + 8, "WAVE", 4) != 0)
        return -1;
    std::uint32_t align = 0;
    for (;;)
    {
        std::uint8_t h[8] {};
        f.read ((char*) h, 8);
        if (! f)
            return -1;
        const auto size = (std::uint32_t) h[4] | (std::uint32_t) h[5] << 8 | (std::uint32_t) h[6] << 16 | (std::uint32_t) h[7] << 24;
        if (std::memcmp (h, "fmt ", 4) == 0 && size >= 16)
        {
            std::uint8_t fmt[16] {};
            f.read ((char*) fmt, 16);
            align = (std::uint32_t) fmt[12] | (std::uint32_t) fmt[13] << 8;
            f.seekg ((std::streamoff) (size - 16 + (size & 1)), std::ios::cur);
            continue;
        }
        if (std::memcmp (h, "data", 4) == 0)
            return align > 0 ? (std::int64_t) (size / align) : -1;
        f.seekg ((std::streamoff) (size + (size & 1)), std::ios::cur);
    }
}

bool appendWavExtras (const std::string& path, const WavExtras& x, double sampleRate)
{
    if (! x.loop && ! x.acid && x.markers.empty() && ! x.info.any())
        return true;
    const auto frames = wavDataFrames (path);
    if (frames < 0)
        return false;
    return appendWavChunks (path, wavExtraChunks (x, sampleRate, frames));
}

// --- round 190yh ---------------------------------------------------------------------------------------------------
std::vector<MidiExportLoss> midiExportLosses (const Song& song)
{
    std::vector<MidiExportLoss> out;
    const auto notes = midiExportNotes (song);
    int slides = 0, panned = 0, fine = 0;
    for (const auto& n : notes)
    {
        slides += n.slide ? 1 : 0;
        panned += std::abs (n.pan) > 1.0e-4f ? 1 : 0;
        fine += std::abs (n.finePitch) > 1.0e-3f ? 1 : 0;
    }
    // (round 190yw: channel volume / pan and a channel's MIDI controller parameters go out as CCs / pitch bend,
    // midiExportControllers; automation of anything else is still left out)
    int automation = 0;
    if (song.mode == PlayMode::song)
    {
        for (const auto& c : song.playlist)
            automation += c.kind == ClipKind::automation && ! c.muted
                                  && ! (c.automation >= 0 && c.automation < (int) song.automations.size()
                                        && midiExportWrites (song.automations[(std::size_t) c.automation].target))
                              ? 1
                              : 0;
    }
    const auto add = [&out] (const char* text, int count) {
        if (count > 0)
            out.push_back ({ text, count });
    };
    add ("Automation clips (not written: {0})", automation);
    add ("Note slides (written as plain notes: {0})", slides);
    add ("Per-note pan (not written: {0} notes)", panned);
    add ("Per-note fine pitch (not written: {0} notes)", fine);
    return out;
}
} // namespace lynx::exportopts
