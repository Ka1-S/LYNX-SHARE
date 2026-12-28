#pragma once

#include "ui/AccessibilityLynx.h" // (round 190zp-c, K-a11yScreenReader d5a8e4)

#include "core/LaneTargets.h" // round 192c
#include "core/RollClips.h"   // round 192c
#include "core/NoLength.h"
#include "core/ChordLane.h"
#include "core/EditorFeel.h" // round 190qe (R1)
#include "core/LayoutStyle.h" // round 190td (item 76)
#include <optional>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/TouchInput.h"
#include "ui/WheelScrollBar.h" // (issue #336)
#include "ui/DragSongWatch.h"

#include "core/EventPaneSplit.h"
#include "ui/LiveClipLook.h"
#include "core/KeyRegions.h"
#include "core/LiveGrid.h"
#include "core/MagicLasso.h"
#include "core/MpeTab.h"
#include "core/NoteTools.h"
#include "core/PianoKeys.h"
#include "core/ScaleSnap.h"
#include "core/StackedLanes.h"
#include "engine/AudioEngine.h"
#include "ui/TimerWhileShowing.h"
#include "ui/DeleteFade.h"
#include "ui/EditorTools.h"
#include "ui/FrameTicker.h"
#include "ui/MotionOverlay.h"
#include "ui/FlMods.h"
#include "ui/MenuKey.h" // (round 190yv, K-a11yKeyboard 4d044a)
#include "ui/NoteToolDialogs.h"
#include "ui/ValueControl.h"
#include "core/MeterGrid.h"
#include "core/NoteEdit.h"
#include "core/MidiImport.h"
#include "core/ScriptDialog.h"

namespace lynx
{
class ChordHelperPanel; // (round 190mc, ui/ChordHelper.h)

// Piano Roll for the selected channel in the current pattern.
//  - a tool strip (Pencil, Brush, Eraser, Mute, Knife, Lasso, Zoom, Listen; the wheel over it switches);
//    with the Pencil: left click on empty space creates a note (default length, or the last used one)
//    and drags it, dragging the body moves, either edge resizes (the left edge can be turned off)
//  - the cursor, the hover highlight and the hint bar show what a click would do (core/EditorGestures.h)
//  - every tool: right click deletes (dragging deletes several; press and hold on empty grid = Knife),
//    Ctrl+drag selects (Ctrl+click adds/removes), Alt ignores the grid; Shift+drag on a note drags a copy
//  - while moving: Shift pressed after the click keeps the pitch, Ctrl keeps the time
//  - double click on a note opens the Note inspector (applies to the selection)
//  - channel selector, previous/next channel keys and ghost notes of the other channels (Alt+V);
//    double right-click a ghost note to switch to its channel
//  - the bottom lane edits velocity, pan or fine pitch (combo in its corner): drag draws, right-drag a
//    line, Shift+drag one value, Alt+click resets; Alt+wheel over a note changes it (Ctrl+Alt: fine)
//  - wheel scrolls (smoothly), Shift+wheel horizontal, Ctrl+wheel zooms at the mouse, Ctrl+Alt+wheel
//    zooms vertically, Shift+Alt+wheel nudges the selection; middle-drag pans (on the keyboard: zooms)
//  - keyboard: click previews, Ctrl+click selects the key's notes; ruler: Ctrl+drag selects a time range
//  - keys (via handleKey): Delete, Backspace (global grid on/off), Ctrl+A/C/X/V/B, Ctrl+Q quantise,
//    Shift+Q quantise starts, Ctrl+U chop, Ctrl+G join, Ctrl+L legato, Shift+D discard lengths (FL; Shrink to grid has no key),
//    Ctrl+Shift+Left/Right rotate, Ctrl+M mute, Ctrl+P porta, Esc, arrows (Shift = octave/bar)
namespace pianoroll
{
// the toolbar's chord stamp box when the full box (100 px) doesn't fit: its icon and its arrow
constexpr int compactChordBoxWidth = 46; // (the scale box too, round 190ri)
} // namespace pianoroll

class PianoRollComponent final : public juce::Component,
                                 public SharesTitleBar,
                                 public ui::HintSource,
                                 public ui::ContextMenuTarget,
                                 public juce::FileDragAndDropTarget,
                                 public juce::DragAndDropTarget,
                                 private juce::ChangeListener,
                                 private juce::Timer,
                                 private juce::ScrollBar::Listener
{
public:
    explicit PianoRollComponent (AudioEngine& engine);
    ~PianoRollComponent() override;
    // round 190yv (a11yKeyboard 4d044a): Shift+F10 / the Menu key open the editor's menu (the "More" menu: its Note
    // operations act on the selection) at the selected notes, else in the middle of the grid. FL's right-click erases
    // notes, so no right-click is ever synthesised here (menukey::refuseSyntheticClick)
    bool openContextMenuFromKeyboard() override;
    // round 190zg-b (K-a11yKeyboard 8571de): the More menu the keys open (at the selected notes), for the command palette
    juce::PopupMenu contextMenuForPalette (juce::String& title) override { title = juce::String(); return customisedMoreMenu(); }
    // round 190zp-c (K-a11yScreenReader d5a8e4; ui/PianoRollAccessibility190zp.inc): the notes' stand-ins for a screen reader,
    // made only once one asks for the Piano roll
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    bool a11yOn = false;
    std::vector<std::unique_ptr<a11y::Proxy>> a11yNotes;
    void syncA11yNotes();
    int a11yNoteCountForCheck() const noexcept { return (int) a11yNotes.size(); }

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override; // (round 190oq, issue #250: deleted notes fading)
    void resized() override;
    void setTitleBarInsets (int left, int right) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void modifierKeysChanged (const juce::ModifierKeys& mods) override;
    ui::Hint hintAt (juce::Point<int> position) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;
    void showToolModeMenu(); // FL's middle + right click (round 190mp, DE-62)
    void feedMagicLasso (juce::Point<int> p, bool buttonDown); // FL's Magic lasso (round 190mp, DE-71)
    // trackpad pinch (macOS; Windows touch screens): time zoom around the pointer, with Alt the vertical zoom (round 170e)
    void mouseMagnify (const juce::MouseEvent& e, float scale) override;
    // Touch mode (round 190pm, research190oe P23; ui/TouchInput.h): the editor's fingers (long press = context menu; in the
    // Simple layout two fingers pan and pinch)
    ui::touchmode::Deferral& touchInputForTests() noexcept { return touchInput; }
    void touchPan (float dx, float dy);
    void touchPinch (float scale, juce::Point<float> centre);
    void touchLongPress (const juce::MouseEvent& rightClick);
    juce::String lastTouchActionForSnapshot; // ("clip menu 3", "note inspector 2", "menu", "right click")

    // Editing shortcuts; the main window forwards keys when the Piano Roll is visible.
    bool handleKey (const juce::KeyPress& key);
    // Tests / shots (round 190sj): a key as the main window runs it with this panel focused: its own keys, then the default
    // key map's action here (Ctrl+C / V / X / A / B... are key-map actions since issue #327)
    bool keyForTests (const juce::KeyPress& key);
    // The key map's actions of this editor (its tools and single letters: "pianoRoll.tool.knife"...); false if not one.
    bool runKeyAction (const std::string& id);
    bool editKeyAction (const std::string& id); // issue #327: the F1 sheet's editing keys (key-map actions)
    // The tool buttons' tooltips show the keys the key map gives them (`keyOf`: action id -> key text, "" = none).
    void refreshToolKeys (const std::function<juce::String (const std::string&)>& keyOf);
    void refreshGhostKeys (const std::function<juce::String (const std::string&)>& keyOf); // (round 190zp-c)
    juce::String ghostTipForCheck() { return ghostButton.getTooltip(); }

    // The key map's pianoRoll.* actions (tool dialogs, zoom presets). Returns false for unknown ids.
    bool runAction (const std::string& id);
    // round 190mr (DE-63): a left press at `at` held still, its ring as after `elapsedMs`, its action now, the release
    void pressForSnapshot (juce::Point<int> at, juce::ModifierKeys mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier));
    void holdRingForSnapshot (int elapsedMs) { holdSince = juce::Time::getMillisecondCounter() - (juce::uint32) elapsedMs; repaint(); }
    void fireHoldForSnapshot() { holdReadsMouse = false; holdFired (holdSerial); holdReadsMouse = true; }
    void releaseForSnapshot (juce::Point<int> at);
    void dragForSnapshot (juce::Point<int> at, juce::ModifierKeys mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)); // (round 190mv)
    // round 190zs-B (issue #523): the new-note toggles and colour as the toolbar shows them; the toolbar row's empty strip
    bool slideToggleForTests() const { return slideButton.getToggleState(); }
    bool portaToggleForTests() const { return portaButton.getToggleState(); }
    int noteColourForTests() const noexcept { return noteColour; }
    juce::Component& portaButtonForTests() noexcept { return portaButton; }
    juce::Component& slideButtonForTests() noexcept { return slideButton; }
    // the toolbar row past its last shown control, up to the window's buttons (titleInsetRight): the frame drags the
    // window from there, so nothing of the editor may take the press (issue #523 d)
    juce::Rectangle<int> emptyTitleStripForTests() const;
    juce::Rectangle<int> noteBoundsForTests (int index) const; // (where pattern note `index` is drawn)
    bool holdPendingForSnapshot() const noexcept { return hold != Hold::none; }
    std::int64_t gridTicksForSnapshot() const { return gridTicks(); }
    juce::PopupMenu moreMenuForSnapshot() { return moreMenu(); } // --userfixshot190ib (issue #183's item)
    juce::PopupMenu editMenuForSnapshot() { return editMenu(); }  // (round 190tc: FL's Edit › Discard lengths)
    // The shortcut text of a key map action for menus ("\tCtrl+Q"; empty when unbound), set by the main window.
    static inline std::function<juce::String (const std::string& id)> shortcutText;
    // The Piano roll's main menu (its window's ▾ items), for FL's middle + right click tool menu (round 190mp, DE-62).
    std::function<juce::PopupMenu()> mainMenu;
    // Runs one of the main window's key map actions (round 190yw, J-undo: Edit › Undo / Undo backwards / Redo here).
    std::function<bool (const std::string& id)> runAppAction;

    // Note tool dialogs on the selection (or all of the channel's notes).
    void openNoteTool (NoteTool tool);

    // Scale snap: new and moved notes (and incoming MIDI) land on the highlighted scale.
    bool isScaleSnapOn() const noexcept { return scaleSnap; }
    void setScaleSnap (bool on);
    bool hasScale() const { return scaleIndex() > 0; } // a scale is chosen in the toolbar
    int scaleTonic() const { return hasScale() ? scaleRoot() : -1; } // its root (pitch class), or -1
    // "Fold to the scale" (round 166d, issue #14; LYNX's own — FL only highlights the scale): only the in-scale keys
    // are shown, and the notes on the other keys are hidden and left alone by the edits.
    bool isFoldedToScale() const noexcept { return foldToScale; }
    void setFoldToScale (bool on);
    // FL's ghost channels (round 166d): which channels' notes show as ghosts (ChannelDef::ghostHidden)
    juce::PopupMenu ghostChannelsMenu();
    // FL's Edit › Discard lengths (Shift+D, round 190tc): the selection (or all notes) becomes notes of no length
    void discardLengths();

    // Centers the view on the channel's notes and, with `fitPattern`, zooms to show the whole pattern
    // (called on open).
    void scrollToNotes (bool fitPattern = true);
    void centreOnTick (double tick, double at = 0.5); // round 190mk (DE-33): this pattern tick at `at` of the view's width

    // FL's parameter menu "Edit events in piano roll" (REA round 146): the bottom lane shows and draws the current
    // pattern's events of `target` (the lane box lists the pattern's event lanes after the note properties).
    void showEventLane (const AutomationTarget& target);
    // The target the bottom lane edits when it shows pattern events.
    std::optional<AutomationTarget> eventLaneTarget() const;

    // For tests/snapshots: selects all of the channel's notes.
    void selectAll();
    void selectAllWithTime(); // Ctrl+A: the notes and the whole pattern as time selection (issue #558)

    // --- round 168g (FL's Piano roll menu, docs/analise/REA_rodada168g.md) ---------------------------------------------
    // View › Note grid highlights (Alt+B; FL's ini "BlackKeys", on by default): the rows of the black keys (or of the keys
    // out of the chosen scale) are shaded; off, every row looks the same. View › Show chord name for selection (off by
    // default): a selection of 2 to 10 different keys shows its chord name over the grid's top-left corner. The main
    // window saves both with the UI options.
    static inline bool gridHighlights = true, showChordName = false;
    // Owner 2026-12-03: off by default, so Draw+Shift keeps FL's stretch/copy; View > "Shift selects with the Draw tool
    // too, and only adds (LYNX)" turns the box on (the Select tool always draws it). PR #384 (DERALKERAL); round 190up
    // made it a LYNX extra (Settings › LYNX extras) that also carries the PR's "Shift+click only adds": FL 2026 toggles a
    // note with Shift (checked live, round 190up raw/f04-f07), so that is the default. Saved as prShiftSelectInDraw.
    static inline bool shiftSelectsInDraw = false;
    // View › Scale highlighting › "Black notes" / "Default" (FL 2026, round 190mq, issue #212): with no scale chosen, the
    // rows of the black keys are shaded (FL's Black notes, LYNX's "No scale": on) or none is (FL's Default: off). A
    // chosen scale (or Automatic) shades by the scale instead, whatever this says. Saved with the UI options.
    static inline bool blackKeyRows = true;
    // View › Keyboard style (round 190j, discussion #136; LYNX's own): flat = FL's keyboard (the default), piano = a
    // traditional keyboard with a line between every two white keys (core/PianoKeys.h). Saved with the UI options.
    static inline pianokeys::Style keyStyle = pianokeys::defaultStyle; // (round 190oo O-2: FL's keys)
    void setKeyStyle (pianokeys::Style style);
    static inline bool songBarsRuler = false; // round 177d: the ruler numbers song bars (off = FL: pattern bars)
    // round 190zx (FL 2026 capture raw/fl-pr-*.png, FL's View › Grid): Grid contrast (0 Low, 1 Medium = FL's default and
    // LYNX's look until now, 2 High: the lines half / twice as far from the row), Invert grid (on = FL's default: dark
    // lines, round 190zz; off: light lines, LYNX's look before 0.1.35) and Time segments (0 None, 1 Beats, 2 Bars, 3 4 bars
    // = FL's default, 4 Markers: every other segment darker). Per user (ui settings), as FL keeps them. Time segments start
    // at 4 bars, FL 2026's default (owner decision G2 B, round 190zy-C: drawn in the grid's own fills it adds <= 0.71 % to a
    // piano roll frame; it was +32 % as a translucent fill over the whole grid height per segment); a saved choice stays.
    // round 190zx: FL's "Time signature change" window (Numerator / Denominator, Accept); the shots make it too
    static std::unique_ptr<juce::AlertWindow> makeSignatureWindow (int numerator, int denominator, juce::Component* associated);
    static inline int gridContrast = 1;
    static inline bool invertGrid = true;
    static int initialTimeSegments(); // (round 190zy-C: the start value; LYNX_PR_TIME_SEGMENTS=0..4 for measurements)
    static inline int timeSegments = initialTimeSegments();
    // Round 190on (research190oe P10, core/StackedLanes.h): stacked controller lanes. The LYNX extra's switch (Pattern and
    // Simple layouts; the Clip-launch layout always offers them) and the lane set, both kept in ui-options.txt
    // (prStackedLanesExtra, prStackedLanes). The "+" beside the bottom lane's chooser adds a lane above it.
    static inline bool stackedLanesExtra = false;
    static inline std::string stackedLanesSaved;
    bool stackingEnabled() const;
    void stackedLanesChanged();            // the switch or the layout changed: the lanes shown follow
    // tests / --snapshot: add a lane (a note property, or a pattern event lane), the lanes' areas (added ones top to
    // bottom, then the bottom lane) and their ids, and a drag inside lane `lane` from value `from` to `to` (0..1) at x
    void addStackedLaneForSnapshot (int property, std::optional<AutomationTarget> target = std::nullopt);
    void removeStackedLaneForSnapshot (int index) { removeStackedLane (index); }
    int stackedLaneCount() const noexcept { return (int) stacked.size(); }
    std::vector<std::pair<juce::Rectangle<int>, int>> laneAreasForTests() const;
    void dragInLaneForSnapshot (int lane, int fromX, int toX, float from, float to);
    // FL's General › "Monophonic painting in piano roll" (round 189o, off): on, the Paint tool paints monophonically
    // without Shift (noteedit::monophonicPaint). Saved with the UI options.
    static inline bool monophonicPainting = false;
    // Issue #183: "Preview notes while playing" (the Piano roll's menu; LYNX's, off: FL keeps the notes you place silent
    // while the song or pattern plays). Saved with the UI settings (prPreviewPlaying).
    static inline bool previewWhilePlaying = false;
    // the keys of the selection, on every change (the toolbar's chord panel)
    static inline std::function<void (const std::vector<int>&)> onSelectedKeys;
    // View › Background waveform (Alt+N): an audio file dropped on the Piano roll is drawn behind the notes from the
    // pattern's start at the song tempo (FL's FUN_00e70bf0 / FUN_00e45a00); one for every editor, not saved.
    static bool isBackgroundWaveShown() noexcept;
    void setBackgroundWaveShown (bool on);
    void loadBackgroundWave (const juce::File& file); // (and shows it)
    // FL's drop on the editor (FUN_00e70bf0): a score (.fsc) opens (replacing the channel's notes), a MIDI file goes
    // through the MIDI import window, an audio file becomes the background waveform. False: not one of those.
    bool loadFile (const juce::File& file);
    // File › Open score (replaces the channel's notes in the pattern, FUN_00ff85c0) / Save score as (the channel's notes)
    bool openScore (const juce::File& file);
    bool saveScore (const juce::File& file) const;
    // File › Copy to / Paste from MIDI clipboard (a Standard MIDI File of the channel's notes; Ctrl+Shift+V pastes)
    bool copyToMidiClipboard() const;
    // Round 190nr: notes made elsewhere (Transistor Bass's "Copy as MIDI") on the note clipboard: Ctrl+V pastes them
    static void setNoteClipboard (std::vector<Note> notes);
    // issue #232 stage 2 (round 190nz, ui/WindowClipboard.h): the note clipboard on the system clipboard too
    static void publishNotes();
    void pasteFromMidiClipboard();
    // File › Browse scores: the main window opens the Browser at FL's score folder
    std::function<void()> onBrowseScores;
    // "Note names on every key" was switched in the menu (the main window saves its settings)
    std::function<void()> onNoteNamesChanged;
    // Issue #481 (round 190xm): a right-click on the channel box opens the channel's instrument window (FL's Target
    // channel: "Right-Click to open the target Channel instrument's interface"); the main window opens it as the Channel
    // rack's button does
    std::function<void (int channel)> onOpenChannelInstrument;
    juce::Component& channelBoxForSnapshot() noexcept { return channelBox; } // (--round190xmtest ui, issue #481)
    void openTargetChannelInstrument();
    // round 190im (R13): set by the Clip View while this editor is docked for a clip of the grid: the clip's pattern
    // position while it is launched (−1: not playing); the playhead shows it
    std::function<double()> launchedPlayhead;

private:
    // round 190zy-C: the Time segments in view at this paint (their rectangle and the columns they cover wholly, [c0, c1)),
    // and the rows' vertical runs: kept here so a paint allocates nothing once they have grown
    struct ShadeSpan
    {
        juce::Rectangle<float> rect;
        int c0 = 0, c1 = 0;
    };
    std::vector<ShadeSpan> shadeSpans;
    std::vector<std::pair<int, int>> shadeRowRuns;
    // round 190im (R15): what the frame step saw of the view (a change it did not make = a scroll by hand), and the
    // song's publish count at the last mouse press (a gesture that changed it = an edit)
    double followSeenScroll = 0.0, followSeenZoom = 0.0;
    std::uint64_t followEditStamp = 0;

public:
    // The play button: click plays / pauses the pattern, right-click stops back at the last start (the main window's transport)
    std::function<void()> onPlayPause, onPlayRightClick;
    // The time selection (Ctrl+drag on the ruler; -1 = none) that Insert / Delete space and Trim use.
    void setTimeSelection (std::int64_t from, std::int64_t to);
    void playTimeSelection (bool settled, bool fromStart = false); // Pattern mode plays it (round 192e)
    std::int64_t timeSelectionFrom() const noexcept { return timeFrom; }
    std::int64_t timeSelectionTo() const noexcept { return timeTo; }
    // The time selection made by hand; { -1, -1 } for the one Select all makes (also after Ctrl+B moved it on): what LYNX's own
    // tools use (MIDI Tools' Generate), which work on the whole pattern unless a part was drawn (issue #558).
    std::pair<std::int64_t, std::int64_t> drawnTimeSelection() const noexcept
    {
        return timeFromAll ? std::pair<std::int64_t, std::int64_t> { -1, -1 } : std::pair { timeFrom, timeTo };
    }
    std::vector<int> selectionForTests() const { return selection; }
    // round 190uq: of the current pattern's notes this roll edits (the selected channel's), how many have their row and start
    // in the view, and how many there are
    std::pair<int, int> notesInViewForTests() const;
    // The MIDI Tools panel (round 190s): the notes a tool works on (the selection, or every note of the channel when
    // nothing is selected: `selected` false), and its result becomes the selection.
    std::vector<int> midiToolNotes (bool& selected) const { selected = ! selection.empty(); return selectionOrAll(); }
    void selectMidiToolResult (std::vector<int> indices) { setSelection (std::move (indices)); }
    // round 190mc: notes another panel of this editor just added (the Chord helper's insert) become the selection; the
    // note count it made is this editor's own, not an outside change that drops the selection
    void selectOwnNewNotes (std::vector<int> indices);
    std::int64_t midiToolGrid() const { return gridTicks(); }
    void openMidiTools(); // Tools › MIDI Tools: the panel in its own small window
    // Tools › Chord helper (round 190mc, discussion #105): modal interchange from the selected chord, in its own small
    // window in the shown layout's look; it follows this editor's selection while it is open
    void openChordHelper();
    ChordHelperPanel* chordHelperForTests() const noexcept;
    std::pair<int, std::vector<int>> chordHelperScale() const; // round 190ty: the toolbar's scale as the helper's key hint
    std::int64_t markerKeyTickForTests() const { return markerKeyTick(); }
    juce::String chordBubbleTextForTests() const { return chordBubble.isVisible() ? chordBubble.getText() : juce::String(); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    bool isInterestedInDragSource (const juce::DragAndDropTarget::SourceDetails& details) override;
    void itemDropped (const juce::DragAndDropTarget::SourceDetails& details) override;

    // For snapshots: the tool in use and the Note inspector of the selection.
    void setToolForSnapshot (EditTool tool) { tools.setTool (tool); }
    const ToolStrip& toolsForSnapshot() const noexcept { return tools; } // (round 190mp)
    juce::PopupMenu selectMenuForSnapshot() { return selectMenu(); }     // (round 190mp, DE-71)
    void setSelectionForSnapshot (const std::vector<int>& s) { setSelection (s); }
    struct NoteOnScreen
    {
        int index = -1;
        juce::Rectangle<int> bounds;
    };
    NoteOnScreen firstVisibleNoteForSnapshot (int skip = -1, juce::Point<int> near = {}) const; // (round 190mp: a note of the
                                                                                                 // channel wholly on the grid; with `skip`, the one nearest `near`)
    // --details190imshot (round 190im): one display-rate frame step, and where the playhead is (−1: none)
    void frameStepForSnapshot() { playheadFrame (0.0); }
    double playheadForSnapshot() const noexcept { return playheadTick; }
    EditTool currentTool() const noexcept { return tools.getTool(); } // (round 190iu: temporary tools)
    void setScaleForSnapshot (int root, int scale) { setScale (root, scale); }
    // issue #242 (round 190od): the toolbar scale box as a click opens it (JUCE's ComboBox marks the popup active first)
    juce::Rectangle<float> noteRectForTests (const Note& n) const { return noteRect (n); } // (round 190ri, issue #272)
    void setPixelsPerTickForTests (double p) { pixelsPerTick = p; updateScrollBars(); repaint(); }
    juce::ComboBox& scaleBoxForTests() noexcept { return scaleBox; }
    ui::DeleteFade& deleteFadeForSnapshot() noexcept { return deleteFade; } // (round 190oq, issue #250)
    void deleteSelectionForSnapshot() { deleteSelection(); }
    juce::Rectangle<int> gridAreaForSnapshot() const { return gridArea(); }
    juce::ComboBox& chordBoxForTests() noexcept { return chordBox; } // (rollup 0.1.31 step 4: #242 with 190nu's stamp box)
    // round 190jv: View › Scale highlighting › Automatic on / off, and the key it guessed (scaledetect; -1 none)
    void setAutoScale (bool on) { scaleBox.setSelectedId (on ? autoScaleId : 1, juce::sendNotificationSync); }
    bool isAutoScaleForTests() const { return isAutoScale(); }
    int autoScaleKeyForTests() { updateAutoKey(); return isAutoScale() ? autoKey : -1; }
    juce::PopupMenu getViewMenuForSnapshot() { return viewMenu(); }
    juce::PopupMenu keyLabelsMenuForSnapshot() { return keyLabelsMenu(); } // (round 190vt: FL's Key labels)
    juce::PopupMenu toolsMenuForSnapshot() { return toolsMenu(); } // (round 190vt: FL's Tools labels)
    juce::PopupMenu getScaleHighlightMenuForSnapshot() { return scaleHighlightMenu(); }
    // issue #203 (round 190ll): the toolbar's scale choice as shown — the FL layout's box and the menu its click opens;
    // docked, the root and scale boxes (their texts and item counts)
    bool scaleBoxesSplitForTests() const { return splitScaleBoxes(); }
    juce::String scaleTextForTests() const { return scaleBox.getText(); }
    juce::String scaleRootTextForTests() const { return scaleRootBox.getText(); }
    juce::String scaleNameTextForTests() const { return scaleNameBox.getText(); }
    int scaleNameItemsForTests() const { return scaleNameBox.getNumItems(); }
    void pickScaleRootForTests (int root) { scaleRootBox.setSelectedId (root + 1, juce::sendNotificationSync); }
    void pickScaleNameForTests (int itemIndex) { scaleNameBox.setSelectedItemIndex (itemIndex, juce::sendNotificationSync); }
    int scaleRootForTests() const { return scaleRoot(); }
    int scaleIndexForTests() const { return scaleIndex(); }
    juce::Rectangle<int> scaleBoundsForSnapshot() const
    {
        return splitScaleBoxes() ? scaleRootBox.getBounds().getUnion (scaleNameBox.getBounds()) : scaleBox.getBounds();
    }
    // The scale the rows show (LYNX's scale list index, 0 = none) on `root` (round 190ds: the Simple dock's "Only notes
    // in key" sets the project key here before folding)
    void setScale (int root, int scale) { scaleBox.setSelectedId (scale <= 0 ? 1 : scale * 100 + root + 1, juce::sendNotificationSync); }
    std::unique_ptr<juce::Component> makeNoteInspectorForSnapshot (bool singleNote = false);
    std::vector<int> noteIndicesForSnapshot() const { return selectionOrAll(); }
    std::int64_t gridForSnapshot() const { return gridTicks(); }
    juce::PopupMenu getToolsMenuForSnapshot() { return toolsMenu(); }
    juce::PopupMenu getScriptsMenuForSnapshot() { return scriptsMenu(); }
    // runs a Piano roll script by its menu name (LYNX's own, or a file of the script folders)
    void runScriptForSnapshot (const juce::String& name);
    juce::PopupMenu getStampMenuForSnapshot() { return stampMenu(); }
    void squeezeToolbarForSnapshot (int pixels); // the toolbar as in a window `pixels` narrower (negative: back)
    // zooms in (taller rows, wider steps) and hovers the right edge of the first note; returns its hint
    ui::Hint hoverForSnapshot();
    // round 190mf (DL-80): docked in Live's look, the first note's velocity marker hovered (or dragged); its value
    int liveVelocityHoverForSnapshot (bool dragging);
    // the lane box's note properties (ids; pattern event lanes follow from eventLaneIdBase)
    static constexpr int laneVelocity = 1, lanePan = 2, laneFinePitch = 3, laneRelease = 4, laneModX = 5, laneModY = 6, laneChance = 7,
                         laneVelocityRange = 8,
                         // MPE stage 2 (issue #108, core/NoteCurves.h): the notes' own pitch bend / slide / pressure curves
                         laneMpePitch = 9, laneMpeSlide = 10, laneMpePressure = 11,
                         // Note Repeats and Conditions (round 190pm, research190oe P19; core/NoteConditions.h)
                         laneRatchets = 12, laneRatchetVelocity = 13, laneCondition = 14, laneLast = 14;
    static constexpr bool isMpeLane (int id) noexcept { return id >= laneMpePitch && id <= laneMpePressure; }
    // The Clip-launch layout's MPE tab (Live 11+'s note expression editor, round 190hy): the bottom lane becomes the three
    // expression lanes stacked (pitch bend, slide, pressure) and the notes show their pitch curves
    void setMpeView (bool on);
    bool isMpeView() const noexcept { return mpeStacked; }
    // (tests / snapshots: the lane rectangles shown and the edit target at x)
    std::vector<std::pair<juce::Rectangle<int>, int>> mpeLaneAreasForTests() const { return mpeLaneAreas(); }
    // round 190jd (Live 12.4's MPE tab): the lanes its "Show Lane:" menu shows (core/MpeTab.h; a session preference)
    static inline mpetab::LaneSet mpeShownLanes = mpetab::defaultLanes;
    void setMpeLanesForSnapshot (mpetab::LaneSet lanes);
    juce::PopupMenu getMpeLaneMenuForSnapshot() { return mpeLaneMenu(); }
    // hovers the line of lane `laneId` at `tick` as the mouse would (the value ghost point); returns its text ("" = none)
    juce::String hoverMpeLineForSnapshot (int laneId, double tick);
    // the bottom lane's property (laneVelocity … laneVelocityRange; round 187c)
    void setLaneForSnapshot (int id) { laneBox.setSelectedId (id, juce::sendNotificationSync); }
    // The divider between the note grid and the event editor (round 190fz, FL's TQuickSplitter; core/EventPaneSplit.h):
    // its place is remembered for the Piano roll in the settings folder (FL: per window kind, not per project).
    static evpane::State& eventPaneState();   // (read from the settings file once)
    static void saveEventPaneState();          // (written after every change made with the mouse or the key)
    juce::Rectangle<int> eventPaneBarArea() const; // the bar (empty in the Clip-launch dock, whose lane is fixed)
    // the same steps as the mouse: move the bar's top to `y` (as a drag), swap with the alternate size, the default place
    void moveEventPaneBar (int y);
    void toggleEventPaneAlternate();
    void resetEventPane();
    int eventPaneBarTopForTests() const noexcept { return eventPaneBarTop; }
    // --undogesture190jv (round 190jv): the middle of the row of `key` at `tick`, in this component's coordinates
    // round 190mq (issues #211, #212, #213): the view and the time selection, for --issueshot190mq
    double scrollTicksForTests() const noexcept { return scrollTicks; } // (round 190ou: --hwheel254test)
    void setScrollTicksForTests (double t) { scrollTicks = juce::jmax (0.0, t); updateScrollBars(); repaint(); } // (round 190uo)
    OverviewBar& overviewForSnapshot() noexcept { return overview; }                                          // (round 190uo)
    static constexpr int rulerTopForSnapshot() noexcept { return rulerTop; }                                  // (round 190uo)
    void settleViewForSnapshot() { settleViewGlide(); for (int i = 0; i < 200 && zoomGlide.active; ++i) zoomGlideFrame(); }                                                       // (round 190uo; 190wv: the zoom glide too)
    double pixelsPerTickForTests() const noexcept { return pixelsPerTick; }
    int scrollYForTests() const noexcept { return scrollY; } // (round 190tb: FL's plain arrows scroll)
    void setViewForTests (double firstTick, int rowPixels, int centreKey)
    {
        scrollTicks = firstTick;
        setRowHeightAround (rowPixels, centreKey, gridArea().getCentreY());
        repaint();
    }
    std::pair<std::int64_t, std::int64_t> timeSelectionForTests() const { return { timeFrom, timeTo }; }
    void setTimeSelectionForTests (std::int64_t from, std::int64_t to) { setTimeSelection (from, to); }
    int rulerYForTests() const { return rulerTop + timelineHeight / 2; }
    juce::Point<int> pointForTests (std::int64_t tick, int key) const { return { (int) tickToX ((double) tick), (keyToY (key) + keyToY (key - 1)) / 2 }; }

    static constexpr int keyboardWidth = 72;
    static constexpr int blackKeyWidth = keyboardWidth * 16 / 25; // FL's black keys: 64 % of the keyboard (round 190jo FM-17; was 3 / 5)
    static constexpr int toolbarHeight = 32; // the panel title row (Workspace::titleHeight)
    static constexpr int overviewHeight = 16; // the overview strip under the toolbar (round 90)
    // round 190uo (issue #383): as FL 2026's Piano roll (19 px strip, then a 2 px band of its own before the ruler) and the
    // Playlist (round 190rs), the strip's last 2 px are a band that takes no clicks; the ruler and the rows stay put
    static constexpr int overviewGap = 2;
    static constexpr int timelineHeight = 22;
    static constexpr int rulerTop = toolbarHeight + overviewHeight;
    static constexpr int headerHeight = rulerTop + timelineHeight;
    static constexpr int defaultVelocityHeight = 72; // (before round 190fz the floating panel's fixed lane; now it follows the divider)
    static constexpr int compactVelocityHeight = 30; // docked in the Clip-launch detail view (round 183a): the reference's lane is ~30 px
    int velocityHeight = defaultVelocityHeight;
    // docked in the Clip-launch detail view (round 183a): a short lane, and the keys fitted to the notes when it scrolls to them;
    // the floating panel's key height comes back when it goes home
    void setDocked (bool docked)
    {
        if (fitKeysToNotes == docked)
            return;
        fitKeysToNotes = docked;
        if (! docked)
            mpeStacked = false; // (round 190hy: the MPE tab's stacked lanes are the dock's)
        velocityHeight = docked ? compactVelocityHeight : defaultVelocityHeight;
        if (docked)
            undockedRowHeight = rowHeight;
        else
            rowHeight = undockedRowHeight;
        resized();
        repaint();
    }
    bool fitKeysToNotes = false;
    // Round 190jn (design190ia CL-20b): docked in the Clip View in the Clip-launch layout's Live look, the notes take the
    // clip's colour as Live 12.4 draws them (colour × 0.86, a 1 px black edge) on Live's note-editor grey #464F53
    // (ableton190o live-01-clipview-notes.png); transparent = LYNX's note colours. Only the dock sets it.
    juce::Colour liveNoteColour { juce::Colours::transparentBlack };
    bool liveNotes() const;
    // Round gap190og (coverage live1:detail-047): Live's Velocity Controls under the lanes of the docked Clip View (Live
    // look): the Randomize button and its Randomization Amount slider (1…127; typed digits + Enter randomize too)
    // [DOC Live 12 manual 10.5.12; SHOT /mnt/e/lynx-work/ableton187c/shots/live-01-velocity-lane.png]. The amount is a UI
    // setting of the session (100: the capture's value), not saved.
    static inline int liveRandomizeAmount = 100;
    static constexpr int liveFooterBar = 18; // Live: a 1 px #242424 line + 17 px of #363636 (the capture's y 977…994)
    int liveFooterHeight() const;
    void liveFooterCheck(); // (the dock, after a change liveNotes() depends on: lays the footer out when it comes or goes)
    void liveRandomizeVelocity();
    juce::Rectangle<int> liveRandomizeBoundsForCheck() const { return liveRandomize.getBounds(); }
    // Round 190hr (detail-055, miditools-098): docked in the Clip-launch detail view, the editor uses the reference's
    // grid (core/LiveGrid.h: adaptive / fixed, narrower / wider, triplet, snap; its value at the toolbar's grid place)
    // and its Quantize (Ctrl+U) / Quantize Settings (Ctrl+Shift+U), which the Clip View's MIDI Tools Quantize tool does
    // (Live 12: Quantize Settings… opens that tool; the dock sets the two hooks). The FL layout keeps FL's snap box. UI
    // state, not saved.
    livegrid::Grid liveGrid;
    std::function<void()> onLiveQuantize, onLiveQuantizeSettings;
    bool liveGridOn() const noexcept { return fitKeysToNotes; }
    juce::PopupMenu liveGridMenu();
    std::int64_t gridStepForCheck() const { return gridTicks(); }
    juce::String liveGridTextForCheck() const { return liveGridButton.getButtonText(); }
    // round 190jo (design190ia FM-15): FL's 18 px rows by default (was 14), notes 17 px with a 1 px row line under them
    int undockedRowHeight = 18;
    int rowHeight = 18; // vertical zoom (Ctrl+middle-drag, Ctrl+Alt+wheel): gesture::minKeyHeight..maxKeyHeight px per key
    static constexpr int scrollBarSize = 12;

private:
    enum class Drag { none, move, resize, resizeLeft, erase, keyboard, select, velocity, velocityLine, velocitySet, paint, muting, knife,
                      zoomRange, listen, pan, keyZoom, timeZoom, keySelect, rulerSelect, rulerMove, seek, drumPaint, stretch, eventDraw, eventErase,
                      eventPaneBar, eventPaneAlternate, // (round 190fz: dragging the divider; a right-click on it, swapped on release)
                      mpePoint, mpeDraw, mpeErase, // (round 190hy: a curve point moved, drawn, erased in an MPE lane)
                      clipPoint, clipBend, // (round 192c: an automation clip's point, the ring between two)
                      mpeBend, mpeValue }; // (round 190jd: a pitch point on a note dragged; a Velocity / Release Velocity lane set)

    // Channel selector: the wheel steps through the channels with notes (Ctrl+wheel: all channels).
    class ChannelBox final : public juce::ComboBox
    {
    public:
        std::function<void (int direction, bool all)> onStep;
        std::function<void()> onRightClick; // (issue #481)
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (flmods::popup (e.mods) && onRightClick) // (rollup 190yj: FL's roles, as test sel168t asks)
            {
                onRightClick();
                return;
            }
            juce::ComboBox::mouseDown (e);
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            if (onStep && wheel.deltaY != 0.0f)
                onStep (wheel.deltaY < 0 ? 1 : -1, flmods::ctrl (e.mods));
        }
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    // the playhead, at the display's refresh (round 174e; it was on the 30 Hz timer)
    bool playheadFrame (double nowMs);
    void scrollBarMoved (juce::ScrollBar*, double) override;

    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const; // the lane the code works on now (round 190on: the bottom one, or a stacked one in scope)
    juce::Rectangle<int> eventPaneArea() const; // every lane of the event editor
    double tickToX (double tick) const;
    double xToTick (int x) const;
    int keyToY (int key) const;
    int yToKey (int y) const;
    int keyboardKeyAt (int x, int y) const; // the key a point of the keyboard plays (the keyboard style decides)
    int rowFor (int key) const noexcept;  // the key's row from the top (a folded-away key: the row above it)
    void updateKeyRows();                 // after the scale or the fold changed
    notetools::KeyRows rows = notetools::keyRows (0, 0, false);
    bool foldToScale = false;
    // round 190el (decision 2 of the 190ei Live check): in the Clip-launch layout a Drum Rack channel's editor shows a
    // row per filled pad, named, instead of the piano keys (Live's note editor for a Drum Rack, Fold on or off); the
    // Pattern layout keeps FL's piano roll. The filled pads' keys (highest first), empty = the usual rows.
    std::vector<int> padRows;
    std::vector<int> wantedPadRows() const;
    void syncPadRows(); // the rows follow the layout, the channel and its pads
    bool folded() const noexcept { return rows.count < 128; }
    bool ghostShown (int channel) const noexcept;
    void setGhostChannels (const std::function<bool (int channel, bool shown)>& show);
    std::int64_t gridTicks() const;        // the grid step in use (resolving Screen / Nearest note)
    std::int64_t gridTicksIn (const metergrid::Section& s) const; // ...under that time signature (issue #504, round 193d)
    metergrid::Section sectionAt (double tick) const;             // the pattern's own signature there, else the project's
    double halfOn (double tick, bool snapOn) const;               // half a grid step on: snap() then rounds to the nearest line
    std::int64_t snap (double tick, bool enabled) const;
    std::int64_t rulerTick (double tick, bool snapOn) const; // where the ruler puts a range's edge or the position (issue #565)
    std::int64_t rulerAnchor = 0;                            // ...where the press put its first one (rulerMove: the pointer)
    bool rulerAdjust = false; // ...it moves the nearer edge of the range that was there (the right button)
    void drawTimeRange (std::int64_t from, std::int64_t to, bool startingIn); // the ruler's drag: the range and the notes in it
    std::int64_t viewLengthTicks() const;
    std::int64_t newNoteLength() const;
    // round 190jo (FM-15): a note's box, FL's anatomy: the whole row but the 1 px line under it, from its start to 1 px
    // before its end (at least 4 px wide)
    juce::Rectangle<float> noteRect (const Note& n) const // (a note of no length: FL's pill, centred on its start; core/NoLength.h)
    {
        auto r = noteRect (n.start, n.length, n.key);
        return nolength::is (n) ? r.withX ((float) tickToX ((double) n.start) - std::floor (nolength::pillWidth * 0.5f)).withWidth (nolength::pillWidth) : r;
    }
    juce::Rectangle<float> noteRect (std::int64_t start, std::int64_t length, int key) const
    {
        return { (float) tickToX ((double) start), (float) keyToY (key), juce::jmax (4.0f, (float) (length * pixelsPerTick) - 1.0f),
                 (float) juce::jmax (2, rowHeight - 1) };
    }
    int noteAt (int x, int y, bool& onRightEdge) const;
    int noteAt (int x, int y, bool& onRightEdge, bool& onLeftEdge) const;
    int ghostAt (int x, int y) const;      // index of a ghost note (another channel) under the point
    void refreshChannelBox();
    void stepChannel (int direction, bool withNotesOnly);
    void zoomToTicks (double from, double to);
    void zoomIn (int anchorX);
    void zoomOut (int anchorX);
    void listenAt (int x);
    void seekAt (int x, bool snapOn); // the ruler: moves the position (Alt: off the grid)
    void stopListening();
    void cutWithKnife (juce::Point<int> from, juce::Point<int> to, bool snapOn);
    void paintNoteAt (std::int64_t start, int key, bool monophonic);
    void runOperation (const std::function<std::vector<int> (Pattern&, const std::vector<int>&)>& op);
    void runNamedOperation (undonames::Action action, const std::function<std::vector<int> (Pattern&, const std::vector<int>&)>& op); // (round 190td)
    void showMoreMenu();
    juce::PopupMenu moreMenu(); // (the menu showMoreMenu shows)
    juce::PopupMenu customisedMoreMenu(); // round 190tr (#300): moreMenu with the user's edits (Customize › Menus)
    void updateScrollBars();
    void previewOn (int key, float velocity);
    // previewOn for a note the mouse placed, dragged or edited: silent while playing unless previewWhilePlaying (#183)
    void previewEdit (int key, float velocity);
    float keyVelocityAt (int x, int key) const; // velocity of a click on the keyboard at x
    void previewOff();
    void visibilityChanged() override;

    bool isSelected (int index) const;
    std::vector<int> channelNotes() const;           // indices of the channel's notes
    std::vector<int> selectionOrAll() const;         // selection, or all of the channel's notes if empty
    void setSelection (std::vector<int> indices);
    void sortNotes();                                // sorts while keeping the selection (no undo step)
    bool dragNotesValid() const; // round 190rb: the notes a drag holds are still the pattern's
    void editNotes (const std::function<void (Pattern&)>& edit, bool undoable = true);
    // Freeze (round 190ay): the notes of a frozen channel are read-only. True = the channel shown is frozen; the hint
    // bar says "Unfreeze to edit" (the edit is refused, not silently dropped).
    bool refuseFrozenEdit();
    void applyVelocity (int fromX, int toX, int y);
    float laneValue (const Note& n) const;          // 0..1 of the chosen property
    void setLaneValue (Note& n, float value) const; // inverse
    bool laneIsBipolar() const;
    bool laneIsChance() const;
    void addNoteLanes();
    void setNotesMuted (bool mute); // the selection (or all notes)
    void togglePorta(); // porta notes glide from the previous note (toggles the channel's porta)

    void deleteSelection();
    void copySelection();
    std::vector<Note> visibleGhostNotes() const; // round 177d: the ghost notes on show, as notes (song pattern ticks)
    void copyGhostNotes();
    void paste();
    std::int64_t pasteOffset() const; // issue #211: how far Ctrl+V moves the clipboard (core/PastePlace.h)
    void duplicateSelection();
    void nudge (std::int64_t ticks, int keys);

    AudioEngine& engine;
    juce::ScrollBar hBar { false };
    ui::WheelScrollBar vBar { true }; // hBar is hidden: the overview strip scrolls sideways (vBar: issue #336)
    OverviewBar overview;
    juce::Component overviewGapBlock; // round 190uo: the band between the overview strip and the ruler takes clicks and does nothing
    void paintOverview (juce::Graphics& g, juce::Rectangle<float> area, double total);
    std::size_t overviewSignature = 0; // the notes drawn in the overview (repaints it when they change)
    // round 190gp: the song stamp, pattern and channel the signature was last worked out for (a paint — each playhead
    // column too — hashed every note of the pattern; the notes change only with the song, whose stamp moves then)
    std::uint64_t overviewStamp = 0;
    int overviewPattern = -1, overviewChannel = -1;
    ToolStrip tools { false };
    int titleInsetLeft = 0, titleInsetRight = 0; // the window's title and buttons share the toolbar row
    ChannelBox channelBox;
    SnapBox snapBox { true };         // "Main" (the toolbar snap) or this editor's own grid
    juce::TextButton liveGridButton;  // round 190hr: docked, the reference's grid value ("1/16 ▾") and its menu
    IconButton ghostButton { "ghosts", Icon::ghost };
    IconButton scaleSnapButton { "scaleSnap", Icon::scaleSnap }; // snap to the scale (next to the scale box)
    IconButton moreButton { "more", Icon::more }; // note operations, left-edge resize, MIDI import/export
    IconButton playButton { "play", Icon::play }; // FL's "Play / pause pattern" (EEPlayBtn); right-click: back to the last start
    IconButton followButton { "follow", Icon::follow }; // Follow (auto scrolling) on/off, EditorGlobals (round 162)
    void quantizeOperation (int kind); // 0 = starts, 1 = starts and lengths (quick quantize), 2 = starts 50% toward the grid
    // what the bottom lane edits: velocity, pan or fine pitch, a control's events (round 192c: its list is brought up to date as it opens)
    struct LaneBox final : juce::ComboBox
    {
        std::function<void()> beforePopup;
        void showPopup() override
        {
            if (beforePopup)
                beforePopup();
            juce::ComboBox::showPopup();
        }
    };
    LaneBox laneBox;
    // round gap190og (detail-047): Live's Velocity Controls footer (docked, Live look, the Velocity lane shown)
    class LiveAmountBox;
    liveclip::PillButton liveRandomize { "liveRandomize" };
    std::unique_ptr<LiveAmountBox> liveRandomAmount;
    int laidFooter = 0; // the footer height the last layout gave
    // --- round 190on (P10): the stacked lanes above the bottom one (core/StackedLanes.h) ---------------------------------
    struct StackedLane
    {
        stackedlanes::Lane spec;
        LaneBox box;
        juce::TextButton close { juce::String::fromUTF8 ("\xc3\x97") };
    };
    std::vector<std::unique_ptr<StackedLane>> stacked;
    float bottomWeight = 1.0f;
    bool stackingWas = false;
    juce::TextButton addLaneButton { "+" };
    // what the lane handlers and the lane painting act on: a stacked lane while a gesture or a paint pass is in it
    int laneOverride = 0, paintingLane = -1, heldLane = -1, boundaryDrag = -1, boundaryLastY = 0;
    juce::Rectangle<int> laneAreaOverride;
    struct LaneScope
    {
        LaneScope (PianoRollComponent& o, int index);
        ~LaneScope();
        PianoRollComponent& owner;
        int savedId, savedPainting;
        juce::Rectangle<int> savedArea;
    };
    std::vector<juce::Rectangle<int>> laneAreas() const; // stacked lanes top to bottom, then the bottom lane
    int laneId() const noexcept { return laneOverride != 0 ? laneOverride : paintLaneBoxId != noPaintLane ? paintLaneBoxId : laneBox.getSelectedId(); }
    // Round 190sz (QUEUE item 29): the lane box's choice read once for the length of a paint (paint() sets it). The
    // velocity lane's loop asked the combo box (a walk over its menu items) two to three times for each of the pattern's
    // notes: a fifth of the Piano roll's paint with 10,000 notes
    static constexpr int noPaintLane = -2147483647 - 1;
    int paintLaneBoxId = noPaintLane;
    juce::String laneValueText (float value) const; // round 190pm
public:
    juce::PopupMenu repeatsMenu(); // round 190pm: Ratchets, Condition, Fill (also --snapshot)
private:
public:
    static juce::String conditionText (const Note& n); // round 190pm: "Always", "First pass", "2:4", "Not first, 1:2"
private:
    juce::String laneName() const;
    int stackedLaneId (const StackedLane& lane) const;
    int stackedLaneAt (juce::Point<int> p) const;  // -1: none
    int laneBoundaryAt (juce::Point<int> p) const; // k: the line under lane k (k + 1 below it); -1: none
    void enterLane (int index);                     // the override for stacked lane `index` (-1: none)
    void addStackedLane();
    void removeStackedLane (int index);
    void saveStackedLanes();
    void loadStackedLanes();
    void rebuildStackedBoxes();
    class ScaleBox final : public IconComboBox
    {
    public:
        using IconComboBox::IconComboBox;
        // The menu a click opens instead of the box's item list (issue #203, FL's View › Scale highlighting menu). The box
        // shows it itself, so it also has to close it: ComboBox::showPopupIfNotActive() marks the box as having a menu
        // open before showPopup(), and ComboBox clears that mark from the result callback of the menu *it* shows. With a
        // menu of our own, a click after the first one did nothing (the mark stayed set).
        std::function<juce::PopupMenu()> onPopup;
        bool rightClickKeepsOpen = false; // (round 190ri) FL: "Right-click: multi-select menu options"
        void showPopup() override
        {
            if (onPopup == nullptr)
            {
                IconComboBox::showPopup();
                return;
            }
            const juce::Component::SafePointer<ScaleBox> box (this);
            if (rightClickKeepsOpen)
                watch = std::make_unique<ButtonWatch>();
            onPopup().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                                     [box] (int result) {
                                         if (box == nullptr)
                                             return;
                                         const auto again = box->watch != nullptr && box->watch->right && result != 0;
                                         box->watch.reset();
                                         box->hidePopup();
                                         if (again) // (the item's own action runs first)
                                             juce::MessageManager::callAsync ([box] { if (box != nullptr && box->isShowing()) box->showPopup(); });
                                     });
        }

    private:
        // the button of the last press while the menu is open
        struct ButtonWatch final : juce::MouseListener
        {
            ButtonWatch() { juce::Desktop::getInstance().addGlobalMouseListener (this); }
            ~ButtonWatch() override { juce::Desktop::getInstance().removeGlobalMouseListener (this); }
            void mouseDown (const juce::MouseEvent& e) override { right = e.mods.isRightButtonDown(); }
            bool right = false;
        };
        std::unique_ptr<ButtonWatch> watch;
    };
    // chord created on each click (like FL's "stamp"); round 190nu: a click opens the Stamp menu (FL's stamp button opens
    // its menu), with the Scale degree chord and its options on top
    ScaleBox chordBox { Icon::chord };
    IconButton slideButton { "slide", Icon::slide }; // new notes slide (like FL's slide tool)
    // issue #523 (round 190zs-B): FL's Porta toggle beside Slide (FL 2026's TEventEditForm.PortaBtn, hint "Portamento", key O):
    // new notes are porta notes. Clicking a note with the Draw / Paint tools sets both toggles and the note colour from it
    // (FL's PianoPanelMouseUp 0xe67110, REA in B/NOTES.md)
    IconButton portaButton { "porta", Icon::porta };
    bool adoptOnRelease = false; // the press grabbed (or made) a note whose slide / porta / colour the release takes
    void adoptNoteProperties (const Note& n); // the toggles and the note colour from a clicked note (FL)
    // scale highlighted on the keyboard rows. Issue #203 (round 190ll): its list held every scale on each of the 12
    // roots (C Major, C# Major, ... B Locrian). In the FL layout a click opens FL's View › Scale highlighting menu
    // instead (its "Root note" and "Scale" sections: one root, one scale); docked in the Clip-launch and Simple layouts
    // the root and the scale are two boxes side by side, as Live's Clip View "Scale" (root | scale name) and BandLab's
    // Smart View (key | scale). This box stays the one place the choice lives (its ids, the saved data, the tests).
    ScaleBox scaleBox { Icon::keyboard };
    juce::ComboBox scaleRootBox, scaleNameBox; // (issue #203: docked in the Clip-launch / Simple layouts)
    int splitRoot = 0;                         // the root box's choice while no scale is chosen
    bool splitScaleBoxes() const noexcept { return fitKeysToNotes; }
    void refreshScaleBoxes();
    // note colour groups (FL's 16 note colours; REA round 153): new notes get `noteColour`; the swatch opens a menu
    // that picks it, colours the selection and selects by colour
    class ColourSwatch final : public juce::Button
    {
    public:
        ColourSwatch() : juce::Button ("noteColour") {}
        int colourIndex = 0;
        void paintButton (juce::Graphics& g, bool over, bool down) override;
    };
    ColourSwatch colourButton;
    int noteColour = 0;
    void showColourMenu();
    void colourSelection (int colour);   // one undo step
    void selectByColour (int colour);    // the channel's notes of that colour
    juce::PopupMenu selectMenu();        // FL's Select submenu (invert, odd, random, muted, overlapping, stacked, colour)
    // chord readout (FL 2026's chord detection): the chord of the held MIDI / typing-piano keys, else of the
    // selected notes
    juce::Label chordLabel;
    void updateChordReadout();
    void showKeyMenu (int key); // right-click on the keyboard: key labels of the channel
    std::vector<int> chordIntervals() const;
    bool chordTopDown = false; // the chord stamp puts the clicked key on top (FL 2026's top-down mode)
    // FL's Stamp › "Only one" (EEChordTempMenu, AutoCheck, off in FL's DFM; round 190zp-c): the chosen stamp is used for one
    // click, then the stamp goes back to (none)
    bool stampOnlyOne = false;
    void stampUsed();
public:
    juce::PopupMenu stampMenuForCheck() { return stampMenu(); }
    void stampUsedForCheck() { stampUsed(); }
    int stampIdForCheck() const { return chordBox.getSelectedId(); }
    void setStampIdForCheck (int id) { chordBox.setSelectedId (id, juce::sendNotificationSync); }
private:
    // --- round 190nu (discussion #105; core/KeyRegions.h): key regions and the Scale degree chord ----------------------
    static constexpr int degreeStampId = 1000; // the chord box's "Scale degree chord" item
public:
    bool isDegreeStamp() const { return chordBox.getSelectedId() == degreeStampId; }
    void setDegreeStamp (bool on) { chordBox.setSelectedId (on ? degreeStampId : 1, juce::sendNotificationSync); }
    // its options (saved with the UI options): the chord's size, the inversion, and "Hear the chord before clicking"
    static inline keyregions::DegreeSize degreeSize = keyregions::DegreeSize::triad;
    static inline int degreeInversion = 0;
    static inline bool degreeHear = true;
    // the scale in force at `tick`: its key region's (a key marker), else this editor's own (the scale box / Automatic)
    keyregions::Degrees scaleDegreesAt (std::int64_t tick) const;
    // the keys a click on `key` at `tick` writes with the chosen stamp (the first leads the drag): the chord shape on the
    // scale-snapped key, or the Scale degree chord in the region's key; one key without a stamp (or without a key)
    std::vector<int> stampKeys (int key, std::int64_t tick) const;
    // key markers (FL's Time markers › Add key marker; LYNX: a key region over the time selection)
    void addKeyMarker (std::int64_t tick, const keyregions::State& state);
    void addKeyRegion (std::int64_t from, std::int64_t to, const keyregions::State& state);
    juce::PopupMenu getMarkersMenuForSnapshot() { return markersMenu(); }
    juce::PopupMenu getPatternMarkerMenuForSnapshot (int index) { return patternMarkerMenu (index); }
    // the ghost of the chord a click would write (the Scale degree chord), at the mouse; its keys and label
    void hoverDegreeForSnapshot (juce::Point<int> at) { updateDegreeGhost (at); }
    std::vector<int> degreeGhostKeys() const { return degreeGhost.keys; }
    juce::String degreeGhostLabel() const { return degreeGhost.label; }
    bool degreeHearRunning() const { return degreeHearTimer.isTimerRunning(); }
    juce::Point<int> pointForSnapshot (int key, std::int64_t tick) const { return { (int) tickToX ((double) tick) + 4, keyToY (key) + rowHeight / 2 }; }
private:
    struct DegreeGhost
    {
        std::int64_t tick = -1, length = 0;
        std::vector<int> keys;
        juce::String label;
    } degreeGhost;
    void updateDegreeGhost (juce::Point<int> at);
    void clearDegreeGhost();
    juce::Rectangle<int> degreeGhostArea() const;
    juce::PopupMenu keyChoiceMenu (const keyregions::State& current, std::function<void (keyregions::State)> pick);
public:
    // FL's key menu (Root note | Scale) for any key marker (round 190ti: the Playlist's Add key marker too); `tonic` is
    // the root shown when `current` is no key (−1: C)
    static juce::PopupMenu keyChoiceMenu (const keyregions::State& current, int tonic, std::function<void (keyregions::State)> pick);
private:
    juce::PopupMenu degreeOptionsMenu();
    juce::PopupMenu patternMarkerMenu (int index);
    // "Hear the chord before clicking": after a short rest of the mouse, the ghost chord sounds (no timer otherwise)
    juce::TimedCallback degreeHearTimer { [this] { degreeHearStep(); } };
    void degreeHearStep();
    void stopDegreeHear();
    int degreeHearStage = 0;
    std::vector<int> degreeSounding;
    int degreeSoundingChannel = -1;
    bool inScale (int key) const;
    int scaleRoot() const;  // 0..11
    int scaleIndex() const; // index into notetools::scales(), 0 = none (also Automatic)
    // FL's View › Scale highlighting › Automatic (round 190jv, core/ScaleDetect.h): the scale box's item, the key guessed
    // from the edited notes (scaledetect: 0..11 major, 12..23 minor, -1 none) and what it was guessed from
    static constexpr int autoScaleId = 2; // (between "No scale" = 1 and the scales, s * 100 + root + 1)
    bool isAutoScale() const { return scaleBox.getSelectedId() == autoScaleId; }
    void updateAutoKey();
    int autoKey = -1;
    bool autoKeyValid = false, autoKeyAllChannels = false;
    std::uint64_t autoKeyStamp = 0;
    int autoKeyPattern = -1, autoKeyChannel = -1;
    std::vector<int> autoKeySelection;
    juce::PopupMenu scaleHighlightMenu(); // View › Scale highlighting
    int snapKey (int key) const; // the key itself, or the nearest in-scale key while scale snap is on
    scalesnap::Scale snapScale() const; // the chosen scale and the Snap to scale switch (core/ScaleSnap.h)
    void publishScale();
    bool scaleSnap = false;
    double panStartTicks = 0.0;
    int panStartY = 0;
    void zoomAroundCentre (double factor);
    void zoomToBars (int bars);
    void zoomToSelection();
    void zoomAll();
    void centreOnPlayhead();

    // Round 190qe (TOP-NEXT R1, core/EditorFeel.h): the view runs while notes, a selection box, a brush stroke or a lane
    // stroke (velocity, the event lanes) are dragged past the editor's edge (FL's measured law in the Pattern layout, the
    // Live-like one elsewhere; up and down too for the notes); the view stack of "Zoom to the selection"; the zoom glide;
    // the selection history
    edgescroll::Scroller edgeScroller;
    std::optional<juce::MouseEvent> edgeDragEvent;
    bool edgeLayout = false;
    double dragDownTick = 0.0;
    int dragDownContentY = 0;
    bool edgeOnLane() const;
    bool edgeScrollsX() const;
    bool edgeScrollsY() const;
    bool edgeScrollFrame (double nowMs);
    bool feelFrame (double nowMs);
    viewstack::Stack viewStack;
    glide::Glide viewGlide;
    viewstack::View currentView() const;
    void applyView (const viewstack::View& v);
    void showView (const viewstack::View& v);
    viewstack::View clampedView (const viewstack::View& v);
    void settleViewGlide();
    double keyZoomAnchorPx() const;
    struct NoteKey
    {
        int channel = 0, key = 0;
        std::int64_t start = 0, length = 0;
        bool operator== (const NoteKey&) const = default;
        auto operator<=> (const NoteKey&) const = default;
    };
    std::vector<NoteKey> noteKeys (const std::vector<int>& indices) const;
    selhistory::History<NoteKey> selectionHistory;
    std::vector<NoteKey> selectionAtPress;

public:
    void restoreSelection();
    void previousView();
    bool edgeScrollRunning() const noexcept { return edgeScroller.isRunning(); }
    std::size_t viewStackDepth() const noexcept { return viewStack.depth(); }
    bool feelFrameForTests (double nowMs) { return feelFrame (nowMs); }
    juce::Rectangle<int> laneAreaForSnapshot() const { return velocityArea(); }
    // round 192c (src/Lanes192cCheck.inc): the lane's list as it opens, the clip it shows, and where that clip's point is
    juce::ComboBox& laneBoxForCheck() { refreshLaneList(); return laneBox; }
    int laneIdForCheck() const { return laneBox.getSelectedId(); }
    juce::String clipLaneTitleForCheck() const { return clipLaneIndex() >= 0 ? clipLaneTitle (clipLaneView()) : juce::String(); }
    rollclips::Place clipLanePlaceForCheck() const { return clipLanePlace(); }
    int clipLanePiecesForCheck() const { return (int) clipLaneView().lane.pieces.size(); }
    juce::Point<float> clipLanePointForCheck (int point, int piece = 0) const
    {
        const auto v = clipLaneView();
        return clipPointAt (v, v.lane.pieces[(std::size_t) piece], point);
    }
    viewstack::View viewNowForTests() const { return currentView(); }

private:
    juce::PopupMenu toolsMenu();

    // --- scripts (Tools › Scripts: FL's Piano roll scripts, round 190as; ui/PianoRollScripts.cpp) ---------------------
    struct ScriptRef
    {
        juce::String name;  // menu name
        juce::String key;   // the form memory's key (the script's path, or "lynx:<name>")
        std::string source; // a built-in script's text (a file is read when it runs)
        juce::File file;
    };
    struct ScriptJob;
    struct ScriptResult;
    juce::PopupMenu scriptsMenu();
    void addScriptItems (juce::PopupMenu& menu);
    void runScript (const ScriptRef& ref);
    void runLastScript();
    void scriptStep (std::shared_ptr<ScriptJob> job, std::vector<scriptform::Form> answers, bool preview);
    void scriptFinished (std::shared_ptr<ScriptJob> job, ScriptResult& result, bool preview, std::uint64_t ticket);
    bool scriptTargetStill (const ScriptJob& job) const;
    void showScriptError (const ScriptJob& job, const juce::String& error); // (round 190xt)
    void showScriptPattern (const Pattern& pattern, const std::vector<int>& select, bool undoable);
    void commitScript (const ScriptJob& job, const Pattern& result, const std::vector<int>& select, std::int64_t from, std::int64_t to, bool takeTimeSelection);
    void showScriptText (const juce::String& title, const juce::String& text);
    ScriptRef lastScript;
    bool scriptBusy = false;
    std::shared_ptr<ScriptJob> runningScript; // (round 190xt: the run Stop ends)
public:
    // round 190xt (audit UX-scriptPanel-D01): Tools › "Stop the running script" (also --selftest)
    void stopRunningScript();
    bool isScriptRunning() const noexcept { return scriptBusy; }
private:
    std::uint64_t scriptTicket = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::PopupMenu midiMenu();

    // hover: what a click would hit (drives the cursor, the highlight and the hint)
    struct Hover
    {
        int note = -1, ghost = -1, key = -1;
        gesture::Zone zone = gesture::Zone::outside;
        bool stretch = false; // the selection's stretch handle
        bool operator== (const Hover& o) const
        {
            return note == o.note && ghost == o.ghost && key == o.key && zone == o.zone && stretch == o.stretch;
        }
    };
    Hover hover;
    juce::Point<int> lastMouse { -1, -1 };
    // round 190mf (DL-80): the marker whose value Live's lane header shows (set while the lane paints)
    struct LiveVelocityReadout
    {
        int note = -1;
        float y = 0.0f;
        int value = 0;
    };
    mutable LiveVelocityReadout liveVelocityReadout;
    bool liveLaneHover = false;
    Hover hoverAt (juce::Point<int> p) const;
    gesture::Target targetAt (const Hover& h) const;
    // the left press's action for the hint and the cursor: the editors' shared table with the Piano roll's own Ctrl and
    // Draw+Shift rules (round 190up: FL's Ctrl+click selects the note alone; Draw+Shift adds in stretch mode, or selects
    // with the LYNX extra shiftSelectsInDraw)
    gesture::Action leftActionFor (const Hover& h, juce::ModifierKeys mods) const;
    void updateHover (juce::Point<int> p, juce::ModifierKeys mods);
    void updateCursor (juce::ModifierKeys mods);
    void applyLaneValue (int x, float value, int fromX); // sets the lane value of the notes between fromX and x
    // Alt+wheel (FL 2026, round 166e): `note` < 0 = the selection, else that note alone; the note is heard (with the
    // selection: the selected note nearest to `mouse`), and a single note's properties become the new-note template
    void wheelNoteProperty (int note, float deltaY, bool fine, juce::Point<int> mouse);
    noteedit::NoteTemplate noteTemplate; // FL: the properties new notes get from the last clicked note (round 166e)
    juce::uint32 wheelPreviewSerial = 0;
    void postDragHint (const juce::MouseEvent& e); // what the gesture in progress does (hint bar)
    juce::uint32 lastWheelEdit = 0;    // wheel edits within a burst are one undo step
    std::vector<Note> laneOriginals;   // right-drag line / Shift+drag: the pattern's notes when it started

    // MPE lanes (round 190hy, issue #108; core/NoteCurves.h). Lane ids are laneMpePitch … laneMpePressure.
    bool mpeStacked = false;           // the Clip-launch MPE tab: three lanes stacked
    int mpeDragLane = 0, mpeDragNote = -1, mpeDragPoint = -1, lastMpeX = 0, lastMpeY = 0;
    float mpeDragRange = 1200.0f;      // the pitch lane's half range (cents) when the drag started (kept while it lasts)
    juce::uint32 mpeCreatedAt = 0;     // a click that drew a point: the double click that follows does not delete it
    std::vector<std::pair<juce::Rectangle<int>, int>> mpeLaneAreas() const; // (area, lane id) shown now; none = not an MPE lane
    int mpeLaneAt (juce::Point<int> p, juce::Rectangle<int>* area = nullptr) const;
    float mpePitchRange() const;       // half range of the pitch lane: ±12, ±24 or ±48 semitones, as the curves need
    float mpeNorm (int lane, float value, float range) const noexcept;  // a curve value -> 0..1 of the lane's height
    float mpeValue (int lane, float norm, float range) const noexcept;  // and back
    static float mpeBase (int lane, const Note& n) noexcept;           // the lane's value without a curve
    int mpeNoteAt (int x) const;       // the note an MPE lane edits at x: a selected one first, else the latest started
    int mpePointAt (int note, int lane, juce::Rectangle<int> area, juce::Point<int> p, float range) const;
    void paintMpeLane (juce::Graphics& g, juce::Rectangle<int> area, int lane, float range);
    void paintMpePitchOnNotes (juce::Graphics& g, juce::Rectangle<int> grid);
    bool mpeMouseDown (const juce::MouseEvent& e);
    bool mpeMouseDrag (const juce::MouseEvent& e);
    bool mpeDoubleClick (const juce::MouseEvent& e);
    void editNoteCurves (int note, const std::function<void (Note&)>& edit);
    // round 190jd, the MPE tab as Live 12.4's (core/MpeTab.h): pitch on the notes, Slide / Pressure / Velocity / Release
    // Velocity lanes from the "Show Lane:" menu, click-on-the-line points, a value ghost point on hover
    int mpeFocusLane = laneMpePressure; // the footer names the lane edited last (Live: "Pressure", then "Slide")
    float mpeBendStart = 0.0f;          // the pitch point's cents when its drag started
    int mpeBendY0 = 0;
    juce::Point<float> mpeGhost { -1.0f, -1.0f }; // the value ghost point under the mouse (x < 0: none)
    juce::String mpeGhostText;
    static int mpeLaneIdOf (mpetab::Lane lane) noexcept;
    juce::Rectangle<int> mpeFooterArea() const;   // under the stacked lanes: ▾ "Show Lane" + the focused lane's name
    juce::Rectangle<int> mpeGhostBounds() const;
    juce::PopupMenu mpeLaneMenu();
    mpetab::HitResult mpeLaneHit (int note, int lane, juce::Rectangle<int> area, juce::Point<int> p, float range) const;
    std::pair<int, int> mpePitchPointAt (juce::Point<int> p) const; // (note, point) of a selected note's pitch curve
    bool mpePitchMouseDown (const juce::MouseEvent& e, int hit, bool onEdge);
    bool mpePitchDoubleClick (const juce::MouseEvent& e);
    void updateMpeGhost (juce::Point<int> p);
    void paintMpeValueLane (juce::Graphics& g, juce::Rectangle<int> area, int lane);
    void paintMpeTabFrame (juce::Graphics& g);    // the stacked lanes' left column (icon, scale) and the footer
    static float mpeValueLaneValue (int lane, const Note& n) noexcept;
    static void setMpeValueLaneValue (int lane, Note& n, float v) noexcept;
    float laneSetValue = 0.0f;
    // pattern event lanes in the lane box (ids eventLaneIdBase + k; REA round 146)
    static constexpr int eventLaneIdBase = 100;
    lanetargets::List eventTargets;
    std::vector<AutomationTarget> recentTargets; // (the controls moved last, as the list last opened had them)
    int laneListChannel = -1;                    // the channel whose controls the list has
    void addEventItems (juce::ComboBox& box);    // the list's sections under the note properties
    void refreshLaneList();
    // round 192c (Discussion 534, LYNX extra; PianoRollClipLanes.cpp): the automation clips that play over the pattern's place in the
    // Playlist, in the bottom lane's list (ids clipLaneIdBase + k)
    static constexpr int clipLaneIdBase = 10000;
    std::vector<rollclips::Lane> clipLanes;
    int lastNoteLane = 1; // (laneVelocity: the note property shown last, back when the clip shown is gone)
    struct ClipLaneView
    {
        rollclips::Place place;
        rollclips::Lane lane; // automation -1: the lane shows no clip
        juce::Rectangle<int> area;
        float yOf (float value) const noexcept;
        float valueOf (float y) const noexcept;
    };
    struct ClipLaneHit
    {
        int piece = -1, point = -1, handle = -1;
    };
    struct ClipDrag
    {
        rollclips::Place place;
        rollclips::Piece piece;
        int automation = -1, point = -1, y = 0;
        float tension = 0.0f, sign = 1.0f;
        juce::ModifierKeys mods;
    } clipDrag;
    rollclips::Place shownPlace; // (the place painted last: the lane follows the song position)
    bool clipDragging() const noexcept { return drag == Drag::clipPoint || drag == Drag::clipBend; }
    int clipLaneIndex() const noexcept;  // the clip the lane shows (-1: another lane)
    int clipLaneChosen() const noexcept; // the chooser's, also while the MPE tab hides it
    rollclips::Place clipLanePlace() const;
    ClipLaneView clipLaneView() const;
    juce::Point<float> clipPointAt (const ClipLaneView& v, const rollclips::Piece& piece, int point) const;
    juce::Point<float> clipHandleAt (const ClipLaneView& v, const rollclips::Piece& piece, int point) const;
    ClipLaneHit clipLaneHit (const ClipLaneView& v, juce::Point<int> pos) const;
    juce::String clipLaneName (int index) const;
    juce::String clipLaneTitle (const ClipLaneView& v) const;
    void paintClipLane (juce::Graphics& g);
    juce::String clipLaneClosedText (const ClipLaneView& v, int x) const;
    void clipLaneDown (const juce::MouseEvent& e);
    void clipLaneDrag (const juce::MouseEvent& e);
    std::int64_t clipLaneTick (int x, bool snapped) const;
    ui::Hint clipLaneHint (juce::Point<int> p) const;
    void rebuildLaneBox (std::optional<AutomationTarget> shown = std::nullopt, bool force = false);
    void drawEvents (int fromX, int toX, int y, bool erase);
    int keyZoomKey = 60, keyZoomStartRow = 14, keyZoomCentreY = 0; // the key whose centre stays at keyZoomCentreY
    gesture::HeightZoomDrag keyZoomDrag;
    gesture::SpanZoomDrag timeZoomDrag;
    void beginKeyZoom (const juce::MouseEvent&);
    // round 190j: the zoom wheel (FL's VZoomSelect) at the right end of the overview strip
    static constexpr int zoomWheelSize = 16;
    magiclasso::Trail lassoPath; // FL's Magic lasso (round 190mp, DE-71): the mouse trail while the option is on
    bool zoomWheelHover = false; // (round 190he, issue #152 "no vertical zoom found": the box lights up under the mouse)
    juce::Rectangle<int> zoomWheelArea() const;
    int zoomAnchorKey() const; // the key whose centre stays put: the middle of the notes in view, else of the view
    void setRowHeightAround (int height, int key, int centreY);
    void beginTimeZoom (const juce::MouseEvent&);

    // smooth wheel scrolling
    gesture::Glide glideX, glideY;
    bool gliding = false;
    // `immediate`: a trackpad's smooth scroll moves the view at once (the fingers carry it; round 170e)
    void glideBy (double ticks, double pixels, bool immediate = false);
    void glideFrame();
    gesture::ZoomGlide zoomGlide; // round 190wv (W4 P1): Ctrl+wheel zoom on the display's frames
    void zoomGlideFrame();
    ui::OnDemandVBlank vblank { *this, [this] { glideFrame(); zoomGlideFrame(); return gliding || zoomGlide.active; } }; // (attached only while gliding)
    ui::FrameTicker frames { *this, [this] (double ms) { return playheadFrame (ms); } };
    // round 190ip: while playing, the GPU moves the playhead over the view (ui/MotionOverlay.h) instead of repainting its
    // column every frame; stopped (or when the overlay cannot) it is painted as before
    void paintPlayheadAt (juce::Graphics& g, float x);
    ui::MotionOverlay gpuPlayhead { *this, [this] (juce::Graphics& g, float x) { paintPlayheadAt (g, x); } };
    ui::MotionOverlay::Mark playheadMark() const;
    juce::Rectangle<int> playheadColumn (double tick) const;

    double pixelsPerTick = 24.0 / ticksPerStep; // 24 px per step
    double scrollTicks = 0.0;
    int scrollY = (127 - 84) * rowHeight;       // starts showing roughly C6..C3

    Drag drag = Drag::none;
    // round 190rw (Q1, ui/DragSongWatch.h): the song replaced under a held drag (undo, an Online Session guest, Remote
    // Control, a plugin load...): the drag goes on only while the pattern's notes are the ones it holds, else it ends with
    // no write (notes have no ids: the pattern, the channel and a fingerprint of the notes are compared)
    ui::DragSongWatch dragWatch;
    std::uint64_t dragNotesPrint = 0;
    bool dragAbandoned = false;
    std::uint64_t notesPrint() const;
    bool dragSurvivesSwap();
    int dragNote = -1;              // grabbed note (reference for snap and preview)
    std::vector<int> dragIndices;   // notes that follow the drag
    std::vector<Note> dragOriginals;
    std::int64_t grabOffset = 0;    // note tick - mouse tick at drag start
    std::int64_t lastLength = ticksPerStep * 2;
    int previewKey = -1;
    int lastScaleDragKeys = 0; // (a snap-to-scale drag: the scale steps last applied)
    NoteMask litKeys {}; // keys sounding on the channel(s) shown: lit on the keyboard (issue #14, FL)
    // round 190pf (research190oe P13): the Chord lane's chord at the song position, while "Highlight the Chord lane's
    // chord" is on (the timer compares it; the grid repaints only when it changes)
    chordlane::Highlight shownChord {};
public:
    chordlane::Highlight chordHighlightForShot() const noexcept { return shownChord; }
    void setChordHighlightForShot (chordlane::Highlight h) { shownChord = h; repaint(); }
private:
    NoteMask soundingNow() const;
    bool isLit (int key) const noexcept { return key >= 0 && key < 128 && ((litKeys[(std::size_t) (key >> 6)] >> (key & 63)) & 1u) != 0; }
    double playheadTick = -1.0;
    juce::Rectangle<int> liveHeldArea; // round 177d: where the held notes of a take were last drawn

    std::vector<int> selection;     // indices into Pattern::notes, sorted
    std::vector<int> selectionBefore; // selection at the start of a Shift+rectangle
    // round 190up (FL 2026, live check raw/g03, g07, h1, h2): a Shift box adds its notes to the selection or takes them out,
    // as the first note it takes in was (unselected: adds; selected: takes out); 0 until the box takes in a note
    int boxMode = 0;
    juce::ModifierKeys downMods;      // modifiers at the click (locks start when Shift/Ctrl are pressed later)
    // the channel box's bold "All" (issue #12): every channel's notes in the pattern are editable at once (new notes
    // still go to the selected channel); off again when another channel is picked
    bool allChannels = false;
    static constexpr int allChannelsId = 100000; // its id in channelBox
    bool edits (const Note& n) const noexcept { return allChannels || n.channel == engine.getSelectedChannel(); }
    void setAllChannels (bool on);
    bool showGhosts = true;
    bool editGhosts = false;          // Ctrl+Alt+V: a press on a ghost note edits it (switching to its channel)
    // the selection's stretch handle (R5): drag it to scale the selected notes in time
    juce::Rectangle<float> stretchHandle() const;
    std::int64_t stretchAnchor = 0, stretchEnd = 0;
    // drum brush: lays one note per grid cell and key
    void drumPaintAt (juce::Point<int> p, bool snapOn);
    std::int64_t lastDrumCell = -1;
    int lastDrumKey = -1;
    // the left edge of a note resizes it (Ctrl+Alt+Home switches it). Round 190td (QUEUE 0.1.33 item 76, capture 190td
    // F1): FL 2026's Edit › "Allow resizing from left" is off, its left edge moves the note; so in the Pattern layout it
    // starts off, the Clip-launch and Simple layouts keep it on (Live and BandLab resize a note from either end). The
    // menu or the key sets it for every layout.
    std::optional<bool> resizeFromLeftChoice;
    bool resizeFromLeft() const noexcept { return resizeFromLeftChoice.value_or (layoutstyle::current() != layoutstyle::Style::pattern); }
    void toggleResizeFromLeft() noexcept { resizeFromLeftChoice = ! resizeFromLeft(); }
    bool startedOnEmpty = false, erasedSomething = false, holdExpired = false;
    // Round 190mr (DE-63; capture 190mr A1.2): FL's click-and-hold functions (F10 › General › Input › "Click-and-hold &
    // special gesture functions", core/FlSettings.h clickHold, off as in FL). A press that stays still: from 390 ms a
    // thin ring grows clockwise from 12 o'clock at the mouse, and at 750 ms — on a note: a clone one grid step later is
    // what the mouse drags; on a note just added: slide, then every 750 ms porta, plain, slide…; at the resize cursor
    // between two touching notes: they are glued (and selected). A one-shot timer per press; the ring repaints on the
    // view's own timer only while a hold is pending.
    enum class Hold { none, copy, cycle, glue };
    Hold hold = Hold::none;
    int holdSerial = 0, holdStep = 0, glueA = -1, glueB = -1;
    juce::Point<int> holdDownAt, holdRingAt;
    juce::uint32 holdSince = 0;
    bool holdRing = false; // (the ring shows until the first action)
    static constexpr int holdMs = 750, holdRingFromMs = 390;
    void armHold (Hold kind, juce::Point<int> screenAt, bool ring = true);
    bool holdReadsMouse = true; // (--details190mrshot: the hold fires without a real mouse)
    void holdFired (int serial);
    juce::Rectangle<int> holdRingArea() const { return juce::Rectangle<int> (20, 20).withCentre (holdRingAt); }
    juce::uint32 createdAt = 0;       // when the last click created a note (a double click there is not an edit)
    std::int64_t nextPaintTick = 0, paintLength = 0;
    bool muteTarget = false;
    std::vector<int> touchedNotes;    // notes already muted/unmuted during this drag
    juce::Point<int> knifeFrom, knifeTo;
    std::vector<int> listenKeys;
    int listenChannel = -1;
    HeldNotes previewNotes;           // the note a click/drag previews (keyboard, notes); stops on release
    HeldNotes listenNotes;            // the Listen tool's notes under the mouse
    std::vector<std::int64_t> snapCandidates() const;
    juce::Rectangle<int> rubberBand;
    int lastVelocityX = 0;
    // round 190fz: the divider's top (the grid ends there, the event editor starts barThickness below) and where the
    // mouse took it
    int eventPaneBarTop = 0, eventPaneGrab = 0;
    void layoutEventPane(); // the grid / bar / lane heights from the remembered place and the window's height
    void eventPaneChanged(); // after a change: lay out, repaint, show the percentage, remember it
    int knownPattern = -1, knownChannel = -1;
    int knownMode = -1;                                 // (round 192e: the play mode and the opened project last seen)
    std::uint64_t knownOpenCount = 0;
    std::size_t knownNoteCount = 0;
    // round 190rs (G-31): the current pattern's note keys in index order as last seen, and the song stamp they belong to
    // (an undo / redo re-finds the selection by them, core/SelectionKeep.h)
    std::vector<NoteKey> knownKeys;
    std::uint64_t knownKeysStamp = 0;
    std::vector<NoteKey> keysInOrder() const;

    static inline std::vector<Note> clipboard;

    // round 168g
    std::int64_t timeFrom = -1, timeTo = -1;   // the time selection (ticks; -1 = none)
    bool timeFromAll = false;                  // Select all made it (issue #558)
    void selectTimeAroundSelection();          // round 190ta: FL's Ctrl+Enter
    void askMarkerPair (std::int64_t from, std::int64_t to); // round 190ta: FL's Time markers › Add two...
    void moveTimeSelection (int direction);    // round 190ta: FL's Ctrl+Left / Ctrl+Right
    std::int64_t rulerMark = -1; // issue #211 (round 190mq): the last single click on the ruler, FL's paste anchor; -1 = none
    juce::Label chordBubble;                   // "Show chord name for selection"
    juce::uint32 chordBubbleUntil = 0;
    std::vector<int> chordBubbleSelection;     // the selection it was shown for
    std::vector<int> chordPanelSelection;      // the selection the toolbar's chord panel last heard of
    juce::Component::SafePointer<juce::Component> chordHelper; // the open Chord helper (round 190mc)
    void updateChordBubble();
    void paintBackgroundWave (juce::Graphics& g, juce::Rectangle<int> grid);
    void spaceOperation (int kind);            // 0 insert, 1 slice & insert, 2 delete, 3 trim
    void insertControllerValue();              // Ctrl+I: the event lane's control at the song position
    void deleteAllNotes();
    void importMidi (const midiimport::ParsedMidi& midi, const juce::String& name);
    juce::PopupMenu fileMenu();
    juce::PopupMenu editMenu();
    juce::PopupMenu viewMenu();
    juce::PopupMenu keyLabelsMenu(); // round 190vt (QW-F15)
    juce::PopupMenu stampMenu(); // the chord stamp's list (the toolbar chord box's items)
    // FL's Piano roll › Time markers on the pattern's own markers (round 168g)
    juce::PopupMenu markersMenu();
    std::int64_t markerKeyTick() const;   // Alt+T / Ctrl+T: the time selection's start, the playhead in view, else a bar
    void editPatternMarker (std::int64_t tick, int existing); // the name dialog (existing < 0: a new marker)
    void addPatternSignatureByKey();
    int markerAtX (int x) const;          // the pattern marker drawn under x on the ruler, or -1
    void showPatternMarkerMenu (int index);

    // issue #250 (round 190oq): deleted notes fade out as FL's do (ui/DeleteFade.h); `fadeOut` before they go
    ui::DeleteFade deleteFade { *this, ui::DeleteFade::pianoRollMs };
    void fadeOut (const std::vector<int>& notes);

    ui::touchmode::Deferral touchInput { ui::touchmode::Deferral::Hooks { this, [this] (const juce::MouseEvent& e) { touchLongPress (e); },
                                                                         [this] (float dx, float dy) { touchPan (dx, dy); },
                                                                         [this] (float scale, juce::Point<float> c) { touchPinch (scale, c); } } };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRollComponent)
    std::unique_ptr<ui::TimerWhileShowing> showingTimer; // the polling timer, only while on screen (round 174f)
};
} // namespace lynx
