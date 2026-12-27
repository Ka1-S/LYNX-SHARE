#include "ui/ProjectLoading.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

#include "core/FileReads.h"
#include "core/FlPluginDb.h"
#include "core/LoadTrace.h"
#include "flp/Flp.h"
#include "core/AlsImport.h"
#include "core/LmmsImport.h"
#include "core/DawProject.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/Toolbar.h"

namespace lynx
{
namespace
{
std::atomic<bool> running { false };

// round 190wx: the reading step (parse, import, decode the samples) on its own state, so a cancelled open lets it finish
// on its own while the project you had is used again at once; the next open's reading waits for it (one at a time)
struct PrepareState
{
    AudioEngine::PreparedFlp prepared;
    std::atomic<bool> done { false };
    std::atomic<bool> cancel { false }; // (round 191d, B19: the reading stops at its next step; see prepareFlpImport)
};
std::mutex prepareMutex;
std::condition_variable prepareIdle;
int preparesRunning = 0;

// (round 193c: with a limit. One that hangs on a drive that doesn't answer owns, or shares, all it touches but the engine's
// sample library, which stays as long as it reads: core/FileReads.h)
bool waitForPrepares (int ms)
{
    std::unique_lock<std::mutex> lock (prepareMutex);
    return prepareIdle.wait_for (lock, std::chrono::milliseconds (ms), [] { return preparesRunning == 0; });
}
void beginPrepare()
{
    (void) waitForPrepares (3000); // (a cancelled open still reading)
    const std::lock_guard<std::mutex> lock (prepareMutex);
    ++preparesRunning;
}

class LoadPanel;
LoadPanel* current = nullptr; // message thread

class LoadPanel final : public juce::Component, private juce::Timer
{
public:
    LoadPanel (juce::Component& parent, AudioEngine& e, juce::File f, std::function<void (bool, const juce::String&)> d)
        : engine (e), file (std::move (f)), done (std::move (d))
    {
        running = true;
        current = this;
        loadtrace::begin (file.getFullPathName().toStdString());
        loadtrace::stage (0.0, 0.02, TR_NOOP ("Reading the project..."));
        setWantsKeyboardFocus (true);
        setAlwaysOnTop (true);
        parent.addAndMakeVisible (this);
        setBounds (parent.getLocalBounds());
        grabKeyboardFocus();
        engine.stop();
        skipButton.setButtonText (tr ("Continue without it"));
        skipButton.onClick = [this] {
            PluginHost::skipStartingModules(); // its plugins become missing: LYNX substitutes play their slots
            skipButton.setVisible (false);
        };
        addChildComponent (skipButton);
        // round 190wx (0.1.35 robustness): a big file can take a while to read; after a moment the panel offers Cancel.
        // The project you had stays as it was (nothing of the new one has reached the engine yet) and is usable at once:
        // the plugin search stops, and a reading still running is told to stop (round 191d, B19: at its next step:
        // between the read, the parse, the import's sample probes and the sample files) and ends alone in the background,
        // its result dropped; the next open's reading waits for it
        cancelButton.setButtonText (tr ("Cancel"));
        cancelButton.setComponentID ("projectLoading.cancel");
        cancelButton.onClick = [this] {
            cancelled = true;
            abort = true;
            prep->cancel = true;
            cancelButton.setEnabled (false);
            statusText = tr ("Cancelling... Your current project stays open.");
            repaint();
        };
        addChildComponent (cancelButton);
        startScan();
        startTimerHz (30);
    }

    ~LoadPanel() override
    {
        engine.getPluginHost().onInstantiate = nullptr;
        stopTimer();
        abort = true;
        prep->cancel = true; // (round 191d: the window closing waits only for the reading's current step)
        if (worker.joinable())
            worker.join();
        (void) reading.leave (500);
        running = false;
        if (current == this)
            current = nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg0.withAlpha (0.72f));
        const auto box = panelBounds();
        g.setColour (theme::colour::bg3);
        g.fillRoundedRectangle (box.toFloat(), 8.0f);
        g.setColour (theme::colour::borderStrong);
        g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto area = box.reduced (20, 16);
        g.setColour (theme::colour::textPrimary);
        g.setFont (juce::Font (theme::font (theme::px (15.0f), true)));
        g.drawFittedText (tr ("Opening {0}", { file.getFileNameWithoutExtension() }), area.removeFromTop (22), juce::Justification::centredLeft, 1);
        area.removeFromTop (12);

        const auto fraction = juce::jlimit (0.0, 1.0, shown);
        auto bar = area.removeFromTop (8).toFloat();
        g.setColour (theme::colour::bg1);
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (theme::colour::accent);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (8.0f, bar.getWidth() * (float) fraction)), 4.0f);
        area.removeFromTop (10);

        auto line = area.removeFromTop (slowWait ? 36 : 18);
        g.setFont (juce::Font (theme::font (theme::type::small)));
        g.setColour (theme::colour::textSecondary);
        g.drawText (juce::String (juce::roundToInt (fraction * 100.0)) + " %", line.removeFromRight (48).removeFromTop (18), juce::Justification::centredRight);
        g.drawFittedText (statusText, line, juce::Justification::topLeft, slowWait ? 2 : 1);
    }

    void resized() override
    {
        const auto box = panelBounds().reduced (20, 16);
        skipButton.setBounds (box.getRight() - 170, box.getBottom() - 26, 170, 26);
        cancelButton.setBounds (box.getRight() - 110, box.getBottom() - 26, 110, 26);
    }
    void mouseDown (const juce::MouseEvent&) override {}
    bool keyPressed (const juce::KeyPress&) override { return true; } // nothing reaches the project being replaced

private:
    enum class Step
    {
        scanning,
        preparing,
        modules, // slow plugin modules still starting on their own thread (round 121)
        plugins,
        finishing,
        finished
    };

    juce::Rectangle<int> panelBounds() const
    {
        return juce::Rectangle<int> (0, 0, juce::jmin (480, getWidth() - 32), slowWait ? 158 : cancelButton.isVisible() ? 140 : 104).withCentre (getLocalBounds().getCentre());
    }

    // 1. the project's plugins LYNX doesn't know yet, and has not searched for already: a scan of just their files
    void startScan()
    {
        std::vector<FlpPluginUse> uses;
        {
            const loadtrace::Scope timing ("plugin_lookup");
            if (juce::MemoryBlock data; file.loadFileAsData (data))
                try
                {
                    const auto* bytes = static_cast<const std::uint8_t*> (data.getData());
                    if (file.hasFileExtension ("flm;songtmpl;blx;mod;xm;s3m;it"))
                    {
                        // an FL Studio Mobile project (round 182c), a BandLab project (round 190jr), a tracker module
                        // (round 190nw): no third-party plugins
                    }
                    else if (file.hasFileExtension ("mmp;mmpz")) // an LMMS project (round 190tx): its VeSTige / VST effects
                        uses = lmmsForeignPlugins (std::vector<std::uint8_t> (bytes, bytes + data.getSize()));
                    else if (file.hasFileExtension ("als")) // a Live set (round 175a)
                        uses = alsForeignPlugins (std::vector<std::uint8_t> (bytes, bytes + data.getSize()));
                    else if (file.hasFileExtension ("dawproject")) // a DAWproject (round 190jf, B22)
                        uses = dawProjectForeignPlugins (std::vector<std::uint8_t> (bytes, bytes + data.getSize()));
                    else
                        uses = flpForeignPlugins (flp::parseProject ({ bytes, data.getSize() }));
                }
                catch (const std::exception&) // (round 190wx: also std::bad_alloc; flp::Error is one)
                {
                }
            auto& host = engine.getPluginHost();
            // a Waves shell's first call waits for its vendor's service: started now, on its own thread (round 121)
            PluginHost::newOpen();
            allUses = uses;
            host.startModulesFor (uses);
            uses.erase (std::remove_if (uses.begin(), uses.end(),
                                        [&host] (const FlpPluginUse& u) { return host.findForeign (u.plugin, u.instrument) || host.recentlyMissed (u); }),
                        uses.end());
        }
        step = Step::scanning;
        if (uses.empty())
        {
            startPrepare();
            return;
        }
        auto& host = engine.getPluginHost();
        if (host.backgroundScan().running)
        {
            host.cancelBackgroundScan(); // the targeted scan goes first; the full one resumes afterwards
            resumeBackground = true;
        }
        loadtrace::stage (0.02, 0.20, TR_NOOP ("Looking for this project's plugins..."), TR_NOOP ("Checking {0}... {1}/{2}"));
        worker = std::thread ([this, uses] {
            auto& h = engine.getPluginHost();
            auto t = std::chrono::steady_clock::now();
            const auto files = h.filesToScanFor (uses);
            loadtrace::add ("plugin_scan_list", loadtrace::msSince (t));
            t = std::chrono::steady_clock::now();
            h.scanFiles (files, [this, &files] (float, const juce::String& f) {
                const auto index = files.indexOf (f);
                loadtrace::step (index, files.size(), juce::File::createFileWithoutCheckingPath (f).getFileName().toStdString(), index + 1);
                return ! abort.load();
            });
            loadtrace::add ("plugin_scan", loadtrace::msSince (t), files.size());
            // still not found: not searched for again on the next opens (until a full scan or a week passes)
            std::vector<FlpPluginUse> missed;
            for (const auto& u : uses)
                if (! h.findForeign (u.plugin, u.instrument))
                    missed.push_back (u);
            if (! abort)
                h.rememberMisses (missed);
            stageDone = true;
        });
    }

    // 2. read, parse, import, decode the samples (no plugin touched): a thread
    void startPrepare()
    {
        if (worker.joinable())
            worker.join();
        if (resumeBackground)
            engine.getPluginHost().startBackgroundScan();
        engine.getPluginHost().startModulesFor (allUses); // (the ones the targeted scan just found)
        resumeBackground = false;
        step = Step::preparing;
        stageDone = false;
        // (round 190wx: the thread uses only its own state, never the panel: a cancelled open leaves it to finish alone)
        reading.start ([state = prep, f = file, &library = engine.getSampleLibrary()] {
            beginPrepare();
            try
            {
                AudioEngine::prepareFlpImport (f, {}, library, state->prepared, &state->cancel);
            }
            catch (const std::exception& e)
            {
                state->prepared.ok = false;
                state->prepared.error = e.what();
            }
            state->done = true;
            {
                const std::lock_guard<std::mutex> lock (prepareMutex);
                --preparesRunning;
            }
            prepareIdle.notify_all();
        });
    }

    void timerCallback() override
    {
        // round 169g (crash reports, 5 in 3 days): a plugin that runs the message loop while it is created or prepared
        // (Auto-Key pumps DispatchMessage in its setupIO / prepareToPlay) fired this timer again from inside
        // preloadNextPlugin: the nested turn created the next plugin of the same queue and refreshed the panel under
        // the outer one, which then crashed on freed strings. One turn at a time; the nested ticks are skipped.
        if (inTurn)
            return;
        inTurn = true;
        const juce::Component::SafePointer<LoadPanel> alive (this);
        turn();
        if (alive != nullptr) // (finish() deletes the panel)
            inTurn = false;
    }

    void turn()
    {
        if (auto* parent = getParentComponent(); parent != nullptr && getBounds() != parent->getLocalBounds())
            setBounds (parent->getLocalBounds()); // (the main window may still be settling its size at start-up)
        // (round 190wx) Cancel: offered while the project is read and its plugins looked for, after a moment
        const auto early = step == Step::scanning || step == Step::preparing;
        if (early && ! cancelButton.isVisible() && std::chrono::steady_clock::now() - opened > cancelAfter)
        {
            cancelButton.setVisible (true);
            resized();
            repaint();
        }
        if (cancelled && step == Step::preparing)
            (void) reading.leave (0); // (it finishes on its own state; the next open gives it a moment)
        if (cancelled && early && (step == Step::preparing || stageDone))
        {
            if (worker.joinable())
                worker.join();
            if (resumeBackground)
                engine.getPluginHost().startBackgroundScan();
            resumeBackground = false;
            finishCancelled();
            return;
        }
        if (step == Step::scanning && stageDone)
            startPrepare();
        else if (step == Step::preparing && prep->done)
        {
            (void) reading.leave (5000);
            if (! prep->prepared.ok)
            {
                finish (false, prep->prepared.error);
                return;
            }
            step = Step::modules;
            cancelButton.setVisible (false);
            resized();
            modulesWaitStarted = std::chrono::steady_clock::now();
            loadtrace::stage (0.55, 0.90, TR_NOOP ("Loading plugins..."), TR_NOOP ("Loading {0}... {1}/{2}"));
            refresh();
            return;
        }
        else if (step == Step::modules)
        {
            // the message thread stays free while a slow module starts: the panel says which, and after a while
            // offers to continue without it
            if (const auto w = PluginHost::modulesStarting(); w.modules > 0)
            {
                const auto slow = w.seconds >= modulewarm::Registry::slowSeconds;
                if (slow != slowWait)
                {
                    slowWait = slow;
                    skipButton.setVisible (slow);
                    resized();
                }
                statusText = tr (modulewarm::waitTemplate (w).c_str(),
                                 { lynx::utf8text::toJuce (modulewarm::displayName (w.file)), juce::String (juce::roundToInt (w.seconds)) });
                repaint();
                return;
            }
            loadtrace::add ("modules_wait", loadtrace::msSince (modulesWaitStarted));
            slowWait = false;
            skipButton.setVisible (false);
            step = Step::plugins;
            // each hosted plugin named as it is created (also the ones the VST3 automation remap creates first)
            engine.getPluginHost().onInstantiate = [this] (const juce::String& name) {
                const auto total = juce::jmax ((int) (this->prep->prepared.adopted ? prep->prepared.pluginQueue.size() : prep->prepared.uses.size()), created + 1);
                loadtrace::step (created, total, name.toStdString(), created + 1);
                ++created;
                refresh();
            };
            refresh();
            return; // (the panel shows the stage before the first plugin blocks the thread)
        }
        else if (step == Step::plugins)
        {
            // 3. one hosted plugin per turn, so the panel repaints between them
            if (! engine.preloadNextPlugin (prep->prepared))
            {
                step = Step::finishing;
                loadtrace::stage (0.90, 0.99, TR_NOOP ("Building the mixer..."));
            }
            refresh();
            return;
        }
        else if (step == Step::finishing)
        {
            // 4. the rack (everything decoded and created already)
            const auto ok = engine.finishFlpImport (std::move (prep->prepared), false);
            finish (ok, ok ? juce::String() : juce::String ("could not import the project"));
            return;
        }
        refresh();
    }

    void refresh()
    {
        if (inRefresh) // (performAnyPendingRepaintsNow can run a plugin's own messages, and onInstantiate calls this)
            return;
        inRefresh = true;
        const juce::Component::SafePointer<LoadPanel> alive (this);
        refreshNow();
        if (alive != nullptr)
            inRefresh = false;
    }

    void refreshNow()
    {
        const auto target = loadtrace::progress();
        shown = juce::jmax (shown, target);
        const auto st = loadtrace::status();
        statusText = cancelled ? tr ("Cancelling... Your current project stays open.")
                               : lynx::utf8text::toJuce (loadtrace::describe (st, [] (const std::string& s) { return tr (lynx::utf8text::toJuce (s)).toStdString(); }));
        repaint();
        // the next plugin blocks this thread: paint now, not when the message queue happens to be empty
        if (step == Step::plugins || step == Step::finishing)
            if (auto* peer = getPeer())
                peer->performAnyPendingRepaintsNow();
    }

    // (round 190wx) the open was cancelled: no project replaced, no message (the user asked for it)
    void finishCancelled()
    {
        engine.getPluginHost().onInstantiate = nullptr;
        step = Step::finished;
        stopTimer();
        loadtrace::end();
        running = false;
        delete this;
    }

    void finish (bool ok, const juce::String& error)
    {
        engine.getPluginHost().onInstantiate = nullptr;
        step = Step::finished;
        stopTimer();
        loadtrace::end();
        writeLoadLog();
        auto callback = std::move (done);
        // the panel goes first (the callback may open dialogs over the main window)
        juce::MessageManager::callAsync ([callback, ok, error] {
            if (callback)
                callback (ok, error);
        });
        running = false;
        delete this;
    }

    AudioEngine& engine;
    juce::File file;
    std::function<void (bool, const juce::String&)> done;
    std::shared_ptr<PrepareState> prep = std::make_shared<PrepareState>();
    std::thread worker;        // the plugin scan
    filereads::Reader reading; // the project and its samples
    std::atomic<bool> stageDone { false }, abort { false };
    bool resumeBackground = false;
    Step step = Step::scanning;
    double shown = 0.0;
    std::vector<FlpPluginUse> allUses;
    juce::TextButton skipButton, cancelButton;
    bool cancelled = false;
    const std::chrono::steady_clock::time_point opened = std::chrono::steady_clock::now();
    static constexpr std::chrono::milliseconds cancelAfter { 1500 };
    bool slowWait = false;
    std::chrono::steady_clock::time_point modulesWaitStarted = std::chrono::steady_clock::now();
    int created = 0; // hosted plugins created so far
    bool inTurn = false, inRefresh = false; // (re-entry from a plugin that pumps messages, round 169g)
    juce::String statusText;
};

// ------------------------------------------------------------------------------------------------------------------
// Round 190zo-D: a .lynx project's samples read behind the panel (openLynxWithProgress)
struct LynxPrepare
{
    Song song;
    AudioEngine::SamplePreload preload;
    std::atomic<bool> finished { false };
};

class LynxPanel;
LynxPanel* currentLynx = nullptr; // message thread

class LynxPanel final : public juce::Component, private juce::Timer
{
public:
    LynxPanel (juce::Component& parent, AudioEngine& e, juce::File f, Song song, std::function<void (Song)> a)
        : engine (e), file (std::move (f)), apply (std::move (a))
    {
        running = true;
        currentLynx = this;
        setComponentID ("projectLoading.lynx");
        prep->song = std::move (song);
        loadtrace::stage (0.02, 0.85, TR_NOOP ("Loading samples..."), TR_NOOP ("Loading samples... {1} of {2}"));
        statusText = tr ("Loading samples...");
        setWantsKeyboardFocus (true);
        setAlwaysOnTop (true);
        parent.addAndMakeVisible (this);
        setBounds (parent.getLocalBounds());
        grabKeyboardFocus();
        engine.stop();
        engine.setOpeningProject (true);
        // (here, not on the thread: a cancelled reading must not note its project after Cancel put this one's back)
        AudioEngine::noteClipOnlySamplesOf (prep->song);
        cancelButton.setButtonText (tr ("Cancel"));
        cancelButton.setComponentID ("projectLoading.cancel");
        cancelButton.onClick = [this] { cancel(); };
        addChildComponent (cancelButton);
        // (the thread uses only its own state and the engine's sample library: a cancelled open leaves it to finish alone;
        // the next open's reading, and the window closing, give it a moment)
        reading.start ([state = prep, &library = engine.getSampleLibrary()] {
            beginPrepare();
            try
            {
                AudioEngine::preloadSongSamples (library, state->song, state->preload);
            }
            catch (const std::exception&) // (std::bad_alloc: what was not read is read by setSong, as before)
            {
            }
            state->finished = true;
            {
                const std::lock_guard<std::mutex> lock (prepareMutex);
                --preparesRunning;
            }
            prepareIdle.notify_all();
        });
        startTimerHz (30);
    }

    ~LynxPanel() override
    {
        stopTimer();
        engine.getPluginHost().onInstantiate = nullptr;
        prep->preload.cancel = true;
        (void) reading.leave (500); // (the window is closing: no other file starts; one that never comes is left behind)
        if (! applied)
        {
            engine.setOpeningProject (false);
            engine.takePlayAfterOpen();
            if (! cancelled) // (Cancel ended the trace already)
                loadtrace::end();
        }
        running = false;
        if (currentLynx == this)
            currentLynx = nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        if (! visibleNow()) // (a quick open does not flash the panel; input is held from the start all the same)
            return;
        g.fillAll (theme::colour::bg0.withAlpha (0.72f));
        const auto box = panelBounds();
        g.setColour (theme::colour::bg3);
        g.fillRoundedRectangle (box.toFloat(), 8.0f);
        g.setColour (theme::colour::borderStrong);
        g.drawRoundedRectangle (box.toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto area = box.reduced (20, 16);
        g.setColour (theme::colour::textPrimary);
        g.setFont (juce::Font (theme::font (theme::px (15.0f), true))); // (round 191d, NOTES-SWEEP C7: follows Text size)
        g.drawFittedText (tr ("Opening {0}", { file.getFileNameWithoutExtension() }), area.removeFromTop (22), juce::Justification::centredLeft, 1);
        area.removeFromTop (12);

        const auto fraction = juce::jlimit (0.0, 1.0, shown);
        auto bar = area.removeFromTop (8).toFloat();
        g.setColour (theme::colour::bg1);
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (theme::colour::accent);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (8.0f, bar.getWidth() * (float) fraction)), 4.0f);
        area.removeFromTop (10);

        auto line = area.removeFromTop (playQueued ? 36 : 18);
        g.setFont (juce::Font (theme::font (theme::type::small)));
        g.setColour (theme::colour::textSecondary);
        g.drawText (juce::String (juce::roundToInt (fraction * 100.0)) + " %", line.removeFromRight (48).removeFromTop (18), juce::Justification::centredRight);
        g.drawFittedText (statusLine(), line, juce::Justification::topLeft, playQueued ? 2 : 1);
    }

    void resized() override
    {
        const auto box = panelBounds().reduced (20, 16);
        cancelButton.setBounds (box.getRight() - 110, box.getBottom() - 26, 110, 26);
    }
    void mouseDown (const juce::MouseEvent&) override {}
    bool keyPressed (const juce::KeyPress& key) override
    {
        // nothing reaches the project being replaced; Space is remembered (the new project plays once it is in), Escape
        // cancels once Cancel is offered
        if (key == juce::KeyPress::spaceKey)
            engine.startPlayback();
        else if (key == juce::KeyPress::escapeKey && cancelButton.isVisible() && cancelButton.isEnabled())
            cancel();
        return true;
    }

    juce::String statusLine() const
    {
        if (cancelled)
            return tr ("Cancelling... Your current project stays open.");
        return playQueued ? statusText + "\n" + tr ("Play starts once the project has loaded") : statusText;
    }

    void cancel()
    {
        if (cancelled || applied)
            return;
        cancelled = true;
        prep->preload.cancel = true;
        cancelButton.setEnabled (false);
        repaint();
    }

    // the panel as it is drawn once shown, whatever the time (for the shots)
    void showNowForTest() { shownSince = std::chrono::steady_clock::now() - showAfter; repaint(); }

private:
    bool visibleNow() const { return std::chrono::steady_clock::now() - shownSince >= showAfter; }

    juce::Rectangle<int> panelBounds() const
    {
        return juce::Rectangle<int> (0, 0, juce::jmin (480, getWidth() - 32), (playQueued ? 122 : 104) + (cancelButton.isVisible() ? 36 : 0))
            .withCentre (getLocalBounds().getCentre());
    }

    void timerCallback() override
    {
        // (as the .flp panel, round 169g: a plugin that runs the message loop while it is created fires this timer again
        // from inside apply(); one turn at a time)
        if (inTurn)
            return;
        inTurn = true;
        const juce::Component::SafePointer<LynxPanel> alive (this);
        turn();
        if (alive != nullptr) // (finishing deletes the panel)
            inTurn = false;
    }

    void turn()
    {
        if (auto* parent = getParentComponent(); parent != nullptr && getBounds() != parent->getLocalBounds())
            setBounds (parent->getLocalBounds()); // (the main window may still be settling its size at start-up)
        if (cancelled)
        {
            // nothing of the new project reached the engine: the one you had goes on at once. A file being decoded
            // finishes alone on the reading's own state (its samples dropped); the next open's reading waits for it.
            (void) reading.leave (0);
            engine.restoreClipOnlySamples(); // (the reading noted the new project's clip-only samples for the RAM budget)
            engine.setOpeningProject (false);
            engine.takePlayAfterOpen();
            engine.getPluginHost().onInstantiate = nullptr;
            loadtrace::end();
            stopTimer();
            running = false;
            delete this;
            return;
        }
        if (! cancelButton.isVisible() && std::chrono::steady_clock::now() - opened > cancelAfter)
        {
            cancelButton.setVisible (true);
            resized();
        }
        const auto queued = engine.isOpeningProject() && engine.takePlayAfterOpen();
        if (queued)
            playQueued = true;
        if (! prep->finished)
        {
            const auto done = prep->preload.done.load(), total = prep->preload.total.load();
            if (total > 0)
            {
                std::string last;
                {
                    const std::scoped_lock l (prep->preload.lock);
                    last = prep->preload.last;
                }
                // (the item makes the status the template's "N of M"; the file's name is the trace's)
                loadtrace::step (done, total, last.empty() ? std::string ("-") : juce::File::createFileWithoutCheckingPath (lynx::utf8text::toJuce (last)).getFileName().toStdString(), done);
            }
            refresh();
            return;
        }
        // 3. the project into the engine (its samples decoded: setSong finds them), its plugins named as they are made
        (void) reading.leave (5000);
        applied = true;
        cancelButton.setVisible (false);
        engine.setOpeningProject (false);
        playQueued = playQueued || engine.takePlayAfterOpen();
        const auto play = playQueued;
        loadtrace::stage (0.85, 0.99, TR_NOOP ("Loading plugins..."), TR_NOOP ("Loading {0}... {1}/{2}"));
        engine.getPluginHost().onInstantiate = [this] (const juce::String& name) {
            ++created;
            loadtrace::step (created - 1, juce::jmax (created, 1), name.toStdString(), created);
            refresh (true);
        };
        refresh (true);
        std::vector<std::shared_ptr<const SampleData>> keep; // (held until the song is published)
        {
            const std::scoped_lock l (prep->preload.lock);
            keep = std::move (prep->preload.held);
        }
        auto callback = std::move (apply);
        auto song = std::move (prep->song);
        const juce::Component::SafePointer<LynxPanel> alive (this);
        auto& e = engine;
        if (callback)
            callback (std::move (song));
        e.getPluginHost().onInstantiate = nullptr;
        keep.clear();
        loadtrace::end();
        writeLoadLog();
        running = false;
        if (play)
            e.startPlayback();
        if (alive != nullptr)
        {
            stopTimer();
            delete this;
        }
    }

    void refresh (bool now = false)
    {
        if (inRefresh) // (performAnyPendingRepaintsNow can run a plugin's own messages)
            return;
        inRefresh = true;
        const juce::Component::SafePointer<LynxPanel> alive (this);
        shown = juce::jmax (shown, loadtrace::progress());
        const auto st = loadtrace::status();
        statusText = lynx::utf8text::toJuce (loadtrace::describe (st, [] (const std::string& s) { return tr (lynx::utf8text::toJuce (s)).toStdString(); }));
        repaint();
        // a hosted plugin being made blocks this thread: paint now, not when the message queue happens to be empty
        if (now && visibleNow())
            if (auto* peer = getPeer())
                peer->performAnyPendingRepaintsNow();
        if (alive != nullptr)
            inRefresh = false;
    }

    AudioEngine& engine;
    juce::File file;
    std::function<void (Song)> apply;
    std::shared_ptr<LynxPrepare> prep = std::make_shared<LynxPrepare>();
    filereads::Reader reading;
    juce::TextButton cancelButton;
    bool cancelled = false, applied = false, playQueued = false;
    double shown = 0.0;
    int created = 0;
    const std::chrono::steady_clock::time_point opened = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point shownSince = opened;
    static constexpr std::chrono::milliseconds cancelAfter { 1500 }, showAfter { 250 };
    bool inTurn = false, inRefresh = false;
    juce::String statusText;
};
} // namespace

void openLynxWithProgress (juce::Component& parent, AudioEngine& engine, const juce::File& file, Song song,
                           std::function<void (Song)> apply)
{
    if (running)
        return;
    new LynxPanel (parent, engine, file, std::move (song), std::move (apply)); // owned by itself (deleted when finished)
}

juce::String lynxLoadStatus()
{
    return currentLynx != nullptr ? currentLynx->statusLine() : juce::String();
}

bool cancelLynxLoad()
{
    if (currentLynx == nullptr)
        return false;
    currentLynx->cancel();
    return true;
}

void showLynxLoadForTest()
{
    if (currentLynx != nullptr)
        currentLynx->showNowForTest();
}

void openFlpWithProgress (juce::Component& parent, AudioEngine& engine, const juce::File& file,
                          std::function<void (bool ok, const juce::String& error)> done)
{
    if (running)
        return;
    new LoadPanel (parent, engine, file, std::move (done)); // owned by itself (deleted when finished)
}

bool projectLoadRunning()
{
    return running;
}

void cancelProjectLoad()
{
    delete current;    // (joins its thread; the project being opened is dropped)
    delete currentLynx; // (round 190zo-D: stops and joins its reading; the project being opened is dropped)
    (void) waitForPrepares (500); // (round 190wx: and a cancelled open's reading, which uses the engine's sample library)
}

void writeLoadLog()
{
    const auto log = juce::File (PluginHost::settingsFolder()).getChildFile ("load.log");
    // the last few opens, newest at the end. Round 190zo-D: kept in memory (read from the file once) and written on
    // safewrite's writer thread: the open ends with no file write on the message thread (its fsync waited behind the
    // journal on a busy disk)
    static juce::String kept;
    static bool read = false;
    if (! std::exchange (read, true))
        kept = log.loadFileAsString();
    auto& text = kept;
    if (text.length() > 60000)
        text = text.substring (text.length() - 40000);
    text << juce::Time::getCurrentTime().toString (true, true) << "\n" << lynx::utf8text::toJuce (loadtrace::table());
    // round 190gd: where the project's memory goes (the samples' share of the process's private bytes)
    const auto mb = [] (std::int64_t bytes) { return juce::String ((double) bytes / 1048576.0, 1); };
    const auto use = SampleLibrary::memoryUse();
    text << "memory: private " << mb (toolbar::PerformanceMeter::processPrivateBytes()) << " MB, working set "
         << mb (toolbar::PerformanceMeter::processMemoryBytes()) << " MB; samples in RAM " << use.samples << " (" << mb (use.sampleBytes)
         << " MB), mapped " << use.mappedSamples << " (" << mb (use.mappedBytes) << " MB), stretched copies " << use.stretched << " ("
         << mb (use.stretchedBytes) << " MB";
    // round 190gn (A2): of them mapped from the disk cache, and how much of that is resident and locked (equal: none of
    // their pages can fault on the audio thread)
    if (use.stretchedMapped > 0)
        text << ", of them mapped " << use.stretchedMapped << " (" << mb (use.stretchedMappedBytes) << " MB, locked "
             << mb (SampleLibrary::lockedStretchedBytes()) << " MB)";
    text << ")\n\n";
    safewrite::replaceWithTextLater (log, text);
}
} // namespace lynx
