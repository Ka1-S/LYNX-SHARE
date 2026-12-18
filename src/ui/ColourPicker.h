#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui
{
// LYNX's colour picker (round 162d, issues #8 / #9): a hue/saturation wheel, a brightness strip, H / S / V sliders, a
// hex field and a before/after preview. Used by Options › Theme (accent, background, workspace) and by the
// "Rename and color" dialogs of mixer tracks, channels, patterns and playlist tracks.
// Issue #528 (round 190zy): the Theme page's picture caches (the colour wheel, the preset thumbnails) are used while
// this is true (default); the pair shots switch it off to draw the before picture in the same build.
bool& paintCaches528() noexcept;

class ColourPicker final : public juce::Component
{
public:
    explicit ColourPicker (juce::Colour initial = juce::Colours::red, bool compact = false);
    ~ColourPicker() override;

    juce::Colour getColour() const;
    // `notify` false: no onChange (e.g. the owner setting the colour from a swatch)
    void setColour (juce::Colour c, bool notify = false);
    // the colour the preview shows as "before" (default: the initial one)
    void setOriginal (juce::Colour c);

    std::function<void (juce::Colour)> onChange; // every change while dragging

    void resized() override;
    void paint (juce::Graphics&) override;

    static constexpr int preferredWidth = 360;
    int preferredHeight() const noexcept { return compact ? 150 : 176; }

private:
    class Wheel;
    class Strip;
    void update (bool notify, juce::Component* source);

    float hue = 0.0f, saturation = 1.0f, brightness = 1.0f;
    juce::Colour original;
    bool compact = false, updating = false;
    std::unique_ptr<Wheel> wheel;
    std::unique_ptr<Strip> strip;
    juce::Slider hueSlider, saturationSlider, brightnessSlider;
    juce::Label hueLabel, saturationLabel, brightnessLabel, hexLabel;
    juce::TextEditor hexField;
    juce::Rectangle<int> previewArea;
};

// A colour picker in a pop-up pointing at `screenArea` (e.g. the mouse position) (OK or clicking outside keeps the
// colour, Cancel / Escape restores the original).
// `onPreview` gets every change while the pop-up is open (live preview; may be empty); `onDone` gets the final colour
// on OK, `onCancel` runs when the change is dropped.
void showColourPickerPopup (juce::Rectangle<int> screenArea, const juce::String& title, juce::Colour initial, std::function<void (juce::Colour)> onPreview,
                            std::function<void (juce::Colour)> onDone, std::function<void()> onCancel = {},
                            std::function<void()> onReset = {}); // (given: a Reset button, as FL's colour selector)

// The "Change color" submenu of mixer tracks, channels, patterns, playlist tracks and clips: Default, LYNX's palette and
// "Custom color..." (the picker in a pop-up at `screenArea`). `set` gets the chosen colour (0 = default).
juce::PopupMenu colourMenu (std::uint32_t current, std::function<void (std::uint32_t)> set, juce::Rectangle<int> screenArea);

// Round 190xt (190xe KLM gap 2, Live 12.4.16's clip and scene menus [SHOT als035_190xe/shots/klm-live05.png, klm-live12c.png]):
// the colours inline in the menu itself, as Live shows them: "No Color", then a grid of `count` swatches `columns` wide
// (Live: its 70 colours, 14 x 5) — a click on one sets it and closes the menu; then LYNX's "Custom color..." (the
// picker at `screenArea`). `paletteAt` gives swatch i's colour. `set` gets the chosen colour (0 = none).
void addColourSwatches (juce::PopupMenu& menu, std::uint32_t current, std::function<void (std::uint32_t)> set, std::function<std::uint32_t (int)> paletteAt,
                        int count, int columns, juce::Rectangle<int> screenArea);
} // namespace lynx::ui
