#pragma once

// FL Studio's Chord progression tool in the Piano roll: its top panel (the spanner's options for generation, Generate and
// the three Generate modes) and its Chord viewer, the strip of chord blocks (round 190kd; FL 2026 screen session
// shots f27–f36 in /mnt/e/lynx-work/prchord190kd/raw, DFM TPRChordToolForm, FL's manual; core/ChordStrip.h has the rules).
// Included by ui/NoteToolDialogs.cpp only (the Chord progression dialog). LYNX vectors only.
//
// Layout, top to bottom (FL's order): the top bar [spanner][Generate][Rework][Start over][Analyze]; the ruler with the
// bar numbers; the key tab ("♪ A Major (Ionian)", right-click: Edit › root / scale, Randomize); the blocks — each with
// its padlock (top left), its inversion "⇕ n" (top right), its notes as lines (main notes over the bass line), the
// chord name in a label in the middle, and at the bottom Regenerate (left), Show alternatives (▾, middle) and the bass
// switch (right); the selected blocks outlined green, red while learning from MIDI; the bottom bar with FL's Names
// switch (abs / rel). The alternatives open under the blocks: "Select alternative chord (right click to preview)".
// Perf: no timer runs unless a preview is sounding or Learn from MIDI input is on; paint is a few dozen rectangles.

#include <functional>
#include "engine/SafeText.h"
#include <set>

#include "core/ChordStrip.h"
#include "core/NoteEdit.h"
#include "engine/AudioEngine.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/Theme.h"

namespace lynx
{
struct ChordToolState
{
    chordstrip::Strip strip;
    std::set<int> selected;               // block indices
    chordstrip::GenMode mode = chordstrip::GenMode::rework; // FL's default (the arrows lit when the tool opens)
    chordstrip::NonChord nonChord = chordstrip::NonChord::keep; // FL's default
    bool main = true;                     // spanner › Notes › Main (Bass is the dialog's "Bass note")
    bool relativeNames = false;           // FL's Names switch: abs
    bool learning = false;                // FL's "Learn from MIDI input"
    bool autoLearnNext = false;           // FL's "Auto learn next chord" (off): the selection moves on after a learn
    bool analyzeAvailable = false;        // FL shows Analyze only when the Piano roll had notes as the tool opened
    int octave = 4;
    bool smooth = false;                  // LYNX's Smooth voicing (round 190zk-C: off = FL's render law)
    float adventure = 0.3f;
    std::uint32_t seed = 1;
    std::optional<chordstrip::Block> clipboard;
    std::set<int> snapBlocks;             // chord menu › Snap existing notes
    std::vector<Note> opening;            // the notes the tool found (from the progression's start)
    // round 190zk-C (REA chordtool2-spec §4-5, FL shot f27)
    chordstrip::Nudge nudge = chordstrip::Nudge::slide; // FL's "Chord nudge": slide
    int snap = 5;                         // FL's Snap list (none, 1/2 step, step, 1/3 beat, 1/2 beat, beat): beat, as FL opens
    bool oneNotePreview = false;          // FL's "One note preview": keys from C5 play the chords
    bool solo = false;                    // FL's Solo box: the target channel soloed while it is ticked
    chordstrip::Advanced advanced;        // FL's Advanced tab, as far as LYNX's generator goes
    std::vector<chordstrip::Strip> history; // the tool's own undo / redo ("Previous / Next progression")
    int historyAt = -1;
};

class ChordStripView final : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    ChordStripView (AudioEngine& e, ChordToolState& s, int previewChannel) : engine (e), state (s), channel (previewChannel)
    {
        setWantsKeyboardFocus (true);
    }

    ~ChordStripView() override
    {
        releasePreview();
        releaseOneNote();
        if (state.solo) // (the Solo box is the tool's: closing the tool un-solos the channel)
            setSolo (false);
    }

    // --- round 190zk-C: the strip's own undo (FL's Undo / Redo buttons: "Previous / Next progression") ---------------
    // Keeps the strip as it is now as the newest step (nothing when it did not change); the dialog calls it after its
    // own changes (Generate, a preset, Count), the strip after each edit. At most 100 steps.
    void remember()
    {
        auto& h = state.history;
        if (state.historyAt >= 0 && state.historyAt < (int) h.size() && h[(std::size_t) state.historyAt] == state.strip)
            return;
        h.erase (h.begin() + (std::ptrdiff_t) (state.historyAt + 1), h.end());
        h.push_back (state.strip);
        if (h.size() > 100)
            h.erase (h.begin());
        state.historyAt = (int) h.size() - 1;
        repaint();
    }
    bool canUndo() const noexcept { return state.historyAt > 0; }
    bool canRedo() const noexcept { return state.historyAt + 1 < (int) state.history.size(); }
    bool undo (bool forward = false)
    {
        if (forward ? ! canRedo() : ! canUndo())
            return false;
        state.historyAt += forward ? 1 : -1;
        state.strip = state.history[(std::size_t) state.historyAt];
        state.selected.clear();
        hideAlternatives();
        if (onUndo)
            onUndo();
        repaint();
        return true;
    }
    std::function<void()> onUndo; // the strip went back (or forward) a step: the dialog writes the notes again

    // FL's Play ("Preview progression"): the progression in time at the song's tempo; again: stop
    void playProgression()
    {
        if (playing)
        {
            releasePreview();
            return;
        }
        previewFrom (0, true);
    }
    bool isPlayingProgression() const noexcept { return playing; }

    // FL's Solo ("Solo current channel")
    void setSolo (bool on)
    {
        if (on == state.solo)
            return;
        state.solo = on;
        const auto ch = channel;
        engine.editSong ([ch] (Song& s) {
            if (ch >= 0 && ch < (int) s.channels.size())
                noteedit::soloChannel (s, ch);
        });
        repaint();
    }

    // FL's One note preview: while on, a key from C5 (MIDI 60) up plays block (key − 60) while it is held
    void setOneNotePreview (bool on)
    {
        state.oneNotePreview = on;
        if (! on)
            releaseOneNote();
        updateTimer();
    }
    // (tests) the block the held keys preview now, −1 = none
    int oneNoteBlockForTests (const std::vector<int>& held)
    {
        oneNoteFollow (held);
        return oneNoteBlock;
    }

    std::function<void()> onChanged;       // a block or the key changed: the dialog writes the notes again
    std::function<void()> onGenerate;      // the Generate button (the dialog runs the chosen mode)
    std::function<void()> onKeyChanged;    // the key tab changed the key / scale (the dialog's Key and Scale follow)
    std::function<void()> onBassChanged;   // the spanner's Bass (the dialog's "Bass note" follows)
    std::function<bool()> bassOn;          // the dialog's "Bass note"
    std::function<void (bool)> setBassOn;

    static constexpr int topBarHeight = 34, rulerHeight = 16, tabHeight = 19, blocksHeight = 124, bottomHeight = 26,
                         altHeight = 86;
    int preferredHeight() const noexcept { return topBarHeight + rulerHeight + tabHeight + blocksHeight + bottomHeight + 4; }

    // FL: "You must have exactly one chord selected to enable MIDI learn." Returns whether learning is on.
    bool setLearning (bool on)
    {
        if (on && state.selected.size() != 1)
        {
            if (onMessage)
                onMessage (tr ("You must have exactly one chord selected to enable MIDI learn."));
            on = false;
        }
        state.learning = on;
        learnPeak.clear();
        learnHeld = false;
        updateTimer();
        repaint();
        return on;
    }

    // (for the tests and the shot route)
    juce::PopupMenu chordMenuForSnapshot (int block) { return chordMenu (block); }
    juce::PopupMenu optionsMenuForSnapshot() { return optionsMenu(); }
    juce::PopupMenu keyMenuForSnapshot() { return keyMenu(); }
    void showAlternativesForSnapshot (int block)
    {
        if (block >= 0 && block < (int) state.strip.blocks.size())
            showAlternatives (block);
        else
            hideAlternatives();
    }
    // a played chord as Learn from MIDI input takes it (the keys held at their fullest, then released)
    bool learnKeysForSnapshot (const std::vector<int>& keys) { return learn (keys); }

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        g.fillAll (bg2);

        // --- top bar: [spanner] [Generate] [Rework] [Start over] [Analyze]
        const auto top = topBar();
        theme::fillRoundRect (g, top.toFloat().reduced (0.0f, 2.0f), theme::radius::md, bg3);
        icons::draw (g, Icon::wrench, spannerArea().toFloat().reduced (4.0f), hovered == Part::spanner ? textPrimary : textSecondary);
        {
            // (round 190zk-C) FL's Play button and Solo box, top left
            const auto p = playArea().toFloat();
            theme::fillRoundRect (g, p, theme::radius::sm, hovered == Part::play ? bg6 : bg5);
            icons::draw (g, playing ? Icon::stop : Icon::play, p.withSizeKeepingCentre (16.0f, 16.0f), playing ? accent : textPrimary);
            const auto box = soloArea().toFloat();
            const auto dot = box.withWidth (box.getHeight()).reduced (3.0f);
            g.setColour (bg0);
            g.fillEllipse (dot);
            g.setColour (state.solo ? accent : textDisabled);
            g.drawEllipse (dot, 1.2f);
            if (state.solo)
                g.fillEllipse (dot.reduced (3.5f));
            g.setColour (hovered == Part::solo ? textPrimary : textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawText (tr ("Solo"), box.withTrimmedLeft (box.getHeight() + 2.0f).toNearestInt(), juce::Justification::centredLeft, false);
        }
        {
            const auto b = generateArea().toFloat();
            theme::fillRoundRect (g, b, theme::radius::md, hovered == Part::generate ? accentHover : accent);
            g.setColour (onAccent);
            g.setFont (theme::font (theme::type::body, true));
            g.drawText (tr ("Generate"), b.toNearestInt(), juce::Justification::centred, false);
        }
        for (int m = 0; m < 3; ++m)
        {
            if (m == 2 && ! state.analyzeAvailable)
                continue;
            const auto r = modeArea (m).toFloat();
            const auto lit = (int) state.mode == m;
            if (hovered == Part::mode && hoveredIndex == m)
                theme::fillRoundRect (g, r, theme::radius::sm, bg5);
            const Icon icon = m == 0 ? Icon::loop : m == 1 ? Icon::dice : Icon::zoom;
            icons::draw (g, icon, r.reduced (3.0f), lit ? warning : textSecondary);
        }

        // --- ruler and key tab
        const auto ruler = rulerArea();
        g.setColour (bg0);
        g.fillRect (ruler);
        g.setFont (theme::font (theme::type::caption));
        const auto bar = (double) barTicks();
        const auto total = (double) std::max<std::int64_t> (1, state.strip.length());
        for (double t = 0.0; t < total; t += bar)
        {
            const auto x = tickToX (t);
            g.setColour (textDisabled);
            g.drawVerticalLine (x, (float) ruler.getY() + 3.0f, (float) ruler.getBottom());
            g.setColour (textSecondary);
            g.drawText (juce::String ((int) std::lround (t / bar) + 1), x + 3, ruler.getY(), 30, ruler.getHeight(), juce::Justification::centredLeft, false);
        }
        {
            const auto tab = tabArea();
            const auto text = juce::String (chordstrip::keyName (state.strip));
            g.setFont (theme::font (theme::type::small));
            const auto w = juce::jmin (tab.getWidth(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 32);
            const auto t = tab.withWidth (w).toFloat();
            juce::Path p; // FL's tab: square left, a slanted right edge
            p.startNewSubPath (t.getX(), t.getBottom());
            p.lineTo (t.getX(), t.getY() + 2.0f);
            p.lineTo (t.getRight() - 10.0f, t.getY() + 2.0f);
            p.lineTo (t.getRight(), t.getBottom());
            p.closeSubPath();
            g.setColour (hovered == Part::tab ? bg6 : bg5);
            g.fillPath (p);
            icons::draw (g, Icon::note, t.withWidth (16.0f).withTrimmedTop (3.0f).reduced (2.0f), textPrimary);
            g.setColour (textPrimary);
            g.drawText (text, t.withTrimmedLeft (18.0f).toNearestInt(), juce::Justification::centredLeft, false);
        }

        // --- the blocks
        const auto area = blocksArea();
        g.setColour (bg0);
        g.fillRect (area);
        const auto [low, high] = keyRange();
        for (std::size_t i = 0; i < state.strip.blocks.size(); ++i)
            paintBlock (g, (int) i, low, high);

        // --- bottom bar (FL): undo, redo | Names abs / rel, Chord nudge slide / swap, Snap
        {
            icons::draw (g, Icon::undo, undoArea().toFloat().reduced (2.0f), canUndo() ? (hovered == Part::undo ? textPrimary : textSecondary) : textDisabled);
            icons::draw (g, Icon::redo, redoArea().toFloat().reduced (2.0f), canRedo() ? (hovered == Part::redo ? textPrimary : textSecondary) : textDisabled);
            const auto toggle = [&] (juce::Rectangle<int> sw, bool right, const juce::String& left, const juce::String& rightText, const juce::String& caption, int captionWidth) {
                g.setColour (textSecondary);
                g.setFont (theme::font (theme::type::small));
                g.drawText (caption, sw.withX (sw.getX() - captionWidth - 6).withWidth (captionWidth), juce::Justification::centredRight, false);
                theme::fillRoundRect (g, sw.toFloat(), sw.getHeight() * 0.5f, bg4);
                const auto knob = right ? sw.toFloat().removeFromRight ((float) sw.getHeight()) : sw.toFloat().removeFromLeft ((float) sw.getHeight());
                g.setColour (textSecondary);
                g.fillEllipse (knob.reduced (3.0f));
                g.setColour (textPrimary);
                g.setFont (theme::font (theme::type::caption));
                g.drawText (right ? rightText : left, right ? sw.withTrimmedRight (sw.getHeight()) : sw.withTrimmedLeft (sw.getHeight()), juce::Justification::centred, false);
            };
            toggle (namesSwitchArea(), state.relativeNames, "abs", "rel", tr ("Names"), captionWidth (tr ("Names"), 54));
            toggle (nudgeSwitchArea(), state.nudge == chordstrip::Nudge::swap, tr ("slide"), tr ("swap"), tr ("Chord nudge"), captionWidth (tr ("Chord nudge"), 92));
            const auto sn = snapArea();
            g.setColour (textSecondary);
            g.setFont (theme::font (theme::type::small));
            const auto snapCaption = captionWidth (tr ("Snap"), 38);
            g.drawText (tr ("Snap"), sn.withX (sn.getX() - snapCaption - 6).withWidth (snapCaption), juce::Justification::centredRight, false);
            theme::fillRoundRect (g, sn.toFloat(), theme::radius::sm, hovered == Part::snap ? bg5 : bg4);
            g.setColour (textPrimary);
            g.drawText (snapName (state.snap), sn.withTrimmedLeft (6).withTrimmedRight (14), juce::Justification::centredLeft, false);
            icons::draw (g, Icon::chevronDown, sn.toFloat().removeFromRight (14.0f).reduced (2.0f, 4.0f), textSecondary);
        }

        // --- the alternatives (FL's AltChordsPanel)
        if (altBlock >= 0)
            paintAlternatives (g);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setHover (e.getPosition());
        const auto i = blockAt (e.getPosition());
        setMouseCursor (i >= 0 && edgeAt (blockArea (i), e.getPosition()) != 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { setHover ({ -1, -1 }); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto pos = e.getPosition();
        const auto right = e.mods.isPopupMenu();

        if (altBlock >= 0 && altPanel().contains (pos))
        {
            if (altClose().contains (pos))
                hideAlternatives();
            else if (altRefresh().contains (pos))
            {
                ++state.seed;
                alternativesList = altCandidates (altBlock);
                repaint();
            }
            else if (const auto k = altAt (pos); k >= 0)
            {
                if (right) // (right click: preview)
                {
                    auto b = state.strip.blocks[(std::size_t) altBlock];
                    b.chord = alternativesList[(std::size_t) k];
                    preview ({ b });
                }
                else
                {
                    auto& b = state.strip.blocks[(std::size_t) altBlock];
                    b.chord = alternativesList[(std::size_t) k];
                    edited();
                    hideAlternatives();
                }
            }
            return;
        }

        // (round 190zk-C) Play, Solo, undo / redo, Chord nudge, Snap
        if (! right && playArea().contains (pos)) { playProgression(); repaint(); return; }
        if (! right && soloArea().contains (pos)) { setSolo (! state.solo); return; }
        if (! right && undoArea().contains (pos)) { undo(); return; }
        if (! right && redoArea().contains (pos)) { undo (true); return; }
        if (! right && nudgeSwitchArea().expanded (2).contains (pos))
        {
            state.nudge = state.nudge == chordstrip::Nudge::slide ? chordstrip::Nudge::swap : chordstrip::Nudge::slide;
            repaint();
            return;
        }
        if (! right && snapArea().contains (pos))
        {
            snapMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (snapArea())));
            return;
        }
        if (! right && spannerArea().contains (pos))
        {
            optionsMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (spannerArea())));
            return;
        }
        if (! right && generateArea().contains (pos))
        {
            if (onGenerate)
                onGenerate();
            return;
        }
        for (int m = 0; m < 3; ++m)
            if (! right && (m < 2 || state.analyzeAvailable) && modeArea (m).contains (pos))
            {
                state.mode = (chordstrip::GenMode) m;
                repaint();
                return;
            }
        if (tabArea().contains (pos) && tabTextArea().contains (pos))
        {
            keyMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }
        if (! right && namesSwitchArea().expanded (2).contains (pos))
        {
            state.relativeNames = ! state.relativeNames;
            repaint();
            return;
        }

        const auto i = blockAt (pos);
        if (i < 0)
        {
            if (! right)
                state.selected.clear();
            repaint();
            return;
        }
        const auto r = blockArea (i);
        auto& b = state.strip.blocks[(std::size_t) i];

        if (right && e.mods.isAltDown()) // FL: Alt+right-click previews the chord
        {
            preview ({ b });
            return;
        }
        if (right)
        {
            if (! state.selected.contains (i))
                state.selected = { i };
            repaint();
            chordMenu (i).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
            return;
        }
        if (lockArea (r).contains (pos))
        {
            b.locked = ! b.locked;
            repaint();
            return;
        }
        if (regenArea (r).contains (pos))
        {
            regenerate (i);
            return;
        }
        if (altArrowArea (r).contains (pos))
        {
            state.selected = { i };
            showAlternatives (i);
            return;
        }
        if (bassArea (r).contains (pos))
        {
            b.bass = ! b.bass;
            edited();
            return;
        }
        if (e.mods.isCommandDown()) // FL: Ctrl+click selects more than one
        {
            if (state.selected.contains (i))
                state.selected.erase (i);
            else
                state.selected.insert (i);
        }
        else
        {
            state.selected = { i };
            // (round 190zk-C) FL's chord drag: the body moves the block (Chord nudge: slide / swap), an edge resizes it
            dragBlock = i;
            dragEdge = edgeAt (r, pos);
            dragOrigin = state.strip;
            dragFrom = pos.x;
            dragTotal = state.strip.length();
            dragMoved = false;
        }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragBlock < 0 || dragBlock >= (int) dragOrigin.blocks.size())
            return;
        const auto dx = e.getPosition().x - dragFrom;
        if (! dragMoved && std::abs (dx) < 3)
            return;
        dragMoved = true;
        const auto perPixel = (double) std::max<std::int64_t> (1, dragTotal) / (double) std::max (1, getWidth() - 4);
        const auto step = chordstrip::snapTicks (state.snap);
        const auto snapTo = [step] (double t) { return (std::int64_t) std::llround (t / (double) step) * step; };
        state.strip = dragOrigin;
        if (dragEdge == 0)
        {
            const auto to = snapTo ((double) dragOrigin.startOf ((std::size_t) dragBlock) + dx * perPixel);
            const auto now = chordstrip::moveBlock (state.strip, dragBlock, to, state.nudge);
            state.selected = { now };
        }
        else
        {
            const auto edge = dragEdge > 0 ? dragOrigin.endOf ((std::size_t) dragBlock) : dragOrigin.startOf ((std::size_t) dragBlock);
            chordstrip::resizeBlock (state.strip, dragBlock, snapTo ((double) edge + dx * perPixel), dragEdge > 0, step);
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        const auto moved = dragMoved && ! (state.strip == dragOrigin);
        dragBlock = -1;
        dragMoved = false;
        dragTotal = 0;
        if (moved)
            edited();
        else
            repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        // FL: a double-click on a chord shows its alternatives; with Shift it adds a passing chord
        const auto i = blockAt (e.getPosition());
        if (i < 0 || (altBlock >= 0 && altPanel().contains (e.getPosition())))
            return;
        if (e.mods.isShiftDown())
            passing (i);
        else
            showAlternatives (i);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        // FL: Shift+wheel changes the hovered chord's inversion, Alt+wheel transposes it
        const auto i = blockAt (e.getPosition());
        if (i < 0 || w.deltaY == 0.0f)
            return;
        auto& b = state.strip.blocks[(std::size_t) i];
        const auto step = w.deltaY > 0 ? 1 : -1;
        if (e.mods.isShiftDown())
            chordstrip::invert (state.strip, b, state.octave, step > 0);
        else if (e.mods.isAltDown())
            chordstrip::transpose (state.strip, b, step);
        else
            return;
        edited();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto cmd = key.getModifiers().isCommandDown();
        if (key == juce::KeyPress::deleteKey)
        {
            deleteSelected();
            return true;
        }
        if (cmd && key.getKeyCode() == 'A') { for (int i = 0; i < (int) state.strip.blocks.size(); ++i) state.selected.insert (i); repaint(); return true; }
        if (cmd && key.getKeyCode() == 'D') { state.selected.clear(); repaint(); return true; }
        if (cmd && key.getKeyCode() == 'G') { if (onGenerate) onGenerate(); return true; }
        if (cmd && key.getKeyCode() == 'C' && ! state.selected.empty()) { state.clipboard = state.strip.blocks[(std::size_t) *state.selected.begin()]; return true; }
        if (cmd && key.getKeyCode() == 'V' && state.clipboard && ! state.selected.empty()) { pasteInto (*state.selected.begin()); return true; }
        if (key == juce::KeyPress::spaceKey) { playProgression(); repaint(); return true; } // (round 190zk-C: as Play)
        if (key == juce::KeyPress::escapeKey && altBlock >= 0) { hideAlternatives(); return true; }
        return false;
    }

    void resized() override {}

    // FL's hints for the top bar (DFM TPRChordToolForm)
    juce::String getTooltip() override
    {
        switch (hovered)
        {
            case Part::spanner: return tr ("Options for generation");
            case Part::generate: return tr ("Run generative model on all existing chords");
            case Part::mode:
                return hoveredIndex == 0 ? tr ("Generate mode") : hoveredIndex == 1 ? tr ("Generate mode: Start over")
                                                                                    : tr ("Generate mode: Analyze the notes found in the Piano roll");
            case Part::tab: return tr ("Right-click: the key and scale");
            case Part::play: return tr ("Preview progression");
            case Part::solo: return tr ("Solo current channel");
            case Part::undo: return tr ("Undo");
            case Part::redo: return tr ("Redo");
            case Part::nudge: return tr ("Toggle between sliding and swapping chords when moving them");
            case Part::snap: return tr ("Set a snap resolution for chord movements");
            case Part::block: return tr ("[LMB] select, drag to move, drag an edge to resize  [Ctrl] more  [RMB] chord options  [Alt][RMB] preview  [Double-click] alternatives");
            case Part::none:
            case Part::alt: break;
        }
        return {};
    }

private:
    enum class Part { none, spanner, generate, mode, tab, block, alt, play, solo, undo, redo, nudge, snap };

    // --- geometry ----------------------------------------------------------------------------------
    juce::Rectangle<int> topBar() const { return getLocalBounds().removeFromTop (topBarHeight); }
    juce::Rectangle<int> spannerArea() const { return { topBar().getCentreX() - 110, 6, 24, 24 }; }
    juce::Rectangle<int> generateArea() const { return { topBar().getCentreX() - 80, 5, 96, 26 }; }
    juce::Rectangle<int> modeArea (int m) const { return { topBar().getCentreX() + 22 + m * 26, 7, 22, 22 }; }
    juce::Rectangle<int> rulerArea() const { return { 0, topBarHeight, getWidth(), rulerHeight }; }
    juce::Rectangle<int> tabArea() const { return { 0, topBarHeight + rulerHeight, getWidth(), tabHeight }; }
    juce::Rectangle<int> tabTextArea() const { return tabArea().withWidth (220); }
    juce::Rectangle<int> blocksArea() const { return { 0, topBarHeight + rulerHeight + tabHeight, getWidth(), blocksHeight }; }
    juce::Rectangle<int> bottomArea() const { return { 0, blocksArea().getBottom(), getWidth(), bottomHeight }; }
    // (round 190zk-C) FL's bottom bar: undo, redo on the left; Names, Chord nudge, Snap on the right
    // (the captions take the width their translation needs)
    static int captionWidth (const juce::String& text, int least)
    {
        return juce::jmax (least, juce::GlyphArrangement::getStringWidthInt (theme::font (theme::type::small), text) + 4);
    }
    juce::Rectangle<int> snapArea() const { return { getWidth() - 92, bottomArea().getY() + 4, 84, 19 }; }
    juce::Rectangle<int> nudgeSwitchArea() const
    {
        return { snapArea().getX() - captionWidth (tr ("Snap"), 38) - 12 - 64, bottomArea().getY() + 5, 64, 17 };
    }
    juce::Rectangle<int> namesSwitchArea() const
    {
        return { nudgeSwitchArea().getX() - captionWidth (tr ("Chord nudge"), 92) - 14 - 52, bottomArea().getY() + 5, 52, 17 };
    }
    juce::Rectangle<int> undoArea() const { return { 8, bottomArea().getY() + 4, 20, 19 }; }
    juce::Rectangle<int> redoArea() const { return { 32, bottomArea().getY() + 4, 20, 19 }; }
    // FL's top-left Play button and Solo box
    juce::Rectangle<int> playArea() const { return { 8, 5, 40, 24 }; }
    juce::Rectangle<int> soloArea() const { return { 54, 7, 64, 20 }; }

    std::int64_t barTicks() const { return std::max<std::int64_t> (1, engine.getSong().meter().bar()); }
    int tickToX (double t) const
    {
        const auto total = (double) std::max<std::int64_t> (1, dragTotal > 0 ? dragTotal : state.strip.length()); // (the scale holds while dragging)
        return juce::roundToInt (2.0 + t / total * (getWidth() - 4)); // FL's Zoom: every chord across the viewer
    }
    juce::Rectangle<int> blockArea (int i) const
    {
        const auto a = blocksArea();
        const auto x0 = tickToX ((double) state.strip.startOf ((std::size_t) i));
        const auto x1 = tickToX ((double) state.strip.endOf ((std::size_t) i));
        return { x0 + 1, a.getY() + 1, juce::jmax (8, x1 - x0 - 1), a.getHeight() - 2 };
    }
    static juce::Rectangle<int> lockArea (juce::Rectangle<int> r) { return { r.getX() + 4, r.getY() + 4, 14, 14 }; }
    static juce::Rectangle<int> inversionArea (juce::Rectangle<int> r) { return { r.getRight() - 30, r.getY() + 4, 26, 14 }; }
    static juce::Rectangle<int> regenArea (juce::Rectangle<int> r) { return { r.getX() + 4, r.getBottom() - 18, 14, 14 }; }
    static juce::Rectangle<int> altArrowArea (juce::Rectangle<int> r) { return { r.getCentreX() - 8, r.getBottom() - 18, 16, 14 }; }
    static juce::Rectangle<int> bassArea (juce::Rectangle<int> r) { return { r.getRight() - 18, r.getBottom() - 18, 14, 14 }; }
    int blockAt (juce::Point<int> p) const
    {
        for (int i = 0; i < (int) state.strip.blocks.size(); ++i)
            if (blockArea (i).contains (p))
                return i;
        return -1;
    }

    // the keys the lines show: every block's notes, padded
    std::pair<int, int> keyRange() const
    {
        int low = 128, high = -1;
        for (const auto& b : state.strip.blocks)
        {
            for (auto k : chordstrip::renderMain (state.strip, b, state.octave))
                low = juce::jmin (low, k), high = juce::jmax (high, k);
            const auto bk = chordstrip::renderBass (state.strip, b, state.octave);
            low = juce::jmin (low, bk), high = juce::jmax (high, bk);
        }
        if (high < low)
            return { 48, 72 };
        return { low - 2, high + 2 };
    }

    void setHover (juce::Point<int> p)
    {
        auto part = Part::none;
        int index = -1;
        if (playArea().contains (p))
            part = Part::play;
        else if (soloArea().contains (p))
            part = Part::solo;
        else if (undoArea().contains (p))
            part = Part::undo;
        else if (redoArea().contains (p))
            part = Part::redo;
        else if (nudgeSwitchArea().expanded (2).contains (p))
            part = Part::nudge;
        else if (snapArea().contains (p))
            part = Part::snap;
        else if (spannerArea().contains (p))
            part = Part::spanner;
        else if (generateArea().contains (p))
            part = Part::generate;
        else if (tabTextArea().contains (p))
            part = Part::tab;
        else
            for (int m = 0; m < 3; ++m)
                if (modeArea (m).contains (p))
                    part = Part::mode, index = m;
        if (part == Part::none)
            if (const auto i = blockAt (p); i >= 0)
                part = Part::block, index = i;
        if (part != hovered || index != hoveredIndex)
        {
            hovered = part;
            hoveredIndex = index;
            repaint();
        }
    }

    // --- painting ------------------------------------------------------------------------------------
    void paintBlock (juce::Graphics& g, int i, int low, int high) const
    {
        using namespace theme::colour;
        const auto& b = state.strip.blocks[(std::size_t) i];
        const auto r = blockArea (i);
        const auto rf = r.toFloat();
        const auto isHovered = hovered == Part::block && hoveredIndex == i;
        theme::fillRoundRect (g, rf, theme::radius::sm, isHovered ? bg6 : bg5);

        // lock (top left)
        drawLock (g, lockArea (r).toFloat(), b.locked ? textPrimary : textDisabled, b.locked);
        // inversion "⇕ n" (top right)
        {
            const auto n = (int) juce::jmax<std::size_t> (1, b.chord.intervals.size());
            const auto shown = chordstrip::shownInversion (state.strip, b, state.octave); // (round 190zk-C: FL reads it from the notes)
            const auto inv = state.strip.lynxSmooth ? ((shown % n) + n) % n : shown;
            const auto a = inversionArea (r).toFloat();
            juce::Path arrows;
            const auto cx = a.getX() + 6.0f, cy = a.getCentreY();
            arrows.addTriangle (cx - 3.0f, cy - 1.5f, cx + 3.0f, cy - 1.5f, cx, cy - 5.5f);
            arrows.addTriangle (cx - 3.0f, cy + 1.5f, cx + 3.0f, cy + 1.5f, cx, cy + 5.5f);
            g.setColour (textPrimary);
            g.fillPath (arrows);
            g.setFont (theme::font (theme::type::caption, true));
            g.drawText (juce::String (inv), a.withTrimmedLeft (12.0f).toNearestInt(), juce::Justification::centredLeft, false);
        }

        // the notes as lines: main notes above, the bass line under them
        const auto lines = rf.reduced (6.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (24.0f);
        const auto keyY = [&] (int key) {
            return lines.getBottom() - (float) (key - low) / (float) juce::jmax (1, high - low) * lines.getHeight();
        };
        const auto lineColour = theme::noteColour (0.78f);
        if (b.main)
            for (auto k : chordstrip::renderMain (state.strip, b, state.octave))
            {
                g.setColour (lineColour);
                g.fillRect (lines.getX(), juce::jlimit (lines.getY(), lines.getBottom() - 2.0f, keyY (k) - 1.0f), lines.getWidth(), 2.0f);
            }
        if (b.bass && (bassOn == nullptr || bassOn()))
        {
            g.setColour (lineColour.withMultipliedAlpha (0.85f));
            g.fillRect (lines.getX(), juce::jlimit (lines.getY(), lines.getBottom() - 2.0f, keyY (chordstrip::renderBass (state.strip, b, state.octave)) - 1.0f), lines.getWidth(), 2.0f);
        }

        // the name in its label
        {
            const auto name = lynx::utf8text::toJuce (chordstrip::blockName (state.strip, b, state.relativeNames));
            g.setFont (theme::font (theme::type::title, false));
            const auto w = juce::jmin ((int) rf.getWidth() - 8, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 10);
            const auto label = juce::Rectangle<float> ((float) w, 22.0f).withCentre ({ rf.getCentreX(), rf.getY() + rf.getHeight() * 0.45f });
            theme::fillRoundRect (g, label, theme::radius::sm, bg3);
            g.setColour (textPrimary);
            g.drawFittedText (name, label.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        }

        // bottom: Regenerate, Show alternatives, Bass
        icons::draw (g, Icon::loop, regenArea (r).toFloat(), textSecondary);
        {
            const auto a = altArrowArea (r).toFloat();
            juce::Path v;
            v.addTriangle (a.getCentreX() - 4.0f, a.getCentreY() - 2.0f, a.getCentreX() + 4.0f, a.getCentreY() - 2.0f, a.getCentreX(), a.getCentreY() + 3.0f);
            g.setColour (textPrimary);
            g.fillPath (v);
        }
        drawBassClef (g, bassArea (r).toFloat(), b.bass ? textPrimary : textDisabled);

        // selected: green outline (FL), red while learning from MIDI
        if (state.selected.contains (i))
        {
            g.setColour (state.learning ? record : ledOn);
            g.drawRoundedRectangle (rf.reduced (1.0f), theme::radius::sm, 2.0f);
        }
    }

    static void drawLock (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c, bool closed)
    {
        const auto body = juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + a.getHeight() * 0.45f, a.getWidth() - 4.0f, a.getHeight() * 0.5f);
        g.setColour (c);
        g.fillRoundedRectangle (body, 1.5f);
        juce::Path shackle;
        const auto w = body.getWidth() * 0.62f;
        const auto x = body.getCentreX() - w * 0.5f;
        shackle.startNewSubPath (x, body.getY());
        shackle.lineTo (x, a.getY() + 3.5f);
        shackle.quadraticTo (body.getCentreX(), a.getY() - 0.5f, x + w, a.getY() + 3.5f);
        shackle.lineTo (x + w, closed ? body.getY() : a.getY() + 5.0f);
        g.strokePath (shackle, juce::PathStrokeType (1.5f));
    }

    static void drawBassClef (juce::Graphics& g, juce::Rectangle<float> a, juce::Colour c)
    {
        // a bass clef: a hook curling down to the left, and two dots on its right
        juce::Path p;
        const auto x = a.getX() + 1.5f, y = a.getY() + 2.0f, h = a.getHeight() - 3.0f;
        p.startNewSubPath (x + 1.5f, y + h * 0.32f);
        p.cubicTo (x + 1.0f, y - 0.5f, x + h * 0.78f, y - 0.5f, x + h * 0.72f, y + h * 0.42f);
        p.cubicTo (x + h * 0.66f, y + h * 0.75f, x + h * 0.3f, y + h * 0.92f, x, y + h);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (x + 1.0f, y + h * 0.22f, 2.6f, 2.6f);
        g.fillEllipse (a.getRight() - 3.0f, y + h * 0.12f, 2.0f, 2.0f);
        g.fillEllipse (a.getRight() - 3.0f, y + h * 0.45f, 2.0f, 2.0f);
    }

    juce::Rectangle<int> altPanel() const
    {
        const auto r = blockArea (altBlock);
        return juce::Rectangle<int> (juce::jmax (0, r.getX()), blocksArea().getBottom() - altHeight, 3 * 96 + 4, altHeight)
            .constrainedWithin (getLocalBounds());
    }
    juce::Rectangle<int> altClose() const { const auto p = altPanel(); return { p.getRight() - 16, p.getY() + 2, 14, 14 }; }
    juce::Rectangle<int> altRefresh() const { const auto p = altPanel(); return { p.getRight() - 34, p.getY() + 2, 14, 14 }; }
    juce::Rectangle<int> altCell (int k) const
    {
        const auto p = altPanel();
        return { p.getX() + 2 + (k % 3) * 96, p.getY() + 20 + (k / 3) * 32, 94, 30 };
    }
    int altAt (juce::Point<int> pos) const
    {
        for (int k = 0; k < (int) alternativesList.size(); ++k)
            if (altCell (k).contains (pos))
                return k;
        return -1;
    }

    void paintAlternatives (juce::Graphics& g) const
    {
        using namespace theme::colour;
        const auto p = altPanel();
        theme::fillRoundRect (g, p.toFloat(), theme::radius::md, bg3);
        g.setColour (borderStrong);
        g.drawRoundedRectangle (p.toFloat().reduced (0.5f), theme::radius::md, 1.0f);
        g.setColour (textSecondary);
        g.setFont (theme::font (theme::type::caption));
        g.drawText (tr ("Select alternative chord (right click to preview)"), p.withHeight (18).withTrimmedLeft (5).withTrimmedRight (36),
                    juce::Justification::centredLeft, true);
        icons::draw (g, Icon::loop, altRefresh().toFloat(), textSecondary);
        icons::draw (g, Icon::close, altClose().toFloat(), textSecondary);
        for (int k = 0; k < (int) alternativesList.size(); ++k)
        {
            const auto c = altCell (k);
            theme::fillRoundRect (g, c.toFloat(), theme::radius::sm, bg5);
            chordstrip::Block b = state.strip.blocks[(std::size_t) altBlock];
            b.chord = alternativesList[(std::size_t) k];
            g.setColour (textPrimary);
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (lynx::utf8text::toJuce (chordstrip::blockName (state.strip, b, state.relativeNames)), c, juce::Justification::centred, 1, 1.0f);
        }
    }

    // --- actions -------------------------------------------------------------------------------------
    void edited()
    {
        repaint();
        if (onChanged)
            onChanged();
        remember(); // (round 190zk-C: the strip's own undo)
    }

    // (round 190zk-C) an edge of a block under the mouse: −1 its start, 1 its end, 0 none (5 px, not on its buttons)
    int edgeAt (juce::Rectangle<int> r, juce::Point<int> p) const
    {
        if (! r.contains (p) || lockArea (r).contains (p) || regenArea (r).contains (p) || bassArea (r).contains (p) || inversionArea (r).contains (p))
            return 0;
        if (p.x >= r.getRight() - 5)
            return 1;
        if (p.x <= r.getX() + 4)
            return -1;
        return 0;
    }

    static juce::String snapName (int index)
    {
        static const char* names[] = { TR_NOOP ("none"), TR_NOOP ("1/2 step"), TR_NOOP ("step"), TR_NOOP ("1/3 beat"), TR_NOOP ("1/2 beat"), TR_NOOP ("beat") };
        return tr (names[juce::jlimit (0, 5, index)]);
    }

    juce::PopupMenu snapMenu()
    {
        juce::PopupMenu m;
        for (int k = 0; k <= 5; ++k)
            m.addItem (snapName (k), true, state.snap == k, [this, k] { state.snap = k; repaint(); });
        return m;
    }

    chordstrip::GenerateOptions genOptions() const
    {
        chordstrip::GenerateOptions o;
        o.mode = state.mode;
        o.adventure = state.adventure;
        o.seed = state.seed;
        o.octave = state.octave;
        o.smoothVoicing = state.smooth;
        o.advanced = state.advanced;
        return o;
    }

    void regenerate (int i)
    {
        ++state.seed;
        auto& b = state.strip.blocks[(std::size_t) i];
        // (FL's single-chord regenerate: never the same chord again, the notes found as a guide unless Replace all)
        auto c = chordstrip::regenerateChord (state.strip, (std::size_t) i, state.adventure, state.seed, false, true,
                                              state.nonChord != chordstrip::NonChord::replaceAll ? &state.opening : nullptr, state.advanced);
        if (b.fixedBass >= 0)
            c.bass = -1;
        b.chord = c;
        edited();
    }

    void passing (int i)
    {
        ++state.seed;
        chordstrip::addPassingChord (state.strip, (std::size_t) i, genOptions());
        state.selected = { i };
        edited();
    }

    std::vector<chordstrip::Chord> altCandidates (int i) const
    {
        auto list = chordstrip::alternatives (state.strip, (std::size_t) i, 6 + (int) (state.seed % 3u));
        // (Refresh: the list starts further down the ranking)
        if (list.size() > 6)
            list.erase (list.begin(), list.begin() + (std::ptrdiff_t) (list.size() - 6));
        return list;
    }

    void showAlternatives (int i)
    {
        altBlock = i;
        alternativesList = altCandidates (i);
        repaint();
    }

    void hideAlternatives()
    {
        altBlock = -1;
        alternativesList.clear();
        repaint();
    }

    void deleteSelected()
    {
        if (state.selected.empty() || state.strip.blocks.size() <= 1)
            return;
        for (auto it = state.selected.rbegin(); it != state.selected.rend(); ++it)
            if (state.strip.blocks.size() > 1 && *it < (int) state.strip.blocks.size())
                state.strip.blocks.erase (state.strip.blocks.begin() + *it);
        state.selected.clear();
        hideAlternatives();
        edited();
    }

    void pasteInto (int i)
    {
        if (! state.clipboard || i < 0 || i >= (int) state.strip.blocks.size())
            return;
        const auto length = state.strip.blocks[(std::size_t) i].length;
        state.strip.blocks[(std::size_t) i] = *state.clipboard;
        state.strip.blocks[(std::size_t) i].length = length;
        edited();
    }

    // the dialog's chord types for Select chord › (FL's chord list, in LYNX's names)
    static const std::vector<std::pair<const char*, std::vector<int>>>& chordTypes()
    {
        static const std::vector<std::pair<const char*, std::vector<int>>> types {
            { TR_NOOP ("Major"), { 0, 4, 7 } }, { TR_NOOP ("Minor"), { 0, 3, 7 } }, { TR_NOOP ("Diminished"), { 0, 3, 6 } },
            { TR_NOOP ("Augmented"), { 0, 4, 8 } }, { TR_NOOP ("Sus2"), { 0, 2, 7 } }, { TR_NOOP ("Sus4"), { 0, 5, 7 } }, { "7", { 0, 4, 7, 10 } }, { "Maj7", { 0, 4, 7, 11 } },
            { "m7", { 0, 3, 7, 10 } }, { "m7b5", { 0, 3, 6, 10 } }, { "dim7", { 0, 3, 6, 9 } }, { "6", { 0, 4, 7, 9 } },
            { "m6", { 0, 3, 7, 9 } }, { "add9", { 0, 4, 7, 14 } }, { "madd9", { 0, 3, 7, 14 } }, { "9", { 0, 4, 7, 10, 14 } },
            { "m9", { 0, 3, 7, 10, 14 } }, { "Maj9", { 0, 4, 7, 11, 14 } },
        };
        return types;
    }

    // FL's Extra notes: how many notes over the triad (the key's seventh, ninth, eleventh)
    void setExtraNotes (int i, int count)
    {
        auto& c = state.strip.blocks[(std::size_t) i].chord;
        std::vector<int> triad (c.intervals.begin(), c.intervals.begin() + (std::ptrdiff_t) juce::jmin<std::size_t> (3, c.intervals.size()));
        const auto& steps = chordstrip::scaleSteps (state.strip.minor);
        const auto rel = chordstrip::pc (c.root - state.strip.tonic);
        const auto it = std::find (steps.begin(), steps.end(), rel);
        const auto diatonic = [&] (int degreesUp, int fallback) {
            if (it == steps.end())
                return fallback;
            const auto d = (int) (it - steps.begin());
            const auto v = chordstrip::pc (steps[(std::size_t) ((d + degreesUp) % 7)] - rel);
            return degreesUp >= 7 ? v + 12 : (v == 0 ? 11 : v);
        };
        const int extra[] = { diatonic (6, 10), diatonic (8, 2), diatonic (10, 5) };
        for (int k = 0; k < juce::jlimit (0, 3, count); ++k)
            triad.push_back (k == 0 ? extra[0] : extra[k] + 12);
        std::sort (triad.begin(), triad.end());
        triad.erase (std::unique (triad.begin(), triad.end()), triad.end());
        c.intervals = triad;
        edited();
    }

    juce::PopupMenu optionsMenu()
    {
        // FL's "Options for generation" (the spanner): Notes › Main, Bass; Non chord notes › four modes
        juce::PopupMenu m;
        m.addSectionHeader (tr ("Notes"));
        m.addItem (tr ("Main"), true, state.main, [this] { state.main = ! state.main; edited(); });
        m.addItem (tr ("Bass"), true, bassOn != nullptr && bassOn(), [this] {
            if (setBassOn)
                setBassOn (! (bassOn != nullptr && bassOn()));
            edited();
        });
        m.addSectionHeader (tr ("Non chord notes"));
        const std::pair<chordstrip::NonChord, const char*> modes[] = {
            { chordstrip::NonChord::replaceAll, TR_NOOP ("Replace all") }, { chordstrip::NonChord::replaceClashing, TR_NOOP ("Replace clashing") },
            { chordstrip::NonChord::keep, TR_NOOP ("Keep") }, { chordstrip::NonChord::snap, TR_NOOP ("Snap") }
        };
        for (const auto& [mode, name] : modes)
            m.addItem (tr (name), true, state.nonChord == mode, [this, mode = mode] {
                state.nonChord = mode;
                edited();
            });
        return m;
    }

    juce::PopupMenu keyMenu()
    {
        // FL's key tab menu: Edit › Root note / Scale, Randomize, Delete (the first tab can't be deleted)
        juce::PopupMenu edit, m;
        edit.addSectionHeader (tr ("Root note"));
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (int r = 0; r < 12; ++r)
            edit.addItem (names[r], true, state.strip.tonic == r, [this, r] { setKey (r, state.strip.minor); });
        edit.addSectionHeader (tr ("Scale"));
        edit.addItem (tr ("Major (Ionian)"), true, ! state.strip.minor, [this] { setKey (state.strip.tonic, false); });
        edit.addItem (tr ("Minor Natural (Aeolian)"), true, state.strip.minor, [this] { setKey (state.strip.tonic, true); });
        m.addSubMenu (tr ("Edit"), edit);
        m.addItem (tr ("Randomize"), [this] {
            juce::Random r ((juce::int64) ++state.seed * 31337);
            setKey (r.nextInt (12), r.nextBool());
        });
        m.addItem (tr ("Delete"), false, false, [] {});
        return m;
    }

    void setKey (int tonic, bool minor)
    {
        // the chords move with the key (their roots shift by the same interval); a mode change keeps the roots
        const auto delta = tonic - state.strip.tonic;
        for (auto& b : state.strip.blocks)
        {
            b.chord.root = chordstrip::pc (b.chord.root + delta);
            if (b.chord.bass >= 0)
                b.chord.bass = chordstrip::pc (b.chord.bass + delta);
            if (b.fixedBass >= 0)
                b.fixedBass = chordstrip::pc (b.fixedBass + delta);
        }
        state.strip.tonic = chordstrip::pc (tonic);
        state.strip.minor = minor;
        if (onKeyChanged)
            onKeyChanged();
        edited();
    }

    // Round 190ta (the 0.1.33 REA gap-hunt, prtools-0205..0261): FL's MultiSelMenu, the menu of a chord that is part of a
    // selection of several (FL's DFM, rea190bc/areas/prtools.tsv: "Multiple selection", Lock / Unlock, Main notes and Bass
    // note On / Off, Regenerate, Invert, Transpose, Fixed bass, Extra notes, Voicing, Color, Snap existing notes, Note
    // linking, Copy, Paste, Delete): each item acts on every selected chord
    juce::PopupMenu multiSelectionMenu()
    {
        const std::vector<int> targets (state.selected.begin(), state.selected.end());
        const auto each = [this, targets] (std::function<void (chordstrip::Block&)> change) {
            return [this, targets, change] {
                for (auto t : targets)
                    if (t >= 0 && t < (int) state.strip.blocks.size())
                        change (state.strip.blocks[(std::size_t) t]);
                edited();
            };
        };
        juce::PopupMenu m;
        m.addSectionHeader (tr ("Multiple selection"));
        m.addItem (tr ("Lock"), each ([] (chordstrip::Block& x) { x.locked = true; }));
        m.addItem (tr ("Unlock"), each ([] (chordstrip::Block& x) { x.locked = false; }));
        {
            juce::PopupMenu main, bass;
            main.addItem (tr ("On"), each ([] (chordstrip::Block& x) { x.main = true; }));
            main.addItem (tr ("Off"), each ([] (chordstrip::Block& x) { x.main = false; }));
            bass.addItem (tr ("On"), each ([] (chordstrip::Block& x) { x.bass = true; }));
            bass.addItem (tr ("Off"), each ([] (chordstrip::Block& x) { x.bass = false; }));
            m.addSubMenu (tr ("Main notes"), main);
            m.addSubMenu (tr ("Bass note"), bass);
        }
        m.addSectionHeader (tr ("Change chord"));
        m.addItem (tr ("Regenerate"), [this, targets] {
            for (auto t : targets)
                if (t >= 0 && t < (int) state.strip.blocks.size())
                    regenerate (t);
        });
        m.addSectionHeader (tr ("Change notes"));
        {
            juce::PopupMenu invert;
            invert.addItem (tr ("Up"), each ([this] (chordstrip::Block& x) { chordstrip::invert (state.strip, x, state.octave, true); }));
            invert.addItem (tr ("Down"), each ([this] (chordstrip::Block& x) { chordstrip::invert (state.strip, x, state.octave, false); }));
            m.addSubMenu (tr ("Invert"), invert);
        }
        {
            juce::PopupMenu t;
            t.addItem (tr ("One semitone up"), each ([this] (chordstrip::Block& x) { chordstrip::transpose (state.strip, x, 1); }));
            t.addItem (tr ("One semitone down"), each ([this] (chordstrip::Block& x) { chordstrip::transpose (state.strip, x, -1); }));
            t.addItem (tr ("One octave up"), each ([this] (chordstrip::Block& x) { chordstrip::transpose (state.strip, x, 12); }));
            t.addItem (tr ("One octave down"), each ([this] (chordstrip::Block& x) { chordstrip::transpose (state.strip, x, -12); }));
            t.addItem (tr ("Bass: one octave up"), each ([] (chordstrip::Block& x) { x.bassTranspose = std::min (1, x.bassTranspose + 1); }));
            t.addItem (tr ("Bass: one octave down"), each ([] (chordstrip::Block& x) { x.bassTranspose -= 1; }));
            m.addSubMenu (tr ("Transpose"), t);
        }
        {
            juce::PopupMenu fixed;
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            fixed.addItem (tr ("None"), each ([] (chordstrip::Block& x) { x.fixedBass = -1; }));
            for (int r = 0; r < 12; ++r)
                fixed.addItem (names[r], each ([r] (chordstrip::Block& x) { x.fixedBass = r; }));
            m.addSubMenu (tr ("Fixed bass"), fixed);
        }
        {
            juce::PopupMenu extra;
            const auto setExtra = [this, targets] (int count, bool relative) {
                return [this, targets, count, relative] {
                    for (auto t : targets)
                        if (t >= 0 && t < (int) state.strip.blocks.size())
                        {
                            const auto now = (int) state.strip.blocks[(std::size_t) t].chord.intervals.size() - 3;
                            setExtraNotes (t, relative ? juce::jmax (0, now - 1) : count);
                        }
                };
            };
            extra.addItem (tr ("Remove 1 note"), setExtra (0, true));
            extra.addItem (tr ("None"), setExtra (0, false));
            extra.addItem (tr ("1 note"), setExtra (1, false));
            extra.addItem (tr ("2 notes"), setExtra (2, false));
            extra.addItem (tr ("3 notes"), setExtra (3, false));
            m.addSubMenu (tr ("Extra notes"), extra);
        }
        {
            juce::PopupMenu v;
            const std::pair<chordstrip::Voicing, const char*> list[] = { { chordstrip::Voicing::block, TR_NOOP ("Block") }, { chordstrip::Voicing::open, TR_NOOP ("Open") },
                                                                          { chordstrip::Voicing::octave, TR_NOOP ("Octave") }, { chordstrip::Voicing::stacked, TR_NOOP ("Stacked") } };
            for (const auto& [voicing, name] : list)
                v.addItem (tr (name), each ([voicing = voicing] (chordstrip::Block& x) { x.voicing = voicing; }));
            m.addSubMenu (tr ("Voicing"), v);
        }
        {
            juce::PopupMenu colour;
            for (int c = 0; c < 8; ++c)
                colour.addItem (juce::String (c + 1), each ([c] (chordstrip::Block& x) { x.colour = c; }));
            m.addSubMenu (tr ("Color"), colour);
        }
        m.addSectionHeader (tr ("Piano roll notes"));
        m.addItem (tr ("Snap existing notes"), [this, targets] {
            if (onSnapExisting)
                for (auto t : targets)
                    onSnapExisting (t);
        });
        {
            juce::PopupMenu linking; // (FL's Link / Unlink: not built, as in the one-chord menu)
            linking.addItem (tr ("Link"), false, false, [] {});
            linking.addItem (tr ("Unlink"), false, false, [] {});
            m.addSubMenu (tr ("Note linking"), linking, false);
        }
        m.addSectionHeader (tr ("Chord actions"));
        m.addItem (tr ("Copy"), [this, first = targets.front()] { state.clipboard = state.strip.blocks[(std::size_t) first]; });
        m.addItem (tr ("Paste"), state.clipboard.has_value(), false, [this, targets] {
            for (auto t : targets)
                pasteInto (t);
        });
        m.addItem (tr ("Delete"), state.strip.blocks.size() > targets.size(), false, [this] { deleteSelected(); });
        return m;
    }

    juce::PopupMenu chordMenu (int i)
    {
        // round 190ta: a chord of a selection of several gets FL's MultiSelMenu
        if (state.selected.size() > 1 && state.selected.contains (i))
            return multiSelectionMenu();
        // FL's ChordMenu, in FL's order and sections (shot f30-chordmenu)
        auto& b = state.strip.blocks[(std::size_t) i];
        juce::PopupMenu m;
        m.addItem (tr ("Preview"), [this, i] { preview ({ state.strip.blocks[(std::size_t) i] }); });
        m.addItem (tr ("Preview from this chord"), [this, i] { previewFrom (i); });
        m.addItem (tr ("Lock"), true, b.locked, [this, i] { auto& x = state.strip.blocks[(std::size_t) i]; x.locked = ! x.locked; repaint(); });
        m.addItem (tr ("Main notes"), true, b.main, [this, i] { auto& x = state.strip.blocks[(std::size_t) i]; x.main = ! x.main; edited(); });
        m.addItem (tr ("Bass note"), true, b.bass, [this, i] { auto& x = state.strip.blocks[(std::size_t) i]; x.bass = ! x.bass; edited(); });

        m.addSectionHeader (tr ("Change chord"));
        m.addItem (tr ("Regenerate"), [this, i] { regenerate (i); });
        m.addItem (tr ("Show alternatives..."), [this, i] { showAlternatives (i); });
        m.addItem (tr ("Add passing chord"), [this, i] { passing (i); });
        {
            juce::PopupMenu select;
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            select.addSectionHeader (tr ("Root note"));
            for (int r = 0; r < 12; ++r)
                select.addItem (names[r], true, b.chord.root == r, [this, i, r] {
                    auto& x = state.strip.blocks[(std::size_t) i];
                    x.chord.root = r;
                    x.chord.bass = -1;
                    edited();
                });
            select.addSectionHeader (tr ("Chord"));
            for (const auto& [name, intervals] : chordTypes())
                select.addItem (tr (name), true, b.chord.intervals == intervals, [this, i, iv = intervals] {
                    state.strip.blocks[(std::size_t) i].chord.intervals = iv;
                    edited();
                });
            m.addSubMenu (tr ("Select chord"), select);
        }
        m.addItem (tr ("Type in chord name..."), [this, i] { typeChordName (i); });
        m.addItem (tr ("Learn from MIDI input"), true, state.learning, [this, i] {
            state.selected = { i };
            const auto on = setLearning (! state.learning);
            if (onLearnToggled)
                onLearnToggled (on);
        });

        m.addSectionHeader (tr ("Change notes"));
        {
            juce::PopupMenu invert;
            invert.addItem (tr ("Up"), [this, i] { chordstrip::invert (state.strip, state.strip.blocks[(std::size_t) i], state.octave, true); edited(); });
            invert.addItem (tr ("Down"), [this, i] { chordstrip::invert (state.strip, state.strip.blocks[(std::size_t) i], state.octave, false); edited(); });
            m.addSubMenu (tr ("Invert"), invert);
        }
        {
            juce::PopupMenu t;
            t.addItem (tr ("One semitone up"), [this, i] { chordstrip::transpose (state.strip, state.strip.blocks[(std::size_t) i], 1); edited(); });
            t.addItem (tr ("One semitone down"), [this, i] { chordstrip::transpose (state.strip, state.strip.blocks[(std::size_t) i], -1); edited(); });
            t.addItem (tr ("One octave up"), [this, i] { chordstrip::transpose (state.strip, state.strip.blocks[(std::size_t) i], 12); edited(); });
            t.addItem (tr ("One octave down"), [this, i] { chordstrip::transpose (state.strip, state.strip.blocks[(std::size_t) i], -12); edited(); });
            t.addItem (tr ("Bass: one octave up"), [this, i] { auto& x = state.strip.blocks[(std::size_t) i]; x.bassTranspose = std::min (1, x.bassTranspose + 1); edited(); });
            t.addItem (tr ("Bass: one octave down"), [this, i] { state.strip.blocks[(std::size_t) i].bassTranspose -= 1; edited(); });
            m.addSubMenu (tr ("Transpose"), t);
        }
        {
            juce::PopupMenu fixed;
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            fixed.addItem (tr ("None"), true, b.fixedBass < 0, [this, i] { state.strip.blocks[(std::size_t) i].fixedBass = -1; edited(); });
            for (int r = 0; r < 12; ++r)
                fixed.addItem (names[r], true, b.fixedBass == r, [this, i, r] { state.strip.blocks[(std::size_t) i].fixedBass = r; edited(); });
            m.addSubMenu (tr ("Fixed bass"), fixed);
        }
        {
            juce::PopupMenu extra;
            const auto now = (int) b.chord.intervals.size() - 3;
            extra.addItem (tr ("Remove 1 note"), now > 0, false, [this, i, now] { setExtraNotes (i, now - 1); });
            extra.addItem (tr ("None"), true, now <= 0, [this, i] { setExtraNotes (i, 0); });
            extra.addItem (tr ("1 note"), true, now == 1, [this, i] { setExtraNotes (i, 1); });
            extra.addItem (tr ("2 notes"), true, now == 2, [this, i] { setExtraNotes (i, 2); });
            extra.addItem (tr ("3 notes"), true, now == 3, [this, i] { setExtraNotes (i, 3); });
            m.addSubMenu (tr ("Extra notes"), extra);
        }
        {
            juce::PopupMenu v;
            const std::pair<chordstrip::Voicing, const char*> list[] = { { chordstrip::Voicing::block, TR_NOOP ("Block") }, { chordstrip::Voicing::open, TR_NOOP ("Open") },
                                                                          { chordstrip::Voicing::octave, TR_NOOP ("Octave") }, { chordstrip::Voicing::stacked, TR_NOOP ("Stacked") } };
            for (const auto& [voicing, name] : list)
                v.addItem (tr (name), true, b.voicing == voicing, [this, i, voicing = voicing] { state.strip.blocks[(std::size_t) i].voicing = voicing; edited(); });
            m.addSubMenu (tr ("Voicing"), v);
        }
        {
            juce::PopupMenu colour;
            for (int c = 0; c < 8; ++c)
                colour.addItem (juce::String (c + 1), true, b.colour == c, [this, i, c] { state.strip.blocks[(std::size_t) i].colour = c; edited(); });
            m.addSubMenu (tr ("Color"), colour);
        }

        m.addSectionHeader (tr ("Piano roll notes"));
        m.addItem (tr ("Snap existing notes"), [this, i] {
            if (onSnapExisting)
                onSnapExisting (i);
        });
        {
            juce::PopupMenu linking; // (FL's Replace / Link / Unlink: not built in this round)
            linking.addItem (tr ("Replace"), false, false, [] {});
            linking.addItem (tr ("Link"), false, false, [] {});
            linking.addItem (tr ("Unlink"), false, false, [] {});
            m.addSubMenu (tr ("Note linking"), linking, false);
        }

        m.addSectionHeader (tr ("Chord actions"));
        m.addItem (tr ("Copy"), [this, i] { state.clipboard = state.strip.blocks[(std::size_t) i]; });
        m.addItem (tr ("Paste"), state.clipboard.has_value(), false, [this, i] { pasteInto (i); });
        {
            juce::PopupMenu swap;
            swap.addItem (tr ("Left"), i > 0, false, [this, i] { std::swap (state.strip.blocks[(std::size_t) i], state.strip.blocks[(std::size_t) i - 1]); keepLengths (i - 1, i); });
            swap.addItem (tr ("Right"), i + 1 < (int) state.strip.blocks.size(), false, [this, i] { std::swap (state.strip.blocks[(std::size_t) i], state.strip.blocks[(std::size_t) i + 1]); keepLengths (i, i + 1); });
            m.addSubMenu (tr ("Swap with"), swap);
        }
        m.addItem (tr ("Delete"), state.strip.blocks.size() > 1, false, [this, i] {
            state.selected = { i };
            deleteSelected();
        });
        return m;
    }

    void keepLengths (int a, int b)
    {
        // a swap moves the chords, not the time grid
        std::swap (state.strip.blocks[(std::size_t) a].length, state.strip.blocks[(std::size_t) b].length);
        edited();
    }

    void typeChordName (int i)
    {
        auto* w = new juce::AlertWindow (tr ("Type in chord name..."), tr ("A chord name (C, Am7, F#m add9) or a Roman numeral (vi, IV)."),
                                         juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", lynx::utf8text::toJuce (chordstrip::blockName (state.strip, state.strip.blocks[(std::size_t) i], state.relativeNames)));
        w->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<ChordStripView> (this), w, i] (int result) {
            if (safe != nullptr && result == 1 && i < (int) safe->state.strip.blocks.size())
                if (const auto parsed = chordstrip::parseText (w->getTextEditorContents ("name").toStdString(), safe->state.strip.tonic, safe->state.strip.minor);
                    parsed && ! parsed->empty())
                {
                    safe->state.strip.blocks[(std::size_t) i].chord = parsed->front();
                    safe->edited();
                }
        }), true);
    }

public:
    std::function<void (bool)> onLearnToggled; // the menu's Learn from MIDI input (the dialog's tick box follows)
    std::function<void (const juce::String&)> onMessage; // a note for the dialog's info line
    std::function<void (int)> onSnapExisting;  // Snap existing notes for one block

    // --- preview -------------------------------------------------------------------------------------
    // `inTime` (round 190zk-C, FL's Play): each chord sounds for its own length at the song's tempo; otherwise each for
    // about 0.6 s (the chord menu's Preview / Preview from this chord, Space)
    void preview (std::vector<chordstrip::Block> blocks, bool inTime = false)
    {
        releasePreview();
        previewQueue = std::move (blocks);
        playInTime = inTime;
        playing = inTime && ! previewQueue.empty();
        playNextPreview();
    }
    void previewFrom (int i, bool inTime = false)
    {
        std::vector<chordstrip::Block> list (state.strip.blocks.begin() + juce::jlimit (0, (int) state.strip.blocks.size(), i), state.strip.blocks.end());
        preview (std::move (list), inTime);
    }

private:
    // the timer ticks (30 per second) a block sounds for when the progression plays in time (its gap first)
    int ticksFor (std::int64_t ticks) const
    {
        const auto bpm = juce::jmax (10.0, engine.getSong().bpm);
        return juce::jmax (1, juce::roundToInt ((double) ticks / (double) ppq * 60.0 / bpm * 30.0));
    }

    void keysOn (const chordstrip::Block& b, std::vector<int>& into)
    {
        auto keys = b.main ? chordstrip::renderMain (state.strip, b, state.octave) : std::vector<int> {};
        if (b.bass && (bassOn == nullptr || bassOn()))
            keys.insert (keys.begin(), chordstrip::renderBass (state.strip, b, state.octave));
        for (auto k : keys)
            if (k >= 0 && k <= 127)
            {
                engine.sendLiveNote (channel, k, 0.78f, true);
                into.push_back (k);
            }
    }

    void playNextPreview()
    {
        releasePreview (false);
        if (previewQueue.empty())
        {
            if (playing)
            {
                playing = false;
                repaint();
            }
            updateTimer();
            return;
        }
        const auto b = previewQueue.front();
        if (playInTime && b.gap > 0 && ! gapDone) // (a gap before the chord: silence first)
        {
            gapDone = true;
            previewTicksLeft = ticksFor (b.gap);
            updateTimer();
            return;
        }
        gapDone = false;
        previewQueue.erase (previewQueue.begin());
        keysOn (b, sounding);
        previewTicksLeft = playInTime ? ticksFor (b.length) : 18; // (about 0.6 s at 30 Hz per chord)
        updateTimer();
    }

    void releasePreview (bool clearQueue = true)
    {
        for (auto k : sounding)
            engine.sendLiveNote (channel, k, 0.0f, false);
        sounding.clear();
        if (clearQueue)
        {
            previewQueue.clear();
            gapDone = false;
            if (playing)
            {
                playing = false;
                repaint();
            }
        }
    }

    // One note preview: the block of the lowest held key from C5, sounding while it is held
    void oneNoteFollow (const std::vector<int>& held)
    {
        int want = -1;
        for (auto k : held)
            if (k >= 60 && k - 60 < (int) state.strip.blocks.size())
            {
                want = k - 60;
                break;
            }
        if (want == oneNoteBlock)
            return;
        releaseOneNote();
        oneNoteBlock = want;
        if (want >= 0)
            keysOn (state.strip.blocks[(std::size_t) want], oneNoteSounding);
    }
    void releaseOneNote()
    {
        for (auto k : oneNoteSounding)
            engine.sendLiveNote (channel, k, 0.0f, false);
        oneNoteSounding.clear();
        oneNoteBlock = -1;
    }

    void updateTimer()
    {
        const auto need = state.learning || state.oneNotePreview || ! sounding.empty() || ! previewQueue.empty() || previewTicksLeft > 0;
        if (need && ! isTimerRunning())
            startTimerHz (30);
        else if (! need && isTimerRunning())
            stopTimer();
    }

public:
    // Learn from MIDI input (FL's learn_chord, core/ChordStrip.h learnBlock): the chord held at its fullest, once every
    // key is up, replaces the one selected block; the selection moves on only with "Auto learn next chord".
    bool learn (const std::vector<int>& keys)
    {
        if (state.selected.size() != 1)
            return false;
        const auto target = *state.selected.begin();
        if (target < 0 || target >= (int) state.strip.blocks.size())
            return false;
        const auto learned = chordstrip::learnBlock (state.strip, state.strip.blocks[(std::size_t) target], keys, state.octave);
        if (! learned)
            return false;
        state.strip.blocks[(std::size_t) target] = *learned;
        if (state.autoLearnNext && target + 1 < (int) state.strip.blocks.size())
            state.selected = { target + 1 };
        edited();
        return true;
    }

private:
    void timerCallback() override
    {
        if (! sounding.empty() || ! previewQueue.empty() || previewTicksLeft > 0)
            if (--previewTicksLeft <= 0)
            {
                previewTicksLeft = 0;
                playNextPreview();
            }

        if (state.oneNotePreview) // (round 190zk-C)
        {
            auto held = engine.heldInputKeys();
            std::sort (held.begin(), held.end());
            oneNoteFollow (held);
        }
        if (state.learning)
        {
            const auto held = engine.heldInputKeys();
            if (! held.empty())
            {
                learnHeld = true;
                if (held.size() >= learnPeak.size())
                    learnPeak = held;
            }
            else if (learnHeld)
            {
                learnHeld = false;
                learn (learnPeak);
                learnPeak.clear();
            }
        }
        updateTimer();
    }

    AudioEngine& engine;
    ChordToolState& state;
    int channel = 0;
    Part hovered = Part::none;
    int hoveredIndex = -1;
    int altBlock = -1;
    std::vector<chordstrip::Chord> alternativesList;
    std::vector<chordstrip::Block> previewQueue;
    std::vector<int> sounding;
    int previewTicksLeft = 0;
    std::vector<int> learnPeak;
    bool learnHeld = false;
    // round 190zk-C
    bool playing = false, playInTime = false, gapDone = false;
    int oneNoteBlock = -1;
    std::vector<int> oneNoteSounding;
    int dragBlock = -1, dragEdge = 0, dragFrom = 0;
    bool dragMoved = false;
    std::int64_t dragTotal = 0;
    chordstrip::Strip dragOrigin;
};
} // namespace lynx
