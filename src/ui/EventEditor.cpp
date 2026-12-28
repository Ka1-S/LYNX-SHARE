#include "core/ModifierMap.h"
#include "core/SafeLimits.h" // (round 190zc-W: saferead::isDamaged)
#include "core/FlSettings.h" // (round 190zc-W: Relocate events / Auto smoothing)
#include "engine/SafeText.h"
#include "ui/FlMods.h"
#include "core/EditorGestures.h" // (issue #290, round 190sv: gesture::pinchZoomFactor)
#include "engine/SafeWrite.h"
#include "ui/EventEditor.h"
#include "ui/DragSongWatch.h"
#include "core/MidiControls.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>

#include "core/EventEdit.h"
#include "core/MeterGrid.h"
#include "core/MidiImport.h"
#include "engine/FlStudio.h"
#include "engine/MidiFileIo.h"
#include "core/PianoRollTools.h"
#include "ui/FileChoosers.h"
#include "ui/AutomationUi.h"
#include "ui/Dialogs.h"
#include "ui/MidiClipboard.h"
#include "ui/MotionOverlay.h"
#include "ui/FrameTicker.h"
#include "core/EditorFeel.h" // round 190qe (R1)
#include "core/LayoutStyle.h"
#include "ui/I18n.h"
#include "ui/KeyText.h" // (round 190yv, C-eventEditor 20675c)
#include "ui/HowTo.h" // (round 190zp-a)
#include "ui/MenuKey.h" // (round 190yv, K-a11yKeyboard 4d044a)
#include "ui/ShortcutManager.h" // (round 190yv: chordFromKeyPress)
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

namespace lynx
{
namespace
{
bool sameTarget (const AutomationTarget& a, const AutomationTarget& b) noexcept
{
    return a == b;
}

// Round 190zc-W (C-eventEditor 2a7f23): the Edit menu's clipboard (events, ticks from the copied range's start), shared by
// every Event editor window as FL's is
std::vector<PatternEvent>& eventClipboard()
{
    static std::vector<PatternEvent> clip;
    return clip;
}

// Round 190zc-W (C-eventEditor cf5a99, UX-eventEditor-D03): a MIDI file the editor could not import: the file, the cause in
// the user's language and what to do, in one box titled with the command (was "MIDI" and the parser's English text)
juce::String midiProblem (const juce::String& name, const juce::String& cause)
{
    const auto why = cause.contains ("not a valid MIDI file") ? tr ("it is not a standard MIDI file")
                     : cause.contains ("has no notes")        ? tr ("it holds no notes or controllers")
                     : saferead::isDamaged (cause.toStdString()) ? tr ("the file is damaged")
                                                                 : cause;
    return tr ("{0} could not be imported: {1}.", { name, why }) + "\n" + tr ("Choose another .mid file, or export the MIDI again from the program that made it.");
}

bool bipolarTarget (const AutomationTarget& t) noexcept
{
    return t.kind == AutomationTargetKind::channelPan || t.kind == AutomationTargetKind::mixerPan
        || (t.kind == AutomationTargetKind::channelAdjust && t.param != leveladjust::volume) // (Levels adjustment offsets, round 190dz)
        || ((t.kind == AutomationTargetKind::channelParam || t.kind == AutomationTargetKind::effectParam) && midictl::isPitchBend (t.param));
}

class EventEditor final : public juce::Component,
                          private juce::ChangeListener,
                          private juce::ScrollBar::Listener,
                          private juce::Timer
{
public:
    EventEditor (AudioEngine& e, const AutomationTarget& t)
        : engine (e), target (t)
    {
        engine.addChangeListener (this);

        title.setFont (theme::font (theme::type::title, true));
        addAndMakeVisible (title);
        addAndMakeVisible (targetBox);
        targetBox.onChange = [this] {
            const auto i = targetBox.getSelectedItemIndex();
            if (i >= 0 && i < (int) targets.size())
            {
                target = targets[(std::size_t) i];
                selectionStart = selectionEnd = -1;
                targetChanged();
                repaint();
            }
        };

        const std::pair<juce::TextButton*, const char*> tools[] = { { &drawButton, TR_NOOP ("Draw") }, { &lineButton, TR_NOOP ("Line") },
                                                                    { &selectButton, TR_NOOP ("Select") } };
        for (const auto& [b, name] : tools)
        {
            b->setButtonText (tr (name));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (8301);
            b->setColour (juce::TextButton::buttonOnColourId, theme::colour::accent);
            addAndMakeVisible (*b);
        }

        drawButton.setToggleState (true, juce::dontSendNotification);
        drawButton.setTooltip (tr ("Draw: drag to set the values; right-drag erases"));
        lineButton.setTooltip (tr ("Line: drag a straight ramp"));
        selectButton.setTooltip (tr ("Select: drag a time range for the tools below"));

        gridLabel.setText (tr ("Snap"), juce::dontSendNotification);
        addAndMakeVisible (gridLabel);
        gridBox.addItemList ({ tr ("1/2 step"), tr ("1 step"), tr ("1/2 beat"), tr ("1 beat"), tr ("1 bar") }, 1);
        gridBox.setSelectedItemIndex (1, juce::dontSendNotification);
        gridBox.onChange = [this] { repaint(); };
        addAndMakeVisible (gridBox);

        // selection tools
        for (auto* l : { &scaleLabel, &offsetLabel, &randomLabel, &lfoLabel })
        {
            l->setFont (theme::font (theme::type::small));
            l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            addAndMakeVisible (*l);
        }
        scaleLabel.setText (tr ("Scale"), juce::dontSendNotification);
        offsetLabel.setText (tr ("Offset"), juce::dontSendNotification);
        randomLabel.setText (tr ("Randomize"), juce::dontSendNotification);
        lfoLabel.setText ("LFO", juce::dontSendNotification);

        setupSlider (scaleSlider, 0.0, 2.0, 1.0, [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; });
        setupSlider (offsetSlider, -1.0, 1.0, 0.0, [] (double v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0)) + "%"; });
        setupSlider (amountSlider, 0.0, 0.5, 0.1, [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; });

        scaleSlider.onValueChange = offsetSlider.onValueChange = [this] {
            // (round 196n, PR #427: a slider's drag gives the audio at most one snapshot every 30 ms; its release commits)
            std::optional<AudioEngine::DragEdits> dragEdits;
            if (scaleSlider.isMouseButtonDown() || offsetSlider.isMouseButtonDown())
                dragEdits.emplace (engine);
            previewScale();
        };
        scaleSlider.onDragStart = offsetSlider.onDragStart = [this] { beginGesture(); };
        scaleSlider.onDragEnd = offsetSlider.onDragEnd = [this] {
            const juce::ScopeGuard dragEnds { [this] { engine.endDragEdits(); } }; // (round 196n: commitGesture publishes; nothing left waiting)
            commitGesture();
            const juce::ScopedValueSetter<bool> quiet (resettingSliders, true);
            scaleSlider.setValue (1.0, juce::dontSendNotification);
            offsetSlider.setValue (0.0, juce::dontSendNotification);
        };

        randomButton.setButtonText (tr ("Apply"));
        randomButton.onClick = [this] {
            ++seed;
            edit ([this] (PatternEvents& lane, std::int64_t from, std::int64_t to) {
                eventedit::randomize (lane, from, to, (float) amountSlider.getValue(), seed);
            });
        };
        addAndMakeVisible (randomButton);

        shapeBox.addItemList ({ tr ("Sine"), tr ("Triangle"), tr ("Square") }, 1);
        shapeBox.setSelectedItemIndex (0, juce::dontSendNotification);
        addAndMakeVisible (shapeBox);
        periodBox.addItemList ({ tr ("1 beat"), tr ("2 beats"), tr ("1 bar"), tr ("2 bars"), tr ("4 bars") }, 1);
        periodBox.setSelectedItemIndex (2, juce::dontSendNotification);
        addAndMakeVisible (periodBox);
        lfoButton.setButtonText (tr ("Apply"));
        lfoButton.onClick = [this] { applyLfo(); };
        addAndMakeVisible (lfoButton);

        clearButton.setButtonText (tr ("Clear"));
        clearButton.setTooltip (tr ("Remove the events of the selection (or of the whole pattern)"));
        clearButton.onClick = [this] {
            edit ([] (PatternEvents& lane, std::int64_t from, std::int64_t to) { eventedit::erase (lane, from, to); });
        };
        addAndMakeVisible (clearButton);

        // FL's "Convert to automation" (round 165l): the lane becomes an automation clip in the Playlist
        toAutoButton.setButtonText (tr ("To automation..."));
        toAutoButton.setTooltip (tr ("Turn these events into an automation clip (the events are removed from the pattern)"));
        toAutoButton.onClick = [this] { showConvertToAutomation(); };
        addAndMakeVisible (toAutoButton);

        // FL's event editor File menu: Open automation / Save automation as (issue #86, seen in FL 2026): an event .fsc of the shown target
        fileButton.setButtonText (tr ("File"));
        fileButton.setTooltip (tr ("Open or save the events of this control as a .fsc file"));
        fileButton.onClick = [this] { showFileMenu(); };
        addAndMakeVisible (fileButton);
        // round 190zc-W (C-eventEditor 2a7f23): FL's Edit menu (Cut / Copy / Paste / Delete, Select all, Insert / Delete space)
        // and FL's two switches Relocate events and Auto smoothing (REA_rodada190zcW.md)
        editButton.setButtonText (tr ("Edit"));
        editButton.setTooltip (tr ("Cut, copy, paste or delete events; Relocate events and Auto smoothing"));
        editButton.onClick = [this] { showEditMenu(); };
        addAndMakeVisible (editButton);

        valueBar.addListener (this);
        addChildComponent (valueBar);
        rebuildTargets();
        setSize (980, 400);
        targetChanged();
        setWantsKeyboardFocus (true);
        ui::menukey::refuseSyntheticClick (*this); // round 190yv (a11yKeyboard 4d044a): a right-click draws / erases events here
        gpuPlayhead.onHidden = [this] { repaint(); }; // (round 190ip: the overlay hid itself: the line is painted again)
        startTimerHz (30);
    }

    ~EventEditor() override { engine.removeChangeListener (this); }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg2);

        const auto& song = engine.getSong();
        const auto& pattern = currentPattern();
        const auto area = plotArea();
        const auto length = patternLength();

        g.setColour (colour::bg0);
        g.fillRect (area.withTop (area.getY() - rulerHeight));

        // beyond the pattern's end
        const auto endX = (int) tickToX ((double) length);
        if (endX < area.getRight())
        {
            g.setColour (colour::bg2.withAlpha (0.75f));
            g.fillRect (area.withLeft (juce::jmax (area.getX(), endX)));
        }

        // grid: steps, beats, bars (with numbers on the ruler)
        const auto lastTick = (std::int64_t) xToTick (area.getRight());
        // (issue #504, round 193d: the beats and bars of the pattern's own time signatures, else the project's)
        const auto stepOf = [this] (const metergrid::Section& s) { return ticksPerStep * pixelsPerTick < 5.0 ? s.beat() : (std::int64_t) ticksPerStep; };
        metergrid::forEachLine (pattern.markers, song.meter(), (std::int64_t) std::floor (scroll), lastTick, stepOf, [&] (std::int64_t tick, int level) {
            const auto x = (float) tickToX ((double) tick);
            const auto isBar = level == 0, isBeat = level == 1;

            g.setColour (isBar ? colour::gridBar : isBeat ? colour::gridBeat : colour::gridStep);
            g.drawVerticalLine ((int) x, (float) area.getY(), (float) area.getBottom());

            if (isBar)
            {
                g.setColour (colour::textSecondary);
                g.setFont (font (type::caption));
                g.drawText (juce::String (metergrid::barAt (pattern.markers, song.meter(), tick).number), (int) x + 3, area.getY() - rulerHeight, 40, rulerHeight, juce::Justification::centredLeft);
            }
        });

        // (a zoomed lane has values above its top: nothing of them may reach the toolbar)
        g.saveState();
        g.reduceClipRegion (area);

        for (auto v : { 0.25f, 0.5f, 0.75f })
        {
            g.setColour (colour::gridStep.brighter (v == 0.5f && bipolarTarget (target) ? 0.4f : 0.15f));
            g.drawHorizontalLine ((int) valueToY (v), (float) area.getX(), (float) area.getRight());
        }

        // the channel's notes, faint, along the bottom (where the events will play)
        if (target.kind == AutomationTargetKind::channelVolume || target.kind == AutomationTargetKind::channelPan
            || target.kind == AutomationTargetKind::channelParam || target.kind == AutomationTargetKind::channelAdjust)
        {
            g.setColour (colour::noteHard.withAlpha (0.35f));
            for (const auto& n : pattern.notes)
                if (n.channel == target.index)
                {
                    const auto x0 = (float) tickToX ((double) n.start), x1 = (float) tickToX ((double) (n.start + n.length));
                    if (x1 >= (float) area.getX() && x0 <= (float) area.getRight())
                        g.fillRect (juce::Rectangle<float> (x0, (float) area.getBottom() - 5.0f, juce::jmax (2.0f, x1 - x0 - 1.0f), 4.0f));
                }
        }

        // selection
        if (selectionEnd > selectionStart)
        {
            const auto x0 = (float) tickToX ((double) selectionStart), x1 = (float) tickToX ((double) selectionEnd);
            g.setColour (colour::selectionFill);
            g.fillRect (juce::Rectangle<float> (x0, (float) area.getY(), x1 - x0, (float) area.getHeight()));
            g.setColour (colour::selection);
            g.drawVerticalLine ((int) x0, (float) area.getY(), (float) area.getBottom());
            g.drawVerticalLine ((int) x1, (float) area.getY(), (float) area.getBottom());
        }

        // the events: a bar per event, held until the next one
        const auto* lane = eventedit::findLane (pattern, target);
        const auto base = bipolarTarget (target) ? valueToY (0.5f) : (float) area.getBottom();

        if (lane != nullptr && ! lane->events.empty())
        {
            const auto& ev = lane->events;
            for (std::size_t i = 0; i < ev.size(); ++i)
            {
                // the last value holds to the pattern's end; a Tempo event's to the visible edge, as in FL (seen in two projects)
                const auto holdTo = target.kind == AutomationTargetKind::tempo ? juce::jmax (length, (std::int64_t) std::ceil (xToTick (area.getRight()))) : length;
                const auto end = i + 1 < ev.size() ? ev[i + 1].tick : juce::jmax (holdTo, ev[i].tick + gridTicks());
                const auto x0 = (float) tickToX ((double) ev[i].tick) + 1.0f, x1 = (float) tickToX ((double) end) - 1.0f;

                if (x1 < (float) area.getX() || x0 > (float) area.getRight())
                    continue;

                const auto y = valueToY (ev[i].value);
                const auto top = juce::jmin (y, base), bottom = juce::jmax (y, base);
                g.setColour (colour::automation.withAlpha (0.28f));
                g.fillRect (juce::Rectangle<float> (x0, top, juce::jmax (1.0f, x1 - x0), juce::jmax (1.0f, bottom - top)));
                g.setColour (colour::automation);
                g.fillRect (juce::Rectangle<float> (x0, y - 1.0f, juce::jmax (2.0f, x1 - x0), 2.5f));
            }
        }
        else
        {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::body));
            g.drawText (tr ("No events yet for {0}. Draw to add them; they play with the pattern.", { describeAutomationTarget (engine, target) }),
                        area.reduced (20), juce::Justification::centred);
        }

        // line tool preview
        if (lineFrom)
        {
            g.setColour (colour::textPrimary.withAlpha (0.8f));
            g.drawLine ((float) tickToX ((double) lineFrom->first), valueToY (lineFrom->second), (float) lineTo.x, (float) lineTo.y, 1.5f);
        }

        g.restoreState();

        // playback position
        if (playhead >= 0.0 && ! gpuPlayhead.isShowing()) // (round 190ip: the GPU moves it while playing)
            paintPlayheadAt (g, (float) tickToX (playhead));

        // value read-out under the mouse
        if (hoverValue >= 0.0f)
        {
            g.setColour (colour::textPrimary);
            g.setFont (font (type::small));
            g.drawText (target.kind == AutomationTargetKind::tempo ? juce::String (tempoFromValue (hoverValue), 3) + " BPM" // (issue #86: as FL's hint)
                                                                : juce::String (juce::roundToInt (hoverValue * 100.0f)) + "%",
                        area.getRight() - 90, area.getY() + 4, 84, 16,
                        juce::Justification::centredRight);
        }

        if (endX >= area.getX() && endX < area.getRight())
        {
            g.setColour (colour::textDisabled);
            g.drawVerticalLine (endX, (float) area.getY() - rulerHeight, (float) area.getBottom());
        }

        g.setColour (colour::border);
        g.drawRect (area.withTop (area.getY() - rulerHeight));
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        auto top = r.removeFromTop (30);
        // round 165o: buttons and labels as wide as their (translated) text needs; the title and sliders give way
        int modeWidth[3], i = 0;
        for (auto* b : { &drawButton, &lineButton, &selectButton })
            modeWidth[i++] = theme::buttonWidth (*b, 64, 120);
        const auto clearWidth = theme::buttonWidth (clearButton, 70, 120);
        const auto toAutoWidth = theme::buttonWidth (toAutoButton, 120, 180); // (round 165l)
        const auto fileWidth = theme::buttonWidth (fileButton, 60, 110);      // (issue #86)
        const auto editWidth = theme::buttonWidth (editButton, 60, 110);      // (round 190zc-W)
        const auto gridWidth = theme::labelColumnWidth ({ &gridLabel }, 40, 110);
        const auto fixedTop = 240 + 12 + modeWidth[0] + modeWidth[1] + modeWidth[2] + 12 + gridWidth + 110 + clearWidth + 4 + toAutoWidth + 4 + fileWidth + 4 + editWidth;
        auto titleWidth = juce::jlimit (120, 230, top.getWidth() - fixedTop), boxWidth = 240;
        // a title longer than its room ("Événements - Pattern 1") takes up to 80 px from the target box
        const auto titleNeeds = juce::jmin (230, theme::labelColumnWidth ({ &title }, 0, 400));
        if (titleNeeds > titleWidth)
        {
            const auto taken = juce::jmin (80, titleNeeds - titleWidth);
            titleWidth += taken;
            boxWidth -= taken;
        }
        // the target box gives way down to 150 px; below that the toolbar wraps, so nothing becomes unreachable (issue #86)
        boxWidth = juce::jmax (150, boxWidth - juce::jmax (0, titleWidth + boxWidth + fixedTop - 240 - top.getWidth()));
        const auto modesWidth = modeWidth[0] + modeWidth[1] + modeWidth[2];
        const auto rightWidth = fileWidth + 4 + editWidth + 4 + toAutoWidth + 4 + clearWidth;
        const auto roomFor = [&r, &top] (int width) {
            if (width > top.getWidth())
                top = r.removeFromTop (30);
        };
        title.setBounds (top.removeFromLeft (titleWidth));
        targetBox.setBounds (top.removeFromLeft (boxWidth).reduced (0, 2));
        roomFor (12 + modesWidth);
        top.removeFromLeft (12);
        i = 0;
        for (auto* b : { &drawButton, &lineButton, &selectButton })
            b->setBounds (top.removeFromLeft (modeWidth[i++]).reduced (1, 2));
        roomFor (12 + gridWidth + 110);
        top.removeFromLeft (12);
        gridLabel.setBounds (top.removeFromLeft (gridWidth));
        gridBox.setBounds (top.removeFromLeft (110).reduced (0, 2));
        roomFor (rightWidth);
        clearButton.setBounds (top.removeFromRight (clearWidth).reduced (0, 2));
        top.removeFromRight (4);
        toAutoButton.setBounds (top.removeFromRight (toAutoWidth).reduced (0, 2));
        top.removeFromRight (4);
        editButton.setBounds (top.removeFromRight (editWidth).reduced (0, 2)); // (File | Edit, FL's order)
        top.removeFromRight (4);
        fileButton.setBounds (top.removeFromRight (fileWidth).reduced (0, 2));

        auto tools = r.removeFromBottom (32);
        r.removeFromBottom (6);
        canvas = r.withTrimmedTop (4);
        if (valueBar.isVisible())
        {
            auto bar = canvas.removeFromRight (14);
            valueBar.setBounds (bar.withTrimmedTop (rulerHeight));
        }

        const auto scaleW = theme::labelColumnWidth ({ &scaleLabel }, 42, 120), offsetW = theme::labelColumnWidth ({ &offsetLabel }, 44, 120),
                   randomW = theme::labelColumnWidth ({ &randomLabel }, 66, 140), lfoW = theme::labelColumnWidth ({ &lfoLabel }, 28, 80);
        const auto randomButtonW = theme::buttonWidth (randomButton, 52, 106) + 4, lfoButtonW = theme::buttonWidth (lfoButton, 52, 106) + 4;
        const auto grown = (scaleW - 42) + (offsetW - 44) + (randomW - 66) + (lfoW - 28) + (randomButtonW - 56) + (lfoButtonW - 56);
        const auto spare = tools.getWidth() - 874; // the widths below at their minimum (was 834: 40 px short)
        // the three sliders give the room back first, then the LFO boxes (round 165o: German / Russian captions)
        const auto overflow = juce::jmax (0, grown - spare);
        const auto shrink = juce::jmin (70, overflow / 3);
        const auto boxShrink = juce::jmin (16, juce::jmax (0, overflow - 3 * shrink) / 2);
        scaleLabel.setBounds (tools.removeFromLeft (scaleW));
        scaleSlider.setBounds (tools.removeFromLeft (140 - shrink).reduced (0, 4));
        tools.removeFromLeft (8);
        offsetLabel.setBounds (tools.removeFromLeft (offsetW));
        offsetSlider.setBounds (tools.removeFromLeft (140 - shrink).reduced (0, 4));
        tools.removeFromLeft (12);
        randomLabel.setBounds (tools.removeFromLeft (randomW));
        amountSlider.setBounds (tools.removeFromLeft (juce::jmax (50, 110 - shrink)).reduced (0, 4));
        randomButton.setBounds (tools.removeFromLeft (randomButtonW).reduced (2, 3));
        tools.removeFromLeft (10);
        lfoLabel.setBounds (tools.removeFromLeft (lfoW));
        shapeBox.setBounds (tools.removeFromLeft (84 - boxShrink).reduced (1, 3));
        periodBox.setBounds (tools.removeFromLeft (78 - boxShrink).reduced (1, 3));
        lfoButton.setBounds (tools.removeFromLeft (lfoButtonW).reduced (2, 3));

        if (! fitted && plotArea().getWidth() > 50) // the whole pattern, with a little room after it
        {
            fitted = true;
            pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, 80.0 / ticksPerStep, (plotArea().getWidth() - 8) / (patternLength() * 1.15));
        }
    }

    // --- mouse ---------------------------------------------------------------------------------

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! plotArea().contains (e.getPosition()))
            return;

        grabKeyboardFocus();
        const auto tick = snap (xToTick (e.x));

        if (selectButton.getToggleState())
        {
            selectionAnchor = tick;
            selectionStart = selectionEnd = -1;
            repaint();
            return;
        }

        beginGesture();
        dragWatch.arm (engine); // (round 190rw: a song change from now on that isn't this stroke's ends it)

        if (lineButton.getToggleState() && ! e.mods.isRightButtonDown())
        {
            lineFrom = std::make_pair (tick, yToValue (e.y));
            lineTo = e.getPosition();
            return;
        }

        lastDraw = std::make_pair (tick, yToValue (e.y));
        drawnFrom = drawnTo = e.mods.isRightButtonDown() ? -1 : tick; // (an erasing stroke is not smoothed)
        drawCells (tick, yToValue (e.y), tick, yToValue (e.y), e.mods.isRightButtonDown());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const AudioEngine::DragEdits dragEdits (engine); // (round 196n, PR #427: at most one snapshot every 30 ms; edge-scroll frames come here too)
        if (strokeLostItsSong())
            return;
        // round 190qe (D2-PL1): a stroke, a line or a selection past the plot's left or right edge scrolls it (FL's event
        // editor window, measured in round 190qc: the same law as the Playlist's); the point stays at the edge meanwhile
        if (e.mods.isAnyMouseButtonDown() && (lastDraw || lineFrom || (selectButton.getToggleState() && selectionAnchor >= 0)))
        {
            edgeDragEvent.emplace (e);
            edgeFrames.wake();
        }
        const auto tick = snap (xToTick (juce::jlimit (plotArea().getX(), plotArea().getRight() - 1, e.x)));
        hoverValue = yToValue (e.y);

        if (selectButton.getToggleState() && selectionAnchor >= 0)
        {
            selectionStart = juce::jmin (selectionAnchor, tick);
            selectionEnd = juce::jmax (selectionAnchor, tick) + gridTicks();
            repaint();
            return;
        }

        if (lineFrom)
        {
            lineTo = e.getPosition();
            repaint();
            return;
        }

        if (lastDraw)
        {
            drawCells (lastDraw->first, lastDraw->second, tick, yToValue (e.y), e.mods.isRightButtonDown());
            lastDraw = std::make_pair (tick, yToValue (e.y));
            if (drawnFrom >= 0)
                drawnFrom = juce::jmin (drawnFrom, tick), drawnTo = juce::jmax (drawnTo, tick);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const juce::ScopeGuard dragEnds { [this] { engine.endDragEdits(); } }; // (round 196n, PR #427: the audio has the last move)
        edgeScroller.stop(); // (round 190qe: the release ends the edge scroll)
        edgeDragEvent.reset();
        if (selectButton.getToggleState())
        {
            if (selectionEnd <= selectionStart) // a click clears the selection
                selectionStart = selectionEnd = -1;
            selectionAnchor = -1;
            repaint();
            return;
        }

        if (strokeLostItsSong())
            return;
        dragWatch.disarm();

        if (lineFrom)
        {
            const auto from = *lineFrom;
            const auto to = std::make_pair (snap (xToTick (e.x)), yToValue (e.y));
            lineFrom.reset();
            const auto step = gridTicks();
            previewGesture ([&] (PatternEvents& lane) {
                if (to.first >= from.first)
                    eventedit::line (lane, from.first, to.first + step, from.second, to.second, step);
                else
                    eventedit::line (lane, to.first, from.first + step, to.second, from.second, step);
            });
        }

        // round 190zc-W (C-eventEditor 2a7f23): FL's "Auto smoothing": on the release the drawn events become a smooth curve
        // through them (the same undo step as the stroke)
        if (lastDraw && drawnFrom >= 0 && drawnTo > drawnFrom && flsettings::options().eventAutoSmooth.load())
        {
            const auto from = drawnFrom, to = drawnTo + gridTicks(), step = gridTicks();
            previewGesture ([&] (PatternEvents& lane) { eventedit::autoSmooth (lane, from, to, step); });
        }
        drawnFrom = drawnTo = -1;
        lastDraw.reset();
        commitGesture();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto inside = plotArea().contains (e.getPosition());
        hoverValue = inside ? yToValue (e.y) : -1.0f;
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hoverValue = -1.0f;
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (flmods::ctrl (e.mods))
        {
            const auto at = xToTick (e.x);
            pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, 80.0 / ticksPerStep, pixelsPerTick * (w.deltaY > 0 ? 1.2 : 1.0 / 1.2));
            scroll = juce::jmax (0.0, at - (e.x - plotArea().getX()) / pixelsPerTick);
        }
        else
            scroll = juce::jmax (0.0, scroll - (w.deltaY + w.deltaX) * 400.0 / (pixelsPerTick * ticksPerStep) * ticksPerStep / 16.0);

        repaint();
    }

    // issue #290 (round 190sv): a touchpad pinch zooms as Ctrl+wheel does, around the pointer
    void mouseMagnify (const juce::MouseEvent& e, float scale) override
    {
        const auto at = xToTick (e.x);
        pixelsPerTick = juce::jlimit (2.0 / ticksPerStep, 80.0 / ticksPerStep, pixelsPerTick * gesture::pinchZoomFactor (scale));
        scroll = juce::jmax (0.0, at - (e.x - plotArea().getX()) / pixelsPerTick);
        repaint();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        // round 190zc-W (C-eventEditor 2a7f23): FL's Edit menu keys (the Piano roll's key-map actions, as the menu shows them)
        if (target.kind != AutomationTargetKind::none)
        {
            if (isActionKey (key, "pianoRoll.insertSpace")) return editCommand (EditCommand::insertSpace), true;
            if (isActionKey (key, "pianoRoll.deleteSpace")) return editCommand (EditCommand::deleteSpace), true;
            if (isActionKey (key, "pianoRoll.cut")) return editCommand (EditCommand::cut), true;
            if (isActionKey (key, "pianoRoll.copy")) return editCommand (EditCommand::copy), true;
            if (isActionKey (key, "pianoRoll.paste")) return editCommand (EditCommand::paste), true;
        }
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        {
            editCommand (EditCommand::remove); // (Relocate events on: the later events close the gap, as in FL)
            return true;
        }

        // round 190yv (C-eventEditor 20675c): the Piano roll's key-map actions (File › Import MIDI file / Paste from MIDI
        // clipboard), so a remapped key works here as the File menu shows it
        if (target.kind != AutomationTargetKind::none && isActionKey (key, "pianoRoll.importMidi"))
        {
            chooseMidi();
            return true;
        }

        if (target.kind != AutomationTargetKind::none && midiclipboard::hasMidi() && isActionKey (key, "pianoRoll.pasteMidiClipboard"))
        {
            pasteMidi();
            return true;
        }

        if (key == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0))
        {
            selectionStart = 0;
            selectionEnd = patternLength();
            repaint();
            return true;
        }

        return false;
    }

private:
    static constexpr int rulerHeight = 18;

    // round 190yv (C-eventEditor 20675c): an action's key for a menu row ("\tCtrl+M"; "" when it has none here) and whether
    // `key` is one of its keys (none when the platform keeps it, as the menu shows)
    static juce::String keyColumn (const char* actionId)
    {
        const auto text = ui::keytext::action (actionId);
        return text.isEmpty() ? juce::String() : "\t" + text;
    }
    static bool isActionKey (const juce::KeyPress& key, const char* actionId)
    {
        if (ui::keytext::action (actionId).isEmpty())
            return false;
        const auto chord = chordFromKeyPress (key);
        for (const auto& c : ui::keytext::map().chordsFor (actionId))
            if (c == chord)
                return true;
        return false;
    }

    // --- model access ---------------------------------------------------------------------------

    // (round 190ea: safe on a song without patterns too, Song::activePattern)
    const Pattern& currentPattern() const
    {
        return engine.getSong().activePattern();
    }

    static Pattern& currentPattern (Song& s)
    {
        return s.activePattern();
    }

    std::int64_t patternLength() const
    {
        return juce::jmax<std::int64_t> (ticksPerStep, currentPattern().effectiveLength (engine.getSong().meter()));
    }

    std::int64_t gridTicks (double at = 0.0) const // (under the time signature there: issue #504)
    {
        const auto s = metergrid::sectionAt (engine.getSong(), currentPattern(), (std::int64_t) at);
        const std::int64_t steps[] = { ticksPerStep / 2, ticksPerStep, juce::jmax<std::int64_t> (1, s.beat() / 2), s.beat(), s.bar() };
        return steps[juce::jlimit (0, 4, gridBox.getSelectedItemIndex())];
    }

    std::int64_t snap (double tick) const
    {
        tick = juce::jmax (0.0, tick);
        return metergrid::lineBefore (metergrid::sectionAt (engine.getSong(), currentPattern(), (std::int64_t) tick), tick, gridTicks (tick));
    }

    void rebuildTargets()
    {
        const auto& song = engine.getSong();
        targets.clear();
        const auto add = [this] (const AutomationTarget& t) {
            if (t.kind != AutomationTargetKind::none // (the tempo too: FL's pattern Tempo events, issue #86)
                && std::none_of (targets.begin(), targets.end(), [&] (const AutomationTarget& o) { return sameTarget (o, t); }))
                targets.push_back (t);
        };

        add (target);
        const auto channel = engine.getSelectedChannel();
        if (channel >= 0 && channel < (int) song.channels.size())
        {
            add ({ AutomationTargetKind::channelVolume, channel });
            add ({ AutomationTargetKind::channelPan, channel });
        }
        for (const auto& lane : currentPattern().events)
            if (! lane.events.empty())
                add (lane.target);

        targetBox.clear (juce::dontSendNotification);
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            const auto* lane = eventedit::findLane (currentPattern(), targets[i]);
            const auto marker = lane != nullptr && ! lane->events.empty() ? juce::String (" *") : juce::String();
            targetBox.addItem (describeAutomationTarget (engine, targets[i]) + marker, (int) i + 1);
            if (sameTarget (targets[i], target))
                targetBox.setSelectedItemIndex ((int) i, juce::dontSendNotification);
        }

        updateTitle();
    }

    // FL names the Tempo lane in its title ("Events - Tempo"); LYNX's other lanes keep the pattern's name
    void updateTitle()
    {
        const auto name = target.kind == AutomationTargetKind::tempo ? describeAutomationTarget (engine, target)
                                                                     : lynx::utf8text::toJuce (currentPattern().name);
        const auto newTitle = tr ("Events - {0}", { name });
        if (newTitle != title.getText())
        {
            title.setText (newTitle, juce::dontSendNotification);
            resized(); // the title's width follows its text
        }
    }

    // FL opens the Tempo lane zoomed 7x from its bottom: 10..83.14 BPM, the rest behind a scrollbar (REA_rodada178a §10);
    // the other lanes show their whole range
    void targetChanged()
    {
        const auto zoomed = target.kind == AutomationTargetKind::tempo;
        viewLow = 0.0f;
        viewHigh = zoomed ? 1.0f / 7.0f : 1.0f;
        valueBar.setRangeLimits (0.0, 1.0, juce::dontSendNotification);
        valueBar.setCurrentRange (1.0 - viewHigh, viewHigh - viewLow, juce::dontSendNotification);
        valueBar.setVisible (zoomed);
        updateTitle();
        resized();
    }

    // Round 190qe (core/EditorFeel.h): one frame of the edge scroll; the stroke goes on under the still pointer
    bool edgeFrame (double nowMs)
    {
        if (! edgeDragEvent.has_value() || ! (isMouseButtonDown() || edgescroll::buttonHeldForTests) || ! (lastDraw || lineFrom || (selectButton.getToggleState() && selectionAnchor >= 0)))
        {
            edgeScroller.stop();
            return false;
        }
        if (juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::escapeKey))
            edgeScroller.hold();
        const auto area = plotArea();
        const auto law = layoutstyle::current() == layoutstyle::Style::pattern ? edgescroll::Law::fl : edgescroll::Law::smooth;
        const auto quantum = (double) edgescroll::wholeQuantum (juce::Component::getApproximateScaleFactorForComponent (this));
        const auto at = edgeDragEvent->position;
        const auto step = edgeScroller.update (nowMs, at.x, at.y, area.getX(), area.getY(), area.getRight(), area.getBottom(), true, false, law, quantum);
        if (step.dx != 0.0)
        {
            const auto old = scroll;
            scroll = juce::jmax (0.0, scroll + step.dx / pixelsPerTick);
            if (scroll != old)
            {
                repaint();
                const auto event = *edgeDragEvent;
                mouseDrag (event);
            }
        }
        return step.running;
    }

    void scrollBarMoved (juce::ScrollBar*, double start) override
    {
        const auto span = viewHigh - viewLow;
        viewHigh = (float) (1.0 - start);
        viewLow = viewHigh - span;
        repaint();
    }

    // --- editing --------------------------------------------------------------------------------

    void beginGesture()
    {
        if (! gestureStart)
            gestureStart = currentPattern().events;
    }

    // edits the live pattern (no undo step yet)
    void previewGesture (const std::function<void (PatternEvents&)>& fn)
    {
        const auto t = target;
        engine.editSong ([&] (Song& s) { fn (eventedit::laneFor (currentPattern (s), t)); }, false);
        dragWatch.mark (engine);
        repaint();
    }

    // round 190rw (Q1, ui/DragSongWatch.h): the song was replaced under a held stroke (undo, an Online Session guest,
    // Remote Control...): the stroke ends with no write (its commit would have put the gesture's old events back over it)
    bool strokeLostItsSong()
    {
        if (! dragWatch.foreign (engine))
            return false;
        gestureStart.reset();
        lastDraw.reset();
        lineFrom.reset();
        edgeScroller.stop();
        edgeDragEvent.reset();
        dragWatch.disarm();
        engine.endDragEdits(); // (round 196n, PR #427: what the stroke drew so far is heard)
        repaint();
        return true;
    }

    // replaces the live lane by `fn` applied to the gesture's starting state
    void previewFromStart (const std::function<void (PatternEvents&)>& fn)
    {
        if (! gestureStart)
            return;

        const auto t = target;
        const auto start = *gestureStart;
        engine.editSong ([&] (Song& s) {
            auto& p = currentPattern (s);
            p.events = start;
            fn (eventedit::laneFor (p, t));
        }, false);
        dragWatch.mark (engine);
        repaint();
    }

    void commitGesture()
    {
        if (! gestureStart)
            return;

        auto after = currentPattern().events;
        auto before = std::move (*gestureStart);
        gestureStart.reset();

        engine.editSong ([&] (Song& s) { currentPattern (s).events = before; }, false);
        engine.editSong ([&] (Song& s) {
            auto& p = currentPattern (s);
            p.events = std::move (after);
            eventedit::removeEmptyLanes (p);
        });
        rebuildTargets();
        repaint();
    }

    // one undo step: `fn` on the selection (or the whole pattern)
    void edit (const std::function<void (PatternEvents&, std::int64_t, std::int64_t)>& fn)
    {
        const auto from = selectionEnd > selectionStart ? selectionStart : 0;
        const auto to = selectionEnd > selectionStart ? selectionEnd : juce::jmax (patternLength(), lastEventTick() + 1);
        beginGesture();
        previewGesture ([&] (PatternEvents& lane) { fn (lane, from, to); });
        commitGesture();
    }

public:
    // --- round 190zc-W (C-eventEditor 2a7f23): FL's Edit menu ------------------------------------------------------------
    // FL's event editor (manual "Event Editor", FLEngine EERelocateMenu / EESnapModeMenu): Cut needs a selection, Copy too,
    // Paste goes to the selection's start (the pattern's start without one), Delete without a selection deletes all the
    // events, Insert / Delete space work on the selection. "Relocate events" (on by default) makes Paste insert and Cut /
    // Delete close the gap; "Auto smoothing" (off by default) smooths a drawn stroke on the release. Both are kept per user
    // (ui-options.txt), as FL keeps them.
    enum class EditCommand { cut, copy, paste, remove, selectAll, insertSpace, deleteSpace };

    bool hasSelection() const noexcept { return selectionEnd > selectionStart && selectionStart >= 0; }

    bool canRun (EditCommand c) const
    {
        if (target.kind == AutomationTargetKind::none)
            return c == EditCommand::selectAll;
        switch (c)
        {
            case EditCommand::cut:
            case EditCommand::copy:
            case EditCommand::insertSpace:
            case EditCommand::deleteSpace: return hasSelection();
            case EditCommand::paste: return ! eventClipboard().empty();
            case EditCommand::remove:
            case EditCommand::selectAll: return true;
        }
        return false;
    }

    void editCommand (EditCommand c)
    {
        if (! canRun (c))
            return;
        const auto relocate = flsettings::options().eventRelocate.load();
        const auto from = hasSelection() ? selectionStart : 0;
        const auto to = hasSelection() ? selectionEnd : juce::jmax (patternLength(), lastEventTick() + 1);
        const auto lane = [this] (std::function<void (PatternEvents&)> fn) {
            beginGesture();
            previewGesture (fn);
            commitGesture();
        };
        switch (c)
        {
            case EditCommand::copy:
            case EditCommand::cut:
                if (const auto* l = eventedit::findLane (currentPattern(), target))
                    eventClipboard() = eventedit::copyRange (*l, from, to);
                else
                    eventClipboard().clear();
                if (c == EditCommand::cut)
                    lane ([&] (PatternEvents& l) { eventedit::remove (l, from, to, relocate); });
                break;
            case EditCommand::paste:
            {
                const auto clip = eventClipboard();
                lane ([&] (PatternEvents& l) { eventedit::paste (l, from, hasSelection() ? to - from : 0, clip, relocate); });
                break;
            }
            case EditCommand::remove: lane ([&] (PatternEvents& l) { eventedit::remove (l, from, to, relocate && hasSelection()); }); break;
            case EditCommand::insertSpace: lane ([&] (PatternEvents& l) { eventedit::insertSpace (l, from, to - from); }); break;
            case EditCommand::deleteSpace: lane ([&] (PatternEvents& l) { eventedit::deleteSpace (l, from, to); }); break;
            case EditCommand::selectAll:
                selectionStart = 0;
                selectionEnd = patternLength();
                break;
        }
        repaint();
    }

    juce::PopupMenu buildEditMenu()
    {
        juce::PopupMenu menu;
        const auto item = [this, &menu] (const char* text, char mnemonic, const char* action, EditCommand c) {
            menu.addItem (theme::mnemonic (tr (text), mnemonic) + (action != nullptr ? keyColumn (action) : juce::String()), canRun (c), false,
                          [safe = juce::Component::SafePointer<EventEditor> (this), c] { if (safe != nullptr) safe->editCommand (c); });
        };
        item (TR_NOOP ("Cut"), 't', "pianoRoll.cut", EditCommand::cut);
        item (TR_NOOP ("Copy"), 'C', "pianoRoll.copy", EditCommand::copy);
        item (TR_NOOP ("Paste"), 'P', "pianoRoll.paste", EditCommand::paste);
        menu.addItem (theme::mnemonic (tr ("Delete"), 'D') + "\t" + ui::keytext::chordText ("Del"), canRun (EditCommand::remove), false,
                      [safe = juce::Component::SafePointer<EventEditor> (this)] { if (safe != nullptr) safe->editCommand (EditCommand::remove); });
        menu.addSeparator();
        item (TR_NOOP ("Select all"), 'S', "pianoRoll.selectAll", EditCommand::selectAll);
        menu.addSeparator();
        item (TR_NOOP ("Insert space"), 'I', "pianoRoll.insertSpace", EditCommand::insertSpace);
        item (TR_NOOP ("Delete space"), 'e', "pianoRoll.deleteSpace", EditCommand::deleteSpace);
        menu.addSeparator();
        // (FL lists these two at the end of the event editor's main menu, after Target control)
        auto& o = flsettings::options();
        menu.addItem (tr ("Relocate events"), true, o.eventRelocate.load(), [] {
            flsettings::options().eventRelocate = ! flsettings::options().eventRelocate.load();
            if (EventEditorHooks::onOptionsChanged) EventEditorHooks::onOptionsChanged();
        });
        menu.addItem (tr ("Auto smoothing"), true, o.eventAutoSmooth.load(), [] {
            flsettings::options().eventAutoSmooth = ! flsettings::options().eventAutoSmooth.load();
            if (EventEditorHooks::onOptionsChanged) EventEditorHooks::onOptionsChanged();
        });
        howto::addMenuItem (menu, howto::Window::eventEditor, this); // (round 190zp-a, audit K-onboarding 31e348: FL's last item)
        return menu;
    }

    void showEditMenu() { buildEditMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&editButton)); }

    // (the check: select ticks, and read the shown lane)
    void selectForCheck (std::int64_t from, std::int64_t to) { selectionStart = from, selectionEnd = to; }
    std::vector<PatternEvent> laneForCheck() const
    {
        const auto* l = eventedit::findLane (currentPattern(), target);
        return l != nullptr ? l->events : std::vector<PatternEvent> {};
    }

private:
    // FL's event editor Open automation / Save automation as (REA_rodada178a §4): the shown target's events as an event score
    // (.fsc, values normalised to 0..1); opening one replaces the shown target's events, whatever target it was saved
    // from (FL's scores are target-agnostic: a Tempo curve can go onto a volume).
public:
    juce::PopupMenu buildFileMenu()
    {
        const auto* lane = eventedit::findLane (currentPattern(), target);
        const auto hasEvents = lane != nullptr && ! lane->events.empty();
        juce::PopupMenu menu;
        const auto canEdit = target.kind != AutomationTargetKind::none;
        menu.addItem (theme::mnemonic (tr ("Open automation..."), 'O'), canEdit, false, [this] { openScore(); });
        menu.addItem (theme::mnemonic (tr ("Browse automations"), 'B'), EventEditorHooks::onBrowseAutomations != nullptr, false,
                      [] { EventEditorHooks::onBrowseAutomations(); });
        menu.addItem (theme::mnemonic (tr ("Save automation as..."), 'S'), hasEvents, false, [this] { saveScore(); });
        menu.addSeparator();
        // round 190yv (C-eventEditor 20675c): the keys from the key map, as the Piano roll's File menu shows them (none on a
        // Mac for ⌘M, macOS's Minimize: keytext::action leaves out a key the platform keeps, round 190uk)
        menu.addItem (theme::mnemonic (tr ("Import MIDI file..."), 'I') + keyColumn ("pianoRoll.importMidi"), canEdit, false,
                      [this] { chooseMidi(); });
        menu.addItem (theme::mnemonic (tr ("Paste from MIDI clipboard..."), 'P') + keyColumn ("pianoRoll.pasteMidiClipboard"), canEdit && midiclipboard::hasMidi(), false,
                      [this] { pasteMidi(); });
        menu.addSeparator();
        // FL's item writes the same .fsc as Save automation as here: same dialog, byte-identical file (REA_rodada178a §11)
        menu.addItem (theme::mnemonic (tr ("Export as score sheet..."), 'E'), hasEvents, false, [this] { saveScore(); });
        return menu;
    }

private:
    void showFileMenu() { buildFileMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fileButton)); }

    void openScore()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Open automation"), juce::File(), "*.fsc;*.mid;*.midi");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [safe = juce::Component::SafePointer<EventEditor> (this)] (const juce::FileChooser& fc) {
                                     if (safe != nullptr && fc.getResult().existsAsFile())
                                         safe->loadScore (fc.getResult());
                                 });
    }

    bool loadScore (const juce::File& file)
    {
        juce::MemoryBlock data;
        if (target.kind != AutomationTargetKind::none && (file.hasFileExtension ("mid") || file.hasFileExtension ("midi")))
        {
            // FL's Open automation takes a MIDI file too: the same "Import MIDI data" window (REA_rodada178a §11)
            juce::String error;
            if (const auto midi = MidiFileIo::parseFile (file, error))
                importMidi (*midi, file.getFileName());
            else
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Open automation"), midiProblem (file.getFileName(), error));
            return true;
        }
        if (target.kind == AutomationTargetKind::none || ! file.loadFileAsData (data))
            return false;
        const auto events = prtools::parseEventScore (std::span<const std::uint8_t> ((const std::uint8_t*) data.getData(), data.getSize()));
        if (! events)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Open automation"),
                                                    tr ("This file is not an event score.") + "\n" + tr ("Open a .fsc file saved with Save automation as, or a .mid file."));
            return false;
        }
        beginGesture();
        previewGesture ([&] (PatternEvents& l) { l.events = *events; });
        commitGesture();
        return true;
    }

    void chooseMidi()
    {
        // (FL's starts in the user's Presets\\Scores\\Automation; seen round 178a)
        const auto automationScores = findFlStudio().userData.getChildFile ("Presets").getChildFile ("Scores").getChildFile ("Automation");
        chooser = lynx::ui::makeFileChooser (tr ("Import MIDI file..."), automationScores.isDirectory() ? automationScores : juce::File(),
                                             "*.mid;*.midi");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [safe = juce::Component::SafePointer<EventEditor> (this)] (const juce::FileChooser& fc) {
                                     if (safe == nullptr || ! fc.getResult().existsAsFile())
                                         return;
                                     juce::String error;
                                     if (const auto midi = MidiFileIo::parseFile (fc.getResult(), error))
                                         safe->importMidi (*midi, fc.getResult().getFileName());
                                     else
                                         juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Import MIDI file"),
                                                                                 midiProblem (fc.getResult().getFileName(), error));
                                 });
    }

    void pasteMidi()
    {
        const auto smf = midiclipboard::get();
        if (! smf)
            return;
        juce::String error;
        if (const auto midi = MidiFileIo::parseBytes (smf->getData(), smf->getSize(), error))
            importMidi (*midi, tr ("MIDI from clipboard"));
        else
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Paste from MIDI clipboard"),
                                                    tr ("Could not read the MIDI data in the clipboard. Copy the notes again, then paste."));
    }

    // FL replaces the shown lane with the chosen controller, value / 127 (REA_rodada178a §11), and adds the time signature to the
    // pattern's markers; notes aren't imported here.
    void importMidi (const midiimport::ParsedMidi& midi, const juce::String& name)
    {
        // (FL's window starts afresh every time: controller "---", Realign off, time signatures on; seen round 178a)
        showEventLaneMidiImportDialog (name, midi, midiimport::Options {}, [safe = juce::Component::SafePointer<EventEditor> (this), midi] (const midiimport::Options& o) {
            if (safe == nullptr)
                return;
            const auto events = midiimport::controllerEvents (midi, o); // (none in the file: FL leaves the lane empty)
            safe->beginGesture();
            safe->previewGesture ([&] (PatternEvents& l) { l.events = events; });
            safe->commitGesture();
            if (o.timeSignatures)
                safe->engine.editSong ([&] (Song& s) {
                    auto& markers = currentPattern (s).markers;
                    if (std::none_of (markers.begin(), markers.end(), [] (const Marker& m) { return m.tick == 0 && m.numerator > 0; }))
                    {
                        Marker m;
                        m.numerator = midi.numerator > 0 ? midi.numerator : 4;
                        m.denominator = midi.numerator > 0 ? midi.denominator : 4;
                        m.action = Marker::timeSignature;
                        markers.push_back (m);
                    }
                });
        });
    }

    void saveScore()
    {
        const auto name = describeAutomationTarget (engine, target);
        chooser = lynx::ui::makeFileChooser (tr ("Save automation as"),
                                             juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                                                 .getChildFile (juce::File::createLegalFileName (name) + ".fsc"),
                                             "*.fsc");
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [safe = juce::Component::SafePointer<EventEditor> (this)] (const juce::FileChooser& fc) {
                                     auto file = fc.getResult();
                                     if (safe == nullptr || file == juce::File())
                                         return;
                                     if (! file.hasFileExtension ("fsc"))
                                         file = file.withFileExtension (".fsc");
                                     const auto* l = eventedit::findLane (safe->currentPattern(), safe->target);
                                     const auto bytes = prtools::writeEventScore (l != nullptr ? l->events : std::vector<PatternEvent> {},
                                                                                  safe->target.kind == AutomationTargetKind::tempo ? 5u : 0u);
                                     // (round 190zc-W, UX-eventEditor-D03: one cause per message, each with its next step)
                                     if (l == nullptr || l->events.empty())
                                         juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save automation as"),
                                                                                 tr ("There are no events to save: draw some first."));
                                     else if (! safewrite::replaceWithData (file, bytes.data(), bytes.size()))
                                         juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Save automation as"),
                                                                                 tr ("The file could not be written. Check that the folder exists and is not read-only, then try again."));
                                 });
    }

    void showConvertToAutomation()
    {
        const auto* lane = eventedit::findLane (currentPattern(), target);
        if (lane == nullptr || lane->events.empty())
            return;
        juce::Component::SafePointer<EventEditor> safe (this);
        openConvertToAutomationPanel ((int) lane->events.size(), 100.0,
                                      [safe] (float sensitivity) {
                                          if (safe == nullptr)
                                              return 0;
                                          const auto* l = eventedit::findLane (safe->currentPattern(), safe->target);
                                          return l != nullptr ? (int) eventedit::toAutomationPoints (*l, sensitivity).size() : 0;
                                      },
                                      [safe] (float sensitivity) {
                                          if (safe != nullptr)
                                              safe->convertToAutomation (sensitivity);
                                      });
    }

    void convertToAutomation (float sensitivity)
    {
        const auto* lane = eventedit::findLane (currentPattern(), target);
        if (lane == nullptr || lane->events.empty())
            return;
        auto points = eventedit::toAutomationPoints (*lane, sensitivity);
        const auto t = target;
        const auto name = describeAutomationTarget (engine, t).toStdString();
        const auto length = juce::jmax (patternLength(), points.back().tick + 1);
        if (points.back().tick < length)
            points.push_back ({ length, points.back().value, 0.0f });
        int index = -1;
        engine.editSong ([&] (Song& s) {
            Automation a;
            a.name = name;
            a.target = t;
            a.points = points;
            s.automations.push_back (std::move (a));
            index = (int) s.automations.size() - 1;
            // the clip sits where the pattern is first used in the Playlist (else at the start), on a new track
            const auto pattern = juce::jlimit (0, (int) s.patterns.size() - 1, s.currentPattern);
            std::int64_t at = -1;
            int track = 0;
            for (const auto& c : s.playlist)
            {
                track = std::max (track, c.track + 1);
                if (c.kind == ClipKind::pattern && c.pattern == pattern && (at < 0 || c.start < at))
                    at = c.start;
            }
            Clip clip;
            clip.kind = ClipKind::automation;
            clip.automation = index;
            clip.track = track;
            clip.start = std::max<std::int64_t> (0, at);
            clip.length = length;
            s.playlist.push_back (clip);
            auto& p = currentPattern (s);
            eventedit::erase (eventedit::laneFor (p, t), 0, std::numeric_limits<std::int64_t>::max());
            eventedit::removeEmptyLanes (p);
        });
        rebuildTargets();
        repaint();
        if (index >= 0)
            openAutomationEditor (engine, index);
    }

    std::int64_t lastEventTick() const
    {
        const auto* lane = eventedit::findLane (currentPattern(), target);
        return lane != nullptr && ! lane->events.empty() ? lane->events.back().tick : 0;
    }

    void drawCells (std::int64_t fromTick, float fromValue, std::int64_t toTick, float toValue, bool erase)
    {
        const auto step = gridTicks();
        const auto a = juce::jmin (fromTick, toTick), b = juce::jmax (fromTick, toTick);
        const auto va = fromTick <= toTick ? fromValue : toValue, vb = fromTick <= toTick ? toValue : fromValue;

        previewGesture ([&] (PatternEvents& lane) {
            if (erase)
                eventedit::erase (lane, a, b + step);
            else
                eventedit::line (lane, a, b + step, va, vb, step);
        });
    }

    void previewScale()
    {
        if (resettingSliders)
            return;

        const auto standalone = ! gestureStart; // typed into the text box: one step at once
        beginGesture();
        const auto from = selectionEnd > selectionStart ? selectionStart : 0;
        const auto to = selectionEnd > selectionStart ? selectionEnd : std::numeric_limits<std::int64_t>::max();
        const auto factor = (float) scaleSlider.getValue(), offset = (float) offsetSlider.getValue();
        const auto bipolar = bipolarTarget (target);
        previewFromStart ([&] (PatternEvents& lane) { eventedit::scale (lane, from, to, factor, offset, bipolar); });

        if (standalone && ! scaleSlider.isMouseButtonDown() && ! offsetSlider.isMouseButtonDown())
        {
            commitGesture();
            const juce::ScopedValueSetter<bool> quiet (resettingSliders, true);
            scaleSlider.setValue (1.0, juce::dontSendNotification);
            offsetSlider.setValue (0.0, juce::dontSendNotification);
        }
    }

    void applyLfo()
    {
        static const double periodBeats[] = { 1.0, 2.0, 4.0, 8.0, 16.0 };
        prtools::LfoOptions o;
        o.shape = shapeBox.getSelectedItemIndex();
        // FL's speed wheel for the period: beat x 2^(7 - speed/4096)
        o.startSpeed = juce::roundToInt ((7.0 - std::log2 (periodBeats[juce::jlimit (0, 4, periodBox.getSelectedItemIndex())])) * 4096.0);
        o.phase = 0;
        const auto step = gridTicks();
        edit ([&] (PatternEvents& lane, std::int64_t from, std::int64_t to) { eventedit::applyLfo (lane, from, to, o, step); });
    }

    void setupSlider (juce::Slider& s, double min, double max, double initial, std::function<juce::String (double)> format)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 18);
        s.setRange (min, max, 0.01);
        s.setValue (initial, juce::dontSendNotification);
        s.setDoubleClickReturnValue (true, initial);
        s.textFromValueFunction = std::move (format);
        s.updateText();
        addAndMakeVisible (s);
    }

    // --- geometry -------------------------------------------------------------------------------

    juce::Rectangle<int> plotArea() const { return canvas.withTrimmedTop (rulerHeight); }
    double tickToX (double tick) const { return plotArea().getX() + (tick - scroll) * pixelsPerTick; }
    double xToTick (int x) const { return scroll + (x - plotArea().getX()) / pixelsPerTick; }
    float valueToY (float v) const
    {
        const auto a = plotArea().reduced (0, 6);
        return (float) a.getBottom() - (v - viewLow) / (viewHigh - viewLow) * (float) a.getHeight();
    }
    float yToValue (int y) const
    {
        const auto a = plotArea().reduced (0, 6);
        const auto inView = juce::jlimit (0.0f, 1.0f, (float) (a.getBottom() - y) / (float) juce::jmax (1, a.getHeight()));
        return viewLow + inView * (viewHigh - viewLow);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (! gestureStart)
        {
            rebuildTargets();
            repaint();
        }
    }

    void timerCallback() override
    {
        auto tick = -1.0;
        const auto& song = engine.getSong();

        if (engine.getTransport().playing.load())
        {
            const auto position = engine.getTransport().positionTicks.load();

            if (song.mode != PlayMode::song)
                tick = std::fmod (position, (double) patternLength());
            else
            {
                const auto p = engine.songPlayheadTicks();
                for (const auto& c : song.playlist)
                    if (c.kind == ClipKind::pattern && c.pattern == song.currentPattern && p >= (double) c.start && p < (double) c.end())
                        tick = patternTickInClip (c, p, patternLength()); // a stretched clip loops its pattern (LYNX extra, issue #25)
            }
        }

        if (tick != playhead)
        {
            playhead = tick;
            // round 190ip: while playing the GPU moves the line (the editor is not painted again 30 times a second);
            // the frame that starts or ends, and whenever the overlay cannot, the editor is painted as before
            const auto gpu = ui::stepMark (gpuPlayhead, tick >= 0.0 && isShowing(), playheadMark(), false);
            if (! gpu.onOverlay || gpu.flipped)
                repaint();
        }
    }

    void paintPlayheadAt (juce::Graphics& g, float x)
    {
        const auto area = plotArea();
        g.setColour (theme::colour::playhead);
        g.drawVerticalLine ((int) x, (float) area.getY() - rulerHeight, (float) area.getBottom());
    }

    ui::MotionOverlay::Mark playheadMark() const
    {
        const auto area = plotArea();
        ui::MotionOverlay::Mark m;
        m.x = (float) tickToX (playhead);
        m.extent = juce::Rectangle<int>::leftTopRightBottom (-2, area.getY() - rulerHeight, 2, area.getBottom());
        m.clip = getLocalBounds();
        m.look = ((std::uint64_t) (std::uint32_t) theme::colour::playhead.getARGB() << 32) ^ ((std::uint64_t) (std::uint32_t) area.getY() << 16)
                 ^ (std::uint64_t) (std::uint32_t) area.getBottom();
        return m;
    }

    ui::MotionOverlay gpuPlayhead { *this, [this] (juce::Graphics& g, float x) { paintPlayheadAt (g, x); } };

    AudioEngine& engine;
    AutomationTarget target;
    std::vector<AutomationTarget> targets;

    juce::Label title, gridLabel, scaleLabel, offsetLabel, randomLabel, lfoLabel;
    juce::ComboBox targetBox, gridBox, shapeBox, periodBox;
    juce::TextButton drawButton, lineButton, selectButton, randomButton, lfoButton, clearButton, toAutoButton, fileButton, editButton;
    std::unique_ptr<juce::FileChooser> chooser;
    std::int64_t drawnFrom = -1, drawnTo = -1; // (round 190zc-W: the ticks a draw stroke touched, for Auto smoothing)
    juce::Slider scaleSlider, offsetSlider, amountSlider;

    juce::Rectangle<int> canvas;
    double pixelsPerTick = 0.05, scroll = 0.0, playhead = -1.0;
    bool fitted = false, resettingSliders = false;
    float hoverValue = -1.0f;
    float viewLow = 0.0f, viewHigh = 1.0f; // the part of the 0..1 range the lane shows
    juce::ScrollBar valueBar { true };
    std::int64_t selectionStart = -1, selectionEnd = -1, selectionAnchor = -1;
    std::optional<std::pair<std::int64_t, float>> lineFrom, lastDraw;
    juce::Point<int> lineTo;
    std::optional<std::vector<PatternEvents>> gestureStart;
    ui::DragSongWatch dragWatch; // (round 190rw)
    std::uint32_t seed = 1;
    // round 190qe: the edge scroll of a stroke (at the display's rate while it runs, nothing otherwise)
    edgescroll::Scroller edgeScroller;
    std::optional<juce::MouseEvent> edgeDragEvent;
    ui::FrameTicker edgeFrames { *this, [this] (double ms) { return edgeFrame (ms); } };
};
} // namespace

void openConvertToAutomationPanel (int events, double initialPercent, std::function<int (float)> pointsFor, std::function<void (float)> onAccept)
{
    struct Panel final : public juce::Component
    {
        Panel (int eventCount, double percent, std::function<int (float)> points, std::function<void (float)> acceptFn)
            : events (eventCount), pointsFor (std::move (points)), onAccept (std::move (acceptFn))
        {
            label.setText (tr ("Sensitivity"), juce::dontSendNotification);
            addAndMakeVisible (label);
            slider.setRange (40.0, 100.0, 0.1);
            slider.setValue (percent, juce::dontSendNotification);
            slider.setDoubleClickReturnValue (true, percent);
            slider.setTextValueSuffix ("%");
            slider.onValueChange = [this] { update(); };
            addAndMakeVisible (slider);
            info.setFont (theme::font (theme::type::small));
            info.setColour (juce::Label::textColourId, theme::colour::textSecondary);
            addAndMakeVisible (info);
            accept.setButtonText (tr ("Accept"));
            accept.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
            cancel.setButtonText (tr ("Cancel"));
            accept.onClick = [this] {
                const auto fn = onAccept;
                const auto sensitivity = (float) slider.getValue() / 100.0f;
                closeToolWindowOf (*this); // (deletes this)
                if (fn)
                    fn (sensitivity);
            };
            cancel.onClick = [this] { closeToolWindowOf (*this); };
            addAndMakeVisible (accept);
            addAndMakeVisible (cancel);
            setSize (380, 130);
            update();
        }
        void update()
        {
            const auto n = pointsFor ? pointsFor ((float) slider.getValue() / 100.0f) : 0;
            info.setText (tr ("{0} events become {1} automation points", { juce::String (events), juce::String (n) }), juce::dontSendNotification);
        }
        void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }
        void resized() override
        {
            auto r = getLocalBounds().reduced (12);
            auto row = r.removeFromTop (28);
            label.setBounds (row.removeFromLeft (90));
            slider.setBounds (row);
            info.setBounds (r.removeFromTop (28));
            auto b = r.removeFromBottom (28);
            cancel.setBounds (b.removeFromRight (84));
            b.removeFromRight (6);
            accept.setBounds (b.removeFromRight (84));
        }
        int events;
        std::function<int (float)> pointsFor;
        std::function<void (float)> onAccept;
        juce::Label label, info;
        juce::Slider slider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::TextButton accept, cancel;
    };
    openToolWindow (std::make_unique<Panel> (events, initialPercent, std::move (pointsFor), std::move (onAccept)), tr ("Convert to automation"), "eventeditor-toauto");
}

namespace EventEditorHooks
{
std::function<void()> onBrowseAutomations;
std::function<void()> onOptionsChanged; // (round 190zc-W)
}

void openEventEditor (AudioEngine& engine, const AutomationTarget& target, bool newWindow)
{
    // round 190ye (ledger C-eventEditor 683049 / 30e2d2): one window per control, as FL opens an event editor per
    // parameter (the same control's window is replaced, another control's stays open); resizable, as FL's is
    auto key = "eventeditor:" + juce::String ((int) target.kind) + ":" + juce::String (target.index) + ":" + juce::String (target.slot)
                     + ":" + juce::String (target.param);
    static int extraWindows = 0; // (a new window's own key: the others stay open)
    if (newWindow)
        key += ":new" + juce::String (++extraWindows);
    openToolWindow (std::make_unique<EventEditor> (engine, target), tr ("Event editor"), key, true);
}

std::unique_ptr<juce::Component> makeEventEditor (AudioEngine& engine, const AutomationTarget& target)
{
    return std::make_unique<EventEditor> (engine, target);
}

juce::PopupMenu eventEditorFileMenuForCheck (juce::Component& editor)
{
    auto* e = dynamic_cast<EventEditor*> (&editor);
    return e != nullptr ? e->buildFileMenu() : juce::PopupMenu {};
}

juce::PopupMenu eventEditorEditMenuForCheck (juce::Component& editor)
{
    auto* e = dynamic_cast<EventEditor*> (&editor);
    return e != nullptr ? e->buildEditMenu() : juce::PopupMenu();
}

bool eventEditorCommandForCheck (juce::Component& editor, int command)
{
    auto* e = dynamic_cast<EventEditor*> (&editor);
    if (e == nullptr || command < 0 || command > (int) EventEditor::EditCommand::deleteSpace)
        return false;
    const auto c = (EventEditor::EditCommand) command;
    if (! e->canRun (c))
        return false;
    e->editCommand (c);
    return true;
}

void eventEditorSelectForCheck (juce::Component& editor, std::int64_t from, std::int64_t to)
{
    if (auto* e = dynamic_cast<EventEditor*> (&editor))
        e->selectForCheck (from, to);
}

std::vector<PatternEvent> eventEditorLaneForCheck (juce::Component& editor)
{
    auto* e = dynamic_cast<EventEditor*> (&editor);
    return e != nullptr ? e->laneForCheck() : std::vector<PatternEvent> {};
}
} // namespace lynx
