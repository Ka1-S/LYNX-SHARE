#pragma once

#include "ui/HowTo.h" // round 190qx
#include "core/LiveKeys.h" // (round 190ih)

#include "core/ProjectKey.h"
#include "core/Preferences.h"
#include "core/ChordReadout.h"

#include <array>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/KeyMap.h"
#include "core/UndoKeys.h"
#include "core/LayoutStyle.h"
#include "core/Performance.h"
#include "ui/NewProjectDialog.h" // (OfferedPlace)
#include "ui/UiTrace.h"
#include "ui/CloseRescue.h"
#include "core/ToolbarLayout.h"
#include "core/ValueMath.h"
#include "engine/AudioEngine.h"
#include "engine/MidiFileIo.h"
#include "engine/ProjectFile.h"
#include "ui/BrowserComponent.h"
#include "ui/MapMode.h"
#include "ui/Onboarding.h" // (round 190np)
#include "ui/Icons.h"
#include "ui/ChannelRackComponent.h"
#include "ui/PianoRollComponent.h"
#include "ui/MixerComponent.h"
#include "ui/RackNameGrip.h" // (round 190zg-b)
#include "ui/DetailView.h"
#include "ui/PlaylistComponent.h"
#include "ui/RoutingCablesView.h" // round 190sw (issue #292)
#include "ui/MacMenuBar.h"        // round 190sw (issue #322)
#include "ui/SessionDialogs.h"
#include "ui/SimpleWorkflow.h"
#include "ui/SupportLynx.h"
#include "ui/LatencyNotice.h"
#include "ui/LiveSessionUi.h"
#include "ui/HintBar.h"
#include "ui/Splash.h"
#include "ui/FrameTicker.h"
#include "ui/Motion.h"
#include "ui/Toolbar.h"
#include "ui/SafeStartBar.h" // round 190zb_b
#include "ui/Updater.h"
#include "ui/WindowAudio.h" // issue #232 stage 2 (round 190nz)
#include "ui/ValueControl.h"
#include "ui/Workspace.h"
#include "ui/ActionSearch.h" // round 190nq (#228)
#include "ui/StaleDrag.h" // issue #515 (round 190zn-B)

namespace lynx
{
class GamepadInput;
namespace ui
{
struct Notice; // (ui/Notices.h)
}
struct SaveProjectRequest; // ui/SaveProjectDialog.h (round 190ue)
struct SettingsHooks; // (ui/SettingsPages.h)
namespace folderwatch
{
class Watcher;
}
namespace gamepad
{
struct Changes;
struct State;
} // namespace gamepad

// Round 191u (perf): an IconButton kept as a picture without transparency. `backdrop` draws what its parent paints under
// it (in the parent's coordinates); that is drawn into the picture with the button, so a frame copies RGB pixels instead
// of blending transparent ones. The button itself stays non-opaque (an opaque one would cut its area out of the parent's
// clip, which made the parent's rounded fills cost more than the copy saves). The parent redraws the picture when what it
// paints there changes (MainComponent::refreshButtonBackdrops); a repaint, a new size or a new scale draw it again.
class BackdropIconButton final : public IconButton
{
public:
    using IconButton::IconButton;
    void setBackdrop (std::function<void (juce::Graphics&)> painter)
    {
        backdrop = std::move (painter);
        if (backdrop != nullptr)
            setCachedComponentImage (new Picture (*this));
        else
            setBufferedToImage (false);
        repaint();
    }

protected:
    void paint (juce::Graphics& g) override
    {
        if (backdrop != nullptr)
        {
            const juce::Graphics::ScopedSaveState saved (g);
            g.addTransform (juce::AffineTransform::translation ((float) -getX(), (float) -getY()));
            backdrop (g);
        }
        IconButton::paint (g);
    }

private:
    std::function<void (juce::Graphics&)> backdrop;
    struct Picture final : public juce::CachedComponentImage
    {
        explicit Picture (juce::Component& c) : owner (c) {}
        void paint (juce::Graphics& g) override
        {
            const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
            const auto bounds = owner.getLocalBounds();
            const auto pixels = (bounds.toFloat() * scale).getSmallestIntegerContainer();
            if (pixels.isEmpty())
                return;
            if (image.isNull() || image.getBounds() != pixels)
            {
                image = juce::Image (juce::Image::RGB, pixels.getWidth(), pixels.getHeight(), true);
                valid = false;
            }
            if (! valid)
            {
                juce::Graphics picture (image);
                picture.addTransform (juce::AffineTransform::scale (scale));
                owner.paintEntireComponent (picture, true);
                valid = true;
            }
            g.setColour (juce::Colours::black.withAlpha (owner.getAlpha()));
            g.drawImageTransformed (image, juce::AffineTransform::scale ((float) bounds.getWidth() / (float) image.getWidth(),
                                                                         (float) bounds.getHeight() / (float) image.getHeight()), false);
        }
        bool invalidateAll() override { valid = false; return true; }
        bool invalidate (const juce::Rectangle<int>&) override { valid = false; return true; }
        void releaseResources() override { image = {}; valid = false; }
        juce::Component& owner;
        juce::Image image;
        bool valid = false;
    };
};

class LyricsPanel;
class NotesPanel;
namespace startpageui
{
struct Host; // ui/StartPage.h (round 191u)
}
namespace toolsguide
{
class Guide; // ui/ToolsGuide.h (round 190vg)
}

class MainComponent final : public juce::Component,
                            public juce::DragAndDropContainer,
                            public juce::FileDragAndDropTarget, // (round 190ih: a project file dropped on the window opens)
                            public ui::HintSource,
                            private juce::MenuBarModel,
                            private juce::Timer,
                            private juce::ChangeListener
{
public:
    // round 190hq (B20): the "Save a copy for an older LYNX" window for project text `json` (its list goes into `list`,
    // which must outlive the window); --tempomarkershot paints it
    static juce::AlertWindow* buildSaveCopyWindow (const juce::String& json, std::shared_ptr<juce::TextEditor> list);
    // Round 192b: the project as LYNX knows it (no plugin is asked) goes into a backup that the next start offers. False: not written
    bool saveCopyForNextStart (juce::String& error, juce::File* written = nullptr);
    bool saveCopyBesideStuck (juce::String& error, const juce::String& plugin); // (an export that does not stop; `plugin` may be empty)
    void sessionClosed(); // (round 192b: a clean end without this window's destructor: the next start has nothing to recover)
    void closeAskedBySystem(); // round 192a: a signal asks LYNX to close: unsaved work goes into a backup first
    void backupNowForTest() { autosave(); } // --rtstress --backuptest (round 177d)
    // round 192b (src/Backup192b.inc): the open project's name and the copies kept of each project; a backup still at work
    void setBackupsForTest (const juce::String& project, int keep) { projectName = project; autosaveKeep = keep; }
    bool backupRunningForTest() const { return autosaveRunning->load(); }
    // (rollup 0.1.36) runs on the timed backup's thread once its name is taken, before the write; the session marker's place
    void setBackupWriteForTest (std::function<void()> beforeWrite) { backupWriteForTest = std::move (beforeWrite); }
    void setSessionMarkerForTest (const juce::File& marker) { sessionMarker = marker; }
    static int sweepSaveTempsForTest (const juce::File& folder) { return sweepSaveTemps (folder, {}); }
    static void rotateBackupsForTest (const juce::File& folder, const juce::String& stem, int keep, const juce::String& justWritten) { rotateBackupsIn (folder, stem, keep, justWritten); }
    static juce::File takeBackupOfAskedClose (const juce::File& folder);
    // --rtstress --savetest (round 190zu-C, M-saveLoad 00d385): the in-app save (Ctrl+S's writeProjectFile) to `file`;
    // `done` runs on the message thread once the file is written
    void saveNowForTest (const juce::File& file, std::function<void()> done) { writeProjectFile (file, std::move (done), false); }
    // `restoreUserSettings`: load/save the workspace layout, key map and UI options from the user
    // settings (off for --snapshot, which must look the same on every machine).
    explicit MainComponent (AudioEngine& engine, bool restoreUserSettings = true);
    ~MainComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override; // right-click on the toolbar: the toolbar menu
    bool keyPressed (const juce::KeyPress& key) override;
    void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override; // (issue #12: drops on windows)
    // issue #174: a Browser / Edison sample or a Playlist audio clip dragged onto a plugin's own editor (or out of LYNX)
    // goes on as the system's file drag (ui/ExternalDrag.h)
    bool shouldDropFilesWhenDraggedExternally (const juce::DragAndDropTarget::SourceDetails& details, juce::StringArray& files,
                                               bool& canMoveFiles) override;
    bool keyFromSecondaryWindow (const juce::KeyPress& key); // a key a tool / plugin window left unused
    bool keyFromPluginView (const juce::KeyPress& key, bool optionOn); // a plain key over a focused plugin (issue #96)
    bool keyStateChanged (bool isKeyDown) override;
    ui::Hint hintAt (juce::Point<int> position) override; // the toolbar's background: how to edit it

    // Opens .lynx or .flp (also used by the command line).
    void openFile (const juce::File& file);
    // A file the operating system asks LYNX to open while it runs (macOS Finder): as File › Open, unsaved changes are
    // asked about first; waits for a project still loading.
    void openFileRequest (const juce::File& file);
    // The document currently saved/opened, empty for an unsaved or imported song.
    juce::File getCurrentProjectFile() const { return currentFile; }
    void showSetupWizard(); // first run, or Options > Setup wizard (an overlay over this component)
    void closeSetupWizardForSnapshot() { setupOverlay.reset(); }
    void refreshTweakReadoutForSnapshot() { refreshTweakReadout(); resized(); }
    // round 190sk (--selftest "menuwindows190sk"): a menu of the menu bar as clicking its name builds it
    juce::PopupMenu menuForCheck (int index, const juce::String& name) { return getMenuForIndex (index, name); }

    // Asks "save changes?" if there are any; `then` runs unless the user cancels.
    // `quitting` (round 192a): LYNX ends with `then`; when a save is still being written then, onQuitWaitsForSave is called
    void confirmDiscard (std::function<void()> then, bool quitting = false);
    // round 192a: every question is answered and only the disk holds the quit up: Main.cpp takes the windows off the screen and calls
    // finishPendingSave (never given up on), which ends with the quit, or with a save that failed: then the windows come back
    std::function<void()> onQuitWaitsForSave;
    // the entry and inbox other LYNX SHARE windows and a double-clicked project find this one by (again after windows::stop)
    void startWindowLink();
    // round 190vl (#408): the open "save changes?" question (one at a time) and what runs after its answer
    juce::Component::SafePointer<juce::Component> discardQuestion;
    std::function<void()> afterDiscardQuestion;
    // The main window came up (issue #62): the detached panels restored with the layout go to their saved place, above it.
    void restoreDetachedWindows() { workspace.restoreDetachedWindows(); }
    // Issue #123: at start-up without a file to open, FL's "Startup project" (Settings › General › Startup): the default
    // template as a new untitled project (nothing changes while it is LYNX's default), an empty project or the last one.
    void openStartupProject();

    // issue #232 (round 190ns, LYNX extra, stage 1 of docs/design/PROJECT_TABS.md): File › Open in new window: another
    // LYNX SHARE window (its own process, as a second start already is) with `file`, or with the start-up project when
    // `file` is empty. False when it could not be started.
    bool openInNewWindow (const juce::File& file);
    // Round 190yw (J-multiWindow, LYNX extra): the process id of another LYNX SHARE window that has `file` open, 0 = none.
    static int otherWindowWith (const juce::File& file);

    // For --snapshot mode: 0 = Channel Rack, 1 = Piano Roll (on the channel with the most notes), 2 = Playlist, 3 = Mixer,
    // each maximized on the workspace; showDesktopForSnapshot shows the default layout (with `extraPanels`, the
    // Piano Roll and Mixer floating too).
    void selectTabForSnapshot (int tab);
    // --uiperf / tests: F8's Plugin picker (round 171c), and whether it is open
    void togglePluginPickerForSnapshot() { togglePluginPicker(); }
    juce::Component* pluginPickerForSnapshot() const noexcept { return pluginPickerView.get(); }
    void toggleProjectPickerForSnapshot() { toggleProjectPicker(); }
    juce::Component* projectPickerForSnapshot() const noexcept { return projectPickerView.get(); }
    void showDesktopForSnapshot (bool extraPanels);
    // View › Reset layout: the default window layout, then the layout style's own panels (applyStyleDefaultPanels)
    void resetLayoutForStyle();
    void startNewProjectForSnapshot (Song song) { startNewProject (std::move (song), {}); } // (round 190oj: File › New's path)
    void runStartTask (int task); // round 190zg-A (C-startPage 379581): FL's task starters, 0..3 (MainOnboarding.cpp)
    void chooseSongToRemix();     // (its Remix a song: Browse...)
    bool pickerHiddenIn (layoutstyle::Style style) const; // round 190zg-A (c9b8d2): FL's Picker panel only in the Pattern layout
    // The Clip-launch workflow's layout (round 181a): the clip grid beside the Playlist, or flipped. Nothing exists until
    // it is first turned on. Moves panels only; the project does not change, except that it gets an (empty) grid.
    void setClipLaunchWorkflow (bool on, bool swapLayout = true) { setLayoutStyle (on ? layoutstyle::Style::clipLaunch : layoutstyle::Style::pattern, swapLayout); }
    void setClipGridView (PlaylistArea::GridView view);
    bool isClipLaunchWorkflow() const noexcept { return layoutStyle == layoutstyle::Style::clipLaunch; }
    // Round 190iv (--toolbarshot190iv): the toolbar's look, its "⋯" menu, the Simple status in a state, a control-bar
    // button by name (hover / pressed / lit shots), the Session button row
    toolbarlayout::Look getToolbarLook() const noexcept { return toolbarLook; }
    juce::PopupMenu makeToolbarMoreMenuForSnapshot() { return makeToolbarMoreMenu(); }
    void setSaveStatusForSnapshot (toolbarlayout::SaveState state);
    juce::Component* toolbarPartForSnapshot (const juce::String& name);
    // Round 190qg (--toolbarshot190qg, --selftest): the toolbar's overflow ("»": what the window has no room for), the
    // check that every item of the shown panels is on the toolbar or in it (an empty string = OK, else one line per
    // problem), the overflow menu, and the Simple / Clip-launch "⋯" menus' lists of what their bars left out
    const std::vector<toolbarlayout::Item>& getToolbarOverflowForSnapshot() const noexcept { return overflowList; }
    juce::String checkToolbarItemsForSnapshot();
    juce::PopupMenu makeToolbarOverflowMenuForSnapshot() { return makeToolbarOverflowMenu(); }
    juce::Component& overflowButtonForSnapshot() noexcept { return overflowButton; }
    // round 190ld (--details190ldshot): FL's Count-in / Wait for input right-click menus, the Simple Cycle switch
    juce::PopupMenu countInMenuForSnapshot() { return makeCountInMenu(); }
    juce::PopupMenu waitInputMenuForSnapshot() { return makeWaitInputMenu(); }
    void toggleCycleForSnapshot() { toggleCycle(); }
    void updateUndoRedoEnabled(); // round 190kn: the Simple top bar greys Undo / Redo with nothing to undo / redo
    // round 190jj: one timer tick of the transport's shown states (Play / Pause, Stop, Record, the time, the Simple
    // capsule's lock, the master meter), for shots and tests with an offline engine
    void transportTickForSnapshot();
    double simpleRecordStartForCheck() const noexcept { return simpleRecordStart; }
    void stopForCheck() { stopAndRewind(); }
    void setSessionButtonRowShown (bool shown);
    // Round 190ef: the reference's MIDI Map Mode / Key Map Mode (ui/MapMode.h; Ctrl+M / Ctrl+K and the MIDI / Key
    // switches), in the Clip-launch layout only (elsewhere it stays off).
    void setMapMode (remotemap::Mode mode);
    remotemap::Mode getMapMode() const noexcept { return mapOverlay != nullptr ? mapOverlay->getMode() : remotemap::Mode::off; }
    mapmode::Overlay* mapOverlayForSnapshot() noexcept { return mapOverlay.get(); }
    mapmode::MappingBrowser* mappingBrowserForSnapshot() noexcept { return mappingBrowser.get(); }
    void fireRemote (const remotemap::Fire& fire); // a mapping acts (MIDI from the engine, keys from keyPressed)
    // View › Layout style (round 184a: Pattern, Clip-launch or Simple workflow; core/LayoutStyle.h). Moves panels only;
    // each style keeps its own workspace layout. The Simple workflow's parts are made when it is first chosen.
    void setLayoutStyle (layoutstyle::Style style, bool swapLayout = true);
    void setSimpleLargeControls (bool on); // round 190jc: View › Large controls (touch size), Simple layout
    // round 190pm (research190oe P23): Touch mode (ui/TouchInput.h) and its suggestion card
    void setTouchMode (bool on);
    void suggestTouchMode();
    juce::Component* touchSuggestionForSnapshot() const noexcept { return touchSuggestion.get(); }
    layoutstyle::Style getLayoutStyle() const noexcept { return layoutStyle; }
    SimpleWorkflow* getSimpleWorkflowForSnapshot() noexcept { return simpleWorkflow.get(); } // --simpleshot
    // round 190fc (B1): how many Simple workflow objects were still alive when the last MainComponent's destructor body
    // ended (must be 0: what is left is destroyed after the Workspace, which its Host still reaches); -1: none ended yet
    static inline int simpleWorkflowAliveAfterTeardown = -1;
    // The Clip-launch workflow's detail view (round 183a), made with the grid; nullptr until then.
    DetailView* getDetailViewForSnapshot() const noexcept { return detailView.get(); }
    bool runActionForSnapshot (const std::string& id) { return runAction (id); }
    // (round 192e, issue #296) the held full hint: the control the pointer would be on, whether a key is still down, one
    // look of the timer, and the bubble's text now ("" when none shows)
    std::function<ui::Hint()> hoveredHintForCheck;
    std::function<bool (int)> keyDownForCheck;
    void updateHeldHint();
    juce::String heldHintForCheck() const;
    // round 190vt (QW-F2): FL's Patterns › Select in playlist (`zoom`: Shift held); the Patterns menu as built (--round190vttest)
    int selectPatternsInPlaylist (const std::vector<int>& patterns, bool zoom);
    juce::PopupMenu patternMenuForSnapshot (std::vector<int> picked = {}) { return makePatternMenu (std::move (picked)); }
    // Tests (round 190sj): sees every action before it runs; false = taken as run without running it (the F1 sheet check
    // presses keys that would open file choosers and dialogs)
    static std::function<bool (const std::string&)> actionFilterForCheck;
    static std::function<void (const juce::KeyPress&)> keySeenForCheck; // (tests: every key MainComponent::keyPressed gets)
    static std::function<void()> exitForCheck; // (round 190uk: file.exit calls it instead of quitting)
    keys::KeyMap& keyMapForOsKeys() noexcept { return keyMap; } // (round 190uk: macOS's key monitor asks for the user's keys)
    // issue #533 (round 191j): whether an open menu hands this key on to run (JUCE fix 471's hook; core/InputExtras.h)
    bool menuKeyLeaves (const juce::KeyPress& key) const;
    static inline std::vector<MainComponent*> menuShortcutOwners; // (the live windows; the newest one's key map answers the hook)
    // round 190mz (--undoshot190mz): Settings › General › "Alternate undo mode"
    bool getAlternateUndo() const noexcept { return alternateUndo; }
    void setAlternateUndoForSnapshot (bool on) noexcept { alternateUndo = on; }
    void updateLookFieldsForSnapshot() { updateLookFields(); } // (round 190lx) // (round 190jn: Q, the hot-swap key; round 190jz: --issueshot190jz)
    juce::Component* getClipGridForSnapshot() const noexcept { return clipGridView.get(); } // --gridshot (round 190bv)
    // round 190ch (LYNX's own): the project's Lyrics / Notes panel — docked on the right of the Playlist in every layout,
    // or in its own window — and the Reference match window
    void toggleLyrics();
    void showLyrics (bool floating);
    void hideLyrics();
    bool isLyricsShowing() const;
    void showReferenceMatch (const juce::File& reference = {}); // (round 190zc-W: `reference` measured at once)
    LyricsPanel* getLyricsPanelForSnapshot(); // (docked, made if needed)
    void commitSongNotes(); // what is being typed in the Lyrics / Notes panels reaches the project now (before a save)
    // round 190tj (issue #358, LYNX's own; REAPER SWS's Notes): the Notes window — project, track, insert, marker and clip
    // notes — docked on the right of the Playlist (the place Lyrics uses) or in its own window
    void toggleNotes();
    void showNotes (bool floating);
    void hideNotes();
    bool isNotesShowing() const;
    NotesPanel* getNotesPanel(); // the shown one (docked or floating), else nullptr
    NotesPanel* getNotesPanelForSnapshot(); // (docked, made if needed)
    void openNotesFor (int kind, int index); // the menus' "Notes...": itemnotes::Kind, the item
    // Round 190mr (DF-141, owner F3): the window layout goes into the project file with every save (view only: not part
    // of the Song), and a project that has one opens with it (Settings › General › "Load the window layout saved with a
    // project")
    ProjectFile::WindowLayout currentWindowLayout() const;
    void reopenProjectWindows (const std::vector<juce::String>& keys); // (round 190oa, DF-130)
    void applyProjectWindowLayout (const ProjectFile::WindowLayout& layout);
    bool layoutInSaves = false; // (--details190mrshot: the off-screen window keeps its layout in saves too)
    void warnIfProjectTooBig (const juce::File& file, std::int64_t bytes = -1); // round 190mr (DF-147); bytes -1: read the file's size
    // round 190mr (DF-34): something dragged inside LYNX over a window button shows that window in front (FL's toolbar)
    void revealPanelUnderDrag();
    int dragRevealPanel = -1;
    // round 190mr (DF-49): FL's Extended Hint Panel (View › Toolbars › Hint bar; ui/ExtendedHintPanel.h), off by default;
    // its place is kept as an offset from the desktop's lower left (−1: FL's corner)
    std::unique_ptr<juce::Component> extendedHint;
    juce::Point<int> extendedHintOffset { -1, -1 };
    bool showExtendedHintAfterLoad = false;
    void showExtendedHint (bool on);
    void placeExtendedHint();
    juce::PopupMenu getKeyMenuForSnapshot() { return makeKeyMenu(); } // --simpleshot (round 184a S11)
    // --uiperf (round 173f): the default layout with these panels shown too (the reporter's Channel Rack + Mixer)
    void showPanelsForSnapshot (std::initializer_list<workspace::Panel> panels);
    void openQuickAddForTest() { showQuickAdd(); } // --windowtest
    Workspace& workspaceForTest() { return workspace; } // --plugwintest dock mode (issue #116)
    void showActionSearchForCheck (bool pinPick = false) { showActionSearch (pinPick); } // (round 190ur: #387 check; 190vm: #413)
    juce::Component* actionSearchForCheck() const { return actionSearch.get(); } // (null: the palette is closed)
    // Issue #541 (round 191ab): LYNX left the front (appLeftFront, ui/WindowOwner.h): its own transient popups close, as its
    // menus do (JUCE fix 610): the Search palette, the Plugin / Project pickers, call-out boxes (colour pickers, the
    // metronome's volume, the tuner...), the quick tip and the value read-out. Detached windows and plugin windows stay. The
    // timer runs it once each time LYNX leaves the front; returns how many it closed (the self-test reads it).
    int closeTransientPopupsForAppChange();
    const keys::KeyMap& getKeyMapForSnapshot() const { return keyMap; }
    keys::KeyMap& keyMapForCheck() { return keyMap; } // (round 190sj: a remap, as Manage shortcuts makes one)
    juce::Component* setupOverlayForTest() const { return setupOverlay.get(); }
    // --- round 190np: first-run onboarding (core/Onboarding.h, ui/Onboarding.h, ui/MainOnboarding.cpp) ---------------------
    // The welcome card ("Where are you coming from?"): at the first start of a fresh profile, and from Help › Welcome...
    // in every layout. `firstRun`: the background plugin scan starts and the answer is what setup-done.txt records.
    // reask (round 191u c5): the card asked once more of a profile set up before it existed ("Keep my setup" first); the
    // start page follows any answer when it is on
    void showWelcomeCard (bool firstRun, bool reask = false);
    // Issue #252 (round 190oq, LYNX extra; core/StartPage.h): the start page over the window — recent projects and
    // templates; at start-up when switched on (never over the welcome card), and File › Start page... at any time.
    void showStartPage();
    bool isStartPageShowing() const; // (issue #449, round 190xm: the Start page action closes it when it is up)
    void closeStartPage();
    // issue #433 (round 190vu): what openStartupProject did at this start ("default project", "last project", "last project
    // gone", "default template", "template missing", "template unreadable", "safe start: the default project"; for checks)
    const juce::String& startupOutcomeForCheck() const noexcept { return startupOutcome; }
    void addRecentForCheck (const juce::File& file) { recent.addFile (file); } // (round 190vu: a last project that is gone)
    // A choice (Choice::none = Skip / × / Esc): its layout through the runtime switch (as View › Layout style), its starter,
    // then the "Next: 3 things" card. Skip changes nothing (the Pattern layout).
    void applyWelcomeChoice (onboarding::Choice choice);
    // Round 191u (item c1): Help › Work like ▸ and the Try it of the "Three ways to work" entry. The choice's layout and its
    // plugin-window default (onboarding::detachFor), remembered as the welcome card's answer; never a starter, a tour or the
    // Next-3 card (the project stays as it is). A hint says what changed.
    void applyWorkLike (onboarding::Choice choice);
    juce::PopupMenu workLikeMenu();
    // Round 191u (item d1): FL's "Detach all new plugins" (Settings › General), set and saved as the Settings page does
    void setDetachNewPlugins (bool on);
    // Round 191u (item b3): the "What's new" notice, once per version; `running` / `lastSeen` override the app's version and
    // the profile's whats-new-shown.txt for checks (empty: the real ones). Returns the feature ids it listed.
    juce::StringArray showWhatsNewForCheck (const juce::String& running, const juce::String& lastSeen) { return whatsNew (running, lastSeen, true); }
    // Round 191u: a FeatureMap entry's Try it (core/FeatureMap.h); false when it has none or it is unknown
    bool runTryIt (const std::string& tryIt);
    // Round 191u (round 2, ui/MainDiscover.cpp): a built-in instrument / effect by its English name, as this layout adds one
    // (a channel, a Simple track; an effect into the selected insert's first empty slot); false: unknown or not added
    bool addBuiltinPlugin (const std::string& english, bool instrument);
    void addInstrumentFromPalette (ChannelDef c);
    bool addEffectFromPalette (EffectSlot fx, const juce::String& name);
    // Help › What LYNX can do...: the Tools guide on its "LYNX's own" group
    void showWhatLynxCanDo();
    // Help › What's new in this version... (and the notice's button): the "New in <version>" card, the entries newer than
    // `lastSeen` ("" = this version's); overrides for checks. Returns the card (in its tool window).
    juce::Component* showWhatsNewCard (const juce::String& runningOverride = {}, const juce::String& lastSeenOverride = {});
    // the Tools guide's openers ("panel:", "action:", "window:"), also a Try it's
    void openGuideTarget (const std::string& what);
    void showGettingStarted(); // Help › Getting started: the Next-3 card of the remembered choice (or of this layout)
    void hideGettingStarted();
    // Help › First-song tour in every layout (the Simple layout first; round 190rs G-11: from another layout it asks before
    // switching, unless `ask` is false)
    void startFirstSongTourAnywhere (bool ask = true);
    // --- round 190vg: the Tools guide (core/ToolsGuide.h, ui/ToolsGuide.h, ui/MainToolsGuide.cpp) ------------------------------
    // Help › Tools guide... (every window, tool, instrument and effect with Show me) and Help › Tour of the main windows
    void showToolsGuide();
    void startToolsTour();
    void offerToolsTour(); // once, after the first-run welcome card was answered (not with Skip or the first-song tour)
    toolsguide::Guide& getToolsGuide(); // (made on first use)
    // A confusion signal: shows its tip beside `anchor` unless a tip was shown this session or tips are off
    bool maybeShowTip (onboarding::Tip tip, juce::Component* anchor);
    void closeTip();
    // shots / tests: the cards and hints in an off-screen window (they are only made in the real window otherwise)
    void setOnboardingForSnapshot (bool on);
    onboardui::Next3Card* next3ForSnapshot() const noexcept { return next3Card.get(); }
    onboardui::TipCard* tipForSnapshot() const noexcept { return tipCard.get(); }
    onboardui::EmptyHintCard* emptyHintForSnapshot() const noexcept { return emptyHint.get(); }
    const onboarding::State& onboardingStateForCheck() const noexcept { return onboard; }
    bool welcomeUpdatesForCheck() const noexcept { return welcomeUpdates; } // (rollup 0.1.31 step 2, issue #233)
    onboarding::Context& onboardingContextForCheck() noexcept { return onboardCtx; }
    bool mixerShownForCheck() const { return workspace.isPanelVisible (workspace::Panel::mixer); }
    bool panelShownForCheck (workspace::Panel panel) const { return workspace.isPanelVisible (panel); } // (round 190qp)
    void hidePanelForCheck (workspace::Panel panel) { workspace.hide (panel); refreshPanelButtons(); }
    void showPanelForCheck (workspace::Panel panel) { showPanel (panel); } // (round 191u)
    void updateOnboarding(); // the song or the view changed: the Next-3 ticks and the empty-state hint
    // --demo (ui/DemoMode.cpp): the Remote Control API's ui.* / session.* operations, run on the message thread
    juce::var handleDemoOp (const juce::String& op, const juce::var& args);
    juce::Component* danceStageForTest() const { return danceStage.get(); } // (a DanceStage, ui/DanceView.h)
    void waitForBrowserForSnapshot() { browser.waitForListing (5000); }
    // --no-plugins project.lynx (round 190ap): the next .lynx project opens with its third-party plugins off
    void openNextWithoutPlugins (bool on) { nextOpenWithoutPlugins = on; }
    // round 190zo-D: .lynx opens read their samples behind the progress panel (the app's window; command-line modes and
    // checks open synchronously, unless a check turns this on)
    void setAsyncLynxOpen (bool on) { asyncLynxOpen = on; }
    juce::StringArray getMenuNamesForSnapshot() { return getMenuBarNames(); }
    juce::PopupMenu getMenuForSnapshot (int index) { return getMenuForIndex (index, {}); }
    juce::Component& typingPianoButtonForTest() noexcept { return typingPianoButton; } // (hotfix 0.1.31.2, round 190ra)
    void showShortcutManagerForTest() { showShortcutManager(); } // (round 190ra, #244)
    void setTypingPianoForTest (bool on) { setTypingPiano (on); } // (round 190ra)
    bool typingPianoForCheck() const noexcept { return typingPiano; } // (round 190sj, issue #327)
    liveui::Context getLiveContextForSnapshot() { return liveContext(); } // (rollup 0.1.31 step 3: --rollup031s3shot)
    // issue #232 stage 2 (round 190nz, --tabs2shot190nz): the Window menu and the audio device bar without other windows
    juce::PopupMenu windowMenuForSnapshot() { return windowMenu(); }
    void refreshWindowTitle() { updateTitle(); } // (once the window holds this; issue #566)
    void setProjectNameForSnapshot (const juce::String& name) { projectName = name; updateTitle(); }
    void saveForSnapshot (bool askForFile) { save (askForFile); } // (PR #373: the Save as window without a menu click)
    void showWindowMenuForSnapshot (bool on) { windowMenuShown = on; menuItemsChanged(); resized(); }
    windowaudio::Link* windowAudioForSnapshot() { return windowAudio.get(); }
    juce::Component& windowAudioBarForSnapshot() { return windowAudioBar; }
    // a message from another LYNX SHARE window (ui/LynxWindows.h): activate, the audio device's hand-over, hello / bye
    void windowMessage (const juce::String& verb, int from);
    // Round 190xd: a file another start of LYNX SHARE handed to this window (ui/LynxWindows.h handOff); waits while recording
    void openHandedOffFile (const juce::File& file);
    juce::File pendingHandedOff;
    const juce::File& currentFileForChecks() const noexcept { return currentFile; }
    struct HandOffWait final : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    } handOffWait;
    juce::PopupMenu getPanelMenuForSnapshot (workspace::Panel panel)
    {
        juce::PopupMenu menu;
        addPanelMenuItems (panel, menu);
        return menu;
    }
    juce::PopupMenu getFullRecordMenuForSnapshot() { return buildRecordMenu(); } // the record button's whole menu
    juce::PopupMenu getRecordMenuForSnapshot()
    {
        juce::PopupMenu menu;
        addRecordOptions (menu);
        return menu;
    }
    // round 190ih (--details190ihshot): the transport's live states with Record's blink phase fixed, the "Note on" hint
    // of the last live note, the save reminder as it shows after ten minutes
    void transportForSnapshot (bool playing, bool recordLit)
    {
        recordLitForSnapshot = recordLit;
        playButton.setToggleState (playing, juce::dontSendNotification); // (the main timer's part)
        refreshModeButton();
        updateTransportStates (playing);
    }
    juce::String liveNoteHintForSnapshot()
    {
        updateLiveNoteHint();
        const auto posted = ui::postedHint();
        return posted ? posted->text : juce::String();
    }
    juce::String saveReminderForSnapshot()
    {
        autosaveMinutes = 0;
        saveReminderTicks = 30 * 60 * 10 - 1;
        updateSaveReminder();
        saveButton.setToggleState (true, juce::dontSendNotification); // (the blink's lit phase)
        const auto posted = ui::postedHint();
        return posted ? posted->text : juce::String();
    }
    void setHintForSnapshot (const ui::Hint& hint, bool live = false)
    {
        hintsFrozen = true; // the timer would replace it with the hint under the (off-screen) mouse
        hintBar.setHint (hint, live);
    }
    juce::Rectangle<int> getToolbarBoundsForSnapshot() const { return { 0, 0, getWidth(), toolbarHeight }; }
    void switchSmartDisableForAllForSnapshot() { switchSmartDisableForAll(); } // (round 190ok)
    // every visible control with a quick tip (toolbar and panel title bars), in this component's coordinates
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> getQuickTipsForSnapshot();
    // --snapshot: a toolbar layout (icon size, hidden/reordered groups) without saving it
    void setToolbarLayoutForSnapshot (const toolbarlayout::Layout& layout) { setToolbarLayout (layout, false); }
    const toolbarlayout::Layout& getToolbarLayoutForSnapshot() const noexcept { return toolbarLayout; }
    // --linkshot190gl (round 190gl): the Link toggle, and what the timer refreshes for Link (toggle, position bar, tempo)
    toolbar::LinkToggle& getLinkToggleForSnapshot() noexcept { return linkToggle; }
    void tickLinkForSnapshot()
    {
        linkToggle.update();
        timeDisplay.update();
        tempoDisplay.repaint();
        playButton.setToggleState (engine.getTransport().playing.load() || engine.isLinkWaiting(), juce::dontSendNotification);
    }
    juce::PopupMenu getToolbarMenuForSnapshot() { return makeToolbarMenu(); }
    void setToolbarEditingForSnapshot (bool editing) { setToolbarEditing (editing); }
    int getToolbarAndTrayHeightForSnapshot() const { return toolbarHeight + (toolbarEditor != nullptr ? toolbar::EditOverlay::trayHeight : 0); }
    juce::Rectangle<int> getToolStripAreaForSnapshot (bool playlistStrip);
    void setMetersForSnapshot (double cpu, std::int64_t memory, int polyphony) { perfMeter.setValues (cpu, memory, polyphony); }
    // round 190kn (--details190knshot): the toolbar's output display, CPU panel and hint bar
    toolbar::OutputMonitor& getOutputForSnapshot() noexcept { return output; }
    toolbar::TimeDisplay& getTimeDisplayForSnapshot() noexcept { return timeDisplay; }        // (round 190so)
    toolbar::SecondaryTime& getSecondaryTimeForSnapshot() noexcept { return secondaryTime; }  // (round 190so)
    bool secondaryInOverflowForSnapshot() const noexcept { return secondaryInOverflow; }     // (round 190so)
    Workspace& getWorkspaceForSnapshot() noexcept { return workspace; }                      // (round 190so)
    juce::Component& getAudioEditorButtonForSnapshot() noexcept { return audioEditorButton; } // (round 190mv, DF-35)
    juce::Component& getMasterPitchForSnapshot() noexcept { return masterPitch; }             // (round 190mv, DF-22)
    void openMasterAudioEditorForSnapshot (bool newOne) { openMasterAudioEditor (newOne); }
    toolbar::PerformanceMeter& getPerfMeterForSnapshot() noexcept { return perfMeter; }
    ui::HintBar& getHintBarForSnapshot() noexcept { return hintBar; }
    // `onManageShortcuts` (issue #234, round 190ns): the sheet's "Manage shortcuts..." link (none when empty)
    // `maxWidth` (round 190zp-a, audit K-scaling d811da): the room the sheet has; 0 = its full 1500 px (four columns)
    static std::unique_ptr<juce::Component> makeHelpContent (const keys::KeyMap* keyMap = nullptr, // nullptr: the defaults
                                                             std::function<void()> onManageShortcuts = {}, int maxWidth = 0);
    static std::unique_ptr<juce::AlertWindow> makeAboutWindow(); // result 1 = OK, 2 = "Support LYNX SHARE"
    // round 190fq: the start-up support note (ui/SupportLynx.h), once per normal start; `quietRun` = test mode / CI
    void startSupportNote (bool quietRun);
    support::StartupNote& supportNoteForSnapshot();
    // Round 190xd (core/LatencyOffer.h): the latency ping offered once per new audio device pair (a card, never the ping)
    void checkLatencyOffer();
    latencynotice::Card* showLatencyNoticeForSnapshot (const juce::String& devices); // (shots and checks: the card alone)
    latencynotice::Card* latencyNoticeCard() const noexcept { return latencyCard.get(); }
    supportnote::Moment supportNoteMoment(); // a dialog / overlay in front, playing, recording
    std::unique_ptr<juce::AlertWindow> makeConfirmDiscardWindow();
    PianoRollComponent& getPianoRollForSnapshot() { return pianoRoll; }
    juce::ComboBox& patternBoxForTest() { return patternBox; } // (round 190ng, issue #218)
    juce::ComboBox& gridBoxForTest() { return gridBox; }
    ChannelRackComponent& getRackForSnapshot() { return rack; }
    juce::PopupMenu rackMenuForSnapshot() { juce::PopupMenu m; addPanelMenuItems (Panel::channelRack, m); return m; } // (round 190mk)
    void scrollRackForSnapshot (int x) { rackViewport.setViewPosition (x, rackViewport.getViewPositionY()); }
    BrowserComponent& getBrowserForSnapshot() { return browser; }
    MixerComponent& getMixerForSnapshot() { return mixer; }
    // the Multilink button's right-click menu (round 190ey: shown by it, and the shot route's)
    juce::PopupMenu getMultilinkMenuForSnapshot();
    PlaylistComponent& getPlaylistForSnapshot() { return playlist; }
    void outputGuardTrippedForCheck() { outputGuardTripped(); } // (issue #468, round 190wm: the notice, for checks and shots)
    void loopGuardTripped(); // issue #468 (round 191m)
    // round 190xw (checks): the Clip-launch view shown / kept with the project, the Playlist panel's title, a Live set's view
    PlaylistArea::GridView shownGridViewForCheck() const noexcept { return shownGridView; }
    int projectGridViewForCheck() const noexcept { return projectGridView; }
    juce::String playlistTitleForCheck() const;
    static int alsSavedViewForCheck (const juce::File& file);
    // round 190sq (issue #251 follow-up): Save / Save as with the dialog's answer given (no dialog), the dialog's title,
    // and the project file now
    void saveForCheck (bool askForFile, const juce::File& answer = {}) { saveChoiceForCheck = answer; save (askForFile); }
    const juce::String& saveDialogTitle() const noexcept { return saveDialogTitleForCheck; }
    const juce::File& currentFileForCheck() const noexcept { return currentFile; }
    // round 190ue (PR #373): the Save as window's checks: its Location for a new project (not the user's Documents), the
    // file dialog's answer once the window is open (its Skip), FL's "ask" switch, Save to new project folder
    void setSaveWindowFolderForCheck (const juce::File& folder) { saveWindowFolderForCheck = folder; }
    void setSaveChoiceForCheck (const juce::File& answer) { saveChoiceForCheck = answer; }
    bool& askSaveWindowForCheck() noexcept { return askSaveWindow; }
    void saveToNewProjectFolderForCheck() { saveToNewProjectFolder(); }
    juce::PopupMenu tempoMenuForSnapshot() { return tempoDisplay.buildMenu(); } // (round 190mp, DF-16)
    // round 190mr (--details190mrshot): the Extended Hint Panel, saves that keep the layout, the undo key, the drag reveal
    void showExtendedHintForSnapshot (bool on) { showExtendedHint (on); }
    juce::Component* extendedHintForSnapshot() const noexcept { return extendedHint.get(); }
    void keepLayoutInSavesForSnapshot() { layoutInSaves = true; }
    juce::String layoutTextForSnapshot() const { return workspace.getLayoutText(); }
    void undoForSnapshot() { undoRedo (false); }
    void redoForSnapshot() { undoRedo (true); } // (round 190vl: the Master row with undo / redo)
    // round 190vl (#408): the "save changes?" question's ways in, as the toolbar and the File menu run them
    void chooseFileToOpenForCheck() { chooseFileToOpen(); }
    void newProjectForCheck() { newProject (false); }
    // round 192e (src/FullDisk192eCheck.inc): the timer's next tick with the last timed backup `minutes` ago
    void backupTickForCheck (int minutes)
    {
        autosaveMinutes = 2;
        autosaveTicks = 30 * 60 * minutes;
        timerCallback();
        autosaveTicks = 0; // (else its own timer goes on from there)
    }
    bool backupWritingForCheck() const { return autosaveRunning->load(); }
    juce::String savedShownForCheck(); // (what the toolbar shows of it: the project name's star as a picture, Simple's status)
    juce::Button& openButtonForCheck() { return openButton; }
    juce::Component* discardQuestionForCheck() const { return discardQuestion.getComponent(); }
    // round 191s: a recording the system refused (the notice the engine sends), the folder recordings go to now
    bool explainRecordingFailureForCheck (const AudioEngine::RecordingNotice& notice) { return explainRecordingFailure (notice); }
    juce::File recordingFolderForCheck() const { return recordingFolderFor (currentFile); }
    void setRecordingFolderOverrideForCheck (const juce::File& folder) { recordingFolderOverride = folder; }
    // issue #479 (round 190yr): why turning the Swing knob changes nothing in this song ("" when it does, or no notes)
    static juce::String swingSilentReason (const Song& song);
    juce::Component& panelButtonForSnapshot (workspace::Panel p) { return panelButtons[(std::size_t) p]; }
    juce::Component& getRackViewportForSnapshot() { return rackViewport; }
    std::unique_ptr<juce::Component> makeQuickAddForSnapshot();
    PatternPicker& getPickerForSnapshot() { return picker; }
    void selectMixerTrackForSnapshot (int track, int slot = -1)
    {
        mixer.selectTrack (track);
        if (slot >= 0)
            mixer.selectSlot (slot);
    }

private:
    using Panel = workspace::Panel;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void showAudioSettings();
    void showImportReport();
    void importFlp (const juce::File& file);
    void flpImported (const juce::File& file); // after the import: title, recent files, missing files
    void openLynxProject (const juce::File& file, bool withoutPlugins = false);
    // round 190zo-D: the open once the song is read (and, behind the panel, its samples): into the engine, then the rest
    void finishLynxOpen (const juce::File& file, Song song, bool withoutPlugins, const juce::String& savedBy,
                         const ProjectFile::WindowLayout& layout);
    // round 190ap: "Open without third-party plugins" (File menu; --no-plugins on the command line): the project opens
    // with every hosted plugin switched off, its settings kept; the panel switches them back on
    void chooseFileToOpenWithoutPlugins();
    void chooseFileToOpenInNewWindow();
    void showPluginsOff();
    // The "Missing files" window (ui/MissingFilesDialog.h) for the current project; `afterOpening`: shown by opening a
    // project (only when something is missing; the FL import report follows it), else from the menu (always).
    void showMissingFiles (bool afterOpening);
    void openSettings (int page); // ui/SettingsDialog.h SettingsPage: 0 Project, 1 Info, 2 Files, 3 General, 4 Audio, 5 MIDI
    SettingsHooks settingsHooks(); // (round 190on: openSettings' hooks, the command palette's too)
    int lastSettingsPage = 3; // the page openSettings showed last (SettingsPage::general at first): Ctrl+, opens it (issue #181)
    void showPluginManager();
    void showShortcutManager (const std::string& changeAction = {}); // (#351, round 190sr: the palette's Change shortcut...)
    // #228 (round 190nq): "?". `pinPick` (issue #413, round 190vm: Customize › Pinned actions › Add...): picking a row pins
    // its action (and leaves it pinned) instead of running it
    void showActionSearch (bool pinPick = false);
    std::vector<PaletteItem> commandPaletteItems(); // round 190on (P2): what the command palette lists
    void addContextMenusToPalette (std::vector<PaletteItem>& items); // round 190zg-b (K-a11yKeyboard 8571de)
    void nameContextPluginRows (std::vector<PaletteItem>& items, std::size_t from, const juce::String& base, const juce::String& subject); // (round 191u)
    // round 191u (round 2, item a1): the plugin / guide / layout rows (built on the palette's first open, kept while the
    // stamp holds: layout, plugin count, language), Help's rows tagged as help, other apps' words on every row
    void addDiscoverPaletteItems (std::vector<PaletteItem>& items);
    // round 191u (round 2, item b1): the start page's "Did you know" strip (ui/MainDiscover.cpp), and core/FeatureMap.h's
    // bit for the layout in use
    void addStartPageSuggestions (startpageui::Host& host);
    unsigned featureLayoutBit() const;
public:
    // round 191u (round 3, items c4 and f1; ui/MainDiscover.cpp): "Coming from Ableton Live?" and the "Did you know" tips.
    // noteLiveSignal: an .als opened (strong: at once) or a free Live key (the second in a session); noteTipSignal: one of
    // core/FeatureMap.h tipTriggers' signals. A tip that may not show yet (10 minutes, playing) waits for tipTick().
    void noteLiveSignal (bool strong);
    bool maybeSuggestLayout();
    void noteTipSignal (const std::string& signal);
    bool maybeShowTip (const std::string& featureId);
    void tipTick();
    bool tipsBusy() const;
    int liveKeyPresses = 0;
    std::map<std::string, int> tipSignalCounts;
    bool didYouKnowShown = false;
    std::string pendingTip;
    double tipSessionStartMs = juce::Time::getMillisecondCounterHiRes();
    std::int64_t todayOverrideForCheck = -1; // (checks: the day number used instead of today's)
    double secondsSinceStartOverrideForCheck = -1.0;
private:
    std::vector<PaletteItem> discoverPaletteCache;
    juce::String discoverPaletteStamp;
    double lastPaletteOpenMs = 0.0;                 // (how long the last open took: --snapshot)
    bool indexingMenusForPalette = false;           // (getMenuForIndex leaves the Add menu's generator tree out meanwhile)
public:
    ActionSearchOverlay* actionSearchForSnapshot() const { return actionSearch.get(); }
    double paletteOpenMsForSnapshot() const noexcept { return lastPaletteOpenMs; }
    juce::Component& paletteButtonForSnapshot() noexcept { return paletteButton; }
    // round 191u (a1, checks): "field" (the "Search ( ? )" field shown), "icon" (the magnifier alone) or "" (hidden)
    juce::String paletteFieldForCheck() const { return ! paletteButton.isVisible() ? juce::String() : paletteFieldLook ? "field" : "icon"; }
    // round 191u (c3, checks): the layout switch's text when shown ("" hidden), and its menu
    juce::String layoutSwitchForCheck() const;
    juce::PopupMenu layoutSwitchMenuForCheck() { return layoutSwitchMenu(); }
    juce::Rectangle<int> layoutSwitchBoundsForCheck() const { return layoutSwitchButton.getBounds(); }
    void closeActionSearchForSnapshot() { actionSearch = nullptr; } // (the box goes at once, not on the next message)
private:
    std::unique_ptr<ActionSearchOverlay> actionSearch;
    juce::String lastPaletteQuery; // round 190zc-W (C-palette acc5ed): the query the palette had when it closed
    bool previewInTimeChosen = false; // round 190zc-W (a8a9ad): ui-options.txt has the Browser's "Preview in time"
    int scansSeen = 0; // background plugin scans already announced in the hint bar
    int pluginCrashesSeen = 0; // hosted plugins that crashed (engine/PluginHost.h) and were already announced
    int editorCrashesSeen = 0; // faults in plugin editor windows (ui/PluginWindow.h, issue #32) already announced
    int stateKeptSeen = 0;     // round 192a: plugins whose save gave nothing (engine/PluginSandbox.h)
    int stateNoticesSeen = 0;  // round 191p: plugins whose settings could not be read in time (engine/PluginSandbox.h)
    juce::StringArray capturePluginStatesForSave();
    void tellStatesNotSaved (const juce::StringArray& plugins, std::function<void()> afterSaved);
    int sandboxDeathsSeen = 0; // separate-process plugins that died (engine/PluginSandbox.h, round 176a) already announced
    void announceEditorCrash (const juce::String& plugin);
    void announceSeparateProcessCrash (const juce::String& plugin, bool crashed, bool bits32, const juce::StringArray& withIt = {}, int instances = 1);
    void reloadCrashedPlugins (const juce::String& plugin); // round 190ao: a crash prompt's "Reload"
    bool bringBackCutOffPlugins (int deaths);               // round 192a
public:
    static ui::Notice broughtBackNotice (const juce::String& plugins); // (its notice; and for --stabilityshot)
private:
    void showHelp();
    void closeUnfocusedWindows();
    void closeHelp();
    juce::Component::SafePointer<juce::DialogWindow> helpWindow; // the shortcut sheet (F1 toggles it)

    // transport
    void playStop();     // Space: play, or stop and go back to where playback started
    void playPause();    // Ctrl+Space: pause / resume where it is
    void playFromStart(); // Shift+Space (FL): play; while playing, stop at the start of the time selection / song / pattern
    void moveToStart();  // Home (FL, issue #195): the playback marker to the start of the song or pattern
    void stopAndRewind (bool toStart = false); // toStart: the very start, ignoring "Remember seek time"
    void showStopMenu(); // right-click on Stop: "remember seek time", panic // the Stop button
    double playStartTicks = 0.0;
    int markerStopsSeen = 0, markerMetronomeSeen = 0; // (issue #304, round 190sv: the command markers' events handled)
    std::uint32_t outputGuardSeen = 0; // (issue #468, round 190wm: the output guard's mutes handled)
    void outputGuardTripped(); // (issue #468: reset the effects, tell the user)
    // FL's seek mark (issue #169, transportedit::stopReturnTarget): where Stop / Space go back to, its mode, the ruler
    // clicks already taken in (EditorGlobals::seekMarkSerial), and whether the transport is paused (Ctrl+Space)
    double returnTicks = -1.0;
    bool returnSongMode = false;
    std::uint32_t seekClicksSeen = 0;
    bool transportPaused = false;
    double positionToStartFrom() const; // the position playback starts from (a seek still on its way counts)
    void notePlayStart (bool resume);
    std::int64_t stopReturn (bool alreadyStopped, bool spaceKey);
    void forgetSeekMark();

    // key map and actions
    bool runAction (const std::string& id);
    keys::Context focusContext() const;
    void loadKeyMap();
    keys::KeyMap keyMap;
    // On by default, as FL 2026 (OptionsTypingKbToPianoAction: Checked = True; measured round 168t2). While it is on, FL
    // too takes the plain letter keys for the piano: P / E / R played notes and K (next channel) did nothing.
    bool typingPiano = true;
    int typingOctave = keys::typingpiano::defaultOctave, typingRoot = 0; // the button's right-click menu, as FL's
    // round 190yl: Live's Computer MIDI Keyboard in the Clip-launch layout (Z / X octave, C / V velocity; core/LiveKeys.h)
    int liveTypingOctave = 0, liveTypingVelocity = livekeys::liveTypingVelocityStart;
    bool liveTypingActive() const noexcept;
    bool typingPianoClipLaunch = false, typingPianoElsewhere = true; // round 190yl: the typing keyboard per layout (Live: off)
    int announcedTransport = -1; // round 190yl (a11y): the transport state last announced (0 stopped, 1 playing, 2 recording)
    int typingVelocity = 100; // round 190yw (LYNX extra "typing.velocityKeys", core/InputExtras.h): C / V step it by 20
    bool captureDot = false; // (round 190zb sub-round a: the Capture MIDI dot on Record)
    int typingLayout = keys::typingpiano::pianoLayout();
    // the typing keyboard's notes launching performance clips (FL: they are MIDI channel 1, see keyPressed): its own
    // offsets and modifier keys (notes 120..127), and the keys held down with the notes they launched
    perf::MidiMapping typingPerformance;
    std::map<int, std::vector<int>> typingLaunches;
    static bool isPlainKey (const keys::Chord& chord) noexcept; // no Ctrl / Alt / Shift
    // what the typing keyboard does with a key (nothing when off): by the key's place on the keyboard, not its letter
    // (QWERTZ, AZERTY, Dvorak... play as a US keyboard does, as FL)
    keys::TypingKey typingKey (const juce::KeyPress& key) const;
    void releaseTypingLaunches (bool all); // the released keys' launches (all: every one)
    int lastCurrentPattern = -1; // ("Select first channel with notes when the pattern changes")
    int lastLinkedChannel = -1;  // (Auto select linked modules, round 187a)
    void setTypingPiano (bool on);
    void toggleTypingPiano(); // the user's toggle (button, menus, Ctrl+T): also says so in the hint bar
    juce::String shortcutText (const char* actionId) const; // "\tF5" for menus ("" when unbound)

    // panels
    void togglePanel (Panel panel);
    void fitChannelRack (bool width); // the Channel Rack pop-up sizes itself to its rows (and steps)
    int fittedChannelCount = -1;
    void showPanel (Panel panel);
    void refreshPanelButtons();
    void applyStyleDefaultPanels (layoutstyle::Style style); // (round 190oj)
    void showWindowsTip(); // the first starts name the window buttons in the hint bar (round 168t)
    void saveLayoutAs();
    juce::PopupMenu layoutsMenu();

    // patterns
    void selectPattern (int index);
    void nextEmptyPattern();
    void appendNewPattern(); // (round 190zp-c: the "New pattern" commands other than the toolbar's "+")
    void insertPatternHere();
    void deleteCurrentPattern();
    void splitPatternByChannelNow();
    void hidePanelForTrackOnly(); // round 190iu: Track-only mode (core/TrackOnly.h)
public:
    void applyRoutingCables();    // round 190sw (issue #292): the cables' gutter in or out
    // Issue #322 (round 190sw, core/MacMenuBar.h): the menus in macOS's system menu bar and / or the window's row, as
    // Settings › General › "Menu bar (macOS)" says; applyMacMenu after a change. For the checks: the model the system bar
    // shows, whether the window's row is hidden, the key press a shortcut text stands for.
    void applyMacMenu (bool install = true); // (false: the window's row only, the system bar left as it is)
    MacMenuModel& macMenuForCheck() noexcept { return *macMenu; }
    bool menuRowHiddenForCheck() const noexcept { return menuRowHidden; }
    juce::Component& menuBarForCheck() noexcept { return menuBar; }
    std::optional<juce::KeyPress> keyForShortcutText (const juce::String& text);
    // (Linux / Windows checks and pictures: the window as a Mac shows it with the menus in its menu bar)
    void forceMenuRowHiddenForCheck (bool hidden)
    {
        menuRowHidden = hidden;
        menuBar.setVisible (! hidden);
        resized();
        repaint();
    }
    RoutingCablesView& routingCablesForCheck() noexcept { return routingCables; } // (round 190sw, issue #292)
    PlaylistArea& playlistAreaForCheck() noexcept { return playlistArea; }
private:
    std::unique_ptr<MacMenuModel> macMenu;
    juce::PopupMenu appleMenuItems; // About and Settings in the Mac application menu
    bool menuRowHidden = false;
    bool menusReady = false; // (the constructor has ended: the menus can be built for macOS's menu bar)
    std::map<juce::String, keys::Chord> chordOfShortcutText; // (keyForShortcutText; cleared when the key map changes)
    void showAboutWindow();
    void clonePatternNow();
    void movePatternNow (int delta);

    // workflow P2 windows and menus
    void showQuickAdd();
    void addPanelMenuItems (Panel panel, juce::PopupMenu& menu); // a window's own items in its title-bar menu
    void showHistory();
    void addRecordOptions (juce::PopupMenu& menu); // count-in, wait, overdub/replace, quantise, song clip
    void addRecordQuantizeItems (juce::PopupMenu& menu); // FL's Quantize items: start, end, duration, step sequencer
    void updateRecordQuantise(); // record quantise follows the global grid
    bool recordQuantiseOn = true;
    void showRenamePattern (int index, const juce::String& title = {});

    // user settings (UI options)
    juce::File uiSettingsFile() const;
    void loadUiSettings();
    void saveUiSettings();
    bool persistent = true;
    // round 190zx (190zp's monkey gate: a 2.1 s UI stall in setLayoutStyle): the three styles' workspace layout texts.
    // A switch keeps the old style's text here and writes its file on safewrite's writer thread; the other styles' files
    // are read once on a background thread (prefetchStyleLayouts, started with the first switch call), so a switch reads
    // no file on the message thread unless that read has not finished yet. An entry with no value = not read yet; an
    // empty string = the style has no saved layout.
    struct StyleLayoutTexts
    {
        std::mutex lock;
        std::array<std::optional<juce::String>, 3> text;
        bool started = false; // (message thread only)
    };
    std::shared_ptr<StyleLayoutTexts> styleLayoutTexts = std::make_shared<StyleLayoutTexts>();
    void prefetchStyleLayouts();
    juce::String styleLayoutText (layoutstyle::Style style); // the saved text ("" = none); reads the file only on a miss
    // (round 190zo-D: setAsyncLynxOpen; LYNX_SYNC_OPEN=1 in the environment: the open as before, for A/B measurements)
    bool asyncLynxOpen = persistent && juce::SystemStats::getEnvironmentVariable ("LYNX_SYNC_OPEN", {}).isEmpty();
    bool nextOpenWithoutPlugins = false; // --no-plugins (round 190ap)
    bool shownPluginsOff = false;        // what the title says now
    StartupOptions startup; // splash screen and start-up sound (read by Main.cpp before this window exists)

    // menu bar
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int index, const juce::String& name) override;
    // round 190tr (#300): the bar's menu as LYNX builds it (getMenuForIndex applies the user's edits, Customize › Menus),
    // its id ("File", ... "Help", "Window"), and any menu Customize › Menus lists, built as it would open now
    juce::PopupMenu buildBarMenu (int index, const juce::String& name);
    std::string barMenuId (int index) const;
    // round 190xw (B8, UX-simpleTimeline-A19 / K-layoutClipLaunch): the Simple and Clip-launch layouts have no PATTERNS
    // menu (FL's pattern model; Live and BandLab have none). The bar's index of a menu → its index in the Pattern layout's
    // order (File Edit Add Patterns View Options Tools [Window] Help). The palette and Customize › Menus still list it.
    bool patternsMenuHidden() const noexcept { return layoutStyle != layoutstyle::Style::pattern && ! indexingMenusForPalette; }
    int fullBarIndex (int barIndex) const noexcept { return patternsMenuHidden() && barIndex >= 3 ? barIndex + 1 : barIndex; }
    juce::PopupMenu menuForCustomize (const std::string& id);
    void menuItemSelected (int, int) override {}
    void rememberRecent (const juce::File& file);
    // round 190zu-C: recentes.txt written on a worker (the newest text; the destructor waits for it)
    struct RecentWriter
    {
        std::mutex mutex;
        juce::String pending;
        bool running = false;
        juce::WaitableEvent idle { true };
    };
    std::shared_ptr<RecentWriter> recentWriter = std::make_shared<RecentWriter>();
    juce::String recentWritten;
    void writeRecentInBackground (const juce::String& text);
    void forgetRecent (const juce::File& file); // round 190yl: off File › Open recent's list (the start page's row menu)
    void locateRecent (const juce::File& file); // round 190yl: a moved project: off the list, then File › Open from its old folder
    // `picked`: the patterns picked in the Playlist picker when the menu opens from there (FL renders all of them)
    juce::PopupMenu makePatternMenu (std::vector<int> picked = {});
    juce::PopupMenu playlistTrackExportMenu (bool groups); // File › Export / Playlist Tools: the three starts (round 168e)
    // Tools › Last tweaked / Next to last tweaked (REA round 143): the parameter menu of a recently moved control
    juce::PopupMenu makeLastTweakedMenu (int which);
    // the last tweaked control's own items (automation, remote control, value): its menu, and FL's left column of the
    // Multilink button's menu while multilink is off (round 190ey)
    void addLastTweakedItems (juce::PopupMenu& menu, const AutomationTarget& target);
    // File › Import › MIDI file... (REA round 143)
    void importMidiFile();
    void importAudioFile(); // issue #366 (round 190tp, LYNX extra): File › Import › Audio file...
    void importMidiFileWithWindow (const juce::File& file);
    // round 190pe (P11, LYNX extra): File › Import › Tracks from another project (ui/TrackImportDialog.h, core/TrackImport.h)
    void importTracksFromProject();
    void importTracksFrom (const juce::File& file);
    void importMidiFile (const juce::File& file, const MidiFileIo::ImportOptions& options);
    static float& lastTweakedClipboard();
    void setTweakedValue (const AutomationTarget& target, float value);
    // (round 190xd, UBSan selftest: declared before menuBar, whose constructor already asks getMenuBarNames for it)
    bool windowMenuShown = false;
    juce::MenuBarComponent menuBar { this };
    juce::RecentlyOpenedFilesList recent;
    // The main toolbar is two rows high, laid out the way FL Studio arranges its panels (docs/WORKFLOW_FL.md,
    // section 5.1): the menu with the hint bar under it, transport (with the time display and the song
    // position slider), master volume and pitch, recording options, global snap and pattern selector, window
    // and file shortcuts, then CPU / memory / polyphony and the output monitor on the right. Panels drop
    // out by priority when the window is narrow; the hint bar takes the room that is left.
    // The user can hide and reorder the groups, pick the icon size and the UI scale (right-click on the
    // toolbar, or Options > Toolbar; core/ToolbarLayout.h). Row height follows the icon size.
    toolbarlayout::Layout toolbarLayout = toolbarlayout::Layout::makeDefault();
    int rowHeight = toolbarlayout::rowHeight (toolbarlayout::IconSize::medium);
    int toolbarHeight = 2 * rowHeight + 12;
    toolbarlayout::IconSize appliedIconSize = toolbarlayout::IconSize::medium;
    bool compactRecord = false;
    bool fileWide = true; // round 190nk: the File panel shows its fourth column (the audio-editor button)
    bool narrowSnap = false; // round 170e5, 1280 px: the "+" new-pattern button takes the pattern icon's place
    juce::Rectangle<int> modeArea; // the Pattern / Song switch (painted as one control) // a narrow window: four recording switches per row (round 170e3)
    void applyIconSizing (toolbarlayout::IconSize size);
    void setToolbarLayout (const toolbarlayout::Layout& layout, bool save = true);
    // round 190zg-c (K-scaling 599de9): the one-time Interface size hint for a 4K or a small screen (ui/ScaleHint190zg.inc);
    // `force`: shown whatever was shown before and in any mode (checks)
    void offerInterfaceSize (bool force = false);
    // Settings › Link › Show Link Toggle (round 190gl): shows / hides the toolbar's Link toggle (from then on by hand)
    void showLinkToggle (bool on);
    double shownLinkTempo = 0.0; // (round 190gl) the Link tempo the tempo display last drew
    linksync::AloneWatch linkAlone; // (round 190yw) Link on, no other peer seen: the hint bar says where to look, once
    juce::PopupMenu makeToolbarMenu();
    void showToolbarMenu();
    void showCustomizeToolbar();
    // The toolbar's edit mode (drag panels to move, add or remove them; toolbar::EditOverlay)
    void setToolbarEditing (bool editing);
    void undoRedo (bool redo); // with "Undone: ..." and the undo level in the hint bar
    // FL's Edit › Undo (Ctrl+Z, round 167k): undoes the last step, or redoes one when something is undone (FL's
    // FUN_010173a0: history position 0 → 1, else position − 1); with "Alternate undo mode" a plain multi-level undo
    void flUndo();
    // FL's Edit › Undo backwards (Ctrl+Alt+Z): one more step back; with "Alternate undo mode" the two shortcuts swap, so
    // it undoes, or redoes when something is undone (round 190b, issue #140; core/UndoKeys.h)
    void flUndoBackwards();
    void runUndoStep (undokeys::Step step);
    bool alternateUndo = undokeys::alternateModeDefault; // Settings › General › "Alternate undo mode" (FL 2026's default: on; round 190mz)
    // FL's Playlist menu › Picker panel › Enable (issue #175; on by default, kept with the UI settings)
    bool pickerPanelOn = true;
    void setPickerPanelOn (bool on);
    std::unique_ptr<toolbar::EditOverlay> toolbarEditor;
    std::unique_ptr<juce::Component> pluginPickerView; // FL's Plugin picker (F8), its own window over the screen (rounds 169k, 175b)
    std::unique_ptr<juce::Component> projectPickerView; // FL's Project picker (Ctrl+F8; round 190my)
    // round 184a, S16: the game controller, made only while Settings › MIDI › "Use a game controller" is on (no timer
    // otherwise); the hints overlay while Back is held
    std::unique_ptr<GamepadInput> gamepadInput;
    std::unique_ptr<juce::Component> gamepadHints;
    void updateGamepad();
    void gamepadChanges (const gamepad::Changes& changes, const gamepad::State& state, double seconds);
    int gamepadInsert() const; // the selected track's insert (its track mode's link, else the selected channel's)
    void togglePluginPicker();
    void toggleProjectPicker(); // (round 190my, DF-143)
    std::unique_ptr<juce::Component> setupOverlay; // the first-start / Options > Setup wizard, over everything
    std::unique_ptr<support::StartupNote> supportNote; // round 190fq (made on first use)
    std::unique_ptr<latencynotice::Card> latencyCard;   // round 190xd
    juce::String latencyCheckedPair;                    // (the device pair checkLatencyOffer last decided for)
    void closeLatencyCard();
    void placeLatencyCard();
    void hostSetupOverlayNatively(); // issue #116: in front of the native panels (ui/NativeChild.h)
    toolbar::EditOverlay::Bounds panelBounds {}; // each shown toolbar panel (for the edit mode)
    juce::Rectangle<int> fixedToolbarArea;       // the menu and the hint bar
    void newProject (bool askAlways = false); // File › New: the New project window unless turned off
    void startNewProject (Song song, const juce::File& file, const OfferedPlace& offered = {}); // (`offered`: the first save's folder and name)
    juce::File firstSaveFolder; // round 192b (Discussion #601): chosen in the New project window for this project, not saved yet
    juce::String firstSaveName;  // (typed there; counts only with a folder)
    static Song withClipLaunchStrips (Song song); // round 190oo (CS O-2)
    static bool isLynxNewProject (const Song& song); // round 190ye: File > New's own song, untouched (Clip-launch: Live's default set)
    void saveAsTemplate();
    void saveCopyForOlder(); // round 190hq (B20): File › "Save a copy for an older LYNX..."
    void chooseFileToOpen();
    void chooseFileToOpenNow();
    // `afterSaved`: runs once the project is on disk, also when a "Save as" dialog had to ask first (never after a
    // cancelled dialog or a failed save).
    void save (bool askForFile, std::function<void()> afterSaved = {});
public:
    // Round 190sp (0.1.33 perf, QUEUE item 21): a save writes the project on a worker thread, as the timed backup does: the
    // message thread reads the plugins' states and copies the song, then answers again (Patience: 0.6 s on a fast disk, 1.4 s
    // on a hard disk before). The project counts as saved from that copy on (an edit made while the file is written marks it
    // modified again); a write that fails says so, as before, and marks it modified.
    // Round 192a: what comes while a save is being written (another save, Save as, a new version, another project) waits for
    // its end, and the window goes on meanwhile: a second Ctrl+S froze it for as long as the disk took (8 to 18 s).
    // This waits here for that save, and for all that waited for it: a quit whose windows are gone, --demo's file.save
    // (scripts expect the file on disk) and the checks call it. `outOfSight`: nobody sees a window that could seem hung.
    // False: `limitMs` ran out (-1: none) and the file is still being written.
    bool finishPendingSave (bool outOfSight = false, int limitMs = -1);
    juce::File fileBeingSaved() const { return pendingSave != nullptr ? pendingSave->file : juce::File(); }
    bool isSaveWriting() const noexcept { return pendingSave != nullptr; }
    // the user's last save could not be written, and neither a later one nor a copy for the next start was, nor was "Discard" answered
    bool lastSaveFailed() const noexcept { return saveFailed; }
    // round 192e: what the title's star says. It went out as a save began: on a busy or full disk the project looked saved for
    // seconds before it was, or before the save failed
    bool showsUnsaved() const noexcept { return engine.isModified() || (pendingSave != nullptr && pendingSave->hadChanges); }
private:
    bool saveFailed = false; // (lastSaveFailed)
    struct SaveJob
    {
        juce::File file, backup; // the project's file; the copy of the version it replaces (none: no copy)
        juce::String stem;       // the backups' name (rotated once the copy is good)
        std::function<void()> onSaved; // message thread, after a good write
        bool ok = false, backupOk = false, finished = false;
        juce::String error, backupError; // (backupError: why the copy failed; round 190xu, audit J-saveSafety row 1336)
        std::int64_t bytes = -1; // round 190zu-C: the written file's size, known on the worker (-1: not written)
        bool hadChanges = false; // round 192e: the project had changes when the save began
        juce::File olderCopy;    // round 192b: the copy of a project an older LYNX wrote, made by this save (none: not made)
        juce::String olderError; // (why that copy failed)
        bool rotated = false;    // round 190zu-C: the worker rotated the backups after a good copy
        juce::WaitableEvent written { true }; // (manual reset: it stays signalled once the file is written)
    };
    std::shared_ptr<SaveJob> pendingSave;
    std::int64_t pendingSaveBytes = -1; // round 190zu-C: the size of the file finishSave's onSaved reports (-1: unknown)
    // the copy of the song and the layout go to the worker; `onSaved` runs on the message thread after a good write
    void writeProjectInBackground (const juce::File& file, bool keepReplacedCopy, std::function<void()> onSaved);
    void finishSave (const std::shared_ptr<SaveJob>& job);
    // round 192a: runs `then` once the save being written has ended (whether it went well), after what already waits; at once without one
    void afterPendingSave (std::function<void (bool ok)> then);
    void runAfterPendingSave (bool ok);
    std::deque<std::function<void (bool)>> waitsForSave;
    // the one save that waits (Ctrl+S again, however often): it writes the project as it is when its turn comes
    struct QueuedSave
    {
        bool waits = false, askForFile = false;
        std::vector<std::function<void()>> afterSaved;
    } queuedSave;
    // the one quit or other project that waits (a newer request takes its place, as with the Save changes? question)
    struct WaitingRequest
    {
        std::function<void()> then;
        bool quitting = false, asksAgain = false;
    } waitingRequest;
    // Writes the project to `file` (plugin states, the overwritten copy, the project clock, the recent list; on a worker,
    // round 190sp); with `collectSamples` and the "Always collect and save" setting on, the used files are copied in first.
    void writeProjectFile (const juce::File& file, std::function<void()> afterSaved, bool collectSamples);
    // The regular file dialog for Save as (FL's for a saved project; the Save as window's Skip).
    void chooseSaveFile (std::function<void()> afterSaved);
    // PR #373 (round 190ue): FL's Save as window (ui/SaveProjectDialog.h) and what its Save / Skip do.
    void openSaveProjectDialog (std::function<void()> afterSaved, bool forNewFolder);
    void saveFromWindow (const SaveProjectRequest& request, std::function<void()> afterSaved);
    void exportAudio (int format = -1); // −1: the last export's format(s); 0 WAV, 1 MP3, 2 OGG, 3 FLAC alone
    void exportForOtherApps();          // File › Export › For other apps... (round 184a S9; also the Finish dock's row)
    void exportMidiFile();
    void switchSmartDisableForAll();
    // Round 190ok (owner decision D1): after an .flp import, the stopped load is measured for a few seconds; a project with
    // Smart disable off on most of its effects (as FL saved them) and a heavy stopped load gets the tip that points at
    // the macro above: once in the hint bar (the first time ever), and in the CPU meter's hint while it holds
    struct SmartTipWatch
    {
        bool armed = false;
        double armedAt = 0.0, since = 0.0, loadSum = 0.0;
        int samples = 0;
    } smartTip;
    void smartTipTick();
public:
    juce::String smartDisableNoticeText (int off, int total) const;
    void showSmartDisableTip (int off, int total, bool firstTimeNotice);
private:
    void autoCloseDevice(); // Settings › Audio › "Auto close" (round 190bx), from the timer
    bool deviceClosedByAutoClose = false;
    void confirmPrepareForMidiExport();
    void saveClipboardToBrowser (bool midi);
    juce::PopupMenu makeSwitchAudioClipsMenu (bool selectedOnly);
    void switchAudioClips (bool selectedOnly, bool keepPitch, StretchMethod method, const juce::String& modeName);
    void changeDeclickOfSelectedClips (int mode);
    void prepareForPerformance(); // Tools › Macros (round 165m)
    void refreshToolbar();
    void updateTitle();
    bool shouldReclaimKeyboardFocus(); // the main window is active but nothing in it has the keyboard focus
    void autosave();
    // project safety (REA round 118, FL's backup folder / save new version / project data files interpreted)
    void saveNewVersion();
public:
    // issue #286 (round 190rc): the saved project's folder in the file manager; false (and a hint) when the project has no
    // file yet. `open` false: only says whether it would (tests)
    bool openProjectFolder (bool open = true);
private:
    void revertToLastBackup();
    // round 190ap: the Versions panel (saved versions and backups of this project) and its "Open as a copy"
    void showVersions();
    void openProjectAsCopy (const juce::File& file, const juce::String& name);
    void exportPackage();
    // issue #251 (round 190oq): writes FL's zipped loop package `zip` (the project named after it, its files beside it)
    void writePackage (const juce::File& zip);
    void exportDataFiles();   // FL's File › Export › Project data files... (copies, nothing re-pointed)
    void collectAllAndSave(); // Live's File › Collect All and Save (LYNX extra): the files into the project's folder
    sessionui::Context sessionContext(); // the File › Online session commands (round 168a)
    liveui::Context liveContext();       // the live session's (round 169b)
    void startLiveFromCommandLine();     // --live-host code.txt / --live-join CODE|@code.txt (scripted GUI checks)
    void collectSamples();
    void rotateBackups (const juce::String& stem);
    // round 190zu-C: the same for any thread (a save's worker rotates after its copy: the deletions waited on the disk's
    // journal behind the project's write when they ran on the message thread)
    // `justWritten` (round 192b): the copy it follows, the newest whatever its time says
    static void rotateBackupsIn (const juce::File& folder, const juce::String& stem, int keep, const juce::String& justWritten = {});
public:
    // Round 190xd (audit W6 J-saveSafety): deletes the hidden ".<stem>_temp<hex>.lynx" files a save cut short left in
    // `folder` (stem "" = any project's; safety::isStaleSaveTemp) that are over an hour older than this session's start (not
    // a save that runs now, here or in another LYNX window). On open (beside the project) and in the backup rotation (the backup
    // folder). Returns how many went.
    static int sweepSaveTemps (const juce::File& folder, const juce::String& stem);
private:
    // unused recordings (REA round 134, FL's "Delete unused recorded files" / "Delete unused files and save project")
    void offerToDeleteUnusedRecordings (bool keepsCurrentState, std::function<void()> then);
    void deleteUnusedRecordingsAndSave();
    void showProjectFiles191k(); // round 191k-B (191h D4): File › Project files... (ui/ProjectFilesWindow.h)
    void saveToNewProjectFolder();                    // FL's File › "Save to new project folder..."
    juce::File recordingFolderFor (const juce::File& projectFile) const;
    // Round 191s (Discord, a take Windows did not let LYNX write): a recording, save or export the system refused says why
    // (ui/WriteBlockedDialog.h). True when the explaining dialog was shown; false: the caller shows its short message.
    // "Choose another folder": recordings go to the folder picked (recordingFolderOverride, this session), a save opens
    // Save as, an export the Export window.
    bool explainRecordingFailure (const AudioEngine::RecordingNotice& notice);
    bool explainSaveFailure (const juce::File& file, const juce::String& error);
    juce::File recordingFolderOverride; // (round 191s: none, or the folder "Choose another folder" picked)
    std::vector<std::string> savedSamples;            // samples of the project as it is on disk (when last unmodified)
    bool askUnusedRecordings = true;                  // Settings › General › Backup
    juce::File secondBackupFolder;                    // round 192b: "Also copy backups to" (none: off)
    bool keepOlderCopy = true;                        // round 192b: a copy before the first save over an older LYNX's project
    bool askSaveWindow = true;                        // round 190ue: the Save as window for a new project (Settings › General › Backup)
    void startSession();                              // crash detection: a marker that a clean exit removes
    void checkPreviousSession (juce::Time sessionStart);
    void offerBackupOfAskedClose (const juce::File& backup, const std::optional<juce::String>& stuck); // (round 192a; `stuck`: round 192b, closed because of that plugin, "" = something else)
    // round 190zb_b (audit J-safeStart 3d44a7): the last session crashed after its start finished and left no newer
    // backup: once, a notice offers to open the project again without third-party plugins
    void offerPluginFreeStart();
public:
    // round 190rp (0.1.32 Q4, decision O-2): the plugin whose window was open when the last session ended (Main.cpp's
    // uncleanCause), set before the recovery box shows: the box then names it and opens the backup without third-party
    // plugins by default. Empty: no plugin named ("Open backup" stays the default)
    void setRecoveryPlugin (const juce::String& plugin) { recoveryPlugin = plugin; }
    // round 192a (#556): the copy that session kept when a plugin's window never finished closing; the box says so for that file
    void setRecoveryClosing (const closerescue::Kept& kept) { recoveryClosing = kept; }
    std::string recoveryCandidate (const juce::File& folder, juce::Time sessionStart) const; // the backup the box offers (no extension; "" none)
    // --selftest / --recoverytest: the recovery box for `backup` as checkPreviousSession builds it (not shown), its
    // message and buttons (the default one first)
    juce::String recoveryBoxForTest (const juce::File& backup, juce::StringArray& buttons) const;
    void checkPreviousSessionForTest (juce::Time sessionStart) { checkPreviousSession (sessionStart); }
    // round 192e: recordings that ended with nothing on the Playlist: one message for all of them
    void offerKeptTakes (const std::vector<takes::Journal>& kept);
private:
    juce::String recoveryPlugin;
    closerescue::Kept recoveryClosing;
    bool keptWhileClosing (const juce::File& backup) const { return recoveryClosing.file.isNotEmpty() && backup.getFileName() == recoveryClosing.file; }
    void checkInterruptedTakes(); // round 163: takes left by a crash while recording
    std::vector<takes::Journal> keptTakes; // round 192e: the ones offerKeptTakes offers now
    int keptTakesProject = 0;
    void quickRecordAudio();      // round 163: one key from "record" to a clip
    juce::File sessionMarker;
    std::function<void()> backupWriteForTest;
    int autosaveTicks = 0;
    std::shared_ptr<std::atomic<bool>> autosaveRunning = std::make_shared<std::atomic<bool>> (false); // the backup file is being written
    int autosaveMinutes = 2, autosaveKeep = 10; // Settings › General › Backup
    bool autosaveBeforeRisky = false; // round 190yw: FL's "& before risky operations" levels (prefs::editBackup)
    // round 190yw (J-multiWindow): "Open here too" answered (the next openFile asks nothing), and the file another window
    // also has that "Save anyway" was answered for (asked once per file)
    bool openElsewhereConfirmed = false;
    juce::File sharedSaveConfirmed;
    void backupBeforeEdit (bool riskyEdit); // (round 190yw, AudioEngine::onBeforeRiskyEdit)
public:
    void backupBeforeExport(); // (round 190zn, issue #517: core/ExportDone.h beforeExport)
private:
    juce::int64 lastBackupMs = 0;  // when the last timed backup was written, and for which project (Song::projectId)
    std::string lastBackupProject;
    juce::String simpleSaveStatus() const;
public:
    // --simpleshot: the status texts as drawn (saved, not saved yet, backed up now / minutes ago)
    static juce::String simpleSaveStatusText (bool modified, bool hasFile, juce::int64 backupMs, juce::int64 nowMs, const juce::String& importedFrom = {});
private:
    bool backupWaitsForQuiet = true;              // (round 177d) also while playing / right after MIDI input
    int backupLongestWaitMinutes = prefs::defaultBackupLongestWaitMinutes; // ...but a backup is written after this long
    bool hoverValues = false;                     // (round 177d) the hovered control's value next to the mouse (round 190qk: stays off, idle CPU)
    // round 190lr (DL-49): Live's Tap box in the Clip-launch layout taps the tempo itself (FL's tapper window stays in its
    // right-click menu); "Start Playback with Tap Tempo" (a UI setting, Live's preference: off) starts the song on the 4th tap
    controls::TapTempo liveTaps;
    bool tapStartsPlayback = false;
    void liveTap();
    void showLiveTapMenu();
    juce::PopupMenu makeLiveTapMenu();
    juce::PopupMenu makeMetronomeMenu();

public:
    // round 190lr (--details190lrshot)
    juce::PopupMenu metronomeMenuForSnapshot() { return makeMetronomeMenu(); }
    juce::PopupMenu liveTapMenuForSnapshot() { return makeLiveTapMenu(); }

private:
    bool hoverTipShown = false;                   // ...and it is showing now
    juce::String hoverTipText;
    juce::Point<int> hoverTipAt;
    std::uint32_t backupMidiSeen = 0;
    double backupMidiMs = -1.0e9;
    bool lastModified = false, lastUnsaved = false;
    void updateTransportStates (bool playing); // round 190ih: Play → Pause, Record blink (Pattern layout)
    void updateSimpleTransport (bool playing, bool recording, bool countingIn); // round 190jj: BandLab's capsule states
    bool shownPause = false, recordBlinkDark = false;
    // round 190jj (Simple, BandLab's capsule): the second button shows Stop while the song runs, the tempo capsule greys
    // out while it records or counts in, and Stop goes back to where the recording started (-1: no recording since the
    // last Stop)
    bool shownStopGlyph = true, shownRecordLock = false, shownRecordingRuns = false;
    double simpleRecordStart = -1.0;
    std::optional<bool> recordLitForSnapshot;
    void updateLiveNoteHint(); // round 190ih: "Note on: C4 / velocity: 100"
    void openRecent (int index); // round 190ih: Alt+1 … Alt+0
    bool runLiveKey (livekeys::Command command); // round 190ih: Live's keys in the Clip-launch layout
    PlaylistArea::GridView shownGridView = PlaylistArea::GridView::beside;
    // round 190xw (B8, C-clipGrid A05 / A06 / C03): the project's Clip-launch view, as a Live set keeps its view: picked by
    // the user (or read from the project / the .als), saved with the project (ProjectFile::WindowLayout::clipLaunchView),
    // shown again on every entry to the Clip-launch layout; -1 = none yet (LYNX's "Both")
    int projectGridView = -1;
    // round 190y0 (part A2, owner rule: Clip-launch = Live-exact): a song without a view of its own shows Live's Session
    // when it is a new song (Live 12 opens a new set in Session, 190xw l05), LYNX's "Both" when it was opened or imported
    // (an older .lynx, an .flp: its arrangement stays in sight)
    bool gridViewNewSong = true;
    PlaylistArea::GridView unpickedGridView() const noexcept { return gridViewNewSong ? PlaylistArea::GridView::grid : PlaylistArea::GridView::beside; }
    PlaylistArea::GridView projectGridViewOr (PlaylistArea::GridView fallback) const noexcept
    {
        return projectGridView >= 0 && projectGridView <= 2 ? (PlaylistArea::GridView) projectGridView : fallback;
    }
    void projectGridViewChanged(); // the project's view now shows (in the Clip-launch layout)
    void titlePlaylistPanel();     // "Playlist" (FL), or Live's "Session" / "Arrangement" in the Clip-launch layout
    void updateSaveReminder();   // round 190ih: backups off = a reminder every 10 min, Save blinks
    int saveReminderTicks = 0;
public:
    // round 190ih (DF-139): a project file dropped anywhere on the window that no panel takes (the Playlist and the rack
    // take samples) opens, as File › Open would (FL: ".flp ... drag-n-drop on the FL Studio desktop")
    static bool isProjectFile (const juce::File& file);
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
private:
    std::uint32_t shownLiveNote = 0;
    void openPianoRoll();
    void openPianoRollAt (double patternTick); // (round 190zp-c: -1 = openPianoRoll())
    void toggleMode();
    void refreshModeButton();
    void showPatternMenu();

    AudioEngine& engine;
    std::unique_ptr<class ControllerBridge> controllerBridge; // (round 190aw)

    IconButton newButton { "new", Icon::newFile }, openButton { "open", Icon::open }, saveButton { "save", Icon::save },
        exportButton { "export", Icon::exportAudio }, undoButton { "undo", Icon::undo }, redoButton { "redo", Icon::redo };
    // FL's toolbar "Open audio editor / New audio editor" (round 190mv, DF-35; capture 190mv A9): left = the Master's audio
    // editor (Edison into the Master's first empty slot, or the one there), right = a new one
    IconButton audioEditorButton { "audioEditor", Icon::scissors };
    BackdropIconButton paletteButton { "commandPalette", Icon::search }; // round 190on (P2): beside the menus, opens the command palette
    bool paletteFieldLook = false; // round 191u (a1): the button is drawn as the "Search ( ? )" field (not flat)
    // (takes its square, or the Search field, from the row, or hides it; the row keeps `fieldKeep` px beside the field and
    // `iconKeep` beside the magnifier: FL's hint bar keeps its 240 px, round 191u)
    // (round 191u) the Search field's and the layout switch's text widths for the toolbar's floor, measured once per text,
    // height and font (text measuring is the costly part of a layout)
    struct IdealWidthMemo
    {
        juce::String text;
        int height = -1, width = 0;
        float fontHeight = -1.0f;
    };
    IdealWidthMemo searchWidthMemo, switchWidthMemo, searchPlaceMemo, switchPlaceMemo;
    static int memoIdealWidth (IdealWidthMemo& memo, const IconButton& button, const juce::String& text, int height); // (`text`: the one just set)
    void placePaletteButton (juce::Rectangle<int>& row, bool atRight = false, int fieldKeep = 150, int iconKeep = 40);
    // round 191u (round 3, item c3; extra toolbar.layoutSwitch): "<icon> Pattern" right of the menus; a click: the three
    // layouts and Work like. placeLayoutSwitch takes its width from the row's left (keeping `keep` px), or hides it.
    BackdropIconButton layoutSwitchButton { "layoutSwitch", Icon::panelMenu };
    // round 191u (perf): the two buttons above draw paint()'s pixels under them into their pictures (BackdropIconButton);
    // paint() redraws those pictures when the colours or the band change (a new layout places them again, which does too)
    bool paintingBackdrop = false;
    std::uint64_t buttonBackdropKey = 0;
    void refreshButtonBackdrops();
    bool placeLayoutSwitch (juce::Rectangle<int>& row, int keep = 60, bool iconOnly = false, bool atRight = false);
    void showLayoutSwitchMenu();
    juce::PopupMenu layoutSwitchMenu();
    void openMasterAudioEditor (bool newOne);
    IconButton playButton { "play", Icon::play };
    IconButton stopButton { "stop", Icon::stop };
    IconButton recordButton { "record", Icon::record };
    IconButton recordMenuButton { "recordMenu", Icon::mic };
    IconButton patternModeButton { "patternMode", Icon::pattern }, songModeButton { "songMode", Icon::song };
    IconButton metronomeButton { "metronome", Icon::metronome };
    IconButton multilinkButton { "multilink", Icon::link }; // FL's MultiLinkBtn (round 177b-4)
    IconButton typingPianoButton { "typingPiano", Icon::keyboard };
    IconButton countInButton { "countIn", Icon::countIn };
    IconButton waitInputButton { "waitInput", Icon::waitInput };
    // FL's recording panel toggles (round 170e2): Blend recorded notes (overdub, off = replace) and the tempo tapper
    IconButton blendButton { "blend", Icon::blend };
    IconButton tapTempoButton { "tapTempo", Icon::tapTempo };
    // round 170e3: FL's Loop record and Step edit switches, and LYNX's punch in/out on the loop region, as toggles
    IconButton loopRecordButton { "loopRecord", Icon::loopRecord };
    IconButton stepEditButton { "stepEdit", Icon::stepEdit };
    IconButton punchButton { "punch", Icon::punch };
    stepedit::Writer stepWriter;               // Step edit: where the next played note goes (core/StepEdit.h)
    double stepSeekTick = -1.0, stepPrevTick = -1.0; // the position step edit last moved to / moved from
    void applyStepEdit();
    // round 190xr: FL's step edit keys (Number pad * / /) and the helpers applyStepEdit shares with them
    bool stepEditKey (bool forward);
    void stepEditSkip (std::int64_t step);
    void syncStepWriter();
    std::int64_t mainSnapTicks() const;
    std::int64_t stepEditStep() const;
    void seekToStepWriter();
    void refreshRecordOptionButtons();
    void showRecordMenu();
    juce::PopupMenu buildRecordMenu(); // (what showRecordMenu shows)
    // right-click on the metronome: on/off, its volume, count-in (FL keeps the metronome's options there)
    void showMetronomeMenu();
    void showTypingPianoMenu();
    int reloadTypingLayouts (const std::string& keep); // issue #270: the user's .scr layouts read again
    void prefetchTypingLayouts();                     // round 190wv: the same files read on a thread at start-up
    std::vector<juce::File> typingLayoutFolders();
    static juce::File typingLayoutsFolder();
    bool typingLayoutsRead = false; // (the .scr folders were read; false: the next typing keyboard menu reads them)
    juce::PopupMenu buildTypingPianoMenu(); // (what showTypingPianoMenu shows; also the Options / View menus' submenu)
    // the metronome volume knob in a callout under the metronome button
    void showMetronomeVolume();
    void dumpScoreLog (int minutes); // Tools › Score logger (REA round 165f)
    // View > Audio editor: the selected channel's sample when it is a Sampler with one, else an empty editor
    void openAudioEditorForSelection();
    // round 190vj: the Analyse sample panel (Tools menu, the Browser, a download's notice)
    void openAnalyseSample (const juce::File& file);
public:
    void showRecentDownloadsForCheck(); // (--round190vjshot)
private:
    void addFactoryItem (const std::string& pluginKey); // round 190ke: a "LYNX content" item of the Browser (core/FactoryContent.h)
    void connectBrowser (BrowserComponent& b); // the main Browser and the Sample browser window (round 163)
    void toggleSampleBrowser();
    void openSampleBrowser();
    void toggleRecording();       // the record button: asks what to record first (unless told not to)
    void armSelectedInsertForAudio(); // "Audio, into the Playlist": arms the selected insert (asks for its input)
    // FL's Tools › One-click audio recording › Into Edison audio editor/recorder | Into playlist as an audio clip (round
    // 190dx, core/OneClickRec.h): `into` = 3 (Edison) or 2 (Playlist), FL's modes
    void oneClickRecord (int into);
    void setControlHints(); // the hint bar text of every toolbar control (markup, see ui/HintBar.h)
    juce::String keyMarkup (const char* actionId) const;
    juce::Component* menuKeyPanel(); // round 190yv (a11yKeyboard 4d044a): the focused panel's editor for Shift+F10 / the Menu key // "[Ctrl][S]" for the action's first key ("" when unbound)

    // tempo: a number dragged by its digits (whole BPM or decimals), with tap tempo in its menu
    class TempoDisplay final : public juce::Component,
                               public ui::HintSource
    {
    public:
        explicit TempoDisplay (AudioEngine& e) : engine (e) {}
        // round 190iv: BandLab's tempo segment ("120 bpm") in Simple, Live's 17 px box ("167.00") in Clip-launch
        toolbarlayout::Look look = toolbarlayout::Look::fl;
        // round 190tb (capture C4): FL's tempo shows the up-down pointer (drag up / down changes it)
        juce::MouseCursor getMouseCursor() override
        {
            return look == toolbarlayout::Look::fl ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor;
        }
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
        // round 190oa (DF-15, capture 190oa A7): FL's number display takes digits typed while the left button is held
        // on it ("123" with the button down = 123 BPM at once); a plain click leaves the keys to the typing keyboard
        bool keyPressed (const juce::KeyPress& key) override;
        ui::Hint hintAt (juce::Point<int> position) override;
        void showMenu();
        juce::PopupMenu buildMenu(); // (round 190mp: the shots read it)
        void showTap();

        // round 190tv (issue #364, FL 2026 live check): the unit a drag or a notch moves at `x` in the FL look (1 BPM on the
        // whole number and its '.', 0.1 / 0.01 / 0.001 on the decimals); from the last paint
        double unitAt (int x) const;

        // round 191p: a tempo clip or event moves the tempo shown (a repaint only when the number changes)
        void follow();

    private:
        double followed = 0.0;
        bool isOnDecimals (int x) const;
        void setBpm (double bpm);
        ui::ValueSpec spec() const;
        AudioEngine& engine;
        double startBpm = 0.0, dragUnit = 1.0;
        float decimalsX = 0.0f, digitWidth = 0.0f; // (round 190tv: the first decimal's left edge and a decimal's cell)
        bool dragOnDecimals = false, dragging = false;
        juce::String typed;                                      // (round 190oa: the digits typed while held)
        juce::Component::SafePointer<juce::Component> focusBefore; // (the keys go back there on release)
        int decimalX = 0; // x of the decimal point, from the last paint
    };
    TempoDisplay tempoDisplay { engine };

public:
    TempoDisplay& getTempoDisplayForCheck() { return tempoDisplay; } // (round 190tv: the --round190tvtest check)

private:

    // The toolbar's pattern selector (FL's PatSelect, a TVectorDigiWheel; REA round 170a §3): a click opens the list as
    // before, a left-drag up / down and the wheel step through the patterns (no list to open and read).
    struct PatternBox final : public juce::ComboBox
    {
        std::function<void (int delta)> onStep;
        float downY = 0.0f;
        int appliedSteps = 0;
        bool dragging = false, pressed = false;
        patterndrag::Wheel wheelSteps;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    };
    PatternBox patternBox;
    IconButton newPatternButton { "newPattern", Icon::plus };
    IconButton patternMenuButton { "patternMenu", Icon::more };
    juce::Slider swingSlider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox }; // in the Channel Rack's title bar
    // The Channel Rack's title tools (FL keeps them in the rack's title bar, REA round 104): the channel filter
    // group box ("All"), the global swing knob and the graph editor switch.
    struct FilterBox final : public juce::Component
    {
        juce::String text;
        bool hovered = false;
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override;
        void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    };
    // The Channel Rack's pattern selector (round 162, issue #9; FL's pattern selector): "<" previous, the current
    // pattern's name (click: the list of patterns, wheel: step), ">" next.
    struct PatternSelector final : public juce::Component
    {
        juce::String text;
        juce::Colour colour;
        int hoveredPart = -1; // 0 = previous, 1 = name, 2 = next
        int appliedSteps = 0;  // a left-drag on the name steps through the patterns (FL's pattern selector)
        bool namePressed = false, dragging = false;
        patterndrag::Wheel wheelSteps;
        std::function<void (int delta)> onStep;
        std::function<void()> onMenu;
        static constexpr int arrowWidth = 16;
        int partAt (int x) const { return x < arrowWidth ? 0 : x >= getWidth() - arrowWidth ? 2 : 1; }
        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override { setHovered (partAt (e.x)); }
        void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override;
        void setHovered (int part) { if (part != hoveredPart) { hoveredPart = part; repaint(); } }
    };
    PatternSelector rackPatternSelector;
    void showRackPatternList();
    void stepPatternFromSelector (int delta); // drag / wheel on the toolbar box or the rack selector
    void refreshRackPatternSelector();
    // The current pattern's length in bars next to the swing knob (issue #12; drawn like the rack's insert number
    // box): drag up / down or the wheel changes it, double-click = automatic (from the notes), right-click = menu.
    struct PatternLengthBox final : public juce::Component, public juce::SettableTooltipClient
    {
        int bars = 1;         // the length shown (the effective one when automatic)
        bool automatic = true;
        bool hovered = false;
        std::function<void (int bars)> onSet; // 0 = automatic
        std::function<void()> onMenu;
        void paint (juce::Graphics& g) override;
        void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent&) override { if (onSet) onSet (0); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override;
        int dragStartBars = 1;
        static int stepBars (int bars, int delta); // 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64
    };
    PatternLengthBox rackLengthBox;
    void refreshRackLengthBox();
    void showPatternLengthMenu();
    struct RackTitleTools final : public juce::Component
    {
        std::function<void()> layout;
        void resized() override { if (layout) layout(); }
    };
    RackTitleTools rackTitleTools;
    ui::RackNameGrip rackNameGrip { rack, [this] { saveUiSettings(); } }; // round 190zg-b (rack-0183): FL's splitter after the filter box
    FilterBox rackFilterBox;
    IconButton rackGraphButton { "rackGraph", Icon::graph };
    IconButton rackPianoRollButton { "rackPianoRoll", Icon::pianoRoll };
    IconButton rackLoopButton { "rackLoop", Icon::loop }; // FL's Loop button (round 165f-rack)
    IconButton rackLoopStarterButton { "rackLoopStarter", Icon::dice }; // Loop Starter (round 168b)
    IconButton rackFollowButton { "rackFollow", Icon::follow }; // Follow the playing step (issue #12)
    static constexpr int rackPatternSelectorWidth = 132;
    static constexpr int rackLengthBoxWidth = 40;
    static constexpr int rackFilterBoxWidth = 108;
    static constexpr int rackTitleToolsWidth = rackPatternSelectorWidth + 6 + rackFilterBoxWidth + 4 + ui::RackNameGrip::width + 4 + 26 + 4 + rackLengthBoxWidth + 4 + 24 + 4 + 24 + 4 + 24 + 4 + 24 + 4 + 24;
    // one icon per workspace panel (F5..F9): click toggles, right-click shows it maximized
    std::array<IconButton, workspace::panelCount> panelButtons { IconButton { "playlistPanel", Icon::playlist },
                                                                 IconButton { "rackPanel", Icon::channelRack },
                                                                 IconButton { "pianoRollPanel", Icon::pianoRoll },
                                                                 IconButton { "mixerPanel", Icon::mixer },
                                                                 IconButton { "browserPanel", Icon::browser } };
    IconButton pluginPickerButton { "pluginPicker", Icon::pluginPicker };
    GlobalGridBox gridBox; // global grid of the editors (see ui/EditorTools.h)
    // FL's Snap panel: the magnet before the snap box (TToolbarForm.SnapLabel, a click toggles the snap like Backspace;
    // round 170e, Busy Works review #5)
    IconButton snapToggleButton { "snapToggle", Icon::magnet };
    std::vector<int> dividers; // x positions of the toolbar panel separators
    juce::Rectangle<int> snapLabelArea, patternLabelArea, titleArea, transportArea;
    // round 190oo (O-4, LYNX extra): the Simple top bar's centred project name (empty: off or no room) and its fitted
    // text, made again only when the name or the room changes (no work in paint)
    juce::Rectangle<int> simpleNameArea;
    juce::String simpleNameFor, simpleNameFitted;
    int simpleNameFitWidth = -1;
    std::unique_ptr<ui::QuickTipWindow> quickTips; // the tool names under the mouse (ui/HintBar.h)
    // issue #296 (round 192e): the held full hint: the key that holds it (0: not started by a key), and until when it stays then
    ui::Hint hintUnderMouse();
    void startHeldHint();
    bool hintHeld = false;
    int pressedKey = 0, hintKey = 0;
    double hintUntilMs = 0.0;
    void setQuickTips();
    void showLanguageChoice (const juce::String& id);

    // the time display with the song position slider under it, master volume and pitch, meters
    toolbar::TimeDisplay timeDisplay { engine };
    toolbar::SecondaryTime secondaryTime { timeDisplay }; // round 190so (#343, LYNX extra)
    bool secondaryInOverflow = false; // (round 190so: the toolbar had no room for it: it is in the » menu)
    toolbar::SongPositionBar songPosition { engine };
    toolbar::MasterKnob masterVolume { engine, toolbar::MasterKnob::Kind::volume };
    toolbar::MasterKnob masterPitch { engine, toolbar::MasterKnob::Kind::pitch };
    toolbar::PerformanceMeter perfMeter;
    toolbar::ChordPanel chordPanel;
    toolbar::ChordHint chordNearHint; // View › Toolbars: "Show detected MIDI chords near the hint bar"
    chordread::Readout chordReadout;
    std::array<std::array<std::uint64_t, 2>, chordread::channels> chordHeld {};
    std::array<std::string, 12> chordNotes;
    bool chordShowNearHint = false;
    std::uint32_t chordNearHintUntil = 0;
    void updateChordPanel();
    void showChordPanelMenu();
    // The project key (round 184a S11): the toolbar's Key panel and its menu. The Simple and Clip-launch workflows show the
    // panel until the user shows or hides it by hand (then the toolbar layout decides, in every workflow).
    toolbar::KeyPanel keyPanel;
    bool keyPanelFollowsStyle = true;
    // Ableton Link's toggle (round 190gl): hidden in FL's Pattern layout, shown in the Clip-launch one (the reference
    // DAW's "Show Link Toggle"), until the user shows or hides it
    toolbar::LinkToggle linkToggle { engine };
    bool linkToggleFollowsStyle = true;

    // --- round 190iv: the toolbar per layout style (core/ToolbarLayout.h Look; design190ia slices SG-A and CL-G) ---
    // Pattern: FL's toolbar, untouched. Simple: BandLab's capsules in FL's frame, "Last saved" and Finish at the right.
    // Clip-launch: the menus on a 23 px row over Live's one-row control bar; LYNX's own panels in its "⋯" menu.
    // The same widgets are reused in each look (their setLook / IconButton::setLook); the parts only one look has are
    // below. Nothing here runs a timer: the main window's timer updates them and each repaints only on a change.
    toolbarlayout::Look toolbarLook = toolbarlayout::Look::fl;
    void applyFlTiles();          // round 190jo: FL's tiles on the Pattern toolbar (design190ia FM-1)
    float flTileIconBox() const;  // their glyph box for the row height
    std::uint64_t toolbarBackdropStamp (juce::Rectangle<int> buttonBounds) const; // round 190ki: the tiles' cached backdrop
    juce::Rectangle<int> lastPaintClip; // round 190mh: paint()'s clip bounds in a frame (the tiles' atlas on the software renderer)
    void applyToolbarLook();                                // the widgets' looks for the layout style now shown
    void layoutSimpleToolbar (juce::Rectangle<int> bar, int menuWidth);
    // Round 190qg (ui/ToolbarOverflow.inc): the overflow button and its menu; FL's "Single line" toolbar; each Pattern-look
    // item's widget; the "⋯" menu entries of the Simple / Clip-launch parts their bars left out
    IconButton overflowButton { "toolbarOverflow", Icon::overflow };
    std::vector<toolbarlayout::Item> overflowList;          // the items the toolbar had no room for, in toolbar order
    void placeOverflowButton (juce::Rectangle<int> area);   // empty area: hidden
    juce::PopupMenu makeToolbarOverflowMenu();
    void addOverflowItem (juce::PopupMenu& menu, toolbarlayout::Item item);
    juce::Component* toolbarItemComponent (toolbarlayout::Item item);
    void layoutOneRowToolbar (juce::Rectangle<int> bar, int menuWidth);
    juce::StringArray lookDroppedNames();                   // the names the "⋯" menu must list for the parts left out
    void addLookDroppedItems (juce::PopupMenu& menu);       // those entries
    void layoutLiveControlBar (juce::Rectangle<int> bar, int menuWidth);
    void layoutUnderToolbar();                              // the edit tray, the update bar and the workspace
    void paintLookToolbar (juce::Graphics& g);              // the Simple / Live band and capsules
    juce::PopupMenu makeToolbarMoreMenu();                  // "⋯": what the look leaves off its bar
    // --- round 190ss (0.1.33 block C, ui/Customise190ss.inc): user toolbar presets (#297), pinned palette actions (#352), the
    // Working time panel (#306), panels resized by hand, the keyboard button's middle-click (#307), the Customize dialog
    toolbar::WorkTimePanel workTimePanel;
    toolbar::PinnedBar pinnedBar;
    void initCustomise();
    void askPinTexts (int index); // (round 193b, #553: a pin's name and its note)
    static void askText (juce::Component& owner, const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done);
    void showCustomize (int tab);                           // Customize: 0 Toolbar, 1 Pinned actions, 2 Track header
    toolbar::CustomizePanel::Host customizeHost();
    juce::Component::SafePointer<toolbar::CustomizePanel> customizeDialog;
    bool customizeApplying = false;
    int pinRowHeight = 0;
    int laidOutHint = 0;                                    // the hint column's width as laid out (the edit mode's grip)                                   // the pinned actions' own row under the toolbar (0: none)
    std::vector<toolbarlayout::UserPreset> userPresets;     // FL's "User Presets" (settings folder, toolbar-presets.txt)
    bool userPresetsRead = false;
    double pinStatesAtMs = 0.0;                             // (when the pins' states were last asked for by the timer)
    std::uint64_t pinStatesStamp = 0;                       // the publish count the pins' states were asked at
    static juce::File userPresetsFile();
    void readUserPresets();
    void writeUserPresets();
    void addPresetItems (juce::PopupMenu& presets);         // Factory presets, User presets, Save preset as..., Delete preset
    void savePresetAs (std::function<void()> then = {});
    void deleteUserPreset (int index);
    void pinAction (const std::string& id, const juce::String& name); // (also unpins when pinned)
    bool isPinned (const std::string& id) const { return toolbarLayout.indexOfPin (id) >= 0; }
    void runPin (int index);
    void showPinMenu (int index);
    juce::PopupMenu::Options pinMenuOptions (int index) const; // (round 192e, issue #552) where that menu opens
    juce::PopupMenu pinnedActionsMenu();                    // every pin as a menu item (the » and "⋯" menus)
    void refreshPinStates();
    void migratePins();                                      // (round 190ss: translated menu paths -> English, once)
    bool pinsMigrated = false;
    void placePinnedRow();                                   // the own row under the toolbar (or hides it)
    // round 190xm (#458 pin pages, #425 their shortcuts, #430 colours, #438 the flash): the shown page's pins to the bar
    void pinsToBar();
    void stepPinPage (int delta);                            // (the bar's arrows, the key-map actions)
    void showPinPage (int page);
    void showPinPagesMenu();
    void addPinPageItems (juce::PopupMenu& menu);            // New page, Rename / Delete this page, the pages
    void addPinItems190xm (juce::PopupMenu& menu, int index); // a pin's menu: Set color, Move to page
    int keyActionOn (const std::string& id) const;           // a key-map action's on state: 1 on, 0 off, -1 none (#438)
    std::uint64_t pinWindowsStamp = 0;                       // (toolWindowsStamp when the pins' states were asked)
    void showWorkTimeMenu();
    void openPlayedInstrument();                             // #307: the typing keyboard's instrument, else the Channel rack
    int handWidth (toolbarlayout::Group g, int natural, int least) const; // a width set by hand, or `natural`
public:
    // (--custom190ssshot / --selftest)
    std::vector<toolbarlayout::UserPreset>& userPresetsForSnapshot() { readUserPresets(); return userPresets; }
    void pinActionForSnapshot (const std::string& id, const juce::String& name) { pinAction (id, name); }
    bool isPinnedForCheck (const std::string& id) const { return isPinned (id); } // (round 190vm, #413)
    toolbar::PinnedBar& pinnedBarForSnapshot() noexcept { return pinnedBar; }
    toolbar::WorkTimePanel& workTimeForSnapshot() noexcept { return workTimePanel; }
    juce::PopupMenu pinnedActionsMenuForSnapshot() { return pinnedActionsMenu(); }
    void refreshPinStatesForSnapshot() { refreshPinStates(); }
    int lastPinMenu190wc = -1;    // (issue #459, round 190wc: the pin whose own menu opened last; the checks)
    int pinsRun190wc = 0;         // (issue #459: pins run so far; the checks)
    void migratePinsForSnapshot() { migratePins(); }
    void showCustomizeForSnapshot (int tab) { showCustomize (tab); }
    juce::PopupMenu presetsMenuForSnapshot() { juce::PopupMenu m; addPresetItems (m); return m; }
    toolbar::CustomizePanel* customizeForSnapshot() const noexcept { return customizeDialog.getComponent(); }
    // round 190tr (#300, src/Round190trCheck.inc): the palette's list, and a bar menu as LYNX builds it (no user edits)
    std::vector<PaletteItem> paletteItemsForCheck() { return commandPaletteItems(); } // (what opening the palette builds)
    std::vector<PaletteItem> paletteItemsFullForCheck() // round 191u: with the rows a search adds (ActionSearchOverlay::moreItems)
    {
        auto items = commandPaletteItems();
        addDiscoverPaletteItems (items);
        return items;
    }
    juce::PopupMenu barMenuForCheck (int index, const juce::String& name) { return buildBarMenu (index, name); }
    toolbar::CustomizePanel::Host customizeHostForSnapshot() { return customizeHost(); }
    void openPlayedInstrumentForSnapshot() { openPlayedInstrument(); }
    int pinRowHeightForSnapshot() const noexcept { return pinRowHeight; }
    void showPinMenuForCheck (int index) { showPinMenu (index); } // (round 190xm)
    juce::PopupMenu::Options pinMenuOptionsForCheck (int index) const { return pinMenuOptions (index); } // (round 192e)
    juce::PopupMenu pinPagesMenuForCheck() { juce::PopupMenu m; addPinPageItems (m); return m; }
    void runPinForCheck (int index) { runPin (index); }
    juce::Rectangle<int> panelBoundsForSnapshot (toolbarlayout::Group g) const { return panelBounds[(std::size_t) g]; }
    juce::Rectangle<int> fixedToolbarAreaForSnapshot() const { return fixedToolbarArea; }
    PaletteItem resolvePaletteEntry (const std::string& id); // a palette entry by its id (run / state), without the whole list
    // round 190zp-c (C-palette 3a8b63; ui/CustomActions190zp.inc): Custom actions (core/CustomActions.h)
    bool runCustomAction (int slot);
    void addCustomActionsToPalette (std::vector<PaletteItem>& items);
    void showCustomActions();
    std::unique_ptr<juce::Component> makeCustomActionsPanel();
    void customActionForCheck (int slot, const juce::String& name, const std::vector<std::string>& steps); // (round 190zp-c)
    juce::PopupMenu pinnedBarMenu();  // (round 190zp-c: Customise190ss.inc's menus as builders, for the checks)
    juce::PopupMenu workTimeMenu();
    juce::PopupMenu presetItemsForCheck() { juce::PopupMenu m; addPresetItems (m); return m; }
    IconButton& newPatternButtonForCheck() noexcept { return newPatternButton; } // (round 190zp-c, C-patterns 81f060)
    juce::PopupMenu playlistPanelMenuForCheck() { juce::PopupMenu m; addPanelMenuItems (Panel::playlist, m); return m; }
private:
    void updateLookFields();                                // the main window's timer: signature, quantisation, states
    void refreshSaveStatus();
    std::vector<juce::Component*> lookOnlyParts();          // the parts the FL look never shows
    toolbar::SignatureBox signatureBox { engine };
    toolbar::QuantBox quantBox { engine };
    toolbar::SaveStatus saveStatus;
    IconButton moreButton { "toolbarMore", Icon::more };
    IconButton browserToggleButton { "liveBrowser", Icon::browserPanel };
    IconButton backToArrangementButton { "backToArrangement", Icon::backToArrangement };
    IconButton cycleButton { "cycle", Icon::cycle }; // round 190ld (DS-2): BandLab's Cycle switch in the Simple transport capsule
    // round 190lx (DL-61): Live's Loop and Punch-Out switches beside the Punch-In one (punchButton) in the Clip-launch bar
    IconButton liveLoopButton { "liveLoop", Icon::liveLoop };
    IconButton punchOutButton { "punchOut", Icon::punchOut };
    // round 190yl (audit C-liveArrangement 2c7ece): Live's Loop Start and Loop Length boxes around them
    toolbar::LoopField liveLoopStartField { engine, toolbar::LoopField::Kind::start };
    toolbar::LoopField liveLoopLengthField { engine, toolbar::LoopField::Kind::length };
    toolbar::PhaseNudge nudgeDownButton { engine, false }, nudgeUpButton { engine, true }; // round 190mv (DL-51): Live's phase nudge
    void toggleLiveLoop();
    bool punchHintLive = false; // (the punch button's hint is Live's Punch-In one)
    IconButton metronomeMenuButton { "metronomeMenu", Icon::chevronDown }; // round 190ld (DS-1): BandLab's metronome popover
    void showMetronomePopover();
public:
    std::unique_ptr<juce::Component> makeMetronomePopoverForSnapshot();
private:
    void toggleCycle();
    double stoppedAtTicks = -1.0; // round 190ld (DL-66): where Space last stopped the song
    juce::PopupMenu makeCountInMenu();   // round 190ld: FL's right-click on Count-in / Wait for input
    juce::PopupMenu makeWaitInputMenu();
    // round 190pa (P21, core/AutomationModes.h): the automation write mode (Read = FL's Record automation, Touch, Latch,
    // Write), its menu (the recording menus, Automation Arm's right-click) and its badge on Record / Automation Arm
    juce::PopupMenu makeAutomationModeMenu();
    void setAutomationWriteMode (int mode);
    void refreshAutomationModeBadge();
  public:
    juce::PopupMenu automationModeMenuForSnapshot() { return makeAutomationModeMenu(); }
    void setAutomationWriteModeForSnapshot (int mode) { setAutomationWriteMode (mode); }
  private:
    IconButton captureButton { "captureMidi", Icon::capture };
    // round 190oa (DL-58, capture 190oa L1): Live's Automation Arm (the recording filter's Automation) and Re-Enable
    // Automation (lit while a moved control overrides its automation; a click hands them back)
    IconButton automationArmButton { "automationArm", Icon::automationArm };
    IconButton reEnableAutomationButton { "reEnableAutomation", Icon::reEnableAutomation };
    IconButton sessionRecordButton { "sessionRecord", Icon::sessionRecord };
    IconButton drawModeButton { "drawMode", Icon::draw };
    IconButton keyMapButton { "keyMap", Icon::none };
    IconButton midiMapButton { "midiMap", Icon::none };
    IconButton sessionViewButton { "sessionView", Icon::sessionView };
    IconButton arrangementViewButton { "arrangementView", Icon::arrangementView };
    std::array<bool, toolbarlayout::livebar::itemCount> liveShown {}; // the control-bar items that fit (the rest: "⋯")
    // round 190qg: what the Clip-launch / Simple bars wanted to show, and what the Simple bar showed (the rest is in "⋯")
    std::array<bool, toolbarlayout::livebar::itemCount> liveWanted {};
    std::array<bool, toolbarlayout::simplebar::partCount> simpleWanted {}, simpleShown {};
    std::vector<juce::Rectangle<int>> lookCapsules;         // Simple: the capsules' outlines
    std::vector<juce::Rectangle<int>> lookDividers;         // Simple: the 1 px lines between capsule segments
    juce::Rectangle<int> lookMenuRow, lookBand;             // Clip-launch: the menu row and the control-bar band
    int saveStatusTicks = 0;
    bool saveStatusFrozen = false;                          // (snapshots)
    bool sessionButtonRowShown = false;                     // Clip-launch: the clip grid's old footer row (an option)
    bool lookPartsReady = false;                            // the parts above are made children on the first look change
    void setUpLookParts();
    void hideToolbarParts();                                // every toolbar widget hidden (a look then shows its own)
    void showKeyMenu();
    juce::PopupMenu makeKeyMenu();
    void refreshKeyPanel();
    bool trackerWasShown = true;
    void applyTrackerShown(); // Discussion #486 (round 193d): "Show the Tracker (LYNX)" switched
    void setProjectKey (std::optional<projectkey::Key> key);
    // Round 190oo (O-5, core/LiveScaleControl.h): Live's scale switch / root / mode in the Clip-launch control bar. The key
    // the choosers show while the switch is off (the last one set; Major on C at first), not saved, as Live keeps them.
    projectkey::Key scaleShown {};
    bool scaleShownSet = false;
    void showKeyPart (int part);
    void setLiveScaleControl (bool on); // the LYNX extra's switch (Settings › LYNX extras, the Key menu)
    void showChordText();
    void addAudioLoggerMenu (juce::PopupMenu& menu);
    void dumpAudioLog();
    void refreshChordOptions();
    uitrace::Monitor uiTraceMonitor; // LYNX_TRACE_UI: message-thread stalls to ui.log (round 151)
    toolbar::MidiActivityLight midiLight;
    juce::StringArray midiLightInputs; // the open MIDI inputs (refreshed once a second)
    int midiInputTicks = 0;
    bool realtimeHintChecked = false; // Linux: the real-time priority hint was considered (round 161)
    toolbar::OutputMonitor output { engine };
    // the toolbar's live displays (output monitor, song position, time), at the display's refresh (round 174e capped
    // them at 72 Hz: the oscilloscope's stroke costs twice as much at 144). Round 190kr (QA-11): with the Channel rack
    // maximised over the Playlist (Thief's default view) the toolbar's scope is the only thing that moves at the
    // display's rate; FL draws it at 143 frames a second, LYNX at 72 (86 screen updates a second; 0.1.29's 143 were the
    // covered Playlist's own playhead frames, painted for nobody). Windows, Thief playing, 2 runs each under load: 72 Hz
    // 85 updates/s, 76.6 % of a core for the process; the display's rate 134/s, 75-93 % (message thread +7, GPU driver
    // +2 points). LYNX_TOOLBAR_HZ=<n>: another cap (72 = before round 190kr), for A/B measurements.
    bool toolbarFrame (double nowMs);
    static double toolbarHz()
    {
        static const double hz = [] {
            const auto v = juce::SystemStats::getEnvironmentVariable ("LYNX_TOOLBAR_HZ", {}).getDoubleValue();
            return v >= 10.0 ? juce::jmin (v, 1000.0) : 170.0; // (170: FrameTicker's own cap, the display's rate up to 170 Hz)
        }();
        return hz;
    }
    ui::FrameTicker toolbarFrames { *this, [this] (double ms) { return toolbarFrame (ms); }, toolbarHz() };
    int meterTicks = 0;
    std::int64_t syncLightBeat = std::numeric_limits<std::int64_t>::min(); // round 190ld: FL's MIDI Sync light
    juce::String driverTipType; // the device type the ASIO suggestion was worked out for

    // hint bar: what the control under the mouse does, its live value, and markers for
    // "can be automated" and "has a right-click menu"
    ui::HintBar hintBar;
    ui::TweakReadout tweakReadout; // FL's Tools › Last tweaked, at the hint bar's right end (round 162d)
    void refreshTweakReadout();
    void updateHoverValue (juce::Component* hovered, const ui::Hint& hint, bool live, std::optional<juce::Point<float>> mouseAt);
    int tweakTicks = 0;
    void placeHintBar (juce::Rectangle<int> row); // the hint bar and, at its right end, the last-tweaked read-out
    bool hintsFrozen = false; // --snapshot: keep the hint that was set
    juce::String idleHint() const;

    // (round 190hd) a line of the start-up trace when made: where the main window's construction goes
    struct StartupStep
    {
        explicit StartupStep (const char* step) { if (startupMark != nullptr) startupMark (step); }
    };
    StartupStep stepMembers { "  window: toolbar and the other members" };
    ChannelRackComponent rack;
    ChannelRackViewport rackViewport { rack };
    StartupStep stepRack { "  window: channel rack" };
    PianoRollComponent pianoRoll;
    StartupStep stepPianoRoll { "  window: piano roll" };
    PlaylistComponent playlist;
    PatternPicker picker { engine, playlist };
    PlaylistArea playlistArea { picker, playlist };
    RoutingCablesView routingCables { engine, playlist }; // issue #292 (round 190sw)
    StartupStep stepPlaylist { "  window: playlist" };
    layoutstyle::Style layoutStyle = layoutstyle::Style::pattern;
    layoutstyle::SettingsReader startStyle; // the style saved in the UI settings (applied when the window is ready)
    // round 190ch: the docked Lyrics / Notes panel (made when first shown) and the ones living in tool windows
    std::unique_ptr<juce::Component> lyricsDock;
    // round 190lx (DS-42): the Simple layout's Loops dock on the right (BandLab's Sounds panel)
    std::unique_ptr<juce::Component> loopsDock;
    void showLoopsDock();
    void hideLoopsDock();
public:
    bool isLoopsDockShowing() const { return loopsDock != nullptr && loopsDock->getParentComponent() != nullptr; }
    juce::Component* showLoopsDockForSnapshot() { showLoopsDock(); return loopsDock.get(); }
private:
    juce::Component::SafePointer<juce::Component> lyricsWindowPanel, referenceMatchPanel;
    std::unique_ptr<juce::Component> notesDock; // round 190tj: the docked Notes window (made when first shown)
    juce::Component::SafePointer<juce::Component> notesWindowPanel; // (and the one in its own window)
    std::unique_ptr<NotesPanel> makeNotesPanel (bool floating);
    void refreshSongNotes(); // the song changed: the panels above follow
    bool lanesBeforeClipLaunch = false; // the Automation lanes setting to go back to
    void addLayoutStyleItems (juce::PopupMenu& menu);
    void addLiveEditItems (juce::PopupMenu& menu); // round gap190og (deviceview-0012): Live's Cut / Copy / Paste / Duplicate / Delete
    std::unique_ptr<juce::Component> clipGridView, clipGridSwitch; // made when Clip-launch workflow is first chosen (round 181a)
    // round 190ef: the map modes' overlay and Mapping Browser (made when a map mode is first switched on), and the
    // computer keys held that fired a key mapping (their release fires it again)
    std::unique_ptr<mapmode::Overlay> mapOverlay;
    std::unique_ptr<mapmode::MappingBrowser> mappingBrowser;
    std::vector<int> heldMappedKeys;
    std::vector<RemoteAction> heldCrossfaderSpots; // round 190kc: the crossfader positions whose mapped key / note is down
    bool mapKeyPressed (const juce::KeyPress& key);
    void layoutMapMode();
    void syncClipLaunchSwitches();
    std::unique_ptr<SimpleWorkflow> simpleWorkflow; // made when Simple workflow is first chosen (round 184a)
    std::unique_ptr<DetailView> detailView; // made with the grid (round 183a); never in Pattern workflow
    void makeDetailView();
    void toggleHotSwap (const hotswap::Target& target); // round 190ce (core/HotSwap.h)
    // Slice 2: the Piano roll docked in the detail view's Clip page (its panel lets go of it meanwhile)
    bool pianoRollDocked = false;
    std::pair<int, int> dockedNotesShown { -1, -1 }; // round 190uq: the pattern / channel the docked Piano roll last scrolled to
    juce::Component* dockPianoRoll (int pattern);
    void pianoRollPanelWillShow (Panel panel);
    void undockPianoRoll();
    bool pianoRollOpen() const; // (round 192e)
    bool pianoRollKeysHere() const; // the docked Piano roll was clicked last: the keys are its own
    struct DockClickWatcher final : juce::MouseListener
    {
        std::function<void (const juce::MouseEvent&)> down;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (down != nullptr)
                down (e);
        }
    };
    DockClickWatcher dockClickWatcher; // a global listener only while the Piano roll is docked
    // round 190fc (H2): after a click in the Simple window the main window keeps the keys (MainComponent.cpp)
    struct SimpleClickKeys final : juce::MouseListener
    {
        std::function<void (juce::Component*)> up;
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (up != nullptr)
                up (e.eventComponent);
        }
    };
    SimpleClickKeys simpleClickKeys; // (its `up` is set in the constructor)
    void simpleClickEnded (juce::Component* clicked);
    bool pianoRollDockActive = false;
    bool runDetailAction (const std::string& id);
    void openGridClip (int track, int scene);
    void addRackSelectionItems190ta (juce::PopupMenu& menu, bool second); // round 190ta: FL's Channel rack menu selection items
    MixerComponent mixer;
    StartupStep stepMixer { "  window: mixer" };
    BrowserComponent browser;
    StartupStep stepBrowser { "  window: browser" };
    Workspace workspace; // after the panels' contents: it is destroyed first
    updater::UpdateBar updateBar; // "LYNX SHARE x.y.z is available" under the toolbar (round 166b)
    // round 190zb_b (audit J-safeStart be1c9f): "Safe start: ..." with Restart normally, for the whole safe session
    std::unique_ptr<SafeStartBar> safeStartBar;
    juce::Label remoteControlBar;
    // issue #232 stage 2 (round 190nz): "<device> plays in another LYNX SHARE window" under the toolbar, with "Make this
    // window the one that plays" (ui/WindowAudio.h); the Window menu while other LYNX SHARE windows are open
    windowaudio::Bar windowAudioBar;
    std::unique_ptr<windowaudio::Link> windowAudio;
    juce::PopupMenu windowMenu();
    std::unique_ptr<juce::Component> danceStage; // the dance channels' dancers over the workspace (ui/DanceView.h, round 165e)

    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::File demoSaveTarget; // round 190pl (--demo file.save): the file the next Save as... writes without its file dialog
    juce::File currentFile;
    juce::File saveChoiceForCheck;       // round 190sq: the save dialog's answer, given by a check (no dialog)
    juce::File saveWindowFolderForCheck; // round 190ue: the Save as window's Location for a new project in a check
    juce::String saveDialogTitleForCheck; // round 190sq: the last save dialog's title
    juce::File importedFlpFile; // the .flp the current project was imported from (until another project is opened)
    // round 190zc (C-playlist ebbd49, C-detailView e8f28f; decision D1 a): the project file the views on screen belong to,
    // and its views kept per user (ui/ProjectViewState.h, project-views.json), never in the project file
    juce::File viewProjectFile;
    void rememberProjectView();
    void restoreProjectView (const juce::File& project);
    juce::String importedSuffix; // " (imported from FL Studio)" in the title until saved as .lynx
    juce::String importedFileName; // round 190xw: that file's name ("Ookay - Thief.flp"), for the Simple save status
    juce::String projectName; // suggested name for export (also from an imported .flp)
    juce::String startupOutcome; // issue #433 (round 190vu): what openStartupProject did (startupOutcomeForCheck)
    HeldNotes heldKeys; // notes the typing piano is playing (tag: the key code)
    bool wasForeground = true; // (the Plugin database folder is read again when LYNX comes back to the front: issue #104)
    // (issue #541: this window saw LYNX in front, and closeTransientPopupsForAppChange ran for this time out of front)
    bool popupsFrontSeen = false, popupsClosedForLeave = false;
    // round 190bf: the Plugin database folder's watcher (core/FolderWatcher.h); its thread only posts to this one
    std::unique_ptr<folderwatch::Watcher> pluginDatabaseWatcher;
    struct TemplatesListener; // (round 192b: a templates folder said something else than the last known list)
    std::unique_ptr<TemplatesListener> templatesListener;
    void readPluginDatabaseAgain();
    // Online Sessions P2 (round 169b): the live session (last: it ends, and tells the others, before anything goes)
    std::unique_ptr<LiveSessionManager> live;

    // round 190np: onboarding (destroyed first: the hint is a child of the Playlist or the grid, the cards of the window)
    onboarding::State onboard;
    onboarding::Context onboardCtx;
    onboarding::TipGate tipGate;
    bool onboardingOn = false; // the real window (or a shot that asked for it)
    int onboardingTicks = 0;
    int metronomeHintClick = -1, metronomeHintProject = -1; // (the hint is rebuilt only when these change)
    bool mixerAfterFirstTrack = false; // the timeline group's Mixer: shown with the first track
    bool welcomeUpdates = true; // the welcome card's "Check for updates automatically" as last answered (issue #233)
    std::unique_ptr<onboardui::Next3Card> next3Card;
    std::unique_ptr<onboardui::TipCard> tipCard;
    juce::Component::SafePointer<juce::Component> tipAnchor;
    std::unique_ptr<onboardui::EmptyHintCard> emptyHint;
    void loadOnboarding();
    void saveOnboarding();
    void placeOnboardingCards();
    void updateEmptyHint();
    void onboardingTick(); // (from the window's timer, only while the Next-3 card shows)
    // round 190qx: one gentle tip the first time the Mixer, the Piano roll, the Tracker, the Device view or an automation
    // lane shows (checked twice a second while one of them is still to come; nothing once all were shown)
    bool maybeShowWindowTip (onboarding::Tip tip, juce::Component* window);
    juce::Component* guideAnchor (howto::Window w);
    void showWhatsNewNotice();
    juce::StringArray whatsNew (const juce::String& running, const juce::String& lastSeen, bool force);
    void addLayoutStyleSubmenu (juce::PopupMenu& menu, bool flExact); // round 191u (c2): View's "Layout: <name>" or 0.1.34's "Layout style"
    void showChangedDefaultsNotice(); // round 190zb_b (audit J-profile 244538)
    void windowTipTick();
    bool windowTipsPending() const noexcept;
    int windowTipTicks = 0;
    bool tipInsideAnchor = false; // (a window tip sits inside its window's top-right corner)
    void next3Act (onboarding::Item item);
    void checkRecordTip(); // Record (audio) with no input to record from: one tip

    // round 190pm (P23): the Touch mode suggestion (the first finger seen on any window of the app)
    struct TouchWatcher final : public juce::MouseListener
    {
        explicit TouchWatcher (MainComponent& o) : owner (o) {}
        void mouseDown (const juce::MouseEvent& e) override;
        MainComponent& owner;
    };
    TouchWatcher touchWatcher { *this };
    // issue #498 (round 190xm, LYNX extra core/WorkClock.h): when the mouse last moved or clicked anywhere in LYNX (a key in
    // the main window counts too); the working time pauses after 5 minutes without one when the extra is on
    struct WorkInput final : public juce::MouseListener
    {
        double lastMs = juce::Time::getMillisecondCounterHiRes();
        void mouseMove (const juce::MouseEvent&) override { lastMs = juce::Time::getMillisecondCounterHiRes(); }
        void mouseDown (const juce::MouseEvent&) override { lastMs = juce::Time::getMillisecondCounterHiRes(); }
        void mouseDrag (const juce::MouseEvent&) override { lastMs = juce::Time::getMillisecondCounterHiRes(); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override { lastMs = juce::Time::getMillisecondCounterHiRes(); }
    };
    WorkInput workInput;
    // issue #515 (round 190zn-B, ui/StaleDrag.h): on X11 a drag whose release the window manager took ends at once
    ui::staledrag::Guard staleDragGuard;
    double workClockCheckedMs = 0.0;
    void workClockTick();
    std::unique_ptr<juce::Component> touchSuggestion;
    bool touchMadeLarge = false; // Touch mode switched Large controls on (and switches them off again)
    void hideTouchSuggestion();
    void placeTouchSuggestion();

    // round 190vg: the Tools guide (declared last: it goes first, while the panels it points at still exist)
    std::unique_ptr<toolsguide::Guide> toolsGuide;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace lynx
