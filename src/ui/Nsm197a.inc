// Round 197a (research row 10): NSM's open and save for ui/NsmClient.cpp, included in MainComponent.cpp. Nothing here asks
// anything: a session manager restores whole studios at once and nobody may have to click.

namespace lynx
{
namespace
{
// polls `ready` on the message thread every 100 ms until it says yes or `limitMs` passed; then `then (in time)`
void whenReady (juce::Component::SafePointer<MainComponent> safe, std::function<bool (MainComponent&)> ready, double until,
                std::function<void (bool)> then)
{
    if (safe == nullptr)
        return then (false);
    if (ready (*safe))
        return then (true);
    if (juce::Time::getMillisecondCounterHiRes() > until)
        return then (false);
    juce::Timer::callAfterDelay (100, [safe, ready, until, then] { whenReady (safe, ready, until, then); });
}
} // namespace

void MainComponent::nsmOpen (const juce::File& file, std::function<void (bool, juce::String)> done)
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    const auto until = juce::Time::getMillisecondCounterHiRes() + 120000.0;
    // (a project still loading at start, e.g. the Startup project, first)
    whenReady (safe, [] (MainComponent&) { return ! projectLoadRunning(); }, until, [safe, file, done, until] (bool idle) {
        if (safe == nullptr || ! idle)
            return done (false, "LYNX SHARE was busy loading another project");
        if (safe->quitWaits()) // (round 192a: the user has closed LYNX, and only the disk still writes: the session manager gets its answer)
            return done (false, "LYNX SHARE is closing");
        if (file.existsAsFile())
        {
            safe->openFile (file);
            whenReady (safe, [file] (MainComponent& ui) { return ui.quitWaits() || (! projectLoadRunning() && ui.currentFile == file); }, until, [safe, done, file] (bool inTime) {
                const auto closing = safe == nullptr || safe->quitWaits();
                const auto opened = inTime && ! closing;
                done (opened, opened ? "Opened " + file.getFileName() : closing ? juce::String ("LYNX SHARE is closing") : "Could not open " + file.getFullPathName());
            });
            return;
        }
        // a new client: the project as it is now (empty, or the Startup project) becomes this session's project
        if (! file.getParentDirectory().createDirectory())
            return done (false, "Could not create " + file.getParentDirectory().getFullPathName());
        auto finished = std::make_shared<bool> (false);
        safe->writeProjectFile (file, [finished] { *finished = true; }, true);
        whenReady (safe, [finished, file] (MainComponent& ui) { return *finished && ui.currentFile == file; }, until, [done, file] (bool written) {
            done (written, written ? "Created " + file.getFileName() : "Could not write " + file.getFullPathName());
        });
    });
}

void MainComponent::nsmSave (std::function<void (bool, juce::String)> done)
{
    if (currentFile == juce::File())
        return done (false, "No project file yet");
    const juce::Component::SafePointer<MainComponent> safe (this);
    auto finished = std::make_shared<bool> (false);
    const auto file = currentFile;
    commitSongNotes();
    writeProjectFile (ProjectFile::withProjectExtension (file), [finished] { *finished = true; }, true);
    whenReady (safe, [finished] (MainComponent&) { return *finished; }, juce::Time::getMillisecondCounterHiRes() + 60000.0, [done, file] (bool written) {
        done (written, written ? "Saved " + file.getFileName() : "Could not save " + file.getFullPathName());
    });
}

bool MainComponent::nsmDirty() const { return engine.isModified(); }
} // namespace lynx
