#include "core/SlicexInstrument.h"
#include "engine/SafeText.h"
#include "core/AutomationCreate.h" // issue #594 (round 194t): no editor window after Create automation clip, as FL
#include "core/ClipLinks.h"
#include "core/FlCurve.h"
#include "ui/FlMods.h"
#include "ui/WindowOwner.h"
#include "ui/DragSongWatch.h"
#include "ui/AutomationUi.h"
#include "core/TypedValue.h"
#include "ui/HowTo.h" // round 190qx
#include "ui/DemoMode.h" // round 190pl
#include "ui/RemoteControl.h"
#include "core/PlaylistOps.h"
#include "core/PreFxVolume.h" // round 190y1 (#315)
#include "core/LastTweaked.h"
#include "core/RackAutomation.h" // round 190ow (DE-123)
#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/Icons.h"

#include <map>

#include "core/Effects.h"
#include "core/ControlSurface.h"
#include "core/VoltageController.h"
#include "core/XyController.h"
#include "core/MidiControls.h"
#include "core/MidiOut.h"
#include "core/FlSynths.h"
#include "core/SynthParams.h"
#include "engine/Text.h"
#include "core/EditorGestures.h"
#include "ui/EditorTools.h"
#include "ui/FrameTicker.h"
#include "ui/EventEditor.h"
#include "ui/I18n.h"
#include "ui/HintBar.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"
#include "ui/ControllerKnob.h"
#include "ui/ModRing.h"

namespace lynx
{
namespace
{
juce::String nameOf (const std::string& s)
{
    return lynx::utf8text::toJuce (s);
}

juce::AudioPluginInstance* pluginFor (AudioEngine& engine, const AutomationTarget& t)
{
    if (t.kind == AutomationTargetKind::channelParam)
        if (auto* p = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (t.index).get()))
            return &p->getInstance();

    if (t.kind == AutomationTargetKind::effectParam)
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (t.index, t.slot).get()))
            return &p->getInstance();

    return nullptr;
}

// "Main L offset", "Out 3 R scale" (the Voltage Controller's own parameters, round 165)
juce::String voltageParamLabel (int param)
{
    static const char* outputs[] = { TR_NOOP ("Main L"), TR_NOOP ("Main R"), TR_NOOP ("Out 2 L"), TR_NOOP ("Out 2 R"),
                                     TR_NOOP ("Out 3 L"), TR_NOOP ("Out 3 R"), TR_NOOP ("Out 4 L"), TR_NOOP ("Out 4 R") };
    const auto output = tr (outputs[param % voltage::outputs]);
    return param < voltage::outputs ? tr ("{0} offset", { output }) : tr ("{0} scale", { output });
}

// The CC / aftertouch / pitch bend value the plugin was last sent (or the controller's rest value).
float midiControlValue (AudioEngine& engine, const AutomationTarget& t)
{
    if (t.kind == AutomationTargetKind::channelParam)
        if (auto* p = dynamic_cast<PluginInstrument*> (engine.getChannelInstrument (t.index).get()))
            return p->midiControlValue (t.param);
    if (t.kind == AutomationTargetKind::effectParam)
        if (auto* p = dynamic_cast<PluginEffect*> (engine.getEffect (t.index, t.slot).get()))
            return p->midiControlValue (t.param);
    return midictl::defaultValue (t.param);
}

// Point editor: time horizontal (bars), value vertical.
//  - click on empty space creates a point; drag moves; right-click deletes
//  - Alt+drag over a segment changes the curve (tension)
//  - Ctrl+wheel zooms at the mouse; wheel scrolls; middle-drag pans
//  - the cursor and the hint bar show what a click would do
// FL's small LED check box with its label on the right (the automation editor's "MUL"): a round light, lit when on
class LedToggle final : public juce::Button
{
public:
    explicit LedToggle (const juce::String& text) : juce::Button (text) { setClickingTogglesState (false); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto led = juce::Rectangle<float> (2.0f, (float) getHeight() * 0.5f - 4.0f, 8.0f, 8.0f);
        const auto on = getToggleState();
        g.setColour (on ? theme::colour::accent : theme::colour::bg0);
        g.fillEllipse (led);
        g.setColour ((on ? theme::colour::accent.brighter (0.3f) : theme::colour::textSecondary).withAlpha (over ? 1.0f : 0.8f));
        g.drawEllipse (led, 1.0f);
        g.setColour (over ? theme::colour::textPrimary : theme::colour::textSecondary);
        g.setFont (theme::font (theme::px (10.0f), true));
        g.drawText (getButtonText(), getLocalBounds().withTrimmedLeft (13), juce::Justification::centredLeft);
    }
};

class AutomationEditor final : public juce::Component,
                               public ui::HintSource,
                               public demo::CellSource,
                               private juce::ChangeListener
{
public:
    AutomationEditor (AudioEngine& e, int index)
        : engine (e),
          automation (index)
    {
        setComponentID ("automationEditor"); // (round 190pl: --demo, its points as cells)
        engine.addChangeListener (this);
        buildLfoPanel();
        refreshLfoPanel();
        setSize (760, 330);
    }

    // round 177b: FL's LFO mode (REA FUN_00f62690 / FUN_00f6b6a0): with the LFO on, the editor edits the LFO's own points
    // (its amplitude over the clip) instead of the clip's points
    static const std::vector<AutomationPoint>& editedPoints (const Automation& a) { return a.lfo.on ? a.lfo.amp : a.points.vec(); }
    static std::vector<AutomationPoint>& editedPoints (Automation& a) { return a.lfo.on ? a.lfo.amp : a.points.edit(); }
    static float curveAt (const Automation& a, double tick) { return automationCurveAt (editedPoints (a), tick); }

    void resized() override
    {
        // FL's layout: the "Automation editor | LFO" row above the grid; in LFO mode the small knobs, MUL and the
        // options arrow sit under the grid, bottom-left
        auto top = getLocalBounds().removeFromTop (tabRowHeight).reduced (8, 2);
        top.removeFromLeft (editorCaptionWidth());
        lfoButton.setBounds (top.removeFromLeft (64));
        const auto* a = current();
        const auto on = a != nullptr && a->lfo.on;
        auto bar = getLocalBounds().removeFromBottom (lfoBarHeight()).reduced (8, 2);
        // FL: the MUL light right of the knobs; the options arrow on the row below, under SPD
        auto row = bar.removeFromBottom (lfoArrowRow);
        lfoOptions.setVisible (on);
        lfoOptions.setBounds (row.removeFromLeft (38).withSizeKeepingCentre (10, 8));
        for (auto* k : lfoKnobs)
        {
            k->setVisible (on);
            k->setBounds (bar.removeFromLeft (38));
        }
        bar.removeFromLeft (4);
        mulButton.setVisible (on);
        mulButton.setBounds (bar.removeFromLeft (40).withSizeKeepingCentre (40, 14));
    }

    ~AutomationEditor() override { engine.removeChangeListener (this); }

    int getIndex() const noexcept { return automation; }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.fillAll (colour::bg1);
        g.setColour (colour::textPrimary);
        g.setFont (font (type::small));
        g.drawText (tr ("Automation editor"), 8, 0, editorCaptionWidth(), tabRowHeight, juce::Justification::centredLeft);
        const auto* a = current();

        if (a == nullptr)
            return;

        const auto& song = engine.getSong();
        const auto area = plotArea();
        const auto bar = song.barTicks();

        g.setColour (colour::bg0);
        g.fillRect (area);

        // grid: beats and bars
        const auto beatPixels = ppq * pixelsPerTick;
        const auto lastTick = (std::int64_t) xToTick (area.getRight());

        for (auto tick = (std::int64_t) std::floor (scroll / ppq) * ppq; tick <= lastTick; tick += ppq)
        {
            const auto isBar = tick % bar == 0;

            if (! isBar && beatPixels < 8.0)
                continue;

            const auto x = (int) tickToX ((double) tick);
            g.setColour (isBar ? colour::gridBar : colour::gridBeat);
            g.drawVerticalLine (x, (float) area.getY(), (float) area.getBottom());

            if (isBar)
            {
                g.setColour (colour::textSecondary);
                g.setFont (font (type::caption));
                g.drawText (juce::String (tick / bar + 1), x + 3, tabRowHeight + 2, 40, 16, juce::Justification::centredLeft);
            }
        }

        for (auto v : { 0.25f, 0.5f, 0.75f })
        {
            g.setColour (colour::gridStep.brighter (0.15f));
            g.drawHorizontalLine ((int) valueToY (v), (float) area.getX(), (float) area.getRight());
        }

        // curve: the clip's points, or in LFO mode (FL-exact) the LFO's wave around the middle, with the LFO's
        // amplitude points as handles on a thin line
        juce::Path curve, amp;
        bool ampStarted = false; // (Path::isEmpty stays true after a lone startNewSubPath)
        const auto& points = editedPoints (*a);
        const auto lfo = a->lfo.on;

        // (a sample per pixel; round 190bw: Hold, Stairs and Pulse segments keep square corners)
        auto lastY = 0.0f, lastAmpY = 0.0f;
        for (auto x = area.getX(); x <= area.getRight(); ++x)
        {
            const auto tick = xToTick (x);
            // FL draws the LFO alone around the middle: 0.5 + the swing (half the waveform × the amplitude) / 2
            const auto y = valueToY (lfo ? 0.5f + 0.25f * a->lfo.output (tick, tick) : curveAt (*a, tick));

            if (x == area.getX())
                curve.startNewSubPath ((float) x, y);
            else if (lfo)
                curve.lineTo ((float) x, y);
            else
                automationLineTo (curve, (float) x - 1.0f, lastY, (float) x, y, [&] { return valueToY (curveAt (*a, xToTick ((double) x - 0.5))); });
            lastY = y;

            // FL draws the amplitude line from the first point to the last one, nothing past it
            if (lfo && ! points.empty() && tick >= (double) points.front().tick && tick <= (double) points.back().tick)
            {
                const auto ya = valueToY (curveAt (*a, tick));
                if (! ampStarted)
                    amp.startNewSubPath ((float) x, ya), ampStarted = true;
                else
                    automationLineTo (amp, (float) x - 1.0f, lastAmpY, (float) x, ya, [&] { return valueToY (curveAt (*a, xToTick ((double) x - 0.5))); });
                lastAmpY = ya;
            }
        }

        if (lfo)
        {
            // FL's envelope region: a lighter band over the upper half, from the clip start to the last amplitude point
            const auto x0 = (float) juce::jmax ((double) area.getX(), tickToX (0.0));
            const auto x1 = (float) juce::jmin ((double) area.getRight(), tickToX (points.empty() ? 0.0 : (double) points.back().tick));
            if (x1 > x0)
            {
                g.setColour (colour::textSecondary.withAlpha (0.07f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, (float) area.getY(), x1, valueToY (0.5f)));
            }
        }
        else
        {
            // soft fill under the curve (not in LFO mode: FL draws the wave alone)
            auto fill = curve;
            fill.lineTo ((float) area.getRight(), (float) area.getBottom());
            fill.lineTo ((float) area.getX(), (float) area.getBottom());
            fill.closeSubPath();
            g.setColour (colour::automation.withAlpha (0.10f));
            g.fillPath (fill);
        }
        g.setColour (colour::automation);
        g.strokePath (curve, juce::PathStrokeType (lfo ? 1.5f : 2.0f, lfo ? juce::PathStrokeType::curved : juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        if (lfo)
        {
            g.setColour (colour::textSecondary.withAlpha (0.45f));
            g.strokePath (amp, juce::PathStrokeType (1.0f));
        }

        // round 165: FL's tension handles, hollow, in the middle of each segment
        for (int i = 0; i + 1 < (int) points.size(); ++i)
            if (const auto h = handlePosition (i); h.x >= 0.0f)
            {
                g.setColour (i == hoverHandle || i == tensionPoint ? colour::textPrimary : colour::automation);
                g.drawEllipse (h.x - 4.5f, h.y - 4.5f, 9.0f, 9.0f, 1.5f);
            }

        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const auto p = pointPosition (points[i]);
            const auto active = (int) i == hoverPoint || (int) i == dragPoint;
            const auto r = lfo ? 3.5f : 4.5f; // LFO mode: the amplitude points stay small, the wave is the main line
            g.setColour (colour::bg0);
            g.fillEllipse (p.x - r - 1.5f, p.y - r - 1.5f, (r + 1.5f) * 2.0f, (r + 1.5f) * 2.0f);
            g.setColour (active ? colour::textPrimary : (lfo ? colour::textSecondary : colour::automation));
            g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
        }

        // playback cursor (at the position of the clip currently playing)
        if (playhead >= 0.0)
        {
            g.setColour (colour::playhead);
            g.drawVerticalLine ((int) tickToX (playhead), (float) area.getY(), (float) area.getBottom());
        }


        if (hoverPoint >= 0 && hoverPoint < (int) points.size())
        {
            const auto p = pointPosition (points[(std::size_t) hoverPoint]);
            g.setColour (colour::textPrimary);
            g.setFont (font (type::small));
            const auto value = points[(std::size_t) hoverPoint].value;
            g.drawText (a->target.kind == AutomationTargetKind::tempo && ! a->lfo.on ? juce::String (tempoFromValue (value), 1) + " BPM"
                                                                                       : juce::String (juce::roundToInt (value * 100.0f)) + "%",
                        (int) p.x + 8, (int) p.y - 18, 60, 14, juce::Justification::centredLeft);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto hit = pointAt (e.position);
        const auto handle = hit < 0 ? handleAt (e.position) : -1;

        if (hit != hoverPoint || handle != hoverHandle)
        {
            hoverPoint = hit;
            hoverHandle = handle;
            repaint();
        }

        updateCursor (e.mods);
    }

    void modifierKeysChanged (const juce::ModifierKeys& mods) override
    {
        if (dragPoint < 0 && tensionPoint < 0 && ! panning)
            updateCursor (mods);
    }

    void updateCursor (juce::ModifierKeys mods)
    {
        using C = gesture::Cursor;
        const auto inPlot = plotArea().contains (getMouseXYRelative());

        if (inPlot && hoverPoint < 0 && (mods.isAltDown() || hoverHandle >= 0))
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor); // drag up / down bends the segment
        else
            setMouseCursor (editorCursor (! inPlot ? C::normal : hoverPoint >= 0 ? C::move : C::draw));
    }

    ui::Hint hintAt (juce::Point<int> position) override
    {
        ui::Hint hint;

        if (! plotArea().contains (position))
            return hint;

        const auto* a = current();
        const auto point = pointAt (position.toFloat());
        hint.hasMenu = true;

        if (point >= 0)
            hint.text = tr ("Point: [LMB] drag moves, then [Shift] keeps time, [Ctrl] keeps value  [Alt] no snap  [RMB] menu");
        else if (handleAt (position.toFloat()) >= 0)
            hint.text = tr ("Tension: [LMB] drag up / down bends the segment ([Ctrl] fine)  [RMB] straight");
        else if (juce::ModifierKeys::currentModifiers.isAltDown())
            hint.text = tr ("[Alt][LMB] drag up / down bends this segment");
        else
            hint.text = tr ("[LMB] or [RMB] new point (hold and drag)  [Shift][RMB] point on the curve  [Alt][LMB] bend  [Ctrl][Wheel] zoom  [MMB] scroll");

        if (a != nullptr)
            hint.value = valueText (point >= 0 ? editedPoints (*a)[(std::size_t) point].value : yToValue (position.y));
        return hint;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto* a = current();

        if (a == nullptr || ! plotArea().contains (e.getPosition()))
            return;

        // round 190rw: the press's own edits are done when it returns: from then on a song change is someone else's
        const struct ArmWatch
        {
            AutomationEditor& ed;
            ~ArmWatch() { ed.noteHeldPoints (true); }
        } armWatch { *this };
        const auto hit = pointAt (e.position);

        downMods = e.mods;

        if (e.mods.isMiddleButtonDown()) // middle-drag scrolls
        {
            panning = true;
            panStart = scroll;
            setMouseCursor (editorCursor (gesture::Cursor::pan));
            return;
        }

        const auto handle = hit < 0 ? handleAt (e.position) : -1;

        if (flmods::popup (e.mods))
        {
            if (hit >= 0)
            {
                showPointMenu (hit);
                return;
            }
            if (handle >= 0) // FL: right-click on the tension handle = straight segment
            {
                automationPointMemory().tension = 0.0f; // FL's "default tension" also clears the editor's memory
                edit ([handle] (Automation& x) { setAutomationSegmentTension (editedPoints (x), handle, 0.0f); }, undonames::Action::pointTension);
                return;
            }
            // FL: right-click adds a point there, dragged while the button is held (Shift: on the curve, keeping its
            // level); the whole-curve commands are in the point menu
            AutomationPoint p;
            p.tick = snap (xToTick (e.x), ! e.mods.isAltDown());
            p.value = e.mods.isShiftDown() ? curveAt (*a, (double) p.tick) : yToValue (e.y);
            addAndDrag (p);
            return;
        }

        if (hit >= 0 && e.mods.isAltDown()) // FL: Alt + drag moves the point without snap
        {
            dragPoint = hit;
            return;
        }

        if (handle >= 0) // the tension handle: up / down bends the segment
        {
            tensionPoint = handle;
            rememberSegment (editedPoints (*a)[(std::size_t) handle]);
            tensionStart = editedPoints (*a)[(std::size_t) handle].tension;
            tensionSign = editedPoints (*a)[(std::size_t) handle + 1].value >= editedPoints (*a)[(std::size_t) handle].value ? -1.0f : 1.0f;
            return;
        }

        if (e.mods.isAltDown())
        {
            // segment under the mouse: the point on the left holds the tension
            tensionPoint = -1;
            const auto tick = xToTick (e.x);

            for (int i = 0; i + 1 < (int) editedPoints (*a).size(); ++i)
                if (tick >= (double) editedPoints (*a)[(std::size_t) i].tick && tick < (double) editedPoints (*a)[(std::size_t) i + 1].tick)
                    tensionPoint = i;

            if (tensionPoint >= 0)
            {
                rememberSegment (editedPoints (*a)[(std::size_t) tensionPoint]);
                tensionStart = editedPoints (*a)[(std::size_t) tensionPoint].tension;
                tensionSign = editedPoints (*a)[(std::size_t) tensionPoint + 1].value >= editedPoints (*a)[(std::size_t) tensionPoint].value ? -1.0f : 1.0f;
            }
            return;
        }

        if (hit >= 0)
        {
            dragPoint = hit;
            return;
        }

        AutomationPoint p;
        p.tick = snap (xToTick (e.x), ! e.mods.isAltDown()); // (round 190yl, C-automation 263570: Alt, FL's no-snap key, as everywhere here)
        p.value = yToValue (e.y);
        addAndDrag (p);
    }

    // FL: a new point takes the mode and tension last used in the editor (the segment that ends at it); the rest of
    // the segment it splits keeps its curve
    void addAndDrag (const AutomationPoint& p)
    {
        int added = -1;
        edit ([p, &added, m = automationPointMemory()] (Automation& x) { added = insertAutomationPoint (editedPoints (x), p, m.mode, m.tension); },
              undonames::Action::pointAdd);
        dragPoint = added;
    }

    // the tension drag: FL's editor remembers the dragged segment's mode and tension for the next new point
    static void rememberSegment (const AutomationPoint& p)
    {
        automationPointMemory() = { p.mode < flcurve::modeCount ? (int) p.mode : 0, p.tension };
    }

    // round 190rw (Q1, ui/DragSongWatch.h): the song replaced under a held point / tension drag (undo, an Online Session
    // guest, Remote Control...): it goes on only on the same clip with the same points, else it ends with no write
    void noteHeldPoints (bool arm)
    {
        if (arm)
            dragWatch.arm (engine);
        else
            dragWatch.mark (engine);
        const auto* a = current();
        heldUid = a != nullptr ? a->uid : 0;
        heldCount = a != nullptr ? editedPoints (*a).size() : 0;
    }

    bool heldPointsGone()
    {
        if (! dragWatch.foreign (engine))
            return false;
        const auto* a = current();
        if (a != nullptr && a->uid == heldUid && editedPoints (*a).size() == heldCount)
        {
            noteHeldPoints (false);
            return false;
        }
        dragPoint = tensionPoint = -1;
        dragWatch.disarm();
        repaint();
        return true;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (heldPointsGone())
            return;
        const struct MarkWatch
        {
            AutomationEditor& ed;
            ~MarkWatch() { ed.noteHeldPoints (false); }
        } markWatch { *this };
        const auto* a = current();

        if (a == nullptr)
            return;

        if (panning)
        {
            scroll = juce::jmax (0.0, panStart - e.getDistanceFromDragStartX() / pixelsPerTick);
            repaint();
            return;
        }

        if (tensionPoint >= 0 && tensionPoint < (int) editedPoints (*a).size())
        {
            const auto up = -(float) e.getDistanceFromDragStartY() / (flmods::ctrl (e.mods) ? 400.0f : 100.0f);
            const auto tension = juce::jlimit (-1.0f, 1.0f, tensionStart + tensionSign * up); // the segment follows the mouse
            automationPointMemory().tension = tension;
            edit ([i = tensionPoint, tension] (Automation& x) { setAutomationSegmentTension (editedPoints (x), i, tension); }, undonames::Action::pointTension);
            return;
        }

        if (dragPoint < 0 || dragPoint >= (int) editedPoints (*a).size())
            return;

        // the point can't pass its neighbours (order doesn't change while dragging)
        const auto& points = editedPoints (*a);
        auto tick = snap (xToTick (e.x), ! e.mods.isAltDown()); // (round 190yl: Alt only; Shift after the click keeps the time)
        const auto lo = dragPoint > 0 ? points[(std::size_t) dragPoint - 1].tick : 0;
        const auto hi = dragPoint + 1 < (int) points.size() ? points[(std::size_t) dragPoint + 1].tick : std::numeric_limits<std::int64_t>::max();
        tick = juce::jlimit (lo, hi, tick);
        auto value = yToValue (e.y);

        // locks: Shift pressed after the click keeps the time, Ctrl keeps the value
        if (e.mods.isShiftDown() && ! downMods.isShiftDown())
            tick = points[(std::size_t) dragPoint].tick;
        if (flmods::ctrl (e.mods) && ! flmods::ctrl (downMods))
            value = points[(std::size_t) dragPoint].value;

        edit ([i = dragPoint, tick, value] (Automation& x) {
            editedPoints (x)[(std::size_t) i].tick = tick;
            editedPoints (x)[(std::size_t) i].value = value;
        }, undonames::Action::pointMove);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        dragPoint = tensionPoint = -1;
        panning = false;
        updateCursor (e.mods);
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (flmods::ctrl (e.mods))
        {
            const auto anchor = xToTick (e.x);
            juce::ignoreUnused (anchor);
            const auto zoomed = juce::jlimit (4.0 / (4 * ppq), 600.0 / (4 * ppq), pixelsPerTick * gesture::wheelZoomFactor (wheel.deltaY, wheel.isSmooth));
            scroll = gesture::zoomAnchored (scroll, pixelsPerTick, zoomed, (double) juce::jmax (0, e.x - plotArea().getX()));
            pixelsPerTick = zoomed;
        }
        else
            scroll = juce::jmax (0.0, scroll - (wheel.deltaY + wheel.deltaX) * 300.0 / pixelsPerTick);

        repaint();
    }

    // issue #290 (round 190sv): a touchpad pinch zooms as Ctrl+wheel does, around the pointer
    void mouseMagnify (const juce::MouseEvent& e, float scale) override
    {
        const auto zoomed = juce::jlimit (4.0 / (4 * ppq), 600.0 / (4 * ppq), pixelsPerTick * gesture::pinchZoomFactor (scale));
        scroll = gesture::zoomAnchored (scroll, pixelsPerTick, zoomed, (double) juce::jmax (0, e.x - plotArea().getX()));
        pixelsPerTick = zoomed;
        repaint();
    }

private:
    juce::ModifierKeys downMods;

    juce::String valueText (float v) const
    {
        const auto* a = current();
        if (a != nullptr && a->lfo.on) // the LFO's amplitude
            return tr ("LFO amplitude") + " " + juce::String (juce::roundToInt (v * 100.0f)) + "%";
        return a != nullptr ? automationPointValueText (engine, a->target, v) : juce::String();
    }

    void showPointMenu (int point)
    {
        // FL's point menu [RES FLEngine EEACPointMenu; the look: the envelope editor's menu, shot fl-lp-point-menu]:
        // Delete, the Mode block, then Copy value / Paste value / Type in value...; LYNX's own commands follow
        const auto* a = current();
        const auto value = editedPoints (*a)[(std::size_t) point].value;
        juce::PopupMenu menu;
        // FL's header is the point's place in the clip, "Point 2/14" (live check 190cq, shot curves190bw-01)
        menu.addSectionHeader (automationPointMenuHeader (point, (int) editedPoints (*a).size()));
        menu.addItem (tr ("Delete"), editedPoints (*a).size() > 1, false, [this, point] {
            edit ([point] (Automation& x) {
                if (editedPoints (x).size() > 1)
                    eraseAutomationPoint (editedPoints (x), point);
            }, undonames::Action::pointDelete);
        });
        addAutomationModeItems (menu, automationPointMode (editedPoints (*a), point), point > 0,
                                [this, point] (int mode) { edit ([point, mode] (Automation& x) { setAutomationPointMode (editedPoints (x), point, mode); }, undonames::Action::pointCurve); });
        menu.addSeparator();
        menu.addItem (tr ("Copy value"), [value] { copiedAutomationValue() = value; });
        menu.addItem (tr ("Paste value"), copiedAutomationValue() >= 0.0f, false, [this, point] {
            edit ([point, v = copiedAutomationValue()] (Automation& x) {
                if (point < (int) editedPoints (x).size())
                    editedPoints (x)[(std::size_t) point].value = v;
            }, undonames::Action::pointMove);
        });
        menu.addItem (tr ("Type in value..."), [this, point] { typeValue (point); });
        menu.addSeparator();
        menu.addItem (tr ("Straight segment (reset the curve)"), [this, point] {
            edit ([point] (Automation& x) { setAutomationSegmentTension (editedPoints (x), point, 0.0f); }, undonames::Action::pointTension);
        });
        menu.addSubMenu (tr ("Whole curve"), curveMenu());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    void typeValue (int point)
    {
        const auto* a = current();
        typeAutomationPointValue (engine, automation, point, a != nullptr && a->lfo.on);
    }

    juce::PopupMenu curveMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (tr ("Scale the values into a range..."), [this] { rerange(); });
        menu.addItem (tr ("Flip the values upside down"), [this] {
            edit ([] (Automation& x) {
                for (auto& p : editedPoints (x))
                    p.value = 1.0f - p.value;
            });
        });
        menu.addItem (tr ("All segments straight"), [this] {
            edit ([] (Automation& x) {
                for (int i = 0; i < (int) editedPoints (x).size(); ++i)
                    setAutomationSegmentTension (editedPoints (x), i, 0.0f);
            });
        });
        return menu;
    }

    void rerange()
    {
        auto* window = new juce::AlertWindow (tr ("Scale the values into a range"), tr ("The lowest point goes to the minimum and the highest to the maximum (percent)."),
                                              juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("min", "0", tr ("Minimum"));
        window->addTextEditor ("max", "100", tr ("Maximum"));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result) {
                                     if (result != 1)
                                         return;
                                     const auto lo = juce::jlimit (0.0f, 1.0f, window->getTextEditorContents ("min").getFloatValue() / 100.0f);
                                     const auto hi = juce::jlimit (0.0f, 1.0f, window->getTextEditorContents ("max").getFloatValue() / 100.0f);
                                     edit ([lo, hi] (Automation& x) {
                                         if (editedPoints (x).empty())
                                             return;
                                         auto [mn, mx] = std::minmax_element (editedPoints (x).begin(), editedPoints (x).end(), [] (auto& a, auto& b) { return a.value < b.value; });
                                         const auto from = mn->value, span = mx->value - mn->value;
                                         for (auto& p : editedPoints (x))
                                             p.value = span > 1e-6f ? lo + (p.value - from) / span * (hi - lo) : lo;
                                     });
                                 }),
                                 true);
    }

    const Automation* current() const
    {
        const auto& song = engine.getSong();
        return automation >= 0 && automation < (int) song.automations.size() ? &song.automations[(std::size_t) automation] : nullptr;
    }

    // round 190yl (C-automation e93a4b): every point edit is a named undo step (FL's names in Pattern, Live's in
    // Clip-launch, core/UndoNames.h)
    void edit (const std::function<void (Automation&)>& fn, undonames::Action action = undonames::Action::automationEdit)
    {
        engine.editSong (action, [this, &fn] (Song& s) {
            if (automation >= 0 && automation < (int) s.automations.size())
                fn (s.automations[(std::size_t) automation]);
        });
    }

    juce::Rectangle<int> plotArea() const
    {
        return getLocalBounds().withTrimmedTop (tabRowHeight + 18).withTrimmedBottom (lfoBarHeight() + 4).reduced (8, 4);
    }

    // --- the LFO panel (FL's channel settings "LFO" panel and the editor's LFO button; REA round 177b) ---------------
    static constexpr int tabRowHeight = 24;
    static int editorCaptionWidth() { return 120; }
    int lfoBarHeight() const
    {
        const auto* a = current();
        return a != nullptr && a->lfo.on ? 44 + lfoArrowRow : 0;
    }

    void editLfo (const std::function<void (AutomationLfo&)>& fn)
    {
        edit ([&fn] (Automation& x) { fn (x.lfo); });
    }

    void addLfoKnob (const juce::String& name, const juce::String& shortName, double lo, double hi, double initial,
                     std::function<juce::String (double)> text, std::function<double (const AutomationLfo&)> get,
                     std::function<void (AutomationLfo&, double)> set, const juce::String& lfoHelp = {})
    {
        ui::ValueSpec spec;
        spec.name = name;
        spec.minimum = lo;
        spec.maximum = hi;
        spec.defaultValue = initial;
        spec.interval = 1.0;
        spec.toText = std::move (text);
        auto knob = std::make_unique<ctlui::Knob> (
            &engine, spec, [this, get] { const auto* a = current(); return a != nullptr ? get (a->lfo) : 0.0; },
            [this, set] (double v) { editLfo ([&set, v] (AutomationLfo& l) { set (l, v); }); });
        knob->shortName = shortName;
        // round 190yq (audit C-automation 911a61, UX-automation-C02): what each LFO knob does, in the hint bar
        if (lfoHelp.isNotEmpty())
            ui::setHint (*knob, lfoHelp, true); // (its name first: the title for screen readers stays "LFO speed"...)
        addChildComponent (*knob);
        lfoKnobs.push_back (knob.get());
        ownedKnobs.push_back (std::move (knob));
    }

    void buildLfoPanel()
    {
        lfoButton.setButtonText (tr ("LFO"));
        lfoButton.setClickingTogglesState (false);
        lfoButton.setTooltip (tr ("LFO mode: a waveform shapes the clip's value; the editor then edits the LFO's amplitude"));
        lfoButton.onClick = [this] { editLfo ([] (AutomationLfo& l) { l.on = ! l.on; }); };
        addAndMakeVisible (lfoButton);

        auto plain = [] (double v) { return juce::String ((int) v); };
        addLfoKnob (tr ("LFO speed"), tr ("SPD"), 512, 65536, 45819, [] (double v) {
                auto beats = 1.0 / AutomationLfo::cyclesPerBeat ((int) v);
                if (std::abs (beats - std::round (beats)) < 0.005) // (FL's speeds for whole beats land a hair off)
                    beats = std::round (beats);
                return beats >= 1.0 ? tr ("{0} beats", { juce::String (beats, beats < 10.0 ? 2 : 1) })
                                    : "1/" + juce::String (1.0 / beats, 1) + " " + tr ("beat");
            },
            [] (const AutomationLfo& l) { return (double) l.speed; }, [] (AutomationLfo& l, double v) { l.speed = (int) v; },
            tr ("LFO speed: how long one cycle of the waveform lasts, in beats of the song"));
        addLfoKnob (tr ("LFO tension"), tr ("TNS"), -128, 128, 0, plain, [] (const AutomationLfo& l) { return (double) l.tension; },
                    [] (AutomationLfo& l, double v) { l.tension = (int) v; }, tr ("LFO tension: how curved the waveform's slopes are (0: straight)"));
        addLfoKnob (tr ("LFO skew"), tr ("SKEW"), -128, 128, 0, plain, [] (const AutomationLfo& l) { return (double) l.skew; },
                    [] (AutomationLfo& l, double v) { l.skew = (int) v; }, tr ("LFO skew: moves the waveform's peak toward the start or the end of each cycle"));
        addLfoKnob (tr ("LFO pulse width"), tr ("PW"), -112, 112, 0, plain, [] (const AutomationLfo& l) { return (double) l.pulseWidth; },
                    [] (AutomationLfo& l, double v) { l.pulseWidth = (int) v; }, tr ("LFO pulse width: how much of each cycle the waveform stays up"));
        // FL's AMNT: the LFO's level (the clip's PHASE stays a passthrough value: FL shows no control for it)
        addLfoKnob (tr ("LFO amount"), tr ("AMNT"), -128, 128, 64, plain, [] (const AutomationLfo& l) { return (double) l.level; },
                    [] (AutomationLfo& l, double v) { l.level = (int) v; },
                    tr ("LFO amount: how far the LFO moves the value; below 0 the waveform is upside down"));

        mulButton.setButtonText (tr ("MUL"));
        mulButton.setTooltip (tr ("Multiply with envelope level (off: the LFO is added)"));
        mulButton.onClick = [this] { editLfo ([] (AutomationLfo& l) { l.add = ! l.add; }); };
        addChildComponent (mulButton);

        lfoOptions.setTooltip (tr ("LFO options"));
        lfoOptions.onClick = [this] {
            const auto* a = current();
            if (a == nullptr)
                return;
            const auto flags = a->lfo.flags;
            juce::PopupMenu menu;
            menu.addItem (tr ("Bipolar LFO tension"), true, (flags & 4) == 0, [this] { editLfo ([] (AutomationLfo& l) { l.flags ^= 4; }); });
            menu.addItem (tr ("Frozen LFO"), true, (flags & 8) != 0, [this] { // (FL sets the global phase with it)
                editLfo ([] (AutomationLfo& l) { l.flags = (l.flags & 8) != 0 ? (l.flags & ~8) : (l.flags | 8 | 2); });
            });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lfoOptions));
        };
        addChildComponent (lfoOptions);
    }

    void refreshLfoPanel()
    {
        const auto* a = current();
        const auto on = a != nullptr && a->lfo.on;
        lfoButton.setToggleState (on, juce::dontSendNotification);
        mulButton.setToggleState (a != nullptr && ! a->lfo.add, juce::dontSendNotification);
        if (on != lfoShown)
        {
            lfoShown = on;
            resized();
        }
        for (auto* k : lfoKnobs)
            k->repaint();
    }

    juce::ToggleButton lfoButton; // FL's "LFO" radio next to "Automation editor"
    static constexpr int lfoArrowRow = 16;
    LedToggle mulButton { "MUL" };
    juce::ArrowButton lfoOptions { "LFO options", 0.25f, theme::colour::textSecondary }; // FL's small arrow, pointing down
    std::vector<std::unique_ptr<ctlui::Knob>> ownedKnobs;
    std::vector<ctlui::Knob*> lfoKnobs;
    bool lfoShown = false;
    double tickToX (double tick) const { return plotArea().getX() + (tick - scroll) * pixelsPerTick; }
    double xToTick (double x) const { return juce::jmax (0.0, (x - plotArea().getX()) / pixelsPerTick + scroll); }
    float valueToY (float v) const { return (float) plotArea().getBottom() - v * (float) plotArea().getHeight(); }
    float yToValue (int y) const { return juce::jlimit (0.0f, 1.0f, (float) (plotArea().getBottom() - y) / (float) plotArea().getHeight()); }

    std::int64_t snap (double tick, bool on) const
    {
        const auto grid = on ? (double) ticksPerStep : 1.0;
        return (std::int64_t) std::round (tick / grid) * (std::int64_t) grid;
    }

    juce::Point<float> pointPosition (const AutomationPoint& p) const { return { (float) tickToX ((double) p.tick), valueToY (p.value) }; }
    // round 190pl (--demo, ID automationEditor): row 0 = point `column` (0 = the first); row 1 = the grid at 16th `column`
    // and the value `at` gives (a drag's end, a click that adds a point)
    juce::Rectangle<int> demoCellBounds (int row, int column) const override
    {
        const auto* a = current();
        if (a == nullptr)
            return {};
        const auto& points = editedPoints (*a);
        if (row == 0)
            return juce::isPositiveAndBelow (column, (int) points.size())
                       ? juce::Rectangle<float> (12.0f, 12.0f).withCentre (pointPosition (points[(std::size_t) column])).toNearestInt() : juce::Rectangle<int>();
        if (row == 1 && column >= 0)
        {
            const auto x = (float) tickToX ((double) column * ticksPerStep);
            const auto top = valueToY (1.0f), bottom = valueToY (0.0f);
            return juce::Rectangle<float> (x - 2.0f, juce::jmin (top, bottom), 4.0f, std::abs (bottom - top)).toNearestInt();
        }
        return {};
    }

    // round 165: the tension handle in the middle of segment i → i+1 (x < 0: too narrow to show one)
    juce::Point<float> handlePosition (int i) const
    {
        const auto* a = current();
        if (a == nullptr || i < 0 || i + 1 >= (int) editedPoints (*a).size())
            return { -1.0f, -1.0f };
        const auto p0 = pointPosition (editedPoints (*a)[(std::size_t) i]), p1 = pointPosition (editedPoints (*a)[(std::size_t) i + 1]);
        if (p1.x - p0.x < 20.0f)
            return { -1.0f, -1.0f };
        const auto mid = 0.5 * (double) (editedPoints (*a)[(std::size_t) i].tick + editedPoints (*a)[(std::size_t) i + 1].tick);
        return { 0.5f * (p0.x + p1.x), valueToY (curveAt (*a, mid)) };
    }

    int handleAt (juce::Point<float> pos) const
    {
        const auto* a = current();
        if (a == nullptr)
            return -1;
        for (int i = 0; i + 1 < (int) editedPoints (*a).size(); ++i)
            if (const auto h = handlePosition (i); h.x >= 0.0f && h.getDistanceFrom (pos) < 7.0f)
                return i;
        return -1;
    }

    int pointAt (juce::Point<float> pos) const
    {
        const auto* a = current();

        if (a == nullptr)
            return -1;

        for (int i = (int) editedPoints (*a).size() - 1; i >= 0; --i)
            if (pointPosition (editedPoints (*a)[(std::size_t) i]).getDistanceFrom (pos) < 8.0f)
                return i;

        return -1;
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        if (current() == nullptr) // automation removed: close
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Component> (getParentComponent())] {
                if (auto* w = dynamic_cast<juce::DocumentWindow*> (safe.getComponent()))
                    w->closeButtonPressed();
            });
            return;
        }

        if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
            w->setName (tr ("Automation - {0}", { lynx::utf8text::toJuce (current()->name) }));

        refreshLfoPanel();
        repaint();
    }

    // Round 190im (DE-124): the playhead moves on the shared display-rate ticker (ui/FrameTicker.h) instead of the editor's
    // own 30 Hz timer, which ran with the window open even while stopped and repainted the whole editor on every change.
    // Stopped, the ticker's shared idle poll asks this step (one atomic load) and nothing repaints; playing, only the
    // playhead's old and new columns are repainted.
    bool playheadStep()
    {
        // position within the automation, if one of its clips is under the cursor
        auto tick = -1.0;
        const auto& song = engine.getSong();
        const auto playing = engine.getTransport().playing.load (std::memory_order_relaxed);

        if (playing && song.mode == PlayMode::song && isShowing())
        {
            const auto position = engine.songPlayheadTicks() + engine.playheadAdvanceTicks();

            for (const auto& c : song.playlist)
                if (c.kind == ClipKind::automation && c.automation == automation && position >= (double) c.start && position < (double) c.end())
                    tick = position - (double) c.start + (double) c.offset;
        }
        // round 190ow (details DE-123): a clip its steps / notes start shows its playhead too, in Pattern mode as well
        if (playing && isShowing() && tick < 0.0 && rackauto::hasTriggers (song, automation))
        {
            const auto position = (song.mode == PlayMode::song ? engine.songPlayheadTicks() : engine.getTransport().positionTicks.load (std::memory_order_relaxed))
                                  + engine.playheadAdvanceTicks();
            tick = rackauto::triggeredAt (song, automation, position);
        }

        if (tick == playhead)
            return playing;
        const auto column = [this] (double t) {
            return t >= 0.0 ? juce::Rectangle<int> ((int) tickToX (t) - 2, 0, 5, getHeight()).getIntersection (plotArea().expanded (1))
                            : juce::Rectangle<int>();
        };
        const auto before = column (playhead);
        playhead = tick;
        const auto after = column (playhead);
        if (! before.isEmpty() && ! after.isEmpty() && std::abs (before.getX() - after.getX()) <= 5)
            repaint (before.getUnion (after));
        else
        {
            if (! before.isEmpty())
                repaint (before);
            if (! after.isEmpty())
                repaint (after);
        }
        return true;
    }

    AudioEngine& engine;
    int automation;
    double pixelsPerTick = 120.0 / (4 * ppq);
    double scroll = 0.0;
    int dragPoint = -1, hoverPoint = -1, tensionPoint = -1, hoverHandle = -1;
    ui::DragSongWatch dragWatch; // (round 190rw)
    std::uint64_t heldUid = 0;
    std::size_t heldCount = 0;
    bool panning = false;
    double panStart = 0.0;
    float tensionStart = 0.0f, tensionSign = 1.0f;
    double playhead = -1.0;
    ui::FrameTicker frames { *this, [this] (double) { return playheadStep(); } };
};

// --- Round 190tc (QUEUE-0.1.33 item 22, FL 2026): the automation clip window's "Target links" panel ----------------------
// FL's TargetLinksPanel (DFM TPluginForm › FuncSheet, 545 x 90, caption "Target links"; live check round 190tc raw/t1z, t2,
// t5stack, t9, ta1box, ta45, and 190rt's shot 310-fl-target-links-after-link): the caption, then a row of buttons — + "Add
// target links" (stays down: the controls tweaked meanwhile join the clip's targets; FL's notice "Add target links mode"
// first), x "Remove target link", the wrench "Edit target link" (the link's Remote control settings), "Locate target link
// parameter" (the control's window comes forward), "Animate target link parameter" (that and the control moves up and back,
// greyed while adding), "Convert target to events in the current pattern", "Select automation clips in the playlist" —
// and the list "<owner> - <control>" of the clip's targets (Automation::links; engine side core/ClipLinks.h). LYNX vectors.
} // namespace

std::function<void (const AutomationTarget&)>& locateTargetHandler()
{
    static std::function<void (const AutomationTarget&)> handler;
    return handler;
}

std::function<void (int)>& selectAutomationClipsHandler()
{
    static std::function<void (int)> handler;
    return handler;
}

std::vector<AutomationTarget> automationTargets (const Automation& a)
{
    std::vector<AutomationTarget> out;
    if (a.isLive())
        return out;
    if (a.links.empty())
    {
        if (a.target.kind != AutomationTargetKind::none)
            out.push_back (a.target);
        return out;
    }
    for (const auto& l : a.links)
        out.push_back (l.target);
    return out;
}

namespace
{
juce::File targetLinksSettings() { return platform::settingsFile ("target-links.txt"); }
bool addModeNoticeHidden() { return safewrite::loadTextLatest (targetLinksSettings()).contains ("hideAddModeNotice=1"); }

class TargetLinksPanel final : public juce::Component,
                               public ui::HintSource,
                               private juce::ChangeListener,
                               private juce::Timer
{
public:
    TargetLinksPanel (AudioEngine& e, int index) : engine (e), automation (index)
    {
        setComponentID ("targetLinks");
        engine.addChangeListener (this);
        refresh();
    }
    ~TargetLinksPanel() override { engine.removeChangeListener (this); }

    static constexpr int panelHeight = 90, captionHeight = 20, buttonWidth = 22, buttonsLeft = 76;
    enum Button { add, remove, edit, locate, animate, convert, select, buttonCount };

    juce::Rectangle<int> buttonBounds (int b) const { return { buttonsLeft + b * buttonWidth, 0, buttonWidth, captionHeight }; }
    juce::Rectangle<int> listBounds() const { return getLocalBounds().withTrimmedTop (captionHeight + 8).reduced (8, 0).withTrimmedBottom (7); }
    static constexpr int rowHeight = 18;

    const std::vector<AutomationTarget>& targets() const noexcept { return shown; }
    int selectedRow() const noexcept { return selected; }
    void selectRow (int row) { selected = juce::jlimit (-1, (int) shown.size() - 1, row); repaint(); }
    bool adding() const noexcept { return addMode; }
    bool animating() const noexcept { return wiggle.running; }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        g.setColour (colour::bg1.darker (0.15f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 3.0f);
        g.setColour (colour::bg0.brighter (0.25f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 3.0f, 1.0f);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::body));
        g.drawText (tr ("Target links"), 8, 0, buttonsLeft - 10, captionHeight, juce::Justification::centredLeft, true);
        for (int b = 0; b < buttonCount; ++b)
        {
            const auto r = buttonBounds (b).toFloat().reduced (2.0f, 1.0f);
            const auto enabled = buttonEnabled (b);
            const auto down = b == add && addMode;
            if (down) // FL: the + stays down, framed and lit
            {
                g.setColour (colour::accent.withAlpha (theme::alpha::wash));
                g.fillRoundedRectangle (r, 2.0f);
                g.setColour (colour::accent);
                g.drawRoundedRectangle (r, 2.0f, 1.0f);
            }
            else if (b == hoverButton && enabled)
            {
                g.setColour (colour::textPrimary.withAlpha (0.10f));
                g.fillRoundedRectangle (r, 2.0f);
            }
            const auto c = ! enabled ? colour::textDisabled : down ? colour::accent : colour::textPrimary.withAlpha (b == hoverButton ? 1.0f : 0.85f);
            icons::draw (g, iconOf (b), r.withSizeKeepingCentre (14.0f, 14.0f), c);
        }
        const auto list = listBounds();
        g.setColour (colour::bg0);
        g.fillRect (list);
        g.setColour (colour::bg0.brighter (0.3f));
        g.drawRect (list, 1);
        g.setFont (font (type::body));
        for (int i = 0; i < (int) names.size(); ++i)
        {
            const auto row = juce::Rectangle<int> (list.getX() + 1, list.getY() + 1 + i * rowHeight, list.getWidth() - 2, rowHeight);
            if (row.getBottom() > list.getBottom())
                break;
            if (i == selected)
            {
                g.setColour (juce::Colour (0xff1e5fa8)); // FL's selected row: a blue bar
                g.fillRect (row);
            }
            g.setColour (i == selected ? juce::Colours::white : colour::textPrimary);
            g.drawText (names[(std::size_t) i], row.withTrimmedLeft (4), juce::Justification::centredLeft, true);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto b = buttonAt (e.getPosition());
        if (b != hoverButton)
        {
            hoverButton = b;
            repaint (0, 0, getWidth(), captionHeight);
        }
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        hoverButton = -1;
        repaint (0, 0, getWidth(), captionHeight);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const auto b = buttonAt (e.getPosition()); b >= 0)
        {
            press (b);
            return;
        }
        const auto list = listBounds();
        if (list.contains (e.getPosition()))
        {
            const auto row = (e.y - list.getY() - 1) / rowHeight;
            if (row >= 0 && row < (int) shown.size())
            {
                selected = row;
                repaint();
            }
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (listBounds().contains (e.getPosition()) && selected >= 0)
            press (edit); // (a link's settings: FL's wrench)
    }

    ui::Hint hintAt (juce::Point<int> p) override
    {
        if (const auto b = buttonAt (p); b >= 0)
            return { tr (hintOf (b)) };
        if (listBounds().contains (p))
            return { tr ("Automation target links") };
        return {};
    }

    // FL's buttons, by number (also the self-test's way in)
    void press (int b)
    {
        if (! buttonEnabled (b))
            return;
        const auto target = selected >= 0 && selected < (int) shown.size() ? std::optional<AutomationTarget> (shown[(std::size_t) selected]) : std::nullopt;
        switch (b)
        {
            case add: setAddMode (! addMode); break;
            case remove:
                if (target)
                    engine.editSong ([a = automation, t = *target] (Song& s) { cliplinks::unlink (s, a, t); });
                break;
            case edit:
                if (target)
                    openRemoteControlSettings (engine, { *target });
                break;
            case locate:
                if (target && locateTargetHandler())
                    locateTargetHandler() (*target);
                break;
            case animate:
                if (target)
                {
                    if (locateTargetHandler())
                        locateTargetHandler() (*target);
                    startWiggle (*target);
                }
                break;
            case convert:
                if (target)
                    convertToEvents (*target);
                break;
            case select:
                if (selectAutomationClipsHandler())
                    selectAutomationClipsHandler() (automation);
                break;
            default: break;
        }
        repaint();
    }

    void setAddMode (bool on)
    {
        if (on == addMode)
            return;
        addMode = on;
        if (on)
        {
            ignored = engine.getLastTweaked (0);
            startTimerHz (15); // (only while adding or animating: no idle cost)
            if (! addModeNoticeHidden() && ! platform::testMode())
                showAddModeNotice();
        }
        else if (! wiggle.running)
            stopTimer();
        repaint();
    }

    // the control last moved while + is down joins the clip's targets (FL: "Tweak the parameters you want to link to that
    // automation"); one undo step each
    void takeTweaked()
    {
        const auto last = engine.getLastTweaked (0);
        if (! last || (ignored && *ignored == *last) || last->kind == AutomationTargetKind::none || last->kind == AutomationTargetKind::tempo
            || ! automationMoves (engine.getSong(), *last)) // (round 193d: the clip wouldn't move it)
            return;
        ignored = last;
        engine.editSong ([a = automation, t = *last] (Song& s) { cliplinks::link (s, a, t, false); });
    }

    // FL's notice the first time (TMsgForm "Add target links mode", its check mark, "Don't show this in the future")
    void showAddModeNotice()
    {
        auto* box = new juce::AlertWindow (tr ("Add target links mode"),
                                           tr ("Tweak the parameters you want to link to that automation. When you are done, click the + button again."),
                                           juce::MessageBoxIconType::NoIcon, this);
        auto* dontShow = new juce::ToggleButton (tr ("Don't show this in the future"));
        dontShow->setSize (300, 24);
        box->addCustomComponent (dontShow);
        box->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey), juce::KeyPress (juce::KeyPress::escapeKey));
        box->enterModalState (true, juce::ModalCallbackFunction::create ([box, dontShow] (int) {
            if (dontShow->getToggleState())
                safewrite::saveSetting (targetLinksSettings(), "hideAddModeNotice=1\n");
            delete dontShow;
        }), true);
    }

    // FL's Animate: the control moves up and back (live check: within ~0.4 s), from where it is, outside the undo history
    void startWiggle (const AutomationTarget& t)
    {
        const auto v = engine.currentTargetValue (t);
        if (v < 0.0f)
            return;
        wiggle = { true, t, v, juce::Time::getMillisecondCounterHiRes() };
        startTimerHz (60);
    }

    // FL's "Convert target to events in the current pattern" (round 190tc live check): the clip's values become the
    // target's events in the pattern open in the editors (Song::currentPattern), over the pattern's length from the clip's
    // first Playlist instance; one undo step
    void convertToEvents (const AutomationTarget& t);

    void timerCallback() override
    {
        if (addMode)
            takeTweaked();
        if (wiggle.running)
        {
            const auto ms = juce::Time::getMillisecondCounterHiRes() - wiggle.started;
            const auto up = wiggle.from > 0.8f ? -wiggleDepth : wiggleDepth;
            const auto k = ms < wiggleUpMs ? ms / wiggleUpMs : ms < wiggleMs ? 1.0 - (ms - wiggleUpMs) / (wiggleMs - wiggleUpMs) : 0.0;
            engine.applyTargetValues ({ { wiggle.target, juce::jlimit (0.0f, 1.0f, wiggle.from + up * (float) k) } });
            if (ms >= wiggleMs)
            {
                wiggle.running = false;
                if (! addMode)
                    stopTimer();
                else
                    startTimerHz (15);
            }
        }
    }

    void refresh()
    {
        const auto& song = engine.getSong();
        shown.clear();
        names.clear();
        if (automation >= 0 && automation < (int) song.automations.size())
            shown = automationTargets (song.automations[(std::size_t) automation]);
        for (const auto& t : shown)
            names.push_back (describeAutomationTarget (engine, t));
        selected = shown.empty() ? -1 : juce::jlimit (0, (int) shown.size() - 1, selected < 0 ? 0 : selected);
        repaint();
    }

private:
    static constexpr double wiggleMs = 400.0, wiggleUpMs = 120.0;
    static constexpr float wiggleDepth = 0.2f;

    static Icon iconOf (int b)
    {
        switch (b)
        {
            case add: return Icon::plus;
            case remove: return Icon::close;
            case edit: return Icon::wrench;
            case locate: return Icon::locate;
            case animate: return Icon::tweak;
            case convert: return Icon::graph;
            default: return Icon::capture;
        }
    }
    static const char* hintOf (int b)
    {
        switch (b) // (FL's hints, DFM TPluginForm)
        {
            case add: return TR_NOOP ("Add target links");
            case remove: return TR_NOOP ("Remove target link");
            case edit: return TR_NOOP ("Edit target link");
            case locate: return TR_NOOP ("Locate target link parameter");
            case animate: return TR_NOOP ("Animate target link parameter");
            case convert: return TR_NOOP ("Convert target to events in the current pattern");
            default: return TR_NOOP ("Select automation clips in the playlist");
        }
    }
    bool buttonEnabled (int b) const
    {
        const auto has = selected >= 0 && selected < (int) shown.size();
        switch (b)
        {
            case add: case select: return true;
            case animate: return has && ! addMode; // (FL greys it while adding)
            default: return has;
        }
    }
    int buttonAt (juce::Point<int> p) const
    {
        for (int b = 0; b < buttonCount; ++b)
            if (buttonBounds (b).contains (p))
                return b;
        return -1;
    }
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto& song = engine.getSong();
        if (automation >= (int) song.automations.size())
            return;
        const auto now = automationTargets (song.automations[(std::size_t) automation]);
        if (now != shown)
            refresh();
    }

    AudioEngine& engine;
    int automation;
    std::vector<AutomationTarget> shown;
    std::vector<juce::String> names;
    int selected = -1, hoverButton = -1;
    bool addMode = false;
    std::optional<AutomationTarget> ignored;
    struct Wiggle
    {
        bool running = false;
        AutomationTarget target;
        float from = 0.0f;
        double started = 0.0;
    } wiggle;
};

void TargetLinksPanel::convertToEvents (const AutomationTarget& t)
{
    const auto& song = engine.getSong();
    if (automation < 0 || automation >= (int) song.automations.size() || song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size())
        return;
    // FL 2026 (live check round 190tc, fl/c-conv.flp on Thief's CRASH REVERB): the clip's curve from its own start, read at
    // every tick to its last point, one event wherever the value changes (4,443 events over 109 bars), into the current
    // pattern; then FL's event editor for that target opens
    engine.editSong ([a = automation, t] (Song& s) {
        const auto& clip = s.automations[(std::size_t) a];
        auto& pattern = s.patterns[(std::size_t) s.currentPattern];
        std::int64_t end = 0;
        for (const auto& p : clip.points)
            end = std::max (end, (std::int64_t) p.tick);
        PatternEvents lane;
        lane.target = t;
        for (std::int64_t tick = 0; tick <= end; ++tick)
        {
            const auto v = std::clamp (clip.valueAt ((double) tick), 0.0f, 1.0f);
            if (lane.events.empty() || std::abs (lane.events.back().value - v) > 0.5f / 12800.0f)
                lane.events.push_back ({ tick, v });
        }
        auto it = std::find_if (pattern.events.begin(), pattern.events.end(), [&t] (const PatternEvents& e) { return e.target == t; });
        if (it != pattern.events.end())
            *it = std::move (lane);
        else
            pattern.events.push_back (std::move (lane));
    });
    openEventEditor (engine, t);
}

// The automation clip's window: FL's Automation editor, the Target links panel under it (round 190tc)
class AutomationClipPage final : public juce::Component
{
public:
    AutomationClipPage (AudioEngine& engine, int index) : editor (engine, index), links (engine, index)
    {
        setComponentID ("automationClipPage");
        addAndMakeVisible (editor);
        addAndMakeVisible (links);
        setSize (editor.getWidth(), editor.getHeight() + TargetLinksPanel::panelHeight + 8);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        links.setBounds (r.removeFromBottom (TargetLinksPanel::panelHeight + 4).withTrimmedBottom (4).reduced (8, 0));
        editor.setBounds (r);
    }
    int getIndex() const { return editor.getIndex(); }
    TargetLinksPanel& targetLinks() { return links; }

private:
    AutomationEditor editor;
    TargetLinksPanel links;
};

class AutomationWindow final : public juce::DocumentWindow
{
public:
    AutomationWindow (AudioEngine& engine, int index, const juce::String& title)
        : juce::DocumentWindow (title, theme::colour::bg1, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new AutomationClipPage (engine, index), true);
        setResizable (true, false);
        setResizeLimits (400, 200, 4000, 2000);
        centreWithSize (getWidth(), getHeight());
        dockOrKeepAbove (*this, true); // FL's docked plugin window (round 190ev)
    }

    int getIndex() const { return static_cast<AutomationClipPage*> (getContentComponent())->getIndex(); }
    AutomationClipPage& page() { return *static_cast<AutomationClipPage*> (getContentComponent()); }

    void closeButtonPressed() override;
};

std::vector<std::unique_ptr<AutomationWindow>>& windows()
{
    static std::vector<std::unique_ptr<AutomationWindow>> open;
    return open;
}

void AutomationWindow::closeButtonPressed()
{
    auto* self = this;
    juce::MessageManager::callAsync ([self] {
        auto& open = windows();
        open.erase (std::remove_if (open.begin(), open.end(), [self] (auto& w) { return w.get() == self; }), open.end());
    });
}
} // namespace

juce::String automationPointValueText (const AutomationTarget& target, float v)
{
    return target.kind == AutomationTargetKind::tempo ? juce::String (tempoFromValue (v), 2) + " BPM" : juce::String (v * 100.0f, 1) + "%";
}

juce::String automationPointValueText (AudioEngine& engine, const AutomationTarget& target, float v)
{
    // round 190yl (C-automation 8a95b6, K-feedback 6bba32): the target's own unit ("-6.0 dB", "L 25", "440 Hz") when its
    // control has one; the clip's own 0..100 % otherwise
    if (target.kind != AutomationTargetKind::tempo)
        if (const auto text = targetValueTextAt (engine, target, v); text.isNotEmpty())
            return text;
    return automationPointValueText (target, v);
}

float& copiedAutomationValue()
{
    static float value = -1.0f;
    return value;
}

AutomationPointMemory& automationPointMemory()
{
    static AutomationPointMemory memory;
    return memory;
}

juce::String automationPointMenuHeader (int point, int count)
{
    return tr ("Point {0}/{1}", { juce::String (point + 1), juce::String (count) });
}

void addAutomationModeItems (juce::PopupMenu& menu, int current, bool enabled, std::function<void (int)> pick)
{
    // FL's order [RES FLEngine TFruityLoopsMainForm.EEACPointMenu: PtCurve10Menu, 2, 0, 7, 11, 1, 8, 12, 9, 3, 4, 5, 6]
    static const int order[] = { flcurve::smooth, flcurve::hold, flcurve::singleCurve, flcurve::singleCurve2, flcurve::singleCurve3,
                                 flcurve::doubleCurve, flcurve::doubleCurve2, flcurve::doubleCurve3, flcurve::halfSine, flcurve::stairs,
                                 flcurve::smoothStairs, flcurve::pulse, flcurve::wave };
    menu.addSectionHeader (tr ("Mode"));
    for (const auto mode : order)
    {
        juce::PopupMenu::Item item (tr (flcurve::modeName (mode)));
        item.setEnabled (enabled);
        item.setTicked (mode == current);
        item.setAction ([pick, mode] {
            automationPointMemory().mode = mode;
            pick (mode);
        });
        menu.addItem (item);
    }
}

// FL's point menu [RES FLEngine TFruityLoopsMainForm.EEACPointMenu], then LYNX's own commands: the Playlist's clip and the
// Piano roll's lane (round 192c)
juce::PopupMenu automationPointMenu (AudioEngine& engine, int a, int point)
{
    const auto& song = engine.getSong();
    if (a < 0 || a >= (int) song.automations.size() || point < 0 || point >= (int) song.automations[(std::size_t) a].points.size())
        return {};
    const auto& automation = song.automations[(std::size_t) a];
    const auto value = automation.points[(std::size_t) point].value;
    juce::PopupMenu menu;
    menu.addSectionHeader (automationPointMenuHeader (point, (int) automation.points.size())); // FL: "Point 2/14"
    menu.addItem (tr ("Delete"), automation.points.size() > 1, false, [&engine, a, point] {
        engine.editSong ([a, point] (Song& s) {
            auto& points = s.automations[(std::size_t) a].points;
            if (points.size() > 1)
                eraseAutomationPoint (points.edit(), point);
        });
    });
    addAutomationModeItems (menu, automationPointMode (automation.points, point), point > 0, [&engine, a, point] (int mode) {
        engine.editSong ([a, point, mode] (Song& s) { setAutomationPointMode (s.automations[(std::size_t) a].points.edit(), point, mode); });
    });
    menu.addSeparator();
    menu.addItem (tr ("Copy value"), [value] { copiedAutomationValue() = value; });
    menu.addItem (tr ("Paste value"), copiedAutomationValue() >= 0.0f, false, [&engine, a, point] {
        engine.editSong ([a, point, v = copiedAutomationValue()] (Song& s) {
            auto& points = s.automations[(std::size_t) a].points;
            if (point < (int) points.size())
                points[(std::size_t) point].value = v;
        });
    });
    menu.addItem (tr ("Type in value..."), [&engine, a, point] { typeAutomationPointValue (engine, a, point); });
    menu.addSeparator();
    menu.addItem (tr ("Straight segment (reset the curve)"), point + 1 < (int) automation.points.size(), false, [&engine, a, point] {
        engine.editSong ([a, point] (Song& s) { setAutomationSegmentTension (s.automations[(std::size_t) a].points.edit(), point, 0.0f); });
    });
    menu.addItem (tr ("Edit points..."), [&engine, a] { openAutomationEditor (engine, a); });
    return menu;
}

void typeAutomationPointValue (AudioEngine& engine, int automation, int point, bool lfoAmplitude)
{
    const auto& song = engine.getSong();
    if (automation < 0 || automation >= (int) song.automations.size())
        return;
    const auto& a = song.automations[(std::size_t) automation];
    // round 190rx: in the editor's LFO mode the point is one of the LFO's amplitude points (FL's LFO tab edits those);
    // the dialog used to show, and write, the clip point with the same number
    const auto& points = lfoAmplitude ? a.lfo.amp : a.points.vec();
    if (point < 0 || point >= (int) points.size())
        return;
    const auto tempo = ! lfoAmplitude && a.target.kind == AutomationTargetKind::tempo;
    const auto value = points[(std::size_t) point].value;
    auto* window = new juce::AlertWindow (tr ("Point value"), tempo ? tr ("BPM") : tr ("Percent (0 to 100)"), juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("value", tempo ? juce::String (tempoFromValue (value), 2) : juce::String (value * 100.0f, 1));
    window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([&engine, automation, point, tempo, lfoAmplitude, window] (int result) {
                                 if (result != 1)
                                     return;
                                 const auto v = typedAutomationValue (window->getTextEditorContents ("value").toStdString(), tempo);
                                 if (! v) // (no number typed: nothing changes, as the knobs' own "Type in value..." does)
                                     return;
                                 engine.editSong ([automation, point, lfoAmplitude, v = *v] (Song& s) {
                                     if (automation >= (int) s.automations.size())
                                         return;
                                     auto& x = s.automations[(std::size_t) automation];
                                     auto& pts = lfoAmplitude ? x.lfo.amp : x.points.edit();
                                     if (point < (int) pts.size())
                                         pts[(std::size_t) point].value = v;
                                 });
                             }),
                             true);
}


juce::String describeAutomationTarget (AudioEngine& engine, const AutomationTarget& t)
{
    const auto& song = engine.getSong();
    const auto channelName = t.index >= 0 && t.index < (int) song.channels.size() ? nameOf (song.channels[(std::size_t) t.index].name) : juce::String ("?");
    const auto trackName = t.index >= 0 && t.index < (int) song.mixer.size() ? nameOf (song.mixer[(std::size_t) t.index].name) : juce::String ("?");

    switch (t.kind)
    {
        case AutomationTargetKind::channelVolume: return channelName + " - " + tr ("Volume");
        case AutomationTargetKind::channelPan: return channelName + " - " + tr ("Pan");
        case AutomationTargetKind::channelAdjust: // the Misc tab's Levels adjustment (round 190dz; FL's knob hints)
            return channelName + " - "
                   + (t.param == leveladjust::pan      ? tr ("Panning offset")
                      : t.param == leveladjust::volume ? tr ("Volume multiplier")
                      : t.param == leveladjust::modX   ? tr ("Modulation X offset")
                                                       : tr ("Modulation Y offset"));
        case AutomationTargetKind::mixerVolume: return trackName + " - " + tr ("Volume");
        case AutomationTargetKind::mixerPan: return trackName + " - " + tr ("Pan");
        case AutomationTargetKind::mixerStereo: return trackName + " - " + tr ("Stereo separation"); // (round 190zc)
        // round 190zh (a324c5): the track EQ's band quantities, FL's slot switch, the master pitch and the main swing
        case AutomationTargetKind::mixerEq:
        {
            const auto band = t.param % 3 == 0 ? tr ("Low") : t.param % 3 == 1 ? tr ("Mid") : tr ("High");
            const auto quantity = t.param / 3 == 0 ? tr ("Gain") : t.param / 3 == 1 ? tr ("Frequency") : tr ("Bandwidth");
            return trackName + " - " + tr ("EQ") + " " + band + " " + quantity;
        }
        case AutomationTargetKind::effectEnabled:
        {
            juce::String effect = "FX " + juce::String (t.slot + 1);
            if (t.index < (int) song.mixer.size() && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
                effect = utf8 (effectInfo (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].kind).name);
            return trackName + " - " + effect + " - " + tr ("Enabled");
        }
        case AutomationTargetKind::masterPitch: return tr ("Master pitch");
        case AutomationTargetKind::swing: return tr ("Swing");

        case AutomationTargetKind::channelParam:
            if (t.param == channelPitchParam) // (round 190py: the channel's PITCH knob, FL's channel parameter 4)
                return channelName + " - " + tr ("Pitch");
            [[fallthrough]];
        case AutomationTargetKind::effectParam:
        {
            juce::String param = tr ("Param {0}", { juce::String (t.param + 1) });

            if (midictl::isMidiParam (t.param))
                param = midiParamLabel (t.param);
            else if (auto* plugin = pluginFor (engine, t))
            {
                if (t.param >= 0 && t.param < plugin->getParameters().size())
                    param = plugin->getParameters()[t.param]->getName (40);
            }
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::controller
                     && (t.param == envelopeControllerModXParam || t.param == envelopeControllerModYParam))
                param = t.param == envelopeControllerModXParam ? tr ("Mod X") : tr ("Mod Y"); // (round 164f)
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::dashboard) // (round 165)
                param = nameOf (surface::outputName (song.channels[(std::size_t) t.index].patcher.surface, t.param));
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::voltage && t.param >= 0 && t.param < voltage::paramCount)
                param = voltageParamLabel (t.param);
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::sampler && t.param >= 0
                     && t.param < samplerparam::count) // (issue #12)
                param = tr (samplerparam::name (t.param));
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::slicex && slicex::automatable (t.param))
                param = utf8 (slicex::automationParams()[(std::size_t) (t.param - slicex::mVolume)].name.c_str()); // (round 190ti: FL's names)
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::synth && synthparam::valid (t.param)) // (issue #152)
            {
                const auto k = synthparam::indexOf (t.param);
                const auto knob = tr (synthparam::rangeOf (k).name);
                param = synthparam::oscOf (k) > 0 ? tr ("Osc {0}", { juce::String (synthparam::oscOf (k)) }) + " " + knob : knob;
            }
            else if (t.kind == AutomationTargetKind::channelParam && t.index >= 0 && t.index < (int) song.channels.size()
                     && song.channels[(std::size_t) t.index].instrument == InstrumentKind::midiOut && t.param >= 0
                     && t.param <= midiout::controlCount) // (round 167i)
            {
                const auto ms = midiout::stateOf (song.channels[(std::size_t) t.index].pluginState);
                const auto l = t.param == midiout::programParam ? std::string() : midiout::label (ms.controls[(std::size_t) (t.param - 1)]);
                param = t.param == midiout::programParam ? tr ("Patch") : l.empty() ? tr ("Control {0}", { juce::String (t.param) }) : utf8 (l.c_str());
            }
            else if (t.kind == AutomationTargetKind::effectParam && t.index < (int) song.mixer.size()
                     && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
            {
                const auto& info = effectInfo (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].kind);

                if (t.param >= 0 && t.param < (int) info.params.size())
                    param = utf8 (info.params[(std::size_t) t.param].name);
            }

            return (t.kind == AutomationTargetKind::channelParam ? channelName : trackName) + " - " + param;
        }

        case AutomationTargetKind::tempo: return tr ("Tempo");
        case AutomationTargetKind::crossfader: return tr ("Main") + " - " + tr ("Crossfade"); // (round 190kc: Live's Main › Mixer › Crossfade)
        case AutomationTargetKind::modulatorMacro: // (round 190ox: a Macro modulator's knob)
            return tr ("Modulator") + " - "
                   + (t.index >= 0 && t.index < (int) song.modulators.size() ? nameOf (song.modulators[(std::size_t) t.index].name) : tr ("Macro"));
        case AutomationTargetKind::vcaLevel: // (round 177a)
            return t.index >= 0 && t.index < (int) song.vcas.size() ? nameOf (song.vcas[(std::size_t) t.index].name) + " - " + tr ("VCA level")
                                                                   : tr ("VCA level");
        case AutomationTargetKind::mixerSend: // (issue #12)
        {
            const auto destination = t.slot >= 0 && t.slot < (int) song.mixer.size() ? nameOf (song.mixer[(std::size_t) t.slot].name) : juce::String ("?");
            return trackName + juce::String::fromUTF8 (" \xe2\x86\x92 ") + destination + " - " + (t.slot == 0 ? tr ("Level to Master") : tr ("Send level"));
        }
        case AutomationTargetKind::effectMix:
        {
            juce::String effect = "FX " + juce::String (t.slot + 1);
            if (t.index < (int) song.mixer.size() && t.slot >= 0 && t.slot < (int) song.mixer[(std::size_t) t.index].effects.size())
                effect = utf8 (effectInfo (song.mixer[(std::size_t) t.index].effects[(std::size_t) t.slot].kind).name);
            return trackName + " - " + effect + " - " + tr ("Mix");
        }
        case AutomationTargetKind::none: break;
    }

    return tr ("(no target)");
}

juce::String targetValueTextAt (AudioEngine& engine, const AutomationTarget& target, float value)
{
    value = juce::jlimit (0.0f, 1.0f, value);
    if (target.kind == AutomationTargetKind::channelParam && target.param == channelPitchParam) // (round 190py)
    {
        const auto& song = engine.getSong();
        if (target.index < 0 || target.index >= (int) song.channels.size())
            return {};
        const auto cents = juce::roundToInt (channelPitchSemitones (song.channels[(std::size_t) target.index], value) * 100.0f);
        return (cents > 0 ? "+" : "") + juce::String (cents) + " " + tr ("cents");
    }
    // Slicex's masters (round 190ti): as its editor shows them
    if (const auto& song = engine.getSong(); target.kind == AutomationTargetKind::channelParam && target.index >= 0
        && target.index < (int) song.channels.size() && song.channels[(std::size_t) target.index].instrument == InstrumentKind::slicex
        && slicex::automatable (target.param))
    {
        const auto raw = slicex::rawFromValue (target.param, value);
        switch (target.param)
        {
            case slicex::mVolume: return juce::String (std::lround (slicex::masterVolume (raw) * 100.0f)) + "%";
            case slicex::mRandom: return juce::String (std::lround (raw * 100.0 / 256.0)) + "%";
            case slicex::mLfo: return juce::String (std::lround (raw * 100.0 / 128.0)) + "%";
            case slicex::mPitch: return (raw > 0 ? "+" : "") + juce::String (raw) + " " + tr ("cents");
            default: return juce::String (std::lround ((raw - 256) * 100.0 / 256.0)) + "%";
        }
    }
    if (target.kind == AutomationTargetKind::channelParam || target.kind == AutomationTargetKind::effectParam)
    {
        if (midictl::isMidiParam (target.param))
            return juce::String (juce::roundToInt (value * 127.0f));
        if (auto* plugin = pluginFor (engine, target))
        {
            if (target.param < 0 || target.param >= plugin->getParameters().size())
                return {};
            auto* p = plugin->getParameters()[target.param];
            auto text = p->getText (value, 40).trim();
            if (text.isNotEmpty())
                if (const auto label = p->getLabel().trim(); label.isNotEmpty() && ! text.endsWith (label))
                    text << " " << label;
            return text;
        }
    }
    return lynx::utf8text::toJuce (lasttweak::valueText (engine.getSong(), target, value));
}

juce::String describeTargetValue (AudioEngine& engine, const AutomationTarget& target)
{
    const auto value = engine.currentTargetValue (target);
    if (value < 0.0f)
        return {};
    if (target.kind == AutomationTargetKind::channelParam || target.kind == AutomationTargetKind::effectParam)
    {
        if (midictl::isMidiParam (target.param))
            return juce::String (juce::roundToInt (value * 127.0f));
        if (auto* plugin = pluginFor (engine, target))
        {
            if (target.param < 0 || target.param >= plugin->getParameters().size())
                return {};
            auto* p = plugin->getParameters()[target.param];
            auto text = p->getCurrentValueAsText().trim();
            if (text.isEmpty())
                text = juce::String (value * 100.0f, 1) + "%";
            else if (const auto label = p->getLabel().trim(); label.isNotEmpty() && ! text.endsWith (label))
                text << " " << label;
            return text;
        }
    }
    const auto text = lasttweak::valueText (engine.getSong(), target, value);
    return text.empty() ? juce::String (juce::roundToInt (value * 100.0f)) + "%" : lynx::utf8text::toJuce (text);
}

namespace
{
float valueToAutomate (AudioEngine& engine, const AutomationTarget& target)
{
    auto value = engine.getSong().targetValue (target);

    if (midictl::isMidiParam (target.param) && (target.kind == AutomationTargetKind::channelParam || target.kind == AutomationTargetKind::effectParam))
        value = midiControlValue (engine, target);
    else if (auto* plugin = pluginFor (engine, target); plugin != nullptr && target.param >= 0 && target.param < plugin->getParameters().size())
        value = plugin->getParameters()[target.param]->getValue();
    return value;
}
} // namespace

void createAutomationClip (AudioEngine& engine, const AutomationTarget& target)
{
    const auto value = valueToAutomate (engine, target);
    if (value < 0.0f)
        return;

    addAutomationClip (engine, target, describeAutomationTarget (engine, target).toStdString(), value);
}

LastTweakedItem automateLastTweakedItem (AudioEngine& engine, const AutomationTarget& owner)
{
    const auto onSlot = [] (const AutomationTarget& t) {
        return t.kind == AutomationTargetKind::effectParam || t.kind == AutomationTargetKind::effectMix
               || t.kind == AutomationTargetKind::effectEnabled; // (round 193d: its on / off switch)
    };
    const auto onChannel = [] (const AutomationTarget& t) {
        return t.kind == AutomationTargetKind::channelVolume || t.kind == AutomationTargetKind::channelPan
               || t.kind == AutomationTargetKind::channelParam || t.kind == AutomationTargetKind::channelAdjust;
    };
    const auto last = engine.getLastTweaked();
    if (! last || last->index != owner.index
        || ! (onSlot (owner) ? onSlot (*last) && last->slot == owner.slot : onChannel (owner) && onChannel (*last)))
        return { tr ("Automation for last tweaked parameter"), nullptr };
    const auto text = tr ("Automation for last tweaked parameter ({0})", { describeAutomationTarget (engine, *last) });
    if (! automationMoves (engine.getSong(), *last)) // round 193d: it can be linked, a clip would do nothing
        return { text, nullptr };
    return { text, [&engine, t = *last] { createAutomationClip (engine, t); } };
}

void createAutomationLane (AudioEngine& engine, const AutomationTarget& target, int track)
{
    const auto value = valueToAutomate (engine, target);
    if (value < 0.0f)
        return;

    const auto name = describeAutomationTarget (engine, target).toStdString();
    int placed = -1;
    engine.editSong ([&] (Song& s) {
        placed = track >= 0 ? track : autolanes::trackFor (s, target);
        if (autolanes::addLane (s, placed, target, name, value) < 0)
            placed = -1;
    });
    if (placed >= 0)
        ui::postHint ({ tr ("Automation lane added under {0}", { tr ("Track {0}", { juce::String (placed + 1) }) }), lynx::utf8text::toJuce (name) }, 3000);
        howto::windowShown (howto::Window::automation, nullptr); // (round 190qx: the one-time tip)
}

namespace
{
// Issue #594 (round 194t; core/AutomationCreate.h): FL opens no window when it makes an automation clip; it shows the clip
// in the Playlist. The editor still opens when the LYNX extra asks for it, and for a clip linked to nothing yet.
void showCreatedAutomation (AudioEngine& engine, int automation, bool linked)
{
    if (automation < 0 || automation >= (int) engine.getSong().automations.size())
        return;
    if (autocreate::opensEditor() || ! linked)
        openAutomationEditor (engine, automation);
    else if (autocreate::reveal)
        autocreate::reveal (automation);
}
} // namespace

void addAutomationClip (AudioEngine& engine, const AutomationTarget& target, const std::string& name, float value)
{
    // FL's placement (round 177b, REA FUN_01191a50): the time selection, else the playback position (Options › General
    // "Create automation clips at the playback position", Song mode) or the song start; the first free track
    const auto playTick = engine.getSong().mode == PlayMode::song ? (std::int64_t) engine.getTransport().positionTicks.load() : 0;
    engine.editSong ([&] (Song& s) { prefx::appendAutomationClip (s, target, name, value, autoclipplace::atPlayback(), playTick); });

    showCreatedAutomation (engine, (int) engine.getSong().automations.size() - 1, target.kind != AutomationTargetKind::none);
}

juce::String preFxVolumeItemText (const AudioEngine& engine, const AutomationTarget& target)
{
    if (target.kind == AutomationTargetKind::mixerVolume)
        return tr ("Create pre-FX volume automation");
    // a channel's Volume knob: the pre-FX volume of the mixer track it plays into (named, as other channels may play there)
    const auto& song = engine.getSong();
    if (target.kind == AutomationTargetKind::channelVolume && target.index >= 0 && target.index < (int) song.channels.size())
        if (const auto insert = song.channels[(std::size_t) target.index].mixerTrack; insert > 0 && insert < (int) song.mixer.size())
            return tr ("Create pre-FX volume automation ({0})", { nameOf (song.mixer[(std::size_t) insert].name) });
    return {};
}

int preFxVolumeTrackOf (const AudioEngine& engine, const AutomationTarget& target)
{
    const auto& song = engine.getSong();
    if (target.kind == AutomationTargetKind::mixerVolume)
        return target.index >= 0 && target.index < (int) song.mixer.size() ? target.index : -1;
    if (target.kind == AutomationTargetKind::channelVolume && target.index >= 0 && target.index < (int) song.channels.size())
        if (const auto insert = song.channels[(std::size_t) target.index].mixerTrack; insert > 0 && insert < (int) song.mixer.size())
            return insert;
    return -1;
}

int createPreFxVolumeAutomation (AudioEngine& engine, int track)
{
    // issue #315 (round 190y1, LYNX extra; core/PreFxVolume.h): Fruity Balance in slot 1 + "Create automation clip" on its
    // Volume, as ONE undo step (a structural edit: effects may move down a slot, their live settings go into the step)
    const auto& song = engine.getSong();
    if (track < 0 || track >= (int) song.mixer.size())
        return -1;
    const auto trackName = nameOf (song.mixer[(std::size_t) track].name);
    const auto name = (trackName + " - " + tr ("Pre-FX volume")).toStdString();
    const auto playTick = song.mode == PlayMode::song ? (std::int64_t) engine.getTransport().positionTicks.load() : 0;
    prefx::Created made;
    engine.editSongStructural ([&] (Song& s) { made = prefx::create (s, track, name, autoclipplace::atPlayback(), playTick); });
    if (made.automation < 0)
    {
        ui::postHint ({ tr ("Create pre-FX volume automation"), tr ("{0} has no free effect slot for Fruity Balance.", { trackName }) }, 4000);
        return -1;
    }
    const auto slot = juce::String (mixerops::effectRows (engine.getSong().mixer[(std::size_t) track].effects)[(std::size_t) made.balance.slot] + 1);
    ui::postHint ({ tr ("Pre-FX volume"),
                    made.balance.shifted ? tr ("Fruity Balance put in slot 1 of {0}; the effects that were there moved down one slot. Its Volume is automated before every other effect.", { trackName })
                    : made.balance.added ? tr ("Fruity Balance put in slot 1 of {0}. Its Volume is automated before every other effect.", { trackName })
                                         : tr ("The Fruity Balance in slot {0} of {1} is automated before every other effect.", { slot, trackName }) },
                  5000);
    showCreatedAutomation (engine, made.automation, true);
    return made.automation;
}

void createUnlinkedAutomationClip (AudioEngine& engine)
{
    // (FL's "Automation Clip" generator: a clip linked to nothing yet; link it with its editor's / the control's menu)
    addAutomationClip (engine, AutomationTarget {}, "Automation Clip", 0.5f); // (FL's plugin name)
}

void openAutomationEditor (AudioEngine& engine, int index)
{
    if (index < 0 || index >= (int) engine.getSong().automations.size())
        return;

    for (auto& w : windows())
        if (w->getIndex() == index)
        {
            w->toFront (true);
            return;
        }

    windows().push_back (std::make_unique<AutomationWindow> (
        engine, index, tr ("Automation - {0}", { nameOf (engine.getSong().automations[(std::size_t) index].name) })));
}

juce::Component* targetLinksPanelOf (int automation)
{
    for (auto& w : windows())
        if (w->getIndex() == automation)
            return &w->page().targetLinks();
    return nullptr;
}

TargetLinksState targetLinksState (int automation)
{
    for (auto& w : windows())
        if (w->getIndex() == automation)
        {
            auto& panel = w->page().targetLinks();
            return { (int) panel.targets().size(), panel.selectedRow(), panel.adding(), panel.animating() };
        }
    return {};
}

bool pressTargetLinksButton (int automation, int button, int row)
{
    for (auto& w : windows())
        if (w->getIndex() == automation)
        {
            auto& panel = w->page().targetLinks();
            if (row >= 0)
                panel.selectRow (row);
            panel.press (button);
            return true;
        }
    return false;
}

void closeAutomationEditors()
{
    windows().clear();
    closeModulators();
}

std::unique_ptr<juce::Component> makeAutomationEditor (AudioEngine& engine, int automation)
{
    return std::make_unique<AutomationEditor> (engine, automation);
}

// --- modulators (round 177b; LYNX's own, relative: docs/analise/REA_rodada177b.md slice 4) ------------------------
// Round 190ox (stage 2, research 190oe P9): every kind (LFO, envelope follower, ADSR envelope, steps, random, macro,
// keytrack, velocity), placed on a channel or an insert, hosted plugins' parameters as targets, drag-to-assign from a
// row's handle, Assign mode (drag a knob to set the depth), the knobs' rings (ui/ModRing.h).
namespace
{
const char* const modShapeNames[] = { TR_NOOP ("Sine"), TR_NOOP ("Triangle"), TR_NOOP ("Saw up"), TR_NOOP ("Saw down"),
                                      TR_NOOP ("Square"), TR_NOOP ("Random"), TR_NOOP ("Smooth random") };
const char* const modKindNames[] = { TR_NOOP ("LFO"),   TR_NOOP ("Envelope follower"), TR_NOOP ("ADSR envelope"), TR_NOOP ("Steps"),
                                     TR_NOOP ("Random"), TR_NOOP ("Macro"),            TR_NOOP ("Keytrack"),      TR_NOOP ("Velocity") };
static_assert (std::size (modKindNames) == (std::size_t) modKindCount);
// a new modulator's name (data, as "LFO 1": not translated)
const char* const modBaseNames[] = { "LFO", "Follower", "Envelope", "Steps", "Random", "Macro", "Keytrack", "Velocity" };
// the synced rates offered (quarter notes per cycle / per step)
constexpr double modRates[] = { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 };

juce::String modRateText (double beats)
{
    if (beats >= 4.0)
        return tr ("{0} bar(s)", { juce::String (beats / 4.0, beats / 4.0 == std::floor (beats / 4.0) ? 0 : 2) });
    return "1/" + juce::String (juce::roundToInt (4.0 / beats));
}

juce::String nextModulatorName (const Song& song, ModKind kind = ModKind::lfo)
{
    for (int n = 1;; ++n)
    {
        const auto name = std::string (modBaseNames[(int) kind]) + " " + std::to_string (n);
        if (std::none_of (song.modulators.begin(), song.modulators.end(), [&name] (const Modulator& m) { return m.name == name; }))
            return juce::String (name);
    }
}

// where a new modulator for `t` sits: the channel or the insert the control belongs to
AutomationTarget hostFor (const AutomationTarget& t)
{
    switch (t.kind)
    {
        case AutomationTargetKind::channelVolume:
        case AutomationTargetKind::channelPan:
        case AutomationTargetKind::channelParam:
        case AutomationTargetKind::channelAdjust: return { AutomationTargetKind::channelVolume, t.index, 0, 0 };
        case AutomationTargetKind::mixerVolume:
        case AutomationTargetKind::mixerPan:
        case AutomationTargetKind::mixerStereo: // (round 190zc)
        case AutomationTargetKind::effectEnabled: // (round 190zh)
        case AutomationTargetKind::mixerEq:
        case AutomationTargetKind::effectParam:
        case AutomationTargetKind::effectMix:
        case AutomationTargetKind::mixerSend: return { AutomationTargetKind::mixerVolume, t.index, 0, 0 };
        case AutomationTargetKind::masterPitch:
        case AutomationTargetKind::swing:
        case AutomationTargetKind::tempo:
        case AutomationTargetKind::vcaLevel:
        case AutomationTargetKind::crossfader:
        case AutomationTargetKind::modulatorMacro:
        case AutomationTargetKind::none: break;
    }
    return {};
}

juce::String insertLabel (const Song& song, int t)
{
    if (t == 0)
        return tr ("Master");
    const auto name = t > 0 && t < (int) song.mixer.size() ? nameOf (song.mixer[(std::size_t) t].name) : juce::String();
    return name.isNotEmpty() ? name : tr ("Insert {0}", { juce::String (t) });
}

juce::String channelLabel (const Song& song, int c)
{
    return c >= 0 && c < (int) song.channels.size() ? nameOf (song.channels[(std::size_t) c].name) : juce::String ("?");
}

juce::String placeName (const Song& song, const AutomationTarget& host)
{
    if (host.kind == AutomationTargetKind::channelVolume)
        return channelLabel (song, host.index);
    if (host.kind == AutomationTargetKind::mixerVolume)
        return insertLabel (song, host.index);
    return tr ("Not placed");
}

// the route a menu or a drop makes: 25 %, a hosted plugin's base from its value now
ModRoute newRoute (AudioEngine& engine, const AutomationTarget& target)
{
    ModRoute r { target, 0.25f };
    if (Modulator::isHostedTarget (engine.getSong(), target))
        r.base = juce::jlimit (0.0f, 1.0f, engine.currentTargetValue (target));
    return r;
}

ui::ValueSpec msSpec (const juce::String& name, double maximum, double def)
{
    ui::ValueSpec s;
    s.name = name;
    s.minimum = 0.0;
    s.maximum = maximum;
    s.defaultValue = def;
    s.pixelsForRange = 200.0;
    s.toText = [] (double v) { return v < 1000.0 ? juce::String (v, v < 10.0 ? 1 : 0) + " ms" : juce::String (v / 1000.0, 2) + " s"; };
    return s;
}

ui::ValueSpec pctSpec (const juce::String& name, double def)
{
    ui::ValueSpec s;
    s.name = name;
    s.minimum = 0.0;
    s.maximum = 100.0;
    s.defaultValue = def;
    s.interval = 1.0;
    s.toText = [] (double v) { return juce::String ((int) std::lround (v)) + "%"; };
    return s;
}

// the row's grip: drag it onto a knob to route the modulator there
class ModHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ModHandle (AudioEngine& e) : engine (e) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    int index = -1;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (3.0f);
        g.setColour (dragging || isMouseOver() ? modring::colour() : theme::colour::textSecondary);
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
                g.fillEllipse (r.getCentreX() - 4.0f + col * 6.0f, r.getCentreY() - 7.0f + row * 6.0f, 2.5f, 2.5f);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging && e.getDistanceFromDragStart() > 4)
        {
            dragging = true;
            repaint();
        }
        if (dragging)
        {
            const auto over = modring::targetUnder (e.getScreenPosition());
            ui::postHint ({ over ? describeAutomationTarget (engine, *over) : tr ("Drop it on a LYNX knob to modulate it"), {} }, 600);
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! std::exchange (dragging, false))
            return;
        repaint();
        const auto target = modring::targetUnder (e.getScreenPosition());
        if (! target)
            return;
        if (modring::assign (index, *target))
            ui::postHint ({ tr ("Modulated: {0}", { describeAutomationTarget (engine, *target) }), {} }, 2500);
        else if (! Modulator::canModulate (engine.getSong(), *target))
            ui::postHint ({ tr ("This control can't be modulated: pick another one"), describeAutomationTarget (engine, *target) }, 2500);
    }

private:
    AudioEngine& engine;
    bool dragging = false;
};

// one modulator: the head (grip, name, kind, where it sits, Assign, delete), its settings with a picture, its routes
// (target, base for a hosted plugin, depth, remove)
class ModulatorRow final : public juce::Component
{
public:
    ModulatorRow (AudioEngine& e, int i) : engine (e), index (i), handle (e)
    {
        handle.index = i;
        handle.setTooltip (tr ("Drag onto a knob to modulate it"));
        addAndMakeVisible (handle);
        name.onClick = [this] { rename(); };
        name.setTooltip (tr ("Rename"));
        addAndMakeVisible (name);
        host.setTooltip (tr ("Where the modulator sits"));
        host.onChange = [this] {
            const auto id = host.getSelectedId();
            AutomationTarget t;
            if (id >= hostInsertBase)
                t = { AutomationTargetKind::mixerVolume, id - hostInsertBase, 0, 0 };
            else if (id >= hostChannelBase)
                t = { AutomationTargetKind::channelVolume, id - hostChannelBase, 0, 0 };
            edit ([t] (Modulator& m) { m.host = t; });
        };
        addAndMakeVisible (host);
        assign.setButtonText (tr ("Assign"));
        assign.setComponentID ("modulators.assign." + juce::String (index)); // (round 190pg: --demo)
        assign.setTooltip (tr ("Assign mode: drag any LYNX knob to set this modulator's depth on it (click again to stop)"));
        assign.setColour (juce::TextButton::buttonOnColourId, modring::colour().withAlpha (0.55f));
        assign.onClick = [this] {
            modring::setArmed (modring::armed() == index ? -1 : index);
            refresh();
        };
        addAndMakeVisible (assign);

        for (int s = 0; s < (int) std::size (modShapeNames); ++s)
            shape.addItem (tr (modShapeNames[s]), s + 1);
        shape.onChange = [this] { edit ([v = shape.getSelectedId() - 1] (Modulator& m) { m.shape = (ModShape) juce::jlimit (0, 6, v); }); };
        shape.setTooltip (tr ("Shape"));
        addChildComponent (shape);
        sync.setButtonText (tr ("Sync"));
        sync.setTooltip (tr ("Tempo-synced (off: a rate in Hz)"));
        sync.setColour (juce::TextButton::buttonOnColourId, theme::colour::accent.withAlpha (theme::alpha::line));
        sync.onClick = [this] { edit ([] (Modulator& m) { m.sync = ! m.sync; }); };
        addChildComponent (sync);
        for (int r = 0; r < (int) std::size (modRates); ++r)
            rate.addItem (modRateText (modRates[r]), r + 1);
        rate.onChange = [this] {
            if (const auto id = rate.getSelectedId(); id > 0)
                edit ([v = modRates[id - 1]] (Modulator& m) { m.beats = v; });
        };
        addChildComponent (rate);
        for (int n = 1; n <= 32; ++n)
            stepCount.addItem (juce::String (n), n);
        stepCount.setTooltip (tr ("Steps"));
        stepCount.onChange = [this] {
            const auto n = juce::jlimit (1, 32, stepCount.getSelectedId());
            edit ([n] (Modulator& m) { m.steps.resize ((std::size_t) n, 0.0f); });
        };
        addChildComponent (stepCount);
        source.onChange = [this] {
            const auto id = source.getSelectedId();
            const auto* m = mod();
            if (m == nullptr || id <= 0)
                return;
            AutomationTarget t;
            if (id >= 2)
                t = { m->kind == ModKind::follower ? AutomationTargetKind::mixerVolume : AutomationTargetKind::channelVolume, id - 2, 0, 0 };
            edit ([t] (Modulator& x) { x.input = t; });
        };
        addChildComponent (source);
        unipolar.setButtonText (tr ("0..1"));
        unipolar.setTooltip (tr ("Unipolar: the modulator moves the value one way only (off: both ways)"));
        unipolar.setColour (juce::TextButton::buttonOnColourId, theme::colour::accent.withAlpha (theme::alpha::line));
        unipolar.onClick = [this] { edit ([] (Modulator& m) { m.unipolar = ! m.unipolar; }); };
        addChildComponent (unipolar);
        remove.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
        remove.setTooltip (tr ("Delete the modulator"));
        remove.onClick = [this] {
            if (modring::armed() == index)
                modring::setArmed (-1);
            engine.editSong ([i = index] (Song& s) { s.removeModulator (i); });
        };
        addAndMakeVisible (remove);

        ui::ValueSpec hzSpec;
        hzSpec.name = tr ("Rate");
        hzSpec.minimum = 0.01;
        hzSpec.maximum = 20.0;
        hzSpec.defaultValue = 1.0;
        hzSpec.toText = [] (double v) { return juce::String (v, v < 1.0 ? 2 : 1) + " Hz"; };
        hz = knob (hzSpec, [] (const Modulator& m) { return m.hz; }, [] (Modulator& m, double v) { m.hz = v; });
        ui::ValueSpec phaseSpec;
        phaseSpec.name = tr ("Phase");
        phaseSpec.minimum = 0.0;
        phaseSpec.maximum = 359.0;
        phaseSpec.interval = 1.0;
        phaseSpec.toText = [] (double v) { return juce::String ((int) v) + juce::String::fromUTF8 ("\xc2\xb0"); };
        phase = knob (phaseSpec, [] (const Modulator& m) { return m.phase * 360.0; }, [] (Modulator& m, double v) { m.phase = (float) (v / 360.0); });
        attack = knob (msSpec (tr ("Attack"), 2000.0, 10.0), [] (const Modulator& m) { return (double) m.attack; }, [] (Modulator& m, double v) { m.attack = (float) v; });
        decay = knob (msSpec (tr ("Decay"), 5000.0, 300.0), [] (const Modulator& m) { return (double) m.decay; }, [] (Modulator& m, double v) { m.decay = (float) v; });
        sustain = knob (pctSpec (tr ("Sustain"), 60.0), [] (const Modulator& m) { return m.sustain * 100.0; }, [] (Modulator& m, double v) { m.sustain = (float) (v / 100.0); });
        release = knob (msSpec (tr ("Release"), 5000.0, 250.0), [] (const Modulator& m) { return (double) m.release; }, [] (Modulator& m, double v) { m.release = (float) v; });
        ui::ValueSpec gainSpec;
        gainSpec.name = tr ("Gain");
        gainSpec.minimum = -24.0;
        gainSpec.maximum = 24.0;
        gainSpec.defaultValue = 0.0;
        gainSpec.toText = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };
        gain = knob (gainSpec, [] (const Modulator& m) { return (double) m.gain; }, [] (Modulator& m, double v) { m.gain = (float) v; });
        glide = knob (pctSpec (tr ("Glide"), 0.0), [] (const Modulator& m) { return m.glide * 100.0; }, [] (Modulator& m, double v) { m.glide = (float) (v / 100.0); });
        smooth = knob (pctSpec (tr ("Smooth"), 0.0), [] (const Modulator& m) { return m.smooth * 100.0; }, [] (Modulator& m, double v) { m.smooth = (float) (v / 100.0); });
        auto macroSpec = pctSpec (tr ("Macro"), 0.0);
        macroSpec.target = AutomationTarget { AutomationTargetKind::modulatorMacro, index, 0, 0 }; // (automatable, linkable)
        macroSpec.interval = 0.0;
        // (the knob shows the song's value: an automation of it moves the targets, not this knob)
        macro = knob (macroSpec, [] (const Modulator& m) { return m.macro * 100.0; }, [] (Modulator& m, double v) { m.macro = (float) (v / 100.0); });
        refresh();
    }

    static constexpr int headHeight = 34, controlHeight = 60, routeHeight = 52;
    int wantedHeight() const
    {
        const auto* m = mod();
        return headHeight + controlHeight + routeHeight * juce::jmax (1, m != nullptr ? (int) m->routes.size() : 0) + 8;
    }

    void refresh()
    {
        const auto* m = mod();
        if (m == nullptr)
            return;
        const auto& song = engine.getSong();
        name.setButtonText (lynx::utf8text::toJuce (m->name));
        assign.setToggleState (modring::armed() == index, juce::dontSendNotification);
        shape.setSelectedId ((int) m->shape + 1, juce::dontSendNotification);
        sync.setToggleState (m->sync, juce::dontSendNotification);
        unipolar.setToggleState (m->unipolar, juce::dontSendNotification);
        auto id = 0;
        for (int r = 0; r < (int) std::size (modRates); ++r)
            if (std::abs (modRates[r] - m->beats) < 1.0e-6)
                id = r + 1;
        rate.setSelectedId (id, juce::dontSendNotification);
        rate.setTooltip (m->kind == ModKind::lfo ? tr ("Cycle length") : tr ("Step length"));
        stepCount.setSelectedId (juce::jlimit (1, 32, (int) m->steps.size()), juce::dontSendNotification);

        // where it sits / what it follows (the lists follow the song's channels and inserts)
        host.clear (juce::dontSendNotification);
        host.addItem (tr ("Not placed"), 1);
        host.addSectionHeading (tr ("Channels"));
        for (int c = 0; c < (int) song.channels.size() && c < hostInsertBase - hostChannelBase; ++c)
            host.addItem (channelLabel (song, c), hostChannelBase + c);
        host.addSectionHeading (tr ("Mixer"));
        for (int t = 0; t < (int) song.mixer.size(); ++t)
            host.addItem (insertLabel (song, t), hostInsertBase + t);
        host.setSelectedId (m->host.kind == AutomationTargetKind::channelVolume ? hostChannelBase + m->host.index
                            : m->host.kind == AutomationTargetKind::mixerVolume ? hostInsertBase + m->host.index
                                                                                : 1,
                            juce::dontSendNotification);
        source.clear (juce::dontSendNotification);
        source.addItem (tr ("Where it sits"), 1);
        if (m->kind == ModKind::follower)
        {
            source.setTooltip (tr ("The insert whose level it follows"));
            for (int t = 0; t < (int) song.mixer.size(); ++t)
                source.addItem (insertLabel (song, t), t + 2);
        }
        else
        {
            source.setTooltip (tr ("The channel whose notes drive it"));
            for (int c = 0; c < (int) song.channels.size(); ++c)
                source.addItem (channelLabel (song, c), c + 2);
        }
        source.setSelectedId (m->input.kind != AutomationTargetKind::none ? m->input.index + 2 : 1, juce::dontSendNotification);

        const auto k = m->kind;
        const auto rated = k == ModKind::lfo || k == ModKind::steps || k == ModKind::random;
        shape.setVisible (k == ModKind::lfo);
        sync.setVisible (rated);
        rate.setVisible (rated && m->sync);
        hz->setVisible (rated && ! m->sync);
        phase->setVisible (k == ModKind::lfo);
        stepCount.setVisible (k == ModKind::steps);
        glide->setVisible (k == ModKind::steps);
        smooth->setVisible (k == ModKind::random);
        source.setVisible (k == ModKind::follower || k == ModKind::envelope || k == ModKind::keytrack || k == ModKind::velocity);
        attack->setVisible (k == ModKind::follower || k == ModKind::envelope);
        release->setVisible (k == ModKind::follower || k == ModKind::envelope);
        decay->setVisible (k == ModKind::envelope);
        sustain->setVisible (k == ModKind::envelope);
        gain->setVisible (k == ModKind::follower);
        macro->setVisible (k == ModKind::macro);
        unipolar.setVisible (k != ModKind::envelope);

        // the routes: a depth knob each (and the base of a hosted plugin's parameter)
        if (routeKnobs.size() != m->routes.size())
        {
            routeKnobs.clear();
            routeBases.clear();
            routeRemove.clear();
            for (int r = 0; r < (int) m->routes.size(); ++r)
            {
                ui::ValueSpec spec;
                spec.name = tr ("Depth");
                spec.minimum = -100.0;
                spec.maximum = 100.0;
                spec.interval = 1.0;
                spec.toText = [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) v) + "%"; };
                auto depthKnob = std::make_unique<ctlui::Knob> (&engine, spec,
                    [this, r] { const auto* x = mod(); return x != nullptr && r < (int) x->routes.size() ? x->routes[(std::size_t) r].depth * 100.0 : 0.0; },
                    [this, r] (double v) { edit ([r, v] (Modulator& x) { if (r < (int) x.routes.size()) x.routes[(std::size_t) r].depth = (float) (v / 100.0); }); });
                addAndMakeVisible (*depthKnob);
                routeKnobs.push_back (std::move (depthKnob));
                auto baseSpec = pctSpec (tr ("Base"), 50.0);
                baseSpec.interval = 0.0;
                auto baseKnob = std::make_unique<ctlui::Knob> (&engine, baseSpec,
                    [this, r] { const auto* x = mod(); return x != nullptr && r < (int) x->routes.size() ? juce::jmax (0.0f, x->routes[(std::size_t) r].base) * 100.0 : 0.0; },
                    [this, r] (double v) { edit ([r, v] (Modulator& x) { if (r < (int) x.routes.size()) x.routes[(std::size_t) r].base = (float) (v / 100.0); }); });
                baseKnob->setHelpText (tr ("The parameter's own value: the modulation moves around it (the plugin's knob shows the modulated value)"));
                addChildComponent (*baseKnob);
                routeBases.push_back (std::move (baseKnob));
                auto x = std::make_unique<juce::TextButton> (juce::String::fromUTF8 ("\xc3\x97"));
                x->setTooltip (tr ("Remove this routing"));
                x->onClick = [this, r] { edit ([r] (Modulator& mm) { if (r < (int) mm.routes.size()) mm.routes.erase (mm.routes.begin() + r); }); };
                addAndMakeVisible (*x);
                routeRemove.push_back (std::move (x));
            }
        }
        for (std::size_t r = 0; r < routeBases.size() && r < m->routes.size(); ++r)
            routeBases[r]->setVisible (m->routes[r].base >= 0.0f);
        resized();
        for (auto& kb : routeKnobs)
            kb->repaint();
        repaint();
    }

    void resized() override
    {
        auto head = getLocalBounds().removeFromTop (headHeight).reduced (6, 4);
        handle.setBounds (head.removeFromLeft (20));
        head.removeFromLeft (4);
        name.setBounds (head.removeFromLeft (96).withSizeKeepingCentre (96, 24));
        head.removeFromLeft (6);
        kindArea = head.removeFromLeft (124);
        head.removeFromLeft (6);
        host.setBounds (head.removeFromLeft (150).withSizeKeepingCentre (150, 24));
        remove.setBounds (head.removeFromRight (26).withSizeKeepingCentre (26, 24));
        head.removeFromRight (6);
        assign.setBounds (head.removeFromRight (70).withSizeKeepingCentre (70, 24));

        auto row = getLocalBounds().withTrimmedTop (headHeight).removeFromTop (controlHeight).reduced (6, 2);
        const auto box = [&row] (juce::Component& c, int w, int h = 24) {
            if (! c.isVisible())
                return;
            c.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (w, h));
            row.removeFromLeft (6);
        };
        const auto dial = [&row] (juce::Component& c) {
            if (! c.isVisible())
                return;
            c.setBounds (row.removeFromLeft (52));
            row.removeFromLeft (4);
        };
        box (source, 150);
        box (shape, 120);
        box (stepCount, 56);
        box (sync, 48);
        if (rate.isVisible())
            box (rate, 80);
        dial (*hz);
        dial (*phase);
        dial (*attack);
        dial (*decay);
        dial (*sustain);
        dial (*release);
        dial (*gain);
        dial (*glide);
        dial (*smooth);
        dial (*macro);
        box (unipolar, 44);
        scope = row.reduced (0, 4);

        auto routes = getLocalBounds().withTrimmedTop (headHeight + controlHeight).reduced (6, 0);
        for (std::size_t r = 0; r < routeKnobs.size(); ++r)
        {
            auto line = routes.removeFromTop (routeHeight);
            routeRemove[r]->setBounds (line.removeFromRight (24).withSizeKeepingCentre (24, 20));
            routeKnobs[r]->setBounds (line.removeFromRight (52));
            if (r < routeBases.size())
                routeBases[r]->setBounds (line.removeFromRight (56).withTrimmedRight (4));
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const auto* m = mod();
        const auto armedHere = modring::armed() == index;
        g.setColour (colour::bg2);
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), radius::md);
        if (armedHere)
        {
            g.setColour (modring::colour().withAlpha (0.8f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.5f), radius::md, 1.5f);
        }
        if (m == nullptr)
            return;
        g.setFont (font (type::small));
        g.setColour (colour::textSecondary);
        g.drawText (tr (modKindNames[(int) m->kind]), kindArea, juce::Justification::centredLeft);

        if (! scope.isEmpty())
            paintScope (g, *m, scope.toFloat());

        // the routes' targets
        auto routes = getLocalBounds().withTrimmedTop (headHeight + controlHeight).reduced (12, 0);
        if (m->routes.empty())
        {
            g.setColour (colour::textSecondary);
            g.drawText (tr ("No target yet: drag the grip onto a knob, use Assign, or right-click a knob > Modulate with"),
                        routes.removeFromTop (routeHeight), juce::Justification::centredLeft);
            return;
        }
        for (const auto& route : m->routes)
        {
            g.setColour (Modulator::canModulate (engine.getSong(), route.target) ? colour::textPrimary : colour::textDisabled);
            g.drawText (describeAutomationTarget (engine, route.target), routes.removeFromTop (routeHeight).withTrimmedRight (140),
                        juce::Justification::centredLeft);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const auto* m = mod(); m != nullptr && m->kind == ModKind::steps && scope.contains (e.getPosition()))
            drawStep (e.position, true);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (const auto* m = mod(); m != nullptr && m->kind == ModKind::steps && scope.contains (e.getMouseDownPosition()))
            drawStep (e.position, false);
    }

private:
    static constexpr int hostChannelBase = 100, hostInsertBase = 100000;

    std::unique_ptr<ctlui::Knob> knob (ui::ValueSpec spec, double (*get) (const Modulator&), void (*set) (Modulator&, double))
    {
        auto k = std::make_unique<ctlui::Knob> (&engine, std::move (spec), [this, get] { const auto* m = mod(); return m != nullptr ? get (*m) : 0.0; },
                                                [this, set] (double v) { edit ([set, v] (Modulator& m) { set (m, v); }); });
        addChildComponent (*k);
        return k;
    }

    // the step sequencer's values are drawn with the mouse in the picture (top +1, middle 0, bottom −1)
    void drawStep (juce::Point<float> p, bool first)
    {
        const auto* m = mod();
        if (m == nullptr || m->steps.empty())
            return;
        const auto r = scope.toFloat();
        const auto count = (int) m->steps.size();
        const auto k = juce::jlimit (0, count - 1, (int) ((p.x - r.getX()) / juce::jmax (1.0f, r.getWidth()) * (float) count));
        const auto v = juce::jlimit (-1.0f, 1.0f, 1.0f - 2.0f * (p.y - r.getY()) / juce::jmax (1.0f, r.getHeight()));
        engine.editSong ([i = index, k, v] (Song& s) {
            if (i < (int) s.modulators.size() && k < (int) s.modulators[(std::size_t) i].steps.size())
                s.modulators[(std::size_t) i].steps[(std::size_t) k] = v;
        }, first);
    }

    void paintScope (juce::Graphics& g, const Modulator& m, juce::Rectangle<float> r)
    {
        using namespace theme;
        g.setColour (colour::bg0);
        g.fillRoundedRectangle (r, radius::sm);
        const auto& song = engine.getSong();
        const auto yOf = [&] (float v) { // a −1..1 (or 0..1 unipolar) output to the picture
            return r.getBottom() - 3.0f - (m.unipolar ? v : (v + 1.0f) * 0.5f) * (r.getHeight() - 6.0f);
        };
        const auto caption = [&] (const juce::String& text, juce::Justification where = juce::Justification::centredLeft) {
            g.setColour (colour::textSecondary);
            g.setFont (font (type::small));
            g.drawFittedText (text, r.reduced (8.0f, 4.0f).toNearestInt(), where, 2);
        };
        const auto whereNotes = [&] {
            const auto c = m.input.kind == AutomationTargetKind::channelVolume ? m.input.index
                           : m.host.kind == AutomationTargetKind::channelVolume ? m.host.index : -1;
            return c >= 0 ? channelLabel (song, c) : tr ("(place it on a channel)");
        };
        juce::Path p;
        switch (m.kind)
        {
            case ModKind::lfo:
            case ModKind::random:
            {
                // one cycle of the shape (random: eight steps)
                const auto span = m.kind == ModKind::lfo ? 1.0 : 8.0;
                for (int x = 0; x <= (int) r.getWidth(); ++x)
                {
                    const auto at = span * x / juce::jmax (1.0f, r.getWidth());
                    const auto y = yOf (m.kind == ModKind::lfo ? m.output (at) : m.stepOutput (at));
                    if (x == 0)
                        p.startNewSubPath (r.getX() + (float) x, y);
                    else
                        p.lineTo (r.getX() + (float) x, y);
                }
                break;
            }
            case ModKind::steps:
            {
                const auto count = juce::jmax (1, (int) m.steps.size());
                const auto w = r.getWidth() / (float) count;
                const auto zero = yOf (0.0f);
                for (int k = 0; k < (int) m.steps.size(); ++k)
                {
                    const auto v = m.unipolar ? (m.steps[(std::size_t) k] + 1.0f) * 0.5f : m.steps[(std::size_t) k];
                    const auto y = yOf (v);
                    g.setColour ((k / 4) % 2 == 0 ? colour::accent.withAlpha (theme::alpha::bold) : colour::accent.withAlpha (theme::alpha::line));
                    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (r.getX() + w * (float) k + 1.0f, juce::jmin (y, zero), r.getX() + w * (float) (k + 1) - 1.0f,
                                                                            juce::jmax (y, zero) + 1.0f));
                }
                return;
            }
            case ModKind::envelope:
            {
                // attack, decay to the sustain, a held part, the release: time to scale
                const auto total = juce::jmax (1.0f, m.attack + m.decay + m.release) * 1.25f;
                const auto x0 = r.getX() + 3.0f, w = r.getWidth() - 6.0f;
                const auto xa = x0 + w * m.attack / total, xd = xa + w * m.decay / total, xs = xd + w * 0.2f;
                p.startNewSubPath (x0, yOf (0.0f));
                p.lineTo (xa, yOf (1.0f));
                p.quadraticTo ((xa + xd) * 0.5f, yOf (m.sustain), xd, yOf (m.sustain));
                p.lineTo (xs, yOf (m.sustain));
                p.quadraticTo (xs + (x0 + w - xs) * 0.25f, yOf (0.0f), x0 + w, yOf (0.0f));
                g.setColour (colour::accent);
                g.strokePath (p, juce::PathStrokeType (1.5f));
                caption (whereNotes(), juce::Justification::bottomRight);
                return;
            }
            case ModKind::follower:
            {
                const auto t = m.input.kind == AutomationTargetKind::mixerVolume ? m.input.index
                               : m.host.kind == AutomationTargetKind::mixerVolume ? m.host.index
                               : m.host.kind == AutomationTargetKind::channelVolume && m.host.index >= 0 && m.host.index < (int) song.channels.size()
                                   ? song.channels[(std::size_t) m.host.index].mixerTrack
                                   : -1;
                caption (t >= 0 ? tr ("Follows the level of {0}", { insertLabel (song, t) }) : tr ("(place it on an insert)"));
                return;
            }
            case ModKind::macro: caption (tr ("Move or automate the Macro knob: every target follows it")); return;
            case ModKind::keytrack: caption (tr ("The last note's key on {0} (C5 = center)", { whereNotes() })); return;
            case ModKind::velocity: caption (tr ("The last note's velocity on {0}", { whereNotes() })); return;
        }
        g.setColour (colour::accent);
        g.strokePath (p, juce::PathStrokeType (1.5f));
    }

    const Modulator* mod() const
    {
        const auto& song = engine.getSong();
        return index >= 0 && index < (int) song.modulators.size() ? &song.modulators[(std::size_t) index] : nullptr;
    }

    void edit (const std::function<void (Modulator&)>& fn)
    {
        engine.editSong ([this, &fn] (Song& s) {
            if (index >= 0 && index < (int) s.modulators.size())
                fn (s.modulators[(std::size_t) index]);
        });
    }

    void rename()
    {
        const auto* m = mod();
        if (m == nullptr)
            return;
        auto* window = new juce::AlertWindow (tr ("Rename"), {}, juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("name", lynx::utf8text::toJuce (m->name));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<ModulatorRow> safe (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result) {
                                     if (result != 1 || safe == nullptr)
                                         return;
                                     const auto text = window->getTextEditorContents ("name").trim().toStdString();
                                     if (! text.empty())
                                         safe->edit ([&text] (Modulator& m) { m.name = text; });
                                 }),
                                 true);
        keepAboveMainWindow (*window);
    }

    AudioEngine& engine;
    int index;
    ModHandle handle;
    juce::TextButton name, sync, unipolar, remove, assign;
    juce::ComboBox shape, rate, host, source, stepCount;
    std::unique_ptr<ctlui::Knob> hz, phase, attack, decay, sustain, release, gain, glide, smooth, macro;
    std::vector<std::unique_ptr<ctlui::Knob>> routeKnobs, routeBases;
    std::vector<std::unique_ptr<juce::TextButton>> routeRemove;
    juce::Rectangle<int> scope, kindArea;
};

class ModulatorsPanel final : public juce::Component,
                              private juce::ChangeListener,
                              private juce::Timer
{
public:
    explicit ModulatorsPanel (AudioEngine& e) : engine (e)
    {
        add.setButtonText (tr ("+ Add modulator"));
        add.setComponentID ("modulators.add"); // (round 190pg: --demo)
        add.onClick = [this] {
            juce::PopupMenu menu;
            for (int k = 0; k < modKindCount; ++k)
                menu.addItem (tr (modKindNames[k]), [this, k] { addModulator (engine, (ModKind) k); });
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add));
        };
        addAndMakeVisible (add);
        viewport.setViewedComponent (&list, false);
        viewport.setScrollBarsShown (true, false);
        addAndMakeVisible (viewport);
        engine.addChangeListener (this);
        rebuild();
        setSize (860, 420);
        startTimerHz (20);
    }
    ~ModulatorsPanel() override
    {
        engine.removeChangeListener (this);
        modring::setArmed (-1); // (Assign mode ends with the window)
    }

    // a new modulator of `kind` (its kind's defaults), optionally routed to `target` and placed where it is; its index
    static int addModulator (AudioEngine& engine, ModKind kind = ModKind::lfo, std::optional<AutomationTarget> target = {})
    {
        int index = -1;
        const auto name = nextModulatorName (engine.getSong(), kind).toStdString();
        const auto route = target ? std::optional<ModRoute> (newRoute (engine, *target)) : std::nullopt;
        engine.editSong ([&] (Song& s) {
            auto m = Modulator::make (kind);
            m.name = name;
            m.seed = (std::uint32_t) s.modulators.size() + 1;
            if (route)
            {
                m.routes.push_back (*route);
                m.host = hostFor (route->target);
            }
            s.modulators.push_back (std::move (m));
            index = (int) s.modulators.size() - 1;
        });
        return index;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        if (rows.empty())
        {
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::body));
            g.drawFittedText (tr ("Modulators move knobs around their own value (an automation clip on the same knob still sets that value)."),
                              getLocalBounds().withTrimmedTop (44).reduced (16), juce::Justification::centredTop, 3);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        add.setBounds (area.removeFromTop (28).removeFromLeft (160));
        area.removeFromTop (6);
        viewport.setBounds (area);
        layoutList();
    }

private:
    void layoutList()
    {
        auto y = 0;
        const auto w = viewport.getWidth() - viewport.getScrollBarThickness();
        for (auto& r : rows)
        {
            r->setBounds (0, y, w, r->wantedHeight());
            y += r->wantedHeight() + 6;
        }
        list.setSize (w, y);
    }

    void rebuild()
    {
        const auto count = (int) engine.getSong().modulators.size();
        if ((int) rows.size() != count)
        {
            rows.clear();
            for (int i = 0; i < count; ++i)
            {
                rows.push_back (std::make_unique<ModulatorRow> (engine, i));
                list.addAndMakeVisible (*rows.back());
            }
        }
        for (auto& r : rows)
            r->refresh();
        layoutList();
        repaint();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void timerCallback() override
    {
        for (auto& r : rows)
            r->repaint();
    }

    AudioEngine& engine;
    juce::TextButton add;
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<ModulatorRow>> rows;
};

class ModulatorsWindow final : public juce::DocumentWindow
{
public:
    explicit ModulatorsWindow (AudioEngine& engine) : juce::DocumentWindow (tr ("Modulators"), theme::colour::bg1, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setComponentID ("modulators"); // (round 190pg: --demo)
        setContentOwned (new ModulatorsPanel (engine), true);
        setResizable (true, false);
        setResizeLimits (640, 200, 4000, 2000);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        keepAboveMainWindow (*this);
    }
    void closeButtonPressed() override
    {
        juce::MessageManager::callAsync ([] { modulatorsWindow().reset(); });
    }
    static std::unique_ptr<ModulatorsWindow>& modulatorsWindow()
    {
        static std::unique_ptr<ModulatorsWindow> window;
        return window;
    }
};
} // namespace

void openModulators (AudioEngine& engine)
{
    auto& window = ModulatorsWindow::modulatorsWindow();
    if (window != nullptr)
        window->toFront (true);
    else
        window = std::make_unique<ModulatorsWindow> (engine);
}

void closeModulators()
{
    ModulatorsWindow::modulatorsWindow().reset();
}

std::unique_ptr<juce::Component> makeModulatorsPanel (AudioEngine& engine)
{
    return std::make_unique<ModulatorsPanel> (engine);
}

int addModulator (AudioEngine& engine, ModKind kind, std::optional<AutomationTarget> target)
{
    return ModulatorsPanel::addModulator (engine, kind, target);
}

void addModulationItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target)
{
    const auto& song = engine.getSong();
    if (! Modulator::canModulate (song, target))
        return;
    juce::PopupMenu sub;
    for (int m = 0; m < (int) song.modulators.size(); ++m)
    {
        const auto& mod = song.modulators[(std::size_t) m];
        const auto route = std::find_if (mod.routes.begin(), mod.routes.end(), [&] (const ModRoute& r) { return r.target == target; });
        const auto routed = route != mod.routes.end();
        auto label = lynx::utf8text::toJuce (mod.name);
        if (routed)
            label << "  (" << (route->depth > 0 ? "+" : "") << juce::roundToInt (route->depth * 100.0f) << "%)";
        sub.addItem (label, true, routed, [&engine, target, m, routed] {
            const auto add = newRoute (engine, target);
            engine.editSong ([target, m, routed, add] (Song& s) {
                if (m >= (int) s.modulators.size())
                    return;
                auto& routes = s.modulators[(std::size_t) m].routes;
                if (routed)
                    routes.erase (std::remove_if (routes.begin(), routes.end(), [&] (const ModRoute& r) { return r.target == target; }), routes.end());
                else
                    routes.push_back (add);
            });
        });
    }
    if (! song.modulators.empty())
        sub.addSeparator();
    for (int k = 0; k < modKindCount; ++k)
        sub.addItem (tr ("New {0}", { tr (modKindNames[k]) }), [&engine, target, k] {
            ModulatorsPanel::addModulator (engine, (ModKind) k, target);
            openModulators (engine);
        });
    sub.addSeparator();
    sub.addItem (tr ("Modulators..."), [&engine] { openModulators (engine); });
    menu.addSeparator();
    menu.addSubMenu (tr ("Modulate with"), sub);
}

std::vector<ControllerOutput> controllerOutputs (const Song& song)
{
    std::vector<ControllerOutput> out;
    for (int c = 0; c < (int) song.channels.size(); ++c)
    {
        const auto& ch = song.channels[(std::size_t) c];
        if (ch.instrument == InstrumentKind::dashboard) // round 164: one output per control
        {
            const auto outputs = surface::firstOutput (ch.patcher.surface, (int) ch.patcher.surface.size());
            for (int k = 0; k < outputs; ++k)
                out.push_back ({ -1, 0, k, c, nameOf (ch.name) + " - " + nameOf (surface::outputName (ch.patcher.surface, k)) });
            continue;
        }
        if (ch.instrument != InstrumentKind::controller)
            continue;
        const auto name = nameOf (ch.name);
        if (parseKeyboardController (ch.controllerState))
        {
            out.push_back ({ -1, 0, 0, c, name + " - " + tr ("Key value") });
            continue;
        }
        for (int k = 0; k < 8; ++k)
            out.push_back ({ -1, 0, k, c, name + " - " + tr ("Output {0}", { juce::String (k + 1) }) });
    }
    for (int t = 0; t < (int) song.mixer.size(); ++t)
        for (int s = 0; s < (int) song.mixer[(std::size_t) t].effects.size(); ++s)
        {
            const auto kind = song.mixer[(std::size_t) t].effects[(std::size_t) s].kind;
            const auto track = t == 0 ? tr ("Master") : nameOf (song.mixer[(std::size_t) t].name);
            const auto where = (track.isNotEmpty() ? track : tr ("Insert {0}", { juce::String (t) })) + " (" + juce::String (s + 1) + ")";
            const auto& fx = song.mixer[(std::size_t) t].effects[(std::size_t) s];
            if (kind == EffectKind::formulaController)
                out.push_back ({ t, s, 0, -1, tr ("Formula Controller") + " " + where });
            else if (xy::isXyController (kind)) // round 164: X, Y (, Z)
            {
                static const char* axes[] = { "X", "Y", "Z" };
                for (int a = 0; a < xy::axesOf (kind); ++a)
                    out.push_back ({ t, s, a, -1, juce::String (effectInfo (kind).name) + " " + where + " - " + axes[a] });
            }
            else if (kind == EffectKind::controlSurface) // round 164: one output per control
            {
                const auto outputs = surface::firstOutput (fx.patcher.surface, (int) fx.patcher.surface.size());
                for (int k = 0; k < outputs; ++k)
                    out.push_back ({ t, s, k, -1, "Control Surface " + where + " - " + nameOf (surface::outputName (fx.patcher.surface, k)) });
            }
            else if (kind == EffectKind::peakController)
            {
                out.push_back ({ t, s, 1, -1, tr ("Peak Controller") + " " + where + " - " + tr ("Peak") });
                out.push_back ({ t, s, 2, -1, tr ("Peak Controller") + " " + where + " - " + tr ("LFO") });
                out.push_back ({ t, s, 0, -1, tr ("Peak Controller") + " " + where + " - " + tr ("Peak + LFO") });
            }
        }
    // round 190rt (issue #310): FL's "Automation clips" group of the list, each clip by its name
    for (int a = 0; a < (int) song.automations.size(); ++a)
        if (const auto& clip = song.automations[(std::size_t) a]; cliplinks::linkable (clip))
        {
            ControllerOutput o;
            o.automation = a;
            o.label = lynx::utf8text::toJuce (clip.name);
            out.push_back (o);
        }
    return out;
}

void linkToController (AudioEngine& engine, const AutomationTarget& target, const ControllerOutput& source, bool removeConflicts)
{
    if (source.automation >= 0) // round 190rt (issue #310): the clip drives the control (FL: one controller per control)
    {
        engine.editSong ([&] (Song& s) {
            auto clip = source.automation;
            for (int i = (int) s.automations.size() - 1; i >= 0; --i)
                if (i != clip && s.automations[(std::size_t) i].isLive() && s.automations[(std::size_t) i].target == target)
                {
                    s.removeAutomation (i);
                    if (i < clip)
                        --clip; // (the clip's index moves down with each live link removed before it)
                }
            cliplinks::link (s, clip, target, removeConflicts);
        });
        return;
    }
    const auto name = describeAutomationTarget (engine, target).toStdString() + " <- " + source.label.toStdString();
    engine.editSong ([&] (Song& s) {
        // one controller per target (FL's Link dialog replaces the old link)
        for (int i = (int) s.automations.size() - 1; i >= 0; --i)
            if (s.automations[(std::size_t) i].isLive() && s.automations[(std::size_t) i].target == target)
                s.removeAutomation (i);
        Automation a;
        a.name = name;
        a.target = target;
        a.source.track = source.track;
        a.source.slot = source.slot;
        a.source.output = source.output;
        a.source.channel = source.channel;
        s.automations.push_back (std::move (a));
    });
}

void addControllerLinkItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target)
{
    const auto& song = engine.getSong();
    const auto outputs = controllerOutputs (song);
    const auto current = std::find_if (song.automations.begin(), song.automations.end(),
                                       [&] (const Automation& a) { return a.isLive() && a.target == target; });
    juce::PopupMenu sub;
    bool clipsHeader = false;
    for (const auto& o : outputs)
    {
        if (o.automation >= 0) // round 190rt (issue #310): the clips, under FL's group title
        {
            if (! clipsHeader)
                sub.addSectionHeader (tr ("Automation clips"));
            clipsHeader = true;
            const auto ticked = o.automation < (int) song.automations.size() && cliplinks::drives (song.automations[(std::size_t) o.automation], target);
            sub.addItem (o.label, true, ticked, [&engine, target, o] { linkToController (engine, target, o); });
            continue;
        }
        const auto ticked = current != song.automations.end() && current->source.track == o.track && current->source.slot == o.slot
                            && current->source.output == o.output && current->source.channel == o.channel;
        sub.addItem (o.label, true, ticked, [&engine, target, o] { linkToController (engine, target, o); });
    }
    if (outputs.empty())
        sub.addItem (tr ("(add an Envelope, Formula or Peak Controller first)"), false, false, [] {});
    if (current != song.automations.end())
    {
        sub.addSeparator();
        sub.addItem (tr ("Remove controller link"), [&engine, target] {
            engine.editSong ([target] (Song& s) {
                for (int i = (int) s.automations.size() - 1; i >= 0; --i)
                    if (s.automations[(std::size_t) i].isLive() && s.automations[(std::size_t) i].target == target)
                        s.removeAutomation (i);
            });
        });
    }
    menu.addSubMenu (tr ("Link to internal controller"), sub);
}

std::function<void (const AutomationTarget&)> onEditEventsInPianoRoll;

// round 190zp-c (C-automation 911a61, a LYNX extra: FL's Param_* menu items have no DFM hint): what the control menu's
// automation and link items do, in the hint bar while the item is highlighted (ui::setMenuItemHint)
void hintAutomationItems (juce::PopupMenu& menu)
{
    static const std::pair<const char*, const char*> hints[] {
        { "Edit events in the pattern", "Opens this control's events in the event editor of the current pattern" },
        { "Edit events in new window", "Opens this control's events in another event editor window" },
        { "Edit events in piano roll", "Opens this control's events in the Piano roll's event lane" },
        { "Init song with this position", "The song starts with this control at its current value" },
        { "Delete initial value", "The song no longer sets this control when it starts" },
        { "Create automation clip", "A new automation clip in the Playlist that moves this control" },
        { "Automate in lane", "Draws this control's automation in a lane under its Playlist track" },
        { "Edit automation clip...", "Opens the automation clip that moves this control" },
        { "Link to controller...", "Links this control to a knob or fader of a MIDI controller, in this project" },
        { "Override global link...", "Links this control to a MIDI controller for every project" },
        { "Link to internal controller", "An Envelope, Formula or Peak Controller, or an automation clip, drives this control" },
        { "Remove controller link", "This control no longer follows the internal controller" },
        { "Automate MIDI controller (CC, aftertouch, pitch bend)", "Automates a MIDI CC, the aftertouch or the pitch bend the plugin receives" },
    };
    std::vector<juce::String> captions; // (translated once per call)
    for (const auto& h : hints)
        captions.push_back (tr (h.first));
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
    {
        auto& item = it.getItem();
        if (item.isSeparator || item.isSectionHeader || ui::menuItemHint (item).isNotEmpty())
            continue;
        for (std::size_t i = 0; i < captions.size(); ++i)
            if (item.text == captions[i])
            {
                ui::setMenuItemHint (item, tr (hints[i].second));
                break;
            }
    }
}

void addAutomationItem (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& target, bool headers)
{
    const juce::ScopeGuard hinted { [&menu] { hintAutomationItems (menu); } };
    if (headers)
        menu.addSectionHeader (tr ("Automation"));
    const auto moves = automationMoves (engine.getSong(), target); // round 193d: else no entry that would make a dead clip
    // (the tempo too, issue #86: "Edit events" as in FL; "Edit events in piano roll" is a LYNX addition, FL greyed it in our tests)
    if (moves)
        menu.addItem (tr ("Edit events in the pattern"), [&engine, target] { openEventEditor (engine, target); });
    // round 190zp-c (C-controlMenu 04b814, ledger wrapper_wheel-0028): FL's Param_EditNewMenu "Edit events in new window"
    // (WheelMenu, right under Edit events): the same editor in a window of its own
    if (moves)
        menu.addItem (tr ("Edit events in new window"), [&engine, target] { openEventEditor (engine, target, true); });
    if (moves && onEditEventsInPianoRoll)
        menu.addItem (tr ("Edit events in piano roll"), [target] {
            if (onEditEventsInPianoRoll)
                onEditEventsInPianoRoll (target);
        });
    // FL's initialized controls (REA round 146): the value the song resets this control to whenever it starts
    const auto initial = engine.getSong().findInitialValue (target);
    menu.addItem (tr ("Init song with this position"), engine.currentTargetValue (target) >= 0.0f, initial >= 0, [&engine, target] {
        const auto value = engine.currentTargetValue (target);
        if (value >= 0.0f)
            engine.editSong ([target, value] (Song& s) { s.setInitialValue (target, value); });
    });
    menu.addItem (tr ("Delete initial value"), initial >= 0, false, [&engine, target] {
        engine.editSong ([target] (Song& s) { s.removeInitialValue (target); });
    });
    if (moves)
        menu.addItem (tr ("Create automation clip"), [&engine, target] { createAutomationClip (engine, target); });
    // issue #315 (round 190y1, LYNX extra): right under FL's item, as the issue asked: the same clip, but before the effects
    if (const auto preFx = preFxVolumeItemText (engine, target); preFx.isNotEmpty())
        menu.addItem (preFx, [&engine, track = preFxVolumeTrackOf (engine, target)] { createPreFxVolumeAutomation (engine, track); });
    if (moves && autolanes::shown()) // round 177b: only while Playlist › Automation lanes is on (FL's menu is unchanged otherwise)
        menu.addItem (tr ("Automate in lane"), [&engine, target] { createAutomationLane (engine, target); });
    {
        // FL's "Edit automation clip..." (the clip that automates this control)
        const auto& automations = engine.getSong().automations;
        int clip = -1;
        for (int a = 0; a < (int) automations.size(); ++a)
            if (automations[(std::size_t) a].target == target && ! automations[(std::size_t) a].isLive())
                clip = a;
        if (moves || clip >= 0) // (one from before can be opened and removed)
            menu.addItem (tr ("Edit automation clip..."), clip >= 0, false, [&engine, clip] { openAutomationEditor (engine, clip); });
    }
    if (headers)
        menu.addSectionHeader (tr ("Remote control"));
    // FL's Remote control section, FL's order and captions (DFM Param_LinkMenu "&Link to controller...", Param_GenLinkMenu
    // "&Override global link..."; round 190zc, K-lang-en 0b300c, owner decision 7 of 190yl / 190yv, option A): the Remote
    // control settings window (round 190bt), where the link is seen and edited (port, channel, controller, formula,
    // smoothing); then a global link, for every project, kept in the settings (form "Global link settings")
    menu.addItem (tr ("Link to controller..."), [&engine, target] { openRemoteControlSettings (engine, { target }, false); });
    menu.addItem (tr ("Override global link..."), [&engine, target] { openRemoteControlSettings (engine, { target }, true); });
    // LYNX's one-step learn pair, after FL's items and named apart from them (they were near-twins of FL's two captions)
    menu.addItem (tr ("Quick link: move a knob on the controller (LYNX)"), [&engine, target] {
        engine.learnMidiController (target);
    });
    menu.addItem (tr ("Quick global link, for all projects: move a knob on the controller (LYNX)"), [&engine, target] {
        engine.learnGlobalLink (target);
    });

    if (moves && target.kind != AutomationTargetKind::tempo)
        addControllerLinkItems (menu, engine, target);

    const auto& links = engine.getSong().midiLinks;
    const auto linked = std::find_if (links.begin(), links.end(), [&] (const MidiLink& l) { return l.target == target; });

    if (linked != links.end())
        menu.addItem (tr ("Unlink controller (CC {0})", { juce::String (linked->cc) }), [&engine, target] {
            engine.editSong ([target] (Song& s) {
                s.midiLinks.erase (std::remove_if (s.midiLinks.begin(), s.midiLinks.end(), [&] (const MidiLink& l) { return l.target == target; }),
                                   s.midiLinks.end());
            });
        });
    if (const auto global = engine.globalLinkOf (target))
        menu.addItem (tr ("Remove global link (CC {0})", { juce::String (global->cc) }), [&engine, target] { engine.removeGlobalLink (target); });

    if (moves)
        addModulationItems (menu, engine, target); // round 177b: LYNX's modulators (after FL's items; LYNX's own controls only)
}

juce::String midiParamLabel (int param)
{
    if (midictl::isCc (param))
    {
        const auto cc = param - midictl::ccBase;
        const juce::String standard = midictl::ccName (cc);
        return tr ("MIDI CC #{0}", { juce::String (cc) }) + (standard.isEmpty() ? juce::String() : " (" + tr (standard) + ")");
    }
    if (midictl::isPressure (param))
        return tr ("MIDI Channel {0} Aftertouch", { juce::String (param - midictl::pressureBase + 1) });
    if (midictl::isPitchBend (param))
        return tr ("MIDI Channel {0} Pitch Bend", { juce::String (param - midictl::pitchBendBase + 1) });
    return {};
}

void addMidiParameterItems (juce::PopupMenu& menu, AudioEngine& engine, const AutomationTarget& base)
{
    const auto item = [&] (juce::PopupMenu& into, int param) {
        auto target = base;
        target.param = param;
        juce::PopupMenu sub;
        addAutomationItem (sub, engine, target);
        into.addSubMenu (midiParamLabel (param), sub);
    };

    juce::PopupMenu midi;
    for (int group = 0; group < 4; ++group) // CC 0-31, 32-63, 64-95, 96-127
    {
        juce::PopupMenu ccs;
        for (int cc = group * 32; cc < group * 32 + 32; ++cc)
            item (ccs, midictl::ccBase + cc);
        midi.addSubMenu (tr ("MIDI CC {0}-{1}", { juce::String (group * 32), juce::String (group * 32 + 31) }), ccs);
    }
    // the ones people reach for first, without digging
    juce::PopupMenu common;
    for (int cc : { 1, 7, 10, 11, 64, 66, 67, 74 })
        item (common, midictl::ccBase + cc);
    midi.addSubMenu (tr ("Common controllers"), common);

    juce::PopupMenu pressure, bend;
    for (int c = 0; c < 16; ++c)
    {
        item (pressure, midictl::pressureBase + c);
        item (bend, midictl::pitchBendBase + c);
    }
    midi.addSubMenu (tr ("Channel aftertouch"), pressure);
    midi.addSubMenu (tr ("Pitch bend"), bend);
    menu.addSubMenu (tr ("Automate MIDI controller (CC, aftertouch, pitch bend)"), midi);
    hintAutomationItems (menu); // round 190zp-c (C-automation 911a61)
}

void addPluginParameterItems (juce::PopupMenu& menu, AudioEngine& engine, juce::AudioPluginInstance& plugin,
                              const AutomationTarget& base)
{
    juce::PopupMenu params;
    const auto& list = plugin.getParameters();
    const auto count = juce::jmin (list.size(), midictl::ccBase);

    // a long list (VSL's pianos expose ~950) goes into pages of 64, so the menu fits on the screen
    constexpr int page = 64;
    for (int first = 0; first < count; first += page)
    {
        juce::PopupMenu pageMenu;
        auto& into = count > page ? pageMenu : params;
        for (int i = first; i < juce::jmin (count, first + page); ++i)
        {
            auto target = base;
            target.param = i;
            juce::PopupMenu param;
            addAutomationItem (param, engine, target);
            into.addSubMenu (juce::String (i + 1) + ". " + list[i]->getName (60), param);
        }
        if (count > page)
            params.addSubMenu (tr ("Parameters {0}-{1}", { juce::String (first + 1), juce::String (juce::jmin (count, first + page)) }), pageMenu);
    }

    if (list.isEmpty())
        params.addItem (tr ("(the plugin exposes no parameters)"), false, false, [] {});

    menu.addSubMenu (tr ("Automate plugin parameter"), params);
    addMidiParameterItems (menu, engine, base);
}

void addPatcherParameterItems (juce::PopupMenu& menu, AudioEngine& engine, const PatcherDoc& doc, const AutomationTarget& base)
{
    juce::PopupMenu params;
    for (int k = 0; k < (int) doc.published.size(); ++k)
    {
        const auto& p = doc.published[(std::size_t) k];
        if (p.node < 0 && p.node != patchSurface) // (a rack's macros and selector are Surface controls, round 183c)
            continue;
        auto target = base;
        target.param = k;
        juce::PopupMenu item;
        addAutomationItem (item, engine, target);
        params.addSubMenu (juce::String (k + 1) + ". " + lynx::utf8text::toJuce (p.name), item);
    }
    if (params.getNumItems() > 0)
        menu.addSubMenu (tr ("Automate Patcher parameter"), params);
}
} // namespace lynx
