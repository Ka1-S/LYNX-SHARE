#pragma once

#include <array>
#include <atomic>

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ActivityLight.h"
#include "core/HeldNotes.h"

#include "core/RackOps.h"
#include "core/RackAutomation.h"
#include "core/RackGroup.h"
#include "core/RackZip.h"
#include "engine/AudioEngine.h"
#include "ui/TimerWhileShowing.h"
#include "ui/DragSongWatch.h"
#include "ui/FrameTicker.h"
#include "ui/AccessibilityLynx.h" // (round 190zg-b, K-a11yScreenReader d5a8e4)
#include "ui/MenuKey.h" // (round 190yv, K-a11yKeyboard 4d044a)
#include "ui/ValueControl.h"
#include "ui/WrapperMenu.h"

namespace lynx
{
// The menu name of an FL instrument engine (core/NativeEngines.h, round 142, issue #5; the generator menus list them
// through quickpick::generatorEntries) ("(beta)", "(requires FL Studio)")
juce::String flEngineName (const natives::InstrumentEngine& e);

// FL-style Channel Rack: one row per channel with mute, pan, volume, mixer insert, name, selector
// and the step grid of the current pattern.
//  - steps: left click turns on (drag paints), right click erases
//  - name (channel button): click opens/closes the channel's editor (plugin window or settings),
//    closing the previously opened one unless Alt is held (or "keep editors open" is on);
//    Ctrl+click auditions; double click opens the Piano Roll; right click opens the channel menu;
//    dragging it up/down reorders the selected channels
//  - selector: click selects one row, Ctrl+click or right click toggles, Shift+click selects a range,
//    double click selects all; left-drag selects a range, right-drag adds the rows it crosses.
//    The selection receives MIDI input and is what the keys act on
//  - knobs, route box: the shared control contract (ui/ValueControl.h), with a value read-out while
//    dragging; double-click on the route box opens the Mixer at that insert
//  - everything under the mouse is highlighted and described in the hint bar
//  - dropping an audio file onto a row turns the channel into a sampler
class ChannelRackComponent final : public juce::Component,
                                   public juce::FileDragAndDropTarget,
                                   public juce::DragAndDropTarget,
                                   public ui::HintSource,
                                   public ui::ContextMenuTarget,
                                   private juce::ChangeListener,
                                   private juce::Timer
{
public:
    // round 190yv (a11yKeyboard 4d044a): Shift+F10 / the Menu key: the selected channel's menu at its channel button (a
    // selected automation clip row's menu at its row); false when nothing is selected
    bool openContextMenuFromKeyboard() override;
    juce::PopupMenu contextMenuForPalette (juce::String& title) override; // round 190zg-b (K-a11yKeyboard 8571de)
    // round 190yl (C-channelRack b0de49): "\t" + the key map's key of an action id for a menu row (MainComponent sets it,
    // as for the Piano roll and the Playlist); unset: the default key given
    static inline std::function<juce::String (const std::string& id)> shortcutText;
    static juce::String menuKey (const std::string& id, const char* defaultKey)
    {
        return shortcutText ? shortcutText (id) : juce::String ("\t") + defaultKey;
    }
    // round 190qr (--selftest issues190qr, #279): the steps shown for the pattern and an off step's colour
    int numStepsForSnapshot() const { return numSteps(); }
    juce::Colour stepOffForSnapshot (int step) const { return stepOffAt (step); }
    // LYNX extra (on by default; Options › General "Playhead column in the Channel Rack"): a soft highlight of the
    // playing step's column under every row's steps, and the first step of each bar marked on the playing-step strip
    static inline std::atomic<bool> playheadColumn { true };
    // LYNX extra (on by default; Options › General "Steps use channel colour"): a lit step in its channel's colour
    // (themes::litStepColour); FL's steps stay white / pink ("Colorful channel controls" only colours the insert box)
    static inline std::atomic<bool> stepsChannelColour { true };
    // FL's rack option "Show complete piano roll preview" (feedback 190bm): a row's miniature shows the whole pattern
    // in the visible width when the pattern is longer than the rack shows; off: step-aligned, it scrolls with the steps
    static inline std::atomic<bool> completePreview { true };
    // round 190y6 (--selftest round190y6): a step of a row on its own grid, the rate box, the side columns' width
    juce::Rectangle<int> rowStepBoundsForTests (int row, int step) const { return rowStepBounds (row, step); }
    juce::Rectangle<int> rateBoxBoundsForTests (int row) const { return rateBoxBounds (row); }
    bool rateColumnShownForTests() const { return rateColumnShown(); }
    juce::PopupMenu rateMenuForTests (int row) { return rateMenu (row); }
    explicit ChannelRackComponent (AudioEngine& engine);
    ~ChannelRackComponent() override;
    void visibilityChanged() override;

    std::function<void()> onOpenPianoRoll;
    // round 190ob: the channel menu's "Edit in tracker" (the main window opens the Tracker on the channel's track) and
    // the key an action has now, for the menu's items ("" = none)
    std::function<void (int channel)> onOpenTracker;
    std::function<juce::String (const char* actionId)> actionKeyText;
    // FL's piano roll preview (manual "Channel Rack › Piano roll preview", round 190mk DE-33): "Left-click the preview to
    // show/hide the Piano roll window"; "Right-Click to open the Piano roll centered on the notes clicked" (the tick)
    std::function<void (int row)> onPreviewClick;
    std::function<void (int row, double tick)> onPreviewRightClick;
    std::function<void (int)> onOpenMixerInsert; // double-click on a route box: show the Mixer at that insert

    // Settings > "Keep channel editors open": opening an editor never closes the previous one.
    static bool keepEditorsOpen;
    // FL's "Select first channel with notes when the pattern changes" (Settings › General; REA round 167j §5)
    static bool selectFirstChannelWithNotes;
    // FL's Settings › General › "Auto select linked modules" (AutoSelectBox, on; round 187a): a focused channel or
    // plugin window selects its channel and mixer track, and selecting one channel selects its mixer track
    static bool autoSelectLinked;
    // FL's Channel Rack option "Mute removed steps": turning a step off mutes its note instead of deleting it
    static bool muteRemovedSteps;
    // FL 2026's Channel rack menu › Options › "Show mixer track selectors" (Alt+M; round 190ld, DE-26): the mixer track
    // number box beside each channel's knobs; off = the column goes. Saved ("rackMixerSelectors")
    static inline bool showMixerSelectors = true;
    // FL's Channel rack menu › Options › "Channel name alignment" (round 190kd): Left / Center (FL's default: Center)
    static bool nameAlignLeft;
    // FL's Options › "Show a mute button on the piano roll preview" (on; round 190mk, DE-33): saved ("rackPreviewMute")
    static inline bool previewMuteButton = true;
    // FL's Options › "Focus selected channel on playback" (round 190zg-b, rack-0117; FLEngine_x64.dll's SSAutoScrollOnPlayback,
    // off; captures fl28c.png): while playing, the rack scrolls so the first selected channel's row is in view (8 px
    // around it), at the start and when the selection moves. Saved ("rackFocusOnPlayback"), not in the project
    static inline bool focusOnPlayback = false;
    // FL's Options › "Auto resize" › Off / Minimum height / Maximum height (radio), Resize now (round 190zg-b, rack-0101..0104;
    // FLEngine_x64.dll's SSAutoResize = 1, captures fl28c.png / fl29-31-rack-submenus.png): Minimum height (FL's default
    // and LYNX's way so far) fits the rack's window to its rows when channels come or go; Maximum height gives it the
    // desktop's height; Off leaves it as sized. Saved ("rackAutoResize"), not in the project
    enum AutoResize { autoResizeOff = 0, autoResizeMinimum = 1, autoResizeMaximum = 2 };
    static inline int autoResize = autoResizeMinimum;
    bool revealRowForCheck (int row) { return revealRow (row); }
    // FL's Options › "Zip selected" (Alt+Z) / "Unzip all" (Alt+U) (round 190mk, DE-38; core/RackZip.h): zipped
    // channels show as bars in a half-row strip; a right-click on a bar unzips that channel (FL's manual)
    void zipSelected();
    void unzipAll();
    void unzip (int row);
    bool zipStripForSnapshot (int row, juce::Rectangle<int>& strip) const; // (the strip a zipped row is in)
    int rowTopForSnapshot (int row) const { return rowY (row); }
    // round 190ut (issue #390): the centres of a channel's mute switch, pan and volume knobs (--round190uttest)
    juce::Point<int> muteSwitchForTests (int row) const;
    juce::Point<int> panKnobForTests (int row) const;
    juce::Point<int> volumeKnobForTests (int row) const;
    // round 191p: a row's two knobs where they are painted (`automation`: the MIN / MAX knobs of an automation clip's row)
    juce::Rectangle<int> knobsForTests (int row, bool automation) const { return automation ? knobsBounds (Area::autoMin, Area::autoMax, row) : knobsBounds (Area::pan, Area::volume, row); }
    juce::Rectangle<int> routeBoxForCheck (int row) const { return controlBounds (Area::route, row); } // (round 190tv)

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    ui::Hint hintAt (juce::Point<int> position) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    // a file dragged over the rack (FL's marks): the channel the drop goes into (its name button outlined), or a new
    // channel below the last one (a line under it)
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragMove (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    static constexpr int noDrop = -1, newChannelDrop = -2;
    int fileDropRowForSnapshot() const noexcept { return fileDropRow; }
    bool shiftDropForTests = false; // (a test's drop "with Shift held": FL's import without the window)
    // a .mid dropped below the channels: FL's full "Import MIDI data" window (MainComponent::importMidiFileWithWindow)
    std::function<void (const juce::File&)> onImportMidiFile;

    // files dragged from the LYNX browser
    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDropped (const SourceDetails& details) override;

    // Keyboard actions (the key map's rack.* actions)
    void selectRelative (int delta, bool extend);
    void selectAll();
    bool moveSelected (int delta);
    const std::vector<int>& selectedAutomationRows() const noexcept { return autoSelected; } // (round 190ow; tests, routes)
    void clickAutomationSelectorForSnapshot (int automation, bool add); // (round 190ow: the shot route's selection)
    void cloneSelected();
    void deleteSelected();
    // FL's Cut / Copy / Paste of the selected channels' steps and notes in the current pattern (Ctrl+X / C / V)
    void cutSelected();
    void copySelected();
    void pasteSelected();
    // issue #366 (round 190tp): Ctrl+V's files copied in the file manager, as new channels (a drop below the channels);
    // false when LYNX's own clipboard pastes instead (core/OsPaste.h)
    bool pasteSystemFiles();
    // issue #232 stage 2 (round 190nz, LYNX extra): the selected channels themselves (instrument, plugin state, sample)
    // copied, also for another LYNX SHARE window, and pasted as new channels below the selection
    void copyChannels();
    void pasteChannels();
    static bool canPasteChannels();
    void sendSelectedToInserts();
    void toggleMute (int channel);
    void toggleSoloLock (int channel); // FL: Shift+click on the mute switch (round 190ih)
    // round 190ih (--details190ihshot): a channel's activity light at `level` (0 … 1) without a note
    void setActivityForSnapshot (int row, float level)
    {
        if (row >= (int) activityLights.size())
            activityLights.resize ((std::size_t) row + 1);
        if (row >= 0)
            activityLights[(std::size_t) row].level = level;
        repaint();
    }
    void solo (int channel);
    void setSwingMixOfSelected (int channel); // "Swing mix..." (type a value for the selected channels)

    // Workflow P2: step graph lanes, fills, rotation and organisation
    void toggleGraphLanes();
    // Piano-roll view: every row shows its notes as a miniature (a click opens them in the Piano Roll) instead of
    // the step buttons; FL's "step sequencer / piano roll overview" switch in the rack's title bar.
    void setPianoRollView (bool on);
    bool isPianoRollView() const noexcept { return pianoRollView; }
    bool areGraphLanesShown() const noexcept { return graphLanes; }
    // Round 190ce (hot-swap, core/HotSwap.h): the Browser replaces the linked channel's instrument or sample through
    // the rack's own paths (its editor closes first; a sample loads as a drop on the channel does).
    void closeEditorForHotSwap (int channel) { closeEditor (channel); }
    void assignSampleForHotSwap (int channel, const juce::File& file) { assignSample (channel, file); }
    juce::PopupMenu getChannelMenuForSnapshot (int channel) { return buildChannelMenu (channel); }
    juce::Rectangle<int> stepBoundsForTests (int row, int step) const { return stepBounds (row, step); } // (--undogesture190jv)
    // round 190in (R8): the channel's items of FL's wrapper ▸ menu (the channel and plugin windows ask through
    // channelWrapperItemsHandler)
    void fillWindowMenu (int channel, wrappermenu::Spec& spec);
    // the window a new generator opens with (round 190dx: the Playlist's new instrument tracks use it too)
    void openGeneratorWindow (int row, InstrumentKind kind) { openNewGenerator (row, kind); }
    ui::Hint getChannelHintForSnapshot (int channel); // the hint of the channel's name button (--freezetest)
    void setGraphLevelForSnapshot (int level) { graphLevel = level; graphLanes = true; updateSize(); repaint(); }
    // round 190lx (DE-31): where step `step`'s column sits at `value` in the graph lane (for synthetic mouse events)
    juce::Point<int> laneSpotForSnapshot (int step, float value) const;
    void rotateSelected (int steps);
    void fillSelected (int every);
    void showEuclideanFill (int channel);
    std::unique_ptr<juce::Component> makeEuclideanPanel (int channel); // the window's content (also for --snapshot)
    void sortChannels (ChannelSort by);
    void selectUnused();
    // Round 190vt (QW-F5): FL's Channel menu "Create layer with selected channels" (ChanCreateLayerMenu): a Layer channel after
    // the last selected one, the selected channels its children, selected; one undo step. Returns its index (−1: none selected).
    int createLayerWithSelected();

    // FL's Channel Rack looping (round 165f-rack): the title bar's Loop button switches the current pattern's looping
    // on or off; its menu picks the loop type and burns the loops. Burn MIDI writes what a channel plays as notes.
    void toggleLooping();
    bool isLoopingOn() const;
    void showLoopMenu (juce::Component* target);
    void burnLoops (bool selectedOnly);
    void burnMidi (int channel, bool toNewPattern);

    // Adds a channel at the end (routed to a free insert), selects it and, for plugins, opens its window.
    int addChannel (ChannelDef channel, bool openEditor, int insert = -1); // insert: see addChannelRouted

    // Loads `file` into the selected sampler channel (Browser: Enter, Shift+Up/Down). Returns false when
    // the selected channel cannot take a sample.
    bool loadSampleIntoSelected (const juce::File& file);

    // Opens or closes the channel's editor (plugin window or settings window; built-in drums and audio
    // clips have none). `keepOthers`: don't close the previously opened editor.
    void toggleEditor (int channel, bool keepOthers);
    void showEditor (int channel) { if (! isEditorOpen (channel)) toggleEditor (channel, true); } // (round 190my: opens it, never closes)

    void updateSize();

    // Width that shows the controls and at most `maxSteps` steps (the panel scrolls for longer patterns).
    int widthForSteps (int maxSteps) const { return gridLeft() + juce::jmin (numSteps(), maxSteps) * stepWidth + 8; }
    int naturalWidth() const { return gridLeft() + numSteps() * stepWidth + 8; } // without the ghost steps

    // The menu of instruments and plugins to add as a new channel (also the toolbar's plugin picker).
    void showAddChannelMenu (int insertAt = -1);
    // The same items into `menu` (also the main window's Add menu, REA round 139).
    void addInstrumentItems (juce::PopupMenu& menu, int insertAt);
    // a new channel playing `c` at the end (insertAt < 0) or at a row, selected and its window opened, as the + menu adds one
    // (round 191u: also the command palette's instrument rows)
    void addGeneratorChannel (ChannelDef c, int insertAt = -1);
    std::function<void()> onGeneratorAdded; // round 191u (f1): an instrument was added from the menus (the "Did you know" count)

    // Channel filter groups (FL's "All" dropdown in the rack's title, REA round 104): -1 shows every channel,
    // otherwise only the channels of that group (Song::channelGroups). New channels join the group shown.
    int getFilterGroup() const noexcept { return filterGroup; }
    void setFilterGroup (int group);
    void stepFilterGroup (int direction); // round 190ld: FL's Page Up / Page Down
    // round 190ld (DF-118): FL's wrapper Channel column, Save channel state as... / Browse channel states
    void saveChannelState (int channel);
    void openChannelState (int channel);
    static juce::File channelStateFolder();
    juce::String filterName() const;
    void showFilterMenu (juce::Component* target);
    void rename (int channel); // "Rename and color..." (F2; issue #201: a new colour goes to every selected channel)
    void transposeSelected(); // FL's "Transpose selected..." (round 190ri): the selected channels' notes in the current pattern
    void groupSelected (); // "Group selected..." (Alt+G): the selected channels go into a new, named group
    void moveSelectedToGroup (int group); // -1 = no group
    bool isShown (int row) const;          // not hidden by the filter
    std::function<void()> onFilterChanged; // the title shows the filter's name and the graph editor's state

    // (round 190qw: FL's pitch in the Soft look too, whose plates and steps are drawn slimmer inside it: a variable row
    // height cost +1 % instructions on the rack's playhead-column frames, over the paint gate)
    static constexpr int rowHeight = 30;
    static constexpr int muteWidth = 26;
    static constexpr int knobWidth = 28;
    static constexpr int routeWidth = 30;
    // FL's Options › "Channel button width" (round 190mk, DE-39; capture 190mk A2.1): 100 / 200 / 300 / 400 %, Custom (a
    // percentage), Size to fit (0 here). FL's button is 80 px at 100 % and 332 px at 400 % (+84 px per 100 %); LYNX's 150 px
    // button grows in the same proportion. Saved ("rackButtonWidth")
    static inline int nameWidth = 150;
    static inline int buttonWidthPercent = 100;
    // round 190zg-b (rack-0183): FL's splitter drags it from 77 to 346 px of its 84 (92 % to 412 %); the menu's stops stay
    static constexpr int minButtonPercent = 92, maxButtonPercent = 412;
    static int widthForPercent (int percent) noexcept { return juce::roundToInt (150.0 * (1.0 + 1.05 * (juce::jlimit (minButtonPercent, maxButtonPercent, percent) / 100.0 - 1.0))); }
    void setButtonWidth (int percent); // 0 = size to fit the longest name
    static constexpr int selectWidth = 12;
    static constexpr int stepWidth = 18; // (round 190io, FM-11: FL's keycap pitch is 16, LYNX 18; was 22)
    void openChannelPluginWindow (int channel) { openPluginWindow (channel); } // (round 190oa: a project's windows reopened)

private:
    // autoName / autoRow (round 190oo, PAT-7): an automation clip row's button / the rest of it; `row` is then the
    // automation's index (Song::automations), never a channel
    // round 190ow (DE-123): its mute light, MIN / MAX knobs, selector and steps
    enum class Area { none, mute, pan, volume, route, name, select, grid, addRow, laneLevels, lane, loop, zipped, autoName, autoRow,
                      autoMute, autoMin, autoMax, autoSelect, autoStep, rate };
    static bool isAutomationArea (Area a) noexcept
    {
        return a == Area::autoName || a == Area::autoRow || a == Area::autoMute || a == Area::autoMin || a == Area::autoMax
               || a == Area::autoSelect || a == Area::autoStep;
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    // round 190zg-b (K-a11yScreenReader d5a8e4; ui/RackAccessibility190zg.inc): the rows' stand-ins for a screen reader,
    // made only once one asks for the rack
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    bool a11yOn = false;
    std::vector<std::unique_ptr<a11y::Proxy>> a11yRows;
    void syncA11yRows();
    int focusShownFor = -2; // (rack-0117: the channel last brought into view while playing; -2: not playing)
    void followSelectedOnPlayback();
    bool revealRow (int row); // scrolls the rack's viewport so the row (8 px around it) shows; true when it scrolled
    bool validChannel (int row) const;
    a11y::Value a11yValue (Area area, int row);
    // the playing step (and the selectors' hit flashes), at the display's refresh (round 174e; was the 30 Hz timer)
    bool playheadFrame (double nowMs);
    void followPlayhead();

    Area areaAt (int x, int y, int& row) const;
    void moved() override;
    int stickyX = 0; // how far the viewport scrolled the rack sideways (the controls column stays in view)
    int numSteps() const;   // the pattern's steps
    // issue #279 (round 190qr): the steps of a beat (16 / the song's denominator), FL's colour groups, and an off step's colour
    int stepGroup() const;
    juce::Colour stepOffAt (int step) const;
    int shownSteps() const; // plus FL's ghost steps: the free width after the pattern's end (issue #11)
    int ghostSteps = 0;
    // channel looping: the row's loop point in steps (0: the row doesn't loop), the advanced controls' column (FL's
    // LoopWP: at the right edge of the visible rack) and its loop point menu
    int loopStepsOf (int row) const;
    bool advancedLoopShown() const;
    static constexpr int loopColumnWidth = 44;
    juce::Rectangle<int> loopBoxBounds (int row) const;
    void paintLoopColumn (juce::Graphics& g);
    void showLoopPointMenu (int row);
    void setLoopPoint (int row, int setting);
    int loopDragRow = -1, loopDragStart = 0;
    float loopDragY = 0.0f;
    // Issue #451 (round 190y6, core/RowGrid.h): a row's own step length. Its steps are cells at their real duration
    // (stepWidth per 1/16), its loop point counts them. rowUnit = its length in ticks (FL's 240 for every other row).
    int rowUnit (int row) const;
    bool ownRateRow (int row) const { return rowUnit (row) != ticksPerStep; }
    int rowStepAt (int row, int x) const;              // the row's step under x (its own grid; FL's step otherwise)
    int gridStepAt (int row, int x) const;             // the same, a loop repeat mapped to the step it repeats
    int rowPatternSteps (int row) const;               // the row's steps in the pattern (numSteps() for FL's step)
    int rowShownSteps (int row) const;                 // ... and in the ghost steps after it (shownSteps())
    juce::Rectangle<int> rowStepBounds (int row, int step) const;
    void paintRateRow (juce::Graphics& g, int row, const Pattern& pattern, bool selected, juce::Colour stepOn, juce::Rectangle<int> clip);
    // the step-length column (LYNX extra): left of the loop column, shown with it or while a row has a length of its own
    bool rateColumnShown() const;
    static constexpr int rateColumnWidth = 58;
    int sideColumnsWidth() const;                      // the loop + step-length columns at the right edge (0: none)
    juce::Rectangle<int> rateBoxBounds (int row) const;
    void paintRateColumn (juce::Graphics& g);
    juce::PopupMenu rateMenu (int row);
    void showRateMenu (int row);
    void setRowRate (int row, int ticks);
    double playheadTicks = -1.0;                       // the playing position in the pattern (ticks; −1 stopped)
    std::uint64_t rateCellsKey = 0;                    // the playing cells of the rows with their own length
    void parentSizeChanged() override { updateSize(); repaint(); } // (the fitted miniatures follow the visible width)
    int nameLeft() const noexcept { return muteWidth + 2 * knobWidth + (showMixerSelectors ? routeWidth : 0) + 2; }
    int selectLeft() const noexcept { return nameLeft() + nameWidth + 4; }
    int gridLeft() const noexcept { return selectLeft() + selectWidth + 8; }
    juce::Rectangle<int> rowBounds (int row) const;
    juce::Rectangle<int> previewMuteBounds (int row) const; // (round 190mk: the preview's round mute button)
    int pinnedAddRowTop() const;    // round 192c: the add row at the view's lower edge, or -1
    void paintRows (juce::Graphics& g);
    void keepSelectedClearOfAddRow();
    int clearedFor = -1; // (the selected channel keepSelectedClearOfAddRow last looked at)
    int rowY (int row) const;       // top of a row (rows below the graph lane and the automation clip rows shift down)
    int baseRowY (int row) const;   // the same without the automation clip rows (round 190oo)
    // FL's automation clip channels (round 190oo, design review 2 PAT-7; core/RackAutomation.h): the automation clips' rows
    // between the channel rows, in the rack's order, while the filter shows them (empty: none, the code paths as before);
    // autoBefore[k] = how many of them sit above channel row k (k = the channel count: the "add channel" row)
    std::vector<rackauto::Row> autoRows;
    std::vector<int> autoBefore;
    void refreshAutomationRows();
    int automationRowTop (int i) const; // i: index into autoRows
    int automationRowAt (int y) const;  // index into autoRows of the row under y, -1 none
    juce::Rectangle<int> automationRowBounds (int automation) const;
    void paintAutomationSteps (juce::Graphics& g, juce::Rectangle<int> clip);
    void paintAutomationButtons (juce::Graphics& g, juce::Rectangle<int> column);
    // one row's controls and button at row top `y` (round 190pb: also into the row's cached picture, at y 0). `curves`:
    // the mute light, the curve glyph and the name (ellipses and squeezed glyphs: their outlines depend on where they are
    // drawn in float precision, so they are drawn straight over the picture); `rest`: the knobs, the button's plate and
    // the selector's slot
    void paintAutomationButton (juce::Graphics& g, int automation, int y, bool curves, bool rest);
    void paintAutomationSlot (juce::Graphics& g, int automation, int y); // (drawn straight: selected / hovered / playing, round 190ow)
    // Round 190pb (rollup 0.1.31 step-5 paint regression: Patience's Channel rack +44 % instructions a frame, its automation
    // clip rows): each row's controls column as one opaque picture on the column's background, made again when anything
    // it shows changes (the key: the name, the colour, the hover, the layout, the palette, the font, the display scale);
    // a frame copies it and draws the mute light and the curve glyph over it. Drawn straight where the display scale is
    // not whole (as the idle step strips).
    struct AutoRowPicture
    {
        std::uint64_t key = 0;
        juce::Image image;
    };
    std::vector<AutoRowPicture> autoRowPictures; // [index into autoRows]
    // (round 190pb) the automation rows' idle steps, the same in every row: one picture of the row's strips on the rack's
    // background, copied once a row (it was ~13 strip blits a row on Patience's 100-step patterns)
    AutoRowPicture autoStepsPicture;
    void showAutomationMenu (int automation);
    // round 190ow (PAT-7 rest, DE-123): the automation clip rows in the rack's selection, their steps, mute light and
    // knobs. The selected rows (Song::automations indices, sorted); `autoOnly`: a plain click on an automation row's
    // selector selected it alone, so the channels show as not selected (the engine keeps its primary channel for the
    // Piano roll and the keyboard). A channel selection clears both, except a Ctrl / right click that adds a channel.
    std::vector<int> autoSelected;
    bool autoOnly = false;
    bool keepAutoSelection = false;
    bool automationSelected (int automation) const noexcept { return std::binary_search (autoSelected.begin(), autoSelected.end(), automation); }
    void clickAutomationSelector (int automation, const juce::ModifierKeys& mods);
    bool moveSelectedAutomations (int delta);
    void deleteSelectedAutomations();
    void toggleAutomationMute (int automation);
    void applyAutoPaint (const juce::MouseEvent& e);
    int autoPaintRow = -1;  // the automation whose steps a drag paints
    int autoNameDown = -1;  // an automation row's button pressed: opens on release, a drag moves the row
    bool autoNameDragged = false;
    // round 190mk (DE-38): the rows' places while any channel is zipped (empty: none is, FL's fixed 30 px rows)
    rackzip::Layout zipLayout;
    void refreshZipLayout();
    bool isZipped (int row) const noexcept { return ! zipLayout.slot.empty() && row >= 0 && row < (int) zipLayout.slot.size() && zipLayout.slot[(std::size_t) row] >= 0; }
    int zipBarAt (int row, int x) const; // the zipped row whose bar is under x (x in the rack's coordinates), -1 none
    juce::Rectangle<int> zipBar (int row) const; // a zipped row's bar
    void paintZipStrips (juce::Graphics& g);
    int filterGroup = -1;
    static inline ChannelStepsClipboard stepClipboard; // Cut / Copy / Paste (Ctrl+X / C / V, the channel menu)
    bool pastingFiles = false; // (round 190tp: filesDropped from Ctrl+V, no point)
    static inline Song copiedChannels; // Copy channels (round 190nz: a fragment, core/CrossPaste.h)
    int visibleIndex (int row) const; // the row's place among the shown rows
    int shownCount() const;
    int rowAtY (int y) const;       // row under y (the lane counts as its channel's row)
    int graphRow() const;           // the row the lane belongs to (the primary selection), -1 when hidden
    // round 190sz (the paint gate): graphRow() read once for the length of a paint (paint() sets it; -2 = not painting).
    // Every row's y asked for it (the channel list's size, the filter and the zip of the selected row): a playhead column of
    // Thief's rack spent ~50 k instructions on it with the channel list behind one more pointer (core/CowVector.h)
    int paintGraphRow = -2;
    juce::Rectangle<int> laneBounds() const;
    juce::Rectangle<int> levelButtonBounds (int tab) const; // tab = FL's lane order (notetools::stepLevel)
    void paintLane (juce::Graphics& g);
    void paintNotePreview (juce::Graphics& g, int row, const Pattern& pattern, std::uint32_t channelColour);
    PreviewSpan previewSpan() const; // where the miniatures are drawn (core/RackOps.h notePreviewSpan)
    void setLaneValue (int step, float value);
    void applyLane (const juce::MouseEvent& e);
    float laneValueAt (int y) const;
    std::pair<int, int> pitchLaneKeys() const; // the keys the Note pitch lane shows (issue #208)
    bool graphLanes = false;
    bool pianoRollView = false;
    int graphLevel = 0; // notetools::Level
    int laneDownStep = -1;
    float laneDownValue = 0.0f;
    // round 190lx (DE-31, FL manual "Scale all values simultaneously - Hold Ctrl and adjust one column, the others will
    // follow"): the lane's notes and values at a Ctrl press; the drag scales them all by the pressed column's change
    std::vector<std::pair<std::size_t, float>> laneScaleFrom;
    float laneScaleBase = -1.0f; // the pressed column's value at the press (< 0: no Ctrl scaling)
    static constexpr int laneHeight = 96; // (three rows of FL's nine lane tabs, issue #208)
    juce::Rectangle<int> stepBounds (int row, int step) const;
    bool cellHasNote (int channel, int step) const;
    std::vector<std::uint8_t> noteCellBits; // (paint: [channel * steps + step] a Piano Roll note starts there; round 190gr)
    void applyPaint (const juce::MouseEvent& e);
    juce::PopupMenu buildChannelMenu (int channel);
    juce::PopupMenu replaceMenu (int channel);
    void showChannelMenu (int channel);
    void chooseSample (int channel, int insertAt = -1); // channel < 0 = new channel (at the end, or at row insertAt)
    void openNewGenerator (int row, InstrumentKind kind); // the window a new / replaced generator opens with
    void assignSample (int channel, const juce::File& file);
    void assignSampleNow (int channel, const juce::File& file); // (no Speech properties step)
    // A .mid dropped on a channel's row: FL's "Import MIDI data" window for that channel (`withWindow`; Shift: at once with
    // the window's last choices), its notes into that channel's part of the current pattern. channel < 0 (below the
    // channels): FL's full window (onImportMidiFile).
    void importMidiOnChannel (int channel, const juce::File& file, bool withWindow);
    void openPluginWindow (int channel);
    void openMisc (int channel); // (round 191y: a hosted plugin's on its window's third tab)
    // Freeze (round 190ay, ui/ExportDialog.h freezeChannel): the frozen channel's hint; "Unfreeze to edit" in the hint
    // bar when an edit of a frozen channel is refused (true = refused); Freeze / Re-freeze of several channels, one
    // render after the other (by uid: the rack may change between two renders)
    juce::String frozenHint (int channel);
    bool refuseFrozenEdit (int channel);
    void freezeChannels (std::vector<std::uint64_t> uids);
    void sliceChannel (int channel);
    void sliceChannelAt (int channel, const SampleData& sample, const std::vector<float>& slices); // (round 190wr: after the detection job)
    bool isEditorOpen (int channel);
    void closeEditor (int channel);

    // selection
    void selectRows (std::vector<int> rows, int primary);
    void clickSelector (int row, const juce::ModifierKeys& mods);
    int selectDownRow = -1;          // a drag over the selector column: where it started
    bool selectDragAdds = false;     // right-drag: add the crossed rows to the selection
    std::vector<int> selectDragBase; // the selection before a right-drag

    // channel button: a click opens the editor on release; dragging reorders the selection
    int nameDownRow = -1;
    bool nameDragged = false, nameDownAlt = false;
    float nameDragY = 0.0f;

    // hover feedback
    void setHover (Area area, int row, int step);
    juce::Rectangle<int> controlBounds (Area area, int row) const; // knob / route box under the mouse (value tip)
    juce::Rectangle<int> knobsBounds (Area first, Area second, int row) const;
    std::uint32_t shownAutomation = 0; // AutomationDisplay generation last drawn (issue #12)
    std::vector<int> automatedRows;
    // round 190ih: each channel's activity light (FL's selector lights with every note the channel plays, then fades)
    std::vector<activity::Light> activityLights;
    // round 190xz (audit row 294): stepped by the rack's frame ticker (~30 steps a second on the display's frames, nothing while covered),
    // `elapsedMs` of display time; true while a light still changes. The 30 Hz timer only wakes the ticker.
    bool updateActivityLights (double elapsedMs);
    bool activityLightsWantFrames() const;
    double lastLightsMs = 0.0;
    bool lightsMoving = false; // (the last step's answer: the ticker runs on between the lights' ~30 Hz steps)
    juce::Rectangle<int> selectorBounds (int row) const;
    std::vector<std::array<float, 2>> shownLevels; // volume, pan per channel at the last full refresh (round 173f)
    std::vector<std::array<float, 2>> shownRanges; // MIN, MAX per automation then (round 191p)
    void showTip (Area area, int row, bool transient);
    Area hoverArea = Area::none;
    int hoverRow = -1, hoverStep = -1;
    int fileDropRow = noDrop;    // (a file dragged over the rack: the channel it would go into, newChannelDrop, noDrop)
    void paintFileDropTarget (juce::Graphics& g); // the drop mark, over the rows

    // the control contract for the row's knobs and route box
    ui::ValueSpec specFor (Area area, int row) const;
    // round 190rs (G-06): whether channel `row` is linked to a Playlist instrument track (cached per song stamp)
    bool linkedToInstrumentTrack (int row) const;
    mutable std::vector<char> instrumentTrackLinks;
    mutable std::uint64_t instrumentTrackLinksStamp = 0;
    double valueOf (Area area, int row) const;
    void setValue (Area area, int row, double value);
    // issue #390 (round 190ut): whether a gesture on `row` acts on every selected channel (core/RackGroup.h)
    bool actsOnSelection (int row, rackgroup::Control control, bool shift) const;

    AudioEngine& engine;
    int playheadStep = -1;
    static constexpr int positionStripHeight = 9; // FL's "Playing step" LED strip, at the top of the add row
    bool channelHitsNow (int row) const;
    static void paintStepHit (juce::Graphics&, juce::Rectangle<float>);
    static void paintKeycap (juce::Graphics&, juce::Rectangle<int>, juce::Colour fill, bool lit); // FL's raised step (round 190io)
    static constexpr float keycapRadius = 2.0f;

    enum class PaintMode { none, add, remove } paintMode = PaintMode::none;
    int lastPaintedRow = -1, lastPaintedStep = -1;

    Area knobDrag = Area::none;
    // round 190rw (Q1, ui/DragSongWatch.h): the song replaced under a held drag (undo, an Online Session guest, Remote
    // Control, a plugin load...): the drag goes on only while the rows are the same channels and automation clips of the
    // same pattern, else it ends with no write
    ui::DragSongWatch dragWatch;
    std::uint64_t dragRowsPrint = 0;
    bool dragAbandoned = false;
    std::uint64_t rowsPrint() const;
    bool dragSurvivesSwap();
    void endDragState();
    int knobRow = -1;
    rackgroup::Group knobGroup; // issue #390 (round 190ut, LYNX extras): the other selected channels the knob drag moves
    ui::ValueDrag drag;
    HeldNotes previews;        // Ctrl+click audition and step-click previews: they stop on mouse up
    int openEditorRow = -1;    // the editor opened last by a click on a channel button
    int selectionAnchor = 0;

    std::unique_ptr<juce::FileChooser> fileChooser;
    ui::FrameTicker frames { *this, [this] (double ms) { return playheadFrame (ms); } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelRackComponent)
    std::unique_ptr<ui::TimerWhileShowing> showingTimer; // the polling timer, only while on screen (round 174f)
};

// The Channel Rack panel's viewport: a sample, SoundFont or generator dropped on the free space under the channels
// becomes a new channel too, as anywhere in FL's Channel Rack (issue #11); the drop goes to the rack.
class ChannelRackViewport final : public juce::Viewport,
                                  public juce::FileDragAndDropTarget,
                                  public juce::DragAndDropTarget
{
public:
    explicit ChannelRackViewport (ChannelRackComponent& r) : rack (r)
    {
        // juce::Viewport makes itself transparent to clicks, so drag-and-drop would skip it and the empty space under
        // the last channel would not accept drops. Children still get their own clicks.
        setInterceptsMouseClicks (true, true);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return rack.isInterestedInFileDrag (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        const auto p = rack.getLocalPoint (this, juce::Point<int> (x, y));
        rack.filesDropped (files, p.x, p.y);
    }
    void fileDragEnter (const juce::StringArray& files, int x, int y) override
    {
        const auto p = rack.getLocalPoint (this, juce::Point<int> (x, y));
        rack.fileDragEnter (files, p.x, p.y);
    }
    void fileDragMove (const juce::StringArray& files, int x, int y) override
    {
        const auto p = rack.getLocalPoint (this, juce::Point<int> (x, y));
        rack.fileDragMove (files, p.x, p.y);
    }
    void fileDragExit (const juce::StringArray& files) override { rack.fileDragExit (files); }
    bool isInterestedInDragSource (const SourceDetails& details) override { return rack.isInterestedInDragSource (details); }
    void itemDropped (const SourceDetails& details) override
    {
        auto moved = details;
        moved.localPosition = rack.getLocalPoint (this, details.localPosition);
        rack.itemDropped (moved);
    }

private:
    ChannelRackComponent& rack;
};
} // namespace lynx
