#include "ui/MappingCurve.h"

#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowClosers.h"
#include "ui/WindowOwner.h"

namespace lynx
{
namespace
{
// FL's form is 227 × 318 with its own 26 px caption strip; LYNX's window has the system title bar, so the panel is the
// form's client area below the caption, enlarged for LYNX's 13 px text (as the Remote control settings window, 190bt).
constexpr float formScale = 1.3f;
constexpr int captionHeight = 26;

juce::Rectangle<int> form (int x, int y, int w, int h)
{
    return juce::Rectangle<float> ((float) x * formScale, (float) (y - captionHeight) * formScale, (float) w * formScale, (float) h * formScale)
        .toNearestInt();
}

// FL's envelope editor colour (DFM MEnvEditor Color 4932924, a Delphi BGR value)
const juce::Colour editorColour { 0xff3c454b };

// The envelope editor: the square graph (FL's EnvVisual, 225 × 225) and the strip under it (FL's tool panel; LYNX shows
// the value under the mouse there).
class CurveEditor final : public juce::Component
{
public:
    std::vector<velmap::Point> points = velmap::straight();
    std::function<void()> changed;

    juce::Rectangle<float> graph() const
    {
        const auto side = (float) juce::jmin (getWidth(), getHeight() - 18);
        return juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), side).reduced (8.0f);
    }
    juce::Point<float> toScreen (float x, float y) const
    {
        const auto g = graph();
        return { g.getX() + x * g.getWidth(), g.getBottom() - y * g.getHeight() };
    }
    std::pair<float, float> fromScreen (juce::Point<float> p) const
    {
        const auto g = graph();
        return { juce::jlimit (0.0f, 1.0f, (p.x - g.getX()) / g.getWidth()), juce::jlimit (0.0f, 1.0f, (g.getBottom() - p.y) / g.getHeight()) };
    }
    // the tension handle of the segment that ends at point i (i ≥ 1): the curve's middle
    juce::Point<float> handleOf (int i) const
    {
        const auto& a = points[(std::size_t) (i - 1)];
        const auto& b = points[(std::size_t) i];
        const auto x = (a.x + b.x) * 0.5f;
        return toScreen (x, velmap::evaluate (points, x));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (editorColour);
        const auto r = graph();
        g.setColour (editorColour.brighter (0.25f));
        for (int i = 1; i < 4; ++i) // a 4 × 4 grid
        {
            g.drawVerticalLine (juce::roundToInt (r.getX() + r.getWidth() * (float) i / 4.0f), r.getY(), r.getBottom());
            g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());
        }
        g.drawRect (r, 1.0f);
        // the straight line, then the curve
        g.setColour (juce::Colour (0xffb8bec3).withAlpha (0.35f));
        g.drawLine ({ toScreen (0.0f, 0.0f), toScreen (1.0f, 1.0f) }, 1.0f);
        juce::Path curve;
        const auto steps = juce::jmax (2, (int) r.getWidth());
        for (int i = 0; i <= steps; ++i)
        {
            const auto x = (float) i / (float) steps;
            const auto p = toScreen (x, velmap::evaluate (points, x));
            if (i == 0)
                curve.startNewSubPath (p);
            else
                curve.lineTo (p);
        }
        g.setColour (juce::Colour (0xfff2d99f));
        g.strokePath (curve, juce::PathStrokeType (1.6f));
        for (int i = 1; i < (int) points.size(); ++i)
        {
            const auto h = handleOf (i);
            g.setColour (hover == -1 - i ? theme::colour::accent : juce::Colour (0xfff2d99f).withAlpha (0.7f));
            g.drawEllipse (h.x - 3.0f, h.y - 3.0f, 6.0f, 6.0f, 1.2f);
        }
        for (int i = 0; i < (int) points.size(); ++i)
        {
            const auto p = toScreen (points[(std::size_t) i].x, points[(std::size_t) i].y);
            g.setColour (hover == i || dragging == i ? theme::colour::accent : theme::colour::textPrimary);
            g.fillEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f);
        }
        // the strip under the graph: the value under the mouse (FL shows it in its hint bar)
        auto strip = getLocalBounds().removeFromBottom (18).toFloat();
        g.setColour (editorColour.darker (0.35f));
        g.fillRect (strip);
        if (readout.isNotEmpty())
        {
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawText (readout, strip.reduced (6.0f, 0.0f), juce::Justification::centredLeft, true);
        }
    }

    // a point (≥ 0), a tension handle (−1 − segment end) or nothing (INT_MIN) under p
    int hit (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) points.size(); ++i)
            if (toScreen (points[(std::size_t) i].x, points[(std::size_t) i].y).getDistanceFrom (p) <= 6.0f)
                return i;
        for (int i = 1; i < (int) points.size(); ++i)
            if (handleOf (i).getDistanceFrom (p) <= 5.0f)
                return -1 - i;
        return std::numeric_limits<int>::min();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto h = hit (e.position);
        const auto [x, y] = fromScreen (e.position);
        readout = graph().contains (e.position) ? tr ("In: {0} out: {1}", { juce::String (x, 2), juce::String (velmap::evaluate (points, x), 2) })
                                                : juce::String();
        juce::ignoreUnused (y);
        if (h != hover)
            hover = h;
        repaint();
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        hover = std::numeric_limits<int>::min();
        readout = {};
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto h = hit (e.position);
        if (e.mods.isPopupMenu())
        {
            if (h >= 0)
            {
                if (velmap::removePoint (points, h))
                    edited();
            }
            else if (h == std::numeric_limits<int>::min() && graph().contains (e.position))
            {
                const auto [x, y] = fromScreen (e.position);
                if (velmap::addPoint (points, x, y) >= 0)
                    edited();
            }
            return;
        }
        dragging = h >= 0 ? h : std::numeric_limits<int>::min();
        bending = h < 0 && h != std::numeric_limits<int>::min() ? -1 - h : -1;
        if (bending > 0)
            bendStart = points[(std::size_t) bending].tension;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging >= 0)
        {
            const auto [x, y] = fromScreen (e.position);
            velmap::movePoint (points, dragging, x, y);
            edited();
        }
        else if (bending > 0)
        {
            // dragging up bends the segment upwards, whichever way it climbs (FL's tension sign follows the segment)
            const auto up = (float) -e.getDistanceFromDragStartY() / juce::jmax (1.0f, graph().getHeight() * 0.5f);
            const auto rising = points[(std::size_t) bending].y >= points[(std::size_t) (bending - 1)].y;
            const auto upSign = flcurve::shape (flcurve::singleCurve, 0.5f, 0.5) > 0.5 ? 1.0f : -1.0f;
            velmap::setTension (points, bending, bendStart + up * upSign * (rising ? 1.0f : -1.0f));
            edited();
        }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        dragging = std::numeric_limits<int>::min();
        bending = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (const auto h = hit (e.position); h < 0 && h != std::numeric_limits<int>::min())
        {
            velmap::setTension (points, -1 - h, 0.0f);
            edited();
        }
    }

private:
    int hover = std::numeric_limits<int>::min(), dragging = std::numeric_limits<int>::min(), bending = -1;
    float bendStart = 0.0f;
    juce::String readout;

    void edited()
    {
        repaint();
        if (changed)
            changed();
    }
};

class MappingCurvePanel final : public juce::Component
{
public:
    MappingCurvePanel (std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> a, std::function<void()> c)
        : accept (std::move (a)), close (std::move (c))
    {
        editor.points = velmap::fromPrefs (velmap::toPrefs (points));
        addAndMakeVisible (editor);
        addAndMakeVisible (reset);
        addAndMakeVisible (ok);
        reset.setTooltip (tr ("Back to the straight line"));
        reset.onClick = [this] { press (0); };
        ok.onClick = [this] { press (1); };
        ok.addShortcut (juce::KeyPress (juce::KeyPress::returnKey)); // (FL: AccelKey 13)
        setSize (juce::roundToInt (227 * formScale), juce::roundToInt ((318 - captionHeight) * formScale));
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg1); }
    void resized() override
    {
        editor.setBounds (form (1, 26, 225, 243));
        reset.setBounds (form (26, 289, 60, 29));
        ok.setBounds (form (164, 289, 60, 29));
    }

    void press (int button)
    {
        if (button == 0)
        {
            editor.points = velmap::straight();
            editor.repaint();
            return;
        }
        if (accept)
            accept (editor.points);
        if (close)
            close();
    }

    CurveEditor editor;

private:
    juce::TextButton reset { tr ("Reset") }, ok { tr ("Accept") };
    std::function<void (std::vector<velmap::Point>)> accept;
    std::function<void()> close;
};

class MappingCurveWindow final : public juce::DocumentWindow
{
public:
    MappingCurveWindow (const juce::String& caption, std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> accept)
        : juce::DocumentWindow (caption, theme::colour::bg1, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MappingCurvePanel (std::move (points), std::move (accept), [] { juce::MessageManager::callAsync ([] { closeMappingCurve(); }); }),
                         true);
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        keepAboveMainWindow (*this);
    }
    void closeButtonPressed() override
    {
        juce::MessageManager::callAsync ([] { closeMappingCurve(); });
    }
    static std::unique_ptr<MappingCurveWindow>& instance()
    {
        static std::unique_ptr<MappingCurveWindow> window;
        return window;
    }
    static inline const bool closesWithLynx = ui::registerWindowCloser ([] { instance().reset(); });
};
} // namespace

void openMappingCurve (const juce::String& caption, std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> accept)
{
    auto& window = MappingCurveWindow::instance();
    window.reset();
    window = std::make_unique<MappingCurveWindow> (caption, std::move (points), std::move (accept));
}

void closeMappingCurve()
{
    MappingCurveWindow::instance().reset();
}

std::unique_ptr<juce::Component> makeMappingCurvePanel (std::vector<velmap::Point> points, std::function<void (std::vector<velmap::Point>)> accept,
                                                        std::function<void()> close)
{
    return std::make_unique<MappingCurvePanel> (std::move (points), std::move (accept), std::move (close));
}

std::vector<velmap::Point> mappingCurvePanelPoints (juce::Component& panel)
{
    if (auto* p = dynamic_cast<MappingCurvePanel*> (&panel))
        return p->editor.points;
    return {};
}

void mappingCurvePanelSetPoints (juce::Component& panel, std::vector<velmap::Point> points)
{
    if (auto* p = dynamic_cast<MappingCurvePanel*> (&panel))
    {
        p->editor.points = velmap::fromPrefs (velmap::toPrefs (points));
        p->editor.repaint();
    }
}

void mappingCurvePanelPress (juce::Component& panel, int button)
{
    if (auto* p = dynamic_cast<MappingCurvePanel*> (&panel))
        p->press (button);
}
} // namespace lynx
