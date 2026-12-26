// LYNX --aratest <plugin.vst3> <audio.wav> <out folder> [project.lynx] (round 190kx): ARA 2 hosting end to end, no window.
//  1. the plugin file is scanned (in a child process, as every scan) and must list an ARA main factory;
//  2. a song with one audio clip channel playing the whole file is exported twice: as a plain audio clip ("plain.wav") and
//     edited in the ARA plugin without any edit ("ara.wav"): the plugin must play the clip where it is (an untouched
//     Melodyne region plays the audio back as it was: level and timing match, the difference is reported);
//  3. the ARA document is archived as a save does, given to a new engine as an open does, and exported again
//     ("restored.wav"): the archive must be read back and play the same;
//  4. with a project (a .lynx whose audio clips were edited in the plugin's own window), that project is exported
//     ("project.wav"): what the edits made, for the round's comparisons.
//  5. (round 190oq) the plugin as an ARA insert on the channel's mixer track: "insert.wav" = "ara.wav"; bypassed =
//     "plain.wav"; the insert's ARA mode saved and read back;
//  6. (round 190oq) under tempo automation (90 → 150 BPM): "tempo-ara.wav" lines up with "tempo-plain.wav" (the regions,
//     the tempo entries and the play head follow the tempo map).
// Writes <out>/aratest.txt; result=OK when 1-3, 5 and 6 hold.
// Round 192e (issue #556): araWaitTest at the end, LYNX --arawaittest <LYNX Test ARA.vst3> <report.txt> (Linux).

#include "engine/AraHost.h"
#include "engine/SafeText.h"
#include "engine/AudioEngine.h"
#include "engine/Exporter.h"
#include "engine/ProjectFile.h"
#include "core/AraContent.h"
#include "core/AraRegions.h"
#include "core/KeyRegions.h"
#include "core/ProjectKey.h"

#include <condition_variable>
#include <numeric>
#include <thread>

#if JUCE_WINDOWS || JUCE_LINUX
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); } // (juce_Messaging_*.cpp)
#endif

namespace lynx
{
namespace
{
struct Wave
{
    std::vector<float> l, r;
    double rate = 0.0;
};

Wave readWave (const juce::File& file)
{
    Wave w;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return w;
    juce::AudioBuffer<float> b ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    w.rate = reader->sampleRate;
    w.l.assign (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    const auto* r = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
    w.r.assign (r, r + b.getNumSamples());
    return w;
}

double rms (const std::vector<float>& x, std::size_t from = 0, std::size_t n = ~std::size_t { 0 })
{
    double s = 0.0;
    std::size_t c = 0;
    for (auto i = from; i < x.size() && c < n; ++i, ++c)
        s += (double) x[i] * x[i];
    return c > 0 ? std::sqrt (s / (double) c) : 0.0;
}

// the lag (samples, −maxLag…maxLag) at which `b` best matches `a` (b[i + lag] ~ a[i]) over their first 8 seconds at
// 48 kHz, and the normalised correlation there: a coarse search every 8 samples, then every sample around the best
double correlationAt (const std::vector<float>& a, const std::vector<float>& b, int lag, int step)
{
    const auto n = (long) std::min<std::size_t> (std::min (a.size(), b.size()), 384000);
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (long i = std::max (0L, (long) -lag); i < n && i + lag < (long) b.size(); i += step)
    {
        const double x = a[(std::size_t) i], y = b[(std::size_t) (i + lag)];
        ab += x * y;
        aa += x * x;
        bb += y * y;
    }
    return aa > 0.0 && bb > 0.0 ? ab / std::sqrt (aa * bb) : 0.0;
}

std::pair<int, double> bestLag (const std::vector<float>& a, const std::vector<float>& b, int maxLag)
{
    auto coarse = std::pair<int, double> { 0, -2.0 };
    for (int lag = -maxLag; lag <= maxLag; lag += 8)
        if (const auto c = correlationAt (a, b, lag, 5); c > coarse.second)
            coarse = { lag, c };
    auto best = std::pair<int, double> { coarse.first, correlationAt (a, b, coarse.first, 1) };
    for (int lag = coarse.first - 8; lag <= coarse.first + 8; ++lag)
        if (const auto c = correlationAt (a, b, lag, 1); c > best.second)
            best = { lag, c };
    return best;
}

juce::String db (double v) { return juce::String (juce::Decibels::gainToDecibels ((float) v, -200.0f), 2) + " dB"; }

// Round 190xk (gap S7): LYNX_ARATEST_BENCH=1 (no editor) / 2 (the plugin's editor on screen): the UI thread's cost of
// Playlist edits on a song with two ARA channels of eight clips each, as a user's edits arrive (a clip drag at 60 mouse
// moves a second, keyboard nudges, edits that touch no ARA clip, a clip deleted ahead of them, clips added, a track muted
// and unmuted). Per step: the edit plus the messages handled in its 16 ms frame (ms); after each scenario the host's
// calls into the plugin and whether its regions are the song's. Writes <out>/arabench.txt.
#if JUCE_WINDOWS || JUCE_LINUX
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

// the message loop for `ms`: the time spent in message callbacks
double pumpFor (double ms)
{
    double busy = 0.0;
    const auto until = nowMs() + ms;
    while (nowMs() < until)
    {
        const auto at = nowMs();
        bool any = false;
        for (int k = 0; k < 256 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++k)
            any = true;
        if (any)
            busy += nowMs() - at;
        juce::Thread::sleep (1);
    }
    return busy;
}

juce::String araBench (const juce::PluginDescription& plugin, const juce::File& audio, double seconds, const juce::File& out, int mode,
                       const std::function<void (const juce::String&)>& say)
{
    juce::StringArray lines, errors;
    auto put = [&] (const juce::String& line) {
        lines.add (line);
        say (line);
    };
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer();
    song.mode = PlayMode::song;
    const AraLink link { plugin.createIdentifierString().toStdString(), plugin.name.toStdString() };
    for (int k = 0; k < 2; ++k)
    {
        ChannelDef ch;
        ch.name = k == 0 ? "Vocal A" : "Vocal B";
        ch.instrument = InstrumentKind::audioClip;
        ch.samplePath = audio.getFullPathName().toStdString();
        ch.volume = audioClipUnityVolume;
        ch.uid = 4242 + (std::uint64_t) k;
        ch.ara = link;
        song.channels.push_back (ch);
    }
    // four pattern clips ahead of the audio clips in the Playlist (a deleted one moves every audio clip's index)
    for (int k = 0; k < 4; ++k)
    {
        Clip p;
        p.kind = ClipKind::pattern;
        p.track = 4;
        p.start = (std::int64_t) k * 4 * ppq;
        p.length = 4 * ppq;
        p.uid = 500 + (std::uint64_t) k;
        song.playlist.push_back (p);
    }
    const auto spt = ara::secondsPerTick (song);
    const auto bars2 = (std::int64_t) 8 * ppq; // (2 bars: 4 s at 120 BPM)
    const auto sourceTicks = (std::int64_t) std::floor (seconds / spt);
    for (int k = 0; k < 16; ++k)
    {
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = k / 8;
        c.track = k / 8;
        c.start = (std::int64_t) (k % 8) * (bars2 + 2 * ppq);
        c.length = std::min<std::int64_t> (bars2, std::max<std::int64_t> (ppq, sourceTicks / 2));
        c.offset = sourceTicks > c.length ? ((std::int64_t) (k % 8) * 2 * ppq) % (sourceTicks - c.length) : 0;
        c.uid = 900 + (std::uint64_t) k;
        song.playlist.push_back (c);
    }

    AudioEngine live (false);
    live.getTransport().sampleRate.store (48000.0);
    live.setSong (song);
    auto* host = live.getAraHost();
    if (host == nullptr || host->instanceCount() != 2)
        return "ERROR bench: " + juce::String (host != nullptr ? host->instanceCount() : 0) + " ARA instances (2 expected)";
    bool gesture = false;
    host->gestureActive = [&gesture] { return gesture; };
    const auto start = nowMs();
    while (host->analysing() && nowMs() - start < 180000.0)
        pumpFor (50.0);
    put ("bench: analysis " + juce::String ((nowMs() - start) / 1000.0, 2) + " s, mode " + juce::String (mode));

    std::unique_ptr<juce::DocumentWindow> window;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (mode == 2)
        if (auto* instance = host->pluginOf (4242))
            if ((editor.reset (instance->createEditorIfNeeded()), editor != nullptr))
            {
                window = std::make_unique<juce::DocumentWindow> ("LYNX 190xk ARA bench - " + plugin.name, juce::Colours::black, juce::DocumentWindow::closeButton);
                window->setUsingNativeTitleBar (true);
                window->setContentNonOwned (editor.get(), true);
                window->setTopLeftPosition (60, 60);
                window->setVisible (true);
                host->showChannelsInEditor (4242, { 4242, 4243 });
                pumpFor (3000.0);
                put ("bench: editor on screen (" + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()) + ")");
            }

    // whether the plugin's regions are the song's now
    auto consistent = [&] {
        const auto& s = live.getSong();
        for (int i = 0; i < 2; ++i)
        {
            auto want = ara::regionsOf (s, i, seconds);
            auto have = host->placedRegions (s.channels[(std::size_t) i].uid);
            if (want.size() != have.size())
                return false;
            for (const auto& w : want)
            {
                auto it = std::find_if (have.begin(), have.end(), [&w] (const auto& h) { return h.clipUid == w.clipUid; });
                if (it == have.end() || std::abs (it->playStart - w.playStart) > 1e-9 || std::abs (it->playDuration - w.playDuration) > 1e-9
                    || std::abs (it->sourceStart - w.sourceStart) > 1e-9 || std::abs (it->sourceDuration - w.sourceDuration) > 1e-9)
                    return false;
            }
        }
        return true;
    };
    auto indexOfUid = [&live] (std::uint64_t uid) {
        const auto& pl = live.getSong().playlist;
        for (std::size_t i = 0; i < pl.size(); ++i)
            if (pl[i].uid == uid)
                return (int) i;
        return -1;
    };

    double totalBusy = 0.0, worst = 0.0;
    auto scenario = [&] (const juce::String& name, int steps, double frameMs, bool inGesture, const std::function<void (Song&, int)>& edit) {
        const auto before = host->stats();
        std::vector<double> frames;
        gesture = inGesture;
        for (int k = 0; k < steps; ++k)
        {
            const auto t0 = nowMs();
            live.editSong ([&edit, k] (Song& s) { edit (s, k); });
            const auto took = nowMs() - t0;
            frames.push_back (took + pumpFor (std::max (1.0, frameMs - took)));
        }
        gesture = false;
        const auto settle = pumpFor (800.0);
        const auto after = host->stats();
        auto sorted = frames;
        std::sort (sorted.begin(), sorted.end());
        const auto sum = std::accumulate (frames.begin(), frames.end(), 0.0);
        const auto p95 = sorted.empty() ? 0.0 : sorted[(std::size_t) std::min<double> ((double) sorted.size() - 1, std::ceil (0.95 * (double) sorted.size()) - 1)];
        const auto ok = consistent();
        totalBusy += sum + settle;
        worst = std::max ({ worst, sorted.empty() ? 0.0 : sorted.back(), settle });
        put ("bench " + name + ": steps " + juce::String (steps) + ", frame ms mean " + juce::String (sum / std::max<double> (1, steps), 2) + " p95 "
             + juce::String (p95, 2) + " max " + juce::String (sorted.empty() ? 0.0 : sorted.back(), 2) + ", total " + juce::String (sum, 1)
             + " ms, after the last step " + juce::String (settle, 1) + " ms; ARA: edit cycles " + juce::String ((int) (after.editCycles - before.editCycles))
             + ", regions made " + juce::String ((int) (after.regionsMade - before.regionsMade)) + " changed "
             + juce::String ((int) (after.regionsChanged - before.regionsChanged)) + " removed " + juce::String ((int) (after.regionsRemoved - before.regionsRemoved))
             + ", re-prepared " + juce::String ((int) (after.reprepared - before.reprepared)) + ", context updates "
             + juce::String ((int) (after.contextUpdates - before.contextUpdates)) + ", syncs " + juce::String ((int) (after.syncs - before.syncs))
             + " (unchanged " + juce::String ((int) (after.unchanged - before.unchanged)) + ", held back " + juce::String ((int) (after.heldBack - before.heldBack))
             + ", applied later " + juce::String ((int) (after.appliedLater - before.appliedLater)) + "), model ms "
             + juce::String (after.modelMs - before.modelMs, 1) + " longest " + juce::String (after.longestMs, 1) + "; regions = song: " + (ok ? "yes" : "NO"));
        if (! ok)
            errors.add (name + ": the plugin's regions are not the song's");
    };

    const auto dragged = (std::uint64_t) 903;
    scenario ("drag", 60, 16.0, true, [&] (Song& s, int) {
        if (const auto i = indexOfUid (dragged); i >= 0)
            s.playlist[(std::size_t) i].start += ppq / 4;
    });
    scenario ("nudge", 30, 33.0, false, [&] (Song& s, int) {
        if (const auto i = indexOfUid (dragged); i >= 0)
            s.playlist[(std::size_t) i].start -= ppq / 4;
    });
    scenario ("unrelated", 30, 16.0, false, [] (Song& s, int k) { s.mixer[3].volume = 0.5f + 0.01f * (float) (k % 10); });
    scenario ("delete-ahead", 1, 16.0, false, [] (Song& s, int) {
        if (! s.playlist.empty() && s.playlist.front().kind == ClipKind::pattern)
            s.playlist.erase (s.playlist.begin());
    });
    scenario ("add", 3, 16.0, false, [&] (Song& s, int k) {
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = 0;
        c.track = 0;
        c.start = (std::int64_t) (90 + 4 * k) * ppq;
        c.length = 2 * ppq;
        c.uid = 1000 + (std::uint64_t) k;
        s.playlist.push_back (c);
    });
    scenario ("mute-track", 2, 16.0, false, [] (Song& s, int k) {
        if (s.playlistTracks.size() < 2)
            s.playlistTracks.resize (2);
        s.playlistTracks[1].muted = k == 0;
    });

    put ("bench total: UI busy " + juce::String (totalBusy, 1) + " ms, longest frame " + juce::String (worst, 1) + " ms");
    if (window != nullptr)
    {
        window->clearContentComponent();
        window.reset();
        editor.reset();
    }
    out.getChildFile ("arabench.txt").replaceWithText (lines.joinIntoString ("\n") + "\n");
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}

// Round 190yd (ledger B12): LYNX_ARATEST_PROBE=1 — what the plugin does with the host's key and chords, what it gives back
// (notes, key, tempo, chords), its analysis progress, and the shared undo (its document archive given back into the
// existing document by an undo / redo, and a "Stop editing" undone) with a project edited in its window. Facts in
// <out>/araprobe.txt; ERROR only when the host side breaks (no instance, no read back where the plugin offers it).
juce::String noteLine (const std::vector<ara::ReadNote>& notes, int count = 6)
{
    juce::String s;
    for (int i = 0; i < (int) notes.size() && i < count; ++i)
        s << " [" << juce::String (notes[(std::size_t) i].start, 3) << "+" << juce::String (notes[(std::size_t) i].length, 3) << " p"
          << notes[(std::size_t) i].pitch << " v" << juce::String (notes[(std::size_t) i].volume, 2) << "]";
    return s;
}
juce::String keyLine (const std::vector<ara::KeySig>& keys)
{
    juce::String s;
    for (const auto& k : keys)
    {
        juce::String iv;
        for (const auto v : k.intervals)
            iv << (v != 0 ? "1" : "0");
        const auto lk = ara::projectKeyOf (k);
        s << " [" << k.quarters << "q root " << k.root << " " << iv << " '" << lynx::utf8text::toJuce (k.name) << "' = "
          << (lk ? juce::String (projectkey::name (*lk)) : juce::String ("?")) << "]";
    }
    return s;
}
juce::String readLine (const ara::ReadBack& r)
{
    return "from " + juce::String (r.from) + ", notes " + (r.notesAvailable ? juce::String ((int) r.notes.size()) : juce::String ("n/a")) + noteLine (r.notes)
           + "; tempo entries " + juce::String ((int) r.tempos.size()) + " (" + juce::String (ara::bpmOf (r.tempos), 3) + " BPM); keys "
           + juce::String ((int) r.keys.size()) + keyLine (r.keys) + "; chords " + juce::String ((int) r.chords.size());
}

bool waitAnalysed (AudioEngine& e, double maxMs)
{
    const auto start = nowMs();
    pumpFor (300.0);
    while (e.getAraHost() != nullptr && e.getAraHost()->analysing() && nowMs() - start < maxMs)
        pumpFor (100.0);
    pumpFor (1500.0); // (the heartbeat takes the baseline archive after the analysis)
    return e.getAraHost() != nullptr && ! e.getAraHost()->analysing();
}

juce::String araProbe (const juce::PluginDescription& plugin, const Song& base, const juce::File& project, const juce::File& out,
                       const std::function<void (const juce::String&)>& say)
{
    juce::StringArray lines, errors;
    auto put = [&] (const juce::String& line) {
        lines.add (line);
        say ("probe: " + line);
    };
    // 1. key and chords to the plugin, read back, progress
    {
        auto song = base;
        song.channels[0].ara = { plugin.createIdentifierString().toStdString(), plugin.name.toStdString() };
        projectkey::set (song, projectkey::Key { 9, keyregions::minorScale() }); // A minor
        const int roots[] = { 9, 5, 0, 7 }; // Am F C G, a bar each
        for (int k = 0; k < 8; ++k)
        {
            SongChord c;
            c.start = (std::int64_t) k * 4 * ppq;
            c.length = 4 * ppq;
            c.root = roots[k % 4];
            c.quality = k % 4 == 0 ? 1 : 0;
            c.uid = 1 + (std::uint64_t) k;
            song.chords().push_back (c);
        }
        put ("song: key " + juce::String (projectkey::name (*projectkey::get (song))) + ", " + juce::String ((int) ara::keySignatures (song).size())
             + " key signature(s), " + juce::String ((int) ara::sheetChords (song).size()) + " sheet chord(s)");
        AudioEngine live (false);
        live.getTransport().sampleRate.store (48000.0);
        std::vector<std::pair<double, float>> progress;
        const auto t0 = nowMs();
        live.onAraProgress = [&] (const std::vector<AraHost::Progress>& p) { progress.push_back ({ nowMs() - t0, p.empty() ? 2.0f : p.front().fraction }); };
        live.setSong (song);
        auto* host = live.getAraHost();
        if (host == nullptr || host->instanceCount() != 1)
            return "ERROR probe: no ARA instance";
        const auto done = waitAnalysed (live, 180000.0);
        juce::String p;
        for (std::size_t i = 0; i < progress.size(); i += std::max<std::size_t> (1, progress.size() / 12))
            p << " " << juce::String (progress[i].first / 1000.0, 1) << "s:" << juce::String (progress[i].second, 2);
        if (! progress.empty())
            p << " last " << juce::String (progress.back().first / 1000.0, 1) << "s:" << juce::String (progress.back().second, 2);
        put ("progress: analysed " + juce::String (done ? "yes" : "NO") + ", " + juce::String ((int) progress.size()) + " report(s):" + p);
        const auto cs = host->contentStats();
        put ("the plugin read: tempo " + juce::String (cs.tempoReads) + "x, bars " + juce::String (cs.barReads) + "x, key " + juce::String (cs.keyReads)
             + "x, chords " + juce::String (cs.chordReads) + "x; archive steps " + juce::String (cs.steps) + ", refreshes " + juce::String (cs.refreshes));
        const auto uid = song.channels[0].uid;
        put ("read back, clip: " + readLine (host->readBack (uid, song.playlist[0].uid)));
        put ("read back, edited audio: " + readLine (host->readBackChannel (uid, false)));
        put ("read back, source: " + readLine (host->readBackChannel (uid, true)));
        put ("has edits (none made): " + juce::String (host->hasEdits (uid) ? "yes" : "no"));
        // the key changes while the document exists: the plugin is told (harmonies scope) and may read it again
        live.editSong ([] (Song& s) { projectkey::set (s, projectkey::Key { 2, keyregions::majorScale() }); });
        pumpFor (1500.0);
        const auto cs2 = host->contentStats();
        put ("key changed to D major: key reads " + juce::String (cs.keyReads) + " -> " + juce::String (cs2.keyReads) + "; read back keys:"
             + keyLine (host->readBack (uid, song.playlist[0].uid).keys));
        if (! live.getSong().araDocuments.empty())
            put ("the song keeps the document: " + juce::String ((int) live.getSong().araDocuments[0].archive.size()) + " base64 bytes");
        else
            errors.add ("probe: the song got no archive after the analysis");
    }

    // 2. shared undo with a project edited in the plugin's window
    if (project.existsAsFile())
    {
        juce::String error;
        auto edited = ProjectFile::load (project, error);
        int ch = -1;
        if (edited)
            for (int i = 0; i < (int) edited->channels.size() && ch < 0; ++i)
                if (ara::isAraChannel (*edited, i))
                    ch = i;
        if (! edited || ch < 0 || edited->araDocuments.empty())
            errors.add ("probe: " + project.getFileName() + " has no ARA channel with a document");
        else
        {
            const auto uid = edited->channels[(std::size_t) ch].uid;
            std::vector<ara::ReadNote> unedited;
            AraDocumentArchive plain;
            {
                auto fresh = *edited;
                fresh.araDocuments.clear();
                AudioEngine e2 (false);
                e2.getTransport().sampleRate.store (48000.0);
                e2.setSong (fresh);
                waitAnalysed (e2, 180000.0);
                if (auto* h = e2.getAraHost())
                    unedited = h->readBackChannel (uid, false).notes;
                if (! e2.getSong().araDocuments.empty())
                    plain = e2.getSong().araDocuments[0];
                put ("unedited document: " + juce::String ((int) unedited.size()) + " notes" + noteLine (unedited) + ", archive "
                     + juce::String ((int) plain.archive.size()) + " bytes");
            }
            AudioEngine e1 (false);
            e1.getTransport().sampleRate.store (48000.0);
            e1.setSong (*edited);
            waitAnalysed (e1, 180000.0);
            auto* host = e1.getAraHost();
            if (host == nullptr || plain.archive.empty())
                errors.add ("probe: undo test could not start");
            else
            {
                const auto notesNow = [&] { pumpFor (800.0); return host->readBackChannel (uid, false).notes; };
                const auto editedNotes = notesNow();
                put ("edited document: " + juce::String ((int) editedNotes.size()) + " notes" + noteLine (editedNotes) + "; differs from unedited: "
                     + (ara::notesDiffer (editedNotes, unedited) ? "yes" : "no") + "; has edits: " + (host->hasEdits (uid) ? "yes" : "no"));
                // an undo step that holds the unedited document (as an edit made in the plugin's window would be), then undo / redo
                e1.editSong ([&plain] (Song& s) { s.araDocuments = { plain }; });
                const auto a = notesNow();
                e1.undo();
                const auto b = notesNow();
                e1.redo();
                const auto c = notesNow();
                const auto cs = host->contentStats();
                const auto same = [] (const std::vector<ara::ReadNote>& x, const std::vector<ara::ReadNote>& y) { return ! ara::notesDiffer (x, y); };
                put ("shared undo: step to the unedited document -> notes " + juce::String (same (a, unedited) ? "= unedited" : "differ")
                     + "; undo -> " + (same (b, editedNotes) ? "= edited" : "differ") + "; redo -> " + (same (c, unedited) ? "= unedited" : "differ")
                     + "; restores " + juce::String (cs.restores) + ", failures " + juce::String (cs.restoreFailures));
                if (cs.restoreFailures > 0)
                    errors.add ("probe: the plugin refused an archive given back into its document");
                e1.undo(); // (back to the edited document)
                notesNow();
                // "Stop editing" (the channel back to its sampler), then undone: the edits come back
                e1.setChannelAra (ch, {}, {});
                pumpFor (500.0);
                e1.undo();
                waitAnalysed (e1, 180000.0);
                host = e1.getAraHost();
                const auto back = host != nullptr ? host->readBackChannel (uid, false).notes : std::vector<ara::ReadNote> {};
                put ("stop editing, then undo: notes " + juce::String (same (back, editedNotes) ? "= edited (the edits came back)" : "differ"));
            }
        }
    }
    out.getChildFile ("araprobe.txt").replaceWithText (lines.joinIntoString ("\n") + "\n");
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}
#endif
} // namespace

juce::String araSelfTest (const juce::File& pluginFile, const juce::File& audio, const juce::File& out, const juce::File& project,
                          const std::function<void (const juce::String&)>& log)
{
    auto say = [&log] (const juce::String& line) {
        if (log)
            log (line);
    };
    if (! AraHost::available())
        return "ERROR this build has no ARA hosting";
    out.createDirectory();
    juce::StringArray errors;

    // 1. the plugin
    juce::PluginDescription plugin;
    {
        AudioEngine scanner (false);
        scanner.getPluginHost().addPluginFile (pluginFile);
        for (const auto& t : scanner.getPluginHost().getKnownPlugins().getTypes())
            if (juce::File (t.fileOrIdentifier).getFileName() == pluginFile.getFileName())
            {
                say ("scanned: " + t.name + " (" + t.pluginFormatName + ", " + t.manufacturerName + " " + t.version + ") ara=" + juce::String ((int) AraHost::isAra (t)));
                if (AraHost::isAra (t))
                    plugin = t;
            }
        // (the scanned list, for a test profile's plugins.xml: the app then finds the plugin by its id)
        if (auto xml = scanner.getPluginHost().getKnownPlugins().createXml())
            xml->writeTo (out.getChildFile ("plugins.xml"));
    }
    if (plugin.name.isEmpty())
        return "ERROR no ARA plugin in " + pluginFile.getFileName();

#if JUCE_WINDOWS || JUCE_LINUX
    // round 190xk: the edit-cost bench only (LYNX_ARATEST_BENCH=1, or 2 with the plugin's editor on screen)
    if (const auto bench = juce::SystemStats::getEnvironmentVariable ("LYNX_ARATEST_BENCH", {}).getIntValue(); bench > 0)
    {
        juce::AudioFormatManager benchFormats;
        benchFormats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (benchFormats.createReaderFor (audio));
        if (r == nullptr || r->sampleRate <= 0.0)
            return "ERROR can't read " + audio.getFullPathName();
        return araBench (plugin, audio, (double) r->lengthInSamples / r->sampleRate, out, bench, log);
    }
#endif

    // 2. the song: the whole file as one clip at bar 2 (so a plugin's lead-in is inside the render)
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    double seconds = 0.0;
    if (std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (audio)); r != nullptr)
        seconds = (double) r->lengthInSamples / r->sampleRate;
    if (seconds <= 0.0)
        return "ERROR can't read " + audio.getFullPathName();
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer();
    ChannelDef ch;
    ch.name = "Vocal";
    ch.instrument = InstrumentKind::audioClip;
    ch.samplePath = audio.getFullPathName().toStdString();
    ch.volume = audioClipUnityVolume;
    ch.uid = 4242;
    song.channels.push_back (ch);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.start = 4 * ppq; // bar 2 (2 s at 120 BPM)
    clip.length = (std::int64_t) std::ceil (seconds / ara::secondsPerTick (song));
    clip.uid = 99;
    song.playlist.push_back (clip);
    song.mode = PlayMode::song;

    exportopts::Options o;
    o.format = exportopts::Format::wav;
    o.wavBits = 32;
    o.sampleRate = 48000;
    o.tail = exportopts::TailMode::leave;
    o.pluginWarmUp = true;
    auto render = [&] (const Song& s, const juce::String& name) {
        const auto file = out.getChildFile (name + ".wav");
        const auto start = juce::Time::getMillisecondCounterHiRes();
        ExportJob job (s, o, file);
        juce::String error;
        if (! job.run ({}, error))
            errors.add (name + ": " + error);
        say (name + ".wav rendered in " + juce::String ((juce::Time::getMillisecondCounterHiRes() - start) / 1000.0, 2) + " s");
        return readWave (file);
    };

#if JUCE_WINDOWS || JUCE_LINUX
    // round 190yd (B12): the probe only (LYNX_ARATEST_PROBE=1)
    if (juce::SystemStats::getEnvironmentVariable ("LYNX_ARATEST_PROBE", {}).getIntValue() > 0)
        return araProbe (plugin, song, project, out, log);
#endif
    const auto plain = render (song, "plain");
    auto araSong = song;
    araSong.channels[0].ara = { plugin.createIdentifierString().toStdString(), plugin.name.toStdString() };
    const auto araOut = render (araSong, "ara");

    const auto compare = [&] (const Wave& a, const Wave& b, const juce::String& what, double minCorr) {
        if (a.l.empty() || b.l.empty())
        {
            errors.add (what + ": empty render");
            return;
        }
        const auto [lag, corr] = bestLag (a.l, b.l, 4800);
        const auto ra = rms (a.l), rb = rms (b.l);
        say (what + ": correlation " + juce::String (corr, 4) + " at lag " + juce::String (lag) + " samples, level " + db (ra) + " vs " + db (rb)
             + " (" + juce::String (juce::Decibels::gainToDecibels ((float) (rb / juce::jmax (1.0e-9, ra))), 2) + " dB)");
        if (corr < minCorr)
            errors.add (what + ": correlation " + juce::String (corr, 3) + " < " + juce::String (minCorr, 2));
        if (rb < 0.25 * ra)
            errors.add (what + ": much quieter (" + db (rb) + " vs " + db (ra) + ")");
    };
    compare (plain, araOut, "plain vs ARA (no edit)", 0.9);

    // 3. archive and restore (a save and an open)
    {
        AudioEngine live (false);
        live.getTransport().sampleRate.store (48000.0);
        live.setSong (araSong);
        if (auto* host = live.getAraHost(); host == nullptr || host->instanceCount() != 1)
            errors.add ("live engine: no ARA instance (" + (host != nullptr ? host->lastError() : juce::String ("no host")) + ")");
        // the plugin analyses first (as a user waits for Melodyne's blobs)
        const auto start = juce::Time::getMillisecondCounterHiRes();
        while (live.getAraHost() != nullptr && live.getAraHost()->analysing() && juce::Time::getMillisecondCounterHiRes() - start < 120000.0)
            juce::Thread::sleep (50);
        say ("analysis took " + juce::String ((juce::Time::getMillisecondCounterHiRes() - start) / 1000.0, 2) + " s");
        live.capturePluginStates();
        auto saved = live.getSong();
        say ("archive: " + juce::String ((int) saved.araDocuments.size()) + " document(s), "
             + juce::String (saved.araDocuments.empty() ? 0 : (int) saved.araDocuments[0].archive.size()) + " base64 bytes");
        if (saved.araDocuments.empty())
            errors.add ("no ARA document archived");
        // the session as a project (the round opens it in the app to edit the clip in the plugin's own window)
        juce::String saveError;
        if (! ProjectFile::save (saved, out.getChildFile ("ara-session.lynx"), saveError))
            errors.add ("can't save ara-session.lynx: " + saveError);
        else if (auto back = ProjectFile::load (out.getChildFile ("ara-session.lynx"), saveError);
                 ! back || back->channels.empty() || back->channels[0].ara != saved.channels[0].ara || back->araDocuments != saved.araDocuments)
            errors.add ("ara-session.lynx did not read back the ARA link and document");
        else
            say ("ara-session.lynx: the ARA link and the document read back");
        const auto restored = render (saved, "restored");
        compare (araOut, restored, "ARA vs restored", 0.98);
    }

    // 5. round 190oq (issue #243): the plugin on the channel's mixer insert in ARA mode plays the clip as the channel's own
    // link does; bypassed, the clip plays unedited; the slot's mode reads back from a saved project
    {
        auto ins = song;
        ins.channels[0].mixerTrack = 1;
        EffectSlot fx;
        fx.kind = EffectKind::plugin;
        fx.plugin.id = plugin.createIdentifierString().toStdString();
        fx.plugin.name = plugin.name.toStdString();
        fx.ara = true;
        ins.mixer[1].effects.push_back (fx);
        {
            AudioEngine live (false);
            live.getTransport().sampleRate.store (48000.0);
            live.setSong (ins);
            const auto n = live.getAraHost() != nullptr ? live.getAraHost()->instanceCount() : 0;
            say ("ARA insert: " + juce::String (n) + " instance(s) in the live engine");
            if (n != 1)
                errors.add ("ARA insert: " + juce::String (n) + " instances (1 expected)");
            juce::String saveError;
            if (! ProjectFile::save (ins, out.getChildFile ("ara-insert.lynx"), saveError))
                errors.add ("can't save ara-insert.lynx: " + saveError);
            else if (auto back = ProjectFile::load (out.getChildFile ("ara-insert.lynx"), saveError);
                     ! back || back->mixer.size() < 2 || back->mixer[1].effects.empty() || ! back->mixer[1].effects[0].ara)
                errors.add ("ara-insert.lynx did not read back the ARA insert");
            else
                say ("ara-insert.lynx: the ARA insert reads back");
        }
        const auto insOut = render (ins, "insert");
        compare (araOut, insOut, "ARA on the channel vs ARA insert", 0.98);
        auto bypassed = ins;
        bypassed.mixer[1].effects[0].enabled = false;
        const auto bypassedOut = render (bypassed, "insert-bypassed");
        compare (plain, bypassedOut, "plain vs bypassed ARA insert", 0.98);
    }

    // 6. round 190oq (issue #243): under tempo automation the regions, the musical context and the play head follow the
    // tempo map: the ARA render lines up with the plain one (before, the region sat at the project tempo's seconds)
    {
        auto tempoSong = song;
        Automation tempo;
        tempo.name = "Tempo";
        tempo.target = { AutomationTargetKind::tempo, 0, 0, 0 };
        tempo.points = { { 0, valueFromTempo (90.0), 0.0f }, { ppq * 4, valueFromTempo (150.0), 0.0f }, { ppq * 64, valueFromTempo (150.0), 0.0f } };
        tempoSong.automations.push_back (tempo);
        Clip at;
        at.kind = ClipKind::automation;
        at.automation = 0;
        at.track = 2;
        at.start = 0;
        at.length = ppq * 64;
        tempoSong.playlist.push_back (at);
        const auto map = ara::timeMap (tempoSong);
        say ("tempo map: " + juce::String ((int) map.ticks.size()) + " points; bar 2 at " + juce::String (map.secondsAt (4.0 * ppq), 3) + " s");
        const auto tPlain = render (tempoSong, "tempo-plain");
        auto tAra = tempoSong;
        tAra.channels[0].ara = { plugin.createIdentifierString().toStdString(), plugin.name.toStdString() };
        const auto tAraOut = render (tAra, "tempo-ara");
        compare (tPlain, tAraOut, "plain vs ARA under tempo automation", 0.9);
        if (! tPlain.l.empty() && ! tAraOut.l.empty())
        {
            const auto [lag, corr] = bestLag (tPlain.l, tAraOut.l, 4800);
            if (std::abs (lag) > 480)
                errors.add ("tempo map: the ARA render is " + juce::String (lag) + " samples off");
        }

        // (round 190oq) LYNX_ARATEST_SHOW=<seconds>: the plugin's editor of an ARA insert in this tempo-map song (and a 3/4
        // marker at bar 5) on screen for that long, for a screenshot of its bar ruler; no input is needed
        const auto show = juce::SystemStats::getEnvironmentVariable ("LYNX_ARATEST_SHOW", {}).getIntValue();
        if (show > 0)
        {
            auto shown = tempoSong;
            shown.channels[0].mixerTrack = 1;
            EffectSlot fx;
            fx.kind = EffectKind::plugin;
            fx.plugin.id = plugin.createIdentifierString().toStdString();
            fx.plugin.name = plugin.name.toStdString();
            fx.ara = true;
            shown.mixer[1].effects.push_back (fx);
            Marker three;
            three.tick = 16 * ppq;
            three.numerator = 3;
            three.denominator = 4;
            three.action = Marker::timeSignature;
            three.name = "3/4";
            shown.markers().push_back (three);
            juce::String saveError;
            ProjectFile::save (shown, out.getChildFile ("ara-insert-tempo.lynx"), saveError);
            AudioEngine live (false);
            live.getTransport().sampleRate.store (48000.0);
            live.setSong (shown);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            while (live.getAraHost() != nullptr && live.getAraHost()->analysing() && juce::Time::getMillisecondCounterHiRes() - start < 120000.0)
                juce::Thread::sleep (50);
            auto* host = live.getAraHost();
            auto* instance = host != nullptr ? host->pluginOf (shown.channels[0].uid) : nullptr;
            if (instance == nullptr)
                errors.add ("show: no ARA instance");
            else if (auto* editor = instance->createEditorIfNeeded())
            {
                juce::DocumentWindow window ("LYNX 190oq ARA insert - " + plugin.name, juce::Colours::black, juce::DocumentWindow::closeButton);
                window.setUsingNativeTitleBar (true);
                window.setContentNonOwned (editor, true);
                window.setTopLeftPosition (60, 60);
                window.setVisible (true);
                window.toFront (true);
                host->showChannelsInEditor (shown.channels[0].uid, { shown.channels[0].uid });
                say ("show: editor on screen (" + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()) + ") for "
                     + juce::String (show) + " s");
                const auto until = juce::Time::getMillisecondCounterHiRes() + 1000.0 * show;
                while (juce::Time::getMillisecondCounterHiRes() < until)
                {
#if JUCE_WINDOWS || JUCE_LINUX
                    for (int k = 0; k < 64 && juce::detail::dispatchNextMessageOnSystemQueue (true); ++k) {}
#endif
                    juce::Thread::sleep (15);
                }
                window.clearContentComponent();
                delete editor;
                say ("show: editor closed");
            }
        }
    }

    // 4. a project edited in the plugin's window
    if (project.existsAsFile())
    {
        juce::String error;
        if (auto loaded = ProjectFile::load (project, error))
        {
            const auto edited = render (*loaded, "project");
            say ("project.wav: " + juce::String ((int) edited.l.size()) + " samples, level " + db (rms (edited.l)));
        }
        else
            errors.add ("can't open " + project.getFileName() + ": " + error);
    }
    return errors.isEmpty() ? juce::String ("OK") : "ERROR " + errors.joinIntoString ("; ");
}

// Issue #556 (round 192e): an ARA plugin whose GUI runs on a thread of its own (a Windows plugin behind a bridge) and waits
// for LYNX's message thread there, while LYNX's ARA heartbeat waits for that thread: "Edit in ARA" froze LYNX for good.
// The plugin is tools/testplugin/lynx_test_ara_vst3.cpp; its editor is opened the way the bench above opens one, and every
// size change it asks for must have come through, with the heartbeat going on afterwards (and none in between, so that no
// other timing can bring the freeze back). A frozen message thread can't report: a second thread writes "FROZEN" and ends
// the process after 20 s without a sign of life.
juce::String araWaitTest (const juce::File& pluginFile, const juce::File& report)
{
#if JUCE_LINUX
    const auto mode = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_ARA_MODE", "opening");
    const auto late = mode == "late";
    const auto pluginLog = report.getSiblingFile (report.getFileNameWithoutExtension() + "-plugin.log");
    pluginLog.deleteFile();
    ::setenv ("LYNX_TEST_ARA_LOG", pluginLog.getFullPathName().toRawUTF8(), 1);
    report.replaceWithText ("mode=" + mode + "\nresult=(running)\n");

    struct Watch
    {
        explicit Watch (juce::File f) : file (std::move (f)), thread ([this] { run(); }) {}
        ~Watch()
        {
            {
                const std::lock_guard<std::mutex> hold (lock);
                ending = true;
            }
            wake.notify_all();
            thread.join();
        }
        void run()
        {
            std::unique_lock<std::mutex> hold (lock);
            while (! ending)
            {
                wake.wait_for (hold, std::chrono::milliseconds (200));
                if (! ending && nowMs() - alive.load() > 20000.0)
                {
                    file.replaceWithText ("mode=" + juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_ARA_MODE", "opening")
                                          + "\narawait=ERROR FROZEN: the message thread waits for the plugin, the plugin for the message thread\nresult=FAILED\n");
                    std::_Exit (3);
                }
            }
        }
        juce::File file;
        std::atomic<double> alive { nowMs() };
        std::mutex lock;
        std::condition_variable wake;
        bool ending = false;
        std::thread thread;
    };
    Watch watch (report);
    const auto pump = [&watch] (double ms) {
        for (const auto until = nowMs() + ms; nowMs() < until;)
        {
            pumpFor (20.0);
            watch.alive.store (nowMs());
        }
    };

    // a second of audio as one clip, its channel edited in the plugin
    const auto audio = report.getSiblingFile (report.getFileNameWithoutExtension() + "-tone.wav");
    {
        audio.deleteFile();
        juce::AudioBuffer<float> tone (2, 48000);
        for (int i = 0; i < tone.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                tone.setSample (c, i, 0.25f * std::sin ((float) i * 0.0288f));
        std::unique_ptr<juce::OutputStream> stream = audio.createOutputStream();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (stream != nullptr ? wav.createWriterFor (stream.get(), 48000.0, 2, 16, {}, 0) : nullptr);
        if (writer == nullptr)
            return "ERROR can't write " + audio.getFullPathName();
        stream.release();
        writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
    }
    juce::PluginDescription plugin;
    {
        AudioEngine scanner (false);
        scanner.getPluginHost().addPluginFile (pluginFile);
        for (const auto& t : scanner.getPluginHost().getKnownPlugins().getTypes())
            if (juce::File (t.fileOrIdentifier).getFileName() == pluginFile.getFileName() && AraHost::isAra (t))
                plugin = t;
    }
    if (plugin.name.isEmpty())
        return "ERROR no ARA plugin in " + pluginFile.getFileName();
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer();
    ChannelDef ch;
    ch.name = "Vocal";
    ch.instrument = InstrumentKind::audioClip;
    ch.samplePath = audio.getFullPathName().toStdString();
    ch.uid = 4242;
    ch.ara = { plugin.createIdentifierString().toStdString(), plugin.name.toStdString() };
    song.channels.push_back (ch);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.length = 2 * ppq;
    clip.uid = 99;
    song.playlist.push_back (clip);

    watch.alive.store (nowMs());
    AudioEngine live (false);
    live.getTransport().sampleRate.store (48000.0);
    live.setSong (song);
    auto* host = live.getAraHost();
    auto* instance = host != nullptr ? host->pluginOf (4242) : nullptr;
    if (instance == nullptr)
        return "ERROR no ARA instance: " + (host != nullptr ? host->lastError() : juce::String ("no host"));
    pump (500.0);
    const auto lines = [&pluginLog] { return juce::StringArray::fromLines (pluginLog.loadFileAsString()); };
    juce::StringArray errors;
    if (! lines().contains ("update"))
        errors.add ("no heartbeat before the editor opened");

    std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorIfNeeded());
    if (editor == nullptr)
        return "ERROR no editor";
    {
        juce::DocumentWindow window ("LYNX Test ARA", juce::Colours::black, juce::DocumentWindow::closeButton);
        window.setUsingNativeTitleBar (true);
        window.setContentNonOwned (editor.get(), true);
        window.setTopLeftPosition (60, 60);
        window.setVisible (true);
        host->showInEditor (4242, { 99 });
        if (! late)
            pump (5000.0);
        else
        {
            // around the plugin's size change (3 s after it opened) the message thread is busy for 250 ms at a time, so the
            // heartbeat and the plugin's request are both due when it looks again
            pump (2500.0);
            for (int k = 0; k < 5; ++k)
            {
                juce::Thread::sleep (250);
                pump (20.0);
            }
            pump (3000.0);
        }
        window.clearContentComponent();
        editor.reset();
    }
    pump (300.0);

    const auto all = lines();
    const auto wanted = late ? 1 : 6;
    int resizes = 0, lastResize = -1, before = 0, after = 0;
    const auto attached = all.indexOf ("attached");
    for (int i = 0; i < all.size(); ++i)
        if (all[i].startsWith ("resize "))
        {
            ++resizes;
            lastResize = i;
        }
    for (int i = attached + 1; i < all.size(); ++i)
        if (all[i] == "update")
            ++(i < lastResize ? before : after);
    if (attached < 0)
        errors.add ("the editor was not attached");
    if (resizes != wanted)
        errors.add (juce::String (resizes) + " of " + juce::String (wanted) + " size changes came through");
    if (! late && before > 0)
        errors.add (juce::String (before) + " heartbeat(s) while the editor was opening");
    if (after < 5)
        errors.add ("only " + juce::String (after) + " heartbeat(s) after the last size change");
    return (errors.isEmpty() ? juce::String ("OK ") : "ERROR " + errors.joinIntoString ("; ") + " ") + juce::String (resizes) + " size changes, "
           + juce::String (before) + " heartbeats before the last one, " + juce::String (after) + " after";
#else
    juce::ignoreUnused (pluginFile, report);
    return "ERROR Linux only";
#endif
}
} // namespace lynx
