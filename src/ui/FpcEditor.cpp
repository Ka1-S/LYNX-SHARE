#include "core/SampleFiles.h"
#include "ui/BrowserFileDrop.h" // (round 190zx, issue #526)
#include "engine/SafeText.h"
#include "ui/FpcEditor.h"
#include "ui/FileChoosers.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>

#include "core/FlSamplers.h"
#include "core/Fpc.h"
#include "core/FpcEnvelope.h"
#include "core/FpcEnvelopeEdit.h" // issue #472 (round 190xm)
#include "core/TypedValue.h"      // round 191s (#472: Type in value...)
#include "ui/AudioEditorTools.h"  // round 191s (#472: the Tools' forms)
#include "ui/ToolWindow.h"
#include "engine/FlStudio.h"   // round 191s (#472: State › Presets, FPC's in the FL install)
#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/HintBar.h"
#include "core/EditorGestures.h"
#include "ui/FlMods.h"
#include "core/Instruments.h"
#include "core/Song.h"
#include "engine/AudioEngine.h"
#include "engine/SampleLibrary.h"
#include "ui/I18n.h"
#include "ui/TextCache.h"
#include "ui/Theme.h"
#include "ui/ValueControl.h"

namespace lynx
{
namespace
{
constexpr float scale = 1.25f; // FL's form (790 × 367), a quarter larger

juce::Rectangle<int> fl (int x, int y, int w, int h)
{
    return juce::Rectangle<float> ((float) x * scale, (float) y * scale, (float) w * scale, (float) h * scale).toNearestInt();
}

// FL's note names (its C5 is MIDI 60)
juce::String keyName (int key)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((key % 12) + 12) % 12]) + juce::String (key / 12);
}

juce::String fileName (const std::string& path)
{
    return lynx::utf8text::toJuce (path).fromLastOccurrenceOf ("\\", false, false).fromLastOccurrenceOf ("/", false, false);
}

juce::String text (const std::u16string& s)
{
    auto t = s;
    t.erase (std::find (t.begin(), t.end(), u'\0'), t.end());
    return lynx::utf8text::toJuce (fpc::toUtf8 (t));
}

// a layer with a sample (the rule of fpcLayerPaths: a path up to its first NUL)
bool hasPath (const fpc::Layer& layer) { return ! layer.path.empty() && layer.path.front() != u'\0'; }

// ---------------------------------------------------------------------------------------------------------------
// FL's small switch (TQuickBtn with a light)
class Led final : public juce::Component
{
public:
    std::function<void (bool)> onChange;
    std::function<void()> onMenu;

    void set (bool nowOn)
    {
        if (on != nowOn)
        {
            on = nowOn;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (theme::colour::bg4);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (theme::colour::borderStrong);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const auto d = std::min (r.getWidth(), r.getHeight()) * 0.45f;
        g.setColour (on ? theme::colour::accent : theme::colour::bg0);
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (r.getCentre()));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onMenu)
                onMenu();
            return;
        }
        on = ! on;
        repaint();
        if (onChange)
            onChange (on);
    }

private:
    bool on = false;
};

// FL's digit wheel (TVectorDigiWheel): a number dragged up / down
class DigiWheel final : public juce::Component
{
public:
    std::function<void (int)> onChange;
    std::function<juce::String (int)> textOf;
    int low = 0, high = 99, resetTo = 0;

    void set (int v)
    {
        v = std::clamp (v, low, high);
        if (v != value)
        {
            value = v;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::bg0);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.0f);
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::small));
        g.drawText (textOf ? textOf (value) : juce::String (value), getLocalBounds(), juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent&) override { dragFrom = value; }
    void mouseDrag (const juce::MouseEvent& e) override { change (dragFrom - e.getDistanceFromDragStartY() / 4); }
    void mouseDoubleClick (const juce::MouseEvent&) override { change (resetTo); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { change (value + (w.deltaY > 0.0f ? 1 : -1)); }

private:
    void change (int v)
    {
        v = std::clamp (v, low, high);
        if (v == value)
            return;
        value = v;
        repaint();
        if (onChange)
            onChange (v);
    }

    int value = 0, dragFrom = 0;
};

// a sample's waveform (FL's THQWAVScope); a click previews it
class WaveView final : public juce::Component
{
public:
    std::function<std::shared_ptr<const SampleData>()> sample;
    std::function<void()> onClick;
    std::function<void()> onMenu;

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::bg0);
        g.fillRect (getLocalBounds());
        const auto data = sample ? sample() : nullptr;
        const auto mid = (float) getHeight() * 0.5f;
        g.setColour (theme::colour::border);
        g.drawHorizontalLine ((int) mid, 0.0f, (float) getWidth());
        if (data == nullptr || data->frames() == 0)
            return;
        g.setColour (theme::colour::accent);
        const auto frames = data->frames();
        const auto* l = data->leftData();
        for (int x = 0; x < getWidth(); ++x)
        {
            const auto from = (std::size_t) ((double) x / getWidth() * (double) frames);
            const auto to = std::min (frames, std::max (from + 1, (std::size_t) ((double) (x + 1) / getWidth() * (double) frames)));
            float lo = 0.0f, hi = 0.0f;
            const auto step = std::max<std::size_t> (1, (to - from) / 64);
            for (auto i = from; i < to; i += step)
            {
                lo = std::min (lo, l[i]);
                hi = std::max (hi, l[i]);
            }
            g.drawVerticalLine (x, mid - hi * mid, std::max (mid - lo * mid, mid - hi * mid + 1.0f));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() ? (bool) onMenu : (bool) onClick)
            (e.mods.isPopupMenu() ? onMenu : onClick)();
    }
};

// the pads of the shown bank: FL's 4 × 4 buttons, pad 1 at the bottom left
class PadGrid final : public juce::Component
{
public:
    std::function<juce::String (int)> name;   // pad 0…15 of the bank
    std::function<bool (int)> loaded, muted;
    std::function<int()> selected;
    std::function<void (int)> onPad;
    // GitHub #198 (round 190ks): a pad hit / its release; `velocity` 0..1 from where it was hit (FL's FPC manual: "The
    // vertical position clicked affects triggered velocity. Top = low velocity, bottom = high velocity")
    std::function<void (int, float)> onPadDown;
    std::function<void (int)> onPadUp;

    static juce::Rectangle<int> cell (int pad)
    {
        // btnPadMain1 … 16: columns at 14 / 81 / 148 / 215, rows at 274 / 209 / 144 / 79 (60 × 56), from the grid's corner (14, 79)
        return fl ((pad % 4) * 67, (3 - pad / 4) * 65, 60, 56);
    }

    void paint (juce::Graphics& g) override
    {
        for (int pad = 0; pad < 16; ++pad)
        {
            const auto r = cell (pad).toFloat();
            const auto on = selected && selected() == pad;
            const auto has = loaded && loaded (pad);
            g.setColour (has ? theme::colour::bg5 : theme::colour::bg3);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (on ? theme::colour::accent : theme::colour::borderStrong);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, on ? 2.0f : 1.0f);
            g.setColour (muted && muted (pad) ? theme::colour::textDisabled : has ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::caption));
            g.drawFittedText (name ? name (pad) : juce::String(), cell (pad).reduced (4), juce::Justification::centredBottom, 2);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int pad = 0; pad < 16; ++pad)
            if (cell (pad).contains (e.getPosition()))
            {
                if (onPad)
                    onPad (pad);
                const auto r = cell (pad);
                if (onPadDown)
                {
                    held = pad;
                    onPadDown (pad, padVelocity ((float) (e.getPosition().y - r.getY()), (float) r.getHeight()));
                }
            }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (held >= 0 && onPadUp)
            onPadUp (held);
        held = -1;
    }

    // the hit's velocity 0..1: top = low, bottom = high (FL's FPC; `y` from the pad's top, of `height`)
    static float padVelocity (float y, float height) noexcept { return juce::jlimit (1.0f / 127.0f, 1.0f, (y + 0.5f) / juce::jmax (1.0f, height)); }

private:
    int held = -1; // the pad the mouse holds down
};

// a pad's volume or pan envelope in FL's envelope editor (TMEnvEditor inside FPC_x64.dll; its form: EnvVisual 269 × 103
// on top, EnvPanel below with EnvEnableBtn "Enable envelope" and the ATT / DEC / SUS / REL wheels, the TimeScroller and
// the GlobalPanel's Freeze / Snap / Slide buttons at the right). Round 190z drew it; issue #472 (round 190xm) edits it
// with FL's gestures (REA_rodada168m §2, the same shared editor): left drag moves a point or a tension handle, right click
// on empty space adds a point and drags it, right click on a point opens FL's PointMenu, Alt + right click deletes a
// point, right click (or Alt + left click) on a tension handle straightens its segment; the wheel zooms the time. The
// curve has the shapes the engine plays (core/FpcEnvelope); each edit is written to the kit (core/FpcEnvelopeEdit).
class EnvGraph final : public juce::Component
{
public:
    std::function<const fpc::Envelope*()> envelope;
    std::function<bool()> pan;
    std::function<void (const std::function<void (fpc::Envelope&)>&, bool)> change; // (edit, undoable)
    std::function<void()> viewChanged;
    bool frozen = false, snap = false, slide = true; // FL's defaults: Freeze off, Snap off, Slide on
    // round 191s (#472's rest, the TMEnvEditor's shared gestures, REA_rodada168m §2 / 190hg §3): the selected points (a
    // click on a point selects it, Ctrl + left drag on empty space selects the points in a box, a middle click toggles a
    // point; dragging a selected point moves the whole selection), the shown levels (the level scroller) and FL's
    // Options › Focus on click (off by default, as in FL)
    std::set<int> selected;
    double levelLow = 0.0, levelHigh = 1.0;
    static inline bool focusOnClick = false, backgroundGradient = false, invertGrid = true; // (FL 2026's defaults, capture 191s)
    static inline std::optional<fpcenv::PointClip> pointClip; // (Points selection's Cut / Copy)
    double lastMouseTime = 0.0;                               // (Paste (insert) with nothing selected)

    static constexpr double defaultUnit = 57.0 * scale; // FL's zoom: 71 px per time unit in its editor at 125 %

    double viewStart = 0.0, pixelsPerUnit = defaultUnit;

    // the time the scroller spans: the curve plus a margin, at least what is shown
    double contentEnd() const
    {
        const auto* e = shown();
        const auto len = e != nullptr ? fpcenv::length (*e) : 0.0;
        return std::max (len + 1.0, viewStart + shownLength());
    }
    double shownLength() const { return (double) area().getWidth() / pixelsPerUnit; }
    void setViewStart (double start)
    {
        start = std::clamp (start, 0.0, std::max (0.0, contentEnd() - shownLength()));
        if (start != viewStart)
        {
            viewStart = start;
            repaint();
        }
        if (viewChanged)
            viewChanged();
    }

    // (the round 190xm check: where point i and its segment's tension handle are drawn)
    juce::Point<float> pointPosition (int i) const
    {
        const auto* e = shown();
        return e != nullptr && i >= 0 && i < (int) e->points.size() ? toScreen (fpcenv::startOf (*e, i), e->points[(std::size_t) i].value) : juce::Point<float>();
    }
    juce::Point<float> handlePosition (int i) const
    {
        const auto* e = shown();
        if (e == nullptr || i <= 0 || i >= (int) e->points.size())
            return {};
        const FpcEnvelope played (*e, false);
        const auto from = pointPosition (i - 1), to = pointPosition (i);
        return { (from.x + to.x) * 0.5f, from.y + (to.y - from.y) * played.shape (i, 0.5) };
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::bg0);
        g.fillRect (getLocalBounds());
        // round 191s: FL's View › Background gradient (lighter at the top) and Invert grid off (the ground darker than the
        // lines), as Gross Beat's editor draws them
        if (backgroundGradient)
        {
            g.setGradientFill (juce::ColourGradient (theme::colour::bg0.brighter (0.12f), 0.0f, 0.0f, theme::colour::bg0.darker (0.22f), 0.0f, (float) getHeight(), false));
            g.fillRect (getLocalBounds());
        }
        if (! invertGrid)
        {
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillRect (getLocalBounds());
        }
        const auto r = area();
        // FL's grid: quarter units by quarter levels (a stronger line on each whole unit)
        const auto first = (int) std::ceil (viewStart * 4.0);
        for (int k = std::max (first, 0);; ++k)
        {
            const auto x = toX (k * 0.25);
            if (x > r.getRight() || k - first > 4000)
                break;
            g.setColour (k % 4 == 0 ? theme::colour::bg3 : theme::colour::bg2);
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        }
        for (int k = 0; k <= 4; ++k) // (quarter levels, where the level scroller shows them)
        {
            const auto level = (double) k / 4.0;
            if (level < levelLow - 1.0e-9 || level > levelHigh + 1.0e-9)
                continue;
            g.setColour (k == 2 && isPan() ? theme::colour::bg3 : theme::colour::bg2);
            g.drawHorizontalLine (juce::roundToInt (toScreen (0.0, level).y), r.getX(), r.getRight());
        }

        const auto* e = shown();
        if (e == nullptr || e->points.empty() || ! fpcenv::editable (*e))
            return;
        const FpcEnvelope played (*e, false);
        const auto n = (int) e->points.size();
        std::vector<juce::Point<float>> at;
        for (int i = 0; i < n; ++i)
            at.push_back (pointPosition (i));
        const auto on = fpcenv::enabled (*e);
        const auto colour = theme::colour::accent.withMultipliedAlpha (on ? 1.0f : 0.55f); // (FL draws a switched-off curve too)

        // the D, L and S lines, from the point down, with their tab at the bottom
        g.setFont (juce::FontOptions (9.0f * scale, juce::Font::bold));
        const auto marker = [&] (int i, const char* label, float offset) {
            if (i < 0 || i >= n)
                return;
            const auto p = at[(std::size_t) i];
            g.setColour (theme::colour::textSecondary);
            g.drawVerticalLine (juce::roundToInt (p.x), p.y, r.getBottom());
            const juce::Rectangle<float> tab (p.x + offset, r.getBottom() - 11.0f * scale, 9.0f * scale, 11.0f * scale);
            g.fillRect (tab);
            g.setColour (theme::colour::bg0);
            g.drawText (label, tab, juce::Justification::centred, false);
        };
        marker (fpcenv::marker (*e, fpcenv::decayPoint), "D", 0.0f);
        marker (fpcenv::marker (*e, fpcenv::loopStart), "L", 0.0f);
        marker (fpcenv::marker (*e, fpcenv::sustainPoint), "S", fpcenv::marker (*e, fpcenv::sustainPoint) == fpcenv::marker (*e, fpcenv::loopStart) ? 9.0f * scale : 0.0f);

        // the curve: each segment with the shape the engine plays
        juce::Path path;
        path.startNewSubPath (at[0]);
        for (int i = 1; i < n; ++i)
        {
            const auto from = at[(std::size_t) i - 1], to = at[(std::size_t) i];
            const auto steps = std::clamp (juce::roundToInt (std::abs (to.x - from.x) / 2.0f), 2, 2000);
            for (int k = 1; k <= steps; ++k)
            {
                const auto x = (double) k / steps;
                path.lineTo (from.x + (to.x - from.x) * (float) x, from.y + (to.y - from.y) * played.shape (i, x));
            }
        }
        if (n == 1)
            path.lineTo (r.getRight(), at[0].y);
        g.saveState();
        g.reduceClipRegion (getLocalBounds());
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (1.5f));
        if (! frozen) // (Freeze hides the points)
        {
            for (int i = 1; i < n; ++i)
                if (at[(std::size_t) i].x > at[(std::size_t) i - 1].x + 6.0f)
                {
                    const auto h = handlePosition (i);
                    const auto hot = hotHandle == i;
                    g.setColour (colour);
                    g.drawEllipse (juce::Rectangle<float> ((hot ? 7.0f : 5.0f) * scale, (hot ? 7.0f : 5.0f) * scale).withCentre (h), 1.2f);
                }
            for (int i = 0; i < n; ++i)
            {
                if (selected.count (i) != 0) // (round 191s: a selected point, FL's green ring around its dot, capture 191s)
                {
                    g.setColour (theme::colour::ledOn);
                    g.drawEllipse (juce::Rectangle<float> (9.0f * scale, 9.0f * scale).withCentre (at[(std::size_t) i]), 1.5f);
                }
                g.setColour (i == hotPoint ? theme::colour::accent : theme::colour::textPrimary);
                g.fillRect (juce::Rectangle<float> ((i == hotPoint ? 5.0f : 3.5f) * scale, (i == hotPoint ? 5.0f : 3.5f) * scale).withCentre (at[(std::size_t) i]));
            }
        }
        g.restoreState();
        if (boxing) // (round 191s: Ctrl + left drag's selection box)
        {
            const auto box = juce::Rectangle<float> (boxFrom, boxTo);
            g.setColour (theme::colour::accent.withAlpha (0.15f));
            g.fillRect (box);
            g.setColour (theme::colour::accent);
            g.drawRect (box, 1.0f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        lastMouseTime = fromX (e.position.x);
        const auto p = frozen ? -1 : pointAt (e.position);
        const auto h = frozen || p >= 0 ? -1 : handleAt (e.position);
        if (p != hotPoint || h != hotHandle)
        {
            hotPoint = p;
            hotHandle = h;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hotPoint = hotHandle = -1;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragPoint = dragHandle = -1;
        moved = groupDrag = boxing = false;
        if (focusOnClick && getWantsKeyboardFocus()) // (FL's Options › Focus on click)
            grabKeyboardFocus();
        const auto* env = shown();
        if (env == nullptr || ! change || frozen || ! fpcenv::editable (*env))
            return;
        const auto point = pointAt (e.position);
        const auto handle = point >= 0 ? -1 : handleAt (e.position);
        if (e.mods.isMiddleButtonDown()) // FL: a middle click toggles the point's selection
        {
            if (point >= 0 && selected.erase (point) == 0)
                selected.insert (point);
            repaint();
            return;
        }
        if (! e.mods.isPopupMenu() && point < 0 && handle < 0 && e.mods.isCommandDown()) // FL: Ctrl + left drag selects in a box
        {
            boxing = true;
            boxFrom = boxTo = e.position;
            selected.clear();
            repaint();
            return;
        }
        if (e.mods.isPopupMenu())
        {
            if (point >= 0 && e.mods.isAltDown()) // FL: "delete point"
            {
                if (point > 0)
                    change ([point] (fpc::Envelope& k) { fpcenv::deletePoint (k, point); }, true);
            }
            else if (point >= 0)
                pointMenu (point);
            else if (handle >= 0) // FL: "default tension"
                change ([handle] (fpc::Envelope& k) { fpcenv::setTension (k, handle, 0.0f); }, true);
            else
                addAt (e.position, e.mods); // FL: "add point", then the drag goes on with it
            return;
        }
        if (handle >= 0 && e.mods.isAltDown())
        {
            change ([handle] (fpc::Envelope& k) { fpcenv::setTension (k, handle, 0.0f); }, true);
            return;
        }
        if (point >= 0 && selected.count (point) != 0 && selected.size() > 1) // the selection moves together
        {
            groupDrag = true;
            groupFrom = *env;
            groupAnchor = point;
            return;
        }
        if (point >= 0)
            selected = { point }; // (FL: the dragged point is the selection, as in Gross Beat's editor)
        else if (handle < 0 && ! selected.empty())
        {
            selected.clear(); // (FL: a left click on empty space deselects, capture 191s)
            repaint();
        }
        dragPoint = point;
        dragHandle = handle;
        if (handle >= 0)
        {
            tensionFrom = env->points[(std::size_t) handle].tension;
            tensionSign = tensionDirection (*env, handle);
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        // (FL: a double click on empty space adds a point, as a right click does)
        if (! e.mods.isPopupMenu() && pointAt (e.position) < 0 && handleAt (e.position) < 0)
            addAt (e.position, e.mods);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! change)
            return;
        if (boxing)
        {
            boxTo = e.position;
            const auto box = juce::Rectangle<float> (boxFrom, boxTo);
            selected.clear();
            if (const auto* env = shown())
                for (int i = 0; i < (int) env->points.size(); ++i)
                    if (box.contains (pointPosition (i)))
                        selected.insert (i);
            repaint();
            return;
        }
        if (groupDrag && groupAnchor >= 0 && groupAnchor < (int) groupFrom.points.size())
        {
            // round 191s: every selected point by the anchor's move (snapped as a single point is)
            auto t = fromX (e.position.x);
            auto y = fromY (e.position.y);
            if (snap != e.mods.isAltDown())
            {
                t = std::round (t * 4.0) / 4.0;
                y = std::round (y * 16.0) / 16.0;
            }
            const auto dt = t - fpcenv::startOf (groupFrom, groupAnchor), dl = y - groupFrom.points[(std::size_t) groupAnchor].value;
            const std::vector<int> sel (selected.begin(), selected.end());
            change ([from = groupFrom, sel, dt, dl, s = slide] (fpc::Envelope& k) { fpcenv::moveGroup (k, from, sel, dt, dl, s); }, ! std::exchange (moved, true));
            return;
        }
        if (dragHandle >= 0)
        {
            // up bends the curve up; Ctrl finer (FL: "move tension"). Round 190xw (FL 2026's FPC on screen, raw/t-sheet):
            // one pixel is FL's 0.5 % step (the hint's "Point 2 to 3 tension 20.00%" moved 20 -> 16.5 -> 13 -> 4 up, to
            // 30.5 down), so the whole range takes 200 px and the values stay on FL's 0.5 % grid; Ctrl stays 4x finer
            const auto fine = flmods::ctrl (e.mods);
            const auto per = fine ? 800.0f : 200.0f;
            auto t = std::clamp (tensionFrom + tensionSign * (float) -e.getDistanceFromDragStartY() / per, -1.0f, 1.0f);
            if (! fine)
                t = std::round (t * 200.0f) / 200.0f;
            const auto i = dragHandle;
            change ([i, t] (fpc::Envelope& k) { fpcenv::setTension (k, i, t); }, ! std::exchange (moved, true));
            return;
        }
        if (dragPoint < 0)
            return;
        auto t = fromX (e.position.x);
        auto y = fromY (e.position.y);
        if (snap != e.mods.isAltDown()) // (FL: Snap, Alt inverts it) — quarter units, 1/16 levels
        {
            t = std::round (t * 4.0) / 4.0;
            y = std::round (y * 16.0) / 16.0;
        }
        const auto i = dragPoint;
        change ([i, t, y, s = slide] (fpc::Envelope& k) { fpcenv::movePoint (k, i, t, y, s); }, ! std::exchange (moved, true));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        dragPoint = dragHandle = -1;
        groupDrag = false;
        if (std::exchange (boxing, false))
            repaint();
    }

    // FL's Points selection (the ▾ Options menu; FPC's has no keys for it: FL 2026 shows none and takes none, capture
    // 191s, with Focus on click off and on)
    enum class Command { selectAll, deselectAll, invert, cut, copy, pasteInsert, pasteReplace, duplicate, remove };
    bool commandEnabled (Command c) const
    {
        const auto* env = shown();
        if (env == nullptr || ! fpcenv::editable (*env))
            return false;
        const auto clip = pointClip.has_value() && ! pointClip->points.empty();
        switch (c)
        {
            case Command::selectAll:
            case Command::deselectAll:
            case Command::invert: return true;
            case Command::copy: return ! selected.empty(); // (Freeze editing still lets the points be copied)
            case Command::cut:
            case Command::duplicate:
            case Command::remove: return ! selected.empty() && ! frozen;
            case Command::pasteInsert: return clip && ! frozen;
            case Command::pasteReplace: return clip && ! selected.empty() && ! frozen;
        }
        return false;
    }
    void command (Command c)
    {
        const auto* env = shown();
        if (env == nullptr || ! commandEnabled (c))
            return;
        const auto n = (int) env->points.size();
        const std::vector<int> sel (selected.begin(), selected.end());
        switch (c)
        {
            case Command::selectAll:
            case Command::deselectAll:
            case Command::invert:
            {
                std::set<int> next;
                for (int i = 0; i < n; ++i)
                    if (c == Command::selectAll || (c == Command::invert && selected.count (i) == 0))
                        next.insert (i);
                selected = std::move (next);
                repaint();
                return;
            }
            case Command::copy:
            case Command::cut:
                pointClip = fpcenv::copyPoints (*env, sel);
                if (c == Command::cut && change)
                {
                    selected.clear();
                    change ([sel] (fpc::Envelope& k) { fpcenv::cutPoints (k, sel); }, true);
                }
                return;
            case Command::remove:
                if (change)
                {
                    selected.clear();
                    change ([sel] (fpc::Envelope& k) { fpcenv::deletePoints (k, sel); }, true);
                }
                return;
            case Command::pasteInsert:
            case Command::pasteReplace:
            case Command::duplicate:
            {
                if (! change)
                    return;
                std::vector<int> picked;
                const auto clip = c == Command::duplicate ? fpcenv::PointClip {} : *pointClip;
                change ([c, sel, clip, at = lastMouseTime, &picked] (fpc::Envelope& k) {
                    picked = c == Command::duplicate     ? fpcenv::duplicatePoints (k, sel)
                             : c == Command::pasteInsert ? fpcenv::pasteInsert (k, sel, clip, at)
                                                         : fpcenv::pasteReplace (k, sel, clip);
                }, true);
                selected = std::set<int> (picked.begin(), picked.end());
                repaint();
                return;
            }
        }
    }

    // Type in value... (FL's PointMenu, round 191s): the point's level in percent; with the point selected, every
    // selected point gets it (as Paste value)
    void typeInValue (int i)
    {
        const auto* e = shown();
        if (e == nullptr || i < 0 || i >= (int) e->points.size() || ! change)
            return;
        auto* window = new juce::AlertWindow (tr ("Point value"), tr ("Percent (0 to 100)"), juce::MessageBoxIconType::NoIcon);
        window->addTextEditor ("value", juce::String (e->points[(std::size_t) i].value * 100.0, 1));
        window->addButton (tr ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        window->setComponentID ("fpc.env.typeIn");
        const auto targets = valueTargets (i);
        juce::Component::SafePointer<EnvGraph> self (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([self, window, targets] (int result) {
                                     if (result != 1 || self == nullptr || ! self->change)
                                         return;
                                     const auto v = typedAutomationValue (window->getTextEditorContents ("value").toStdString(), false);
                                     if (! v) // (no number typed: the point stays as it was)
                                         return;
                                     self->change ([targets, v = (double) *v] (fpc::Envelope& k) { fpcenv::setLevels (k, targets, v); }, true);
                                 }),
                                 true);
    }
    // the points a value goes to: the selection when the point is in it, else the point
    std::vector<int> valueTargets (int i) const
    {
        if (selected.count (i) != 0)
            return { selected.begin(), selected.end() };
        return { i };
    }

    // the level scroller: the shown levels (a range inside 0…1)
    void setLevelView (double low, double high)
    {
        const auto span = std::clamp (high - low, 1.0 / 16.0, 1.0);
        low = std::clamp (low, 0.0, 1.0 - span);
        levelLow = low;
        levelHigh = low + span;
        repaint();
        if (viewChanged)
            viewChanged();
    }

    // FL's FrameMouseWheel: the wheel zooms the time about the mouse (Ctrl finer)
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY == 0.0f)
            return;
        const auto step = flmods::ctrl (e.mods) ? 1.05 : 1.25;
        zoomAbout (w.deltaY > 0.0f ? step : 1.0 / step, e.position.x);
    }

    void mouseMagnify (const juce::MouseEvent& e, float s) override { zoomAbout (1.0 / gesture::pinchZoomFactor (s), e.position.x); }

    // the time per pixel changes by `factor` (> 1: closer), the time under `x` stays put
    void zoomAbout (double factor, float x)
    {
        const auto at = fromX (x);
        pixelsPerUnit = std::clamp (pixelsPerUnit * factor, defaultUnit / 16.0, defaultUnit * 16.0);
        viewStart = std::max (0.0, at - (double) (x - area().getX()) / pixelsPerUnit);
        setViewStart (viewStart);
        repaint();
    }

private:
    const fpc::Envelope* shown() const { return envelope ? envelope() : nullptr; }
    bool isPan() const { return pan && pan(); }
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (3.0f * scale, 3.0f * scale); }
    float toX (double t) const { return area().getX() + (float) ((t - viewStart) * pixelsPerUnit); }
    double fromX (float x) const { return std::max (0.0, viewStart + (double) (x - area().getX()) / pixelsPerUnit); }
    double fromY (float y) const
    {
        return std::clamp (levelLow + (double) (area().getBottom() - y) / (double) area().getHeight() * (levelHigh - levelLow), 0.0, 1.0);
    }
    juce::Point<float> toScreen (double t, double level) const
    {
        const auto k = (std::clamp (level, 0.0, 1.0) - levelLow) / std::max (1.0e-9, levelHigh - levelLow);
        return { toX (t), area().getBottom() - (float) k * area().getHeight() };
    }

    int pointAt (juce::Point<float> p) const
    {
        const auto* e = shown();
        const auto n = e != nullptr ? (int) e->points.size() : 0;
        for (int i = n - 1; i >= 0; --i) // (the last one on top: a point dragged onto another stays reachable)
            if (pointPosition (i).getDistanceFrom (p) < 6.0f * scale)
                return i;
        return -1;
    }

    int handleAt (juce::Point<float> p) const
    {
        const auto* e = shown();
        const auto n = e != nullptr ? (int) e->points.size() : 0;
        for (int i = 1; i < n; ++i)
            if (pointPosition (i).x > pointPosition (i - 1).x + 6.0f && handlePosition (i).getDistanceFrom (p) < 5.0f * scale)
                return i;
        return -1;
    }

    // +1 when a larger tension lifts the segment's middle, −1 when it lowers it
    static float tensionDirection (const fpc::Envelope& e, int i)
    {
        auto probe = e;
        const auto t = probe.points[(std::size_t) i].tension;
        const auto level = [&] (float tension) {
            probe.points[(std::size_t) i].tension = tension;
            const FpcEnvelope played (probe, false);
            const auto a = probe.points[(std::size_t) i - 1].value, b = probe.points[(std::size_t) i].value;
            return a + (b - a) * (double) played.shape (i, 0.5);
        };
        const auto up = level (std::min (1.0f, t + 0.05f)) - level (std::max (-1.0f, t - 0.05f));
        return up < 0.0 ? -1.0f : 1.0f;
    }

    void addAt (juce::Point<float> p, const juce::ModifierKeys& mods)
    {
        auto t = fromX (p.x);
        auto y = fromY (p.y);
        if (snap != mods.isAltDown())
            t = std::round (t * 4.0) / 4.0;
        // FL: a new point sticks to the curve within 8 px; Shift puts it on the curve
        if (const auto* e = shown(); e != nullptr && ! e->points.empty())
        {
            const auto onCurve = curveLevelAt (*e, t);
            if (mods.isShiftDown() || std::abs ((double) toScreen (t, onCurve).y - p.y) < 8.0)
                y = onCurve;
        }
        int added = -1;
        change ([t, y, &added] (fpc::Envelope& k) { added = fpcenv::addPoint (k, t, y); }, true);
        dragPoint = added;
        dragHandle = -1;
        moved = true; // (the drag that follows is part of the same undo step)
    }

    // the curve's level at time t (the shapes the engine plays)
    static double curveLevelAt (const fpc::Envelope& e, double t)
    {
        const FpcEnvelope played (e, false);
        const auto n = (int) e.points.size();
        for (int i = 1; i < n; ++i)
        {
            const auto a = fpcenv::startOf (e, i - 1), b = fpcenv::startOf (e, i);
            if (t <= b && b > a)
            {
                const auto x = std::clamp ((t - a) / (b - a), 0.0, 1.0);
                const auto from = e.points[(std::size_t) i - 1].value, to = e.points[(std::size_t) i].value;
                return std::clamp (from + (to - from) * (double) played.shape (i, x), 0.0, 1.0);
            }
        }
        return std::clamp (e.points.back().value, 0.0, 1.0);
    }

    // FL's PointMenu (TMEnvEditor form): Delete; Mode (its 13 curve modes in the form's order); ADSR section (Decay, Loop
    // start, Sustain / loop end); Copy value / Paste value / Type in value... (round 191s). (FPC's envelopes have no
    // arpeggiator: FL clears those entries, REA_rodada190z §2.)
    void pointMenu (int i)
    {
        const auto* e = shown();
        if (e == nullptr || i < 0 || i >= (int) e->points.size())
            return;
        juce::PopupMenu m;
        m.addItem (1, tr ("Delete"), i > 0);
        m.addSectionHeader (tr ("Mode"));
        static const int order[] = { 2, 10, 0, 7, 11, 1, 8, 12, 9, 3, 4, 5, 6 };
        static const char* const modes[] = { "Single curve", "Double curve", "Hold", "Stairs", "Smooth stairs", "Pulse", "Wave",
                                             "Single curve 2", "Double curve 2", "Half sine", "Smooth", "Single curve 3", "Double curve 3" };
        for (const auto k : order)
            m.addItem (100 + k, tr (modes[k]), i > 0, fpcenv::mode (*e, i) == k);
        m.addSectionHeader (tr ("ADSR section"));
        m.addItem (2, tr ("Decay"), true, fpcenv::marker (*e, fpcenv::decayPoint) == i);
        m.addItem (3, tr ("Loop start"), true, fpcenv::marker (*e, fpcenv::loopStart) == i);
        m.addItem (4, tr ("Sustain / loop end"), true, fpcenv::marker (*e, fpcenv::sustainPoint) == i);
        m.addSeparator();
        m.addItem (5, tr ("Copy value"));
        const auto pasted = juce::SystemClipboard::getTextFromClipboard().trim();
        m.addItem (6, tr ("Paste value"), pasted.isNotEmpty() && pasted.containsOnly ("0123456789.-+eE"));
        m.addItem (7, tr ("Type in value...")); // (round 191s)
        getProperties().set ("lynxPointMenuItems", m.getNumItems()); // (the round 190xm check)
        juce::Component::SafePointer<EnvGraph> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [self, i, pasted] (int r) {
            if (self == nullptr || r == 0 || ! self->change)
                return;
            if (r == 5)
            {
                if (const auto* k = self->shown(); k != nullptr && i < (int) k->points.size())
                    juce::SystemClipboard::copyTextToClipboard (juce::String ((float) k->points[(std::size_t) i].value));
                return;
            }
            if (r == 7)
            {
                self->typeInValue (i);
                return;
            }
            if (r == 6) // (FL: the selected points' level, 190hg §3; the clicked one when it is not selected)
            {
                self->change ([targets = self->valueTargets (i), v = std::clamp (pasted.getDoubleValue(), 0.0, 1.0)] (fpc::Envelope& k) {
                    fpcenv::setLevels (k, targets, v);
                }, true);
                return;
            }
            self->change ([i, r, v = std::clamp (pasted.getDoubleValue(), 0.0, 1.0)] (fpc::Envelope& k) {
                if (r == 1)
                    fpcenv::deletePoint (k, i);
                else if (r >= 2 && r <= 4)
                    fpcenv::toggleMarker (k, r == 2 ? fpcenv::decayPoint : r == 3 ? fpcenv::loopStart : fpcenv::sustainPoint, i);
                else if (r == 6 && i < (int) k.points.size())
                    k.points[(std::size_t) i].value = v;
                else if (r >= 100)
                    fpcenv::setMode (k, i, r - 100);
            }, true);
        });
    }

    int hotPoint = -1, hotHandle = -1, dragPoint = -1, dragHandle = -1;
    bool moved = false;
    float tensionFrom = 0.0f, tensionSign = 1.0f;
    // round 191s: the selection box, the group drag
    bool boxing = false, groupDrag = false;
    juce::Point<float> boxFrom, boxTo;
    fpc::Envelope groupFrom;
    int groupAnchor = -1;
};

// FL's TimeScroller under the graph (TQuickScroller): the shown time within the curve's; drag the lit part to scroll, an
// arrow scrolls by an eighth of the shown time
class EnvScroller final : public juce::Component
{
public:
    EnvGraph* graph = nullptr;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        const auto a = arrows();
        g.setColour (theme::colour::textSecondary);
        for (int side = 0; side < 2; ++side)
        {
            const auto r = (side == 0 ? a.first : a.second).toFloat().reduced (3.0f, 4.0f);
            juce::Path p;
            if (side == 0)
                p.addTriangle (r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getCentreY());
            else
                p.addTriangle (r.getX(), r.getY(), r.getX(), r.getBottom(), r.getRight(), r.getCentreY());
            g.fillPath (p);
        }
        g.setColour (theme::colour::bg4);
        g.fillRoundedRectangle (thumb().toFloat().reduced (0.0f, 2.0f), 2.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (graph == nullptr)
            return;
        const auto a = arrows();
        if (a.first.contains (e.getPosition()) || a.second.contains (e.getPosition()))
        {
            graph->setViewStart (graph->viewStart + graph->shownLength() / 8.0 * (a.first.contains (e.getPosition()) ? -1.0 : 1.0));
            dragFrom = -1.0;
            return;
        }
        dragFrom = graph->viewStart;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (graph == nullptr || dragFrom < 0.0)
            return;
        const auto track = trackArea();
        graph->setViewStart (dragFrom + (double) e.getDistanceFromDragStartX() / std::max (1, track.getWidth()) * graph->contentEnd());
    }

private:
    std::pair<juce::Rectangle<int>, juce::Rectangle<int>> arrows() const
    {
        const auto w = getHeight();
        return { getLocalBounds().withWidth (w), getLocalBounds().withTrimmedLeft (getWidth() - w) };
    }
    juce::Rectangle<int> trackArea() const { return getLocalBounds().reduced (getHeight(), 0); }
    juce::Rectangle<int> thumb() const
    {
        const auto track = trackArea();
        if (graph == nullptr)
            return track;
        const auto end = std::max (1.0e-9, graph->contentEnd());
        const auto x0 = track.getX() + (int) std::round (graph->viewStart / end * track.getWidth());
        const auto w = std::max (8, (int) std::round (graph->shownLength() / end * track.getWidth()));
        return { std::min (x0, track.getRight() - w), track.getY(), std::min (w, track.getWidth()), track.getHeight() };
    }

    double dragFrom = -1.0;
};

// the GlobalPanel's buttons FPC shows: Freeze ("Freeze editing / hide points"), Snap ("Snap to grid"), Slide ("Slide
// succeeding points / regions", on by default) — drawn as FL's glyphs (snowflake, magnet, double arrow)
class EnvToolButton final : public juce::Button
{
public:
    enum Glyph { freeze, snap, slide };
    explicit EnvToolButton (Glyph k) : juce::Button ({}), glyph (k) { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto on = getToggleState();
        const auto c = on ? theme::colour::accent : (over ? theme::colour::textPrimary : theme::colour::textDisabled);
        const auto r = getLocalBounds().toFloat().reduced (3.0f);
        const auto m = r.getCentre();
        const auto s = std::min (r.getWidth(), r.getHeight()) * 0.5f;
        g.setColour (c);
        juce::Path p;
        if (glyph == freeze)
        {
            for (int k = 0; k < 3; ++k)
            {
                const auto a = juce::MathConstants<float>::pi * (float) k / 3.0f;
                p.startNewSubPath (m.x - s * std::cos (a), m.y - s * std::sin (a));
                p.lineTo (m.x + s * std::cos (a), m.y + s * std::sin (a));
            }
            g.strokePath (p, juce::PathStrokeType (1.4f));
        }
        else if (glyph == snap)
        {
            p.addCentredArc (m.x, m.y - s * 0.1f, s * 0.75f, s * 0.75f, 0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true);
            g.strokePath (p, juce::PathStrokeType (s * 0.45f));
        }
        else
        {
            p.startNewSubPath (m.x - s, m.y);
            p.lineTo (m.x + s, m.y);
            g.strokePath (p, juce::PathStrokeType (1.6f));
            juce::Path heads;
            heads.addTriangle (m.x - s - 1.0f, m.y, m.x - s * 0.35f, m.y - s * 0.6f, m.x - s * 0.35f, m.y + s * 0.6f);
            heads.addTriangle (m.x + s + 1.0f, m.y, m.x + s * 0.35f, m.y - s * 0.6f, m.x + s * 0.35f, m.y + s * 0.6f);
            g.fillPath (heads);
        }
    }

private:
    Glyph glyph;
};

// Round 191s (#472's rest): FL's LevelScroller right of the graph (TQuickScroller 17 × 99, LevelScrollerChange): the shown
// levels inside 0…1. ^ / v scroll by an eighth of them, the lit part drags them, its ends zoom (as FL's scrollers), a
// double click shows every level again
class LevelScroller final : public juce::Component
{
public:
    EnvGraph* graph = nullptr;

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg1);
        const auto a = arrows();
        g.setColour (theme::colour::textSecondary);
        for (int side = 0; side < 2; ++side)
        {
            const auto r = (side == 0 ? a.first : a.second).toFloat().reduced (4.0f, 3.0f);
            juce::Path p;
            if (side == 0)
                p.addTriangle (r.getX(), r.getBottom(), r.getRight(), r.getBottom(), r.getCentreX(), r.getY());
            else
                p.addTriangle (r.getX(), r.getY(), r.getRight(), r.getY(), r.getCentreX(), r.getBottom());
            g.fillPath (p);
        }
        g.setColour (theme::colour::bg4);
        g.fillRoundedRectangle (thumb().toFloat().reduced (2.0f, 0.0f), 2.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        mode = Mode::none;
        if (graph == nullptr)
            return;
        const auto a = arrows();
        const auto span = graph->levelHigh - graph->levelLow;
        if (a.first.contains (e.getPosition()) || a.second.contains (e.getPosition()))
        {
            const auto up = a.first.contains (e.getPosition()) ? 1.0 : -1.0;
            graph->setLevelView (graph->levelLow + up * span / 8.0, graph->levelHigh + up * span / 8.0);
            return;
        }
        const auto t = thumb();
        const auto edge = std::max (3, t.getHeight() / 5);
        mode = std::abs (e.y - t.getY()) <= edge ? Mode::top : std::abs (e.y - t.getBottom()) <= edge ? Mode::bottom : Mode::move;
        fromLow = graph->levelLow;
        fromHigh = graph->levelHigh;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (graph == nullptr || mode == Mode::none)
            return;
        const auto d = -(double) e.getDistanceFromDragStartY() / std::max (1, track().getHeight());
        if (mode == Mode::move)
            graph->setLevelView (fromLow + d, fromHigh + d);
        else if (mode == Mode::top)
            graph->setLevelView (fromLow, std::clamp (fromHigh + d, fromLow + 1.0 / 16.0, 1.0));
        else
            graph->setLevelView (std::clamp (fromLow + d, 0.0, fromHigh - 1.0 / 16.0), fromHigh);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (graph != nullptr)
            graph->setLevelView (0.0, 1.0);
    }

    juce::Rectangle<int> thumb() const
    {
        const auto r = track();
        if (graph == nullptr)
            return r;
        const auto top = r.getY() + juce::roundToInt ((1.0 - graph->levelHigh) * r.getHeight());
        const auto bottom = r.getY() + juce::roundToInt ((1.0 - graph->levelLow) * r.getHeight());
        return { r.getX(), top, r.getWidth(), std::max (6, bottom - top) };
    }

private:
    enum class Mode { none, move, top, bottom };
    std::pair<juce::Rectangle<int>, juce::Rectangle<int>> arrows() const
    {
        const auto h = getWidth();
        return { getLocalBounds().withHeight (h), getLocalBounds().withTrimmedTop (getHeight() - h) };
    }
    juce::Rectangle<int> track() const { return getLocalBounds().reduced (0, getWidth()); }
    Mode mode = Mode::none;
    double fromLow = 0.0, fromHigh = 1.0;
};

// FL's MenuBtn at the GlobalPanel's left (15 × 17, "Options"): the ▾ that opens the EnvOptionsMenu
class EnvMenuButton final : public juce::Button
{
public:
    EnvMenuButton() : juce::Button ("options") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat();
        const auto w = std::min (r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        juce::Path p;
        p.addTriangle (c.x - w * 0.5f, c.y - w * 0.3f, c.x + w * 0.5f, c.y - w * 0.3f, c.x, c.y + w * 0.35f);
        g.setColour (down || over ? theme::colour::textPrimary : theme::colour::textSecondary);
        g.fillPath (p);
    }
};

// FL's VolEnvelopeBtn / PanEnvelopeBtn (13 × 67 TQuickBtn, captions VOLUME / PAN): the caption written upwards, so the
// whole word fits the narrow tab (issue #472 shot review, round 190xm: the horizontal text was cut to "V…" / "P…")
class VerticalTab final : public juce::TextButton
{
public:
    VerticalTab()
    {
        // (round 190zg) the text-fit check measures the turned caption along the tab's height, as paintButton draws it
        getProperties().set ("lynxTextFitFont", (double) theme::type::caption);
        getProperties().set ("lynxTextFitBold", true);
        getProperties().set ("lynxTextFitVertical", true);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto on = getToggleState();
        g.setColour (on ? theme::colour::accent : (over || down ? theme::colour::bg5 : theme::colour::bg4));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? theme::colour::textPrimary : theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::caption, true));
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
        g.drawText (getButtonText(), juce::Rectangle<float> (r.getHeight(), r.getWidth()).withCentre (r.getCentre()), juce::Justification::centred, false);
    }
};

class EnvEditor final : public juce::Component
{
public:
    std::function<const fpc::Envelope*()> envelope; // the pad's envelope of the shown tab (nullptr: FL's default is shown)
    std::function<bool()> pan;
    std::function<void (const std::function<void (fpc::Envelope&)>&, bool)> change; // (edit, undoable)
    int shownKey = 0; // (round 191s: which pad / tab is shown; another one drops the point selection)

    EnvEditor()
    {
        graph.envelope = [this] { return shown(); };
        graph.pan = [this] { return pan && pan(); };
        graph.change = [this] (const std::function<void (fpc::Envelope&)>& f, bool undoable) {
            if (change)
                change (f, undoable);
        };
        graph.viewChanged = [this] { scroller.repaint(); levelScroller.repaint(); };
        scroller.graph = &graph;
        levelScroller.graph = &graph;
        graph.setWantsKeyboardFocus (true); // (round 191s: FL's Options › Focus on click; a click takes the keys only then)
        graph.setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (graph);
        addAndMakeVisible (scroller);
        levelScroller.setComponentID ("fpc.env.levels");
        addAndMakeVisible (levelScroller);
        ui::setHint (menuButton, tr ("Options"));
        menuButton.setComponentID ("fpc.env.menu");
        menuButton.setWantsKeyboardFocus (false);
        menuButton.onClick = [this] {
            optionsMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
        };
        addAndMakeVisible (menuButton);
        // (the round 191s check: the ▾ menu's entries, running one by its text, and Type in value... on a point)
        menuButton.getProperties().set ("lynxOptionsMenu", juce::var (juce::var::NativeFunction ([this] (const juce::var::NativeFunctionArgs& a) -> juce::var {
            const auto menu = optionsMenu();
            juce::StringArray texts;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            {
                auto& item = it.getItem();
                if (a.numArguments > 0 && item.text == a.arguments[0].toString())
                {
                    if (! item.isEnabled)
                        return "disabled";
                    if (item.action)
                        item.action();
                    return "ran";
                }
                if (item.isSectionHeader || item.text.isNotEmpty())
                    texts.add ((item.isSectionHeader ? "#" : "") + item.text + (item.isEnabled || item.isSectionHeader ? "" : " (off)"));
            }
            return a.numArguments > 0 ? juce::var ("missing") : juce::var (texts.joinIntoString ("|"));
        })));
        menuButton.getProperties().set ("lynxSaveState", juce::var (juce::var::NativeFunction ([this] (const juce::var::NativeFunctionArgs& a) -> juce::var {
            return a.numArguments > 0 && saveStateTo (juce::File (a.arguments[0].toString()));
        })));
        menuButton.getProperties().set ("lynxOpenState", juce::var (juce::var::NativeFunction ([this] (const juce::var::NativeFunctionArgs& a) -> juce::var {
            return a.numArguments > 0 && loadStateFile (juce::File (a.arguments[0].toString()));
        })));
        graph.getProperties().set ("lynxTypeIn", juce::var (juce::var::NativeFunction ([this] (const juce::var::NativeFunctionArgs& a) -> juce::var {
            graph.typeInValue (a.numArguments > 0 ? (int) a.arguments[0] : 0);
            return {};
        })));

        ui::setHint (enable, tr ("Enable envelope"));
        enable.onChange = [this] (bool on) { edit ([on] (fpc::Envelope& e) { fpcenv::setEnabled (e, on); }); };
        addAndMakeVisible (enable);
        // FL's wheels: ATT / DEC / REL 0…256 (128 = the times as drawn), SUS −128…128 (0)
        static const char* const hints[] = { "Attack time scale", "Decay time scale", "Sustain level offset", "Release time scale" };
        for (int k = 0; k < 4; ++k)
        {
            auto& w = knobs[(std::size_t) k];
            const auto which = (fpcenv::Knob) k;
            w.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            w.setRange (fpcenv::knobMin (which), fpcenv::knobMax (which), 1.0);
            w.setDoubleClickReturnValue (true, fpcenv::knobDefault (which));
            w.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            w.setPopupDisplayEnabled (true, true, nullptr);
            if (which == fpcenv::sustain)
                w.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v / 1.28)) + " %"; };
            else
                w.textFromValueFunction = [] (double v) { return juce::String (v / 128.0, 2) + "x"; };
            ui::setHint (w, tr (hints[k]));
            w.onDragStart = [this] { knobDragging = true; knobMoved = false; };
            w.onDragEnd = [this] { knobDragging = false; };
            w.onValueChange = [this, &w, which] {
                if (loading)
                    return;
                const auto v = juce::roundToInt (w.getValue());
                const auto undoable = ! knobDragging || ! std::exchange (knobMoved, true);
                if (change)
                    change ([which, v] (fpc::Envelope& e) { fpcenv::setKnob (e, which, v); }, undoable);
            };
            w.setComponentID ("fpc.env." + juce::String (juce::StringArray { "att", "dec", "sus", "rel" }[k]));
            addAndMakeVisible (w);
        }
        enable.setComponentID ("fpc.env.enable");
        graph.setComponentID ("fpc.env.graph");
        ui::setHint (freezeButton, tr ("Freeze editing / hide points"));
        ui::setHint (snapButton, tr ("Snap to grid"));
        ui::setHint (slideButton, tr ("Slide succeeding points / regions"));
        slideButton.setToggleState (true, juce::dontSendNotification);
        freezeButton.onClick = [this] { graph.frozen = freezeButton.getToggleState(); graph.repaint(); };
        snapButton.onClick = [this] { graph.snap = snapButton.getToggleState(); };
        slideButton.onClick = [this] { graph.slide = slideButton.getToggleState(); };
        for (auto* b : { &freezeButton, &snapButton, &slideButton })
        {
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
        }
    }

    // the controls follow the envelope (the pad or the tab changed, or an edit / undo)
    void refresh()
    {
        const juce::ScopedValueSetter<bool> guard (loading, true);
        const auto* e = shown();
        const auto ok = e != nullptr && fpcenv::editable (*e);
        // (round 191s: another pad or tab, or a reload: the selection was the other envelope's)
        if (shownKey != lastShownKey)
            graph.selected.clear(), lastShownKey = shownKey;
        while (! graph.selected.empty() && (e == nullptr || *graph.selected.rbegin() >= (int) e->points.size()))
            graph.selected.erase (std::prev (graph.selected.end()));
        enable.set (ok && fpcenv::enabled (*e));
        enable.setEnabled (ok);
        for (int k = 0; k < 4; ++k)
        {
            knobs[(std::size_t) k].setEnabled (ok);
            if (ok && ! knobs[(std::size_t) k].isMouseButtonDown())
                knobs[(std::size_t) k].setValue (fpcenv::knob (*e, (fpcenv::Knob) k), juce::dontSendNotification);
        }
        graph.repaint();
        scroller.repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg3);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::caption));
        static const char* const names[] = { "ATT", "DEC", "SUS", "REL" };
        for (int k = 0; k < 4; ++k) // (EnvAttLabel… at 20 / 43 / 66 / 89, 24 down, 18 × 8)
            g.drawText (names[k], fl (18 + 23 * k, 128, 22, 9), juce::Justification::centred, false);
    }

    void resized() override
    {
        // TMEnvEditor in FPC's form: EnvVisual 269 × 103, EnvPanel at 104 (the switch and the four wheels), TimeScroller
        // at (152, 103) 118 wide, GlobalPanel at (152, 120) 117 wide with the buttons at its right
        // (round 191s: FL's LevelScroller takes the graph's right edge, as FPC's shot shows: the graph 253 wide, the
        // scroller 15, ending where the time scroller ends)
        graph.setBounds (fl (0, 0, 253, 103));
        levelScroller.setBounds (fl (254, 0, 15, 103));
        menuButton.setBounds (fl (152, 120, 15, 17));
        enable.setBounds (fl (1, 105, 16, 16));
        for (int k = 0; k < 4; ++k)
            knobs[(std::size_t) k].setBounds (fl (19 + 23 * k, 107, 20, 20));
        scroller.setBounds (fl (152, 104, 117, 15));
        slideButton.setBounds (fl (251, 120, 18, 17));
        snapButton.setBounds (fl (233, 120, 18, 17));
        freezeButton.setBounds (fl (215, 120, 18, 17));
    }

    EnvGraph graph; // (public for the round 190xm check)
    Led enable;
    std::array<juce::Slider, 4> knobs;
    LevelScroller levelScroller; // (round 191s)
    EnvMenuButton menuButton;

    // FL's EnvOptionsMenu as FPC shows it (TMEnvEditor's form in FPC_x64.dll, fpc190q/dfm/TMENVEDITOR.txt; FL 2026's menu
    // on an FPC pad, capture 191s): State (Presets ›, Open state file..., Save state file..., Copy state, Paste state),
    // Points selection (Select all … Delete, no keys), Tools (Make all loop, Insert point at locator: greyed, FPC's envelope
    // shows no locator; Flip vertically, Scale levels..., Normalize levels, Decimate points..., Filter..., Smooth up...,
    // Smooth up abrupt changes, Turn all points smooth, Create sequence..., Analyze audio file...), Options (Focus on
    // click), View (Background gradient, Invert grid). FPC has no Reset / Prepare for smooth editing (Gross Beat's).
    juce::PopupMenu optionsMenu()
    {
        juce::PopupMenu m;
        const auto* e = shown();
        const auto ok = e != nullptr && fpcenv::editable (*e) && change != nullptr;
        m.addSectionHeader (tr ("State"));
        {
            juce::PopupMenu presets;
            for (const auto& f : presetFiles())
                presets.addItem (f.getFileNameWithoutExtension(), ok, false, [this, f] { loadStateFile (f); });
            m.addSubMenu (tr ("Presets"), presets, ok && presets.getNumItems() > 0);
        }
        m.addItem (tr ("Open state file..."), ok, false, [this] { openStateFile(); });
        m.addItem (tr ("Save state file..."), e != nullptr && fpcenv::editable (*e), false, [this] { saveStateFile(); });
        m.addSeparator();
        m.addItem (tr ("Copy state"), ok, false, [this] {
            if (const auto* k = shown())
                stateClip = *k;
        });
        m.addItem (tr ("Paste state"), ok && stateClip.has_value(), false, [this] {
            graph.selected.clear();
            if (stateClip)
                edit ([c = *stateClip] (fpc::Envelope& k) { fpcenv::pasteState (k, c); });
        });
        m.addSectionHeader (tr ("Points selection"));
        using C = EnvGraph::Command;
        const auto item = [this, &m, ok] (const juce::String& text, C c) {
            m.addItem (text, ok && graph.commandEnabled (c), false, [this, c] { graph.command (c); });
        };
        item (tr ("Select all"), C::selectAll);
        item (tr ("Deselect all"), C::deselectAll);
        item (tr ("Invert"), C::invert);
        item (tr ("Cut"), C::cut);
        item (tr ("Copy"), C::copy);
        item (tr ("Paste (insert)"), C::pasteInsert);
        item (tr ("Paste (replace)"), C::pasteReplace);
        item (tr ("Duplicate"), C::duplicate);
        item (tr ("Delete"), C::remove);
        m.addColumnBreak();
        m.addSectionHeader (tr ("Tools"));
        m.addItem (tr ("Make all loop"), ok, false, [this] { edit ([] (fpc::Envelope& k) { fpcenv::makeAllLoop (k); }); });
        m.addItem (tr ("Insert point at locator"), false, false, nullptr); // (FL greys it while no locator is shown)
        m.addItem (tr ("Flip vertically"), ok, false, [this] { edit ([] (fpc::Envelope& k) { fpcenv::flipLevels (k); }); });
        m.addItem (tr ("Scale levels..."), ok, false, [this] { openTool (audiotools::Tool::scaleLevels); });
        m.addItem (tr ("Normalize levels"), ok, false, [this] { edit ([] (fpc::Envelope& k) { fpcenv::normalizeLevels (k); }); });
        m.addItem (tr ("Decimate points..."), ok, false, [this] {
            // (FL refuses hold, single-curve and smooth points: the shared editor's check, capture 190mf A1)
            if (const auto* k = shown())
                for (int i = 1; i < (int) k->points.size(); ++i)
                    if (const auto md = fpcenv::mode (*k, i); md == 0 || md == 2 || md == 10)
                    {
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Can't decimate"),
                                                                tr ("The envelope contains points with curve modes that aren't compatible with decimation."));
                        return;
                    }
            openTool (audiotools::Tool::decimate);
        });
        m.addItem (tr ("Filter..."), ok, false, [this] { openTool (audiotools::Tool::envFilter); });
        m.addItem (tr ("Smooth up..."), ok, false, [this] { openTool (audiotools::Tool::smoothUp); });
        m.addItem (tr ("Smooth up abrupt changes"), ok, false, [this] {
            // (the Smooth up form's work at its defaults, without the form: FL's manual "quick removal of spikey changes")
            if (const auto* k = shown())
            {
                FpcToolHost host (*this);
                host.load (*k);
                audioedit::smoothUp (host.env, 0.5, 0.5, 0.5, 0.5, 0.0, 0.5);
                edit ([out = host.result()] (fpc::Envelope& x) { x = out; });
            }
        });
        m.addItem (tr ("Turn all points smooth"), ok, false, [this] { edit ([] (fpc::Envelope& k) { fpcenv::makePointsSmooth (k); }); });
        m.addItem (tr ("Create sequence..."), ok, false, [this] { openTool (audiotools::Tool::createSequence); });
        m.addItem (tr ("Analyze audio file..."), ok, false, [this] { analyzeAudioFile(); });
        m.addSectionHeader (tr ("Options"));
        m.addItem (tr ("Focus on click"), true, EnvGraph::focusOnClick, [] { EnvGraph::focusOnClick = ! EnvGraph::focusOnClick; });
        m.addSectionHeader (tr ("View"));
        m.addItem (tr ("Background gradient"), true, EnvGraph::backgroundGradient, [this] {
            EnvGraph::backgroundGradient = ! EnvGraph::backgroundGradient;
            graph.repaint();
        });
        m.addItem (tr ("Invert grid"), true, EnvGraph::invertGrid, [this] {
            EnvGraph::invertGrid = ! EnvGraph::invertGrid;
            graph.repaint();
        });
        return m;
    }

    // State › Presets: FPC's envelope presets from the user's FL installation (Plugins\Fruity\Generators\FPC\Data\Envelopes;
    // read, never shipped), in FL's order
    static juce::Array<juce::File> presetFiles()
    {
        static const juce::Array<juce::File> files = [] {
            juce::Array<juce::File> out;
            const auto fl = findFlStudio();
            if (fl.installDir.isDirectory())
                out = fl.installDir.getChildFile ("Plugins").getChildFile ("Fruity").getChildFile ("Generators").getChildFile ("FPC")
                          .getChildFile ("Data").getChildFile ("Envelopes").findChildFiles (juce::File::findFiles, false, "*.fnv");
            std::sort (out.begin(), out.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
            return out;
        }();
        return files;
    }
    static juce::File stateFolder() { return platform::documentsFolder().getChildFile ("LYNX/Envelope states"); }

    bool loadStateFile (const juce::File& file)
    {
        juce::MemoryBlock data;
        const auto* e = shown();
        if (e == nullptr || file.getSize() > 4 * 1024 * 1024 || ! file.loadFileAsData (data))
            return false;
        const auto loaded = fpcenv::readStateFile ((const std::uint8_t*) data.getData(), data.getSize(), *e);
        if (! loaded)
        {
            ui::postHint ({ tr ("Not an envelope state file: {0}", { file.getFileName() }), {} }, 3000);
            return false;
        }
        graph.selected.clear();
        edit ([l = *loaded] (fpc::Envelope& k) { k = l; });
        return true;
    }
    void openStateFile()
    {
        const auto folder = stateFolder();
        folder.createDirectory();
        chooser = ui::makeFileChooser (tr ("Open state file"), folder, "*.fnv");
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [safe = juce::Component::SafePointer<EnvEditor> (this)] (const juce::FileChooser& c) {
                               if (safe != nullptr && c.getResult().existsAsFile())
                                   safe->loadStateFile (c.getResult());
                           });
    }
    bool saveStateTo (const juce::File& target)
    {
        const auto* e = shown();
        if (e == nullptr)
            return false;
        const auto file = target.withFileExtension ("fnv");
        const auto bytes = fpcenv::writeStateFile (*e);
        juce::String why;
        if (safewrite::writeData (file, bytes.data(), bytes.size(), why))
            return true;
        ui::postHint ({ tr ("Not written: {0}. {1} was not changed.", { tr (why), file.getFileName() }), {} }, 6000);
        return false;
    }
    void saveStateFile()
    {
        const auto folder = stateFolder();
        folder.createDirectory();
        chooser = ui::makeFileChooser (tr ("Save state file"), folder, "*.fnv");
        ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                        | juce::FileBrowserComponent::warnAboutOverwriting,
                           [safe = juce::Component::SafePointer<EnvEditor> (this)] (const juce::FileChooser& c) {
                               if (safe != nullptr && c.getResult() != juce::File())
                                   safe->saveStateTo (c.getResult());
                           });
    }

private:
    const fpc::Envelope* shown() const
    {
        if (const auto* e = envelope ? envelope() : nullptr)
            return e;
        static const auto volume = fpcenv::defaultEnvelope (0), panned = fpcenv::defaultEnvelope (1);
        return pan && pan() ? &panned : &volume;
    }

    void edit (const std::function<void (fpc::Envelope&)>& f)
    {
        if (! loading && change)
            change (f, true);
    }

    EnvScroller scroller;
    EnvToolButton freezeButton { EnvToolButton::freeze }, snapButton { EnvToolButton::snap }, slideButton { EnvToolButton::slide };
    bool loading = false, knobDragging = false, knobMoved = false;

    // ---- round 191s: the Tools' forms (LYNX's Edison envelope tools, as Gross Beat's and the automation clips' use) on
    // the shown envelope: its points over its length as an envelope 0…1; a form's moves show at once (no undo step), its
    // Accept is one undo step, its Cancel puts the points back
    struct FpcToolHost final : audiotools::Host
    {
        explicit FpcToolHost (EnvEditor& e) : editor (e) {}
        EnvEditor& editor;
        audioedit::Document doc;
        audioedit::Envelope env;
        fpc::Envelope original;
        double span = 1.0;
        audioedit::NoiseProfile noise;
        audioedit::Audio emptyClip;
        bool detached = false;

        void load (const fpc::Envelope& e)
        {
            original = e;
            span = std::max (1.0, fpcenv::length (e));
            doc.audio.sampleRate = 1.0;
            doc.audio.channels.assign (1, std::vector<float> ((std::size_t) std::max (1, (int) std::lround (span)), 0.0f));
            env.points.clear();
            for (int i = 0; i < (int) e.points.size(); ++i)
                env.points.push_back ({ fpcenv::startOf (e, i) / span, std::clamp (e.points[(std::size_t) i].value, 0.0, 1.0), e.points[(std::size_t) i].tension });
        }
        // the envelope back as FPC's points: a point at a time one had keeps that one's mode, a new one is a Single curve;
        // the ADSR markers stay on their indices while they exist
        fpc::Envelope result() const
        {
            auto e = env;
            e.sort();
            auto out = original;
            out.points.clear();
            double prev = 0.0;
            for (std::size_t i = 0; i < e.points.size(); ++i)
            {
                const auto t = i == 0 ? 0.0 : std::max (prev, std::clamp (e.points[i].x, 0.0, 1.0) * span);
                fpc::EnvelopePoint p;
                p.time = i == 0 ? 0.0 : t - prev;
                p.value = std::clamp (e.points[i].y, 0.0, 1.0);
                p.tension = e.points[i].tension;
                p.type = 0;
                for (int k = 0; k < (int) original.points.size(); ++k)
                    if (std::abs (fpcenv::startOf (original, k) - t) < 1.0e-9)
                    {
                        p.type = original.points[(std::size_t) k].type;
                        break;
                    }
                prev = t;
                out.points.push_back (p);
            }
            for (int m = 0; m < 3; ++m)
                if (out.tail[(std::size_t) (2 + m)] >= (int) out.points.size())
                    out.tail[(std::size_t) (2 + m)] = -1;
            return out;
        }
        const audioedit::Document& toolDocument() const override { return doc; }
        audioedit::Range toolSelection() const override { return { 0, (std::int64_t) doc.audio.channels[0].size() }; }
        void toolApply (const juce::String&, audioedit::Document, audioedit::Range) override {}
        void toolPreview (const audioedit::Audio&) override {}
        void toolStopPreview() override {}
        double toolBpm() const override { return 60.0; }
        audioedit::NoiseProfile& toolNoiseProfile() override { return noise; }
        const audioedit::Audio& toolClipboard() const override { return emptyClip; }
        audioedit::Envelope* toolEnvelope() override { return &env; }
        double toolEnvelopeUnity() const override { return 1.0; }
        void toolEnvelopeChanged (bool commit, const juce::String&) override
        {
            if (detached || editor.change == nullptr)
                return;
            auto out = result();
            if (commit) // one undo step from the points before the form
            {
                editor.change ([o = original] (fpc::Envelope& k) { k = o; }, false);
                editor.change ([out] (fpc::Envelope& k) { k = out; }, true);
                original = out;
            }
            else
                editor.change ([out] (fpc::Envelope& k) { k = out; }, false);
        }
        juce::Component& toolComponent() override { return editor; }
    };
    std::unique_ptr<FpcToolHost> toolHost;
    int lastShownKey = -1;
    juce::Component::SafePointer<juce::DocumentWindow> toolWindow;
    static inline std::optional<fpc::Envelope> stateClip; // (State › Copy state)
    std::unique_ptr<juce::FileChooser> chooser;

public:
    ~EnvEditor() override
    {
        if (toolHost != nullptr)
            toolHost->detached = true;
        if (toolWindow != nullptr)
            delete toolWindow.getComponent();
    }

    void openTool (audiotools::Tool tool)
    {
        const auto* e = shown();
        if (e == nullptr || change == nullptr)
            return;
        if (toolWindow != nullptr)
            delete toolWindow.getComponent(); // (one tool window at a time)
        toolHost = std::make_unique<FpcToolHost> (*this);
        toolHost->load (*e);
        toolWindow = openToolWindow (audiotools::makeToolPanel (*toolHost, tool), tr (audiotools::toolTitle (tool)), "fpc-envelope-tool");
    }

    // Tools › Analyze audio file... (the shared editor's: the file's level over the envelope's length, loud at the top)
    void analyzeAudioFile()
    {
        chooser = ui::makeFileChooser (tr ("Analyze audio file"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
        ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [safe = juce::Component::SafePointer<EnvEditor> (this)] (const juce::FileChooser& c) {
                               if (safe != nullptr && c.getResult().existsAsFile())
                                   safe->analyze (c.getResult());
                           });
    }
    bool analyze (const juce::File& file)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        const auto* e = shown();
        if (reader == nullptr || reader->lengthInSamples <= 0 || e == nullptr)
            return false;
        constexpr int slices = 1024;
        const auto total = std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 1200.0));
        std::vector<float> peaks (slices, 0.0f);
        const auto channels = (int) juce::jlimit (1u, 2u, reader->numChannels);
        juce::AudioBuffer<float> block (channels, 8192);
        for (juce::int64 pos = 0; pos < total; pos += block.getNumSamples())
        {
            const auto n = (int) std::min<juce::int64> (block.getNumSamples(), total - pos);
            reader->read (&block, 0, n, pos, true, channels > 1);
            for (int i = 0; i < n; ++i)
            {
                auto v = 0.0f;
                for (int ch = 0; ch < channels; ++ch)
                    v = juce::jmax (v, std::abs (block.getSample (ch, i)));
                auto& peak = peaks[(std::size_t) std::min<juce::int64> (slices - 1, (pos + i) * slices / total)];
                peak = juce::jmax (peak, v);
            }
        }
        graph.selected.clear();
        edit ([peaks, span = std::max (1.0, fpcenv::length (*e))] (fpc::Envelope& k) { fpcenv::fromLevels (k, peaks, span); });
        return true;
    }
};

// one layer of the pad (FL's WPHiddenLayer row, 465 × 29): number, volume / pan / tune wheels, its sample, its velocity range
class LayerRow final : public juce::Component
{
public:
    LayerRow()
    {
        for (auto* k : { &volume, &pan, &tune })
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k->setPopupDisplayEnabled (true, true, nullptr);
            addAndMakeVisible (*k);
        }
        volume.setRange (0.0, 127.0, 1.0);
        volume.setDoubleClickReturnValue (true, 100.0);
        pan.setRange (-128.0, 128.0, 1.0);
        pan.setDoubleClickReturnValue (true, 0.0);
        tune.setRange (-128.0, 128.0, 1.0);
        tune.setDoubleClickReturnValue (true, 0.0);
        tune.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 9.375)) + " " + tr ("cents"); };
        ui::setHint (volume, tr ("Layer volume"));
        ui::setHint (pan, tr ("Layer pan"));
        ui::setHint (tune, tr ("Layer tune"));
        range.setSliderStyle (juce::Slider::TwoValueHorizontal);
        range.setRange (0.0, 127.0, 1.0);
        range.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        range.setPopupDisplayEnabled (true, true, nullptr);
        ui::setHint (range, tr ("Active range: the velocities that play this layer"));
        addAndMakeVisible (range);
        ui::setHint (wave, tr ("Left click to preview"));
        addAndMakeVisible (wave);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (selected ? theme::colour::accentMuted : theme::colour::bg3);
        g.fillRect (getLocalBounds().reduced (0, 1));
        g.setColour (theme::colour::bg0);
        g.fillRoundedRectangle (fl (3, 3, 21, 22).toFloat(), 3.0f);
        g.setColour (selected ? theme::colour::textPrimary : theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::caption));
        g.drawText (juce::String (number), fl (3, 3, 21, 22), juce::Justification::centred, false);
    }

    void resized() override
    {
        volume.setBounds (fl (37, 2, 24, 24));
        pan.setBounds (fl (72, 2, 24, 24));
        tune.setBounds (fl (107, 2, 24, 24));
        wave.setBounds (fl (140, 4, 101, 20));
        range.setBounds (fl (247, 2, 215, 24));
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        if (onSelect)
            onSelect();
    }

    juce::Slider volume, pan, tune, range;
    WaveView wave;
    std::function<void()> onSelect;
    int number = 1;
    bool selected = false;
};

// ---------------------------------------------------------------------------------------------------------------
class FpcEditor final : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        public ui::BrowserFileDropTarget, // (round 190zx, issue #526: the Browser's own drag too)
                        private juce::ChangeListener
{
public:
    FpcEditor (AudioEngine& e, std::function<ChannelDef* (Song&)> l, int c) : engine (e), locate (std::move (l)), channel (c)
    {
        auto button = [this] (juce::TextButton& b, const juce::String& caption, const juce::String& hint, std::function<void()> click) {
            b.setButtonText (caption);
            ui::setHint (b, hint);
            b.onClick = std::move (click);
            b.setWantsKeyboardFocus (false);
            addAndMakeVisible (b);
        };
        button (previousPad, juce::String::fromUTF8 ("\xe2\x97\x80"), tr ("Previous pad"), [this] { selectPad ((selectedPad + 31) % 32, false); });
        button (nextPad, juce::String::fromUTF8 ("\xe2\x96\xb6"), tr ("Next pad"), [this] { selectPad ((selectedPad + 1) % 32, false); });
        button (createLayer, "CREATE", tr ("Create a new layer"), [this] {
            edit ([this] (fpc::Kit& k) {
                auto& pad = k.pads[(std::size_t) selectedPad];
                pad.layers.emplace_back();
                files[(std::size_t) selectedPad].emplace_back();
                selectedLayer = (int) pad.layers.size() - 1;
            });
        });
        button (deleteLayer, "DELETE", tr ("Delete current layer"), [this] {
            edit ([this] (fpc::Kit& k) {
                auto& pad = k.pads[(std::size_t) selectedPad];
                auto& padFiles = files[(std::size_t) selectedPad];
                if (selectedLayer < 0 || selectedLayer >= (int) pad.layers.size())
                    return;
                pad.layers.erase (pad.layers.begin() + selectedLayer);
                padFiles.erase (padFiles.begin() + selectedLayer);
                selectedLayer = std::max (0, std::min (selectedLayer, (int) pad.layers.size() - 1));
            });
        });
        button (layerUp, juce::String::fromUTF8 ("\xe2\x96\xb2"), tr ("Move layer up"), [this] { moveLayer (-1); });
        button (layerDown, juce::String::fromUTF8 ("\xe2\x96\xbc"), tr ("Move layer down"), [this] { moveLayer (1); });
        button (spreadEven, "SPREAD EVEN", tr ("Spread velocity range across layers"), [this] {
            edit ([this] (fpc::Kit& k) {
                auto& layers = k.pads[(std::size_t) selectedPad].layers;
                const auto n = (int) layers.size();
                for (int i = 0; i < n; ++i)
                {
                    layers[(std::size_t) i].velocityLow = i * 128 / n;
                    layers[(std::size_t) i].velocityHigh = i + 1 == n ? 127 : (i + 1) * 128 / n;
                }
            });
        });
        button (loadButton, juce::String::fromUTF8 ("\xe2\x96\xbe"), tr ("Load sample"), [this] { chooseSample(); });
        button (volumeTab, "VOLUME", tr ("Volume envelope"), [this] { envelopeTab = 0; refresh(); });
        button (panTab, "PAN", tr ("Pan envelope"), [this] { envelopeTab = 1; refresh(); });
        ui::setHint (bankA, tr ("Bank A"));
        ui::setHint (bankB, tr ("Bank B"));
        bankA.onChange = [this] (bool) { selectPad (selectedPad % 16, false); };
        bankB.onChange = [this] (bool) { selectPad (16 + selectedPad % 16, false); };
        addAndMakeVisible (bankA);
        addAndMakeVisible (bankB);

        currentPad.setJustificationType (juce::Justification::centred);
        padName.setJustificationType (juce::Justification::centred);
        padName.setEditable (false, true, false);
        padName.onTextChange = [this] {
            const auto name = fpc::fromUtf8 (padName.getText().toStdString());
            edit ([this, name] (fpc::Kit& k) { k.pads[(std::size_t) selectedPad].name = name; });
        };
        ui::setHint (padName, tr ("Pad name (double click to rename)"));
        padNote.setJustificationType (juce::Justification::centredLeft); // (round 190xt)
        padNote.addMouseListener (this, false);
        ui::setHint (padNote, tr ("Click to select a note to trigger this pad"), true);
        sampleName.setJustificationType (juce::Justification::centredLeft);
        ui::setHint (sampleName, tr ("Sample name"));
        for (auto* lab : { &currentPad, &padName, &padNote, &sampleName })
        {
            lab->setFont (theme::font (theme::type::body));
            lab->setColour (juce::Label::backgroundColourId, theme::colour::bg0);
            addAndMakeVisible (*lab);
        }

        auto wheel = [this] (juce::Slider& w, const juce::String& hint, double lo, double hi, double reset, std::function<void (fpc::Pad&, int)> set) {
            w.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            w.setRange (lo, hi, 1.0);
            w.setDoubleClickReturnValue (true, reset);
            w.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            w.setPopupDisplayEnabled (true, true, this);
            ui::setHint (w, hint);
            w.onValueChange = [this, &w, set] {
                if (! loading)
                    edit ([this, &w, set] (fpc::Kit& k) { set (k.pads[(std::size_t) selectedPad], juce::roundToInt (w.getValue())); });
            };
            addAndMakeVisible (w);
        };
        wheel (padVolume, tr ("Pad volume"), 0.0, 127.0, 99.0, [] (fpc::Pad& p, int v) { p.volume = v; });
        wheel (padPan, tr ("Pad pan"), -128.0, 128.0, 0.0, [] (fpc::Pad& p, int v) { p.pan = v; });
        wheel (padTune, tr ("Pad tune"), -128.0, 128.0, 0.0, [] (fpc::Pad& p, int v) { p.tune = v; });
        padTune.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 9.375)) + " " + tr ("cents"); };

        auto led = [this] (Led& b, const juce::String& hint, int bit) {
            ui::setHint (b, hint);
            b.onChange = [this, bit] (bool on) {
                edit ([this, bit, on] (fpc::Kit& k) {
                    auto& flags = k.pads[(std::size_t) selectedPad].flags;
                    flags = on ? (flags | bit) : (flags & ~bit);
                });
            };
            addAndMakeVisible (b);
        };
        led (mute, tr ("Mute"), 1);
        led (solo, tr ("Solo"), 2);
        led (randomTrigger, tr ("Trigger overlapping layers randomly"), 8);
        randomTrigger.onMenu = [this] { triggerMenu(); };
        // "Scale volume with velocity" is each layer's flag (bit 0): FL shows the selected layer's and sets every layer of
        // the pad (FPC_x64.dll FUN_0085e290, REA_rodada190z §4)
        ui::setHint (scaleVolume, tr ("Scale volume with velocity"));
        scaleVolume.onChange = [this] (bool on) {
            edit ([this, on] (fpc::Kit& k) {
                for (auto& l : k.pads[(std::size_t) selectedPad].layers)
                    l.flags = on ? (l.flags | 1) : (l.flags & ~1);
            });
        };
        addAndMakeVisible (scaleVolume);
        ui::setHint (envelope.graph, tr ("Volume envelope"));

        auto digi = [this] (DigiWheel& w, const juce::String& hint, int lo, int hi, int reset, std::function<void (fpc::Pad&, int)> set) {
            w.low = lo;
            w.high = hi;
            w.resetTo = reset;
            ui::setHint (w, hint);
            w.onChange = [this, set] (int v) { edit ([this, set, v] (fpc::Kit& k) { set (k.pads[(std::size_t) selectedPad], v); }); };
            addAndMakeVisible (w);
        };
        digi (cutGroup, tr ("Cut which group?"), -1, 99, -1, [] (fpc::Pad& p, int v) { p.cut = v; });
        digi (cutBy, tr ("Cut by which group?"), -1, 99, -1, [] (fpc::Pad& p, int v) { p.cutBy = v; });
        digi (output, tr ("Pad output offset"), -99, 103, 0, [] (fpc::Pad& p, int v) { p.output = v; });
        cutGroup.textOf = cutBy.textOf = [] (int v) { return v < 0 ? juce::String ("---") : juce::String (v); };
        output.textOf = [] (int v) { return v == 0 ? juce::String ("---") : juce::String (v); };

        grid.name = [this] (int pad) {
            const auto& p = kit.pads[(std::size_t) (bank() * 16 + pad)];
            const auto name = text (p.name);
            return name.isNotEmpty() ? name : tr ("Pad {0}", { juce::String (pad + 1) });
        };
        grid.loaded = [this] (int pad) {
            const auto& layers = kit.pads[(std::size_t) (bank() * 16 + pad)].layers;
            return std::any_of (layers.begin(), layers.end(), hasPath);
        };
        grid.muted = [this] (int pad) { return kit.pads[(std::size_t) (bank() * 16 + pad)].muted(); };
        grid.selected = [this] { return selectedPad % 16; };
        // a click on a pad selects it and plays it on the channel, at the velocity of where it was hit (FL's FPC), and
        // while recording it is recorded (GitHub #198: a LYNX extra, FL's FPC only plays it); in a Patcher, where the
        // node has no channel of its own, it previews the pad's sample
        grid.onPad = [this] (int pad) { selectPad (bank() * 16 + pad, channel < 0); };
        grid.onPadDown = [this] (int pad, float velocity) {
            if (channel < 0)
                return;
            heldKey = kit.pads[(std::size_t) (bank() * 16 + pad)].note;
            engine.sendGuiNote (channel, heldKey, velocity, true);
        };
        grid.onPadUp = [this] (int) {
            if (channel >= 0 && heldKey >= 0)
                engine.sendGuiNote (channel, heldKey, 0.0f, false);
            heldKey = -1;
        };
        ui::setHint (grid, tr ("Click a pad to select and play it; drop a sample on a pad to load it"));
        grid.setName ("fpc pads"); // (round 190yo: found by --selftest's drop)
        addAndMakeVisible (grid);

        layerView.setViewedComponent (&layerList, false);
        layerView.setScrollBarsShown (true, false);
        addAndMakeVisible (layerView);

        scope.sample = [this] { return layerSample (selectedPad, selectedLayer); };
        scope.onClick = [this] { preview (selectedPad, selectedLayer); };
        ui::setHint (scope, tr ("Left click to preview"));
        addAndMakeVisible (scope);
        envelope.envelope = [this] () -> const fpc::Envelope* { return fpcenv::findEnvelope (kit.pads[(std::size_t) selectedPad], envelopeTab); };
        envelope.pan = [this] { return envelopeTab == 1; };
        // issue #472 (round 190xm): an edit of the shown envelope goes into the kit (a pad without one gets FL's two first)
        // and to the channel as every FPC edit does, an undo step (a drag is one)
        envelope.change = [this] (const std::function<void (fpc::Envelope&)>& f, bool undoable) {
            f (fpcenv::envelopeOf (kit.pads[(std::size_t) selectedPad], envelopeTab));
            commit (undoable);
        };
        addAndMakeVisible (envelope);

        engine.addChangeListener (this);
        reload();
        setSize (juce::roundToInt (790.0f * scale), juce::roundToInt (367.0f * scale));
    }

    ~FpcEditor() override
    {
        engine.removeChangeListener (this);
        if (channel >= 0 && heldKey >= 0) // (a pad still held when the window closes)
            engine.sendGuiNote (channel, heldKey, 0.0f, false);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::colour::bg2);
        g.setColour (theme::colour::bg1);
        g.fillRect (fl (0, 0, 790, 33));    // the title strip
        g.setColour (theme::colour::bg3);
        g.fillRect (fl (0, 33, 790, 33));   // the pad's settings
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::display, true));
        g.drawText ("FPC", fl (10, 1, 110, 32), juce::Justification::centredLeft, false);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::caption));
        // FL writes the names beside the controls: M, S, Scale Vol, then one dark strip with Midi Note, Cut, Cut By, Output
        g.setFont (theme::font (theme::type::body));
        g.drawText ("M", fl (435, 40, 11, 18), juce::Justification::centred, false);
        g.drawText ("S", fl (467, 40, 11, 18), juce::Justification::centred, false);
        g.setColour (theme::colour::textDisabled);
        g.drawText ("Scale Vol", fl (500, 40, 38, 18), juce::Justification::centredLeft, false);
        g.setColour (theme::colour::bg0);
        g.fillRect (fl (538, 40, 246, 18));
        g.setColour (theme::colour::textPrimary);
        g.drawText ("Midi Note", fl (538, 40, 57, 18), juce::Justification::centredRight, false);
        g.drawText ("Cut", fl (626, 40, 22, 18), juce::Justification::centredRight, false);
        g.drawText ("Cut By", fl (664, 40, 38, 18), juce::Justification::centredRight, false);
        g.drawText ("Output", fl (708, 40, 44, 18), juce::Justification::centredRight, false);
        // the bank bar
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::caption));
        g.drawText ("BANK A", fl (36, 334, 60, 19), juce::Justification::centredLeft, false);
        g.drawText ("BANK B", fl (193, 334, 60, 19), juce::Justification::centredRight, false);
        // round 192b: without FL Studio's kits a new FPC is empty and silent, and nothing here said why
        if (const auto area = emptyTextArea(); ! area.isEmpty())
        {
            g.setFont (theme::font (theme::type::body));
            lynx::textcache::drawFittedText (g, tr ("This kit has no samples yet. Drop a sample on a pad to load it."), area, juce::Justification::centred, 3, 1.0f);
        }
    }

    // where that line stands: under the pad's rows of layers (FL's empty kit has one empty layer on every pad); nowhere once
    // a pad has a sample, or when the rows leave no room
    juce::Rectangle<int> emptyTextArea() const
    {
        if (! withoutSamples())
            return {};
        const auto area = layerView.getBounds().withTrimmedTop (rows.empty() ? 0 : rows.back()->getBottom()).reduced (12, 4);
        return area.getHeight() >= 40 ? area : juce::Rectangle<int>();
    }

    // no pad has a sample
    bool withoutSamples() const
    {
        return std::none_of (kit.pads.begin(), kit.pads.end(), [] (const fpc::Pad& p) { return std::any_of (p.layers.begin(), p.layers.end(), hasPath); });
    }

    void resized() override
    {
        previousPad.setBounds (fl (8, 41, 15, 17));
        currentPad.setBounds (fl (23, 41, 78, 17));
        nextPad.setBounds (fl (101, 41, 15, 17));
        padName.setBounds (fl (202, 43, 90, 15));
        padVolume.setBounds (fl (301, 36, 24, 24));
        padPan.setBounds (fl (335, 36, 24, 24));
        padTune.setBounds (fl (375, 36, 24, 24));
        mute.setBounds (fl (415, 40, 19, 18));
        solo.setBounds (fl (447, 40, 19, 18));
        scaleVolume.setBounds (fl (479, 40, 19, 18));
        // (round 190xt, 190xm leftover: "C#3" centred in FL's 42 px box ran into "Cut" with LYNX's wider body text; left
        // aligned after "Midi Note" and ending before "Cut", as FL shows it: "Midi Note C#3 Cut ---")
        padNote.setBounds (fl (597, 44, 28, 13));
        cutGroup.setBounds (fl (648, 42, 19, 14));
        cutBy.setBounds (fl (702, 42, 19, 14));
        output.setBounds (fl (754, 42, 26, 14));
        grid.setBounds (fl (14, 79, 261, 251));
        bankA.setBounds (fl (16, 335, 17, 17));
        bankB.setBounds (fl (256, 335, 17, 17));
        createLayer.setBounds (fl (299, 73, 54, 19));
        deleteLayer.setBounds (fl (357, 73, 54, 19));
        layerUp.setBounds (fl (417, 73, 13, 10));
        layerDown.setBounds (fl (417, 82, 13, 10));
        spreadEven.setBounds (fl (440, 74, 79, 18));
        randomTrigger.setBounds (fl (762, 74, 19, 18));
        layerView.setBounds (fl (300, 99, 479, 118));
        scope.setBounds (fl (301, 220, 190, 117));
        loadButton.setBounds (fl (301, 341, 18, 15));
        sampleName.setBounds (fl (322, 341, 168, 17));
        envelope.setBounds (fl (495, 220, 269, 137));
        volumeTab.setBounds (fl (766, 220, 20, 67));
        panTab.setBounds (fl (766, 288, 20, 68));
        layoutLayers();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.eventComponent == &padNote)
            noteMenu();
    }

    // Samples dropped on the editor, as FL 2026's FPC takes them (round 190yo, REA rea-fpc/NOTES.md, FPC_x64.dll
    // DropFileTargetDrop 0x861C50): the FIRST file's type decides (a sample: the drop is taken; anything else: nothing),
    // each further file that is not a sample is skipped. One or several files:
    //  - on a pad (or the layer list's empty part): that pad is selected; each file in turn goes into the pad's first
    //    layer without a sample, or a new layer (CREATE's: full velocity range) after the last one; layers that hold a
    //    sample are never replaced and nothing is spread (Spread Even stays the user's step, as FL's manual says);
    //  - on one layer's row: every file loads into that layer in turn (the last one stays);
    //  - on the waveform: the first file replaces the selected layer's sample.
    // The pad is named after the file only while it has one layer and no name (a fresh pad: the first file's name). The
    // layer that took the last file is selected. Elsewhere FL refuses the drop. One undo step in LYNX.
    bool isInterestedInFileDrag (const juce::StringArray& dropped) override
    {
        return ! dropped.isEmpty() && SampleLibrary::isSampleFile (juce::File (dropped[0]));
    }

    void filesDropped (const juce::StringArray& dropped, int x, int y) override
    {
        if (dropped.isEmpty() || ! SampleLibrary::isSampleFile (juce::File (dropped[0])))
            return;
        std::vector<std::string> samples;
        for (const auto& f : dropped)
            if (SampleLibrary::isSampleFile (juce::File (f)))
                samples.push_back (f.toStdString());
        const auto point = juce::Point<int> (x, y);
        const auto at = point - grid.getPosition();
        for (int pad = 0; pad < 16; ++pad)
            if (PadGrid::cell (pad).contains (at))
            {
                selectPad (bank() * 16 + pad, false);
                return addDroppedLayers (samples, -1);
            }
        if (scope.getBounds().contains (point))
            return loadSample (lynx::utf8text::toJuce (samples.front()));
        if (layerView.getBounds().contains (point))
        {
            const auto inList = layerList.getLocalPoint (this, point);
            for (std::size_t i = 0; i < rows.size(); ++i)
                if (rows[i]->getBounds().contains (inList))
                    return addDroppedLayers (samples, (int) i);
            return addDroppedLayers (samples, -1);
        }
    }

    // FL's pad drop (0x861370) or a layer row's (0x861860, row >= 0): fpc::dropSamples
    void addDroppedLayers (const std::vector<std::string>& samples, int row)
    {
        std::vector<std::string> names;
        for (const auto& file : samples)
            names.push_back (juce::File (lynx::utf8text::toJuce (file)).getFileNameWithoutExtension().toStdString());
        edit ([this, samples, names, row] (fpc::Kit& k) {
            auto& pad = k.pads[(std::size_t) selectedPad];
            auto& padFiles = files[(std::size_t) selectedPad];
            const auto before = pad.layers;
            if (const auto last = fpc::dropSamples (pad, samples, row, names); last >= 0)
                selectedLayer = last;
            padFiles.resize (pad.layers.size());
            for (std::size_t i = 0; i < pad.layers.size(); ++i)
                if (i >= before.size() || pad.layers[i].path != before[i].path)
                    padFiles[i] = fpc::toUtf8 (pad.layers[i].path);
        });
    }

private:
    const ChannelDef* def() const { return locate ? cowRead ([&] { return locate (const_cast<Song&> (engine.getSong())); }) : nullptr; }
    int bank() const { return selectedPad / 16; }

    // the kit of the channel's state and each layer's file (ChannelDef::zones, one per layer with a path, in order)
    void reload()
    {
        const auto* d = def();
        if (d == nullptr)
            return;
        lastState = d->pluginState;
        lastZones = d->zones;
        kit = fpc::read (d->pluginState).value_or (fpc::emptyKit());
        while (kit.pads.size() < 32)
            kit.pads.emplace_back();
        files.assign (kit.pads.size(), {});
        std::size_t next = 0;
        for (std::size_t p = 0; p < kit.pads.size(); ++p)
            for (const auto& layer : kit.pads[p].layers)
            {
                std::string file;
                if (hasPath (layer))
                {
                    file = next < d->zones.size() ? d->zones[next].path : std::string();
                    ++next;
                }
                files[p].push_back (std::move (file));
            }
        selectedPad = std::clamp (selectedPad, 0, 31);
        refresh();
    }

    void edit (const std::function<void (fpc::Kit&)>& change)
    {
        change (kit);
        commit();
    }

    void commit (bool undoable = true)
    {
        const auto bytes = fpc::write (kit);
        std::vector<SampleZone> zones;
        for (std::size_t p = 0; p < kit.pads.size(); ++p)
            for (std::size_t i = 0; i < kit.pads[p].layers.size(); ++i)
                if (hasPath (kit.pads[p].layers[i]))
                {
                    SampleZone zone;
                    zone.path = i < files[p].size() ? files[p][i] : std::string();
                    zones.push_back (std::move (zone));
                }
        lastState = bytes;
        lastZones = zones;
        engine.editSong ([l = locate, bytes, zones] (Song& song) {
            if (auto* d = l ? l (song) : nullptr)
            {
                d->pluginState = bytes;
                d->zones = zones;
            }
        }, undoable);
        refresh();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto* d = def();
        if (d != nullptr && (d->pluginState != lastState || ! (d->zones == lastZones)))
            reload();
    }

    void selectPad (int pad, bool play)
    {
        selectedPad = std::clamp (pad, 0, 31);
        selectedLayer = 0;
        refresh();
        if (play)
            preview (selectedPad, 0);
    }

    void moveLayer (int by)
    {
        edit ([this, by] (fpc::Kit& k) {
            auto& layers = k.pads[(std::size_t) selectedPad].layers;
            auto& padFiles = files[(std::size_t) selectedPad];
            const auto to = selectedLayer + by;
            if (selectedLayer < 0 || selectedLayer >= (int) layers.size() || to < 0 || to >= (int) layers.size())
                return;
            std::swap (layers[(std::size_t) selectedLayer], layers[(std::size_t) to]);
            std::swap (padFiles[(std::size_t) selectedLayer], padFiles[(std::size_t) to]);
            selectedLayer = to;
        });
    }

    std::shared_ptr<const SampleData> layerSample (int pad, int layer)
    {
        if (pad < 0 || pad >= (int) files.size() || layer < 0 || layer >= (int) files[(std::size_t) pad].size())
            return nullptr;
        const auto& file = files[(std::size_t) pad][(std::size_t) layer];
        return file.empty() ? nullptr : engine.getSampleLibrary().load (lynx::utf8text::toJuce (file));
    }

    void preview (int pad, int layer)
    {
        if (auto sample = layerSample (pad, layer))
            engine.previewSample (std::move (sample));
    }

    void chooseSample()
    {
        chooser = lynx::ui::makeFileChooser (tr ("Load sample..."), juce::File(), lynx::sampleFileWildcard());
        juce::Component::SafePointer<FpcEditor> self (this);
        lynx::ui::launchChooser (chooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self] (const juce::FileChooser& fc) {
            if (self != nullptr && fc.getResult().existsAsFile())
                self->loadSample (fc.getResult().getFullPathName());
        });
    }

    // the file into the selected layer (a pad without a layer gets one); an unnamed pad takes the file's name
    void loadSample (const juce::String& path)
    {
        const auto file = path.toStdString();
        edit ([this, file, path] (fpc::Kit& k) {
            auto& pad = k.pads[(std::size_t) selectedPad];
            auto& padFiles = files[(std::size_t) selectedPad];
            if (pad.layers.empty())
            {
                pad.layers.emplace_back();
                padFiles.emplace_back();
            }
            selectedLayer = std::clamp (selectedLayer, 0, (int) pad.layers.size() - 1);
            pad.layers[(std::size_t) selectedLayer].path = fpc::fromUtf8 (file);
            padFiles.resize (pad.layers.size());
            padFiles[(std::size_t) selectedLayer] = file;
            if (text (pad.name).isEmpty())
                pad.name = fpc::fromUtf8 (juce::File (path).getFileNameWithoutExtension().toStdString());
        });
    }

    // FL's note popup: one column per octave, the General MIDI drum names beside the notes that have one (its first
    // column — Last hit, Learn, Map notes for entire bank, Show GM note names — is not built yet)
    void noteMenu()
    {
        static const char* const gm[] = { "High Q", "Slap", "Scratch Push", "Scratch Pull", "Sticks", "Square Click", "Metronome Click", "Metronome Bell",
            "Acoustic Bass Drum", "Bass Drum 1", "Side Stick", "Acoustic Snare", "Hand Clap", "Electric Snare",
            "Low Floor Tom", "Closed Hi-Hat", "High Floor Tom", "Pedal Hi-Hat", "Low Tom", "Open Hi-Hat", "Low-Mid Tom", "Hi Mid Tom",
            "Crash Cymbal 1", "High Tom", "Ride Cymbal 1", "Chinese Cymbal", "Ride Bell", "Tambourine", "Splash Cymbal", "Cowbell",
            "Crash Cymbal 2", "Vibra-slap", "Ride Cymbal 2", "Hi Bongo", "Low Bongo", "Mute Hi Conga", "Open Hi Conga", "Low Conga",
            "High Timbale", "Low Timbale", "High Agogo", "Low Agogo", "Cabasa", "Maracas", "Short Whistle", "Long Whistle", "Short Guiro",
            "Long Guiro", "Claves", "Hi Wood Block", "Low Wood Block", "Mute Cuica", "Open Cuica", "Mute Triangle", "Open Triangle" };
        juce::PopupMenu m;
        const auto now = kit.pads[(std::size_t) selectedPad].note;
        for (int key = 0; key < 128; ++key)
        {
            if (key > 0 && key % 12 == 0)
                m.addColumnBreak();
            auto name = keyName (key);
            if (key >= 27 && key <= 81) // as FL lists them (D#2 High Q … A6 Open Triangle)
                name << " (" << gm[key - 27] << ")";
            m.addItem (key + 1, name, true, key == now);
        }
        juce::Component::SafePointer<FpcEditor> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&padNote), [self] (int r) {
            if (self != nullptr && r > 0)
                self->edit ([self, r] (fpc::Kit& k) { k.pads[(std::size_t) self->selectedPad].note = r - 1; });
        });
    }

    // FL's RandomBtnMenu: how the layers that cover a velocity take turns
    void triggerMenu()
    {
        juce::PopupMenu m;
        const auto now = kit.pads[(std::size_t) selectedPad].trigger[0];
        m.addItem (4, tr ("Cycle"), true, now == 3);
        m.addItem (1, tr ("Random"), true, now == 0);
        m.addItem (2, tr ("Random (avoid previous)"), true, now == 1);
        juce::Component::SafePointer<FpcEditor> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randomTrigger), [self] (int r) {
            if (self != nullptr && r > 0)
                self->edit ([self, r] (fpc::Kit& k) { k.pads[(std::size_t) self->selectedPad].trigger[0] = r - 1; });
        });
    }

    void layoutLayers()
    {
        const auto row = fl (0, 0, 465, 29);
        layerList.setSize (row.getWidth(), std::max (1, row.getHeight() * (int) rows.size()));
        for (std::size_t i = 0; i < rows.size(); ++i)
            rows[i]->setBounds (0, row.getHeight() * (int) i, row.getWidth(), row.getHeight());
    }

    // the controls show the selected pad
    void refresh()
    {
        loading = true;
        const auto& pad = kit.pads[(std::size_t) selectedPad];
        selectedLayer = std::clamp (selectedLayer, 0, std::max (0, (int) pad.layers.size() - 1));
        currentPad.setText (tr ("Pad {0}/32", { juce::String (selectedPad + 1) }), juce::dontSendNotification);
        const auto name = text (pad.name);
        padName.setText (name.isNotEmpty() ? name : tr ("Pad {0}", { juce::String (selectedPad % 16 + 1) }), juce::dontSendNotification);
        padVolume.setValue (std::clamp (pad.volume, 0, 127), juce::dontSendNotification);
        padPan.setValue (pad.pan, juce::dontSendNotification);
        padTune.setValue (pad.tune, juce::dontSendNotification);
        mute.set (pad.muted());
        solo.set (pad.soloed());
        scaleVolume.set (pad.layers.empty() || (pad.layers[(std::size_t) selectedLayer].flags & 1) != 0);
        ui::setHint (envelope.graph, envelopeTab == 0 ? tr ("Volume envelope") : tr ("Pan envelope"));
        envelope.shownKey = selectedPad * 2 + envelopeTab;
        envelope.refresh();
        randomTrigger.set (pad.oneLayerAtATime());
        padNote.setText (keyName (pad.note), juce::dontSendNotification);
        cutGroup.set (pad.cut);
        cutBy.set (pad.cutBy);
        output.set (pad.output);
        bankA.set (bank() == 0);
        bankB.set (bank() == 1);
        volumeTab.setToggleState (envelopeTab == 0, juce::dontSendNotification);
        panTab.setToggleState (envelopeTab == 1, juce::dontSendNotification);

        while (rows.size() > pad.layers.size())
            rows.pop_back();
        while (rows.size() < pad.layers.size())
        {
            auto row = std::make_unique<LayerRow>();
            const auto index = (int) rows.size();
            auto* r = row.get();
            auto change = [this, index] (std::function<void (fpc::Layer&)> set) {
                if (! loading)
                    edit ([this, index, set] (fpc::Kit& k) {
                        auto& layers = k.pads[(std::size_t) selectedPad].layers;
                        if (index < (int) layers.size())
                            set (layers[(std::size_t) index]);
                    });
            };
            r->number = index + 1;
            r->onSelect = [this, index] {
                selectedLayer = index;
                refresh();
            };
            r->volume.onValueChange = [r, change] { change ([v = juce::roundToInt (r->volume.getValue())] (fpc::Layer& l) { l.volume = v; }); };
            r->pan.onValueChange = [r, change] { change ([v = juce::roundToInt (r->pan.getValue())] (fpc::Layer& l) { l.pan = v; }); };
            r->tune.onValueChange = [r, change] { change ([v = juce::roundToInt (r->tune.getValue())] (fpc::Layer& l) { l.tune = v; }); };
            r->range.onValueChange = [r, change] {
                change ([lo = juce::roundToInt (r->range.getMinValue()), hi = juce::roundToInt (r->range.getMaxValue())] (fpc::Layer& l) {
                    l.velocityLow = lo;
                    l.velocityHigh = hi;
                });
            };
            r->wave.sample = [this, index] { return layerSample (selectedPad, index); };
            r->wave.onClick = [this, index] {
                selectedLayer = index;
                refresh();
                preview (selectedPad, index);
            };
            layerList.addAndMakeVisible (*row);
            rows.push_back (std::move (row));
        }
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& layer = pad.layers[i];
            auto& r = *rows[i];
            r.selected = (int) i == selectedLayer;
            r.volume.setValue (layer.volume, juce::dontSendNotification);
            r.pan.setValue (layer.pan, juce::dontSendNotification);
            r.tune.setValue (layer.tune, juce::dontSendNotification);
            r.range.setMinAndMaxValues (std::clamp (layer.velocityLow, 0, 127), std::clamp (std::max (layer.velocityLow, layer.velocityHigh), 0, 127),
                                        juce::dontSendNotification);
            r.repaint();
        }
        layoutLayers();
        if (const auto told = emptyTextArea(); std::exchange (emptyTextShown, told) != told)
            repaint (layerView.getBounds()); // (round 192b)
        // the selected layer stays in view (a new layer is added below the visible rows)
        if (selectedLayer < (int) rows.size() && layerView.getHeight() > 0)
        {
            const auto row = rows[(std::size_t) selectedLayer]->getBounds();
            auto y = layerView.getViewPositionY();
            y = std::min (y, row.getY());
            y = std::max (y, row.getBottom() - layerView.getHeight());
            layerView.setViewPosition (0, std::max (0, y));
        }

        const auto file = selectedLayer < (int) files[(std::size_t) selectedPad].size() ? files[(std::size_t) selectedPad][(std::size_t) selectedLayer] : std::string();
        const auto saved = selectedLayer < (int) pad.layers.size() ? text (pad.layers[(std::size_t) selectedLayer].path) : juce::String();
        sampleName.setText (! file.empty() ? fileName (file) : saved.isNotEmpty() ? tr ("{0} (not found)", { fileName (saved.toStdString()) }) : juce::String(),
                            juce::dontSendNotification);
        loading = false;
        repaint();
    }

    AudioEngine& engine;
    std::function<ChannelDef* (Song&)> locate;
    int channel;
    fpc::Kit kit;
    std::vector<std::vector<std::string>> files; // per pad, per layer: the file that plays ("" = none / not found)
    std::vector<std::uint8_t> lastState;
    std::vector<SampleZone> lastZones;
    int selectedPad = 0, selectedLayer = 0, envelopeTab = 0;
    juce::Rectangle<int> emptyTextShown; // (round 192b: "This kit has no samples yet...")
    int heldKey = -1; // (round 190ks) the key a held pad plays
    bool loading = false;

    juce::TextButton previousPad, nextPad, createLayer, deleteLayer, layerUp, layerDown, spreadEven, loadButton;
    VerticalTab volumeTab, panTab;
    juce::Label currentPad, padName, padNote, sampleName;
    juce::Slider padVolume, padPan, padTune;
    Led mute, solo, scaleVolume, randomTrigger, bankA, bankB;
    DigiWheel cutGroup, cutBy, output;
    PadGrid grid;
    juce::Viewport layerView;
    juce::Component layerList;
    std::vector<std::unique_ptr<LayerRow>> rows;
    WaveView scope;
    EnvEditor envelope;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

std::unique_ptr<juce::Component> makeFpcEditor (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel)
{
    return std::make_unique<FpcEditor> (engine, std::move (locate), channel);
}

// (round 191s: the envelope's ▾ Options menu as it is now, for the check's shot)
juce::PopupMenu fpcEnvelopeMenuForSnapshot (juce::Component& root)
{
    std::function<EnvEditor* (juce::Component&)> find = [&find] (juce::Component& c) -> EnvEditor* {
        if (auto* e = dynamic_cast<EnvEditor*> (&c))
            return e;
        for (auto* child : c.getChildren())
            if (auto* e = find (*child))
                return e;
        return nullptr;
    };
    auto* editor = find (root);
    return editor != nullptr ? editor->optionsMenu() : juce::PopupMenu();
}
} // namespace lynx
