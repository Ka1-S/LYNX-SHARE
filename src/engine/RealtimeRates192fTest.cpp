#include "engine/RealtimeRates192fTest.h"

#include "engine/AudioEngine.h"
#include "engine/Exporter.h"
#include "engine/Mp3Format.h"
#include "engine/SessionPack.h"

#include <cmath>

namespace lynx
{
namespace
{
constexpr double toneHz = 330.0, songSeconds = 2.0; // (one bar at 120 BPM)

juce::File writeTone (const juce::File& folder, double rate = 48000.0)
{
    const auto file = folder.getChildFile ("tone-" + juce::String ((int) rate) + ".wav");
    juce::AudioBuffer<float> b (1, (int) (3 * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (0, i, (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * toneHz * i / rate)));
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), rate, 1, 24, {}, 0));
    if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()))
        return {};
    return file;
}

Song toneSong (const juce::File& tone)
{
    Song song;
    song.mixer = Song::defaultMixer (4);
    song.bpm = 120.0;
    ChannelDef ch;
    ch.instrument = InstrumentKind::sampler;
    ch.mixerTrack = 1;
    ch.samplePath = tone.getFullPathName().toStdString();
    song.channels = { ch };
    song.patterns.clear();
    song.patterns.emplace_back().name = "Tone";
    Note n;
    n.channel = 0;
    n.key = 60;
    n.length = 4 * ppq;
    n.velocity = 0.8f;
    song.patterns[0].notes.push_back (n);
    Clip clip;
    clip.length = 4 * ppq;
    song.playlist = { clip };
    song.mode = PlayMode::song;
    return song;
}

// the tone's frequency as the file says it: its rising zero crossings over the middle second
double pitchOf (juce::AudioFormatReader& reader)
{
    juce::AudioBuffer<float> b ((int) reader.numChannels, (int) reader.lengthInSamples);
    reader.read (&b, 0, b.getNumSamples(), 0, true, true);
    const auto* x = b.getReadPointer (0);
    const int from = (int) (reader.sampleRate * 0.4), to = juce::jmin (b.getNumSamples(), (int) (reader.sampleRate * 1.4));
    double first = -1.0, last = -1.0;
    int count = 0;
    for (int i = juce::jmax (1, from); i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            last = i - (double) x[i] / ((double) x[i] - (double) x[i - 1]);
            if (first < 0.0)
                first = last;
            else
                ++count;
        }
    return count > 0 ? count * reader.sampleRate / (last - first) : 0.0;
}
} // namespace

juce::String realtimeRates192fSelfTest (juce::String& log, const juce::File& keep)
{
    using exportopts::Format;
    const juce::TemporaryFile scratch;
    const auto folder = scratch.getFile().getSiblingFile (scratch.getFile().getFileNameWithoutExtension() + "-rates192f");
    if (! folder.createDirectory())
        return "ERROR no folder";
    struct Remove
    {
        juce::File f;
        ~Remove() { f.deleteRecursively(); }
    } remove { folder };
    const auto tone = writeTone (folder);
    if (tone == juce::File())
        return "ERROR no tone";

    juce::AudioFormatManager formats;
    registerAudioFormats (formats);
    juce::StringArray bad;
    int files = 0;
    // (64 kHz: a device rate the Export window's list doesn't have)
    for (const double rate : { 44100.0, 48000.0, 96000.0, 176400.0, 192000.0, 64000.0, 352800.0, 384000.0 })
    {
        AudioEngine live (false);
        if (const auto e = live.openStandInDevice (rate, 512); e.isNotEmpty())
            return "ERROR stand-in device: " + e;
        live.setSong (toneSong (tone));
        for (int i = 0; i < 40; ++i) // (the song reaches the audio thread, the sample is there)
        {
            live.timerCallbackForTests();
            juce::Thread::sleep (10);
        }
        for (const auto format : { Format::wav, Format::flac, Format::aiff, Format::ogg, Format::mp3 })
        {
            if (format != Format::wav && rate <= 96000.0) // (the lower rates: WAV shows the rate, the others follow the same way)
                continue;
            exportopts::Options o;
            o.format = format;
            o.wavBits = 32;
            o.flacBits = o.aiffBits = 24;
            o.dither = exportopts::DitherMode::none;
            o.tail = exportopts::TailMode::cut;
            o.trimPdc = true;
            o.normalize = false;
            const auto name = juce::String ((int) rate) + exportopts::extension (format);
            const auto file = folder.getChildFile (name);
            juce::String error;
            {
                ExportJob job (live, o, file);
                if (! job.run ({}, error)) // (a job of the live engine: in real time)
                {
                    bad.add (name + ": " + error);
                    continue;
                }
            }
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
            if (reader == nullptr)
            {
                bad.add (name + ": can't be read back");
                continue;
            }
            ++files;
            const bool lossless = format == Format::wav || format == Format::flac || format == Format::aiff;
            const auto wanted = format == Format::mp3 ? exportopts::mp3SampleRate (rate) : lossless || rate <= 192000.0 ? rate : rate * 0.5; // (no Ogg above 192 kHz)
            const auto seconds = (double) reader->lengthInSamples / reader->sampleRate;
            const auto hz = pitchOf (*reader);
            log << name << ": " << juce::String (reader->sampleRate, 0) << " Hz, " << juce::String (seconds, 4) << " s, tone " << juce::String (hz, 2) << " Hz\n";
            if (reader->sampleRate != wanted)
                bad.add (name + ": the file says " + juce::String (reader->sampleRate, 0) + " Hz, not " + juce::String (wanted, 0));
            // (an MP3 carries its encoder's padding)
            if (std::abs (seconds - songSeconds) > (format == Format::mp3 ? 0.1 : 0.001))
                bad.add (name + ": " + juce::String (seconds, 4) + " s, played 2 s");
            if (std::abs (hz - toneHz) > 0.5)
                bad.add (name + ": the tone reads as " + juce::String (hz, 2) + " Hz, not 330");
            if (keep != juce::File() && ! file.copyFileTo (keep.getChildFile (name)))
                bad.add (name + ": not kept");
        }
        live.closeStandInDevice();
    }
    return bad.isEmpty() ? "OK (" + juce::String (files) + " files)" : "ERROR " + bad.joinIntoString ("; ");
}

juce::String dxdRates192fSelfTest (juce::String& log)
{
    using exportopts::Format;
    const juce::TemporaryFile scratch;
    const auto folder = scratch.getFile().getSiblingFile (scratch.getFile().getFileNameWithoutExtension() + "-dxd192f");
    if (! folder.createDirectory())
        return "ERROR no folder";
    struct Remove
    {
        juce::File f;
        ~Remove() { f.deleteRecursively(); }
    } remove { folder };
    const auto tone = writeTone (folder);
    if (tone == juce::File())
        return "ERROR no tone";
    juce::AudioFormatManager formats;
    registerAudioFormats (formats);
    juce::StringArray bad;
    int files = 0;
    // a written file read back: its rate, its length and the tone in it
    const auto check = [&] (const juce::File& file, double rate, int bits, const juce::String& what, double length = songSeconds, double within = 0.001) {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr)
        {
            bad.add (what + ": can't be read back");
            return;
        }
        ++files;
        const auto seconds = (double) reader->lengthInSamples / reader->sampleRate;
        const auto hz = pitchOf (*reader);
        log << what << ": " << juce::String (reader->sampleRate, 0) << " Hz, " << (int) reader->bitsPerSample << " bit, " << juce::String (seconds, 4) << " s, tone "
            << juce::String (hz, 2) << " Hz\n";
        if (reader->sampleRate != rate || (int) reader->bitsPerSample != bits || std::abs (seconds - length) > within || std::abs (hz - toneHz) > 0.5)
            bad.add (what + ": " + juce::String (reader->sampleRate, 0) + " Hz, " + juce::String ((int) reader->bitsPerSample) + " bit, " + juce::String (seconds, 4) + " s, tone "
                     + juce::String (hz, 2) + " Hz");
    };
    const auto song = toneSong (tone);
    for (const double rate : { 192000.0, 352800.0, 384000.0 })
    {
        const auto at = juce::String ((int) rate);
        // (round 192f, #577: an offline render does not go above 192 kHz yet, as in 0.1.35.1: asked for 352.8 / 384 kHz, the
        // files are 192 kHz ones, of the right length and pitch. Only the real-time export, above, keeps the device's rate)
        const auto wanted = juce::jmin (rate, 192000.0);
        // the Export window's job: one render, all three lossless formats; the same with a stem per mixer track
        for (const bool stems : { false, true })
        {
            exportopts::Options o;
            o.format = Format::wav;
            o.moreFormats = (1u << (int) Format::flac) | (1u << (int) Format::aiff);
            o.sampleRate = rate;
            o.wavBits = 32;
            o.flacBits = o.aiffBits = 24;
            o.dither = exportopts::DitherMode::none;
            o.tail = exportopts::TailMode::cut;
            o.stems = stems ? exportopts::Stems::mixerTracks : exportopts::Stems::none;
            const auto into = folder.getChildFile (at + (stems ? "-stems" : ""));
            into.createDirectory();
            juce::String error;
            if (ExportJob job (song, o, into.getChildFile ("song.wav")); ! job.run ({}, error))
            {
                bad.add (at + ": " + error);
                continue;
            }
            const auto written = into.findChildFiles (juce::File::findFiles, false);
            if (written.size() < 3)
                bad.add (at + (stems ? " stems" : "") + ": " + juce::String (written.size()) + " files, not 3");
            for (const auto& f : written)
                check (f, wanted, f.hasFileExtension ("wav") ? 32 : 24, into.getFileName() + "/" + f.getFileName());
        }
        // what Consolidate, Bounce to new track and Freeze write: a render at the device's rate
        juce::String error;
        const auto joined = folder.getChildFile (at + "-consolidated.wav");
        if (sessionpack::renderSelection (song, rate, joined, {}, error))
            check (joined, wanted, 32, joined.getFileName());
        else
            bad.add (joined.getFileName() + ": " + error);
        // Freeze: the channel's whole song with its tail, and its pattern's loop. The song's file ends half a second after
        // the last sound (TailMode::leave), here the sample's 3 s; its lengthTicks is the longest it may become
        std::vector<StandIn> frozen;
        error.clear();
        if (! sessionpack::renderFreeze (song, 0, rate, folder.getChildFile (at + "-frozen"), frozen, {}, error))
            bad.add (at + " freeze: " + error);
        else if (frozen.size() != 2)
            bad.add (at + " freeze: " + juce::String ((int) frozen.size()) + " files, not 2");
        for (const auto& f : frozen)
        {
            const auto whole = ! f.loop; // (not by its pattern's uid: the test song's pattern has none, 0)
            const auto stored = (double) f.lengthTicks / ppq * 60.0 / song.bpm;
            check (juce::File (juce::String::fromUTF8 (f.path.c_str(), (int) f.path.size())), wanted, 32, at + " frozen, " + (whole ? "song" : "pattern"), whole ? 3.5 : stored, whole ? 0.02 : 0.001);
            if (whole && stored < 3.5)
                bad.add (at + " frozen, song: its length says " + juce::String (stored, 4) + " s");
        }
    }
    // a 384 kHz file (as Convert audio files writes one) opened as a sample, exported at 48 kHz
    if (const auto highest = writeTone (folder, 384000.0); highest == juce::File())
        bad.add ("no 384 kHz tone");
    else
    {
        exportopts::Options o;
        o.format = Format::wav;
        o.sampleRate = 48000.0;
        o.wavBits = 24;
        o.dither = exportopts::DitherMode::none;
        o.tail = exportopts::TailMode::cut;
        const auto file = folder.getChildFile ("from-384.wav");
        juce::String error;
        if (ExportJob job (toneSong (highest), o, file); job.run ({}, error))
            check (file, 48000.0, 24, "a 384 kHz sample at 48 kHz");
        else
            bad.add ("a 384 kHz sample: " + error);
    }
    return bad.isEmpty() ? "OK (" + juce::String (files) + " files)" : "ERROR " + bad.joinIntoString ("; ");
}

namespace
{
// takes the first `most` frames, then refuses, as JUCE's AIFF writer does at 4 GB
class StoppingWriter final : public juce::AudioFormatWriter
{
public:
    StoppingWriter (std::unique_ptr<juce::AudioFormatWriter> w, std::int64_t frames)
        : juce::AudioFormatWriter (nullptr, w->getFormatName(), w->getSampleRate(), (unsigned int) w->getNumChannels(), (unsigned int) w->getBitsPerSample()),
          to (std::move (w)), most (frames)
    {
        usesFloatingPointData = to->isFloatingPoint();
    }
    bool write (const int** data, int frames) override
    {
        if (taken + frames > most)
            return false;
        taken += frames;
        return to->write (data, frames);
    }

private:
    std::unique_ptr<juce::AudioFormatWriter> to;
    std::int64_t most, taken = 0;
};
} // namespace

juce::String cutOff192fSelfTest (juce::String& log)
{
    using exportopts::Format;
    const juce::TemporaryFile scratch;
    const auto folder = scratch.getFile().getSiblingFile (scratch.getFile().getFileNameWithoutExtension() + "-cutoff192f");
    if (! folder.createDirectory())
        return "ERROR no folder";
    struct CleanUp
    {
        juce::File f;
        ~CleanUp()
        {
            ExportJob::writerForTest() = nullptr;
            f.deleteRecursively();
        }
    } cleanUp { folder };
    const auto tone = writeTone (folder);
    if (tone == juce::File())
        return "ERROR no tone";
    const auto song = toneSong (tone);
    const juce::String older ("the older file");
    juce::StringArray bad;
    int exports = 0;
    for (const auto format : { Format::wav, Format::flac, Format::aiff, Format::ogg })
        for (const bool stops : { false, true })
        {
            exportopts::Options o;
            o.format = format;
            o.sampleRate = 44100.0;
            o.dither = exportopts::DitherMode::none;
            o.tail = exportopts::TailMode::leave; // (written while it renders)
            const auto what = juce::String (exportopts::extension (format)) + (stops ? ", stopped" : ", whole");
            const auto into = folder.getChildFile (juce::String (exports));
            into.createDirectory();
            const auto alone = into.getChildFile ("song" + juce::String (exportopts::extension (format)));
            const auto mix = into.getChildFile ("mix" + juce::String (exportopts::extension (format)));
            const auto stem = into.getChildFile ("stem" + juce::String (exportopts::extension (format)));
            for (const auto& f : { alone, mix, stem })
                f.replaceWithText (older);
            int asked = 0;
            ExportJob::writerForTest() = [&asked, stops] (std::unique_ptr<juce::AudioFormatWriter> w) -> std::unique_ptr<juce::AudioFormatWriter> {
                ++asked;
                if (! stops)
                    return w;
                return std::make_unique<StoppingWriter> (std::move (w), 44100);
            };
            const auto expect = [&] (const juce::File& file, bool ok, const juce::String& error) {
                const auto kept = file.getSize() == older.length() && file.loadFileAsString() == older;
                log << what << ", " << file.getFileNameWithoutExtension() << ": " << (ok ? "written" : "refused, " + error) << (kept ? ", the older file is still there" : "") << "\n";
                if (ok == stops || kept != stops || (stops && ! error.contains (file.getFileName())))
                    bad.add (what + ", " + file.getFileNameWithoutExtension() + ": " + (ok ? "reported as written" : "refused: " + error));
            };
            juce::String error;
            {
                ExportJob job (song, o, alone);
                const auto ok = job.run ({}, error);
                expect (alone, ok, error);
            }
            // the song and a stem from one render
            {
                StemPass pass (song, o, { { 0, mix }, { 1, stem } });
                error.clear();
                if (! pass.run ({}, error))
                    bad.add (what + ", stems: " + error);
                else
                    for (std::size_t i = 0; i < pass.size(); ++i)
                    {
                        if (pass.result (i) == StemPass::Result::separate)
                            bad.add (what + ": not made in one render: " + pass.whySeparate (i));
                        else
                            expect (i == 0 ? mix : stem, pass.result (i) == StemPass::Result::written, pass.getError (i));
                    }
            }
            ExportJob::writerForTest() = nullptr;
            if (asked != 3)
                bad.add (what + ": " + juce::String (asked) + " files written while rendering, not 3");
            if (const auto left = into.findChildFiles (juce::File::findFiles, false).size(); left != 3)
                bad.add (what + ": " + juce::String (left) + " files in the folder, not 3");
            ++exports;
        }
    return bad.isEmpty() ? "OK (" + juce::String (exports * 3) + " files)" : "ERROR " + bad.joinIntoString ("; ");
}
} // namespace lynx
