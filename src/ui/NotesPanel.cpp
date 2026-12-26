#include "ui/NotesPanel.h"
#include "engine/SafeText.h"

#include "core/Lyrics.h"
#include "engine/AudioEngine.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx
{
namespace
{
constexpr double commitAfterMs = 700.0;

juce::String normalised (juce::String text) { return text.replace ("\r\n", "\n").replace ("\r", "\n"); }
juce::String utf8 (const std::string& s) { return lynx::utf8text::toJuce (s); }

// (own keys: "Notes" and "Clip" are musical notes and clipping in the tables)
juce::String modeName (itemnotes::Kind k)
{
    switch (k)
    {
        case itemnotes::Kind::project: return trc ("@notes mode: Project");
        case itemnotes::Kind::track: return trc ("@notes mode: Track");
        case itemnotes::Kind::insert: return trc ("@notes mode: Mixer insert");
        case itemnotes::Kind::marker: return trc ("@notes mode: Marker");
        case itemnotes::Kind::clip: return trc ("@notes mode: Clip");
    }
    return {};
}
} // namespace

void NotesTextEditor::addPopupMenuItems (juce::PopupMenu& menu, const juce::MouseEvent* e)
{
    // round 190yv (notes 283d6c): JUCE's performPopupMenuAction runs these ids (Delete = remove the selection, no clipboard)
    namespace ids = juce::StandardApplicationCommandIDs;
    const auto writable = ! isReadOnly();
    const auto selected = ! getHighlightedRegion().isEmpty();
    // (whether the text's undo has a step: JUCE keeps its undo private, its own menu says it)
    bool canUndo = false, canRedo = false;
    {
        juce::PopupMenu own;
        juce::TextEditor::addPopupMenuItems (own, e);
        for (juce::PopupMenu::MenuItemIterator it (own); it.next();)
        {
            const auto& item = it.getItem();
            canUndo = canUndo || (item.itemID == ids::undo && item.isEnabled);
            canRedo = canRedo || (item.itemID == ids::redo && item.isEnabled);
        }
    }
    menu.addItem (ids::undo, tr ("Undo"), canUndo);
    menu.addItem (ids::redo, tr ("Redo"), canRedo);
    menu.addSeparator();
    menu.addItem (ids::cut, tr ("Cut"), writable && selected);
    menu.addItem (ids::copy, tr ("Copy"), selected);
    menu.addItem (ids::paste, tr ("Paste"), writable && juce::SystemClipboard::getTextFromClipboard().isNotEmpty());
    menu.addItem (ids::del, tr ("Delete"), writable && selected);
    menu.addSeparator();
    menu.addItem (ids::selectAll, tr ("Select all"), ! isEmpty());
}

NotesPanel::NotesPanel (AudioEngine& e, Hooks h) : engine (e), hooks (std::move (h))
{
    setTitle (trc ("@notes window: Notes"));
    title.setText (trc ("@notes window: Notes"), juce::dontSendNotification);
    title.setFont (theme::font (theme::type::title, true));
    addAndMakeVisible (title);

    closeButton.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
    closeButton.setTooltip (tr ("Close"));
    closeButton.onClick = [this] {
        if (hooks.close)
            hooks.close();
    };
    addAndMakeVisible (closeButton);
    floatButton.onClick = [this] {
        if (hooks.toggleFloating)
            hooks.toggleFloating();
    };
    addChildComponent (floatButton);
    floatButton.setVisible (hooks.toggleFloating != nullptr);

    for (int k = 0; k < itemnotes::kindCount; ++k)
        modeBox.addItem (modeName ((itemnotes::Kind) k), k + 1);
    modeBox.setTooltip (tr ("What these notes belong to"));
    modeBox.setTitle (tr ("What these notes belong to"));
    mode = (itemnotes::Kind) juce::jlimit (0, itemnotes::kindCount - 1, lastMode);
    modeBox.setSelectedId ((int) mode + 1, juce::dontSendNotification);
    modeBox.onChange = [this] { setMode ((itemnotes::Kind) (modeBox.getSelectedId() - 1)); };
    addAndMakeVisible (modeBox);

    targetLabel.setFont (theme::font (theme::type::body, true));
    targetLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (targetLabel);

    editor.setMultiLine (true, true); // (word wrap)
    editor.setReturnKeyStartsNewLine (true);
    editor.setScrollbarsShown (true);
    editor.setFont (theme::font (theme::px (14.0f)));
    editor.setLineSpacing (1.25f);
    editor.setIndents (8, 6);
    editor.setTitle (trc ("@notes window: Notes"));
    editor.onTextChange = [this] { textEdited(); };
    editor.onFocusLost = [this] { commit(); };
    addAndMakeVisible (editor);

    footer.setFont (theme::font (theme::type::caption));
    footer.setColour (juce::Label::textColourId, theme::colour::textSecondary);
    footer.setJustificationType (juce::Justification::topLeft);
    footer.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (footer);

    setFloating (false);
    follow();
    whileShowing = std::make_unique<ui::TimerWhileShowing> (*this, static_cast<juce::Timer&> (*this), 5);
}

NotesPanel::~NotesPanel()
{
    whileShowing.reset();
    stopTimer();
    commit();
}

void NotesPanel::setFloating (bool f)
{
    floating = f;
    floatButton.setButtonText (floating ? tr ("Dock") : tr ("Float"));
    floatButton.setTooltip (floating ? tr ("Docks the panel beside the Playlist") : tr ("Opens the panel in its own window"));
    closeButton.setVisible (! floating && hooks.close != nullptr);
    title.setVisible (! floating); // (issue #562: its own window has the name in the title bar)
    resized();
}

juce::String NotesPanel::editorText() const { return normalised (editor.getText()); }
juce::String NotesPanel::textForSnapshot() const { return editorText(); }

void NotesPanel::setMode (itemnotes::Kind kind, int pinnedIndex)
{
    commit();
    mode = kind;
    lastMode = (int) kind;
    modeBox.setSelectedId ((int) kind + 1, juce::dontSendNotification);
    pinned = -1;
    pinnedFrom = -2;
    if (pinnedIndex >= 0)
    {
        pinned = -1;
        pinnedFrom = targetFromSelection().index; // (the selection as it is: a later change of it takes over)
        pinned = pinnedIndex;
    }
    if (hooks.optionsChanged)
        hooks.optionsChanged();
    follow();
}

itemnotes::Target NotesPanel::targetFromSelection() const
{
    const auto& song = engine.getSong();
    itemnotes::Target t { mode, -1 };
    switch (mode)
    {
        case itemnotes::Kind::project: t.index = 0; break;
        case itemnotes::Kind::track: t.index = hooks.selectedTrack ? hooks.selectedTrack() : -1; break;
        case itemnotes::Kind::insert: t.index = hooks.selectedInsert ? hooks.selectedInsert() : -1; break;
        case itemnotes::Kind::marker: t.index = itemnotes::markerAt (song, (std::int64_t) (hooks.playheadTicks ? hooks.playheadTicks() : 0.0)); break;
        case itemnotes::Kind::clip: t.index = hooks.selectedClip ? hooks.selectedClip().first : -1; break;
    }
    return t;
}

void NotesPanel::follow()
{
    auto t = targetFromSelection();
    if (mode == itemnotes::Kind::clip)
        clipCount = hooks.selectedClip ? hooks.selectedClip().second : 0;
    if (pinned >= 0)
    {
        if (t.index == pinnedFrom)
            t.index = pinned;
        else
            pinned = -1; // (the selection moved on: the window follows it again)
    }
    if (! itemnotes::valid (engine.getSong(), t))
        t.index = -1;
    show (t);
}

void NotesPanel::show (itemnotes::Target t)
{
    if (! dirty && ! updating && normalised (editor.getText()) != shownText)
        textEdited(); // (typed, with JUCE's change message still on its way: never overwrite it)
    if (t != target)
        commit(); // (what was typed belongs to the item it was typed for)
    const auto changed = t != target;
    target = t;
    const auto& song = engine.getSong();
    const auto has = itemnotes::valid (song, target);
    if (! dirty)
    {
        const auto want = has ? utf8 (itemnotes::get (song, target)) : juce::String();
        if (want != editorText())
        {
            const juce::ScopedValueSetter<bool> guard (updating, true);
            const auto caret = editor.getCaretPosition();
            editor.setText (want, false); // (JUCE's setText also clears the editor's own undo: it stays with the item it was typed for)
            editor.setCaretPosition (changed ? 0 : juce::jmin (caret, want.length()));
        }
        shownText = want;
    }
    targetLabel.setText (describe (target), juce::dontSendNotification); // (a rename shows; Label repaints only on a change)
    if (! changed && shownKind == (int) mode && shownValid == has)
        return; // (the 5 Hz check: nothing else to do)
    shownKind = (int) mode;
    shownValid = has;
    editor.setReadOnly (! has);
    juce::String empty;
    juce::String hint;
    switch (mode)
    {
        case itemnotes::Kind::project:
            empty = tr ("Write notes about the project here.");
            hint = tr ("The same text as Lyrics and Project info › Comments (FL Studio's Comments in .flp).");
            break;
        case itemnotes::Kind::track:
            empty = has ? tr ("Write notes about this track here.") : tr ("Select a Playlist track.");
            hint = tr ("Follows the selected Playlist track. Saved with the project.");
            break;
        case itemnotes::Kind::insert:
            empty = has ? tr ("Write notes about this insert here.") : tr ("Select a Mixer insert.");
            hint = tr ("Follows the selected Mixer insert. Saved with the project.");
            break;
        case itemnotes::Kind::marker:
            empty = has ? tr ("Write notes about this part of the song here.") : tr ("No marker at or before the playhead.");
            hint = tr ("The last Playlist marker at or before the playhead. Saved with the project.");
            break;
        case itemnotes::Kind::clip:
            empty = has ? tr ("Write notes about this clip here.") : tr ("Select a clip in the Playlist.");
            hint = tr ("Follows the selected Playlist clip. Saved with the project.");
            break;
    }
    editor.setTextToShowWhenEmpty (empty, theme::colour::textDisabled);
    editor.setTooltip (mode == itemnotes::Kind::project ? hint : juce::String());
    footer.setText (hint, juce::dontSendNotification);
    targetLabel.setColour (juce::Label::textColourId, has ? theme::colour::textPrimary : theme::colour::textSecondary);
}

juce::String NotesPanel::describe (itemnotes::Target t) const
{
    const auto& song = engine.getSong();
    if (! itemnotes::valid (song, t))
    {
        switch (t.kind)
        {
            case itemnotes::Kind::track: return tr ("No track selected");
            case itemnotes::Kind::insert: return tr ("No insert selected");
            case itemnotes::Kind::marker: return tr ("No marker");
            case itemnotes::Kind::clip: return tr ("No clip selected");
            case itemnotes::Kind::project: break;
        }
        return {};
    }
    const auto i = (std::size_t) t.index;
    switch (t.kind)
    {
        case itemnotes::Kind::project:
            return song.info.title.empty() ? tr ("This project") : utf8 (song.info.title);
        case itemnotes::Kind::track:
        {
            const auto& name = song.playlistTracks[i].name;
            const auto number = juce::String (t.index + 1);
            return name.empty() ? tr ("Track {0}", { number }) : tr ("{0} (track {1})", { utf8 (name), number });
        }
        case itemnotes::Kind::insert:
        {
            const auto& name = song.mixer[i].name;
            if (t.index == 0)
                return tr ("Master");
            return name.empty() ? tr ("Insert {0}", { juce::String (t.index) }) : tr ("Insert {0}: {1}", { juce::String (t.index), utf8 (name) });
        }
        case itemnotes::Kind::marker:
        {
            const auto& m = song.markers()[i];
            const auto bar = juce::String (lyrics::barBeatOf (song, m.tick).first);
            return m.name.empty() ? tr ("Marker at bar {0}", { bar }) : tr ("{0} (bar {1})", { utf8 (m.name), bar });
        }
        case itemnotes::Kind::clip:
        {
            const auto& c = song.playlist[i];
            juce::String name;
            if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
                name = utf8 (song.patterns[(std::size_t) c.pattern].name);
            else if (c.kind == ClipKind::audio && c.channel >= 0 && c.channel < (int) song.channels.size())
                name = utf8 (song.channels[(std::size_t) c.channel].name);
            else if (c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size())
                name = utf8 (song.automations[(std::size_t) c.automation].name);
            const auto bar = juce::String (lyrics::barBeatOf (song, c.start).first);
            auto text = name.isEmpty() ? tr ("Clip at bar {0}", { bar }) : tr ("{0} at bar {1}", { name, bar });
            if (clipCount > 1 && pinned < 0)
                text << "  " << tr ("(1 of {0} selected)", { juce::String (clipCount) });
            return text;
        }
    }
    return {};
}

void NotesPanel::refresh() { follow(); }

void NotesPanel::textEdited()
{
    if (updating)
        return;
    if (! dirty)
        editedTarget = target;
    dirty = true;
    editedAtMs = juce::Time::getMillisecondCounterHiRes();
}

void NotesPanel::commit()
{
    if (! dirty)
        return;
    dirty = false;
    shownText = editorText();
    const auto text = shownText.toStdString(); // (as typed: the window reads it back every check, a trimmed end would move the caret)
    const auto t = editedTarget;
    if (itemnotes::valid (engine.getSong(), t) && text != itemnotes::get (engine.getSong(), t))
        engine.editSong (undonames::Action::notesEdit, [&text, t] (Song& s) { itemnotes::set (s, t, text); });
}

void NotesPanel::timerCallback()
{
    const auto quiet = juce::Time::getMillisecondCounterHiRes() - editedAtMs;
    if (dirty && quiet > commitAfterMs && ! editor.hasKeyboardFocus (true))
        commit();
    else if (dirty && quiet > commitAfterMs * 3.0)
        commit(); // (still typing in bursts: the project follows every couple of seconds)
    follow();
}

void NotesPanel::parentHierarchyChanged()
{
    if (getParentComponent() == nullptr)
        commit();
}

void NotesPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::colour::bg2);
    g.setColour (theme::colour::border);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());
}

void NotesPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto head = r.removeFromTop (28);
    if (closeButton.isVisible())
    {
        closeButton.setBounds (head.removeFromRight (28));
        head.removeFromRight (6);
    }
    if (floatButton.isVisible())
        floatButton.setBounds (head.removeFromRight (64).reduced (0, 1));
    title.setBounds (head);
    r.removeFromTop (6);
    auto row = r.removeFromTop (26);
    modeBox.setBounds (row.removeFromLeft (132));
    row.removeFromLeft (10);
    targetLabel.setBounds (row);
    r.removeFromTop (8);
    footer.setBounds (r.removeFromBottom (32));
    r.removeFromBottom (4);
    editor.setBounds (r);
}
} // namespace lynx
