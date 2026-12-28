#include "ui/WindowHints.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "engine/SafeJson.h"
#include "engine/SafeText.h"
#include "ui/ExportDialog.h"
#include "engine/SafeWrite.h"

#include "core/ExportDone.h"
#include "platform/CrashGuard.h" // round 190zn (issue #517: the export in the crash / freeze report's steps)
#include "core/PatternBlocks.h"
#include "core/ExportNaming.h"
#include "core/ProjectKey.h"
#include "core/ProjectSafety.h"
#include "core/MessageThreadOwned.h"
#include "core/PlaylistOps.h"
#include "core/PickerSelection.h"
#include "core/QuickRender.h"
#include "core/SongWrap.h"
#include "core/VideoExport.h"
#include "core/VideoPlayer.h" // (round 193c, Q57: a Video Player's film)
#include "core/StandIns.h"
#include "engine/SessionPack.h"
#include "engine/PluginHost.h"
#include "ui/ChannelSettings.h"
#include "ui/PatcherEditor.h"
#include "ui/PluginWindow.h"
#include "ui/SlotWatch.h"
#include "core/Mastering.h"
#include "core/FlSettings.h" // round 190zb_c: interpolationPoints
#include "core/EffectPresets.h"
#include "core/PluginPresets.h"
#include "engine/MidiFileIo.h"
#include "engine/ProjectFile.h"
#include "core/HardwareInsert.h"
#include "platform/Paths.h"
#include "ui/FileChoosers.h"
#include "ui/WorkflowExtras.h"
#include "core/SaveExtras.h"
#include "ui/WindowOwner.h"

#include "engine/AacEncoder.h"
#include "engine/Exporter.h"
#include "engine/Text.h"
#include "engine/VideoWriter.h"
#include "ui/DemoMode.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/SectionPicker.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/TextCache.h" // round 190td (#355)
#include "ui/VideoMedia.h" // (round 193c, Q57)
#include "ui/VideoTracks.h"
#include "ui/WriteBlockedDialog.h"

#include <array>
#include <set>
#include <thread>

#include "core/LayoutStyle.h" // round 190vt
#include "core/MixerOps.h"   // round 190vt (the Current track)

namespace lynx
{
namespace
{
// the job of one stem / playlist track: made and deleted on the message thread, a Cancel never waits for it (round 169g)
struct JobOnMessageThread : MessageThreadOwned<ExportJob>
{
    explicit JobOnMessageThread (juce::Thread& t)
        : MessageThreadOwned<ExportJob> ([] (std::function<void()> f) { juce::MessageManager::callAsync (std::move (f)); },
                                         [&t] { return t.threadShouldExit(); })
    {
    }
};

// The files of the videos beside these exported files (discussion #404: one per section; no two the same)
std::vector<juce::File> videoFilesFor (const Song& song, const std::vector<juce::File>& mixes)
{
    std::vector<juce::File> list;
    for (const auto& mix : mixes)
    {
        auto file = videotracks::videoFileFor (song, mix);
        for (int n = 2; std::find (list.begin(), list.end(), file) != list.end(); ++n)
            file = videotracks::videoFileFor (song, mix.getSiblingFile (videotracks::videoFileFor (song, mix).getFileNameWithoutExtension() + " " + juce::String (n) + mix.getFileExtension()));
        list.push_back (file);
    }
    return list;
}

juce::String lastVideoMessage; // (the checks: what the finished message said about videos that are not there)

// Round 193c (Q57): the films of a song (the Video Player's and the video tracks' clips), and what the export lacks of them
// because FFmpeg crashed reading their sound (asked when the export is done: the crash may come while it renders)
std::vector<juce::String> filmsOf (const Song& song)
{
    std::set<std::string> films;
    for (const auto& c : song.channels) // (the top-level channels' Video Players: their film is inside FL's state)
        if (c.instrument == InstrumentKind::videoplayer)
            if (const auto vs = video::read (c.pluginState); vs && ! vs->path.empty())
                films.insert (vs->path);
    for (const auto& track : song.videoTracks)
        for (const auto& clip : track.clips)
            if (! clip.path.empty())
                films.insert (clip.path);
    std::vector<juce::String> out;
    for (const auto& f : films)
        out.push_back (lynx::utf8text::toJuce (f));
    return out;
}

juce::String filmSoundLost (const std::vector<juce::String>& films)
{
    juce::StringArray lines;
    for (const auto& path : films)
        if (const auto failure = media::ffmpegFailure (path); failure && (failure->sound || failure->picture))
            lines.add (tr ("Without the sound of {0}: FFmpeg crashed while reading it (exit code {1}).", { juce::File (path).getFileName(), juce::String (failure->code) }));
    return lines.joinIntoString ("\n");
}

juce::String withNote (const juce::String& notice, const juce::String& more)
{
    return more.isEmpty() ? notice : notice.isEmpty() ? more : notice + "\n\n" + more;
}

// The exported mix (or each section's) under the project's video, next to the audio file, one after another (in the
// background: encoding takes a while)
struct VideoToWrite
{
    Song song;
    exportopts::Options options;
    videowriter::Mix mix;
    juce::File out;
};
// `without`: the sections that show no clip, for the finished message. `lost`: videos that should be there and can't be written
void writeVideosWithMix (std::vector<VideoToWrite> videos, juce::StringArray without = {}, const juce::StringArray& lost = {})
{
    if (videos.empty() && without.isEmpty() && lost.isEmpty())
        return;
    juce::StringArray notMade;
    for (const auto& name : lost)
        notMade.add (name + ": " + tr ("No video was made for this section. Export it again."));
    std::thread ([videos = std::move (videos), without = std::move (without), notMade] {
        auto errors = notMade;
        for (std::size_t i = 0; i < videos.size(); ++i)
        {
            const auto& v = videos[i];
            const auto place = videos.size() > 1 ? "  (" + juce::String ((int) i + 1) + " / " + juce::String ((int) videos.size()) + ")" : juce::String();
            juce::MessageManager::callAsync ([name = v.out.getFileName() + place] { ui::postHint ({ tr ("Writing the video..."), name }, 4000); });
            auto stopped = false;
            const auto error = videowriter::write (v.song, v.options, v.mix, v.out, &stopped);
            if (stopped)
                return; // (LYNX is going)
            if (error.isNotEmpty()) // (the other sections' videos are written all the same)
                errors.add (videos.size() > 1 || ! notMade.isEmpty() ? v.out.getFileName() + ": " + error : error);
        }
        juce::MessageManager::callAsync ([errors, without, out = videos.empty() ? juce::File() : videos.front().out, count = (int) videos.size()] {
            constexpr int most = 8;
            auto missing = without;
            missing.removeRange (most, missing.size());
            const auto noVideo = missing.isEmpty() ? juce::String()
                                                   : tr ("No video there: {0}", { missing.joinIntoString (", ") }) + (without.size() > most ? " " + tr ("...and {0} more", { juce::String (without.size() - most) }) : juce::String());
            lastVideoMessage = errors.joinIntoString ("; ") + (errors.isEmpty() || noVideo.isEmpty() ? "" : "; ") + noVideo;
            if (errors.isEmpty() && count == 0)
                ui::postHint ({ noVideo, {} }, 15000);
            else if (errors.isEmpty())
                ui::postHint ({ tr ("Video written") + ": "
                                    + (count > 1 ? tr ("{0} file(s) in {1}", { juce::String (count), out.getParentDirectory().getFullPathName() }) : out.getFullPathName()),
                                noVideo },
                              noVideo.isEmpty() ? 8000 : 15000);
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not write the video: see the reason below, then try again"),
                                                        errors.joinIntoString ("\n\n") + (noVideo.isEmpty() ? juce::String() : "\n\n" + noVideo));
        });
    }).detach();
}

// The videos of an export with a file per section. Each section is in exactly one of the three: nothing is left out in silence
struct SectionVideos
{
    std::vector<VideoToWrite> videos;
    juce::StringArray without; // no clip there: no video, and the finished message says so
    juce::StringArray lost;    // a clip is there, but the section's audio was not written or its length isn't known: an error
};
SectionVideos sectionVideos (const StemPlan& plan, const std::vector<char>& made, const std::map<std::size_t, StemRunStats::Mix>& mixes)
{
    SectionVideos result;
    std::vector<juce::File> files;
    for (const auto& item : plan.items)
        files.push_back (item.file);
    const auto outs = videoFilesFor (plan.items.empty() ? Song() : plan.items.front().song, files); // (as the question named them)
    for (std::size_t i = 0; i < plan.items.size(); ++i)
    {
        const auto& item = plan.items[i];
        if (! videoexport::showsVideo (item.song, item.options))
        {
            result.without.add (item.file.getFileNameWithoutExtension());
            continue;
        }
        const auto mix = mixes.find (i);
        if (i >= made.size() || made[i] == 0 || mix == mixes.end())
        {
            result.lost.add (outs[i].getFileName());
            continue;
        }
        const auto rate = std::max (1.0, item.options.sampleRate);
        const auto lead = (double) exportopts::leadFrames (item.options, rate) / rate;
        result.videos.push_back ({ item.song, item.options, { item.file, lead + (double) mix->second.frames / rate, lead + mix->second.latency / rate, true }, outs[i] });
    }
    return result;
}

// Round 193c (issue #579): one question about every file an export would replace. "Also save"'s files, the MIDI file and the
// video were written over without a word (the save dialog only asks about the file chosen in it).
namespace replacequestion
{
juce::String last; // (the checks: AlertWindow does not give its text back)

juce::String text (const std::vector<juce::File>& files, const std::vector<juce::File>& used)
{
    const auto marked = [&used] (const juce::File& f, const juce::String& name) {
        return std::find (used.begin(), used.end(), f) == used.end() ? name : name + " (" + tr ("used by this project") + ")";
    };
    if (files.size() == 1)
        return tr ("{0} already exists. Replace it?", { marked (files.front(), files.front().getFullPathName()) });
    const auto folder = files.front().getParentDirectory();
    auto s = tr ("These files in {0} already exist. Replace them?", { folder.getFullPathName() }) + "\n";
    constexpr std::size_t most = 12;
    for (std::size_t i = 0; i < files.size() && i < most; ++i)
        s << "\n" << marked (files[i], files[i].getParentDirectory() == folder ? files[i].getFileName() : files[i].getFullPathName());
    if (files.size() > most)
        s << "\n" << tr ("...and {0} more", { juce::String ((int) (files.size() - most)) });
    return s;
}

void open (const juce::String& title, const std::vector<juce::File>& files, const std::vector<juce::File>& used, std::function<void()> replace)
{
    last = text (files, used);
    auto* w = new juce::AlertWindow (title, last, juce::MessageBoxIconType::QuestionIcon);
    w->addButton (tr ("Replace"), 1);
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* cancel = w->getButton (1);
    w->getButton (0)->setExplicitFocusOrder (2); // (Enter presses the button that has the focus: Cancel, never Replace by itself)
    w->enterModalState (true, juce::ModalCallbackFunction::create ([replace = std::move (replace)] (int result) {
                            if (result == 1)
                                replace();
                        }),
                        true);
    cancel->grabKeyboardFocus();
}
} // namespace replacequestion

// Issue #280 (round 190qr, LYNX extras, off by default; core/ExportDone.h): the window that says an export finished,
// and the chime. The chime plays once the render has given the plugins back (the caller posts it after its own delete).
void showExportDoneWindow (const juce::String& title, const juce::String& text, const juce::File& folderOf)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::InfoIcon);
    w->addButton (tr ("Show in folder"), 2);
    w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey), juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([folderOf] (int result) {
                            if (result == 2)
                                folderOf.revealToUser();
                        }),
                        true);
}

void playExportDoneSoundLater()
{
    if (exportdone::sound())
        juce::MessageManager::callAsync ([] {
            if (exportdone::playSound)
                exportdone::playSound();
        });
}

namespace exportstatus
{
juce::String clock (double seconds)
{
    const auto s = juce::jmax (0, (int) std::lround (seconds));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

// "Song position 0:42 of 3:20, about 1:05 left" (no estimate in the first second or before 2 % is done)
juce::String text (double progress, double songSeconds, double elapsed)
{
    progress = juce::jlimit (0.0, 1.0, progress);
    if (songSeconds <= 0.0)
        return {};
    const auto where = tr ("Song position {0} of {1}", { clock (progress * songSeconds), clock (songSeconds) });
    if (progress < 0.02 || elapsed < 1.0)
        return where;
    return where + ", " + tr ("about {0} left", { clock (elapsed * (1.0 - progress) / progress) });
}

// Round 192a: the message under an export's bar while it waits for a plugin in a separate process, else `otherwise`
juce::String orWaiting (const juce::String& otherwise)
{
    const auto plugin = AudioEngine::renderWaitsFor();
    return plugin.isEmpty() ? otherwise : tr ("Waiting for {0} to get ready...", { plugin });
}
} // namespace exportstatus

// Round 190zp-a (FL's "Render minimized"): the main window minimized for a render, and back once it is done. Returns
// whether it was minimized (so only that render brings it back).
bool minimizeMainWindow (bool wanted)
{
    if (! wanted)
        return false;
    auto* main = mainWindowComponent();
    auto* window = main != nullptr ? dynamic_cast<juce::DocumentWindow*> (main->getTopLevelComponent()) : nullptr;
    if (window == nullptr || window->isMinimised())
        return false;
    window->setMinimised (true);
    return true;
}

void restoreMainWindow()
{
    if (auto* main = mainWindowComponent())
        if (auto* window = dynamic_cast<juce::DocumentWindow*> (main->getTopLevelComponent()); window != nullptr && window->isMinimised())
            window->setMinimised (false);
}

class ExportThread final : public juce::ThreadWithProgressWindow
{
public:
    // onDone (on the UI thread): if empty, shows the result in a message box
    ExportThread (std::unique_ptr<ExportJob> j, juce::File f, std::function<void (bool)> done = {},
                  const juce::String& title = tr ("Exporting audio..."))
        : juce::ThreadWithProgressWindow (title, true, true),
          job (std::move (j)),
          file (std::move (f)),
          onDone (std::move (done))
    {
    }

    void run() override
    {
        // round 190zn (issue #517: a freeze during an export left no trace in the report's steps)
        crashguard::note ("export started: " + juce::String (job->getMusicSeconds(), 1).toStdString() + " s of music, "
                          + std::to_string (job->livePlugins()) + " playing plugin(s) lent");
        // round 190zc (C-exportDialog a849c6, FL's render window shows where the song is): the position in the song, its
        // length and an estimate of the time left under the bar, four times a second
        const auto started = juce::Time::getMillisecondCounterHiRes();
        auto shown = 0.0;
        ok = job->run ([this, started, &shown] (double p) {
            setProgress (p);
            if (const auto now = juce::Time::getMillisecondCounterHiRes(); now - shown >= 250.0)
            {
                shown = now;
                setStatusMessage (exportstatus::orWaiting (exportstatus::text (p, job->getMusicSeconds(), (now - started) / 1000.0)));
            }
            return ! threadShouldExit();
        }, error);
        crashguard::note (ok ? "export finished" : "export ended without a file");
    }

    ExportJob* getJob() const noexcept { return job.get(); } // (alive as long as the thread: `then` may ask it)
    std::vector<juce::String> films; // (round 193c, Q57: the song's films, for what the export lacks of them)

    void threadComplete (bool userPressedCancel) override
    {
        if (restoreMain)
            restoreMainWindow();
        const auto lostSound = ok ? filmSoundLost (films) : juce::String(); // (round 193c, Q57)
        if (lostSound.isNotEmpty())
            juce::Logger::writeToLog ("LYNX export notice: " + lostSound.replace ("\n", " | ")); // (the checks read it in the log)
        const auto notice = withNote (job->getNotice(), lostSound);
        if (onDone)
        {
            if (! ok && ! userPressedCancel && ! writeblocked::explainExport (file, error)) // (round 191s)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not render: see the reason below, then try again"), error);

            onDone (ok);
        }
        else if (ok && exportdone::window()) // issue #280 (round 190qr, LYNX extra): a window says it is done
        {
            showExportDoneWindow (tr ("Export complete"),
                                  file.getFullPathName() + "\n\n" + tr ("Peak: {0} dBFS", { juce::String (juce::Decibels::gainToDecibels (job->getPeak()), 1) })
                                      + (job->getInfo().isEmpty() ? juce::String() : "\n" + job->getInfo())
                                      + (notice.isEmpty() ? juce::String() : "\n\n" + notice),
                                  file);
            if (reveal)
                file.revealToUser();
        }
        else if (ok && reveal)
            file.revealToUser(); // "Show the file(s) when complete"
        else if (ok && notice.isEmpty())
            // FL closes its render window and says nothing (round 170h, FL 2026 driven): no box to click away, the
            // result goes to the hint bar for a few seconds; a box stays for a notice that needs reading
            ui::postHint ({ tr ("Export complete") + ": " + file.getFullPathName()
                                + (job->getInfo().isEmpty() ? juce::String() : "  " + job->getInfo()),
                            tr ("Peak: {0} dBFS", { juce::String (juce::Decibels::gainToDecibels (job->getPeak()), 1) }) },
                          8000);
        else if (ok)
            juce::AlertWindow::showMessageBoxAsync (notice.isEmpty() ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
                                                    tr ("Export complete"),
                                                    file.getFullPathName() + "\n\n"
                                                        + tr ("Peak: {0} dBFS", { juce::String (juce::Decibels::gainToDecibels (job->getPeak()), 1) })
                                                        + (job->getInfo().isEmpty() ? juce::String() : "\n" + job->getInfo())
                                                        + (notice.isEmpty() ? juce::String() : "\n\n" + notice));
        else if (! userPressedCancel && ! writeblocked::explainExport (file, error)) // (round 191s: a refused folder says why)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not export: see the reason below, then try again"), error);

        if (ok && then)
            then();
        // the export engine is torn down on the UI thread (plugins require this)
        juce::MessageManager::callAsync ([this] { delete this; });
        if (ok && ! onDone)
            playExportDoneSoundLater(); // (issue #280: after the delete above, so the plugins play again)
    }

private:
    std::unique_ptr<ExportJob> job;
    juce::File file;
    std::function<void (bool)> onDone;
public:
    bool reveal = false;
    bool restoreMain = false; // (round 190zp-a: "Render minimized": the main window comes back when it is done)
    std::function<void()> then; // after a successful export (round 174d: the video with the mix)
    // round 190jb: the live engine's plugins render this export (FL); given back when the thread is deleted
    std::shared_ptr<LiveExportHold> liveHold;
    // round 190jx: runs (message thread) once the job and the hold are gone, the plugins given back and the live engine
    // playing again: an edit of the song that uses the render (Render to audio's new insert)
    std::function<void()> afterRelease;

    ~ExportThread() override
    {
        job.reset();
        liveHold.reset();
        if (afterRelease)
            afterRelease();
    }

private:
    juce::String error;
    bool ok = false;
};

// Stems: one file per insert that produces sound (FL's "split mixer tracks") or per channel that plays (each heard
// through its mixer path), plus the full mix when asked. Round 190gj: the inserts' stems (and the full mix) come from
// one render of the song, as FL makes them (engine/Exporter.h, StemPass); what one render cannot make exactly (channel
// stems, an insert whose own render hears something else) gets its own render, as before. Plugins are created and
// destroyed on the UI thread, so the background thread asks it to do that.
// round 190vt (QW-F10): the options with the Current track's source (the Mixer's selected track) for its stem
exportopts::Options withCurrentSource (exportopts::Options o, const AudioEngine& e)
{
    o.currentSource = e.getCurrentTrackSource();
    return o;
}

class StemsThread final : public juce::ThreadWithProgressWindow
{
public:
    StemsThread (const AudioEngine& e, exportopts::Options o, juce::File base, const std::vector<int>& onlyTracks = {},
                 TrackRenderDone done = {})
        : juce::ThreadWithProgressWindow (exportopts::exportsSections (e.getSong(), o) && o.stems == exportopts::Stems::none ? tr ("Exporting sections...")
                                                                                                                         : tr ("Exporting stems..."),
                                          true, true),
          afterRender (std::move (done)),
          options (o),
          baseFile (std::move (base)),
          plan (planStemExport (e.getSong(), withCurrentSource (o, e), baseFile, onlyTracks)),
          films (filmsOf (e.getSong())) // (round 193c, Q57)
    {
        made.assign (plan.items.size(), 0);
    }

    void run() override
    {
        juce::String current; // (this thread's: the file being made)
        runStemExport (
            plan, [] (std::function<void()> f) { juce::MessageManager::callAsync (std::move (f)); }, [this] { return threadShouldExit(); },
            [this, &current] (double p) {
                setProgress (p);
                setStatusMessage (exportstatus::orWaiting (current));
            },
            [this, &current] (const juce::String& name) {
                current = name;
                setStatusMessage (name);
            },
            [this] (std::size_t i, bool ok, float) {
                if (ok && i < made.size())
                {
                    ++written;
                    made[i] = 1;
                }
            },
            false, true, &stats);
        stopped = stats.stopped;
        for (std::size_t i = 0; i < made.size(); ++i) // (in the plan's order, as one render after another wrote them)
            if (made[i] != 0)
                files.push_back (plan.items[i].file);
    }

    void threadComplete (bool cancelled) override
    {
        if (restoreMain)
            restoreMainWindow();
        const auto sectioned = plan.sectioned;
        if (! cancelled && withVideo)
            writeVideos();
        // round 192a: a plugin did not get ready: what is missing is said, with the files that were written before
        if (! cancelled && stopped.isNotEmpty())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not export: see the reason below, then try again"),
                                                    stopped + (written > 0 ? "\n\n" + tr ("{0} file(s) in {1}", { juce::String (written), baseFile.getParentDirectory().getFullPathName() })
                                                                           : juce::String()));
            juce::MessageManager::callAsync ([this] { delete this; });
            return;
        }
        // round 193c (Q57): a film whose sound FFmpeg could not read is not in these files: said, beside the usual result
        if (const auto lost = filmSoundLost (films); ! cancelled && written > 0 && lost.isNotEmpty()
                                                    && (juce::Logger::writeToLog ("LYNX export notice: " + lost.replace ("\n", " | ")), true))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, sectioned ? tr ("Sections exported") : tr ("Stems exported"), lost);
        if (! cancelled && written > 0 && afterRender)
            afterRender (files, options);
        if (! cancelled && written > 0 && exportdone::window()) // issue #280 (round 190qr, LYNX extra)
        {
            showExportDoneWindow (sectioned ? tr ("Sections exported") : tr ("Stems exported"),
                                  tr ("{0} file(s) in {1}", { juce::String (written), baseFile.getParentDirectory().getFullPathName() }),
                                  files.empty() ? baseFile : files.front());
            if (options.showWhenDone)
                lynx::openWithSystem (baseFile.getParentDirectory());
        }
        else if (! cancelled && options.showWhenDone && written > 0)
            lynx::openWithSystem (baseFile.getParentDirectory());
        else if (! cancelled && written > 0)
            ui::postHint ({ (sectioned ? tr ("Sections exported") : tr ("Stems exported")) + ": "
                                + tr ("{0} file(s) in {1}", { juce::String (written), baseFile.getParentDirectory().getFullPathName() }),
                            {} },
                          8000);
        else if (! cancelled && written == 0 && writeblocked::explainExport (baseFile, {})) // (round 191s: no file could be written)
        {
        }
        else if (! cancelled)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, sectioned ? tr ("Sections exported") : tr ("Stems exported"),
                                                    tr ("{0} file(s) in {1}", { juce::String (written), baseFile.getParentDirectory().getFullPathName() }));

        juce::MessageManager::callAsync ([this] { delete this; });
        if (! cancelled && written > 0)
            playExportDoneSoundLater(); // (issue #280)
    }

public:
    // round 190jb: the live engine's plugins render these files (FL); given back when the thread is deleted
    std::shared_ptr<LiveExportHold> liveHold;
    bool restoreMain = false; // (round 190zp-a: "Render minimized")
    bool withVideo = false;   // (discussion #404: the project's video beside each section, where it has a picture)

private:
    void writeVideos()
    {
        auto all = sectionVideos (plan, made, stats.mixes);
        writeVideosWithMix (std::move (all.videos), std::move (all.without), all.lost);
    }

    TrackRenderDone afterRender;
    exportopts::Options options;
    juce::File baseFile;
    StemPlan plan;
    std::vector<juce::String> films; // (round 193c, Q57: the song's films, for what the files lack of them)
    std::vector<char> made;        // [item] written
    std::vector<juce::File> files; // written
    StemRunStats stats;
    int written = 0;
    juce::String stopped; // (round 192a: StemRunStats::stopped)
};

juce::File exportSettingsFile()
{
    return lynx::platform::settingsFile ("export-settings.txt");
}

// round 190ap: the named export presets, and what the last export was made with and where it went
juce::File exportPresetsFile() { return lynx::platform::settingsFile ("export-presets.txt"); }
juce::File exportLastFile() { return lynx::platform::settingsFile ("export-last.txt"); }

// The formats this window offers, in exportopts::Format order: M4A (the last) only where the system has an AAC encoder
// (engine/AacEncoder.h; not on Linux)
int offeredFormats()
{
    return aac::available() ? exportopts::formatCount : (int) exportopts::Format::aac;
}

juce::StringArray offeredFormatNames()
{
    juce::StringArray names;
    for (int i = 0; i < offeredFormats(); ++i)
        names.add (exportopts::formatName ((exportopts::Format) i));
    return names;
}

// Round 190zz-b (G-audioExport e3c13c): FL 2026's render form has a MID box right after FLAC (live190gu
// fl-export-midi-file-render-form.png: WAV MP3 OGG FLAC MID M4A). The format row and the "Also save" row put it there too:
// WAV MP3 OGG FLAC MID AIFF [M4A] (AIFF is LYNX's own). A slot is a place in those rows; midSlot is MID's.
constexpr int midSlot = 4;
int formatSlots() { return offeredFormats() + 1; }
int formatOfSlot (int slot) { return slot < midSlot ? slot : slot == midSlot ? -1 : slot - 1; } // −1 = MID
int slotOfFormat (exportopts::Format f) { return (int) f < midSlot ? (int) f : (int) f + 1; }
juce::StringArray formatRowNames()
{
    auto names = offeredFormatNames();
    names.insert (midSlot, "MID");
    return names;
}

// `o` without the formats this system cannot write (M4A without an AAC encoder: WAV instead, and no M4A "also")
exportopts::Options withOfferedFormats (exportopts::Options o)
{
    if ((int) o.format >= offeredFormats())
        o.format = exportopts::Format::wav;
    o.moreFormats &= (1u << offeredFormats()) - 1u;
    return exportopts::clamped (o);
}

// Round 190zz-b (G-audioExport e3c13c): the MID box's file — File › Export › "MIDI file..."'s writer (engine/MidiFileIo):
// the arrangement's notes for the Song and Playlist-selection ranges, the current pattern's for the Pattern range. Empty =
// written, else why not.
juce::String writeExportMidi (const Song& song, const exportopts::Options& o, const juce::File& file)
{
    juce::String error;
    file.getParentDirectory().createDirectory();
    if (o.range == exportopts::Range::pattern)
        return MidiFileIo::savePattern (song, song.currentPattern, file, error) ? juce::String() : error.isNotEmpty() ? error : juce::String ("The MIDI file could not be written");
    if (song.mode == PlayMode::song)
        return MidiFileIo::saveSong (song, file, error) ? juce::String() : error.isNotEmpty() ? error : juce::String ("The MIDI file could not be written");
    auto copy = song; // (the Song range of a project left in pattern mode: the arrangement, as the audio render)
    copy.mode = PlayMode::song;
    return MidiFileIo::saveSong (copy, file, error) ? juce::String() : error.isNotEmpty() ? error : juce::String ("The MIDI file could not be written");
}

// What a written MIDI file left out (File › Export › MIDI file's list, round 190yh), or nothing when it holds everything.
juce::String midiExportLossText (const Song& song, const juce::File& file)
{
    const auto losses = exportopts::midiExportLosses (song);
    if (losses.empty())
        return {};
    auto text = tr ("{0} saved.", { file.getFileName() }) + "\n\n" + tr ("Not carried over or approximated:");
    for (const auto& loss : losses)
        text << "\n- " << lynx::utf8text::toJuce (loss.text).replace ("{0}", juce::String (loss.count));
    return text;
}

// A row of buttons where exactly one is on (the output format).
class Segmented final : public juce::Component
{
public:
    std::function<void (int)> onChange;

    explicit Segmented (const juce::StringArray& names)
    {
        for (int i = 0; i < names.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (names[i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (8401);
            b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < names.size() - 1 ? juce::Button::ConnectedOnRight : 0));
            b->setColour (juce::TextButton::buttonColourId, theme::colour::bg4);
            b->setColour (juce::TextButton::buttonOnColourId, theme::colour::accent);
            b->setColour (juce::TextButton::textColourOnId, theme::colour::onAccent);
            b->onClick = [this, i] {
                if (buttons[i]->getToggleState() && onChange)
                    onChange (i);
            };
            addAndMakeVisible (b);
        }
    }

    void setSelected (int index) { if (auto* b = buttons[index]) b->setToggleState (true, juce::dontSendNotification); }
    void setItemEnabled (int index, bool on) { if (auto* b = buttons[index]) b->setEnabled (on); } // (round 190zz-b)
    // round 190pl: component IDs for --demo ("<prefix><id>" per button, in order)
    void setIds (const juce::String& prefix, const juce::StringArray& ids)
    {
        for (int i = 0; i < buttons.size() && i < ids.size(); ++i)
            buttons[i]->setComponentID (prefix + ids[i]);
    }
    int getSelected() const
    {
        for (int i = 0; i < buttons.size(); ++i)
            if (buttons[i]->getToggleState())
                return i;
        return 0;
    }

    void resized() override
    {
        const auto w = (float) getWidth() / (float) juce::jmax (1, buttons.size());
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (juce::roundToInt (w * (float) i), 0, juce::roundToInt (w * (float) (i + 1)) - juce::roundToInt (w * (float) i), getHeight());
    }

private:
    juce::OwnedArray<juce::TextButton> buttons;
};

// FL's render window opened for a render that comes back into the project (REA round 168e: FUN_011dcf60 with flags 0x34 for
// the pattern renders, 0x1d0 for consolidations and the exports per track; the form's FormShow FUN_00d1e180, modes 2 / 3):
// WAV only (the format boxes locked), no mixer-track split, the range fixed (Pattern for the pattern renders), and on
// every opening "Enable insert effects" and "Trim PDC silence" ticked, "Save tempo information" and "Show the file when
// complete" unticked. No file dialog: the button renders and `onRender` gets the choices.
struct ClipRenderMode
{
    bool pattern = false; // the range is the pattern
    Song song;            // what is rendered (for the length line)
    juce::String button;
    std::function<void (const exportopts::Options&)> onRender;
};

juce::File clipRenderSettingsFile()
{
    return lynx::platform::settingsFile ("clip-render-settings.txt");
}

// The choices a render to an audio clip starts from: the last ones of such a render (else the Export window's), with
// what FL's FormShow sets each time (see ClipRenderMode).
exportopts::Options clipRenderOptions (bool pattern)
{
    using namespace exportopts;
    const auto clipFile = clipRenderSettingsFile();
    auto o = fromText ((clipFile.existsAsFile() ? clipFile : lynx::platform::settingsFile ("export-settings.txt")).loadFileAsString().toStdString());
    o = withSingleFormat (o, Format::wav);
    o.stems = Stems::none;
    o.stemsIncludeMaster = false;
    o.loops = 1;
    o.range = pattern ? Range::pattern : Range::selection;
    o.insertEffects = true;
    o.trimPdc = true;
    o.saveTempo = false;
    o.showWhenDone = false;
    return o;
}

// The Export window (FL's "WAV rendering", interpreted; REA_rodada84): what to render on the left, the file format on
// the right, mix options below; the choices are remembered (%APPDATA%\LYNX\export-settings.txt).
class ExportPanel final : public juce::Component
{
public:
    // initialFormat: −1 = the formats of the last export (FL's "Last exported format(s)"), else that one format only
    // onlyTracks (FL's "Render armed / selected tracks to wave file(s)", REA round 165f-mixer): one file per insert of the
    // list, the stem choice locked (and not remembered); the Master in the list = also the full mix
    ExportPanel (AudioEngine& e, juce::File folder, juce::String name, bool remember, int initialFormat = -1, std::vector<int> tracks = {},
                 std::shared_ptr<ClipRenderMode> clipMode = nullptr)
        : engine (e),
          suggestedFolder (std::move (folder)),
          suggestedName (std::move (name)),
          persistent (remember),
          onlyTracks (std::move (tracks)),
          clip (std::move (clipMode))
    {
        using namespace exportopts;
        if (persistent)
            options = withOfferedFormats (fromText (exportSettingsFile().loadFileAsString().toStdString()));
        if (clip != nullptr)
        {
            persistent = false; // (the Export window's own choices stay as they are)
            options = clipRenderOptions (clip->pattern);
            initialFormat = -1;
        }
        // round 190ap: the plain Export window gets the presets row and "One file per marker section" (not the renders
        // to an audio clip, a list of mixer tracks or the Master export)
        additions = clip == nullptr && onlyTracks.empty();
        if (! additions)
            options.sections = false;
        // round 190ol: "One file per section" only when the song has sections in its Sections lane
        songSectionsShown = additions && ! engine.getSong().sections().empty();
        if (! songSectionsShown)
            options.songSections = false;
        if (persistent && additions)
        {
            presets = exportopts::presetsFromText (exportPresetsFile().loadFileAsString().toStdString());
            lastExport = exportopts::lastExportFromText (exportLastFile().loadFileAsString().toStdString());
        }
        rememberedStems = options.stems;
        rememberedStemsMaster = options.stemsIncludeMaster;
        remembered = options;
        if (! onlyTracks.empty())
        {
            // FL's "Rendering mixer track" window (round 190ri, live check of FL 2026): WAV, the files in the recordings folder
            // under FL's recording name ("<project>_<yyyy-mm-dd hh-mm-ss>_<insert>"), no file dialog
            options = withSingleFormat (options, Format::wav);
            options.nameTemplate = "$project_$date $hour-$minute-$second_$track";
            options.stems = Stems::mixerTracks;
            options.stemsIncludeMaster = std::find (onlyTracks.begin(), onlyTracks.end(), 0) != onlyTracks.end();
        }
        if (initialFormat >= 0 && initialFormat < offeredFormats())
            options = withSingleFormat (options, (Format) initialFormat);
        else if (initialFormat == exportFormatMidi && clip == nullptr && onlyTracks.empty()) // (round 190zz-b: FL's MID box alone)
            options = withMidiOnly (options);
        const auto& song = engine.getSong();
        // the range follows what is playing unless a selection was the last choice and still exists
        if (clip == nullptr && (options.range != Range::selection || ! hasSelection (song)))
            options.range = song.mode == PlayMode::song && songwrap::arranged (song) ? Range::song : Range::pattern;

        for (auto* t : { &whatTitle, &formatTitle, &optionsTitle })
            addAndMakeVisible (t);
        whatTitle.setText (tr ("What to render"));
        formatTitle.setText (tr ("Output format"));
        optionsTitle.setText (tr ("Mix"));

        auto combo = [this] (juce::Label& label, const juce::String& text, juce::ComboBox& box, const juce::StringArray& items, const juce::String& tip = {}) {
            settingsui::styleLabel (label, text);
            addAndMakeVisible (label);
            box.addItemList (items, 1);
            box.setTooltip (tip);
            box.onChange = [this] { readControls(); };
            addAndMakeVisible (box);
        };

        combo (rangeLabel, tr ("Range"), rangeBox, { tr ("Song (Playlist)"), tr ("Current pattern"), tr ("Playlist selection") },
               tr ("What is rendered: the arrangement, the current pattern, or the Playlist's time selection"));
        rangeBox.setItemEnabled (3, hasSelection (song));
        juce::StringArray loopItems;
        for (int i = 1; i <= 16; ++i)
            loopItems.add (i == 1 ? tr ("Once") : tr ("{0} times", { juce::String (i) }));
        combo (loopsLabel, tr ("Play"), loopsBox, loopItems, tr ("How many times the range plays in the file"));
        combo (tailLabel, tr ("Tail"), tailBox, { tr ("Cut remainder"), tr ("Leave remainder"), tr ("Wrap remainder") },
               tr ("Cut: stop exactly at the end (loops). Leave: let reverbs and releases ring out (songs). Wrap: mix the tail into the start (seamless loops)"));
        combo (tailLengthLabel, tr ("Longest tail"), tailLengthBox, { "3 s", "6 s", "12 s", "30 s" }, tr ("The tail stops earlier when the sound has faded out"));
        // Issue #508 (round 190yr, LYNX's own; REAPER's negative render start): silence written before the music
        combo (leadLabel, tr ("Silence at start"), leadBox, { tr ("None"), "0.5 s", "1 s", "2 s", "3 s", "5 s", "8 s" },
               tr ("Digital silence before the music in every file, without moving the song in the Playlist"));
        combo (stemsLabel, tr ("Files"), stemsBox, { tr ("One file (the mix)"), tr ("One per mixer insert (stems)"), tr ("One per channel (stems)"), tr ("One per channel, instruments only (no sends or buses)") },
               tr ("Stems: a file for each mixer insert that gets sound, or for each channel that plays"));
        // round 190vt (QW-F10): FL 2026 26.1.6's two boxes in the Pattern layout (TRENDERFORM SplitMasterBox "Master",
        // SplitCurrentBox "Current", their hints FL's); the other layouts keep "Also the full mix" and no Current box
        const auto flLook = layoutstyle::current() == layoutstyle::Style::pattern;
        stemsMaster.setButtonText (flLook ? tr ("Master") : tr ("Also the full mix"));
        if (flLook)
            stemsMaster.setTooltip (tr ("Include the Master track when splitting mixer tracks"));
        stemsMaster.onClick = [this] { readControls(); };
        addAndMakeVisible (stemsMaster);
        stemsCurrent.setButtonText (tr ("Current"));
        stemsCurrent.setTooltip (tr ("Include the Current track when splitting mixer tracks"));
        stemsCurrent.onClick = [this] { readControls(); };
        addChildComponent (stemsCurrent);
        stemsCurrent.setVisible (flLook);
        // round 190ap: the song cut at its Playlist markers, a file (or a set of stems) per section
        sectionsToggle.setButtonText (tr ("One file per marker section"));
        sectionsToggle.onClick = [this] { readControls(); };
        addChildComponent (sectionsToggle);
        sectionsToggle.setVisible (additions);
        // round 190ol: the same, cut at the Sections lane's sections (named after them)
        songSectionsToggle.setButtonText (tr ("One file per section"));
        songSectionsToggle.onClick = [this] { readControls(); };
        addChildComponent (songSectionsToggle);
        songSectionsToggle.setVisible (songSectionsShown);
        // discussion #404 (round 193c): which of them become files, kept with the project
        for (auto* b : { &sectionsPick, &songSectionsPick })
        {
            b->setTooltip (tr ("Choose which sections become files (kept with the project)"));
            b->onClick = [this, lane = b == &songSectionsPick] { pickSections (lane); };
            addChildComponent (b);
        }
        sectionsPick.setComponentID ("export.pickMarkerSections");
        songSectionsPick.setComponentID ("export.pickSections");
        sectionsPick.setVisible (sectionsToggle.isVisible());
        songSectionsPick.setVisible (songSectionsShown);
        // round 190ap: named presets of these choices, and the last export again without the file dialog
        settingsui::styleLabel (presetLabel, tr ("Preset"));
        presetBox.setTextWhenNothingSelected (tr ("Choose a preset..."));
        presetBox.setTextWhenNoChoicesAvailable (tr ("No presets yet"));
        presetBox.setTooltip (tr ("Sets every choice of this window as it was when the preset was saved"));
        presetBox.onChange = [this] { applyPreset(); };
        savePresetButton.setTooltip (tr ("Keeps the choices of this window under a name"));
        deletePresetButton.setTooltip (tr ("Removes the chosen preset"));
        savePresetButton.onClick = [this] { savePreset(); };
        deletePresetButton.onClick = [this] { deletePreset(); };
        // issue #355 (round 190td): Update and Rename..., as the toolbar presets have them (#297, round 190ss), and a
        // small "modified" mark while the window's choices differ from the chosen preset (Update would change it)
        updatePresetButton.setTooltip (tr ("Saves the choices of this window into the chosen preset"));
        renamePresetButton.setTooltip (tr ("Rename the preset"));
        updatePresetButton.onClick = [this] { updatePreset(); };
        renamePresetButton.onClick = [this] { renamePreset(); };
        modifiedMark.setText (tr ("modified"), juce::dontSendNotification);
        modifiedMark.setFont (theme::font (theme::type::small).italicised());
        modifiedMark.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        modifiedMark.setJustificationType (juce::Justification::centredLeft);
        modifiedMark.setBorderSize ({ 0, 2, 0, 2 });
        modifiedMark.setTooltip (tr ("The choices differ from the chosen preset: Update keeps them in it"));
        modifiedMark.setInterceptsMouseClicks (false, false);
        sameAsLastButton.onClick = [this] { exportSameAsLast(); };
        for (auto* c : std::initializer_list<juce::Component*> { &presetLabel, &presetBox, &savePresetButton, &updatePresetButton, &renamePresetButton,
                                                                 &deletePresetButton, &sameAsLastButton })
        {
            addChildComponent (c);
            c->setVisible (additions);
        }
        addChildComponent (modifiedMark); // (over the preset box)
        fillPresets ({});
        if (! onlyTracks.empty())
        {
            stemsBox.setEnabled (false);
            settingsui::styleLabel (tracksLabel, tr ("Tracks"));
            addAndMakeVisible (tracksLabel);
            juce::StringArray names;
            for (auto t : stemTracks (song, onlyTracks))
                names.add (juce::String (t) + " " + lynx::utf8text::toJuce (song.mixer[(std::size_t) t].name));
            tracksText.setText (names.joinIntoString (", "), juce::dontSendNotification);
            tracksText.setTooltip (names.joinIntoString ("\n"));
            tracksText.setMinimumHorizontalScale (1.0f);
            tracksText.setFont (theme::font (theme::type::small));
            tracksText.setColour (juce::Label::textColourId, theme::colour::textPrimary);
            addAndMakeVisible (tracksText);
        }

        formatButtons.onChange = [this] (int) { readControls(); };
        addAndMakeVisible (formatButtons);
        // round 190pl: the window's controls by component ID (--demo, docs/DEMO_MODE.md)
        setComponentID ("export.window");
        formatButtons.setIds ("export.format.", { "wav", "mp3", "ogg", "flac", "mid", "aiff", "m4a" });
        exportButton.setComponentID ("export.start");
        cancelButton.setComponentID ("export.cancel");
        rangeBox.setComponentID ("export.range");
        mp3Box.setComponentID ("export.mp3Bitrate");
        // FL ticks several format boxes at once (REA round 139): the other formats written from the same render
        settingsui::styleLabel (alsoLabel, tr ("Also save"));
        addAndMakeVisible (alsoLabel);
        for (int i = 0; i < exportopts::formatCount; ++i)
        {
            const auto name = juce::String (formatName ((Format) i));
            alsoToggles[(std::size_t) i].setButtonText (name);
            alsoToggles[(std::size_t) i].setTooltip (tr ("Also write the {0} file from the same render (same name, its own extension)", { name }));
            alsoToggles[(std::size_t) i].onClick = [this] { readControls(); };
            addChildComponent (alsoToggles[(std::size_t) i]);
            alsoToggles[(std::size_t) i].setVisible (i < offeredFormats()); // (M4A: where the system can encode it)
        }
        // round 190zz-b: FL's MID box (the notes as a Standard MIDI File, File › Export › MIDI file's writer)
        alsoMidi.setButtonText ("MID");
        alsoMidi.setTooltip (tr ("Also write the song's notes as a MIDI file (same name, .mid)"));
        alsoMidi.setComponentID ("export.alsoMidi");
        alsoMidi.onClick = [this] { readControls(); };
        addAndMakeVisible (alsoMidi);
        // (a render to an audio clip, a list of mixer tracks: audio only, as FL locks its format boxes there)
        midiOffered = clip == nullptr && onlyTracks.empty();
        formatButtons.setItemEnabled (midSlot, midiOffered);
        if (! midiOffered)
            options.midiFile = 0;
        combo (depthLabel, tr ("Bit depth"), depthBox, { tr ("16 bits (integer)"), tr ("24 bits (integer)"), tr ("32 bits (float)") });
        juce::StringArray mp3Items, oggItems, aacItems;
        for (auto k : mp3Bitrates())
            mp3Items.add (juce::String (k) + " kbps");
        // round 190yw (G-audioExport:3.0): LAME's variable bitrate after the constant ones, quality 0 (best) .. 9 (smallest)
        for (int q = 0; q <= 9; ++q)
            mp3Items.add (tr ("VBR (quality {0})", { juce::String (q) }));
        for (auto k : oggBitrates())
            oggItems.add (juce::String (k) + " kbps");
        for (auto k : aacBitrates())
            aacItems.add (juce::String (k) + " kbps");
        combo (bitrateLabel, tr ("Bitrate"), mp3Box, mp3Items, tr ("Constant bitrate (higher: better sound, bigger file)") + "\n"
                                                                + tr ("VBR: variable bitrate, quality 0 (best, bigger file) to 9 (smallest)"));
        addAndMakeVisible (oggBox);
        oggBox.addItemList (oggItems, 1);
        oggBox.onChange = [this] { readControls(); };
        // M4A (owner decision D5): AAC through the system's encoder, which takes these four bitrates
        addAndMakeVisible (aacBox);
        aacBox.addItemList (aacItems, 1);
        aacBox.setTooltip (tr ("AAC bitrate (the system's encoder; higher: better sound, bigger file)"));
        aacBox.onChange = [this] { readControls(); };
        combo (compressionLabel, tr ("Compression"), flacLevelBox,
               { tr ("0 (fastest)"), "1", "2", "3", "4", tr ("5 (default)"), "6", "7", tr ("8 (smallest)") },
               tr ("FLAC is lossless at every level; higher levels make smaller files and take longer"));
        juce::StringArray rateItems;
        for (auto r : sampleRates())
            rateItems.add (juce::String ((int) r) + " Hz");
        combo (rateLabel, tr ("Sample rate"), rateBox, rateItems);
        // issue #289 (round 190sw, a LYNX extra): the hardware outputs as one file with a channel per output
        combo (channelsLabel, tr ("Channels"), channelsBox, { tr ("Stereo"), tr ("Mono (both sides mixed)"), tr ("Mono (left only)"), tr ("Mono (right only)"),
                                                            tr ("Hardware outputs, one channel each (LYNX)"), tr ("Master channels, 5.1 / 7.1 / 7.1.4 (LYNX)") },
               tr ("Hardware outputs: one file with a channel for each audio device output, as the Mixer's output boxes send the inserts there (5.1 / 7.1 beds, stems for a live rig). WAV or AIFF; the Master goes to its own outputs")
                   + "\n" + tr ("Master channels: one file with the Master's channels (its output menu's Master channels); a WAV carries the speaker layout. A stereo export folds them down to stereo"));
        // (round 190zu-C, E-dither ce698a: + Live's Rectangular and a psychoacoustic shaper, after FL's TPDF + noise shaping)
        combo (ditherLabel, tr ("Dither"), ditherBox, { tr ("Off"), tr ("TPDF"), tr ("TPDF + noise shaping"), tr ("Rectangular"), tr ("Psychoacoustic (F-weighted)") },
               tr ("Hides the rounding noise of 16 and 24 bit files (noise shaping moves it where the ear is least sensitive)"));
        // round 190zb_c (G-audioExport e3c13c): FL's Quality › "Resampling" (TRenderForm QualityInterpolationCombo), its
        // items and section headings in FL's order; the id is FL's interpolation index (core/FlResampler.h)
        settingsui::styleLabel (resamplingLabel, tr ("Resampling"));
        addAndMakeVisible (resamplingLabel);
        resamplingBox.addSectionHeading (tr ("Low quality / fastest"));
        resamplingBox.addItem (tr ("2-point linear"), 1);
        resamplingBox.addItem (tr ("6-point Hermite"), 2);
        resamplingBox.addSectionHeading (tr ("Average quality"));
        for (int i = 3; i <= 5; ++i)
            resamplingBox.addItem (tr ("{0}-point sinc", { juce::String (flsettings::interpolationPoints (i)) }), i);
        resamplingBox.addSectionHeading (tr ("High quality / slowest"));
        for (int i = 6; i <= 9; ++i)
            resamplingBox.addItem (tr ("{0}-point sinc", { juce::String (flsettings::interpolationPoints (i)) }), i);
        resamplingBox.setTooltip (tr ("Interpolation method for sampler channels"));
        resamplingBox.onChange = [this] { readControls(); };
        addAndMakeVisible (resamplingBox);

        for (auto* t : { &normalizeToggle, &masterFxToggle, &insertFxToggle, &trimToggle, &hqToggle, &showToggle, &polyToggle, &warmUpToggle, &realtimeToggle,
                         &tempoToggle, &loopMarkersToggle, &playlistMarkersToggle })
        {
            t->onClick = [this] { readControls(); };
            addAndMakeVisible (t);
        }
        normalizeToggle.setButtonText (tr ("Normalize (peak to 0 dB)"));
        masterFxToggle.setButtonText (tr ("Master effects"));
        trimToggle.setButtonText (tr ("Trim the delay compensation's silence"));
        normalizeToggle.setTooltip (tr ("Raises or lowers the whole file so its loudest peak reaches full scale"));
        masterFxToggle.setTooltip (tr ("Off: the Master insert's effects are bypassed for the export"));
        insertFxToggle.setButtonText (tr ("Insert effects"));
        insertFxToggle.setTooltip (tr ("Off: the effects of the inserts (not the Master's) are bypassed for the export"));
        trimToggle.setTooltip (tr ("Removes the silence plugin latency compensation adds at the start"));
        hqToggle.setButtonText (tr ("HQ for all plugins"));
        showToggle.setButtonText (tr ("Show the file(s) when complete"));
        polyToggle.setButtonText (tr ("Disable maximum polyphony"));
        warmUpToggle.setButtonText (tr ("Plugin warm-up"));
        warmUpToggle.setTooltip (tr ("Before the export starts, third-party plugins process a moment of silence until they have "
                                     "finished loading their settings (bridged plugins, samplers that load in the background), "
                                     "so the file does not start with half-loaded effects"));
        // FL's "Extra data" (REA_rodada167l §3): chunks of the WAV file other programs read
        tempoToggle.setButtonText (tr ("Tempo information"));
        tempoToggle.setTooltip (tr ("WAV: stores the tempo, the length in beats and the meter (an acid chunk), so other programs play the file at the song's tempo"));
        loopMarkersToggle.setButtonText (tr ("Loop markers"));
        loopMarkersToggle.setTooltip (tr ("WAV: marks the music (without the tail) as the file's loop (a smpl chunk), for samplers"));
        playlistMarkersToggle.setButtonText (tr ("Playlist markers"));
        playlistMarkersToggle.setTooltip (tr ("WAV: the Playlist's markers become cue points with their names (cue and labl chunks)"));
        // round 174d (issue #83), issue #579 (round 193c): the project's video with the mix as its sound, among the formats the
        // render is also saved as, only when the project has a video. It needs the user's ffmpeg: said here, not afterwards
        videoShown = onlyTracks.empty() && clip == nullptr && videotracks::hasVideo (engine.getSong());
        alsoVideo.setButtonText (tr ("Video ({0})", { videotracks::videoFileFor (engine.getSong(), juce::File::getCurrentWorkingDirectory().getChildFile ("x.wav")).getFileExtension().substring (1).toUpperCase() }));
        alsoVideo.setTooltip (tr ("Also write the project's video with this mix as its sound"));
        alsoVideo.setComponentID ("export.alsoVideo");
        alsoVideo.onClick = [this] { readControls(); };
        settingsui::styleLabel (videoNote, {});
        videoNote.setComponentID ("export.videoNote");
        ffmpegButton.setButtonText (tr ("Get FFmpeg..."));
        ffmpegButton.setComponentID ("export.getFfmpeg");
        ffmpegButton.onClick = [safe = juce::Component::SafePointer<ExportPanel> (this)] {
            videotracks::offerFfmpeg ([safe] {
                if (safe != nullptr)
                {
                    safe->refresh();
                    safe->resized();
                }
            });
        };
        for (auto* c : std::initializer_list<juce::Component*> { &alsoVideo, &videoNote, &ffmpegButton })
            addChildComponent (c);
        syncVideo();
        // round 165c: only offered when the song has an active hardware insert (outboard gear can't run faster than real time)
        realtimeToggle.setButtonText (tr ("Render through the hardware in real time"));
        realtimeToggle.setTooltip (tr ("The song plays through the audio device while it is recorded, so the hardware inserts' gear is "
                                       "in the file (the export takes as long as the song). At the device's sample rate, played once, "
                                       "with the playback quality: what you hear"));
        // (not for a list of tracks: the real-time pass records the full mix only)
        realtimeToggle.setVisible (onlyTracks.empty() && hwinsert::countActive (engine.getSong()) > 0);
        // round 192a: LYNX's own sound is ended before the recording opens; outboard gear's can't be
        realtimeHint.setText (tr ("Outboard gear should be silent before you start"), juce::dontSendNotification);
        realtimeHint.setFont (theme::font (theme::type::small));
        realtimeHint.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addChildComponent (realtimeHint);
        polyToggle.setTooltip (tr ("The channels' Max polyphony is lifted for the export, so no note is cut by the voice limit"));
        showToggle.setTooltip (tr ("Opens the file manager on the exported file when the export is done"));
        hqToggle.setTooltip (tr ("Plugins with a separate render quality use it, and HQ switches are turned on for the export. "
                                 "Off: the export uses the playback quality, so it sounds exactly like what you heard"));

        infoLabel.setFont (theme::font (theme::type::small));
        infoLabel.setComponentID ("export.summary"); // (round 190zg-c: checks find it)
        infoLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (infoLabel);
        warningLabel.setFont (theme::font (theme::type::small));
        warningLabel.setColour (juce::Label::textColourId, theme::colour::warning);
        infoLabel.setMinimumHorizontalScale (1.0f); // (round 165c: the real-time line is longer)
        warningLabel.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (warningLabel);

        // issue #215 (round 190ng): the file name with wildcards (core/ExportNaming.h), the list to click, the name it gives
        naming = clip == nullptr;
        settingsui::styleLabel (nameLabel, tr ("File name"));
        nameEditor.setFont (theme::font (theme::type::body));
        nameEditor.setIndents (6, 0);
        nameEditor.setJustification (juce::Justification::centredLeft);
        nameEditor.setTextToShowWhenEmpty (exportnaming::defaultTemplate, theme::colour::textSecondary);
        nameEditor.setTooltip (tr ("The exported file's name. Wildcards such as $project, $date or $bpm are filled in when you export. A / puts the file in a folder of that name inside the export folder (made when needed)"));
        nameEditor.onTextChange = [this] {
            options.nameTemplate = nameEditor.getText().toStdString();
            refreshName();
        };
        wildcardButton.setButtonText (tr ("Wildcards"));
        wildcardButton.setTooltip (tr ("Insert a wildcard at the cursor"));
        wildcardButton.onClick = [this] { showWildcards(); };
        // round 190qp (#215 follow-up): the folder the export goes to, chosen here; with a folder in the file name
        // (a typed /) Export... writes there without the file dialog (REAPER's render directory + file name)
        folderButton.setButtonText (tr ("Folder..."));
        folderButton.onClick = [this] { chooseExportFolder(); };
        namePreview.setFont (theme::font (theme::type::small));
        namePreview.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        namePreview.setMinimumHorizontalScale (1.0f);
        for (auto* c : std::initializer_list<juce::Component*> { &nameLabel, &nameEditor, &wildcardButton, &folderButton, &namePreview })
            addChildComponent (c);
        for (auto* c : std::initializer_list<juce::Component*> { &nameLabel, &nameEditor, &wildcardButton, &folderButton, &namePreview })
            c->setVisible (naming);

        if (! onlyTracks.empty())
            exportButton.setButtonText (trc ("@render button: Start")); // (FL's button; no file dialog follows)
        exportButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        exportButton.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        addAndMakeVisible (exportButton);
        addAndMakeVisible (cancelButton);
        exportButton.onClick = [this] {
            renderMinimized = false;
            chooseFile();
        };
        // round 190zp-a (audit C-exportDialog a849c6, FL 2026's render window capture ux4035_190zp/raw/fl-export-window.png):
        // FL's "Render minimized" beside Start: the same render, the main window minimized until it is done
        minimizedButton.setTooltip (tr ("Start rendering with the main window minimized; it comes back when the render is done"));
        minimizedButton.onClick = [this] {
            renderMinimized = true;
            chooseFile();
        };
        addAndMakeVisible (minimizedButton);
        // round 190xt (audit C-exportDialog A24): Enter presses Export... / Start, as FL's render window's Start button
        exportButton.addShortcut (juce::KeyPress (juce::KeyPress::returnKey));
        cancelButton.onClick = [this] { close(); };

        if (clip != nullptr)
        {
            // what FL locks for a render to an audio clip: the format (WAV), the range, the split into stems
            rangeBox.setItemEnabled (3, true);
            for (auto* c : std::initializer_list<juce::Component*> { &rangeBox, &loopsBox, &stemsBox, &stemsMaster, &stemsCurrent, &formatButtons })
                c->setEnabled (false);
            for (auto& t : alsoToggles)
                t.setEnabled (false);
            realtimeToggle.setVisible (false);
            // FL's render window: "Start" (hint "Start rendering", Enter; TRENDERFORM StartBtn / TWAVRENDERFORM OkBtn,
            // round 190gk)
            exportButton.setButtonText (clip->button);
            exportButton.setTooltip (tr ("Start rendering"));
            exportButton.onClick = [this] { renderClip(); };
            minimizedButton.setVisible (false); // (a render to an audio clip is quick and lands in the Playlist)
        }

        writeControls();
        // round 167l: the height the content needs (a fixed 486 left an empty band above "Mix"): the taller column (the
        // right one with FLAC's two rows and, in some languages, "Also save" on its own line) plus the switches.
        // Round 190yn (text-fit gate): 620 px, or wider when the presets row's buttons leave its box less than
        // minPresetBox (190wt's wider buttons left "Stems for..." in 58 px)
        // Round 190zp-a: and wider when the Text size (or a translation) needs it: naturalWidth()
        setSize (naturalWidth(), wantedHeight());
    }

    static constexpr int minPresetBox = 150;

    // ---- round 190zp-a (190zg's note on the Export window at 150 % Text size: the Mix switches' names shrank to two tiny
    // lines, ru cut "Тишина в нача..." in the label column): the widths the window's parts need at the Text size and in
    // the language in use. In English at 100 % they are the old fixed widths (620 px window, Mix columns 200 / 196 px).
    static float textScale() noexcept { return (float) juce::jmax (100, theme::textSize()) / 100.0f; }
    // the width a Mix switch needs for its name on one line (the tick box, its gap; theme's drawToggleButton)
    static int switchWidth (const juce::ToggleButton& t)
    {
        constexpr int rowHeight = 24;
        const auto fontSize = juce::jmin ((float) theme::type::body, (float) rowHeight * 0.75f);
        const auto tick = juce::jmin (16.0f, (float) rowHeight - 4.0f);
        return (int) std::ceil (textcache::stringWidth (theme::font (fontSize), t.getButtonText()) + tick + 8.0f + 2.0f + 6.0f);
    }
    int mixColumnA() const { return std::max ({ 200, switchWidth (normalizeToggle), switchWidth (hqToggle), switchWidth (warmUpToggle), switchWidth (tempoToggle) }); }
    int mixColumnB() const { return std::max ({ 196, switchWidth (masterFxToggle), switchWidth (polyToggle), switchWidth (insertFxToggle), switchWidth (loopMarkersToggle) }); }
    int mixColumnC() const { return std::max ({ switchWidth (trimToggle), switchWidth (showToggle), switchWidth (playlistMarkersToggle) }); }
    // the label column of the two upper columns: its 150 px limit grows with the Text size
    int labelColumnLimit() const { return juce::roundToInt (150.0f * textScale()); }
    int ffmpegButtonWidth() const { return juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), ffmpegButton.getButtonText()) + 24; }
    int naturalWidth()
    {
        auto width = 620;
        if (additions)
            width = juce::jmax (width, 32 + presetRowFixedWidth() + juce::roundToInt ((float) minPresetBox * textScale()));
        // the third Mix column takes what is left: it may stay a little narrower than its longest name (en "Trim the delay
        // compensation's silence" always did at 620 px) only at 100 %
        if (textScale() > 1.0f || mixColumnA() > 200 || mixColumnB() > 196)
            width = juce::jmax (width, 32 + mixColumnA() + mixColumnB() + mixColumnC());
        // each upper column: its labels and a box at least as wide as at 100 % (150 px)
        if (realtimeToggle.isVisible()) // (round 192a: the option and its hint on one line)
            width = juce::jmax (width, 32 + switchWidth (realtimeToggle) + 8 + 12
                                           + (int) std::ceil (textcache::stringWidth (realtimeHint.getFont(), realtimeHint.getText())));
        const auto labels = theme::labelColumnWidth ({ &rangeLabel, &loopsLabel, &tailLabel, &tailLengthLabel, &leadLabel, &stemsLabel, &depthLabel,
                                                       &bitrateLabel, &compressionLabel, &rateLabel, &channelsLabel, &ditherLabel, &resamplingLabel },
                                                     92, labelColumnLimit());
        width = juce::jmax (width, 32 + 24 + 2 * (labels + juce::roundToInt (150.0f * textScale())));
        // the switches under the left column's boxes ("One file per marker section"; ru, pt-BR at 150 % squeezed them)
        for (auto* t : { &sectionsToggle, &songSectionsToggle })
            if (t->isVisible() || t == &sectionsToggle)
                width = juce::jmax (width, 32 + 24 + 2 * (labels + switchWidth (*t)));
        width = juce::jmax (width, 32 + 24 + 2 * sectionsWidth()); // (discussion #404: with the button beside them)
        // (issue #579) the video's line: its tick with the longest text that can stand beside it
        if (videoShown)
        {
            const auto& font = theme::font (theme::type::body);
            auto beside = textcache::stringWidth (font, tr ("Needs FFmpeg")) + 12.0f + (float) ffmpegButtonWidth();
            for (const auto& note : { tr ("Not with MIDI alone"), tr ("Not in real time"), tr ("Not for a single pattern"), tr ("Not with stems"), tr ("No video in this range"),
                                      tr ("No sound: no music in this range") })
                beside = std::max (beside, textcache::stringWidth (font, note) + 12.0f);
            width = juce::jmax (width, 32 + 24 + 2 * (switchWidth (alsoVideo) + (int) std::ceil (beside)));
        }
        return juce::jmin (width, 1180);
    }

    // --versionsshot (round 190ap): the window's additions in use — two presets, one chosen, sections on, a last export
    void setAdditionsForSnapshot()
    {
        exportopts::Options stems = options, demo = options;
        stems.stems = exportopts::Stems::mixerTracks;
        stems.range = exportopts::Range::song;
        stems.sections = true;
        demo.format = exportopts::Format::mp3;
        presets = exportopts::withPreset (exportopts::withPreset ({}, { "Stems for mixing", stems }), { "MP3 demo", demo });
        lastExport.options = demo;
        lastExport.file = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Exports").getChildFile ("Song.mp3").getFullPathName().toStdString();
        snapshotLast = true;
        options = stems;
        fillPresets ("Stems for mixing");
        writeControls();
    }

    // --snapshot: the window with this format chosen (0 WAV, 1 MP3, 2 OGG, 3 FLAC) and a few options set
    void setFormatForSnapshot (int format)
    {
        options.midiFile = format == exportFormatMidi ? 1 : 0; // (round 190zz-b)
        if (format != exportFormatMidi)
            options.format = (exportopts::Format) juce::jlimit (0, offeredFormats() - 1, format);
        if (format == 3)
        {
            options.tail = exportopts::TailMode::wrap;
            options.loops = 2;
            options.stems = exportopts::Stems::mixerTracks;
            options.stemsIncludeMaster = true;
            options.normalize = true;
        }
        writeControls();
    }

    // --issues190ngshot (issue #215): the stems choice (0 one file, 1 per insert)
    void setStemsForSnapshot (int stems)
    {
        options.stems = (exportopts::Stems) juce::jlimit (0, 3, stems);
        writeControls();
    }

    // File › Export › "Master..." (round 168e): the same window, the render mastered (core/Mastering.h) to the target
    // chosen in the row of the stems (no stems: one mastered file)
    void enableMaster()
    {
        masterMode = true;
        beforeMaster = options; // (what the plain export keeps: its stems and normalising)
        options.master = true;
        options.stems = exportopts::Stems::none;
        options.stemsIncludeMaster = false;
        midiOffered = false; // (round 190zz-b: a mastered render is audio)
        options.midiFile = 0;
        formatButtons.setItemEnabled (midSlot, false);
        settingsui::styleLabel (masterLabel, tr ("Loudness"));
        addAndMakeVisible (masterLabel);
        for (auto t : mastering::targets())
            masterBox.addItem (tr ("{0} LUFS", { juce::String ((int) t) }), (int) -t);
        masterBox.setTooltip (tr ("The integrated loudness of the mastered file (-14 LUFS: what streaming services play at); "
                                  "the peaks stay under -1 dB true peak"));
        masterBox.onChange = [this] { options.masterLufs = -(double) masterBox.getSelectedId(); refresh(); };
        addAndMakeVisible (masterBox);
        stemsLabel.setVisible (false);
        stemsBox.setVisible (false);
        stemsMaster.setVisible (false);
        stemsCurrent.setVisible (false);
        realtimeToggle.setVisible (false);
        // (the Master export keeps its own window: no presets row, no sections; round 190ap)
        additions = false;
        options.sections = false;
        options.songSections = false;
        for (auto* c : std::initializer_list<juce::Component*> { &sectionsToggle, &songSectionsToggle, &sectionsPick, &songSectionsPick, &presetLabel, &presetBox, &savePresetButton,
                                                                 &updatePresetButton, &renamePresetButton, &deletePresetButton, &sameAsLastButton })
            c->setVisible (false);
        writeControls();
        setSize (naturalWidth(), wantedHeight());
    }

    // --- the presets row's parts (round 190yn: shared by resized() and the width the constructor asks for)
    int presetLabelWidth() { return theme::labelColumnWidth ({ &presetLabel }, 50, 110); }
    int sameAsLastWidth() { return juce::jlimit (130, 200, sameAsLastButton.getBestWidthForHeight (26)); }
    std::array<juce::Button*, 4> presetButtons() { return { &deletePresetButton, &renamePresetButton, &updatePresetButton, &savePresetButton }; }
    int presetButtonWidth (juce::Button& b)
    {
        // (round 190oo WG-13: the buttons grow by what their translation needs, ru "Сохранить..." was "Сохранит..."
        // in 72 px; English keeps 72)
        // (issue #355, round 190td: Save as... | Update | Rename... | Delete, the toolbar presets' row; a little narrower)
        const auto buttonFont = theme::font (theme::type::body);
        const auto [english, base] = &b == &deletePresetButton ? std::pair<const char*, int> { "Delete", 56 }
                                     : &b == &renamePresetButton ? std::pair<const char*, int> { "Rename...", 66 }
                                     : &b == &updatePresetButton ? std::pair<const char*, int> { "Update", 58 }
                                                                 : std::pair<const char*, int> { "Save as...", 66 };
        // (round 190wt, audit W3 C-exportDialog: "Renam..." at 100 %: at least the width its text needs)
        auto width = base + juce::jmin (48, theme::translationExtra (buttonFont, { english }));
        // (round 190zp-a: at a larger Text size the limit grows with it: ru's buttons had squeezed texts at 150 %)
        const auto limit = juce::roundToInt ((float) (base + 48) * textScale());
        if (auto* text = dynamic_cast<juce::TextButton*> (&b))
            width = juce::jmax (width, juce::jmin (limit, text->getBestWidthForHeight (26)));
        return width;
    }
    int presetRowFixedWidth()
    {
        auto w = presetLabelWidth() + sameAsLastWidth() + 14 + 4;
        for (auto* b : presetButtons())
            w += presetButtonWidth (*b) + 4;
        return w;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 12);
        if (additions) // round 190ap: the presets row above the two columns
        {
            auto row = area.removeFromTop (26);
            presetLabel.setBounds (row.removeFromLeft (presetLabelWidth()));
            sameAsLastButton.setBounds (row.removeFromRight (sameAsLastWidth()));
            row.removeFromRight (14);
            for (auto* b : presetButtons())
            {
                b->setBounds (row.removeFromRight (presetButtonWidth (*b)));
                row.removeFromRight (4);
            }
            row.removeFromRight (4);
            presetBox.setBounds (row);
            // the mark sits under the box, in the row's gap, so the preset's name stays whole
            const auto markWidth = juce::jmax (row.getWidth(), 12 + juce::roundToInt (textcache::stringWidth (modifiedMark.getFont(), modifiedMark.getText())));
            modifiedMark.setBounds (row.getX() + 2, row.getBottom(), markWidth, presetRowHeight - 26);
            area.removeFromTop (presetRowHeight - 26);
        }
        auto buttons = area.removeFromBottom (32);
        cancelButton.setBounds (buttons.removeFromRight (96));
        buttons.removeFromRight (8);
        exportButton.setBounds (buttons.removeFromRight (128));
        if (minimizedButton.isVisible()) // (round 190zp-a: FL's "Render minimized", left of Start)
        {
            buttons.removeFromRight (8);
            minimizedButton.setBounds (buttons.removeFromRight (juce::jlimit (120, 220, minimizedButton.getBestWidthForHeight (32))));
        }
        // (round 190wt, audit W3 C-exportDialog C04: the summary on a line of its own, the whole width: "Disk space: 477.1 ..."
        // was cut beside the buttons; the warning keeps the buttons' row)
        infoLabel.setBounds (area.removeFromBottom (infoHeight()));
        warningLabel.setBounds (buttons);
        area.removeFromBottom (8);

        // three columns of switches (round 167k: the fourth switch of row 2 squeezed "Show the file(s)..." to two clipped
        // lines); the real-time render switch gets a row of its own when the song has hardware inserts
        auto mix = area.removeFromBottom (mixHeight());
        optionsTitle.setBounds (mix.removeFromTop (26));
        mix.removeFromTop (4);
        const int colA = mixColumnA(), colB = mixColumnB(); // (round 190zp-a: wider for a larger Text size / a translation)
        auto mixRow = mix.removeFromTop (24);
        normalizeToggle.setBounds (mixRow.removeFromLeft (colA));
        masterFxToggle.setBounds (mixRow.removeFromLeft (colB));
        trimToggle.setBounds (mixRow);
        mix.removeFromTop (2);
        {
            auto row2 = mix.removeFromTop (24);
            hqToggle.setBounds (row2.removeFromLeft (colA));
            polyToggle.setBounds (row2.removeFromLeft (colB));
            showToggle.setBounds (row2);
        }
        mix.removeFromTop (2);
        {
            auto row3 = mix.removeFromTop (24);
            warmUpToggle.setBounds (row3.removeFromLeft (colA));
            insertFxToggle.setBounds (row3.removeFromLeft (colB));
        }
        mix.removeFromTop (2);
        {
            auto row4 = mix.removeFromTop (24);
            tempoToggle.setBounds (row4.removeFromLeft (colA));
            loopMarkersToggle.setBounds (row4.removeFromLeft (colB));
            playlistMarkersToggle.setBounds (row4);
        }
        if (realtimeToggle.isVisible())
        {
            mix.removeFromTop (2);
            auto row = mix.removeFromTop (24);
            realtimeToggle.setBounds (row.removeFromLeft (juce::jmin (row.getWidth(), switchWidth (realtimeToggle) + 8)));
            realtimeHint.setBounds (row);
        }
        realtimeHint.setVisible (realtimeToggle.isVisible()); // (hidden with it: a clip's render, the Master export)
        area.removeFromBottom (6);
        if (naming) // issue #215 (round 190ng): the file name row and the name it gives, above the Mix switches
        {
            auto block = area.removeFromBottom (namingHeight);
            block.removeFromTop (6);
            auto row = block.removeFromTop (26);
            nameLabel.setBounds (row.removeFromLeft (theme::labelColumnWidth ({ &nameLabel }, 92, 150)));
            wildcardButton.setBounds (row.removeFromRight (juce::jlimit (96, 160, wildcardButton.getBestWidthForHeight (26))));
            row.removeFromRight (6);
            folderButton.setBounds (row.removeFromRight (juce::jlimit (80, 140, folderButton.getBestWidthForHeight (26))));
            row.removeFromRight (8);
            nameEditor.setBounds (row);
            block.removeFromTop (2);
            namePreview.setBounds (block.removeFromTop (18).withTrimmedLeft (nameLabel.getWidth()));
        }
        columnsBottom = area.getBottom();

        auto left = area.removeFromLeft ((area.getWidth() - 24) / 2);
        area.removeFromLeft (24);
        auto right = area;
        const int labelWidth = theme::labelColumnWidth ({ &rangeLabel, &loopsLabel, &tailLabel, &tailLengthLabel, &leadLabel, &stemsLabel, &depthLabel,
                                                          &bitrateLabel, &compressionLabel, &rateLabel, &channelsLabel, &ditherLabel, &resamplingLabel },
                                                        92, labelColumnLimit()); // (round 190zp-a: was 150 at every Text size)
        constexpr int rowHeight = 26, gap = 7;

        auto row = [&] (juce::Rectangle<int>& column, juce::Label& label, juce::Component& control) {
            auto r = column.removeFromTop (rowHeight);
            label.setBounds (r.removeFromLeft (labelWidth));
            control.setBounds (r);
            column.removeFromTop (gap);
        };

        whatTitle.setBounds (left.removeFromTop (26));
        left.removeFromTop (8);
        row (left, rangeLabel, rangeBox);
        row (left, loopsLabel, loopsBox);
        row (left, tailLabel, tailBox);
        row (left, tailLengthLabel, tailLengthBox);
        row (left, leadLabel, leadBox); // (issue #508)
        if (masterMode)
            row (left, masterLabel, masterBox);
        else
            row (left, stemsLabel, stemsBox);
        {
            auto boxes = left.removeFromTop (22).withTrimmedLeft (labelWidth);
            if (stemsCurrent.isVisible()) // (round 190vt: FL's Master and Current side by side)
            {
                stemsMaster.setBounds (boxes.removeFromLeft (juce::jmin (boxes.getWidth() / 2, 140)));
                stemsCurrent.setBounds (boxes.removeFromLeft (140));
            }
            else
                stemsMaster.setBounds (boxes);
        }
        if (sectionsToggle.isVisible())
        {
            left.removeFromTop (2);
            placeSectionsRow (left.removeFromTop (22), labelWidth, sectionsToggle, sectionsPick);
        }
        if (songSectionsToggle.isVisible())
        {
            left.removeFromTop (2);
            placeSectionsRow (left.removeFromTop (22), labelWidth, songSectionsToggle, songSectionsPick);
        }
        if (! onlyTracks.empty())
        {
            left.removeFromTop (gap);
            row (left, tracksLabel, tracksText);
        }

        formatTitle.setBounds (right.removeFromTop (26));
        right.removeFromTop (8);
        formatButtons.setBounds (right.removeFromTop (28));
        right.removeFromTop (4);
        {
            // the format ticks keep the room their names need; a caption too long to sit beside them ("Также
            // сохранить", "Auch speichern") gets its own line above them instead of being cut. Five or six formats
            // (AIFF, M4A: owner decision D5) do not fit beside the caption: the caption has its own line, and the ticks
            // take two rows when one is too narrow for them
            const auto layout = alsoLayout (right.getWidth());
            if (layout.ownLine)
                alsoLabel.setBounds (right.removeFromTop (18));
            auto also = right.removeFromTop (22);
            if (! layout.ownLine) // as before round 165o
                alsoLabel.setBounds (also.removeFromLeft (juce::jmax (juce::jmin (70, also.getWidth() - layout.ticks),
                                                                      juce::jmin (theme::labelColumnWidth ({ &alsoLabel }, 70, 130), also.getWidth() - layout.ticks))));
            const auto count = formatSlots(); // (round 190zz-b: MID after FLAC, as the format row)
            const auto perRow = (count + layout.rows - 1) / layout.rows;
            const auto w = also.getWidth() / perRow;
            for (int i = 0; i < count; ++i)
            {
                if (i > 0 && i % perRow == 0)
                {
                    right.removeFromTop (2);
                    also = right.removeFromTop (22);
                }
                const auto f = formatOfSlot (i);
                (f < 0 ? alsoMidi : alsoToggles[(std::size_t) f]).setBounds (also.removeFromLeft (w));
            }
            if (videoShown) // (issue #579: a line of its own, with what it needs beside it)
            {
                right.removeFromTop (2);
                auto line = right.removeFromTop (22);
                alsoVideo.setBounds (line.removeFromLeft (switchWidth (alsoVideo)));
                if (ffmpegButton.isVisible())
                    ffmpegButton.setBounds (line.removeFromRight (ffmpegButtonWidth()));
                videoNote.setBounds (line);
            }
        }
        right.removeFromTop (gap);
        // the format's own settings: two rows, the others hidden
        using exportopts::Format;
        const auto f = options.format;
        if (f == Format::wav || f == Format::flac || f == Format::aiff)
            row (right, depthLabel, depthBox);
        if (f == Format::mp3)
            row (right, bitrateLabel, mp3Box);
        if (f == Format::ogg)
            row (right, bitrateLabel, oggBox);
        if (f == Format::aac)
            row (right, bitrateLabel, aacBox);
        if (f == Format::flac)
            row (right, compressionLabel, flacLevelBox);
        row (right, rateLabel, rateBox);
        row (right, channelsLabel, channelsBox);
        row (right, ditherLabel, ditherBox);
        row (right, resamplingLabel, resamplingBox); // (round 190zb_c)
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        // a hairline between the two columns
        const auto x = 16 + (getWidth() - 32 - 24) / 2 + 12;
        g.setColour (theme::colour::border);
        const auto top = 22 + (additions ? presetRowHeight : 0);
        g.fillRect (x, top, 1, juce::jmax (0, columnsBottom - top - 8));
        if (additions) // (and one under the presets row; issue #355: it leaves a gap for the "modified" mark)
        {
            const auto y = 12 + 26 + (presetRowHeight - 26) / 2;
            if (modifiedMark.isVisible())
            {
                const auto from = modifiedMark.getX() - 4;
                const auto to = modifiedMark.getX() + 8 + juce::roundToInt (textcache::stringWidth (modifiedMark.getFont(), modifiedMark.getText()));
                g.fillRect (16, y, juce::jmax (0, from - 16), 1);
                g.fillRect (to, y, juce::jmax (0, getWidth() - 16 - to), 1);
            }
            else
                g.fillRect (16, y, getWidth() - 32, 1);
        }
    }

private:
    // ---- discussion #404 (round 193c): which sections become files -----------------------------------------------------
    // the options as they'd be with that split
    exportopts::Options splitBy (bool lane) const
    {
        auto o = options;
        o.sections = ! lane;
        o.songSections = lane;
        return o;
    }
    // the button beside each split: as wide as its longest text; the ticks' names keep their room (they start further left
    // than the boxes above when they need to, both the same)
    int pickWidth() const
    {
        auto most = 0;
        for (const auto lane : { false, true })
            most = juce::jmax (most, (int) exportopts::allSections (engine.getSong(), splitBy (lane)).size());
        const auto eights = juce::String::repeatedString ("8", juce::String (most).length()).getIntValue();
        const auto font = theme::font (theme::type::body);
        return juce::jmax (juce::GlyphArrangement::getStringWidthInt (font, tr ("All")),
                           most > 1 ? juce::GlyphArrangement::getStringWidthInt (font, sectionpicker::buttonText (eights, eights + 1)) : 0) + 22;
    }
    int sectionsWidth() const
    {
        return juce::jmax (sectionsToggle.isVisible() ? switchWidth (sectionsToggle) : 0, songSectionsToggle.isVisible() ? switchWidth (songSectionsToggle) : 0) + 8 + pickWidth();
    }
    void placeSectionsRow (juce::Rectangle<int> r, int labelWidth, juce::ToggleButton& toggle, juce::TextButton& pick)
    {
        r = r.withTrimmedLeft (juce::jlimit (0, labelWidth, r.getWidth() - sectionsWidth()));
        pick.setBounds (r.removeFromRight (pickWidth()));
        r.removeFromRight (8);
        toggle.setBounds (r);
    }

    std::vector<sectionpicker::Row> sectionRows (bool lane) const
    {
        const auto& song = engine.getSong();
        const auto video = videotracks::hasVideo (song);
        const auto time = [&] (double seconds) {
            if (video) // (as the timecode ruler over the video tracks)
                return juce::String (vtime::format (videotrack::timecodeOf (song.video, seconds), song.video.rate));
            const auto tenths = (std::int64_t) std::llround (seconds * 10.0);
            return juce::String (tenths / 600) + ":" + juce::String (tenths / 10 % 60).paddedLeft ('0', 2) + "." + juce::String (tenths % 10);
        };
        std::vector<sectionpicker::Row> rows;
        for (const auto& s : exportopts::allSections (song, splitBy (lane)))
        {
            const auto from = song.secondsForTicks (s.start), to = song.secondsForTicks (s.end);
            const auto tenths = (std::int64_t) std::llround ((to - from) * 10.0);
            rows.push_back ({ lynx::utf8text::toJuce (s.name), time (from),
                              juce::String (tenths / 600) + ":" + juce::String (tenths / 10 % 60).paddedLeft ('0', 2) + "." + juce::String (tenths % 10), s.exported });
        }
        return rows;
    }

    void pickSections (bool lane)
    {
        sectionpicker::open (sectionRows (lane), [lane, safe = juce::Component::SafePointer<ExportPanel> (this)] (std::vector<bool> on) {
            if (safe != nullptr)
                safe->setSectionTicks (lane, on);
        });
    }

    void setSectionTicks (bool lane, const std::vector<bool>& on)
    {
        const auto o = splitBy (lane);
        const auto now = exportopts::allSections (engine.getSong(), o);
        auto same = now.size() == on.size();
        for (std::size_t i = 0; same && i < now.size(); ++i)
            same = now[i].exported == on[i];
        if (! same && now.size() == on.size()) // (nothing to undo when nothing changed)
            engine.editSong (undonames::Action::exportedSections, [&] (Song& song) { exportopts::tickSections (song, o, on); });
        refresh();
        resized();
    }

    // (the notes alone, MID, are one file)
    bool isSectioned() const { return additions && ! realtime && options.midiFile != 1 && exportopts::exportsSections (engine.getSong(), options); }
    // every tick off (they may have been on sections that are gone): there is nothing to export
    bool noSectionTicked() const { return isSectioned() && exportopts::exportSections (engine.getSong(), options).empty(); }

    // the ticked sections' files for a chosen file
    std::vector<juce::File> sectionFiles (const juce::File& file, const juce::String& extension) const
    {
        std::vector<juce::File> files;
        const auto sections = exportopts::allSections (engine.getSong(), options);
        const auto names = exportopts::sectionFileNames (file.getFileNameWithoutExtension().toStdString(), sections);
        for (std::size_t i = 0; i < sections.size(); ++i)
            if (sections[i].exported)
                files.push_back (file.getSiblingFile (lynx::utf8text::toJuce (names[i]) + extension));
        return files;
    }

    // "$section" in the name of a file that is not split (typed in the file dialog, or the last export's): as the File name
    juce::File withoutSection (const juce::File& file) const
    {
        const auto name = file.getFileNameWithoutExtension().toStdString();
        if (isSectioned() || ! exportnaming::hasSectionWildcard (name))
            return file;
        return file.getSiblingFile (lynx::utf8text::toJuce (exportnaming::sanitise (exportnaming::substituteOnly (name, {}, "section"))) + file.getFileExtension());
    }

    // "Also save"'s MID file beside a chosen file: the whole song's notes, one file
    juce::File midiBeside (const juce::File& file) const
    {
        const auto name = exportnaming::substituteOnly (file.getFileNameWithoutExtension().toStdString(), {}, "section");
        return file.getSiblingFile (lynx::utf8text::toJuce (name) + ".mid");
    }

    // how many of the ticked sections show a video clip
    int sectionsWithVideo() const
    {
        const auto& song = engine.getSong();
        const auto each = exportopts::sectionOptions (options);
        auto count = 0;
        for (const auto& s : exportopts::exportSections (song, options))
            count += videoexport::showsVideo (exportopts::makeSectionSong (song, s), each) ? 1 : 0;
        return count;
    }

    // The video's line follows the other choices: why it can't be written now, if so
    void syncVideo()
    {
        if (! videoShown)
            return;
        using namespace exportopts;
        const auto& song = engine.getSong();
        const auto ffmpeg = findFfmpeg().existsAsFile();
        const auto why = ! ffmpeg                                                              ? tr ("Needs FFmpeg")
                         : options.midiFile == 1                                               ? tr ("Not with MIDI alone")
                         : realtime                                                            ? tr ("Not in real time")
                         : options.range == Range::pattern                                     ? tr ("Not for a single pattern")
                         : options.stems != Stems::none                                        ? tr ("Not with stems")
                         : ! (isSectioned() ? sectionsWithVideo() > 0 : videoexport::showsVideo (song, options)) ? tr ("No video in this range")
                                                                                               : juce::String();
        // (what is exported makes no sound: the video is written, and the tick says beforehand that it will be silent)
        const auto note = why.isNotEmpty() || videoexport::hasMusic (song, options) ? why : tr ("No sound: no music in this range");
        alsoVideo.setVisible (true);
        alsoVideo.setEnabled (why.isEmpty());
        videoNote.setText (note, juce::dontSendNotification);
        videoNote.setVisible (note.isNotEmpty());
        videoNote.setTooltip (note);
        ffmpegButton.setVisible (! ffmpeg);
    }
    int mixHeight() const { return 26 + 4 + 4 * 24 + 3 * 2 + (realtimeToggle.isVisible() ? 26 : 0); }

    // the two columns' heights (as resized() lays them out), the taller one
    int columnsHeight()
    {
        constexpr int rowHeight = 26, gap = 7;
        const auto leftHeight = 26 + 8 + 5 * (rowHeight + gap) + 22 + (sectionsToggle.isVisible() ? 24 : 0) + (songSectionsToggle.isVisible() ? 24 : 0) + (onlyTracks.empty() ? 0 : gap + rowHeight + gap);
        const auto columnWidth = ((getWidth() > 0 ? getWidth() : naturalWidth()) - 32 - 24) / 2; // (round 190zp-a: was the fixed 620 px)
        const auto layout = alsoLayout (columnWidth);
        // the most rows a format has: FLAC (bit depth, compression) + rate, channels, dither, resampling (round 190zb_c)
        const auto rightHeight = 26 + 8 + 28 + 4 + (layout.ownLine ? 18 : 0) + layout.rows * 22 + (layout.rows - 1) * 2 + (videoShown ? 24 : 0) + gap + 6 * (rowHeight + gap);
        return juce::jmax (leftHeight, rightHeight);
    }

    // "Also save" and its format ticks in a column `width` wide: the caption beside the ticks or on its own line, the
    // ticks in one row or two (each tick needs its box and its name)
    struct AlsoLayout
    {
        bool ownLine = false;
        int rows = 1;
        int ticks = 0; // the width the ticks take in a row beside the caption
    };
    AlsoLayout alsoLayout (int width) const
    {
        AlsoLayout l;
        const auto count = formatSlots(); // (round 190zz-b: and MID)
        int widest = juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), "MID");
        for (int i = 0; i < offeredFormats(); ++i)
            widest = juce::jmax (widest, juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), formatName ((exportopts::Format) i)));
        if (count <= 4) // (as before: four ticks of 54 px; round 190zp: wider when the font needs it, e.g. Windows' "FLAC" at 100 %:
        {               // the tick box, its gap and the name, as the Export window's check measures it)
            l.ticks = count * juce::jmax (54, widest + 28);
            l.ownLine = theme::labelColumnWidth ({ &alsoLabel }, 0, 400) > (width - l.ticks) * 11 / 10; // a slight squeeze is fine
            return l;
        }
        l.ownLine = true;
        const auto each = widest + 28; // the tick box, its gap and 2 px to spare (round 190zp: +24 left Windows' "FLAC" 2 px short)
        l.rows = each * count <= width ? 1 : 2;
        l.ticks = width;
        return l;
    }
    int columnsBottom = 0;
    static constexpr int presetRowHeight = 26 + 14;
    static constexpr int namingHeight = 6 + 26 + 2 + 18 + 4; // (round 190ng: the file name row)
    static constexpr int infoRowHeight = 18; // (round 190wt: the summary's own line)
    // Round 190zg-c (audit K-scaling d811da): the summary reflows: a text longer than the dialog's width (a translation,
    // a larger Text size, the real-time and sections parts) takes a second or third line, and the dialog grows by it,
    // instead of being cut at the fixed 620 px
    int infoLines = 1;
    // (round 190zg-c: the row grows with Text size too: at 150 % the 18 px row cut the summary's own 18 px line)
    int infoHeight() const
    {
        const auto line = juce::roundToInt (std::ceil (infoLabel.getFont().getHeight()));
        return juce::jmax (infoRowHeight, infoLines * line + infoLabel.getBorderSize().getTopAndBottom() + 2);
    }
    void reflowInfo()
    {
        const auto width = (float) ((getWidth() > 0 ? getWidth() : naturalWidth()) - 32 - 2 * infoLabel.getBorderSize().getLeftAndRight());
        juce::GlyphArrangement glyphs;
        glyphs.addJustifiedText (infoLabel.getFont(), infoLabel.getText(), 0.0f, 0.0f, juce::jmax (100.0f, width), juce::Justification::left);
        auto lines = 1;
        for (int i = 1; i < glyphs.getNumGlyphs(); ++i)
            if (glyphs.getGlyph (i).getBaselineY() > glyphs.getGlyph (i - 1).getBaselineY() + 0.5f)
                ++lines;
        lines = juce::jlimit (1, 3, lines);
        // one line stays centred in its row as before; more read from the top
        infoLabel.setJustificationType (lines > 1 ? juce::Justification::topLeft : juce::Justification::centredLeft);
        if (lines == infoLines)
            return;
        infoLines = lines;
        if (getHeight() > 0)
            setSize (getWidth(), wantedHeight());
    }
    int infoLinesForChecks() const noexcept { return infoLines; }
    int wantedHeight() { return 12 + (additions ? presetRowHeight : 0) + columnsHeight() + 6 + (naming ? namingHeight : 0) + mixHeight() + 8 + infoHeight() + 32 + 12; }

    // ---- round 190ap: presets and "same as last time" ------------------------------------------------------------
    void fillPresets (const juce::String& select)
    {
        presetBox.clear (juce::dontSendNotification);
        int id = 1, chosen = 0;
        for (const auto& p : presets)
        {
            const auto name = lynx::utf8text::toJuce (p.name);
            presetBox.addItem (name, id);
            if (name == select)
                chosen = id;
            ++id;
        }
        presetBox.setSelectedId (chosen, juce::dontSendNotification);
        updatePresetButtons();
    }

    const exportopts::Preset* chosenPreset() const
    {
        const auto i = presetBox.getSelectedId() - 1;
        return i >= 0 && i < (int) presets.size() ? &presets[(std::size_t) i] : nullptr;
    }

    // a preset's (or the last export's) choices as this window can take them now: the selection only when there is one
    exportopts::Options fitted (exportopts::Options o) const
    {
        o.master = false;
        if (o.range == exportopts::Range::selection && ! exportopts::hasSelection (engine.getSong()))
            o.range = exportopts::Range::song;
        return withOfferedFormats (o); // (a preset made where M4A exists, opened where it does not: WAV)
    }

    void applyPreset()
    {
        if (const auto* p = chosenPreset())
        {
            options = fitted (p->options);
            realtime = false;
            writeControls();
        }
        updatePresetButtons();
    }

    // issue #355: the window's choices differ from what the chosen preset sets
    bool presetModified() const
    {
        const auto* p = chosenPreset();
        return p != nullptr && ! (fitted (p->options) == options);
    }

    void updatePresetButtons()
    {
        deletePresetButton.setEnabled (chosenPreset() != nullptr);
        renamePresetButton.setEnabled (chosenPreset() != nullptr); // (issue #355)
        // (round 190wt: a long preset name is shortened in the box; its tooltip names it whole)
        const auto what = tr ("Sets every choice of this window as it was when the preset was saved");
        presetBox.setTooltip (presetBox.getText().isNotEmpty() ? presetBox.getText() + "\n" + what : what);
        updatePresetButton.setEnabled (presetModified());
        if (const auto shown = additions && presetModified(); shown != modifiedMark.isVisible())
        {
            modifiedMark.setVisible (shown);
            repaint (0, 12 + 20, getWidth(), presetRowHeight - 14); // (the line under the row leaves the mark its gap)
        }
        const auto target = sameAsLastTarget();
        sameAsLastButton.setEnabled (target != juce::File());
        sameAsLastButton.setTooltip (target != juce::File()
                                         ? tr ("Exports now with the choices of the last export, into the same folder, without asking for the file: {0}", { target.getFullPathName() })
                                         : tr ("Exports again with the choices and the folder of the last export (nothing was exported yet)"));
    }

    void storePresets()
    {
        if (persistent)
            safewrite::replaceWithText (exportPresetsFile(), lynx::utf8text::toJuce (exportopts::presetsToText (presets)));
    }

    void savePreset()
    {
        readControls();
        const auto* chosen = chosenPreset();
        auto* w = new juce::AlertWindow (tr ("Save export preset"), tr ("A name for these export choices (an existing name is replaced)"), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", chosen != nullptr ? lynx::utf8text::toJuce (chosen->name) : juce::String());
        w->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, safe = juce::Component::SafePointer<ExportPanel> (this)] (int result) {
                                if (result != 1 || safe == nullptr)
                                    return;
                                const auto name = exportopts::cleanPresetName (w->getTextEditorContents ("name").toStdString());
                                if (name.empty())
                                    return;
                                safe->presets = exportopts::withPreset (std::move (safe->presets), { name, safe->options });
                                safe->storePresets();
                                safe->fillPresets (lynx::utf8text::toJuce (name));
                            }),
                            true);
    }

    // issue #355 (round 190td): the window's choices into the chosen preset, under its name
    void updatePreset()
    {
        readControls();
        if (const auto* p = chosenPreset())
        {
            const auto name = p->name;
            presets = exportopts::withPreset (std::move (presets), { name, options });
            storePresets();
            fillPresets (lynx::utf8text::toJuce (name));
        }
    }

    // issue #355: a new name for the chosen preset (a preset that already has that name is replaced, as Save as does)
    void renamePreset()
    {
        const auto* chosen = chosenPreset();
        if (chosen == nullptr)
            return;
        const auto old = chosen->name;
        auto* w = new juce::AlertWindow (tr ("Rename the preset"), {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", lynx::utf8text::toJuce (old));
        w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, old, safe = juce::Component::SafePointer<ExportPanel> (this)] (int result) {
                                if (result == 1 && safe != nullptr)
                                    safe->renamePresetTo (old, w->getTextEditorContents ("name"));
                            }),
                            true);
    }

public:
    void renamePresetTo (const std::string& old, const juce::String& typed)
    {
        const auto keptOptions = options; // (the window's choices stay as they are, modified or not)
        const auto name = exportopts::cleanPresetName (typed.toStdString());
        if (name.empty())
            return;
        presets = exportopts::withPresetRenamed (std::move (presets), old, name);
        storePresets();
        fillPresets (lynx::utf8text::toJuce (name));
        options = keptOptions;
        updatePresetButtons();
    }
    // tests (issue #355): the presets and the chosen one
    void setPresetsForCheck (std::vector<exportopts::Preset> list, const juce::String& chosen)
    {
        presets = std::move (list);
        fillPresets (chosen);
        applyPreset();
    }
    const std::vector<exportopts::Preset>& presetsForCheck() const noexcept { return presets; }
    juce::String chosenPresetForCheck() const { return presetBox.getText(); }
    bool modifiedShownForCheck() const { return modifiedMark.isVisible(); }
    bool updateEnabledForCheck() const { return updatePresetButton.isEnabled(); }
    void updatePresetForCheck() { updatePreset(); }
    void setNormalizeForCheck (bool on)
    {
        normalizeToggle.setToggleState (on, juce::dontSendNotification);
        readControls();
    }
    exportopts::Options optionsForCheck() const { return options; }

private:
    void deletePreset()
    {
        if (const auto* p = chosenPreset())
        {
            const auto name = p->name;
            presets = exportopts::withoutPreset (std::move (presets), name);
            storePresets();
            fillPresets ({});
        }
    }

    // where "Same as last time" writes: the last export's folder, this project's name, the last format
    juce::File sameAsLastTarget() const
    {
        const auto path = exportopts::sameAsLastFile (lastExport, suggestedName.toStdString());
        if (path.empty())
            return {};
        const juce::File file (lynx::utf8text::toJuce (path));
        return snapshotLast || file.getParentDirectory().isDirectory() ? file : juce::File();
    }

    void exportSameAsLast()
    {
        const auto last = sameAsLastTarget();
        if (last == juce::File())
            return;
        options = fitted (lastExport.options);
        realtime = false;
        writeControls();
        presetBox.setSelectedId (0, juce::dontSendNotification);
        if (noSectionTicked()) // (the window says so)
            return;
        const auto file = withoutSection (last);
        askThen (tr ("Same as last time"), replacedBy (file), [file] (ExportPanel& panel) {
            panel.rememberChoices();
            panel.startExport (file);
        });
    }

    void close()
    {
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    static int indexOf (const std::vector<int>& list, int value)
    {
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(std::size_t) i] == value)
                return i;
        return 0;
    }

    void writeControls()
    {
        using namespace exportopts;
        const auto n = juce::dontSendNotification;
        rangeBox.setSelectedItemIndex ((int) options.range, n);
        loopsBox.setSelectedItemIndex (options.loops - 1, n);
        tailBox.setSelectedItemIndex ((int) options.tail, n);
        const double tails[] = { 3.0, 6.0, 12.0, 30.0 };
        int tailIndex = 0;
        for (int i = 0; i < 4; ++i)
            if (std::abs (tails[i] - options.maxTailSeconds) < std::abs (tails[tailIndex] - options.maxTailSeconds))
                tailIndex = i;
        tailLengthBox.setSelectedItemIndex (tailIndex, n);
        {
            int leadIndex = 0; // (issue #508: the nearest choice)
            for (int i = 0; i < (int) std::size (leadChoices); ++i)
                if (std::abs (leadChoices[i] - options.leadSeconds) < std::abs (leadChoices[leadIndex] - options.leadSeconds))
                    leadIndex = i;
            leadBox.setSelectedItemIndex (leadIndex, n);
        }
        stemsBox.setSelectedItemIndex ((int) options.stems, n);
        if (masterMode)
        {
            int best = (int) -mastering::targets().front();
            for (auto t : mastering::targets())
                if (std::abs (t - options.masterLufs) < std::abs (-(double) best - options.masterLufs))
                    best = (int) -t;
            masterBox.setSelectedId (best, n);
        }
        stemsMaster.setToggleState (options.stemsIncludeMaster, n);
        stemsCurrent.setToggleState (options.stemsIncludeCurrent, n);
        sectionsToggle.setToggleState (options.sections, n);
        songSectionsToggle.setToggleState (options.songSections, n);
        formatButtons.setSelected (options.midiFile == 1 ? midSlot : slotOfFormat (options.format)); // (round 190zz-b)
        depthBox.setSelectedItemIndex (options.format == Format::flac   ? (options.flacBits == 16 ? 0 : 1)
                                       : options.format == Format::aiff ? (options.aiffBits == 16 ? 0 : 1)
                                                                        : (options.wavBits == 16 ? 0 : options.wavBits == 24 ? 1 : 2),
                                       n);
        mp3Box.setSelectedItemIndex (options.mp3Vbr >= 0 ? (int) mp3Bitrates().size() + options.mp3Vbr : indexOf (mp3Bitrates(), options.mp3Kbps), n); // (VBR: round 190yw)
        oggBox.setSelectedItemIndex (indexOf (oggBitrates(), options.oggKbps), n);
        aacBox.setSelectedItemIndex (indexOf (aacBitrates(), options.aacKbps), n);
        flacLevelBox.setSelectedItemIndex (options.flacLevel, n);
        int rate = 0;
        for (int i = 0; i < (int) sampleRates().size(); ++i)
            if (sampleRates()[(std::size_t) i] == options.sampleRate)
                rate = i;
        rateBox.setSelectedItemIndex (rate, n);
        channelsBox.setSelectedItemIndex ((int) options.channels, n);
        ditherBox.setSelectedItemIndex ((int) options.dither, n);
        resamplingBox.setSelectedId (options.resampling, n);
        normalizeToggle.setToggleState (options.normalize, n);
        masterFxToggle.setToggleState (options.masterEffects, n);
        insertFxToggle.setToggleState (options.insertEffects, n);
        trimToggle.setToggleState (options.trimPdc, n);
        hqToggle.setToggleState (options.hqAllPlugins, n);
        warmUpToggle.setToggleState (options.pluginWarmUp, n);
        showToggle.setToggleState (options.showWhenDone, n);
        polyToggle.setToggleState (options.disableMaxPolyphony, n);
        realtimeToggle.setToggleState (realtime, n);
        tempoToggle.setToggleState (options.saveTempo, n);
        loopMarkersToggle.setToggleState (options.loopMarkers, n);
        playlistMarkersToggle.setToggleState (options.playlistMarkers, n);
        for (int i = 0; i < exportopts::formatCount; ++i)
            alsoToggles[(std::size_t) i].setToggleState ((i == (int) options.format && options.midiFile != 1) || (options.moreFormats & (1u << i)) != 0, n);
        alsoMidi.setToggleState (options.midiFile != 0, n); // (round 190zz-b)
        alsoVideo.setToggleState (options.withVideo, n); // (issue #579)
        nameEditor.setText (lynx::utf8text::toJuce (options.nameTemplate), n);
        refresh();
        refreshName();
    }

    // ---- issue #215 (round 190ng): the file name's wildcards ----------------------------------------------------------
    // the folder the file dialog opens in (and where $take looks)
    juce::File exportFolder() const
    {
        if (! onlyTracks.empty()) // (round 190ri: FL renders mixer tracks into the recordings folder)
            return trackFolder != juce::File() ? trackFolder : engine.getRecordingFolder();
        return lastFolder.isDirectory() ? lastFolder
               : suggestedFolder.isDirectory() ? suggestedFolder
                                               : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    }

    // `format`: whose values the wildcards that depend on the format get ($bitdepth, $format; issue #483, round 191m:
    // each ticked format its own); −1 = the format the window shows
    exportnaming::Context namingContext (int format = -1) const
    {
        using namespace exportopts;
        const auto fmt = format >= 0 && format < formatCount ? (Format) format : options.format;
        const auto& song = engine.getSong();
        exportnaming::Context c;
        c.project = suggestedName.toStdString();
        if (! onlyTracks.empty() && engine.getRecordingStem().isNotEmpty())
            c.project = engine.getRecordingStem().toStdString();
        const auto now = nowForNaming != juce::Time() ? nowForNaming : juce::Time::getCurrentTime();
        c.year = now.getYear();
        c.month = now.getMonth() + 1;
        c.day = now.getDayOfMonth();
        c.hour = now.getHours();
        c.minute = now.getMinutes();
        c.second = now.getSeconds();
        c.bpm = song.bpm;
        if (const auto key = projectkey::get (song))
        {
            const auto scale = projectkey::shortScaleName (key->flScale);
            c.key = projectkey::rootName (key->root) + (scale.empty() ? std::string() : " " + scale);
        }
        c.sampleRate = (int) options.sampleRate;
        switch (fmt)
        {
            case Format::wav: c.bitDepth = std::to_string (options.wavBits) + "bit"; break;
            case Format::flac: c.bitDepth = std::to_string (options.flacBits) + "bit"; break;
            case Format::aiff: c.bitDepth = std::to_string (options.aiffBits) + "bit"; break;
            case Format::mp3: c.bitDepth = options.mp3Vbr >= 0 ? "V" + std::to_string (options.mp3Vbr) : std::to_string (options.mp3Kbps) + "kbps"; break; // (round 190yw: VBR "V2")
            case Format::ogg: c.bitDepth = std::to_string (options.oggKbps) + "kbps"; break;
            case Format::aac: c.bitDepth = std::to_string (options.aacKbps) + "kbps"; break;
            default: break;
        }
        c.format = formatName (fmt);
        if (song.currentPattern >= 0 && song.currentPattern < (int) song.patterns.size())
            c.pattern = song.patterns[(std::size_t) song.currentPattern].name;
        const auto folder = exportFolder();
        const auto ext = juce::String (fileExtension (options)); // (round 190zz-b: .mid for MID alone)
        if (isSectioned()) // (round 193c: a take is taken when one of its sections' files is there)
            c.exists = [this, folder, ext] (const std::string& name) {
                const auto files = sectionFiles (folder.getChildFile (lynx::utf8text::toJuce (name) + ext), ext);
                return std::any_of (files.begin(), files.end(), [] (const juce::File& f) { return f.exists(); });
            };
        else
            c.exists = [folder, ext] (const std::string& name) { return folder.getChildFile (lynx::utf8text::toJuce (name) + ext).exists(); };
        return c;
    }

    // Issue #483 (round 191m, yannikthegenius: WAV and MP3 rendered together both had "24bit" in their names): with
    // several formats ticked, each fills the wildcards that depend on the format with its own values; `o` gets what
    // changes from the main file's name to each other format's (Options::formatRenames; the Exporter applies it)
    void addFormatRenames (exportopts::Options& o) const
    {
        o.formatRenames.clear();
        if (o.moreFormats == 0 || ! exportnaming::hasFormatWildcard (o.nameTemplate))
            return;
        const auto stems = o.stems != exportopts::Stems::none, sections = isSectioned();
        const auto main = namingContext();
        const auto take = exportnaming::takeOf (o.nameTemplate, main, stems, sections);
        const auto mainName = exportnaming::resolveAt (o.nameTemplate, main, stems, take, sections);
        o.formatRenames.resize ((std::size_t) exportopts::formatCount);
        for (const auto f : exportopts::formatsOf (o))
            if (f != o.format)
            {
                const auto r = exportnaming::formatRename (mainName, exportnaming::resolveAt (o.nameTemplate, namingContext ((int) f), stems, take, sections));
                o.formatRenames[(std::size_t) f] = { r.from, r.to };
            }
    }

    // the name the template gives (without extension); with stems, "$track" stays for each stem's file, with one file per
    // section "$section" for each section's
    juce::String resolvedName() const
    {
        const auto stems = options.stems != exportopts::Stems::none;
        return lynx::utf8text::toJuce (exportnaming::resolve (options.nameTemplate, namingContext(), stems, isSectioned()));
    }

    // Round 190qp (#215 follow-up: "/BOUNCE/..." still opened the file manager): a file name with a folder part names the
    // folder and the file, so Export... writes there at once (a file already there: asked once, as Same as last time).
    // A plain name keeps FL's order: the file dialog, opening in the export folder. (Not for track renders straight to
    // their "Record to" files, nor the demo takes: chooseFile handles those first.)
    // Round 190qo's LYNX extra "Export to the File name's folder without asking" (issue #215, off by default) does the same
    // for every name (rollup 0.1.32 step 2: one path for both).
    bool writesWithoutDialog() const
    {
        if (! onlyTracks.empty())
            return true;
        return naming && (exportnaming::hasFolders (options.nameTemplate) || (saveextras::exportNoDialog() && exportFolder().isDirectory()));
    }
    juce::File directTarget() const { return exportFolder().getChildFile (resolvedName() + juce::String (exportopts::fileExtension (options))); }

    void chooseExportFolder()
    {
        folderChooser = lynx::ui::makeFileChooser (tr ("Select the folder where output should be rendered..."), exportFolder(), {});
        lynx::ui::launchChooser (folderChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                 [safe = juce::Component::SafePointer<ExportPanel> (this)] (const juce::FileChooser& fc) {
                                     if (safe == nullptr)
                                         return;
                                     if (const auto dir = fc.getResult(); dir.isDirectory())
                                         safe->setExportFolder (dir);
                                 });
    }

public:
    void setExportFolder (const juce::File& dir)
    {
        (onlyTracks.empty() ? lastFolder : trackFolder) = dir;
        refreshName();
    }
    bool writesWithoutDialogForCheck() { readControls(); return writesWithoutDialog(); }
    void clickExportForCheck() { chooseFile(); }
    juce::File directTargetForCheck() const { return directTarget(); }
    juce::File exportFolderForCheck() const { return exportFolder(); }
    // round 190zz-b: the MID box
    void clickFormatSlotForCheck (int slot)
    {
        formatButtons.setSelected (slot);
        readControls();
    }
    void setAlsoMidiForCheck (bool on)
    {
        alsoMidi.setToggleState (on, juce::dontSendNotification);
        readControls();
    }
    // issue #579 (round 193c): the video's line with these choices: "-" = not there, else [x] or [ ], (off) when it can't be
    // ticked, what stands beside it and (Get FFmpeg) with that button
    juce::String videoLineForCheck (const exportopts::Options& o, bool inRealTime = false)
    {
        options = o;
        realtime = inRealTime;
        writeControls();
        if (! alsoVideo.isVisible())
            return "-";
        resized();
        if (videoNote.isVisible() && juce::GlyphArrangement::getStringWidth (videoNote.getLookAndFeel().getLabelFont (videoNote), videoNote.getText()) > (float) (videoNote.getWidth() - videoNote.getBorderSize().getLeftAndRight()) + 0.5f)
            return "the text beside the tick is cut: " + videoNote.getText();
        return juce::String (alsoVideo.getToggleState() ? "[x]" : "[ ]") + (alsoVideo.isEnabled() ? "" : " (off)")
               + (videoNote.isVisible() ? " " + videoNote.getText() : juce::String()) + (ffmpegButton.isVisible() ? " (Get FFmpeg)" : "");
    }
    void clickVideoForCheck (bool on)
    {
        alsoVideo.setToggleState (on, juce::dontSendNotification);
        readControls();
    }
    // the video's line ticked, and what the Export button does once the file is chosen
    void exportWithVideoForCheck (const exportopts::Options& o, const juce::File& file)
    {
        options = o;
        writeControls();
        clickVideoForCheck (true);
        exportTo (file, {}, file);
    }
    void exportForCheck (const exportopts::Options& o, const juce::File& file, const juce::File& asked, bool withVideo = false)
    {
        options = o;
        writeControls();
        clickVideoForCheck (withVideo);
        options.moreFormats = o.moreFormats; // (whatever this system offers)
        exportTo (file, {}, asked);
    }
    // discussion #404: the sections' ticks set as the list's OK does; what the window then says: the button beside the split,
    // the files' names, the warning, or "cut: ..." when a text has no room
    void setSectionsForCheck (const exportopts::Options& o, bool lane, const std::vector<bool>& on)
    {
        options = o;
        writeControls();
        if (! on.empty())
            setSectionTicks (lane, on);
    }
    std::vector<sectionpicker::Row> sectionRowsForCheck (bool lane) const { return sectionRows (lane); }
    juce::String sectionsLineForCheck (bool lane)
    {
        auto& toggle = lane ? songSectionsToggle : sectionsToggle;
        auto& pick = lane ? songSectionsPick : sectionsPick;
        if (! toggle.isVisible() || ! pick.isVisible())
            return "-";
        if (toggle.getWidth() < switchWidth (toggle))
            return "cut: " + toggle.getButtonText();
        if (juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::body), pick.getButtonText()) + 16 > pick.getWidth())
            return "cut: " + pick.getButtonText();
        return pick.getButtonText() + (pick.isEnabled() ? "" : " (off)") + " | " + namePreview.getText() + (exportButton.isEnabled() ? "" : " | " + warningLabel.getText());
    }
    static std::vector<juce::File> usedByProjectForCheck (const Song& song) { return usedByProject (song); }
    bool audioSettingsEnabledForCheck() const { return depthBox.isEnabled() || ditherBox.isEnabled() || rateBox.isEnabled(); }
    bool alsoMidiEnabledForCheck() const { return alsoMidi.isEnabled(); }
    juce::String summaryForCheck() const { return infoLabel.getText(); }
    // the Export button's path without the system dialog: true when it wrote / would write without asking (the file is
    // `*started`); false when it would open the file dialog
    std::function<void (const juce::File&)> startExportForCheck;
    static juce::File baseFolderAfterForCheck() { return lastFolder; }

private:
    void refreshName()
    {
        if (! naming)
            return;
        const auto ext = juce::String (exportopts::fileExtension (options)); // (round 190zz-b)
        // round 190qp: with folders in the name Export... writes straight there, so the line shows the whole path
        auto text = tr ("File:") + " " + (writesWithoutDialog() ? directTarget().getFullPathName() : resolvedName() + ext);
        // (round 193c, #404: the sections' files; with stems the first section's)
        const auto sections = isSectioned() ? sectionFiles (directTarget(), ext) : std::vector<juce::File>();
        if (! sections.empty() && options.stems == exportopts::Stems::none)
        {
            juce::StringArray names;
            for (const auto& f : sections)
                names.add (f.getFileName());
            const auto folder = writesWithoutDialog() ? sections.front().getParentDirectory().getFullPathName() + juce::File::getSeparatorString() : juce::String();
            text = tr ("Files:") + " " + folder + names.joinIntoString (", ");
        }
        if (options.stems != exportopts::Stems::none)
        {
            const auto base = sections.empty() ? resolvedName().toStdString() : sections.front().getFileNameWithoutExtension().toStdString();
            const auto example = lynx::utf8text::toJuce (exportopts::stemFileName (base, 1, "Kick", exportopts::extension (options.format)));
            text = tr ("Stems:") + " " + example + ", ...";
            if (writesWithoutDialog())
                text = tr ("Stems:") + " " + exportFolder().getChildFile (example).getFullPathName() + ", ...";
        }
        namePreview.setText (text, juce::dontSendNotification);
        namePreview.setTooltip (text);
        folderButton.setTooltip (tr ("The folder the export goes to: {0}. With a folder in the file name (a /), Export... writes there without asking for the file",
                                     { exportFolder().getFullPathName() }));
    }

    void showWildcards()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (tr ("Wildcards"));
        int id = 1;
        for (const auto& w : exportnaming::wildcards)
        {
            const auto token = juce::String (std::string (w.token));
            menu.addItem (id++, token + "   " + tr (juce::String (std::string (w.meaning))));
        }
        // issue #215 (round 190qo, LYNX extra): Export... without the file dialog
        menu.addSeparator();
        menu.addItem (tr ("Export to the File name's folder without asking"), true, saveextras::exportNoDialog(), [safe = juce::Component::SafePointer<ExportPanel> (this)] {
            workflowextras::setExtra ("export.noDialog", ! saveextras::exportNoDialog());
            if (safe != nullptr)
                safe->refreshName();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&wildcardButton), [safe = juce::Component::SafePointer<ExportPanel> (this)] (int chosen) {
            if (safe != nullptr && chosen > 0 && chosen <= (int) std::size (exportnaming::wildcards))
                safe->insertWildcard (juce::String (std::string (exportnaming::wildcards[(std::size_t) chosen - 1].token)));
        });
    }

public:
    void insertWildcard (const juce::String& token)
    {
        nameEditor.insertTextAtCaret (token);
        options.nameTemplate = nameEditor.getText().toStdString();
        refreshName();
    }
    // --issues190ngshot: the template typed, a fixed time, the name shown
    void setNameTemplateForSnapshot (const juce::String& templ, juce::Time now)
    {
        nowForNaming = now;
        nameEditor.setText (templ, juce::sendNotification);
        options.nameTemplate = templ.toStdString();
        refreshName();
    }
    juce::String namePreviewForSnapshot() const { return namePreview.getText(); }
    juce::String resolvedNameForSnapshot() const { return resolvedName(); }
    juce::Component& wildcardButtonForSnapshot() { return wildcardButton; }

private:

    void readControls()
    {
        using namespace exportopts;
        const auto previousFormat = options.format;
        const auto previousMidi = options.midiFile; // (round 190zz-b)
        options.range = (Range) juce::jmax (0, rangeBox.getSelectedItemIndex());
        options.loops = loopsBox.getSelectedItemIndex() + 1;
        options.tail = (TailMode) juce::jmax (0, tailBox.getSelectedItemIndex());
        const double tails[] = { 3.0, 6.0, 12.0, 30.0 };
        options.maxTailSeconds = tails[juce::jlimit (0, 3, tailLengthBox.getSelectedItemIndex())];
        options.leadSeconds = leadChoices[juce::jlimit (0, (int) std::size (leadChoices) - 1, leadBox.getSelectedItemIndex())]; // (issue #508)
        options.stems = (Stems) juce::jmax (0, stemsBox.getSelectedItemIndex());
        options.stemsIncludeMaster = stemsMaster.getToggleState();
        options.stemsIncludeCurrent = stemsCurrent.isVisible() && stemsCurrent.getToggleState(); // (round 190vt)
        options.sections = additions && sectionsToggle.getToggleState();
        options.songSections = songSectionsShown && songSectionsToggle.getToggleState(); // (round 190ol)
        if (naming) // (round 190ng)
            options.nameTemplate = nameEditor.getText().toStdString();
        // round 190zz-b: the MID button = the notes alone (the audio format stays for next time); the MID tick beside an
        // audio format = a .mid as well (the main MID's tick was only shown ticked)
        if (const auto slot = formatButtons.getSelected(); slot == midSlot && midiOffered)
            options.midiFile = 1;
        else
        {
            options.format = (Format) juce::jmax (0, formatOfSlot (slot));
            options.midiFile = midiOffered && previousMidi != 1 && alsoMidi.getToggleState() ? 2 : 0;
        }
        if (options.format == previousFormat)
        {
            const auto depth = depthBox.getSelectedItemIndex();
            if (options.format == Format::flac)
                options.flacBits = depth == 0 ? 16 : 24;
            else if (options.format == Format::aiff)
                options.aiffBits = depth == 0 ? 16 : 24;
            else if (options.format == Format::wav)
                options.wavBits = depth == 0 ? 16 : depth == 1 ? 24 : 32;
        }
        {
            // round 190yw: the items after the constant bitrates are VBR quality 0..9 (the constant bitrate stays as it was)
            const auto item = mp3Box.getSelectedItemIndex(), cbrCount = (int) mp3Bitrates().size();
            options.mp3Vbr = item >= cbrCount ? juce::jlimit (0, 9, item - cbrCount) : -1;
            if (item < cbrCount)
                options.mp3Kbps = mp3Bitrates()[(std::size_t) juce::jlimit (0, cbrCount - 1, item)];
        }
        options.oggKbps = oggBitrates()[(std::size_t) juce::jlimit (0, (int) oggBitrates().size() - 1, oggBox.getSelectedItemIndex())];
        options.aacKbps = aacBitrates()[(std::size_t) juce::jlimit (0, (int) aacBitrates().size() - 1, aacBox.getSelectedItemIndex())];
        options.flacLevel = juce::jlimit (0, 8, flacLevelBox.getSelectedItemIndex());
        if (! realtime) // (real time shows the device's rate)
            options.sampleRate = sampleRates()[(std::size_t) juce::jlimit (0, (int) sampleRates().size() - 1, rateBox.getSelectedItemIndex())];
        options.channels = (Channels) juce::jmax (0, channelsBox.getSelectedItemIndex());
        options.dither = (DitherMode) juce::jmax (0, ditherBox.getSelectedItemIndex());
        options.normalize = normalizeToggle.getToggleState() && ! masterMode;
        if (masterMode)
        {
            options.master = true;
            options.stems = Stems::none;
        }
        options.trimPdc = trimToggle.getToggleState();
        options.showWhenDone = showToggle.getToggleState();
        options.saveTempo = tempoToggle.getToggleState();
        options.loopMarkers = loopMarkersToggle.getToggleState();
        options.playlistMarkers = playlistMarkersToggle.getToggleState();
        if (! realtime) // (while real time is ticked these show what it uses: the offline choices stay as they were)
        {
            options.masterEffects = masterFxToggle.getToggleState();
            options.insertEffects = insertFxToggle.getToggleState();
            options.hqAllPlugins = hqToggle.getToggleState();
            options.pluginWarmUp = warmUpToggle.getToggleState();
            options.disableMaxPolyphony = polyToggle.getToggleState();
            if (resamplingBox.getSelectedId() > 0)
                options.resampling = resamplingBox.getSelectedId();
        }
        realtime = realtimeToggle.isVisible() && realtimeToggle.getToggleState();
        if (videoShown) // (a project without a video leaves the choice as it was)
            options.withVideo = alsoVideo.getToggleState();
        options.moreFormats = 0;
        for (int i = 0; i < offeredFormats(); ++i) // (the previous main format's box was only shown ticked)
            if ((i != (int) previousFormat || previousMidi == 1) && alsoToggles[(std::size_t) i].getToggleState() && options.midiFile != 1)
                options.moreFormats |= 1u << i;
        options = clamped (options); // (the main format is not "more")
        // (round 190ap: the preset's name stayed only while the choices were still the preset's; issue #355, round 190td:
        // it stays, with the "modified" mark, so Update can keep the change)
        updatePresetButtons();

        if (options.format != previousFormat || (options.midiFile == 1) != (previousMidi == 1))
            writeControls(); // the bit depth list changes with the format
        else
            refresh();
    }

    void refresh()
    {
        using namespace exportopts;
        refreshName(); // (round 190ng: the name follows the format, rate, stems...)
        // the depth list: FLAC and AIFF have no float
        depthBox.setItemEnabled (3, options.format == Format::wav);
        // round 192f (discussion #577): 352.8 / 384 kHz are for lossless files (clamped() has halved the rate already
        // when a lossy one was ticked)
        for (int i = 0; i < (int) sampleRates().size(); ++i)
        {
            rateBox.setItemEnabled (i + 1, carriesRate (options, sampleRates()[(std::size_t) i]));
            if (! realtime && sampleRates()[(std::size_t) i] == options.sampleRate && rateBox.getSelectedItemIndex() != i)
                rateBox.setSelectedItemIndex (i, juce::dontSendNotification);
        }
        tailLengthBox.setEnabled (options.tail != TailMode::cut);
        stemsMaster.setEnabled (options.stems != Stems::none);
        const auto& songNow = clip != nullptr ? clip->song : engine.getSong();
        // round 190ap: split by the Playlist markers (the song range only; each section plays once)
        const auto sectionList = additions ? markerSections (songNow) : std::vector<Section>();
        const auto sectioned = additions && ! realtime && exportsSections (songNow, options);
        const auto pickText = [] (const std::vector<Section>& all) {
            return sectionpicker::buttonText ((int) std::count_if (all.begin(), all.end(), [] (const Section& s) { return s.exported; }), (int) all.size());
        };
        sectionsPick.setButtonText (pickText (sectionList));
        sectionsPick.setEnabled (sectioned && ! options.songSections);
        sectionsToggle.setEnabled (additions && ! realtime && options.range == Range::song && ! sectionList.empty());
        {
            juce::StringArray names;
            for (const auto& section : sectionList)
                names.add (lynx::utf8text::toJuce (section.name));
            sectionsToggle.setTooltip (sectionList.empty() ? tr ("The song is cut at its Playlist markers and each section becomes a file named after its marker. This song has no markers yet")
                                                           : tr ("The song is cut at its Playlist markers and each section becomes a file named after its marker; with stems, each section gets its stems. Sections: {0}",
                                                                 { names.joinIntoString (", ") }));
        }
        if (songSectionsShown) // (round 190ol)
        {
            const auto lane = laneSections (songNow);
            songSectionsToggle.setEnabled (! realtime && options.range == Range::song && ! lane.empty());
            songSectionsPick.setButtonText (pickText (lane));
            songSectionsPick.setEnabled (sectioned && options.songSections);
            juce::StringArray names;
            for (const auto& section : lane)
                names.add (lynx::utf8text::toJuce (section.name));
            songSectionsToggle.setTooltip (tr ("The song is cut at the sections of its Sections lane and each section becomes a file named after it; with stems, each section gets its stems. Sections: {0}",
                                               { names.joinIntoString (", ") }));
        }
        updatePresetButtons();
        loopsBox.setEnabled (! realtime && clip == nullptr && ! sectioned);
        // a real-time bounce (round 165c): the device's rate, the song or the selection once, the Master's effects, the
        // playback quality, no stems — the controls it doesn't use are off
        for (auto* c : std::initializer_list<juce::Component*> { &rateBox, &stemsBox, &masterFxToggle, &insertFxToggle, &hqToggle, &polyToggle, &warmUpToggle,
                                                                 &resamplingBox, &resamplingLabel })
            c->setEnabled (! realtime);
        stemsBox.setEnabled (! realtime && onlyTracks.empty() && clip == nullptr); // a list of tracks locks the stem choice
        rangeBox.setItemEnabled (2, ! realtime);
        {
            // the boxes show what the export will use: real time = the Master's effects, the playback quality
            const auto used = realtime ? ExportJob::realtimeOptions (options, engine.getTransport().sampleRate.load()) : options;
            masterFxToggle.setToggleState (used.masterEffects, juce::dontSendNotification);
            insertFxToggle.setToggleState (used.insertEffects, juce::dontSendNotification);
            hqToggle.setToggleState (used.hqAllPlugins, juce::dontSendNotification);
            warmUpToggle.setToggleState (used.pluginWarmUp, juce::dontSendNotification);
            polyToggle.setToggleState (used.disableMaxPolyphony, juce::dontSendNotification);
            for (int i = 0; i < (int) sampleRates().size(); ++i)
                if (sampleRates()[(std::size_t) i] == used.sampleRate)
                    rateBox.setSelectedItemIndex (i, juce::dontSendNotification);
        }
        stemsMaster.setEnabled (! realtime && options.stems != Stems::none && clip == nullptr);
        // (round 190vt: FL's Current box splits mixer tracks only; greyed without a Current track in the Mixer)
        stemsCurrent.setEnabled (! realtime && options.stems == Stems::mixerTracks && clip == nullptr && mixerops::currentTrack (engine.getSong()) > 0);
        normalizeToggle.setEnabled (! masterMode); // (the mastering sets the level)
        const auto midiAlone = options.midiFile == 1; // (round 190zz-b: FL greys the audio formats' settings and Dithering)
        const auto ditherable = ! midiAlone && ((options.format == Format::wav && options.wavBits != 32) || options.format == Format::flac || options.format == Format::aiff);
        ditherBox.setEnabled (ditherable);
        ditherLabel.setEnabled (ditherable);
        const auto f = options.format;
        for (int i = 0; i < offeredFormats(); ++i)
            alsoToggles[(std::size_t) i].setEnabled (i != (int) f && clip == nullptr && ! midiAlone);
        alsoMidi.setEnabled (midiOffered && ! midiAlone);
        syncVideo();
        for (auto* c : std::initializer_list<juce::Component*> { &depthLabel, &depthBox, &bitrateLabel, &mp3Box, &oggBox, &aacBox, &compressionLabel, &flacLevelBox })
            c->setEnabled (! midiAlone);
        if (midiAlone)
            rateBox.setEnabled (false);
        // (WAV only: FL writes them into WAV files)
        const auto wav = ! midiAlone && (f == Format::wav || (options.moreFormats & (1u << (int) Format::wav)) != 0);
        for (auto* t : { &tempoToggle, &loopMarkersToggle, &playlistMarkersToggle })
            t->setEnabled (wav);
        depthLabel.setVisible (f == Format::wav || f == Format::flac || f == Format::aiff);
        depthBox.setVisible (f == Format::wav || f == Format::flac || f == Format::aiff);
        bitrateLabel.setVisible (f == Format::mp3 || f == Format::ogg || f == Format::aac);
        mp3Box.setVisible (f == Format::mp3);
        oggBox.setVisible (f == Format::ogg);
        aacBox.setVisible (f == Format::aac);
        compressionLabel.setVisible (f == Format::flac);
        flacLevelBox.setVisible (f == Format::flac);

        const auto& song = clip != nullptr ? clip->song : engine.getSong();
        const auto shown = realtime ? ExportJob::realtimeOptions (options, engine.getTransport().sampleRate.load()) : options;
        const auto seconds = exportMusicSeconds (song, shown);
        // FL's line: "Length: 144 bars  Total time: 3'57''  Disk space: 38.76 MB" (REA round 134)
        const auto bars = lengthInBars (seconds, song.bpm, song.meter());
        auto info = tr ("Length: {0} bars", { juce::String ((int) std::ceil (bars - 0.01)) }) + "  ·  " // whole bars, as FL
                    + tr ("Total time: {0}", { juce::String (formatDuration (seconds)) });
        if (options.tail == TailMode::leave)
            info << " " << tr ("(+ tail up to {0} s)", { juce::String ((int) options.maxTailSeconds) });
        if (options.leadSeconds > 0.0) // (issue #508)
            info << " " << tr ("(+ {0} s of silence at the start)", { juce::String (options.leadSeconds, options.leadSeconds < 1.0 ? 1 : 0) });
        if (options.format == Format::mp3 && mp3SampleRate (options.sampleRate) != options.sampleRate)
            info << "  ·  " << tr ("MP3 at {0} Hz", { juce::String ((int) mp3SampleRate (options.sampleRate)) });
        if (options.format == Format::aac && aacSampleRate (options.sampleRate) != options.sampleRate && aacSampleRate (options.sampleRate) > 0.0)
            info << "  ·  " << tr ("M4A at {0} Hz", { juce::String ((int) aacSampleRate (options.sampleRate)) });
        if (sectioned)
            info << "  ·  " << tr ("{0} section(s)", { juce::String ((int) exportSections (song, options).size()) }) << "  ·  "
                 << tr ("{0} file(s)", { juce::String (fileCount (song, options, onlyTracks)) });
        else if (options.stems == Stems::mixerTracks)
            info << "  ·  " << tr ("{0} file(s)", { juce::String ((int) stemTracks (song, onlyTracks).size() + (options.stemsIncludeMaster ? 1 : 0)) });
        else if (options.stems == Stems::channels || options.stems == Stems::channelsDry)
            info << "  ·  " << tr ("{0} file(s)", { juce::String ((int) stemChannels (song, options.range).size() + (options.stemsIncludeMaster ? 1 : 0)) });
        if (options.midiFile == 2) // (one for the whole song; the count before it is the audio's)
            info << "  ·  " << tr ("MIDI: {0}", { tr ("{0} file(s)", { "1" }) });
        if (options.stems == Stems::none || realtime)
            info << "  ·  " << tr ("Disk space: {0}", { juce::File::descriptionOfSizeInBytes (estimatedBytes (shown, seconds)) });
        if (videoShown && alsoVideo.isEnabled() && options.withVideo) // (issue #579: the whole song's video goes on to the end of its last clip)
        {
            const auto lead = std::max (0.0, options.leadSeconds);
            if (sectioned) // (#404: one beside each section that shows a video clip)
                info << "  ·  " << tr ("Video: {0}", { tr ("{0} file(s)", { juce::String (sectionsWithVideo()) }) });
            else
                info << "  ·  " << tr ("Video: {0}", { juce::String (formatDuration (videoexport::length (song, options, videoexport::sections (song, options, lead), lead + seconds))) });
        }
        if (realtime)
            info << "  ·  " << tr ("{0} Hz (device)", { juce::String ((int) shown.sampleRate) });
        infoLabel.setText (info, juce::dontSendNotification);
        reflowInfo(); // (round 190zg-c)

        juce::String warning;
        if (! song.mixer.empty() && song.mixer[0].muted)
            warning = tr ("The Master insert is muted: the file will be silent");
        else if (noSectionTicked())
            warning = tr ("No section is ticked: choose at least one");
        else if (options.range == Range::selection && ! hasSelection (song))
            warning = tr ("There is no Playlist selection: the whole song is rendered");
        else if (realtime && engine.getDeviceManager().getCurrentAudioDevice() == nullptr)
            warning = tr ("No audio device is open: a real-time export needs one");
        else if (realtime)
            warning = tr ("Real time ({0}): leave the transport alone while it records",
                          { juce::String (formatDuration (seconds)) });
        else if (const auto folder = exportFolder(); (options.stems == Stems::none || realtime) && folder.isDirectory()
                 && folder.getBytesFreeOnVolume() > 0 && estimatedBytes (shown, seconds) > folder.getBytesFreeOnVolume())
            // round 190ye (ledger C-exportDialog ac0d0c): the estimate is checked against the free space where it goes
            warning = tr ("Not enough free disk space: the file needs about {0}, the drive has {1} free",
                          { juce::File::descriptionOfSizeInBytes (estimatedBytes (shown, seconds)),
                            juce::File::descriptionOfSizeInBytes (folder.getBytesFreeOnVolume()) });
        else if (hwinsert::countActive (song) > 0) // round 164d: outboard gear can't run faster than real time
            warning = tr ("Hardware inserts pass their dry signal in an export (tick \"Render through the hardware in real time\" to keep their return)");
        for (auto* b : { &exportButton, &minimizedButton })
            b->setEnabled (! noSectionTicked());
        warningLabel.setText (warning, juce::dontSendNotification);
        resized();
        repaint();
    }

    // a render to an audio clip (ClipRenderMode): no file dialog, the choices are remembered for the next one
    void renderClip()
    {
        readControls();
        safewrite::replaceWithText (clipRenderSettingsFile(), juce::String (exportopts::toText (options)));
        auto mode = clip;
        const auto o = options;
        close(); // deletes this panel: no `this` after this point
        if (mode->onRender)
            mode->onRender (o);
    }

    // the choices kept for the next time the window opens
    void rememberChoices()
    {
        if (persistent)
        {
            auto kept = options; // (the locked stem choice, the format and the name of a track render are not remembered)
            if (! onlyTracks.empty())
            {
                kept.stems = rememberedStems;
                kept.stemsIncludeMaster = rememberedStemsMaster;
                kept.format = remembered.format;
                kept.moreFormats = remembered.moreFormats;
                kept.nameTemplate = remembered.nameTemplate;
            }
            if (masterMode)
            {
                kept.master = false;
                kept.stems = beforeMaster.stems;
                kept.stemsIncludeMaster = beforeMaster.stemsIncludeMaster;
                kept.normalize = beforeMaster.normalize;
                kept.midiFile = beforeMaster.midiFile; // (round 190zz-b)
            }
            safewrite::replaceWithText (exportSettingsFile(), juce::String (exportopts::toText (kept)));
        }
    }

    void chooseFile()
    {
        readControls();
        if (noSectionTicked()) // (the window says so)
            return;
        rememberChoices();

        const auto o = options;
        const auto extension = juce::String (exportopts::fileExtension (o)); // (round 190zz-b: .mid for MID alone)

        // FL renders the armed tracks straight to their "Record to" files, without a file dialog (round 167a [SHOT s33])
        if (! onlyTracks.empty() && ! realtime && o.stems != exportopts::Stems::none && ! o.stemsIncludeMaster)
        {
            const auto& song = engine.getSong();
            const auto list = exportopts::stemTracks (song, onlyTracks);
            const auto all = ! list.empty() && std::all_of (list.begin(), list.end(), [&song] (int t) {
                return t > 0 && t < (int) song.mixer.size() && juce::File::isAbsolutePath (lynx::utf8text::toJuce (song.mixer[(std::size_t) t].recordTo));
            });
            if (all)
            {
                engine.capturePluginStates();
                const auto base = juce::File (lynx::utf8text::toJuce (song.mixer[(std::size_t) list.front()].recordTo)).withFileExtension (extension);
                base.getParentDirectory().createDirectory();
                askThen (tr ("Export audio"), replacedBy (base, {}, true), [o, base] (ExportPanel& panel) {
                    auto& engineRef = panel.engine;
                    const auto tracks = panel.onlyTracks;
                    const auto after = panel.afterRender;
                    panel.close(); // deletes the panel: not used after this point
                    auto* stems = new StemsThread (engineRef, o, base, tracks, after);
                    stems->liveHold = LiveExportHold::open (engineRef); // (round 190jb: FL renders with the plugins that play)
                    stems->launchThread();
                });
                return;
            }
        }

        // round 190pl (--demo ui.export): a take writes the file its script gave, without the system's file dialog
        if (demo::active())
            if (auto target = demo::takeExportTarget(); target != juce::File())
            {
                target.getParentDirectory().createDirectory();
                startExport (target.hasFileExtension (extension) ? target : target.withFileExtension (extension));
                return;
            }

        auto folder = exportFolder();
        // round 190qp (#215 follow-up): a folder in the file name: written there, no file dialog
        if (writesWithoutDialog())
        {
            const auto target = directTarget();
            askThen (tr ("Export audio"), replacedBy (target), [folder, target] (ExportPanel& panel) {
                if (! panel.onlyTracks.empty())
                    folder.createDirectory(); // (the recordings folder is made with the first recording)
                makeFoldersFor (target, folder);
                panel.startExport (target, folder);
            });
            return;
        }
        // issue #215 (round 190ng): the name the template gives ("$project" = the project's name, as before)
        const auto name = naming ? resolvedName() : suggestedName;
        // issue #215 follow-up (round 190qb): a template with folders ("BOUNCE/$project") makes them inside the export
        // folder, so the file dialog opens there; folders made for a dialog that is cancelled are taken away again
        const auto target = folder.getChildFile (name + extension);
        const auto made = makeFoldersFor (target, folder);
        chooser = lynx::ui::makeFileChooser (tr ("Export audio"), target, "*" + extension);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, extension, made, folder, offered = target.getParentDirectory()] (const juce::FileChooser& fc) {
                                  auto file = fc.getResult();

                                  if (file == juce::File())
                                  {
                                      for (const auto& dir : made) // (innermost first; only while still empty)
                                          if (dir.isDirectory() && dir.getNumberOfChildFiles (juce::File::findFilesAndDirectories | juce::File::ignoreHiddenFiles) == 0)
                                              dir.deleteFile();
                                      return;
                                  }

                                  const auto asked = file; // (the system's dialog asked about this one, not about what LYNX makes of it)
                                  if (! file.hasFileExtension (extension))
                                      file = file.withFileExtension (extension);
                                  // round 190qp: the file kept in the folder the template made: the export folder stays
                                  // the one above it (it became ".../BOUNCE", so the next export went to BOUNCE/BOUNCE)
                                  const auto base = file.getParentDirectory() == offered ? folder : juce::File();
                                  exportTo (file, base, asked);
                              });
    }

    // Round 193c (issue #579): the existing files an export to `file` would replace and nobody asked about yet (`asked`: the
    // one the system's save dialog did). One mix or one file per section (discussion #404): every file, "Also save"'s, the MIDI
    // file and the videos. Stems and tracks write over the last export's files as before, so there it names the full mix's (as
    // before) and the files the project itself plays. `toRecordFiles`: tracks to their "Record to" files, which FL renders over each time.
    std::vector<juce::File> replacedBy (const juce::File& file, const juce::File& asked = {}, bool toRecordFiles = false) const
    {
        std::vector<juce::File> list;
        const auto& song = engine.getSong();
        auto o = options;
        addFormatRenames (o);
        const auto add = [&] (const juce::File& f) {
            if (f != asked && f.existsAsFile() && std::find (list.begin(), list.end(), f) == list.end())
                list.push_back (f);
        };
        if (o.midiFile == 1)
        {
            add (file);
            return list;
        }
        if (isSectioned())
        {
            const auto extension = juce::String (exportopts::extension (o.format));
            const auto own = sectionFiles (file, extension);
            auto mixes = own;
            if (o.stems != exportopts::Stems::none)
            {
                mixes.clear();
                for (const auto& item : planStemExport (song, withCurrentSource (o, engine), file, onlyTracks).items)
                    mixes.push_back (item.file);
            }
            for (const auto& mix : mixes)
                for (const auto& f : filesOfExport (o, mix))
                    add (f);
            if (videoShown && alsoVideo.isEnabled() && o.withVideo)
            {
                const auto videos = videoFilesFor (song, own);
                const auto sections = exportopts::exportSections (song, o);
                for (std::size_t i = 0; i < videos.size(); ++i)
                    if (videoexport::showsVideo (exportopts::makeSectionSong (song, sections[i]), exportopts::sectionOptions (o)))
                        add (videos[i]);
            }
        }
        else if (! realtime && o.stems != exportopts::Stems::none)
        {
            const auto used = usedByProject (song);
            const auto near = [&] (const juce::File& f) { return f.getParentDirectory() == file.getParentDirectory(); };
            if (! onlyTracks.empty() || file.existsAsFile() || std::any_of (used.begin(), used.end(), near)) // (a plan copies the song for each file)
                for (const auto& item : planStemExport (song, withCurrentSource (o, engine), file, onlyTracks).items)
                    for (const auto& f : filesOfExport (o, item.file))
                        if ((f == file && ! toRecordFiles) || std::find (used.begin(), used.end(), f) != used.end())
                            add (f);
        }
        else
        {
            for (const auto& f : filesOfExport (o, file))
                add (f);
            if (videoShown && alsoVideo.isEnabled() && o.withVideo)
                add (videotracks::videoFileFor (song, file));
        }
        if (o.midiFile != 0)
            add (midiBeside (file));
        return list;
    }

    // the file is chosen: the question when there is one, then the export (`base`: startExport's)
    void exportTo (const juce::File& chosen, const juce::File& base, const juce::File& asked)
    {
        const auto file = withoutSection (chosen);
        askThen (tr ("Export audio"), replacedBy (file, asked), [file, base] (ExportPanel& panel) { panel.startExport (file, base); });
    }

    static std::vector<juce::File> usedByProject (const Song& song)
    {
        std::vector<juce::File> used;
        const auto add = [&used] (const std::string& path) {
            if (const auto text = lynx::utf8text::toJuce (path); juce::File::isAbsolutePath (text))
                used.push_back (juce::File (text));
        };
        for (const auto& path : safety::referencedSamples (song))
            add (path);
        for (const auto& t : song.videoTracks)
            for (const auto& c : t.clips)
                add (c.path);
        return used;
    }

    // `then` at once when nothing is replaced, else after one question that names every file (Enter and Escape: Cancel)
    void askThen (const juce::String& title, const std::vector<juce::File>& files, std::function<void (ExportPanel&)> then)
    {
        if (files.empty() || demo::active()) // (a take has nobody to answer)
        {
            then (*this);
            return;
        }
        replacequestion::open (title, files, usedByProject (engine.getSong()), [then = std::move (then), safe = juce::Component::SafePointer<ExportPanel> (this)] {
            if (safe != nullptr)
                then (*safe);
        });
    }

    // issue #215 follow-up (round 190qb): makes the folders between `base` and `file` that don't exist yet; the ones it
    // made, innermost first (nothing for a file right in `base`, or one outside it)
    static juce::Array<juce::File> makeFoldersFor (const juce::File& file, const juce::File& base)
    {
        juce::Array<juce::File> missing;
        for (auto dir = file.getParentDirectory(); dir != base && dir.isAChildOf (base); dir = dir.getParentDirectory())
            if (! dir.isDirectory())
                missing.add (dir);
        juce::Array<juce::File> made;
        for (int i = missing.size(); --i >= 0;)
            if (missing[i].createDirectory().wasOk())
                made.insert (0, missing[i]);
        return made;
    }

    // Renders to `file` with the window's choices (the file dialog's result, or "Same as last time"). Closes the window.
    // `base`: the export folder for next time when the name's own folders put the file below it (none: the file's folder)
    void startExport (juce::File file, juce::File base = {})
    {
        if (startExportForCheck)
        {
            if (onlyTracks.empty())
                lastFolder = base != juce::File() ? base : file.getParentDirectory();
            startExportForCheck (file);
            return;
        }
        auto o = options;
        addFormatRenames (o); // (issue #483, round 191m)
        // round 190zz-b (G-audioExport e3c13c): FL's MID box — the notes as a Standard MIDI File, written at once (no
        // render); alone, that is the whole export
        if (o.midiFile != 0)
        {
            const auto midiTarget = o.midiFile == 1 ? file : midiBeside (file);
            const auto error = writeExportMidi (engine.getSong(), o, midiTarget);
            if (o.midiFile == 1)
            {
                if (onlyTracks.empty())
                    lastFolder = base != juce::File() ? base : file.getParentDirectory();
                if (persistent && additions)
                    safewrite::replaceWithText (exportLastFile(), lynx::utf8text::toJuce (exportopts::lastExportToText ({ o, file.getFullPathName().toStdString() })));
                const auto lossText = error.isEmpty() ? midiExportLossText (engine.getSong(), file) : juce::String();
                close(); // deletes this panel: no `this` after this point
                if (error.isNotEmpty())
                {
                    if (! writeblocked::explainExport (midiTarget, error)) // (round 191s)
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not export: see the reason below, then try again"), error);
                }
                else
                {
                    if (o.showWhenDone)
                        file.revealToUser();
                    if (lossText.isNotEmpty())
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Export MIDI file"), lossText);
                }
                return;
            }
            if (error.isNotEmpty()) // (the audio export goes on; the MIDI file's failure is told)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not export: see the reason below, then try again"), error);
        }
        auto& engineRef = engine;
        const auto tracks = onlyTracks;
        const auto after = afterRender;
        const auto inRealTime = realtime;
        const auto minimized = renderMinimized; // (round 190zp-a: FL's "Render minimized")
        if (onlyTracks.empty())
            lastFolder = base != juce::File() ? base : file.getParentDirectory();
        // round 190ap: what "Same as last time" repeats (the plain Export window only)
        if (persistent && additions)
            safewrite::replaceWithText (exportLastFile(), lynx::utf8text::toJuce (exportopts::lastExportToText ({ o, file.getFullPathName().toStdString() })));
        if (exportdone::beforeExport) // (round 190zn, issue #517: a backup copy first, when there are changes)
            exportdone::beforeExport();
        engineRef.capturePluginStates(); // the copy carries the current plugin state

        if (inRealTime) // round 165c: through the device, in real time
        {
            auto job = std::make_unique<ExportJob> (engineRef, o, file);
            job->setExtraData (true);
            close(); // deletes this panel: no `this` after this point
            auto* thread = new ExportThread (std::move (job), file, {}, tr ("Exporting in real time..."));
            thread->films = filmsOf (engineRef.getSong());
            thread->reveal = o.showWhenDone;
            thread->restoreMain = minimizeMainWindow (minimized);
            thread->launchThread();
            return;
        }
        // (round 190ap: one file per marker section goes the same way as the stems: a list of renders)
        const auto withVideo = videoShown && alsoVideo.isEnabled() && o.withVideo;
        if (o.stems != exportopts::Stems::none || exportopts::exportsSections (engineRef.getSong(), o))
        {
            close();
            auto* stems = new StemsThread (engineRef, o, file, tracks, after);
            stems->liveHold = LiveExportHold::open (engineRef); // (round 190jb: FL renders with the plugins that play)
            stems->restoreMain = minimizeMainWindow (minimized);
            stems->withVideo = withVideo;
            stems->launchThread();
            return;
        }

        // round 190jb: FL renders with the plugin instances that play, playback stopped (the hold, before the job)
        auto liveHold = LiveExportHold::open (engineRef);
        auto job = std::make_unique<ExportJob> (engineRef.getSong(), o, file);
        job->setExtraData (true);
        close(); // deletes this panel: no `this` after this point
        auto* thread = new ExportThread (std::move (job), file);
        thread->films = filmsOf (engineRef.getSong());
        thread->liveHold = std::move (liveHold);
        thread->reveal = o.showWhenDone;
        if (withVideo)
            thread->then = [song = engineRef.getSong(), o, file, render = thread->getJob()] {
                const auto rate = std::max (1.0, o.sampleRate);
                const auto lead = (double) exportopts::leadFrames (o, rate) / rate;
                // (without "Trim the latency" the file starts with it)
                const auto latency = o.trimPdc ? 0.0 : render->getEngine().getLatencySamples() / rate;
                writeVideosWithMix ({ { song, o, { file, lead + (double) render->getWrittenFrames() / rate, lead + latency }, videotracks::videoFileFor (song, file) } });
            };
        thread->restoreMain = minimizeMainWindow (minimized);
        thread->launchThread();
    }

public:
    TrackRenderDone afterRender; // showExportDialogForTracks: once the files are written

private:
    AudioEngine& engine;
    juce::File suggestedFolder;
    juce::String suggestedName;
    bool persistent = true;
    std::vector<int> onlyTracks;
    std::shared_ptr<ClipRenderMode> clip;
    bool masterMode = false;
    exportopts::Options beforeMaster;
    juce::Label masterLabel;
    juce::ComboBox masterBox;
    exportopts::Stems rememberedStems = exportopts::Stems::none;
    bool rememberedStemsMaster = false;
    exportopts::Options remembered; // what the window opened with (a track render keeps the last export's format and name)
    juce::File trackFolder;         // "Folder..." of a track render (this window only; none = the recordings folder)
    exportopts::Options options;
    juce::Label tracksLabel, tracksText;
    juce::TextButton minimizedButton { tr ("Render minimized") }; // (round 190zp-a: FL's button)
    bool renderMinimized = false;

    settingsui::SectionTitle whatTitle, formatTitle, optionsTitle;
    juce::Label rangeLabel, loopsLabel, tailLabel, tailLengthLabel, stemsLabel;
    juce::ComboBox rangeBox, loopsBox, tailBox, tailLengthBox, stemsBox;
    juce::Label leadLabel;   // issue #508 (round 190yr): "Silence at start"
    juce::ComboBox leadBox;
    static constexpr double leadChoices[] = { 0.0, 0.5, 1.0, 2.0, 3.0, 5.0, 8.0 };
    juce::ToggleButton stemsMaster;
    juce::ToggleButton stemsCurrent; // round 190vt (QW-F10): FL's "Current" box
    // round 190ap: "One file per marker section", the presets row and "Same as last time"
    bool additions = false;
    juce::ToggleButton sectionsToggle;
    juce::ToggleButton songSectionsToggle; // round 190ol: "One file per section" (the Sections lane)
    juce::TextButton sectionsPick, songSectionsPick; // discussion #404: "All" / "3 of 5..." beside each
    bool songSectionsShown = false;
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    juce::TextButton savePresetButton { tr ("Save as...") }, deletePresetButton { tr ("Delete") }, sameAsLastButton { tr ("Same as last time") };
    juce::TextButton updatePresetButton { tr ("Update") }, renamePresetButton { tr ("Rename...") }; // (issue #355)
    juce::Label modifiedMark; // (issue #355)
    std::vector<exportopts::Preset> presets;
    exportopts::LastExport lastExport;
    bool snapshotLast = false; // --versionsshot: the last export's folder need not exist
    Segmented formatButtons { formatRowNames() }; // (round 190zz-b: with MID)
    juce::ToggleButton alsoMidi;                   // round 190zz-b: FL's MID box in the "Also save" row
    bool midiOffered = true;                       // (not for a render to an audio clip or a list of mixer tracks)
    juce::Label depthLabel, bitrateLabel, compressionLabel, rateLabel, channelsLabel, ditherLabel, resamplingLabel;
    juce::ComboBox depthBox, mp3Box, oggBox, aacBox, flacLevelBox, rateBox, channelsBox, ditherBox, resamplingBox;
    juce::ToggleButton normalizeToggle, masterFxToggle, insertFxToggle, trimToggle, hqToggle, showToggle, polyToggle, warmUpToggle, realtimeToggle;
    juce::ToggleButton tempoToggle, loopMarkersToggle, playlistMarkersToggle;
    // round 174d / issue #579: also a video with the mix (shown when the project has a video clip), what it needs beside it
    juce::ToggleButton alsoVideo;
    juce::Label videoNote;
    juce::TextButton ffmpegButton;
    bool videoShown = false;
    bool realtime = false; // "Render through the hardware in real time" (round 165c; not remembered: it takes the song's length)
    juce::Label alsoLabel;
    std::array<juce::ToggleButton, exportopts::formatCount> alsoToggles;
    juce::Label infoLabel, warningLabel, realtimeHint;
    juce::TextButton exportButton { tr ("Export...") }, cancelButton { tr ("Cancel") };
    std::unique_ptr<juce::FileChooser> chooser;
    // issue #215 (round 190ng): the file name with wildcards
    bool naming = false;
    juce::Label nameLabel, namePreview;
    juce::TextEditor nameEditor;
    juce::TextButton wildcardButton;
    juce::TextButton folderButton; // round 190qp
    std::unique_ptr<juce::FileChooser> folderChooser;
    juce::Time nowForNaming; // (--issues190ngshot: a fixed time; else now)

    static inline juce::File lastFolder;
};
} // namespace

namespace
{
// Render to audio's job: the insert's sound into `file` (Music/LYNX/Renders), and the clip's length (the song + the
// tail, at the ending tempo). Round 190jx: with `hold` open (FL renders with the plugin instances that play, as its
// export does) the job takes the live engine's plugins.
struct InsertRender
{
    std::unique_ptr<ExportJob> job;
    juce::File file;
    std::int64_t length = 0;
};

InsertRender makeInsertRender (AudioEngine& engine, int track, const juce::File& folder)
{
    const auto& song = engine.getSong();
    engine.capturePluginStates();
    const auto name = lynx::utf8text::toJuce (song.mixer[(std::size_t) track].name);
    folder.createDirectory();
    InsertRender r;
    r.file = folder.getNonexistentChildFile (juce::File::createLegalFileName (name), ".wav");

    ExportSettings settings;
    settings.format = ExportSettings::Format::wav32Float;
    settings.sampleRate = engine.getTransport().sampleRate.load();
    settings.tailSeconds = 4.0;

    std::int64_t musicTicks = 0;
    makeExportSong (song, true, 0, musicTicks);
    r.length = musicTicks + (std::int64_t) (settings.tailSeconds * song.tempoAt ((double) musicTicks) * ppq / 60.0);
    r.job = std::make_unique<ExportJob> (makeBounceSong (song, track), settings, r.file);
    return r;
}
} // namespace

void bounceInsertToAudio (AudioEngine& engine, int track)
{
    if (track <= 0 || track >= (int) engine.getSong().mixer.size())
        return;

    // round 190jx: FL renders with the plugin instances that play, playback stopped (the hold, before the job)
    auto liveHold = LiveExportHold::open (engine);
    auto render = makeInsertRender (engine, track, juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LYNX/Renders"));
    auto* engineRef = &engine;
    auto rendered = std::make_shared<bool> (false);
    auto* thread = new ExportThread (std::move (render.job), render.file, [rendered] (bool ok) { *rendered = ok; }, tr ("Rendering insert to audio..."));
    thread->liveHold = std::move (liveHold);
    // the new insert once the plugins are given back and the engine plays again (its song edit then builds on them)
    thread->afterRelease = [engineRef, track, file = render.file, length = render.length, rendered] {
        if (*rendered)
            engineRef->editSong ([&] (Song& s) { applyBounce (s, track, file.getFullPathName().toStdString(), length); });
    };
    thread->launchThread();
}

juce::String bounceInsertToAudioNow (AudioEngine& engine, int track, bool liveInstances, const juce::File& folder)
{
    if (track <= 0 || track >= (int) engine.getSong().mixer.size())
        return "no such insert";
    auto liveHold = liveInstances ? LiveExportHold::open (engine) : nullptr;
    auto render = makeInsertRender (engine, track, folder);
    juce::String error;
    const auto ok = render.job->run ({}, error);
    render.job.reset();
    liveHold.reset(); // (the plugins given back, the engine plays again)
    if (! ok)
        return error.isEmpty() ? juce::String ("cancelled") : error;
    engine.editSong ([&] (Song& s) { applyBounce (s, track, render.file.getFullPathName().toStdString(), render.length); });
    return {};
}

// --- Freeze (round 190ay) ---------------------------------------------------------------------------------------------
namespace
{
struct FreezePlan
{
    Song song;               // the song as it was when the freeze started
    int channel = 0;
    std::uint64_t uid = 0;   // (the channel may have moved by the time the render ends)
    double rate = 44100.0;
    juce::File folder;
    juce::String name;
    int insert = 0;          // round 190ff: a track freeze through this insert's effects (0 = the channel freeze)
    bool flattenAfter = false; // round 190ff: Bounce Track in Place — frozen and flattened in one step
};

// what stops a freeze before any render, as a sentence for the user; empty = go (track: the track freeze, round 190ff)
juce::String whyNoFreeze (AudioEngine& engine, int channel, bool track = false)
{
    const auto& song = engine.getSong();
    if (const auto* why = track ? freeze::whyNotTrack (song, channel) : freeze::whyNot (song, channel))
        return tr (why);
    std::vector<const PluginRef*> refs;
    standins::pluginsOf (song.channels[(std::size_t) channel], refs);
    if (const auto insert = freeze::trackInsert (song, channel); track && insert > 0)
        standins::pluginsOf (song.mixer[(std::size_t) insert], refs);
    for (const auto* r : refs)
        if (! engine.getPluginHost().isInstalled (*r))
            return tr ("The plugin {0} is not installed on this PC: there is nothing to render.", { lynx::utf8text::toJuce (r->name) });
    return {};
}

FreezePlan planFreeze (AudioEngine& engine, int channel, bool track = false)
{
    engine.capturePluginStates(); // the plugin as it sounds now is what is rendered, and what Unfreeze brings back
    // the channel's windows go: a plugin window holds its plugin, which could then not be unloaded
    if (auto* plugin = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (channel).get()))
        PluginWindows::close (plugin->getInstance());
    closeChannelSettings (channel);
    if (PatcherWindows::isChannelOpen (channel))
        PatcherWindows::closeChannel (channel);
    FreezePlan plan;
    plan.song = engine.getSong();
    plan.channel = channel;
    plan.uid = plan.song.channels[(std::size_t) channel].uid;
    plan.rate = engine.getTransport().sampleRate.load();
    plan.folder = engine.getFreezeFolder();
    plan.name = lynx::utf8text::toJuce (plan.song.channels[(std::size_t) channel].name);
    // a track freeze (round 190ff) unloads the insert's effects too: their windows go as well
    plan.insert = track ? freeze::trackInsert (plan.song, channel) : 0;
    if (plan.insert > 0)
        for (int slot = 0; slot < (int) plan.song.mixer[(std::size_t) plan.insert].effects.size(); ++slot)
        {
            if (auto* effect = dynamic_cast<PluginEffect*> (engine.getEffect (plan.insert, slot).get()))
                PluginWindows::close (effect->getInstance());
            ui::SlotGoneWatcher::closeWindow (engine, plan.insert, slot);
        }
    return plan;
}

void deleteStems (const std::vector<StandIn>& stems)
{
    for (const auto& s : stems)
        juce::File (lynx::utf8text::toJuce (s.path)).deleteFile();
}

// the rendered stems onto the channel (found by its uid); the audio of an earlier freeze goes
void finishFreeze (AudioEngine& engine, const FreezePlan& plan, std::vector<StandIn> stems)
{
    std::vector<StandIn> old;
    bool found = false;
    for (const auto& c : engine.getSong().channels)
        if (c.uid == plan.uid && plan.uid != 0)
        {
            old = c.freeze.stems;
            found = true;
        }
    if (! found) // the channel was deleted meanwhile
    {
        deleteStems (stems);
        return;
    }
    const auto source = sessionpack::freezeSource (plan.song, plan.channel, plan.rate, plan.insert);
    // (Bounce Track in Place: the freeze and its Flatten are one edit, one undo step)
    engine.editSong ([&] (Song& s) {
        freeze::apply (s, plan.uid, stems, source, plan.insert);
        if (plan.flattenAfter)
            for (int c = 0; c < (int) s.channels.size(); ++c)
                if (s.channels[(std::size_t) c].uid == plan.uid)
                    freeze::flatten (s, c);
    });
    for (const auto& o : old)
        if (std::none_of (stems.begin(), stems.end(), [&o] (const StandIn& n) { return n.path == o.path; }))
            juce::File (lynx::utf8text::toJuce (o.path)).deleteFile();
}

class FreezeThread final : public juce::ThreadWithProgressWindow
{
public:
    FreezeThread (AudioEngine& e, FreezePlan p, std::function<void (bool)> done)
        : juce::ThreadWithProgressWindow (tr ("Freezing {0}...", { p.name }), true, true), engine (e), plan (std::move (p)), onDone (std::move (done))
    {
    }

    void run() override
    {
        ok = sessionpack::renderFreeze (plan.song, plan.channel, plan.rate, plan.folder, stems, [this] (double p) {
            setProgress (p);
            setStatusMessage (exportstatus::orWaiting ({}));
            return ! threadShouldExit();
        }, error, plan.insert, plan.flattenAfter);
    }

    void threadComplete (bool userPressedCancel) override
    {
        liveHold.reset(); // (round 190jx: the plugins given back first; the freeze's edit then unloads the frozen one)
        if (ok)
        {
            finishFreeze (engine, plan, std::move (stems));
            if (plan.flattenAfter)
                ui::postHint ({ tr ("{0} is bounced in place: its clips are audio now.", { plan.name }), {} }, 6000);
            else if (plan.insert > 0)
                ui::postHint ({ tr ("{0} is frozen with its effects: its audio plays and its devices are unloaded. Right-click the track to unfreeze it.", { plan.name }), {} }, 8000);
            else
                ui::postHint ({ tr ("{0} is frozen: its audio plays and its instrument is unloaded. Right-click the channel to unfreeze it.", { plan.name }), {} }, 8000);
        }
        else if (! userPressedCancel)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not freeze: see the reason below, then try again"), error);
        if (onDone)
            onDone (ok);
        juce::MessageManager::callAsync ([this] { delete this; });
    }

public:
    // round 190jx: the live engine's plugins render the freeze (FL renders with the instances that play)
    std::shared_ptr<LiveExportHold> liveHold;

private:
    AudioEngine& engine;
    FreezePlan plan;
    std::function<void (bool)> onDone;
    std::vector<StandIn> stems;
    juce::String error;
    bool ok = false;
};
} // namespace

namespace
{
void startFreeze (AudioEngine& engine, FreezePlan plan, std::function<void (bool)> done)
{
    auto liveHold = LiveExportHold::open (engine); // (round 190jx: the render takes the plugins that play; playback stops)
    auto* thread = new FreezeThread (engine, std::move (plan), std::move (done));
    thread->liveHold = std::move (liveHold);
    // round 190bj (QA: the progress window's first frame was a blank white box): the window is shown and painted once,
    // here on the message thread, before the render starts (launchThread starts the thread first and shows it after)
    if (auto* window = thread->getAlertWindow())
    {
        window->setVisible (true);
        if (auto* peer = window->getPeer())
        {
            window->repaint();
            peer->performAnyPendingRepaintsNow();
        }
    }
    thread->launchThread();
}

juce::String trackName (const Song& song, int channel)
{
    return channel >= 0 && channel < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) : juce::String();
}

// a frozen channel whose audio matches what it was rendered from (its track freeze holding), so Flatten can use it
bool freezeIsCurrent (AudioEngine& engine, int channel)
{
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size() || ! song.channels[(std::size_t) channel].freeze.on())
        return false;
    const auto& f = song.channels[(std::size_t) channel].freeze;
    return (f.insert == 0 || freeze::trackFreezeHolds (song, channel)) && ! engine.frozenAudioMissing (channel) && ! engine.freezeOutOfDate (channel);
}
} // namespace

void freezeTrack (AudioEngine& engine, int channel, std::function<void (bool)> done)
{
    if (const auto refusal = whyNoFreeze (engine, channel, true); refusal.isNotEmpty())
    {
        const auto name = trackName (engine.getSong(), channel);
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, name.isNotEmpty() ? tr ("Can't freeze {0}", { name }) : tr ("Can't freeze this track: see why below"), refusal);
        if (done)
            done (false);
        return;
    }
    startFreeze (engine, planFreeze (engine, channel, true), std::move (done));
}

juce::String freezeTrackNow (AudioEngine& engine, int channel, bool flattenAfter, const std::function<bool (double)>& progress, bool liveInstances)
{
    if (const auto refusal = whyNoFreeze (engine, channel, true); refusal.isNotEmpty())
        return refusal;
    auto plan = planFreeze (engine, channel, true);
    plan.flattenAfter = flattenAfter;
    std::vector<StandIn> stems;
    juce::String error;
    auto liveHold = liveInstances ? LiveExportHold::open (engine) : nullptr;
    const auto ok = sessionpack::renderFreeze (plan.song, plan.channel, plan.rate, plan.folder, stems, progress, error, plan.insert, plan.flattenAfter);
    liveHold.reset();
    if (! ok)
        return error.isEmpty() ? juce::String ("cancelled") : error;
    finishFreeze (engine, plan, std::move (stems));
    return {};
}

juce::String flattenChannelNow (AudioEngine& engine, int channel)
{
    if (! freezeIsCurrent (engine, channel))
        return tr ("The frozen audio is out of date or missing: freeze the track again first.");
    juce::String result;
    engine.editSong ([&] (Song& s) {
        if (! freeze::flatten (s, channel))
            result = tr ("This track plays in no clip of the Playlist: there is nothing to flatten.");
    });
    return result;
}

void bounceTrackInPlace (AudioEngine& engine, int channel)
{
    // Live's Bounce Track in Place (12.2 on, where it also takes Flatten's place): a frozen track whose audio is current
    // is flattened at once from that audio; any other track is rendered with its devices and flattened in one step
    const auto name = trackName (engine.getSong(), channel);
    if (freezeIsCurrent (engine, channel))
    {
        if (const auto error = flattenChannelNow (engine, channel); error.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Can't bounce {0}", { name }), error);
        else
            ui::postHint ({ tr ("{0} is bounced in place: its clips are audio now.", { name }), {} }, 6000);
        return;
    }
    if (auto refusal = whyNoFreeze (engine, channel, true); refusal.isEmpty())
    {
        // nothing in the Playlist plays it: the bounce would leave nothing behind
        const auto& song = engine.getSong();
        auto probe = song;
        freeze::apply (probe, probe.channels[(std::size_t) channel].uid, { StandIn { 0, false, "probe", "", 1, "", "" } }, "", freeze::trackInsert (song, channel));
        if (! freeze::flatten (probe, channel))
            refusal = tr ("This track plays in no clip of the Playlist: there is nothing to bounce.");
        if (refusal.isNotEmpty())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Can't bounce {0}", { name }), refusal);
            return;
        }
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Can't bounce {0}", { name }), refusal);
        return;
    }
    auto plan = planFreeze (engine, channel, true);
    plan.flattenAfter = true;
    startFreeze (engine, std::move (plan), {});
}

namespace
{
// one render of a song's time selection in the background, with progress; `apply` (message thread) gets the file
class SelectionRenderThread final : public juce::ThreadWithProgressWindow
{
public:
    SelectionRenderThread (const juce::String& title, Song s, double r, juce::File f, std::function<void (const juce::File&)> a)
        : juce::ThreadWithProgressWindow (title, true, true), song (std::move (s)), rate (r), file (std::move (f)), apply (std::move (a))
    {
    }
    void run() override
    {
        ok = sessionpack::renderSelection (song, rate, file, [this] (double p) {
            setProgress (p);
            setStatusMessage (exportstatus::orWaiting ({}));
            return ! threadShouldExit();
        }, error);
    }
    void threadComplete (bool userPressedCancel) override
    {
        if (ok)
            apply (file);
        else
        {
            file.deleteFile();
            if (! userPressedCancel)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not render: see the reason below, then try again"), error);
        }
        juce::MessageManager::callAsync ([this] { delete this; });
    }

private:
    Song song;
    double rate;
    juce::File file;
    std::function<void (const juce::File&)> apply;
    juce::String error;
    bool ok = false;
};

juce::File liveRenderFile (AudioEngine& engine, const char* folder, const std::string& name)
{
    // next to the project's recordings and frozen audio, as Live keeps them in Samples/Processed/<folder>
    const auto dir = engine.getFreezeFolder().getSiblingFile (folder);
    dir.createDirectory();
    return dir.getNonexistentChildFile (juce::File::createLegalFileName (lynx::utf8text::toJuce (name)), ".wav", false);
}

void bounceApply (AudioEngine& engine, const freeze::BouncePlan& plan, const juce::File& file)
{
    const auto path = file.getFullPathName().toStdString();
    engine.editSong ([&] (Song& s) { freeze::applyBounceToNewTrack (s, plan, path, plan.end - plan.start); });
}

void consolidateApply (AudioEngine& engine, const freeze::ConsolidatePlan& plan, const juce::File& file)
{
    const auto path = file.getFullPathName().toStdString();
    engine.editSong ([&] (Song& s) { freeze::applyAudioConsolidation (s, plan, path, plan.end - plan.start); });
}
} // namespace

juce::String bounceToNewTrack (AudioEngine& engine, const std::vector<int>& clips, bool now)
{
    freeze::BouncePlan plan;
    if (const auto* why = freeze::planBounceToNewTrack (engine.getSong(), clips, plan))
    {
        if (! now)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Can't bounce: see why below"), tr (why));
        return tr (why);
    }
    engine.capturePluginStates();
    const auto& song = engine.getSong();
    auto renderSong = freeze::bounceRenderSong (song, plan);
    const auto rate = engine.getTransport().sampleRate.load();
    const auto file = liveRenderFile (engine, "Bounced", song.channels[(std::size_t) plan.channel].name + " (bounce)");
    if (now)
    {
        juce::String error;
        if (! sessionpack::renderSelection (renderSong, rate, file, {}, error))
            return error.isEmpty() ? juce::String ("cancelled") : error;
        bounceApply (engine, plan, file);
        return {};
    }
    (new SelectionRenderThread (tr ("Bouncing..."), std::move (renderSong), rate, file, [&engine, plan] (const juce::File& f) { bounceApply (engine, plan, f); }))
        ->launchThread();
    return {};
}

juce::String consolidateClips (AudioEngine& engine, const std::vector<int>& clips, bool now)
{
    freeze::ConsolidatePlan plan;
    if (const auto* why = freeze::planConsolidate (engine.getSong(), clips, plan))
    {
        if (! now)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Can't consolidate"), tr (why));
        return tr (why);
    }
    if (! plan.audio) // MIDI: the notes are joined, nothing is rendered
    {
        engine.editSong ([&] (Song& s) { freeze::consolidatePatternClips (s, plan); });
        return {};
    }
    const auto& song = engine.getSong();
    auto renderSong = freeze::consolidateRenderSong (song, plan);
    const auto rate = engine.getTransport().sampleRate.load();
    const auto file = liveRenderFile (engine, "Consolidated", song.channels[(std::size_t) plan.channel].name + " (consolidated)");
    if (now)
    {
        juce::String error;
        if (! sessionpack::renderSelection (renderSong, rate, file, {}, error))
            return error.isEmpty() ? juce::String ("cancelled") : error;
        consolidateApply (engine, plan, file);
        return {};
    }
    (new SelectionRenderThread (tr ("Consolidating..."), std::move (renderSong), rate, file, [&engine, plan] (const juce::File& f) { consolidateApply (engine, plan, f); }))
        ->launchThread();
    return {};
}

void freezeChannel (AudioEngine& engine, int channel, std::function<void (bool)> done)
{
    if (const auto refusal = whyNoFreeze (engine, channel); refusal.isNotEmpty())
    {
        // (round 190bj: the title names the channel)
        const auto& song = engine.getSong();
        const auto name = channel >= 0 && channel < (int) song.channels.size() ? lynx::utf8text::toJuce (song.channels[(std::size_t) channel].name) : juce::String();
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
                                                name.isNotEmpty() ? tr ("Can't freeze {0}", { name }) : tr ("Can't freeze this channel: see why below"), refusal);
        if (done)
            done (false);
        return;
    }
    startFreeze (engine, planFreeze (engine, channel), std::move (done));
}

juce::String freezeRefusal (AudioEngine& engine, int channel)
{
    return whyNoFreeze (engine, channel);
}

juce::String freezeChannelNow (AudioEngine& engine, int channel, const std::function<bool (double)>& progress, bool liveInstances)
{
    if (const auto refusal = whyNoFreeze (engine, channel); refusal.isNotEmpty())
        return refusal;
    const auto plan = planFreeze (engine, channel);
    std::vector<StandIn> stems;
    juce::String error;
    auto liveHold = liveInstances ? LiveExportHold::open (engine) : nullptr;
    const auto ok = sessionpack::renderFreeze (plan.song, plan.channel, plan.rate, plan.folder, stems, progress, error);
    liveHold.reset(); // (the plugins given back before the freeze unloads the frozen one)
    if (! ok)
        return error.isEmpty() ? juce::String ("cancelled") : error;
    finishFreeze (engine, plan, std::move (stems));
    return {};
}

void unfreezeChannel (AudioEngine& engine, int channel)
{
    const auto& song = engine.getSong();
    if (channel < 0 || channel >= (int) song.channels.size() || ! song.channels[(std::size_t) channel].freeze.on())
        return;
    const auto stems = song.channels[(std::size_t) channel].freeze.stems;
    engine.editSong ([channel] (Song& s) { freeze::clear (s, channel); });
    deleteStems (stems);
}

namespace
{
// FL's default render folder (FUN_011bf050): LYNX renders into Music/LYNX/Renders
juce::File renderFolder()
{
    const auto folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("LYNX/Renders");
    folder.createDirectory();
    return folder;
}

juce::File uniqueWav (const juce::File& folder, const std::string& name)
{
    return folder.getNonexistentChildFile (juce::File::createLegalFileName (lynx::utf8text::toJuce (name)), ".wav", false);
}

double fileSeconds (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    return reader != nullptr && reader->sampleRate > 0.0 ? (double) reader->lengthInSamples / reader->sampleRate : 0.0;
}

void warn (const juce::String& title, const juce::String& text)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, text);
}

// the FL message of a consolidation that cannot run
void explain (quickrender::Result r)
{
    using quickrender::Result;
    if (r == Result::empty)
        warn (tr ("Track is empty"), tr ("This track doesn't produce audio (or is completely muted). There is nothing to consolidate."));
    else if (r == Result::nothingSelected)
        warn (tr ("Nothing selected"), tr ("There is no unmuted playlist selection to consolidate."));
    else if (r == Result::tempoEvents)
        warn (tr ("Can't consolidate"), tr ("One of the selected pattern clips contain tempo events and cannot be consolidated."));
}

// the render window in clip mode (no file dialog), above the main window
void showClipRenderWindow (AudioEngine& engine, const juce::String& title, std::shared_ptr<ClipRenderMode> mode)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (fitContentToScreen (std::make_unique<ExportPanel> (engine, juce::File(), "LYNX SHARE", false, -1, std::vector<int> {}, std::move (mode))).release());
    options.dialogTitle = title;
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
        keepAboveMainWindow (*dialog);
}

// one render in the background (progress window); `apply` runs on the message thread with the file's length (s)
void renderInBackground (const Song& render, const exportopts::Options& o, const juce::File& file, const juce::String& title,
                         std::function<void (double)> apply)
{
    auto job = std::make_unique<ExportJob> (render, o, file);
    job->setExtraData (false); // (the file becomes a sample again: no loop / markers in it)
    (new ExportThread (std::move (job), file, [file, apply] (bool ok) {
        if (ok && apply)
            apply (fileSeconds (file));
    }, title))->launchThread();
}

void consolidate (AudioEngine& engine, const quickrender::Plan& plan, const juce::File& folder)
{
    engine.capturePluginStates();
    const auto render = quickrender::makePlanRenderSong (engine.getSong(), plan);
    auto mode = std::make_shared<ClipRenderMode>();
    mode->song = render;
    mode->button = trc ("@render button: Start");
    auto* engineRef = &engine;
    mode->onRender = [engineRef, plan, render, folder] (const exportopts::Options& o) {
        const auto file = uniqueWav (folder, plan.name);
        renderInBackground (render, o, file, tr ("Consolidating..."), [engineRef, plan, file] (double seconds) {
            const auto length = quickrender::ticksForSeconds (engineRef->getSong(), plan.start, seconds);
            engineRef->editSong ([&] (Song& s) { quickrender::applyConsolidation (s, plan, file.getFullPathName().toStdString(), length); });
        });
    };
    showClipRenderWindow (engine, tr ("Render to audio clip"), std::move (mode));
}

// File › Export › "All playlist tracks" / "All playlist track groups": one file per track from one set of choices
class TrackExportThread final : public juce::ThreadWithProgressWindow
{
public:
    struct Item
    {
        juce::String name;
        juce::File file;
        Song song;
    };

    TrackExportThread (std::vector<Item> list, exportopts::Options o, int skippedTracks, juce::File folder)
        : juce::ThreadWithProgressWindow (tr ("Exporting playlist tracks..."), true, true),
          items (std::move (list)),
          options (o),
          skipped (skippedTracks),
          where (std::move (folder))
    {
    }

    void run() override
    {
        for (std::size_t i = 0; i < items.size() && ! threadShouldExit(); ++i)
        {
            auto& item = items[i];
            setStatusMessage (item.name);
            JobOnMessageThread slot (*this);
            auto* job = slot.create ([&item, this] {
                auto j = std::make_unique<ExportJob> (item.song, options, item.file);
                j->setExtraData (false);
                return j;
            });
            if (job == nullptr)
                break; // (cancelled)

            juce::String error;
            const auto base = (double) i / (double) items.size();
            if (job->run ([this, base, &item] (double p) {
                    setProgress (base + p / (double) items.size());
                    setStatusMessage (exportstatus::orWaiting (item.name));
                    return ! threadShouldExit();
                }, error))
                ++written;
            else if (! threadShouldExit())
                failed = true;

            const auto stop = failed && job->pluginNotReady(); // (round 192a: the other tracks would miss it too)
            slot.release();
            if (stop)
            {
                reason = error;
                break;
            }
        }
    }

    void threadComplete (bool cancelled) override
    {
        // FL's messages (FUN_012fd7a0)
        if (failed)
            warn (tr ("Error"), reason.isNotEmpty() ? reason : tr ("Something went wrong while rendering playlist tracks."));
        else if (! cancelled && written > 0 && skipped > 0)
            warn (tr ("Tracks skipped"), tr ("Some tracks were skipped because they didn't have audio or were completely muted."));
        if (! cancelled && written > 0 && options.showWhenDone)
            lynx::openWithSystem (where);
        juce::MessageManager::callAsync ([this] { delete this; });
    }

private:
    std::vector<Item> items;
    exportopts::Options options;
    int skipped = 0, written = 0;
    bool failed = false;
    juce::String reason; // (round 192a: a plugin that did not get ready)
    juce::File where;
};
} // namespace

void consolidatePlaylistTrack (AudioEngine& engine, int track, bool fromSongStart)
{
    // FL's "Consolidate this track" (FUN_012ea170 → FUN_012fc180): the render window, then a new track above holding the
    // render, the old track grouped under it and its clips muted; Shift held = a folder is asked for (FL's VK_SHIFT test)
    quickrender::Plan plan;
    const auto r = quickrender::planTrack (engine.getSong(), track, false, fromSongStart ? quickrender::Start::songStart : quickrender::Start::clipStart, plan);
    if (r != quickrender::Result::ok)
    {
        explain (r);
        return;
    }
    if (! juce::ModifierKeys::currentModifiers.isShiftDown())
    {
        consolidate (engine, plan, renderFolder());
        return;
    }
    auto chooser = lynx::ui::makeSharedFileChooser (tr ("Select a folder to consolidate to"), renderFolder());
    auto* engineRef = &engine;
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [engineRef, plan, chooser] (const juce::FileChooser& fc) {
        if (fc.getResult().isDirectory())
            consolidate (*engineRef, plan, fc.getResult());
    });
}

void consolidatePlaylistSelection (AudioEngine& engine, const std::vector<int>& selectedClips, bool fromSongStart)
{
    quickrender::Plan plan;
    const auto r = quickrender::planSelection (engine.getSong(), selectedClips, fromSongStart, plan);
    if (r != quickrender::Result::ok)
    {
        explain (r);
        return;
    }
    consolidate (engine, plan, renderFolder());
}

void consolidatePlaylistRange (AudioEngine& engine, const std::vector<int>& clips, int topTrack, std::int64_t from, std::int64_t to)
{
    quickrender::Plan plan;
    const auto r = quickrender::planRange (engine.getSong(), clips, topTrack, from, to, plan);
    if (r != quickrender::Result::ok)
    {
        explain (r);
        return;
    }
    consolidate (engine, plan, renderFolder());
}

void renderPatternAsAudioClip (AudioEngine& engine, int pattern, int how)
{
    const auto& song = engine.getSong();
    if (! quickrender::patternRenderable (song, pattern))
    {
        warn (tr ("Warning"), tr ("Pattern is empty, nothing to render."));
        return;
    }
    engine.capturePluginStates();
    const auto render = quickrender::makePatternRenderSong (song, pattern);
    const auto name = quickrender::patternName (song, pattern);
    auto* engineRef = &engine;
    const bool replace = how == 2;
    auto go = [engineRef, render, name, pattern, replace] (const exportopts::Options& o) {
        const auto file = uniqueWav (renderFolder(), name);
        renderInBackground (render, o, file, tr ("Rendering pattern..."), [engineRef, file, pattern, replace] (double) {
            engineRef->editSong ([&] (Song& s) { quickrender::applyPatternRender (s, pattern, file.getFullPathName().toStdString(), replace); });
        });
    };
    if (how == 1) // FL's "Quick render as audio clip": the last choices, no window (flag 1)
    {
        go (clipRenderOptions (true));
        return;
    }
    auto mode = std::make_shared<ClipRenderMode>();
    mode->pattern = true;
    mode->song = render;
    mode->button = trc ("@render button: Start");
    mode->onRender = go;
    showClipRenderWindow (engine, replace ? tr ("Render and replace") : tr ("Render as audio clip"), std::move (mode));
}

namespace
{
// FL's loop over the picked patterns (PSPatQuickRenderMenuClick FUN_011884b0, REA_rodada169k §2.1)
struct PatternBatch
{
    AudioEngine* engine = nullptr;
    std::vector<int> patterns;
    std::vector<Song> renders;
    std::vector<std::string> names;
    exportopts::Options options;
    bool replace = false;
    int warning = 0;
    std::vector<std::pair<int, juce::String>> done; // pattern, rendered file
};

void finishPatternBatch (const std::shared_ptr<PatternBatch>& b)
{
    if (! b->done.empty())
        b->engine->editSong ([b] (Song& s) {
            for (const auto& [pattern, file] : b->done)
                quickrender::applyPatternRender (s, pattern, file.toStdString(), b->replace);
        });
    if (b->warning == 1)
        warn (tr ("Warning"), tr ("Pattern is empty, nothing to render."));
    else if (b->warning == 2)
        warn (tr ("Warning"), tr ("Empty patterns were ignored."));
}

void runPatternBatch (std::shared_ptr<PatternBatch> b, std::size_t k)
{
    if (k >= b->patterns.size())
    {
        finishPatternBatch (b);
        return;
    }
    const auto file = uniqueWav (renderFolder(), b->names[k]);
    auto job = std::make_unique<ExportJob> (b->renders[k], b->options, file);
    job->setExtraData (false);
    (new ExportThread (std::move (job), file, [b, k, file] (bool ok) {
        if (! ok) // cancelled or failed: FL stops the loop; what was rendered stays
        {
            finishPatternBatch (b);
            return;
        }
        b->done.push_back ({ b->patterns[k], file.getFullPathName() });
        runPatternBatch (b, k + 1);
    }, tr ("Rendering pattern...")))->launchThread();
}
} // namespace

void renderPatternsAsAudioClips (AudioEngine& engine, const std::vector<int>& patterns, int how)
{
    if (patterns.size() == 1)
    {
        renderPatternAsAudioClip (engine, patterns.front(), how);
        return;
    }
    const auto& song = engine.getSong();
    const auto plan = pickersel::planRender (patterns, [&song] (int p) { return quickrender::patternRenderable (song, p); });
    if (plan.render.empty())
    {
        if (const auto w = pickersel::skippedWarning (plan); w != 0)
            warn (tr ("Warning"), w == 1 ? tr ("Pattern is empty, nothing to render.") : tr ("Empty patterns were ignored."));
        return;
    }
    engine.capturePluginStates();
    auto batch = std::make_shared<PatternBatch>();
    batch->engine = &engine;
    batch->patterns = plan.render;
    batch->replace = how == 2;
    batch->warning = pickersel::skippedWarning (plan);
    for (const auto p : plan.render)
    {
        batch->renders.push_back (quickrender::makePatternRenderSong (song, p));
        batch->names.push_back (quickrender::patternName (song, p));
    }
    if (how == 1) // Quick: the last choices, no window
    {
        batch->options = clipRenderOptions (true);
        runPatternBatch (batch, 0);
        return;
    }
    // the window once, for the first pattern; the others follow with the same choices (FL's flag 1 after the first)
    auto mode = std::make_shared<ClipRenderMode>();
    mode->pattern = true;
    mode->song = batch->renders.front();
    mode->button = trc ("@render button: Start");
    mode->onRender = [batch] (const exportopts::Options& o) {
        batch->options = o;
        runPatternBatch (batch, 0);
    };
    showClipRenderWindow (engine, batch->replace ? tr ("Render and replace") : tr ("Render as audio clip"), std::move (mode));
}

void exportAllPlaylistTracks (AudioEngine& engine, const juce::String& projectName, quickrender::Start start, bool groups)
{
    // FL (FUN_012fd7a0): first the folder ("Select rendering folder"), then the render window once for every track
    auto chooser = lynx::ui::makeSharedFileChooser (tr ("Select the folder where output should be rendered..."), renderFolder());
    auto* engineRef = &engine;
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [engineRef, projectName, start, groups, chooser] (const juce::FileChooser& fc) {
        const auto folder = fc.getResult();
        if (! folder.isDirectory())
            return;
        auto& engine = *engineRef;
        engine.capturePluginStates();
        auto song = engine.getSong();
        if (start != quickrender::Start::timeSelection)
            song.loopStart = song.loopEnd = 0; // FL clears the time selection for the other two
        std::vector<TrackExportThread::Item> items;
        int skipped = 0;
        const auto name = projectName.isNotEmpty() ? projectName.toStdString() : std::string ("LYNX SHARE");
        juce::Array<juce::File> taken; // (two tracks of the same name get two files)
        for (auto t : quickrender::exportTracks (song, groups))
        {
            quickrender::Plan plan;
            if (quickrender::planTrack (song, t, groups, start, plan) != quickrender::Result::ok)
            {
                ++skipped;
                continue;
            }
            const auto fileName = quickrender::trackExportName (song, name, t);
            auto file = uniqueWav (folder, fileName);
            for (int k = 2; taken.contains (file); ++k)
                file = uniqueWav (folder, fileName + " (" + std::to_string (k) + ")");
            taken.add (file);
            items.push_back ({ lynx::utf8text::toJuce (fileName), file, quickrender::makePlanRenderSong (song, plan) });
        }
        if (items.empty())
        {
            warn (tr ("Nothing rendered"), tr ("Nothing was rendered because there are no unmuted clips in any of the selected tracks."));
            return;
        }
        auto mode = std::make_shared<ClipRenderMode>();
        mode->song = items.front().song;
        mode->button = trc ("@render button: Start");
        mode->onRender = [items, skipped, folder] (const exportopts::Options& o) mutable {
            (new TrackExportThread (std::move (items), o, skipped, folder))->launchThread();
        };
        showClipRenderWindow (engine, groups ? tr ("Export all playlist track groups") : tr ("Export all playlist tracks"), std::move (mode));
    });
}

int writeProjectBones (const Song& song, const juce::File& dir, juce::StringArray& failed)
{
    int written = 0;
    for (const auto& bone : quickrender::projectBones (song))
    {
        const auto folder = dir.getChildFile (bone.folder);
        folder.createDirectory();
        const auto name = lynx::utf8text::toJuce (bone.name);
        bool ok = false;
        juce::File file;
        if (bone.kind == quickrender::Bone::Kind::mixer)
        {
            file = folder.getChildFile (name + ProjectFile::mixerTrackStateExtension);
            ok = safewrite::replaceWithText (file, ProjectFile::mixerTrackStateToJson (song.mixer[(std::size_t) bone.track]));
        }
        else if (bone.kind == quickrender::Bone::Kind::effect)
        {
            const auto& slot = song.mixer[(std::size_t) bone.track].effects[(std::size_t) bone.slot];
            file = folder.getChildFile (name + pluginpresets::extension);
            if (slot.kind == EffectKind::plugin)
            {
                pluginpresets::Preset preset;
                preset.name = slot.plugin.name;
                preset.pluginName = slot.plugin.name;
                preset.pluginId = slot.plugin.id;
                juce::MemoryBlock state;
                if (state.fromBase64Encoding (juce::String (slot.plugin.state)))
                    preset.state.assign ((const std::uint8_t*) state.getData(), (const std::uint8_t*) state.getData() + state.getSize());
                ok = ! preset.state.empty() && safewrite::replaceWithText (file, lynx::utf8text::toJuce (pluginpresets::toText (preset)));
            }
            else
                ok = safewrite::replaceWithText (file, lynx::utf8text::toJuce (presets::toText (slot.kind, bone.name, slot.params)));
        }
        else
        {
            auto copy = song;
            auto& notes = copy.patterns[(std::size_t) bone.pattern].notes;
            notes.erase (std::remove_if (notes.begin(), notes.end(), [&bone] (const Note& n) { return n.channel != bone.channel; }), notes.end());
            file = folder.getChildFile (name + ".mid");
            juce::String error;
            ok = MidiFileIo::savePattern (copy, bone.pattern, file, error);
        }
        if (ok)
            ++written;
        else
            failed.add (lynx::utf8text::toJuce (bone.folder) + "/" + name);
    }
    return written;
}

void exportProjectBones (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& projectName)
{
    // FL (FUN_011edb50): "Export project bones", a folder in which the bones go to a sub-folder named after the project
    auto chooser = lynx::ui::makeSharedFileChooser (tr ("Save project bones (channel / effect presets & scores) subdirectory in..."),
                                                        suggestedFolder.isDirectory() ? suggestedFolder : renderFolder());
    auto* engineRef = &engine;
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [engineRef, projectName, chooser] (const juce::FileChooser& fc) {
        const auto folder = fc.getResult();
        if (! folder.isDirectory())
            return;
        engineRef->capturePluginStates();
        const auto& song = engineRef->getSong();
        const auto base = lynx::utf8text::toJuce (quickrender::safeFileName (projectName.toStdString(), "LYNX SHARE"));
        auto dir = folder.getChildFile (base);
        if (! dir.createDirectory())
        {
            warn (tr ("Error"), tr ("Could not create the folder {0}", { dir.getFullPathName() }));
            return;
        }
        juce::StringArray failed;
        const auto written = writeProjectBones (song, dir, failed);
        if (written == 0 && failed.isEmpty())
        {
            warn (tr ("Export project bones"), tr ("The project has no mixer states, effects or notes to export."));
            return;
        }
        if (! failed.isEmpty())
            warn (tr ("Export project bones"), tr ("Some files could not be written:") + "\n" + failed.joinIntoString ("\n"));
        lynx::openWithSystem (dir); // (the folder, like FL's other exports to a folder)
    });
}

std::unique_ptr<juce::Component> makeExportPanel (AudioEngine& engine, int format)
{
    auto panel = std::make_unique<ExportPanel> (engine, juce::File(), "LYNX SHARE", false);
    panel->setFormatForSnapshot (format);
    return panel;
}

std::unique_ptr<juce::Component> makeExportPanelWithName (AudioEngine& engine, const juce::String& projectName, const juce::String& templ, juce::Time now,
                                                          juce::String& preview, juce::String& resolved, int stems)
{
    auto panel = std::make_unique<ExportPanel> (engine, juce::File(), projectName, false);
    panel->setFormatForSnapshot (0);
    panel->setStemsForSnapshot (stems);
    panel->setNameTemplateForSnapshot (templ, now);
    preview = panel->namePreviewForSnapshot();
    resolved = panel->resolvedNameForSnapshot();
    return panel;
}

std::unique_ptr<juce::Component> makeExportPanelWithAdditions (AudioEngine& engine)
{
    auto panel = std::make_unique<ExportPanel> (engine, juce::File(), "Song", false, 0);
    panel->setAdditionsForSnapshot();
    return panel;
}

std::unique_ptr<juce::Component> makeExportPanelForTracks (AudioEngine& engine, const std::vector<int>& tracks)
{
    return std::make_unique<ExportPanel> (engine, juce::File(), "LYNX SHARE", false, 0, tracks);
}

juce::String exportFolderTemplateCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix)
{
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    folder.createDirectory();
    const auto before = ExportPanel::baseFolderAfterForCheck();
    {
        ExportPanel panel (engine, folder, "Song", false, 0);
        panel.setSize (620, panel.getHeight());
        panel.setExportFolder (folder);
        std::vector<juce::File> started;
        panel.startExportForCheck = [&started] (const juce::File& f) { started.push_back (f); };
        const auto when = juce::Time (2026, 10, 23, 22, 21, 0, 0, true);
        panel.setNameTemplateForSnapshot ("/BOUNCE/$project_D$day-M$month-Y$year", when);
        const auto wanted = folder.getChildFile ("BOUNCE").getChildFile ("Song_D23-M11-Y2026.wav");
        expect ("folder template writes without the dialog", panel.writesWithoutDialogForCheck());
        expect ("its target", panel.directTargetForCheck() == wanted, panel.directTargetForCheck().getFullPathName());
        expect ("the preview shows the whole path", panel.namePreviewForSnapshot().contains (wanted.getFullPathName()), panel.namePreviewForSnapshot());
        if (shotPrefix.isNotEmpty())
            for (const auto scale : { 1.0f, 1.5f })
            {
                const juce::File png (shotPrefix + (scale > 1.0f ? "-export-folder-name@150.png" : "-export-folder-name.png"));
                png.deleteFile();
                juce::FileOutputStream out (png);
                juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, scale), out);
            }
        // Export...: no file dialog, the file in BOUNCE (made), the export folder stays the one above it
        panel.clickExportForCheck();
        expect ("Export... started the export at once", started.size() == 1 && started.front() == wanted,
                started.empty() ? juce::String ("nothing") : started.front().getFullPathName());
        expect ("the BOUNCE folder was made", folder.getChildFile ("BOUNCE").isDirectory());
        expect ("the export folder stays (no BOUNCE/BOUNCE next time)", ExportPanel::baseFolderAfterForCheck() == folder,
                ExportPanel::baseFolderAfterForCheck().getFullPathName());
        panel.clickExportForCheck();
        expect ("a second export goes to the same file", started.size() == 2 && started.back() == wanted);
        // the file is there: asked first (Replace / Cancel), nothing started until then
        safewrite::replaceWithText (wanted, "x");
        panel.clickExportForCheck();
        auto* modal = juce::Component::getCurrentlyModalComponent();
        expect ("an existing file asks first", started.size() == 2 && dynamic_cast<juce::AlertWindow*> (modal) != nullptr);
        if (auto* alert = dynamic_cast<juce::AlertWindow*> (modal))
            delete alert;
        wanted.deleteFile();
        // a plain name keeps FL's order: the file dialog
        panel.setNameTemplateForSnapshot ("$project_$bpm", when);
        expect ("a plain name opens the file dialog", ! panel.writesWithoutDialogForCheck());
        expect ("its preview is the name alone", ! panel.namePreviewForSnapshot().contains (folder.getFullPathName()), panel.namePreviewForSnapshot());
        // rollup 0.1.32 step 2: round 190qo's extra (issue #215) takes every name the same way
        {
            const auto kept = saveextras::exportNoDialog();
            saveextras::setExportNoDialog (true);
            panel.setNameTemplateForSnapshot ("$project_$bpm", when);
            expect ("with the extra on a plain name writes without the dialog", panel.writesWithoutDialogForCheck());
            const auto before2 = started.size();
            panel.clickExportForCheck();
            expect ("Export... started it in the export folder", started.size() == before2 + 1 && started.back().getParentDirectory() == folder,
                    started.size() > before2 ? started.back().getFullPathName() : juce::String ("nothing"));
            saveextras::setExportNoDialog (kept);
        }
        panel.setExportFolder (before);
    }
    folder.getChildFile ("BOUNCE").deleteRecursively();
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

juce::String exportMidiCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix)
{
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    folder.createDirectory();
    const auto before = ExportPanel::baseFolderAfterForCheck();
    const auto& song = engine.getSong();
    {
        ExportPanel panel (engine, folder, "Song", false, 0);
        panel.setSize (panel.getWidth(), panel.getHeight());
        panel.setExportFolder (folder);
        // the MID button: the notes alone, a .mid, the audio settings greyed (FL's form), "Disk space: 0 B"
        panel.clickFormatSlotForCheck (midSlot);
        auto o = panel.optionsForCheck();
        expect ("MID alone", o.midiFile == 1, juce::String (o.midiFile));
        expect ("the format stays WAV for next time", o.format == exportopts::Format::wav);
        expect ("a .mid target", panel.directTargetForCheck().hasFileExtension ("mid"), panel.directTargetForCheck().getFileName());
        expect ("audio settings greyed", ! panel.audioSettingsEnabledForCheck());
        expect ("FL's Disk space: 0 B", exportopts::estimatedBytes (o, 60.0) == 0);
        expect ("FL's LastExportedFormats bit 7", exportopts::flLastExportedMask (o) == exportopts::flMidiBit);
        if (shotPrefix.isNotEmpty())
            for (const auto scale : { 1.0f, 1.5f })
            {
                const juce::File png (shotPrefix + (scale > 1.0f ? "-export-mid@150.png" : "-export-mid.png"));
                png.deleteFile();
                juce::FileOutputStream out (png);
                juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, scale), out);
            }
        // Export... with a folder in the name (no file dialog): the file is written at once, File › Export › MIDI file's notes
        const auto when = juce::Time (2026, 11, 17, 15, 0, 0, 0, true);
        panel.setNameTemplateForSnapshot ("/MIDI/$project", when);
        const auto target = folder.getChildFile ("MIDI").getChildFile ("Song.mid");
        target.deleteFile();
        expect ("writes without the dialog", panel.writesWithoutDialogForCheck());
        panel.clickExportForCheck();
        expect ("the .mid is written", target.existsAsFile(), target.getFullPathName());
        juce::String error;
        const auto notes = MidiFileIo::loadNotes (target, 0, error);
        auto songMode = song;
        songMode.mode = PlayMode::song;
        const auto wanted = exportopts::midiExportNotes (songMode).size();
        expect ("its notes are the MIDI export's", notes.has_value() && notes->size() == wanted,
                juce::String (notes.has_value() ? (int) notes->size() : -1) + " of " + juce::String ((int) wanted) + " " + error);
        // back on WAV: the MID tick = a .mid as well (bit 7 beside WAV's bit 3), the audio settings back
        panel.clickFormatSlotForCheck (0);
        expect ("WAV again, no MIDI", panel.optionsForCheck().midiFile == 0 && panel.optionsForCheck().format == exportopts::Format::wav);
        expect ("audio settings back", panel.audioSettingsEnabledForCheck());
        expect ("the MID tick is offered", panel.alsoMidiEnabledForCheck());
        panel.setAlsoMidiForCheck (true);
        o = panel.optionsForCheck();
        expect ("WAV + MID", o.midiFile == 2 && o.format == exportopts::Format::wav, juce::String (o.midiFile));
        expect ("FL mask WAV + MID", exportopts::flLastExportedMask (o) == (0x8u | exportopts::flMidiBit));
        expect ("the main file stays .wav", juce::String (exportopts::fileExtension (o)) == ".wav");
        if (shotPrefix.isNotEmpty())
        {
            const juce::File png (shotPrefix + "-export-wav-also-mid.png");
            png.deleteFile();
            juce::FileOutputStream out (png);
            juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f), out);
        }
        panel.setExportFolder (before);
    }
    {
        // a list of mixer tracks (FL's "Render mixer tracks" form): audio only, the MID button off
        ExportPanel panel (engine, juce::File(), "Song", false, -1, { 1 });
        expect ("no MID for mixer track renders", ! panel.alsoMidiEnabledForCheck());
    }
    folder.getChildFile ("MIDI").deleteRecursively();
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

std::shared_ptr<juce::Component> exportWithVideoForCheck (AudioEngine& engine, const juce::File& file)
{
    // (not persistent: the user's kept choices stay; no window around it, so it stays when startExport closes its window)
    auto panel = std::make_shared<ExportPanel> (engine, file.getParentDirectory(), "Song", false, 0);
    exportopts::Options o;
    o.tail = exportopts::TailMode::cut;
    panel->exportWithVideoForCheck (o, file);
    return panel;
}

juce::String videoMessageForCheck() { return lastVideoMessage; }

std::shared_ptr<juce::Component> exportSectionsForCheck (AudioEngine& engine, const juce::File& file)
{
    auto panel = std::make_shared<ExportPanel> (engine, file.getParentDirectory(), "Song", false, 0);
    exportopts::Options o;
    o.tail = exportopts::TailMode::cut;
    o.sections = true;
    panel->exportWithVideoForCheck (o, file);
    return panel;
}

juce::String exportSectionsCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix)
{
    using namespace exportopts;
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    const auto picture = [&shotPrefix] (juce::Component& c, const juce::String& name) {
        if (shotPrefix.isEmpty())
            return;
        const juce::File png (shotPrefix + name);
        png.deleteFile();
        juce::FileOutputStream out (png);
        juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f), out);
    };
    const auto kept = engine.getSong();
    const auto before = ExportPanel::baseFolderAfterForCheck();
    const auto dir = folder.getChildFile ("sections");
    dir.deleteRecursively();
    dir.createDirectory();
    auto song = kept;
    song.bpm = 120.0;
    song.mode = PlayMode::song;
    song.playlist.clear();
    if (song.patterns.empty())
        song.patterns.emplace_back();
    song.playlist.push_back ({});
    song.playlist.back().length = 8 * song.barTicks(); // 16 s
    song.video.rate = { 25, 1, false };
    song.video.startTimecode = 3600.0;
    song.videoTracks.clear();
    song.videoTracks.resize (1);
    videotrack::addClip (song.videoTracks[0], "/nowhere/film.mp4", 0.0, 9.0, 1); // (nothing to see in the last section)
    song.markers().clear();
    const auto bar = song.barTicks();
    song.sections() = { { 0, bar, "Rain", 0 }, { bar, bar, "", 0 }, { 2 * bar, bar, "Rain", 0 }, { 6 * bar, bar, "Door/slam", 0 } };
    for (std::size_t i = 0; i < song.sections().size(); ++i)
        song.sections()[i].uid = i + 1;
    for (const auto& [at, name] : { std::pair (0, "Footsteps"), std::pair (3, "Rain") })
    {
        Marker m;
        m.tick = at * bar;
        m.name = name;
        song.addMarker (m);
    }
    engine.setSong (song);
    Options o;
    o.songSections = true;
    o.nameTemplate = "$section";
    const auto tr1 = tr ("Files:") + " ";
    {
        ExportPanel panel (engine, dir, "Song", false, 0);
        panel.setExportFolder (dir);
        panel.setSectionsForCheck (o, true, {});
        auto got = panel.sectionsLineForCheck (true);
        expect ("every section comes in ticked", got == tr ("All") + " | " + tr1 + "Rain.wav, Section 2.wav, Rain 2.wav, Door_slam.wav", got);
        got = panel.sectionsLineForCheck (false);
        expect ("the other split's button is off", got.startsWith (tr ("All") + " (off)"), got);
        const auto rows = panel.sectionRowsForCheck (true);
        expect ("the list", rows.size() == 4 && rows[1].name == "Section 2" && rows[1].start == "01:00:02:00" && rows[1].length == "0:02.0" && rows[1].on,
                rows.size() == 4 ? rows[1].name + " " + rows[1].start + " " + rows[1].length : juce::String ((int) rows.size()));
        // the list's texts: none is cut, and it needs one tick for OK
        std::vector<bool> answer;
        auto list = sectionpicker::make (rows, [&answer] (std::vector<bool> on) { answer = std::move (on); });
        const auto button = [&list] (const char* id) { return dynamic_cast<juce::Button*> (list->findChildWithID (id)); };
        button ("sections.none")->onClick();
        expect ("OK needs a tick", ! button ("sections.ok")->isEnabled());
        button ("sections.all")->onClick();
        picture (*list, "-list.png");
        button ("sections.ok")->onClick();
        expect ("the list's answer", answer == std::vector<bool> { true, true, true, true });

        panel.setSectionsForCheck (o, true, { true, false, true, true });
        got = panel.sectionsLineForCheck (true);
        expect ("one left out: the others keep their names", got == tr ("{0} of {1}", { "3", "4" }) + "... | " + tr1 + "Rain.wav, Rain 2.wav, Door_slam.wav", got);
        expect ("kept in the song", engine.getSong().sections()[1].notExported && ! engine.getSong().sections()[0].notExported);
        engine.undo();
        expect ("undone in one step", ! engine.getSong().sections()[1].notExported);
        panel.setSectionsForCheck (o, true, { false, false, false, false });
        got = panel.sectionsLineForCheck (true);
        expect ("no tick: nothing to export, and it says so", got.startsWith (tr ("{0} of {1}", { "0", "4" })) && got.endsWith ("| " + tr ("No section is ticked: choose at least one")), got);
        auto plain = o;
        plain.nameTemplate = "$project";
        panel.setSectionsForCheck (plain, true, { false, true, false, true });
        got = panel.sectionsLineForCheck (true);
        expect ("without the wildcard as before, with their numbers", got.endsWith (tr1 + "Song - 02 Section 2.wav, Song - 04 Door_slam.wav"), got);
        plain.songSections = false;
        plain.nameTemplate = "$section mix";
        panel.setSectionsForCheck (plain, true, {});
        expect ("one file: Song", panel.resolvedNameForSnapshot() == "Song mix", panel.resolvedNameForSnapshot());
    }
    // the project's file: the ticks, and what an older LYNX reads
    {
        auto s = engine.getSong();
        s.markers()[1].notExported = true;
        s.setStartNotExported (true);
        const auto json = ProjectFile::toJson (s);
        juce::String error;
        const auto back = ProjectFile::fromJson (json, error);
        const auto was = [] (const Song& x) { return x.markers()[1].notExported && ! x.markers()[0].notExported && x.startNotExported() && x.sections()[0].notExported && ! x.sections()[1].notExported; };
        expect ("the ticks are saved with the project", back.has_value() && was (s) && was (*back), error);
        const auto arrangement = lynx::safejson::parse (json)["arrangements"][0];
        expect ("the markers and sections are written as before", arrangement["markers"][1].size() == 4 && arrangement["sections"][0].size() == 5);
        for (auto& m : s.markers())
            m.notExported = false;
        for (auto& x : s.sections())
            x.notExported = false;
        s.setStartNotExported (false);
        expect ("nothing is written while all are ticked", ! ProjectFile::toJson (s).contains ("NotExported"));
    }
    // no file over another: a section called as a stem of the one before it, and a video the project itself uses
    {
        auto s = song;
        if (s.mixer.size() > 1)
        {
            s.mixer[1].name = "Bass";
            s.sections()[0].name = "Rain";
            s.sections()[1].name = exportopts::stemFileName ("Rain", 1, "Bass", "");
            auto stems = o;
            stems.stems = Stems::mixerTracks;
            stems.stemsIncludeMaster = true;
            juce::StringArray names;
            for (const auto& item : planStemExport (s, stems, dir.getChildFile ("$section.wav"), { 1 }).items)
                names.add (item.file.getFileName());
            auto once = names;
            once.removeDuplicates (true);
            expect ("a stem and a section's mix never share a file", names.size() == 8 && once.size() == names.size(), names.joinIntoString (", "));
        }
        s.videoTracks[0].clips[0].path = dir.getChildFile ("Rain 2.mp4").getFullPathName().toStdString();
        const auto videos = videoFilesFor (s, { dir.getChildFile ("Rain.wav"), dir.getChildFile ("Rain 2.wav"), dir.getChildFile ("Rain 2 (video).wav") });
        const auto got = videos[0].getFileName() + ", " + videos[1].getFileName() + ", " + videos[2].getFileName();
        expect ("the project's own video is never written over, nor one section's by another's", got == "Rain.mp4, Rain 2 (video).mp4, Rain 2 (video) 2.mp4", got);
    }
    // every section ends as a video, as one without a clip, or as an error: a lost length or an unwritten file is never silent
    {
        const auto plan = planStemExport (song, o, dir.getChildFile ("$section.wav"));
        std::map<std::size_t, StemRunStats::Mix> mixes;
        for (std::size_t i = 0; i < plan.items.size(); ++i)
            mixes[i] = { 48000, 0 };
        const auto said = [&] (std::vector<char> made, const std::map<std::size_t, StemRunStats::Mix>& known) {
            const auto r = sectionVideos (plan, made, known);
            return juce::String ((int) r.videos.size()) + " | " + r.without.joinIntoString (", ") + " | " + r.lost.joinIntoString (", ");
        };
        auto got = said ({ 1, 1, 1, 1 }, mixes);
        expect ("three sections have a video, one shows none", got == "3 | Door_slam | ", got);
        got = said ({ 1, 1, 1, 1 }, {});
        expect ("no length known: each missing video is named", got == "0 | Door_slam | Rain.mp4, Section 2.mp4, Rain 2.mp4", got);
        got = said ({ 1, 0, 1, 1 }, mixes);
        expect ("a section whose audio was not written is named", got == "2 | Door_slam | Section 2.mp4", got);
    }
    // the videos beside them, and the question before files are replaced
    if (findFfmpeg().existsAsFile())
    {
        const auto file = [&dir] (const char* name) { return dir.getChildFile (name); };
        for (const auto* name : { "Rain.wav", "Section 2.wav", "Rain 2.wav", "Rain.mp4", "Door_slam.mp4", "Song.mid" })
            file (name).replaceWithText ("x");
        ExportPanel panel (engine, dir, "Song", false, 0);
        panel.setExportFolder (dir);
        o.withVideo = true;
        o.midiFile = 2;
        panel.setSectionsForCheck (o, true, { true, false, true, true });
        auto got = panel.videoLineForCheck (o);
        expect ("a video beside each section", got == "[x]", got);
        expect ("the MIDI file is counted by itself", panel.summaryForCheck().contains (tr ("MIDI: {0}", { tr ("{0} file(s)", { "1" }) })), panel.summaryForCheck());
        expect ("two of the three show the film", panel.summaryForCheck().contains (tr ("Video: {0}", { tr ("{0} file(s)", { "2" }) })), panel.summaryForCheck());
        picture (panel, "-window.png");
        auto started = 0;
        panel.startExportForCheck = [&started] (const juce::File&) { ++started; };
        panel.exportForCheck (o, file ("$section.wav"), file ("$section.wav"), true);
        auto* alert = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
        const auto wanted = replacequestion::text ({ file ("Rain.wav"), file ("Rain 2.wav"), file ("Rain.mp4"), file ("Song.mid") }, {});
        expect ("the question names every file that is there, not the one left out", alert != nullptr && started == 0 && replacequestion::last == wanted, replacequestion::last);
        delete alert;
        auto stems = o;
        stems.stems = Stems::mixerTracks;
        got = panel.videoLineForCheck (stems);
        expect ("not with stems", got == "[x] (off) " + tr ("Not with stems"), got);
    }
    engine.setSong (kept);
    {
        ExportPanel panel (engine, juce::File(), "Song", false, 0);
        panel.setExportFolder (before);
    }
    dir.deleteRecursively();
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

// Issue #579 (round 193c): the one question before an export replaces files the save dialog did not ask about
juce::String exportReplaceCheck (AudioEngine& engine, const juce::File& folder, const juce::String& shotPrefix)
{
    using namespace exportopts;
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    const auto kept = engine.getSong();
    const auto before = ExportPanel::baseFolderAfterForCheck();
    const auto dir = folder.getChildFile ("replace");
    dir.deleteRecursively();
    dir.createDirectory();
    const auto file = [&dir] (const char* name) { return dir.getChildFile (name); };
    auto song = kept;
    song.bpm = 120.0;
    song.mode = PlayMode::song;
    song.playlist.clear();
    song.videoTracks.clear();
    song.videoTracks.resize (1);
    videotrack::addClip (song.videoTracks[0], "/nowhere/holiday.mp4", 0.0, 4.0, 1);
    if (song.patterns.empty())
        song.patterns.emplace_back();
    song.playlist.push_back ({});
    song.playlist.back().length = song.barTicks();
    song.mixer = Song::defaultMixer (3);
    song.mixer[1].name = "Vox";
    song.mixer[2].name = "Bass";
    ChannelDef c;
    c.instrument = InstrumentKind::sampler;
    c.samplePath = file ("Song - 2 Bass.wav").getFullPathName().toStdString();
    c.mixerTrack = 2;
    song.channels.push_back (c);
    engine.setSong (song);
    // the question's text (nothing is started until it is answered), or "" when the export started at once
    const auto question = [&] (const Options& o, const juce::File& main, const juce::File& asked, bool video, const char* shot = nullptr) {
        ExportPanel panel (engine, juce::File(), "Song", false, 0);
        auto started = 0;
        panel.startExportForCheck = [&started] (const juce::File&) { ++started; };
        panel.exportForCheck (o, main, asked, video);
        auto* alert = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
        if (alert == nullptr)
            return juce::String (started == 1 ? "" : "neither a question nor an export");
        juce::String text;
        const auto first = alert->createKeyboardFocusTraverser()->getDefaultComponent (alert);
        if (started != 0)
            text = "started before the answer";
        else if (alert->getNumButtons() != 2 || first != alert->getButton (1) || alert->getButton (1)->getButtonText() != tr ("Cancel")
                 || alert->getButton (0)->isRegisteredForShortcut (juce::KeyPress (juce::KeyPress::returnKey)))
            text = "Cancel is not what Enter presses";
        else
            text = replacequestion::last;
        if (shotPrefix.isNotEmpty() && shot != nullptr)
        {
            const juce::File png (shotPrefix + shot);
            png.deleteFile();
            juce::FileOutputStream out (png);
            juce::PNGImageFormat().writeImageToStream (alert->createComponentSnapshot (alert->getLocalBounds()), out);
        }
        delete alert;
        return text;
    };
    const auto many = [&] (std::vector<juce::File> files) { return replacequestion::text (files, ExportPanel::usedByProjectForCheck (song)); };
    Options o;
    o.moreFormats = (1u << (int) Format::flac) | (1u << (int) Format::mp3);
    o.midiFile = 2;
    const auto withVideo = findFfmpeg().existsAsFile();
    const auto main = file ("mix.wav");
    expect ("nothing there: no question", question (o, main, main, true).isEmpty());
    main.replaceWithText ("x");
    expect ("only the file the save dialog asked about: no question", question (o, main, main, true).isEmpty());
    expect ("the same file when no dialog asked", question (o, main, {}, true) == many ({ main }));
    file ("mix.flac").replaceWithText ("x");
    file ("mix.ogg").replaceWithText ("x"); // (not ticked)
    auto got = question (o, main, main, true);
    expect ("an \"Also save\" file", got == many ({ file ("mix.flac") }), got);
    file ("mix.mp3").replaceWithText ("x");
    file ("mix.mid").replaceWithText ("x");
    file ("mix.mp4").replaceWithText ("x");
    std::vector<juce::File> all { file ("mix.mp3"), file ("mix.flac") };
    if (withVideo)
        all.push_back (file ("mix.mp4"));
    all.push_back (file ("mix.mid"));
    got = question (o, main, main, true, "-replace.png");
    expect ("every file in one question, the chosen one left out", got == many (all), got);
    got = question (o, main, main, false);
    expect ("no video when it is not ticked", ! got.contains ("mix.mp4"), got);
    // stems: written over as before, but not a file the project plays
    Options stems;
    stems.stems = Stems::mixerTracks;
    const auto base = file ("Song.wav");
    file ("Song - 1 Vox.wav").replaceWithText ("x");
    const auto plan = planStemExport (song, stems, base, {});
    auto own = false;
    for (const auto& i : plan.items)
        own = own || i.file == file ("Song - 2 Bass.wav");
    expect ("the stem has the sample's name", own, plan.items.empty() ? juce::String ("no stems") : plan.items.back().file.getFileName());
    expect ("last time's stems: no question", question (stems, base, base, false).isEmpty());
    file ("Song - 2 Bass.wav").replaceWithText ("x");
    got = question (stems, base, base, false, "-replace-stem.png");
    expect ("a stem that is the project's own sample", got == many ({ file ("Song - 2 Bass.wav") }) && got.contains (tr ("used by this project")), got);
    engine.setSong (kept);
    {
        ExportPanel panel (engine, juce::File(), "Song", false, 0);
        panel.setExportFolder (before);
    }
    dir.deleteRecursively();
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

// Issue #579 (round 193c): the Export window's line for the video, for every reason it can give
juce::String exportVideoWindowCheck (AudioEngine& engine, const juce::String& shotPrefix)
{
    using namespace exportopts;
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, const juce::String& got, const juce::String& wanted) {
        if (got != wanted)
            failed.add (juce::String (what) + ": \"" + got + "\" instead of \"" + wanted + "\"");
    };
    const auto kept = engine.getSong();
    auto song = kept;
    song.bpm = 120.0;
    song.mode = PlayMode::song;
    song.loopStart = song.loopEnd = 0;
    song.playlist.clear();
    song.videoTracks.clear();
    if (song.patterns.empty())
        song.patterns.emplace_back();
    song.currentPattern = 0;
    song.patterns[0].notes.clear();
    Note note;
    note.length = ppq / 4;
    song.patterns[0].notes.push_back (note);
    Clip music;
    music.length = 4 * song.barTicks(); // 8 s
    song.playlist.push_back (music);
    Options o;
    const auto line = [&] (const Song& s, const Options& with, bool inRealTime = false) {
        engine.setSong (s);
        ExportPanel panel (engine, juce::File(), "Song", false, 0);
        return panel.videoLineForCheck (with, inRealTime);
    };
    expect ("a project without a video", line (song, o), "-");
    song.videoTracks.resize (1);
    videotrack::addClip (song.videoTracks[0], "/nowhere/holiday.mov", 1.0, 20.0, 1);
    hideFfmpegForTests (true);
    expect ("without FFmpeg", line (song, o), "[ ] (off) " + tr ("Needs FFmpeg") + " (Get FFmpeg)");
    hideFfmpegForTests (false);
    if (findFfmpeg().existsAsFile())
    {
        expect ("a song with a video", line (song, o), "[ ]");
        o.withVideo = true;
        expect ("ticked", line (song, o), "[x]");
        expect ("real time", line (song, o, true), "[x] (off) " + tr ("Not in real time"));
        auto other = o;
        other.midiFile = 1;
        expect ("MIDI alone", line (song, other), "[x] (off) " + tr ("Not with MIDI alone"));
        other = o;
        other.range = Range::pattern;
        expect ("a single pattern", line (song, other), "[x] (off) " + tr ("Not for a single pattern"));
        other = o;
        other.stems = Stems::mixerTracks;
        expect ("stems", line (song, other), "[x] (off) " + tr ("Not with stems"));
        auto marked = song;
        for (const auto bar : { 0, 2 })
        {
            Marker m;
            m.tick = bar * song.barTicks();
            m.name = "Part";
            marked.addMarker (m);
        }
        other = o;
        other.sections = true;
        {
            engine.setSong (marked);
            ExportPanel panel (engine, juce::File(), "Song", false, 0);
            expect ("a file per section, each with its video (discussion #404)", panel.videoLineForCheck (other), "[x]");
        }
        auto part = song;
        part.loopStart = 0;
        part.loopEnd = song.barTicks() / 4; // 0..0.5 s, before the video
        other = o;
        other.range = Range::selection;
        expect ("a selection without a video", line (part, other), "[x] (off) " + tr ("No video in this range"));
        part.loopStart = 5 * song.barTicks(); // after the music
        part.loopEnd = 6 * song.barTicks();
        expect ("a selection without music", line (part, other), "[x] " + tr ("No sound: no music in this range"));
        auto silent = song;
        silent.playlist.clear();
        silent.patterns[0].notes.clear();
        engine.setSong (silent);
        {
            ExportPanel panel (engine, juce::File(), "Song", false, 0);
            if (panel.optionsForCheck().range != Range::song)
                failed.add ("a project of videos alone does not open on the song");
            expect ("no music at all", panel.videoLineForCheck (o), "[x] " + tr ("No sound: no music in this range"));
            panel.setSize (panel.getWidth(), panel.getHeight());
            if (shotPrefix.isNotEmpty())
            {
                const juce::File png (shotPrefix + "-export-video.png");
                png.deleteFile();
                juce::FileOutputStream out (png);
                juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f), out);
            }
            // the choice is kept with the others, also by a project without a video
            panel.clickVideoForCheck (true);
            if (! fromText (toText (panel.optionsForCheck())).withVideo || juce::String (toText (Options {})).contains ("withVideo"))
                failed.add ("the choice is not kept with the export's settings");
        }
        silent.videoTracks.clear();
        engine.setSong (silent);
        ExportPanel panel (engine, juce::File(), "Song", false, 0);
        panel.videoLineForCheck (o);
        panel.clickVideoForCheck (false);
        if (! panel.optionsForCheck().withVideo)
            failed.add ("a project without a video changes the kept choice");
    }
    engine.setSong (kept);
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

juce::String exportTracksWindowCheck (AudioEngine& engine, const juce::File& recordings, const juce::String& shotPrefix)
{
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    engine.setRecordingTarget (recordings, "Song");
    const auto before = ExportPanel::baseFolderAfterForCheck();
    {
        ExportPanel panel (engine, juce::File(), "LYNX SHARE", false, -1, { 5, 2 });
        panel.setSize (620, panel.getHeight());
        std::vector<juce::File> started;
        panel.startExportForCheck = [&started] (const juce::File& f) { started.push_back (f); };
        expect ("no file dialog", panel.writesWithoutDialogForCheck());
        const auto target = panel.directTargetForCheck();
        expect ("WAV", target.hasFileExtension ("wav"), target.getFileName());
        expect ("the recordings folder", target.getParentDirectory() == recordings, target.getFullPathName());
        // "Song_2026-11-25 15-20-58_$track" ($track is each file's insert)
        expect ("FL's recording name", target.getFileNameWithoutExtension().startsWith ("Song_2") && target.getFileNameWithoutExtension().endsWith ("_$track")
                                           && target.getFileNameWithoutExtension().length() == juce::String ("Song_2026-11-25 15-20-58_$track").length(),
                target.getFileName());
        if (shotPrefix.isNotEmpty())
            for (const auto scale : { 1.0f, 1.5f })
            {
                const juce::File png (shotPrefix + (scale > 1.0f ? "-1-render-window@150.png" : "-1-render-window.png"));
                png.deleteFile();
                juce::FileOutputStream out (png);
                juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, scale), out);
            }
        panel.clickExportForCheck();
        expect ("Start started it", started.size() == 1 && started.front().getParentDirectory() == recordings);
        expect ("the recordings folder was made", recordings.isDirectory());
        expect ("the Export window's folder is left alone", ExportPanel::baseFolderAfterForCheck() == before);
        // the files: one per insert, the Master's too, "_2" for a second insert of the same name
        auto song = engine.getSong();
        song.mixer[2].name = song.mixer[5].name = "Vox";
        exportopts::Options o;
        o.stems = exportopts::Stems::mixerTracks;
        o.stemsIncludeMaster = true;
        const auto plan = planStemExport (song, o, recordings.getChildFile ("Song_x_$track.wav"), { 0, 2, 5 });
        juce::StringArray names;
        for (const auto& i : plan.items)
            names.add (i.file.getFileName());
        expect ("the files' names", names == juce::StringArray { "Song_x_Master.wav", "Song_x_Vox.wav", "Song_x_Vox_2.wav" }, names.joinIntoString (" | "));
    }
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}

std::unique_ptr<juce::Component> makeClipRenderPanel (AudioEngine& engine)
{
    auto mode = std::make_shared<ClipRenderMode>();
    mode->pattern = true;
    mode->song = engine.getSong();
    mode->button = trc ("@render button: Start");
    mode->onRender = [] (const exportopts::Options&) {};
    return std::make_unique<ExportPanel> (engine, juce::File(), "LYNX SHARE", false, -1, std::vector<int> {}, std::move (mode));
}

void showExportDialogForTracks (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName,
                                const std::vector<int>& tracks, TrackRenderDone afterRender)
{
    juce::DialogWindow::LaunchOptions options;
    auto panel = std::make_unique<ExportPanel> (engine, suggestedFolder, suggestedName.isNotEmpty() ? suggestedName : "LYNX SHARE", true, -1, tracks);
    panel->afterRender = std::move (afterRender);
    options.content.setOwned (fitContentToScreen (std::move (panel)).release());
    options.dialogTitle = tr ("Render mixer tracks to audio files");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
        keepAboveMainWindow (*dialog);
}

void showMasterDialog (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& projectName)
{
    // FL: "Can't master while recording" (FUN_00edf6a0); the file is "<project> (mastered)" (FUN_00edfda0)
    if (engine.isRecording())
    {
        warn (tr ("Can't master while recording"), tr ("Mastering isn't possible while recording.\nPlease stop recording to master the project."));
        return;
    }
    juce::DialogWindow::LaunchOptions options;
    auto panel = std::make_unique<ExportPanel> (engine, suggestedFolder, (projectName.isNotEmpty() ? projectName : juce::String ("LYNX SHARE")) + " (mastered)", true);
    panel->enableMaster();
    options.content.setOwned (fitContentToScreen (std::move (panel)).release());
    options.dialogTitle = tr ("Master");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
        keepAboveMainWindow (*dialog);
}

juce::String exportAudioNow (AudioEngine& engine, int format, const juce::File& file, double& seconds, float& peak)
{
    using namespace exportopts;
    if (format < 0 || format >= offeredFormats())
        return "That format cannot be written on this system";
    // the Export window's remembered choices for that one format, the range as the window would pick it
    auto o = withSingleFormat (withOfferedFormats (fromText (exportSettingsFile().loadFileAsString().toStdString())), (Format) format);
    const auto& song = engine.getSong();
    o.stems = Stems::none;
    o.sections = o.songSections = false;
    o.range = song.mode == PlayMode::song && songwrap::arranged (song) ? Range::song : Range::pattern;
    o.showWhenDone = false;
    file.getParentDirectory().createDirectory();
    engine.capturePluginStates(); // (new plugin instances from the saved states, as the command-line exports render)
    ExportJob job (song, o, file);
    juce::String error;
    if (! job.run ([] (double) { return true; }, error))
        return error.isNotEmpty() ? error : juce::String ("The export failed");
    seconds = job.getMusicSeconds();
    peak = job.getPeak();
    return {};
}

namespace
{
// the song (or the pattern, as the Export window picks the range) in one format, with the window's remembered choices
exportopts::Options quickOptions (const AudioEngine& engine, int format)
{
    using namespace exportopts;
    auto o = withSingleFormat (withOfferedFormats (fromText (exportSettingsFile().loadFileAsString().toStdString())), (Format) format);
    const auto& song = engine.getSong();
    o.stems = Stems::none;
    o.sections = o.songSections = false;
    o.range = song.mode == PlayMode::song && songwrap::arranged (song) ? Range::song : Range::pattern;
    o.showWhenDone = false;
    return o;
}
} // namespace

void exportAudioQuick (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName, int format)
{
    if (format < 0 || format >= offeredFormats())
    {
        showExportDialog (engine, suggestedFolder, suggestedName, format);
        return;
    }
    static juce::File lastQuickFolder; // (this session's last folder for the quick saves)
    static std::unique_ptr<juce::FileChooser> chooser;
    const auto folder = lastQuickFolder.isDirectory() ? lastQuickFolder
                        : suggestedFolder.isDirectory() ? suggestedFolder
                                                        : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    const auto extension = juce::String (exportopts::extension ((exportopts::Format) format));
    const auto name = suggestedName.isNotEmpty() ? suggestedName : juce::String ("LYNX SHARE");
    chooser = lynx::ui::makeFileChooser (tr ("Save the song as a file"), folder.getChildFile (name + extension), "*" + extension);
    auto* enginePtr = &engine;
    lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                             [enginePtr, format, extension] (const juce::FileChooser& fc) {
                                 auto file = fc.getResult();
                                 if (file == juce::File())
                                     return;
                                 const auto asked = file;
                                 if (! file.hasFileExtension (extension))
                                     file = file.withFileExtension (extension);
                                 lastQuickFolder = file.getParentDirectory();
                                 const auto write = [enginePtr, format, file] {
                                     auto& e = *enginePtr;
                                     const auto o = quickOptions (e, format);
                                     if (exportdone::beforeExport) // (round 190zn, issue #517)
                                         exportdone::beforeExport();
                                     e.capturePluginStates(); // the copy carries the current plugin state
                                     auto liveHold = LiveExportHold::open (e); // (round 190jb: FL renders with the plugins that play)
                                     auto job = std::make_unique<ExportJob> (e.getSong(), o, file);
                                     job->setExtraData (true);
                                     auto* thread = new ExportThread (std::move (job), file);
                                     thread->liveHold = std::move (liveHold);
                                     thread->launchThread();
                                 };
                                 if (file != asked && file.existsAsFile()) // (typed without the extension: the dialog asked about another name)
                                     replacequestion::open (tr ("Export audio"), { file }, {}, write);
                                 else
                                     write();
                             });
}

void startWindowExportForCheck (AudioEngine& engine, const exportopts::Options& options, const juce::File& file, std::function<void (bool)> done,
                                bool hold)
{
    // (ExportPanel::startExport's plain export, with a `done` instead of the result's hint)
    if (exportdone::beforeExport)
        exportdone::beforeExport();
    engine.capturePluginStates();
    auto liveHold = hold ? LiveExportHold::open (engine) : nullptr;
    auto job = std::make_unique<ExportJob> (engine.getSong(), options, file);
    job->setExtraData (true);
    auto* thread = new ExportThread (std::move (job), file, std::move (done));
    thread->liveHold = std::move (liveHold);
    thread->launchThread();
}

void showExportDialog (AudioEngine& engine, const juce::File& suggestedFolder, const juce::String& suggestedName, int format)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (fitContentToScreen (std::make_unique<ExportPanel> (engine, suggestedFolder, suggestedName.isNotEmpty() ? suggestedName : "LYNX SHARE", true, format)).release());
    options.dialogTitle = tr ("Export audio");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
        keepAboveMainWindow (*dialog);
}
} // namespace lynx

namespace lynx
{
// Issue #355 (round 190td): the preset row's Update and Rename..., and the "modified" mark (also --selftest "details190td")
juce::String exportPresets355Check (AudioEngine& engine, const juce::String& shotPrefix)
{
    juce::StringArray failed;
    const auto expect = [&failed] (const char* what, bool ok, const juce::String& detail = {}) {
        if (! ok)
            failed.add (juce::String (what) + (detail.isEmpty() ? juce::String() : " (" + detail + ")"));
    };
    ExportPanel panel (engine, juce::File(), "Song", false, 0);
    panel.setAdditionsForSnapshot(); // (two presets, "Stems for mixing" chosen; nothing is written: not persistent)
    panel.setSize (620, panel.getHeight());
    const auto stems = panel.presetsForCheck();
    expect ("the preset is chosen", panel.chosenPresetForCheck() == "Stems for mixing", panel.chosenPresetForCheck());
    expect ("not modified: no mark, Update off", ! panel.modifiedShownForCheck() && ! panel.updateEnabledForCheck());
    const auto normalizeBefore = panel.optionsForCheck().normalize;
    panel.setNormalizeForCheck (! normalizeBefore);
    expect ("a changed choice keeps the preset chosen", panel.chosenPresetForCheck() == "Stems for mixing", panel.chosenPresetForCheck());
    expect ("... with the modified mark and Update on", panel.modifiedShownForCheck() && panel.updateEnabledForCheck());
    if (shotPrefix.isNotEmpty())
        for (const auto scale : { 1.0f, 1.5f })
        {
            const juce::File png (shotPrefix + (scale > 1.0f ? "-355-modified@150.png" : "-355-modified.png"));
            png.deleteFile();
            juce::FileOutputStream out (png);
            juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, scale), out);
        }
    panel.updatePresetForCheck();
    const auto& after = panel.presetsForCheck();
    const auto it = std::find_if (after.begin(), after.end(), [] (const exportopts::Preset& p) { return p.name == "Stems for mixing"; });
    expect ("Update keeps the change in the preset", it != after.end() && it->options.normalize == ! normalizeBefore);
    expect ("... the other preset untouched", after.size() == stems.size());
    expect ("... and the mark goes", ! panel.modifiedShownForCheck() && ! panel.updateEnabledForCheck());
    panel.renamePresetTo ("Stems for mixing", "  Stems (final)  ");
    const auto& renamed = panel.presetsForCheck();
    expect ("Rename: the new name, the same choices",
            std::any_of (renamed.begin(), renamed.end(), [&] (const exportopts::Preset& p) { return p.name == "Stems (final)" && p.options.normalize == ! normalizeBefore; })
                && std::none_of (renamed.begin(), renamed.end(), [] (const exportopts::Preset& p) { return p.name == "Stems for mixing"; }));
    expect ("... still chosen", panel.chosenPresetForCheck() == "Stems (final)", panel.chosenPresetForCheck());
    if (shotPrefix.isNotEmpty())
        for (const auto scale : { 1.0f, 1.5f })
        {
            const juce::File png (shotPrefix + (scale > 1.0f ? "-355-renamed@150.png" : "-355-renamed.png"));
            png.deleteFile();
            juce::FileOutputStream out (png);
            juce::PNGImageFormat().writeImageToStream (panel.createComponentSnapshot (panel.getLocalBounds(), true, scale), out);
        }
    return failed.isEmpty() ? juce::String ("OK") : "ERROR " + failed.joinIntoString ("; ");
}
} // namespace lynx
