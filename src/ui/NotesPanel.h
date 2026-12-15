#pragma once

// The Notes window (round 190tj, issue #358; REAPER SWS's Notes window, the texts are core/ItemNotes.h). A drop-down picks
// what the text belongs to: the project (Project info's Comments: the same text as the Lyrics panel), the Playlist's
// selected track, the Mixer's selected insert, the marker the playhead is in, or the selected Playlist clip. The text
// follows the selection while the window is shown; plain text with word wrap, the editor's own undo while typing. What is
// typed reaches the project after a short pause, when the editor loses the focus or when the target changes (one undo
// step each time).
//
// Docked on the right of the Playlist (the side dock it shares with Lyrics, the Loops dock and the Finish dock) or in its
// own window (the button in its title row switches). Its check of the selection (5 Hz) runs only while it is shown.

#include <functional>
#include <memory>
#include <utility>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ItemNotes.h"
#include "ui/I18n.h"
#include "ui/TimerWhileShowing.h"

namespace lynx
{
class AudioEngine;

// round 190yv (notes 283d6c): the text's right-click menu in LYNX's words and order: Undo / Redo (the text's own undo while
// typing), Cut / Copy / Paste / Delete, Select all; each item enabled only when it would do something. JUCE's own items
// and actions underneath (its menu had "Select All" and every item enabled).
class NotesTextEditor final : public juce::TextEditor
{
public:
    void addPopupMenuItems (juce::PopupMenu& menu, const juce::MouseEvent* e) override;
};

class NotesPanel final : public juce::Component,
                         private juce::Timer
{
public:
    static constexpr int width = 340;
    // the last mode and whether the window floats (ui-options.txt "notesMode", "notesFloating")
    static inline int lastMode = 1; // (Track: the reason the window exists)
    static inline bool lastFloating = false;
    // the menus' "Notes...": opens the window on that item (set by the main window)
    static inline std::function<void (itemnotes::Kind, int)> openFor;

    struct Hooks
    {
        std::function<void()> close;          // ✕ (docked)
        std::function<void()> toggleFloating; // dock ↔ own window
        std::function<void()> optionsChanged; // the mode changed (ui-options)
        std::function<int()> selectedTrack;   // the Playlist's selected track, −1 none
        std::function<int()> selectedInsert;  // the Mixer's selected insert, −1 none
        std::function<std::pair<int, int>()> selectedClip; // the first selected Playlist clip (−1 none) and how many are selected
        std::function<double()> playheadTicks;
    };

    NotesPanel (AudioEngine& engine, Hooks hooks);
    ~NotesPanel() override;

    // the song or the selection changed: the window shows what it now edits (what is being typed is kept)
    void refresh();
    void setFloating (bool floating);
    // writes what was typed into the project now (before a save, before the window goes)
    void commit();

    itemnotes::Kind getMode() const noexcept { return mode; }
    // the mode, and for an item mode the item to show (−1: follow the selection as usual). Used by the menus' "Notes...".
    void setMode (itemnotes::Kind kind, int pinnedIndex = -1);
    itemnotes::Target getTarget() const noexcept { return target; }

    // tests / shots
    juce::String textForSnapshot() const;
    juce::String targetLabelForSnapshot() const { return targetLabel.getText(); }
    juce::String hintForSnapshot() const { return footer.getText(); }
    juce::TextEditor& editorForSnapshot() { return editor; }
    void followForSnapshot() { follow(); }
    // typing, without the message loop (JUCE's text change message comes through it)
    void typeForSnapshot (const juce::String& text)
    {
        editor.setText (text, false);
        textEdited();
    }
    juce::PopupMenu modeMenuForSnapshot() { return *modeBox.getRootMenu(); }
    juce::PopupMenu textMenuForSnapshot() // (round 190yv: the text's right-click menu as it would open now)
    {
        juce::PopupMenu m;
        editor.addPopupMenuItems (m, nullptr);
        return m;
    }
    bool followingForSnapshot() const { return isTimerRunning(); } // (the 5 Hz check runs only while shown)

    void paint (juce::Graphics& g) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    void timerCallback() override;
    void follow();             // the target of the mode from the selection
    void show (itemnotes::Target t);
    void textEdited();
    itemnotes::Target targetFromSelection() const;
    juce::String describe (itemnotes::Target t) const;
    juce::String editorText() const;

    AudioEngine& engine;
    Hooks hooks;
    juce::Label title, targetLabel, footer;
    juce::TextButton closeButton, floatButton;
    juce::ComboBox modeBox;
    NotesTextEditor editor; // (round 190yv: its own right-click menu)
    std::unique_ptr<ui::TimerWhileShowing> whileShowing;

    itemnotes::Kind mode = itemnotes::Kind::track;
    itemnotes::Target target, editedTarget;
    int pinned = -1;        // "Notes..." on an item: that item until the selection changes
    int pinnedFrom = -2;    // (the selection when it was pinned)
    int clipCount = 0;
    int shownKind = -1;  // (what the hint and the editor's empty text were last set for)
    bool shownValid = false;
    double editedAtMs = 0.0;
    juce::String shownText; // what the editor was last given from the project (or last wrote to it)
    bool dirty = false, updating = false, floating = false;
};

// "Notes..." (LYNX extra, round 190tj) at the end of an item's menu, after FL's items: the Notes window on that item
inline void addNotesMenuItem (juce::PopupMenu& menu, itemnotes::Kind kind, int index)
{
    if (NotesPanel::openFor == nullptr || index < 0)
        return;
    menu.addSeparator();
    menu.addItem (tr ("Notes..."), [kind, index] {
        if (NotesPanel::openFor != nullptr)
            NotesPanel::openFor (kind, index);
    });
}
} // namespace lynx
