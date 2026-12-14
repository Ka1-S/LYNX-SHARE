// Round 190uz (issue #397, macOS: "the export sounds a bit thinner than playback"): a vocal through the reporter's Master
// chain of LYNX's FL natives — Fruity Compressor, Maximus (switched off), EQUO, Parametric EQ 2, Fruity Limiter,
// Emphasizer — exported and played.
//   1. The check (--selftest "round190uz"): the export with the Export window's defaults ("HQ for all plugins" on)
//      against playback (the live engine on a stand-in audio device, the device's output) at 48 and 44.1 kHz, the
//      chain on the Master and on insert 1, callbacks of 512 (and 441, 128, 1024 in the full run): the same samples
//      (null below -90 dB). Before the fix EQUO's "HQ" design cut the export's highs (null -8 dB, 14-18 kHz -4.7 dB).
//   2. The report (--round190uztest): a 44.1 kHz vocal on a 48 kHz device (the Mac's default) against the exports at
//      44.1 / 48 kHz with "HQ for all plugins" on and off: octave bands, side / mid, null depths; then each effect alone.
//      With HQ the clip's resampler is FL's render quality (32-point sinc): that alone stays (null about -31 dB, all of
//      it above 16 kHz). With a project (.flp / .lynx) the report is made for it instead.
// --round190uztest <report> [project.flp|.lynx]

#include "engine/Export397Test.h"

#include "engine/AudioEngine.h"

#include "core/Effects.h"
#include "core/FlEffects.h"
#include "core/FlpExport.h" // (Parametric EQ 2's default state)
#include "core/FruityDynamics.h"
#include "core/NativeSlots.h"
#include "engine/Exporter.h"
#include "engine/ProjectFile.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace lynx
{
namespace
{
struct Stereo
{
    std::vector<float> l, r;
    double rate = 0.0;
    juce::String error;
};

// a vocal-like stereo phrase: a voiced line (gliding pitch with vibrato, harmonics under four formants), breath noise and
// sibilants, the right channel a little delayed and decorrelated (some side content), peak 0.5
bool writeVocal (const juce::File& file, double rate, double seconds)
{
    const int n = (int) (rate * seconds);
    juce::AudioBuffer<float> b (2, n);
    juce::Random random (397);
    const double formants[4][2] = { { 700.0, 130.0 }, { 1220.0, 150.0 }, { 2600.0, 220.0 }, { 3500.0, 300.0 } };
    double phase = 0.0, hp = 0.0, prevNoise = 0.0;
    std::vector<double> amps (60);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / rate;
        const double f0 = 180.0 + 80.0 * (0.5 + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 0.4 * t)) + 4.0 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.5 * t);
        phase += f0 / rate;
        // syllables: a 3 Hz envelope with gaps
        const double syl = std::pow (std::max (0.0, std::sin (juce::MathConstants<double>::pi * std::fmod (t * 3.0, 1.0))), 0.6);
        double voiced = 0.0;
        for (int h = 1; h <= 60; ++h)
        {
            const double fh = f0 * h;
            if (fh > rate * 0.45)
                break;
            double a = 0.0;
            for (const auto& f : formants)
                a += 1.0 / (1.0 + std::pow ((fh - f[0]) / f[1], 2.0));
            a = (a + 0.02) / h;
            voiced += a * std::sin (2.0 * juce::MathConstants<double>::pi * phase * h);
        }
        const double white = random.nextDouble() * 2.0 - 1.0;
        hp = 0.85 * (hp + white - prevNoise); // a one-pole high-pass: breath
        prevNoise = white;
        // sibilants: short bursts every 0.75 s
        const double sib = std::fmod (t, 0.75) < 0.08 ? 0.5 * hp : 0.0;
        b.setSample (0, i, (float) (0.25 * voiced * syl + 0.02 * hp + sib));
    }
    const int delay = (int) std::lround (rate * 0.0004);
    for (int i = 0; i < n; ++i)
    {
        const float d = i >= delay ? b.getSample (0, i - delay) : 0.0f;
        b.setSample (1, i, 0.9f * d + 0.01f * (random.nextFloat() * 2.0f - 1.0f));
    }
    const auto peak = juce::jmax (b.getMagnitude (0, 0, n), b.getMagnitude (1, 0, n));
    b.applyGain (0.5f / juce::jmax (1.0e-6f, peak));
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), rate, 2, 24, {}, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, n);
}

enum Slot
{
    compressor,
    maximus,
    equo,
    peq2,
    limiter,
    emphasizer,
    slots
};
const char* const slotNames[slots] = { "Fruity Compressor", "Maximus (off)", "EQUO", "Parametric EQ 2", "Fruity Limiter", "Emphasizer" };

std::optional<EffectSlot> makeSlot (int which)
{
    switch (which)
    {
        case compressor:
        {
            auto s = makeEffectSlot (EffectKind::fruityCompressor);
            s.params[0] = fldyn::normalised (-180, fldyn::compressorMin[0], fldyn::compressorMax[0]); // threshold -18 dB
            s.params[1] = fldyn::normalised (40, fldyn::compressorMin[1], fldyn::compressorMax[1]);   // ratio 4:1
            s.params[2] = fldyn::normalised (40, fldyn::compressorMin[2], fldyn::compressorMax[2]);   // gain +4 dB
            return s;
        }
        case maximus:
        {
            auto s = nativeslots::make (EffectKind::maximus);
            if (s)
                s->enabled = false;
            return s;
        }
        case equo: return nativeslots::make (EffectKind::equo);
        case peq2:
        {
            auto s = effectFromFl ("Fruity Parametric EQ 2", flpexport::parametricEq2DefaultState());
            if (s)
                s->params[4 * 6 + 2] = 0.5f + 300.0f / 3600.0f; // band 7 (high shelf) +3 dB
            return s;
        }
        case limiter: return makeEffectSlot (EffectKind::fruityLimiter);
        case emphasizer: return makeEffectSlot (EffectKind::emphasizer);
        default: return std::nullopt;
    }
}

// the vocal as an audio clip on insert 1; the chain (`mask` of Slot bits) on the Master, or on insert 1
Song chainSong (const juce::File& vocal, double seconds, unsigned mask, bool onInsert, juce::String& error)
{
    Song s;
    s.mixer = Song::defaultMixer (2);
    for (auto& t : s.mixer)
        t.effects.clear();
    ChannelDef audio;
    audio.instrument = InstrumentKind::audioClip;
    audio.samplePath = vocal.getFullPathName().toStdString();
    audio.name = "Vocal";
    audio.mixerTrack = 1;
    s.channels.push_back (audio);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.track = 0;
    clip.start = 0;
    clip.length = (std::int64_t) std::llround (seconds * 2.0 * ppq); // 120 BPM
    s.playlist.push_back (clip);
    s.mode = PlayMode::song;
    s.bpm = 120.0; // (the clip's length above)
    for (int k = 0; k < slots; ++k)
        if ((mask & (1u << k)) != 0)
        {
            auto slot = makeSlot (k);
            if (! slot)
            {
                error = juce::String ("can't make ") + slotNames[k];
                return s;
            }
            s.mixer[onInsert ? 1u : 0u].effects.push_back (*slot);
        }
    return s;
}

Stereo readWav (const juce::File& file)
{
    Stereo a;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    if (reader == nullptr)
    {
        a.error = "can't read " + file.getFileName();
        return a;
    }
    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    a.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    a.r.assign (b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0), b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0) + b.getNumSamples());
    a.rate = reader->sampleRate;
    return a;
}

void keepWav (const juce::String& name, const Stereo& a)
{
    const auto keep = juce::SystemStats::getEnvironmentVariable ("LYNX_190UZ_KEEP", {});
    if (! juce::File::isAbsolutePath (keep) || a.l.empty())
        return;
    const juce::File dir (keep);
    dir.createDirectory();
    juce::AudioBuffer<float> b (2, (int) a.l.size());
    b.copyFrom (0, 0, a.l.data(), b.getNumSamples());
    b.copyFrom (1, 0, a.r.data(), b.getNumSamples());
    const auto out = dir.getChildFile (name + ".wav");
    out.deleteFile();
    juce::WavAudioFormat wav;
    if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.createOutputStream().release(), a.rate, 2, 32, {}, 0)); w != nullptr)
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int firstSound (const Stereo& a, float level = 1.0e-3f)
{
    for (std::size_t i = 0; i < a.l.size(); ++i)
        if (std::abs (a.l[i]) > level || std::abs (a.r[i]) > level)
            return (int) i;
    return -1;
}

// the export (offline, as the Export window runs it)
Stereo exportOf (const Song& song, const juce::File& folder, const juce::String& name, double rate, bool hq, std::int64_t frames = 0)
{
    exportopts::Options o; // (the Export window's defaults)
    o.format = exportopts::Format::wav;
    o.wavBits = 32; // float: no dither
    o.sampleRate = rate;
    o.hqAllPlugins = hq;
    const auto file = folder.getChildFile (name + ".wav");
    Stereo a;
    {
        ExportJob job (song, o, file);
        if (frames > 0)
            job.setExactFrames (frames);
        if (! job.run ({}, a.error))
            return a;
    }
    a = readWav (file);
    file.deleteFile();
    return a;
}

// playback: the live engine on a stand-in device, its output from the play position 0 for `seconds`
Stereo playbackOf (const Song& song, double rate, int block, double seconds)
{
    Stereo a;
    a.rate = rate;
    struct Capture
    {
        std::mutex lock;
        bool on = false;
        std::vector<float> l, r;
    } capture;
    AudioEngine live (false);
    if (const auto e = live.openStandInDevice (rate, block, [&capture] (const juce::AudioBuffer<float>& b) {
            const std::lock_guard<std::mutex> l (capture.lock);
            if (capture.on)
            {
                capture.l.insert (capture.l.end(), b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
                capture.r.insert (capture.r.end(), b.getReadPointer (1), b.getReadPointer (1) + b.getNumSamples());
            }
        });
        e.isNotEmpty())
    {
        a.error = "stand-in device: " + e;
        return a;
    }
    live.setSong (song);
    // (round 190yt, ledger E-exportParity d16fe6: LYNX_190UZ_RESETPLUGINS=1 plays with FL's Settings › Audio "Reset plugins
    // on transport" on, so the effects start Play from the state the export starts from)
    if (juce::SystemStats::getEnvironmentVariable ("LYNX_190UZ_RESETPLUGINS", {}) == "1")
        live.getTransport().resetPluginsOnTransport.store (true);
    const auto settle = [&live] (int ms) {
        const auto start = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - start < (juce::uint32) ms)
        {
            live.timerCallbackForTests();
            juce::Thread::sleep (10);
        }
    };
    settle (400);
    {
        const std::lock_guard<std::mutex> l (capture.lock);
        capture.on = true;
    }
    live.play();
    const auto wanted = (std::size_t) (rate * seconds);
    const auto start = juce::Time::getMillisecondCounter();
    for (;;)
    {
        settle (20);
        const std::lock_guard<std::mutex> l (capture.lock);
        if (capture.l.size() >= wanted || juce::Time::getMillisecondCounter() - start > 240000)
            break;
    }
    live.stop();
    {
        const std::lock_guard<std::mutex> l (capture.lock);
        capture.on = false;
        a.l = capture.l;
        a.r = capture.r;
    }
    live.closeStandInDevice();
    if (a.l.size() < wanted)
        a.error = "playback: " + juce::String ((int) a.l.size()) + " of " + juce::String ((int) wanted) + " frames";
    return a;
}

// --- measures ---------------------------------------------------------------------------------------------------------

constexpr int numBands = 10; // octaves 31.5 Hz … 16 kHz
const double bandCentres[numBands] = { 31.5, 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 };

struct Measure
{
    std::array<double, numBands> band {}; // dB
    double rmsDb = 0.0, peakDb = 0.0, sideMidDb = 0.0;
};

double dbOf (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-20)); }

// Welch power spectrum of the mid (L + R) / 2 over 4096-point Hann frames, summed in octave bands; side / mid energy
Measure measure (const Stereo& a, std::size_t from, std::size_t to)
{
    Measure m;
    to = std::min (to, a.l.size());
    constexpr int order = 12, size = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((std::size_t) size * 2);
    std::vector<double> power ((std::size_t) size / 2 + 1, 0.0);
    int frames = 0;
    for (std::size_t s = from; s + size <= to; s += size / 2, ++frames)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const auto w = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) size);
            buf[(std::size_t) i] = w * 0.5f * (a.l[s + (std::size_t) i] + a.r[s + (std::size_t) i]);
        }
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int k = 0; k <= size / 2; ++k)
            power[(std::size_t) k] += (double) buf[(std::size_t) k] * buf[(std::size_t) k];
    }
    for (int b = 0; b < numBands; ++b)
    {
        double p = 0.0;
        for (int k = 1; k <= size / 2; ++k)
        {
            const double hz = k * a.rate / size;
            if (hz >= bandCentres[b] / std::sqrt (2.0) && hz < bandCentres[b] * std::sqrt (2.0))
                p += power[(std::size_t) k];
        }
        m.band[(std::size_t) b] = dbOf (p / std::max (1, frames));
    }
    double mid = 0.0, side = 0.0, sum = 0.0, peak = 0.0;
    for (std::size_t i = from; i < to; ++i)
    {
        const double M = 0.5 * (a.l[i] + a.r[i]), S = 0.5 * (a.l[i] - a.r[i]);
        mid += M * M, side += S * S;
        sum += 0.5 * ((double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i]);
        peak = std::max ({ peak, (double) std::abs (a.l[i]), (double) std::abs (a.r[i]) });
    }
    m.sideMidDb = dbOf (side) - dbOf (mid);
    m.rmsDb = dbOf (sum / (double) std::max<std::size_t> (1, to - from));
    m.peakDb = 20.0 * std::log10 (std::max (peak, 1.0e-10));
    return m;
}

// the lag of b against a (b[i + lag] ~ a[i]) by cross-correlation of the mid, within ±maxLag
int bestLag (const Stereo& a, const Stereo& b, int maxLag)
{
    const auto n = std::min (a.l.size(), b.l.size());
    double best = -1.0e300;
    int lag = 0;
    const std::size_t from = (std::size_t) maxLag, to = n > (std::size_t) maxLag * 2 ? n - (std::size_t) maxLag : 0;
    for (int k = -maxLag; k <= maxLag; ++k)
    {
        double c = 0.0;
        for (std::size_t i = from; i < to; i += 3)
            c += (double) (a.l[i] + a.r[i]) * (b.l[(std::size_t) ((std::ptrdiff_t) i + k)] + b.r[(std::size_t) ((std::ptrdiff_t) i + k)]);
        if (c > best)
            best = c, lag = k;
    }
    return lag;
}

// the null depth of b against a (dB of the difference's energy under a's), b shifted by `lag`, over [from, to)
double nullDepth (const Stereo& a, const Stereo& b, int lag, std::size_t from, std::size_t to)
{
    double e = 0.0, d = 0.0;
    for (std::size_t i = from; i < to; ++i)
    {
        const auto j = (std::ptrdiff_t) i + lag;
        if (j < 0 || (std::size_t) j >= b.l.size() || i >= a.l.size())
            continue;
        const double dl = (double) a.l[i] - b.l[(std::size_t) j], dr = (double) a.r[i] - b.r[(std::size_t) j];
        e += (double) a.l[i] * a.l[i] + (double) a.r[i] * a.r[i];
        d += dl * dl + dr * dr;
    }
    return dbOf (d) - dbOf (e);
}

juce::String row (const juce::String& name, const Measure& m, const Measure* ref = nullptr)
{
    auto t = name.paddedRight (' ', 34);
    for (int b = 0; b < numBands; ++b)
    {
        const double v = ref != nullptr ? m.band[(std::size_t) b] - ref->band[(std::size_t) b] : m.band[(std::size_t) b];
        t << juce::String (v, 1).paddedLeft (' ', 7);
    }
    t << "  rms " << juce::String (ref != nullptr ? m.rmsDb - ref->rmsDb : m.rmsDb, 2) << "  S/M " << juce::String (ref != nullptr ? m.sideMidDb - ref->sideMidDb : m.sideMidDb, 2)
      << (ref != nullptr ? juce::String() : "  peak " + juce::String (m.peakDb, 2));
    return t;
}

juce::String header()
{
    auto t = juce::String ("octave band (Hz)").paddedRight (' ', 34);
    for (auto c : bandCentres)
        t << juce::String (c >= 1000 ? juce::String ((int) (c / 1000)) + "k" : juce::String ((int) c)).paddedLeft (' ', 7);
    return t;
}
} // namespace

juce::String export397SelfTest (const std::function<void (const juce::String&)>& log, const juce::String& project, bool full)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                            .getChildFile ("lynx-190uz-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    folder.createDirectory();
    struct Cleanup
    {
        juce::File f;
        ~Cleanup() { f.deleteRecursively(); }
    } cleanup { folder };
    juce::StringArray errors;
    constexpr double seconds = 6.0;
    const auto all = (1u << slots) - 1u;
    std::map<int, juce::File> vocals;
    for (const int rate : { 44100, 48000 })
    {
        vocals[rate] = folder.getChildFile ("vocal-" + juce::String (rate) + ".wav");
        if (! writeVocal (vocals[rate], (double) rate, seconds))
            return "ERROR can't write the vocal";
    }
    // the measured part: from 0.1 s to 0.4 s before the clip's end (playback goes on past the song's end)
    auto window = [] (double rate) { return std::pair<std::size_t, std::size_t> { (std::size_t) (0.1 * rate), (std::size_t) ((seconds - 0.4) * rate) }; };
    // playback, from where its sound starts against `reference`'s (the device's first callbacks come before the start)
    auto aligned = [&] (const Stereo& played, const Stereo& reference) {
        const auto coarse = juce::jmax (0, firstSound (played) - firstSound (reference));
        Stereo shifted { std::vector<float> (played.l.begin() + std::min<std::size_t> ((std::size_t) coarse, played.l.size()), played.l.end()),
                         std::vector<float> (played.r.begin() + std::min<std::size_t> ((std::size_t) coarse, played.r.size()), played.r.end()), played.rate, {} };
        const auto fine = bestLag (reference, shifted, 32);
        const auto lag = juce::jmax (0, coarse + fine);
        return Stereo { std::vector<float> (played.l.begin() + std::min<std::size_t> ((std::size_t) lag, played.l.size()), played.l.end()),
                        std::vector<float> (played.r.begin() + std::min<std::size_t> ((std::size_t) lag, played.r.size()), played.r.end()), played.rate, {} };
    };
    auto tag = [] (const juce::String& title) { return title.replaceCharacters (" /()'.", "______"); };

    // --- 1. the regression check: the default export (Export window defaults, "HQ for all plugins" on) against playback
    // at the same rate, the vocal at that rate: the same samples (null below -90 dB)
    auto check = [&] (const Song& song, const juce::String& title, double rate, int block) {
        const auto played = playbackOf (song, rate, block, seconds + 0.5);
        const auto exported = exportOf (song, folder, "check", rate, true);
        if (played.error.isNotEmpty() || exported.error.isNotEmpty())
        {
            errors.add (title + ": " + played.error + exported.error);
            return;
        }
        const auto live = aligned (played, exported);
        const auto [from, to] = window (rate);
        const auto depth = nullDepth (exported, live, 0, from, to);
        const auto mLive = measure (live, from, to), mExp = measure (exported, from, to);
        say (title + ", " + juce::String (rate / 1000.0, 1) + " kHz, playback in blocks of " + juce::String (block) + ": null " + juce::String (depth, 1)
             + " dB; " + row ("export vs playback", mExp, &mLive).trim());
        if (depth > -90.0)
        {
            errors.add (title + " at " + juce::String (rate / 1000.0, 1) + " kHz / " + juce::String (block) + ": the export differs from playback (null "
                        + juce::String (depth, 1) + " dB)");
            keepWav (tag (title) + "-" + juce::String ((int) rate) + "-" + juce::String (block) + "-live", live);
            keepWav (tag (title) + "-" + juce::String ((int) rate) + "-" + juce::String (block) + "-export", exported);
        }
    };

    if (project.isEmpty())
    {
        juce::String error;
        const auto master48 = chainSong (vocals[48000], seconds, all, false, error);
        const auto master44 = chainSong (vocals[44100], seconds, all, false, error);
        const auto insert48 = chainSong (vocals[48000], seconds, all, true, error);
        if (error.isNotEmpty())
            return "ERROR " + error;
        say ("the chain (Master): Fruity Compressor, Maximus (off), EQUO, Parametric EQ 2, Fruity Limiter, Emphasizer");
        check (master48, "the chain on the Master", 48000.0, 512);
        check (master44, "the chain on the Master", 44100.0, 512);
        check (insert48, "the chain on insert 1", 48000.0, 512);
        if (full)
        {
            check (master48, "the chain on the Master", 48000.0, 441);
            check (master48, "the chain on the Master", 48000.0, 128);
            check (master44, "the chain on the Master", 44100.0, 1024);
        }
    }

    // --- 2. the report: the 44.1 kHz vocal on a 48 kHz device (the Mac's default) against the exports at 44.1 / 48 kHz,
    // "HQ for all plugins" on and off; then each effect alone
    auto compare = [&] (const Song& song, const juce::String& title, bool bands) {
        say ("--- " + title);
        const auto played = playbackOf (song, 48000.0, 512, seconds + 0.5);
        const auto exp48 = exportOf (song, folder, "e48", 48000.0, true);
        const auto exp48draft = exportOf (song, folder, "e48d", 48000.0, false);
        if (played.error.isNotEmpty() || exp48.error.isNotEmpty() || exp48draft.error.isNotEmpty())
        {
            errors.add (title + ": " + played.error + exp48.error + exp48draft.error);
            return;
        }
        const auto live = aligned (played, exp48draft);
        const auto [from, to] = window (48000.0);
        const auto mLive = measure (live, from, to), mHq = measure (exp48, from, to), mDraft = measure (exp48draft, from, to);
        say ("  null vs playback 48k / 512: export 48k " + juce::String (nullDepth (exp48, live, 0, from, to), 1) + " dB (HQ for all plugins), "
             + juce::String (nullDepth (exp48draft, live, 0, from, to), 1) + " dB (without)");
        if (! bands)
        {
            say ("  bands, export 48k vs playback: " + row ({}, mHq, &mLive).trim());
            return;
        }
        keepWav (tag (title) + "-live48", live);
        keepWav (tag (title) + "-exp48hq", exp48);
        keepWav (tag (title) + "-exp48draft", exp48draft);
        const auto exp44 = exportOf (song, folder, "e44", 44100.0, true);
        const auto exp44draft = exportOf (song, folder, "e44d", 44100.0, false);
        const auto played44 = playbackOf (song, 44100.0, 512, seconds + 0.5);
        if (exp44.error.isNotEmpty() || exp44draft.error.isNotEmpty() || played44.error.isNotEmpty())
        {
            errors.add (title + ": " + exp44.error + exp44draft.error + played44.error);
            return;
        }
        const auto live44 = aligned (played44, exp44draft);
        const auto [from44, to44] = window (44100.0);
        keepWav (tag (title) + "-exp44hq", exp44);
        keepWav (tag (title) + "-exp44draft", exp44draft);
        keepWav (tag (title) + "-live44", live44);
        say ("  null vs playback 44.1k / 512: export 44.1k " + juce::String (nullDepth (exp44, live44, 0, from44, to44), 1) + " dB (HQ), "
             + juce::String (nullDepth (exp44draft, live44, 0, from44, to44), 1) + " dB (without)");
        say ("  " + header());
        say ("  " + row ("playback 48k/512 (dB)", mLive));
        say ("  " + row ("export 48k HQ (vs playback)", mHq, &mLive));
        say ("  " + row ("export 48k no HQ (vs playback)", mDraft, &mLive));
        say ("  " + row ("export 44.1k HQ (vs playback 48k)", measure (exp44, from44, to44), &mLive));
        say ("  " + row ("export 44.1k no HQ (vs playback)", measure (exp44draft, from44, to44), &mLive));
        say ("  " + row ("playback 44.1k (vs playback 48k)", measure (live44, from44, to44), &mLive));
    };

    if (project.isNotEmpty())
    {
        AudioEngine loader (false);
        juce::String error;
        const juce::File file (project);
        std::optional<Song> song;
        if (file.hasFileExtension ("flp"))
        {
            if (loader.importFlpFile (file, error))
                song = loader.getSong();
        }
        else if (auto s = ProjectFile::load (file, error))
            song = std::move (*s);
        if (! song)
            return "ERROR " + project + ": " + error;
        say ("project " + file.getFileName() + ", Master effects:");
        for (const auto& fx : song->mixer[0].effects)
            say ("  " + juce::String (effectInfo (fx.kind).name) + (fx.enabled ? "" : " (off)"));
        compare (*song, file.getFileNameWithoutExtension(), true);
    }
    else if (full)
    {
        juce::String error;
        compare (chainSong (vocals[44100], seconds, all, false, error), "the chain on the Master, 44.1 kHz vocal", true);
        compare (chainSong (vocals[44100], seconds, 0, false, error), "no effects, 44.1 kHz vocal", true);
        for (int k = 0; k < slots; ++k)
            compare (chainSong (vocals[44100], seconds, 1u << k, false, error), juce::String (slotNames[k]) + " alone", false);
    }
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}
} // namespace lynx
