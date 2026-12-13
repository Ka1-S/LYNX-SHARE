// Braid's modulation matrix page (ui/BraidMatrix.h, round 190xs): Live's Meld matrix as read on screen, drawn by LYNX code.

#include "ui/BraidMatrix.h"
#include "engine/SafeText.h"

#include <algorithm>
#include <cmath>

#include "core/Braid.h"
#include "core/CowVector.h"
#include "core/Song.h"
#include "engine/AudioEngine.h"
#include "ui/I18n.h"
#include "ui/Theme.h"

namespace lynx
{
namespace braidmatrix
{
namespace
{
namespace b = braid;
constexpr int topBar = 32, header = 20, rowHeight = 22, nameWidth = 128, footer = 32; // (the hint may wrap to two lines: French, German, Russian...)

bool isPitchRow (int target) noexcept
{
    const auto t = target % b::tgt::perEngine;
    return t == b::tgt::pitch || t == b::tgt::pitchQuant;
}
juce::String u8 (const std::string& s) { return lynx::utf8text::toJuce (s); }
// a target's name on the page: the engine's own row names (Live: "Detune", "Pitch Mod"…, the engine is the shown tab)
juce::String rowName (int target)
{
    const auto n = b::targetName (target);
    return u8 (n.size() > 2 ? n.substr (2) : n); // (Braid's parameter names stay as named, as the knob list's)
}
void padState (ChannelDef& c)
{
    if ((int) c.modelParams.size() < b::stateSize)
    {
        const auto d = braidDefaults();
        const auto from = c.modelParams.size();
        c.modelParams.resize ((std::size_t) b::stateSize);
        for (auto i = from; i < (std::size_t) b::stateSize && i < d.size(); ++i)
            c.modelParams[i] = d[i];
    }
}
} // namespace

std::vector<int> columns (int engine, int tab)
{
    const auto own = engine == 1 ? b::src::bAmpEnv : b::src::aAmpEnv;
    switch (tab)
    {
        case midiTab: return { b::src::velocity, b::src::key, b::src::pitchBend, b::src::pressure, b::src::modWheel, b::src::random };
        case mpeTab: return { b::src::velocity, b::src::notePitchBend, b::src::slide, b::src::pressure };
        default: return { own, own + 1, own + 2, own + 3, own + 4, b::src::spread };
    }
}

juce::String columnName (int source)
{
    switch (source)
    {
        case b::src::aAmpEnv: case b::src::bAmpEnv: return tr ("Amp Env");
        case b::src::aModEnv: case b::src::bModEnv: return tr ("Mod Env");
        case b::src::aLfo1: case b::src::bLfo1: return tr ("LFO 1");
        case b::src::aLfo1Fx: case b::src::bLfo1Fx: return tr ("LFO 1 FX");
        case b::src::aLfo2: case b::src::bLfo2: return tr ("LFO 2");
        case b::src::velocity: return tr ("Vel");
        case b::src::key: return tr ("Pitch");
        case b::src::pitchBend: return "PB";
        case b::src::notePitchBend: return tr ("Note PB");
        case b::src::pressure: return tr ("Press");
        case b::src::modWheel: return tr ("Mod W");
        case b::src::random: return tr ("Rand");
        case b::src::slide: return tr ("Slide");
        case b::src::spread: return tr ("Spread");
        default: return {};
    }
}

juce::String cellText (int target, double a)
{
    if (a == 0.0 || ! std::isfinite (a))
        return {};
    if (isPitchRow (target))
    {
        // Live: LFO 1 0.25 -> "12", LFO 1 FX 0.3 -> "14.4", PB 7/48 -> "7" [SHOT 190xs l08, l10]
        const auto st = std::round (a * 48.0 * 10.0) / 10.0;
        return st == std::round (st) ? juce::String ((int) st) : juce::String (st, 1);
    }
    return juce::String (juce::roundToInt (a * 100.0));
}

double dragAmount (int target, double start, int pixels, bool fine)
{
    auto v = std::clamp (start + pixels / 100.0 * (fine ? 0.1 : 1.0), -1.0, 1.0);
    const auto grid = isPitchRow (target) ? 480.0 : 100.0; // 0.1 semitone / 1 %
    return std::round (v * grid) / grid;
}

// --- the page ------------------------------------------------------------------------------------------------------------
Page::Page (AudioEngine& e, std::function<ChannelDef* (Song&)> l, int c)
    : engine (e),
      locate (std::move (l)),
      channel (c)
{
    setName ("Braid modulation matrix");
    setWantsKeyboardFocus (true);
    auto setup = [this] (juce::TextButton& button, const juce::String& text, const juce::String& tip, int group) {
        button.setButtonText (text);
        button.setTooltip (tip);
        button.setWantsKeyboardFocus (false);
        if (group != 0)
        {
            button.setClickingTogglesState (true);
            button.setRadioGroupId (group);
        }
        addAndMakeVisible (button);
    };
    setup (engineA, "A", tr ("Engine A's modulation"), 1);
    setup (engineB, "B", tr ("Engine B's modulation"), 1);
    setup (matrixButton, tr ("Matrix"), tr ("The engine's envelopes and LFOs, and the voice spread"), 2);
    setup (midiButton, tr ("MIDI"), tr ("Velocity, key pitch, pitch bend, pressure, mod wheel and a random value per note"), 2);
    setup (mpeButton, tr ("MPE"), tr ("Each note's own velocity, pitch bend, slide and pressure"), 2);
    setup (addButton, tr ("Add target"), tr ("Adds a row for one of the engine's knobs"), 0);
    setup (copyButton, {}, {}, 0);
    setup (clearButton, tr ("Clear"), {}, 0);
    engineA.onClick = [this] { showEngine (0); };
    engineB.onClick = [this] { showEngine (1); };
    matrixButton.onClick = [this] { showTab (matrixTab); };
    midiButton.onClick = [this] { showTab (midiTab); };
    mpeButton.onClick = [this] { showTab (mpeTab); };
    addButton.onClick = [this] { showAddMenu(); };
    copyButton.onClick = [this] { copyToOther(); };
    clearButton.onClick = [this] { clearTab(); };
    refreshButtons();
    setSize (pageWidth, pageHeight);
    engine.addChangeListener (this);
}

Page::~Page() { engine.removeChangeListener (this); }

const ChannelDef* Page::def() const
{
    const auto* c = locate ? cowRead ([&] { return locate (const_cast<Song&> (engine.getSong())); }) : nullptr;
    return c != nullptr && c->instrument == InstrumentKind::braid ? c : nullptr;
}

double Page::amount (int target, int source) const
{
    if (target < 0 || target >= b::targetCount || source < 0 || source >= b::sourceCount)
        return 0.0;
    const auto index = b::matrixIndex (target, source);
    if (const auto* c = def(); c != nullptr && index < (int) c->modelParams.size())
        return c->modelParams[(std::size_t) index];
    return b::defaults()[(std::size_t) index];
}

void Page::setAmount (int target, int source, double value, bool undoable)
{
    if (target < 0 || target >= b::targetCount || source < 0 || source >= b::sourceCount || ! std::isfinite (value))
        return;
    const auto index = b::matrixIndex (target, source);
    engine.editSong ([l = locate, index, v = (float) std::clamp (value, -1.0, 1.0)] (Song& s) {
        auto* c = l ? l (s) : nullptr;
        if (c == nullptr || c->instrument != InstrumentKind::braid)
            return;
        padState (*c);
        c->modelParams[(std::size_t) index] = v;
    }, undoable);
    repaint();
}

void Page::showEngine (int k)
{
    shownEngine = std::clamp (k, 0, 1);
    extra.clear();
    selTarget = selSource = -1;
    scroll = 0;
    refreshButtons();
    repaint();
}

void Page::showTab (int t)
{
    shownTab = std::clamp (t, 0, 2);
    selTarget = selSource = -1;
    refreshButtons();
    repaint();
}

void Page::refreshButtons()
{
    engineA.setToggleState (shownEngine == 0, juce::dontSendNotification);
    engineB.setToggleState (shownEngine == 1, juce::dontSendNotification);
    matrixButton.setToggleState (shownTab == matrixTab, juce::dontSendNotification);
    midiButton.setToggleState (shownTab == midiTab, juce::dontSendNotification);
    mpeButton.setToggleState (shownTab == mpeTab, juce::dontSendNotification);
    const auto other = shownEngine == 0 ? juce::String ("B") : juce::String ("A");
    const auto self = shownEngine == 0 ? juce::String ("A") : juce::String ("B");
    copyButton.setButtonText (tr ("Copy to {0}", { other }));
    copyButton.setTooltip (tr ("Copies this tab's amounts from engine {0} to engine {1}", { self, other }));
    clearButton.setTooltip (tr ("Sets this tab's amounts on engine {0} to 0", { self }));
    const auto tint = engineColour();
    for (auto* button : { &engineA, &engineB, &matrixButton, &midiButton, &mpeButton })
        button->setColour (juce::TextButton::buttonOnColourId, tint.withAlpha (0.85f));
}

juce::Colour Page::engineColour() const
{
    // (Meld tells its engines apart by colour; LYNX: A in the accent, B in the amber of its markers)
    return shownEngine == 0 ? theme::colour::accent : theme::colour::warning;
}

std::vector<int> Page::rows() const
{
    std::vector<int> r;
    const auto first = shownEngine * b::tgt::perEngine;
    for (int t = first; t < first + b::tgt::perEngine; ++t)
    {
        bool any = std::find (extra.begin(), extra.end(), t) != extra.end();
        for (int s = 0; s < b::sourceCount && ! any; ++s)
            any = amount (t, s) != 0.0;
        if (any)
            r.push_back (t);
    }
    return r;
}

std::vector<int> Page::addable() const
{
    const auto shown = rows();
    std::vector<int> r;
    const auto first = shownEngine * b::tgt::perEngine;
    for (int t = first; t < first + b::tgt::perEngine; ++t)
        if (std::find (shown.begin(), shown.end(), t) == shown.end())
            r.push_back (t);
    return r;
}

void Page::addRow (int target)
{
    if (target < shownEngine * b::tgt::perEngine || target >= (shownEngine + 1) * b::tgt::perEngine)
        return;
    if (std::find (extra.begin(), extra.end(), target) == extra.end())
        extra.push_back (target);
    // the new row in view, its first cell selected (a drag or the keyboard goes on from there)
    const auto r = rows();
    const auto at = (int) (std::find (r.begin(), r.end(), target) - r.begin());
    if (at < scroll)
        scroll = at;
    else if (at >= scroll + visibleRows())
        scroll = at - visibleRows() + 1;
    clampScroll();
    selTarget = target;
    selSource = columns (shownEngine, shownTab).front();
    repaint();
}

void Page::copyToOther()
{
    const auto from = shownEngine, to = 1 - shownEngine;
    const auto cols = columns (from, shownTab), dest = columns (to, shownTab);
    engine.editSong ([l = locate, from, to, cols, dest] (Song& s) {
        auto* c = l ? l (s) : nullptr;
        if (c == nullptr || c->instrument != InstrumentKind::braid)
            return;
        padState (*c);
        for (int t = 0; t < b::tgt::perEngine; ++t)
            for (std::size_t i = 0; i < cols.size(); ++i)
                c->modelParams[(std::size_t) b::matrixIndex (to * b::tgt::perEngine + t, dest[i])]
                    = c->modelParams[(std::size_t) b::matrixIndex (from * b::tgt::perEngine + t, cols[i])];
    });
    repaint();
}

void Page::clearTab()
{
    const auto k = shownEngine;
    const auto cols = columns (k, shownTab);
    engine.editSong ([l = locate, k, cols] (Song& s) {
        auto* c = l ? l (s) : nullptr;
        if (c == nullptr || c->instrument != InstrumentKind::braid)
            return;
        padState (*c);
        for (int t = 0; t < b::tgt::perEngine; ++t)
            for (const auto src : cols)
                c->modelParams[(std::size_t) b::matrixIndex (k * b::tgt::perEngine + t, src)] = 0.0f;
    });
    selTarget = selSource = -1;
    clampScroll();
    repaint();
}

juce::Rectangle<int> Page::gridArea() const { return getLocalBounds().reduced (8, 0).withTrimmedTop (topBar + 4).withTrimmedBottom (footer); }

int Page::visibleRows() const { return std::max (1, (gridArea().getHeight() - header) / rowHeight); }

void Page::clampScroll() { scroll = std::clamp (scroll, 0, std::max (0, (int) rows().size() - visibleRows())); }

juce::Rectangle<int> Page::cellBounds (int row, int column) const
{
    const auto g = gridArea();
    const auto cols = (int) columns (shownEngine, shownTab).size();
    const auto cw = (g.getWidth() - nameWidth) / std::max (1, cols);
    return { g.getX() + nameWidth + column * cw, g.getY() + header + (row - scroll) * rowHeight, cw, rowHeight };
}

std::pair<int, int> Page::hit (juce::Point<int> p) const
{
    const auto g = gridArea();
    if (! g.contains (p) || p.y < g.getY() + header || p.x < g.getX() + nameWidth)
        return { -1, -1 };
    const auto r = rows();
    const auto row = (p.y - g.getY() - header) / rowHeight + scroll;
    const auto cols = columns (shownEngine, shownTab);
    const auto cw = (g.getWidth() - nameWidth) / std::max (1, (int) cols.size());
    const auto col = (p.x - g.getX() - nameWidth) / std::max (1, cw);
    if (row < 0 || row >= (int) r.size() || col < 0 || col >= (int) cols.size())
        return { -1, -1 };
    return { r[(std::size_t) row], cols[(std::size_t) col] };
}

void Page::resized()
{
    auto bar = getLocalBounds().reduced (8, 0).withHeight (topBar).withTrimmedTop (6).withTrimmedBottom (2);
    engineA.setBounds (bar.removeFromLeft (30));
    engineB.setBounds (bar.removeFromLeft (30));
    bar.removeFromLeft (12);
    // (a button is at least as wide as its text in the language shown: text fit, e.g. Russian "Очистить")
    const auto fit = [&bar] (juce::TextButton& button, int least) {
        const auto font = button.getLookAndFeel().getTextButtonFont (button, bar.getHeight());
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (font, button.getButtonText(), 0.0f, 0.0f);
        const auto text = (int) std::ceil (glyphs.getBoundingBox (0, -1, true).getWidth());
        return std::max (least, text + 2 * 8 + 4);
    };
    matrixButton.setBounds (bar.removeFromLeft (fit (matrixButton, 76)));
    midiButton.setBounds (bar.removeFromLeft (fit (midiButton, 64)));
    mpeButton.setBounds (bar.removeFromLeft (fit (mpeButton, 64)));
    clearButton.setBounds (bar.removeFromRight (fit (clearButton, 70)));
    bar.removeFromRight (4);
    copyButton.setBounds (bar.removeFromRight (fit (copyButton, 98)));
    bar.removeFromRight (4);
    addButton.setBounds (bar.removeFromRight (std::min (bar.getWidth() - 8, fit (addButton, 80))));
    engineA.setConnectedEdges (juce::Button::ConnectedOnRight);
    engineB.setConnectedEdges (juce::Button::ConnectedOnLeft);
    matrixButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    midiButton.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
    mpeButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    clampScroll();
}

void Page::paint (juce::Graphics& g)
{
    g.fillAll (theme::colour::bg2);
    const auto area = gridArea();
    const auto tint = engineColour();
    const auto cols = columns (shownEngine, shownTab);
    const auto r = rows();
    g.setColour (theme::colour::bg0);
    g.fillRect (area);
    // the header: the target column and a column per source
    g.setFont (theme::font (theme::type::small));
    g.setColour (theme::colour::textSecondary);
    g.drawText (tr ("Target"), area.withHeight (header).withWidth (nameWidth).reduced (6, 0), juce::Justification::centredLeft, false);
    for (int c = 0; c < (int) cols.size(); ++c)
    {
        const auto cell = cellBounds (scroll, c).withY (area.getY()).withHeight (header);
        g.setColour (tint);
        g.drawFittedText (columnName (cols[(std::size_t) c]), cell.reduced (2, 0), juce::Justification::centred, 1, 1.0f);
        g.fillRect (cell.getX() + 3, cell.getBottom() - 2, cell.getWidth() - 6, 1);
    }
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (area.withTrimmedTop (header));
        for (int i = scroll; i < (int) r.size() && i < scroll + visibleRows() + 1; ++i)
        {
            const auto t = r[(std::size_t) i];
            const auto y = area.getY() + header + (i - scroll) * rowHeight;
            const auto nameArea = juce::Rectangle<int> (area.getX() + 1, y + 1, nameWidth - 2, rowHeight - 2);
            g.setColour (theme::colour::bg3);
            g.fillRect (nameArea);
            g.setColour (t == selTarget ? theme::colour::textPrimary : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small).withStyle (t == selTarget ? juce::Font::bold : juce::Font::plain));
            g.drawFittedText (rowName (t), nameArea.reduced (6, 0), juce::Justification::centredLeft, 1, 1.0f);
            g.setFont (theme::font (theme::type::small));
            for (int c = 0; c < (int) cols.size(); ++c)
            {
                const auto cell = cellBounds (i, c).reduced (1);
                const auto a = amount (t, cols[(std::size_t) c]);
                g.setColour (theme::colour::bg3.darker (0.25f));
                g.fillRect (cell);
                if (a != 0.0)
                {
                    g.setColour (tint);
                    g.drawFittedText (cellText (t, a), cell.withTrimmedBottom (4), juce::Justification::centred, 1, 1.0f);
                    // the amount as a bar from the cell's centre (Live draws the same short bar under the number)
                    const auto half = cell.getWidth() / 2 - 4;
                    const auto w = std::max (1, (int) std::lround (std::min (1.0, std::abs (a)) * half));
                    g.fillRect (a > 0 ? cell.getCentreX() : cell.getCentreX() - w, cell.getBottom() - 4, w, 2);
                }
                if (t == selTarget && cols[(std::size_t) c] == selSource)
                {
                    g.setColour (theme::colour::textPrimary.withAlpha (0.8f));
                    g.drawRect (cell, 1);
                }
            }
        }
    }
    if (r.empty())
    {
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::body));
        g.drawFittedText (tr ("No modulation on this engine yet: Add target, then drag a cell up or down."),
                          area.withTrimmedTop (header).reduced (16, 8), juce::Justification::centred, 3, 1.0f);
    }
    else if ((int) r.size() > visibleRows())
    {
        // where the list is (it scrolls with the wheel)
        const auto track = area.withTrimmedTop (header).removeFromRight (3);
        const auto h = std::max (12, track.getHeight() * visibleRows() / (int) r.size());
        const auto y = track.getY() + (track.getHeight() - h) * scroll / std::max (1, (int) r.size() - visibleRows());
        g.setColour (theme::colour::bg6);
        g.fillRect (track.getX(), y, 3, h);
    }
    g.setColour (theme::colour::textSecondary);
    g.setFont (theme::font (theme::type::caption));
    g.drawFittedText (tr ("Drag a cell up or down to set how much it moves the knob (Shift: fine); double-click or Delete sets it to 0."),
                      getLocalBounds().reduced (8, 0).removeFromBottom (footer), juce::Justification::centredLeft, 2, 1.0f);
}

void Page::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto [t, s] = hit (e.getPosition());
    dragTarget = -1;
    if (t < 0)
    {
        if (e.mods.isPopupMenu() && gridArea().contains (e.getPosition()))
            showAddMenu();
        return;
    }
    selTarget = t, selSource = s;
    repaint();
    if (e.mods.isPopupMenu())
    {
        showCellMenu (t, s);
        return;
    }
    dragTarget = t, dragSource = s, dragStart = amount (t, s), dragStartY = e.y, dragMoved = false;
}

void Page::mouseDrag (const juce::MouseEvent& e)
{
    if (dragTarget < 0)
        return;
    const auto v = dragAmount (dragTarget, dragStart, dragStartY - e.y, e.mods.isShiftDown());
    if (v != amount (dragTarget, dragSource))
    {
        setAmount (dragTarget, dragSource, v); // (the whole drag is one undo step: AudioEngine joins a held click's edits)
        dragMoved = true;
    }
}

void Page::mouseUp (const juce::MouseEvent&)
{
    if (dragTarget >= 0 && dragMoved)
        if (const auto t = dragTarget; std::find (extra.begin(), extra.end(), t) != extra.end())
            extra.erase (std::remove (extra.begin(), extra.end(), t), extra.end()); // (an amount keeps it listed from now on)
    dragTarget = -1;
}

void Page::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const auto [t, s] = hit (e.getPosition()); t >= 0 && amount (t, s) != 0.0)
        setAmount (t, s, 0.0);
}

void Page::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! gridArea().contains (e.getPosition()) || (int) rows().size() <= visibleRows())
        return;
    scroll += wheel.deltaY < 0 ? 1 : (wheel.deltaY > 0 ? -1 : 0);
    clampScroll();
    repaint();
}

bool Page::keyPressed (const juce::KeyPress& key)
{
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && selTarget >= 0 && selSource >= 0)
    {
        setAmount (selTarget, selSource, 0.0);
        return true;
    }
    return false;
}

juce::String Page::getTooltip()
{
    const auto p = getMouseXYRelative();
    const auto [t, s] = hit (p);
    if (t < 0)
        return {};
    const auto a = amount (t, s);
    auto value = a == 0.0 ? juce::String ("0") : cellText (t, a);
    value += isPitchRow (t) ? " st" : " %";
    return columnName (s) + " > " + rowName (t) + ": " + value;
}

void Page::selectCell (int target, int source)
{
    selTarget = target, selSource = source;
    repaint();
}

int Page::menuItemCount (int menu) const
{
    if (menu == 0)
        return (int) addable().size();
    return selTarget >= 0 && selSource >= 0 ? 1 : 0;
}

bool Page::runMenuItem (int menu, int index)
{
    if (menu == 0)
    {
        const auto list = addable();
        if (index < 0 || index >= (int) list.size())
            return false;
        addRow (list[(std::size_t) index]);
        return true;
    }
    if (index != 0 || selTarget < 0 || selSource < 0)
        return false;
    setAmount (selTarget, selSource, 0.0);
    return true;
}

void Page::showAddMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (tr ("Add a modulation target"));
    const auto list = addable();
    for (std::size_t i = 0; i < list.size(); ++i)
        m.addItem (rowName (list[i]), [safe = juce::Component::SafePointer<Page> (this), i] {
            if (safe != nullptr)
                safe->runMenuItem (0, (int) i);
        });
    if (list.empty())
        m.addItem (tr ("Every target is listed"), false, false, [] {});
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton));
}

void Page::showCellMenu (int target, int source)
{
    juce::PopupMenu m;
    m.addItem (tr ("Return to Default"), amount (target, source) != 0.0, false, [safe = juce::Component::SafePointer<Page> (this)] {
        if (safe != nullptr)
            safe->runMenuItem (1, 0);
    });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (juce::Desktop::getMousePosition(), juce::Desktop::getMousePosition()).expanded (1)));
}

void Page::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (def() == nullptr)
        return;
    clampScroll();
    repaint();
}

juce::StringArray Page::cutTexts() const
{
    juce::StringArray cut;
    const auto test = [&cut] (const juce::Font& font, const juce::String& text, juce::Rectangle<int> r, int lines = 1) {
        if (text.isEmpty() || r.getWidth() <= 4)
            return;
        juce::GlyphArrangement fitted, full;
        fitted.addFittedText (font, text, 0.0f, 0.0f, (float) r.getWidth(), (float) r.getHeight(), juce::Justification::centredLeft, lines, 1.0f);
        full.addLineOfText (font, text, 0.0f, 0.0f);
        auto visible = [] (juce::GlyphArrangement& ga) {
            int n = 0;
            for (int i = 0; i < ga.getNumGlyphs(); ++i)
                n += ga.getGlyph (i).isWhitespace() ? 0 : 1;
            return n;
        };
        if (visible (fitted) < visible (full) || (lines == 1 && full.getBoundingBox (0, -1, true).getWidth() > (float) r.getWidth() + 0.5f)
            || fitted.getBoundingBox (0, -1, true).getHeight() > (float) r.getHeight() + 0.5f)
            cut.add (text);
    };
    const auto small = theme::font (theme::type::small), bold = small.withStyle (juce::Font::bold);
    const auto g = gridArea();
    // every tab's column names in their cells, every target name in the name column, the hint, the buttons' texts
    for (int k = 0; k < 2; ++k)
        for (int t = 0; t < 3; ++t)
        {
            const auto cols = columns (k, t);
            const auto cw = (g.getWidth() - nameWidth) / std::max (1, (int) cols.size());
            for (const auto s : cols)
                test (small, columnName (s), { 0, 0, cw - 4, header });
        }
    for (int t = 0; t < b::targetCount; ++t)
        test (bold, rowName (t), { 0, 0, nameWidth - 2 - 12, rowHeight - 2 });
    test (theme::font (theme::type::small), tr ("Target"), { 0, 0, nameWidth - 12, header });
    test (theme::font (theme::type::caption),
          tr ("Drag a cell up or down to set how much it moves the knob (Shift: fine); double-click or Delete sets it to 0."),
          { 0, 0, getWidth() - 16, footer }, 2);
    for (auto* button : { &engineA, &engineB, &matrixButton, &midiButton, &mpeButton, &addButton, &copyButton, &clearButton })
    {
        auto& lf = const_cast<juce::TextButton*> (button)->getLookAndFeel();
        test (lf.getTextButtonFont (*const_cast<juce::TextButton*> (button), button->getHeight()), button->getButtonText(),
              button->getLocalBounds().reduced (std::min (8, button->getWidth() / 6), 0));
    }
    return cut;
}
} // namespace braidmatrix

std::unique_ptr<juce::Component> makeBraidMatrixPage (AudioEngine& engine, std::function<ChannelDef* (Song&)> locate, int channel)
{
    return std::make_unique<braidmatrix::Page> (engine, std::move (locate), channel);
}
} // namespace lynx
