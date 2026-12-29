#include "ui/ShortcutManager.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)

#include <cstring>
#include "engine/SafeWrite.h"

#include "core/TrackerShown.h"
#include "core/SearchQuery.h"
#include "engine/PluginHost.h"
#include "ui/FileChoosers.h" // (round 190zc-W: Export... / Import...)
#include "ui/I18n.h"
#include "ui/KeyText.h" // (round 193c: chordFromKeyPress looks a numpad key up with the live key map)
#include "ui/RowHover.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
juce::File keyMapFile()
{
    return PluginHost::settingsFolder().getChildFile ("keys.json");
}

keys::ShortcutSet savedShortcutSet()
{
    const auto f = PluginHost::settingsFolder().getChildFile ("keys-set.txt");
    return safewrite::existsLatest (f) ? keys::shortcutSetFromId (safewrite::loadTextLatest (f).trim().toStdString()) : keys::ShortcutSet::fl;
}

void saveShortcutSet (keys::ShortcutSet set)
{
    safewrite::saveSetting (PluginHost::settingsFolder().getChildFile ("keys-set.txt"), keys::shortcutSetId (set));
}

keys::Chord chordFromKeyPress (const juce::KeyPress& key, keys::Context focus)
{
   #if JUCE_WINDOWS || JUCE_LINUX || JUCE_BSD
    // (round 193c) Windows (before JUCE fix 723) and Linux (before fix 743) gave the keypad's * + - / as the main keyboard's
    // characters, so a key recorded there on Numpad + was saved as "+": it keeps working (macOS always sent the numpad as
    // itself). Q91: looked up in the place that has the keys (its own actions and the global ones)
    return ui::keytext::map().numpadFallback (recordedChordFromKeyPress (key), focus);
   #else
    juce::ignoreUnused (focus);
    return recordedChordFromKeyPress (key);
   #endif
}

keys::Chord recordedChordFromKeyPress (const juce::KeyPress& key)
{
    keys::Chord c;
    const auto code = key.getKeyCode();
    const auto mods = key.getModifiers();
    c.mods = (std::uint8_t) ((mods.isCommandDown() ? keys::ctrl : 0) | (mods.isShiftDown() ? keys::shift : 0) | (mods.isAltDown() ? keys::alt : 0));

    struct Pair
    {
        int juceCode, key;
    };
    const Pair specials[] = {
        { juce::KeyPress::spaceKey, keys::space },       { juce::KeyPress::returnKey, keys::enter },     { juce::KeyPress::escapeKey, keys::escape },
        { juce::KeyPress::tabKey, keys::tab },           { juce::KeyPress::backspaceKey, keys::backspace }, { juce::KeyPress::deleteKey, keys::del },
        { juce::KeyPress::insertKey, keys::insert },     { juce::KeyPress::upKey, keys::up },             { juce::KeyPress::downKey, keys::down },
        { juce::KeyPress::leftKey, keys::left },         { juce::KeyPress::rightKey, keys::right },       { juce::KeyPress::pageUpKey, keys::pageUp },
        { juce::KeyPress::pageDownKey, keys::pageDown }, { juce::KeyPress::homeKey, keys::home },         { juce::KeyPress::endKey, keys::end },
        { juce::KeyPress::numberPadAdd, keys::numpadPlus }, { juce::KeyPress::numberPadSubtract, keys::numpadMinus },
        { juce::KeyPress::numberPadMultiply, keys::numpadMultiply }, { juce::KeyPress::numberPadDivide, keys::numpadDivide },
        // (round 193c: the keypad's digits, FL's Select pattern 1-9; their KeyPress codes had no key here, so they did nothing)
        { juce::KeyPress::numberPad0, keys::numpad0 }, { juce::KeyPress::numberPad1, keys::numpad1 }, { juce::KeyPress::numberPad2, keys::numpad2 },
        { juce::KeyPress::numberPad3, keys::numpad3 }, { juce::KeyPress::numberPad4, keys::numpad4 }, { juce::KeyPress::numberPad5, keys::numpad5 },
        { juce::KeyPress::numberPad6, keys::numpad6 }, { juce::KeyPress::numberPad7, keys::numpad7 }, { juce::KeyPress::numberPad8, keys::numpad8 },
        { juce::KeyPress::numberPad9, keys::numpad9 },
        { juce::KeyPress::F1Key, keys::f1 },   { juce::KeyPress::F2Key, keys::f2 },   { juce::KeyPress::F3Key, keys::f3 },
        { juce::KeyPress::F4Key, keys::f4 },   { juce::KeyPress::F5Key, keys::f5 },   { juce::KeyPress::F6Key, keys::f6 },
        { juce::KeyPress::F7Key, keys::f7 },   { juce::KeyPress::F8Key, keys::f8 },   { juce::KeyPress::F9Key, keys::f9 },
        { juce::KeyPress::F10Key, keys::f10 }, { juce::KeyPress::F11Key, keys::f11 }, { juce::KeyPress::F12Key, keys::f12 },
    };

    for (const auto& p : specials)
        if (code == p.juceCode)
        {
            c.key = p.key;
            return c;
        }

    if (const auto letter = keys::letterOfKeyCode (code))
        c.key = letter;

    // round 190rw (Q1): on Linux (X11 hands JUCE the shifted character) Shift+1 arrived as '!', so every Shift+digit key
    // (the Playlist's and the Piano roll's Shift+1...5, Shift+0, Shift+6 zooms) and Shift+/ did nothing there. With Shift
    // held, the US layout's shifted symbols are their keys again (Windows already sends the key itself)
    if (mods.isShiftDown())
    {
        static constexpr const char* shifted = ")!@#$%^&*(?_+{}|:\"<>~";
        static constexpr const char* plain = "0123456789/-=[]\\;',.`";
        if (const auto* at = std::strchr (shifted, c.key); c.key > 0 && c.key < 0x7f && at != nullptr)
            c.key = plain[at - shifted];
    }

    return c;
}

namespace
{
juce::String contextName (keys::Context c)
{
    switch (c)
    {
        case keys::Context::global: return tr ("Everywhere");
        case keys::Context::channelRack: return tr ("Channel Rack");
        case keys::Context::pianoRoll: return tr ("Piano Roll");
        case keys::Context::playlist: return tr ("Playlist");
        case keys::Context::mixer: return tr ("Mixer");
        case keys::Context::browser: return tr ("Browser");
        case keys::Context::audioEditor: return tr ("Audio editor"); // (round 190zg-b)
        case keys::Context::tracker: return tr ("Tracker");
    }
    return {};
}

juce::String chordText (const keys::Chord& c) { return juce::String (keys::displayString (c)); }

// key caps: "Ctrl+Shift+F4" drawn as one rounded pill per chord; returns the width used
int drawChord (juce::Graphics& g, const keys::Chord& chord, int x, int centreY, bool strong)
{
    const auto text = chordText (chord);
    const juce::Font font (theme::font (theme::type::small, true));
    const auto w = juce::GlyphArrangement::getStringWidthInt (font, text) + 14;
    const juce::Rectangle<float> r ((float) x, (float) centreY - 10.0f, (float) w, 20.0f);
    g.setColour (strong ? theme::colour::bg5 : theme::colour::bg4);
    g.fillRoundedRectangle (r, theme::radius::md);
    g.setColour (theme::colour::borderStrong);
    g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::md, 1.0f);
    g.setFont (font);
    g.setColour (theme::colour::textPrimary);
    g.drawText (text, r, juce::Justification::centred);
    return w;
}

// Waits for a key chord (Esc cancels).
class KeyCatcher final : public juce::Component
{
public:
    std::function<void (keys::Chord)> onChord;
    std::function<void()> onCancel;
    juce::String prompt { tr ("Press the new keys now (Esc cancels)") }; // (round 190sr, #298: the finder has its own)

    KeyCatcher()
    {
        setWantsKeyboardFocus (true);
        getProperties().set ("lynxCatchesKeys", true); // (round 190uk: macOS's key monitor lets the system's keys through to it)
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::colour::bg0);
        g.fillRoundedRectangle (r, theme::radius::md);
        g.setColour (theme::colour::accent);
        g.drawRoundedRectangle (r, theme::radius::md, 1.5f);
        g.setFont (theme::font (theme::type::body));
        g.setColour (theme::colour::textPrimary);
        g.drawText (prompt, getLocalBounds().reduced (10, 0), juce::Justification::centredLeft);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto chord = recordedChordFromKeyPress (key); // (the key pressed, as it is: a numpad key records as one)
        if (chord.key == keys::escape && chord.mods == keys::none)
        {
            if (onCancel)
                onCancel();
            return true;
        }
        if (chord.isValid() && onChord)
            onChord (chord);
        return true;
    }

    void focusLost (FocusChangeType) override
    {
        if (onCancel)
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<KeyCatcher> (this)] {
                if (safe != nullptr && safe->isVisible() && ! safe->hasKeyboardFocus (true) && safe->onCancel)
                    safe->onCancel();
            });
    }
};

class ShortcutPanel final : public juce::Component,
                            private juce::ListBoxModel
{
public:
    ShortcutPanel (bool keep, std::function<void()> changed, bool flFileKeys = false) : persistent (keep), onChanged (std::move (changed))
    {
        if (persistent && safewrite::existsLatest (keyMapFile()))
            map.loadJson (safewrite::loadTextLatest (keyMapFile()).toStdString());
        else if (! persistent)
            map.setChords ("pattern.next", { { keys::f9, keys::ctrl | keys::shift } }); // a changed one for the snapshot
        map.setFlFileKeys (flFileKeys); // round 190rs (D-4): the Pattern layout's FL Ctrl+N, as the main window has it
        if (persistent)
            map.setShortcutSet (savedShortcutSet()); // (issue #412, round 190vq: the defaults of the chosen set)

        search.setTextToShowWhenEmpty (tr ("Search an action or a key (e.g. \"Ctrl+L\")"), theme::colour::textDisabled);
        search.setFont (theme::font (theme::type::body));
        search.setIndents (8, 6);
        search.onTextChange = [this] {
            if (findChord.isValid() && search.getText() != chordText (findChord)) // (typing ends a key search, #298)
                findChord = {};
            refilter();
        };
        focusOnOpen (search); // (issue #244: typing goes straight into the search)
        addAndMakeVisible (search);

        // round 190zc-W (C-shortcuts 0dcb4c, UX-shortcuts-D02): "All places" read like the rows' "Everywhere" (the global
        // actions, the next item); the no-filter item now says what it shows
        where.addItem (tr ("All actions"), 1);
        for (int c = 0; c <= (int) (trackerview::shown ? keys::Context::tracker : keys::Context::audioEditor); ++c) // (round 190zg-b: Audio editor, Tracker; #486)
            where.addItem (contextName ((keys::Context) c), c + 2);
        where.setSelectedId (1, juce::dontSendNotification);
        where.onChange = [this] { refilter(); };
        where.setColour (juce::ComboBox::outlineColourId, theme::colour::borderStrong);
        addAndMakeVisible (where);

        changedOnly.setButtonText (tr ("Changed only"));
        changedOnly.onClick = [this] { refilter(); };
        addAndMakeVisible (changedOnly);

        count.setFont (theme::font (theme::type::small));
        count.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        count.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (count);

        list.setModel (this);
        list.setRowHeight (30);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg0);
        list.setColour (juce::ListBox::outlineColourId, theme::colour::border);
        list.setOutlineThickness (1);
        addAndMakeVisible (list);
        rowHover.attach (list); // (round 190yq, audit K-feedback 2456cc: the row under the mouse)

        actionTitle.setFont (theme::font (theme::type::title, true));
        actionTitle.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        addAndMakeVisible (actionTitle);
        actionWhere.setFont (theme::font (theme::type::small));
        actionWhere.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (actionWhere);
        message.setFont (theme::font (theme::type::small));
        message.setColour (juce::Label::textColourId, theme::colour::warning);
        addAndMakeVisible (message);

        addKey.onClick = [this] { startCatching (false); };
        replaceKey.onClick = [this] { startCatching (true); };
        clearKeys.onClick = [this] { setChords ({}); };
        resetOne.onClick = [this] {
            if (const auto* a = selectedAction())
                setChords (map.defaultsFor (a->id)); // (round 190rs: the layout's defaults, FL's Ctrl+N in Pattern)
        };
        resetAll.onClick = [this] { confirmResetAll(); };
        openFile.onClick = [this] {
            save();
            if (persistent)
                safewrite::flushPendingWrites(); // (another program reads it now)
                lynx::openWithSystem (keyMapFile());
        };
        // round 190zc-W (C-shortcuts 256138): a key map to another computer and back (the keys.json overrides, as Open keys.json
        // shows them)
        exportKeys.setTooltip (tr ("Save your shortcuts to a file, to use them on another computer"));
        exportKeys.onClick = [this] { chooseExport(); };
        importKeys.setTooltip (tr ("Load shortcuts saved with Export... (they replace the current ones)"));
        importKeys.onClick = [this] { chooseImport(); };
        addAndMakeVisible (exportKeys);
        addAndMakeVisible (importKeys);
        assign.onClick = [this] { assignPending (true); };
        cancel.onClick = [this] { stopCatching(); };
        for (auto* b : { &addKey, &replaceKey, &clearKeys, &resetOne, &resetAll, &openFile, &assign, &cancel })
            addAndMakeVisible (b);
        addKey.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        addKey.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        assign.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        assign.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);

        // issue #298 (round 190sr): "Find by keys": press a key combination, the list shows every action it runs, in every place
        findKeys.setTooltip (tr ("Press a key combination to see what it does, in every place it is assigned"));
        findKeys.onClick = [this] { startFinding(); };
        addAndMakeVisible (findKeys);
        finder.prompt = tr ("Press the keys to find (Esc cancels)");
        finder.onChord = [this] (keys::Chord c) { found (c); };
        finder.onCancel = [this] {
            finder.setVisible (false);
            search.grabKeyboardFocus();
        };
        addChildComponent (finder);
        catcher.onChord = [this] (keys::Chord c) { caught (c); };
        catcher.onCancel = [this] { stopCatching(); };
        addChildComponent (catcher);

        refilter();
        if (! persistent)
        {
            // snapshot: one action selected, its clash shown
            for (int i = 0; i < (int) visible.size(); ++i)
                if (std::string (keys::actions()[(std::size_t) visible[(std::size_t) i]].id) == "pattern.next")
                    list.selectRow (i);
        }
        updateEditor();
        setSize (860, 620);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::bg3);
        g.fillRect (editorArea);
        g.setColour (theme::colour::border);
        g.fillRect (editorArea.getX(), editorArea.getY(), editorArea.getWidth(), 1);

        if (const auto* a = selectedAction())
        {
            // the current keys
            auto x = chordsArea.getX();
            const auto& chords = map.chordsFor (a->id);
            if (chords.empty())
            {
                g.setFont (theme::font (theme::type::body));
                g.setColour (theme::colour::textDisabled);
                g.drawText (tr ("(no shortcut)"), chordsArea, juce::Justification::centredLeft);
            }
            for (const auto& c : chords)
                x += drawChord (g, c, x, chordsArea.getCentreY(), true) + 8;
        }
    }

    void resized() override
    {
        auto area = getLocalBounds();
        editorArea = area.removeFromBottom (editorHeight);
        area.reduce (14, 12);
        auto top = area.removeFromTop (30);
        search.setBounds (top.removeFromLeft (juce::jmin (340, top.getWidth() / 2)));
        finder.setBounds (search.getBounds());
        top.removeFromLeft (6);
        findKeys.setBounds (top.removeFromLeft (110)); // (#298)
        top.removeFromLeft (8);
        where.setBounds (top.removeFromLeft (150));
        top.removeFromLeft (12);
        changedOnly.setBounds (top.removeFromLeft (130));
        count.setBounds (top);
        area.removeFromTop (10);
        list.setBounds (area);

        auto e = editorArea.reduced (14, margin);
        auto titleRow = e.removeFromTop (titleRowHeight);
        resetAll.setBounds (titleRow.removeFromRight (110));
        titleRow.removeFromRight (8);
        openFile.setBounds (titleRow.removeFromRight (120));
        titleRow.removeFromRight (8);
        exportKeys.setBounds (titleRow.removeFromRight (juce::jmax (80, theme::buttonWidth (exportKeys, 80, 130))));
        titleRow.removeFromRight (4);
        importKeys.setBounds (titleRow.removeFromRight (juce::jmax (80, theme::buttonWidth (importKeys, 80, 130))));
        actionTitle.setBounds (titleRow);
        actionWhere.setBounds (e.removeFromTop (whereRow));
        e.removeFromTop (gap);
        chordsArea = e.removeFromTop (chordsRow);
        catcher.setBounds (chordsArea.withWidth (juce::jmin (380, chordsArea.getWidth())));
        e.removeFromTop (gap);
        auto buttons = e.removeFromTop (buttonRow);
        for (auto* b : { &addKey, &replaceKey, &clearKeys, &resetOne })
        {
            b->setBounds (buttons.removeFromLeft (b == &resetOne ? 140 : 120));
            buttons.removeFromLeft (8);
        }
        e.removeFromTop (gap);
        // (issue #350, round 190sr: the editor was 150 px with 12 px margins, so this row kept 8 px and "Assign anyway" /
        // "Cancel" were drawn a few px tall; editorHeight now adds up every row)
        auto msg = e.removeFromTop (buttonRow);
        cancel.setBounds (msg.removeFromRight (90));
        msg.removeFromRight (8);
        assign.setBounds (msg.removeFromRight (130));
        msg.removeFromRight (8);
        message.setBounds (msg);
    }

    // issue #350 (round 190sr): a conflict shown for the check, as a caught key that another action of the same place
    // uses; false when none was found
    bool showConflictForCheck()
    {
        const auto* a = selectedAction();
        if (a == nullptr)
            return false;
        for (const auto& other : keys::actions())
            if (std::string (other.id) != a->id && other.context == a->context)
                for (const auto& chord : map.chordsFor (other.id))
                    if (! map.actionsWith (chord, a->context, a->id).empty())
                    {
                        caught (chord);
                        return assign.isVisible();
                    }
        return false;
    }

    // #351 (round 190sr): the palette's "Change shortcut...": `id` selected (every place, no search) and its keys being caught
    // (Change when it has keys, Add shortcut when it has none); the clash warning is the usual one
    bool changeKeysOf (const std::string& id)
    {
        findChord = {};
        search.setText ({}, false);
        changedOnly.setToggleState (false, juce::dontSendNotification);
        where.setSelectedId (1, juce::dontSendNotification);
        refilter();
        for (int row = 0; row < (int) visible.size(); ++row)
            if (std::string (keys::actions()[(std::size_t) visible[(std::size_t) row]].id) == id)
            {
                list.selectRow (row);
                list.scrollToEnsureRowIsOnscreen (row);
                updateEditor();
                startCatching (! map.chordsFor (id).empty());
                return catcher.isVisible();
            }
        return false;
    }
    std::string selectedIdForCheck() const { const auto* a = selectedAction(); return a != nullptr ? std::string (a->id) : std::string(); }
    bool catchingForCheck() const { return catcher.isVisible(); }
    void caughtForCheck (keys::Chord c) { caught (c); }
    juce::String messageForCheck() const { return message.getText(); }

    // #298, checks: what pressing `chord` in the finder shows
    juce::StringArray findForCheck (keys::Chord chord)
    {
        startFinding();
        found (chord);
        juce::StringArray ids;
        for (const auto i : visible)
            ids.add (keys::actions()[(std::size_t) i].id);
        return ids;
    }
    juce::String countTextForCheck() const { return count.getText(); }

    // the editor's rows, top to bottom (margins, title, place, keys, buttons, the conflict row)
    static constexpr int margin = 12, gap = 6, titleRowHeight = 24, whereRow = 18, chordsRow = 30, buttonRow = 28;
    static constexpr int editorHeight = margin + titleRowHeight + whereRow + gap + chordsRow + gap + buttonRow + gap + buttonRow + margin;

private:
    // --- list --------------------------------------------------------------------------------------------------
    void refilter()
    {
        const auto& all = keys::actions();
        const auto previous = selectedAction();
        const auto query = search::parse (search.getText().toStdString());
        const auto context = where.getSelectedId() - 2;
        visible.clear();
        if (findChord.isValid()) // #298: the actions the keys run, in every place
        {
            for (int i = 0; i < (int) all.size(); ++i)
                for (const auto& c : map.chordsFor (all[(std::size_t) i].id))
                    if (c == findChord)
                    {
                        visible.push_back (i);
                        break;
                    }
            finishFilter (previous);
            return;
        }

        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& a = all[(std::size_t) i];
            if ((context >= 0 && (int) a.context != context) || ! keys::isShown (a)) // (#486: a hidden Tracker's)
                continue;
            if (changedOnly.getToggleState() && map.isDefault (a.id))
                continue;
            juce::String text = tr (a.description) + " " + a.description + " " + a.id + " " + contextName (a.context);
            for (const auto& c : map.chordsFor (a.id))
                text << " " << chordText (c);
            if (search::matches (query, text.toStdString()))
                visible.push_back (i);
        }
        finishFilter (previous);
    }

    void finishFilter (const keys::Action* previous)
    {
        const auto& all = keys::actions();
        rowHover.reset(); // (the rows moved under the mouse)
        list.updateContent();
        list.deselectAllRows();
        if (previous != nullptr)
            for (int i = 0; i < (int) visible.size(); ++i)
                if (&all[(std::size_t) visible[(std::size_t) i]] == previous)
                    list.selectRow (i);
        list.repaint();
        count.setText (findChord.isValid() ? (visible.empty() ? tr ("{0} does nothing yet", { chordText (findChord) })
                                                              : visible.size() == 1 ? tr ("{0} runs 1 action", { chordText (findChord) })
                                                                                    : tr ("{0} runs {1} actions", { chordText (findChord), juce::String ((int) visible.size()) }))
                                           : tr ("{0} actions", { juce::String ((int) visible.size()) }),
                       juce::dontSendNotification);
        if (findChord.isValid() && list.getSelectedRow() < 0 && ! visible.empty())
            list.selectRow (0);
        updateEditor();
    }

    // #298: the finder over the search box takes the next key combination
    void startFinding()
    {
        finder.setVisible (true);
        finder.toFront (false);
        finder.grabKeyboardFocus();
    }

    void found (keys::Chord chord)
    {
        finder.setVisible (false);
        findChord = chord;
        where.setSelectedId (1, juce::dontSendNotification); // (every place)
        search.setText (chordText (chord), false);
        refilter();
        search.grabKeyboardFocus();
    }

    int getNumRows() override { return (int) visible.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) visible.size()))
            return;
        const auto& a = keys::actions()[(std::size_t) visible[(std::size_t) row]];
        if (selected)
            g.fillAll (theme::colour::accentMuted);
        else if (row == rowHover.row()) // (round 190yq, 2456cc)
            ui::RowHover::fill (g, { width, height });
        else if (row % 2 == 1)
            g.fillAll (theme::colour::bg1.withAlpha (0.5f));

        const auto changed = ! map.isDefault (a.id);
        if (changed)
        {
            g.setColour (theme::colour::accent);
            g.fillEllipse (6.0f, height * 0.5f - 3.0f, 6.0f, 6.0f);
        }
        const auto keysWidth = juce::jmin (260, width / 3);
        const auto whereWidth = 120;
        g.setFont (theme::font (theme::type::body));
        g.setColour (theme::colour::textPrimary);
        g.drawText (tr (a.description), 18, 0, width - keysWidth - whereWidth - 30, height, juce::Justification::centredLeft, true);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        g.drawText (contextName (a.context), width - keysWidth - whereWidth - 8, 0, whereWidth, height, juce::Justification::centredLeft, true);

        auto x = width - keysWidth;
        const auto& chords = map.chordsFor (a.id);
        if (chords.empty())
        {
            g.setColour (theme::colour::textDisabled);
            g.drawText (juce::String::fromUTF8 ("\xe2\x80\x94"), x, 0, 40, height, juce::Justification::centredLeft);
        }
        for (const auto& c : chords)
        {
            if (x > width - 40)
                break;
            x += drawChord (g, c, x, height / 2, false) + 6;
        }
    }

    void selectedRowsChanged (int) override
    {
        stopCatching();
        updateEditor();
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { startCatching (true); }

    // round 190yv (shortcuts bb44c0): a right-click on a row opens its menu; every item is one of the editor's buttons
    // (Change / Add shortcut, Reset to default, Remove) or the finder (#298) run with the row's keys
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showRowMenu (row);
    }

public:
    // (`atMouse` false: under the row, for checks)
    void showRowMenu (int row, bool atMouse = true)
    {
        if (! juce::isPositiveAndBelow (row, (int) visible.size()))
            return;
        if (list.getSelectedRow() != row)
            list.selectRow (row);
        const auto* a = selectedAction();
        if (a == nullptr)
            return;
        const auto id = std::string (a->id);
        const auto chords = map.chordsFor (id);
        juce::PopupMenu menu;
        menu.addItem (tr ("Change shortcut..."), [this, has = ! chords.empty()] { startCatching (has); });
        menu.addItem (tr ("Reset to default"), ! map.isDefault (id), false, [this, id] { setChords (map.defaultsFor (id)); });
        menu.addItem (tr ("Remove shortcut"), ! chords.empty(), false, [this] { setChords ({}); });
        menu.addSeparator();
        if (chords.size() > 1) // (one item per key: the finder takes one combination)
        {
            juce::PopupMenu each;
            for (const auto& c : chords)
                each.addItem (chordText (c), [this, c] { found (c); });
            menu.addSubMenu (tr ("Find conflicts"), each);
        }
        else
        {
            menu.addItem (tr ("Find conflicts"), ! chords.empty(), false, [this, c = chords.empty() ? keys::Chord() : chords.front()] {
                if (c.isValid())
                    found (c);
            });
        }
        menu.addItem (tr ("Copy"), [text = rowTextForCopy (*a)] { juce::SystemClipboard::copyTextToClipboard (text); });
        auto options = juce::PopupMenu::Options().withTargetComponent (list.getComponentForRowNumber (row));
        menu.showMenuAsync (atMouse ? options.withMousePosition() : options);
    }
    // the row as text: "Action<TAB>Keys" (several keys joined by ", ")
    juce::String rowTextForCopy (const keys::Action& a) const
    {
        juce::StringArray keysText;
        for (const auto& c : map.chordsFor (a.id))
            keysText.add (chordText (c));
        return tr (a.description) + "\t" + keysText.joinIntoString (", ");
    }
    // (round 190yv: checks) the Copy text of `id`'s row
    juce::String copyTextForCheck (const std::string& id)
    {
        if (const auto* a = keys::findAction (id))
            return rowTextForCopy (*a);
        return {};
    }

private:

    const keys::Action* selectedAction() const
    {
        const auto row = list.getSelectedRow();
        return juce::isPositiveAndBelow (row, (int) visible.size()) ? &keys::actions()[(std::size_t) visible[(std::size_t) row]] : nullptr;
    }

    // --- editing -----------------------------------------------------------------------------------------------
    void updateEditor()
    {
        const auto* a = selectedAction();
        actionTitle.setText (a != nullptr ? tr (a->description) : tr ("Select an action to change its shortcut"), juce::dontSendNotification);
        actionWhere.setText (a != nullptr ? tr ("Works: {0}", { contextName (a->context) })
                                                + (a->context == keys::Context::global ? juce::String()
                                                                                       : "  ·  " + tr ("wins over a shortcut of the same keys that works everywhere"))
                                          : juce::String(),
                             juce::dontSendNotification);
        const auto has = a != nullptr && ! map.chordsFor (a->id).empty();
        addKey.setEnabled (a != nullptr);
        replaceKey.setEnabled (has);
        clearKeys.setEnabled (has);
        resetOne.setEnabled (a != nullptr && ! map.isDefault (a->id));
        if (! pending.isValid())
        {
            assign.setVisible (false);
            cancel.setVisible (catcher.isVisible());
            if (! catcher.isVisible())
                message.setText ({}, juce::dontSendNotification);
        }
        repaint();
    }

    void startCatching (bool replace)
    {
        if (selectedAction() == nullptr)
            return;
        replacing = replace;
        pending = {};
        catcher.setVisible (true);
        catcher.grabKeyboardFocus();
        message.setText ({}, juce::dontSendNotification);
        updateEditor();
    }

    void stopCatching()
    {
        catcher.setVisible (false);
        pending = {};
        assign.setVisible (false);
        cancel.setVisible (false);
        message.setText ({}, juce::dontSendNotification);
        repaint();
    }

    void caught (keys::Chord chord)
    {
        const auto* a = selectedAction();
        if (a == nullptr)
            return;
        catcher.setVisible (false);
        pending = chord;
        const auto others = map.actionsWith (chord, a->context, a->id);
        // issue #378 (round 190uk): a key the system keeps (core/OsKeys.h) is assigned only after a warning
        if (const auto* r = oskeys::reservedChord (chord, map.platform()); r != nullptr && (r->lynxAction == nullptr || a->id != std::string (r->lynxAction)))
        {
            auto text = r->job == oskeys::Job::system
                            ? tr ("{0} is the system's key for \"{1}\": the system takes it before LYNX, so it may never reach this action.",
                                  { chordText (chord), tr (r->what) })
                            : tr ("{0} is the system's key for \"{1}\". Assigned here, it runs this action in LYNX instead.", { chordText (chord), tr (r->what) });
            if (! others.empty())
            {
                juce::StringArray names;
                for (const auto& id : others)
                    if (const auto* o = keys::findAction (id))
                        names.add ("\"" + tr (o->description) + "\"");
                text << " " << tr ("{0} is used by {1} in the same place. Assign moves it here.", { chordText (chord), names.joinIntoString (", ") });
            }
            message.setText (text, juce::dontSendNotification);
            assign.setVisible (true);
            cancel.setVisible (true);
            return;
        }
        if (others.empty())
        {
            assignPending (false);
            explainShadowed (chord, a->id);
            return;
        }
        juce::StringArray names;
        for (const auto& id : others)
            if (const auto* o = keys::findAction (id))
                names.add ("\"" + tr (o->description) + "\"");
        message.setText (tr ("{0} is used by {1} in the same place. Assign moves it here.", { chordText (chord), names.joinIntoString (", ") }),
                         juce::dontSendNotification);
        assign.setVisible (true);
        cancel.setVisible (true);
    }

    // the same key on an action of another place (a panel's tool vs a global action): say which one runs there
    void explainShadowed (const keys::Chord& chord, const std::string& id)
    {
        juce::StringArray names;
        for (const auto& other : map.shadowedBy (chord, id))
            if (const auto* o = keys::findAction (other))
            {
                // the key the user just chose wins over a default key of the other action; two keys of his own: the panel's
                const auto otherDefaults = map.defaultsFor (o->id); // (round 190rs: the layout's defaults)
                const auto otherIsDefault = std::find (otherDefaults.begin(), otherDefaults.end(), chord) != otherDefaults.end();
                if (otherIsDefault)
                    names.add ("\"" + tr (o->description) + "\" (" + contextName (o->context) + ")");
            }
        if (! names.isEmpty())
            message.setText (tr ("{0} was also {1}: your key wins there now.", { chordText (chord), names.joinIntoString (", ") }),
                             juce::dontSendNotification);
    }

    void assignPending (bool takeFromOthers)
    {
        const auto* a = selectedAction();
        if (a == nullptr || ! pending.isValid())
            return;
        if (takeFromOthers)
            for (const auto& id : map.actionsWith (pending, a->context, a->id))
            {
                auto chords = map.chordsFor (id);
                chords.erase (std::remove (chords.begin(), chords.end(), pending), chords.end());
                map.setChords (id, chords);
            }
        auto chords = replacing ? std::vector<keys::Chord> {} : map.chordsFor (a->id);
        if (std::find (chords.begin(), chords.end(), pending) == chords.end())
            chords.push_back (pending);
        pending = {};
        setChords (chords);
    }

    void setChords (std::vector<keys::Chord> chords)
    {
        const auto* a = selectedAction();
        if (a == nullptr)
            return;
        map.setChords (a->id, std::move (chords));
        stopCatching();
        save();
        list.repaint();
        updateEditor();
    }

    void confirmResetAll()
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Reset all shortcuts"),
                                            tr ("Every shortcut goes back to LYNX SHARE's default keys."), tr ("Reset all"), tr ("Cancel"), this,
                                            juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<ShortcutPanel> (this)] (int result) {
                                                if (safe == nullptr || result != 1)
                                                    return;
                                                safe->map.resetToDefaults();
                                                safe->save();
                                                safe->refilter();
                                            }));
    }

public:
    // round 190zc-W (C-shortcuts 256138): Export... writes the changed shortcuts (keys.json's form); Import... resets to the
    // defaults and reads a file of that form. The result as a message (empty = done): the file names the cause and the next step.
    juce::String exportTo (const juce::File& file)
    {
        if (! safewrite::replaceWithText (file, juce::String (map.overridesJson())))
            return tr ("{0} could not be written. Check that the folder exists and is not read-only, or choose another place.", { file.getFileName() });
        return {};
    }
    juce::String importFrom (const juce::File& file)
    {
        const auto text = file.loadFileAsString();
        keys::KeyMap probe;
        std::vector<std::string> errors;
        if (text.isEmpty() || ! probe.loadJson (text.toStdString(), &errors))
            return tr ("{0} is not a shortcuts file. Choose a file saved with Export... in Manage shortcuts.", { file.getFileName() });
        map.resetToDefaults();
        map.loadJson (text.toStdString());
        save();
        refilter();
        updateEditor();
        if (! errors.empty())
            return tr ("Shortcuts imported; {0} lines were skipped (unknown actions or keys from another LYNX version).", { juce::String ((int) errors.size()) });
        return {};
    }

private:
    void chooseExport()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Export shortcuts"),
                                             juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("LYNX shortcuts.json"), "*.json");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::Component::SafePointer<ShortcutPanel> (this)] (const juce::FileChooser& fc) {
                                  auto file = fc.getResult();
                                  if (safe == nullptr || file == juce::File())
                                      return;
                                  if (! file.hasFileExtension ("json"))
                                      file = file.withFileExtension (".json");
                                  if (const auto problem = safe->exportTo (file); problem.isNotEmpty())
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Export shortcuts"), problem);
                              });
    }
    void chooseImport()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Import shortcuts"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<ShortcutPanel> (this)] (const juce::FileChooser& fc) {
                                  if (safe == nullptr || ! fc.getResult().existsAsFile())
                                      return;
                                  if (const auto problem = safe->importFrom (fc.getResult()); problem.isNotEmpty())
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("Import shortcuts"), problem);
                              });
    }

    void save()
    {
        if (! persistent)
            return;
        safewrite::saveSetting (keyMapFile(), juce::String (map.overridesJson()));
        if (onChanged)
            onChanged();
    }

    bool persistent;
    std::function<void()> onChanged;
    keys::Chord findChord; // #298: the list shows only the actions these keys run
    keys::KeyMap map;
    std::vector<int> visible;
    keys::Chord pending;
    bool replacing = false;

    juce::TextEditor search;
    juce::ComboBox where;
    juce::ToggleButton changedOnly;
    juce::Label count, actionTitle, actionWhere, message;
    juce::ListBox list;
    ui::RowHover rowHover; // (round 190yq; after the list: it is detached first)
    juce::Rectangle<int> editorArea, chordsArea;
    KeyCatcher catcher;
    juce::TextButton addKey { tr ("Add shortcut") }, replaceKey { tr ("Change") }, clearKeys { tr ("Remove") }, resetOne { tr ("Reset to default") },
        resetAll { tr ("Reset all...") }, openFile { tr ("Open keys.json") }, assign { tr ("Assign anyway") }, cancel { tr ("Cancel") },
        findKeys { tr ("Find by keys") }, exportKeys { tr ("Export...") }, importKeys { tr ("Import...") };
    std::unique_ptr<juce::FileChooser> chooser; // (round 190zc-W)
    KeyCatcher finder; // (#298)
};
} // namespace

void showShortcutManager (std::function<void()> onChanged, bool flFileKeys, const std::string& changeAction)
{
    auto panel = std::make_unique<ShortcutPanel> (true, std::move (onChanged), flFileKeys);
    auto* raw = panel.get();
    // round 190yl (audit C-shortcuts bb44c0): resizable, no narrower than its search row needs
    if (auto* w = openToolWindow (std::move (panel), tr ("Manage shortcuts"), "shortcuts", true))
        w->setResizeLimits (820, 480, 8192, 8192);
    if (! changeAction.empty())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (raw), changeAction] {
            if (auto* p = dynamic_cast<ShortcutPanel*> (safe.getComponent()))
                p->changeKeysOf (changeAction);
        });
}

juce::String shortcutExportForCheck (juce::Component& panel, const juce::File& file)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    return p != nullptr ? p->exportTo (file) : juce::String ("no panel");
}

juce::String shortcutImportForCheck (juce::Component& panel, const juce::File& file)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    return p != nullptr ? p->importFrom (file) : juce::String ("no panel");
}

std::unique_ptr<juce::Component> makeShortcutManagerPanel (bool persistent, std::function<void()> onChanged)
{
    return std::make_unique<ShortcutPanel> (persistent, std::move (onChanged));
}

juce::String changeShortcutForCheck (juce::Component& panel, const std::string& id, keys::Chord press)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    if (p == nullptr || ! p->changeKeysOf (id) || p->selectedIdForCheck() != id || ! p->catchingForCheck())
        return "not catching";
    if (press.isValid()) // (no key: left waiting, for the pictures)
        p->caughtForCheck (press);
    return p->messageForCheck();
}

juce::String shortcutRowCopyTextForCheck (juce::Component& panel, const std::string& id)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    return p != nullptr ? p->copyTextForCheck (id) : juce::String();
}

juce::StringArray findShortcutForCheck (juce::Component& panel, keys::Chord chord, juce::String* countText)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    if (p == nullptr)
        return {};
    auto ids = p->findForCheck (chord);
    if (countText != nullptr)
        *countText = p->countTextForCheck();
    return ids;
}

bool showShortcutConflictForCheck (juce::Component& panel)
{
    auto* p = dynamic_cast<ShortcutPanel*> (&panel);
    return p != nullptr && p->showConflictForCheck();
}
} // namespace lynx
