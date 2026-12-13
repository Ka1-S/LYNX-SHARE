// Round 190vi (issue #400, SCHWARDICHTER, Windows 11): "Export fehlgeschlagen / … konnte nicht geschrieben werden" for
// "C:\Users\…\Frau unterm Türschlitz durchschieben\Frau unterm Türschlitz durchschieben.wav"; "ue" for "ü" worked.
// The WAV's extra data (FL's loop and Playlist markers, on by default) was appended by a std::fstream opened with the
// UTF-8 std::string path: Windows reads a narrow path in the ANSI code page, so it named another file and the export
// failed after the render. Fixed in every place LYNX's own code opens a path (core/Utf8Path.h); here the app writes every
// format it exports or saves into folders and files named with ä ö ü ß é, CJK and an emoji, and reads them back:
//   the mix (the Export window's job, FL's extra data on): WAV (its smpl and cue chunks there), FLAC, AIFF, MP3, OGG;
//   the stems (Split mixer tracks); MIDI; .lynx (saved and opened again); .flp and its zip (opened again); .als; .dawproject;
//   .flm; Render to audio; Freeze; an SFZ with its sample. The sample it all plays sits in a Unicode folder too.
// --round190vitest <report>; --selftest "round190vi".

#include "engine/UnicodePath190viTest.h"

#include "core/ExportOptions.h"
#include "core/Sfz.h"
#include "core/SoundFont.h"
#include "engine/AudioEngine.h"
#include "engine/Exporter.h"
#include "engine/FlStudioExport.h"
#include "engine/MidiFileIo.h"
#include "engine/ProjectFile.h"
#include "ui/AlsExportDialog.h"
#include "ui/DawProjectExport.h"
#include "ui/ExportDialog.h"
#include "ui/FlmExportDialog.h"

#include <cmath>
#include <cstring>

namespace lynx
{
namespace
{
// "Frau unterm Türschlitz durchschieben" (the report), with ß é, CJK and an emoji outside the BMP (a surrogate pair in UTF-16)
juce::String unicodeName()
{
    return juce::String::fromUTF8 ("Frau unterm T\xC3\xBCrschlitz durchschieben \xC3\xA4\xC3\xB6\xC3\xBC \xC3\x9F \xC3\xA9 \xE4\xBE\x8B \xF0\x9F\x8E\xB5");
}

bool writeTone (const juce::File& file)
{
    juce::AudioBuffer<float> b (1, 48000);
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (0, i, (float) (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0) * std::exp (-2.0 * i / 48000.0)));
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (file.createOutputStream().release(), 48000.0, 1, 24, {}, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

Song unicodeSong (const juce::File& sample)
{
    Song s;
    s.mixer = Song::defaultMixer (3);
    ChannelDef ch;
    ch.instrument = InstrumentKind::sampler;
    ch.samplePath = sample.getFullPathName().toStdString();
    ch.name = juce::String::fromUTF8 ("Kl\xC3\xA4nge \xE4\xBE\x8B").toStdString();
    ch.mixerTrack = 1;
    s.channels.push_back (ch);
    auto& p = s.patterns.emplace_back();
    for (int k = 0; k < 4; ++k)
        p.notes.push_back ({ (std::int64_t) k * ppq, ppq / 2, 0, 60 + k, 0.8f });
    p.sortNotes();
    Clip clip;
    clip.length = 4 * ppq;
    s.playlist.push_back (clip);
    // the same sample as an audio clip (the .als and .dawproject carry it as a clip)
    ChannelDef audio;
    audio.instrument = InstrumentKind::audioClip;
    audio.samplePath = ch.samplePath;
    audio.name = "Audio";
    audio.mixerTrack = 2;
    s.channels.push_back (audio);
    Clip a;
    a.kind = ClipKind::audio;
    a.channel = 1;
    a.track = 1;
    a.length = ppq;
    s.playlist.push_back (a);
    Marker m;
    m.tick = ppq;
    m.name = juce::String::fromUTF8 ("Strophe \xC3\xBC").toStdString();
    s.addMarker (m);
    return s;
}

// whether the file holds the 4-byte chunk id `id` (binary: not a string search)
bool hasChunk (const juce::File& f, const char* id)
{
    juce::MemoryBlock data;
    if (! f.loadFileAsData (data) || data.getSize() < 4)
        return false;
    const auto* b = static_cast<const char*> (data.getData());
    for (size_t i = 0; i + 4 <= data.getSize(); ++i)
        if (std::memcmp (b + i, id, 4) == 0)
            return true;
    return false;
}

juce::String filesUnder (const juce::File& dir)
{
    juce::StringArray names;
    for (const auto& e : juce::RangedDirectoryIterator (dir, true, "*", juce::File::findFiles))
        names.add (e.getFile().getRelativePathFrom (dir));
    return names.joinIntoString (", ");
}
} // namespace

juce::String unicodePath190viSelfTest (const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("lynx190vi-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    struct Cleanup
    {
        juce::File f;
        ~Cleanup() { f.deleteRecursively(); }
    } cleanup { root };
    const auto folder = root.getChildFile (unicodeName());
    if (! folder.createDirectory())
        return "ERROR can't create " + folder.getFullPathName();
    const auto name = juce::String::fromUTF8 ("Frau unterm T\xC3\xBCrschlitz durchschieben");
    juce::StringArray errors;
    auto fail = [&] (const juce::String& what) {
        errors.add (what);
        say ("FAIL " + what);
    };
    auto pass = [&] (const juce::String& what) { say ("ok   " + what); };

    // the sample every render plays, in the Unicode folder ("Klänge 例.wav")
    const auto sample = folder.getChildFile (juce::String::fromUTF8 ("Kl\xC3\xA4nge \xE4\xBE\x8B.wav"));
    if (! writeTone (sample))
        return "ERROR can't write " + sample.getFullPathName();
    const auto song = unicodeSong (sample);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    // ---- 1. the mix, as the Export window makes it (FL's extra data on), in each format -------------------------------
    struct Fmt
    {
        exportopts::Format format;
        bool readable; // JUCE reads it back
    };
    for (const auto& f : { Fmt { exportopts::Format::wav, true }, Fmt { exportopts::Format::flac, true }, Fmt { exportopts::Format::aiff, true },
                           Fmt { exportopts::Format::mp3, false }, Fmt { exportopts::Format::ogg, true } })
    {
        exportopts::Options o;
        o.format = f.format;
        o.sampleRate = 48000.0;
        o.pluginWarmUp = false;
        const auto file = folder.getChildFile (name + exportopts::extension (f.format));
        const juce::String label = exportopts::formatName (f.format);
        ExportJob job (song, o, file);
        job.setExtraData (true); // (the Export window's: loop and Playlist markers in the WAV)
        juce::String error;
        if (! job.run ({}, error))
        {
            fail (label + ": " + error);
            continue;
        }
        if (! file.existsAsFile() || file.getSize() < 1000)
        {
            fail (label + ": no file at " + file.getFullPathName());
            continue;
        }
        if (job.getPeak() < 0.05f)
        {
            fail (label + ": silent (the sample in the Unicode folder was not played), peak " + juce::String (job.getPeak()));
            continue;
        }
        if (f.readable)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
            if (reader == nullptr || reader->lengthInSamples < 48000)
            {
                fail (label + ": can't be read back");
                continue;
            }
        }
        if (f.format == exportopts::Format::wav)
        {
            if (! hasChunk (file, "smpl") || ! hasChunk (file, "cue "))
            {
                fail ("WAV: the loop / marker chunks are missing");
                continue;
            }
        }
        pass (label + " " + file.getFileName());
    }

    // ---- 2. the stems (Split mixer tracks, one render) --------------------------------------------------------------
    {
        exportopts::Options o;
        o.sampleRate = 48000.0;
        o.pluginWarmUp = false;
        o.stems = exportopts::Stems::mixerTracks;
        o.stemsIncludeMaster = true;
        const auto stems = folder.getChildFile (juce::String::fromUTF8 ("Stems \xC3\xBC \xE4\xBE\x8B"));
        stems.createDirectory();
        const auto plan = planStemExport (song, o, stems.getChildFile (name + ".wav"));
        const auto written = runStemExport (plan, [] (std::function<void()> f) { f(); }, {}, {}, {}, {});
        int present = 0;
        for (const auto& item : plan.items)
            present += item.file.existsAsFile() && item.file.getSize() > 1000 ? 1 : 0;
        if (plan.items.empty() || written != (int) plan.items.size() || present != (int) plan.items.size())
            fail ("stems: " + juce::String (written) + " of " + juce::String ((int) plan.items.size()) + " written, " + juce::String (present) + " on disk");
        else
            pass ("stems: " + juce::String (present) + " files");
    }

    // ---- 3. MIDI ----------------------------------------------------------------------------------------------------
    {
        const auto file = folder.getChildFile (name + ".mid");
        juce::String error;
        if (! MidiFileIo::saveSong (song, file, error))
            fail ("MIDI: " + error);
        else if (const auto back = MidiFileIo::loadSong (file, error); ! back || back->patterns.empty())
            fail ("MIDI: not read back: " + error);
        else
            pass ("MIDI " + file.getFileName());
    }

    // ---- 4. the project (.lynx): saved, opened again, the sample's Unicode path kept --------------------------------
    {
        const auto file = folder.getChildFile (name + ".lynx");
        juce::String error;
        if (! ProjectFile::save (song, file, error))
            fail (".lynx: " + error);
        else if (const auto back = ProjectFile::load (file, error); ! back || back->channels.empty() || back->channels[0].samplePath != song.channels[0].samplePath)
            fail (".lynx: not opened again the same: " + error);
        else
            pass (".lynx " + file.getFileName());
    }

    // ---- 5. FL Studio: .flp and the zip with its samples, the .flp opened again --------------------------------------
    for (const bool zip : { false, true })
    {
        const auto file = folder.getChildFile (name + (zip ? ".zip" : ".flp"));
        flstudio::Written written;
        juce::String error;
        if (! flstudio::write (song, flstudio::optionsFor (nullptr, flpexport::LynxOnly::substitute), file, zip, written, error))
        {
            fail ((zip ? ".zip: " : ".flp: ") + error);
            continue;
        }
        if (zip)
        {
            juce::ZipFile z (file);
            if (z.getNumEntries() < 2)
                fail (".zip: " + juce::String (z.getNumEntries()) + " entries");
            else
                pass (".zip " + juce::String (z.getNumEntries()) + " entries");
            continue;
        }
        AudioEngine loader (false);
        if (! loader.importFlpFile (file, error))
            fail (".flp: not opened again: " + error);
        else if (loader.getSong().channels.empty() || ! juce::File (juce::String::fromUTF8 (loader.getSong().channels[0].samplePath.c_str())).existsAsFile())
            fail (".flp: the sample in the Unicode folder is not found again");
        else
            pass (".flp " + file.getFileName());
    }

    // ---- 6. Ableton Live (.als, samples collected), DAWproject, FL Studio Mobile ------------------------------------
    {
        juce::StringArray notes;
        juce::String error;
        const auto als = writeAlsProject (song, nullptr, AlsVersion::live12, true, folder, name, notes, error);
        if (als == juce::File() || ! als.existsAsFile())
            fail (".als: " + error);
        else if (! als.getParentDirectory().getChildFile ("Samples/Imported").getChildFile (sample.getFileName()).existsAsFile())
            fail (".als: the sample was not collected (" + filesUnder (als.getParentDirectory()) + ")");
        else
            pass (".als " + als.getFileName());
    }
    {
        const auto file = folder.getChildFile (name + ".dawproject");
        juce::StringArray notes;
        juce::String error;
        if (! writeDawProjectFile (song, nullptr, file, notes, error))
            fail (".dawproject: " + error);
        else if (juce::ZipFile z (file); z.getEntry ("project.xml") == nullptr || z.getNumEntries() < 3)
            fail (".dawproject: " + juce::String (z.getNumEntries()) + " entries");
        else
            pass (".dawproject " + juce::String (z.getNumEntries()) + " entries");
    }
    {
        const auto file = folder.getChildFile (name + ".flm");
        FlmExportResult result;
        juce::String error;
        if (! writeFlmCopy (song, file, result, error) || ! file.existsAsFile())
            fail (".flm: " + error);
        else
            pass (".flm " + file.getFileName());
    }

    // ---- 7. Render to audio and Freeze (their files beside the project, in the Unicode folder) -----------------------
    {
        AudioEngine engine (false);
        engine.setRecordingTarget (folder.getChildFile ("Recordings"), name);
        engine.setSong (song);
        const auto renders = folder.getChildFile (juce::String::fromUTF8 ("Renders \xC3\xA9"));
        renders.createDirectory();
        if (const auto why = bounceInsertToAudioNow (engine, 1, false, renders); why.isNotEmpty())
            fail ("Render to audio: " + why);
        else if (renders.getNumberOfChildFiles (juce::File::findFiles, "*.wav") < 1)
            fail ("Render to audio: no file in " + renders.getFullPathName());
        else
            pass ("Render to audio");

        if (const auto why = freezeChannelNow (engine, 0); why.isNotEmpty())
            fail ("Freeze: " + why);
        else if (const auto& f = engine.getSong().channels[0].freeze; ! f.on()
                 || ! juce::File (juce::String::fromUTF8 (f.stems[0].path.c_str())).existsAsFile()
                 || ! juce::File (juce::String::fromUTF8 (f.stems[0].path.c_str())).isAChildOf (folder))
            fail ("Freeze: no frozen audio in the Unicode folder");
        else
        {
            pass ("Freeze");
            unfreezeChannel (engine, 0);
        }
    }

    // ---- 8. an SFZ and its sample, read from the Unicode folder (core/Sfz.cpp) ---------------------------------------
    {
        const auto file = folder.getChildFile (name + ".sfz");
        file.replaceWithText ("<region> sample=" + sample.getFileName() + " lokey=0 hikey=127 pitch_keycenter=60\n", false, false, "\n");
        std::string error;
        const auto font = sfz::loadFile (file.getFullPathName().toStdString(), &error);
        if (font == nullptr)
            fail ("SFZ: " + juce::String::fromUTF8 (error.c_str()));
        else
            pass ("SFZ " + file.getFileName());
    }

    say ("folder: " + folder.getFullPathName());
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}
} // namespace lynx
