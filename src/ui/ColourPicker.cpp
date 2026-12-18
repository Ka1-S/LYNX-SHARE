#include "ui/ColourPicker.h"

#include "core/RackOps.h"
#include "core/ThemePalette.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx::ui
{
bool& paintCaches528() noexcept
{
    static bool on = true;
    return on;
}

// --- the hue/saturation wheel ----------------------------------------------------------------------------------------
class ColourPicker::Wheel final : public juce::Component
{
public:
    explicit Wheel (ColourPicker& p) : picker (p) { setRepaintsOnMouseActivity (false); }

    void paint (juce::Graphics& g) override
    {
        const auto size = juce::jmin (getWidth(), getHeight());
        if (size <= 4)
            return;
        const auto origin = juce::Point<int> ((getWidth() - size) / 2, (getHeight() - size) / 2);
        if (! paintCachedWheel (g, origin, size))
            paintWheel (g, origin.toFloat(), size);

        // the marker
        const auto radius = (float) size * 0.5f - 1.0f;
        const auto angle = picker.hue * juce::MathConstants<float>::twoPi;
        const auto centre = origin.toFloat() + juce::Point<float> ((float) size * 0.5f, (float) size * 0.5f);
        const auto at = centre + juce::Point<float> (std::cos (angle), -std::sin (angle)) * (picker.saturation * radius);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (at), 3.0f);
        g.setColour (juce::Colours::white);
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (at), 1.5f);
    }

    void mouseDown (const juce::MouseEvent& e) override { pick (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override { pick (e.position); }

private:
    void pick (juce::Point<float> p)
    {
        const auto size = (float) juce::jmin (getWidth(), getHeight());
        const auto centre = getLocalBounds().toFloat().getCentre();
        const auto d = p - centre;
        const auto radius = size * 0.5f - 1.0f;
        auto angle = std::atan2 (-d.y, d.x);
        if (angle < 0.0f)
            angle += juce::MathConstants<float>::twoPi;
        picker.hue = angle / juce::MathConstants<float>::twoPi;
        picker.saturation = juce::jlimit (0.0f, 1.0f, d.getDistanceFromOrigin() / radius);
        picker.update (true, this);
    }

    // Issue #180 (round 190hx): the wheel is drawn with filled shapes, not with a picture. On Windows the "Custom color"
    // box is a see-through window, and there Direct2D showed no picture at all (0.1.27 and 0.1.28: the Channel rack's and
    // the Mixer's Change color › Custom color; the wheel worked but was invisible). Every hue is a thin wedge of the pure
    // colour (each one also covers the next, so no gap or seam shows), and a grey of the same brightness fades out from
    // the centre over them: for a fixed hue and brightness the colour is exactly the mix of that grey and the pure hue
    // that HSV gives at that saturation (the distance from the centre), as the picture had it.
    void paintWheel (juce::Graphics& g, juce::Point<float> origin, int size) const
    {
        const auto radius = (float) size * 0.5f - 1.0f;
        const auto centre = origin + juce::Point<float> ((float) size * 0.5f, (float) size * 0.5f);
        constexpr int wedges = 360;
        for (int i = 0; i < wedges; ++i)
        {
            const auto a0 = juce::MathConstants<float>::twoPi * (float) i / (float) wedges;
            const auto a1 = juce::MathConstants<float>::twoPi * (float) (i + 2) / (float) wedges;
            juce::Path wedge;
            wedge.startNewSubPath (centre);
            wedge.lineTo (centre + juce::Point<float> (std::cos (a0), -std::sin (a0)) * (radius + 0.5f));
            wedge.lineTo (centre + juce::Point<float> (std::cos (a1), -std::sin (a1)) * (radius + 0.5f));
            wedge.closeSubPath();
            g.setColour (juce::Colour::fromHSV (((float) i + 0.5f) / (float) wedges, 1.0f, picker.brightness, 1.0f));
            g.fillPath (wedge);
        }
        const auto grey = juce::Colour::fromHSV (0.0f, 0.0f, picker.brightness, 1.0f);
        g.setGradientFill (juce::ColourGradient (grey, centre, grey.withAlpha (0.0f), centre + juce::Point<float> (radius, 0.0f), true));
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f + 1.0f, radius * 2.0f + 1.0f).withCentre (centre));
    }

    // Issue #528 (round 190zy): the 360 wedges and the grey fade drawn once into a picture per size, display scale and
    // brightness, then blitted (the Theme page's scroll frames spent 16 % here). Only in an opaque window: issue #180's
    // see-through "Custom color" box showed no picture under Direct2D, so there (and with no window yet) the shapes are
    // drawn as before. The picture's anti-aliased rim is blended once more onto the page, which may move a rim pixel by
    // a level or two (measured: see the round's HANDOFF).
    bool paintCachedWheel (juce::Graphics& g, juce::Point<int> origin, int size)
    {
        auto* peer = getPeer();
        if (! paintCaches528() || peer == nullptr || (peer->getStyleFlags() & juce::ComponentPeer::windowIsSemiTransparent) != 0)
            return false;
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto physical = (float) size * scale;
        // (and only where the picture's corner lands on a whole device pixel: a scroll position that puts it between two,
        // at 150 %, would resample the picture, up to 73 levels off the shapes)
        const auto corner = getTopLevelComponent()->getLocalPoint (this, origin.toFloat()) * scale;
        const auto whole = [] (float v) { return std::abs (v - std::round (v)) <= 0.001f; };
        if (! whole (physical) || ! whole (corner.x) || ! whole (corner.y))
            return false;
        if (! wheel.isValid() || wheelSize != size || wheelScale != scale || wheelBrightness != picker.brightness)
        {
            wheel = juce::Image (juce::Image::ARGB, (int) std::round (physical), (int) std::round (physical), true); // (the platform's own image type: a software picture drawn into a Direct2D window is uploaded at every paint)
            juce::Graphics wg (wheel);
            wg.addTransform (juce::AffineTransform::scale (scale));
            paintWheel (wg, {}, size);
            wheelSize = size;
            wheelScale = scale;
            wheelBrightness = picker.brightness;
        }
        g.drawImageTransformed (wheel, juce::AffineTransform::scale (1.0f / scale).translated ((float) origin.x, (float) origin.y), false);
        return true;
    }

    ColourPicker& picker;
    juce::Image wheel;
    int wheelSize = 0;
    float wheelScale = 0.0f, wheelBrightness = -1.0f;
};

// --- the brightness strip ---------------------------------------------------------------------------------------------
class ColourPicker::Strip final : public juce::Component
{
public:
    explicit Strip (ColourPicker& p) : picker (p) {}

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour::fromHSV (picker.hue, picker.saturation, 1.0f, 1.0f), r.getTopLeft(),
                                                 juce::Colours::black, r.getBottomLeft(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (theme::colour::borderStrong);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const auto y = r.getY() + (1.0f - picker.brightness) * r.getHeight();
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (r.getX() - 1.0f, y - 1.5f, r.getWidth() + 2.0f, 3.0f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRect (juce::Rectangle<float> (r.getX() - 1.0f, y - 2.5f, r.getWidth() + 2.0f, 5.0f), 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { pick (e.position.y); }
    void mouseDrag (const juce::MouseEvent& e) override { pick (e.position.y); }

private:
    void pick (float y)
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
        picker.brightness = juce::jlimit (0.0f, 1.0f, 1.0f - (y - r.getY()) / juce::jmax (1.0f, r.getHeight()));
        picker.update (true, this);
    }

    ColourPicker& picker;
};

// --- the picker -------------------------------------------------------------------------------------------------------
ColourPicker::ColourPicker (juce::Colour initial, bool isCompact) : original (initial), compact (isCompact)
{
    wheel = std::make_unique<Wheel> (*this);
    strip = std::make_unique<Strip> (*this);
    addAndMakeVisible (*wheel);
    addAndMakeVisible (*strip);

    auto setUp = [this] (juce::Slider& s, juce::Label& l, const juce::String& name, double max, const juce::String& suffix) {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s.setRange (0.0, max, 1.0);
        s.setTextValueSuffix (suffix);
        s.setName (name);
        s.onValueChange = [this, &s] {
            if (updating)
                return;
            if (&s == &hueSlider)
                hue = (float) (s.getValue() / 360.0);
            else if (&s == &saturationSlider)
                saturation = (float) (s.getValue() / 100.0);
            else
                brightness = (float) (s.getValue() / 100.0);
            update (true, &s);
        };
        l.setText (name, juce::dontSendNotification);
        l.setFont (theme::font (theme::type::small));
        l.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (s);
        addAndMakeVisible (l);
    };
    setUp (hueSlider, hueLabel, tr ("Hue"), 359.0, juce::String::fromUTF8 ("\xc2\xb0"));
    setUp (saturationSlider, saturationLabel, tr ("Saturation"), 100.0, "%");
    setUp (brightnessSlider, brightnessLabel, tr ("Brightness"), 100.0, "%");

    hexLabel.setText (tr ("Hex"), juce::dontSendNotification);
    hexLabel.setFont (theme::font (theme::type::small));
    hexLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
    addAndMakeVisible (hexLabel);
    hexField.setFont (theme::monoFont (theme::type::body));
    hexField.setInputRestrictions (9, "#0123456789abcdefABCDEF");
    hexField.setIndents (6, 3);
    hexField.setTooltip (tr ("A color as #RRGGBB (Enter applies)"));
    auto applyHex = [this] {
        std::uint32_t argb = 0;
        if (themes::parseHex (hexField.getText().toStdString(), argb))
            setColour (juce::Colour (argb), true);
        else
            update (false, nullptr); // back to the current value
    };
    hexField.onReturnKey = applyHex;
    hexField.onFocusLost = applyHex;
    addAndMakeVisible (hexField);

    setColour (initial, false);
    setSize (preferredWidth, preferredHeight());
}

ColourPicker::~ColourPicker() = default;

juce::Colour ColourPicker::getColour() const
{
    return juce::Colour::fromHSV (hue, saturation, brightness, 1.0f);
}

void ColourPicker::setColour (juce::Colour c, bool notify)
{
    float h = 0.0f, s = 0.0f, v = 0.0f;
    c.getHSB (h, s, v);
    if (s > 0.0f) // a grey keeps the hue the user had
        hue = h;
    saturation = s;
    brightness = v;
    update (notify, nullptr);
}

void ColourPicker::setOriginal (juce::Colour c)
{
    original = c;
    repaint (previewArea);
}

void ColourPicker::update (bool notify, juce::Component* source)
{
    {
        const juce::ScopedValueSetter<bool> guard (updating, true);
        if (source != &hueSlider)
            hueSlider.setValue (std::round (hue * 360.0f) >= 360.0f ? 0.0 : std::round (hue * 360.0f), juce::dontSendNotification);
        if (source != &saturationSlider)
            saturationSlider.setValue (std::round (saturation * 100.0f), juce::dontSendNotification);
        if (source != &brightnessSlider)
            brightnessSlider.setValue (std::round (brightness * 100.0f), juce::dontSendNotification);
        if (! hexField.hasKeyboardFocus (true) || source == nullptr)
            hexField.setText (themes::toHex (getColour().getARGB()), false);
    }
    wheel->repaint();
    strip->repaint();
    repaint (previewArea);
    if (notify && onChange)
        onChange (getColour());
}

void ColourPicker::resized()
{
    auto area = getLocalBounds();
    const auto wheelSize = juce::jmin (area.getHeight(), compact ? 140 : 168);
    wheel->setBounds (area.removeFromLeft (wheelSize).withSizeKeepingCentre (wheelSize, wheelSize));
    area.removeFromLeft (8);
    strip->setBounds (area.removeFromLeft (16).withSizeKeepingCentre (16, wheelSize));
    area.removeFromLeft (12);

    const auto rowH = compact ? 24 : 28;
    previewArea = area.removeFromTop (rowH).reduced (0, 2);
    area.removeFromTop (compact ? 4 : 8);
    for (auto [s, l] : { std::pair { &hueSlider, &hueLabel }, { &saturationSlider, &saturationLabel }, { &brightnessSlider, &brightnessLabel } })
    {
        auto row = area.removeFromTop (rowH);
        l->setBounds (row.removeFromLeft (70));
        s->setBounds (row);
    }
    area.removeFromTop (4);
    auto row = area.removeFromTop (rowH);
    hexLabel.setBounds (row.removeFromLeft (70));
    hexField.setBounds (row.removeFromLeft (100).reduced (0, 1));
}

void ColourPicker::paint (juce::Graphics& g)
{
    if (previewArea.isEmpty())
        return;
    // before | after
    const auto r = previewArea.toFloat();
    const auto half = r.withWidth (r.getWidth() * 0.5f);
    g.setColour (original);
    g.fillRoundedRectangle (half, 4.0f);
    g.setColour (getColour());
    g.fillRoundedRectangle (half.withX (half.getRight()), 4.0f);
    g.setFont (theme::font (theme::type::small));
    g.setColour (juce::Colour (themes::readableTextOn (original.getARGB())));
    g.drawText (tr ("Before"), half.toNearestInt(), juce::Justification::centred);
    g.setColour (juce::Colour (themes::readableTextOn (getColour().getARGB())));
    g.drawText (trc ("@color after change: New"), half.withX (half.getRight()).toNearestInt(), juce::Justification::centred);
    g.setColour (theme::colour::borderStrong);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

// --- the pop-up -------------------------------------------------------------------------------------------------------
namespace
{
class PickerPopup final : public juce::Component
{
public:
    PickerPopup (const juce::String& titleText, juce::Colour initial, std::function<void (juce::Colour)> preview, std::function<void (juce::Colour)> done,
                 std::function<void()> cancelled, std::function<void()> resetTo)
        : picker (initial), onPreview (std::move (preview)), onDone (std::move (done)), onCancel (std::move (cancelled)), onReset (std::move (resetTo))
    {
        if (onReset)
        {
            reset.onClick = [this] {
                if (finished)
                    return;
                finished = true;
                onReset();
                if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();
            };
            addAndMakeVisible (reset);
        }
        title.setText (titleText, juce::dontSendNotification);
        title.setFont (theme::font (theme::type::body, true));
        addAndMakeVisible (title);
        addAndMakeVisible (picker);
        picker.onChange = [this] (juce::Colour c) {
            if (onPreview)
                onPreview (c);
        };
        ok.onClick = [this] { finish (true); };
        cancel.onClick = [this] { finish (false); };
        ok.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        ok.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        addAndMakeVisible (ok);
        addAndMakeVisible (cancel);
        setWantsKeyboardFocus (true);
        setSize (ColourPicker::preferredWidth + 24, picker.preferredHeight() + 90);
    }

    ~PickerPopup() override
    {
        if (! finished && onDone) // closed by clicking outside: keep the colour
            onDone (picker.getColour());
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            finish (false);
            return true;
        }
        if (key == juce::KeyPress::returnKey)
        {
            finish (true);
            return true;
        }
        return false;
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12, 10);
        title.setBounds (area.removeFromTop (22));
        area.removeFromTop (6);
        picker.setBounds (area.removeFromTop (picker.preferredHeight()));
        area.removeFromTop (10);
        // (round 190oo, WG-6: the one button order of LYNX's dialogs: Reset on the left, Cancel, OK in the accent at the far right)
        auto buttons = area.removeFromTop (28);
        ok.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        cancel.setBounds (buttons.removeFromRight (90));
        reset.setBounds (buttons.removeFromLeft (80));
    }

private:
    void finish (bool keep)
    {
        if (finished)
            return;
        finished = true;
        if (keep && onDone)
            onDone (picker.getColour());
        if (! keep && onCancel)
            onCancel();
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }

    juce::Label title;
    ColourPicker picker;
    juce::TextButton ok { tr ("OK") }, cancel { tr ("Cancel") }, reset { tr ("Reset") };
    std::function<void (juce::Colour)> onPreview, onDone;
    std::function<void()> onCancel, onReset;
    bool finished = false;
};
} // namespace

void showColourPickerPopup (juce::Rectangle<int> screenArea, const juce::String& title, juce::Colour initial, std::function<void (juce::Colour)> onPreview,
                            std::function<void (juce::Colour)> onDone, std::function<void()> onCancel, std::function<void()> onReset)
{
    auto content = std::make_unique<PickerPopup> (title, initial, std::move (onPreview), std::move (onDone), std::move (onCancel), std::move (onReset));
    juce::CallOutBox::launchAsynchronously (std::move (content), screenArea, nullptr);
}

namespace
{
// Live's swatch grid inside a popup menu (round 190xt): one cell per colour, the current one framed, the hovered one lit
class SwatchGrid final : public juce::PopupMenu::CustomComponent
{
public:
    SwatchGrid (std::uint32_t current, std::function<void (std::uint32_t)> setColour, std::function<std::uint32_t (int)> colourAt, int count, int columns)
        : juce::PopupMenu::CustomComponent (false), now (current), set (std::move (setColour)), at (std::move (colourAt)), cells (count), across (juce::jmax (1, columns))
    {
    }

    void getIdealSize (int& width, int& height) override
    {
        width = left + pad + across * cell;
        height = pad * 2 + rows() * cell;
    }

    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < cells; ++i)
        {
            const auto r = cellBounds (i);
            const auto c = juce::Colour (at (i));
            g.setColour (c);
            g.fillRect (r.reduced (2));
            if (i == hover || (c.getARGB() | 0xff000000u) == (now | 0xff000000u))
            {
                g.setColour (theme::colour::textPrimary);
                g.drawRect (r.reduced (1), 1);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
    void mouseDrag (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto i = indexAt (e.getPosition());
        if (i < 0)
            return;
        const auto colour = at (i);
        auto apply = set;
        triggerMenuItem(); // (closes the menu)
        juce::MessageManager::callAsync ([apply, colour] { apply (colour); });
    }

private:
    static constexpr int cell = 16, pad = 4, left = 36; // (left: the grid starts under the items' text, as Live's)
    int rows() const noexcept { return (cells + across - 1) / across; }
    juce::Rectangle<int> cellBounds (int i) const noexcept { return { left + (i % across) * cell, pad + (i / across) * cell, cell, cell }; }
    int indexAt (juce::Point<int> p) const noexcept
    {
        for (int i = 0; i < cells; ++i)
            if (cellBounds (i).contains (p))
                return i;
        return -1;
    }
    void setHover (int i)
    {
        if (i != hover)
        {
            hover = i;
            repaint();
        }
    }

    std::uint32_t now;
    std::function<void (std::uint32_t)> set;
    std::function<std::uint32_t (int)> at;
    int cells, across, hover = -1;
};
} // namespace

void addColourSwatches (juce::PopupMenu& menu, std::uint32_t current, std::function<void (std::uint32_t)> set, std::function<std::uint32_t (int)> paletteAt,
                        int count, int columns, juce::Rectangle<int> screenArea)
{
    menu.addItem (tr ("No Color"), true, current == 0, [set] { set (0); });
    menu.addCustomItem (0x190f7, std::make_unique<SwatchGrid> (current, set, std::move (paletteAt), count, columns), nullptr, tr ("Change color"));
    menu.addItem (tr ("Custom color..."), [set, current, screenArea] {
        showColourPickerPopup (screenArea, tr ("Custom color"), current != 0 ? juce::Colour (current) : juce::Colour (lynxPalette()[0]), {},
                               [set] (juce::Colour c) { set (c.getARGB()); });
    });
}

juce::PopupMenu colourMenu (std::uint32_t current, std::function<void (std::uint32_t)> set, juce::Rectangle<int> screenArea)
{
    juce::PopupMenu colours;
    colours.addItem (tr ("Default"), true, current == 0, [set] { set (0); });
    colours.addSeparator();
    for (auto c : lynxPalette())
    {
        juce::Image swatch (juce::Image::ARGB, 16, 16, true);
        juce::Graphics (swatch).fillAll (juce::Colour (c));
        // (an Item made with its text gets the ID JUCE's own addItem uses; a default-made one has ID 0 and JUCE never
        // triggers it: the bug behind "Change color does nothing", issue #9)
        juce::PopupMenu::Item item (juce::String (themes::toHex (c)));
        item.image = std::make_unique<juce::DrawableImage> (swatch);
        item.isTicked = current == c;
        item.action = [set, c] { set (c); };
        colours.addItem (std::move (item));
    }
    colours.addSeparator();
    const auto custom = current != 0 && std::find (lynxPalette().begin(), lynxPalette().end(), current) == lynxPalette().end();
    colours.addItem (tr ("Custom color..."), true, custom, [set, current, screenArea] {
        showColourPickerPopup (screenArea, tr ("Custom color"), current != 0 ? juce::Colour (current) : juce::Colour (lynxPalette()[0]), {},
                               [set] (juce::Colour c) { set (c.getARGB()); });
    });
    return colours;
}
} // namespace lynx::ui
