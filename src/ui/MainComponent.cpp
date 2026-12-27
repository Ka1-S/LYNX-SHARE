#include <cstring> // (round 190xw: alsSavedView)
#include "ui/MenuKey.h" // (round 190yv, K-a11yKeyboard 4d044a)
#include "ui/WindowHints.h"
#include "ui/AutoLookEditor.h"
#include "ui/OpenLink.h" // round 190xr: links in offline mode
#include "engine/SafeText.h"
#include "core/WorkClock.h"
#include "core/Discover.h" // round 191u: the discoverability package
#include "core/FeatureMap.h" // round 191u: what LYNX can do, what is new
#include "core/InputExtras.h" // round 190yw: map modes in the Pattern layout, typing keyboard velocity keys
namespace juce
{
extern bool (*lynxMenuShortcutHook) (const KeyPress& key); // (issue #533: cmake/LynxPatchJuce.cmake fix 471, juce_PopupMenu.cpp)
}
#include "core/StartupGuard.h" // round 190vu (issue #433): the safe start
#include "core/SettingsTransfer.h" // round 190zb_b
#include "core/ChangedDefaults.h" // round 190zb_b
#include "ui/CacheViewUi.h" // round 190zb_b
#include "core/Offline.h" // round 190xr: the "(offline)" title tag
#include "ui/FlMods.h"
#include <thread> // (round 190wv: prefetchTypingLayouts)
#include "ui/ReusedPaths.h" // round 190vf (QUEUE-0.1.34 #16)
#include "ui/UndoNameText.h" // round 190td
#include "ui/OsKeysUi.h" // round 190uk (issue #378)
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "engine/SafeWrite.h"
#include "ui/ControllerBridge.h"
#include "ui/KeyFocus.h"
#include "ui/TrackIcons.h"
#include "ui/WindowPlaces.h" // (round 190oa, DF-130)
#include "core/KnobWheel.h" // (issue #302, round 190sr)
#include "core/ExportDone.h" // round 190qr (#280)
#include "core/Sections.h"
#include "core/AutomationModes.h" // round 190pa (P21)
#include "core/ChordLane.h"
#include "core/UpdateCheck.h" // round 190vr: releaseTag (the Updates page anchor)
#ifndef LYNX_RELEASE_STAGE // (CMakeLists.txt and scripts/build-windows-zig.sh define it: "beta" since 0.1.34)
 #define LYNX_RELEASE_STAGE ""
#endif
#include "core/NoteChance.h" // round 190pm: Fill
#include "core/EscClose.h"
#include "core/DetailChain.h"
#include "core/MeterGrid.h" // round 193d (#504)
#include "core/MeterScale.h"
#include "core/FactoryContent.h"
#include "core/SoundLibrary.h"
#include "ui/ExternalDrag.h"
#include "ui/LabelFont.h"
#include "ui/AudioClipboard.h"
#include "ui/MidiClipboard.h"
#include "ui/VideoTracks.h"
#include "ui/AdrWindow.h"
#include "ui/FirstSongTour.h" // (round 190fq: the support note waits for the Welcome screen)
#include "ui/GamepadInput.h"
#include "ui/ThemeSettings.h"
#include "ui/ColourPicker.h"
#include "core/AutoScanPolicy.h"
#if JUCE_LINUX
 #include <dlfcn.h> // (round 190yb: keyDownNow asks the X server for the keys held)
#endif
#include "core/Crossfader.h"
#include "core/RenderAhead.h"
#include "core/DrawMode.h"
#include "core/SessionKeys.h"
#include "core/EditorLimit.h"
#include "core/FirstSongTour.h"
#include "core/SessionKeys.h"
#include "core/FlSettings.h"
#include "core/PlaylistOps.h"
#include "core/ClipOps.h"
#include "core/OneClickRec.h"
#include "core/CountIn.h"
#include "core/GrossBeatLocator.h"
#include "core/MiddleLine.h" // round 192e (#277)
#include "core/MixerOps.h"
#include "core/NoteNames.h"
#include "core/LiveNote.h"
#include "core/LiveKeys.h"
#include "core/KeyGuess.h"
#include "core/LiveScaleControl.h" // (round 190oo, O-5)
#include "core/LiveNewSet.h"     // (round 190y2: the new set's returns)
#include "core/ProjectKey.h"
#include "core/ScaleKeys.h"
#include "core/SimplePads.h"
#include "core/SamplerPage.h"
#include "core/SessionOps.h"
#include "ui/FileChoosers.h"
#include "ui/WriteBlockedDialog.h"
#include "ui/ProjectLoading.h"
#include "ui/UiTrace.h"
#include "ui/WindowFrames.h" // (round 190wd)
#include "core/LoadTrace.h"
#include "ui/MainComponent.h"
#include "core/CaptureCue.h" // (round 190zb sub-round a)
#include "core/StepEdit.h" // (round 190zb sub-round a)
#include "ui/ProjectViewState.h" // (round 190zc)
#include "ui/AraMenu.h"
#include "ui/MenuCustomUi.h" // round 190tr (#300)
#include "core/MarkerJump.h" // round 190so (#312)
#include "core/MixerRows.h" // round 190so
#include "core/ViewExtras.h" // round 190so
#include "ui/ModRing.h"
#include "ui/ChordHelper.h"
#include "core/SmartDisableTip.h"
#include "ui/Motion.h"
#include "ui/RemoteControlSettings.h"
#include "ui/NativeChild.h"
#include "core/PlaylistOps.h"
#include "core/Performance.h"

#include "core/TransportEdit.h"
#include "ui/CrashReporter.h"
#include "ui/SessionCounter.h" // round 190xv
#include "ui/DanceView.h"
#include "engine/AudioLogger.h"
#include "engine/JsfxFormat.h"
#include "ui/PluginSkin.h"
#include "core/SaveExtras.h"
#include "engine/FlStudio.h"
#include "platform/Paths.h"
#include "engine/SafeJson.h" // (round 190zp-c: custom-actions.json)
#include "ui/SetupWizard.h"
#include "ui/DemoMode.h" // (round 190np)
#include "core/FlPluginDb.h"
#include "core/Preferences.h"

#include "core/EditorPolish.h"

#include "ui/HistoryPanel.h"
#include "ui/PolyEditor.h" // (round 190lo)
#include "ui/LyricsPanel.h"
#include "ui/NotesPanel.h"
#include "ui/ReferenceMatchPanel.h"
#include "ui/VersionsPanel.h"
#include "ui/PluginsOffPanel.h"
#include "ui/MissingFilesDialog.h"
#include "ui/SettingsDialog.h"
#include "ui/SimpleDock.h"
#include "ui/PluginManager.h"
#include "ui/ShortcutManager.h"
#include "ui/WaveformView.h"
#include "ui/WorkflowExtras.h" // round 190iu (issues #186, #191)
#include "ui/QuickAddPalette.h"
#include "ui/QuickPick.h"
#include "ui/ValueControl.h" // (round 190zp-c: ui::setMenuItemHint)
#include "core/FolderWatcher.h"
#include "ui/PluginPickerView.h"
#include "ui/ProjectPickerView.h"
#include "ui/PatcherEditor.h"
#include "ui/ToolWindow.h"
#include "core/CustomActions.h" // round 190zp-c
#include "ui/RackEditor.h"
#include "ui/ShotShowing.h"
#include "ui/HelixEditor.h"
#include "ui/LoopStarterWindow.h"
#include "ui/WindowOwner.h"

#include "engine/PluginSandbox.h"
#include "platform/FileTypes.h"
#include "platform/CrashGuard.h"
#include "platform/LinuxRealtime.h"
#include "platform/Package.h"

#include "engine/Text.h"

#include "core/MetronomeVoice.h"
#include "core/RackOps.h"
#include "core/Templates.h"
#include "ui/NewProjectDialog.h"
#include "ui/SaveProjectDialog.h"
#include "ui/PluginMonitorWindow.h"
#include "ui/SimpleLook.h"
#include "ui/TouchInput.h" // round 190pm (P23): Touch mode
#include "ui/TouchKeyboard.h"
#include "engine/MidiFileIo.h"
#include "engine/ProjectFile.h"
#include "ui/ExtendedHintPanel.h"
#include "engine/ProjectDowngrade.h"
#include "engine/ProjectPackage.h"
#include "engine/SessionPack.h"
#include "ui/SessionDialogs.h"
#include "engine/LiveSessions.h"
#include "ui/LiveChat.h"
#include "ui/LiveRemoteUi.h"
#include "core/ProjectSafety.h"
#include "core/MissingFiles.h"
#include "ui/AutomationUi.h"
#include "ui/RemoteControl.h"
#include "ui/ChannelSettings.h"
#include "core/ClipLauncher.h"
#include "ui/ClipGridComponent.h"
#include "ui/Dialogs.h"
#include "ui/DialogFrame.h"
#include "ui/EventEditor.h"
#include "ui/TrackerComponent.h"
#include "ui/EditorTools.h"
#include "ui/AudioEditor.h"
#include "ui/TempoTapper.h"
#include "ui/ExportDialog.h"
#include "engine/AacEncoder.h"
#include "ui/AudioCheck.h"
#include "ui/AlsExportDialog.h"
#include "ui/ActionSearch.h" // round 190nq (#228)
#include "ui/HowTo.h" // round 190qx
#include "ui/ToolsGuide.h" // round 190vg
#include "ui/AnalyseSample.h" // round 190vj
#if LYNX_DOWNLOADER
 #include "ui/Downloader.h" // round 190xa: the downloader's once-a-day update (GitHub and site builds only)
#endif
#include "ui/RecentDownloads.h" // round 190vj
#include "ui/Notices.h" // round 190qx
#include "engine/DeviceGuard.h" // round 190rp
#include "ui/TrackerComponent.h"
#include "core/ExtrasDefaults.h" // round 190qk: which extras are on by default, the user-set list
#include "core/LynxExtras.h" // round 190on (P2: the command palette lists the extras)
#include "ui/SettingsPages.h"
#include "ui/DawProjectExport.h" // round 190jf (B22)
#include "ui/FlmExportDialog.h" // round 190og (app-0003)
#include "ui/TrackImportDialog.h" // round 190pe (P11)
#include "core/ExportOptions.h"
#include "ui/OtherAppsExport.h"
#include "ui/FlStudioExportDialog.h"
#include "ui/FruitySlicerEditor.h"
#include "ui/SlicexEditor.h"
#include "core/NativeEngines.h"
#include "ui/ParametricEqEditor.h"
#include "ui/PluginWindow.h"
#include "ui/WrapperMenu.h"
#include "ui/I18n.h"
#include "ui/CouldNotOpen.h"
#include "core/TextFit.h"
#include "ui/Theme.h"
#include "ui/TypeAhead.h"
#include "ui/WaveformView.h"
#include "ui/WorkflowExtras.h" // round 190iu (issues #186, #191)
#include "ui/TextCache.h" // round 190ki: the tempo readout's widths
#include <numeric> // (round 190zp-a: the F1 sheet's columns)

#include "core/HintMarkup.h"
#include "core/SongStats.h"
#include "core/TrackClips.h"
#include "core/TrackStates.h"
#include "core/RackSelection190ta.h" // round 190ta: FL's Channel rack menu items on the selected channels
#include "core/WindowTitle.h" // round 193b (#566)
#include "ui/LynxWindows.h"     // issue #232 stage 2 (round 190nz)
#include "ui/VocalAlignDialog.h" // round 192f (#550)
#include "ui/WindowClipboard.h"
#include "ui/WindowClosers.h"
#include "core/SafeNumbers.h"
#include "ui/ProjectFilesWindow.h" // round 191k-B (191h D4): File › Project files...

#if JUCE_PLUGINHOST_VST3
namespace juce
{
// cmake/LynxPatchJuce.cmake fix 20 (round 177b): LYNX's items at the top of a VST3 plugin's parameter context menu
extern void (*lynxVst3ParamMenuHook) (AudioPluginInstance&, int, PopupMenu&);
} // namespace juce
#endif

// round 191k-B (191h D3): Add › Refresh plugin list (fast scan) was asked; the scan's end shows FL's "Fast scan completed" box
static bool& fastScanFromMenu191k()
{
    static bool asked = false;
    return asked;
}

namespace lynx
{
// round 177b: the engine LYNX's VST3 parameter-menu hook uses (set while the main window lives)
// Round 190xw (B8): the view a Live set was saved in (Live writes <SelectedDocumentViewInMainWindow Value="1" /> for the
// Session view, "0" for the Arrangement; Live's own new set, DefaultLiveSet.als, has 1): 1 = Session, 2 = Arrangement
// (PlaylistArea::GridView grid / song), -1 = not found. The set is gzip XML; the element sits near its end, so it is read
// in chunks without keeping the whole text.
static int alsSavedView (const juce::File& file)
{
    juce::FileInputStream raw (file);
    if (! raw.openedOk())
        return -1;
    juce::GZIPDecompressorInputStream in (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
    static constexpr const char* tag = "<SelectedDocumentViewInMainWindow Value=\"";
    const auto tagLength = (int) std::strlen (tag);
    std::string window;
    std::vector<char> chunk (1 << 20);
    int found = -1;
    while (! in.isExhausted())
    {
        const auto got = in.read (chunk.data(), (int) chunk.size());
        if (got <= 0)
            break;
        window.append (chunk.data(), (std::size_t) got);
        if (const auto at = window.rfind (tag); at != std::string::npos && at + (std::size_t) tagLength < window.size())
            found = window[at + (std::size_t) tagLength] == '1' ? 1 : window[at + (std::size_t) tagLength] == '0' ? 2 : -1;
        if (window.size() > (std::size_t) tagLength + 2) // (keep a tail that may hold the start of the tag)
            window.erase (0, window.size() - (std::size_t) tagLength - 2);
    }
    return found;
}

static AudioEngine*& vst3MenuEngine()
{
    static AudioEngine* engine = nullptr;
    return engine;
}

namespace
{
using workspace::Panel;

constexpr Panel panelOrder[] = { Panel::playlist, Panel::channelRack, Panel::pianoRoll, Panel::mixer, Panel::browser };

const char* panelAction (Panel p)
{
    switch (p)
    {
        case Panel::playlist: return "panel.playlist";
        case Panel::channelRack: return "panel.channelRack";
        case Panel::pianoRoll: return "panel.pianoRoll";
        case Panel::mixer: return "panel.mixer";
        case Panel::browser: return "panel.browser";
    }
    return "";
}

juce::String panelName (Panel p)
{
    switch (p)
    {
        case Panel::playlist: return "Playlist";
        case Panel::channelRack: return "Channel rack";
        case Panel::pianoRoll: return "Piano roll";
        case Panel::mixer: return "Mixer";
        case Panel::browser: return "Browser";
    }
    return {};
}
} // namespace

struct MainComponent::TemplatesListener final : juce::ChangeListener
{
    explicit TemplatesListener (MainComponent& m) : owner (m) { templatesChanged().addChangeListener (this); }
    ~TemplatesListener() override { templatesChanged().removeChangeListener (this); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        owner.menuItemsChanged(); // (macOS builds its menu bar from this)
        if (owner.isStartPageShowing())
        {
            owner.closeStartPage();
            owner.showStartPage();
        }
    }
    MainComponent& owner;
};

MainComponent::MainComponent (AudioEngine& e, bool restoreUserSettings)
    : persistent (restoreUserSettings),
      engine (e),
      rack (e),
      pianoRoll (e),
      playlist (e),
      mixer (e),
      browser (e)
{
    keyMap.setFlFileKeys (layoutStyle == layoutstyle::Style::pattern); // round 190rs (D-4): the Pattern layout's FL Ctrl+N from the start
    if (ui::keytext::liveMap() == nullptr) // issue #393 (round 190uv): the texts naming an action's key read the main window's map
        ui::keytext::setKeyMap (&keyMap);   // (a check's second MainComponent leaves the app's own in place)
    // round 190yw (J-templates:6.0:0b5853): a template that is an FL project or a Live set is imported as File › Open
    // imports it (AudioEngine::readOtherProject: its plugins found or substituted, its samples found); the main window
    // made last does it
    setTemplateImporter ([safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::File& file, juce::String& error) -> std::optional<Song> {
        if (safe == nullptr)
            return std::nullopt;
        AudioEngine::OtherProject other;
        if (! safe->engine.readOtherProject (file, other, error))
            return std::nullopt;
        return std::move (other.song); // (its decoded samples go with `other`: the new song's rack decodes what it needs)
    });
    // round 190rh: FL was found late (a slow drive) or a mounted drive brought it
    flStudioChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->browser.reloadUserFolders();
    };
    if (startupMark != nullptr) startupMark ("main window: panels constructed (rack, piano roll, playlist, mixer, browser)"); // (round 190gd)
    rackcards::install(); // (round 183c: racks show as their own card in the Device View)
    // round 190nc (DL-95): Live's Macro Mappings list takes the Browser's place while a rack maps (Live's look)
    rackcards::setMappingsHost ([this]() -> juce::Component* {
        return (browser.isShowing() || ui::showingForShots()) && browser.isVisible() && browser.getWidth() > 0 ? &browser : nullptr;
    });
    helixcards::install(); // (round 190ja: Helix shows as Live's Wavetable in the Device View)
    heldKeys.setSender ([this] (int channel, int key, float velocity, bool on) { engine.sendLiveNote (channel, key, velocity, on, true); });
    connectBrowser (browser);
    // round 190vj (0.1.34 block C): the Analyse sample panel's Playlist (a file as an audio clip at the song position) and
    // the notice of a new download (Recent downloads)
    analysesample::sendToPlaylist = [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::File& file) {
        if (safe == nullptr)
            return -1;
        const auto before = safe->engine.getSong().playlist.size();
        safe->playlist.addAudioClipAtPlayhead (file);
        safe->showPanel (Panel::playlist);
        const auto after = safe->engine.getSong().playlist.size();
        return after > before ? (int) after - 1 : -1;
    };
    recentdownloads::Service::onAnalyse = [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::File& file) {
        if (safe != nullptr)
            safe->openAnalyseSample (file);
    };
   #if LYNX_DOWNLOADER
    // round 190xa: LYNX's copy of the downloader, checked at most once a day, in the background, never while the song plays
    // or records (it waits); nothing when the user never installed it
    if (restoreUserSettings)
        downloader::startAutomaticUpdate ([&e = engine] { return e.getTransport().playing.load() || e.isRecording(); });
   #endif
    // round 192b: the templates' folders are read on a thread of their own; the menus list what was read last
    startTemplates (restoreUserSettings);
    templatesListener = std::make_unique<TemplatesListener> (*this);
    if (restoreUserSettings) // (issue #104: the Plugin database folder on disk; changes made in LYNX are written to it)
    {
        quickpick::installPluginDatabase (engine);
        // round 190bf: and a change made to it in the file manager shows in the Browser by itself, about a second
        // later, as in FL (fl190be Q2); the menus and the picker read it when they next open
        auto safe = juce::Component::SafePointer<MainComponent> (this);
        engine.getPluginHost().onDatabaseRead = [safe] {
            if (safe != nullptr)
                safe->browser.pluginDatabaseChanged();
        };
        // (round 192b: once the first read, on its own thread, has made the folders on a first start)
        quickpick::whenPluginDatabaseRead ([safe] {
            if (safe == nullptr)
                return;
            const auto root = quickpick::pluginDatabaseFolder();
            safe->pluginDatabaseWatcher = std::make_unique<folderwatch::Watcher> (
                std::vector<std::string> { root.getChildFile ("Effects").getFullPathName().toStdString(), root.getChildFile ("Generators").getFullPathName().toStdString() },
                [safe] {
                    juce::MessageManager::callAsync ([safe] {
                        if (safe != nullptr)
                            safe->readPluginDatabaseAgain();
                    });
                });
            quickpick::setPluginDatabaseWatched (true); // (round 190mf: the menus read it again only after a change)
        });
    }
    addChildComponent (updateBar);
    addChildComponent (remoteControlBar);
    remoteControlBar.setFont (theme::font (theme::type::small, true));
    remoteControlBar.setColour (juce::Label::backgroundColourId, theme::colour::accent.withAlpha (theme::alpha::wash));
    remoteControlBar.setColour (juce::Label::textColourId, theme::colour::textPrimary);
    remoteControlBar.setJustificationType (juce::Justification::centredLeft);
    updateBar.onVisibilityChanged = [this] { resized(); };
    // round 190zb_b (audit J-cleanup 140259): the sample copies' size budget (Settings › General › Cache), before the
    // first copy is pruned
    if (restoreUserSettings)
        cacheview::loadBudget (PluginHost::settingsFolder());
    if (restoreUserSettings) // round 190zo-C: the decoded samples' RAM budget (the same page)
        cacheview::loadRamBudget (PluginHost::settingsFolder());
    // round 190zb_b (audit J-profile fc6946): this start applied an imported settings file (Main.cpp): said once
    if (restoreUserSettings)
        if (const auto done = PluginHost::settingsFolder().getChildFile (juce::String (settingstransfer::doneNote.data(), settingstransfer::doneNote.size()));
            done.existsAsFile())
        {
            const auto lines = juce::StringArray::fromLines (done.loadFileAsString());
            done.deleteFile();
            const auto value = [&lines] (const char* key) {
                for (const auto& l : lines)
                    if (l.startsWith (juce::String (key) + "="))
                        return l.fromFirstOccurrenceOf ("=", false, false).trim();
                return juce::String();
            };
            platform::testModeLog ("settings imported: " + value ("files") + " files from " + value ("from"));
            juce::MessageManager::callAsync ([from = value ("from"), before = value ("before")] {
                ui::Notice n;
                n.kind = ui::Notice::Kind::done;
                n.id = "settingsImported";
                n.text = tr ("Settings imported from {0}", { from });
                if (before.isNotEmpty())
                    n.detail = tr ("The settings they replaced are in the folder {0} in the settings folder.", { before });
                n.holdMs = 12000;
                ui::notify (std::move (n));
            });
        }
    // round 190zb_b (audit J-safeStart be1c9f): a safe start says so for the whole session (the main window only)
    if (restoreUserSettings && startupguard::active())
    {
        safeStartBar = std::make_unique<SafeStartBar>();
        safeStartBar->onRestart = [this] {
            confirmDiscard ([] {
                platform::testModeLog ("safe start: restart normally");
                if (platform::testMode()) // (tests: no second program is started)
                    return;
                lynx::platform::relaunchApp(); // (the start after a safe one is a normal one)
                juce::JUCEApplication::quit();
            });
        };
        safeStartBar->onClose = [this] {
            safeStartBar->setVisible (false);
            resized();
        };
        addAndMakeVisible (*safeStartBar);
    }
    // issue #232 stage 2 (round 190nz): the other LYNX SHARE windows (Window menu, the audio device only one may use)
    addChildComponent (windowAudioBar);
    windowAudio = std::make_unique<windowaudio::Link> (engine, windowAudioBar, [this] { resized(); }, [this] { engine.stop(); });
    if (restoreUserSettings && windows::enabled())
    {
        windows::Entry me;
        me.project = projectName;
        me.file = currentFile != juce::File() ? currentFile.getFullPathName() : juce::String(); // (round 190yw)
        windows::start (me, [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String& verb, int from, const juce::String& argument) {
            if (safe == nullptr)
                return;
            if (verb == "open-file") // (round 190xd: a file double-clicked while this window runs, windows::handOff)
                safe->openHandedOffFile (juce::File (argument));
            else
                safe->windowMessage (verb, from);
        });
        windowMenuShown = ! windows::others().empty();
    }
    handOffWait.tick = [this] { // (round 190xd: a handed-over file that waited for the recording to stop)
        if (engine.isRecording() || engine.isRecordingAudioTakes())
            return;
        handOffWait.stopTimer();
        openHandedOffFile (std::exchange (pendingHandedOff, juce::File()));
    };
    if (restoreUserSettings) // (the real window: Update saves the project as on quit and reopens it)
        updater::setHost ({ [safe = juce::Component::SafePointer<MainComponent> (this)] (std::function<void()> then) {
                               if (safe != nullptr)
                                   safe->confirmDiscard (std::move (then));
                           },
                            [safe = juce::Component::SafePointer<MainComponent> (this)] {
                                return safe != nullptr ? safe->currentFile : juce::File();
                            } });
    mixeroptions::changed = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
        {
            safe->saveUiSettings();
            safe->playlist.repaint();
        }
    };
    workflowextras::bind (&engine);
    workflowextras::onChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] { // round 190iu
        if (safe != nullptr)
        {
            safe->saveUiSettings();
            safe->updateTitle(); // (round 193b, issue #566: the version in it)
            safe->playlist.refreshViewOptions(); // (round 190jq: header width, pointer click, automation clip lanes)
            safe->applyRoutingCables();          // (round 190sw, issue #292)
            safe->resized();                     // (round 190so: the second time readout in or out of the toolbar)
            safe->output.repaint();              // (round 190so: the meter's numbers)
            safe->workspace.repaint();           // (round 190so: the empty workspace card's second line)
            safe->refreshKeyPanel(); // (round 190oo, O-5: Live's three-part scale control on / off)
            safe->keyPanel.repaint();
            safe->setToolbarLayout (safe->toolbarLayout, false); // (round 190ss: the pinned actions' switch: their row in or out)
            if (workflowextras::trackOnlySwitchedOn()) // (issue #246: only when the mode comes on; the rack may be opened after)
                safe->hidePanelForTrackOnly();
        }
    };
    mixeroptions::setShowUsedOnly = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) {
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowUsedOnly (on);
    };
    mixeroptions::setShowLoudness = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) {
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowLoudness (on);
    };
    mixeroptions::setShowLoudnessSimple = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) { // (round 190y1)
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowLoudnessSimple (on);
    };
    mixeroptions::setShowPhase = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) { // (round 190y1)
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowPhase (on);
    };
    mixeroptions::setShowStripInserts = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) {
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowStripInserts (on);
    };
    mixeroptions::setShowPeakValues = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) { // (rollup 0.1.32 step 2)
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowPeakValues (on);
    };
    mixeroptions::setShowCorrelation = [safe = juce::Component::SafePointer<MainComponent> (this)] (bool on) {
        if (safe != nullptr)
            safe->mixer.getStripsForSnapshot().setShowCorrelation (on);
    };
    mixeroptions::selectPlaylistTracks = [safe = juce::Component::SafePointer<MainComponent> (this)] (std::vector<int> tracks) {
        if (safe != nullptr)
            safe->playlist.selectTracks (tracks);
    };
    mixeroptions::renderTracks = [safe = juce::Component::SafePointer<MainComponent> (this)] (std::vector<int> tracks,
                                                                                             std::function<void (const std::vector<juce::File>&, const exportopts::Options&)> done) {
        if (safe != nullptr)
            safe->mixer.selectTrack (0); // (round 190my: FL's render window selects the Master, see exportAudio)
        if (safe != nullptr)
            showExportDialogForTracks (safe->engine, safe->currentFile.getParentDirectory(), safe->projectName, tracks, std::move (done));
    };
    mixeroptions::pickAudioClip = [safe = juce::Component::SafePointer<MainComponent> (this)] (int channel) {
        if (safe != nullptr)
            safe->playlist.paintSource (ClipKind::audio, channel);
    };
    // round 190np: LYNX_EMPTY_HINTS=1 shows the empty-state hints in an off-screen window too (--paintbench measures them)
    onboardingOn = ! persistent && juce::SystemStats::getEnvironmentVariable ("LYNX_EMPTY_HINTS", {}) == "1";
    if (persistent)
    {
        engine.getRollingLog().setEnabled (true); // on by default, as in FL (Tools › Audio logger)
        loadUiSettings();
        autolookui::load(); // issue #239 (round 190od): the user's automatic colour / icon rules
        loadOnboarding(); // round 190np: the welcome card's answer, the Next-3 ticks, the tips seen
        onboardingOn = true;
        if (! typingLayoutsRead) // (round 190wv: off the message thread, before a menu needs them)
            prefetchTypingLayouts();
        // round 190qx: once per version (not on a first start), a notice names what is new for finding your way
        juce::Timer::callAfterDelay (5000, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->showWhatsNewNotice();
        });
        // round 190zb_b (audit J-profile 244538): once per version, the LYNX extras whose default turned on since the
        // version this profile ran before (and the user never set)
        juce::Timer::callAfterDelay (9000, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->showChangedDefaultsNotice();
        });
        if (std::exchange (showExtendedHintAfterLoad, false)) // round 190mr (DF-49)
            showExtendedHint (true);
        // the start-up song follows Options › Mixer too (round 163) and the automatic crossfades of new projects (166e)
        engine.setSong (withClipLaunchStrips (makeNewProject()));
        skin::onStyleSettingsChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] { // an editor's own style was picked
            if (safe != nullptr) safe->saveUiSettings();
        };
        messages::onChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] { // "Remember my choice" / Manage messages
            if (safe != nullptr) safe->saveUiSettings();
        };
        loadKeyMap();
        startSession();
        if (BrowserComponent::sampleBrowserWasOpen()) // it was open when LYNX closed (round 163)
            juce::Timer::callAfterDelay (800, [safe = juce::Component::SafePointer<MainComponent> (this)] {
                if (safe != nullptr && findToolWindow ("sampleBrowser") == nullptr)
                    safe->openSampleBrowser();
            });
        EditorGlobals::get().onOptionsChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] { // Follow on/off
            if (safe != nullptr) safe->saveUiSettings();
        };
    }
    if (startupMark != nullptr) startupMark ("main window: settings, key map, start-up song, session");
    PianoRollComponent::shortcutText = [this] (const std::string& id) { return shortcutText (id.c_str()); };
    PlaylistComponent::shortcutText = [this] (const std::string& id) { return shortcutText (id.c_str()); };
    ChannelRackComponent::shortcutText = [this] (const std::string& id) { return shortcutText (id.c_str()); }; // (round 190yl)
    MixerStrips::keysHere = [this] { return focusContext() == keys::Context::mixer; }; // (round 190zg-b, C-mixer f869ab: the focus ring)
    SimpleDock::shortcutText = [this] (const std::string& id) { return shortcutText (id.c_str()); }; // (round 190yv, aca108)
    starterKitTemplates = [] { return SimpleDock::starterKitList(); }; // (round 190zp-B, 20e675: the New project window's starter kits)
    // round 190yl (C-controlMenu 846138): Live's Edit MIDI Map / Edit Key Map in a control's menu (Clip-launch)
    ui::onValueMenuEditMap = [this] (bool keyMode, const AutomationTarget& target) {
        setMapMode (keyMode ? remotemap::Mode::key : remotemap::Mode::midi);
        if (mapOverlay != nullptr)
            mapOverlay->select (remotemap::Target::parameter (target));
    };
    // round 190yz: the same for an element that is not a parameter (a rack's variation commands, ui/RackEditor.cpp)
    mapmode::onEditMap = [this] (bool keyMode, const remotemap::Target& target) {
        setMapMode (keyMode ? remotemap::Mode::key : remotemap::Mode::midi);
        if (mapOverlay != nullptr)
            mapOverlay->select (target);
    };
    // FL's middle + right click tool menu (round 190mp, DE-62): the editor's main menu = its window's ▾ items
    pianoRoll.mainMenu = [this] { juce::PopupMenu m; addPanelMenuItems (Panel::pianoRoll, m); return m; };
    pianoRoll.runAppAction = [this] (const std::string& id) { return runAction (id); }; // (round 190yw, J-undo)
    engine.onBeforeRiskyEdit = [this] (bool riskyEdit) { backupBeforeEdit (riskyEdit); }; // (round 190yw, J-saveSafety)
    playlist.mainMenu = [this] { juce::PopupMenu m; addPanelMenuItems (Panel::playlist, m); return m; };
    pianoRoll.onNoteNamesChanged = [this] { saveUiSettings(); };
    pianoRoll.onOpenChannelInstrument = [this] (int channel) { rack.showEditor (channel); }; // (issue #481, round 190xm)
    // FL's EEPlayBtnClick (FLEngine 0xe4bd40, REA round 169f): Pattern mode first (also while the song plays), then the
    // play / pause of the transport. EEPlayBtnMouseDown (0xe4bda0), right button: FL's Stop (FUN_011ca520 (0, 0), the very
    // call of the toolbar's StopBtnClick), which in FL goes back to where playback started, pressed again to the start
    // (measured in FL 2026, round 169f, Pattern mode after a ruler click)
    pianoRoll.onPlayPause = [this] {
        if (engine.getSong().mode != PlayMode::pattern)
            toggleMode();
        playPause();
    };
    pianoRoll.onPlayRightClick = [this] { stopAndRewind (false); }; // FL's Stop (FUN_011ca520 (0, 0)), issue #169
    pianoRoll.onBrowseScores = [this] { // (round 168g: the Piano roll's File › Browse scores)
        showPanel (Panel::browser);
        browser.showScores();
    };

    EventEditorHooks::onOptionsChanged = [this] { saveUiSettings(); };
    // issue #533 (round 191j, cmake/LynxPatchJuce.cmake fix 471): a shortcut pressed with a menu open closes the menu and runs
    // (the LYNX extra "menus.shortcutsClose", core/InputExtras.h)
    menuShortcutOwners.push_back (this);
    juce::lynxMenuShortcutHook = [] (const juce::KeyPress& key) { return ! menuShortcutOwners.empty() && menuShortcutOwners.back()->menuKeyLeaves (key); };
    // round 190zc-W (C-pluginMonitor fb5edd): the monitor's rows open, bypass and show their plugin
    PluginMonitorHooks::openChannel = [this] (int channel) { rack.toggleEditor (channel, true); };
    PluginMonitorHooks::openEffect = [this] (int track, int slot) {
        workspace.show (Panel::mixer);
        mixer.openSlotEditor (track, slot);
        refreshPanelButtons();
    };
    PluginMonitorHooks::showInMixer = [this] (int track) {
        workspace.show (Panel::mixer);
        mixer.selectTrack (track);
        refreshPanelButtons();
    }; // (round 190zc-W: Relocate events / Auto smoothing)
    EventEditorHooks::onBrowseAutomations = [this] { // (the Event editor's File › Browse automations: FL's Scores\\Automation)
        showPanel (Panel::browser);
        browser.showScores ("Automation");
    };

    auto withKey = [this] (const juce::String& text, const char* id) {
        const auto key = shortcutText (id).trim();
        return key.isEmpty() ? text : text + " (" + key + ")";
    };
    // (issue #393: the keys from the key map, as the platform writes them: ⌘S on a Mac)
    newButton.setTooltip (withKey (tr ("New project"), "file.new"));
    newButton.onClick = [this] { newProject(); };
    openButton.setTooltip (withKey (tr ("Open project"), "file.open"));
    openButton.onClick = [this] { chooseFileToOpen(); };
    saveButton.setTooltip (withKey (tr ("Save project"), "file.save"));
    saveButton.onClick = [this] { save (false); };
    exportButton.setTooltip (withKey (tr ("Export audio: WAV, MP3, OGG, FLAC, AIFF or M4A"), "file.export"));
    exportButton.onClick = [this] { exportAudio(); };
    undoButton.setTooltip (withKey (tr ("Undo"), "edit.undo"));
    undoButton.onClick = [this] { flUndo(); }; // FL's toolbar Undo is its Edit › Undo (UndoAction)
    undoButton.onRightClick = [this] { showHistory(); };
    redoButton.setTooltip (withKey (tr ("Redo"), "edit.redo"));
    redoButton.onClick = [this] { undoRedo (true); };
    redoButton.onRightClick = [this] { showHistory(); };
    // round 190on (research190oe P2, owner decision O-2): the command palette's magnifier beside the menus
    paletteButton.setTooltip (tr ("Command palette ( ? ): find and run any command, setting, instrument, effect or help page"));
    paletteButton.onClick = [this] { showActionSearch(); };
    // round 191u (perf): the "Search ( ? )" field and the layout switch keep their picture (a hover, a new text, the theme
    // or the scale draw it again); the toolbar's paint then only copies them
    paletteButton.setBufferedToImage (true);
    layoutSwitchButton.setBufferedToImage (true);
    {
        // (pictures without transparency: paint()'s own pixels under them drawn in once; a frame then copies them)
        const auto backdrop = [this] (juce::Graphics& g) {
            const juce::ScopedValueSetter<bool> drawing (paintingBackdrop, true);
            paint (g);
        };
        paletteButton.setBackdrop (backdrop);
        layoutSwitchButton.setBackdrop (backdrop);
    }
    paletteButton.setFlat (true);
    paletteButton.setWantsKeyboardFocus (false);
    paletteButton.setMouseClickGrabsKeyboardFocus (false);
    addChildComponent (paletteButton);
    // round 191u (round 3, item c3): the layout switch right of the menus
    layoutSwitchButton.setTooltip (tr ("The layout in use: click for the others (Pattern, Clip-launch, Simple) and Work like"));
    layoutSwitchButton.onClick = [this] { showLayoutSwitchMenu(); };
    layoutSwitchButton.setFlat (true);
    layoutSwitchButton.setWantsKeyboardFocus (false);
    layoutSwitchButton.setMouseClickGrabsKeyboardFocus (false);
    layoutSwitchButton.setComponentID ("toolbar.layoutSwitch");
    addChildComponent (layoutSwitchButton);
    rack.onGeneratorAdded = [this] { noteTipSignal ("addSynth"); }; // round 191u (f1)
    audioEditorButton.setTooltip (tr ("Open audio editor / New audio editor"));
    audioEditorButton.onClick = [this] { openMasterAudioEditor (false); };
    audioEditorButton.onRightClick = [this] { openMasterAudioEditor (true); };
    // FL's toolbar picker button (round 171c): a click opens the Plugin picker (F8); a right-click LYNX's quick-add palette
    pluginPickerButton.setTooltip (withKey (tr ("Plugin picker: every plugin as a picture; drag one onto the Channel Rack or the Mixer (right-click: quick-add palette)"),
                                            "view.pluginPicker"));
    pluginPickerButton.onClick = [this] { togglePluginPicker(); };
    pluginPickerButton.onRightClick = [this] { showQuickAdd(); };

    // transport: Play toggles play / stop-and-back; Stop returns to the start; double-click Stop = all notes off
    {
        // (round 190uk: the pause key as the key map has it: ⇧⌘Space on a Mac, where ⌘Space is Spotlight)
        const auto& pause = keyMap.chordsFor ("transport.pause");
        playButton.setTooltip (tr ("Play; pressed again, stops and goes back to where it started")
                               + (pause.empty() ? juce::String (" (Space)")
                                                : juce::String (" (Space; Ctrl+Space pauses)").replace ("Ctrl+Space", lynx::utf8text::toJuce (keys::displayString (pause.front())))));
    }
    // round 190np: the transport's controls by component ID (--demo, the tips' anchors)
    playButton.setComponentID ("toolbar.play");
    stopButton.setComponentID ("toolbar.stop");
    recordButton.setComponentID ("toolbar.record");
    patternModeButton.setComponentID ("toolbar.patternMode");
    songModeButton.setComponentID ("toolbar.songMode");
    tempoDisplay.setComponentID ("toolbar.tempo");
    // round 190pg: the editors by component ID (--demo: ui.find / ui.click with a "cell" reach a step, a key and step of
    // the Piano roll, a track and step of the Playlist, a Mixer track; docs/DEMO_MODE.md)
    perfMeter.setComponentID ("toolbar.cpu");
    rack.setComponentID ("channelRack");
    pianoRoll.setComponentID ("pianoRoll");
    playlist.setComponentID ("playlist");
    mixer.getStripsForSnapshot().setComponentID ("mixer.strips");
    playButton.onClick = [this] {
        // round 190jj: the Simple capsule's Play shows Pause while the song runs (BandLab), and pauses
        if (toolbarlayout::transportStates (toolbarLook).stopWhilePlaying
            && (engine.getTransport().playing.load() || engine.isCountingIn() || engine.isWaitingForInput()))
            playPause();
        else
            playStop();
    };
    stopButton.setTooltip (tr ("Stop and return to the start (double-click: back to the start and all notes off)"));
    stopButton.onClick = [this] { stopAndRewind(); };
    stopButton.onDoubleClick = [this] { // FL-like: a double Stop goes back to the very start (and silences hanging notes)
        engine.panic();
        stopAndRewind (true);
    };
    stopButton.onRightClick = [this] { showStopMenu(); };
    output.onModeChanged = [this] { saveUiSettings(); };
    hintBar.onMenu = [this] { return makeToolbarMenu(); }; // (round 190kn: FL's hint bar right-click = the toolbars menu)
    // round 190kn (FL's CPU panel): double-click = Plugin performance monitor; the menu's refresh rate is kept
    perfMeter.onOpenMonitor = [this] { showPluginMonitor (engine); };
    perfMeter.onRefreshChanged = [this] { saveUiSettings(); };
    // round 190zo-C: the RAM readout's breakdown (a click on it): the engine's parts
    perfMeter.memoryParts = [this] {
        toolbar::PerformanceMeter::MemoryParts parts;
        const auto use = SampleLibrary::memoryUse();
        parts.samplesRam = use.sampleBytes;
        parts.samples = use.samples;
        parts.stretchedRam = use.stretchedBytes - use.stretchedMappedBytes;
        parts.mapped = use.mappedBytes + use.stretchedMappedBytes;
        parts.mappedCount = use.mappedSamples;
        parts.budgetMapped = use.budgetMapped;
        parts.mappedResident = SampleLibrary::residentMappedBytes();
        parts.undo = (std::int64_t) engine.getUndoBytes();
        parts.undoSteps = (int) engine.getUndoStepCount();
        parts.ramBudget = SampleLibrary::ramBudget();
        return parts;
    };
    perfMeter.diskCacheBytes = [] {
        std::int64_t total = 0;
        for (const auto& entry : juce::RangedDirectoryIterator (SampleLibrary::cacheFolder(), false, "*", juce::File::findFiles))
            if (cacheview::clearableFile (cacheview::Kind::sampleCopies, entry.getFile().getFileName().toStdString()))
                total += entry.getFileSize();
        return total;
    };
    perfMeter.onOpenCacheSettings = [this] { openSettings (3); }; // (Settings › General, its Cache section)
    recordButton.setOnColour (theme::colour::record);
    recordButton.setIconColour (theme::colour::record.withMultipliedSaturation (0.8f));
    recordButton.onClick = [this] { toggleRecording(); };
    recordMenuButton.setTooltip (tr ("Recording options: what to record"));
    recordMenuButton.onClick = [this] { showRecordMenu(); };
    recordButton.onRightClick = [this] { showRecordMenu(); };

    // Pattern / Song: a two-segment switch (L toggles); right-click shows the matching panel
    // as in FL, a two-line switch in front of the transport buttons: pattern on top, song below
    patternModeButton.setText (tr ("Pattern"));
    songModeButton.setText (tr ("Song"));
    for (auto* b : { &patternModeButton, &songModeButton })
    {
        b->setOnColour (theme::colour::bg6);
        b->setIconColourWhenOn (theme::colour::textPrimary);
    }
    patternModeButton.setTooltip (tr ("Pattern mode: plays the current pattern in a loop") + " (L)\n" + tr ("Right-click: show the Channel Rack"));
    songModeButton.setTooltip (tr ("Song mode: plays the Playlist arrangement") + " (L)\n" + tr ("Right-click: show the Playlist"));
    patternModeButton.onClick = [this] {
        if (engine.getSong().mode != PlayMode::pattern)
            toggleMode();
    };
    songModeButton.onClick = [this] {
        if (engine.getSong().mode != PlayMode::song)
            toggleMode();
    };
    patternModeButton.onRightClick = [this] { showPanel (Panel::channelRack); };
    songModeButton.onRightClick = [this] { showPanel (Panel::playlist); };

    metronomeButton.setClickingTogglesState (true);
    metronomeButton.setOnColour (theme::colour::bg6);
    metronomeButton.setIconColourWhenOn (theme::colour::accent);
    metronomeButton.setTooltip (tr ("Metronome"));
    metronomeButton.onClick = [this] {
        engine.getTransport().metronome.store (metronomeButton.getToggleState());
        saveUiSettings(); // FL keeps it (ToolbarForm "MetronomeBtn", issue #152)
    };
    midiLight.onReconnect = [this] {
        engine.reconnectMidiInputs();
        midiInputTicks = 0; // shows the reopened inputs at the next tick
    };
    metronomeButton.onRightClick = [this] { showMetronomeMenu(); };

    // FL's MultiLinkBtn (round 177b-4): lit while "Multilink to controllers" is on; [RMB] FL's MLWheelMenu (round 190df)
    multilinkButton.setFlat (true);
    multilinkButton.setWantsKeyboardFocus (false);
    multilinkButton.onClick = [this] { runAction ("options.multilink"); };
    multilinkButton.onRightClick = [this] {
        auto menu = getMultilinkMenuForSnapshot();
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&multilinkButton));
    };

    typingPianoButton.setOnColour (theme::colour::bg6);
    typingPianoButton.setIconColourWhenOn (theme::colour::accent);
    typingPianoButton.onClick = [this] { toggleTypingPiano(); };
    typingPianoButton.onRightClick = [this] { showTypingPianoMenu(); };

    // count-in and wait-for-input switches next to the metronome, as in FL's recording panel
    for (auto* b : { &countInButton, &waitInputButton })
    {
        b->setOnColour (theme::colour::bg6);
        b->setIconColourWhenOn (theme::colour::accent);
    }
    countInButton.onClick = [this] { runAction ("record.countIn"); };
    waitInputButton.onClick = [this] { runAction ("record.waitForInput"); };
    // FL (manual "Toolbar panels", round 190ld): "Recording Count-in ... Right-Click to choose bars"; Wait for input's
    // right-click has "Only when recording" and "Respect recording filter"
    countInButton.onRightClick = [this] { makeCountInMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&countInButton)); };
    waitInputButton.onRightClick = [this] { makeWaitInputMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&waitInputButton)); };
    // round 170e2: FL's "Blend recorded notes" switch (on = overdub, off = replace) and its tempo tapper button
    blendButton.setOnColour (theme::colour::bg6);
    blendButton.setIconColourWhenOn (theme::colour::accent);
    blendButton.onClick = [this] { runAction ("record.blend"); };
    tapTempoButton.onClick = [this] {
        if (isClipLaunchWorkflow())
            liveTap(); // (round 190lr, DL-49: Live's Tap box taps)
        else
            openTempoTapper (engine);
    };
    tapTempoButton.onRightClick = [this] {
        if (isClipLaunchWorkflow())
            showLiveTapMenu();
    };
    // round 170e3: loop record, step edit and punch in/out as switches beside them
    for (auto* b : { &loopRecordButton, &stepEditButton, &punchButton })
    {
        b->setOnColour (theme::colour::bg6);
        b->setIconColourWhenOn (theme::colour::accent);
    }
    loopRecordButton.onClick = [this] { runAction ("record.loop"); };
    stepEditButton.onClick = [this] { runAction ("record.stepEdit"); };
    punchButton.onClick = [this] { runAction (toolbarLook == toolbarlayout::Look::live ? "record.punchIn" : "record.punch"); }; // (round 190lx: Live's Punch-In)

    for (int i = 0; i < workspace::panelCount; ++i)
    {
        const auto panel = (Panel) i;
        auto& b = panelButtons[(std::size_t) i];
        b.setFlat (true);
        b.setOnColour (theme::colour::bg5);
        b.setIconColourWhenOn (theme::colour::textPrimary);
        b.setTooltip (panelName (panel) + " (" + keys::displayString (keyMap.chordsFor (panelAction (panel)).empty() ? keys::Chord {}
                                                                                                          : keyMap.chordsFor (panelAction (panel)).front()) + ")\n"
                      + tr ("Click: show, focus or hide.  Right-click: show maximized"));
        b.onClick = [this, panel] { togglePanel (panel); };
        b.onRightClick = [this, panel] {
            showPanel (panel);
            if (! workspace.isMaximised (panel) && ! workspace.isDetached (panel))
                workspace.toggleMaximised (panel);
            refreshPanelButtons();
        };
    }

    patternBox.setTooltip (tr ("Current pattern (Numpad +/-: next/previous, F4: next empty, F2: rename)"));
    patternBox.onStep = [this] (int delta) { stepPatternFromSelector (delta); };
    gridBox.setScrollWheelEnabled (true);
    // round 190oo (PAT-18): the snap and pattern boxes keep one font size; a name too long for a narrow box (1280 px:
    // "Line (follows zoom)") ends in "..." instead of shrinking (Theme.cpp positionComboBoxText)
    for (auto* box : std::initializer_list<juce::ComboBox*> { &gridBox, &patternBox })
        box->getProperties().set ("lynxComboEllipsis", true);
    patternBox.onChange = [this]
    {
        const auto index = patternBox.getSelectedId() - 1; // (round 190ne: ids are pattern indices + 1)

        if (index >= 0 && index != engine.getSong().currentPattern)
            selectPattern (index);
    };

    // round 190zp-c (C-patterns 81f060, ledger mainmenu_toolbar-0389): FL's toolbar "+" (PatNextEmptyBtn, hint "New pattern
    // (find first / next empty)"): a click runs FindFirstEmptyPatAction, a right-click FindNextEmptyPatAction; both reach
    // FindFirstNextEmptyPatActionExecute (FLEngine 0xf20b70) -> FUN_012d8c20 with bit 0 (from the first pattern) for the
    // first one only and bit 1 clear, so the rename box opens on the pattern found. The appended pattern of LYNX's
    // other "New pattern" commands is appendNewPattern().
    newPatternButton.setTooltip (tr ("New pattern (find first / next empty)"));
    newPatternButton.onClick = [this] { runAction ("pattern.firstEmpty"); };
    newPatternButton.onRightClick = [this] { nextEmptyPattern(); };

    swingSlider.setRange (0.0, 1.0, 0.01);
    swingSlider.setDoubleClickReturnValue (true, 0.0);
    swingSlider.setValue (engine.getSong().swing, juce::dontSendNotification);
    swingSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    swingSlider.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };
    swingSlider.onValueChange = [this] { engine.editSong ([v = (float) swingSlider.getValue()] (Song& s) { s.swing = v; }); };
    // Issue #479 (round 190yr): FL's swing moves only the notes on the off-beat 1/16 steps, of channels whose Swing mix is
    // above 0. When the knob is let go and none of the patterns has such a note, the hint bar says why nothing changed
    swingSlider.onDragEnd = [this] {
        if (const auto why = swingSilentReason (engine.getSong()); why.isNotEmpty())
        {
            ui::Notice n;
            n.kind = ui::Notice::Kind::info;
            n.id = "swing.silent";
            n.text = tr ("Swing changes nothing in these patterns");
            n.detail = why;
            n.holdMs = 9000;
            ui::notify (std::move (n));
        }
    };
    swingSlider.setTooltip (tr ("Swing of the Channel Rack (all channels)"));
    swingSlider.setMouseClickGrabsKeyboardFocus (false);
    swingSlider.setWantsKeyboardFocus (false);

    patternMenuButton.setTooltip (tr ("Pattern: rename, color, clone, insert, split, length, delete"));
    patternMenuButton.onClick = [this] { showPatternMenu(); };


    // the workspace panels
    rack.onOpenPianoRoll = [this] { openPianoRoll(); };
    rack.onImportMidiFile = [this] (const juce::File& file) { importMidiFileWithWindow (file); }; // (round 190qj: a .mid below the channels)
    rack.onOpenTracker = [this] (int channel) { openTracker (engine, -1, channel); }; // (round 190ob)
    rack.actionKeyText = [this] (const char* actionId) { return shortcutText (actionId); };
    // round 190mk (DE-33, FL's manual): a click on a channel's piano roll preview shows / hides the Piano roll; a right-click
    // opens it scrolled to the clicked spot
    rack.onPreviewClick = [this] (int row) {
        if (row >= 0 && workspace.isPanelVisible (Panel::pianoRoll))
            togglePanel (Panel::pianoRoll);
        else
            openPianoRoll();
    };
    rack.onPreviewRightClick = [this] (int, double tick) {
        openPianoRoll();
        pianoRoll.centreOnTick (tick, 0.27); // (FL: the clicked spot about 27 % in from the left, capture 190mk A2.3)
    };
    mixerinput::openAudioSettings = [this] { openSettings ((int) SettingsPage::audio); };
    PatcherWindows::onBrowsePluginDatabase = [this] (bool) {
        showPanel (Panel::browser);
        browser.showPluginDatabaseForSnapshot(); // (its Generators and Effects folders open)
        if (auto* w = getTopLevelComponent())
            w->toFront (true);
    };
    rack.onOpenMixerInsert = [this] (int insert) { // double-click on a channel's route box
        showPanel (Panel::mixer);
        mixer.selectTrack (insert);
    };
    // issue #292 (round 190sw): the routing cables' gutter left of the Playlist (shown while its extra is on)
    routingCables.onOpenMixerInsert = rack.onOpenMixerInsert;
    playlist.onCablesStale = [this] { routingCables.stale(); };
    playlistArea.setCables (&routingCables);
    applyRoutingCables();
    playlist.onLinkedMixerTrack = [this] (int insert) { // round 190ft (FL FUN_012e3aa0): only while the mixer shows
        if (mixer.isShowing())
            mixer.selectTrack (insert);
    };
    playlist.onCustomizeHeader = [this] { showCustomize (2); }; // round 190ss (#300)
    playlist.onShowInsertRouting = [this] (int insert) { // round 190ss (#300): the I/O column: the insert in the Mixer
        if (! workspace.isPanelVisible (Panel::mixer))
            workspace.show (Panel::mixer);
        mixer.selectTrack (insert);
    };
    openMixerInsertHandler() = rack.onOpenMixerInsert; // and on the channel window's TRACK box (round 168s)
    // round 190tc: the automation clip window's Target links panel (FL 2026, live check raw/t2: Locate brings the Mixer
    // forward on the target's insert; a channel's control: its window)
    locateTargetHandler() = [this] (const AutomationTarget& t) {
        const auto& song = engine.getSong();
        switch (t.kind)
        {
            case AutomationTargetKind::mixerVolume: case AutomationTargetKind::mixerPan: case AutomationTargetKind::effectParam:
            case AutomationTargetKind::effectMix: case AutomationTargetKind::mixerSend: case AutomationTargetKind::mixerStereo:
            case AutomationTargetKind::effectEnabled: case AutomationTargetKind::mixerEq: // (round 190zh)
                if (t.index >= 0 && t.index < (int) song.mixer.size())
                {
                    showPanel (Panel::mixer);
                    mixer.selectTrack (t.index);
                    if (t.kind == AutomationTargetKind::effectParam || t.kind == AutomationTargetKind::effectMix
                        || t.kind == AutomationTargetKind::effectEnabled)
                        mixer.selectSlot (t.slot);
                }
                break;
            case AutomationTargetKind::vcaLevel: case AutomationTargetKind::crossfader:
                showPanel (Panel::mixer);
                break;
            case AutomationTargetKind::channelVolume: case AutomationTargetKind::channelPan: case AutomationTargetKind::channelParam:
            case AutomationTargetKind::channelAdjust:
                if (t.index >= 0 && t.index < (int) song.channels.size())
                    openChannelSettings (engine, t.index);
                break;
            case AutomationTargetKind::modulatorMacro:
                openModulators (engine);
                break;
            default: break;
        }
    };
    selectAutomationClipsHandler() = [this] (int automation) { // (FL's "Select automation clips in the playlist")
        std::vector<int> clips;
        const auto& song = engine.getSong();
        for (int i = 0; i < (int) song.playlist.size(); ++i)
            if (song.playlist[(std::size_t) i].kind == ClipKind::automation && song.playlist[(std::size_t) i].automation == automation)
                clips.push_back (i);
        if (! workspace.isPanelVisible (Panel::playlist))
            showPanel (Panel::playlist);
        playlist.selectClipsForSnapshot (clips);
    };
    channelWrapperItemsHandler() = [this] (int channel, wrappermenu::Spec& spec) { rack.fillWindowMenu (channel, spec); }; // (round 190in, R8)
    wrappermenu::browseParametersHandler() = [this] (bool effect, int index, int slot) { // (round 190oa, DF-120)
        if (! workspace.isPanelVisible (Panel::browser))
            runAction ("panel.browser");
        browser.revealProjectParameters (effect, index, slot);
    };
    locateInBrowserHandler() = [this] (const juce::File& file) { // (the sampler's File row, round 190df)
        showPanel (Panel::browser);
        browser.locateFile (file);
    };
    // the Sampler waveform menu's "Open in new sampler channel" / "... Fruity Granulizer channel" (round 190ey): the file in
    // a new channel of that kind (as the audio clip menu's Open in a new Sampler channel), its editor open
    openInNewChannelHandler() = [this] (const juce::File& file, InstrumentKind kind) {
        if (! file.existsAsFile())
            return;
        // round 190gk: "... Fruity Slicer channel" / "... Slicex channel": FL loads the plugin's template channel, then
        // the sample into it (SBONewMenuClick 0x11f8330, REA 190fl); LYNX's new channel of that kind, and its editor
        // loads the file as its own Load does (slices / regions as on a load)
        if (kind == InstrumentKind::fruityslicer || kind == InstrumentKind::slicex)
        {
            auto made = natives::makeChannel (kind, flStudioAccess());
            if (! made)
                return;
            // round 190gw (live check 190gu B3): the channel takes the sample's name, " #n" when taken
            made->name = samplerpage::openInNewChannelName (engine.getSong(), file.getFileNameWithoutExtension().toStdString());
            const auto added = rack.addChannel (*made, false);
            if (kind == InstrumentKind::slicex)
                loadSlicexSampleWhenOpened (added, file.getFullPathName());
            else
                loadSampleWhenOpened (added, file.getFullPathName());
            showPanel (Panel::channelRack);
            rack.toggleEditor (added, false);
            loadSlicexSampleWhenOpened (-1, {}); // (an editor that did not open forgets it)
            loadSampleWhenOpened (-1, {});
            return;
        }
        ChannelDef c;
        c.instrument = kind;
        audioclips::loadSampleInto (c, file.getFullPathName().toStdString(), file.getFileNameWithoutExtension().toStdString());
        c.instrument = kind; // (loadSampleInto keeps the Granulizer; a sampler stays one)
        c.name = samplerpage::openInNewChannelName (engine.getSong(), file.getFileNameWithoutExtension().toStdString()); // (round 190gw)
        const auto added = rack.addChannel (c, false);
        showPanel (Panel::channelRack);
        rack.toggleEditor (added, false);
    };
    mixer.onInstrumentDropped = [this] (int insert, ChannelDef c) { rack.addChannel (std::move (c), true, insert); };
    rackViewport.setViewedComponent (&rack, false);
    rackViewport.setScrollBarsShown (true, true);
    workspace.setContent (Panel::playlist, playlistArea, "Playlist", Icon::playlist);
    workspace.setContent (Panel::channelRack, rackViewport, "Channel rack", Icon::channelRack);
    workspace.setContent (Panel::pianoRoll, pianoRoll, "Piano roll", Icon::pianoRoll);
    workspace.setContent (Panel::mixer, mixer, "Mixer", Icon::mixer);
    workspace.setContent (Panel::browser, browser, "Browser", Icon::browser);
    workspace.setTitleTooltip (Panel::channelRack, tr ("Shift+wheel here changes the pattern"));
    // FL keeps the channel filter, the global swing and the graph editor switch in the rack's title bar
    rackFilterBox.text = rack.filterName();
    rackFilterBox.onClick = [this] { rack.showFilterMenu (&rackFilterBox); };
    rack.onFilterChanged = [this] {
        rackFilterBox.text = rack.filterName();
        rackFilterBox.repaint();
        rackGraphButton.setToggleState (rack.areGraphLanesShown(), juce::dontSendNotification);
        rackPianoRollButton.setToggleState (rack.isPianoRollView(), juce::dontSendNotification);
        rackLoopButton.setToggleState (rack.isLoopingOn(), juce::dontSendNotification);
    };
    rackGraphButton.setClickingTogglesState (false);
    rackGraphButton.onClick = [this] { rack.toggleGraphLanes(); };
    // the step sequencer / piano-roll view switch (FL keeps it in the rack's title bar too)
    rackPianoRollButton.setClickingTogglesState (false);
    rackPianoRollButton.setOnColour (theme::colour::bg6);
    rackPianoRollButton.setIconColourWhenOn (theme::colour::accent);
    rackPianoRollButton.onClick = [this] { runAction ("rack.pianoRollView"); };
    ui::setHint (rackPianoRollButton, tr ("Piano-roll view: every channel shows its notes as a miniature piano roll (click one to edit it) "
                                          "instead of the step buttons; click again for the steps"));
    rackTitleTools.addAndMakeVisible (rackPianoRollButton);
    // Follow (issue #12): a long pattern pages along with the playing step
    rackFollowButton.setClickingTogglesState (false);
    rackFollowButton.setOnColour (theme::colour::bg6);
    rackFollowButton.setIconColourWhenOn (theme::colour::accent);
    rackFollowButton.setWantsKeyboardFocus (false);
    rackFollowButton.setMouseClickGrabsKeyboardFocus (false);
    rackFollowButton.setToggleState (EditorGlobals::get().isFollowingView (EditorGlobals::FollowView::channelRack), juce::dontSendNotification);
    rackFollowButton.setTooltip (tr ("Follow: a pattern longer than the Channel Rack pages along with the playing step; off, it stays where you scrolled"));
    ui::setQuickTip (rackFollowButton, tr ("Follow the playhead"));
    rackFollowButton.onClick = [this] { runAction ("rack.follow"); };
    rackTitleTools.addAndMakeVisible (rackFollowButton);
    // FL's Loop button (round 165f-rack): click switches the pattern's channel looping, right-click its loop type and burns
    rackLoopButton.setClickingTogglesState (false);
    rackLoopButton.setOnColour (theme::colour::bg6);
    rackLoopButton.setIconColourWhenOn (theme::colour::accent);
    rackLoopButton.onClick = [this] { rack.toggleLooping(); };
    rackLoopButton.onRightClick = [this] { rack.showLoopMenu (&rackLoopButton); };
    ui::setHint (rackLoopButton, tr ("Channel looping: channels shorter than the pattern repeat to its end (polyrhythms)  [LMB] on / off  "
                                     "[RMB] loop type (step channels, all channels, advanced) and Burn to pattern"));
    rackTitleTools.addAndMakeVisible (rackLoopButton);
    // Loop Starter (round 168b; FL 25's dice in the Channel Rack): a drum loop of the genre's kit, re-rolled with dice
    rackLoopStarterButton.setWantsKeyboardFocus (false);
    rackLoopStarterButton.onClick = [this] { loopstarterui::open (engine); };
    ui::setHint (rackLoopStarterButton, tr ("Loop Starter: pick a genre and get a drum loop (kit channels with steps) to re-roll and send to the Playlist"));
    rackTitleTools.addAndMakeVisible (rackLoopStarterButton);
    // the pattern selector (issue #9): change the pattern the rack edits right from its title bar
    rackPatternSelector.onStep = [this] (int delta) { stepPatternFromSelector (delta); };
    rackPatternSelector.onMenu = [this] { showRackPatternList(); };
    ui::setHint (rackPatternSelector, tr ("Pattern the Channel Rack edits: [LMB] on the name: the list of patterns, on the arrows: previous / next  [Wheel] step") + "  " + tr ("[LMB] drag up / down: step through the patterns"));
    rackTitleTools.addAndMakeVisible (rackPatternSelector);
    rackTitleTools.addAndMakeVisible (rackFilterBox);
    rackTitleTools.addAndMakeVisible (rackNameGrip); // (round 190zg-b, rack-0183)
    rackTitleTools.addAndMakeVisible (swingSlider);
    // the pattern length in bars (issue #12)
    rackLengthBox.onSet = [this] (int bars) {
        const auto index = engine.getSong().currentPattern;
        const auto ticks = (std::int64_t) juce::jlimit (0, 999, bars) * engine.getSong().barTicks();
        // (round 190uf: a length chosen here is the pattern's own: a draft length stops being one)
        if (index >= 0 && index < (int) engine.getSong().patterns.size()
            && (engine.getSong().patterns[(std::size_t) index].setLength() != ticks || engine.getSong().patterns[(std::size_t) index].draftLength))
            engine.editSong ([index, ticks] (Song& s) { s.patterns[(std::size_t) index].lengthTicks = ticks; s.patterns[(std::size_t) index].draftLength = false; });
        refreshRackLengthBox();
    };
    rackLengthBox.onMenu = [this] { showPatternLengthMenu(); };
    ui::setHint (rackLengthBox, tr ("Pattern length in bars: [LMB] drag or [Wheel] change it  [2xLMB] automatic (from the notes)  [RMB] menu"));
    ui::setQuickTip (rackLengthBox, tr ("Pattern length (bars)"));
    rackTitleTools.addAndMakeVisible (rackLengthBox);
    rackTitleTools.addAndMakeVisible (rackGraphButton);
    rackTitleTools.layout = [this] {
        // #229 (round 190nq): left to right at their full widths; a narrow Channel rack hides the tools that no longer fit
        // (from the right end) instead of letting them run under its buttons
        auto r = rackTitleTools.getLocalBounds();
        auto place = [&r] (juce::Component& c, int width, int gapBefore, int dy, bool fixedHeight = false) {
            const auto gap = r.getX() > 0 ? gapBefore : 0;
            const auto fits = r.getWidth() >= gap + width;
            c.setVisible (fits);
            if (! fits)
            {
                r.setWidth (0);
                return;
            }
            r.removeFromLeft (gap);
            auto box = r.removeFromLeft (width);
            c.setBounds (fixedHeight ? box : box.reduced (0, dy));
        };
        place (rackPatternSelector, rackPatternSelectorWidth, 0, 3);
        place (rackFilterBox, rackFilterBoxWidth, 6, 3);
        place (rackNameGrip, ui::RackNameGrip::width, 4, 3); // (round 190zg-b, rack-0183: FL's splitter, after the filter box)
        place (swingSlider, 26, 4, 0, true);
        place (rackLengthBox, rackLengthBoxWidth, 4, 3);
        // issue #461 (round 190xm): the buttons as tall as the boxes beside them (24 px, centred), not 28 px from the top
        place (rackGraphButton, 24, 4, 3);
        place (rackPianoRollButton, 24, 4, 3);
        place (rackFollowButton, 24, 4, 3);
        place (rackLoopButton, 24, 4, 3);
        place (rackLoopStarterButton, 24, 4, 3);
    };
    workspace.setTitleAccessory (Panel::channelRack, &rackTitleTools, rackTitleToolsWidth);
    // FL's "Mixer layout" (issue #52), after LYNX's S / M chips (round 190qh)
    workspace.setTitleAccessory (Panel::mixer, &mixer.getTitleTools(), MixerTitleTools::width);
    mixer.getStripsForSnapshot().onLayoutChanged = [this] {
        mixer.getLayoutBox().repaint();
        mixer.selectTrack (mixer.getStripsForSnapshot().getSelectedTrack()); // keep the selected strip in view
        saveUiSettings();
    };
    workspace.onPanelMenu = [this] (Panel panel, juce::PopupMenu& menu) { addPanelMenuItems (panel, menu); };
    // round 190qx: each panel's "How to use this..." (the Playlist's panel holds the clip grid / the Simple timeline there)
    workspace.howToFor = [this] (Panel panel) {
        if (panel == Panel::playlist && layoutStyle == layoutstyle::Style::clipLaunch)
            return howto::Window::clipGrid;
        if (panel == Panel::playlist && layoutStyle == layoutstyle::Style::simple)
            return howto::Window::simple;
        const howto::Window guides[] = { howto::Window::playlist, howto::Window::channelRack, howto::Window::pianoRoll, howto::Window::mixer, howto::Window::browser };
        return guides[juce::jlimit (0, workspace::panelCount - 1, (int) panel)];
    };
    // round 190qx: the notices' window, and the one-time tip of an automation lane
    ui::addNoticeHost (this);
    // round 190zo (audit 190zl finding 2): a hosted plugin that holds the message thread while it is made (a licence-wrapped
    // one, or one that took a second or more before) gets a "Loading ..." note painted first, so the window says why it
    // waits; one made in a separate process gets it after half a second, repainted while the window waits for it
    {
        auto watch = std::make_shared<PluginCreationWatch>();
        const auto show = [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String& name) {
            if (safe == nullptr)
                return;
            ui::Notice n;
            n.id = "plugin.loading";
            n.text = tr ("Loading {0}...", { name });
            n.holdMs = 120000;
            ui::notify (std::move (n));
            ui::paintNoticesNow();
        };
        auto shown = std::make_shared<bool> (false);
        // round 192a: a plugin that waits for its turn in its group's process: after 3 s the note says which plugin it waits
        // for, and takes a Cancel where nothing would be left behind (AudioEngine::editSongOrCancel). `line`: what it says now
        struct InLine
        {
            bool shown = false;
            juce::String detail;
        };
        auto line = std::make_shared<InLine>();
        watch->line = [shown, line, safe = juce::Component::SafePointer<MainComponent> (this)] (const PluginCreationWatch::Line& now) {
            if (safe == nullptr || (! line->shown && (now.begun || now.seconds < 3.0)))
                return true;
            auto detail = now.begun ? juce::String() : now.busy.isNotEmpty() ? tr ("Waiting for {0} to get ready...", { now.busy }) : line->detail;
            if (! std::exchange (line->shown, true) || detail != line->detail)
            {
                line->detail = detail;
                *shown = true;
                ui::Notice n;
                n.id = "plugin.loading";
                n.text = tr ("Loading {0}...", { now.name });
                n.detail = detail;
                n.holdMs = 600000; // (`end` closes it)
                if (now.canCancel)
                {
                    n.actionText = tr ("Cancel");
                    n.action = [] {}; // (nothing is dispatched while it shows: its click is looked for below)
                }
                ui::notify (std::move (n));
                ui::paintNoticesNow();
            }
            return ! (now.canCancel && ui::noticeActionClicked ("plugin.loading"));
        };
        watch->begin = [show, shown, line] (const juce::String& name, bool slow) {
            *line = {};
            *shown = slow;
            if (slow)
                show (name);
        };
        watch->waiting = [show, shown, safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String& name, double seconds) {
            if (! *shown && seconds >= 0.5)
            {
                *shown = true;
                show (name);
            }
            else if (*shown && safe != nullptr)
                ui::paintNoticesNow();
        };
        watch->end = [shown] (const juce::String&, double) {
            if (*shown)
                ui::dismiss ("plugin.loading");
            *shown = false;
        };
        // round 191p: a save (or an export, a copy...) that waits for a separate-process plugin's settings
        watch->state = [safe = juce::Component::SafePointer<MainComponent> (this), at = std::make_shared<double> (0.0)] (const juce::String& name, double seconds) {
            if (safe == nullptr || seconds < 1.0)
            {
                *at = 0.0;
                return;
            }
            if (*at == 0.0)
            {
                ui::Notice n;
                n.id = "plugin.stateWait";
                n.text = tr ("Waiting for the settings of {0}...", { name });
                n.holdMs = 1500; // (it stays as long as the wait: nothing runs meanwhile)
                ui::notify (std::move (n));
            }
            *at = seconds;
            ui::paintNoticesNow();
        };
        setPluginCreationWatch (std::move (watch));
    }
    ui::openPluginManager = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->showPluginManager();
    };
    // round 190tj (issue #358): the "Notes..." items of the track, insert, marker and clip menus
    NotesPanel::openFor = [this] (itemnotes::Kind kind, int index) { openNotesFor ((int) kind, index); };
    howto::onWindowShown = [safe = juce::Component::SafePointer<MainComponent> (this)] (howto::Window w, juce::Component*) {
        if (safe != nullptr && w == howto::Window::automation)
            safe->maybeShowWindowTip (onboarding::Tip::automationLanes, &safe->playlist);
    };
    workspace.onFocusChanged = [this] (Panel panel) {
        refreshPanelButtons();
        // another panel took over (a click, F5..F9): the Browser's search box gives the keys back (issue #9)
        if (panel != Panel::browser)
            browser.leaveSearchBox();
    };
    workspace.onKeyInDetachedWindow = [this] (const juce::KeyPress& key) { return keyPressed (key); };
    PluginWindows::setDockWorkspace (&workspace); // FL's docked plugin windows float there (issue #116, developer switch)
    // round 190xt (audit UX-pluginWrapper-C02): the wrapper menu's key captions from this key map, not literals
    wrappermenu::keyCaptionLookup() = [this] (const char* actionId) {
        const auto& chords = keyMap.chordsFor (actionId);
        return chords.empty() ? juce::String() : juce::String (keys::displayString (chords.front()));
    };
    setEditorDock (&workspace); // and LYNX's own editor windows (round 190ev)
    workspace.onTitleWheel = [this] (Panel panel, const juce::MouseEvent& ev, const juce::MouseWheelDetails& wheel) {
        if (panel == Panel::channelRack && ev.mods.isShiftDown())
            selectPattern (stepPattern (engine.getSong(), (wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX) > 0.0f ? -1 : 1));
    };
    workspace.onTitleRightClick = [this] (Panel panel, const juce::MouseEvent&) {
        if (panel == Panel::channelRack)
            showPatternMenu();
    };
    workspace.onMiddleClick = [this] { // (round 190ye: FL's middle click on the empty desktop opens the Plugin picker)
        if (pluginPickerView == nullptr)
            togglePluginPicker();
    };
    workspace.onDefaultLayout = [this] {
        fitChannelRack (true);
        // round 190y0 (part A1): a first start in the Simple or Clip-launch layout (no workspace saved yet) gets that
        // layout's own first look, as a switch to it does: FL's Channel rack stays closed (one click away)
        if (layoutStyle != layoutstyle::Style::pattern)
        {
            applyStyleDefaultPanels (layoutStyle);
            refreshPanelButtons();
        }
    };
    workspace.setPersistent (persistent);
    playlist.onOpenPattern = [this] { showPanel (Panel::channelRack); };
    playlist.onOpenPianoRoll = [this] {
        // edit a channel that plays in this pattern
        const auto& song = engine.getSong();
        const auto& notes = song.activePattern().notes;
        const auto channel = engine.getSelectedChannel();
        if (! notes.empty() && std::none_of (notes.begin(), notes.end(), [channel] (const Note& n) { return n.channel == channel; }))
            engine.setSelectedChannel (notes.front().channel);
        openPianoRollAt (playlist.takeOpenedAtPatternTick());
    };
    // round 190qp: a clip of an instrument track in Track-only mode / the Simple layout (its channel already selected)
    playlist.onOpenTrackClipNotes = [this] (int track) {
        if (layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr && simpleWorkflow->openNotesOf (track))
            return;
        openPianoRollAt (playlist.takeOpenedAtPatternTick());
    };
    // FL 2026 (round 190so): a Picker pattern opens what "Edit patterns in" says, as a clip does; Alt changes nothing there.
    // PR #344's extra: always the Piano roll (core/PlaylistViewOptions.h › patternclipopen)
    picker.onOpenPattern = [this] (bool) {
        const auto& song = engine.getSong();
        const auto p = song.currentPattern;
        const auto notes = p >= 0 && p < (int) song.patterns.size() && hasPianoRollNotes (song.patterns[(std::size_t) p]);
        const auto* lane = p >= 0 && p < (int) song.patterns.size() ? PlaylistComponent::firstEventLane (song.patterns[(std::size_t) p]) : nullptr;
        if (patternclipopen::opensPianoRoll (PlaylistComponent::editPatternsIn, notes, false))
            openPianoRoll();
        else if (patternclipopen::opensEventEditor (PlaylistComponent::editPatternsIn, notes, lane != nullptr, false))
            openEventEditor (engine, lane->target); // (round 190zp-c: Piano roll or event editor)
        else
            showPanel (Panel::channelRack);
    };
    picker.onPatternMenu = [this] { makePatternMenu (picker.pickedPatterns()).showMenuAsync (juce::PopupMenu::Options().withMousePosition()); };
    picker.onOptionsChanged = [this] { saveUiSettings(); }; // (round 190yq: Show empty patterns)
    picker.onNewPattern = [this] { appendNewPattern(); };
    playlist.onRenamePattern = [this] (int p) { showRenamePattern (p); };
    playlist.onGeneratorAdded = [this] (int channel, InstrumentKind kind) { rack.openGeneratorWindow (channel, kind); }; // round 190dx
    playlist.onViewOptionChanged = [this] { saveUiSettings(); };
    playlist.onOpenInSampler = [this] (int channel) {
        // the audio clip's file in a new Sampler channel (to play it from notes), its settings open
        const auto& song = engine.getSong();
        if (channel < 0 || channel >= (int) song.channels.size())
            return;
        ChannelDef c;
        c.name = song.channels[(std::size_t) channel].name;
        c.instrument = InstrumentKind::sampler;
        c.samplePath = song.channels[(std::size_t) channel].samplePath;
        c.colour = song.channels[(std::size_t) channel].colour;
        const auto added = rack.addChannel (c, false);
        showPanel (Panel::channelRack);
        rack.toggleEditor (added, false);
    };
    ui::setHint (pianoRoll, tr ("Piano Roll: [LMB] add a note, drag to move  [RMB] delete  [Ctrl][LMB] drag to select  [Ctrl][Wheel] zoom"));
    ui::setHint (playlist, tr ("Playlist: [LMB] paint the current pattern  [RMB] delete  [Ctrl][LMB] drag to select  [Ctrl][Wheel] zoom"));

    // recent files (stored in %APPDATA%\LYNX)
    recent.setMaxNumberOfItems (50); // (FL keeps up to 50: File › Recent projects › More; round 190ih)
    recent.restoreFromString (PluginHost::settingsFolder().getChildFile ("recentes.txt").loadFileAsString());
    addAndMakeVisible (menuBar);
    // issue #322 (round 190sw): the model macOS's menu bar shows (core/MacMenuBar.h; in, and the row out, as the setting says)
    juce::MenuBarModel& ownModel = *this; // (a private base: converted here, where it is accessible)
    macMenu = std::make_unique<MacMenuModel> (ownModel, [this] (const juce::String& text) { return keyForShortcutText (text); });
    // the window's row follows the setting now; the system menu bar only once the window is built (the end of this
    // constructor): JUCE builds every menu as the model is installed, and the menus read parts of the window made further
    // down. Built here, the File menu crashed (the macOS CI self-test was killed at start; the same build of the menus on
    // Linux at this point crashes too)
    applyMacMenu (false);

    for (auto* c : std::initializer_list<juce::Component*> { &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton, &audioEditorButton, &playButton, &stopButton,
                                                             &recordButton, &recordMenuButton, &patternModeButton, &songModeButton, &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton,
                                                             &blendButton, &tapTempoButton, &loopRecordButton, &stepEditButton, &punchButton, &tempoDisplay, &patternBox, &newPatternButton, &patternMenuButton, &pluginPickerButton, &timeDisplay,
                                                             &songPosition, &masterVolume, &masterPitch, &perfMeter, &chordPanel, &keyPanel, &output, &hintBar, &tweakReadout, &workspace, &midiLight,
                                                             &multilinkButton, &linkToggle })
    {
        addAndMakeVisible (c);
        c->setMouseClickGrabsKeyboardFocus (false); // the PC keyboard stays with the main window
    }
    addChildComponent (secondaryTime); // round 190so (#343): placed by the Pattern toolbar's layout while its extra is on
    secondaryTime.setMouseClickGrabsKeyboardFocus (false);
    initCustomise(); // round 190ss (ui/Customise190ss.inc): the pinned actions, the Working time panel, the keyboard button's middle click
    menuui::load (persistent); // round 190tr (#300): the user's menus (Customize › Menus, menus.txt)
    // the dancers of the project's dance channels (FL's Fruity Dance) over the workspace (round 165e)
    danceStage = std::make_unique<DanceStage> (engine);
    danceStage->setMouseClickGrabsKeyboardFocus (false);
    addAndMakeVisible (*danceStage);

    for (auto& b : panelButtons)
    {
        addAndMakeVisible (b);
        b.setMouseClickGrabsKeyboardFocus (false);
        b.setWantsKeyboardFocus (false);
    }

    for (auto* b : std::initializer_list<juce::Component*> { &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton, &audioEditorButton, &playButton, &stopButton,
                                                             &recordButton, &recordMenuButton, &patternModeButton, &songModeButton, &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton,
                                                             &blendButton, &tapTempoButton, &loopRecordButton, &stepEditButton, &punchButton, &newPatternButton, &patternMenuButton, &pluginPickerButton })
        b->setWantsKeyboardFocus (false);

    for (auto* b : { &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton, &audioEditorButton, &recordMenuButton, &newPatternButton, &patternMenuButton,
                     &pluginPickerButton, &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton, &blendButton, &tapTempoButton, &loopRecordButton, &stepEditButton, &punchButton })
        b->setFlat (true);

    // a light header: every toolbar button is flat; "on" is a faint wash, in the accent for the states that
    // matter while working (playing, recording, metronome, recording options)
    {
        using namespace theme;
        const auto onWash = colour::accent.withAlpha (theme::alpha::tint), onIcon = colour::accentHover; // (round 170e3: a clearer "on")
        for (auto* b : { &playButton, &stopButton, &recordButton, &patternModeButton, &songModeButton })
            b->setFlat (true);
        playButton.setOnColour (onWash);
        playButton.setIconColourWhenOn (onIcon);
        recordButton.setOnColour (colour::record.withAlpha (0.2f));
        recordButton.setIconColourWhenOn (colour::record);
        saveButton.setOnColour (onWash); // (round 190ih: the save reminder's blink)
        saveButton.setIconColourWhenOn (onIcon);
        // round 190jo (FM-2): on FL's tiles a switch shows an accent outline under the mouse; the "on" fill is the
        // switch's own (owner 2026-12-02: the old on-look preview read as a pressed/on button)
        for (auto* b : { &playButton, &recordButton, &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton, &blendButton, &loopRecordButton,
                          &stepEditButton, &punchButton, &multilinkButton, &snapToggleButton })
            b->setHoverShowsOn (true);
        for (auto* b : { &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton, &blendButton, &loopRecordButton, &stepEditButton, &punchButton,
                          &patternModeButton, &songModeButton, &multilinkButton })
        {
            b->setOnColour (onWash);
            b->setIconColourWhenOn (onIcon);
        }
        for (auto& b : panelButtons)
        {
            b.setOnColour (colour::textPrimary.withAlpha (0.08f));
            b.setIconColourWhenOn (colour::textPrimary);
        }
        // round 190je (one state rule): the transport and the save reminder light up when they act, they are not
        // switches whose "on" look a hover should preview (the others with "on" colours are)
        for (auto* b : { &playButton, &recordButton, &saveButton })
            b->setToggleLook (false);
    }
    quickTips = std::make_unique<ui::QuickTipWindow>();

    ui::installSliderContract();
    // FL's Last tweaked and automation recording (REA round 143): every automatable control reports its moves
    modring::setEngine (&engine); // round 190ox: the knobs' modulation rings
    ui::onTweak = [this] (const AutomationTarget& t) {
        engine.noteTweaked (t);
        engine.controlTweakedForUndo(); // (round 190mv, DF-134: FL's "Undo knob tweaks")
    };
    // round 190tv (issue #364): FL merges a spin's wheel notches on one control into one undo step
    ui::onWheelStep = [this] (const juce::String& control) {
        engine.wheelStepForUndo ((std::uint64_t) std::hash<std::string>() (control.toStdString()) | 1u);
    };
    // Options › Theme › Startup sound: its Play button (issue #12)
    themeui::previewStartupSound = [this] (const juce::String& path) {
        std::shared_ptr<const SampleData> sound;
        if (path.isNotEmpty() && juce::File (path).existsAsFile())
            sound = engine.getSampleLibrary().load (path);
        engine.previewSample (sound != nullptr ? sound : makeStartupSample());
    };
    // the toolbar's last-tweaked read-out opens the parameter's own menu (FL's Tools › Last tweaked; round 162d)
    tweakReadout.onClick = [this] {
        makeLastTweakedMenu (0).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tweakReadout));
    };
    // FL's "Edit events in piano roll" (REA round 146): the channel's own parameter selects its channel
    onEditEventsInPianoRoll = [this] (const AutomationTarget& t) {
        const auto onChannel = t.kind == AutomationTargetKind::channelVolume || t.kind == AutomationTargetKind::channelPan
                               || t.kind == AutomationTargetKind::channelParam || t.kind == AutomationTargetKind::channelAdjust;
        if (onChannel && t.index >= 0 && t.index < (int) engine.getSong().channels.size())
            engine.setSelectedChannel (t.index);
        openPianoRoll();
        pianoRoll.showEventLane (t);
    };
    PluginWindows::onGesture = [this] (const juce::AudioPluginInstance& plugin, int param, bool starting) {
        if (const auto t = engine.targetOfPlugin (plugin, param))
        {
            if (starting)
                engine.noteTweaked (*t, true);
            else
                engine.tweakReleased (*t);
        }
    };
    // round 191c (H-pluginState): a change in a hosted plugin's own editor is one undo step per gesture
    PluginWindows::onEditorEdit = [this] (const juce::AudioPluginInstance& plugin, bool starting, bool real) {
        if (starting)
            engine.pluginEditBegin (plugin, real);
        else
            engine.pluginEditEnd (plugin, real);
    };
    engine.nameAutomation = [this] (const AutomationTarget& t) { return describeAutomationTarget (engine, t).toStdString(); };
    externaldrag::install(); // issue #174: drags onto a hosted plugin's own editor become the system's file drag
    ui::installTypeAhead(); // issue #182: type-to-jump in menus, dropdowns and lists (JUCE fix 37)
   #if JUCE_PLUGINHOST_VST3
    // round 177b: a right-click on a VST3 plugin's knob (when the plugin asks the host for the parameter's menu) offers
    // LYNX's parameter items first: Create automation clip, Edit events, Link to MIDI / internal controller...
    vst3MenuEngine() = &engine;
    juce::lynxVst3ParamMenuHook = [] (juce::AudioPluginInstance& plugin, int param, juce::PopupMenu& menu) {
        if (auto* e = vst3MenuEngine())
            if (const auto t = e->targetOfPlugin (plugin, param))
            {
                menu.addSectionHeader ("LYNX SHARE - " + describeAutomationTarget (*e, *t));
                addAutomationItem (menu, *e, *t, true);
            }
    };
   #endif
    addAndMakeVisible (gridBox); // global grid (editors)
    snapToggleButton.setFlat (true);
    snapToggleButton.setOnColour (juce::Colours::transparentBlack);
    snapToggleButton.setIconColourWhenOn (theme::colour::accent);
    snapToggleButton.setWantsKeyboardFocus (false);
    snapToggleButton.setMouseClickGrabsKeyboardFocus (false);
    snapToggleButton.setToggleState (EditorGlobals::get().getGridOption() != grid::noneOption, juce::dontSendNotification);
    snapToggleButton.onClick = [this] {
        EditorGlobals::get().toggleGrid();
        snapToggleButton.setToggleState (EditorGlobals::get().getGridOption() != grid::noneOption, juce::dontSendNotification);
    };
    addAndMakeVisible (snapToggleButton);
    engine.addChangeListener (this);
    // MIDI controller profiles (round 190aw): LYNX as the controllers see it
    controllerBridge = std::make_unique<ControllerBridge> (engine, ControllerBridge::Window {
        [this] (const std::string& action) { return runAction (action); },
        [this] { return mixer.getSelectedTrack(); },
        [this] (int track) { mixer.selectTrack (track); } });
    engine.setControllerSurface (controllerBridge.get());
    // "Omni" links of mixer-slot controls follow the selected mixer track (round 190bt)
    engine.selectedMixerTrackForLinks = [this] { return mixer.getSelectedTrack(); };
    // round 190ef: the MIDI mappings of slots, scenes and transport switches act here; the transport is mappable
    engine.onRemoteFire = [this] (const remotemap::Fire& f) { fireRemote (f); };
    mapmode::tag (playButton, remotemap::Target::of (RemoteAction::play));
    mapmode::tag (stopButton, remotemap::Target::of (RemoteAction::stop));
    mapmode::tag (recordButton, remotemap::Target::of (RemoteAction::record));
    mapmode::tag (metronomeButton, remotemap::Target::of (RemoteAction::metronome));
    // round gap190og (mapping-0028): Live's overdub "+", Punch-In, Loop and Punch-Out switches (the Clip-launch bar's)
    mapmode::tag (blendButton, remotemap::Target::of (RemoteAction::overdub));
    mapmode::tag (punchButton, remotemap::Target::of (RemoteAction::punchIn));
    mapmode::tag (liveLoopButton, remotemap::Target::of (RemoteAction::loopSwitch));
    mapmode::tag (punchOutButton, remotemap::Target::of (RemoteAction::punchOut));
    mapmode::tag (tempoDisplay, remotemap::Target::parameter ({ AutomationTargetKind::tempo, 0, 0, 0 }));
    setTypingPiano (typingPiano);
    setKeyboardSettingsListener ([this] { saveUiSettings(); }); // round 190ds: the keyboards' modes are UI settings
    // round 190zp-c (K-layoutPattern 3ef80d): the tool windows a project reopens with (ToolWindow.h)
    setToolWindowReopener ([this] (const juce::String& kind, bool queryOnly) {
        const bool known = kind == "touch-keyboard" || kind == "history" || kind == "tracker" || kind == "tempo-tapper" || kind == "plugin-monitor";
        if (! known || queryOnly)
            return known;
        if (kind == "touch-keyboard" && ! isTouchKeyboardOpen()) toggleTouchKeyboard (engine);
        else if (kind == "history") showHistory();
        else if (kind == "tracker" && ! isTrackerOpen()) openTracker (engine);
        else if (kind == "tempo-tapper") openTempoTapper (engine);
        else if (kind == "plugin-monitor") showPluginMonitor (engine);
        return true;
    });
    setTypingKeyLetters ([this] (int key) -> std::string {
        // the letter of the typing key that plays `key` (FL's layout; the first key of the layout that does), Keys mode
        if (! typingPiano)
            return {};
        if (liveTypingActive()) // round 190yl: Live's Computer MIDI Keyboard (core/LiveKeys.h)
        {
            for (const char letter : std::string ("AWSEDFTGYHUJKOLP;"))
                if (const auto lk = livekeys::liveTypingKey (letter);
                    livekeys::liveTypingBaseNote + 12 * liveTypingOctave + lk.semitone + typingRoot == key)
                    return std::string (1, letter);
            return {};
        }
        for (const char letter : std::string ("ZSXDCVGBHNJMQ2W3ER5T6Y7UI9O0P,L.;/")) // (the Q row before its duplicates , . /)
            if (const auto notes = keys::typingPianoKey (letter, typingOctave, typingRoot, typingLayout).notes; ! notes.empty() && notes.front() == key)
                return std::string (1, letter);
        return {};
    });
    refreshRecordOptionButtons();
    refreshToolbar();
    refreshPanelButtons();
    setToolbarLayout (toolbarLayout, false); // icon sizes and row height (loaded with the UI options)
    if (persistent && toolbarLayout.uiScale != 100)
        juce::Desktop::getInstance().setGlobalScaleFactor ((float) toolbarLayout.uiScale / 100.0f);
    if (persistent) // (round 190zg-c: the Interface size hint, once, after the window is up)
        juce::Timer::callAfterDelay (2500, [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->offerInterfaceSize(); });

    addChildComponent (chordNearHint);
    chordPanel.onMenu = [this] { showChordPanelMenu(); };
    keyPanel.onClick = [this] { showKeyMenu(); };
    keyPanel.onPart = [this] (int part) { showKeyPart (part); }; // (round 190oo, O-5)
    linkToggle.setComponentID ("toolbar.link");
    linkToggle.onConfigure = [this] { openSettings ((int) SettingsPage::link); };
    keyPanel.setComponentID ("toolbar.key"); // (round 190dv: the first-song tour's ring)
    refreshKeyPanel();
    PianoRollComponent::onSelectedKeys = [this] (const std::vector<int>& keys) {
        if (! chordPanel.isVisible())
            return;
        refreshChordOptions();
        chordReadout.selection (keys, juce::Time::getMillisecondCounter());
        auto text = lynx::utf8text::toJuce (chordReadout.text());
        chordPanel.setText (chordReadout.lastWasNovelty() ? tr (text) : text);
    };

    setControlHints();
    fittedChannelCount = (int) engine.getSong().channels.size();
    hintBar.setHint ({ idleHint(), {}, false, false });
    setWantsKeyboardFocus (true);
    installDialogTextFocus(); // dialogs open with their text field focused (round 165q)
    // issue #218 (round 190ng): the toolbar's drop-downs (Pattern, snap) never keep the PC keyboard; any drop-down or button
    // of this window or a panel window that gets it hands it back (ui/KeyFocus.h)
    // (LYNX_FIX218=0: as before, for the before / after check of --focus218shot190ng)
    if (juce::SystemStats::getEnvironmentVariable ("LYNX_FIX218", "1") != "0")
    {
        for (auto* box : std::initializer_list<juce::Component*> { &patternBox, &gridBox })
        {
            box->setWantsKeyboardFocus (false);
            box->setMouseClickGrabsKeyboardFocus (false);
        }
        ui::keyfocus::install (*this);
    }
    if (startupMark != nullptr) startupMark ("main window: toolbar, menus, controllers");
    juce::Desktop::getInstance().addGlobalMouseListener (&touchWatcher); // (round 190pm, P23: the Touch mode suggestion)
    juce::Desktop::getInstance().addGlobalMouseListener (&workInput); // (issue #498, round 190xm)
    setSize (1180, 642);
    startTimerHz (30);
    uiTraceMonitor.start ([this, last = std::make_shared<RtStats::Snapshot>()] {
        // the audio side of the second (the watchdog thread: atomics only)
        const auto rt = engine.getRtStats().snapshot();
        const auto calls = rt.callbacks - last->callbacks;
        juce::String text;
        text << "audio: callbacks " << juce::String ((juce::int64) calls) << ", over deadline " << juce::String ((juce::int64) (rt.overBudget - last->overBudget))
             << ", late " << juce::String ((juce::int64) (rt.lateCalls - last->lateCalls)) << ", max load since start " << juce::String (rt.maxLoad * 100.0, 0)
             << "%, cpu " << juce::String (engine.getDeviceManager().getCpuUsage() * 100.0, 1) << "%";
        *last = rt;
        return text;
    });
    if (uitrace::enabled()) // (round 190wd: LYNX_TRACE_UI, every native window's frames in ui.log every 5 s)
        ui::windowframes::Registry::get().startTrace();

    // new or updated plugins since the last run: an incremental scan in the background (unchanged files are
    // skipped), a few seconds after start so it doesn't compete with loading; the first run asks in the wizard
    // Issue #433 (round 190vu): none in a safe start (core/StartupGuard.h: the last start did not finish)
    if (autoscan::atStartup (persistent, setupWizardDone(), backgroundScanAtStart()) && startupguard::active())
    {
        if (platform::testMode())
            platform::testModeLog ("background plugin scan at start: skipped (safe start)");
    }
    else if (autoscan::atStartup (persistent, setupWizardDone(), backgroundScanAtStart()) && platform::testMode())
        platform::testModeLog ("background plugin scan at start");
    else if (autoscan::atStartup (persistent, setupWizardDone(), backgroundScanAtStart()))
        juce::Timer::callAfterDelay (4000, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->engine.getPluginHost().startBackgroundScan();
        });

    // round 168t (the YouTube review, 168d #9: "How do we get back to the playlist? Where is the playlist?"): the first
    // three starts name the window buttons and their keys in the hint bar for a while
    if (persistent)
        juce::Timer::callAfterDelay (2500, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->showWindowsTip();
        });

    // Online Sessions P2 (round 169b): live sessions
    live = std::make_unique<LiveSessionManager> (engine);
    liveui::attach (*live);
    liveui::setRemoteSession (live.get(), &engine); // (P5-A1: the shared plugins in the menus, the guest's editor)
    live->onChange = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
        {
            safe->repaint (safe->titleArea);
            safe->menuItemsChanged();
            safe->updateTitle(); // (the session's state is in the window title too: narrow layouts hide the badge)
        }
    };
    live->onJoined = [safe = juce::Component::SafePointer<MainComponent> (this)] (Song song) {
        if (safe == nullptr)
            return;
        const auto* host = song.session.find (session::hostTag);
        const auto hostName = host != nullptr ? lynx::utf8text::toJuce (host->name) : juce::String();
        safe->startNewProject (std::move (song), {});
        safe->projectName = hostName.isNotEmpty() ? tr ("Live session with {0}", { hostName }) : tr ("Live session");
        safe->updateTitle();
    };
    // round 169j: the host's LYNX SHARE restarted during a session: its journal's song becomes the open project again
    live->onResumed = [safe = juce::Component::SafePointer<MainComponent> (this)] (Song song) {
        if (safe == nullptr)
            return;
        const auto journal = LiveSessionManager::readJournal (LiveSessionManager::defaultJournal());
        safe->startNewProject (std::move (song), {});
        if (journal && journal->projectFile.existsAsFile())
        {
            safe->currentFile = journal->projectFile;
            safe->projectName = journal->projectFile.getFileNameWithoutExtension();
        }
        safe->updateTitle();
    };
    // round 190ah: a guest's LYNX SHARE restarted during a session: the project it had is open again
    live->onRejoined = [safe = juce::Component::SafePointer<MainComponent> (this)] (Song song) {
        if (safe == nullptr)
            return;
        const auto* host = song.session.find (session::hostTag);
        const auto hostName = host != nullptr ? lynx::utf8text::toJuce (host->name) : juce::String();
        safe->startNewProject (std::move (song), {});
        safe->projectName = hostName.isNotEmpty() ? tr ("Live session with {0}", { hostName }) : tr ("Live session");
        safe->updateTitle();
    };
    engine.onSessionUndoSkipped = [] (const juce::StringArray& skipped) {
        ui::postHint ({ tr ("Undo left alone what someone else changed since: {0}", { skipped.joinIntoString (", ") }), {} }, 4000);
    };
    // round 190yd (ledger B12): an ARA plugin analysing audio (Melodyne's blobs) says how far it is in the hint bar
    engine.onAraProgress = [] (const std::vector<AraHost::Progress>& progress) {
        if (const auto text = aramenu::progressText (progress); text.isNotEmpty())
            ui::postHint ({ text, {} }, 700);
    };
    // round 190gh (B8): a MIDI device plugged in or out while LYNX SHARE runs (FL: "New MIDI device detected")
    engine.onMidiDevicesChanged = [] (const juce::StringArray& added, const juce::StringArray& removed) {
        juce::StringArray lines;
        if (! added.isEmpty())
            lines.add (tr ("MIDI device connected: {0}", { added.joinIntoString (", ") }));
        if (! removed.isEmpty())
            lines.add (tr ("MIDI device disconnected: {0}", { removed.joinIntoString (", ") }));
        ui::postNotice ({ lines.joinIntoString ("  ·  "), {} }, 5000);
    };
    // round 190rp (0.1.32 Q4, decision O-4 (a)): the audio device in use went away / came back (AudioEngine::watchAudioDevice).
    // FL shows nothing; LYNX says so, as a notice that stays (a recording that stopped must not go unnoticed)
    engine.onAudioDeviceLost = [] (const juce::String& device, bool recordingStopped) {
        platform::testModeLog ("audio device lost: " + device + (recordingStopped ? " (recording stopped)" : ""));
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = "audio.deviceLost";
        n.text = tr ("The audio device {0} stopped", { device });
        n.detail = recordingStopped ? tr ("Recording stopped and the take is kept. LYNX SHARE opens {0} again when it is back.", { device })
                                    : tr ("LYNX SHARE opens {0} again when it is back.", { device });
        n.holdMs = recordingStopped ? 10 * 60 * 1000 : 0;
        ui::notify (std::move (n));
    };
    // round 190xr (audit F-pipewire, row 633): PipeWire opened the device but never asked for audio (no session manager)
    engine.onAudioDeviceNoCallbacks = [] (const juce::String& device) {
        platform::testModeLog ("audio device silent: " + device);
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = "audio.noCallbacks";
        n.text = tr ("PipeWire did not connect LYNX SHARE to {0}", { device });
        n.detail = tr ("Nothing plays or records. Is the session manager (WirePlumber) running? Start it, or choose ALSA in Settings › Audio.");
        n.holdMs = 60 * 1000;
        ui::notify (std::move (n));
    };
    // round 190rp (crash group G1, engine/DeviceGuard.h): the saved device's driver did not answer within the time limit
    engine.onAudioDeviceHung = [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String& hung) {
        if (safe == nullptr)
            return;
        platform::testModeLog ("audio device hung: " + hung);
        auto& self = *safe;
        auto* now = self.engine.getDeviceManager().getCurrentAudioDevice();
        const auto device = hung.fromFirstOccurrenceOf (": ", false, false);
        const auto instead = now != nullptr ? now->getName() : tr ("no audio device");
        auto* w = new juce::AlertWindow (tr ("The audio driver did not answer"),
                                         tr ("LYNX SHARE waited {0} s for {1} to open and uses {2} for now. The driver may be busy in another "
                                             "program or need a restart.",
                                             { juce::String (deviceguard::timeoutMs() / 1000), device, instead }),
                                         juce::MessageBoxIconType::WarningIcon);
        w->addButton (tr ("Try again"), 1);
        w->addButton (tr ("Choose another..."), 2);
        w->addButton (tr ("OK"), 0, juce::KeyPress (juce::KeyPress::returnKey), juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, device] (int result) {
                                if (safe == nullptr)
                                    return;
                                if (result == 2)
                                    safe->showAudioSettings();
                                if (result != 1)
                                    return;
                                if (const auto error = safe->engine.retryHungAudioDevice(); error.isNotEmpty())
                                {
                                    auto* d = safe->engine.getDeviceManager().getCurrentAudioDevice();
                                    platform::testModeLog ("audio device still hung: " + error);
                                    ui::Notice n;
                                    n.kind = ui::Notice::Kind::problem;
                                    n.id = "audio.deviceHung";
                                    n.text = tr ("{0} still did not answer. LYNX SHARE uses {1} for now.", { device, d != nullptr ? d->getName() : tr ("no audio device") });
                                    ui::notify (std::move (n));
                                }
                                else
                                    platform::testModeLog ("audio device opened on the second try: " + device);
                            }),
                            true);
    };
    engine.onAudioDeviceBack = [] (const juce::String& device) {
        platform::testModeLog ("audio device back: " + device);
        ui::Notice n;
        n.kind = ui::Notice::Kind::done;
        n.id = "audio.deviceLost"; // (replaces the notice of its loss)
        n.text = tr ("{0} is back: LYNX SHARE uses it again", { device });
        ui::notify (std::move (n));
    };
    if (startStyle.style != layoutstyle::Style::pattern)
        setLayoutStyle (startStyle.style, false); // (the saved workspace layout is already this style's)
    updateGamepad(); // (round 184a, S16: only when the option is on)
    juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->startLiveFromCommandLine();
    });

    // the keys a secondary window (tool, plugin, channel window) leaves unused run the global shortcuts, as in FL
    // FL's Auto select linked modules [DECOMP FUN_00f5c340] (round 187a): a focused channel / plugin window selects its
    // channel and that channel's mixer track; a mixer effect's window selects its track
    setLinkedWindowFocusHandler ([safe = juce::Component::SafePointer<MainComponent> (this)] (int channel, int insert) {
        if (safe == nullptr || ! ChannelRackComponent::autoSelectLinked)
            return;
        platform::testModeLog ("linked window focus: channel " + juce::String (channel) + ", insert " + juce::String (insert)); // (batch 5: who moves the mixer selection)
        const auto& song = safe->engine.getSong();
        if (channel >= 0 && channel < (int) song.channels.size())
        {
            if (safe->engine.getSelectedChannel() != channel || safe->engine.getSelectedChannels().size() != 1)
                safe->engine.setSelectedChannel (channel);
            insert = song.channels[(std::size_t) channel].mixerTrack;
        }
        if (insert >= 0 && insert < (int) song.mixer.size())
            safe->mixer.selectTrack (insert);
    });
    simpleClickKeys.up = [this] (juce::Component* clicked) { simpleClickEnded (clicked); };
    TrackerComponent::onSettingsChanged = [safe = juce::Component::SafePointer<MainComponent> (this)] { // (round 190nw)
        if (safe != nullptr)
            safe->saveUiSettings();
    };
    setSecondaryWindowKeyHandler ([safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::KeyPress& key) {
        return safe != nullptr && safe->keyFromSecondaryWindow (key);
    });
    // keys over a focused plugin (rounds 181c/187a, issue #96): what it passes back plays, and with its "Typing keyboard priority" off LYNX goes first
    setPluginViewPlainKeyHandler ([] (juce::Component& window) { return PluginWindows::letsHostProcessKeys (window); },
                                  [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::KeyPress& key) {
                                      return safe != nullptr && safe->keyFromPluginView (key, true);
                                  },
                                  [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::KeyPress& key) {
                                      return safe != nullptr && safe->keyFromPluginView (key, false);
                                  });
    if (startupMark != nullptr) startupMark ("main window: live sessions, the rest of the constructor");
    // issue #322 (round 190sw): the window is built, its menus may go to macOS's menu bar (after the window shows)
    menusReady = true;
    // issue #433 (round 190vu): the pinned actions' states, now that every menu can be built (refreshPinStates)
    refreshPinStates();
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->applyMacMenu();
    });
    // round 190zn (issue #517): a backup copy as an export starts (core/ExportDone.h)
    exportdone::beforeExport = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->backupBeforeExport();
    };
    // round 191s: "Choose another folder" after an export the system refused opens the Export window again
    writeblocked::openExportWindow = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->exportAudio();
    };
}

MainComponent::~MainComponent()
{
    templatesListener.reset();
    // round 190zu-C: the recent list's write in flight reaches the disk before the window goes
    if (const std::lock_guard<std::mutex> lock (recentWriter->mutex); recentWriter->running)
        recentWriter->idle.reset();
    else
        recentWriter->idle.signal();
    recentWriter->idle.wait (5000);
    if (persistent) // (round 190zc: the open project keeps its view for the next start)
    {
        rememberProjectView();
        projectviews::save();
    }
    EventEditorHooks::onOptionsChanged = nullptr;
    menuShortcutOwners.erase (std::remove (menuShortcutOwners.begin(), menuShortcutOwners.end(), this), menuShortcutOwners.end()); // (issue #533)
    if (menuShortcutOwners.empty())
        juce::lynxMenuShortcutHook = nullptr;
    PluginMonitorHooks::openChannel = nullptr;
    PluginMonitorHooks::openEffect = nullptr;
    PluginMonitorHooks::showInMixer = nullptr; // (round 190zc-W: the hook saves this window's settings)
   #if LYNX_DOWNLOADER
    downloader::stopAutomaticUpdate(); // round 190xa (its thread reads this window's engine)
   #endif
    if (const auto job = pendingSave) // (round 190sp: the project being written reaches the disk before the window goes)
        job->written.wait (-1);
    if (ui::keytext::liveMap() == &keyMap)
        ui::keytext::setKeyMap (nullptr);
    flStudioChanged = nullptr;
    NotesPanel::openFor = nullptr; // (round 190tj)
    setPluginCreationWatch (nullptr); // (round 190zo)
    ui::removeNoticeHost (this); // (round 190qx)
    howto::onWindowShown = nullptr;
    juce::Desktop::getInstance().removeGlobalMouseListener (&touchWatcher); // (round 190pm)
    juce::Desktop::getInstance().removeGlobalMouseListener (&workInput); // (issue #498)
    windows::stop(); // (issue #232: "bye" to the other windows)
    windowAudio.reset();
    ui::keyfocus::uninstall (*this); // (round 190ng)
    EffectsPanel::onHotSwapSlot = nullptr; // (round 190ce: it calls this window)
    if (persistent) // (round 192b: a folder or a name changed a moment ago reaches the disk)
    {
        engine.getPluginHost().onDatabaseRead = nullptr;
        quickpick::finishPluginDatabase();
    }
    if (pluginDatabaseWatcher != nullptr) // (round 190mf: nobody watches the folder any more)
        quickpick::setPluginDatabaseWatched (false);
    workflowextras::bind (nullptr); // (round 190iu)
    workflowextras::onChanged = nullptr;
    workflowextras::tempTools().toolKey (temptool::Editor::none, 0, EditTool::pencil, EditTool::pencil, nullptr, nullptr);
    engine.setControllerSurface (nullptr); // (the controllers get their closing messages)
    engine.selectedMixerTrackForLinks = nullptr;
    engine.onRemoteFire = nullptr;
    engine.onBeforeRiskyEdit = nullptr; // (round 190yw)
    engine.setMapMode (remotemap::Mode::off);
    closeRemoteControlSettings();
    adrwindow::close(); // (integration 190yx: before the engine goes, not at exit)
    gamepadInput.reset();
    if (detailView != nullptr) // (round 183a: a docked Piano roll goes home while the workspace still exists)
        detailView->releaseEditor();
    if (simpleWorkflow != nullptr) // (round 190ds: the same for the Simple dock's Editor tab)
        simpleWorkflow->releaseEditor();
    setKeyboardSettingsListener (nullptr);
    setToolWindowReopener (nullptr);
    setTypingKeyLetters (nullptr);
    juce::Desktop::getInstance().removeGlobalMouseListener (&dockClickWatcher);
    juce::Desktop::getInstance().removeGlobalMouseListener (&simpleClickKeys);
    workspace.onWillShow = nullptr;
    engine.onSessionUndoSkipped = nullptr;
    engine.onAraProgress = nullptr; // (round 190yd)
    engine.onMidiDevicesChanged = nullptr;
    engine.onAudioDeviceLost = nullptr;
    engine.onAudioDeviceNoCallbacks = nullptr;
    engine.onAudioDeviceBack = nullptr;
    engine.onAudioDeviceHung = nullptr;
    PianoRollComponent::onSelectedKeys = nullptr;
    liveui::closeChat();
    liveui::setRemoteSession (nullptr, nullptr);
    live.reset(); // (a session still on ends: the others are told)
    setPluginViewPlainKeyHandler (nullptr, nullptr, nullptr);
    setSecondaryWindowKeyHandler (nullptr);
    setLinkedWindowFocusHandler (nullptr);
    cancelProjectLoad(); // an open in progress uses the engine from its thread
    if (sessionMarker != juce::File()) // a clean exit: no "LYNX did not close properly" next time
    {
        safewrite::flushPendingWrites(); // (round 190wv: the marker is written off the message thread; it lands before it goes)
        sessionMarker.deleteFile();
    }
    mixerinput::openAudioSettings = nullptr;
    openMixerInsertHandler() = nullptr;
    channelWrapperItemsHandler() = nullptr;
    locateInBrowserHandler() = nullptr;
    openInNewChannelHandler() = nullptr;
    PatcherWindows::onBrowsePluginDatabase = nullptr;
    EditorGlobals::get().onOptionsChanged = nullptr;
    PianoRollComponent::shortcutText = nullptr;
    PlaylistComponent::shortcutText = nullptr;
    ChannelRackComponent::shortcutText = nullptr;
    MixerStrips::keysHere = nullptr; // (round 190zg-b)
    SimpleDock::shortcutText = nullptr; // (round 190yv)
    starterKitTemplates = nullptr; // (round 190zp-B)
    ui::onValueMenuEditMap = nullptr;
    mapmode::onEditMap = nullptr; // (round 190yz)
    saveUiSettings();
    workspace.saveState (true); // (round 191a: also lands saveUiSettings' write, safewrite::flushPendingWrites)
    // Round 190fc (0.1.27 RC blocker B1): the Simple workflow goes while everything its Host reaches still exists. As a
    // member it was destroyed after `workspace` (declared later, destroyed first), and its destructor leaves the style
    // (SimpleWorkflow::left): Host::setTitleAccessory then reached the destroyed Workspace's panel frames — an access
    // violation in PanelFrame::setAccessory on every close (and the setup wizard's "Restart now") in the Simple layout.
    playlist.onArrangementTrackChosen = nullptr; // (hotfix 0.1.31.1: it reaches the clip grid)
    if (simpleWorkflow != nullptr)
    {
        playlist.onTrackEffects = nullptr;
        playlist.onSimpleTrackSelected = nullptr;
        playlist.onToggleChannelWindow = nullptr;
        playlist.onSimpleFilesDropped = nullptr;
        playlist.onSimpleAddTrack = nullptr;
        playlist.onExportTrack = nullptr;
        simpleWorkflow.reset();
    }
    simpleWorkflowAliveAfterTeardown = SimpleWorkflow::alive.load();
    ui::uninstallSliderContract();
    ui::onTweak = nullptr;
    ui::onWheelStep = nullptr;
    themeui::previewStartupSound = nullptr;
    onEditEventsInPianoRoll = nullptr;
    PluginWindows::onGesture = nullptr;
    PluginWindows::onEditorEdit = nullptr;
    modring::setArmed (-1);
    modring::setEngine (nullptr);
   #if JUCE_PLUGINHOST_VST3
    juce::lynxVst3ParamMenuHook = nullptr;
    vst3MenuEngine() = nullptr;
   #endif
    removeDialogTextFocus();
    engine.nameAutomation = nullptr;
    PluginWindows::closeAll(); // plugin UIs before the engine
    PluginWindows::setDockWorkspace (nullptr); // (issue #116: the docked ones were in the workspace)
    wrappermenu::keyCaptionLookup() = nullptr; // (round 190xt)
    setEditorDock (nullptr);
    ParametricEqWindows::closeAll();
    closeAutomationEditors();
    closeChannelSettings();
    closeAllToolWindows(); // note tools, history, quick-add (they edit the song)
    ui::closeRegisteredWindows(); // (round 193d: videos, the mapping curve, missing and project files)
    engine.removeChangeListener (this);
    stopTimer();
}

void MainComponent::paint (juce::Graphics& g)
{
    const uitrace::Scope trace ("MainComponent paint", true, g.getClipBounds());
    if (! IconButton::paintingTileAtlas() && ! paintingBackdrop) // (round 190mh: the FL tiles' atlas paints its backdrop with this clip edge)
        lastPaintClip = g.getClipBounds();
    if (! paintingBackdrop)
        refreshButtonBackdrops();
    using namespace theme;
    g.fillAll (colour::bg1);
    if (toolbarLook != toolbarlayout::Look::fl) // round 190iv: the Simple and Clip-launch toolbars
    {
        paintLookToolbar (g);
        return;
    }

    // the toolbar: one band, its panels separated by hairlines
    const auto bar = juce::Rectangle<int> (0, 0, getWidth(), toolbarHeight);
    colour::areas::fillToolbarBand (g, bar); // issue #422 (round 190xm): the top bar's baked-in band
    g.setColour (colour::border);
    g.fillRect (bar.withHeight (1).withY (bar.getBottom() - 1));

    // round 170e3: each panel sits in its own quiet well (transport, master, recording, snap and pattern, windows,
    // file, meters), so the groups read at a glance; with "Separators" off, only hairlines between them
    if (toolbarLayout.grouped) // round 190qg: the Grouped look, each panel in a raised frame (LYNX's own)
    {
        for (const auto& r : panelBounds)
            if (! r.isEmpty())
            {
                // raised (the default's wells are sunk): a lighter face, a control outline and a faint top light
                const auto frame = r.toFloat().reduced (1.0f, 3.0f);
                g.setColour (colour::bg4.withAlpha (0.45f));
                ui::paths::fillRoundedRectangle (g, frame, radius::lg);
                g.setColour (colour::borderStrong);
                ui::paths::drawRoundedRectangle (g, frame.reduced (0.5f), radius::lg, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRect (frame.reduced (radius::lg, 0.0f).withHeight (1.0f).translated (0.0f, 1.0f));
            }
    }
    else if (toolbarLayout.separators) // (the toolbar menu's "Separators")
    {
        for (const auto& r : panelBounds)
            if (! r.isEmpty())
            {
                const auto well = r.toFloat().reduced (1.0f, 2.0f);
                g.setColour (colour::bg1.withAlpha (0.55f));
                ui::paths::fillRoundedRectangle (g, well, radius::lg);
                g.setColour (colour::border);
                ui::paths::drawRoundedRectangle (g, well.reduced (0.5f), radius::lg, 1.0f);
            }
    }
    else
    {
        g.setColour (colour::border.brighter (0.08f));
        for (auto x : dividers)
            g.fillRect (x, bar.getY() + 12, 1, bar.getHeight() - pinRowHeight - 24);
    }
    if (pinRowHeight > 0) // round 190ss (#352): a hairline over the pinned actions' row
    {
        g.setColour (colour::border);
        g.fillRect (8, bar.getBottom() - pinRowHeight - 1, getWidth() - 16, 1);
    }

    // Pattern / Song: one switch of two halves (round 170e3), the playing mode lit
    if (! modeArea.isEmpty())
    {
        g.setColour (colour::bg2);
        ui::paths::fillRoundedRectangle (g, modeArea.toFloat(), radius::lg);
        g.setColour (colour::borderStrong);
        ui::paths::drawRoundedRectangle (g, modeArea.toFloat().reduced (0.5f), radius::lg, 1.0f);
    }

    // play, stop and record share one quiet well
    if (! transportArea.isEmpty())
    {
        g.setColour (colour::bg2);
        ui::paths::fillRoundedRectangle (g, transportArea.toFloat(), radius::lg);
        g.setColour (colour::border);
        ui::paths::drawRoundedRectangle (g, transportArea.toFloat().reduced (0.5f), radius::lg, 1.0f);
    }

    // the hint bar sits in an inset well under the menu
    if (! hintBar.getBounds().isEmpty())
    {
        g.setColour (colour::bg1);
        ui::paths::fillRoundedRectangle (g, hintBar.getBounds().toFloat(), radius::md);
    }

    // the project name, beside the menus (FL's title/hint panel: the title above the hint bar)
    if (! titleArea.isEmpty())
    {
        // the people of a live session first (round 169b), the project's name after them
        const auto people = live != nullptr ? liveui::paintPresence (g, titleArea, *live) : 0;
        const auto name = projectName.isNotEmpty() ? projectName : tr ("Untitled");
        g.setFont (font (type::small, true));
        g.setColour (colour::textSecondary);
        if (const auto rest = titleArea.withTrimmedLeft (people > 0 ? people + 10 : 0); rest.getWidth() >= 50)
            g.drawFittedText ((engine.isModified() ? juce::String ("* ") : juce::String()) + name
                                  + (engine.pluginsOff() ? " " + tr ("(third-party plugins off)") : juce::String()), // round 190ap
                              rest, juce::Justification::centredRight, 1, 1.0f);
    }

    // captions that name the snap and pattern selectors, after their icons (the magnet is a button)
    g.setFont (font (type::caption - 1.0f, true));
    g.setColour (colour::textSecondary); // (round 190oj: textDisabled was 3.98:1 on the toolbar)
    if (! snapLabelArea.isEmpty())
        if (snapLabelArea.getWidth() > rowHeight + 20) // (the narrowest toolbar keeps only the magnet)
            g.drawText (tr ("SNAP"), snapLabelArea.withTrimmedLeft (rowHeight + 4), juce::Justification::centredLeft, true); // (+3: it touched the magnet)
    if (! patternLabelArea.isEmpty())
    {
        const auto iconBox = patternLabelArea.withWidth (rowHeight).toFloat();
        icons::draw (g, Icon::pattern, iconBox.withSizeKeepingCentre (14.0f, 14.0f), colour::textDisabled);
        g.setColour (colour::textSecondary);
        if (patternLabelArea.getWidth() > rowHeight + 20)
            g.drawText (tr ("PATTERN"), patternLabelArea.withTrimmedLeft (rowHeight + 1), juce::Justification::centredLeft, true);
    }
}

void MainComponent::resized()
{
    // issue #322 (round 190sw): with the menus in macOS's menu bar, every layout below leaves the window's row out
    const juce::ScopeGuard hideMenuRow { [this] { if (menuRowHidden) menuBar.setVisible (false); } };
    placeTouchSuggestion(); // (round 190pm)
    placeLatencyCard();     // (round 190xd)
    using toolbarlayout::Group;
    if (const auto size = toolbarlayout::effectiveIconSize (toolbarLayout.iconSize, getWidth()); size != appliedIconSize)
        applyIconSizing (size);
    dividers.clear();
    const auto bar = juce::Rectangle<int> (0, 0, getWidth(), toolbarHeight - pinRowHeight); // (round 190ss: the pinned row under it)
    auto toolbar = bar.reduced (8, toolbarLayout.visible ? 5 : 3);
    const auto row1 = toolbar.getY(), row2 = toolbar.getY() + rowHeight + 2, h = rowHeight;
    auto big = h + 14;                                        // transport buttons: big, centred on both rows (round 170e3)
    auto bigWidth = h + 14;
    int gap = 17;                                             // a divider and the space around it (13 when compact)
    const auto grow = h - toolbarlayout::rowHeight (toolbarlayout::IconSize::medium); // wider panels for bigger rows

    // panel widths
    auto& lf = getLookAndFeel();
    auto measureMenu = [&] {
        if (menuRowHidden) // issue #322 (round 190sw): the menus are in macOS's menu bar; the row's room goes to the toolbar
            return -8;
        int w = 0;
        for (const auto& name : getMenuBarNames())
            w += lf.getMenuBarItemWidth (menuBar, 0, name);
        return w;
    };
    menuBar.getProperties().set ("lynxTightMenuBar", false);
    menuBar.getProperties().set ("lynxCondensedMenuBar", false); // (round 190oo WG-11: set again below when needed)
    menuBar.getProperties().set ("lynxMenuBarScale", 1.0);
    int menuWidth = measureMenu();
    if (menuWidth > 390) // translated menu titles (German, Russian...): English stays as it was
    {
        menuBar.getProperties().set ("lynxTightMenuBar", true);
        menuWidth = measureMenu();
    }

    // round 190iv: the Simple and Clip-launch layouts lay their own toolbar out (core/ToolbarLayout.h Look); FL's below
    if (toolbarLook != toolbarlayout::Look::fl)
    {
        if (toolbarLook == toolbarlayout::Look::simple)
            layoutSimpleToolbar (bar, menuWidth);
        else
            layoutLiveControlBar (bar, menuWidth);
        layoutUnderToolbar();
        return;
    }
    secondaryTime.setVisible (false); // (round 190so: only the Pattern toolbar's two-row layout below places it, while its extra is on)
    secondaryInOverflow = false;
    // round 190qg: FL's "Single line" toolbar (core/ToolbarLayout.h Layout::oneRow; ui/ToolbarOverflow.inc)
    if (toolbarLayout.oneRow && toolbarLayout.visible)
    {
        layoutOneRowToolbar (bar, menuWidth);
        layoutUnderToolbar();
        placeExtendedHint();
        return;
    }

    const auto modeWidth = juce::jmax (patternModeButton.getIdealWidth (h - 2), songModeButton.getIdealWidth (h - 2));
    int tempoWidth = 96 + grow, timeWidth = 140 + grow;
    const int gridWidth = 148;
    // the snap and pattern captions: an icon (the magnet button / the pattern icon) and the longer of the two names
    const juce::Font captionFont (theme::font (theme::type::caption - 1.0f, true));
    int captionWidth = h + 3 + juce::jlimit (30, 80, juce::roundToInt (juce::jmax (juce::GlyphArrangement::getStringWidth (captionFont, tr ("SNAP")),
                                                                                           juce::GlyphArrangement::getStringWidth (captionFont, tr ("PATTERN"))))) + 6;

    std::array<int, toolbarlayout::groupCount> widths {};
    const int tapWidth = juce::roundToInt (h * 0.8f); // the tempo tapper, right of the tempo (round 170e3)
    widths[(std::size_t) Group::transport] = modeWidth + 8 + 3 * (bigWidth + 4) + 4 + tempoWidth + 2 + tapWidth + 4 + timeWidth;
    // round 190so (#343, LYNX extra): the second time readout right of the time display, given only from the spare room once
    // every panel has its place (below), so it never sends a panel to the overflow
    const auto secondaryWanted = toolbarextras::secondaryTime && layoutStyle == layoutstyle::Style::pattern ? 86 + grow / 2 : 0;
    int secondaryWidth = 0;
    widths[(std::size_t) Group::master] = 2 * (h + 26) + 4; // two big knobs side by side (round 170e3)
    widths[(std::size_t) Group::record] = 5 * h + 8; // five per row (round 170e3)
    widths[(std::size_t) Group::snap] = captionWidth + gridWidth;
    widths[(std::size_t) Group::windows] = 3 * h + 4;
    widths[(std::size_t) Group::file] = 4 * h + 6; // (round 190mv: + FL's audio editor button)
    widths[(std::size_t) Group::meters] = 118;
    widths[(std::size_t) Group::output] = 116 + grow * 2;
    widths[(std::size_t) Group::chord] = 96; // (FL's panel: 96 px)
    widths[(std::size_t) Group::multilink] = h; // one button (FL's MultiLinkBtn)
    widths[(std::size_t) Group::key] = 112; // "Key" over "C# harmonic minor" (round 184a S11; the name shrinks to fit)
    widths[(std::size_t) Group::link] = toolbar::LinkToggle::idealWidth (h); // "Link" / "2 Links" and its arrow (round 190gl)
    // round 190ss: the Pinned actions panel (its chips on two rows) and the Working time panel
    pinnedBar.caption = true;
    pinnedBar.setRows (2);
    // (a compact width to fit; it grows towards its chips' width from the room left, below; the rest: its » chip)
    const auto pinnedIdeal = juce::jlimit (90, 420, pinnedBar.idealWidth (h));
    widths[(std::size_t) Group::pinned] = juce::jmin (pinnedIdeal, 140);
    widths[(std::size_t) Group::worktime] = 100 + grow;

    const auto room = toolbar.getWidth();
    // room for most hints on two lines; on a very wide window the hint bar takes more (round 170e3)
    auto minHint = juce::jmax (menuWidth + 8, 320);
    const auto maxHint = room >= 3000 ? 1000 : 620;
    // round 190ss (nynsai): the widths set by hand in the edit mode. A panel made narrower gives its room back before the
    // toolbar is fitted; one made wider takes only the room left over once every panel and the hint column have their
    // places (below, after `spare`), in toolbar order, so a width set by hand never sends another panel to the overflow (at a
    // narrower window it shrinks back towards its own width). The hint column takes its width set by hand first.
    auto handHint = toolbarLayout.hintWidth > 0;
    bool handOn = false;
    for (const auto& e : toolbarLayout.entries)
        if (const auto g = e.group; toolbarLayout.widthOf (g) > 0 && g != Group::transport) // (the transport: only wider)
        {
            auto& w = widths[(std::size_t) g];
            const auto narrower = juce::jmax (g == Group::snap ? captionWidth + 90 : 60, toolbarLayout.widthOf (g));
            if (narrower < w)
                w = narrower;
            handOn = true;
        }
    if (toolbarLayout.widthOf (Group::transport) > 0)
        handOn = true;
    const auto handSet = [&] (Group g) { return handOn && toolbarLayout.widthOf (g) > 0; };
    auto visible = toolbarlayout::fit (toolbarLayout, widths, gap, room, minHint);
    // round 190nk (0.1.30 release QA): the 0.1.30 toolbar grew (FL's hint and Last tweaked column, bigger transport
    // tiles, round 190mv's audio-editor button as a fourth File column), so at 1920 px the default toolbar dropped the
    // output scope and the Chord panel that 0.1.29 and FL show there (on Windows the meters were clipped too). Before
    // a whole panel goes, the audio-editor column goes (an audio editor still opens from the Master's effect slots), then
    // round 181b's tighter displays and gaps are used; whichever keeps the most panels wins, the wider form on a tie.
    fileWide = true;
    const auto shownCount = [] (const std::array<bool, toolbarlayout::groupCount>& v) { return (int) std::count (v.begin(), v.end(), true); };
    {
        auto narrowFile = widths;
        narrowFile[(std::size_t) Group::file] = 3 * h + 4;
        const auto threeColumns = toolbarlayout::fit (toolbarLayout, narrowFile, gap, room, minHint);
        if (shownCount (threeColumns) > shownCount (visible))
        {
            widths = narrowFile;
            visible = threeColumns;
            fileWide = false;
        }
    }
    // round 181b: the Chord detection panel is on the default toolbar, as in FL. At 1920 px it misses by about 90 px:
    // tighter displays and gaps make the room (they get wider again when there is more); all the panels stay.
    // (Round 190nk: also for the output scope and the meters, and with a three-column File panel if that keeps more.)
    // Round 190nr: 0.1.30's FL-look menu text and captions are wider than 0.1.29's (measured at 1920 px against 0.1.29:
    // the menu bar +33 px on Linux, the Pattern / Song switch and the snap captions +6 px each, the File panel's fourth
    // column +33 px), so even the tight form dropped the Chord panel that 0.1.29 and FL show at 1920 px. Two more forms
    // are tried, each only when it keeps more panels: gaps 1 px tighter and the output scope 12 px narrower (it gets the
    // spare room back first), then, where the menu bar sets the hint column's width (above the 320 px floor), the menu's
    // tight item padding (round 165o's, as for long translated menus). The hint column never gets narrower than that floor.
    const auto dropped = [&] (Group g) { return toolbarLayout.isShown (g) && ! visible[(std::size_t) g]; };
    if (toolbarLayout.visible && visible[(std::size_t) Group::record]
        && (dropped (Group::chord) || dropped (Group::output) || dropped (Group::meters)))
    {
        struct Form
        {
            std::array<int, toolbarlayout::groupCount> widths;
            int gap, minHint;
            bool fileWide, tightMenu;
            std::array<bool, toolbarlayout::groupCount> fits;
            bool condensedMenu = false; // (round 190oo WG-11)
            double menuScale = 1.0;
        };
        auto tighter = widths;
        tighter[(std::size_t) Group::transport] -= 12 + 36; // the tempo and the song position, as narrow as the compact ones
        tighter[(std::size_t) Group::snap] -= 16;
        tighter[(std::size_t) Group::chord] = 88;
        const auto tightMenuWidth = [&] {
            menuBar.getProperties().set ("lynxTightMenuBar", true);
            const auto w = measureMenu();
            menuBar.getProperties().set ("lynxTightMenuBar", false);
            return w;
        };
        const auto alreadyTight = (bool) menuBar.getProperties().getWithDefault ("lynxTightMenuBar", false);
        // Round 190oo (design review 2, WG-11): in German and Russian (and French, Portuguese, Turkish, Dutch... by
        // measure) the translated menu titles set the hint column's width: at 1920 px the panels need ~1550 px, which
        // leaves ~350 px for the menu, and de's eight titles take ~395-440 px even with the tight padding, so the Chord
        // panel and the output scope dropped while English keeps them. Before a panel goes, the menu gives up width:
        // level 3 draws the titles in the condensed face (Open Sans Condensed, ~78 % as wide, the face of Settings >
        // "Condensed labels"), level 4 also sets them smaller, by just enough and never below 0.9 (issue #379, round 190ul:
        // a smaller size of the condensed face, no longer squeezed horizontally). Translated
        // menus only: English (and an English menu at any width) keeps its layout to the pixel.
        const auto mayCondense = i18n::current() != "en";
        const auto condensedMenuWidth = [&] (double scale) {
            menuBar.getProperties().set ("lynxTightMenuBar", true);
            menuBar.getProperties().set ("lynxCondensedMenuBar", true);
            menuBar.getProperties().set ("lynxMenuBarScale", scale);
            const auto w = measureMenu();
            menuBar.getProperties().set ("lynxTightMenuBar", alreadyTight);
            menuBar.getProperties().set ("lynxCondensedMenuBar", false);
            menuBar.getProperties().set ("lynxMenuBarScale", 1.0);
            return w;
        };
        const auto menuItems = getMenuBarNames().size();
        std::vector<Form> forms;
        for (int level = 0; level < 5; ++level)
        {
            if (level == 2 && (alreadyTight || menuWidth + 8 <= 320))
                continue; // (the menu doesn't set the hint column's width: its padding gives nothing)
            if (level >= 3 && (! mayCondense || menuWidth + 8 <= 320))
                break;
            auto base = tighter;
            auto formGap = 13, formHint = minHint;
            if (level >= 1)
            {
                formGap = 12;
                base[(std::size_t) Group::output] -= 12;
            }
            if (level == 2)
                formHint = juce::jmax (tightMenuWidth() + 8, 320);
            if (level == 3)
                formHint = juce::jmax (condensedMenuWidth (1.0) + 8, 320);
            for (const auto wideFile : { fileWide, false })
            {
                auto w = base;
                if (! wideFile)
                    w[(std::size_t) Group::file] = 3 * h + 4;
                auto scale = 1.0;
                if (level == 4)
                {
                    // the room the shown panels leave for the hint column, and the squeeze that fits the menu into it
                    int panels = 0;
                    for (const auto& e : toolbarLayout.entries)
                        if (e.shown)
                            panels += w[(std::size_t) e.group] + formGap;
                    const auto full = condensedMenuWidth (1.0), padding = 8 * menuItems;
                    scale = textfit::menuSqueeze (room, panels, full - padding, padding, menuItems);
                    formHint = juce::jmax (condensedMenuWidth (scale) + 8, 320);
                }
                Form form { w, formGap, formHint, wideFile, level >= 2, toolbarlayout::fit (toolbarLayout, w, formGap, room, formHint) };
                form.condensedMenu = level >= 3;
                form.menuScale = scale;
                forms.push_back (form);
                if (! fileWide)
                    break;
            }
        }
        const Form* best = nullptr;
        for (const auto& f : forms)
            if (shownCount (f.fits) > (best != nullptr ? shownCount (best->fits) : shownCount (visible)))
                best = &f;
        if (best != nullptr)
        {
            widths = best->widths;
            tempoWidth -= 12;
            timeWidth -= 36;
            gap = best->gap;
            visible = best->fits;
            fileWide = best->fileWide;
            minHint = best->minHint;
            if (best->tightMenu)
            {
                menuBar.getProperties().set ("lynxTightMenuBar", true);
                menuBar.getProperties().set ("lynxCondensedMenuBar", best->condensedMenu); // (round 190oo WG-11)
                menuBar.getProperties().set ("lynxMenuBarScale", best->menuScale);
                menuWidth = measureMenu();
            }
        }
    }
    // round 170e3: rather than dropping the recording switches on a narrow window (1280-1440 px), the panels get
    // tighter: four switches per row (the typing piano and the MIDI light go; Ctrl+T and the View menu keep the piano),
    // a narrower snap box and displays
    compactRecord = false;
    narrowSnap = false;
    if (toolbarLayout.visible && toolbarLayout.isShown (Group::record) && ! visible[(std::size_t) Group::record])
    {
        compactRecord = true;
        const auto before = 3 * (bigWidth + 4) + tempoWidth + timeWidth;
        big = h + 6;
        bigWidth = h + 4;
        tempoWidth = 84 + grow;
        timeWidth = 104 + grow;
        widths[(std::size_t) Group::transport] -= before - (3 * (bigWidth + 4) + tempoWidth + timeWidth);
        widths[(std::size_t) Group::master] = 92; // the knobs over each other, as before
        widths[(std::size_t) Group::record] = 4 * h + 6;
        widths[(std::size_t) Group::snap] -= 16;
        gap = 13;
        visible = toolbarlayout::fit (toolbarLayout, widths, gap, room, minHint);
        // round 170e5: still too narrow (1280 px): the snap and pattern captions keep only their icons, the hint
        // column only the menu's width, tighter displays and gaps; the recording switches stay
        if (! visible[(std::size_t) Group::record])
        {
            const auto icons = h + 4;
            widths[(std::size_t) Group::snap] -= captionWidth - icons;
            captionWidth = icons;
            tempoWidth -= 6;
            timeWidth -= 8;
            widths[(std::size_t) Group::transport] -= 14;
            minHint = menuWidth + 8;
            gap = 11;
            visible = toolbarlayout::fit (toolbarLayout, widths, gap, room, minHint);
        }
        // and still (1280 px, measured: the switches missed it by a few px): a narrower snap box, tight gaps; then
        // the window buttons go before the recording switches (F5-F9 and the View menu open the same windows)
        if (! visible[(std::size_t) Group::record])
        {
            widths[(std::size_t) Group::snap] -= 24;
            narrowSnap = true;
            gap = 8;
            visible = toolbarlayout::fit (toolbarLayout, widths, gap, room, minHint);
        }
        if (! visible[(std::size_t) Group::record])
        {
            auto narrow = toolbarLayout;
            for (auto& e : narrow.entries)
                if (e.group == Group::windows)
                    e.shown = false;
            visible = toolbarlayout::fit (narrow, widths, gap, room, minHint);
        }
    }
    // round 190nr: a panel that 0.1.29 kept still dropped (1280 px: the window buttons) while the menu bar sets the hint
    // column's width (0.1.30's FL-look menu text is wider): the menu's tight item padding, if that keeps more panels
    if (toolbarLayout.visible && ! (bool) menuBar.getProperties().getWithDefault ("lynxTightMenuBar", false) && minHint >= menuWidth + 8
        && minHint > 320 && std::any_of (toolbarLayout.entries.begin(), toolbarLayout.entries.end(),
                                         [&] (const auto& e) { return e.shown && ! visible[(std::size_t) e.group]; }))
    {
        menuBar.getProperties().set ("lynxTightMenuBar", true);
        const auto tightWidth = measureMenu();
        const auto tightHint = juce::jmax (tightWidth + 8, minHint == menuWidth + 8 ? tightWidth + 8 : 320);
        if (const auto fits = toolbarlayout::fit (toolbarLayout, widths, gap, room, tightHint); shownCount (fits) > shownCount (visible))
        {
            visible = fits;
            menuWidth = tightWidth;
            minHint = tightHint;
        }
        else
            menuBar.getProperties().set ("lynxTightMenuBar", false);
    }
    if (! toolbarLayout.visible) // Ctrl+F11: only the menu and the hint bar, on one row
        visible.fill (false);
    // round 190qg (Discord #feedback 11-23): nothing is hidden silently. What the window has no room for (whole panels,
    // and the switches the tighter panel forms above leave out) goes to the overflow button at the right end; its room
    // comes from the panels, never from the menus' column (they would be cut). When even the transport alone is wider than
    // what the menus leave (an 800 px window at a large Interface size, the Minimal preset), it takes its tight form, then
    // its time display and its tempo tapper go to the overflow too.
    bool noTime = false, noTap = false;
    juce::Rectangle<int> overflowArea;
    auto layoutRoom = room;
    const auto ow = toolbarlayout::overflowWidth (h) + 6;
    const auto usedNow = [&] {
        int u = 0;
        for (int i = 0; i < toolbarlayout::groupCount; ++i)
            u += visible[(std::size_t) i] ? widths[(std::size_t) i] + gap : 0;
        return u;
    };
    const auto listOverflow = [&] {
        std::vector<toolbarlayout::Item> inside;
        if (noTap)
            inside.push_back (toolbarlayout::Item::tapTempo);
        if (noTime)
            inside.push_back (toolbarlayout::Item::time);
        if (compactRecord)
            inside.insert (inside.end(), { toolbarlayout::Item::typingPiano, toolbarlayout::Item::midiLight });
        if (! fileWide)
            inside.push_back (toolbarlayout::Item::audioEditor);
        if (narrowSnap) // round 190sc (owner 11-27): the narrowest form gives the pattern box the "…" button's room
            inside.push_back (toolbarlayout::Item::patternMenu);
        overflowList = toolbarlayout::overflowItems (toolbarLayout, visible, inside);
    };
    listOverflow();
    // (the hint column may give the overflow its room down to the menus' own width: at 1920 px the default keeps every
    // panel it kept before; only where the menus set the column's width does a panel go)
    const auto menuMin = juce::jmin (minHint, menuWidth + 8);
    // round 191u (review): the Search field and the layout switch get their room before the optional panels. The hint
    // column's floor is then the menus with the switch beside them (its first row) and FL's 240 px hint with the field
    // (its second row). For it the output monitor shrinks and the display-only panels (Chord, output, working time,
    // CPU / memory: priority below the File panel's) go to » by their priority; a panel with controls never goes for it,
    // and the transport's compact forms still follow the menus' own floor. Without that room the field and the switch
    // take their smaller forms, as before
    auto discoverFloor = 0;
    if (toolbarLayout.visible && ! handHint)
    {
        if (discover::searchField)
        {
            const auto text = tr ("Search ( ? )");
            paletteButton.setText (text);
            discoverFloor = 240 + juce::jmin (memoIdealWidth (searchWidthMemo, paletteButton, text, juce::jmin (h - 2, 26)), 170) + 4;
        }
        if (discover::layoutSwitch)
        {
            const auto text = tr (discover::layoutShortName (layoutStyle));
            layoutSwitchButton.setText (text);
            discoverFloor = juce::jmax (discoverFloor, menuWidth + 8 + 12 + juce::jmin (memoIdealWidth (switchWidthMemo, layoutSwitchButton, text, juce::jmin (h, 24)), 130) + 4);
        }
    }
    const auto columnMin = juce::jmax (menuMin, discoverFloor);
    const auto lowestOptional = [&] { // (the shown display-only panel of the lowest priority, -1 none)
        int lowest = -1;
        for (int i = 0; i < toolbarlayout::groupCount; ++i)
            if (visible[(std::size_t) i] && toolbarlayout::groupPriority ((Group) i) < toolbarlayout::groupPriority (Group::file)
                && (lowest < 0 || toolbarlayout::groupPriority ((Group) i) < toolbarlayout::groupPriority ((Group) lowest)))
                lowest = i;
        return lowest;
    };
    const auto optionalShown = [&] { return lowestOptional() >= 0; };
    for (int pass = 0; pass < 2 && toolbarLayout.visible; ++pass)
    {
        if ((! overflowList.empty() || (discoverFloor > menuMin && usedNow() + columnMin > layoutRoom && optionalShown())) && layoutRoom == room)
        {
            layoutRoom -= ow;
            // the output monitor gives up to the button's width first (at 1920 px the default then keeps its Chord panel,
            // as FL 2026 does), down to 88 px; only then does a panel go
            if (const auto short_ = usedNow() + columnMin - layoutRoom; short_ > 0 && visible[(std::size_t) Group::output])
                widths[(std::size_t) Group::output] -= juce::jlimit (0, juce::jmax (0, widths[(std::size_t) Group::output] - 88), short_);
            // round 190zg-A (K-scaling 122545, owner decision 6 = A; helper E of 190yv): FL's compact displays before a panel
            // folds: the time display and the tempo give up to 16 px (their digits shrink to fit, Toolbar.cpp), so at 1280 px
            // the window buttons stay; never in place of a real fold
            if (const auto short_ = usedNow() + menuMin - layoutRoom; short_ > 0 && short_ <= 16 && visible[(std::size_t) Group::transport])
            {
                const auto fromTime = juce::jlimit (0, juce::jmax (0, timeWidth - 86), short_);
                const auto fromTempo = juce::jlimit (0, juce::jmax (0, tempoWidth - 72), short_ - fromTime);
                timeWidth -= fromTime;
                tempoWidth -= fromTempo;
                widths[(std::size_t) Group::transport] -= fromTime + fromTempo;
            }
            toolbarlayout::dropUntilFits (visible, widths, gap, layoutRoom, menuMin, compactRecord);
            while (discoverFloor > menuMin && usedNow() + columnMin > layoutRoom && optionalShown())
                visible[(std::size_t) lowestOptional()] = false;
        }
        if (visible[(std::size_t) Group::transport] && usedNow() + menuMin > layoutRoom)
        {
            if (! compactRecord && bigWidth > h + 4)
            {
                const auto before = 3 * (bigWidth + 4) + tempoWidth + timeWidth;
                big = h + 6;
                bigWidth = h + 4;
                tempoWidth = juce::jmin (tempoWidth, 84 + grow);
                timeWidth = juce::jmin (timeWidth, 104 + grow);
                widths[(std::size_t) Group::transport] -= before - (3 * (bigWidth + 4) + tempoWidth + timeWidth);
            }
            if (! noTime && usedNow() + menuMin > layoutRoom)
            {
                noTime = true;
                widths[(std::size_t) Group::transport] -= 4 + timeWidth;
            }
            if (! noTap && usedNow() + menuMin > layoutRoom)
            {
                noTap = true;
                widths[(std::size_t) Group::transport] -= 2 + tapWidth;
            }
        }
        listOverflow();
    }
    if (! overflowList.empty())
        overflowArea = toolbar.removeFromRight (ow).withTrimmedLeft (6);
    else
        layoutRoom = room; // (round 191u: the column's floor was met without a panel going: no » button, its room back)
    panelBounds = {};
    int used = 0;
    for (int i = 0; i < toolbarlayout::groupCount; ++i)
        used += visible[(std::size_t) i] ? widths[(std::size_t) i] + gap : 0;

    auto hintWidth = juce::jlimit (juce::jmin (minHint, juce::jmax (160, layoutRoom - used)), maxHint, layoutRoom - used);
    // round 190qg: the Grouped look keeps the hint column near its own width, so the panels stay where they are
    const auto grouped = toolbarLayout.grouped;
    if (grouped && ! handHint)
        hintWidth = juce::jmin (hintWidth, juce::jmax (juce::jmax (minHint, 400), discoverFloor));
    if (handHint) // round 190ss: the width set by hand (the spare room then sits before the right-end panels)
        hintWidth = juce::jlimit (juce::jmin (menuWidth + 8, layoutRoom - used), juce::jmax (menuWidth + 8, layoutRoom - used), toolbarLayout.hintWidth);
    // round 170e3: the spare room goes to useful things first (a wider output monitor, snap and pattern boxes, song
    // position and hint bar), then a little air between the panels, so no dead zone opens anywhere on a wide window
    auto spare = juce::jmax (0, layoutRoom - used - hintWidth);
    // round 191u (round 3, item c3): the layout switch beside the menus, from the spare room only (it never sends a panel
    // to the overflow); without that room it goes to the hint row, below
    if (discover::layoutSwitch && toolbarLayout.visible && ! handHint)
    {
        layoutSwitchButton.setText (tr (discover::layoutShortName (layoutStyle)));
        const auto need = menuWidth + 8 + 12 + juce::jmin (layoutSwitchButton.getIdealWidth (juce::jmin (h, 24)), 130) + 4 - hintWidth;
        if (need > 0 && spare >= need)
        {
            hintWidth += need;
            spare -= need;
        }
    }
    // round 190ss: the panels made wider by hand take what is left, in toolbar order
    if (handOn && toolbarLayout.visible)
        for (const auto& e : toolbarLayout.entries)
            if (const auto g = e.group; visible[(std::size_t) g] && toolbarLayout.widthOf (g) > widths[(std::size_t) g] && spare > 0)
            {
                const auto more = juce::jmin (spare, toolbarLayout.widthOf (g) - widths[(std::size_t) g]);
                widths[(std::size_t) g] += more;
                spare -= more;
                if (g == Group::transport) // (the time display and the song position take it)
                    timeWidth += more;
            }
    if (visible[(std::size_t) Group::pinned] && toolbarLayout.widthOf (Group::pinned) <= 0 && spare > 0) // (round 190ss: its chips' width)
    {
        const auto more = juce::jmin (spare, pinnedIdeal - widths[(std::size_t) Group::pinned]);
        widths[(std::size_t) Group::pinned] += juce::jmax (0, more);
        spare -= juce::jmax (0, more);
    }
    // (round 190so) the second time readout, which the user turned on: from the spare room, then from the hint column down to
    // the menus' own width (they share it), and only then the Chord panel ("- - -") moves into the » overflow, which must be
    // there already; no other panel ever gives way for it (else it is left out)
    if (secondaryWanted > 0 && ! noTime && visible[(std::size_t) Group::transport])
    {
        const auto need = 4 + secondaryWanted;
        // (the second readout is asked for by hand: it may take the Search field's and the switch's room, round 191u)
        const auto fromHint = [&] { return juce::jmax (0, hintWidth - juce::jmax (160, menuWidth + 8)); };
        if (spare + fromHint() < need && visible[(std::size_t) Group::chord] && ! overflowList.empty()
            && spare + fromHint() + widths[(std::size_t) Group::chord] + gap >= need)
        {
            visible[(std::size_t) Group::chord] = false;
            listOverflow();
            used -= widths[(std::size_t) Group::chord] + gap;
            spare += widths[(std::size_t) Group::chord] + gap;
        }
        if (spare + fromHint() >= need)
        {
            hintWidth -= juce::jmax (0, need - spare);
            spare = juce::jmax (0, spare - need);
            secondaryWidth = secondaryWanted;
            widths[(std::size_t) Group::transport] += need;
        }
        else // (coordinator 190so: never a silent "nothing happens") it goes into the » menu, as the panels that don't fit
        {
            secondaryInOverflow = true;
            if (overflowArea.isEmpty()) // (no » yet: its button takes its room from the hint column, or the spare room)
            {
                const auto take = juce::jmin (ow, spare);
                spare -= take;
                hintWidth -= ow - take;
                overflowArea = toolbar.removeFromRight (ow).withTrimmedLeft (6);
            }
        }
    }
    auto grant = [&spare, grouped] (int share, int most) {
        if (grouped) // (round 190qg: the Grouped look's panels keep their widths; the room is its one spacer)
            return 0;
        const auto g = juce::jmax (0, juce::jmin (most, spare * share / 100));
        spare -= g;
        return g;
    };
    // (round 190ss: a panel whose width was set by hand keeps it)
    if (visible[(std::size_t) Group::output] && ! handSet (Group::output))
        widths[(std::size_t) Group::output] += grant (40, 900);
    if (visible[(std::size_t) Group::snap] && ! handSet (Group::snap))
        widths[(std::size_t) Group::snap] += grant (20, 220);
    if (! handSet (Group::transport))
        if (const auto more = grant (15, 120); more > 0)
        {
            timeWidth += more;
            widths[(std::size_t) Group::transport] += more;
        }
    if (! handHint)
        hintWidth += grant (25, 500);
    const auto shownGroups = (int) std::count (visible.begin(), visible.end(), true);
    // at most twice the normal gap between the panels; what is still left goes to the output monitor and the hint bar
    const auto extra = grouped ? 0 : toolbarlayout::extraGap (spare, shownGroups, gap);
    spare -= extra * shownGroups;
    if (spare > 0 && ! grouped)
    {
        const auto toOutput = visible[(std::size_t) Group::output] && ! handSet (Group::output) ? spare / 2 : 0;
        widths[(std::size_t) Group::output] += toOutput;
        if (handHint) // (round 190ss: the rest stays as the spacer before the right-end panels)
            spare -= toOutput;
        else
        {
            hintWidth += spare - toOutput;
            spare = 0;
        }
    }

    auto take = [&toolbar] (int width) { return toolbar.removeFromLeft (juce::jmin (width, toolbar.getWidth())); };
    auto divide = [&] {
        take (gap / 2 + extra / 2);
        dividers.push_back (toolbar.getX());
        take (gap - gap / 2 + extra - extra / 2);
    };
    auto hide = [] (std::initializer_list<juce::Component*> components) {
        for (auto* c : components)
        {
            c->setVisible (false);
            c->setBounds ({});
        }
    };
    auto put = [] (juce::Component& c, juce::Rectangle<int> r) {
        c.setVisible (true);
        c.setBounds (r);
    };
    // a block of icon buttons, three per row on both rows
    auto grid = [&] (juce::Rectangle<int> panel, std::initializer_list<juce::Component*> buttons, int columns = 3) {
        int i = 0;
        for (auto* b : buttons)
        {
            const auto x = panel.getX() + (i % columns) * (h + 2);
            put (*b, juce::Rectangle<int> (x, i < columns ? row1 : row2, h, h));
            ++i;
        }
    };

    // 1. the menu (and the project name beside it) over the hint bar; always first
    if (! toolbarLayout.visible)
    {
        const auto row = toolbar.withHeight (h);
        const auto menu = row.withWidth (juce::jmin (menuWidth + 8, row.getWidth()));
        put (menuBar, menu);
        titleArea = {};
        paletteButton.setVisible (false);
        layoutSwitchButton.setVisible (false);
        placeHintBar (row.withTrimmedLeft (menu.getWidth() + 12).withWidth (juce::jmin (900, row.getWidth() - menu.getWidth() - 12)).reduced (0, 1));
        fixedToolbarArea = bar;
    }
    else
    {
        laidOutHint = hintWidth; // (round 190ss: the edit mode's grip starts from it)
        auto column = take (hintWidth);
        const auto menu = column.withY (row1).withHeight (h).removeFromLeft (juce::jmin (menuWidth + 8, column.getWidth()));
        put (menuBar, menu);
        titleArea = column.withY (row1).withHeight (h).withTrimmedLeft (menu.getWidth() + 12).withTrimmedRight (4);
        const auto switchUp = placeLayoutSwitch (titleArea, 0); // round 191u (c3): beside the menus when they leave room
        if (titleArea.getWidth() < 60)
            titleArea = {};
        // round 190on (P2): the command palette's magnifier at the hint bar's right end (FL's help line: "Point at
        // anything for help"); the menus' row keeps FL's look
        auto hintRow = column.withY (row2).withHeight (h).reduced (0, 1);
        placePaletteButton (hintRow, true, 240, 150); // (round 191u: the hint keeps FL's 240 px beside the field)
        if (! switchUp) // (else left of the Search field, the hint keeping FL's 240 px: its name, or its icon alone)
            placeLayoutSwitch (hintRow, 240, true, true);
        placeHintBar (hintRow);
        fixedToolbarArea = juce::Rectangle<int> (column.getX() - 4, 0, column.getWidth() + 8, toolbarHeight - pinRowHeight);
    }
    // round 190oo (WG-11): the menu bar places its titles in its own resized(), which JUCE runs only when the bar's bounds
    // change; a new padding, face or squeeze at the same bounds would keep the titles where the old ones were
    {
        auto& props = menuBar.getProperties();
        const auto menuLook = juce::String ((bool) props.getWithDefault ("lynxTightMenuBar", false) ? "t" : "-")
                              + ((bool) props.getWithDefault ("lynxCondensedMenuBar", false) ? "c" : "-")
                              + juce::String ((double) props.getWithDefault ("lynxMenuBarScale", 1.0), 3);
        if (props.getWithDefault ("lynxMenuLaidOut", juce::var()).toString() != menuLook)
        {
            props.set ("lynxMenuLaidOut", menuLook);
            menuBar.resized();
            menuBar.repaint();
        }
    }

    snapLabelArea = patternLabelArea = transportArea = modeArea = {};

    for (const auto& entry : toolbarLayout.entries)
    {
        const auto group = entry.group;

        if (! visible[(std::size_t) group])
        {
            switch (group)
            {
                case Group::transport:
                    hide ({ &patternModeButton, &songModeButton, &playButton, &stopButton, &recordButton, &tempoDisplay, &tapTempoButton, &timeDisplay, &songPosition });
                    break;
                case Group::master: hide ({ &masterVolume, &masterPitch }); break;
                case Group::record: hide ({ &metronomeButton, &typingPianoButton, &recordMenuButton, &countInButton, &waitInputButton, &blendButton, &loopRecordButton, &stepEditButton, &punchButton, &midiLight }); break;
                case Group::snap: hide ({ &gridBox, &snapToggleButton, &patternBox, &newPatternButton, &patternMenuButton }); break;
                case Group::windows:
                    for (auto& b : panelButtons)
                        hide ({ &b });
                    hide ({ &pluginPickerButton });
                    break;
                case Group::file: hide ({ &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton, &audioEditorButton }); break;
                case Group::meters: hide ({ &perfMeter }); break;
                case Group::output: hide ({ &output }); break;
                case Group::chord: hide ({ &chordPanel }); break;
                case Group::multilink: hide ({ &multilinkButton }); break;
                case Group::key: hide ({ &keyPanel }); break;
                case Group::link: hide ({ &linkToggle }); break;
                case Group::pinned: hide ({ &pinnedBar }); break;       // (round 190ss; placePinnedRow may show it as the row)
                case Group::worktime: hide ({ &workTimePanel }); break; // (round 190ss)
                case Group::count_: break;
            }
            continue;
        }

        if (toolbarlayout::rightAligned (group) && spare > 0)
        {
            take (spare);
            spare = 0;
        }

        divide();
        auto panel = take (widths[(std::size_t) group]);
        panelBounds[(std::size_t) group] = juce::Rectangle<int> (panel.getX() - 5, 0, panel.getWidth() + 10, toolbarHeight - pinRowHeight);

        switch (group)
        {
            case Group::transport: // Pattern/Song switch, play, stop, record, tempo, time display with the song position under it
            {
                auto mode = panel.removeFromLeft (modeWidth);
                modeArea = mode.withY (row1).withHeight (2 * h + 2).expanded (3, 2);
                put (patternModeButton, mode.withY (row1).withHeight (h).reduced (0, 1));
                put (songModeButton, mode.withY (row2).withHeight (h).reduced (0, 1));
                panel.removeFromLeft (8);
                const auto y = panel.getCentreY() - big / 2;

                transportArea = juce::Rectangle<int> (panel.getX(), y, 3 * bigWidth + 2 * 4, big);
                for (auto* b : { &playButton, &stopButton, &recordButton })
                {
                    put (*b, juce::Rectangle<int> (panel.getX(), y, bigWidth, big).reduced (0, 3));
                    panel.removeFromLeft (bigWidth + 4);
                }

                panel.removeFromLeft (4);
                const auto displays = juce::Rectangle<int> (panel.getX(), row1 + 3, panel.getWidth(), 2 * h - 6);
                const auto displayHeight = displays.getHeight() - 10;
                put (tempoDisplay, displays.withWidth (tempoWidth).withHeight (displayHeight));
                // (round 190qg: on the narrowest windows the time and the tapper are in the overflow)
                const auto tapRoom = noTap ? 0 : 2 + tapWidth, timeRoom = noTime ? 0 : 4 + timeWidth;
                if (noTap)
                    hide ({ &tapTempoButton });
                else
                    put (tapTempoButton, displays.withTrimmedLeft (tempoWidth + 2).withWidth (tapWidth).withHeight (displayHeight));
                if (noTime)
                    hide ({ &timeDisplay });
                else
                    put (timeDisplay, displays.withTrimmedLeft (tempoWidth + tapRoom + 4).withWidth (timeWidth).withHeight (displayHeight));
                const auto secondaryRoom = noTime || secondaryWidth <= 0 ? 0 : 4 + secondaryWidth;
                if (secondaryRoom > 0) // round 190so (#343)
                    put (secondaryTime, displays.withTrimmedLeft (tempoWidth + tapRoom + timeRoom + 4).withWidth (secondaryWidth).withHeight (displayHeight));
                put (songPosition, displays.withTop (displays.getY() + displayHeight + 1).withWidth (tempoWidth + tapRoom + timeRoom + secondaryRoom));
                break;
            }
            case Group::master: // master volume beside master pitch, each a big knob with its name and value under it
            {
                if (compactRecord)
                {
                    put (masterVolume, panel.withY (row1).withHeight (h).reduced (0, 1));
                    put (masterPitch, panel.withY (row2).withHeight (h).reduced (0, 1));
                    break;
                }
                const auto both = panel.withY (row1).withHeight (2 * h + 2);
                put (masterVolume, both.withWidth (both.getWidth() / 2 - 2));
                put (masterPitch, both.withTrimmedLeft (both.getWidth() / 2 + 2));
                break;
            }
            case Group::record: // the recording switches (round 170e3, as FL's recording panel): metronome, wait for input, count-in,
                                // blend and the typing piano over loop record, step edit, punch, the recording options menu and the MIDI light
                if (compactRecord)
                {
                    hide ({ &typingPianoButton, &midiLight });
                    grid (panel, { &metronomeButton, &waitInputButton, &countInButton, &blendButton,
                                   &loopRecordButton, &stepEditButton, &punchButton, &recordMenuButton }, 4);
                }
                else
                    grid (panel, { &metronomeButton, &waitInputButton, &countInButton, &blendButton, &typingPianoButton,
                                   &loopRecordButton, &stepEditButton, &punchButton, &recordMenuButton, &midiLight }, 5);
                break;
            case Group::snap: // global snap over the pattern selector, each with its name
            {
                // round 190qg (cleanup): the two boxes start at the same x, after their icons alone (FL's boxes have no
                // caption); owner decision O1 (rollup 0.1.32 step 2): the default drops the SNAP / PATTERN captions too
                const auto labelWidth = h + 4;
                auto first = juce::Rectangle<int> (panel.getX(), row1, panel.getWidth(), h);
                snapLabelArea = first.removeFromLeft (labelWidth);
                put (snapToggleButton, snapLabelArea.withWidth (h));
                put (gridBox, first.reduced (0, 1));
                auto second = juce::Rectangle<int> (panel.getX(), row2, panel.getWidth(), h);
                patternLabelArea = second.removeFromLeft (labelWidth);
                if (narrowSnap) // (the pattern box keeps room for a name)
                {
                    // round 190sc (owner 11-27): at 1280 px the box was 51 px ("Patter..."); the "…" goes to the overflow
                    // (its menu is there, in the Patterns menu and on the box's right-click) and the box takes its room
                    hide ({ &patternMenuButton });
                    put (newPatternButton, patternLabelArea.withWidth (h));
                    patternLabelArea = {};
                }
                else
                {
                    put (patternMenuButton, second.removeFromRight (h));
                    put (newPatternButton, second.removeFromRight (h));
                    second.removeFromRight (2);
                    // round 190oj: at 1920 px the box was 67 px and every new project showed "Patter..."; when it would
                    // be narrower than a pattern's name needs, the PATTERN caption keeps only its icon (FL shows no
                    // caption there) and the box takes its room
                    if (constexpr int roomy = 96; second.getWidth() < roomy && patternLabelArea.getWidth() > h + 4)
                    {
                        const auto freed = patternLabelArea.getWidth() - (h + 4);
                        patternLabelArea.setWidth (h + 4);
                        second.setLeft (second.getX() - freed);
                    }
                }
                put (patternBox, second.reduced (0, 1));
                break;
            }
            case Group::windows: // the windows and the plugin picker
                grid (panel, { &panelButtons[(std::size_t) Panel::playlist], &panelButtons[(std::size_t) Panel::channelRack],
                               &panelButtons[(std::size_t) Panel::pianoRoll], &panelButtons[(std::size_t) Panel::mixer],
                               &panelButtons[(std::size_t) Panel::browser], &pluginPickerButton });
                break;
            case Group::file: // new, open, save over export, undo, redo
                grid (panel, { &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton });
                if (fileWide)
                    put (audioEditorButton, juce::Rectangle<int> (panel.getX() + 3 * (h + 2), row1, h, h)); // (round 190mv, DF-35)
                else
                    hide ({ &audioEditorButton }); // (round 190nk: no room for a fourth column)
                break;
            case Group::meters: put (perfMeter, panel.withY (row1).withHeight (2 * h + 2)); break;
            case Group::output: put (output, panel.withY (row1).withHeight (2 * h + 2)); break;
            case Group::chord: put (chordPanel, panel.withY (row1).withHeight (2 * h + 2)); break;
            case Group::multilink: put (multilinkButton, panel.withY (row1).withHeight (h)); break;
            case Group::key: put (keyPanel, panel.withY (row1).withHeight (2 * h + 2)); break;
            case Group::link: put (linkToggle, panel.withY (row1 + h / 2 + 1).withHeight (h).reduced (0, 1)); break; // (centred on the two rows)
            case Group::pinned: // round 190ss (#352): the chips on two rows
                pinnedBar.framed = false;
                put (pinnedBar, panel.withY (row1).withHeight (2 * h + 2));
                break;
            case Group::worktime: put (workTimePanel, panel.withY (row1).withHeight (2 * h + 2)); break; // round 190ss (#306)
            case Group::count_: break;
        }
    }
    placeOverflowButton (overflowArea.isEmpty() ? overflowArea : overflowArea.withY (row1).withHeight (2 * h + 2)); // (round 190qg)
    placePinnedRow(); // round 190ss
    layoutUnderToolbar();
    placeExtendedHint(); // round 190mr (DF-49)
}

void MainComponent::layoutUnderToolbar()
{
    // the toolbar's edit mode: its overlay over the toolbar, and its tray between the toolbar and the windows
    const auto tray = toolbarEditor != nullptr ? toolbar::EditOverlay::trayHeight : 0;
    if (toolbarEditor != nullptr)
    {
        toolbarEditor->setBounds (0, 0, getWidth(), toolbarHeight + tray);
        toolbarEditor->setToolbarHeight (toolbarHeight);
        toolbarEditor->toFront (false);
    }
    auto below = getLocalBounds().withTrimmedTop (toolbarHeight + tray);
    if (updateBar.isVisible())
        updateBar.setBounds (below.removeFromTop (updater::UpdateBar::height));
    if (safeStartBar != nullptr && safeStartBar->isVisible()) // (round 190zb_b)
        safeStartBar->setBounds (below.removeFromTop (SafeStartBar::height));
    if (remoteControlBar.isVisible())
        remoteControlBar.setBounds (below.removeFromTop (24));
    if (windowAudioBar.isVisible())
        windowAudioBar.setBounds (below.removeFromTop (windowaudio::Bar::height));
    workspace.setBounds (below);
    if (danceStage != nullptr)
    {
        danceStage->setBounds (getLocalBounds());
        danceStage->toFront (false);
    }
    if (setupOverlay != nullptr)
    {
        hostSetupOverlayNatively();
        nativechild::place (*setupOverlay, *this, getLocalBounds());
        setupOverlay->toFront (false);
    }
    layoutMapMode(); // (round 190ef)
    if (next3Card != nullptr || tipCard != nullptr) // (round 190np)
        placeOnboardingCards();
}

void MainComponent::hostSetupOverlayNatively()
{
    // issue #116: in front of the native panels and docked plugin windows too (a native child window of its own, showing
    // what is under it); without a native window yet, a plain overlay until there is one
    if (setupOverlay == nullptr || ! nativechild::dockingEnabled() || nativechild::isAttached (*setupOverlay) || getPeer() == nullptr)
        return;
    removeChildComponent (setupOverlay.get());
    if (auto host = nativechild::makeOverlayHost (setupOverlay, *this))
    {
        nativechild::forwardUnusedKeys (*host);
        setupOverlay = std::move (host);
        return;
    }
    addAndMakeVisible (*setupOverlay);
}

// --- toolbar layout ------------------------------------------------------------------------------

// The toolbar's rows and icons, and the editors' tool strips, for one icon size (round 170e3: the size in effect can be
// one step above the chosen one on a very wide window, toolbarlayout::effectiveIconSize).
void MainComponent::applyIconSizing (toolbarlayout::IconSize size)
{
    appliedIconSize = size;
    rowHeight = toolbarlayout::rowHeight (size);
    toolbarHeight = toolbarLayout.visible ? 2 * rowHeight + 12 : rowHeight + 6; // (round 170e3: room for the panel wells)
    if (toolbarLayout.visible && toolbarLayout.oneRow && toolbarLook == toolbarlayout::Look::fl) // round 190qg: FL's "Single line"
        toolbarHeight = toolbarlayout::oneRowHeight (rowHeight);
    if (toolbarLook == toolbarlayout::Look::live) // round 190iv: Live's menu row over its 38 px control bar
        toolbarHeight = toolbarlayout::livebar::menuRow + (toolbarLayout.visible ? toolbarlayout::livebar::band : 2);
    // round 190ss (#352): the pinned actions' own row under the Pattern toolbar, only while something is pinned and the
    // Pinned actions panel is not shown (Ctrl+F11 hides it with the panels)
    pinRowHeight = toolbarLook == toolbarlayout::Look::fl && toolbarLayout.visible && toolbarextras::pinnedActions && toolbarLayout.pinsInRow() ? rowHeight - 2 : 0;
    toolbarHeight += pinRowHeight;

    const auto fraction = toolbarlayout::iconFraction (size), maxPx = toolbarlayout::iconMaxPx (size);
    for (auto* b : { &newButton, &openButton, &saveButton, &exportButton, &undoButton, &redoButton, &audioEditorButton, &recordMenuButton, &newPatternButton,
                     &patternMenuButton, &pluginPickerButton, &metronomeButton, &typingPianoButton, &countInButton, &waitInputButton, &snapToggleButton,
                     &blendButton, &tapTempoButton, &loopRecordButton, &stepEditButton, &punchButton })
        b->setIconSizing (fraction, maxPx);
    for (auto& b : panelButtons)
        b.setIconSizing (fraction, maxPx);
    for (auto* b : { &playButton, &stopButton, &recordButton }) // solid transport glyphs on big buttons (round 170e3)
        b->setIconSizing (0.42f, maxPx + 2.0f);
    applyFlTiles(); // (round 190jo: the tiles' glyph box follows the row height)

    ToolStrip::iconSize = size;
    pianoRoll.resized();
    playlist.resized();
}

void MainComponent::setToolbarLayout (const toolbarlayout::Layout& layout, bool save)
{
    const auto scaleChanged = layout.uiScale != toolbarLayout.uiScale;
    if (save && layout.isShown (toolbarlayout::Group::key) != toolbarLayout.isShown (toolbarlayout::Group::key))
        keyPanelFollowsStyle = false; // shown or hidden by hand (round 184a S11): the layout decides from now on
    if (save && layout.isShown (toolbarlayout::Group::link) != toolbarLayout.isShown (toolbarlayout::Group::link))
        linkToggleFollowsStyle = false; // (round 190gl, the same for the Link toggle)
    toolbarLayout = layout;
    pinsToBar(); // (round 190ss; round 190xm: the shown pin page)
    applyIconSizing (toolbarlayout::effectiveIconSize (toolbarLayout.iconSize, getWidth()));

    if (save && scaleChanged)
    {
        juce::Desktop::getInstance().setGlobalScaleFactor ((float) toolbarLayout.uiScale / 100.0f);
        // the windows grow with the zoom: keep their title bars and close buttons on the screen (round 163)
        juce::Timer::callAfterDelay (200, [] { fitAllWindowsOnScreen(); });
    }

    resized();
    repaint();
    if (toolbarEditor != nullptr)
        toolbarEditor->layoutChanged();
    if (customizeDialog != nullptr && ! customizeApplying) // (round 190ss: changed elsewhere, the dialog follows)
        customizeDialog->refresh();

    if (save)
        saveUiSettings();
}

void MainComponent::showLinkToggle (bool on)
{
    if (toolbarLayout.isShown (toolbarlayout::Group::link) == on)
        return;
    auto layout = toolbarLayout;
    layout.setShown (toolbarlayout::Group::link, on);
    setToolbarLayout (layout, true); // (by hand: the layout style stops deciding)
}

juce::PopupMenu MainComponent::makeToolbarMenu()
{
    using toolbarlayout::Group;
    juce::PopupMenu menu;
    // FL's toolbar menu (Edit, Separators, Hide, Presets), then LYNX's direct switches per panel
    menu.addSectionHeader (tr ("Toolbar"));
    menu.addItem (tr ("Edit toolbar (drag panels to move, add or remove them)"), toolbarLook == toolbarlayout::Look::fl, toolbarEditor != nullptr,
                  [this] { setToolbarEditing (toolbarEditor == nullptr); });
    menu.addItem (tr ("Separators"), true, toolbarLayout.separators, [this] {
        auto layout = toolbarLayout;
        layout.separators = ! layout.separators;
        setToolbarLayout (layout);
    });
    // (issue #429, round 190wm: the tick means shown, as Show ghost notes; audit 190wd C5)
    menu.addItem (tr ("Show the toolbar panels") + shortcutText ("view.toolbar"), true, toolbarLayout.visible, [this] {
        auto layout = toolbarLayout;
        layout.visible = ! layout.visible;
        setToolbarLayout (layout);
    });
    // round 190qg: FL's "Single line" toolbar (any panels), and LYNX's Grouped look (Pattern layout only: the other
    // layouts lay their own toolbars out)
    const auto flLook = toolbarLook == toolbarlayout::Look::fl;
    menu.addItem (tr ("One row (FL single line)"), flLook, toolbarLayout.oneRow, [this] {
        auto layout = toolbarLayout;
        layout.oneRow = ! layout.oneRow;
        layout.visible = true;
        setToolbarLayout (layout);
    });
    menu.addItem (tr ("Grouped look (framed panels, steady spacing)"), flLook, toolbarLayout.grouped, [this] {
        auto layout = toolbarLayout;
        layout.grouped = ! layout.grouped;
        setToolbarLayout (layout);
    });

    juce::PopupMenu presets;
    addPresetItems (presets); // round 190ss (#297): FL's Factory / User presets, "Save preset as...", "Delete preset"
    menu.addSubMenu (tr ("Presets"), presets);

    menu.addSectionHeader (tr ("Panels"));
    for (const auto& entry : toolbarLayout.entries)
    {
        const auto group = entry.group;
        menu.addItem (tr (toolbarlayout::groupName (group)), true, entry.shown, [this, group] {
            auto layout = toolbarLayout;
            layout.setShown (group, ! layout.isShown (group));
            layout.visible = true;
            setToolbarLayout (layout);
        });
    }
    // FL 2026's View › Toolbars › "Hint bar" (round 190mr, DF-49, capture 190mr A2): the floating Extended Hint Panel
    menu.addItem (tr ("Hint bar (extended hint panel)"), true, extendedHint != nullptr, [this] { showExtendedHint (extendedHint == nullptr); });

    menu.addSeparator();
    menu.addItem (tr ("Show detected MIDI chords near the hint bar"), true, chordShowNearHint, [this] {
        chordShowNearHint = ! chordShowNearHint;
        chordNearHint.setVisible (false);
        saveUiSettings();
    });
    menu.addSeparator();
    juce::PopupMenu sizes;
    const char* sizeNames[] = { TR_NOOP ("Small icons"), TR_NOOP ("Medium icons"), TR_NOOP ("Large icons") };
    for (int i = 0; i < 3; ++i)
        sizes.addItem (tr (sizeNames[i]), true, (int) toolbarLayout.iconSize == i, [this, i] {
            auto layout = toolbarLayout;
            layout.iconSize = (toolbarlayout::IconSize) i;
            setToolbarLayout (layout);
        });
    menu.addSubMenu (tr ("Icon size"), sizes);

    juce::PopupMenu scales;
    for (auto percent : toolbarlayout::uiScales)
        scales.addItem (juce::String (percent) + "%", true, toolbarLayout.uiScale == percent, [this, percent] {
            auto layout = toolbarLayout;
            layout.uiScale = percent;
            setToolbarLayout (layout);
        });
    menu.addSubMenu (tr ("Interface size"), scales); // (round 190qw, 190qx §2.1: Settings' name)

    menu.addSeparator();
    menu.addItem (tr ("Customize toolbar..."), [this] { showCustomizeToolbar(); });
    menu.addItem (tr ("Reset toolbar to default"), ! toolbarLayout.isDefault(), false, [this] {
        auto layout = toolbarlayout::Layout::makeDefault();
        layout.keepPinsOf (toolbarLayout); // (round 190ss: the pinned actions are the user's; Unpin removes them)
        layout.uiScale = toolbarLayout.uiScale;
        setToolbarLayout (layout);
    });
    return menu;
}

void MainComponent::setToolbarEditing (bool editing)
{
    if (editing == (toolbarEditor != nullptr))
        return;
    if (editing && toolbarLook != toolbarlayout::Look::fl) // (round 190iv: the panels are FL's toolbar's; the other looks set theirs)
        return;

    if (! editing)
    {
        removeChildComponent (toolbarEditor.get());
        toolbarEditor.reset();
        resized();
        repaint();
        return;
    }

    if (! toolbarLayout.visible) // editing shows the panels
    {
        auto layout = toolbarLayout;
        layout.visible = true;
        setToolbarLayout (layout);
    }

    toolbar::EditOverlay::Host host;
    host.layout = [this] { return toolbarLayout; };
    host.setLayout = [this] (const toolbarlayout::Layout& layout) { setToolbarLayout (layout); };
    host.panels = [this] { return panelBounds; };
    host.fixedArea = [this] { return fixedToolbarArea; };
    host.hintWidth = [this] { return laidOutHint; }; // (round 190ss: the hint column's grip)
    host.userPresets = [this] {
        readUserPresets();
        return userPresets;
    };
    host.snapshot = [this] (juce::Rectangle<int> area) {
        // the panel as it looks, without the edit overlay on it
        if (toolbarEditor != nullptr)
            toolbarEditor->setVisible (false);
        auto image = createComponentSnapshot (area, true);
        if (toolbarEditor != nullptr)
            toolbarEditor->setVisible (true);
        return image;
    };
    host.done = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        // after the click that asked for it
        juce::MessageManager::callAsync ([safe] {
            if (safe != nullptr)
                safe->setToolbarEditing (false);
        });
    };
    toolbarEditor = std::make_unique<toolbar::EditOverlay> (std::move (host), toolbarHeight);
    addAndMakeVisible (*toolbarEditor);
    resized();
    repaint();
    if (isShowing())
        toolbarEditor->grabKeyboardFocus();
}

void MainComponent::runUndoStep (undokeys::Step step)
{
    if (step != undokeys::Step::none)
        undoRedo (step == undokeys::Step::redo);
}

void MainComponent::flUndo()
{
    // FL's default: undo, or redo when something is undone ("undo/redo on the same shortcut"); "Alternate undo mode":
    // every press one more step back (core/UndoKeys.h)
    runUndoStep (undokeys::undoKey (alternateUndo, engine.canUndo(), engine.canRedo()));
}

void MainComponent::flUndoBackwards()
{
    // FL's Undo backwards: one more step back; "Alternate undo mode" swaps the two shortcuts, so there it is the
    // undo/redo key (round 190b)
    runUndoStep (undokeys::backwardsKey (alternateUndo, engine.canUndo(), engine.canRedo()));
}

void MainComponent::undoRedo (bool redo)
{
    if (engine.isEditGestureHeld()) // (round 190rw: a drag is held: no undo under it, as AudioEngine::undo)
        return;
    // FL says in the hint bar what was undone and the undo level ("Undone: ...  Level 2/3")
    if (redo ? ! engine.canRedo() : ! engine.canUndo())
        return;
    const auto label = engine.getHistoryLabel (engine.getHistoryPosition() + (redo ? 1 : 0));
    if (redo)
        engine.redo();
    else
        engine.undo();
    // FL's General › "Show undo history in the browser when undoing changes" (off as in FL; round 190mr, DF-135): the
    // Browser shows Current project › History on an undo
    if (! redo && flsettings::options().historyOnUndo.load())
    {
        if (! workspace.isPanelVisible (Panel::browser))
            workspace.show (Panel::browser);
        browser.showHistory();
    }
    ui::Hint h;
    h.text = (redo ? tr ("Redone: {0}", { ui::undoStepName (label, true) }) : tr ("Undone: {0}", { ui::undoStepName (label, true) }));
    h.value = tr ("Level {0}/{1}", { juce::String (engine.getHistoryPosition() + 1), juce::String (engine.getHistorySize()) });
    ui::postHint (h, 2500);
}

ui::Hint MainComponent::hintAt (juce::Point<int> p)
{
    ui::Hint h;
    if (p.y < toolbarHeight)
    {
        h.text = trKeys ("Toolbar: [RMB] toolbar menu (edit the panels: move, add, remove; presets; hide with {0})", { ui::keytext::action ("view.toolbar") });
        h.hasMenu = true;
    }
    return h;
}

void MainComponent::showToolbarMenu()
{
    makeToolbarMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void MainComponent::showCustomizeToolbar() { showCustomize (0); }

// Round 190ss (0.1.33 block C): "Customize", one place: Toolbar (presets, panels, widths, looks), Pinned actions, Track header
toolbar::CustomizePanel::Host MainComponent::customizeHost()
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    toolbar::CustomizePanel::Host host;
    host.layout = [safe] { return safe != nullptr ? safe->toolbarLayout : toolbarlayout::Layout::makeDefault(); };
    host.setLayout = [safe] (const toolbarlayout::Layout& layout) {
        if (safe == nullptr)
            return;
        const juce::ScopedValueSetter<bool> from (safe->customizeApplying, true);
        safe->setToolbarLayout (layout);
    };
    host.presets = [safe] {
        if (safe == nullptr)
            return std::vector<toolbarlayout::UserPreset>();
        safe->readUserPresets();
        return safe->userPresets;
    };
    host.saveAs = [safe] (std::function<void()> then) {
        if (safe != nullptr)
            safe->savePresetAs (std::move (then));
    };
    host.updatePreset = [safe] (int i) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->userPresets.size()))
            return;
        safe->userPresets[(std::size_t) i].layout = safe->toolbarLayout;
        safe->writeUserPresets();
    };
    host.deletePreset = [safe] (int i) {
        if (safe != nullptr)
            safe->deleteUserPreset (i);
    };
    host.renamePreset = [safe] (int i, std::function<void()> then) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->userPresets.size()))
            return;
        askText (*safe, tr ("Rename the preset"), lynx::utf8text::toJuce (safe->userPresets[(std::size_t) i].name), [safe, i, then] (const juce::String& name) {
            if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->userPresets.size()))
                return;
            safe->userPresets[(std::size_t) i].name = name.toStdString();
            safe->writeUserPresets();
            if (then)
                then();
        });
    };
    host.openPalette = [safe] {
        if (safe == nullptr)
            return;
        // issue #413 (round 190vm): the main window comes forward (Customize, its own window, stays above it) and the
        // palette opens there in its pin mode: the row picked lands in the list
        if (auto* top = safe->getTopLevelComponent())
            top->toFront (true);
        safe->showActionSearch (true);
    };
    host.pinKeys = [safe] (const std::string& id) { // (round 190xm, #425: the list shows the pins' shortcuts)
        return safe != nullptr ? lynx::utf8text::toJuce (safe->resolvePaletteEntry (id).entry.keys).upToFirstOccurrenceOf ("   ", false, false).trim()
                               : juce::String();
    };
    host.pinPlace = [safe] (const std::string& id) { // (round 190zc-W, C-customize e8394c)
        if (safe == nullptr)
            return juce::String();
        const auto item = safe->resolvePaletteEntry (id);
        if (item.run == nullptr)
            return juce::String();
        auto place = lynx::utf8text::toJuce (item.entry.where);
        if (item.entry.kind == actionsearch::Kind::extra)
            return tr ("LYNX extras") + (place.isNotEmpty() ? " > " + place : juce::String());
        if (place.isEmpty())
            return item.entry.kind == actionsearch::Kind::setting ? tr ("Settings") : tr ("Everywhere");
        return place;
    };
    host.renamePin = [safe] (int i) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->toolbarLayout.pins.size()))
            return;
        askText (*safe, tr ("Rename the pinned action"), lynx::utf8text::toJuce (safe->toolbarLayout.pins[(std::size_t) i].name), [safe, i] (const juce::String& name) {
            if (safe == nullptr || ! juce::isPositiveAndBelow (i, (int) safe->toolbarLayout.pins.size()))
                return;
            auto layout = safe->toolbarLayout;
            layout.pins[(std::size_t) i].name = name.toStdString();
            layout.pins[(std::size_t) i].renamed = true;
            safe->setToolbarLayout (layout);
        });
    };
    host.headerChanged = [safe] {
        if (safe == nullptr)
            return;
        safe->playlist.trackHeaderLayoutChanged();
        safe->saveUiSettings();
    };
    host.extraOn = [safe] (const char* id) { return safe != nullptr && lynxExtraOn (safe->engine, safe->settingsHooks(), id); };
    host.setExtra = [safe] (const char* id, bool on) {
        if (safe != nullptr)
            setLynxExtra (safe->engine, safe->settingsHooks(), id, on, true);
    };
    // round 190tr (#300): Customize › Menus
    host.menus.buildMenu = [safe] (const std::string& id) { return safe != nullptr ? safe->menuForCustomize (id) : juce::PopupMenu(); };
    host.menus.changed = [safe] {
        if (safe != nullptr)
            safe->menuItemsChanged();
    };
    return host;
}

void MainComponent::showCustomize (int tab)
{
    if (customizeDialog != nullptr)
    {
        customizeDialog->showTab (tab);
        if (auto* w = customizeDialog->findParentComponentOfClass<juce::DocumentWindow>())
            w->toFront (true);
        return;
    }
    auto panel = std::make_unique<toolbar::CustomizePanel> (customizeHost(), tab);
    customizeDialog = panel.get();
    // issue #413 (round 190vm, yannikthegenius): a normal window, not a modal one. Modal, it kept the keys and the mouse from
    // the main window: its "Add..." opened the command palette there, where nothing could be picked, and the Browser and the
    // track headers could not be used while it was open. A tool window stays above the main window, closes with its button
    // or Esc, and leaves the main window working.
    openToolWindow (fitContentToScreen (std::move (panel)), tr ("Customize"), "customize");
}

void MainComponent::mouseDown (const juce::MouseEvent& e)
{
    // a right-click on the toolbar's background (between the panels): show / hide groups, icon size, customize
    if (e.mods.isPopupMenu() && e.y < toolbarHeight)
        showToolbarMenu();
}

juce::Rectangle<int> MainComponent::getToolStripAreaForSnapshot (bool playlistStrip)
{
    auto& editor = playlistStrip ? (juce::Component&) playlist : (juce::Component&) pianoRoll;
    if (! editor.isVisible() || editor.getParentComponent() == nullptr || ! isParentOf (&editor))
        return {};
    const auto area = getLocalArea (&editor, editor.getLocalBounds());
    return area.withHeight (40).withWidth (juce::jmin (area.getWidth(), 900)).getIntersection (getLocalBounds());
}

// --- keys --------------------------------------------------------------------------------------

// Issue #533 (round 191j): whether an open menu hands this key on (core/InputExtras.h menuKeyLeaves): a key with Ctrl / Cmd /
// Alt or a function key that runs something here — an action of the key map in the focused panel (or the user's own key),
// or a key the system keeps for LYNX's own action (Alt+F4: File › Exit)
bool MainComponent::menuKeyLeaves (const juce::KeyPress& key) const
{
    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();
    const auto functionKey = code >= juce::KeyPress::F1Key && code <= juce::KeyPress::F24Key;
    if (! inputextras::menuKeyLeaves (mods.isCtrlDown(), mods.isCommandDown(), mods.isAltDown(), functionKey, true, inputextras::menuShortcuts))
        return false;
    const auto chord = chordFromKeyPress (key);
    std::string osAction;
    if (oskeysui::route (key, keyMap, &osAction) == oskeysui::Route::toAction)
        return true;
    return ! keyMap.findUserBound (chord, focusContext(), false).empty() || ! keyMap.find (chord, focusContext(), false).empty()
        || ! keyMap.find (chord, keys::Context::global, false).empty();
}

keys::Context MainComponent::focusContext() const
{
    if (pianoRollKeysHere()) // (round 183a: docked in the Clip-launch workflow's detail view)
        return keys::Context::pianoRoll;
    switch (workspace.getFocused())
    {
        case Panel::playlist: return keys::Context::playlist;
        case Panel::channelRack: return keys::Context::channelRack;
        case Panel::pianoRoll: return keys::Context::pianoRoll;
        case Panel::mixer: return keys::Context::mixer;
        case Panel::browser: return keys::Context::browser;
    }
    return keys::Context::global;
}

void MainComponent::dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&)
{
    // a drop on a window above this one (the Sampler's waveform, a plugin...) lands there, not on the panel under it
    matchWindowOrderToScreen();
}

bool MainComponent::shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails& details, juce::StringArray& files,
                                                          bool& canMoveFiles)
{
    return externaldrag::shouldDropFiles (details, &engine.getSong(), files, canMoveFiles);
}

std::function<void (const juce::KeyPress&)> MainComponent::keySeenForCheck;
std::function<void()> MainComponent::exitForCheck;

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    workInput.lastMs = juce::Time::getMillisecondCounterHiRes(); // (issue #498: a key is work too)
    pressedKey = key.getKeyCode(); // (issue #296)
    if (keySeenForCheck != nullptr) // (round 190sj: --keyroute190sjtest reports the keys that arrive)
        keySeenForCheck (key);
    // issue #378 (round 190uk): a key the system keeps (core/OsKeys.h: Windows' Alt+Space, GNOME's Alt+F7, macOS's ⌘H...)
    // goes back to it before the typing keyboard, a panel or the key map can take it; Alt+F4 (and macOS's ⌘,) run LYNX's
    // action for the system's job (File › Exit with its save question, Settings). A key the user bound himself stays his.
    {
        std::string osAction;
        switch (oskeysui::route (key, keyMap, &osAction))
        {
            case oskeysui::Route::toSystem: return false;
            case oskeysui::Route::toAction: return runAction (osAction);
            case oskeysui::Route::normal: break;
        }
    }
    // round 190yv (K-a11yKeyboard 4d044a): Shift+F10 / the Menu key open the focused object's context menu (a key the user
    // bound himself stays his)
    if (ui::isMenuKey (key) && ! keyMap.userBinds (chordFromKeyPress (key)) && ui::menukey::openForFocused (menuKeyPanel()))
        return true;
    // round 190zb (sub-round a, LYNX extra "stepEdit.lengthKeys", Logic's step input): Number pad 0-7 set the step edit length
    if (stepedit::lengthKeysOn && engine.isStepEdit() && ! engine.getTransport().playing.load() && ! key.getModifiers().isAnyModifierKeyDown())
        for (int d = 0; d <= 7; ++d)
            if (key.getKeyCode() == juce::KeyPress::numberPad0 + d && stepedit::lengthKey (d))
            {
                hintBar.setHint ({ d == 0 ? tr (stepedit::lengthHintKey (d)) : tr (stepedit::lengthHintKey (d), { juce::String (stepedit::lengthNameOfDigit (d)) }), {}, false, false });
                return true;
            }
    // issue #387 (round 190ur): Esc with the command palette up closes it, also when the main window has the keys (a click
    // took them from the palette's text box), before any other Esc
    if (key.isKeyCode (juce::KeyPress::escapeKey) && ! key.getModifiers().isAnyModifierKeyDown() && actionSearch != nullptr && actionSearch->isVisible())
        return actionSearch->keyPressed (key);
    // round 190rx: Esc ends "Quick link: move a knob..." (before 0.1.35 "Link to MIDI controller") when no controller moved (with none connected it
    // waited for ever, the hint bar held on its message); first, so no other Esc (focus give-back, close the panel)
    // takes it
    if (key.isKeyCode (juce::KeyPress::escapeKey) && ! key.getModifiers().isAnyModifierKeyDown() && engine.isLearningMidi())
    {
        engine.learnMidiController ({}); // (an empty target: learning ends, nothing is linked)
        return true;
    }
    // issue #247, reopened (round 190ri): letters typed while a text field just lost the keyboard go back into it
    if (ui::keyfocus::typeIntoFieldJustLeft (key))
        return true;
    const workflowextras::TempToolHold::Scope toolKey (workflowextras::tempTools(), key.getKeyCode()); // round 190iu (issue #191.1)
    if (mapKeyPressed (key)) // round 190ef: the map modes' keys and the key mappings (Clip-launch layout only)
        return true;
    // round 190fo: while the Simple dock shows a Sampler track's pads, V B N M / F G H J / R T Y U / 4 5 6 7 play them
    if (simpleWorkflow != nullptr && ! key.getModifiers().isAnyModifierKeyDown())
        if (const auto padChannel = simpleWorkflow->padChannelForKey (key.getKeyCode()); padChannel >= 0)
        {
            if (! heldKeys.hasTag (key.getKeyCode()))
                heldKeys.press (padChannel, simplepads::padKey, 0.8f, key.getKeyCode());
            return true;
        }
    const auto chord = chordFromKeyPress (key);

    // round 190so: keys of the focused Playlist that come before the typing piano and the key map
    if (workspace.getFocused() == Panel::playlist && workspace.isPanelVisible (Panel::playlist) && ! pianoRollKeysHere()
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
    {
        // issue #312 (LYNX extra, off): plain 1-9 jump to time marker N while the typing keyboard is off (REAPER)
        if (markerjump::numberKeys)
            if (const auto n = markerjump::numberOfKey (chord.key, chord.mods != 0, typingPiano); n > 0)
                return runAction ("playlist.jumpMarker" + std::to_string (n));
        // FL 2026: 7 / 8 / 9 pitch and reverse the selected clips with the typing keyboard on too (KeyMap beforePiano)
        if (typingPiano)
            if (const auto first = keyMap.findBeforePiano (chord, focusContext()); ! first.empty() && runAction (first))
                return true;
    }

    // round 190yl: in the Clip-launch layout the typing keyboard is Live's Computer MIDI Keyboard (core/LiveKeys.h): Z / X
    // its octave, C / V its velocity; B, M, N... stay Live's shortcuts
    if (liveTypingActive() && isPlainKey (chord))
        if (const auto lk = livekeys::liveTypingKey (key.getKeyCode()); lk.octaveStep != 0 || lk.velocityStep != 0)
        {
            if (lk.octaveStep != 0)
                liveTypingOctave = juce::jlimit (livekeys::liveTypingOctaveMin, livekeys::liveTypingOctaveMax, liveTypingOctave + lk.octaveStep);
            else
                liveTypingVelocity = juce::jlimit (1, 127, liveTypingVelocity + lk.velocityStep * livekeys::liveTypingVelocityStep);
            hintBar.setHint ({ lk.octaveStep != 0 ? tr ("Computer MIDI Keyboard: the A key plays C{0}", { juce::String (3 + liveTypingOctave) })
                                                  : tr ("Computer MIDI Keyboard: velocity {0}", { juce::String (liveTypingVelocity) }),
                               {}, false, false });
            return true;
        }

    // round 190yw (LYNX extra "typing.velocityKeys", audit F-typingKeyboard; Live's computer keyboard): with the typing
    // keyboard on, plain C / V lower / raise the typed notes' velocity by 20 instead of playing their notes
    if (typingPiano && inputextras::velocityKeys && chord.mods == 0)
    {
        auto upper = key.getKeyCode();
        if (upper >= 'a' && upper <= 'z')
            upper -= 'a' - 'A';
        if (const auto step = inputextras::velocityKeyStep (upper); step != 0)
        {
            typingVelocity = inputextras::stepTypingVelocity (typingVelocity, step);
            ui::postHint ({ tr ("Typing keyboard velocity: {0}", { juce::String (typingVelocity) }), {}, false, false }, 2000);
            return true;
        }
    }

    // 1. the typing piano: the keys its layout takes (notes, FL's LOCK) win over the shortcuts; FL's FREE keys don't
    const auto typed = typingKey (key);
    if (typed.taken)
    {
        const auto code = key.getKeyCode();
        if (! heldKeys.hasTag (code) && typingLaunches.count (code) == 0) // key repeat: the notes are already sounding
        {
            // FL sends the typing keyboard's notes as MIDI channel 1 (FUN_011828c0 -> FUN_01181620 channel 0): with
            // "MIDI channel used for playlist live mode" = 1 and Performance mode on, they launch the Playlist's clips
            // (what "Layout Performance mode" is for), else they play the selected channels
            if (engine.typingNotesLaunchClips())
            {
                for (auto note : typed.notes)
                    if (perf::Command c; typingPerformance.note (note, true, c))
                        engine.performanceCommand (c);
                typingLaunches[code] = typed.notes;
            }
            else
            {
                // round 190ds: Scale keys / Chord pad / Lock to key (core/ScaleKeys.h): the white keys play the project
                // key's degrees or chords; nothing changes in Keys mode without the lock, or with no project key
                auto notes = typed.notes;
                const auto& mode = scalekeys::current();
                if (mode.mode != scalekeys::Mode::keys || mode.lockToKey)
                {
                    const auto zRow = keys::typingPianoKey ('Z', typingOctave, 0, 0).notes; // (FL's own layout: Z = C)
                    const auto baseC = liveTypingActive() ? livekeys::liveTypingBaseNote + 12 * liveTypingOctave // (round 190yl: Live's A key)
                                                          : zRow.empty() ? 60 : zRow.front();
                    std::vector<int> mapped;
                    for (auto note : typed.notes)
                        for (auto n : scalekeys::typedNotes (engine.getSong(), mode, mode.mode == scalekeys::Mode::keys ? note : note - typingRoot, baseC))
                            if (std::find (mapped.begin(), mapped.end(), n) == mapped.end())
                                mapped.push_back (n);
                    notes = std::move (mapped);
                }
                const auto velocity = liveTypingActive() ? (float) liveTypingVelocity / 127.0f : 0.8f; // (round 190yl: Live's C / V)
                for (auto c : engine.getSelectedChannels())
                    for (auto note : notes) // (a chord layout's key plays several)
                        heldKeys.press (c, note, ! liveTypingActive() && inputextras::velocityKeys ? (float) typingVelocity / 127.0f : velocity, code); // (round 190yw: typing.velocityKeys outside Live's keyboard)
            }
        }
        return true;
    }
    const auto pianoKeys = typingPiano && ! isPlainKey (chord); // (a FREE plain key is a shortcut as with the piano off)

    // issue #218 (round 190ng): Esc gives the keys back when a drop-down or button holds them (ui/KeyFocus.h)
    if (key.isKeyCode (juce::KeyPress::escapeKey) && ! key.getModifiers().isAnyModifierKeyDown() && ui::keyfocus::releaseOnEscape (*this))
        return true;

    // round 190ce: Esc ends hot-swap (the reference's key for it) before it means anything else
    if (key.isKeyCode (juce::KeyPress::escapeKey) && ! key.getModifiers().isAnyModifierKeyDown() && browser.isHotSwapping())
    {
        browser.endHotSwap();
        return true;
    }

    // 2. a key the user gave an action himself (Options › Shortcuts) wins over the panels' built-in keys
    // (issue #12: Metronome on 'C' did nothing while the Playlist, whose Knife is 'C', had the focus)
    if (const auto own = keyMap.findUserBound (chord, focusContext(), pianoKeys); ! own.empty() && runAction (own))
        return true;

    // round 190ih: Live's keys in the Clip-launch layout (core/LiveKeys.h); in the other layouts none is taken
    if (const auto live = livekeys::commandFor (chord, layoutStyle); live != livekeys::Command::none
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr && runLiveKey (live))
        return true;

    // round 190ef: B is the reference's Draw Mode switch in the Clip-launch layout (core/SessionKeys.h); in the other
    // layouts it stays the Playlist's and Piano roll's brush tool
    if (key.getKeyCode() == 'B' || key.getKeyCode() == 'b')
        if (isPlainKey (chord) && sessionkeys::defaultKeyActs (sessionkeys::Command::drawMode)
            && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
        {
            drawmode::toggle();
            return true;
        }

    // (round 190iv's Tab = Session ↔ Arrangement is round 190ih's livekeys::Command::toggleView above, which answers first
    // in the Clip-launch layout; its setClipGridView refreshes 190iv's view selector. One handler kept: rollup 0.1.30)

    // 3. the focused panel's own keys
    const auto focused = workspace.getFocused();
    const auto panelShown = workspace.isPanelVisible (focused);

    if (((panelShown && focused == Panel::pianoRoll) || pianoRollKeysHere()) && pianoRoll.handleKey (key))
        return true;

    if (panelShown && focused == Panel::playlist && ! pianoRollKeysHere() && playlist.handleKey (key))
        return true;

    // issue #195, LYNX extra (off by default): REAPER's W = Home, where nothing above took the key (the typing keyboard
    // and the user's own keys come first; core/TransportEdit.h)
    if (transportedit::wKeyGoesToStart (transportedit::wGoesToStart(), key.getKeyCode(), key.getModifiers().isAnyModifierKeyDown(), false,
                                        dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
        && runAction ("transport.toStart"))
        return true;

    // 4. the key map
    if (const auto action = keyMap.find (chord, focusContext(), pianoKeys); ! action.empty() && runAction (action))
        return true;

    // FL: with the typing keyboard on, Alt + a tool's letter picks the tool (round 190ri)
    if (const auto tool = keyMap.findToolWithAlt (chord, focusContext(), typingPiano); ! tool.empty() && runAction (tool))
        return true;

    // round 191u (round 3, item c4): a Live key nothing above took, in the Pattern / Simple layout, counts as a Live signal
    // (it is not used: it goes on as before)
    if (layoutStyle != layoutstyle::Style::clipLaunch
        && onboarding::isLiveSignalKey (key.getKeyCode(), key.getModifiers().isCtrlDown(), key.getModifiers().isAltDown(), key.getModifiers().isShiftDown()))
        noteLiveSignal (false);

    // #228 (round 190nq, LYNX extra): "?" (on any keyboard layout) that nothing above used — the Clip-launch Info View
    // keeps it in Live's look — opens the action search
    if (key.getTextCharacter() == '?' && ! key.getModifiers().isCommandDown() && ! key.getModifiers().isAltDown()
        && dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) == nullptr)
    {
        showActionSearch();
        return true;
    }

    // issue #217 (round 190ng): Esc that nothing above used closes the focused panel, as FL 2026 (core/EscClose.h)
    if (key.isKeyCode (juce::KeyPress::escapeKey) && ! key.getModifiers().isAnyModifierKeyDown() && focused != Panel::browser
        && escclose::closesPanel (escclose::enabled(), layoutStyle == layoutstyle::Style::pattern, panelShown))
    {
        workspace.hide (focused);
        refreshPanelButtons();
        return true;
    }

    // 5. issue #182: in the Browser, a typed character no key above took jumps to the row that starts with it (the
    // typing piano, FL's L / R and the hot-swap Q keep their keys)
    return panelShown && focused == Panel::browser && browser.typeToJump (key);
}

bool MainComponent::runLiveKey (livekeys::Command command)
{
    using C = livekeys::Command;
    switch (command)
    {
        case C::toggleView: // Session ↔ Arrangement (from "Both": the Session view)
            if (clipGridView == nullptr)
                return false;
            setClipGridView (shownGridView == PlaylistArea::GridView::grid ? PlaylistArea::GridView::song : PlaylistArea::GridView::grid);
            return true;
        case C::metronome: return runAction ("transport.metronome");
        case C::arrangementRecord: return runAction ("transport.record");
        case C::sessionRecord:
            if (clipGridView == nullptr)
                return false;
            engine.toggleSessionRecord (clipGridSelection (*clipGridView).second);
            return true;
        case C::backToArrangement:
            engine.launcherCommand ({ launcher::Command::Type::backToArrangement });
            return true;
        case C::computerKeyboard: return runAction ("view.typingPiano");
        case C::browser: return runAction ("panel.browser");
        case C::follow: return runAction ("playlist.follow");
        case C::consolidate: return runAction ("tools.consolidateSelection");
        case C::overview: // round 190zp-B (audit be0689): Live's View › Overview, the Session's strip of the Arrangement
            if (clipGridView == nullptr)
                return false;
            clipGridOverviewShown() = ! clipGridOverviewShown();
            playlistArea.resized();
            saveUiSettings();
            return true;
        case C::optimizeHeight: // round 190vt (QW-L2): the Arrangement's (Playlist's) tracks fill the view; again: back
            if ((clipGridView != nullptr && shownGridView == PlaylistArea::GridView::grid) || ! workspace.isPanelVisible (Panel::playlist)
                || workspace.getFocused() != Panel::playlist)
                return false;
            playlist.optimizeArrangementHeight();
            return true;
        case C::optimizeWidth: // round 190yv (audit 611380): the whole song fills the Arrangement's width; again: back
            if ((clipGridView != nullptr && shownGridView == PlaylistArea::GridView::grid) || ! workspace.isPanelVisible (Panel::playlist)
                || workspace.getFocused() != Panel::playlist)
                return false;
            playlist.optimizeArrangementWidth();
            return true;
        case C::duplicate: // (issue #412, round 190vm: Live's Ctrl+D, on the focused Playlist's selected clips only)
            if (workspace.getFocused() != Panel::playlist || ! workspace.isPanelVisible (Panel::playlist) || pianoRollKeysHere()
                || playlist.clipSelectionForTests().empty())
                return false;
            return playlist.runAction ("playlist.duplicate");
        // round 190yl (190vp OWNER-Q 5, owner decision D6): Live's Navigate keys, Alt+0 … Alt+7 (core/LiveKeys.h)
        case C::focusControlBar:
            playButton.setWantsKeyboardFocus (true); // (Space / Enter press it, Tab goes on along the bar)
            playButton.grabKeyboardFocus();
            return true;
        case C::focusSession:
            if (clipGridView == nullptr)
                return false;
            if (shownGridView == PlaylistArea::GridView::song)
                setClipGridView (PlaylistArea::GridView::grid);
            clipGridView->grabKeyboardFocus();
            return true;
        case C::focusArrangement:
            if (clipGridView != nullptr && shownGridView == PlaylistArea::GridView::grid)
                setClipGridView (PlaylistArea::GridView::song);
            showPanel (Panel::playlist);
            playlist.grabKeyboardFocus();
            return true;
        case C::focusClipView:
        case C::focusDeviceView:
            if (detailView == nullptr)
                return false;
            if (! DetailView::shownSetting)
                runAction ("view.detailToggle");
            detailView->setPage (command == C::focusClipView ? DetailView::Page::clip : DetailView::Page::devices);
            detailView->setWantsKeyboardFocus (true);
            detailView->grabKeyboardFocus();
            return true;
        case C::focusBrowser:
            if (! workspace.isPanelVisible (Panel::browser))
                showPanel (Panel::browser);
            browser.grabKeyboardFocus();
            return true;
        case C::focusGroovePool:
            if (clipGridView == nullptr)
                return false;
            if (! clipGridGroovePoolShown (*clipGridView))
                setClipGridGroovePoolShown (*clipGridView, true);
            if (shownGridView == PlaylistArea::GridView::song)
                setClipGridView (PlaylistArea::GridView::grid);
            return true;
        case C::focusHelp: return runAction ("help.toolsGuide"); // (LYNX's Help View: every window and tool, with Show me)
        case C::insertAudioTrack:
        case C::insertMidiTrack:
            if (clipGridView == nullptr)
                return false;
            clipGridInsertTrack (*clipGridView, command == C::insertMidiTrack);
            return true;
        case C::continuePlay: // Live: playback goes on from the point where it stopped (not from where it started)
            if (engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn())
                return true;
            if (stoppedAtTicks >= 0.0)
                engine.seek (stoppedAtTicks);
            notePlayStart (true);
            transportPaused = false;
            engine.startPlayback();
            return true;
        case C::none: break;
    }
    return false;
}

bool MainComponent::isPlainKey (const keys::Chord& chord) noexcept
{
    return (chord.mods & (keys::ctrl | keys::alt | keys::shift)) == 0;
}

bool MainComponent::liveTypingActive() const noexcept
{
    return typingPiano && layoutStyle == layoutstyle::Style::clipLaunch && typingLayout == keys::typingpiano::pianoLayout();
}

keys::TypingKey MainComponent::typingKey (const juce::KeyPress& key) const
{
    if (! typingPiano || ! isPlainKey (chordFromKeyPress (key)))
        return {};
    if (liveTypingActive()) // round 190yl: Live's Computer MIDI Keyboard in the Clip-launch layout (core/LiveKeys.h)
    {
        const auto lk = livekeys::liveTypingKey (key.getKeyCode());
        keys::TypingKey out;
        if (const auto n = livekeys::liveTypingBaseNote + 12 * liveTypingOctave + lk.semitone + typingRoot; lk.semitone >= 0 && n >= 0 && n <= 127)
            out.notes.push_back (n);
        out.taken = lk.semitone >= 0;
        return out;
    }
    // the key's place (FL's table goes by scan code): a German keyboard's Y, left of X, is the Z row's first key
    const auto place = keys::typingpiano::physicalKey (key.getKeyCode(), [] (int code) { return scanCodeOfKeyCode (code); });
    return keys::typingPianoKey (keys::letterOfKeyCode (place), typingOctave, typingRoot, typingLayout);
}

// Whether a held key (a key press's code) is still down. Round 190yb (Discord: a typing-keyboard key stayed stuck): on
// Linux JUCE keeps its own table of the keys its windows saw go down and up, so a key let go while the keyboard focus
// was in a plugin's own view (another X client: its key-up never reaches LYNX) stayed down, its note sounding, until
// that key was pressed and let go in LYNX again. There the X server's own key map is asked (the state of the physical
// keys, whatever window had them). Windows asks the system's key state already (GetAsyncKeyState).
static bool keyDownNow (int keyCode)
{
   #if JUCE_LINUX
    struct X11
    {
        void* lib = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
        using OpenDisplay = void* (*) (const char*);
        using QueryKeymap = int (*) (void*, char[32]);
        using KeysymToKeycode = unsigned char (*) (void*, unsigned long);
        QueryKeymap query = lib != nullptr ? (QueryKeymap) dlsym (lib, "XQueryKeymap") : nullptr;
        KeysymToKeycode toKeycode = lib != nullptr ? (KeysymToKeycode) dlsym (lib, "XKeysymToKeycode") : nullptr;
        void* display = lib != nullptr && query != nullptr && toKeycode != nullptr && dlsym (lib, "XOpenDisplay") != nullptr
                            ? ((OpenDisplay) dlsym (lib, "XOpenDisplay")) (nullptr) : nullptr;
    };
    static X11 x; // (a connection of its own, message thread only)
    if (x.display != nullptr)
    {
        // the key symbol as JUCE's own isKeyCurrentlyDown makes it (juce_XWindowSystem_linux.cpp)
        unsigned long keysym = (unsigned long) keyCode;
        if ((keyCode & 0x10000000) != 0) // (JUCE's Linux extendedKeyModifier)
            keysym = 0xff00 | (unsigned long) (keyCode & 0xff);
        else if (keysym == 0x09 || keysym == 0x0d || keysym == 0x1b || keysym == 0x08)
            keysym |= 0xff00;
        if (const auto code = x.toKeycode (x.display, keysym); code != 0)
        {
            char keys[32] = {};
            x.query (x.display, keys);
            return (keys[code >> 3] & (1 << (code & 7))) != 0;
        }
    }
   #endif
    return juce::KeyPress::isKeyCurrentlyDown (keyCode);
}

void MainComponent::releaseTypingLaunches (bool all)
{
    for (auto it = typingLaunches.begin(); it != typingLaunches.end();)
        if (all || ! keyDownNow (it->first))
        {
            for (auto note : it->second)
                if (perf::Command c; typingPerformance.note (note, false, c))
                    engine.performanceCommand (c);
            it = typingLaunches.erase (it);
        }
        else
            ++it;
}

// ui/WindowOwner.cpp (round 190ra): the system's keyboard focus is in a hosted plugin's own view in a plugin window, docked
// or detached (Windows; false elsewhere)
bool systemFocusInPluginView();

bool MainComponent::keyFromSecondaryWindow (const juce::KeyPress& key)
{
    // Issue #179: while a modal dialog is open (Rename pattern, Export, a question...) LYNX is blocked as FL is: the keys the
    // dialog leaves unused don't run the main window's shortcuts. F4 in "Rename pattern" opened one more rename window on
    // every press (FL's dialog takes the key and nothing happens).
    if (modalDialogOpen())
        return false;
    // issue #378 (round 190uk): the system's keys go back to it; Alt+F4 closes this window (the system's way), not LYNX
    {
        std::string osAction;
        switch (oskeysui::route (key, keyMap, &osAction))
        {
            case oskeysui::Route::toSystem: return false;
            case oskeysui::Route::toAction: return osAction != "file.exit" && runAction (osAction);
            case oskeysui::Route::normal: break;
        }
    }
    if (ui::keyfocus::typeIntoFieldJustLeft (key)) // (issue #247, round 190ri: the Settings window's search box)
        return true;
    // (round 165q / issue #12) a text field keeps its typing keys; the rest runs the global actions. Hotfix 0.1.31.2
    // (round 190ra; 10.net): a key a docked plugin left unused comes here (a detached one's goes to keyFromPluginView), and
    // JUCE may still hold a text field of the main window as focused (the Browser's search, a name box) while the system's
    // focus is in the plugin: that is the plugin's key, not typing into the field; the typing keyboard went silent.
    const auto typingIntoText = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr
                                && ! systemFocusInPluginView();
    const auto chord = chordFromKeyPress (key);
    // issue #117: the typing piano plays from Sytrus's window (any LYNX window) too; its release is polled (timer)
    if (keys::KeyMap::secondaryWindowPlaysNote (typingKey (key).taken, typingIntoText))
        return keyPressed (key);
    const auto action = keyMap.findFromSecondaryWindow (chord, typingIntoText, typingPiano && (! isPlainKey (chord) || typingKey (key).taken));
    return ! action.empty() && runAction (action);
}

bool MainComponent::keyFromPluginView (const juce::KeyPress& key, bool optionOn)
{
    // the typing piano as over the main window (its release is polled, MainComponent::keyStateChanged). With the
    // plugin's "Typing keyboard priority" off (LYNX first) the shortcuts run too; keys that do nothing here stay the plugin's.
    if (typingKey (key).taken)
        return keyPressed (key);
    return optionOn && keyFromSecondaryWindow (key);
}

// #228 (round 190nq): the action search over the main window ("?"); Enter runs the action as its keys would.
// Round 190on (research190oe P2): the command palette (Ctrl+Shift+Y, "?" and the toolbar's magnifier) — the same box
// with the main menus' items, the LYNX extras' switches, the Settings pages and the recent projects too. Built on every
// open (menus show what can run now; nothing is kept while the box is closed).
// round 190zg-b (K-a11yKeyboard 8571de): each shown panel's context menu for its selection (ui::ContextMenuTarget::
// contextMenuForPalette) under "<panel> > <what>"
void MainComponent::addContextMenusToPalette (std::vector<PaletteItem>& items)
{
    const std::pair<ui::ContextMenuTarget*, const char*> targets[] = { { &rack, TR_NOOP ("Channel Rack") }, { &playlist, TR_NOOP ("Playlist") },
                                                                       { &pianoRoll, TR_NOOP ("Piano Roll") }, { &mixer, TR_NOOP ("Mixer") },
                                                                       { &browser, TR_NOOP ("Browser") } };
    for (const auto& [target, name] : targets)
    {
        // (shown in this window: it and every parent up to here visible; isShowing() also needs the window on screen)
        auto* component = dynamic_cast<juce::Component*> (target);
        auto shown = component != nullptr && isParentOf (component);
        for (auto* c = component; shown && c != nullptr && c != this; c = c->getParentComponent())
            shown = c->isVisible();
        if (! shown)
            continue;
        juce::String title;
        const auto menu = target->contextMenuForPalette (title);
        if (menu.getNumItems() > 0)
        {
            const auto from = items.size();
            const auto base = tr (name) + " > " + (title.isEmpty() ? tr ("Selection") : title);
            addMenuItems (items, menu, base); // (apart from the panel menu's own rows)
            // (the channel's name: "Channel: Kick" -> "Kick")
            const auto prefix = tr ("Channel: {0}", { juce::String() });
            nameContextPluginRows (items, from, base, title.startsWith (prefix) ? title.substring (prefix.length()) : title);
        }
        std::vector<std::pair<juce::String, juce::PopupMenu>> more; // round 190zp-c: the panel's other menus for the selection
        target->moreContextMenusForPalette (more);
        for (const auto& [moreTitle, moreMenu] : more)
            if (moreMenu.getNumItems() > 0)
            {
                const auto from = items.size();
                addMenuItems (items, moreMenu, tr (name) + " > " + moreTitle);
                nameContextPluginRows (items, from, tr (name) + " > " + moreTitle, moreTitle);
            }
    }
}

int MainComponent::memoIdealWidth (IdealWidthMemo& memo, const IconButton& button, const juce::String& text, int height)
{
    const auto fontHeight = theme::font (theme::type::body).getHeight();
    if (memo.height != height || memo.fontHeight != fontHeight || memo.text != text)
        memo = { text, height, button.getIdealWidth (height), fontHeight };
    return memo.width;
}

// round 191u (palette review): a plugin picked from a context menu's Insert or Replace (its LYNX SHARE group, its
// categories, its Recent list) reads as what it does: "Insert Helix before Kick", "Replace Kick with Helix", with the
// menu's path as its place. The same action listed twice (LYNX SHARE and its category, or Recent) stays once.
void MainComponent::nameContextPluginRows (std::vector<PaletteItem>& items, std::size_t from, const juce::String& base, const juce::String& subject)
{
    // (plain std::string work: this runs at every opening, over every plugin row of Insert and Replace)
    const auto plain = [] (std::string s) { // (a menu name without its mnemonic marks)
        s.erase (std::remove_if (s.begin(), s.end(), [] (char c) { return c == '\x01' || c == '&'; }), s.end());
        return s;
    };
    const auto insertWord = plain (tr ("Insert").trim().toStdString()), replaceWord = plain (tr ("Replace").trim().toStdString());
    const auto insertForm = tr ("Insert {0} before {1}").toStdString(), replaceForm = tr ("Replace {0} with {1}").toStdString();
    const auto fill = [] (std::string form, const std::string& a, const std::string& b) {
        for (const auto& [mark, with] : { std::pair<const char*, const std::string*> { "{0}", &a }, { "{1}", &b } })
            if (const auto at = form.find (mark); at != std::string::npos)
                form.replace (at, 3, *with);
        return form;
    };
    const auto baseText = base.toStdString(), who = subject.toStdString(), prefix = baseText + " > ";
    std::set<std::string> seen;
    auto out = from;
    for (auto i = from; i < items.size(); ++i)
    {
        auto& e = items[i].entry;
        if (e.kind == actionsearch::Kind::menu && e.where.size() > prefix.size() && e.where.compare (0, prefix.size(), prefix) == 0
            && ! e.text.empty() && e.text.front() != '(' && e.text.find ("...") == std::string::npos
            && e.text.find ("\xe2\x80\xa6") == std::string::npos) // (plugins only: not Scan..., More plugins...)
        {
            const auto end = e.where.find (" > ", prefix.size());
            const auto verb = plain (e.where.substr (prefix.size(), end == std::string::npos ? std::string::npos : end - prefix.size()));
            if (verb == insertWord || verb == replaceWord)
            {
                const auto insert = verb == insertWord;
                e.text = insert ? fill (insertForm, e.text, who) : fill (replaceForm, who, e.text);
                e.english = insert ? "Insert " + e.english + " before " + who : "Replace " + who + " with " + e.english;
                e.where = baseText; // (no Entry::name: a menu row ranks after the plugin's own row and its guide row)
                if (! seen.insert (e.text).second)
                    continue; // (the same action, listed again)
            }
        }
        if (out != i)
            items[out] = std::move (items[i]);
        ++out;
    }
    items.erase (items.begin() + (std::ptrdiff_t) out, items.end());
}

std::vector<PaletteItem> MainComponent::commandPaletteItems()
{
    std::vector<PaletteItem> items;
    const juce::Component::SafePointer<MainComponent> safe (this);
    // 1. every action of the key map
    for (auto& e : actionSearchEntries (keyMap))
    {
        PaletteItem p;
        p.run = [safe, id = e.id] {
            if (id == "help.searchActions" || id == "view.commandPalette")
                return true;
            return safe != nullptr && safe->runAction (id);
        };
        p.entry = std::move (e);
        items.push_back (std::move (p));
    }
    // 2. the main menus' items (the recent projects come below, once)
    {
        const juce::ScopedValueSetter<bool> indexing (indexingMenusForPalette, true);
        const auto names = getMenuBarNames(); // (round 190xw: every menu, PATTERNS too in the Simple / Clip-launch layouts)
        for (int i = 0; i < names.size(); ++i)
        {
            const auto menu = getMenuForIndex (i, names[i]);
            addMenuItems (items, menu, names[i], tr ("Recent projects"));
        }
    }
    menuBar.getProperties().set ("lynxOneColumnMenu", false); // (getMenuForIndex set it for the View menu)
    // round 190qx (OPTIONS.md: 128 options lived only in a window's own menu): the panels' menus too, under the window's name
    {
        const juce::ScopedValueSetter<bool> indexing (indexingMenusForPalette, true);
        const std::pair<Panel, const char*> panels[] = { { Panel::playlist, TR_NOOP ("Playlist") }, { Panel::channelRack, TR_NOOP ("Channel Rack") },
                                                         { Panel::pianoRoll, TR_NOOP ("Piano Roll") }, { Panel::mixer, TR_NOOP ("Mixer") },
                                                         { Panel::browser, TR_NOOP ("Browser") } };
        for (const auto& [panel, name] : panels)
        {
            juce::PopupMenu own;
            addPanelMenuItems (panel, own);
            addMenuItems (items, own, tr (name));
        }
        // round 190zg-b (K-a11yKeyboard 8571de): the right-click menus of what is selected (the Channel rack's channel, the
        // Playlist's clip, the Piano roll's notes, the Mixer's track, the Browser's file), as Shift+F10 / the Menu key open
        // them: their items run the same code, so no context-menu entry needs the mouse
        addContextMenusToPalette (items);
    }
    // 3. the LYNX extras' switches, as Settings › LYNX extras switches them
    for (const auto& x : extras::items)
    {
        PaletteItem p;
        p.entry.kind = actionsearch::Kind::extra;
        p.entry.id = "extra:" + std::string (x.id);
        p.entry.english = std::string (x.title);
        p.entry.text = tr (std::string (x.title).c_str()).toStdString();
        p.entry.where = tr (std::string (x.section).c_str()).toStdString();
        p.entry.state = (lynxExtraOn (engine, settingsHooks(), x.id) ? tr ("on") : tr ("off")).toStdString();
        p.run = [safe, id = std::string (x.id), title = juce::String (p.entry.text)] {
            if (safe == nullptr)
                return false;
            const auto hooks = safe->settingsHooks();
            const auto on = ! lynxExtraOn (safe->engine, hooks, id);
            setLynxExtra (safe->engine, hooks, id, on, true);
            ui::postHint ({ tr ("{0}: {1}", { title, lynxExtraOn (safe->engine, hooks, id) ? tr ("on") : tr ("off") }) }, 3000);
            return true;
        };
        items.push_back (std::move (p));
    }
    addCustomActionsToPalette (items); // round 190zp-c (C-palette 3a8b63): the user's Custom actions and their window
    // 4. the Settings pages
    const std::pair<SettingsPage, const char*> pages[] = { { SettingsPage::midi, TR_NOOP ("MIDI") },       { SettingsPage::audio, TR_NOOP ("Audio") },
                                                           { SettingsPage::general, TR_NOOP ("General") }, { SettingsPage::files, TR_NOOP ("Files") },
                                                           { SettingsPage::theme, TR_NOOP ("Theme") },     { SettingsPage::project, TR_NOOP ("Project") },
                                                           { SettingsPage::info, TR_NOOP ("Info") },       { SettingsPage::link, TR_NOOP ("Ableton Link") },
                                                           { SettingsPage::extras, TR_NOOP ("LYNX extras") }
                                                          #if LYNX_DOWNLOADER
                                                           , { SettingsPage::downloader, "Downloader" } // round 190xa (its own table: ui/Downloader.h trd)
                                                          #endif
                                                         };
    for (const auto& [page, name] : pages)
    {
        PaletteItem p;
        p.entry.kind = actionsearch::Kind::setting;
        p.entry.id = "settings:" + std::string (name);
        p.entry.english = "Settings: " + std::string (name);
        p.entry.text = (tr ("Settings") + ": " + tr (name)).toStdString();
        p.run = [safe, page = (int) page] {
            if (safe != nullptr)
                safe->openSettings (page);
            return safe != nullptr;
        };
        items.push_back (std::move (p));
    }
    // 4b. round 190qx: every option of every Settings page — it opens the page with the option outlined
    for (const auto& option : settingsOptions (engine, settingsHooks()))
    {
        PaletteItem p;
        p.entry.kind = actionsearch::Kind::setting;
        p.entry.id = ("setting:" + juce::String ((int) option.page) + ":" + option.text).toStdString();
        p.entry.text = option.text.toStdString();
        p.entry.english = option.english.toStdString();
        p.entry.where = (tr ("Settings") + " > " + settingsPageName (option.page) + (option.section.isNotEmpty() ? " > " + option.section : juce::String()))
                            .toStdString(); // (the palette's menu paths use ">" too)
        p.run = [safe, page = (int) option.page, text = option.text] {
            if (safe == nullptr)
                return false;
            safe->openSettings (page);
            revealInSettings ((SettingsPage) page, text);
            return true;
        };
        items.push_back (std::move (p));
    }
    // 5. the recent projects
    for (int i = 0; i < recent.getNumFiles(); ++i)
    {
        const auto file = recent.getFile (i);
        PaletteItem p;
        p.entry.kind = actionsearch::Kind::recent;
        p.entry.id = "recent:" + file.getFullPathName().toStdString();
        p.entry.text = p.entry.english = file.getFileName().toStdString();
        p.entry.where = file.getParentDirectory().getFullPathName().toStdString();
        p.entry.enabled = file.existsAsFile();
        if (i < 10)
            p.entry.keys = shortcutText (("file.recent" + std::to_string (i + 1)).c_str()).trimCharactersAtStart ("\t").toStdString();
        p.run = [safe, file] {
            if (safe == nullptr || ! file.existsAsFile())
                return false;
            safe->confirmDiscard ([safe, file] {
                if (safe != nullptr)
                    safe->openFile (file);
            });
            return true;
        };
        items.push_back (std::move (p));
    }
    return items; // (round 191u: the plugins, guide rows, help and layouts come at the first letter typed: showActionSearch)
}

void MainComponent::showActionSearch (bool pinPick)
{
    if (actionSearch != nullptr)
    {
        if (! pinPick)
            return;
        actionSearch = nullptr; // (issue #413: Add... over an open palette starts it again in its pin mode)
    }
    const auto started = juce::Time::getMillisecondCounterHiRes();
    auto items = commandPaletteItems();
    // issue #413 (round 190vm): Customize › Pinned actions › Add...: the row picked is pinned, not run
    const auto pinRows = [safe = juce::Component::SafePointer<MainComponent> (this)] (std::vector<PaletteItem>& rows, std::size_t from) {
        for (auto i = from; i < rows.size(); ++i)
            if (auto& item = rows[i]; item.run != nullptr && item.entry.kind != actionsearch::Kind::recent)
                item.run = [safe, id = item.entry.id, name = lynx::utf8text::toJuce (item.entry.text)] {
                    if (safe != nullptr && ! safe->isPinned (id))
                        safe->pinAction (id, name);
                    return true;
                };
    };
    if (pinPick)
        pinRows (items, 0);
    actionSearch = std::make_unique<ActionSearchOverlay> (std::move (items));
    actionSearch->setComponentID ("palette"); // (round 190pg: --demo)
    // round 191u (round 2, item a1; perf): the plugins, guide rows, help and layouts, and other apps' words, at the first
    // letter typed (an empty query lists what 0.1.34 listed, so opening costs what it did)
    actionSearch->moreItems = [safe = juce::Component::SafePointer<MainComponent> (this), pinPick, pinRows] (std::vector<PaletteItem>& rows) {
        if (safe == nullptr)
            return;
        const auto from = rows.size();
        safe->addDiscoverPaletteItems (rows);
        if (pinPick)
            pinRows (rows, from);
    };
    if (! pinPick && lastPaletteQuery.isNotEmpty()) // round 190zc-W (C-palette acc5ed): the last query, selected
        actionSearch->setQuery (lastPaletteQuery);
    lastPaletteOpenMs = juce::Time::getMillisecondCounterHiRes() - started;
    actionSearch->onClose = [safe = juce::Component::SafePointer<MainComponent> (this), pinPick] {
        juce::MessageManager::callAsync ([safe, pinPick] {
            if (safe != nullptr && safe->actionSearch != nullptr)
            {
                if (! pinPick)
                    safe->lastPaletteQuery = safe->actionSearch->query();
                safe->actionSearch = nullptr;
                safe->grabKeyboardFocus();
            }
        });
    };
    // issue #351 (round 190sr): a row's right-click › "Change shortcut..." closes the palette and opens Manage shortcuts on it
    actionSearch->onChangeShortcut = [safe = juce::Component::SafePointer<MainComponent> (this)] (const std::string& id) {
        juce::MessageManager::callAsync ([safe, id] {
            if (safe == nullptr)
                return;
            safe->actionSearch = nullptr;
            safe->showShortcutManager (id);
        });
    };
    addAndMakeVisible (*actionSearch);
    actionSearch->setBounds (getLocalBounds());
    actionSearch->toFront (false);
}

std::function<bool (const std::string&)> MainComponent::actionFilterForCheck;

bool MainComponent::runAction (const std::string& id)
{
    // (round 190sj, --selftest "keysheet190sj": every key of the F1 sheet pressed; false = recorded, not run)
    if (actionFilterForCheck != nullptr && ! actionFilterForCheck (id))
        return true;
    auto is = [&id] (const char* name) { return id == name; };

    // round 190zg-b: the Audio editor's and the Tracker's own actions (their windows run them on their keys; the command
    // palette and a key the main window gets run them on the editor that has the focus, else the one used last)
    if (const auto* own = keys::findAction (id); own != nullptr && own->context == keys::Context::audioEditor)
        return audioEditorKeyAction (id);
    if (const auto* own = keys::findAction (id); own != nullptr && own->context == keys::Context::tracker)
        return trackerKeyAction (id);

    if (id == "simple.touchMode") // round 190pm (P23, LYNX extra): View › Touch mode (Simple layout)
    {
        setTouchMode (! ui::touchmode::enabled());
        return true;
    }

    if (id == "simple.projectName") // round 190oo (O-4, LYNX extra): View › Project name at the top (Simple layout)
    {
        ui::simplelook::projectNameShown() = ! ui::simplelook::projectNameShown();
        resized();
        repaint (0, 0, getWidth(), toolbarHeight);
        saveUiSettings();
        return true;
    }

    if (id.rfind ("view.detail", 0) == 0) // round 183a: Clip-launch workflow only (false: the chord falls through as before)
        return runDetailAction (id);

    // Round 190ce: the Browser's collections (the number keys on its selected row), hot-swap, the Device View's 0 key
    if (id.rfind ("browser.collection", 0) == 0 && id.size() == 19 && id.back() >= '1' && id.back() <= '7')
    {
        browser.toggleCollectionOnSelection (id.back() - '1');
        return true;
    }
    if (id == "browser.clearCollections")
    {
        browser.clearCollectionsOnSelection();
        return true;
    }
    if (id == "view.hotSwap")
    {
        // (round 190ck: the default Q only in the Ableton-style layout, core/HotSwap.h keyActsInLayout)
        if (! hotswap::keyActsInLayout (layoutStyle, keyMap.isDefault ("view.hotSwap")))
            return false;
        if (browser.isHotSwapping())
        {
            browser.endHotSwap();
            return true;
        }
        // the Device View's selected device when it shows one, else the selected channel
        auto target = detailView != nullptr ? detailView->selectedDeviceTarget() : hotswap::Target();
        if (! target.active())
            target = hotswap::targetOfChannel (engine.getSong(), engine.getSelectedChannel());
        if (! target.active())
            return false;
        toggleHotSwap (target);
        return true;
    }
    // issue #219 (round 190ng): the main snap on / off (FL's Backspace in the Playlist and the Piano roll; any key the user
    // gives "snap.toggle" from any window)
    if (id == "playlist.snapToggle" || id == "pianoRoll.snapToggle" || id == "snap.toggle")
    {
        EditorGlobals::get().toggleGrid();
        snapToggleButton.setToggleState (EditorGlobals::get().getGridOption() != grid::noneOption, juce::dontSendNotification);
        return true;
    }
    if (id == "rack.follow")
    {
        auto& g = EditorGlobals::get();
        g.setFollowingView (EditorGlobals::FollowView::channelRack, ! g.isFollowingView (EditorGlobals::FollowView::channelRack));
        rackFollowButton.setToggleState (g.isFollowingView (EditorGlobals::FollowView::channelRack), juce::dontSendNotification);
        return true;
    }
    // round 190iu (issue #191.1, FL): a tool key held down is a temporary tool; letting go returns to the one before
    const auto toolKey = [] (temptool::Editor editor, EditTool before, EditTool chosen, std::function<EditTool()> now, std::function<void (EditTool)> back) {
        auto& hold = workflowextras::tempTools();
        hold.toolKey (editor, hold.keyBeingHandled(), before, chosen, std::move (now), std::move (back));
    };
    if (id.rfind ("pianoRoll.", 0) == 0)
    {
        const auto before = pianoRoll.currentTool();
        if (pianoRoll.runKeyAction (id)) // tools, slide, channel keys
        {
            if (id.rfind ("pianoRoll.tool.", 0) == 0)
                toolKey (temptool::Editor::pianoRoll, before, pianoRoll.currentTool(), [this] { return pianoRoll.currentTool(); },
                         [this] (EditTool t) { pianoRoll.setToolForSnapshot (t); });
            return true;
        }
    }
    if (id.rfind ("playlist.tool.", 0) == 0)
    {
        const auto before = playlist.currentTool();
        if (playlist.runKeyAction (id))
        {
            toolKey (temptool::Editor::playlist, before, playlist.currentTool(), [this] { return playlist.currentTool(); },
                     [this] (EditTool t) { playlist.setToolForSnapshot (t); });
            return true;
        }
    }

    if (is ("transport.playStop")) playStop();
    else if (is ("transport.pause")) playPause();
    else if (is ("transport.playFromStart")) playFromStart();
    else if (is ("transport.toStart") || is ("playlist.toStart") || is ("pianoRoll.toStart")) moveToStart(); // (issue #195)
    else if (is ("transport.toggleMode")) toggleMode();
    else if (is ("transport.nextMarker")) engine.jumpToNextMarker (true);
    else if (id.rfind ("playlist.jumpMarker", 0) == 0 && id.size() == 20) // round 190so (issue #312): "Jump to time marker N"
    {
        const auto n = id.back() - '0';
        const auto& markers = engine.getSong().markers();
        if (const auto index = markerjump::indexOf (markers, n); index >= 0)
        {
            engine.jumpToMarker (index);
            const auto& m = markers[(std::size_t) index];
            ui::postHint ({ tr ("Time marker {0}", { juce::String (n) }), m.name.empty() ? juce::String() : lynx::utf8text::toJuce (m.name), false, false }, 1500);
        }
        else
            ui::postHint ({ tr ("No time marker {0} in this arrangement", { juce::String (n) }), {} }, 1500);
    }
    else if (is ("transport.previousMarker")) engine.jumpToNextMarker (false);
    else if (is ("view.typingPiano")) toggleTypingPiano();
    else if (is ("options.multilink")) engine.setMultilink (! engine.isMultilinkOn());
    else if (is ("view.toolbar"))
    {
        auto layout = toolbarLayout;
        layout.visible = ! layout.visible;
        setToolbarLayout (layout);
    }
    else if (is ("panel.playlist")) togglePanel (Panel::playlist);
    else if (is ("panel.channelRack")) togglePanel (Panel::channelRack);
    else if (is ("panel.pianoRoll"))
    {
        togglePanel (Panel::pianoRoll);
        if (workspace.isPanelVisible (Panel::pianoRoll))
            pianoRoll.scrollToNotes();
    }
    else if (is ("panel.browser")) togglePanel (Panel::browser);
    else if (is ("panel.mixer")) togglePanel (Panel::mixer);
    else if (is ("panel.maximisePlaylist"))
    {
        workspace.toggleMaximised (Panel::playlist);
        refreshPanelButtons();
    }
    else if (is ("pattern.next")) selectPattern (stepPattern (engine.getSong(), 1));
    else if (is ("pattern.previous")) selectPattern (stepPattern (engine.getSong(), -1));
    else if (is ("pattern.nextEmpty")) nextEmptyPattern();
    else if (is ("pattern.firstEmpty")) { engine.editSong ([] (Song& s) { gotoFirstEmptyPattern (s); }); showRenamePattern (engine.getSong().currentPattern, tr ("First empty pattern (and name it)")); }
    else if (is ("pattern.nextEmptyNoName")) engine.editSong ([] (Song& s) { gotoNextEmptyPattern (s); });
    else if (is ("pattern.delete")) deleteCurrentPattern();
    else if (is ("pattern.rename")) showRenamePattern (engine.getSong().currentPattern);
    else if (is ("pattern.insert")) insertPatternHere();
    else if (is ("pattern.clone")) clonePatternNow();
    else if (is ("pattern.moveUp")) movePatternNow (-1);
    else if (is ("pattern.moveDown")) movePatternNow (1);
    else if (is ("pattern.openInBrowser")) // round 190vt (QW-F4): FL's Ctrl+Shift+P
    {
        showPanel (Panel::browser);
        browser.revealProjectPattern (engine.getSong().currentPattern);
    }
    else if (id.rfind ("pattern.select", 0) == 0) { if (const auto n = safenum::readInt (id.substr (14)); n.has_value() && *n >= 1) selectPattern (*n - 1); } // (round 190xd: never throws on a hand-edited key)
    else if (is ("view.pluginPicker")) togglePluginPicker();
    else if (is ("view.projectPicker")) toggleProjectPicker();
    else if (is ("panel.quickAdd"))
    {
        // FL's F8 opens the plugin picker or closes it (FLEngine 0xebf510, round 167o)
        if (auto* open = findToolWindow ("quickadd"))
            closeToolWindowOf (*open->getContentComponent());
        else
            showQuickAdd();
    }
    else if (is ("edit.history")) showHistory();
    else if (is ("tools.stopSound")) engine.stopSound();
    else if (is ("browser.search"))
    {
        showPanel (Panel::browser);
        browser.focusSearch();
    }
    else if (is ("transport.record")) toggleRecording();
    else if (is ("record.quickAudio")) quickRecordAudio();
    else if (is ("transport.metronome"))
    {
        engine.getTransport().metronome.store (! engine.getTransport().metronome.load());
        refreshModeButton();
        saveUiSettings(); // FL keeps it (ToolbarForm "MetronomeBtn", issue #152)
    }
    else if (is ("record.countIn"))
    {
        // FL's Ctrl+P (issue #152): off <-> on at the length chosen last (it was always 1 bar), kept between sessions
        auto o = engine.getRecordOptions();
        o.countInBars = countin::toggled (o.countInBars, o.countInLength);
        engine.setRecordOptions (o);
        refreshRecordOptionButtons();
        saveUiSettings();
    }
    else if (is ("record.captureMidi")) // round 170d (Ableton's Capture MIDI, Logic's Capture as Recording)
    {
        // round 190ef / 190em: in the Clip-launch layout with the clip grid on screen, the phrase goes to the ARMED track
        // (Live 12.4.16, live check 190ei; no armed track: the grid's selected track), in the selected scene's slot as a
        // new clip that is launched at once, or into the clip that track plays
        if (isClipLaunchWorkflow() && clipGridView != nullptr && clipGridView->isShowing())
        {
            auto [track, scene] = clipGridSelection (*clipGridView);
            for (int t = 0; t < launcher::maxTracks; ++t)
                if (engine.isGridTrackArmed (t))
                {
                    track = t;
                    break;
                }
            int placed = -1;
            bool into = false;
            const auto r = engine.captureMidiToSlot (track, scene, placed, into);
            if (r.notes > 0 && placed >= 0)
                ui::postHint ({ into ? tr ("Capture MIDI: {0} notes put in the playing clip", { juce::String (r.notes) })
                                     : tr ("Capture MIDI: {0} notes put in a new clip", { juce::String (r.notes) }), {}, false, false }, 4000);
            else
                ui::postHint ({ tr ("Capture MIDI: nothing to capture (play some notes first, without recording)"), {}, false, false }, 4000);
            return true;
        }
        const auto r = engine.captureMidi();
        if (r.notes > 0)
            ui::postHint ({ tr ("Capture MIDI: {0} notes put in the pattern", { juce::String (r.notes) }), {}, false, false }, 4000);
        else
            ui::postHint ({ tr ("Capture MIDI: nothing to capture (play some notes first, without recording)"), {}, false, false }, 4000);
    }
    else if (is ("record.captureAutomation")) // round 190op (P7, LYNX extra; Live 13's announced Capture Automation)
    {
        const auto r = engine.captureAutomation();
        if (r.controls > 0)
            ui::postHint ({ tr ("Capture automation: the moves of {0} control(s) written as automation", { juce::String (r.controls) }), {}, false, false }, 4000);
        else
            ui::postHint ({ tr ("Capture automation: nothing to capture (move a control while playing, without recording)"), {}, false, false }, 4000);
    }
    else if (is ("record.waitForInput"))
    {
        auto o = engine.getRecordOptions();
        o.waitForInput = ! o.waitForInput;
        engine.setRecordOptions (o);
        refreshRecordOptionButtons();
    }
    else if (is ("record.blend") || is ("record.loop") || is ("record.punch") || is ("record.punchIn") || is ("record.punchOut"))
    {
        auto o = engine.getRecordOptions();
        if (is ("record.blend"))
            o.mode = o.mode == RecordMode::overdub ? RecordMode::replace : RecordMode::overdub;
        else if (is ("record.loop"))
            o.loopRecord = ! o.loopRecord;
        else if (is ("record.punch"))
        {
            o.punchLoopRegion = ! o.punchLoopRegion;
            if (o.punchLoopRegion) // (the one switch: both ends, round 163's punch)
                o.punchIn = o.punchOut = true;
        }
        else // round 190lx (DL-61): Live's Punch-In / Punch-Out switches, each on its own
        {
            auto in = o.punchLoopRegion && o.punchIn, out = o.punchLoopRegion && o.punchOut;
            (is ("record.punchIn") ? in : out) = ! (is ("record.punchIn") ? in : out);
            o.punchLoopRegion = in || out;
            if (o.punchLoopRegion)
                o.punchIn = in, o.punchOut = out;
        }
        engine.setRecordOptions (o);
        refreshRecordOptionButtons();
        saveUiSettings();
    }
    else if (is ("record.stepEdit"))
    {
        engine.setStepEdit (! engine.isStepEdit());
        stepSeekTick = stepPrevTick = -1.0; // starts at the position shown now
        refreshRecordOptionButtons();
    }
    else if (is ("record.stepSkip") || is ("record.stepBack"))
        return stepEditKey (is ("record.stepSkip")); // (false while step edit is off or playing: the key goes on)
    else if (is ("rack.graphEditor")) rack.toggleGraphLanes();
    else if (is ("rack.pianoRollView"))
    {
        rack.setPianoRollView (! rack.isPianoRollView());
        saveUiSettings();
    }
    else if (is ("view.audioEditor")) openAudioEditorForSelection();
    else if (is ("channel.soloSelected")) rack.solo (engine.getSelectedChannel());
    else if (is ("automation.lastTweaked"))
    {
        // FL's Add › Automation for last tweaked parameter (round 143) from a key (round 190an): LYNX's own controls
        // and a hosted plugin's parameters alike (AudioEngine::noteTweaked keeps the last moved one)
        if (const auto t = engine.getLastTweaked (0))
            createAutomationClip (engine, *t);
        else
            ui::postHint ({ tr ("Automation for last tweaked parameter"), tr ("Last tweaked: none") }, 3000);
    }
    else if (is ("automation.volume") || is ("automation.pan"))
    {
        // issue #275 (round 190qr): the selected channel's volume / pan (the Mixer focused: the selected insert's), as a
        // clip (FL's Create automation clip) or, while Automation lanes is on, a lane under its track
        const auto volume = is ("automation.volume");
        AutomationTarget t;
        if (focusContext() == keys::Context::mixer)
        {
            t.kind = volume ? AutomationTargetKind::mixerVolume : AutomationTargetKind::mixerPan;
            t.index = mixer.getSelectedTrack();
        }
        else
        {
            t.kind = volume ? AutomationTargetKind::channelVolume : AutomationTargetKind::channelPan;
            t.index = engine.getSelectedChannel();
        }
        const auto& song = engine.getSong();
        const auto exists = t.index >= 0 && (focusContext() == keys::Context::mixer ? t.index < (int) song.mixer.size() : t.index < (int) song.channels.size());
        if (! exists)
            ui::postHint ({ volume ? tr ("Create volume automation for the selected channel (Mixer: the selected insert)")
                                   : tr ("Create pan automation for the selected channel (Mixer: the selected insert)"),
                            tr ("Nothing selected") }, 3000);
        else if (autolanes::shown())
            createAutomationLane (engine, t);
        else
            createAutomationClip (engine, t);
    }
    else if (is ("view.tempoTapper")) openTempoTapper (engine);
    else if (is ("view.sampleBrowser")) toggleSampleBrowser();
    else if (is ("view.notes")) toggleNotes(); // (round 190tj, issue #358)
    else if (is ("view.lyrics")) toggleLyrics(); // (round 190zc-W, C-lyrics 6c6cf2)
    else if (is ("view.pluginDatabase"))
    {
        showPanel (Panel::browser);
        browser.showPluginDatabase();
    }
    else if (is ("view.midiSettings") || is ("view.projectInfo"))
    {
        // FL's F10 / F11 (round 167o, issue #23): the same key closes Settings showing that page; on another page it
        // switches in place
        const auto page = is ("view.midiSettings") ? SettingsPage::midi : SettingsPage::info;
        const auto shown = shownSettingsPage();
        switch (keys::settingsKeyPress (shown >= 0, shown, (int) page))
        {
            case keys::SettingsKey::close: closeSettings(); break;
            case keys::SettingsKey::switchPage: switchSettingsPage (page); break;
            case keys::SettingsKey::open: openSettings ((int) page); break;
        }
    }
    else if (is ("view.settings"))
    {
        // issue #181: Ctrl+, / Cmd+, opens Settings where it was left (General at first), and closes it when open
        if (shownSettingsPage() >= 0)
            closeSettings();
        else
            openSettings (lastSettingsPage);
    }
    else if (is ("view.closeUnfocusedWindows")) closeUnfocusedWindows();
    else if (is ("view.alignChannelEditors")) alignAllChannelEditors (engine.getSelectedChannel());
    else if (is ("view.touchKeyboard")) toggleTouchKeyboard (engine);
    else if (is ("transport.fill")) // round 190pm (P19)
    {
        const auto on = ! chance::fillSwitch().load();
        chance::fillSwitch().store (on);
        ui::postHint ({ tr ("Fill: {0}", { on ? tr ("on") : tr ("off") }) }, 2000);
    }
    else if (is ("view.tracker")) // round 190nw: the tracker editor's tool window
    {
        if (isTrackerOpen())
            closeTracker();
        else
            openTracker (engine);
    }
    else if (is ("view.closePluginWindows") || is ("view.closeWindows"))
    {
        PluginWindows::closeAll();
        ParametricEqWindows::closeAll(); // every native effect / controller editor
        if (is ("view.closeWindows")) // FL's F12: the editors and tool windows too (LYNX's docked panels stay)
        {
            closeAutomationEditors();
            closeChannelSettings();
            closeAllToolWindows();
            closeHelp();
            actionSearch = nullptr; // (round 190ri: the Search palette stayed over the window)
        }
    }
    else if (is ("rack.groupSelected")) rack.groupSelected();
    else if (is ("rack.mixerSelectors")) // round 190ld (DE-26): FL's "Show mixer track selectors"
    {
        ChannelRackComponent::showMixerSelectors = ! ChannelRackComponent::showMixerSelectors;
        rack.updateSize();
        rack.resized();
        rack.repaint();
        saveUiSettings();
    }
    else if (is ("rack.zipSelected")) rack.zipSelected(); // round 190mk (DE-38)
    else if (is ("rack.unzipAll")) rack.unzipAll();
    else if (is ("rack.restretchAll")) engine.restretchAll(); // round 190mp (DE-38)
    else if (is ("rack.filterPrevious")) rack.stepFilterGroup (-1); // round 190ld (DE-37)
    else if (is ("rack.filterNext")) rack.stepFilterGroup (1);
    else if (is ("rack.rename")) // (issue #201, round 190ll)
    {
        if (const auto c = engine.getSelectedChannel(); c >= 0 && c < (int) engine.getSong().channels.size())
            rack.rename (c);
    }
    else if (is ("rack.changeIcon")) // issue #220 (round 190ng): F3, the icon picker of the selected channel
    {
        if (const auto c = engine.getSelectedChannel(); c >= 0 && c < (int) engine.getSong().channels.size())
        {
            const auto mouse = juce::Desktop::getMousePosition();
            ui::showTrackIconPicker ({ mouse.x, mouse.y, 1, 1 }, engine.getSong().channels[(std::size_t) c].icon, [this, targets = engine.getSelectedChannels(), c] (int icon) {
                engine.editSong ([targets, c, icon] (Song& s) {
                    for (const auto t : targets.empty() ? std::vector<int> { c } : targets)
                        if (t >= 0 && t < (int) s.channels.size())
                            s.channels[(std::size_t) t].icon = icon;
                });
            });
        }
    }
    else if (is ("rack.rotateLeft")) rack.rotateSelected (-1);
    else if (is ("rack.rotateRight")) rack.rotateSelected (1);
    else if (is ("browser.previous")) browser.step (-1, false);
    else if (is ("browser.next")) browser.step (1, false);
    else if (is ("browser.findNext")) browser.findMatch (1); // round 190lr (DF-97)
    else if (is ("browser.findPrevious")) browser.findMatch (-1);
    else if (is ("browser.historyBack")) browser.walkHistory (-1); // round 190lr (DF-96 / DL-102)
    else if (is ("browser.historyForward")) browser.walkHistory (1);
    else if (is ("browser.collapseAll")) browser.collapseStructure(); // round 190ta: FL's Ctrl+Up
    else if (is ("browser.reread")) browser.rereadStructure(); // issue #440 (round 190xm)
    else if (is ("browser.swapPrevious")) browser.step (-1, true);
    else if (is ("browser.swapNext")) browser.step (1, true);
    else if (is ("browser.load")) browser.loadSelected();
    else if (is ("browser.closeFolder")) browser.openFolder (false);
    else if (is ("browser.openFolder"))
    {
        // round 190ld (DL-98, Clip-launch only): Live's → previews a selected file; on a folder it opens it as before
        if (! (layoutStyle == layoutstyle::Style::clipLaunch && browser.previewSelected()))
            browser.openFolder (true);
    }
    else if (is ("browser.previewLive")) // round 190ld (DL-98): Live's Shift+Enter, Clip-launch only
    {
        if (layoutStyle != layoutstyle::Style::clipLaunch || ! browser.previewSelected())
            return false;
    }
    else if (is ("browser.rename"))
    {
        if (! browser.renameSelectedPlugin()) // not a plugin: F2's global action (rename the pattern)
            showRenamePattern (engine.getSong().currentPattern);
    }
    else if (id.rfind ("pianoRoll.", 0) == 0) return pianoRoll.runAction (id);
    else if (const auto custom = customactions::slotOf (id); custom >= 0) return runCustomAction (custom); // round 190zp-c
    else if (is ("playlist.pickerPanel")) setPickerPanelOn (! pickerPanelOn);
    else if (workflowextras::runAction (id)) return true; // round 190iu: its switches (Playlist menu)
    else if (id.rfind ("playlist.", 0) == 0) return playlist.runAction (id);
    else if (id.rfind ("mixer.", 0) == 0) return mixer.runAction (id);
    else if (is ("file.new")) newProject();
    else if (is ("file.open")) chooseFileToOpen();
    else if (is ("file.save")) save (false);
    else if (is ("file.saveAs")) save (true);
    else if (is ("file.saveNewVersion")) saveNewVersion();
    else if (is ("file.openProjectFolder")) openProjectFolder();
    else if (id.rfind ("file.recent", 0) == 0) openRecent (std::atoi (id.c_str() + 11) - 1);
    else if (is ("file.export")) exportAudio();
    else if (is ("file.exportMaster")) showMasterDialog (engine, currentFile.getParentDirectory(), projectName);
    else if (is ("file.exit")) // issue #378 (round 190uk): FL's Alt+F4, as File › Exit (the save question first)
    {
        if (exitForCheck != nullptr)
            exitForCheck();
        else if (auto* app = juce::JUCEApplicationBase::getInstance())
            app->systemRequestedQuit();
    }
    else if (is ("file.exportMp3")) exportAudio (1);
    else if (is ("file.exportWav")) exportAudio (0); // (round 190xt: FL's Ctrl+R)
    else if (is ("file.exportMidi")) exportMidiFile();
    else if (is ("tools.consolidateSelection")) consolidatePlaylistSelection (engine, playlist.getSelectedClips(), false);
    else if (is ("tools.consolidateSelectionSongStart")) consolidatePlaylistSelection (engine, playlist.getSelectedClips(), true);
    else if (is ("edit.undo")) flUndo();
    else if (is ("edit.undoBackwards")) flUndoBackwards();
    else if (is ("edit.redo")) undoRedo (true);
    else if (is ("help.searchActions") || is ("view.commandPalette")) // #228 (round 190nq); round 190on (P2)
        showActionSearch();
    else if (is ("audioEditor.nextTransient")) return audioEditorTransient (1, false); // round 190on (P8)
    else if (is ("audioEditor.prevTransient")) return audioEditorTransient (-1, false);
    else if (is ("audioEditor.extendToNextTransient")) return audioEditorTransient (1, true);
    else if (is ("audioEditor.extendToPrevTransient")) return audioEditorTransient (-1, true);
    else if (is ("help.toolsGuide")) // round 190vg
        showToolsGuide();
    else if (is ("view.startPage")) // issue #449 (round 190xm): File › Start page... as an action; again: closes it
    {
        if (isStartPageShowing())
            closeStartPage();
        else
            showStartPage();
    }
    else if (is ("view.shortcutManager")) // issue #453 (round 190xm): Options › Manage shortcuts... as an action; again: closes it
    {
        if (! closeToolWindow ("shortcuts"))
            showShortcutManager();
    }
    else if (is ("view.pinPageNext") || is ("view.pinPagePrevious")) // issue #458 (round 190xm)
        stepPinPage (is ("view.pinPageNext") ? 1 : -1);
    else if (is ("tools.analyseSample")) // round 190vj
        openAnalyseSample ({});
    else if (is ("tools.detectKey")) // round 190wr: Analyse sample on the selected audio clip's file
    {
        const auto& song = engine.getSong();
        const auto clip = playlist.selectedAudioClip();
        const auto ch = clip >= 0 ? song.playlist[(std::size_t) clip].channel : -1;
        if (ch < 0 || ch >= (int) song.channels.size())
            ui::postHint ({ tr ("Select an audio clip in the Playlist first"), {}, false, false }, 3000);
        else
            openAnalyseSample (juce::File (lynx::utf8text::toJuce (song.channels[(std::size_t) ch].samplePath)));
    }
    else if (id.rfind ("tools.", 0) == 0 && playlist.runClipTool (id)) // round 190wr: the audio clip menu's smart tools
    {
    }
    else if (is ("help.fullHint")) // issue #296 (round 192e)
        startHeldHint();
    else if (is ("help.shortcuts"))
    {
        if (helpWindow != nullptr) // F1 again closes the sheet (issue #23)
            closeHelp();
        else
            showHelp();
    }
    else if (is ("rack.selectPrevious")) rack.selectRelative (-1, false);
    else if (is ("rack.selectNext")) rack.selectRelative (1, false);
    else if (is ("rack.extendUp")) rack.selectRelative (-1, true);
    else if (is ("rack.extendDown")) rack.selectRelative (1, true);
    else if (is ("rack.moveUp")) rack.moveSelected (-1);
    else if (is ("rack.moveDown")) rack.moveSelected (1);
    else if (is ("rack.selectAll")) rack.selectAll();
    else if (is ("rack.clone")) rack.cloneSelected();
    else if (is ("rack.deleteSelected")) rack.deleteSelected();
    else if (is ("rack.cut")) rack.cutSelected();
    else if (is ("rack.copy")) rack.copySelected();
    else if (is ("rack.paste")) // issue #366 (round 190tp): files copied in the file manager after LYNX's copy become channels
    {
        if (! rack.pasteSystemFiles())
            rack.pasteSelected();
    }
    else if (is ("browser.paste")) return browser.pasteSystemFiles(); // (round 190tp; false: the key goes on as before)
    else if (is ("file.importAudio")) importAudioFile(); // (round 190tp)
    else if (is ("rack.sendToInserts")) rack.sendSelectedToInserts();
    else if (id.rfind ("rack.mute", 0) == 0) { if (const auto n = safenum::readInt (id.substr (9)); n.has_value() && *n >= 1) rack.toggleMute (*n - 1); }
    else if (id.rfind ("rack.solo", 0) == 0) { if (const auto n = safenum::readInt (id.substr (9)); n.has_value() && *n >= 1) rack.solo (*n - 1); }
    else
        return false;

    return true;
}

// --- issue #296 (round 192e): the full hint while a shortcut is held ----------------------------------------------------
ui::Hint MainComponent::hintUnderMouse()
{
    if (hoveredHintForCheck)
        return hoveredHintForCheck();
    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    auto* under = source.getComponentUnderMouse();
    if (under == nullptr)
        return {};
    return under == &hintBar ? hintBar.hintToKeep() : ui::hintFor (under, under->getLocalPoint (nullptr, source.getScreenPosition()).roundToInt());
}

void MainComponent::startHeldHint()
{
    if (hintHeld && (hintKey != 0)) // (the key repeats)
        return;
    // run from a pin, a menu or the action search: no key to let go, so it stays a moment
    const auto down = pressedKey != 0 && (keyDownForCheck ? keyDownForCheck (pressedKey) : keyDownNow (pressedKey));
    hintKey = down ? pressedKey : 0;
    hintUntilMs = juce::Time::getMillisecondCounterHiRes() + 4000.0;
    hintHeld = true;
    updateHeldHint();
}

// each tick of the timer while it is held: the text follows the pointer; the key let go, or LYNX left, ends it
void MainComponent::updateHeldHint()
{
    if (! hintHeld || quickTips == nullptr)
        return;
    const auto stays = hintKey == 0 ? juce::Time::getMillisecondCounterHiRes() < hintUntilMs
                                    : keyDownForCheck ? keyDownForCheck (hintKey) : ! appLeftFront() && keyDownNow (hintKey);
    if (! stays)
    {
        hintHeld = false;
        quickTips->showHeld ({});
        return;
    }
    const auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (! hoveredHintForCheck && under != nullptr && (under == quickTips.get() || quickTips->isParentOf (under)))
        return; // (X11: the pointer on the bubble itself)
    const auto hint = hintUnderMouse();
    auto text = ui::plainHint (ui::withMarkup (hint.text)).trim();
    if (hint.value.isNotEmpty())
        text = text.isEmpty() ? hint.value : text + "  " + hint.value;
    quickTips->showHeld (text);
}

juce::String MainComponent::heldHintForCheck() const { return quickTips != nullptr ? quickTips->heldText() : juce::String(); }

bool MainComponent::keyStateChanged (bool)
{
    if (ui::menukey::appsKeyWentDown()) // round 190yv (K-a11yKeyboard 4d044a): the Menu key comes only as a key state change (ui/MenuKey.h)
        ui::menukey::openForFocused (menuKeyPanel());
    // JUCE has no per-key "keyReleased"; check which held keys were released (each held note remembers its
    // channel and key, so the selection changing meanwhile can't leave one sounding)
    std::vector<int> released;
    heldKeys.forEachTag ([&released] (int code) {
        if (! keyDownNow (code))
            released.push_back (code);
    });

    for (auto code : released)
        heldKeys.releaseTag (code);
    releaseTypingLaunches (false);

    // round 190ef: a mapped computer key let go: its mappings get the release (a clip in Gate mode stops)
    for (auto it = heldMappedKeys.begin(); it != heldMappedKeys.end();)
        if (! keyDownNow (*it))
        {
            for (const auto& f : remotemap::keyFires (engine.getSong(), *it, false))
                fireRemote (f);
            it = heldMappedKeys.erase (it);
        }
        else
            ++it;

    return false;
}

// --- round 190ef: MIDI Map Mode / Key Map Mode (ui/MapMode.h, core/RemoteMap.h) ------------------------------------------
void MainComponent::setMapMode (remotemap::Mode mode)
{
    // (round 190yw, LYNX extra "midi.mapModesPattern": the Pattern layout too)
    if (! inputextras::mapModesAllowed (layoutStyle == layoutstyle::Style::clipLaunch, layoutStyle == layoutstyle::Style::pattern, inputextras::mapModesInPattern))
        mode = remotemap::Mode::off;
    if (mode != remotemap::Mode::off && mapOverlay == nullptr)
    {
        mapOverlay = std::make_unique<mapmode::Overlay> (engine, *this);
        mapOverlay->onMessage = [] (const juce::String& text) { ui::postHint ({ text, {}, false, false }, 5000); };
        addChildComponent (*mapOverlay);
        mappingBrowser = std::make_unique<mapmode::MappingBrowser> (engine);
        addChildComponent (*mappingBrowser);
    }
    if (mapOverlay == nullptr)
        return;
    const auto was = mapOverlay->getMode();
    engine.setMapMode (mode);
    mapOverlay->setMode (mode);
    mapOverlay->setVisible (mode != remotemap::Mode::off);
    mappingBrowser->setMode (mode);
    mappingBrowser->setVisible (mode != remotemap::Mode::off);
    if (clipGridView != nullptr) // (round 190kc: Live's Relative Session Mapping Strip under the grid)
        setClipGridMapStrip (*clipGridView, mode != remotemap::Mode::off);
    layoutMapMode();
    syncClipLaunchSwitches();
    // (round 190yw: the Pattern layout keeps FL's Ctrl+M: there the Options menu ends it)
    const auto viaMenu = layoutStyle != layoutstyle::Style::clipLaunch;
    if (mode != was)
        ui::postHint ({ mode == remotemap::Mode::midi  ? (viaMenu ? tr ("MIDI Map Mode: click an element, then move a control on your MIDI device (Options › MIDI Map Mode ends it)")
                                                                  : oskeysui::withoutMacMidiMapKey (tr ("MIDI Map Mode: click an element, then move a control on your MIDI device (Ctrl+M ends it)")))
                        : mode == remotemap::Mode::key ? (viaMenu ? tr ("Key Map Mode: click an element, then press a computer key (Options › Key Map Mode ends it)")
                                                                  : tr ("Key Map Mode: click an element, then press a computer key (Ctrl+K ends it)"))
                                                       : tr ("Map mode off: the mappings act"),
                        {}, false, false },
                      5000);
}

void MainComponent::layoutMapMode()
{
    if (mapOverlay == nullptr || ! mapOverlay->isVisible())
        return;
    mapOverlay->setBounds (getLocalBounds());
    mapOverlay->toFront (false);
    // the Mapping Browser takes the Browser's place (the reference: "available while a map mode is on"); with the Browser
    // hidden, a strip at the left of the workspace
    auto browserShown = browser.getWidth() > 0;
    for (const juce::Component* c = &browser; c != nullptr && c != this; c = c->getParentComponent())
        browserShown = browserShown && c->isVisible();
    auto area = browserShown ? getLocalArea (&browser, browser.getLocalBounds())
                                    : getLocalArea (&workspace, workspace.getLocalBounds()).removeFromLeft (juce::jmin (320, getWidth() / 3));
    mappingBrowser->setBounds (area);
    mappingBrowser->toFront (false);
}

bool MainComponent::mapKeyPressed (const juce::KeyPress& key)
{
    const auto clipLaunch = layoutStyle == layoutstyle::Style::clipLaunch;
    if (! inputextras::mapModesAllowed (clipLaunch, layoutStyle == layoutstyle::Style::pattern, inputextras::mapModesInPattern))
    {
        if (getMapMode() != remotemap::Mode::off) // (the extra was switched off while a map mode was on)
            setMapMode (remotemap::Mode::off);
        return false;
    }
    const auto mods = key.getModifiers();
    auto code = key.getKeyCode();
    if (code >= 'a' && code <= 'z')
        code -= 'a' - 'A';
    // (round 190yw: Ctrl+M / Ctrl+K switch the map modes in the Clip-launch layout only; FL's Ctrl+M is Import MIDI file)
    const auto command = clipLaunch && mods.isCommandDown() && ! mods.isAltDown() && ! mods.isShiftDown();
    // (on a Mac ⌘M is macOS's Minimize: the key monitor takes it before it gets here, round 190uk)
    if (command && code == 'M' && sessionkeys::defaultKeyActs (sessionkeys::Command::midiMapMode))
    {
        setMapMode (getMapMode() == remotemap::Mode::midi ? remotemap::Mode::off : remotemap::Mode::midi);
        return true;
    }
    if (command && code == 'K' && sessionkeys::defaultKeyActs (sessionkeys::Command::keyMapMode))
    {
        setMapMode (getMapMode() == remotemap::Mode::key ? remotemap::Mode::off : remotemap::Mode::key);
        return true;
    }
    const auto plain = ! mods.isCommandDown() && ! mods.isAltDown() && ! mods.isCtrlDown();
    if (getMapMode() != remotemap::Mode::off && mapOverlay->selection().has_value())
    {
        if (plain && (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey))
        {
            mapOverlay->unmapSelected();
            return true;
        }
        if (getMapMode() == remotemap::Mode::key && plain && ! mods.isShiftDown() && code != juce::KeyPress::escapeKey)
        {
            mapOverlay->assignKey (code);
            return true;
        }
    }
    // the key mappings act while no map mode is on; a mapped key wins over the typing keyboard and the shortcuts
    if (getMapMode() == remotemap::Mode::off && plain && ! mods.isShiftDown() && ! engine.getSong().remoteMappings.empty())
    {
        const auto fires = remotemap::keyFires (engine.getSong(), code, true);
        if (fires.empty())
            return false;
        if (std::find (heldMappedKeys.begin(), heldMappedKeys.end(), code) == heldMappedKeys.end()) // (not the key's repeat)
        {
            heldMappedKeys.push_back (code);
            for (const auto& f : fires)
                fireRemote (f);
        }
        return true;
    }
    return false;
}

void MainComponent::fireRemote (const remotemap::Fire& f)
{
    const auto press = f.edge == remotemap::Edge::press;
    const auto& t = f.target;
    switch (t.action)
    {
        case RemoteAction::parameter:
            if (press) // (a key toggles the parameter between Min and Max)
                if (const auto now = engine.currentTargetValue (t.param); now >= 0.0f)
                    engine.applyTargetValues ({ { t.param, remotemap::keyToggle (now, f.min, f.max) } });
            break;
        case RemoteAction::clipSlot:
            engine.launcherCommand ({ press ? launcher::Command::Type::launch : launcher::Command::Type::release, t.track, t.scene });
            break;
        case RemoteAction::sceneLaunch:
            if (press)
                engine.launcherCommand ({ launcher::Command::Type::launchScene, 0, t.scene });
            break;
        case RemoteAction::trackStop:
            if (press)
                engine.launcherCommand ({ launcher::Command::Type::stopTrack, t.track });
            break;
        case RemoteAction::stopAllClips:
            if (press)
                engine.launcherCommand ({ launcher::Command::Type::stopAll });
            break;
        case RemoteAction::play:
            if (press && ! engine.getTransport().playing.load())
                playStop();
            break;
        case RemoteAction::stop:
            if (press && engine.getTransport().playing.load())
                playStop();
            break;
        case RemoteAction::record:
            if (press)
                runAction ("transport.record");
            break;
        case RemoteAction::sessionRecord:
            if (press && clipGridView != nullptr)
                engine.toggleSessionRecord (clipGridSelection (*clipGridView).second);
            break;
        case RemoteAction::metronome:
            if (press)
                runAction ("transport.metronome");
            break;
        // round 190kc: the crossfader's positions (measured in Live 12.4: a press goes there; holding one position and
        // pressing / releasing another snaps back to the held one, Live manual 18.5)
        case RemoteAction::crossfaderLeft:
        case RemoteAction::crossfaderCentre:
        case RemoteAction::crossfaderRight:
        {
            const auto spot = t.action == RemoteAction::crossfaderLeft ? crossfader::Spot::left
                            : t.action == RemoteAction::crossfaderRight ? crossfader::Spot::right : crossfader::Spot::centre;
            float to = engine.getSong().crossfader;
            if (press)
            {
                to = crossfader::spotPosition (spot);
                heldCrossfaderSpots.push_back (t.action);
            }
            else
            {
                heldCrossfaderSpots.erase (std::remove (heldCrossfaderSpots.begin(), heldCrossfaderSpots.end(), t.action), heldCrossfaderSpots.end());
                if (heldCrossfaderSpots.empty())
                    break;
                const auto back = heldCrossfaderSpots.back(); // (snaps back to the position still held)
                to = crossfader::spotPosition (back == RemoteAction::crossfaderLeft ? crossfader::Spot::left
                                               : back == RemoteAction::crossfaderRight ? crossfader::Spot::right : crossfader::Spot::centre);
            }
            engine.editLevels ([to] (Song& s) { s.crossfader = to; }, false);
            break;
        }
        // round 190kc: Live's Relative Session Mapping Strip
        case RemoteAction::sceneUp:
        case RemoteAction::sceneDown:
        case RemoteAction::launchSelectedScene:
        case RemoteAction::launchSelectedClip:
            if (clipGridView != nullptr)
                clipGridRelativeSession (*clipGridView, t.action, t.track, press);
            break;
        case RemoteAction::cancelLaunch:
            if (press)
                engine.launcherCommand ({ launcher::Command::Type::cancelLaunch });
            break;
        // round gap190og (mapping-0028): a press switches it, as a click on the Control Bar's button does
        case RemoteAction::overdub:
            if (press)
                runAction ("record.blend");
            break;
        case RemoteAction::loopSwitch:
            if (press)
                toggleLiveLoop();
            break;
        case RemoteAction::punchIn:
        case RemoteAction::punchOut:
            if (press)
                runAction (t.action == RemoteAction::punchIn ? "record.punchIn" : "record.punchOut");
            break;
        // round 190yz: a rack's variation commands (Live 12's MIDI Map Mode): a press acts; Variation Select follows its
        // controller's every value (ui/RackEditor.cpp runVariationCommand, on this message thread)
        case RemoteAction::rackVariationLaunch:
        case RemoteAction::rackVariationUp:
        case RemoteAction::rackVariationDown:
        case RemoteAction::rackVariationSelect:
        case RemoteAction::rackVariationLatest:
        case RemoteAction::rackVariationNew:
            if (const auto command = rack::variationCommandOf (t.action); command && (press || (t.action == RemoteAction::rackVariationSelect && f.value >= 0)))
                RackWindows::runVariationCommand (engine, t.param, *command, f.value);
            break;
    }
}

juce::String MainComponent::shortcutText (const char* actionId) const
{
    const auto& chords = keyMap.chordsFor (actionId);
    return chords.empty() ? juce::String() : "\t" + juce::String (keys::displayString (chords.front()));
}

void MainComponent::toggleTypingPiano()
{
    setTypingPiano (! typingPiano);
    // say what changed in the hint bar (issue #34: people did not find the typing piano; Ctrl+T gave no feedback)
    ui::Hint hint;
    hint.text = typingPiano ? tr ("Typing keyboard to piano: on (Z..M and Q..P play the selected channels)")
                            : tr ("Typing keyboard to piano: off (letter and number keys are shortcuts)");
    ui::postHint (hint, 2500);
}

void MainComponent::setTypingPiano (bool on)
{
    typingPiano = on;
    EditorGlobals::get().typingPiano = on; // the editors' single-letter tool keys only work while it is off
    typingPianoButton.setToggleState (on, juce::dontSendNotification);
    typingPianoButton.setTooltip ((on ? tr ("Typing keyboard to piano: on (Z..M and Q..P play the selected channels)")
                                      : tr ("Typing keyboard to piano: off (letter and number keys are shortcuts)"))
                                  + juce::String (" (") + juce::String (keys::displayString (keyMap.chordsFor ("view.typingPiano").empty() ? keys::Chord {}
                                                                                                                                 : keyMap.chordsFor ("view.typingPiano").front()))
                                  + ")");

    // release anything still sounding from the keyboard
    heldKeys.releaseAll();
    releaseTypingLaunches (true);
}

void MainComponent::loadKeyMap()
{
    chordOfShortcutText.clear(); // (round 190sw: the Mac menu bar's key equivalents follow the key map)
    keyMap.setFlFileKeys (false); // (keys.json is read over LYNX's defaults; the layout's rule comes after, round 190rs)
    keyMap.setShortcutSet (keys::ShortcutSet::fl); // (issue #412: and the shortcut set's, round 190vq)
    keyMap.resetToDefaults();
    const auto file = PluginHost::settingsFolder().getChildFile ("keys.json");

    if (file.existsAsFile())
    {
        std::vector<std::string> errors;
        // round 190xd (W6-L-4): whatever is in a hand-edited keys.json, a start never stops on it
        bool read = false;
        try
        {
            read = keyMap.loadJson (file.loadFileAsString().toStdString(), &errors);
        }
        catch (const std::exception& e)
        {
            keyMap.resetToDefaults();
            errors = { std::string ("unreadable (") + e.what() + "); the default keys are used" };
            read = true;
        }
        if (! read)
            juce::Logger::writeToLog ("keys.json is not a JSON object; using the default keys");
        for (const auto& e : errors)
            juce::Logger::writeToLog ("keys.json: " + juce::String (e));
    }
    keyMap.setFlFileKeys (layoutStyle == layoutstyle::Style::pattern); // round 190rs (D-4): FL's Ctrl+N in the Pattern layout
    keyMap.setShortcutSet (savedShortcutSet()); // issue #412 (round 190vq): Settings › General › Shortcut set

    auto keyOf = [this] (const std::string& id) {
        const auto& chords = keyMap.chordsFor (id);
        return chords.empty() ? juce::String() : juce::String (keys::displayString (chords.front()));
    };
    pianoRoll.refreshToolKeys (keyOf);
    playlist.refreshToolKeys (keyOf);
    browser.refreshKeyTexts(); // (issue #393: the texts naming a key follow the keys)
}

// --- Browsers ------------------------------------------------------------------------------------

// The main Browser and the separate Sample browser window (round 163) act on the project the same way.
void MainComponent::addFactoryItem (const std::string& key)
{
    const auto* item = factorycontent::find (key);
    if (item == nullptr)
        return;
    const auto& song = engine.getSong();
    switch (item->kind)
    {
        case factorycontent::Kind::sound:
        {
            const auto& sounds = soundlib::builtIn();
            if (item->index < 0 || item->index >= (int) sounds.size())
                return;
            auto channel = soundlib::channelFor (sounds[(std::size_t) item->index]);
            if (! channel)
                return;
            if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple)
            {
                simpletracks::Request q;
                q.kind = simpletracks::Kind::instrument;
                q.name = item->name;
                q.channel = std::move (channel);
                simpleWorkflow->add (std::move (q));
            }
            else
            {
                rack.addChannel (std::move (*channel), true);
                showPanel (Panel::channelRack);
            }
            return;
        }
        case factorycontent::Kind::beat:
        {
            const auto bar = juce::jmax<std::int64_t> (1, song.barTicks());
            const auto fromBar = (int) ((std::int64_t) engine.songPlayheadTicks() / bar);
            simpletracks::Result made;
            engine.editSongStructural ([item, fromBar, &made] (Song& s) { made = factorycontent::addBeat (s, *item, fromBar); });
            if (made.ok() && made.track >= 0)
                playlist.selectTrack (made.track);
            return;
        }
        case factorycontent::Kind::chain:
        {
            const auto track = playlist.getCurrentTrack();
            const auto insert = track >= 0 ? detailchain::forTrack (song, track).insert : -1;
            if (insert <= 0)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("LYNX content"), tr ("Select a track first: the chain goes on its effects."));
                return;
            }
            engine.editSongStructural ([item, insert] (Song& s) { factorycontent::applyChain (s, *item, insert); });
            if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple)
                simpleWorkflow->showEffectsOfInsert (insert);
            return;
        }
    }
}

void MainComponent::connectBrowser (BrowserComponent& b)
{
    b.onOpenProject = [this] (const juce::File& file) { confirmDiscard ([this, file] { openFile (file); }); };
    b.onLoadIntoChannel = [this] (const juce::File& file) { return rack.loadSampleIntoSelected (file); };
    b.onOpenMixerPreset = [this] (const juce::File& file) {
        if (! mixerpresets::isMixerPreset (file))
            return false;
        if (! mixer.loadPresetOnSelection (file))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Open mixer track state"),
                                                    tr ("This file is not a mixer track state LYNX SHARE can read."));
        return true;
    };
    // the Browser's "Current project" items (REA_rodada115)
    b.onOpenPattern = [this] (int pattern) {
        selectPattern (pattern);
        openPianoRoll();
    };
    b.onPatternMenu = [this] (int pattern) {
        selectPattern (pattern);
        makePatternMenu().showMenuAsync (juce::PopupMenu::Options().withMousePosition());
    };
    b.onOpenChannel = [this] (int channel) {
        engine.setSelectedChannel (channel);
        rack.toggleEditor (channel, true);
    };
    b.onOpenEffect = [this] (int track, int slot) {
        showPanel (Panel::mixer);
        mixer.openSlotEditor (track, slot);
    };
    b.onShowInsert = [this] (int track) {
        showPanel (Panel::mixer);
        mixer.selectTrack (track);
    };
    b.onOpenAutomation = [this] (int automation) { openAutomationEditor (engine, automation); };
    // the Browser's Plugin database (round 142): the same targets as the quick-add palette
    b.onAddInstrument = [this] (ChannelDef c) {
        if (PatcherWindows::takeInstrumentFromBrowser (c)) // a Patcher's Add plugin › Browse plugin database (round 162)
            return;
        rack.addChannel (std::move (c), true);
        showPanel (Panel::channelRack);
    };
    b.onAddEffect = [this] (EffectSlot slot) {
        if (PatcherWindows::takeEffectFromBrowser (slot))
            return;
        if (! mixer.addEffectToSelected (std::move (slot)))
            ui::notify ({ ui::Notice::Kind::problem, tr ("The selected insert has no free effect slot"), tr ("Remove an effect from it, or select another insert in the Mixer."), {}, {}, 0, "mixer.noFreeSlot" }); // (round 190qx: a notice)
        else
            showPanel (Panel::mixer);
    };
    // round 190ke (owner decision D2): "LYNX content" in the Simple layout: a sound becomes an instrument track, a beat a
    // Drums track at the playhead, an effect chain goes on the selected track
    b.onFactoryItem = [this] (const std::string& key) { addFactoryItem (key); };
    b.onPreviewVolumeChanged = [this] { saveUiSettings(); };
    if (b.getRole() == BrowserComponent::Role::main) // round 190mv (DF-107): FL's Browser › View › Auto-hide
        b.onAutoHideChanged = [this] {
            workspace.setBrowserAutoHide (BrowserComponent::autoHide);
            saveUiSettings();
        };
    // round 190ce: hot-swap (the main Browser only: it is the one the device buttons and the key link)
    b.onHotSwapChanged = [this] {
        if (detailView != nullptr)
            detailView->hotSwapChanged();
    };
    b.onHotSwapWillReplaceInstrument = [this] (int channel) { rack.closeEditorForHotSwap (channel); };
    if (b.getRole() == BrowserComponent::Role::main)
        EffectsPanel::onHotSwapSlot = [this] (int track, int slot) { toggleHotSwap (hotswap::targetOfEffect (engine.getSong(), track, slot)); };
    b.onHotSwapSample = [this] (int channel, const juce::File& file) { rack.assignSampleForHotSwap (channel, file); };
    b.onSendToPlaylist = [this] (const juce::File& file) {
        playlist.addAudioClipAtPlayhead (file);
        showPanel (Panel::playlist);
    };
    b.onAnalyseSample = [this] (const juce::File& file) { openAnalyseSample (file); }; // round 190vj
    b.onGetFromLink = [this] { analysesample::openForLink (engine); };
    b.onToggleSampleBrowser = [this] { toggleSampleBrowser(); };
}

// Round 190vj: the Analyse sample panel on a file (none: the panel opens empty, to drop or open one)
void MainComponent::openAnalyseSample (const juce::File& file)
{
    analysesample::open (engine, { file, -1, {} });
}

// --round190vjshot: the main Browser on the ALL tab with Recent downloads open
void MainComponent::showRecentDownloadsForCheck()
{
    showPanel (Panel::browser);
    browser.openRecentDownloadsForCheck();
}

void MainComponent::toggleSampleBrowser()
{
    if (auto* w = findToolWindow ("sampleBrowser"))
    {
        w->closeButtonPressed(); // (hidden, then deleted: remembered as closed)
        return;
    }
    openSampleBrowser();
}

void MainComponent::openSampleBrowser()
{
    auto* window = openToolWindow (BrowserComponent::makeSampleBrowserContent (engine, [this] (BrowserComponent& b) { connectBrowser (b); }),
                                   tr ("Sample browser"), "sampleBrowser");
    if (window == nullptr)
        return;
    window->setResizable (true, false);
    window->setResizeLimits (240, 260, 4000, 4000);
    const auto saved = BrowserComponent::sampleBrowserBounds();
    const auto area = juce::Desktop::getInstance().getDisplays().getTotalBounds (true);
    if (saved.getWidth() >= 240 && saved.getHeight() >= 260 && area.intersects (saved))
        window->setBounds (saved);
    else if (auto* top = getTopLevelComponent())
        window->setBounds (top->getScreenBounds().getRight() - 360, top->getScreenY() + 80, 340, juce::jmax (400, top->getHeight() - 160));
}

// --- UI options ----------------------------------------------------------------------------------

juce::File MainComponent::uiSettingsFile() const
{
    return PluginHost::settingsFolder().getChildFile ("ui-options.txt");
}

void MainComponent::loadUiSettings()
{
    juce::StringArray lines;
    lines.addLines (safewrite::loadTextLatest (uiSettingsFile())); // (round 191a: saveUiSettings writes off the message thread; a save on its way counts)
    {
        // round 190qk (core/ExtrasDefaults.h): each LYNX extra the user never set takes the default of this version
        std::vector<std::string> raw;
        raw.reserve ((std::size_t) lines.size());
        for (const auto& l : lines)
            raw.push_back (l.toStdString());
        extras::followDefaults (raw);
        for (int i = 0; i < lines.size(); ++i)
            if (raw[(std::size_t) i] != lines[i].toStdString())
                lines.set (i, lynx::utf8text::toJuce (raw[(std::size_t) i]));
    }
    // the sound in FL's order (0.1.20) wins over the old key, wherever each line is
    const auto flMetronomeSound = std::any_of (lines.begin(), lines.end(), [] (const juce::String& l) { return l.trim().startsWith ("metronomeSoundFl"); });

    // "Blend recorded notes" (round 177c): see startingRecordMode() for who starts with what
    {
        const auto saved = std::find_if (lines.begin(), lines.end(), [] (const juce::String& l) { return l.trim().startsWith ("recordBlend="); });
        auto o = engine.getRecordOptions();
        o.mode = startingRecordMode (safewrite::existsLatest (uiSettingsFile()), saved != lines.end(),
                                     saved != lines.end() && saved->fromFirstOccurrenceOf ("=", false, false).trim() == "1");
        o.countInBars = countin::startingBars (safewrite::existsLatest (uiSettingsFile())); // (issue #152; saved keys below win)
        engine.setRecordOptions (o);
    }

    // issue #520 (round 190zp; round 190yl had Windows only, and lost it at the first save, which always wrote
    // "uiAnimations="): Settings › General › Reduce motion = Follow system (default) / On / Off ("reduceMotion" 0 / 1 / 2).
    // An older file without that key: "uiAnimations=0" was the user's Off (= Reduce motion On), "=1" was the default.
    {
        const auto valueOf = [&lines] (const char* key) -> juce::String {
            for (const auto& l : lines)
                if (l.trim().startsWith (juce::String (key) + "="))
                    return l.fromFirstOccurrenceOf ("=", false, false).trim();
            return {};
        };
        const auto saved = valueOf ("reduceMotion"), legacy = valueOf ("uiAnimations");
        ui::motion::reduce() = saved.isNotEmpty() ? (ui::motion::Reduce) juce::jlimit (0, 2, saved.getIntValue())
                             : legacy == "0"     ? ui::motion::Reduce::on
                                                 : ui::motion::Reduce::followSystem;
        ui::motion::enabled() = ui::motion::animationsFor (ui::motion::reduce(), skin::osReducedMotion());
    }
    undokeys::SettingsReader undoSetting; // "Alternate undo mode" (round 190mz: two keys, read in any order)
    bool keyLabelsRead = false; // (round 190vt: FL's Key labels win over the older every-key switch)
    for (const auto& line : lines)
    {
        const auto key = line.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto on = line.fromFirstOccurrenceOf ("=", false, false).trim() == "1";

        if (key == "trackerHex") // (round 190nw)
            TrackerComponent::hex = on;
        else if (key == "settingsPage") // (round 190zc, fa0196: Ctrl+, opens the page Settings was left on)
            lastSettingsPage = juce::jlimit (0, (int) SettingsPage::downloader, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "trackerOctave")
            TrackerComponent::octave = juce::jlimit (TrackerComponent::minOctave, TrackerComponent::maxOctave, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "trackerStep")
            TrackerComponent::editStep = juce::jlimit (0, TrackerComponent::maxEditStep, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "trackerFollow")
            TrackerComponent::follow = on;
        else if (key == "typingPiano")
            typingPiano = typingPianoElsewhere = on;
        else if (key == "typingPianoClipLaunch") // (round 190yl)
            typingPianoClipLaunch = on;
        else if (key == "typingOctave")
            typingOctave = keys::typingpiano::clampOctave (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "typingRoot")
            typingRoot = keys::typingpiano::clampRoot (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "typingLayout") // FL's layout name, so the list can grow
        {
            const auto name = line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString();
            typingLayout = keys::typingpiano::layoutIndex (name);
            if (name != keys::typingpiano::layoutName (typingLayout)) // (one of the user's .scr files: read them now)
                typingLayout = reloadTypingLayouts (name);
        }
        else if (key == "keepEditorsOpen")
            ChannelRackComponent::keepEditorsOpen = on;
        else if (key == "selFirstChanPatChanges")
            ChannelRackComponent::selectFirstChannelWithNotes = on;
        else if (key == "prPaintMode") // FL's PRPaintMode (round 189o)
            PianoRollComponent::monophonicPainting = on;
        else if (key == "extendedHint") // round 190mr (DF-49): FL's Extended Hint Panel and its place
            showExtendedHintAfterLoad = on;
        else if (key == "extendedHintAt")
        {
            const auto xy = juce::StringArray::fromTokens (line.fromFirstOccurrenceOf ("=", false, false), ",", {});
            if (xy.size() == 2)
                extendedHintOffset = { xy[0].getIntValue(), xy[1].getIntValue() };
        }
        else if (key == "altMeterScale") // round 190lx (DF-61): FL's "Alternate meter scale"
            meterscale::alternate() = on;
        else if (key == "newTrackSlots") // round 190qf: FL 2026.2's "Number of effect slots on new mixer tracks"
            mixerops::newTrackSlots() = juce::jlimit (1, maxEffectSlots, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "prPreviewPlaying") // issue #183: the Piano roll's "Preview notes while playing" (off)
            PianoRollComponent::previewWhilePlaying = on;
        else if (key == "limitEditors") // FL's LimitEditors (round 189o; on unless saved off)
            editorlimit::enabled() = on;
        else if (key == "sampleAccurateAutomation") // round 190jg (core/Instruments.h; on unless saved off)
            setSampleAccurateAutomation (on);
        else if (key == "detachNewPlugins") // FL's General › "Detach all new plugins" (issue #116)
        {
            engine.setDetachNewPlugins (on);
            setEditorsDetached (on); // (round 190ev: LYNX's own editor windows follow FL's option too)
        }
        else if (key == "autoSelectLinked")
            ChannelRackComponent::autoSelectLinked = on;
        else if (key == "editorsInMain") // round 190jy: Settings › General › Draw docked LYNX editors in the main window
            setEditorsInMainWindow (on);
        else if (key == "muteRemovedSteps")
            ChannelRackComponent::muteRemovedSteps = on;
        else if (key == "rackMixerSelectors") // round 190ld
            ChannelRackComponent::showMixerSelectors = on;
        else if (key == "rackNameAlignLeft") // round 190kd: FL's Channel name alignment
            ChannelRackComponent::nameAlignLeft = on;
        else if (key == "rackPreviewMute") // round 190mk (DE-33): FL's "Show a mute button on the piano roll preview"
            ChannelRackComponent::previewMuteButton = on;
        else if (key == "rackFocusOnPlayback") // round 190zg-b (rack-0117): FL's "Focus selected channel on playback"
            ChannelRackComponent::focusOnPlayback = on;
        else if (key == "rackAutoResize") // round 190zg-b (rack-0101..0104): FL's Auto resize (0 off, 1 minimum, 2 maximum height)
            ChannelRackComponent::autoResize = juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "tapperApplyTempo") // round 190ta: FL 25.2.5 remembers the tempo tapper's Apply tempo
            tempoTapperApplyTempo() = on;
        else if (key == "notesMode") // round 190tj: the Notes window's mode (itemnotes::Kind) and whether it floats
            NotesPanel::lastMode = juce::jlimit (0, itemnotes::kindCount - 1, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "notesFloating")
            NotesPanel::lastFloating = on;
        else if (key == "rackButtonWidth") // round 190mk (DE-39): FL's Channel button width (0 = size to fit)
            rack.setButtonWidth (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "audioTrackControls") // round 190w: Playlist › View › Track headers
            PlaylistComponent::showAudioTrackControls = on;
        else if (key == "audioTrackLevels")
            PlaylistComponent::showAudioTrackLevels = on;
        else if (key == "instrumentTrackLevels")
            PlaylistComponent::showInstrumentTrackLevels = on;
        else if (key == "hideCollapsedGroups") // round 190jf: Playlist › View › Hide collapsed grouped tracks
            PlaylistComponent::hideCollapsedGroups = on;
        else if (key == "showHiddenTracks") // round 190op (P4): Playlist › Show hidden tracks
            PlaylistComponent::showHiddenTracks = on;
        else if (key == "fadePreviews") // #230 (round 190nq): Playlist › View › Show fade previews
            PlaylistComponent::showFadePreviews = on;
        else if (key == "keepLabels") // round 190qe (D2-PL2): Playlist › View › Keep labels on screen (FL: on)
            keeplabels::on = on;
        else if (key == "shadeFadedAudio") // round 190oo (O-1): Playlist › View › Shade faded audio (LYNX)
            PlaylistComponent::shadeFadedAudio = on;
        else if (key == "dimUnselectedTracks") // PR #267 (round 190qj): Playlist › View › Dim unselected tracks (LYNX)
            PlaylistComponent::dimUnselectedTracks = on;
        else if (key == "darkenMutedTracks") // PR #268 (round 190qm): Playlist › View › Darken switched-off tracks (LYNX)
            PlaylistComponent::darkenMutedTracks = on;
        else if (key == "macMenuBar") // issue #322 (round 190sw): Settings › General › Menu bar (macOS)
            macmenu::mode() = macmenu::clamp (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "routingHints") // round 190rs (G-01): Settings › LYNX extras › Routing hints (LYNX)
            PlaylistComponent::routingHints = on;
        else if (key == "automationLanes") // round 177b: Playlist › Automation lanes
            autolanes::setShown (on);
        else if (key == "trackInserts") // round 190ht (issue #154): Playlist › Edit › Show insert effects on linked tracks
            PlaylistComponent::showTrackInserts = on;
        else if (workflowextras::readUiOption (key, on)) // round 190iu (issues #186, #191)
        {
        }
        else if (workflowextras::readUiValue (key, line.fromFirstOccurrenceOf ("=", false, false).trim())) // round 190jq (#164)
        {
        }
        else if (key == "pickerShowEmpty") // round 190yq (6d1565): Picker panel › Show empty patterns
            PatternPicker::showEmptyPatterns = on;
        else if (key == "pickerPanel") // issue #175: FL's Playlist menu › Picker panel › Enable
        {
            pickerPanelOn = on;
            playlistArea.setPickerHidden (pickerHiddenIn (layoutStyle));
        }
        else if (key == "alternateUndo") // (rounds 167k-190b; round 190mz: an old 0 was the old default)
            undoSetting.legacyKey (on);
        else if (key == "alternateUndoMode") // round 190mz
            undoSetting.currentKey (on);
        else if (key == "waveSpectral") // ("waveColours", the old spectral-by-default key, is ignored)
            ui::WaveformCache::spectral = on;
        else if (key == "pluginStyle") // "Automatic" or a style forced on every plugin
        {
            const auto v = line.fromFirstOccurrenceOf ("=", false, false).trim();
            skin::setForcedStyle (v.equalsIgnoreCase ("Automatic") || v.isEmpty() ? -1 : (int) skin::styleFromName (v));
        }
        else if (key == "pluginStyleOverrides")
            skin::overridesFromString (line.fromFirstOccurrenceOf ("=", false, false).trim());
        else if (key == "reducedEffects")
            skin::setReducedEffects (on);
        else if (key == "animationRate") // round 174e2: 0 = the display's refresh, else 60 / 30; -1 = Balanced (round 190ip)
        {
            const auto hz = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue();
            ui::FrameTicker::rateLimit() = hz == 30 || hz == 60 || hz == -1 ? hz : 0;
        }
        else if (key == "backgroundAnimationCap") // round 190zh (ui/FrameTicker.h; on unless saved off)
            ui::FrameTicker::backgroundCap() = on;
        else if (key == "uiAnimations" || key == "reduceMotion") // round 179a / issue #520: read before this loop (ui/Motion.h)
            continue;
        else if (key == "artMotion")
            skin::setArtMotion (on);
        else if (key == "waveStereo")
            ui::WaveformCache::stereo = on;
        else if (key == "samplerSpectrumView") // round 190gw: the Sampler waveform menu's view switches
            samplerpage::waveViews().spectrum = on;
        else if (key == "samplerMultichannelView")
            samplerpage::waveViews().multichannel = on;
        else if (key == "noteNames")
            notenames::currentStyle.store (juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
        else if (key == "noteFlats")
            notenames::currentFlats.store (on);
        else if (key == "pianoRollEveryKeyName") // (round 190jo: a new name, so the FL default reaches everybody once)
        {
            if (! keyLabelsRead) // (round 190vt: the older switch, when no Key labels line came first)
                notenames::setEveryKeyNamed (on);
        }
        else if (key == "pianoRollKeyLabels") // round 190vt (QW-F15): FL's Key labels
        {
            notenames::keyLabels.store (juce::jlimit (0, 3, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
            keyLabelsRead = true;
        }
        else if (key == "pianoRollKeyLabelsWhite")
            notenames::whiteKeysOnly.store (on);
        else if (key == "rackPlayheadColumn")
            ChannelRackComponent::playheadColumn.store (on);
        else if (key == "rackStepsChannelColour")
            ChannelRackComponent::stepsChannelColour.store (on);
        else if (key == "rackCompletePreview")
            ChannelRackComponent::completePreview.store (on);
        else if (key == "rememberSeekTime") // (issue #169: the old "rememberSeek" key held LYNX's old default, off; FL's is on)
            EditorGlobals::get().rememberSeek = on;
        else if (key == "createVariants")
            EditorGlobals::get().createVariants = on;
        else if (key == "plLeftResizing") // round 189g: FL's Playlist Edit / Select options
            EditorGlobals::get().leftResizing = on;
        else if (key == "plWheelNudging")
            EditorGlobals::get().wheelNudging = on;
        else if (key == "plManualFades")
            EditorGlobals::get().manualFades = on;
        else if (key == "plSnapFadeHandles")
            EditorGlobals::get().snapFadeHandles = on;
        else if (key == "plAutomationFollowsClips") // round 190cg (absent = as the layout)
            EditorGlobals::get().automationFollowsClips = on ? 1 : 0;
        else if (key == "followPausesOnEdit") // round 190im (absent = as the layout)
            EditorGlobals::get().followPausesOnEdit = on ? 1 : 0;
        else if (key == "plMagicLasso")
            EditorGlobals::get().magicLasso = on;
        else if (key == "prMagicLasso") // (round 190mp, DE-71)
            EditorGlobals::get().pianoRollMagicLasso = on;
        else if (key == "dropAudioOnHeaders") // round 189e: FL's Edit › Drop audio on track headers (DropAudioToPLMode)
        {
            const auto v = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue();
            trackmodes::headerDropOptions().mode = v == 256 || v == 257 || v == 258 ? (trackmodes::HeaderDrop) v : trackmodes::HeaderDrop::ask;
        }
        else if (key == "dropLocksToContent")
            trackmodes::headerDropOptions().lockToContent = on;
        else if (key == "selectTracksOnDrop")
            trackmodes::headerDropOptions().selectTracks = on;
        else if (key == "prGridHighlights") // (round 168g: the Piano roll's View items)
            PianoRollComponent::gridHighlights = on;
        else if (key == "prBlackKeyRows") // (round 190mq: Scale highlighting › Black notes / Default)
            PianoRollComponent::blackKeyRows = on;
        else if (key == "prShowChordName")
            PianoRollComponent::showChordName = on;
        else if (key == "prShiftSelectInDraw")
            PianoRollComponent::shiftSelectsInDraw = on;
        else if (key == "prDegreeSize") // (round 190nu: the Scale degree chord's options)
            PianoRollComponent::degreeSize = (keyregions::DegreeSize) juce::jlimit (0, 3, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "prDegreeInversion")
            PianoRollComponent::degreeInversion = juce::jlimit (0, 4, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "prDegreeHear")
            PianoRollComponent::degreeHear = on;
        else if (key == "chordFavourites") // (round 190nu: the Chord helper's pinned relationships)
            ChordHelperPanel::favourites = modalhelp::favouritesFrom (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "chordPinnedFirst")
            ChordHelperPanel::pinnedFirst = on;
        else if (key == "prSongBars")
            PianoRollComponent::songBarsRuler = on;
        else if (key == "prGridContrast") // (round 190zx: FL's View › Grid contrast / Invert grid / Time segments)
            PianoRollComponent::gridContrast = juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "prInvertGrid")
            PianoRollComponent::invertGrid = on;
        else if (key == "prTimeSegments")
            PianoRollComponent::timeSegments = juce::jlimit (0, 4, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "prStackedLanesExtra") // (round 190on, P10)
            PianoRollComponent::stackedLanesExtra = on;
        else if (key == "prStackedLanes")
            PianoRollComponent::stackedLanesSaved = line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString();
        else if (key == "polyPrepareOnOpen") // (round 190lo: a LYNX extra, ui/PolyEditor.h)
            PolyEditorWindows::prepareOnOpen = on;
        else if (key == "prKeyStyle") // (round 190j: 0 = flat, the default then; 1 = piano keys)
        {
            // round 190oo (O-2): FL's keys are the default now, so a 0 written while flat was the default is no choice
            // and is skipped; "prKeyStyle2" (written after it) holds the style since
            if (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue() == 1)
                PianoRollComponent::keyStyle = pianokeys::Style::piano;
        }
        else if (key == "prKeyStyle2") // (round 190oo: 0 = flat, 1 = lined piano keys, 2 = FL's keys)
            PianoRollComponent::keyStyle = pianokeys::styleFromInt (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "audioLogEnabled")
            engine.getRollingLog().setEnabled (on);
        else if (key == "audioLogSeconds")
        {
            const auto seconds = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue();
            if (seconds == 60 || seconds == 120 || seconds == 300 || seconds == 600)
                engine.getRollingLog().setLengthSeconds (seconds);
        }
        else if (key == "audioLogPreEffects")
            engine.getRollingLog().setPosition (on ? RollingAudioLog::Position::preEffects : RollingAudioLog::Position::postEffects);
        else if (key == "chordDelayMs")
            chordReadout.setDelayMs ((std::uint32_t) line.fromFirstOccurrenceOf ("=", false, false).trim().getLargeIntValue());
        else if (key == "chordRoman")
        {
            auto o = chordReadout.getOptions();
            o.roman = on;
            chordReadout.setOptions (o);
        }
        else if (key == "chordNearHint")
            chordShowNearHint = on;
        else if (key == "keyPanelFollowsStyle")
            keyPanelFollowsStyle = on;
        else if (key == "linkToggleFollowsStyle")
            linkToggleFollowsStyle = on;
        else if (key == "stretchedClipsLoop")
            setStretchedClipsLoop (on);
        else if (key == "autoClipsAtPlayback")
            autoclipplace::setAtPlayback (on);
        else if (key == "disableTypingPriority")
            pluginkeys::newPluginsHostFirst() = on;
        else if (key == "clipLaunchWorkflow") // (round 181a; applied when the window is ready; "layoutStyle" wins)
            startStyle.legacyFlag (on);
        else if (key == "layoutStyle") // (round 184a)
            startStyle.styleId (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "lanesBeforeClipLaunch")
            lanesBeforeClipLaunch = on;
        else if (key == "detailHeight") // round 183a: the Clip-launch workflow's detail view
            DetailView::preferredHeight = juce::jlimit (DetailView::minHeight, 2000, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "detailShown")
            DetailView::shownSetting = on;
        else if (key == "sessionButtonRow") // round 190iv: the clip grid's footer row in the Clip-launch layout (an option)
            sessionButtonRowShown = on;
        else if (key == "sceneTempoShown") // round 190ef: the clip grid's scene tempo / time signature fields
            clipGridSceneTempoShown() = on;
        else if (key == "sceneSelectNext") // round 190ld: Live's scene-launch preferences
            clipGridSelectNextOnLaunch() = on;
        else if (key == "clipSelectOnLaunch") // round 190ta: Live's clip menu "Select on Launch (Pref)"
            clipGridSelectOnLaunch() = on;
        else if (key == "sceneRecordOnLaunch")
            clipGridRecordOnSceneLaunch() = on;
        else if (key == "clipGridClassicLook") // round 190ig: the clip grid without Live's look
            clipGridClassicLook() = on;
        else if (key == "sessionOverview") // round 190zp-B (be0689): Live's View › Overview in the Session view
            clipGridOverviewShown() = on;
        else if (key == "tallLiveLanes") // round 190jn: the Arrangement's 38 px lanes in Live's look (19 px by default)
            playlistTallLiveLanes() = on;
        else if (key == "infoViewShown") // round 190jn: Live's Info View in the detail view
            DetailView::infoViewShown = on;
        else if (key == "simpleDockHeight") // round 190bu: the Simple workflow's track dock
            SimpleDock::preferredHeight = juce::jlimit (SimpleDock::minHeight, 2000, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "simpleDockShown")
            SimpleDock::shownSetting = on;
        else if (key == "keyboardMode") // round 190ds: the keyboards' modes (core/ScaleKeys.h)
            scalekeys::current().mode = (scalekeys::Mode) juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "keyboardLock")
            scalekeys::current().lockToKey = on;
        else if (key == "chordComplexity")
            scalekeys::current().complexity = (scalekeys::Complexity) juce::jlimit (0, scalekeys::complexityCount - 1, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "chordSpread")
            scalekeys::current().spread = (scalekeys::Spread) juce::jlimit (0, scalekeys::spreadCount - 1, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "chordStrum")
            scalekeys::current().strumMs = juce::jlimit (0, scalekeys::maxStrumMs, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "chordStrumDown")
            scalekeys::current().strumDown = on;
        else if (key == "chordProjectSet")
            scalekeys::current().projectChords = on;
        else if (key == "detailDevices")
            DetailView::devicesPage = on;
        else if (key == "detailExtraWindowKey")
            DetailView::extraWindowKey = on;
        else if (key == "detailExtraSelectInMixer")
            DetailView::extraSelectInMixer = on;
        else if (key == "alsSessionOnPlaylist")
            AudioEngine::alsSessionOnPlaylist = on;
        else if (key == "simpleLargeControls") // round 190jc: View › Large controls (Simple layout)
            ui::simplelook::largeControls() = on;
        else if (key == "simpleProjectName") // round 190oo (O-4, LYNX extra): the project name centred at the top (Simple)
            ui::simplelook::projectNameShown() = on;
        else if (key == "touchMode") // round 190pm (P23, LYNX extra): Touch mode
            ui::touchmode::enabled() = on;
        else if (key == "touchModeAsked")
            ui::touchmode::asked() = on;
        else if (key == "touchModeLarge")
            touchMadeLarge = on;
        else if (key == "followPlaylist" || key == "followPianoRoll")
            EditorGlobals::get().setFollowing (key == "followPianoRoll", on, false);
        else if (key == "playlistContinuousScroll")
            EditorGlobals::get().setContinuousScroll (on, false);
        else if (key == "followChannelRack" || key == "followAudioEditor")
            EditorGlobals::get().setFollowingView (key == "followChannelRack" ? EditorGlobals::FollowView::channelRack
                                                                               : EditorGlobals::FollowView::audioEditor, on, false);
        else if (key == "cpuRefresh") // round 190kn
            toolbar::PerformanceMeter::refresh = juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "cpuView") // round 190ld: FL's View voice count / View FPS
            toolbar::PerformanceMeter::secondView = juce::jlimit (0, 1, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "scopeStereo") // FL's output panel › Oscilloscope › Stereo (round 190mv)
            toolbar::OutputMonitor::stereoScope = on;
        else if (key == "scopeMode")
            toolbar::OutputMonitor::mode = juce::jlimit (0, toolbar::OutputMonitor::modeCount - 1,
                                                         line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "toolbarGroups")
            toolbarLayout.orderFromString (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "toolbarIcons")
            toolbarLayout.iconSize = toolbarlayout::Layout::iconSizeFromString (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "toolbarSeparators")
            toolbarLayout.separators = on;
        else if (key == "toolbarVisible")
            toolbarLayout.visible = on;
        else if (key == "toolbarOneRow") // round 190qg: FL's "Single line" toolbar
            toolbarLayout.oneRow = on;
        else if (key == "toolbarGrouped") // round 190qg: the Grouped look
            toolbarLayout.grouped = on;
        else if (key == "toolbarWidths") // round 190ss: the panels' widths set by hand
            toolbarlayout::widthsFromString (toolbarLayout, line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "toolbarPins") // round 190ss (#352): the pinned palette actions
            toolbarLayout.pins = toolbarlayout::pinsFromString (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "toolbarPinOptions") // round 190xm (#458 pin pages, #425 the pins' shortcuts)
            toolbarlayout::pinOptionsFromString (toolbarLayout, line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "menuDensity")
            theme::menus::setCompact (line.fromFirstOccurrenceOf ("=", false, false).trim() != "comfortable");
        else if (key == "uiScale")
            toolbarLayout.uiScale = toolbarlayout::clampScale (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "editPatternsIn")
            PlaylistComponent::editPatternsIn = juce::jlimit (0, 3, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "autosaveMinutes")
            autosaveMinutes = prefs::clampAutosaveMinutes (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "editPatternsScroll") // (round 190zp-c; written only when on)
            PlaylistComponent::editPatternsScroll = on;
        else if (key == "autosaveBeforeRisky") // (round 190yw; written only when on)
            autosaveBeforeRisky = on;
        else if (key == "askUnusedRecordings")
            askUnusedRecordings = on;
        else if (key == "askSaveWindow") // round 190ue (PR #373)
            askSaveWindow = on;
        else if (key == "messagesHidden") // FL's "Manage messages" (round 186c)
            messages::setHiddenList (line.fromFirstOccurrenceOf ("=", false, false).trim());
        else if (key == "backupWaitsForQuiet")
            backupWaitsForQuiet = on;
        else if (key == "backupLongestWait")
            backupLongestWaitMinutes = prefs::clampBackupLongestWait (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "hoverValues")
            hoverValues = on;
        else if (key == "knobWheel") // issue #302 (round 190sr)
            knobwheel::mode() = knobwheel::clamp (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "autosaveKeep")
            autosaveKeep = prefs::clampAutosaveKeep (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "metronomeSound" && ! flMetronomeSound) // (before 0.1.20: 0 LYNX click, 1..5 hi-hat..pulse)
            engine.getTransport().metronomeSound.store (metronome::soundFromLegacy (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
        else if (key == "tapStartsPlayback") // round 190lr (DL-49)
            tapStartsPlayback = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue() != 0;
        else if (key == "metronomeOnlyRec") // round 190lr (DL-47)
            engine.getTransport().metronomeOnlyRecording.store (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue() != 0);
        else if (key == "metronomeSoundFl") // FL's order: 0 Hi-hat, 1 Tick, 2 Beep, 3 Cowbell, 4 Pulse
            engine.getTransport().metronomeSound.store (metronome::clampSound (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
        // FL's Settings options of round 190bx (core/FlSettings.h: resampling quality, CPU switches, auto close...)
        else if (flsettings::parse (key.toStdString(), line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString()))
        {
        }
        else if (key == "renderAhead") // (round 190gq: Options › Audio settings › "Render ahead", on by default)
            renderAheadOption().store (line.fromFirstOccurrenceOf ("=", false, false).trim() != "0");
        else if (key == "metronomeTrack")
            engine.setMetronomeTrack (juce::jlimit (0, maxMixerTracks - 1, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
        else if (key == "playTruncatedOnTransport")
            engine.getTransport().playTruncatedOnTransport.store (on);
        else if (key == "resetPluginsOnTransport")
            engine.getTransport().resetPluginsOnTransport.store (on);
        else if (key == "metronomeVolume")
            engine.getTransport().metronomeVolume.store ((float) controls::clampUtilityVolume (line.fromFirstOccurrenceOf ("=", false, false).trim().getDoubleValue()));
        else if (key == "previewVolume")
            engine.setPreviewVolume (line.fromFirstOccurrenceOf ("=", false, false).trim().getDoubleValue());
        else if (key == "previewInTime") // the Browser's "Preview in time" (round 190aq)
        {
            engine.setPreviewInTime (on);
            previewInTimeChosen = true;
        }
        else if (key == "browserAutoPreview") // the Browser's "Preview files when they are selected" (round 190ce)
            BrowserComponent::autoPreview = on;
        else if (key == "browserAutoHide") // the Browser's "Auto-hide" (round 190mv, DF-107)
        {
            BrowserComponent::autoHide = on;
            workspace.setBrowserAutoHide (on);
        }
        else if (key == "editorVolume")
            engine.setEditorVolume (line.fromFirstOccurrenceOf ("=", false, false).trim().getDoubleValue());
        else if (key == "rackPianoRollView")
            rack.setPianoRollView (on);
        else if (key == "undoLevels")
            engine.setUndoLevels (line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
        else if (key == "askWhatToRecord" || key == "recordNotes" || key == "recordAudio" || key == "recordStartsPlayback" || key == "disarmOnStop"
                 || key == "recordOffOnStop" || key == "unarmAfterRender" || key == "renderAutoClip" || key == "lowLatencyRecording"
                 || key == "recLatencyCompensation" || key == "AutoNamePLTracksFromRec" || key == "AutoGroupLoopRecordedTakes")
        {
            auto o = engine.getRecordOptions();
            (key == "AutoNamePLTracksFromRec" ? o.autoNameTracks : key == "AutoGroupLoopRecordedTakes" ? o.groupLoopTakes
             : key == "askWhatToRecord" ? o.askWhatToRecord : key == "recordNotes" ? o.recordNotes : key == "recordAudio" ? o.recordAudio
             : key == "lowLatencyRecording" ? o.lowLatencyRecording : key == "recLatencyCompensation" ? o.latencyCompensation
             : key == "disarmOnStop" ? o.disarmOnStop : key == "recordOffOnStop" ? o.recordOffOnStop : key == "unarmAfterRender" ? o.unarmAfterRender
             : key == "renderAutoClip"                                                                                         ? o.autoCreateClip
                                                                                                                                  : o.startsPlayback) = on;
            engine.setRecordOptions (o);
        }
        else if (key == "recordAutomation" || key == "recordQuantiseAutomation" || key == "recordClips")
        {
            auto o = engine.getRecordOptions();
            (key == "recordAutomation" ? o.recordAutomation : key == "recordClips" ? o.recordClips : o.quantiseAutomation) = on;
            engine.setRecordOptions (o);
        }
        else if (key == "recordToStepSequencer" || key == "recordingMarkers" || key == "recordNoteEnd")
        {
            auto o = engine.getRecordOptions();
            if (key == "recordNoteEnd")
                o.noteEnd = (NoteEnd) juce::jlimit (0, 2, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue());
            else
                (key == "recordToStepSequencer" ? o.toStepSequencer : o.recordingMarkers) = on;
            engine.setRecordOptions (o);
        }
        else if (key == "recordCatchWindow" || key == "recordCompensateOutput") // (round 170d)
        {
            auto o = engine.getRecordOptions();
            const auto v = line.fromFirstOccurrenceOf ("=", false, false).trim().getLargeIntValue();
            if (key == "recordCatchWindow")
                o.catchWindow = juce::jlimit<std::int64_t> (0, ppq, v);
            else
                o.compensateOutput = v != 0;
            engine.setRecordOptions (o);
        }
        else if (key == "recordPunchLoop" || key == "recordPunchEnds" || key == "recordPreRoll" || key == "recordPostRoll" || key == "recordLoop" || key == "recordLastPassPlays"
                 || key == "waitOnlyWhenRecording" || key == "waitRespectFilter")
        {
            auto o = engine.getRecordOptions();
            const auto v = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue();
            if (key == "waitOnlyWhenRecording") // round 190ld
                o.waitOnlyWhenRecording = v != 0;
            else if (key == "waitRespectFilter")
                o.waitRespectFilter = v != 0;
            else if (key == "recordPunchLoop")
                o.punchLoopRegion = v != 0;
            else if (key == "recordPunchEnds") // round 190lx (DL-61): 1 = in, 2 = out (none: both, the one switch's punch)
                o.punchIn = (v & 1) != 0 || (v & 3) == 0, o.punchOut = (v & 2) != 0 || (v & 3) == 0;
            else if (key == "recordLoop")
                o.loopRecord = v != 0;
            else if (key == "recordLastPassPlays")
                o.lastLoopPassPlays = v != 0;
            else
                (key == "recordPreRoll" ? o.preRollBars : o.postRollBars) = juce::jlimit (0, 8, v);
            engine.setRecordOptions (o);
        }
        else if (key == juce::String (countin::onKey.data()) || key == juce::String (countin::lengthKey.data())) // (issue #152)
        {
            auto o = engine.getRecordOptions();
            countin::readSetting (key.toStdString(), line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue(), o.countInBars, o.countInLength);
            engine.setRecordOptions (o);
            refreshRecordOptionButtons();
        }
        else if (key == "metronomeOn") // (issue #152)
        {
            engine.getTransport().metronome.store (on);
            refreshModeButton();
        }
        else if (key == "recordQuantiseStarts")
        {
            recordQuantiseOn = on;
            updateRecordQuantise();
        }
        else if (NewProjectDefaults::ownsKey (key.toStdString())) // (issue #170: newLinkTracks was missing from this list)
            newProjectDefaults().readKey (key.toStdString(), line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
        else if (key == "mixerWaveforms") // round 190lr (DF-60)
            MixerStrips::meterWaveforms = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue() != 0;
        else if (key == "mixerInspectorLeft") // round 190zp-c (C-mixer fdec81)
            MixerComponent::inspectorLeft = line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue() != 0;
        else if (key == "mixerUsedOnly")
            MixerStrips::showUsedOnly = on;
        else if (key == "mixerPeakValues") // round 190qh (D2-VF5)
            MixerStrips::showPeakValues = on;
        else if (key == "mixerCorrelation") // round 190qh (D2-MX3)
            MixerStrips::showCorrelation = on;
        else if (key == "audioEditorWheelScrolls") // round 190ld's View › "Wheel scrolls (LYNX)", kept since rollup 0.1.32 step 2
            audioEditorWheelScrollsLynx() = on;
        else if (key == "audioEditorAlternateUndo") // round 190zg (D6 of round 190zb): off = FL Edison's Ctrl+Z toggle
            undokeys::audioEditorFollowsAlternate() = on;
        else if (key == "audioEditorLargeUndo") // round 190zg (D6 of round 190zb): off = FL Edison's unticked start
            setAudioEditorLargeUndoDefault (on);
        else if (key == "mixerLoudness") // round 190am (also starts the measurement)
            mixer.getStripsForSnapshot().setShowLoudness (on);
        else if (key == "mixerLoudnessSimple") // round 190y1: the Simple layout's own switch (on by default)
            mixer.getStripsForSnapshot().setShowLoudnessSimple (on);
        else if (key == "mixerPhase") // round 190y1: the phase panel beside the Master
            mixer.getStripsForSnapshot().setShowPhase (on);
        else if (key == "mixerGoniometer")
            mixer.getStripsForSnapshot().setPhaseGoniometer (on);
        else if (key == "grossBeatFlLocator") // round 190jd: Gross Beat's locator in FL's colours
            gblocator::setFlStyle (on);
        else if (key == "mixerStripInserts") // round 190io (issue #154 part 2)
            mixer.getStripsForSnapshot().setShowStripInserts (on);
        else if (key == "mixerKeepLostLinks")
            MixerStrips::keepLostLinks = on;
        else if (key == "mixerFollowPlaylist")
            MixerStrips::followPlaylist = on;
        else if (key == "mixerLayout") // FL's FXViewMode numbering (issue #52)
        {
            MixerStrips::layout = mixerlayout::parse (line.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
            mixer.getStripsForSnapshot().updateSize();
        }
        else if (key == "quantizeSongJumps")
            engine.quantizeSongJumps.store (juce::jlimit (0, 5, line.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()));
    }
    alternateUndo = undoSetting.alternate;
    undokeys::sessionAlternateMode() = alternateUndo; // round 190zb_c: the audio editor's Ctrl+Z / Ctrl+Alt+Z follow it

    startup = StartupOptions::load();
    browser.refreshPreviewVolume();
    applyRoutingCables(); // (round 190sw, issue #292)
    if (macMenu != nullptr)
        applyMacMenu(); // (round 190sw, issue #322)
}

// Issue #292 (round 190sw): the routing cables' gutter shows while its extra is on (PlaylistArea gives it the Playlist's
// left edge; hidden, it takes no width and paints nothing)
void MainComponent::applyRoutingCables()
{
    if (routingCables.isVisible() == routecables::on)
        return;
    routingCables.setVisible (routecables::on);
    playlistArea.cablesChanged();
    playlist.repaint();
}

void MainComponent::saveUiSettings()
{
    if (! persistent)
        return;

    const auto clipLaunchNow = layoutStyle == layoutstyle::Style::clipLaunch; // (round 190yl: each value of its own layout)
    const auto text = juce::String ("typingPiano=" + juce::String ((clipLaunchNow ? typingPianoElsewhere : typingPiano) ? 1 : 0)
                                    + "\ntypingPianoClipLaunch=" + juce::String ((clipLaunchNow ? typingPiano : typingPianoClipLaunch) ? 1 : 0)
                                    + "\ntypingOctave=" + juce::String (typingOctave)
                                      + "\ntypingRoot=" + juce::String (typingRoot)
                                      + "\ntypingLayout=" + juce::String (keys::typingpiano::layoutName (typingLayout)) + "\nkeepEditorsOpen="
                                      + juce::String (ChannelRackComponent::keepEditorsOpen ? 1 : 0)
                                      + "\nselFirstChanPatChanges=" + juce::String (ChannelRackComponent::selectFirstChannelWithNotes ? 1 : 0)
                                      + "\nprPaintMode=" + juce::String (PianoRollComponent::monophonicPainting ? 1 : 0)
                                      + "\naltMeterScale=" + juce::String (meterscale::alternate() ? 1 : 0)
                                      + "\nnewTrackSlots=" + juce::String (mixerops::newTrackSlots())
                                      + "\nprPreviewPlaying=" + juce::String (PianoRollComponent::previewWhilePlaying ? 1 : 0)
                                      + "\nlimitEditors=" + juce::String (editorlimit::enabled() ? 1 : 0)
                                      + "\nsampleAccurateAutomation=" + juce::String (sampleAccurateAutomation() ? 1 : 0)
                                      + "\ndetachNewPlugins=" + juce::String (engine.detachesNewPlugins() ? 1 : 0)
                                      + "\nautoSelectLinked=" + juce::String (ChannelRackComponent::autoSelectLinked ? 1 : 0)
                                      + "\nextendedHint=" + juce::String (extendedHint != nullptr ? 1 : 0)
                                      + "\nextendedHintAt=" + juce::String (extendedHintOffset.x) + "," + juce::String (extendedHintOffset.y)
                                      + "\neditorsInMain=" + juce::String (editorsInMainWindowSetting() ? 1 : 0)
                                      + "\nmuteRemovedSteps=" + juce::String (ChannelRackComponent::muteRemovedSteps ? 1 : 0)
                                      + "\nrackMixerSelectors=" + juce::String (ChannelRackComponent::showMixerSelectors ? 1 : 0)
                                      + "\nrackNameAlignLeft=" + juce::String (ChannelRackComponent::nameAlignLeft ? 1 : 0)
                                      + "\nrackButtonWidth=" + juce::String (ChannelRackComponent::buttonWidthPercent)
                                      + "\nrackPreviewMute=" + juce::String (ChannelRackComponent::previewMuteButton ? 1 : 0)
                                      + "\nrackFocusOnPlayback=" + juce::String (ChannelRackComponent::focusOnPlayback ? 1 : 0)
                                      + "\nrackAutoResize=" + juce::String (ChannelRackComponent::autoResize)
                                      + "\ntapperApplyTempo=" + juce::String (tempoTapperApplyTempo() ? 1 : 0)
                                      + "\nnotesMode=" + juce::String (NotesPanel::lastMode) + "\nnotesFloating=" + juce::String (NotesPanel::lastFloating ? 1 : 0)
                                      + "\naudioTrackControls=" + juce::String (PlaylistComponent::showAudioTrackControls ? 1 : 0)
                                      + "\naudioTrackLevels=" + juce::String (PlaylistComponent::showAudioTrackLevels ? 1 : 0)
                                      + "\ninstrumentTrackLevels=" + juce::String (PlaylistComponent::showInstrumentTrackLevels ? 1 : 0)
                                      + "\nhideCollapsedGroups=" + juce::String (PlaylistComponent::hideCollapsedGroups ? 1 : 0)
                                      + "\nshowHiddenTracks=" + juce::String (PlaylistComponent::showHiddenTracks ? 1 : 0)
                                      + "\nfadePreviews=" + juce::String (PlaylistComponent::showFadePreviews ? 1 : 0)
                                      + "\nkeepLabels=" + juce::String (keeplabels::on ? 1 : 0)
                                      + "\nshadeFadedAudio=" + juce::String (PlaylistComponent::shadeFadedAudio ? 1 : 0)
                                      + "\ndimUnselectedTracks=" + juce::String (PlaylistComponent::dimUnselectedTracks ? 1 : 0)
                                      + "\ndarkenMutedTracks=" + juce::String (PlaylistComponent::darkenMutedTracks ? 1 : 0)
                                      + "\nroutingHints=" + juce::String (PlaylistComponent::routingHints ? 1 : 0)
                                      + "\nmacMenuBar=" + juce::String ((int) macmenu::mode()) // (issue #322, round 190sw)
                                      + "\nautomationLanes=" + juce::String (autolanes::shown() ? 1 : 0)
                                      + "\ntrackInserts=" + juce::String (PlaylistComponent::showTrackInserts ? 1 : 0)
                                      + workflowextras::uiOptionsText() // round 190iu
                                      + "\npickerPanel=" + juce::String (pickerPanelOn ? 1 : 0)
                                      + "\npickerShowEmpty=" + juce::String (PatternPicker::showEmptyPatterns ? 1 : 0) // (round 190yq)
                                      + "\ntrackerHex=" + juce::String (TrackerComponent::hex ? 1 : 0) // (round 190nw)
                                      + "\nsettingsPage=" + juce::String (lastSettingsPage) // (round 190zc, fa0196)
                                      + "\ntrackerOctave=" + juce::String (TrackerComponent::octave)
                                      + "\ntrackerStep=" + juce::String (TrackerComponent::editStep)
                                      + "\ntrackerFollow=" + juce::String (TrackerComponent::follow ? 1 : 0)
                                      + "\nalternateUndo=" + juce::String (alternateUndo ? 1 : 0) // (read by older versions)
                                      + "\nalternateUndoMode=" + juce::String (alternateUndo ? 1 : 0)
                                      + "\nknobWheel=" + juce::String (knobwheel::mode()) // (issue #302, round 190sr)
                                      + "\neditPatternsIn="
                                      + juce::String (PlaylistComponent::editPatternsIn) + "\nsplash=" + juce::String (startup.splash ? 1 : 0)
                                      + "\nstartupSound=" + juce::String (startup.sound ? 1 : 0)
                                      + "\nwaveSpectral=" + juce::String (ui::WaveformCache::spectral ? 1 : 0)
                                      + "\nwaveStereo=" + juce::String (ui::WaveformCache::stereo ? 1 : 0)
                                      + "\nsamplerSpectrumView=" + juce::String (samplerpage::waveViews().spectrum ? 1 : 0)
                                      + "\nsamplerMultichannelView=" + juce::String (samplerpage::waveViews().multichannel ? 1 : 0)
                                      + "\nnoteNames=" + juce::String (notenames::currentStyle.load())
                                      + "\nnoteFlats=" + juce::String (notenames::currentFlats.load() ? 1 : 0)
                                      + "\npianoRollEveryKeyName=" + juce::String (notenames::everyKeyNamed() ? 1 : 0)
                                      + "\npianoRollKeyLabels=" + juce::String (notenames::keyLabels.load()) // (round 190vt)
                                      + "\npianoRollKeyLabelsWhite=" + juce::String (notenames::whiteKeysOnly.load() ? 1 : 0)
                                      + "\nrackPlayheadColumn=" + juce::String (ChannelRackComponent::playheadColumn.load() ? 1 : 0)
                                      + "\nrackStepsChannelColour=" + juce::String (ChannelRackComponent::stepsChannelColour.load() ? 1 : 0)
                                      + "\nrackCompletePreview=" + juce::String (ChannelRackComponent::completePreview.load() ? 1 : 0)
                                      + "\nreducedEffects=" + juce::String (skin::reducedEffects() ? 1 : 0)
                                      + "\nanimationRate=" + juce::String (ui::FrameTicker::rateLimit())
                                      + "\nbackgroundAnimationCap=" + juce::String (ui::FrameTicker::backgroundCap() ? 1 : 0)
                                      + "\nreduceMotion=" + juce::String ((int) ui::motion::reduce()) // (issue #520)
                                      + "\nuiAnimations=" + juce::String (ui::motion::reduce() == ui::motion::Reduce::on ? 0 : 1) // (older versions)
                                      + "\nartMotion=" + juce::String (skin::artMotion() ? 1 : 0)
                                      + "\npluginStyle=" + juce::String (skin::forcedStyle() < 0 ? "Automatic" : skin::styleName ((skin::Style) skin::forcedStyle()))
                                      + "\npluginStyleOverrides=" + skin::overridesToString()
                                      + "\nrememberSeekTime=" + juce::String (EditorGlobals::get().rememberSeek ? 1 : 0)
                                      + "\ncreateVariants=" + juce::String (EditorGlobals::get().createVariants ? 1 : 0)
                                      + "\nplLeftResizing=" + juce::String (EditorGlobals::get().leftResizing ? 1 : 0)
                                      + "\nplWheelNudging=" + juce::String (EditorGlobals::get().wheelNudging ? 1 : 0)
                                      + "\nplManualFades=" + juce::String (EditorGlobals::get().manualFades ? 1 : 0)
                                      + "\nplSnapFadeHandles=" + juce::String (EditorGlobals::get().snapFadeHandles ? 1 : 0)
                                      + (EditorGlobals::get().automationFollowsClips < 0 ? juce::String()
                                             : "\nplAutomationFollowsClips=" + juce::String (EditorGlobals::get().automationFollowsClips))
                                      + (EditorGlobals::get().followPausesOnEdit < 0 ? juce::String()
                                             : "\nfollowPausesOnEdit=" + juce::String (EditorGlobals::get().followPausesOnEdit))
                                      + "\nplMagicLasso=" + juce::String (EditorGlobals::get().magicLasso ? 1 : 0)
                                      + "\nprMagicLasso=" + juce::String (EditorGlobals::get().pianoRollMagicLasso ? 1 : 0)
                                      + "\ndropAudioOnHeaders=" + juce::String ((int) trackmodes::headerDropOptions().mode)
                                      + "\ndropLocksToContent=" + juce::String (trackmodes::headerDropOptions().lockToContent ? 1 : 0)
                                      + "\nselectTracksOnDrop=" + juce::String (trackmodes::headerDropOptions().selectTracks ? 1 : 0)
                                      + "\nprGridHighlights=" + juce::String (PianoRollComponent::gridHighlights ? 1 : 0)
                                      + "\nprBlackKeyRows=" + juce::String (PianoRollComponent::blackKeyRows ? 1 : 0)
                                      + "\nprShowChordName=" + juce::String (PianoRollComponent::showChordName ? 1 : 0)
                                      + "\nprShiftSelectInDraw=" + juce::String (PianoRollComponent::shiftSelectsInDraw ? 1 : 0)
                                      + "\nprDegreeSize=" + juce::String ((int) PianoRollComponent::degreeSize)
                                      + "\nprDegreeInversion=" + juce::String (PianoRollComponent::degreeInversion)
                                      + "\nprDegreeHear=" + juce::String (PianoRollComponent::degreeHear ? 1 : 0)
                                      + "\nchordFavourites=" + juce::String (modalhelp::favouritesText (ChordHelperPanel::favourites))
                                      + "\nchordPinnedFirst=" + juce::String (ChordHelperPanel::pinnedFirst ? 1 : 0)
                                      + "\nprSongBars=" + juce::String (PianoRollComponent::songBarsRuler ? 1 : 0)
                                      + "\nprGridContrast=" + juce::String (PianoRollComponent::gridContrast) // (round 190zx)
                                      + "\nprInvertGrid=" + juce::String (PianoRollComponent::invertGrid ? 1 : 0)
                                      + "\nprTimeSegments=" + juce::String (PianoRollComponent::timeSegments)
                                      + "\nprStackedLanesExtra=" + juce::String (PianoRollComponent::stackedLanesExtra ? 1 : 0)
                                      + "\nprStackedLanes=" + juce::String (PianoRollComponent::stackedLanesSaved)
                                      + "\npolyPrepareOnOpen=" + juce::String (PolyEditorWindows::prepareOnOpen ? 1 : 0)
                                      + "\nprKeyStyle=" + juce::String (PianoRollComponent::keyStyle == pianokeys::Style::piano ? 1 : 0) // (older builds)
                                      + "\nprKeyStyle2=" + juce::String ((int) PianoRollComponent::keyStyle)
                                      + "\naudioLogEnabled=" + juce::String (engine.getRollingLog().isEnabled() ? 1 : 0)
                                      + "\naudioLogSeconds=" + juce::String (engine.getRollingLog().lengthSeconds())
                                      + "\naudioLogPreEffects=" + juce::String (engine.getRollingLog().getPosition() == RollingAudioLog::Position::preEffects ? 1 : 0)
                                      + "\nchordDelayMs=" + juce::String ((std::int64_t) chordReadout.getDelayMs())
                                      + "\nchordRoman=" + juce::String (chordReadout.getOptions().roman ? 1 : 0)
                                      + "\nchordNearHint=" + juce::String (chordShowNearHint ? 1 : 0)
                                      + "\nkeyPanelFollowsStyle=" + juce::String (keyPanelFollowsStyle ? 1 : 0)
                                      + "\nlinkToggleFollowsStyle=" + juce::String (linkToggleFollowsStyle ? 1 : 0)
                                      + "\nstretchedClipsLoop=" + juce::String (stretchedClipsLoop() ? 1 : 0)
                                      + "\nautoClipsAtPlayback=" + juce::String (autoclipplace::atPlayback() ? 1 : 0)
                                      + "\ndisableTypingPriority=" + juce::String (pluginkeys::newPluginsHostFirst().load() ? 1 : 0)
                                      + "\nclipLaunchWorkflow=" + juce::String (layoutstyle::legacyClipLaunchFlag (layoutStyle) ? 1 : 0)
                                      + "\nlayoutStyle=" + layoutstyle::id (layoutStyle)
                                      + "\nlanesBeforeClipLaunch=" + juce::String (lanesBeforeClipLaunch ? 1 : 0)
                                      + "\ndetailHeight=" + juce::String (DetailView::preferredHeight)
                                      + "\ndetailShown=" + juce::String (DetailView::shownSetting ? 1 : 0)
                                      + "\nsceneTempoShown=" + juce::String (clipGridSceneTempoShown() ? 1 : 0)
                                      + "\nsceneSelectNext=" + juce::String (clipGridSelectNextOnLaunch() ? 1 : 0)
                                      + "\nclipSelectOnLaunch=" + juce::String (clipGridSelectOnLaunch() ? 1 : 0)
                                      + "\nsceneRecordOnLaunch=" + juce::String (clipGridRecordOnSceneLaunch() ? 1 : 0)
                                      + "\nclipGridClassicLook=" + juce::String (clipGridClassicLook() ? 1 : 0)
                                      + "\nsessionOverview=" + juce::String (clipGridOverviewShown() ? 1 : 0)
                                      + "\ntallLiveLanes=" + juce::String (playlistTallLiveLanes() ? 1 : 0)
                                      + "\ninfoViewShown=" + juce::String (DetailView::infoViewShown ? 1 : 0)
                                      + "\nsessionButtonRow=" + juce::String (sessionButtonRowShown ? 1 : 0)
                                      + "\nsimpleDockHeight=" + juce::String (SimpleDock::preferredHeight)
                                      + "\nsimpleDockShown=" + juce::String (SimpleDock::shownSetting ? 1 : 0)
                                      + "\nkeyboardMode=" + juce::String ((int) scalekeys::current().mode)
                                      + "\nkeyboardLock=" + juce::String (scalekeys::current().lockToKey ? 1 : 0)
                                      + "\nchordComplexity=" + juce::String ((int) scalekeys::current().complexity)
                                      + "\nchordSpread=" + juce::String ((int) scalekeys::current().spread)
                                      + "\nchordStrum=" + juce::String (scalekeys::current().strumMs)
                                      + "\nchordStrumDown=" + juce::String (scalekeys::current().strumDown ? 1 : 0)
                                      + "\nchordProjectSet=" + juce::String (scalekeys::current().projectChords ? 1 : 0)
                                      + "\ndetailDevices=" + juce::String (DetailView::devicesPage ? 1 : 0)
                                      + "\ndetailExtraWindowKey=" + juce::String (DetailView::extraWindowKey ? 1 : 0)
                                      + "\ndetailExtraSelectInMixer=" + juce::String (DetailView::extraSelectInMixer ? 1 : 0)
                                      + "\nalsSessionOnPlaylist=" + juce::String (AudioEngine::alsSessionOnPlaylist.load() ? 1 : 0)
                                      + "\nsimpleLargeControls=" + juce::String (ui::simplelook::largeControls() ? 1 : 0)
                                      + "\nsimpleProjectName=" + juce::String (ui::simplelook::projectNameShown() ? 1 : 0) // (round 190oo, O-4)
                                      + "\ntouchMode=" + juce::String (ui::touchmode::enabled() ? 1 : 0) // (round 190pm, P23)
                                      + "\ntouchModeAsked=" + juce::String (ui::touchmode::asked() ? 1 : 0)
                                      + "\ntouchModeLarge=" + juce::String (touchMadeLarge ? 1 : 0)
                                      + "\nfollowPlaylist=" + juce::String (EditorGlobals::get().isFollowing (false) ? 1 : 0)
                                      + "\nplaylistContinuousScroll=" + juce::String (EditorGlobals::get().isContinuousScroll() ? 1 : 0)
                                      + "\nfollowPianoRoll=" + juce::String (EditorGlobals::get().isFollowing (true) ? 1 : 0)
                                      + "\nfollowChannelRack=" + juce::String (EditorGlobals::get().isFollowingView (EditorGlobals::FollowView::channelRack) ? 1 : 0)
                                      + "\nfollowAudioEditor=" + juce::String (EditorGlobals::get().isFollowingView (EditorGlobals::FollowView::audioEditor) ? 1 : 0)
                                      + "\nscopeMode=" + juce::String (toolbar::OutputMonitor::mode)
                                      + "\nscopeStereo=" + juce::String (toolbar::OutputMonitor::stereoScope ? 1 : 0)
                                      + "\ncpuRefresh=" + juce::String (toolbar::PerformanceMeter::refresh)
                                      + "\ncpuView=" + juce::String (toolbar::PerformanceMeter::secondView)
                                      + "\ntoolbarGroups=" + juce::String (toolbarLayout.orderToString())
                                      + "\ntoolbarIcons=" + toolbarlayout::Layout::iconSizeId (toolbarLayout.iconSize)
                                      + "\nuiScale=" + juce::String (toolbarLayout.uiScale)
                                      + "\nmenuDensity=" + juce::String (theme::menus::compact() ? "compact" : "comfortable")
                                      + "\ntoolbarSeparators=" + juce::String (toolbarLayout.separators ? 1 : 0)
                                      + "\ntoolbarVisible=" + juce::String (toolbarLayout.visible ? 1 : 0)
                                      + "\ntoolbarOneRow=" + juce::String (toolbarLayout.oneRow ? 1 : 0)
                                      + "\ntoolbarGrouped=" + juce::String (toolbarLayout.grouped ? 1 : 0)
                                      + "\ntoolbarWidths=" + juce::String (toolbarlayout::widthsToString (toolbarLayout)) // (round 190ss)
                                      + "\ntoolbarPins=" + lynx::utf8text::toJuce (toolbarlayout::pinsToString (toolbarLayout.pins))
                                      + "\ntoolbarPinOptions=" + lynx::utf8text::toJuce (toolbarlayout::pinOptionsToString (toolbarLayout)) // (round 190xm)
                                      + "\nautosaveMinutes=" + juce::String (autosaveMinutes) + "\nautosaveKeep=" + juce::String (autosaveKeep)
                                      + (autosaveBeforeRisky ? juce::String ("\nautosaveBeforeRisky=1") : juce::String()) // (round 190yw)
                                      + (PlaylistComponent::editPatternsScroll ? juce::String ("\neditPatternsScroll=1") : juce::String()) // (round 190zp-c)
                                      + "\naskUnusedRecordings=" + juce::String (askUnusedRecordings ? 1 : 0)
                                      + "\naskSaveWindow=" + juce::String (askSaveWindow ? 1 : 0)
                                      + "\nmessagesHidden=" + messages::hiddenList()
                                      + "\nbackupWaitsForQuiet=" + juce::String (backupWaitsForQuiet ? 1 : 0)
                                      + "\nbackupLongestWait=" + juce::String (backupLongestWaitMinutes)
                                      + "\nhoverValues=" + juce::String (hoverValues ? 1 : 0)
                                      + "\nundoLevels=" + juce::String (engine.getUndoLevels())
                                      + "\nmetronomeVolume=" + juce::String (engine.getTransport().metronomeVolume.load(), 2)
                                      + "\nmetronomeSoundFl=" + juce::String (metronome::clampSound (engine.getTransport().metronomeSound.load()))
                                      + "\nmetronomeOnlyRec=" + juce::String (engine.getTransport().metronomeOnlyRecording.load() ? 1 : 0)
                                      + "\ntapStartsPlayback=" + juce::String (tapStartsPlayback ? 1 : 0)
                                      + "\nmetronomeTrack=" + juce::String (engine.getTransport().metronomeTrack.load())
                                      + "\nplayTruncatedOnTransport=" + juce::String (engine.getTransport().playTruncatedOnTransport.load() ? 1 : 0)
                                      + "\nresetPluginsOnTransport=" + juce::String (engine.getTransport().resetPluginsOnTransport.load() ? 1 : 0)
                                      + juce::String (flsettings::serialise())
                                      + "\nrenderAhead=" + juce::String (renderAheadOption().load() ? 1 : 0)
                                      + "\npreviewVolume=" + juce::String (engine.getPreviewVolume(), 2)
                                      + "\npreviewInTime=" + juce::String (engine.isPreviewInTime() ? 1 : 0)
                                      + "\nbrowserAutoPreview=" + juce::String (BrowserComponent::autoPreview ? 1 : 0)
                                      + "\nbrowserAutoHide=" + juce::String (BrowserComponent::autoHide ? 1 : 0)
                                      + "\neditorVolume=" + juce::String (engine.getEditorVolume(), 2)
                                      + "\nrackPianoRollView=" + juce::String (rack.isPianoRollView() ? 1 : 0)
                                      + "\naskWhatToRecord=" + juce::String (engine.getRecordOptions().askWhatToRecord ? 1 : 0)
                                      + "\nrecordNotes=" + juce::String (engine.getRecordOptions().recordNotes ? 1 : 0)
                                      + "\nrecordAudio=" + juce::String (engine.getRecordOptions().recordAudio ? 1 : 0)
                                      + "\nrecordStartsPlayback=" + juce::String (engine.getRecordOptions().startsPlayback ? 1 : 0)
                                      + "\ndisarmOnStop=" + juce::String (engine.getRecordOptions().disarmOnStop ? 1 : 0)
                                      + "\nlowLatencyRecording=" + juce::String (engine.getRecordOptions().lowLatencyRecording ? 1 : 0)
                                      + "\nrecordOffOnStop=" + juce::String (engine.getRecordOptions().recordOffOnStop ? 1 : 0)
                                      + "\nunarmAfterRender=" + juce::String (engine.getRecordOptions().unarmAfterRender ? 1 : 0)
                                      + "\nrenderAutoClip=" + juce::String (engine.getRecordOptions().autoCreateClip ? 1 : 0)
                                      + "\nrecLatencyCompensation=" + juce::String (engine.getRecordOptions().latencyCompensation ? 1 : 0)
                                      + "\nAutoNamePLTracksFromRec=" + juce::String (engine.getRecordOptions().autoNameTracks ? 1 : 0)
                                      + "\nAutoGroupLoopRecordedTakes=" + juce::String (engine.getRecordOptions().groupLoopTakes ? 1 : 0)
                                      + "\nrecordQuantiseStarts=" + juce::String (recordQuantiseOn ? 1 : 0)
                                      + "\nrecordNoteEnd=" + juce::String ((int) engine.getRecordOptions().noteEnd)
                                      + "\nrecordToStepSequencer=" + juce::String (engine.getRecordOptions().toStepSequencer ? 1 : 0)
                                      + "\nrecordingMarkers=" + juce::String (engine.getRecordOptions().recordingMarkers ? 1 : 0)
                                      + "\nrecordAutomation=" + juce::String (engine.getRecordOptions().recordAutomation ? 1 : 0)
                                      + "\nrecordClips=" + juce::String (engine.getRecordOptions().recordClips ? 1 : 0)
                                      + "\nrecordQuantiseAutomation=" + juce::String (engine.getRecordOptions().quantiseAutomation ? 1 : 0)
                                      + "\nrecordPunchLoop=" + juce::String (engine.getRecordOptions().punchLoopRegion ? 1 : 0)
                                      + "\nrecordPunchEnds=" + juce::String ((engine.getRecordOptions().punchIn ? 1 : 0) | (engine.getRecordOptions().punchOut ? 2 : 0))
                                      + "\nrecordLoop=" + juce::String (engine.getRecordOptions().loopRecord ? 1 : 0)
                                      + "\nrecordLastPassPlays=" + juce::String (engine.getRecordOptions().lastLoopPassPlays ? 1 : 0)
                                      + "\nwaitOnlyWhenRecording=" + juce::String (engine.getRecordOptions().waitOnlyWhenRecording ? 1 : 0)
                                      + "\nwaitRespectFilter=" + juce::String (engine.getRecordOptions().waitRespectFilter ? 1 : 0)
                                      + "\nrecordBlend=" + juce::String (engine.getRecordOptions().mode == RecordMode::overdub ? 1 : 0)
                                      + "\nrecordPreRoll=" + juce::String (engine.getRecordOptions().preRollBars)
                                      // FL's precount switch and duration, and the metronome switch (issue #152)
                                      + "\n" + juce::String (countin::onKey.data()) + "=" + juce::String (engine.getRecordOptions().countInBars > 0 ? 1 : 0)
                                      + "\n" + juce::String (countin::lengthKey.data()) + "=" + juce::String (engine.getRecordOptions().countInLength)
                                      + "\nmetronomeOn=" + juce::String (engine.getTransport().metronome.load() ? 1 : 0)
                                      + "\nrecordCatchWindow=" + juce::String (engine.getRecordOptions().catchWindow)
                                      + "\nrecordCompensateOutput=" + juce::String (engine.getRecordOptions().compensateOutput ? 1 : 0)
                                      + "\nrecordPostRoll=" + juce::String (engine.getRecordOptions().postRollBars) + "\nmixerUsedOnly=" + juce::String (MixerStrips::showUsedOnly ? 1 : 0) + "\nmixerWaveforms=" + juce::String (MixerStrips::meterWaveforms ? 1 : 0) + "\nmixerInspectorLeft=" + juce::String (MixerComponent::inspectorLeft ? 1 : 0) + "\nmixerPeakValues=" + juce::String (MixerStrips::showPeakValues ? 1 : 0) + "\nmixerCorrelation=" + juce::String (MixerStrips::showCorrelation ? 1 : 0) + "\naudioEditorWheelScrolls=" + juce::String (audioEditorWheelScrollsLynx() ? 1 : 0) + "\naudioEditorAlternateUndo=" + juce::String (undokeys::audioEditorFollowsAlternate() ? 1 : 0) + "\naudioEditorLargeUndo=" + juce::String (audioEditorLargeUndoDefault() ? 1 : 0) + "\nmixerLoudness=" + juce::String (MixerStrips::showLoudness ? 1 : 0) + "\nmixerLoudnessSimple=" + juce::String (MixerStrips::showLoudnessSimple ? 1 : 0) + "\nmixerPhase=" + juce::String (MixerStrips::showPhase ? 1 : 0) + "\nmixerGoniometer=" + juce::String (MixerStrips::phaseGoniometer ? 1 : 0) + "\nmixerStripInserts=" + juce::String (MixerStrips::showStripInserts ? 1 : 0) + "\ngrossBeatFlLocator=" + juce::String (gblocator::flStyle() ? 1 : 0) + "\nmixerKeepLostLinks=" + juce::String (MixerStrips::keepLostLinks ? 1 : 0) + "\nmixerFollowPlaylist=" + juce::String (MixerStrips::followPlaylist ? 1 : 0) + "\nmixerLayout=" + juce::String ((int) MixerStrips::layout)
                                      + "\nquantizeSongJumps=" + juce::String (engine.quantizeSongJumps.load()) + "\n"
                                      + juce::String (newProjectDefaults().toText()));
    // round 190qk (core/ExtrasDefaults.h): the LYNX extras the user set, so the others follow a new default
    // round 191a (M-saveLoad 00d385): written off the message thread (safewrite::LaterWriter: the newest text ~0.3 s after
    // the last change, checked as before). A setting changed while a playing project is saved waited here on the disk's
    // journal behind the project's write. loadUiSettings and the close (workspace.saveState (true)) wait for it.
    safewrite::replaceWithTextLater (uiSettingsFile(), text + juce::String (extras::noteUserChoices (text.toStdString())));
}

// --- transport -----------------------------------------------------------------------------------

void MainComponent::playStop()
{
    auto& transport = engine.getTransport();

    if (engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting()) // pressed again: cancel
    {
        engine.stop();
        return;
    }

    if (transport.playing.load())
    {
        // back to the remembered position: the last ruler click, else where playback started (FL, issue #169)
        const auto back = stopReturn (false, true);
        stoppedAtTicks = transport.positionTicks.load(); // (round 190ld: Live's Shift+Space continues from here)
        engine.stop();
        engine.seek ((double) back);
        playStartTicks = (double) back;
        transportPaused = false;
    }
    else
    {
        // round 190yl (190vp OWNER-Q 12, owner decision D6): in the Simple layout, with the song stopped, Space first ends
        // a sounding preview (Browser, Loops, a sound row, Loop Starter); the next Space plays the song. The Pattern and
        // Clip-launch layouts keep FL's / Live's Space (the song starts, the preview goes on until it ends)
        if (layoutStyle == layoutstyle::Style::simple && engine.getPreviewPosition() >= 0.0)
        {
            engine.previewFile (juce::File());
            ui::postHint ({ tr ("Preview stopped. Space again plays the song."), {}, false, false }, 1500);
            return;
        }
        notePlayStart (transportPaused);
        transportPaused = false;
        engine.startPlayback();
        // round 190np: Play in Song mode with an empty Playlist (the Pattern layout) is a confusion signal: one tip. Not while
        // recording (round 190rj): a first take into an empty Playlist is what Song mode is for
        if (onboardingOn && ! engine.isRecording() && onboarding::songModeEmptySignal (engine.getSong().mode == PlayMode::song, engine.getSong(), layoutStyle))
            maybeShowTip (onboarding::Tip::songModeEmpty, &songModeButton);
    }
}

void MainComponent::playPause()
{
    if (engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting())
    {
        engine.stop();
        transportPaused = true; // (FL's pause keeps the position and the mark)
    }
    else
    {
        notePlayStart (transportPaused);
        transportPaused = false;
        engine.startPlayback();
    }
}

double MainComponent::positionToStartFrom() const
{
    const auto& transport = engine.getTransport();
    if (const auto pending = transport.seekRequest.load(); pending >= 0.0)
        return pending; // a ruler click a moment ago: the audio thread hasn't moved there yet
    return transport.positionTicks.load();
}

void MainComponent::notePlayStart (bool resume)
{
    playStartTicks = positionToStartFrom();
    if (resume && returnTicks >= 0.0)
        return; // a resume after a pause: the mark stays (FL)
    returnTicks = playStartTicks;
    returnSongMode = engine.getSong().mode == PlayMode::song;
    seekClicksSeen = EditorGlobals::get().seekMarkSerial; // (the click that put the position here is this start)
}

void MainComponent::forgetSeekMark()
{
    auto& globals = EditorGlobals::get();
    globals.seekMark = -1;
    seekClicksSeen = globals.seekMarkSerial;
    returnTicks = -1.0;
    transportPaused = false;
}

std::int64_t MainComponent::stopReturn (bool alreadyStopped, bool spaceKey)
{
    auto& globals = EditorGlobals::get();
    if (globals.seekMarkSerial != seekClicksSeen && globals.seekMark >= 0) // a ruler click, also one made while playing
    {
        seekClicksSeen = globals.seekMarkSerial;
        returnTicks = (double) globals.seekMark;
        returnSongMode = globals.seekMarkSongMode;
    }
    const auto songMode = engine.getSong().mode == PlayMode::song;
    const auto mark = returnTicks >= 0.0 && returnSongMode == songMode ? (std::int64_t) std::llround (returnTicks) : (std::int64_t) -1;
    const auto start = returnSongMode == songMode ? (std::int64_t) std::llround (playStartTicks) : (std::int64_t) 0;
    const auto target = transportedit::stopReturnTarget (alreadyStopped, globals.rememberSeek, spaceKey, mark, start);
    if (alreadyStopped) // FL's second Stop: the start, and the mark is forgotten
    {
        returnTicks = -1.0;
        globals.seekMark = -1;
        seekClicksSeen = globals.seekMarkSerial;
    }
    return target;
}

void MainComponent::playFromStart()
{
    // FL 2026's Shift+Space (measured in FL, issue #11): playing, recording, waiting or counting in -> stop at the start
    // of the time selection (Song mode) or else of the song / pattern; stopped -> play from the current position, as
    // Space does (a later Space goes back there).
    const auto wasPlaying = engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting();
    if (! wasPlaying)
    {
        playStop();
        return;
    }

    engine.stop();
    transportPaused = false;
    const auto& song = engine.getSong();
    const auto range = engine.patternRange(); // (Pattern mode: the Piano roll's time selection plays, round 192e)
    const auto target = song.mode == PlayMode::pattern && range.active() ? range.from
                                                                         : transportedit::shiftSpaceStopTarget (song.mode == PlayMode::song, song.hasLoop(), song.loopStart);
    if (target > 0)
        engine.seek ((double) target);
    else
        engine.rewind();
    playStartTicks = (double) target;
}

void MainComponent::moveToStart()
{
    // issue #195, FL's Home ("Move playback marker to start", core/TransportEdit.h): the start of the song or pattern,
    // playing or stopped; it is the mark a later Stop goes back to, as a ruler click there would be (issue #169)
    const auto songMode = engine.getSong().mode == PlayMode::song;
    EditorGlobals::get().markSeek (0, songMode);
    const auto playing = engine.getTransport().playing.load();
    engine.seek (0.0);
    if (! playing)
    {
        playStartTicks = 0.0;
        transportPaused = false;
    }
}

void MainComponent::stopAndRewind (bool toStart)
{
    // Stop while nothing plays (the second press, or a double click) goes back to the very start even when
    // "Remember seek time" sends the first Stop to the ruler mark (round 162, issue #9)
    // (paused is not stopped: FL's Stop after a pause (transport state 2) still goes back to the seek mark, issue #169)
    const auto alreadyStopped = toStart || ! (transportPaused || engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting());
    const auto back = stopReturn (alreadyStopped, false); // (issue #169: FL's seek mark, Pattern mode too)
    if (! (transportPaused || engine.getTransport().playing.load() || engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting()))
        engine.stopWhileStopped(); // (round 190jl: FL's "Send all notes off" on a Stop while stopped)
    engine.stop();
    transportPaused = false;
    // FL: the transport's Stop also ends a Browser sample preview (issue #11)
    browser.stopPreview(); // (the engine's one preview voice: the Sample browser window's preview stops too)

    // round 190jj (Simple, BandLab: "After Stop, the playhead jumps back to where recording started"): the first Stop after
    // a take goes to its start
    if (simpleRecordStart >= 0.0 && ! alreadyStopped && toolbarlayout::transportStates (toolbarLook).stopWhilePlaying)
    {
        const auto start = simpleRecordStart;
        simpleRecordStart = -1.0;
        engine.seek (start);
        playStartTicks = start;
        return;
    }
    simpleRecordStart = -1.0;

    if (back > 0) // "Remember seek time": back to the position clicked on a ruler, or where playback started
        engine.seek ((double) back);
    else
        engine.rewind();

    playStartTicks = (double) back;
}

void MainComponent::showStopMenu()
{
    auto& globals = EditorGlobals::get();
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Stop"));
    menu.addItem (tr ("Remember seek time: Stop goes back to the position clicked on the Playlist ruler"), true, globals.rememberSeek, [this] {
        EditorGlobals::get().rememberSeek = ! EditorGlobals::get().rememberSeek;
        saveUiSettings();
    });
    menu.addSeparator();
    menu.addItem (tr ("All notes off (panic)") + "\t" + tr ("double-click"), [this] { engine.panic(); });
    menu.addItem (tr ("Back to the start"), [this] { stopAndRewind (true); });
    // issue #195: the LYNX extra beside FL's Home (Settings › LYNX extras, the same switch)
    menu.addSeparator();
    menu.addItem (tr ("W moves the playback marker to the start (as Home)"), true, transportedit::wGoesToStart(),
                  [] { workflowextras::setExtra ("transport.wToStart", ! transportedit::wGoesToStart()); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&stopButton));
}

void MainComponent::toggleMode()
{
    engine.editSong ([] (Song& s) { s.mode = s.mode == PlayMode::song ? PlayMode::pattern : PlayMode::song; }, false);
}

// --- panels --------------------------------------------------------------------------------------

void MainComponent::togglePanel (Panel panel)
{
    workspace.toggle (panel);
    if (panel == Panel::channelRack && workspace.isPanelVisible (panel)) // issue #246: Track-only mode lets it open
        workflowextras::channelRackOpened();
    refreshPanelButtons();
}

void MainComponent::fitChannelRack (bool width)
{
    rack.updateSize();
    const auto scrollbar = rackViewport.getScrollBarThickness();
    // compact like FL's rack: one bar of steps is shown, longer patterns scroll sideways, so the rack does not cover
    // the Playlist after a project with long patterns is opened (round 190xt, audit UX-channelRack-A01 / C01: FL 2026
    // opens Thief's rack 16 steps wide with a horizontal scroll bar, design190ia/shots/ref/fl-channelrack.png; LYNX
    // fitted two bars, ~890 px over the Playlist at 1600 px)
    // and never past the desktop's right edge from where the rack is (the default layout keeps the Playlist's track
    // names uncovered on a small desktop, round 167v)
    const auto maxWidth = juce::jmin (juce::jmax (300, workspace.getWidth() - 16 - workspace.getPanelBounds (Panel::channelRack).getX() - scrollbar - 8), rack.widthForSteps (16));
    const auto contentWidth = juce::jmin (rack.naturalWidth(), maxWidth); // the ghost steps only fill a wider rack
    const auto needsHorizontal = rack.naturalWidth() > contentWidth;
    // round 190zg-b (rack-0103): FL's Auto resize › Maximum height: the desktop's height (fitPanelContent keeps it inside)
    const auto height = ChannelRackComponent::autoResize == ChannelRackComponent::autoResizeMaximum ? workspace.getHeight()
                                                                                                     : rack.getHeight() + (needsHorizontal ? scrollbar : 0);
    workspace.fitPanelContent (Panel::channelRack, width ? contentWidth + scrollbar : 0, height);
    fittedChannelCount = (int) engine.getSong().channels.size();
}

void MainComponent::showPanel (Panel panel)
{
    workspace.show (panel);
    if (panel == Panel::channelRack) // issue #246: Track-only mode lets it open
        workflowextras::channelRackOpened();
    refreshPanelButtons();
}

void MainComponent::showWindowsTip()
{
    const auto counter = PluginHost::settingsFolder().getChildFile ("windows-tip.txt");
    const auto shown = counter.existsAsFile() ? counter.loadFileAsString().trim().getIntValue() : 0;
    if (shown >= 3)
        return;
    // round 191a (M-saveLoad 00d385): off the message thread. This tip's timer fires a few seconds after the start, often
    // while the first save of a playing project is being written; the checked write (flushed to the disk) then waited on
    // the disk's journal behind the project's write: the message thread stalled 4.8 s in one run, 23 s in another
    safewrite::replaceWithTextLater (counter, juce::String (shown + 1)); // (round 190zs-B: read at the next start only; no fsync here)

    auto key = [this] (Panel p) {
        const auto chords = keyMap.chordsFor (panelAction (p));
        return chords.empty() ? juce::String() : "[" + juce::String (keys::toString (chords.front())) + "] ";
    };
    ui::Hint hint;
    hint.text = tr ("Windows: {0}Playlist  {1}Channel Rack  {2}Piano Roll  {3}Mixer  {4}Browser  (or the window buttons in the toolbar; again: hide)",
                    { key (Panel::playlist), key (Panel::channelRack), key (Panel::pianoRoll), key (Panel::mixer), key (Panel::browser) });
    ui::postHint (hint, 15000);
}

void MainComponent::refreshPanelButtons()
{
    for (int i = 0; i < workspace::panelCount; ++i)
        panelButtons[(std::size_t) i].setToggleState (workspace.isPanelVisible ((Panel) i), juce::dontSendNotification);
}

void MainComponent::openPianoRoll()
{
    showPanel (Panel::pianoRoll);
    pianoRoll.scrollToNotes();
}

void MainComponent::openPianoRollAt (double patternTick)
{
    // round 190zp-c: the Playlist menu's Edit patterns in › Scroll to position (FL's start time, see
    // PlaylistComponent::openClipSource): the zoom stays (no fit to the whole pattern, which would leave nothing to
    // scroll) and the view starts at that tick; -1 = FL's usual opening
    if (patternTick < 0.0)
    {
        openPianoRoll();
        return;
    }
    showPanel (Panel::pianoRoll);
    pianoRoll.scrollToNotes (false);
    pianoRoll.centreOnTick (patternTick, 0.0);
}

void MainComponent::saveLayoutAs()
{
    auto* window = new juce::AlertWindow (tr ("Save layout as"), tr ("Name of the layout:"), juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", tr ("My layout"));
    window->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result) {
                                 const auto name = window->getTextEditorContents ("name").trim();
                                 if (result == 1 && name.isNotEmpty())
                                     workspace.saveLayoutAs (name);
                             }),
                             true);
    keepAboveMainWindow (*window);
}

juce::PopupMenu MainComponent::layoutsMenu()
{
    juce::PopupMenu menu;
    auto files = Workspace::layoutsFolder().findChildFiles (juce::File::findFiles, false, "*.txt");
    files.sort();

    for (const auto& file : files)
        menu.addItem (file.getFileNameWithoutExtension(), [this, file] {
            workspace.loadLayout (file);
            refreshPanelButtons();
        });

    if (files.isEmpty())
        menu.addItem (tr ("(none saved yet)"), false, false, [] {});

    menu.addSeparator();
    menu.addItem (tr ("Open layouts folder"), [] {
        Workspace::layoutsFolder().createDirectory();
        lynx::openWithSystem (Workspace::layoutsFolder());
    });
    return menu;
}

namespace
{
// Both | Grid | Song, in the Playlist's title bar while Clip-launch workflow is on (round 181a). Round 190ef: then the
// reference's control-bar switches Draw Mode (pencil), Key and MIDI (Key / MIDI Map Mode), in its order.
class ClipGridSwitch final : public juce::Component
{
public:
    static constexpr int width = 132 + 8 + 26 + 4 + 40 + 4 + 44;
    // round 190iv: Draw Mode, Key and MIDI moved to Live's control bar (the Clip-launch toolbar); Both | Grid | Song stay here
    static constexpr int compactWidth = 132;

    std::function<void()> onDraw, onKey, onMidi;
    void setStates (bool drawOn, remotemap::Mode mode)
    {
        draw.setToggleState (drawOn, juce::dontSendNotification);
        key.setToggleState (mode == remotemap::Mode::key, juce::dontSendNotification);
        midi.setToggleState (mode == remotemap::Mode::midi, juce::dontSendNotification);
    }

    explicit ClipGridSwitch (std::function<void (PlaylistArea::GridView)> pick)
    {
        addAndMakeVisible (draw);
        draw.setTooltip (tr ("Draw Mode") + juce::String (sessionkeys::menuKey (sessionkeys::Command::drawMode, layoutstyle::Style::clipLaunch)).replace ("\t", "  "));
        draw.onClick = [this] { if (onDraw != nullptr) onDraw(); };
        for (auto* b : { &key, &midi })
        {
            addAndMakeVisible (*b);
            b->setColour (juce::TextButton::buttonOnColourId, b == &key ? theme::colour::warning : theme::colour::info);
            b->setColour (juce::TextButton::textColourOnId, theme::colour::bg0);
        }
        key.setButtonText (trc ("@computer key: Key")); // (round 190em: a computer key, not the musical key)
        key.setTooltip (tr ("Key Map Mode: map computer keys to clips, scenes, buttons and controls (Ctrl+K)"));
        key.onClick = [this] { if (onKey != nullptr) onKey(); };
        midi.setButtonText ("MIDI");
        midi.setTooltip (oskeysui::withoutMacMidiMapKey (oskeysui::withoutMacMidiMapKey (tr ("MIDI Map Mode: map MIDI controls to clips, scenes, buttons and controls (Ctrl+M)"))));
        midi.onClick = [this] { if (onMidi != nullptr) onMidi(); };
        const std::pair<juce::TextButton*, PlaylistArea::GridView> buttons[] { { &both, PlaylistArea::GridView::beside },
                                                                               { &grid, PlaylistArea::GridView::grid },
                                                                               { &song, PlaylistArea::GridView::song } };
        // round 190xw (B8, C-clipGrid A06, K-layoutClipLaunch): Live's names for the two views it has; "Both" (the grid
        // beside the Arrangement) is LYNX's own
        both.setButtonText (tr ("Both"));
        grid.setButtonText (tr ("Session"));
        song.setButtonText (tr ("Arrangement"));
        both.setTooltip (tr ("The Session view's clip grid beside the Arrangement"));
        grid.setTooltip (tr ("Session view: the clip grid (Tab)"));
        song.setTooltip (tr ("Arrangement view: the Playlist (Tab)"));
        both.setComponentID ("clipLaunch.both"); // (round 190pg: --demo)
        grid.setComponentID ("clipLaunch.grid");
        song.setComponentID ("clipLaunch.song");
        both.setToggleState (true, juce::dontSendNotification);
        for (const auto& [button, view] : buttons)
        {
            addAndMakeVisible (*button);
            button->setRadioGroupId (1181);
            button->setClickingTogglesState (true);
            // (the radio group also "clicks" the button it turns off)
            button->onClick = [pick, view = view, button = button] {
                if (button->getToggleState())
                    pick (view);
            };
        }
    }
    void show (PlaylistArea::GridView view)
    {
        (view == PlaylistArea::GridView::beside ? both : view == PlaylistArea::GridView::grid ? grid : song).setToggleState (true, juce::dontSendNotification);
    }
    // round 190sc: the width Both | Grid | Song need in this language (132 px, three equal buttons, when their texts fit:
    // pt-BR "Ambos", es "Cuadrícula", it "Entrambi" were cut to "Amb...")
    int neededCompactWidth()
    {
        return juce::jmax ((int) compactWidth, textRoom (both) + textRoom (grid) + textRoom (song));
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 4);
        const auto withSwitches = r.getWidth() >= neededCompactWidth() + (width - compactWidth);
        for (juce::Component* c : { (juce::Component*) &draw, (juce::Component*) &key, (juce::Component*) &midi })
            c->setVisible (withSwitches);
        auto switches = withSwitches ? r.removeFromRight (26 + 4 + 40 + 4 + 44) : juce::Rectangle<int>();
        if (withSwitches)
            r.removeFromRight (8);
        // equal thirds when every text fits in one (as before); else each button its text's room and an equal share of the rest
        const int need[] { textRoom (both), textRoom (grid), textRoom (song) };
        const auto total = r.getWidth();
        int w[] { total / 3, total / 3, total / 3 };
        if (const auto sum = need[0] + need[1] + need[2]; juce::jmax (need[0], need[1], need[2]) > total / 3)
            for (int i = 0; i < 3; ++i)
                w[i] = sum <= total ? need[i] + (total - sum) / 3 : total * need[i] / juce::jmax (1, sum);
        both.setBounds (r.removeFromLeft (w[0]));
        grid.setBounds (r.removeFromLeft (w[1]));
        song.setBounds (r);
        draw.setBounds (switches.removeFromLeft (26));
        switches.removeFromLeft (4);
        key.setBounds (switches.removeFromLeft (40));
        switches.removeFromLeft (4);
        midi.setBounds (switches);
    }

private:
    int textRoom (juce::TextButton& b)
    {
        return juce::roundToInt (juce::GlyphArrangement::getStringWidth (getLookAndFeel().getTextButtonFont (b, 22), b.getButtonText())) + 18;
    }
    juce::TextButton both, grid, song;
    IconButton draw { "drawMode", Icon::draw };
    juce::TextButton key, midi;
};
} // namespace

void MainComponent::syncClipLaunchSwitches()
{
    if (auto* flip = dynamic_cast<ClipGridSwitch*> (clipGridSwitch.get()))
        flip->setStates (drawmode::isOn(), getMapMode());
    // round 190iv: the same switches in Live's control bar
    drawModeButton.setToggleState (drawmode::isOn(), juce::dontSendNotification);
    keyMapButton.setToggleState (getMapMode() == remotemap::Mode::key, juce::dontSendNotification);
    midiMapButton.setToggleState (getMapMode() == remotemap::Mode::midi, juce::dontSendNotification);
}


// Round 190pm (research190oe P23): Touch mode (ui/TouchInput.h). On: the Simple layout's controls at touch size (Large
// controls, switched back off with Touch mode when it was Touch mode that switched them on) and the editors' gestures.
void MainComponent::setTouchMode (bool on)
{
    ui::touchmode::enabled() = on;
    ui::touchmode::asked() = true;
    if (on && ! ui::simplelook::largeControls())
    {
        touchMadeLarge = true;
        setSimpleLargeControls (true);
    }
    else if (! on && touchMadeLarge)
    {
        touchMadeLarge = false;
        setSimpleLargeControls (false);
    }
    hideTouchSuggestion();
    ui::postHint ({ tr ("Touch mode: {0}", { on ? tr ("on") : tr ("off") }) }, 2500);
    saveUiSettings();
}

// The suggestion card, once: the first finger on the window, or the Simple layout shown on a touch screen
void MainComponent::suggestTouchMode()
{
    if (ui::touchmode::enabled() || ui::touchmode::asked() || touchSuggestion != nullptr || ui::showingForShots())
        return;
    touchSuggestion = ui::touchmode::makeSuggestion ([safe = juce::Component::SafePointer<MainComponent> (this)] (bool turnOn) {
        if (safe == nullptr)
            return;
        juce::MessageManager::callAsync ([safe, turnOn] {
            if (safe == nullptr)
                return;
            ui::touchmode::asked() = true;
            if (turnOn)
            {
                if (safe->layoutStyle != layoutstyle::Style::simple)
                    safe->setLayoutStyle (layoutstyle::Style::simple);
                safe->setTouchMode (true);
            }
            safe->hideTouchSuggestion();
            safe->saveUiSettings();
        });
    });
    addAndMakeVisible (*touchSuggestion);
    placeTouchSuggestion();
    touchSuggestion->toFront (false);
}

void MainComponent::hideTouchSuggestion()
{
    if (touchSuggestion == nullptr)
        return;
    removeChildComponent (touchSuggestion.get());
    touchSuggestion.reset();
}

void MainComponent::placeTouchSuggestion()
{
    if (touchSuggestion == nullptr)
        return;
    const auto size = touchSuggestion->getBounds().withPosition (0, 0);
    touchSuggestion->setBounds (size.withPosition (getWidth() - size.getWidth() - 16, getHeight() - size.getHeight() - 40));
}

void MainComponent::TouchWatcher::mouseDown (const juce::MouseEvent& e)
{
    if (e.source.isTouch() && ! ui::touchmode::enabled() && ! ui::touchmode::asked())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (&owner)] {
            if (safe != nullptr)
                safe->suggestTouchMode();
        });
}

void MainComponent::setSimpleLargeControls (bool on)
{
    // round 190jc (owner decision 9, design190ia SG-C/SG-D): the Simple headers, the dock and the pads at touch size
    if (on == ui::simplelook::largeControls())
        return;
    ui::simplelook::largeControls() = on;
    playlist.simpleLookChanged();
    if (simpleWorkflow != nullptr)
        simpleWorkflow->lookChanged();
    saveUiSettings();
}

// A layout style's own first look of the workspace, over the default window layout: Clip-launch hides the Channel rack
// (one click away, on the toolbar); Simple is one window, the tracks and the timeline (the other panels stay one click
// away: View, F5…F9). Used the first time a style is chosen and by View › Reset layout (round 190oj: in Clip-launch and
// Simple, Reset layout brought back the Pattern layout's Channel rack over the clip grid / the Simple tracks).
void MainComponent::applyStyleDefaultPanels (layoutstyle::Style style)
{
    using layoutstyle::Style;
    if (style == Style::clipLaunch)
    {
        workspace.hide (Panel::channelRack);
        workspace.show (Panel::playlist);
    }
    else if (style == Style::simple)
    {
        for (auto panel : { Panel::channelRack, Panel::pianoRoll, Panel::mixer, Panel::browser })
            workspace.hide (panel);
        workspace.show (Panel::playlist);
        if (! workspace.isMaximised (Panel::playlist))
            workspace.toggleMaximised (Panel::playlist);
    }
}

void MainComponent::resetLayoutForStyle()
{
    workspace.resetLayout();
    applyStyleDefaultPanels (layoutStyle);
    refreshPanelButtons();
}

void MainComponent::prefetchStyleLayouts()
{
    if (styleLayoutTexts->started || ! persistent)
        return;
    styleLayoutTexts->started = true;
    std::array<juce::File, 3> files;
    for (int s = 0; s < 3; ++s)
        files[(std::size_t) s] = platform::settingsFile (layoutstyle::workspaceFile ((layoutstyle::Style) s));
    const auto launched = juce::Thread::launch (juce::Thread::Priority::low, [texts = styleLayoutTexts, files] {
        for (std::size_t s = 0; s < files.size(); ++s)
        {
            {
                const std::scoped_lock hold (texts->lock);
                if (texts->text[s].has_value())
                    continue;
            }
            // (safewrite::loadTextLatest: a text still waiting for the writer thread counts as written)
            const auto text = files[s].existsAsFile() ? safewrite::loadTextLatest (files[s]) : juce::String();
            const std::scoped_lock hold (texts->lock);
            if (! texts->text[s].has_value()) // (a switch on the message thread may have put a newer text there meanwhile)
                texts->text[s] = text;
        }
    });
    juce::ignoreUnused (launched); // (no thread: styleLayoutText reads on a miss, as before)
}

juce::String MainComponent::styleLayoutText (layoutstyle::Style style)
{
    {
        const std::scoped_lock hold (styleLayoutTexts->lock);
        if (const auto& t = styleLayoutTexts->text[(std::size_t) style]; t.has_value())
            return *t;
    }
    const auto file = platform::settingsFile (layoutstyle::workspaceFile (style));
    const auto text = file.existsAsFile() ? safewrite::loadTextLatest (file) : juce::String();
    const std::scoped_lock hold (styleLayoutTexts->lock);
    if (! styleLayoutTexts->text[(std::size_t) style].has_value())
        styleLayoutTexts->text[(std::size_t) style] = text;
    return *styleLayoutTexts->text[(std::size_t) style];
}

void MainComponent::setLayoutStyle (layoutstyle::Style style, bool swapLayout)
{
    using layoutstyle::Style;
    const auto from = layoutStyle;
    prefetchStyleLayouts(); // (round 190zx)
    const auto partsReady = [this] (Style s) {
        return s == Style::pattern || (s == Style::clipLaunch && clipGridView != nullptr) || (s == Style::simple && simpleWorkflow != nullptr);
    };
    engine.setLiveAutomationOverride (style == Style::clipLaunch); // (round 190oa, DL-58: Live's Re-Enable Automation)
    // round 190rs (owner D-4): the Pattern layout uses FL's Ctrl+N (Save new version), the others LYNX's (New project)
    if (keyMap.flFileKeys() != (style == Style::pattern))
    {
        keyMap.setFlFileKeys (style == Style::pattern);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->setControlHints(); // (the New / Save buttons' hints name the keys)
        });
    }
    if (style == from && partsReady (style))
        return;
    // round 190ws: a layout switch is a session step, so a crash report shows the switches before it (the 0.1.32-0.1.34
    // Clip-launch re-entry crash could not be recognised in the reports without them)
    crashguard::note (std::string ("layout ") + layoutstyle::id (from) + " -> " + layoutstyle::id (style) + (partsReady (style) ? "" : " (first visit)"));
    // each style's own parts are made the first time it is chosen (nothing of them exists in Pattern workflow)
    if (style == Style::clipLaunch && clipGridView == nullptr)
    {
        clipGridView = makeClipGrid (engine);
        clipGridView->setComponentID ("clipGrid"); // (round 190pg: --demo cells: a slot, a scene's launch button)
        if (persistent && viewProjectFile != juce::File() && projectviews::store().loaded) // (round 190zp-B, b98e4f: its widths and scroll)
            setClipGridViewState (*clipGridView, projectviews::get (viewProjectFile, "clipGrid"));
        clipGridSwitch = std::make_unique<ClipGridSwitch> ([this] (PlaylistArea::GridView view) { setClipGridView (view); });
        if (auto* flip = dynamic_cast<ClipGridSwitch*> (clipGridSwitch.get())) // (round 190ef)
        {
            flip->onDraw = [] { drawmode::toggle(); };
            drawmode::addListener ([safe = juce::Component::SafePointer<MainComponent> (this)] (bool) {
                if (safe != nullptr)
                    safe->syncClipLaunchSwitches();
            });
            flip->onKey = [this] { setMapMode (getMapMode() == remotemap::Mode::key ? remotemap::Mode::off : remotemap::Mode::key); };
            flip->onMidi = [this] { setMapMode (getMapMode() == remotemap::Mode::midi ? remotemap::Mode::off : remotemap::Mode::midi); };
        }
        makeDetailView();
    }
    if (style == Style::simple && simpleWorkflow == nullptr)
    {
        SimpleWorkflow::Host host;
        host.setOverlay = [this] (juce::Component* c) {
            // round 190fc (0.1.27 RC H2): an overlay that had the keys (Welcome, Start from, the chooser) gives them back
            // to the main window when it goes; JUCE would hand them to the first child that takes keys (the dock's
            // search box, the Lyrics text...), where Space typed instead of playing
            auto* old = playlistArea.getOverlay();
            const auto hadKeys = old != nullptr && old != c && old->hasKeyboardFocus (true);
            playlistArea.setOverlay (c);
            if (hadKeys && c == nullptr && isShowing())
                grabKeyboardFocus();
            if (onboardingOn) // (round 190np: the New-track card closed by hand on an empty song: the empty-state hint)
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
                    if (safe != nullptr)
                        safe->updateEmptyHint();
                });
        };
        host.showKeys = [this] {
            if (! isTouchKeyboardOpen()) // (round 190p: a new instrument can be played at once, with the mouse too)
                toggleTouchKeyboard (engine);
        };
        host.setTitleAccessory = [this] (juce::Component* c, int width) { workspace.setTitleAccessory (Panel::playlist, c, width); };
        host.toggleSections = [this] { playlist.toggleSimpleSections(); }; // round 190ol (P1): the Simple title bar's Sections button
        host.toggleLoops = [this] { // round 190lx (DS-42): the Simple title bar's Loops button
            if (isLoopsDockShowing())
                hideLoopsDock();
            else
                showLoopsDock();
        };
        host.showLoops = [this] {
            // round 190lx (DS-42): docked on the right of the timeline and the track dock, as BandLab's Sounds panel
            if (layoutStyle == layoutstyle::Style::simple)
            {
                showLoopsDock();
                return;
            }
            // round gaps190kf: with the Loop Browser shown (GarageBand's loop browser: keyword buttons, scale, types)
            if (findToolWindow ("sampleBrowser") == nullptr)
            {
                BrowserComponent::openLoopsNext = true;
                toggleSampleBrowser();
                BrowserComponent::openLoopsNext = false;
            }
            else
                BrowserComponent::showLoopsInSampleBrowser();
        };
        // round 190ch: Lyrics / Notes, Reference match and a new project from the "Start from" list
        host.toggleLyrics = [this] { toggleLyrics(); };
        host.setAutomation = [this] (bool on) { playlist.setSimpleAutomation (on); }; // round 190jr
        host.openProject = [this] (const juce::File& file) { openFileRequest (file); };
        host.showReferenceMatch = [this] { showReferenceMatch(); };
        host.showReferenceMatchWith = [this] (const juce::File& f) { showReferenceMatch (f); };
        host.showMaster = [this] { // (round 190zc-W, C-finishDock 719bda: "no room for the look" shows where to make room)
            workspace.show (Panel::mixer);
            mixer.selectTrack (0);
            refreshPanelButtons();
        };
        host.startFrom = [this] (Song song) {
            auto shared = std::make_shared<Song> (std::move (song));
            confirmDiscard ([this, shared] { startNewProject (std::move (*shared), {}); });
        };
        host.trackAdded = [this] (int track) { playlist.selectTrack (track); };
        host.setSideDock = [this] (juce::Component* c, int width) { playlistArea.setSideDock (c, width); };
        // round 190t: the Sampler tile's start folder, the Finish dock's "Save the song as a file", the backup status
        host.sampleFolder = [this] { return browser.firstSampleFolder(); };
        host.exportAudio = [this] (int format) { exportAudio (format); };
        host.exportQuick = [this] (int format) { // (round 190xt, audit UX-exportDialog-A27: no settings window from Simple)
            mixer.selectTrack (0); // (as exportAudio: the Master renders)
            exportAudioQuick (engine, currentFile.getParentDirectory(), projectName, format);
        };
        host.exportOtherApps = [this] { exportForOtherApps(); };
        host.saveStatus = [this] { return simpleSaveStatus(); };
        host.saveStatusChanged = [this] { refreshSaveStatus(); }; // (round 190iv: the top bar's "Last saved")
        host.statusForSnapshot = [this] (const juce::String& text) {
            using S = toolbarlayout::SaveState;
            saveStatusFrozen = true;
            const auto state = text.isEmpty() || text == tr ("Nothing to save yet") ? S::fresh // (round 190oo, CS-32)
                               : text == tr ("All changes saved") ? S::saved : text == tr ("Not saved yet") ? S::unsaved : S::backedUp;
            saveStatus.set (state, text.isEmpty() ? tr ("Nothing to save yet") : text);
        };
        // round 190bu: the dock for the selected track sits where Clip-launch's detail view does (never both)
        host.setBottomDock = [this] (juce::Component* c, std::function<int (int)> heightFor) { playlistArea.setDetailView (c, std::move (heightFor)); };
        host.toggleChannelWindow = [this] (int channel) { rack.toggleEditor (channel, true); };
        host.selectedTrack = [this] { return playlist.getCurrentTrack(); };
        host.settingsChanged = [this] { saveUiSettings(); };
        // round 190ds: the dock's Editor tab docks the Piano roll (as the Clip-launch detail view does; never both)
        host.dockPianoRoll = [this] (int pattern) { return dockPianoRoll (pattern); };
        host.undockPianoRoll = [this] { undockPianoRoll(); };
        host.setFoldToKey = [this] (bool on) {
            if (const auto key = projectkey::get (engine.getSong()); on && key) // (the rows show the project key, then fold)
                pianoRoll.setScale (key->root, projectkey::lynxScale (*key));
            pianoRoll.setFoldToScale (on);
        };
        host.foldedToKey = [this] { return pianoRoll.isFoldedToScale(); };
        host.openPianoRollPanel = [this] { showPanel (Panel::pianoRoll); };
        workspace.onWillShow = [this] (Panel panel) { pianoRollPanelWillShow (panel); };
        // round 190dv: the Welcome screen (by itself only in a real session) and the first-song tour
        host.window = [this] { return static_cast<juce::Component*> (this); };
        host.offerWelcome = persistent;
        host.newProjectForTour = [this] (std::function<void()> then) {
            auto go = [this, then] {
                confirmDiscard ([this, then] {
                    startNewProject (makeDefaultTemplateProject (nullptr), {});
                    if (then)
                        then();
                });
            };
            juce::AlertWindow::showYesNoCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("First-song tour"),
                                                   tr ("The tour builds a song from the start. Start it in a new project?"), tr ("New project"),
                                                   tr ("This project"), tr ("Cancel"), nullptr,
                                                   juce::ModalCallbackFunction::create ([go, then] (int result) {
                                                       if (result == 1)
                                                           go();
                                                       else if (result == 2 && then)
                                                           then();
                                                   }));
        };
        simpleWorkflow = std::make_unique<SimpleWorkflow> (engine, std::move (host));
        playlist.onSimpleAutomationChanged = [this] (bool on) { // round 190jr: the title bar's switch follows the view
            if (simpleWorkflow != nullptr)
                simpleWorkflow->automationShown (on);
        };
        // the Simple headers' "+FX": the dock's Effects tab on that track (round 190bu; the Mixer shows the same slots)
        playlist.onTrackEffects = [this] (int insert) {
            // round 190oo (CS-24): an FL track's "+FX" acts on the insert its clips play through, which no Simple track
            // owns (the dock shows Simple tracks only): the Mixer opens with that insert selected, its effects in view
            const auto& song = engine.getSong();
            bool ownedBySimpleTrack = false;
            for (int t = 0; t < (int) song.playlistTracks.size() && ! ownedBySimpleTrack; ++t)
                ownedBySimpleTrack = simpletracks::kindOf (song, t).has_value() && simpletracks::insertOf (song, t) == insert;
            if (! ownedBySimpleTrack)
            {
                if (insert > 0 && insert < (int) song.mixer.size())
                {
                    showPanel (Panel::mixer);
                    mixer.selectTrack (insert);
                }
                return;
            }
            if (simpleWorkflow != nullptr)
                simpleWorkflow->showEffectsOfInsert (insert);
        };
        playlist.onSimpleTrackSelected = [this] (int track) {
            if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple)
                simpleWorkflow->trackSelected (track);
        };
        playlist.onToggleChannelWindow = [this] (int channel) { rack.toggleEditor (channel, true); }; // (round 190rc)
        playlist.onSimpleFilesDropped = [this] (const juce::StringArray& files, std::int64_t tick) {
            if (simpleWorkflow != nullptr)
                simpleWorkflow->dropFiles (files, tick);
        };
        playlist.onSimpleSoundDropped = [this] (ChannelDef channel, const juce::String& name, std::int64_t tick) { // (round 190sa)
            if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple)
                simpleWorkflow->dropSound (std::move (channel), name, tick);
        };
        // round 190jc (design190ia SG-2): the round "+" under the Simple tracks opens the New-track chooser
        playlist.onSimpleAddTrack = [this] {
            if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple)
                simpleWorkflow->showChooser();
        };
        // round 190fo: "Export this track" in the Simple track menu
        playlist.onExportTrack = [this] (int track, bool asMidi) {
            engine.capturePluginStates();
            exportOneTrack (engine, track, asMidi,
                            currentFile != juce::File() ? currentFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                            projectName.isNotEmpty() ? juce::File::createLegalFileName (projectName) : juce::String ("untitled"));
        };
    }
    if (from == Style::simple && style != Style::simple && simpleWorkflow != nullptr)
        simpleWorkflow->left();
    if (style != Style::simple) // (round 190lx: the Loops dock is the Simple layout's own)
        hideLoopsDock();
    // round 190fc (H2): every click in the Simple window leaves the keys with the main window (text fields excepted)
    if (style == Style::simple)
        juce::Desktop::getInstance().addGlobalMouseListener (&simpleClickKeys);
    else
        juce::Desktop::getInstance().removeGlobalMouseListener (&simpleClickKeys);

    // the workspace layout is kept per style, so going back restores the Pattern layout exactly
    // (round 190zx: no file is written or, once the background read is done, read here on the message thread: the old
    // style's text goes to the cache and to safewrite's writer thread, the new one comes from the cache)
    const auto layoutFile = [] (Style s) { return platform::settingsFile (layoutstyle::workspaceFile (s)); };
    if (persistent && swapLayout && style != from)
    {
        const auto oldText = workspace.getLayoutText();
        {
            const std::scoped_lock hold (styleLayoutTexts->lock);
            styleLayoutTexts->text[(std::size_t) from] = oldText;
        }
        safewrite::replaceWithTextLater (layoutFile (from), oldText);
        if (const auto saved = styleLayoutText (style); saved.isNotEmpty())
            workspace.applyLayoutText (saved);
        else
            applyStyleDefaultPanels (style);
        refreshPanelButtons();
        if (isShowing())
            grabKeyboardFocus(); // (the new layout must not leave the keys in the Browser's search box)
    }
    else if (! persistent && style != from && style != Style::pattern && workspace.isPanelVisible (Panel::channelRack))
    {
        // round 190y0 (part A1): without saved layouts (the command-line modes, the checks' windows) a switch away from
        // the Pattern layout still leaves FL's Channel rack closed, as the layout's first look does
        workspace.hide (Panel::channelRack);
        refreshPanelButtons();
    }

    // Clip-launch workflow shows the automation lanes; going back restores the user's setting
    const auto clipLaunch = style == Style::clipLaunch;
    if (clipLaunch != (from == Style::clipLaunch))
    {
        if (clipLaunch && swapLayout) // (at startup, the saved value holds)
            lanesBeforeClipLaunch = autolanes::shown();
        autolanes::setShown (clipLaunch || lanesBeforeClipLaunch);
        playlist.repaint();
    }

    if (! clipLaunch && detailView != nullptr) // (round 183a: a docked Piano roll goes back to its panel)
        detailView->releaseEditor();
    layoutStyle = style;
    if (style != from)
        toolWindowsStyleChanged ((int) from, (int) style); // round 190zp-c (K-layoutPattern 3ef80d): each style its windows
    // round 190yl (audit K-a11yKeyboard db39cb, Live capture 190yl L2: Live's Computer MIDI Keyboard is off in a new set):
    // the typing keyboard's on / off is kept for the Clip-launch layout apart from the other two (off there at first)
    if ((from == Style::clipLaunch) != (style == Style::clipLaunch))
    {
        (from == Style::clipLaunch ? typingPianoClipLaunch : typingPianoElsewhere) = typingPiano;
        if (const auto want = style == Style::clipLaunch ? typingPianoClipLaunch : typingPianoElsewhere; want != typingPiano)
            setTypingPiano (want);
    }
    if (style != from && (style == Style::pattern || from == Style::pattern))
        menuItemsChanged(); // (round 190xw: the bar shows PATTERNS in the Pattern layout only)
    ui::touchmode::simpleLayout() = style == Style::simple; // (round 190pm, P23: two-finger gestures, knob pop-ups)
    // round 190zc-W (C-loopBrowser a8a9ad, UX-loopBrowser-D01): in the Simple layout loops are auditioned at the song's tempo
    // (BandLab, GarageBand) until the user sets "Preview in time" either way; the other layouts keep FL's default (off)
    if (style == Style::simple && ! previewInTimeChosen)
        engine.setPreviewInTime (true);
    if (style == Style::simple && from != Style::simple && ui::touchmode::touchScreenPoints() > 0) // (a touch screen: suggest Touch mode)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->suggestTouchMode();
        });
    const bool meterLawChanged = layoutstyle::current() != style && ! meterscale::alternate();
    if (style != from)
        pianoRoll.setTimeSelection (-1, -1); // (round 192e: what plays is not left to a range of the other layout)
    layoutstyle::setCurrent (style); // (round 190cm: the clip grid's and the audio editor's Ableton-style keys follow it)
    playlist.updateToolSet(); // (round 190xw: the tool set and "Snap" / FL's "Main" follow the style now in effect)
    // round 190xw (B8, K-layoutClipLaunch / C-clipGrid B01: a first step for a new song): an untouched new song switched to
    // the Clip-launch layout (the Welcome card's choice, View > Layout) gets what a song made in this layout gets, a mixer
    // strip on every column (withClipLaunchStrips) instead of grey tracks with "No mixer track"
    if (style == Style::clipLaunch && from != style && ! engine.isModified() && currentFile == juce::File() && importedSuffix.isEmpty()
        && engine.getSong().playlist.empty() && ! demo::active())
        if (auto linked = withClipLaunchStrips (engine.getSong()); linked.playlistTracks.size() != engine.getSong().playlistTracks.size()
                                                                     || linked.mixer.size() != engine.getSong().mixer.size() // (round 190y2: the returns)
                                                                     || ! std::equal (linked.playlistTracks.begin(), linked.playlistTracks.end(), engine.getSong().playlistTracks.begin(),
                                                                                      [] (const PlaylistTrack& a, const PlaylistTrack& b) { return a.mode == b.mode; }))
        {
            // (round 192a: the same project once more, and setSong starts its plugins anew: with what they hold now)
            engine.capturePluginStates();
            engine.setSong (withClipLaunchStrips (engine.getSong()));
        }
    engine.layoutStyleChanged(); // (round 190us: Clip-launch plays on past the song's end, as Live; Pattern / Simple loop there, as FL)
    if (meterLawChanged) // (round 190mf: FL's meter law in Pattern, the straight axis in the other layouts)
        mixer.repaint();
    mixer.getStripsForSnapshot().applyLoudness(); // (round 190y1: the Simple layout's loudness panel has its own switch)
    BrowserComponent::layoutStyleChanged(); // (round 190ke: "LYNX content" and its tags in the Simple layout)
    // (round 190ef: the map modes belong to the Clip-launch layout; round 190yw: and to the Pattern layout with the extra)
    if (getMapMode() != remotemap::Mode::off
        && ! inputextras::mapModesAllowed (clipLaunch, style == Style::pattern, inputextras::mapModesInPattern))
        setMapMode (remotemap::Mode::off);
    browser.setLiveItemMenus (clipLaunch); // (round 190cy: Live's flat collection labels in the rows' menus)
    browser.setLiveLayout (clipLaunch);    // (round 190iz: Live's sidebar + list; the other layouts keep FL's tabs and tree)
    EditorGlobals::get().clipLaunchWorkflow = clipLaunch; // (round 190db: the audio editor's beat-time view)
    EditorGlobals::get().followLayoutChanged(); // (round 190kp: a layout switch is no scroll by hand: Follow's pauses are lifted)
    EditorGlobals::get().sendChangeMessage(); // (round 190el: the Piano roll's Drum Rack pad rows follow the layout)
    if (clipGridView != nullptr || clipLaunch)
    {
        // (round 190xw: the project's own view, as Live; round 190y0: until one is picked, Session for a new song as
        // Live's new set, "Both" for an opened one)
        const auto view = projectGridViewOr (unpickedGridView());
        playlistArea.setClipGrid (clipLaunch ? clipGridView.get() : nullptr, view);
        shownGridView = view;
        // the detail view docks under the grid and the Playlist (round 183a); other workflows: nothing docked
        if (detailView != nullptr)
            detailView->setVisible (clipLaunch && DetailView::shownSetting);
        playlistArea.setDetailView (clipLaunch ? detailView.get() : nullptr,
                                    [this] (int available) { return detailView != nullptr ? detailView->heightFor (available) : 0; });
        auto* flip = dynamic_cast<ClipGridSwitch*> (clipGridSwitch.get());
        if (flip != nullptr)
            flip->show (view);
        workspace.setTitleAccessory (Panel::playlist, clipLaunch ? clipGridSwitch.get() : nullptr, clipLaunch && flip != nullptr ? flip->neededCompactWidth() : 0); // (round 190iv; 190sc: its texts' width)
    }
    // the Simple workflow's track headers and no pattern picker (no-ops for the other two styles: nothing changes there)
    playlist.setSimpleHeaders (style == Style::simple);
    if (style != Style::simple)
        playlist.setSimpleAutomation (false); // (round 190jr: the Simple automation view belongs to the Simple layout)
    playlist.setLiveStyle (style == Style::clipLaunch);
    titlePlaylistPanel(); // (round 190xw)
    playlistArea.setPickerHidden (pickerHiddenIn (style));
    if (style == Style::simple && simpleWorkflow != nullptr)
        simpleWorkflow->entered(); // (after the grid's title accessory is gone: the Add track button takes its place)

    // round 184a S11 (D15): the Key panel shows in the Simple and Clip-launch workflows, not in FL's Pattern workflow,
    // until the user shows or hides it by hand
    if (keyPanelFollowsStyle && toolbarLayout.isShown (toolbarlayout::Group::key) != (style != Style::pattern))
    {
        toolbarLayout.setShown (toolbarlayout::Group::key, style != Style::pattern);
        resized();
        repaint();
    }
    // round 190gl: the Link toggle shows in the Clip-launch workflow (the reference DAW's default "Show Link Toggle"),
    // not in FL's Pattern workflow (FL has no Link) nor the Simple one, until the user shows or hides it
    if (linkToggleFollowsStyle && toolbarLayout.isShown (toolbarlayout::Group::link) != (style == Style::clipLaunch))
    {
        toolbarLayout.setShown (toolbarlayout::Group::link, style == Style::clipLaunch);
        resized();
        repaint();
    }
    applyToolbarLook(); // round 190iv: the toolbar of this layout style (Pattern: FL's, as it was)
    if (trackonly::active()) // round 190iu: Track-only mode keeps the Channel rack hidden (core/TrackOnly.h)
        hidePanelForTrackOnly();
    if (onboardingOn) // round 190np: another layout, another empty-state hint (and the cards' place)
    {
        updateEmptyHint();
        placeOnboardingCards();
    }
}

void MainComponent::hidePanelForTrackOnly()
{
    workspace.hide (Panel::channelRack);
    refreshPanelButtons();
}

// Round 190zg-A (audit K-consistency c9b8d2 / C-liveArrangement 7baa59): FL's Picker panel (patterns and clips) stays out of
// the Simple layout and of Live's look in the Clip-launch layout (Live's Arrangement has no picker: its Browser holds the
// sounds and the clips; capture uxcons2035_190yv raw/v04.png); the Pattern layout keeps FL's option
bool MainComponent::pickerHiddenIn (layoutstyle::Style style) const
{
    return style == layoutstyle::Style::simple || (style == layoutstyle::Style::clipLaunch && theme::livelook::active()) || ! pickerPanelOn;
}

void MainComponent::setPickerPanelOn (bool on)
{
    // FL's Playlist menu › Picker panel › Enable (issue #175): the Playlist without its Picker column; clicked clips are
    // still what the Pencil and the Brush paint (core/PaintTemplate.h). The Simple workflow never shows it.
    pickerPanelOn = on;
    playlistArea.setPickerHidden (pickerHiddenIn (layoutStyle));
    saveUiSettings();
}

// Round 191u (item c2): the layout switch. 0.1.34's "Layout style" submenu in the middle of View (menus.flExact), or
// "Layout: <name>" at the top of View, whose items say what each layout is like and end with Work like ▸
void MainComponent::addLayoutStyleSubmenu (juce::PopupMenu& menu, bool flExact)
{
    using layoutstyle::Style;
    juce::PopupMenu styles;
    for (const auto style : { Style::pattern, Style::clipLaunch, Style::simple })
        styles.addItem (tr (flExact ? discover::layoutMenuNameFlExact (style) : discover::layoutMenuName (style)), true, layoutStyle == style,
                        [this, style] {
                            setLayoutStyle (style);
                            saveUiSettings();
                        });
    workflowextras::addLayoutItems (styles, layoutStyle == Style::pattern); // round 190iu: Track-only mode
    if (flExact)
    {
        menu.addSubMenu (tr ("Layout style"), styles);
        return;
    }
    styles.addSeparator();
    styles.addSubMenu (tr ("Work like"), workLikeMenu());
    menu.addSubMenu (tr ("Layout: {0}", { tr (discover::layoutShortName (layoutStyle)) }), styles);
}

void MainComponent::addLayoutStyleItems (juce::PopupMenu& menu)
{
    using layoutstyle::Style;
    if (discover::flExactMenus()) // (round 191u: else "Layout: <name>" is View's first row)
        addLayoutStyleSubmenu (menu, true);
    // round 183a: the detail view's items, only in Clip-launch workflow (the reference DAW's View menu [SHOT] d05)
    if (isClipLaunchWorkflow() && detailView != nullptr)
    {
        menu.addItem (tr ("Detail view") + shortcutText ("view.detailToggle"), true, DetailView::shownSetting, [this] { runAction ("view.detailToggle"); });
        menu.addItem (tr ("Clip view") + shortcutText ("view.detailClip"), true, DetailView::shownSetting && ! DetailView::devicesPage,
                      [this] { runAction ("view.detailClip"); });
        menu.addItem (tr ("Device view") + shortcutText ("view.detailDevices"), true, DetailView::shownSetting && DetailView::devicesPage,
                      [this] { runAction ("view.detailDevices"); });
        menu.addItem (tr ("Switch between clip view and device view") + shortcutText ("view.detailSwitch"), [this] { runAction ("view.detailSwitch"); });
    }
    // round 190ef: the reference's View › Scene Tempo And Time Signature
    if (isClipLaunchWorkflow() && clipGridView != nullptr)
        menu.addItem (tr ("Scene tempo and time signature"), true, clipGridSceneTempoShown(), [this] {
            clipGridSceneTempoShown() = ! clipGridSceneTempoShown();
            refreshClipGrid (*clipGridView);
            saveUiSettings();
        });
    // round 190zp-B (audit be0689; capture 190zg lv02-view-session-menu.png): Live's View › "Overview  Ctrl+Alt+O", here
    // the Session view's strip of the Arrangement (not ticked by default, as in Live's Session)
    if (isClipLaunchWorkflow() && clipGridView != nullptr)
        menu.addItem (tr ("Overview") + livekeys::menuKey (livekeys::Command::overview, layoutStyle), true, clipGridOverviewShown(),
                      [this] { runLiveKey (livekeys::Command::overview); });
    // round 190ig: the clip grid in Live's look (the default) or round 181a's (an option, add-never-remove); round 190jn:
    // the same switch takes the Session mixer, the Arrangement, the Clip / Device View and the status strip with it
    if (isClipLaunchWorkflow() && clipGridView != nullptr)
        menu.addItem (tr ("Classic LYNX look in the Clip-launch layout"), true, clipGridClassicLook(), [this] {
            clipGridClassicLook() = ! clipGridClassicLook();
            refreshClipGrid (*clipGridView);
            playlist.liveLanesChanged();
            if (detailView != nullptr)
            {
                detailView->resized();
                detailView->repaint();
            }
            playlistArea.resized();
            saveUiSettings();
        });
    // round 190jn (design190ia CL-17, owner decision "go with recommended"): Live's 19 px Arrangement lanes are the
    // default of Live's look; LYNX's 38 px lanes stay as this option
    if (isClipLaunchWorkflow() && ! clipGridClassicLook())
        menu.addItem (tr ("Tall Arrangement lanes"), true, playlistTallLiveLanes(), [this] {
            playlistTallLiveLanes() = ! playlistTallLiveLanes();
            playlist.liveLanesChanged();
            saveUiSettings();
        });
    if (isClipLaunchWorkflow() && ! clipGridClassicLook() && detailView != nullptr)
        menu.addItem (tr ("Info View") + shortcutText ("view.detailInfo"), true, DetailView::shownSetting && DetailView::infoViewShown,
                      [this] { runAction ("view.detailInfo"); });
    // round 190bu: the Simple workflow's dock for the selected track (its sound and its effects)
    if (layoutStyle == Style::simple && simpleWorkflow != nullptr)
        menu.addItem (tr ("Track dock") + shortcutText ("view.detailToggle"), true, SimpleDock::shownSetting, [this] { runAction ("view.detailToggle"); });
}

void MainComponent::makeDetailView()
{
    DetailView::Hooks h;
    // the out meter: the Mixer's own level while its strips are on screen (they take the peaks), else the peaks
    h.levelOf = [this] (int insert, int side) {
        return mixer.metersShowing() ? mixer.shownLevel (insert, side) : engine.getMeters().takePeak (insert, side);
    };
    h.toggleChannelWindow = [this] (int channel) { rack.toggleEditor (channel, true); };
    h.selectInMixer = [this] (int insert) { mixer.selectTrack (insert); };
    h.instrumentDropped = [this] (int insert, ChannelDef c) { rack.addChannel (std::move (c), true, insert); }; // (as on the Mixer)
    h.openClip = [this] (int track, int scene) { openGridClip (track, scene); };
    // round 190qu (Discord 11-24, kainproctor): an Arrangement clip's editor (an audio clip's sample, an automation
    // clip's points)
    h.openArrangementClip = [this] (int index) {
        const auto& song = engine.getSong();
        if (index < 0 || index >= (int) song.playlist.size())
            return;
        const auto& clip = song.playlist[(std::size_t) index];
        if (clip.kind == ClipKind::audio && clip.channel >= 0 && clip.channel < (int) song.channels.size())
            openAudioEditorForChannel (engine, clip.channel);
        else if (clip.kind == ClipKind::automation && clip.automation >= 0 && clip.automation < (int) song.automations.size())
            openAutomationEditor (engine, clip.automation);
        else if (clip.kind == ClipKind::pattern && clip.pattern >= 0 && clip.pattern < (int) song.patterns.size())
        {
            selectPattern (clip.pattern);
            openPianoRoll();
        }
    };
    h.dockPianoRoll = [this] (int pattern) { return dockPianoRoll (pattern); };
    h.undockPianoRoll = [this] { undockPianoRoll(); };
    h.selectPattern = [this] (int pattern) { selectPattern (pattern); };
    h.toggleHotSwap = [this] (const hotswap::Target& target) { toggleHotSwap (target); };
    h.hotSwapTarget = [this] { return browser.hotSwapTarget(); };
    h.typingKeyboardOn = [this] { return typingPiano; };
    // any way the Piano roll panel comes up (F7, its button, a layout) takes the docked editor back first
    workspace.onWillShow = [this] (Panel panel) { pianoRollPanelWillShow (panel); };
    h.layoutChanged = [this] {
        if (detailView != nullptr)
            detailView->setVisible (isClipLaunchWorkflow() && DetailView::shownSetting);
        playlistArea.resized();
        saveUiSettings();
    };
    detailView = std::make_unique<DetailView> (engine, std::move (h));
    setClipGridSceneFieldsListener (*clipGridView, [this] { saveUiSettings(); }); // round 190ef
    setClipGridPickListener (*clipGridView, [this] (int track, int scene, GridPick pick) {
        if (detailView == nullptr)
            return;
        detailView->showSelection (track, scene);
        if (pick == GridPick::openClip)
            detailView->setPage (DetailView::Page::clip);
        else if (pick == GridPick::openTrack)
            detailView->setPage (DetailView::Page::devices);
    });
    // hotfix 0.1.31.1 (kainproctor): a track chosen in the Arrangement is the grid's selected track as well, so the Device
    // View shows its devices (Live: one selected track for both views)
    playlist.onArrangementTrackChosen = [this] (int track) {
        if (isClipLaunchWorkflow() && clipGridView != nullptr)
            selectClipGridTrack (*clipGridView, track);
    };
    const auto selected = clipGridSelection (*clipGridView);
    detailView->showSelection (selected.first, selected.second);
    // round 190qu (Discord 11-24, kainproctor: "Select a clip in the clip grid to see it here" with an Arrangement clip
    // selected): as Live's Clip View, the Arrangement clip clicked or selected alone shows on the Clip page; a click on the
    // grid shows the grid's slot again (showSelection)
    playlist.onClipClicked = [this] (int clip) {
        if (detailView != nullptr && isClipLaunchWorkflow())
            detailView->showArrangementClip (clip);
    };
    playlist.onSelectionChanged = [this] {
        if (detailView != nullptr && isClipLaunchWorkflow())
            if (const auto& chosen = playlist.getSelectedClips(); chosen.size() == 1)
                detailView->showArrangementClip (chosen.front());
    };
}

// Any way the Piano roll panel comes up (F7, its button, a layout) takes a docked editor back first: from the Clip-launch
// detail view (round 183a) or the Simple dock's Editor tab (round 190ds)
void MainComponent::pianoRollPanelWillShow (Panel panel)
{
    if (panel != Panel::pianoRoll || ! pianoRollDocked)
        return;
    undockPianoRoll();
    if (detailView != nullptr)
        detailView->editorTakenBack();
    if (simpleWorkflow != nullptr)
        simpleWorkflow->editorTakenBack();
}

juce::Component* MainComponent::dockPianoRoll (int pattern)
{
    if (pattern >= 0 && pattern < (int) engine.getSong().patterns.size() && pattern != engine.getSong().currentPattern)
        selectPattern (pattern);
    if (! pianoRollDocked)
    {
        if (workspace.isPanelVisible (Panel::pianoRoll))
        {
            workspace.hide (Panel::pianoRoll);
            refreshPanelButtons();
        }
        workspace.releaseContent (Panel::pianoRoll);
        pianoRollDocked = true;
        pianoRollDockActive = false;
        pianoRoll.setDocked (true); // (a short velocity lane and the keys fitted to the notes in the short dock)
        dockClickWatcher.down = [this] (const juce::MouseEvent& e) {
            pianoRollDockActive = e.eventComponent != nullptr && (e.eventComponent == &pianoRoll || pianoRoll.isParentOf (e.eventComponent));
        };
        juce::Desktop::getInstance().addGlobalMouseListener (&dockClickWatcher);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PianoRollComponent> (&pianoRoll)] {
            if (safe != nullptr)
                safe->scrollToNotes();
        });
    }
    else if (const std::pair<int, int> now { engine.getSong().currentPattern, engine.getSelectedChannel() }; now != dockedNotesShown)
    {
        // round 190uq (Discord 12-03): another clip docked while the dock is open (a double-click on another track's clip,
        // another grid slot) scrolls to its notes as the first one did; the roll stayed where the last clip's notes were,
        // so a clip whose notes sat elsewhere looked empty
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PianoRollComponent> (&pianoRoll)] {
            if (safe != nullptr)
                safe->scrollToNotes();
        });
    }
    dockedNotesShown = { engine.getSong().currentPattern, engine.getSelectedChannel() };
    return &pianoRoll;
}

// Is the Piano roll open: its panel (also under other panels, or in a window of its own), or its place in a dock that shows it?
bool MainComponent::pianoRollOpen() const
{
    if (! pianoRollDocked)
        return workspace.isPanelVisible (Panel::pianoRoll);
    for (const juce::Component* c = &pianoRoll; c->getParentComponent() != nullptr; c = c->getParentComponent())
        if (! c->isVisible())
            return false;
    return true;
}

void MainComponent::undockPianoRoll()
{
    if (! pianoRollDocked)
        return;
    pianoRollDocked = false;
    pianoRollDockActive = false;
    pianoRoll.setDocked (false);
    juce::Desktop::getInstance().removeGlobalMouseListener (&dockClickWatcher);
    workspace.setContent (Panel::pianoRoll, pianoRoll, "Piano roll", Icon::pianoRoll); // (its panel has it again)
}

// Round 190ce: links the Browser to `target` (showing the Browser), or ends the link when it is linked to it already.
void MainComponent::toggleHotSwap (const hotswap::Target& target)
{
    if (browser.isHotSwapping() && browser.hotSwapTarget() == target)
    {
        browser.endHotSwap();
        return;
    }
    showPanel (Panel::browser);
    browser.beginHotSwap (target);
}

// Round 190fc (0.1.27 RC H2, the #161 family inside the app): in the Simple layout Space often did nothing after a click
// in the window. Its own controls (the dock's tabs and cards, the Lyrics and Finish buttons, the looks) take the keyboard
// focus on a click, unlike the Pattern layout's panels, and JUCE then hands the keys to whatever child takes them — the
// dock's sound search box or the Lyrics text, where Space typed a space; the Finish looks and the chooser's tiles also
// take Space as a click. FL's rule (issue #9): a click anywhere but in a text field leaves the keys with the main window,
// so Space plays. So after each click in the main window or one of its panels: unless the click was in a text field, or
// in a part that keeps its own keys (the overlays with their list and tile keys: property "lynxKeepsKeys"; a dock knob
// just clicked, for its arrow keys: "lynxClickKeepsKeys"), the main window takes the keys back from a text field, from a
// panel's control, or from nobody.
// Plugin windows, dialogs and menus are left alone.
void MainComponent::simpleClickEnded (juce::Component* clicked)
{
    if (layoutStyle != layoutstyle::Style::simple || clicked == nullptr || ! isShowing())
        return;
    auto inside = clicked == this || isParentOf (clicked);
    for (int i = 0; ! inside && i < workspace::panelCount; ++i)
    {
        auto& frame = workspace.getFrame ((Panel) i);
        inside = &frame == clicked || frame.isParentOf (clicked);
    }
    if (! inside)
        return;
    const auto keepsKeys = [] (juce::Component* c) {
        for (; c != nullptr; c = c->getParentComponent())
            if ((bool) c->getProperties().getWithDefault ("lynxKeepsKeys", false))
                return true;
        return false;
    };
    const auto inTextField = [] (juce::Component* c) {
        for (; c != nullptr; c = c->getParentComponent())
            if (dynamic_cast<juce::TextEditor*> (c) != nullptr)
                return true;
        return false;
    };
    if (inTextField (clicked) || keepsKeys (clicked) || (bool) clicked->getProperties().getWithDefault ("lynxClickKeepsKeys", false))
        return; // (a knob clicked keeps the arrow keys until the next click elsewhere)
    // now (the clicked control has acted: this listener runs after its own mouseUp, where a button's click and the Lyrics
    // panel's text focus happen), and once more after what the click posted has run
    const auto takeKeys = [keepsKeys, inTextField] (MainComponent* self) {
        if (self == nullptr || self->layoutStyle != layoutstyle::Style::simple || ! self->isShowing()
            || juce::Component::getCurrentlyModalComponent() != nullptr) // (a menu or a dialog the click opened)
            return;
        auto* focused = juce::Component::getCurrentlyFocusedComponent();
        if (focused != nullptr && ! inTextField (focused) && (focused == self || self->isParentOf (focused) || keepsKeys (focused)))
            return; // (the main window, or a part with its own keys, has them)
        self->grabKeyboardFocus();
    };
    takeKeys (this);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), takeKeys] { takeKeys (safe.getComponent()); });
}

bool MainComponent::pianoRollKeysHere() const
{
    return pianoRollDocked && pianoRollDockActive && pianoRoll.isShowing();
}

bool MainComponent::runDetailAction (const std::string& id)
{
    if (layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr) // round 190bu: the same keys, the track dock
    {
        if (id == "view.detailToggle")
            simpleWorkflow->toggleDock();
        else if (id == "view.detailSwitch")
            simpleWorkflow->cycleDockTab();
        else
            return false;
        return true;
    }
    if (! isClipLaunchWorkflow() || detailView == nullptr) // (Pattern workflow: the keys keep their old meaning)
        return false;
    if (id == "view.detailToggle")
    {
        DetailView::shownSetting = ! DetailView::shownSetting;
        detailView->setVisible (DetailView::shownSetting);
        playlistArea.resized();
        saveUiSettings();
    }
    else if (id == "view.detailClip")
        detailView->setPage (DetailView::Page::clip);
    else if (id == "view.detailDevices")
        detailView->setPage (DetailView::Page::devices);
    else if (id == "view.detailSwitch")
        detailView->togglePage();
    else if (id == "view.detailInfo") // (round 190jn: Live's Info View, only in its look)
    {
        if (! theme::livelook::active())
            return false;
        if (! DetailView::shownSetting) // (hidden: the detail view comes back with its Info View)
        {
            runDetailAction ("view.detailToggle");
            if (! DetailView::infoViewShown)
                detailView->toggleInfoView();
        }
        else
            detailView->toggleInfoView();
    }
    else
        return false;
    return true;
}

void MainComponent::openGridClip (int track, int scene)
{
    const auto& song = engine.getSong();
    if (! song.clipGrid)
        return;
    const auto* clip = launcher::clipAt (*song.clipGrid, track, scene);
    if (clip == nullptr)
        return;
    if (clip->kind == ClipKind::audio)
    {
        if (clip->channel >= 0 && clip->channel < (int) song.channels.size())
            openAudioEditorForChannel (engine, clip->channel);
    }
    else if (clip->kind == ClipKind::pattern && clip->pattern >= 0 && clip->pattern < (int) song.patterns.size())
    {
        selectPattern (clip->pattern);
        openPianoRoll();
    }
}

void MainComponent::setClipGridView (PlaylistArea::GridView view)
{
    shownGridView = view;
    projectGridView = (int) view; // (round 190xw: kept with the project, shown on the next entry)
    if (clipGridView != nullptr)
        playlistArea.setClipGrid (clipGridView.get(), view);
    if (auto* flip = dynamic_cast<ClipGridSwitch*> (clipGridSwitch.get()))
        flip->show (view);
    titlePlaylistPanel();
    if (toolbarLook != toolbarlayout::Look::fl)
        updateLookFields(); // (round 190iv: the control bar's view selector shows the new view at once)
}

void MainComponent::projectGridViewChanged()
{
    if (layoutStyle != layoutstyle::Style::clipLaunch || clipGridView == nullptr)
        return;
    const auto view = projectGridViewOr (unpickedGridView()); // (round 190y0)
    const auto picked = projectGridView;
    setClipGridView (view);
    projectGridView = picked; // (showing the project's view is no pick: a project without one keeps none)
}

juce::String MainComponent::playlistTitleForCheck() const { return workspace.getTitle (Panel::playlist); }
int MainComponent::alsSavedViewForCheck (const juce::File& file) { return alsSavedView (file); }

void MainComponent::titlePlaylistPanel()
{
    // round 190xw (B8, K-layoutClipLaunch / C-clipGrid A06): Live's names for its two views; FL's "Playlist" elsewhere
    const auto title = layoutStyle != layoutstyle::Style::clipLaunch || clipGridView == nullptr ? juce::String ("Playlist")
                       : shownGridView == PlaylistArea::GridView::grid                          ? juce::String ("Session")
                                                                                                 : juce::String ("Arrangement");
    workspace.setTitle (Panel::playlist, title);
}

void MainComponent::selectTabForSnapshot (int tab)
{
    const Panel panels[] = { Panel::channelRack, Panel::pianoRoll, Panel::playlist, Panel::mixer };
    const auto panel = panels[juce::jlimit (0, 3, tab)];

    if (panel == Panel::pianoRoll)
    {
        const auto& song = engine.getSong();
        std::vector<int> counts (song.channels.size(), 0);

        for (const auto& n : song.activePattern().notes)
            if (n.channel >= 0 && n.channel < (int) counts.size())
                ++counts[(std::size_t) n.channel];

        if (! counts.empty())
            engine.setSelectedChannel ((int) (std::max_element (counts.begin(), counts.end()) - counts.begin()));
    }

    // each view on its own: the panel maximized over the workspace (issue #192: a maximized panel now fills only what a
    // docked Browser leaves, as FL's; here the Browser is left undocked behind it, so the pictures and --paintbench /
    // --uiperf keep the whole workspace for the view, exactly as before)
    workspace.resetLayout();
    workspace.dockBrowser (workspace::Dock::none);
    workspace.show (panel);
    workspace.toggleMaximised (panel);
    refreshPanelButtons();

    if (panel == Panel::pianoRoll)
        pianoRoll.scrollToNotes();

    if (panel == Panel::playlist)
        playlist.resized(); // update the scrollbars for the loaded song

    if (panel == Panel::mixer)
        mixer.selectFirstTrackWithEffects();
}

void MainComponent::showDesktopForSnapshot (bool extraPanels)
{
    workspace.resetLayout();
    if (auto* stage = dynamic_cast<DanceStage*> (danceStage.get()))
        stage->update(); // (the project's dancers now: no timer runs before the picture)

    if (extraPanels)
    {
        workspace.show (Panel::mixer);
        workspace.show (Panel::pianoRoll);
        pianoRoll.scrollToNotes();
        workspace.show (Panel::channelRack);
    }

    refreshPanelButtons();
}

void MainComponent::showPanelsForSnapshot (std::initializer_list<Panel> panels)
{
    workspace.resetLayout();
    for (const auto panel : panels)
        workspace.show (panel);
    refreshPanelButtons();
}

// --- patterns ------------------------------------------------------------------------------------

void MainComponent::selectPattern (int index)
{
    if (index >= 0 && index < (int) engine.getSong().patterns.size() && index != engine.getSong().currentPattern)
        engine.editSong ([index] (Song& s) { s.currentPattern = index; }, false);
}

void MainComponent::stepPatternFromSelector (int delta)
{
    // FL's selector goes on past the last pattern (rack ops stepPatternCreating: one new empty pattern at most)
    const auto& song = engine.getSong();
    if (stepCreatesPattern (song, delta)) // (round 190ne: counted over the listed patterns, track clips left out)
        engine.editSong ([delta] (Song& s) { s.currentPattern = stepPatternCreating (s, delta); });
    else
        selectPattern (stepPattern (song, delta));
}

void MainComponent::appendNewPattern()
{
    engine.editSong ([] (Song& s) {
        Pattern p;
        p.name = newPatternName (s);
        s.patterns.push_back (std::move (p));
        s.currentPattern = (int) s.patterns.size() - 1;
    });
}

void MainComponent::nextEmptyPattern()
{
    engine.editSong ([] (Song& s) { gotoNextEmptyPattern (s); });
    // (issue #557: F4 on a selected Playlist track looked like the track's rename: the box says what it names)
    showRenamePattern (engine.getSong().currentPattern, tr ("Next empty pattern (and name it)"));
}

void MainComponent::deleteCurrentPattern()
{
    // FL's Patterns › Delete (Ctrl+Shift+Del); the last pattern stays
    if (engine.getSong().patterns.size() > 1)
        engine.editSong ([] (Song& s) { s.removePattern (s.currentPattern); });
}

void MainComponent::insertPatternHere()
{
    engine.editSong ([] (Song& s) { insertPattern (s, s.currentPattern, newPatternName (s)); });
}

// --- window menus ------------------------------------------------------------------------------

// Each window's own items, at the top of the menu in its title bar (FL keeps an editor's options in the
// small menu at the left of its title bar). Items run the key map's actions, so they show their keys.
void MainComponent::addPanelMenuItems (Panel panel, juce::PopupMenu& menu)
{
    auto action = [this] (juce::PopupMenu& m, const char* id, const juce::String& text, bool enabled = true, bool ticked = false) {
        m.addItem (text + shortcutText (id), enabled, ticked, [this, id] { runAction (id); });
    };
    auto zoomMenu = [&action] (const juce::String& prefix) {
        juce::PopupMenu zoom;
        const std::pair<const char*, const char*> items[] = {
            { "zoomIn", TR_NOOP ("Zoom in") }, { "zoomOut", TR_NOOP ("Zoom out") }, { "zoom1", TR_NOOP ("Zoom: one bar") },
            { "zoom2", TR_NOOP ("Zoom: four bars") }, { "zoom3", TR_NOOP ("Zoom: sixteen bars") },
            { "zoomAll", TR_NOOP ("Zoom to show everything") }, { "zoomSelection", TR_NOOP ("Zoom to the selection") },
            { "previousView", TR_NOOP ("Previous view") }, // round 190qe (D2-PL8)
            { "centrePlayhead", TR_NOOP ("Center the view on the playhead") }
        };
        for (const auto& [id, text] : items)
            if (const auto* a = keys::findAction ((prefix + id).toStdString())) // the key map holds the id strings
                action (zoom, a->id, tr (text));
        return zoom;
    };

    switch (panel)
    {
        case Panel::channelRack:
        {
            menu.addSubMenu (tr ("Pattern"), makePatternMenu());
            menu.addSeparator();
            action (menu, "rack.graphEditor", tr ("Graph lanes (velocity, pan, pitch...)"), true, rack.areGraphLanesShown());
            action (menu, "rack.pianoRollView", tr ("Piano-roll view of all channels"), true, rack.isPianoRollView());
            action (menu, "rack.rotateLeft", tr ("Rotate the selected channels' steps left"));
            action (menu, "rack.rotateRight", tr ("Rotate the selected channels' steps right"));
            juce::PopupMenu sort;
            sort.addItem (tr ("By name"), [this] { rack.sortChannels (ChannelSort::name); });
            sort.addItem (tr ("By color"), [this] { rack.sortChannels (ChannelSort::colour); });
            sort.addItem (tr ("By mixer insert"), [this] { rack.sortChannels (ChannelSort::insert); });
            sort.addItem (tr ("By type"), [this] { rack.sortChannels (ChannelSort::type); });
            menu.addSubMenu (tr ("Sort channels"), sort);
            menu.addItem (tr ("Select unused channels"), [this] { rack.selectUnused(); });
            // FL's SSMenu "Create layer with selected channels" (ChanCreateLayerMenu, rack-0056; round 190vt, QW-F5): FL has it
            // after Clone / Delete selected and before Move up / Sort; LYNX's menu has no Clone / Delete here, so before Group
            menu.addItem (tr ("Create layer with selected channels"), ! engine.getSelectedChannels().empty(), false, [this] { rack.createLayerWithSelected(); });
            action (menu, "rack.groupSelected", tr ("Group selected..."));
            // round 190ta (the 0.1.33 REA gap-hunt): FL's SSMenu items between Group selected and Transpose selected
            // (rea190bc/areas/rack.tsv rack-0065..0070): Color selected › Gradient... / Random / All..., Mute / Unmute selected
            addRackSelectionItems190ta (menu, false);
            // FL: after Color / Mute / Unmute selected (round 190ri)
            menu.addItem (tr ("Transpose selected..."), ! engine.getSelectedChannels().empty(), false, [this] { rack.transposeSelected(); });
            // round 190ta: FL's next SSMenu items (rack-0072..0078, rack-0084): Set swing mix for selected › 0 % ... 100 %,
            // Custom..., and Select mixer tracks for the selected channels
            addRackSelectionItems190ta (menu, true);
            // FL 2026's next part (capture 190mf A4, fl-rack-options-menu.png): Zip selected Alt+Z, Unzip all Alt+U (round 190mk)
            menu.addSeparator();
            action (menu, "rack.zipSelected", tr ("Zip selected"), ! engine.getSelectedChannels().empty());
            action (menu, "rack.unzipAll", tr ("Unzip all"), std::any_of (engine.getSong().channels.begin(), engine.getSong().channels.end(),
                                                                         [] (const ChannelDef& c) { return c.zipped; }));
            // FL's "Restretch all Ctrl+Alt+R" after a line (round 190mp, DE-38; capture 190mp A2, REA ChanRestretchMenuClick →
            // FUN_00fe7510: every channel stretched offline is stretched again). Greyed with no such channel (FL in Thief)
            menu.addSeparator();
            action (menu, "rack.restretchAll", tr ("Restretch all"), restretchableChannels (engine.getSong()) > 0);
            menu.addSectionHeader (tr ("Options")); // (FL's SSMenu: "Mute removed steps" is in its Options part)
            {
                // FL's "Auto resize" › Off / Minimum height / Maximum height, a line, Resize now (round 190zg-b, rack-0101..0104;
                // captures fl28c.png, fl29-31-rack-submenus.png: radio items, Minimum height ticked; Resize now greyed while Off)
                juce::PopupMenu resize;
                const auto mode = ChannelRackComponent::autoResize;
                const auto setMode = [this] (int m) {
                    ChannelRackComponent::autoResize = m;
                    if (m != ChannelRackComponent::autoResizeOff)
                        fitChannelRack (false);
                    saveUiSettings();
                };
                resize.addItem (juce::PopupMenu::Item (tr ("Off")).setTicked (mode == ChannelRackComponent::autoResizeOff)
                                    .setAction ([setMode] { setMode (ChannelRackComponent::autoResizeOff); }));
                resize.addItem (juce::PopupMenu::Item (tr ("Minimum height")).setTicked (mode == ChannelRackComponent::autoResizeMinimum)
                                    .setAction ([setMode] { setMode (ChannelRackComponent::autoResizeMinimum); }));
                resize.addItem (juce::PopupMenu::Item (tr ("Maximum height")).setTicked (mode == ChannelRackComponent::autoResizeMaximum)
                                    .setAction ([setMode] { setMode (ChannelRackComponent::autoResizeMaximum); }));
                resize.addSeparator();
                resize.addItem (juce::PopupMenu::Item (tr ("Resize now")).setEnabled (mode != ChannelRackComponent::autoResizeOff)
                                    .setAction ([this] { fitChannelRack (false); }));
                menu.addSubMenu (tr ("Auto resize"), resize);
            }
            {
                // FL's "Channel button width" › 100 % ... 400 %, Custom (N%), Size to fit (round 190mk, DE-39; capture 190mk
                // A2.1: radio items, before "Channel name alignment")
                juce::PopupMenu widths;
                const auto now = ChannelRackComponent::buttonWidthPercent;
                const auto setWidth = [this] (int percent) {
                    rack.setButtonWidth (percent);
                    rack.resized();
                    saveUiSettings();
                };
                for (const auto p : { 100, 200, 300, 400 })
                    widths.addItem (juce::PopupMenu::Item (juce::String (p) + "%").setTicked (now == p).setAction ([setWidth, p] { setWidth (p); }));
                const auto custom = now > 0 && now % 100 != 0;
                widths.addItem (juce::PopupMenu::Item (tr ("Custom ({0}%)", { juce::String (custom ? now : 100) })).setTicked (custom).setAction ([this, setWidth] {
                    auto* window = new juce::AlertWindow (tr ("Channel button width"), tr ("Width in percent (100 to 400):"), juce::MessageBoxIconType::NoIcon);
                    window->addTextEditor ("percent", juce::String (juce::jmax (100, ChannelRackComponent::buttonWidthPercent)));
                    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
                    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                    window->enterModalState (true, juce::ModalCallbackFunction::create ([setWidth, window] (int result) {
                                                 const auto v = window->getTextEditorContents ("percent").retainCharacters ("0123456789").getIntValue();
                                                 if (result == 1 && v > 0)
                                                     setWidth (juce::jlimit (100, 400, v));
                                             }),
                                             true);
                    keepAboveMainWindow (*window);
                }));
                widths.addSeparator();
                widths.addItem (juce::PopupMenu::Item (tr ("Size to fit")).setTicked (now == 0).setAction ([setWidth] { setWidth (0); }));
                menu.addSubMenu (tr ("Channel button width"), widths);
            }
            {
                // FL's "Channel name alignment" › Left / Center (round 190kd; FL 2026: Options, before "Colorful channel controls",
                // radio items, Center ticked by default)
                juce::PopupMenu align;
                const auto set = [this] (bool left) {
                    ChannelRackComponent::nameAlignLeft = left;
                    rack.repaint();
                    saveUiSettings();
                };
                align.addItem (juce::PopupMenu::Item (tr ("Left")).setTicked (ChannelRackComponent::nameAlignLeft).setAction ([set] { set (true); }));
                align.addItem (juce::PopupMenu::Item (tr ("Center")).setTicked (! ChannelRackComponent::nameAlignLeft).setAction ([set] { set (false); }));
                menu.addSubMenu (tr ("Channel name alignment"), align);
            }
            // FL 2026's next item but one (round 190zg-b, rack-0117; capture fl28c.png: after "Colorful channel controls",
            // before "Mute removed steps"; off by default)
            menu.addItem (tr ("Focus selected channel on playback"), true, ChannelRackComponent::focusOnPlayback, [this] {
                ChannelRackComponent::focusOnPlayback = ! ChannelRackComponent::focusOnPlayback;
                saveUiSettings();
            });
            menu.addItem (tr ("Mute removed steps"), true, ChannelRackComponent::muteRemovedSteps, [this] {
                ChannelRackComponent::muteRemovedSteps = ! ChannelRackComponent::muteRemovedSteps;
                saveUiSettings();
            });
            // FL 2026's next item there (round 190ld, DE-26): the mixer track number boxes on / off (Alt+M)
            menu.addItem (tr ("Show mixer track selectors") + shortcutText ("rack.mixerSelectors"), true, ChannelRackComponent::showMixerSelectors,
                          [this] { runAction ("rack.mixerSelectors"); });
            // FL's place for it (round 190cj, seen in FL 2026: Channel rack menu > Options, after "Mute removed steps" and
            // "Show mixer track selectors"; it was in Settings > General): a row's miniature shows the whole pattern
            menu.addItem (tr ("Show complete piano roll preview"), true, ChannelRackComponent::completePreview.load(), [this] {
                ChannelRackComponent::completePreview.store (! ChannelRackComponent::completePreview.load());
                rack.repaint();
                saveUiSettings();
            });
            // FL 2026's next item (capture 190mf A4; round 190mk, DE-33)
            menu.addItem (tr ("Show a mute button on the piano roll preview"), true, ChannelRackComponent::previewMuteButton, [this] {
                ChannelRackComponent::previewMuteButton = ! ChannelRackComponent::previewMuteButton;
                rack.repaint();
                saveUiSettings();
            });
            break;
        }
        case Panel::playlist:
            menu.addItem (tr ("Maximize or restore the Playlist") + shortcutText ("panel.maximisePlaylist"), [this] {
                workspace.toggleMaximised (Panel::playlist);
                refreshPanelButtons();
            });
            if (playlist.toolbarLeftOut()) // (round 193d: no room for the toolbar's own "More tools")
                menu.addSubMenu (tr ("More tools"), playlist.moreToolsMenu());
            menu.addSeparator();
            // FL's Playlist menu › Edit and › Select (round 189e: FL's items and order; the clip items below moved there)
            menu.addSubMenu (tr ("Edit"), playlist.editMenu());
            menu.addSubMenu (tr ("Select"), playlist.selectMenu());
            menu.addSeparator();
            action (menu, "playlist.ripple", tr ("Ripple editing (resizing and deleting move the later clips)"), true, playlist.isRippleOn());
            action (menu, "playlist.rippleDelete", tr ("Delete the selected clips and close the gaps"));
            // FL's legacy Pattern Blocks (round 170f, issue #60): FL 10's "Enable legacy pattern blocks", per project here
            action (menu, "playlist.patternBlocks", tr ("Pattern blocks (current project)"), true, engine.getSong().patternBlocksOn);
            action (menu, "playlist.blocksToClips", tr ("Turn pattern blocks into clips"), ! engine.getSong().blocks.empty());
            action (menu, "playlist.automationLanes", tr ("Automation lanes"), true, autolanes::shown()); // round 177b
            action (menu, "playlist.trackInserts", tr ("Show insert effects on linked tracks"), true, PlaylistComponent::showTrackInserts); // round 190ht
            // round 190op (P4, LYNX extra; always offered while the project holds hidden tracks)
            if (const auto hidden = trackstates::hiddenCount (engine.getSong());
                hidden > 0 || trackstates::patternMenus() || layoutStyle != layoutstyle::Style::pattern)
            {
                action (menu, "playlist.showHiddenTracks", tr ("Show hidden tracks ({0})", { juce::String (hidden) }), true, PlaylistComponent::showHiddenTracks);
                action (menu, "playlist.hideUnusedTracks", tr ("Hide unused tracks"));
            }
            workflowextras::addPlaylistMenuItems ([&] (const char* id, const juce::String& text, bool enabled, bool ticked) { action (menu, id, text, enabled, ticked); });
            action (menu, "playlist.follow", tr ("Follow the playhead (auto scrolling)"), true, EditorGlobals::get().isFollowing (false));
            action (menu, "playlist.quantizeStarts", tr ("Quantize the clips' starts"));
            action (menu, "playlist.quantizeHalf", tr ("Quantize the clips' starts 50% (halfway to the grid)"));
            {
                // (round 177d: FL's Playlist menu › Picker panel; round 190he, issue #175: its first item, Enable, Alt+P)
                juce::PopupMenu pickerPanel;
                action (pickerPanel, "playlist.pickerPanel", tr ("Enable"), layoutStyle != layoutstyle::Style::simple, pickerPanelOn);
                pickerPanel.addSeparator();
                const auto tools = picker.pickerMenu();
                for (juce::PopupMenu::MenuItemIterator it (tools); it.next();)
                    pickerPanel.addItem (it.getItem());
                menu.addSubMenu (tr ("Picker panel"), pickerPanel);
            }
            {
                // round 190zp-c (C-patterns 81f060): FL's Playlist menu › Edit patterns in (EEEditPatternsInMenu, after Target
                // channel / Current clip source in FL's menu; its captions and hints): the setting of Settings › General,
                // then "Scroll to position" (EEEditPatternsAdjustStartTimeMenu, off in FL's DFM)
                juce::PopupMenu editIn;
                const std::pair<const char*, const char*> choices[] {
                    { TR_NOOP ("Automatic"), TR_NOOP ("Edit patterns in the piano roll when there are notes, otherwise use the channel rack") },
                    { TR_NOOP ("Channel rack"), TR_NOOP ("Always edit patterns in the channel rack") },
                    { TR_NOOP ("Piano roll"), TR_NOOP ("Always edit patterns in the piano roll") },
                    { TR_NOOP ("Piano roll or event editor"), TR_NOOP ("Edit patterns in the event editor when there are events and no piano roll notes") },
                };
                for (int i = 0; i < 4; ++i)
                    quickpick::addRadioItem (editIn, tr (choices[i].first), PlaylistComponent::editPatternsIn == i, [this, i] {
                        PlaylistComponent::editPatternsIn = i;
                        saveUiSettings();
                    });
                {
                    int i = 0;
                    for (juce::PopupMenu::MenuItemIterator it (editIn); it.next() && i < 4; ++i)
                        ui::setMenuItemHint (it.getItem(), tr (choices[i].second));
                }
                editIn.addSeparator();
                juce::PopupMenu::Item scroll (tr ("Scroll to position"));
                scroll.setTicked (PlaylistComponent::editPatternsScroll).setAction ([this] {
                    PlaylistComponent::editPatternsScroll = ! PlaylistComponent::editPatternsScroll;
                    saveUiSettings();
                });
                ui::setMenuItemHint (scroll, tr ("Adjust the position in the editor to where you clicked on the pattern clip"));
                editIn.addItem (std::move (scroll));
                menu.addSubMenu (tr ("Edit patterns in"), editIn);
            }
            action (menu, "playlist.stretchMode", tr ("Stretch audio when resizing audio clips"), true, EditorGlobals::get().stretchOnResize);
            {
                // FL 2026's Playlist menu › View › Track headers (round 190w; [DFM] EEViewMenu, FL's defaults)
                juce::PopupMenu view;
                auto option = [this, &view] (const juce::String& text, bool& setting) {
                    view.addItem (text, true, setting, [this, &setting] {
                        setting = ! setting;
                        playlist.headerOptionsChanged();
                    });
                };
                // round 190qe (D2-PL2): FL's View › Content section, its first item "Keep labels on screen" (on by default,
                // FL's PLForm\KeepLabelsOnScreen = 1; REA_rodada190qc), then FL's other Content items LYNX has, in FL's order
                view.addSectionHeader (tr ("Content"));
                option (tr ("Keep labels on screen"), keeplabels::on);
                // FL's View › "Hide collapsed grouped tracks" (round 190jf, B17; EEHideCollapsedAction)
                view.addItem (tr ("Hide collapsed grouped tracks"), true, PlaylistComponent::hideCollapsedGroups, [this] {
                    auto apply = [safe = juce::Component::SafePointer<MainComponent> (this)] {
                        if (safe == nullptr)
                            return;
                        PlaylistComponent::hideCollapsedGroups = ! PlaylistComponent::hideCollapsedGroups;
                        safe->playlist.headerOptionsChanged();
                        safe->saveUiSettings();
                    };
                    if (PlaylistComponent::hideCollapsedGroups || platform::testMode())
                    {
                        apply();
                        return;
                    }
                    // FL's question before switching it on (FLEngine string "Hiding collapsed tracks|This option hides...")
                    auto options = juce::MessageBoxOptions()
                                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                       .withTitle (tr ("Hiding collapsed tracks"))
                                       .withMessage (tr ("This option hides collapsed Playlist tracks. The parent track will show a down arrow icon to open hidden tracks. Proceed?"))
                                       .withButton (tr ("Yes"))
                                       .withButton (tr ("No"))
                                       .withAssociatedComponent (this);
                    juce::AlertWindow::showAsync (options, [apply] (int result) {
                        if (result == 1)
                            apply();
                    });
                });
                // FL's View › "Show fade previews" (#230, round 190nq; EEEnablePreviewFadesAction, on by default)
                view.addItem (tr ("Show fade previews"), true, PlaylistComponent::showFadePreviews, [this] {
                    PlaylistComponent::showFadePreviews = ! PlaylistComponent::showFadePreviews;
                    playlist.headerOptionsChanged();
                    saveUiSettings();
                });
                // round 190y1 (pro audit C35, LYNX extra): the waveforms' vertical zoom (also Alt+Shift+wheel over an audio clip)
                {
                    juce::PopupMenu waves;
                    // (round 190y5: the wheel gesture is not in the Pattern layout, which keeps FL's Shift+Alt+wheel)
                    const auto wheelZoom = layoutstyle::current() != layoutstyle::Style::pattern;
                    waves.addItem (tr ("Zoom in") + (wheelZoom ? "\tAlt+Shift+" + tr ("wheel") : juce::String()), PlaylistComponent::waveZoom < PlaylistComponent::waveZoomMax, false,
                                   [this] { playlist.setWaveZoom (PlaylistComponent::waveZoom * 1.5f); });
                    waves.addItem (tr ("Zoom out"), PlaylistComponent::waveZoom > 1.0f, false, [this] { playlist.setWaveZoom (PlaylistComponent::waveZoom / 1.5f); });
                    waves.addItem (tr ("Reset (100 %)"), PlaylistComponent::waveZoom != 1.0f, false, [this] { playlist.setWaveZoom (1.0f); });
                    view.addSubMenu (tr ("Waveform zoom (LYNX)"), waves);
                }
                // issue #277 (round 192e): the line through the clips' middle (core/MiddleLine.h); the Simple layout draws none
                {
                    juce::PopupMenu line;
                    const auto choice = [this, &line] (const juce::String& text, middleline::Law law) {
                        line.addItem (text, true, middleline::law() == law, [this, law] {
                            workflowextras::setExtra ("playlist.softMiddleLine", law == middleline::Law::soft);
                            middleline::set (law);
                            playlist.headerOptionsChanged();
                            saveUiSettings();
                        });
                    };
                    choice (tr ("As in FL Studio"), middleline::Law::asInFl);
                    choice (tr ("Soft at sample zoom (LYNX)"), middleline::Law::soft);
                    choice (tr ("Off"), middleline::Law::off);
                    view.addSubMenu (tr ("Middle line over audio clips"), line, layoutstyle::current() != layoutstyle::Style::simple);
                }
                view.addSectionHeader (tr ("Track headers"));
                option (tr ("Show controls on audio tracks"), PlaylistComponent::showAudioTrackControls);
                option (tr ("Show levels on audio tracks"), PlaylistComponent::showAudioTrackLevels);
                option (tr ("Show levels on instrument tracks"), PlaylistComponent::showInstrumentTrackLevels);
                // round 190so (#295, LYNX extra): the header meters wide, with the dB scale and the peak
                view.addItem (tr ("Wide track meters with the dB scale (LYNX)"), true, widemeter::on,
                              [] { workflowextras::setExtra ("playlist.wideMeters", ! widemeter::on); });
                // round 190ol (research190oe P1, owner decision O-1): LYNX's Sections lane, off by default in this layout (the
                // Simple layout has its title bar button, the Clip-launch layout none)
                view.addSeparator();
                view.addItem (tr ("Sections lane") + " (LYNX)", layoutStyle == layoutstyle::Style::pattern, sections::patternLaneOn(),
                              [] { workflowextras::setExtra ("playlist.sectionsLane", ! sections::patternLaneOn()); });
                // round 190pf (research190oe P13): LYNX's Chord lane, off by default, in every layout
                view.addItem (tr ("Chord lane") + " (LYNX)", true, chordlane::laneOn(),
                              [] { workflowextras::setExtra ("playlist.chordLane", ! chordlane::laneOn()); });
                // round 190oo (design review O-1, a LYNX extra): shade the faded part as the Clip-launch layout does
                view.addItem (tr ("Shade faded audio (LYNX)"), true, PlaylistComponent::shadeFadedAudio, [this] {
                    PlaylistComponent::shadeFadedAudio = ! PlaylistComponent::shadeFadedAudio;
                    playlist.headerOptionsChanged();
                    saveUiSettings();
                });
                // PR #267 (round 190qj, a LYNX extra): the selected tracks stand out, the others step back
                view.addItem (tr ("Dim unselected tracks (LYNX)"), true, PlaylistComponent::dimUnselectedTracks, [this] {
                    PlaylistComponent::dimUnselectedTracks = ! PlaylistComponent::dimUnselectedTracks;
                    playlist.headerOptionsChanged();
                    saveUiSettings();
                });
                // PR #268 (round 190qm, a LYNX extra): a switched-off track's whole row steps back
                view.addItem (tr ("Darken switched-off tracks (LYNX)"), true, PlaylistComponent::darkenMutedTracks, [this] {
                    PlaylistComponent::darkenMutedTracks = ! PlaylistComponent::darkenMutedTracks;
                    playlist.headerOptionsChanged();
                    saveUiSettings();
                });
                // round 190so (#294, kainproctor; LYNX extra): the returns and the Master at the bottom (Live / Bitwig)
                view.addItem (tr ("Master and return rows at the bottom of the Playlist (LYNX)"), layoutStyle != layoutstyle::Style::simple, mixerrows::shown,
                              [] { workflowextras::setExtra ("playlist.mixerRows", ! mixerrows::shown); });
                // issue #292 (round 190sw): the selected track's routing as cables beside the headers
                view.addItem (tr ("Routing cables beside the Playlist tracks (LYNX)"), true, routecables::on,
                              [] { workflowextras::setExtra ("playlist.routingCables", ! routecables::on); });
                menu.addSubMenu (tr ("View"), view);
            }
            {
                juce::PopupMenu trackTools;
                action (trackTools, "playlist.cloneTracks", tr ("Clone selected playlist track(s)"));
                action (trackTools, "playlist.lockAllToContent", tr ("Lock all playlist tracks to content"));
                action (trackTools, "playlist.unlockAllFromContent", tr ("Unlock all playlist tracks from content"));
                action (trackTools, "playlist.resetEmptyTracks", tr ("Reset empty playlist tracks"));
                action (trackTools, "playlist.collapseAllGroups", tr ("Collapse all grouped tracks"));
                action (trackTools, "playlist.expandAllGroups", tr ("Expand all grouped tracks"));
                menu.addSubMenu (tr ("Tools"), trackTools);
            }
            {
                // FL's Playlist Tools › EERenderPLSelectionMenu, EEPLRenderAllTracksMenu, EEPLRenderAllTrackGroupsMenu (round 168e)
                juce::PopupMenu consolidate;
                action (consolidate, "tools.consolidateSelection", tr ("From selection start"));
                action (consolidate, "tools.consolidateSelectionSongStart", tr ("From song start"));
                menu.addSubMenu (tr ("Consolidate playlist selection"), consolidate);
                menu.addSubMenu (tr ("Export all playlist tracks"), playlistTrackExportMenu (false));
                menu.addSubMenu (tr ("Export all playlist track groups"), playlistTrackExportMenu (true));
            }
            menu.addSubMenu (tr ("Zoom"), zoomMenu ("playlist."));
            // round 190tm (QUEUE 0.1.33 item 93): FL 2026's Playlist ▾ › Time markers, after Zoom (live check 190ti raw/a10:
            // ... Group, Zoom, Time markers, Picker panel), the ruler menu's submenu; Add jump to next bar at the song position
            menu.addSubMenu (tr ("Time markers"), playlist.timeMarkersMenu (playlist.songPositionForMenu()));
            menu.addSeparator();
            // FL's Performance mode (round 165m)
            action (menu, "playlist.performanceMode", tr ("Performance mode"), true, engine.getSong().performanceMode);
            action (menu, "playlist.zoomPerformance", tr ("Zoom on performance clips"), engine.getSong().performanceZoneEnd() > 0);
            action (menu, "playlist.perfClipProgress", tr ("Performance clip progress"), true, playlist.clipProgressShown());
            action (menu, "playlist.perfTrackProgress", tr ("Performance track progress"), true, playlist.trackProgressShown());
            break;
        case Panel::pianoRoll:
        {
            juce::PopupMenu tools;
            for (const auto* id : { "pianoRoll.riffMachine", "pianoRoll.chordProgression", "pianoRoll.articulate", "pianoRoll.quantize",
                                    "pianoRoll.chop", "pianoRoll.arpeggiate", "pianoRoll.strum", "pianoRoll.flam", "pianoRoll.claw",
                                    "pianoRoll.limit", "pianoRoll.flip", "pianoRoll.randomise", "pianoRoll.scaleLevels", "pianoRoll.lfo",
                                    "pianoRoll.runLastScript" })
                if (const auto* a = keys::findAction (id))
                    action (tools, a->id, tr (a->description));
            menu.addSubMenu (tr ("Tools"), tools);
            action (menu, "pianoRoll.quickQuantize", tr ("Quick quantize (starts and lengths)"));
            action (menu, "pianoRoll.quantizeStarts", tr ("Quantize starts"));
            action (menu, "pianoRoll.quantizeHalf", tr ("Quantize starts 50% (halfway to the grid)"));
            action (menu, "pianoRoll.follow", tr ("Follow the playhead (auto scrolling)"), true, EditorGlobals::get().isFollowing (true));
            menu.addSubMenu (tr ("Zoom"), zoomMenu ("pianoRoll."));
            menu.addItem (tr ("Snap notes to the scale") + shortcutText ("pianoRoll.scaleSnap"), pianoRoll.hasScale(), pianoRoll.isScaleSnapOn(),
                          [this] { pianoRoll.setScaleSnap (! pianoRoll.isScaleSnapOn()); });
            break;
        }
        case Panel::mixer:
            action (menu, "mixer.moveLeft", tr ("Move the selected inserts left"));
            action (menu, "mixer.moveRight", tr ("Move the selected inserts right"));
            menu.addSeparator();
            action (menu, "mixer.linkChannels", tr ("Route selected channels to this track"));
            action (menu, "mixer.linkChannelsFrom", tr ("Route selected channels starting from this track"));
            action (menu, "mixer.selectLinkedChannels", tr ("Select the channels linked to the selected insert"));
            break;
        case Panel::browser:
            action (menu, "browser.search", tr ("Search the Browser"));
            browser.addViewItems (menu); // what it lists, which folders it shows (round 163)
            menu.addItem (tr ("Add folder..."), [this] { browser.addUserFolder(); });
            action (menu, "view.sampleBrowser", tr ("Sample browser (separate window)"));
            menu.addSeparator();
            // the search index (round 162, issue #9): searches read it; it follows changed folders by itself
            menu.addSectionHeader (browser.searchIndexStatus());
            menu.addItem (tr ("Refresh search index"), [this] { browser.refreshSearchIndex (false); });
            menu.addItem (tr ("Rebuild search index"), [this] { browser.refreshSearchIndex (true); });
            break;
        default:
            break;
    }
}

// --- quick-add palette and history -------------------------------------------------------------

int MainComponent::closeTransientPopupsForAppChange()
{
    int closed = 0;
    if (actionSearch != nullptr)
    {
        actionSearch = nullptr; // (as F12's close: round 190ri)
        ++closed;
    }
    if (pluginPickerView != nullptr) // (its backdrop is a picture of the screen as it was: stale once another app is in front)
    {
        togglePluginPicker();
        ++closed;
    }
    if (projectPickerView != nullptr)
    {
        toggleProjectPicker();
        ++closed;
    }
    // call-out boxes: JUCE's own timer closes them out of front too; the self-test's simulated change goes this way
    std::vector<juce::Component::SafePointer<juce::CallOutBox>> boxes;
    auto& modals = *juce::ModalComponentManager::getInstance();
    for (int i = 0; i < modals.getNumModalComponents(); ++i)
        if (auto* box = dynamic_cast<juce::CallOutBox*> (modals.getModalComponent (i)))
            boxes.emplace_back (box);
    for (auto& box : boxes)
        if (box != nullptr)
        {
            box->dismiss();
            ++closed;
        }
    if (quickTips != nullptr && quickTips->isVisible())
    {
        quickTips->hideTip();
        ++closed;
    }
    ui::hideValueTip();
    return closed;
}

void MainComponent::togglePluginPicker()
{
    // FL's ShowPluginPickerAction (F8): opens the picker over the main window, or closes it (REA_rodada169k §2.5)
    if (pluginPickerView != nullptr)
    {
        auto old = std::move (pluginPickerView);
        juce::MessageManager::callAsync ([keep = std::shared_ptr<juce::Component> (std::move (old))] {}); // (it may be on the stack)
        return;
    }
    PluginPickerTargets targets;
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    targets.addInstrument = [safe] (ChannelDef c) {
        if (safe == nullptr)
            return;
        safe->rack.addChannel (std::move (c), true);
        safe->showPanel (Panel::channelRack);
    };
    targets.addEffect = [safe] (EffectSlot slot) {
        if (safe == nullptr)
            return;
        auto cancelled = false; // (round 192a)
        if (! safe->mixer.addEffectToSelected (std::move (slot), &cancelled))
            ui::notify ({ ui::Notice::Kind::problem, tr ("The selected insert has no free effect slot"), tr ("Remove an effect from it, or select another insert in the Mixer."), {}, {}, 0, "mixer.noFreeSlot" }); // (round 190qx: a notice)
        else if (! cancelled)
        {
            safe->showPanel (Panel::mixer);
            // FL opens the new effect's window (round 171c, its "insert effect plugin")
            const auto track = safe->mixer.getSelectedTrack();
            if (track >= 0 && track < (int) safe->engine.getSong().mixer.size())
                safe->mixer.openSlotEditor (track, (int) safe->engine.getSong().mixer[(std::size_t) track].effects.size() - 1);
        }
    };
    targets.close = [safe] {
        if (safe != nullptr && safe->pluginPickerView != nullptr)
            safe->togglePluginPicker();
    };
    targets.showMixer = [safe] { // (an effect dragged out of the picker: FL brings up the Mixer)
        if (safe != nullptr)
            safe->showPanel (Panel::mixer);
    };
    targets.openBrowser = [safe] (const std::string& category, bool generators) {
        if (safe == nullptr)
            return;
        safe->showPanel (Panel::browser);
        safe->browser.showPluginDatabase (category.empty() ? juce::String() : tr (category.c_str()), category.empty() ? -1 : (generators ? 1 : 0));
    };
    targets.dragOwner = [safe]() -> juce::Component* { return safe.getComponent(); };
    // (round 190y4, audit row 298: LYNX_TRACE_UI logs each part of the opening that takes long)
    {
        const uitrace::Scope part ("plugin picker: view made", false);
        pluginPickerView = makePluginPickerView (engine, std::move (targets));
    }
    // FL's picker form covers the work area of the main window's monitor, whatever the main window's size (round 175b:
    // FL at 1280 × 720 in a 1920 screen still opens it over the whole screen), and lets the screen show through
    const auto* top = getTopLevelComponent();
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = displays.getDisplayForRect (top != nullptr ? top->getScreenBounds() : getScreenBounds());
    const auto area = display != nullptr ? display->userArea : getScreenBounds();
    {
        const uitrace::Scope part ("plugin picker: screen taken", false);
        takePluginPickerBackdrop (*pluginPickerView, area);
    }
    pluginPickerView->setBounds (area);
    const uitrace::Scope part ("plugin picker: window made", false);
    pluginPickerView->addToDesktop (0); // (no frame, not on the taskbar)
    pluginPickerView->setVisible (true);
    pluginPickerView->toFront (true);
    pluginPickerView->grabKeyboardFocus();
}

void MainComponent::toggleProjectPicker()
{
    // FL's Project picker (View › Project picker, Ctrl+F8; round 190my, DF-143): the Plugin picker's form over the screen
    // with the project's patterns and channels; again = closed
    if (projectPickerView != nullptr)
    {
        auto old = std::move (projectPickerView);
        juce::MessageManager::callAsync ([keep = std::shared_ptr<juce::Component> (std::move (old))] {}); // (it may be on the stack)
        return;
    }
    ProjectPickerTargets targets;
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    targets.pickPattern = [safe] (int index) {
        if (safe == nullptr || index >= (int) safe->engine.getSong().patterns.size()) // (round 190rf: a tile of the song before)
            return;
        if (index < 0)
            safe->appendNewPattern();
        else
            safe->selectPattern (index);
    };
    targets.pickChannel = [safe] (int channel) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (channel, (int) safe->engine.getSong().channels.size()))
            return;
        safe->engine.setSelectedChannel (channel); // (FL, capture 190my A4: the channel's window opens)
        safe->rack.showEditor (channel);
    };
    targets.revealPattern = [safe] (int pattern) {
        if (safe == nullptr || ! juce::isPositiveAndBelow (pattern, (int) safe->engine.getSong().patterns.size()))
            return;
        safe->showPanel (Panel::browser);
        safe->browser.revealProjectPattern (pattern);
    };
    targets.close = [safe] {
        if (safe != nullptr && safe->projectPickerView != nullptr)
            safe->toggleProjectPicker();
    };
    targets.dragOwner = [safe]() -> juce::Component* { return safe.getComponent(); };
    projectPickerView = makeProjectPickerView (engine, std::move (targets));
    const auto* top = getTopLevelComponent();
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = displays.getDisplayForRect (top != nullptr ? top->getScreenBounds() : getScreenBounds());
    const auto area = display != nullptr ? display->userArea : getScreenBounds();
    takeProjectPickerBackdrop (*projectPickerView, area);
    projectPickerView->setBounds (area);
    projectPickerView->addToDesktop (0); // (no frame, not on the taskbar)
    projectPickerView->setVisible (true);
    projectPickerView->toFront (true);
    projectPickerView->grabKeyboardFocus();
}

void MainComponent::showQuickAdd()
{
    QuickAddTargets targets;
    targets.effectsFirst = workspace.getFocused() == Panel::mixer;
    targets.addInstrument = [this] (ChannelDef c) {
        rack.addChannel (std::move (c), true);
        showPanel (Panel::channelRack);
    };
    targets.addEffect = [this] (EffectSlot slot) {
        if (! mixer.addEffectToSelected (std::move (slot)))
            ui::notify ({ ui::Notice::Kind::problem, tr ("The selected insert has no free effect slot"), tr ("Remove an effect from it, or select another insert in the Mixer."), {}, {}, 0, "mixer.noFreeSlot" }); // (round 190qx: a notice)
        else
            showPanel (Panel::mixer);
    };
    openToolWindow (makeQuickAddPalette (engine, std::move (targets)), tr ("Quick-add palette"), "quickadd");
}

std::unique_ptr<juce::Component> MainComponent::makeQuickAddForSnapshot()
{
    QuickAddTargets targets;
    targets.addInstrument = [] (ChannelDef) {};
    targets.addEffect = [] (EffectSlot) {};
    return makeQuickAddPalette (engine, std::move (targets));
}

// --- round 190ch: Lyrics / Notes and Reference match ------------------------------------------------------------------
bool MainComponent::isLyricsShowing() const
{
    return (lyricsDock != nullptr && lyricsDock->getParentComponent() != nullptr) || lyricsWindowPanel != nullptr;
}

LyricsPanel* MainComponent::getLyricsPanelForSnapshot()
{
    showLyrics (false);
    return static_cast<LyricsPanel*> (lyricsDock.get());
}

void MainComponent::hideLyrics()
{
    if (lyricsDock != nullptr && lyricsDock->getParentComponent() != nullptr)
    {
        static_cast<LyricsPanel&> (*lyricsDock).commit();
        playlistArea.setSideDock (nullptr, 0);
    }
    if (lyricsWindowPanel != nullptr)
        closeToolWindowOf (*lyricsWindowPanel);
}

void MainComponent::toggleLyrics()
{
    if (isLyricsShowing())
        hideLyrics();
    else
        showLyrics (false);
}

void MainComponent::showLyrics (bool floating)
{
    hideLyrics();
    if (floating)
    {
        LyricsPanel::Hooks hooks;
        hooks.toggleFloating = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->showLyrics (false);
        }); };
        auto panel = std::make_unique<LyricsPanel> (engine, std::move (hooks));
        panel->setFloating (true);
        panel->setSize (420, 560);
        lyricsWindowPanel = panel.get();
        openToolWindow (std::move (panel), tr ("Lyrics"), "lyrics");
        return;
    }
    if (lyricsDock == nullptr)
    {
        LyricsPanel::Hooks hooks;
        hooks.close = [this] { hideLyrics(); };
        hooks.toggleFloating = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->showLyrics (true);
        }); };
        lyricsDock = std::make_unique<LyricsPanel> (engine, std::move (hooks));
        lyricsDock->setComponentID ("lyricsDock"); // (round 190yn: the Tools guide's Show me rings the docked panel)
    }
    // the dock on the right of the Playlist is one place: the Simple workflow's Finish dock gives way
    if (simpleWorkflow != nullptr && simpleWorkflow->isFinishShowing())
        simpleWorkflow->hideFinish();
    if (notesDock != nullptr && notesDock->getParentComponent() != nullptr) // (round 190tj: and the docked Notes window)
        static_cast<NotesPanel&> (*notesDock).commit();
    static_cast<LyricsPanel&> (*lyricsDock).refresh();
    if (! workspace.isPanelVisible (Panel::playlist))
    {
        workspace.show (Panel::playlist);
        refreshPanelButtons();
    }
    playlistArea.setSideDock (lyricsDock.get(), LyricsPanel::width);
}

// Round 190lx (DS-42, capture 190lr B21): BandLab's Sounds panel docks on the right from the timeline's top down to the
// bottom bar, 401 px wide, and narrows the timeline and the track dock under it (the Playlist area's side dock does both).
// It shares that place with Lyrics / Notes and the Finish dock: the one shown last stays.
void MainComponent::showLoopsDock()
{
    if (loopsDock == nullptr)
        loopsDock = BrowserComponent::makeLoopsDock (engine, [this] (BrowserComponent& b) { connectBrowser (b); }, [this] {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
                if (safe != nullptr)
                    safe->hideLoopsDock();
            });
        });
    else if (auto* b = BrowserComponent::browserOfLoopsDock (loopsDock.get()))
        b->setLoopsShown (true);
    if (isLoopsDockShowing())
        return;
    if (simpleWorkflow != nullptr && simpleWorkflow->isFinishShowing())
        simpleWorkflow->hideFinish();
    if (lyricsDock != nullptr && lyricsDock->getParentComponent() != nullptr)
        static_cast<LyricsPanel&> (*lyricsDock).commit();
    if (notesDock != nullptr && notesDock->getParentComponent() != nullptr) // (round 190tj)
        static_cast<NotesPanel&> (*notesDock).commit();
    if (! workspace.isPanelVisible (Panel::playlist))
    {
        workspace.show (Panel::playlist);
        refreshPanelButtons();
    }
    playlistArea.setSideDock (loopsDock.get(), BrowserComponent::loopsDockWidth);
}

void MainComponent::hideLoopsDock()
{
    if (isLoopsDockShowing())
        playlistArea.setSideDock (nullptr, 0);
}

void MainComponent::showReferenceMatch (const juce::File& reference)
{
    if (auto* open = findToolWindow ("referenceMatch"))
    {
        open->toFront (true);
        if (auto* panel = dynamic_cast<ReferenceMatchPanel*> (open->getContentComponent()); panel != nullptr && reference.existsAsFile())
            panel->useReference (reference);
        return;
    }
    ReferenceMatchPanel::Hooks hooks;
    hooks.showMaster = [this] {
        workspace.show (Panel::mixer);
        mixer.selectTrack (0);
        refreshPanelButtons();
    };
    auto panel = std::make_unique<ReferenceMatchPanel> (engine, std::move (hooks));
    referenceMatchPanel = panel.get();
    if (reference.existsAsFile())
        panel->useReference (reference);
    openToolWindow (std::move (panel), tr ("Reference match"), "referenceMatch");
}

void MainComponent::commitSongNotes()
{
    if (lyricsDock != nullptr)
        static_cast<LyricsPanel&> (*lyricsDock).commit();
    if (auto* panel = dynamic_cast<LyricsPanel*> (lyricsWindowPanel.getComponent()))
        panel->commit();
    if (notesDock != nullptr) // (round 190tj)
        static_cast<NotesPanel&> (*notesDock).commit();
    if (auto* panel = dynamic_cast<NotesPanel*> (notesWindowPanel.getComponent()))
        panel->commit();
}

// --- round 190tj (issue #358): the Notes window ----------------------------------------------------------------------------
std::unique_ptr<NotesPanel> MainComponent::makeNotesPanel (bool floating)
{
    NotesPanel::Hooks hooks;
    if (! floating)
        hooks.close = [this] { hideNotes(); };
    hooks.toggleFloating = [this, floating] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), floating] {
        if (safe != nullptr)
            safe->showNotes (! floating);
    }); };
    hooks.optionsChanged = [this] { saveUiSettings(); };
    hooks.selectedTrack = [this] {
        if (const auto t = playlist.getCurrentTrack(); t >= 0)
            return t;
        const auto& tracks = playlist.getSelectedTracks();
        return tracks.empty() ? -1 : tracks.front();
    };
    hooks.selectedInsert = [this] { return mixer.getSelectedTrack(); };
    hooks.selectedClip = [this] {
        const auto& clips = playlist.getSelectedClips();
        return std::pair<int, int> { clips.empty() ? -1 : clips.front(), (int) clips.size() };
    };
    hooks.playheadTicks = [this] { return engine.songPlayheadTicks(); };
    auto panel = std::make_unique<NotesPanel> (engine, std::move (hooks));
    panel->setFloating (floating);
    return panel;
}

bool MainComponent::isNotesShowing() const
{
    // (a closed window is hidden at once and deleted a moment later)
    return (notesDock != nullptr && notesDock->getParentComponent() != nullptr) || (notesWindowPanel != nullptr && findToolWindow ("notes") != nullptr);
}

NotesPanel* MainComponent::getNotesPanel()
{
    if (auto* panel = dynamic_cast<NotesPanel*> (notesWindowPanel.getComponent()); panel != nullptr && findToolWindow ("notes") != nullptr)
        return panel;
    return notesDock != nullptr && notesDock->getParentComponent() != nullptr ? static_cast<NotesPanel*> (notesDock.get()) : nullptr;
}

NotesPanel* MainComponent::getNotesPanelForSnapshot()
{
    showNotes (false);
    return static_cast<NotesPanel*> (notesDock.get());
}

void MainComponent::hideNotes()
{
    if (notesDock != nullptr && notesDock->getParentComponent() != nullptr)
    {
        static_cast<NotesPanel&> (*notesDock).commit();
        playlistArea.setSideDock (nullptr, 0);
    }
    if (notesWindowPanel != nullptr)
        closeToolWindowOf (*notesWindowPanel);
}

void MainComponent::toggleNotes()
{
    if (isNotesShowing())
        hideNotes();
    else
        showNotes (NotesPanel::lastFloating);
}

void MainComponent::showNotes (bool floating)
{
    hideNotes();
    if (NotesPanel::lastFloating != floating)
    {
        NotesPanel::lastFloating = floating;
        saveUiSettings();
    }
    if (floating)
    {
        auto panel = makeNotesPanel (true);
        panel->setSize (420, 520);
        notesWindowPanel = panel.get();
        openToolWindow (std::move (panel), trc ("@notes window: Notes"), "notes", true);
        return;
    }
    if (notesDock == nullptr)
    {
        notesDock = makeNotesPanel (false);
        notesDock->setComponentID ("notesDock"); // (round 190yn: the Tools guide's Show me rings the docked window)
    }
    // the dock on the right of the Playlist is one place (Lyrics, the Loops dock, the Finish dock): the one shown last stays
    if (simpleWorkflow != nullptr && simpleWorkflow->isFinishShowing())
        simpleWorkflow->hideFinish();
    if (lyricsDock != nullptr && lyricsDock->getParentComponent() != nullptr)
        static_cast<LyricsPanel&> (*lyricsDock).commit();
    static_cast<NotesPanel&> (*notesDock).refresh();
    if (! workspace.isPanelVisible (Panel::playlist))
    {
        workspace.show (Panel::playlist);
        refreshPanelButtons();
    }
    playlistArea.setSideDock (notesDock.get(), NotesPanel::width);
}

void MainComponent::openNotesFor (int kind, int index)
{
    if (! isNotesShowing())
        showNotes (NotesPanel::lastFloating);
    if (auto* panel = getNotesPanel())
    {
        panel->setMode ((itemnotes::Kind) juce::jlimit (0, itemnotes::kindCount - 1, kind), index);
        if (auto* window = findToolWindow ("notes"))
            window->toFront (true);
    }
}

// FL's General › Hints and warnings › "Project data size warning" (round 190mr, DF-147): a project saved larger than the
// chosen size says so once per save (FL: plugins that keep sample data in the project make it big). Off = "Don't warn me".
void MainComponent::warnIfProjectTooBig (const juce::File& file, std::int64_t knownBytes)
{
    const auto limit = flsettings::options().projectSizeWarnMb.load();
    const auto bytes = knownBytes >= 0 ? (long long) knownBytes : (long long) file.getSize();
    if (! flsettings::projectTooBig (bytes, limit))
        return;
    platform::testModeLog ("project data size warning");
    if (platform::testMode())
        return;
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Project data size warning"),
                                            tr ("{0} was saved at {1} MB, more than the {2} MB set in Settings › General › Project data size "
                                                "warning. Audio kept inside the project (recordings in the audio editor, sliced samples) "
                                                "makes it large; File › Export project with samples keeps such audio as files instead.",
                                                { file.getFileName(), juce::String ((double) bytes / (1024.0 * 1024.0), 1), juce::String (limit) }));
}

// FL's toolbar (manual, Toolbar shortcut icons: "drag a sample onto the Channel Rack button to automatically reveal it";
// round 190mr, DF-34): while something is dragged inside LYNX (a Browser file, a clip, a channel), the window button under
// it shows its window in front, once each time the drag enters a button. Nothing is read while no drag runs.
void MainComponent::showExtendedHint (bool on)
{
    if (on == (extendedHint != nullptr))
        return;
    if (! on)
        extendedHint = nullptr;
    else
    {
        auto panel = std::make_unique<ui::ExtendedHintPanel>();
        panel->onMoved = [this] (juce::Point<int> at) {
            extendedHintOffset = { at.x - workspace.getX(), workspace.getBottom() - (at.y + ui::ExtendedHintPanel::panelHeight) };
            saveUiSettings();
        };
        panel->setHint (hintBar.getHint(), false);
        addAndMakeVisible (*panel);
        extendedHint = std::move (panel);
        placeExtendedHint();
    }
    saveUiSettings();
}

void MainComponent::placeExtendedHint()
{
    if (extendedHint == nullptr)
        return;
    // FL's corner: the panel's left end just past the window's edge, its bottom on the desktop's
    const auto offset = extendedHintOffset.x < -1000 || extendedHintOffset.y < 0 ? juce::Point<int> (-4, 2) : extendedHintOffset;
    extendedHint->setTopLeftPosition (workspace.getX() + offset.x, workspace.getBottom() - offset.y - ui::ExtendedHintPanel::panelHeight);
    extendedHint->toFront (false);
}

void MainComponent::revealPanelUnderDrag()
{
    if (! isDragAndDropActive())
    {
        dragRevealPanel = -1;
        return;
    }
    const auto at = juce::Desktop::getMousePosition();
    auto over = -1;
    for (int i = 0; i < workspace::panelCount; ++i)
        if (const auto& b = panelButtons[(std::size_t) i]; b.isShowing() && b.getScreenBounds().contains (at))
            over = i;
    if (over == std::exchange (dragRevealPanel, over) || over < 0)
        return;
    workspace.show ((Panel) over);
    platform::testModeLog ("drag revealed panel " + juce::String (over));
}

ProjectFile::WindowLayout MainComponent::currentWindowLayout() const
{
    if (! persistent && ! layoutInSaves) // (the command-line modes: no layout of their own to keep; the song's view stays)
    {
        ProjectFile::WindowLayout viewOnly;
        viewOnly.clipLaunchView = projectGridView;
        return viewOnly;
    }
    // (round 190oa: the windows' places; round 190xw: the Clip-launch view, once one was picked or read)
    return { (int) layoutStyle, workspace.getLayoutText(), windowplaces::toVar(), projectGridView };
}

void MainComponent::rememberProjectView()
{
    // the file the project is saved as now (after Save as, the new one), else the one it was opened from (an import)
    const auto file = currentFile != juce::File() ? currentFile : viewProjectFile;
    if (! persistent || file == juce::File())
        return;
    if (! projectviews::store().loaded)
        projectviews::load (PluginHost::settingsFolder().getChildFile ("project-views.json"));
    projectviews::set (file, "playlist." + juce::String ((int) layoutStyle), playlist.viewState());
    if (detailView != nullptr)
        projectviews::set (file, "deviceScroll", detailView->chainScrollState());
    if (clipGridView != nullptr) // round 190zp-B (b98e4f): the Session's column widths and scroll (tell 190zp sub-round C)
        projectviews::set (file, "clipGrid", clipGridViewState (*clipGridView));
    toolWindowsRemember (file, (int) layoutStyle); // round 190zp-c (K-layoutPattern 3ef80d)
    mixer.rememberViewState (file);                // round 190zp-c (C-mixer f869ab)
    projectviews::save (true); // (only when a view changed; round 190zo-D: off the message thread, an open calls this)
}

void MainComponent::restoreProjectView (const juce::File& project)
{
    viewProjectFile = project;
    if (! persistent)
        return;
    if (! projectviews::store().loaded)
        projectviews::load (PluginHost::settingsFolder().getChildFile ("project-views.json"));
    if (playlist.restoreViewState (projectviews::get (project, "playlist." + juce::String ((int) layoutStyle))))
        platform::testModeLog ("project view restored: " + project.getFileName());
    if (detailView != nullptr)
        detailView->restoreChainScrollState (projectviews::get (project, "deviceScroll"));
    if (clipGridView != nullptr) // round 190zp-B (b98e4f)
        setClipGridViewState (*clipGridView, projectviews::get (project, "clipGrid"));
    toolWindowsProjectOpened (project, (int) layoutStyle); // round 190zp-c (K-layoutPattern 3ef80d)
    mixer.restoreViewState (project);                     // round 190zp-c (C-mixer f869ab)
}

void MainComponent::applyProjectWindowLayout (const ProjectFile::WindowLayout& layout)
{
    // FL opens a project with the windows where they were saved; LYNX does so for the layout style the project was saved
    // in (each style keeps a layout of its own), and only when the option is on (on, as FL)
    // round 190xw (B8): the project's Clip-launch view, as Live opens a set in the view it was saved in (not an FL window
    // place: it follows the project whatever "projectWindowLayout" says)
    projectGridView = layout.clipLaunchView;
    gridViewNewSong = false; // (round 190y0: an opened project)
    projectGridViewChanged();
    if ((! persistent && ! layoutInSaves) || ! flsettings::options().projectWindowLayout.load())
        return;
    // round 190oa (DF-130; REA 190oa R3: FL's wrapper records keep each window's place and open state): the project's
    // channel and plugin windows open where they were, the ones that were open opened again
    windowplaces::fromVar (layout.places);
    std::vector<juce::String> reopen;
    for (const auto& [key, place] : windowplaces::all())
        if (place.open)
            reopen.push_back (key);
    if (! reopen.empty())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), reopen] {
            if (safe != nullptr)
                safe->reopenProjectWindows (reopen);
        });
    if (layout.text.isEmpty() || layout.style != (int) layoutStyle)
        return;
    if (workspace.applyLayoutText (layout.text))
        platform::testModeLog ("project window layout applied");
}

void MainComponent::reopenProjectWindows (const std::vector<juce::String>& keys)
{
    const auto& song = engine.getSong();
    const auto selectedTrack = mixer.getSelectedTrack();
    int opened = 0;
    for (const auto& key : keys)
    {
        const auto parts = juce::StringArray::fromTokens (key, ":", "");
        if (parts.size() == 2 && (parts[0] == "ch" || parts[0] == "chi"))
        {
            int channel = -1;
            for (int c = 0; c < (int) song.channels.size() && channel < 0; ++c)
                if (parts[0] == "ch" ? juce::String ((juce::int64) song.channels[(std::size_t) c].uid) == parts[1] : c == parts[1].getIntValue())
                    channel = c;
            if (channel < 0)
                continue;
            if (song.channels[(std::size_t) channel].instrument == InstrumentKind::plugin)
                rack.openChannelPluginWindow (channel);
            else
                openChannelSettings (engine, channel);
            ++opened;
        }
        else if (parts.size() == 3 && parts[0] == "fx")
        {
            const auto track = parts[1].getIntValue(), slot = parts[2].getIntValue();
            if (track >= 0 && track < (int) song.mixer.size() && slot >= 0 && slot < (int) song.mixer[(std::size_t) track].effects.size())
            {
                mixer.openSlotEditor (track, slot);
                ++opened;
            }
        }
    }
    if (selectedTrack >= 0 && selectedTrack != mixer.getSelectedTrack())
        mixer.selectTrack (selectedTrack);
    platform::testModeLog ("project windows reopened: " + juce::String (opened));
}

void MainComponent::refreshSongNotes()
{
    if (auto* notes = getNotesPanel()) // (round 190tj)
        notes->refresh();
    if (lyricsDock != nullptr && lyricsDock->getParentComponent() != nullptr)
        static_cast<LyricsPanel&> (*lyricsDock).refresh();
    if (auto* panel = dynamic_cast<LyricsPanel*> (lyricsWindowPanel.getComponent()))
        panel->refresh();
    if (auto* panel = dynamic_cast<ReferenceMatchPanel*> (referenceMatchPanel.getComponent()))
        panel->refresh();
}

void MainComponent::showHistory()
{
    if (auto* open = findToolWindow ("history"))
    {
        open->toFront (true);
        return;
    }

    // (round 190xw, C-history "window fixed 340x420": resizable, its list follows; FL and Live keep the history in a
    // side panel, so its size is the user's)
    openToolWindow (makeHistoryPanel (engine), tr ("Undo history"), "history", true);
}

// --- recording options ---------------------------------------------------------------------------

// The toolbar's snap in ticks, 0 for "none" and the zoom-dependent ones. Under the time signature at the playhead, in Pattern
// mode the pattern's own: the grid the editors draw there (issue #504, round 193d)
std::int64_t MainComponent::mainSnapTicks() const
{
    const auto& option = grid::options()[(std::size_t) juce::jlimit (0, (int) grid::options().size() - 1, EditorGlobals::get().getGridOption())];
    if (option.kind != grid::Kind::ticks && option.kind != grid::Kind::bar)
        return 0;
    const auto& song = engine.getSong();
    const auto position = (std::int64_t) juce::jmax (0.0, engine.getTransport().positionTicks.load());
    const auto here = song.mode == PlayMode::pattern && ! song.patterns.empty()
                          ? metergrid::sectionAt (song, song.activePattern(), position % juce::jmax<std::int64_t> (1, engine.patternPassTicks()))
                          : metergrid::sectionAt (song, position);
    return option.kind == grid::Kind::bar ? here.bar() : grid::fixedStep (option, here.beat());
}

void MainComponent::updateRecordQuantise()
{
    // the global grid sets the record quantise; "none" and the zoom-dependent grids record as played
    // (the grid is kept even with "Note start time" off: "Note end time" uses it too)
    const auto ticks = mainSnapTicks();

    if (engine.getRecordOptions().quantise != ticks || engine.getRecordOptions().quantiseStarts != recordQuantiseOn)
    {
        auto o = engine.getRecordOptions();
        o.quantise = ticks;
        o.quantiseStarts = recordQuantiseOn;
        engine.setRecordOptions (o);
    }
}

void MainComponent::addRecordQuantizeItems (juce::PopupMenu& menu)
{
    const auto o = engine.getRecordOptions();
    auto set = [this] (std::function<void (AudioEngine::RecordOptions&)> change) {
        auto options = engine.getRecordOptions();
        change (options);
        engine.setRecordOptions (options);
        saveUiSettings();
    };
    // FL's record menu "Quantize" items (REA round 139), to the global snap
    menu.addItem (tr ("Note start time"), ! o.toStepSequencer, recordQuantiseOn && ! o.toStepSequencer, [this] {
        recordQuantiseOn = ! recordQuantiseOn;
        updateRecordQuantise();
        saveUiSettings();
    });
    menu.addItem (tr ("Note end time"), ! o.toStepSequencer, o.noteEnd == NoteEnd::quantize && ! o.toStepSequencer, [set] {
        set ([] (AudioEngine::RecordOptions& r) { r.noteEnd = r.noteEnd == NoteEnd::quantize ? NoteEnd::keepEnd : NoteEnd::quantize; });
    });
    menu.addItem (tr ("Leave note duration"), ! o.toStepSequencer, o.noteEnd == NoteEnd::keepLength && ! o.toStepSequencer, [set] {
        set ([] (AudioEngine::RecordOptions& r) { r.noteEnd = r.noteEnd == NoteEnd::keepLength ? NoteEnd::keepEnd : NoteEnd::keepLength; });
    });
    menu.addItem (tr ("Record to step sequencer"), true, o.toStepSequencer,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.toStepSequencer = ! r.toStepSequencer; }); });
    // FL's "Automations" (RecQuantizeAutomationsMenu, setting QuantizeAutomations; REA round 143): recorded automation
    // points go to the snap
    menu.addItem (tr ("Automations"), true, o.quantiseAutomation,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.quantiseAutomation = ! r.quantiseAutomation; }); });
}

// The count-in lengths (the record menu's submenu, and FL's right-click on the Count-in button, round 190ld)
juce::PopupMenu MainComponent::makeCountInMenu()
{
    const auto o = engine.getRecordOptions();
    auto set = [this] (int bars) {
        auto options = engine.getRecordOptions();
        options.countInBars = bars;
        engine.setRecordOptions (options);
        refreshRecordOptionButtons();
        saveUiSettings();
    };
    juce::PopupMenu countIn;
    countIn.addItem (tr ("Off"), true, o.countInBars == 0, [set] { set (0); });
    for (int bars : { 1, 2, 4 })
        countIn.addItem (bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }), true, o.countInBars == bars, [set, bars] { set (bars); });
    return countIn;
}

// FL's Wait for input right-click (round 190ld)
juce::PopupMenu MainComponent::makeWaitInputMenu()
{
    const auto o = engine.getRecordOptions();
    auto set = [this] (std::function<void (AudioEngine::RecordOptions&)> change) {
        auto options = engine.getRecordOptions();
        change (options);
        engine.setRecordOptions (options);
        refreshRecordOptionButtons();
        saveUiSettings();
    };
    juce::PopupMenu menu;
    menu.addItem (tr ("Only when recording"), true, o.waitOnlyWhenRecording,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.waitOnlyWhenRecording = ! r.waitOnlyWhenRecording; }); });
    menu.addItem (tr ("Respect recording filter"), true, o.waitRespectFilter,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.waitRespectFilter = ! r.waitRespectFilter; }); });
    return menu;
}

// round 190pa (research190oe P21, LYNX extra): Pro Tools' / Logic's / Cubase's automation write modes; Read is FL's
// Record automation and stays the default (core/AutomationModes.h)
juce::PopupMenu MainComponent::makeAutomationModeMenu()
{
    const auto now = engine.getSong().automationWriteMode;
    juce::PopupMenu menu;
    const std::pair<int, const char*> modes[] = {
        { 0, TR_NOOP ("Read: FL Studio's Record automation (a moved control writes while you hold or move it)") },
        { 1, TR_NOOP ("Touch: writes while you hold the control, then glides back to the curve that was there") },
        { 2, TR_NOOP ("Latch: after you let go, keeps writing the last value until recording stops") },
        { 3, TR_NOOP ("Write: the moved parameter is overwritten from where recording started until it stops") },
    };
    for (const auto& [mode, text] : modes)
        menu.addItem (tr (text), true, now == mode, [this, m = mode] { setAutomationWriteMode (m); });
    return menu;
}

void MainComponent::setAutomationWriteMode (int mode)
{
    mode = (int) automodes::fromInt (mode);
    if (engine.getSong().automationWriteMode != mode)
        engine.editSong ([mode] (Song& s) { s.automationWriteMode = mode; }, false);
    refreshAutomationModeBadge();
    if (mode != 0)
        ui::postHint ({ tr ("Automation write mode: {0} (LYNX). Arm the recording filter's Automation and record to write with it",
                            { automodes::fromInt (mode) == automodes::Mode::touch   ? trc ("@automation write mode: Touch")
                              : automodes::fromInt (mode) == automodes::Mode::latch ? trc ("@automation write mode: Latch")
                                                                                    : trc ("@automation write mode: Write") }),
                        {}, false, false },
                      4000);
}

void MainComponent::refreshAutomationModeBadge()
{
    const auto mode = automodes::fromInt (engine.getSong().automationWriteMode);
    juce::String badge, name;
    switch (mode)
    {
        case automodes::Mode::touch: badge = trc ("@automation write mode badge (Touch): T"); name = trc ("@automation write mode: Touch"); break;
        case automodes::Mode::latch: badge = trc ("@automation write mode badge (Latch): L"); name = trc ("@automation write mode: Latch"); break;
        case automodes::Mode::write: badge = trc ("@automation write mode badge (Write): W"); name = trc ("@automation write mode: Write"); break;
        case automodes::Mode::read: break;
    }
    // the Clip-launch control bar's Automation Arm carries it; the other layouts' Record button. Write in the record
    // colour (it replaces what was there), Touch and Latch in amber (Pro Tools' yellow automation modes)
    const auto live = toolbarLook == toolbarlayout::Look::live;
    const auto colour = mode == automodes::Mode::write ? theme::colour::record : theme::colour::warning;
    auto recordBadge = live ? juce::String() : badge;
    auto recordColour = colour;
    if (recordBadge.isEmpty() && captureDot) // round 190zb (LYNX extra "record.captureReady"): notes wait for Capture MIDI
    {
        recordBadge = juce::String::fromUTF8 ("\xe2\x80\xa2");
        recordColour = theme::colour::info;
    }
    recordButton.setBadge (recordBadge, recordColour);
    automationArmButton.setBadge (live ? badge : juce::String(), colour);
    if (badge.isNotEmpty())
    {
        const auto line = tr ("Automation write mode: {0} (LYNX; right-click Record or Automation Arm to change it)", { name });
        auto& b = live ? (IconButton&) automationArmButton : (IconButton&) recordButton;
        if (! b.getTooltip().contains (line))
            b.setTooltip (b.getTooltip() + "\n" + line);
    }
}

void MainComponent::addRecordOptions (juce::PopupMenu& menu)
{
    const auto o = engine.getRecordOptions();
    auto set = [this] (std::function<void (AudioEngine::RecordOptions&)> change) {
        auto options = engine.getRecordOptions();
        change (options);
        engine.setRecordOptions (options);
        refreshRecordOptionButtons();
        saveUiSettings();
    };

    menu.addSubMenu (tr ("Count-in") + shortcutText ("record.countIn"), makeCountInMenu());
    menu.addItem (tr ("Wait for the first note to start") + shortcutText ("record.waitForInput"), true, o.waitForInput,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.waitForInput = ! r.waitForInput; }); });
    menu.addItem (tr ("Loop record") + shortcutText ("record.loop"), true, o.loopRecord,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.loopRecord = ! r.loopRecord; }); });
    menu.addItem (tr ("After loop recording, only the last pass plays"), true, o.lastLoopPassPlays,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.lastLoopPassPlays = ! r.lastLoopPassPlays; }); });
    menu.addItem (tr ("Step edit") + shortcutText ("record.stepEdit"), true, engine.isStepEdit(), [this] { runAction ("record.stepEdit"); });
    // round 170d: notes played during the count-in are kept; the ones just before the start go onto it
    {
        juce::PopupMenu catchMenu;
        catchMenu.addItem (tr ("Off (keep their real time)"), true, o.catchWindow == 0,
                           [set] { set ([] (AudioEngine::RecordOptions& r) { r.catchWindow = 0; }); });
        const std::pair<std::int64_t, const char*> windows[] = { { ppq / 8, TR_NOOP ("1/32 note") },
                                                                 { ppq / 4, TR_NOOP ("1/16 note") },
                                                                 { ppq / 2, TR_NOOP ("1/8 note") },
                                                                 { ppq, TR_NOOP ("1/4 note") } };
        for (const auto& [ticks, name] : windows)
            catchMenu.addItem (tr (name), true, o.catchWindow == ticks,
                               [set, ticks = ticks] { set ([ticks] (AudioEngine::RecordOptions& r) { r.catchWindow = ticks; }); });
        menu.addSubMenu (tr ("Notes played just before the start go onto it"), catchMenu);
    }
    menu.addItem (tr ("Played notes: compensate the output latency"), true, o.compensateOutput,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.compensateOutput = ! r.compensateOutput; }); });
    menu.addItem (tr ("Capture MIDI: the notes just played without recording into the pattern") + shortcutText ("record.captureMidi"),
                  [this] { runAction ("record.captureMidi"); });
    // round 190op (P7, LYNX extra): the knob and fader moves just made, as automation
    menu.addItem (tr ("Capture automation: the moves just made without recording become automation") + shortcutText ("record.captureAutomation"),
                  [this] { runAction ("record.captureAutomation"); });
    // round 190pa (P21, LYNX extra): Touch / Latch / Write; Read (FL's) stays the default
    menu.addSubMenu (tr ("Automation write mode (LYNX)"), makeAutomationModeMenu());
    // round 163: punch in/out on the loop region, pre-roll and post-roll (bars)
    {
        auto bars = [&set] (juce::PopupMenu& m, int now, std::function<void (AudioEngine::RecordOptions&, int)> apply) {
            m.addItem (tr ("Off"), true, now == 0, [set, apply] { set ([apply] (AudioEngine::RecordOptions& r) { apply (r, 0); }); });
            for (int n : { 1, 2, 4 })
                m.addItem (n == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (n) }), true, now == n,
                           [set, apply, n] { set ([apply, n] (AudioEngine::RecordOptions& r) { apply (r, n); }); });
        };
        juce::PopupMenu pre, post;
        bars (pre, o.preRollBars, [] (AudioEngine::RecordOptions& r, int n) { r.preRollBars = n; });
        bars (post, o.postRollBars, [] (AudioEngine::RecordOptions& r, int n) { r.postRollBars = n; });
        menu.addItem (tr ("Audio: punch in/out on the loop region (plays through it, keeps only the region)"), true, o.punchLoopRegion,
                      [set] { set ([] (AudioEngine::RecordOptions& r) { r.punchLoopRegion = ! r.punchLoopRegion; }); });
        menu.addSubMenu (tr ("Audio: pre-roll (plays before the punch-in or the start position)"), pre);
        menu.addSubMenu (tr ("Audio: post-roll (plays after the punch-out, then stops)"), post);
    }
    menu.addSeparator();
    menu.addItem (tr ("Overdub: add to the pattern"), true, o.mode == RecordMode::overdub,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.mode = RecordMode::overdub; }); });
    menu.addItem (tr ("Replace: a recorded channel's old notes are cleared"), true, o.mode == RecordMode::replace,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.mode = RecordMode::replace; }); });
    menu.addSeparator();
    {
        juce::PopupMenu quantize;
        addRecordQuantizeItems (quantize);
        menu.addSubMenu (tr ("Quantize recorded notes to the global snap"), quantize);
    }
    menu.addItem (tr ("Song mode: place a pattern clip where recording starts"), true, o.placeSongClip,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.placeSongClip = ! r.placeSongClip; }); });
}

void MainComponent::toggleRecording()
{
    if (engine.isRecording())
    {
        engine.setRecording (false);
        return;
    }

    // round 190mk (DF-6, FL): Alt+click on Record asks "What would you like to record?" even when the question is off
    const auto altAsks = juce::ModifierKeys::currentModifiers.isAltDown();
    if ((! engine.getRecordOptions().askWhatToRecord && ! altAsks) || ! persistent)
    {
        engine.setRecording (true);
        if (engine.getRecordOptions().startsPlayback && ! engine.getTransport().playing.load()) // FL's "Recording starts playback"
            engine.startPlayback();
        checkRecordTip(); // (round 190np)
        return;
    }

    juce::Component::SafePointer<MainComponent> safe (this);
    showRecordChoiceDialog ([safe] (int choice, bool dontAsk) {
        if (safe == nullptr)
            return;
        if (choice == recordChoiceAudioEditor)
        {
            openAudioEditorRecording (safe->engine);
            if (! safe->engine.getTransport().playing.load())
                safe->engine.play();
            return;
        }
        auto o = safe->engine.getRecordOptions();
        o.recordNotes = choice != recordChoiceAudio;
        o.recordAudio = choice != recordChoiceNotes;
        o.recordAutomation = choice != recordChoiceAudio;
        if (dontAsk)
            o.askWhatToRecord = false;
        safe->engine.setRecordOptions (o);
        if (dontAsk)
            safe->saveUiSettings();
        if (choice == recordChoiceAudio && safe->engine.getArmedInserts().empty())
            safe->armSelectedInsertForAudio();
        safe->engine.setRecording (true);
        if (o.startsPlayback && ! safe->engine.getTransport().playing.load()) // FL's "Recording starts playback"
            safe->engine.startPlayback();
        safe->checkRecordTip(); // (round 190np)
    });
}

// Round 163: the fastest way from "press record" to a clip on the Playlist — one key arms the selected insert (or the
// one with an input), records audio only (no question) and starts playback (count-in / pre-roll as set); pressed
// again it stops, and the take is on the Playlist.
void MainComponent::quickRecordAudio()
{
    auto& transport = engine.getTransport();
    if (engine.isRecording() && (transport.playing.load() || engine.isCountingIn() || engine.isWaitingForInput()))
    {
        engine.stop();
        engine.setRecording (false);
        return;
    }
    if (engine.getArmedInserts().empty())
        armSelectedInsertForAudio();
    if (engine.getArmedInserts().empty()) // no input yet: its menu is open, nothing to record
        return;
    if (auto o = engine.getRecordOptions(); ! o.recordAudio)
    {
        o.recordAudio = true;
        engine.setRecordOptions (o);
    }
    engine.setRecording (true);
    if (! transport.playing.load())
        engine.startPlayback();
}

void MainComponent::oneClickRecord (int into)
{
    // FL: FUN_0120d380 (round 190dx, /mnt/e/lynx-work/flpl190dx/FL-FACTS.md item 20)
    const auto plan = oneclick::plan (engine.getSong(), engine.getArmedInserts(), this->mixer.getStripsForSnapshot().getSelectedTrack(),
                                      (oneclick::Into) into);
    if (plan.insert > 0)
    {
        showPanel (Panel::mixer);
        this->mixer.selectTrack (plan.insert);
    }
    if (plan.loadEdison)
    {
        // FL loads Edison set to record on play on the selected mixer track (its "Open audio editor and record"), then plays
        this->mixer.runAction ("mixer.audioEditorRecord");
        if (! engine.getTransport().playing.load())
            engine.startPlayback();
        return;
    }
    if (! plan.recordOn)
        return;
    const auto start = [this] {
        if (engine.getSong().mode != PlayMode::song) // FL switches to Song mode
            engine.editSong ([] (Song& s) { s.mode = PlayMode::song; }, false);
        if (auto o = engine.getRecordOptions(); ! o.recordAudio)
        {
            o.recordAudio = true;
            engine.setRecordOptions (o);
        }
        engine.setRecording (true);
        if (! engine.getTransport().playing.load())
            engine.startPlayback();
    };
    if (plan.armInsert && plan.askInput)
    {
        // FL asks for the selected mixer track's input first; nothing records until one is picked
        mixerinput::showMenu (engine, plan.insert, &this->mixer, [this, insert = plan.insert, start] {
            engine.setInsertArmed (insert, true);
            start();
        });
        return;
    }
    if (plan.armInsert)
        engine.setInsertArmed (plan.insert, true);
    start();
}

void MainComponent::armSelectedInsertForAudio()
{
    const auto& mixer = engine.getSong().mixer;

    // the selected insert, else the first one with an input, else a free one
    auto target = this->mixer.getStripsForSnapshot().getSelectedTrack();
    for (int t = 1; target <= 0 && t < (int) mixer.size(); ++t)
        if (mixer[(std::size_t) t].inputChannel >= 0)
            target = t;
    if (target <= 0)
        target = engine.getSong().nextFreeInsert();
    if (target <= 0 || target >= (int) mixer.size())
        return;

    showPanel (Panel::mixer);
    this->mixer.selectTrack (target);
    if (engine.isInsertArmed (target))
        return;
    // this menu item says "(choose its input)": without one, the input menu comes first and arms after the choice
    if (mixer[(std::size_t) target].inputChannel < 0)
        mixerinput::showMenu (engine, target, &this->mixer, [this, target] { engine.setInsertArmed (target, true); });
    else
        mixerinput::toggleArm (engine, target, &this->mixer);
}

// Round 190lr (DL-49, Live manual 9.1.2): each click on the Tap box is a beat; from the second tap the song takes the
// tapped tempo (core/ValueMath.h TapTempo, the tapper window's own rule); with "Start Playback with Tap Tempo" on, "it
// takes four taps to start song playback at the tapped tempo"
void MainComponent::liveTap()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (const auto bpm = liveTaps.tap (now); bpm && std::abs (*bpm - engine.getSong().bpm) > 1e-9)
        engine.editSong ([b = *bpm] (Song& s) { clipops::followTempo (s, b); });
    if (tapStartsPlayback && liveTaps.count() == 4 && ! engine.getTransport().playing.load())
        engine.play();
}

void MainComponent::showLiveTapMenu()
{
    makeLiveTapMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tapTempoButton));
}

juce::PopupMenu MainComponent::makeLiveTapMenu()
{
    juce::PopupMenu menu;
    menu.addItem (tr ("Start Playback with Tap Tempo"), true, tapStartsPlayback, [this] {
        tapStartsPlayback = ! tapStartsPlayback;
        saveUiSettings();
    });
    menu.addSeparator();
    menu.addItem (tr ("Tempo tapper") + shortcutText ("view.tempoTapper"), [this] { openTempoTapper (engine); });
    return menu;
}

void MainComponent::showMetronomeMenu()
{
    makeMetronomeMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&metronomeButton));
}

juce::PopupMenu MainComponent::makeMetronomeMenu()
{
    // FL 2026's right-click on the metronome button, as it is (REA round 165z-a2): the "Metronome sound" choice only,
    // in FL's order. The volume trim is in Options, the count-in has its own button and the track the click plays
    // through is in Settings › Audio › Mixer.
    auto& transport = engine.getTransport();
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Metronome sound"));
    for (int i = 0; i < metronome::soundCount; ++i)
        menu.addItem (tr (metronome::soundName (i)), true, metronome::clampSound (transport.metronomeSound.load()) == i, [this, i] {
            engine.getTransport().metronomeSound.store (i);
            saveUiSettings();
        });
    // round 190lr (DL-47): Live's metronome menu ends with "Enable Only While Recording" (details2_190ld capture L13);
    // in the Clip-launch layout it follows FL's choice (add, never remove)
    if (isClipLaunchWorkflow())
    {
        menu.addSeparator();
        menu.addItem (tr ("Enable Only While Recording"), true, transport.metronomeOnlyRecording.load(), [this] {
            auto& t = engine.getTransport();
            t.metronomeOnlyRecording.store (! t.metronomeOnlyRecording.load());
            saveUiSettings();
        });
    }
    workflowextras::addMetronomeExtraItems (menu, engine.getTransport().beatsPerBar.load(), [this] { saveUiSettings(); }); // (round 190zb sub-round a)
    return menu;
}

// Issue #270 (round 190qo): the user's .scr layouts, as FL lists the files of its "Typing to piano" folder (sub folders
// included): FL's own folder (an FL Studio found on this computer) and LYNX's (<settings>/Typing to piano). Returns the
// index of the layout called `keep` after the reload (the Piano layout when it is gone).
juce::File MainComponent::typingLayoutsFolder()
{
    return platform::settingsFolder().getChildFile ("Typing to piano");
}

namespace
{
// The .scr files of FL's "Typing to piano" folder and LYNX's (issue #270). Touches no shared state: any thread.
std::vector<keys::typingpiano::UserLayout> readTypingLayoutFiles (const std::vector<juce::File>& folders)
{
    std::vector<keys::typingpiano::UserLayout> files;
    for (const auto& folder : folders)
    {
        if (folder == juce::File() || ! folder.isDirectory())
            continue;
        auto found = folder.findChildFiles (juce::File::findFiles, true, "*.scr");
        found.sort();
        for (const auto& f : found)
        {
            if (f.getSize() > 64 * 1024) // (a layout is a few hundred bytes)
                continue;
            const auto sub = f.getParentDirectory() == folder ? juce::String() : f.getParentDirectory().getRelativePathFrom (folder).replaceCharacter ('\\', '/');
            files.push_back ({ f.getFileNameWithoutExtension().toStdString(), sub.toStdString(), f.loadFileAsString().toStdString() });
        }
    }
    return files;
}
} // namespace

std::vector<juce::File> MainComponent::typingLayoutFolders()
{
    return { findFlStudio().installDir.getChildFile ("System").getChildFile ("Config").getChildFile ("Typing to piano"), typingLayoutsFolder() };
}

int MainComponent::reloadTypingLayouts (const std::string& keep)
{
    keys::typingpiano::setUserLayouts (readTypingLayoutFiles (typingLayoutFolders()));
    typingLayoutsRead = true;
    return keys::typingpiano::layoutIndex (keep);
}

// Round 190wv (W4 P3, item 1): the View and Options menus hold the typing keyboard's submenu, and the first one built read
// FL's "Typing to piano" folder on the message thread (31 files: 520-640 ms of the View menu's first open on Linux, where
// FL's folder is on a 9p mount; the Windows menu paid it too). The files are now read on a thread at start-up and put in
// place on the message thread; a menu built before they arrive still reads them itself, as before.
void MainComponent::prefetchTypingLayouts()
{
    std::thread ([safe = juce::Component::SafePointer<MainComponent> (this), folders = typingLayoutFolders()] {
        auto files = std::make_shared<std::vector<keys::typingpiano::UserLayout>> (readTypingLayoutFiles (folders));
        juce::MessageManager::callAsync ([safe, files] {
            if (safe == nullptr || safe->typingLayoutsRead) // (a menu read them meanwhile, or a file was added since)
                return;
            const auto keep = keys::typingpiano::layoutName (safe->typingLayout);
            keys::typingpiano::setUserLayouts (*files);
            safe->typingLayoutsRead = true;
            safe->typingLayout = keys::typingpiano::layoutIndex (keep);
        });
    }).detach();
}

void MainComponent::showTypingPianoMenu()
{
    typingLayoutsRead = false; // (issue #270: a layout file added since the last time is listed)
    buildTypingPianoMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&typingPianoButton));
}

juce::PopupMenu MainComponent::buildTypingPianoMenu()
{
    // FL 2026's right-click on the typing keyboard button (KbToMIDIPopup, measured round 168t2): Root note C..B,
    // Octave 2..6 (where the Z row starts), Options › Reset, Layout (FL's .scr names and order, core/KeyMap.h).
    // FL's Reset (KbToMIDIResetClick 0x121ac70) releases the held notes and puts Root note C, Octave 4 and Layout Piano back.
    // (Hotfix 0.1.31.2, round 190ra: also a submenu of the Options and View menus' "Typing keyboard to piano", where a
    // window of 1280-1440 px, whose record panel has no room for the button (round 170e3), still reaches it.)
    // Round 190qo (issue #270): after FL's layouts, the .scr files of FL's folder and LYNX's (as FL lists its folder's files),
    // then LYNX's chord layouts for FL's other seven-note scales, and a way to the folder for your own files.
    // (rollup 0.1.32 step 3: the folders are read when the button's menu opens, or once for the Options / View submenus: the
    // palette builds every menu of the bar each time it opens, and reading FL's folder there took up to 1.8 s)
    if (! typingLayoutsRead)
        typingLayout = reloadTypingLayouts (keys::typingpiano::layoutName (typingLayout));
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Root note"));
    for (int r = 0; r < 12; ++r)
        menu.addItem (names[r], true, typingRoot == r, [this, r] { typingRoot = r; saveUiSettings(); });
    menu.addSectionHeader (tr ("Octave"));
    for (int o = keys::typingpiano::minOctave; o <= keys::typingpiano::maxOctave; ++o)
        menu.addItem (juce::String (o), true, typingOctave == o, [this, o] { typingOctave = o; saveUiSettings(); });
    menu.addSectionHeader (tr ("Options"));
    menu.addItem (tr ("Reset"), [this] {
        heldKeys.releaseAll();
        releaseTypingLaunches (true);
        typingOctave = keys::typingpiano::defaultOctave;
        typingRoot = 0;
        typingLayout = keys::typingpiano::pianoLayout();
        saveUiSettings();
    });
    menu.addColumnBreak(); // (FL 2026: Root note / Octave / Options in one column, Layout in the next; shots/fl/270-*)
    menu.addSectionHeader (tr ("Layout"));
    const auto item = [this] (int l) {
        juce::PopupMenu::Item it (keys::typingpiano::layoutName (l)); // (FL's file names, untranslated as in FL)
        it.setTicked (typingLayout == l);
        it.setAction ([this, l] {
            heldKeys.releaseAll(); // a held key's notes belong to the old layout
            releaseTypingLaunches (true);
            typingLayout = l;
            saveUiSettings();
        });
        return it;
    };
    using keys::typingpiano::Source;
    juce::PopupMenu lynxLayouts;
    std::map<juce::String, juce::PopupMenu> folders; // (a file in a sub folder: in a sub menu named after it)
    for (int l = 0; l < keys::typingpiano::layoutCount(); ++l)
    {
        const auto source = keys::typingpiano::layoutSource (l);
        if (source == Source::lynx)
            lynxLayouts.addItem (item (l));
        else if (const auto folder = juce::String (keys::typingpiano::layoutFolder (l)); source == Source::user && folder.isNotEmpty())
            folders[folder].addItem (item (l));
        else
            menu.addItem (item (l));
    }
    for (auto& [folder, sub] : folders)
        menu.addSubMenu (folder, sub, true, juce::Image(), false);
    menu.addSeparator();
    const auto lynxTicked = keys::typingpiano::layoutSource (typingLayout) == Source::lynx;
    menu.addSubMenu (tr ("More scales with chords (LYNX)"), lynxLayouts, true, juce::Image(), lynxTicked);
    menu.addItem (tr ("Open the folder for your own layouts..."), [this] {
        typingLayoutsRead = false; // (files are about to be added: the next menu reads the folders again)
        const auto folder = typingLayoutsFolder();
        folder.createDirectory();
        lynx::openWithSystem (folder);
    });
    return menu;
}

void MainComponent::dumpScoreLog (int minutes)
{
    const auto& song = engine.getSong();
    scorelog::DumpOptions options;
    options.minutes = minutes;
    options.bpm = song.bpm;
    options.beatsPerBar = song.beatsPerBar;
    options.beatUnit = song.beatUnit;
    auto notes = scorelog::dump (engine.scoreLogSnapshot(), options);
    // (channels deleted since the notes were played are left out)
    notes.erase (std::remove_if (notes.begin(), notes.end(), [&song] (const Note& n) { return n.channel < 0 || n.channel >= (int) song.channels.size(); }),
                 notes.end());
    if (notes.empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Score logger"),
                                                tr ("The score log is empty: no notes were played on a MIDI keyboard or the typing keyboard in that time."));
        return;
    }

    auto apply = [this] (std::vector<Note> logged, bool replace) {
        const auto count = logged.size();
        engine.editSong ([&logged, replace] (Song& s) {
            if (s.patterns.empty())
                s.patterns.emplace_back();
            s.currentPattern = juce::jlimit (0, (int) s.patterns.size() - 1, s.currentPattern);
            auto& pattern = s.activePattern();
            if (replace)
                pattern.notes.clear();
            pattern.notes.insert (pattern.notes.end(), logged.begin(), logged.end());
            pattern.sortNotes();
        });
        ui::postHint ({ tr ("Score log: {0} notes put in the pattern", { juce::String ((int) count) }), {}, false, false }, 4000);
    };

    const auto& patterns = song.patterns;
    const auto current = song.currentPattern;
    if (current < 0 || current >= (int) patterns.size() || patterns[(std::size_t) current].notes.empty())
    {
        apply (std::move (notes), false);
        return;
    }

    auto box = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle (tr ("Score logger"))
                       .withMessage (tr ("The current pattern isn't empty. Do you want the score log to be merged, or to replace the current content?"))
                       .withButton (tr ("Merge"))
                       .withButton (tr ("Replace"))
                       .withButton (tr ("Cancel"));
    juce::AlertWindow::showAsync (box, [apply, notes] (int result) mutable {
        if (result == 1 || result == 2)
            apply (std::move (notes), result == 2);
    });
}

void MainComponent::showMetronomeVolume()
{
    // a callout with the volume knob; the click plays at the new level at once (Transport::metronomeVolume)
    struct VolumePanel final : public juce::Component
    {
        VolumePanel (MainComponent& m) : owner (m)
        {
            title.setText (tr ("Metronome volume"), juce::dontSendNotification);
            title.setJustificationType (juce::Justification::centred);
            addAndMakeVisible (title);
            knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 120, 18);
            knob.setRange (0.0, controls::maxUtilityVolume, 0.01);
            knob.setDoubleClickReturnValue (true, 1.0);
            knob.textFromValueFunction = [] (double v) { return ui::utilityVolumeText (v); };
            knob.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 100.0; };
            knob.setValue (owner.engine.getTransport().metronomeVolume.load(), juce::dontSendNotification);
            knob.onValueChange = [this] { owner.engine.getTransport().metronomeVolume.store ((float) knob.getValue()); };
            knob.onDragEnd = [this] { owner.saveUiSettings(); };
            ui::setHint (knob, tr ("Metronome volume: 100% is the default click level, up to 125%  [2xLMB] 100%"));
            addAndMakeVisible (knob);
            setSize (170, 150);
        }
        ~VolumePanel() override { owner.saveUiSettings(); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (8);
            title.setBounds (r.removeFromTop (20));
            knob.setBounds (r);
        }
        MainComponent& owner;
        juce::Label title;
        juce::Slider knob;
    };
    juce::CallOutBox::launchAsynchronously (std::make_unique<VolumePanel> (*this), metronomeButton.getScreenBounds(), nullptr);
}

void MainComponent::openMasterAudioEditor (bool newOne)
{
    // FL (capture 190mv A9): the button puts Edison into the Master's first empty slot and opens it ("Edison (Master)");
    // the right button a new instance. A Master with an audio editor already opens that one on a left click.
    const auto& master = engine.getSong().mixer;
    if (master.empty())
        return;
    if (! newOne)
    {
        const auto& effects = master.front().effects;
        for (int i = 0; i < (int) effects.size(); ++i)
            if (effects[(std::size_t) i].kind == EffectKind::edison)
            {
                openEdisonSlot (engine, 0, i);
                return;
            }
    }
    if (const auto at = addEdisonSlot (engine, 0); at >= 0)
        openEdisonSlot (engine, 0, at);
    else
        openAudioEditor (engine); // (a full Master: the editor window, as the track menu's item does)
}

void MainComponent::openAudioEditorForSelection()
{
    const auto& song = engine.getSong();
    const auto channel = engine.getSelectedChannel();

    if (juce::isPositiveAndBelow (channel, (int) song.channels.size()))
    {
        const auto& c = song.channels[(std::size_t) channel];
        if ((c.instrument == InstrumentKind::sampler || c.instrument == InstrumentKind::audioClip) && ! c.samplePath.empty())
        {
            openAudioEditorForChannel (engine, channel);
            return;
        }
    }

    openAudioEditor (engine);
}

void MainComponent::showRecordMenu()
{
    buildRecordMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (recordMenuButton.isVisible() ? (juce::Component*) &recordMenuButton
                                                                                                                  : (juce::Component*) &recordButton));
}

juce::PopupMenu MainComponent::buildRecordMenu()
{
    const auto o = engine.getRecordOptions();
    auto set = [this] (std::function<void (AudioEngine::RecordOptions&)> change) {
        auto options = engine.getRecordOptions();
        change (options);
        engine.setRecordOptions (options);
        saveUiSettings();
    };

    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Recording filter"));
    // FL's filter order (RecMenu, REA round 143): Automation, Notes, Audio
    menu.addItem (tr ("Automation (the controls you move: automation clips in song mode, pattern events in pattern mode)"), true,
                  o.recordAutomation, [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordAutomation = ! r.recordAutomation; }); });
    // issue #538 (round 191n): the Clip-launch and Simple layouts record notes into a new clip of the track (Live's
    // Arrangement Record); the Pattern layout keeps FL's take into the current pattern
    menu.addItem (layoutStyle == layoutstyle::Style::clipLaunch ? tr ("Notes (MIDI and PC keyboard) into a new clip on the armed track")
                  : layoutStyle == layoutstyle::Style::simple   ? tr ("Notes (MIDI and PC keyboard) into a new clip on the selected track")
                                                                : tr ("Notes (MIDI and PC keyboard) into the current pattern"),
                  true, o.recordNotes,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordNotes = ! r.recordNotes; }); });
    menu.addItem (tr ("Audio of the armed mixer inserts (becomes Playlist clips)"), true, o.recordAudio,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordAudio = ! r.recordAudio; }); });
    menu.addItem (tr ("Clips (Performance mode: the launched clips are written into the arrangement)"), true, o.recordClips,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordClips = ! r.recordClips; }); });
    menu.addItem (tr ("Ask what to record when recording starts"), true, o.askWhatToRecord,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.askWhatToRecord = ! r.askWhatToRecord; }); });
    // FL's "Options" section (REA round 134)
    menu.addSectionHeader (tr ("Options"));
    menu.addItem (tr ("Recording starts playback"), true, o.startsPlayback,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.startsPlayback = ! r.startsPlayback; }); });
    menu.addItem (tr ("Disarm on stop (recording switches off when playback stops)"), true, o.recordOffOnStop,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordOffOnStop = ! r.recordOffOnStop; }); });
    // LYNX's own (issue #16; FL has no such option): also in Mixer › Disk recording
    menu.addItem (tr ("Disarm the inserts when recording stops"), true, o.disarmOnStop,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.disarmOnStop = ! r.disarmOnStop; }); });
    // LYNX's own (round 190aq, core/LowLatency.h; FL has no such switch): also in Mixer › Disk recording
    menu.addItem (tr ("Low latency while recording (bypasses effects that add latency on armed or monitored inserts)"), true, o.lowLatencyRecording,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.lowLatencyRecording = ! r.lowLatencyRecording; }); });
    menu.addItem (tr ("Enable recording markers (Start / Stop recording markers in the Playlist)"), true, o.recordingMarkers,
                  [set] { set ([] (AudioEngine::RecordOptions& r) { r.recordingMarkers = ! r.recordingMarkers; }); });
    // FL's "Quantize" section (REA round 139): to the global snap
    menu.addSectionHeader (tr ("Quantize"));
    addRecordQuantizeItems (menu);
    menu.addItem (tr ("Record into the audio editor..."), [this] { openAudioEditor (engine); });
    menu.addSeparator();
    menu.addItem (tr ("Arm the selected mixer insert for audio (choose its input)..."), [this] { armSelectedInsertForAudio(); });
    menu.addItem (tr ("Audio settings (input device)..."), [this] { openSettings ((int) SettingsPage::audio); });
    menu.addItem (tr ("Open recordings folder"), [this] {
        const auto folder = engine.getRecordingFolder();
        folder.createDirectory();
        lynx::openWithSystem (folder);
    });
    menu.addItem (tr ("Delete unused recordings and save..."), [this] { deleteUnusedRecordingsAndSave(); });
    menu.addSeparator();
    addRecordOptions (menu);
    return menu;
}

void MainComponent::refreshRecordOptionButtons()
{
    auto withKey = [this] (const juce::String& text, const char* id) {
        const auto key = shortcutText (id).trim();
        return key.isEmpty() ? text : text + " (" + key + ")";
    };
    const auto o = engine.getRecordOptions();
    countInButton.setToggleState (o.countInBars > 0, juce::dontSendNotification);
    countInButton.setTooltip (withKey (o.countInBars > 0 ? tr ("Count-in before recording: {0} bar(s)", { juce::String (o.countInBars) })
                                                         : tr ("Count-in before recording: off"),
                                       "record.countIn"));
    blendButton.setToggleState (o.mode == RecordMode::overdub, juce::dontSendNotification);
    {
        const auto blend = o.mode == RecordMode::overdub;
        auto tip = blend ? tr ("Blend recorded notes: on (new notes join the pattern's notes)")
                         : tr ("Blend recorded notes: off (a recorded channel's old notes are replaced)");
        if (! o.lastLoopPassPlays)
            tip << "\n" << (blend ? tr ("Loop-recorded audio: every pass plays") : tr ("Loop-recorded audio: every pass is muted"));
        blendButton.setTooltip (tip);
    }
    waitInputButton.setToggleState (o.waitForInput, juce::dontSendNotification);
    waitInputButton.setTooltip (withKey (o.waitForInput ? tr ("Recording waits for the first note: on") : tr ("Recording waits for the first note: off"),
                                         "record.waitForInput"));
    blendButton.setTooltip (withKey (blendButton.getTooltip(), "record.blend"));
    loopRecordButton.setToggleState (o.loopRecord, juce::dontSendNotification);
    loopRecordButton.setTooltip (withKey (o.loopRecord ? tr ("Loop record: on (recording loops: the loop region in Song mode, one take per pass; the pattern in Pattern mode)")
                                                       : tr ("Loop record: off (recording plays straight on: through the loop region, or past the pattern's end, which grows)"),
                                          "record.loop"));
    stepEditButton.setToggleState (engine.isStepEdit(), juce::dontSendNotification);
    stepEditButton.setTooltip (withKey (engine.isStepEdit() ? tr ("Step edit: on (stopped, played notes go into the pattern one snap step after another)")
                                                            : tr ("Step edit: off"),
                                        "record.stepEdit"));
    if (toolbarLook == toolbarlayout::Look::live) // round 190lx (DL-61): Live's Punch-In switch, the Punch-Out one beside it
    {
        punchButton.setToggleState (o.punchLoopRegion && o.punchIn, juce::dontSendNotification);
        punchButton.setTooltip (tr ("Punch-In switch: audio recording starts at the start of the loop region"));
        ui::setHint (punchButton, punchButton.getTooltip());
        punchHintLive = true;
        punchOutButton.setToggleState (o.punchLoopRegion && o.punchOut, juce::dontSendNotification);
        return;
    }
    if (std::exchange (punchHintLive, false))
        setControlHints();
    punchButton.setToggleState (o.punchLoopRegion, juce::dontSendNotification);
    punchButton.setTooltip (withKey (o.punchLoopRegion ? tr ("Punch in/out: on (audio is kept only inside the loop region)") : tr ("Punch in/out: off"),
                                     "record.punch"));
}

void MainComponent::clonePatternNow()
{
    // (issue #407, round 190vq: the LYNX extra keeps the other patterns' names; off = FL's renumbering)
    engine.editSong ([keep = patternclone::keepNames()] (Song& s) { clonePattern (s, s.currentPattern, keep); });
}

void MainComponent::movePatternNow (int delta)
{
    // (round 190yh, audit J-undo: the first pattern up / the last down by shortcut added an empty "Edit" step and marked
    // the project changed) a move with nowhere to go changes nothing, as in FL
    const auto& now = engine.getSong();
    const auto to = now.currentPattern + (delta < 0 ? -1 : 1);
    if (delta == 0 || now.currentPattern < 0 || now.currentPattern >= (int) now.patterns.size() || to < 0 || to >= (int) now.patterns.size())
        return;
    engine.editSongPatternOrder ([delta] (Song& s) { movePattern (s, s.currentPattern, delta); });
}

void MainComponent::splitPatternByChannelNow()
{
    int created = 0;
    engine.editSong ([&created] (Song& s) { created = splitPatternByChannel (s, s.currentPattern); });

    if (created == 0) // (round 190qu: FL's split needs two channels with notes)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Split by channel"),
                                                engine.getSong().activePattern().notes.empty() ? tr ("This pattern has no notes.")
                                                                                               : tr ("This pattern plays one channel only: there is nothing to split."));
}

void MainComponent::showRenamePattern (int index, const juce::String& title)
{
    if (index < 0 || index >= (int) engine.getSong().patterns.size())
        return;

    const auto& p = engine.getSong().patterns[(std::size_t) index];
    showNameAndColourDialog (title.isNotEmpty() ? title : tr ("Rename pattern"), lynx::utf8text::toJuce (p.name), p.colour,
                             [this, index] (const juce::String& name, std::uint32_t colour) {
                                 if (index < (int) engine.getSong().patterns.size())
                                     engine.editSong ([index, n = name.toStdString(), colour] (Song& s) {
                                         s.patterns[(std::size_t) index].name = n;
                                         s.patterns[(std::size_t) index].colour = colour;
                                     });
                             });
}

void MainComponent::refreshToolbar()
{
    const auto& song = engine.getSong();
    patternBox.clear (juce::dontSendNotification);

    // (round 190ne: track clips stay out of the list unless the Picker's "shown" switch is on; an item's id is its
    // pattern's index + 1, and a current track clip still shows its name)
    for (std::size_t i = 0; i < song.patterns.size(); ++i)
        if (trackclips::listedInSelector (song, (int) i))
            patternBox.addItem (lynx::utf8text::toJuce (song.patterns[i].name), (int) i + 1);

    if (trackclips::listedInSelector (song, song.currentPattern))
        patternBox.setSelectedId (song.currentPattern + 1, juce::dontSendNotification);
    else
        patternBox.setText (lynx::utf8text::toJuce (song.activePattern().name), juce::dontSendNotification);
    swingSlider.setValue (song.swing, juce::dontSendNotification);
    tempoDisplay.repaint();
    refreshModeButton();

    refreshRackPatternSelector();
    refreshRackLengthBox();
}

void MainComponent::refreshRackPatternSelector()
{
    const auto& song = engine.getSong();
    const auto valid = song.currentPattern >= 0 && song.currentPattern < (int) song.patterns.size();
    const auto text = valid ? lynx::utf8text::toJuce (song.activePattern().name) : juce::String();
    const auto colour = valid ? PlaylistComponent::patternColour (song, song.currentPattern) : juce::Colour();

    if (text != rackPatternSelector.text || colour != rackPatternSelector.colour)
    {
        rackPatternSelector.text = text;
        rackPatternSelector.colour = colour;
        rackPatternSelector.repaint();
    }
}

void MainComponent::showRackPatternList()
{
    const auto& song = engine.getSong();
    juce::PopupMenu menu;

    for (int i = 0; i < (int) song.patterns.size(); ++i)
        if (trackclips::listedInSelector (song, i) || i == song.currentPattern) // (round 190ne: track clips only while shown)
            menu.addItem (lynx::utf8text::toJuce (song.patterns[(std::size_t) i].name), true, i == song.currentPattern, [this, i] { selectPattern (i); });

    menu.addSeparator();
    menu.addItem (tr ("New pattern"), [this] { appendNewPattern(); });
    menu.addItem (tr ("Rename and color the pattern") + shortcutText ("pattern.rename"), [this] { runAction ("pattern.rename"); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rackPatternSelector));
}

// --- the Channel Rack's pattern length box (issue #12) ---------------------------------------------------------

int MainComponent::PatternLengthBox::stepBars (int value, int delta)
{
    static const int steps[] = { 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64 };
    constexpr int count = (int) (sizeof (steps) / sizeof (steps[0]));
    int i = 0;
    while (i + 1 < count && steps[i + 1] <= value)
        ++i;
    if (delta < 0 && steps[i] < value) // between two steps: going down lands on the lower one
        ++delta;
    return steps[juce::jlimit (0, count - 1, i + delta)];
}

void MainComponent::PatternLengthBox::paint (juce::Graphics& g)
{
    using namespace theme;
    const auto area = getLocalBounds().toFloat();
    g.setColour (hovered ? colour::bg3 : colour::bg1);
    g.fillRoundedRectangle (area, radius::sm);
    g.setColour (hovered ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (area.reduced (0.5f), radius::sm, 1.0f);
    auto r = getLocalBounds().reduced (3, 0);
    // round 170e: a length icon instead of the letters "A" / "L" (unreadable); dim = automatic (from the notes)
    icons::draw (g, Icon::span, r.removeFromLeft (13).toFloat().withSizeKeepingCentre (13.0f, 13.0f),
                 automatic ? colour::textDisabled : colour::textSecondary);
    g.setFont (font (type::small, true));
    g.setColour (automatic ? colour::textSecondary : colour::textPrimary);
    g.drawText (juce::String (bars), r, juce::Justification::centred, false);
}

void MainComponent::PatternLengthBox::mouseDown (const juce::MouseEvent& e)
{
    dragStartBars = bars;
    if (e.mods.isPopupMenu() && onMenu)
        onMenu();
}

void MainComponent::PatternLengthBox::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || onSet == nullptr)
        return;
    // one step of the list per 14 px up (as the rack's insert number box: drag up = more)
    const auto delta = -e.getDistanceFromDragStartY() / 14;
    const auto value = delta == 0 ? dragStartBars : stepBars (dragStartBars, delta);
    if (value != bars || automatic)
        if (delta != 0)
            onSet (value);
}

void MainComponent::PatternLengthBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (onSet != nullptr && wheel.deltaY != 0.0f)
        onSet (stepBars (bars, wheel.deltaY > 0.0f ? 1 : -1));
}

void MainComponent::refreshRackLengthBox()
{
    const auto& song = engine.getSong();
    if (song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size())
        return;
    const auto& pattern = song.activePattern();
    const auto bar = song.barTicks();
    const auto bars = (int) juce::jmax<std::int64_t> (1, (pattern.effectiveLength (song.meter()) + bar - 1) / bar);
    const auto automatic = pattern.setLength() == 0; // (round 190uf: a draft length with notes is automatic)
    if (bars != rackLengthBox.bars || automatic != rackLengthBox.automatic)
    {
        rackLengthBox.bars = bars;
        rackLengthBox.automatic = automatic;
        rackLengthBox.setTooltip (automatic ? tr ("Pattern length: {0} (automatic, from the notes)", { bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }) })
                                            : tr ("Pattern length: {0}", { bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }) }));
        rackLengthBox.repaint();
    }
}

void MainComponent::showPatternLengthMenu()
{
    const auto& song = engine.getSong();
    const auto& pattern = song.activePattern();
    const auto bar = song.barTicks();
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Pattern length"));
    menu.addItem (tr ("Automatic (from notes)"), true, pattern.setLength() == 0, [this] { rackLengthBox.onSet (0); });
    for (int bars : { 1, 2, 4, 8, 16, 32 })
        menu.addItem (bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }), true, pattern.setLength() == bars * bar,
                      [this, bars] { rackLengthBox.onSet (bars); });
    menu.addSeparator();
    menu.addItem (tr ("Type value..."), [this] {
        ui::ValueSpec spec;
        spec.name = tr ("Pattern length (bars, 0 = automatic)");
        spec.minimum = 0.0;
        spec.maximum = 999.0;
        spec.interval = 1.0;
        ui::typeValue (rackLengthBox, spec, rackLengthBox.automatic ? 0.0 : (double) rackLengthBox.bars,
                       [this] (double v) { rackLengthBox.onSet (juce::roundToInt (v)); });
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rackLengthBox));
}

void MainComponent::PatternSelector::paint (juce::Graphics& g)
{
    using namespace theme;
    auto area = getLocalBounds().toFloat();
    g.setColour (hoveredPart >= 0 ? colour::bg3 : colour::bg1);
    g.fillRoundedRectangle (area, radius::sm);
    g.setColour (hoveredPart >= 0 ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (area.reduced (0.5f), radius::sm, 1.0f);

    // the pattern's colour as a thin stripe at the left of the name
    if (! colour.isTransparent())
    {
        g.setColour (colour);
        g.fillRect (juce::Rectangle<float> ((float) arrowWidth + 1.0f, 4.0f, 3.0f, (float) getHeight() - 8.0f));
    }

    auto arrow = [&g, this] (int part, bool left) {
        const auto box = juce::Rectangle<float> (left ? 0.0f : (float) (getWidth() - arrowWidth), 0.0f, (float) arrowWidth, (float) getHeight());
        const auto c = box.getCentre();
        juce::Path p;
        if (left)
            p.addTriangle (c.x + 2.5f, c.y - 4.0f, c.x + 2.5f, c.y + 4.0f, c.x - 2.5f, c.y);
        else
            p.addTriangle (c.x - 2.5f, c.y - 4.0f, c.x - 2.5f, c.y + 4.0f, c.x + 2.5f, c.y);
        g.setColour (hoveredPart == part ? colour::textPrimary : colour::textSecondary);
        g.fillPath (p);
    };
    arrow (0, true);
    arrow (2, false);

    g.setColour (colour::textPrimary);
    g.setFont (font (type::small, true));
    const auto name = getLocalBounds().withTrimmedLeft (arrowWidth + 7).withTrimmedRight (arrowWidth + 14);
    g.drawText (text, name, juce::Justification::centredLeft, true);
    icons::draw (g, Icon::chevronDown, juce::Rectangle<float> ((float) (getWidth() - arrowWidth - 14), 0.0f, 12.0f, (float) getHeight()).reduced (1.0f, 4.0f),
                 hoveredPart == 1 ? colour::textPrimary : colour::textSecondary);
    g.setColour (colour::border);
    g.fillRect (arrowWidth, 3, 1, getHeight() - 6);
    g.fillRect (getWidth() - arrowWidth - 1, 3, 1, getHeight() - 6);
}

void MainComponent::PatternSelector::mouseDown (const juce::MouseEvent& e)
{
    const auto part = partAt (e.x);
    namePressed = dragging = false;
    appliedSteps = 0;

    if (e.mods.isPopupMenu())
    {
        if (onMenu)
            onMenu();
    }
    else if (part == 1)
        namePressed = true; // the list opens on release unless the mouse dragged (FL's pattern selector)
    else if (onStep)
        onStep (part == 0 ? -1 : 1);
}

void MainComponent::PatternSelector::mouseDrag (const juce::MouseEvent& e)
{
    if (! namePressed)
        return;
    dragging = dragging || std::abs (e.getDistanceFromDragStartY()) >= patterndrag::threshold;
    if (! dragging)
        return;
    const auto steps = patterndrag::steps ((float) e.getDistanceFromDragStartY());
    if (steps != appliedSteps && onStep)
        onStep (steps - appliedSteps);
    appliedSteps = steps;
}

void MainComponent::PatternSelector::mouseUp (const juce::MouseEvent&)
{
    if (namePressed && ! dragging && onMenu)
        onMenu();
    namePressed = dragging = false;
}

void MainComponent::PatternSelector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX;
    if (const auto n = wheelSteps.take (delta); n != 0 && onStep)
        onStep (n);
}

void MainComponent::PatternBox::mouseDown (const juce::MouseEvent& e)
{
    pressed = dragging = false;
    appliedSteps = 0;
    if (! isEnabled() || e.mods.isPopupMenu())
        return;
    pressed = true; // the list opens on release unless the mouse dragged (FL's pattern selector)
}

void MainComponent::PatternBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! pressed)
        return;
    dragging = dragging || std::abs (e.getDistanceFromDragStartY()) >= patterndrag::threshold;
    if (! dragging)
        return;
    const auto steps = patterndrag::steps ((float) e.getDistanceFromDragStartY());
    if (steps != appliedSteps && onStep)
        onStep (steps - appliedSteps);
    appliedSteps = steps;
}

void MainComponent::PatternBox::mouseUp (const juce::MouseEvent&)
{
    if (pressed && ! dragging)
        showPopup();
    pressed = dragging = false;
}

void MainComponent::PatternBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX;
    if (wheel.isInertial)
        return;
    if (const auto n = wheelSteps.take (delta); n != 0 && onStep)
        onStep (n);
}

juce::PopupMenu MainComponent::playlistTrackExportMenu (bool groups)
{
    // FL: From song start... / From track start... / Time selection... (the last does nothing without a time selection)
    juce::PopupMenu menu;
    auto add = [&] (const juce::String& text, quickrender::Start start, bool enabled) {
        menu.addItem (text, enabled, false, [this, start, groups] { exportAllPlaylistTracks (engine, projectName, start, groups); });
    };
    add (tr ("From song start..."), quickrender::Start::songStart, true);
    add (tr ("From track start..."), quickrender::Start::clipStart, true);
    add (tr ("Time selection..."), quickrender::Start::timeSelection, engine.getSong().hasLoop());
    return menu;
}

// Round 190vt (QW-F2): FL's Patterns › Select in playlist — the clips of `patterns` selected in the Playlist, which is shown;
// `zoom` (Shift held): the Playlist zooms on them too (its Shift+5). Returns how many clips.
int MainComponent::selectPatternsInPlaylist (const std::vector<int>& patterns, bool zoom)
{
    showPanel (Panel::playlist);
    const auto count = playlist.selectPatternClips (patterns);
    if (zoom && count > 0)
        playlist.runAction ("playlist.zoomSelection");
    return count;
}

juce::PopupMenu MainComponent::makePatternMenu (std::vector<int> picked)
{
    const auto& song = engine.getSong();
    const auto index = song.currentPattern;
    const auto& pattern = song.patterns[(std::size_t) index];

    auto colours = ui::colourMenu (pattern.colour, [this, index] (std::uint32_t c) {
        if (index < (int) engine.getSong().patterns.size())
            engine.editSong ([index, c] (Song& s) { s.patterns[(std::size_t) index].colour = c; });
    }, juce::Rectangle<int> (juce::Desktop::getMousePosition().x, juce::Desktop::getMousePosition().y, 1, 1));

    juce::PopupMenu lengths;
    lengths.addItem (tr ("Automatic (from notes)"), true, pattern.setLength() == 0, // (round 190uf: setLength, draftLength)
                     [this, index] { engine.editSong ([index] (Song& s) { s.patterns[(std::size_t) index].lengthTicks = 0; s.patterns[(std::size_t) index].draftLength = false; }); });

    for (int bars : { 1, 2, 4, 8, 16, 32 })
    {
        const auto ticks = (std::int64_t) bars * song.barTicks();
        lengths.addItem (bars == 1 ? tr ("1 bar") : tr ("{0} bars", { juce::String (bars) }), true, pattern.setLength() == ticks,
                         [this, index, ticks] { engine.editSong ([index, ticks] (Song& s) { s.patterns[(std::size_t) index].lengthTicks = ticks; s.patterns[(std::size_t) index].draftLength = false; }); });
    }

    juce::PopupMenu menu;
    // a double-click on the title renames the pattern (issue #12)
    ui::addItemHeader (menu, tr ("Pattern"), lynx::utf8text::toJuce (pattern.name), PlaylistComponent::patternColour (song, index),
                       [this, index] { showRenamePattern (index); });
    menu.addItem (tr ("Next pattern") + shortcutText ("pattern.next"), index + 1 < (int) song.patterns.size(), false,
                  [this] { selectPattern (stepPattern (engine.getSong(), 1)); });
    menu.addItem (tr ("Previous pattern") + shortcutText ("pattern.previous"), index > 0, false,
                  [this] { selectPattern (stepPattern (engine.getSong(), -1)); });
    menu.addItem (tr ("First empty pattern (and name it)") + shortcutText ("pattern.firstEmpty"), [this] { runAction ("pattern.firstEmpty"); });
    menu.addItem (tr ("Next empty pattern (and name it)") + shortcutText ("pattern.nextEmpty"), [this] { nextEmptyPattern(); });
    menu.addItem (tr ("Next empty pattern (no naming)") + shortcutText ("pattern.nextEmptyNoName"), [this] { runAction ("pattern.nextEmptyNoName"); });
    // FL's Patterns › "Select in playlist" (PSPatChanSelectPLClipsMenu, hint "Hold shift to also zoom on selection"; round
    // 190vt, QW-F2): every clip of the pattern (from the picker: of every picked pattern) selected in the Playlist, shown;
    // Shift held as it is clicked zooms on them too
    menu.addItem (tr ("Select in playlist"), [this, index, picked] {
        selectPatternsInPlaylist (picked.empty() ? std::vector<int> { index } : picked, juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown());
    });
    menu.addSeparator();
    menu.addItem (tr ("Rename and color...") + shortcutText ("pattern.rename"), [this, index] { showRenamePattern (index); });
    menu.addSubMenu (tr ("Color"), colours);
    // FL's Patterns › Random color (round 190vq, gap QW-F3 of 190vp): the clip menu's pick from LYNX's palette
    menu.addItem (tr ("Random color"), [this, index] {
        const auto& palette = lynxPalette();
        const auto c = palette[(std::size_t) juce::Random::getSystemRandom().nextInt ((int) palette.size())];
        if (index < (int) engine.getSong().patterns.size())
            engine.editSong ([index, c] (Song& s) { s.patterns[(std::size_t) index].colour = c; });
    });
    menu.addSubMenu (tr ("Length"), lengths);
    // FL's Patterns › "Open in project browser" (PSPatPBMenu, Ctrl+Shift+P; round 190vt, QW-F4): the Browser's project
    // tree with the pattern revealed (FL's order: after Rename and color / Change color / Random color)
    menu.addItem (tr ("Open in project browser") + shortcutText ("pattern.openInBrowser"), [this] { runAction ("pattern.openInBrowser"); });
    if (picked.empty())
        picked = { index };
    // FL's Patterns › Transpose... (PSPatTransposeMenu, round 190ri): every channel of the pattern; from the picker, every picked pattern
    menu.addItem (tr ("Transpose..."), [this, picked] {
        showTransposeDialog ([this, picked] (int semitones) {
            engine.editSong ([picked, semitones] (Song& s) { transposePatterns (s, picked, {}, semitones); });
        });
    });
    menu.addItem (tr ("Insert an empty pattern before this one") + shortcutText ("pattern.insert"), [this] { insertPatternHere(); });
    menu.addItem (tr ("Clone") + shortcutText ("pattern.clone"), [this] { clonePatternNow(); });
    menu.addItem (tr ("Move up") + shortcutText ("pattern.moveUp"), index > 0, false, [this] { movePatternNow (-1); });
    menu.addItem (tr ("Move down") + shortcutText ("pattern.moveDown"), index + 1 < (int) song.patterns.size(), false, [this] { movePatternNow (1); });
    menu.addItem (tr ("Split by channel"), ! pattern.notes.empty(), false, [this] { splitPatternByChannelNow(); }); // (round 190qu: FL's name and result)
    // FL's Patterns › PSPatQuickRenderMenu / PSPatRenderMenu / PSPatRenderReplaceMenu (PSPatQuickRenderMenuClick, tags 1 / 0 / 2;
    // REA round 168e); opened from the picker, every picked pattern is rendered (round 169k)
    menu.addItem (tr ("Quick render as audio clip"), [this, picked] { renderPatternsAsAudioClips (engine, picked, 1); });
    menu.addItem (tr ("Render as audio clip..."), [this, picked] { renderPatternsAsAudioClips (engine, picked, 0); });
    menu.addItem (tr ("Render and replace..."), [this, picked] { renderPatternsAsAudioClips (engine, picked, 2); });
    juce::PopupMenu signatures;

    for (int beats : { 2, 3, 4, 5, 6, 7, 8, 9, 12 })
        signatures.addItem (juce::String (beats) + "/4", true, song.beatsPerBar == beats && song.beatUnit == 4,
                            [this, beats] { engine.editSong ([beats] (Song& s) {
                                s.beatsPerBar = beats;
                                s.beatUnit = 4;
                            }); });

    menu.addSubMenu (tr ("Song time signature"), signatures);
    // round 190nw (LYNX's own, after FL's items): the pattern's notes in the tracker
    menu.addItem (tr ("Edit in tracker") + shortcutText ("view.tracker"), [this] { openTracker (engine); });
    menu.addSeparator();
    menu.addItem (tr ("Delete pattern") + shortcutText ("pattern.delete"), song.patterns.size() > 1, false,
                  [this, index] { engine.editSong ([index] (Song& s) { s.removePattern (index); }); });
    return menu;
}

void MainComponent::showPatternMenu()
{
    makePatternMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&patternMenuButton));
}

// Round 190ih (PLAN R3), FL's transport while it runs, in the Pattern (FL) layout only (the Clip-launch and Simple
// layouts keep theirs): Play shows a green Pause glyph while playing (DC-10 / DF-1, details190if
// shots/fl-transport-stopped-vs-playing.png), and Record blinks while it records (DC-11: lit disc and dark disc
// alternate, shots/fl-record-armed-playing-transport.png); armed and stopped it stays lit. With Settings › Animations
// off the blink is a steady lit button (owner decision F6). On the existing 30 Hz timer; each change repaints only
// its button.
void MainComponent::updateTransportStates (bool playing)
{
    const auto states = toolbarlayout::transportStates (toolbarLook); // (round 190iv's R3 merge: FL look only)
    const auto simple = toolbarLook == toolbarlayout::Look::simple;
    const auto countingIn = engine.isCountingIn();
    // (round 190jj: BandLab's Pause shows during the count-in too)
    const auto pause = states.pauseWhilePlaying && (playing || (simple && countingIn));
    if (pause != shownPause)
    {
        shownPause = pause;
        playButton.setIcon (pause ? Icon::pause : Icon::play);
        playButton.setIconColourWhenOn (pause ? theme::colour::ledOn : theme::colour::accentHover);
        playButton.setOnColour (pause ? juce::Colours::black.withAlpha (0.22f) : theme::colour::accent.withAlpha (theme::alpha::tint)); // (FL: a dark pressed fill)
    }
    const auto recording = engine.isRecording();
    auto lit = recording;
    if (states.recordBlinks && recording && engine.getTransport().playing.load() && ui::motion::enabled())
        lit = recordLitForSnapshot ? *recordLitForSnapshot : (juce::Time::getMillisecondCounter() / 250u) % 2u == 0u; // 2 blinks a second
    if (recording || recordBlinkDark)
    {
        recordBlinkDark = recording && ! lit;
        recordButton.setToggleState (lit, juce::dontSendNotification);
    }
    updateSimpleTransport (playing, recording, countingIn);
    // round 190yl (audit K-a11yScreenReader b1ace9): a screen reader hears the transport change (JUCE's announcement goes
    // nowhere without an accessibility client). Once per change, not per timer tick; never in --snapshot states
    if (const auto state = recording ? 2 : playing ? 1 : 0; state != announcedTransport && ! recordLitForSnapshot)
    {
        if (announcedTransport >= 0)
            juce::AccessibilityHandler::postAnnouncement (state == 2 ? tr ("Recording") : state == 1 ? tr ("Playing") : tr ("Stopped"),
                                                          juce::AccessibilityHandler::AnnouncementPriority::medium);
        announcedTransport = state;
    }
}

// Round 190jj (capture190ji §1d, shots/bl-d-transport-states.png; Simple layout only): BandLab's capsule while it runs —
// Back-to-start becomes Stop, the tempo / time signature / metronome grey out while it records or counts in, and the
// position where the recording started is kept for Stop. Each change touches only its widgets (the 30 Hz timer).
void MainComponent::updateSimpleTransport (bool playing, bool recording, bool countingIn)
{
    const auto states = toolbarlayout::transportStates (toolbarLook);
    const auto stopGlyph = ! states.stopWhilePlaying || playing || countingIn;
    if (stopGlyph != shownStopGlyph)
    {
        shownStopGlyph = stopGlyph;
        stopButton.setIcon (stopGlyph ? Icon::stop : Icon::toStart);
    }
    const auto lock = toolbarLook == toolbarlayout::Look::simple && recording && (playing || countingIn);
    if (lock != shownRecordLock)
    {
        shownRecordLock = lock;
        for (auto* c : std::initializer_list<juce::Component*> { &tempoDisplay, &signatureBox, &metronomeButton })
        {
            c->setEnabled (! lock);
            c->repaint();
        }
    }
    // where the take starts: the position the count-in counts towards, or the song position when Record joins a song
    // that already plays
    const auto runs = recording && (playing || countingIn);
    if (runs && ! shownRecordingRuns)
        simpleRecordStart = playing && ! countingIn && engine.getSong().mode == PlayMode::song ? engine.songPlayheadTicks()
                                                                                              : engine.getTransport().positionTicks.load();
    shownRecordingRuns = runs;
}

// Round 190ih (PLAN R3, DC-9): FL's hint bar names each typing-keyboard / MIDI note as it is played and released
// ("Note on: C4 / velocity: 100", "Note off: ...", details190if shots/fl-hint-noteon.png); Pattern layout only.
void MainComponent::updateLiveNoteHint()
{
    const auto note = engine.lastLiveNote();
    if (note == shownLiveNote)
        return;
    shownLiveNote = note;
    if (note == 0 || layoutStyle != layoutstyle::Style::pattern)
        return;
    const auto key = juce::String (notenames::keyName (livenote::key (note)));
    const auto velocity = juce::String (livenote::velocity (note));
    ui::Hint hint { livenote::on (note) ? tr ("Note on: {0} / velocity: {1}", { key, velocity }) : tr ("Note off: {0} / velocity: {1}", { key, velocity }),
                    {}, false, false };
    hint.mark = ui::Hint::Mark::note; // (round 190oa, DF-45: FL's piano keyboard icon, capture 190oa A3 (g))
    ui::postHint (hint, 2500);
}

void MainComponent::refreshModeButton()
{
    const auto recording = engine.isRecording();
    recordButton.setToggleState (recording, juce::dontSendNotification);
    const auto inputs = engine.getActiveMidiInputs();
    recordButton.setTooltip ((engine.isAudioRecordingArmed() ? tr ("Record while playing: notes (PC keyboard and MIDI) and input audio")
                                                             : tr ("Record while playing: notes (PC keyboard and MIDI)"))
                             + "\n" + tr ("MIDI inputs: {0}", { inputs.isEmpty() ? tr ("none") : inputs.joinIntoString (", ") }));
    recordMenuButton.setToggleState (engine.isAudioRecordingArmed(), juce::dontSendNotification);
    recordMenuButton.setOnColour (theme::colour::accentMuted);
    refreshAutomationModeBadge(); // (round 190pa: after the tooltip above, which it extends)

    const auto songMode = engine.getSong().mode == PlayMode::song;
    patternModeButton.setToggleState (! songMode, juce::dontSendNotification);
    songModeButton.setToggleState (songMode, juce::dontSendNotification);
    metronomeButton.setToggleState (engine.getTransport().metronome.load(), juce::dontSendNotification);
    multilinkButton.setToggleState (engine.isMultilinkOn(), juce::dontSendNotification);
}

void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // round 190ap: the title says while third-party plugins are off; the last one switched on takes the note away
    if (const auto off = engine.pluginsOff(); off != shownPluginsOff)
    {
        shownPluginsOff = off;
        updateTitle();
    }
    if (const auto notice = engine.takeRecordingNotice(); notice.issue != AudioEngine::InputIssue::none && persistent)
        if (! explainRecordingFailure (notice)) // (round 191s: a take the system did not let LYNX write says why)
            mixerinput::explain (notice);
    // issue #538 (round 191n): the Clip-launch and Simple layouts' note take says which track's new clip has it
    if (const auto take = engine.takeEndedTrackTake(); take.track >= 0 && take.pattern >= 0 && persistent)
        ui::postHint ({ tr ("Notes recorded into a new clip on {0}", { utf8text::toJuce (trackclips::trackLabel (engine.getSong(), take.track)) }), {}, false, false },
                      4000);
    // round 165c: hardware inserts measured for another device setup (the device or its buffer size changed, or the project
    // was measured elsewhere): a prompt that pings them on request, nothing pinged by itself (pings make clicks)
    if (auto stale = engine.takeHardwareInsertNotice(); ! stale.empty() && persistent)
    {
        const auto count = (int) stale.size();
        auto options = juce::MessageBoxOptions()
                           .withIconType (juce::MessageBoxIconType::InfoIcon)
                           .withTitle (tr ("Hardware Insert"))
                           .withMessage ((count == 1 ? tr ("The round trip of a hardware insert was measured for another audio setup (the device or its "
                                                           "buffer size changed), so its return is no longer lined up with the rest of the mix.")
                                                     : tr ("The round trip of {0} hardware inserts was measured for another audio setup (the device or its "
                                                           "buffer size changed), so their returns are no longer lined up with the rest of the mix.",
                                                           { juce::String (count) }))
                                         + "\n\n" + tr ("Ping now? Each one sends a few clicks out to its gear and listens for them on its return."))
                           .withButton (tr ("Ping now"))
                           .withButton (tr ("Later"));
        juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<MainComponent> (this), stale = std::move (stale)] (int result) {
            if (result == 1 && safe != nullptr)
                safe->engine.pingHardwareInserts (stale);
        });
    }

    const auto& song = engine.getSong();
    // FL's Auto select linked modules [DECOMP FUN_00ffe510 -> FUN_011e84e0] (round 187a): selecting one channel selects
    // its mixer track
    if (const auto selected = engine.getSelectedChannel(); selected != lastLinkedChannel)
    {
        lastLinkedChannel = selected;
        if (ChannelRackComponent::autoSelectLinked && selected >= 0 && selected < (int) song.channels.size() && engine.getSelectedChannels().size() == 1)
            if (const auto insert = song.channels[(std::size_t) selected].mixerTrack; insert >= 0 && insert < (int) song.mixer.size()
                                                                                       && insert != mixer.getStripsForSnapshot().getSelectedTrack())
                mixer.selectTrack (insert);
    }
    if (layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr)
        simpleWorkflow->songChanged(); // (an empty project opens on the New track chooser)
    refreshSongNotes(); // (round 190ch: the Lyrics / Notes panel and Reference match show the project's own state)
    // FL's "Select first channel with notes when the pattern changes" (Settings › General, REA round 167j §5)
    if (song.currentPattern != lastCurrentPattern)
    {
        const auto changedPattern = lastCurrentPattern >= 0;
        lastCurrentPattern = song.currentPattern;
        if (changedPattern && ChannelRackComponent::selectFirstChannelWithNotes)
            if (const auto first = firstChannelWithNotes (song, song.currentPattern); first >= 0 && first != engine.getSelectedChannel())
                engine.setSelectedChannel (first);
    }
    // (round 190ne: the box lists the patterns the selector shows, each item's id its pattern's index + 1)
    bool namesChanged = false;
    {
        int item = 0;
        for (int i = 0; ! namesChanged && i < (int) song.patterns.size(); ++i)
            if (trackclips::listedInSelector (song, i))
            {
                namesChanged = item >= patternBox.getNumItems() || patternBox.getItemId (item) != i + 1
                               || patternBox.getItemText (item) != lynx::utf8text::toJuce (song.patterns[(std::size_t) i].name);
                ++item;
            }
        namesChanged = namesChanged || item != patternBox.getNumItems();
    }
    const auto boxShowsCurrent = trackclips::listedInSelector (song, song.currentPattern)
                                     ? patternBox.getSelectedId() == song.currentPattern + 1
                                     : patternBox.getText() == lynx::utf8text::toJuce (song.activePattern().name);

    refreshModeButton();
    tempoDisplay.repaint();

    // a project with other filter groups (or none): the rack's filter falls back to "All"
    if (rack.getFilterGroup() >= (int) song.channelGroups.size())
        rack.setFilterGroup (-1);
    if (rackFilterBox.text != rack.filterName())
    {
        rackFilterBox.text = rack.filterName();
        rackFilterBox.repaint();
    }
    if (rackLoopButton.getToggleState() != rack.isLoopingOn()) // (another pattern, undo)
        rackLoopButton.setToggleState (rack.isLoopingOn(), juce::dontSendNotification);

    if ((int) song.channels.size() != fittedChannelCount && fittedChannelCount >= 0) // a row was added or removed
    {
        if (ChannelRackComponent::autoResize == ChannelRackComponent::autoResizeOff) // (round 190zg-b, rack-0101: FL's Auto resize › Off)
            fittedChannelCount = (int) song.channels.size();
        else
            fitChannelRack (false);
    }

    refreshKeyPanel(); // (undo, another project; cheap: it repaints only on a change)
    if (namesChanged || ! boxShowsCurrent || std::abs (swingSlider.getValue() - song.swing) > 1e-6)
        refreshToolbar();
    else
    {
        refreshRackPatternSelector(); // a new pattern colour
        refreshRackLengthBox();       // (notes added: the automatic length grows)
    }
    if (onboardingOn) // round 190np: the Next-3 items and the empty-state hint follow the song
        updateOnboarding();
}

// --- tempo display -------------------------------------------------------------------------------

ui::ValueSpec MainComponent::TempoDisplay::spec() const
{
    ui::ValueSpec s;
    // (round 191p: the number shown is the one that plays; what the hint gives and an edit changes is the project's own)
    s.name = engine.displayedTempo() != engine.shownTempo() ? tr ("Project tempo") : tr ("Tempo");
    s.minimum = minTempo;
    s.maximum = maxTempo;
    s.defaultValue = 130.0;
    s.toText = [] (double v) { return juce::String (v, 3) + " BPM"; };
    s.target = AutomationTarget { AutomationTargetKind::tempo, 0 };
    return s;
}

void MainComponent::TempoDisplay::follow()
{
    if (const auto tempo = linksync::displayTempo (engine.displayedTempo()); std::exchange (followed, tempo) != tempo)
        repaint();
}

void MainComponent::TempoDisplay::setBpm (double bpm)
{
    bpm = controls::clampTempo (bpm);

    if (std::abs (bpm - engine.getSong().bpm) > 1e-9)
        engine.editSong ([bpm] (Song& s) { clipops::followTempo (s, bpm); });
    engine.getLink().proposeTempo (bpm); // (round 190gl: the peers follow; also when the project already had this tempo)

    repaint();
}

bool MainComponent::TempoDisplay::isOnDecimals (int x) const
{
    if (look == toolbarlayout::Look::fl) // (round 190tv: FL's '.' belongs to the whole number)
        return unitAt (x) < 1.0;
    return decimalX > 0 && x > decimalX;
}

double MainComponent::TempoDisplay::unitAt (int x) const
{
    return decimalsX > 0.0f ? controls::flTempoUnitAt ((double) x - (double) decimalsX, (double) digitWidth) : 1.0;
}

void MainComponent::TempoDisplay::paint (juce::Graphics& g)
{
    using namespace theme;
    if (look != toolbarlayout::Look::fl)
    {
        // round 190iv: BandLab's "120 bpm" segment of the tempo capsule (the capsule is drawn behind) / Live's "167.00" box
        const auto box = getLocalBounds();
        const auto tempo = linksync::displayTempo (engine.displayedTempo());
        const auto rounded = std::round (tempo * 100.0) / 100.0;
        if (look == toolbarlayout::Look::live)
        {
            g.setColour (dragging ? juce::Colour (0xff1e1e1e) : isMouseOver() ? juce::Colour (0xff464646) : juce::Colour (0xff363636));
            g.fillRect (box);
            g.setColour (juce::Colour (0xffb5b5b5));
            g.setFont (font (type::caption));
            g.drawText (juce::String (rounded, 2), box.reduced (3, 0), juce::Justification::centred, false);
            decimalX = box.getCentreX() + 6;
            return;
        }
        if (isMouseOver() || dragging)
        {
            g.setColour (dragging ? colour::bg6 : colour::bg5);
            g.fillRect (box);
        }
        const auto number = std::abs (rounded - std::round (rounded)) < 0.005 ? juce::String ((int) std::round (rounded)) : juce::String (rounded, 2);
        const juce::Font big (font (theme::px (15.0f), true)), unit (font (type::small));
        const auto w1 = textcache::stringWidth (big, number), w2 = textcache::stringWidth (unit, "bpm");
        auto x = (float) box.getCentreX() - (w1 + 4.0f + w2) / 2.0f;
        const auto baseline = (float) box.getCentreY() + 5.0f;
        // (round 190jj: greyed while a take records or counts in, as BandLab's)
        g.setColour (isEnabled() ? colour::textPrimary : colour::textDisabled);
        g.setFont (big);
        g.drawSingleLineText (number, juce::roundToInt (x), juce::roundToInt (baseline));
        x += w1 + 4.0f;
        decimalX = juce::roundToInt (x);
        g.setColour (isEnabled() ? colour::textSecondary : colour::textDisabled);
        g.setFont (unit);
        g.drawSingleLineText ("bpm", juce::roundToInt (x), juce::roundToInt (baseline));
        return;
    }
    const auto area = getLocalBounds().toFloat();
    g.setColour (colour::bg1);
    g.fillRoundedRectangle (area, radius::md);

    if (dragging)
    {
        g.setColour (colour::accent.withAlpha (theme::alpha::line));
        g.drawRoundedRectangle (area.reduced (0.5f), radius::md, 1.0f);
    }

    // (round 190gl: the Link session's tempo while Link is on; to the thousandth shown, so 96.99995 reads 97.000 — the
    // whole number and the decimals used to be cut apart and showed 96.000)
    const auto bpm = linksync::displayTempo (engine.displayedTempo());
    const auto whole = juce::String ((int) std::floor (bpm + 1e-9));
    const auto fraction = juce::String (bpm - std::floor (bpm + 1e-9), 3).fromFirstOccurrenceOf (".", false, false).paddedRight ('0', 3).substring (0, 3);

    // (round 190jo FM-6: the whole BPM from cap 13 to cap 16, FL's large digits; ".000" stays small; narrower at the
    // compact widths so the readout always fits)
    juce::Font big (monoFont (22.0f));
    const juce::Font small (monoFont (11.0f)), caption (font (type::caption - 1.0f));
    {
        const auto rest = textcache::stringWidth (small, "." + fraction) + 6.0f + textcache::stringWidth (caption, "BPM");
        for (int i = 0; i < 8 && textcache::stringWidth (big, whole) + rest > area.getWidth() - 6.0f; ++i)
            big = big.withHeight (big.getHeight() * 0.94f);
    }
    const auto wholeWidth = textcache::stringWidth (big, whole);
    const auto fracWidth = textcache::stringWidth (small, "." + fraction);
    const auto unitWidth = textcache::stringWidth (caption, "BPM");
    auto x = area.getCentreX() - (wholeWidth + fracWidth + 6.0f + unitWidth) / 2.0f;
    const auto baseline = area.getCentreY() + 5.0f;

    g.setColour (colour::textPrimary);
    g.setFont (big);
    g.drawSingleLineText (whole, juce::roundToInt (x), juce::roundToInt (baseline));
    x += wholeWidth;
    decimalX = juce::roundToInt (x);
    // round 190tv: FL's digit cells (a monospaced font: the '.' and each decimal one cell wide)
    digitWidth = textcache::stringWidth (small, "0");
    decimalsX = x + textcache::stringWidth (small, ".");
    g.setColour (dragOnDecimals && dragging ? colour::textPrimary : colour::textSecondary);
    g.setFont (small);
    g.drawSingleLineText ("." + fraction, juce::roundToInt (x), juce::roundToInt (baseline));
    x += fracWidth + 6.0f;
    g.setColour (colour::textDisabled);
    g.setFont (caption);
    g.drawSingleLineText ("BPM", juce::roundToInt (x), juce::roundToInt (baseline));
}

void MainComponent::TempoDisplay::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    if (ui::isResetClick (e))
    {
        setBpm (spec().defaultValue);
        return;
    }

    startBpm = engine.shownTempo();
    dragOnDecimals = isOnDecimals (e.x);
    dragUnit = unitAt (e.x); // (round 190tv: FL's unit of the pressed digit)
    dragging = true;
    typed.clear();
    // issue #283 (round 190rc): FL's tempo drag has no end at the screen's edge: the pointer hides while the button is
    // held and comes back where it was pressed (JUCE's unbounded movement; the drag distance keeps counting)
    e.source.enableUnboundedMouseMovement (true);
    // (round 190oa, DF-15: the keys come here while the button is held)
    focusBefore = juce::Component::getCurrentlyFocusedComponent();
    setWantsKeyboardFocus (true);
    grabKeyboardFocus();
    repaint();
}

bool MainComponent::TempoDisplay::keyPressed (const juce::KeyPress& key)
{
    const auto c = key.getTextCharacter();
    if (! dragging || ! ((c >= '0' && c <= '9') || (c == '.' && ! typed.containsChar ('.'))))
        return false;
    typed << juce::String::charToString (c);
    // the number so far, once it is a tempo FL takes (10 BPM and up): "1" waits, "12" = 12, "123" = 123
    if (const auto bpm = typed.getDoubleValue(); bpm >= 10.0 && bpm <= controls::clampTempo (1.0e9))
    {
        engine.noteTweaked ({ AutomationTargetKind::tempo, 0 });
        setBpm (bpm);
    }
    return true;
}

void MainComponent::TempoDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging && typed.isEmpty()) // (round 190oa: a typed value is not dragged away)
    {
        engine.noteTweaked ({ AutomationTargetKind::tempo, 0 });
        // round 190tv (issue #364, FL 2026 live check): FL's drag, one unit of the pressed digit every 4 px (Ctrl 16);
        // the Live and BandLab looks keep LYNX's
        setBpm (look == toolbarlayout::Look::fl ? controls::flTempoDrag (startBpm, -e.getDistanceFromDragStartY(), dragUnit, flmods::ctrl (e.mods))
                                                : controls::tempoDrag (startBpm, -e.getDistanceFromDragStartY(), dragOnDecimals, flmods::ctrl (e.mods)));
    }
}

void MainComponent::TempoDisplay::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    typed.clear();
    setWantsKeyboardFocus (false); // (round 190oa: the keys go back where they were)
    if (focusBefore != nullptr && focusBefore->isShowing())
        focusBefore->grabKeyboardFocus();
    else if (auto* top = getTopLevelComponent())
        top->grabKeyboardFocus();
    repaint();
}

void MainComponent::TempoDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        ui::typeValue (*this, spec(), engine.shownTempo(), [this] (double v) { setBpm (v); });
}

void MainComponent::TempoDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto delta = wheel.deltaY != 0.0f ? wheel.deltaY : -wheel.deltaX;

    if (delta == 0.0f)
        return;

    // round 190td (item 77, capture 190tb C4) and 190tv (FL 2026 live check): FL's display: one unit of the digit under the
    // pointer a notch (1 BPM on the whole number, 0.1 / 0.01 / 0.001 on the decimals; Ctrl and Alt the same), Shift two.
    // The Live and BandLab looks keep their steps.
    const auto fl = look == toolbarlayout::Look::fl;
    const auto step = fl ? controls::flTempoWheelStep (unitAt (e.x), e.mods.isShiftDown())
                         : (isOnDecimals (e.x) ? 0.01 : 1.0) * (flmods::ctrl (e.mods) ? 0.1 : 1.0);
    engine.noteTweaked ({ AutomationTargetKind::tempo, 0 });
    if (fl) // (round 190tv: FL merges a spin's notches into one undo step)
        engine.wheelStepForUndo (0x7e3b0190f0000001ull);
    setBpm (std::round ((engine.shownTempo() + (delta > 0.0f ? 1.0 : -1.0) * step) * 1000.0) / 1000.0);
}

ui::Hint MainComponent::TempoDisplay::hintAt (juce::Point<int> p)
{
    if (look == toolbarlayout::Look::fl) // (round 190td: FL's wheel steps; round 190tv: each decimal digit its own)
    {
        const auto unit = unitAt (p.x);
        const auto text = [] (double v) { return juce::String (v, v < 0.005 ? 3 : v < 0.05 ? 2 : 1); };
        return ui::valueHint (spec(), engine.shownTempo(),
                              unit < 1.0 ? tr ("[LMB] drag this digit  [Ctrl] fine  [Wheel] {0}, [Shift] {1}  [2xLMB] type  [RMB] tap tempo, half, double",
                                               { text (unit), text (2.0 * unit) })
                                         : tr ("[LMB] drag the whole number  [Ctrl] fine  [Wheel] 1 BPM, [Shift] 2  [2xLMB] type  [RMB] tap tempo, half, double"));
    }
    return ui::valueHint (spec(), engine.shownTempo(),
                          isOnDecimals (p.x) ? tr ("[LMB] drag the decimals for fine changes  [Wheel] 0.01  [2xLMB] type  [RMB] tap tempo, half, double")
                                             : tr ("[LMB] drag the whole number  [Ctrl] fine  [Wheel] 1 BPM  [2xLMB] type  [RMB] tap tempo, half, double"));
}

void MainComponent::TempoDisplay::showMenu()
{
    buildMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

juce::PopupMenu MainComponent::TempoDisplay::buildMenu()
{
    const auto bpm = engine.getSong().bpm;
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Tempo") + ": " + juce::String (bpm, 3) + " BPM");
    menu.addItem (tr ("Type value..."), [this, bpm] { ui::typeValue (*this, spec(), bpm, [this] (double v) { setBpm (v); }); });
    menu.addItem (tr ("Tempo tapper..."), [this] { showTap(); });
    // FL's tempo menu (WheelMenu N80BPM...N160BPM; round 190bt): the fixed tempos 80 to 160 BPM
    // (flat items after the tapper and before "Half", as FL's menu resource orders them)
    for (int t = 80; t <= 160; t += 10)
        menu.addItem (juce::String (t) + " BPM", [this, t] { setBpm ((double) t); });
    // FL's "Half speed" (round 190mp, DF-16; capture 190mp A4, fl-tempo-menu.png): the last item of FL's column, after a
    // line; ticked while on. The song plays at half its tempo and the display keeps showing the tempo (FL: "a temporary
    // state"). LYNX's Half / Double (which change the tempo) follow under a line.
    menu.addSeparator();
    menu.addItem (tr ("Half speed"), true, engine.isHalfSpeed(), [this] { engine.setHalfSpeed (! engine.isHalfSpeed()); });
    menu.addSeparator();
    menu.addItem (tr ("Half ({0} BPM)", { juce::String (controls::halfTempo (bpm), 2) }), [this, bpm] { setBpm (controls::halfTempo (bpm)); });
    menu.addItem (tr ("Double ({0} BPM)", { juce::String (controls::doubleTempo (bpm), 2) }), [this, bpm] { setBpm (controls::doubleTempo (bpm)); });
    menu.addItem (tr ("Reset ({0})", { "130 BPM" }), [this] { setBpm (130.0); });
    menu.addSeparator();
    addAutomationItem (menu, engine, { AutomationTargetKind::tempo, 0 });
    return menu;
}

void MainComponent::TempoDisplay::showTap()
{
    openTempoTapper (engine); // FL's tempo menu opens its tempo tapper too
}

// --- hint bar ------------------------------------------------------------------------------------

juce::String MainComponent::idleHint() const
{
    if (engine.isWaitingForInput()) // (round 190oa, DF-10: a note, a moved control, a launched clip or a tempo tap starts it)
        return tr ("Waiting for input: a played note or a moved control starts it ([Space] cancels)");

    if (engine.isCountingIn())
        return tr ("Recording: count-in...");

    if (engine.isLinkWaiting()) // (round 190gl)
        return tr ("Ableton Link: playback starts with the session's next cycle ([Space] cancels)");

    // FL's text while "Multilink to controllers" is on (round 177b-4); the controls moved show their own hint
    if (engine.isMultilinkOn())
        return tr ("Please tweak the controls you want to link...");

    if (const auto scan = engine.getPluginHost().backgroundScan(); scan.waitingForWindow) // (round 190wx, C13)
        return tr ("Plugin scan: {0} shows a window (a license or first-run box) and waits for you. Answer it, or Skip in the Plugin manager.", { scan.file });
    if (const auto scan = engine.getPluginHost().backgroundScan(); scan.running)
        return tr ("Scanning for plugins in the background: {0}% {1}", { juce::String (juce::roundToInt (scan.progress * 100.0f)), scan.file });

    // round 170e3: one line at 1920 (the typing piano's state shows on its own button)
    // round 190xt (audit UX-hintBar-D02 / D03): the keys come from the key map (the Live / REAPER key set or a remap),
    // the text with FL's keys stays the one translated; the Simple layout's narrow box leaves the windows out (it wrapped)
    const auto shortcuts = keyMarkup ("help.shortcuts"), play = keyMarkup ("transport.playStop");
    const auto first = keyMarkup ("panel.playlist"), last = keyMarkup ("panel.mixer");
    const auto windows = first.isNotEmpty() && last.isNotEmpty() ? first + "-" + last : first + last;
    // (round 190yv, audit K-consistency c9b8d2: the Clip-launch layout leaves FL's F5-F9 windows out too; Live moves between
    // its views with Tab and Alt+0..7, not F-keys)
    const auto simple = layoutStyle == layoutstyle::Style::simple || layoutStyle == layoutstyle::Style::clipLaunch;
    if (shortcuts == "[F1]" && play == "[Space]" && windows == "[F5]-[F9]" && ! simple)
        return tr ("Point at anything for help  [F1] shortcuts  [F5]-[F9] windows  [Space] play/stop");
    juce::String text = tr ("Point at anything for help");
    if (shortcuts.isNotEmpty())
        text << "  " << tr ("{0} shortcuts", { shortcuts });
    if (windows.isNotEmpty() && ! simple)
        text << "  " << tr ("{0} windows", { windows });
    if (play.isNotEmpty())
        text << "  " << tr ("{0} play/stop", { play });
    return text;
}

juce::String MainComponent::keyMarkup (const char* actionId) const
{
    const auto& chords = keyMap.chordsFor (actionId);

    if (chords.empty())
        return {};

    // "Ctrl+Shift+S" -> "[Ctrl][Shift][S]"; a key name that is not markup stays as text
    const auto text = juce::String (keys::displayString (chords.front()));
    juce::String out;

    for (const auto& part : juce::StringArray::fromTokens (text, "+", ""))
    {
        if (! hintmarkup::isToken (part.toStdString()))
            return "(" + text + ")";
        out << "[" << part << "]";
    }

    return out;
}

void MainComponent::setControlHints()
{
    metronomeHintClick = metronomeHintProject = -1; // (round 190zd: the timer adds the metronome hint's PDC part again)
    auto with = [this] (const juce::String& text, const char* actionId) {
        const auto key = keyMarkup (actionId);
        return key.isEmpty() ? text : text + "  " + key;
    };

    ui::setHint (newButton, with (tr ("New project"), "file.new"));
    ui::setHint (openButton, with (tr ("Open a project (.lynx, FL Studio .flp, Ableton Live .als, FL Studio Mobile .flm, DAWproject, GarageBand .band, BandLab .blx, LMMS .mmp, tracker modules, MIDI, .zip)"), "file.open"));
    ui::setHint (saveButton, with (tr ("Save the project"), "file.save") + "  " + tr ("save as:") + " " + keyMarkup ("file.saveAs"));
    ui::setHint (exportButton, with (tr ("Export audio: WAV, MP3, OGG, FLAC, AIFF or M4A"), "file.export"));
    ui::setHint (undoButton, with (tr ("Undo the last edit"), "edit.undo") + "  " + tr ("[RMB] undo history"), true);
    ui::setHint (redoButton, with (tr ("Redo"), "edit.redo") + "  " + tr ("[RMB] undo history"), true);
    ui::setHint (pluginPickerButton, with (tr ("Plugin picker: add an instrument or an effect by name"), "panel.quickAdd"));
    ui::setHint (audioEditorButton, tr ("Open audio editor / New audio editor") + "  " + tr ("[LMB] the Master's audio editor  [RMB] a new one"), true);

    ui::setHint (playButton, with (tr ("Play: [LMB] play; again: stop and go back to where it started"), "transport.playStop")
                                 + "  " + keyMarkup ("transport.pause") + " " + tr ("pause"));
    ui::setHint (stopButton, tr ("Stop: [LMB] stop and go back to the start (or the remembered position; again: the start)  "
                                 "[2xLMB] back to the start and all notes off (panic)  [RMB] remember seek time")
                                 + "  " + keyMarkup ("tools.stopSound") + " " + tr ("Stop sound (all notes off)"), // round 170h2
                 true);
    ui::setHint (recordButton, with (tr ("Record: [LMB] arm, then play to record notes (and audio, when armed)  [RMB] what to record"), "transport.record"),
                 true);
    ui::setHint (recordMenuButton, tr ("What to record: notes, input audio, count-in, overdub or replace, quantize  [LMB] menu"), true);
    ui::setHint (patternModeButton, with (tr ("Pattern mode: plays the current pattern in a loop  [RMB] show the Channel Rack"), "transport.toggleMode"));
    ui::setHint (songModeButton, with (tr ("Song mode: plays the Playlist arrangement  [RMB] show the Playlist"), "transport.toggleMode"));
    ui::setHint (metronomeButton, with (tr ("Metronome: clicks on every beat while playing  [RMB] volume and options"), "transport.metronome"), true);
    ui::setHint (countInButton, with (tr ("Count-in: one bar of clicks before recording starts (the menu has more lengths)"), "record.countIn"));
    ui::setHint (waitInputButton, with (tr ("Wait for input: recording starts with the first note you play"), "record.waitForInput"));
    ui::setHint (blendButton, tr ("Blend recorded notes: on, a take adds its notes to the pattern (overdub); off, a recorded channel's old notes are replaced"));
    ui::setHint (loopRecordButton, with (tr ("Loop record: on, recording loops (Song mode: the loop region, one take per pass; Pattern mode: the pattern); off, it "
                                             "plays straight on, through the loop region or past the pattern's end, and keeps everything where it "
                                             "was played (the pattern grows)"), "record.loop"));
    ui::setHint (stepEditButton, with (tr ("Step edit: with the transport stopped, notes you play go into the current pattern at the position, "
                                           "a snap step long; release the keys and the position moves on one step (chords: hold them together)"),
                                       "record.stepEdit"));
    ui::setHint (punchButton, with (tr ("Punch in/out: audio recording keeps only the loop region (playback runs through it; pre- and "
                                        "post-roll in the recording options)"), "record.punch"));
    ui::setHint (tapTempoButton, with (tr ("Tempo tapper: tap the beat to set the tempo"), "view.tempoTapper"));
    ui::setHint (typingPianoButton, with (tr ("Typing keyboard to piano: Z..M and Q..P play the selected channels; letter shortcuts pause"),
                                          "view.typingPiano"));
    ui::setHint (snapToggleButton, with (tr ("Snap (magnet): [LMB] turns the snap off and back on; lit while it snaps. "
                                             "The Playlist and Piano Roll snap boxes show the same magnet"),
                                         "playlist.snapToggle")); // (round 190ng, issue #219: the key from the key map)
    ui::setHint (gridBox, tr ("Global snap: the grid of the Piano Roll and Playlist (when they follow it) and the quantize of recorded notes  "
                              "[LMB] choose  [Wheel] step  [RMB] length of new notes  [Backspace] snap on/off  [Alt] while dragging: no snap"),
                 true);
    ui::setHint (patternBox, tr ("Current pattern: what the Channel Rack and Piano Roll edit and Pattern mode plays  [LMB] choose  [Wheel] step  "
                                 "[F4] next empty  [F2] rename") + "  " + tr ("[LMB] drag up / down: step through the patterns"));
    ui::setHint (newPatternButton, tr ("New pattern: an empty pattern after the last one"));
    ui::setHint (patternMenuButton, tr ("Pattern menu: rename, color, length, clone, insert, split by channel, delete"), true);

    const char* panelHelp[] = { TR_NOOP ("the arrangement: clips of patterns, audio and automation on tracks"),
                                TR_NOOP ("the instruments and their step sequencer"),
                                TR_NOOP ("the notes of the selected channel in the current pattern"),
                                TR_NOOP ("inserts, effects and routing"),
                                TR_NOOP ("samples, presets, plugins and projects to drag in") };
    for (int i = 0; i < workspace::panelCount; ++i)
        ui::setHint (panelButtons[(std::size_t) i],
                     with (panelName ((Panel) i) + ": " + tr (panelHelp[i]) + "  " + tr ("[LMB] show, focus or hide  [RMB] maximized"),
                           panelAction ((Panel) i)));

    setQuickTips();
}

std::vector<std::pair<juce::Rectangle<int>, juce::String>> MainComponent::getQuickTipsForSnapshot()
{
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> tips;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& c) {
        for (auto* child : c.getChildren())
        {
            if (! child->isVisible())
                continue;
            if (const auto tip = ui::quickTipOf (*child); tip.isNotEmpty() && ! child->getBounds().isEmpty())
                tips.emplace_back (getLocalArea (child->getParentComponent(), child->getBounds()), tip);
            visit (*child);
        }
    };
    visit (*this);
    return tips;
}

// the small name bubble of every toolbar control (the hint bar keeps the full description)
void MainComponent::setQuickTips()
{
    auto tip = [this] (juce::Component& c, const juce::String& name, const char* actionId = nullptr) {
        ui::setQuickTip (c, name, actionId != nullptr ? shortcutText (actionId).trim() : juce::String());
    };

    tip (newButton, tr ("New project"), "file.new");
    tip (openButton, tr ("Open project"), "file.open");
    tip (saveButton, tr ("Save project"), "file.save");
    tip (exportButton, tr ("Export audio"), "file.export");
    tip (undoButton, tr ("Undo"), "edit.undo");
    tip (redoButton, tr ("Redo"), "edit.redo");
    tip (pluginPickerButton, tr ("Plugin picker"), "panel.quickAdd");
    tip (audioEditorButton, tr ("Audio editor"));
    tip (playButton, tr ("Play"), "transport.playStop");
    tip (stopButton, tr ("Stop"));
    tip (recordButton, tr ("Record"), "transport.record");
    tip (recordMenuButton, tr ("Recording options"));
    tip (patternModeButton, tr ("Pattern mode"), "transport.toggleMode");
    tip (songModeButton, tr ("Song mode"), "transport.toggleMode");
    tip (metronomeButton, tr ("Metronome"), "transport.metronome");
    tip (countInButton, tr ("Count-in"), "record.countIn");
    tip (waitInputButton, tr ("Wait for input"), "record.waitForInput");
    tip (blendButton, tr ("Blend recorded notes"), "record.blend");
    tip (loopRecordButton, tr ("Loop record"), "record.loop");
    tip (stepEditButton, tr ("Step edit"), "record.stepEdit");
    tip (multilinkButton, tr ("Multilink to controllers"), "options.multilink"); // (FL's hint: "Ctrl+J Multilink to controllers")
    tip (punchButton, tr ("Punch in/out"), "record.punch");
    tip (tapTempoButton, tr ("Tempo tapper"), "view.tempoTapper");
    tip (typingPianoButton, tr ("Typing keyboard to piano"), "view.typingPiano");
    tip (tempoDisplay, tr ("Tempo (BPM)"));
    tip (timeDisplay, tr ("Song time"));
    tip (songPosition, tr ("Song position"));
    tip (masterVolume, tr ("Master volume"));
    tip (masterPitch, tr ("Master pitch"));
    tip (gridBox, tr ("Snap"));
    tip (snapToggleButton, tr ("Snap on / off"));
    tip (patternBox, tr ("Pattern"));
    tip (newPatternButton, tr ("New pattern (find first / next empty)"), "pattern.firstEmpty"); // (FL's hint, round 190zp-c)
    tip (patternMenuButton, tr ("Pattern options"));
    tip (perfMeter, tr ("CPU, memory and polyphony"));
    tip (chordPanel, tr ("Detected chord"));
    tip (output, tr ("Output monitor"));
    tip (swingSlider, tr ("Swing"));
    tip (rackFilterBox, tr ("Channel filter group"));
    tip (rackGraphButton, tr ("Graph editor"));
    tip (rackPianoRollButton, tr ("Piano-roll view"), "rack.pianoRollView");
    tip (rackLoopButton, tr ("Channel looping"));
    tip (rackLoopStarterButton, tr ("Loop Starter"));

    for (int i = 0; i < workspace::panelCount; ++i)
        tip (panelButtons[(std::size_t) i], tr (panelName ((Panel) i)), panelAction ((Panel) i));
}

// FL's Step edit (round 170e3): the notes played since the last tick go into the current pattern at the position, a
// snap step of the Piano Roll long; when every key is up the position moves on a step (core/StepEdit.h). While the
// transport plays they are left to the recording, as in FL.
void MainComponent::syncStepWriter()
{
    const auto now = engine.getTransport().positionTicks.load();
    // the position moved by anything else (a click on a ruler, Stop): start from there
    if (now != stepSeekTick && now != stepPrevTick)
    {
        const auto& song = engine.getSong();
        const auto at = transportedit::patternPlayhead (song, song.currentPattern, now, -1.0, engine.patternPassTicks());
        stepWriter.reset (at >= 0.0 ? (std::int64_t) std::llround (at) : 0);
        stepSeekTick = stepPrevTick = now;
    }
}

std::int64_t MainComponent::stepEditStep() const
{
    // the toolbar (main) snap is FL's step-edit step (round 170e5)
    return stepedit::stepLength (mainSnapTicks(), pianoRoll.gridForSnapshot());
}

void MainComponent::seekToStepWriter()
{
    const auto& song = engine.getSong();
    const auto target = transportedit::patternSeekTarget (song, song.currentPattern, (double) stepWriter.getPosition(),
                                                          engine.getTransport().positionTicks.load());
    if (target >= 0.0)
    {
        stepPrevTick = engine.getTransport().positionTicks.load();
        stepSeekTick = target;
        engine.seek (target);
    }
}

void MainComponent::stepEditSkip (std::int64_t step)
{
    if (stepWriter.heldKeys() <= 0) // a rest: nothing in the pattern changes
    {
        Pattern none;
        stepWriter.skip (none, step);
        return;
    }
    engine.editSong ([&] (Song& s) { // the held notes get longer: one undo step
        if (! s.patterns.empty())
            stepWriter.skip (s.patterns[(std::size_t) juce::jlimit (0, (int) s.patterns.size() - 1, s.currentPattern)], step);
    });
}

// Round 190xr: FL's Number pad * (skip forward: a rest, or a longer note while keys are held; the sustain pedal does the
// same) and / (step back). Only while step edit is on and the transport is stopped.
bool MainComponent::stepEditKey (bool forward)
{
    if (! engine.isStepEdit() || engine.getTransport().playing.load())
        return false;
    applyStepEdit(); // (notes still queued go first, so a skip lengthens what was just played)
    syncStepWriter();
    const auto step = stepEditStep();
    if (forward)
        stepEditSkip (step);
    else if (! stepWriter.back (step))
        return true;
    seekToStepWriter();
    return true;
}

void MainComponent::applyStepEdit()
{
    auto played = engine.takeStepEditNotes();
    if (played.empty() || engine.getTransport().playing.load())
        return;

    syncStepWriter();
    const auto step = stepEditStep();
    for (const auto& p : played)
    {
        if (p.skip) // the sustain pedal (round 190xr)
        {
            stepEditSkip (step);
            seekToStepWriter();
            continue;
        }
        auto moved = false;
        engine.editSong ([&] (Song& s) {
            if (! s.patterns.empty())
                moved = stepWriter.play (p, s.patterns[(std::size_t) juce::jlimit (0, (int) s.patterns.size() - 1, s.currentPattern)], step);
        }, p.on);
        if (moved)
            seekToStepWriter();
    }
}

bool MainComponent::toolbarFrame (double nowMs)
{
    const auto moved = output.update (nowMs); // (the display's rate: on Windows its own GPU overlay)
    // round 190y4 (P1): the time readouts and the song position on the readouts' frames (ui/FrameTicker.h)
    if (ui::FrameTicker::readoutFrame())
    {
        timeDisplay.update();
        secondaryTime.update(); // (round 190so: nothing while hidden)
        songPosition.update();
    }
    return moved || engine.getTransport().playing.load (std::memory_order_relaxed);
}

void MainComponent::refreshChordOptions()
{
    auto options = chordReadout.getOptions();
    options.sharps = ! notenames::flats();
    for (int pc = 0; pc < 12; ++pc)
    {
        // the chosen note names, with FL's accidentals ("C♯", "B♭", "Sol♯")
        auto name = juce::String (notenames::pitchName (pc));
        if (name.endsWithChar ('#'))
            name = name.dropLastCharacters (1) + juce::String::charToString ((juce::juce_wchar) 0x266F);
        else if (name.length() > 1 && name.endsWithChar ('b'))
            name = name.dropLastCharacters (1) + juce::String::charToString ((juce::juce_wchar) 0x266D);
        chordNotes[(std::size_t) pc] = name.toStdString();
    }
    options.notes = &chordNotes;
    // Roman (a LYNX choice, FL's item changes nothing): against the Piano Roll's scale, when one is set
    const auto& highlight = engine.getSong().scaleHighlight;
    options.tonic = pianoRoll.scaleTonic() >= 0 ? pianoRoll.scaleTonic() : highlight.scale >= 0 ? highlight.root : -1;
    chordReadout.setOptions (options);
}

void MainComponent::showChordText()
{
    auto text = lynx::utf8text::toJuce (chordReadout.text());
    if (chordReadout.lastWasNovelty())
        text = tr (text);
    chordPanel.setText (text);

    if (chordShowNearHint)
    {
        // as FL: it follows the panel, leaves with "---", and with a display delay stays that long at most (15 s at most)
        const auto chord = chordReadout.text() != chordread::noChord && text.isNotEmpty();
        chordNearHint.setText (text);
        const auto width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body, true).withHeight (17.0f), text)) + 8;
        chordNearHint.setBounds (hintBar.getX() + 8, hintBar.getBottom() + 2, width, 24);
        chordNearHint.setVisible (chord);
        if (chord)
        {
            chordNearHint.toFront (false);
            chordNearHintUntil = juce::Time::getMillisecondCounter() + juce::jmin<std::uint32_t> (15000, chordReadout.getDelayMs());
        }
    }
}

void MainComponent::updateChordPanel()
{
    if (! chordPanel.isVisible() && ! chordShowNearHint)
        return;

    const auto now = juce::Time::getMillisecondCounter();
    auto changed = false;
    for (int channel = 0; channel < chordread::channels; ++channel)
    {
        const auto bits = engine.heldInputKeyBits (channel);
        auto& before = chordHeld[(std::size_t) channel];
        if (bits == before)
            continue;
        if (! changed)
            refreshChordOptions();
        changed = true;
        // what ended first: a chord changed between two ticks reads as the new chord, not as both
        for (const auto on : { false, true })
            for (int word = 0; word < 2; ++word)
            {
                auto diff = (on ? bits[(std::size_t) word] & ~before[(std::size_t) word] : before[(std::size_t) word] & ~bits[(std::size_t) word]);
                for (int b = 0; diff != 0; ++b, diff >>= 1)
                    if ((diff & 1u) != 0)
                        chordReadout.note (channel, word * 64 + b, on, now);
            }
        before = bits;
    }
    if (chordReadout.tick (now))
        changed = true;
    if (changed)
        showChordText();
    if (chordNearHint.isVisible() && chordReadout.getDelayMs() > 0 && (int) (now - chordNearHintUntil) > 0)
        chordNearHint.setVisible (false);
}

void MainComponent::showChordPanelMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("Chord style"));
    const auto roman = chordReadout.getOptions().roman;
    auto setRoman = [this] (bool on) {
        auto o = chordReadout.getOptions();
        o.roman = on;
        chordReadout.setOptions (o);
        saveUiSettings();
    };
    menu.addItem (tr ("Standard"), true, ! roman, [setRoman] { setRoman (false); });
    menu.addItem (tr ("Roman"), true, roman, [setRoman] { setRoman (true); });
    menu.addSectionHeader (tr ("Display delay for played chords"));
    const auto delay = chordReadout.getDelayMs();
    auto delayItem = [&] (const juce::String& name, std::uint32_t seconds) {
        menu.addItem (name, true, delay == seconds * 1000u, [this, seconds] {
            chordReadout.setDelayMs (seconds * 1000u);
            saveUiSettings();
        });
    };
    delayItem (tr ("None"), 0);
    delayItem (tr ("1 second"), 1);
    delayItem (tr ("3 seconds"), 3);
    delayItem (tr ("5 seconds"), 5);
    delayItem (tr ("Show forever"), chordread::foreverSeconds);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chordPanel));
}

namespace
{
// "A minor", "C# Dorian": the root and the short scale name (round 184a S11)
juce::String keyLabel (const projectkey::Key& key)
{
    return juce::String (projectkey::rootName (key.root)) + " " + tr (juce::String (projectkey::shortScaleName (key.flScale)));
}

// round 190oo (O-5): the mode chooser's name ("Major", "Minor", "Dorian"; FL's own name for the rest)
juce::String scaleModeLabel (int flScale)
{
    const auto name = tr (juce::String (projectkey::shortScaleName (flScale)));
    return name.substring (0, 1).toUpperCase() + name.substring (1);
}
} // namespace

void MainComponent::refreshKeyPanel()
{
    const auto key = projectkey::get (engine.getSong());
    keyPanel.setText (key ? keyLabel (*key) : juce::String());
    // round 190oo (O-5): the three-part control shows the key, or (switched off) the last one shown
    if (key)
        scaleShown = *key;
    else if (! scaleShownSet)
        scaleShown = projectkey::Key { 0, projectkey::commonFirst().front() };
    scaleShownSet = true;
    keyPanel.setScaleParts (key.has_value(), juce::String (projectkey::rootName (scaleShown.root)), scaleModeLabel (scaleShown.flScale));
}

// Round 190oo (O-5): a click on Live's scale switch turns the project key on (the root and mode shown) or off; the root
// and mode choosers pick from the Key menu's lists. Off, a choice only changes what the choosers show, as Live keeps its
// root and mode while Scale Mode is off; the switch then turns that key on.
void MainComponent::showKeyPart (int part)
{
    const auto current = projectkey::get (engine.getSong());
    if (part == (int) livescale::Part::toggle)
    {
        setProjectKey (current ? std::nullopt : std::optional<projectkey::Key> (scaleShown));
        return;
    }
    const auto choose = [this, on = current.has_value()] (projectkey::Key key) {
        scaleShown = key;
        if (on)
            setProjectKey (key);
        else
            refreshKeyPanel();
    };
    juce::PopupMenu menu;
    if (part == (int) livescale::Part::root)
    {
        for (int r = 0; r < 12; ++r)
            menu.addItem (juce::String (projectkey::rootName (r)), true, scaleShown.root == r,
                          [choose, r, scale = scaleShown.flScale] { choose (projectkey::Key { r, scale }); });
    }
    else
    {
        const auto order = projectkey::commonFirst();
        juce::PopupMenu more;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto flScale = order[i];
            auto item = [choose, flScale, root = scaleShown.root] { choose (projectkey::Key { root, flScale }); };
            if ((int) i < keyguess::commonScales)
                menu.addItem (scaleModeLabel (flScale), true, scaleShown.flScale == flScale, item);
            else
                more.addItem (juce::String (notetools::flReferenceScales()[(std::size_t) flScale].name), true, scaleShown.flScale == flScale, item);
        }
        menu.addSubMenu (tr ("More scales"), more);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyPanel));
}

void MainComponent::setLiveScaleControl (bool on)
{
    workflowextras::setExtra ("controlBar.liveScale", on); // (saves; onChanged repaints the key box)
}

void MainComponent::setProjectKey (std::optional<projectkey::Key> key)
{
    if (projectkey::get (engine.getSong()) == key)
        return;
    engine.editSong ([key] (Song& s) { projectkey::set (s, key); }); // one undo step; no note moves
    refreshKeyPanel();
    pianoRoll.repaint(); // (its scale highlight is this key)
}

// The Key menu (round 184a S11, design §3.1): the best guesses from the song's notes, the root, the scale (the common ones,
// then "More scales"), and None. Every choice writes the one stored key, FL's project scale (.flp 0xF3).
void MainComponent::showKeyMenu()
{
    makeKeyMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&keyPanel));
}

juce::PopupMenu MainComponent::makeKeyMenu()
{
    const auto current = projectkey::get (engine.getSong());
    juce::PopupMenu menu;

    menu.addSectionHeader (tr ("Guess from notes"));
    const auto guesses = keyguess::guess (engine.getSong(), 3);
    if (guesses.empty())
        menu.addItem (tr ("No notes to guess from yet"), false, false, [] {});
    for (const auto& g : guesses)
        menu.addItem (keyLabel (g.key) + "   (" + tr ("{0} of {1} notes in scale", { juce::String (g.notesInScale), juce::String (g.notes) }) + ")",
                      true, current == g.key, [this, key = g.key] { setProjectKey (key); });

    const auto root = current ? current->root : 0;
    const auto scale = current ? current->flScale : projectkey::commonFirst().front(); // (no key yet: Major)
    menu.addSectionHeader (tr ("Root"));
    juce::PopupMenu roots;
    for (int r = 0; r < 12; ++r)
        roots.addItem (juce::String (projectkey::rootName (r)), true, current && current->root == r,
                       [this, r, scale] { setProjectKey (projectkey::Key { r, scale }); });
    menu.addSubMenu (current ? juce::String (projectkey::rootName (root)) : tr ("Choose the root"), roots);

    menu.addSectionHeader (tr ("Scale"));
    const auto order = projectkey::commonFirst();
    juce::PopupMenu more;
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const auto flScale = order[i];
        const auto ticked = current && current->flScale == flScale;
        auto choose = [this, root, flScale] { setProjectKey (projectkey::Key { root, flScale }); };
        if ((int) i < keyguess::commonScales)
        {
            const auto name = tr (juce::String (projectkey::shortScaleName (flScale))); // ("minor" in "A minor"; "Minor" in the list)
            menu.addItem (name.substring (0, 1).toUpperCase() + name.substring (1), true, ticked, choose);
        }
        else // FL's own scale names (its Reference scales folder), as its Piano roll lists them
            more.addItem (juce::String (notetools::flReferenceScales()[(std::size_t) flScale].name), true, ticked, choose);
    }
    menu.addSubMenu (tr ("More scales"), more);
    menu.addSeparator();
    menu.addItem (tr ("None"), true, ! current, [this] { setProjectKey (std::nullopt); });
    if (layoutStyle == layoutstyle::Style::clipLaunch) // round 190oo (O-5, LYNX extra; also in Settings › LYNX extras)
    {
        menu.addSeparator();
        menu.addItem (tr ("Live's scale control: switch, root and mode (LYNX)"), true, livescale::shown, [this] { setLiveScaleControl (! livescale::shown); });
    }
    return menu;
}

void MainComponent::addAudioLoggerMenu (juce::PopupMenu& menu)
{
    // FL 2026's Tools › Audio logger, item for item (REA_rodada181b.md)
    auto& log = engine.getRollingLog();
    const auto on = log.isEnabled();
    auto title = tr ("Audio logger");
    if (on)
        title << " (" << tr ("memory used: {0}MB", { juce::String (juce::roundToInt ((double) log.bytesInUse() / 1048576.0)) }) << ")";
    menu.addSectionHeader (title);
    menu.addItem (tr ("Enabled"), true, on, [this, on] {
        engine.getRollingLog().setEnabled (! on);
        saveUiSettings();
    });

    juce::PopupMenu settings;
    settings.addSectionHeader (tr ("Maximum length"));
    const auto seconds = log.lengthSeconds();
    auto lengthItem = [&] (const juce::String& name, int minutes) {
        settings.addItem (name, true, seconds == minutes * 60, [this, minutes] {
            engine.getRollingLog().setLengthSeconds (minutes * 60);
            saveUiSettings();
        });
    };
    lengthItem (tr ("1 minute"), 1);
    lengthItem (tr ("2 minutes"), 2);
    lengthItem (tr ("5 minutes"), 5);
    lengthItem (tr ("10 minutes"), 10);
    settings.addSectionHeader (tr ("Recording position"));
    const auto pre = log.getPosition() == RollingAudioLog::Position::preEffects;
    auto positionItem = [&] (const juce::String& name, RollingAudioLog::Position p, bool ticked) {
        settings.addItem (name, true, ticked, [this, p] {
            engine.getRollingLog().setPosition (p);
            saveUiSettings();
        });
    };
    positionItem (tr ("Pre effects"), RollingAudioLog::Position::preEffects, pre);
    positionItem (tr ("Post effects, pre fader"), RollingAudioLog::Position::postEffects, ! pre);
    menu.addSubMenu (tr ("Settings"), settings);
    menu.addItem (tr ("Dump to audio editor"), on, false, [this] { dumpAudioLog(); });
}

void MainComponent::dumpAudioLog()
{
    auto dump = std::make_shared<RollingAudioLog::Dump>();
    if (! engine.getRollingLog().dump (*dump))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Audio logger is empty"),
                                                tr ("The audio logger doesn't contain any audio at the moment"));
        return;
    }

    const auto folder = AudioLogger::defaultFolder();
    folder.createDirectory();
    const auto target = folder.getNonexistentChildFile ("Audiolog-" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav", false);
    juce::Component::SafePointer<MainComponent> self (this);
    // (a long log takes a moment to write: not on the UI thread)
    juce::Thread::launch ([self, dump, target] {
        // (rollup 0.1.32 step 6: round 190rm's checked writer)
        juce::String why;
        const auto saved = safewrite::writeWithHandedStream (target, [&] (std::unique_ptr<juce::OutputStream>& stream) {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer { wav.createWriterFor (stream.get(), dump->rate, 2, 32, {}, 0) };
            if (writer == nullptr)
                return false;
            stream.release(); // owned by the writer now
            const float* channels[] = { dump->left.data(), dump->right.data() };
            return writer->writeFromFloatArrays (channels, 2, (int) dump->left.size());
        }, why);
        juce::MessageManager::callAsync ([self, target, saved] {
            if (self == nullptr)
                return;
            if (saved)
                openAudioEditor (self->engine, target);
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Audio logger"),
                                                        tr ("Could not create a file in {0}", { target.getParentDirectory().getFullPathName() }));
        });
    });
}

void MainComponent::readPluginDatabaseAgain()
{
    // the Plugin database folder as it is on disk now (issue #104): the Browser is built again when it changed
    // (PluginHost::onDatabaseRead, once it is read: round 192b); open menus and an open Plugin picker stay as they are (FL,
    // fl190be Q2 / Q4), the next ones show the new state
    quickpick::markPluginDatabaseChanged();
    quickpick::refreshPluginDatabase (engine, true);
}

// FL's Settings › Audio › "Auto close" (round 190bx, core/FlSettings.h): the audio device is free for other programs
// while LYNX is not in front and has no use for it; it opens again when LYNX comes back or needs it.
void MainComponent::autoCloseDevice()
{
    if (! persistent)
        return;
    auto& devices = engine.getDeviceManager();
    flsettings::DeviceUse use;
    use.foreground = juce::Process::isForegroundProcess();
    use.busy = engine.getTransport().playing.load() || engine.isRecording() || engine.isLiveRecording() || engine.isCountingIn()
               || engine.isWaitingForInput() || engine.isAudioRecordingArmed() || engine.isBouncing() || engine.isPinging();
    const auto open = devices.getCurrentAudioDevice() != nullptr;
    switch (flsettings::autoCloseAction (flsettings::options().autoCloseDevice.load(), use, open, deviceClosedByAutoClose))
    {
        case flsettings::DeviceAction::close:
            devices.closeAudioDevice();
            deviceClosedByAutoClose = true;
            break;
        case flsettings::DeviceAction::reopen:
            devices.restartLastAudioDevice();
            deviceClosedByAutoClose = false;
            break;
        case flsettings::DeviceAction::none:
            if (open)
                deviceClosedByAutoClose = false; // (opened again by something else: the Settings page, a device change)
            break;
    }
}

// Issue #468 (round 190wm): the output guard muted the device output (core/OutputGuard.h). Every effect and plugin is reset
// as FL's Stop sound does (a filter or feedback state that blew up starts clean), and a notice says what happened; the guard
// brings the sound back by itself once the signal has stayed clean for half a second.
void MainComponent::outputGuardTripped()
{
    engine.stopSound();
    ui::Notice notice;
    notice.kind = ui::Notice::Kind::problem;
    notice.id = "audio.outputGuard";
    notice.text = tr ("The output was muted: the sound turned invalid or ran away (far over 0 dBFS)");
    notice.detail = tr ("The effects and plugins were reset (Stop sound); the sound comes back once it is clean. The switch: Settings › LYNX extras › Output guard.");
    ui::notify (notice);
}

// Issue #468 (round 191m): the input loop guard held the monitoring of every device input (core/LoopGuard.h): what LYNX
// played came back on a monitored input (audio2000's case: ALSA's default input on PipeWire was the monitor of the output,
// and a new Voice / audio track starts armed), so every sound went round and grew. The notice says what to change; its
// button lets the input be heard again (the guard trips again if the loop is still there).
void MainComponent::loopGuardTripped()
{
    ui::Notice notice;
    notice.kind = ui::Notice::Kind::problem;
    notice.id = "audio.loopGuard";
    notice.text = tr ("The input is no longer heard: LYNX's own sound came back on the audio input and went round in a loop");
    notice.detail = tr ("The input is a monitor of the output, a loopback or a microphone at the speakers. Choose another input in Settings › Audio, or use headphones. The switch: Settings › LYNX extras › Input loop guard.");
    notice.actionText = tr ("Hear the input again");
    notice.action = [this] { engine.resumeInputMonitoring(); };
    notice.holdMs = 20000;
    notice.help = "audio-setup";
    ui::notify (notice);
}

// Issue #498 (round 190xm): Project info's working time runs as FL's (all the time the project is open) unless the LYNX
// extra "Working time counts only while you work" is on: then it pauses while LYNX is in the background or after 5
// minutes without input (playback and recording count as work). Checked once a second.
void MainComponent::workClockTick()
{
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (now - workClockCheckedMs < 1000.0)
        return;
    workClockCheckedMs = now;
    const auto playing = engine.getTransport().playing.load() || engine.isRecording();
    engine.setWorkClockRunning (workclock::counts (workclock::activeOnly, juce::Process::isForegroundProcess(), (now - workInput.lastMs) / 1000.0, playing));
}

void MainComponent::timerCallback()
{
    // round 192e: the Piano roll's time selection plays in a loop; with the Piano roll closed it is gone (FL): nothing on
    // screen would show why
    if (layoutStyle != layoutstyle::Style::clipLaunch && pianoRoll.timeSelectionFrom() >= 0 && ! pianoRollOpen())
        pianoRoll.setTimeSelection (-1, -1);
    // round 190zp (audit C-nativeEditorKit 59e176): the Themed plugin art moves while the song plays (or under the pointer)
    skin::setArtSongPlaying (engine.getTransport().playing.load (std::memory_order_relaxed));
    {
        // The metronome hint shows its own and the project's PDC, in the hint bar; the text is rebuilt only when they change.
        const auto& plan = engine.getPdcPlan();
        const auto setting = engine.getTransport().metronomeTrack.load (std::memory_order_relaxed);
        const auto target = setting > 0 && setting < (int) plan.outLat.size() ? setting : 0; // (as the rack targets it)
        const auto click = target < (int) plan.outLat.size() ? plan.outLat[(std::size_t) target] : 0;
        const auto total = engine.getLatencySamples();
        if (click != metronomeHintClick || total != metronomeHintProject)
        {
            metronomeHintClick = click;
            metronomeHintProject = total;
            const auto rate = engine.getTransport().sampleRate.load (std::memory_order_relaxed);
            const auto ms = [rate] (int samples) { return rate > 0.0 ? 1000.0 * (double) samples / rate : 0.0; };
            const auto base = tr ("Metronome: clicks on every beat while playing  [RMB] volume and options");
            const auto key = keyMarkup ("transport.metronome");
            auto hint = key.isEmpty() ? base : base + "  " + key;
            hint += "  " + tr ("Metronome") + ": " + juce::String (ms (click), 1) + " ms  PDC: " + juce::String (ms (total), 1) + " ms";
            ui::setHint (metronomeButton, hint, true);
        }
    }
    const auto remoteHistoryError = engine.getRemoteHistoryError();
    // (round 190np: --demo hid it. Round 190zc-W, C-demoMode 68a7c1 / UX-demoMode-D01: never hidden: the remote API can
    // save files (file.save), so the strip says it is on in a demo too; the demo videos stopped on 12-02)
    const auto showRemote = remoteui::enabled() || remoteui::active() || remoteHistoryError.isNotEmpty();
    if (next3Card != nullptr && ++onboardingTicks % 15 == 0) // (round 190np: what the Next-3 items read from the view)
        onboardingTick();
    if (onboardingOn && ++windowTipTicks % 15 == 0 && (tipInsideAnchor || windowTipsPending())) // (round 190qx: the window tips)
        windowTipTick();
    if (! pendingTip.empty() && windowTipTicks % 30 == 0) // (round 191u f1: a tip waiting for its time)
        tipTick();
    remoteControlBar.setText (remoteHistoryError.isNotEmpty() ? remoteHistoryError : tr (remoteui::status()), juce::dontSendNotification);
    if (remoteControlBar.isVisible() != showRemote)
    {
        remoteControlBar.setVisible (showRemote);
        resized();
    }
    const uitrace::Scope trace ("MainComponent timer", false);
    if (const auto dot = capturecue::shown && engine.captureReady() && ! engine.getTransport().recording.load(); dot != captureDot)
    {
        captureDot = dot; // (round 190zb sub-round a: the Capture MIDI dot on Record)
        refreshAutomationModeBadge();
    }
    smartTipTick(); // (round 190ok, D1)
    workClockTick(); // (issue #498, round 190xm)
    engine.getMeters().expirePower (juce::Time::getMillisecondCounter()); // (round 190lr: the RMS sums stop with their reader)
    engine.getMeters().expireCorrelation (juce::Time::getMillisecondCounter()); // (round 190qh: the correlation sums too)
    engine.getMeters().scope.expire (juce::Time::getMillisecondCounter()); // (round 190y1: the phase panel's tap too)
    {
        const uitrace::Scope part ("timer: toolbar displays", false);
        masterVolume.update();
        masterPitch.update();
        updateRecordQuantise();
        snapToggleButton.setToggleState (EditorGlobals::get().getGridOption() != grid::noneOption, juce::dontSendNotification);
    }
    // round 190ss (#352): the pinned actions' states (lit / greyed) after the song changed, at most every 0.8 s, only while they show
    // (round 190xm, #438: and after a tool window opened or closed: a pin of Manage shortcuts is lit while it is open)
    if (pinnedBar.isShowing() && ! toolbarLayout.pins.empty() && (engine.getPublishCount() != pinStatesStamp || toolWindowsStamp() != pinWindowsStamp))
        if (const auto now = juce::Time::getMillisecondCounterHiRes(); now - pinStatesAtMs > 800.0)
        {
            pinStatesAtMs = now;
            refreshPinStates();
        }
    if (engine.isStepEdit())
        applyStepEdit();
    if (const auto trips = engine.outputGuardTrips(); trips != outputGuardSeen) // issue #468 (round 190wm)
    {
        outputGuardSeen = trips;
        outputGuardTripped();
    }
    if (engine.loopGuardTick()) // issue #468 (round 191m): a monitored input brought the output back (core/LoopGuard.h)
        loopGuardTripped();
    revealPanelUnderDrag(); // round 190mr (DF-34)
    // LYNX command markers (issue #304, round 190sv): a "!stop" marker stopped playback where it is; the rest of Stop (back
    // to where Play started) is done here. A "!metronome" marker switched the click: the button follows
    if (const auto stops = engine.getTransport().markerStops.load(); stops != markerStopsSeen)
    {
        markerStopsSeen = stops;
        if (! engine.getTransport().playing.load() && ! transportPaused)
        {
            // (as the first Stop while playing: back to the seek mark or where Play started; the audio thread already stopped)
            const auto back = stopReturn (false, false);
            engine.stop();
            browser.stopPreview();
            if (back > 0)
                engine.seek ((double) back);
            else
                engine.rewind();
            playStartTicks = (double) back;
        }
    }
    if (const auto clicks = engine.getTransport().markerMetronome.load(); clicks != markerMetronomeSeen)
    {
        markerMetronomeSeen = clicks;
        metronomeButton.setToggleState (engine.getTransport().metronome.load(), juce::dontSendNotification);
    }

    if (engine.isModified() != lastModified)
    {
        const uitrace::Scope part ("timer: title", false);
        lastModified = engine.isModified();
        updateTitle();
    }

    // the Browser's "Project folder" follows the project's file (.lynx, or the .flp it was imported from)
    const uitrace::Scope partFolders ("timer: project folder / recording target", false);
    browser.setProjectFile (currentFile != juce::File() ? currentFile : importedFlpFile);
    // and so does where audio is recorded ("<project folder>/Audio/Recorded", FL-like take names)
    engine.setRecordingTarget (recordingFolderFor (currentFile != juce::File() ? currentFile : importedFlpFile),
                               projectName.isNotEmpty() ? juce::File::createLegalFileName (projectName) : juce::String());

    // a backup copy every few minutes (Settings › General) when there are changes
    // (not in the middle of a recording: FL also postpones the timed backup until the transport is free; round 177d:
    // with "Wait with backups..." on, also while playing and for a few seconds after MIDI input, so writing the plugin
    // states never stutters the sound, up to the longest wait set there)
    if (const auto midi = engine.getMidiPlayed(); midi != backupMidiSeen)
    {
        backupMidiSeen = midi;
        backupMidiMs = juce::Time::getMillisecondCounterHiRes();
    }
    const auto backupDueTicks = 30 * 60 * autosaveMinutes;
    if (! engine.heldForExport() && takeBackupAfterSetUp()) // (round 192a: the last one has a plugin's settings from before)
        autosaveTicks = juce::jmax (autosaveTicks, backupDueTicks);
    if (autosaveMinutes > 0 && ++autosaveTicks >= backupDueTicks
        && prefs::backupMayRun (engine.isRecording(), engine.getTransport().playing.load(),
                                juce::Time::getMillisecondCounterHiRes() - backupMidiMs, backupWaitsForQuiet,
                                autosaveTicks * 1000.0 / 30.0, backupLongestWaitMinutes * 60000.0))
    {
        autosaveTicks = 0;

        if (engine.isModified())
            autosave();
    }
    updateSaveReminder();

    if (const auto scan = engine.getPluginHost().backgroundScan(); scan.finished != scansSeen)
    {
        scansSeen = scan.finished;
        if (std::exchange (fastScanFromMenu191k(), false))
        {
            // round 191k-B (191h D3): FL's box at the end of Add › Refresh plugin list (fast scan) ("Fast scan completed|The
            // plugins found in standard and custom search folders have been added to the Browser in |Plugin database\Installed|.
            // Plugins have not been verified as working or categorized.", FLEngine); the Browser lists them at once
            browser.pluginDatabaseChanged();
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Fast scan completed"),
                                                    tr ("The plugins found in the plugin folders have been added to the Browser in Plugin database > Installed. "
                                                        "Plugins have not been verified as working or categorized."),
                                                    {}, this);
        }
        else
            ui::postHint ({ scan.found == 1 ? tr ("Plugin scan finished: 1 new plugin.")
                                            : tr ("Plugin scan finished: {0} new plugins.", { juce::String (scan.found) }), {}, false, false },
                          6000);
    }

    // round 190gg (B4, Linux / macOS): a hosted plugin's own thread faulted; that thread was parked, and every instance
    // of the plugin is switched off now (counted as crashes: the prompt below)
    switchOffPluginsOfThreadFaults();

    // a hosted plugin crashed inside a call: it was switched off (bypassed / silent) and LYNX kept running
    if (const auto crashes = pluginCrashCount(); crashes != pluginCrashesSeen)
    {
        pluginCrashesSeen = crashes;
        juce::StringArray names, lines;
        for (const auto& c : pluginCrashes())
        {
            const auto name = lynx::utf8text::toJuce (c.plugin);
            names.addIfNotAlreadyThere (name);
            lines.add (juce::Time::getCurrentTime().toISO8601 (true) + "  " + name + "  " + crashguard::describe (c.code) + " 0x"
                       + juce::String::toHexString ((juce::int64) c.code));
        }
        PluginHost::settingsFolder().getChildFile ("plugin-crashes.log").appendText (lines[lines.size() - 1] + "\n");
        for (const auto& n : names) // round 190wx (C11): from its next load on, in a process of its own (the LYNX extra)
            rememberPluginCrash (n);
        // round 190ao: "Reload" starts it again without reopening the project (only on request: a plugin that crashes
        // again shows this again)
        const auto crashedName = names[names.size() - 1];
        // round 190dt: it crashed on its saved settings (it was left out as the project opened): the same settings would
        // crash it again, so no Reload; the project keeps them for the save
        const auto all = pluginCrashes();
        const auto onLoad = ! all.empty() && all.back().onLoad;
        // round 190gg (B1): Reload, or from now on in a process of its own, where its next crash cannot reach LYNX
        const auto prompt = PluginWindows::crashPrompt (crashedName, onLoad);
        auto options = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon).withTitle (prompt.title).withMessage (prompt.message);
        for (const auto& button : prompt.buttons)
            options = options.withButton (button);
        juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<MainComponent> (this), crashedName, prompt] (int result) {
            // (JUCE: the first button is 1, the last one 0)
            if (safe == nullptr || result == 0)
                return;
            if (result == 1 && prompt.reload)
                safe->reloadCrashedPlugins (crashedName);
            else if (prompt.separate && result == (prompt.reload ? 2 : 1))
                PluginWindows::alwaysRunSeparately (safe->engine, crashedName);
        });
    }

    // round 191p: a separate-process plugin did not give its settings in time (a backup, an export, a copy...): said once,
    // never a dialog. A save says it itself (tellStatesNotSaved).
    if (const auto notices = pluginStateNotices(); notices != stateNoticesSeen)
    {
        stateNoticesSeen = notices;
        if (const auto names = pluginStatesNotRead (false); ! names.isEmpty())
        {
            ui::Notice n;
            n.kind = ui::Notice::Kind::problem;
            n.id = "plugin.stateNotRead";
            n.text = tr ("No answer in time from: {0}", { names.joinIntoString (", ") });
            n.detail = tr ("LYNX SHARE used the last settings it knew. Save the project again in a moment.");
            n.holdMs = 60000;
            ui::notify (std::move (n));
        }
    }

    // round 192a: a plugin whose save gave nothing: the project keeps the settings known before. Said once per plugin, however
    // often the project is saved: some plugins never manage it
    if (const auto notices = pluginStateKeptNotices(); notices != stateKeptSeen)
    {
        stateKeptSeen = notices;
        if (const auto names = takePluginStatesKept(); ! names.isEmpty())
        {
            ui::Notice n;
            n.kind = ui::Notice::Kind::problem;
            n.id = "plugin.stateKept";
            n.text = tr ("Could not read the settings of: {0}", { names.joinIntoString (", ") });
            n.detail = tr ("LYNX SHARE used the last settings it knew. Save the project again in a moment.");
            n.holdMs = 60000;
            ui::notify (std::move (n));
        }
    }

    // round 176a: a plugin in a separate process (Make bridged, or a 32-bit plugin in the 32-bit bridge) crashed or hung:
    // only that process went; the plugin is muted. Round 174a's prompt, logged like the other plugin crashes.
    if (const auto deaths = pluginSandboxDeathCount(); deaths != sandboxDeathsSeen && ! bringBackCutOffPlugins (deaths))
    {
        const auto fresh = juce::jmax (1, deaths - sandboxDeathsSeen);
        sandboxDeathsSeen = deaths;
        const auto all = pluginSandboxDeaths();
        if (! all.empty())
        {
            const auto& d = all.back();
            // round 190jg: a group's process (per vendor / all plugins together) took the other plugins in it along
            juce::StringArray withIt;
            int instances = 1; // round 190zo: a crash-prone plugin's instances share one process (per plugin type)
            for (int i = juce::jmax (0, (int) all.size() - fresh); i + 1 < (int) all.size(); ++i)
                if (! d.alone && all[(std::size_t) i].group == d.group && all[(std::size_t) i].plugin != d.plugin)
                    withIt.addIfNotAlreadyThere (all[(std::size_t) i].plugin);
                else if (! d.alone && all[(std::size_t) i].group == d.group)
                    ++instances;
            PluginHost::settingsFolder().getChildFile ("plugin-crashes.log").appendText (
                juce::Time::getCurrentTime().toISO8601 (true) + "  " + d.plugin + "  " + (d.cutOff ? "connection lost" : d.crashed ? "crashed" : "stopped responding")
                + (d.bits32 ? " (32-bit bridge)" : d.group.isNotEmpty() ? " (process group " + d.group + ")" : " (separate process)")
                + (withIt.isEmpty() ? juce::String() : ", with " + withIt.joinIntoString (", ")) + "\n");
            if (! d.cutOff) // (round 192a: nothing is wrong with that one)
                rememberPluginCrash (d.plugin); // (round 190wx: kept in a process of its own from now on)
            announceSeparateProcessCrash (d.plugin, d.crashed && ! d.cutOff, d.bits32, withIt, instances);
        }
    }

    // issue #32 (round 174a): a plugin's own editor window faulted; LYNX closed that editor and kept running
    if (const auto crashes = PluginWindows::editorCrashCount(); crashes != editorCrashesSeen)
    {
        editorCrashesSeen = crashes;
        const auto all = PluginWindows::editorCrashes();
        if (! all.empty())
            rememberPluginCrash (all.back().plugin); // (round 190wx)
        if (! all.empty())
            announceEditorCrash (all.back().plugin);
    }

    autoCloseDevice();

    // back from another app (the file manager, perhaps: issue #104): the Plugin database folder is read again
    if (const auto foreground = juce::Process::isForegroundProcess(); foreground != wasForeground)
    {
        wasForeground = foreground;
        if (foreground && persistent)
            readPluginDatabaseAgain();
    }

    // issue #541 (round 191ab): LYNX left the front (Alt+Tab, Cmd+Tab, a click in another app): its transient popups close
    // once, as its menus do (JUCE fix 610); nothing comes back when LYNX is in front again. Only in a window that saw LYNX
    // in front (as fix 610's menus): one made while another app is in front (a test on a CI runner) closes nothing.
    {
        const auto left = appLeftFront(); // (every tick: it keeps the shared state)
        if (appInFront())
        {
            popupsFrontSeen = true;
            popupsClosedForLeave = false;
        }
        else if (left && popupsFrontSeen && ! popupsClosedForLeave)
        {
            popupsClosedForLeave = true;
            closeTransientPopupsForAppChange();
        }
    }

    auto& transport = engine.getTransport();

    // (round 190yb: Performance mode's launches too: they were only looked at with a note held, and stayed launched
    // when LYNX went to the background)
    if (! heldKeys.empty() || ! typingLaunches.empty())
    {
        if (! juce::Process::isForegroundProcess()) // switched to another app with keys down: no key-up will come
        {
            heldKeys.releaseAll();
            releaseTypingLaunches (true);
        }
        else // keys released while another window (a detached panel, a dialog) had the focus
            keyStateChanged (false);
    }

    updateHeldHint(); // (issue #296: nothing unless its shortcut is held)

    // hint bar: a gesture's own posted hint, else the control under the mouse (while it is dragged, the
    // control that was pressed, at the point it was pressed, so its value updates live); MIDI learn and
    // recording states first
    if (! hintsFrozen)
    {
        const uitrace::Scope part ("timer: hint", false);
        ui::Hint hint;
        bool live = false;
        juce::Component* hovered = nullptr;
        std::optional<juce::Point<float>> mouseAt; // (round 190qk: read once a tick, the hover value pill reuses it)

        // round 190rx: whether a MIDI input was open when the learn started (looked up once, not on every tick)
        static bool learnSeen = false, learnWithoutInput = false;
        if (engine.isLearningMidi() != learnSeen)
        {
            learnSeen = engine.isLearningMidi();
            learnWithoutInput = learnSeen && engine.getActiveMidiInputs().isEmpty();
        }
        if (engine.isLearningMidi())
        {
            // round 190rx: how to get out, and why nothing happens when no MIDI input is open
            hint.text = tr ("Move a knob/fader on the MIDI controller to link it to the parameter... (Esc cancels)");
            if (learnWithoutInput)
            {
                hint.text = tr ("No MIDI input is open.") + " " + hint.text;
                hint.mark = ui::Hint::Mark::warning;
            }
        }
        else if (engine.isWaitingForInput() || engine.isCountingIn() || engine.isLinkWaiting())
        {
            hint.text = idleHint();
            if (engine.isWaitingForInput()) // (round 190oa, DF-45: FL's red "!" beside "Waiting for input...")
                hint.mark = ui::Hint::Mark::warning;
        }
        else if (auto posted = ui::postedHint())
        {
            hint = *posted;
            live = true;
        }
        else if (isShowing())
        {
            const auto source = juce::Desktop::getInstance().getMainMouseSource();

            mouseAt = source.getScreenPosition();
            if (auto* under = source.getComponentUnderMouse(); under == &hintBar)
                hint = hintBar.hintToKeep(); // (round 190kn: the hint stays while the pointer is on the bar, for its copy menu;
                                             // issue #296, round 190ri: a cut hint of the last seconds comes back, whole in the bubble)
            else if (under != nullptr)
            {
                live = source.isDragging();
                const auto at = live ? source.getLastMouseDownPosition() : *mouseAt;
                hint = ui::hintFor (under, under->getLocalPoint (nullptr, at).roundToInt());
                hovered = under;
            }
        }

        if (hint.isEmpty())
        {
            hint.text = idleHint();
            live = false;
        }

        hintBar.setHint (hint, live && hint.value.isNotEmpty());
        if (auto* panel = static_cast<ui::ExtendedHintPanel*> (extendedHint.get())) // round 190mr (DF-49)
            panel->setHint (hintBar.getHint(), live && hint.value.isNotEmpty());
        if (detailView != nullptr && detailView->isShowing()) // (round 190jn: Live's Info View; repaints only on a change)
            detailView->setInfoHint (hint);
        if (hoverValues)
            updateHoverValue (hovered, hint, live, mouseAt);
        if (++tweakTicks >= 3) // 10 times a second
        {
            tweakTicks = 0;
            refreshTweakReadout();
        }
    }

    // Ableton Link (round 190gl): the toggle's peers, the tempo the session plays, and Start Stop Sync from a peer
    // (Play / Stop pressed as the user would)
    linkToggle.update();
    if (toolbarLook != toolbarlayout::Look::fl)
        updateLookFields(); // (round 190iv: the Simple / Clip-launch toolbar's own fields; each repaints only on a change)
    updateUndoRedoEnabled();
    tempoDisplay.follow(); // (round 191p: the tempo that plays, with a tempo clip or tempo events)
    if (const auto linkTempo = engine.getLink().isEnabled() ? engine.getLink().sessionTempo() : 0.0; linkTempo != shownLinkTempo)
    {
        shownLinkTempo = linkTempo;
        tempoDisplay.repaint();
    }
    if (engine.getLink().takeRemoteStart() && ! transport.playing.load() && ! engine.isLinkWaiting() && ! engine.isCountingIn())
        playStop();
    if (engine.getLink().takeRemoteStop() && (transport.playing.load() || engine.isLinkWaiting()))
        playStop();
    // round 190yw (ledger F-abletonLink): Link on and no other Link app seen for 20 s: the network or a firewall (UDP 20808)
    if (linkAlone.update (engine.getLink().isEnabled(), engine.getLink().peers(), juce::Time::getMillisecondCounterHiRes() / 1000.0))
        ui::postNotice ({ tr ("Ableton Link: no other Link app found yet. The other app must be on the same network, and a firewall may be blocking Link (UDP port 20808): allow LYNX SHARE on private networks."), {} }, 12000);

    // round 192a (#572, Linux): the audio threads worked up to the system's limit and run at normal priority for a while
    if (lynx::rt::takeOverload())
        ui::postNotice ({ tr ("Playback was overloaded. The sound may break up, but LYNX SHARE keeps going. A larger buffer or fewer plugins help."), {} }, 12000);

    // (lit while the start waits for Link; FL shows its Pause glyph through the count-in too, live check 190iw Q7)
    const auto playing = transport.playing.load() || engine.isLinkWaiting() || (engine.isCountingIn() && layoutStyle == layoutstyle::Style::pattern);
    playButton.setToggleState (playing, juce::dontSendNotification);
    updateTransportStates (playing);
    updateLiveNoteHint();
    if (simpleWorkflow != nullptr && layoutStyle == layoutstyle::Style::simple) // round 190ih: the dock's input level
        simpleWorkflow->tick();

    updateChordPanel();

    // CPU / memory / polyphony, a few times a second
    if (++meterTicks >= toolbar::PerformanceMeter::refreshTicks() && perfMeter.isVisible() && ! hintsFrozen)
    {
        checkLatencyOffer(); // (round 190xd: a new audio device pair's latency ping offer)
        const uitrace::Scope part ("timer: performance meter", false);
        meterTicks = 0;
        // round 190oa (DF-29, owner decision F5; REA 190oa R1): FL's voices being mixed — every channel's sounding and
        // still-releasing voices (the renderer's count: song, keyboard, MIDI, audio clips) and the automation clips playing
        const auto notes = engine.voicesSounding() + (playing ? songstats::automationClipsAt (engine.getSong(), transport.positionTicks.load()) : 0);
        if (toolbar::PerformanceMeter::secondView == toolbar::PerformanceMeter::framesPerSecond) // round 190ld: View FPS
            perfMeter.setFramesPerSecond (ui::FrameTicker::uiFrameRate());
        perfMeter.setValues (engine.getDeviceManager().getCpuUsage(), toolbar::PerformanceMeter::processTreeMemoryBytes(), notes); // (190yf: + child processes)
        if (const auto* split = engine.renderAheadStats()) // (round 190of, P24: the live part / rendered ahead)
            perfMeter.setSplit (split->liveNs.load (std::memory_order_relaxed), split->aheadNs.load (std::memory_order_relaxed),
                                split->audioNs.load (std::memory_order_relaxed));
        const auto rt = engine.getRtStats().snapshot();
        juce::StringArray heaviest;
        for (const auto& u : engine.getHeaviestUnits())
            if (heaviest.size() < 3 && u.load >= 0.01)
                heaviest.add (u.name + " " + juce::String (juce::roundToInt (u.load * 100.0)) + "%");
        auto* device = engine.getDeviceManager().getCurrentAudioDevice();
        perfMeter.setDeviceBuffer (device != nullptr ? device->getCurrentBufferSizeSamples() : 0, device != nullptr ? device->getCurrentSampleRate() : 0.0);
        perfMeter.setRealtime (rt.overBudget, rt.lateCalls, engine.getRtStats().takeWindowMaxLoad(), heaviest,
                               device != nullptr ? device->getXRunCount() : -1);
        perfMeter.setDropouts (describeDropouts (engine)); // (round 190gg: how many, when, why)
        // dropouts on Windows shared mode: suggest the interface's ASIO driver (round 160), worked out once per device type
        if (device != nullptr && (rt.overBudget > 0 || rt.lateCalls > 0) && device->getTypeName() != driverTipType)
        {
            driverTipType = device->getTypeName();
            std::vector<std::string> asio;
            for (auto* type : engine.getDeviceManager().getAvailableDeviceTypes())
                if (type->getTypeName() == "ASIO")
                    for (const auto& name : type->getDeviceNames())
                        asio.push_back (name.toStdString());
            perfMeter.setDriverTip (lynx::utf8text::toJuce (prefs::suggestedAsioDriver (driverTipType.toStdString(), asio)));
        }
        // Linux: the first dropouts without real-time priority explain how to get it, once per installation (round 161)
        if (device != nullptr && ! realtimeHintChecked && (rt.overBudget > 0 || device->getXRunCount() > 0)
            && lynx::rt::status() == lynx::rt::Status::denied)
        {
            realtimeHintChecked = true;
            if (lynx::rt::shouldShowHint (PluginHost::settingsFolder().getChildFile ("realtime-hint-shown")))
                juce::AlertWindow::showMessageBoxAsync (
                    juce::MessageBoxIconType::InfoIcon, tr ("Real-time priority"),
                    tr ("The sound broke up, and Linux runs LYNX SHARE's audio thread at normal priority. Real-time priority makes dropouts much rarer:\n\n"
                        "- install rtkit (package \"rtkit\"; most desktops already have it), or\n"
                        "- add yourself to the \"audio\" group with an rtprio limit in /etc/security/limits.d (as for JACK),\n\n"
                        "then log out and in again. LYNX SHARE never needs root. Options > Audio settings shows the current state."));
        }
    }

    if (++midiInputTicks % 30 == 1) // the open MIDI inputs, once a second
        midiLightInputs = engine.getActiveMidiInputs();
    midiLight.update (engine.getMidiActivity(), midiLightInputs, engine.getMidiProjectLinked(), engine.getMidiGlobalLinked());
    // FL's MIDI Sync light (round 190ld): with master sync sent, a blink on each beat, blue on each bar's first
    if (engine.getMidiSync().sending() && transport.playing.load())
    {
        const auto& song = engine.getSong();
        const auto beatTicks = juce::jmax<std::int64_t> (1, song.beatTicks());
        const auto beat = (std::int64_t) std::floor (transport.positionTicks.load() / (double) beatTicks);
        if (beat != syncLightBeat)
        {
            if (syncLightBeat != std::numeric_limits<std::int64_t>::min())
                midiLight.beat (beat % juce::jmax (1, (int) (song.barTicks() / beatTicks)) == 0);
            syncLightBeat = beat;
        }
    }
    else
        syncLightBeat = std::numeric_limits<std::int64_t>::min();

    // If a closed dialog left the main window without a focused component, take it back so the PC keyboard
    // keeps playing. Only while the main window itself is the active one: another LYNX window (Audio editor,
    // Quick-add palette, a plugin's editor, a detached panel) keeps its focus (issue #4: grabbing it here, 30
    // times a second, pulled the main window to the front and closed the plugins' drop-down menus).
    if (shouldReclaimKeyboardFocus())
        grabKeyboardFocus();
}

juce::String MainComponent::swingSilentReason (const Song& song)
{
    if (song.swing <= 0.0f)
        return {};
    auto best = SwingReach::noNotes;
    for (int p = 0; p < (int) song.patterns.size() && best != SwingReach::moves; ++p)
    {
        const auto reach = swingReach (song, p);
        const auto rank = [] (SwingReach r) { return r == SwingReach::moves ? 3 : r == SwingReach::swingMixZero ? 2 : r == SwingReach::noOffbeatSixteenths ? 1 : 0; };
        if (rank (reach) > rank (best))
            best = reach;
    }
    // (integration 190yx: both texts name FL's 1/16 grid; with "Swing on 8th notes" on, swingReach asks the eighths' grid
    // and no hint is given rather than a wrong one)
    if (song.swingEighths)
        return {};
    if (best == SwingReach::noOffbeatSixteenths)
        return tr ("Swing moves only the notes on the off-beat 1/16 steps (steps 2, 4, 6...). These notes are all on eighths and beats.");
    if (best == SwingReach::swingMixZero)
        return tr ("The channels with notes on the off-beat 1/16 steps have Swing mix at 0 % (channel settings, Misc tab).");
    return {};
}

bool MainComponent::shouldReclaimKeyboardFocus()
{
    if (hasKeyboardFocus (true))
        return false;
    // (round 192b) text is typed in a part of the window beside this view (FL's in-place type-in box: a slot's "Plugin name",
    // "Transpose..."), or in a panel docked as a native window of its own (on Linux the main window counts as focused when one
    // of those is): the keys stay there. Taken back, the box saw a click elsewhere and closed by itself within a tick.
    // Only for text: a button beside this view gives the keys back, so that Space plays.
    if (auto* focused = juce::Component::getCurrentlyFocusedComponent(); dynamic_cast<juce::TextInputTarget*> (focused) != nullptr && focused->isShowing())
        if (auto* top = focused->getTopLevelComponent(); top != this && (top == getTopLevelComponent() || nativechild::isAttached (*top)))
            return false;
    auto* peer = getPeer();
    return isShowing() && peer != nullptr && peer->isFocused() && juce::Process::isForegroundProcess()
           && juce::Component::getCurrentlyModalComponent() == nullptr && ! workspace.isDetachedWindowActive();
}

void MainComponent::updateTitle()
{
    repaint (titleArea); // the project name in the toolbar
    // round 190pj (issue #241, owner decision 1): JSFX scripts may read files in the open project's folder
    jsfx::setProjectFolder (currentFile != juce::File() ? currentFile.getParentDirectory() : juce::File());
    // issue #232 stage 2 (round 190nz): what the other windows' Window menu and a pasted copy call this project
    windowclip::setProjectName (projectName);
    windows::update ([this] (windows::Entry& e) {
        e.project = projectName;
        e.file = currentFile != juce::File() ? currentFile.getFullPathName() : juce::String(); // (round 190yw, J-multiWindow)
    });
    repaint (simpleNameArea); // (round 190oo, O-4: the Simple top bar's centred name)
    if (! engine.isModified()) // what is on disk now: the reference for "unused recordings" after a Discard
        savedSamples = safety::referencedSamples (engine.getSong());

    if (auto* window = getTopLevelComponent())
    {
        // a live session's state (round 169j): LIVE, or what it is waiting for
        juce::String liveState;
        if (live != nullptr && live->isActive())
        {
            using S = LiveSessionManager::State;
            const auto st = live->getState();
            liveState = " [" + (st == S::live ? tr ("LIVE") : st == S::reconnecting ? tr ("Reconnecting...") : st == S::waitingHost ? tr ("Waiting for the host...") : tr ("Connecting...")) + "]";
        }
        // round 190ap: opened without third-party plugins, while some are still off
        const auto pluginsOff = engine.pluginsOff() ? " " + tr ("(third-party plugins off)") : juce::String();
        // round 190xr (audit I-offline): offline mode is visible (Settings › General, LYNX_OFFLINE or --offline)
        const auto offlineTag = offline::enabled() ? " " + tr ("(offline)") : juce::String();
        window->setName ((engine.isModified() ? "* " : "")
                         + lynx::utf8text::toJuce (windowtitle::compose (projectName.toStdString(), // (issue #566: the version, a LYNX extra)
                                                                         juce::JUCEApplicationBase::getInstance() != nullptr
                                                                             ? juce::JUCEApplicationBase::getInstance()->getApplicationVersion().toStdString()
                                                                             : std::string(),
                                                                         windowtitle::versionShown))
                         + importedSuffix + pluginsOff
                         + offlineTag + liveState);
    }
}

std::unique_ptr<juce::AlertWindow> MainComponent::makeConfirmDiscardWindow()
{
    // round 190jp (design190ia FW-17, FL's confirm): "Save changes to <file>?" with the name in the highlight colour, the
    // default button in the accent, an underlined letter on each button (S / D / C), FL's Y / N for Save / Discard
    const auto name = currentFile.existsAsFile() ? currentFile.getFileName() : projectName.isNotEmpty() ? projectName : tr ("Untitled");
    auto window = std::make_unique<ui::dialog::Dialog> (tr ("Confirm"), 400, juce::MessageBoxIconType::QuestionIcon);
    window->setSentence (ui::dialog::sentence (tr ("Save changes to {0}?"), name, theme::font (theme::type::title)));
    window->addDialogButton (tr ("Save"), 1, true, false, "y");
    window->addDialogButton (tr ("Discard"), 2, false, false, "n");
    window->addDialogButton (tr ("Cancel"), 0, false, true);
    return window;
}

void MainComponent::confirmDiscard (std::function<void()> then)
{
    rememberProjectView(); // (round 190zc: before a new project, an open or a quit replaces the view)
    finishPendingSave(); // (round 190sp: a quit or another project waits for the file being written; a failed write asks)
    // Issue #408 (round 190vl, yannikthegenius: a crash after the toolbar's Open project asked to save): the question is
    // asynchronous, and its answer (and the save, and the recordings question after it) ran on a raw `this`, as did most
    // `then`s (open, new, a template...). Everything after the question now goes through a SafePointer and `then` runs only
    // while this window exists; a second request while the question is open does not stack a second question (whose answer
    // would replace the file chooser the first one opened): it takes the first one's place, and the one question answers it.
    const juce::Component::SafePointer<MainComponent> safe (this);
    std::function<void()> guarded = [safe, then = std::move (then)] {
        if (safe != nullptr && then != nullptr)
            then();
    };
    if (! engine.isModified())
    {
        offerToDeleteUnusedRecordings (true, std::move (guarded));
        return;
    }
    afterDiscardQuestion = std::move (guarded);
    // (round 191c, integration 6's item 5: any question still open answers the request, also one that is not the foremost
    // modal (a popup above it); only the foremost one did, so a second question window could be made and answered after
    // the first had taken the request. A question already answered is no longer in the modal stack.)
    if (discardQuestion != nullptr && discardQuestion->isCurrentlyModal (false))
    {
        discardQuestion->toFront (true);
        return;
    }

    auto* window = makeConfirmDiscardWindow().release();
    discardQuestion = window;
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int result) {
                                 if (safe == nullptr)
                                     return;
                                 auto go = std::exchange (safe->afterDiscardQuestion, nullptr);
                                 // (integration 190zw, monkey seed 3212: a second question window (made while the first was not
                                 // the current modal, a popup above it) answered after the first had taken the request: nothing
                                 // is left to run, and the recordings question then called an empty `then`, std::bad_function_call)
                                 if (go == nullptr)
                                     return;
                                 // Issue #506 (round 190yr): the answer ran inside JUCE's modal callback, before the question's
                                 // window was deleted, so File › Open's dialog (and Save as's) was launched while the question
                                 // still was the active window: on Windows the system dialog then opened behind the main
                                 // window and Discard seemed to only close the question. What follows the answer now runs
                                 // once the question is gone and the main window is in front again.
                                 if (result == 1 || result == 2)
                                     juce::MessageManager::callAsync ([safe, go, result] {
                                         if (safe == nullptr)
                                             return;
                                         if (auto* top = safe->getTopLevelComponent(); top != nullptr && top->isShowing())
                                             top->toFront (true);
                                         if (result == 1)
                                             safe->save (false, [safe, go] { // (not after a cancelled "save as")
                                                 if (safe != nullptr)
                                                     safe->offerToDeleteUnusedRecordings (true, go);
                                             });
                                         else
                                             safe->offerToDeleteUnusedRecordings (false, go);
                                     });
                             }),
                             true);
}

juce::File MainComponent::recordingFolderFor (const juce::File& projectFile) const
{
    // FL records into the project data folder's "Audio\Recorded" (REA round 134); LYNX's data folder is the folder of
    // the project file. Unsaved projects record into the global recordings folder.
    // Round 191s: a folder picked after the system refused the usual one, for the rest of the session
    if (recordingFolderOverride.isDirectory())
        return recordingFolderOverride;
    return projectFile == juce::File() ? AudioEngine::defaultRecordingFolder()
                                       : projectFile.getParentDirectory().getChildFile (safety::recordedSubfolder);
}

bool MainComponent::explainRecordingFailure (const AudioEngine::RecordingNotice& notice)
{
    if (notice.issue != AudioEngine::InputIssue::failed || notice.file == juce::File() || ! writeblock::explain)
        return false;
    const auto kind = writeblocked::kindOf (notice.file, notice.osError, notice.detail);
    return writeblocked::explain (writeblocked::What::recording, notice.file, kind, [safe = juce::Component::SafePointer<MainComponent> (this)] {
        writeblocked::chooseRecordingFolder ([safe] (const juce::File& folder) {
            if (safe == nullptr)
                return;
            safe->recordingFolderOverride = folder;
            safe->engine.setRecordingTarget (folder, safe->projectName.isNotEmpty() ? juce::File::createLegalFileName (safe->projectName) : juce::String());
            ui::postHint ({ tr ("Recordings go to {0} until LYNX SHARE closes", { folder.getFullPathName() }), tr ("Record again to use it") }, 6000);
        });
    });
}

bool MainComponent::explainSaveFailure (const juce::File& file, const juce::String& error)
{
    if (! writeblock::explain || file == juce::File())
        return false;
    const auto kind = writeblocked::kindOf (file, {}, error);
    return writeblocked::explain (writeblocked::What::project, file, kind, [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->save (true);
    });
}

namespace
{
// FL's Keep / Delete question about recorded files nothing uses (FLEngine FUN_00ed1380, REA round 134)
void askKeepOrDelete (const juce::String& message, const std::vector<juce::File>& files, std::function<void (bool)> done)
{
    juce::String list;
    for (std::size_t i = 0; i < files.size() && i < 8; ++i)
        list << "\n  " << files[i].getFileName();
    if (files.size() > 8)
        list << "\n  " << tr ("...and {0} more", { juce::String ((int) files.size() - 8) });

    auto* w = new juce::AlertWindow (tr ("Unused recordings"), message + list, juce::MessageBoxIconType::QuestionIcon);
    w->addButton (tr ("Keep"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->addButton (tr ("Delete"), 1);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([done] (int result) { done (result == 1); }), true);
}

// to the recycle bin when the system has one (FL's "Delete recorded files to recycle bin")
int removeFiles (const std::vector<juce::File>& files)
{
    int removed = 0;
    for (const auto& f : files)
        removed += f.existsAsFile() && (f.moveToTrash() || f.deleteFile());
    return removed;
}
} // namespace

void MainComponent::offerToDeleteUnusedRecordings (bool keepsCurrentState, std::function<void()> then)
{
    // the takes of this session the project on disk will not use: deleted takes, undone recordings, a project closed
    // without saving (FL: "You created ... sample file(s) that are no longer used if the project isn't saved")
    std::vector<std::string> recorded;
    for (const auto& f : engine.getSessionRecordings())
        if (f.existsAsFile())
            recorded.push_back (f.getFullPathName().toStdString());
    const auto referenced = keepsCurrentState ? safety::referencedSamples (engine.getSong()) : savedSamples;
    std::vector<juce::File> unused;
    for (const auto& path : safety::unusedRecordings (recorded, referenced))
        unused.emplace_back (lynx::utf8text::toJuce (path));

    if (unused.empty() || ! askUnusedRecordings || ! persistent)
    {
        if (then != nullptr) // (integration 190zw: never an empty call)
            then();
        return;
    }

    askKeepOrDelete (unused.size() == 1 ? tr ("You recorded 1 audio file that this project will not use.")
                                        : tr ("You recorded {0} audio files that this project will not use.", { juce::String ((int) unused.size()) }),
                     unused, [safe = juce::Component::SafePointer<MainComponent> (this), unused, then] (bool remove) {
                         if (safe == nullptr)
                             return;
                         if (remove)
                             removeFiles (unused);
                         safe->engine.forgetRecordings (unused); // asked once per file
                         if (then != nullptr)
                             then();
                     });
}

void MainComponent::deleteUnusedRecordingsAndSave()
{
    // FL's Tools › Macros "Delete unused files and save project", for the files this project recorded: every take in
    // its recording folder (and this session's takes elsewhere) that no channel or clip uses
    if (currentFile == juce::File())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Delete unused recordings"),
                                                tr ("Save the project first: its recordings are kept next to it, in {0}.", { juce::String (safety::recordedSubfolder) }));
        return;
    }
    std::vector<std::string> recorded;
    const auto stem = currentFile.getFileNameWithoutExtension() + "_";
    for (const auto& f : recordingFolderFor (currentFile).findChildFiles (juce::File::findFiles, false, "*.wav"))
        if (f.getFileName().startsWithIgnoreCase (stem)) // other projects in the same folder record there too
            recorded.push_back (f.getFullPathName().toStdString());
    for (const auto& f : engine.getSessionRecordings())
        if (f.existsAsFile())
            recorded.push_back (f.getFullPathName().toStdString());
    std::vector<juce::File> unused;
    for (const auto& path : safety::unusedRecordings (recorded, safety::referencedSamples (engine.getSong())))
        unused.emplace_back (lynx::utf8text::toJuce (path));

    if (unused.empty())
    {
        save (false);
        ui::postHint ({ tr ("No unused recordings. Project saved."), {}, false, false }, 4000);
        return;
    }
    askKeepOrDelete (tr ("This project has {0} unused recording(s). Deleting them cannot be undone (they go to the recycle bin).",
                         { juce::String ((int) unused.size()) }),
                     unused, [safe = juce::Component::SafePointer<MainComponent> (this), unused] (bool remove) {
                         if (safe == nullptr)
                             return;
                         if (remove)
                         {
                             const auto n = removeFiles (unused);
                             safe->engine.forgetRecordings (unused);
                             ui::postHint ({ tr ("Deleted {0} unused recording(s).", { juce::String (n) }), {}, false, false }, 4000);
                         }
                         safe->save (false);
                     });
}

// round 191k-B (191h D4): File › Project files... (ui/ProjectFilesWindow.h): the samples the project uses (missing ones
// marked) and its recordings nothing uses, with FL's clean-up actions as this window's own items run them
void MainComponent::showProjectFiles191k()
{
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    auto gather = [safe]() -> ProjectFilesInfo {
        ProjectFilesInfo info;
        if (safe == nullptr)
            return info;
        auto& self = *safe;
        info.projectName = self.projectName;
        info.projectFile = self.currentFile;
        // (the recordings as Delete unused recordings and save looks for them: this project's takes in its recording folder,
        // and this session's)
        std::vector<std::string> recorded;
        if (self.currentFile != juce::File())
        {
            const auto stem = self.currentFile.getFileNameWithoutExtension() + "_";
            for (const auto& f : self.recordingFolderFor (self.currentFile).findChildFiles (juce::File::findFiles, false, "*.wav"))
                if (f.getFileName().startsWithIgnoreCase (stem))
                    recorded.push_back (f.getFullPathName().toStdString());
        }
        for (const auto& f : self.engine.getSessionRecordings())
            if (f.existsAsFile())
                recorded.push_back (f.getFullPathName().toStdString());
        info.entries = projectfiles::list (self.engine.getSong(), recorded,
                                           [] (const std::string& path) { return juce::File::createFileWithoutCheckingPath (lynx::utf8text::toJuce (path)).existsAsFile(); });
        return info;
    };
    ProjectFilesActions actions;
    actions.reload = gather;
    actions.missingFiles = [safe] { if (safe != nullptr) safe->showMissingFiles (false); };
    actions.purgeUnusedClips = [safe] { if (safe != nullptr) safe->playlist.runAction ("playlist.purgeUnusedAudio"); };
    actions.deleteUnusedAndSave = [safe] { if (safe != nullptr) safe->deleteUnusedRecordingsAndSave(); };
    actions.collectAndSave = [safe] { if (safe != nullptr) safe->collectAllAndSave(); };
    actions.openProjectFolder = [safe] { if (safe != nullptr) safe->openProjectFolder(); };
    showProjectFilesWindow (gather(), std::move (actions));
}

namespace
{
juce::String projectStem (const juce::String& projectName)
{
    return projectName.isNotEmpty() ? juce::File::createLegalFileName (projectName) : juce::String ("untitled");
}

// the backup folder's projects with their modification times (for rotation and "revert to last backup")
std::vector<safety::BackupFile> backupFiles (const juce::File& folder)
{
    std::vector<safety::BackupFile> files;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + ProjectFile::extension))
        files.push_back ({ f.getFileNameWithoutExtension().toStdString(), f.getLastModificationTime().toMilliseconds() });
    return files;
}

// A backup's name while its file is not there yet (rollup 0.1.36). Two guards: a lock for other LYNX windows, and a list for this
// one, whose threads JUCE's lock does not tell apart on Linux and macOS (fcntl: the locks belong to the process, a second one
// always succeeds and gives the first one up when it goes). Nothing here waits.
class HeldBackupName
{
public:
    HeldBackupName() = default;
    ~HeldBackupName() { release(); }
    HeldBackupName (const HeldBackupName&) = delete;
    HeldBackupName& operator= (const HeldBackupName&) = delete;

    enum class Take { taken, inUseHere, noLock };
    Take take (const juce::File& file, const juce::String& lockName)
    {
        release();
        {
            const std::scoped_lock guard (names().mutex);
            for (const auto& [path, lockOfIt] : names().held)
                if (path == file.getFullPathName() || lockOfIt == lockName) // (the same lock: a second one would give up the first)
                    return Take::inUseHere;
            names().held.emplace_back (file.getFullPathName(), lockName);
        }
        name = lockName;
        lock = std::make_unique<juce::InterProcessLock> (lockName);
        return lock->enter (0) ? Take::taken : Take::noLock;
    }
    void release()
    {
        lock.reset(); // (the lock first: while the name is listed no other thread here opens the same one)
        if (name.isEmpty())
            return;
        const std::scoped_lock guard (names().mutex);
        std::erase_if (names().held, [this] (const auto& entry) { return entry.second == name; });
        name.clear();
    }
    static bool inUse (const juce::File& file)
    {
        const std::scoped_lock guard (names().mutex);
        return std::any_of (names().held.begin(), names().held.end(), [&file] (const auto& entry) { return entry.first == file.getFullPathName(); });
    }

private:
    struct Names
    {
        std::mutex mutex;
        std::vector<std::pair<juce::String, juce::String>> held; // (the file, its lock's name)
    };
    static Names& names()
    {
        static auto* const all = new Names(); // (never freed: a backup's thread may outlive the window at the exit)
        return *all;
    }
    std::unique_ptr<juce::InterProcessLock> lock;
    juce::String name;
};

// "Song (autosaved on 2026-10-20 at 14h19)" in `folder`, "_2"... when that minute is taken (FL's naming, REA round 118)
// `held` (round 192b): the name stays this backup's until `held` goes: another window, or another thread of this one, that backs
// up the same project's name in the same minute takes the next one, though the file is not there yet. (64 locks at most for a
// folder and kind; a system that gives none: the name is only looked for, as before.)
juce::File newBackupFile (const juce::File& folder, const juce::String& stem, safety::BackupKind kind, HeldBackupName& held)
{
    folder.createDirectory(); // (that it failed is the write's to say: two windows may make the folder at once)
    const auto now = juce::Time::getCurrentTime();
    const auto name = safety::backupName (stem.toStdString(), kind, now.getYear(), now.getMonth() + 1, now.getDayOfMonth(), now.getHours(), now.getMinutes());
    int refused = 0;
    const auto unique = safety::uniqueName (name, [&] (const std::string& n) {
        const auto file = folder.getChildFile (lynx::utf8text::toJuce (n) + ProjectFile::extension);
        const auto took = held.take (file, "LYNX-backup-" + juce::String::toHexString (folder.getFullPathName().hashCode())
                                               + "-" + juce::String ((file.getFileName().hashCode() & 63) + 64 * (int) kind));
        return took == HeldBackupName::Take::inUseHere || (took == HeldBackupName::Take::noLock && ++refused < 64) || file.exists();
    });
    return folder.getChildFile (lynx::utf8text::toJuce (unique) + ProjectFile::extension);
}
} // namespace

void MainComponent::autosave()
{
    commitSongNotes(); // (round 190ch: notes still being typed are part of what is saved)
    // backup copy of the open project, so work isn't lost if something crashes ("Song (autosaved on 2026-10-20 at
    // 14h19).lynx" in the backup folder, like FL's Backup folder); only the newest few of each project are kept
    // The plugins' settings are read here (they answer on the message thread); writing the file (the big part:
    // every plugin's state, encoded) runs on a thread of its own, so the timed backup no longer freezes the screen
    // (round 151: 180 ms every two minutes on a project with 71 plugins). One at a time.
    if (autosaveRunning->load())
        return;
    const auto stem = projectStem (projectName);
    {
        const uitrace::Scope trace ("autosave: plugin states", false);
        const ScopedStatePatience patience (StatePatience::background); // (round 191p: no wait for a plugin known to be slow)
        engine.capturePluginStates();
    }
    auto copy = std::make_shared<Song> (engine.getSong());
    auto layout = currentWindowLayout();
    autosaveRunning->store (true);
    // (round 192b: the name, the file and the deletion of the oldest copies on that thread: on a busy disk one deletion held
    // the window for 2 s. What it needs is fixed here: another project may be open before it is done)
    juce::Thread::launch ([copy, layout = std::move (layout), folder = autosaveFolder(), stem, keep = autosaveKeep, running = autosaveRunning,
                           beforeWrite = backupWriteForTest, safe = juce::Component::SafePointer<MainComponent> (this)] {
        juce::String error;
        bool ok = false;
        {
            HeldBackupName held; // (until the file is there)
            const auto file = newBackupFile (folder, stem, safety::BackupKind::autosaved, held);
            if (beforeWrite)
                beforeWrite();
            ok = ProjectFile::save (*copy, file, error, layout); // (makes the folder)
            if (ok) // (only after a good copy; LYNX ended before this: one copy too many until the next one)
                rotateBackupsIn (folder, stem, keep, file.getFileNameWithoutExtension());
        }
        running->store (false);
        juce::MessageManager::callAsync ([safe, ok, error, project = copy->projectId] {
            if (safe == nullptr)
                return;
            if (! ok)
            {
                // round 190qx (OPTIONS.md: a failed backup was easy to miss in the hint bar): a notice that stays until closed
                ui::Notice n;
                n.kind = ui::Notice::Kind::problem;
                n.id = "autosave.failed";
                n.text = tr ("The backup copy could not be written");
                n.detail = trKeys ("{0}. Your changes are not saved yet: save the project ({1}).", { error.trimCharactersAtEnd ("."), ui::keytext::action ("file.save") });
                n.holdMs = 10 * 60 * 1000;
                ui::notify (std::move (n));
            }
            else
            {
                safe->lastBackupMs = juce::Time::currentTimeMillis(); // (the Simple workflow's "Backed up ... ago")
                safe->lastBackupProject = project;
                // round 190xv (pro audit DET:82 / UX:37): the hint bar says it once, for 2.5 s ("Backup saved 14:19"), then
                // the hover hints come back
                ui::Hint saved;
                saved.text = tr ("Backup saved {0}", { juce::Time::getCurrentTime().formatted ("%H:%M") });
                ui::postHint (saved, 2500);
            }
        });
    });
}

// Round 190zn (issue #517: LYNX froze during an export and the reporter lost the work since his last save): a backup
// copy as an export starts, when the project has changes and the timed backups are on (Settings › General; off = none, as
// for the timed ones). An export hands the playing plugins to the render (FL's way); the copy is written on its own
// thread, so it reaches the disk even if the export never comes back. A LYNX extra: FL only backs up on its timer.
void MainComponent::backupBeforeExport()
{
    if (autosaveMinutes <= 0 || ! engine.isModified() || engine.isRecording())
        return;
    autosaveTicks = 0;
    autosave();
}

// Round 190yw (J-saveSafety:2153cf): FL's backup before a risky edit or a deletion (prefs::editBackup, FL's FUN_011ff450).
// Postponed = the timed backup is made due, so the timer writes it at the next quiet moment.
void MainComponent::backupBeforeEdit (bool riskyEdit)
{
    const auto busy = engine.getTransport().playing.load();
    switch (prefs::editBackup (autosaveMinutes, autosaveBeforeRisky, riskyEdit, busy, engine.isRecording()))
    {
        case prefs::EditBackup::none:
            break;
        case prefs::EditBackup::postpone:
            autosaveTicks = juce::jmax (autosaveTicks, 30 * 60 * autosaveMinutes);
            break;
        case prefs::EditBackup::now:
            autosaveTicks = 0;
            autosave();
            break;
    }
}

// The Simple workflow's line beside "+ Add track" (round 190t): what a beginner needs to know about their work — LYNX
// backs it up by itself. Empty when there is nothing to say (a new project with nothing in it yet).
juce::String MainComponent::simpleSaveStatus() const
{
    return simpleSaveStatusText (engine.isModified(), currentFile.existsAsFile(),
                                 lastBackupProject == engine.getSong().projectId ? lastBackupMs : 0, juce::Time::currentTimeMillis(), importedFileName);
}

juce::String MainComponent::simpleSaveStatusText (bool modified, bool hasFile, juce::int64 backupMs, juce::int64 nowMs, const juce::String& importedFrom)
{
    // round 190xw (B8, UX-simpleTimeline-B02 / A20 / C03): an FL / Live / MIDI song just opened is not "nothing": it is
    // not in a LYNX song file yet (BandLab: "Last Saved Never")
    if (! modified && ! hasFile && importedFrom.isNotEmpty())
        return tr ("Opened from {0}", { importedFrom }); // (the pill's hint: "Click to save the project")
    if (! modified) // (round 190oo, CS-32 / design190ia SG-17: the fourth state has the top bar's own text, never blank)
        return hasFile ? tr ("All changes saved") : tr ("Nothing to save yet");
    if (backupMs <= 0)
        return tr ("Not saved yet");
    const auto minutes = (int) ((nowMs - backupMs) / 60000);
    return minutes < 1 ? tr ("Backed up just now") : tr ("Backed up {0} min ago", { juce::String (minutes) });
}

namespace
{
// (round 190xd) this LYNX's start: a save's temporary file older than this was left by an earlier session
const juce::int64 sessionStartMs = juce::Time::currentTimeMillis();
} // namespace

int MainComponent::sweepSaveTemps (const juce::File& folder, const juce::String& stem)
{
    if (! folder.isDirectory())
        return 0;
    int removed = 0;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, ".*_temp*" + juce::String (ProjectFile::extension)))
        if (safety::isStaleSaveTemp (f.getFileName().toStdString(), stem.toStdString())
            && f.getLastModificationTime().toMilliseconds() < sessionStartMs - 60 * 60 * 1000 // (round 192b: an hour, a write in another window may have waited on the disk since before this start)
            && f.deleteFile())
            ++removed;
    if (removed > 0)
        juce::Logger::writeToLog ("removed " + juce::String (removed) + " temporary file(s) of interrupted saves in " + folder.getFullPathName());
    return removed;
}

void MainComponent::rotateBackups (const juce::String& stem)
{
    rotateBackupsIn (autosaveFolder(), stem, autosaveKeep);
}

void MainComponent::rotateBackupsIn (const juce::File& folder, const juce::String& stem, int keep, const juce::String& justWritten)
{
    sweepSaveTemps (folder, {}); // (round 190xd: interrupted autosaves' temporary files, any project's)
    // (round 190ap: a backup the user labelled in the Versions panel is one to find again: it is left alone and does
    // not count toward the number kept; without labels the rotation is exactly as before)
    const auto files = safety::versions::withoutLabelled (safety::datedAheadIsOld (backupFiles (folder), juce::Time::currentTimeMillis()), backupLabels (folder, stem));
    for (const auto& old : safety::backupsToRemove (files, stem.toStdString(), keep, justWritten.toStdString()))
    {
        const auto f = folder.getChildFile (lynx::utf8text::toJuce (old) + ProjectFile::extension);
        if (HeldBackupName::inUse (f)) // (being written, or the copy of a close the system asked for: one too many until the next time)
            continue;
        f.setReadOnly (false); // (FL clears the read-only flag before deleting an old backup too)
        f.deleteFile();
    }
}

bool MainComponent::openProjectFolder (bool open)
{
    const auto folder = currentFile.existsAsFile() ? currentFile.getParentDirectory() : juce::File();
    if (! folder.isDirectory())
    {
        if (open)
            ui::postHint ({ tr ("Save the project first: it has no folder yet"), {} }, 2500);
        return false;
    }
    if (open)
        lynx::openWithSystem (folder);
    return true;
}

void MainComponent::saveNewVersion()
{
    finishPendingSave(); // (round 190sp: the next version's name follows the file a save still being written gets)
    commitSongNotes(); // (round 190ch: notes still being typed are part of what is saved)
    // FL's "Save new version": Song.flp -> Song_2.flp -> Song_3.flp, next to the current file
    if (currentFile == juce::File())
    {
        save (true);
        return;
    }
    const auto folder = currentFile.getParentDirectory();
    const auto name = safety::nextVersionName (currentFile.getFileNameWithoutExtension().toStdString(), [&folder] (const std::string& n) {
        return folder.getChildFile (lynx::utf8text::toJuce (n) + ProjectFile::extension).exists();
    });
    const auto file = folder.getChildFile (lynx::utf8text::toJuce (name) + ProjectFile::extension);
    const auto notRead = capturePluginStatesForSave();
    engine.markCreatedNow(); // (issue #231)
    // (round 190sp: written on a worker, as Save)
    writeProjectInBackground (file, false, [this, file, notRead] {
        rememberRecent (file);
        currentFile = file;
        projectName = file.getFileNameWithoutExtension();
        importedSuffix = {};
        importedFileName = {};
        if (! notRead.isEmpty())
            tellStatesNotSaved (notRead, {});
        updateTitle();
        ui::savedFile (tr ("Saved as a new version"), file); // (round 190qx: a notice with Show in folder)
    });
}

void MainComponent::showVersions()
{
    if (auto* open = findToolWindow ("versions"))
    {
        open->toFront (true);
        return;
    }
    VersionsActions actions;
    const juce::Component::SafePointer<MainComponent> safe (this);
    actions.context = [safe] {
        VersionsContext c;
        if (safe == nullptr)
            return c;
        c.projectFile = safe->currentFile;
        c.projectStem = projectStem (safe->projectName);
        c.backupFolder = autosaveFolder();
        c.extension = ProjectFile::extension;
        return c;
    };
    actions.openAsCopy = [safe] (const juce::File& file, const juce::String& name) {
        if (safe != nullptr)
            safe->confirmDiscard ([safe, file, name] {
                if (safe != nullptr)
                    safe->openProjectAsCopy (file, name);
            });
    };
    actions.saveNewVersion = [safe] {
        if (safe != nullptr)
            safe->saveNewVersion();
    };
    if (auto* window = openToolWindow (makeVersionsPanel (std::move (actions)), tr ("Versions"), "versions"))
        window->setResizable (true, false);
}

void MainComponent::openProjectAsCopy (const juce::File& file, const juce::String& name)
{
    // A version or a backup opened to look at or to carry on from: it becomes an unsaved project under `name`, so
    // neither that file nor the project that was open is written over (Save asks where to put it).
    juce::String error;
    auto song = ProjectFile::load (file, error);
    if (! song)
    {
        ui::showCouldNotOpen (file, error);
        return;
    }
    engine.getPluginHost().applySubstitutes (*song);
    engine.stop();
    engine.rewind();
    rememberProjectView(); // (round 190zc)
    engine.setSong (std::move (*song));
    currentFile = juce::File();
    importedFlpFile = juce::File();
    viewProjectFile = juce::File(); // (round 190zc: a copy has no view of its own)
    projectName = name;
    importedSuffix = {};
    importedFileName = {};
    updateTitle();
    playlist.showSongAfterOpen();
    ui::postHint ({ tr ("Opened as a copy: {0}", { file.getFileName() }), tr ("Save asks where to keep it; the original file is untouched") }, 7000);
}

void MainComponent::revertToLastBackup()
{
    const auto stem = projectStem (projectName);
    const auto name = safety::newestBackup (safety::datedAheadIsOld (backupFiles (autosaveFolder()), juce::Time::currentTimeMillis()), stem.toStdString());
    if (name.empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Revert to last backup"),
                                                tr ("There is no backup of this project yet."));
        return;
    }
    const auto backup = autosaveFolder().getChildFile (lynx::utf8text::toJuce (name) + ProjectFile::extension);
    const auto when = backup.getLastModificationTime().formatted ("%Y-%m-%d %H:%M");

    auto* w = new juce::AlertWindow (tr ("Revert to last backup"),
                                     tr ("Replace the open project with its backup from {0}?\n{1}\n\nThe project file itself only changes when you save.",
                                         { when, backup.getFileName() }),
                                     juce::MessageBoxIconType::QuestionIcon);
    w->addButton (tr ("Revert"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), backup] (int result) {
                            if (safe == nullptr || result != 1)
                                return;
                            juce::String error;
                            auto song = ProjectFile::load (backup, error);
                            if (! song)
                            {
                                ui::showCouldNotOpen (backup, error);
                                return;
                            }
                            safe->engine.getPluginHost().applySubstitutes (*song);
                            safe->engine.stop();
                            safe->engine.rewind();
                            safe->engine.setSong (std::move (*song));
                            safe->engine.markModified(); // Save writes it back to the project's own file
                            safe->updateTitle();
                            safe->playlist.showSongAfterOpen();
                        }),
                        true);
}

sessionui::Context MainComponent::sessionContext()
{
    return { engine, currentFile, projectName, [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::File& project) {
                if (safe != nullptr)
                    safe->openLynxProject (project);
            } };
}

liveui::Context MainComponent::liveContext()
{
    return { engine, *live, currentFile, [safe = juce::Component::SafePointer<MainComponent> (this)] (std::function<void()> then) {
                if (safe != nullptr)
                    safe->confirmDiscard (std::move (then));
            } };
}

void MainComponent::startLiveFromCommandLine()
{
    const auto& cli = juce::JUCEApplication::getCommandLineParameterArray();
    auto value = [&] (const char* flag) {
        const auto at = cli.indexOf (flag);
        return at >= 0 && at + 1 < cli.size() ? cli[at + 1].unquoted() : juce::String();
    };
    auto o = LiveSessionManager::Options();
    o.name = value ("--live-name").isNotEmpty() ? value ("--live-name") : liveui::myName();
    o.projectFile = currentFile;
    if (const auto relay = value ("--live-relay"); relay.isNotEmpty())
        o.relay = relay;
    // round 169j: --live-chat "text" (sent once in), --live-follow (follow the host's transport), --live-resume (the
    // host resumes its interrupted session without asking)
    if (const auto text = value ("--live-chat"); text.isNotEmpty())
        juce::Timer::callAfterDelay (9000, [safe = juce::Component::SafePointer<MainComponent> (this), text] {
            if (safe != nullptr)
            {
                safe->live->sendChat (text);
                liveui::showChat (*safe->live);
            }
        });
    if (cli.contains ("--live-follow"))
        juce::Timer::callAfterDelay (8500, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->live->setFollowTransport (true);
        });
    if (cli.contains ("--live-resume"))
    {
        o.projectFile = juce::File();
        o.autoAccept = true;
        if (! live->resumeHost (LiveSessionManager::defaultJournal(), o))
            platform::testModeLog ("live session: nothing to resume");
        return;
    }
    if (cli.contains ("--live-rejoin"))
    {
        // (round 190ah, scripted: a guest goes back into its session without the question)
        if (! live->resumeGuest (LiveSessionManager::defaultGuestJournal(), o))
            platform::testModeLog ("live session: nothing to go back to");
        return;
    }
    if (! cli.contains ("--live-host") && ! cli.contains ("--live-join"))
    {
        if (! platform::testMode())
            liveui::offerResume (liveContext());
        return;
    }
    if (const auto codeFile = value ("--live-host"); codeFile.isNotEmpty())
    {
        o.autoAccept = true; // (scripted: nobody to click "Let them in")
        live->start (o);
        auto poll = std::make_shared<std::function<void (int)>>();
        *poll = [safe = juce::Component::SafePointer<MainComponent> (this), codeFile, weak = std::weak_ptr<std::function<void (int)>> (poll)] (int left) {
            if (safe == nullptr)
                return;
            if (safe->live->getState() == LiveSessionManager::State::live)
                return (void) safewrite::replaceWithText (juce::File (codeFile), safe->live->getInviteCode());
            if (safe->live->isActive() && left > 0)
                juce::Timer::callAfterDelay (200, [poll = weak.lock(), left] {
                    if (poll != nullptr)
                        (*poll) (left - 1);
                });
            else
                safewrite::replaceWithText (juce::File (codeFile), "ERROR " + safe->live->getStatus());
        };
        (*poll) (150);
        // round 190ai: --live-share file.vst3 — once live, the host shares that plugin and shows its list
        if (const auto pluginFile = value ("--live-share"); pluginFile.isNotEmpty())
            juce::Timer::callAfterDelay (6000, [safe = juce::Component::SafePointer<MainComponent> (this), pluginFile] {
                if (safe == nullptr || safe->live->getState() != LiveSessionManager::State::live)
                    return;
                auto& plugins = safe->engine.getPluginHost();
                plugins.addPluginFile (juce::File (pluginFile));
                juce::String why = "not found";
                bool ok = false;
                for (const auto& type : plugins.getKnownPlugins().getTypes())
                    if (! ok && juce::File (type.fileOrIdentifier).getFileName() == juce::File (pluginFile).getFileName())
                        ok = safe->live->sharePlugin (type.createIdentifierString().toStdString(), true, &why);
                platform::testModeLog ("live session: --live-share " + pluginFile + (ok ? " shared" : " NOT shared: " + why));
                liveui::showSharePlugins (*safe->live, safe->engine);
            });
    }
    else if (auto code = value ("--live-join"); code.isNotEmpty())
    {
        if (code.startsWith ("@"))
            code = juce::File (code.substring (1)).loadFileAsString().trim();
        live->join (code, o);
        // round 190ai: --live-use — when the host shares a plugin, a channel of one's own with it, a riff, and its
        // parameter editor (the GUI check of remote plugins)
        if (cli.contains ("--live-use"))
        {
            auto poll = std::make_shared<std::function<void (int)>>();
            *poll = [safe = juce::Component::SafePointer<MainComponent> (this), name = o.name, weak = std::weak_ptr<std::function<void (int)>> (poll)] (int left) {
                if (safe == nullptr)
                    return;
                if (! safe->live->mayUseSharedPlugins())
                {
                    if (left > 0)
                        juce::Timer::callAfterDelay (500, [poll = weak.lock(), left] {
                            if (poll != nullptr)
                                (*poll) (left - 1);
                        });
                    return;
                }
                std::uint64_t uid = 0;
                const auto channelName = (name + " remote").toStdString();
                safe->engine.editSong ([&] (Song& s) {
                    ChannelDef c;
                    c.name = channelName;
                    c.instrument = InstrumentKind::plugin;
                    c.plugin = safe->live->sharedPluginRef (safe->live->sharedPlugins().front());
                    const auto* me = s.session.find (s.session.me);
                    c.mixerTrack = me != nullptr ? me->insertFirst : 0;
                    s.channels.push_back (c);
                    Pattern p;
                    p.name = channelName + " riff";
                    for (int n = 0; n < 4; ++n)
                        p.notes.push_back ({ (std::int64_t) n * ppq, ppq / 2, (int) s.channels.size() - 1, 57 + 2 * n, 0.9f });
                    s.patterns.push_back (p);
                });
                for (const auto& c : safe->engine.getSong().channels)
                    if (c.name == channelName)
                        uid = c.uid;
                platform::testModeLog ("live session: --live-use channel " + juce::String (channelName) + " uid " + juce::String ((juce::int64) uid));
                liveui::showHostedEditor ({ { live::Kind::channel, uid, 0 }, -1 });
            };
            (*poll) (120);
        }
        // --live-edit: once in, add a channel of one's own (the GUI check sees it arrive on the host)
        if (cli.contains ("--live-edit"))
            juce::Timer::callAfterDelay (8000, [safe = juce::Component::SafePointer<MainComponent> (this), name = o.name] {
                if (safe == nullptr || safe->live->getState() != LiveSessionManager::State::live)
                    return;
                safe->engine.editSong ([&] (Song& s) {
                    ChannelDef c;
                    c.name = (name + " synth").toStdString();
                    c.instrument = InstrumentKind::synth;
                    s.channels.push_back (c);
                });
            });
    }
}

void MainComponent::exportPackage()
{
    // FL's File › Export › Zipped loop package... (FileExportZipAction, REA round 190oq): the project and every file it
    // uses in one .zip, the project named after the zip
    const auto stem = projectStem (projectName);
    const auto start = (currentFile != juce::File() ? currentFile.getParentDirectory()
                                                     : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
                           .getChildFile (stem + ".zip");
    fileChooser = lynx::ui::makeFileChooser (tr ("Zipped loop package"), start, "*.zip");
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& chooser) {
                                  const auto zip = chooser.getResult();
                                  if (safe != nullptr && zip != juce::File())
                                      safe->writePackage (zip.withFileExtension (".zip"));
                              });
}

namespace
{
// Round 190rm (import / export sweep): the zipped loop package is written on a worker behind a progress window. Every
// sample is copied into the .zip: a project with a gigabyte of audio froze the window for seconds with nothing on screen,
// as the DAWproject export did (round 190ri). Its file is written beside the target and moved over it at the end, so a
// failure leaves the old file as it was; the failure says why.
class PackageThread final : public juce::ThreadWithProgressWindow
{
public:
    PackageThread (Song s, juce::File z)
        : juce::ThreadWithProgressWindow (tr ("Zipped loop package"), true, false), song (std::move (s)), zip (std::move (z))
    {
        setStatusMessage (tr ("Writing the package..."));
    }

    void run() override
    {
        setProgress (-1.0); // (the copy has no steps to show: a moving bar)
        try
        {
            ok = ProjectPackage::exportZip (song, zip.getFileNameWithoutExtension(), zip, result, error);
        }
        catch (const std::exception& e)
        {
            ok = false;
            error = lynx::utf8text::toJuce (e.what());
        }
    }

    void threadComplete (bool) override
    {
        if (! ok)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                    error.isNotEmpty() ? error : tr ("Could not write {0}", { zip.getFullPathName() }));
        else
        {
            auto text = tr ("{0} saved with {1} samples.", { zip.getFileName(), juce::String (result.files) });
            if (! result.missing.isEmpty())
                text << "\n\n" << tr ("Not on this PC (left out):") << "\n" << result.missing.joinIntoString ("\n");
            if (! result.flData.isEmpty()) // (round 190zb, G-packages: FL's own data, never packed)
                text << "\n\n" << tr ("Play FL Studio's installed data (not included: the other computer needs FL Studio):") << "\n" << result.flData.joinIntoString ("\n");
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Zipped loop package"), text);
        }
        juce::MessageManager::callAsync ([this] { delete this; });
    }

private:
    Song song;
    juce::File zip;
    ProjectPackage::Result result;
    juce::String error;
    bool ok = false;
};
} // namespace

void MainComponent::writePackage (const juce::File& zip)
{
    engine.capturePluginStates();
    (new PackageThread (engine.getSong(), zip))->launchThread();
}

void MainComponent::exportDataFiles()
{
    // FL's File › Export › Project data files... (REA round 190oq, FUN_011ec0f0: "Collect project data files", "Copy the %d
    // files this project is currently using to..."): copies only; the project keeps using its own files
    const auto count = (int) safety::referencedSamples (engine.getSong()).size();
    fileChooser = lynx::ui::makeFileChooser (tr ("Copy the {0} files this project is currently using to...", { juce::String (count) }),
                                             currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                         : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& chooser) {
                                  const auto folder = chooser.getResult();
                                  if (safe == nullptr || folder == juce::File())
                                      return;
                                  ProjectPackage::Result result;
                                  juce::String error;
                                  if (! ProjectPackage::copyDataFiles (safe->engine.getSong(), folder, result, error))
                                  {
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not copy: see the reason below, then try again"), error);
                                      return;
                                  }
                                  auto text = tr ("{0} files copied to {1}.", { juce::String (result.files), folder.getFullPathName() });
                                  if (! result.missing.isEmpty())
                                      text << "\n\n" << tr ("Not on this PC (left out):") << "\n" << result.missing.joinIntoString ("\n");
                                  if (! result.flData.isEmpty()) // (round 190zb, G-packages: FL's own data, never packed)
                                      text << "\n\n" << tr ("Play FL Studio's installed data (not included: the other computer needs FL Studio):") << "\n" << result.flData.joinIntoString ("\n");
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Project data files"), text);
                              });
}

void MainComponent::collectAllAndSave()
{
    // Live's File › Collect All and Save (issue #251, round 190oq; LYNX extra): every file outside the project's folder is
    // copied into <project folder>/Samples/Imported, the project uses the copies, then it is saved. A project never saved
    // is first saved to a new project folder (FL's command), then collected.
    if (currentFile == juce::File() || currentFile.isAChildOf (autosaveFolder()) || ! currentFile.hasFileExtension (ProjectFile::extension))
    {
        save (true, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr && safe->currentFile != juce::File())
                safe->collectAllAndSave();
        });
        return;
    }
    const auto folder = currentFile.getParentDirectory();
    std::map<std::string, std::string> relink;
    ProjectPackage::Result result;
    juce::String error;
    if (! ProjectPackage::collectIntoProject (engine.getSong(), folder, relink, result, error))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not copy: see the reason below, then try again"), error);
        return;
    }
    if (! relink.empty())
        engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });
    save (false, [safe = juce::Component::SafePointer<MainComponent> (this), result, folder] {
        if (safe == nullptr)
            return;
        auto text = result.files == 0 ? tr ("Every file of the project is already in its folder. Saved.")
                                      : tr ("{0} files copied into {1}. The project now uses the copies and is saved.",
                                            { juce::String (result.files), folder.getChildFile ("Samples").getChildFile ("Imported").getFullPathName() });
        if (! result.missing.isEmpty())
            text << "\n\n" << tr ("Not on this PC (left out):") << "\n" << result.missing.joinIntoString ("\n");
        if (! result.flData.isEmpty()) // (round 190zb, G-packages: FL's own data, never packed)
            text << "\n\n" << tr ("Play FL Studio's installed data (not included: the other computer needs FL Studio):") << "\n" << result.flData.joinIntoString ("\n");
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Collect all and save"), text);
    });
}

void MainComponent::collectSamples()
{
    // FL's "Export project data files": copy the samples the project uses into one folder (and use the copies)
    fileChooser = lynx::ui::makeFileChooser (tr ("Copy the project's samples to..."),
                                                       currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                                   : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& chooser) {
                                  const auto folder = chooser.getResult();
                                  if (safe == nullptr || folder == juce::File())
                                      return;
                                  std::map<std::string, std::string> relink;
                                  ProjectPackage::Result result;
                                  juce::String error;
                                  if (! ProjectPackage::collectSamples (safe->engine.getSong(), folder, relink, result, error))
                                  {
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not copy: see the reason below, then try again"), error);
                                      return;
                                  }
                                  safe->engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });
                                  auto text = tr ("{0} samples copied to {1}. The project now uses the copies.", { juce::String (result.files), folder.getFullPathName() });
                                  if (! result.missing.isEmpty())
                                      text << "\n\n" << tr ("Not on this PC (left out):") << "\n" << result.missing.joinIntoString ("\n");
                                  if (! result.flData.isEmpty()) // (round 190zb, G-packages: FL's own data, never packed)
                                      text << "\n\n" << tr ("Play FL Studio's installed data (not included: the other computer needs FL Studio):") << "\n" << result.flData.joinIntoString ("\n");
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Collect project samples"), text);
                              });
}

void MainComponent::saveToNewProjectFolder()
{
    // PR #373 (round 190ue): the LYNX extra "file.saveWindowAlways" opens the Save as window instead (a project folder)
    if (saveextras::saveWindowAlways())
    {
        finishPendingSave();
        commitSongNotes();
        openSaveProjectDialog ({}, true);
        return;
    }
    // FL's "Save to new project folder...": <chosen name>/<name>.lynx, so the project gets its own data folder (its
    // recordings go to <name>/Audio/Recorded). This session's takes still in the global recordings folder move along
    // (copied there, the project uses the copies; the originals are then offered for deletion as unused).
    const auto start = currentFile != juce::File() ? currentFile.getParentDirectory()
                                                   : lynx::platform::documentsFolder().getChildFile ("LYNX/Projects");
    start.createDirectory();
    fileChooser = lynx::ui::makeFileChooser (tr ("Save to new project folder"),
                                                       start.getChildFile (projectName.isNotEmpty() ? juce::File::createLegalFileName (projectName) : juce::String ("untitled")),
                                                       juce::String ("*") + ProjectFile::extension);
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::saveMode, [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& chooser) {
        const auto chosen = chooser.getResult();
        if (safe == nullptr || chosen == juce::File())
            return;
        const auto name = chosen.getFileNameWithoutExtension();
        auto folder = chosen.getParentDirectory().getChildFile (name);
        if (folder.exists() && ! folder.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
            folder = folder.getNonexistentSibling (false);
        if (! folder.createDirectory())
        {
            if (safe->explainSaveFailure (folder, {})) // (round 191s)
                return;
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                    tr ("Could not create the folder {0}", { folder.getFullPathName() }));
            return;
        }
        auto& self = *safe;
        const auto recorded = folder.getChildFile (safety::recordedSubfolder);
        std::map<std::string, std::string> relink;
        const auto used = safety::referencedSamples (self.engine.getSong());
        for (const auto& take : self.engine.getSessionRecordings())
            if (take.existsAsFile() && take.isAChildOf (AudioEngine::defaultRecordingFolder())
                && std::any_of (used.begin(), used.end(), [&take] (const std::string& p) { return safety::samePath (p, take.getFullPathName().toStdString()); }))
            {
                recorded.createDirectory();
                const auto copy = recorded.getNonexistentChildFile (take.getFileNameWithoutExtension(), take.getFileExtension(), false);
                if (take.copyFileTo (copy))
                    relink[take.getFullPathName().toStdString()] = copy.getFullPathName().toStdString();
            }
        if (! relink.empty())
            self.engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });

        const auto file = folder.getChildFile (name + ProjectFile::extension);
        juce::String error;
        const auto notRead = self.capturePluginStatesForSave();
        self.engine.markCreatedNow(); // (issue #231)
        if (! ProjectFile::save (self.engine.getSong(), file, error, self.currentWindowLayout()))
        {
            if (self.explainSaveFailure (file, error)) // (round 191s)
                return;
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"), error);
            return;
        }
        self.engine.markSaved();
        self.rememberRecent (file);
        self.currentFile = file;
        self.projectName = name;
        self.importedSuffix = {};
        self.importedFileName = {};
        if (! notRead.isEmpty())
            self.tellStatesNotSaved (notRead, {});
        self.updateTitle();
        ui::savedFile (tr ("Saved in its own folder"), folder); // (round 190qx)
    });
}

namespace
{
constexpr const char* askedCloseFile = "closed-by-system.txt"; // beside the session markers: the backup's file name
}

// Round 192a (many Linux reports "ended without closing" were a log-out or a shutdown): a signal asks LYNX to close. Nothing can
// be asked here and there is little time. The project as LYNX knows it goes into a backup at once, then again with what the plugins
// answer (one that hangs costs only that); the user's own file is not touched. A take being recorded stays, as after a crash.
// The caller quits in the usual way after this.
void MainComponent::closeAskedBySystem()
{
    if (! engine.isModified())
    {
        sessionMarker.deleteFile(); // (nothing to offer, however far the close gets)
        return;
    }
    commitSongNotes();
    const auto folder = autosaveFolder();
    folder.createDirectory();
    // (a timed backup of the same minute may still be writing: this copy takes a name of its own and does not wait for it. The
    // name is held until the process ends: that backup's rotation, which comes later, leaves this copy alone)
    static auto* const held = new HeldBackupName();
    const auto file = newBackupFile (folder, projectStem (projectName), safety::BackupKind::autosaved, *held);
    const auto layout = currentWindowLayout();
    juce::String error;
    if (! ProjectFile::save (engine.getSong(), file, error, layout))
    {
        crashguard::note ("backup before closing: not written");
        return; // (the marker stays: the next start offers the newest backup there is)
    }
    sessionMarker.getSiblingFile (askedCloseFile).replaceWithText (file.getFileName());
    sessionMarker.deleteFile();
    const ScopedStatePatience patience (StatePatience::background);
    engine.capturePluginStates();
    ProjectFile::save (engine.getSong(), file, error, layout); // (written beside it and put in its place: the first copy stays until then)
}

void MainComponent::offerBackupOfAskedClose (const juce::File& backup)
{
    if (juce::Component::getCurrentlyModalComponent() != nullptr) // (another dialog: ask later)
    {
        juce::Timer::callAfterDelay (2000, [safe = juce::Component::SafePointer<MainComponent> (this), backup] {
            if (safe != nullptr)
                safe->offerBackupOfAskedClose (backup);
        });
        return;
    }
    platform::testModeLog ("backup of the last close offered: " + backup.getFileName());
    auto* w = new juce::AlertWindow (tr ("Your last changes are in a backup"),
                                     tr ("LYNX SHARE was asked to close, for example by a log-out or a shutdown, before your last changes were saved. "
                                         "Open the backup with them?\n{0}  ({1})",
                                         { backup.getFileName(), backup.getLastModificationTime().formatted ("%Y-%m-%d %H:%M") }),
                                     juce::MessageBoxIconType::InfoIcon);
    w->addButton (tr ("Open backup"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Open backup folder"), 2);
    w->addButton (tr ("Ignore"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), backup] (int result) {
                            if (safe == nullptr)
                                return;
                            if (result == 1)
                                safe->confirmDiscard ([safe, backup] {
                                    if (safe != nullptr)
                                        safe->openLynxProject (backup, false);
                                });
                            else if (result == 2)
                                lynx::openWithSystem (backup.getParentDirectory());
                        }),
                        true);
}

// The backup a close asked for by the system left for this start, once (none: no file); `folder` has the session markers
juce::File MainComponent::takeBackupOfAskedClose (const juce::File& folder)
{
    const auto asked = folder.getChildFile (askedCloseFile);
    if (! asked.existsAsFile())
        return {};
    const auto name = asked.loadFileAsString().trim();
    asked.deleteFile();
    const auto backup = autosaveFolder().getChildFile (name);
    return name.isNotEmpty() && juce::File::createLegalFileName (name) == name && backup.existsAsFile() ? backup : juce::File();
}

void MainComponent::startSession()
{
    // Like FL's backup on crash: a marker exists while LYNX runs; finding one at start means the last session
    // ended without closing (crash, power loss), so the newest backup written during it is offered.
    // round 190rp: one marker per running LYNX (session-running-<pid>.txt), not one per machine held by whichever window
    // came first: a session whose marker is left while its process is gone ended without closing, even when other LYNX
    // windows run (safety::newestEndedSession). The markers of ended sessions are removed once read.
    const auto folder = lynx::platform::settingsFile ("session-running.txt").getParentDirectory();
    folder.createDirectory();
    // round 192a: the system asked the last session to close and it had unsaved work (closeAskedBySystem)
    if (const auto backup = takeBackupOfAskedClose (folder); backup != juce::File())
        juce::Timer::callAfterDelay (2500, [safe = juce::Component::SafePointer<MainComponent> (this), backup] {
            if (safe != nullptr)
                safe->offerBackupOfAskedClose (backup);
        });
    std::vector<safety::SessionMarker> ended;
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "session-running*.txt"))
    {
        safety::SessionMarker m;
        if (! safety::parseSessionMarker (f.loadFileAsString().toStdString(), m))
            continue;
        if (! m.legacy && crashguard::processRunning (m.pid, m.processStart))
            continue; // (another LYNX that runs now: its marker is its own)
        ended.push_back (m);
        f.deleteFile();
    }
    if (const auto previous = safety::newestEndedSession (ended, {}); previous >= 0)
    {
        const auto previousStart = juce::Time (previous);
        juce::Timer::callAfterDelay (2500, [safe = juce::Component::SafePointer<MainComponent> (this), previousStart] {
            if (safe != nullptr)
                safe->checkPreviousSession (previousStart);
        });
    }
    sessionMarker = folder.getChildFile ("session-running-" + juce::String (crashguard::processId()) + ".txt");
    // round 190wv (W4 P3): written off the message thread — its flush to the disk held the start-up 0.3 s, and 14.6 s
    // once while other programs wrote a lot (strace of the Linux start); it is on the disk a moment later, long before a
    // session has work a backup would bring back
    safewrite::replaceWithTextLater (sessionMarker, lynx::utf8text::toJuce (safety::sessionMarkerText (juce::Time::getCurrentTime().toMilliseconds(),
                                                                                                    crashguard::processId(), crashguard::processStartTime())));
    // takes that were recording when LYNX stopped (crash, power loss, closed while recording): after the backup offer
    juce::Timer::callAfterDelay (4000, [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->checkInterruptedTakes();
    });
}

void MainComponent::checkInterruptedTakes()
{
    if (juce::Component::getCurrentlyModalComponent() != nullptr) // a dialog is open (the backup offer): ask later
    {
        juce::Timer::callAfterDelay (2000, [safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->checkInterruptedTakes();
        });
        return;
    }
    std::vector<juce::File> folders { engine.getRecordingFolder() };
    const auto takes = engine.recoverInterruptedTakes (folders);
    if (takes.empty())
        return;
    juce::StringArray names;
    for (const auto& j : takes)
        names.add (juce::File (lynx::utf8text::toJuce (j.wav)).getFileName());
    platform::testModeLog ("interrupted takes offered: " + names.joinIntoString (", "));
    const auto folder = juce::File (lynx::utf8text::toJuce (takes.front().wav)).getParentDirectory();
    auto* w = new juce::AlertWindow (tr ("Recordings recovered"),
                                     tr ("LYNX SHARE was recording when it stopped. These takes were saved and repaired:\n{0}\n\nPut them on the Playlist "
                                         "where they were recorded?", { names.joinIntoString ("\n") }),
                                     juce::MessageBoxIconType::InfoIcon);
    w->addButton (tr ("Put them on the Playlist"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Show the folder"), 2);
    w->addButton (tr ("Keep the files only"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), takes, folder] (int result) {
                            if (safe == nullptr)
                                return;
                            if (result == 1)
                            {
                                const auto placed = safe->engine.placeRecoveredTakes (takes);
                                ui::postHint ({ tr ("{0} recovered take(s) placed on the Playlist", { juce::String (placed) }), {}, false, false }, 5000);
                            }
                            else
                            {
                                if (result == 2)
                                    lynx::openWithSystem (folder);
                                safe->engine.forgetInterruptedTakes (takes);
                            }
                        }),
                        true);
}

void MainComponent::checkPreviousSession (juce::Time sessionStart)
{
    if (juce::Component::getCurrentlyModalComponent() != nullptr) // the setup wizard or another dialog: ask later
    {
        juce::Timer::callAfterDelay (2000, [safe = juce::Component::SafePointer<MainComponent> (this), sessionStart] {
            if (safe != nullptr)
                safe->checkPreviousSession (sessionStart);
        });
        return;
    }
    const auto folder = autosaveFolder();
    const auto name = safety::crashRecoveryCandidate (backupFiles (folder), sessionStart.toMilliseconds());
    if (name.empty())
    {
        offerPluginFreeStart(); // (round 190zb_b: no backup to offer without plugins; the project opened may have them)
        return; // nothing was saved in that session
    }
    startupguard::endedAfterStart() = false; // (round 190zb_b: the recovery box below offers its own plugin-free open)
    const auto backup = folder.getChildFile (lynx::utf8text::toJuce (name) + ProjectFile::extension);

    // round 190rp (0.1.32 Q4, decision O-2 (a)): "Open backup without third-party plugins" is always offered, and is the
    // default when the session ended while a plugin's window was open (Main.cpp's uncleanCause): a backup that holds
    // the plugin that crashed it would crash again as it opens. The plugins stay in the project, switched off with their
    // settings kept (the title and the "Third-party plugins" window say so); its "Switch all on" turns them back on.
    juce::StringArray buttons;
    const auto message = recoveryBoxForTest (backup, buttons);
    const auto pluginNamed = recoveryPlugin.isNotEmpty();
    platform::testModeLog ("recovery box: " + backup.getFileName() + (pluginNamed ? " (plugin " + recoveryPlugin + ")" : juce::String()));
    auto* w = new juce::AlertWindow (tr ("LYNX SHARE did not close properly"), message, juce::MessageBoxIconType::WarningIcon);
    if (pluginNamed)
    {
        w->addButton (tr ("Open backup without third-party plugins"), 3, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Open backup"), 1);
    }
    else
    {
        w->addButton (tr ("Open backup"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Open backup without third-party plugins"), 3);
    }
    w->addButton (tr ("Open backup folder"), 2);
    w->addButton (tr ("Ignore"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), backup, folder] (int result) {
                            if (safe == nullptr)
                                return;
                            if (result == 1 || result == 3)
                                safe->confirmDiscard ([safe, backup, withoutPlugins = result == 3] {
                                    if (safe != nullptr)
                                        safe->openLynxProject (backup, withoutPlugins);
                                });
                            else if (result == 2)
                                lynx::openWithSystem (folder);
                        }),
                        true);
}

void MainComponent::offerPluginFreeStart()
{
    if (! std::exchange (startupguard::endedAfterStart(), false)) // (once: the flag is used up)
        return;
    const auto file = currentFile;
    if (startupguard::active() || engine.pluginsOff() || file == juce::File() || ! file.existsAsFile() || engine.isModified())
        return;
    if (engine.hostedPluginUses().empty())
        return; // (no third-party plugin in it: nothing to leave out)
    platform::testModeLog ("plugin-free start offered: " + file.getFileName());
    ui::Notice n;
    n.kind = ui::Notice::Kind::info;
    n.id = "pluginFreeStart";
    n.text = tr ("LYNX SHARE closed unexpectedly last time, after it had started");
    n.detail = tr ("If a plugin caused it, open {0} again without third-party plugins: they stay in the project, switched off with their settings.",
                   { file.getFileName() });
    n.actionText = tr ("Start without plugins");
    n.action = [safe = juce::Component::SafePointer<MainComponent> (this), file] {
        if (safe != nullptr)
            safe->confirmDiscard ([safe, file] {
                if (safe != nullptr && file.existsAsFile())
                    safe->openLynxProject (file, true);
            });
    };
    n.holdMs = 20000;
    ui::notify (std::move (n));
}

juce::String MainComponent::recoveryBoxForTest (const juce::File& backup, juce::StringArray& buttons) const
{
    const auto when = backup.getLastModificationTime().formatted ("%Y-%m-%d %H:%M");
    buttons.clear();
    if (recoveryPlugin.isNotEmpty())
    {
        buttons.addArray ({ tr ("Open backup without third-party plugins"), tr ("Open backup"), tr ("Open backup folder"), tr ("Ignore") });
        return tr ("The last session ended unexpectedly while the window of {0} was open. Open the newest backup it saved without "
                   "third-party plugins? They stay in the project, switched off with their settings kept; \"Switch all on\" in the "
                   "Third-party plugins window turns them back on.\n{1}  ({2})",
                   { recoveryPlugin, backup.getFileName(), when });
    }
    buttons.addArray ({ tr ("Open backup"), tr ("Open backup without third-party plugins"), tr ("Open backup folder"), tr ("Ignore") });
    return tr ("The last session ended unexpectedly. Open the newest backup it saved?\n{0}  ({1})", { backup.getFileName(), when });
}

void MainComponent::newProject (bool askAlways)
{
    confirmDiscard ([this, askAlways] {
        if (! askAlways && ! newProjectDialogEnabled())
        {
            // FL's File › New: a new project from the default template (issue #123)
            bool missing = false;
            auto song = makeDefaultTemplateProject (&missing);
            startNewProject (std::move (song), {});
            if (missing)
                ui::postHint ({ tr ("The default template was not found; LYNX SHARE's default project opened instead") }, 6000);
            return;
        }
        showNewProjectDialog ([safe = juce::Component::SafePointer<MainComponent> (this)] (Song song, juce::File file) {
            if (safe == nullptr)
                return;
            safe->startNewProject (std::move (song), file);
            // round 190zp-B (20e675): a starter kit template adds its Sampler track (Simple layout)
            if (const auto kit = takeChosenStarterKit(); ! kit.empty() && safe->simpleWorkflow != nullptr && safe->layoutStyle == layoutstyle::Style::simple)
                safe->simpleWorkflow->addStarterKit (kit);
        });
    });
}

void MainComponent::openStartupProject()
{
    // (only over the untouched start-up song: a file, a resumed session or an edit made meanwhile stays)
    if (currentFile != juce::File() || projectName.isNotEmpty() || engine.isModified())
        return;
    startupOutcome = {};
    // issue #433 (round 190vu): a safe start (the last start did not finish, or --safe-mode) opens no start-up project:
    // LYNX SHARE's default project stays (core/StartupGuard.h)
    if (startupguard::active())
    {
        engine.markCreatedNow();
        startupOutcome = "safe start: the default project";
        return;
    }
    switch (startupProject())
    {
        case StartupProject::lastProject:
            // FL's "Last used project": the project itself (saving goes to it), when it is still there
            if (const auto last = recent.getFile (0); last.existsAsFile())
            {
                startupOutcome = "last project";
                openFile (last);
                return;
            }
            else if (last != juce::File()) // issue #433 (round 190vu): gone: said, then the default template as below
            {
                startupOutcome = "last project gone";
                ui::postHint ({ tr ("The last project ({0}) is no longer there; the default template opened instead", { last.getFileName() }) }, 6000);
            }
            break; // (none, or gone: the default template, as FL's default)
        case StartupProject::emptyProject:
            if (const auto empty = builtInTemplateIndex ("Empty"); empty >= 0)
                startNewProject (makeNewProject (empty), {});
            return;
        case StartupProject::defaultTemplate:
            break;
    }
    if (defaultTemplate().isLynxDefault())
    {
        engine.markCreatedNow(); // issue #231: the start-up song is a new project, started now (FL dates every new one)
        if (startupOutcome.isEmpty())
            startupOutcome = "default project";
        return; // (the start-up song is LYNX's default already)
    }
    bool missing = false;
    auto song = makeDefaultTemplateProject (&missing);
    if (missing)
    {
        // issue #433 (round 190vu): a template that is there but does not open (damaged, unreadable) says so, not "not found"
        const auto file = templateFileOf (defaultTemplate());
        const auto unreadable = file != juce::File() && file.existsAsFile();
        startupOutcome = unreadable ? "template unreadable" : "template missing";
        ui::postHint ({ unreadable ? tr ("The default template {0} could not be opened; LYNX SHARE's default project opened instead", { file.getFileName() })
                                   : tr ("The default template was not found; LYNX SHARE's default project opened instead") },
                      6000);
        return;
    }
    if (startupOutcome.isEmpty())
        startupOutcome = "default template";
    startNewProject (std::move (song), {});
}

// Round 190oo (design review CS O-2, a LYNX extra, on by default since round 190ro): a new, empty project made while the Clip-launch
// layout shows links Track N to insert N (core/Templates.h linkClipLaunchStrips), so the Session mixer shows a strip on
// every column as a new Live set does. Demos and starter songs (they have clips) and the other layouts are unchanged.
Song MainComponent::withClipLaunchStrips (Song song)
{
    if (newProjectDefaults().clipLaunchStrips && layoutstyle::current() == layoutstyle::Style::clipLaunch && song.playlist.empty())
    {
        // round 190ye (owner decision): LYNX's own new project (not a template, a demo or a starter) becomes Live's
        // default set in this layout, 2 MIDI + 2 Audio tracks and the two returns (core/LiveNewSet.h)
        if (isLynxNewProject (song))
        {
            livenewset::makeDefaultSet (song);
            return song;
        }
        linkClipLaunchStrips (song, newProjectDefaults().playlistTracks);
        livenewset::addReturns (song); // round 190y2: Live's new set's A Reverb / B Delay returns (core/LiveNewSet.h)
    }
    return song;
}

// Round 190ye: whether `song` is LYNX's own new project as File > New makes it (makeNewProject: the same channels, the
// same inserts, nothing on the Playlist, no notes), so the Clip-launch layout may give Live's default set in its place.
bool MainComponent::isLynxNewProject (const Song& song)
{
    if (! song.playlist.empty() || ! defaultTemplate().isLynxDefault())
        return false;
    const auto fresh = makeNewProject();
    if (song.channels.size() != fresh.channels.size() || song.mixer.size() != fresh.mixer.size() || song.patterns.size() != fresh.patterns.size())
        return false;
    for (std::size_t c = 0; c < song.channels.size(); ++c)
        if (song.channels[c].name != fresh.channels[c].name || song.channels[c].instrument != fresh.channels[c].instrument
            || song.channels[c].mixerTrack != fresh.channels[c].mixerTrack)
            return false;
    for (std::size_t m = 0; m < song.mixer.size(); ++m)
        if (song.mixer[m].name != fresh.mixer[m].name || song.mixer[m].effects.size() != fresh.mixer[m].effects.size())
            return false;
    return std::all_of (song.patterns.begin(), song.patterns.end(), [] (const Pattern& p) { return p.notes.empty() && p.events.empty(); });
}

void MainComponent::startNewProject (Song song, const juce::File& file)
{
    forgetSeekMark();
    engine.stop();
    engine.rewind();
    engine.setSong (withClipLaunchStrips (std::move (song)));
    engine.markCreatedNow(); // Project info › created (a template's own date is kept, as FL does)
    projectGridView = -1; // (round 190xw: a new song has no Clip-launch view of its own yet)
    gridViewNewSong = true; // (round 190y0: so it shows Session, as Live's new set)
    projectGridViewChanged();
    currentFile = juce::File();
    viewProjectFile = juce::File(); // (round 190zc)
    projectName = {};
    importedSuffix = {};
    importedFileName = {};

    if (file != juce::File())
    {
        juce::String error;
        file.getParentDirectory().createDirectory();
        if (ProjectFile::save (engine.getSong(), file, error))
        {
            engine.markSaved();
            rememberRecent (file);
            currentFile = file;
            projectName = file.getFileNameWithoutExtension();
        }
        else
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"), error);
    }
    updateTitle();
    // round 190oj: a new project starts at bar 1, as an opened one does (FL's File › New); before, the Playlist kept the
    // last project's scroll and zoom, so a new song showed an empty grid from bar 39 or so
    playlist.showSongAfterOpen (engine.getSong().playlist.empty()); // (a demo / starter song opens as an opened one)
}

// The user's choice after a plugin's editor crashed (issue #32): save under a new name now, and/or run that plugin in a
// separate process from now on (like Processing › "Always run … in a separate process": persisted, applied at once)
void MainComponent::announceEditorCrash (const juce::String& plugin)
{
    const auto offerSeparate = ! pluginSandboxEnabled() && ! pluginAlwaysSeparate (plugin) && plugin != "?";
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (tr ("Plugin crashed"))
                       .withMessage (tr ("{0} crashed. Save your project now (as a new file is safest).", { plugin }) + "\n\n"
                                     + tr ("Its window was closed so that LYNX SHARE could keep running. The plugin may not work "
                                           "properly until the project is opened again."))
                       .withButton (tr ("Save as..."));
    if (offerSeparate)
        options = options.withButton (tr ("Always run {0} in a separate process", { plugin }));
    options = options.withButton (tr ("Close"));
    juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<MainComponent> (this), plugin, offerSeparate] (int result) {
        if (safe == nullptr)
            return;
        if (result == 1)
            safe->save (true);
        else if (result == 2 && offerSeparate)
            PluginWindows::alwaysRunSeparately (safe->engine, plugin); // (round 190gg: the same as the crash prompt's)
    });
}

// Round 192a: the plugins in separate processes that nothing is wrong with (only the connection to them broke) come back by
// themselves, once, with the settings LYNX knows; a notice names them. True: there is nothing to ask the user, or not yet.
bool MainComponent::bringBackCutOffPlugins (int deaths)
{
    const auto all = pluginSandboxDeaths();
    const auto fresh = juce::jmin ((int) all.size(), juce::jmax (1, deaths - sandboxDeathsSeen));
    if (! std::all_of (all.end() - fresh, all.end(), [] (const SandboxDeath& d) { return d.cutOff; }))
        return false;
    auto waits = false;
    const auto which = engine.cutOffHostedPlugins (waits);
    if (waits)
        return true; // (an export stops for it and says so; asked again at the next look)
    if ((int) which.size() < fresh)
        return false; // (one that came back before, or is inside a Patcher: the user decides)
    sandboxDeathsSeen = deaths;
    juce::StringArray names;
    for (auto it = all.end() - fresh; it != all.end(); ++it)
        names.addIfNotAlreadyThere (it->plugin);
    PluginHost::settingsFolder().getChildFile ("plugin-crashes.log").appendText (
        juce::Time::getCurrentTime().toISO8601 (true) + "  " + names.joinIntoString (", ") + "  connection lost (separate process), started again\n");
    if (PluginWindows::reload (engine, which) == (int) which.size()) // (else it said which one did not start)
        ui::notify (broughtBackNotice (names.joinIntoString (", ")));
    engine.noteBroughtBack (which);
    return true;
}

ui::Notice MainComponent::broughtBackNotice (const juce::String& plugins)
{
    ui::Notice n;
    n.kind = ui::Notice::Kind::problem;
    n.id = "plugin.broughtBack";
    n.text = tr ("The connection to {0} was lost. LYNX SHARE started it again.", { plugins });
    n.detail = tr ("It has the settings from the last save or backup.");
    n.holdMs = 60000;
    return n;
}

// Round 190ao: "Reload" of a crash prompt: the plugins of that name that are down (the prompt only knows the name the
// plugin reports; when the project knows it under another name, every plugin that is down)
void MainComponent::reloadCrashedPlugins (const juce::String& plugin)
{
    auto which = engine.downHostedPlugins (plugin.toStdString());
    if (which.empty())
        which = engine.downHostedPlugins();
    if (! which.empty())
        PluginWindows::reload (engine, which);
}

// Round 176a: round 174a's "Plugin crashed" prompt for a plugin whose separate process died. LYNX itself is unharmed
// (the plugin ran in its own process), so it offers the save and says how to get the plugin back.
void MainComponent::announceSeparateProcessCrash (const juce::String& plugin, bool crashed, bool bits32, const juce::StringArray& withIt,
                                                  int instances)
{
    const auto name = plugin.isNotEmpty() ? plugin : tr ("A plugin");
    const auto where = bits32 ? tr ("{0} crashed in the 32-bit bridge.", { name }) : tr ("{0} crashed in its separate process.", { name });
    // round 190jg: the other plugins of its process group (per vendor / all together) stopped with it; Reload brings all back
    auto group = withIt.isEmpty() ? juce::String()
                                  : "\n" + tr ("The other plugins in the same process stopped with it: {0}.", { withIt.joinIntoString (", ") });
    // round 190zo: the instances of one plugin that share a process (a crash-prone plugin, or "By plug-in") went together
    if (instances > 1)
        group << "\n" << tr ("All {0} instances of {1} run in one process and stopped together.", { juce::String (instances), name });
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (tr ("Plugin crashed"))
                       .withMessage ((crashed ? where : tr ("{0} stopped responding (separate process).", { name })) + group + "\n\n"
                                     + tr ("Only its process was affected: LYNX SHARE and your project kept running, and the plugin "
                                           "was muted. Save your project.")
                                     + " " + tr ("Reload starts it again with the settings from the last save or backup."))
                       .withButton (tr ("Reload")) // (round 190ao: without reopening the project; only on request)
                       .withButton (tr ("Save as..."))
                       .withButton (tr ("Close"));
    juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<MainComponent> (this), plugin, everyDown = ! withIt.isEmpty()] (int result) {
        if (safe == nullptr)
            return;
        if (result == 1 && everyDown) // (round 190jg: the whole group came down; all of it comes back)
        {
            if (const auto which = safe->engine.downHostedPlugins(); ! which.empty())
                PluginWindows::reload (safe->engine, which);
        }
        else if (result == 1)
            safe->reloadCrashedPlugins (plugin);
        else if (result == 2)
            safe->save (true);
    });
}

void MainComponent::saveAsTemplate()
{
    auto* w = new juce::AlertWindow (tr ("Save as template"), tr ("The template appears in File › New project... (saved in {0})", { userTemplatesFolder().getFullPathName() }),
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", projectName.isNotEmpty() ? projectName : tr ("My template"));
    w->addButton (tr ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, safe = juce::Component::SafePointer<MainComponent> (this)] (int result) {
        if (result != 1 || safe == nullptr)
            return;
        safe->engine.capturePluginStates();
        juce::String error;
        if (! saveUserTemplate (safe->engine.getSong(), w->getTextEditorContents ("name"), error))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"), error);
    }), true);
}

juce::AlertWindow* MainComponent::buildSaveCopyWindow (const juce::String& json, std::shared_ptr<juce::TextEditor> list)
{
    // round 190hq (B20): the release, and what the copy loses there (worked out again for each release)
    const auto releases = olderlynx::releases();
    auto* w = new juce::AlertWindow (tr ("Save a copy for an older LYNX"),
                                     tr ("The copy opens in the release you pick. The open project stays as it is."), juce::MessageBoxIconType::NoIcon);
    juce::StringArray names;
    for (const auto& r : releases)
        names.add ("LYNX SHARE " + r);
    w->addComboBox ("release", names, tr ("For"));
    list->setMultiLine (true);
    list->setReadOnly (true);
    list->setScrollbarsShown (true);
    list->setCaretVisible (false);
    list->setSize (560, 240);
    w->addCustomComponent (list.get());
    auto* combo = w->getComboBoxComponent ("release");
    auto update = [json, releases, combo, list] {
        const auto copy = olderlynx::forRelease (json, releases[juce::jmax (0, combo->getSelectedItemIndex())]);
        juce::String sound, other;
        for (const auto& l : copy.lost)
            (l.sound ? sound : other) << "- " << tr (l.text, { l.detail }) << "\n";
        juce::String text;
        if (sound.isNotEmpty())
            text << tr ("May sound different there:") << "\n" << sound << "\n";
        if (other.isNotEmpty())
            text << tr ("Left out (the sound stays):") << "\n" << other;
        if (text.isEmpty())
            text = tr ("Nothing is lost: the copy holds the whole project.");
        list->setText (text.trimEnd(), false);
    };
    combo->onChange = update;
    combo->setSelectedItemIndex (0, juce::dontSendNotification);
    update();
    w->addButton (tr ("Save copy..."), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    return w;
}

void MainComponent::saveCopyForOlder()
{
    // round 190hq (B20, engine/ProjectDowngrade.h): the release and its losses, then where to save the copy. The open
    // project and its file are not touched.
    engine.capturePluginStates();
    const auto json = ProjectFile::toJson (engine.getSong());
    const auto releases = olderlynx::releases();
    auto list = std::make_shared<juce::TextEditor>();
    auto* w = buildSaveCopyWindow (json, list);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, list, json, releases, safe = juce::Component::SafePointer<MainComponent> (this)] (int result) {
        const auto release = releases[juce::jmax (0, w->getComboBoxComponent ("release")->getSelectedItemIndex())];
        if (result != 1 || safe == nullptr)
            return;
        const auto start = (safe->currentFile != juce::File() ? safe->currentFile.getParentDirectory()
                                                              : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
                               .getChildFile (olderlynx::copyName (projectStem (safe->projectName), release) + ProjectFile::extension);
        safe->fileChooser = lynx::ui::makeFileChooser (tr ("Save a copy for LYNX SHARE {0}", { release }), start, juce::String ("*") + ProjectFile::extension);
        lynx::ui::launchChooser (safe->fileChooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [json, release] (const juce::FileChooser& chooser) {
                                      auto file = chooser.getResult();
                                      if (file == juce::File())
                                          return;
                                      file = ProjectFile::withProjectExtension (file);
                                      const auto copy = olderlynx::forRelease (json, release);
                                      // (round 190rm: the checked writer; an existing file is left as it was on a failure)
                                      juce::String why;
                                      if (! copy.ok || ! safewrite::writeText (file, copy.json, why, false, false, nullptr) || file.loadFileAsString() != copy.json)
                                      {
                                          juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                                                  ! copy.ok ? copy.error
                                                                                  : why.isNotEmpty() ? tr ("Not written: {0}. {1} was not changed.", { tr (why), file.getFileName() })
                                                                                                     : file.getFullPathName());
                                          return;
                                      }
                                      ui::savedFile (tr ("Saved a copy for LYNX SHARE {0}", { release }), file); // (round 190qx)
                                  });
    }), true);
}

void MainComponent::chooseFileToOpen()
{
    confirmDiscard ([this] { chooseFileToOpenNow(); });
}

void MainComponent::chooseFileToOpenNow()
{
    fileChooser = lynx::ui::makeFileChooser (tr ("Open project"), currentFile.getParentDirectory(),
                                                       juce::String ("*") + ProjectFile::extension
                                                           + ";*.dawproj;*.dawproject;*.flp;*.als;*.flm;*.band;projectData;ProjectData;*.blx;*.zip;*.lynxpack;*.mid;*.midi;*.mod;*.xm;*.s3m;*.it;*.mmp;*.mmpz");

    // (a GarageBand .band is a folder: macOS's dialog shows it as one file; elsewhere its "projectData" is picked)
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser) {
                                  const auto result = chooser.getResult();
                                  if (result.existsAsFile() || ProjectPackage::garageBandPackage (result) != juce::File())
                                      openFile (result);
                              });
}

void MainComponent::openFileRequest (const juce::File& file)
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    if (projectLoadRunning())
    {
        juce::Timer::callAfterDelay (500, [safe, file] {
            if (safe != nullptr)
                safe->openFileRequest (file);
        });
        return;
    }
    confirmDiscard ([safe, file] {
        if (safe != nullptr)
            safe->openFile (file);
    });
}

int MainComponent::otherWindowWith (const juce::File& file)
{
    if (file == juce::File() || ! windows::started())
        return 0;
    for (const auto& e : windows::others())
        if (e.file.isNotEmpty() && juce::File::isAbsolutePath (e.file) && juce::File (e.file) == file) // (juce::File: case as the system has it)
            return e.pid;
    return 0;
}

void MainComponent::openFile (const juce::File& file)
{
    // round 190yw (J-multiWindow, LYNX extra; FL Studio opens one project at a time): a project another LYNX SHARE window
    // has open already: switch to that window, or open it here too (both then save to one file: saving asks first,
    // writeProjectFile)
    if (const auto confirmed = std::exchange (openElsewhereConfirmed, false); ! confirmed && file != currentFile)
    {
        if (const auto pid = otherWindowWith (file); pid != 0)
        {
            auto* w = new juce::AlertWindow (tr ("{0} is already open in another LYNX SHARE window", { file.getFileName() }),
                                             tr ("Both windows would save to the same file, and the last save would replace the other's changes."),
                                             juce::MessageBoxIconType::QuestionIcon);
            w->addButton (tr ("Switch to that window"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (tr ("Open here too"), 2);
            w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), file, pid] (int r) {
                                    if (r == 1)
                                    {
                                        windows::allowToFront (pid);
                                        if (! windows::send (pid, "activate"))
                                            ui::postHint ({ tr ("That window is no longer open") }, 3000);
                                    }
                                    else if (r == 2 && safe != nullptr)
                                    {
                                        safe->openElsewhereConfirmed = true;
                                        safe->openFile (file);
                                    }
                                }),
                                true);
            return;
        }
    }
    rememberProjectView(); // (round 190zc: the project going away keeps its view for the next open)
    // round 190np: the Next-3 items "Open one of your .flp projects / .als sets"
    onboardCtx.openedFlp = onboardCtx.openedFlp || file.hasFileExtension ("flp");
    onboardCtx.openedAls = onboardCtx.openedAls || file.hasFileExtension ("als");
    // round 191u (round 3, items c4 and f1): a Live set in the Pattern / Simple layout suggests Clip-launch (after the open);
    // a second project in this session counts for the "Projects side by side" tip
    if (file.hasFileExtension ("als") && layoutStyle != layoutstyle::Style::clipLaunch)
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->noteLiveSignal (true);
        });
    noteTipSignal ("openProject");
    forgetSeekMark(); // (another project: FL's mark and a pause don't carry over)
    juce::String error;
    crashguard::note (("opening project " + file.getFileName()).toStdString()); // session breadcrumb (round 111)

    // (round 190ic: a GarageBand song that arrived as one zipped file keeps its ".band" name: unpacked as a package)
    // (round 190jr: a .blx that is a zip of the project, rather than its JSON, is unpacked the same way)
    if (file.hasFileExtension ("zip") || (file.hasFileExtension ("band") && file.existsAsFile())
        || (file.hasFileExtension ("blx") && [&file] { juce::FileInputStream in (file); return in.openedOk() && in.readByte() == 'P' && in.readByte() == 'K'; }()))
    {
        // a project package (File › Export project with samples, or FL's zipped loop package): extracted into a
        // folder of its own, then the project inside is opened (its samples are found next to it)
        const auto project = ProjectPackage::extractZip (file, ProjectPackage::defaultExtractRoot(), error);
        if (project == juce::File())
        {
            ui::showCouldNotOpen (file, error);
            return;
        }
        openFile (project);
        return;
    }

    if (file.hasFileExtension (sessionpack::extension))
    {
        // Online Sessions (round 168a): a project a friend sent (opened after a summary) or a part sent back (merged)
        sessionui::openPackage (sessionContext(), file);
        return;
    }

    if (file.hasFileExtension ("mid;midi"))
    {
        auto song = MidiFileIo::loadSong (file, error);

        if (! song)
        {
            ui::showCouldNotOpen (file, error);
            return;
        }

        engine.stop();
        engine.rewind();
        engine.setSong (std::move (*song));
        currentFile = juce::File(); // imported: "Save" asks where to write the .lynx
        projectName = file.getFileNameWithoutExtension();
        rememberRecent (file);

        importedSuffix = " " + tr ("(imported from MIDI)");
        importedFileName = file.getFileName(); // (round 190xw: the Simple save status)
        updateTitle();
        return;
    }

    // a GarageBand project (round 190ic): the .band folder, also when a file inside it was picked
    if (const auto band = ProjectPackage::garageBandPackage (file); band != juce::File() && band != file)
    {
        openFile (band);
        return;
    }

    // (a Live set takes the .flp import's path, round 175a; an FL Studio Mobile project too, round 182c; a GarageBand
    // project too, round 190ic)
    if (file.hasFileExtension ("flp;als;flm;songtmpl;dawproject;blx;mod;xm;s3m;it;mmp;mmpz") || ProjectPackage::garageBandPackage (file) == file)
    {
        if (! persistent) // (command-line modes open synchronously, without scanning)
        {
            importFlp (file);
            return;
        }
        // behind a progress panel (round 112): the project's unknown plugins get a targeted scan of just their files,
        // the samples are decoded off the message thread, the hosted plugins are created one by one with their names
        // shown; the panel's bar never sits still at 0 %
        if (projectLoadRunning())
            return;
        openFlpWithProgress (*this, engine, file, [safe = juce::Component::SafePointer<MainComponent> (this), file] (bool ok, const juce::String& error) {
            if (safe == nullptr)
                return;
            if (! ok)
            {
                ui::showCouldNotOpen (file, error);
                return;
            }
            safe->flpImported (file);
        });
        return;
    }

    openLynxProject (file);
}

void MainComponent::importFlp (const juce::File& file)
{
    juce::String error;
    loadtrace::begin (file.getFullPathName().toStdString());
    const auto ok = engine.importFlpFile (file, error);
    loadtrace::end();
    if (! ok)
    {
        ui::showCouldNotOpen (file, error);
        return;
    }
    flpImported (file);
}

void MainComponent::flpImported (const juce::File& file)
{
    // round 190ok (D1): an FL project: its stopped load is measured over the next seconds (smartTipTick)
    perfMeter.setSmartDisableTip ({});
    smartTip = {};
    if (file.hasFileExtension ("flp"))
    {
        smartTip.armed = true;
        smartTip.armedAt = smartTip.since = juce::Time::getMillisecondCounterHiRes();
    }
    {
        currentFile = juce::File(); // imported: "Save" asks where to write the .lynx
        importedFlpFile = file;
        importedFileName = file.getFileName(); // (round 190xw: the Simple save status)
        // round 190xw (B8): a Live set opens in the view it was saved in (its SelectedDocumentViewInMainWindow); other
        // imports have no Clip-launch view of their own
        projectGridView = file.hasFileExtension ("als") ? alsSavedView (file) : -1;
        gridViewNewSong = false; // (round 190y0: an imported song keeps "Both" until a view is picked)
        projectGridViewChanged();
        projectName = file.getFileNameWithoutExtension();
        rememberRecent (file);
        importedSuffix = " " + (file.hasFileExtension ("als")            ? tr ("(imported from .als)")
                                : file.hasFileExtension ("dawproject")   ? tr ("(imported from DAWproject)")
                                : file.hasFileExtension ("flm;songtmpl") ? tr ("(imported from FL Studio Mobile)")
                                : file.hasFileExtension ("band")         ? tr ("(imported from GarageBand)")
                                : file.hasFileExtension ("blx")          ? tr ("(imported from BandLab)")
                                : file.hasFileExtension ("mod;xm;s3m;it") ? tr ("(imported from a tracker module)")
                                : file.hasFileExtension ("mmp;mmpz")      ? tr ("(imported from LMMS)")
                                                                         : tr ("(imported from FL Studio)"));
        updateTitle();
        playlist.showSongAfterOpen();
        restoreProjectView (file); // round 190zc (C-playlist ebbd49): an imported .flp / .als reopens in the view it was left in

        showMissingFiles (true);
        // FL opens Project info when the project's "Show on opening" box is on (event 0x0A, REA round 167g)
        if (engine.getSong().info.showOnOpen && platform::testMode())
            platform::testModeLog ("project info shown on open");
        else if (engine.getSong().info.showOnOpen)
            openSettings ((int) SettingsPage::info);
    }
}

bool MainComponent::openInNewWindow (const juce::File& file)
{
    if (platform::testMode()) // (tests: no second program is started)
    {
        platform::testModeLog ("open in new window: " + (file == juce::File() ? juce::String ("(start-up project)") : file.getFileName()));
        return true;
    }
    juce::StringArray args;
   #if JUCE_MAC
    // (`open -n`: a new copy of the app even though one runs; a plain start would hand the file to this one)
    args = { "open", "-n", juce::File::getSpecialLocation (juce::File::currentApplicationFile).getFullPathName() };
    if (file != juce::File())
        args.addArray ({ "--args", file.getFullPathName() });
   #else
    auto program = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #if JUCE_LINUX
    // the AppImage itself, not the program inside its mount (which goes away with this window)
    if (const auto appImage = juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {}); juce::File::isAbsolutePath (appImage) && juce::File (appImage).existsAsFile())
        program = juce::File (appImage);
   #endif
    args.add (program.getFullPathName());
    if (file != juce::File())
        args.add (file.getFullPathName());
    args.add ("--new-window"); // (round 190xd: a window of its own, not handed to this one; after the file, which is the first argument)
   #endif
    // kept until this window closes (the other window is a program of its own: it keeps running after this one)
    static std::vector<std::unique_ptr<juce::ChildProcess>> started;
    auto child = std::make_unique<juce::ChildProcess>();
    if (! child->start (args, 0))
    {
        ui::postHint ({ tr ("Could not open a new window: start LYNX SHARE again from its icon") }, 5000);
        return false;
    }
    started.push_back (std::move (child));
    return true;
}

void MainComponent::chooseFileToOpenInNewWindow()
{
    fileChooser = lynx::ui::makeFileChooser (tr ("Open in new window"), currentFile.getParentDirectory(),
                                             juce::String ("*") + ProjectFile::extension
                                                 + ";*.dawproj;*.dawproject;*.flp;*.als;*.flm;*.band;projectData;ProjectData;*.blx;*.zip;*.lynxpack;*.mid;*.midi;*.mod;*.xm;*.s3m;*.it;*.mmp;*.mmpz");
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::FileChooser& chooser) {
                                 if (const auto result = chooser.getResult(); safe != nullptr && (result.existsAsFile() || result.isDirectory()))
                                     safe->openInNewWindow (result);
                             });
}

void MainComponent::chooseFileToOpenWithoutPlugins()
{
    confirmDiscard ([this] {
        fileChooser = lynx::ui::makeFileChooser (tr ("Open without third-party plugins"), currentFile.getParentDirectory(), juce::String ("*") + ProjectFile::extension);
        lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser) {
                                      if (chooser.getResult().existsAsFile())
                                      {
                                          crashguard::note (("opening project without plugins " + chooser.getResult().getFileName()).toStdString());
                                          openLynxProject (chooser.getResult(), true);
                                      }
                                  });
    });
}

void MainComponent::showPluginsOff()
{
    if (auto* open = findToolWindow ("pluginsOff"))
    {
        open->toFront (true);
        return;
    }
    if (auto* window = openToolWindow (makePluginsOffPanel (engine), tr ("Third-party plugins"), "pluginsOff"))
        window->setResizable (true, false);
}

void MainComponent::openLynxProject (const juce::File& file, bool withoutPlugins)
{
    if (projectLoadRunning()) // (round 190zo-D: one open at a time; the one behind the panel is still reading its samples)
        return;
    // round 190zb_b (audit J-loading 968390): a .lynx open is traced like an FL import (core/LoadTrace.h): its phases
    // (reading the file, the samples, each plugin, the rack) go to load.log in the settings folder.
    struct Trace
    {
        bool own = ! loadtrace::active();
        explicit Trace (const juce::File& f)
        {
            if (own)
                loadtrace::begin (f.getFullPathName().toStdString());
        }
        ~Trace()
        {
            if (! own)
                return;
            loadtrace::end();
            writeLoadLog();
        }
    } trace (file);
    juce::String error, savedBy;
    ProjectFile::WindowLayout layout; // round 190mr (DF-141)
    std::optional<Song> song;
    {
        const loadtrace::Scope timing ("read_lynx");
        song = ProjectFile::load (file, error, &savedBy, &layout);
    }

    if (! song)
    {
        loadtrace::add ("open_failed", 0.0);
        ui::showCouldNotOpen (file, error);
        return;
    }
    withoutPlugins = withoutPlugins || std::exchange (nextOpenWithoutPlugins, false);
    // issue #235 (round 190ns): with "Link Playlist tracks to mixer tracks" on, a linked track and insert show one colour
    trackmodes::fillLinkedIcons (*song); // issue #557 (round 193b): and one icon, where only one of the two has one
    if (const auto matched = autolink::matchLinkedColours (*song); matched > 0)
        platform::testModeLog ("linked track colours matched on open: " + juce::String (matched));

    // round 190zo-D (owner decision 2 of 190zo-C): the samples not loaded yet are read on a background thread behind the
    // progress panel (ui/ProjectLoading openLynxWithProgress), so a cold or busy disk no longer freezes the window (27-30 s
    // measured, stream.lynx); the project reaches the engine once they are read, through the same steps as before
    // (finishLynxOpen). A project whose samples are all loaded, command-line modes and checks: at once, as before.
    if (asyncLynxOpen && trace.own && ! AudioEngine::samplesToPreload (engine.getSampleLibrary(), *song).empty())
    {
        trace.own = false; // (the panel ends the trace and writes load.log)
        platform::testModeLog ("opening " + file.getFileName() + " behind the progress panel");
        openLynxWithProgress (*this, engine, file, std::move (*song),
                              [safe = juce::Component::SafePointer<MainComponent> (this), file, withoutPlugins, savedBy, layout] (Song s) {
                                  if (safe != nullptr)
                                      safe->finishLynxOpen (file, std::move (s), withoutPlugins, savedBy, layout);
                              });
        return;
    }
    finishLynxOpen (file, std::move (*song), withoutPlugins, savedBy, layout);
}

void MainComponent::finishLynxOpen (const juce::File& file, Song song, bool withoutPlugins, const juce::String& savedBy,
                                    const ProjectFile::WindowLayout& layout)
{
    engine.stop();
    engine.rewind();
    if (withoutPlugins)
    {
        // round 190ap: no hosted plugin is created and no slot is changed (no substitutes either): each keeps the
        // settings the file has, which is also what a save made now writes
        const loadtrace::Scope timing ("open_without_plugins"); // (round 190zb_b)
        engine.setSongWithPluginsOff (std::move (song));
    }
    else
    {
        // missing plugins get their LYNX substitute; substitutes whose original is installed now go back to it
        {
            const loadtrace::Scope timing ("plugin_substitutes"); // (round 190zb_b)
            engine.getPluginHost().applySubstitutes (song);
        }
        engine.setSong (std::move (song)); // (its samples, plugins and rack trace their own phases)
    }
    currentFile = file;
    // round 190xd: the temporary files interrupted saves of this project left beside it
    sweepSaveTemps (file.getParentDirectory(), file.getFileNameWithoutExtension());
    // issue #231 (round 190ns): a project saved without a date (the start-up song before 0.1.31) shows the file's
    // creation date as Project info › Created, kept by the next save
    engine.markCreatedFrom (file);
    importedFlpFile = juce::File();
    projectName = file.getFileNameWithoutExtension();
    // round 190lo (LYNX extra, off by default): clips with polyphonic note edits get their analysis ready in the background
    if (const auto queued = PolyEditorWindows::prepareEditedClips (engine); queued > 0)
        platform::testModeLog ("polyphonic edits prepared in the background: " + juce::String (queued) + " clips");
    importedSuffix = {};
    importedFileName = {};
    rememberRecent (file);
    updateTitle();
    playlist.showSongAfterOpen();
    applyProjectWindowLayout (layout); // round 190mr (DF-141)
    restoreProjectView (file); // round 190zc (C-playlist ebbd49): the view it was left in, kept per user

    // pain point 37 (round 177d): a project from a newer LYNX SHARE opens, but saving it here would drop what that
    // version added, so say so once (FL warns about a project from a more recent version too)
    if (safety::savedByNewerVersion (savedBy.toStdString(), JUCE_APPLICATION_VERSION_STRING))
    {
        platform::testModeLog ("project saved by newer version " + savedBy);
        if (! platform::testMode())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Saved by a newer version"),
                                                    tr ("This project was saved by LYNX SHARE {0}, and this is {1}. What the newer version added may be "
                                                        "lost if you save it here: use File › Save as... to keep the original.",
                                                        { savedBy, JUCE_APPLICATION_VERSION_STRING }));
    }

    if (engine.pluginsOff())
    {
        platform::testModeLog ("project opened without third-party plugins");
        ui::postHint ({ tr ("Opened without third-party plugins: their settings are kept"), {}, false, false }, 8000);
        if (persistent && ! engine.hostedPluginUses().empty())
            showPluginsOff();
    }

    if (persistent)
    {
        showMissingFiles (true);
        if (engine.getSong().info.showOnOpen && platform::testMode())
            platform::testModeLog ("project info shown on open");
        else if (engine.getSong().info.showOnOpen)
            openSettings (1);
    }
}

// round 190zb_b (audit J-profile 244538, core/ChangedDefaults.h): a default that changed is said once, not only in the notes
void MainComponent::showChangedDefaultsNotice()
{
    const auto file = PluginHost::settingsFolder().getChildFile (juce::String (extras::seenFile.data(), extras::seenFile.size()));
    const auto previous = extras::parseSeen (file.loadFileAsString().toStdString());
    const std::string running (JUCE_APPLICATION_VERSION_STRING);
    if (previous == running)
        return;
    // (round 190zs-B, follow-up 5c: on the writer thread; read at the next start only, after this process flushed it)
    safewrite::replaceWithTextLater (file, juce::String (JUCE_APPLICATION_VERSION_STRING) + "\n");
    if (demo::active() || ! onboardui::profileExistedAtStart()) // (a new profile: every default is new to it)
        return;
    const auto ids = extras::changedDefaults (previous, running, extras::userSet());
    if (ids.empty())
        return;
    juce::StringArray names, idList;
    for (const auto id : ids)
    {
        idList.add (lynx::utf8text::toJuce (std::string (id)));
        if (names.size() < 4)
            names.add (tr (lynx::utf8text::toJuce (std::string (extras::titleOf (id)))));
    }
    platform::testModeLog ("changed defaults notice: " + idList.joinIntoString (","));
    ui::Notice n;
    n.kind = ui::Notice::Kind::info;
    n.id = "changedDefaults";
    n.text = ids.size() == 1 ? tr ("A LYNX extra is on by default now: {0}", { names[0] })
                             : tr ("{0} LYNX extras are on by default now", { juce::String ((int) ids.size()) });
    if (ids.size() > 1)
        n.detail = names.joinIntoString ("; ") + (ids.size() > (std::size_t) names.size() ? "; " + tr ("and {0} more", { juce::String ((int) ids.size() - names.size()) }) : juce::String());
    n.actionText = tr ("Show in Settings");
    n.action = [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->openSettings ((int) SettingsPage::extras);
    };
    n.holdMs = 15000;
    ui::notify (std::move (n));
}

// round 190qx: what's new, once per version, as a notice (and in the hint bar). Round 191u (item b3): it said round 190qx's
// news after every update since 0.1.33; it now lists core/FeatureMap.h's entries this profile has not seen (those whose
// `since` came after the version recorded in whats-new-shown.txt, up to this one), best first.
void MainComponent::showWhatsNewNotice()
{
    if (! onboardingOn || demo::active() || ! onboardui::profileExistedAtStart() || onboard.hintsOff || setupOverlay != nullptr)
        return;
    whatsNew ({}, {}, false);
}

juce::StringArray MainComponent::whatsNew (const juce::String& runningOverride, const juce::String& lastSeenOverride, bool force)
{
    const auto file = PluginHost::settingsFolder().getChildFile ("whats-new-shown.txt");
    const juce::String running = runningOverride.isNotEmpty() ? runningOverride : juce::String (JUCE_APPLICATION_VERSION_STRING);
    const auto lastSeen = lastSeenOverride.isNotEmpty() ? lastSeenOverride : file.loadFileAsString().trim();
    juce::StringArray ids;
    if (! force && lastSeen == running)
        return ids;
    if (! force)
        safewrite::replaceWithTextLater (file, running); // (round 190wv's rule: off the message thread)
    const auto entries = featuremap::newSince (lastSeen.toStdString(), running.toStdString());
    if (entries.empty())
        return ids;
    juce::StringArray titles;
    for (const auto* f : entries)
    {
        ids.add (f->id);
        if (titles.size() < 4)
            titles.add (tr (f->title));
    }
    platform::testModeLog ("whats new " + running + ": " + ids.joinIntoString (","));
    ui::Notice n;
    n.kind = ui::Notice::Kind::info;
    n.id = "whatsNew";
    n.text = tr ("New in {0}", { running });
    n.detail = titles.joinIntoString ("; ") + (entries.size() > (std::size_t) titles.size() ? "; " + tr ("and {0} more", { juce::String ((int) entries.size() - titles.size()) }) : juce::String());
    // round 191u (round 2): the card lists them all, each with Try it, and the release notes
    n.actionText = tr ("See what's new");
    n.action = [safe = juce::Component::SafePointer<MainComponent> (this), running, lastSeen] {
        if (safe != nullptr)
            safe->showWhatsNewCard (running, lastSeen);
    };
    n.holdMs = 15000;
    ui::notify (std::move (n));
    return ids;
}

// round 190qx: where a "How to use..." card points (the window it is about, when it shows)
juce::Component* MainComponent::guideAnchor (howto::Window w)
{
    juce::Component* c = nullptr;
    switch (w)
    {
        case howto::Window::playlist:
        case howto::Window::automation: c = &playlist; break;
        case howto::Window::channelRack: c = &rack; break;
        case howto::Window::pianoRoll: c = &pianoRoll; break;
        case howto::Window::mixer: c = &mixer; break;
        case howto::Window::browser: c = &browser; break;
        case howto::Window::clipGrid: c = clipGridView.get(); break;
        case howto::Window::deviceView: c = detailView.get(); break;
        case howto::Window::simple: c = &playlist; break; // (the Simple timeline is the Playlist)
        case howto::Window::tracker: c = findToolWindow ("tracker"); break;
        case howto::Window::settings: c = findToolWindow ("settings"); break;
        case howto::Window::channelSettings: // (round 190xj: tool windows with several keys; the card sits at the centre)
        case howto::Window::audioEditor:
        case howto::Window::eventEditor: break; // (round 190zp-a)
    }
    return c != nullptr && c->isShowing() ? c : nullptr;
}

void MainComponent::openSettings (int page)
{
    lastSettingsPage = page; // (issue #181: Ctrl+, opens this page next time)
    showSettings (engine, (SettingsPage) juce::jlimit (0, (int) SettingsPage::downloader, page), settingsHooks()); // (Theme was clamped to MIDI; round 190xa: Downloader)
}

// (round 190on: also the command palette's, which switches the LYNX extras as the Settings page does)
SettingsHooks MainComponent::settingsHooks()
{
    const juce::Component::SafePointer<MainComponent> safe (this);
    SettingsHooks hooks;
    hooks.pageLeft = [safe] (int page) { // round 190zc (C-settings fa0196): Ctrl+, opens Settings where it was left
        if (safe != nullptr)
            safe->lastSettingsPage = page;
    };
    hooks.browserFoldersChanged = [safe] {
        if (safe != nullptr)
            safe->browser.reloadUserFolders();
    };
    // round 190qx: Settings › General › Hints and warnings "Show tips and hints" (Help's item; on again also undoes "No more tips")
    hooks.tipsShown = [safe] { return safe != nullptr && ! safe->onboard.hintsOff && ! safe->onboard.tipsOff; };
    hooks.showTips = [safe] (bool on) {
        if (safe == nullptr)
            return;
        safe->onboard.hintsOff = ! on;
        if (on)
            safe->onboard.tipsOff = false;
        safe->saveOnboarding();
        if (! on)
            safe->closeTip();
        safe->updateEmptyHint();
    };
    hooks.getGeneral = [safe] {
        GeneralOptions o;
        if (safe == nullptr)
            return o;
        o.language = i18n::saved();
        o.uiFont = theme::savedUiFont();
        o.textSize = theme::savedTextSize();
        o.boldText = theme::savedBoldText();
        o.condensedLabels = theme::savedCondensedLabels();
        o.uiScale = safe->toolbarLayout.uiScale;
        o.compactMenus = theme::menus::compact();
        o.waveSpectral = ui::WaveformCache::spectral;
        o.waveStereo = ui::WaveformCache::stereo;
        o.noteNames = notenames::currentStyle.load();
        o.noteFlats = notenames::currentFlats.load();
        o.noteNamesEveryKey = notenames::everyKeyNamed();
        o.rackPlayheadColumn = ChannelRackComponent::playheadColumn.load();
        o.rackStepsChannelColour = ChannelRackComponent::stepsChannelColour.load();
        o.reducedEffects = skin::reducedEffects();
        o.animationRate = ui::FrameTicker::rateLimit();
        o.backgroundAnimationCap = ui::FrameTicker::backgroundCap();
        o.artMotion = skin::artMotion();
        o.uiAnimations = ui::motion::enabled();
        o.reduceMotion = (int) ui::motion::reduce(); // (issue #520)
        o.gpuRendering = gpuRenderingEnabled();
        o.editorsInMainWindow = editorsInMainWindowSetting(); // (round 190jy)
        o.pluginStyle = skin::forcedStyle();
        o.splash = safe->startup.splash;
        o.startupSound = safe->startup.sound;
        o.scanAtStart = backgroundScanAtStart();
        o.supportNote = support::noteEnabled();
        o.openInRunning = windows::handOffEnabled(); // (round 190xd)
        o.defaultTemplate = lynx::utf8text::toJuce (defaultTemplate().toText());
        o.startupProject = (int) startupProject();
        o.typingPiano = safe->typingPiano;
        o.keepEditorsOpen = ChannelRackComponent::keepEditorsOpen;
        o.selectFirstChannelWithNotes = ChannelRackComponent::selectFirstChannelWithNotes;
        o.monophonicPainting = PianoRollComponent::monophonicPainting;
        o.alternateMeterScale = meterscale::alternate();
        o.newTrackSlots = mixerops::newTrackSlots(); // (round 190qf)
        o.detachNewPlugins = safe->engine.detachesNewPlugins();
        o.autoSelectLinked = ChannelRackComponent::autoSelectLinked;
        o.alternateUndo = safe->alternateUndo;
        o.rememberSeek = EditorGlobals::get().rememberSeek;
        o.stretchedClipsLoop = stretchedClipsLoop();
        o.autoClipsAtPlayback = autoclipplace::atPlayback();
        o.disableTypingPriority = pluginkeys::newPluginsHostFirst().load();
        o.layoutStyle = (int) safe->layoutStyle;
        o.alsSessionOnPlaylist = AudioEngine::alsSessionOnPlaylist.load();
        o.editPatternsIn = PlaylistComponent::editPatternsIn;
        o.knobWheel = knobwheel::mode(); // (issue #302)
        o.macMenuBar = (int) macmenu::mode(); // (issue #322)
        o.undoLevels = safe->engine.getUndoLevels();
        o.autosaveMinutes = safe->autosaveMinutes;
        o.autosaveBeforeRisky = safe->autosaveBeforeRisky;
        o.autosaveKeep = safe->autosaveKeep;
        o.askUnusedRecordings = safe->askUnusedRecordings;
        o.askSaveWindow = safe->askSaveWindow;
        o.backupWaitsForQuiet = safe->backupWaitsForQuiet;
        o.backupLongestWaitMinutes = safe->backupLongestWaitMinutes;
        o.hoverValues = safe->hoverValues;
        o.crossfadesInNewProjects = newProjectDefaults().autoCrossfades;
        o.linkTracksInNewProjects = newProjectDefaults().linkTracks;
        o.pluginSandbox = (int) pluginSandboxMode();
        o.menuEntry = appImageMenuEntryInstalled();
        o.pluginSubstitutes = pluginSubstitutesEnabled();
        o.sampleAccurateAutomation = sampleAccurateAutomation();
        o.limitEditors = editorlimit::enabled();
        o.crashReports = (int) crashreporter::consent();
        o.sessionCounter = sessioncounter::enabled(); // (round 190xv)
        o.checkUpdates = updater::automatic();
        o.updateChannel = (int) updater::channel(); // (round 190zb_b)
        o.remoteControl = remoteui::enabled();
        return o;
    };
    hooks.setGeneral = [safe] (const GeneralOptions& o) {
        if (safe == nullptr)
            return;
        auto& self = *safe;
        if (o.uiScale != self.toolbarLayout.uiScale)
        {
            auto layout = self.toolbarLayout;
            layout.uiScale = toolbarlayout::clampScale (o.uiScale);
            self.setToolbarLayout (layout, true);
        }
        theme::menus::setCompact (o.compactMenus);
        ui::FrameTicker::rateLimit() = o.animationRate; // (the tickers read it every frame)
        ui::FrameTicker::backgroundCap() = o.backgroundAnimationCap;
        ui::motion::reduce() = (ui::motion::Reduce) juce::jlimit (0, 2, o.reduceMotion); // (issue #520)
        ui::motion::enabled() = ui::motion::animationsFor (ui::motion::reduce(), skin::osReducedMotion());
        if (o.reducedEffects != skin::reducedEffects() || o.pluginStyle != skin::forcedStyle() || o.artMotion != skin::artMotion())
        {
            skin::setArtMotion (o.artMotion);
            skin::setReducedEffects (o.reducedEffects);
            skin::setForcedStyle (o.pluginStyle);
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) // open editors redraw at once
                if (auto* c = juce::Desktop::getInstance().getComponent (i)) c->repaint();
        }
        if (o.noteNames != notenames::currentStyle.load() || o.noteFlats != notenames::currentFlats.load()
            || o.noteNamesEveryKey != notenames::everyKeyNamed())
        {
            notenames::currentStyle.store (juce::jlimit (0, 2, o.noteNames));
            notenames::currentFlats.store (o.noteFlats);
            if (o.noteNamesEveryKey != notenames::everyKeyNamed()) // (round 190vt: on = All notes; off from All = Root notes)
                notenames::setEveryKeyNamed (o.noteNamesEveryKey);
            for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i) // the keyboards redraw with the new names
                if (auto* c = juce::Desktop::getInstance().getComponent (i)) c->repaint();
        }
        if (o.rackPlayheadColumn != ChannelRackComponent::playheadColumn.load()
            || o.rackStepsChannelColour != ChannelRackComponent::stepsChannelColour.load())
        {
            ChannelRackComponent::playheadColumn.store (o.rackPlayheadColumn);
            ChannelRackComponent::stepsChannelColour.store (o.rackStepsChannelColour);
            self.rack.repaint();
        }
        if (o.gpuRendering != gpuRenderingEnabled())
            setGpuRenderingEnabled (o.gpuRendering);
        if (o.editorsInMainWindow != editorsInMainWindowSetting()) // round 190jy: the open docked editors move at once
        {
            setEditorsInMainWindow (o.editorsInMainWindow);
            self.saveUiSettings();
        }
        if (o.waveSpectral != ui::WaveformCache::spectral || o.waveStereo != ui::WaveformCache::stereo)
        {
            ui::WaveformCache::spectral = o.waveSpectral;
            ui::WaveformCache::stereo = o.waveStereo;
            ui::WaveformCache::getInstance()->settingsChanged();
        }
        if (o.typingPiano != self.typingPiano)
            self.setTypingPiano (o.typingPiano);
        if (o.scanAtStart != backgroundScanAtStart())
            setBackgroundScanAtStart (o.scanAtStart);
        if (o.defaultTemplate.toStdString() != defaultTemplate().toText())
            setDefaultTemplate (TemplateChoice::parse (o.defaultTemplate.toStdString()));
        if (o.startupProject != (int) startupProject())
            setStartupProject ((StartupProject) juce::jlimit (0, 2, o.startupProject));
        if (o.pluginSandbox != (int) pluginSandboxMode())
            setPluginSandboxMode ((SandboxMode) juce::jlimit (0, 4, o.pluginSandbox));
        if (runningAsAppImage() && o.menuEntry != appImageMenuEntryInstalled())
            setAppImageMenuEntry (o.menuEntry);
        editorlimit::enabled() = o.limitEditors;
        setSampleAccurateAutomation (o.sampleAccurateAutomation);
        if (o.pluginSubstitutes != pluginSubstitutesEnabled())
            setPluginSubstitutesEnabled (o.pluginSubstitutes);
        if (o.crashReports != (int) crashreporter::consent())
            crashreporter::setConsent ((crashreport::Consent) juce::jlimit (0, 2, o.crashReports));
        if (o.sessionCounter != sessioncounter::enabled()) // (round 190xv)
            sessioncounter::setEnabled (o.sessionCounter);
        updater::setAutomatic (o.checkUpdates);
        updater::setChannel (o.updateChannel == 0 ? update::Channel::stable : update::Channel::beta); // (saved only when it changes)
        remoteui::setEnabled (o.remoteControl);
        ChannelRackComponent::keepEditorsOpen = o.keepEditorsOpen;
        ChannelRackComponent::selectFirstChannelWithNotes = o.selectFirstChannelWithNotes;
        PianoRollComponent::monophonicPainting = o.monophonicPainting;
        mixerops::newTrackSlots() = juce::jlimit (1, maxEffectSlots, o.newTrackSlots); // (round 190qf; saved with the UI options below)
        if (std::exchange (meterscale::alternate(), o.alternateMeterScale) != o.alternateMeterScale) // (round 190lx: the meters' scale changed)
            self.repaint();
        self.engine.setDetachNewPlugins (o.detachNewPlugins);
        setEditorsDetached (o.detachNewPlugins); // (round 190ev)
        ChannelRackComponent::autoSelectLinked = o.autoSelectLinked;
        self.alternateUndo = o.alternateUndo;
        undokeys::sessionAlternateMode() = o.alternateUndo; // (round 190zb_c)
        EditorGlobals::get().rememberSeek = o.rememberSeek;
        autoclipplace::setAtPlayback (o.autoClipsAtPlayback);
        pluginkeys::newPluginsHostFirst() = o.disableTypingPriority;
        self.setLayoutStyle ((layoutstyle::Style) juce::jlimit (0, layoutstyle::count - 1, o.layoutStyle));
        AudioEngine::alsSessionOnPlaylist = o.alsSessionOnPlaylist;
        if (o.stretchedClipsLoop != stretchedClipsLoop())
        {
            setStretchedClipsLoop (o.stretchedClipsLoop);
            self.repaint(); // the Playlist draws what plays
        }
        PlaylistComponent::editPatternsIn = juce::jlimit (0, 3, o.editPatternsIn);
        knobwheel::mode() = knobwheel::clamp (o.knobWheel); // (issue #302)
        if (macmenu::clamp (o.macMenuBar) != macmenu::mode()) // (issue #322: the menus in or out of macOS's menu bar)
        {
            macmenu::mode() = macmenu::clamp (o.macMenuBar);
            self.applyMacMenu();
        }
        self.startup.splash = o.splash;
        if (o.supportNote != support::noteEnabled())
            support::setNoteEnabled (o.supportNote);
        if (o.openInRunning != windows::handOffEnabled()) // (round 190xd)
            windows::setHandOffEnabled (o.openInRunning);
        self.startup.sound = o.startupSound;
        self.engine.setUndoLevels (o.undoLevels);
        self.autosaveMinutes = prefs::clampAutosaveMinutes (o.autosaveMinutes);
        self.autosaveBeforeRisky = o.autosaveBeforeRisky;
        self.autosaveKeep = prefs::clampAutosaveKeep (o.autosaveKeep);
        self.askUnusedRecordings = o.askUnusedRecordings;
        self.askSaveWindow = o.askSaveWindow;
        self.backupWaitsForQuiet = o.backupWaitsForQuiet;
        self.backupLongestWaitMinutes = prefs::clampBackupLongestWait (o.backupLongestWaitMinutes);
        if (self.hoverValues && ! o.hoverValues && self.hoverTipShown)
            ui::hideValueTip();
        self.hoverValues = o.hoverValues;
        self.hoverTipShown = false;
        newProjectDefaults().autoCrossfades = o.crossfadesInNewProjects;
        newProjectDefaults().linkTracks = o.linkTracksInNewProjects;
        self.autosaveTicks = 0;
        self.saveUiSettings();
        if (o.uiFont != theme::savedUiFont())
            theme::saveUiFont (o.uiFont);
        if (o.textSize != theme::savedTextSize())
            theme::saveTextSize (o.textSize);
        if (o.boldText != theme::savedBoldText())
            theme::saveBoldText (o.boldText);
        if (o.condensedLabels != theme::savedCondensedLabels())
            theme::saveCondensedLabels (o.condensedLabels);
        if (o.language != i18n::saved())
            self.showLanguageChoice (o.language);
    };
    hooks.manageShortcuts = [safe] {
        if (safe != nullptr)
            safe->showShortcutManager();
    };
    // issue #412 (round 190vq): Settings › General › Shortcut set
    hooks.shortcutSet = [] { return (int) savedShortcutSet(); };
    hooks.setShortcutSet = [safe] (int set) {
        saveShortcutSet ((keys::ShortcutSet) set);
        if (safe == nullptr)
            return;
        safe->loadKeyMap();
        safe->setControlHints();
        safe->menuItemsChanged();
    };
    hooks.managePlugins = [safe] {
        if (safe != nullptr)
            safe->showPluginManager();
    };
    hooks.runAction = [safe] (const std::string& id) { return safe != nullptr && safe->runAction (id); };
    hooks.offlineChanged = [safe] { // round 190xr: the title says "(offline)"
        if (safe != nullptr)
            safe->updateTitle();
    };
    hooks.linkToggleShown = [safe] { return safe != nullptr && safe->toolbarLayout.isShown (toolbarlayout::Group::link); };
    hooks.toolbarGrouped = [safe] { return safe != nullptr && safe->toolbarLayout.grouped; }; // (rollup 0.1.32 step 2: the extras page)
    hooks.setToolbarGrouped = [safe] (bool on) {
        if (safe == nullptr || safe->toolbarLayout.grouped == on)
            return;
        auto layout = safe->toolbarLayout;
        layout.grouped = on;
        safe->setToolbarLayout (layout);
    };
    hooks.toolbarWorkTime = [safe] { return safe != nullptr && safe->toolbarLayout.isShown (toolbarlayout::Group::worktime); }; // (round 190ss)
    hooks.setToolbarWorkTime = [safe] (bool on) {
        if (safe == nullptr || safe->toolbarLayout.isShown (toolbarlayout::Group::worktime) == on)
            return;
        auto layout = safe->toolbarLayout;
        layout.setShown (toolbarlayout::Group::worktime, on);
        safe->setToolbarLayout (layout);
    };
    hooks.showLinkToggle = [safe] (bool on) {
        if (safe != nullptr)
            safe->showLinkToggle (on);
    };
    hooks.midiChanged = [safe] {
        if (safe != nullptr)
            safe->updateGamepad();
    };
    return hooks;
}

void MainComponent::showPluginManager()
{
    lynx::showPluginManager (engine, [safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe != nullptr)
            safe->openSettings ((int) SettingsPage::files);
    });
}

void MainComponent::showShortcutManager (const std::string& changeAction)
{
    // issue #438 (round 190xm): open already (its pin, its menu item): brought to the front. It was closed and opened again,
    // a flicker that dropped what the window showed
    if (changeAction.empty())
        if (auto* open = findToolWindow ("shortcuts"))
        {
            open->toFront (true);
            return;
        }
    lynx::showShortcutManager ([safe = juce::Component::SafePointer<MainComponent> (this)] {
        if (safe == nullptr)
            return;
        safe->loadKeyMap();
        safe->setControlHints();
        safe->menuItemsChanged();
        safe->pinStatesStamp = 0; // (round 190xm, #425: the pins' shortcuts follow on the timer's next look)
    }, keyMap.flFileKeys(), changeAction);
}

void MainComponent::showMissingFiles (bool afterOpening)
{
    if (afterOpening && platform::testMode()) // (LYNX_TEST_MODE: nothing waits for a click)
    {
        platform::testModeLog ("Missing files dialog after opening " + projectName);
        return;
    }
    MissingFilesInfo info;
    info.projectName = projectName;
    const auto fromFlp = importedFlpFile.existsAsFile() && currentFile == juce::File();
    info.fromFlStudio = fromFlp && importedFlpFile.hasFileExtension ("flp");
    const auto exists = [] (const std::string& path) { return juce::File::isAbsolutePath (lynx::utf8text::toJuce (path)) && juce::File (lynx::utf8text::toJuce (path)).existsAsFile(); };

    if (fromFlp)
    {
        // the import dropped the samples it couldn't find: its report keeps them (minus the ones located since)
        const auto& report = engine.getImportReport();
        for (const auto& m : report.missingFiles)
            info.files.push_back (m);
        info.plugins = engine.getMissingPluginDetails();
        info.autoRelocated = report.relocatedFiles;
        info.searchFolders.add (importedFlpFile.getParentDirectory().getFullPathName());
    }
    else
    {
        const auto& song = engine.getSong();
        info.files = findMissingSamples (song, exists);
        auto& host = engine.getPluginHost();
        auto addPlugin = [&info] (const PluginRef& ref, const std::string& user, const char* replacement) {
            const auto name = ref.name.empty() ? ref.id : ref.name;
            auto it = std::find_if (info.plugins.begin(), info.plugins.end(), [&] (const MissingPlugin& p) { return p.name == name; });
            if (it == info.plugins.end())
                it = info.plugins.insert (info.plugins.end(), MissingPlugin { name, {}, replacement });
            if (std::find (it->usedBy.begin(), it->usedBy.end(), user) == it->usedBy.end())
                it->usedBy.push_back (user);
        };
        for (const auto& c : song.channels)
            if (c.instrument == InstrumentKind::plugin && ! c.plugin.id.empty() && host.find (lynx::utf8text::toJuce (c.plugin.id)) == nullptr)
                addPlugin (c.plugin, c.name, "Silence: the channel keeps the plugin's settings until it is installed");
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (const auto& fx : song.mixer[t].effects)
                if (fx.kind == EffectKind::plugin && ! fx.plugin.id.empty() && host.find (lynx::utf8text::toJuce (fx.plugin.id)) == nullptr)
                    addPlugin (fx.plugin, song.mixer[t].name.empty() ? (t == 0 ? std::string ("Master") : "Insert " + std::to_string (t)) : song.mixer[t].name,
                               "Bypassed: the slot keeps the plugin's settings until it is installed");
        // played by a LYNX substitute until the original is installed
        for (std::size_t t = 0; t < song.mixer.size(); ++t)
            for (const auto& fx : song.mixer[t].effects)
                if (fx.isSubstitute())
                {
                    const auto name = substituteOriginalName (fx);
                    auto it = std::find_if (info.plugins.begin(), info.plugins.end(), [&] (const MissingPlugin& p) { return p.name == name; });
                    if (it == info.plugins.end())
                        it = info.plugins.insert (info.plugins.end(),
                                                  MissingPlugin { name, {}, TR_NOOP ("LYNX SHARE substitute: {0} (the original plugin is used again once it is installed). FL Studio plays a missing plugin's slot unprocessed: a substitute slot's menu › Bypass all LYNX SHARE substitutes of this project does the same"),
                                                                  effectInfo (fx.kind).name });
                    const auto user = song.mixer[t].name.empty() ? (t == 0 ? std::string ("Master") : "Insert " + std::to_string (t)) : song.mixer[t].name;
                    if (std::find (it->usedBy.begin(), it->usedBy.end(), user) == it->usedBy.end())
                        it->usedBy.push_back (user);
                }
        // installed, but failed to load: they play silence / are bypassed. Round 190rz: the host's line is "<name>: <why>",
        // and a plugin that is not installed fails to load too ("<name>: plugin not installed or not scanned"): it is
        // listed once, by its name above, not again as "installed but did not load"
        for (const auto& line : host.getLoadFailures())
            if (! listsFailure (info.plugins, line.toStdString()))
                info.plugins.push_back ({ line.toStdString(), {}, "Silence: the plugin is installed but did not load" });
        if (currentFile.existsAsFile())
            info.searchFolders.add (currentFile.getParentDirectory().getFullPathName());
    }

    if (afterOpening && info.files.empty() && info.plugins.empty())
    {
        if (fromFlp)
            showImportReport();
        return;
    }

    auto safe = juce::Component::SafePointer<MainComponent> (this);
    const auto flp = fromFlp ? importedFlpFile : juce::File();
    showMissingFilesDialog (
        std::move (info),
        [safe, flp] (const std::map<std::string, std::string>& relocations) {
            if (safe == nullptr)
                return;
            if (flp != juce::File())
            {
                // FL import: imported again with the located samples (the channels become samplers, slices are read...)
                juce::String error;
                if (! safe->engine.importFlpFile (flp, error, relocations, true))
                    ui::showCouldNotOpen (flp, error);
            }
            else
                safe->engine.editSong ([&relocations] (Song& s) { applyRelocations (s, relocations); });
            safe->updateTitle();
        },
        [safe, afterOpening, fromFlp] {
            if (safe != nullptr && afterOpening && fromFlp)
                safe->showImportReport();
        });
}

juce::PopupMenu MainComponent::makeSwitchAudioClipsMenu (bool selectedOnly)
{
    // FL's groups where LYNX has a match (Realtime: Resample), LYNX's stretch engine, and its Ableton-style warp modes
    juce::PopupMenu m;
    auto item = [this, &m, selectedOnly] (const char* name, bool keepPitch, StretchMethod method) {
        m.addItem (tr (name), [this, selectedOnly, keepPitch, method, name] { switchAudioClips (selectedOnly, keepPitch, method, tr (name)); });
    };
    m.addSectionHeader (tr ("Realtime"));
    item (TR_NOOP ("Resample"), false, StretchMethod::general);
    m.addSectionHeader (tr ("Stretch engine"));
    item (TR_NOOP ("General"), true, StretchMethod::general);
    item (TR_NOOP ("Drums / transients"), true, StretchMethod::transients);
    item (TR_NOOP ("Vocal / mono"), true, StretchMethod::mono);
    m.addSectionHeader (tr ("Warp (Ableton-style)"));
    item (TR_NOOP ("Beats"), true, StretchMethod::beats);
    item (TR_NOOP ("Tones"), true, StretchMethod::tones);
    item (TR_NOOP ("Texture"), true, StretchMethod::texture);
    item (TR_NOOP ("Complex"), true, StretchMethod::complex);
    return m;
}

void MainComponent::switchAudioClips (bool selectedOnly, bool keepPitch, StretchMethod method, const juce::String& modeName)
{
    // FL's FUN_01213a20 (REA round 181b): the error when there is none, else a question, then the change (undoable)
    std::vector<int> channels;
    if (selectedOnly)
        channels = engine.getSelectedChannels();
    else
        for (int i = 0; i < (int) engine.getSong().channels.size(); ++i)
            channels.push_back (i);
    if (audioClipsAmong (engine.getSong(), channels) == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Error"),
                                                selectedOnly ? tr ("No audio clip channels were selected.") : tr ("No audio clip channels were found."));
        return;
    }
    const auto text = selectedOnly ? tr ("Selected audio clip channels will be set to {0} mode. Some channels may need manual time adjustment.", { modeName })
                                   : tr ("All audio clip channels will be set to {0} mode. Some channels may need manual time adjustment.", { modeName });
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle (tr ("Confirm"))
                       .withMessage (text)
                       .withButton (tr ("OK"))
                       .withButton (tr ("Cancel"));
    juce::AlertWindow::showAsync (options, [this, channels, keepPitch, method] (int result) {
        if (result == 1)
            engine.editSong ([&channels, keepPitch, method] (Song& s) { setStretchOfAudioClips (s, channels, keepPitch, method); });
    });
}

void MainComponent::saveClipboardToBrowser (bool midi)
{
    // FL's FUN_0124d070 (REA round 181b): the clipboard as "Audio clipboard.wav" / "MIDI clipboard.mid" in the
    // Browser's Clipboard files
    juce::File file;
    if (midi)
    {
        if (const auto smf = midiclipboard::get())
            file = audioclipboard::save ("MIDI clipboard", ".mid", smf->getData(), smf->getSize());
        else
            return;
    }
    else
    {
        const auto data = audioclipboard::wav();
        if (data.empty())
            return;
        file = audioclipboard::save ("Audio clipboard", ".wav", data.data(), data.size());
    }
    if (file == juce::File())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Error"),
                                                tr ("Unable to create folder: {0}", { audioclipboard::folder().getFullPathName() }));
        return;
    }
    browser.refreshRoots();
    ui::savedFile (tr ("Saved to Clipboard files"), file); // (round 190qx)
}

void MainComponent::confirmPrepareForMidiExport()
{
    // FL's text, without its "(no undo)": this edit can be undone in LYNX
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle (tr ("Confirm"))
                       .withMessage (tr ("All of the channels are about to be turned into MIDI Out channels in order to allow output to a MIDI file."))
                       .withButton (tr ("OK"))
                       .withButton (tr ("Cancel"));
    juce::AlertWindow::showAsync (options, [this] (int result) {
        if (result == 1)
            engine.editSongStructural ([] (Song& s) { prepareForMidiExport (s); });
    });
}

void MainComponent::changeDeclickOfSelectedClips (int mode)
{
    const auto selected = engine.getSelectedChannels();
    if (audioClipsAmong (engine.getSong(), selected) == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("No selection"), tr ("There are no audio clip channels selected."));
        return;
    }
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::QuestionIcon)
                       .withTitle (tr ("Change declicking mode?"))
                       .withMessage (tr ("Change the declicking mode of all selected audio clip channels?"))
                       .withButton (tr ("OK"))
                       .withButton (tr ("Cancel"));
    juce::AlertWindow::showAsync (options, [this, selected, mode] (int result) {
        if (result == 1)
            engine.editSong ([&selected, mode] (Song& s) { setDeclickOfAudioClips (s, selected, mode); });
    });
}

juce::String MainComponent::smartDisableNoticeText (int off, int total) const
{
    // (the hint bar's two lines: short, the macro's name in full)
    return tr ("Tip: Smart disable is off on {0} of {1} effects. Try Tools > Macros > Switch smart disable for all plugins",
               { juce::String (off), juce::String (total) });
}

void MainComponent::showSmartDisableTip (int off, int total, bool firstTimeNotice)
{
    const auto text = smartDisableNoticeText (off, total);
    perfMeter.setSmartDisableTip (text);
    if (! firstTimeNotice)
        return;
    // once: the first project that needs it (the CPU meter's hint keeps it for every such project)
    const auto shown = PluginHost::settingsFolder().getChildFile ("smart-disable-tip.txt");
    if (safewrite::existsLatest (shown))
        return;
    safewrite::saveSetting (shown, "1");
    ui::postNotice ({ text }, 20000);
}

void MainComponent::smartTipTick()
{
    if (! smartTip.armed)
        return;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (now - smartTip.armedAt > 120000.0) // (never stopped long enough with a device: given up)
    {
        smartTip.armed = false;
        return;
    }
    // the stopped load: the device running, the song stopped, after a second to settle; 3 s of the meter's values
    if (engine.getDeviceManager().getCurrentAudioDevice() == nullptr || engine.bounceStillPlaying())
    {
        smartTip.since = now;
        smartTip.loadSum = 0.0;
        smartTip.samples = 0;
        return;
    }
    if (now - smartTip.since < 1000.0)
        return;
    smartTip.loadSum += engine.getDeviceManager().getCpuUsage();
    ++smartTip.samples;
    if (now - smartTip.since < 4000.0 || smartTip.samples < 10)
        return;
    smartTip.armed = false;
    const auto load = smartTip.loadSum / smartTip.samples;
    const auto c = smarttip::count (engine.getSong());
    if (smarttip::due (c, load))
        showSmartDisableTip (c.off, c.total, true);
}

void MainComponent::switchSmartDisableForAll()
{
    perfMeter.setSmartDisableTip ({}); // (round 190ok: the tip's advice taken)
    // FL's Tools › Macros › "Switch smart disable for all plugins" (FLEngine FUN_0124d430, REA round 139): every
    // effect slot of every insert is set to smart disable, and so is every plugin channel (round 190ok, D2: LYNX's hosted
    // instruments now sleep through silence as FL's generators do)
    engine.editSong ([] (Song& s) {
        for (auto& track : s.mixer)
            for (auto& slot : track.effects)
                slot.smartDisable = true;
        for (auto& c : s.channels)
            if (c.instrument == InstrumentKind::plugin)
                c.setSmartDisable (true);
    });
}

void MainComponent::exportAudio (int format)
{
    // FL's render window selects the Master in the Mixer as it opens (round 190my, live check 190my A2: "Mixer - Master",
    // still after Cancel; REA FormShow FUN_00c51750 → FUN_00c4d0b0) — so the Current track renders on the Master
    mixer.selectTrack (0);
    noteTipSignal ("exportAudio"); // (round 191u f1)
    showExportDialog (engine, currentFile.getParentDirectory(), projectName, format);
}

void MainComponent::exportForOtherApps()
{
    engine.capturePluginStates();
    showOtherAppsExportDialog (engine,
                               currentFile != juce::File() ? currentFile.getParentDirectory()
                                                           : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                               projectStem (projectName));
}

void MainComponent::importMidiFile()
{
    const auto folder = currentFile.existsAsFile() ? currentFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    fileChooser = lynx::ui::makeFileChooser (tr ("Import MIDI file"), folder, "*.mid;*.midi");
    juce::Component::SafePointer<MainComponent> safe (this);
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc) {
        const auto file = fc.getResult();
        if (safe == nullptr || file == juce::File())
            return;
        safe->importMidiFileWithWindow (file);
    });
}

// FL's "Import MIDI data" window for a file (File › Import › MIDI file, and a .mid dropped on the Channel rack below its
// channels: FL 2026 opens the same window there, with its new-channel options; round 190qj)
void MainComponent::importMidiFileWithWindow (const juce::File& file)
{
    juce::String error;
    const auto midi = MidiFileIo::parseFile (file, error);
    if (! midi)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"), error);
        return;
    }
    static MidiFileIo::ImportOptions remembered; // FL keeps the window's choices
    juce::Component::SafePointer<MainComponent> safe (this);
    showMidiImportDialog (file.getFileName(), *midi, remembered, false, [safe, file] (const MidiFileIo::ImportOptions& o) {
        remembered = o;
        if (safe != nullptr)
            safe->importMidiFile (file, o);
    });
}

void MainComponent::importAudioFile()
{
    const auto folder = currentFile.existsAsFile() ? currentFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    fileChooser = lynx::ui::makeFileChooser (tr ("Import audio file"), folder, engine.getSampleLibrary().wildcard());
    juce::Component::SafePointer<MainComponent> safe (this);
    lynx::ui::launchChooser (fileChooser,
                             juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                             [safe] (const juce::FileChooser& fc) {
                                 juce::StringArray files;
                                 for (const auto& f : fc.getResults())
                                     if (f.existsAsFile())
                                         files.add (f.getFullPathName());
                                 if (safe == nullptr || files.isEmpty())
                                     return;
                                 safe->showPanel (Panel::playlist);
                                 safe->playlist.placeFilesAtPlayhead (files); // (the drop's code: core of #366)
                             });
}

void MainComponent::importTracksFromProject()
{
    const auto folder = currentFile.existsAsFile() ? currentFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    fileChooser = lynx::ui::makeFileChooser (tr ("Import tracks from another project"), folder,
                                             juce::String ("*") + ProjectFile::extension
                                                 + ";*.flp;*.als;*.flm;*.songtmpl;*.band;projectData;ProjectData;*.blx;*.dawproject;*.mod;*.xm;*.s3m;*.it;*.mmp;*.mmpz"
                                                 + ";*.mid;*.midi;*.zip"); // (round 190yh: AudioEngine::readOtherProject reads them)
    juce::Component::SafePointer<MainComponent> safe (this);
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc) {
        if (const auto file = fc.getResult(); safe != nullptr && (file.existsAsFile() || file.isDirectory()))
            safe->importTracksFrom (file);
    });
}

void MainComponent::importTracksFrom (const juce::File& picked)
{
    auto file = picked;
    if (const auto band = ProjectPackage::garageBandPackage (file); band != juce::File()) // (a file inside a .band package)
        file = band;
    auto other = std::make_shared<AudioEngine::OtherProject>();
    juce::String error;
    juce::MouseCursor::showWaitCursor();
    const auto read = engine.readOtherProject (file, *other, error);
    juce::MouseCursor::hideWaitCursor();
    if (! read)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"), error);
        return;
    }
    // the samples the importer could not find go back on their channels, for the Missing files window below
    std::vector<std::pair<std::string, std::vector<std::string>>> missing;
    for (const auto& m : other->report.missingFiles)
        missing.push_back ({ m.path, m.usedBy });
    trackimport::restoreMissingPaths (other->song, missing);

    const auto& song = engine.getSong();
    const auto selection = exportopts::hasSelection (song) ? song.loopStart : (std::int64_t) -1;
    juce::Component::SafePointer<MainComponent> safe (this);
    showTrackImportDialog (file.getFileName(), other->song, selection, [safe, other, file] (const TrackImportChoice& choice) {
        if (safe == nullptr)
            return;
        if (choice.tracks.empty() && choice.options.channels.empty())
        {
            ui::postHint ({ tr ("No track was chosen: nothing was imported") }, 3000);
            return;
        }
        trackimport::Result result;
        safe->engine.editSongStructural ([&] (Song& s) { result = trackimport::importTracks (s, other->song, choice.tracks, choice.options); });
        other->decoded.clear(); // (the rack has its samples now)
        safe->playlist.repaint();
        ui::postHint ({ tr ("Imported {0} track(s) from {1}", { juce::String ((int) result.tracks.size()), file.getFileName() }) }, 4000);
        const auto report = trackImportReport (result, file.getFileName(), other->missingPlugins, &other->report); // (round 190yw)
        platform::testModeLog ("track import: " + report.replaceCharacter ('\n', '|'));

        // what the new channels and inserts lack on this computer: the Missing files window, for them only
        Song added;
        added.channels.clear();
        added.patterns.clear();
        const auto& now = safe->engine.getSong();
        for (const auto c : result.channels)
            if (c >= 0 && c < (int) now.channels.size())
                added.channels.push_back (now.channels[(std::size_t) c]);
        added.mixer.assign (1, MixerTrack {});
        for (const auto t : result.inserts)
            if (t > 0 && t < (int) now.mixer.size())
                added.mixer.push_back (now.mixer[(std::size_t) t]);
        const auto exists = [] (const std::string& path) {
            return juce::File::isAbsolutePath (lynx::utf8text::toJuce (path)) && juce::File (lynx::utf8text::toJuce (path)).existsAsFile();
        };
        MissingFilesInfo info;
        info.files = findMissingSamples (added, exists);
        info.projectName = file.getFileNameWithoutExtension();
        info.searchFolders.add (file.getParentDirectory().getFullPathName());
        if (! info.files.empty() && ! platform::testMode())
        {
            juce::Component::SafePointer<MainComponent> again (safe.getComponent());
            showMissingFilesDialog (std::move (info), [again] (const std::map<std::string, std::string>& relocations) {
                if (again != nullptr)
                    again->engine.editSong ([&relocations] (Song& s) { applyRelocations (s, relocations); });
            });
        }
        else if (! info.files.empty())
            platform::testModeLog ("track import: Missing files window for " + juce::String ((int) info.files.size()) + " sample(s)");
        if (! result.notes.empty() || ! other->missingPlugins.isEmpty() || ! importReportLines (other->report).isEmpty())
        {
            if (platform::testMode())
                return;
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Import tracks from another project"), report);
        }
    });
}

void MainComponent::importMidiFile (const juce::File& file, const MidiFileIo::ImportOptions& o)
{
    juce::String error;
    if (o.newProject)
    {
        confirmDiscard ([this, file, o] {
            Song song;
            juce::String err;
            if (! MidiFileIo::importInto (song, file, o, err))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"), err);
                return;
            }
            engine.stop();
            engine.rewind();
            engine.setSong (std::move (song));
            currentFile = juce::File();
            projectName = file.getFileNameWithoutExtension();
            importedSuffix = " " + tr ("(imported from MIDI)");
            importedFileName = file.getFileName(); // (round 190xw: the Simple save status)
            updateTitle();
        });
        return;
    }

    auto song = engine.getSong();
    if (! MidiFileIo::importInto (song, file, o, error))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"), error);
        return;
    }
    engine.editSong ([&song] (Song& s) { s = std::move (song); });
    showPanel (Panel::channelRack);
}

void MainComponent::exportMidiFile()
{
    // round 190zz (sub-round B decision 2, FL-exact: live190gu capture fl-export-midi-file-render-form): FL's File › Export ›
    // "MIDI file..." opens the render form with MID chosen; the export window's MID box writes the notes (190zz-B)
    exportAudio (exportFormatMidi);
}

// Round 190sp (QUEUE 0.1.33 item 21): the project file is written on a worker thread, as MainComponent::autosave writes the
// backup: here the song is copied (the plugins' states were read by the caller), the copy and the window layout go to the
// worker, which keeps the replaced version (a checked copy into the backup folder, FL's "Song (overwritten on ... at ...)")
// and writes the project through the checked writer (ProjectFile::save, engine/SafeWrite.h: a temporary file, flushed,
// then renamed).
// The project is marked saved now, from this copy: an edit made while the file is written marks it modified again.
// finishSave runs on the message thread once the file is written (or at once from finishPendingSave).
// Round 191p: the plugins' settings, for a save; the names of the ones that did not give theirs in time (the project then
// holds the last ones LYNX had from them)
juce::StringArray MainComponent::capturePluginStatesForSave()
{
    engine.capturePluginStates();
    stateNoticesSeen = pluginStateNotices(); // (the save says it, below)
    return pluginStatesNotRead (true);
}

void MainComponent::tellStatesNotSaved (const juce::StringArray& plugins, std::function<void()> afterSaved)
{
    engine.markModified(); // (what those plugins hold is not on disk: Save changes? asks again)
    auto options = juce::MessageBoxOptions()
                       .withIconType (juce::MessageBoxIconType::WarningIcon)
                       .withTitle (tr ("Some plugin settings were not saved"))
                       .withMessage (tr ("No answer in time from: {0}", { plugins.joinIntoString (", ") }) + "\n\n"
                                     + tr ("The project was saved with the last settings LYNX SHARE knew, and stays marked as changed. Save again in a moment."))
                       .withButton (tr ("Save again"));
    if (afterSaved)
        options = options.withButton (tr ("Continue without them"));
    options = options.withButton (tr ("Close"));
    juce::AlertWindow::showAsync (options, [safe = juce::Component::SafePointer<MainComponent> (this), afterSaved] (int result) {
        if (safe == nullptr)
            return;
        if (result == 1)
            safe->writeProjectFile (safe->currentFile, afterSaved, true);
        else if (result == 2 && afterSaved) // (JUCE: the last button is 0)
            afterSaved();
    });
}

void MainComponent::writeProjectInBackground (const juce::File& file, bool keepReplacedCopy, std::function<void()> onSaved)
{
    finishPendingSave();
    auto job = std::make_shared<SaveJob>();
    job->file = file;
    job->onSaved = std::move (onSaved);
    const auto folder = autosaveFolder();
    // round 190zu-C (M-saveLoad 00d385): whether the file is there to be copied is asked on the worker (a stat of the
    // project's own drive here could wait behind that drive's writes while the song plays); round 192b: the copy's name in
    // the backup folder as well (no stem: no copy wanted)
    if (keepReplacedCopy && ! file.isAChildOf (folder))
        job->stem = projectStem (file.getFileNameWithoutExtension());
    auto copy = std::make_shared<Song> (engine.getSong());
    auto layout = currentWindowLayout();
    engine.markSaved();
    pendingSave = job;
    juce::Thread::launch ([job, copy, layout = std::move (layout), folder, keep = autosaveKeep, safe = juce::Component::SafePointer<MainComponent> (this)]() mutable {
        if (job->stem.isNotEmpty() && job->file.existsAsFile()) // (round 190zu-C: asked here; else nothing to copy)
        {
            HeldBackupName held; // (until the copy is there)
            job->backup = newBackupFile (folder, job->stem, safety::BackupKind::overwritten, held);
            // (a copy that fails keeps the older backups: no rotation, as before; finishSave says so, round 190xu)
            job->backupOk = safewrite::copyFile (job->file, job->backup, job->backupError);
        }
        job->ok = ProjectFile::save (*copy, job->file, job->error, layout);
        job->bytes = job->ok ? (std::int64_t) job->file.getSize() : -1; // (round 190zu-C: the size, read on the worker)
        if (job->backupOk) // (round 190zu-C: the rotation here, not on the message thread)
        {
            rotateBackupsIn (folder, job->stem, keep, job->backup.getFileNameWithoutExtension());
            job->rotated = true;
        }
        copy.reset(); // (the song's copy is freed here, not on the message thread)
        juce::MessageManager::callAsync ([safe, job] {
            if (safe != nullptr)
                safe->finishSave (job);
        });
        job->written.signal(); // (after the message is posted: a quit that waits on this finds it queued)
    });
}

void MainComponent::finishPendingSave()
{
    if (const auto job = pendingSave)
    {
        job->written.wait (-1);
        finishSave (job);
    }
}

void MainComponent::finishSave (const std::shared_ptr<SaveJob>& job)
{
    if (std::exchange (job->finished, true))
        return;
    if (pendingSave == job)
        pendingSave.reset();
    if (job->backupOk && ! job->rotated)
        rotateBackups (job->stem); // (the rotation deletes the oldest backups: only after a good copy, round 190rm)
    if (! job->ok)
    {
        engine.markModified(); // (not on disk: Save changes? asks again)
        if (! explainSaveFailure (job->file, job->error)) // (round 191s)
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"), job->error);
        return;
    }
    // round 190xu (audit J-saveSafety row 1336): the copy of the version this save replaced could not be written. The
    // project itself is saved; say so once, as a failed autosave does, instead of losing the copy silently
    if (job->backup != juce::File() && ! job->backupOk)
    {
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = "save.copyFailed";
        n.text = tr ("The backup copy could not be written");
        n.detail = trKeys ("{0}. The project is saved, but the copy of its previous version is missing; the older backups are kept.",
                           { (job->backupError.isNotEmpty() ? job->backupError : job->backup.getFullPathName()).trimCharactersAtEnd (".") });
        n.holdMs = 10 * 60 * 1000;
        ui::notify (std::move (n));
    }
    if (job->onSaved)
    {
        pendingSaveBytes = job->bytes; // (round 190zu-C: for warnIfProjectTooBig in onSaved)
        job->onSaved();
        pendingSaveBytes = -1;
    }
}

// Issue #251 follow-up (round 190sq): where the first save of a new project goes with "Always collect and save" on
static juce::File projectFolderFile (const juce::File& chosen)
{
    return juce::File (lynx::utf8text::toJuce (projectFolderSavePath (chosen.getFullPathName().toStdString(), ProjectFile::extension))
                           .replaceCharacter ('/', juce::File::getSeparatorChar()));
}

void MainComponent::save (bool askForFile, std::function<void()> afterSaved)
{
    finishPendingSave(); // (round 190sp: one save at a time; the one still being written ends first, its file named)
    commitSongNotes(); // (round 190ch: notes still being typed are part of what is saved)

    // a project opened from the backup folder is saved somewhere else (old backups there are deleted)
    if (! askForFile && currentFile != juce::File() && ! currentFile.isAChildOf (autosaveFolder()))
    {
        writeProjectFile (ProjectFile::withProjectExtension (currentFile), afterSaved, true);
        return;
    }

    // round 190pl (--demo file.save): a take's Save as... writes the file the script gave, without the file dialog (it would
    // show the computer's folders)
    if (demo::active() && demoSaveTarget != juce::File())
    {
        const auto file = ProjectFile::withProjectExtension (std::exchange (demoSaveTarget, juce::File()));
        file.getParentDirectory().createDirectory();
        writeProjectFile (file, afterSaved, true);
        return;
    }

    // PR #373 (DERALKERAL; round 190ue, FL 2026 checked live): the first save of a project never saved (Ctrl+S, File › Save
    // as..., Save new version) opens FL's own Save as window (TNewProjForm), unless its "Don't show this in the future" was
    // ticked (Settings › General › Backup brings it back); a saved project's Save as... is the regular file dialog, as in
    // FL, or the window too with the LYNX extra "file.saveWindowAlways". (A check that gives the dialog's answer itself,
    // round 190sq, keeps the file dialog's way.)
    const auto neverSaved = currentFile == juce::File() || currentFile.isAChildOf (autosaveFolder());
    if (saveChoiceForCheck == juce::File() && saveOpensWindow (neverSaved, askSaveWindow, saveextras::saveWindowAlways()))
    {
        openSaveProjectDialog (afterSaved, false);
        return;
    }
    chooseSaveFile (afterSaved);
}

void MainComponent::chooseSaveFile (std::function<void()> afterSaved)
{
    // the regular file dialog (FL's Save as... of a saved project, and the Save as window's Skip)
    auto write = [this, afterSaved] (const juce::File& file) { writeProjectFile (file, afterSaved, true); };
    const auto startFolder = currentFile.isAChildOf (autosaveFolder()) ? juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                                       : currentFile.getParentDirectory();
    // Issue #251 follow-up (round 190sq, LYNX extra "Always collect and save" on): the first save of a new project (never
    // saved as a .lynx: untitled, from a template, imported, or a backup being looked at) makes a folder named after it,
    // as Live does, and the dialog's title says so. Off: saved where the dialog says (FL).
    const auto ownFolder = saveextras::alwaysCollect() && (currentFile == juce::File() || currentFile.isAChildOf (autosaveFolder()));
    // (issue #251: FL's Save as also offers its zipped loop package, "Zipped song file (*.zip)")
    fileChooser = lynx::ui::makeFileChooser (ownFolder ? tr ("Save project (a folder named after it is created)") : tr ("Save project"), startFolder,
                                             juce::String ("*") + ProjectFile::extension + ";*.zip");
    saveDialogTitleForCheck = ownFolder ? tr ("Save project (a folder named after it is created)") : tr ("Save project");

    const auto onChosen = [this, write, ownFolder] (const juce::File& chosen) {
                                  if (chosen == juce::File())
                                      return;
                                  if (chosen.hasFileExtension ("zip")) // FL: a .zip name saves the zipped loop package
                                  {
                                      writePackage (chosen);
                                      return;
                                  }
                                  auto file = ProjectFile::withProjectExtension (chosen);
                                  if (ownFolder)
                                  {
                                      file = projectFolderFile (file);
                                      // (a project of that name in its folder already, or a file where the folder would go: never written over)
                                      const auto folder = file.getParentDirectory();
                                      if (file.existsAsFile() || folder.existsAsFile())
                                      {
                                          juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                                                  tr ("{0} already exists. Choose another name or folder.",
                                                                                      { (folder.existsAsFile() ? folder : file).getFullPathName() }));
                                          return;
                                      }
                                      if (! folder.isDirectory() && ! folder.createDirectory())
                                      {
                                          if (explainSaveFailure (folder, {})) // (round 191s)
                                              return;
                                          juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                                                  "could not create " + folder.getFullPathName());
                                          return;
                                      }
                                  }
                                  // the dialog's overwrite warning was about the name typed, without the extension
                                  if (file != chosen && file != currentFile && file.existsAsFile())
                                  {
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not save: see the reason below, then try again"),
                                                                              tr ("{0} already exists. Choose another name or folder.", { file.getFullPathName() }));
                                      return;
                                  }
                                  if (! file.isAChildOf (autosaveFolder()))
                                  {
                                      write (file);
                                      return;
                                  }
                                  // FL warns the same way: the backup folder is cleaned up as new backups arrive
                                  auto* w = new juce::AlertWindow (tr ("Save in the backup folder?"),
                                                                   tr ("This folder keeps LYNX SHARE's automatic backups and old ones are deleted as new "
                                                                       "ones arrive, so a project saved here can be lost. If you opened a backup, save it "
                                                                       "somewhere else."),
                                                                   juce::MessageBoxIconType::WarningIcon);
                                  w->addButton (tr ("Save anyway"), 1);
                                  w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                                  w->enterModalState (true, juce::ModalCallbackFunction::create ([write, file] (int r) {
                                                          if (r == 1)
                                                              write (file);
                                                      }),
                                                      true);
                              };
    // (round 190sq: a check gives the dialog's answer itself)
    if (saveChoiceForCheck != juce::File())
    {
        fileChooser = nullptr;
        onChosen (std::exchange (saveChoiceForCheck, juce::File()));
        return;
    }
    lynx::ui::launchChooser (fileChooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [onChosen] (const juce::FileChooser& chooser) { onChosen (chooser.getResult()); });
}

void MainComponent::writeProjectFile (const juce::File& file, std::function<void()> afterSaved, bool collectSamples)
{
    // round 190yw (J-multiWindow, LYNX extra): another LYNX SHARE window has this file open too: the last save would win
    // without a word. Asked once per file; "Switch to that window" saves nothing.
    if (file != sharedSaveConfirmed)
    {
        if (const auto pid = otherWindowWith (file); pid != 0)
        {
            auto* w = new juce::AlertWindow (tr ("{0} is also open in another LYNX SHARE window", { file.getFileName() }),
                                             tr ("Saving here replaces the file that window saves to, and its next save replaces yours."),
                                             juce::MessageBoxIconType::WarningIcon);
            w->addButton (tr ("Save anyway"), 1);
            w->addButton (tr ("Switch to that window"), 2);
            w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), file, afterSaved, collectSamples, pid] (int r) {
                                    if (r == 1 && safe != nullptr)
                                    {
                                        safe->sharedSaveConfirmed = file;
                                        safe->writeProjectFile (file, afterSaved, collectSamples);
                                    }
                                    else if (r == 2)
                                    {
                                        windows::allowToFront (pid);
                                        windows::send (pid, "activate");
                                    }
                                }),
                                true);
            return;
        }
    }
    const uitrace::Scope trace ("save: message thread", false);
    const auto notRead = capturePluginStatesForSave(); // plugin state lives in the plugins; copy it before saving
    engine.markCreatedNow();      // issue #231: every saved project carries Project info › Created (FL's "started on")
    // issue #251 (round 190qo, LYNX extra "Always collect and save"): the files from outside the project's folder are
    // copied into <folder>/Samples/Imported and the project uses them, before it is written
    if (collectSamples && saveextras::alwaysCollect() && ! file.isAChildOf (autosaveFolder()))
    {
        std::map<std::string, std::string> relink;
        ProjectPackage::Result collected;
        juce::String collectError;
        if (! ProjectPackage::collectIntoProject (engine.getSong(), file.getParentDirectory(), relink, collected, collectError))
            ui::postHint ({ tr ("Could not copy: see the reason below, then try again"), collectError, false, false }, 5000);
        else
        {
            if (! relink.empty())
                engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });
            if (collected.files > 0)
                ui::postHint ({ tr ("{0} files copied into {1}. The project now uses the copies and is saved.",
                                    { juce::String (collected.files), file.getParentDirectory().getChildFile ("Samples").getChildFile ("Imported").getFullPathName() }),
                                {}, false, false }, 5000);
        }
    }

    // round 190sp: the version this save replaces goes to the backup folder (like FL), then the project is written: both
    // on a worker, in that order (they were 0.1-1.4 s of the message thread's time)
    writeProjectInBackground (file, true, [this, file, afterSaved, notRead] {
        // round 190mr (DF-147); round 190zu-C: the size the worker wrote (a stat of the file here waited behind a slow
        // disk's flush: the message thread stalled 2 s, once 98 s, saving to a network / WSL drive while playing)
        warnIfProjectTooBig (file, pendingSaveBytes);
        rememberRecent (file);
        currentFile = file;
        projectName = file.getFileNameWithoutExtension();
        importedSuffix = {};
        importedFileName = {};
        if (! notRead.isEmpty()) // (round 191p: what follows — closing, another project — waits for the user's answer)
        {
            tellStatesNotSaved (notRead, afterSaved);
            updateTitle();
            return;
        }
        updateTitle();
        if (afterSaved)
            afterSaved();
    });
}

void MainComponent::openSaveProjectDialog (std::function<void()> afterSaved, bool forNewFolder)
{
    // PR #373 (DERALKERAL; round 190ue): FL 2026's Save as window. A project never saved starts at LYNX's projects folder
    // with FL's "Project_N" (or the name it has: an imported or templated project); a saved one (the LYNX extra) starts
    // where its folder is, offering its own name (FL's "_2" when that is taken).
    const auto neverSaved = currentFile == juce::File() || currentFile.isAChildOf (autosaveFolder());
    SaveProjectSetup setup;
    setup.folder = neverSaved ? (saveWindowFolderForCheck != juce::File() ? saveWindowFolderForCheck : defaultProjectsFolder())
                              : currentFile.getParentDirectory();
    // a project in a folder of its own: offer the folder it sits in, so the new project folder is not made inside it
    if (! neverSaved && setup.folder.getFileName() == currentFile.getFileNameWithoutExtension())
        setup.folder = setup.folder.getParentDirectory();
    setup.folder.createDirectory();
    if (saveWindowFolderForCheck != juce::File())
        setup.defaultFolder = saveWindowFolderForCheck;
    setup.name = neverSaved ? (currentFile == juce::File() ? projectName : juce::String()) : currentFile.getFileNameWithoutExtension();
    setup.ownFolder = true;
    // FL's default is on (its Settings › Project › Data folder › "Copy used samples to the project folder")
    setup.copySamples = true;
    setup.info = engine.getSong().info;
    juce::ignoreUnused (forNewFolder); // (Save to new project folder: the same window, a project folder on by default)
    showSaveProjectDialog (setup, [safe = juce::Component::SafePointer<MainComponent> (this), afterSaved] (SaveProjectRequest request) {
        if (safe != nullptr)
            safe->saveFromWindow (request, afterSaved);
    });
}

void MainComponent::saveFromWindow (const SaveProjectRequest& request, std::function<void()> afterSaved)
{
    if (request.dontShowAgain && askSaveWindow) // (FL's "Don't show this in the future"; Settings › General › Backup undoes it)
    {
        askSaveWindow = false;
        saveUiSettings();
    }
    if (request.kind == SaveProjectRequest::Kind::skip)
    {
        chooseSaveFile (afterSaved);
        return;
    }
    const auto file = request.file;
    auto write = [safe = juce::Component::SafePointer<MainComponent> (this), request, afterSaved] {
        if (safe == nullptr)
            return;
        auto& self = *safe;
        const auto folder = request.file.getParentDirectory();
        // Information...: the title, author, web link and genre as the window left them
        const auto& now = self.engine.getSong().info;
        if (now.title != request.info.title || now.author != request.info.author || now.url != request.info.url || now.genre != request.info.genre)
            self.engine.editSong ([info = request.info] (Song& song) {
                song.info.title = info.title;
                song.info.author = info.author;
                song.info.url = info.url;
                song.info.genre = info.genre;
            });
        // FL's "Move / Copy / Don't move or copy files created for this project to the folder": this session's takes still
        // in the global recordings folder go to <folder>/Audio/Recorded and the project uses them (as Save to new project
        // folder). Move: the originals are then offered for deletion as unused when the project closes; Copy: they stay.
        if (request.ownFolder && request.createdFiles != 2)
        {
            const auto recorded = folder.getChildFile (safety::recordedSubfolder);
            std::map<std::string, std::string> relink;
            juce::Array<juce::File> kept;
            const auto used = safety::referencedSamples (self.engine.getSong());
            for (const auto& take : self.engine.getSessionRecordings())
                if (take.existsAsFile() && take.isAChildOf (AudioEngine::defaultRecordingFolder())
                    && std::any_of (used.begin(), used.end(), [&take] (const std::string& p) { return safety::samePath (p, take.getFullPathName().toStdString()); }))
                {
                    recorded.createDirectory();
                    const auto copy = recorded.getNonexistentChildFile (take.getFileNameWithoutExtension(), take.getFileExtension(), false);
                    if (take.copyFileTo (copy))
                    {
                        relink[take.getFullPathName().toStdString()] = copy.getFullPathName().toStdString();
                        kept.add (take);
                    }
                }
            if (! relink.empty())
                self.engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });
            if (request.createdFiles == 1 && ! kept.isEmpty())
                self.engine.forgetRecordings (std::vector<juce::File> (kept.begin(), kept.end())); // (Copy: never offered for deletion)
        }
        // "Copy used samples to the project folder" (FL's default): the files from outside the folder into
        // <folder>/Samples/Imported, the project uses the copies; also when "Always collect and save" is off
        if (request.copySamples)
        {
            std::map<std::string, std::string> relink;
            ProjectPackage::Result collected;
            juce::String collectError;
            if (! ProjectPackage::collectIntoProject (self.engine.getSong(), folder, relink, collected, collectError))
                ui::postHint ({ tr ("Could not copy: see the reason below, then try again"), collectError, false, false }, 5000);
            else
            {
                if (! relink.empty())
                    self.engine.editSong ([&relink] (Song& song) { applyRelocations (song, relink); });
                if (collected.files > 0 || ! collected.missing.isEmpty())
                    ui::postHint ({ tr ("{0} files copied into {1}. The project now uses the copies and is saved.",
                                        { juce::String (collected.files), folder.getChildFile ("Samples").getChildFile ("Imported").getFullPathName() }),
                                    collected.missing.isEmpty() ? juce::String() : collected.missing.joinIntoString (", "), false, false }, 5000);
            }
        }
        self.writeProjectFile (request.file, afterSaved, false); // (the samples were copied above, or the window said not to)
    };
    if (! file.isAChildOf (autosaveFolder()))
    {
        write();
        return;
    }
    // FL warns the same way: the backup folder is cleaned up as new backups arrive
    auto* w = new juce::AlertWindow (tr ("Save in the backup folder?"),
                                     tr ("This folder keeps LYNX SHARE's automatic backups and old ones are deleted as new "
                                         "ones arrive, so a project saved here can be lost. If you opened a backup, save it "
                                         "somewhere else."),
                                     juce::MessageBoxIconType::WarningIcon);
    w->addButton (tr ("Save anyway"), 1);
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([write] (int r) {
                            if (r == 1)
                                write();
                        }),
                        true);
}

// round 190on (P2): the command palette's magnifier, a square as tall as the row: at the row's left (Clip-launch: right of
// the menus) or at its right end (Pattern / Simple: the hint bar's row); hidden when the row has no room for it and
// 150 px of the rest
void MainComponent::placePaletteButton (juce::Rectangle<int>& row, bool atRight, int fieldKeep, int iconKeep)
{
    const auto side = juce::jmin (row.getHeight(), 26);
    // round 191u (round 2, item a1; extra toolbar.searchField, owner decision O2): a field reading "Search ( ? )" where the
    // row keeps `fieldKeep` px for the rest (the FL toolbar's hint bar: FL's 240); below that the magnifier alone, which
    // then stays while the row keeps `iconKeep` px
    auto width = side;
    auto keep = 150;
    if (discover::searchField)
    {
        const auto text = tr ("Search ( ? )");
        paletteButton.setText (text);
        const auto field = juce::jmin (memoIdealWidth (searchPlaceMemo, paletteButton, text, side), 170);
        if (row.getWidth() >= field + fieldKeep)
            width = field;
        else
        {
            paletteButton.setText ({});
            keep = iconKeep;
        }
    }
    else
        paletteButton.setText ({});
    const auto isField = width > side;
    if (paletteFieldLook != isField)
    {
        paletteFieldLook = isField;
        paletteButton.setFlat (! isField); // (the field: the button's own fill and edge, as a search box; the icon: flat)
    }
    if (row.getWidth() < width + keep)
    {
        paletteButton.setVisible (false);
        return;
    }
    const auto box = atRight ? row.removeFromRight (width) : row.removeFromLeft (width);
    if (atRight)
        row.removeFromRight (4);
    paletteButton.setBounds (box.withSizeKeepingCentre (width, side));
    paletteButton.setVisible (true);
    paletteButton.repaint(); // (its picture holds the toolbar under it: placed again, drawn again)
}

// round 191u (round 3, item c3): the layout switch at the row's left (or right), as wide as its text (at most 130 px),
// when the row keeps `keep` px beside it (the project's name, the hint). Short of that: its icon alone (`iconOnly`; the
// tooltip and the menu name the layout), else hidden. Returns whether it was placed.
bool MainComponent::placeLayoutSwitch (juce::Rectangle<int>& row, int keep, bool iconOnly, bool atRight)
{
    const auto hide = [this] {
        layoutSwitchButton.setVisible (false);
        return false;
    };
    if (! discover::layoutSwitch)
        return hide();
    const auto side = juce::jmin (row.getHeight(), 24);
    const auto text = tr (discover::layoutShortName (layoutStyle));
    layoutSwitchButton.setText (text);
    auto width = juce::jmin (memoIdealWidth (switchPlaceMemo, layoutSwitchButton, text, side), 130);
    if (row.getWidth() < width + keep && iconOnly)
    {
        layoutSwitchButton.setText ({});
        width = side;
    }
    if (row.getWidth() < width + keep)
        return hide();
    const auto r = atRight ? row.removeFromRight (width) : row.removeFromLeft (width);
    layoutSwitchButton.setBounds (r.withSizeKeepingCentre (width, side));
    atRight ? row.removeFromRight (6) : row.removeFromLeft (8);
    layoutSwitchButton.setVisible (true);
    layoutSwitchButton.repaint(); // (as the Search field's)
    return true;
}

// round 191u (perf): the Search field's and the layout switch's pictures hold what paint() draws under them (the band, the
// wells, the hint well): one number of everything that can change there without placing them again, checked each paint
void MainComponent::refreshButtonBackdrops()
{
    using namespace theme;
    const auto mix = [] (std::uint64_t a, std::uint64_t v) { return (a ^ v) * 0x100000001b3ull; };
    auto key = mix (mix (mix (0x2545f4914f6cdd1dull, (std::uint64_t) toolbarLook), (std::uint64_t) toolbarHeight), (std::uint64_t) getWidth());
    for (auto c : { colour::bg1, colour::bg2, colour::bg3, colour::bg4, colour::border, colour::borderStrong,
                    colour::areas::toolbarTop(), colour::areas::toolbarFoot(), colour::areas::toolbar() })
        key = mix (key, c.getARGB());
    key = mix (mix (mix (key, colour::areas::tones ? 7u : 11u), toolbarLayout.separators ? 13u : 17u), toolbarLayout.grouped ? 19u : 23u);
    if (key == buttonBackdropKey)
        return;
    buttonBackdropKey = key;
    for (auto* b : { &paletteButton, &layoutSwitchButton })
        if (auto* picture = b->getCachedComponentImage())
            picture->invalidateAll(); // (this frame paints them after paint(): drawn again now)
}

juce::String MainComponent::layoutSwitchForCheck() const
{
    if (! layoutSwitchButton.isVisible())
        return {};
    // (IconButton keeps its text to itself: the icon alone is a square)
    return layoutSwitchButton.getWidth() <= layoutSwitchButton.getHeight() + 2 ? juce::String ("(icon)") : tr (discover::layoutShortName (layoutStyle));
}

juce::PopupMenu MainComponent::layoutSwitchMenu()
{
    using layoutstyle::Style;
    juce::PopupMenu menu;
    for (const auto style : { Style::pattern, Style::clipLaunch, Style::simple })
        menu.addItem (tr (discover::layoutMenuName (style)), true, layoutStyle == style, [this, style] {
            setLayoutStyle (style);
            saveUiSettings();
        });
    menu.addSeparator();
    menu.addSubMenu (tr ("Work like"), workLikeMenu());
    return menu;
}

void MainComponent::showLayoutSwitchMenu()
{
    layoutSwitchMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&layoutSwitchButton));
}

void MainComponent::placeHintBar (juce::Rectangle<int> row)
{
    // the read-out takes the right part of the hint row once something was tweaked (2/5 of it, 170..280 px), and
    // only when the hint keeps at least 220 px
    const auto readoutWidth = juce::jlimit (170, 280, row.getWidth() * 2 / 5);
    if (tweakReadout.hasContent() && row.getWidth() - readoutWidth - 6 >= 220)
    {
        tweakReadout.setBounds (row.removeFromRight (readoutWidth));
        tweakReadout.setVisible (true);
        row.removeFromRight (6);
    }
    else
    {
        tweakReadout.setVisible (false);
        tweakReadout.setBounds ({});
    }
    hintBar.setVisible (true);
    hintBar.setBounds (row);
}

// Settings › General › "Show a control's value next to the mouse..." (round 177d, pain point 10; off by default = FL,
// whose value shows in the hint bar only): the value the hint bar shows for the control under the mouse, in the
// drag read-out's pill just above the cursor. A drag shows its own read-out, so nothing here while one runs.
void MainComponent::updateHoverValue (juce::Component* hovered, const ui::Hint& hint, bool live, std::optional<juce::Point<float>> mouseAt)
{
    if (live)
    {
        hoverTipShown = false; // (the drag's read-out owns the pill now)
        return;
    }
    // (round 190qk, on by default now: the pointer as the hint read it this tick — no second query of the pointer, which is
    // a round trip to the X server on Linux; nothing hovered: nothing to read)
    if (hovered == nullptr || ! mouseAt)
    {
        if (hoverTipShown)
            ui::hideValueTip();
        hoverTipShown = false;
        return;
    }
    const auto at = mouseAt->roundToInt();
    const auto show = hovered != nullptr && hint.value.isNotEmpty() && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()
                      && (hovered->getTopLevelComponent() == getTopLevelComponent()
                          || (bool) hovered->getTopLevelComponent()->getProperties().getWithDefault ("lynxNativeChild", false));
    if (! show)
    {
        if (hoverTipShown)
            ui::hideValueTip();
        hoverTipShown = false;
        return;
    }
    if (hoverTipShown && hint.value == hoverTipText && at == hoverTipAt)
        return;
    hoverTipShown = true;
    hoverTipText = hint.value;
    hoverTipAt = at;
    ui::showHoverValueTip (*hovered, juce::Rectangle<int> (1, 18).withCentre (hovered->getLocalPoint (nullptr, at)), hint.value); // (#501, round 190yv: it glides)
}

void MainComponent::refreshTweakReadout()
{
    const auto had = tweakReadout.hasContent();
    if (const auto t = engine.getLastTweaked (0))
        tweakReadout.setContent (describeAutomationTarget (engine, *t), describeTargetValue (engine, *t));
    else
        tweakReadout.setContent ({}, {});
    if (had != tweakReadout.hasContent())
        resized(); // the read-out appears (or goes, with its target)
}

juce::PopupMenu MainComponent::makeLastTweakedMenu (int which)
{
    juce::PopupMenu menu;
    const auto target = engine.getLastTweaked (which);
    if (! target)
    {
        menu.addItem (tr ("No parameter"), false, false, [] {});
        return menu;
    }

    // as FL: the parameter's name, then the items of its own menu (events, automation clip, remote control, value)
    const auto valueNow = describeTargetValue (engine, *target); // (round 162d: with its value, as the read-out shows it)
    ui::addItemHeader (menu, tr ("Parameter"), describeAutomationTarget (engine, *target) + (valueNow.isNotEmpty() ? ": " + valueNow : juce::String()),
                       juce::Colours::transparentBlack);
    addLastTweakedItems (menu, *target);
    return menu;
}

juce::PopupMenu MainComponent::getMultilinkMenuForSnapshot()
{
    // (round 190df: FL's menu, then LYNX's own items; round 190ey: with multilink off, the last tweaked control's own
    // menu as FL's left column, captioned with its name)
    return multilinkButtonMenu (engine, [this] (juce::PopupMenu& column) {
        if (const auto target = engine.getLastTweaked (0))
        {
            column.addSectionHeader (describeAutomationTarget (engine, *target));
            addLastTweakedItems (column, *target);
        }
    });
}

void MainComponent::addLastTweakedItems (juce::PopupMenu& menu, const AutomationTarget& target)
{
    addAutomationItem (menu, engine, target, true);
    menu.addSectionHeader (tr ("Value"));
    const auto value = engine.currentTargetValue (target);
    menu.addItem (tr ("Copy value"), value >= 0.0f, false, [value] { lastTweakedClipboard() = value; });
    menu.addItem (tr ("Paste value"), lastTweakedClipboard() >= 0.0f, false, [this, t = target] { setTweakedValue (t, lastTweakedClipboard()); });
    menu.addItem (tr ("Type in value..."), value >= 0.0f, false, [this, t = target, value] {
        auto spec = ui::percentSpec (describeAutomationTarget (engine, t), value);
        ui::typeValue (*this, spec, value, [this, t] (double v) { setTweakedValue (t, (float) v); });
    });
}

float& MainComponent::lastTweakedClipboard()
{
    static float copied = -1.0f;
    return copied;
}

void MainComponent::setTweakedValue (const AutomationTarget& target, float value)
{
    value = juce::jlimit (0.0f, 1.0f, value);
    auto plugin = false;
    engine.editSong ([&] (Song& s) {
        if (target.kind == AutomationTargetKind::tempo)
            clipops::followTempo (s, tempoFromValue (value)); // (issue #87: audio clips follow)
        else
            plugin = ! s.setTargetValue (target, value);
    });
    if (plugin)
    {
        if (target.kind == AutomationTargetKind::channelParam)
            if (auto* p = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (target.index).get()))
                p->setParameterFromUi (target.param, value);
        if (target.kind == AutomationTargetKind::effectParam)
            if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (target.index, target.slot).get()))
                p->setParameterFromUi (target.param, value);
    }
    engine.noteTweaked (target);
}

// Round gap190og (coverage live4:deviceview-0012): the Clip-launch layout's Edit menu has Live's second block, Cut Ctrl+X,
// Copy Ctrl+C, Paste Ctrl+V, Duplicate Ctrl+D, Delete Del [SHOT /mnt/e/lynx-work/live190gu/screens-live/live-edit-menu.png].
// They act where the keyboard is, as the keys do: on the Device View's selected device ("Edit menu commands such as cut,
// copy, paste, and duplicate can be used on devices. Pasted devices are inserted in front of the selected device", Live 12
// manual) — also when nothing in the window has the keyboard and the Device View shows — otherwise on the focused view
// (the clip grid's slot, the Playlist...), through its own key handling.
void MainComponent::addLiveEditItems (juce::PopupMenu& menu)
{
    menu.addSeparator();
    const juce::Component::SafePointer<juce::Component> focused (juce::Component::getCurrentlyFocusedComponent());
    const auto inside = focused != nullptr && (focused.getComponent() == this || isParentOf (focused.getComponent()));
    const auto devices = detailView != nullptr
                      && (detailView->devicesHaveFocus (focused.getComponent())
                          || (! inside && detailView->isVisible() && ui::showingOrShot (*detailView) && detailView->getPage() == DetailView::Page::devices));
    using C = DetailView::EditCommand;
    struct Item
    {
        const char* text;
        const char* key;
        C command;
        juce::KeyPress press;
    };
    const auto ctrl = juce::ModifierKeys::commandModifier;
    const Item items[] = { { TR_NOOP ("Cut"), "Ctrl+X", C::cut, juce::KeyPress ('x', ctrl, 0) },
                           { TR_NOOP ("Copy"), "Ctrl+C", C::copy, juce::KeyPress ('c', ctrl, 0) },
                           { TR_NOOP ("Paste"), "Ctrl+V", C::paste, juce::KeyPress ('v', ctrl, 0) },
                           { TR_NOOP ("Duplicate"), "Ctrl+D", C::duplicate, juce::KeyPress ('d', ctrl, 0) },
                           { TR_NOOP ("Delete"), "Del", C::remove, juce::KeyPress (juce::KeyPress::deleteKey) } };
    for (const auto& item : items)
    {
        const auto enabled = devices ? detailView->canEditDevice (item.command) : inside;
        menu.addItem (tr (item.text) + "\t" + item.key, enabled, false, [this, focused, devices, command = item.command, press = item.press] {
            if (devices)
            {
                if (detailView != nullptr)
                    detailView->editDevice (command);
                return;
            }
            for (auto* c = focused.getComponent(); c != nullptr; c = c->getParentComponent())
                if (c->keyPressed (press))
                    return;
        });
    }
    menu.addSeparator();
}

juce::StringArray MainComponent::getMenuBarNames()
{
    // FL's menu bar order (REA round 139): FILE EDIT ADD PATTERNS VIEW OPTIONS TOOLS HELP
    // issue #232 stage 2 (round 190nz, LYNX extra): WINDOW before HELP while other LYNX SHARE windows are open
    // round 190pb (WG-11): the ADD title has its own key ("Add" is also every Add button): German takes Live's term for
    // this menu, "Erzeugen", so the German toolbar keeps every panel at 1920 px; the other languages keep their "Add"
    const auto add = trc ("@menu bar: Add");
    juce::StringArray names { tr ("File"), tr ("Edit"), add, tr ("Patterns"), tr ("View"), tr ("Options"), tr ("Tools"), tr ("Help") };
    if (windowMenuShown)
        names.insert (7, tr ("Window"));
    if (patternsMenuHidden()) // (round 190xw: the Simple and Clip-launch layouts have no PATTERNS menu)
        names.remove (3);
    return names;
}

// The open LYNX SHARE windows (this one ticked): a click brings that window to the front (ui/LynxWindows.h)
juce::PopupMenu MainComponent::windowMenu()
{
    juce::PopupMenu menu;
    menu.addSectionHeader (tr ("LYNX SHARE windows"));
    const auto untitled = tr ("Untitled");
    const auto playing = [] (const juce::String& type, const juce::String& name) {
        return name.isEmpty() && type.isEmpty() ? juce::String() : "   (" + tr ("plays through {0}", { name.isNotEmpty() ? name : type }) + ")";
    };
    const auto own = windowaudio::openDevice (engine.getDeviceManager());
    menu.addItem (tr ("{0} (this window)", { projectName.isNotEmpty() ? projectName : untitled }) + playing (own.type, own.name), true, true, [] {});
    for (const auto& e : windows::others())
        menu.addItem ((e.project.isNotEmpty() ? e.project : untitled) + playing (e.deviceType, e.deviceName), [pid = e.pid] {
            windows::allowToFront (pid);
            if (! windows::send (pid, "activate"))
                ui::postHint ({ tr ("That window is no longer open") }, 3000);
        });
    if (windowAudio != nullptr && windowAudio->holder() != 0)
    {
        menu.addSeparator();
        menu.addItem (tr ("Make this window the one that plays"), [this] {
            if (windowAudio != nullptr)
                windowAudio->playHere();
        });
    }
    menu.addSeparator();
    menu.addItem (tr ("Open in new window..."), [this] { chooseFileToOpenInNewWindow(); });
    return menu;
}

void MainComponent::openHandedOffFile (const juce::File& file)
{
    if (! juce::File::isAbsolutePath (file.getFullPathName()) || ! file.existsAsFile())
        return;
    // Round 190xd: never while recording (no window to the front, no "save changes?" over the take): the file waits, named
    // in the hint bar, and opens once the recording stops
    if (engine.isRecording() || engine.isRecordingAudioTakes())
    {
        pendingHandedOff = file;
        ui::postNotice ({ tr ("{0} opens when the recording stops", { file.getFileName() }) }, 6000);
        if (! handOffWait.isTimerRunning())
            handOffWait.startTimer (500);
        return;
    }
    if (auto* top = getTopLevelComponent())
    {
        if (auto* peer = top->getPeer(); peer != nullptr && peer->isMinimised())
            peer->setMinimised (false);
        juce::Process::makeForegroundProcess();
        top->toFront (true);
    }
    if (platform::testMode())
        platform::testModeLog ("file handed over by another start: " + file.getFileName());
    openFileRequest (file);
}

void MainComponent::windowMessage (const juce::String& verb, int from)
{
    if (verb == "activate")
    {
        if (auto* top = getTopLevelComponent())
        {
            if (auto* peer = top->getPeer(); peer != nullptr && peer->isMinimised())
                peer->setMinimised (false);
            juce::Process::makeForegroundProcess();
            top->toFront (true);
        }
        if (platform::testMode())
            platform::testModeLog ("window activated by " + juce::String (from));
        return;
    }
    if (windowAudio != nullptr)
        windowAudio->received (verb, from);
    if (verb == "hello" || verb == "bye" || verb == "changed")
    {
        const auto shown = ! windows::others().empty();
        if (shown != std::exchange (windowMenuShown, shown))
        {
            menuItemsChanged();
            resized(); // (the toolbar makes room for the menu bar's new width)
        }
    }
}

juce::PopupMenu MainComponent::buildBarMenu (int barIndex, const juce::String&)
{
    juce::PopupMenu menu;
    barIndex = fullBarIndex (barIndex); // (round 190xw: the bar's index without PATTERNS in Simple / Clip-launch)
    // the bar's position → the menu built below (0 File, 1 Edit, 2 View, 3 Patterns, 4 Options, 5 Help, 10 Add, 11 Tools)
    static constexpr int menus[] = { 0, 1, 10, 3, 2, 4, 11, 5 };
    if (windowMenuShown) // (issue #232: WINDOW sits before HELP)
    {
        if (barIndex == 7)
            return windowMenu();
        if (barIndex > 7)
            --barIndex;
    }
    const auto index = juce::isPositiveAndBelow (barIndex, (int) std::size (menus)) ? menus[barIndex] : 5;
    // round qafix190kq (QA-8): in the Clip-launch / Simple layouts the View menu is not split into the two columns of a
    // menu taller than 70 % of the screen (JUCE fix 40, FL's split): "Layout style" landed in the first column, and its
    // submenu opened beside the menu's outer edge (issue #18, core/MenuPlacement.h), beyond the second column. Live's and
    // BandLab's View menus are one column; it stays one column while it fits on the screen (JUCE fix 42 reads this
    // property of the menu's target: the menu bar opens the menu built here right away). The Pattern layout keeps FL's split.
    menuBar.getProperties().set ("lynxOneColumnMenu", index == 2 && layoutStyle != layoutstyle::Style::pattern);

    if (index == 10)
    {
        // FL's ADD menu: a channel (LYNX's instruments and the installed plugins), a pattern, the plugin tools
        // (round 190on: not while the command palette lists the menus — every generator's preset folders are read for it,
        // seconds on a big install; the palette's user adds channels with the Plugin picker)
        if (! indexingMenusForPalette && layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr)
        {
            // round 190uq (Discord 12-03): the Simple layout has no Channel rack, a track is its instrument: Add adds tracks
            menu.addSectionHeader (tr ("Track"));
            simpleWorkflow->addTrackMenuItems (menu);
            quickpick::addFolderViewItems (menu, engine);
        }
        else if (! indexingMenusForPalette)
        {
            menu.addSectionHeader (tr ("Channel"));
            rack.addInstrumentItems (menu, -1);
            // the Channel Rack's and the mixer slots' view switch (Categories / Simple / Tree), so that the three menus are
            // one (issue #104)
            quickpick::addFolderViewItems (menu, engine);
        }
        menu.addSectionHeader (tr ("Other"));
        // FL's "Automation for last tweaked parameter" (Add_AutoLastMenu → FUN_01231100, REA round 143)
        const auto last = engine.getLastTweaked (0);
        menu.addItem ((last ? tr ("Automation for last tweaked parameter ({0})", { describeAutomationTarget (engine, *last) })
                            : tr ("Automation for last tweaked parameter"))
                          + shortcutText ("automation.lastTweaked"),
                      last.has_value(), false, [this] { runAction ("automation.lastTweaked"); });
        menu.addItem (tr ("Pattern"), [this] { appendNewPattern(); });
        menu.addItem (tr ("Plugin manager..."), [this] { showPluginManager(); });
        // round 190zb_c (H-scan ac4ab4): FL's Add › Refresh plugin list (fast scan): new plugin files listed, no plugin code run
        menu.addItem (tr ("Refresh plugin list (fast scan)"), ! engine.getPluginHost().backgroundScan().running, false, [this] {
            engine.getPluginHost().startBackgroundFastScan();
            fastScanFromMenu191k() = true; // (round 191k-B: FL's box when it ends)
        });
        return menu;
    }

    if (index == 11)
    {
        // FL's TOOLS menu, with the tools LYNX has (REA round 139)
        menu.addItem (tr ("Browser find") + shortcutText ("browser.search"), [this] {
            showPanel (Panel::browser);
            browser.focusSearch();
        });
        {
            // FL's One-click audio recording submenu (OneClickRecMenu, round 190dx; [FORM] and live 190cq): a caption, then
            // Into Edison (FL's default item) and Into playlist
            juce::PopupMenu oneClick;
            oneClick.addSectionHeader (tr ("I want to record audio..."));
            oneClick.addItem (tr ("Into Edison audio editor/recorder"), [this] { oneClickRecord ((int) oneclick::Into::edison); });
            oneClick.addItem (tr ("Into playlist as an audio clip"), [this] { oneClickRecord ((int) oneclick::Into::playlist); });
            menu.addSubMenu (tr ("One-click audio recording"), oneClick);
        }
        // FL's Tools menu has these two here; they work on the selected channel's Piano Roll (round 181b)
        menu.addItem (tr ("Riff machine..."), [this] {
            openPianoRoll();
            pianoRoll.runAction ("pianoRoll.riffMachine");
        });
        menu.addItem (tr ("Chord progression tool..."), [this] {
            openPianoRoll();
            pianoRoll.runAction ("pianoRoll.chordProgression");
        });
        menu.addItem (tr ("Plugin performance monitor..."), [this] { showPluginMonitor (engine); });
        // round 191u (round 3, item e1): LYNX's own tools go to their own section at the end ("menus.flExact": here, as in 0.1.34)
        const auto addLynxTools = [this] (juce::PopupMenu& to) {
            to.addItem (tr ("Modulators..."), [this] { openModulators (engine); }); // round 177b: LYNX's own (FL has none)
            // round 190vj (LYNX's own, 0.1.34 block C): tempo, key, Camelot, length and loudness of a file, and audio from a link
            to.addItem (tr ("Analyze sample...") + shortcutText ("tools.analyseSample"), [this] { openAnalyseSample ({}); });
            to.addItem (tr ("Get audio from a link..."), [this] { analysesample::openForLink (engine); });
            // round 192f (#550): the clips selected in the Playlist onto a lead vocal
            to.addItem (tr ("Align to a lead vocal..."), ui::vocalaligndlg::canUse (engine, playlist.getSelectedClips()), false,
                        [this] { ui::vocalaligndlg::open (engine, playlist.getSelectedClips(), [this] { playlist.repaint(); }); });
        };
        if (discover::flExactMenus())
            addLynxTools (menu);
        // FL's Clipboard and Score logger sections, in FL's place (round 181b)
        menu.addSectionHeader (tr ("Clipboard"));
        menu.addItem (tr ("Save audio clipboard to browser"), audioclipboard::hasAudio(), false, [this] { saveClipboardToBrowser (false); });
        menu.addItem (tr ("Save MIDI clipboard to browser"), midiclipboard::hasMidi(), false, [this] { saveClipboardToBrowser (true); });
        {
            // FL's score logger (REA round 165f): the notes played lately, recording or not, into the current pattern
            menu.addSectionHeader (tr ("Score logger"));
            juce::PopupMenu dumpMenu;
            for (const auto minutes : { 2, 5, 10, 20, 30 })
                dumpMenu.addItem (tr ("Last {0} minutes", { juce::String (minutes) }), [this, minutes] { dumpScoreLog (minutes); });
            menu.addSubMenu (tr ("Dump score log to selected pattern"), dumpMenu);
            menu.addItem (tr ("Clear log"), ! engine.scoreLogEmpty(), false, [this] {
                auto options = juce::MessageBoxOptions()
                                   .withIconType (juce::MessageBoxIconType::WarningIcon)
                                   .withTitle (tr ("Score logger"))
                                   .withMessage (tr ("This will clear all logged notes!"))
                                   .withButton (tr ("Clear log"))
                                   .withButton (tr ("Cancel"));
                juce::AlertWindow::showAsync (options, [this] (int result) {
                    if (result == 1)
                        engine.clearScoreLog();
                });
            });
        }
        addAudioLoggerMenu (menu); // FL's Tools menu has it just above "Last tweaked parameters"
        // FL's "Last tweaked parameters" section (LastTweaked1Menu / LastTweaked2Menu → FUN_0123d1d0, REA round 143):
        // the parameter's own menu for the last two moved controls
        menu.addSectionHeader (tr ("Last tweaked parameters"));
        menu.addSubMenu (tr ("Last tweaked"), makeLastTweakedMenu (0), engine.getLastTweaked (0).has_value());
        menu.addSubMenu (tr ("Next to last tweaked"), makeLastTweakedMenu (1), engine.getLastTweaked (1).has_value());
        menu.addSectionHeader (tr ("Macros"));
        menu.addItem (tr ("Stop sound") + shortcutText ("tools.stopSound"), [this] { engine.stopSound(); });
        // FL's next item, MacroCancelRecordingAction (round 187a; REA 169k §2.3): greyed while not recording
        menu.addItem (tr ("Cancel recording"), engine.isRecording(), false, [this] { engine.cancelRecording(); });
        menu.addSeparator();
        // FL's Macros order (round 181b; [DFM] mainmenu, round 168f)
        menu.addItem (tr ("Prepare for performance mode..."), [this] { prepareForPerformance(); });
        menu.addItem (tr ("Prepare for MIDI export"), [this] { confirmPrepareForMidiExport(); });
        menu.addItem (tr ("Select unused channels"), [this] {
            showPanel (Panel::channelRack);
            rack.selectUnused();
        });
        menu.addItem (tr ("Purge unused audio clips"), [this] { playlist.runAction ("playlist.purgeUnusedAudio"); });
        menu.addItem (tr ("Switch smart disable for all plugins"), [this] { switchSmartDisableForAll(); });
        // FL's two Switch items, with LYNX's own modes inside (user's decision, round 181b)
        menu.addSubMenu (tr ("Switch all audio clip channels to"), makeSwitchAudioClipsMenu (false));
        menu.addSubMenu (tr ("Switch selected audio clip channels to"), makeSwitchAudioClipsMenu (true));
        menu.addItem (tr ("Lock all playlist tracks to content"), [this] { playlist.runAction ("playlist.lockAllToContent"); });
        menu.addItem (tr ("Unlock all playlist tracks from content"), [this] { playlist.runAction ("playlist.unlockAllFromContent"); });
        menu.addItem (tr ("Reset empty playlist tracks"), [this] { playlist.runAction ("playlist.resetEmptyTracks"); });
        // FL's next item (round 190cd; FL's main menu, rea190bc mainmenu_toolbar-0262): every audio editor loaded in a
        // mixer slot is taken out, its slot left empty. FL asks first and keeps the item enabled with no instance (live
        // check 190cq, shots edison190cd-07a / 07b); LYNX keeps it one undo step.
        menu.addItem (tr ("Remove all Edison instances"), [this] { askRemoveAllEdisonInstances (engine); });
        // greyed until the project has a file, as in FL 2026 (seen in an unsaved project, round 181b)
        menu.addItem (tr ("Delete unused files and save project"), currentFile != juce::File(), false, [this] { deleteUnusedRecordingsAndSave(); });
        // FL's next item (round 190i, issue #116; FL 2026's Tools menu, shots fl2-01 / fl2-02): every plugin editor
        // docked in the desktop (FL's word: Attached) or in a window of its own
        if (nativechild::dockingEnabled())
        {
            juce::PopupMenu editors;
            editors.addItem (tr ("Attached"), [this] { PluginWindows::setAllDetached (engine, false); });
            editors.addItem (tr ("Detached"), [this] { PluginWindows::setAllDetached (engine, true); });
            menu.addSubMenu (tr ("Switch all plugin editors to"), editors);
        }
        {
            juce::PopupMenu declick;
            int mode = 0;
            for (const auto* name : { TR_NOOP ("Out only (no bleeding)"), TR_NOOP ("Transient (no bleeding)"), TR_NOOP ("Transient (bleeding)"),
                                      TR_NOOP ("Generic (bleeding)"), TR_NOOP ("Smooth (bleeding)"), TR_NOOP ("Crossfade (bleeding)") })
            {
                declick.addItem (tr (name), [this, mode] { changeDeclickOfSelectedClips (mode); });
                ++mode;
            }
            menu.addSubMenu (tr ("Change declicking for selected channels to"), declick);
        }
        menu.addItem (tr ("Collect project samples into a folder..."), [this] { collectSamples(); });
        if (! discover::flExactMenus())
        {
            menu.addSectionHeader ("LYNX SHARE"); // (the product's name)
            addLynxTools (menu);
            menu.addItem (tr ("Reference match..."), [this] { showReferenceMatch(); });
            menu.addItem (tr ("Chord helper") + "...", [this] {
                openPianoRoll();
                pianoRoll.runAction ("pianoRoll.chordHelper");
            });
        }
        return menu;
    }

    if (index == 0)
    {
        // FL names the default template in the item ("New (Basic with limiter)", REA_rodada186a); LYNX's own default: "New"
        const auto startTemplate = defaultTemplate();
        menu.addItem ((startTemplate.isLynxDefault() ? tr ("New") : tr ("New") + " (" + templateChoiceName (startTemplate) + ")") + shortcutText ("file.new"),
                      [this] { newProject(); });
        menu.addItem (tr ("New project..."), [this] { newProject (true); });

        // FL's File › New from template (REA_rodada186a): the templates, the user's after LYNX's own, then "Change default
        // template..." (FL's last item; it opens Settings › General where the default is chosen)
        juce::PopupMenu templates;
        const auto addTemplate = [this] (juce::PopupMenu& to, const TemplateChoice& choice) {
            to.addItem (templateChoiceName (choice), [this, choice] {
                confirmDiscard ([this, choice] {
                    auto song = makeFromTemplate (choice);
                    if (! song)
                    {
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("New from template"),
                                                                ui::couldNotOpenText (templateFileOf (choice), tr ("{0} could not be opened.", { templateChoiceName (choice) })));
                        return;
                    }
                    startNewProject (std::move (*song), {});
                });
            });
        };
        // round 190yw (J-templates): the user's templates as FL shows its own (each subfolder a submenu, then the
        // folder's templates; .flp and .als ones too), then FL Studio's installed templates when FL is on this computer
        const auto choices = availableTemplates (true);
        for (const auto& choice : choices)
            if (choice.kind == TemplateChoice::Kind::builtIn)
                addTemplate (templates, choice);
        const auto addKind = [&] (TemplateChoice::Kind kind) {
            if (std::none_of (choices.begin(), choices.end(), [kind] (const TemplateChoice& c) { return c.kind == kind; }))
                return;
            templates.addSeparator();
            if (kind == TemplateChoice::Kind::flStudio)
                templates.addSectionHeader (tr ("FL Studio"));
            addTemplateTree (templates, choices, kind, [&] (juce::PopupMenu& to, std::size_t index) { addTemplate (to, choices[index]); });
        };
        addKind (TemplateChoice::Kind::user);
        addKind (TemplateChoice::Kind::flStudio);
        templates.addSeparator();
        templates.addItem (tr ("Change default template..."), [this] { openSettings (3); });
        menu.addSubMenu (tr ("New from template"), templates);
        menu.addItem (tr ("Open...") + shortcutText ("file.open"), [this] { chooseFileToOpen(); });
        // round 190ap: a project that will not open, or crashes while it loads: its plugins stay off until switched on
        menu.addItem (tr ("Open without third-party plugins..."), [this] { chooseFileToOpenWithoutPlugins(); });
        {
            // issue #232 (round 190ns, LYNX extra; FL Studio opens one project at a time): another project beside this one,
            // in a window of its own, without closing this one; the recent projects one click away
            juce::PopupMenu newWindow;
            newWindow.addItem (tr ("Open..."), [this] { chooseFileToOpenInNewWindow(); });
            newWindow.addItem (tr ("Start-up project"), [this] { openInNewWindow ({}); });
            if (recent.getNumFiles() > 0)
                newWindow.addSectionHeader (tr ("Recent projects"));
            for (int i = 0; i < juce::jmin (recent.getNumFiles(), 10); ++i)
            {
                const auto file = recent.getFile (i);
                newWindow.addItem (file.getFileName() + "  (" + file.getParentDirectory().getFileName() + ")", file.existsAsFile() && file != currentFile,
                                   false, [this, file] { openInNewWindow (file); });
            }
            menu.addSubMenu (tr ("Open in new window"), newWindow);
        }
        // issue #252 (round 190oq, LYNX extra): the recent projects and templates on one page
        menu.addItem (tr ("Start page...") + shortcutText ("view.startPage"), [this] { showStartPage(); }); // (#449: its key)
        if (engine.pluginsOff())
            menu.addItem (tr ("Switch plugins back on..."), [this] { showPluginsOff(); });
        menu.addSeparator();

        // FL's order (REA round 139): saving, then Export, then the recent projects listed in the menu itself
        menu.addItem (tr ("Save") + shortcutText ("file.save"), [this] { save (false); });
        menu.addItem (tr ("Save as...") + shortcutText ("file.saveAs"), [this] { save (true); });
        menu.addItem (tr ("Save new version") + shortcutText ("file.saveNewVersion"), [this] { saveNewVersion(); });
        menu.addItem (tr ("Save to new project folder..."), [this] { saveToNewProjectFolder(); });
        // issue #251 (round 190oq, LYNX extra): Live's Collect All and Save
        menu.addItem (tr ("Collect all and save"), [this] { collectAllAndSave(); });
        // issue #251 (round 190qo, LYNX extra): the same on every save
        menu.addItem (tr ("Always collect and save"), true, saveextras::alwaysCollect(), [] {
            workflowextras::setExtra ("file.alwaysCollect", ! saveextras::alwaysCollect());
        });
        menu.addItem (tr ("Save as template..."), [this] { saveAsTemplate(); });
        menu.addItem (tr ("Save a copy for an older LYNX..."), [this] { saveCopyForOlder(); }); // (round 190hq, LYNX extra)
        // round 190og (FLM coverage app-0003, LYNX extra: FL Studio writes no .flm): the song for FL Studio Mobile, with
        // what the copy loses listed first (ui/FlmExportDialog.h)
        menu.addItem (tr ("Save a copy as FL Studio Mobile project (.flm)..."), [this] {
            showFlmExportDialog (engine, this,
                                 currentFile != juce::File() ? currentFile.getParentDirectory()
                                                             : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                 projectStem (projectName));
        });
        menu.addItem (tr ("Delete unused recordings and save..."), [this] { deleteUnusedRecordingsAndSave(); });
        // round 191k-B (191h D4, audit J-cleanup 079ff5): the project's files in one window, next to FL's File › "Delete unused
        // files and save project" (FL has no such window: ui/ProjectFilesWindow.h, core/ProjectFiles.h list FL's pieces)
        menu.addItem (tr ("Project files..."), [this] { showProjectFiles191k(); });
        // issue #286 (round 190rc, LYNX extra): the folder of the saved project (with Collect all, its samples too)
        menu.addItem (tr ("Open the project's folder") + shortcutText ("file.openProjectFolder"), currentFile.existsAsFile(), false,
                      [this] { openProjectFolder(); });
        menu.addSeparator();
        {
            // FL's File › Import (ImportMenu › ImportMIDIMenu → FileImportMIDIFileAction, REA round 143)
            juce::PopupMenu imports;
            imports.addItem (tr ("MIDI file..."), [this] { importMidiFile(); });
            // issue #366 (round 190tp, LYNX extra: FL 2026's File › Import lists MIDI file... only, live check in
            // docs/analise/REA_rodada190tp.md): audio files placed at the playhead on the selected track, as a drop
            imports.addItem (tr ("Audio file...") + shortcutText ("file.importAudio"), [this] { importAudioFile(); });
            // round 190pe (P11, LYNX extra: FL Studio's File › Import holds MIDI file only; Pro Tools' Import Session Data,
            // Cubase's Import Tracks from Project, Studio One's Import Song Data)
            imports.addItem (tr ("Tracks from another project..."), [this] { importTracksFromProject(); });
            imports.addItem (tr ("Video file..."), [this] { videotracks::chooseAndImport (engine, this); }); // round 174d
            menu.addSubMenu (tr ("Import"), imports);
        }
        {
            // FL's File › Export (REA round 139): one entry per format, then the formats of the last export
            juce::PopupMenu exports;
            // round 190xt (audit UX-exportDialog-A23): FL's Ctrl+R is "Wave file..." (REA_rodada167j-gaps, File › Export);
            // "Last exported format(s)..." has no key in FL
            exports.addItem (tr ("Wave file...") + shortcutText ("file.exportWav"), [this] { exportAudio (0); });
            exports.addItem (tr ("MP3 file...") + shortcutText ("file.exportMp3"), [this] { exportAudio (1); });
            exports.addItem (tr ("OGG file..."), [this] { exportAudio (2); });
            exports.addItem (tr ("FLAC file..."), [this] { exportAudio (3); });
            exports.addItem (tr ("AIFF file..."), [this] { exportAudio (4); }); // (LYNX's own; owner decision D5)
            exports.addItem (tr ("MIDI file...") + shortcutText ("file.exportMidi"), [this] { exportMidiFile(); });
            // FL's "M4A file..." (after MIDI, as FL lists it): only where the system has an AAC encoder (engine/AacEncoder.h)
            if (aac::available())
                exports.addItem (tr ("M4A file..."), [this] { exportAudio (5); });
            exports.addItem (tr ("Last exported format(s)...") + shortcutText ("file.export"), [this] { exportAudio(); });
            exports.addSeparator();
            // FL's FileExportMasterAction ("Render the project to a file and master it"; FL Cloud there, on the computer here)
            exports.addItem (tr ("Master...") + shortcutText ("file.exportMaster"), [this] { showMasterDialog (engine, currentFile.getParentDirectory(), projectName); });
            exports.addSeparator();
            // FL's ExportAllPLTracksMenu / ExportAllPLTrackGroupsMenu (FileExportPLTracks… / FileExportPLGroups…, REA round 168e)
            exports.addSubMenu (tr ("All playlist tracks"), playlistTrackExportMenu (false));
            exports.addSubMenu (tr ("All playlist track groups"), playlistTrackExportMenu (true));
            exports.addSeparator();
            // FL's Export › Zipped loop package... and Project data files... (round 190oq, issue #251: FL's names and layout)
            exports.addItem (tr ("Zipped loop package..."), [this] { exportPackage(); });
            // round 191u (round 3, item e1): LYNX's writers for other apps go under their own header after FL's items
            // ("menus.flExact": among FL's items, as 0.1.34 had them)
            const auto sectioned = ! discover::flExactMenus();
            if (sectioned)
            {
                exports.addItem (tr ("Project bones..."), [this] { exportProjectBones (engine, currentFile.getParentDirectory(), projectName); });
                exports.addItem (tr ("Project data files..."), [this] { exportDataFiles(); });
                exports.addSectionHeader (tr ("For other apps"));
            }
            // Export to FL Studio (round 171e, idea by Tookolld): a .flp or FL's zipped loop package
            exports.addItem (tr ("FL Studio project..."), [this] {
                engine.capturePluginStates();
                showFlStudioExportDialog (engine,
                                          currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                      : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                          projectStem (projectName));
            });
            // Export to Live 12 / Live 11 (round 175a, N2): "<name> Project/<name>.als" with the samples alongside
            exports.addItem (tr ("Ableton Live set (.als)..."), [this] {
                showAlsExportDialog (engine,
                                     currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                 : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                     projectStem (projectName));
            });
            // DAWproject (round 190jf, B22): the open format of Bitwig Studio, Studio One, Cubase...
            exports.addItem (tr ("DAWproject (.dawproject)..."), [this] {
                showDawProjectExport (engine, this,
                                      currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                  : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                      projectStem (projectName));
            });
            if (sectioned) // (round 191u e1: File's FL Studio Mobile copy, here too)
                exports.addItem (tr ("FL Studio Mobile project (.flm)..."), [this] {
                    showFlmExportDialog (engine, this,
                                         currentFile != juce::File() ? currentFile.getParentDirectory()
                                                                     : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                         projectStem (projectName));
                });
            // Export for other apps (round 184a, S9): stems, MIDI, a Live set, an FL Studio project, the mixdown and a README
            exports.addItem (tr ("For other apps..."), [this] { exportForOtherApps(); });
            if (! sectioned)
            {
                // FL's "Project bones..." (FileExportProjectBonesAction; REA round 168e)
                exports.addItem (tr ("Project bones..."), [this] { exportProjectBones (engine, currentFile.getParentDirectory(), projectName); });
                exports.addItem (tr ("Project data files..."), [this] { exportDataFiles(); });
            }
            // issue #280 (round 190qr): the LYNX extras' switches
            exports.addSeparator();
            exports.addItem (tr ("Play a sound when an export finishes") + " (LYNX)", true, exportdone::sound(),
                             [] { workflowextras::setExtra ("export.doneSound", ! exportdone::sound()); });
            exports.addItem (tr ("Show a window when an export finishes") + " (LYNX)", true, exportdone::window(),
                             [] { workflowextras::setExtra ("export.doneWindow", ! exportdone::window()); });
            menu.addSubMenu (tr ("Export"), exports);
        }
        {
            // Online Sessions, phase 1 (docs/design/ONLINE_SESSIONS.md, round 168a): a project goes to a friend as a
            // .lynxpack, his part comes back the same way
            const auto guestCopy = engine.getSong().session.isGuestCopy();
            juce::PopupMenu online;
            online.addItem (tr ("Send project..."), ! guestCopy, false, [this] { sessionui::sendProject (sessionContext()); });
            online.addItem (tr ("Send my part back..."), guestCopy, false, [this] { sessionui::sendPartBack (sessionContext()); });
            online.addItem (tr ("Merge a part..."), ! guestCopy, false, [this] { sessionui::mergePart (sessionContext()); });
            online.addSeparator();
            if (live != nullptr) // (issue #433, round 190vu: a menu built before the live session manager exists has no live items)
                liveui::addMenuItems (online, liveContext());
            menu.addSubMenu (tr ("Online session"), online);
        }

        menu.addSectionHeader (tr ("Recent projects"));
        const auto shown = juce::jmin (recent.getNumFiles(), 10);
        for (int i = 0; i < shown; ++i)
        {
            const auto file = recent.getFile (i);
            // FL: the row's Alt+1 … Alt+0 on the right (round 190ld, DF-137); the folder stays beside the name
            const auto id = "file.recent" + std::to_string (i + 1);
            const auto keyText = shortcutText (id.c_str()).trimCharactersAtStart ("\t");
            // (round 190oo PAT-19: FL lists the file name alone; the folder only tells two files of one name apart — the
            // review read "thief.flp  (flp)" as a format suffix)
            bool twin = false;
            for (int k = 0; k < shown && ! twin; ++k)
                twin = k != i && recent.getFile (k).getFileName() == file.getFileName();
            juce::PopupMenu::Item item (keyText.isEmpty() || ! twin ? file.getFileName() : file.getFileName() + "  (" + file.getParentDirectory().getFileName() + ")");
            item.shortcutKeyDescription = keyText.isNotEmpty() ? keyText : file.getParentDirectory().getFileName(); // (else its folder on the right)
            item.setEnabled (file.existsAsFile()).setAction ([this, file] { confirmDiscard ([this, file] { openFile (file); }); });
            menu.addItem (std::move (item));
        }
        if (recent.getNumFiles() > shown)
        {
            juce::PopupMenu more;
            for (int i = shown; i < recent.getNumFiles(); ++i)
            {
                const auto file = recent.getFile (i);
                more.addItem (file.getFileName() + "  (" + file.getParentDirectory().getFullPathName() + ")", file.existsAsFile(),
                              false, [this, file] { confirmDiscard ([this, file] { openFile (file); }); });
            }
            menu.addSubMenu (tr ("More recent projects"), more);
        }
        if (recent.getNumFiles() == 0)
            menu.addItem (tr ("(none)"), false, false, [] {});
        menu.addSeparator();
        menu.addItem (tr ("Versions..."), [this] { showVersions(); }); // round 190ap: the saved versions and the backups in one list
        menu.addItem (tr ("Revert to last backup..."), [this] { revertToLastBackup(); });
        // round 190yw (J-saveSafety:f233ef): when this session last backed the project up, a greyed line under Revert
        // (LYNX's; FL's File menu says nothing of it). Only for the project open now, after its first timed backup.
        if (lastBackupMs > 0 && lastBackupProject == engine.getSong().projectId)
            menu.addItem (tr ("Last backup: {0}", { juce::Time (lastBackupMs).formatted ("%H:%M") }), false, false, [] {});
        menu.addItem (tr ("Open autosave folder"), [] {
            autosaveFolder().createDirectory();
            lynx::openWithSystem (autosaveFolder());
        });
        menu.addSeparator();
        menu.addItem (tr ("Exit") + shortcutText ("file.exit"), [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });
    }
    else if (index == 1)
    {
        // FL 2026's Edit menu (round 190mz, issue #214): "Undo <step>", and "Redo <step>" while something is undone, each
        // with the key that does it now (core/UndoKeys.h); the Clip-launch and Simple layouts show Live's form
        {
            const auto liveStyle = layoutStyle != layoutstyle::Style::pattern;
            const auto position = engine.getHistoryPosition();
            const auto stepName = [this] (int step) {
                auto name = ui::undoStepName (engine.getHistoryLabel (step), false); // (round 190td: FL / Live / LYNX names)
                return name.length() > 48 ? name.substring (0, 47).trimEnd() + "..." : name;
            };
            const auto undoItem = undokeys::undoMenuItem (alternateUndo, position, engine.canUndo(), engine.canRedo());
            const auto redoItem = undokeys::redoMenuItem (alternateUndo, liveStyle, position, engine.canRedo());
            menu.addItem ((undoItem.step >= 0 ? tr ("Undo {0}", { stepName (undoItem.step) }) : liveStyle ? tr ("Nothing to undo") : tr ("Undo"))
                              + shortcutText (undoItem.action),
                          undoItem.enabled, false, [this] { undoRedo (false); });
            if (redoItem.shown)
                menu.addItem ((redoItem.step >= 0 ? tr ("Redo {0}", { stepName (redoItem.step) }) : tr ("Nothing to redo")) + shortcutText (redoItem.action),
                              redoItem.enabled, false, [this] { undoRedo (true); });
        }
        if (layoutStyle == layoutstyle::Style::clipLaunch) // (round gap190og: Live's Edit block after Undo / Redo)
            addLiveEditItems (menu);
        menu.addItem (tr ("Undo history...") + shortcutText ("edit.history"), [this] { showHistory(); });
        menu.addItem (tr ("Audio editor..."), [this] { openAudioEditor (engine); });
        menu.addSeparator();
        menu.addItem (tr ("Plugin picker") + shortcutText ("view.pluginPicker"), [this] { togglePluginPicker(); });
        menu.addItem (tr ("Quick-add palette...") + shortcutText ("panel.quickAdd"), [this] { showQuickAdd(); });
        menu.addItem (tr ("Search the Browser") + shortcutText ("browser.search"), [this] {
            showPanel (Panel::browser);
            browser.focusSearch();
        });
    }
    else if (index == 2)
    {
        // rollup 0.1.30 step 7 (owner, QA-8): in the Clip-launch and Simple layouts the View menu keeps the views and the
        // switches people use often, and the rarely used window and tool items go to one "Windows and tools" submenu, so
        // that the menu fits a 1080p screen at 150 % (it had 41 rows: taller than the screen, JUCE split it). The Pattern
        // layout keeps FL's full menu, in FL's order (`rare` is the menu itself there).
        const auto compact = layoutStyle != layoutstyle::Style::pattern;
        juce::PopupMenu windowsAndTools;
        auto& rare = compact ? windowsAndTools : menu;
        // round 191u (item c2): the layout switch first, in every layout ("menus.flExact": 0.1.34's place, below)
        if (! discover::flExactMenus())
        {
            addLayoutStyleSubmenu (menu, false);
            menu.addSeparator();
        }
        for (auto panel : panelOrder)
            menu.addItem (panelName (panel) + shortcutText (panelAction (panel)), true, workspace.isPanelVisible (panel), [this, panel] { togglePanel (panel); });

        menu.addSeparator();
        menu.addItem (tr ("Maximize or restore the Playlist") + shortcutText ("panel.maximisePlaylist"), [this] {
            workspace.toggleMaximised (Panel::playlist);
            refreshPanelButtons();
        });
        {
            juce::PopupMenu detach;
            for (auto panel : panelOrder)
                detach.addItem (panelName (panel), true, workspace.isDetached (panel), [this, panel] {
                    workspace.setDetached (panel, ! workspace.isDetached (panel));
                    refreshPanelButtons();
                });
            rare.addSubMenu (tr ("Detached panels (own window)"), detach);
        }
        menu.addSeparator();
        menu.addItem (tr ("Reset layout"), [this] { resetLayoutForStyle(); });
        rare.addItem (tr ("Save layout as..."), [this] { saveLayoutAs(); });
        rare.addSubMenu (tr ("Load layout"), layoutsMenu());
        addLayoutStyleItems (menu);
        if (compact)
            rare.addSeparator();
        rare.addItem (tr ("Bring back off-screen panels"), [this] { workspace.bringBackOffscreen(); });
        rare.addItem (tr ("Close all windows (plugins, channel settings, tools)") + shortcutText ("view.closeWindows"), [this] { runAction ("view.closeWindows"); });
        rare.addItem (tr ("Close all plugin windows") + shortcutText ("view.closePluginWindows"), [this] { runAction ("view.closePluginWindows"); });
        rare.addItem (tr ("Close all windows except the focused one") + shortcutText ("view.closeUnfocusedWindows"), [this] { runAction ("view.closeUnfocusedWindows"); });
        rare.addItem (tr ("Align all channel editors") + shortcutText ("view.alignChannelEditors"), [this] { runAction ("view.alignChannelEditors"); });
        menu.addSeparator();
        if (compact)
            rare.addSeparator();
        rare.addItem (tr ("Plugin database (in the Browser)") + shortcutText ("view.pluginDatabase"), [this] { runAction ("view.pluginDatabase"); });
        rare.addItem (tr ("Project picker") + shortcutText ("view.projectPicker"), [this] { toggleProjectPicker(); }); // (round 190my, FL's View menu; Windows and tools in Clip-launch / Simple)
        menu.addItem (tr ("Audio editor") + shortcutText ("view.audioEditor"), [this] { openAudioEditorForSelection(); });
        // round 190nw: the tracker editor (LYNX's own; FL has none): Windows and tools in Clip-launch / Simple
        rare.addItem (tr ("Tracker") + shortcutText ("view.tracker"), true, isTrackerOpen(), [this] { runAction ("view.tracker"); });
        rare.addItem (tr ("Tempo tapper") + shortcutText ("view.tempoTapper"), [this] { openTempoTapper (engine); });
        rare.addItem (tr ("Sample browser (separate window)") + shortcutText ("view.sampleBrowser"), true, findToolWindow ("sampleBrowser") != nullptr,
                      [this] { toggleSampleBrowser(); });
        // round 190ch (LYNX's own): the project's lyrics / notes beside the Playlist, and matching a reference track
        menu.addItem (tr ("Lyrics") + shortcutText ("view.lyrics"), true, isLyricsShowing(), [this] { toggleLyrics(); });
        // round 190tj (issue #358, LYNX's own; REAPER SWS's Notes): project, track, insert, marker and clip notes
        menu.addItem (trc ("@notes window: Notes") + shortcutText ("view.notes"), true, isNotesShowing(), [this] { toggleNotes(); });
        rare.addItem (tr ("Reference match..."), [this] { showReferenceMatch(); });
        menu.addSeparator();
        if (compact)
            rare.addSeparator();
        rare.addItem (tr ("Typing keyboard to piano") + shortcutText ("view.typingPiano"), true, typingPiano, [this] { toggleTypingPiano(); });
        rare.addSubMenu (tr ("Typing keyboard settings"), buildTypingPianoMenu()); // (round 190ra: its button's right-click menu)
        menu.addItem (tr ("Touch keyboard") + shortcutText ("view.touchKeyboard"), true, isTouchKeyboardOpen(), [this] { toggleTouchKeyboard (engine); });
        if (layoutStyle == layoutstyle::Style::simple) // round 190jc (owner decision 9): touch-size controls, Simple only
            menu.addItem (tr ("Large controls (touch size)"), true, ui::simplelook::largeControls(),
                          [this] { setSimpleLargeControls (! ui::simplelook::largeControls()); });
        if (layoutStyle == layoutstyle::Style::simple) // round 190pm (P23, LYNX extra, off by default): fingers on a touch screen
            menu.addItem (tr ("Touch mode"), true, ui::touchmode::enabled(), [this] { runAction ("simple.touchMode"); });
        if (layoutStyle == layoutstyle::Style::simple) // round 190oo (O-4, LYNX extra, off by default): BandLab's centred name
            menu.addItem (tr ("Project name at the top (BandLab)"), true, ui::simplelook::projectNameShown(), [this] { runAction ("simple.projectName"); });
        {
            // FL's View › Background (audit round 165z-a): the workspace image and colour of Options › Theme
            juce::PopupMenu background;
            background.addItem (tr ("Set image wallpaper..."), [] { themeui::setImageWallpaper(); });
            background.addItem (tr ("Remove image wallpaper"), ! themeui::current().image.empty(), false, [] { themeui::removeImageWallpaper(); });
            background.addItem (tr ("Set background color..."), [this] { openSettings ((int) SettingsPage::theme); });
            rare.addSubMenu (tr ("Background"), background);
        }
        if (compact)
            menu.addSubMenu (tr ("Windows and tools"), windowsAndTools);
        menu.addSeparator();
        // FL's "Auto scrolling" (round 162, issue #9)
        menu.addItem (tr ("Playlist follows the playhead (auto scrolling)") + shortcutText ("playlist.follow"), true,
                      EditorGlobals::get().isFollowing (false), [this] { runAction ("playlist.follow"); });
        menu.addItem (tr ("Piano Roll follows the playhead (auto scrolling)") + shortcutText ("pianoRoll.follow"), true,
                      EditorGlobals::get().isFollowing (true), [this] { runAction ("pianoRoll.follow"); });
        // round 191u (round 3, item e1): Settings › General's plugin-window default, where people look for windows (where
        // plugin windows can dock at all)
        if (! discover::flExactMenus() && nativechild::dockingEnabled())
        {
            menu.addSectionHeader (tr ("Plugin windows"));
            menu.addItem (tr ("Detach new plugin windows"), true, engine.detachesNewPlugins(),
                          [this] { setDetachNewPlugins (! engine.detachesNewPlugins()); }); // (it saves the setting)
        }
    }
    else if (index == 3)
    {
        menu = makePatternMenu();
    }
    else if (index == 4)
    {
        // the Settings window's pages (Settings › General gathers the app options that were menu items here)
        menu.addItem (tr ("Audio settings..."), [this] { openSettings ((int) SettingsPage::audio); });
        menu.addItem (tr ("MIDI settings...") + shortcutText ("view.midiSettings"), [this] { openSettings ((int) SettingsPage::midi); });
        // round 190yw (LYNX extra "midi.mapModesPattern", audit F-midiLearn): Live's map modes in the Pattern layout, here
        // (their Ctrl+M / Ctrl+K are the Clip-launch layout's)
        if (layoutStyle == layoutstyle::Style::pattern && inputextras::mapModesInPattern)
        {
            menu.addItem (tr ("MIDI Map Mode"), true, getMapMode() == remotemap::Mode::midi,
                          [this] { setMapMode (getMapMode() == remotemap::Mode::midi ? remotemap::Mode::off : remotemap::Mode::midi); });
            menu.addItem (tr ("Key Map Mode"), true, getMapMode() == remotemap::Mode::key,
                          [this] { setMapMode (getMapMode() == remotemap::Mode::key ? remotemap::Mode::off : remotemap::Mode::key); });
        }
        // round 190gl: Ableton Link (LYNX's own in FL's menu: FL has no Link), the switch and its settings page
        menu.addItem (tr ("Ableton Link"), true, engine.getLink().isEnabled(), [this] { engine.setLinkEnabled (! engine.getLink().isEnabled()); });
        menu.addItem (tr ("Ableton Link settings..."), [this] { openSettings ((int) SettingsPage::link); });
        menu.addItem (tr ("General settings...") + shortcutText ("view.settings"), [this] { openSettings ((int) SettingsPage::general); });
        menu.addItem (tr ("Theme (colors, background)..."), [this] { openSettings ((int) SettingsPage::theme); });
        menu.addItem (tr ("File settings (search folders)..."), [this] { openSettings ((int) SettingsPage::files); });
        if (discover::flExactMenus()) // (round 191u e1: in the LYNX SHARE section at the end)
            menu.addItem (tr ("LYNX extras..."), [this] { openSettings ((int) SettingsPage::extras); }); // round 190am
        menu.addItem (tr ("Project settings (tempo, time signature)..."), [this] { openSettings ((int) SettingsPage::project); });
        menu.addItem (tr ("Project info...") + shortcutText ("view.projectInfo"), [this] { openSettings ((int) SettingsPage::info); });
        {
            juce::PopupMenu mixerMenu; // round 163: clean mixer, inserts and Master chain of new projects
            mixeroptions::addItems (mixerMenu, engine, true);
            menu.addSubMenu (tr ("Mixer"), mixerMenu);
        }
        menu.addSeparator();
        menu.addItem (tr ("Plugin manager..."), [this] { showPluginManager(); });
        const auto scanning = engine.getPluginHost().backgroundScan().running;
        menu.addItem (scanning ? tr ("Stop the plugin scan") : tr ("Scan for plugins ({0})", { platform::pluginFormatNames() }), [this, scanning] {
            if (scanning)
                engine.getPluginHost().cancelBackgroundScan();
            else
                engine.getPluginHost().startBackgroundScan(); // progress in the hint bar; LYNX stays usable
        });
        // (issue #438, round 190xm: ticked while its window is open, as a pin of it is lit; its key as the action's)
        menu.addItem (tr ("Manage shortcuts...") + shortcutText ("view.shortcutManager"), true, findToolWindow ("shortcuts") != nullptr,
                      [this] { showShortcutManager(); });
        menu.addItem (tr ("Plugin performance monitor..."), [this] { showPluginMonitor (engine); });
        menu.addSeparator();
        {
            // FL's Options menu, "MIDI" section (FLEngine DFM: OptionsEnableMIDIRemoteControlAction, AutoCheck, on by
            // default; round 190zx): off, LYNX closes its MIDI inputs so other programs can use them (FL's manual)
            juce::PopupMenu::Item remote (tr ("Enable MIDI remote control"));
            remote.setTicked (engine.getMidiPrefs().remoteControl).setAction ([this] {
                auto p = engine.getMidiPrefs();
                p.remoteControl = ! p.remoteControl;
                engine.setMidiPrefs (p);
            });
            ui::setMenuItemHint (remote, tr ("Off: no MIDI input reaches LYNX and its MIDI input devices are released for other programs"));
            menu.addItem (std::move (remote));
        }
        menu.addSeparator();
        menu.addItem (tr ("Record input audio"), true, engine.isAudioRecordingArmed(), [this] {
            engine.setAudioRecordingArmed (! engine.isAudioRecordingArmed());
        });
        // FL's Options menu, "Switches" section (TFruityLoopsMainForm DFM: KBToMIDIMenu = OptionsTypingKbToPianoAction,
        // "Typing keyboard to piano", Ctrl+T, checkable, right before Metronome; round 168t, issue #34)
        menu.addItem (tr ("Typing keyboard to piano") + shortcutText ("view.typingPiano"), true, typingPiano, [this] { toggleTypingPiano(); });
        // LYNX (hotfix 0.1.31.2, round 190ra; #270): the typing keyboard button's right-click menu (Root note, Octave,
        // Layout) here too: a window of 1280-1440 px has no room for the button, and a right-click on this item only
        // toggles it
        menu.addSubMenu (tr ("Typing keyboard settings"), buildTypingPianoMenu());
        menu.addItem (tr ("Metronome") + shortcutText ("transport.metronome"), true, engine.getTransport().metronome.load(), [this] {
            metronomeButton.setToggleState (! metronomeButton.getToggleState(), juce::sendNotification);
        });
        menu.addItem (tr ("Metronome volume ({0})...", { ui::utilityVolumeText (engine.getTransport().metronomeVolume.load()) }),
                      [this] { showMetronomeVolume(); });
        {
            // FL's Options › "Auto scrolling" (audit round 165z-a): one switch for every editor's Follow (Playlist,
            // Piano roll, Channel rack, Audio editor); each window's own Follow button still sets just that window
            auto& globals = EditorGlobals::get();
            const auto on = globals.isFollowing (false) && globals.isFollowing (true);
            menu.addItem (tr ("Auto scrolling"), true, on, [on] {
                auto& g = EditorGlobals::get();
                for (auto v : { EditorGlobals::FollowView::playlist, EditorGlobals::FollowView::pianoRoll,
                                EditorGlobals::FollowView::channelRack, EditorGlobals::FollowView::audioEditor })
                    g.setFollowingView (v, ! on);
            });
            // round 190im (R15, owner decision L3): Live's Follow pause after a scroll or an edit by hand; on by default
            // in the Clip-launch layout, off in the others until FL's behaviour is captured
            const auto pausing = globals.followPausing();
            menu.addItem (tr ("Auto scrolling pauses on a scroll or an edit"), true, pausing, [this, pausing] {
                EditorGlobals::get().followPausesOnEdit = pausing ? 0 : 1;
                saveUiSettings();
            });
        }
        // FL's "Multilink to controllers" (Ctrl+J), the last of FL's Switches (after Auto scrolling and Enable groups;
        // round 177b-4): the controls moved while it is on link, in that order, to the controllers moved next
        menu.addItem (tr ("Multilink to controllers") + shortcutText ("options.multilink"), true, engine.isMultilinkOn(),
                      [this] { runAction ("options.multilink"); });
        // round 190ef: the reference's Options › Draw Mode (B), in the Clip-launch layout: a drag in an automation lane
        // draws steps at the grid width, or freehand without a grid (core/DrawMode.h)
        if (layoutStyle == layoutstyle::Style::clipLaunch)
            menu.addItem (tr ("Draw Mode") + sessionkeys::menuKey (sessionkeys::Command::drawMode), true, drawmode::isOn(), [] { drawmode::toggle(); });
        {
            juce::PopupMenu recording;
            addRecordOptions (recording);
            menu.addSubMenu (tr ("Recording"), recording);
        }
        // LYNX's own ADR (round 174d, issue #83): cues, the record cycle with streamers and beeps, takes, comp, Align
        menu.addItem (tr ("ADR (dialogue replacement)..."), [this] { adrwindow::show (engine); });
        {
            // LYNX's own (REA round 153): everything the Master plays, after the fader, goes to a WAV in the background
            auto& logger = engine.getAudioLogger();
            menu.addItem (tr ("Record the Master to a file"), true, logger.isLogging(), [this] {
                auto& log = engine.getAudioLogger();
                if (log.isLogging())
                {
                    const auto file = log.currentFile();
                    const auto seconds = log.secondsWritten();
                    log.stop();
                    ui::postHint ({ tr ("Recording of the Master saved: {0} ({1} s)", { file.getFileName(), juce::String (seconds, 1) }), {}, false, false }, 5000);
                }
                else if (! log.start (AudioLogger::defaultFolder(), engine.getTransport().sampleRate.load()))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Record the Master to a file"),
                                                            tr ("Could not create a file in {0}", { AudioLogger::defaultFolder().getFullPathName() }));
                else
                    ui::postHint ({ tr ("Recording the Master to {0}", { log.currentFile().getFileName() }), {}, false, false }, 5000);
            });
            menu.addItem (tr ("Show the recordings of the Master"), [] {
                const auto folder = AudioLogger::defaultFolder();
                folder.createDirectory();
                lynx::openWithSystem (folder);
            });
        }
        menu.addSubMenu (tr ("Toolbar"), makeToolbarMenu());
        if (discover::flExactMenus())
            menu.addSeparator();
        else
        {
            // round 191u (round 3, item e1): LYNX's own settings together: Customize (also in Toolbar ▸), the extras, the wizard
            menu.addSectionHeader ("LYNX SHARE"); // (the product's name)
            menu.addItem (tr ("Customize (menus, toolbar, pinned actions)..."), [this] { showCustomize (0); });
            menu.addItem (tr ("LYNX extras..."), [this] { openSettings ((int) SettingsPage::extras); });
        }
        menu.addItem (tr ("Setup wizard (language, audio, plugin folders)..."), [this] { showSetupWizard(); });
    }
    else
    {
        // round 190np: the welcome card, the first-song tour and Getting started in every layout (round 190dv had the tour
        // and the Simple Welcome screen in the Simple layout only)
        // round 191u (item c1): Work like ▸ the welcome card's choices without its starters, and the card under a name that
        // says what it asks ("menus.flExact": 0.1.34's "Welcome...")
        if (discover::flExactMenus())
            menu.addItem (tr ("Welcome..."), [this] { showWelcomeCard (false); });
        else
        {
            menu.addItem (tr ("What LYNX can do..."), [this] { showWhatLynxCanDo(); }); // round 191u (round 2, item b1)
            menu.addSubMenu (tr ("Work like"), workLikeMenu());
            menu.addItem (tr ("Where are you coming from?..."), [this] { showWelcomeCard (false); });
        }
        menu.addItem (simpleWorkflow != nullptr && simpleWorkflow->tourCanContinue()
                          ? tr ("Continue the first-song tour (step {0} of {1})", { juce::String (simpleWorkflow->tourStep() + 1), juce::String (tour::stepCount) })
                          : layoutStyle == layoutstyle::Style::simple ? tr ("First-song tour")
                                                                      : tr ("First-song tour (Simple layout)"), // (round 190rs G-11: it switches)
                      [this] { startFirstSongTourAnywhere(); });
        menu.addItem (tr ("Getting started"), [this] { showGettingStarted(); });
        // round 190vg (0.1.34 block D, the owner's 12-02 ask): every window and tool, what it is, with Show me; and the short tour
        menu.addItem (tr ("Tools guide...") + shortcutText ("help.toolsGuide"), [this] { showToolsGuide(); });
        menu.addItem (tr ("Tour of the main windows"), [this] { startToolsTour(); });
        // round 190qx (the owner's "make the options easy"): every window's short guide, each also at the end of its menu
        {
            juce::PopupMenu guides;
            for (int w = 0; w < howto::windowCount; ++w)
                guides.addItem (tr (howto::title ((howto::Window) w)), [this, w] { howto::show ((howto::Window) w, guideAnchor ((howto::Window) w)); });
            menu.addSubMenu (tr ("How to use..."), guides);
        }
        if (layoutStyle == layoutstyle::Style::simple && simpleWorkflow != nullptr)
            menu.addItem (tr ("Welcome screen..."), [this] {
                if (simpleWorkflow != nullptr)
                    simpleWorkflow->showWelcome();
            });
        menu.addItem (tr ("Show tips and hints"), true, ! onboard.hintsOff, [this] {
            onboard.hintsOff = ! onboard.hintsOff;
            saveOnboarding();
            if (onboard.hintsOff)
                closeTip();
            updateEmptyHint();
        });
        // round 190rs (G-20, G-21): the site's tutorials, manual, FAQ and this version's notes, in the app's language (FL's
        // Help index and tutorials, Live's manual item, BandLab's video tutorials and help centre)
        menu.addSeparator();
        menu.addItem (tr ("Tutorials (lynx-share.com/learn)..."), [] { lynx::openWebLink (howto::siteUrl ("learn/")); });
        menu.addItem (tr ("Manual (wiki)..."), [] { lynx::openWebLink (howto::siteUrl ("wiki/")); });
        menu.addItem (tr ("FAQ and troubleshooting..."), [] { lynx::openWebLink (howto::siteUrl ("faq/")); });
        menu.addItem (tr ("What's new in this version..."), [this] {
            // round 191u (round 2, item b1): the "New in <version>" card in the app, with Try it and the release notes;
            // FL-exact menus keep 0.1.34's web page (round 190vr: its anchor is the release tag, "v0.1.34-beta")
            if (! discover::flExactMenus())
                showWhatsNewCard();
            else
                lynx::openWebLink (howto::siteUrl ("updates/") + "#" + juce::String (lynx::update::releaseTag (JUCE_APPLICATION_VERSION_STRING, LYNX_RELEASE_STAGE)));
        });
        menu.addSeparator();
        // #228 (round 190nq); round 190rs (G-12): in Live's look "?" toggles the Info View, so the item shows the key that
        // opens the search there (Ctrl+Shift+Y)
        menu.addItem (tr ("Search actions...") + (theme::livelook::active() ? shortcutText ("view.commandPalette") : juce::String ("\t?")),
                      [this] { showActionSearch(); });
        menu.addItem (tr ("Shortcuts") + shortcutText ("help.shortcuts"), [this] { showHelp(); });
        menu.addItem (tr ("Missing files..."), [this] { showMissingFiles (false); });
        menu.addItem (tr ("Last project import report"), [this] {
            const auto& r = engine.getImportReport();
            // round 190pg: "converted" is not listed by showImportReport, so a project whose plugins were all converted got no
            // window at all from this item; it is "everything was converted" now. Relocated samples are listed, so they count.
            if (r.approximated.empty() && r.unsupported.empty() && r.notReproduced.empty() && r.droppedEffects.empty() && r.partialEffects.empty() && r.missingSamples == 0
                && r.relocatedSamples == 0
                && engine.getMissingPlugins().isEmpty() && engine.getMatchedPlugins().isEmpty() && engine.getPluginsWithoutState().isEmpty()
                && engine.getPluginHost().getLoadFailures().isEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Project import"),
                                                        tr ("Nothing to report (no project from another app imported in this session, or everything was converted)."));
            else
                showImportReport();
        });
        menu.addItem (tr ("Built-in plugins (online list)..."), [] {
            lynx::openWebLink ("https://github.com/Ka1-S/LYNX-SHARE/blob/main/docs/PLUGINS.md");
        });
        menu.addItem (tr ("Test audio output..."), [this] { showAudioCheck (engine); }); // (round 190gh, B23)
        menu.addItem (tr ("Report a problem..."), [this] { crashreporter::showManualReport (&engine.getDeviceManager()); });
        if (updater::offered()) // (not in the Store build: the Store updates it)
        {
            menu.addItem (tr ("Check for updates..."), [] { updater::checkNow(); });
            // round 190gh (B2): back to the version before the last update
            const auto previous = updater::previousVersion();
            menu.addItem (previous.isNotEmpty() ? tr ("Go back to {0}...", { previous }) : tr ("Go back to the previous version..."),
                          [] { updater::goBack(); });
        }
        // round 190fq (LYNX's own): an optional way to donate, next to About in every layout; it never unlocks anything
        menu.addItem (tr ("Support LYNX SHARE..."), [] { support::showSupportWindow(); });
        menu.addItem (tr ("About LYNX SHARE"), [this] { showAboutWindow(); });
    }

    return menu;
}

void MainComponent::showAboutWindow()
{
    auto* window = makeAboutWindow().release();
    window->enterModalState (true, juce::ModalCallbackFunction::create ([] (int result) {
                                 if (result == 2) // "Support LYNX SHARE"
                                     support::showSupportWindow();
                             }),
                             true);
    keepAboveMainWindow (*window);
}

// Issue #322 (round 190sw): a shortcut's display text in a menu item ("⌘S", "Ctrl+Shift+F4", "Space") -> the key press,
// from the key map (every action's chords, as MainComponent::shortcutText wrote them). LYNX's Ctrl role is ⌘ on a Mac
// (core/ModifierMap.h): JUCE's command modifier. Delete / Backspace and the numeric keypad get none (JUCE leaves those out
// of the Mac menu, and a keypad key has no key equivalent).
std::optional<juce::KeyPress> MainComponent::keyForShortcutText (const juce::String& text)
{
    if (chordOfShortcutText.empty())
        for (const auto& action : keys::actions())
            for (const auto& chord : keyMap.chordsFor (action.id))
                chordOfShortcutText.emplace (lynx::utf8text::toJuce (keys::displayString (chord)), chord);
    const auto found = chordOfShortcutText.find (text.trim());
    if (found == chordOfShortcutText.end())
        return std::nullopt;
    const auto& c = found->second;
    int mods = 0;
    if (c.mods & keys::ctrl)
        mods |= juce::ModifierKeys::commandModifier;
    if (c.mods & keys::shift)
        mods |= juce::ModifierKeys::shiftModifier;
    if (c.mods & keys::alt)
        mods |= juce::ModifierKeys::altModifier;
    int code = 0;
    juce::juce_wchar character = 0;
    if (c.key >= keys::f1 && c.key <= keys::f12)
        code = juce::KeyPress::F1Key + (c.key - keys::f1);
    else
        switch (c.key)
        {
            case keys::space: code = juce::KeyPress::spaceKey; character = ' '; break;
            case keys::up: code = juce::KeyPress::upKey; break;
            case keys::down: code = juce::KeyPress::downKey; break;
            case keys::left: code = juce::KeyPress::leftKey; break;
            case keys::right: code = juce::KeyPress::rightKey; break;
            case keys::pageUp: code = juce::KeyPress::pageUpKey; break;
            case keys::pageDown: code = juce::KeyPress::pageDownKey; break;
            case keys::home: code = juce::KeyPress::homeKey; break;
            case keys::end: code = juce::KeyPress::endKey; break;
            case keys::enter: code = juce::KeyPress::returnKey; break;
            case keys::escape: code = juce::KeyPress::escapeKey; break;
            case keys::tab: code = juce::KeyPress::tabKey; break;
            case keys::insert: code = juce::KeyPress::insertKey; break;
            default:
                if (c.isPrintable())
                {
                    character = (juce::juce_wchar) juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c.key);
                    code = (int) character;
                }
                break;
        }
    if (code <= 0) // (on a Mac KeyPress::insertKey is -1: no Insert key there)
        return std::nullopt;
    return juce::KeyPress (code, juce::ModifierKeys (mods), character);
}

void MainComponent::applyMacMenu (bool install)
{
    const auto os = modmap::hostOs();
    const auto mode = macmenu::mode();
    chordOfShortcutText.clear(); // (the key map may have changed)
    if (appleMenuItems.getNumItems() == 0)
    {
        appleMenuItems.addItem (tr ("About LYNX SHARE"), [this] { showAboutWindow(); });
        appleMenuItems.addSeparator();
        // macOS's place and key for an app's settings (⌘,)
        juce::PopupMenu::Item settings (tr ("Settings..."));
        settings.action = [this] { openSettings ((int) SettingsPage::general); };
        settings.commandManager = &macMenu->commands();
        settings.itemID = 0x4c59ff01;
        juce::ApplicationCommandInfo info (settings.itemID);
        info.shortName = "Settings";
        info.defaultKeypresses.add (juce::KeyPress (',', juce::ModifierKeys::commandModifier, ','));
        macMenu->commands().registerCommand (info);
        appleMenuItems.addItem (std::move (settings));
    }
    if (install && menusReady)
        macMenu->install (macmenu::systemBar (mode, os), &appleMenuItems);
    const auto hidden = ! macmenu::windowRow (mode, os);
    if (hidden != menuRowHidden)
    {
        menuRowHidden = hidden;
        resized();
        repaint();
    }
    menuBar.setVisible (! menuRowHidden);
}

support::StartupNote& MainComponent::supportNoteForSnapshot()
{
    if (supportNote == nullptr)
        supportNote = std::make_unique<support::StartupNote> (*this, [this] { return supportNoteMoment(); }, [] { return 0; });
    return *supportNote;
}

supportnote::Moment MainComponent::supportNoteMoment()
{
    supportnote::Moment m;
    m.playing = engine.getTransport().playing.load();
    m.recording = engine.isRecording() || engine.isRecordingAudioTakes();
    m.dialogOpen = juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0 || setupOverlay != nullptr
                   || (simpleWorkflow != nullptr && (simpleWorkflow->tourRunning() || (simpleWorkflow->tourForSnapshot() != nullptr
                                                                                        && simpleWorkflow->tourForSnapshot()->isWelcomeShowing())));
    auto* peer = getPeer();
    m.windowShowing = isShowing() && (peer == nullptr || ! peer->isMinimised());
    return m;
}

void MainComponent::startSupportNote (bool quietRun)
{
    supportNoteForSnapshot().begin (quietRun);
}

// Round 190xd (audit W6 gap 14): once per new pair of audio devices with an input and nothing measured for it, a card offers
// the latency ping (Settings › Audio › Recording); in a quiet moment only, never over the support note, never the ping itself
void MainComponent::checkLatencyOffer()
{
    if (latencyCard != nullptr)
    {
        const auto m = supportNoteMoment();
        if (m.playing || m.recording || m.dialogOpen || ! m.windowShowing)
        {
            closeLatencyCard();      // (playback, recording or a dialog started: the card steps aside...)
            latencyCheckedPair = {}; // (... and comes back at the next quiet moment)
        }
        return;
    }
    if (! persistent || platform::testMode())
        return;
    auto* device = engine.getDeviceManager().getCurrentAudioDevice();
    if (device == nullptr)
        return;
    const auto setup = engine.getDeviceManager().getAudioDeviceSetup();
    const auto type = device->getTypeName();
    const auto pair = type + "|" + setup.outputDeviceName + "|" + setup.inputDeviceName;
    if (pair == latencyCheckedPair) // (decided for this pair: no file read a few times a second)
        return;
    const auto m = supportNoteMoment();
    if (m.playing || m.recording || m.dialogOpen || ! m.windowShowing || (supportNote != nullptr && supportNote->isCardShowing()))
        return;
    latencyCheckedPair = pair;
    if (! latencynotice::shouldOffer (type, setup.outputDeviceName, setup.inputDeviceName, engine.getRecordingSettings().measured))
        return;
    const auto devices = setup.outputDeviceName == setup.inputDeviceName ? setup.outputDeviceName
                                                                          : setup.outputDeviceName + " / " + setup.inputDeviceName;
    latencyCard = std::make_unique<latencynotice::Card> (devices, [this, type, out = setup.outputDeviceName, in = setup.inputDeviceName] (bool measure) {
        latencynotice::markOffered (type, out, in);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this), measure] {
            if (safe == nullptr)
                return;
            safe->closeLatencyCard();
            if (measure)
                safe->openSettings (4); // (Settings › Audio: the ping is in its Recording part; nothing plays until Measure there)
        });
    });
    addAndMakeVisible (*latencyCard);
    latencyCard->toFront (false);
    placeLatencyCard();
}

latencynotice::Card* MainComponent::showLatencyNoticeForSnapshot (const juce::String& devices)
{
    closeLatencyCard();
    latencyCard = std::make_unique<latencynotice::Card> (devices, [this] (bool) {
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainComponent> (this)] {
            if (safe != nullptr)
                safe->closeLatencyCard();
        });
    });
    addAndMakeVisible (*latencyCard);
    placeLatencyCard();
    return latencyCard.get();
}

void MainComponent::closeLatencyCard()
{
    if (latencyCard != nullptr)
        removeChildComponent (latencyCard.get());
    latencyCard.reset();
}

void MainComponent::placeLatencyCard()
{
    if (latencyCard != nullptr)
        latencyCard->setTopLeftPosition (getWidth() - latencynotice::Card::width - 16, getHeight() - latencynotice::Card::height - 12);
}

std::unique_ptr<juce::AlertWindow> MainComponent::makeAboutWindow()
{
    // round 190jp (design190ia SG-22): LYNX's own layout, every block on the dialog's centre line (JUCE's AlertWindow put
    // the logo 56 px left of it and wrapped the donation line to a lone word); the version on a quiet line under the
    // title, the logo 128 px, the texts in balanced centred lines; OK is the accent default, Support the secondary
    static constexpr int width = 432, logoSize = 128, versionHeight = 24; // (a local class can't have static members)
    struct Body final : juce::Component
    {
        struct Block
        {
            std::vector<juce::TextLayout> lines;
        };
        Body()
        {
            const auto quiet = theme::colour::textSecondary;
            // issue #318 (round 190sr): the version line is text that can be selected and copied (Ctrl+C, right-click > Copy)
            versionLine.setReadOnly (true);
            versionLine.setCaretVisible (false);
            versionLine.setScrollbarsShown (false);
            versionLine.setPopupMenuEnabled (true);
            versionLine.setJustification (juce::Justification::centred);
            versionLine.setFont (theme::font (theme::type::body));
            versionLine.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
            versionLine.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            versionLine.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            versionLine.setColour (juce::TextEditor::textColourId, quiet);
            versionLine.setColour (juce::TextEditor::highlightColourId, theme::colour::accentMuted);
            versionLine.setText (tr ("Version {0}", { JUCE_APPLICATION_VERSION_STRING }), false);
            versionLine.setComponentID ("about.version");
            addAndMakeVisible (versionLine);
            versionLine.setBounds (0, 0, width, versionHeight);
            // issue #462 (round 190wm, stabbing-emoji): the repository's one-line description first, the formats in their own
            // paragraph under it (owner rule: the app lists every project format it opens and exports), a blank line
            // between paragraphs, each credit on its own line, full stops everywhere
            add (about,
                 tr ("LYNX SHARE: a lightweight open-source DAW in C++20/JUCE with the FL Studio workflow: Channel rack, Piano roll, Playlist, Mixer and .flp import.")
                     // round 190mw (owner rule: the app lists every project format it opens and exports)
                     + "\n\n" + tr ("Opens .flp, .als, .flm, .dawproject, .band, .blx and .mmp projects, tracker modules and MIDI, and DirectWave, SoundFont, .gig and unprotected Kontakt instruments; exports .flp, .als, .flm, .dawproject and MIDI.")
                     // (round 190ud, issue #375: the sample formats, M4A / AAC included)
                     + "\n" + tr ("Samples: WAV, AIFF, FLAC, OGG, MP3, WavPack, Kontakt .ncw and M4A / AAC (on Linux with ffmpeg).")
                     + "\n\n" + tr ("Independent implementation: no Image-Line or Ableton code was copied."),
                 theme::font (theme::type::body), theme::colour::textPrimary);
            add (credits,
                 tr ("Logo by {0}.", { "w3teal" }) // the community member who made it
                     // round 190gl: Ableton Link's credit (GPL-2.0-or-later; THIRD_PARTY.md lists every component)
                     + "\n\n" + tr ("Ableton Link by Ableton AG (GPL 2.0 or later).")
                     + "\n" + tr ("Every open-source component and its license: THIRD_PARTY.md."),
                 theme::font (theme::type::small), quiet);
            // round 190fq: one short line under the logo, and a button to the Support window (Help › Support LYNX SHARE...)
            add (support, tr ("LYNX SHARE is free and open source. Donations are optional and help it keep going."), theme::font (theme::type::body), quiet);
            setSize (width, versionHeight + 14 + logoSize + 14 + height (about) + 10 + height (credits) + 14 + height (support));
        }
        // (each paragraph in lines of balanced length: no lone word on a line of its own)
        void add (Block& b, const juce::String& text, const juce::Font& font, juce::Colour colour)
        {
            for (const auto& paragraph : juce::StringArray::fromLines (text))
            {
                juce::AttributedString s;
                s.append (paragraph.isEmpty() ? juce::String (" ") : paragraph, font, colour); // (issue #462: a blank line keeps its height)
                s.setJustification (juce::Justification::centredTop);
                s.setWordWrap (juce::AttributedString::byWord);
                s.setLineSpacing (2.0f);
                b.lines.emplace_back();
                b.lines.back().createLayoutWithBalancedLineLengths (s, (float) width);
            }
        }
        static int height (const Block& b)
        {
            auto h = 0;
            for (const auto& l : b.lines)
                h += (int) std::ceil (l.getHeight()) + 2;
            return h;
        }
        void paint (juce::Graphics& g) override
        {
            auto y = 0.0f;
            const auto block = [&] (const Block& b, float gapAfter) {
                for (const auto& l : b.lines)
                {
                    l.draw (g, { 0.0f, y, (float) width, l.getHeight() });
                    y += std::ceil (l.getHeight()) + 2.0f;
                }
                y += gapAfter;
            };
            y = (float) versionHeight + 14.0f; // (the version line: the TextEditor above)
            g.drawImageWithin (logoImage(), (width - logoSize) / 2, (int) y, logoSize, logoSize, juce::RectanglePlacement::centred);
            y += (float) logoSize + 14.0f;
            block (about, 10.0f);
            block (credits, 14.0f);
            block (support, 0.0f);
        }
        Block about, credits, support;
        juce::TextEditor versionLine;
    };
    struct About final : ui::dialog::Dialog
    {
        About() : ui::dialog::Dialog ("LYNX SHARE", width + 2 * ui::dialog::padding)
        {
            setComponentID ("about.window");
            addContent (body);
            setButtonsCentred (true);
        }
        Body body;
    };
    auto window = std::make_unique<About>();
    window->addDialogButton (tr ("Support LYNX SHARE"), 2).setComponentID ("about.support");
    window->addDialogButton (tr ("OK"), 1, true);
    return std::unique_ptr<juce::AlertWindow> (window.release());
}

void MainComponent::showLanguageChoice (const juce::String& id)
{
    if (id == i18n::saved())
        return;

    i18n::save (id);
    const auto restart = [this] {
        confirmDiscard ([] {
            lynx::platform::relaunchApp(); // through the package in the Store build (platform/Package.h)
            juce::JUCEApplication::quit();
        });
    };

    // the message is shown in the language just chosen
    const auto table = i18n::tableText (id);
    const juce::LocalisedStrings strings (table, false);
    auto say = [&] (const char* text) { return table.isEmpty() ? lynx::utf8text::toJuce (text) : strings.translate (lynx::utf8text::toJuce (text)); };

    auto* window = new juce::AlertWindow (say (TR_NOOP ("Language")), say (TR_NOOP ("The new language is applied when LYNX SHARE restarts.")),
                                          juce::MessageBoxIconType::InfoIcon);
    window->addButton (say (TR_NOOP ("Restart now")), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (say (TR_NOOP ("Later")), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([restart] (int result) {
                                 if (result == 1)
                                     restart();
                             }),
                             true);
}

bool MainComponent::isProjectFile (const juce::File& file)
{
    return file.hasFileExtension (juce::String (ProjectFile::extension) + ";dawproj;dawproject;flp;als;flm;blx;zip;mod;xm;s3m;it;mmp;mmpz;" + sessionpack::extension);
}

bool MainComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && isProjectFile (juce::File (files[0])) && ! projectLoadRunning();
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.size() == 1 && isProjectFile (juce::File (files[0])))
        openFileRequest (juce::File (files[0]));
}

// Round 190ih (PLAN R3, DF-51 / DF-37): with backups off, FL's "Never (just remind every 10 min)" puts a reminder in
// the hint bar (FL manual, File settings › Backup) and its Save As button "flashes as a save reminder" (Toolbar
// shortcut icons): after ten minutes of unsaved changes the bar says so and the toolbar's Save button blinks until the
// project is saved (steady lit with Settings › Animations off). Nothing runs while backups are on or nothing changed.
void MainComponent::updateSaveReminder()
{
    const auto due = autosaveMinutes == 0 && engine.isModified();
    if (! due)
    {
        saveReminderTicks = 0;
        if (saveButton.getToggleState())
            saveButton.setToggleState (false, juce::dontSendNotification);
        return;
    }
    if (++saveReminderTicks % (30 * 60 * 10) == 0) // every 10 minutes at the 30 Hz timer
        ui::postNotice ({ tr ("Reminder: this project has unsaved changes (backups are off: Settings > General > Save a backup copy)"), {}, false, false }, 8000);
    if (saveReminderTicks >= 30 * 60 * 10)
    {
        const auto lit = ! ui::motion::enabled() || (juce::Time::getMillisecondCounter() / 500u) % 2u == 0u;
        saveButton.setToggleState (lit, juce::dontSendNotification);
    }
}

// round 190ih: Alt+1 … Alt+0, FL's keys for the ten most recent projects (asks to save the current one first)
void MainComponent::openRecent (int index)
{
    if (index < 0 || index >= juce::jmin (10, recent.getNumFiles()))
        return;
    const auto file = recent.getFile (index);
    if (file.existsAsFile())
        openFileRequest (file);
}

void MainComponent::forgetRecent (const juce::File& file)
{
    recent.removeFile (file);
    recentWritten = recent.toString();
    writeRecentInBackground (recentWritten); // (round 190zu-C: through the same worker, so the writes keep their order)
    menuItemsChanged();
}

void MainComponent::locateRecent (const juce::File& file)
{
    forgetRecent (file);
    runAction ("file.open"); // (the found project joins the list when it opens)
}

void MainComponent::rememberRecent (const juce::File& file)
{
    recent.addFile (file);
    // round 190zu-C (M-saveLoad 00d385): every save came here; the checked write (flushed to the disk) then waited on the
    // disk's journal behind the project's own write — the message thread stalled 0.8–5 s saving while playing. The list is
    // written only when it changed (Ctrl+S of the open project changes nothing), on a worker, the newest text last.
    // (integration 7, round 191b: 190zo-D wrote it through safewrite::replaceWithTextLater; forgetRecent writes through this
    // worker, so the list keeps one writer and the writes their order)
    const auto text = recent.toString();
    if (text != recentWritten)
    {
        recentWritten = text;
        writeRecentInBackground (text);
    }
    menuItemsChanged();
}

void MainComponent::writeRecentInBackground (const juce::String& text)
{
    {
        const std::lock_guard<std::mutex> lock (recentWriter->mutex);
        recentWriter->pending = text;
        if (std::exchange (recentWriter->running, true))
            return; // (the running worker writes this text next)
    }
    juce::Thread::launch ([w = recentWriter] {
        for (;;)
        {
            juce::String next;
            {
                const std::lock_guard<std::mutex> lock (w->mutex);
                if (w->pending.isEmpty())
                {
                    w->running = false;
                    w->idle.signal();
                    return;
                }
                next = std::exchange (w->pending, juce::String());
                w->idle.reset();
            }
            safewrite::replaceWithText (PluginHost::settingsFolder().getChildFile ("recentes.txt"), next);
        }
    });
}

std::unique_ptr<juce::Component> MainComponent::makeHelpContent (const keys::KeyMap* keyMapIn, std::function<void()> onManageShortcuts, int maxWidth)
{
    // shortcut sheet: sections of "keys - action" rows, in two columns. Issue #327 (round 190sj): the rows are keys::sheet's
    // (core/KeyMap.h): every key shown is a key-map action, written with the live map's keys (a remapped one too; macOS: ⌘ / ⌥)
    struct Row
    {
        juce::String keys, action;
    };
    struct Section
    {
        juce::String title;
        std::vector<Row> rows;
    };

    const keys::KeyMap defaults;
    const auto& map = keyMapIn != nullptr ? *keyMapIn : defaults;
    std::vector<Section> sections;
    for (const auto& r : keys::sheet::rows())
    {
        const auto title = tr (keys::sheet::sectionTitle (r.section));
        if (sections.empty() || sections.back().title != title)
            sections.push_back ({ title, {} });
        const auto gesture = r.typingKeys ? std::string (r.gesture) : tr (r.gesture).toStdString();
        sections.back().rows.push_back ({ lynx::utf8text::toJuce (keys::sheet::keysText (r, map, lynx::keytext::displayOs(), &gesture)),
                                          tr (keys::sheet::description (r, map)) }); // (the keys' names: tr(), issue #393)
    }

    // the fourth column: every F-key of the live key map (issue #23: the sheet listed no F-keys), custom keys included
    std::vector<std::pair<juce::String, juce::String>> functionKeys;
    for (const auto& b : map.functionKeyBindings())
        if (const auto* action = keys::findAction (b.actionId))
        {
            auto text = tr (action->description);
            if (b.context != keys::Context::global)
                text << " (" << tr (b.context == keys::Context::browser       ? "Browser"
                                    : b.context == keys::Context::mixer       ? "Mixer"
                                    : b.context == keys::Context::playlist    ? "Playlist"
                                    : b.context == keys::Context::pianoRoll   ? "Piano roll"
                                    : b.context == keys::Context::audioEditor ? "Audio editor" // (round 190zg-b)
                                    : b.context == keys::Context::tracker     ? "Tracker"
                                                                               : "Channel rack")
                     << ")";
            functionKeys.push_back ({ juce::String (keys::displayString (b.chord)), text });
        }

    struct Sheet final : juce::Component
    {
        Sheet (std::vector<Section> s, std::vector<std::pair<juce::String, juce::String>> f, std::function<void()> onManage, int maxWidth)
            : sections (std::move (s)), fkeys (std::move (f))
        {
            // issue #234 (round 190ns): the way to change these keys, in the free space under the first columns (FL's
            // shortcut list and its Manage shortcuts window are apart too; LYNX's sheet links them so the keys are found)
            if (onManage)
            {
                manageNote.setText (tr ("Every shortcut can be changed:"), juce::dontSendNotification);
                manageNote.setFont (theme::font (theme::type::body));
                manageNote.setColour (juce::Label::textColourId, theme::colour::textSecondary);
                manageNote.setJustificationType (juce::Justification::centredLeft);
                manageNote.setBorderSize ({});
                manage.setButtonText (tr ("Manage shortcuts..."));
                manage.setFont (theme::font (theme::type::body, true), false, juce::Justification::centredLeft);
                // (round 190sc: the theme's link colour, as every other link, not the accent)
                manage.setTooltip (tr ("Change, add or reset the keys of every action"));
                manage.onClick = std::move (onManage);
                addAndMakeVisible (manageNote);
                addAndMakeVisible (manage);
            }
            // Round 190zp-a (audit K-scaling d811da: "F1 sheet 1500 px"): the sheet reflows to the room it has. Four columns
            // of FL's sheet width (1500 px) where they fit, else three or two, each at least `minColumn` wide (more at a
            // larger Text size); the sections flow down the columns and the sheet grows taller (the window scrolls it then)
            const auto minColumn = juce::roundToInt (300.0f * (float) juce::jmax (100, theme::textSize()) / 100.0f);
            auto width = maxWidth > 0 ? juce::jmin (1500, maxWidth) : 1500;
            columns = 4;
            while (columns > 2 && width < 24 + columns * (minColumn + 24))
                --columns;
            if (columns < 4) // (no wider than a column of the four-column sheet; two columns scroll on a narrower screen)
                width = juce::jmin (width, 24 + columns * (24 + juce::jmax (minColumn, (1500 - 5 * 24) / 4)));
            width = juce::jmax (width, 24 + columns * (minColumn + 24));
            place (width);
            auto firstColumn = 20; // (where the first column ends: the link goes under it)
            for (std::size_t i = 0; i < placed.size(); ++i)
                if (placed[i].column == 0)
                    firstColumn = juce::jmax (firstColumn, placed[i].bottom);
            setSize (width, std::max ({ 520, tallest + 20, onManageShown() ? firstColumn + 8 + 24 + 20 : 0 }));
        }

        bool onManageShown() const { return manage.isVisible(); }

        // where each section (and, last, the Function keys block) goes: its column, its top, its bottom
        struct Placed
        {
            int column = 0, y = 20, bottom = 20;
        };
        int columnWidthFor (int width) const { return (width - (columns + 1) * 24) / columns; }
        // (round 190zp-a: the rows grow with Text size; at 100 % they are the old 24 / 40 / 22 px, the key chips 18 px)
        static int textLine() { return (int) std::ceil (theme::font (theme::type::body).getHeight()); }
        static int rowHeight() { return juce::jmax (24, textLine() + 7); }
        static int twoRowHeight() { return juce::jmax (40, 2 * textLine() + 6); }
        static int fkeyRowHeight() { return juce::jmax (22, textLine() + 5); }
        static int chipHeight() { return juce::jmax (18, (int) std::ceil (theme::font (theme::type::small, true).getHeight()) + 4); }
        int rowsHeight (const Section& section, int columnWidth) const
        {
            auto h = 28;
            const auto keyFont = theme::font (theme::type::small, true), actionFont = theme::font (theme::type::body);
            for (const auto& row : section.rows)
            {
                const auto keyWidth = juce::roundToInt (textcache::stringWidth (keyFont, row.keys)) + 14;
                h += textcache::stringWidth (actionFont, row.action) > (float) (columnWidth - keyWidth - 10) ? twoRowHeight() : rowHeight();
            }
            return h + 14;
        }
        void place (int width)
        {
            placed.assign (sections.size() + 1, {});
            const auto columnWidth = columnWidthFor (width);
            std::vector<int> heights;
            for (const auto& section : sections)
                heights.push_back (rowsHeight (section, columnWidth));
            heights.push_back (28 + (int) fkeys.size() * fkeyRowHeight());
            std::vector<int> columnOf (heights.size(), 0);
            if (columns == 4) // FL's own order: General and Workspace | the next | the rest | Function keys (as before)
                for (std::size_t i = 0; i < sections.size(); ++i)
                    columnOf[i] = i < 2 ? 0 : i == 2 ? 1 : 2;
            else // fewer columns: the blocks in order, a new column once this one holds its share of the height
            {
                const auto total = std::accumulate (heights.begin(), heights.end(), 0);
                int column = 0, used = 0;
                for (std::size_t i = 0; i < heights.size(); ++i)
                {
                    if (used > 0 && column < columns - 1 && used + heights[i] / 2 > (total + columns - 1) / columns)
                    {
                        ++column;
                        used = 0;
                    }
                    columnOf[i] = column;
                    used += heights[i];
                }
            }
            columnOf.back() = columns == 4 ? 3 : columnOf.back();
            std::vector<int> y ((std::size_t) columns, 20);
            tallest = 0;
            for (std::size_t i = 0; i < heights.size(); ++i)
            {
                auto& at = y[(std::size_t) columnOf[i]];
                placed[i] = { columnOf[i], at, at + heights[i] };
                at += heights[i];
                tallest = juce::jmax (tallest, at);
            }
            placedWidth = width;
        }

        void resized() override
        {
            // bottom left, on the first column's left edge
            const auto y = getHeight() - 20 - 24;
            const auto noteWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (manageNote.getFont(), manageNote.getText())) + 8;
            manageNote.setBounds (24, y, noteWidth, 24);
            const auto linkWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body, true), manage.getButtonText())) + 8;
            manage.setBounds (manageNote.getRight(), y, linkWidth, 24);
        }

        void paint (juce::Graphics& g) override
        {
            using namespace theme;
            g.fillAll (colour::bg2);
            const auto columnWidth = columnWidthFor (getWidth());
            if (placedWidth != getWidth()) // (round 190zp-a: placed for this width: the window may have stretched the sheet)
                place (getWidth());

            for (std::size_t i = 0; i < sections.size(); ++i)
            {
                const auto x = 24 + placed[i].column * (columnWidth + 24);
                auto y = placed[i].y;
                const auto& section = sections[i];
                g.setColour (colour::accent);
                g.fillRoundedRectangle ((float) x, (float) y + 4.0f, 3.0f, 12.0f, 1.5f);
                g.setColour (colour::textPrimary);
                g.setFont (font (type::title, true));
                g.drawText (section.title, x + 10, y, columnWidth - 10, 20, juce::Justification::centredLeft);
                y += 28;

                for (const auto& row : section.rows)
                {
                    const auto& keys = row.keys;
                    g.setFont (font (type::small, true));
                    const auto keyWidth = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), keys)) + 14;
                    g.setColour (colour::bg4);
                    g.fillRoundedRectangle ((float) x, (float) y + 1.0f, (float) keyWidth, (float) chipHeight(), radius::sm);
                    g.setColour (colour::textPrimary);
                    g.drawText (keys, x, y + 1, keyWidth, chipHeight(), juce::Justification::centred);
                    g.setColour (colour::textSecondary);
                    g.setFont (font (type::body));
                    // (round 190oj WG-4: an action that does not fit on one line takes two lines, instead of "res..."; issue
                    // #379, round 190ul: no longer squeezed to 85 % on one line first)
                    const auto& action = row.action; // (round 190rs's "Save new version / open": keys::sheet::description)
                    const auto room = columnWidth - keyWidth - 10;
                    if (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), action) > (float) room)
                    {
                        g.drawFittedText (action, x + keyWidth + 10, y, room, twoRowHeight() - 2, juce::Justification::centredLeft, 2, 1.0f);
                        y += twoRowHeight();
                    }
                    else
                    {
                        g.drawFittedText (action, x + keyWidth + 10, y, room, chipHeight() + 2, juce::Justification::centredLeft, 1, 1.0f);
                        y += rowHeight();
                    }
                }

                y += 14;
            }

            // Function keys
            const auto x = 24 + placed.back().column * (columnWidth + 24);
            auto y = placed.back().y;
            g.setColour (colour::accent);
            g.fillRoundedRectangle ((float) x, (float) y + 4.0f, 3.0f, 12.0f, 1.5f);
            g.setColour (colour::textPrimary);
            g.setFont (font (type::title, true));
            g.drawText (tr ("Function keys"), x + 10, y, columnWidth - 10, 20, juce::Justification::centredLeft);
            y += 28;
            g.setFont (font (type::small, true));
            int keyWidth = 0;
            for (const auto& [keys, text] : fkeys)
                keyWidth = juce::jmax (keyWidth, juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), keys)) + 14);
            for (const auto& [keys, text] : fkeys)
            {
                g.setFont (font (type::small, true));
                g.setColour (colour::bg4);
                g.fillRoundedRectangle ((float) x, (float) y + 1.0f, (float) keyWidth, (float) chipHeight(), radius::sm);
                g.setColour (colour::textPrimary);
                g.drawText (keys, x, y + 1, keyWidth, chipHeight(), juce::Justification::centred);
                g.setColour (colour::textSecondary);
                g.setFont (font (type::body));
                g.drawFittedText (text, x + keyWidth + 10, y, columnWidth - keyWidth - 10, chipHeight() + 2, juce::Justification::centredLeft, 1, 1.0f);
                y += fkeyRowHeight();
            }
        }

        std::vector<Section> sections;
        std::vector<std::pair<juce::String, juce::String>> fkeys;
        juce::Label manageNote;
        juce::HyperlinkButton manage;
        int columns = 4, tallest = 0, placedWidth = 0;
        std::vector<Placed> placed;
    };

    return std::make_unique<Sheet> (std::move (sections), std::move (functionKeys), std::move (onManageShortcuts), maxWidth);
}

void MainComponent::showHelp()
{
    juce::DialogWindow::LaunchOptions options;
    // issue #234: the sheet's "Manage shortcuts..." link closes it and opens the Shortcut manager
    // round 190yl (audit C-shortcuts fa3c53): the 1500 px sheet scrolls on a smaller screen (its right columns were
    // out of reach); a screen it fits gets it as before
    // round 190zp-a (audit K-scaling d811da): narrower screens get three or two columns instead of a sideways scroll
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
    const auto room = display != nullptr ? display->userArea.getWidth() - 40 : 0;
    options.content.setOwned (fitContentToScreen (makeHelpContent (&keyMap, [safe = juce::Component::SafePointer<MainComponent> (this)] {
                                  if (safe == nullptr)
                                      return;
                                  safe->closeHelp();
                                  safe->showShortcutManager();
                              }, room)).release());
    options.dialogTitle = tr ("LYNX SHARE shortcuts");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
    {
        keepAboveMainWindow (*dialog);
        helpWindow = dialog;
    }
}

void MainComponent::closeHelp()
{
    // (the key may come from the sheet itself: delete it after this call stack)
    if (helpWindow == nullptr)
        return;
    helpWindow->setVisible (false);
    juce::MessageManager::callAsync ([w = helpWindow] { delete w.getComponent(); });
    helpWindow = nullptr;
}

void MainComponent::closeUnfocusedWindows()
{
    // FL's Ctrl+F12 (CloseAllUnfocusedWindowsAction, round 167o): every window but the focused one closes. LYNX's
    // docked or detached panels and dialogs that wait for an answer stay, as for F12.
    auto* focused = juce::TopLevelWindow::getActiveTopLevelWindow();
    auto* main = getTopLevelComponent();
    juce::Array<juce::Component::SafePointer<juce::DocumentWindow>> close;
    for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
        if (auto* w = dynamic_cast<juce::DocumentWindow*> (juce::TopLevelWindow::getTopLevelWindow (i)))
            if (w != focused && w != main && w->isVisible() && ! w->isCurrentlyModal() && ! (bool) w->getProperties()["lynxPanel"])
                close.add (w);
    for (auto& w : close)
        if (w != nullptr)
            w->closeButtonPressed();
}

void MainComponent::showSetupWizard()
{
    // on top of the main window (round 140), so the DAW is visible behind it from the first start on
    if (setupOverlay != nullptr)
        return;
    auto safe = juce::Component::SafePointer<MainComponent> (this);
    setupOverlay = lynx::makeSetupWizardOverlay (
        engine,
        [safe] (const juce::String& language) {
            if (safe != nullptr)
                safe->showLanguageChoice (language);
        },
        [safe] {
            juce::MessageManager::callAsync ([safe] { // the overlay's own button is still running
                if (safe != nullptr)
                    safe->setupOverlay.reset();
            });
        },
        (int) layoutStyle,
        [safe] (int style) { // round 184a S17: the workflow chosen in the wizard (Pattern stays selected unless changed)
            juce::MessageManager::callAsync ([safe, style] {
                if (safe == nullptr)
                    return;
                safe->setLayoutStyle ((layoutstyle::Style) juce::jlimit (0, layoutstyle::count - 1, style));
                safe->saveUiSettings();
            });
        });
    addAndMakeVisible (*setupOverlay);
    setupOverlay->setBounds (getLocalBounds());
    setupOverlay->toFront (true);
    hostSetupOverlayNatively();
}

void MainComponent::showImportReport()
{
    // summary of what the .flp had that LYNX doesn't reproduce exactly (only when there is something to say)
    const auto& r = engine.getImportReport();
    const auto& missing = engine.getMissingPlugins();
    auto list = [] (const std::map<std::string, int>& items) {
        std::vector<std::pair<int, std::string>> sorted;
        for (const auto& [name, count] : items)
            sorted.push_back ({ count, name });
        std::sort (sorted.rbegin(), sorted.rend());
        juce::StringArray lines;
        for (const auto& [count, name] : sorted)
            lines.add ("  " + lynx::utf8text::toJuce (name) + (count > 1 ? " (" + juce::String (count) + ")" : juce::String()));
        return lines.joinIntoString ("\n");
    };

    juce::String text;

    if (! r.approximated.empty())
        text << tr ("Approximated by the built-in synth:") << "\n" << list (r.approximated) << "\n\n";
    if (! r.unsupported.empty())
        text << tr ("No equivalent (played with a synth preset):") << "\n" << list (r.unsupported) << "\n\n";
    // round qafix190kq (QA of 0.1.30): automation, clip data, grooves, scenes, MIDI / note effects... are not instruments
    // played with a synth preset; they have a heading of their own
    if (! r.notReproduced.empty())
        text << tr ("Not reproduced (left out or played differently):") << "\n" << list (r.notReproduced) << "\n\n";
    if (const auto& matched = engine.getMatchedPlugins(); ! matched.isEmpty())
        text << tr ("Plugins found on this PC:") << "\n  " << matched.joinIntoString ("\n  ") << "\n\n";
    if (! missing.isEmpty())
        text << tr ("Plugins not installed on this PC (or in a folder LYNX SHARE doesn't scan; Options > Setup wizard):") << "\n  "
             << missing.joinIntoString ("\n  ") << "\n\n";
    if (const auto& lost = engine.getPluginsWithoutState(); ! lost.isEmpty())
        text << tr ("Plugins found but playing their default settings (the project saved them for the other format, VST2/VST3):") << "\n  "
             << lost.joinIntoString ("\n  ") << "\n\n";
    if (const auto failed = engine.getPluginHost().getLoadFailures(); ! failed.isEmpty())
        text << tr ("Plugins installed but not loaded (silent):") << "\n  " << failed.joinIntoString ("\n  ") << "\n\n";
    if (! r.droppedEffects.empty())
        text << tr ("Effects with no equivalent (left out):") << "\n" << list (r.droppedEffects) << "\n\n";
    if (! r.partialEffects.empty())
        text << tr ("Effects kept but approximated or partly reproduced:") << "\n" << list (r.partialEffects) << "\n\n";
    if (r.missingSamples > 0)
        text << tr ("Samples missing on this machine: {0}", { juce::String (r.missingSamples) }) << "\n";
    if (r.relocatedSamples > 0)
        text << tr ("Samples found in another folder than the project says (FL Studio's folders or next to the project): {0}",
                    { juce::String (r.relocatedSamples) }) << "\n";

    if (text.isEmpty())
        return;
    text = text.trimEnd();
    // round 190kp (QA of 0.1.30): a long report (a big Live set has 40+ lines) was cut at the screen's height, with no way
    // to read the rest. Past a screenful the lines go into a read-only text box of a fixed size that scrolls (JUCE's own
    // text block grows with the text and ran under the OK button); a short report shows as before.
    constexpr int plainLines = 30;
    if (juce::StringArray::fromLines (text).size() <= plainLines)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Project import"), text);
        return;
    }
    struct ReportWindow final : juce::AlertWindow
    {
        explicit ReportWindow (const juce::String& report, int height)
            : juce::AlertWindow (tr ("Project import"), {}, juce::MessageBoxIconType::InfoIcon)
        {
            box.setMultiLine (true, true);
            box.setReadOnly (true);
            box.setScrollbarsShown (true);
            box.setCaretVisible (false);
            box.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
            box.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            box.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
            box.setColour (juce::TextEditor::shadowColourId, juce::Colours::transparentBlack);
            if (isColourSpecified (juce::AlertWindow::textColourId))
                box.setColour (juce::TextEditor::textColourId, findColour (juce::AlertWindow::textColourId));
            box.setFont (getLookAndFeel().getAlertWindowMessageFont());
            box.setText (report, false);
            box.setSize (760, height);
            addCustomComponent (&box);
            addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey), juce::KeyPress (juce::KeyPress::escapeKey));
        }
        juce::TextEditor box;
    };
    const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                          ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.getHeight()
                          : 800;
    auto* window = new ReportWindow (text, juce::jlimit (240, 600, area - 260));
    window->enterModalState (true, nullptr, true);
    keepAboveMainWindow (*window);
}

void MainComponent::showAudioSettings()
{
    openSettings ((int) SettingsPage::audio);
}
// --- the Channel Rack's filter box ---------------------------------------------------------------

void MainComponent::FilterBox::paint (juce::Graphics& g)
{
    using namespace theme;
    auto area = getLocalBounds().toFloat();
    g.setColour (hovered ? colour::bg3 : colour::bg1);
    g.fillRoundedRectangle (area, radius::sm);
    g.setColour (hovered ? colour::borderStrong : colour::border);
    g.drawRoundedRectangle (area.reduced (0.5f), radius::sm, 1.0f);
    // round 170e2: a funnel names the box (it showed only "All")
    icons::draw (g, Icon::filter, area.withWidth (22.0f).withSizeKeepingCentre (13.0f, 13.0f), colour::textSecondary);
    g.setColour (colour::textPrimary);
    g.setFont (font (type::small));
    g.drawText (text, getLocalBounds().withTrimmedLeft (22).withTrimmedRight (16), juce::Justification::centredLeft, true);
    icons::draw (g, Icon::chevronDown, area.removeFromRight (16.0f).reduced (3.0f).translated (-2.0f, 0.0f), colour::textSecondary);
}
// FL's Tools › Macros › Prepare for performance mode ([DECOMP] FUN_0122d010, its "Marker settings" dialog: marker count
// 4 / 8 / 16 / 32 / 64, default 16; spacing 1…128 steps, default 16 = a bar): room for a launch grid before the song,
// a marker per column, a Start marker, Performance mode on, the zone in view. FL warns it can't be undone; in LYNX it
// is one undo step.
void MainComponent::prepareForPerformance()
{
    auto* window = new juce::AlertWindow (tr ("Prepare for performance mode"),
                                          tr ("Inserts empty columns before the song for the clips to launch, a marker on each, and a Start "
                                              "marker where the song begins; Performance mode is turned on."),
                                          juce::MessageBoxIconType::NoIcon);
    window->addComboBox ("count", { "4", "8", "16", "32", "64" }, tr ("Marker count"));
    window->addComboBox ("spacing", { tr ("1 step"), tr ("2 steps"), tr ("1 beat"), tr ("2 beats"), tr ("1 bar"), tr ("2 bars"), tr ("4 bars"), tr ("8 bars") },
                         tr ("Spacing"));
    if (auto* c = window->getComboBoxComponent ("count"))
        c->setSelectedItemIndex (2, juce::dontSendNotification);
    if (auto* c = window->getComboBoxComponent ("spacing"))
        c->setSelectedItemIndex (4, juce::dontSendNotification);
    window->addButton (tr ("Accept"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result) {
                                 if (result != 1)
                                     return;
                                 const auto count = 4 << juce::jlimit (0, 4, window->getComboBoxComponent ("count")->getSelectedItemIndex());
                                 const auto steps = 1 << juce::jlimit (0, 7, window->getComboBoxComponent ("spacing")->getSelectedItemIndex());
                                 engine.editSong ([count, steps] (Song& s) { perf::prepareForPerformance (s, count, (std::int64_t) steps * (ppq / 4)); });
                                 showPanel (Panel::playlist);
                                 playlist.runAction ("playlist.zoomPerformance");
                             }),
                             true);
    keepAboveMainWindow (*window);
}

} // namespace lynx

// --- the game controller (round 184a, S16) ---------------------------------------------------------------------------

namespace lynx
{
void MainComponent::updateGamepad()
{
    const auto on = engine.getMidiPrefs().gamepad;
    if (on == (gamepadInput != nullptr))
        return;
    if (! on)
    {
        gamepadInput.reset();
        if (gamepadHints != nullptr)
            removeChildComponent (gamepadHints.get());
        gamepadHints.reset();
        return;
    }
    gamepadInput = std::make_unique<GamepadInput> ([safe = juce::Component::SafePointer<MainComponent> (this)] (const gamepad::Changes& c,
                                                                                                             const gamepad::State& s, double dt) {
        if (safe != nullptr)
            safe->gamepadChanges (c, s, dt);
    });
    if (! gamepadInput->available())
        ui::postHint ({ tr ("Game controllers are not supported on this system yet. Use a MIDI controller instead."), {} }, 5000);
}

int MainComponent::gamepadInsert() const
{
    const auto& song = engine.getSong();
    const auto track = playlist.getCurrentTrack();
    if (track >= 0 && track < (int) song.playlistTracks.size())
        if (const auto insert = song.playlistTracks[(std::size_t) track].mixerTrack; insert >= 0 && insert < (int) song.mixer.size())
            return insert;
    const auto channel = engine.getSelectedChannel();
    if (channel >= 0 && channel < (int) song.channels.size())
        if (const auto insert = song.channels[(std::size_t) channel].mixerTrack; insert >= 0 && insert < (int) song.mixer.size())
            return insert;
    return -1;
}

void MainComponent::gamepadChanges (const gamepad::Changes& c, const gamepad::State& s, double seconds)
{
    using namespace gamepad;
    // every change is also a MIDI controller on channel 16, so Link to controller can learn it
    for (int i = 0; i < c.controllerCount; ++i)
        engine.injectMidiInput (juce::MidiMessage::controllerEvent (midiChannel, c.controller[(std::size_t) i], c.value[(std::size_t) i]));
    if (c.connectedChanged)
        ui::postHint ({ s.connected ? tr ("Game controller connected") : tr ("Game controller disconnected"), {} }, 3000);

    const auto& map = defaultMap();
    for (int i = 0; i < c.pressedCount; ++i)
    {
        const auto action = map[(std::size_t) c.pressed[(std::size_t) i]];
        switch (action)
        {
            case Action::playStop: runAction ("transport.playStop"); break;
            case Action::record: runAction ("transport.record"); break;
            case Action::undo: runAction ("edit.undo"); break;
            case Action::metronome: runAction ("transport.metronome"); break;
            case Action::previousPattern: runAction ("pattern.previous"); break;
            case Action::nextPattern: runAction ("pattern.next"); break;
            case Action::finish: runAction ("file.export"); break;
            case Action::previousTrack:
            case Action::nextTrack:
            {
                const auto t = playlist.getCurrentTrack();
                playlist.selectTrack (t < 0 ? 0 : t + (action == Action::nextTrack ? 1 : -1));
                const auto& song = engine.getSong();
                const auto now = playlist.getCurrentTrack();
                if (now >= 0 && now < (int) song.playlistTracks.size())
                    if (const auto ch = song.playlistTracks[(std::size_t) now].channel; ch >= 0 && ch < (int) song.channels.size())
                        engine.setSelectedChannel (ch); // an instrument track: its channel plays the keys
                break;
            }
            case Action::barBack:
            case Action::barForward:
            {
                // to the previous / next bar line (from inside a bar, back goes to its start)
                const auto bar = (double) engine.getSong().barTicks();
                const auto at = engine.getTransport().positionTicks.load() / bar;
                const auto target = action == Action::barForward ? std::floor (at + 1e-6) + 1.0 : std::ceil (at - 1e-6) - 1.0;
                engine.seek (juce::jmax (0.0, target) * bar);
                break;
            }
            case Action::hints:
                if (gamepadHints == nullptr)
                {
                    gamepadHints = makeGamepadHints();
                    addChildComponent (*gamepadHints);
                }
                gamepadHints->setCentrePosition (getLocalBounds().getCentre());
                gamepadHints->setVisible (true);
                gamepadHints->toFront (false);
                break;
            case Action::none:
                break;
        }
    }
    for (int i = 0; i < c.releasedCount; ++i)
        if (map[(std::size_t) c.released[(std::size_t) i]] == Action::hints && gamepadHints != nullptr)
            gamepadHints->setVisible (false);

    // the triggers: the selected track's volume; the left stick's X: its pan (only while pushed)
    const auto insert = gamepadInsert();
    if (insert < 0)
        return;
    if (const auto db = volumeStepDb (s, seconds); db != 0.0)
        engine.editLevels ([insert, db] (Song& song) {
            auto& v = song.mixer[(std::size_t) insert].volume;
            v = juce::jlimit (0.0f, 1.0f, faderPosition (faderGain (v) * juce::Decibels::decibelsToGain ((float) db)));
        });
    if (const auto pan = axis (s, Axis::leftX); pan != 0.0f)
        engine.editLevels ([insert, pan] (Song& song) { song.mixer[(std::size_t) insert].pan = juce::jlimit (-1.0f, 1.0f, pan); });
}
} // namespace lynx

// round 190iv: the toolbar per layout style (Simple capsules, Live control bar); kept in its own file
#include "ui/ToolbarLooks.inc"
#include "ui/ToolbarOverflow.inc" // round 190qg
#include "ui/Customise190ss.inc"  // round 190ss (0.1.33 block C)
#include "ui/CustomActions190zp.inc" // round 190zp-c (C-palette 3a8b63)
#include "ui/Pins190xm.inc"       // round 190xm (#424 #425 #430 #438 #449 #453 #458: the pins and their actions)
#include "ui/Menus190tr.inc"       // round 190tr (#300: Customize › Menus)

// Round 190ta (the 0.1.33 REA gap-hunt of FL Studio 2026): FL's Channel rack menu (SSMenu) items on the selected channels that
// LYNX lacked (rea190bc/areas/rack.tsv rack-0065..0084; docs/analise/COVERAGE-0.1.33-TECH.md). `second`: the part after
// "Transpose selected..." (swing mix, the mixer tracks), else the part after "Group selected..." (colours, mute)
namespace lynx
{
void MainComponent::addRackSelectionItems190ta (juce::PopupMenu& menu, bool second)
{
    const auto selected = engine.getSelectedChannels();
    const auto any = ! selected.empty();
    if (! second)
    {
        juce::PopupMenu colours;
        // Gradient...: FL's gradient editor from the first to the last selected channel's colour (as the Mixer's)
        colours.addItem (tr ("Gradient..."), selected.size() > 1, false, [this, selected] {
            auto sorted = selected;
            std::sort (sorted.begin(), sorted.end());
            const auto& channels = engine.getSong().channels;
            const auto colourOf = [&channels] (int c) {
                const auto v = c >= 0 && c < (int) channels.size() ? channels[(std::size_t) c].colour : 0u;
                return v != 0 ? juce::Colour (v) : juce::Colour (lynxPalette()[0]);
            };
            showGradientColourDialog (colourOf (sorted.front()), colourOf (sorted.back()), (int) sorted.size(),
                                      [this, sorted] (juce::Colour first, juce::Colour last) {
                                          engine.editSong ([sorted, first, last] (Song& s) { racksel190ta::gradient (s, sorted, first.getARGB(), last.getARGB()); });
                                      });
        });
        // Random: each selected channel a colour of the palette
        colours.addItem (tr ("Random"), any, false, [this, selected] {
            const auto& palette = lynxPalette();
            std::vector<std::uint32_t> picks;
            for (std::size_t k = 0; k < selected.size(); ++k)
                picks.push_back (palette[(std::size_t) juce::Random::getSystemRandom().nextInt ((int) palette.size())]);
            engine.editSong ([selected, picks] (Song& s) {
                for (std::size_t k = 0; k < selected.size(); ++k)
                    if (selected[k] >= 0 && selected[k] < (int) s.channels.size())
                        s.channels[(std::size_t) selected[k]].colour = picks[k];
            });
        });
        // All...: one colour for every selected channel (FL's colour selector)
        colours.addItem (tr ("All..."), any, false, [this, selected] {
            const auto& channels = engine.getSong().channels;
            const auto current = selected.front() < (int) channels.size() ? channels[(std::size_t) selected.front()].colour : 0u;
            const auto set = [this, selected] (std::uint32_t colour) {
                engine.editSong ([selected, colour] (Song& s) { racksel190ta::colourAll (s, selected, colour); });
            };
            const auto mouse = juce::Desktop::getMousePosition();
            ui::showColourPickerPopup ({ mouse.x, mouse.y, 1, 1 }, tr ("Color selected"), current != 0 ? juce::Colour (current) : juce::Colour (lynxPalette()[0]), {},
                                       [set] (juce::Colour c) { set (c.getARGB()); }, {}, [set] { set (0); });
        });
        menu.addSubMenu (tr ("Color selected"), colours, any);
        menu.addItem (tr ("Mute selected"), any, false, [this, selected] { engine.editSong ([selected] (Song& s) { racksel190ta::setMuted (s, selected, true); }); });
        menu.addItem (tr ("Unmute selected"), any, false, [this, selected] { engine.editSong ([selected] (Song& s) { racksel190ta::setMuted (s, selected, false); }); });
        return;
    }
    juce::PopupMenu swing;
    for (const auto percent : { 0, 25, 50, 75, 100 })
        swing.addItem (juce::String (percent) + "%", any, false, [this, selected, percent] {
            engine.editSong ([selected, percent] (Song& s) { racksel190ta::setSwingMix (s, selected, (float) percent / 100.0f); });
        });
    swing.addItem (tr ("Custom..."), any, false, [this, selected] { rack.setSwingMixOfSelected (selected.front()); });
    menu.addSubMenu (tr ("Set swing mix for selected"), swing, any);
    // FL's hint: "Select the mixer tracks that the selected channels are routed to"
    menu.addItem (tr ("Select mixer tracks for the selected channels"), any, false, [this, selected] {
        const auto tracks = racksel190ta::mixerTracksOf (engine.getSong(), selected);
        if (! tracks.empty())
            mixer.selectTracks (tracks, tracks.front());
    });
}
juce::Component* MainComponent::menuKeyPanel()
{
    // round 190yv (a11yKeyboard 4d044a): the focused panel's editor for Shift+F10 / the Menu key (the panels mostly leave
    // the keyboard focus on the main window)
    const auto panel = workspace.getFocused();
    if (! workspace.isPanelVisible (panel))
        return nullptr;
    switch (panel)
    {
        case Panel::channelRack: return &rack;
        case Panel::pianoRoll: return &pianoRoll;
        case Panel::playlist: return &playlist;
        case Panel::mixer: return &mixer;
        case Panel::browser: return &browser;
        default: break;
    }
    return nullptr;
}

} // namespace lynx

#include "ui/ScaleHint190zg.inc" // round 190zg-c: the one-time Interface size hint
