#include "ui/SimpleWorkflow.h"
#include "engine/SafeText.h"
#include "ui/TrackIcons.h" // (issue #443)
#include "ui/DemoMode.h"

#include <algorithm>

#include "core/FirstSongTour.h"
#include "core/ClipOps.h"
#include "core/KeyFollow.h"
#include "core/LoopAnalysis.h"
#include "core/LoopStarter.h"
#include "core/MidiImport.h"
#include "core/SimplePads.h"
#include "engine/AudioEngine.h"
#include "engine/MidiFileIo.h"
#include "ui/FileChoosers.h"
#include "ui/DialogFrame.h"
#include "ui/FinishDock.h"
#include "ui/SimpleTuner.h"
#include "ui/FirstSongTour.h"
#include "ui/HintBar.h" // (round 190yv: postNotice)
#include "ui/I18n.h"
#include "ui/LoopStarterWindow.h"
#include "ui/QuickPick.h"
#include "ui/SimpleDock.h"
#include "ui/StartFromPanel.h"
#include "ui/SimpleLook.h"
#include "ui/Theme.h"
#include "ui/SmartJob.h" // round 190wr

namespace lynx
{
namespace
{
using simpletracks::Kind;

// --- the tiles' pictures: LYNX's own simple line drawings in a 1×1 box ------------------------------------------------
enum class Glyph { voice, instrument, drums, sampler, guitar, import, loops };

juce::Path glyphPath (Glyph glyph)
{
    juce::Path p;
    switch (glyph)
    {
        case Glyph::voice: // a microphone on its stand
            p.addRoundedRectangle (0.36f, 0.08f, 0.28f, 0.48f, 0.14f);
            p.startNewSubPath (0.24f, 0.44f);
            p.cubicTo (0.24f, 0.78f, 0.76f, 0.78f, 0.76f, 0.44f);
            p.startNewSubPath (0.5f, 0.72f);
            p.lineTo (0.5f, 0.9f);
            p.startNewSubPath (0.34f, 0.9f);
            p.lineTo (0.66f, 0.9f);
            break;
        case Glyph::instrument: // three octave keys
            p.addRectangle (0.1f, 0.22f, 0.8f, 0.56f);
            for (float x : { 0.3f, 0.5f, 0.7f })
            {
                p.startNewSubPath (x, 0.22f);
                p.lineTo (x, 0.78f);
            }
            for (float x : { 0.25f, 0.45f, 0.65f })
                p.addRectangle (x, 0.22f, 0.1f, 0.3f);
            break;
        case Glyph::drums: // a drum with two sticks
            p.addEllipse (0.16f, 0.4f, 0.68f, 0.2f);
            p.startNewSubPath (0.16f, 0.5f);
            p.lineTo (0.16f, 0.78f);
            p.quadraticTo (0.5f, 0.94f, 0.84f, 0.78f);
            p.lineTo (0.84f, 0.5f);
            p.startNewSubPath (0.28f, 0.1f);
            p.lineTo (0.46f, 0.42f);
            p.startNewSubPath (0.72f, 0.1f);
            p.lineTo (0.54f, 0.42f);
            break;
        case Glyph::sampler: // a waveform over a key
        {
            const float h[] { 0.1f, 0.24f, 0.4f, 0.18f, 0.32f, 0.12f, 0.06f };
            for (int i = 0; i < 7; ++i)
            {
                const auto x = 0.14f + 0.12f * (float) i;
                p.startNewSubPath (x, 0.42f - h[i]);
                p.lineTo (x, 0.42f + h[i]);
            }
            p.addRectangle (0.14f, 0.7f, 0.72f, 0.16f);
            break;
        }
        case Glyph::guitar: // issue #443 (round 190xm): one guitar outline (two bouts and a waist), sound hole, bridge, neck
        {                   // and head, drawn upright and turned 45 degrees (the Rename menu's Acoustic guitar, as one shape)
            const auto pi = juce::MathConstants<float>::pi;
            // bouts: the lower (0, 0.17) r 0.2 and the upper (0, -0.12) r 0.15 meet at (+-0.0964, -0.0052)
            const auto lowerFrom = std::atan2 (0.0964f, 0.1752f), upperFrom = 2.0f * pi - (pi - std::atan2 (0.0964f, 0.1148f));
            juce::Path g;
            g.addCentredArc (0.0f, 0.17f, 0.2f, 0.2f, 0.0f, lowerFrom, 2.0f * pi - lowerFrom, true);
            g.addCentredArc (0.0f, -0.12f, 0.15f, 0.15f, 0.0f, upperFrom, 4.0f * pi - upperFrom, false); // (over the top)
            g.closeSubPath();
            g.addEllipse (-0.055f, 0.02f, 0.11f, 0.11f); // the sound hole
            g.startNewSubPath (-0.07f, 0.25f);           // the bridge
            g.lineTo (0.07f, 0.25f);
            g.startNewSubPath (0.0f, -0.27f);            // the neck
            g.lineTo (0.0f, -0.6f);
            g.startNewSubPath (-0.05f, -0.66f);          // the head
            g.lineTo (0.05f, -0.56f);
            g.applyTransform (juce::AffineTransform::rotation (pi / 4.0f));
            g.applyTransform (g.getTransformToScaleToFit (0.1f, 0.06f, 0.8f, 0.88f, true));
            p = g;
            break;
        }
        case Glyph::import: // an arrow into a tray
            p.startNewSubPath (0.5f, 0.1f);
            p.lineTo (0.5f, 0.6f);
            p.startNewSubPath (0.32f, 0.44f);
            p.lineTo (0.5f, 0.62f);
            p.lineTo (0.68f, 0.44f);
            p.startNewSubPath (0.14f, 0.62f);
            p.lineTo (0.14f, 0.86f);
            p.lineTo (0.86f, 0.86f);
            p.lineTo (0.86f, 0.62f);
            break;
        case Glyph::loops: // issue #443 (round 190xm): a circular arrow whose head sits at the arc's end and points the way
        {                  // the arc runs (it pointed back into the arc)
            const auto from = 0.75f, to = 5.75f, r = 0.32f;
            p.addCentredArc (0.5f, 0.5f, r, r, 0.0f, from, to, true);
            const juce::Point<float> tip { 0.5f + r * std::sin (to), 0.5f - r * std::cos (to) };
            const juce::Point<float> along { std::cos (to), std::sin (to) }, across { -along.y, along.x };
            const auto back = tip - along * 0.13f;
            p.startNewSubPath (back + across * 0.11f);
            p.lineTo (tip + along * 0.02f);
            p.lineTo (back - across * 0.11f);
            break;
        }
    }
    return p;
}

// Round 190jc (design190ia SG-14, BandLab's New Track: 64 px squares in saturated colours, white glyphs): the square filled
// with the kind's own colour at full strength (the colour its track then takes), the glyph white where it reads at 3:1,
// else near-black
void drawGlyph (juce::Graphics& g, Glyph glyph, juce::Rectangle<float> box, juce::Colour tint)
{
    g.setColour (tint);
    g.fillRoundedRectangle (box, box.getWidth() * 0.19f);
    const auto inner = box.reduced (box.getWidth() * 0.22f);
    const auto white = ui::simplelook::contrast (juce::Colours::white, tint) >= 3.0f;
    const auto ink = white ? juce::Colours::white : juce::Colour (0xff0e0f12);
    // issue #443 (round 190xm, the reporter's suggestion): Guitar / bass and Loops draw the track icons of the same name
    // (Rename track's "Acoustic guitar" and "Loop"), so the two pictures match the ones the new track then shows.
    // Issue #443 follow-up (round 191m, stabbing-emoji: "a disproportionately thinner stroke"): drawn with the tiles' own
    // line, not the small icon family's (1.6 px at most: 2.3 px on a 64 px tile for Voice / audio, Instrument, Sampler)
    const auto stroke = juce::jmax (1.6f, box.getWidth() / 28.0f);
    if (glyph == Glyph::guitar || glyph == Glyph::loops)
    {
        ui::drawTrackIcon (g, glyph == Glyph::guitar ? trackicons::Icon::acousticGuitar : trackicons::Icon::loop, box.reduced (box.getWidth() * 0.16f), ink, stroke);
        return;
    }
    auto path = glyphPath (glyph);
    path.applyTransform (juce::AffineTransform::scale (inner.getWidth(), inner.getHeight()).translated (inner.getX(), inner.getY()));
    g.setColour (ink);
    g.strokePath (path, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// A tile: picture, name, one line of help. Clicking anywhere on it runs `onClick`.
class Tile final : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    Tile (Glyph g, juce::Colour c, juce::String n, juce::String h) : glyph (g), tint (c), name (std::move (n)), help (std::move (h))
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle (name);
        setDescription (help);
        setTooltip (help);
    }

    std::function<void()> onClick;
    // the part of the tile on the right that holds other controls (the Guitar | Bass switch): the text stops before it
    int rightReserve = 0;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto hover = isMouseOver (true), down = isMouseButtonDown();
        g.setColour (down ? theme::colour::bg5 : hover ? theme::colour::bg4 : theme::colour::bg3);
        g.fillRoundedRectangle (r, theme::radius::lg);
        g.setColour (hasKeyboardFocus (false) ? theme::colour::accent : hover ? theme::colour::borderStrong : theme::colour::border);
        g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.0f);
        const auto side = juce::jmin (64.0f, r.getHeight() - 12.0f);
        drawGlyph (g, glyph, { r.getX() + 8.0f, r.getCentreY() - side / 2.0f, side, side }, tint);
        // round 190jp (190jc follow-up: the Instrument help was cut beside "More..."): the help in as many lines as the
        // tile has room for, in body text when it fits there, else a step smaller; the block centred
        auto text = getLocalBounds().withTrimmedLeft ((int) side + 22).withTrimmedRight (8 + rightReserve).reduced (0, 6);
        const auto room = text.getHeight() - 20;
        auto helpFont = theme::font (theme::type::body);
        auto lines = linesFor (helpFont, text.getWidth());
        if ((float) lines * helpFont.getHeight() > (float) room)
        {
            helpFont = theme::font (theme::type::small);
            lines = linesFor (helpFont, text.getWidth());
        }
        lines = juce::jlimit (1, juce::jmax (1, (int) ((float) room / helpFont.getHeight())), lines);
        text = text.withSizeKeepingCentre (text.getWidth(), juce::jmin (text.getHeight(), 20 + (int) std::ceil ((float) lines * helpFont.getHeight())));
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::title, true));
        g.drawFittedText (name, text.removeFromTop (20), juce::Justification::centredLeft, 1, 1.0f);
        g.setColour (theme::colour::textSecondary);
        g.setFont (helpFont);
        g.drawFittedText (help, text, juce::Justification::topLeft, lines, 1.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        repaint();
        if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()) && onClick)
            onClick();
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        if ((key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey) && onClick)
        {
            onClick();
            return true;
        }
        return false;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    // the width a button with `text` needs on the tile's right (its text and the button's own margins)
    static int reserveFor (const juce::Button& b)
    {
        return juce::jlimit (72, 150, (int) std::ceil (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), b.getButtonText())) + 40);
    }

private:
    int linesFor (const juce::Font& f, int width) const
    {
        juce::AttributedString s;
        s.append (help, f);
        s.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout l;
        l.createLayout (s, (float) juce::jmax (1, width));
        return juce::jmax (1, l.getNumLines());
    }

    Glyph glyph;
    juce::Colour tint;
    juce::String name, help;
};

juce::Colour kindColour (Kind kind) { return juce::Colour (simpletracks::defaultColour (kind)); }

// Round 190jp (owner follow-up to 190jc's SG-14): the New-track chooser's squares nearer BandLab's saturated ones (its
// voice #f12c18 is s 0.90 v 0.95; LYNX's track colours are muted, s 0.43-0.71): the kind's hue, saturation and brightness
// raised most of the way. Only the chooser's pictures: the tracks keep LYNX's own colours.
juce::Colour chooserColour (Kind kind)
{
    const auto c = kindColour (kind);
    const auto s = c.getSaturation(), v = c.getBrightness();
    return juce::Colour::fromHSV (c.getHue(), s + (0.92f - s) * 0.7f, v + (0.95f - v) * 0.6f, 1.0f);
}

// The name a new track of `kind` takes, in the UI's language
std::string trackNameFor (Kind kind)
{
    switch (kind)
    {
        case Kind::voice: return tr ("Voice").toStdString();
        case Kind::instrument: return tr ("Instrument").toStdString();
        case Kind::drums: return tr ("Drums").toStdString();
        case Kind::sampler:
        case Kind::pads: return tr ("Sampler").toStdString();
        case Kind::guitar: return tr ("Guitar").toStdString();
        case Kind::bass: return trc ("@instrument: Bass").toStdString();
        case Kind::audio: break;
    }
    return tr ("Audio").toStdString();
}
} // namespace

// --- the chooser: the tiles, then (after Drums) the starter beats -----------------------------------------------------
class SimpleWorkflow::Chooser final : public juce::Component
{
public:
    explicit Chooser (SimpleWorkflow& w)
        : owner (w),
          voice (Glyph::voice, chooserColour (Kind::voice), tr ("Voice / audio"), tr ("Record your voice or any sound from a microphone.")),
          instrument (Glyph::instrument, chooserColour (Kind::instrument), tr ("Instrument"), tr ("Play a sound with the computer keys, the mouse or a MIDI keyboard.")),
          drums (Glyph::drums, chooserColour (Kind::drums), tr ("Drums"), tr ("Make a beat on a step grid, or start from a starter beat.")),
          sampler (Glyph::sampler, chooserColour (Kind::sampler), tr ("Sampler"), tr ("16 pads: put a sound on each and play them with the keys.")),
          guitar (Glyph::guitar, chooserColour (Kind::guitar), tr ("Guitar / bass"), tr ("Plug in a guitar or a bass and play it through the track's effects.")),
          import (Glyph::import, theme::colour::bg6, tr ("Import"), tr ("Bring in audio or MIDI files: one track each.")),
          loops (Glyph::loops, theme::colour::bg6, tr ("Loops"), tr ("Browse loops and drag them onto the timeline."))
    {
        setWantsKeyboardFocus (true);
        getProperties().set ("lynxKeepsKeys", true); // (round 190fc: its tiles' keys while it is up)
        title.setText (tr ("New track"), juce::dontSendNotification);
        ui::dialog::styleTitle (title); // (round 190jp: the one dialog title, design190ia SG-20)
        footer.setText (tr ("Each track gets its own instrument, effects and volume."), juce::dontSendNotification); // (round 190zp-B: no FL words)
        footer.setFont (theme::font (theme::type::small));
        footer.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        footer.setJustificationType (juce::Justification::centred);
        close.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
        close.setTooltip (tr ("Close"));
        close.onClick = [this] { owner.closeByHand(); };
        // round 190ch: a new project from LYNX's demo song or a template, with a preview
        startFrom.setButtonText (tr ("Start from a demo song or a template..."));
        startFrom.onClick = [this] { owner.showStartFrom(); };
        // round 190dv: the first-song tour (continues a paused one)
        tourButton.setButtonText (tr ("First-song tour"));
        tourButton.setTooltip (tr ("A short guided tour that makes a first song with you"));
        tourButton.onClick = [this] { owner.startOrContinueTour(); };
        // round 190dv: what the tour's ring finds (ui/FirstSongTour.h)
        voice.setComponentID ("simple.tile.voice");
        instrument.setComponentID ("simple.tile.instrument");
        drums.setComponentID ("simple.tile.drums");
        loops.setComponentID ("simple.tile.loops");

        voice.onClick = [this] { owner.addAudio (Kind::voice); };
        // one click gives a sound to play at once (LYNX's own synth); "More..." lists every instrument, plugin and Soundfont
        instrument.onClick = [this] { owner.addDefaultInstrument(); };
        moreInstruments.setButtonText (tr ("More..."));
        moreInstruments.onClick = [this] { owner.chooseInstrument (moreInstruments); };
        instrument.addAndMakeVisible (moreInstruments);
        drums.onClick = [this] { showStarterPage(); };
        // round 190fo: the Sampler track is 16 pads (the original's multipad sampler); one sample over the keys stays
        // one click away
        sampler.onClick = [this] { owner.addPads(); };
        sampler.setComponentID ("simple.tile.sampler");
        samplerKeys.setButtonText (tr ("On keys..."));
        samplerKeys.setTooltip (tr ("One sound played over the whole keyboard, at every pitch"));
        samplerKeys.onClick = [this] { owner.chooseSample(); };
        sampler.addAndMakeVisible (samplerKeys);
        guitar.onClick = [this] { owner.addAudio (bassButton.getToggleState() ? Kind::bass : Kind::guitar); };
        import.onClick = [this] { owner.importFiles(); };
        // round 190fo: a whole folder of stems and MIDI files (another app's "download stems", LYNX's own export)
        importFolder.setButtonText (tr ("Folder..."));
        importFolder.setTooltip (tr ("A folder of stems and MIDI files: one track each, all from the start"));
        importFolder.onClick = [this] { owner.importFolder(); };
        import.addAndMakeVisible (importFolder);
        loops.onClick = [this] {
            if (owner.host.showLoops)
                owner.host.showLoops();
        };
        guitarButton.setButtonText (tr ("Guitar"));
        bassButton.setButtonText (trc ("@instrument: Bass"));
        // (#513, round 190yv: room for both buttons at their text width and the gap between them)
        guitar.rightReserve = juce::jmax (168, 16 + 2 * (juce::jmax (Tile::reserveFor (guitarButton), Tile::reserveFor (bassButton)) - 16) + buttonGap);
        for (auto* b : { &guitarButton, &bassButton })
        {
            // (round 190jc, SG-14: a secondary choice, not the accent: the chosen one lifted in bg6)
            b->setColour (juce::TextButton::buttonOnColourId, theme::colour::bg6);
            b->setColour (juce::TextButton::textColourOnId, theme::colour::textPrimary);
            b->setClickingTogglesState (true);
            b->setRadioGroupId (1184);
            guitar.addAndMakeVisible (*b);
        }
        guitarButton.setToggleState (true, juce::dontSendNotification);
        // (round 190jp: each side button's room from its own text, so the help beside it keeps what it can)
        instrument.rightReserve = Tile::reserveFor (moreInstruments);
        sampler.rightReserve = Tile::reserveFor (samplerKeys);
        import.rightReserve = Tile::reserveFor (importFolder);

        for (auto* c : std::initializer_list<juce::Component*> { &title, &close, &voice, &instrument, &drums, &sampler, &guitar, &import, &loops, &footer, &startFrom, &tourButton })
            addAndMakeVisible (*c);

        // the starter-beat page
        starterTitle.setText (tr ("Starter beat"), juce::dontSendNotification);
        ui::dialog::styleTitle (starterTitle);
        back.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9 ") + tr ("Back"));
        back.onClick = [this] { showTilesPage(); };
        useTempo.setButtonText (tr ("Use the suggested tempo"));
        useTempo.setToggleState (true, juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &starterTitle, &back, &useTempo })
            addChildComponent (*c);
    }

    void showStarterPage()
    {
        if (genreButtons.empty())
        {
            // Empty, then Loop Starter's genres (FL's when installed, else LYNX's own) with their suggested tempo
            genreIds.push_back ({});
            genreButtons.push_back (std::make_unique<StarterRow> (tr ("Empty grid"), juce::String()));
            if (const auto* config = loopstarterui::sources().config)
                for (const auto* genre : config->listed())
                {
                    genreIds.push_back (genre->id);
                    genreButtons.push_back (std::make_unique<StarterRow> (lynx::utf8text::toJuce (genre->label),
                                                                          tr ("{0} BPM", { juce::String (loopstarter::suggestedTempo (*genre)) })));
                }
            // one click on a starter adds it (round 190t): nothing to pick first, nothing to confirm
            for (std::size_t i = 0; i < genreButtons.size(); ++i)
            {
                genreButtons[i]->onClick = [this, i] { owner.addDrums (genreIds[i], i != 0, useTempo.getToggleState()); };
                if (i == 1)
                    genreButtons[i]->setComponentID ("simple.starters"); // (the tour's ring: the first starter beat)
                addChildComponent (*genreButtons[i]);
            }
        }
        // round 190jc (owner decision, design190ia SG-15, BandLab's "recommended tempo included"): the starter's suggested
        // tempo is used by default, in a new or a busy project alike (one click on the switch keeps the project's)
        useTempo.setToggleState (true, juce::dontSendNotification);
        starterPage = true;
        updatePage();
    }

    void showTilesPage()
    {
        starterPage = false;
        updatePage();
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintDim (g, getLocalBounds()); // the timeline stays faintly visible behind
        ui::dialog::paintFrame (g, card().toFloat(), ui::dialog::Kind::overlay); // (round 190jp: the one dialog frame)
    }

    void resized() override
    {
        auto top = ui::dialog::titleRow (card()).reduced (10, 0);
        close.setBounds (top.removeFromRight (28).withSizeKeepingCentre (28, 28));
        back.setBounds (top.removeFromLeft (90).withSizeKeepingCentre (90, 28));
        title.setBounds (ui::dialog::titleRow (card()).reduced (100, 0)); // (centred on the card: Back and the X stay clear)
        starterTitle.setBounds (title.getBounds());
        auto c = ui::dialog::bodyOf (card()).reduced (20, 14);
        footer.setBounds (c.removeFromBottom (20));
        c.removeFromBottom (6);
        if (startFrom.isVisible() || tourButton.isVisible()) // (round 190qu: not once the project has tracks)
        {
            // "Start from..." and the tour's button side by side
            auto row = c.removeFromBottom (28);
            const auto both = juce::jmin (340 + 8 + 170, row.getWidth());
            row = row.withSizeKeepingCentre (both, 28);
            tourButton.setBounds (row.removeFromRight (both * 170 / 518));
            row.removeFromRight (buttonGap);
            startFrom.setBounds (row);
        }
        c.removeFromBottom (8);

        // tiles: two columns, then Guitar / bass across, then Import and Loops
        const auto gap = 10;
        const auto rowH = juce::jlimit (50, 84, (c.getHeight() - 3 * gap) / 4); // (four rows: two pairs, Guitar / bass, a pair)
        auto tiles = c;
        auto row = [&] { auto r = tiles.removeFromTop (rowH); tiles.removeFromTop (gap); return r; };
        auto pair = [&] (juce::Component& a, juce::Component& b) {
            auto r = row();
            a.setBounds (r.removeFromLeft ((r.getWidth() - gap) / 2));
            r.removeFromLeft (gap);
            b.setBounds (r);
        };
        pair (voice, instrument);
        moreInstruments.setBounds (instrument.getLocalBounds().removeFromRight (instrument.rightReserve).reduced (8, 0).withSizeKeepingCentre (instrument.rightReserve - 16, 28));
        pair (drums, sampler);
        samplerKeys.setBounds (sampler.getLocalBounds().removeFromRight (sampler.rightReserve).reduced (8, 0).withSizeKeepingCentre (sampler.rightReserve - 16, 28));
        auto g = row();
        guitar.setBounds (g);
        pair (import, loops);
        importFolder.setBounds (import.getLocalBounds().removeFromRight (import.rightReserve).reduced (8, 0).withSizeKeepingCentre (import.rightReserve - 16, 28));
        auto sw = guitar.getLocalBounds().removeFromRight (guitar.rightReserve).reduced (8, 0).withSizeKeepingCentre (guitar.rightReserve - 16, 28);
        // (#513, round 190yv: the Guitar | Bass pair keeps the gap of the chooser's other button rows; they touched)
        guitarButton.setBounds (sw.removeFromLeft ((sw.getWidth() - buttonGap) / 2));
        sw.removeFromLeft (buttonGap);
        bassButton.setBounds (sw);

        // the starter-beat page: the tempo switch, then the starters in three columns (a click adds one)
        auto s = ui::dialog::bodyOf (card()).reduced (20, 14);
        useTempo.setBounds (s.removeFromTop (28));
        s.removeFromTop (10);
        const auto columns = 3, buttonH = starterRowHeight;
        const auto w = (s.getWidth() - (columns - 1) * gap) / columns;
        for (int i = 0; i < (int) genreButtons.size(); ++i)
            genreButtons[(std::size_t) i]->setBounds (s.getX() + (i % columns) * (w + gap), s.getY() + (i / columns) * (buttonH + 8), w, buttonH);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            if (starterPage)
                showTilesPage();
            else
                owner.closeByHand();
            return true;
        }
        return false;
    }

    // clicks on the dimmed area outside the card close the chooser
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && ! card().contains (e.getPosition()))
            owner.closeByHand();
    }

private:
    juce::Rectangle<int> card() const
    {
        // round 190jc: the tiles page's four rows up to 84 px (64 px icons); the starter page as tall as its rows
        const auto starterRows = ((int) genreButtons.size() + 2) / 3;
        const auto wanted = starterPage ? 14 + 50 + 28 + 10 + starterRows * (starterRowHeight + 8) + 14 : 520;
        const auto w = juce::jmin (680, getWidth() - 24), h = juce::jmin (wanted, getHeight() - 24);
        return getLocalBounds().withSizeKeepingCentre (juce::jmax (320, w), juce::jmax (300, h));
    }

    void updatePage()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &title, &voice, &instrument, &drums, &sampler, &guitar, &import, &loops, &footer, &startFrom, &tourButton })
            c->setVisible (! starterPage);
        tourButton.setButtonText (owner.tourCanContinue() ? tr ("Continue the tour") : tr ("First-song tour"));
        tourButton.setVisible (! starterPage && ! owner.tourRunning()); // (not while its card is up)
        // round 190qu (Discord 11-24, sidthenugget): "Start from a demo song or a template..." and the tour start a song;
        // once the project has a track the chooser only adds tracks (a running tour still shows its card)
        if (simpletracks::anyTrack (owner.engine.getSong()) && ! owner.tourRunning() && ! owner.tourCanContinue())
        {
            startFrom.setVisible (false);
            tourButton.setVisible (false);
        }
        for (auto* c : std::initializer_list<juce::Component*> { &starterTitle, &back, &useTempo })
            c->setVisible (starterPage);
        for (auto& b : genreButtons)
            b->setVisible (starterPage);
        resized();
        repaint();
    }

    SimpleWorkflow& owner;
    juce::Label title, footer, starterTitle;
    juce::TextButton close, back, guitarButton, bassButton, moreInstruments, samplerKeys, importFolder, startFrom, tourButton;
    static constexpr int buttonGap = 8; // (between the buttons of a row: Start from | tour, Guitar | Bass)
    juce::ToggleButton useTempo;
    Tile voice, instrument, drums, sampler, guitar, import, loops;
    // A starter beat (round 190jc, SG-15, BandLab's Beat Starters): the genre on the first line, its tempo on the second,
    // a drum glyph in the Drums colour
    class StarterRow final : public juce::Button
    {
    public:
        StarterRow (const juce::String& n, const juce::String& t) : juce::Button (n), tempo (t) { setTitle (n); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (down ? theme::colour::bg5 : over ? theme::colour::bg4 : theme::colour::bg3);
            g.fillRoundedRectangle (r, theme::radius::lg);
            g.setColour (hasKeyboardFocus (false) ? theme::colour::accent : over ? theme::colour::borderStrong : theme::colour::border);
            g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.0f);
            auto text = getLocalBounds().reduced (10, 6);
            auto icon = glyphPath (Glyph::drums);
            const auto box = text.removeFromLeft (18).toFloat().withSizeKeepingCentre (18.0f, 18.0f);
            icon.applyTransform (juce::AffineTransform::scale (box.getWidth(), box.getHeight()).translated (box.getX(), box.getY()));
            g.setColour (chooserColour (Kind::drums));
            g.strokePath (icon, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            text.removeFromLeft (10);
            g.setColour (theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::body, true));
            if (tempo.isEmpty())
            {
                g.drawFittedText (getName(), text, juce::Justification::centredLeft, 1, 1.0f);
                return;
            }
            g.drawFittedText (getName(), text.removeFromTop (text.getHeight() / 2 + 1), juce::Justification::bottomLeft, 1, 1.0f);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (tempo, text, juce::Justification::topLeft, 1, 1.0f);
        }

    private:
        juce::String tempo;
    };
    static constexpr int starterRowHeight = 48;
    std::vector<std::unique_ptr<StarterRow>> genreButtons;
    std::vector<std::string> genreIds;
    bool starterPage = false;

    friend class SimpleWorkflow;
};

// --- the workflow ------------------------------------------------------------------------------------------------------
// the Playlist title bar's tools: Automation, Lyrics, Sections and Loops side by side. Round 190iv: Finish and the save status
// moved to the Simple top bar (design190ia SG-A: BandLab's "Last saved" and its Mastering / Publish at the top right; the main
// window places SimpleWorkflow::finishComponent() there and draws the status as a pill). Issue #455 (round 190wc): "+ Add
// track" left the title bar: the Playlist's round + at the top of its track headers (where the other layouts have their +)
// and the round + under the last track open the New-track chooser.
class SimpleTitleTools final : public juce::Component
{
public:
    SimpleTitleTools (juce::Component& c, juce::Component& d, juce::Component& e, juce::Component& f)
        : lyrics (c), automation (d), loops (e), sections (f)
    {
        addAndMakeVisible (automation);
        addAndMakeVisible (lyrics);
        addAndMakeVisible (sections);
        addAndMakeVisible (loops);
    }
    static constexpr int automationWidth = 96, sectionsWidth = 86;
    // (round 190jr: + Automation; round 190lx: + Loops; round 190ol: + Sections)
    // round 190wt (audit W3: ru "Автоматизац...", es "Automatizaci..."): each button is as wide as its text needs, at least
    // the width it had
    int widthOf (juce::Component& c, int least) const
    {
        if (auto* b = dynamic_cast<juce::TextButton*> (&c))
            return juce::jlimit (least, least + 64, b->getBestWidthForHeight (getHeight() > 0 ? getHeight() : 26));
        return least;
    }
    int wantedWidth() const
    {
        // (round 190wc #455: no "+ Add track" here any more)
        return widthOf (automation, automationWidth) + 6 + widthOf (lyrics, 80) + 6 + widthOf (sections, sectionsWidth) + 6 + widthOf (loops, 80) + 10;
    }
    void resized() override
    {
        // issue #461 (round 190xm): as tall as the Playlist bar's Arrangement box and level with it (they filled the bar
        // from its top). Round 191m (stabbing-emoji: "Loops" 2 px shorter than "Arrangement 1", the bottom edges apart):
        // the box's own place, 3 px down and toolbarHeight − 6 = 26 px tall (PlaylistComponent::resized; this row and the
        // Playlist both start 1 px below the panel's top), not 24 px centred
        constexpr int boxTop = 3, boxHeight = 26;
        auto r = getHeight() >= boxTop + boxHeight ? getLocalBounds().withTrimmedTop (boxTop).withHeight (boxHeight)
                                                   : getLocalBounds().withSizeKeepingCentre (getWidth(), juce::jmin (getHeight(), boxHeight));
        automation.setBounds (r.removeFromLeft (widthOf (automation, automationWidth)));
        r.removeFromLeft (6);
        lyrics.setBounds (r.removeFromLeft (widthOf (lyrics, 80)));
        r.removeFromLeft (6);
        sections.setBounds (r.removeFromLeft (widthOf (sections, sectionsWidth))); // (round 190ol: GarageBand's Arrangement track, research190oe P1)
        r.removeFromLeft (6);
        loops.setBounds (r.removeFromLeft (widthOf (loops, 80))); // (round 190lx, DS-42: BandLab's Sounds button beside Lyrics / Notes)
    }

private:
    juce::Component& lyrics;
    juce::Component& automation;
    juce::Component& loops;
    juce::Component& sections;
};

SimpleWorkflow::SimpleWorkflow (AudioEngine& e, Host h) : engine (e), host (std::move (h))
{
    instances.fetch_add (1, std::memory_order_relaxed);
    alive.fetch_add (1, std::memory_order_relaxed);
    auto finish = std::make_unique<juce::TextButton> (tr ("Finish"));
    finish->setComponentID ("simple.finish");
    finish->setTooltip (tr ("Master looks: give the whole song a finished sound"));
    finish->setClickingTogglesState (false);
    finish->onClick = [this] {
        if (isFinishShowing())
            hideFinish();
        else
            showFinish();
    };
    finishButton = std::move (finish);
    // round 190ke: the top bar's tuner (GarageBand's Tuner button)
    tunerButton = simpletunerui::makeButton();
    tunerButton->onClick = [this] { toggleTuner(); };
    // round 190ch: the project's Lyrics / Notes panel, docked beside the timeline
    auto lyrics = std::make_unique<juce::TextButton> (tr ("Lyrics"));
    lyrics->setTooltip (tr ("Lyrics of this project") + "\n" + tr ("The same text as Notes › Project and Project info › Comments.")); // (round 190tj)
    lyrics->setComponentID ("simple.lyrics");
    lyrics->onClick = [this] {
        if (host.toggleLyrics)
            host.toggleLyrics();
    };
    lyricsButton = std::move (lyrics);
    // round 190lx (DS-42): the Loops dock on the right of the timeline (BandLab's "BandLab Sounds" button)
    auto loops = std::make_unique<juce::TextButton> (tr ("Loops"));
    loops->setTooltip (tr ("Loops: browse loops and drag them onto the timeline"));
    loops->setComponentID ("simple.loops");
    loops->onClick = [this] {
        if (host.toggleLoops)
            host.toggleLoops();
    };
    loopsButton = std::move (loops);
    // round 190jr (BUILD-LIST 13, BandLab's switch beside Add Track): each Simple track's row shows a parameter's line
    auto automation = std::make_unique<juce::TextButton> (tr ("Automation"));
    automation->setComponentID ("simple.automation");
    automation->setTooltip (tr ("Automation: draw volume, pan or an effect's changes over time on each track"));
    automation->setClickingTogglesState (true);
    automation->setColour (juce::TextButton::buttonOnColourId, theme::colour::accent);
    automation->onClick = [this, b = automation.get()] {
        if (host.setAutomation)
            host.setAutomation (b->getToggleState());
    };
    automationButton = std::move (automation);
    // round 190ol (research190oe P1, owner decision O-1): the Sections lane — the first press adds the first section (the
    // lane appears with it), later presses hide and show the lane
    auto sectionsTool = std::make_unique<juce::TextButton> (tr ("Sections"));
    sectionsTool->setComponentID ("simple.sections");
    sectionsTool->setTooltip (tr ("Sections: name the parts of the song (Intro, Verse, Chorus...) and move or copy each with everything under it"));
    sectionsTool->onClick = [this] {
        if (host.toggleSections)
            host.toggleSections();
    };
    sectionsButton = std::move (sectionsTool);
    titleTools = std::make_unique<SimpleTitleTools> (*lyricsButton, *automationButton, *loopsButton, *sectionsButton);

    // round 190dv: the Welcome screen and the first-song tour
    FirstSongTour::Host t;
    t.window = host.window;
    t.setOverlay = host.setOverlay;
    t.doStep = [this] (int step) { doTourStep (step); };
    t.showLoops = [this] {
        if (host.showLoops)
            host.showLoops();
    };
    t.openDemos = [this] { showStartFrom(); };
    t.startEmpty = [this] { showChooser(); };
    t.tourStarting = [this] {
        if (simpletracks::isEmptySong (engine.getSong()) && ! isChooserShowing())
            showChooser(); // (the first step's control: the Drums tile)
    };
    t.saveSong = [this] {
        if (host.exportQuick) // (round 190xt: as the Finish dock's WAV row, no settings window)
            host.exportQuick (0);
        else if (host.exportAudio)
            host.exportAudio (0);
    };
    t.songIsEmpty = [this] { return simpletracks::isEmptySong (engine.getSong()); };
    t.newProjectFirst = host.newProjectForTour;
    tour = std::make_unique<FirstSongTour> (engine, std::move (t), host.offerWelcome);
}

// --- the tuner (round 190ke) --------------------------------------------------------------------------------------------
void SimpleWorkflow::toggleTuner()
{
    if (tunerBox != nullptr)
    {
        if (auto* box = dynamic_cast<juce::CallOutBox*> (tunerBox.getComponent()))
            box->dismiss();
        tunerBox = nullptr;
        simpletunerui::setOpen (*tunerButton, false);
        return;
    }
    auto* parent = tunerButton->getParentComponent();
    if (parent == nullptr || ! tunerButton->isShowing())
        return;
    auto panel = simpletunerui::makePanel (engine, [this] { return host.selectedTrack ? host.selectedTrack() : -1; });
    auto& box = juce::CallOutBox::launchAsynchronously (std::move (panel), tunerButton->getScreenBounds(), nullptr);
    tunerBox = &box;
    simpletunerui::setOpen (*tunerButton, true);
    // the call-out closes itself on a click outside: the button follows when it goes
    struct Watch final : juce::ComponentListener
    {
        juce::Component::SafePointer<juce::Component> button;
        juce::Component::SafePointer<juce::Component>* holder = nullptr;
        void componentBeingDeleted (juce::Component& c) override
        {
            c.removeComponentListener (this);
            // (the button lives as long as the workflow: without it, `holder` is gone too)
            if (button != nullptr && holder != nullptr && holder->getComponent() == &c)
                *holder = nullptr;
            if (auto* b = dynamic_cast<juce::Button*> (button.getComponent()))
                simpletunerui::setOpen (*b, false);
            delete this;
        }
    };
    auto* watch = new Watch();
    watch->button = tunerButton.get();
    watch->holder = &tunerBox;
    box.addComponentListener (watch);
}

// --- "Start from" (round 190ch) -----------------------------------------------------------------------------------------
void SimpleWorkflow::showStartFrom()
{
    if (startFrom == nullptr)
    {
        StartFromPanel::Hooks hooks;
        hooks.open = [this] (Song song) {
            hideStartFrom();
            if (host.startFrom)
                host.startFrom (std::move (song));
        };
        hooks.close = [this] {
            hideStartFrom();
            if (simpletracks::isEmptySong (engine.getSong()) && engine.getSong().projectId != dismissedFor)
                showChooser(); // (back to where it was opened from)
        };
        startFrom = std::make_unique<StartFromPanel> (engine, std::move (hooks));
    }
    if (host.setOverlay)
        host.setOverlay (startFrom.get());
    if (startFrom->isShowing())
        startFrom->grabKeyboardFocus();
}

void SimpleWorkflow::hideStartFrom()
{
    if (! isStartFromShowing())
        return;
    static_cast<StartFromPanel&> (*startFrom).stopPreview();
    if (host.setOverlay)
        host.setOverlay (nullptr);
}

bool SimpleWorkflow::isStartFromShowing() const noexcept { return startFrom != nullptr && startFrom->getParentComponent() != nullptr; }

juce::Component* SimpleWorkflow::startFromForSnapshot()
{
    showStartFrom();
    return startFrom.get();
}

void SimpleWorkflow::showFinish()
{
    if (finishDock == nullptr)
        finishDock = std::make_unique<FinishDock> (engine, [this] { hideFinish(); }, FinishDock::Saving { host.exportAudio, host.exportOtherApps, host.showReferenceMatch, host.exportQuick, host.showMaster, host.showReferenceMatchWith });
    static_cast<FinishDock&> (*finishDock).refresh();
    if (host.setSideDock)
        host.setSideDock (finishDock.get(), FinishDock::width);
    if (auto* b = dynamic_cast<juce::Button*> (finishButton.get()))
        b->setToggleState (true, juce::dontSendNotification);
}

void SimpleWorkflow::hideFinish()
{
    if (isFinishShowing() && host.setSideDock)
        host.setSideDock (nullptr, 0);
    if (auto* b = dynamic_cast<juce::Button*> (finishButton.get()))
        b->setToggleState (false, juce::dontSendNotification);
}

bool SimpleWorkflow::isFinishShowing() const noexcept { return finishDock != nullptr && finishDock->getParentComponent() != nullptr; }

SimpleWorkflow::~SimpleWorkflow()
{
    if (active)
        left();
    if (auto* box = tunerBox.getComponent()) // (round 190ke: an open tuner goes first: its watch points at tunerBox)
        delete box;
    tour.reset(); // (before the chooser and the docks it may point at)
    alive.fetch_sub (1, std::memory_order_relaxed);
}

// --- the Welcome screen and the first-song tour (round 190dv) ------------------------------------------------------------
void SimpleWorkflow::showWelcome()
{
    if (! active)
        return;
    hideStartFrom();
    tour->showWelcome();
}

void SimpleWorkflow::startOrContinueTour()
{
    if (! active)
        return;
    hideStartFrom();
    if (isChooserShowing() && ! simpletracks::isEmptySong (engine.getSong()))
        hideChooser();
    tour->startOrContinue();
}

bool SimpleWorkflow::tourCanContinue() const { return tour != nullptr && tour->canContinue(); }
bool SimpleWorkflow::tourRunning() const { return tour != nullptr && tour->isRunning(); }
int SimpleWorkflow::tourStep() const { return tour != nullptr ? tour->step() : 0; }

void SimpleWorkflow::doTourStep (int step)
{
    const auto& song = engine.getSong();
    switch (step)
    {
        case tour::beat:
            if (const auto* config = loopstarterui::sources().config)
            {
                if (isChooserShowing())
                    hideChooser();
                addDrums (config->defaultGenre, true, true);
            }
            break;
        case tour::key:
            engine.editSong ([] (Song& s) { projectkey::set (s, tour::defaultKey()); });
            break;
        case tour::instrument:
            addDefaultInstrument();
            break;
        case tour::chords:
        {
            if (tour::firstInstrumentTrack (song) < 0)
                addDefaultInstrument();
            const auto track = tour::firstInstrumentTrack (engine.getSong());
            if (track < 0)
                break;
            engine.editSong ([track] (Song& s) { tour::writeChords (s, track); });
            dockTrack = track;
            if (SimpleDock::shownSetting)
            {
                updateDock();
                if (dock != nullptr)
                    dock->setTab (SimpleDock::Tab::editor); // (the chords, as notes)
            }
            break;
        }
        case tour::effect:
        {
            auto track = tour::firstInstrumentTrack (song);
            for (int t = 0; t < (int) song.playlistTracks.size() && track < 0; ++t)
                if (simpletracks::kindOf (song, t))
                    track = t;
            if (track < 0)
                break;
            engine.editSong ([track] (Song& s) { tour::addOneKnob (s, track); });
            showEffectsOfInsert (simpletracks::insertOf (engine.getSong(), track));
            break;
        }
        case tour::finish:
        {
            showFinish();
            MasterLookSettings look;
            look.id = looks::balanced;
            engine.editSong ([look] (Song& s) { looks::apply (s, look); });
            break;
        }
        default:
            break;
    }
}

void SimpleWorkflow::entered()
{
    active = true;
    if (host.setTitleAccessory)
        host.setTitleAccessory (titleTools.get(), static_cast<SimpleTitleTools&> (*titleTools).wantedWidth());
    songChanged();
}

void SimpleWorkflow::tick()
{
    if (dock != nullptr)
        dock->tickInputMeter();
}

void SimpleWorkflow::automationShown (bool on)
{
    if (auto* b = dynamic_cast<juce::Button*> (automationButton.get()); b != nullptr && b->getToggleState() != on)
        b->setToggleState (on, juce::dontSendNotification);
}

void SimpleWorkflow::left()
{
    active = false;
    if (tunerBox != nullptr) // (round 190ke: the tuner belongs to the Simple top bar)
        toggleTuner();
    if (tour != nullptr) // (round 190dv: kept where it is; Help continues it)
    {
        if (tour->isRunning())
            tour->pause();
        tour->hideWelcome();
    }
    hideStartFrom();
    hideChooser();
    hideFinish();
    releaseEditor(); // (the docked Piano roll goes back to its panel)
    if (dock != nullptr && dock->getParentComponent() != nullptr && host.setBottomDock)
        host.setBottomDock (nullptr, nullptr);
    if (host.setTitleAccessory)
        host.setTitleAccessory (nullptr, 0);
}

void SimpleWorkflow::editorTakenBack()
{
    if (dock != nullptr)
        dock->editorTakenBack();
}

void SimpleWorkflow::releaseEditor()
{
    if (dock != nullptr)
        dock->releaseEditor();
}

// --- the dock for the selected track (round 190bu) --------------------------------------------------------------------
void SimpleWorkflow::updateDock()
{
    if (! active)
        return;
    if (! SimpleDock::shownSetting)
    {
        if (dock != nullptr && dock->getParentComponent() != nullptr && host.setBottomDock)
            host.setBottomDock (nullptr, nullptr);
        return;
    }
    if (dock == nullptr)
    {
        SimpleDock::Hooks hooks;
        hooks.toggleChannelWindow = host.toggleChannelWindow;
        hooks.showKeys = host.showKeys;
        hooks.dockPianoRoll = host.dockPianoRoll;
        hooks.undockPianoRoll = host.undockPianoRoll;
        hooks.setFoldToKey = host.setFoldToKey;
        hooks.foldedToKey = host.foldedToKey;
        hooks.openPianoRollPanel = host.openPianoRollPanel;
        hooks.layoutChanged = [this] {
            updateDock(); // (the ▾ button hides it)
            if (host.settingsChanged)
                host.settingsChanged();
        };
        dock = std::make_unique<SimpleDock> (engine, std::move (hooks));
        dock->onBrowseSounds = host.showLoops; // (round 190fo: the Pads tab's "Browse sounds")
    }
    // the track it shows: the Playlist's current track while that is one of the song's tracks, else the first track
    const auto& song = engine.getSong();
    if (dockTrack < 0 && host.selectedTrack)
        dockTrack = host.selectedTrack();
    if (dockTrack >= (int) song.playlistTracks.size() || (dockTrack >= 0 && ! simpletracks::kindOf (song, dockTrack)))
        dockTrack = -1;
    if (dockTrack < 0)
        for (int t = 0; t < (int) song.playlistTracks.size() && dockTrack < 0; ++t)
            if (simpletracks::kindOf (song, t))
                dockTrack = t;
    if (dock->shownTrack() != dockTrack)
        dock->showTrack (dockTrack);
    else
        dock->refresh();
    if (dock->getParentComponent() == nullptr && host.setBottomDock)
    {
        dock->setVisible (true);
        host.setBottomDock (dock.get(), [this] (int available) { return dock != nullptr ? dock->heightFor (available) : 0; });
    }
}

void SimpleWorkflow::lookChanged()
{
    if (dock != nullptr)
        dock->lookChanged();
}

void SimpleWorkflow::trackSelected (int track)
{
    if (! active || track == dockTrack)
        return;
    dockTrack = track;
    if (isDockShowing())
        updateDock();
}

void SimpleWorkflow::showEffectsOfInsert (int insert)
{
    if (! active)
        return;
    const auto& song = engine.getSong();
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (simpletracks::kindOf (song, t) && simpletracks::insertOf (song, t) == insert)
        {
            dockTrack = t;
            break;
        }
    if (! SimpleDock::shownSetting)
    {
        SimpleDock::shownSetting = true;
        if (host.settingsChanged)
            host.settingsChanged();
    }
    updateDock();
    if (dock != nullptr)
        dock->setTab (SimpleDock::Tab::effects);
}

bool SimpleWorkflow::openNotesOf (int track)
{
    if (! active)
        return false;
    const auto kind = simpletracks::kindOf (engine.getSong(), track);
    if (kind != simpletracks::Kind::instrument && kind != simpletracks::Kind::sampler)
        return false;
    dockTrack = track;
    if (! SimpleDock::shownSetting)
    {
        SimpleDock::shownSetting = true;
        if (host.settingsChanged)
            host.settingsChanged();
    }
    updateDock();
    if (dock == nullptr)
        return false;
    dock->setTab (SimpleDock::Tab::editor);
    return true;
}

void SimpleWorkflow::toggleDock()
{
    SimpleDock::shownSetting = ! SimpleDock::shownSetting;
    updateDock();
    if (host.settingsChanged)
        host.settingsChanged();
}

void SimpleWorkflow::cycleDockTab()
{
    if (isDockShowing())
        dock->cycleTab();
}

bool SimpleWorkflow::isDockShowing() const noexcept { return dock != nullptr && dock->getParentComponent() != nullptr; }

SimpleDock* SimpleWorkflow::dockForSnapshot()
{
    SimpleDock::shownSetting = true;
    updateDock();
    return dock.get();
}

void SimpleWorkflow::songChanged()
{
    if (! active)
        return;
    if (isFinishShowing())
        static_cast<FinishDock&> (*finishDock).refresh();
    if (host.saveStatusChanged) // (round 190iv: the top bar's "Last saved")
        host.saveStatusChanged();
    selectFirstTrackOnOpen();
    updateDock();
    if (tour != nullptr)
        tour->songChanged(); // (round 190dv: a step the song shows done moves the tour on)
    const auto& song = engine.getSong();
    if (simpletracks::isEmptySong (song))
    {
        // round 190dv: the first time, the Welcome screen instead of the chooser
        if (tour != nullptr && host.offerWelcome && tour->shouldOfferWelcome() && ! isStartFromShowing())
            tour->showWelcome();
        else if (song.projectId != dismissedFor && ! isChooserShowing() && ! isStartFromShowing() && (tour == nullptr || ! tour->isWelcomeShowing()))
            showChooser();
    }
    else
    {
        if (isChooserShowing() && ! chooser->starterPage)
            hideChooser(); // (something was added some other way: an undo, a drop, a loaded project)
        if (tour != nullptr && tour->isWelcomeShowing())
            tour->hideWelcome();
    }
}

// Round 190xw (B8, UX-simpleDock B01 / A22 / C02, K-layoutSimple: BandLab-exact): a song opened (or the layout entered)
// with no track selected gets its first track selected, so the dock shows that track's controls instead of a quarter of
// the window of dimmed ones; once per project, and never over the user's own pick
void SimpleWorkflow::selectFirstTrackOnOpen()
{
    const auto& song = engine.getSong();
    if (! active || song.projectId == firstTrackFor || host.selectedTrack == nullptr || host.trackAdded == nullptr)
        return;
    firstTrackFor = song.projectId;
    if (host.selectedTrack() >= 0)
        return;
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (simpletracks::kindOf (song, t).has_value())
        {
            host.trackAdded (t); // (the Playlist selects it, as after "+ Add track")
            return;
        }
}

void SimpleWorkflow::showChooser()
{
    if (chooser == nullptr)
        chooser = std::make_unique<Chooser> (*this);
    chooser->showTilesPage();
    if (host.setOverlay)
        host.setOverlay (chooser.get());
    if (chooser->isShowing())
        chooser->grabKeyboardFocus();
}

void SimpleWorkflow::hideChooser()
{
    if (chooser != nullptr && chooser->getParentComponent() != nullptr && host.setOverlay)
        host.setOverlay (nullptr);
}

bool SimpleWorkflow::isChooserShowing() const noexcept { return chooser != nullptr && chooser->getParentComponent() != nullptr; }

void SimpleWorkflow::closeByHand()
{
    dismissedFor = engine.getSong().projectId;
    hideChooser();
}

juce::Component* SimpleWorkflow::chooserForSnapshot()
{
    if (chooser == nullptr)
        chooser = std::make_unique<Chooser> (*this);
    return chooser.get();
}

void SimpleWorkflow::showStarterPageForSnapshot()
{
    chooserForSnapshot();
    chooser->showStarterPage();
}

void SimpleWorkflow::clickStarterForSnapshot (int index)
{
    showStarterPageForSnapshot();
    if (index >= 0 && index < (int) chooser->genreButtons.size() && chooser->genreButtons[(std::size_t) index]->onClick)
        chooser->genreButtons[(std::size_t) index]->onClick();
}

void SimpleWorkflow::setStatusForSnapshot (const juce::String& text)
{
    if (host.statusForSnapshot) // (round 190iv: the status is the top bar's now)
        host.statusForSnapshot (text);
}

bool SimpleWorkflow::add (simpletracks::Request request)
{
    // tried on a copy first, so a refused track leaves no undo step behind
    auto trial = engine.getSong();
    if (const auto r = simpletracks::addTrack (trial, request); ! r.ok())
    {
        // round 190yv (audit C-simpleTimeline 6b0b29, UX-simpleTimeline-B05): the refusal in plain words with a next step, in
        // the hint box instead of a modal warning in FL's terms (mixer tracks, Playlist tracks)
        const auto text = r.error == simpletracks::Error::mixerFull || r.error == simpletracks::Error::noFreeTrack
                              ? tr ("No room for another track: the song uses every track it can have. Delete a track you don't need, then add it again.")
                              : tr ("This sound can't be played as an instrument. Choose another sound.");
        ui::postNotice ({ text, {} }, 6000);
        return false;
    }
    simpletracks::Result r;
    const auto kept = engine.editSongOrCancel ([&] (Song& s) { r = simpletracks::addTrack (s, request); });
    if (! r.ok() || ! kept) // (kept, round 192a: the user did not want to wait for the plugin)
        return false;
    if (simpletracks::isAudioKind (request.kind) && request.kind != Kind::audio && r.insert > 0)
        engine.setInsertArmed (r.insert, true);
    if (! r.channels.empty() && ! simpletracks::isAudioKind (request.kind))
        engine.setSelectedChannel (r.channels.front());
    lastAddedTrack = r.track;
    if (r.pattern >= 0 && r.pattern < (int) engine.getSong().patterns.size() && ! simpletracks::isAudioKind (request.kind) && request.kind != Kind::drums)
        engine.editSong ([p = r.pattern] (Song& s) { s.currentPattern = p; }, false); // (the typing keys record into it)
    hideChooser();
    if (host.trackAdded)
        host.trackAdded (r.track);
    return true;
}

void SimpleWorkflow::addAudio (Kind kind)
{
    simpletracks::Request q;
    q.kind = kind;
    q.name = trackNameFor (kind);
    q.input = 0; // the device's first input, mono (a microphone or an instrument cable)
    q.inputStereo = false;
    add (std::move (q));
}

void SimpleWorkflow::addDefaultInstrument()
{
    // LYNX's own synth (what an imported MIDI track plays too), ready for the computer keys and the on-screen keyboard
    ChannelDef synth;
    synth.instrument = InstrumentKind::synth;
    simpletracks::Request q;
    q.kind = Kind::instrument;
    q.name = trackNameFor (q.kind);
    q.channel = std::move (synth);
    q.emptyBars = 4; // a pattern to write into (round 190ds)
    if (add (std::move (q)))
        showKeysForNewTrack();
}

bool SimpleWorkflow::addPads()
{
    // round 190fo: 16 empty pads on a new track, with a 4-bar pattern to record into; the dock opens on the pads
    simpletracks::Request q;
    q.kind = Kind::pads;
    q.name = trackNameFor (q.kind);
    q.kit = simplepads::emptyKit();
    Pattern pattern;
    pattern.lengthTicks = (std::int64_t) 4 * engine.getSong().barTicks(); // (bars of the song's meter, round 190fg)
    pattern.draftLength = true; // (round 190uf: bars to record into; once played, the notes' length)
    q.pattern = std::move (pattern);
    if (! add (std::move (q)))
        return false;
    if (SimpleDock::shownSetting && active)
    {
        dockTrack = lastAddedTrack;
        updateDock();
        if (dock != nullptr)
            dock->setTab (SimpleDock::Tab::pads);
    }
    return true;
}

bool SimpleWorkflow::addStarterKit (const std::string& genreId)
{
    if (! addPads())
        return false;
    auto* d = dockForSnapshot();
    return d != nullptr && d->fillStarterKitForCheck (lynx::utf8text::toJuce (genreId)) > 0;
}

int SimpleWorkflow::padChannelForKey (int keyCode)
{
    if (! active || dock == nullptr || dock->getParentComponent() == nullptr || ! dock->isVisible())
        return -1;
    if (dock->getTab() == SimpleDock::Tab::steps) // round 190lr: the Drum Machine's row keys (BandLab: A O F I E J K L)
        return dock->stepsChannelForKey (keyCode);
    if (dock->getTab() != SimpleDock::Tab::pads)
        return -1;
    const auto pad = simplepads::padForKey (keyCode);
    const auto channel = pad >= 0 ? simplepads::padChannel (engine.getSong(), dock->shownTrack(), pad) : -1;
    if (channel >= 0)
        dock->lightPad (pad);
    return channel;
}

void SimpleWorkflow::showKeysForNewTrack()
{
    if (SimpleDock::shownSetting && active)
    {
        dockTrack = lastAddedTrack;
        updateDock();
        if (dock != nullptr)
            dock->showKeyboard();
        return;
    }
    if (host.showKeys)
        host.showKeys();
}

void SimpleWorkflow::chooseInstrument (juce::Component& tile)
{
    // the Channel Rack's own generator list (the same instruments, plugins and Soundfonts)
    juce::PopupMenu menu;
    quickpick::addGeneratorMenu (
        menu, engine,
        [this] (ChannelDef c) {
            simpletracks::Request q;
            q.kind = c.instrument == InstrumentKind::sampler ? Kind::sampler : Kind::instrument;
            q.name = trackNameFor (q.kind);
            q.channel = std::move (c);
            q.emptyBars = 4; // a pattern to write into (round 190ds)
            if (add (std::move (q)))
                showKeysForNewTrack();
        },
        [this] { chooseSample(); }, nullptr, chooser.get());
    quickpick::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (&tile), {});
}

bool SimpleWorkflow::addInstrumentTrack (ChannelDef c)
{
    simpletracks::Request q;
    q.kind = c.instrument == InstrumentKind::sampler ? Kind::sampler : Kind::instrument;
    q.name = trackNameFor (q.kind);
    q.channel = std::move (c);
    q.emptyBars = 4; // (the chooser's: a pattern to write into, round 190ds)
    if (! add (std::move (q)))
        return false;
    showKeysForNewTrack();
    return true;
}

void SimpleWorkflow::addTrackMenuItems (juce::PopupMenu& menu)
{
    menu.addItem (tr ("Add track..."), [this] { showChooser(); });
    menu.addSeparator();
    quickpick::addGeneratorMenu (
        menu, engine,
        [this] (ChannelDef c) {
            simpletracks::Request q;
            q.kind = c.instrument == InstrumentKind::sampler ? Kind::sampler : Kind::instrument;
            q.name = trackNameFor (q.kind);
            q.channel = std::move (c);
            q.emptyBars = 4; // (the chooser's: a pattern to write into, round 190ds)
            if (add (std::move (q)))
                showKeysForNewTrack();
        },
        [this] { chooseSample(); }, nullptr, nullptr);
}

void SimpleWorkflow::chooseSample()
{
    // the dialog opens where there are samples to choose from (round 190t): the Browser's sample folder the first time,
    // then the folder the last sample came from
    const auto start = sampleFolder.isDirectory() ? sampleFolder : host.sampleFolder ? host.sampleFolder() : juce::File();
    fileChooser = ui::makeFileChooser (tr ("Choose sample"), start, engine.getSampleLibrary().wildcard());
    ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                       [this] (const juce::FileChooser& fc) {
                           const auto file = fc.getResult();
                           if (! file.existsAsFile())
                               return;
                           sampleFolder = file.getParentDirectory();
                           if (engine.getSampleLibrary().load (file.getFullPathName()) == nullptr)
                           {
                               juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"),
                                                                       tr ("Could not read {0}", { file.getFileName() }));
                               return;
                           }
                           ChannelDef c;
                           c.instrument = InstrumentKind::sampler;
                           c.samplePath = file.getFullPathName().toStdString();
                           simpletracks::Request q;
                           q.kind = Kind::sampler;
                           q.name = file.getFileNameWithoutExtension().toStdString();
                           q.channel = std::move (c);
                           q.emptyBars = 4; // a pattern to write into (round 190ds)
                           add (std::move (q));
                       });
}

void SimpleWorkflow::importFiles()
{
    fileChooser = ui::makeFileChooser (tr ("Import audio or MIDI"), juce::File(), engine.getSampleLibrary().wildcard() + ";*.mid;*.midi;*.blx");
    ui::launchChooser (fileChooser,
                       juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                       [this] (const juce::FileChooser& fc) { addFiles (fc.getResults(), 0); });
}

void SimpleWorkflow::importFolder()
{
    fileChooser = ui::makeFileChooser (tr ("Choose a folder of stems and MIDI files"), juce::File(), {});
    ui::launchChooser (fileChooser, juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                       [this] (const juce::FileChooser& fc) {
                           if (! fc.getResult().isDirectory())
                               return;
                           // round 190jr (B15): a BandLab download folder (Cakewalk's, with its .blx) opens as the project
                           auto blx = fc.getResult().findChildFiles (juce::File::findFiles, false, "*.blx");
                           if (! blx.isEmpty() && host.openProject)
                           {
                               blx.sort();
                               host.openProject (blx.getFirst());
                               return;
                           }
                           addFiles ({ fc.getResult() }, 0);
                       });
}

void SimpleWorkflow::dropFiles (const juce::StringArray& files, std::int64_t tick)
{
    juce::Array<juce::File> list;
    for (const auto& f : files)
        list.add (juce::File (f));
    addFiles (list, tick);
}

bool SimpleWorkflow::dropSound (ChannelDef channel, const juce::String& name, std::int64_t tick)
{
    simpletracks::Request q;
    q.kind = channel.instrument == InstrumentKind::sampler ? Kind::sampler : Kind::instrument;
    q.name = name.trim().isNotEmpty() ? name.trim().toStdString() : trackNameFor (q.kind);
    q.channel = std::move (channel);
    q.emptyBars = 4; // (the chooser's: a pattern to write into, round 190ds)
    q.start = juce::jmax<std::int64_t> (0, tick);
    return add (std::move (q));
}

void SimpleWorkflow::addFiles (const juce::Array<juce::File>& files, std::int64_t start)
{
    juce::StringArray failed;
    std::optional<keyfollow::LoopKey> firstKey; // the first keyed loop (a project without a key is offered its key)
    bool keyOffered = false; // (round 190wr: a key found after the drop, on a worker, offered once)
    // round 190fo: a folder of stems and MIDI files (BandLab's "Download Stems", LYNX's own export for other apps): its
    // files, one track each, all from `start`, named without their numbers; stems play at their own speed and key
    struct One
    {
        juce::File file;
        std::string name; // empty: the file's
        bool stem = false, muted = false;
    };
    std::vector<One> list;
    for (const auto& file : files)
        if (file.hasFileExtension ("blx") && host.openProject) // round 190jr (B15): a BandLab project opens as the project
        {
            host.openProject (file);
            return;
        }
    for (const auto& file : files)
    {
        if (! file.isDirectory())
        {
            list.push_back ({ file, {}, false, false });
            continue;
        }
        std::vector<std::string> relative;
        for (const auto& entry : juce::RangedDirectoryIterator (file, true, "*", juce::File::findFiles))
        {
            const auto f = entry.getFile();
            if (f.getParentDirectory() != file && f.getParentDirectory().getParentDirectory() != file)
                continue; // (the folder and its sub-folders one level down: LYNX's "Stems/" and "MIDI/")
            relative.push_back (f.getRelativePathFrom (file).replaceCharacter ('\\', '/').toStdString());
        }
        for (const auto& item : simpletracks::folderPlan (relative))
            list.push_back ({ file.getChildFile (lynx::utf8text::toJuce (item.path)), item.name, true, item.muted });
    }
    const auto muteLast = [this] (int firstTrack) {
        const auto last = lastAddedTrack;
        if (last < firstTrack || last < 0)
            return;
        engine.editSong ([firstTrack, last] (Song& s) {
            for (int t = juce::jmax (0, firstTrack); t <= last && t < (int) s.playlistTracks.size(); ++t)
                s.playlistTracks[(std::size_t) t].muted = true;
        }, false);
    };
    for (const auto& one : list)
    {
        const auto& file = one.file;
        if (file.hasFileExtension ("mid;midi"))
        {
            // one instrument track (LYNX's synth) per MIDI track with notes, from `start`
            juce::String error;
            const auto midi = MidiFileIo::parseFile (file, error);
            if (! midi)
            {
                failed.add (file.getFileName());
                continue;
            }
            midiimport::Options options;
            bool any = false;
            const auto before = lastAddedTrack;
            int firstNew = -1;
            auto groups = midiimport::groups (*midi, options);
            const auto withNotes = std::count_if (groups.begin(), groups.end(), [] (const auto& g) { return ! g.notes.empty(); });
            for (auto& group : groups)
            {
                if (group.notes.empty())
                    continue;
                simpletracks::Request q;
                q.kind = Kind::instrument;
                q.name = ! one.name.empty() && (withNotes == 1 || group.name.empty()) ? one.name
                         : group.name.empty()                                         ? file.getFileNameWithoutExtension().toStdString()
                                                                                      : group.name;
                ChannelDef synth;
                synth.instrument = InstrumentKind::synth;
                q.channel = synth;
                Pattern notes;
                notes.notes = std::move (group.notes);
                q.pattern = std::move (notes);
                q.start = start;
                if (add (std::move (q)))
                {
                    any = true;
                    if (firstNew < 0)
                        firstNew = lastAddedTrack;
                }
            }
            if (! any)
                failed.add (file.getFileName());
            else if (one.muted && lastAddedTrack != before)
                muteLast (firstNew); // (the stem of the same name already plays these notes)
            continue;
        }
        const auto data = engine.getSampleLibrary().load (file.getFullPathName());
        if (data == nullptr)
        {
            failed.add (file.getFileName());
            continue;
        }
        // the file's length in ticks at the project's tempo (as a drop on the Playlist)
        const auto seconds = (double) data->frames() / data->sampleRate;
        simpletracks::Request q;
        q.kind = Kind::audio;
        q.name = one.name.empty() ? file.getFileNameWithoutExtension().toStdString() : one.name;
        q.audioFile = file.getFullPathName().toStdString();
        q.audioLength = juce::jmax<std::int64_t> (ppq / 4, (std::int64_t) (seconds * engine.getSong().bpm / 60.0 * ppq));
        q.start = start;
        if (one.stem)
        {
            add (std::move (q)); // (a stem is a part of a song: it keeps its own speed and key)
            continue;
        }
        // a loop made for a tempo (ACID beats, or a tempo in its name that makes whole bars) keeps time: it lasts its
        // beats at the project's tempo, at its own pitch, and follows the tempo from then on (round 190p)
        q.audioBeats = simpletracks::loopBeats (file.getFileName().toStdString(), seconds, data->acidBeats, engine.getSong().meter());
        // round 190kx: a loop whose name and file don't say its tempo or key takes what the analysis finds in its audio
        // (as BandLab's loops keep the project's tempo and key; Settings › LYNX extras "simple.loopDetect"): from the
        // cache when the Browser showed it, else analysed on a worker after it is placed (applyLoopAnalysis)
        const auto detects = loopanalysis::dropDetects().load() && seconds <= loopanalysis::maxSeconds;
        bool analyseLater = false;
        std::optional<loopanalysis::Result> found;
        if (detects && (q.audioBeats <= 0.0f || ! keyfollow::keyInName (file.getFileName().toStdString())))
        {
            const loopanalysis::Stamp stamp { file.getFullPathName().toStdString(), file.getSize(), file.getLastModificationTime().toMilliseconds() };
            found = loopanalysis::Cache::shared().find (stamp);
            analyseLater = ! found.has_value();
            if (found && q.audioBeats <= 0.0f && found->isLoop())
                q.audioBeats = (float) std::round (found->beats);
        }
        // round 190ds: a loop follows the project key — its key from its name, else detected from a loop's audio (a
        // file made for a tempo); voice takes and songs (over 70 s) are left alone
        bool keyAfter = false;
        if (seconds <= 70.0)
        {
            auto key = keyfollow::keyInName (file.getFileName().toStdString());
            int source = key ? 1 : 0;
            if (! key && found && found->key && (q.audioBeats > 0.0f || found->isLoop()))
                key = found->key, source = 2; // (round 190kx: the analysis' key)
            // (round 190wr, audit W2 D-keyDetect: the key of the audio on a worker after the loop is placed, as
            // applyLoopAnalysis does; it ran here, on the message thread, for every such drop)
            if (! key && q.audioBeats > 0.0f && ! detects)
                keyAfter = true;
            if (key)
            {
                q.audioKeyRoot = key->root;
                q.audioKeyMinor = key->minor;
                q.audioKeySource = source;
                q.followKey = true;
                if (! firstKey)
                    firstKey = key;
            }
        }
        const auto fitLater = analyseLater && q.audioBeats <= 0.0f, keyLater = analyseLater && ! q.followKey;
        if (add (std::move (q)))
        {
            if (fitLater || keyLater)
                applyLoopAnalysis (file, data, fitLater, keyLater);
            else if (keyAfter)
            {
                applyLoopKey (file, data, ! firstKey && ! keyOffered); // (one offer per drop, as before)
                keyOffered = true;
            }
        }
    }
    if (! failed.isEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, tr ("Could not import: see the reason below, then try another file"),
                                                tr ("Could not read {0}", { failed.joinIntoString (", ") }));
    if (firstKey && keyfollow::asksToSetKey (engine.getSong()))
        offerProjectKey (firstKey->root, firstKey->minor);
}

void SimpleWorkflow::offerProjectKey (int root, bool minor)
{
    const keyfollow::LoopKey key { root, minor };
    const auto name = juce::String (projectkey::rootName (root)) + " " + (minor ? tr ("minor") : tr ("major"));
    lastKeyQuestion = tr ("Set the project key to {0}? Loops that follow the key are moved to it, keeping their length.", { name });
    auto setKey = [this, key] {
        engine.editSong ([key] (Song& s) { projectkey::set (s, keyfollow::projectKeyFor (key)); });
    };
    if (answerForSnapshot >= 0)
    {
        if (answerForSnapshot == 1)
            setKey();
        return;
    }
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Project key"), lastKeyQuestion, tr ("Set the key"), tr ("Not now"),
                                        nullptr, juce::ModalCallbackFunction::create ([setKey] (int result) {
                                            if (result == 1)
                                                setKey();
                                        }));
}

void SimpleWorkflow::addDrums (const std::string& genre, bool steps, bool useTempo)
{
    // a Loop Starter plan for the genre (FL's configuration and presets when installed, else LYNX's own); an empty grid
    // takes the default genre's kit without its steps
    const auto& sources = loopstarterui::sources();
    if (sources.config == nullptr)
        return;
    const auto id = genre.empty() ? sources.config->defaultGenre : genre;
    // (round 190np: LYNX --demo records tutorials in several languages: the same starter beat in every take)
    const auto seed = demo::active() ? (std::uint64_t) 190 : (std::uint64_t) juce::Random::getSystemRandom().nextInt64();
    const auto plan = loopstarter::generate (sources, id, seed);
    simpletracks::Request q;
    q.kind = Kind::drums;
    q.name = trackNameFor (Kind::drums);
    q.kit = loopstarter::kitChannels (plan);
    auto pattern = loopstarter::kitPattern (plan);
    if (! steps)
    {
        pattern.notes.clear();
        pattern.lengthTicks = 16 * ticksPerStep;
    }
    q.pattern = std::move (pattern);
    q.fillBars = 4; // the beat loops for four bars: long enough to play along and build on (round 190t)
    if (q.kit.empty())
        return;
    if (useTempo && steps)
        q.bpm = loopstarter::suggestedTempo (sources, id); // the number on the starter's button, not the plan's random
                                                           // one: the beat is in steps, so it follows (same undo step)
    add (std::move (q));
}

// Round 190kx: a dropped loop the cache didn't know is analysed on a worker thread (core/LoopAnalysis, from the audio
// already loaded); the answer then fits the loop's channel to the project's tempo (a loop of whole beats, pitch kept)
// and / or gives it the key it found (its clips follow the project key) — one more undo step, and only where the user
// hasn't changed the channel meanwhile (its stretch, its loop key).
// Round 190wr (audit W2 D-keyDetect): a placed loop's key from its audio (keyfollow::detectKey, the detector this drop
// always used) on a worker; it follows the key as a loop whose key was found at the drop did
void SimpleWorkflow::applyLoopKey (const juce::File& file, std::shared_ptr<const SampleData> data, bool offer)
{
    const auto inlineJob = ui::smartJobsInline(); // (the command-line checks: at once, as before)
    auto job = [this, alive = std::weak_ptr<int> (lifetime), data, path = file.getFullPathName().toStdString(), inlineJob, offer] {
        const auto key = keyfollow::detectKey (*data).key;
        if (! key)
            return;
        auto place = [this, alive, path, key, offer] {
            if (alive.expired())
                return;
            bool keyed = false;
            engine.editSong ([&] (Song& s) {
                for (int c = 0; c < (int) s.channels.size(); ++c)
                {
                    auto& ch = s.channels[(std::size_t) c];
                    if (ch.instrument != InstrumentKind::audioClip || ch.samplePath != path || ch.sampler.loopKeyRoot >= 0)
                        continue;
                    std::vector<int> clips;
                    for (int i = 0; i < (int) s.playlist.size(); ++i)
                        if (s.playlist[(std::size_t) i].kind == ClipKind::audio && s.playlist[(std::size_t) i].channel == c)
                            clips.push_back (i);
                    keyfollow::setLoopKey (s, c, key, 2);
                    keyfollow::setFollow (s, clips, true);
                    keyed = true;
                }
            });
            if (keyed && offer && keyfollow::asksToSetKey (engine.getSong()))
                offerProjectKey (key->root, key->minor);
        };
        if (inlineJob)
            place();
        else
            juce::MessageManager::callAsync (std::move (place));
    };
    if (inlineJob)
        job();
    else
        juce::Thread::launch (std::move (job));
}

void SimpleWorkflow::applyLoopAnalysis (const juce::File& file, std::shared_ptr<const SampleData> data, bool fit, bool key)
{
    const loopanalysis::Stamp stamp { file.getFullPathName().toStdString(), file.getSize(), file.getLastModificationTime().toMilliseconds() };
    juce::Thread::launch ([this, alive = std::weak_ptr<int> (lifetime), stamp, data, fit, key, name = file.getFileName().toStdString()] {
        const auto r = loopanalysis::analyse (*data, name);
        loopanalysis::Cache::shared().put (stamp, r);
        juce::MessageManager::callAsync ([this, alive, stamp, data, fit, key, r] {
            if (alive.expired())
                return;
            const auto wantFit = fit && r.isLoop(), wantKey = key && r.key.has_value() && (r.isLoop() || ! fit);
            if (! wantFit && ! wantKey)
                return;
            bool keyed = false;
            engine.editSong ([&] (Song& s) {
                for (int c = 0; c < (int) s.channels.size(); ++c)
                {
                    auto& ch = s.channels[(std::size_t) c];
                    if (ch.instrument != InstrumentKind::audioClip || ch.samplePath != stamp.path)
                        continue;
                    if (wantFit && ch.sampler.stretchBeats <= 0.0f)
                    {
                        const auto frames = (double) clipops::clipSpan (ch, data).frames;
                        const auto before = clipops::fileTicks (ch, frames, data->sampleRate, s.bpm);
                        ch.sampler.stretchBeats = (float) std::round (r.beats);
                        ch.sampler.keepPitch = true;
                        clipops::rescaleClipsOf (s, c, before, clipops::fileTicks (ch, frames, data->sampleRate, s.bpm));
                    }
                    if (wantKey && ch.sampler.loopKeyRoot < 0)
                    {
                        std::vector<int> clips;
                        for (int i = 0; i < (int) s.playlist.size(); ++i)
                            if (s.playlist[(std::size_t) i].kind == ClipKind::audio && s.playlist[(std::size_t) i].channel == c)
                                clips.push_back (i);
                        keyfollow::setLoopKey (s, c, r.key, 2);
                        keyfollow::setFollow (s, clips, true);
                        keyed = true;
                    }
                }
            });
            if (keyed && keyfollow::asksToSetKey (engine.getSong()))
                offerProjectKey (r.key->root, r.key->minor);
        });
    });
}
} // namespace lynx
