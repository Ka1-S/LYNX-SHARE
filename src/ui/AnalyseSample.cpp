#include "ui/AnalyseSample.h"
#include "engine/SafeText.h"
#include "engine/SafeJson.h" // round 190wx: depth-checked JSON (G-1)

#include <atomic>
#include <cmath>

#include "core/ClipOps.h"
#include "core/FileReads.h"
#include "engine/ReadingThread.h"
#include "core/Instruments.h"
#include "core/LynxTune.h"
#include "core/VocalPitch.h"
#include "core/Offline.h"
#include "core/ProjectKey.h"
#include "core/SampleFiles.h"
#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "engine/SampleLibrary.h"
#include "ui/AudioEditor.h"
#include "ui/AudioToMidi.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Notices.h"
#include "ui/RecentDownloads.h"
#include "ui/StemExtract.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"
#if LYNX_DOWNLOADER
 #include "ui/Downloader.h" // round 190xa: a page link goes to the user's downloader (GitHub and site builds only)
#endif

namespace lynx::analysesample
{
namespace
{
constexpr const char* windowKey = "analyseSample";
constexpr const char* dragDescription = "lynx-arquivo"; // (BrowserComponent::dragDescription: every drop target takes it)

// --- links ------------------------------------------------------------------------------------------------------------------
// The Internet Archive's address (the check points it at a local server)
juce::String& archiveBaseOverride()
{
    static juce::String base;
    return base;
}
juce::File& linkFolderOverride()
{
    static juce::File f;
    return f;
}
// where a link's file is saved (round 190xa: the checks use their own folder)
juce::File linkTarget() { return linkFolderOverride() != juce::File() ? linkFolderOverride() : recentdownloads::linkFolder(); }

juce::String archiveBase()
{
    const auto& v = archiveBaseOverride();
    return v.isNotEmpty() ? v.trimCharactersAtEnd ("/") : juce::String ("https://archive.org");
}

// Downloads `url` to `dest` (at most `maxBytes`). "" or what went wrong.
juce::String download (const juce::String& url, const juce::File& dest, std::int64_t maxBytes, const std::function<bool()>& cancelled,
                       const std::function<void (double)>& progress)
{
    dest.deleteFile();
   #if JUCE_LINUX || JUCE_BSD
    // (LYNX is built without libcurl, JUCE_USE_CURL=0: the curl program fetches it, as the stem models and the updater)
    juce::ChildProcess child;
    if (! child.start ({ "curl", "-fsSL", "--proto", "=http,https", "--max-redirs", "8", "--connect-timeout", "10", "--speed-limit", "1",
                         "--speed-time", "30", "--max-filesize", juce::String (maxBytes), "-o", dest.getFullPathName(), url },
                       0))
        return tr ("the curl program is missing (install curl, then try again)");
    while (child.isRunning())
    {
        if (cancelled && cancelled())
        {
            child.kill();
            dest.deleteFile();
            return tr ("Cancelled");
        }
        if (progress)
            progress ((double) dest.getSize());
        juce::Thread::sleep (100);
    }
    if (child.getExitCode() != 0)
    {
        dest.deleteFile();
        const auto code = child.getExitCode();
        return code == 63 ? tr ("The file is larger than 1 GB.") : code == 22 ? tr ("The site answered with an error: check the link, then try again.") : tr ("no connection");
    }
    return {};
   #else
    juce::WebInputStream web (juce::URL (url), false);
    web.withConnectionTimeout (20000).withNumRedirectsToFollow (8);
    if (! web.connect (nullptr) || web.getStatusCode() < 200 || web.getStatusCode() >= 300)
        return web.getStatusCode() > 0 ? "HTTP " + juce::String (web.getStatusCode()) : tr ("no connection");
    juce::FileOutputStream out (dest);
    if (! out.openedOk())
        return tr ("can't write {0}", { dest.getFullPathName() });
    juce::HeapBlock<char> buffer (65536);
    std::int64_t got = 0;
    while (! web.isExhausted())
    {
        if (cancelled && cancelled())
        {
            out.flush();
            dest.deleteFile();
            return tr ("Cancelled");
        }
        const auto n = web.read (buffer, 65536);
        if (n < 0 || (n == 0 && web.isError()))
            return tr ("the connection was lost");
        if (n > 0 && ! out.write (buffer, (std::size_t) n))
            return tr ("can't write {0}", { dest.getFullPathName() });
        got += n;
        if (got > maxBytes)
        {
            out.flush();
            dest.deleteFile();
            return tr ("The file is larger than 1 GB.");
        }
        if (progress)
            progress ((double) got);
    }
    out.flush();
    return out.getStatus().wasOk() ? juce::String() : tr ("can't write {0}", { dest.getFullPathName() });
   #endif
}

std::vector<sampleanalysis::ArchiveFile> archiveFiles (const juce::var& metadata)
{
    std::vector<sampleanalysis::ArchiveFile> out;
    if (const auto* files = metadata.getProperty ("files", {}).getArray())
        for (const auto& f : *files)
        {
            sampleanalysis::ArchiveFile a;
            a.name = f.getProperty ("name", {}).toString().toStdString();
            a.format = f.getProperty ("format", {}).toString().toStdString();
            a.source = f.getProperty ("source", {}).toString().toStdString();
            a.size = f.getProperty ("size", {}).toString().getLargeIntValue();
            if (! a.name.empty())
                out.push_back (a);
        }
    return out;
}
} // namespace

juce::String fetchLink (const juce::String& url, const juce::File& folder, juce::File& saved, const std::function<bool()>& cancelled,
                        const std::function<void (double)>& progress,
                        const std::function<int (const std::vector<sampleanalysis::ArchiveFile>&)>& archiveChoice)
{
    saved = juce::File();
    if (offline::enabled())
        return tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded.");
    const auto text = url.trim().toStdString();
    auto kind = sampleanalysis::classifyLink (text);
    // (an Internet Archive link that names a file is a direct link; a test server stands in for archive.org)
    juce::String fileUrl = url.trim();
    if (kind == sampleanalysis::LinkKind::none)
        return tr ("That is not a web link (it should start with https://).");
    if (kind == sampleanalysis::LinkKind::unsupported)
        return tr ("LYNX only fetches direct links to audio files (.wav, .mp3, .flac, .ogg, .m4a) and Internet Archive items. Download it with your browser instead: LYNX lists it under Recent downloads.");
    if (! folder.createDirectory())
        return tr ("can't write {0}", { folder.getFullPathName() });
    if (kind == sampleanalysis::LinkKind::archiveItem)
    {
        const auto id = sampleanalysis::archiveIdentifier (text);
        const auto json = folder.getNonexistentChildFile ("." + juce::String (id) + "-metadata", ".json", false);
        const auto error = download (archiveBase() + "/metadata/" + juce::URL::addEscapeChars (juce::String (id), false), json, 16 << 20, cancelled, {});
        const auto metadata = error.isEmpty() ? lynx::safejson::parse (json.loadFileAsString()) : juce::var();
        json.deleteFile();
        if (error.isNotEmpty())
            return error;
        const auto files = sampleanalysis::archiveAudioFiles (archiveFiles (metadata));
        if (files.empty())
            return tr ("This Internet Archive item has no audio files LYNX can open.");
        const auto pick = archiveChoice ? juce::jlimit (0, (int) files.size() - 1, archiveChoice (files)) : 0;
        fileUrl = lynx::utf8text::toJuce (sampleanalysis::archiveDownloadUrl (id, files[(std::size_t) pick].name, archiveBase().toStdString()));
    }
    const auto name = lynx::utf8text::toJuce (sampleanalysis::fileNameForLink (fileUrl.toStdString()));
    const auto temp = folder.getNonexistentChildFile ("." + juce::File::createLegalFileName (name), ".part", false);
    if (const auto error = download (fileUrl, temp, sampleanalysis::maxDownloadBytes, cancelled, progress); error.isNotEmpty())
    {
        temp.deleteFile();
        return error;
    }
    // what came must be audio (a link to a page answers with HTML)
    unsigned char head[64] = {};
    std::size_t got = 0;
    {
        juce::FileInputStream in (temp);
        if (in.openedOk())
            got = (std::size_t) juce::jmax (0, in.read (head, (int) sizeof (head)));
    }
    const auto signature = sampleanalysis::audioSignature (head, got);
    if (signature.empty())
    {
        temp.deleteFile();
        return tr ("The link did not bring an audio file, so nothing was kept.");
    }
    // the name's extension follows what the file is (a link without one, or a wrong one)
    auto finalName = juce::File::createLegalFileName (name);
    const auto ext = juce::File (finalName).getFileExtension().substring (1).toLowerCase();
    const auto sig = juce::String (signature);
    const auto agrees = ext == sig || (sig == "aiff" && ext == "aif") || (sig == "ogg" && (ext == "oga" || ext == "opus")) || (sig == "m4a" && ext == "aac")
                        || (sig == "aac" && ext == "m4a") || (sig == "webm" && (ext == "weba" || ext == "mka" || ext == "mkv"));
    if (! agrees || (! isSampleExtension (ext.toStdString()) && sig != "webm"))
        finalName = juce::File (finalName).getFileNameWithoutExtension() + "." + sig;
    const auto dest = folder.getNonexistentChildFile (juce::File (finalName).getFileNameWithoutExtension(), juce::File (finalName).getFileExtension(), false);
    if (! temp.moveFileTo (dest))
    {
        temp.deleteFile();
        return tr ("can't write {0}", { dest.getFullPathName() });
    }
    saved = dest;
    return {};
}

namespace
{
juce::String keyText (const keyfollow::LoopKey& k)
{
    return juce::String (sampleanalysis::rootName (k)) + " " + (k.minor ? tr ("minor") : tr ("major"));
}

// round 190zk-C: a key's relation to the key shown, as the alternatives line names it
juce::String relationText (keydetect::Relation r)
{
    switch (r)
    {
        case keydetect::Relation::relative: return tr ("relative");
        case keydetect::Relation::fifthUp: return tr ("fifth up");
        case keydetect::Relation::fifthDown: return tr ("fifth down");
        case keydetect::Relation::parallel: return tr ("parallel");
    }
    return {};
}

juce::String bpmText (double bpm)
{
    return std::abs (bpm - std::round (bpm)) < 0.05 ? juce::String (bpm, 0) : juce::String (bpm, 1);
}

juce::String timeText (double seconds)
{
    const auto s = (int) std::lround (seconds);
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

juce::String dbText (double db, const char* unit)
{
    return db <= -119.0 ? juce::String ("-inf ") + unit : juce::String (db, 1) + " " + unit;
}

// --- the waveform: a drag source -------------------------------------------------------------------------------------
class Wave final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::vector<std::pair<float, float>> peaks; // min, max per column
    std::function<void()> onDragOut;
    double excerptFrom = 0.0, excerptTo = 0.0; // fractions: the stretch the detectors read (a long file)
    bool started = false;
    // round 190zk-C (ledger D-analyseSample:4.0:50b43f): the result drawn on the audio to check it — the beat grid at the
    // tempo shown (bars brighter) and, under the waveform, the key of each section of a longer recording
    double seconds = 0.0, bpm = 0.0, gridStart = 0.0;
    int beatsPerBar = 4;
    std::vector<keydetect::Section> sections;
    std::optional<keyfollow::LoopKey> mainKey;
    static constexpr int sectionBand = 14;

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        const auto r = getLocalBounds().toFloat();
        g.setColour (bg0);
        g.fillRoundedRectangle (r, 3.0f);
        if (excerptTo > excerptFrom)
        {
            g.setColour (accentMuted.withAlpha (theme::alpha::line));
            g.fillRect (r.withLeft (r.getX() + (float) excerptFrom * r.getWidth()).withRight (r.getX() + (float) excerptTo * r.getWidth()).reduced (0.0f, 1.0f));
        }
        const auto band = sections.empty() ? 0.0f : (float) sectionBand;
        const auto area = r.withTrimmedBottom (band);
        paintGrid (g, area);
        if (! peaks.empty())
        {
            g.setColour (textSecondary);
            const auto mid = area.getCentreY(), half = area.getHeight() * 0.45f;
            const auto w = r.getWidth() / (float) peaks.size();
            for (std::size_t i = 0; i < peaks.size(); ++i)
            {
                const auto x = r.getX() + (float) i * w;
                g.fillRect (x, mid - peaks[i].second * half, std::max (1.0f, w), std::max (1.0f, (peaks[i].second - peaks[i].first) * half));
            }
        }
        paintSections (g, r.withTop (r.getBottom() - band));
        g.setColour (textSecondary);
        g.setFont (theme::font (theme::type::caption));
        g.drawText (tr ("Drag to the Playlist or the Channel rack"), getLocalBounds().reduced (6, 3), juce::Justification::topRight);
    }

    void paintGrid (juce::Graphics& g, juce::Rectangle<float> r) const
    {
        if (! (bpm > 0.0) || ! (seconds > 0.0) || r.getWidth() <= 0.0f)
            return;
        const auto beat = 60.0 / bpm;
        const auto perBar = std::max (1, beatsPerBar);
        const auto pxPerBeat = (double) r.getWidth() * beat / seconds;
        if (pxPerBeat * perBar < 4.0) // (too dense to read: nothing)
            return;
        const auto everyBeat = pxPerBeat >= 5.0;
        // beat 0 at gridStart; the beats before it count back from there (bar lines on multiples of the bar)
        const auto first = (long) std::floor (-gridStart / beat);
        for (auto k = first;; ++k)
        {
            const auto t = gridStart + (double) k * beat;
            if (t > seconds)
                break;
            if (t < 0.0)
                continue;
            const auto bar = ((k % perBar) + perBar) % perBar == 0;
            if (! bar && ! everyBeat)
                continue;
            const auto x = r.getX() + (float) (t / seconds) * r.getWidth();
            g.setColour (bar ? theme::colour::accent.withAlpha (0.55f) : theme::colour::textSecondary.withAlpha (0.22f));
            g.fillRect (x, r.getY() + 1.0f, 1.0f, r.getHeight() - 2.0f);
        }
    }

    void paintSections (juce::Graphics& g, juce::Rectangle<float> r) const
    {
        if (sections.empty() || ! (seconds > 0.0) || r.getHeight() <= 0.0f)
            return;
        using namespace theme::colour;
        g.setFont (theme::font (theme::type::caption));
        for (std::size_t i = 0; i < sections.size(); ++i)
        {
            const auto& sec = sections[i];
            const auto x0 = r.getX() + (float) (sec.start / seconds) * r.getWidth();
            const auto x1 = r.getX() + (float) std::min (1.0, (sec.start + sec.seconds) / seconds) * r.getWidth();
            const auto cell = juce::Rectangle<float>::leftTopRightBottom (x0, r.getY(), x1, r.getBottom()).reduced (0.5f, 1.0f);
            const auto differs = sec.key && mainKey && ! (*sec.key == *mainKey);
            g.setColour ((i % 2 == 0 ? bg3 : bg2).withAlpha (0.9f));
            g.fillRect (cell);
            if (! sec.key)
                continue;
            const auto name = juce::String (keyfollow::keyName (*sec.key)).upToFirstOccurrenceOf (" ", false, false) + (sec.key->minor ? "m" : "");
            g.setColour (differs ? accent : sec.sure ? textPrimary : textSecondary);
            if (theme::font (theme::type::caption).getStringWidthFloat (name) + 4.0f <= cell.getWidth())
                g.drawText (name, cell, juce::Justification::centred, false);
        }
    }
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! started && e.getDistanceFromDragStart() > 4)
        {
            started = true;
            if (onDragOut)
                onDragOut();
        }
    }
};

class Panel;
juce::Component::SafePointer<Panel>& openPanel()
{
    static juce::Component::SafePointer<Panel> p;
    return p;
}

// --- the panel ------------------------------------------------------------------------------------------------------------
class Panel final : public juce::Component,
                    public juce::DragAndDropContainer,
                    public juce::FileDragAndDropTarget,
                    public juce::TextDragAndDropTarget,
                    private juce::Timer
{
public:
    Panel (AudioEngine& e, Source s) : engine (e)
    {
        setComponentID ("analyseSample.panel");
        auto label = [this] (juce::Label& l, float size, bool bold, juce::Colour c) {
            l.setFont (theme::font (size, bold));
            l.setColour (juce::Label::textColourId, c);
            l.setJustificationType (juce::Justification::centredLeft);
            l.setMinimumHorizontalScale (1.0f); // (texts are never squeezed, round 190ul)
            addAndMakeVisible (l);
        };
        using namespace theme::colour;
        label (title, theme::type::title, true, textPrimary);
        label (info, theme::type::small, false, textSecondary);
        label (sourceLine, theme::type::small, false, textSecondary);
        for (auto* l : { &tempoCaption, &keyCaption, &lengthCaption, &loudCaption })
            label (*l, theme::type::body, false, textSecondary);
        for (auto* l : { &tempoValue, &keyValue, &lengthValue, &loudValue })
            label (*l, theme::type::body, true, textPrimary);
        for (auto* l : { &tempoSure, &keySure, &hint, &alsoLine })
            label (*l, theme::type::small, false, textSecondary);
        label (status, theme::type::small, false, textSecondary);
        label (rights, theme::type::caption, false, textSecondary);
        rights.setJustificationType (juce::Justification::topLeft);
        tempoCaption.setText (tr ("Tempo"), juce::dontSendNotification);
        keyCaption.setText (tr ("Key"), juce::dontSendNotification);
        lengthCaption.setText (tr ("Length"), juce::dontSendNotification);
        loudCaption.setText (tr ("Loudness"), juce::dontSendNotification);
        rights.setText (tr ("Only fetch and use audio you have the rights to: you are responsible for it and for following the site's terms. Many free beats are free for non-profit use only."),
                        juce::dontSendNotification);

        addAndMakeVisible (wave);
        wave.onDragOut = [this] { dragOut(); };
        wave.setTooltip (tr ("Drag to the Playlist or the Channel rack"));

        auto button = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, const juce::String& id, std::function<void()> click) {
            b.setButtonText (text);
            b.setTooltip (tip);
            b.setComponentID ("analyseSample." + id);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
        };
        button (openButton, tr ("Open file..."), tr ("Analyze another audio file"), "open", [this] { chooseFile(); });
        button (halfButton, juce::String::fromUTF8 ("\xc3\xb7" "2"), tr ("Half the tempo (the detector heard the double)"), "half", [this] { setBpm (sampleanalysis::halfTempo (bpm)); });
        button (doubleButton, juce::String::fromUTF8 ("\xc3\x97" "2"), tr ("Double the tempo (the detector heard the half)"), "double", [this] { setBpm (sampleanalysis::doubleTempo (bpm)); });
        button (useButton, tr ("Use in project"), tr ("Set the project's tempo and key to the sample's (the ticked ones; one undo step each)"), "useInProject", [this] { useInProject(); });
        button (fitButton, tr ("Fit to the project tempo"), tr ("Warp the clip to the project's tempo at its own pitch (Auto-warp); a file goes to the Playlist first"), "fit", [this] { fitToProject(); });
        button (sendButton, tr ("Send to Playlist"), tr ("Add it as an audio clip at the song position"), "sendToPlaylist", [this] { sendToPlaylistNow(); });
        button (editButton, tr ("Edit in the audio editor..."), tr ("Open it in the Audio editor to trim, fade, loop or reverse it"), "audioEditor", [this] {
            if (current.file.existsAsFile())
                openAudioEditor (engine, current.file);
        });
        button (notesButton, tr ("Notes..."), tr ("Convert the melody to notes in a new pattern (Convert to MIDI)"), "notes", [this] { toNotes(); });
        button (stemsButton, tr ("Stems..."), tr ("Extract stems from this Playlist clip"), "stems", [this] {
            if (current.clip >= 0 && current.clip < (int) engine.getSong().playlist.size())
                extractStemsFromClip (engine, current.clip, {});
        });
        button (getButton, tr ("Get"), tr ("Download the link into Documents/LYNX/Downloaded and analyze it"), "get", [this] { fetch (linkBox.getText()); });
       #if LYNX_DOWNLOADER
        getButton.setTooltip (downloader::trd ("Download the link's audio into Documents/LYNX/Downloaded and analyze it (a page through the downloader)"));
       #endif
        for (auto* t : { &useTempo, &useKey })
        {
            t->setToggleState (true, juce::dontSendNotification);
            addAndMakeVisible (*t);
        }
        useTempo.setButtonText (tr ("Tempo"));
        useKey.setButtonText (tr ("Key"));
        linkCaption.setText (tr ("Get from a link"), juce::dontSendNotification);
        label (linkCaption, theme::type::body, false, textSecondary);
       #if LYNX_DOWNLOADER
        linkBox.setTextToShowWhenEmpty (downloader::trd ("Paste a link: an audio file, an Internet Archive item or a page"), textDisabled);
       #else
        linkBox.setTextToShowWhenEmpty (tr ("Paste a link to an audio file or an Internet Archive item"), textDisabled);
       #endif
        linkBox.setComponentID ("analyseSample.link");
        linkBox.onReturnKey = [this] { fetch (linkBox.getText()); };
        addAndMakeVisible (linkBox);

        setSize (560, 494); // (round 190zk-C: + the key's alternatives line, a taller waveform with its key band)
        show (std::move (s));
    }

    ~Panel() override
    {
        stopTimer();
        letGoOfReader (analyser);
        if (fetcher != nullptr)
            fetcher->stopThread (15000);
       #if LYNX_DOWNLOADER
        if (toolFetcher != nullptr)
            toolFetcher->stopThread (15000);
       #endif
    }

    // --- what it shows --------------------------------------------------------------------------------------------------
    void show (Source s)
    {
        current = std::move (s);
        report.reset();
        bpm = 0.0;
        wave.peaks.clear();
        wave.excerptFrom = wave.excerptTo = 0.0;
        ++generation;
        title.setText (current.file.getFileName().isNotEmpty() ? current.file.getFileName() : tr ("Analyze sample"), juce::dontSendNotification);
        sourceLine.setText (current.link.isNotEmpty() ? tr ("From: {0}", { current.link }) : juce::String(), juce::dontSendNotification);
        refresh();
        if (current.file.existsAsFile())
            analyse();
        resized();
    }

    bool ready() const { return report.has_value() && ! busy(); }
    bool busy() const { return analyser != nullptr && analyser->isThreadRunning(); }

    juce::String state() const
    {
        juce::String s;
        s << "ready=" << (ready() ? 1 : 0) << ";file=" << current.file.getFileName();
        if (report)
        {
            const auto& r = report->loop;
            s << ";bpm=" << juce::String (bpm, 2) << ";conf=" << juce::String (r.tempoConfidence, 2) << ";tempoSource=" << (int) r.tempoSource;
            if (r.key)
                s << ";key=" << keyfollow::keyName (*r.key) << ";camelot=" << sampleanalysis::camelot (*r.key)
                  << ";relative=" << keyfollow::keyName (sampleanalysis::relativeKey (*r.key)) << ";keyConf=" << juce::String (r.keyConfidence, 2);
            s << ";bars=" << juce::String (sampleanalysis::barsAt (report->seconds, engine.getSong().bpm, engine.getSong().beatsPerBar), 3)
              << ";lufs=" << juce::String (report->loudness.integratedLufs, 2) << ";truePeak=" << juce::String (report->loudness.truePeakDb, 2)
              << ";seconds=" << juce::String (report->seconds, 3) << ";excerpt=" << (report->excerpt ? 1 : 0);
            // (round 190zk-C) the key's neighbours, the grid's beat 0, the key sections
            juce::StringArray alts, secs;
            for (const auto& a : report->keyAlternatives)
                alts.add (juce::String (keyfollow::keyName (a.key)) + "/" + keydetect::relationName (a.relation));
            for (const auto& x : report->keySections)
                secs.add (x.key ? juce::String (keyfollow::keyName (*x.key)) : juce::String ("-"));
            s << ";alternatives=" << alts.joinIntoString (",") << ";gridStart=" << juce::String (report->gridStart, 3) << ";sections=" << secs.joinIntoString (",");
        }
        s << ";fetching=" << (fetching() ? 1 : 0) << ";getText=" << getButton.getButtonText() << ";tuneOffer=" << tuneOffer;
        s << ";status=" << status.getText();
        return s;
    }

    bool press (const juce::String& id)
    {
        if (id == "tuneKey") // (the offer's "Set key", round 190xa)
            return applyTuneKey();
        for (auto* b : { &halfButton, &doubleButton, &useButton, &fitButton, &sendButton, &editButton, &notesButton, &stemsButton, &getButton, &openButton })
            if (b->getComponentID() == "analyseSample." + id)
            {
                if (! b->isEnabled() || ! b->onClick)
                    return false;
                b->onClick(); // (at once: triggerClick posts the click)
                return true;
            }
        return false;
    }

    void focusLink (const juce::String& url)
    {
        linkBox.setText (url, false);
        linkBox.grabKeyboardFocus();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::border);
        for (const auto y : separators)
            g.fillRect (12, y, getWidth() - 24, 1);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        separators.clear();
        {
            auto row = r.removeFromTop (26);
            openButton.setBounds (row.removeFromRight (110));
            title.setBounds (row);
        }
        info.setBounds (r.removeFromTop (18));
        if (current.link.isNotEmpty())
            sourceLine.setBounds (r.removeFromTop (18));
        else
            sourceLine.setBounds ({});
        r.removeFromTop (4);
        wave.setBounds (r.removeFromTop (60));
        r.removeFromTop (8);
        auto valueRow = [&r] (juce::Label& caption, juce::Label& value, int valueWidth) {
            auto row = r.removeFromTop (24);
            caption.setBounds (row.removeFromLeft (84));
            value.setBounds (row.removeFromLeft (valueWidth));
            return row;
        };
        {
            auto row = valueRow (tempoCaption, tempoValue, 104);
            halfButton.setBounds (row.removeFromLeft (34).reduced (0, 1));
            row.removeFromLeft (4);
            doubleButton.setBounds (row.removeFromLeft (34).reduced (0, 1));
            row.removeFromLeft (10);
            tempoSure.setBounds (row);
        }
        {
            auto row = valueRow (keyCaption, keyValue, 240);
            keySure.setBounds (row.withTrimmedLeft (6));
        }
        alsoLine.setBounds (r.removeFromTop (20).withTrimmedLeft (84)); // (round 190zk-C)
        hint.setBounds (r.removeFromTop (20).withTrimmedLeft (84));
        valueRow (lengthCaption, lengthValue, r.getWidth() - 84);
        valueRow (loudCaption, loudValue, r.getWidth() - 84);
        r.removeFromTop (6);
        separators.push_back (r.getY());
        r.removeFromTop (6);
        {
            auto row = r.removeFromTop (28);
            useTempo.setBounds (row.removeFromLeft (84));
            useKey.setBounds (row.removeFromLeft (70));
            useButton.setBounds (row.removeFromLeft (130).reduced (0, 2));
            row.removeFromLeft (8);
            fitButton.setBounds (row.removeFromLeft (190).reduced (0, 2));
        }
        r.removeFromTop (4);
        {
            // (the visible buttons share the row by their texts' widths: Stems shows only for a Playlist clip)
            auto row = r.removeFromTop (28);
            std::vector<juce::TextButton*> shown;
            int wanted = 0;
            for (auto* b : { &sendButton, &editButton, &notesButton, &stemsButton })
                if (b->isVisible())
                {
                    shown.push_back (b);
                    wanted += theme::font (theme::type::body).getStringWidth (b->getButtonText()) + 24;
                }
            const auto room = row.getWidth() - 6 * ((int) shown.size() - 1);
            for (auto* b : shown)
            {
                const auto need = theme::font (theme::type::body).getStringWidth (b->getButtonText()) + 24;
                const auto w = b == shown.back() ? row.getWidth() : juce::jmax (60, need * room / juce::jmax (1, wanted));
                b->setBounds (row.removeFromLeft (w).reduced (0, 2));
                row.removeFromLeft (6);
            }
        }
        r.removeFromTop (6);
        separators.push_back (r.getY());
        r.removeFromTop (6);
        {
            auto row = r.removeFromTop (28);
            linkCaption.setBounds (row.removeFromLeft (120));
            getButton.setBounds (row.removeFromRight (70).reduced (0, 2));
            row.removeFromRight (6);
            linkBox.setBounds (row.reduced (0, 2));
        }
        status.setBounds (r.removeFromTop (20));
        rights.setBounds (r.removeFromTop (34));
        repaint();
    }

    // --- drops: a file or a link ---------------------------------------------------------------------------------------
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && SampleLibrary::isSampleFile (juce::File (files[0])); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        if (files.size() == 1)
            show ({ juce::File (files[0]), -1, {} });
    }
    bool isInterestedInTextDrag (const juce::String& text) override { return text.trim().startsWithIgnoreCase ("http"); }
    void textDropped (const juce::String& text, int, int) override
    {
        linkBox.setText (text.trim(), false);
        fetch (text.trim());
    }

private:
    // --- the worker ------------------------------------------------------------------------------------------------------
    class Analyser final : public juce::Thread
    {
    public:
        Analyser (Panel& p, AudioEngine& e, juce::File f, int g) : juce::Thread ("LYNX analyse sample"), panel (&p), engine (e), file (std::move (f)), gen (g) {}
        void run() override
        {
            const filereads::Scope reads; // (round 193c)
            loopanalysis::Stamp stamp { file.getFullPathName().toStdString(), file.getSize(), file.getLastModificationTime().toMilliseconds() };
            auto cached = sampleanalysis::ReportCache::shared().find (stamp);
            if (cached)
                post (*cached, {}); // (the values at once; the waveform follows)
            const auto sample = engine.getSampleLibrary().load (file.getFullPathName());
            if (threadShouldExit())
                return;
            if (sample == nullptr || sample->frames() == 0)
            {
                post ({}, {});
                return;
            }
            sampleanalysis::Report r;
            if (cached)
                r = *cached;
            else
            {
                r = sampleanalysis::analyse (*sample, file.getFileName().toStdString(), [this] { return threadShouldExit(); });
                if (r.valid)
                    sampleanalysis::ReportCache::shared().put (stamp, r);
            }
            if (threadShouldExit())
                return;
            // the waveform's columns
            std::vector<std::pair<float, float>> peaks (400, { 0.0f, 0.0f });
            const auto frames = sample->frames();
            const auto* l = sample->leftData();
            const auto* rr = sample->rightData();
            for (std::size_t c = 0; c < peaks.size(); ++c)
            {
                const auto from = frames * c / peaks.size(), to = std::max (from + 1, frames * (c + 1) / peaks.size());
                float lo = 0.0f, hi = 0.0f;
                const auto step = std::max<std::size_t> (1, (to - from) / 512); // (enough points per column to look right)
                for (auto i = from; i < to && i < frames; i += step)
                {
                    const auto v = 0.5f * (l[i] + rr[i]);
                    lo = std::min (lo, v);
                    hi = std::max (hi, v);
                }
                peaks[c] = { lo, hi };
            }
            post (r, std::move (peaks));
        }
        void post (std::optional<sampleanalysis::Report> r, std::vector<std::pair<float, float>> peaks)
        {
            juce::MessageManager::callAsync ([safe = panel, r, peaks = std::move (peaks), g = gen] {
                if (safe != nullptr)
                    safe->analysed (g, r, peaks);
            });
        }
        juce::Component::SafePointer<Panel> panel;
        AudioEngine& engine;
        juce::File file;
        int gen;
    };

    class Fetcher final : public juce::Thread
    {
    public:
        Fetcher (Panel& p, juce::String u) : juce::Thread ("LYNX fetch link"), panel (&p), url (std::move (u)) {}
        void run() override
        {
            juce::File saved;
            const auto error = fetchLink (url, linkTarget(), saved, [this] { return threadShouldExit(); },
                                          [this] (double bytes) { got = bytes; });
            juce::MessageManager::callAsync ([safe = panel, error, saved, u = url] {
                if (safe != nullptr)
                    safe->fetched (u, error, saved);
            });
        }
        juce::Component::SafePointer<Panel> panel;
        juce::String url;
        std::atomic<double> got { 0.0 };
    };

#if LYNX_DOWNLOADER
    // Round 190xa: a page link through the user's downloader (ui/Downloader.h)
    class ToolFetcher final : public juce::Thread
    {
    public:
        ToolFetcher (Panel& p, juce::String u) : juce::Thread ("LYNX downloader"), panel (&p), url (std::move (u)) {}
        void run() override
        {
            const auto r = downloader::download (downloader::currentTool(), url, linkTarget(), [this] { return threadShouldExit(); },
                                                 [this] (double f, double bytes) {
                                                     fraction = f;
                                                     got = bytes;
                                                 });
            juce::MessageManager::callAsync ([safe = panel, r, u = url] {
                if (safe != nullptr)
                    safe->fetched (u, r.error, r.saved, (int) r.kind, true);
            });
        }
        juce::Component::SafePointer<Panel> panel;
        juce::String url;
        std::atomic<double> fraction { -1.0 }, got { 0.0 };
    };

    void fetchWithDownloader (const juce::String& url)
    {
        if (! downloader::validLink (url.toStdString()))
        {
            status.setText (tr ("That is not a web link (it should start with https://)."), juce::dontSendNotification);
            return;
        }
        if (offline::enabled())
        {
            status.setText (tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so nothing is downloaded."), juce::dontSendNotification);
            return;
        }
        downloader::ensureReady ([safe = juce::Component::SafePointer<Panel> (this), url] (bool ready) {
            if (safe == nullptr)
                return;
            if (! ready)
            {
                safe->status.setText (downloader::trd ("This link needs the downloader (Settings › Downloader)."), juce::dontSendNotification);
                return;
            }
            safe->startToolFetch (url);
        });
    }

    void startToolFetch (const juce::String& url)
    {
        if (fetching())
            return;
        toolFetcher = std::make_unique<ToolFetcher> (*this, url);
        toolFetcher->startThread (juce::Thread::Priority::low);
        status.setText (downloader::trd ("Downloading with the downloader..."), juce::dontSendNotification);
        getButton.setButtonText (tr ("Cancel"));
        startTimer (250);
    }

    // The site changed under the downloader: LYNX's copy (or a new one, when the one in use was found on the computer) is
    // updated, then the same link again. A custom path is the user's to update.
    void offerUpdateAndRetry (const juce::String& url, const juce::String& error)
    {
        if (downloader::currentTool().source == downloader::Source::custom)
            return;
        auto* w = new juce::AlertWindow (downloader::trd ("Update the downloader and retry?"), error, juce::MessageBoxIconType::QuestionIcon);
        w->addButton (downloader::trd ("Update the downloader and retry"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->setComponentID ("analyseSample.updateAndRetry");
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Panel> (this), url] (int choice) {
                                if (choice != 1 || safe == nullptr)
                                    return;
                                downloader::installWithProgress ([safe, url] (bool ok) {
                                    if (ok && safe != nullptr)
                                        safe->startToolFetch (url);
                                });
                            }),
                            true);
    }
#endif

    void analyse()
    {
        letGoOfReader (analyser);
        analyser = std::make_unique<Analyser> (*this, engine, current.file, generation);
        analyser->startThread (juce::Thread::Priority::low);
        status.setText (tr ("Analysing..."), juce::dontSendNotification);
        refresh();
    }

    void analysed (int g, std::optional<sampleanalysis::Report> r, const std::vector<std::pair<float, float>>& peaks)
    {
        if (g != generation)
            return;
        if (! r || ! r->valid)
        {
            report.reset();
            if (! peaks.empty() || ! r)
                status.setText (tr ("The file could not be read. Check that it still exists, then try again."), juce::dontSendNotification);
            refresh();
            return;
        }
        const auto first = ! report.has_value();
        report = r;
        if (first)
            bpm = r->loop.bpm;
        if (! peaks.empty())
        {
            wave.peaks = peaks;
            if (r->excerpt && r->seconds > 0.0)
            {
                wave.excerptFrom = r->excerptStart / r->seconds;
                wave.excerptTo = (r->excerptStart + r->excerptSeconds) / r->seconds;
            }
            status.setText ({}, juce::dontSendNotification);
        }
        refresh();
        wave.repaint();
    }

    // Round 190xa: a download is running (the Get button is its Cancel then)
    bool fetching() const
    {
       #if LYNX_DOWNLOADER
        if (toolFetcher != nullptr && toolFetcher->isThreadRunning())
            return true;
       #endif
        return fetcher != nullptr && fetcher->isThreadRunning();
    }

    void fetch (const juce::String& url)
    {
        if (fetching()) // round 190xa: Get turned into Cancel while a download runs
        {
            if (fetcher != nullptr)
                fetcher->signalThreadShouldExit();
           #if LYNX_DOWNLOADER
            if (toolFetcher != nullptr)
                toolFetcher->signalThreadShouldExit();
           #endif
            status.setText (tr ("Cancelled"), juce::dontSendNotification);
            return;
        }
        if (url.trim().isEmpty())
            return;
       #if LYNX_DOWNLOADER
        // round 190xa: a page (not a direct audio file or an Internet Archive item) goes to the user's downloader
        if (sampleanalysis::classifyLink (url.trim().toStdString()) == sampleanalysis::LinkKind::unsupported)
        {
            fetchWithDownloader (url.trim());
            return;
        }
       #endif
        fetcher = std::make_unique<Fetcher> (*this, url.trim());
        fetcher->startThread (juce::Thread::Priority::low);
        status.setText (tr ("Downloading..."), juce::dontSendNotification);
        getButton.setButtonText (tr ("Cancel"));
        startTimer (250);
    }

    void timerCallback() override
    {
        if (fetcher != nullptr && fetcher->isThreadRunning())
        {
            const auto mb = fetcher->got.load() / (1024.0 * 1024.0);
            status.setText (tr ("Downloading... {0} MB", { juce::String (mb, 1) }), juce::dontSendNotification);
        }
       #if LYNX_DOWNLOADER
        else if (toolFetcher != nullptr && toolFetcher->isThreadRunning())
        {
            const auto fraction = toolFetcher->fraction.load();
            const auto mb = toolFetcher->got.load() / (1024.0 * 1024.0);
            status.setText (fraction >= 0.0 ? downloader::trd ("Downloading with the downloader... {0} %", { juce::String (juce::roundToInt (fraction * 100.0)) })
                                            : downloader::trd ("Downloading with the downloader... {0} MB", { juce::String (mb, 1) }),
                            juce::dontSendNotification);
        }
       #endif
        else
            stopTimer();
    }

    void fetched (const juce::String& url, const juce::String& error, const juce::File& saved, int errorKind = 0, bool viaDownloader = false)
    {
        stopTimer();
        getButton.setButtonText (tr ("Get"));
        getButton.setEnabled (true);
       #if LYNX_DOWNLOADER
        // round 190xa: a page whose address ends like an audio file (a media site's file page: ".../File:Song.ogg") brought
        // a web page, not the file: the downloader reads such pages
        if (! viaDownloader && error == tr ("The link did not bring an audio file, so nothing was kept.")
            && sampleanalysis::archiveIdentifier (url.toStdString()).empty())
        {
            fetchWithDownloader (url);
            return;
        }
       #else
        juce::ignoreUnused (viaDownloader);
       #endif
        if (error.isNotEmpty())
        {
            status.setText (error, juce::dontSendNotification);
           #if LYNX_DOWNLOADER
            if (errorKind == (int) downloader::ErrorKind::extractor)
                offerUpdateAndRetry (url, error);
            // round 190xc: the site needs a JavaScript runtime: the offer, then the same link again
            if (errorKind == (int) downloader::ErrorKind::jsRuntime)
                downloader::offerJsRuntime ([safe = juce::Component::SafePointer<Panel> (this), url] (bool installed) {
                    if (installed && safe != nullptr)
                        safe->startToolFetch (url);
                });
           #else
            juce::ignoreUnused (errorKind);
           #endif
            return;
        }
        if (auto service = recentdownloads::Service::get())
            service->noteOwnFile (saved);
        lastFetched = saved;
        show ({ saved, -1, url });
    }

    // --- actions -----------------------------------------------------------------------------------------------------------
    void setBpm (double value)
    {
        if (value > 0.0)
            bpm = value;
        refresh();
    }

    void useInProject()
    {
        if (! report)
            return;
        if (useTempo.getToggleState() && bpm > 0.0)
        {
            const auto value = sampleanalysis::projectTempoFor (bpm);
            if (std::abs (value - engine.getSong().bpm) > 1e-9)
                engine.editSong ([value] (Song& s) { clipops::followTempo (s, value); });
            engine.getLink().proposeTempo (value);
        }
        if (useKey.getToggleState() && report->loop.key)
        {
            const auto key = keyfollow::projectKeyFor (*report->loop.key);
            engine.editSong ([key] (Song& s) { projectkey::set (s, key); });
        }
        // round 190xa: and the file on the Playlist at the song position (a Playlist clip stays where it is); it plays at its
        // own speed: "Fit to the project tempo" stretches it, only when the user chooses
        auto clip = current.clip;
        if ((clip < 0 || clip >= (int) engine.getSong().playlist.size()) && sendToPlaylist && current.file.existsAsFile())
            if (clip = sendToPlaylist (current.file); clip >= 0)
                current.clip = clip;
        status.setText (clip >= 0 ? tr ("The project has the sample's tempo and key, and the sample is on the Playlist.")
                                  : tr ("The project now has the sample's tempo and key."),
                        juce::dontSendNotification);
        refresh();
        offerTuneKey (clip);
    }

    // Round 190xa: the pitch correctors on the clip's mixer track (its channel's insert): LYNX Tune (its Key and Scale are
    // set, one undo step), Auto-Tune (its "Key" and "Scale" parameters, when the plugin has them) and Newtone (named:
    // its key is the one of its own sample). The offer is a notice with a "Set key" button.
    struct TuneTarget
    {
        int insert = -1;
        std::vector<int> lynxTunes, autoTunes, newtones;
        bool any() const { return ! lynxTunes.empty() || ! autoTunes.empty() || ! newtones.empty(); }
    };
    TuneTarget tuneTargets (int clip) const
    {
        TuneTarget t;
        const auto& song = engine.getSong();
        if (clip < 0 || clip >= (int) song.playlist.size())
            return t;
        const auto channel = song.playlist[(std::size_t) clip].channel;
        if (channel < 0 || channel >= (int) song.channels.size())
            return t;
        t.insert = song.channels[(std::size_t) channel].mixerTrack;
        if (t.insert < 0 || t.insert >= (int) song.mixer.size())
            return {};
        const auto& effects = song.mixer[(std::size_t) t.insert].effects;
        for (int i = 0; i < (int) effects.size(); ++i)
        {
            const auto& fx = effects[(std::size_t) i];
            const auto name = juce::String (fx.plugin.name).toLowerCase().removeCharacters (" -");
            if (fx.kind == EffectKind::lynxTune)
                t.lynxTunes.push_back (i);
            else if (fx.kind == EffectKind::plugin && name.contains ("autotune"))
                t.autoTunes.push_back (i);
            else if (fx.kind == EffectKind::newtone)
                t.newtones.push_back (i);
        }
        return t;
    }

    void offerTuneKey (int clip)
    {
        tuneOffer = {};
        tuneClip = clip;
        if (! report || ! report->loop.key)
            return;
        const auto t = tuneTargets (clip);
        if (! t.any())
            return;
        const auto hint = sampleanalysis::tuneHint (*report->loop.key);
        juce::StringArray names;
        if (! t.lynxTunes.empty()) names.add ("LYNX Tune");
        if (! t.autoTunes.empty()) names.add ("Auto-Tune");
        if (! t.newtones.empty()) names.add ("Newtone");
        tuneOffer = names.joinIntoString ("+");
        ui::Notice n;
        n.text = tr ("{0} on the sample's mixer track can follow its key: Key {1}, Scale {2}", { names.joinIntoString (", "), juce::String (hint.key),
                                                                                                 report->loop.key->minor ? tr ("Minor") : tr ("Major") });
        if (! t.lynxTunes.empty() || ! t.autoTunes.empty())
        {
            n.actionText = tr ("Set key");
            n.action = [safe = juce::Component::SafePointer<Panel> (this)] {
                if (safe != nullptr)
                    safe->applyTuneKey();
            };
        }
        else
            n.detail = tr ("Newtone takes its key from its own sample: set its scale in Newtone.");
        n.holdMs = 15000;
        n.id = "analyseSample.tuneKey";
        ui::notify (n);
    }

    bool applyTuneKey()
    {
        if (! report || ! report->loop.key)
            return false;
        const auto t = tuneTargets (tuneClip);
        if (t.lynxTunes.empty() && t.autoTunes.empty())
            return false;
        const auto key = *report->loop.key;
        const auto hint = sampleanalysis::tuneHint (key);
        if (! t.lynxTunes.empty())
            engine.editSong ([insert = t.insert, slots = t.lynxTunes, key] (Song& s) {
                for (const auto i : slots)
                {
                    auto& fx = s.mixer[(std::size_t) insert].effects[(std::size_t) i];
                    fx.params[(std::size_t) lynxtune::key] = (float) (((key.root % 12) + 12) % 12) / 11.0f;
                    fx.params[(std::size_t) lynxtune::scale] = (float) (key.minor ? (int) vocal::Scale::minor : (int) vocal::Scale::major) / (float) (vocal::scaleCount - 1);
                    fx.params[(std::size_t) lynxtune::moreScales] = 0.0f;
                }
            });
        int autoTunesSet = 0;
        for (const auto i : t.autoTunes)
            if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (t.insert, i).get()); p != nullptr && ! p->hasCrashed())
            {
                // (Auto-Tune lists its key and scale as parameters named so; set by their texts, checked by reading them back)
                int set = 0;
                for (auto* param : p->getInstance().getParameters())
                {
                    const auto name = param->getName (64).trim();
                    const auto want = name.equalsIgnoreCase ("Key") ? juce::String (hint.key)
                                    : name.equalsIgnoreCase ("Scale") ? juce::String (key.minor ? "Minor" : "Major")
                                                                      : juce::String();
                    if (want.isEmpty())
                        continue;
                    param->setValueNotifyingHost (param->getValueForText (want));
                    set += param->getCurrentValueAsText().equalsIgnoreCase (want) ? 1 : 0;
                }
                autoTunesSet += set == 2 ? 1 : 0;
            }
        const auto values = tr ("Key {0}, Scale {1}", { juce::String (hint.key), key.minor ? tr ("Minor") : tr ("Major") });
        status.setText (autoTunesSet < (int) t.autoTunes.size() ? tr ("Set {0} in Auto-Tune by hand: it did not take them from LYNX.", { values })
                                                                : tr ("The pitch correction follows the sample: {0}.", { values }),
                        juce::dontSendNotification);
        tuneOffer << ";set";
        return true;
    }

    void fitToProject()
    {
        if (! report || ! current.file.existsAsFile())
            return;
        auto clip = current.clip;
        const auto& song = engine.getSong();
        if (clip < 0 || clip >= (int) song.playlist.size())
        {
            if (! sendToPlaylist)
                return;
            clip = sendToPlaylist (current.file);
            if (clip < 0)
                return;
            current.clip = clip;
        }
        const auto sample = engine.getSampleLibrary().load (current.file.getFullPathName());
        if (sample == nullptr)
            return;
        int placed = 0;
        const auto known = bpm;
        engine.editSong ([&placed, clip, sample, known] (Song& s) { placed = sampleanalysis::warpClipToProject (s, clip, *sample, known); });
        status.setText (placed > 0 ? tr ("The clip follows the project's tempo now ({0} warp markers).", { juce::String (placed) })
                                   : tr ("Nothing to lock to: the clip was left as it was."),
                        juce::dontSendNotification);
        refresh();
    }

    void sendToPlaylistNow()
    {
        if (sendToPlaylist && current.file.existsAsFile())
        {
            const auto clip = sendToPlaylist (current.file);
            if (clip >= 0)
            {
                current.clip = clip;
                status.setText (tr ("Added to the Playlist at the song position."), juce::dontSendNotification);
            }
            refresh();
        }
    }

    void toNotes()
    {
        if (! current.file.existsAsFile())
            return;
        const auto sample = engine.getSampleLibrary().load (current.file.getFullPathName());
        if (sample == nullptr || sample->frames() == 0)
            return;
        std::vector<float> mono (sample->frames());
        const auto* l = sample->leftData();
        const auto* r = sample->rightData();
        for (std::size_t i = 0; i < mono.size(); ++i)
            mono[i] = 0.5f * (l[i] + r[i]);
        convertAudioToMidi (engine, std::move (mono), sample->sampleRate, a2m::Mode::melody, current.file.getFileNameWithoutExtension(), [] (int) {});
    }

    void dragOut()
    {
        if (current.file.existsAsFile())
            startDragging (juce::String (dragDescription) + "|" + current.file.getFullPathName(), &wave, juce::ScaledImage(), true);
    }

    void chooseFile()
    {
        chooser = ui::makeFileChooser (tr ("Analyze sample"), current.file.existsAsFile() ? current.file.getParentDirectory() : recentdownloads::osDownloadsFolder(),
                                       engine.getSampleLibrary().wildcard());
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c) {
                               if (safe != nullptr && c.getResult().existsAsFile())
                                   safe->show ({ c.getResult(), -1, {} });
                           });
    }

    void refresh()
    {
        const auto& song = engine.getSong();
        const auto has = report.has_value();
        // round 190zk-C: the grid at the tempo shown (÷2 / ×2 move it), the key sections
        wave.seconds = has ? report->seconds : 0.0;
        wave.bpm = has ? bpm : 0.0;
        wave.gridStart = has ? report->gridStart : 0.0;
        wave.beatsPerBar = std::max (1, song.beatsPerBar);
        wave.sections = has ? report->keySections : std::vector<keydetect::Section> {};
        wave.mainKey = has ? report->loop.key : std::nullopt;
        wave.repaint();
        if (has)
        {
            info.setText (timeText (report->seconds) + "  " + juce::String (report->sampleRate / 1000.0, 1) + " kHz  "
                              + (report->stereo ? tr ("Stereo") : tr ("Mono"))
                              + (report->excerpt ? "  " + tr ("(tempo and key read from {0} to {1})", { timeText (report->excerptStart), timeText (report->excerptStart + report->excerptSeconds) })
                                                 : juce::String()),
                          juce::dontSendNotification);
            const auto& r = report->loop;
            if (bpm > 0.0)
            {
                tempoValue.setText (bpmText (bpm) + " BPM", juce::dontSendNotification);
                const juce::String from = r.tempoSource == loopanalysis::TempoSource::acid ? tr ("from the file's tempo data")
                                        : r.tempoSource == loopanalysis::TempoSource::name ? tr ("from the file name")
                                                                                            : tr ("detected");
                tempoSure.setText (tr ("{0} % sure, {1}", { juce::String (juce::roundToInt (r.tempoConfidence * 100.0)), from }), juce::dontSendNotification);
            }
            else
            {
                tempoValue.setText (tr ("No tempo"), juce::dontSendNotification);
                tempoSure.setText (tr ("No steady beat was found (a one-shot or a free performance)."), juce::dontSendNotification);
            }
            if (r.key)
            {
                const auto rel = sampleanalysis::relativeKey (*r.key);
                keyValue.setText (keyText (*r.key) + "  " + juce::String (sampleanalysis::camelot (*r.key)) + "  " + tr ("relative: {0}", { keyText (rel) }),
                                  juce::dontSendNotification);
                const auto percent = juce::String (juce::roundToInt (r.keyConfidence * 100.0f));
                keySure.setText (report->keyUnsure ? tr ("Unsure ({0} %): check it by ear", { percent }) // (round 190xh)
                                                   : tr ("{0} % sure, {1}", { percent, r.keySource == loopanalysis::KeySource::name ? tr ("from the file name") : tr ("detected") }),
                                 juce::dontSendNotification);
                // round 190zk-C (ledger D-keyDetect:4.0:b54724): the neighbours a listener would also consider, likeliest first
                juce::StringArray alts;
                for (const auto& a : report->keyAlternatives) // (the relative key is on the line above already)
                    if (a.relation != keydetect::Relation::relative && alts.size() < 2)
                        alts.add (keyText (a.key) + " (" + relationText (a.relation) + ")");
                alsoLine.setText (alts.isEmpty() ? juce::String() : tr ("Also possible: {0}", { alts.joinIntoString (", ") }), juce::dontSendNotification);
                const auto t = sampleanalysis::tuneHint (*r.key);
                hint.setText (tr ("Pitch correction (NewTone, Auto-Tune): Key {0}, Scale {1}", { juce::String (t.key), r.key->minor ? tr ("Minor") : tr ("Major") }),
                              juce::dontSendNotification);
            }
            else
            {
                keyValue.setText (tr ("No clear key"), juce::dontSendNotification);
                keySure.setText ({}, juce::dontSendNotification);
                alsoLine.setText ({}, juce::dontSendNotification);
                hint.setText (tr ("Drums, noise or a single chord: nothing to tune to."), juce::dontSendNotification);
            }
            const auto bars = sampleanalysis::barsAt (report->seconds, song.bpm, song.beatsPerBar);
            const auto barsAtOwn = sampleanalysis::barsAt (report->seconds, bpm, song.beatsPerBar);
            juce::String length = tr ("{0} bars at {1} BPM (the project)", { juce::String (bars, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd ("."), bpmText (song.bpm) });
            if (barsAtOwn > 0.0 && std::abs (bpm - song.bpm) > 0.05)
                length << "  " << tr ("{0} at its own tempo", { juce::String (barsAtOwn, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") });
            lengthValue.setText (length, juce::dontSendNotification);
            loudValue.setText (dbText (report->loudness.integratedLufs, "LUFS") + "  " + tr ("peak {0}", { dbText (report->loudness.truePeakDb, "dBTP") }),
                               juce::dontSendNotification);
        }
        else
        {
            info.setText (current.file.existsAsFile() ? tr ("Analysing...") : tr ("Drop an audio file or a link here, or open a file."), juce::dontSendNotification);
            for (auto* l : { &tempoValue, &keyValue, &lengthValue, &loudValue, &tempoSure, &keySure, &hint, &alsoLine })
                l->setText ({}, juce::dontSendNotification);
        }
        const auto file = current.file.existsAsFile();
        const auto clip = current.clip >= 0 && current.clip < (int) song.playlist.size();
        halfButton.setEnabled (has && bpm > 0.0);
        doubleButton.setEnabled (has && bpm > 0.0);
        useButton.setEnabled (has && (bpm > 0.0 || report->loop.key.has_value()));
        fitButton.setEnabled (has && bpm > 0.0 && (clip || sendToPlaylist != nullptr));
        fitButton.setButtonText (clip ? tr ("Fit the clip to the project tempo") : tr ("Fit to the project tempo"));
        sendButton.setEnabled (file && sendToPlaylist != nullptr);
        editButton.setEnabled (file);
        notesButton.setEnabled (has);
        if (stemsButton.isVisible() != clip)
        {
            stemsButton.setVisible (clip); // (the stem split works on a Playlist clip)
            resized();
        }
        repaint();
    }

    AudioEngine& engine;
    Source current;
    juce::File lastFetched;
    std::optional<sampleanalysis::Report> report;
    double bpm = 0.0; // what the panel shows and uses (÷2 / ×2 change it)
    int generation = 0;
    juce::Label alsoLine; // (round 190zk-C) the key's alternatives
    juce::Label title, info, sourceLine, tempoCaption, tempoValue, tempoSure, keyCaption, keyValue, keySure, hint, lengthCaption, lengthValue, loudCaption,
        loudValue, status, rights, linkCaption;
    Wave wave;
    juce::TextButton openButton, halfButton, doubleButton, useButton, fitButton, sendButton, editButton, notesButton, stemsButton, getButton;
    juce::ToggleButton useTempo, useKey;
    juce::TextEditor linkBox;
    std::vector<int> separators;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<Analyser> analyser; // (last: stopped first)
    std::unique_ptr<Fetcher> fetcher;
   #if LYNX_DOWNLOADER
    std::unique_ptr<ToolFetcher> toolFetcher;
   #endif
    juce::String tuneOffer; // round 190xa: which pitch correctors the last "Use in project" offered to set ("" none)
    int tuneClip = -1;

};
} // namespace

void open (AudioEngine& engine, Source source)
{
    if (auto* p = openPanel().getComponent(); p != nullptr && findToolWindow (windowKey) != nullptr)
    {
        p->show (std::move (source));
        if (auto* w = findToolWindow (windowKey))
            w->toFront (true);
        return;
    }
    auto panel = std::make_unique<Panel> (engine, std::move (source));
    openPanel() = panel.get();
    openToolWindow (std::move (panel), tr ("Analyze sample"), windowKey);
}

void openForLink (AudioEngine& engine, const juce::String& url)
{
    if (openPanel().getComponent() == nullptr || findToolWindow (windowKey) == nullptr)
        open (engine, {});
    if (auto* p = openPanel().getComponent())
        p->focusLink (url);
}

bool isOpen() { return openPanel().getComponent() != nullptr && findToolWindow (windowKey) != nullptr; }

void setArchiveBaseForCheck (const juce::String& base) { archiveBaseOverride() = base; }
void setLinkFolderForCheck (const juce::File& folder) { linkFolderOverride() = folder; }

void setLinkForCheck (juce::Component& panel, const juce::String& url)
{
    if (auto* p = dynamic_cast<Panel*> (&panel))
        p->focusLink (url);
}

std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, Source source) { return std::make_unique<Panel> (engine, std::move (source)); }

bool panelReady (juce::Component& panel)
{
    auto* p = dynamic_cast<Panel*> (&panel);
    return p != nullptr && p->ready();
}

juce::String panelState (juce::Component& panel)
{
    auto* p = dynamic_cast<Panel*> (&panel);
    return p != nullptr ? p->state() : juce::String();
}

bool pressForCheck (juce::Component& panel, const juce::String& id)
{
    auto* p = dynamic_cast<Panel*> (&panel);
    return p != nullptr && p->press (id);
}
} // namespace lynx::analysesample
